/* Segment 29 (the battle viewer and the counts of the battle report) DIFF against the original machine code. The game is started and plays some turns, so
 * that its windows, races and designs are there (see live.h). It has no battles then: the scenarios write recordings of their own into the heap of the
 * battles, made by the rules of the game (a stack never loses more ships than it has, rounds follow each other). No test doubles.
 * The runtime clock stands still; toolhelp_timer_hook lets it go on while the viewer waits for it. A script in emulated memory, which both runs of a DIFF
 * see alike, uses the dialog and its menus. */
#include "live.h"

#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/menu.h"
#include "runtime/toolhelp.h"
#include "src/pane.h"

static const LiveTarget targets[] = {{0x0000, 1}, {0x01c2, 0}, {0x0230, 1}, {0x02aa, 3}, {0x03b8, 3}, {0x046a, 3}, {0x053e, 1}, {0x084e, 5},
                                     {0x0f74, 5}, {0x1164, 3}, {0x251e, 1}, {0x256a, 1}, {0x2c46, 4}, {0x2e96, 0}};

static void play(void)
{
  live_new_game(3, 0, 41);
  live_play_turns(3, 2);
}

enum { FLAGS = 0x791, POPUP = 0x0bbe, BACK_ARROW = 0x59e8, NEXT_ARROW = 0x59f0, HEAP_BATTLES = 11, PLAYERS = 3 };
enum { OK = 1, CANCEL = 2, HELP = 118, FIRST = 161, BACK = 162, PLAY = 163, FORWARD = 164, LAST = 165 };

/* Room in DGROUP, in the block of live.h. */
enum { RECORD = 0x400, CLOCK = 0x430, SCRIPT = 0x440, MAX_STEPS = 24 };
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }
static uint32_t pack(int x, int y) { return (uint16_t)x | (uint32_t)(uint16_t)y << 16; }

static void empty_queue(void)
{
  uint32_t at = MK_FP(MEM_SEL_DGROUP, room(RECORD));
  for (unsigned n = 0; n < 400 && PeekMessage(at, 0, 0, 0, PM_REMOVE); n++) {}
}

/* Every third look at the clock it has gone on by a second, and now and then it was put back. */
static void clock_goes_on(void)
{
  uint16_t looks = ++DS_W(room(CLOCK));
  if (looks % 3 != 0) return;
  int second = (looks / 3) % 60;
  if (looks % 33 == 0) second = 0;
  rt_clock_set(1995, 6, 15, 12, (looks / 180) % 60, second);
}

/* ---- designs ---- */

static struct ShipDesign *design_of(unsigned player, bool starbase, unsigned n)
{
  return (struct ShipDesign *)LIN(DS_D((starbase ? 0x10c : 0xbe) + 4 * player)) + n;
}
/* A design that the game could have: a hull with parts that fit into its slots. */
static void make_design(struct ShipDesign *d, unsigned player, bool starbase, unsigned n)
{
  uint16_t hull = (uint16_t)(starbase ? 32 + rn(5) : rn(32));
  const struct HullRecord *h = LIN(rt_call_orig(2, 0x507c, FAR_CDECL, 1, hull));
  memset(d, 0, sizeof *d);
  memcpy(d, h, offsetof(struct ShipDesign, version));
  d->hull = hull;
  d->picture = (uint16_t)(d->picture + rn(4));
  snprintf((char *)d->name, sizeof d->name, "%s %u%s", starbase ? "Base" : "Ship", n, rn(4) == 0 ? " (2)" : "");
  for (unsigned s = 0; s < d->slot_count; s++) {
    uint16_t bit;
    do bit = (uint16_t)(1u << rn(16));
    while ((h->slots[s].category & bit) == 0);
    d->slots[s] = (struct DesignSlot){bit, (uint8_t)rn(5), (uint8_t)(s == 0 && !starbase ? h->slots[s].count : rn(h->slots[s].count + 1u))};
  }
  d->version = player != 0 && rn(3) == 0 ? 3 : 7;
  d->flags = (uint8_t)(((starbase ? 16 : 0) + n) << 2);
  if (rn(3) == 0) d->flags |= 0x80;
  d->total_built = rn(3) ? 0 : 1 + rn(rn(2) ? 9 : 900000);
  d->total_remaining = d->total_built == 0 ? 0 : 1 + rn(d->total_built);
}
static void all_designs(void)
{
  for (unsigned player = 0; player < PLAYERS; player++)
    for (unsigned base = 0; base < 2; base++)
      for (unsigned n = 0; n < (base ? 10 : 16); n++) make_design(design_of(player, base, n), player, base, n);
}

/* ---- battles ---- */

enum { BATTLES = 6, MOST_BATTLE = 4000, SEGMENT_BYTES = 65480 };
static uint32_t g_segments[2], g_places[BATTLES];
static unsigned g_battles_made;

static uint16_t some_damage(void) { return (uint16_t)(rn(3) == 0 ? 0 : (1 + rn(100)) | (rn(8) == 0 ? rn(500) : 1 + rn(499)) << 7); }
static uint8_t some_square(unsigned spread) { return (uint8_t)(rn(spread) << 4 | rn(spread)); }
static struct BattleToken some_token(unsigned spread)
{
  bool base = rn(6) == 0;
  struct BattleToken t = {.object_id = (uint16_t)rn(512), .owner = (uint8_t)rn(PLAYERS), .kind = base, .design_slot = (uint8_t)(base ? 16 + rn(10) : rn(16))};
  t.square = some_square(spread);
  t.initiative = (uint8_t)(rn(5) == 0 ? 255 : rn(25));
  t.jamming = (uint8_t)(rn(2) ? 0 : 1 + rn(95));
  t.shields = (uint16_t)(rn(3) == 0 ? 0 : 1 + rn(rn(2) ? 100 : 2000));
  t.ship_count = (uint16_t)(base || rn(3) == 0 ? 1 : 1 + rn(rn(2) ? 5 : 400));
  t.damage = some_damage();
  t.targets = (uint8_t)(rn(8) | rn(8) << 4);
  t.tactic_and_role = (uint8_t)(rn(7) | rn(16) << 4);
  t.speed = (uint8_t)(rn(9) | rn(16) << 4);
  t.flags = (uint16_t)rn(1024);
  return t;
}
/* Write a recording; the answer is the place behind it. */
static uint32_t make_battle(uint32_t at, uint16_t id, unsigned stacks, unsigned steps, unsigned spread)
{
  uint8_t *start = LIN(at), *to = start + sizeof(struct BattleRecord);
  struct BattleToken *tokens = (struct BattleToken *)to;
  uint16_t left[256];
  for (unsigned n = 0; n < stacks; n++) {
    tokens[n] = some_token(spread);
    left[n] = tokens[n].ship_count;
  }
  to += stacks * sizeof(struct BattleToken);
  unsigned round = 0;
  for (unsigned s = 0; s < steps; s++) {
    if (round < 15 && rn(3) == 0) round++;
    struct BattleStep *step = (struct BattleStep *)to;
    *step = (struct BattleStep){(uint8_t)rn(stacks), some_square(spread), 0, (uint8_t)(round | rn(8) << 4), 0};
    to += sizeof *step;
    uint16_t hits = (uint16_t)(rn(4) == 0 ? 0 : 1 + rn(5));
    unsigned target = rn(stacks);
    step->hit_count = hits;
    step->target = (uint8_t)target;
    bool harmless = rn(5) == 0;
    for (unsigned h = 0; h < hits; h++) {
      if (rn(4) == 0) target = rn(stacks);
      uint16_t killed = (uint16_t)(harmless || left[target] == 0 || rn(2) ? 0 : rn(4) == 0 ? left[target] : 1 + rn(left[target]));
      left[target] = (uint16_t)(left[target] - killed);
      static const uint8_t effects[] = {1, 2, 4, 4, 4, 5, 6, 0x44, 0x84, 3};
      *(struct BattleHit *)to = (struct BattleHit){(uint8_t)target, effects[rn(sizeof effects)], killed,
                                                    (uint16_t)(harmless || rn(3) == 0 ? 0 : rn(rn(2) ? 300 : 8192) | rn(3) << 13), harmless ? 0 : some_damage()};
      if (harmless) ((struct BattleHit *)to)->damage = tokens[target].damage;
      to += sizeof(struct BattleHit);
    }
  }
  *(struct BattleRecord *)start = (struct BattleRecord){.id = id, .token_count = (uint8_t)stacks, .players = 7, .size = (uint16_t)(to - start), .planet_id = 0xffff};
  CHECK(to - start < MOST_BATTLE);
  return MK_FP(FP_SEG(at), FP_OFF(at) + (uint16_t)(to - start));
}
/* The heap of the battles is these two segments. */
static void link_segments(void)
{
  DS_D(0xda0) = MK_FP(FP_SEG(g_segments[0]), 0);
  ((struct HeapSeg *)LIN(DS_D(0xda0)))->next = MK_FP(FP_SEG(g_segments[1]), 0);
  ((struct HeapSeg *)LIN(MK_FP(FP_SEG(g_segments[1]), 0)))->next = 0;
}
/* New recordings: the first half of them in one segment, the rest in the next. `one_segment` leaves that one out. */
static void make_battles(unsigned spread, bool one_segment)
{
  if (g_segments[0] == 0)
    for (unsigned n = 0; n < 2; n++) {
      g_segments[n] = rt_call_orig(12, 0x0232, FAR_CDECL, 2, SEGMENT_BYTES, HEAP_BATTLES);
      CHECK(FP_OFF(g_segments[n]) == 18);
    }
  g_battles_made = 0;
  for (unsigned n = 0; n < 2; n++) {
    memset(LIN(g_segments[n]), 0, 6 * MOST_BATTLE);
    uint32_t at = g_segments[n];
    for (unsigned k = 0; k < BATTLES / 2 && (n == 0 || !one_segment); k++) {
      g_places[g_battles_made] = at;
      at = make_battle(at, (uint16_t)(100 + g_battles_made), 1 + rn(rn(2) ? 6 : 30), g_battles_made == 1 ? 1 : 2 + rn(20), spread);
      g_battles_made++;
    }
    *(uint16_ua *)LIN(at) = 0xffff;
  }
  link_segments();
}

/* ---- the counts ---- */

static void counts(void)
{
  if (live_want("01c2") || live_want("0230")) {
    for (unsigned i = 0; i < 12; i++) {
      make_battles(10, i % 3 == 1);
      struct HeapSeg *second = LIN(MK_FP(FP_SEG(g_segments[1]), 0));
      uint16_t tail = second->tail_off;
      if (i % 3 == 1) second->tail_off = (uint16_t)(i % 2 ? 0x10 : tail);
      if (i % 6 == 5) ((struct BattleRecord *)LIN(g_places[4]))->size = 0;
      if (i % 6 == 2) ((struct HeapSeg *)LIN(MK_FP(FP_SEG(g_segments[0]), 0)))->next = 0;
      if (i == 11) DS_D(0xda0) = 0;
      DIFF(29, 0x01c2, FAR_CDECL);
      for (int n = -1; n < 9; n++) DIFF(29, 0x0230, FAR_CDECL, (uint16_t)n);
      link_segments();
      second->tail_off = tail;
    }
  }
  if (live_want("02aa"))
    for (unsigned i = 0; i < 300; i++) {
      if (i % 20 == 0) make_battles(10, false), all_designs();
      static const uint16_t what[] = {1, 2, 3, 0xf9, 0xfa, 0xfd, 0xfe, 0x0b, 0x13, 0x23, 0x43, 0x83, 0x0f, 0x7f, 0};
      DIFF(29, 0x02aa, FAR_CDECL, FP_OFF(g_places[i % BATTLES]), FP_SEG(g_places[i % BATTLES]), i % 2 ? what[rn(15)] : (uint16_t)rn(256));
    }
  if (live_want("03b8"))
    for (unsigned i = 0; i < 60; i++) {
      if (i % 6 == 0) make_battles(10, false);
      DS_W(0x14c) = (uint16_t)rn(PLAYERS);
      DIFF(29, 0x03b8, FAR_CDECL, FP_OFF(g_places[i % BATTLES]), FP_SEG(g_places[i % BATTLES]), (uint16_t)rn(3));
      DS_W(0x14c) = 0;
    }
}

/* ---- a viewer that stays open ---- */

static uint16_t g_window, g_dc;
static void set_size(bool large)
{
  g_battle_board = large ? 673 : 353;
  g_battle_cell = large ? 64 : 32;
}
static int16_t play_to(int16_t phase) { return (int16_t)rt_call_orig(29, 0x053e, FAR_CDECL, 1, (uint16_t)phase); }
/* The viewer shows a phase of a battle. */
static void show(unsigned battle, int phase)
{
  g_battle_window = g_window;
  g_battle_shown = g_places[battle];
  g_battle_end = MK_FP(FP_SEG(g_battle_shown), FP_OFF(g_battle_shown) + ((struct BattleRecord *)LIN(g_battle_shown))->size);
  g_battle_phase = -1;
  g_battle_last_phase = (int16_t)(play_to(30000) - 1);
  g_battle_last_round = g_battle_round;
  if (phase > g_battle_last_phase) phase = g_battle_last_phase;
  play_to((int16_t)(phase < 0 ? -1 : phase));
  g_battle_playback_speed = (int16_t)rn(5);
}
static void open_viewer(void)
{
  g_battle_tokens = rt_call_orig(12, 0x0232, FAR_CDECL, 2, 40 * sizeof(struct BattleToken), 6);
  g_stack_armors = rt_call_orig(12, 0x0232, FAR_CDECL, 2, 40 * 4, 6);
  set_size(false);
  show(0, 1);
  uint16_t instance = DS_W(0x54f4);
  g_window = CreateDialog(instance, 0xa0, DS_W(0x2806), MakeProcInstance(MK_FP(SEG_SEL(29), 0x084e), instance));
  CHECK(g_window != 0 && g_battle_window == g_window);
  ShowWindow(g_window, SW_SHOW);
  g_dc = GetDC(g_window);
  empty_queue();
}
static struct BattleRecord *shown_record(void) { return LIN(g_battle_shown); }
static struct BattleToken *live_stack(unsigned n) { return (struct BattleToken *)LIN(g_battle_tokens) + n; }
static bool g_spoilt; /* a scenario wrote over the recordings */
static void show_any(unsigned i)
{
  if (i % 12 == 0 || g_spoilt) g_spoilt = false, all_designs(), make_battles(i % 36 == 0 ? 10 : i % 36 == 12 ? 4 : 2, false);
  show(i % BATTLES, (int)rn(24) - 1);
  if (rn(3) == 0) {
    g_selected_token = (int16_t)rn(shown_record()->token_count);
    g_battle_square = live_stack((unsigned)g_selected_token)->square;
  } else if (rn(4) == 0) {
    g_selected_token = -1;
    g_battle_square = (uint8_t)(rn(3) == 0 ? 255 : some_square(10));
  }
}

static void states(void)
{
  if (live_want("046a"))
    for (unsigned i = 0; i < 80; i++) {
      show_any(i);
      DS_W(room(RECORD)) = some_damage();
      if (i % 4 == 0) DIFF(29, 0x046a, FAR_CDECL, rn(shown_record()->token_count), 0, 0);
      else DIFF(29, 0x046a, FAR_CDECL, rn(shown_record()->token_count), room(RECORD), MEM_SEL_DGROUP);
    }
  if (live_want("053e"))
    for (unsigned i = 0; i < 160; i++) {
      show_any(i);
      DIFF(29, 0x053e, FAR_CDECL, (uint16_t)(i % 10 == 0 ? 30000 : i % 10 == 1 ? g_battle_phase : (int)rn(24) - 1));
    }
  if (live_want("0f74"))
    for (unsigned i = 0; i < 300; i++) {
      show_any(i);
      uint16_t which = (uint16_t)rn(shown_record()->token_count), r = room(RECORD);
      const struct BattleStep *step = LIN(g_battle_step);
      if (i % 2 && step->hit_count > 0) which = ((const struct BattleHit *)(step + 1))[rn(step->hit_count)].stack;
      if (i % 9 == 0) live_stack(which)->damage = 0xffff;
      DIFF(29, 0x0f74, FAR_CDECL, which, i % 7 ? r : 0, i % 5 ? r + 4 : 0, i % 6 ? r + 6 : 0, i % 8 ? r + 10 : 0);
    }
  if (live_want("251e"))
    for (unsigned i = 0; i < 24; i++) {
      DS_W(room(CLOCK)) = (uint16_t)rn(300);
      DIFF(29, 0x251e, FAR_CDECL, (uint16_t)(i % 4 == 3 ? 0 : i % 4 == 2 ? -5 : (int)rn(6000)));
    }
  if (live_want("2e96"))
    for (unsigned i = 0; i < 12; i++) {
      show(i % BATTLES, i % 3 == 0 ? -1 : i % 3 == 1 ? 1 : 30000);
      DIFF(29, 0x2e96, FAR_CDECL);
    }
}

static void drawings(void)
{
  for (unsigned large = 0; large < 2; large++) {
    set_size(large);
    if (live_want("256a"))
      for (unsigned i = 0; i < 260; i++) {
        show_any(i);
        g_battle_animated = i % 3 != 0;
        DS_W(room(CLOCK)) = (uint16_t)rn(300);
        DIFF(29, 0x256a, FAR_CDECL, g_dc);
      }
    if (live_want("1164"))
      for (unsigned i = 0; i < 200; i++) {
        show_any(i);
        if (i % 25 == 3) player_row(1)->record_flags = (uint8_t)rn(256);
        g_battle_animated = i % 7 == 0;
        unsigned first = rn(100);
        if (i % 4 == 3) DIFF(29, 0x1164, FAR_CDECL, g_dc, first, first + rn(100 - first));
        else DIFF(29, 0x1164, FAR_CDECL, i % 3 ? 0 : g_dc, (uint16_t)(i % 2 ? -1 : -2), 0xffff);
      }
  }
  set_size(false);
}

/* ---- the user ---- */

/* What the user does: the number of steps done and there are, and the steps. A menu gets `down` times the key Down and then Return, or Escape. */
struct Script {
  uint16_t done, count, down, choose;
  struct Step { uint16_t message, id; uint32_t at; } steps[MAX_STEPS];
};
static struct Script *script(void) { return LINN(room(SCRIPT)); }
static void add_step(uint16_t message, uint16_t id, uint32_t at)
{
  struct Script *s = script();
  if (s->count < MAX_STEPS) s->steps[s->count++] = (struct Step){message, id, at};
}
static void key(uint16_t vk)
{
  uint32_t now = GetTickCount();
  rt_input_key(vk, 1, 1, now);
  rt_input_key(vk, 1, 0, now + 1);
}
static bool use_menu(void)
{
  UMenuTrackInfo info;
  if (!user_menu_track_info(&info)) return false;
  struct Script *s = script();
  if (s->down > 0) s->down--, key(VK_DOWN);
  else key(s->choose ? VK_RETURN : VK_ESCAPE), s->choose = 0;
  return true;
}
static bool use_viewer(void)
{
  struct Script *s = script();
  if (use_menu()) return true;
  if (DS_W(POPUP) != 0) return PostMessage(DS_W(POPUP), WM_RBUTTONUP, 0, 0) != 0;
  if (g_battle_window == 0) return false;
  if (s->done < s->count) {
    const struct Step *step = &s->steps[s->done];
    PostMessage(g_battle_window, step->message, step->id, step->at);
    if (step->message == WM_LBUTTONDOWN) PostMessage(g_battle_window, WM_LBUTTONUP, 0, step->at);
  } else {
    PostMessage(g_battle_window, WM_COMMAND, s->done % 2 ? OK : CANCEL, 0);
  }
  s->done++;
  return true;
}
static uint32_t in_square(uint8_t square) { return pack(12 + (square & 15) * (g_battle_cell + 3), 13 + (square >> 4) * (g_battle_cell + 3)); }
static uint32_t in_arrow(bool next) { const RECT16 *r = (const RECT16 *)LINN(next ? NEXT_ARROW : BACK_ARROW); return pack(r->left + 3, r->top + 3); }

static void menus(void)
{
  if (!live_want("2c46")) return;
  user_wait_hook = use_viewer;
  for (unsigned i = 0; i < 120; i++) {
    show_any(i);
    empty_queue();
    memset(script(), 0, sizeof(struct Script));
    script()->down = (uint16_t)rn(4);
    script()->choose = i % 4 != 3;
    uint8_t square = i % 10 == 9 ? 0x99 : live_stack(rn(shown_record()->token_count))->square;
    if (i % 30 == 6) { /* more than fits into the menu: 30 stacks with long names and as many again */
      make_battle(g_places[0], 100, 38, 4, 1);
      g_spoilt = true;
      if (i % 60 == 6)
        for (unsigned player = 0; player < PLAYERS; player++)
          for (unsigned n = 0; n < 26; n++) strcpy((char *)design_of(player, n > 15, n > 15 ? n - 16 : n)->name, "A name as long as they can be X");
      show(0, 0);
      square = 0;
      for (unsigned n = 0; n < 38; n++) live_stack(n)->square = 0;
    }
    DIFF(29, 0x2c46, FAR_CDECL, g_window, 40, 50, square);
  }
  user_wait_hook = NULL;
}

static void DIALOG(uint16_t message, uint16_t wParam, uint32_t lParam)
{
  DIFF(29, 0x084e, FAR_PASCAL, g_window, message, wParam, (uint16_t)(lParam >> 16), (uint16_t)lParam);
}
static void hold(uint16_t vk, bool down) { rt_input_key(vk, 1, down, GetTickCount()); }
static void plain_messages(void)
{
  uint32_t record = MK_FP(MEM_SEL_DGROUP, room(RECORD));
  DIALOG(WM_ERASEBKGND, g_dc, 0);
  DIALOG(WM_LBUTTONUP, 0, 0);
  DIALOG(0x222, 0, 0);
  DIALOG(0x19, 0, 0);
  DIALOG(WM_COMMAND, 77, 0);
  DIALOG(WM_COMMAND, 166, 0);
  DIALOG(WM_COMMAND, HELP, 0);
  for (unsigned i = 0; i < 12; i++) {
    show_any(i);
    InvalidateRect(g_window, 0, 1);
    DIALOG(WM_PAINT, 0, 0);
    static const int16_t places[][2] = {{100, 100}, {3, 100}, {9, 8}, {8, 9}, {500, 20}, {20, 7}, {20, 500}, {357, 357}, {358, 20}, {20, 358}, {357, 8}, {9, 357}};
    *(POINT16 *)LIN(record) = (POINT16){places[i][0], places[i][1]};
    ClientToScreen(g_window, record);
    POINT16 at = *(POINT16 *)LIN(record);
    rt_input_mouse(at.x, at.y, 0, i);
    empty_queue();
    DIALOG(WM_SETCURSOR, 0, 0);
  }
}
static void step_buttons(void)
{
  for (unsigned i = 0; i < 100; i++) {
    show_any(i);
    if (i % 5 == 4) show(i % BATTLES, 30000); /* the last phase */
    if (i % 3 == 1 || (i % 6 == 5 && i % 18 != 5)) DS_B(FLAGS) |= 0x20, SetTimer(g_window, 0xa6c, 500, 0);
    if (i % 11 == 0) hold(VK_CONTROL, true);
    if (i % 11 == 1) hold(VK_SHIFT, true);
    empty_queue();
    DIALOG(i % 6 == 5 ? WM_TIMER : WM_COMMAND, (uint16_t)(i % 6 == 5 ? 0xa6c : FIRST + i % 6), 0);
    hold(VK_CONTROL, false);
    hold(VK_SHIFT, false);
    KillTimer(g_window, 0xa6c);
    DS_B(FLAGS) &= (uint8_t)~0x20;
  }
}
static void clicks(void)
{
  user_wait_hook = use_viewer;
  for (unsigned i = 0; i < 140; i++) {
    show_any(i);
    (void)rt_call_orig(29, 0x1164, FAR_CDECL, 3, g_dc, 0xffff, 0xffff); /* places the arrows */
    empty_queue();
    memset(script(), 0, sizeof(struct Script));
    script()->down = (uint16_t)rn(3);
    script()->choose = i % 4 != 3;
    uint8_t square = i % 5 == 0 ? some_square(10) : live_stack(rn(shown_record()->token_count))->square;
    if (i % 5 == 2) square = g_battle_square == 255 ? 0 : g_battle_square;
    uint32_t at = in_square(square);
    if (i % 7 == 5) {
      static const int16_t out[][2] = {{400, 100}, {400, 20}, {3, 3}, {400, 370}, {100, 370}, {-60, 50}, {50, -60}};
      at = pack(out[i / 7 % 7][0], out[i / 7 % 7][1]);
    }
    if (i % 7 == 6) {
      at = in_arrow(i % 2);
      g_battle_playback_speed = (int16_t)((int)rn(9) - 2);
      if (i % 3 == 0) DS_B(FLAGS) |= 0x20;
      PostMessage(g_window, WM_MOUSEMOVE, 1, at);
      PostMessage(g_window, WM_LBUTTONUP, 0, at);
    }
    DIALOG(i % 3 == 2 && i % 7 != 6 ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, 1, at);
    if (DS_W(POPUP) != 0) DestroyWindow(DS_W(POPUP)), DS_W(POPUP) = 0;
    KillTimer(g_window, 0xa6c);
    DS_B(FLAGS) &= (uint8_t)~0x20;
    ReleaseCapture();
  }
  user_wait_hook = NULL;
}
static void dialog_procedure(void)
{
  if (!live_want("084e")) return;
  plain_messages();
  step_buttons();
  clicks();
  for (unsigned large = 0; large < 2; large++) {
    set_size(large);
    show(0, 1);
    DIALOG(WM_INITDIALOG, 0, 0);
  }
  set_size(false);
  DS_B(FLAGS) |= 0x28;
  DIALOG(WM_COMMAND, OK, 0);
  DS_B(FLAGS) &= (uint8_t)~0x28;
  DIALOG(WM_COMMAND, CANCEL, 0);
  DIALOG(WM_DESTROY, 0, 0);
}

static void whole_dialogs(void)
{
  if (!live_want("0000")) return;
  user_wait_hook = use_viewer;
  for (unsigned i = 0; i < 40; i++) {
    all_designs();
    make_battles(i % 2 ? 10 : 3, false);
    empty_queue();
    memset(script(), 0, sizeof(struct Script));
    script()->down = 1;
    script()->choose = i % 2;
    set_size(i % 4 == 1);
    static const uint16_t presses[] = {FORWARD, FORWARD, LAST, BACK, PLAY, FIRST, FORWARD};
    for (unsigned n = 0; n < 8; n++) {
      if (rn(3)) add_step(WM_COMMAND, presses[rn(7)], 0);
      else add_step(rn(2) ? WM_LBUTTONDOWN : WM_RBUTTONDOWN, 1, rn(4) == 0 ? pack(g_battle_board + 40, 150) : in_square(some_square(3)));
      if (rn(3) == 0) add_step(WM_TIMER, 0xa6c, 0);
    }
    uint8_t flags = DS_B(FLAGS);
    DS_B(FLAGS) = (uint8_t)((flags & 0x17) | (i % 4) << 6);
    DIFF(29, 0x0000, FAR_CDECL, i % 13 == 12 ? 7 : 100 + rn(BATTLES));
    DS_B(FLAGS) = flags;
    g_battle_window = 0;
  }
  user_wait_hook = NULL;
}

static void scenarios(void)
{
  DS_W(0x14c) = 0;
  toolhelp_timer_hook = clock_goes_on;
  all_designs();
  make_battles(10, false);
  counts();
  whole_dialogs();
  open_viewer();
  states();
  drawings();
  menus();
  dialog_procedure();
}

int main(void) { return live_main(29, targets, sizeof targets / sizeof targets[0], play, scenarios); }
