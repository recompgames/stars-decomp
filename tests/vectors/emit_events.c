/* Steps of a turn for ports (docs/REIMPLEMENTATION.md section 7, level 2): packets, wormholes, traders, random events, landings, repair, terraforming
 * and scores, played by the original code in random situations of a real game. Public: this file holds no game bytes; what it writes is local only.
 *
 *   build/emit_events DIR [name ...]        VECTOR_CASES=n changes the number of cases (300)
 *
 * The names are those of `kinds` below. A file DIR/<name>.bin holds cases, each a uint32 with its length and then:
 *   turn, universe size, argument (uint16), landings: number (uint16) and records (struct Landing), the 10 bytes of the conditions of victory,
 *   the score records of the players, state, waypoints; after the step: state, waypoints, messages, the score records, game over (uint16)
 * state is that of emit_battle.c, waypoints and messages are those of emit_moves.c. */
#define EMIT_WITHOUT_MAIN
#include "tests/vectors/emit_moves.c"

enum { MOST_LANDINGS = 40, HAS_ARTIFACT = 1 << 22, NO_REPAIR = 0x4000, IS_COMPUTER = 2 };
static uint32_t g_drops, g_score_block, g_kept_fleets[2048];

static struct ShipDesign *a_design(unsigned player, bool starbase, unsigned n) { return LIN(design_address(player, starbase, n)); }
static struct MapObject *object_row(unsigned n) { return (struct MapObject *)LIN(MK_FP(g_map_objects_segment, g_map_objects)) + n; }
static uint8_t *conditions(void) { return ((struct GameHeader *)LINN(DS_GAME_HEADER))->victory_conditions; }
static struct Fleet *some_fleet(void) { return fleet_row(rn(g_fleet_count)); }
static void trait_of_some(int8_t trait)
{
  for (uint16_t p = 0; p < PLAYERS; p++)
    if (rn(2)) player_row(p)->attrs[RACE_ATTR_PRIMARY_TRAIT] = trait;
}

/* ---- situations ---- */

static void some_queue(struct Planet *p)
{
  if (p->queue == 0) {
    if (rn(3)) return;
    p->queue = ORIG(12, 0x0568, 4, 6, HEAP_LISTS);
    FAR_AT(struct ListHeader, p->queue)->count = (uint8_t)(1 + rn(5));
  }
  for (uint16_t k = 0; k < FAR_AT(struct ListHeader, p->queue)->count; k++)
    PROD_QUEUE_ENTRY(p->queue, k) = (1 + rn(200)) | rn(rn(2) ? 7 : 26) << 10 | (rn(4) ? 1u : 2u) << 17 | rn(100) << 20;
}
static void situation(unsigned i)
{
  moving_situation(i, false);
  g_current_turn = (uint16_t)rn(rn(2) ? 60 : 400);
  g_universe_size_index = (uint16_t)rn(5);
  g_landing_count = 0;
  for (uint16_t n = 0; n < PLAYERS; n++) {
    struct Player *p = player_row(n);
    for (unsigned k = 0; k < 3; k++) p->env_center[k] = (int8_t)(p->env_low[k] < 0 ? -1 : (p->env_low[k] + p->env_high[k]) / 2);
    p->growth_rate = (uint8_t)(1 + rn(20));
    p->zip_production[0] = (uint8_t)rn(2);
    p->zip_production[1] = (uint8_t)(rn(4) ? rn(13) : 0);
    for (unsigned k = 0; k < 12; k++) *(uint16_ua *)&p->zip_production[2 + 2 * k] = (uint16_t)(rn(7) | (1 + rn(1000)) << 6);
  }
  for (unsigned n = 0; n < planets(); n++) {
    struct Planet *p = planet_row(n);
    some_queue(p);
    p->installations_2 = rn(2) ? p->installations_2 | HAS_ARTIFACT : p->installations_2 & ~(uint32_t)HAS_ARTIFACT;
    p->driver_target = (uint16_t)(rn(4) ? 0 : NO_REPAIR);
    for (unsigned k = 0; k < 3; k++) p->mineral_concentration[k] = (uint8_t)(1 + rn(200));
  }
}
static void no_objects(unsigned i, uint16_t *argument)
{
  (void)i, (void)argument;
  if (rn(4)) g_map_object_count = 0;
}

static void some_drivers(void)
{
  for (unsigned p = 0; p < PLAYERS; p++)
    for (unsigned n = 0; n < BASE_DESIGNS && design_address(p, true, 0) != 0; n++)
      if (rn(4)) a_design(p, true, n)->slots[0] = (struct DesignSlot){512, (uint8_t)(7 + rn(9)), (uint8_t)(1 + rn(2))}, a_design(p, true, n)->slots[1 + rn(6)] = a_design(p, true, n)->slots[0];
}
static void some_packets(void)
{
  some_drivers();
  trait_of_some(PRIMARY_TRAIT_PACKET_PHYSICS);
  for (unsigned n = 4 + rn(12); n > 0; n--) {
    const uint16_t target = (uint16_t)rn(planets());
    const uint32_t goal = planet_position(target);
    uint32_t from = rn(3) ? ((goal >> 16) - 60 + rn(121)) << 16 | ((goal & 0xffff) - 60 + rn(121)) : some_place();
    if (rn(12) == 0) from = goal;
    struct MapObject *o = new_object((uint16_t)rn(PLAYERS), MAPOBJ_KIND_PACKET, from);
    const uint16_t warp = (uint16_t)(rn(5) == 0 ? 0 : 1 + rn(9));
    o->packet_target = (uint16_t)(target | warp << 10 | (rn(4) == 0 ? 0x4000 : 0));
    uint32_t size = 0;
    for (unsigned k = 0; k < 3; k++) {
      o->minerals[k] = (int16_t)(rn(4) == 0 ? 0 : rn(rn(4) == 0 ? 30 : rn(3) ? 1500 : 10000));
      size += (uint32_t)(o->minerals[k] + 9) / 10;
    }
    if (rn(20) == 0) o->minerals[0] = o->minerals[1] = o->minerals[2] = 0;
    o->packet_size = (uint16_t)(size | rn(4) << 14);
  }
}
static struct MapObject *new_trader(uint32_t xy)
{
  struct MapObject *o = new_object(0, MAPOBJ_KIND_TRADER, xy);
  o->trader_motion = (uint16_t)(6 + rn(9));
  o->trader_offer = (uint16_t)(rn(3) == 0 ? 0 : rn(4) ? 1 << rn(12) : 1 << 12);
  o->trader_met_mask = (uint16_t)(rn(3) ? 0 : rn(16));
  return o;
}
static void moving_objects(unsigned i, uint16_t *argument)
{
  *argument = (uint16_t)(i & 1);
  if (rn(2)) some_packets();
  for (unsigned n = rn(4); n > 0; n--) {
    struct MapObject *o = new_trader(some_place());
    const uint32_t to = rn(3) ? some_place() : ((o->xy >> 16) - 40 + rn(81)) << 16 | ((o->xy & 0xffff) - 40 + rn(81));
    o->trader_target_x = (uint16_t)to, o->trader_target_y = (uint16_t)(to >> 16);
  }
  for (unsigned n = 0; n < g_map_object_count; n++) {
    struct MapObject *o = object_row(n);
    if (map_object_kind(o->owner_kind_bits) != MAPOBJ_KIND_WORMHOLE) continue;
    o->wormhole_state = (uint16_t)(rn(4) | rn(60) << 2);
    if (rn(4) == 0) { /* close to something */
      o->xy = (rn(2) ? planet_position((uint16_t)rn(planets())) : some_fleet()->xy) + (rn(2) ? 0x20003 : 0x10000);
    }
  }
}
static void worn_objects(unsigned i, uint16_t *argument)
{
  (void)i, (void)argument;
  some_packets();
}
/* The part of the events, 0 to 3, or 4 for all of them. The generator is such that the first draw of a part lets the event come. */
static void an_event(unsigned i, uint16_t *argument)
{
  if (rn(4)) g_map_object_count = 0;
  *argument = (uint16_t)(i % 8 < 5 ? i % 8 : 3);
  if (*argument == 4) return;
  uint16_t sides = (uint16_t)(*argument < 2 ? 20 : 15 - g_universe_size_index);
  if (*argument == 3) {
    static const uint16_t good[] = {71, 171, 33, 133, 49, 177, 40, 42, 100, 260, 110, 130, 160, 190, 41, 38};
    g_current_turn = good[rn(16)];
    sides = 2; /* not always enough */
  }
  for (int32_t a = g_random_seed_a, b = g_random_seed_b, n = 0; n < 1000; n++, a = 1 + rn(2147483562), b = 1 + rn(2147483398)) {
    g_random_seed_a = a, g_random_seed_b = b;
    const bool comes = ORIG(8, 0x8730, sides) == 0;
    g_random_seed_a = a, g_random_seed_b = b;
    if (comes) return;
  }
}
static void traders(unsigned i, uint16_t *argument)
{
  *argument = i % 16 != 0;
  if (rn(4)) g_map_object_count = 0;
  const uint32_t templates = ORIG(2, 0x50be) + 2679;
  for (uint16_t p = 0; p < PLAYERS; p++) {
    struct Player *row = player_row(p);
    if (rn(3) == 0) memset(row->tech_levels, 26, 6);
    else if (rn(3) == 0) for (unsigned f = 0; f < 6; f++) row->tech_levels[f] = (int8_t)(24 + rn(3));
    else if (rn(3) == 0) memset(row->tech_levels, 26, 6), row->tech_levels[rn(6)] = 25;
    row->special_parts = (uint16_t)(rn(3) == 0 ? 0x1fff : rn(2) ? 0xffb : rnd() & 0x1fff);
    if (rn(3) == 0) row->status_flags = (uint8_t)((row->status_flags & ~0x1c) | IS_COMPUTER | rn(5) << 2);
    for (unsigned f = 0; f < 6; f++) row->tech_progress[f] = rn(2) ? rn(3000) : 0;
    const unsigned free = rn(4), given = rn(3);
    for (unsigned n = 0; n < SHIP_DESIGNS; n++) {
      struct ShipDesign *d = a_design(p, false, n);
      d->flags = (uint8_t)(n << 2 | 1 | (rn(4) ? 0 : 128));
      if (free != 0 && rn(8) == 0) d->flags |= 2;
      if (given == 0 && rn(4) == 0) {
        *d = *FAR_AT(struct ShipDesign, templates + rn(3) * (uint32_t)sizeof *d);
        d->flags = (uint8_t)(n << 2 | 1 | (rn(4) ? 128 : 0));
        if (rn(3) == 0) d->slots[d->slot_count - 1].count++;
      }
    }
    if (rn(12) == 0) row->fleet_and_sb_counts = (uint16_t)((row->fleet_and_sb_counts & 0xf000) | 512);
  }
  for (unsigned k = 1 + rn(3); k > 0; k--) {
    struct MapObject *o = new_trader(rn(2) ? planet_position((uint16_t)rn(planets())) + rn(40) : some_place());
    for (unsigned n = rn(6); n > 0; n--) {
      struct Fleet *f = some_fleet();
      f->xy = o->xy;
      f->planet_id = NOWHERE;
      if (rn(4))
        for (unsigned c = 0; c < 3; c++) f->cargo[c] = 1400 + rn(rn(2) ? 1500 : 6000);
    }
  }
  for (unsigned n = 0; n < planets(); n++)
    if (rn(3) == 0)
      for (unsigned k = 0; k < 3; k++) planet_row(n)->surface_cargo[k] = rn(3000);
}
static void drops(unsigned i, uint16_t *argument)
{
  no_objects(i, argument);
  g_landing_count = (uint16_t)(1 + rn(20));
  const unsigned places = 1 + rn(6), first = rn(planets());
  uint32_t last = 1;
  if (rn(2)) trait_of_some(PRIMARY_TRAIT_ALTERNATE_REALITY);
  if (rn(4) == 0) trait_of_some(PRIMARY_TRAIT_CLAIM_ADJUSTER);
  for (unsigned n = 0; n < g_landing_count; n++) {
    struct Landing *l = FAR_AT(struct Landing, g_drops) + n;
    const struct Fleet *f = some_fleet();
    if (rn(3)) last = rn(10) == 0 ? 0 : 1 + rn(rn(3) == 0 ? 12 : rn(2) ? 600 : 9000);
    *l = (struct Landing){f->id, f->owner, planet_row((first + rn(places)) % planets())->id, (uint16_t)(rn(4) != 0), (int32_t)last};
  }
  for (unsigned n = 0; n < planets(); n++) {
    struct Planet *p = planet_row(n);
    if (rn(2)) p->flags &= (uint8_t)~2;
    if (rn(3) == 0) p->owner = NOWHERE, p->flags &= (uint8_t)~2, p->surface_cargo[3] = 0;
    else if (rn(4) == 0) p->surface_cargo[3] = rn(30);
    /* when only colonists who may not land come to an empty colony, the original frees its queue but goes on to use it */
    if (p->owner != NOWHERE && p->surface_cargo[3] == 0) p->queue = 0;
  }
  if (rn(5) == 0) g_game_flags |= 128;
}
static void damage(unsigned i, uint16_t *argument)
{
  no_objects(i, argument);
  trait_of_some(PRIMARY_TRAIT_INNER_STRENGTH);
  for (unsigned p = 0; p < PLAYERS; p++)
    for (unsigned n = 0; n < SHIP_DESIGNS; n++) a_design(p, false, n)->hull = (uint16_t)(rn(3) ? rn(25) : 25 + rn(2));
  for (unsigned n = 0; n < g_fleet_count; n++) {
    struct Fleet *f = fleet_row(n);
    if (rn(3) == 0) memset(f->damage, 0, sizeof f->damage);
    if (rn(2)) f->flags = (uint8_t)((f->flags & ~0x44) | 0x20);
    if (f->planet_id != NOWHERE && planet_row(f->planet_id)->owner != NOWHERE && rn(2)) f->owner = planet_row(f->planet_id)->owner;
  }
}
static void environments(unsigned i, uint16_t *argument)
{
  no_objects(i, argument);
  trait_of_some(PRIMARY_TRAIT_CLAIM_ADJUSTER);
  for (unsigned p = 0; p < PLAYERS; p++)
    for (unsigned n = 0; n < SHIP_DESIGNS; n++)
      if (rn(6) == 0) a_design(p, false, n)->slots[1] = (struct DesignSlot){128, 7, (uint8_t)rn(4)};
}
static void passengers(unsigned i, uint16_t *argument)
{
  no_objects(i, argument);
  trait_of_some(PRIMARY_TRAIT_INNER_STRENGTH);
  for (unsigned n = 0; n < g_fleet_count; n++) {
    struct Fleet *f = fleet_row(n);
    if (rn(3) == 0) f->cargo[3] = rn(20);
    if (f->planet_id != NOWHERE && rn(2)) planet_row(f->planet_id)->owner = f->owner;
  }
}
static void standings(unsigned i, uint16_t *argument)
{
  no_objects(i, argument);
  static const uint8_t most[10] = {17, 19, 5, 20, 29, 50, 30, 88, 8, 88}; /* sensible steps */
  for (unsigned c = 0; c < 10; c++) conditions()[c] = (uint8_t)(rn(rn(3) ? 4 : most[c]) | (rn(3) ? 128 : 0));
  const unsigned nobody = rn(3) == 0 ? rnd() : 0; /* players without anything */
  for (uint16_t p = 0; p < PLAYERS; p++) player_row(p)->turn_flags |= rn(6) == 0;
  for (unsigned n = 0; n < planets(); n++) {
    struct Planet *p = planet_row(n);
    if (p->owner != NOWHERE && (nobody >> p->owner & 1)) p->owner = NOWHERE;
    if (i % 4 != 0 || p->owner == NOWHERE) continue; /* a rich universe */
    p->owner = (uint16_t)(rn(8) ? 0 : p->owner);
    p->surface_cargo[3] = 10000 + rn(200000);
    p->installations = (p->installations & 0xff) | (uint32_t)(500 + rn(3000)) << 8 | (uint32_t)(500 + rn(3000)) << 20;
  }
  if (i % 4 == 0) memset(player_row(0)->tech_levels, 26, 6);
  for (unsigned n = 0; n < g_fleet_count; n++)
    if (nobody >> fleet_row(n)->owner & 1) fleet_row(n)->flags |= 4;
  for (unsigned p = 0; p < PLAYERS; p++) {
    struct ScoreRecord *r = (struct ScoreRecord *)LIN(g_score_block) + p;
    memset(r, 0, sizeof *r);
    r->id_flags = (uint16_t)(p | (rn(4) ? 0x20 : 0) | (rn(4) ? 0 : 0x4000));
    r->rank = (uint16_t)rn(5);
  }
}

/* ---- the files ---- */

static const struct { const char *name; void (*prepare)(unsigned, uint16_t *); uint8_t segment; uint16_t offset; bool takes_argument; } kinds2[] = {
    {"move_objects", moving_objects, 22, 0x0f6e, true}, {"wear_objects", worn_objects, 23, 0x42a0, false}, {"events", an_event, 23, 0, false},
    {"traders", traders, 33, 0x0784, true},             {"landings", drops, 23, 0x1e82, false},            {"repair", damage, 23, 0x28de, false},
    {"claim_adjusters", environments, 23, 0x2ba4, false}, {"orbit", environments, 23, 0x2dc0, false},      {"fleet_births", passengers, 23, 0x4aa4, false},
    {"scores", standings, 23, 0x3b78, false}};

static void put_scores(void) { put(LIN(g_score_block), PLAYERS * sizeof(struct ScoreRecord)); }
static void one_case(unsigned k, unsigned i)
{
  static const uint16_t parts[] = {0x33aa, 0x3784, 0x3898, 0x3932, 0x1c1a};
  uint16_t argument = 0, fleets = g_fleet_count, flags = g_game_flags, counts[PLAYERS], kept_designs[PLAYERS];
  const uint32_t table = g_fleet_table;
  memcpy(g_kept_fleets, LIN(table), 4u * fleets);
  for (uint16_t p = 0; p < PLAYERS; p++) counts[p] = player_row(p)->fleet_and_sb_counts, kept_designs[p] = player_row(p)->design_count;
  situation(i);
  g_game_flags &= (uint16_t)~4;
  if (rn(4) == 0) g_game_flags |= 4;
  kinds2[k].prepare(i, &argument);
  g_landings = g_drops;
  g_score_table = g_score_block;
  g_message_buffer_used = 0;
  g_message_count = 0;
  put16(g_current_turn), put16(g_universe_size_index), put16(argument), put16(g_landing_count);
  put(LIN(g_drops), g_landing_count * sizeof(struct Landing));
  put(conditions(), 10);
  put_scores(), put_state(), put_waypoints();
  const uint16_t offset = kinds2[k].offset != 0 ? kinds2[k].offset : parts[argument];
  if (kinds2[k].takes_argument) ORIG(kinds2[k].segment, offset, argument);
  else ORIG(kinds2[k].segment, offset);
  if (g_message_buffer_used > 0xf000) g_failed = true;
  put_state(), put_waypoints(), put_messages(), put_scores(), put16(g_program_flags_c & 1);
  memcpy(LIN(g_fleet_table), g_kept_fleets, 4u * fleets); /* the ships that a trader gave are gone again */
  g_fleet_count = fleets;
  g_game_flags = flags;
  g_landing_count = 0;
  for (uint16_t p = 0; p < PLAYERS; p++) {
    player_row(p)->fleet_and_sb_counts = counts[p], player_row(p)->design_count = (uint8_t)kept_designs[p];
    player_row(p)->status_flags &= (uint8_t)~IS_COMPUTER;
  }
}

int main(int argc, char **argv)
{
  const char *text = getenv("VECTOR_CASES");
  const unsigned cases = text ? (unsigned)atoi(text) : 300;
  if (argc < 2) {
    fprintf(stderr, "usage: emit_events DIR [name ...]\n");
    return 1;
  }
  g_live_seg = 23;
  g_live_play = play;
  if (live_run() != 0) return 1;
  g_lists = block_of(WHOLE_BLOCK);
  g_drops = block_of(MOST_LANDINGS * sizeof(struct Landing));
  g_score_block = block_of(16 * sizeof(struct ScoreRecord));
  for (unsigned k = 0; k < sizeof kinds2 / sizeof kinds2[0]; k++) {
    bool wanted = argc == 2;
    for (int a = 2; a < argc; a++) wanted |= strcmp(argv[a], kinds2[k].name) == 0;
    if (!wanted) continue;
    char path[512];
    snprintf(path, sizeof path, "%s/%s.bin", argv[1], kinds2[k].name);
    FILE *out = fopen(path, "wb");
    if (!out) return perror(path), 1;
    g_live_rng = 0x5eed3000u + k;
    g_failed = true; /* new designs */
    unsigned written = 0, n = 0;
    for (; written < cases && n < 4 * cases; n++) {
      g_used = 0;
      one_case(k, n);
      if (g_failed) continue;
      const uint32_t size = (uint32_t)g_used;
      fwrite(&size, 4, 1, out);
      fwrite(g_out, 1, g_used, out);
      written++;
    }
    if (fclose(out) != 0) return perror(path), 1;
    printf("%s: %u cases, %u left out\n", kinds2[k].name, written, n - written);
    fflush(stdout);
  }
  _exit(0); /* the leak check of the sanitizer has nothing to say about the harness */
}
