/* Segment 23 (what a year does to the planets: production, landings, gifts, repairs, terraforming, growth, comets) DIFF against the original machine code.
 * The states are those of a real game (see live.h), changed at random: races, production queues, stocks, landings and gifts. No test doubles. */
#include "live.h"

static const LiveTarget targets[] = {{0x0000, 0}, {0x0756, 9}, {0x0e68, 6}, {0x1bc6, 5}, {0x1c1a, 0}, {0x1c2c, 0}, {0x1e82, 0}, {0x28de, 0},
                                     {0x2ba4, 0}, {0x2dc0, 0}, {0x2fda, 6}, {0x3086, 0}, {0x31da, 0}, {0x3360, 0}, {0x33aa, 0}, {0x36d6, 2}, {0x3784, 0},
                                     {0x3898, 0}, {0x3932, 0}, {0x3b78, 0}, {0x40f4, 0}, {0x4166, 3}, {0x42a0, 0}, {0x4592, 0}, {0x45c4, 0}, {0x4aa4, 0}, {0x4c50, 1}, {0x523e, 4}};
enum { PLAYERS = 8, TURNS = 16, ALTERNATE_REALITY = 8, CLASS_ITEM = 1, CLASS_SHIP = 2 };

static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }
static void play(void)
{
  live_new_game(PLAYERS, 0, 4711);
  live_play_turns(PLAYERS, TURNS);
}

/* ---- the state ---- */
static uint16_t planets(void) { return DS_W(DS_PLANET_COUNT); }
static uint32_t planet_far(unsigned n) { return MK_FP(DS_W(DS_PLANET_PTR + 2), (uint16_t)(DS_W(DS_PLANET_PTR) + n * sizeof(struct Planet))); }
static struct Planet *planet(unsigned n) { return (struct Planet *)live_planet(n); }
static struct Player *row(unsigned n) { return (struct Player *)LINN((uint16_t)(DS_PLAYERS + n * sizeof(struct Player))); }
/* A planet that some player owns. */
static unsigned colony(void)
{
  for (unsigned tries = 0; tries < 10000; tries++) {
    unsigned n = rn(planets());
    if (planet(n)->owner != OWNER_NONE) return n;
  }
  CHECK(false);
  return 0;
}

/* Nobody has the trait 'Bleeding Edge Technology' (bit 12): for a planetary scanner 10:0x7a92 then decides from a local that it never set, where a
 * return address can be left, and return addresses are not mirrored (docs/CONVENTIONS.md rule d). */
static void stir_races(void)
{
  for (unsigned p = 0; p < PLAYERS; p++) {
    if (rn(2)) row(p)->attrs[PLAYER_ATTR_RACE] = (int8_t)rn(10);
    if (rn(2)) row(p)->trait_bits = rnd() & 0x2fff;
    row(p)->trait_bits &= ~0x1000u;
    row(p)->turn_flags = (uint16_t)(rn(4) == 0 ? 4 : 0);
    row(p)->research_percent = (int8_t)rn(101);
    for (unsigned o = 0; o < PLAYERS; o++) row(p)->relations[o] = (uint8_t)rn(3);
    for (unsigned k = 0; k < 6; k++)
      if (rn(2)) row(p)->tech_levels[k] = (int8_t)rn(27);
  }
}
static uint32_t some_entry(void)
{
  static const uint8_t auto_items[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 13, 14, 15, 16, 17, 18, 22, 26, 27};
  uint16_t quantity = (uint16_t)(rn(6) == 0 ? 0 : rn(3) == 0 ? rn(1021) : 1 + rn(6));
  uint32_t percent = rn(3) == 0 ? rn(100) : 0;
  if (rn(3) == 0) return prod_entry((uint16_t)rn(rn(3) ? 16 : 26), (uint16_t)(quantity > 50 ? 50 : quantity), CLASS_SHIP) | percent << 20;
  return prod_entry(rn(3) ? auto_items[rn(sizeof auto_items)] : (uint16_t)rn(7), quantity, CLASS_ITEM) | percent << 20;
}
static void new_queue(unsigned n, unsigned entries, unsigned spare)
{
  uint32_t queue = rt_call_orig(12, 0x0568, FAR_CDECL, 3, 4, entries + spare, 0);
  CHECK(queue != 0);
  for (unsigned k = 0; k < entries; k++) PROD_QUEUE_ENTRY(queue, k) = some_entry();
  FAR_AT(struct ProdQueueHdr, queue)->count = (uint8_t)entries;
  planet(n)->queue = queue;
}
static void stir_planet(unsigned n)
{
  struct Planet *p = planet(n);
  for (unsigned k = 0; k < 4; k++)
    if (rn(3)) p->surface_cargo[k] = rn(4) == 0 ? 0 : rn(3) ? rn(3000) : rn(40000);
  if (p->owner == OWNER_NONE) p->surface_cargo[3] = 0;
  if (p->owner != OWNER_NONE && rn(3)) new_queue(n, rn(5) == 0 ? 0 : 1 + rn(5), rn(2) ? 0 : 3);
  if (rn(2)) p->installations = (rnd() & 0xff) | rn(200) << 8 | rn(200) << 20;
  if (rn(2)) p->installations_2 = (p->installations_2 & 0xff7ff000) | rn(rn(2) ? 101 : 5);
  if (rn(4) == 0) p->installations_2 |= 1u << 23;
  if (rn(2)) p->installations_2 = (p->installations_2 & ~0x1f000u) | (rn(2) ? 0x1f000u : rn(9) << 12);
  if (rn(2)) p->route_target = (uint16_t)rn(planets() + 1u);
  if (rn(2)) p->driver_target = (uint16_t)((p->driver_target & 0xfc00) | rn(planets() + 1u));
  if (rn(4) == 0) p->driver_target = (uint16_t)((p->driver_target & 0xc3ff) | rn(16) << 10);
  if (rn(6) == 0) p->driver_target ^= 0x4000;
  for (unsigned k = 0; k < 3; k++)
    if (rn(4) == 0) p->env_current[k] = (uint8_t)(1 + rn(99));
}
static void stir(void)
{
  uint16_ua *scrap = LIN(DS_D(0x984));
  stir_races();
  for (unsigned n = 0; n < planets(); n++) {
    stir_planet(n);
    scrap[planet(n)->id] = (uint16_t)(rn(3) ? 0 : rn(400));
  }
  if (rn(4) == 0) DS_B(0x80) ^= 0x80;
  if (rn(5) == 0) DS_W(0x82) = (uint16_t)rn(60);
}

/* ---- production ---- */
static void a_year(void)
{
  if (!live_want("0000")) return;
  LIVE_FOR(0x0000, 14, 0) {
    if (live_rep) stir();
    /* 23:0x3086 reads a local that is not set before the first colony with people is counted, so the first owned planet has some. */
    unsigned first = 0;
    while (planet(first)->owner == OWNER_NONE) first++;
    if (planet(first)->surface_cargo[3] == 0) planet(first)->surface_cargo[3] = 500;
    DIFF(23, 0x0000, FAR_CDECL);
  }
}

/* A stock and an entry in near buffers, on a random colony. */
enum { STOCK = 0x100, REST = 0x120, OUTCOME = 0x130, ENTRY = 0x140 };
static void set_stock(void)
{
  unsigned scale = rn(3) == 0 ? 30 : rn(2) ? 500 : 20000;
  for (unsigned k = 0; k < 4; k++) DS_D(room((uint16_t)(STOCK + 4 * k))) = rn(5) == 0 ? 0 : rn(k == 3 ? 3 * scale : scale);
}
static void one_entry(void)
{
  if (!live_want("0756")) return;
  LIVE_FOR(0x0756, 0, 0) DIFF(23, 0x0756, FAR_CDECL, LA9);
  LIVE_FOR(0x0000, 160, 0) {
    stir_races();
    unsigned n = colony();
    uint32_t at = planet_far(n), entry = MK_FP(MEM_SEL_DGROUP, room(ENTRY));
    stir_planet(n);
    set_stock();
    DS_D(room(REST)) = 0;
    DS_D(room(ENTRY)) = some_entry();
    if (rn(4) == 0) DS_B(0x790) ^= 2;
    DIFF(23, 0x0756, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16), (uint16_t)entry, (uint16_t)(entry >> 16), rn(8) ? room(REST) : 0, room(STOCK), rn(2),
         rn(8) ? room(OUTCOME) : 0, rn(5) == 0);
  }
}
/* A packet that waits at the planet, so that the next one can join it. */
static void place_packet(unsigned n)
{
  if (g_map_object_count == 0) return;
  struct MapObject *o = LIN(MK_FP(g_map_objects_segment_maybe, (uint16_t)(g_map_objects + rn(g_map_object_count) * sizeof *o)));
  const struct Planet *p = planet(n);
  uint16_t target = p->driver_target & 0x3ff;
  o->owner_kind_bits = (uint8_t)(MAPOBJ_KIND_PACKET | p->owner << 1);
  o->xy = planet_position(p->id);
  o->packet_target = (uint16_t)((p->driver_target & 0x3c00) | (target ? target - 1 : 0));
  o->packet_size = (uint16_t)(rn(4) == 0 ? rnd() : rn(4) << 14 | rn(1000));
  for (unsigned k = 0; k < 3; k++) o->minerals[k] = (int16_t)rn(rn(2) ? 0x7ff9 : 500);
}
static void deliveries(void)
{
  if (!live_want("0e68")) return;
  LIVE_FOR(0x0e68, 0, 0) DIFF(23, 0x0e68, FAR_CDECL, LA6);
  LIVE_FOR(0x0000, 260, 0) {
    stir_races();
    unsigned n = colony(), item = live_rep % 3 ? rn(28) : 13 + rn(5);
    bool ships = rn(3) == 0;
    uint16_t count = (uint16_t)(rn(3) ? 1 + rn(4) : rn(400));
    uint32_t at = planet_far(n);
    struct Planet *p = planet(n);
    stir_planet(n);
    if (ships && rn(2)) count = 1;
    if (ships && rn(3)) {
      item = rn(3) ? rn(16) : 16 + rn(10);
      p->flags |= (uint8_t)(rn(4) ? 2 : 0);
    } else if (item == 6 || (item >= 14 && item <= 17)) {
      /* the best driver there is, in most cases */
      for (unsigned tries = 0; tries < 200 && (p->flags & 2) == 0; tries++) p = planet(n = colony());
      at = planet_far(n);
      if (rn(4) && (p->driver_target & 0x3ff) == 0) p->driver_target |= 1;
      if (rn(2)) place_packet(n);
    }
    if (ships) {
      for (unsigned d = 0; d < 26; d++) {
        uint32_t table = DS_D((uint16_t)((d < 16 ? 0xbe : 0x10c) + 4 * p->owner));
        if (table != 0 && rn(8) == 0) FAR_REC(struct ShipDesign, FP_SEG(table), FP_OFF(table) + (d < 16 ? d : d - 16) * sizeof(struct ShipDesign))->flags ^= 2;
      }
      if (rn(2)) row(p->owner)->fleet_and_sb_counts = (uint16_t)((row(p->owner)->fleet_and_sb_counts & 0xf000) | 0x200);
      for (unsigned f = 0; f < DS_W(DS_FLEET_COUNT); f++) {
        if (live_fleet(f) == 0) continue;
        struct Fleet *fleet = LIN(live_fleet(f));
        if (rn(4) == 0 && fleet->owner == p->owner && fleet->waypoints != 0) {
          uint32_t place = planet_position(p->id);
          FLEET_WAYPOINT(fleet->waypoints, 0)->x = (uint16_t)place;
          FLEET_WAYPOINT(fleet->waypoints, 0)->y = (uint16_t)(place >> 16);
        }
        unsigned d = rn(16);
        if (item < 16 && rn(2)) d = item;
        fleet->damage[d] = (uint16_t)(fleet->ship_count[d] ? rn(101) | rn(500) << 7 : 0);
      }
    }
    DIFF(23, 0x0e68, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16), ships ? 2 : 1, item, count, room(STOCK));
  }
}
static void small_ones(void)
{
  if (live_want("1bc6")) LIVE_FOR(0x1bc6, 4, LM_FLEETS) DIFF(23, 0x1bc6, FAR_CDECL, LA5);
  if (live_want("3360")) LIVE_FOR(0x3360, 6, LM_ALL) {
    if (live_rep > 2) stir();
    DIFF(23, 0x3360, FAR_CDECL);
  }
  if (live_want("36d6")) LIVE_FOR(0x0000, 30, 0) {
    unsigned n = colony();
    if (rn(6) == 0) planet(n)->queue = 0;
    else new_queue(n, rn(6), rn(3));
    DIFF(23, 0x36d6, FAR_CDECL, (uint16_t)planet_far(n), (uint16_t)(planet_far(n) >> 16));
  }
}

/* ---- landings and gifts ---- */
static void add_a_landing(void)
{
  if (!live_want("2fda")) return;
  LIVE_FOR(0x0000, 20, 0) {
    struct Landing *list = LIN(DS_D(0x988));
    unsigned at = rn(DS_W(DS_FLEET_COUNT));
    while (live_fleet(at) == 0) at = rn(DS_W(DS_FLEET_COUNT));
    uint32_t fleet = live_fleet(at), place = planet_far(rn(planets())), colonists = rn(6) == 0 ? 0u - rn(3) : 1 + rn(100000);
    DS_W(0x5a5a) = (uint16_t)rn(5);
    for (unsigned k = 0; k < 5; k++) list[k] = (struct Landing){(uint16_t)rn(500), (uint16_t)rn(PLAYERS), (uint16_t)rn(planets()), (uint16_t)rn(2), (int32_t)rn(3000)};
    if (rn(2)) list[1].fleet = ((struct Fleet *)LIN(fleet))->id, list[1].planet = ((struct Planet *)LIN(place))->id;
    if (rn(5) == 0) DS_W(0x5a5a) = 1000;
    if (DS_W(0x5a5a) == 1000)
      for (unsigned k = 5; k < 1000; k++) list[k].planet = 0xffff;
    DIFF(23, 0x2fda, FAR_CDECL, (uint16_t)fleet, (uint16_t)(fleet >> 16), (uint16_t)place, (uint16_t)(place >> 16), (uint16_t)colonists, (uint16_t)(colonists >> 16));
  }
}
static void landings(void)
{
  if (!live_want("1e82")) return;
  LIVE_FOR(0x1e82, 26, 0) {
    if (live_rep) {
      struct Landing *list = LIN(DS_D(0x988));
      stir_races();
      unsigned count = 1 + rn(12), spots = 1 + rn(4), places[4];
      for (unsigned k = 0; k < 4; k++) {
        places[k] = rn(2) ? colony() : rn(planets());
        struct Planet *p = planet(places[k]);
        if (rn(3)) p->flags &= (uint8_t)~2;
        if (p->owner != OWNER_NONE && rn(2)) p->surface_cargo[3] = rn(3000);
        p->installations_2 = (p->installations_2 & ~0x400fffu) | rn(2) << 22 | (rn(2) ? rn(101) : 0);
      }
      if (rn(3) == 0) DS_B(0x80) ^= 0x80;
      for (unsigned p = 0; p < PLAYERS; p++) {
        uint8_t *zip = row(p)->zip_production;
        zip[0] = (uint8_t)rn(2);
        zip[1] = (uint8_t)rn(8);
        for (unsigned k = 0; k < 8; k++) ((uint16_ua *)(zip + 2))[k] = (uint16_t)(rn(7) | rn(1020) << 6);
      }
      DS_W(0x5a5a) = (uint16_t)count;
      for (unsigned k = 0; k < count; k++) {
        struct Landing *l = &list[k];
        const struct Planet *p = planet(places[rn(spots)]);
        l->fleet = (uint16_t)k;
        l->owner = (uint16_t)rn(rn(2) ? 3 : PLAYERS);
        l->planet = rn(15) == 0 ? 0xffff : p->id;
        l->flags = rn(5) != 0;
        l->colonists = rn(12) == 0 ? 0 : (int32_t)(rn(4) == 0 ? 1 + rn(9) : rn(3) == 0 ? 1000 : 1 + rn(6000));
        if (l->owner == p->owner) l->owner = (uint16_t)((l->owner + 1) % PLAYERS);
      }
    }
    DIFF(23, 0x1e82, FAR_CDECL);
  }
}
static void gifts(void)
{
  if (!live_want("1c2c")) return;
  LIVE_FOR(0x1c2c, 14, LM_FLEETS) {
    if (live_rep) {
      struct ForeignTransfer *list = LIN(DS_D(0x98c));
      DS_W(0x573e) = (uint16_t)(1 + rn(6));
      for (unsigned k = 0; k < DS_W(0x573e); k++) {
        const struct Fleet *from = NULL, *to = NULL;
        while (from == NULL || to == NULL) {
          uint32_t a = live_fleet(rn(DS_W(DS_FLEET_COUNT))), b = live_fleet(rn(DS_W(DS_FLEET_COUNT)));
          if (a != 0 && b != 0) from = LIN(a), to = LIN(b);
        }
        bool planet_from = rn(3) == 0, planet_to = rn(3) == 0;
        list[k].from = planet_from ? planet(colony())->id : from->id;
        list[k].to = planet_to ? planet(colony())->id : rn(12) == 0 ? 0x1fe : to->id;
        list[k].kinds = (uint8_t)((planet_from ? 1 : 2) | (planet_to ? 1 : 2) << 4);
        for (unsigned c = 0; c < 5; c++) list[k].amount[c] = rn(3) == 0 ? 0 : (int32_t)rn(rn(2) ? 60 : 5000);
      }
    }
    DIFF(23, 0x1c2c, FAR_CDECL);
  }
}

/* ---- repairs, terraforming, growth, events ---- */
static void stir_fleets(void)
{
  for (unsigned f = 0; f < DS_W(DS_FLEET_COUNT); f++) {
    if (live_fleet(f) == 0) continue;
    struct Fleet *fleet = LIN(live_fleet(f));
    fleet->flags = (uint8_t)((fleet->flags & ~0x64) | (rn(4) ? 0x20 : 0) | (rn(8) ? 0 : 0x40) | (rn(12) ? 0 : 4));
    for (unsigned d = 0; d < 16; d++) fleet->damage[d] = (uint16_t)(fleet->ship_count[d] && rn(2) ? 1 + rn(100) + (rn(500) << 7) : 0);
    if (rn(3)) fleet->planet_id = rn(6) == 0 ? 0xffff : planet(colony())->id;
    if (fleet->planet_id != 0xffff) fleet->xy = planet_position(fleet->planet_id);
  }
  for (unsigned p = 0; p < PLAYERS; p++)
    if (DS_D((uint16_t)(0xbe + 4 * p)) != 0)
      for (unsigned d = 0; d < 16; d++)
        if (rn(4) == 0) FAR_REC(struct ShipDesign, FP_SEG(DS_D((uint16_t)(0xbe + 4 * p))), DS_W((uint16_t)(0xbe + 4 * p)) + d * sizeof(struct ShipDesign))->hull = (uint16_t)(rn(3) ? 25 + rn(2) : rn(32));
}
static void repairs(void)
{
  if (!live_want("28de")) return;
  LIVE_FOR(0x28de, 12, 0) {
    if (live_rep) {
      stir_races();
      stir_fleets();
      for (unsigned p = 0; p < PLAYERS; p++)
        if (DS_D((uint16_t)(0x10c + 4 * p)) != 0) FAR_AT(struct ShipDesign, DS_D((uint16_t)(0x10c + 4 * p)))->hull = (uint16_t)(32 + rn(5));
      for (unsigned n = 0; n < planets(); n++)
        if (planet(n)->flags & 2) planet(n)->starbase = (planet(n)->starbase & 0xffff000f) | rn(200) << 4 | (rn(5) ? 0 : 0x40000000);
    }
    DIFF(23, 0x28de, FAR_CDECL);
  }
}
static void terraforming(void)
{
  enum { MINING_ROBOTS = 0x80, ORBITAL_ADJUSTER = 7 };
  if (live_want("2ba4")) LIVE_FOR(0x2ba4, 24, 0) {
    if (live_rep) {
      stir();
      for (unsigned p = 0; p < PLAYERS; p++)
        if (rn(2)) row(p)->attrs[PLAYER_ATTR_RACE] = 3;
      for (unsigned n = 0; n < planets(); n++)
        if (planet(n)->owner != OWNER_NONE && rn(2)) planet(n)->surface_cargo[3] = 1 + rn(1100), planet(n)->env_original[rn(3)] = (uint8_t)(1 + rn(99));
      if (rn(5) == 0)
        for (unsigned p = 0; p < PLAYERS; p++) row(p)->attrs[PLAYER_ATTR_RACE] = 1;
    }
    DIFF(23, 0x2ba4, FAR_CDECL);
  }
  if (live_want("2dc0")) LIVE_FOR(0x2dc0, 14, 0) {
    if (live_rep) {
      stir_races();
      stir_fleets();
      for (unsigned p = 0; p < PLAYERS; p++)
        for (unsigned d = 0; d < 16 && DS_D((uint16_t)(0xbe + 4 * p)) != 0; d++) {
          struct ShipDesign *design = FAR_REC(struct ShipDesign, FP_SEG(DS_D((uint16_t)(0xbe + 4 * p))), DS_W((uint16_t)(0xbe + 4 * p)) + d * sizeof *design);
          if (rn(2)) continue;
          design->slots[1].category = MINING_ROBOTS;
          design->slots[1].item = ORBITAL_ADJUSTER;
          design->slots[1].count = (uint8_t)(1 + rn(3));
          if (design->slot_count < 2) design->slot_count = 2;
        }
      for (unsigned n = 0; n < planets(); n++) {
        if (rn(2)) planet(n)->flags &= (uint8_t)~2;
        for (unsigned k = 0; k < 3; k++) planet(n)->env_current[k] = (uint8_t)(1 + rn(99));
      }
    }
    DIFF(23, 0x2dc0, FAR_CDECL);
  }
}
static void colonies(void)
{
  if (live_want("3086")) LIVE_FOR(0x3086, 10, 0) {
    if (live_rep) stir();
    if (live_rep)
      for (unsigned n = 0; n < planets(); n++)
        if (planet(n)->owner != OWNER_NONE && rn(3) == 0) planet(n)->surface_cargo[3] = rn(2) ? rn(3) : 50000;
    DIFF(23, 0x3086, FAR_CDECL);
  }
  if (live_want("31da")) LIVE_FOR(0x31da, 10, 0) {
    if (live_rep) stir();
    if (live_rep)
      for (unsigned n = 0; n < planets(); n++)
        if (planet(n)->owner != OWNER_NONE && rn(3) == 0) planet(n)->surface_cargo[3] = rn(2) ? 1 + rn(8) : 50000;
    DIFF(23, 0x31da, FAR_CDECL);
  }
}
/* The random generator is set so that the first number of 0 to limit - 1 is 0. */
static void lucky(uint16_t limit)
{
  uint32_t a, b;
  do {
    DS_D(0x151e) = a = 1 + rn(2000000000);
    DS_D(0x1522) = b = 1 + rn(2000000000);
  } while ((uint16_t)rt_call_orig(8, 0x8730, FAR_CDECL, 1, limit) != 0);
  DS_D(0x151e) = a;
  DS_D(0x1522) = b;
}
static void events(void)
{
  if (live_want("1c1a")) LIVE_FOR(0x1c1a, 6, 0) DIFF(23, 0x1c1a, FAR_CDECL);
  if (live_want("33aa")) LIVE_FOR(0x33aa, 60, 0) {
    if (live_rep) {
      if (live_rep % 6 == 0) stir();
      DS_W(0x82) = (uint16_t)(rn(4) == 0 ? rn(30) : 20 + rn(200));
      for (unsigned n = 0; n < planets(); n++)
        if (planet(n)->owner == OWNER_NONE && rn(3) == 0) planet(n)->owner = (uint16_t)rn(PLAYERS), planet(n)->surface_cargo[3] = 40 + rn(5000);
      lucky(20);
    }
    DIFF(23, 0x33aa, FAR_CDECL);
  }
}

static void more_events(void)
{
  if (live_want("3784")) LIVE_FOR(0x3784, 60, 0) {
    if (live_rep) {
      if (live_rep % 6 == 0) stir();
      DS_W(0x82) = (uint16_t)rn(rn(2) ? 40 : 200);
      for (unsigned n = 0; n < planets(); n++) {
        if (planet(n)->owner == OWNER_NONE && rn(2)) planet(n)->owner = (uint16_t)rn(PLAYERS), planet(n)->surface_cargo[3] = rn(100);
        for (unsigned k = 0; k < 3; k++) planet(n)->env_current[k] = (uint8_t)(1 + rn(rn(2) ? 99 : 5)), planet(n)->env_original[k] = (uint8_t)(rn(2) ? 99 : 1 + rn(99));
      }
      lucky(20);
    }
    DIFF(23, 0x3784, FAR_CDECL);
  }
  if (live_want("3898")) LIVE_FOR(0x3898, 40, 0) {
    if (live_rep) {
      DS_W(0x74) = (uint16_t)rn(5);
      DS_W(0x82) = (uint16_t)rn(30);
      for (unsigned n = 0; n < planets(); n++) {
        if (rn(2)) planet(n)->owner = (uint16_t)rn(PLAYERS);
        for (unsigned k = 0; k < 3; k++) planet(n)->mineral_concentration_maybe[k] = (uint8_t)(rn(3) ? rn(200) : 178 + rn(4));
      }
      lucky((uint16_t)(15 - DS_W(0x74)));
    }
    DIFF(23, 0x3898, FAR_CDECL);
  }
  if (live_want("3932")) LIVE_FOR(0x3932, 220, 0) {
    if (live_rep) {
      static const uint16_t years[] = {71, 133, 49, 177, 171, 233};
      DS_W(0x74) = (uint16_t)rn(5);
      DS_W(0x82) = (uint16_t)(rn(3) == 0 ? years[rn(6)] : 38 + rn(rn(2) ? 150 : 300));
      const uint16_t turn = DS_W(0x82);
      lucky(turn % 100 == 71 ? 2 : turn % 100 == 33 ? 3 : (turn & 127) == 49 ? 4 : 7);
    }
    DIFF(23, 0x3932, FAR_CDECL);
  }
}

/* ---- scores and victory ---- */
static void lose_everything(unsigned p)
{
  for (unsigned n = 0; n < planets(); n++)
    if (planet(n)->owner == p) planet(n)->owner = OWNER_NONE, planet(n)->surface_cargo[3] = 0;
  for (unsigned f = 0; f < DS_W(DS_FLEET_COUNT); f++)
    if (live_fleet(f) != 0 && ((struct Fleet *)LIN(live_fleet(f)))->owner == p) ((struct Fleet *)LIN(live_fleet(f)))->flags |= 4;
}
static void scores(void)
{
  if (!live_want("3b78")) return;
  LIVE_FOR(0x3b78, 90, 0) {
    if (live_rep) {
      struct GameHeader *game = LINN(DS_GAME_HEADER);
      static const uint8_t most[] = {16, 18, 4, 19, 28, 49, 29, 87, 7, 47};
      for (unsigned c = 0; c < 10; c++) game->victory_conditions[c] = (uint8_t)((rn(3) ? 0x80 : 0) | (rn(2) ? rn(3) : rn(most[c] + 1u)));
      if (rn(4) == 0) game->victory_conditions[0] = 0x80;
      game->turn = (uint16_t)rn(200);
      if (rn(3) == 0) game->player_count = (uint16_t)(1 + rn(PLAYERS));
      if (rn(3)) DS_B(0x792) ^= 1;
      if (rn(2)) stir_races();
      const unsigned scheme = rn(5), alive = rn(PLAYERS);
      for (unsigned p = 0; p < PLAYERS; p++) {
        if (rn(6) == 0) row(p)->turn_flags |= 1;
        if (scheme == 0 ? p != alive : rn(6) == 0) lose_everything(p);
        if (scheme == 1) memcpy(row(p)->tech_levels, row(0)->tech_levels, 6), lose_everything(p);
      }
      if (scheme == 0 && rn(4)) row(alive)->turn_flags &= (uint16_t)~1;
      for (unsigned n = 0; n < planets(); n++)
        if (rn(3) && scheme == 2) planet(n)->owner = (uint16_t)alive, planet(n)->surface_cargo[3] = rn(400000);
      /* a leader with the best technology and with capital ships */
      if (scheme == 2) memset(row(alive)->tech_levels, 26, 6);
      for (unsigned d = 0; d < 16 && scheme == 2 && DS_D((uint16_t)(0xbe + 4 * alive)) != 0; d++) {
        uint32_t table = DS_D((uint16_t)(0xbe + 4 * alive));
        struct ShipDesign *design = FAR_REC(struct ShipDesign, FP_SEG(table), FP_OFF(table) + d * sizeof *design);
        for (unsigned k = 1; k < 4; k++) design->slots[k] = (struct DesignSlot){0x10, 23, 8};
        if (design->slot_count < 4) design->slot_count = 4;
      }
      for (unsigned f = 0; f < DS_W(DS_FLEET_COUNT) && rn(3); f++)
        if (live_fleet(f) != 0) ((struct Fleet *)LIN(live_fleet(f)))->ship_count[rn(16)] = (uint16_t)rn(rn(2) ? 40 : 30000);
    }
    DIFF(23, 0x3b78, FAR_CDECL);
  }
}
static void backups(void)
{
  if (!live_want("40f4")) return;
  LIVE_FOR(0x0000, 8, 0) {
    DS_W(0x9aa) = (uint16_t)(live_rep & 1 ? 1 : 2 + rn(998));
    if (live_rep & 2) DS_W(0x82) = (uint16_t)rn(2000);
    DIFF(23, 0x40f4, FAR_CDECL);
  }
}

/* ---- packets, salvage, minefields ---- */
static struct MapObject *object(uint32_t at) { return LIN(at); }
static uint32_t new_object(unsigned player, unsigned kind) { return rt_call_orig(33, 0x0000, FAR_CDECL, 2, player, kind); }
static uint32_t some_fleet(void)
{
  for (;;) {
    uint32_t at = live_fleet(rn(DS_W(DS_FLEET_COUNT)));
    if (at != 0) return at;
  }
}
static void fill_packet(struct MapObject *o, bool salvage)
{
  const unsigned scale = rn(3) == 0 ? 12 : rn(2) ? 400 : 30000;
  o->xy = planet_position(planet(rn(planets()))->id);
  o->packet_target = (uint16_t)(rn(1024) | (salvage ? 0 : (1 + rn(15)) << 10) | (rn(3) ? 0 : 0x4000));
  o->packet_size = (uint16_t)rnd();
  for (unsigned k = 0; k < 3; k++) o->minerals[k] = (int16_t)(rn(3) == 0 ? 0 : rn(scale));
}
/* Many minefields around fleets and planets; packets and salvage. */
static void lay_objects(void)
{
  for (unsigned k = 0; k < 24; k++) {
    uint32_t at = new_object(rn(PLAYERS), rn(3) ? 0 : 1);
    CHECK(at != 0);
    struct MapObject *o = object(at);
    if ((o->owner_kind_bits & 0xe0) == 0x20) {
      fill_packet(o, rn(2));
      continue;
    }
    o->xy = rn(2) ? ((struct Fleet *)LIN(some_fleet()))->xy : planet_position(planet(colony())->id);
    const unsigned aside = rn(3) ? 30 : 1;
    o->x = (uint16_t)(o->x + rn(aside));
    o->y = (uint16_t)(o->y - rn(aside));
    o->mine_count = (int32_t)(rn(4) == 0 ? 1 + rn(12) : rn(2) ? 1 + rn(900) : 1 + rn(20000));
    o->mine_type = (uint8_t)rn(3);
    o->seen_by_mask = (uint16_t)rnd();
  }
}
static void objects(void)
{
  if (live_want("4166")) LIVE_FOR(0x0000, 80, 0) {
    stir_races();
    if (rn(2)) row(3)->attrs[PLAYER_ATTR_RACE] = 6;
    uint32_t at = new_object(3, 1);
    fill_packet(object(at), false);
    if (live_rep % 10 == 0) memset(object(at)->minerals, 0, 6), object(at)->packet_size |= 0x4000;
    DIFF(23, 0x4166, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16), rn(3) ? 100 : rn(101));
  }
  if (live_want("42a0")) LIVE_FOR(0x42a0, 40, 0) {
    if (live_rep) {
      stir_races();
      if (rn(2)) row(rn(PLAYERS))->attrs[PLAYER_ATTR_RACE] = 5;
      lay_objects();
      for (unsigned k = 0; k < g_map_object_count; k++) {
        struct MapObject *o = object(MK_FP(g_map_objects_segment_maybe, (uint16_t)(g_map_objects + k * sizeof *o)));
        if ((o->owner_kind_bits & 0xe0) == 0) o->detonating = (uint8_t)(rn(3) == 0);
      }
      for (unsigned f = 0; f < DS_W(DS_FLEET_COUNT); f++)
        if (live_fleet(f) != 0 && rn(4) == 0) ((struct Fleet *)LIN(live_fleet(f)))->flags ^= (uint8_t)(rn(4) ? 0x10 : 4);
    }
    DIFF(23, 0x42a0, FAR_CDECL);
  }
  if (live_want("4592")) LIVE_FOR(0x4592, 6, 0) {
    if (live_rep) lay_objects();
    if (live_rep == 3) g_map_object_count = 0;
    DIFF(23, 0x4592, FAR_CDECL);
  }
  if (live_want("45c4")) LIVE_FOR(0x45c4, 40, 0) {
    if (live_rep) {
      stir_races();
      lay_objects();
      for (unsigned f = 0; f < DS_W(DS_FLEET_COUNT); f++)
        if (live_fleet(f) != 0 && rn(10) == 0) ((struct Fleet *)LIN(live_fleet(f)))->flags ^= 4;
      for (unsigned p = 0; p < PLAYERS; p++)
        for (unsigned d = 0; d < 26; d++) {
          uint32_t table = DS_D((uint16_t)((d < 16 ? 0xbe : 0x10c) + 4 * p));
          if (table == 0 || rn(3)) continue;
          struct ShipDesign *design = FAR_REC(struct ShipDesign, FP_SEG(table), FP_OFF(table) + (d < 16 ? d : d - 16) * sizeof *design);
          design->slots[1] = (struct DesignSlot){0x10, (uint8_t)rn(24), (uint8_t)(1 + rn(3))};
          if (design->slot_count < 2) design->slot_count = 2;
        }
    }
    DIFF(23, 0x45c4, FAR_CDECL);
  }
}

/* ---- colonists on board, research ---- */
static void breeding(void)
{
  if (!live_want("4aa4")) return;
  LIVE_FOR(0x4aa4, 24, 0) {
    if (live_rep) {
      stir_races();
      for (unsigned p = 0; p < PLAYERS; p++) {
        row(p)->attrs[PLAYER_ATTR_RACE] = (int8_t)(live_rep == 1 ? 0 : rn(3) ? 4 : 2);
        row(p)->growth_rate = (int8_t)(1 + rn(20));
      }
      for (unsigned f = 0; f < DS_W(DS_FLEET_COUNT); f++) {
        if (live_fleet(f) == 0) continue;
        struct Fleet *fleet = LIN(live_fleet(f));
        fleet->cargo[3] = rn(4) == 0 ? 0 : rn(3) ? rn(12) : rn(3000);
        if (rn(10) == 0) fleet->flags ^= 4;
        if (rn(2)) fleet->planet_id = rn(6) == 0 ? 0xffff : planet(colony())->id;
      }
      for (unsigned n = 0; n < planets(); n++)
        if (rn(2)) planet(n)->owner = (uint16_t)rn(PLAYERS);
    }
    DIFF(23, 0x4aa4, FAR_CDECL);
  }
}
static void research(void)
{
  if (live_want("4c50")) LIVE_FOR(0x4c50, 70, 0) {
    uint16_t with_income = LA(0);
    if (live_rep) {
      stir_races();
      const unsigned scale = rn(3) == 0 ? 100 : rn(2) ? 3000 : 40000;
      for (unsigned p = 0; p < PLAYERS; p++) {
        struct Player *who = row(p);
        if (rn(3) == 0) who->trait_bits ^= 1u << 4;
        if (rn(3) == 0) who->attrs[PLAYER_ATTR_RACE] = 1;
        who->turn_flags = (uint16_t)(rn(3) ? 0 : 1u << rn(3));
        who->research_fields = (uint8_t)(rn(8) << 4 | rn(6));
        who->research_last_year_maybe = rn(6) == 0 ? 0 : rn(scale);
        for (unsigned k = 0; k < 6; k++) {
          who->tech_progress[k] = rn(3) ? rn(scale) : 0;
          who->tech_levels[k] = (int8_t)(rn(5) == 0 ? 23 + rn(4) : rn(4) == 0 ? 8 + rn(4) : rn(27));
        }
      }
      if (rn(3) == 0) DS_B(0x80) ^= 2;
      with_income = rn(5) != 0;
      if (rn(12) == 0)
        for (unsigned p = 0; p < PLAYERS; p++) row(p)->turn_flags |= (uint16_t)(p != 2);
    }
    DIFF(23, 0x4c50, FAR_CDECL, with_income);
  }
  if (live_want("523e")) LIVE_FOR(0x0000, 40, 0) {
    stir_races();
    unsigned n = colony();
    for (unsigned k = 0; k < 3; k++) planet(n)->env_current[k] = (uint8_t)(1 + rn(99));
    DIFF(23, 0x523e, FAR_CDECL, (uint16_t)planet_far(n), (uint16_t)(planet_far(n) >> 16), rn(PLAYERS), rn(2));
  }
}

static void scenarios(void)
{
  a_year();
  one_entry();
  deliveries();
  small_ones();
  add_a_landing();
  landings();
  gifts();
  repairs();
  terraforming();
  colonies();
  events();
  more_events();
  scores();
  backups();
  objects();
  breeding();
  research();
}

int main(void) { return live_main(23, targets, sizeof targets / sizeof targets[0], play, scenarios); }
