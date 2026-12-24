/* Segment 9 (the pane of the selected planet, its numbers, the orders of the player) DIFF against the original machine code.
 * The game is started and plays some turns, so that its windows, planets, fleets and designs are there (see live.h); no test doubles. */
#include "live.h"

#include "runtime/dialog.h"
#include "src/pane.h"

static const LiveTarget targets[] = {
    {0x0000, 5}, {0x07e0, 2}, {0x0a18, 4}, {0x0b9e, 3}, {0x0ee0, 3}, {0x1586, 1}, {0x15fe, 3}, {0x1c74, 4}, {0x1d64, 3}, {0x2112, 7},
    {0x2280, 3}, {0x2586, 3}, {0x2a0e, 1},
    {0x2a74, 2}, {0x2d54, 1}, {0x2ed8, 2}, {0x3082, 2}, {0x316c, 4}, {0x3644, 5}, {0x3aa8, 1}, {0x3be8, 3}, {0x3d50, 3}, {0x3e72, 2},
    {0x3ebe, 1}, {0x3f16, 3}, {0x3f3c, 3}, {0x3fd8, 6}, {0x431c, 5}, {0x45aa, 2}, {0x462a, 3}, {0x474c, 3}, {0x48cc, 2}, {0x49ea, 3},
    {0x4a62, 4}, {0x4b0c, 2}, {0x4b8e, 2}, {0x4bec, 3}, {0x4c64, 4}, {0x4d0e, 3}, {0x4d56, 4}, {0x4de8, 3}, {0x4f76, 3}, {0x5078, 4},
    {0x5174, 2}, {0x51bc, 2}, {0x5220, 6},
    {0x553a, 2}, {0x55f4, 4}, {0x5768, 1}, {0x5798, 1}, {0x57f6, 2}, {0x589c, 3}, {0x59d2, 3}, {0x5d32, 0}, {0x5d8a, 1}, {0x5db4, 3},
    {0x6078, 3}, {0x6136, 2}, {0x62ac, 2}, {0x635e, 0}, {0x6372, 3}, {0x641c, 1}, {0x643e, 2}, {0x649a, 0}, {0x651e, 4}, {0x78a0, 1},
    {0x7c26, 2}, {0x7d1e, 2}, {0x7eea, 1}, {0x80da, 1}, {0x8432, 5},
};

static void play(void)
{
  live_new_game(3, 0, 41);
  live_play_turns(3, 12);
}

/* Room in DGROUP for the arguments, in the block of live.h. */
enum { RECT = 0x400, OUT = 0x440 };
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }

enum { PLANET_TILE = 0x07c2, FLEET_TILE = 0x08d6, THE_PLANET = 0x4c08, THE_FLEET = 0x4b8c, PLAYER_ROW = 0xc0, KIND = 0x4b74, SELECTED = 0x4b78 };
static uint16_t g_pane, g_dc;
static uint8_t *my_row(void) { return LINN(0x5a64 + DS_W(0x14c) * PLAYER_ROW); }
static uint16_t lo(uint32_t at) { return (uint16_t)at; }
static uint16_t hi(uint32_t at) { return (uint16_t)(at >> 16); }

/* A planet of the game becomes the selected one, with other numbers in it. */
static void some_planet(void)
{
  struct Planet p;
  do memcpy(&p, live_planet(rn(DS_W(DS_PLANET_COUNT))), sizeof p);
  while (p.owner == 0xffff && rn(8) != 0);
  p.owner = rn(6) == 0 ? 0xffff : DS_W(0x14c);
  if (rn(2)) p.installations = rnd(), p.installations_2 = rnd();
  if (rn(5) == 0) p.installations_2 &= ~0xfffu;
  if (rn(5) == 0) p.installations_2 |= 0x1f000;
  for (unsigned n = 0; n < 4; n++)
    if (rn(3) == 0) p.surface_cargo[n] = rn(3) == 0 ? 0 : rnd() >> (12 + rn(18));
  p.flags = (uint8_t)((p.flags & ~2) | (rn(4) ? 2 : 0));
  p.starbase = rnd();
  if (rn(4) == 0) p.starbase &= 0xffff000f;
  if (rn(4) == 0) p.starbase = (p.starbase & 0xffff000f) | rn(8) << 4;
  p.starbase = (p.starbase & ~0x03ff000fu) | /* design 0 */ (rn(3) ? 1 + rn(DS_W(DS_PLANET_COUNT)) : 0) << 16;
  p.route_target = (uint16_t)(rn(3) ? 1 + rn(DS_W(DS_PLANET_COUNT)) : 0) | (uint16_t)(rnd() & 0xfc00);
  memcpy(LINN(THE_PLANET), &p, sizeof p);
}
/* The design of the starbase: a hull with or without a dock, any strength, mass drivers in its slots. */
static void some_starbase(void)
{
  struct ShipDesign *d = LIN(DS_D(0x10c + 4 * DS_W(0x14c)));
  d->hull = (uint16_t)(0x20 + rn(5));
  d->strength = (uint16_t)(rn(4) == 0 ? 0 : rnd());
  strcpy((char *)d->name, rn(2) ? "Space Station" : "x");
  d->slot_count = (uint8_t)rn(6);
  for (unsigned n = 0; n < 6; n++) ((uint32_ua *)d->slots)[n] = rn(3) ? 0x200 | (5 + rn(12) + rn(3) * 256) << 16 : 4 | (rn(8) + rn(3) * 256) << 16;
}
static void some_race(void)
{
  my_row()[0x4c] = (uint8_t)(rn(3) == 0 ? 8 : rn(10));
  *(uint32_ua *)(my_row() + 0x4e) = rn(2) ? 0 : rnd();
  for (unsigned n = 0; n < 6; n++) my_row()[0x1a + n] = (uint8_t)rn(27);
  my_row()[0x38] = (uint8_t)rn(101);
}
static void some_flags(uint16_t tile)
{
  struct PaneTileFlags { uint16_ua w[8]; } *t = (struct PaneTileFlags *)LINN(tile);
  t->w[5] = (uint16_t)((t->w[5] & 0x37f) | (rn(8) ? 0x80 : 0) | (rn(4) == 0 ? 0x800 : 0) | (rn(3) == 0 ? 0x1000 : 0) | (rn(2) ? 0x400 : 0));
  if (rn(8) == 0) t->w[5] &= 0xff7f;
  DS_B(0x792) = (uint8_t)(rn(3) == 0 ? DS_B(0x792) ^ 8 : DS_B(0x792));
  DS_B(0x793) = (uint8_t)rnd();
}
static void select_planet(uint16_t id) { (void)rt_call_orig(9, 0x2a74, FAR_CDECL, 2, 1, id); }
static void select_fleet(uint16_t id) { (void)rt_call_orig(9, 0x2a74, FAR_CDECL, 2, 2, id); }

static void tiles(void)
{
  select_planet(((struct Planet *)live_planet(0))->id);
  for (unsigned i = 0; i < 80; i++) {
    some_race();
    some_planet();
    some_starbase();
    uint16_t length = (uint16_t)strlen("Status");
    *(RECT16 *)LINN(room(RECT)) = (RECT16){10, 10, (int16_t)(60 + rn(150)), 30};
    uint16_t tile = (uint16_t)(PLANET_TILE + 16 * rn(6));
    some_flags(tile);
    if (live_want("0a18")) DIFF(9, 0x0a18, FAR_CDECL, g_dc, tile, room(RECT), DS_W(0x464 + 2 * rn(6)));
    (void)length;
    some_flags(PLANET_TILE);
    if (live_want("2280")) DIFF(9, 0x2280, FAR_CDECL, g_dc, PLANET_TILE, THE_PLANET);
    some_flags(PLANET_TILE + 16);
    if (live_want("0b9e")) DIFF(9, 0x0b9e, FAR_CDECL, g_dc, PLANET_TILE + 16, i % 5 == 0 ? 0 : THE_PLANET);
    some_flags(PLANET_TILE + 32);
    if (live_want("0ee0")) DIFF(9, 0x0ee0, FAR_CDECL, g_dc, PLANET_TILE + 32, THE_PLANET);
    some_flags(PLANET_TILE + 80);
    if (live_want("15fe")) DIFF(9, 0x15fe, FAR_CDECL, g_dc, PLANET_TILE + 80, 0);
    if (live_want("1c74")) DIFF(9, 0x1c74, FAR_CDECL, g_dc, room(RECT), rn(30) - 14, rn(20));
    if (live_want("1586")) DIFF(9, 0x1586, FAR_CDECL, room(OUT));
    if (live_want("2a0e")) {
      DS_W(KIND) = (uint16_t)(i % 4);
      DIFF(9, 0x2a0e, FAR_CDECL, g_pane);
      DS_W(KIND) = 1;
    }
  }
}

/* A planet of a player with something in its production queue: the far pointer to it. */
static uint32_t some_queue(void)
{
  static uint32_t queue;
  if (queue == 0) queue = GlobalLock(GlobalAlloc(0x42, 0x100));
  unsigned k = rn(DS_W(DS_PLANET_COUNT));
  while (((struct Planet *)live_planet(k))->owner == 0xffff) k = (k + 1) % DS_W(DS_PLANET_COUNT);
  struct Planet *p = (struct Planet *)live_planet(k);
  struct ProdQueueHdr *q = LIN(queue);
  q->capacity = 20;
  q->count = (uint8_t)(1 + rn(5));
  for (unsigned n = 0; n < q->count; n++) {
    /* a planet item (0 to 6 are the automatic ones), or a ship design */
    uint32_t number = rn(rn(2) ? 14 : 7);
    if (number == 10) number = 12; /* no item has the number 10: the original would build it for whatever cost lies on the stack */
    uint32_t item = rn(3) ? (2u << 16 | number << 10) : (4u << 16 | rn(2) << 10);
    ((uint32_ua *)(q + 1))[n] = item | (rn(12) == 0 ? 0 : rn(3) == 0 ? 1 : 1 + rn(rn(3) ? 6 : 400));
  }
  p->queue = queue;
  if (rn(3) == 0)
    for (unsigned n = 0; n < 4; n++) p->surface_cargo[n] = rn(rn(2) ? 4000 : 200);
  return MK_FP(DS_W(DS_PLANET_PTR + 2), DS_W(DS_PLANET_PTR) + k * sizeof(struct Planet));
}
static void production(void)
{
  for (unsigned i = 0; i < 120; i++) {
    uint32_t at = some_queue();
    struct Planet *p = LIN(at);
    struct ProdQueueHdr *q = LIN(p->queue);
    uint8_t count = q->count;
    if (i % 7 == 6) q->count = 0;
    DS_W(0x14c) = p->owner;
    if (live_want("2112"))
      DIFF(9, 0x2112, FAR_CDECL, lo(at), hi(at), i % 2 ? lo(p->queue) : 0, i % 2 ? hi(p->queue) : 0, rn(count + 2u), i % 3 ? room(OUT) : 0, i % 4 ? room(OUT) + 2 : 0);
    memcpy(LINN(THE_PLANET), p, sizeof *p);
    if (i % 11 == 10) ((struct Planet *)LINN(THE_PLANET))->queue = 0;
    if (rn(2)) ((struct Planet *)LINN(THE_PLANET))->route_target = (uint16_t)rn(20);
    some_flags(PLANET_TILE + 64);
    if (i % 3 == 0) DS_W(0x832) = (uint16_t)rnd();
    if (live_want("1d64")) DIFF(9, 0x1d64, FAR_CDECL, g_dc, PLANET_TILE + 64, THE_PLANET);
  }
  DS_W(0x14c) = 0;
}

/* A planet or a fleet is selected and the lists of the pane are filled. */
static void select_something(unsigned i)
{
  if (i % 3 != 0 && DS_W(DS_FLEET_COUNT) != 0) {
    uint32_t fleets = DS_D(DS_FLEET_PTRS);
    const struct Fleet *f = LIN(((uint32_ua *)LIN(fleets))[rn(DS_W(DS_FLEET_COUNT))]);
    select_fleet(f->id);
  } else {
    select_planet(((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id);
  }
}
/* A mineral packet at the place that is shown, behind the fleets of the list. */
static void add_packet(uint16_t combo)
{
  live_scatter_objects();
  struct MapObject *o = LIN(DS_D(DS_MAP_OBJECTS));
  if (DS_W(0x1892) == 0) DS_W(0x1892) = 1;
  o->owner_kind_bits = (uint8_t)(MAPOBJ_KIND_PACKET | rn(3) << 1);
  o->xy = DS_D(0x4b70);
  for (unsigned n = 0; n < 3; n++) o->minerals[n] = (int16_t)rn(900);
  SendMessage(combo, 0x400 + 3, 0, MK_FP(MEM_SEL_DGROUP, 0x430)); /* CB_ADDSTRING */
}
static void fleets(void)
{
  uint16_t combo = DS_W(0x54f2);
  for (unsigned i = 0; i < 60; i++) {
    DS_W(0x14c) = i % 4 == 3 ? 1 : 0;
    select_something(i);
    if (i % 3 == 0) add_packet(combo);
    int count = (int)SendMessage(combo, 0x400 + 6, 0, 0); /* CB_GETCOUNT */
    if (count > 0) SendMessage(combo, 0x400 + 14, (uint16_t)(i % 5 == 0 ? 0xffff : i % 3 == 0 ? (unsigned)count - 1 : rn((unsigned)count)), 0);
    bool fleet = DS_W(KIND) == 2;
    uint16_t tile = fleet ? FLEET_TILE + 96 : PLANET_TILE + 48;
    some_flags(tile);
    if (i % 4 == 0) DS_W(0x2674) = (uint16_t)rnd();
    DS_B(0x790) = (uint8_t)rnd();
    if (live_want("2586")) DIFF(9, 0x2586, FAR_CDECL, g_dc, tile, fleet ? THE_FLEET : 0);
    if (fleet) {
      some_flags(FLEET_TILE);
      if (live_want("2280")) DIFF(9, 0x2280, FAR_CDECL, g_dc, FLEET_TILE, THE_FLEET);
    }
    if (live_want("07e0")) {
      DIFF(9, 0x07e0, FAR_CDECL, i % 2 ? g_dc : 0, i % 5 == 0 ? 0x0fff : i % 5 == 1 ? 0x8004 : i % 5 == 2 ? 0x4000 | rn(0x1000) : 1u << rn(12));
      if (i % 10 == 0) {
        uint16_t id = DS_W(SELECTED);
        DS_W(SELECTED) = 0xffff;
        my_row()[0x54] = (uint8_t)(i % 20 == 0);
        DIFF(9, 0x07e0, FAR_CDECL, g_dc, 0xfff);
        my_row()[0x54] = 0;
        DS_W(SELECTED) = id;
      }
    }
  }
  DS_W(0x14c) = 0;
}

static uint16_t g_answer;
static bool answer_dialog(void)
{
  HWND16 box;
  int buttons, first;
  RECT16 places[3], icon, text;
  uint16_t ids[3];
  if (user_msgbox_info(&box, &buttons, places, ids, &first, &icon, &text)) {
    if (g_answer != IDOK && buttons > 1) PostMessage(box, WM_KEYDOWN, VK_TAB, 0); /* the second button */
    return PostMessage(box, WM_KEYDOWN, VK_RETURN, 0) != 0;
  }
  uint16_t window = GetActiveWindow();
  return window != 0 && PostMessage(window, WM_COMMAND, g_answer, 0) != 0;
}
static void drain(void)
{
  uint32_t at = MK_FP(MEM_SEL_DGROUP, room(RECT));
  for (unsigned n = 0; n < 100 && PeekMessage(at, 0, 0, 0, PM_REMOVE); n++) (void)DispatchMessage(at);
}
static void PANE(uint16_t message, uint16_t wParam, uint16_t high, uint16_t low) { DIFF(9, 0x0000, FAR_PASCAL, g_pane, message, wParam, high, low); }
static void window_procedure(void)
{
  if (!live_want("0000")) return;
  select_planet(((struct Planet *)live_planet(0))->id);
  uint16_t record = room(OUT);
  PANE(WM_ERASEBKGND, g_dc, 0, 0);
  PANE(WM_CTLCOLOR, g_dc, 6, DS_W(0x267c));
  PANE(WM_CTLCOLOR, g_dc, 6, DS_W(0x5440));
  PANE(WM_GETMINMAXINFO, 0, MEM_SEL_DGROUP, record);
  PANE(WM_MEASUREITEM, 0, MEM_SEL_DGROUP, record);
  PANE(0x222, 1, 0, 0);
  PANE(0x222, 0, 0, 0);
  PANE(WM_LBUTTONUP, 0, 5, 5);
  PANE(WM_TIMER, 0, 5, 5);
  PANE(WM_USER + 5, 1, 2, 3);
  PANE(WM_CREATE, 0, 0, 0);
  for (unsigned i = 0; i < 24; i++) {
    *(DRAWITEMSTRUCT16 *)LINN(record) =
        (DRAWITEMSTRUCT16){2, 0, (uint16_t)(i % 4 == 3 ? 0xffff : i % 4), (uint16_t)(i % 5), (uint16_t)rn(32), DS_W(i % 2 ? 0x5440 : 0x54f2), g_dc, {5, 5, 120, 21}, i};
    PANE(WM_DRAWITEM, 0, MEM_SEL_DGROUP, record);
  }
  user_wait_hook = answer_dialog;
  for (unsigned i = 0; i < 40; i++) {
    DS_W(0x14c) = 0;
    select_something(i % 4 == 3 ? 1 : 0);
    if (i % 5 == 4) select_planet(((struct Planet *)live_planet(0))->id);
    g_answer = i % 3 ? IDOK : IDCANCEL;
    InvalidateRect(g_pane, 0, 1);
    PANE(WM_PAINT, 0, 0, 0);
    if (i % 10 == 9) DS_W(0x14c) = 2;
    PANE(WM_CHAR, i % 3 == 2 ? 'x' : i % 2 ? 'f' : 'F', 0, 0);
    PANE(WM_CHAR, 'f', 0, 0);
    DS_W(0x14c) = 0;
    POINT16 at = {(int16_t)rn(400), (int16_t)rn(400)};
    ClientToScreen(g_pane, MK_FP(MEM_SEL_DGROUP, (*(POINT16 *)LINN(record) = at, record)));
    at = *(POINT16 *)LINN(record);
    rt_input_mouse(at.x, at.y, 0, i);
    drain();
    PANE(WM_SETCURSOR, 0, 0, 0);
  }
  user_wait_hook = NULL;
}
/* A planet with fleets in orbit, if there is one. */
static uint16_t busy_planet(void)
{
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) {
    const struct Fleet *f = LIN(((uint32_ua *)LIN(DS_D(DS_FLEET_PTRS)))[n]);
    if (f->planet_id != 0xffff && f->owner == DS_W(0x14c)) return f->planet_id;
  }
  return ((struct Planet *)live_planet(0))->id;
}
static void commands(void)
{
  if (!live_want("0000")) return;
  user_wait_hook = answer_dialog;
  static const uint8_t buttons[] = {PANE_CARGO, PANE_GOTO_FLEET, PANE_MERGE, PANE_PREVIOUS, PANE_NEXT, PANE_CHANGE, PANE_CLEAR, PANE_RENAME};
  uint16_t combo = DS_W(0x54f2);
  for (unsigned i = 0; i < 48; i++) {
    select_planet(busy_planet());
    if (i % 3 == 0) add_packet(combo);
    int count = (int)SendMessage(combo, 0x400 + 6, 0, 0);
    if (count > 0) SendMessage(combo, 0x400 + 14, (uint16_t)(i % 7 == 6 ? 0xffff : i % 3 == 0 ? (unsigned)count - 1 : rn((unsigned)count)), 0);
    g_answer = i % 2 ? IDOK : IDCANCEL;
    rt_input_key(VK_SHIFT, 42, i / 8 % 2, i);
    drain();
    PANE(WM_COMMAND, 0, i % 16 == 15, DS_W(0x2912 + 2 * buttons[i % 8]));
  }
  for (unsigned i = 0; i < 4; i++) {
    DS_B(0x791) = (uint8_t)(i & 1 ? DS_B(0x791) | 8 : DS_B(0x791) & ~8);
    PANE(WM_COMMAND, 0, i / 2 + 0, DS_W(0x54f2));
    PANE(WM_COMMAND, 0, i / 2 + 0, DS_W(0x5440));
  }
  static const uint16_t clicks[] = {WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, WM_RBUTTONDOWN};
  for (unsigned i = 0; i < 3; i++) PANE(clicks[i], 0, 900, 900);
  select_something(1);
  PANE(WM_COMMAND, 0, 0, DS_W(0x2912 + 2 * PANE_NEXT));
  PANE(WM_COMMAND, 0, 0, DS_W(0x2912 + 2 * PANE_PREVIOUS));
  user_wait_hook = NULL;
}

/* The numbers of a race that people, mines and factories depend on; the ideal of an axis lies inside its range. */
static void some_people(uint16_t player)
{
  struct Player *r = (struct Player *)LINN(0x5a64 + player * PLAYER_ROW);
  for (unsigned n = 0; n < 3; n++) {
    r->env_low[n] = (int8_t)rn(60);
    r->env_center[n] = (int8_t)(r->env_low[n] + 1 + (int)rn(19));
    r->env_high[n] = (int8_t)(r->env_center[n] + 1 + (int)rn(20));
    if (rn(4) == 0) r->env_low[n] = r->env_center[n] = r->env_high[n] = -1;
  }
  for (unsigned n = 0; n < 6; n++) r->tech_levels[n] = (int8_t)rn(27);
  r->attrs[0] = (int8_t)(7 + rn(19));
  for (unsigned n = 1; n < 7; n++) r->attrs[n] = (int8_t)(5 + rn(21));
  r->attrs[14] = (int8_t)(rn(3) == 0 ? 8 : rn(10));
  r->trait_bits = rn(3) ? rnd() : 0;
}
/* A planet of the table gets other values and other people: the far pointer to it. */
static uint32_t some_world(void)
{
  unsigned k = rn(DS_W(DS_PLANET_COUNT));
  struct Planet *p = (struct Planet *)live_planet(k);
  p->owner = (uint16_t)(rn(5) == 0 ? 0xffff : rn(3));
  for (unsigned n = 0; n < 3; n++) {
    p->env_original[n] = (uint8_t)rn(101);
    p->env_current[n] = (uint8_t)(rn(3) ? p->env_original[n] : rn(101));
  }
  p->surface_cargo[3] = rn(8) == 0 ? 0 : rn(rn(3) ? 20000 : 1000);
  p->installations = rn(3) ? rnd() >> rn(12) : rn(8) << 8 | rn(8) << 20;
  p->flags = (uint8_t)(rn(4) ? p->flags | 2 : p->flags & ~2);
  p->starbase = (p->starbase & ~0xfu) | rn(10);
  return MK_FP(DS_W(DS_PLANET_PTR + 2), DS_W(DS_PLANET_PTR) + k * sizeof(struct Planet));
}
static void some_bases(void)
{
  for (uint16_t player = 0; player < 3; player++)
    for (unsigned k = 0; k < 10; k++) {
      struct ShipDesign *d = (struct ShipDesign *)LIN(DS_D(0x10c + 4 * player)) + k;
      d->hull = (uint16_t)(0x20 + rn(5));
      d->version = (uint8_t)(rn(3) ? 7 : 3);
      d->slot_count = (uint8_t)rn(7);
      for (unsigned n = 0; n < 6; n++) ((uint32_ua *)d->slots)[n] = rn(4) ? 0x200 | (rn(17) + rn(3) * 256) << 16 : 4 | (rn(8) + rn(3) * 256) << 16;
    }
}
static void numbers(void)
{
  for (unsigned i = 0; i < 160; i++) {
    for (uint16_t player = 0; player < 3; player++) some_people(player);
    some_bases();
    DS_W(0x14c) = (uint16_t)rn(3);
    uint32_t at = some_world();
    const struct Planet *p = LIN(at);
    uint16_t player = (uint16_t)rn(3);
    if (live_want("474c")) DIFF(9, 0x474c, FAR_CDECL, lo(at), hi(at), player);
    if (live_want("462a")) DIFF(9, 0x462a, FAR_CDECL, lo(at), hi(at), rn(2) ? DS_W(0x14c) : player);
    if (live_want("51bc")) DIFF(9, 0x51bc, FAR_CDECL, lo(at), hi(at));
    if (live_want("3d50")) DIFF(9, 0x3d50, FAR_CDECL, lo(at), hi(at), i % 2);
    if (live_want("48cc")) DIFF(9, 0x48cc, FAR_CDECL, p->id, rn(2) && p->owner != 0xffff ? p->owner : player);
    if (live_want("45aa")) DIFF(9, 0x45aa, FAR_CDECL, lo(at), hi(at));
    if (live_want("49ea")) DIFF(9, 0x49ea, FAR_CDECL, lo(at), hi(at), player);
    if (live_want("4a62")) DIFF(9, 0x4a62, FAR_CDECL, lo(at), hi(at), player, i % 2);
    if (live_want("4b0c")) DIFF(9, 0x4b0c, FAR_CDECL, lo(at), hi(at));
    if (live_want("4b8e")) DIFF(9, 0x4b8e, FAR_CDECL, lo(at), hi(at));
    if (live_want("4bec")) DIFF(9, 0x4bec, FAR_CDECL, lo(at), hi(at), player);
    if (live_want("4c64")) DIFF(9, 0x4c64, FAR_CDECL, lo(at), hi(at), player, i % 2);
    if (live_want("4d0e")) DIFF(9, 0x4d0e, FAR_CDECL, lo(at), hi(at), player);
    if (live_want("4d56")) DIFF(9, 0x4d56, FAR_CDECL, lo(at), hi(at), player, i % 2);
    if (live_want("4de8")) DIFF(9, 0x4de8, FAR_CDECL, lo(at), hi(at), player);
    if (live_want("3082")) DIFF(9, 0x3082, FAR_CDECL, rn(DS_W(DS_PLANET_COUNT) + 4) - 2, i % 2);
    if (live_want("5078")) DIFF(9, 0x5078, FAR_CDECL, i % 3 ? lo(at) : 0, i % 3 ? hi(at) : 0, player, rn(10));
    if (p->owner != 0xffff && live_want("5220")) DIFF(9, 0x5220, FAR_CDECL, lo(at), hi(at), room(OUT), room(OUT) + 8, room(OUT) + 16, i % 2);
    if (i % 8 == 7) DS_W(0x14c) = 0xffff;
    if (p->owner != 0xffff && live_want("5220")) DIFF(9, 0x5220, FAR_CDECL, lo(at), hi(at), room(OUT), room(OUT) + 8, room(OUT) + 16, 1 - i % 2);
    if (live_want("4f76")) DIFF(9, 0x4f76, FAR_CDECL, lo(at), hi(at), i % 3 ? room(OUT) : 0);
  }
  DS_W(0x14c) = 0;
}

/* The lines of the lists: texts with every mark, and the values written as text. */
static void lines(void)
{
  uint16_t record = room(OUT);
  for (unsigned i = 0; i <= 100; i++) {
    if (live_want("3ebe")) DIFF(9, 0x3ebe, FAR_CDECL, i);
    if (live_want("3e72")) DIFF(9, 0x3e72, FAR_CDECL, i % 4, i);
  }
  for (unsigned i = 0; i < 160; i++) {
    static const char marks[] = " #&*IP!";
    char *text = (char *)LINN(room(0x500));
    unsigned n = 0;
    text[n++] = marks[i % 7];
    if (text[0] == 'P') text[n++] = (char)rn(101);
    text[n++] = (char)(0x20 + rn(4));
    n += (unsigned)snprintf(text + n, 100, "%4u%s", (unsigned)rn(rn(2) ? 10000 : 30), rn(4) ? "Factory" : "A name that is much too long for the line of a list box");
    if (rn(4) == 0) text[(text[0] == 'P') + 5] = '*';
    if (i % 11 == 0) DS_D(0x27ee) = i % 2 ? 0 : 0xffffff;
    *(RECT16 *)LINN(room(RECT)) = (RECT16){10, 10, (int16_t)(20 + rn(170)), 26};
    if (live_want("3fd8")) DIFF(9, 0x3fd8, FAR_CDECL, g_dc, room(RECT), room(0x500), rn(3), rn(2), i % 3);
    uint16_t box = DS_W(i % 4 == 0 ? 0x5440 : i % 4 == 1 ? 0x539e : 0x54f2);
    *(DRAWITEMSTRUCT16 *)LINN(record) = (DRAWITEMSTRUCT16){2, 0, (uint16_t)rn(3), 1, (uint16_t)rn(32), box, g_dc, {5, 5, 120, 21}, i};
    if (live_want("3f16")) DIFF(9, 0x3f16, FAR_CDECL, record, MEM_SEL_DGROUP, 0);
    if (live_want("3f3c")) DIFF(9, 0x3f3c, FAR_CDECL, record, MEM_SEL_DGROUP, rn(9) - 4);
    DS_D(record) = (rn(3) ? 2u << 16 : rnd() & 0xe0000) | rn(rn(3) ? 14 : 128) << 10 | rn(1024);
    if (live_want("5174")) DIFF(9, 0x5174, FAR_CDECL, record, MEM_SEL_DGROUP);
  }
  if (!live_want("431c")) return;
  for (unsigned i = 0; i < 90; i++) {
    uint32_t at = some_queue();
    struct Planet *p = LIN(at);
    DS_W(0x14c) = p->owner;
    if (i % 9 == 8) ((struct ProdQueueHdr *)LIN(p->queue))->count = 0;
    if (i % 3 == 0) DS_W(0xcd6) = (uint16_t)(i % 2 ? g_pane : 0);
    uint32_t queue = p->queue;
    if (i % 10 == 9) p->queue = 0;
    memcpy(LINN(THE_PLANET), p, sizeof *p);
    if (i % 2) DIFF(9, 0x431c, FAR_CDECL, i % 4 == 1 ? DS_W(0x5440) : 0, i % 3 ? 0 : lo(queue), i % 3 ? 0 : hi(queue), 0, 0);
    else DIFF(9, 0x431c, FAR_CDECL, 0, i % 3 ? 0 : lo(queue), i % 3 ? 0 : hi(queue), lo(at), hi(at));
  }
  DS_W(0xcd6) = 0;
  DS_W(0x14c) = 0;
}

/* Planets and fleets are selected, by number and by going to the next one. */
static uint16_t some_fleet_id(void)
{
  return DS_W(DS_FLEET_COUNT) == 0 ? 0 : ((const struct Fleet *)LIN(((uint32_ua *)LIN(DS_D(DS_FLEET_PTRS)))[rn(DS_W(DS_FLEET_COUNT))]))->id;
}
static void selection(void)
{
  for (unsigned i = 0; i < 70; i++) {
    DS_W(0x14c) = (uint16_t)(i % 5 == 4 ? 1 : 0);
    select_something(i);
    if (i % 3 == 0) add_packet(DS_W(0x54f2));
    uint16_t planet = i % 2 ? busy_planet() : ((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id, fleet = some_fleet_id();
    if (live_want("2d54")) DIFF(9, 0x2d54, FAR_CDECL, DS_W(KIND) == 1 ? 0xffff : DS_W(SELECTED));
    if (live_want("2a74")) {
      DS_B(0x791) = (uint8_t)(i % 13 == 12 ? DS_B(0x791) | 8 : DS_B(0x791) & ~8);
      DS_B(0x55e) = (uint8_t)(i % 2 ? DS_B(0x55e) & ~0x10 : DS_B(0x55e) | 0x10);
      DS_B(0x793) = (uint8_t)rnd();
      DS_W(0x15fe) = i % 8 == 7;
      DIFF(9, 0x2a74, FAR_CDECL, 1, i % 16 == 15 ? 0x7ff : planet);
      DIFF(9, 0x2a74, FAR_CDECL, 2, i % 16 == 14 ? 0x7ffe : fleet);
      DIFF(9, 0x2a74, FAR_CDECL, 2, i % 2 ? fleet : some_fleet_id());
      DIFF(9, 0x2a74, FAR_CDECL, 1, planet);
      DIFF(9, 0x2a74, FAR_CDECL, 1, planet);
      DS_W(0x15fe) = 0;
      DS_B(0x791) &= (uint8_t)~8;
    }
    if (live_want("2ed8")) {
      if (i % 4 == 0) DS_W(0x1666) = 0;
      DIFF(9, 0x2ed8, FAR_CDECL, 0, i % 12 == 11 ? 0xffff : i % 12 == 10 ? rn(DS_W(DS_PLANET_COUNT)) : planet);
      DIFF(9, 0x2ed8, FAR_CDECL, i % 2 ? 1 : -1, planet);
    }
  }
  DS_W(0x14c) = 0;
}

/* The mouse goes over a pane, stays down for some moves and comes up. */
static void queue_drag(unsigned moves, uint16_t x, uint16_t y)
{
  drain();
  for (unsigned n = 0; n < moves; n++) PostMessage(g_pane, WM_MOUSEMOVE, 0, MK_FP(n + 1 == moves ? y : rn(400), n + 1 == moves ? x : rn(400)));
  PostMessage(g_pane, WM_LBUTTONUP, 0, MK_FP(y, x));
}
static void clicks(void)
{
  for (unsigned i = 0; i < 24; i++) {
    DS_W(KIND) = (uint16_t)(1 + i % 2);
    if (live_want("3aa8")) DIFF(9, 0x3aa8, FAR_CDECL, i / 2 % 2);
  }
  for (unsigned i = 0; i < 160; i++) {
    if (i % 8 == 0) select_something(i / 8);
    bool fleet = DS_W(KIND) == 2;
    unsigned count = fleet ? 7 : 6, n = rn(count);
    struct PaneTile *tiles = (struct PaneTile *)LINN(fleet ? FLEET_TILE : PLANET_TILE), *tile = &tiles[n];
    if (rn(4) == 0) tiles[rn(count)].flags ^= 0x80;
    if (live_want("3be8")) DIFF(9, 0x3be8, FAR_CDECL, rn(3), rn(3) ? 0xffff : rn(count + 1), rn(2));
    if (live_want("316c")) {
      uint16_t left = (uint16_t)((tile->flags & 7) * 198 + 4), x = (uint16_t)(rn(4) == 0 ? left + 180 : left + rn(170)), y = (uint16_t)(tile->top + 3);
      if (i % 4 == 3) y = (uint16_t)(tile->top + 20 + rn(60));
      if (i % 20 == 19) x = (uint16_t)rn(500), y = (uint16_t)rn(500);
      if (x > left + 172) queue_drag(rn(3), rn(4) ? x : 5, y);
      else queue_drag(rn(4), (uint16_t)(rn(3) ? rn(400) : x), (uint16_t)rn(500));
      DIFF(9, 0x316c, FAR_CDECL, x, y, rn(4), i % 9 == 8);
      if (i % 10 == 0) PANE(WM_LBUTTONDOWN, 0, y, x);
    }
  }
  if (!live_want("3644")) return;
  for (unsigned i = 0; i < 200; i++) {
    select_planet(busy_planet());
    some_race();
    some_bases();
    some_planet();
    if (rn(3)) ((struct Planet *)LINN(THE_PLANET))->owner = 0, ((struct Planet *)LINN(THE_PLANET))->flags |= 2;
    static const uint8_t spots[] = {6, 7, 8, 9, 10, 11, 13, 14, 15, 16, 17};
    unsigned spot = spots[i % 11];
    *(RECT16 *)LINN(0x4aca + 8 * spot) = (RECT16){10, 100, 150, (int16_t)(100 + 3 * (int)DS_W(0x267a))};
    for (unsigned n = 0; n < sizeof spots; n++)
      if (spots[n] != spot && i % 12 != 0) *(RECT16 *)LINN(0x4aca + 8 * spots[n]) = (RECT16){0, -5, 0, -6};
    uint16_t x = 20, y = (uint16_t)(100 + rn(3u * DS_W(0x267a)));
    if (i % 23 == 22) x = 300;
    queue_drag(rn(3), rn(2) ? x : 400, y);
    DS_B(0x793) = (uint8_t)rnd();
    /* the bar of the mass driver's warp is there only when there is a driver; the original divides by its range */
    if (spot == 15 && (uint16_t)rt_call_orig(9, 0x4f76, FAR_CDECL, 3, THE_PLANET, MEM_SEL_DGROUP, 0) == 0) continue;
    DIFF(9, 0x3644, FAR_CDECL, x, y, 0, rn(4) == 0, rn(12) == 0);
  }
}

/* ---- the orders ---- */

enum { BLOCK = 0x4db2, LOG = 0x096c, LOG_LENGTH = 0x0970, LAST_ORDER = 0x0972, LOG_CLOSED = 0x0974, MESSAGES = 0x0ab0, NOBODYS = 0xffff };
static void at_work(bool host) { DS_B(0x790) = (uint8_t)((DS_B(0x790) & ~2) | (host ? 2 : 0)); }
static void teach(bool on) { DS_B(0x791) = (uint8_t)((DS_B(0x791) & ~8) | (on ? 8 : 0)); }
static uint32_t block_of(uint32_t size) { return GlobalLock(GlobalAlloc(0x42, size)); }
static struct Fleet *some_fleet(void)
{
  uint32_t at = 0;
  while (at == 0) at = live_fleet(rn(DS_W(DS_FLEET_COUNT)));
  return LIN(at);
}
static struct Fleet *fleet_of(uint16_t player)
{
  struct Fleet *f = some_fleet();
  for (unsigned n = 0; n < 200 && f->owner != player; n++) f = some_fleet();
  return f;
}
/* A log with some short orders in it, or an empty one. */
static void some_log(void)
{
  uint8_t *log = LIN(DS_D(LOG));
  DS_W(LOG_LENGTH) = 0;
  DS_W(LAST_ORDER) = NOBODYS;
  for (unsigned n = rn(4); n > 0; n--) {
    uint16_t at = DS_W(LOG_LENGTH), size = (uint16_t)rn(9);
    *(uint16_ua *)(log + at) = BLOCK_MAKE(rn(2) ? LOG_RESEARCH : 40 + rn(8), size);
    for (unsigned k = 0; k < size; k++) log[at + 2 + k] = (uint8_t)rn(3);
    DS_W(0x5444) = *(uint16_ua *)(log + at);
    DS_W(LAST_ORDER) = at;
    DS_W(LOG_LENGTH) = (uint16_t)(at + 2 + size);
  }
}
/* A copy of a waypoint list with one more, one less or another waypoint. */
static uint32_t other_waypoints(const struct Fleet *f, uint16_t *count)
{
  static uint32_t block;
  if (block == 0) block = block_of(4 + 40 * sizeof(struct Waypoint));
  uint8_t *list = LIN(block);
  unsigned had = f->waypoint_count > 30 ? 30 : f->waypoint_count, at = had ? rn(had) : 0;
  memcpy(list, LIN(f->waypoints), 4 + 18 * had);
  struct Waypoint *w = (struct Waypoint *)(list + 4);
  switch (rn(6)) {
    case 0: memmove(w + at + 1, w + at, 18 * (had - at)); had++; w[at].x++; if (rn(2)) memset(&w[at].flags, 0, 12); break;
    case 1: if (had > 1) memmove(w + at, w + at + 1, 18 * (had - at)), had--; break;
    case 2: if (had > 2) memmove(w + at, w + at + 2, 18 * (had - at)), had -= 2; break;
    case 3: w[at].flags ^= (uint16_t)rnd(); break;
    case 4: memset(&w[at], 0, 18); break;
    default: break;
  }
  *count = (uint16_t)had;
  list[3] = (uint8_t)had;
  return block;
}
static void order_log(void)
{
  for (unsigned i = 0; i < 160; i++) {
    DS_W(0x14c) = (uint16_t)(i % 7 == 6);
    at_work(i % 16 == 15);
    teach(i % 5 == 4);
    some_log();
    DS_W(0x964) = (uint16_t)(i % 3 == 1);
    DS_W(0x966) = (uint16_t)(i % 4 == 1);
    uint16_t in = room(RECT), out = room(OUT);
    for (unsigned n = 0; n < 24; n++) DS_W(0x276e + 2 * n) = DS_W(in + 2 * n) = (uint16_t)(rn(3) ? 0 : rn(2) ? rnd() : rn(9));
    for (unsigned n = 1; n < 6; n++) {
      static const uint8_t shift[] = {31, 26, 17, 1, 9};
      DS_D(in + 4 * n) = rn(2) ? 0 : (uint32_t)((int32_t)rnd() >> shift[(i + (rn(9) == 0)) % 5]);
      DS_D(0x2744 + 4 * n) = rn(2) ? 0 : (uint32_t)((int32_t)rnd() >> shift[i % 5]);
    }
    DS_W(in) = some_fleet_id(), DS_W(in + 2) = (uint16_t)(1u << rn(4)), DS_W(0x2744) = some_fleet_id(), DS_W(0x2746) = 2;
    DS_W(0x276e) = some_fleet_id(), DS_W(0x2770) = 2;
    if (live_want("6136")) DIFF(9, 0x6136, FAR_CDECL, i % 2 ? 0x2744 : in, i % 2 ? in : 0x2744);
    if (live_want("62ac")) DIFF(9, 0x62ac, FAR_CDECL, 0x276e, in);
    if (live_want("6372")) {
      uint16_t length = DS_W(LOG_LENGTH);
      DS_W(LOG_CLOSED) = i % 6 == 5;
      if (i % 20 == 10) DS_W(LOG_LENGTH) = 32000;
      g_answer = IDOK;
      user_wait_hook = answer_dialog;
      DIFF(9, 0x6372, FAR_CDECL, i % 8 == 7 ? 0 : rn(47), i % 9 == 8 ? 0 : rn(60), in);
      user_wait_hook = NULL;
      if (i % 20 == 10) DS_W(LOG_LENGTH) = length;
      DS_W(LOG_CLOSED) = 0;
    }
    if (live_want("643e")) DIFF(9, 0x643e, FAR_CDECL, out, out + 4);
    if (live_want("635e") && DS_W(LAST_ORDER) != NOBODYS) DIFF(9, 0x635e, FAR_CDECL);
    if (live_want("641c")) {
      DS_W(0x15fe) = i % 3 == 2;
      DIFF(9, 0x641c, FAR_CDECL, rn(2));
      DS_W(0x15fe) = 0;
    }
    struct Fleet *f = some_fleet();
    if (live_want("5768")) DIFF(9, 0x5768, FAR_CDECL, f->id);
    if (live_want("5798")) {
      DS_W(0x53a0) = out;
      DS_W(0x27f2) = (uint16_t)rn(9);
      for (unsigned n = 0; n < 10; n++) DS_W(out + 2 * n) = rn(8) == 0 ? NOBODYS : rn(4) == 0 ? f->id : some_fleet_id();
      DIFF(9, 0x5798, FAR_CDECL, f->id);
    }
    if (live_want("57f6")) {
      bool starbase = i % 3 == 2;
      uint32_t designs = DS_D((starbase ? 0x10c : 0xbe) + 4 * DS_W(0x14c)) + rn(starbase ? 10 : 16) * sizeof(struct ShipDesign);
      struct ShipDesign *d = LIN(designs);
      uint8_t flags = d->flags, version = d->version;
      if (i % 4 == 3) d->flags |= 2;
      DIFF(9, 0x57f6, FAR_CDECL, lo(designs), hi(designs));
      d->flags = flags, d->version = version;
    }
    if (live_want("589c")) {
      static const char *const names[] = {"", "Santa Maria", "x", "Long Range Scouts of the 3rd", "\x81\x82 odd \x90", "\x81\x82\x83"};
      strcpy((char *)LINN(out), names[rn(6)]);
      DIFF(9, 0x589c, FAR_CDECL, 2, i % 12 == 11 ? 0x7ffe : f->id, i % 5 == 0 ? 0 : out);
      (void)rt_call_orig(9, 0x589c, FAR_CDECL, 3, 2, f->id, out);
      DIFF(9, 0x589c, FAR_CDECL, 2, f->id, i % 2 ? out : 0); /* the name it just got is freed */
    }
    if (live_want("59d2")) {
      struct Fleet *g = (struct Fleet *)LINN(out);
      uint32_t at = live_fleet(rn(DS_W(DS_FLEET_COUNT)));
      const struct Fleet *was = LIN(at);
      memcpy(g, was, sizeof *g);
      switch (i % 8) {
        case 0: g->ship_count[rn(16)] ^= (uint16_t)rnd(); break;
        case 1: g->cargo[rn(4)] ^= rnd() >> rn(32); break;
        case 2: g->fuel++; break;
        case 3: g->battle_plan ^= 3; g->flags ^= (uint8_t)(rn(4)); break;
        default: g->waypoints = other_waypoints(was, &g->waypoint_count); break;
      }
      DIFF(9, 0x59d2, FAR_CDECL, lo(at), hi(at), out);
      if (i % 2) { /* the same waypoint is changed again */
        struct Waypoint *w = FLEET_WAYPOINT(g->waypoints, 0);
        g->waypoint_count = was->waypoint_count;
        if (i % 8 > 3) w->flags ^= 0x10;
        (void)rt_call_orig(9, 0x59d2, FAR_CDECL, 3, lo(at), hi(at), out);
        if (i % 8 > 3) w->flags ^= 0x20;
        DIFF(9, 0x59d2, FAR_CDECL, lo(at), hi(at), out);
      }
    }
    if (live_want("5d32")) {
      for (unsigned n = 0; n < 16; n++) my_row()[0x70 + n] = (uint8_t)rn(3);
      if (i % 3 == 2) DS_W(0x78) = (uint16_t)rn(17);
      DIFF(9, 0x5d32, FAR_CDECL);
      (void)rt_call_orig(9, 0x5d32, FAR_CDECL, 0);
      my_row()[0x70 + rn(3)] = (uint8_t)rn(3);
      DIFF(9, 0x5d32, FAR_CDECL); /* the older order is replaced */
      DS_W(0x78) = 3;
    }
    if (live_want("5d8a")) {
      struct BattlePlan *plan = (struct BattlePlan *)LINN(out);
      plan->owner_and_number = (uint8_t)(rn(16) << 4 | DS_W(0x14c)), plan->flags = (uint8_t)(rn(7) | (rn(4) == 0 ? 0x40 : 0)), plan->targets = (uint8_t)rnd();
      strcpy((char *)plan->name, i % 2 ? "Kill Starbase" : "\x91#");
      DIFF(9, 0x5d8a, FAR_CDECL, out);
    }
    if (live_want("5db4") || live_want("553a")) {
      uint32_t at = some_queue(), other = block_of(4 + 4 * 24);
      struct Planet *p = LIN(at), *q = (struct Planet *)LINN(out);
      if (rn(5) == 0) p->queue = 0;
      memcpy(q, p, sizeof *q);
      if (p->queue != 0) memcpy(LIN(other), LIN(p->queue), 4 + 4 * 20);
      ((struct ProdQueueHdr *)LIN(other))->capacity = 20;
      q->queue = rn(5) == 0 ? 0 : other;
      switch (i % 8) {
        case 0: q->surface_cargo[rn(4)] ^= rnd() >> rn(32); break;
        case 1: q->installations_2 ^= 0x800000; break;
        case 2: q->starbase ^= rnd(); break;
        case 3: q->route_target ^= (uint16_t)rnd(); break;
        case 4: ((struct ProdQueueHdr *)LIN(other))->count = (uint8_t)rn(9); break;
        case 5: ((uint32_ua *)LIN(other))[1 + rn(3)] ^= 1u << rn(32); break;
        default: break;
      }
      if (live_want("5db4")) {
        DIFF(9, 0x5db4, FAR_CDECL, i % 9 == 8 ? 0 : lo(at), i % 9 == 8 ? 0 : hi(at), out);
        (void)rt_call_orig(9, 0x5db4, FAR_CDECL, 3, lo(at), hi(at), out);
        ((uint32_ua *)LIN(other))[1] ^= 1; /* and once more: the older queue is replaced */
        DIFF(9, 0x5db4, FAR_CDECL, lo(at), hi(at), out);
      }
      GlobalFree(hi(other));
      if (live_want("553a")) {
        if (p->owner != NOBODYS) ((struct Player *)LINN(0x5a64 + p->owner * PLAYER_ROW))->attrs[14] = (int8_t)(rn(2) ? 3 : rn(10));
        for (unsigned n = 0; n < 3; n++) p->env_current[n] = (uint8_t)rn(101);
        p->installations_2 = rnd(), p->starbase = rnd();
        uint32_t queue = rt_call_orig(12, 0x0568, FAR_CDECL, 3, 4, 5, 0); /* it is freed: a block of the game's own heap */
        bool with_queue = rn(3) != 0;
        for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++)
          if (with_queue && (n == p->id || (struct Planet *)live_planet(n) == p)) ((struct Planet *)live_planet(n))->queue = queue;
        if (!with_queue) p->queue = 0;
        if (p->id < DS_W(DS_PLANET_COUNT)) DIFF(9, 0x553a, FAR_CDECL, lo(at), hi(at));
      }
      p->queue = 0;
    }
    if (live_want("6078")) {
      live_scatter_objects();
      if (DS_W(0x1892) != 0) {
        uint32_t at = DS_D(DS_MAP_OBJECTS) + rn(DS_W(0x1892)) * sizeof(struct MapObject);
        struct MapObject *o = (struct MapObject *)LINN(out);
        memcpy(o, LIN(at), sizeof *o);
        if (i % 6) o->minerals[rn(3)] ^= (int16_t)(rnd() >> 17);
        DIFF(9, 0x6078, FAR_CDECL, lo(at), hi(at), out);
      }
    }
    if (live_want("55f4")) {
      some_bases();
      some_race();
      my_row()[0x4c] = (uint8_t)rn(3);
      bool starbase = rn(2);
      uint32_t at = DS_D((starbase ? 0x10c : 0xbe) + 4 * rn(3)) + rn(starbase ? 10 : 16) * sizeof(struct ShipDesign);
      struct ShipDesign *d = LIN(at);
      d->slot_count = (uint8_t)rn(9);
      for (unsigned n = 0; n < d->slot_count; n++) {
        d->slots[n].category = (uint16_t)(rn(3) == 0 ? 2 : 0x800);
        d->slots[n].item = (uint8_t)(d->slots[n].category == 2 ? rn(3) == 0 ? 5 : 14 - rn(2) : rn(6));
        d->slots[n].count = (uint8_t)rn(rn(2) ? 3 : 30);
      }
      DIFF(9, 0x55f4, FAR_CDECL, lo(at), hi(at), i % 5 == 0 ? NOBODYS : DS_W(0x14c), i % 3 ? out : 0);
    }
  }
  DS_W(0x14c) = 0;
  at_work(false);
  teach(false);
}

/* ---- carrying out orders ---- */

static uint32_t g_order;
static void ORDER(uint16_t kind, uint16_t length) { DIFF(9, 0x651e, FAR_CDECL, kind, length, lo(g_order), hi(g_order)); }
static uint16_t some_thing(uint16_t *kind)
{
  *kind = (uint16_t)(rn(8) == 0 ? 8 : 1 + rn(2));
  if (*kind == 8) live_scatter_objects();
  if (*kind == 8 && DS_W(0x1892) != 0) return ((struct MapObject *)LIN(DS_D(DS_MAP_OBJECTS)))[rn(DS_W(0x1892))].id_kind;
  if (*kind == 8) *kind = 1;
  return *kind == 1 ? ((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id : some_fleet_id();
}
/* A design has 16 slots at most and one of the hulls of the game: orders with random designs can say anything. */
static void sane_designs(void)
{
  for (unsigned p = 0; p < 16; p++) {
    uint32_t ships = DS_D(0xbe + 4 * p), bases = DS_D(0x10c + 4 * p);
    for (unsigned n = 0; ships != 0 && n < 16; n++) {
      struct ShipDesign *d = (struct ShipDesign *)LIN(ships) + n;
      d->slot_count %= 17, d->hull %= 32;
    }
    for (unsigned n = 0; bases != 0 && n < 10; n++) {
      struct ShipDesign *d = (struct ShipDesign *)LIN(bases) + n;
      d->slot_count %= 17, d->hull = (uint16_t)(32 + d->hull % 5);
    }
  }
}
static void put_cargo_order(unsigned i)
{
  sane_designs();
  uint8_t *o = LIN(g_order), *amounts = o + 6;
  uint16_t from, to, order_kind = (uint16_t)(i % 3 == 2 ? 25 : 1 + i % 3);
  uint16_t a = some_thing(&from), b = some_thing(&to);
  if (from == 8) from = 2, a = some_fleet_id();
  if (rn(10) == 0) to = 4, b = NOBODYS;
  if (rn(20) == 0) b ^= 0x1ff;
  if (rn(40) == 0) a ^= 0x1ff;
  struct Fleet *f = fleet_of(DS_W(0x14c));
  if (rn(2)) from = 2, a = f->id;
  for (unsigned n = 0; n < 4; n++) f->cargo[n] = rn(300);
  *(uint16_ua *)o = a;
  *(uint16_ua *)(o + 2) = b;
  o[4] = (uint8_t)(from | to << 4);
  o[5] = (uint8_t)rn(32);
  for (unsigned n = 0; n < 5; n++) {
    int32_t amount = (int32_t)rn(rn(3) ? 60 : 250) - (rn(2) ? 125 : 30);
    if (order_kind == 1) *amounts++ = (uint8_t)amount;
    else if (order_kind == 2) *(int16_ua *)amounts = (int16_t)(amount * 3), amounts += 2;
    else *(int32_ua *)amounts = amount * (rn(4) ? 1 : 400), amounts += 4;
  }
  ORDER(order_kind, (uint16_t)(amounts - o));
}
/* Lists that the host keeps while it works out a turn: some of the entries are about the things of the order. */
static void some_landings(void)
{
  struct { uint16_ua w[4]; int32_ua colonists; } *landing = LIN(DS_D(0x988));
  uint8_t *gift = LIN(DS_D(0x98c));
  const uint8_t *o = LIN(g_order);
  DS_W(0x5a5a) = (uint16_t)rn(5);
  DS_W(0x573e) = (uint16_t)rn(5);
  for (unsigned n = 0; n < 5; n++, gift += 25) {
    landing[n].w[0] = rn(3) ? *(const uint16_ua *)o : some_fleet_id();
    landing[n].w[1] = rn(3) ? DS_W(0x14c) : (uint16_t)rn(3);
    landing[n].w[2] = rn(3) ? *(const uint16_ua *)(o + 2) : (uint16_t)rn(DS_W(DS_PLANET_COUNT));
    landing[n].w[3] = (uint16_t)rnd();
    landing[n].colonists = (int32_t)rn(200);
    memcpy(gift, o, 5);
    if (rn(4) == 0) gift[rn(5)] ^= (uint8_t)(1u << rn(8));
    for (unsigned k = 0; k < 5; k++) *(int32_ua *)(gift + 5 + 4 * k) = (int32_t)rn(60);
  }
}
static void carried_out(void)
{
  if (!live_want("651e")) return;
  LIVE_FOR(0x651e, 2, LM_PLANETS | LM_FLEETS | LM_DESIGNS) { DIFF(9, 0x651e, FAR_CDECL, LA4); }
  LIVE_FOR(0x649a, 0, 0) { DIFF(9, 0x649a, FAR_CDECL); }
  g_live_rep = 0;
  g_live_rng = 77;
  g_order = block_of(600);
  DS_D(0x988) = block_of(12000);
  DS_D(0x98c) = block_of(25000);
  DS_W(0x5a5a) = DS_W(0x573e) = 0;
  uint16_ua *o = LIN(g_order);
  for (unsigned i = 0; i < 260; i++) {
    DS_W(0x14c) = (uint16_t)rn(3);
    at_work(rn(3) != 0);
    DS_W(MESSAGES) = DS_W(0xab4) = 0;
    if (i % 2) {
      put_cargo_order(i / 2);
      some_landings();
      put_cargo_order(i / 2 + 1);
      ORDER((uint16_t)(1 + rn(2)), 20);
      continue;
    }
    struct Fleet *f = some_fleet();
    o[0] = rn(20) == 0 ? 0x7ffe : f->id;
    o[1] = (uint16_t)(rn(f->waypoint_count + 1u) | (rn(4) == 0 ? 0x8000 : 0));
    if (rn(20) == 0) o[1] = 200;
    ORDER(LOG_DELETE_WAYPOINT, 4);
    f = LIN(live_fleet(0));
    o[0] = f->id;
    o[1] = (uint16_t)(rn(12) == 0 ? NOBODYS : rn(12) == 0 ? 90 : rn(f->waypoint_count + 1u));
    for (unsigned n = 2; n < 11; n++) o[n] = (uint16_t)rnd();
    o[5] = 0xffff;
    if (f->waypoint_count < 40) ORDER(LOG_ADD_WAYPOINT, (uint16_t)(rn(2) ? 22 : 4 + rn(18)));
    if (rn(20) == 0) o[0] = 0x7ffe;
    ORDER(LOG_CHANGE_WAYPOINT, (uint16_t)(rn(2) ? 22 : 4 + rn(18)));
    if (i % 10 == 0) o[0] = 0x7ffe, ORDER(LOG_ADD_WAYPOINT, 22);
    f = some_fleet();
    o[0] = rn(20) == 0 ? 0x7ffe : f->id;
    o[1] = (uint16_t)rn(4);
    ORDER(LOG_REPEAT_ORDERS, 4);
    o[1] = (uint16_t)rn(f->waypoint_count + 1u);
    o[2] = (uint16_t)rn(11);
    ORDER(LOG_WAYPOINT_TASK, 6);
    o[1] = (uint16_t)rn(16);
    ORDER(LOG_FLEET_PLAN, 4);
    /* ships between two fleets, most of them of one player */
    f = some_fleet();
    uint16_t owner = f->owner, id = f->id;
    const struct Fleet *g = fleet_of(owner);
    uint16_t other = rn(10) == 0 ? some_fleet_id() : g->id;
    o[0] = rn(20) == 0 ? 0x7ffe : id;
    o[1] = rn(20) == 0 ? 0x7ffd : other;
    if (o[0] != o[1]) {
      uint8_t *b = LIN(g_order);
      uint16_t which = 0;
      int16_ua *counts = (int16_ua *)(b + 7);
      for (unsigned n = 0; n < 16; n++) {
        if (f->ship_count[n] == 0 && g->ship_count[n] == 0 && rn(8)) continue;
        if (rn(12) == 0) f->ship_count[n] = (uint16_t)(0x7ff0 + rn(16));
        which |= (uint16_t)(1u << n);
        *counts++ = (int16_t)(rn(3) == 0 ? -(int)f->ship_count[n] : (int)rn(9) - 4);
      }
      b[4] = 0x22;
      *(uint16_ua *)(b + 5) = which;
      DS_W(0x14c) = owner;
      ORDER(LOG_MOVE_SHIPS, (uint16_t)((uint8_t *)counts - b));
    }
    /* production: the queue of the planet changes a little or altogether */
    uint32_t at = some_queue();
    struct Planet *p = LIN(at);
    uint32_t queue = rt_call_orig(12, 0x0568, FAR_CDECL, 3, 4, 2 + rn(6), 0);
    uint32_t items = p->queue;
    unsigned count = ((struct ProdQueueHdr *)LIN(items))->count;
    if (count > ((struct ProdQueueHdr *)LIN(queue))->capacity) count = ((struct ProdQueueHdr *)LIN(queue))->capacity;
    memcpy((uint8_t *)LIN(queue) + 4, (uint8_t *)LIN(items) + 4, 4 * count);
    ((struct ProdQueueHdr *)LIN(queue))->count = (uint8_t)count;
    for (unsigned n = 0; n < count; n++)
      if (rn(2)) ((uint32_ua *)LIN(queue))[1 + n] |= rn(128) << 20;
    p->queue = rn(4) == 0 ? 0 : queue;
    DS_W(0x14c) = rn(12) == 0 ? (uint16_t)rn(3) : p->owner;
    o[0] = rn(16) == 0 ? 0x7ff : p->id;
    unsigned ordered = rn(5) == 0 ? 0 : 1 + rn(10);
    for (unsigned n = 0; n < ordered; n++)
      ((uint32_ua *)(o + 1))[n] = (rn(4) ? ((uint32_ua *)LIN(items))[1 + rn(count ? count : 1)] : (uint32_t)rn(14) << 10 | 2u << 16 | 5) | (rn(2) ? rn(128) << 20 : 0);
    ORDER(LOG_PRODUCTION, (uint16_t)(2 + 4 * ordered));
    p->queue = 0;
    *(uint32_ua *)(o + 1) = rnd();
    o[0] = rn(16) == 0 ? 0x7ff : p->id;
    ORDER(LOG_PLANET_SETTINGS, 6);
    /* a battle plan */
    DS_W(0x14c) = (uint16_t)rn(3);
    struct BattlePlan *plan = LIN(g_order);
    memset(plan, 0, 40);
    plan->owner_and_number = (uint8_t)((rn(10) ? DS_W(0x14c) : 5) | (rn(3) ? rn(DS_B(0x4a4a + DS_W(0x14c)) + 1u) : rn(16)) << 4);
    if (DS_B(0x4a4a + DS_W(0x14c)) > 12) DS_B(0x4a4a + DS_W(0x14c)) = 12;
    plan->flags = (uint8_t)(rn(8) | rnd() << 7 | (rn(8) == 0 ? 0x40 : 0));
    plan->targets = (uint8_t)(rn(10) | rn(10) << 4);
    strcpy((char *)plan->name + 1, "Plan");
    if ((plan->flags & 0x40) == 0 || (plan->owner_and_number >> 4) != 0) ORDER(LOG_BATTLE_PLAN, 10);
    o[0] = (uint16_t)((rn(8) ? rn(101) : rn(256)) | rn(rn(2) ? 6 : 16) << 8 | rn(9) << 12);
    ORDER(LOG_RESEARCH, 2);
    ORDER(LOG_PASSWORD, 4);
    ORDER(LOG_RELATIONS, 3);
    ORDER(LOG_ZIP_PRODUCTION, (uint16_t)rn(30));
    if (i % 26 == 0) ORDER((uint16_t)rn(60), 4);
    ORDER(12, 4);
    live_scatter_objects();
    if (DS_W(0x1892) != 0) o[0] = ((struct MapObject *)LIN(DS_D(DS_MAP_OBJECTS)))[rn(DS_W(0x1892))].id_kind;
    if (rn(12) == 0) o[0] = 0x1fff;
    ORDER(LOG_DETONATE, 4);
    /* names: packed, plain, none */
    static const char *const names[] = {"Santa Maria", "\x81\x82 odd \x90", "", "Colonizer"};
    unsigned n = rn(4);
    uint8_t *b = LIN(g_order);
    o[0] = rn(20) == 0 ? 0x7ffe : some_fleet_id();
    DS_W(room(RECT)) = 32;
    strcpy((char *)LINN(room(OUT)), names[n]);
    b[4] = 0;
    strcpy((char *)b + 5, names[n]);
    if (n != 2 && (uint16_t)rt_call_orig(8, 0xa57e, FAR_CDECL, 5, room(OUT), MEM_SEL_DGROUP, room(OUT) + 64, MEM_SEL_DGROUP, room(RECT)) != 0) {
      b[4] = (uint8_t)DS_W(room(RECT));
      memcpy(b + 5, LINN(room(OUT) + 64), b[4]);
    }
    if (rn(12) == 0) b[4] = 5, b[5] = 0xff;
    ORDER(LOG_FLEET_NAME, 40);
    /* designs */
    DS_W(0x14c) = (uint16_t)rn(3);
    bool starbase = rn(3) == 0;
    uint16_t number = (uint16_t)(rn(20) == 0 ? 26 + rn(6) : starbase ? 16 + rn(10) : rn(16));
    sane_designs();
    if (number >= 26) { /* no such design: the order still carries a real one */
      DS_W(room(RECT)) = room(OUT);
      (void)rt_call_orig(14, 0x342a, FAR_CDECL, 3, lo(DS_D(0xbe)), hi(DS_D(0xbe)), room(RECT));
      memcpy(o + 1, LINN(room(OUT)), 200);
    } else {
      struct ShipDesign *d = (struct ShipDesign *)LIN(DS_D((starbase ? 0x10c : 0xbe) + 4 * DS_W(0x14c))) + (starbase ? number - 16 : number);
      if (rn(2)) d->total_remaining = 0;
      uint32_t design = DS_D((starbase ? 0x10c : 0xbe) + 4 * DS_W(0x14c)) + (starbase ? number - 16u : number) * sizeof *d;
      uint8_t flags = d->flags;
      d->flags &= (uint8_t)~2;
      DS_W(room(RECT)) = room(OUT);
      (void)rt_call_orig(14, 0x342a, FAR_CDECL, 3, lo(design), hi(design), room(RECT)); /* the record as a file has it */
      memcpy(o + 1, LINN(room(OUT)), 200);
      d->flags = (uint8_t)(rn(4) == 0 ? flags ^ 2 : flags);
    }
    o[0] = (uint16_t)((rn(8) == 0 ? rn(4) : rn(4) ? 1 : 0) | (rn(12) ? DS_W(0x14c) : rn(6)) << 4 | number << 8);
    ORDER(LOG_DESIGN, 150);
    sane_designs();
    if (i % 4 == 0) {
      f = some_fleet();
      DS_W(0x14c) = f->owner;
      o[0] = rn(20) == 0 ? 0x7ffe : f->id;
      ORDER(LOG_SPLIT_FLEET, 2);
      unsigned many = 1 + rn(4);
      for (unsigned k = 1; k < many; k++) o[k] = fleet_of(f->owner)->id;
      if (many > 2 && rn(3) == 0) o[2] = 0x7ffe;
      ORDER(LOG_MERGE_FLEETS, (uint16_t)(2 * many));
    }
  }
  DS_W(0x14c) = 0;
  at_work(false);
}
static void whole_log(void)
{
  /* A log with one order of each easy kind; the callback of 9:0x8432 is the one its caller uses. */
  for (unsigned i = 0; i < 40; i++) {
    some_log();
    if (i % 4 == 3) *(uint16_ua *)LIN(DS_D(LOG)) = BLOCK_MAKE(LOG_RESEARCH, 0), DS_W(LOG_LENGTH) = (uint16_t)(DS_W(LOG_LENGTH) ? DS_W(LOG_LENGTH) : 2);
    if (live_want("649a")) DIFF(9, 0x649a, FAR_CDECL);
    if (live_want("8432")) {
      uint8_t *log = LIN(DS_D(LOG));
      uint16_t at = 0;
      for (unsigned n = 1 + rn(4); n > 0; n--) {
        *(uint16_ua *)(log + at) = BLOCK_MAKE(1 + rn(3), 11 + rn(6));
        *(uint16_ua *)(log + at + 2) = (uint16_t)rn(2);
        log[at + 6] = (uint8_t)(rn(3) ? 0x42 : 0x12);
        log[at + 7] = (uint8_t)rn(32);
        for (unsigned k = 8; k < 18; k++) log[at + k] = (uint8_t)rnd();
        at = (uint16_t)(at + 2 + BLOCK_SIZE(*(uint16_ua *)(log + at)));
      }
      DS_W(LOG_LENGTH) = at;
      DIFF(9, 0x8432, FAR_CDECL, 0x30e8, 0x50, rn(2), room(OUT), MEM_SEL_DGROUP);
      /* a function that adds all it is given to the word at room(RECT), and stops at an order of an even length */
      static uint16_t code;
      uint8_t adds[] = {0x55, 0x89, 0xe5, 0xa1, 0, 0, 0xd1, 0xc0, 0x03, 0x46, 0x06, 0xd1, 0xc0, 0x03, 0x46, 0x0a, 0xd1, 0xc0, 0x03, 0x46, 0x0c, 0xd1, 0xc0,
                        0x03, 0x46, 0x0e, 0xd1, 0xc0, 0x03, 0x46, 0x10, 0xa3, 0, 0, 0x8b, 0x46, 0x0c, 0x24, 0x01, 0xb4, 0x00, 0xc9, 0xcb};
      uint16_t sum = room(RECT);
      memcpy(adds + 4, &sum, 2), memcpy(adds + 32, &sum, 2);
      if (code == 0) code = harness_alloc_code(adds, sizeof adds);
      DIFF(9, 0x8432, FAR_CDECL, 0, code, rn(2), room(OUT), MEM_SEL_DGROUP);
    }
  }
}

/* ---- the files ---- */

/* 34:0x0800 answers DS:g_throws when that is not 0, as if a file function had thrown an error; otherwise it does its work. */
static uint16_t g_throws;
static void no_trace(uint32_t at, void *ud) { (void)at, (void)ud; }
/* Puts `mov ax, [flag]; or ax, ax; jz over; retf` before a function of segment 34. */
static void put_switch(uint16_t function, unsigned size, uint16_t flag)
{
  uint8_t code[64] = {0xa1, 0, 0, 0x09, 0xc0, 0x74, 0x01, 0xcb}, *at = LIN(MK_FP(SEG_SEL(34), function));
  memcpy(code + 1, &flag, 2);
  memcpy(code + 8, at, size);
  const uint8_t back[] = {0xea, (uint8_t)(function + size), (uint8_t)((function + size) >> 8), (uint8_t)SEG_SEL(34), (uint8_t)(SEG_SEL(34) >> 8)};
  memcpy(code + 8 + size, back, sizeof back); /* on behind the bytes that moved, when they do not return */
  uint16_t selector = harness_alloc_code(code, 8 + size + sizeof back);
  uint8_t jump[] = {0xea, 0, 0, (uint8_t)selector, (uint8_t)(selector >> 8)};
  memcpy(at, jump, sizeof jump);
  harness_trace(desc_base(selector), desc_base(selector) + 8 + size, no_trace, NULL); /* drops what is translated of an earlier block there */
  harness_trace(0, 0, NULL, NULL);
}
static void let_files_throw(void)
{
  g_throws = room(RECT) + 60;
  put_switch(0x0800, 37, g_throws);
  uint32_t base = desc_base(SEG_SEL(34));
  harness_trace(base + 0x800, base + 0x850, no_trace, NULL); /* drops the code that is already translated */
  harness_trace(0, 0, NULL, NULL);
}
static bool answer_all(void) { return answer_dialog(); }
static void put_name(const char *name) { strcpy((char *)LINN(0x5866), name); }
static void files(void)
{
  let_files_throw();
  g_answer = IDOK;
  user_wait_hook = answer_all;
  uint16_t error = room(OUT) + 100;
  for (unsigned i = 0; i < 24; i++) {
    uint16_t player = (uint16_t)(i % 3);
    DS_W(0x14c) = player;
    at_work(false);
    some_log();
    if (i % 3 == 0) DS_B(0x2585) = (uint8_t)rn(12), DS_W(0x2586) = (uint16_t)rnd();
    strcpy((char *)LINN(room(OUT)), i % 8 == 7 ? "NOWHERE\\X" : "LIVE");
    /* two messages of the player */
    uint32_t list = DS_D(0xac0);
    uint16_t count = DS_W(0xac6);
    uint32_t text = block_of(80);
    *(uint32_ua *)LIN(text) = text + 40;
    for (unsigned n = 4; n < 80; n++) if (n < 40 || n > 43) *((uint8_t *)LIN(text) + n) = (uint8_t)rnd();
    *(int16_ua *)((uint8_t *)LIN(text) + 10) = 9;
    *(int16_ua *)((uint8_t *)LIN(text) + 50) = -12;
    if (i % 2) DS_D(0xac0) = text, DS_W(0xac6) = 2;
    else DS_D(0xac0) = 0, DS_W(0xac6) = 0;
    DS_W(g_throws) = i % 12 == 11;
    if (live_want("7d1e")) DIFF(9, 0x7d1e, FAR_CDECL, room(OUT), player);
    DS_W(g_throws) = 0;
    strcpy((char *)LINN(0x5764), "LIVE");
    (void)rt_call_orig(9, 0x7d1e, FAR_CDECL, 2, 0x5764, player);
    DS_D(0xac0) = 0, DS_W(0xac6) = 0;
    char name[32];
    snprintf(name, sizeof name, "LIVE.x%u", player + 1);
    if (live_want("7c26")) {
      DS_W(error) = 0;
      DS_W(g_throws) = i % 8 == 5;
      DS_W(0x9e2) = NOBODYS;
      DIFF(9, 0x7c26, FAR_CDECL, i % 8 == 6 ? 9 : player, error);
      DS_W(g_throws) = 0;
    }
    /* a file that goes on after the messages, and one of another game */
    const uint8_t *data;
    size_t size;
    CHECK(vfs_get(name, &data, &size) == 0);
    uint8_t *copy = malloc(size + 4);
    memcpy(copy, data, size);
    if (i % 8 == 3) copy[size - 1] = 0x7c;
    if (i % 8 == 4) copy[6] ^= 1;
    copy[size] = copy[size + 1] = 0;
    CHECK(vfs_put(name, copy, size + 2) == 0);
    if (live_want("7c26")) DIFF(9, 0x7c26, FAR_CDECL, player, error);
    uint32_t keys = DS_D(0x980);
    DS_D(0x980) = i % 5 == 4 ? 0 : block_of(256);
    if (live_want("78a0")) {
      at_work(i % 2);
      put_name(i % 12 == 10 ? "LIVE.x9" : name);
      uint16_t turn = DS_W(0x82);
      if (i % 12 == 5) DS_W(0x82)++;
      if (i % 12 == 6) DS_W(0x82)--;
      if (i % 12 != 10) DIFF(9, 0x78a0, FAR_CDECL, 0x5866);
      DS_W(0x82) = turn;
      for (unsigned n = 0; n < 3; n++) {
        uint32_t resource = DS_D(0x968);
        DS_W(g_throws) = 1;
        DS_W(0x9e2) = NOBODYS;
        DS_D(0x968) = 0;
        DIFF(9, 0x78a0, FAR_CDECL, 0x5866);
        DS_W(g_throws) = 0;
        DS_D(0x968) = resource;
      }
      /* the tutorial's orders come from the program */
      if (player == 0) {
        uint32_t id = DS_D(0x70);
        DS_B(0x80) |= 8;
        at_work(true);
        for (uint16_t year = 0; year < 40; year += (uint16_t)(1 + i % 7)) {
          DS_W(0x82) = year;
          DS_D(0xac0) = 0, DS_W(0xac6) = 0;
          DIFF(9, 0x78a0, FAR_CDECL, 0x5866);
          DS_D(0x70) = DS_D(BLOCK + 4); /* the game of the tutorial, once its header was read */
          DS_D(0x968) = 0;
        }
        DS_D(0x70) = id;
        DS_W(0x82) = turn;
        DS_B(0x80) &= (uint8_t)~8;
        at_work(false);
      }
    }
    DS_D(0xac0) = list, DS_W(0xac6) = count;
    DS_D(0x980) = keys;
    free(copy);
    if (live_want("80da")) {
      DS_W(g_throws) = i % 12 == 11;
      for (unsigned p = 0; p < 3; p++) {
        struct ScoreRecord *scores;
        DS_D(0x1726 + 4 * p) = p == 1 && i % 2 ? 0 : block_of(10 * sizeof *scores);
        DS_W(0x268e + 2 * p) = (uint16_t)rn(10);
        if (DS_D(0x1726 + 4 * p) == 0) continue;
        scores = LIN(DS_D(0x1726 + 4 * p));
        for (unsigned n = 0; n < 10; n++) scores[n].id_flags = (uint16_t)p, scores[n].rank = (uint16_t)rn(200), scores[n].score = rnd();
        *((uint8_t *)LINN(0x5a64 + 6 + p * PLAYER_ROW)) |= (uint8_t)(rn(3) == 0 ? 0 : 7);
        *((uint8_t *)LINN(0x5a64 + 7 + p * PLAYER_ROW)) ^= (uint8_t)(rn(2));
      }
      uint16_t turn = DS_W(0x82);
      if (i % 3 == 0) DS_W(0x82) = (uint16_t)(100 + rn(200));
      static const uint16_t sizes[] = {0, 2, 3, 0x3ff, 0x400, 0x401, 0x7fe, 0x7ff, 0x1000};
      uint32_t notes = DS_D(0x1604);
      DS_D(0x1604) = i % 9 == 0 ? 0 : block_of(0x1000);
      if (i % 9) *(uint16_ua *)LIN(DS_D(0x1604)) = sizes[i % 9];
      if (i % 12 == 10) strcpy((char *)LINN(0x5764), "NOWHERE\\X");
      DIFF(9, 0x80da, FAR_CDECL, player);
      strcpy((char *)LINN(0x5764), "LIVE");
      DS_D(0x1604) = notes;
      DS_W(0x82) = turn;
      DS_W(g_throws) = 0;
    }
  }
  if (live_want("7eea")) {
    static const uint16_t numbers[] = {0, 1, 5, 12, 31, 32, 33, 37, 38, 60};
    for (unsigned i = 0; i < 13; i++) {
      DS_W(g_throws) = i >= 10;
      DS_W(0x9e2) = NOBODYS;
      DS_D(0x968) = 0;
      DIFF(9, 0x7eea, FAR_CDECL, numbers[i % 10]);
    }
    DS_W(g_throws) = 0;
  }
  user_wait_hook = NULL;
}

static void scenarios(void)
{
  g_pane = DS_W(0x156);
  g_dc = GetDC(g_pane);
  CHECK(g_pane != 0 && g_dc != 0);
  DS_W(0x14c) = 0;
  tiles();
  production();
  fleets();
  window_procedure();
  commands();
  numbers();
  lines();
  selection();
  clicks();
  order_log();
  whole_log();
  files();
  carried_out();
}

int main(void) { return live_main(9, targets, sizeof targets / sizeof targets[0], play, scenarios); }
