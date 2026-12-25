/* Segment 30 (relations, battle plans, who fights whom, what a stack of ships can do, how it moves, fires and is hit, whole battles, their reports, bombs) DIFF against the original machine code.
 * The game is started and plays some turns, so that its windows, planets, fleets and designs are there (see live.h); no test doubles. */
#include "live.h"

#include <stddef.h>

#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "src/pane.h"

static const LiveTarget targets[] = {
    {0x0000, 5}, {0x038e, 5}, {0x049a, 5}, {0x0fe8, 2}, {0x1104, 0}, {0x142c, 2}, {0x14a0, 2}, {0x150c, 2}, {0x158a, 2}, {0x15d2, 2}, {0x15f0, 5}, {0x173e, 2},
    {0x183a, 5}, {0x1ae2, 5}, {0x216e, 8}, {0x23c2, 2}, {0x2408, 4}, {0x24aa, 1}, {0x25ce, 2}, {0x2636, 3}, {0x2770, 2}, {0x27c4, 4}, {0x2c14, 0}, {0x2cb4, 7},
    {0x3122, 2}, {0x315a, 7}, {0x356e, 4}, {0x37f0, 3}, {0x38ea, 3}, {0x3966, 5}, {0x3bdc, 5}, {0x3c7a, 4}, {0x41b4, 6}, {0x4310, 5}, {0x4f0c, 7}, {0x5050, 2},
    {0x5234, 9}, {0x5872, 2}, {0x58c0, 6}, {0x6112, 5}, {0x62bc, 9}, {0x6db6, 3}, {0x6e2a, 0},
};

static void play(void)
{
  live_new_game(3, 0, 41);
  live_play_turns(3, 14);
}

/* Room in DGROUP for the arguments, in the block of live.h. */
enum { TEXT = 0x400, OUT = 0x440, TABLE = 0x480, POSITION = 0x4e0, HEAP = 0x4e8 };
enum { PLAYERS = 3, CHANGED = 0x292c, SHOWN = 0x0dda, EDITED = 0x53b8, KIND = 0x4b74, SALVAGE = 0x5a3e, TOKENS = 0x4d9a, TOKEN_COUNT = 0x5a3a, ME = 0x14c };
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }
static uint16_t lo(uint32_t at) { return (uint16_t)at; }
static uint16_t hi(uint32_t at) { return (uint16_t)(at >> 16); }
static uint32_t pack(uint16_t low, uint16_t high) { return low | (uint32_t)high << 16; }
static uint32_t block_of(uint32_t size) { return GlobalLock(GlobalAlloc(0x42, size)); }
static uint32_t some_fleet(void)
{
  uint32_t at = 0;
  while (at == 0) at = live_fleet(rn(DS_W(DS_FLEET_COUNT)));
  return at;
}

static struct BattlePlan *plan_of(unsigned player, unsigned n) { return (struct BattlePlan *)LIN(DS_D((uint16_t)(DS_BATTLE_PLAN_PTRS + 4 * player))) + n; }

/* ---- designs, fleets and plans ---- */

static uint32_t design_address(unsigned player, bool starbase, unsigned n)
{
  uint32_t table = DS_D((uint16_t)((starbase ? DS_SB_DESIGNS : DS_SHIP_DESIGNS) + 4 * player));
  return table == 0 ? 0 : table + n * sizeof(struct ShipDesign);
}
/* A design that the game could have, with more of the parts that matter in a battle than usual. */
static void make_design(struct ShipDesign *d, bool starbase)
{
  static const struct { uint16_t category, items; } parts[] = {{4, 10}, {8, 12}, {16, 24}, {32, 12}, {64, 15}, {128, 8}, {2048, 17}, {2048, 17}, {4096, 11}, {2, 16}};
  uint16_t hull = (uint16_t)(starbase ? 32 + rn(5) : rn(6) == 0 ? 25 + rn(2) : rn(32));
  const struct HullRecord *h = LIN(rt_call_orig(2, 0x507c, FAR_CDECL, 1, hull));
  memset(d, 0, sizeof *d);
  memcpy(d, h, offsetof(struct ShipDesign, version));
  d->hull = hull;
  bool peaceful = rn(3) == 0;
  for (unsigned s = 0; s < 16; s++) {
    unsigned kind = rn(sizeof parts / sizeof parts[0]);
    if (peaceful && (parts[kind].category & 0x30) != 0) kind = 0;
    d->slots[s] = (struct DesignSlot){parts[kind].category, (uint8_t)rn(parts[kind].items), (uint8_t)rn(5)};
    if (s == 0 && !starbase) d->slots[s] = (struct DesignSlot){1, (uint8_t)rn(16), (uint8_t)(1 + rn(4))};
  }
  d->version = rn(6) == 0 ? 3 : 7;
  d->mass = (uint16_t)rn(rn(2) ? 200 : 1500);
  d->rating = rn(3) == 0 ? rn(20000) : rnd() >> rn(16);
}
static void some_designs(void)
{
  for (unsigned player = 0; player < PLAYERS; player++) {
    for (unsigned n = 0; n < 16; n++) make_design(LIN(design_address(player, false, n)), false);
    for (unsigned n = 0; n < 10 && design_address(player, true, 0) != 0; n++) make_design(LIN(design_address(player, true, n)), true);
    struct Player *p = player_row((uint16_t)player);
    for (unsigned f = 0; f < 6; f++) p->tech_levels[f] = (int8_t)(rn(4) ? 26 : rn(12));
    p->attrs[RACE_ATTR_PRIMARY_TRAIT] = (int8_t)(rn(3) == 0 ? PRIMARY_TRAIT_WAR_MONGER : rn(10));
    if (rn(3) == 0) p->trait_bits ^= 1u << 13;
  }
}
/* Ships in some of the slots, as many as the odds say, and some cargo that fits. */
static void some_ships(struct Fleet *f, unsigned slots)
{
  for (unsigned n = 0; n < 16; n++) f->ship_count[n] = (uint16_t)(rn(16) < slots ? 1 + rn(rn(2) ? 4 : 300) : 0);
  if (slots != 0) f->ship_count[rn(16)] = 1;
  for (unsigned k = 0; k < 4; k++) f->cargo[k] = rn(3) == 0 ? 0 : rn(500);
}
static void some_plans(void)
{
  for (unsigned player = 0; player < PLAYERS; player++) {
    g_battle_plan_counts[player] = 5;
    for (unsigned n = 0; n < 5; n++) {
      struct BattlePlan *p = plan_of(player, n);
      p->flags = (uint8_t)(rn(6) | (rn(2) ? 0x80 : 0));
      p->targets = (uint8_t)(rn(8) | rn(8) << 4);
      p->attack_who = (uint8_t)rn(4 + PLAYERS);
    }
    for (unsigned other = 0; other < PLAYERS; other++) player_row((uint16_t)player)->relations[other] = (uint8_t)rn(3);
  }
}

/* ---- the dialogs ---- */

static uint16_t g_window, g_dc;
static void empty_queue(void)
{
  uint32_t at = MK_FP(MEM_SEL_DGROUP, room(TEXT));
  for (unsigned n = 0; n < 400 && PeekMessage(at, 0, 0, 0, PM_REMOVE); n++) (void)DispatchMessage(at);
}
static void open_dialog(uint16_t template, uint16_t procedure)
{
  g_window = CreateDialog(DS_W(0x54f4), template, DS_W(0x2806), MakeProcInstance(MK_FP(SEG_SEL(30), procedure), DS_W(0x54f4)));
  CHECK(g_window != 0);
  ShowWindow(g_window, SW_SHOW);
  empty_queue();
  g_dc = GetDC(g_window);
}
static void close_dialog(void)
{
  ReleaseDC(g_window, g_dc);
  DestroyWindow(g_window);
  empty_queue();
}
#define RELATIONS(message, wParam, lParam) DIFF(30, 0x0000, FAR_PASCAL, g_window, message, wParam, hi(lParam), lo(lParam))
#define PLAN_NAME(message, wParam, lParam) DIFF(30, 0x038e, FAR_PASCAL, g_window, message, wParam, hi(lParam), lo(lParam))
#define PLANS(message, wParam, lParam) DIFF(30, 0x049a, FAR_PASCAL, g_window, message, wParam, hi(lParam), lo(lParam))
enum { OK = 1, CANCEL = 2, HELP = 0x76, PLAYER_LIST = 0x7d3, FIRST_RELATION = 0x7d4, NAME = 0x10c };
enum { RENAME = 0x41b, NEW = 0x41c, DUMP = 0x41d, LIST = 0x41e, PRIMARY = 0x41f, SECONDARY = 0x420, TACTIC = 0x421, WHO = 0x422, DELETE = 0x817 };

static void relations(void)
{
  if (!live_want("0000")) return;
  for (unsigned i = 0; i < 9; i++) {
    DS_W(ME) = (uint16_t)(i % 3);
    some_plans();
    open_dialog(0x7d8, 0x0000);
    uint16_t list = GetDlgItem(g_window, PLAYER_LIST);
    RELATIONS(WM_INITDIALOG, 0, 0);
    RELATIONS(WM_ERASEBKGND, g_dc, 0);
    InvalidateRect(g_window, 0, 1);
    RELATIONS(WM_PAINT, 0, 0);
    RELATIONS(WM_CTLCOLOR, g_dc, pack(list, 2));
    RELATIONS(WM_CTLCOLOR, g_dc, pack(GetDlgItem(g_window, FIRST_RELATION), 3));
    for (uint16_t line = 0; line < 2; line++) {
      SendMessage(list, LB_SETCURSEL, line, 0);
      RELATIONS(WM_COMMAND, PLAYER_LIST, 0);
      for (uint16_t n = 0; n < 3; n++) RELATIONS(WM_COMMAND, FIRST_RELATION + n, 0);
    }
    RELATIONS(WM_COMMAND, HELP, 0);
    RELATIONS(WM_COMMAND, 77, 0);
    RELATIONS(WM_COMMAND, 3000, 0);
    RELATIONS(WM_TIMER, 0, 0);
    RELATIONS(0x112, 0, 0);
    RELATIONS(0x222, 0, 0);
    for (uint16_t changed = 0; changed < 2; changed++) {
      DS_W(CHANGED) = changed;
      RELATIONS(WM_DESTROY, 0, 0);
    }
    RELATIONS(WM_COMMAND, CANCEL, 0);
    DS_W(CHANGED) = 0;
    close_dialog();
  }
  DS_W(ME) = 0;
}

static void plan_name(void)
{
  if (!live_want("038e")) return;
  *(struct BattlePlan *)LINN(EDITED) = *plan_of(0, 1);
  open_dialog(0x7e3, 0x038e);
  PLAN_NAME(WM_INITDIALOG, 0, 0);
  PLAN_NAME(WM_ERASEBKGND, g_dc, 0);
  PLAN_NAME(WM_CTLCOLOR, g_dc, pack(GetDlgItem(g_window, NAME), 6));
  PLAN_NAME(WM_CTLCOLOR, g_dc, pack(GetDlgItem(g_window, NAME), 1));
  PLAN_NAME(WM_COMMAND, HELP, 0);
  PLAN_NAME(WM_COMMAND, 77, 0);
  PLAN_NAME(WM_TIMER, 0, 0);
  strcpy((char *)LINN(room(TEXT)), "A plan");
  SetDlgItemText(g_window, NAME, MK_FP(MEM_SEL_DGROUP, room(TEXT)));
  DS_W(CHANGED) = 0;
  PLAN_NAME(WM_COMMAND, CANCEL, 0);
  PLAN_NAME(WM_COMMAND, OK, 0);
  close_dialog();
}

/* The question of a message box gets its first button (yes) or its second one; the dialog for a name gets a name, and OK or Cancel. */
enum { SAY_YES = 0x4f0 };
static bool answer(void)
{
  HWND16 box;
  int buttons, first;
  RECT16 places[3], icon, text;
  uint16_t ids[3];
  bool yes = DS_W(room(SAY_YES)) != 0;
  if (user_msgbox_info(&box, &buttons, places, ids, &first, &icon, &text)) {
    if ((first == 0) != (yes || buttons == 1)) PostMessage(box, WM_KEYDOWN, VK_TAB, 0);
    return PostMessage(box, WM_KEYDOWN, VK_RETURN, 0) != 0;
  }
  uint16_t dialog = GetActiveWindow();
  if (dialog == 0 || GetDlgItem(dialog, NAME) == 0) return false;
  strcpy((char *)LINN(room(TEXT)), "Other name");
  if (yes) SetDlgItemText(dialog, NAME, MK_FP(MEM_SEL_DGROUP, room(TEXT)));
  return PostMessage(dialog, WM_COMMAND, yes ? OK : CANCEL, 0) != 0;
}
static uint32_t tell(uint16_t message, uint16_t wParam) { return rt_call_orig(30, 0x049a, FAR_PASCAL, 5, g_window, message, wParam, 0, 0); }
static void choose(uint16_t id, uint16_t line) { SendMessage(GetDlgItem(g_window, (int16_t)id), CB_SETCURSEL, line, 0); }
static void show_plan(uint16_t line)
{
  choose(LIST, line);
  DS_W(CHANGED) = 0;
  DS_W(SHOWN) = 0xffff;
  (void)tell(WM_COMMAND, LIST);
}

static void plans(void)
{
  if (!live_want("049a")) return;
  static const char *const names[] = {"Plan", "Plan (2)", "Plan (9)", "Plan (x)", "Plan x2)", "A plan with a very long name", "", "A plan with a long name (3)", "Plan 2)"};
  user_wait_hook = answer;
  for (unsigned i = 0; i < 45; i++) {
    uint8_t game_flags = DS_B(0x80), ui_flags = DS_B(0x791);
    DS_W(ME) = (uint16_t)(i % 3);
    some_plans();
    DS_B(0x80) = (uint8_t)((game_flags & ~4) | (i % 5 == 4 ? 4 : 0)); /* a game for one person */
    for (unsigned n = 0; n < 5; n++) strcpy((char *)plan_of(DS_W(ME), n)->name, names[(i + n) % 9]);
    for (unsigned f = 0; f < DS_W(DS_FLEET_COUNT) && live_fleet(f) != 0; f++) ((struct Fleet *)LIN(live_fleet(f)))->battle_plan = (uint8_t)rn(i % 2 ? 5 : 3);
    DS_W(KIND) = (uint16_t)(1 + i % 2);
    ((struct Fleet *)LINN(DS_CURRENT_FLEET))->battle_plan = (uint8_t)rn(5);
    open_dialog(0x7dd, 0x049a);
    DS_W(room(SAY_YES)) = i % 3 != 2;
    if (i % 7 == 6) DS_B(0x791) |= 8;
    PLANS(WM_INITDIALOG, 0, 0);
    DS_B(0x791) = ui_flags;
    PLANS(WM_ERASEBKGND, g_dc, 0);
    PLANS(WM_CTLCOLOR, g_dc, pack(GetDlgItem(g_window, TACTIC), 1));
    PLANS(WM_CTLCOLOR, g_dc, pack(GetDlgItem(g_window, NEW), 3));
    PLANS(WM_TIMER, 0, 0);
    PLANS(WM_COMMAND, HELP, 0);
    PLANS(WM_COMMAND, 77, 0);
    show_plan((uint16_t)(i % 5));
    static const uint16_t lists[] = {PRIMARY, SECONDARY, TACTIC, WHO};
    for (unsigned n = 0; n < 4; n++) {
      choose(lists[n], (uint16_t)rn(n == 2 ? 6 : n == 3 && (DS_B(0x80) & 4) ? 1 : n == 3 ? 6 : 8));
      PLANS(WM_COMMAND, lists[n], 0);
    }
    CheckDlgButton(g_window, DUMP, (uint16_t)(i % 2));
    PLANS(WM_COMMAND, DUMP, 0);
    for (uint16_t changed = 0; changed < 2; changed++) {
      show_plan((uint16_t)(i % 5));
      DS_W(CHANGED) = changed;
      PLANS(WM_COMMAND, LIST, 0);
      choose(LIST, (uint16_t)((i + 1) % 5));
      PLANS(WM_COMMAND, LIST, 0);
      show_plan((uint16_t)(i % 5));
      DS_W(CHANGED) = changed;
      PLANS(WM_COMMAND, RENAME, 0);
      show_plan((uint16_t)(i % 5));
      if (i % 11 == 10) g_battle_plan_counts[DS_W(ME)] = 15;
      DS_W(CHANGED) = changed;
      PLANS(WM_COMMAND, NEW, 0);
      g_battle_plan_counts[DS_W(ME)] = 5;
      show_plan((uint16_t)(1 + i % 4));
      DS_W(CHANGED) = changed;
      PLANS(WM_COMMAND, DELETE, 0);
      show_plan((uint16_t)(i % 5));
      DS_W(CHANGED) = changed;
      PLANS(WM_COMMAND, changed ? OK : CANCEL, 0);
    }
    close_dialog();
    DS_B(0x80) = game_flags;
  }
  user_wait_hook = NULL;
  DS_W(ME) = 0;
  DS_W(CHANGED) = 0;
}

static void deleted_plans(void)
{
  if (!live_want("0fe8")) return;
  user_wait_hook = answer;
  for (unsigned i = 0; i < 60; i++) {
    DS_W(ME) = (uint16_t)(i % 3);
    some_plans();
    for (unsigned f = 0; f < DS_W(DS_FLEET_COUNT) && live_fleet(f) != 0; f++) ((struct Fleet *)LIN(live_fleet(f)))->battle_plan = (uint8_t)rn(1 + i % 5);
    DS_W(room(SAY_YES)) = i % 4 != 0;
    DIFF(30, 0x0fe8, FAR_CDECL, 1 + rn(4), i % 5 != 0);
  }
  user_wait_hook = NULL;
  DS_W(ME) = 0;
}

/* ---- turns ---- */

static void bad_keys(void)
{
  if (!live_want("1104")) return;
  for (unsigned i = 0; i < 150; i++) {
    for (uint16_t p = 0; p < PLAYERS; p++) player_row(p)->turn_flags = (uint16_t)(i % 25 == 24 || rn(3) == 0 ? 3 : 7);
    DS_W(0x82) = (uint16_t)(i % 15 == 14 ? 9 : 10 + rn(3));
    for (unsigned f = 0; f < DS_W(DS_FLEET_COUNT) && live_fleet(f) != 0; f++) {
      struct Fleet *fleet = LIN(live_fleet(f));
      fleet->flags = (uint8_t)(rn(6) == 0 ? 4 : 0);
      for (unsigned k = 0; k < 3; k++) fleet->cargo[k] = rn(3) == 0 ? rn(8) : rn(2) ? 0 : rn(5000);
    }
    for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) {
      struct Planet *p = (struct Planet *)live_planet(n);
      if (rn(3)) p->installations = (p->installations & 0xfff000ff) | (rn(3) ? rn(1000) : rn(3)) << 8;
      for (unsigned k = 0; k < 3; k++) p->surface_cargo[k] = rn(4) == 0 ? rn(20) : rn(4) ? rn(9000) : rn(900000);
    }
    DS_D(0x151e) = rnd() | 1;
    DIFF(30, 0x1104, FAR_CDECL);
  }
  for (uint16_t p = 0; p < PLAYERS; p++) player_row(p)->turn_flags = 0;
}

/* ---- designs and fleets ---- */

static uint32_t g_tokens;
/* A token of ships, or of a starbase of a player who has designs for one. */
static uint32_t some_token(void)
{
  uint32_t at = g_tokens + rn(20) * sizeof(struct BattleToken);
  struct BattleToken *t = LIN(at);
  for (unsigned k = 0; k < sizeof *t; k++) ((uint8_t *)t)[k] = (uint8_t)rnd();
  t->owner = (uint8_t)rn(PLAYERS);
  bool base = rn(3) == 0 && design_address(t->owner, true, 0) != 0;
  t->kind = base ? 1 : 2;
  t->design_slot = (uint8_t)(base ? 16 + rn(10) : rn(16));
  t->initiative = (uint8_t)rn(50);
  if (rn(3) == 0) t->shields = (uint16_t)rn(3);
  return at;
}

static void designs(void)
{
  for (unsigned i = 0; i < 400; i++) {
    if (i % 4 == 0) some_designs();
    uint32_t at = some_fleet();
    struct Fleet *f = LIN(at);
    some_ships(f, i % 3 == 0 ? 1 : rn(6));
    if (live_want("142c")) DIFF(30, 0x142c, FAR_CDECL, lo(at), hi(at));
    if (live_want("150c")) DIFF(30, 0x150c, FAR_CDECL, lo(at), hi(at));
    unsigned player = rn(PLAYERS), slot = rn(16);
    uint32_t design = design_address(player, false, slot);
    struct ShipDesign *d = LIN(design);
    if (live_want("14a0")) DIFF(30, 0x14a0, FAR_CDECL, lo(design), hi(design));
    if (live_want("158a")) DIFF(30, 0x158a, FAR_CDECL, lo(design), hi(design));
    if (live_want("15d2")) DIFF(30, 0x15d2, FAR_CDECL, lo(design), hi(design));
    DS_W(ME) = (uint16_t)player;
    if (live_want("2636")) DIFF(30, 0x2636, FAR_CDECL, lo(design), hi(design), i % 5 ? room(OUT) : 0);
    if (i % 40 == 39) d->slot_count = 0;
    if (live_want("216e")) DIFF(30, 0x216e, FAR_CDECL, 0, 0, 0, 0, 0, 0, lo(design), hi(design));
    uint32_t token = some_token(), other = some_token();
    some_plans();
    f->battle_plan = (uint8_t)rn(5);
    if (live_want("15f0")) DIFF(30, 0x15f0, FAR_CDECL, lo(token), hi(token), lo(at), hi(at), slot);
    if (live_want("216e")) {
      f->ship_count[slot] = (uint16_t)(1 + rn(9));
      uint32_t capacity = rt_call_orig(10, 0x292a, FAR_CDECL, 3, lo(at), hi(at), 2);
      for (unsigned k = 0; k < 4; k++) f->cargo[k] = capacity / 4 == 0 ? 0 : rn(capacity / 4);
      DIFF(30, 0x216e, FAR_CDECL, lo(at), hi(at), slot, lo(token), hi(token), i % 2, 0, 0);
    }
    if (live_want("23c2")) DIFF(30, 0x23c2, FAR_CDECL, lo(token), hi(token));
    if (live_want("2408")) {
      struct ShipDesign *a = LIN(rt_call_orig(30, 0x23c2, FAR_CDECL, 2, lo(token), hi(token)));
      struct ShipDesign *b = LIN(rt_call_orig(30, 0x23c2, FAR_CDECL, 2, lo(other), hi(other)));
      if (i % 3 != 0) b->rating = a->rating - rn(i % 3 == 1 ? 400 : 9000);
      DIFF(30, 0x2408, FAR_CDECL, lo(token), hi(token), lo(other), hi(other));
    }
    if (live_want("25ce")) DIFF(30, 0x25ce, FAR_CDECL, lo(token), hi(token));
    if (live_want("2770")) DIFF(30, 0x2770, FAR_CDECL, lo(token), hi(token));
    if (live_want("27c4")) {
      struct ShipDesign *own = LIN(rt_call_orig(30, 0x23c2, FAR_CDECL, 2, lo(token), hi(token)));
      if (i % 20 == 19) { /* shields that do not fit into a word */
        for (unsigned s = 1; s < 16; s++) own->slots[s] = (struct DesignSlot){4, 9, 250};
        own->slot_count = 16;
      }
      memset(LINN(room(TABLE)), 0, 64);
      DS_W(room(OUT)) = 0;
      DIFF(30, 0x27c4, FAR_CDECL, lo(token), hi(token), room(OUT), room(TABLE));
      if (i % 20 == 19) make_design(own, ((struct BattleToken *)LIN(token))->kind == 1);
    }
    DS_W(ME) = 0;
  }
}

static void token_order(void)
{
  if (!live_want("2c14")) return;
  uint32_t tokens = DS_D(TOKENS);
  DS_D(TOKENS) = g_tokens;
  for (unsigned i = 0; i < 20; i++) {
    for (unsigned n = 0; n < 40 * sizeof(struct BattleToken); n++) ((uint8_t *)LIN(g_tokens))[n] = (uint8_t)rnd();
    DS_W(TOKEN_COUNT) = (uint16_t)(i < 3 ? i : rn(40));
    DIFF(30, 0x2c14, FAR_CDECL);
  }
  DS_D(TOKENS) = tokens;
}

/* ---- salvage ---- */

static void salvage(void)
{
  uint32_t minerals = block_of(16);
  for (unsigned i = 0; i < 120; i++) {
    uint32_t amounts[3];
    for (unsigned k = 0; k < 3; k++) amounts[k] = i % 6 == 5 ? 0 : rn(3) == 0 ? 0 : rn(i % 4 == 0 ? 90000 : 3000);
    memcpy(LIN(minerals), amounts, sizeof amounts);
    DS_D(room(POSITION)) = i % 20 == 19 ? planet_position((uint16_t)rn(DS_W(0x7a))) : pack((uint16_t)(1001 + 2 * rn(150)), (uint16_t)(1003 + rn(300)));
    DS_D(room(HEAP)) = 0;
    if (i % 3 == 0) {
      uint32_t heap = rt_call_orig(33, 0x0000, FAR_CDECL, 2, 1, 1);
      CHECK(heap != 0);
      struct MapObject *o = LIN(heap);
      o->packet_size = (uint16_t)(rn(3000) | rn(4) << 14);
      for (unsigned k = 0; k < 3; k++) o->minerals[k] = (int16_t)rn(9000);
      DS_D(room(HEAP)) = heap;
    }
    if (live_want("183a")) DIFF(30, 0x183a, FAR_CDECL, room(HEAP), lo(minerals), hi(minerals), rn(PLAYERS), room(POSITION));
    uint32_t at = some_fleet();
    struct Fleet *f = LIN(at);
    some_plans();
    f->battle_plan = (uint8_t)rn(5);
    for (unsigned k = 0; k < 3; k++) f->cargo[k] = amounts[k];
    f->planet_id = i % 2 ? 0xffff : ((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id;
    DS_D(SALVAGE) = 0;
    if (live_want("173e")) DIFF(30, 0x173e, FAR_CDECL, lo(at), hi(at));
    if (rn(4) == 0) g_map_object_count = 0;
  }
}

/* ---- battles ---- */

/* Some fleets come together at one place, in a ring; the first of them is the result. */
static uint32_t gather(unsigned most, unsigned slots)
{
  uint32_t first = 0, last = 0;
  struct Planet *planet = (struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT)));
  bool in_space = rn(3) == 0;
  if (rn(3)) planet->owner = (uint16_t)rn(PLAYERS);
  if (planet->owner != 0xffff && design_address(planet->owner, true, 0) != 0 && rn(3)) planet->flags |= 2;
  else planet->flags &= (uint8_t)~2;
  planet->starbase = (planet->starbase & ~15u) | rn(10);
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT) && live_fleet(n) != 0; n++) {
    struct Fleet *f = LIN(live_fleet(n));
    f->next = 0;
    f->flags &= 0xe2;
    f->state_flags &= ~0x800000u;
  }
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT) && live_fleet(n) != 0 && most > 0; n++) {
    uint32_t at = live_fleet(n);
    struct Fleet *f = LIN(at);
    if (most < 20 && rn(3)) continue;
    some_ships(f, slots);
    f->battle_plan = (uint8_t)rn(5);
    f->flags |= (uint8_t)(rn(12) == 0 ? 4 : 0);
    f->planet_id = in_space ? 0xffff : planet->id;
    f->xy = in_space ? 0x04330433 : planet_position(planet->id);
    if (first == 0) first = at;
    else ((struct Fleet *)LIN(last))->next = at;
    last = at;
    most--;
  }
  if (first != 0) ((struct Fleet *)LIN(last))->next = first;
  return first;
}
/* The word of the stack that 30:0x1ae2 reads before it sets it: the number of a player, as the search before it leaves there. The arguments, the return
 * address, the saved BP and the local are below the top of the stack. */
static void leave_last_player(uint16_t player) { DS_W((uint16_t)(harness_stack_top() - 5 * 2 - 4 - 2 - 12)) = player; }

static void sides(void)
{
  if (!live_want("1ae2")) return;
  for (unsigned i = 0; i < 400; i++) {
    if (i % 10 == 0) some_designs();
    some_plans();
    uint32_t at = gather(i % 8 == 7 ? 400 : 1 + rn(8), i % 8 == 7 ? (i % 16 == 15 ? 16 : 8) : 1 + rn(4));
    if (at == 0) continue;
    leave_last_player((uint16_t)rn(PLAYERS));
    DIFF(30, 0x1ae2, FAR_CDECL, lo(at), hi(at), room(TABLE), room(OUT), room(OUT) + 2);
  }
}

static void all_battles(void)
{
  if (!live_want("24aa")) return;
  LIVE_FOR(0x24aa, 0, 0) DIFF(30, 0x24aa, FAR_CDECL, LA1);
  LIVE_FOR(0x24aa, 6, LM_FLEETS) {
    some_plans();
    /* The fleets of all players meet at a few places. */
    struct Fleet *meeting = LIN(some_fleet());
    uint32_t xy = meeting->xy;
    uint16_t planet = meeting->planet_id;
    for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT) && live_fleet(n) != 0; n++) {
      struct Fleet *f = LIN(live_fleet(n));
      if (live_rep == 0 || rn(3)) continue;
      f->xy = xy;
      f->planet_id = planet;
    }
    DIFF(30, 0x24aa, FAR_CDECL, LA1);
  }
}
/* More room in the block of live.h: the lost ships of each design, a fleet, and the numbers that the functions change. */
enum { LOSSES = 0x500, LOST_FLEET = 0x700, AMOUNT = 0x780, SHOTS = 0x788, SQUARE = 0x790 };
enum { BATTLES_END = 0x0dc0, LOSSES_AT = 0x5506 };

/* What the game itself has asked for. */
static void recorded(void)
{
  if (live_want("150c")) LIVE_FOR(0x150c, 1, LM_FLEETS) DIFF(30, 0x150c, FAR_CDECL, LA2);
  if (live_want("158a")) LIVE_FOR(0x158a, 0, 0) DIFF(30, 0x158a, FAR_CDECL, LA2);
  if (live_want("15f0")) LIVE_FOR(0x15f0, 0, 0) DIFF(30, 0x15f0, FAR_CDECL, LA5);
  if (live_want("173e")) LIVE_FOR(0x173e, 0, 0) DIFF(30, 0x173e, FAR_CDECL, LA2);
  if (live_want("183a")) LIVE_FOR(0x183a, 0, 0) DIFF(30, 0x183a, FAR_CDECL, LA5);
  if (live_want("1ae2")) LIVE_FOR(0x1ae2, 1, LM_FLEETS) DIFF(30, 0x1ae2, FAR_CDECL, LA5);
  if (live_want("216e")) LIVE_FOR(0x216e, 0, 0) DIFF(30, 0x216e, FAR_CDECL, LA8);
  if (live_want("27c4")) LIVE_FOR(0x27c4, 0, 0) DIFF(30, 0x27c4, FAR_CDECL, LA4);
  if (live_want("2cb4")) LIVE_FOR(0x2cb4, 0, 0) DIFF(30, 0x2cb4, FAR_CDECL, LA7);
  if (live_want("356e")) LIVE_FOR(0x356e, 0, 0) DIFF(30, 0x356e, FAR_CDECL, LA4);
  if (live_want("3966")) LIVE_FOR(0x3966, 0, 0) DIFF(30, 0x3966, FAR_CDECL, LA5);
  if (live_want("3c7a")) LIVE_FOR(0x3c7a, 0, 0) DIFF(30, 0x3c7a, FAR_CDECL, LA4);
  if (live_want("6112")) LIVE_FOR(0x6112, 2, 0) DIFF(30, 0x6112, FAR_CDECL, LA5);
  if (live_want("6e2a")) LIVE_FOR(0x6e2a, 0, 0) DIFF(30, 0x6e2a, FAR_CDECL);
  /* The table of the lost ships is on the stack of the function that is not there in a replay. */
  if (live_want("62bc")) LIVE_FOR(0x62bc, 0, 0) DIFF(30, 0x62bc, FAR_CDECL, LA(0), LA(1), LA(2), LA(3), room(LOSSES), LA(5), LA(6), LA(7), LA(8));
  if (live_want("4310")) LIVE_FOR(0x4310, 0, 0) {
    DS_W(LOSSES_AT) = room(LOSSES);
    DIFF(30, 0x4310, FAR_CDECL, LA5);
  }
}

/* ---- the battle itself ---- */

static uint32_t g_recording;

static struct BattleToken *token_row(unsigned n) { return (struct BattleToken *)LIN(g_tokens) + n; }
static uint32_t token_address(unsigned n) { return g_tokens + (uint32_t)(n * sizeof(struct BattleToken)); }
static uint32_t fleet_of(const struct BattleToken *t) { return rt_call_orig(7, 0x14a8, FAR_CDECL, 1, t->object_id); }

/* Fleets meet and get their tokens from the original code; the result is the first fleet, or 0. */
static uint32_t muster(unsigned i)
{
  some_designs();
  for (uint16_t p = 0; p < PLAYERS; p++)
    if (rn(3) == 0) player_row(p)->trait_bits ^= 1u << 12;
  some_plans();
  uint32_t at = gather(2 + rn(i % 5 == 0 ? 12 : 5), 1 + rn(5));
  if (at == 0) return 0;
  uint16_t place = ((struct Fleet *)LIN(at))->planet_id;
  if (place != 0xffff) {
    struct Planet *planet = LIN(rt_call_orig(7, 0x01e4, FAR_CDECL, 1, place));
    planet->starbase_low = (uint16_t)((planet->starbase_low & 15) | (rn(2) ? 0 : 1 + rn(499)) << 4);
  }
  uint32_t fleet = at;
  do {
    struct Fleet *f = LIN(fleet);
    f->flags |= (uint8_t)(rn(8) ? 1 : 0);
    if (rn(12) == 0) f->state_flags |= 0x800000u;
    for (unsigned n = 0; n < 16; n++) f->damage[n] = (uint16_t)(rn(2) ? 0 : (1 + rn(100)) | (1 + rn(499)) << 7);
    uint32_t capacity = rt_call_orig(10, 0x292a, FAR_CDECL, 3, lo(fleet), hi(fleet), 2);
    for (unsigned k = 0; k < 4; k++) f->cargo[k] = capacity / 4 == 0 || rn(3) == 0 ? 0 : rn(capacity / 4);
    fleet = f->next;
  } while (fleet != at);
  DS_D(BATTLES_END) = g_recording;
  DS_D(SALVAGE) = 0;
  DS_W(LOSSES_AT) = room(LOSSES);
  memset(LINN(room(LOSSES)), 0, 512);
  memset(LINN(room(TABLE)), 0, 64);
  memset(LIN(g_tokens), 0, 256 * sizeof(struct BattleToken));
  if (rn(4) == 0) g_map_object_count = 0;
  return at;
}
static void make_tokens(uint32_t at, uint16_t players)
{
  unsigned count = 0;
  for (uint16_t p = players; p != 0; p >>= 1) count += p & 1;
  uint16_t row = (uint16_t)(count * (count - 1) / 2);
  if (live_want("2cb4")) DIFF(30, 0x2cb4, FAR_CDECL, lo(at), hi(at), row, players, room(TABLE), room(OUT), room(OUT) + 2);
  DS_D(BATTLES_END) = g_recording;
  (void)rt_call_orig(30, 0x2cb4, FAR_CDECL, 7, lo(at), hi(at), row, players, room(TABLE), room(OUT), room(OUT) + 2);
  DS_D(BATTLES_END) = g_recording + 6;
}
/* The middle of the battle: the tokens have moved, some are gone, and some have lost their shields. */
static void stir_tokens(unsigned i)
{
  for (unsigned n = 0; n < DS_W(TOKEN_COUNT); n++) {
    struct BattleToken *t = token_row(n);
    if (rn(6)) t->square = i % 3 == 0 ? (uint8_t)(rn(10) << 4 | rn(10)) : (uint8_t)((3 + rn(4)) << 4 | (3 + rn(4)));
    if (rn(12) == 0) t->flags &= (uint16_t)~1u;
    if (t->kind != 1) t->flags = (uint16_t)((t->flags & 0x3fff) | rn(4) << 14);
    if (rn(3) == 0) t->shields = (uint16_t)(rn(2) ? 0 : rn(60));
    if (rn(6) == 0) t->tactic_and_role = (uint8_t)((t->tactic_and_role & 0xf0) | rn(6));
  }
}
static void damage_tokens(void)
{
  static const uint8_t effects[] = {1, 2, 4, 0x84};
  for (unsigned k = 0; k < 6; k++) {
    unsigned n = rn(DS_W(TOKEN_COUNT));
    uint32_t at = token_address(n);
    struct BattleToken *t = LIN(at);
    if ((t->flags & 1) == 0 || t->ship_count == 0) continue;
    if (live_want("41b4")) DIFF(30, 0x41b4, FAR_CDECL, k == 5 ? 0 : 1 + rn(rn(2) ? 200 : 3000), 0, lo(at), hi(at), k == 4 ? 0 : 1 + rn(100), rn(3) ? rn(100) : 0);
    if (live_want("5234")) {
      uint32_t strength = 20 + t->shields * (uint32_t)t->ship_count, damage = rn(5) == 0 ? 0 : rn(1 + strength * (1 + rn(3)));
      DS_D(room(AMOUNT)) = damage;
      DS_D(room(SHOTS)) = 1 + rn(rn(2) ? 8 : 400);
      DS_D(BATTLES_END) = g_recording + 6;
      if (rn(20) == 0) for (unsigned d = 0; d < 256; d++) DS_W(room(LOSSES) + 2 * d) = 0x1fff;
      uint32_t more = rn(2) ? 0 : 1 + rn(rn(3) ? 100 : 60000);
      DIFF(30, 0x5234, FAR_CDECL, lo(at), hi(at), n, room(AMOUNT), lo(more), hi(more), effects[rn(4)], more == 0 && rn(2), more != 0 && rn(4) ? room(SHOTS) : 0);
    }
  }
}
static void lose_some(void)
{
  if (!live_want("4f0c") && !live_want("5050")) return;
  for (unsigned n = 0; n < DS_W(TOKEN_COUNT) && n < 8; n++) {
    struct BattleToken *t = token_row(n);
    if (t->kind == 1 || t->ship_count == 0 || (t->flags & 1) == 0) continue;
    uint32_t fleet = fleet_of(t), at = token_address(n);
    struct Fleet *f = LIN(fleet);
    if ((f->flags & 4) != 0 || f->ship_count[t->design_slot] != t->ship_count) continue;
    if (live_want("5050")) {
      memcpy(LINN(room(LOST_FLEET)), f, sizeof *f);
      DS_D(room(HEAP)) = 0;
      DIFF(30, 0x5050, FAR_CDECL, room(LOST_FLEET), room(HEAP));
    }
    uint16_t lost = (uint16_t)(rn(8) == 0 ? 0 : rn(2) ? t->ship_count : 1 + rn(t->ship_count));
    if (live_want("4f0c")) DIFF(30, 0x4f0c, FAR_CDECL, lo(at), hi(at), lost, t->design_slot, lo(fleet), hi(fleet), rn(4) != 0);
  }
}
static void think(uint16_t enemies)
{
  for (unsigned k = 0; k < 5; k++) {
    unsigned n = rn(DS_W(TOKEN_COUNT));
    uint32_t at = token_address(n), other = token_address(rn(DS_W(TOKEN_COUNT)));
    struct BattleToken *t = LIN(at);
    uint8_t square = (uint8_t)(rn(10) << 4 | rn(10));
    if (live_want("315a")) DIFF(30, 0x315a, FAR_CDECL, lo(at), hi(at), t->square, rn(3) ? t->square : square, lo(other), hi(other), rn(2));
    if (live_want("356e")) DIFF(30, 0x356e, FAR_CDECL, lo(at), hi(at), enemies, room(SQUARE));
    if (live_want("37f0")) DIFF(30, 0x37f0, FAR_CDECL, lo(at), hi(at), enemies);
    if (live_want("38ea")) DIFF(30, 0x38ea, FAR_CDECL, lo(other), hi(other), rn(9));
    if (live_want("3966")) DIFF(30, 0x3966, FAR_CDECL, lo(at), hi(at), square, rn(2), enemies);
    if (live_want("3c7a")) {
      DIFF(30, 0x3c7a, FAR_CDECL, lo(at), hi(at), rn(8), enemies);
      if (k == 0) {
        for (unsigned m = 0; m < DS_W(TOKEN_COUNT); m++) token_row(m)->weapon_ranges = 0xff; /* nobody can shoot: all squares are equal */
        DIFF(30, 0x3c7a, FAR_CDECL, lo(at), hi(at), 1, enemies);
      }
    }
  }
}
static void fire(uint16_t enemies)
{
  if (!live_want("4310")) return;
  for (unsigned k = 0; k < 12; k++) {
    unsigned n = rn(DS_W(TOKEN_COUNT));
    struct BattleToken *t = token_row(n);
    if ((t->flags & 1) == 0 || t->ship_count == 0 || t->first_initiative == 0xff) continue;
    memset(LIN(g_recording), 0, 6);
    DS_D(BATTLES_END) = g_recording + 6;
    uint16_t initiative = rn(3) ? t->first_initiative : rn(2) ? t->last_initiative : (uint16_t)rn(64);
    DIFF(30, 0x4310, FAR_CDECL, n, initiative, lo(g_recording), hi(g_recording), enemies);
  }
}
static void battle(void)
{
  g_recording = block_of(0xf000);
  uint32_t tokens = DS_D(TOKENS), recording = DS_D(BATTLES_END);
  for (unsigned i = 0; i < 1500; i++) {
    uint8_t a = (uint8_t)rnd(), b = (uint8_t)rnd();
    if (live_want("3122")) DIFF(30, 0x3122, FAR_CDECL, a, b);
    uint32_t done = rn(4) == 0 ? 0 : rn(100000), taken = rn(4) == 0 ? 0 : rn(rn(2) ? 100000 : 9000000);
    if (live_want("3bdc")) DIFF(30, 0x3bdc, FAR_CDECL, lo(done), hi(done), lo(taken), hi(taken), rn(7));
  }
  static const char *const names[] = {"2cb4", "315a", "356e", "37f0", "38ea", "3966", "3c7a", "41b4", "4310", "4f0c", "5050", "5234"};
  bool wanted = false;
  for (unsigned n = 0; n < sizeof names / sizeof names[0]; n++) wanted |= live_want(names[n]);
  DS_D(TOKENS) = g_tokens;
  for (unsigned i = 0; wanted && i < 400; i++) {
    uint32_t at = muster(i);
    if (at == 0) continue;
    make_tokens(at, (uint16_t)(i % 7 == 6 ? 3 : 7));
    if (DS_W(TOKEN_COUNT) == 0) continue;
    stir_tokens(i);
    uint16_t enemies = (uint16_t)(rn(5) ? 7 : 1 + rn(7));
    think(enemies);
    lose_some();
    make_tokens(at, 7);
    if (DS_W(TOKEN_COUNT) == 0) continue;
    stir_tokens(i);
    fire(enemies);
    damage_tokens();
  }
  DS_D(TOKENS) = tokens;
  DS_D(BATTLES_END) = recording;
}

/* ---- whole battles, what follows them, and bombs ---- */

enum { MESSAGES_USED = 0x0ab0, LEFT_OUT = 0x268c, LOOT_LEVELS = 0x27d6, LOOT_PARTS = 0x27dc, STARBASE_DESTROYED = 0x0dce, STARBASE_DAMAGED = 0x0dd0 };
enum { RECORDINGS = 0x0dbc, RECORDINGS_OF_TURN = 0x0dc4, GAME_FLAGS = 0x80, WHOLE_BLOCK = 0xffc8 };

static void some_loot(void)
{
  for (unsigned n = 0; n < 6; n++) DS_B((uint16_t)(LOOT_LEVELS + n)) = (uint8_t)(rn(3) ? 0 : rn(27));
  for (unsigned n = 0; n < 13; n++) DS_B((uint16_t)(LOOT_PARTS + n)) = (uint8_t)(rn(3) ? 0 : rn(101));
}
static void some_learners(void)
{
  for (uint16_t p = 0; p < PLAYERS; p++) {
    struct Player *row = player_row(p);
    row->turn_flags = (uint16_t)(rn(8) | (rn(6) == 0 ? 8 : 0));
    row->special_parts = (uint16_t)(rn(2) ? 0 : rnd());
    for (unsigned f = 0; f < 6; f++) row->tech_levels[f] = (int8_t)rn(27);
  }
  DS_B(GAME_FLAGS) = (uint8_t)((DS_B(GAME_FLAGS) & ~2) | rn(2) << 1);
  DS_W(MESSAGES_USED) = 0;
}
static void wreckage(void)
{
  for (uint16_t speed = 0; speed < 16; speed++)
    for (uint16_t round = 0; round < 17; round++)
      if (live_want("5872")) DIFF(30, 0x5872, FAR_CDECL, speed, round);
  if (!live_want("6112")) return;
  for (unsigned i = 0; i < 500; i++) {
    some_loot();
    some_learners();
    bool silent = rn(3) == 0;
    DIFF(30, 0x6112, FAR_CDECL, rn(PLAYERS), rn(2) ? 0xffff : 1100, rn(100), silent ? 0xffff : 0xef, silent && rn(4) ? room(OUT) : 0);
  }
}

static void whom_plans_attack(void)
{
  if (!live_want("6db6")) return;
  for (unsigned i = 0; i < 300; i++) {
    if (i % 5 == 0) some_plans();
    uint32_t at = some_fleet();
    ((struct Fleet *)LIN(at))->battle_plan = (uint8_t)rn(5);
    DIFF(30, 0x6db6, FAR_CDECL, lo(at), hi(at), rn(PLAYERS));
  }
}

/* The losses as a battle leaves them. The players of the fleets are the result. */
static uint16_t some_losses(uint32_t at, unsigned most_lost)
{
  uint16_t players = 0;
  memset(LINN(room(LOSSES)), 0, 512);
  uint32_t fleet = at;
  do {
    struct Fleet *f = LIN(fleet);
    if ((f->flags & 4) != 0) { /* it has gone before */
      fleet = f->next;
      continue;
    }
    if (rn(8)) players |= (uint16_t)(1u << f->owner);
    if (rn(4) == 0) f->state_flags |= 0x800000u;
    for (unsigned slot = 0; slot < 16; slot++) {
      if (f->ship_count[slot] == 0) continue;
      uint16_t *loss = &DS_W((uint16_t)(room(LOSSES) + 2 * (f->owner * 16 + slot)));
      if (rn(2)) *loss = (uint16_t)(0x8000 | rn(most_lost + 1));
      if (rn(3) == 0) {
        *loss = (uint16_t)(0x8000 | f->ship_count[slot]);
        f->ship_count[slot] = 0;
      }
    }
    fleet = f->next;
  } while (fleet != at);
  return players;
}
/* Every kind of outcome for two sides, with one ship, one design and more on each side. */
static void reports(void)
{
  if (!live_want("62bc")) return;
  for (unsigned i = 0; i < 2500; i++) {
    if (i % 25 == 0) some_designs();
    some_plans();
    some_loot();
    some_learners();
    uint32_t at = gather(i % 3 == 0 ? 2 : 2 + rn(5), 1 + rn(3));
    if (at == 0) continue;
    uint16_t place = ((struct Fleet *)LIN(at))->planet_id;
    struct Planet *planet = place == 0xffff ? NULL : LIN(rt_call_orig(7, 0x01e4, FAR_CDECL, 1, place));
    if (i % 3 == 0) { /* few ships, so that a side can have one or lose them all */
      uint32_t fleet = at;
      do {
        struct Fleet *f = LIN(fleet);
        memset(f->ship_count, 0, sizeof f->ship_count);
        f->ship_count[rn(16)] = (uint16_t)(1 + (rn(3) == 0));
        fleet = f->next;
      } while (fleet != at);
    }
    bool starbase = planet != NULL && planet->owner != 0xffff && (planet->flags & 2) != 0;
    DS_W(STARBASE_DESTROYED) = DS_W(STARBASE_DAMAGED) = 0;
    uint16_t players = some_losses(at, i % 2 ? 1 : 40), sides = 0;
    if (starbase && rn(3)) {
      players |= (uint16_t)(1u << planet->owner);
      if (rn(2)) DS_W(STARBASE_DAMAGED) = 1;
      if (rn(3) == 0) {
        DS_W(STARBASE_DESTROYED) = 1;
        planet->flags &= (uint8_t)~2;
        player_row(planet->owner)->attrs[RACE_ATTR_PRIMARY_TRAIT] = (int8_t)(rn(2) ? 8 : rn(8));
        if (rn(2)) planet->surface_cargo[3] = rn(3000);
      }
    }
    for (uint16_t p = players; p != 0; p >>= 1) sides += p & 1;
    if (sides < 2) continue;
    DS_W(LEFT_OUT) = (uint16_t)rn(8);
    DIFF(30, 0x62bc, FAR_CDECL, lo(at), hi(at), sides, 1 + i, room(LOSSES), players, i % 4 == 1 ? 3 : 2 + rn(3) / 2, i % 4 == 1 ? 2 : 2 + rn(2), rn(8));
  }
}

static void no_trace(uint32_t at, void *ud) { (void)at, (void)ud; }
static void forget_translation(void)
{
  uint32_t base = desc_base(SEG_SEL(34));
  harness_trace(base + 0x800, base + 0x850, no_trace, NULL);
  harness_trace(0, 0, NULL, NULL);
}
/* 34:0x0800 as when an error is thrown: it answers 1. The original is there again afterwards. */
static void no_memory(uint32_t at, uint16_t sides, uint16_t players)
{
  static const uint8_t answers_one[] = {0xb8, 1, 0, 0xcb};
  uint8_t *entry = LIN(MK_FP(SEG_SEL(34), 0x0800)), saved[sizeof answers_one];
  memcpy(saved, entry, sizeof saved);
  memcpy(entry, answers_one, sizeof saved);
  forget_translation();
  DIFF(30, 0x58c0, FAR_CDECL, lo(at), hi(at), sides, room(TABLE), players, 0);
  memcpy(entry, saved, sizeof saved);
  forget_translation();
}
static void whole_battles(void)
{
  if (!live_want("58c0")) return;
  uint32_t tokens = DS_D(TOKENS), recordings = DS_D(RECORDINGS), end = DS_D(BATTLES_END), of_turn = DS_D(RECORDINGS_OF_TURN);
  uint32_t kept = block_of(WHOLE_BLOCK), scratch = block_of(WHOLE_BLOCK);
  DS_D(TOKENS) = g_tokens;
  for (unsigned i = 0; i < 150; i++) {
    uint32_t at = muster(i);
    if (at == 0) continue;
    DS_W(MESSAGES_USED) = 0;
    memset(LINN(room(TABLE)), 0, 64);
    leave_last_player(0);
    uint16_t sides = (uint16_t)rt_call_orig(30, 0x1ae2, FAR_CDECL, 5, lo(at), hi(at), room(TABLE), room(OUT), room(OUT) + 2);
    if (sides == 0) continue;
    uint16_t players = DS_W(room(OUT)), onlookers = DS_W(room(OUT) + 2);
    DS_D(RECORDINGS) = i % 16 == 3 ? 0 : kept;
    DS_D(RECORDINGS_OF_TURN) = i % 16 == 3 || i % 16 == 9 ? 0 : scratch;
    DS_D(BATTLES_END) = kept + (i % 8 == 5 ? WHOLE_BLOCK - rn(900) : rn(2000));
    if (i % 32 == 3 || i % 32 == 9) no_memory(at, sides, players);
    DIFF(30, 0x58c0, FAR_CDECL, lo(at), hi(at), sides, room(TABLE), players, onlookers);
  }
  DS_D(TOKENS) = tokens;
  DS_D(RECORDINGS) = recordings;
  DS_D(BATTLES_END) = end;
  DS_D(RECORDINGS_OF_TURN) = of_turn;
}

/* Fleets with bombs of all kinds over planets of other players. */
static void bombs(void)
{
  if (!live_want("6e2a")) return;
  for (unsigned i = 0; i < 400; i++) {
    some_designs();
    some_plans();
    some_learners();
    for (unsigned player = 0; player < PLAYERS; player++) {
      unsigned kind = rn(5);
      for (unsigned n = 0; n < 16; n++) {
        struct ShipDesign *d = LIN(design_address(player, false, n));
        for (unsigned s = 1; s < d->slot_count && s < 16; s++)
          if (rn(3)) d->slots[s] = (struct DesignSlot){64, (uint8_t)(kind == 0 ? 9 : kind == 1 ? 10 + rn(5) : kind == 2 ? rn(9) : rn(15)), (uint8_t)(1 + rn(4))};
      }
    }
    bool strong = i % 5 == 4; /* the best defenses against a few of the smallest bombs, which kill nobody then */
    if (strong) {
      for (uint16_t player = 0; player < PLAYERS; player++) {
        for (unsigned f = 0; f < 6; f++) player_row(player)->tech_levels[f] = 26;
        for (unsigned n = 0; n < 16; n++) {
          struct ShipDesign *d = LIN(design_address(player, false, n));
          for (unsigned s = 1; s < 16; s++) d->slots[s] = (struct DesignSlot){64, (uint8_t)rn(3), (uint8_t)(s == 1 ? 1 + rn(4) : 0)};
        }
      }
    }
    unsigned places = 1 + rn(3), first = rn(DS_W(DS_PLANET_COUNT));
    for (unsigned k = 0; k < places; k++) {
      struct Planet *p = (struct Planet *)live_planet((first + k) % DS_W(DS_PLANET_COUNT));
      p->owner = rn(12) == 0 ? 0xffff : (uint16_t)rn(PLAYERS);
      p->flags = (uint8_t)((p->flags & ~2) | (rn(12) == 0 ? 2 : 0));
      p->surface_cargo[3] = rn(12) == 0 ? 0 : 1 + rn(rn(2) ? 60 : 12000);
      uint32_t mines = rn(4) == 0 ? 0 : rn(rn(2) ? 6 : 900), factories = rn(4) == 0 ? 0 : rn(rn(2) ? 6 : 900), defenses = rn(2) ? 0 : 1 + rn(100);
      p->installations = (p->installations & 0xff) | mines << 8 | factories << 20;
      if (strong) {
        defenses = 100;
        p->surface_cargo[3] = 10000;
      }
      p->installations_2 = (p->installations_2 & ~0xfffu) | defenses;
      for (unsigned axis = 0; axis < 3; axis++) {
        p->env_original[axis] = (uint8_t)rn(101);
        p->env_current[axis] = rn(3) == 0 ? p->env_original[axis] : (uint8_t)rn(101);
      }
    }
    for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT) && live_fleet(n) != 0; n++) {
      struct Fleet *f = LIN(live_fleet(n));
      struct Planet *p = (struct Planet *)live_planet((first + rn(places)) % DS_W(DS_PLANET_COUNT));
      f->next = 0;
      f->flags &= 0xe2;
      f->planet_id = 0xffff;
      if (rn(3)) continue;
      some_ships(f, 1 + rn(3));
      if (i % 3 == 0 || strong) for (unsigned s = 0; s < 16; s++) f->ship_count[s] = f->ship_count[s] != 0;
      f->battle_plan = (uint8_t)rn(5);
      f->flags |= (uint8_t)(rn(12) == 0 ? 4 : 0);
      f->planet_id = p->id;
      f->xy = planet_position(p->id);
    }
    (void)rt_call_orig(7, 0x11d0, FAR_CDECL, 0);
    DIFF(30, 0x6e2a, FAR_CDECL);
  }
}

static void scenarios(void)
{
  g_tokens = block_of(260 * sizeof(struct BattleToken));
  DS_W(ME) = 0;
  relations();
  plan_name();
  plans();
  deleted_plans();
  bad_keys();
  designs();
  token_order();
  salvage();
  sides();
  battle();
  wreckage();
  whom_plans_attack();
  reports();
  whole_battles();
  bombs();
  recorded();
  all_battles();
}

int main(void) { return live_main(30, targets, sizeof targets / sizeof targets[0], play, scenarios); }
