/* Segment 32 (the report windows, the dialog with the scores, the text files and the dialog before the map is printed) DIFF against the original machine code. The game is started and plays some turns,
 * so that its windows, races and designs are there (see live.h); then the planets, fleets, recordings of battles and scores get other values that the game
 * could have. No test doubles. A script in emulated memory, which both runs of a DIFF see alike, uses the menus and closes what opens. */
#include "live.h"

#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/menu.h"
#include "src/pane.h"
#include "src/report.h"

static const LiveTarget targets[] = {{0x0000, 4}, {0x0654, 0}, {0x0798, 3}, {0x0a66, 5}, {0x0d70, 2}, {0x0fa8, 1}, {0x158e, 1},
                                     {0x1a0e, 1}, {0x2228, 3}, {0x22ba, 4}, {0x24e2, 5}, {0x357a, 6}, {0x35f0, 3}, {0x36d6, 2},
                                     {0x3758, 4}, {0x38b4, 3}, {0x3bb2, 2}, {0x3dc6, 2}, {0x4e6a, 4}, {0x5308, 2}, {0x5418, 5},
                                     {0x5954, 0}, {0x5ada, 0}, {0x67a8, 0}, {0x7382, 5}};

static void play(void)
{
  live_new_game(3, 0, 41);
  live_play_turns(3, 2);
}

enum { FLAGS = 0x791, POPUP = 0x0bbe, HEAP_BATTLES = 11, PLAYERS = 3, KINDS = 4, CANCEL = 2 };

/* Room in DGROUP, in the block of live.h. */
enum { RECORD = 0x400, BOX = 0x420, ROWS = 0x430, SCRIPT = 0x440 };
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }

static void empty_queue(void)
{
  uint32_t at = MK_FP(MEM_SEL_DGROUP, room(RECORD));
  for (unsigned n = 0; n < 400 && PeekMessage(at, 0, 0, 0, PM_REMOVE); n++) {}
}

/* ---- the galaxy ---- */

static uint32_t planet_xy(uint16_t id) { return DS_D((uint16_t)(DS_PLANET_XY + 4 * id)); }
static uint32_t few_or_many(void) { return rn(3) == 0 ? 0 : rn(rn(2) ? 200 : 40000); }
static uint16_t some_target(void) { return (uint16_t)(rn(2) ? 0 : 1 + rn(DS_W(0x7a))); }
static struct ShipDesign *design_of(unsigned player, bool starbase, unsigned n) { return (struct ShipDesign *)LIN(DS_D((starbase ? 0x10c : 0xbe) + 4 * player)) + n; }
static void some_planets(void)
{
  for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) {
    struct Planet *p = (struct Planet *)live_planet(n);
    bool own = rn(3) != 0;
    p->owner = (uint16_t)(own ? g_current_player : rn(2) ? 0xffff : 1 + rn(PLAYERS - 1));
    p->info_level = (uint8_t)(own && rn(9) ? 7 : 1 + rn(6));
    p->flags = (uint8_t)(rn(2) ? p->flags & ~2 : p->flags | 2);
    if (p->owner == 0xffff) p->flags &= (uint8_t)~2;
    p->starbase = (uint32_t)rn(10) | rn(8) << 4;
    for (unsigned k = 0; k < 3; k++) p->mineral_concentration_maybe[k] = (uint8_t)(1 + rn(120)), p->env_current[k] = p->env_original[k] = (uint8_t)rn(101);
    for (unsigned k = 0; k < 4; k++) p->surface_cargo[k] = few_or_many();
    if (rn(20) == 0) p->surface_cargo[rn(3)] = 1234567;
    if (own && p->surface_cargo[3] == 0) p->surface_cargo[3] = 1 + rn(12000);
    p->installations = rn(256) | rn(rn(2) ? 40 : 1200) << 8 | (uint32_t)rn(rn(2) ? 40 : 1200) << 20;
    p->installations_2 = (rn(2) ? 0 : rn(101)) | (p->installations_2 & ~(uint32_t)(PLANET_DEFENSES_MASK | PLANET_LEFTOVER_RESEARCH_ONLY)) |
                         (rn(2) ? PLANET_LEFTOVER_RESEARCH_ONLY : 0);
    p->driver_target = some_target();
    p->route_target = some_target();
  }
}

static struct Fleet *fleet_at(unsigned n) { return (struct Fleet *)LIN(live_fleet(n)); }
static unsigned fleets(void) { return DS_W(DS_FLEET_COUNT); }
static unsigned own_fleets(void) { return fleets() / 2; }
static void some_orders(struct Waypoint *w, unsigned task)
{
  memset(w->cargo_orders, 0, sizeof w->cargo_orders);
  if (task == WAYPOINT_TASK_TRANSPORT) {
    static const uint8_t alike[] = {ORDER_LOAD_ALL, ORDER_UNLOAD_ALL, ORDER_WAIT_FOR_PERCENT};
    unsigned how = rn(6), all = alike[rn(3)];
    for (unsigned n = 0; n < 5; n++) {
      unsigned order = how == 0 ? 0 : how == 1 ? (n == 4 ? ORDER_LOAD_DUNNAGE : n == 3 ? (all == ORDER_UNLOAD_ALL && rn(2) ? all : 0) : all) : rn(3) ? 0 : rn(10);
      if (how == 1 && rn(6) == 0 && n < 3) order = alike[rn(3)];
      bool percent = order == ORDER_FILL_TO_PERCENT || order == ORDER_WAIT_FOR_PERCENT;
      w->cargo_orders[n] = (uint16_t)(order << ORDER_TYPE_SHIFT | (order == 0 || how == 1 ? 0 : rn(percent ? 101 : 4001)));
    }
    if (how == 5) memcpy(w->cargo_orders, LINN((uint16_t)(DS_ZIP_ORDER_SETS + rn(ZIP_ORDER_SETS) * sizeof(struct ZipOrderSet))), sizeof w->cargo_orders);
  } else {
    w->cargo_orders[0] = (uint16_t)rn(7);
    w->cargo_orders[1] = (uint16_t)rn(13);
  }
}
static void some_waypoint(struct Waypoint *w, const struct Fleet *from, bool here)
{
  unsigned kind = rn(3), task = rn(10);
  uint32_t xy = (1000 + rn(400)) | (1000 + rn(400)) << 16;
  w->target_id = 0;
  if (kind == 0) {
    w->target_id = ((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id;
    xy = planet_xy(w->target_id);
  } else if (kind == 1) {
    const struct Fleet *f = fleet_at(rn(fleets()));
    w->target_id = f->id;
    xy = f->xy;
  }
  if (here) xy = from->xy;
  w->x = (uint16_t)xy;
  w->y = (uint16_t)(xy >> 16);
  w->flags = (uint16_t)(task | rn(12) << WAYPOINT_WARP_SHIFT | (kind == 0 ? WAYPOINT_TARGET_PLANET : kind == 1 ? WAYPOINT_TARGET_FLEET : WAYPOINT_TARGET_SPACE) |
                        (rn(3) ? 0x1000 : 0));
  some_orders(w, task);
}
static void some_fleets(void)
{
  for (unsigned n = 0; n < fleets(); n++) {
    struct Fleet *f = fleet_at(n);
    f->owner = (uint16_t)(n < own_fleets() ? 0 : n < own_fleets() + fleets() / 4 ? 1 : 2);
    f->id = (uint16_t)(f->owner << 9 | n);
  }
  for (unsigned n = 0; n < fleets(); n++) {
    struct Fleet *f = fleet_at(n);
    memset(f->ship_count, 0, sizeof f->ship_count);
    memset(f->damage, 0, sizeof f->damage);
    for (unsigned k = 1 + rn(4); k-- > 0;) f->ship_count[rn(16)] = (uint16_t)(1 + rn(rn(3) ? 5 : 900));
    f->planet_id = 0xffff;
    f->xy = (1000 + rn(400)) | (1000 + rn(400)) << 16;
    if (rn(2)) f->planet_id = ((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id, f->xy = planet_xy(f->planet_id);
    for (unsigned k = 0; k < 4; k++) f->cargo[k] = few_or_many();
    f->fuel = few_or_many();
    f->battle_plan = (uint8_t)rn(5);
    f->state_flags = rn(16) << 16 | (rn(2) ? 1048576 : 0);
    if (f->waypoints == 0) continue;
    uint8_t *header = LIN(f->waypoints);
    f->waypoint_count = (uint16_t)(header[2] >= 2 && rn(5) ? 2 : 1);
    header[3] = (uint8_t)f->waypoint_count;
    some_waypoint(FLEET_WAYPOINT(f->waypoints, 0), f, true);
    if (f->waypoint_count > 1) some_waypoint(FLEET_WAYPOINT(f->waypoints, 1), f, false);
  }
}
/* A design that the game could have: a hull with parts that fit into its slots. */
static void make_design(struct ShipDesign *d, bool starbase, unsigned n)
{
  uint16_t hull = (uint16_t)(starbase ? 32 + rn(5) : rn(32));
  const struct HullRecord *h = LIN(rt_call_orig(2, 0x507c, FAR_CDECL, 1, hull));
  memset(d, 0, sizeof *d);
  memcpy(d, h, offsetof(struct ShipDesign, version));
  d->hull = hull;
  snprintf((char *)d->name, sizeof d->name, "%s %u", starbase ? "Base" : "Ship", rn(8));
  for (unsigned s = 0; s < d->slot_count; s++) {
    uint16_t bit;
    do bit = (uint16_t)(1u << rn(16));
    while ((h->slots[s].category & bit) == 0);
    d->slots[s] = (struct DesignSlot){bit, (uint8_t)rn(5), (uint8_t)(s == 0 && !starbase ? h->slots[s].count : rn(h->slots[s].count + 1u))};
  }
  d->version = 7;
  d->flags = (uint8_t)(((starbase ? 16 : 0) + n) << 2);
}
static void some_designs(void)
{
  for (unsigned player = 0; player < PLAYERS; player++) {
    for (unsigned n = 0; n < 16; n++) make_design(design_of(player, false, n), false, n);
    for (unsigned n = 0; n < 10; n++) make_design(design_of(player, true, n), true, n);
  }
}

enum { BATTLES = 7, MOST_STACKS = 12 };
static uint32_t g_recordings;
static void some_battles(unsigned count)
{
  if (g_recordings == 0) g_recordings = rt_call_orig(12, 0x0232, FAR_CDECL, 2, 65480, HEAP_BATTLES);
  CHECK(FP_OFF(g_recordings) == 18);
  uint8_t *to = LIN(g_recordings);
  for (unsigned b = 0; b < count; b++) {
    struct BattleRecord *record = (struct BattleRecord *)to;
    unsigned stacks = 2 + rn(MOST_STACKS - 1);
    *record = (struct BattleRecord){.id = (uint16_t)(100 + b), .side_count = (uint8_t)(2 + rn(2)), .token_count = (uint8_t)stacks, .players = 7, .planet_id = 0xffff};
    record->xy = (1000 + rn(400)) | (1000 + rn(400)) << 16;
    if (rn(2)) record->planet_id = ((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id, record->xy = planet_xy(record->planet_id);
    struct BattleToken *tokens = (struct BattleToken *)(record + 1);
    for (unsigned n = 0; n < stacks; n++) {
      bool base = rn(6) == 0;
      tokens[n] = (struct BattleToken){.object_id = (uint16_t)rn(512), .owner = (uint8_t)rn(PLAYERS), .kind = base, .design_slot = (uint8_t)(base ? 16 + rn(10) : rn(16)),
                                       .square = (uint8_t)(rn(10) << 4 | rn(10)), .initiative = 5, .ship_count = (uint16_t)(base ? 1 : 1 + rn(rn(2) ? 5 : 400))};
    }
    to = (uint8_t *)(tokens + stacks);
    for (unsigned s = 0; s < 4; s++) {
      unsigned target = rn(stacks);
      *(struct BattleStep *)to = (struct BattleStep){.stack = (uint8_t)rn(stacks), .square = 0x44, .target = (uint8_t)target, .round_and_moves = (uint8_t)s, .hit_count = 1};
      to += sizeof(struct BattleStep);
      uint16_t killed = (uint16_t)rn(tokens[target].ship_count + 1u);
      *(struct BattleHit *)to = (struct BattleHit){(uint8_t)target, 4, (uint16_t)(s == 0 ? killed : 0), 0, 0};
      to += sizeof(struct BattleHit);
    }
    record->size = (uint16_t)(to - (uint8_t *)record);
  }
  *(uint16_ua *)to = 0xffff;
  DS_D(0xda0) = MK_FP(FP_SEG(g_recordings), 0);
  ((struct HeapSeg *)LIN(DS_D(0xda0)))->next = 0;
}
static void new_galaxy(void)
{
  some_designs();
  some_planets();
  some_fleets();
  some_battles(1 + rn(BATTLES));
}

/* ---- the reports ---- */

static const uint16_t reports[KINDS] = {DS_PLANET_REPORT, DS_FLEET_REPORT, DS_OTHER_FLEET_REPORT, DS_BATTLE_REPORT};
static const uint8_t columns[KINDS] = {PLANET_COLUMNS, FLEET_COLUMNS, OTHER_UTILITY + 1, BATTLE_COLUMNS};
static struct Report *open_one(void) { return LINN(g_report); }
static uint16_t some_cargo(void) { return (uint16_t)rn(g_report == DS_FLEET_REPORT ? 5 : 4); }
static void sort_now(void) { (void)rt_call_orig(32, 0x3bb2, FAR_CDECL, 2, open_one()->kind, open_one()->sort_column); }
static void some_sorting(void)
{
  struct Report *r = open_one();
  r->sort_column = (uint16_t)rn(columns[r->kind]);
  r->sort_cargo = some_cargo();
  r->ascending = (uint16_t)rn(2);
  r->sorted = 0;
  g_second_sort_column = (uint16_t)(rn(4) == 0 ? 0xffff : rn(columns[r->kind]));
  g_second_sort_cargo = some_cargo();
  g_second_sort_ascending = (uint16_t)rn(2);
}
static void close_report(void)
{
  if (g_report_window != 0) DestroyWindow(g_report_window);
  empty_queue();
}
static uint16_t open_report(unsigned kind)
{
  static const uint16_t items[KINDS] = {IDM_REPORT_PLANETS, IDM_REPORT_FLEETS, IDM_REPORT_ENEMY_FLEETS, IDM_REPORT_BATTLES};
  close_report();
  SendMessage(g_main_window, WM_COMMAND, items[kind], 0);
  CHECK(g_report_window != 0 && g_report == reports[kind]);
  ShowWindow(g_report_window, SW_SHOW);
  empty_queue();
  return g_report_window;
}
static void some_columns(void)
{
  struct Report *r = open_one();
  r->shown_columns = rn(3) == 0 ? 0xffffffffu : (uint32_t)(rn(0x10000) | rn(0x10000)) | 0xffff0001u;
  r->first_column = (int16_t)(rn(2) ? 1 : 1 + rn(4));
}

static void columns_and_cells(void)
{
  for (unsigned kind = 0; kind < KINDS; kind++) {
    if (!live_want("22ba") && !live_want("24e2") && !live_want("0798") && !live_want("0654")) break;
    new_galaxy();
    uint16_t window = open_report(kind), dc = GetDC(window);
    (void)SelectObject(dc, g_font_arial_bold_8pt);
    if (live_want("22ba"))
      for (unsigned c = 0; c < columns[kind]; c++)
        for (unsigned k = 0; k < 3; k++) DIFF(32, 0x22ba, FAR_CDECL, kind, c, k ? room(RECORD) : DS_TEXT_BUFFER, k == 1 ? 0 : dc);
    if (live_want("22ba")) DIFF(32, 0x22ba, FAR_CDECL, KINDS, 0, room(RECORD), dc);
    if (live_want("24e2"))
      for (unsigned i = 0; i < 40; i++) {
        new_galaxy();
        g_report = reports[kind];
        some_sorting();
        sort_now();
        g_ui_flags_d_maybe = (uint8_t)((g_ui_flags_d_maybe & ~2) | (rn(2) ? 2 : 0));
        for (unsigned c = 0; c < columns[kind]; c++) {
          if (open_one()->row_count == 0) continue;
          int16_t left = (int16_t)rn(60), top = (int16_t)rn(60);
          *(RECT16 *)LINN(room(BOX)) = (RECT16){left, top, (int16_t)(left + (rn(4) ? 2 * open_one()->half_widths[c] : 25)), (int16_t)(top + g_text_line_height + 4)};
          DIFF(32, 0x24e2, FAR_CDECL, dc, room(BOX), kind, rn(open_one()->row_count), c);
        }
      }
    if (live_want("0798") || live_want("0654"))
      for (unsigned i = 0; i < 24; i++) {
        SetWindowPos(window, 0, 0, 0, (int16_t)(300 + rn(500)), (int16_t)(220 + rn(200)), 6);
        some_columns();
        DIFF(32, 0x0654, FAR_CDECL);
        if (i % 6 == 0) {
          new_galaxy();
          some_sorting();
          sort_now();
          SendMessage(window, WM_SIZE, 0, 0);
        }
        RECT16 *box = LINN(room(BOX));
        GetClientRect(window, MK_FP(MEM_SEL_DGROUP, room(BOX)));
        if (i % 3 == 1) box->top = (int16_t)rn(150), box->bottom = (int16_t)(box->top + 1 + rn(80));
        if (i % 3 == 2) box->left = (int16_t)rn(300), box->right = (int16_t)(box->left + 1 + rn(200));
        g_ui_flags_d_maybe = (uint8_t)((g_ui_flags_d_maybe & ~2) | (rn(2) ? 2 : 0));
        if (live_want("0798")) DIFF(32, 0x0798, FAR_CDECL, window, dc, room(BOX));
      }
    ReleaseDC(window, dc);
    open_one()->shown_columns = 0xffffffffu;
    open_one()->first_column = 1;
  }
  close_report();
}

static void fleet_texts(void)
{
  uint16_t dc = GetDC(g_main_window);
  if (live_want("357a"))
    for (unsigned i = 0; i < 60; i++) {
      uint32_t value = i % 6 == 5 ? 0xffffffffu : rn(rn(2) ? 3000 : 60000) * (rn(3) ? 1 : 1000);
      DIFF(32, 0x357a, FAR_CDECL, dc, 60 + rn(60), rn(60), (uint16_t)((int)rn(6) - 1), (uint16_t)value, (uint16_t)(value >> 16));
    }
  if (live_want("35f0") || live_want("36d6") || live_want("3758") || live_want("38b4"))
    for (unsigned i = 0; i < 60; i++) {
      new_galaxy();
      for (unsigned n = 0; n < own_fleets(); n++) {
        uint32_t f = live_fleet(n);
        if (fleet_at(n)->waypoints == 0) continue;
        if (i % 9 == 8) fleet_at(n)->fuel = 0;
        DIFF(32, 0x36d6, FAR_CDECL, FP_OFF(f), FP_SEG(f));
        DIFF(32, 0x35f0, FAR_CDECL, FP_OFF(f), FP_SEG(f), i % 3 ? dc : 0);
        DIFF(32, 0x3758, FAR_CDECL, i % 3 ? dc : 0, FP_OFF(f), FP_SEG(f), i % 4 ? room(RECORD) : 0);
        DIFF(32, 0x38b4, FAR_CDECL, FP_OFF(f), FP_SEG(f), room(RECORD));
      }
    }
  ReleaseDC(g_main_window, dc);
}

static void sorting(void)
{
  close_report();
  if (live_want("3dc6"))
    for (unsigned i = 0; i < 900; i++) {
      if (i % 30 == 0) new_galaxy();
      unsigned kind = i % KINDS;
      g_report = reports[kind];
      some_sorting();
      open_one()->sort_column = (uint16_t)(i / KINDS % columns[kind]);
      sort_now();
      some_sorting();
      open_one()->sort_column = (uint16_t)(i / KINDS % columns[kind]);
      if (open_one()->row_count == 0) continue;
      const uint16_ua *order = LIN(g_report_order);
      DS_W(room(ROWS)) = order[rn(open_one()->row_count)];
      DS_W(room(ROWS) + 2) = order[rn(open_one()->row_count)];
      DIFF(32, 0x3dc6, FAR_CDECL, room(ROWS), room(ROWS) + 2);
    }
  if (live_want("3bb2"))
    for (unsigned i = 0; i < 160; i++) {
      if (i % 10 == 0) new_galaxy();
      if (i == 100) open_report(0);
      if (i == 130) close_report();
      g_report = reports[i % KINDS];
      some_sorting();
      open_one()->sorted = (uint16_t)(i % 7 == 6);
      DIFF(32, 0x3bb2, FAR_CDECL, i == 77 ? 5 : i % KINDS, i % 3 ? open_one()->sort_column : rn(columns[i % KINDS]));
      g_report = g_report_window != 0 ? reports[0] : 0;
    }
  if (live_want("5308"))
    for (unsigned i = 0; i < 120; i++) {
      if (i % 10 == 0) new_galaxy();
      if (i % 20 == 0) close_report();
      if (i % 20 == 5) open_report(i / 20 % KINDS);
      unsigned kind = i % 3 == 0 && g_report != 0 ? open_one()->kind : rn(2);
      if (i % 20 < 5 && i % 2) g_report = reports[rn(2)];
      uint8_t flags = g_ui_flags_a_maybe;
      if (i % 17 == 16) g_ui_flags_a_maybe |= 2;
      if (i % 19 == 18) g_busy_flag_maybe = 1;
      DIFF(32, 0x5308, FAR_CDECL, kind, i % 4 == 3 ? 2 : i % 3 == 2 ? 0 : 1);
      g_ui_flags_a_maybe = flags;
      g_busy_flag_maybe = 0;
      if (g_report_window == 0) g_report = 0;
      else g_report = reports[i / 20 % KINDS];
      empty_queue();
    }
  close_report();
}

/* ---- the user ---- */

/* A menu gets `down` times the key Down and then Return or Escape; for a menu in the menu `inner` times Down and Return follow. Anything else that opens is
 * closed. */
struct Script { uint16_t down, choose, tries, inner; };
static struct Script *script(void) { return LINN(room(SCRIPT)); }
static void key(uint16_t vk)
{
  uint32_t now = GetTickCount();
  rt_input_key(vk, 1, 1, now);
  rt_input_key(vk, 1, 0, now + 1);
}
static bool user(void)
{
  struct Script *s = script();
  UMenuTrackInfo info;
  if (user_menu_track_info(&info)) {
    if (s->down > 0) s->down--, key(VK_DOWN);
    else if (s->inner > 0) s->down = (uint16_t)(s->inner - 1), s->inner = 0, key(VK_RETURN);
    else key(s->choose ? VK_RETURN : VK_ESCAPE), s->choose = 0;
    return true;
  }
  if (s->tries++ > 60) return false;
  if (DS_W(POPUP) != 0) return PostMessage(DS_W(POPUP), WM_RBUTTONUP, 0, 0) != 0;
  uint16_t active = GetActiveWindow();
  if (active == 0 || active == g_main_window || active == g_report_window || active == g_score_window) return false;
  return PostMessage(active, WM_COMMAND, CANCEL, 0) != 0;
}
static void user_will(unsigned down, bool choose)
{
  empty_queue();
  *script() = (struct Script){(uint16_t)down, choose, 0, 0};
}

static void menus(void)
{
  if (!live_want("4e6a")) return;
  new_galaxy();
  user_wait_hook = user;
  for (unsigned kind = 0; kind < KINDS; kind++) {
    open_report(kind);
    for (unsigned i = 0; i < 60; i++) {
      some_sorting();
      some_columns();
      user_will(rn(i % 2 ? 6 : 20), i % 5 != 4);
      if (i % 3 == 0 && kind < 2) user_will(1 + rn(2), i % 5 != 4), script()->inner = (uint16_t)(1 + rn(5));
      DIFF(32, 0x4e6a, FAR_CDECL, 40, 10, i % 3 == 0 && kind < 2 ? (kind ? FLEET_CARGO : PLANET_MINERALS + rn(3)) : rn(columns[kind]), rn(2));
    }
    open_one()->shown_columns = 0xffffffffu;
    open_one()->first_column = 1;
  }
  user_wait_hook = NULL;
  close_report();
}

/* A place inside a column. The window only sends such clicks; behind the third mineral the original would show a word of its stack that was never set. */
static unsigned inside(unsigned column)
{
  const struct Report *r = open_one();
  unsigned left = 2;
  for (unsigned n = 0; n < column; n++)
    if ((r->shown_columns >> n & 1) != 0 && (n == 0 || r->first_column <= (int)n)) left += 2 * r->half_widths[n];
  return left + rn(2 * r->half_widths[column]);
}
/* The pop-up about the best defense gets a byte that 9:0x1586 never sets: what earlier calls left on the stack, for the original a byte of the offset of the
 * planet that 9:0x2ed8 kept there. It is 0 for the first planets of the table, as in the run in C, so only those are clicked for it. */
static bool has_clean_offset(int row)
{
  enum { CLEAN = 4 };
  return ((const uint16_ua *)LIN(g_planet_report_order))[row] < CLEAN;
}
static void clicks(void)
{
  if (!live_want("5418")) return;
  user_wait_hook = user;
  for (unsigned kind = 0; kind < KINDS; kind++) {
    for (unsigned i = 0; i < 80; i++) {
      if (i % 16 == 0) {
        new_galaxy();
        open_report(kind);
        some_columns();
      }
      struct Report *r = open_one();
      if (r->row_count == 0) continue;
      int row = (int)rn(r->row_count);
      unsigned column = i % columns[kind];
      if (kind == REPORT_OTHER_FLEETS && i % 3) {
        row = -1 - (int)rn(i % 7 == 6 ? 3 : 2);
        g_other_fleet_row = (uint16_t)(i % 5 == 0 ? 0 : i % 5 == 1 ? r->row_count - 1 : rn(r->row_count));
      }
      if (i % 27 == 26) g_transfer_mode = 1, g_production_dialog = g_main_window;
      user_will(0, false);
      if (kind == REPORT_PLANETS && column == PLANET_DEFENSES) {
        for (row = 0; row < r->row_count && !has_clean_offset(row);) row++;
        if (row == r->row_count) continue;
      }
      DIFF(32, 0x5418, FAR_CDECL, inside(column), 30 + rn(60), kind, column, (uint16_t)row);
      g_transfer_mode = 0xffff;
      g_production_dialog = 0;
      if (DS_W(POPUP) != 0) DestroyWindow(DS_W(POPUP)), DS_W(POPUP) = 0;
      ReleaseCapture();
    }
  }
  DIFF(32, 0x5418, FAR_CDECL, 0, 0, KINDS, 0, 0);
  close_report();
  g_report = 0;
  DIFF(32, 0x5418, FAR_CDECL, 0, 0, REPORT_OTHER_FLEETS, 0, 0xffff);
  user_wait_hook = NULL;
}

static void REPORT(uint16_t message, uint16_t wParam, uint16_t low, uint16_t high) { DIFF(32, 0x0000, FAR_PASCAL, g_report_window, message, wParam, high, low); }
static void report_windows(void)
{
  if (!live_want("0000")) return;
  user_wait_hook = user;
  for (unsigned kind = 0; kind < KINDS; kind++) {
    new_galaxy();
    uint16_t window = open_report(kind), dc = GetDC(window);
    struct Report *r = open_one();
    REPORT(WM_ERASEBKGND, dc, 0, 0);
    REPORT(WM_GETMINMAXINFO, 0, room(RECORD), MEM_SEL_DGROUP);
    REPORT(WM_COMMAND, 77, 0, 0);
    REPORT(WM_MOUSEMOVE, 0, 5, 5);
    for (unsigned i = 0; i < 40; i++) {
      SetWindowPos(window, 0, 0, 0, (int16_t)(300 + rn(500)), (int16_t)(160 + rn(300)), 6);
      if (i % 4 == 0) some_columns();
      r->first_row = (int16_t)rn((unsigned)r->row_count + 1);
      REPORT(WM_SIZE, 0, 0, 0);
      SendMessage(window, WM_SIZE, 0, 0); /* a DIFF puts the state back; now the first row is one that the window can have */
      InvalidateRect(window, 0, 1);
      REPORT(WM_PAINT, 0, 0, 0);
      static const uint8_t requests[] = {SB_LINEUP, SB_LINEDOWN, SB_PAGEUP, SB_PAGEDOWN, SB_THUMBPOSITION, SB_THUMBTRACK, SB_TOP, SB_BOTTOM, SB_ENDSCROLL};
      for (unsigned k = 0; k < 3; k++) {
        REPORT(WM_VSCROLL, requests[rn(9)], (uint16_t)rn(20), r->vertical_bar);
        REPORT(WM_HSCROLL, requests[rn(9)], (uint16_t)rn(15), r->horizontal_bar);
      }
      static const uint16_t buttons[] = {WM_LBUTTONDOWN, WM_RBUTTONDOWN, WM_LBUTTONDBLCLK};
      uint8_t flags = DS_B(FLAGS);
      user_will(rn(8), rn(2));
      if (i % 7 == 6) DS_B(FLAGS) |= 8;
      REPORT(buttons[rn(3)], 0, (uint16_t)(i % 9 == 8 ? rn(3) : rn(700)), (uint16_t)(i % 11 == 10 ? rn(3) : rn(i % 3 ? 250 : 20)));
      DS_B(FLAGS) = flags;
      if (DS_W(POPUP) != 0) DestroyWindow(DS_W(POPUP)), DS_W(POPUP) = 0;
      ReleaseCapture();
      if (g_report_window == 0) break;
    }
    ReleaseDC(window, dc);
    r->shown_columns = 0xffffffffu;
    r->first_column = 1;
    REPORT(WM_CREATE, 0, 0, 0);
    if (kind % 2) REPORT(WM_COMMAND, CANCEL, 0, 0);
    else REPORT(WM_DESTROY, 0, 0, 0), g_report = reports[kind], DestroyWindow(window), g_report = 0;
    empty_queue();
  }
  user_wait_hook = NULL;
}

/* ---- the scores ---- */

enum { MOST_RECORDS = 100 };
static struct ScoreRecord some_score(void)
{
  struct ScoreRecord s = {.id_flags = (uint16_t)((rn(5) ? SCORE_VALID : 0) | (rn(4) == 0 ? SCORE_WINNER : 0) | (rn(256) << 6 & SCORE_MET_MASK))};
  s.rank = (uint16_t)(1 + rn(PLAYERS));
  s.score = rn(rn(2) ? 30 : 9000);
  s.resources = rn(2) ? rn(60000) : rn(60000) * 9;
  s.planets = (uint16_t)rn(rn(2) ? 6 : 400);
  s.starbases = (uint16_t)rn(40);
  for (unsigned n = 0; n < 3; n++) s.ships[n] = (uint16_t)(rn(2) ? rn(300) : rn(8192) | rn(4) << 13);
  s.tech = (uint16_t)rn(157);
  return s;
}
static uint32_t g_history[PLAYERS];
static void new_scores(unsigned i)
{
  static const uint16_t turns[] = {0, 3, 20, 49, 52, 77, 100, 101, 240};
  g_current_turn = turns[i % 9];
  static const uint8_t victory[] = {1, 0, 1};
  for (unsigned p = 0; p < PLAYERS; p++) {
    ((struct ScoreRecord *)LIN(g_score_table))[p] = some_score();
    bool out = rn(5) == 0;
    player_row((uint16_t)p)->status_flags = (uint8_t)((player_row((uint16_t)p)->status_flags & ~1) | out);
    player_row((uint16_t)p)->turn_flags = (uint8_t)((player_row((uint16_t)p)->turn_flags & ~1) | out);
    if (g_history[p] == 0) g_history[p] = rt_call_orig(12, 0x0232, FAR_CDECL, 2, MOST_RECORDS * sizeof(struct ScoreRecord), 6);
    g_score_history[p] = i % 11 == 10 || rn(6) == 0 ? 0 : g_history[p];
    unsigned count = i % 5 == 4 ? 1 : g_current_turn < MOST_RECORDS ? g_current_turn : MOST_RECORDS;
    if (rn(9) == 0) count = 0;
    static const uint16_t sizes[] = {1, 3, 20, 50, 110, 280, 580, 1190, 5000, 8000};
    unsigned size = sizes[(i / 3) % 10];
    for (unsigned n = 0; n < count; n++) {
      struct ScoreRecord s = some_score();
      s.rank = (uint16_t)(g_current_turn - count + n);
      s.score = rn(size);
      s.resources = rn(size) * (rn(2) ? 1 : i % 4 == 3 ? 9 : 1);
      s.planets = (uint16_t)rn(size);
      ((struct ScoreRecord *)LIN(g_history[p]))[n] = s;
    }
    g_score_history_counts[p] = (uint16_t)count;
  }
  for (unsigned n = 0; n < 12; n++) { /* the conditions: bit 7 = it counts */
    uint8_t *condition = LINN((uint16_t)(0x70 + offsetof(struct GameHeader, victory_conditions) + n));
    *condition = (uint8_t)((*condition & 0x7f) | (rn(3) == 0 ? 0 : victory[n % 3] | rn(2) ? 0x80 : 0));
  }
}
static uint16_t open_scores(unsigned view)
{
  DS_B(0x795) = (uint8_t)((DS_B(0x795) & ~0x18) | view << 3);
  uint16_t instance = DS_W(0x54f4);
  uint16_t window = CreateDialog(instance, 0x66, DS_W(0x2806), MakeProcInstance(MK_FP(SEG_SEL(32), 0x0a66), instance));
  CHECK(window != 0 && g_score_window == window);
  ShowWindow(window, SW_SHOW);
  empty_queue();
  return window;
}
static uint16_t g_scores;
static void SCORES(uint16_t message, uint16_t wParam, uint16_t low, uint16_t high) { DIFF(32, 0x0a66, FAR_PASCAL, g_scores, message, wParam, high, low); }
static void set_number(unsigned n) { g_report_flags_maybe = (uint8_t)((g_report_flags_maybe & 0xf0) | n); }
static void set_view(unsigned view)
{
  DS_B(0x795) = (uint8_t)((DS_B(0x795) & ~0x18) | view << 3);
  (void)rt_call_orig(32, 0x0d70, FAR_CDECL, 2, g_scores, view);
}
static void score_dialog(uint16_t dc)
{
  user_wait_hook = user;
  uint32_t record = MK_FP(MEM_SEL_DGROUP, room(RECORD));
  for (unsigned i = 0; i < 36; i++) {
    new_scores(i);
    set_view(i % 3);
    InvalidateRect(g_scores, 0, 1);
    SCORES(WM_PAINT, 0, 0, 0);
    *(POINT16 *)LIN(record) = (POINT16){30, (int16_t)(i % 4 ? rn(40) : 10)};
    ClientToScreen(g_scores, record);
    POINT16 at = *(POINT16 *)LIN(record);
    rt_input_mouse(at.x, at.y, 0, i);
    empty_queue();
    SCORES(WM_SETCURSOR, 0, 0, 0);
    set_number(rn(8));
    user_will(rn(9), i % 5 != 4);
    SCORES(i % 2 ? WM_LBUTTONDOWN : WM_RBUTTONDOWN, 0, 30, (uint16_t)(i % 4 == 3 ? rn(80) : 12));
    if (i % 4 == 0) DS_B(FLAGS) |= 8;
    SCORES(WM_COMMAND, 198, 0, 0);
    SCORES(WM_INITDIALOG, 0, 0, 0);
    DS_B(FLAGS) &= (uint8_t)~8;
  }
  SCORES(WM_ERASEBKGND, dc, 0, 0);
  SCORES(WM_LBUTTONDBLCLK, 0, 30, 12);
  SCORES(WM_COMMAND, 77, 0, 0);
  SCORES(WM_COMMAND, 118, 0, 0);
  SCORES(WM_COMMAND, CANCEL, 0, 0);
  user_wait_hook = NULL;
}
static void scores(void)
{
  if (live_want("2228"))
    for (unsigned i = 0; i < 200; i++) {
      *(struct ScoreRecord *)LINN(room(RECORD)) = some_score();
      if (i % 9 == 0) ((struct ScoreRecord *)LINN(room(RECORD)))->ships[rn(3)] = (uint16_t)rn(65536);
      DIFF(32, 0x2228, FAR_CDECL, room(RECORD), MEM_SEL_DGROUP, i % 20 == 19 ? 0xffff : i % 10);
    }
  if (!live_want("0d70") && !live_want("0fa8") && !live_want("158e") && !live_want("1a0e") && !live_want("0a66")) return;
  new_scores(1);
  g_scores = open_scores(0);
  uint16_t dc = GetDC(g_scores);
  for (unsigned i = 0; i < 90; i++) {
    new_scores(i);
    set_view(i % 3);
    if (live_want("0d70")) {
      uint16_t players = g_player_count;
      if (i % 6 == 5) g_player_count = 11;
      DIFF(32, 0x0d70, FAR_CDECL, g_scores, i % 3);
      g_player_count = players;
    }
    if (live_want("0fa8")) set_view(1), DIFF(32, 0x0fa8, FAR_CDECL, dc);
    if (live_want("158e")) set_view(0), DIFF(32, 0x158e, FAR_CDECL, dc);
    set_number(rn(3) ? (rn(2) ? 7 : 6) : rn(8));
    if (live_want("1a0e")) set_view(2), DIFF(32, 0x1a0e, FAR_CDECL, dc);
  }
  if (live_want("0a66")) score_dialog(dc);
}

/* ---- the text files ---- */

/* A DIFF compares the files too, because the runtime keeps them in the emulated memory, and takes them away again. */
enum { GAME_NAME = 0x5764, DETAILS = 0x20, EXPORTS = 3 };
static void write_file_diff(unsigned which)
{
  user_wait_hook = user;
  user_will(0, false);
  if (which == 0) DIFF(32, 0x5954, FAR_CDECL);
  if (which == 1) DIFF(32, 0x5ada, FAR_CDECL);
  if (which == 2) DIFF(32, 0x67a8, FAR_CDECL);
  user_wait_hook = NULL;
}
/* A disk with room for only a few bytes more: a write fails after the file is open. */
static void fill_disk(void)
{
  static uint8_t bytes[1 << 20];
  char name[16];
  unsigned n = 0;
  for (size_t size = sizeof bytes; size >= 16;) {
    snprintf(name, sizeof name, "FULL%u.TMP", n);
    if (n < 90 && vfs_put(name, bytes, size) == 0) n++;
    else vfs_unlink(name), size /= 2;
  }
}
static void empty_disk(void)
{
  char name[16];
  for (unsigned n = 0; n < 100; n++) snprintf(name, sizeof name, "FULL%u.TMP", n), vfs_unlink(name);
}
static void text_files(void)
{
  static const char *const tags[EXPORTS] = {"5954", "5ada", "67a8"};
  close_report();
  for (unsigned which = 0; which < EXPORTS; which++) {
    if (!live_want(tags[which])) continue;
    uint8_t flags = g_report_flags_maybe;
    for (unsigned i = 0; i < (which == 0 ? 3 : 14); i++) {
      new_galaxy();
      if (which == 1)
        for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) ((struct Planet *)live_planet(n))->population_estimate_maybe = (uint16_t)(rn(2) ? rn(4096) : rn(65536));
      if (which == 2)
        for (unsigned n = 0; n < fleets(); n++) {
          if (fleet_at(n)->waypoints == 0) fleet_at(n)->waypoint_count = 0;
          if (n >= own_fleets() || fleet_at(n)->waypoints == 0) fleet_at(n)->version = (uint8_t)(1 + rn(6)), fleet_at(n)->state_flags |= rn(65536);
          fleet_at(n)->cargo[rn(4)] = rn(5000);
        }
      uint32_t plans = DS_D(DS_BATTLE_PLAN_PTRS + 4);
      if (i % 3 == 2) DS_D(DS_BATTLE_PLAN_PTRS + 4) = 0;
      g_report_flags_maybe = (uint8_t)((flags & ~DETAILS) | (i % 4 ? DETAILS : 0));
      write_file_diff(which);
      DS_D(DS_BATTLE_PLAN_PTRS + 4) = plans;
    }
    /* No game, no player, no such folder, a full disk, no planets and no fleets. */
    uint32_t game = g_game_id;
    g_game_id = 0;
    write_file_diff(which);
    g_game_id = game;
    g_current_player = NO_PLAYER;
    write_file_diff(which);
    g_current_player = 0;
    char name[40];
    snprintf(name, sizeof name, "%s", (char *)LINN(GAME_NAME));
    strcpy(LINN(GAME_NAME), "NOFOLDER\\GAME");
    write_file_diff(which);
    strcpy(LINN(GAME_NAME), name);
    fill_disk();
    write_file_diff(which);
    empty_disk();
    uint16_t planets = DS_W(DS_PLANET_COUNT), all = DS_W(0x7a), fleet_count = fleets();
    DS_W(DS_PLANET_COUNT) = DS_W(0x7a) = DS_W(DS_FLEET_COUNT) = 0;
    write_file_diff(which);
    DS_W(DS_PLANET_COUNT) = planets, DS_W(0x7a) = all, DS_W(DS_FLEET_COUNT) = fleet_count;
    if (which == 2) { /* a hole in the table ends the list; it is the first entry, because the search for a fleet by its number cannot pass a hole */
      uint32_ua *entry = (uint32_ua *)LIN(g_fleet_table);
      uint32_t first = *entry;
      *entry = 0;
      write_file_diff(which);
      *entry = first;
    }
    g_report_flags_maybe = flags;
  }
}

/* ---- the dialog before the map is printed ---- */

static uint16_t g_map_dialog;
static void MAP(uint16_t message, uint16_t wParam, uint16_t low, uint16_t high)
{
  user_wait_hook = user;
  user_will(0, false);
  DIFF(32, 0x7382, FAR_PASCAL, g_map_dialog, message, wParam, high, low);
  user_wait_hook = NULL;
}
static void map_dialog(void)
{
  enum { FIRST = 268, SECOND = 269 };
  static const char *const typed[] = {"3", "", "0", "x", "9", "12", "1", ":", "\xe4"};
  if (!live_want("7382")) return;
  uint16_t instance = DS_W(0x54f4);
  g_map_dialog = CreateDialog(instance, 0xd6, DS_W(0x2806), MakeProcInstance(MK_FP(SEG_SEL(32), 0x7382), instance));
  CHECK(g_map_dialog != 0);
  ShowWindow(g_map_dialog, SW_SHOW);
  empty_queue();
  uint16_t dc = GetDC(g_map_dialog);
  uint32_t text = MK_FP(MEM_SEL_DGROUP, room(RECORD));
  g_map_pages[0] = 4, g_map_pages[1] = 9;
  MAP(WM_INITDIALOG, 0, 0, 0);
  MAP(WM_ERASEBKGND, dc, 0, 0);
  for (uint16_t kind = 0; kind < 7; kind++) MAP(WM_CTLCOLOR, dc, g_map_dialog, kind);
  for (unsigned n = 0; n < sizeof typed / sizeof typed[0]; n++) {
    for (uint16_t id = FIRST; id <= SECOND; id++) {
      uint16_t field = GetDlgItem(g_map_dialog, id);
      strcpy(LIN(text), "1");
      SetWindowText(GetDlgItem(g_map_dialog, (uint16_t)(FIRST + SECOND - id)), text);
      strcpy(LIN(text), typed[n]);
      SetWindowText(field, text);
      MAP(WM_COMMAND, IDOK, 0, 0);
      strcpy(LIN(text), typed[n]);
      SetWindowText(field, text);
      MAP(WM_COMMAND, id, field, EN_UPDATE);
      /* The dialog has already corrected the field; the title of the dialog keeps the text as it was typed. */
      strcpy(LIN(text), typed[n]);
      SetWindowText(g_map_dialog, text);
      MAP(WM_COMMAND, id, g_map_dialog, EN_UPDATE);
      MAP(WM_COMMAND, id, field, EN_CHANGE);
    }
  }
  MAP(WM_COMMAND, 118, 0, 0);
  MAP(WM_COMMAND, 77, 0, 0);
  MAP(WM_LBUTTONDOWN, 0, 5, 5);
  MAP(WM_COMMAND, CANCEL, 0, 0);
  ReleaseDC(g_map_dialog, dc);
}

static void scenarios(void)
{
  DS_W(0x14c) = 0;
  columns_and_cells();
  fleet_texts();
  sorting();
  menus();
  clicks();
  report_windows();
  scores();
  text_files();
  map_dialog();
}

int main(void) { return live_main(32, targets, sizeof targets / sizeof targets[0], play, scenarios); }
