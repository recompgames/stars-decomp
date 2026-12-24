/* Decompiled code segment 15 (NE segment 15, selector 0x0078).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg15.c.
 *
 * A new game: the universe with its planets, home worlds, starting fleets and wormholes; the definition file and the tutorial that make one
 * without questions; and the dialogs that ask for its settings. */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/commdlg.h"
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/kernel.h"
#include "runtime/mem.h"
#include "runtime/menu.h"
#include "src/pane.h"

/* Places in DGROUP. */
enum {
  DS_GAME_TITLE = 144, DS_FILE_NAME_FORMAT = 2532 /* "%s.xy" */, DS_CAPTION_RACE = 2542, DS_CAPTION_VICTORY = 2549, DS_NEW_GAME_PLACE = 2684,
  DS_STANDARD_RACES = 3554, DS_RACE_NAMES = 5086, DS_CLOSING_BUTTONS = 5134, DS_PLANET_NAME_NUMBERS = 10728,
  DS_CHOSEN_RACE = 20916, DS_GAME_FILE_NAME = 22372,
  DS_RACE_FILE_NAME = 5188, DS_DECEASED = 2688, DS_FORMAT_FILE_NAME = 2700 /* " %s" */, DS_DIGIT = 2704 /* "9" */, DS_PERCENT = 2706, DS_PLURAL_ENDING = 2708,
  DS_CAPTION_GAME_NAME = 2710, DS_COMPUTER_LEVELS = 2674, DS_COMPUTER_KINDS = 2626, DS_LAST_DIRECTORY = 530
};
/* The game flags: g_game_flags, and g_game_flags_high. */
enum {
  GAME_MAXIMUM_MINERALS = 1, GAME_SLOW_RESEARCH = 2, GAME_ONE_PERSON = 4, GAME_TUTORIAL = 8, GAME_COMPUTERS_ALLIED = 16, GAME_FAST_START = 32,
  GAME_PUBLIC_SCORES = 64, GAME_NO_RANDOM_EVENTS = 128,
  GAME_HIGH_CLUMPS = 1
};
/* The settings of a game in the order of the definition file and of the advanced dialog. */
enum { SETTINGS = 6 };
static const uint8_t setting_flags[SETTINGS] = {GAME_MAXIMUM_MINERALS, GAME_SLOW_RESEARCH, GAME_FAST_START, GAME_NO_RANDOM_EVENTS, GAME_COMPUTERS_ALLIED, GAME_PUBLIC_SCORES};
/* Bits of race_has_trait. */
enum {
  TRAIT_FUEL_ENGINES = 0, TRAIT_REMOTE_MINING = 2, TRAIT_CHEAP_ENGINES = 8, TRAIT_BASIC_MINING = 9, TRAIT_FEW_COLONISTS = 11,
  TRAIT_COSTLY_FIELDS_START_HIGH = 29, TRAIT_RANDOM_RACE = 30
};
enum { FIELD_ENERGY, FIELD_WEAPONS, FIELD_PROPULSION, FIELD_CONSTRUCTION, FIELD_ELECTRONICS, FIELD_BIOTECHNOLOGY };
enum { UNIVERSE_ORIGIN = 1000 /* the least x and y */, RANDOM_NAMES = 24, SURFACE_KINDS = 3, ENVIRONMENT_AXES = 3, RADIATION = 2 };

static int16_t random_number(int16_t limit) { return CALLS(random_below, (uint16_t)limit); }
static uint16_t row_at(uint16_t player) { return (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)); }
static int16_t race_value(uint16_t player, uint16_t which) { return CALLS(race_attribute, row_at(player), which); }
static int16_t primary_trait(uint16_t player) { return race_value(player, RACE_ATTR_PRIMARY_TRAIT); }
static bool has_trait(uint16_t player, uint16_t trait) { return CALL16(race_has_trait, row_at(player), trait) != 0; }
static struct Planet *planet_row(uint16_t planet)
{
  return FAR_REC(struct Planet, g_planet_table_segment_maybe, (uint16_t)(g_planet_table + (uint16_t)(planet * sizeof(struct Planet))));
}
static uint32_ua *design_table(uint16_t table, uint16_t player) { return &NEAR_AT(uint32_ua, (uint16_t)(table + 4 * player)); }
static struct ShipDesign *design_in(uint32_t designs, uint16_t slot)
{
  return FAR_REC(struct ShipDesign, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + (uint16_t)(slot * sizeof(struct ShipDesign))));
}
/* Bits 2 to 6 of the flags: its own number, 0 to 15 for a ship and from 16 on for a starbase. */
static void set_design_number(struct ShipDesign *design, uint16_t number)
{
  enum { NUMBER_MASK = 124, NUMBER_SHIFT = 2 };
  design->flags = (uint8_t)((design->flags & ~NUMBER_MASK) | (number << NUMBER_SHIFT & NUMBER_MASK));
}

/* add_battle_plan: give a player one of the five default battle plans.
 * Tag: 15:0x0000 FUN_1070_0000, FAR CDECL (plan: far pointer, number, player); no result.
 * The first plan of a game for one person attacks everybody. */
DECOMP(15, 0x0000, add_battle_plan, FAR_CDECL)
void add_battle_plan(uint32_t plan_at, int16_t number, uint16_t player)
{
  enum { DEFAULT_PLANS_CS_AT = 4705, PLAYER_MASK = 15, WHO_MASK = 31, EVERYBODY = 3 };
  struct BattlePlan *plan = FAR_AT(struct BattlePlan, plan_at);
  memcpy(plan, FAR_REC(struct BattlePlan, SEG_SEL(15), DEFAULT_PLANS_CS_AT + number * (int16_t)sizeof *plan), sizeof *plan);
  plan->owner_and_number = (uint8_t)((plan->owner_and_number & ~PLAYER_MASK) | (player & PLAYER_MASK));
  if ((g_game_flags & GAME_ONE_PERSON) != 0 && number == 0) plan->attack_who = (uint8_t)((plan->attack_who & ~WHO_MASK) | EVERYBODY);
}

/* add_starting_ship: put a fleet of one new ship above a planet.
 * Tag: 15:0x38fe FUN_1070_38fe, FAR CDECL (player, planet, design, from the templates); AX = the player's design slot of the ship.
 * With the last argument 0 `design` is a slot of the player, else a template that becomes his next design. */
DECOMP(15, 0x38fe, add_starting_ship, FAR_CDECL)
uint16_t add_starting_ship(uint16_t player, uint16_t planet, uint16_t design, uint16_t is_template)
{
  enum { FRAME = 8, FUEL = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint32_t designs = *design_table(DS_SHIP_DESIGNS, player);
  if (is_template != 0) {
    uint16_t slot = (uint16_t)(int8_t)player_row(player)->design_count;
    player_row(player)->design_count++;
    const uint32_t templates = CALL(seg02_ptr_088e);
    memcpy(design_in(designs, slot), design_in(templates, design), sizeof(struct ShipDesign));
    set_design_number(design_in(designs, slot), slot);
    design = slot;
  }
  design_in(designs, design)->total_remaining++;
  design_in(designs, design)->total_built++;
  const uint32_t fleet = CALL(create_fleet, player, planet);
  FAR_AT(struct Fleet, fleet)->ship_count[design] = 1;
  const uint32_t fuel = CALL(fleet_capacity, ARG32(fleet), FUEL);
  FAR_AT(struct Fleet, fleet)->fuel = fuel;
  FAR_AT(struct Fleet, fleet)->battle_plan = 0;
  FRAME_LEAVE();
  return design;
}

/* ---- the planets of the universe ---- */

enum { PLANET_REMOVED = -100 /* as y, until the table is packed */ };
static PointUA *place_of(uint16_t planet) { return &NEAR_AT(PointUA, (uint16_t)(DS_PLANET_XY + 4 * planet)); }
static void sort_planets(int16_t count) { CALL(crt_qsort, DS_PLANET_XY, count, sizeof(PointUA), ARG32(FN_cb_compare_words)); }
static int32_t distance_squared(uint32_t a, uint32_t b)
{
  int16_t dx = diff16((uint16_t)a, (uint16_t)b), dy = diff16((uint16_t)(a >> 16), (uint16_t)(b >> 16));
  return add32(mul32(dx, dx), mul32(dy, dy));
}

/* The number of planets for the size and the density of the universe. */
static int16_t wanted_planets(void)
{
  enum { AREA_PER_PLANET = 5000, TIGHT = 3, MOST = 999 };
  const int16_t size = (int16_t)g_universe_size, density = (int16_t)g_planet_density;
  int16_t count = (int16_t)idiv32(mul32(size, size), AREA_PER_PLANET);
  count = (int16_t)(count + count / 4 * (density - 1));
  if (density >= TIGHT) count = (int16_t)(count + count / 4);
  return count > MOST ? MOST : count;
}

/* Take out the planets that are too close to one before them in the sorted table; the result is how many. */
static int16_t remove_close_planets(int16_t count)
{
  const int16_t spacing = (int16_t)g_planet_spacing, least_square = (int16_t)(spacing * spacing);
  int16_t removed = 0;
  for (int16_t i = 0; i < count; i++) {
    const PointUA *one = place_of((uint16_t)i);
    if (one->y < 0) continue;
    const int16_t last_x = (int16_t)(one->x + spacing);
    for (int16_t k = (int16_t)(i + 1); k < count && place_of((uint16_t)k)->x <= last_x; k++) {
      PointUA *other = place_of((uint16_t)k);
      const int16_t dy = abs16(diff16((uint16_t)one->y, (uint16_t)other->y)), dx = diff16((uint16_t)one->x, (uint16_t)other->x);
      if (dy > spacing || (int16_t)(dx * dx + dy * dy) > least_square) continue;
      other->y = PLANET_REMOVED;
      removed++;
    }
  }
  return removed;
}

/* Fill the table with random places, one seventh more than wanted, and thin it out; the result is the number of planets. */
static int16_t scatter_planets(void)
{
  enum { MARGIN = 10, MOST = 999 };
  const int16_t wanted = wanted_planets(), range = (int16_t)(g_universe_size - (2 * MARGIN - 1));
  int16_t count = (int16_t)(wanted / 7 + wanted);
  if (count > MOST) count = MOST;
  for (int16_t i = 0; i < count; i++) {
    const int16_t x = random_number(range);
    place_of((uint16_t)i)->x = (int16_t)(x + UNIVERSE_ORIGIN + MARGIN);
    const int16_t y = random_number(range);
    place_of((uint16_t)i)->y = (int16_t)(y + UNIVERSE_ORIGIN + MARGIN);
  }
  sort_planets(count);
  int16_t removed = remove_close_planets(count);
  while (removed < count - wanted) {
    PointUA *place = place_of((uint16_t)random_number(count));
    if (place->y < 0) continue;
    place->y = PLANET_REMOVED;
    removed++;
  }
  uint16_t kept = 0;
  for (int16_t i = 0; i < count; i++)
    if (place_of((uint16_t)i)->y >= 0) *place_of(kept++) = *place_of((uint16_t)i);
  return (int16_t)(count - removed);
}

/* Part of the way from one coordinate to another. */
static int16_t blend(int16_t own, int16_t own_parts, int16_t other, int16_t other_parts)
{
  return (int16_t)((int16_t)(own * own_parts + other * other_parts) / (own_parts + other_parts));
}
/* Move planets towards their nearest neighbours, the more the farther away these are. */
static void draw_planets_together(int16_t count)
{
  enum { TOO_FAR = 10000000, STAYS = 12 * 12, FIFTH = 18 * 18, THIRD = 25 * 25, HALF = 40 * 40 };
  for (int16_t i = 0; i < count; i++) {
    int32_t best = TOO_FAR;
    uint16_t nearest = 0;
    const uint16_t moved = (uint16_t)random_number(count);
    for (uint16_t k = 0; (int16_t)k < count; k++) {
      if (k == moved) continue;
      const int32_t distance = distance_squared(planet_position(moved), planet_position(k));
      if (distance >= best) continue;
      best = distance;
      nearest = k;
    }
    if (best <= STAYS) continue;
    const int16_t own_parts = best > THIRD ? 1 : best > FIFTH ? 2 : 4, other_parts = best > HALF ? 2 : 1;
    PointUA *place = place_of(moved);
    const PointUA *other = place_of(nearest);
    place->x = blend(place->x, own_parts, other->x, other_parts);
    place->y = blend(place->y, own_parts, other->y, other_parts);
  }
  sort_planets(count);
}

/* Give every planet another name of the 999; the tutorial may use one more. */
static void name_planets(int16_t count)
{
  enum { NAMES = 999, NAME_BYTES = 128 };
  uint8_t used[NAME_BYTES] = {0};
  for (int16_t i = 0; i < count; i++) {
    int16_t name = random_number(NAMES);
    while ((used[name >> 3] & 1 << (name & 7)) != 0) {
      name++;
      if (name >= NAMES + ((g_game_flags & GAME_TUTORIAL) != 0)) name = 0;
    }
    used[name >> 3] |= (uint8_t)(1 << (name & 7));
    NEAR_AT(uint16_ua, DS_PLANET_NAME_NUMBERS + 2 * i) = (uint16_t)name;
  }
}

/* Planet.installations_2 above the defenses. */
enum { SCANNER_MASK = 126976 /* bits 12 to 16: the planetary scanner, all ones = none */, ARTIFACT = 4194304 };

/* The gravity, temperature and radiation of a new planet. */
static void make_environment(struct Planet *planet, uint16_t number)
{
  enum { STEPS = 90, SPREAD = 10, RADIATION_STEPS = 99, FIRST_LESSON_PLANET = 5, SECOND_LESSON_PLANET = 11, EASIER = 5, HEAVIER = 20 };
  for (uint16_t axis = 0; axis < RADIATION; axis++) {
    planet->env_current[axis] = (uint8_t)(random_number(STEPS) + 1);
    planet->env_current[axis] = (uint8_t)(planet->env_current[axis] + random_number(SPREAD));
    planet->env_original[axis] = planet->env_current[axis];
  }
  planet->env_original[RADIATION] = (uint8_t)(random_number(RADIATION_STEPS) + 1);
  planet->env_current[RADIATION] = planet->env_original[RADIATION];
  if ((g_game_flags & GAME_TUTORIAL) == 0) return;
  if (number == FIRST_LESSON_PLANET) {
    for (uint16_t axis = 0; axis < ENVIRONMENT_AXES; axis++) {
      planet->env_current[axis] = (uint8_t)(planet->env_current[axis] - EASIER);
      planet->env_original[axis] = planet->env_current[axis];
    }
  } else if (number == SECOND_LESSON_PLANET) {
    planet->env_current[0] = (uint8_t)(planet->env_current[0] + HEAVIER);
    planet->env_original[0] = planet->env_current[0];
  }
}

/* One mineral becomes scarce. */
static void make_scarce(struct Planet *planet)
{
  enum { SCARCE = 30 };
  const uint8_t amount = (uint8_t)(random_number(SCARCE) + 1);
  planet->mineral_concentration_maybe[random_number(MINERAL_COUNT)] = amount;
}
/* The mineral concentrations of a new planet: high radiation makes it richer, and two planets of three lack something. */
static void make_minerals(struct Planet *planet)
{
  enum { HALF_RANGE = 45, LEAST = 31, RADIATING = 90, RICH = 99, FULL = 100, POOR = 40, FAST_START_EXTRA = 5, CHANCES = 27, ONE_SCARCE = 9, NONE_SCARCE = 18, SCARCE_END = 16 };
  const bool full = (g_game_flags & GAME_MAXIMUM_MINERALS) != 0;
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) {
    uint8_t *concentration = &planet->mineral_concentration_maybe[kind];
    if (full) {
      *concentration = FULL;
    } else {
      const int16_t first = random_number(HALF_RANGE);
      *concentration = (uint8_t)(random_number(HALF_RANGE) + first + LEAST);
      if ((int8_t)planet->env_current[RADIATION] >= RADIATING) *concentration = (uint8_t)(*concentration + random_number((int16_t)(RICH - *concentration)) / 2);
    }
    planet->mineral_fraction_maybe[kind] = 0;
    planet->surface_cargo[kind] = 0;
    if ((g_game_flags & GAME_FAST_START) != 0 && *concentration < POOR) *concentration = (uint8_t)(*concentration + FAST_START_EXTRA);
  }
  int16_t chance = full ? FULL : random_number(CHANCES);
  if (chance >= NONE_SCARCE) return;
  if (chance >= ONE_SCARCE) {
    make_scarce(planet);
    return;
  }
  for (chance++; chance < SCARCE_END; chance = (int16_t)(chance << 1)) make_scarce(planet);
}

static void make_planets(int16_t count)
{
  enum { PLANET_HEAP = 3, ALL_KNOWN = 7, ARTIFACT_CHANCES = 3 };
  const uint16_t bytes = (uint16_t)(count * (int16_t)sizeof(struct Planet));
  const uint32_t table = CALL(heap_alloc, bytes, PLANET_HEAP);
  g_planet_table = FP_OFF(table);
  g_planet_table_segment_maybe = FP_SEG(table);
  memset(LIN(table), 0, bytes);
  for (int16_t i = 0; i < count; i++) {
    struct Planet *planet = planet_row((uint16_t)i);
    planet->id = (uint16_t)i;
    planet->owner = OWNER_NONE;
    planet->info_level = ALL_KNOWN;
    planet->installations_2 |= SCANNER_MASK;
    if ((g_game_flags & GAME_NO_RANDOM_EVENTS) == 0)
      planet->installations_2 = (planet->installations_2 & ~(uint32_t)ARTIFACT) | (random_number(ARTIFACT_CHANCES) == 0 ? ARTIFACT : 0);
    make_environment(planet, (uint16_t)i);
    make_minerals(planet);
  }
}

/* The minerals on the ground of planet 0; every home world gets a copy of them. */
static void make_starting_minerals(void)
{
  enum { PER_CONCENTRATION = 10, LEAST = 10, ENOUGH = 200, EXTRA_RANGE = 150, EXTRA = 155 };
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) {
    struct Planet *planet = planet_row(0);
    int32_t amount = (int16_t)(random_number((int16_t)(planet->mineral_concentration_maybe[kind] * PER_CONCENTRATION)) + LEAST);
    if (amount < ENOUGH) amount += (int16_t)(random_number(EXTRA_RANGE) + EXTRA);
    if ((g_game_flags & GAME_FAST_START) != 0) amount += amount / 4;
    planet->surface_cargo[kind] = (uint32_t)amount;
  }
}

/* ---- the places of the home worlds ---- */

struct HomeWorlds {
  uint16_t planets[MAX_PLAYERS];
  uint32_t place;           /* the position looked at last */
  int16_t low, high;        /* a home world has its x and y between these */
  int32_t nearest;          /* the least distance between two of them, squared */
  int32_t neighbour_within; /* every one has another at most this far away, squared */
};
enum { HOME_TRIES = 50 };

/* How far a coordinate is outside of the limits. */
static int16_t outside(int16_t value, int16_t low, int16_t high)
{
  return value < low ? (int16_t)(low - value) : value > high ? (int16_t)(value - high) : 0;
}
/* The first home world: a random planet near the middle, or the one of 50 that is closest to it. */
static void place_first_home(struct HomeWorlds *homes, int16_t count)
{
  enum { TOO_FAR = 100000000 };
  const int16_t size = (int16_t)g_universe_size;
  const int16_t low = (int16_t)(size / 4 + UNIVERSE_ORIGIN), high = (int16_t)((int16_t)(3 * size) / 4 + UNIVERSE_ORIGIN);
  int32_t best = TOO_FAR;
  uint16_t closest = 0;
  for (uint16_t tries = 0; tries < HOME_TRIES; tries++) {
    homes->planets[0] = (uint16_t)random_number(count);
    homes->place = planet_position(homes->planets[0]);
    const int32_t dx = outside((int16_t)homes->place, low, high), dy = outside((int16_t)(homes->place >> 16), low, high);
    if (dx == 0 && dy == 0) return;
    if (dx * dx + dy * dy >= best) continue;
    best = dx * dx + dy * dy;
    closest = homes->planets[0];
  }
  homes->planets[0] = closest;
}
/* The more players, the closer to the edge their home worlds may be. */
static void set_home_limits(struct HomeWorlds *homes)
{
  enum { MANY = 4, SOME = 2 };
  const int16_t size = (int16_t)g_universe_size, players = (int16_t)g_player_count;
  int16_t low, high;
  if (players > MANY) {
    low = (int16_t)(size / 20);
    high = MulDiv(size, 19, 20);
  } else if (players > SOME) {
    low = (int16_t)(size / 10);
    high = MulDiv(size, 9, 10);
  } else {
    low = MulDiv(size, 3, 20);
    high = MulDiv(size, 17, 20);
  }
  homes->low = (int16_t)(low + UNIVERSE_ORIGIN);
  homes->high = (int16_t)(high + UNIVERSE_ORIGIN);
}
/* Is the planet of `player` a good place, given the home worlds before it? */
static bool home_is_good(struct HomeWorlds *homes, uint16_t player)
{
  homes->place = planet_position(homes->planets[player]);
  const int16_t x = (int16_t)homes->place, y = (int16_t)(homes->place >> 16);
  if (x < homes->low || y < homes->low || x > homes->high || y > homes->high) return false;
  bool has_neighbour = false;
  for (uint16_t other = 0; other < player; other++) {
    const int32_t distance = distance_squared(homes->place, planet_position(homes->planets[other]));
    if (distance <= 0 || distance < homes->nearest) return false;
    if (distance <= homes->neighbour_within) has_neighbour = true;
  }
  return has_neighbour;
}
/* Try random planets, then all in turn. */
static bool place_next_home(struct HomeWorlds *homes, uint16_t player, int16_t count)
{
  uint16_t *planet = &homes->planets[player];
  for (uint16_t tries = 0; tries < HOME_TRIES; tries++) {
    *planet = (uint16_t)random_number(count);
    if (home_is_good(homes, player)) return true;
  }
  const uint16_t start = *planet;
  for (;;) {
    ++*planet;
    if (*planet == start) return false;
    if ((int16_t)*planet >= count) {
      *planet = 0;
      if (start == 0) return false;
    }
    if (home_is_good(homes, player)) return true;
  }
}
static bool place_homes(struct HomeWorlds *homes, int16_t count)
{
  place_first_home(homes, count);
  set_home_limits(homes);
  for (uint16_t player = 1; (int16_t)player < (int16_t)g_player_count; player++)
    if (!place_next_home(homes, player, count)) return false;
  return true;
}
/* Choose the home worlds; when that fails, ask for a little less and start again. */
static void choose_home_worlds(struct HomeWorlds *homes, int16_t count)
{
  enum { BASE = 6, RELAX = 35 };
  const int32_t size = (int16_t)g_universe_size, base = BASE * size;
  int32_t spacing = sub32(idiv32(mul32(size, size), (int16_t)g_player_count), base);
  spacing = spacing < 0 ? 0 : mul32(spacing, 9) / 10;
  spacing = add32(mul32((int16_t)g_starting_distance, spacing) / 3, base);
  homes->nearest = mul32(spacing, 9) / 10;
  homes->neighbour_within = mul32(spacing, 7) / 6;
  while (!place_homes(homes, count)) {
    homes->nearest = add32(homes->nearest, spacing / -RELAX);
    homes->neighbour_within = add32(homes->neighbour_within, spacing / RELAX);
  }
}

/* ---- the players ---- */

static void send_message(uint16_t player, uint16_t number, uint16_t about, uint16_t first_value)
{
  CALL(add_message, player, number, about, first_value, 0, 0, 0, 0, 0, 0);
}

/* The technology a player starts with. */
static void set_starting_technology(uint16_t player)
{
  enum { ALL_TRADES_LEVEL = 3, COSTLY_LEVEL = 3, ATTR_FIRST_FIELD_COST = 8, COSTS_MORE = 0 };
  struct Player *row = player_row(player);
  int8_t *level = row->tech_levels;
  row->turn_flags = 0;
  row->special_parts = 0;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    level[field] = 0;
    row->tech_progress[field] = 0;
  }
  switch (primary_trait(player)) {
    case PRIMARY_TRAIT_SUPER_STEALTH: level[FIELD_ELECTRONICS] = 5; break;
    case PRIMARY_TRAIT_WAR_MONGER:
      level[FIELD_WEAPONS] = 6;
      level[FIELD_PROPULSION] = level[FIELD_ENERGY] = 1;
      break;
    case PRIMARY_TRAIT_CLAIM_ADJUSTER:
      level[FIELD_BIOTECHNOLOGY] = 6;
      level[FIELD_CONSTRUCTION] = 2;
      level[FIELD_ENERGY] = level[FIELD_WEAPONS] = level[FIELD_PROPULSION] = 1;
      break;
    case PRIMARY_TRAIT_SPACE_DEMOLITION: level[FIELD_PROPULSION] = level[FIELD_BIOTECHNOLOGY] = 2; break;
    case PRIMARY_TRAIT_PACKET_PHYSICS: level[FIELD_ENERGY] = 4; break;
    case PRIMARY_TRAIT_INTERSTELLAR_TRAVELER: level[FIELD_PROPULSION] = level[FIELD_CONSTRUCTION] = 5; break;
    case PRIMARY_TRAIT_ALTERNATE_REALITY: level[FIELD_ENERGY] = 1; break;
    case PRIMARY_TRAIT_ALL_TRADES:
      for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) level[field] = ALL_TRADES_LEVEL;
      break;
    default: break;
  }
  if (has_trait(player, TRAIT_COSTLY_FIELDS_START_HIGH)) {
    const int16_t least = (int16_t)(COSTLY_LEVEL + (primary_trait(player) == PRIMARY_TRAIT_ALL_TRADES));
    for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++)
      if (level[field] < least && race_value(player, (uint16_t)(ATTR_FIRST_FIELD_COST + field)) == COSTS_MORE) level[field] = (int8_t)least;
  }
  if (has_trait(player, TRAIT_CHEAP_ENGINES)) level[FIELD_PROPULSION]++;
  if (has_trait(player, TRAIT_FUEL_ENGINES) && (g_game_flags & GAME_TUTORIAL) == 0) level[FIELD_PROPULSION]++;
}

/* Deal the home worlds out at random, make the random races, and greet every player. */
static void prepare_players(struct HomeWorlds *homes)
{
  enum { FIRST_GREETING = 127, GREETINGS = 4, ABOUT_NOTHING = 0xffff };
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    const uint16_t other = (uint16_t)(random_number((int16_t)(g_player_count - player)) + player), planet = homes->planets[other];
    homes->planets[other] = homes->planets[player];
    homes->planets[player] = planet;
    if (has_trait(player, TRAIT_RANDOM_RACE)) CALL(randomize_race, row_at(player));
    set_starting_technology(player);
    for (uint16_t i = 0; i < GREETINGS; i++) send_message(player, (uint16_t)(FIRST_GREETING + i), ABOUT_NOTHING, 0);
  }
}

/* ---- the home worlds ---- */

/* The estimate of the population that others see: a quarter of the colonists. */
static void set_population_estimate(struct Planet *planet)
{
  const uint16_t quarter = (uint16_t)((uint16_t)planet->surface_cargo[CARGO_COLONISTS] >> 2);
  planet->population_estimate_maybe = (uint16_t)((planet->population_estimate_maybe & ~POPULATION_ESTIMATE_MASK) | (quarter & POPULATION_ESTIMATE_MASK));
}
static void set_installations(struct Planet *planet, uint32_t factories, uint32_t mines)
{
  planet->installations = (uint8_t)planet->installations | mines << PLANET_MINES_SHIFT | factories << PLANET_FACTORIES_SHIFT;
}
enum { PLANET_FLAG_HOME = 4, FIRST_STARBASE = 0, SECOND_STARBASE = 1, STARBASE_LOW_MASK = 15 };

/* The home world as every player gets it: like planet 0, but never with too little in the ground. */
static void settle_home_world(uint16_t player, uint16_t number)
{
  enum { START_INSTALLATIONS = 10, COLONISTS = 250, FEW_COLONISTS = 175, LEAST_CONCENTRATION = 30, LESS_CONCENTRATION = 25, UI_POOR_HOMES = 8, HOME_MESSAGE = 169 };
  struct Planet *home = planet_row(number);
  home->owner = player;
  home->flags |= PLANET_FLAG_HAS_STARBASE;
  home->starbase_low = (uint16_t)(home->starbase_low & ~STARBASE_LOW_MASK);
  home->installations_2 &= ~(uint32_t)ARTIFACT;
  set_installations(home, START_INSTALLATIONS, START_INSTALLATIONS);
  home->installations_2 = (home->installations_2 & ~(uint32_t)PLANET_DEFENSES_MASK) | START_INSTALLATIONS;
  home->flags |= PLANET_FLAG_HOME;
  home->surface_cargo[CARGO_COLONISTS] = has_trait(player, TRAIT_FEW_COLONISTS) ? FEW_COLONISTS : COLONISTS;
  set_population_estimate(home);
  const uint8_t least = (g_ui_flags_b_maybe & UI_POOR_HOMES) != 0 ? LESS_CONCENTRATION : LEAST_CONCENTRATION;
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) {
    const struct Planet *model = planet_row(0);
    home->surface_cargo[kind] = model->surface_cargo[kind];
    const uint8_t concentration = model->mineral_concentration_maybe[kind];
    home->mineral_concentration_maybe[kind] = concentration < least ? least : concentration;
  }
  home->installations_2 &= ~(uint32_t)SCANNER_MASK;
  send_message(player, HOME_MESSAGE, number, number);
}

/* The colonists of computer players from the third level on, and of a game with a fast start. */
static void add_colonists(uint16_t player, struct Planet *home)
{
  enum { THIRD_LEVEL = 12, GROWTH_BASE = 5, KEPT_BITS = 61440, QUARTER_BITS = 1023 };
  const uint8_t status = player_row(player)->status_flags;
  int32_t colonists = (int32_t)home->surface_cargo[CARGO_COLONISTS];
  if ((status & PLAYER_STATUS_COMPUTER) != 0 && (status & PLAYER_AI_LEVEL_MASK) >= THIRD_LEVEL) colonists += colonists / 10;
  if ((g_game_flags & GAME_FAST_START) != 0) {
    const int16_t tenths = (int16_t)((CALL16(race_growth_rate, player) + GROWTH_BASE) * 2);
    colonists = mul32(colonists, tenths) / 10;
    const uint16_t estimate = home->population_estimate_maybe;
    home->population_estimate_maybe = (uint16_t)((estimate & QUARTER_BITS) << 2 | (estimate & KEPT_BITS));
  }
  home->surface_cargo[CARGO_COLONISTS] = (uint32_t)colonists;
}

/* Leftover points as minerals on the ground: most for the scarcest one. */
static void spend_on_minerals(struct Planet *home, int16_t points)
{
  const int32_t iron = (int32_t)home->surface_cargo[CARGO_IRONIUM], boron = (int32_t)home->surface_cargo[CARGO_BORANIUM], german = (int32_t)home->surface_cargo[CARGO_GERMANIUM];
  const int16_t amount = (int16_t)(points * 10), quarter = (int16_t)(amount >> 2);
  uint16_t scarcest;
  if (boron > iron) scarcest = german > iron ? CARGO_IRONIUM : CARGO_GERMANIUM;
  else scarcest = boron >= german ? CARGO_GERMANIUM : CARGO_BORANIUM;
  home->surface_cargo[scarcest] += (uint32_t)(int16_t)(quarter + (amount & 3));
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) home->surface_cargo[kind] += (uint32_t)quarter;
}
/* Leftover points as concentrations: most for the lowest one. */
static void spend_on_concentrations(struct Planet *home, int16_t points)
{
  uint8_t *concentration = home->mineral_concentration_maybe;
  int16_t amount = points > 0 && points < 3 ? 1 : (int16_t)(points / 2);
  uint16_t lowest = 0;
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++)
    if (concentration[lowest] > concentration[kind]) lowest = kind;
  concentration[lowest] = (uint8_t)(concentration[lowest] + amount);
  amount = (int16_t)((amount + 1) / 2);
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) concentration[kind] = (uint8_t)(concentration[kind] + amount);
}
/* The advantage points the race did not use, 50 at most (a computer player always has 50), improve the home world in the way the race chose. */
static void spend_leftover_points(uint16_t player, struct Planet *home, int16_t points)
{
  enum { ATTR_SPEND_ON = 7, CONCENTRATIONS = 1, MINES = 2, FACTORIES = 3, DEFENSES = 4, SECOND_LEVEL = 8, POINTS_PER_FACTORY = 5, POINTS_PER_DEFENSE = 10 };
  const uint8_t status = player_row(player)->status_flags;
  const uint32_t built = home->installations, defenses = home->installations_2;
  switch (race_value(player, ATTR_SPEND_ON)) {
    case CONCENTRATIONS: spend_on_concentrations(home, points); break;
    case MINES:
      home->installations = (built & ~(uint32_t)PLANET_MINES_MASK) | ((built + ((uint32_t)(points >> 1) << PLANET_MINES_SHIFT)) & PLANET_MINES_MASK);
      break;
    case FACTORIES: home->installations = built + ((uint32_t)(points / POINTS_PER_FACTORY) << PLANET_FACTORIES_SHIFT); break;
    case DEFENSES:
      home->installations_2 = (defenses & ~(uint32_t)PLANET_DEFENSES_MASK) | ((defenses + (uint32_t)((points + 5) / POINTS_PER_DEFENSE)) & PLANET_DEFENSES_MASK);
      break;
    default:
      spend_on_minerals(home, points);
      if ((status & PLAYER_STATUS_COMPUTER) != 0 && (status & PLAYER_AI_LEVEL_MASK) >= SECOND_LEVEL) spend_on_concentrations(home, points);
      break;
  }
}

/* The home world has the ideal environment of its race, any value on an axis that does not matter to it. */
static void suit_environment(const struct Player *row, struct Planet *home)
{
  enum { IMMUNE = -1, STEPS = 99 };
  for (uint16_t axis = 0; axis < ENVIRONMENT_AXES; axis++) {
    const int16_t low = row->env_low[axis], high = row->env_high[axis];
    const int16_t value = high == IMMUNE ? (int16_t)(random_number(STEPS) + 1) : (int16_t)(low + (high - low) / 2);
    home->env_original[axis] = (uint8_t)value;
    home->env_current[axis] = home->env_original[axis];
  }
}

static void add_second_starbase(uint16_t player, struct ShipDesign *starbase)
{
  enum { ONE_STARBASE = 1 << PLAYER_SB_COUNT_SHIFT };
  starbase->flags &= (uint8_t)~DESIGN_FLAG_FREE;
  player_row(player)->fleet_and_sb_counts = (uint16_t)(player_row(player)->fleet_and_sb_counts + ONE_STARBASE);
}
/* The starbase designs a player starts with: one above the home world, and what the primary trait adds to it. */
static void make_starbases(uint16_t player)
{
  enum {
    DESIGN_HEAP = 7, TEMPLATES = 4, GATE_BASE = 2, COLONY_BASE = 3, MASS_DRIVER = 7, STARGATE = 0, TABLE_BYTES = STARBASE_DESIGNS_PER_PLAYER * sizeof(struct ShipDesign),
    TEMPLATE_BYTES = TEMPLATES * sizeof(struct ShipDesign)
  };
  const uint32_t designs = CALL(heap_alloc, TABLE_BYTES, DESIGN_HEAP), templates = CALL(seg02_ptr_038f);
  CALL(crt_far_memmove, ARG32(designs), ARG32(templates), TEMPLATE_BYTES);
  memset(LIN(designs + TEMPLATE_BYTES), 0, TABLE_BYTES - TEMPLATE_BYTES);
  struct ShipDesign *first = design_in(designs, FIRST_STARBASE), *second = design_in(designs, SECOND_STARBASE);
  first->total_built = first->total_remaining = 1;
  *design_table(DS_SB_DESIGNS, player) = designs;
  for (uint16_t i = 1; i < STARBASE_DESIGNS_PER_PLAYER; i++) design_in(designs, i)->flags |= DESIGN_FLAG_FREE;
  const bool second_planet = (int16_t)g_universe_size_index > 0;
  if (primary_trait(player) == PRIMARY_TRAIT_PACKET_PHYSICS) {
    first->slots[0].item = MASS_DRIVER;
    first->slots[0].count = 1;
    if (!second_planet) return;
  } else if (primary_trait(player) == PRIMARY_TRAIT_INTERSTELLAR_TRAVELER && (g_game_flags & GAME_TUTORIAL) == 0) {
    first->slots[0].item = STARGATE;
    first->slots[0].count = 1;
    if (!second_planet) return;
    *second = *design_in(designs, GATE_BASE);
    set_design_number(second, STARBASE_DESIGN_BASE + SECOND_STARBASE);
  } else if (primary_trait(player) == PRIMARY_TRAIT_ALTERNATE_REALITY) {
    struct Planet *home = planet_row(player_row(player)->home_planet_id);
    *second = *first;
    set_design_number(second, STARBASE_DESIGN_BASE + SECOND_STARBASE);
    *first = *design_in(designs, COLONY_BASE);
    set_design_number(first, STARBASE_DESIGN_BASE + FIRST_STARBASE);
    add_second_starbase(player, first);
    first->total_built = first->total_remaining = 0;
    home->starbase_low = (uint16_t)((home->starbase_low & ~STARBASE_LOW_MASK) | SECOND_STARBASE);
    return;
  } else {
    return;
  }
  add_second_starbase(player, second);
  second->total_built = second->total_remaining = 1;
}

/* What the player's record says at the start of a game. */
static void reset_player(uint16_t player, uint16_t home)
{
  enum { HUMAN_RESEARCH = 15, SAME_FIELD = 6, ONE_STARBASE = 1 << PLAYER_SB_COUNT_SHIFT };
  struct Player *row = player_row(player);
  row->player_id = (uint8_t)player;
  row->home_planet_id = home;
  suit_environment(row, planet_row(home));
  if ((row->status_flags & PLAYER_STATUS_COMPUTER) == 0) row->research_percent = HUMAN_RESEARCH;
  row->research_fields = SAME_FIELD << RESEARCH_NEXT_SHIFT | FIELD_ENERGY;
  row->research_last_year_maybe = 0;
  row->rank = 0;
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++) row->relations[other] = 0;
  row->fleet_and_sb_counts = (uint16_t)((row->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK) | ONE_STARBASE);
}

static void make_home_worlds(const struct HomeWorlds *homes)
{
  enum { MOST_POINTS = 50 };
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    const uint16_t number = homes->planets[player];
    struct Planet *home = planet_row(number);
    settle_home_world(player, number);
    int16_t points = CALLS(race_points, row_at(player));
    points = points > MOST_POINTS ? MOST_POINTS : CALLS(race_points, row_at(player));
    if ((player_row(player)->status_flags & PLAYER_STATUS_COMPUTER) != 0) points = MOST_POINTS;
    add_colonists(player, home);
    spend_leftover_points(player, home, points);
    if (primary_trait(player) == PRIMARY_TRAIT_ALTERNATE_REALITY) {
      set_installations(home, 0, 0);
      home->installations_2 &= ~(uint32_t)PLANET_DEFENSES_MASK;
    }
    reset_player(player, number);
    make_starbases(player);
  }
}

/* ---- the starting fleets ---- */

/* The templates of ships (2:0x088e). */
enum {
  SHIP_SMAUGARIAN_PEEPING_TOM = 2, SHIP_ARMED_PROBE = 3, SHIP_LONG_RANGE_SCOUT = 4, SHIP_SHADOW_SLEUTH = 5, SHIP_SHADOW_TRANSPORT = 1, SHIP_TEAMSTER = 6,
  SHIP_STALWART_DEFENDER = 7, SHIP_SWASHBUCKLER = 8, SHIP_SANTA_MARIA = 9, SHIP_PINTA = 10, SHIP_MAYFLOWER = 11, SHIP_SPORE_CLOUD = 12, SHIP_GADFLY = 13,
  SHIP_COTTON_PICKER = 14, SHIP_POTATO_BUG = 15, SHIP_LITTLE_HEN = 16, SHIP_CHANGE_OF_HEART = 17, SHIP_SPEED_TURTLE = 18
};
static uint16_t add_new_ship(uint16_t player, uint16_t planet, uint16_t template) { return CALL16(add_starting_ship, player, planet, template, 1); }
static void add_known_ship(uint16_t player, uint16_t planet, uint16_t design) { CALL(add_starting_ship, player, planet, design, 0); }

static void add_scouts(uint16_t player, uint16_t home, int16_t trait)
{
  const struct Player *row = player_row(player);
  switch (trait) {
    case PRIMARY_TRAIT_PACKET_PHYSICS: add_new_ship(player, home, SHIP_LONG_RANGE_SCOUT); break;
    case PRIMARY_TRAIT_WAR_MONGER:
      add_new_ship(player, home, SHIP_ARMED_PROBE);
      if (row->tech_levels[FIELD_CONSTRUCTION] < 3) break;
      add_new_ship(player, home, SHIP_STALWART_DEFENDER);
      add_new_ship(player, home, SHIP_GADFLY);
      break;
    case PRIMARY_TRAIT_ALL_TRADES:
      add_new_ship(player, home, SHIP_ARMED_PROBE);
      add_new_ship(player, home, SHIP_LONG_RANGE_SCOUT);
      break;
    case PRIMARY_TRAIT_SUPER_STEALTH:
      add_new_ship(player, home, row->tech_levels[FIELD_ENERGY] >= 2 ? SHIP_SHADOW_SLEUTH : SHIP_SMAUGARIAN_PEEPING_TOM);
      if ((row->status_flags & PLAYER_STATUS_COMPUTER) == 0) add_new_ship(player, home, SHIP_SHADOW_TRANSPORT);
      break;
    default: add_new_ship(player, home, SHIP_SMAUGARIAN_PEEPING_TOM); break;
  }
}
static void add_colony_ships(uint16_t player, uint16_t home, int16_t trait)
{
  switch (trait) {
    case PRIMARY_TRAIT_HYPER_EXPANSION: {
      const uint16_t design = add_new_ship(player, home, SHIP_SPORE_CLOUD);
      add_known_ship(player, home, design);
      add_known_ship(player, home, design);
      break;
    }
    case PRIMARY_TRAIT_INTERSTELLAR_TRAVELER: add_new_ship(player, home, SHIP_MAYFLOWER); break;
    case PRIMARY_TRAIT_ALTERNATE_REALITY: add_new_ship(player, home, SHIP_PINTA); break;
    default: add_new_ship(player, home, SHIP_SANTA_MARIA); break;
  }
}

/* Planet.driver_target: bits 10 to 13 = the speed of the mass driver. */
static void set_driver_speed(struct Planet *planet)
{
  enum { SPEED_MASK = 15360, FIRST_SPEED = 1024 };
  planet->driver_target = (uint16_t)((planet->driver_target & ~SPEED_MASK) | FIRST_SPEED);
}
/* A free planet between 15 and 23 percent of the universe's width away from the home world, else the closest one that is not. */
static uint32_t find_second_planet(uint16_t home, int16_t count)
{
  enum { TOO_FAR = 10000000, LEAST_PERCENT = 15, MOST_PERCENT = 23 };
  const int32_t size = (int16_t)g_universe_size, low = size * LEAST_PERCENT / 100, high = size * MOST_PERCENT / 100;
  const uint32_t place = planet_position(home);
  uint32_t chosen = 0, closest = 0;
  int32_t best = TOO_FAR;
  int16_t found = 0;
  for (uint16_t i = 0; i < count; i++) {
    const uint32_t planet = MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + i * sizeof(struct Planet)));
    if (FAR_AT(struct Planet, planet)->owner != OWNER_NONE) continue;
    const int32_t distance = distance_squared(planet_position(i), place);
    if (distance >= low * low && distance <= high * high) {
      if (random_number(++found) == 0) chosen = planet;
    } else if (chosen == 0 && distance < best) {
      best = distance;
      closest = planet;
    }
  }
  return chosen != 0 ? chosen : closest;
}
/* Change a planet until it is worth 10 percent to the player; after 100 tries it gets the environment of the home world. */
static void make_habitable(uint32_t planet_at, uint16_t player, const struct Planet *home)
{
  enum { WORTH = 10, TRIES = 100, STEPS = 97 };
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  int16_t tries = 0;
  while (CALLS(planet_value, ARG32(planet_at), player) < WORTH && tries++ < TRIES) {
    for (uint16_t axis = 0; axis < ENVIRONMENT_AXES; axis++) {
      planet->env_original[axis] = (uint8_t)(random_number(STEPS) + 2);
      planet->env_current[axis] = planet->env_original[axis];
    }
  }
  if (tries < TRIES) return;
  memcpy(planet->env_current, home->env_current, sizeof planet->env_current);
  memcpy(planet->env_original, home->env_original, sizeof planet->env_original);
}
/* Races with stargates or packets have a second planet, with a starbase and two fifths of the colonists. */
static void add_second_planet(uint16_t player, uint16_t home_number, int16_t count)
{
  enum { FACTORIES = 4, MINES = 10, MINERAL_RANGE = 200, LEAST_MINERALS = 100 };
  const uint32_t planet_at = find_second_planet(home_number, count);
  struct Planet *planet = FAR_AT(struct Planet, planet_at), *home = planet_row(home_number);
  set_driver_speed(planet);
  make_habitable(planet_at, player, home);
  planet->owner = player;
  planet->flags |= PLANET_FLAG_HAS_STARBASE;
  planet->starbase_low = (uint16_t)((planet->starbase_low & ~STARBASE_LOW_MASK) | SECOND_STARBASE);
  planet->installations_2 &= ~(uint32_t)ARTIFACT;
  set_installations(planet, FACTORIES, MINES);
  planet->surface_cargo[CARGO_COLONISTS] = (uint32_t)((int32_t)(home->surface_cargo[CARGO_COLONISTS] * 2) / 5);
  set_population_estimate(planet);
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) planet->surface_cargo[kind] = (uint32_t)(random_number(MINERAL_RANGE) + LEAST_MINERALS);
  planet->installations_2 &= ~(uint32_t)SCANNER_MASK;
  home->surface_cargo[CARGO_COLONISTS] = (uint32_t)((int32_t)(home->surface_cargo[CARGO_COLONISTS] * 4) / 5);
  set_population_estimate(home);
  add_known_ship(player, planet->id, 0);
}

static void add_special_ships(uint16_t player, uint16_t home, int16_t trait, int16_t planet_count)
{
  const bool second_planet = (int16_t)g_universe_size_index > 0;
  switch (trait) {
    case PRIMARY_TRAIT_SPACE_DEMOLITION:
      add_new_ship(player, home, SHIP_LITTLE_HEN);
      add_new_ship(player, home, SHIP_SPEED_TURTLE);
      break;
    case PRIMARY_TRAIT_CLAIM_ADJUSTER: add_new_ship(player, home, SHIP_CHANGE_OF_HEART); break;
    case PRIMARY_TRAIT_INTERSTELLAR_TRAVELER:
      add_new_ship(player, home, SHIP_STALWART_DEFENDER);
      add_new_ship(player, home, SHIP_SWASHBUCKLER);
      if (second_planet) add_second_planet(player, home, planet_count);
      break;
    case PRIMARY_TRAIT_PACKET_PHYSICS:
      if (second_planet) add_second_planet(player, home, planet_count);
      break;
    case PRIMARY_TRAIT_ALL_TRADES:
      add_new_ship(player, home, player_row(player)->tech_levels[FIELD_CONSTRUCTION] >= 4 ? SHIP_SWASHBUCKLER : SHIP_TEAMSTER);
      add_new_ship(player, home, SHIP_STALWART_DEFENDER);
      add_new_ship(player, home, SHIP_COTTON_PICKER);
      break;
    default: break;
  }
  if (has_trait(player, TRAIT_BASIC_MINING) || !has_trait(player, TRAIT_REMOTE_MINING)) return;
  add_known_ship(player, home, add_new_ship(player, home, SHIP_POTATO_BUG));
}

/* The better parts to try in a slot, best first, when it holds one of the simplest parts of its kind. */
struct PartChoice { uint8_t count, items[4]; };
static struct PartChoice better_parts(const struct DesignSlot *slot, uint16_t hull, int8_t radiation)
{
  enum { ENGINE = 1, SCANNER = 2, SHIELD = 4, ARMOR = 8, BEAM = 16, TORPEDO = 32, BOMB = 64, ROBOT = 128 };
  enum { ANY_RADIATION = -1, COLONIZER = 15, STANDS_RADIATION = 85 };
  static const struct PartChoice nothing = {0, {0}}, engines = {4, {10, 4, 2, 3}}, scanners = {3, {4, 2, 1}}, plates = {2, {2, 1}}, beams = {2, {3, 1}},
                                 launchers = {1, {1}}, robots = {2, {2, 0}}, safe_engines = {3, {4, 2, 3}};
  const bool simple = slot->item <= 1;
  switch (slot->category) {
    case ENGINE:
      if (slot->item != 1) return nothing;
      /* the first engine radiates: that harms colonists */
      return radiation == ANY_RADIATION || hull != COLONIZER || radiation >= STANDS_RADIATION ? engines : safe_engines;
    case SCANNER: return simple ? scanners : nothing;
    case SHIELD:
    case ARMOR: return simple ? plates : nothing;
    case BEAM: return simple ? beams : nothing;
    case TORPEDO:
    case BOMB: return slot->item == 0 ? launchers : nothing;
    case ROBOT: return simple ? robots : nothing;
    default: return nothing;
  }
}
enum { UNIVERSE_PART_AT = -292 };
/* Put the best parts the player can build into the starting designs. */
static void improve_designs(uint16_t player)
{
  enum { USABLE = 1 };
  const struct Player *row = player_row(player);
  for (int16_t i = 0; i < (int8_t)row->design_count; i++) {
    struct ShipDesign *design = design_in(*design_table(DS_SHIP_DESIGNS, player), (uint16_t)i);
    for (uint16_t s = 0; s < design->slot_count; s++) {
      struct DesignSlot *slot = &design->slots[s], *part = &BP_LOCAL(struct DesignSlot, UNIVERSE_PART_AT);
      *part = *slot;
      const struct PartChoice choice = better_parts(slot, design->hull, row->env_center[RADIATION]);
      for (uint16_t k = 0; k < choice.count; k++) {
        part->item = choice.items[k];
        if (CALL16(check_item_usable, bp_near(UNIVERSE_PART_AT)) != USABLE) continue;
        slot->item = part->item;
        break;
      }
    }
  }
}

/* The ship designs and the first fleets of every player. */
static void make_starting_fleets(int16_t planet_count)
{
  enum { TABLE_HEAP = 6, DESIGN_HEAP = 7, DESIGN_BYTES = SHIP_DESIGNS_PER_PLAYER * sizeof(struct ShipDesign) };
  g_fleet_count = 0;
  g_fleet_table = CALL(heap_alloc, sizeof(FARPTR), TABLE_HEAP);
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    g_current_player = player;
    const uint32_t designs = CALL(heap_alloc, DESIGN_BYTES, DESIGN_HEAP);
    memset(LIN(designs), 0, DESIGN_BYTES);
    for (uint16_t i = 0; i < SHIP_DESIGNS_PER_PLAYER; i++) design_in(designs, i)->flags |= DESIGN_FLAG_FREE;
    *design_table(DS_SHIP_DESIGNS, player) = designs;
    const uint16_t home = player_row(player)->home_planet_id;
    const int16_t trait = primary_trait(player);
    add_scouts(player, home, trait);
    if (trait == PRIMARY_TRAIT_PACKET_PHYSICS) set_driver_speed(planet_row(home));
    add_colony_ships(player, home, trait);
    add_special_ships(player, home, trait, planet_count);
    improve_designs(player);
    if (primary_trait(player) == PRIMARY_TRAIT_ALTERNATE_REALITY) planet_row(home)->installations_2 |= SCANNER_MASK;
  }
  g_current_player = NO_PLAYER;
}

/* ---- the rest of a new game ---- */

static void make_battle_plans(void)
{
  enum { PLANS = 5, PLAN_HEAP = 7 };
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    g_battle_plan_counts[player] = PLANS;
    const uint32_t plans = CALL(heap_alloc, BATTLE_PLANS_PER_PLAYER * sizeof(struct BattlePlan), PLAN_HEAP);
    *design_table(DS_BATTLE_PLAN_PTRS, player) = plans;
    for (uint16_t i = 0; i < PLANS; i++) CALL(add_battle_plan, ARG32(plans + i * sizeof(struct BattlePlan)), i, player);
  }
}

/* Move a wormhole to the best of 100 random places, or to the first perfect one. */
static uint32_t place_wormhole(uint32_t hole_at, uint32_t best_place)
{
  enum { TRIES = 100, WORST = 16 };
  struct MapObject *hole = FAR_AT(struct MapObject, hole_at);
  int16_t best = WORST;
  for (uint16_t tries = 0; tries < TRIES; tries++) {
    hole->x = (uint16_t)(random_number((int16_t)g_universe_size) + UNIVERSE_ORIGIN);
    hole->y = (uint16_t)(random_number((int16_t)g_universe_size) + UNIVERSE_ORIGIN);
    const int16_t crowding = CALLS(map_place_crowding, ARG32(hole_at));
    if (crowding == 0) return best_place;
    if (crowding >= best) continue;
    best = crowding;
    best_place = hole->xy;
  }
  hole->xy = best_place;
  return best_place;
}
static void make_wormholes(uint32_t last_place)
{
  static const uint8_t ranges[] = {3, 3, 5, 4, 5}, least[] = {0, 1, 1, 3, 4}; /* pairs, by the size of the universe */
  enum { WORMHOLE = 2, STABILITIES = 3, STABILITY_MASK = 3 };
  const int16_t pairs = (int16_t)(random_number(ranges[g_universe_size_index]) + least[g_universe_size_index]);
  for (int16_t i = 0; i < pairs; i++) {
    uint16_t first_id = 0;
    for (uint16_t end = 0; end < 2; end++) {
      const uint32_t hole_at = CALL(create_map_object, 0, WORMHOLE);
      const uint16_t stability = (uint16_t)random_number(STABILITIES);
      struct MapObject *hole = FAR_AT(struct MapObject, hole_at);
      hole->wormhole_state = (uint16_t)((hole->wormhole_state & ~STABILITY_MASK) | (stability & STABILITY_MASK));
      if (end == 0) {
        first_id = hole->id_kind;
      } else {
        struct MapObject *first = FAR_AT(struct MapObject, CALL(map_object_by_id, first_id));
        hole->wormhole_partner = first->id_kind;
        first->wormhole_partner = hole->id_kind;
      }
      last_place = place_wormhole(hole_at, last_place);
    }
  }
}

/* The only person in the game, or -1 when there are more or none. The computer players get a password on the way. */
static int16_t find_only_person(void)
{
  enum { AI_KIND_PERSON_AWAY = 224 /* a computer keeps house for a person */, COMPUTER_PASSWORD = 156085230 };
  int16_t person = -1;
  for (int16_t player = 0; player < (int16_t)g_player_count; player++) {
    struct Player *row = player_row((uint16_t)player);
    if ((row->status_flags & PLAYER_STATUS_COMPUTER) != 0 && (row->status_flags & PLAYER_AI_KIND_MASK) != AI_KIND_PERSON_AWAY) {
      row->password = COMPUTER_PASSWORD;
      continue;
    }
    if (person != -1) return -1;
    person = player;
  }
  return person;
}
/* In a game for one person everybody is an enemy of everybody. */
static void make_all_enemies(void)
{
  enum { ENEMY = 2 };
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++)
    for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++)
      if (other != player) player_row(player)->relations[other] = ENEMY;
}

enum { UNIVERSE_FRAME = 316, UNIVERSE_EXTENSION_AT = -316, UNIVERSE_CATCH_AT = -144, UNIVERSE_RECORD_AT = -122, UNIVERSE_COUNT_AT = -6 };

/* The file with the places and names of the planets, 4 bytes each: x less that of the planet before, y, name. */
static bool write_universe_file(int16_t count)
{
  enum { CANNOT_CREATE = 20, END_BLOCK = 0, Y_SHIFT = 10, NAME_SHIFT = 22, X_MASK = 1023, Y_MASK = 4095 };
  push32(ds_far(DS_GAME_FILE_NAME));
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(DS_FILE_NAME_FORMAT), MK_FP(rt_ss, rt_sp));
  drop_words(2);
  if (CALL16(create_player_file, 0, NO_PLAYER, 0) == 0) {
    CALL(show_message, CANNOT_CREATE, MB_ICONHAND);
    return false;
  }
  CALL(write_block, BLK_GAME_HEADER, sizeof(struct GameHeader), ARG32(ds_far(DS_GAME_HEADER)));
  int16_t before = UNIVERSE_ORIGIN;
  for (int16_t i = 0; i < count; i++) {
    const PointUA place = *place_of((uint16_t)i);
    const uint32_t name = NEAR_AT(uint16_ua, DS_PLANET_NAME_NUMBERS + 2 * i);
    BP_LOCAL(uint32_ua, UNIVERSE_RECORD_AT) = name << NAME_SHIFT | (uint32_t)(place.y & Y_MASK) << Y_SHIFT | (uint32_t)(diff16((uint16_t)place.x, (uint16_t)before) & X_MASK);
    CALL(write_file, ARG32(bp_far(UNIVERSE_RECORD_AT)), sizeof(uint32_t));
    before = place.x;
  }
  BP_LOCAL(uint16_ua, UNIVERSE_COUNT_AT) = g_player_count;
  CALL(write_block, END_BLOCK, sizeof(uint16_t), ARG32(bp_far(UNIVERSE_COUNT_AT)));
  CALL(close_read_file);
  return true;
}

/* Load the turn of the only person, or show the game as its host. */
static bool open_new_game(int16_t person)
{
  enum { CANNOT_LOAD = 27 };
  if ((g_game_flags & GAME_ONE_PERSON) == 0) {
    g_current_player = NO_PLAYER;
    g_order_log_length = 0;
    CALL(update_caption_and_panels);
    return true;
  }
  CALL(close_game);
  print_int(bp_far(UNIVERSE_EXTENSION_AT), g_fmt_player_number, (uint16_t)(person + 1));
  if (CALL16(load_game, DS_GAME_FILE_NAME, bp_near(UNIVERSE_EXTENSION_AT)) == 0) {
    CALL(show_message, CANNOT_LOAD, MB_ICONHAND);
    return false;
  }
  g_current_player = (uint16_t)person;
  CALL(update_caption_and_panels);
  SendMessage(g_main_window, WM_COMMAND, CMD_GAME_LOADED, 0);
  return true;
}

/* create_game: make a new game from its settings and its players, and write its files.
 * Tag: 15:0x1334 FUN_1070_1334, FAR CDECL (only the files: 0 = open the game as well); AX = 0 when it failed.
 * g_catch_buffer still points into this frame when the function is done. In a game for one person 4:0x02ca can make the window DS:0x154 as high as
 * a return address this function left on the stack (0x38b1); return addresses are not mirrored, so the C version gives it another height there. */
DECOMP(15, 0x1334, create_game, FAR_CDECL)
uint16_t create_game(uint16_t only_files)
{
  enum { SPAN_PAST_ORIGIN = 2000 };
  FRAME_ENTER_REGS(UNIVERSE_FRAME, 2);
  g_universe_size = (uint16_t)((g_universe_size_index + 1) * UNIVERSE_SIZE_UNIT);
  g_universe_max_coord_maybe = (uint16_t)(g_universe_size + SPAN_PAST_ORIGIN);
  const int16_t count = scatter_planets();
  if ((g_game_flags_high & GAME_HIGH_CLUMPS) != 0) draw_planets_together(count);
  name_planets(count);
  g_planet_count = (uint16_t)count;
  g_catch_buffer = bp_near(UNIVERSE_CATCH_AT);
  if (CATCH_ERRORS(g_catch_buffer)) {
    CALL(close_game);
    FRAME_LEAVE();
    return 0;
  }
  make_planets(count);
  make_starting_minerals();
  struct HomeWorlds homes = {0};
  choose_home_worlds(&homes, count);
  prepare_players(&homes);
  make_home_worlds(&homes);
  make_starting_fleets(count);
  if (planet_row(0)->owner == OWNER_NONE) memset(planet_row(0)->surface_cargo, 0, MINERAL_COUNT * sizeof(uint32_t));
  make_battle_plans();
  g_planet_count_in_game = (uint16_t)count;
  make_wormholes(homes.place);
  const int16_t person = find_only_person();
  g_game_flags = (uint8_t)((g_game_flags & ~GAME_ONE_PERSON) | (person != -1 ? GAME_ONE_PERSON : 0));
  if (person != -1) make_all_enemies();
  if ((g_game_flags & GAME_TUTORIAL) == 0) g_game_id = GetTickCount();
  if (!write_universe_file(count)) {
    CALL(close_game);
    FRAME_LEAVE();
    return 0;
  }
  for (int16_t player = -1; player < (int16_t)g_player_count; player++) CALL(write_game_file, DS_GAME_FILE_NAME, player, 0);
  const uint16_t done = only_files != 0 || open_new_game(person);
  FRAME_LEAVE();
  return done;
}

/* ---- the conditions of victory ---- */

static uint8_t *condition_byte(uint16_t header, uint16_t condition) { return &NEAR_AT(struct GameHeader, header).victory_conditions[condition]; }

/* computer_race: the race of a computer player.
 * Tag: 15:0x694a FUN_1070_694a, FAR CDECL (kind of race, level 0 to 3); DX:AX = far pointer to it in the code segment. */
DECOMP(15, 0x694a, computer_race, FAR_CDECL)
uint32_t computer_race(uint16_t kind, uint16_t level)
{
  enum { RACES_CS_AT = 97, LEVELS = 4 };
  return MK_FP(SEG_SEL(15), (uint16_t)((uint16_t)(kind * LEVELS + level) * sizeof(struct Player) + RACES_CS_AT));
}

/* enable_victory_condition: let a condition of victory count, or not.
 * Tag: 15:0x6962 FUN_1070_6962, FAR CDECL (header: near pointer, condition, 0 = off); no result. */
DECOMP(15, 0x6962, enable_victory_condition, FAR_CDECL)
void enable_victory_condition(uint16_t header, uint16_t condition, uint16_t on)
{
  uint8_t *byte = condition_byte(header, condition);
  *byte = (uint8_t)((*byte & CONDITION_VALUE_MASK) | (on != 0 ? CONDITION_COUNTS : 0));
}

/* victory_condition_counts: does this condition of victory count?
 * Tag: 15:0x698a FUN_1070_698a, FAR CDECL (header: near pointer, condition); AX = 1 or 0. */
DECOMP(15, 0x698a, victory_condition_counts, FAR_CDECL)
uint16_t victory_condition_counts(uint16_t header, uint16_t condition)
{
  return (*condition_byte(header, condition) & CONDITION_COUNTS) != 0;
}

/* victory_condition_value: the value of a condition of victory.
 * Tag: 15:0x6a04 FUN_1070_6a04, FAR CDECL (header: near pointer, condition, 0 = as the players see it, else in steps); AX = the value.
 * No more conditions must be met than are switched on (the technology level and its fields are one); those are always the ones of the game in memory. */
DECOMP(15, 0x6a04, victory_condition_value, FAR_CDECL)
uint16_t victory_condition_value(uint16_t header, uint16_t condition, uint16_t in_steps)
{
  enum { LEAST_LEVEL = 8, LEAST_FIELDS = 2 };
  const uint16_t steps = *condition_byte(header, condition) & CONDITION_VALUE_MASK;
  if (in_steps != 0) return steps;
  switch (condition) {
    case CONDITION_PLANETS: return (uint16_t)((steps + 4) * 5);
    case CONDITION_TECH_LEVEL: return (uint16_t)(steps + LEAST_LEVEL);
    case CONDITION_TECH_FIELDS: return (uint16_t)(steps + LEAST_FIELDS);
    case CONDITION_SCORE: return (uint16_t)((steps + 1) * 1000);
    case CONDITION_SECOND_PLACE: return (uint16_t)((steps + 2) * 10);
    case CONDITION_CAPACITY:
    case CONDITION_CAPITAL_SHIPS: return (uint16_t)((steps + 1) * 10);
    case CONDITION_HIGHEST_SCORE:
    case CONDITION_YEARS: return (uint16_t)((steps + 3) * 10);
    case CONDITIONS_NEEDED: {
      uint16_t on = 0;
      for (uint16_t other = 0; other < CONDITIONS_NEEDED; other++)
        if (other != CONDITION_TECH_FIELDS && (*condition_byte(DS_GAME_HEADER, other) & CONDITION_COUNTS) != 0) on++;
      return steps > on ? on : steps;
    }
    default: return steps;
  }
}

/* set_victory_value: set the value of a condition of victory, within its limits.
 * Tag: 15:0x69a2 FUN_1070_69a2, FAR CDECL (header: near pointer, condition, value in steps); AX = the value it got. */
DECOMP(15, 0x69a2, set_victory_value, FAR_CDECL)
int16_t set_victory_value(uint16_t header, uint16_t condition, int16_t value)
{
  enum { FRAME = 4 };
  static const uint8_t most[] = {16, 18, 4, 19, 28, 49, 29, 87, 7, 47};
  FRAME_ENTER_REGS(FRAME, 2);
  if (value < 0) value = 0;
  else if (value > most[condition]) value = most[condition];
  uint8_t *byte = condition_byte(header, condition);
  *byte = (uint8_t)((*byte & CONDITION_COUNTS) | value);
  if (condition == CONDITIONS_NEEDED) {
    const int16_t possible = CALLS(victory_condition_value, header, condition, 0);
    if (possible != value) *byte = (uint8_t)((*byte & CONDITION_COUNTS) | possible);
    value = possible;
  }
  FRAME_LEAVE();
  return value;
}

/* ---- games without questions ---- */

enum { DEFINITION_FRAME = 124, DEFINITION_CURSOR_AT = -28, DEFINITION_CATCH_AT = -50, DEFINITION_NUMBERS_AT = -122 };
/* Why a definition file was refused: the number of a text, or one of these. */
enum { DEFINITION_GOOD = 0, DEFINITION_REFUSED = -1 /* the user knows it already */, DEFINITION_TITLE = 6, DEFINITION_UNIVERSE = 7, DEFINITION_FLAGS = 8, DEFINITION_PLAYERS = 9, DEFINITION_SHORT = 12 };

static uint32_t next_definition_line(void) { return CALL(next_line, bp_near(DEFINITION_CURSOR_AT)); }
static bool definition_ended(void) { return (uint16_t)BP_LOCAL(uint32_ua, DEFINITION_CURSOR_AT) >= (uint16_t)g_definition_end; }
static uint32_t definition_number(uint16_t n) { return BP_LOCAL(uint32_ua, DEFINITION_NUMBERS_AT + 4 * n); }
static int16_t parse_definition(uint32_t line, uint16_t most) { return CALLS(parse_numbers, ARG32(line), bp_near(DEFINITION_NUMBERS_AT), most); }
static void copy_text(uint16_t to, uint32_t from) { strcpy(LINN(to), LIN(from)); }
static void copy_race(uint16_t player, uint32_t from) { memcpy(player_row(player), LIN(from), sizeof(struct Player)); }
static uint16_t race_name(uint16_t n) { return NEAR_AT(uint16_ua, DS_RACE_NAMES + 2 * n); }
static void append_text(uint16_t to, uint16_t from) { strcat(LINN(to), LINN(from)); }
static uint16_t plural_at(uint16_t race) { return (uint16_t)(race + offsetof(struct Player, plural_name)); }
static uint16_t name_at(uint16_t player) { return (uint16_t)(row_at(player) + offsetof(struct Player, name)); }

/* Line 2: the size, density and distance of the universe, and a random seed. */
static int16_t read_universe_line(void)
{
  enum { NUMBERS = 4, LAST_SIZE = 4 };
  const int16_t count = parse_definition(next_definition_line(), NUMBERS);
  if (count == -1) return DEFINITION_UNIVERSE;
  for (uint16_t i = 0; i < count && i < NUMBERS - 1; i++)
    if (definition_number(i) > LAST_SIZE || (definition_number(i) == LAST_SIZE && i != 0)) return DEFINITION_UNIVERSE;
  if (count >= 1) g_universe_size_index = (uint16_t)definition_number(0);
  if (count >= 2) g_planet_density = (uint16_t)definition_number(1);
  if (count >= 3) g_starting_distance = (uint16_t)definition_number(2);
  if (count >= NUMBERS) CALL(seed_random, ARG32(definition_number(3)));
  return DEFINITION_GOOD;
}
/* Line 3: up to seven settings, 0 or 1 each. */
static int16_t read_flags_line(void)
{
  const int16_t count = parse_definition(next_definition_line(), SETTINGS + 1);
  if (count == -1) return DEFINITION_FLAGS;
  for (uint16_t i = 0; i < count; i++)
    if (definition_number(i) > 1) return DEFINITION_FLAGS;
  for (uint16_t i = 0; i < count && i < SETTINGS; i++)
    g_game_flags = (uint8_t)((g_game_flags & ~setting_flags[i]) | (definition_number(i) != 0 ? setting_flags[i] : 0));
  if (count > SETTINGS) g_game_flags_high = (uint8_t)((g_game_flags_high & ~GAME_HIGH_CLUMPS) | definition_number(SETTINGS));
  return DEFINITION_GOOD;
}

/* "#race level" makes a computer player, 0 = any. The original swaps the two limits: race 5 is refused, and levels 5 and 6 pass, whose races are
 * those of the next kinds. */
static bool add_computer_player(uint16_t player, uint32_t line)
{
  enum { NUMBERS = 2, MOST_RACE = 4, MOST_LEVEL = 6, RACES = 6, LEVELS = 4, LEVEL_SHIFT = 2, KIND_SHIFT = 5 };
  const int16_t count = parse_definition(MK_FP(FP_SEG(line), (uint16_t)(FP_OFF(line) + 1)), NUMBERS);
  int16_t race = (int16_t)definition_number(0), level = (int16_t)definition_number(1);
  if (count < NUMBERS || race < 0 || race > MOST_RACE || level < 0 || level > MOST_LEVEL) return false;
  level = level == 0 ? random_number(LEVELS) : (int16_t)(level - 1);
  race = race == 0 ? random_number(RACES) : (int16_t)(race - 1);
  copy_race(player, CALL(computer_race, race, level));
  uint8_t *status = &player_row(player)->status_flags;
  *status = (uint8_t)((*status & ~(PLAYER_AI_KIND_MASK | PLAYER_AI_LEVEL_MASK)) | PLAYER_STATUS_COMPUTER | race << KIND_SHIFT | (level << LEVEL_SHIFT & PLAYER_AI_LEVEL_MASK));
  return true;
}
/* The line of a player: a computer player, or the name of a race file. A race file of another version passes the check (the answer is 0xffff, not 0):
 * the player then gets the race that was in DS:0x51b4 before. */
static int16_t read_player_line(uint16_t player)
{
  enum { FIRST_PLAYER_LINE = 5, BAD_PLAYER = 10 };
  const uint32_t line = next_definition_line();
  if (definition_ended()) return DEFINITION_SHORT;
  if (player > 0 && *FAR_AT(uint8_t, line) == '#') {
    if (add_computer_player(player, line)) return DEFINITION_GOOD;
    copy_text(DS_TEXT_BUFFER, line);
  } else {
    copy_text(DS_TEXT_BUFFER, line);
    if (CALL16(check_game_file, DS_TEXT_BUFFER, 0) != 0) {
      copy_race(player, ds_far(DS_CHOSEN_RACE));
      return DEFINITION_GOOD;
    }
  }
  push32(line);
  print_int(ds_far(DS_TEXT_BUFFER), game_text(BAD_PLAYER), (uint16_t)(player + FIRST_PLAYER_LINE));
  drop_words(2);
  MessageBox(GetFocus(), ds_far(DS_TEXT_BUFFER), ds_far(DS_CAPTION_RACE), MB_ICONHAND);
  return DEFINITION_REFUSED;
}

static void set_victory(uint16_t condition, int16_t value) { CALL(set_victory_value, DS_GAME_HEADER, condition, (uint16_t)value); }
static void enable_victory(uint16_t condition) { CALL(enable_victory_condition, DS_GAME_HEADER, condition, 1); }
static bool number_between(uint16_t n, int32_t least, int32_t most)
{
  const int32_t number = (int32_t)definition_number(n);
  return number >= least && number <= most;
}
/* The conditions of victory, one on each line: 0, or 1 with its value. The second line has two values; the last one says how many conditions must be
 * met, and after how many years. */
static bool read_victory_line(uint16_t line, int16_t count)
{
  static const struct { uint8_t condition, step; int16_t least, most; } lines[] = {
      {0, 5, 20, 100}, {1, 1, 8, 26}, {3, 100, 1000, 20000}, {4, 10, 20, 300}, {5, 10, 10, 500}, {6, 10, 10, 300}, {7, 10, 30, 900}, {9, 10, 30, 500}};
  enum { TECH_LINE = 1, TECH_FIELDS = 2, LEAST_FIELDS = 2, MOST_FIELDS = 6, LAST_LINE = 7, MOST_NEEDED = 7, HUNDREDS = 2, SCORE_STEP = 1000 };
  if (count < 1 || definition_number(0) > (line == LAST_LINE ? MOST_NEEDED : 1)) return false;
  if (definition_number(0) == 0) return true;
  if (count < (line == TECH_LINE ? 3 : 2) || !number_between(1, lines[line].least, lines[line].most)) return false;
  if (line == TECH_LINE && !number_between(2, LEAST_FIELDS, MOST_FIELDS)) return false;
  if (line == LAST_LINE) set_victory(CONDITIONS_NEEDED, (int16_t)definition_number(0));
  else enable_victory(lines[line].condition);
  if (line == TECH_LINE) enable_victory(TECH_FIELDS);
  const int16_t step = line == HUNDREDS ? SCORE_STEP : lines[line].step;
  set_victory(lines[line].condition, (int16_t)(((int16_t)definition_number(1) - lines[line].least) / step));
  if (line == TECH_LINE) set_victory(TECH_FIELDS, (int16_t)(definition_number(2) - LEAST_FIELDS));
  return true;
}
static int16_t read_victory_lines(void)
{
  enum { LINES = 8, TECH_LINE = 1, FIRST_LINE = 5, BAD_CONDITION = 11 };
  for (uint16_t line = 0; line < LINES; line++) {
    const int16_t count = parse_definition(next_definition_line(), line == TECH_LINE ? 3 : 2);
    if (definition_ended()) return DEFINITION_SHORT;
    if (read_victory_line(line, count)) continue;
    print_int(ds_far(DS_TEXT_BUFFER), game_text(BAD_CONDITION), (uint16_t)(g_player_count + FIRST_LINE + line));
    MessageBox(GetFocus(), ds_far(DS_TEXT_BUFFER), ds_far(DS_CAPTION_VICTORY), MB_ICONHAND);
    return DEFINITION_REFUSED;
  }
  return DEFINITION_GOOD;
}

/* The last line: the name of the game file, with or without its extension. */
static void read_file_name_line(void)
{
  enum { EXTENSION = 3, NEXT_LINE = 4 };
  const uint32_t line = next_definition_line();
  const uint16_t last = (uint16_t)(strlen(LIN(line)) - 1);
  uint8_t *name = LIN(line);
  if ((int16_t)last >= EXTENSION && memcmp(name + last - 2, ".xy", EXTENSION) == 0) name[last - 2] = 0;
  copy_text(DS_GAME_FILE_NAME, line);
  const uint32_t end = MK_FP(FP_SEG(line), (uint16_t)(FP_OFF(line) + last));
  BP_LOCAL(uint32_ua, DEFINITION_CURSOR_AT) = end;
  if ((uint16_t)(end + NEXT_LINE) < (uint16_t)g_definition_end) g_definition_rest_maybe = end;
}

/* A person's race that spends too many points becomes the first standard race; a player without a name gets a random one. */
static void check_races(void)
{
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    struct Player *row = player_row(player);
    if ((row->status_flags & PLAYER_STATUS_COMPUTER) == 0 && CALLS(race_points, row_at(player)) < 0) copy_race(player, ds_far(DS_STANDARD_RACES));
    if (row->name[0] == 0) copy_text(name_at(player), ds_far(race_name((uint16_t)random_number(RANDOM_NAMES))));
  }
}
/* The first of `count` players with this name, `count` when there is none. */
static uint16_t player_with_name(uint16_t name, uint16_t count)
{
  uint16_t player = 0;
  while ((int16_t)player < (int16_t)count && strcmp(LINN(name_at(player)), LINN(name)) != 0) player++;
  return player;
}
/* The second player with a name gets the next one that nobody has; the wizard also sets the plural of it. */
static void make_names_different(bool with_plural)
{
  for (uint16_t player = 1; (int16_t)player < (int16_t)g_player_count; player++) {
    if (player_with_name(name_at(player), player) == player) continue;
    int16_t name = random_number(RANDOM_NAMES);
    while (player_with_name(race_name((uint16_t)name), g_player_count) != g_player_count)
      if (++name >= RANDOM_NAMES) name = 0;
    copy_text(name_at(player), ds_far(race_name((uint16_t)name)));
    if (!with_plural) continue;
    copy_text(plural_at(row_at(player)), ds_far(race_name((uint16_t)name)));
    append_text(plural_at(row_at(player)), DS_PLURAL_ENDING);
  }
}

enum { EMBLEMS = 32, NO_EMBLEM = -1, EMBLEM_SHIFT = 3, EMBLEM_MASK = 248 };
static bool emblem_is_taken(const int16_t *emblems, uint16_t player)
{
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++)
    if (other != player && emblems[other] == emblems[player]) return true;
  return false;
}
/* No two players keep the same emblem: one of them, at random, gets another. The wizard gives every computer player a new one. */
static void make_emblems_different(bool renew_computers)
{
  int16_t emblems[MAX_PLAYERS];
  const int16_t players = (int16_t)g_player_count;
  for (uint16_t player = 0; player < players; player++) {
    const bool renew = renew_computers && (player_row(player)->status_flags & PLAYER_STATUS_COMPUTER) != 0;
    emblems[player] = renew ? NO_EMBLEM : (int16_t)(player_row(player)->record_flags >> EMBLEM_SHIFT);
  }
  for (uint16_t player = 1; player < players; player++) {
    uint16_t other = 0;
    if (emblems[player] == NO_EMBLEM) continue;
    while (other < player && emblems[other] != emblems[player]) other++;
    if (other < player) emblems[random_number(2) != 0 ? player : other] = NO_EMBLEM;
  }
  for (uint16_t player = 0; player < players; player++) {
    if (emblems[player] != NO_EMBLEM) continue;
    emblems[player] = random_number(EMBLEMS);
    while (emblem_is_taken(emblems, player))
      if (++emblems[player] >= EMBLEMS) emblems[player] = 0;
  }
  for (uint16_t player = 0; player < players; player++) {
    uint8_t *flags = &player_row(player)->record_flags;
    *flags = (uint8_t)((*flags & ~EMBLEM_MASK) | emblems[player] << EMBLEM_SHIFT);
  }
}

/* Read the definition; the settings, players and names of the game are in DGROUP afterwards. */
static int16_t read_definition(void)
{
  enum { TITLE_LENGTH = 31 };
  const uint32_t title = next_definition_line();
  if (*FAR_AT(uint8_t, title) == 0 || strlen(LIN(title)) > TITLE_LENGTH) return DEFINITION_TITLE;
  copy_text(DS_GAME_TITLE, title);
  if (definition_ended()) return DEFINITION_SHORT;
  int16_t result = read_universe_line();
  if (result != DEFINITION_GOOD) return result;
  if (definition_ended()) return DEFINITION_SHORT;
  result = read_flags_line();
  if (result != DEFINITION_GOOD) return result;
  const int16_t count = parse_definition(next_definition_line(), 1);
  if (count < 1 || !number_between(0, 1, MAX_PLAYERS)) return DEFINITION_PLAYERS;
  if (definition_ended()) return DEFINITION_SHORT;
  g_player_count = (uint16_t)definition_number(0);
  for (uint16_t player = 0; player < g_player_count; player++) {
    result = read_player_line(player);
    if (result != DEFINITION_GOOD) return result;
  }
  result = read_victory_lines();
  if (result != DEFINITION_GOOD) return result;
  read_file_name_line();
  return DEFINITION_GOOD;
}

/* create_game_from_definition: make a new game from a definition file, for the command line.
 * Tag: 15:0x39d4 FUN_1070_39d4, FAR CDECL (name: near pointer to the file's name); AX = 1 when the game is there.
 * The definition may have 15999 bytes. The result is 1 even when create_game (15:0x1334) failed. */
DECOMP(15, 0x39d4, create_game_from_definition, FAR_CDECL)
uint16_t create_game_from_definition(uint16_t name)
{
  enum { OPEN_READ_SHARED = 32, MOST_BYTES = 16000, FILE_TOO_LARGE = 5, TEXT_HEAP = 9 };
  FRAME_ENTER_REGS(DEFINITION_FRAME, 2);
  volatile uint16_t done = 0;
  copy_text(DS_TEXT_BUFFER, ds_far(name));
  g_catch_buffer = bp_near(DEFINITION_CATCH_AT);
  if (!CATCH_ERRORS(g_catch_buffer)) {
    memset(&NEAR_AT(struct GameHeader, DS_GAME_HEADER), 0, sizeof(struct GameHeader));
    CALL(open_file_to_read, name, OPEN_READ_SHARED);
    const int16_t size = CALLS(crt_filelength, g_batch_file_handle_maybe);
    if (size >= MOST_BYTES) {
      CALL(report_file_error, FILE_TOO_LARGE);
    } else {
      const uint32_t text = CALL(heap_alloc, (uint16_t)(size + 1), TEXT_HEAP);
      g_definition_end = MK_FP(FP_SEG(text), (uint16_t)(FP_OFF(text) + size));
      CALL(read_file, ARG32(text), (uint16_t)size);
      CALL(close_read_file);
      *FAR_AT(uint8_t, g_definition_end) = 0;
      BP_LOCAL(uint32_ua, DEFINITION_CURSOR_AT) = text;
      const int16_t result = read_definition();
      if (result == DEFINITION_GOOD) {
        check_races();
        make_names_different(false);
        make_emblems_different(false);
        CALL(create_game, 1);
        done = 1;
      } else if (result != DEFINITION_REFUSED) {
        CALL(show_message, result, MB_ICONHAND);
      }
    }
  }
  g_catch_buffer = 0;
  CALL(close_read_file);
  g_definition_rest_maybe = 0;
  FRAME_LEAVE();
  return done;
}

/* Delete a file of the tutorial: the format has the game's name and a player number. */
static void delete_tutorial_file(uint16_t format, uint16_t player)
{
  push16(player);
  push32(ds_far(DS_GAME_FILE_NAME));
  const uint16_t text = game_text(format);
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(text), MK_FP(rt_ss, rt_sp));
  drop_words(3);
  CALL(crt_remove, DS_TEXT_BUFFER);
}

/* create_tutorial_game: make the game of the tutorial, which is always the same: a person against one computer player.
 * Tag: 15:0x47f0 FUN_1070_47f0, FAR CDECL (no arguments); AX = the result of create_game (15:0x1334). */
DECOMP(15, 0x47f0, create_tutorial_game, FAR_CDECL)
uint16_t create_tutorial_game(void)
{
  enum {
    FRAME = 2, TITLE = 483, ORDERS_FILE = 771, TURN_FILE = 770, PLAYERS = 2, GAME_ID = 9236297, SEED = 1234567890, COMPUTER_KIND = 1, COMPUTER_LEVEL = 0
  };
  FRAME_ENTER_REGS(FRAME, 2);
  memset(&NEAR_AT(struct GameHeader, DS_GAME_HEADER), 0, sizeof(struct GameHeader));
  g_player_count = PLAYERS;
  g_planet_density = 0;
  g_universe_size_index = 0;
  g_starting_distance = 1;
  g_game_flags |= GAME_TUTORIAL | GAME_FAST_START | GAME_PUBLIC_SCORES | GAME_NO_RANDOM_EVENTS;
  g_game_id = GAME_ID;
  uint8_t *conditions = NEAR_AT(struct GameHeader, DS_GAME_HEADER).victory_conditions;
  conditions[CONDITION_HIGHEST_SCORE] = CONDITION_COUNTS;
  conditions[CONDITIONS_NEEDED] = CONDITION_COUNTS | 1;
  CALL(load_string_near, TITLE, DS_GAME_TITLE);
  copy_race(0, ds_far(DS_STANDARD_RACES));
  copy_race(1, CALL(computer_race, COMPUTER_KIND, COMPUTER_LEVEL));
  uint8_t *status = &player_row(1)->status_flags;
  *status = (uint8_t)((*status & ~(PLAYER_AI_LEVEL_MASK | PLAYER_AI_KIND_MASK)) | PLAYER_STATUS_COMPUTER | PLAYER_AI_KIND_1);
  copy_text(name_at(1), ds_far(race_name(0)));
  CALL(seed_random, ARG32(SEED));
  for (uint16_t player = 1; player <= PLAYERS; player++) {
    delete_tutorial_file(ORDERS_FILE, player);
    delete_tutorial_file(TURN_FILE, player);
  }
  const uint16_t done = CALL16(create_game, 0);
  FRAME_LEAVE();
  return done;
}

/* ---- the dialogs ---- */

enum { DIALOG_FRAME = 50, DIALOG_BOX_AT = -10, DIALOG_CORNER_AT = -18, DIALOG_PAINT_AT = -50 };
enum {
  HELP_BUTTON = 118, HELP_ONE_TOPIC = 1, RACE_LIST = 2074, SIZE_FIRST = 1000, SIZE_LAST = 1004, DIFFICULTY_FIRST = 200, DIFFICULTY_LAST = 203,
  DENSITY_FIRST = 1005, DENSITY_LAST = 1008, DISTANCE_FIRST = 1009, DISTANCE_LAST = 1012
};
enum { TITLE_DIFFICULTY = 448, TITLE_SIZE = 449, TITLE_RACE = 450, TITLE_DENSITY = 451, TITLE_DISTANCE = 452, TITLE_ADVANCED = 453, TEXT_ADVANCED = 454 };

static RectUA *dialog_box(void) { return &BP_LOCAL(RectUA, DIALOG_BOX_AT); }
static int16_t line_height(void) { return (int16_t)g_text_line_height; }
static void widen_box(void) { CALL(inflate_rect, bp_near(DIALOG_BOX_AT), line_height(), line_height() >> 1); }

/* The title of a group, across its top line. */
static void draw_group_title(uint16_t dc, uint16_t title)
{
  enum { INDENT = 8 };
  const uint16_t length = load_value(title);
  TextOut(dc, (int16_t)(dialog_box()->left + INDENT), (int16_t)(dialog_box()->top - (line_height() >> 1)), ds_far(DS_TEXT_BUFFER), (int16_t)length);
}
/* A frame around the controls from `first` to `last`, with a title. */
static void draw_group(uint16_t window, uint16_t dc, uint16_t first, uint16_t last, uint16_t title, bool set_background)
{
  enum { CORNER_POINT_AT = DIALOG_CORNER_AT + 4 };
  GetWindowRect(GetDlgItem(window, first), bp_far(DIALOG_BOX_AT));
  ScreenToClient(window, bp_far(DIALOG_BOX_AT));
  GetWindowRect(GetDlgItem(window, last), bp_far(DIALOG_CORNER_AT));
  ScreenToClient(window, bp_far(CORNER_POINT_AT));
  dialog_box()->right = BP_LOCAL(RectUA, DIALOG_CORNER_AT).right;
  dialog_box()->bottom = BP_LOCAL(RectUA, DIALOG_CORNER_AT).bottom;
  widen_box();
  CALL(draw_edge, dc, bp_near(DIALOG_BOX_AT), -1);
  use_bold(dc);
  if (set_background) SetBkColor(dc, g_color_btnface);
  draw_group_title(dc, title);
}
/* The list of races, and below it the explanation of the advanced dialog with its button. */
static void draw_race_groups(uint16_t window, uint16_t dc)
{
  enum { ADVANCED_BUTTON = 211, ENOUGH = 1000, WRAPPED = 2064 /* DT_WORDBREAK | DT_NOPREFIX */, SWP_ONLY_MOVE = 5 };
  RectUA *box = dialog_box();
  GetWindowRect(GetDlgItem(window, RACE_LIST), bp_far(DIALOG_BOX_AT));
  MapWindowPoints(0, window, bp_far(DIALOG_BOX_AT), 2);
  widen_box();
  box->bottom = (int16_t)(box->bottom + 2 * line_height());
  CALL(draw_edge, dc, bp_near(DIALOG_BOX_AT), -1);
  use_bold(dc);
  draw_group_title(dc, TITLE_RACE);
  box->top = (int16_t)(box->bottom + 3 * line_height());
  box->bottom = ENOUGH;
  CALL(inflate_rect, bp_near(DIALOG_BOX_AT), -line_height(), 0);
  const uint16_t length = load_value(TEXT_ADVANCED);
  const int16_t height = DrawText(dc, ds_far(DS_TEXT_BUFFER), (int16_t)length, bp_far(DIALOG_BOX_AT), WRAPPED);
  SetWindowPos(GetDlgItem(window, ADVANCED_BUTTON), 0, box->left, (int16_t)(line_height() / 2 + height + box->top), 0, 0, SWP_ONLY_MOVE);
  box->bottom = (int16_t)(2 * line_height() + height + box->top);
  widen_box();
  CALL(draw_edge, dc, bp_near(DIALOG_BOX_AT), -2);
  draw_group_title(dc, TITLE_ADVANCED);
}

static void erase_dialog(uint16_t window, uint16_t dc, int16_t rect_at)
{
  GetClientRect(window, bp_far(rect_at));
  FillRect(dc, bp_far(rect_at), g_brush_btnface);
}
static bool is_control(uint16_t window, uint16_t control, uint16_t first, uint16_t last)
{
  for (uint16_t id = first; id <= last; id++)
    if (GetDlgItem(window, id) == control) return true;
  return false;
}
static uint16_t color_control(uint16_t dc)
{
  SetBkColor(dc, g_color_btnface);
  return g_brush_btnface;
}
/* Which radio button of a group is on; one more than the last when none is. */
static uint16_t checked_button(uint16_t window, uint16_t first, uint16_t last)
{
  uint16_t id = first;
  while (id <= last && IsDlgButtonChecked(window, id) == 0) id++;
  return (uint16_t)(id - first);
}
static uint32_t ask_race_list(uint16_t list, uint16_t message, uint16_t wParam, uint32_t lParam) { return SendMessage(list, message, wParam, lParam); }

enum { STANDARD_RACES = 7 };
static void fill_race_list(uint16_t window)
{
  const uint16_t list = GetDlgItem(window, RACE_LIST);
  ask_race_list(list, CB_RESETCONTENT, 0, 0);
  for (uint16_t i = 0; i < STANDARD_RACES; i++)
    ask_race_list(list, CB_ADDSTRING, 0, ds_far((uint16_t)(DS_STANDARD_RACES + offsetof(struct Player, name) + i * sizeof(struct Player))));
  ask_race_list(list, CB_SETCURSEL, 0, 0);
}
/* Let the race wizard change the race DS:0x51b4; true when the user kept it. */
static bool edit_chosen_race(uint16_t window, uint16_t in_list)
{
  const uint16_t layout = g_race_wizard_layout;
  const bool kept = CALL16(run_race_wizard, window, 0, in_list) != 0;
  g_race_wizard_layout = layout;
  return kept;
}
/* Let the race wizard change a copy of the chosen race; it comes back as the last entry of the list. */
static void customize_race(uint16_t window)
{
  const uint16_t list = GetDlgItem(window, RACE_LIST);
  const uint16_t chosen = (uint16_t)ask_race_list(list, CB_GETCURSEL, 0, 0);
  g_current_turn = chosen; /* the word only holds the choice here */
  const uint16_t race = chosen < STANDARD_RACES ? (uint16_t)(DS_STANDARD_RACES + chosen * sizeof(struct Player)) : g_own_race_at;
  memcpy(&NEAR_AT(struct Player, DS_CHOSEN_RACE), &NEAR_AT(struct Player, race), sizeof(struct Player));
  if (edit_chosen_race(window, 1)) {
    if ((int32_t)ask_race_list(list, CB_GETCOUNT, 0, 0) > STANDARD_RACES) ask_race_list(list, CB_DELETESTRING, STANDARD_RACES, 0);
    ask_race_list(list, CB_ADDSTRING, 0, ds_far(DS_CHOSEN_RACE + offsetof(struct Player, name)));
    ask_race_list(list, CB_SETCURSEL, STANDARD_RACES, 0);
    memcpy(&NEAR_AT(struct Player, g_own_race_at), &NEAR_AT(struct Player, DS_CHOSEN_RACE), sizeof(struct Player));
  }
  SetFocus(window);
}

/* SIMPLENEWGAMEDLG: the first dialog of a new game: the difficulty, the size of the universe and the race of the player.
 * Tag: 15:0x4928 SIMPLENEWGAMEDLG, FAR PASCAL (window, message, wParam, lParam), a dialog procedure.
 * The dialog ends with the id of the button; the number of the chosen race is left in g_current_turn, the difficulty in g_planet_density. */
DECOMP(15, 0x4928, SIMPLENEWGAMEDLG, FAR_PASCAL)
uint16_t SIMPLENEWGAMEDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { CUSTOMIZE_BUTTON = 210, ADVANCED_BUTTON = 211, TUTORIAL_BUTTON = 212, START_BUTTON = 1072, DEFAULT_DIFFICULTY = 201, DEFAULT_SIZE = 1001, HELP_TOPIC = 1002 };
  FRAME_ENTER_REGS(DIALOG_FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT: {
      const uint16_t dc = BeginPaint(window, bp_far(DIALOG_PAINT_AT));
      draw_group(window, dc, DIFFICULTY_FIRST, DIFFICULTY_LAST, TITLE_DIFFICULTY, true);
      draw_group(window, dc, SIZE_FIRST, SIZE_LAST, TITLE_SIZE, false);
      draw_race_groups(window, dc);
      EndPaint(window, bp_far(DIALOG_PAINT_AT));
      answer = 1;
      break;
    }
    case WM_ERASEBKGND:
      erase_dialog(window, wParam, DIALOG_CORNER_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (is_control(window, (uint16_t)lParam, DIFFICULTY_FIRST, DIFFICULTY_LAST) || is_control(window, (uint16_t)lParam, SIZE_FIRST, SIZE_LAST) ||
          lParam >> 16 == CTLCOLOR_STATIC)
        answer = color_control(wParam);
      break;
    case WM_INITDIALOG:
      CheckRadioButton(window, DIFFICULTY_FIRST, DIFFICULTY_LAST, DEFAULT_DIFFICULTY);
      CheckRadioButton(window, SIZE_FIRST, SIZE_LAST, DEFAULT_SIZE);
      fill_race_list(window);
      CALL(window_place, window, DS_NEW_GAME_PLACE, 1);
      answer = 1;
      break;
    case WM_COMMAND:
      if (wParam == CUSTOMIZE_BUTTON) {
        customize_race(window);
        break;
      }
      if (wParam == HELP_BUTTON) {
        WinHelp(window, ds_far(g_help_file_name), HELP_ONE_TOPIC, HELP_TOPIC);
        answer = 1;
        break;
      }
      if (wParam != START_BUTTON && wParam != IDCANCEL && wParam != ADVANCED_BUTTON && wParam != TUTORIAL_BUTTON) break;
      if (wParam != TUTORIAL_BUTTON) {
        g_planet_density = checked_button(window, DIFFICULTY_FIRST, DIFFICULTY_LAST);
        g_universe_size_index = checked_button(window, SIZE_FIRST, SIZE_LAST);
        g_current_turn = (uint16_t)ask_race_list(GetDlgItem(window, RACE_LIST), CB_GETCURSEL, 0, 0);
      }
      CALL(window_place, window, DS_NEW_GAME_PLACE, 0);
      EndDialog(window, (int16_t)wParam);
      answer = 1;
      break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* The buttons that end a page of the advanced dialogs; the page ends with the place of its button in the table DS:0x140e. */
enum { PAGE_CANCEL, PAGE_BACK, PAGE_NEXT, PAGE_FINISH, CLOSING_BUTTONS };
static uint16_t closing_button_id(uint16_t button) { return NEAR_AT(uint16_ua, DS_CLOSING_BUTTONS + 2 * button); }
static uint16_t closing_button(uint16_t id)
{
  uint16_t button = 0;
  while (button < CLOSING_BUTTONS && closing_button_id(button) != id) button++;
  return button;
}

/* The check boxes of the advanced dialog, in the order of setting_flags. */
enum { TITLE_EDIT = 1030, CLUMPS_BOX = 1050, FLAG_BOXES_FIRST = 1016, FLAG_BOXES_LAST = 1021 };

static void check_box(uint16_t window, uint16_t box, bool on) { SendMessage(GetDlgItem(window, box), BM_SETCHECK, on, 0); }
static void disable_control(uint16_t window, uint16_t id) { EnableWindow(GetDlgItem(window, id), 0); }
static void show_settings(uint16_t window)
{
  enum { TITLE_LENGTH = 31 };
  CheckRadioButton(window, SIZE_FIRST, SIZE_LAST, (int16_t)(g_universe_size_index + SIZE_FIRST));
  CheckRadioButton(window, DENSITY_FIRST, DENSITY_LAST, (int16_t)(g_planet_density + DENSITY_FIRST));
  CheckRadioButton(window, DISTANCE_FIRST, DISTANCE_LAST, (int16_t)(g_starting_distance + DISTANCE_FIRST));
  SetWindowText(GetDlgItem(window, TITLE_EDIT), ds_far(DS_GAME_TITLE));
  SendDlgItemMessage(window, TITLE_EDIT, EM_LIMITTEXT, TITLE_LENGTH, 0);
  for (uint16_t i = 0; i < SETTINGS; i++) check_box(window, (uint16_t)(FLAG_BOXES_FIRST + i), (g_game_flags & setting_flags[i]) != 0);
  check_box(window, CLUMPS_BOX, (g_game_flags_high & GAME_HIGH_CLUMPS) != 0);
}
static void disable_settings(uint16_t window)
{
  enum { MAXIMUM_MINERALS = 1016, SLOW_RESEARCH = 1017, FAST_START = 1018, NO_RANDOM_EVENTS = 1019, COMPUTERS_ALLIED = 1020, PUBLIC_SCORES = 1021 };
  static const uint16_t others[] = {MAXIMUM_MINERALS, SLOW_RESEARCH, FAST_START, NO_RANDOM_EVENTS, CLUMPS_BOX, COMPUTERS_ALLIED, TITLE_EDIT, PUBLIC_SCORES};
  for (uint16_t id = SIZE_FIRST; id <= DISTANCE_LAST; id++) disable_control(window, id);
  for (uint16_t i = 0; i < sizeof others / sizeof others[0]; i++) disable_control(window, others[i]);
}
static void read_settings(uint16_t window)
{
  enum { TITLE_BYTES = 32 };
  g_universe_size_index = checked_button(window, SIZE_FIRST, SIZE_LAST);
  g_planet_density = checked_button(window, DENSITY_FIRST, DENSITY_LAST);
  g_starting_distance = checked_button(window, DISTANCE_FIRST, DISTANCE_LAST);
  for (uint16_t i = 0; i < SETTINGS; i++) {
    const bool on = (IsDlgButtonChecked(window, (int16_t)(FLAG_BOXES_FIRST + i)) & 1) != 0;
    g_game_flags = (uint8_t)((g_game_flags & ~setting_flags[i]) | (on ? setting_flags[i] : 0));
  }
  g_game_flags_high = (uint8_t)((g_game_flags_high & ~GAME_HIGH_CLUMPS) | (IsDlgButtonChecked(window, CLUMPS_BOX) & GAME_HIGH_CLUMPS));
  if (GetWindowText(GetDlgItem(window, TITLE_EDIT), ds_far(DS_GAME_TITLE), TITLE_BYTES) == 0) copy_text(DS_GAME_TITLE, ds_far(DS_GAME_FILE_NAME));
}

/* NEWGAMEDLG: the first page of the advanced dialogs of a new game: the universe, its flags and its title.
 * Tag: 15:0x4efe NEWGAMEDLG, FAR PASCAL (window, message, wParam, lParam), a dialog procedure.
 * It ends with 0 (cancel) to 3, the place of the button in the table DS:0x140e. The controls are disabled when only a view is asked for. */
DECOMP(15, 0x4efe, NEWGAMEDLG, FAR_PASCAL)
uint16_t NEWGAMEDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FIRST_PAGE = 1, HELP_TOPIC = 1012 };
  FRAME_ENTER_REGS(DIALOG_FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT: {
      const uint16_t dc = BeginPaint(window, bp_far(DIALOG_PAINT_AT));
      draw_group(window, dc, SIZE_FIRST, SIZE_LAST, TITLE_SIZE, true);
      draw_group(window, dc, DENSITY_FIRST, DENSITY_LAST, TITLE_DENSITY, true);
      draw_group(window, dc, DISTANCE_FIRST, DISTANCE_LAST, TITLE_DISTANCE, true);
      EndPaint(window, bp_far(DIALOG_PAINT_AT));
      answer = 1;
      break;
    }
    case WM_ERASEBKGND:
      erase_dialog(window, wParam, DIALOG_CORNER_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (is_control(window, (uint16_t)lParam, SIZE_FIRST, FLAG_BOXES_LAST) || lParam >> 16 == CTLCOLOR_STATIC || GetDlgItem(window, CLUMPS_BOX) == (uint16_t)lParam)
        answer = color_control(wParam);
      break;
    case WM_INITDIALOG:
      CALL(set_new_game_title, window, FIRST_PAGE);
      show_settings(window);
      if (g_race_wizard_view_only != 0) disable_settings(window);
      CALL(window_place, window, DS_NEW_GAME_PLACE, 1);
      answer = 1;
      break;
    case WM_COMMAND: {
      if (wParam == HELP_BUTTON) {
        WinHelp(window, ds_far(g_help_file_name), HELP_ONE_TOPIC, HELP_TOPIC);
        answer = 1;
        break;
      }
      const uint16_t button = closing_button(wParam);
      if (button == CLOSING_BUTTONS) break;
      if (button != 0) read_settings(window);
      CALL(window_place, window, DS_NEW_GAME_PLACE, 0);
      EndDialog(window, (int16_t)button);
      answer = 1;
      break;
    }
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- the players of a new game ---- */

/* A place of g_new_game_players: what plays there, and which one of its kind. For a computer player the number is its race and its level. */
enum { PLAYED_BY_NOBODY, PLAYED_BY_STANDARD_RACE, PLAYED_BY_OWN_RACE, PLAYED_BY_COMPUTER, PLAYED_BY_MASK = 3 };
enum { CHOICE_SHIFT = 2, CHOICE_NUMBER_MASK = 15, CHOICE_COMPUTER_MASK = 7, CHOICE_LEVEL_SHIFT = 5, CHOICE_STEP = 4, NO_CHOICE = -1 };
enum { RANDOM_RACE = 6 /* of the standard races and of the computer's */, EXPANSION_PLAYER = 7, RANDOM_LEVEL = 4, COMPUTER_KINDS = 7, COMPUTER_LEVELS = 5 };
enum { RACE_FILE_NAME_BYTES = 13, SHOW_RACE_FILES = 64 /* g_report_flags_maybe: an own race is shown by its file name only */ };

static uint16_t standard_race(uint16_t number) { return (uint16_t)(DS_STANDARD_RACES + number * sizeof(struct Player)); }
static uint16_t own_race(uint16_t number) { return (uint16_t)(g_own_race_at + number * sizeof(struct Player)); }
static uint16_t own_race_file(uint16_t number) { return (uint16_t)(g_own_race_files_at + number * RACE_FILE_NAME_BYTES); }
static uint16_t played_by(uint16_t choice) { return choice & PLAYED_BY_MASK; }
static uint16_t choice_number(uint16_t choice) { return choice >> CHOICE_SHIFT & CHOICE_NUMBER_MASK; }
static uint8_t choice_of(uint16_t kind, uint16_t number) { return (uint8_t)(number << CHOICE_SHIFT | kind); }

/* One line of the list of players has a diamond, from y = 6 on. */
enum { PLAYERS_TOP = 6, LINE_GAP = 4 };

/* The text buffer from the game text `format` and two names (near). */
static void print_names(uint16_t format, uint16_t first, uint16_t second)
{
  push32(ds_far(second));
  push32(ds_far(first));
  const uint16_t text = game_text(format);
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(text), MK_FP(rt_ss, rt_sp));
  drop_words(4);
}
static void print_race(uint16_t race)
{
  enum { THE_RACE = 767 };
  push32(ds_far(plural_at(race)));
  const uint16_t text = game_text(THE_RACE);
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(text), MK_FP(rt_ss, rt_sp));
  drop_words(2);
}

/* The name of a player of the game that is open, whose settings are only looked at. */
static void load_known_player(uint16_t dc, uint16_t player)
{
  enum { UNKNOWN_PLAYER = 518, DARK_RED = 127, NAME_IS_KNOWN = 1, IS_DEAD = 1 };
  if ((player_row(player)->status_flags & NAME_IS_KNOWN) == 0) {
    load_value(UNKNOWN_PLAYER);
    return;
  }
  CALL(format_player_name, player, 1, 1, 1, 0, 0);
  if ((player_row(player)->turn_flags & IS_DEAD) == 0) return;
  append_text(DS_TEXT_BUFFER, DS_DECEASED);
  SetTextColor(dc, DARK_RED);
}
/* What is chosen for a place of a new game. */
static void load_choice(uint16_t choice)
{
  enum { RANDOM_TEXT = 517, EXPANSION_TEXT = 519, NO_PLAYER_TEXT = 763, RACE_AND_FILE = 768, COMPUTER_TEXT = 769 };
  const uint16_t number = choice_number(choice);
  switch (played_by(choice)) {
    case PLAYED_BY_NOBODY: load_value(NO_PLAYER_TEXT); break;
    case PLAYED_BY_STANDARD_RACE:
      if (number < RANDOM_RACE) print_race(standard_race(number));
      else load_value(number == RANDOM_RACE ? RANDOM_TEXT : EXPANSION_TEXT);
      break;
    case PLAYED_BY_OWN_RACE: {
      const uint16_t file = own_race_file(number);
      if (NEAR_AT(uint8_t, file) == 0) {
        print_race(own_race(number));
      } else if ((g_report_flags_maybe & SHOW_RACE_FILES) != 0) {
        push32(ds_far(file));
        _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(DS_FORMAT_FILE_NAME), MK_FP(rt_ss, rt_sp));
        drop_words(2);
      } else {
        print_names(RACE_AND_FILE, plural_at(own_race(number)), file);
      }
      break;
    }
    default:
      print_names(COMPUTER_TEXT, NEAR_AT(uint16_ua, DS_COMPUTER_KINDS + 2 * (number & CHOICE_COMPUTER_MASK)),
                  NEAR_AT(uint16_ua, DS_COMPUTER_LEVELS + 2 * (choice >> CHOICE_LEVEL_SHIFT)));
      break;
  }
}

/* draw_new_players: the list of the 16 players on the second page of the new-game wizard.
 * Tag: 15:0x5f54 FUN_1070_5f54, FAR CDECL (window, dc or 0 for one of its own, not used); no result. */
DECOMP(15, 0x5f54, draw_new_players, FAR_CDECL)
void draw_new_players(uint16_t window, uint16_t dc, uint16_t part)
{
  enum { FRAME = 30, CLIENT_AT = -20, MARK_AT = -28, WIDEST_LABEL = 776, WIDEST_LENGTH = 11, LABEL = 604, MARGIN = 6 };
  (void)part;
  FRAME_ENTER_REGS(FRAME, 2);
  const bool own_dc = dc == 0;
  if (own_dc) dc = GetDC(window);
  GetClientRect(window, bp_far(CLIENT_AT));
  const uint16_t old_mode = (uint16_t)SetBkMode(dc, TRANSPARENT);
  use_bold(dc);
  g_player_marks_x = (uint16_t)(text_width(dc, game_text(WIDEST_LABEL), WIDEST_LENGTH) + 2 * MARGIN);
  const RectUA *mark = &BP_LOCAL(RectUA, MARK_AT);
  int16_t y = PLAYERS_TOP;
  SetRect(bp_far(MARK_AT), (int16_t)g_player_marks_x, y, (int16_t)(g_player_marks_x + line_height() + 1), (int16_t)(line_height() + y + 1));
  for (uint16_t player = 0; player < MAX_PLAYERS; player++) {
    if (g_race_wizard_view_only != 0 && (int16_t)player >= (int16_t)g_player_count) break;
    uint16_t length = print_value(LABEL, (uint16_t)(player + 1));
    NEAR_AT(uint8_t, DS_TEXT_BUFFER + length++) = ':';
    NEAR_AT(uint8_t, DS_TEXT_BUFFER + length) = 0;
    CALL(draw_text_right, dc, (uint16_t)(g_player_marks_x - MARGIN), (uint16_t)y, DS_TEXT_BUFFER, length, 0);
    CALL(draw_diamond_marker, dc, bp_near(MARK_AT), g_brush_blue);
    if (g_race_wizard_view_only != 0) load_known_player(dc, player);
    else load_choice(g_new_game_players[player]);
    TextOut(dc, (int16_t)(mark->right + MARGIN), y, ds_far(DS_TEXT_BUFFER), (int16_t)strlen(LINN(DS_TEXT_BUFFER)));
    SetTextColor(dc, g_color_btntext);
    OffsetRect(bp_far(MARK_AT), 0, (int16_t)(line_height() + LINE_GAP));
    y = (int16_t)(y + line_height() + LINE_GAP);
  }
  SetBkMode(dc, (int16_t)old_mode);
  if (own_dc) ReleaseDC(window, dc);
  FRAME_LEAVE();
}

/* ---- the second page of the wizard: who plays ---- */

enum {
  PLAYERS_FRAME = 80, PLAYERS_POINT_AT = -4, PLAYERS_WINDOW_AT = -14, PLAYERS_CLICK_AT = -20, PLAYERS_BOX_AT = -30, PLAYERS_MESSAGE_AT = -48, PLAYERS_PAINT_AT = -62,
  PLAYERS_MENUS_AT = -76
};
/* The choices of the menu, without MENU_FIRST. */
enum { MENU_FIRST = 15000, MENU_END = 15100, MENU_NEW = 0, MENU_OPEN = 1, MENU_EDIT = 2, MENU_NOBODY = 3, MENU_STANDARD = 16, MENU_OWN = 32, MENU_COMPUTER = 48 };
/* The pop-up menus: standard races, own races, computer players, two that are never made, and the levels for each kind of computer player. */
enum { STANDARD_MENU, OWN_MENU, COMPUTER_MENU, FIRST_LEVEL_MENU = 5, MENUS_DESTROYED = 6 };

/* The line of the list whose diamond is at this place, -1 when there is none. */
static int16_t player_mark_at(int16_t x, int16_t y)
{
  const int16_t left = (int16_t)g_player_marks_x, size = (int16_t)(line_height() + 1), step = (int16_t)(line_height() + LINE_GAP);
  if (x < left || x >= (int16_t)(left + size) || y < PLAYERS_TOP) return -1;
  y = (int16_t)(y - PLAYERS_TOP);
  return y / step >= MAX_PLAYERS || y % step >= size ? -1 : (int16_t)(y / step);
}

/* Move the buttons below the list, and make the dialog as high as that takes. */
static void place_closing_buttons(uint16_t window)
{
  enum { BUTTONS = 5, SPACE = 72, GAP = 6, SWP_ONLY_MOVE = 5, SWP_ONLY_SIZE = 6 };
  const RectUA *box = &BP_LOCAL(RectUA, PLAYERS_BOX_AT), *outside = &BP_LOCAL(RectUA, PLAYERS_WINDOW_AT);
  int16_t y = (int16_t)(MAX_PLAYERS * line_height() + SPACE);
  GetWindowRect(GetDlgItem(window, closing_button_id(0)), bp_far(PLAYERS_BOX_AT));
  const int16_t button_height = (int16_t)(box->bottom - box->top);
  GetWindowRect(window, bp_far(PLAYERS_WINDOW_AT));
  const int16_t height = (int16_t)(outside->bottom - outside->top);
  if ((int16_t)(button_height + y + GAP) <= height) return;
  for (uint16_t i = 0; i < BUTTONS; i++) {
    const uint16_t button = GetDlgItem(window, closing_button_id(i));
    GetWindowRect(button, bp_far(PLAYERS_BOX_AT));
    MapWindowPoints(0, window, bp_far(PLAYERS_BOX_AT), 2);
    OffsetRect(bp_far(PLAYERS_BOX_AT), 0, (int16_t)(y - box->top));
    SetWindowPos(button, 0, box->left, box->top, 0, 0, SWP_ONLY_MOVE);
  }
  y = (int16_t)(box->bottom + GAP);
  GetClientRect(window, bp_far(PLAYERS_BOX_AT));
  if (height < y) SetWindowPos(window, 0, 0, 0, (int16_t)(outside->right - outside->left), (int16_t)(height - box->bottom + y), SWP_ONLY_SIZE);
}

static uint16_t *player_menu(uint16_t n) { return &BP_LOCAL(uint16_t, PLAYERS_MENUS_AT + 2 * n); }
static uint16_t check_mark(bool on) { return on ? MF_CHECKED : 0; }
/* A menu item with a game text, or with the name of a race. The words of AppendMenu are on the stack while the text is made. */
static void append_text_item(uint16_t menu, uint16_t flags, uint16_t id, uint16_t number)
{
  push16(menu);
  push16(flags);
  push16(id);
  const uint16_t text = game_text(number);
  drop_words(3);
  AppendMenu(menu, flags, id, ds_far(text));
}
static void append_race_item(uint16_t menu, uint16_t flags, uint16_t id, uint16_t race)
{
  push16(menu);
  push16(flags);
  push16(id);
  const uint16_t text = CALL16(format_player_name, 0, 1, 1, 1, 0, race);
  drop_words(3);
  AppendMenu(menu, flags, id, ds_far(text));
}

/* The random race and the expansion player get the check mark of the last race. */
static void make_standard_menu(uint16_t choice)
{
  enum { RANDOM_TEXT = 517, EXPANSION_TEXT = 519, FIRST_ID = MENU_FIRST + MENU_STANDARD };
  const uint16_t menu = CreatePopupMenu();
  *player_menu(STANDARD_MENU) = menu;
  uint16_t mark = 0;
  for (uint16_t i = 0; i < RANDOM_RACE; i++) {
    mark = check_mark(choice == choice_of(PLAYED_BY_STANDARD_RACE, i));
    append_race_item(menu, mark, (uint16_t)(FIRST_ID + i), standard_race(i));
  }
  append_text_item(menu, mark, FIRST_ID + RANDOM_RACE, RANDOM_TEXT);
  append_text_item(menu, mark, FIRST_ID + EXPANSION_PLAYER, EXPANSION_TEXT);
}
static void make_own_menu(uint16_t choice)
{
  enum { NEW_TEXT = 765, OPEN_TEXT = 766 };
  const uint16_t menu = CreatePopupMenu();
  *player_menu(OWN_MENU) = menu;
  append_text_item(menu, 0, MENU_FIRST + MENU_NEW, NEW_TEXT);
  append_text_item(menu, 0, MENU_FIRST + MENU_OPEN, OPEN_TEXT);
  for (uint16_t i = 0; (int16_t)i < (int16_t)g_own_race_count; i++)
    append_race_item(menu, check_mark(choice == (uint16_t)(i * CHOICE_STEP + PLAYED_BY_OWN_RACE)), (uint16_t)(MENU_FIRST + MENU_OWN + i), own_race(i));
}
/* The check marks here belong to a wrong choice: that of the next standard race, not that of the computer player. */
static void make_computer_menus(uint16_t choice)
{
  enum { OFF_BY = CHOICE_STEP + PLAYED_BY_STANDARD_RACE, KIND_MASK = 31, LEVEL_STEP = 8 };
  const uint16_t menu = CreatePopupMenu();
  *player_menu(COMPUTER_MENU) = menu;
  for (uint16_t kind = 0; kind < COMPUTER_KINDS; kind++) {
    const uint16_t levels = CreatePopupMenu(), marked = (uint16_t)(kind * CHOICE_STEP + OFF_BY);
    *player_menu((uint16_t)(FIRST_LEVEL_MENU + kind)) = levels;
    for (uint16_t level = 0; level < COMPUTER_LEVELS; level++)
      AppendMenu(levels, check_mark(choice == (uint16_t)(marked + (level << CHOICE_LEVEL_SHIFT))), (uint16_t)(MENU_FIRST + MENU_COMPUTER + level * LEVEL_STEP + kind),
                 ds_far(NEAR_AT(uint16_ua, DS_COMPUTER_LEVELS + 2 * level)));
    AppendMenu(menu, check_mark((choice & KIND_MASK) == marked) | MF_POPUP, levels, ds_far(NEAR_AT(uint16_ua, DS_COMPUTER_KINDS + 2 * kind)));
  }
}
static uint16_t make_players_menu(uint16_t choice)
{
  enum { STANDARD_TEXT = 759, OWN_TEXT = 760, COMPUTER_TEXT = 761, NOBODY_TEXT = 762, EDIT_TEXT = 764 };
  make_standard_menu(choice);
  make_own_menu(choice);
  make_computer_menus(choice);
  const uint16_t menu = CreatePopupMenu(), kind = played_by(choice);
  g_recent_file_slot = (uint16_t)NO_CHOICE; /* the word of the last menu command */
  append_text_item(menu, check_mark(kind == PLAYED_BY_STANDARD_RACE) | MF_POPUP, *player_menu(STANDARD_MENU), STANDARD_TEXT);
  append_text_item(menu, check_mark(kind == PLAYED_BY_OWN_RACE) | MF_POPUP, *player_menu(OWN_MENU), OWN_TEXT);
  if (kind == PLAYED_BY_STANDARD_RACE || kind == PLAYED_BY_OWN_RACE) append_text_item(menu, 0, MENU_FIRST + MENU_EDIT, EDIT_TEXT);
  AppendMenu(menu, MF_SEPARATOR, 0, 0);
  append_text_item(menu, check_mark(kind == PLAYED_BY_COMPUTER) | MF_POPUP, *player_menu(COMPUTER_MENU), COMPUTER_TEXT);
  AppendMenu(menu, MF_SEPARATOR, 0, 0);
  append_text_item(menu, check_mark(kind == PLAYED_BY_NOBODY), MENU_FIRST + MENU_NOBODY, NOBODY_TEXT);
  return menu;
}
/* Show the menu for a player; the item is in g_recent_file_slot, -1 for none. Six handles are destroyed: the menus of the last six computer races
 * are forgotten, and two of the six are words that nobody has set. */
static void track_players_menu(uint16_t window, uint16_t choice, bool left_button)
{
  const PointUA *click = &BP_LOCAL(PointUA, PLAYERS_CLICK_AT);
  const MSG16 *message = LIN(bp_far(PLAYERS_MESSAGE_AT));
  const uint16_t menu = make_players_menu(choice);
  TrackPopupMenu(menu, (left_button ? TPM_LEFTBUTTON : TPM_RIGHTBUTTON) | TPM_CENTERALIGN, click->x, click->y, 0, window, 0);
  DestroyMenu(menu);
  for (uint16_t i = 0; i < MENUS_DESTROYED; i++) DestroyMenu(*player_menu(i));
  if (PeekMessage(bp_far(PLAYERS_MESSAGE_AT), window, WM_COMMAND, WM_COMMAND, PM_NOYIELD) == 0) return;
  uint16_t command;
  memcpy(&command, &message->wParam, sizeof command);
  if (command >= MENU_FIRST && command < MENU_END) g_recent_file_slot = (uint16_t)(command - MENU_FIRST);
}

static void keep_own_race(uint16_t number)
{
  memcpy(&NEAR_AT(struct Player, own_race(number)), &NEAR_AT(struct Player, DS_CHOSEN_RACE), sizeof(struct Player));
  copy_text(own_race_file(number), ds_far(DS_RACE_FILE_NAME));
}
/* Keep the race DS:0x51b4 as another own race; the result is the choice of it. The original means to use one of the 16 places again that no
 * player has, but its test never finds one: a seventeenth race is lost. */
static int16_t add_own_race(void)
{
  if ((int16_t)g_own_race_count >= MAX_PLAYERS) return NO_CHOICE;
  const uint16_t number = g_own_race_count++;
  keep_own_race(number);
  return (int16_t)(number << CHOICE_SHIFT | PLAYED_BY_OWN_RACE);
}
/* "Edit": a standard race becomes an own race, an own race is changed for all its players. */
static int16_t edit_race(uint16_t window, uint16_t choice, bool *changed)
{
  const bool standard = played_by(choice) == PLAYED_BY_STANDARD_RACE;
  const uint16_t number = choice >> CHOICE_SHIFT;
  struct Player *chosen = &NEAR_AT(struct Player, DS_CHOSEN_RACE);
  memcpy(chosen, &NEAR_AT(struct Player, standard ? standard_race(number) : own_race(number)), sizeof *chosen);
  if (!standard) copy_text(DS_RACE_FILE_NAME, ds_far(own_race_file(number)));
  g_player_password = chosen->password;
  g_password_given = 0;
  if (CALL16(ask_password) == 0) return NO_CHOICE;
  if (chosen->password != 0) strcpy((void *)g_race_password_text, (const void *)g_password_text_given);
  else g_race_password_text[0] = 0;
  if (!edit_chosen_race(window, 0)) return NO_CHOICE;
  if (standard) return add_own_race();
  keep_own_race(number);
  *changed = true;
  return (int16_t)choice;
}
/* Do what the menu item says; the result is the new choice, or -1. */
static int16_t do_menu_item(uint16_t window, uint16_t choice, bool *changed)
{
  const int16_t item = (int16_t)g_recent_file_slot;
  switch (item) {
    case NO_CHOICE: return NO_CHOICE;
    case MENU_NEW:
      memcpy(&NEAR_AT(struct Player, DS_CHOSEN_RACE), &NEAR_AT(struct Player, DS_STANDARD_RACES), sizeof(struct Player));
      return edit_chosen_race(window, 0) ? add_own_race() : NO_CHOICE;
    case MENU_OPEN: return CALLS(open_game_file, window, 1) > 0 ? add_own_race() : NO_CHOICE;
    case MENU_EDIT: return edit_race(window, choice, changed);
    case MENU_NOBODY: return PLAYED_BY_NOBODY;
    default: break;
  }
  if (item >= MENU_COMPUTER) return (int16_t)((item - MENU_COMPUTER) << CHOICE_SHIFT | PLAYED_BY_COMPUTER);
  if (item >= MENU_OWN) return (int16_t)((item - MENU_OWN) << CHOICE_SHIFT | PLAYED_BY_OWN_RACE);
  if (item >= MENU_STANDARD) return (int16_t)((item - MENU_STANDARD) << CHOICE_SHIFT | PLAYED_BY_STANDARD_RACE);
  return NO_CHOICE;
}
/* The players are the first places without a gap: nobody at a place clears those behind it, a new player fills the free places before it. */
static void set_player_choice(uint16_t window, int16_t player, uint8_t choice)
{
  g_new_game_players[player] = choice;
  if (choice == PLAYED_BY_NOBODY) {
    for (int16_t i = (int16_t)(player + 1); i < MAX_PLAYERS; i++) g_new_game_players[i] = PLAYED_BY_NOBODY;
  } else {
    for (int16_t i = (int16_t)(player - 1); i >= 0 && g_new_game_players[i] == PLAYED_BY_NOBODY; i--) g_new_game_players[i] = choice;
  }
  InvalidateRect(window, 0, 1);
}
static void choose_player(uint16_t window, uint32_t place, bool left_button)
{
  BP_LOCAL(uint32_ua, PLAYERS_CLICK_AT) = place;
  const int16_t player = player_mark_at((int16_t)place, (int16_t)(place >> 16));
  if (player < 0) return;
  const uint16_t choice = g_new_game_players[player];
  ClientToScreen(window, bp_far(PLAYERS_CLICK_AT));
  track_players_menu(window, choice, left_button);
  bool changed = false;
  const int16_t new_choice = do_menu_item(window, choice, &changed);
  if (new_choice != NO_CHOICE && (changed || new_choice != (int16_t)choice)) set_player_choice(window, player, (uint8_t)new_choice);
  SetFocus(window);
}

/* The word that says "draw everything" is on the stack already while BeginPaint sends its messages; the drawing function, called with the window
 * and the device context only, finds it as its last argument. */
enum { DRAW_ALL = -1 };
static uint16_t begin_page_paint(uint16_t window, int16_t paint_at)
{
  push16((uint16_t)DRAW_ALL);
  return BeginPaint(window, bp_far(paint_at));
}
static void end_page_paint(uint16_t window, int16_t paint_at)
{
  drop_words(1);
  EndPaint(window, bp_far(paint_at));
}

/* NEWGAMEDLG2: the second page of the advanced dialogs of a new game: who plays.
 * Tag: 15:0x55a6 NEWGAMEDLG2, FAR PASCAL (window, message, wParam, lParam), a dialog procedure.
 * A click on the diamond of a player opens a menu. It ends like the first page (15:0x4efe), but not without a player. */
DECOMP(15, 0x55a6, NEWGAMEDLG2, FAR_PASCAL)
uint16_t NEWGAMEDLG2(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { SECOND_PAGE = 2, HELP_TOPIC = 1020, NEED_A_PLAYER = 385, CONTROLS_FIRST = 401, CONTROLS_LAST = 448 };
  FRAME_ENTER_REGS(PLAYERS_FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT: {
      const uint16_t dc = begin_page_paint(window, PLAYERS_PAINT_AT);
      CALL(draw_new_players, window, dc);
      end_page_paint(window, PLAYERS_PAINT_AT);
      answer = 1;
      break;
    }
    case WM_ERASEBKGND:
      erase_dialog(window, wParam, PLAYERS_BOX_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (is_control(window, (uint16_t)lParam, CONTROLS_FIRST, CONTROLS_LAST) || lParam >> 16 == CTLCOLOR_STATIC) answer = color_control(wParam);
      break;
    case WM_SETCURSOR:
      if (g_race_wizard_view_only != 0) break;
      GetCursorPos(bp_far(PLAYERS_POINT_AT));
      ScreenToClient(window, bp_far(PLAYERS_POINT_AT));
      if (player_mark_at(BP_LOCAL(PointUA, PLAYERS_POINT_AT).x, BP_LOCAL(PointUA, PLAYERS_POINT_AT).y) < 0) break;
      SetCursor(g_cursor_hot_spot);
      answer = 1;
      break;
    case WM_INITDIALOG:
      CALL(set_new_game_title, window, SECOND_PAGE);
      place_closing_buttons(window);
      CALL(window_place, window, DS_NEW_GAME_PLACE, 1);
      answer = 1;
      break;
    case WM_COMMAND: {
      if (wParam == HELP_BUTTON) {
        WinHelp(window, ds_far(g_help_file_name), HELP_ONE_TOPIC, HELP_TOPIC);
        answer = 1;
        break;
      }
      const uint16_t button = closing_button(wParam);
      if (button == CLOSING_BUTTONS) break;
      if (button != PAGE_CANCEL && g_new_game_players[0] == PLAYED_BY_NOBODY && g_race_wizard_view_only == 0) {
        CALL(show_message, NEED_A_PLAYER, MB_ICONHAND);
        break;
      }
      CALL(window_place, window, DS_NEW_GAME_PLACE, 0);
      EndDialog(window, (int16_t)button);
      answer = 1;
      break;
    }
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
      if (g_race_wizard_view_only == 0) choose_player(window, lParam, message == WM_LBUTTONDOWN);
      break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- the third page of the wizard: the conditions of victory ---- */

enum { VICTORY_BOX_FIRST = 291, VICTORY_BOXES = 7, VICTORY_BOX_LAST = VICTORY_BOX_FIRST + VICTORY_BOXES - 1 };
enum { ARROW_UP = BUTTON_UP | BUTTON_NO_SHAFT | BUTTON_FLAT, ARROW_DOWN = BUTTON_DOWN | BUTTON_NO_SHAFT | BUTTON_FLAT };

/* The check box of a line has this condition; the second line also has the number of fields. */
static uint16_t condition_of_box(uint16_t box) { return (uint16_t)(box < CONDITION_TECH_FIELDS ? box : box + 1); }
/* The rectangle of an arrow button: two for each condition, up and down. */
static uint16_t arrow_at(uint16_t arrow) { return (uint16_t)(g_race_wizard_layout + arrow * sizeof(RectUA)); }

enum { VICTORY_FRAME = 52, VICTORY_CLIENT_AT = -40, VICTORY_LINE_AT = -48 };
struct VictoryDrawing {
  uint16_t window, dc;
  uint16_t part;        /* one condition, or DRAW_ALL */
  uint16_t disabled;    /* BUTTON_DISABLED or 0 */
  uint16_t text;        /* the number of the next text */
  uint16_t condition;
  int16_t digit, x, y;
};
static uint16_t draw_victory_text(struct VictoryDrawing *drawing)
{
  const uint16_t length = load_value(drawing->text++);
  if (drawing->part == (uint16_t)DRAW_ALL) TextOut(drawing->dc, drawing->x, drawing->y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  return (uint16_t)text_width(drawing->dc, DS_TEXT_BUFFER, length);
}
/* Where the text of a line starts: next to its check box; the last two lines are below the boxes. */
static void place_victory_line(struct VictoryDrawing *drawing, uint16_t line)
{
  enum { GAP = 6, NEEDED_LINE = VICTORY_BOXES };
  const RectUA *box = &BP_LOCAL(RectUA, VICTORY_LINE_AT);
  if (line < VICTORY_BOXES) {
    GetWindowRect(GetDlgItem(drawing->window, (uint16_t)(VICTORY_BOX_FIRST + line)), bp_far(VICTORY_LINE_AT));
    MapWindowPoints(0, drawing->window, bp_far(VICTORY_LINE_AT), 2);
    drawing->x = (int16_t)(box->right + 2);
    drawing->y = (int16_t)((int16_t)(box->bottom - box->top) / 2 - (line_height() >> 1) + box->top);
    return;
  }
  drawing->x = box->left;
  drawing->y = (int16_t)(box->bottom + GAP + (line == NEEDED_LINE ? 0 : 3 * line_height() / 2));
}
static void draw_victory_arrows(const struct VictoryDrawing *drawing)
{
  enum { GAP = 4, ABOVE = 3, WIDTH = 15 };
  const uint16_t up = arrow_at((uint16_t)(2 * drawing->condition)), down = (uint16_t)(up + sizeof(RectUA));
  RectUA *place = &NEAR_AT(RectUA, up);
  place->left = (int16_t)(drawing->x + GAP);
  place->top = (int16_t)(drawing->y - ABOVE);
  place->right = (int16_t)(place->left + WIDTH);
  place->bottom = (int16_t)((line_height() >> 1) + place->top + ABOVE);
  NEAR_AT(RectUA, down) = *place;
  OffsetRect(ds_far(down), 0, (int16_t)(place->bottom - place->top - 1));
  if (drawing->part != (uint16_t)DRAW_ALL) return;
  CALL(draw_button, drawing->dc, up, drawing->disabled | ARROW_UP, 0, 0);
  CALL(draw_button, drawing->dc, down, drawing->disabled | ARROW_DOWN, 0, 0);
}
/* A value right-aligned in its column of `digits`, its arrows, and the text behind them. */
static void draw_victory_value(struct VictoryDrawing *drawing, uint16_t digits, bool percent)
{
  enum { GAP = 4 };
  int16_t width = (int16_t)(digits * drawing->digit);
  const uint16_t value = CALL16(victory_condition_value, DS_GAME_HEADER, drawing->condition, 0);
  print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, value);
  if (percent) {
    width = (int16_t)(width + 3 * drawing->digit / 2);
    append_text(DS_TEXT_BUFFER, DS_PERCENT);
  }
  drawing->x = (int16_t)(drawing->x + width);
  if (drawing->part == (uint16_t)DRAW_ALL || drawing->condition == drawing->part || drawing->condition == CONDITIONS_NEEDED)
    CALL(draw_text_right, drawing->dc, (uint16_t)drawing->x, (uint16_t)drawing->y, DS_TEXT_BUFFER, 0, (uint16_t)width);
  draw_victory_arrows(drawing);
  drawing->x = (int16_t)(NEAR_AT(RectUA, arrow_at((uint16_t)(2 * drawing->condition))).right + GAP);
  drawing->x = (int16_t)(drawing->x + draw_victory_text(drawing));
  drawing->condition++;
}

/* draw_victory_conditions: the conditions of victory on the third page of the new-game wizard.
 * Tag: 15:0x64dc FUN_1070_64dc, FAR CDECL (window, dc or 0 for one of its own, a condition or -1 = everything); no result.
 * With a condition only its value is drawn, and the number of conditions that must be met. The places of the arrow buttons are noted. */
DECOMP(15, 0x64dc, draw_victory_conditions, FAR_CDECL)
void draw_victory_conditions(uint16_t window, uint16_t dc, uint16_t part)
{
  enum { LINES = 9, VALUES = 2, FIRST_TEXT = 921 };
  static const struct { uint8_t digits[VALUES]; bool percent; } lines[LINES] = {
      {{3, 0}, true}, {{2, 1}, false}, {{5, 0}, false}, {{3, 0}, true}, {{3, 0}, false}, {{3, 0}, false}, {{3, 0}, false}, {{1, 0}, false}, {{3, 0}, false}};
  FRAME_ENTER_REGS(VICTORY_FRAME, 2);
  const bool own_dc = dc == 0;
  const uint16_t disabled = g_race_wizard_view_only != 0 ? BUTTON_DISABLED : 0;
  if (own_dc) dc = GetDC(window);
  GetClientRect(window, bp_far(VICTORY_CLIENT_AT));
  const uint16_t old_mode = (uint16_t)SetBkMode(dc, OPAQUE);
  const uint32_t old_color = SetBkColor(dc, g_color_btnface);
  use_bold(dc);
  struct VictoryDrawing drawing = {window, dc, part, disabled, FIRST_TEXT, 0, text_width(dc, DS_DIGIT, 1), 0, 0};
  for (uint16_t line = 0; line < LINES; line++) {
    place_victory_line(&drawing, line);
    drawing.x = (int16_t)(drawing.x + draw_victory_text(&drawing));
    draw_victory_value(&drawing, lines[line].digits[0], lines[line].percent);
    if (lines[line].digits[1] != 0) draw_victory_value(&drawing, lines[line].digits[1], false);
    else drawing.text++;
  }
  g_race_wizard_buttons = (uint16_t)(2 * drawing.condition);
  SetBkColor(dc, old_color);
  SetBkMode(dc, (int16_t)old_mode);
  if (own_dc) ReleaseDC(window, dc);
  FRAME_LEAVE();
}

/* press_victory_button: change the value of a condition while the mouse button is down on one of its arrows.
 * Tag: 15:0x6840 FUN_1070_6840, FAR CDECL (window, point: x and y, MK_* keys); AX = 0 when there is no arrow. Shift or Ctrl make steps of five. */
DECOMP(15, 0x6840, press_victory_button, FAR_CDECL)
uint16_t press_victory_button(uint16_t window, uint32_t point, uint16_t keys)
{
  enum { FRAME = 32, BUTTON_AT = -32, REPEAT = 80, BIG_STEP = 5, MK_SHIFT_OR_CONTROL = 12 };
  FRAME_ENTER_REGS(FRAME, 2);
  const int16_t arrow = CALLS(wizard_button_at, ARG32(point));
  if (arrow < 0) {
    FRAME_LEAVE();
    return 0;
  }
  const uint16_t condition = (uint16_t)(arrow >> 1);
  const bool up = (arrow & 1) == 0;
  CALL(init_button, bp_near(BUTTON_AT), window, 0, arrow_at((uint16_t)arrow), up ? ARROW_UP : ARROW_DOWN, REPEAT, 0, 0, 0);
  int16_t step = up ? 1 : -1;
  if ((keys & MK_SHIFT_OR_CONTROL) != 0) step = (int16_t)(step * BIG_STEP);
  while (CALL16(track_button, bp_near(BUTTON_AT)) != 0) {
    const uint16_t value = CALL16(victory_condition_value, DS_GAME_HEADER, condition, 1);
    if (CALL16(set_victory_value, DS_GAME_HEADER, condition, (uint16_t)(value + step)) != value)
      CALL(draw_victory_conditions, window, BP_LOCAL(struct PushButton, BUTTON_AT).dc, condition);
  }
  FRAME_LEAVE();
  return 1;
}

/* set_new_game_title: "step ... of 3" in the title of a page; another text when the settings are only looked at.
 * Tag: 15:0x690e FUN_1070_690e, FAR CDECL (window, page 1 to 3); no result. */
DECOMP(15, 0x690e, set_new_game_title, FAR_CDECL)
void set_new_game_title(uint16_t window, uint16_t page)
{
  enum { FRAME = 50, FORMAT_AT = -50, FIRST_TITLE = 268 };
  FRAME_ENTER(FRAME);
  CALL(load_string_near, (uint16_t)(g_race_wizard_view_only + FIRST_TITLE), bp_near(FORMAT_AT));
  push16(page);
  _wsprintf(ds_far(DS_TEXT_BUFFER), bp_far(FORMAT_AT), MK_FP(rt_ss, rt_sp));
  drop_words(1);
  SetWindowText(window, ds_far(DS_TEXT_BUFFER));
  FRAME_LEAVE();
}

/* NEWGAMEDLG3: the third page of the advanced dialogs of a new game: the conditions of victory.
 * Tag: 15:0x6286 NEWGAMEDLG3, FAR PASCAL (window, message, wParam, lParam), a dialog procedure.
 * It ends like the first page (15:0x4efe). A check box that was clicked also updates how many conditions can be asked for. */
DECOMP(15, 0x6286, NEWGAMEDLG3, FAR_PASCAL)
uint16_t NEWGAMEDLG3(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 46, POINT_AT = -4, CLIENT_AT = -12, PAINT_AT = -44, THIRD_PAGE = 3, HELP_TOPIC = 1021 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT: {
      const uint16_t dc = begin_page_paint(window, PAINT_AT);
      CALL(draw_victory_conditions, window, dc);
      end_page_paint(window, PAINT_AT);
      answer = 1;
      break;
    }
    case WM_ERASEBKGND:
      erase_dialog(window, wParam, CLIENT_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (is_control(window, (uint16_t)lParam, VICTORY_BOX_FIRST, VICTORY_BOX_LAST) || lParam >> 16 == CTLCOLOR_STATIC) answer = color_control(wParam);
      break;
    case WM_SETCURSOR:
      GetCursorPos(bp_far(POINT_AT));
      ScreenToClient(window, bp_far(POINT_AT));
      if (CALLS(wizard_button_at, ARG32(BP_LOCAL(uint32_ua, POINT_AT))) < 0) break;
      SetCursor(g_cursor_hot_spot);
      answer = 1;
      break;
    case WM_INITDIALOG:
      CALL(set_new_game_title, window, THIRD_PAGE);
      for (uint16_t box = 0; box < VICTORY_BOXES; box++) {
        const uint16_t id = (uint16_t)(VICTORY_BOX_FIRST + box);
        check_box(window, id, CALL16(victory_condition_counts, DS_GAME_HEADER, condition_of_box(box)) != 0);
        if (g_race_wizard_view_only != 0) disable_control(window, id);
      }
      CALL(window_place, window, DS_NEW_GAME_PLACE, 1);
      answer = 1;
      break;
    case WM_COMMAND: {
      if (wParam == HELP_BUTTON) {
        WinHelp(window, ds_far(g_help_file_name), HELP_ONE_TOPIC, HELP_TOPIC);
        answer = 1;
        break;
      }
      const uint16_t button = closing_button(wParam);
      if (button != CLOSING_BUTTONS) {
        CALL(window_place, window, DS_NEW_GAME_PLACE, 0);
        EndDialog(window, (int16_t)button);
        answer = 1;
      } else if (wParam >= VICTORY_BOX_FIRST && wParam <= VICTORY_BOX_LAST) {
        const uint16_t on = (uint16_t)SendMessage(GetDlgItem(window, wParam), BM_GETCHECK, 0, 0);
        CALL(enable_victory_condition, DS_GAME_HEADER, condition_of_box((uint16_t)(wParam - VICTORY_BOX_FIRST)), on);
        CALL(draw_victory_conditions, window, 0, CONDITIONS_NEEDED);
      }
      break;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
      BP_LOCAL(uint32_ua, POINT_AT) = lParam;
      answer = CALL16(press_victory_button, window, ARG32(lParam), wParam);
      break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- a new game from the answers of the user ---- */

enum { EASY, STANDARD, HARDER, EXPERT };
static bool happens(bool possible, int16_t chances) { return possible && random_number(chances) == 0; }

/* The number of players for the size of the universe; in the harder games it varies. */
static void choose_player_count(int16_t difficulty)
{
  enum { TINY, SMALL, MEDIUM, LARGE, HUGE_UNIVERSE, RARE = 10 };
  const bool expert = difficulty == EXPERT, hard = difficulty >= HARDER;
  const int16_t common = (int16_t)(7 - difficulty);
  uint16_t players;
  switch (g_universe_size_index) {
    case TINY: players = happens(expert, 3) ? 3 : 2; break;
    case SMALL: players = happens(expert, 4) ? 5 : happens(hard, (int16_t)(6 - difficulty)) ? 4 : 3; break;
    case MEDIUM: players = happens(expert, RARE) ? 9 : happens(expert, RARE) ? 5 : happens(hard, common) ? 8 : happens(hard, common) ? 6 : 7; break;
    case LARGE:
      if (happens(expert, RARE)) players = (uint16_t)(random_number(2) + 14);
      else if (happens(expert, RARE)) players = (uint16_t)(10 - random_number(2));
      else players = happens(hard, common) ? 13 : happens(hard, common) ? 11 : 12;
      break;
    case HUGE_UNIVERSE:
      if (happens(expert, RARE)) players = (uint16_t)(13 - random_number(3));
      else players = happens(hard, (int16_t)(9 - difficulty)) ? 14 : happens(hard, common) ? 15 : 16;
      break;
    default: return;
  }
  g_player_count = players;
}

/* choose_opponents: the number of players and the computer players of a simple new game.
 * Tag: 15:0x73a8 FUN_1070_73a8, FAR CDECL (pages of the advanced dialogs that were shown, difficulty); no result.
 * On the way from page to page of the advanced dialogs it only sets the years before a victory, and that not after the second page. */
DECOMP(15, 0x73a8, choose_opponents, FAR_CDECL)
void choose_opponents(int16_t pages, int16_t difficulty)
{
  enum { FRAME = 10, SHARES = 6, DIFFICULTIES = 4, SECOND_PAGE = 2 };
#define COMPUTER(race, level) ((level) << CHOICE_LEVEL_SHIFT | (race) << CHOICE_SHIFT | PLAYED_BY_COMPUTER)
  /* The players before (count * times + plus) / parts + 1 get this one; the last of a row is for the rest. */
  static const struct { uint8_t times, plus, parts, choice; } shares[DIFFICULTIES][SHARES] = {
      {{1, 1, 3, COMPUTER(2, 0)}, {2, 2, 3, COMPUTER(3, 0)}, {5, 5, 6, COMPUTER(1, 0)}, {0, 0, 0, COMPUTER(RANDOM_RACE, 0)}},
      {{2, 10, 7, COMPUTER(1, 1)}, {3, 3, 7, COMPUTER(0, 1)}, {4, 2, 7, COMPUTER(2, 1)}, {5, 1, 7, COMPUTER(3, 1)}, {6, 0, 7, COMPUTER(4, 1)}, {0, 0, 0, COMPUTER(RANDOM_RACE, RANDOM_LEVEL)}},
      {{2, 10, 7, COMPUTER(4, 2)}, {3, 3, 7, COMPUTER(1, 2)}, {4, 2, 7, COMPUTER(0, 2)}, {5, 1, 7, COMPUTER(5, 2)}, {6, 0, 7, COMPUTER(6, 2)}, {0, 0, 0, COMPUTER(RANDOM_RACE, RANDOM_LEVEL)}},
      {{1, 1, 3, COMPUTER(0, 3)}, {6, 5, 12, COMPUTER(5, 3)}, {5, 0, 6, COMPUTER(4, 3)}, {0, 0, 0, COMPUTER(RANDOM_RACE, 3)}}};
#undef COMPUTER
  if (pages >= SECOND_PAGE || g_race_wizard_view_only != 0) return;
  FRAME_ENTER_REGS(FRAME, 2);
  CALL(set_victory_value, DS_GAME_HEADER, CONDITION_YEARS, (uint16_t)(2 * g_universe_size_index));
  if (pages < 1) {
    choose_player_count(difficulty);
    const int16_t count = (int16_t)g_player_count;
    for (int16_t player = 1; player < count && (uint16_t)difficulty < DIFFICULTIES; player++) {
      uint16_t i = 0;
      while (shares[difficulty][i].parts != 0 && (int16_t)(count * shares[difficulty][i].times + shares[difficulty][i].plus) / shares[difficulty][i].parts + 1 <= player) i++;
      g_new_game_players[player] = shares[difficulty][i].choice;
    }
    for (int16_t player = 1; player < count - 1; player++) {
      const int16_t other = (int16_t)(random_number((int16_t)(count - player - 1)) + player + 1);
      const uint8_t choice = g_new_game_players[player];
      g_new_game_players[player] = g_new_game_players[other];
      g_new_game_players[other] = choice;
    }
  }
  FRAME_LEAVE();
}

/* The text in the frame with a zero for every "|". */
static void split_filter(int16_t at)
{
  for (uint8_t *c = &BP_LOCAL(uint8_t, at); *c != 0; c++)
    if (*c == '|') *c = 0;
}

/* ask_new_game_name: ask where to write a new game.
 * Tag: 15:0x7868 FUN_1070_7868, FAR CDECL (name: near pointer to the proposed name or 0, takes the answer); AX = 0 when the user cancelled.
 * The name always gets the extension xy; a name without an extension gets it without a dot. */
DECOMP(15, 0x7868, ask_new_game_name, FAR_CDECL)
uint16_t ask_new_game_name(uint16_t name)
{
  enum {
    FRAME = 844, EXTENSION_AT = -4, DIALOG_AT = -76, FILE_AT = -332, FILTER_AT = -588, TITLE_AT = -844, NAME_BYTES = 256, FILTER_TEXT = 773,
    FLAGS = OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOREADONLYRETURN
  };
  FRAME_ENTER_REGS(FRAME, 2);
  uint8_t *file = &BP_LOCAL(uint8_t, FILE_AT), *extension = &BP_LOCAL(uint8_t, EXTENSION_AT);
  strcpy((void *)file, name != 0 ? LINN(name) : "");
  CALL(load_string_near, FILTER_TEXT, bp_near(FILTER_AT));
  split_filter(FILTER_AT);
  strcpy((void *)extension, "xy");
  OPENFILENAME16 *dialog = LIN(bp_far(DIALOG_AT));
  memset(dialog, 0, sizeof *dialog);
  dialog->lStructSize = sizeof *dialog;
  dialog->hwndOwner = g_main_window;
  dialog->lpstrFilter = bp_far(FILTER_AT);
  dialog->nFilterIndex = 1;
  dialog->lpstrFile = bp_far(FILE_AT);
  dialog->nMaxFile = NAME_BYTES;
  dialog->lpstrFileTitle = bp_far(TITLE_AT);
  dialog->nMaxFileTitle = NAME_BYTES;
  dialog->lpstrInitialDir = ds_far(DS_LAST_DIRECTORY);
  dialog->lpstrTitle = ds_far(DS_CAPTION_GAME_NAME);
  dialog->lpstrDefExt = bp_far(EXTENSION_AT);
  dialog->Flags = FLAGS;
  const bool answered = GetSaveFileName(bp_far(DIALOG_AT)) != 0;
  if (answered) {
    if (dialog->nFileExtension != 0) strcpy((void *)(file + (int16_t)dialog->nFileExtension), (const void *)extension);
    else strcat((void *)file, (const void *)extension);
    strcpy(LINN(name), (const void *)file);
  }
  FRAME_LEAVE();
  return answered;
}

enum {
  WIZARD_FRAME = 3818, WIZARD_HEADER_AT = -110, WIZARD_LAYOUT_AT = -270, WIZARD_FILES_AT = -478, WIZARD_NAME_AT = -734, WIZARD_RACES_AT = -3806
};
static void save_header(void) { memcpy(&BP_LOCAL(struct GameHeader, WIZARD_HEADER_AT), &NEAR_AT(struct GameHeader, DS_GAME_HEADER), sizeof(struct GameHeader)); }
static void restore_header(void) { memcpy(&NEAR_AT(struct GameHeader, DS_GAME_HEADER), &BP_LOCAL(struct GameHeader, WIZARD_HEADER_AT), sizeof(struct GameHeader)); }

static uint16_t run_dialog(uint16_t window, uint16_t template, uint32_t procedure)
{
  const uint32_t instance = MakeProcInstance(procedure, g_app_instance);
  const uint16_t button = (uint16_t)DialogBox(g_app_instance, template, window, instance);
  FreeProcInstance(instance);
  return button;
}

/* The players of the open game, to look at them. */
static void list_known_players(void)
{
  enum { IS_KNOWN = 1 };
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    if ((player_row(player)->status_flags & IS_KNOWN) == 0) {
      g_new_game_players[player] = choice_of(PLAYED_BY_STANDARD_RACE, RANDOM_RACE);
      continue;
    }
    g_new_game_players[player] = choice_of(PLAYED_BY_OWN_RACE, player);
    memcpy(&NEAR_AT(struct Player, own_race(player)), player_row(player), sizeof(struct Player));
    NEAR_AT(uint8_t, own_race_file(player)) = 0;
  }
}

/* The settings before the user has said anything: four players, and the usual conditions of victory. */
static void set_default_players(void)
{
  memset(&NEAR_AT(struct GameHeader, DS_GAME_HEADER), 0, sizeof(struct GameHeader));
  g_planet_count_in_game = BP_LOCAL(struct GameHeader, WIZARD_HEADER_AT).planet_count;
  g_player_count = BP_LOCAL(struct GameHeader, WIZARD_HEADER_AT).player_count;
  g_new_game_players[0] = choice_of(PLAYED_BY_STANDARD_RACE, 0);
  g_new_game_players[1] = 1 << CHOICE_LEVEL_SHIFT | PLAYED_BY_COMPUTER;
  g_new_game_players[2] = 1 << CHOICE_LEVEL_SHIFT | 1 << CHOICE_SHIFT | PLAYED_BY_COMPUTER;
  g_new_game_players[3] = RANDOM_LEVEL << CHOICE_LEVEL_SHIFT | 2 << CHOICE_SHIFT | PLAYED_BY_COMPUTER;
}
static void set_default_conditions(void)
{
  static const uint8_t conditions[] = {CONDITION_COUNTS | 8, CONDITION_COUNTS | 14, CONDITION_COUNTS | 2, 10, CONDITION_COUNTS | 8, 9, 9, 7, 1};
  memcpy(NEAR_AT(struct GameHeader, DS_GAME_HEADER).victory_conditions, conditions, sizeof conditions);
}
/* The settings of a game from the first, simple dialog: the race that was chosen there, and what the difficulty means; the result is the difficulty. */
static uint16_t use_simple_settings(void)
{
  enum { FIRST_TITLE = 455, SIZES = 5, DISTANT = 2, KEPT_FLAGS = GAME_ONE_PERSON | GAME_TUTORIAL };
  memset(g_new_game_players, 0, MAX_PLAYERS);
  if (g_current_turn < STANDARD_RACES) {
    g_new_game_players[0] = choice_of(PLAYED_BY_STANDARD_RACE, g_current_turn);
  } else {
    g_new_game_players[0] = choice_of(PLAYED_BY_OWN_RACE, 0);
    NEAR_AT(uint8_t, own_race_file(0)) = 0;
    g_own_race_count = 1;
  }
  const uint16_t difficulty = g_planet_density;
  CALL(choose_opponents, 0, difficulty);
  g_planet_density = 1;
  g_starting_distance = (int16_t)difficulty >= HARDER ? DISTANT : 1;
  g_game_flags = (uint8_t)((g_game_flags & KEPT_FLAGS) | (difficulty == EXPERT ? GAME_COMPUTERS_ALLIED : 0));
  CALL(load_string_near, (uint16_t)(FIRST_TITLE + difficulty * SIZES + g_universe_size_index), DS_GAME_TITLE);
  return difficulty;
}

/* Ask for the name of the game file, in the frame. */
static bool ask_name(void)
{
  enum { PROPOSED_NAME = 772 };
  CALL(load_string_near, PROPOSED_NAME, bp_near(WIZARD_NAME_AT));
  return CALL16(ask_new_game_name, bp_near(WIZARD_NAME_AT)) != 0;
}
/* The three pages of the advanced dialogs and the question for the name; true when the game is to be made. */
static bool run_wizard_pages(uint16_t window, uint16_t difficulty)
{
  enum { UNIVERSE_DIALOG = 390, PLAYERS_DIALOG = 391, VICTORY_DIALOG = 392 };
  enum { UNIVERSE_PAGE, PLAYERS_PAGE, VICTORY_PAGE, NAME_PAGE } page = UNIVERSE_PAGE;
  uint16_t shown = 0, button;
  for (;;) {
    switch (page) {
      case UNIVERSE_PAGE:
        button = run_dialog(window, UNIVERSE_DIALOG, FN_NEWGAMEDLG);
        if (button == PAGE_CANCEL) return false;
        CALL(choose_opponents, shown, difficulty);
        page = button == PAGE_FINISH ? NAME_PAGE : PLAYERS_PAGE;
        break;
      case PLAYERS_PAGE:
        button = run_dialog(window, PLAYERS_DIALOG, FN_NEWGAMEDLG2);
        if (button == PAGE_CANCEL) return false;
        if (shown < PLAYERS_PAGE) shown = PLAYERS_PAGE;
        CALL(choose_opponents, shown, difficulty);
        page = button == PAGE_BACK ? UNIVERSE_PAGE : button == PAGE_FINISH ? NAME_PAGE : VICTORY_PAGE;
        break;
      case VICTORY_PAGE:
        button = run_dialog(window, VICTORY_DIALOG, FN_NEWGAMEDLG3);
        if (button == PAGE_CANCEL) return false;
        shown = VICTORY_PAGE;
        page = button == PAGE_BACK ? PLAYERS_PAGE : NAME_PAGE;
        break;
      default:
        if (g_race_wizard_view_only != 0) return false;
        if (ask_name()) return true;
        page = UNIVERSE_PAGE;
        break;
    }
  }
}

/* The record of a player for what was chosen for a place. */
static void make_standard_player(uint16_t player, uint16_t number)
{
  enum { NOBODY_KNOWS = -1 };
  if (number <= RANDOM_RACE) {
    copy_race(player, ds_far(standard_race(number)));
    return;
  }
  copy_race(player, ds_far(standard_race((uint16_t)random_number(STANDARD_RACES))));
  struct Player *row = player_row(player);
  row->status_flags = (uint8_t)((row->status_flags & ~PLAYER_AI_LEVEL_MASK) | PLAYER_STATUS_COMPUTER | PLAYER_AI_KIND_MASK);
  row->password = (uint32_t)NOBODY_KNOWS;
}
static void make_computer_player(uint16_t player, uint16_t choice)
{
  enum { LEVEL_SHIFT = 2, KIND_SHIFT = 5 };
  uint16_t kind = choice_number(choice) & CHOICE_COMPUTER_MASK, level = choice >> CHOICE_LEVEL_SHIFT;
  if (level >= RANDOM_LEVEL) level = (uint16_t)random_number(RANDOM_LEVEL);
  if (kind >= RANDOM_RACE) kind = (uint16_t)random_number(RANDOM_RACE);
  copy_race(player, computer_race(kind, level));
  uint8_t *status = &player_row(player)->status_flags;
  *status = (uint8_t)((*status & ~(PLAYER_AI_LEVEL_MASK | PLAYER_AI_KIND_MASK)) | PLAYER_STATUS_COMPUTER | level << LEVEL_SHIFT | kind << KIND_SHIFT);
}
static void make_players(void)
{
  uint16_t player = 0;
  for (; player < MAX_PLAYERS && g_new_game_players[player] != PLAYED_BY_NOBODY; player++) {
    const uint8_t choice = g_new_game_players[player];
    switch (played_by(choice)) {
      case PLAYED_BY_STANDARD_RACE: make_standard_player(player, choice >> CHOICE_SHIFT); break;
      case PLAYED_BY_OWN_RACE: copy_race(player, ds_far(own_race(choice >> CHOICE_SHIFT))); break;
      case PLAYED_BY_COMPUTER: make_computer_player(player, choice); break;
      default: break;
    }
  }
  g_player_count = player;
}
/* Close the open game and make the new one. */
static void start_new_game(void)
{
  enum { EXTENSION = 3 };
  save_header();
  BP_LOCAL(struct GameHeader, WIZARD_HEADER_AT).turn = 0;
  CALL(close_game);
  restore_header();
  copy_text(DS_GAME_FILE_NAME, bp_far(WIZARD_NAME_AT));
  NEAR_AT(uint8_t, DS_GAME_FILE_NAME + strlen(LINN(DS_GAME_FILE_NAME)) - EXTENSION) = 0;
  make_players();
  check_races();
  make_names_different(true);
  make_emblems_different(true);
  if (g_start_window_busy_maybe == 0) {
    g_start_window_busy_maybe = 1;
    DestroyWindow(g_start_window);
    g_start_window = 0;
    ShowWindow(g_main_window, SW_SHOW);
  }
  CALL(create_game, 0);
  if (g_current_player == NO_PLAYER) CALL(run_host_mode);
}

/* new_game_wizard: ask for the settings of a new game and make it, or show the settings of the open one.
 * Tag: 15:0x6ab2 FUN_1070_6ab2, FAR CDECL (parent window, 1 = only show); no result.
 * The own races, their file names and the places of the buttons are in the frame of this function; DGROUP points to them. */
DECOMP(15, 0x6ab2, new_game_wizard, FAR_CDECL)
void new_game_wizard(uint16_t window, uint16_t view_only)
{
  enum { SIMPLE_DIALOG = 209, ADVANCED_BUTTON = 211, TUTORIAL_BUTTON = 212, START_BUTTON = 1072, WIZARD_OPEN = 128 };
  FRAME_ENTER_REGS(WIZARD_FRAME, 2);
  g_race_wizard_layout = bp_near(WIZARD_LAYOUT_AT);
  g_race_wizard_page = NO_PLAYER;
  g_race_wizard_view_only = view_only;
  const uint8_t was_open = g_ui_flags_a_maybe & WIZARD_OPEN;
  g_ui_flags_a_maybe |= WIZARD_OPEN;
  g_own_race_at = bp_near(WIZARD_RACES_AT);
  g_own_race_files_at = bp_near(WIZARD_FILES_AT);
  g_own_race_count = 0;
  memset(g_new_game_players, 0, MAX_PLAYERS);
  uint16_t button = ADVANCED_BUTTON, difficulty = 0;
  if (view_only != 0) {
    list_known_players();
  } else {
    save_header();
    set_default_players();
    button = run_dialog(window, SIMPLE_DIALOG, FN_SIMPLENEWGAMEDLG);
    set_default_conditions();
    if (button == START_BUTTON || button == ADVANCED_BUTTON) difficulty = use_simple_settings();
  }
  if (button == TUTORIAL_BUTTON) {
    restore_header();
    CALL(start_tutorial, 0);
  } else if (button != IDCANCEL && (button == START_BUTTON ? ask_name() : run_wizard_pages(window, difficulty))) {
    start_new_game();
  } else if (g_race_wizard_view_only == 0) {
    restore_header();
  }
  g_ui_flags_a_maybe = (uint8_t)((g_ui_flags_a_maybe & ~WIZARD_OPEN) | was_open);
  FRAME_LEAVE();
}
