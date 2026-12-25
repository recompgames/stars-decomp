/* Decompiled code segment 14, part of it: what a player may see in a new file. The rest of the segment: files/load_game.c, files/save_game.c.
 * Oracle: the original machine code, diffed by tests/scenarios/files/test_load_game.c. */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/kernel.h"
#include "runtime/kernel_file.h"
#include "runtime/mem.h"
#include "runtime/user.h"
#include "src/ui.h"
#include "src/files/load_game_shared.h"

/* How much a player learns of a thing: Fleet.version and Planet.info_level in the file. */
enum { LEVEL_SEEN = 3, LEVEL_WITH_CARGO = 4 };

/* ---- What goes into a player's file ------------------------------------------------------------------------------------------------------------ */

/* show_fleet_to_player: put a fleet into the file that is written next, with the designs of its ships.
 * Tag: 14:0x5028 FUN_1068_5028, FAR CDECL (fleet: far pointer, level: how much the player learns, for Fleet.version); no result. A leaf. */
DECOMP(14, 0x5028, show_fleet_to_player, FAR_CDECL)
void show_fleet_to_player(uint32_t fleet_at, uint16_t level)
{
  enum { SEEN_THIS_TURN = 1 << 20 };
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  if ((fleet->flags & GOES_INTO_FILE) == 0) {
    fleet->flags |= GOES_INTO_FILE;
    fleet->version = 0;
    fleet->state_flags |= SEEN_THIS_TURN;
    count_fleet(fleet->owner);
    for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++)
      if (fleet->ship_count[n] != 0) FAR_AT(struct ShipDesign, design_far(DS_SHIP_DESIGNS, fleet->owner, n))->flags |= GOES_INTO_FILE;
  }
  if (fleet->version < level) fleet->version = (uint8_t)level;
}

/* show_planet_to_player: put a planet into the file that is written next, with its owner and, unless the level is 2, the design of its starbase.
 * Tag: 14:0x51cc FUN_1068_51cc, FAR CDECL (planet: far pointer, player: whose file it is, level: how much the player learns, for Planet.info_level); no
 * result. A leaf. */
DECOMP(14, 0x51cc, show_planet_to_player, FAR_CDECL)
void show_planet_to_player(uint32_t planet_at, uint16_t player, uint16_t level)
{
  enum { WITHOUT_STARBASE = 2 };
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if ((planet->flags & GOES_INTO_FILE) == 0) {
    planet->flags |= GOES_INTO_FILE;
    planet->info_level = 0;
    player_row(player)->planet_count++;
  }
  if (planet->info_level < level) planet->info_level = (uint8_t)level;
  if (planet->owner == OWNER_NONE) return;
  show_player(planet->owner);
  if (level == WITHOUT_STARBASE || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) return;
  struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(DS_SB_DESIGNS, planet->owner, planet->starbase & PLANET_STARBASE_DESIGN_MASK));
  if (show_starbase_design(planet->owner, design)) design->version = 0;
  if (design->version < DESIGN_KNOWN) design->version = DESIGN_KNOWN;
}

static uint16_t bit_of_player(uint16_t player) { return player == NO_PLAYER ? 0 : (uint16_t)(1 << player); }
static uint16_t primary_trait(uint16_t player) { return CALL16(race_attribute, row_of(player), RACE_ATTR_PRIMARY_TRAIT); }
static void count_design(struct Player *row, uint16_t tables)
{
  if (tables == DS_SHIP_DESIGNS) row->design_count++;
  else row->fleet_and_sb_counts = (uint16_t)(row->fleet_and_sb_counts + (1 << PLAYER_SB_COUNT_SHIFT));
}

/* mark_what_player_sees: mark everything that goes into the turn file of a player, and count it in the players' rows. The writers go by these marks.
 * Tag: 14:0x5872 FUN_1068_5872, FAR CDECL (player, or -1 for the host's file, which has everything); no result. */
DECOMP(14, 0x5872, mark_what_player_sees, FAR_CDECL)
void mark_what_player_sees(uint16_t player)
{
  FRAME_ENTER_REGS(0, 1);
  CALL(mark_own_things, player);
  if (player == NO_PLAYER) {
    player_row(0)->planet_count = g_planet_count_in_game;
  } else {
    CALL(set_progress, PROGRESS_STEP);
    CALL(mark_what_fleets_see, player);
    CALL(set_progress, PROGRESS_STEP);
    CALL(mark_what_planets_see, player);
    CALL(set_progress, PROGRESS_STEP);
    CALL(mark_what_trait_shows, player);
    CALL(mark_known_designs, player);
  }
  FRAME_LEAVE();
}

/* The designs of a player: all go into the player's own file and the host's (`whole`), and none into another one so far. The ships are counted anew. */
static void mark_own_designs(uint16_t owner, uint16_t tables, uint16_t count, bool whole)
{
  for (uint16_t n = 0; n < count; n++) {
    struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(tables, owner, n));
    if (whole && (design->flags & DESIGN_FLAG_FREE) == 0) {
      design->flags |= GOES_INTO_FILE;
      design->version = FORM_WITH_ALL;
      design->total_remaining = 0;
      count_design(player_row(owner), tables);
    } else {
      design->flags &= (uint8_t)~GOES_INTO_FILE;
    }
  }
}
static void mark_own_player(uint16_t player, uint16_t n)
{
  struct Player *row = player_row(n);
  bool whole = player == NO_PLAYER || n == player;
  if (whole || (row->turn_flags & PLAYER_TURN_OUT) != 0) {
    row->record_flags |= PLAYER_RECORD_LONG_MASK;
    row->status_flags |= PLAYER_STATUS_BIT_0;
  } else {
    row->status_flags &= (uint8_t)~PLAYER_STATUS_BIT_0;
  }
  row->fleet_and_sb_counts = 0;
  row->design_count = 0;
  mark_own_designs(n, DS_SHIP_DESIGNS, SHIP_DESIGNS_PER_PLAYER, whole);
  mark_own_designs(n, DS_SB_DESIGNS, STARBASE_DESIGNS_PER_PLAYER, whole);
}
static void mark_own_planet(uint16_t player, struct Planet *planet)
{
  if (player != NO_PLAYER && planet->owner != player) {
    planet->flags &= (uint8_t)~GOES_INTO_FILE;
    return;
  }
  planet->flags |= GOES_INTO_FILE;
  planet->info_level = FORM_WITH_ALL;
  if (player != NO_PLAYER) player_row(player)->planet_count++;
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0)
    FAR_AT(struct ShipDesign, design_far(DS_SB_DESIGNS, planet->owner, planet->starbase & PLANET_STARBASE_DESIGN_MASK))->total_remaining++;
}
/* A fleet at a planet tells about it: more with a scanner, and all with one that looks into planets or when it is mining an unowned one. */
static uint16_t what_visitor_learns(uint32_t fleet_at, const struct Planet *planet, int16_t powers_at)
{
  enum { NO_SCANNER_LEVEL = 1, SCANNER_LEVEL = 3, CARGO_LEVEL = 4, SEES_CARGO_OF_PLANETS = 2, FLEET_AT_PLANET = 32 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint16_t level = CALLS(fleet_scanner_ranges, ARG32(fleet_at), 0, 0, bp_near(powers_at)) < 0 ? NO_SCANNER_LEVEL : SCANNER_LEVEL;
  if (BP_LOCAL(int16_t, powers_at) >= SEES_CARGO_OF_PLANETS) level = CARGO_LEVEL;
  if ((fleet->flags & FLEET_AT_PLANET) == 0 || planet->owner != OWNER_NONE) return level;
  if ((FLEET_WAYPOINT(fleet->waypoints, 0)->flags & WAYPOINT_TASK_MASK) != WAYPOINT_TASK_REMOTE_MINING) return level;
  return (int32_t)CALL(fleet_mining_rate, ARG32(fleet_at)) > 0 ? CARGO_LEVEL : level;
}
static void mark_own_fleet(uint16_t player, uint32_t fleet_at, int16_t powers_at)
{
  enum { SEEN_THIS_TURN = 1 << 20 };
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  fleet->state_flags &= ~(uint32_t)SEEN_THIS_TURN;
  fleet->flags &= (uint8_t)~FLEET_FLAG_ORDERED;
  if ((player != NO_PLAYER && fleet->owner != player) || (fleet->flags & FLEET_FLAG_EMPTY) != 0) {
    fleet->flags &= (uint8_t)~GOES_INTO_FILE;
    return;
  }
  fleet->flags |= GOES_INTO_FILE;
  fleet->version = FORM_WITH_ALL;
  count_fleet(fleet->owner);
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
    if (fleet->ship_count[n] == 0) continue;
    struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(DS_SHIP_DESIGNS, fleet->owner, n));
    design->total_remaining += (uint32_t)(int32_t)fleet_ships(fleet, n);
  }
  if (player == NO_PLAYER || fleet->planet_id == FLEET_IN_DEEP_SPACE) return;
  uint32_t planet = planet_far(fleet->planet_id);
  uint16_t level = what_visitor_learns(fleet_at, FAR_AT(struct Planet, planet), powers_at);
  CALL(show_planet_to_player, ARG32(planet), player, level);
}
/* The host sees all; a player so far the traders, the minefields seen before and, with the packet trait, every packet. */
static void mark_own_object(uint16_t player, bool sees_packets, struct MapObject *object)
{
  uint16_t owner = map_object_owner(object->owner_kind_bits);
  switch (map_object_kind(object->owner_kind_bits)) {
    case MAPOBJ_KIND_PACKET:
      object->packet_target = (uint16_t)((object->packet_target & ~PACKET_SEEN) | (sees_packets ? PACKET_SEEN : 0));
      if (sees_packets) show_player(owner);
      break;
    case MAPOBJ_KIND_WORMHOLE:
      object->wormhole_state = (uint16_t)((object->wormhole_state & ~WORMHOLE_SEEN) | (player == NO_PLAYER ? WORMHOLE_SEEN : 0));
      break;
    case MAPOBJ_KIND_TRADER: object->trader_motion |= TRADER_SEEN; break;
    case MAPOBJ_KIND_MINEFIELD:
      if ((object->seen_by_mask & bit_of_player(player)) != 0) show_player(owner);
      break;
    default: break;
  }
}

/* mark_own_things: take the marks of the last file away and mark what the player owns, with the planets that the player's fleets are at.
 * Tag: 14:0x58e4 FUN_1068_58e4, FAR CDECL (player, or -1 for the host's file, which gets everything); no result.
 * Without the ratings kept in the designs 7:0x31a2 adds to the word for the scanner's powers, and that was never cleared: a selector of the planet loop is
 * still in it, so every planet with a visitor is shown with its cargo. In the same way 14:0x5d44 finds the segment of the starbase designs in its word when
 * 14:0x5872 calls it after this.
 * For the host the planets are not counted; 14:0x5872 puts their number in the first row. */
DECOMP(14, 0x58e4, mark_own_things, FAR_CDECL)
void mark_own_things(uint16_t player)
{
  enum { FRAME = 32, POWERS_AT = -6, STARBASE_TABLE_SEGMENT_AT = -28 };
  FRAME_ENTER_REGS(FRAME, 2);
  bool sees_packets = primary_trait(player) == PRIMARY_TRAIT_PACKET_PHYSICS || player == NO_PLAYER;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_player_count; n++) player_row(n)->planet_count = 0;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_player_count; n++) mark_own_player(player, n);
  if (player != NO_PLAYER) BP_LOCAL(uint16_t, STARBASE_TABLE_SEGMENT_AT) = FP_SEG(*designs_of(DS_SB_DESIGNS, player));
  for (uint16_t n = 0; n < g_planet_count; n++) mark_own_planet(player, FAR_AT(struct Planet, planet_far(n)));
  BP_LOCAL(uint16_t, POWERS_AT) = g_planet_table_segment;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) mark_own_fleet(player, fleet_table_entry(n), POWERS_AT);
  for (uint16_t n = 0; n < g_map_object_count; n++) mark_own_object(player, sees_packets, FAR_AT(struct MapObject, object_far(n)));
  FRAME_LEAVE();
}

/* Something that scans, and what it reaches. Distances are compared squared. The inner range is that of a scanner that looks into planets. */
struct Sight {
  uint16_t player;
  uint32_t place; /* x in the low word, y in the high word */
  int16_t range;
  int32_t range_squared, inner_squared;
  uint16_t cloak_left;    /* the percentage that is left of the cloak of a fleet */
  bool sees_fleet_cargo;  /* of the fleets at the same place */
  bool finds_large_fields; /* a minefield is seen from inside it */
};
enum { PERCENT = 100, NO_LIMIT = 10000 /* the range of a stargate, or a starbase that can be seen from the whole of a range */ };

static int32_t squared(int16_t value) { return square(value); }
static struct Sight new_sight(uint16_t player, uint32_t place, int16_t range, int16_t inner)
{
  return (struct Sight){.player = player, .place = place, .range = range, .range_squared = squared(range), .inner_squared = squared(inner), .cloak_left = PERCENT};
}
static int32_t distance_squared(const struct Sight *sight, uint32_t place)
{
  return add32(squared(abs16(diff16((uint16_t)sight->place, (uint16_t)place))), squared(abs16(diff16((uint16_t)(sight->place >> 16), (uint16_t)(place >> 16)))));
}
/* A range that did not fit in 16 bits is negative, and nothing is in it. */
static bool is_in_range(const struct Sight *sight, uint32_t place) { return sight->range >= 0 && distance_squared(sight, place) <= sight->range_squared; }

/* A cloak of n percent makes the range n percent shorter. */
static int32_t behind_cloak(int32_t range_squared, int16_t cloak)
{
  int32_t left = (int16_t)(PERCENT - cloak);
  return idiv32(mul32(idiv32(mul32(left, range_squared), PERCENT), left), PERCENT);
}
static bool sees_fleet(const struct Sight *sight, uint32_t fleet_at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  bool in_orbit = fleet->planet_id != FLEET_IN_DEEP_SPACE;
  int32_t distance = distance_squared(sight, fleet->xy);
  if (!is_in_range(sight, fleet->xy) || (in_orbit && distance > sight->inner_squared)) return false;
  int16_t cloak = CALLS(fleet_cloak_percent, ARG32(fleet_at));
  if (sight->cloak_left != PERCENT) cloak = idiv16((int16_t)(sight->cloak_left * cloak), PERCENT);
  if (cloak == 0) return true;
  return behind_cloak(sight->range_squared, cloak) >= distance && (!in_orbit || behind_cloak(sight->inner_squared, cloak) >= distance);
}
static void show_fleets_in_sight(const struct Sight *sight)
{
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) {
    uint32_t fleet_at = fleet_table_entry(n);
    const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    if (sight->sees_fleet_cargo && fleet->xy == sight->place && ((fleet->flags & GOES_INTO_FILE) == 0 || fleet->version < LEVEL_WITH_CARGO))
      CALL(show_fleet_to_player, ARG32(fleet_at), LEVEL_WITH_CARGO);
    if ((fleet->flags & GOES_INTO_FILE) == 0 && sees_fleet(sight, fleet_at)) CALL(show_fleet_to_player, ARG32(fleet_at), LEVEL_SEEN);
  }
}

/* Minefields and wormholes are cloaked: a quarter of the range (a sixteenth of its square) finds them, or the inner range, or the whole range once they have
 * been found. */
static bool sees_cloaked_object(const struct Sight *sight, uint16_t found_by, int32_t distance)
{
  enum { QUARTER_SQUARED_SHIFT = 4 };
  return (found_by & bit_of_player(sight->player)) != 0 || distance <= sight->inner_squared || distance <= sight->range_squared >> QUARTER_SQUARED_SHIFT;
}
static bool sees_minefield(const struct Sight *sight, const struct MapObject *field)
{
  int32_t distance = distance_squared(sight, field->xy);
  if (is_in_range(sight, field->xy)) return sees_cloaked_object(sight, field->known_to_mask, distance) || (sight->finds_large_fields && field->mine_count >= distance);
  return sight->finds_large_fields && (distance <= sight->inner_squared || field->mine_count >= distance);
}
static void show_objects_in_sight(const struct Sight *sight)
{
  uint16_t player_bit = bit_of_player(sight->player);
  if (sight->player == NO_PLAYER) return;
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    struct MapObject *object = FAR_AT(struct MapObject, object_far(n));
    uint16_t kind = map_object_kind(object->owner_kind_bits), owner = map_object_owner(object->owner_kind_bits);
    if (kind > MAPOBJ_KIND_TRADER || sees_object(sight->player, object)) continue;
    if (kind == MAPOBJ_KIND_MINEFIELD) {
      if (!sees_minefield(sight, object)) continue;
      object->known_to_mask |= player_bit;
      object->seen_by_mask |= player_bit;
      show_player(owner);
    } else if (!is_in_range(sight, object->xy)) {
      continue;
    } else if (kind == MAPOBJ_KIND_PACKET) {
      object->packet_target |= PACKET_SEEN;
      show_player(owner);
    } else if (kind == MAPOBJ_KIND_TRADER) {
      object->trader_motion |= TRADER_SEEN;
    } else if (sees_cloaked_object(sight, object->seen_mask, distance_squared(sight, object->xy))) {
      object->seen_mask |= player_bit;
      object->wormhole_state |= WORMHOLE_SEEN;
    }
  }
}

/* The dword at +0x87 of a starbase design is the part of the squared range, in ten-thousandths, from which the starbase can be seen. */
static bool sees_starbase(const struct Sight *sight, const struct Planet *planet)
{
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(DS_SB_DESIGNS, planet->owner, planet->starbase & PLANET_STARBASE_DESIGN_MASK));
  int32_t visible = (int32_t)design->rating;
  return visible >= NO_LIMIT || idiv32(mul32(visible, sight->range_squared), NO_LIMIT) >= distance_squared(sight, planet_position(planet->id));
}
enum { PLANET_WITHOUT_STARBASE = 2, PLANET_SEEN = 3 };
static bool is_planet_shown(const struct Planet *planet) { return (planet->flags & GOES_INTO_FILE) != 0 && planet->info_level >= PLANET_SEEN; }
/* A planet is seen without its starbase when that is cloaked. */
static void show_planets_in_sight(const struct Sight *sight)
{
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, planet_far(n));
    if (is_planet_shown(planet) || !is_in_range(sight, planet_position(planet->id))) continue;
    bool has_starbase = (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 && planet->owner != OWNER_NONE;
    CALL(show_planet_to_player, ARG32(planet_far(n)), sight->player, has_starbase && !sees_starbase(sight, planet) ? PLANET_WITHOUT_STARBASE : PLANET_SEEN);
  }
}

/* A fleet of somebody else is only seen here when it is at a planet of the player. */
static void show_visitor(uint16_t player, uint32_t fleet_at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  if ((fleet->flags & GOES_INTO_FILE) != 0 || fleet->planet_id == FLEET_IN_DEEP_SPACE) return;
  if (FAR_AT(struct Planet, planet_far(fleet->planet_id))->owner == player) CALL(show_fleet_to_player, ARG32(fleet_at), LEVEL_SEEN);
}

/* mark_what_fleets_see: mark the fleets, things on the map and planets that the scanners of a player's fleets reach.
 * Tag: 14:0x5d44 FUN_1068_5d44, FAR CDECL (player); no result.
 * A minefield is also seen by a fleet inside it that has no scanner. The word for the scanner's powers is not cleared first, which matters when the ratings
 * are not kept in the designs (see 14:0x58e4). */
DECOMP(14, 0x5d44, mark_what_fleets_see, FAR_CDECL)
void mark_what_fleets_see(uint16_t player)
{
  enum { FRAME = 64, INNER_AT = -26, POWERS_AT = -28, CLOAK_LEFT_AT = -30, SEES_FLEET_CARGO = 1, SEES_PLANET_CARGO = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) {
    uint32_t fleet_at = fleet_table_entry(n);
    const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    if (fleet->owner != player) {
      show_visitor(player, fleet_at);
      continue;
    }
    bool in_orbit = fleet->planet_id != FLEET_IN_DEEP_SPACE;
    if ((fleet->flags & FLEET_FLAG_SEES_PLANET) != 0 && in_orbit) CALL(show_planet_to_player, ARG32(planet_far(fleet->planet_id)), player, PLANET_SEEN);
    int16_t range = CALLS(fleet_scanner_ranges, ARG32(fleet_at), bp_near(INNER_AT), bp_near(CLOAK_LEFT_AT), bp_near(POWERS_AT));
    int16_t inner = BP_LOCAL(int16_t, INNER_AT);
    uint16_t powers = BP_LOCAL(uint16_t, POWERS_AT);
    struct Sight sight = new_sight(player, fleet->xy, range < 0 ? 0 : range, inner);
    sight.cloak_left = BP_LOCAL(uint16_t, CLOAK_LEFT_AT);
    sight.sees_fleet_cargo = (powers & SEES_FLEET_CARGO) != 0;
    sight.finds_large_fields = true;
    show_fleets_in_sight(&sight);
    show_objects_in_sight(&sight);
    if ((powers & SEES_PLANET_CARGO) != 0 && in_orbit) CALL(show_planet_to_player, ARG32(planet_far(fleet->planet_id)), player, LEVEL_WITH_CARGO);
    if (inner <= 0) continue;
    sight = new_sight(player, fleet->xy, inner, inner);
    show_planets_in_sight(&sight);
  }
  FRAME_LEAVE();
}

static struct Sight sight_of_planet(uint16_t player, uint16_t n, int16_t inner_at)
{
  int16_t range = CALLS(planet_scanner_range, ARG32(planet_far(n)), bp_near(inner_at));
  return new_sight(player, planet_position(FAR_AT(struct Planet, planet_far(n))->id), range, BP_LOCAL(int16_t, inner_at));
}
static bool is_planet_of(uint16_t player, uint16_t n) { return FAR_AT(struct Planet, planet_far(n))->owner == player; }
static void show_step(uint16_t player)
{
  if (player != NO_PLAYER) CALL(set_progress, PROGRESS_STEP);
}
/* The Interstellar Traveler's stargates look at the planets with a stargate that they reach. */
static void show_planets_with_gates(const struct Sight *sight)
{
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, planet_far(n));
    if (is_planet_shown(planet) || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) continue;
    if (CALL16(stargate_range, ARG32(planet_far(n)), 0, 0) == 0) continue;
    if (sight->range < NO_LIMIT && (!is_in_range(sight, planet_position(planet->id)) || !sees_starbase(sight, planet))) continue;
    CALL(show_planet_to_player, ARG32(planet_far(n)), sight->player, PLANET_SEEN);
  }
}
/* The reach of the stargate of each starbase design. Answers whether there is one. */
static bool find_gates(uint16_t player, int16_t *reach)
{
  bool has_gates = false;
  for (uint16_t n = 0; n < STARBASE_DESIGNS_PER_PLAYER; n++) {
    if ((FAR_AT(struct ShipDesign, design_far(DS_SB_DESIGNS, player, n))->flags & DESIGN_FLAG_FREE) != 0) continue;
    reach[n] = CALLS(stargate_range, ARG32(0), player, n);
    if (reach[n] > 0) has_gates = true;
  }
  return has_gates;
}

/* mark_what_planets_see: mark the fleets, things on the map and planets that the scanners of a player's planets reach.
 * Tag: 14:0x6340 FUN_1068_6340, FAR CDECL (player); no result. */
DECOMP(14, 0x6340, mark_what_planets_see, FAR_CDECL)
void mark_what_planets_see(uint16_t player)
{
  enum { FRAME = 106, INNER_AT = -34 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t reach[PLANET_STARBASE_DESIGN_MASK + 1] = {0};
  bool has_gates = primary_trait(player) == PRIMARY_TRAIT_INTERSTELLAR_TRAVELER && find_gates(player, reach);
  show_step(player);
  for (uint16_t n = 0; n < g_planet_count; n++) {
    if (!is_planet_of(player, n)) continue;
    struct Sight sight = sight_of_planet(player, n, INNER_AT);
    show_fleets_in_sight(&sight);
  }
  show_step(player);
  for (uint16_t n = 0; n < g_planet_count; n++) {
    if (!is_planet_of(player, n)) continue;
    struct Sight sight = sight_of_planet(player, n, INNER_AT);
    show_objects_in_sight(&sight);
  }
  show_step(player);
  for (uint16_t n = 0; n < g_planet_count; n++) {
    if (!is_planet_of(player, n)) continue;
    struct Sight sight = sight_of_planet(player, n, INNER_AT);
    const struct Planet *planet = FAR_AT(struct Planet, planet_far(n));
    int16_t range = reach[planet->starbase & PLANET_STARBASE_DESIGN_MASK];
    if (!has_gates || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0 || range <= 0) continue;
    sight = new_sight(player, sight.place, range, range);
    show_planets_with_gates(&sight);
  }
  show_step(player);
  for (uint16_t n = 0; n < g_planet_count; n++) {
    if (!is_planet_of(player, n)) continue;
    struct Sight sight = sight_of_planet(player, n, INNER_AT);
    int16_t inner = BP_LOCAL(int16_t, INNER_AT);
    if (inner <= 0) continue;
    sight = new_sight(player, sight.place, inner, inner);
    show_planets_in_sight(&sight);
  }
  FRAME_LEAVE();
}

/* A packet of the Packet Physics race scans as far as its warp squared, into planets too. */
static void show_what_packets_see(uint16_t player)
{
  enum { BYTE_BITS = 8 };
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    struct MapObject *packet = FAR_AT(struct MapObject, object_far(n));
    if (map_object_kind(packet->owner_kind_bits) != MAPOBJ_KIND_PACKET || map_object_owner(packet->owner_kind_bits) != player) continue;
    if ((packet->packet_target >> BYTE_BITS & MAPOBJ_PACKET_WARP_MASK) == 0) continue; /* salvage */
    packet->packet_target |= PACKET_SEEN;
    int16_t warp = (int16_t)MAPOBJ_PACKET_WARP(packet->packet_target >> BYTE_BITS), range = (int16_t)(warp * warp);
    struct Sight sight = new_sight(player, packet->xy, range, range);
    show_fleets_in_sight(&sight);
    show_objects_in_sight(&sight);
    show_planets_in_sight(&sight);
  }
}
/* The minefields of the Space Demolition race see the fleets in them; the cloak is the chance to stay unseen. */
static void show_what_minefields_see(uint16_t player)
{
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    const struct MapObject *field = FAR_AT(struct MapObject, object_far(n));
    if (map_object_kind(field->owner_kind_bits) != MAPOBJ_KIND_MINEFIELD || map_object_owner(field->owner_kind_bits) != player) continue;
    struct Sight sight = new_sight(player, field->xy, 0, 0);
    for (uint16_t k = 0; (int16_t)k < (int16_t)g_fleet_count && fleet_table_entry(k) != 0; k++) {
      uint32_t fleet_at = fleet_table_entry(k);
      const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
      if ((fleet->flags & (GOES_INTO_FILE | FLEET_FLAG_EMPTY)) != 0 || fleet->planet_id != FLEET_IN_DEEP_SPACE) continue;
      if (distance_squared(&sight, fleet->xy) > field->mine_count) continue;
      int16_t cloak = CALLS(fleet_cloak_percent, ARG32(fleet_at));
      if (cloak != 0 && CALLS(random_below, PERCENT) < cloak) continue;
      CALL(show_fleet_to_player, ARG32(fleet_at), LEVEL_SEEN);
    }
  }
}

/* mark_what_trait_shows: mark what the packets of a Packet Physics race or the minefields of a Space Demolition race see.
 * Tag: 14:0x6bc0 FUN_1068_6bc0, FAR CDECL (player); no result. */
DECOMP(14, 0x6bc0, mark_what_trait_shows, FAR_CDECL)
void mark_what_trait_shows(uint16_t player)
{
  enum { FRAME = 58 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t trait = primary_trait(player);
  if (trait == PRIMARY_TRAIT_PACKET_PHYSICS) show_what_packets_see(player);
  else if (trait == PRIMARY_TRAIT_SPACE_DEMOLITION) show_what_minefields_see(player);
  FRAME_LEAVE();
}

/* The designs of another player: those seen in a battle go into the file with all that is known, those of the ships and starbases in sight up to `version`. */
static void mark_designs_of(uint16_t owner, uint16_t tables, uint16_t count, uint16_t player, uint8_t version)
{
  for (uint16_t n = 0; n < count; n++) {
    struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(tables, owner, n));
    bool is_known = (design->seen_by_players & bit_of_player(player)) != 0;
    if (!is_known && (design->flags & GOES_INTO_FILE) == 0) continue;
    design->flags |= GOES_INTO_FILE;
    design->version = is_known ? FORM_WITH_ALL : version;
    show_names(player_row(owner));
    count_design(player_row(owner), tables);
  }
}

/* mark_known_designs: mark the designs of the other players that the player knows, and count them.
 * Tag: 14:0x71a4 FUN_1068_71a4, FAR CDECL (player); no result. A War Monger knows every design at sight. */
DECOMP(14, 0x71a4, mark_known_designs, FAR_CDECL)
void mark_known_designs(uint16_t player)
{
  enum { FRAME = 18 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint8_t version = primary_trait(player) == PRIMARY_TRAIT_WAR_MONGER ? FORM_WITH_ALL : DESIGN_KNOWN;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_player_count; n++) {
    if (n == player) continue;
    struct Player *row = player_row(n);
    row->design_count = 0;
    mark_designs_of(n, DS_SHIP_DESIGNS, SHIP_DESIGNS_PER_PLAYER, player, version);
    row->fleet_and_sb_counts &= PLAYER_FLEET_COUNT_MASK;
    mark_designs_of(n, DS_SB_DESIGNS, STARBASE_DESIGNS_PER_PLAYER, player, version);
  }
  FRAME_LEAVE();
}
