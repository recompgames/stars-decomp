/* Segment 10 (the pane of the selected fleet: its tiles, its controls, the mouse in it, what a fleet can carry; the transfer dialog;
 * fuel, range and warp; ships, designs and waypoints that go away; prices) DIFF against the original machine code.
 * The game is started and plays some turns, so that its windows, planets, fleets and designs are there (see live.h); no test doubles. */
#include "live.h"

#include "runtime/dialog.h"
#include "src/pane.h"

static const LiveTarget targets[] = {
    {0x0000, 3}, {0x06bc, 3}, {0x1106, 3}, {0x12d0, 3}, {0x1590, 3}, {0x19d8, 2}, {0x19fe, 2}, {0x1a38, 1}, {0x1aec, 4}, {0x26b2, 2},
    {0x28a4, 1}, {0x292a, 3}, {0x29a0, 3}, {0x2ab0, 5}, {0x2d28, 11}, {0x30e8, 7}, {0x319a, 5}, {0x3580, 5}, {0x36e2, 4}, {0x3a80, 2}, {0x3ac6, 2},
    {0x3aec, 6}, {0x3dc8, 3}, {0x3ea0, 0}, {0x3fe8, 4}, {0x4124, 3}, {0x4196, 1}, {0x44f2, 4}, {0x46b0, 4}, {0x49d6, 4}, {0x4bda, 4},
    {0x4e38, 5}, {0x5a06, 0}, {0x5ab8, 0}, {0x5b60, 1}, {0x5bc4, 1}, {0x5faa, 1}, {0x606a, 1}, {0x6230, 4}, {0x6312, 7}, {0x674e, 5}, {0x678c, 3},
    {0x6948, 4}, {0x6c1c, 2}, {0x7426, 2}, {0x748c, 2}, {0x7680, 1}, {0x77cc, 2}, {0x78b6, 5}, {0x796c, 2}, {0x7a92, 3},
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

/* Every design that a count may point at is a design of the game. */
static void every_design(void)
{
  for (uint16_t player = 0; player < 3; player++)
    for (unsigned n = 0; n < 16; n++) some_design(design_of(player, n));
}
static void capacities(void)
{
  every_design();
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

/* ---- the transfer dialog ---- */

/* Its state in the block of room(): two sides (id, kind, record), the buttons and gauges, the listed designs, rectangles. */
enum { SIDES = 0, SPOTS = 0x100, LISTED = 0x2c0, PLACE = 0x300, PLACE_2 = 0x308, PLACE_3 = 0x310, ORDER = 0x320, SCRIPT = 0x470, STEPS = 0x471 };
enum { MODE = 0x952, SIDES_PTR = 0x4c82, SPOTS_PTR = 0x27ba, SPOT_COUNT = 0x4db0, LISTED_COUNT = 0x543c, LISTED_PTR = 0x2874, SIDE_BYTES = 128, SPOT_BYTES = 14 };
enum { KIND_SPACE = 4, SHIPS_MODE = 1 };

static uint16_t side(unsigned n) { return room((uint16_t)(SIDES + SIDE_BYTES * n)); }
static uint16_t record(unsigned n) { return (uint16_t)(side(n) + 4); }
static uint16_t put_place(uint16_t at, int left, int top, int right, int bottom)
{
  RectUA *r = LINN(room(at));
  *r = (RectUA){(int16_t)left, (int16_t)top, (int16_t)right, (int16_t)bottom};
  return room(at);
}
static uint16_t client_rect(void) { return put_place(PLACE, 0, 0, 380 + (int)rn(120), 180 + (int)rn(120)); }

/* Four mineral packets that the game can find by their ids. */
static void make_packets(void)
{
  if (g_map_objects_segment_maybe == 0 || g_map_object_capacity < 4) return;
  g_map_object_count = 4;
  struct MapObject *o = LIN(DS_D(DS_MAP_OBJECTS));
  for (unsigned n = 0; n < 4; n++) {
    memset(&o[n], 0, sizeof o[n]);
    o[n].id_kind = (uint16_t)((MAPOBJ_KIND_PACKET | (n / 2) << 1) << 8 | n);
    o[n].xy = own_fleet(0)->xy;
    for (unsigned k = 0; k < 3; k++) o[n].minerals[k] = (int16_t)rn(300);
    o[n].packet_size = (uint16_t)(rn(3) << 14 | (90 + rn(rn(2) ? 10 : 900)));
  }
}
static struct MapObject *some_packet(void) { return (struct MapObject *)LIN(DS_D(DS_MAP_OBJECTS)) + rn(4); }

static uint16_t cargo_amount(void) { return (uint16_t)(rn(4) == 0 ? 0 : rn(rn(2) ? 60 : 3000)); }
static void side_with(unsigned n, uint16_t kind)
{
  uint16_t id = 0xffff;
  void *to = LINN(record(n));
  memset(to, 0, SIDE_BYTES - 4);
  if (kind == KIND_FLEET) {
    const struct Fleet *f = n == 0 || rn(3) ? own_fleet(0) : own_fleet(1 + (uint16_t)rn(2));
    struct Fleet *copy = to;
    *copy = *f;
    if (rn(2)) copy->ship_count[rn(16)] = (uint16_t)(1 + rn(9));
    for (unsigned k = 0; k < 4; k++) copy->cargo[k] = cargo_amount();
    copy->fuel = cargo_amount();
    if (f->owner != 0 && rn(2)) copy->version = 4;
    id = f->id;
  } else if (kind == KIND_PACKET) {
    memcpy(to, some_packet(), sizeof(struct MapObject));
    id = ((struct MapObject *)to)->id_kind;
  } else {
    struct Planet *copy = to;
    if (kind == KIND_PLANET) memcpy(copy, live_planet(rn(DS_W(DS_PLANET_COUNT))), sizeof *copy);
    else copy->id = 0xffff;
    if (rn(3)) copy->owner = 0;
    for (unsigned k = 0; k < 4; k++) copy->surface_cargo[k] = cargo_amount();
    id = copy->id;
  }
  DS_W(side(n)) = id;
  DS_W(side(n) + 2) = kind;
}
/* The dialog as it is while it is open; the kinds take turns. */
static void some_transfer(unsigned i)
{
  static const uint8_t second[] = {KIND_PLANET, KIND_FLEET, KIND_SPACE, KIND_PACKET, KIND_FLEET};
  bool ships = i % 5 == 4;
  DS_W(PLAYER) = 0;
  make_packets();
  some_design(design_of(0, rn(16)));
  side_with(0, ships || rn(3) ? KIND_FLEET : KIND_PLANET);
  side_with(1, second[i % 5]);
  DS_W(MODE) = ships ? SHIPS_MODE : 0;
  DS_W(SIDES_PTR) = side(0);
  DS_W(SPOTS_PTR) = room(SPOTS);
  DS_W(LISTED_PTR) = room(LISTED);
  unsigned count = 1 + rn(6);
  DS_W(LISTED_COUNT) = (uint16_t)count;
  for (unsigned n = 0, slot = rn(4); n < count; n++, slot += 1 + rn(2)) {
    DS_W(room((uint16_t)(LISTED + 2 * n))) = (uint16_t)slot;
    for (unsigned k = 0; ships && k < 2; k++)
      ((struct Fleet *)LINN(record(k)))->ship_count[slot] = (uint16_t)(rn(8) == 0 ? 0x7ffe - rn(3) : rn(3) == 0 ? 0 : rn(50));
  }
  for (unsigned n = 0; n < 30; n++) DS_W(room((uint16_t)(SPOTS + SPOT_BYTES * n + 12))) = (uint16_t)rnd();
}
static void lay_out(void)
{
  uint16_t client = put_place(PLACE, 0, 0, 0, 0);
  GetClientRect(g_pane, MK_FP(MEM_SEL_DGROUP, client));
  RectUA *r = LINN(client);
  if (r->right < 300) r->right = 440, r->bottom = 260;
  (void)rt_call_orig(10, 0x4196, FAR_CDECL, 1, client);
}
static unsigned lines(void) { return DS_W(MODE) == SHIPS_MODE ? DS_W(LISTED_COUNT) : 5; }
static uint16_t some_line(unsigned i) { return (uint16_t)(i % 2 ? rn(lines()) : 0xffff); }

static void empty_queue(void)
{
  uint32_t at = MK_FP(MEM_SEL_DGROUP, room(TEXT));
  for (unsigned n = 0; n < 200 && PeekMessage(at, 0, 0, 0, PM_REMOVE); n++) (void)DispatchMessage(at);
}
/* A place inside of spot n. */
static uint32_t in_spot(unsigned n)
{
  const RectUA *r = LINN((uint16_t)(DS_W(SPOTS_PTR) + SPOT_BYTES * n));
  int width = r->right - r->left > 1 ? r->right - r->left : 1;
  return MK_FP((uint16_t)(r->top + 1), (uint16_t)(r->left + (n * 7) % (unsigned)width));
}

static void drawing(void)
{
  static const struct { const char *name; uint16_t off, kind; } sides[] = {
      {"44f2", 0x44f2, KIND_PACKET}, {"46b0", 0x46b0, KIND_FLEET}, {"4bda", 0x4bda, KIND_PLANET}, {"4bda", 0x4bda, KIND_SPACE}};
  for (unsigned i = 0; i < 100; i++) {
    some_transfer(i);
    uint16_t place = put_place(PLACE_2, (int)rn(20), (int)rn(10), 150 + (int)rn(120), 200), which = (uint16_t)(i % 6 == 5 ? 0xffff : i % 6);
    if (live_want("2ab0")) {
      uint32_t fleet = i % 3 == 0 ? 0 : MK_FP(MEM_SEL_DGROUP, record(0));
      if (DS_W(side(0) + 2) != KIND_FLEET) fleet = 0;
      for (uint16_t what = 0; what < 8; what++) {
        if (what >= 6) {
          some_fleet(i);
          if (the_fleet()->waypoints == 0) continue;
          struct Waypoint *w = FLEET_WAYPOINT(the_fleet()->waypoints, DS_W(WAYPOINT_INDEX));
          uint16_t warp = (uint16_t)(i % 4 == 0 ? 0 : i % 4 == 1 ? 10 : i % 4 == 2 ? 11 : 1 + rn(9));
          w->flags = (uint16_t)((w->flags & ~WAYPOINT_WARP_MASK) | warp << WAYPOINT_WARP_SHIFT);
          w->cargo_orders[0] = warp;
        }
        if (rn(8) == 0) put_place(PLACE_2, 0, 0, 20, 14);
        DIFF(10, 0x2ab0, FAR_CDECL, g_dc, place, (uint16_t)fleet, (uint16_t)(fleet >> 16), what);
        put_place(PLACE_2, 5, 5, 200, 20);
      }
    }
    for (unsigned k = 0; k < 4; k++) {
      if (!live_want(sides[k].name)) continue;
      side_with(1, sides[k].kind);
      if (sides[k].off == 0x44f2) DIFF(10, 0x44f2, FAR_CDECL, g_dc, place, record(1), which);
      else if (sides[k].off == 0x46b0) DIFF(10, 0x46b0, FAR_CDECL, g_dc, place, record(1), which);
      else DIFF(10, 0x4bda, FAR_CDECL, g_dc, place, record(1), which);
    }
    if (live_want("49d6")) {
      some_transfer(4);
      DIFF(10, 0x49d6, FAR_CDECL, g_dc, place, record(i % 2), some_line(i));
    }
    if (live_want("4124")) DIFF(10, 0x4124, FAR_CDECL, client_rect(), room(PLACE_2), room(PLACE_3));
    some_transfer(i);
    if (i % 25 < 5) side_with(0, KIND_PLANET);
    if (i % 25 == 1) side_with(1, KIND_PLANET);
    if (live_want("4196")) DIFF(10, 0x4196, FAR_CDECL, client_rect());
    lay_out();
    if (live_want("3ea0")) {
      if (i % 3 == 0) memset(LINN(record(0) + 0x4c), 0, 20);
      DIFF(10, 0x3ea0, FAR_CDECL);
    }
    if (live_want("3fe8")) DIFF(10, 0x3fe8, FAR_CDECL, g_pane, rn(3) ? g_dc : 0, room(PLACE), i % 7 == 6 ? 0xfffe : some_line(i));
  }
}

static void pictures(void)
{
  if (!live_want("2d28")) return;
  for (unsigned i = 0; i < 120; i++) {
    struct Fleet *f = own_fleet((uint16_t)rn(3));
    uint32_t at = MK_FP(MEM_SEL_DGROUP, record(0));
    *(struct Fleet *)LINN(record(0)) = *f;
    for (unsigned k = 0; k < i % 7; k++) ((struct Fleet *)LINN(record(0)))->ship_count[rn(16)] = (uint16_t)(1 + rn(20));
    uint16_t picture = (uint16_t)(i % 3 == 0 ? 0xffff : rn(300)), emblem = (uint16_t)(i % 4 == 0 ? 0xffff : rn(32));
    DIFF(10, 0x2d28, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16), g_dc, rn(60), rn(60), i % 2, picture, rn(8), i / 2 % 2, emblem, i % 5 == 0 ? 0 : rn(4));
  }
}

static void amounts(void)
{
  for (unsigned i = 0; i < 400; i++) {
    some_transfer(i % 5 == 4 ? i + 1 : i);
    unsigned n = rn(2);
    int32_t change = i % 4 == 0 ? 0 : i % 4 == 1 ? (int32_t)rn(300) : i % 4 == 2 ? -(int32_t)rn(300) : (int32_t)rn(80000) - 40000;
    uint16_t low = (uint16_t)change, high = (uint16_t)((uint32_t)change >> 16), cargo = (uint16_t)(i % 13 == 12 ? 5 : rn(5));
    uint32_t fleet = MK_FP(MEM_SEL_DGROUP, record(0));
    if (DS_W(side(0) + 2) == KIND_FLEET) {
      if (live_want("3a80")) DIFF(10, 0x3a80, FAR_CDECL, (uint16_t)fleet, (uint16_t)(fleet >> 16));
      if (live_want("3ac6")) DIFF(10, 0x3ac6, FAR_CDECL, (uint16_t)fleet, (uint16_t)(fleet >> 16));
    }
    if (i % 7 == 6 && DS_W(side(n) + 2) == KIND_FLEET) { /* a small fleet: not everything fits */
      struct Fleet *small = LINN(record(n));
      memset(small->ship_count, 0, sizeof small->ship_count);
      small->ship_count[rn(16)] = 1;
      small->version = 7;
    }
    if (live_want("3aec")) DIFF(10, 0x3aec, FAR_CDECL, DS_W(side(n) + 2), DS_W(side(n)), cargo, low, high, rn(3) ? record(n) : 0);
    if (live_want("3dc8") && cargo < 5) DIFF(10, 0x3dc8, FAR_CDECL, cargo, low, high);
    if (live_want("30e8")) {
      struct CargoOrder *o = LINN(room(ORDER));
      uint32_t at = MK_FP(MEM_SEL_DGROUP, room(ORDER)), space = MK_FP(MEM_SEL_DGROUP, record(1));
      o->from = (uint16_t)rn(2);
      o->kinds = (uint8_t)(i % 8 == 7 ? 0x12 : i % 8 == 6 ? 0x41 : 0x42);
      o->which = (uint8_t)rn(32);
      for (unsigned k = 0; k < sizeof o->amounts; k++) o->amounts[k] = (uint8_t)rnd();
      DIFF(10, 0x30e8, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16), 1 + (i % 9 == 8 ? 24 : i % 2), 16, (uint16_t)space, (uint16_t)(space >> 16), i % 6 == 5 ? 9 : o->from);
    }
  }
}

static void clicks(void)
{
  if (!live_want("36e2")) return;
  for (unsigned i = 0; i < 200; i++) {
    some_transfer(i);
    if (i % 3 == 0 && i % 5 == 1) ((struct Fleet *)LINN(record(1)))->owner = 0, ((struct Fleet *)LINN(record(1)))->version = 7;
    lay_out();
    if (i % 40 == 39) DS_W(SPOT_COUNT) = 0;
    unsigned count = DS_W(SPOT_COUNT), n = count != 0 ? rn(count) : 0;
    uint32_t at = i % 20 == 19 || count == 0 ? 0x7f007f00 : in_spot(n);
    empty_queue();
    unsigned moves = 1 + rn(6);
    for (unsigned k = 0; k < moves; k++) {
      uint32_t to = at + rn(60) - (rn(2) ? 0 : 20);
      PostMessage(g_pane, WM_MOUSEMOVE, 0, to);
      if (rn(3) == 0) PostMessage(g_pane, WM_MOUSEMOVE, 0, to); /* the same place again */
    }
    PostMessage(g_pane, WM_LBUTTONUP, 0, at);
    static const uint8_t keys[] = {0, MK_SHIFT, MK_CONTROL, MK_SHIFT | MK_CONTROL};
    DIFF(10, 0x36e2, FAR_CDECL, g_pane, (uint16_t)at, (uint16_t)(at >> 16), keys[rn(4)] | 1);
  }
}

static void messages(void)
{
  if (!live_want("3580")) return;
  static const uint16_t commands[] = {IDOK, IDCANCEL, 118, 77};
  uint8_t tutorial = DS_B(0x791);
  for (unsigned i = 0; i < 90; i++) {
    some_transfer(i);
    lay_out();
    empty_queue();
    DS_B(0x791) = (uint8_t)(i % 4 == 3 ? tutorial | 8 : tutorial & ~8);
    uint16_t message = 0x200, wparam = 0;
    uint32_t lparam = 0;
    switch (i % 9) {
      case 0: message = WM_PAINT; break;
      case 1: message = WM_ERASEBKGND, wparam = g_dc; break;
      case 2:
      case 3: message = WM_INITDIALOG; break;
      case 4:
      case 5:
      case 6: message = WM_COMMAND, wparam = commands[i / 9 % 4]; break;
      case 7:
        message = i % 2 ? 0x201 : 0x203;
        lparam = in_spot(rn(DS_W(SPOT_COUNT)));
        PostMessage(g_pane, WM_LBUTTONUP, 0, lparam);
        break;
      default: break;
    }
    DIFF(10, 0x3580, FAR_PASCAL, g_pane, message, wparam, (uint16_t)(lparam >> 16), (uint16_t)lparam);
  }
  DS_B(0x791) = tutorial;
}

/* The player in the dialog: some clicks at its buttons and gauges, then OK or Cancel. What was done so far is counted in emulated memory. */
static bool use_dialog(void)
{
  HWND16 box;
  int count, first;
  RECT16 places[3], icon, text;
  uint16_t ids[3];
  if (user_msgbox_info(&box, &count, places, ids, &first, &icon, &text)) return PostMessage(box, WM_KEYDOWN, VK_RETURN, 0) != 0;
  uint16_t window = GetActiveWindow();
  if (window == 0) return false;
  unsigned script = DS_B(room(SCRIPT)), step = DS_B(room(STEPS))++, spots = DS_W(SPOT_COUNT);
  if (step < script % 8 && spots != 0) {
    uint32_t at = in_spot((script * 5 + step * 3) % spots);
    PostMessage(window, WM_LBUTTONDOWN, step % 2 ? MK_CONTROL : MK_SHIFT, at);
    PostMessage(window, WM_MOUSEMOVE, 1, at + 9);
    return PostMessage(window, WM_LBUTTONUP, 0, at + 9) != 0;
  }
  if (script % 16 == 9 && step == 1) { /* every ship to the right */
    for (unsigned n = 0; n < 16; n++) {
      uint16_t left = (uint16_t)(DS_W(SIDES_PTR) + 0x10 + 2 * n), right = (uint16_t)(left + SIDE_BYTES);
      if (DS_W(MODE) == SHIPS_MODE) DS_W(right) = (uint16_t)(DS_W(right) + DS_W(left)), DS_W(left) = 0;
    }
  }
  return PostMessage(window, WM_COMMAND, script % 7 == 6 ? IDCANCEL : IDOK, 0) != 0;
}

static void dialogs(void)
{
  if (!live_want("319a")) return;
  user_wait_hook = use_dialog;
  uint8_t tutorial = DS_B(0x791);
  uint16_t view = DS_W(0x55e);
  int8_t *trait = &player_row(0)->attrs[RACE_ATTR_PRIMARY_TRAIT], old_trait = *trait;
  for (unsigned i = 0; i < 110; i++) {
    DS_W(PLAYER) = 0;
    make_packets();
    some_fleet(i);
    struct Fleet *f = own_fleet(0), *g = own_fleet((uint16_t)(rn(4) ? 0 : 1));
    for (unsigned k = 0; k < 4; k++) f->cargo[k] = rn(60);
    if (f->ship_count[0] < 3) f->ship_count[0] = 3;
    struct Planet *p = (struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT)));
    p->owner = 0;
    p->surface_cargo[CARGO_COLONISTS] = 100 + rn(3000);
    if (i % 4 == 1) select_planet(p->id);
    DS_B(0x791) = (uint8_t)(i % 10 == 7 ? tutorial | 8 : tutorial & ~8);
    DS_W(0x55e) = (uint16_t)((view & ~0xaf) | (i % 3 == 0 ? 4 : i % 3 == 1 ? 1 : 2) | (rn(2) ? 0x80 : 0) | (rn(2) ? 0x20 : 0));
    *trait = (int8_t)(i % 4 == 2 ? PRIMARY_TRAIT_ALTERNATE_REALITY : old_trait == PRIMARY_TRAIT_ALTERNATE_REALITY ? 0 : old_trait);
    DS_B(room(SCRIPT)) = (uint8_t)i;
    DS_B(room(STEPS)) = 0;
    empty_queue();
    uint16_t from = f->id, from_kind = KIND_FLEET, to = 0xffff, to_kind = KIND_SPACE, ships = 0;
    switch (i % 6) {
      case 0: to = p->id, to_kind = KIND_PLANET; break;
      case 1: from = p->id, from_kind = KIND_PLANET, to = f->id, to_kind = KIND_FLEET; break;
      case 2: break; /* throw it into space */
      case 3: /* move ships to another fleet or a new one */
        ships = SHIPS_MODE;
        if (rn(2) && g->id != f->id && g->owner == 0) to = g->id, to_kind = KIND_FLEET;
        break;
      case 4: to = some_packet()->id_kind, to_kind = KIND_PACKET; break;
      default:
        ships = i % 12 == 5;
        if (i % 24 == 11) to = 0x7abc, to_kind = KIND_FLEET; /* there is no such fleet */
        else if (g->id != f->id && !ships) to = g->id, to_kind = KIND_FLEET;
        break;
    }
    if (i % 12 == 5) DS_B(room(SCRIPT)) = 0; /* a split without any ships in the new fleet */
    uint16_t selection_mode = DS_W(0x4b80);
    if (i % 5 == 1) DS_W(0x4b80) = 2; /* a fleet in the information panel */
    if (i == 99 || i == 101) /* as many designs as the frame has room for; with 16 the original crashes */
      for (unsigned k = 0; k < 16; k++) f->ship_count[k] = (uint16_t)(k < 15 ? 1 + k : 0), g->ship_count[15] = 0;
    DIFF(10, 0x319a, FAR_CDECL, from, from_kind, to, to_kind, ships);
    DS_W(0x4b80) = selection_mode;
  }
  *trait = old_trait;
  DS_B(0x791) = tutorial;
  DS_W(0x55e) = view;
  user_wait_hook = answer_dialog;
}

/* ---- the mouse in the pane ---- */

enum { ZIP_SETS = 0x5448, ZIP_SET_BYTES = 24, KEYS = 0x480, PRESS_OK = 0xfffe };
/* The keys a pop-up menu takes, and then a dialog, kept in the arena so that both runs of a DIFF see the same. */
static bool menu_keys(void)
{
  uint16_ua *s = (uint16_ua *)LINN(room(KEYS));
  if (s[0] >= s[1]) return false;
  uint16_t key = s[2 + s[0]];
  s[0]++;
  if (key == PRESS_OK) return PostMessage(GetActiveWindow(), WM_COMMAND, IDOK, 0) != 0;
  uint32_t t = GetTickCount();
  rt_input_key((uint8_t)key, 1, 1, t);
  rt_input_key((uint8_t)key, 1, 0, t + 1);
  return true;
}
static void choose_line(unsigned downs, bool choose, bool accept)
{
  uint16_ua *s = (uint16_ua *)LINN(room(KEYS));
  unsigned n = 0;
  s[0] = 0;
  for (unsigned k = 0; choose && k < downs; k++) s[2 + n++] = VK_DOWN;
  if (choose) s[2 + n++] = VK_RETURN;
  if (accept) s[2 + n++] = PRESS_OK;
  for (unsigned k = 0; k < 3; k++) s[2 + n++] = VK_ESCAPE;
  for (unsigned k = 0; k < 4; k++) s[2 + n++] = VK_SHIFT;
  s[1] = (uint16_t)n;
}
/* Only the spot is on the pane, at (10, 40). */
static void only_spot(uint16_t spot)
{
  for (uint16_t n = 0; n < PANE_SPOTS; n++) remove_spot(n);
  if (spot < PANE_SPOTS) *pane_spot(spot) = (RectUA){10, 40, 130, 56};
}
/* A mineral packet and other objects at the place of the fleet, or nothing there. */
static void objects_here(unsigned i)
{
  if (g_map_objects_segment_maybe == 0 || g_map_object_capacity < 4) return;
  some_packets(the_fleet()->xy, i % 2);
  if (i % 4 == 0) g_map_object_count = 0;
}
static void many_fleets_here(void)
{
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) fleet_n(n)->xy = the_fleet()->xy, fleet_n(n)->planet_id = the_fleet()->planet_id;
}
/* The original does it twice before the comparison when a menu is shown, so that the screen already shows what the menu leaves there. */
static void mouse_at(uint16_t asking, uint16_t right, bool menu)
{
  uint32_t message = MK_FP(MEM_SEL_DGROUP, room(TEXT));
  uint32_t moves[5];
  unsigned count = rn(5);
  for (unsigned k = 0; k < 5; k++) moves[k] = (uint32_t)(rn(170) | 45u << 16);
  size_t size = mem_size();
  uint8_t *before = menu ? malloc(size) : NULL;
  if (menu) memcpy(before, mem_arena(), size);
  for (unsigned run = menu ? 0 : 1; run < 2; run++) {
    if (run == 1 && menu) memcpy(mem_arena(), before, size);
    empty_queue();
    for (unsigned k = 0; k < count && !menu; k++) {
      PostMessage(g_pane, WM_MOUSEMOVE, 0, moves[k]);
      if (k == 1) PostMessage(g_pane, WM_MOUSEMOVE, 0, moves[k]);
    }
    PostMessage(g_pane, right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, count ? moves[count - 1] : 45u << 16 | 60);
    uint16_t x = (uint16_t)(15 + (menu ? 40 : moves[4] % 110));
    if (run == 0) (void)rt_call_orig(10, 0x4e38, FAR_CDECL, 5, x, 45, 0, asking, right);
    else DIFF(10, 0x4e38, FAR_CDECL, x, 45, 0, asking, right);
  }
  free(before);
  while (PeekMessage(message, 0, WM_MOUSEMOVE, WM_MBUTTONDBLCLK, PM_REMOVE)) continue;
}

static void mouse(void)
{
  if (!live_want("4e38")) return;
  size_t size = mem_size();
  uint8_t *before = malloc(size); /* the scenarios after this one start from the state before it */
  memcpy(before, mem_arena(), size);
  static const uint8_t spots[] = {5, 12, 0, SPOT_DRIVER_WARP, SPOT_OTHER_FUEL, 3, SPOT_OTHER_CARGO, 18,
                                  PANE_SPOTS};
  uint16_t selection_mode = DS_W(0x4b80);
  for (unsigned i = 0; i < 360; i++) {
    unsigned which = i % 9, round = i / 9;
    uint8_t spot = spots[which];
    some_fleet(i % 7 == 6 ? i + 1 : i);
    crowd(1 + rn(4));
    if (which == 1 && round % 8 == 7) many_fleets_here();
    struct Fleet *f = the_fleet();
    if (f->waypoints == 0) continue;
    if (which == 5 && round % 3 != 0) f->planet_id = 0xffff;
    objects_here(round);
    if (which == 4) f->fuel = rn(300);
    struct Waypoint *w = FLEET_WAYPOINT(f->waypoints, DS_W(WAYPOINT_INDEX));
    if (which == 1 && round % 2) {
      if (round % 4 == 1) w->x = f->x, w->y = f->y;
      if (round % 8 == 3) { /* another fleet is the target already */
        const struct Fleet *g = any_fleet();
        w->x = g->x, w->y = g->y, w->target_id = g->id;
        w->flags = (uint16_t)((w->flags & ~WAYPOINT_TARGET_MASK) | WAYPOINT_TARGET_FLEET);
      }
    }
    if (which == 7 && round % 5 != 4) w->flags = (uint16_t)((w->flags & ~WAYPOINT_TASK_MASK) | WAYPOINT_TASK_PATROL);
    if (which == 7) w->cargo_orders[0] = (uint16_t)rn(11);
    bool planet = (which == 3) || ((which == 4 || which == 6 || which == 2 || which == 7) && round % 3 == 2);
    if (planet) {
      struct Planet *p = (struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT)));
      if (which == 3)
        for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) /* one with a mass driver */
          if (((struct Planet *)live_planet(n))->owner == 0 && (((struct Planet *)live_planet(n))->flags & 2)) p = (struct Planet *)live_planet(n);
      if (which == 3 && (p->flags & 2)) {
        struct ShipDesign *base = own_starbase_design(p->starbase & 15);
        for (unsigned n = 0; n < 2; n++) base->slots[n].category = 512, base->slots[n].item = (uint8_t)(7 + rn(8)), base->slots[n].count = (uint8_t)(n == 0 || round % 2);
        if (base->slot_count < 2) base->slot_count = 2;
      }
      if (which == 4 || which == 6) {
        struct Fleet *g = own_fleet(0);
        g->planet_id = p->id;
        g->xy = planet_xy(p->id);
        g->fuel = 50 + rn(200);
        if (round % 2 == 0) p->owner = 0;
      }
      select_planet(p->id);
      if (which == 3 && (p->flags & 2) == 0) continue;
      if (which == 3 && CALLS(planet_mass_driver_warp, DS_CURSOR_PLANET, MEM_SEL_DGROUP, 0) == 0) continue;
    }
    pick(FLEETS_COMBO, COUNT_CB, SET_CB);
    if (round % 11 == 10) SendMessage(DS_W(FLEETS_COMBO), SET_CB, 0xffff, 0);
    if (round % 6 == 5) DS_W(0x4b80) = 4;
    if (which == 4 && round % 4 == 2) DS_W(0x4b80) = 1, DS_W(0x4b84) = DS_W(DS_CURSOR_PLANET);
    if (i % 83 == 82) DS_W(KIND) = 0;
    only_spot(spot);
    for (unsigned n = 0; n < 4; n++) DS_B(ZIP_SETS + ZIP_SET_BYTES * n + 23) = (uint8_t)(round % 3 == 0 ? 0 : rn(2)), DS_B(ZIP_SETS + ZIP_SET_BYTES * n + 10) = 'A';
    bool diamond = which < 2;
    uint16_t asking = round % 5 == 3, right = (uint16_t)(diamond ? round % 5 != 2 : round % 13 == 12);
    bool menu = diamond && !asking && right && DS_W(KIND) != 0;
    if (menu) {
      choose_line(which == 0 && round % 4 == 0 ? 9 - (round % 3 == 0 ? 4 : 0) : 1 + rn(which == 0 ? 8 : 5), round % 9 != 8, round % 8 == 0);
      user_wait_hook = menu_keys;
    } else {
      g_answer = IDCANCEL;
      DS_B(room(TRIES)) = 0;
      user_wait_hook = answer_dialog;
    }
    mouse_at(asking, right, menu || diamond);
    user_wait_hook = answer_dialog;
    DS_W(0x4b80) = selection_mode;
  }
  memcpy(mem_arena(), before, size);
  free(before);
  empty_queue();
}

/* ---- the lists of the pane ---- */

static void lists(void)
{
  uint8_t ui = DS_B(0x792);
  for (unsigned i = 0; i < 70; i++) {
    some_fleet(i);
    struct Fleet *f = the_fleet();
    if (f->waypoints == 0) continue;
    if (i % 3 == 0) DS_B(0x792) ^= 8;
    for (unsigned k = 0; k < 4; k++) {
      unsigned n = rn(16);
      f->ship_count[n] = (uint16_t)rn(40);
      f->damage[n] = (uint16_t)(rn(3) ? rn(101) | rn(501) << 7 : 0);
    }
    if (live_want("5a06")) DIFF(10, 0x5a06, FAR_CDECL);
    if (live_want("5ab8")) {
      if (i % 5 == 4) DS_W(KIND) = 1;
      DIFF(10, 0x5ab8, FAR_CDECL);
      DS_W(KIND) = KIND_FLEET;
    }
    if (live_want("5b60")) DIFF(10, 0x5b60, FAR_CDECL, rn(4));
    if (live_want("5bc4")) {
      struct Waypoint *w = FLEET_WAYPOINT(f->waypoints, DS_W(WAYPOINT_INDEX));
      static const uint8_t tasks[] = {1, 7, 9, 6, 1, 2, 1, 0};
      w->flags = (uint16_t)((w->flags & ~WAYPOINT_TASK_MASK) | tasks[i % 8]);
      for (unsigned n = 0; n < 5; n++)
        if (tasks[i % 8] == 1 && rn(2)) w->cargo_orders[n] = (uint16_t)rn(4096);
      (void)rt_call_orig(10, FILL_TASKS, FAR_CDECL, 1, 0);
      if (i % 8 != 7) pick(TASK_COMBO_AT + 2, COUNT_CB, SET_CB);
      DIFF(10, 0x5bc4, FAR_CDECL, i / 8 % 5);
    }
    if (live_want("5faa")) {
      DS_W(PLAYER) = (uint16_t)(i % 3);
      uint8_t plans = DS_B(0x4a4a + i % 3);
      if (i % 7 == 6) DS_B(0x4a4a + i % 3) = 0;
      DIFF(10, 0x5faa, FAR_CDECL, rn(4));
      DS_B(0x4a4a + i % 3) = plans;
      DS_W(PLAYER) = 0;
    }
    if (live_want("674e")) {
      static const uint16_t characters[] = {'0', '9', '5', 8, '/', ':', 'a', 13};
      DIFF(10, 0x674e, FAR_PASCAL, DS_W(AMOUNT_EDIT), i % 9 == 8 ? 0xd : 0x102, characters[i % 8], 0, 1);
      set_amount_text("12");
    }
  }
  DS_B(0x792) = ui;
}

/* ---- waypoints that go away ---- */

/* The selected fleet gets four waypoints, in a new block when the old one is too short. */
static void long_route(struct Fleet *f)
{
  struct WaypointListHdr *header = LIN(f->waypoints);
  if (header->capacity < 5) {
    uint32_t block = rt_call_orig(12, 0x0568, FAR_CDECL, 3, sizeof(struct Waypoint), 8, 0);
    if (block == 0) return;
    memcpy(FLEET_WAYPOINT(block, 0), FLEET_WAYPOINT(f->waypoints, 0), sizeof(struct Waypoint));
    f->waypoints = block;
    header = LIN(block);
  }
  f->waypoint_count = 4;
  header->count = 4;
  for (unsigned k = 1; k < 4; k++) some_waypoint(FLEET_WAYPOINT(f->waypoints, k));
}
static void waypoints(void)
{
  uint8_t view = DS_B(0x55e);
  for (unsigned i = 0; i < 60; i++) {
    some_fleet(i);
    struct Fleet *f = the_fleet();
    if (f->waypoints == 0) continue;
    if (i % 3) {
      long_route(f);
      DS_W(WAYPOINT_INDEX) = (uint16_t)rn(4);
      if (i % 3 == 1) { /* the place before and after the selected one is the same */
        DS_W(WAYPOINT_INDEX) = 2;
        FLEET_WAYPOINT(f->waypoints, 3)->x = FLEET_WAYPOINT(f->waypoints, 1)->x;
        FLEET_WAYPOINT(f->waypoints, 3)->y = FLEET_WAYPOINT(f->waypoints, 1)->y;
      }
    } else if (f->waypoint_count > 1 && rn(3)) {
      DS_W(WAYPOINT_INDEX) = (uint16_t)(f->waypoint_count - 1);
    }
    DS_B(0x55e) = (uint8_t)(i % 4 == 0 ? view & ~0x80 : view | 0x80);
    if (live_want("6230") && f->waypoint_count > 1) {
      uint32_t at = MK_FP(MEM_SEL_DGROUP, THE_FLEET);
      DIFF(10, 0x6230, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16), rn(f->waypoint_count), i % 3);
    }
    if (live_want("606a")) DIFF(10, 0x606a, FAR_CDECL, i % 2);
  }
  DS_B(0x55e) = view;
  if (!live_want("796c")) return;
  for (unsigned i = 0; i < 60; i++) {
    struct Fleet *gone = any_fleet();
    uint32_t at = 0;
    for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++)
      if (fleet_n(n) == gone) at = live_fleet(n);
    if (i % 3 == 0) gone->xy = any_fleet()->xy;
    if (i % 3 == 1) gone->xy = planet_xy(((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id);
    if (i % 3 == 2) gone->xy = (1000 + rn(400)) | (1000 + rn(400)) << 16;
    for (unsigned k = 0; k < 12; k++) {
      struct Fleet *f = any_fleet();
      if (f->waypoints == 0 || f->waypoint_count == 0) continue;
      struct Waypoint *w = FLEET_WAYPOINT(f->waypoints, rn(f->waypoint_count));
      w->flags = (uint16_t)((w->flags & ~WAYPOINT_TARGET_MASK) | WAYPOINT_TARGET_FLEET);
      w->target_id = gone->id;
    }
    DIFF(10, 0x796c, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16));
  }
}

/* ---- fuel, range and warp ---- */

/* A design that can fly: engines in the slot the hull has for them (sometimes too few of them, or none). */
static void some_flyer(struct ShipDesign *d)
{
  some_design(d);
  d->hull = (uint16_t)rn(32);
  if (rn(6) == 0) d->hull = (uint16_t)(25 + rn(2));
  d->mass = (uint16_t)(rn(3) == 0 ? rn(3000) : 5 + rn(200));
  if (d->slot_count == 0) d->slot_count = 1;
  unsigned slot = rn(8) == 0 ? rn(d->slot_count) : 0;
  for (unsigned n = 0; n < d->slot_count; n++)
    if (d->slots[n].category == 1) d->slots[n].category = 4096;
  if (rn(20) == 0) return;
  d->slots[slot] = (struct DesignSlot){1, (uint8_t)rn(16), (uint8_t)(rn(8) == 0 ? 1 : 4 + rn(6))};
}
static void some_crew(struct Fleet *f, unsigned kinds)
{
  memset(f->ship_count, 0, sizeof f->ship_count);
  for (unsigned k = 0; k < kinds; k++) {
    unsigned n = rn(16);
    some_flyer(design_of(f->owner, n));
    f->ship_count[n] = (uint16_t)(1 + rn(rn(3) == 0 ? 300 : 8));
  }
  for (unsigned n = 0; n < 4; n++) f->cargo[n] = rn(2) ? rn(rn(3) ? 300 : 20000) : 0;
  f->fuel = rn(rn(2) ? 500 : 100000);
}
static void flights(void)
{
  for (unsigned i = 0; i < 150; i++) {
    some_fleet(i % 7 == 6 ? i + 1 : i);
    struct Fleet *f = the_fleet();
    if (f->waypoints == 0) continue;
    uint32_t at = MK_FP(MEM_SEL_DGROUP, THE_FLEET);
    uint16_t low = (uint16_t)at, high = (uint16_t)(at >> 16), last = (uint16_t)(f->waypoint_count - 1);
    some_crew(f, i % 23 == 22 ? 0 : 1 + rn(4));
    player_row(0)->trait_bits = rn(2) ? rnd() : 0;
    if (i % 4 == 0)
      for (unsigned n = 0; n < f->waypoint_count; n++) FLEET_WAYPOINT(f->waypoints, n)->x = (uint16_t)(1000 + rn(rn(2) ? 60 : 1400));
    if (live_want("678c")) DIFF(10, 0x678c, FAR_CDECL, i % 5 ? low : 0, i % 5 ? high : 0, i % 2);
    if (live_want("6312")) {
      uint16_t want = (uint16_t)(i % 2);
      bool leg = last > 0 && i % 3 == 0;
      uint32_t way = i % 5 == 0 ? 0xffffffffu : 1 + rn(rn(2) ? 2000 : 100);
      if (!leg && !want && way == 0xffffffffu) way = 100;
      DIFF(10, 0x6312, FAR_CDECL, low, high, leg ? rn(last) : 0, leg ? 0xffff : rn(11), (uint16_t)way, (uint16_t)(way >> 16), want);
    }
    if (live_want("6948")) {
      for (unsigned n = 1; n <= last; n++) { /* some stops at starbases */
        struct Waypoint *w = FLEET_WAYPOINT(f->waypoints, n);
        if (rn(2)) w->flags = (uint16_t)((w->flags & ~WAYPOINT_WARP_MASK) | (4 + rn(7)) << WAYPOINT_WARP_SHIFT);
        for (unsigned k = 0; rn(2) && k < DS_W(DS_PLANET_COUNT); k++) {
          const struct Planet *p = (const struct Planet *)live_planet(k);
          if ((p->flags & PLANET_FLAG_HAS_STARBASE) == 0 || p->owner != 0) continue;
          w->target_id = p->id;
          w->flags = (uint16_t)((w->flags & ~WAYPOINT_TARGET_MASK) | WAYPOINT_TARGET_PLANET);
          own_starbase_design(p->starbase & 15)->hull = (uint16_t)(32 + rn(5));
        }
      }
      DIFF(10, 0x6948, FAR_CDECL, low, high, i % 6 == 5 ? 0 : last, 0);
    }
  }
}

/* The calls that the turns made. They leave the state of the last recorded call, so they come after everything else. */
static void recorded_flights(void)
{
  if (live_want("6312")) LIVE_FOR(0x6312, 3, LM_FLEETS | LM_PLAYER) DIFF(10, 0x6312, FAR_CDECL, LA7);
  if (live_want("678c")) LIVE_FOR(0x678c, 3, LM_FLEETS) DIFF(10, 0x678c, FAR_CDECL, LA3);
  if (live_want("6230")) LIVE_FOR(0x6230, 2, LM_FLEETS) DIFF(10, 0x6230, FAR_CDECL, LA4);
  if (live_want("6c1c")) LIVE_FOR(0x6c1c, 3, LM_FLEETS) DIFF(10, 0x6c1c, FAR_CDECL, LA2);
  if (live_want("78b6")) LIVE_FOR(0x78b6, 2, LM_FLEETS) DIFF(10, 0x78b6, FAR_CDECL, LA5);
  if (live_want("796c")) LIVE_FOR(0x796c, 2, LM_FLEETS) DIFF(10, 0x796c, FAR_CDECL, LA2);
  if (live_want("7a92")) LIVE_FOR(0x7a92, 2, LM_PLAYER) DIFF(10, 0x7a92, FAR_CDECL, LA3);
}

/* ---- ships, designs and prices ---- */

/* The two records of room() are two fleets of the player as they are after ships were moved between them. */
static void moved_ships(unsigned i)
{
  unsigned count = DS_W(DS_FLEET_COUNT), a = rn(count);
  while (fleet_n(a)->owner != 0) a = (a + 1) % count;
  unsigned b = (a + 1) % count;
  while (fleet_n(b)->owner != 0) b = (b + 1) % count;
  struct Fleet *f = fleet_n(a), *g = fleet_n(b), *left = LINN(record(0)), *right = LINN(record(1));
  bool large = i % 4 == 3;
  for (unsigned n = 0; n < 16; n++)
    if (design_of(0, n)->hull > 36) some_design(design_of(0, n)); /* no ships of a design that is not there */
  for (unsigned k = 0; k < 2; k++) {
    struct Fleet *one = k ? g : f;
    for (unsigned n = 0; n < 16; n++) {
      one->ship_count[n] = (uint16_t)(rn(3) ? 0 : 1 + rn(large ? 2000 : 30));
      one->damage[n] = (uint16_t)(rn(3) ? (1 + rn(100)) | rn(501) << 7 : 0);
    }
    for (unsigned n = 0; n < 4; n++) one->cargo[n] = rn(3) == 0 ? 0 : rn(large ? 90000 : 700);
    one->fuel = rn(large ? 200000 : 2000);
  }
  *left = *f;
  *right = *g;
  if (a == b || i % 5 == 4) { /* a new fleet */
    right->flags |= FLEET_FLAG_EMPTY;
    memset(right->ship_count, 0, sizeof right->ship_count);
    memset(right->cargo, 0, sizeof right->cargo + sizeof right->fuel);
  }
  for (unsigned n = 0; n < 16; n++) {
    struct Fleet *from = rn(2) ? left : right, *to = from == left ? right : left;
    unsigned ships = from->ship_count[n], moved = rn(3) == 0 ? ships : ships ? rn(ships + 1) : 0;
    from->ship_count[n] = (uint16_t)(ships - moved);
    to->ship_count[n] = (uint16_t)(to->ship_count[n] + moved);
  }
  if (i % 9 == 8) left->ship_count[rn(16)]++;
}
static void queue_designs(unsigned design)
{
  for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) {
    struct Planet *p = (struct Planet *)live_planet(n);
    if (p->owner != 0) continue;
    if (p->queue == 0) p->queue = rt_call_orig(12, 0x0568, FAR_CDECL, 3, 4, 12, 0);
    if (p->queue == 0) continue;
    struct ProdQueueHdr *q = LIN(p->queue);
    q->count = (uint8_t)(rn(8) == 0 ? 0 : 1 + rn(q->capacity < 5 ? q->capacity : 5));
    unsigned all = rn(4);
    for (unsigned k = 0; k < q->count; k++)
      PROD_QUEUE_ENTRY(p->queue, k) = prod_entry((uint16_t)(all == 0 || rn(2) ? design : rn(26)), (uint16_t)(1 + rn(50)), (uint16_t)(all && rn(3) == 0 ? 1 : 2)) |
                                      (rn(3) == 0 ? rn(100) << 20 : 0);
  }
}
/* A planet of the player that has a queue becomes the selected one. */
static void select_queue(void)
{
  for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) {
    const struct Planet *p = (const struct Planet *)live_planet(n);
    if (p->owner == 0 && p->queue != 0) {
      struct Fleet *f = own_fleet(0);
      f->planet_id = p->id;
      f->xy = planet_xy(p->id);
      select_planet(p->id);
      return;
    }
  }
}
static void ships_and_designs(void)
{
  DS_W(PLAYER) = 0;
  for (unsigned i = 0; i < 110 && live_want("6c1c"); i++) {
    moved_ships(i);
    DIFF(10, 0x6c1c, FAR_CDECL, record(i % 3 == 0 && i % 5 != 4), record(!(i % 3 == 0 && i % 5 != 4)));
  }
  for (unsigned i = 0; i < 40 && live_want("78b6"); i++) {
    moved_ships(4 * i);
    unsigned count = DS_W(DS_FLEET_COUNT), a = rn(count);
    while (fleet_n(a)->owner != 0) a = (a + 1) % count;
    unsigned b = (a + 1) % count;
    while (fleet_n(b)->owner != 0) b = (b + 1) % count;
    if (a == b) continue;
    fleet_n(a)->flags &= (uint8_t)~4, fleet_n(b)->flags &= (uint8_t)~4;
    uint32_t to = live_fleet(a), from = live_fleet(b);
    DIFF(10, 0x78b6, FAR_CDECL, (uint16_t)to, (uint16_t)(to >> 16), (uint16_t)from, (uint16_t)(from >> 16), i % 2);
  }
  for (unsigned i = 0; i < 60; i++) {
    unsigned design = i % 3 == 0 ? 16 + rn(3) : rn(16);
    some_fleet(i % 7 == 6 ? i + 1 : i);
    queue_designs(design);
    if (i % 4 == 1) select_queue();
    if (live_want("77cc")) DIFF(10, 0x77cc, FAR_CDECL, design, room(ORDER));
    if (live_want("7680")) DIFF(10, 0x7680, FAR_CDECL, design);
    for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) { /* starbases again: the calls before this one may have taken them all */
      struct Planet *p = (struct Planet *)live_planet(n);
      if (p->owner == 0 && rn(2)) p->flags |= PLANET_FLAG_HAS_STARBASE, p->starbase = (p->starbase & ~15u) | rn(3);
    }
    if (live_want("7426")) DIFF(10, 0x7426, FAR_CDECL, i % 6 == 0 ? rn(10) : 0, i % 3);
    if (live_want("748c")) {
      if (design < 16 && i % 5 == 4) { /* a fleet of this design only */
        struct Fleet *f = own_fleet(0);
        memset(f->ship_count, 0, sizeof f->ship_count);
        f->ship_count[design] = 4;
      }
      if (design < 16 && i % 2) {
        struct Fleet *f = the_fleet();
        for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++)
          if (fleet_n(n)->id == f->id) fleet_n(n)->ship_count[design] = 5, fleet_n(n)->ship_count[(design + 1) % 16] = 3;
      }
      if (DS_W(KIND) == KIND_FLEET) many_fleets_here(); /* the pane reads what the stack holds when nothing else is here */
      DIFF(10, 0x748c, FAR_CDECL, design, i % 8 == 7 ? 1 : 0);
    }
  }
}

static void prices(void)
{
  if (!live_want("7a92")) return;
  struct Player *me = player_row(0), old = *me;
  uint8_t ui = DS_B(0x794);
  for (unsigned i = 0; i < 400; i++) {
    uint16_t ref = room(ORDER);
    DS_W(ref) = (uint16_t)(1u << i % 16);
    DS_W(ref + 2) = (uint16_t)rn(i % 16 == 9 ? 16 : i % 16 == 15 ? 18 : 7);
    DS_D(ref + 4) = 0;
    (void)rt_call_orig(2, 0x50f8, FAR_CDECL, 1, ref);
    if (DS_D(ref + 4) == 0) continue;
    for (unsigned k = 0; k < TECH_FIELD_COUNT; k++) me->tech_levels[k] = (int8_t)(rn(5) == 0 ? 0 : rn(27));
    if (i % 3 == 0) {
      const int8_t *needs = (const int8_t *)LIN(DS_D(ref + 4)) + 2;
      for (unsigned k = 0; k < TECH_FIELD_COUNT; k++) me->tech_levels[k] = (int8_t)(needs[k] + (int)(i % 2 ? rn(3) : 0));
    }
    me->attrs[RACE_ATTR_PRIMARY_TRAIT] = (int8_t)rn(10);
    me->trait_bits = rn(4) == 0 ? 0 : rnd();
    DS_B(0x794) = (uint8_t)(i % 13 == 12 ? ui | 8 : ui & ~8);
    DIFF(10, 0x7a92, FAR_CDECL, i % 17 == 16 ? 0xffff : 0, ref, room(ORDER + 0x10));
  }
  *me = old;
  DS_B(0x794) = ui;
}

static void scenarios(void)
{
  g_pane = DS_W(0x156);
  g_dc = GetDC(g_pane);
  DS_W(PLAYER) = 0;
  g_answer = IDOK;
  user_wait_hook = answer_dialog; /* no message box may wait for a user */
  commands(); /* first: a dialog needs room that the arena has only before the other scenarios */
  dialogs();
  mouse();
  tiles();
  counts();
  shows();
  every_design();
  pictures();
  amounts();
  clicks();
  messages();
  drawing();
  lists();
  waypoints();
  prices();
  ships_and_designs();
  flights();
  capacities(); /* last: it changes every design of the game */
  recorded_flights();
}

int main(void) { return live_main(10, targets, sizeof targets / sizeof targets[0], play, scenarios); }
