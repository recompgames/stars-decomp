/* Segment 18 (helpers of the computer players) on states of a real game: 8 players, 7 of them played by the computer, DIFF against
 * the original machine code. See live.h; no test doubles. */
#include "live.h"

static const LiveTarget targets[] = {
    {0x0000, 4}, {0x0366, 2}, {0x041e, 4}, {0x0630, 2}, {0x0750, 6}, {0x07ee, 3}, {0x0864, 3}, {0x08fe, 4}, {0x098a, 3}, {0x0c48, 3},
    {0x0d7e, 2}, {0x0dee, 3}, {0x0f1a, 0}, {0x123c, 4}, {0x12ba, 5}, {0x1434, 7}, {0x19c4, 4}, {0x23da, 11}, {0x2664, 4}, {0x2732, 4},
    {0x28fc, 5}, {0x2aa4, 0}, {0x5584, 3}, {0x573e, 4}, {0x58b0, 2}, {0x59ba, 5}, {0x5bae, 1}, {0x5d3c, 5}, {0x5e0e, 0}, {0x5e82, 7}, {0x5fe6, 2},
    {0x60b2, 0}, {0x2ba6, 1}, {0x2db2, 2}, {0x2e4e, 2}, {0x2e90, 2}, {0x2f12, 0}, {0x3558, 3}, {0x3600, 3}, {0x36aa, 1}, {0x3854, 4}, {0x3922, 4},
    {0x39f6, 4}, {0x3ad8, 4}, {0x3bb4, 3}, {0x3be2, 4}, {0x3c02, 2}, {0x3c64, 8}, {0x40ba, 0}, {0x419a, 1}, {0x41f0, 3}, {0x4418, 3}, {0x4510, 3},
    {0x457a, 3}, {0x46ce, 0}, {0x4912, 1}, {0x4bce, 4}, {0x4cf4, 3}, {0x50a0, 0}, {0x50c8, 0}, {0x50ee, 2}, {0x52b6, 3},
};

static uint16_t g_spare_segment; /* room for a longer fleet table */
static void play(void)
{
  g_spare_segment = GlobalAlloc(GMEM_FIXED | GMEM_ZEROINIT, 0x4000);
  CHECK(g_spare_segment != 0);
  live_new_game(8, 1, 1234);
  live_play_turns(8, 40);
}

static void on_flags(uint16_t bits) { DS_W(0x82) = (uint16_t)rn(200); player_row(g_current_player)->status_flags ^= (uint8_t)bits; }

/* An attack: chains of the own fleets and of the others, some of them under way to each other. */
static void set_up_attack(void)
{
  live_aim_fleets();
  uint32_t own = live_chain_fleets(true), others = rn(6) ? live_chain_fleets(false) : 0;
  g_live_args[2] = (uint16_t)own;
  g_live_args[3] = (uint16_t)(own >> 16);
  g_live_args[4] = (uint16_t)others;
  g_live_args[5] = (uint16_t)(others >> 16);
  g_live_args[6] = (uint16_t)rn(2);
  struct Fleet *f = LIN(MK_FP(g_live_args[1], g_live_args[0]));
  if (rn(2) && others != 0) {
    const struct Fleet *enemy = LIN(others);
    f->x = (uint16_t)(enemy->x + rn(500));
    f->y = (uint16_t)(enemy->y + rn(200));
  }
  if (rn(2)) f->fuel = 1000000;
  if (rn(4) == 0) f->waypoint_count = 1;
  if (rn(4) == 0)
    for (unsigned n = 0; n < g_planet_count; n++) ((struct Planet *)live_planet(n))->owner = (uint16_t)(rn(3) ? OWNER_NONE : g_current_player);
  if (rn(8) == 0)
    for (unsigned n = 0; n < g_planet_count_in_game; n++) planet_info((uint16_t)n)->fleet_bound = 1;
}

/* A freight trip: the stocks and colonists of the home planet and of the others, and what is noted about each planet. */
static void set_up_freight(void)
{
  static const uint16_t colonists[] = {200, 400, 600, 950, 1150, 1300, 1700, 3000};
  struct Planet *home = LIN(MK_FP(g_live_args[3], g_live_args[2]));
  struct Fleet *freighter = LIN(MK_FP(g_live_args[1], g_live_args[0]));
  uint32_t base = 100 + rn(2000);
  for (unsigned m = 0; m < MINERAL_COUNT; m++) home->surface_cargo[m] = base + rn(30);
  if (rn(4)) home->surface_cargo[rn(3)] = rn(2) ? base / 3 : base / 9;
  home->surface_cargo[CARGO_COLONISTS] = colonists[rn(8)];
  if (rn(3)) freighter->planet_id = home->id;
  for (unsigned n = 0; n < g_planet_count; n++) {
    struct Planet *planet = (struct Planet *)live_planet(n);
    struct PlanetInfo *info = planet_info(planet->id);
    if (rn(4) == 0) info->unowned_worth = (uint8_t)rnd();
    if (rn(4) == 0) info->own_worth = (uint8_t)rn(256);
    if (rn(4) == 0) info->foreign_worth = (uint8_t)rn(256);
    if (planet == home) continue;
    if (rn(3) == 0) planet->owner = (uint16_t)(rn(4) == 0 ? OWNER_NONE : rn(3) ? g_current_player : rn(8));
    if (rn(3) == 0) planet->surface_cargo[CARGO_COLONISTS] = rn(1200);
    if (rn(3) == 0) planet->population_estimate_maybe = (uint16_t)rn(80);
    for (unsigned m = 0; m < MINERAL_COUNT; m++)
      if (rn(2)) planet->surface_cargo[m] = rn(400);
  }
}

/* A fleet table of 45 own fleets, each at a place of its own. */
static void set_up_many_fleets(void)
{
  enum { MANY = 45, RECORDS_AT = 0x100 };
  const struct Fleet *model = LIN(live_fleet(rn(g_fleet_count)));
  for (unsigned n = 0; n < MANY; n++) {
    uint32_t at = MK_FP(g_spare_segment, (uint16_t)(RECORDS_AT + n * sizeof(struct Fleet)));
    struct Fleet *f = LIN(at);
    *f = *model;
    f->owner = g_current_player;
    f->id = (uint16_t)((f->id & 0xfe00) | n);
    f->ship_count[0] = 1;
    f->x = (uint16_t)(1000 + n);
    f->planet_id = PLANET_NONE;
    *(uint32_ua *)LIN(MK_FP(g_spare_segment, (uint16_t)(n * 4))) = at;
  }
  g_fleet_table = MK_FP(g_spare_segment, 0);
  g_fleet_count = MANY;
}

/* Any hull and battle rating for the own ship designs, and any state for the starbase designs. */
static void set_up_designs(void)
{
  uint32_t designs = DS_D((uint16_t)(DS_SHIP_DESIGNS + g_current_player * 4));
  for (unsigned n = 0; n < SHIP_DESIGNS_PER_PLAYER; n++) {
    static const uint8_t hulls[] = {0, 3, 4, 5, 6, 10, 11, 13, 14, 15, 16, 19, 24, 29, 30, 31};
    if (rn(3) == 0) continue;
    own_ship_design((uint16_t)n)->hull = hulls[rn(16)];
    if (rn(3) == 0) own_ship_design((uint16_t)n)->slots[0] = (struct DesignSlot){0x1000, 4, 9}; /* cargo pods */
    ((struct ShipDesign *)LIN(designs))[n].rating = rn(2) ? 0 : rn(3000);
  }
}
static void set_up_starbase_designs(void)
{
  for (uint16_t n = 0; n < STARBASE_DESIGNS_PER_PLAYER; n++) {
    struct ShipDesign *design = own_starbase_design(n);
    if (rn(3) == 0) design->flags ^= DESIGN_FLAG_FREE;
    if (rn(2)) design->turn_designed = (uint16_t)(g_current_turn - rn(70));
    if (rn(2)) design->total_remaining = rn(2);
  }
}
/* An own planet with a starbase of any design, rich enough to build something. */
static struct Planet *set_up_base(uint32_t planet)
{
  struct Planet *p = LIN(planet);
  p->owner = g_current_player;
  p->flags |= PLANET_FLAG_HAS_STARBASE;
  p->starbase = (p->starbase & ~15u) | rn(10);
  for (unsigned m = 0; m < MINERAL_COUNT; m++) p->surface_cargo[m] = 150 + rn(rn(2) ? 20000 : 1000);
  return p;
}
static uint32_t any_planet(void) { return MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + rn(g_planet_count) * sizeof(struct Planet))); }
static void set_player_kind(unsigned kind, unsigned level) { player_row(g_current_player)->status_flags = (uint8_t)(3 | level << 2 | kind << 5); }

static void scenarios(void)
{
  if (live_want("0000")) LIVE_FOR(0x0000, 12, LM_PLAYER | LM_DESIGNS) DIFF(18, 0x0000, FAR_CDECL, LA4);
  if (live_want("0366")) LIVE_FOR(0x0366, 6, LM_PLAYER) DIFF(18, 0x0366, FAR_CDECL, LA2);
  if (live_want("041e")) LIVE_FOR(0x041e, 12, LM_DESIGNS) DIFF(18, 0x041e, FAR_CDECL, LA4);
  if (live_want("0630")) LIVE_FOR(0x0630, 12, LM_DESIGNS) DIFF(18, 0x0630, FAR_CDECL, LA2);
  if (live_want("0750")) LIVE_FOR(0x0750, 20, LM_ARGS | LM_PLANETS | LM_FLEETS) DIFF(18, 0x0750, FAR_CDECL, LA6);
  if (live_want("07ee")) LIVE_FOR(0x0750, 20, LM_PLANETS | LM_FLEETS) {
    const struct Fleet *f = LIN(live_fleet(rn(g_fleet_count)));
    DIFF(18, 0x07ee, FAR_CDECL, f->id, f->planet_id == PLANET_NONE ? 0 : f->planet_id, rn(5) == 0 ? 0 : rn(3000));
  }
  if (live_want("0864")) LIVE_FOR(0x0864, 12, LM_PLAYER | LM_FLEETS) DIFF(18, 0x0864, FAR_CDECL, LA3);
  if (live_want("08fe")) LIVE_FOR(0x08fe, 12, LM_PLAYER | LM_FLEETS) DIFF(18, 0x08fe, FAR_CDECL, LA4);
  if (live_want("098a")) LIVE_FOR(0x098a, 12, LM_PLAYER | LM_PLANETS | LM_FLEETS | LM_TURN | LM_INFO) {
    if (live_rep % 4 == 1) on_flags(0xa0);
    if (live_rep % 4 == 2) on_flags(0x20);
    if (live_rep % 3 == 1) g_colonize_states_noted = 0;
    DIFF(18, 0x098a, FAR_CDECL, LA3);
  }
  if (live_want("0c48")) LIVE_FOR(0x0c48, 20, LM_PLAYER) {
    if (live_rep % 2) g_live_args[1] = (uint16_t)rn(60000), g_live_args[2] = 0;
    DIFF(18, 0x0c48, FAR_CDECL, LA3);
  }
  if (live_want("0d7e")) LIVE_FOR(0x0864, 12, LM_FLEETS | LM_DESIGNS) {
    own_ship_design(rn(16))->rating = rn(5) == 0 ? 0x40000000 : rn(5000);
    DIFF(18, 0x0d7e, FAR_CDECL, LA2);
  }
  if (live_want("0dee")) LIVE_FOR(0x0dee, 20, LM_PLAYER | LM_PLANETS | LM_FLEETS | LM_INFO) {
    if (live_rep % 3 == 1) g_colonize_states_noted = 0;
    DIFF(18, 0x0dee, FAR_CDECL, LA3);
  }
  if (live_want("0f1a")) LIVE_FOR(0x0f1a, 12, LM_PLAYER | LM_PLANETS) DIFF(18, 0x0f1a, FAR_CDECL);
  if (live_want("123c")) LIVE_FOR(0x0864, 12, LM_FLEETS) {
    live_scatter_objects();
    if (g_map_object_count != 0) DIFF(18, 0x123c, FAR_CDECL, LA2, (uint16_t)(g_map_objects + rn(g_map_object_count) * sizeof(struct MapObject)), g_map_objects_segment_maybe);
  }
  if (live_want("12ba")) LIVE_FOR(0x12ba, 40, LM_PLAYER | LM_FLEETS) {
    if (live_rep) {
      live_scatter_objects();
      g_live_args[3] = 0xffff;
      if (rn(2)) { /* a list of all objects, speed traps too */
        g_live_args[3] = g_map_object_count;
        g_live_args[4] = (uint16_t)(g_live_stack_block + 0x200);
        for (uint16_t i = 0; i < g_map_object_count; i++)
          DS_D((uint16_t)(g_live_args[4] + 4 * i)) = MK_FP(g_map_objects_segment_maybe, (uint16_t)(g_map_objects + i * sizeof(struct MapObject)));
      }
      if (rn(3) == 0) player_row(g_current_player)->attrs[RACE_ATTR_PRIMARY_TRAIT] = PRIMARY_TRAIT_SUPER_STEALTH;
    }
    DIFF(18, 0x12ba, FAR_CDECL, LA5);
  }
  if (live_want("1434")) LIVE_FOR(0x1434, 80, LM_PLAYER | LM_PLANETS | LM_FLEETS | LM_INFO) {
    if (live_rep) set_up_attack();
    DIFF(18, 0x1434, FAR_CDECL, LA7);
  }
  if (live_want("19c4")) LIVE_FOR(0x19c4, 120, LM_PLAYER | LM_PLANETS | LM_FLEETS | LM_INFO) {
    if (live_rep % 4 == 1) on_flags(0x20);
    if (live_rep % 4 == 2) on_flags(player_row(g_current_player)->status_flags & PLAYER_AI_KIND_MASK);
    if (live_rep % 3 == 1) live_aim_fleets();
    if (live_rep % 5 == 1) live_scatter_objects();
    if (live_rep % 2) set_up_freight();
    DIFF(18, 0x19c4, FAR_CDECL, LA4);
  }
  if (live_want("23da")) LIVE_FOR(0x23da, 30, LM_PLAYER | LM_FLEETS) {
    if (live_rep) {
      live_scatter_objects();
      g_live_args[2] = (uint16_t)rn(3);
      g_live_args[3] = (uint16_t)rn(3);
    }
    DIFF(18, 0x23da, FAR_CDECL, LA11);
  }
  if (live_want("2664")) LIVE_FOR(0x2664, 16, LM_FLEETS) {
    struct Waypoint *wanted = (struct Waypoint *)LINN(g_live_args[2]);
    const struct Fleet *fleet = LIN(MK_FP(g_live_args[1], g_live_args[0]));
    if (live_rep % 4 == 1) wanted->x = fleet->x, wanted->y = fleet->y;
    if (live_rep % 4 == 2) g_live_args[3] = 1;
    DIFF(18, 0x2664, FAR_CDECL, LA4);
  }
  if (live_want("2732")) LIVE_FOR(0x2732, 20, LM_LIST | LM_PLANETS) {
    if (live_rep % 4 == 1) g_production_list = 0;
    if (live_rep % 3 == 1) g_live_args[3] = (uint16_t)rn(3);
    DIFF(18, 0x2732, FAR_CDECL, LA4);
  }
  if (live_want("28fc")) LIVE_FOR(0x28fc, 30, LM_PLAYER) {
    if (live_rep % 5 == 1) memset(player_row(g_current_player)->tech_levels, 24 + rn(3), TECH_FIELD_COUNT);
    if (live_rep % 5 == 2) memset(player_row(g_current_player)->tech_levels, 20 + rn(3), TECH_FIELD_COUNT);
    DIFF(18, 0x28fc, FAR_CDECL, LA5);
  }
  if (live_want("2aa4")) LIVE_FOR(0x2aa4, 20, LM_PLAYER | LM_FLEETS | LM_TURN) {
    if (live_rep % 2) live_scatter_objects();
    if (live_rep % 4 == 1) live_aim_fleets();
    DIFF(18, 0x2aa4, FAR_CDECL);
  }
  if (live_want("5584")) LIVE_FOR(0x5584, 12, LM_PLAYER | LM_PLANETS | LM_LIST) DIFF(18, 0x5584, FAR_CDECL, LA3);
  if (live_want("573e")) LIVE_FOR(0x573e, 12, LM_PLAYER | LM_PLANETS | LM_LIST) DIFF(18, 0x573e, FAR_CDECL, LA4);
  if (live_want("58b0")) LIVE_FOR(0x58b0, 12, LM_PLAYER | LM_PLANETS | LM_LIST) DIFF(18, 0x58b0, FAR_CDECL, LA2);
  if (live_want("59ba")) LIVE_FOR(0x59ba, 12, LM_PLAYER | LM_PLANETS | LM_INFO | LM_TURN) DIFF(18, 0x59ba, FAR_CDECL, LA5);
  if (live_want("5bae")) LIVE_FOR(0x5bae, 12, LM_FLEETS | LM_DESIGNS) DIFF(18, 0x5bae, FAR_CDECL, LA1);
  if (live_want("5d3c")) LIVE_FOR(0x5d3c, 12, LM_FLEETS | LM_DESIGNS | LM_TURN) DIFF(18, 0x5d3c, FAR_CDECL, LA5);
  if (live_want("5e0e")) LIVE_FOR(0x5e0e, 12, 0) {
    live_scatter_objects();
    DIFF(18, 0x5e0e, FAR_CDECL);
  }
  if (live_want("5e82")) LIVE_FOR(0x5e82, 12, LM_PLAYER | LM_FLEETS) DIFF(18, 0x5e82, FAR_CDECL, LA7);
  if (live_want("5fe6")) LIVE_FOR(0x5fe6, 12, LM_PLANETS | LM_INFO) DIFF(18, 0x5fe6, FAR_CDECL, LA2);
  if (live_want("60b2")) LIVE_FOR(0x60b2, 12, LM_PLANETS) DIFF(18, 0x60b2, FAR_CDECL);
  if (live_want("2ba6")) LIVE_FOR(0x2ba6, 16, LM_PLAYER | LM_FLEETS | LM_DESIGNS | LM_TURN) DIFF(18, 0x2ba6, FAR_CDECL, LA1);
  if (live_want("2db2")) LIVE_FOR(0x2db2, 60, LM_FLEETS | LM_DESIGNS) {
    if (live_rep) set_up_designs();
    DIFF(18, 0x2db2, FAR_CDECL, LA2);
  }
  if (live_want("2e4e")) LIVE_FOR(0x2e4e, 16, LM_FLEETS | LM_DESIGNS) DIFF(18, 0x2e4e, FAR_CDECL, LA2);
  if (live_want("2e90")) LIVE_FOR(0x2e90, 40, LM_FLEETS | LM_DESIGNS) {
    if (live_rep) set_up_designs();
    DIFF(18, 0x2e90, FAR_CDECL, LA2);
  }
  if (live_want("2f12")) LIVE_FOR(0x2f12, 16, LM_PLAYER | LM_PLANETS | LM_FLEETS | LM_TURN) DIFF(18, 0x2f12, FAR_CDECL);
  if (live_want("3558")) LIVE_FOR(0x3558, 16, LM_PLAYER | LM_PLANETS) DIFF(18, 0x3558, FAR_CDECL, LA3);
  if (live_want("3600")) LIVE_FOR(0x3600, 16, LM_PLAYER | LM_PLANETS) DIFF(18, 0x3600, FAR_CDECL, LA3);
  if (live_want("36aa")) LIVE_FOR(0x36aa, 30, LM_FLEETS | LM_DESIGNS) {
    if (live_rep % 2) g_live_args[0] = (uint16_t)rnd();
    if (live_rep % 3 == 2) {
      set_up_many_fleets();
      g_live_args[0] = 1;
    }
    DIFF(18, 0x36aa, FAR_CDECL, LA1);
  }
  if (live_want("3854")) LIVE_FOR(0x3922, 6, LM_FLEETS) {
    uint32_t from = live_fleet(rn(g_fleet_count));
    DIFF(18, 0x3854, FAR_CDECL, (uint16_t)from, (uint16_t)(from >> 16), 0x3be2, SEG_SEL(18));
  }
  if (live_want("3922")) LIVE_FOR(0x3922, 16, LM_PLANETS) DIFF(18, 0x3922, FAR_CDECL, LA4);
  if (live_want("39f6")) LIVE_FOR(0x3922, 6, LM_PLANETS) {
    DIFF(18, 0x39f6, FAR_CDECL, LA2, 0x216c, SEG_SEL(17));
  }
  if (live_want("3ad8")) LIVE_FOR(0x3922, 16, LM_PLANETS) {
    uint32_t place = planet_position((uint16_t)rn(g_planet_count_in_game));
    DIFF(18, 0x3ad8, FAR_CDECL, (uint16_t)place, (uint16_t)(place >> 16), rn(300), rn(2));
  }
  if (live_want("3bb4")) LIVE_FOR(0x3bb4, 16, LM_FLEETS) {
    if (live_rep) g_live_args[2] = (uint16_t)rn(2);
    DIFF(18, 0x3bb4, FAR_CDECL, LA3);
  }
  if (live_want("3be2")) LIVE_FOR(0x3922, 6, LM_PLANETS) {
    uint32_t planet = any_planet();
    DIFF(18, 0x3be2, FAR_CDECL, LA2, (uint16_t)planet, (uint16_t)(planet >> 16));
  }
  if (live_want("3c02")) LIVE_FOR(0x3c02, 16, LM_FLEETS | LM_DESIGNS) DIFF(18, 0x3c02, FAR_CDECL, LA2);
  if (live_want("3c64")) LIVE_FOR(0x3c64, 80, LM_PLAYER | LM_PLANETS | LM_FLEETS | LM_INFO) {
    if (live_rep) {
      set_up_attack();
      g_live_args[7] = g_live_args[6];
      g_live_args[6] = (uint16_t)rn(2);
      if (rn(3)) ((struct Fleet *)LIN(MK_FP(g_live_args[1], g_live_args[0])))->ship_count[rn(16)] = 3;
      if (rn(3) == 0) live_scatter_objects();
      if (rn(3) == 0) {
        g_live_args[4] = g_live_args[5] = 0;
        g_colonize_states_noted = 1;
        for (unsigned n = 0; n < g_planet_count_in_game; n++) planet_info((uint16_t)n)->colonize_state = PLANET_COLONIZE_OWN;
      }
      if (rn(4) == 0) player_row(g_current_player)->home_planet_id = PLANET_NONE;
    }
    DIFF(18, 0x3c64, FAR_CDECL, LA8);
  }
  if (live_want("40ba")) LIVE_FOR(0x40ba, 30, LM_PLANETS | LM_FLEETS | LM_DESIGNS) {
    for (unsigned n = rn(8); live_rep && n > 0; n--) {
      struct Fleet *f = LIN(live_fleet(rn(g_fleet_count)));
      const struct Planet *p = LIN(any_planet());
      f->planet_id = p->id;
      ((struct ShipDesign *)LIN(DS_D((uint16_t)(DS_SHIP_DESIGNS + f->owner * 4))))[rn(4)].hull = (uint16_t)(15 + rn(6));
    }
    DIFF(18, 0x40ba, FAR_CDECL);
  }
  if (live_want("419a")) LIVE_FOR(0x419a, 10, LM_PLANETS | LM_INFO) {
    for (unsigned n = rn(8); live_rep && n > 0; n--) planet_info((uint16_t)rn(g_planet_count_in_game))->bombers_above = 1;
    DIFF(18, 0x419a, FAR_CDECL, LA1);
  }
  if (live_want("41f0")) LIVE_FOR(0x419a, 16, LM_PLAYER | LM_PLANETS) {
    uint32_t planet = any_planet();
    struct Planet *p = LIN(planet);
    p->owner = g_current_player;
    p->surface_cargo[CARGO_COLONISTS] = rn(5000);
    p->installations |= rn(400) << PLANET_FACTORIES_SHIFT;
    for (unsigned m = 0; m < MINERAL_COUNT; m++) p->surface_cargo[m] = rn(rn(2) ? 500 : 40);
    if (rn(3) == 0) ((uint8_t *)player_row(g_current_player))[0x0c + rn(100)] = (uint8_t)rnd();
    DIFF(18, 0x41f0, FAR_CDECL, (uint16_t)planet, (uint16_t)(planet >> 16), LA1);
  }
  if (live_want("4418")) LIVE_FOR(0x4418, 16, LM_PLANETS | LM_FLEETS) DIFF(18, 0x4418, FAR_CDECL, LA3);
  if (live_want("4510")) LIVE_FOR(0x4510, 16, LM_PLANETS | LM_FLEETS) DIFF(18, 0x4510, FAR_CDECL, LA3);
  if (live_want("457a")) LIVE_FOR(0x4510, 12, LM_PLANETS | LM_FLEETS) {
    DIFF(18, 0x457a, FAR_CDECL, LA2, rn(3) ? rn(400) : 0);
  }
  if (live_want("46ce")) LIVE_FOR(0x46ce, 24, LM_PLAYER | LM_DESIGNS | LM_TURN) {
    if (live_rep) set_up_starbase_designs();
    DIFF(18, 0x46ce, FAR_CDECL);
  }
  if (live_want("4912")) LIVE_FOR(0x4912, 24, LM_PLAYER | LM_DESIGNS | LM_TURN) {
    if (live_rep) set_up_starbase_designs();
    DIFF(18, 0x4912, FAR_CDECL, LA1);
  }
  if (live_want("4bce")) LIVE_FOR(0x4bce, 16, LM_PLAYER | LM_DESIGNS) DIFF(18, 0x4bce, FAR_CDECL, LA4);
  if (live_want("4cf4")) LIVE_FOR(0x4cf4, 60, LM_PLAYER | LM_PLANETS | LM_LIST) {
    if (live_rep) {
      struct Planet *p = set_up_base(MK_FP(g_live_args[1], g_live_args[0]));
      struct ShipDesign *base = own_starbase_design((uint16_t)(p->starbase & 15));
      set_player_kind(rn(4), 2 + rn(4));
      for (unsigned k = 0; k < 2 + rn(3); k++) base->slots[k].category = 0x200, base->slots[k].item = (uint8_t)(11 + rn(4)), base->slots[k].count = 1;
      uint32_ua *amounts = (uint32_ua *)LINN(g_live_args[2]);
      for (unsigned m = 0; m < MINERAL_COUNT; m++) amounts[m] = 1000 + rn(rn(2) ? 30000 : 3000);
      for (unsigned n = 0; n < g_planet_count; n++)
        if (rn(2)) {
          struct Planet *other = (struct Planet *)live_planet(n);
          other->turn = (uint16_t)(g_current_turn - rn(4)), other->owner = (uint16_t)rn(8);
          if (DS_D(0x10c + 4 * other->owner) == 0) other->flags &= (uint8_t)~PLANET_FLAG_HAS_STARBASE; /* that player has no starbase designs */
        }
    }
    DIFF(18, 0x4cf4, FAR_CDECL, LA3);
  }
  if (live_want("50a0")) LIVE_FOR(0x50a0, 10, LM_DESIGNS) {
    if (live_rep) set_up_starbase_designs();
    DIFF(18, 0x50a0, FAR_CDECL);
  }
  if (live_want("50c8")) LIVE_FOR(0x50c8, 10, LM_DESIGNS) {
    if (live_rep) set_up_starbase_designs();
    DIFF(18, 0x50c8, FAR_CDECL);
  }
  if (live_want("50ee")) LIVE_FOR(0x50ee, 16, LM_PLAYER | LM_PLANETS | LM_INFO | LM_TURN) DIFF(18, 0x50ee, FAR_CDECL, LA2);
  if (live_want("52b6")) LIVE_FOR(0x52b6, 60, LM_PLAYER | LM_PLANETS | LM_DESIGNS | LM_TURN | LM_LIST) {
    if (live_rep) {
      struct Planet *p = set_up_base(MK_FP(g_live_args[1], g_live_args[0]));
      set_up_starbase_designs();
      if (rn(2)) set_player_kind(rn(6), rn(5));
      if (rn(4) == 0) p->flags &= (uint8_t)~PLANET_FLAG_HAS_STARBASE;
      p->surface_cargo[CARGO_COLONISTS] = rn(12000);
      for (unsigned n = 0; DS_W(0x5392) != 0 && n < 10; n++) DS_B((uint16_t)(DS_W(0x5392) + n)) = (uint8_t)(rn(3) ? 0 : rn(4));
    }
    DIFF(18, 0x52b6, FAR_CDECL, LA3);
  }
}

int main(void) { return live_main(18, targets, sizeof targets / sizeof targets[0], play, scenarios); }
