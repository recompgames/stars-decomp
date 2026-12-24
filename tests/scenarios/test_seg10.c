/* Segment 10 (the pane of the selected fleet: its tiles, its controls, what a fleet can carry) DIFF against the original machine code.
 * The game is started and plays some turns, so that its windows, planets, fleets and designs are there (see live.h); no test doubles. */
#include "live.h"

#include "runtime/dialog.h"
#include "src/pane.h"

static const LiveTarget targets[] = {
    {0x0000, 3}, {0x06bc, 3}, {0x1106, 3}, {0x12d0, 3}, {0x1590, 3}, {0x19d8, 2}, {0x19fe, 2}, {0x1a38, 1}, {0x1aec, 4}, {0x26b2, 2},
    {0x28a4, 1}, {0x292a, 3}, {0x29a0, 3},
};

static void play(void)
{
  live_new_game(3, 0, 41);
  live_play_turns(3, 12);
  live_scatter_objects();
}

/* Room in DGROUP for texts, in the block of live.h. */
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }

enum {
  THE_FLEET = DS_CURRENT_FLEET, KIND = 0x4b74, PLAYER = 0x14c, WAYPOINT_INDEX = 0x4b7a, FILL_TASKS = 0x5bc4, TASK_COMBO_AT = 0x5a48,
  FLEETS_COMBO = 0x54f2, WAYPOINT_LIST = 0x54fa, COMPOSITION_LIST = 0x539e, PLAN_COMBO = 0x2570, REPEAT_BOX = 0x267c, AMOUNT_EDIT = 0x83a,
  BUTTONS = 0x2912, REPORT_SORTED = 0x169c
};
static uint16_t g_pane, g_dc;

static struct Fleet *the_fleet(void) { return (struct Fleet *)LINN(THE_FLEET); }
static struct Fleet *fleet_n(unsigned n) { return (struct Fleet *)LIN(((uint32_ua *)LIN(DS_D(DS_FLEET_PTRS)))[n]); }
static struct Fleet *any_fleet(void) { return fleet_n(rn(DS_W(DS_FLEET_COUNT))); }
/* A fleet of the player, if there is one. */
static struct Fleet *own_fleet(uint16_t player)
{
  unsigned count = DS_W(DS_FLEET_COUNT), n = rn(count);
  for (unsigned k = 0; k < count && fleet_n(n)->owner != player; k++) n = (n + 1) % count;
  return fleet_n(n);
}
static void select_fleet(uint16_t id) { (void)rt_call_orig(9, 0x2a74, FAR_CDECL, 2, 2, id); }
static void select_planet(uint16_t id) { (void)rt_call_orig(9, 0x2a74, FAR_CDECL, 2, 1, id); }

/* The tile of the fleet pane that the function at `off` draws. */
static uint16_t tile_of(uint16_t off)
{
  for (unsigned k = 0; k < FLEET_TILES; k++) {
    uint16_t tile = (uint16_t)(DS_FLEET_TILES + 16 * k);
    if (DS_W(tile + 6) == off && DS_W(tile + 8) == SEG_SEL(10)) return tile;
  }
  CHECK(0);
  return DS_FLEET_TILES;
}
static void some_flags(uint16_t tile)
{
  struct PaneTile *t = (struct PaneTile *)LINN(tile);
  t->flags = (uint16_t)((t->flags & ~(TILE_HIDE | TILE_VALUES_ONLY | TILE_REPAINT | TILE_OPEN)) | (rn(8) ? TILE_OPEN : 0) |
                        (rn(4) == 0 ? TILE_HIDE : 0) | (rn(3) == 0 ? TILE_VALUES_ONLY : 0) | (rn(2) ? TILE_REPAINT : 0));
  if (rn(3) == 0) DS_B(0x792) ^= 8;                    /* compact tiles */
  if (rn(4) == 0) DS_W(0x267a) = (uint16_t)(10 + rn(9)); /* the height of a line of text */
}

static uint32_t planet_xy(uint16_t id) { return DS_D((uint16_t)(DS_PLANET_XY + 4 * id)); }
static void some_planet_values(struct Planet *p)
{
  p->owner = (uint16_t)(rn(2) ? 0xffff : rn(3));
  p->info_level = (uint8_t)rn(5);
}
/* The waypoint gets another target, task, warp and cargo orders. */
static void some_waypoint(struct Waypoint *w)
{
  unsigned kind = rn(3), task = rn(10);
  uint32_t xy;
  if (kind == 0) {
    struct Planet *p = (struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT)));
    some_planet_values(p);
    w->target_id = p->id;
    xy = planet_xy(p->id);
  } else if (kind == 1) {
    const struct Fleet *f = any_fleet();
    w->target_id = f->id;
    xy = f->xy;
  } else {
    w->target_id = 0;
    xy = (1000 + rn(400)) | (1000 + rn(400)) << 16;
  }
  if (rn(4) == 0) xy = own_fleet(0)->xy;
  w->x = (uint16_t)xy;
  w->y = (uint16_t)(xy >> 16);
  unsigned target = kind == 0 ? WAYPOINT_TARGET_PLANET : kind == 1 ? WAYPOINT_TARGET_FLEET : WAYPOINT_TARGET_SPACE;
  w->flags = (uint16_t)(task | rn(12) << WAYPOINT_WARP_SHIFT | target);
  if (task == WAYPOINT_TASK_TRANSPORT) {
    for (unsigned n = 0; n < 5; n++) {
      unsigned order = rn(10); /* an amount in percent is at most 100 */
      bool percent = order == ORDER_FILL_TO_PERCENT || order == ORDER_WAIT_FOR_PERCENT;
      w->cargo_orders[n] = (uint16_t)(order << ORDER_TYPE_SHIFT | rn(percent || rn(2) ? 101 : 4001));
    }
  } else {
    memset(w->cargo_orders, 0, sizeof w->cargo_orders);
    w->cargo_orders[0] = (uint16_t)rn(3);
    w->cargo_orders[1] = (uint16_t)rn(10);
  }
}
/* The design gets parts of any kind: cargo pods, tanks, mining robots, mine layers, colonization modules. */
static void some_design(struct ShipDesign *d)
{
  d->hull = (uint16_t)rn(37); /* 32 ship hulls and 5 starbase hulls */
  d->slot_count = (uint8_t)rn(8);
  for (unsigned n = 0; n < d->slot_count; n++) {
    d->slots[n].category = (uint16_t)(rn(2) ? 4096 : rn(3) == 0 ? 2048 : 1u << rn(13));
    d->slots[n].item = (uint8_t)(rn(2) ? rn(8) : rn(18));
    d->slots[n].count = (uint8_t)(rn(4));
  }
}
static struct ShipDesign *design_of(uint16_t player, unsigned n) { return (struct ShipDesign *)LIN(DS_D(DS_SHIP_DESIGNS + 4 * player)) + n; }
/* The fleet gets ships that can mine, lay mines or colonize. */
static void some_workers(struct Fleet *f)
{
  unsigned n = rn(16);
  struct ShipDesign *d = design_of(f->owner, n);
  some_design(d);
  static const uint16_t categories[] = {0x80, 0x100, 4096};
  d->slot_count = (uint8_t)(1 + rn(4));
  for (unsigned k = 0; k < d->slot_count; k++) {
    d->slots[k].category = categories[rn(3)];
    d->slots[k].item = (uint8_t)rn(d->slots[k].category == 4096 ? 3 : 8);
    d->slots[k].count = (uint8_t)(1 + rn(8));
  }
  f->ship_count[n] = (uint16_t)(1 + rn(60));
  struct Player *me = player_row(f->owner);
  if (rn(2))
    for (unsigned k = 0; k < TECH_FIELD_COUNT; k++) me->tech_levels[k] = (int8_t)rn(27);
}
static void some_cargo(struct Fleet *f)
{
  for (unsigned n = 0; n < 4; n++)
    if (rn(2)) f->cargo[n] = rn(3) == 0 ? 0 : rn(20000);
  if (rn(2)) f->fuel = rn(3) == 0 ? 0 : rn(20000);
}

/* A fleet of the player becomes the selected one and gets other waypoints, another one of which is selected. */
static void some_fleet(unsigned i)
{
  DS_W(PLAYER) = 0;
  if (i % 7 == 6) select_planet(((struct Planet *)live_planet(0))->id);
  select_fleet(own_fleet(0)->id);
  struct Fleet *f = the_fleet();
  if (i % 3 == 0) some_design(design_of(0, rn(16)));
  if (i % 3 == 1) some_workers(f);
  if (i % 4 == 0) some_cargo(f);
  if (i % 5 == 0) f->flags ^= 2;
  if (i % 6 == 0) f->planet_id = 0xffff;
  if (f->waypoints != 0) {
    struct WaypointListHdr *header = LIN(f->waypoints);
    unsigned most = header->capacity < 3 ? header->capacity : 3;
    if (most != 0) {
      unsigned n = 1 + rn(most);
      f->waypoint_count = (uint16_t)n;
      header->count = (uint8_t)n;
      for (unsigned k = 0; k < n; k++) some_waypoint(FLEET_WAYPOINT(f->waypoints, k));
      DS_W(WAYPOINT_INDEX) = (uint16_t)(i % 4 == 0 ? 0 : rn(n));
    }
  }
  (void)rt_call_orig(10, FILL_TASKS, FAR_CDECL, 1, 0);
}
/* Some other line of a list of the pane. */
static void pick(uint16_t at, uint16_t count_message, uint16_t set_message)
{
  uint16_t list = DS_W(at);
  int count = (int)SendMessage(list, count_message, 0, 0);
  if (count > 0) SendMessage(list, set_message, (uint16_t)rn((unsigned)count), 0);
}
enum { COUNT_CB = 0x406, SET_CB = 0x40e, COUNT_LB = 0x40c, SET_LB = 0x407 };

/* The selected waypoint mines a planet that nobody owns, with ships that may have mining robots. */
static void mining(unsigned i)
{
  struct Waypoint *w = FLEET_WAYPOINT(the_fleet()->waypoints, DS_W(WAYPOINT_INDEX));
  struct Planet *p = (struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT)));
  p->owner = i % 36 == 2 ? 0 : 0xffff;
  p->info_level = (uint8_t)(i % 24 == 2 ? 1 : 3);
  w->target_id = p->id;
  w->flags = (uint16_t)((w->flags & ~(WAYPOINT_TASK_MASK | WAYPOINT_TARGET_MASK)) | WAYPOINT_TASK_REMOTE_MINING | WAYPOINT_TARGET_PLANET);
  some_workers(the_fleet());
  (void)rt_call_orig(10, FILL_TASKS, FAR_CDECL, 1, 0);
}

/* A few map objects at the place, one of them a mineral packet when `packet`. */
static void some_packets(uint32_t xy, bool packet)
{
  if (g_map_objects_segment_maybe == 0 || g_map_object_capacity < 4) return;
  g_map_object_count = 4;
  struct MapObject *o = LIN(DS_D(DS_MAP_OBJECTS));
  unsigned at = rn(4);
  for (unsigned n = 0; n < 4; n++) {
    o[n].owner_kind_bits = (uint8_t)((packet && n == at ? MAPOBJ_KIND_PACKET : 0) | rn(3) << 1);
    o[n].xy = xy;
  }
}

static void tiles(void)
{
  uint16_t waypoints = tile_of(0x0000), task = tile_of(0x06bc), location = tile_of(0x1106), cargo = tile_of(0x12d0), composition = tile_of(0x1590);
  uint16_t combo_height = DS_W(0x2686), line = DS_W(0x267a);
  uint8_t ui = DS_B(0x792);
  /* the controls of the pane count as visible only when the pane and the windows around it are shown */
  uint16_t shown[4] = {0};
  for (uint16_t window = g_pane, n = 0; window != 0 && n < 4; window = GetParent(window))
    if (!IsWindowVisible(window)) {
      shown[n++] = window;
      ShowWindow(window, SW_SHOW);
    }
  for (unsigned i = 0; i < 120; i++) {
    DS_W(0x267a) = line;
    DS_B(0x792) = ui;
    DS_W(0x2686) = combo_height;
    some_fleet(i);
    if (i % 9 == 0) DS_W(0x822 + 2 * rn(9)) = 0; /* the widths the controls had last */
    if (live_want("0000")) {
      some_flags(waypoints);
      DIFF(10, 0x0000, FAR_CDECL, g_dc, waypoints, THE_FLEET);
    }
    if (live_want("06bc")) {
      pick(TASK_COMBO_AT + 2, COUNT_CB, SET_CB);
      pick(TASK_COMBO_AT + 4, COUNT_CB, SET_CB);
      if (i % 6 == 2 && the_fleet()->waypoints != 0) mining(i);
      if (i % 13 == 5) SendMessage(DS_W(TASK_COMBO_AT + 2), SET_CB, 0xffff, 0); /* no cargo picked */
      some_flags(task);
      DIFF(10, 0x06bc, FAR_CDECL, g_dc, task, THE_FLEET);
    }
    if (live_want("1106")) {
      some_flags(location);
      struct Fleet *f = the_fleet();
      if (i % 3 == 0) DS_W(0x4c0a) = 0; /* the planet under the fleet belongs to the player */
      if (i % 4 == 1) {
        f->planet_id = 0xffff;
        some_packets(f->xy, i % 8 == 1);
      }
      DIFF(10, 0x1106, FAR_CDECL, g_dc, location, THE_FLEET);
    }
    if (live_want("12d0")) {
      some_flags(cargo);
      DIFF(10, 0x12d0, FAR_CDECL, g_dc, cargo, THE_FLEET);
    }
    if (live_want("1590")) {
      some_flags(composition);
      struct Fleet *f = the_fleet();
      if (i % 5 == 1) f->ship_count[rn(16)] = (uint16_t)rn(600);
      if (i % 7 == 2) f->fuel = rn(2) ? 2000000000 : 0;
      if (i % 11 == 3) memset(f->ship_count, 0, sizeof f->ship_count);
      DIFF(10, 0x1590, FAR_CDECL, g_dc, composition, THE_FLEET);
    }
  }
  DS_W(0x267a) = line;
  DS_B(0x792) = ui;
  for (unsigned n = 0; n < 4; n++)
    if (shown[n] != 0) ShowWindow(shown[n], SW_HIDE);
}

/* Other fleets come to the place of the selected one. */
static void crowd(unsigned n)
{
  for (unsigned k = 0; k < n; k++) {
    struct Fleet *f = own_fleet(DS_W(PLAYER));
    if (f->id == the_fleet()->id) continue;
    f->xy = the_fleet()->xy;
    if (rn(6) == 0) f->flags ^= FLEET_FLAG_EMPTY;
  }
}

static void counts(void)
{
  struct Player *me = player_row(0);
  uint16_t own = me->fleet_and_sb_counts;
  DS_W(PLAYER) = 0;
  for (unsigned i = 0; i < 60; i++) {
    int32_t ships = i % 2 ? (int32_t)rn(6) - 2 : (int32_t)rn(1200) - 2;
    me->fleet_and_sb_counts = (uint16_t)((own & ~PLAYER_FLEET_COUNT_MASK) | (i % 3 == 0 ? 512 : i % 3 == 1 ? 500 + rn(13) : rn(513)));
    if (live_want("19d8")) DIFF(10, 0x19d8, FAR_CDECL, (uint16_t)ships, (uint16_t)((uint32_t)ships >> 16));
    if (live_want("19fe")) DIFF(10, 0x19fe, FAR_CDECL, (uint16_t)ships, (uint16_t)((uint32_t)ships >> 16));
  }
  me->fleet_and_sb_counts = own;
  if (!live_want("1a38")) return;
  for (unsigned i = 0; i < 80; i++) {
    some_fleet(i);
    if (i % 2) crowd(1 + rn(4));
    for (unsigned k = 0; i % 3 == 0 && k < 40; k++) any_fleet()->ship_count[rn(16)] = (uint16_t)(rn(3) ? 30000 : rn(9));
    if (i % 17 == 16) {
      uint16_t n = DS_W(DS_FLEET_COUNT);
      DS_W(DS_FLEET_COUNT) = 0;
      DIFF(10, 0x1a38, FAR_CDECL, THE_FLEET);
      DS_W(DS_FLEET_COUNT) = n;
    }
    DIFF(10, 0x1a38, FAR_CDECL, THE_FLEET);
  }
}

static uint16_t g_answer;
/* The answers to the dialogs: a new name in the box of the rename dialog, fleets picked in the merge dialog, then the button. A dialog that
 * stays open (the tutorial refuses some merges) is cancelled; the count of the tries is in emulated memory, so both runs of a DIFF see it. */
enum { TEXT = 0x400, TRIES = 0x460, MERGE_CHOICE = 0x461 };
static bool answer_dialog(void)
{
  HWND16 box;
  int buttons, first;
  RECT16 places[3], icon, text;
  uint16_t ids[3];
  if (user_msgbox_info(&box, &buttons, places, ids, &first, &icon, &text)) return PostMessage(box, WM_KEYDOWN, VK_RETURN, 0) != 0;
  uint16_t window = GetActiveWindow();
  if (window == 0) return false;
  enum { NAME_BOX = 0x10c, MERGE_LIST = 0x51, SELECT_ALL = 0x7f8, UNSELECT_ALL = 0x7f9, PATIENCE = 4 };
  uint16_t answer = g_answer;
  if (++DS_B(room(TRIES)) > PATIENCE) answer = IDCANCEL;
  if (GetDlgItem(window, NAME_BOX) != 0 && answer == IDOK) {
    strcpy((char *)LINN(room(TEXT)), "New name");
    SetWindowText(GetDlgItem(window, NAME_BOX), MK_FP(MEM_SEL_DGROUP, room(TEXT)));
  }
  if (GetDlgItem(window, MERGE_LIST) != 0 && answer == IDOK) {
    /* every fleet, every fleet but one, or one fleet alone */
    unsigned choice = DS_B(room(MERGE_CHOICE)), how = choice % 3;
    unsigned count = (unsigned)SendDlgItemMessage(window, MERGE_LIST, 0x40c, 0, 0); /* LB_GETCOUNT */
    SendMessage(window, WM_COMMAND, how == 2 ? UNSELECT_ALL : SELECT_ALL, 0);
    if (how != 0 && count != 0) SendDlgItemMessage(window, MERGE_LIST, 0x406, how == 2, choice / 3 % count); /* LB_SETSEL */
  }
  return PostMessage(window, WM_COMMAND, answer, 0) != 0;
}

static void command(uint16_t control, uint16_t code)
{
  DS_B(room(TRIES)) = 0;
  DIFF(10, 0x1aec, FAR_CDECL, g_pane, 0, control, code);
}

/* Put a text into the edit box without its notification reaching the command handler. */
static void set_amount_text(const char *text)
{
  uint16_t edit = DS_W(AMOUNT_EDIT);
  strcpy((char *)LINN(room(TEXT)), text);
  DS_W(AMOUNT_EDIT) = 0;
  SetWindowText(edit, MK_FP(MEM_SEL_DGROUP, room(TEXT)));
  DS_W(AMOUNT_EDIT) = edit;
}
/* A typed amount out of range is written back into the edit box, which DIFF does not restore: run both versions from the same text and
 * compare what the command changes: the data segment (the stack apart) and the block of the waypoint lists. */
static void both_amounts(const char *text)
{
  const uint16_t args[] = {g_pane, 0, DS_W(AMOUNT_EDIT), EN_CHANGE};
  size_t size = mem_size(), data = desc_base(MEM_SEL_DGROUP), globals = harness_stack_top() - 0x1400u;
  uint16_t list_selector = DS_W(THE_FLEET + 102);
  size_t list = desc_base(list_selector), list_size = desc_limit(list_selector) + 1u;
  uint8_t *before = malloc(size), *original = malloc(size);
  memcpy(before, mem_arena(), size);
  set_amount_text(text);
  DS_B(room(TRIES)) = 0;
  (void)rt_call_orig(10, 0x1aec, FAR_CDECL, 4, args[0], args[1], args[2], args[3]);
  memcpy(original, mem_arena(), size);
  memcpy(mem_arena(), before, size);
  set_amount_text(text);
  DS_B(room(TRIES)) = 0;
  (void)rt_call_far(MK_FP(SEG_SEL(10), 0x1aec), FAR_CDECL, args, 4);
  CHECK(memcmp(original + data, mem_arena() + data, globals) == 0);
  CHECK(memcmp(original + list, mem_arena() + list, list_size) == 0);
  free(before);
  free(original);
}

static void button(uint16_t which) { command(DS_W(BUTTONS + 2 * which), BN_CLICKED); }

static void commands(void)
{
  if (!live_want("1aec")) return;
  user_wait_hook = answer_dialog;
  static const uint8_t buttons[] = {PANE_PREVIOUS, PANE_NEXT, PANE_RENAME, PANE_GOTO, PANE_JETTISON, PANE_CARGO, PANE_GOTO_FLEET, PANE_MERGE,
                                    PANE_SPLIT, PANE_SPLIT_ALL, PANE_MERGE_FLEETS};
  uint8_t tutorial = DS_B(0x791), view = DS_B(0x55e);
  for (unsigned i = 0; i < 88; i++) {
    g_answer = i / 11 % 3 == 2 ? IDCANCEL : IDOK;
    some_fleet(i);
    if (i % 2) {
      crowd(3);
      select_fleet(the_fleet()->id);
    }
    if (i % 11 == 3) the_fleet()->planet_id = 0xffff;
    DS_B(0x791) = (uint8_t)(i / 22 % 2 ? tutorial | 8 : tutorial & ~8);
    DS_B(0x55e) = (uint8_t)(i / 11 % 2 ? view | 0x80 : view & ~0x80);
    pick(FLEETS_COMBO, COUNT_CB, SET_CB);
    if (i % 13 == 12) SendMessage(DS_W(FLEETS_COMBO), SET_CB, 0xffff, 0);
    button(buttons[i % 11]);
  }
  g_answer = IDOK;
  DS_B(0x791) = (uint8_t)(tutorial & ~8);
  for (unsigned i = 0; i < 24; i++) {
    some_fleet(i);
    crowd(3);
    select_fleet(the_fleet()->id);
    DS_B(room(MERGE_CHOICE)) = (uint8_t)i;
    button(PANE_MERGE_FLEETS);
  }
  DS_B(room(MERGE_CHOICE)) = 0;
  DS_B(0x791) = tutorial;
  DS_B(0x55e) = view;
  for (unsigned i = 0; i < 160; i++) {
    g_answer = i % 3 == 2 ? IDCANCEL : IDOK;
    some_fleet(i);
    uint16_t code = i % 9 == 8 ? 2 : CBN_SELCHANGE;
    switch (i % 8) {
      case 0:
        pick(FLEETS_COMBO, COUNT_CB, SET_CB);
        command(DS_W(FLEETS_COMBO), code);
        break;
      case 1:
        pick(WAYPOINT_LIST, COUNT_LB, SET_LB);
        command(DS_W(WAYPOINT_LIST), code);
        break;
      case 2:
        if (i % 16 == 2) the_fleet()->ship_count[rn(16)] = 3;
        pick(COMPOSITION_LIST, COUNT_LB, SET_LB);
        if (i % 40 == 2) SendMessage(DS_W(COMPOSITION_LIST), SET_LB, 0xffff, 0);
        command(DS_W(COMPOSITION_LIST), code);
        break;
      case 3:
        pick(PLAN_COMBO, COUNT_CB, SET_CB);
        if (i % 32 == 3) SendMessage(DS_W(PLAN_COMBO), SET_CB, 0, 0);
        if (i % 40 == 11) SendMessage(DS_W(PLAN_COMBO), SET_CB, 0xffff, 0);
        command(DS_W(PLAN_COMBO), code);
        break;
      case 4:
        SendMessage(DS_W(REPEAT_BOX), BM_SETCHECK, i / 8 % 2, 0);
        command(DS_W(REPEAT_BOX), BN_CLICKED);
        break;
      case 5: { /* the task */
        uint16_t task = (uint16_t)(i / 8 % 10);
        if (i % 80 == 77) task = WAYPOINT_TASK_MERGE;
        if (i % 3 == 0 && the_fleet()->waypoints != 0) {
          struct Waypoint *w = FLEET_WAYPOINT(the_fleet()->waypoints, DS_W(WAYPOINT_INDEX));
          struct Fleet *f = own_fleet(0);
          w->x = (uint16_t)f->xy;
          w->y = (uint16_t)(f->xy >> 16);
          w->flags = (uint16_t)((w->flags & ~WAYPOINT_TARGET_MASK) | WAYPOINT_TARGET_SPACE);
          if (i % 2) own_fleet(0)->xy = f->xy;
        }
        SendMessage(DS_W(TASK_COMBO_AT), SET_CB, task, 0);
        command(DS_W(TASK_COMBO_AT), code);
        break;
      }
      case 6: { /* the list under the task, or the list of the cargo orders */
        uint16_t list = (uint16_t)(TASK_COMBO_AT + 2 + 2 * (i / 8 % 2));
        if (i / 8 % 2 == 0 && the_fleet()->waypoints != 0) { /* a task that has such a list */
          static const uint8_t listed[] = {WAYPOINT_TASK_TRANSPORT, WAYPOINT_TASK_TRANSFER, 7 /* patrol */, WAYPOINT_TASK_LAY_MINES};
          struct Waypoint *w = FLEET_WAYPOINT(the_fleet()->waypoints, DS_W(WAYPOINT_INDEX));
          w->flags = (uint16_t)((w->flags & ~WAYPOINT_TASK_MASK) | listed[i / 16 % 4]);
          (void)rt_call_orig(10, FILL_TASKS, FAR_CDECL, 1, 0);
        }
        pick(list, COUNT_CB, SET_CB);
        /* a new cargo order rewrites the edit box, which DIFF does not restore: start from the state the order leaves */
        if (i / 8 % 2) (void)rt_call_orig(10, 0x1aec, FAR_CDECL, 4, g_pane, 0, DS_W(list), code);
        command(DS_W(list), code);
        break;
      }
      default: {
        static const char *const typed[] = {"0", "55", "100", "101", "4000", "4001", "-7", "x", "99999"};
        pick(TASK_COMBO_AT + 4, COUNT_CB, SET_CB);
        const char *text = typed[i / 8 % 9];
        bool percent = SendMessage(DS_W(TASK_COMBO_AT + 4), 0x407, 0, 0) - ORDER_FILL_TO_PERCENT <= 1; /* CB_GETCURSEL */
        char *end;
        long value = strtol(text, &end, 10);
        if (i % 5 == 0) {
          set_amount_text(text);
          command(DS_W(AMOUNT_EDIT), 0x200); /* EN_UPDATE: not handled */
        } else if (*end == 0 && value >= 0 && value <= (percent ? 100 : 4000)) {
          set_amount_text(text);
          command(DS_W(AMOUNT_EDIT), EN_CHANGE);
        } else {
          both_amounts(text);
        }
        break;
      }
    }
  }
}

static void shows(void)
{
  for (unsigned i = 0; i < 90; i++) {
    DS_W(PLAYER) = 0;
    some_fleet(i);
    if (i % 2) crowd(2);
    if (i % 5 == 4) select_planet(((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id);
    uint16_t id = i % 11 == 10 ? 0x7abc : i % 3 == 2 ? any_fleet()->id : own_fleet(0)->id;
    if (i % 4 == 0) {
      struct Fleet *f = own_fleet(0);
      f->xy = the_fleet()->xy;
      id = f->id;
    }
    if (live_want("28a4")) DIFF(10, 0x28a4, FAR_CDECL, id);
    if (!live_want("26b2")) continue;
    if (i % 6 == 0) DS_W(REPORT_SORTED) = 0;
    int16_t step = (int16_t)(i % 2 ? 0 : i % 4 == 0 ? 1 : -1);
    if (i % 16 == 2) step = 500;
    if (i % 16 == 6) step = -500;
    DIFF(10, 0x26b2, FAR_CDECL, (uint16_t)step, id);
    if (i % 29 == 28) {
      uint16_t n = DS_W(DS_FLEET_COUNT);
      DS_W(DS_FLEET_COUNT) = 0;
      DIFF(10, 0x26b2, FAR_CDECL, (uint16_t)step, id);
      DS_W(DS_FLEET_COUNT) = n;
    }
  }
}

static void capacities(void)
{
  /* every design that a count may point at is a design of the game */
  for (uint16_t player = 0; player < 3; player++)
    for (unsigned n = 0; n < 16; n++) some_design(design_of(player, n));
  for (unsigned i = 0; i < 160; i++) {
    DS_W(PLAYER) = (uint16_t)(i % 3);
    for (unsigned k = 0; k < 4; k++) some_design(design_of((uint16_t)(i % 3), rn(16)));
    unsigned n = rn(16);
    some_design(design_of((uint16_t)(i % 3), n));
    uint32_t design = DS_D(DS_SHIP_DESIGNS + 4 * (i % 3)) + n * sizeof(struct ShipDesign);
    uint16_t what = (uint16_t)(i % 7 == 6 ? rn(2) * 3 : 1 + i % 2);
    if (live_want("29a0")) DIFF(10, 0x29a0, FAR_CDECL, (uint16_t)design, (uint16_t)(design >> 16), what);
    if (!live_want("292a")) continue;
    uint32_t at = ((uint32_ua *)LIN(DS_D(DS_FLEET_PTRS)))[rn(DS_W(DS_FLEET_COUNT))];
    struct Fleet *f = LIN(at);
    for (unsigned k = 0; k < 16; k++) f->ship_count[k] = (uint16_t)(rn(3) ? 0 : rn(rn(2) ? 5 : 3000));
    uint8_t version = f->version;
    if (i % 9 == 8) f->version = 3;
    DIFF(10, 0x292a, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16), what);
    f->version = version;
  }
  DS_W(PLAYER) = 0;
}

static void scenarios(void)
{
  g_pane = DS_W(0x156);
  g_dc = GetDC(g_pane);
  DS_W(PLAYER) = 0;
  g_answer = IDOK;
  user_wait_hook = answer_dialog; /* no message box may wait for a user */
  commands(); /* first: a dialog needs room that the arena has only before the other scenarios */
  tiles();
  counts();
  shows();
  capacities(); /* last: it changes every design of the game */
}

int main(void) { return live_main(10, targets, sizeof targets / sizeof targets[0], play, scenarios); }
