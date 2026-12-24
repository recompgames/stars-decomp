/* Segment 25 (the ship designer) DIFF against the original machine code. The game is started and plays some turns, so that its windows, races and
 * designs are there (see live.h); no test doubles. Two ways in: the whole dialog, opened by 25:0x0000 and used by a script that lies in emulated memory
 * (both runs of a DIFF see the same one), and single messages and clicks for a designer that stays open during the scenarios. The windows are host
 * state that a DIFF does not put back, so a single message is only sent when the windows look the same to it the second time. */
#include "live.h"

#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "src/pane.h"

static const LiveTarget targets[] = {{0x0000, 2}, {0x011a, 2}, {0x01f6, 5}, {0x185e, 4}, {0x1f4c, 6},
                                     {0x2718, 3}, {0x2d7c, 2}, {0x2ed6, 4}, {0x39c0, 1}, {0x3a32, 6}, {0x3d1a, 3}, {0x3ec6, 1}, {0x3f58, 1},
                                     {0x4054, 2}, {0x4420, 2}, {0x450c, 0}, {0x460e, 1}, {0x4632, 5}, {0x4768, 2}, {0x47ea, 2}, {0x4900, 2}};

static void play(void)
{
  live_new_game(3, 0, 41);
  live_play_turns(3, 6);
}

enum { WIDTH = 610, HEIGHT = 470, DESIGN = 0x53e6, VIEW = 0x564a, STARBASES = 0x5a50, DESIGNER = 0x0c7e, EDITED = 0x26b6, IS_NEW = 0x59de, SELECTED_SLOT = 0x0c76,
       SLOT_PLACES = 0x2942, FLAGS = 0x791, POPUP = 0x0bbe };
enum { OK = 1, CANCEL = 2, HELP = 118, LIST = 0x80c, SHIPS = 0x810, VIEWS = 0x812, COPY = 0x816, DELETE = 0x817, EDIT = 0x818, COMBO = 0x81a, NAME = 0x81b };
enum { EXISTING, HULLS, ENEMY, PARTS, EDITING };

/* Room in DGROUP, in the block of live.h. */
enum { RECORD = 0x400, SCRIPT = 0x440, MAX_STEPS = 24 };
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }
/* The script of a dialog: how the message boxes are answered, the number of steps done and there are, and the steps. */
struct Script {
  uint16_t yes, done, count;
  struct Step { uint8_t what, a; uint16_t b; } steps[MAX_STEPS];
};
static struct Script *script(void) { return LINN(room(SCRIPT)); }

static void empty_queue(void)
{
  uint32_t at = MK_FP(MEM_SEL_DGROUP, room(RECORD));
  for (unsigned n = 0; n < 400 && PeekMessage(at, 0, 0, 0, PM_REMOVE); n++) {}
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
/* `used` designs of each kind for the player, and some for the others; the player has all the technology, or little. */
static void some_designs(unsigned used)
{
  for (unsigned player = 0; player < 3; player++)
    for (unsigned base = 0; base < 2; base++)
      for (unsigned n = 0; n < (base ? 10 : 16); n++) {
        struct ShipDesign *d = design_of(player, base, n);
        make_design(d, player, base, n);
        if (player == 0 ? n >= used : rn(3) == 0) d->flags |= DESIGN_FLAG_FREE;
      }
  struct Player *me = player_row(0);
  for (unsigned f = 0; f < 6; f++) me->tech_levels[f] = (int8_t)(rn(4) ? 26 : rn(12));
  me->design_count = (uint8_t)used;
  me->fleet_and_sb_counts = (uint16_t)((me->fleet_and_sb_counts & 0xfff) | used << 12);
  me->attrs[RACE_ATTR_PRIMARY_TRAIT] = (int8_t)(rn(3) == 0 ? PRIMARY_TRAIT_ALTERNATE_REALITY : rn(8));
}
/* A planet of the player that builds ships of a design. */
static void order_ships(unsigned design, bool begun)
{
  static uint32_t queue;
  if (queue == 0) queue = GlobalLock(GlobalAlloc(0x42, 0x100));
  struct Planet *p = (struct Planet *)live_planet(0);
  for (unsigned k = 0; k < DS_W(DS_PLANET_COUNT); k++)
    if (((struct Planet *)live_planet(k))->owner == 0) p = (struct Planet *)live_planet(k);
  struct ProdQueueHdr *q = LIN(queue);
  q->capacity = 20;
  q->count = 2; /* the second entry keeps the queue from being freed: its block is not one of the game's */
  ((uint32_ua *)(q + 1))[0] = 4u << 16 | design << 10 | (begun ? 5u << 20 : 0) | (1 + rn(3));
  ((uint32_ua *)(q + 1))[1] = 2u << 16 | 7u << 10 | 3;
  p->queue = queue;
  (void)rt_call_orig(9, 0x2a74, FAR_CDECL, 2, 1, p->id); /* the main window shows it, with its queue */
}
static void no_orders(void)
{
  DS_D(0x4c3c) = 0;
  for (unsigned k = 0; k < DS_W(DS_PLANET_COUNT); k++)
    if (((struct Planet *)live_planet(k))->owner == 0) ((struct Planet *)live_planet(k))->queue = 0;
}

/* ---- the player ---- */

static bool answer_box(bool yes)
{
  HWND16 box;
  int buttons, first;
  RECT16 places[3], icon, text;
  uint16_t ids[3];
  if (!user_msgbox_info(&box, &buttons, places, ids, &first, &icon, &text)) return false;
  bool want_first = yes || buttons == 1;
  if ((first == 0) != want_first) PostMessage(box, WM_KEYDOWN, VK_TAB, 0);
  return PostMessage(box, WM_KEYDOWN, VK_RETURN, 0) != 0;
}
static uint32_t pack(int x, int y) { return (uint16_t)x | (uint32_t)(uint16_t)y << 16; }
static uint32_t in_slot(unsigned n) { const RECT16 *r = (const RECT16 *)LINN(SLOT_PLACES) + n; return pack(r->left + 9, r->top + 12); }
static unsigned slot_count(void) { return DS_D(DESIGN) == 0 ? 1 : ((struct ShipDesign *)LIN(DS_D(DESIGN)))->slot_count; }
static struct ShipDesign *shown(void) { return LIN(DS_D(DESIGN)); }
static uint32_t in_arrow(bool next) { const RECT16 *r = (const RECT16 *)LINN(next ? 0x59f0 : 0x59e8); return pack(r->left + 3, r->top + 3); }

/* The mouse goes from one place of the designer to another with the button down. */
static void post_drag(uint16_t window, uint32_t from, uint32_t to, unsigned seed)
{
  PostMessage(window, WM_MOUSEMOVE, 1, from);
  if (seed & 1) PostMessage(window, WM_MOUSEMOVE, 1, pack((int16_t)from + 5, (int16_t)(from >> 16) - 7));
  if (seed & 2) PostMessage(window, WM_MOUSEMOVE, 1, pack((int16_t)from - 20, (int16_t)(from >> 16) + 11));
  PostMessage(window, WM_MOUSEMOVE, 1, to);
  if (seed & 4) PostMessage(window, WM_MOUSEMOVE, 1, to);
  if (seed & 8) PostMessage(window, WM_MOUSEMOVE, 1, pack((int16_t)to + 70, (int16_t)(to >> 16)));
  PostMessage(window, WM_LBUTTONUP, 0, to);
}
/* Only posted messages: one sent from here would run at another depth of the stack in the two runs. */
enum { PRESS, CHOOSE_LINE, CHOOSE_PART, DRAG_SLOT, DRAG_PART, ARROW, TYPE_NAME, POPUP_SLOT, STEP_KINDS };
static void do_step(uint16_t window, const struct Step *s)
{
  uint16_t combo = GetDlgItem(window, COMBO), list = GetDlgItem(window, LIST), name = GetDlgItem(window, NAME);
  static const char *const names[] = {"Santa Maria", "A ship with a very long name", "WWWWWWWWWWWWWWWWWWWWWWWWWWW", ""};
  uint32_t to = s->b % 5 == 0 ? pack(500, 200) : s->b % 5 == 1 ? pack(20, 300) : in_slot(s->b % slot_count());
  switch (s->what) {
    case PRESS: PostMessage(window, WM_COMMAND, s->b, pack(GetDlgItem(window, (int16_t)s->b), 0)); break;
    case CHOOSE_LINE: {
      uint16_t lines = (uint16_t)SendMessage(combo, CB_GETCOUNT, 0, 0);
      if (lines != 0) PostMessage(combo, CB_SETCURSEL, s->b % lines, 0);
      PostMessage(window, WM_COMMAND, COMBO, pack(combo, CBN_SELCHANGE));
      break;
    }
    case CHOOSE_PART: {
      uint16_t lines = (uint16_t)SendMessage(list, LB_GETCOUNT, 0, 0);
      if (lines != 0) PostMessage(list, LB_SETCURSEL, s->b % lines, 0);
      PostMessage(window, WM_COMMAND, LIST, pack(list, LBN_SELCHANGE));
      break;
    }
    case DRAG_SLOT: {
      uint32_t from = in_slot(s->a % slot_count());
      PostMessage(window, WM_LBUTTONDOWN, MK_LBUTTON, from);
      post_drag(window, from, to, s->a);
      break;
    }
    case DRAG_PART:
      PostMessage(list, LB_SETTOPINDEX, s->a, 0);
      PostMessage(list, WM_LBUTTONDOWN, MK_LBUTTON, pack(20, 30 + 66 * (s->b % 3)));
      post_drag(window, pack(40, 60), to, s->a);
      break;
    case ARROW: {
      uint32_t at = in_arrow(s->a & 1);
      PostMessage(window, WM_LBUTTONDOWN, MK_LBUTTON, at);
      PostMessage(window, WM_LBUTTONUP, 0, at);
      break;
    }
    case TYPE_NAME: strcpy((char *)LINN(room(RECORD)), names[s->b % 4]), PostMessage(name, WM_SETTEXT, 0, MK_FP(MEM_SEL_DGROUP, room(RECORD))); break;
    default:
      PostMessage(window, WM_RBUTTONDOWN, MK_RBUTTON, in_slot(s->b % slot_count()));
      break;
  }
}
/* The next step of the script; after the last one the dialog is closed. */
static bool use_designer(void)
{
  struct Script *s = script();
  if (answer_box(s->yes != 0)) return true;
  if (DS_W(POPUP) != 0) return PostMessage(DS_W(POPUP), WM_RBUTTONUP, 0, 0) != 0;
  uint16_t window = DS_W(DESIGNER);
  if (window == 0) return false;
  if (s->done < s->count) do_step(window, &s->steps[s->done]);
  else PostMessage(window, WM_COMMAND, s->done == s->count && s->yes ? OK : CANCEL, 0);
  s->done++;
  return true;
}
static void add_step(uint8_t what, uint8_t a, uint16_t b)
{
  struct Script *s = script();
  if (s->count < MAX_STEPS) s->steps[s->count++] = (struct Step){what, a, b};
}

static void whole_dialogs(void)
{
  if (!live_want("0000")) return;
  user_wait_hook = use_designer;
  uint8_t making_turns = DS_B(0x790);
  DS_B(0x790) |= 2; /* log nothing: the top three bits of a logged design number are whatever was on the stack (9:0x57f6) */
  for (unsigned i = 0; i < 60; i++) {
    empty_queue();
    some_designs(1 + rn(9));
    no_orders();
    if (i % 3 == 0) order_ships(0, i % 2);
    memset(script(), 0, sizeof(struct Script));
    script()->yes = i % 3 != 2;
    DS_W(0x4b74) = i % 4 != 0;
    if (i % 3 == 1) add_step(PRESS, 0, SHIPS + 1);
    add_step(PRESS, 0, (uint16_t)(VIEWS + i % 4));
    for (unsigned n = rn(3); n > 0; n--) add_step(CHOOSE_LINE, 0, (uint16_t)rn(40));
    if (i % 4 == PARTS) {
      for (unsigned n = 0; n < 4; n++) add_step(CHOOSE_PART, 0, (uint16_t)rn(40)), add_step(CHOOSE_LINE, 0, (uint16_t)rn(12));
    } else if (i % 5 == 4) {
      add_step(PRESS, 0, DELETE);
      add_step(PRESS, 0, DELETE);
    } else {
      add_step(PRESS, 0, i % 4 == EXISTING && i % 8 == 0 ? EDIT : COPY);
      add_step(CHOOSE_LINE, 0, (uint16_t)rn(12));
      for (unsigned n = 0; n < 6; n++) add_step((uint8_t)(DRAG_SLOT + rn(4)), (uint8_t)rn(16), (uint16_t)rn(200));
      add_step(PRESS, 0, rn(3) ? OK : CANCEL);
      add_step(PRESS, 0, HELP);
    }
    uint8_t flags = DS_B(FLAGS);
    DS_B(FLAGS) = (uint8_t)((flags & 0x3f) | (i % 4 == 1 ? 0x40 : 0));
    DIFF(25, 0x0000, FAR_CDECL, WIDTH, HEIGHT);
    DS_B(FLAGS) = flags;
    DS_W(DESIGNER) = 0;
  }
  DS_W(0x4b74) = 1;
  DS_B(0x790) = making_turns;
  user_wait_hook = NULL;
}

/* ---- a designer that stays open ---- */

static uint16_t g_window, g_dc, g_log_start;
static void open_designer(void)
{
  g_log_start = g_order_log_length;
  DS_W(0x5398) = WIDTH;
  DS_W(0x539a) = HEIGHT;
  DS_W(STARBASES) = 0;
  some_designs(6);
  DS_D(DESIGN) = rt_call_orig(25, 0x3ec6, FAR_CDECL, 1, 0);
  uint16_t instance = DS_W(0x54f4);
  g_window = CreateDialog(instance, 0x5c, DS_W(0x2806), MakeProcInstance(MK_FP(SEG_SEL(25), 0x01f6), instance));
  CHECK(g_window != 0);
  ShowWindow(g_window, SW_SHOW);
  g_dc = GetDC(g_window);
}
static uint32_t tell(uint16_t message, uint16_t wParam, uint32_t lParam)
{
  return rt_call_orig(25, 0x01f6, FAR_PASCAL, 5, g_window, message, wParam, (uint16_t)(lParam >> 16), (uint16_t)lParam);
}
static void press(uint16_t id) { (void)tell(WM_COMMAND, id, 0); }
static void choose_line(uint16_t line)
{
  SendMessage(GetDlgItem(g_window, COMBO), CB_SETCURSEL, line, 0);
  (void)tell(WM_COMMAND, COMBO, pack(0, CBN_SELCHANGE));
}
/* The designer shows a line of a view of ships or starbases. */
static void show(bool starbases, unsigned view, uint16_t line)
{
  empty_queue();
  g_order_log_length = g_log_start; /* hundreds of edited designs would fill it */
  DS_W(DESIGNER) = g_window;
  DS_B(FLAGS) &= (uint8_t)~8;
  DS_W(0xc4a) = 0;
  if (DS_W(VIEW) == EDITING) {
    DS_W(IS_NEW) = 0;
    press(CANCEL);
  }
  press((uint16_t)(SHIPS + starbases));
  press((uint16_t)(VIEWS + view));
  if (line != 0) choose_line((uint16_t)(line % (uint16_t)SendMessage(GetDlgItem(g_window, COMBO), CB_GETCOUNT, 0, 0)));
}

static void buttons(void)
{
  if (!live_want("011a")) return;
  DIFF(25, 0x011a, FAR_CDECL, g_window, 0);
  DIFF(25, 0x011a, FAR_CDECL, g_window, 5);
}

static void layouts(void)
{
  if (!live_want("185e")) return;
  for (unsigned i = 0; i < 120; i++) {
    some_designs(8);
    show(i / 3 % 2, i % 3, (uint16_t)rn(8));
    if (i % 4 == 3) press(EDIT);
    if (i % 24 == 6) DS_D(DESIGN) = 0;
    if (i % 24 == 7) DS_W(VIEW) = PARTS;
    if (i % 12 == 0) for (unsigned s = 0; s < 16; s++) shown()->slots[s] = (struct DesignSlot){s % 3 ? 0x200 : 1, (uint8_t)rn(5), 1}; /* a dock of one part */
    if (i % 12 == 9 && DS_D(DESIGN) != 0) shown()->total_built = 4000000000u, shown()->total_remaining = 3999999999u;
    unsigned slots = slot_count();
    DS_W(SELECTED_SLOT) = (uint16_t)(rn(3) == 0 ? -1 : (int)rn(slots));
    if (i % 5 == 2) DS_W(POPUP) = 1, DS_W(0xbc8) = (uint16_t)rn(2);
    if (i % 7 == 3) DS_W(DESIGNER) = 0;
    if (DS_W(VIEW) != PARTS && DS_D(DESIGN) != 0) (void)rt_call_orig(25, 0x450c, FAR_CDECL, 0);
    DIFF(25, 0x185e, FAR_CDECL, g_window, i % 2 ? g_dc : 0, room(RECORD), i % 4 == 1 ? rn(slots) : 0xffff);
    DS_W(POPUP) = 0;
  }
}

static bool answer_popup(void)
{
  if (answer_box(true)) return true;
  return DS_W(POPUP) != 0 && PostMessage(DS_W(POPUP), WM_RBUTTONUP, 0, 0) != 0;
}
/* The line of the part list for a part, by the letters its text starts with; -1 when it is not there. */
static int part_line(char category, char item)
{
  uint16_t list = GetDlgItem(g_window, LIST);
  unsigned lines = (uint16_t)SendMessage(list, LB_GETCOUNT, 0, 0);
  for (unsigned n = 0; n < lines; n++) {
    SendMessage(list, LB_GETTEXT, (uint16_t)n, MK_FP(MEM_SEL_DGROUP, 0x5866));
    if (DS_B(0x5866) == category && DS_B(0x5867) == item) return (int)n;
  }
  return -1;
}
static void clicks(void)
{
  if (!live_want("1f4c")) return;
  user_wait_hook = answer_popup;
  uint16_t list = GetDlgItem(g_window, LIST);
  for (unsigned i = 0; i < 160; i++) {
    some_designs(8);
    for (unsigned f = 0; f < 6; f++) player_row(0)->tech_levels[f] = 26;
    show(i % 5 == 4, EXISTING, (uint16_t)(i % 5 == 4 ? 1 + rn(7) : rn(8)));
    if (i % 8 != 7) DS_D(DESIGN) = DS_D(DESIGN), ((struct ShipDesign *)LIN(DS_D(DESIGN)))->flags &= 0x7f, DS_B(FLAGS) &= 0xf7, press(EDIT);
    (void)rt_call_orig(25, 0x185e, FAR_CDECL, 4, g_window, g_dc, room(RECORD), 0xffff);
    empty_queue();
    unsigned slot = rn(slot_count()), to_slot = rn(slot_count());
    uint32_t to = i % 3 == 0 ? pack(500, 200) : in_slot(to_slot), from = in_slot(slot);
    if (i % 40 == 39) DS_D(DESIGN) = 0;
    switch (i % 8) {
      case 0:
      case 1:
      case 7:
        post_drag(g_window, from, to, rn(16));
        DIFF(25, 0x1f4c, FAR_CDECL, g_window, (uint16_t)from, (uint16_t)(from >> 16), 1, 0, 0);
        break;
      case 2: { /* one of the parts with a rule of its own, or any other */
        static const char special[][2] = {{'A', 'A'}, {'M', 'B'}, {'L', 'A'}};
        int line = (int)rn(20);
        if (i % 32 != 2 && i % 5 != 4) { /* only some races have it */
          int8_t *trait = &player_row(0)->attrs[RACE_ATTR_PRIMARY_TRAIT];
          shown()->hull = 4; /* a scout, which can carry weapons */
          line = -1;
          for (*trait = 0; *trait < 10 && line < 0; ++*trait) {
            choose_line(0);
            line = part_line(special[i / 8 % 3][0], special[i / 8 % 3][1]);
          }
          CHECK(line >= 0);
          --*trait;
        }
        SendMessage(list, LB_SETCURSEL, (uint16_t)line, 0);
        post_drag(g_window, pack(40, 50), to, rn(16));
        DIFF(25, 0x1f4c, FAR_CDECL, list, 20, 30, 1, 1, 0);
        break;
      }
      case 3:
      case 4:
        SendMessage(list, LB_SETCURSEL, (uint16_t)rn(20), 0);
        post_drag(g_window, pack(40, 50), to, rn(16));
        DIFF(25, 0x1f4c, FAR_CDECL, list, 20, 30 + 66 * rn(3), 1, 1, 0);
        break;
      case 5: { /* the arrows; the timer of the button needs the mouse to stay down for some time */
        uint32_t at = in_arrow(i % 16 == 5);
        PostMessage(g_window, WM_MOUSEMOVE, 1, at);
        PostMessage(g_window, WM_LBUTTONUP, 0, at);
        DIFF(25, 0x1f4c, FAR_CDECL, g_window, (uint16_t)at, (uint16_t)(at >> 16), 1, 0, 0);
        PostMessage(g_window, WM_LBUTTONUP, 0, 0);
        DIFF(25, 0x1f4c, FAR_CDECL, g_window, (uint16_t)at, (uint16_t)(at >> 16), 1, 0, 0);
        break;
      }
      default:
        DIFF(25, 0x1f4c, FAR_CDECL, g_window, (uint16_t)from, (uint16_t)(from >> 16), 2, 0, 1);
        if (DS_W(POPUP) != 0) DestroyWindow(DS_W(POPUP)), DS_W(POPUP) = 0;
        DIFF(25, 0x1f4c, FAR_CDECL, g_window, 3, 3, 2, 0, i % 16 == 6);
        break;
    }
    if (DS_W(POPUP) != 0) DestroyWindow(DS_W(POPUP));
    DS_W(POPUP) = 0;
    ReleaseCapture();
  }
  SendMessage(list, LB_SETCURSEL, 0xffff, 0);
  DIFF(25, 0x1f4c, FAR_CDECL, list, 20, 30, 1, 1, 0);
  user_wait_hook = NULL;
}

static void DIALOG(uint16_t message, uint16_t wParam, uint32_t lParam)
{
  DIFF(25, 0x01f6, FAR_PASCAL, g_window, message, wParam, (uint16_t)(lParam >> 16), (uint16_t)lParam);
}
/* What a command logs. In the scenarios nothing is logged, because the top three bits of the number of a logged design are whatever was on the stack
 * (9:0x57f6), so here both versions are run and their logs are compared without those bits. */
static void same_log(uint16_t command)
{
  enum { MOST = 400, HEADER = 2 };
  static uint8_t expected[MOST];
  uint16_t arguments[] = {g_window, WM_COMMAND, command, 0, 0};
  size_t size = live_extent();
  uint8_t *before = malloc(size);
  uint16_t from = g_order_log_length, length = 0;
  memcpy(before, mem_arena(), size);
  for (unsigned run = 0; run < 2; run++) {
    if (run == 0) (void)rt_call_orig(25, 0x01f6, FAR_PASCAL, 5, g_window, WM_COMMAND, command, 0, 0);
    else (void)rt_call_far(MK_FP(SEG_SEL(25), 0x01f6), FAR_PASCAL, arguments, 5);
    uint8_t *log = LIN(g_order_log + from);
    unsigned bytes = (uint16_t)(g_order_log_length - from);
    CHECK(bytes > HEADER && bytes <= MOST);
    log[HEADER + 1] &= 0x1f;
    if (run == 0) memcpy(expected, log, bytes), length = (uint16_t)bytes;
    else CHECK(bytes == length && memcmp(expected, log, bytes) == 0);
    memcpy(mem_arena(), before, size);
  }
  free(before);
}
static bool answer_message(void) { return answer_box(script()->yes != 0); }

static void plain_messages(void)
{
  uint32_t record = MK_FP(MEM_SEL_DGROUP, room(RECORD));
  DIALOG(WM_ERASEBKGND, g_dc, 0);
  static const uint16_t colored[] = {SHIPS, VIEWS + 3, COPY, 0x40b, NAME};
  for (unsigned i = 0; i < 5; i++) DIALOG(WM_CTLCOLOR, g_dc, pack(GetDlgItem(g_window, (int16_t)colored[i]), 6));
  DIALOG(WM_MEASUREITEM, 0, record);
  DIALOG(WM_TIMER, 0, 0);
  DIALOG(WM_LBUTTONUP, 0, 0);
  DIALOG(WM_MOUSEMOVE, 0, 0);
  DIALOG(0x222, 0, 0);
  DIALOG(WM_COMMAND, 77, 0);
  uint16_t list = GetDlgItem(g_window, LIST);
  for (unsigned i = 0; i < 24; i++) {
    uint16_t line = (uint16_t)(i % 6);
    uint32_t data = SendMessage(list, LB_GETITEMDATA, line, 0);
    *(DRAWITEMSTRUCT16 *)LIN(record) =
        (DRAWITEMSTRUCT16){2, LIST, (uint16_t)(i % 8 == 7 ? 0xffff : line), (uint16_t)(i % 5), (uint16_t)rn(32), list, g_dc, {5, 5, 200, 71}, data};
    DIALOG(WM_DRAWITEM, 0, record);
  }
  for (unsigned i = 0; i < 30; i++) {
    some_designs(8);
    show(i % 2, i % 5 == 4 ? EXISTING : i % 5, (uint16_t)rn(7));
    if (i % 5 == 4) press(EDIT);
    InvalidateRect(g_window, 0, 1);
    DIALOG(WM_PAINT, 0, 0);
    (void)rt_call_orig(25, 0x185e, FAR_CDECL, 4, g_window, g_dc, room(RECORD), 0xffff); /* places the arrows */
    POINT16 at = {(int16_t)in_arrow(i % 2), (int16_t)(in_arrow(i % 2) >> 16)};
    *(POINT16 *)LIN(record) = at;
    ClientToScreen(g_window, record);
    at = *(POINT16 *)LIN(record);
    rt_input_mouse(at.x, at.y, 0, i);
    empty_queue();
    DIALOG(WM_SETCURSOR, 0, 0);
    DIALOG(WM_COMMAND, HELP, 0);
    DIALOG(i % 3 == 0 ? WM_LBUTTONDOWN : i % 3 == 1 ? WM_LBUTTONDBLCLK : WM_RBUTTONDOWN, 1, pack(3, 3));
  }
}

/* What the buttons and lists do. */
static void commands(void)
{
  for (unsigned i = 0; i < 360; i++) {
    bool bases = i / 2 % 3 == 1;
    unsigned used = i % 20 > 9 && i % 20 < 14 && rn(2) ? 1 : 2 + rn(7);
    some_designs(used);
    no_orders();
    unsigned view = i % 4;
    uint16_t combo = GetDlgItem(g_window, COMBO), list = GetDlgItem(g_window, LIST);
    script()->yes = i % 6 != 5;
    show(bases, view, (uint16_t)rn(9));
    bool tutorial = i % 9 == 8;
    if (tutorial) DS_B(FLAGS) |= 8;
    switch (i % 20) {
      case 0:
      case 1: DIALOG(WM_COMMAND, (uint16_t)(SHIPS + i % 2), 0); break;
      case 2:
      case 3: DIALOG(WM_COMMAND, (uint16_t)(VIEWS + rn(4)), 0); break;
      case 4:
      case 5:
      case 6:
      case 7: DIALOG(WM_COMMAND, COMBO, pack(combo, i % 40 < 38 ? CBN_SELCHANGE : 3)); break;
      case 8:
        SendMessage(combo, CB_SETCURSEL, 0xffff, 0);
        DIALOG(WM_COMMAND, COMBO, pack(combo, CBN_SELCHANGE));
        break;
      case 9:
        DIALOG(WM_COMMAND, LIST, pack(list, LBN_SELCHANGE));
        DIALOG(WM_COMMAND, LIST, pack(list, 2));
        break;
      case 10:
      case 11:
      case 12:
      case 13: /* delete the first design: the line is the same for both runs */
        show(bases, EXISTING, 0);
        if (tutorial) DS_B(FLAGS) |= 8;
        if (i % 20 != 10) order_ships(bases ? 16 : 0, i % 2);
        if (rn(3) == 0) ((struct ShipDesign *)LIN(DS_D(DESIGN)))->total_remaining = rn(3);
        if (bases && rn(3)) player_row(0)->attrs[RACE_ATTR_PRIMARY_TRAIT] = 0;
        if (i % 40 == 33) DS_W(IS_NEW) = 1;
        DIALOG(WM_COMMAND, DELETE, i % 60 == 12 ? pack(0, 5) : 0);
        break;
      case 14:
      case 15:
      case 16:
        show(bases, (i / 20 + i) % 3, 0);
        if (tutorial) DS_B(FLAGS) |= 8;
        DIALOG(WM_COMMAND, COPY, i % 80 == 14 ? pack(0, 5) : 0);
        break;
      case 17:
        show(bases, EXISTING, (uint16_t)rn(3));
        if (tutorial) DS_B(FLAGS) |= 8;
        DIALOG(WM_COMMAND, EDIT, 0);
        break;
      default: { /* the end of editing */
        show(bases, i / 60 % 3, 0);
        press(i / 20 % 5 != 2 ? COPY : EDIT);
        if (DS_W(VIEW) != EDITING) press(COPY);
        if (DS_W(VIEW) != EDITING) break;
        if (i % 3 == 0) ((struct ShipDesign *)LINN(EDITED))->slots[0].count = 0;
        if (tutorial) DS_B(FLAGS) |= 8;
        uint16_t name = GetDlgItem(g_window, NAME);
        strcpy((char *)LINN(room(RECORD)), i % 2 ? "Beagle" : "A ship with a very long name XX");
        DS_W(0xc4a) = 1;
        SetWindowText(name, MK_FP(MEM_SEL_DGROUP, room(RECORD)));
        DS_W(0xc4a) = 0;
        if (i % 2) DIALOG(WM_COMMAND, NAME, pack(name, EN_UPDATE));
        DIALOG(WM_COMMAND, NAME, pack(name, EN_CHANGE));
        DIALOG(WM_COMMAND, i / 20 % 4 == 1 ? CANCEL : OK, 0);
        break;
      }
    }
    DS_B(FLAGS) &= (uint8_t)~8;
  }
}

static void logs(void)
{
  script()->yes = 1;
  for (unsigned i = 0; i < 24; i++) {
    bool bases = i / 4 % 2;
    do some_designs(3); while (player_row(0)->attrs[RACE_ATTR_PRIMARY_TRAIT] == PRIMARY_TRAIT_ALTERNATE_REALITY);
    no_orders();
    show(bases, EXISTING, 0);
    if (i % 4 == 0) {
      same_log(DELETE);
      continue;
    }
    shown()->flags &= 0x7f;
    if (i % 4 == 1) {
      same_log(COPY);
      continue;
    }
    press(COPY);
    CHECK(DS_W(VIEW) == EDITING);
    same_log(i % 4 == 2 ? OK : CANCEL);
    DS_W(IS_NEW) = 0;
  }
}

static void dialog_procedure(void)
{
  if (!live_want("01f6")) return;
  user_wait_hook = answer_message;
  uint8_t making_turns = DS_B(0x790);
  DS_B(0x790) |= 2;
  plain_messages();
  commands();
  DS_B(0x790) &= (uint8_t)~2;
  logs();
  DS_B(0x790) = making_turns;
  DIALOG(WM_INITDIALOG, 0, 0);
  DS_B(FLAGS) |= 8;
  DIALOG(WM_INITDIALOG, 0, 0);
  DS_B(FLAGS) &= (uint8_t)~8;
  show(false, EXISTING, 0);
  DIALOG(WM_COMMAND, OK, 0);
  DIALOG(WM_COMMAND, CANCEL, 0);
  user_wait_hook = NULL;
}

/* ---- the second half of the segment: what the designer draws and lists ---- */

enum { DETAILS_TOP = 0x415a, KIND = 0x0bc0, INFO_6 = 0x0bc6, INFO_A = 0x0bca, INFO_C = 0x0bcc, LINE_HEIGHT = 0x267a, AREA = 0x420 };

/* The number of the chosen line and a slot that is chosen. */
static void part_details(void)
{
  if (!live_want("2718")) return;
  uint16_t list = GetDlgItem(g_window, LIST);
  for (unsigned i = 0; i < 140; i++) {
    some_designs(8);
    show(i % 2, i / 2 % 3, (uint16_t)rn(8));
    unsigned slot = rn(slot_count());
    DS_W(SELECTED_SLOT) = (uint16_t)slot;
    if (i % 3 == 0 && DS_D(DESIGN) != 0) shown()->slots[slot].count = (uint8_t)(DS_W(VIEW) == HULLS ? 0 : i % 2);
    if (i % 4 == 1) DS_W(SELECTED_SLOT) = 0xffff;
    if (i % 28 == 2) DS_W(SELECTED_SLOT) = 0xfffe;
    if (i % 28 == 3) DS_D(DESIGN) = 0;
    SendMessage(list, LB_SETCURSEL, (uint16_t)(i % 40 == 5 ? 0xffff : rn(30)), 0);
    DIFF(25, 0x2718, FAR_CDECL, g_window, i % 5 ? g_dc : 0, 0xffff);
  }
  /* every slot of every hull, empty */
  for (unsigned hull = 0; hull < 37; hull++) {
    show(hull >= 32, HULLS, 0);
    if (DS_D(DESIGN) == 0) continue;
    uint32_t record = rt_call_orig(2, 0x507c, FAR_CDECL, 1, hull);
    const struct HullRecord *h = LIN(record);
    shown()->hull = (uint16_t)hull;
    for (unsigned s = 0; s < h->slot_count; s++) {
      shown()->slots[s].count = 0;
      DS_W(SELECTED_SLOT) = (uint16_t)s;
      DIFF(25, 0x2718, FAR_CDECL, g_window, g_dc, 0xffff);
      struct DesignSlot *takes = &((struct HullRecord *)LIN(record))->slots[s], before = *takes;
      takes->count = 1; /* the names in the singular, also those that no hull takes only one of */
      if (s % 3 == 0) takes->category = (uint16_t)(1u << hull % 10); /* 1024 has no name: the original loops for ever */
      DIFF(25, 0x2718, FAR_CDECL, g_window, g_dc, 0xffff);
      *takes = before;
    }
  }
}

static uint32_t far_room(uint16_t at) { return MK_FP(MEM_SEL_DGROUP, room(at)); }

static void jammers(void)
{
  if (!live_want("2d7c")) return;
  static const uint16_t kinds[] = {0x800, 0x800, 0x800, 8, 0x80, 4, 0x800, 0x40};
  some_designs(8);
  for (unsigned i = 0; i < 160; i++) {
    struct ShipDesign *d = design_of(0, i % 3 == 0, i % 8);
    for (unsigned s = 0; s < 16; s++) {
      uint16_t kind = kinds[rn(8)];
      uint8_t item = (uint8_t)(kind == 0x800 ? 4 + rn(9) : kind == 8 ? 8 + rn(3) : 5 + rn(3));
      d->slots[s] = (struct DesignSlot){kind, item, (uint8_t)(i % 8 == 0 ? 0 : rn(i % 8 == 1 ? 12 : 3))};
    }
    if (i % 3 == 0) d->hull = (uint16_t)(32 + i % 5);
    if (i % 20 == 19) d->slot_count = 0;
    uint32_t at = DS_D(i % 3 == 0 ? 0x10c : 0xbe) + (i % 8) * (uint32_t)sizeof *d;
    DIFF(25, 0x2d7c, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16));
  }
}

/* A battle with two tokens: 25:0x2ed6 shows the numbers of one of them in the battle viewer. */
static void make_battle(void)
{
  enum { TOTALS = 0x100, TURN = 0x140 };
  static uint32_t block;
  if (block == 0) block = GlobalLock(GlobalAlloc(0x42, 0x400));
  DS_D(0x4d9a) = block;
  DS_D(0x15bc) = block + TOTALS;
  DS_D(0x2876) = block + TURN;
  for (unsigned n = 0; n < 2; n++) {
    struct BattleToken *t = (struct BattleToken *)LIN(block) + n;
    t->owner = (uint8_t)rn(3);
    t->design_slot = (uint8_t)(rn(3) ? rn(16) : 16 + rn(10));
    t->mass = (uint16_t)rn(2000);
    t->shields = (uint16_t)rn(1000);
    t->ship_count = (uint16_t)(1 + rn(200));
    t->damage = (uint16_t)(rn(3) ? rn(101) | rn(500) << 7 : 0);
  }
  struct { uint8_t token, mover; uint16_t hits, lost_places; } *turn = LIN(block + TURN);
  turn->hits = (uint16_t)rn(3);
  for (unsigned n = 0; n < 3; n++) {
    uint16_ua *hit = LIN(block + TURN + 6 + 8 * n);
    hit[0] = (uint16_t)rn(2);
    hit[1] = (uint16_t)rn(rn(3) ? 5 : 300); /* ships lost */
    hit[2] = (uint16_t)rn(900);             /* damage to the shields */
    hit[3] = (uint16_t)(rn(101) | rn(500) << 7);
  }
  DS_W(0x565c) = (uint16_t)rn(2);
}

static void numbers(void)
{
  if (!live_want("2ed6")) return;
  uint8_t flags = DS_B(FLAGS);
  uint16_t line_height = DS_W(LINE_HEIGHT), fleet_number = DS_W(0x4b86), planet_number = DS_W(0x4b84);
  for (unsigned i = 0; i < 260; i++) {
    some_designs(8);
    bool base = i / 4 % 2;
    if (i % 8 == 0) player_row(0)->trait_bits ^= 8;
    show(base, i % 3, (uint16_t)rn(8));
    if (i % 16 == 5) DS_D(DESIGN) = 0;
    if (i % 50 == 7) DS_W(VIEW) = PARTS;
    if (DS_D(DESIGN) != 0) {
      if (i % 11 == 4) memset(shown()->slots, 0, sizeof shown()->slots);
      if (i % 7 == 1 && !base) {
        shown()->slots[1] = (struct DesignSlot){8, (uint8_t)rn(16), 1};
        if (i % 2) shown()->slots[0] = (struct DesignSlot){0x800, 15, (uint8_t)(1 + rn(3))}; /* it lets the scanner see less of a cloak */
      }
    }
    DS_B(FLAGS) = (uint8_t)((flags & 0x37) | (i % 4 ? 0x40 << rn(2) : 0));
    if (i % 5 == 3) DS_W(LINE_HEIGHT) = 16;
    bool popup = i % 2;
    if (popup) {
      make_battle();
      DS_W(POPUP) = 1;
      DS_W(KIND) = (uint16_t)(i % 10 == 9 ? 14 : 11);
      DS_W(INFO_6) = i % 14 != 13;
      DS_W(INFO_A) = i % 6 == 1;
      DS_W(INFO_C) = i / 2 % 2;
      uint16_t damage = (uint16_t)(i % 9 == 0 ? 0 : i % 9 == 1 ? 1 + rn(3) : rn(101) | rn(500) << 7);
      unsigned slot = DS_D(DESIGN) != 0 ? shown()->flags >> 2 & 31 : 0;
      DS_W(0x4b86) = 0;
      struct Fleet *fleets[] = {LIN(live_fleet(0)), LINN(0x4b8c)};
      for (unsigned n = 0; n < 2 && slot < 16; n++) fleets[n]->ship_count[slot] = (uint16_t)(1 + rn(300)), fleets[n]->damage[slot] = damage;
      struct Planet *planets[] = {(struct Planet *)live_planet(0), LINN(0x4c08)};
      DS_W(0x4b84) = planets[0]->id;
      for (unsigned n = 0; n < 2; n++) planets[n]->starbase_low = (uint16_t)((damage >> 7) << 4 | rn(10));
    }
    *(RectUA *)LINN(room(AREA)) = (RectUA){(int16_t)rn(40), 60, 330, 400};
    DIFF(25, 0x2ed6, FAR_CDECL, g_window, i % 5 ? g_dc : 0, 0xffff, i % 4 == 2 || popup ? room(AREA) : 0);
    DS_W(POPUP) = 0;
    DS_W(LINE_HEIGHT) = line_height;
    if (i % 8 == 0) player_row(0)->trait_bits ^= 8;
  }
  DS_B(FLAGS) = flags;
  DS_W(0x4b86) = fleet_number;
  DS_W(0x4b84) = planet_number;
}

static void selections(void)
{
  if (!live_want("39c0")) return;
  some_designs(8);
  show(false, EXISTING, 1);
  for (unsigned i = 0; i < 24; i++) {
    unsigned slots = slot_count();
    DS_W(SELECTED_SLOT) = (uint16_t)(rn(3) == 0 ? -1 - (int)rn(2) : (int)rn(slots));
    uint16_t slot = (uint16_t)(i % 4 == 0 ? DS_W(SELECTED_SLOT) : i % 4 == 1 ? -1 - (int)rn(2) : (int)rn(slots));
    DIFF(25, 0x39c0, FAR_CDECL, slot);
  }
  DS_W(SELECTED_SLOT) = 0xffff;
  DIFF(25, 0x39c0, FAR_CDECL, 0xffff);
}

static void drops(void)
{
  if (!live_want("3a32")) return;
  for (unsigned i = 0; i < 200; i++) {
    some_designs(8);
    show(i % 5 == 4, EXISTING, (uint16_t)rn(7));
    if (DS_D(DESIGN) == 0) continue;
    if (i % 5 == 4 && i % 2) for (unsigned s = 1; s < slot_count(); s++) shown()->slots[s].count = 0;
    press(EDIT);
    empty_queue();
    unsigned from = rn(slot_count()), to = rn(slot_count());
    const struct HullRecord *h = LIN(rt_call_orig(2, 0x507c, FAR_CDECL, 1, shown()->hull));
    struct DesignSlot part = shown()->slots[from];
    if (i % 3 != 0) { /* a part that fits */
      uint16_t bit = 1;
      while ((h->slots[to].category & bit) == 0) bit = (uint16_t)(bit << 1);
      part = (struct DesignSlot){bit, (uint8_t)rn(3), (uint8_t)(1 + rn(9))};
      shown()->slots[from] = part;
      if (i % 3 == 1) shown()->slots[to] = (struct DesignSlot){bit, (uint8_t)(part.item + (rn(4) == 0)), (uint8_t)rn(h->slots[to].count + 1u)};
      else shown()->slots[to].count = 0;
    }
    uint32_t dragged;
    memcpy(&dragged, &part, sizeof dragged);
    uint32_t at = i % 7 == 5 ? pack(20, 300) : i % 7 == 6 ? pack(500, 465) : in_slot(to);
    uint16_t key = i % 4 == 1 ? VK_SHIFT : i % 4 == 2 ? VK_CONTROL : 0;
    if (key != 0) rt_input_key(key, 0, 1, 0);
    bool tutorial = i % 10 == 9;
    if (tutorial) DS_B(FLAGS) |= 8;
    DIFF(25, 0x3a32, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16), (uint16_t)dragged, (uint16_t)(dragged >> 16), rn(2) ? from : 0xffff, i % 6 == 0);
    DS_B(FLAGS) &= (uint8_t)~8;
    if (key != 0) rt_input_key(key, 0, 0, 0);
    empty_queue();
  }
}

static void list_items(void)
{
  if (!live_want("3d1a")) return;
  show(false, EXISTING, 0);
  uint16_t list = GetDlgItem(g_window, LIST);
  uint32_t color = DS_D(0x27ee);
  for (unsigned i = 0; i < 40; i++) {
    uint16_t lines = (uint16_t)SendMessage(list, LB_GETCOUNT, 0, 0);
    *(DRAWITEMSTRUCT16 *)LIN(far_room(RECORD)) = (DRAWITEMSTRUCT16){2, LIST, (uint16_t)rn(lines), 1, (uint16_t)rn(32), list, g_dc, {5, 5, 200, 71}, 0};
    if (i % 4 == 3) DS_D(0x27ee) = 0;
    DIFF(25, 0x3d1a, FAR_CDECL, room(RECORD), MEM_SEL_DGROUP, -4);
    DS_D(0x27ee) = color;
  }
}

static void nth_designs(void)
{
  if (!live_want("3ec6") && !live_want("3f58")) return;
  for (unsigned i = 0; i < 40; i++) {
    some_designs(rn(10));
    DS_W(STARBASES) = i % 2;
    uint32_t others = DS_D(0x10c + 4);
    if (i % 8 == 5) DS_D(0x10c + 4) = 0;
    for (unsigned n = 0; n < 30; n += 1 + rn(4)) {
      DIFF(25, 0x3ec6, FAR_CDECL, n);
      DIFF(25, 0x3f58, FAR_CDECL, n);
    }
    DS_D(0x10c + 4) = others;
  }
  DS_W(STARBASES) = 0;
}

static void combos(void)
{
  if (!live_want("4054")) return;
  uint16_t line_height = DS_W(LINE_HEIGHT), combo = GetDlgItem(g_window, COMBO);
  for (unsigned i = 0; i < 80; i++) {
    some_designs(i % 20 == 19 ? 10 : rn(10));
    if (i % 20 == 19) for (unsigned n = 0; n < 16; n++) design_of(0, false, n)->flags &= (uint8_t)~DESIGN_FLAG_FREE;
    no_orders();
    DS_W(DESIGNER) = g_window;
    DS_W(STARBASES) = i / 5 % 2;
    if (i % 3 == 0) order_ships(DS_W(STARBASES) ? 16 : 0, i % 2);
    if (i % 4 == 3) DS_W(LINE_HEIGHT) = 16;
    DIFF(25, 0x4054, FAR_CDECL, combo, i % 5);
    DS_W(LINE_HEIGHT) = line_height;
  }
  no_orders();
  DS_W(STARBASES) = 0;
}

static void part_lists(void)
{
  if (!live_want("4420")) return;
  uint16_t list = GetDlgItem(g_window, LIST);
  static const uint16_t masks[] = {0x19ff, 0x800, 1, 0x200, 0xffff, 0, 0x30, 0x1000};
  for (unsigned i = 0; i < 32; i++) {
    some_designs(3);
    DS_W(STARBASES) = i / 8 % 2;
    DIFF(25, 0x4420, FAR_CDECL, list, masks[i % 8]);
  }
  DS_W(STARBASES) = 0;
  (void)rt_call_orig(25, 0x4420, FAR_CDECL, 2, list, 0x19ff);
}

static void places(void)
{
  if (!live_want("450c") && !live_want("460e")) return;
  some_designs(8);
  for (unsigned hull = 0; hull < 37; hull++) {
    show(hull >= 32, EXISTING, 0);
    shown()->hull = (uint16_t)hull;
    DIFF(25, 0x450c, FAR_CDECL, 0);
    DS_W(DESIGNER) = 0;
    DIFF(25, 0x450c, FAR_CDECL, 0);
  }
  DS_D(DESIGN) = 0;
  DIFF(25, 0x450c, FAR_CDECL, 0);
  DS_W(DESIGNER) = g_window;
  for (unsigned n = 0; n < 21; n++) DIFF(25, 0x460e, FAR_CDECL, DS_W(0xc4c + 2 * n));
  DIFF(25, 0x460e, FAR_CDECL, 0);
}

static void LIST_MESSAGE(uint16_t message, uint16_t wParam, uint32_t lParam)
{
  DIFF(25, 0x4632, FAR_PASCAL, GetDlgItem(g_window, LIST), message, wParam, (uint16_t)(lParam >> 16), (uint16_t)lParam);
}
static void list_procedure(void)
{
  if (!live_want("4632")) return;
  user_wait_hook = answer_popup;
  uint16_t list = GetDlgItem(g_window, LIST);
  for (unsigned i = 0; i < 40; i++) {
    some_designs(8);
    show(false, EXISTING, (uint16_t)rn(8));
    if (i % 2) shown()->flags &= 0x7f, press(EDIT);
    empty_queue();
    *(POINT16 *)LIN(far_room(RECORD)) = (POINT16){(int16_t)(i % 4 < 2 ? 20 : 90), 30};
    ClientToScreen(list, far_room(RECORD));
    POINT16 at = *(POINT16 *)LIN(far_room(RECORD));
    rt_input_mouse(at.x, at.y, 0, i);
    empty_queue();
    LIST_MESSAGE(WM_SETCURSOR, list, 1);
    LIST_MESSAGE(LB_GETCOUNT, 0, 0);
    uint32_t click = pack(i % 5 == 4 ? 100 : 20, 30 + 66 * (int)rn(3));
    if (i % 10 == 7) SendMessage(list, LB_RESETCONTENT, 0, 0); /* a click selects nothing */
    (void)CallWindowProc(DS_D(0x2800), list, WM_LBUTTONDOWN, 1, click); /* both runs find the line selected */
    (void)CallWindowProc(DS_D(0x2800), list, WM_LBUTTONUP, 0, click);
    empty_queue();
    if (i % 4 < 2) post_drag(g_window, pack(40, 60), i % 3 ? in_slot(rn(slot_count())) : pack(500, 200), rn(16));
    LIST_MESSAGE(i % 4 < 2 ? WM_LBUTTONDOWN : WM_RBUTTONDOWN, 1, click);
    if (DS_W(POPUP) != 0) DestroyWindow(DS_W(POPUP));
    DS_W(POPUP) = 0;
    ReleaseCapture();
    (void)rt_call_orig(25, 0x4420, FAR_CDECL, 2, list, 0x19ff);
  }
  user_wait_hook = NULL;
}

static void copied_names(void)
{
  if (!live_want("4768")) return;
  static const char *const names[] = {"Scout", "Scout (2)", "Scout (9)", "Scout (x)", "Scout [2)", "Scout (12)", "Twenty seven letters are OK", "Twenty eight letters are not", "WWWWWWWWWWWWWWWWWWWWWWWW",
                                      "A (0)", "A(5"};
  for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) {
    strcpy((char *)LINN(room(RECORD)), names[i]);
    DIFF(25, 0x4768, FAR_CDECL, room(RECORD), MEM_SEL_DGROUP);
  }
}

static void queues(void)
{
  if (!live_want("47ea") && !live_want("4900")) return;
  no_orders();
  DS_W(DESIGNER) = 0;
  unsigned k = 0;
  while (((struct Planet *)live_planet(k))->owner != 0) k++;
  struct Planet *planet = (struct Planet *)live_planet(k);
  uint32_t at = DS_D(0xb6) + k * (uint32_t)sizeof *planet, queue = rt_call_orig(12, 0x0568, FAR_CDECL, 3, 4, 20, 3);
  planet->queue = queue;
  *(struct ProdQueueHdr *)LIN(queue) = (struct ProdQueueHdr){{4, ((const uint8_t *)LIN(queue))[1]}, 20, 1};
  (void)rt_call_orig(9, 0x2a74, FAR_CDECL, 2, 1, planet->id);
  uint16_t shown_planet = DS_W(0x4c08);
  for (unsigned i = 0; i < 100; i++) {
    unsigned count = i % 10 == 9 ? 0 : 1 + rn(8);
    ((struct ProdQueueHdr *)LIN(queue))->count = (uint8_t)count;
    for (unsigned n = 0; n < count; n++) {
      unsigned kind = i % 10 == 4 ? 0 : rn(4); /* 0: only what is dropped */
      static const uint8_t others[] = {7, 8, 9, 11, 12, 13}; /* there is no planet item 10: what it costs is whatever was on the stack */
      uint32_t item = i % 2 ? (kind == 0 ? rn(16) : 16 + rn(10)) : kind == 0 ? 14 + rn(4) : others[rn(6)], item_class = i % 2 ? 2 : 1;
      if (kind == 3) item = i % 2 ? others[rn(6)] : rn(26), item_class = 3 - item_class;
      ((uint32_ua *)(LIN(queue + 4)))[n] = (uint32_t)rn(4096) << 20 | item_class << 17 | item << 10 | (1 + rn(1000));
    }
    planet->queue = i % 20 == 18 ? 0 : queue;
    DS_W(0x4b74) = i % 5 != 3;
    DS_W(0x4c08) = (uint16_t)(shown_planet + (i % 7 == 6));
    if (i % 2) DIFF(25, 0x4900, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16));
    else DIFF(25, 0x47ea, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16));
  }
  DS_W(0x4b74) = 1;
  DS_W(0x4c08) = shown_planet;
  planet->queue = 0;
  DS_W(DESIGNER) = g_window;
}

static void scenarios(void)
{
  DS_W(0x14c) = 0;
  DS_D(DS_SHIP_DESIGNS) = MK_FP(MEM_SEL_DGROUP, DS_DEFAULT_SHIP_DESIGNS); /* as when the player opens the game: the last turns left another table here */
  whole_dialogs();
  open_designer();
  buttons();
  layouts();
  clicks();
  part_details();
  jammers();
  numbers();
  selections();
  drops();
  list_items();
  nth_designs();
  combos();
  part_lists();
  places();
  list_procedure();
  copied_names();
  queues();
  dialog_procedure();
}

int main(void) { return live_main(25, targets, sizeof targets / sizeof targets[0], play, scenarios); }
