/* Segment 11, part 1 (the scanner: its window procedure, the drawing of the star map and of the paths of the selection, the circles,
 * the ship counts and the zoom) DIFF against the original machine code. The game is started and plays some turns, so that its
 * windows, planets and fleets are there (see live.h); the states of the calls are built on them. No test doubles. */
#include "live.h"

#include "runtime/vfs.h"
#include "src/pane.h"

static const LiveTarget targets[] = {
    {0x0000, 5}, {0x0a18, 1}, {0x0ab0, 1}, {0x0b46, 2}, {0x3414, 6}, {0x3638, 2}, {0x37ba, 2}, {0x3b0c, 2},
};

static void play(void)
{
  live_new_game(3, 0, 41);
  live_play_turns(3, 14);
}

enum { RECT = 0x400, OUT = 0x440, SCRIPT = 0x480, ARRAYS = 0x600, BATCH = 0x500 };
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }

enum {
  VIEW = 0x55e, ZOOM = 0x576, ZOOM_PERCENT = 0x560, SCROLL_Y = 0x27ea, SCROLL_X = 0x27ec, OWN_FILTER = 0x54ec, CLASS_FILTER = 0x538e,
  MINE_MASK = 0x4c76, MOBJ = 0x188e, MOBJ_SEG = 0x1890, MOBJ_COUNT = 0x1892, GRAPH_SCALE = 0x4c8, ME = 0x14c, KIND = 0x4b74,
  SELECTED_ID = 0x4b78, GOTO = 0x4b70, PLACE = 0x4b7c, MODE = 0x4b80, ALLOWED = 0x4b82, THE_FLEET = 0x4b86, THE_OBJECT = 0x4b8a,
  FLEET_ID = 0x4b8c, WP_COUNT = 0x4bee, WP_LIST = 0x4bf0, THE_PLANET = 0x4c08, UI_A = 0x790, UI_D = 0x793, UI_E = 0x794,
  CMD_FLAGS = 0x795, PATHS_DONE = 0x55c, PRT = 0x4c, TECH = 0x1a, RELATIONS = 0x70, PLAYER_ROW = 0xc0, HEADER = 0x2646, MAIN = 0x2806, MAP_WINDOW = 0x150,
  BITS = 0x54f6, MAX_OBJECTS = 40
};

static uint16_t g_map, g_dc;
static uint32_t g_objects;
static uint8_t *row(unsigned player) { return LINN(DS_PLAYERS + player * PLAYER_ROW); }
static struct Fleet *fleet(unsigned n) { return LIN(live_fleet(n)); }
static struct Planet *planet(unsigned n) { return (struct Planet *)live_planet(n); }
static uint32_t place_of(unsigned id) { return DS_D(DS_PLANET_XY + 4 * id); }
static uint32_t some_place(void)
{
  if (rn(3) != 0) return place_of(rn(DS_W(0x7a)));
  if (rn(2)) return fleet(rn(DS_W(DS_FLEET_COUNT)))->xy;
  return (1000 + rn(420)) | (uint32_t)(1000 + rn(420)) << 16;
}

/* The view: what is shown, the zoom and the part of the map in the window. */
static void some_view(void)
{
  static const uint16_t modes[] = {0, 1, 2, 3, 4, 5};
  uint16_t flags = modes[rn(6)];
  for (uint16_t bit = 16; bit <= 0x2000; bit <<= 1)
    if (rn(bit == 0x100 ? 6 : 2) == 0) flags |= bit;
  DS_W(VIEW) = flags;
  DS_W(ZOOM) = (uint16_t)((int)rn(9) - 4);
  DS_W(ZOOM_PERCENT) = (uint16_t)(rn(3) == 0 ? 100 : 10 + rn(91));
  DS_W(OWN_FILTER) = (uint16_t)(rn(3) == 0 ? 0 : rnd());
  DS_W(CLASS_FILTER) = (uint16_t)(rn(3) == 0 ? 0 : rn(3) == 0 ? rnd() : rnd() & 0xff);
  DS_W(MINE_MASK) = (uint16_t)(rn(3) == 0 ? rn(16) : 15);
  static const uint16_t scales[] = {100, 1000, 5000, 20000};
  DS_W(GRAPH_SCALE) = scales[rn(4)];
  uint32_t center = some_place();
  int reach = rn(4) == 0 ? 600 : 100;
  DS_W(SCROLL_X) = (uint16_t)((int)(uint16_t)center - 1000 + 1000 - (int)rn(reach));
  DS_W(SCROLL_Y) = (uint16_t)(DS_W(0xb2) - (int)(center >> 16) - (int)rn(reach));
}

static void some_relations(void)
{
  for (unsigned n = 0; n < 3; n++) row(DS_W(ME))[RELATIONS + n] = (uint8_t)rn(3);
  row(DS_W(ME))[PRT] = (uint8_t)(rn(3) == 0 ? 6 : rn(3) == 0 ? 3 : rn(10));
  /* technology levels, so that there are penetrating planet scanners */
  for (unsigned n = 0; n < 6; n++) row(DS_W(ME))[TECH + n] = (uint8_t)rn(27);
}

static void some_planets(void)
{
  for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) {
    struct Planet *p = planet(n);
    if (rn(3) == 0) p->owner = (uint16_t)(rn(4) == 0 ? 0xffff : rn(3));
    if (rn(3) == 0) p->info_level = (uint8_t)rn(8);
    if (rn(4) == 0) p->flags = (uint8_t)((p->flags & ~2) | (rn(2) ? 2 : 0));
    if (rn(6) == 0)
      for (unsigned k = 0; k < 4; k++) p->surface_cargo[k] = rn(4) == 0 ? 0 : rnd() >> (10 + rn(20));
    if (rn(6) == 0)
      for (unsigned k = 0; k < 3; k++) ((uint8_t *)p)[9 + k] = (uint8_t)(rn(3) == 0 ? rnd() : rn(120));
    if (rn(6) == 0) p->population_estimate_maybe = (uint16_t)(rn(3) == 0 ? rnd() : rn(60));
    if (rn(8) == 0) p->starbase = (p->starbase & ~0xfu) | rn(3);
    if (rn(8) == 0) p->starbase = (p->starbase & ~0x03ff0000u) | (rn(2) ? 1 + rn(DS_W(0x7a)) : 0) << 16;
    if (rn(8) == 0) p->route_target = (uint16_t)((rn(2) ? 1 + rn(DS_W(0x7a)) : 0) | (rnd() & 0xfc00));
  }
}

static struct ShipDesign *design_of(unsigned owner, unsigned slot)
{
  uint32_t at = DS_D(DS_SHIP_DESIGNS + 4 * owner);
  return (struct ShipDesign *)LIN(MK_FP(at >> 16, (uint16_t)(at + slot * sizeof(struct ShipDesign))));
}
/* Designs of every class in all the slots that are in use. */
static void some_designs(void)
{
  for (unsigned owner = 0; owner < 3; owner++)
    for (unsigned slot = 0; slot < 16; slot++)
      if (rn(2)) design_of(owner, slot)->flags &= (uint8_t)~DESIGN_FLAG_FREE, design_of(owner, slot)->hull = (uint16_t)rn(32);
}
/* Ships only of designs that exist. */
static void tidy_ships(void)
{
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) {
    struct Fleet *f = fleet(n);
    for (unsigned k = 0; k < 16; k++)
      if (design_of(f->owner, k)->flags & DESIGN_FLAG_FREE) f->ship_count[k] = 0;
  }
}

static void some_fleets(void)
{
  some_designs();
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) {
    struct Fleet *f = fleet(n);
    if (rn(3) == 0) f->owner = (uint16_t)rn(3);
    if (rn(5) == 0) {
      unsigned id = rn(DS_W(0x7a));
      f->planet_id = (uint16_t)id;
      f->xy = place_of(id);
    } else if (rn(5) == 0) {
      f->planet_id = 0xffff;
      f->xy = some_place();
    }
    if (rn(3) == 0)
      for (unsigned k = 0; k < 16; k++) f->ship_count[k] = (uint16_t)(rn(3) ? 0 : rn(20) == 0 ? rnd() : rn(60));
    if (rn(4) == 0) f->flags = (uint8_t)(rnd() & 0x08);
    f->state_flags = rn(2) ? f->state_flags : (rnd() & 0xff) | (rnd() & 0xff) << 8 | rn(16) << 16 | rn(2) << 20;
    if (rn(8) == 0) f->state_flags = (f->state_flags & ~0xffffu) | (127u - rn(2)) | (127u - rn(2)) << 8;
    if (f->waypoints != 0 && f->waypoint_count != 0 && rn(3) == 0) {
      struct Waypoint *w = FLEET_WAYPOINT(f->waypoints, 0);
      w->flags = (uint16_t)((w->flags & ~WAYPOINT_TASK_MASK) | rn(10));
    }
  }
}

/* A table of map objects of its own: mine fields, packets and salvage, wormholes and traders, sorted by their id word. */
static void some_objects(unsigned count)
{
  uint16_t sel = (uint16_t)(g_objects >> 16);
  struct MapObject *list = LIN(g_objects);
  unsigned n = 0;
  for (unsigned kind = 0; kind < 4; kind++)
    for (unsigned owner = 0; owner < 3; owner++)
      for (unsigned k = 0; k < count && n < MAX_OBJECTS; k++) {
        struct MapObject *o = &list[n++];
        memset(o, 0, sizeof *o);
        o->id_kind = (uint16_t)(kind << 13 | owner << 9 | k);
        o->xy = some_place();
        if (kind == 0) {
          o->mine_count = rn(5) == 0 ? (int32_t)rn(100000) : (int32_t)rn(8000);
          o->mine_type = (uint8_t)rn(3);
          o->detonating = (uint8_t)(rn(4) == 0);
        } else if (kind == 1) {
          o->packet_target = (uint16_t)(rn(DS_W(0x7a)) | (rn(3) == 0 ? 0 : rn(16)) << 10);
          if (rn(6) == 0) o->xy = place_of(o->packet_target & 0x3ff);
        } else if (kind == 2) {
          o->traversed_mask = (uint16_t)rn(8);
          o->wormhole_partner = (uint16_t)(2u << 13 | rn(3) << 9 | rn(count + 1));
        } else {
          o->trader_target_x = (uint16_t)(rn(5) == 0 ? o->x : 1000 + rn(400));
          o->trader_target_y = (uint16_t)(rn(5) == 0 ? o->y : 1000 + rn(400));
          o->trader_motion = (uint16_t)rn(16);
        }
      }
  DS_W(MOBJ) = (uint16_t)g_objects;
  DS_W(MOBJ_SEG) = sel;
  DS_W(MOBJ_COUNT) = (uint16_t)n;
}


/* The game selects a planet or fleet itself: its copy, its waypoints and its pane are then in order. */
static void select_thing(uint16_t kind, uint16_t id) { (void)rt_call_orig(9, 0x2a74, FAR_CDECL, 2, kind, id); }

/* What is selected: a planet, a fleet, a map object, or a fleet of another player. */
static void some_selection(unsigned what)
{
  DS_W(MODE) = 0;
  DS_W(KIND) = 0;
  if (what % 4 == 0) {
    select_thing(1, planet(rn(DS_W(DS_PLANET_COUNT)))->id);
    struct Planet *c = (struct Planet *)LINN(THE_PLANET);
    if (rn(2)) c->flags |= 2;
    if (rn(3) != 0) c->starbase = (c->starbase & ~0x03ff0000u) | (1 + rn(DS_W(0x7a))) << 16;
    if (rn(3) != 0) c->route_target = (uint16_t)(1 + rn(DS_W(0x7a)));
    if (rn(5) == 0) c->starbase &= 0xffff, c->route_target = 0;
    DS_W(KIND) = 1;
    DS_W(SELECTED_ID) = c->id;
    DS_W(MODE) = 1;
    DS_D(PLACE) = place_of(c->id);
  } else if (what % 4 == 1) {
    struct Fleet *f = fleet(rn(DS_W(DS_FLEET_COUNT)));
    select_thing(2, f->id);
    DS_W(KIND) = 2;
    DS_W(SELECTED_ID) = f->id;
    DS_W(FLEET_ID) = f->id;
    DS_D(PLACE) = f->xy;
    DS_W(MODE) = rn(2) ? 0 : 1;
  } else if (what % 4 == 2) {
    unsigned n = rn(DS_W(MOBJ_COUNT));
    struct MapObject *o = (struct MapObject *)LIN(MK_FP(DS_W(MOBJ_SEG), (uint16_t)(DS_W(MOBJ) + n * sizeof(struct MapObject))));
    DS_W(MODE) = 8;
    DS_W(THE_OBJECT) = (uint16_t)n;
    DS_D(PLACE) = o->xy;
    if (rn(2)) DS_W(KIND) = 1;
  } else {
    unsigned n = rn(DS_W(DS_FLEET_COUNT));
    if (rn(2)) select_thing(2, fleet(n)->id);
    DS_W(MODE) = 2;
    DS_W(THE_FLEET) = (uint16_t)n;
    DS_D(PLACE) = fleet(n)->xy;
    DS_W(KIND) = rn(3) == 0 ? 0 : (uint16_t)(1 + rn(2));
  }
  DS_D(GOTO) = rn(2) ? DS_D(PLACE) : some_place();
}

/* A long route for the selected fleet, some legs flown twice. */
static void long_route(void)
{
  struct Fleet *f = fleet(rn(DS_W(DS_FLEET_COUNT)));
  select_thing(2, f->id);
  uint32_t list = DS_D(WP_LIST);
  uint16_t capacity = *(uint16_ua *)LIN(list);
  if (capacity > 20) capacity = 20;
  uint32_t places[4] = {some_place(), some_place(), some_place(), some_place()};
  for (unsigned n = 0; n < capacity; n++) *(uint32_ua *)FLEET_WAYPOINT(list, n) = places[rn(4)];
  DS_W(KIND) = 2;
  DS_W(SELECTED_ID) = DS_W(FLEET_ID) = f->id;
  DS_W(WP_COUNT) = (uint16_t)(capacity ? 1 + rn(capacity) : 0);
}

static void zoom(void)
{
  static const uint16_t lengths[] = {0, 1, 2, 3, 7, 400, 1000, 8191, 8192, 10923, 16384, 20000, 32767, 0x8000, 0xc000, 0xfff9, 0xffff};
  for (int z = -5; z <= 5; z++) {
    DS_W(ZOOM) = (uint16_t)z;
    for (unsigned i = 0; i < sizeof lengths / sizeof lengths[0]; i++) {
      if (live_want("0a18")) DIFF(11, 0x0a18, FAR_CDECL, lengths[i]);
      if (live_want("0ab0")) DIFF(11, 0x0ab0, FAR_CDECL, lengths[i]);
    }
  }
}

static uint16_t lo(uint32_t at) { return (uint16_t)at; }
static uint16_t hi(uint32_t at) { return (uint16_t)(at >> 16); }

static void counts(void)
{
  uint16_t memory = CreateCompatibleDC(g_dc);
  for (unsigned i = 0; i < 260; i++) {
    some_view();
    DS_W(ME) = (uint16_t)rn(3);
    if (i % 3 == 0) some_fleets();
    if (i % 4 == 0) DS_W(VIEW) |= 0x800, DS_W(VIEW) &= ~0x100;
    uint32_t at = live_fleet(rn(DS_W(DS_FLEET_COUNT)));
    tidy_ships();
    if (live_want("3638")) DIFF(11, 0x3638, FAR_CDECL, lo(at), hi(at));
    if (live_want("3414")) {
      /* a ring of up to three fleets, sometimes with many ships */
      struct Fleet *f[3];
      uint32_t ring[3], saved[3];
      unsigned size = 1 + rn(3);
      for (unsigned k = 0; k < size; k++) {
        ring[k] = live_fleet((rn(DS_W(DS_FLEET_COUNT) / 3) * 3 + k) % DS_W(DS_FLEET_COUNT));
        f[k] = LIN(ring[k]);
        saved[k] = f[k]->next;
        if (rn(3) == 0) f[k]->ship_count[rn(16)] = (uint16_t)(rn(2) ? rn(12) : 90 + rn(200));
        if (rn(2)) f[k]->owner = (uint16_t)rn(3);
      }
      for (unsigned k = 0; k < size; k++) f[k]->next = ring[(k + 1) % size];
      tidy_ships();
      DIFF(11, 0x3414, FAR_CDECL, lo(ring[0]), hi(ring[0]), (uint16_t)rn(300), (uint16_t)rn(300), g_dc, memory);
      for (unsigned k = 0; k < size; k++) f[k]->next = saved[k];
    }
  }
  DeleteDC(memory);
  DS_W(ME) = 0;
}

/* A DIFF leaves the state as it was: the original then runs once more, so that the batch fills up. */
static void add_circle(uint16_t box)
{
  DIFF(11, 0x37ba, FAR_CDECL, room(BATCH), box);
  (void)rt_call_orig(11, 0x37ba, FAR_CDECL, 2, room(BATCH), box);
}

static void circles(void)
{
  if (!live_want("37ba")) return;
  struct Batch { uint16_ua x, y, radius, count, room, dc; RectUA clip; uint16_ua covers, two_pass; } *b = (struct Batch *)LINN(room(BATCH));
  RectUA *box = (RectUA *)LINN(room(RECT));
  for (unsigned i = 0; i < 60; i++) {
    *b = (struct Batch){room(ARRAYS), room(ARRAYS + 0x40), room(ARRAYS + 0x80), 0, (uint16_t)(1 + rn(12)), g_dc,
                        {(int16_t)rn(50), (int16_t)rn(50), (int16_t)(100 + rn(300)), (int16_t)(100 + rn(300))}, 0, (uint16_t)rn(2)};
    int16_t x = (int16_t)rn(200), y = (int16_t)rn(200), r = (int16_t)rn(40);
    for (unsigned n = 0; n < 30; n++) {
      unsigned how = rn(10);
      if (how > 5) x = (int16_t)((int)rn(400) - 50), y = (int16_t)((int)rn(400) - 50), r = (int16_t)rn(60);
      if (how == 1 || how == 2) x = (int16_t)(x + (int)rn(7) - 3), r = (int16_t)(r + (int)rn(17) - 8);
      if (how == 3) r = (int16_t)(r + 30);
      if (how == 4) r = (int16_t)(rn(2) ? 0 : 600);
      *box = (RectUA){(int16_t)(x - r), (int16_t)(y - r), (int16_t)(x + r), (int16_t)(y + r)};
      if (n % 11 == 10) box->left = 900, box->right = 940;
      add_circle(room(RECT));
      if (rn(9) == 0) add_circle(0);
    }
    add_circle(0);
  }
}

static void paths(void)
{
  if (!live_want("3b0c")) return;
  for (unsigned i = 0; i < 260; i++) {
    some_view();
    DS_W(ME) = 0;
    if (i % 5 == 0) some_objects(1 + i % 3);
    if (i % 7 == 0) some_fleets();
    some_selection(i);
    if (i % 4 == 1 && i % 3 != 0) long_route();
    uint16_t show = (uint16_t)(i % 6 != 5);
    DS_W(PATHS_DONE) = (uint16_t)(i % 13 == 12 ? show : !show);
    DS_B(UI_E) = (uint8_t)(i % 29 == 28);
    DIFF(11, 0x3b0c, FAR_CDECL, i % 3 == 0 ? 0 : g_dc, show);
    DS_B(UI_E) = 0;
  }
}

static void some_rect(unsigned i)
{
  RectUA *box = (RectUA *)LINN(room(RECT));
  GetClientRect(g_map, MK_FP(MEM_SEL_DGROUP, room(RECT)));
  if (i % 3 == 0) return;
  int16_t left = (int16_t)rn(box->right), top = (int16_t)rn(box->bottom);
  *box = (RectUA){left, top, (int16_t)(left + 1 + rn(i % 3 == 1 ? 200 : 500)), (int16_t)(top + 1 + rn(i % 3 == 1 ? 200 : 400))};
}

static void drawing(void)
{
  if (!live_want("0b46")) return;
  for (unsigned i = 0; i < 600; i++) {
    DS_W(ME) = 0;
    if (i % 4 == 0) some_objects(1 + i % 3);
    if (i % 3 == 0) some_planets();
    if (i % 3 == 1) some_fleets();
    if (i % 5 == 0) some_relations();
    tidy_ships();
    some_view();
    some_selection(i);
    uint16_t objects = DS_W(MOBJ_COUNT);
    if (i % 17 == 16) DS_W(MOBJ_COUNT) = 0;
    DS_B(CMD_FLAGS) = (uint8_t)(i % 11 == 10 ? 4 : 0);
    DS_W(BITS) = (uint16_t)(i % 2 ? 4 : 16);
    if (i % 20 == 19) DS_W(0x5750) = 0, DS_W(0x5740) = 0;
    DS_B(UI_A) = (uint8_t)(i % 41 == 40 ? 2 : 0);
    some_rect(i);
    /* a fleet without ships, which has no ring of fleets at its place: not with the ship counts on */
    struct Fleet *gone = i % 4 == 2 ? fleet(rn(DS_W(DS_FLEET_COUNT))) : NULL;
    if (gone) DS_W(VIEW) &= (uint16_t)~0x1000, gone->flags |= 4;
    /* bit 2 of the command line flags: the rings of fleets are taken as they are */
    if (DS_B(CMD_FLAGS) != 0) (void)rt_call_orig(7, 0x11d0, FAR_CDECL, 1, 0);
    DIFF(11, 0x0b46, FAR_CDECL, g_dc, room(RECT));
    if (gone) gone->flags &= (uint8_t)~4;
    DS_W(MOBJ_COUNT) = objects;
  }
  DS_B(UI_A) = 0;
  DS_B(CMD_FLAGS) = 0;
}

/* The keys a modal loop (the popup menu, a drag) takes, kept in the arena so that both runs of a DIFF see the same. */
static bool key_hook(void)
{
  uint16_ua *s = (uint16_ua *)LINN(room(SCRIPT));
  if (s[0] >= s[1]) return false;
  uint16_t key = s[2 + s[0]];
  uint32_t t = GetTickCount();
  s[0]++;
  if (key == 0xffff) {
    rt_input_mouse(s[2 + s[0]], s[3 + s[0]], 0, t);
    s[0] += 2;
    return true;
  }
  rt_input_key((uint8_t)key, 1, 1, t);
  rt_input_key((uint8_t)key, 1, 0, t + 1);
  return true;
}
static void script(unsigned downs, bool choose)
{
  uint16_ua *s = (uint16_ua *)LINN(room(SCRIPT));
  unsigned n = 0;
  s[0] = 0;
  if (choose) {
    for (unsigned k = 0; k < downs && k < 20; k++) s[2 + n++] = VK_DOWN;
    s[2 + n++] = VK_RETURN;
  }
  for (unsigned k = 0; k < 3; k++) s[2 + n++] = VK_ESCAPE;
  for (unsigned k = 0; k < 4; k++) s[2 + n++] = VK_SHIFT;
  s[1] = (uint16_t)n;
}

static void WND(uint16_t message, uint16_t wParam, uint16_t high, uint16_t low)
{
  DIFF(11, 0x0000, FAR_PASCAL, g_map, message, wParam, high, low);
}

/* The window position of a place of the map. */
static POINT16 on_screen(uint32_t at)
{
  *(uint32_ua *)LINN(room(OUT)) = at;
  (void)rt_call_orig(11, 0x5270, FAR_CDECL, 1, room(OUT));
  return *(POINT16 *)LINN(room(OUT));
}

static void click(unsigned i)
{
  static const uint16_t messages[] = {WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, WM_RBUTTONDOWN, WM_MBUTTONDOWN};
  static const uint16_t keys[] = {0, 0, 0, MK_SHIFT, MK_CONTROL, MK_SHIFT | MK_CONTROL};
  uint16_t msg = messages[rn(4)], held = keys[rn(6)];
  /* aim at a planet, a fleet or a map object and put it into the middle of the view */
  uint32_t target = some_place();
  if (rn(4) == 0) target = ((struct MapObject *)LIN(g_objects))[rn(DS_W(MOBJ_COUNT))].xy;
  RectUA *client = (RectUA *)LINN(room(RECT));
  GetClientRect(g_map, MK_FP(MEM_SEL_DGROUP, room(RECT)));
  DS_W(SCROLL_X) = (uint16_t)((uint16_t)target - 1000 + 1000 - 100);
  DS_W(SCROLL_Y) = (uint16_t)(DS_W(0xb2) - (int)(target >> 16) - 100);
  POINT16 at = on_screen(target);
  if (rn(4) == 0) at.x = (int16_t)(at.x + (int)rn(31) - 15), at.y = (int16_t)(at.y + (int)rn(31) - 15);
  if (rn(8) == 0) at.x = (int16_t)rn(client->right), at.y = (int16_t)rn(client->bottom);
  if (i % 7 == 6) at.x = (int16_t)rn(client->right), at.y = (int16_t)(client->bottom - (int)rn(DS_W(HEADER)));
  if (i % 3 == 0) DS_D(PLACE) = target;
  if (i % 6 == 0) DS_D(GOTO) = target;
  /* the loops that follow the mouse (measuring, dragging a waypoint) end with the release of the button */
  POINT16 to = at;
  if (rn(2)) to.x = (int16_t)(to.x + (int)rn(81) - 40), to.y = (int16_t)(to.y + (int)rn(81) - 40);
  uint32_t there = (uint16_t)to.x | (uint32_t)(uint16_t)to.y << 16;
  bool moves = rn(2);
  uint16_t release = msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK ? WM_LBUTTONUP : WM_RBUTTONUP;
  uint32_t message = MK_FP(MEM_SEL_DGROUP, room(OUT));
  /* The screen is not put back between the two runs of a DIFF, and the pop-up menu keeps the pixels under it in memory: the original
   * first does the right click twice, so that the screen already shows what the click leaves there. */
  for (unsigned run = msg == WM_RBUTTONDOWN ? 0 : 2; run < 3; run++) {
    if (moves) PostMessage(g_map, WM_MOUSEMOVE, 0, there);
    PostMessage(g_map, release, 0, there);
    if (run < 2)
      (void)rt_call_orig(11, 0x0000, FAR_PASCAL, 5, g_map, msg, held, (uint16_t)at.y, (uint16_t)at.x);
    else
      WND(msg, held, (uint16_t)at.y, (uint16_t)at.x);
    for (unsigned n = 0; n < 50 && PeekMessage(message, 0, WM_MOUSEMOVE, WM_MBUTTONDBLCLK, PM_REMOVE); n++) continue;
  }
}

/* 'v' waits 150 ticks between its two crosses, and the clock of the tests stands still: put the tick count just before it wraps,
 * where the wait is over at once. The clock has whole seconds, so this solves 1000 * n = -k - now (mod 2^32) for a small k. */
static void clock_before_wrap(void)
{
  int year, month, day, hour, minute, second;
  rt_clock_get(&year, &month, &day, &hour, &minute, &second);
  uint32_t now = GetTickCount(), k = 1;
  while ((0u - k - now) % 8 != 0) k++;
  uint32_t inverse = 125;
  for (unsigned i = 0; i < 5; i++) inverse *= 2 - 125 * inverse;
  uint32_t n = ((0u - k - now) / 8 * inverse) & 0x1fffffffu;
  rt_clock_set(year, month, day + (int)(n / 86400), hour + (int)(n % 86400 / 3600), minute + (int)(n % 3600 / 60), second + (int)(n % 60));
  CHECK(GetTickCount() > 0xffffff00u);
}

static void window_procedure(void)
{
  if (!live_want("0000")) return;
  WND(WM_CREATE, 0, 0, 0);
  WND(WM_SIZE, 0, 200, 300);
  WND(0x222, 1, 0, 0);
  WND(0x222, 0, 0, 0);
  WND(WM_TIMER, 0, 0, 0);
  WND(WM_KEYDOWN, VK_LEFT, 0, 0);
  WND(WM_ERASEBKGND, g_dc, 0, 0);
  for (unsigned i = 0; i < 30; i++) {
    some_view();
    some_selection(i);
    tidy_ships();
    (void)rt_call_orig(7, 0x11d0, FAR_CDECL, 1, 0); /* the status line walks the rings of fleets */
    InvalidateRect(g_map, 0, 1);
    DS_B(UI_E) = (uint8_t)(i % 13 == 12);
    WND(WM_PAINT, 0, 0, 0);
    DS_B(UI_E) = 0;
  }
  static const uint16_t chars[] = {'v', 'V', '-', '+', 'z', '-', '+'};
  int year, month, day, hour, minute, second;
  rt_clock_get(&year, &month, &day, &hour, &minute, &second);
  clock_before_wrap();
  for (unsigned i = 0; i < 28; i++) {
    DS_W(ZOOM) = (uint16_t)((int)rn(9) - 4);
    if (i % 7 == 5) DS_W(ZOOM) = (uint16_t)-4;
    if (i % 7 == 6) DS_W(ZOOM) = 4;
    some_selection(i);
    WND(WM_CHAR, chars[i % 7], 0, 0);
  }
  rt_clock_set(year, month, day, hour, minute, second);
  for (unsigned i = 0; i < 90; i++) {
    static const uint16_t codes[] = {SB_LINEUP, SB_LINEDOWN, SB_PAGEUP, SB_PAGEDOWN, SB_THUMBPOSITION, SB_THUMBTRACK, SB_ENDSCROLL};
    DS_W(ZOOM) = (uint16_t)((int)rn(9) - 4);
    DS_W(SCROLL_X) = (uint16_t)(900 + rn(200));
    DS_W(SCROLL_Y) = (uint16_t)(900 + rn(200));
    WND(i % 2 ? WM_HSCROLL : WM_VSCROLL, codes[i / 2 % 7], 0, (uint16_t)(i % 5 == 0 ? DS_W(i % 2 ? SCROLL_X : SCROLL_Y) : 800 + rn(500)));
  }
  /* the cursor: over the map, over the status line, outside */
  for (unsigned i = 0; i < 120; i++) {
    some_view();
    some_selection(i % 4 == 2 ? 0 : i);
    if (i % 4 == 1) long_route();
    DS_B(UI_D) = (uint8_t)(rn(5) == 0 ? 1 : rn(6) == 0 ? 32 : 0);
    RectUA *client = (RectUA *)LINN(room(RECT));
    GetClientRect(g_map, MK_FP(MEM_SEL_DGROUP, room(RECT)));
    POINT16 at = {(int16_t)rn(client->right), (int16_t)rn(client->bottom + 40)};
    if (i % 4 == 1 && DS_W(WP_COUNT) != 0) {
      uint32_t w = *(uint32_ua *)FLEET_WAYPOINT(DS_D(WP_LIST), rn(DS_W(WP_COUNT)));
      DS_W(SCROLL_X) = (uint16_t)((uint16_t)w - 100);
      DS_W(SCROLL_Y) = (uint16_t)(DS_W(0xb2) - (int)(w >> 16) - 100);
      at = on_screen(w);
    }
    if (i % 9 == 8) at.x = (int16_t)(client->right + 40);
    *(POINT16 *)LINN(room(OUT)) = at;
    ClientToScreen(g_map, MK_FP(MEM_SEL_DGROUP, room(OUT)));
    at = *(POINT16 *)LINN(room(OUT));
    rt_input_mouse(at.x, at.y, 0, i);
    if (i % 5 == 3) rt_input_key(VK_SHIFT, 1, 1, i);
    if (i % 7 == 3) rt_input_key(VK_CONTROL, 1, 1, i);
    WND(WM_SETCURSOR, g_map, 1, 1);
    if (i % 5 == 3) rt_input_key(VK_SHIFT, 1, 0, i);
    if (i % 7 == 3) rt_input_key(VK_CONTROL, 1, 0, i);
  }
  user_wait_hook = key_hook;
  for (unsigned i = 0; i < 260; i++) {
    DS_W(ME) = 0;
    some_objects(1 + i % 2);
    if (i % 4 == 0) some_fleets();
    tidy_ships();
    DS_W(VIEW) = (uint16_t)(rn(5) | (rn(8) == 0 ? 16 : 0) | (rn(2) ? 128 : 0));
    DS_W(ZOOM) = (uint16_t)((int)rn(5) - 1);
    DS_W(ALLOWED) = (uint16_t)rn(4);
    DS_B(UI_D) = (uint8_t)(rn(8) == 0 ? 1 : rn(8) == 0 ? 32 : 0);
    (void)rt_call_orig(7, 0x11d0, FAR_CDECL, 1, 0);
    some_selection(rn(4));
    script(rn(8), rn(4) != 0);
    click(i);
    DS_B(UI_D) = 0;
    DS_B(0x791) = 0;
  }
  user_wait_hook = NULL;
}

static void scenarios(void)
{
  g_map = DS_W(MAP_WINDOW);
  g_dc = GetDC(g_map);
  CHECK(g_map != 0 && g_dc != 0);
  DS_W(ME) = 0;
  uint16_t block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, MAX_OBJECTS * sizeof(struct MapObject));
  g_objects = GlobalLock(block);
  CHECK(g_objects != 0);
  zoom();
  counts();
  circles();
  some_objects(3);
  paths();
  drawing();
  window_procedure();
}

int main(void) { return live_main(11, targets, sizeof targets / sizeof targets[0], play, scenarios); }
