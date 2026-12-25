/* Decompiled code segment 21 (NE segment 21, selector 0x00A8).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg21.c.
 *
 * The turn of the computer player of kind 4, which 17:0x0000 starts. It settles its planets with freighters full of colonists and lives by its
 * mass drivers: mineral packets go to its own starbases, to foreign planets as weapons, and into the unknown to explore. The kinds 0, 1, 5 and 7
 * use queue_mines_and_factories (21:0x1e2a) too.
 *
 * What it remembers about the planets is in the table g_planet_flag_table (kept from turn to turn in its history file):
 *   a word with the offset of the needs, a word of marks for each planet of the universe (MARK_*), a word of needs for each planet (struct
 *   PlanetNeeds, worked out anew every turn) and at last a long, the kT that the packet being planned may have. */
#include <string.h>

#include "runtime/fp80.h"
#include "src/ai.h"
#include "src/crt34.h"
#include "src/stars.h"

/* The marks of a planet. */
enum {
  MARK_DIRECTION = 7,          /* own: where its last exploring packet went, one of eight directions */
  MARK_COLONIZER_BUILT = 8,    /* own: it built the last colony ship */
  MARK_EXPLORED = 16,          /* own: its last packet was an exploring one: skip a turn */
  MARK_PACKET_COMING = 96, MARK_PACKET_TURN = 32, /* a packet is on its way: counts down from 3 */
  MARK_AIMED = 128             /* own: the last packet at an enemy needs more than a year: do not turn the mass driver yet */
};
struct PlanetNeeds {
  uint8_t flags;    /* NEEDS_* */
  uint8_t minerals; /* own planet with a starbase: a bit for each mineral it is short of */
};
enum {
  NEEDS_NO_COLONIZER = 1,                             /* a colony ship is there and knows no planet to go to */
  NEEDS_WAITING = 6, NEEDS_WAITING_ONE = 2,           /* the freighters that wait there for work, 3 at most */
  NEEDS_FREIGHT = 24, NEEDS_FREIGHT_ONE = 8, NEEDS_FREIGHT_SHIFT = 3, /* the freighters that bring colonists, 3 at most */
  NEEDS_GUARD = 32,                                   /* its guard is weaker than it should be */
  NEEDS_HAS_GUARD = 64
};
static uint16_t table_offset(uint16_t bytes) { return (uint16_t)(g_planet_flag_table + bytes); }
static uint8_t *planet_marks(uint16_t planet_id) { return FAR_REC(uint8_t, g_planet_flag_table_segment_maybe, table_offset((uint16_t)(2 + 2 * planet_id))); }
static uint32_t needs_table(void) { return MK_FP(g_planet_flag_table_segment_maybe, table_offset((uint16_t)(2 * (g_planet_count_in_game + 1)))); }
static struct PlanetNeeds *needs_in(uint32_t table, uint16_t planet_id)
{
  return FAR_REC(struct PlanetNeeds, FP_SEG(table), FP_OFF(table) + planet_id * sizeof(struct PlanetNeeds));
}
static struct PlanetNeeds *planet_needs(uint16_t planet_id) { return needs_in(needs_table(), planet_id); }
static int32_ua *packet_load(void) { return FAR_REC(int32_ua, g_planet_flag_table_segment_maybe, table_offset((uint16_t)(2 + 4 * g_planet_count_in_game))); }
/* Add one to a counter in some bits of a byte, unless it is at its maximum. */
static void count_up(uint8_t *byte, uint8_t mask, uint8_t one)
{
  if ((*byte & mask) < mask) *byte = (uint8_t)(*byte + one);
}

/* Constants of the data segment: doubles. */
enum {
  DS_DAMAGE_PER_KT = 8340 /* 1/16000 */, DS_LOSS_TWO_DRIVERS = 8348 /* 1 / 0.875 */, DS_LOSS_ONE_DRIVER = 8356 /* 1 / 0.75 */,
  DS_SPREAD = 8364 /* 0.3 */, DS_HALF_SPREAD = 8372 /* 0.15 */, DS_OWN_PACKET_YEARS = 8380 /* 3.5 */, DS_ATTACK_PACKET_YEARS = 8388 /* 2.5 */,
  DS_REST_TWO_DRIVERS = 8396 /* 0.875 */, DS_REST_ONE_DRIVER = 8404 /* 0.75 */
};
static Fp80 constant(uint16_t at)
{
  double value;
  memcpy(&value, LINN(at), sizeof value);
  return fp80_from_f64(value);
}

static uint16_t starbase_design(const struct Planet *planet) { return planet->starbase & PLANET_STARBASE_DESIGN_MASK; }
/* Slots 1, 3, 6 and 8 are forts (see is_fort_slot in segment 18). They keep few minerals; the stations, which build the ships, need them. */
static bool is_fort(const struct Planet *planet)
{
  uint16_t design = starbase_design(planet);
  return design == 1 || design == 3 || design == 6 || design == 8;
}
static uint16_t ai_level(void) { return player_row(g_current_player)->status_flags & PLAYER_AI_LEVEL_MASK; }
static int32_t planets_apart_squared(uint16_t from_id, uint16_t to_id)
{
  uint32_t from = planet_position(from_id), to = planet_position(to_id);
  return (int32_t)CALL(distance_squared, ARG32(from), ARG32(to));
}
/* The warp of a planet's mass drivers, one more when there are two; two_at: the local of the frame that gets "there are two". */
static uint16_t driver_warp(uint32_t planet, int16_t two_at)
{
  uint16_t warp = CALL16(planet_mass_driver_warp, ARG32(planet), (uint16_t)(rt_bp + two_at));
  return BP_LOCAL(uint16_ua, two_at) != 0 ? (uint16_t)(warp + 1) : warp;
}
static uint16_t largest_mineral(const int32_ua *amounts)
{
  uint16_t largest = amounts[CARGO_IRONIUM] < amounts[CARGO_BORANIUM] ? CARGO_BORANIUM : CARGO_IRONIUM;
  return amounts[largest] < amounts[CARGO_GERMANIUM] ? CARGO_GERMANIUM : largest;
}

/* ---- the questions about a planet that 18:0x3922 (nearest_planet_that) asks: FAR CDECL (from, planet: far pointers); AX = 1 for yes ---- */

/* cb_foreign_planet: does the planet belong to another player?
 * Tag: 21:0x2bd8 FUN_10a0_2bd8, FAR CDECL (from: not used, planet: far pointer); AX = 1 or 0. */
DECOMP(21, 0x2bd8, cb_foreign_planet, FAR_CDECL)
uint16_t cb_foreign_planet(uint32_t unused, uint32_t planet)
{
  (void)unused;
  uint16_t owner = FAR_AT(struct Planet, planet)->owner;
  return owner != g_current_player && owner != OWNER_NONE;
}

/* cb_planet_spares_colonists: is it an own planet with a starbase and more than 220000 colonists?
 * Tag: 21:0x2858 FUN_10a0_2858, FAR CDECL (from: not used, planet: far pointer); AX = 1 or 0. */
DECOMP(21, 0x2858, cb_planet_spares_colonists, FAR_CDECL)
uint16_t cb_planet_spares_colonists(uint32_t unused, uint32_t planet)
{
  enum { MANY_COLONISTS = 2200 };
  (void)unused;
  const struct Planet *p = FAR_AT(struct Planet, planet);
  return p->owner == g_current_player && colonists_of(p) > MANY_COLONISTS && has_starbase(p);
}

enum { FREIGHT_RANGE_SQUARED = 400 * 400 };
/* cb_planet_needs_colonists: is it an own planet within 400 light years with less than 20000 colonists, and nobody on the way to it?
 * Tag: 21:0x272c FUN_10a0_272c, FAR CDECL (from, planet: far pointers); AX = 1 or 0. */
DECOMP(21, 0x272c, cb_planet_needs_colonists, FAR_CDECL)
uint16_t cb_planet_needs_colonists(uint32_t from, uint32_t planet)
{
  enum { FEW_COLONISTS = 200 };
  FRAME_ENTER_REGS(6, 1);
  const struct Planet *p = FAR_AT(struct Planet, planet);
  uint16_t yes = (planet_needs(p->id)->flags & NEEDS_FREIGHT) == 0 && p->owner == g_current_player && colonists_of(p) < FEW_COLONISTS &&
                 planets_apart_squared(FAR_AT(struct Planet, from)->id, p->id) <= FREIGHT_RANGE_SQUARED;
  FRAME_LEAVE();
  return yes;
}

/* cb_planet_takes_colonists: is it an own planet within 400 light years that will have less than 100000 colonists with those on the way to it?
 * Tag: 21:0x27ba FUN_10a0_27ba, FAR CDECL (from, planet: far pointers); AX = 1 or 0. A freighter counts as 21000 colonists; three are enough. */
DECOMP(21, 0x27ba, cb_planet_takes_colonists, FAR_CDECL)
uint16_t cb_planet_takes_colonists(uint32_t from, uint32_t planet)
{
  enum { ENOUGH_COLONISTS = 1000, COLONISTS_PER_FREIGHTER = 210 };
  FRAME_ENTER_REGS(6, 1);
  const struct Planet *p = FAR_AT(struct Planet, planet);
  uint16_t coming = planet_needs(p->id)->flags & NEEDS_FREIGHT;
  uint16_t yes = coming != NEEDS_FREIGHT && p->owner == g_current_player &&
                 add32(colonists_of(p), (coming >> NEEDS_FREIGHT_SHIFT) * COLONISTS_PER_FREIGHTER) < ENOUGH_COLONISTS &&
                 planets_apart_squared(FAR_AT(struct Planet, from)->id, p->id) <= FREIGHT_RANGE_SQUARED;
  FRAME_LEAVE();
  return yes;
}

enum { SPARE_MINERALS = 700 }; /* a fort throws of what it has above this */
/* cb_base_needs_minerals: is it an own starbase, short of a mineral that `from` can spare, which a packet reaches within 3.5 years?
 * Tag: 21:0x2882 FUN_10a0_2882, FAR CDECL (from, planet: far pointers); AX = 1 or 0. The packet flies at the warp of the slower of the two mass
 * drivers, so that it can be caught. */
DECOMP(21, 0x2882, cb_base_needs_minerals, FAR_CDECL)
uint16_t cb_base_needs_minerals(uint32_t from, uint32_t planet)
{
  enum { FRAME = 44, TWO_AT = -10 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *giver = FAR_AT(struct Planet, from), *p = FAR_AT(struct Planet, planet);
  bool yes = false;
  if (p->owner == g_current_player && has_starbase(p) && (*planet_marks(p->id) & MARK_PACKET_COMING) == 0) {
    uint8_t wanted = planet_needs(p->id)->minerals;
    for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) yes = yes || ((int32_t)giver->surface_cargo[kind] > SPARE_MINERALS && (wanted & 1 << kind) != 0);
  }
  if (yes) {
    int16_t warp = (int16_t)driver_warp(from, TWO_AT), other = (int16_t)driver_warp(planet, TWO_AT);
    Fp80 slower = fp80_from_i32(warp > other ? other : warp);
    Fp80 reach = fp80_mul(fp80_mul(slower, slower), constant(DS_OWN_PACKET_YEARS));
    yes = extF80_le(fp80_from_i32(planets_apart_squared(giver->id, p->id)), fp80_mul(reach, reach));
  }
  FRAME_LEAVE();
  return yes;
}

/* How many kT must arrive to kill the colonists of a planet, by the estimate the player has (1000 kT of damage at most).
 * stored: the damage of one kT goes through a double in memory, which rounds it. */
static int32_t deadly_load(const struct Planet *target, uint16_t speed, uint16_t catch_speed, bool stored)
{
  enum { DAMAGE_MAX = 1000, EXTRA_DAMAGE = 100, DEFENSE_FULL = 95 };
  uint16_t estimate = target->population_estimate_maybe;
  uint16_t damage = (uint16_t)((estimate & POPULATION_ESTIMATE_MASK) * 4 + EXTRA_DAMAGE);
  if (damage > DAMAGE_MAX) damage = DAMAGE_MAX;
  uint16_t energy = (uint16_t)((uint16_t)(speed * speed - catch_speed * catch_speed) * (uint32_t)(DEFENSE_FULL - (estimate >> DEFENSE_ESTIMATE_SHIFT)));
  Fp80 per_kt = fp80_mul(fp80_from_i32(energy), constant(DS_DAMAGE_PER_KT));
  if (stored) per_kt = fp80_from_f64(fp80_to_f64(per_kt));
  return fp80_to_i32_ftol(fp80_div(fp80_from_i32(damage), per_kt));
}
/* The distance of two planets as a double, which 7:0x28ea leaves in the data segment. */
static Fp80 planets_apart(uint16_t from_id, uint16_t to_id)
{
  uint32_t from = planet_position(from_id), to = planet_position(to_id);
  return constant(CALL16(distance_between_places, ARG32(from), ARG32(to)));
}
enum { PACKET_OVERSPEED = 3 }; /* packets at enemies and exploring ones go three warps faster than the driver is made for */

/* cb_packet_target: is it a foreign planet whose colonists a packet from `from` can kill within 2.5 years?
 * Tag: 21:0x29da FUN_10a0_29da, FAR CDECL (from, planet: far pointers); AX = 1 or 0. The kT there are to throw are in the packet_load of the table.
 * Not a planet with a packet on the way, one of an alternate reality race (nobody lives on the ground), or one whose starbase is not known well
 * enough to say what its mass driver catches. */
DECOMP(21, 0x29da, cb_packet_target, FAR_CDECL)
uint16_t cb_packet_target(uint32_t from, uint32_t planet)
{
  enum { FRAME = 48, TWO_AT = -30, DESIGN_KNOWN = 7, DEFENSES_MAX = 99 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *p = FAR_AT(struct Planet, planet);
  uint16_t yes = 0, catch_speed = 0;
  if (p->owner == g_current_player || p->owner == OWNER_NONE || (*planet_marks(p->id) & MARK_PACKET_COMING) != 0) goto done;
  if (is_alternate_reality(p->owner)) goto done;
  if (has_starbase(p)) {
    uint32_t designs = NEAR_AT(uint32_ua, DS_SB_DESIGNS + p->owner * 4);
    if (FAR_REC(struct ShipDesign, FP_SEG(designs), FP_OFF(designs) + starbase_design(p) * sizeof(struct ShipDesign))->version != DESIGN_KNOWN) goto done;
    catch_speed = driver_warp(planet, TWO_AT);
  }
  uint16_t speed = (uint16_t)(CALL16(planet_mass_driver_warp, ARG32(from), (uint16_t)(rt_bp + TWO_AT)) + PACKET_OVERSPEED);
  if (speed == catch_speed) goto done;
  Fp80 distance = planets_apart(FAR_AT(struct Planet, from)->id, p->id);
  Fp80 a_year = fp80_mul(fp80_from_i32((int16_t)speed), fp80_from_i32((int16_t)speed));
  if (!extF80_le(distance, fp80_mul(a_year, constant(DS_ATTACK_PACKET_YEARS)))) goto done;
  Fp80 rest = constant(BP_LOCAL(uint16_ua, TWO_AT) != 0 ? DS_REST_TWO_DRIVERS : DS_REST_ONE_DRIVER);
  int32_t arrives = fp80_to_i32_ftol(fp80_mul(crt_pow_34_0d84(rest, fp80_div(distance, a_year)), fp80_from_i32(*packet_load())));
  uint16_t estimate = p->population_estimate_maybe;
  if (estimate >> DEFENSE_ESTIMATE_SHIFT > DEFENSES_MAX || (estimate & POPULATION_ESTIMATE_MASK) == 0) goto done;
  yes = deadly_load(p, speed, catch_speed, false) <= arrives;
done:
  FRAME_LEAVE();
  return yes;
}

/* ---- what the planets build ---- */

/* Mines and factories the colonists could run besides those they have and `queued` ones, not below 0. As a macro of the original did, it works a
 * positive number out twice. */
static int16_t mines_missing_once(uint32_t planet, int16_t queued)
{
  uint16_t most = CALL16(planet_max_mines, ARG32(planet), g_current_player, 0);
  return diff16((uint16_t)diff16(most, CALL16(planet_mines_at_work, ARG32(planet))), (uint16_t)queued);
}
static int16_t factories_missing_once(uint32_t planet, int16_t queued)
{
  uint16_t most = CALL16(planet_max_factories, ARG32(planet), g_current_player, 0);
  return diff16((uint16_t)diff16(most, CALL16(planet_factories_at_work, ARG32(planet))), (uint16_t)queued);
}
static int16_t mines_missing(uint32_t planet, int16_t queued) { return mines_missing_once(planet, queued) < 0 ? 0 : mines_missing_once(planet, queued); }
static int16_t factories_missing(uint32_t planet, int16_t queued)
{
  return factories_missing_once(planet, queued) < 0 ? 0 : factories_missing_once(planet, queued);
}

/* queue_exploring_packet: queue a packet of the mineral a planet has most of, if there are 170 kT to spare.
 * Tag: 21:0x1d76 FUN_10a0_1d76, FAR CDECL (planet: far pointer); AX = 1 when it was queued, else 0. */
DECOMP(21, 0x1d76, queue_exploring_packet, FAR_CDECL)
uint16_t queue_exploring_packet(uint32_t planet)
{
  enum { FRAME = 36, BUDGET_AT = -16, COST_AT = -32, PACKET_MINERALS = 170 };
  FRAME_ENTER_REGS(FRAME, 2);
  int32_t left[MINERAL_COUNT + 1];
  budget_left(planet, BUDGET_AT, COST_AT, left);
  uint16_t kind = largest_mineral(left);
  bool enough = left[kind] >= PACKET_MINERALS;
  if (enough) CALL(queue_production, PROD_PACKET_IRONIUM + kind, 1, PROD_CLASS_PLANET, QUEUE_FRONT);
  FRAME_LEAVE();
  return enough;
}

/* starbase_design_for_planet: which starbase a planet without one should get.
 * Tag: 21:0x2bf8 FUN_10a0_2bf8, FAR CDECL (planet: far pointer); AX = the starbase design, 0xffff = none.
 * The planet must be worth 15 percent and have 50000 colonists. One rich in all three minerals gets a station, the others a fort. */
DECOMP(21, 0x2bf8, starbase_design_for_planet, FAR_CDECL)
uint16_t starbase_design_for_planet(uint32_t planet)
{
  enum { FRAME = 256, CHOICES_AT = -256, VALUE_MIN = 15, COLONISTS_MIN = 500, RICH = 15, NO_DESIGN = 0xffff };
  FRAME_ENTER_REGS(FRAME, 1);
  const struct Planet *p = FAR_AT(struct Planet, planet);
  uint16_t design = NO_DESIGN;
  if (!has_starbase(p) && CALLS(planet_value, ARG32(planet), g_current_player) >= VALUE_MIN && colonists_of(p) >= COLONISTS_MIN) {
    CALL(select_object, OBJECT_PLANET, p->id);
    CALL(production_open_queue, (uint16_t)(rt_bp + CHOICES_AT));
    const uint8_t *minerals = p->mineral_concentration_maybe;
    bool rich = minerals[CARGO_IRONIUM] > RICH && minerals[CARGO_BORANIUM] > RICH && minerals[CARGO_GERMANIUM] > RICH;
    design = rich ? CALL16(newest_station_design) : CALL16(newest_fort_design);
  }
  FRAME_LEAVE();
  return design;
}

/* The ship designs of this player, by slot. The warships come in two generations; the older one is replaced when it has aged. */
enum {
  SLOT_MINELAYER = 0, SLOT_COLONIZER = 1, SLOT_FREIGHTER = 2 /* and 3 */, SLOT_ESCORT = 4 /* and 5 */, SLOT_WARSHIP = 6 /* two groups of four */,
  SLOT_GUARD = 14 /* and 15 */, SLOT_LAST = 15,
  WARSHIP_GROUP = 4, WARSHIP_GROUPS = 2,
  GROUP_BIG = 2, GROUP_BOMBER = 3, /* in a group: two fighters, a bigger one and a bomber */
  NO_SLOT = -1
};

/* ai4_queue_warship: queue warships at a starbase, in one turn of ten, and in four of ten when it lacks 100 mines and 100 factories.
 * Tag: 21:0x30c2 FUN_10a0_30c2, FAR CDECL (planet: far pointer, not used, escort: slot, generation: warship group, guard: slot; -1 = do not build
 * that); AX = 1 for warships, 2 for a guard, 3 for an escort, 0 for nothing. */
DECOMP(21, 0x30c2, ai4_queue_warship, FAR_CDECL)
uint16_t ai4_queue_warship(uint32_t planet, uint16_t unused, int16_t escort, int16_t generation, int16_t guard)
{
  enum { FRAME = 6, MANY_MISSING = 100, SKIP_PERCENT = 90, SKIP_PERCENT_MANY = 60, NOTHING = 0, WARSHIPS = 1, GUARD = 2, ESCORT = 3 };
  FRAME_ENTER_REGS(FRAME, 2);
  (void)unused;
  uint16_t built = NOTHING;
  int16_t choice = CALLS(random_below, 100);
  int16_t mines = mines_missing(planet, 0), factories = factories_missing(planet, 0);
  int16_t skip = mines >= MANY_MISSING && factories >= MANY_MISSING ? SKIP_PERCENT_MANY : SKIP_PERCENT;
  if (CALLS(random_below, 100) < skip) goto done;
  if (generation != NO_SLOT && choice > 50) {
    uint16_t first = (uint16_t)(SLOT_WARSHIP + generation * WARSHIP_GROUP);
    if (!design_free(first)) queue_ships(first, 2);
    if (!design_free(first + 1)) queue_ships(first + 1, 2);
    if (!design_free(first + GROUP_BIG) && CALLS(random_below, 100) < 75) queue_ships(first + GROUP_BIG, 1);
    if (!design_free(first + GROUP_BOMBER) && CALLS(random_below, 100) < 50) queue_ships(first + GROUP_BOMBER, 1);
    built = WARSHIPS;
  } else if (guard != NO_SLOT && choice > 25) {
    queue_ships((uint16_t)guard, 1);
    built = GUARD;
  } else if (escort != NO_SLOT) {
    queue_ships((uint16_t)escort, 1);
    built = ESCORT;
  }
done:
  FRAME_LEAVE();
  return built;
}

static int16_t affordable(int16_t wanted, int32_t have, int32_t price)
{
  if (wanted <= 0) return 0;
  int16_t most = (int16_t)idiv32(have, price);
  return most > wanted ? wanted : most;
}
static bool all_tech_reached(void)
{
  const int8_t *levels = player_row(g_current_player)->tech_levels;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++)
    if (levels[field] != TECH_LEVEL_MAX) return false;
  return true;
}
/* The number of units of a planet item in the queue that is being edited. */
static int16_t units_in_queue(uint16_t item)
{
  uint16_t units = 0;
  uint8_t entries = FAR_AT(struct ListHeader, g_production_list)->count;
  for (uint8_t n = 0; n < entries; n++) {
    uint32_t entry = PROD_QUEUE_ENTRY(g_production_list, n);
    if (prod_entry_class(entry) == PROD_CLASS_PLANET && prod_entry_item(entry) == item) units = (uint16_t)(units + prod_entry_quantity(entry));
  }
  return (int16_t)units;
}

/* queue_installations: spend the resources that the production queue of a planet leaves on factories, mines, alchemy or terraforming.
 * Tag: 21:0x1e8a FUN_10a0_1e8a, FAR CDECL (planet: far pointer); AX = 1 when something was queued, else 0.
 * The kind 5 terraforms first. Without all three minerals to spare there are only mines, and nothing at all when the queue starts with alchemy.
 * Alchemy waits for turn 100 and the highest level in every field of technology. */
DECOMP(21, 0x1e8a, queue_installations, FAR_CDECL)
uint16_t queue_installations(uint32_t planet)
{
  enum {
    FRAME = 130, BUDGET_AT = -40, COST_AT = -56, MINE_COST_AT = -88, FACTORY_COST_AT = -104, ALCHEMY_COST_AT = -120,
    RESOURCES = 3, UI_B_TUTORIAL = 8, TERRAFORM_RESOURCES = 70, ALCHEMY_FROM_TURN = 100
  };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t queued = 0;
  int32_t left[MINERAL_COUNT + 1];
  int32_ua *mine_cost = &BP_LOCAL(int32_ua, MINE_COST_AT), *factory_cost = &BP_LOCAL(int32_ua, FACTORY_COST_AT);
  int32_ua *alchemy_cost = &BP_LOCAL(int32_ua, ALCHEMY_COST_AT);
  int16_t mines = 0, factories = 0, alchemy = 0, terraforming = 0;
  budget_left(planet, BUDGET_AT, COST_AT, left);
  if (left[RESOURCES] < 0) goto done;
  mine_cost[RESOURCES] = factory_cost[RESOURCES] = alchemy_cost[RESOURCES] = 0;
  int16_t mines_queued = units_in_queue(PROD_MINE), factories_queued = units_in_queue(PROD_FACTORY);
  for (int16_t n = (int16_t)(g_available_item_count - 1); n >= 0; n--) { /* the items that the planet can build */
    uint32_t item_at = MK_FP(MEM_SEL_DGROUP, (uint16_t)(g_available_items + n * 4));
    uint32_t entry = *FAR_AT(uint32_ua, item_at);
    int16_t price_at;
    if (prod_entry_class(entry) != PROD_CLASS_PLANET) continue;
    switch (prod_entry_item(entry)) {
      case PROD_MINE: mines = mines_missing(planet, mines_queued); price_at = MINE_COST_AT; break;
      case PROD_FACTORY: factories = factories_missing(planet, factories_queued); price_at = FACTORY_COST_AT; break;
      case PROD_ALCHEMY: price_at = ALCHEMY_COST_AT; break;
      case PROD_TERRAFORM: terraforming = (int16_t)prod_entry_quantity(entry); continue;
      default: continue;
    }
    CALL(production_item_cost, ARG32(planet), ARG32(item_at), (uint16_t)(rt_bp + price_at), g_current_player, 1);
  }
  if (terraforming > 0 && (player_row(g_current_player)->status_flags & PLAYER_AI_KIND_MASK) == PLAYER_AI_KIND_5) {
    int16_t steps = affordable(terraforming, add32(left[RESOURCES], TERRAFORM_RESOURCES - 1), TERRAFORM_RESOURCES);
    if (steps > 0) {
      CALL(queue_production, PROD_TERRAFORM, steps, PROD_CLASS_PLANET, QUEUE_FRONT);
      queued = 1;
      goto done;
    }
  }
  bool minerals_left = left[CARGO_IRONIUM] > 0 && left[CARGO_BORANIUM] > 0 && left[CARGO_GERMANIUM] > 0;
  if (minerals_left) {
    if (factories > 0) { /* only in the tutorial does a factory cost more than germanium */
      bool tutorial = (g_ui_flags_b_maybe & UI_B_TUTORIAL) != 0;
      for (uint16_t kind = tutorial ? CARGO_IRONIUM : CARGO_GERMANIUM; kind < MINERAL_COUNT; kind++) {
        int16_t most = (int16_t)idiv32(left[kind], factory_cost[kind]);
        if (factories > most) factories = most;
      }
    }
    factories = affordable(factories, left[RESOURCES], factory_cost[RESOURCES]);
    left[RESOURCES] = sub32(left[RESOURCES], mul32(factories, factory_cost[RESOURCES]));
  } else {
    uint32_t queue = FAR_AT(struct Planet, planet)->queue;
    if (queue != 0) {
      uint32_t first = PROD_QUEUE_ENTRY(queue, 0);
      uint16_t item = prod_entry_item(first);
      if (prod_entry_class(first) == PROD_CLASS_PLANET && (item == PROD_AUTO_ALCHEMY || item == PROD_ALCHEMY)) goto done;
    }
    factories = 0;
  }
  mines = affordable(mines, left[RESOURCES], mine_cost[RESOURCES]);
  left[RESOURCES] = sub32(left[RESOURCES], mul32(mines, mine_cost[RESOURCES]));
  if (alchemy_cost[RESOURCES] > 0 && all_tech_reached()) alchemy = (int16_t)(idiv32(left[RESOURCES], alchemy_cost[RESOURCES]) + 1);
  if (alchemy < 0) alchemy = 0;
  if (factories > 0) CALL(queue_production, PROD_FACTORY, factories, PROD_CLASS_PLANET, QUEUE_END);
  if (mines > 0) CALL(queue_production, PROD_MINE, mines, PROD_CLASS_PLANET, QUEUE_FRONT);
  if (alchemy > 0 && g_current_turn > ALCHEMY_FROM_TURN)
    CALL(queue_production, PROD_ALCHEMY, alchemy, PROD_CLASS_PLANET, minerals_left ? QUEUE_END : QUEUE_FRONT);
  queued = (int16_t)(uint16_t)(factories + alchemy + mines) > 0;
done:
  FRAME_LEAVE();
  return queued;
}

/* queue_mines_and_factories: let every own planet spend what it has left on installations.
 * Tag: 21:0x1e2a FUN_10a0_1e2a, FAR CDECL (no arguments); no result. */
DECOMP(21, 0x1e2a, queue_mines_and_factories, FAR_CDECL)
void queue_mines_and_factories(void)
{
  enum { FRAME = 260, CHOICES_AT = -260 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (int16_t n = 0; n < (int16_t)g_object_ptr_count; n++) {
    uint32_t planet = own_planet_entry((uint16_t)n);
    if (planet == 0) break;
    CALL(select_object, OBJECT_PLANET, FAR_AT(struct Planet, planet)->id);
    CALL(production_open_queue, (uint16_t)(rt_bp + CHOICES_AT));
    uint16_t queued = CALL16(queue_installations, ARG32(planet));
    CALL(production_close_queue, queued);
  }
  FRAME_LEAVE();
}

/* ---- the mineral packets ---- */

/* The planet that an exploring packet should pass over lies at the edge of the map, in one of eight directions: 0 = right, 1 = right and up, ...
 * On a slanting way the point is where the edge is hit. x and y count from the corner of the map, `size` is the length of its sides. */
static void edge_point(uint16_t direction, int16_t size, int16_t *x, int16_t *y)
{
  uint16_t x0 = (uint16_t)*x, y0 = (uint16_t)*y;
  int16_t to_right = diff16((uint16_t)size, x0);
  bool above = to_right > *y, below = *y < *x; /* of the diagonals of the map */
  switch (direction) {
    case 0: *x = size; break;
    case 1:
      *x = above ? (int16_t)(uint16_t)(x0 + y0) : size;
      *y = above ? 0 : diff16(y0, (uint16_t)to_right);
      break;
    case 2: *y = 0; break;
    case 3:
      *x = below ? diff16(x0, y0) : 0;
      *y = below ? 0 : diff16(y0, x0);
      break;
    case 4: *x = 0; break;
    case 5:
      *x = above ? 0 : diff16(x0, (uint16_t)diff16((uint16_t)size, y0));
      *y = above ? (int16_t)(uint16_t)(y0 + x0) : size;
      break;
    case 6: *y = size; break;
    default:
      *x = below ? size : (int16_t)(uint16_t)(x0 + (uint16_t)diff16((uint16_t)size, y0));
      *y = below ? (int16_t)(uint16_t)(y0 + (uint16_t)to_right) : size;
      break;
  }
}
/* Move a point along the edge of the map; what goes over the corner goes on along the next edge. */
static void slide_along_edge(int16_t *along, int16_t *across, int16_t by, int16_t size)
{
  int16_t over = 0;
  *along = (int16_t)(uint16_t)(*along + by);
  if (*along > size) {
    over = diff16((uint16_t)*along, (uint16_t)size);
    *along = size;
  } else if (*along < 0) {
    over = (int16_t)-(uint16_t)*along;
    *along = 0;
  }
  *across = *across == 0 ? over : diff16((uint16_t)*across, (uint16_t)over);
}

/* ai4_planet_to_explore: a planet near the edge of the map in one of eight directions, for an exploring packet to fly to.
 * Tag: 21:0x1aec FUN_10a0_1aec, FAR CDECL (planet: far pointer, direction 0 to 7); AX = the id of the planet + 1, 0xffff = none.
 * The point at the edge is moved at random along the edge by 15 percent of its length and inwards by up to what a packet flies in a year. An own
 * planet or one that is nearer than a year of flight squared is not taken. */
DECOMP(21, 0x1aec, ai4_planet_to_explore, FAR_CDECL)
uint16_t ai4_planet_to_explore(uint32_t planet, uint16_t direction)
{
  enum { FRAME = 32, FOUND_AT = -24, DIRECTIONS = 8, MAP_START = 1000, NOT_FOUND = 0xffff };
  FRAME_ENTER_REGS(FRAME, 1);
  uint16_t result = NOT_FOUND, own_id = FAR_AT(struct Planet, planet)->id;
  uint32_t place = planet_position(own_id);
  int16_t size = (int16_t)(uint16_t)((g_universe_size_index + 1) * UNIVERSE_SIZE_UNIT);
  uint16_t speed = (uint16_t)(CALL16(planet_mass_driver_warp, ARG32(planet), 0) + PACKET_OVERSPEED);
  uint16_t a_year = (uint16_t)(speed * speed);
  int16_t x = diff16((uint16_t)place, MAP_START), y = diff16((uint16_t)(place >> 16), MAP_START);
  if (direction >= DIRECTIONS) goto done;
  edge_point(direction, size, &x, &y);

  uint16_t spread = (uint16_t)fp80_to_i32_ftol(fp80_mul(fp80_from_i32(size), constant(DS_SPREAD)));
  uint16_t slide = CALL16(random_below, spread);
  slide = (uint16_t)(slide - (uint16_t)fp80_to_i32_ftol(fp80_mul(fp80_from_i32(size), constant(DS_HALF_SPREAD))));
  if (x == 0 || x == size) slide_along_edge(&y, &x, (int16_t)slide, size);
  else slide_along_edge(&x, &y, (int16_t)slide, size);

  uint16_t inwards = CALL16(random_below, a_year);
  if (y == 0) y = (int16_t)inwards;
  else if (y == size) y = diff16((uint16_t)y, inwards);
  else if (x == 0) x = (int16_t)inwards;
  else if (x == size) x = diff16((uint16_t)x, inwards);

  if (CALL16(find_nearest_object, x + MAP_START, y + MAP_START, NEAREST_PLANETS | NEAREST_NO_SECOND_ROUND, (uint16_t)(rt_bp + FOUND_AT)) == 0) goto done;
  uint16_t found = BP_LOCAL(struct NearestHit, FOUND_AT).planet;
  uint32_t known = CALL(planet_by_id, found);
  if (known != 0 && FAR_AT(struct Planet, known)->owner == g_current_player) goto done;
  if (planets_apart_squared(found, own_id) >= (int16_t)(uint16_t)(a_year * a_year)) result = (uint16_t)(found + 1);
done:
  FRAME_LEAVE();
  return result;
}

/* Aim the mass driver of the selected planet: the packets it builds go there at this speed. */
static void aim_speed(uint16_t speed)
{
  uint16_t *target = &cursor_planet()->driver_target;
  *target = (uint16_t)((*target & ~ROUTE_WARP_MASK) | ((uint16_t)(speed - ROUTE_WARP_BASE) << ROUTE_WARP_SHIFT & ROUTE_WARP_MASK));
}
static void aim_at(uint16_t planet_id_and_1)
{
  uint16_t *target = &cursor_planet()->driver_target;
  *target = (uint16_t)((*target & ~PLANET_ROUTE_TARGET_MASK) | (planet_id_and_1 & PLANET_ROUTE_TARGET_MASK));
}
static void store_selected_planet(void) { CALL(planet_record_io, 0xffff, DS_CURSOR_PLANET); }

enum { PACKETS_AT_ONCE = 7, RESOURCES_PER_PACKET = 5, MINERALS_PER_PACKET = 70 };
enum { FORT_NEEDS = 10, STATION_NEEDS = 1000 }; /* a starbase that has less of a mineral is short of it */
static int32_t minerals_needed(const struct Planet *planet) { return is_fort(planet) ? FORT_NEEDS : STATION_NEEDS; }

/* Queue packets with what one own planet has too much of and the other needs. True when there are any. */
static bool throw_to_own_base(uint32_t from, uint32_t to, int16_t packets, int16_t two_at)
{
  const struct Planet *giver = FAR_AT(struct Planet, from), *taker = FAR_AT(struct Planet, to);
  struct PlanetNeeds *needs = planet_needs(taker->id);
  int32_t needed = minerals_needed(taker);
  bool queued = false;
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) {
    if ((int32_t)taker->surface_cargo[kind] >= needed || (int32_t)giver->surface_cargo[kind] <= SPARE_MINERALS) continue;
    int16_t count = packets > PACKETS_AT_ONCE ? PACKETS_AT_ONCE : packets;
    CALL(queue_production, PROD_PACKET_IRONIUM + kind, count, PROD_CLASS_PLANET, QUEUE_FRONT);
    packets = diff16((uint16_t)packets, (uint16_t)count);
    needs->minerals &= (uint8_t)~(1 << kind);
    queued = true;
  }
  if (queued) {
    int16_t speed = (int16_t)driver_warp(from, two_at), other = (int16_t)driver_warp(to, two_at);
    aim_speed((uint16_t)(other > speed ? speed : other));
    aim_at((uint16_t)(taker->id + 1));
    store_selected_planet();
  }
  return queued;
}

/* Work out how much a planet can throw at an enemy (that is the packet_load) and choose the target; 0 = none. The minerals that the production
 * queue needs are taken off the budget. *spare = the kT that are left. */
static uint32_t choose_enemy_planet(uint32_t from, int32_ua *budget, const int32_ua *cost, int32_t *spare)
{
  enum { MINERALS_KEPT = 210, RESOURCES_KEPT = 5, LOAD_MIN = 150 };
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) budget[kind] = sub32(budget[kind], cost[kind]);
  *spare = sub32(add32(add32(budget[CARGO_BORANIUM], budget[CARGO_GERMANIUM]), budget[CARGO_IRONIUM]), MINERALS_KEPT);
  int16_t half = (int16_t)idiv32(budget[MINERAL_COUNT], 2);
  int32_t load = diff16((uint16_t)half, RESOURCES_KEPT) / RESOURCES_PER_PACKET * MINERALS_PER_PACKET;
  *packet_load() = load > *spare ? *spare : load;
  return *spare > LOAD_MIN ? CALL(nearest_planet_that, ARG32(from), ARG32(FN_cb_packet_target)) : 0;
}

/* Queue as many packets as it takes to kill the colonists of a foreign planet, of the minerals there are most of. */
static void throw_at_enemy(uint32_t from, uint32_t to, int32_ua *budget, int32_t spare, int16_t two_at)
{
  const struct Planet *thrower = FAR_AT(struct Planet, from), *target = FAR_AT(struct Planet, to);
  int16_t packets[MINERAL_COUNT] = {0, 0, 0};
  uint16_t catch_speed = has_starbase(target) ? driver_warp(to, two_at) : 0;
  uint16_t speed = (uint16_t)(CALL16(planet_mass_driver_warp, ARG32(from), (uint16_t)(rt_bp + two_at)) + PACKET_OVERSPEED);
  Fp80 a_year = fp80_from_i32((int16_t)(uint16_t)(speed * speed));
  Fp80 distance = planets_apart(thrower->id, target->id);
  int32_t load = deadly_load(target, speed, catch_speed, true);
  if (load > spare) load = spare;
  /* a packet that is too fast for the driver loses a part every year */
  Fp80 loss = constant(BP_LOCAL(uint16_ua, two_at) != 0 ? DS_LOSS_TWO_DRIVERS : DS_LOSS_ONE_DRIVER);
  load = fp80_to_i32_ftol(fp80_mul(crt_pow_34_0d84(loss, fp80_div(distance, a_year)), fp80_from_i32(load)));
  for (; load > 0; load = sub32(load, MINERALS_PER_PACKET)) {
    uint16_t kind = largest_mineral(budget);
    packets[kind]++;
    budget[kind] = sub32(budget[kind], MINERALS_PER_PACKET);
  }
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++)
    if (packets[kind] > 0) CALL(queue_production, PROD_PACKET_IRONIUM + kind, packets[kind], PROD_CLASS_PLANET, QUEUE_FRONT);
  aim_speed(speed);
  aim_at((uint16_t)(target->id + 1));
  store_selected_planet();
  *planet_marks(target->id) |= MARK_PACKET_COMING;
  uint8_t *marks = planet_marks(thrower->id);
  if (extF80_lt(a_year, distance)) *marks |= MARK_AIMED;
  *marks &= (uint8_t)~MARK_EXPLORED;
}

/* Now and then a planet throws a packet into the unknown, to see what it flies over. True when one was queued.
 * found_at: the local of the frame with the planet to explore, plus 1. Two bugs of the original are kept: a planet that is aimed already uses what an
 * earlier planet found (or what the stack held), and the marks that are looked at and set are those of the planet after the one found. */
static bool explore_by_packet(uint32_t from, int16_t found_at, int16_t two_at)
{
  enum { DIRECTIONS_DRAWN = 7, NOT_FOUND = 0xffff };
  uint8_t *marks = planet_marks(FAR_AT(struct Planet, from)->id);
  bool aimed = (*marks & MARK_AIMED) != 0, queued = false;
  if ((*marks & MARK_EXPLORED) != 0 && !aimed) {
    *marks &= (uint8_t)~MARK_EXPLORED;
    return false;
  }
  uint16_ua *found = &BP_LOCAL(uint16_ua, found_at);
  if (!aimed) {
    uint16_t direction = CALL16(random_below, DIRECTIONS_DRAWN);
    if ((*marks & MARK_DIRECTION) == direction) direction++; /* not the same way twice */
    *marks = (uint8_t)((*marks & ~MARK_DIRECTION) | (direction & MARK_DIRECTION));
    *found = CALL16(ai4_planet_to_explore, ARG32(from), *marks & MARK_DIRECTION);
    if (*found == NOT_FOUND) return false;
  }
  uint8_t *target_marks = planet_marks(*found);
  if ((*target_marks & MARK_PACKET_COMING) == 0 && CALL16(queue_exploring_packet, ARG32(from)) != 0) {
    *target_marks |= MARK_PACKET_COMING;
    *marks = (uint8_t)((*marks & ~MARK_EXPLORED) | ((*marks & MARK_AIMED) == 0 ? MARK_EXPLORED : 0));
    queued = true;
  } else {
    *marks &= (uint8_t)~MARK_EXPLORED;
  }
  aim_speed((uint16_t)(CALL16(planet_mass_driver_warp, ARG32(from), (uint16_t)(rt_bp + two_at)) + PACKET_OVERSPEED));
  if ((*marks & MARK_AIMED) == 0) aim_at(*found);
  else *marks &= (uint8_t)~MARK_AIMED;
  store_selected_planet();
  return queued;
}

static bool may_attack(void)
{
  uint16_t level = ai_level();
  return level > PLAYER_AI_LEVEL_1 || (level == PLAYER_AI_LEVEL_1 && CALL16(random_below, 3) == 0);
}

/* ai4_throw_packets: let every own planet with a starbase build and aim mineral packets.
 * Tag: 21:0x123e FUN_10a0_123e, FAR CDECL (no arguments); no result.
 * A fort with minerals to spare supplies a starbase that is short of them; else the packet goes at an enemy planet that it can wipe out, or it
 * explores. */
DECOMP(21, 0x123e, ai4_throw_packets, FAR_CDECL)
void ai4_throw_packets(void)
{
  enum { FRAME = 392, CHOICES_AT = -256, BUDGET_AT = -282, COST_AT = -298, TWO_AT = -308, FOUND_AT = -314 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (int16_t n = 0; n < (int16_t)g_object_ptr_count; n++) {
    uint32_t at = own_planet_entry((uint16_t)n);
    if (at == 0) break;
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (!has_starbase(planet)) continue;
    int32_ua *budget = &BP_LOCAL(int32_ua, BUDGET_AT), *cost = &BP_LOCAL(int32_ua, COST_AT);
    bool queued = false, aimed = (*planet_marks(planet->id) & MARK_AIMED) != 0;
    CALL(select_object, OBJECT_PLANET, planet->id);
    CALL(production_open_queue, (uint16_t)(rt_bp + CHOICES_AT));
    CALL(planet_budget, ARG32(at), (uint16_t)(rt_bp + BUDGET_AT));
    CALL(queue_cost, ARG32(at), (uint16_t)(rt_bp + COST_AT));

    uint32_t target = 0;
    if (!aimed && is_fort(planet)) {
      const uint32_ua *minerals = planet->surface_cargo;
      if ((int32_t)minerals[0] > SPARE_MINERALS || (int32_t)minerals[1] > SPARE_MINERALS || (int32_t)minerals[2] > SPARE_MINERALS) {
        int16_t packets = (int16_t)idiv32(budget[MINERAL_COUNT], 2) / RESOURCES_PER_PACKET;
        if (packets >= PACKETS_AT_ONCE) target = CALL(nearest_planet_that, ARG32(at), ARG32(FN_cb_base_needs_minerals));
        if (target != 0) queued = throw_to_own_base(at, target, packets, TWO_AT);
      }
    }
    if (target == 0) {
      int32_t spare = 0;
      if (!aimed && may_attack()) target = choose_enemy_planet(at, budget, cost, &spare);
      if (target != 0) {
        throw_at_enemy(at, target, budget, spare, TWO_AT);
        queued = true;
      } else {
        queued = explore_by_packet(at, FOUND_AT, TWO_AT);
      }
    }
    CALL(production_close_queue, queued);
  }
  FRAME_LEAVE();
}

/* ---- the designs ---- */

/* The parts of the designs for 18:0x0000 (create_design_in_slot): lists in the code segment from 21:0x10c8 on, found by the offsets in the word table at
 * 21:0x11f5. The best part of a kind is taken, so a design gets better with the technology. */
enum { PARTS_CS_AT = 4296 };
static const uint16_t parts_offsets[] = {
  0, 7, 14, 21, 28, 35, 42, 49, 56, 63,           /* destroyers */
  70, 75,                                         /* privateers */
  80,                                             /* frigate */
  84, 91,                                         /* B-52 bombers */
  98, 109,                                        /* bombers: battleship, Nubian */
  122, 129, 136, 143, 150, 157, 164, 171, 178,    /* cruisers */
  185, 196, 207, 218, 229, 240, 251,              /* battleships */
  262, 275, 288                                   /* Nubians */
};
enum {
  PARTS_DESTROYER = 0, PARTS_DESTROYERS = 10, PARTS_DESTROYER_B = 5, PARTS_PRIVATEER = 10, PARTS_PRIVATEER_B = 11, PARTS_FRIGATE = 12, PARTS_B52 = 13,
  PARTS_B52_NEWER = 14, PARTS_BATTLESHIP_BOMBER = 15, PARTS_NUBIAN_BOMBER = 16, PARTS_CRUISER = 17, PARTS_CRUISERS = 9, PARTS_BATTLESHIP = 26,
  PARTS_BATTLESHIPS = 7, PARTS_BATTLESHIP_BIG = 29, PARTS_NUBIAN = 33
};
static bool make_design(uint16_t slot, uint16_t hull, uint16_t parts)
{
  return CALL16(create_design_in_slot, slot, hull, PARTS_CS_AT + parts_offsets[parts], SEG_SEL(21)) != 0;
}
/* Try lists drawn from `count` ones until a design can be made. Every failure leaves out the last one of them, not the one that failed. */
static bool make_some_design(uint16_t slot, uint16_t hull, uint16_t first_parts, int16_t count)
{
  for (; count > 0; count--) {
    uint16_t drawn = CALL16(random_below, count);
    if (make_design(slot, hull, (uint16_t)(first_parts + drawn))) return true;
  }
  return false;
}
/* Is the design in this slot in use, and more than `turns` turns old? */
static bool design_older_than(uint16_t slot, uint16_t turns)
{
  return !design_free(slot) && (uint16_t)(own_ship_design(slot)->turn_designed + turns) < g_current_turn;
}
/* The second slot of a pair is filled when the first design has been there for some turns. */
static bool time_for_second(uint16_t first, uint16_t second, uint16_t turns) { return design_free(second) && design_older_than(first, turns); }

/* The four designs of a generation of warships: from the bigger fighter down, Nubians and battleships as far as they can be made, else cruisers. */
static void make_warship_group(uint16_t first)
{
  enum { CRUISERS_PER_SLOT = 3 };
  int16_t slot = (int16_t)(first + GROUP_BIG);
  if (make_some_design((uint16_t)slot, HULL_NUBIAN, PARTS_NUBIAN, 3)) slot--;
  if (make_some_design((uint16_t)slot, HULL_BATTLESHIP, PARTS_BATTLESHIP_BIG, 4)) slot--;
  if (make_some_design((uint16_t)slot, HULL_BATTLESHIP, PARTS_BATTLESHIP, 3)) slot--;
  int16_t choices = (int16_t)((first - slot + CRUISERS_PER_SLOT) * CRUISERS_PER_SLOT); /* the first cruiser may be any that a later slot could have */
  uint16_t cruiser = (uint16_t)(PARTS_CRUISER + PARTS_CRUISERS - choices);
  for (; slot >= (int16_t)first; slot--) {
    make_some_design((uint16_t)slot, HULL_CRUISER, cruiser, choices);
    choices = CRUISERS_PER_SLOT;
    cruiser = (uint16_t)(slot - 1 == first ? PARTS_CRUISER : PARTS_CRUISER + CRUISERS_PER_SLOT);
  }
  uint16_t bomber = (uint16_t)(first + GROUP_BOMBER);
  if (make_design(bomber, HULL_NUBIAN, PARTS_NUBIAN_BOMBER) || make_design(bomber, HULL_BATTLESHIP, PARTS_BATTLESHIP_BOMBER)) return;
  if (!make_design(bomber, HULL_B52_BOMBER, PARTS_B52_NEWER)) make_design(bomber, HULL_B52_BOMBER, PARTS_B52);
}

/* ai4_create_designs: fill the free ship design slots of the player as the game goes on and technology allows.
 * Tag: 21:0x2c74 FUN_10a0_2c74, FAR CDECL (no arguments); no result. The first design of the game gives way to a frigate that lays mines. */
DECOMP(21, 0x2c74, ai4_create_designs, FAR_CDECL)
void ai4_create_designs(void)
{
  enum { FRAME = 144, COPY_AT = -142, MINELAYER_TURN = 5, FREIGHTER_TURN = 20, ESCORT_TURN = 30, EARLY_ESCORT_UNTIL = 75, WARSHIP_TURN = 40, GUARD_TURN = 30,
         SECOND_AFTER = 20, SECOND_WARSHIPS_AFTER = 30 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct ShipDesign *minelayer = own_ship_design(SLOT_MINELAYER);
  if (!design_free(SLOT_MINELAYER) && minelayer->hull != HULL_FRIGATE && ai_level() > PLAYER_AI_LEVEL_1 && minelayer->total_remaining == 0 &&
      g_current_turn > MINELAYER_TURN)
    drop_design(SLOT_MINELAYER, COPY_AT);
  if (design_free(SLOT_MINELAYER)) make_design(SLOT_MINELAYER, HULL_FRIGATE, PARTS_FRIGATE);

  if (design_free(SLOT_ESCORT) && g_current_turn > ESCORT_TURN) {
    if (g_current_turn > EARLY_ESCORT_UNTIL || !make_design(SLOT_ESCORT, HULL_DESTROYER, PARTS_DESTROYER))
      make_some_design(SLOT_ESCORT, HULL_DESTROYER, PARTS_DESTROYER, 5);
  }
  if (time_for_second(SLOT_ESCORT, SLOT_ESCORT + 1, SECOND_AFTER)) {
    if (g_current_turn > EARLY_ESCORT_UNTIL || !make_design(SLOT_ESCORT + 1, HULL_DESTROYER, PARTS_DESTROYER_B))
      make_some_design(SLOT_ESCORT + 1, HULL_DESTROYER, PARTS_DESTROYER_B, 5);
  }
  if (design_free(SLOT_FREIGHTER) && g_current_turn > FREIGHTER_TURN) make_design(SLOT_FREIGHTER, HULL_PRIVATEER, PARTS_PRIVATEER);
  if (time_for_second(SLOT_FREIGHTER, SLOT_FREIGHTER + 1, SECOND_AFTER)) make_design(SLOT_FREIGHTER + 1, HULL_PRIVATEER, PARTS_PRIVATEER_B);

  for (uint16_t group = 0; group < WARSHIP_GROUPS; group++) {
    uint16_t first = (uint16_t)(SLOT_WARSHIP + group * WARSHIP_GROUP);
    if (design_free(first) && ((group == 0 && g_current_turn > WARSHIP_TURN) || design_older_than(SLOT_WARSHIP, SECOND_WARSHIPS_AFTER)))
      make_warship_group(first);
  }
  for (uint16_t slot = SLOT_GUARD; slot <= SLOT_LAST; slot++) {
    if (!design_free(slot) || !((slot == SLOT_GUARD && g_current_turn > GUARD_TURN) || design_older_than(SLOT_GUARD, SECOND_AFTER))) continue;
    if (make_some_design(slot, HULL_BATTLESHIP, PARTS_BATTLESHIP, PARTS_BATTLESHIPS)) continue;
    if (make_some_design(slot, HULL_CRUISER, PARTS_CRUISER, PARTS_CRUISERS)) continue;
    make_some_design(slot, HULL_DESTROYER, PARTS_DESTROYER, PARTS_DESTROYERS);
  }
  FRAME_LEAVE();
}

/* ---- the orders for the fleets ---- */

/* A freighter at a foreign planet without a starbase: beam its colonists down, then go home. */
static void invade_planet(uint32_t fleet, const struct Planet *planet, int16_t waypoint_at)
{
  const struct Fleet *freighter = FAR_AT(struct Fleet, fleet);
  struct Waypoint *landing = &BP_LOCAL(struct Waypoint, waypoint_at);
  selected_fleet_io(freighter->id);
  memset(landing, 0, sizeof *landing);
  set_target(landing, WAYPOINT_TARGET_PLANET, planet->id, planet_position(planet->id));
  landing->flags |= WAYPOINT_TASK_TRANSPORT;
  landing->cargo_orders[CARGO_COLONISTS] = ORDER_UNLOAD_ALL << ORDER_TYPE_SHIFT;
  select_fleet(freighter);
  bool is_there = selected_waypoint(0)->target_id == planet->id && target_kind(selected_waypoint(0)) == WAYPOINT_TARGET_PLANET;
  *selected_waypoint(is_there ? 0 : 1) = *landing;
  selected_fleet_io(STORE_SELECTED);
  CALL(send_fleet_to_refuel, ARG32(fleet), 0);
  selected_fleet_io(freighter->id);
}

/* The planet where a freighter goes next, 0 = it stays. */
static uint32_t next_freighter_planet(uint32_t fleet, uint32_t at, uint32_t needs, int16_t waypoint_at)
{
  enum { MANY_COLONISTS = 2000, FREIGHTER_LOAD = 1000 };
  const struct Fleet *freighter = FAR_AT(struct Fleet, fleet);
  const struct Planet *planet = FAR_AT(struct Planet, at);
  bool loaded = false;
  if (planet->owner == g_current_player) {
    loaded = colonists_of(planet) > MANY_COLONISTS;
    move_colonists(freighter, loaded ? FREIGHTER_LOAD : -FREIGHTER_LOAD);
  } else if (planet->owner == OWNER_NONE || is_alternate_reality(planet->owner) || has_starbase(planet)) {
    loaded = (int32_t)freighter->cargo[CARGO_COLONISTS] > 0;
  } else {
    invade_planet(fleet, planet, waypoint_at);
  }
  if (!loaded) return CALL(nearest_planet_that, ARG32(at), ARG32(FN_cb_planet_spares_colonists));
  uint32_t target = CALL(nearest_planet_that, ARG32(at), ARG32(FN_cb_planet_needs_colonists));
  if (target == 0) target = CALL(nearest_planet_that, ARG32(at), ARG32(FN_cb_planet_takes_colonists));
  if (target != 0) {
    count_up(&needs_in(needs, FAR_AT(struct Planet, target)->id)->flags, NEEDS_FREIGHT, NEEDS_FREIGHT_ONE);
  } else if (planet->owner == g_current_player) {
    move_colonists(freighter, -FREIGHTER_LOAD);
    count_up(&needs_in(needs, planet->id)->flags, NEEDS_WAITING, NEEDS_WAITING_ONE);
  }
  return target;
}

/* ai4_order_freighter: load or unload a freighter with colonists and send it on.
 * Tag: 21:0x23d0 FUN_10a0_23d0, FAR CDECL (fleet: far pointer, needs: far pointer to the PlanetNeeds of planet 0); no result.
 * From an own planet with more than 200000 colonists it takes some to a planet with room for them; an empty one goes to a planet that has many.
 * One in deep space goes to the nearest planet. */
DECOMP(21, 0x23d0, ai4_order_freighter, FAR_CDECL)
void ai4_order_freighter(uint32_t fleet, uint32_t needs)
{
  enum { FRAME = 42, WAYPOINT_AT = -42, FOUND_AT = -24 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *freighter = FAR_AT(struct Fleet, fleet);
  uint32_t target = 0, at = CALL(planet_by_id, freighter->planet_id);
  if (at != 0) target = next_freighter_planet(fleet, at, needs, WAYPOINT_AT);
  else if (CALL16(find_nearest_object, freighter->x, freighter->y, NEAREST_PLANETS | NEAREST_NO_SECOND_ROUND, (uint16_t)(rt_bp + FOUND_AT)) != 0)
    target = CALL(planet_by_id, BP_LOCAL(struct NearestHit, FOUND_AT).planet);
  if (target != 0) {
    struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, WAYPOINT_AT);
    uint16_t target_id = FAR_AT(struct Planet, target)->id;
    memset(waypoint, 0, sizeof *waypoint);
    set_target(waypoint, WAYPOINT_TARGET_PLANET, target_id, planet_position(target_id));
    set_task_and_warp(waypoint, WAYPOINT_TASK_NONE, CALL16(fleet_best_warp, ARG32(fleet), 1));
    if (CALL16(set_fleet_destination, ARG32(fleet), (uint16_t)(rt_bp + WAYPOINT_AT), 0) != 0) freighter->flags |= FLEET_FLAG_ORDERED;
  }
  FRAME_LEAVE();
}

/* Does the fleet have a target that it should keep? waypoint_at: the local for a copy of its next waypoint. */
static bool keeps_target(const struct Fleet *fleet, int16_t waypoint_at)
{
  enum { NEAR_SQUARED = 250 * 250 };
  if (!has_next_waypoint(fleet)) return false;
  struct Waypoint *next = &BP_LOCAL(struct Waypoint, waypoint_at);
  *next = *waypoint_of(fleet, 1);
  int32_t distance = (int32_t)CALL(distance_squared, fleet->x, fleet->y, next->x, next->y);
  if (target_kind(next) == WAYPOINT_TARGET_FLEET) return distance <= NEAR_SQUARED;
  if (target_kind(next) != WAYPOINT_TARGET_PLANET) return false;
  uint32_t at = CALL(planet_by_id, next->target_id);
  if (at == 0) return true;
  const struct Planet *planet = FAR_AT(struct Planet, at);
  if (planet->owner != OWNER_NONE && (planet->owner != g_current_player || has_starbase(planet))) return true;
  return planet->turn != g_current_turn;
}
static bool dice_below(int16_t chance) { return CALLS(random_below, 10) < chance; } /* out of 10 */

/* What a warfleet at a planet does next. */
enum { WARFLEET_STAYS, WARFLEET_ATTACKS, WARFLEET_RETREATS };
/* fighters: the ships, the bigger ones count twice. The harder kinds of computer player attack with some luck before the fleet has the size it should
 * have. The original reads the limits that the other kinds of player set (g_ai_threshold_0 and on), not its own (g_ai_threshold2_0_maybe). */
static uint16_t warfleet_decision(uint32_t fleet, const struct Planet *planet, int16_t fighters, int16_t bombers)
{
  enum { MANY_FIGHTERS = 120, SOME_FIGHTERS = 60 };
  bool own = planet->owner == g_current_player, hard = ai_level() > PLAYER_AI_LEVEL_1;
  uint16_t otherwise = own ? WARFLEET_STAYS : WARFLEET_RETREATS;
  if (own) {
    if (g_ai_threshold_0 <= fighters && g_ai_threshold_2 <= bombers) return WARFLEET_ATTACKS;
    if (!hard || (g_ai_threshold_0 * 2 >= fighters && fighters < SOME_FIGHTERS)) return otherwise;
    if (dice_below(5)) return WARFLEET_ATTACKS;
  } else {
    if (g_ai_threshold_1 <= fighters && g_ai_threshold_3 <= bombers) return planet->owner == OWNER_NONE ? WARFLEET_ATTACKS : WARFLEET_STAYS;
    CALL(clear_fleet_task, ARG32(fleet), 0);
    if (!hard) return otherwise;
    if (g_ai_threshold_0 * 2 < fighters && dice_below(5)) return WARFLEET_ATTACKS;
  }
  if (g_ai_threshold_0 * (own ? 3 : 4) < fighters && dice_below(7)) return WARFLEET_ATTACKS;
  return fighters > MANY_FIGHTERS && dice_below(7) ? WARFLEET_ATTACKS : otherwise;
}

/* ai4_order_warfleet: send a fleet of warships and bombers to a planet to attack, or back to a starbase to gather more ships.
 * Tag: 21:0x32aa FUN_10a0_32aa, FAR CDECL (fleet: far pointer); no result. Without a planet to go to it follows a foreign fleet. */
DECOMP(21, 0x32aa, ai4_order_warfleet, FAR_CDECL)
void ai4_order_warfleet(uint32_t fleet)
{
  enum { FRAME = 26, WAYPOINT_AT = -26, ENEMY_RANGE = 450, ORDER_WARP = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *warfleet = FAR_AT(struct Fleet, fleet);
  if (keeps_target(warfleet, WAYPOINT_AT)) goto done;
  uint16_t fighters = 0, bombers = 0;
  for (uint16_t first = SLOT_WARSHIP; first < SLOT_GUARD; first += WARSHIP_GROUP) {
    const uint16_ua *ships = &warfleet->ship_count[first];
    fighters = (uint16_t)(fighters + ships[0] + ships[1] + 2 * ships[GROUP_BIG]);
    bombers = (uint16_t)(bombers + ships[GROUP_BOMBER]);
  }
  warfleet->flags |= FLEET_FLAG_ORDERED;
  select_fleet(warfleet);
  if (warfleet->planet_id == PLANET_NONE) {
    CALL(send_fleet_to_enemy_planet, ARG32(fleet), ENEMY_RANGE);
    goto done;
  }
  uint32_t at = CALL(planet_by_id, warfleet->planet_id), target = 0;
  uint16_t decision = warfleet_decision(fleet, FAR_AT(struct Planet, at), (int16_t)fighters, (int16_t)bombers);
  if (decision == WARFLEET_STAYS) goto done;
  if (decision == WARFLEET_RETREATS) {
    target = CALL(nearest_planet_that, ARG32(at), ARG32(FN_cb_own_planet_with_starbase));
  } else {
    target = planet_to_attack(at);
  }
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, WAYPOINT_AT);
  if (target != 0) {
    uint16_t id = FAR_AT(struct Planet, target)->id;
    planet_info(id)->attack_worth |= WORTH_TAKEN;
    set_target(waypoint, WAYPOINT_TARGET_PLANET, id, planet_position(id));
  } else {
    target = CALL(nearest_fleet_that, ARG32(fleet), ARG32(FN_cb_owner_not_current_player));
    if (target == 0) goto done;
    set_target(waypoint, WAYPOINT_TARGET_FLEET, FAR_AT(struct Fleet, target)->id, FAR_AT(struct Fleet, target)->xy);
  }
  set_task_and_warp(waypoint, WAYPOINT_TASK_NONE, ORDER_WARP);
  CALL(set_fleet_destination, ARG32(fleet), (uint16_t)(rt_bp + WAYPOINT_AT), 0);
done:
  FRAME_LEAVE();
}

/* ---- the turn ---- */

/* The frame of ai4_turn: what the functions it calls fill in. */
enum {
  TURN_FRAME = 290, OLD_COPY_AT = -274, MINES_WAYPOINT_AT = -150 /* overlaps the end of the copy */, TURN_COST_AT = -132, TURN_BUDGET_AT = -116,
  STALE_AT = -100, CHOSEN_AT = -84, NEWEST_FREIGHTER_AT = -36, NEWEST_GUARD_AT = -34, NEWEST_ESCORT_AT = -32, DESIGN_STATE_AT = -30
};
/* What the parts of the turn hand on to each other. */
struct Ai4Turn {
  int16_t guard_size;     /* ships that a guard or escort should have, half of it: grows with the game */
  uint16_t design_age;    /* designs older than this are given up */
  uint16_t loop_rest;     /* see note_own_warfleet */
  int16_t escort, guard, freighter, generation; /* the newest designs, and the newer generation of warships; -1 = none */
  int32_t freighters;     /* number of ships */
  int16_t minelayers, minelayer_fleets, guard_fleets, warfleets, small_warfleets;
  uint32_t own_fleets, enemy_fleets; /* chains of warfleets and of all foreign fleets */
  uint32_t needs;         /* where the walk through the fleets writes the PlanetNeeds */
};

static bool is_stale(uint16_t slot) { return NEAR_AT(uint8_t, rt_bp + STALE_AT + slot) != 0; }
static void set_stale(uint16_t slot, uint8_t stale) { NEAR_AT(uint8_t, rt_bp + STALE_AT + slot) = stale; }

static int16_t wanted_guard_size(void)
{
  uint16_t size = 1;
  if (g_current_turn > 50) size = (uint16_t)((g_current_turn - 50) / 10 + 1);
  if (g_current_turn > 100) size = (uint16_t)(size + (g_current_turn - 100) / 10 * (g_current_turn / 100));
  return (int16_t)size;
}
static uint16_t design_lifetime(void)
{
  if (g_current_turn < 120) return 50;
  if (g_current_turn < 200) return 70;
  return g_current_turn < 400 ? 100 : 300;
}

/* Give up designs that have aged and have no ships; mark the others as stale. The newest of each kind stays. */
static void retire_pairs(struct Ai4Turn *turn)
{
  const uint16_t stale = (uint16_t)(rt_bp + STALE_AT);
  CALL(design_range_summary_maybe, SLOT_ESCORT, SLOT_ESCORT + 1, turn->design_age, (uint16_t)(rt_bp + NEWEST_ESCORT_AT), stale);
  turn->escort = BP_LOCAL(int16_ua, NEWEST_ESCORT_AT);
  set_stale((uint16_t)turn->escort, 0);
  CALL(design_range_summary_maybe, SLOT_GUARD, SLOT_LAST, turn->design_age, (uint16_t)(rt_bp + NEWEST_GUARD_AT), stale);
  turn->guard = BP_LOCAL(int16_ua, NEWEST_GUARD_AT);
  set_stale((uint16_t)turn->escort, 0); /* a bug of the original: the guard is meant */
  turn->freighters = CALLS(design_range_summary_maybe, SLOT_FREIGHTER, SLOT_FREIGHTER + 1, turn->design_age, (uint16_t)(rt_bp + NEWEST_FREIGHTER_AT), stale);
  turn->freighter = BP_LOCAL(int16_ua, NEWEST_FREIGHTER_AT);
  set_stale((uint16_t)turn->freighter, 0);
}
/* The same for the two generations of warships. The first slot of a generation tells its age, so it stays as long as another one does. */
static void retire_warships(struct Ai4Turn *turn)
{
  turn->generation = NO_SLOT;
  for (uint16_t group = 0; group < WARSHIP_GROUPS; group++) {
    uint16_t first = (uint16_t)(SLOT_WARSHIP + group * WARSHIP_GROUP);
    if (!design_free(first) && (uint16_t)(g_current_turn - own_ship_design(first)->turn_designed) > turn->design_age) {
      bool all_dropped = true;
      uint16_t slot;
      for (slot = (uint16_t)(first + WARSHIP_GROUP - 1); slot >= first; slot--) {
        if (design_free(slot)) continue;
        if (own_ship_design(slot)->total_remaining == 0 && (all_dropped || slot != first)) {
          drop_design(slot, OLD_COPY_AT);
        } else {
          set_stale(slot, 1);
          all_dropped = false;
        }
      }
      turn->loop_rest = slot;
    }
    if (!design_free(first) && (turn->generation == NO_SLOT || own_ship_design((uint16_t)(SLOT_WARSHIP + turn->generation * WARSHIP_GROUP))->turn_designed <
                                                                   own_ship_design(first)->turn_designed))
      turn->generation = (int16_t)group;
  }
}
/* Take the ships of up to two designs out of mixed fleets. */
static void split_off(uint16_t slot, uint16_t other_slot)
{
  uint8_t *chosen = &BP_LOCAL(uint8_t, CHOSEN_AT);
  memset(chosen, 0, SHIP_DESIGNS_PER_PLAYER);
  chosen[slot] = chosen[other_slot] = 2;
  CALL(split_fleets_by_design_maybe, (uint16_t)(rt_bp + CHOSEN_AT));
}

/* Work out what the planets need, and count down the packets on their way. */
static void note_planets(struct Ai4Turn *turn)
{
  enum { ESTIMATE_PER_SIZE = 250, LARGEST_SIZE = 6 };
  turn->needs = needs_table();
  memset(FAR_AT(uint8_t, turn->needs), 0, (uint16_t)(g_planet_count_in_game * sizeof(struct PlanetNeeds)));
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *planet = FAR_REC(struct Planet, g_planet_table_segment_maybe, g_planet_table + n * sizeof(struct Planet));
    uint8_t *marks = planet_marks(planet->id);
    struct PlanetNeeds *needs = planet_needs(planet->id);
    /* a bug of the original: from here on the needs of the last planet are taken for the table, so what the fleets note lands too far on */
    turn->needs = MK_FP(FP_SEG(turn->needs), FP_OFF(needs_table()) + planet->id * sizeof(struct PlanetNeeds));
    if ((*marks & MARK_PACKET_COMING) != 0) *marks = (uint8_t)(*marks - MARK_PACKET_TURN);
    if (planet->owner == g_current_player) {
      if (!has_starbase(planet)) continue;
      for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++)
        if ((int32_t)planet->surface_cargo[kind] < minerals_needed(planet)) needs->minerals |= (uint8_t)(1 << kind);
    } else if (planet->owner != OWNER_NONE) {
      uint16_t size = (uint16_t)((planet->population_estimate_maybe & POPULATION_ESTIMATE_MASK) / ESTIMATE_PER_SIZE + 1);
      if (size > LARGEST_SIZE) size = LARGEST_SIZE;
      planet_info(planet->id)->attack_worth = (uint8_t)(size + has_starbase(planet));
      planet_info(planet->id)->fleet_bound = 1;
    }
  }
}

static bool has_ships(const struct Fleet *fleet, uint16_t first, uint16_t last)
{
  for (uint16_t slot = first; slot <= last; slot++)
    if (fleet_ships(fleet, slot) > 0) return true;
  return false;
}
static bool is_guard(const struct Fleet *fleet) { return has_ships(fleet, SLOT_GUARD, SLOT_LAST); }
static bool is_freighter(const struct Fleet *fleet) { return has_ships(fleet, SLOT_FREIGHTER, SLOT_FREIGHTER + 1); }
/* The slot of the first escort or warship in a fleet, SLOT_GUARD when it has none. */
static uint16_t first_warship(const struct Fleet *fleet)
{
  uint16_t slot = SLOT_ESCORT;
  while (slot < SLOT_GUARD && fleet_ships(fleet, slot) <= 0) slot++;
  return slot;
}

/* A bug of the original is kept: to tell warfleets from escorts it does not look at the ships, but at a variable left over from other loops (the slot
 * where retire_warships stopped, or the limit for the bombers). */
static void note_own_warfleet(struct Ai4Turn *turn, struct Fleet *fleet, uint32_t at)
{
  fleet->next = turn->own_fleets;
  turn->own_fleets = at;
  if ((int16_t)turn->loop_rest <= SLOT_ESCORT + 1 || (!heads_for_planet(fleet) && fleet->planet_id == PLANET_NONE)) {
    turn->small_warfleets++;
    return;
  }
  struct PlanetInfo *info = planet_info(heads_for_planet(fleet) ? waypoint_of(fleet, 1)->target_id : fleet->planet_id);
  if (info->attack_worth != 0) info->attack_worth |= WORTH_TAKEN;
  turn->warfleets++;
}
/* Count the fleets, chain them, and note the planets they are bound for. */
static void note_fleets(struct Ai4Turn *turn)
{
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (g_colonize_states_noted == 0) CALL(nearest_planet_to_colonize, ARG32(at), 0);
    if (fleet->owner != g_current_player) {
      fleet->next = turn->enemy_fleets;
      turn->enemy_fleets = at;
      continue;
    }
    if (is_guard(fleet)) {
      turn->guard_fleets++;
      continue;
    }
    if (fleet_ships(fleet, SLOT_MINELAYER) > 0) {
      turn->minelayer_fleets++;
      turn->minelayers = (int16_t)(uint16_t)(turn->minelayers + fleet_ships(fleet, SLOT_MINELAYER));
    }
    if (first_warship(fleet) < SLOT_GUARD) note_own_warfleet(turn, fleet, at);
    else if (is_freighter(fleet) && heads_for_planet(fleet) && (int32_t)fleet->cargo[CARGO_COLONISTS] > 0)
      count_up(&needs_in(turn->needs, waypoint_of(fleet, 1)->target_id)->flags, NEEDS_FREIGHT, NEEDS_FREIGHT_ONE);
  }
}

static bool only_stale_designs(const struct Fleet *fleet)
{
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++)
    if (fleet_ships(fleet, slot) > 0 && !is_stale(slot)) return false;
  return true;
}
/* A fleet of old ships is scrapped at an own planet, better at one with a starbase. False when it has to go on as it is. */
static bool retire_fleet(uint32_t at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (fleet->planet_id != PLANET_NONE) {
    uint32_t planet = CALL(planet_by_id, fleet->planet_id);
    if (planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player &&
        (has_starbase(FAR_AT(struct Planet, planet)) || CALL16(random_below, 5) == 0)) {
      scrap_fleet(fleet);
      return true;
    }
  }
  if (has_next_waypoint(fleet) && fleet->planet_id == PLANET_NONE) return true;
  return CALL16(send_fleet_to_refuel, ARG32(at), 0) != 0;
}

/* Note that a planet has a guard, and whether it is strong enough; designs soon to be given up do not count. */
static void note_guard(const struct Ai4Turn *turn, const struct Fleet *fleet)
{
  enum { SOON = 10 };
  uint16_t ships = 0;
  for (uint16_t slot = SLOT_GUARD; slot <= SLOT_LAST; slot++)
    if ((uint16_t)(g_current_turn - own_ship_design(slot)->turn_designed) < (uint16_t)(turn->design_age - SOON)) ships = (uint16_t)(ships + fleet->ship_count[slot]);
  if ((int16_t)ships <= 0) return;
  uint8_t *flags = &needs_in(turn->needs, fleet->planet_id)->flags;
  *flags = (uint8_t)((*flags & ~NEEDS_GUARD) | NEEDS_HAS_GUARD | ((int16_t)(uint16_t)(turn->guard_size * 2) > (int16_t)ships ? NEEDS_GUARD : 0));
}

/* Join another own fleet with ships of the designs `lowest` to `highest`. */
static bool join_fleet(uint32_t at, uint16_t lowest, uint16_t highest, int32_t near_limit, int32_t far_limit)
{
  return CALL16(follow_nearest_fleet_maybe, ARG32(at), lowest, highest, ARG32(near_limit), ARG32(far_limit)) != 0;
}
static void order_warships(const struct Ai4Turn *turn, uint32_t at)
{
  enum { JOIN_PERCENT = 75, JOIN_NEAR = 100, JOIN_FAR = 200 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  uint16_t slot = first_warship(fleet), lowest = SLOT_ESCORT, highest = SLOT_ESCORT + 1;
  if (fleet_ships(fleet, SLOT_ESCORT) <= 0) {
    CALL(ai4_order_warfleet, ARG32(at));
    lowest = slot < SLOT_WARSHIP + WARSHIP_GROUP ? SLOT_WARSHIP : SLOT_WARSHIP + WARSHIP_GROUP;
    highest = (uint16_t)(lowest + WARSHIP_GROUP - 1);
  } else if ((int16_t)(uint16_t)(fleet->ship_count[SLOT_ESCORT] * 2) >= turn->guard_size || has_next_waypoint(fleet)) {
    CALL(order_attack, ARG32(at), ARG32(turn->own_fleets), ARG32(turn->enemy_fleets), spares_computers());
  }
  if (fleet->waypoint_count == 1 && CALLS(random_below, 100) < JOIN_PERCENT) join_fleet(at, lowest, highest, JOIN_NEAR, JOIN_FAR);
}

static void order_colonizer(const struct Ai4Turn *turn, uint32_t at)
{
  enum { COLONISTS_ADDED = 250 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  uint16_t planet_id = CALL16(nearest_planet_to_colonize, ARG32(at), 0);
  if (planet_id == PLANET_NONE) {
    const struct Waypoint *here = waypoint_of(fleet, 0);
    if (target_kind(here) == WAYPOINT_TARGET_PLANET) needs_in(turn->needs, here->target_id)->flags |= NEEDS_NO_COLONIZER;
    return;
  }
  select_fleet(fleet);
  if (fleet->planet_id != PLANET_NONE) {
    CALL(planet_record_io, fleet->planet_id, DS_CURSOR_PLANET);
    if (cursor_planet()->owner == g_current_player) move_colonists(fleet, COLONISTS_ADDED);
  }
  if (CALL16(send_colonizer, ARG32(at), planet_id) != 0 && has_next_waypoint(fleet))
    planet_info(waypoint_of(fleet, 1)->target_id)->colonize_state = PLANET_COLONIZE_BOUND;
}

/* A minelayer that has nothing to do joins others when there are many of them, else it lays mines where it is or, when it is a big fleet, now and
 * then goes to another planet to do it there. */
static void order_minelayer(const struct Ai4Turn *turn, uint32_t at)
{
  enum { FLEETS_MANY = 55, FLEETS_SOME = 40, JOIN_NEAR = 72, JOIN_FAR = 108, BIG_FLEET = 7, RANGE = 105, ORDER_WARP = 4, LAY_YEARS = 5 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (turn->minelayer_fleets > FLEETS_MANY || (turn->minelayer_fleets > FLEETS_SOME && CALL16(random_below, 3) != 0)) {
    if (join_fleet(at, SLOT_MINELAYER, SLOT_MINELAYER, JOIN_NEAR, JOIN_FAR)) return;
  }
  if (fleet_ships(fleet, SLOT_MINELAYER) >= BIG_FLEET && CALL16(random_below, 5) == 0) {
    uint16_t planet_id = CALL16(random_planet_within, fleet->x, fleet->y, RANGE, 1);
    if (planet_id != PLANET_NONE && planet_id != fleet->planet_id) {
      struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, MINES_WAYPOINT_AT);
      CALL(clear_fleet_task, ARG32(at), 1);
      set_target(waypoint, WAYPOINT_TARGET_PLANET, planet_id, planet_position(planet_id));
      set_task_and_warp(waypoint, WAYPOINT_TASK_LAY_MINES, ORDER_WARP);
      CALL(set_fleet_destination, ARG32(at), (uint16_t)(rt_bp + MINES_WAYPOINT_AT), 0);
      return;
    }
  }
  if ((waypoint_of(fleet, 0)->flags & WAYPOINT_TASK_MASK) == WAYPOINT_TASK_LAY_MINES) return;
  lay_mines_here(fleet, LAY_YEARS);
}

static void order_fleet(const struct Ai4Turn *turn, uint32_t at)
{
  enum { FIRST_TURNS = 5, MINES_FROM_TURN = 40, FREIGHTER_PLAN = 4 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (only_stale_designs(fleet) && retire_fleet(at)) return;
  if (is_guard(fleet) && fleet->planet_id != PLANET_NONE) {
    note_guard(turn, fleet);
  } else if (first_warship(fleet) < SLOT_GUARD) {
    order_warships(turn, at);
  } else if (has_next_waypoint(fleet)) {
    return;
  } else if (g_current_turn <= FIRST_TURNS && fleet_ships(fleet, SLOT_MINELAYER) > 0 && fleet->waypoint_count == 1) {
    scrap_fleet(fleet); /* the scout of the start */
  } else if (fleet_ships(fleet, SLOT_COLONIZER) > 0) {
    order_colonizer(turn, at);
  } else if (is_freighter(fleet)) {
    if (fleet->battle_plan != FREIGHTER_PLAN) {
      select_fleet(fleet);
      NEAR_AT(struct Fleet, DS_CURRENT_FLEET).battle_plan = FREIGHTER_PLAN;
      selected_fleet_io(STORE_SELECTED);
    }
    CALL(ai4_order_freighter, ARG32(at), ARG32(turn->needs));
  } else if (fleet_ships(fleet, SLOT_MINELAYER) > 0 && g_current_turn > MINES_FROM_TURN && fleet->waypoint_count == 1) {
    order_minelayer(turn, at);
  }
}

/* The minelayers in the first own fleet at a planet that has some. */
static int16_t minelayers_at(uint16_t planet_id)
{
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->planet_id == planet_id && fleet_ships(fleet, SLOT_MINELAYER) > 0 && fleet->owner == g_current_player) return fleet_ships(fleet, SLOT_MINELAYER);
  }
  return 0;
}
/* The guard design to build at a planet, or -1. One that has no guard gets it more likely when there is a foreign planet within 300 light years. */
static int16_t guard_to_build(const struct Ai4Turn *turn, uint32_t at)
{
  enum { GUARDS_MAX = 40, NEAR_SQUARED = 300 * 300, PERCENT_NEAR = 50, PERCENT_FAR = 10 };
  uint16_t id = FAR_AT(struct Planet, at)->id;
  uint8_t flags = planet_needs(id)->flags;
  int16_t guard = (flags & NEEDS_GUARD) != 0 ? turn->guard : NO_SLOT;
  if (guard != NO_SLOT || (flags & NEEDS_HAS_GUARD) != 0 || turn->guard_fleets >= GUARDS_MAX) return guard;
  uint32_t foreign = CALL(nearest_planet_that, ARG32(at), ARG32(FN_cb_foreign_planet));
  bool danger = foreign != 0 && planets_apart_squared(id, FAR_AT(struct Planet, foreign)->id) <= NEAR_SQUARED;
  return CALLS(random_below, 100) < (danger ? PERCENT_NEAR : PERCENT_FAR) ? turn->guard : NO_SLOT;
}

/* Queue terraforming and ships at an own planet whose queue is paid for; true when something was queued. */
static bool build_at_planet(struct Ai4Turn *turn, uint32_t at)
{
  enum {
    RESOURCES = 3, VALUE_MIN = 10, TERRAFORM_RESOURCES = 70, GROWTH_AGAIN = 5500, GROWTH_BIG = 15000, COLONIZERS_MAX = 40, EARLY_TURNS = 100,
    MANY_COLONISTS = 2000, FREIGHTERS_MAX = 50, MINELAYERS_MAX = 10000, MINELAYERS_FEW = 10, MINELAYERS_ENOUGH = 17, MINELAYERS_BUILT = 4,
    ESCORTS_MAX = 120, WARFLEETS_MAX = 250, WARSHIPS = 1, GUARD = 2, ESCORT = 3
  };
  const struct Planet *planet = FAR_AT(struct Planet, at);
  bool queued = false;
  int32_t left[RESOURCES + 1];
  int32_t growth = mul32(colonists_of(planet), CALLS(race_growth_rate, g_current_player)); /* people a year */
  budget_left(at, TURN_BUDGET_AT, TURN_COST_AT, left);
  for (uint16_t kind = 0; kind <= RESOURCES; kind++)
    if (BP_LOCAL(int32_ua, TURN_COST_AT + kind * 4) > BP_LOCAL(int32_ua, TURN_BUDGET_AT + kind * 4)) return false;

  int16_t value = CALLS(planet_value, ARG32(at), g_current_player), best_value = CALLS(planet_value_for_player, ARG32(at), g_current_player);
  if (value < VALUE_MIN) {
    CALL(queue_production, PROD_TERRAFORM, idiv32(left[RESOURCES], TERRAFORM_RESOURCES) + 1, PROD_CLASS_PLANET, QUEUE_END);
    return true;
  }
  if (best_value > value && left[RESOURCES] > TERRAFORM_RESOURCES) {
    CALL(queue_production, PROD_TERRAFORM, 1, PROD_CLASS_PLANET, QUEUE_END);
    queued = true;
  }
  if (!has_starbase(planet) || is_fort(planet)) return queued;

  uint8_t *marks = planet_marks(planet->id);
  const struct PlanetNeeds *needs = planet_needs(planet->id);
  if (((*marks & MARK_COLONIZER_BUILT) == 0 || growth > GROWTH_AGAIN) && (needs->flags & NEEDS_NO_COLONIZER) == 0 &&
      (int32_t)own_ship_design(SLOT_COLONIZER)->total_remaining < COLONIZERS_MAX && CALL16(nearest_free_planet_check_maybe, ARG32(at)) != 0) {
    queue_ships(SLOT_COLONIZER, 1);
    *marks |= MARK_COLONIZER_BUILT;
    queued = true;
    if (growth > GROWTH_BIG && g_current_turn < EARLY_TURNS) queue_ships(SLOT_COLONIZER, 1);
  } else {
    *marks &= (uint8_t)~MARK_COLONIZER_BUILT;
  }
  if (colonists_of(planet) > MANY_COLONISTS && !design_free(SLOT_FREIGHTER) && turn->freighters < FREIGHTERS_MAX &&
      (needs->flags & NEEDS_WAITING) < NEEDS_WAITING_ONE && CALL(nearest_planet_that, ARG32(at), ARG32(FN_cb_planet_takes_colonists)) != 0) {
    queue_ships((uint16_t)turn->freighter, 1);
    queued = true;
  }
  if (own_ship_design(SLOT_MINELAYER)->hull == HULL_FRIGATE && CALL16(random_below, 4) == 0 && turn->minelayers < MINELAYERS_MAX) {
    int16_t here = minelayers_at(planet->id);
    if ((here < MINELAYERS_FEW || (here < MINELAYERS_ENOUGH && CALL16(random_below, 10) == 0)) && CALL16(random_below, here * 2 + 1) == 0) {
      queue_ships(SLOT_MINELAYER, MINELAYERS_BUILT);
      queued = true;
    }
  }
  int16_t guard = guard_to_build(turn, at);
  if (turn->small_warfleets > ESCORTS_MAX) turn->escort = NO_SLOT;
  if (turn->warfleets > WARFLEETS_MAX) turn->generation = NO_SLOT;
  switch (CALL16(ai4_queue_warship, ARG32(at), turn->guard_size, turn->escort, turn->generation, guard)) {
    case 0: return queued;
    case WARSHIPS: turn->warfleets++; break;
    case GUARD: turn->guard_fleets++; break;
    case ESCORT: turn->small_warfleets++; break;
  }
  return true;
}

static void show_progress(void) { CALL(set_progress, PROGRESS_STEP_4); }

/* ai4_turn: the whole turn of a computer player of kind 4.
 * Tag: 21:0x0000 FUN_10a0_0000, FAR CDECL (choices: near buffer for the list of items a planet can build); no result. */
DECOMP(21, 0x0000, ai4_turn, FAR_CDECL)
void ai4_turn(uint16_t choices)
{
  enum {
    NEW_TABLE = 2, TABLE_BYTES = 8192, GOALS_CS_AT = 4254, GOALS = 42, RESEARCH_PERCENT = 17, SPLIT_FROM_TURN = 80,
    DESIGNS_MINELAYER = 1 << SLOT_MINELAYER, DESIGNS_ESCORT = 3 << SLOT_ESCORT, DESIGNS_GUARD = 3 << SLOT_GUARD, DESIGNS_WARSHIP = 15 << SLOT_WARSHIP,
    DESIGNS_WARSHIP_B = 15 << (SLOT_WARSHIP + WARSHIP_GROUP)
  };
  FRAME_ENTER_REGS(TURN_FRAME, 2);
  struct Ai4Turn turn;
  memset(&turn, 0, sizeof turn);
  uint16_ua *table = FAR_REC(uint16_ua, g_planet_flag_table_segment_maybe, g_planet_flag_table);
  if (*table == NEW_TABLE) {
    memset(table, 0, TABLE_BYTES);
    *table = (uint16_t)(2 * (g_planet_count_in_game + 1));
  }
  g_colonize_states_noted = 0;
  uint16_t goal = CALL16(choose_research, GOALS_CS_AT, SEG_SEL(21), GOALS, (uint16_t)(rt_bp + DESIGN_STATE_AT), RESEARCH_PERCENT);
  CALL(ai4_create_designs, goal);
  CALL(merge_fleets_of_designs, DESIGNS_MINELAYER);
  CALL(merge_fleets_of_designs, DESIGNS_ESCORT);
  CALL(merge_fleets_of_designs, DESIGNS_GUARD);
  CALL(merge_fleets_of_designs, DESIGNS_WARSHIP);
  CALL(merge_fleets_of_designs, DESIGNS_WARSHIP_B);

  turn.guard_size = wanted_guard_size();
  turn.loop_rest = set_fleet_limits(&g_ai_threshold2_0_maybe); /* ai4_order_warfleet does not use them */
  turn.design_age = design_lifetime();
  memset(&BP_LOCAL(uint8_t, STALE_AT), 0, SHIP_DESIGNS_PER_PLAYER);
  retire_pairs(&turn);
  retire_warships(&turn);
  if (g_current_turn > SPLIT_FROM_TURN) {
    CALL(split_fleets_by_design_maybe, (uint16_t)(rt_bp + STALE_AT));
    split_off(SLOT_MINELAYER, SLOT_MINELAYER);
    split_off(SLOT_COLONIZER, SLOT_COLONIZER);
    split_off(SLOT_FREIGHTER, SLOT_FREIGHTER + 1);
  }

  note_planets(&turn);
  note_fleets(&turn);
  show_progress();
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    if (FAR_AT(struct Fleet, at)->owner == g_current_player) order_fleet(&turn, at);
  }
  show_progress();
  for (int16_t n = 0; n < (int16_t)g_object_ptr_count; n++) {
    uint32_t at = own_planet_entry((uint16_t)n);
    if (at == 0) break;
    CALL(select_object, OBJECT_PLANET, FAR_AT(struct Planet, at)->id);
    CALL(production_open_queue, choices);
    bool queued = build_at_planet(&turn, at);
    CALL(production_close_queue, queued);
  }
  show_progress();
  /* the words for plan_planet_production are on the stack already when the original asks for the design */
  uint16_t design = CALL16(newest_station_design, (uint16_t)(rt_bp + TURN_BUDGET_AT), (uint16_t)(rt_bp + TURN_COST_AT));
  CALL(plan_planet_production, goal, choices, design, (uint16_t)(rt_bp + TURN_BUDGET_AT), (uint16_t)(rt_bp + TURN_COST_AT));
  show_progress();
  CALL(ai4_throw_packets);
  show_progress();
  CALL(queue_mines_and_factories);
  FRAME_LEAVE();
}
