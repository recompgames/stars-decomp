/* Decompiled code segment 18 (NE segment 18, selector 0x0090).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/ai/test_ai_fleets.c and test_ai_fleets_live.c.
 *
 * What the turns of the computer players (segments 17, 19, 20 and 21) are made of: orders for colonizers, scouts,
 * warfleets and freighters, warps that suit the minefields, freight hubs, and searches through fleets and planets.
 * The player is always g_current_player. Colonists are counted in hundreds, distances are compared as squares.
 *
 * A helper without a DECOMP line has no frame: it works in the frame of the function that calls it.
 * The rest of the segment: ai/ai_build.c (shared designs, production and research). */
#include <string.h>

#include "runtime/fp80.h"
#include "src/ai.h"
#include "src/crt34.h"
#include "src/ai/ai_fleets_shared.h"
/* Entry n of the map objects and of the known planets, which the game keeps as separate offset and segment words. */
static uint32_t map_object_at(uint16_t n) { return MK_FP(g_map_objects_segment, (uint16_t)(g_map_objects + (uint16_t)(n * sizeof(struct MapObject)))); }
static uint16_t store_selected_fleet(void) { return CALL16(fleet_record_io, STORE_SELECTED, DS_CURRENT_FLEET); }

/* ---- cargo and orders of a fleet ------------------------------------------------------------------------------------------------ */

/* move_cargo: move up to `amount` of one kind of cargo from one object to another; a negative amount moves it the other way.
 * Tag: 18:0x0750 FUN_1088_0750, FAR CDECL (from kind, from id, to kind, to id, cargo, amount); AX = what was moved.
 * Objects are OBJECT_* kinds. change_cargo with a delta of 0 answers how much there is; the receiver may take less than offered. */
DECOMP(18, 0x0750, move_cargo, FAR_CDECL)
int16_t move_cargo(uint16_t from_kind, uint16_t from_id, uint16_t to_kind, uint16_t to_id, uint16_t cargo, int16_t amount)
{
  FRAME_ENTER_REGS(4, 2);
  if (amount < 0) {
    uint16_t kind = from_kind, id = from_id;
    from_kind = to_kind;
    from_id = to_id;
    to_kind = kind;
    to_id = id;
    amount = (int16_t)-(uint16_t)amount;
  }
  int16_t moved = 0;
  if (amount != 0) {
    int32_t there = (int32_t)CALL(change_cargo, from_kind, from_id, cargo, ARG32(0), 0);
    if (there < amount) amount = (int16_t)there;
    if (amount != 0) {
      moved = CALLS(change_cargo, to_kind, to_id, cargo, ARG32((int32_t)amount), 0);
      if (moved != 0) CALL(change_cargo, from_kind, from_id, cargo, ARG32((int32_t)(int16_t)-(uint16_t)moved), 0);
    }
  }
  FRAME_LEAVE();
  return moved;
}

/* land_colonists: move up to `amount` colonists from a fleet to a planet.
 * Tag: 18:0x07ee FUN_1088_07ee, FAR CDECL (fleet id, planet id, amount); AX = how many were moved. */
DECOMP(18, 0x07ee, land_colonists, FAR_CDECL)
int16_t land_colonists(uint16_t fleet_id, uint16_t planet_id, int16_t amount)
{
  FRAME_ENTER_REGS(4, 2);
  if (amount != 0) {
    int32_t aboard = (int32_t)CALL(change_cargo, OBJECT_FLEET, fleet_id, CARGO_COLONISTS, ARG32(0), 0);
    if (aboard < amount) amount = (int16_t)aboard;
    if (amount != 0) {
      CALL(change_cargo, OBJECT_FLEET, fleet_id, CARGO_COLONISTS, ARG32((int32_t)(int16_t)-(uint16_t)amount), 0);
      CALL(change_cargo, OBJECT_PLANET, planet_id, CARGO_COLONISTS, ARG32((int32_t)amount), 0);
    }
  }
  FRAME_LEAVE();
  return amount;
}

/* set_fleet_destination: give a fleet one new waypoint after its first (or its last) one and drop the rest.
 * Tag: 18:0x2664 FUN_1088_2664, FAR CDECL (fleet: far pointer, waypoint: near pointer, after_last); AX = what fleet_record_io answers.
 * The fleet becomes the selected one, so the change is made in that copy and its waypoint list; the list grows when it is full.
 * A waypoint at the same place as the one before it replaces that one. */

DECOMP(18, 0x2664, set_fleet_destination, FAR_CDECL)
uint16_t set_fleet_destination(uint32_t fleet, uint16_t waypoint, int16_t after_last)
{
  FRAME_ENTER_REGS(6, 2);
  select_fleet(FAR_AT(struct Fleet, fleet));
  uint32_t list = MK_FP(g_waypoint_table_segment, g_waypoint_table);
  uint16_t capacity = FAR_AT(struct ListHeader, list)->capacity;
  if (capacity == g_waypoint_count) {
    list = CALL(typed_array_resize, ARG32(list), (uint16_t)(capacity + 1));
    g_waypoint_table = FP_OFF(list);
    g_waypoint_table_segment = FP_SEG(list);
  }
  int16_t before = after_last == 0 ? 0 : (int16_t)(g_waypoint_count - 1);
  const struct Waypoint *wanted = &NEAR_AT(struct Waypoint, waypoint);
  const struct Waypoint *last = FLEET_WAYPOINT(list, before);
  if (last->x != wanted->x || last->y != wanted->y) {
    before++;
  } else if ((int16_t)g_waypoint_count > 1) {
    g_waypoint_count = 1;
    (void)store_selected_fleet();
  }
  *selected_waypoint((uint16_t)before) = *wanted;
  g_waypoint_count = (uint16_t)(before + 1);
  FAR_AT(struct ListHeader, list)->count = (uint8_t)g_waypoint_count;
  uint16_t stored = store_selected_fleet();
  FRAME_LEAVE();
  return stored;
}

/* ---- where a fleet goes: colonizers, wormholes, minefields, attacks, freight ---- */

/* The distance between two coordinates of a map axis, without its sign. */
static inline int16_t axis_distance(uint16_t a, uint16_t b) { return abs16(diff16(a, b)); }

/* These two kinds of computer player colonize without looking at how good a planet is, and count unknown planets as free. */
static bool ai_colonizes_anything(uint16_t player) { return ai_kind(player) == PLAYER_AI_KIND_0 || ai_kind(player) == PLAYER_AI_KIND_5; }
static const struct Waypoint *next_waypoint(const struct Fleet *fleet) { return waypoint_of(fleet, 1); }
/* Is the fleet under way to a target of this kind (WAYPOINT_TARGET_*)? */
static bool heads_for(const struct Fleet *fleet, uint16_t kind)
{
  return has_next_waypoint(fleet) && target_kind(next_waypoint(fleet)) == kind;
}
enum { WARP_5_DISTANCE = 25 /* light years a turn */, FLEET_WARP = 4 /* of the orders that do not ask for the best warp */ };
/* The turns a trip takes at warp 5, rounded up. */
static int32_t turns_at_warp_5(uint32_t from, uint32_t to)
{
  Fp80 distance = crt_sqrt_34_0d68(fp80_from_i32(distance_squared_32(from, to)));
  return idiv32(add32(fp80_to_i32_ftol(distance), WARP_5_DISTANCE - 1), WARP_5_DISTANCE);
}

/* The best warp of a fleet for its trip, as WAYPOINT_WARP_MASK bits. */
static uint16_t best_warp_bits(uint32_t fleet) { return (uint16_t)(CALL16(fleet_best_warp, ARG32(fleet), 1) << WAYPOINT_WARP_SHIFT) & WAYPOINT_WARP_MASK; }

/* Fill in the warp of a new waypoint, give it to the fleet and mark the fleet as having orders; 1 when it was stored. */
static uint16_t send_along(uint32_t fleet, struct Waypoint *waypoint, uint16_t waypoint_at)
{
  waypoint->flags |= best_warp_bits(fleet);
  if (CALL16(set_fleet_destination, ARG32(fleet), waypoint_at, 0) == 0) return 0;
  FAR_AT(struct Fleet, fleet)->flags |= FLEET_FLAG_ORDERED;
  return 1;
}

/* send_colonizer: send a fleet to a planet to colonize it, at its best warp.
 * Tag: 18:0x0864 FUN_1088_0864, FAR CDECL (fleet: far pointer, planet id); AX = 1 when the order was stored, else 0. */
DECOMP(18, 0x0864, send_colonizer, FAR_CDECL)
uint16_t send_colonizer(uint32_t fleet, uint16_t planet_id)
{
  enum { FRAME = 18, WAYPOINT_AT = -18 };
  FRAME_ENTER_REGS(FRAME, 2);
  select_fleet(FAR_AT(struct Fleet, fleet));
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, WAYPOINT_AT);
  memset(waypoint, 0, sizeof *waypoint);
  uint32_t place = planet_position(planet_id);
  waypoint->x = (uint16_t)place;
  waypoint->y = (uint16_t)(place >> 16);
  waypoint->target_id = planet_id;
  waypoint->flags = WAYPOINT_TARGET_PLANET | WAYPOINT_TASK_COLONIZE | WAYPOINT_TASK_NOT_DONE;
  uint16_t sent = send_along(fleet, waypoint, bp_near(WAYPOINT_AT));
  FRAME_LEAVE();
  return sent;
}

/* send_fleet_to_map_object: send a fleet to a map object (a wormhole), at its best warp and without a task.
 * Tag: 18:0x08fe FUN_1088_08fe, FAR CDECL (fleet: far pointer, object: far pointer); AX = 1 when the order was stored, else 0. */
DECOMP(18, 0x08fe, send_fleet_to_map_object, FAR_CDECL)
uint16_t send_fleet_to_map_object(uint32_t fleet, uint32_t object)
{
  enum { FRAME = 18, WAYPOINT_AT = -18 };
  FRAME_ENTER_REGS(FRAME, 2);
  select_fleet(FAR_AT(struct Fleet, fleet));
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, WAYPOINT_AT);
  memset(waypoint, 0, sizeof *waypoint);
  const struct MapObject *target = FAR_AT(struct MapObject, object);
  waypoint->x = target->x;
  waypoint->y = target->y;
  waypoint->target_id = target->id_kind;
  waypoint->flags = WAYPOINT_TARGET_MAP_OBJECT;
  uint16_t sent = send_along(fleet, waypoint, bp_near(WAYPOINT_AT));
  FRAME_LEAVE();
  return sent;
}

enum { WORMHOLE_RANGE_SQUARED = 216 * 216, NO_DISTANCE_YET = 1000000 };
/* wormhole_worth_trying: pick a wormhole near a place, or none.
 * Tag: 18:0x0c48 FUN_1088_0c48, FAR CDECL (place: near pointer to x and y, distance squared to the best planet); DX:AX = far pointer to the
 * map object or 0. Wormholes farther than twice the distance to that planet, or than 216 light years, do not count.
 * One the player has gone through before is worth 10 to 70 percent by its stability (wormhole_instability: 0 = rock solid), an untried one 90
 * when it is nearer than the planet, else 50; the best one is then taken with that probability.
 * The square of the distance is cut to 16 bits, as in the original, so some far wormholes look near. */
DECOMP(18, 0x0c48, wormhole_worth_trying, FAR_CDECL)
uint32_t wormhole_worth_trying(uint16_t place, int32_t planet_distance)
{
  FRAME_ENTER_REGS(26, 2);
  uint16_t player_bit = (uint16_t)(1u << (g_current_player & 31));
  int32_t best_distance = NO_DISTANCE_YET;
  int16_t best_chance = 0;
  uint32_t best = 0;
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    uint32_t at = map_object_at(n);
    const struct MapObject *object = FAR_AT(struct MapObject, at);
    if (map_object_kind(object->owner_kind_bits) != MAPOBJ_KIND_WORMHOLE) continue;
    uint32_t from = NEAR_AT(uint32_ua, place);
    int32_t distance = (int16_t)distance_squared_32(from, object->xy);
    if (distance > mul32(planet_distance, 4) || distance > WORMHOLE_RANGE_SQUARED) continue;
    int16_t chance;
    if ((object->traversed_mask & player_bit) != 0) chance = (int16_t)((7 - CALL16(wormhole_instability, ARG32(at))) * 10);
    else chance = distance <= planet_distance ? 90 : 50;
    if (chance < best_chance || (chance == best_chance && distance >= best_distance)) continue;
    best_chance = chance;
    best = at;
    best_distance = distance;
  }
  if (best != 0 && CALLS(random_below, 100) >= best_chance) best = 0;
  FRAME_LEAVE();
  return best;
}

/* The nearest planet whose colonize_state is `state` (or PLANET_NONE); *distance gets the square of its distance. */
static uint16_t nearest_planet_in_state(uint32_t from, uint8_t state, int32_t *distance)
{
  uint16_t nearest = PLANET_NONE;
  *distance = 99999999;
  for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) {
    if (planet_info((uint16_t)id)->colonize_state != state) continue;
    uint32_t place = planet_position((uint16_t)id);
    int32_t dx = axis_distance((uint16_t)from, (uint16_t)place), dy = axis_distance((uint16_t)(from >> 16), (uint16_t)(place >> 16));
    if (dx >= *distance || dy >= *distance || square32(dx) >= *distance) continue;
    int32_t squared = add32(square32(dx), square32(dy));
    if (squared >= *distance) continue;
    *distance = squared;
    nearest = (uint16_t)id;
  }
  return nearest;
}
/* Fill PlanetInfo.colonize_state of all planets: what a colonizer has to know about each. */
static void note_colonize_states(uint32_t fleet, uint8_t unknown_state)
{
  for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) planet_info((uint16_t)id)->colonize_state = unknown_state;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    const struct Planet *planet = FAR_AT(struct Planet, at);
    uint8_t state = PLANET_COLONIZE_FREE;
    if (planet->owner != OWNER_NONE) state = planet->owner == g_current_player ? PLANET_COLONIZE_OWN : PLANET_COLONIZE_FOREIGN;
    else if (!ai_colonizes_anything(g_current_player) && CALLS(planet_value_for_player, ARG32(at), g_current_player) < 0) state = PLANET_COLONIZE_HOSTILE;
    planet_info(planet->id)->colonize_state = state;
  }
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *other = FAR_AT(struct Fleet, at);
    if (other->owner != g_current_player || at == fleet || !heads_for(other, WAYPOINT_TARGET_PLANET)) continue;
    const struct Waypoint *next = next_waypoint(other);
    if (!ai_colonizes_anything(g_current_player) || (next->flags & WAYPOINT_TASK_MASK) == WAYPOINT_TASK_COLONIZE)
      planet_info(next->target_id)->colonize_state = PLANET_COLONIZE_BOUND;
  }
}

/* nearest_planet_to_colonize: the nearest planet that a colonizer can take, or a wormhole to go through instead.
 * Tag: 18:0x098a FUN_1088_098a, FAR CDECL (fleet: far pointer, wormhole: near pointer to a far pointer, or 0); AX = the planet id, 0xffff = none.
 * The states of the planets are noted once a turn (g_colonize_states_noted), by the careless kinds of computer player each time.
 * In the first 120 turns a fleet that is still at an own planet may get a wormhole; then the answer is 0xffff. */
DECOMP(18, 0x098a, nearest_planet_to_colonize, FAR_CDECL)
uint16_t nearest_planet_to_colonize(uint32_t fleet, uint16_t wormhole)
{
  enum { FRAME = 28, PLACE_AT = -26, WORMHOLE_TURNS = 120 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (ai_colonizes_anything(g_current_player)) note_colonize_states(fleet, PLANET_COLONIZE_FREE);
  else if (g_colonize_states_noted == 0) note_colonize_states(fleet, PLANET_COLONIZE_UNKNOWN);
  const struct Fleet *colonizer = FAR_AT(struct Fleet, fleet);
  BP_LOCAL(uint32_ua, PLACE_AT) = colonizer->xy;
  int32_t distance;
  uint16_t nearest = nearest_planet_in_state(colonizer->xy, PLANET_COLONIZE_FREE, &distance);
  g_colonize_states_noted = 1;
  if (wormhole != 0) {
    NEAR_AT(uint32_ua, wormhole) = 0;
    if (colonizer->planet_id != PLANET_NONE && g_current_turn < WORMHOLE_TURNS) {
      uint32_t planet = CALL(planet_by_id, colonizer->planet_id);
      if (planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player)
        NEAR_AT(uint32_ua, wormhole) = CALL(wormhole_worth_trying, bp_near(PLACE_AT), ARG32(distance));
    }
    if (NEAR_AT(uint32_ua, wormhole) != 0) nearest = PLANET_NONE;
  }
  FRAME_LEAVE();
  return nearest;
}

/* fleet_rating: how strong a fleet is: the sum of ships times ShipDesign.rating.
 * Tag: 18:0x0d7e FUN_1088_0d7e, FAR CDECL (fleet: far pointer), DX:AX = the sum; adding stops when it runs over into the sign. */
DECOMP(18, 0x0d7e, fleet_rating, FAR_CDECL)
int32_t fleet_rating(uint32_t fleet)
{
  const struct Fleet *f = FAR_AT(struct Fleet, fleet);
  int32_t total = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER && total >= 0; slot++) {
    int16_t ships = fleet_ships(f, slot);
    if (ships == 0) continue;
    total = add32(total, mul32(ships, (int32_t)FAR_AT(struct ShipDesign, player_ship_design(f->owner, slot))->rating));
  }
  return total;
}

/* nearest_unexplored_planet: the nearest planet that nobody has looked at yet, or now and then a wormhole.
 * Tag: 18:0x0dee FUN_1088_0dee, FAR CDECL (fleet: far pointer, wormhole: near pointer to a far pointer, or 0); AX = the planet id, 0xffff = none. */
DECOMP(18, 0x0dee, nearest_unexplored_planet, FAR_CDECL)
uint16_t nearest_unexplored_planet(uint32_t fleet, uint16_t wormhole)
{
  enum { FRAME = 28, PLACE_AT = -28, WORMHOLE_PERCENT = 5 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_colonize_states_noted == 0) CALL(nearest_planet_to_colonize, ARG32(fleet), 0);
  const struct Fleet *scout = FAR_AT(struct Fleet, fleet);
  BP_LOCAL(uint32_ua, PLACE_AT) = scout->xy;
  int32_t distance;
  uint16_t nearest = nearest_planet_in_state(scout->xy, PLANET_COLONIZE_UNKNOWN, &distance);
  if (wormhole != 0) {
    NEAR_AT(uint32_ua, wormhole) = 0;
    if (scout->planet_id != PLANET_NONE && CALLS(random_below, 100) < WORMHOLE_PERCENT)
      NEAR_AT(uint32_ua, wormhole) = CALL(wormhole_worth_trying, bp_near(PLACE_AT), ARG32(distance));
    if (NEAR_AT(uint32_ua, wormhole) != 0) nearest = PLANET_NONE;
  }
  FRAME_LEAVE();
  return nearest;
}

/* free_planet_in_reach: is there a planet near enough that the player does not own, so that a colony ship is worth building?
 * Tag: 18:0x5fe6 FUN_1088_5fe6, FAR CDECL (planet: far pointer); AX = 1 or 0.
 * Always in the first 60 turns. Later up to 250 light years; up to 300 one time in two, up to 350 one time in four. */
DECOMP(18, 0x5fe6, free_planet_in_reach, FAR_CDECL)
uint16_t free_planet_in_reach(uint32_t planet)
{
  enum { EARLY_TURNS = 60, FARTHEST = 10000000, NEAR_SQUARED = 250 * 250, MIDDLE_SQUARED = 300 * 300, FAR_SQUARED = 350 * 350 };
  FRAME_ENTER_REGS(18, 2);
  uint16_t answer = 1;
  if (g_current_turn >= EARLY_TURNS) {
    uint32_t place = planet_position(FAR_AT(struct Planet, planet)->id);
    int32_t nearest = FARTHEST;
    for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) {
      if (planet_info((uint16_t)id)->taken != 0) continue;
      int32_t distance = (int32_t)CALL(distance_squared, ARG32(planet_position((uint16_t)id)), ARG32(place));
      if (distance < nearest) nearest = distance;
    }
    if (nearest > FAR_SQUARED || (nearest > MIDDLE_SQUARED && CALL16(random_below, 2) != 0)) answer = 0;
    else if (nearest > NEAR_SQUARED) answer = CALL16(random_below, 2) == 0;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- minefields ----------------------------------------------------------------------------------------------------------------- */

/* square_minefield_counts: round the number of mines of every minefield to the square of a whole number, its radius.
 * Tag: 18:0x5e0e FUN_1088_5e0e, FAR CDECL (no arguments); x87; no result. */
DECOMP(18, 0x5e0e, square_minefield_counts, FAR_CDECL)
void square_minefield_counts(void)
{
  enum { DS_ROUNDING = 8272 /* a double that is added before the fraction is cut off */ };
  FRAME_ENTER_REGS(8, 1);
  double rounding;
  memcpy(&rounding, LINN(DS_ROUNDING), sizeof rounding);
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    struct MapObject *field = FAR_AT(struct MapObject, map_object_at(n));
    if (map_object_kind(field->owner_kind_bits) != MAPOBJ_KIND_MINEFIELD) continue;
    int32_t radius = fp80_to_i32_ftol(fp80_add(crt_sqrt_34_0d68(fp80_from_i32(field->mine_count)), fp80_from_f64(rounding)));
    field->mine_count = square32(radius);
  }
  FRAME_LEAVE();
}

/* fleet_in_minefield: is a fleet inside a minefield (a field's mine count is its radius squared)?
 * Tag: 18:0x123c FUN_1088_123c, FAR CDECL (fleet: far pointer, minefield: far pointer); AX = 1 or 0. */
DECOMP(18, 0x123c, fleet_in_minefield, FAR_CDECL)
uint16_t fleet_in_minefield(uint32_t fleet, uint32_t minefield)
{
  const struct MapObject *field = FAR_AT(struct MapObject, minefield);
  return field->mine_count > distance_squared_32(FAR_AT(struct Fleet, fleet)->xy, field->xy);
}

/* Is this map object a minefield of another player that is dangerous to cross (speed traps only stop a fleet)? */
static bool dangerous_minefield(const struct MapObject *object)
{
  return map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_MINEFIELD && map_object_owner(object->owner_kind_bits) != g_current_player &&
         object->mine_type != MINE_SPEED_TRAP;
}

enum { MINEFIELDS_NOT_LISTED = -1 };
/* set_warp_for_minefields: slow a fleet down when it is inside an enemy minefield, else give it the best warp for its trip.
 * Tag: 18:0x12ba FUN_1088_12ba, FAR CDECL (fleet: far pointer, limit: not used, count, fields: near list of far pointers); no result.
 * The list holds the dangerous minefields; count 0xffff means that there were too many, so all map objects are looked at. */
DECOMP(18, 0x12ba, set_warp_for_minefields, FAR_CDECL)
void set_warp_for_minefields(uint32_t fleet, uint16_t limit, int16_t count, uint16_t fields)
{
  (void)limit;
  FRAME_ENTER_REGS(10, 2);
  uint32_t inside = 0;
  if (count == MINEFIELDS_NOT_LISTED) {
    for (uint16_t n = 0; n < g_map_object_count && inside == 0; n++) {
      uint32_t at = map_object_at(n);
      if (dangerous_minefield(FAR_AT(struct MapObject, at)) && CALL16(fleet_in_minefield, ARG32(fleet), ARG32(at)) != 0) inside = at;
    }
  } else {
    for (int16_t n = 0; n < count && inside == 0; n++) {
      uint32_t at = NEAR_AT(uint32_ua, (uint16_t)(fields + (uint16_t)(n * 4)));
      if (CALL16(fleet_in_minefield, ARG32(fleet), ARG32(at)) != 0) inside = at;
    }
  }
  const struct Fleet *f = FAR_AT(struct Fleet, fleet);
  select_fleet(f);
  uint16_t warp;
  if (inside != 0) {
    switch (FAR_AT(struct MapObject, inside)->mine_type) {
    case MINE_HEAVY: warp = 6; break;
    case MINE_SPEED_TRAP: warp = CALLS(random_below, 10) < 7 ? 5 : 6; break;
    default: warp = CALLS(random_below, 10) < 4 ? 4 : 5; break;
    }
    if (primary_trait(g_current_player) == PRIMARY_TRAIT_SUPER_STEALTH) warp++;
  } else {
    warp = CALL16(waypoint_optimal_warp, ARG32(fleet), ARG32(f->waypoints + sizeof(struct ListHeader) + sizeof(struct Waypoint)));
  }
  if ((next_waypoint(f)->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT != warp) {
    struct Waypoint *next = selected_waypoint(1);
    next->flags = (uint16_t)((next->flags & ~WAYPOINT_WARP_MASK) | ((uint16_t)(warp << WAYPOINT_WARP_SHIFT) & WAYPOINT_WARP_MASK));
    (void)store_selected_fleet();
  }
  FRAME_LEAVE();
}

/* set_all_warps_for_minefields: do set_warp_for_minefields for every fleet of the player that is under way.
 * Tag: 18:0x2aa4 FUN_1088_2aa4, FAR CDECL (no arguments); no result.
 * The dangerous minefields are listed once; the list has room for 100. The limit it works out for each fleet is not used by
 * set_warp_for_minefields. */
DECOMP(18, 0x2aa4, set_all_warps_for_minefields, FAR_CDECL)
void set_all_warps_for_minefields(void)
{
  enum { FRAME = 412, FIELDS_AT = -412, FIELDS_MAX = 100, EARLY_TURNS = 5, LIMIT_EARLY = 16, LIMIT_FREIGHTER = 30, LIMIT_NONE = 0xffff };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t count = 0;
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    uint32_t at = map_object_at(n);
    if (!dangerous_minefield(FAR_AT(struct MapObject, at))) continue;
    if (count == FIELDS_MAX) {
      count = MINEFIELDS_NOT_LISTED;
      break;
    }
    BP_LOCAL(uint32_ua, (int16_t)(FIELDS_AT + count * 4)) = at;
    count++;
  }
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player || (int16_t)fleet->waypoint_count <= 1) continue;
    uint16_t limit = LIMIT_NONE;
    if (ai_kind(g_current_player) != PLAYER_AI_KIND_0 && g_current_turn < EARLY_TURNS) limit = LIMIT_EARLY;
    else if (CALL16(fleet_has_freighter, ARG32(at)) != 0) limit = LIMIT_FREIGHTER;
    CALL(set_warp_for_minefields, ARG32(at), limit, (uint16_t)count, bp_near(FIELDS_AT));
  }
  FRAME_LEAVE();
}

/* ---- attacks and scouts --------------------------------------------------------------------------------------------------------- */

/* The waypoint of an attack or a freight trip in the frame: warp 4, no task yet. */
static struct Waypoint *start_waypoint(int16_t at, uint16_t kind, uint16_t target_id, uint32_t place)
{
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, at);
  memset(waypoint, 0, sizeof *waypoint);
  waypoint->x = (uint16_t)place;
  waypoint->y = (uint16_t)(place >> 16);
  waypoint->target_id = target_id;
  waypoint->flags = (uint16_t)(kind | WAYPOINT_TASK_NOT_DONE | FLEET_WARP << WAYPOINT_WARP_SHIFT);
  return waypoint;
}
/* Is this fleet (one with a second waypoint) on its way to that target? */
static bool heads_for_target(const struct Fleet *fleet, uint16_t kind, uint16_t target_id)
{
  return heads_for(fleet, kind) && next_waypoint(fleet)->target_id == target_id;
}
/* The ships of all designs of a fleet, and of the other fleets of a chain that head for one enemy fleet. */
static int16_t ships_in_fleet(const struct Fleet *fleet)
{
  uint16_t ships = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) ships = (uint16_t)(ships + fleet->ship_count[slot]);
  return (int16_t)ships;
}
static int16_t ships_already_after(uint32_t own_fleets, uint32_t except, uint16_t enemy_id)
{
  uint16_t ships = 0;
  for (uint32_t at = own_fleets; at != 0; at = FAR_AT(struct Fleet, at)->next) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (at != except && heads_for_target(fleet, WAYPOINT_TARGET_FLEET, enemy_id)) ships = (uint16_t)(ships + (uint16_t)ships_in_fleet(fleet));
  }
  return (int16_t)ships;
}
enum { ATTACK_RANGE_SQUARED = 180 * 180, TANK = 1, NO_ORDER = 0xffff };
/* The enemy fleet to attack: the nearest one, but one that other fleets are after is passed over one time in three, and one that far more
 * than `ships` ships are after one time in fifteen. */
static uint32_t choose_enemy_fleet(uint32_t fleet, uint32_t own_fleets, uint32_t enemies, bool spare_computers, int16_t ships, int32_t *distance)
{
  const struct Fleet *attacker = FAR_AT(struct Fleet, fleet);
  uint32_t chosen = 0;
  *distance = NO_DISTANCE_YET;
  for (uint32_t at = enemies; at != 0; at = FAR_AT(struct Fleet, at)->next) {
    const struct Fleet *enemy = FAR_AT(struct Fleet, at);
    if (spare_computers && (player_row(enemy->owner)->status_flags & PLAYER_STATUS_COMPUTER) != 0) continue;
    int16_t others = ships_already_after(own_fleets, fleet, enemy->id);
    if (others > 0 && CALL16(random_below, 3) == 0) continue;
    if ((int16_t)(uint16_t)(others * 5) > ships && CALL16(random_below, 15) == 0) continue;
    int32_t squared = distance_squared_32(enemy->xy, attacker->xy);
    if (squared >= *distance) continue;
    *distance = squared;
    chosen = at;
  }
  return chosen;
}
/* Is another fleet of the chain on its way to this planet? */
static bool planet_has_visitor(uint32_t own_fleets, uint32_t except, uint16_t planet_id)
{
  for (uint32_t at = own_fleets; at != 0; at = FAR_AT(struct Fleet, at)->next)
    if (at != except && heads_for_target(FAR_AT(struct Fleet, at), WAYPOINT_TARGET_PLANET, planet_id)) return true;
  return false;
}
/* The known planet nearest to an enemy fleet that no other fleet of the chain heads for. */
static uint16_t planet_near_enemy(uint32_t fleet, uint32_t own_fleets, uint32_t enemy)
{
  uint32_t place = FAR_AT(struct Fleet, enemy)->xy;
  uint16_t goal = PLANET_NONE;
  int32_t best = NO_DISTANCE_YET;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint16_t id = FAR_AT(struct Planet, known_planet_at(n))->id;
    int32_t squared = distance_squared_32(planet_position(id), place);
    if (squared >= best || planet_has_visitor(own_fleets, fleet, id)) continue;
    best = squared;
    goal = id;
  }
  return goal;
}

/* The foreign planet nearest to a place, or PLANET_NONE. *distance: the square of its distance; before the call: how near it must be. */
static uint16_t nearest_foreign_planet(uint32_t place, int32_t *distance)
{
  uint16_t nearest = PLANET_NONE;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, known_planet_at(n));
    if (planet->owner == OWNER_NONE || planet->owner == g_current_player) continue;
    int32_t squared = distance_squared_32(planet_position(planet->id), place);
    if (squared >= *distance) continue;
    *distance = squared;
    nearest = planet->id;
  }
  return nearest;
}
/* The planet nearest to a place that no fleet is bound for, or PLANET_NONE. */
static uint16_t nearest_unvisited_planet(uint32_t place)
{
  uint16_t nearest = PLANET_NONE;
  int32_t distance = NO_DISTANCE_YET;
  for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) {
    if (planet_info((uint16_t)id)->fleet_bound != 0) continue;
    int32_t squared = distance_squared_32(planet_position((uint16_t)id), place);
    if (squared >= distance) continue;
    distance = squared;
    nearest = (uint16_t)id;
  }
  return nearest;
}
/* The planet from which a warfleet can go on: near the enemy, or else a foreign one, one without a visitor, or any. */
static uint16_t planet_to_wait_at(uint32_t fleet, uint32_t own_fleets, uint32_t enemy)
{
  const struct Fleet *attacker = FAR_AT(struct Fleet, fleet);
  uint16_t goal = enemy == 0 ? PLANET_NONE : planet_near_enemy(fleet, own_fleets, enemy);
  if (goal == PLANET_NONE || goal == attacker->planet_id) {
    int32_t distance = NO_DISTANCE_YET;
    goal = nearest_foreign_planet(attacker->xy, &distance);
  }
  if (goal == PLANET_NONE || goal == attacker->planet_id) goal = nearest_unvisited_planet(attacker->xy);
  return goal == PLANET_NONE ? CALL16(random_below, g_planet_count_in_game) : goal;
}
/* Send a fleet whose tank is less than half full to a starbase; false when it has enough fuel or there is no starbase for it. */
static bool refuels_first(uint32_t fleet)
{
  push32(2); /* the divisor waits on the stack; send_fleet_to_refuel leaves some of these bytes in its waypoint */
  int32_t tank = (int32_t)CALL(fleet_capacity, ARG32(fleet), TANK);
  drop_words(2);
  return idiv32(tank, 2) > (int32_t)FAR_AT(struct Fleet, fleet)->fuel && CALL16(send_fleet_to_refuel, ARG32(fleet), 0) != 0;
}

/* order_attack: send a warfleet to an enemy fleet nearby, else to a planet from which it can go on.
 * Tag: 18:0x1434 FUN_1088_1434, FAR CDECL (fleet: far pointer, own fleets: first of a chain, enemy fleets: first of a chain, spare computers);
 * AX = 0xffff when no order was stored or the fleet keeps the planet it heads for, else 0.
 * An enemy nearer than 180 light years is attacked directly. Farther away the fleet first refuels when its tank is less than half
 * full, then goes to the known planet nearest to the enemy that no other fleet heads for. Without an enemy it goes to the nearest foreign
 * planet, then to the nearest planet that no fleet is bound for, and at last to a random one. With `spare_computers` fleets of
 * computer players are left alone unless there is nothing else. */
DECOMP(18, 0x1434, order_attack, FAR_CDECL)
uint16_t order_attack(uint32_t fleet, uint32_t own_fleets, uint32_t enemies, uint16_t spare_computers)
{
  enum { FRAME = 66, WAYPOINT_AT = -50 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *attacker = FAR_AT(struct Fleet, fleet);
  int32_t distance;
  uint32_t enemy = choose_enemy_fleet(fleet, own_fleets, enemies, spare_computers != 0, ships_in_fleet(attacker), &distance);
  if (distance < ATTACK_RANGE_SQUARED) {
    const struct Fleet *target = FAR_AT(struct Fleet, enemy);
    start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_FLEET, target->id, target->xy);
  } else if (enemy == 0 && spare_computers != 0) {
    uint16_t answer = CALL16(order_attack, ARG32(fleet), ARG32(own_fleets), ARG32(enemies), 0);
    FRAME_LEAVE();
    return answer;
  } else if (enemy != 0 && refuels_first(fleet)) {
    FRAME_LEAVE();
    return 0;
  } else {
    uint16_t goal = planet_to_wait_at(fleet, own_fleets, enemy);
    if (heads_for(attacker, WAYPOINT_TARGET_PLANET)) {
      FRAME_LEAVE();
      return NO_ORDER;
    }
    start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_PLANET, goal, planet_position(goal));
  }
  uint16_t stored = CALL16(set_fleet_destination, ARG32(fleet), bp_near(WAYPOINT_AT), 0);
  FRAME_LEAVE();
  return stored == 0 ? NO_ORDER : 0;
}

/* Where a scout goes when all planets are explored: the planet most worth an attack, seen from the home planet, or any. */
static uint16_t planet_to_watch(void)
{
  uint16_t home = player_row(g_current_player)->home_planet_id;
  uint32_t best = 0;
  if (home != PLANET_NONE) {
    uint32_t from = CALL(planet_by_id, home);
    best = CALL(best_planet_by, ARG32(from), ARG32(FN_cb_score_planet_by_distance));
  }
  return best != 0 ? FAR_AT(struct Planet, best)->id : CALL16(random_below, g_planet_count_in_game);
}

/* order_scout: send a scout to explore, or an armed one to an enemy fleet nearby.
 * Tag: 18:0x3c64 FUN_1088_3c64, FAR CDECL (fleet: far pointer, own fleets: first of a chain, enemy fleets: first of a chain, spare computers, wormhole:
 * near pointer to a far pointer, or 0); AX = 0xffff when no order was stored or the fleet keeps the planet it heads for, else 0.
 * An armed fleet does what order_attack does for the nearest enemy. All others go to the nearest unexplored planet or a wormhole. */
DECOMP(18, 0x3c64, order_scout, FAR_CDECL)
uint16_t order_scout(uint32_t fleet, uint32_t own_fleets, uint32_t enemies, uint16_t spare_computers, uint16_t wormhole)
{
  enum { FRAME = 54, WAYPOINT_AT = -46, WAYPOINT_END = -28, SAVED_DI_AT = -76 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *scout = FAR_AT(struct Fleet, fleet);
  uint16_t goal = PLANET_NONE;
  struct Waypoint *waypoint = NULL;
  if (CALL16(fleet_has_weapons, ARG32(fleet)) != 0) {
    /* the DI that fleet_has_weapons saved below this frame: send_fleet_to_refuel leaves it in its waypoint */
    BP_LOCAL(uint16_ua, SAVED_DI_AT) = bp_near(WAYPOINT_END);
    int32_t distance;
    uint32_t enemy = choose_enemy_fleet(fleet, own_fleets, enemies, spare_computers != 0, INT16_MAX, &distance); /* it does not count ships */
    if (distance < ATTACK_RANGE_SQUARED) {
      const struct Fleet *target = FAR_AT(struct Fleet, enemy);
      waypoint = start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_FLEET, target->id, target->xy);
    } else if (enemy == 0 && spare_computers != 0) {
      uint16_t answer = CALL16(order_scout, ARG32(fleet), ARG32(own_fleets), ARG32(enemies), 0, wormhole);
      FRAME_LEAVE();
      return answer;
    } else if (enemy != 0) {
      if (refuels_first(fleet)) {
        FRAME_LEAVE();
        return 0;
      }
      goal = planet_near_enemy(fleet, own_fleets, enemy);
      if (goal == scout->planet_id) goal = PLANET_NONE;
    }
  }
  if (waypoint == NULL && goal == PLANET_NONE) {
    goal = CALL16(nearest_unexplored_planet, ARG32(fleet), wormhole);
    uint32_t hole = wormhole == 0 ? 0 : NEAR_AT(uint32_ua, wormhole);
    if (hole != 0) {
      const struct MapObject *object = FAR_AT(struct MapObject, hole);
      waypoint = start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_MAP_OBJECT, object->id_kind, object->xy);
    } else if (goal == PLANET_NONE) {
      goal = planet_to_watch();
    }
  }
  if (waypoint == NULL) {
    waypoint = start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_PLANET, goal, planet_position(goal));
    if (heads_for(scout, WAYPOINT_TARGET_PLANET)) {
      FRAME_LEAVE();
      return NO_ORDER;
    }
    planet_info(goal)->colonize_state = PLANET_COLONIZE_BOUND;
  }
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_WARP_MASK) | best_warp_bits(fleet));
  uint16_t stored = CALL16(set_fleet_destination, ARG32(fleet), bp_near(WAYPOINT_AT), 0);
  FRAME_LEAVE();
  return stored == 0 ? NO_ORDER : 0;
}

/* Has a fleet a ship with one of these designs? (Any number but 0 counts.) */
static bool has_design_between(const struct Fleet *fleet, int16_t first, int16_t last)
{
  for (int16_t slot = first; slot <= last; slot++)
    if (fleet_ships(fleet, (uint16_t)slot) != 0) return true;
  return false;
}

/* follow_nearest_fleet: send a fleet after the nearest fleet of the same player with one of these designs, so that they gather.
 * Tag: 18:0x5e82 FUN_1088_5e82, FAR CDECL (fleet: far pointer, first design, last design, near limit: dword, far limit: dword); AX = 1 when it got the order.
 * Up to the near limit it always goes, up to the far limit one time in two. Only fleets before this one in the table count, so that two do not follow
 * each other. Fields of the waypoint that are not set here keep what the stack held, as in the original. */
DECOMP(18, 0x5e82, follow_nearest_fleet, FAR_CDECL)
uint16_t follow_nearest_fleet(uint32_t fleet, int16_t first, int16_t last, int32_t near_limit, int32_t far_limit)
{
  enum { FRAME = 38, WAYPOINT_AT = -38, FARTHEST = 9999999, WARP = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *nearest = NULL;
  int32_t distance = FARTHEST;
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *other = FAR_AT(struct Fleet, at);
    if (other->owner != g_current_player) continue;
    if (at == fleet) break;
    if (!has_design_between(other, first, last)) continue;
    int32_t squared = (int32_t)CALL(distance_squared, ARG32(FAR_AT(struct Fleet, fleet)->xy), ARG32(other->xy));
    if (squared >= distance) continue;
    distance = squared;
    nearest = other;
  }
  bool follows = nearest != NULL && (square32(near_limit) >= distance || (square32(far_limit) >= distance && CALL16(random_below, 2) != 0));
  if (follows) {
    CALL(clear_fleet_task, ARG32(fleet), 1);
    struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, WAYPOINT_AT);
    set_target(waypoint, WAYPOINT_TARGET_FLEET, nearest->id, nearest->xy);
    set_task_and_warp(waypoint, WAYPOINT_TASK_NONE, WARP);
    CALL(set_fleet_destination, ARG32(fleet), bp_near(WAYPOINT_AT), 0);
  }
  FRAME_LEAVE();
  return follows;
}

/* ---- freighters ----------------------------------------------------------------------------------------------------------------- */

/* How the freight functions weigh the three minerals: all count in full, one is scarce (the others count half), or only that one counts. */
enum { FREIGHT_ALL = 0, FREIGHT_PREFER_SCARCE = 1, FREIGHT_ONLY_SCARCE = 2, FREIGHT_MIN_AMOUNT = 10 };
/* What part of the hold (0 to 100 percent) an amount fills, given the percentage already in use. The trap of a zero capacity stays. */
static int16_t hold_percent(int32_t amount, int32_t capacity, int16_t used_percent)
{
  int16_t percent = (int16_t)idiv32(mul32(amount, 100), capacity), room = (int16_t)(100 - used_percent);
  return percent > room ? room : percent;
}
/* The worth of a trip: 100 times the percentage (a 16-bit product) for each turn it takes. */
static int32_t trip_score(int16_t percent, int32_t turns) { return idiv32((int16_t)(uint16_t)(percent * 100), turns); }

/* collect_salvage: pick up salvage where a freighter is, and look for salvage nearby that is worth more than its best trip so far.
 * Tag: 18:0x23da FUN_1088_23da, FAR CDECL (fleet: far pointer, FREIGHT_* mode, scarce mineral, percent of the hold in use, capacity: dword,
 * best score: dword, found: near pointer to a far pointer, found id: near pointer); x87; AX = 1 when something was picked up.
 * Salvage is a mineral packet that does not move. Only its distance to the east and north is limited (200 light years): the original
 * takes the greater of the two differences without dropping their signs. */
DECOMP(18, 0x23da, collect_salvage, FAR_CDECL)
uint16_t collect_salvage(uint32_t fleet, uint16_t mode, uint16_t scarce, int16_t used_percent, int32_t capacity, int32_t best_score, uint16_t found,
                         uint16_t found_id)
{
  enum { SALVAGE_RANGE = 200 };
  FRAME_ENTER_REGS(68, 2);
  const struct Fleet *freighter = FAR_AT(struct Fleet, fleet);
  uint32_t place = freighter->xy;
  uint16_t picked_up = 0;
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    uint32_t at = map_object_at(n);
    const struct MapObject *salvage = FAR_AT(struct MapObject, at);
    if (map_object_kind(salvage->owner_kind_bits) != MAPOBJ_KIND_PACKET || (salvage->packet_target >> 8 & MAPOBJ_PACKET_WARP_MASK) != 0) continue;
    int16_t dx = diff16((uint16_t)place, salvage->x), dy = diff16((uint16_t)(place >> 16), salvage->y);
    if (dx == 0 && dy == 0) {
      if (mode != FREIGHT_ALL && salvage->minerals[scarce] != 0)
        CALL(move_cargo, OBJECT_MAP_OBJECT, salvage->id_kind, OBJECT_FLEET, freighter->id, scarce, (uint16_t)salvage->minerals[scarce]);
      for (uint16_t mineral = 0; mineral < MINERAL_COUNT && mode != FREIGHT_ONLY_SCARCE; mineral++)
        if (salvage->minerals[mineral] != 0)
          CALL(move_cargo, OBJECT_MAP_OBJECT, salvage->id_kind, OBJECT_FLEET, freighter->id, mineral, (uint16_t)salvage->minerals[mineral]);
      picked_up = 1;
      selected_fleet_io(freighter->id);
      continue;
    }
    if ((dx > dy ? dx : dy) > SALVAGE_RANGE) continue;
    int32_t amount = 0;
    if (mode == FREIGHT_ONLY_SCARCE) amount = salvage->minerals[scarce];
    else
      for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++)
        amount += mode == FREIGHT_ALL || mineral == scarce ? salvage->minerals[mineral] : salvage->minerals[mineral] >> 1;
    if (amount < FREIGHT_MIN_AMOUNT) continue;
    int16_t percent = hold_percent(amount, capacity, used_percent);
    int32_t score = trip_score(percent, at_least_one(turns_at_warp_5(place, salvage->xy)));
    if (score <= best_score) continue;
    best_score = score;
    NEAR_AT(uint32_ua, found) = at;
    NEAR_AT(uint16_ua, found_id) = salvage->id_kind;
  }
  FRAME_LEAVE();
  return picked_up;
}

/* The mineral the home planet has least of, and how badly it is needed: FREIGHT_* by comparing it with the lowest one before it (none: 1000000000). */
static uint16_t scarce_mineral(const struct Planet *home, uint16_t *mode)
{
  int32_t lowest = 1000000000, second = 1000000000;
  uint16_t scarce = 0;
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
    int32_t amount = (int32_t)home->surface_cargo[mineral];
    if (amount >= lowest) continue;
    second = lowest;
    lowest = amount;
    scarce = mineral;
  }
  *mode = (uint16_t)((second >> 1 > lowest) + (second >> 2 > lowest));
  return scarce;
}
/* Note in PlanetInfo.freighter_bound which planets a fleet with the same first design is already on its way to (the home planet excepted). */
static void note_freighters_on_the_way(uint32_t fleet, uint16_t home_id)
{
  const struct Fleet *freighter = FAR_AT(struct Fleet, fleet);
  for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) planet_info((uint16_t)id)->freighter_bound = 0;
  uint16_t design = 0;
  while (design < SHIP_DESIGNS_PER_PLAYER && fleet_ships(freighter, design) <= 0) design++;
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *other = FAR_AT(struct Fleet, at);
    if (other->owner != g_current_player || at == fleet || !heads_for(other, WAYPOINT_TARGET_PLANET)) continue;
    /* a fleet without ships has design 16 here: the original then looks at the word behind the counts */
    if (*(const uint16_ua *)((const uint8_t *)other + offsetof(struct Fleet, ship_count) + 2 * design) == 0) continue;
    uint16_t target = next_waypoint(other)->target_id;
    if (target != home_id) planet_info(target)->freighter_bound = 1;
  }
}
/* Does an own planet build a starbase (class 2, design 16 and up) first? */
static bool builds_starbase(const struct Planet *planet)
{
  if (planet->queue == 0) return false;
  uint32_t first = PROD_QUEUE_ENTRY(planet->queue, 0);
  return prod_entry_class(first) == PROD_CLASS_STARBASE && prod_entry_item(first) >= STARBASE_DESIGN_BASE;
}

struct Freighter { const struct Fleet *fleet; uint32_t home; uint16_t mode, scarce; int16_t used_percent; int32_t capacity, room; };
/* The worth of sending the freighter to one planet; 0 = do not go there. */
static int32_t planet_trip_score(const struct Freighter *f, uint32_t at)
{
  enum {
    INFO_VALUE_MASK = 0x7f, INFO_SET = 0x80, TRIP_FIRST = 25000, COLONISTS_PERCENT = 65, FREE_PLANET_WEIGHT = 500, HOLD_WEIGHT = 20, LITTLE_USED = 35, FULL = 100,
    MANY_COLONISTS = 1100, ENOUGH_COLONISTS = 300, MANY_DEFENDERS = 62, FEW_DEFENDERS = 15 /* hundreds of people; the defenders as Planet.population_estimate has them */
  };
  const struct Planet *planet = FAR_AT(struct Planet, at), *home = FAR_AT(struct Planet, f->home);
  const struct PlanetInfo *info = planet_info(planet->id);
  bool at_home = f->fleet->planet_id == home->id;
  uint32_t from = f->fleet->xy, to = planet_position(planet->id);
  if (planet->owner == OWNER_NONE && (info->unowned_worth & INFO_SET) != 0)
    return idiv32((int16_t)(uint16_t)((info->unowned_worth & INFO_VALUE_MASK) * FREE_PLANET_WEIGHT), at_least_one(turns_at_warp_5(from, to)));
  if (planet->owner != g_current_player) {
    if (ai_kind(g_current_player) == PLAYER_AI_KIND_0 && at_home) {
      /* an invasion: enough colonists at home for the few that live there */
      int32_t colonists = colonists_of(home);
      uint16_t defenders = planet->population_estimate & POPULATION_ESTIMATE_MASK;
      if ((colonists > MANY_COLONISTS && defenders < MANY_DEFENDERS) || (colonists > ENOUGH_COLONISTS && defenders < FEW_DEFENDERS))
        return trip_score(COLONISTS_PERCENT, at_least_one(turns_at_warp_5(from, to)));
    }
    if (info->foreign_worth == 0 || (info->foreign_worth & INFO_SET) != 0 || !at_home) return 0;
  }
  if (at == f->home) {
    if (f->used_percent < LITTLE_USED) return 0;
    if (f->used_percent == FULL) return TRIP_FIRST;
    int32_t turns = turns_at_warp_5(from, to);
    return turns == 0 ? 0 : idiv32((int16_t)(uint16_t)(f->used_percent * HOLD_WEIGHT), turns);
  }
  if (has_starbase(planet) || builds_starbase(planet)) return 0;
  if (info->own_worth != 0 && (info->own_worth & INFO_SET) == 0 && at_home) return TRIP_FIRST;
  int32_t amount = 0;
  if (f->mode == FREIGHT_ONLY_SCARCE) amount = (int32_t)planet->surface_cargo[f->scarce];
  else
    for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
      int32_t there = (int32_t)planet->surface_cargo[mineral];
      amount = add32(amount, f->mode == FREIGHT_ALL || mineral == f->scarce ? there : there >> 1);
    }
  if (amount < FREIGHT_MIN_AMOUNT) return 0;
  return trip_score(hold_percent(amount, f->capacity, f->used_percent), at_least_one(turns_at_warp_5(from, to)));
}

/* What part of the home planet's colonists a freighter takes along to another own planet: 0 = none. */
static int32_t colonists_for_own_planet(int32_t at_home, int32_t there)
{
  if (there >= 1000 || idiv32(mul32(there, 3), 2) >= at_home || at_home <= 500) return 0;
  int32_t percent = at_home > 2000 ? 10 : at_home > 1500 ? 8 : at_home > 1000 ? 5 : idiv32(at_home - 400, 100);
  return idiv32(mul32(at_home, percent), 100);
}
static void set_cargo_order(struct Waypoint *waypoint, uint16_t cargo, uint16_t order)
{
  waypoint->cargo_orders[cargo] = (uint16_t)((waypoint->cargo_orders[cargo] & ORDER_AMOUNT_MASK) | order << ORDER_TYPE_SHIFT);
}
/* Load colonists at the home planet for the trip and order them to be unloaded at the end of it. */
static void take_colonists(uint32_t fleet, uint32_t home, uint32_t target, struct Waypoint *waypoint)
{
  enum { COLONIST_LOAD_MAX = 1000, FOREIGN_LOAD_BIG = 300, FOREIGN_LOAD_SMALL = 100 };
  const struct Fleet *freighter = FAR_AT(struct Fleet, fleet);
  const struct Planet *from = FAR_AT(struct Planet, home), *to = target == 0 ? NULL : FAR_AT(struct Planet, target);
  int32_t at_home = colonists_of(from);
  bool leaving_home = freighter->planet_id == from->id, inhabited = to != NULL && to->owner != OWNER_NONE;
  int32_t there = inhabited ? colonists_of(to) : 0;
  uint16_t kind = ai_kind(g_current_player);
  if (kind == PLAYER_AI_KIND_1) {
    if (leaving_home) {
      select_fleet(freighter);
      if (at_home > 1200 && inhabited && there < at_home)
        CALL(move_cargo, OBJECT_PLANET, freighter->planet_id, OBJECT_FLEET, freighter->id, CARGO_COLONISTS, COLONIST_LOAD_MAX);
      selected_fleet_io(freighter->id);
    }
    if (inhabited && target != home) set_cargo_order(waypoint, CARGO_COLONISTS, ORDER_UNLOAD_ALL);
    return;
  }
  if (kind != PLAYER_AI_KIND_0 || !leaving_home || !inhabited) return;
  int32_t load;
  if (to->owner != g_current_player) {
    select_fleet(freighter);
    load = colonists_of(from) > 900 ? FOREIGN_LOAD_BIG : FOREIGN_LOAD_SMALL;
  } else {
    load = colonists_for_own_planet(at_home, there);
    if (load == 0) return;
    select_fleet(freighter);
  }
  CALL(move_cargo, OBJECT_PLANET, freighter->planet_id, OBJECT_FLEET, freighter->id, CARGO_COLONISTS, (uint16_t)load);
  selected_fleet_io(freighter->id);
  set_cargo_order(waypoint, CARGO_COLONISTS, ORDER_UNLOAD_ALL);
}

/* What a freighter does with the minerals at the end of its trip. source: the planet it flies to, NULL = salvage.
 * At home it unloads all. Elsewhere it loads all, but when a mineral is scarce: only that one if the planet has enough of it to fill the hold, otherwise it
 * fills two thirds of the hold with it and leaves a third for each of the others. */
static void set_mineral_orders(struct Waypoint *waypoint, const struct Freighter *f, const struct Planet *source)
{
  enum { SCARCE_PERCENT = 66, OTHER_PERCENT = 33 };
  bool going_home = source != NULL && source->id == FAR_AT(struct Planet, f->home)->id;
  bool chooses = source != NULL && !going_home && f->mode != FREIGHT_ALL;
  bool only_scarce = chooses && (f->mode == FREIGHT_ONLY_SCARCE || (int32_t)source->surface_cargo[f->scarce] >= f->room);
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
    bool scarce = mineral == f->scarce;
    if (going_home) set_cargo_order(waypoint, mineral, ORDER_UNLOAD_ALL);
    else if (only_scarce) set_cargo_order(waypoint, mineral, scarce ? ORDER_LOAD_ALL : ORDER_NONE);
    else if (chooses && source->owner != OWNER_NONE)
      waypoint->cargo_orders[mineral] = (uint16_t)(ORDER_FILL_TO_PERCENT << ORDER_TYPE_SHIFT | (scarce ? SCARCE_PERCENT : OTHER_PERCENT));
    else set_cargo_order(waypoint, mineral, ORDER_LOAD_ALL);
  }
}
/* The planet with the best score that no other freighter is bound for, 0 = none; *best gets the score. */
static uint32_t best_planet_for_freight(const struct Freighter *f, int32_t *best)
{
  uint32_t target = 0;
  *best = 0;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    uint16_t id = FAR_AT(struct Planet, at)->id;
    if (id == f->fleet->planet_id || planet_info(id)->freighter_bound != 0) continue;
    int32_t score = planet_trip_score(f, at);
    if (score <= *best) continue;
    *best = score;
    target = at;
  }
  return target;
}

/* order_freighter: send a freighter to the planet (or salvage) whose minerals are worth most per turn of travel, or back home.
 * Tag: 18:0x19c4 FUN_1088_19c4, FAR CDECL (fleet: far pointer, home: far pointer to the planet that needs the minerals); x87; AX = the id of the
 * target, 0xffff when the fleet has no hold, nothing is worth a trip or the order was not stored.
 * A trip scores 100 times the percentage of the hold it fills for each turn at warp 5. Computer players of kind 0 and 1 also take
 * colonists along from the home planet: to weak foreign planets as an invasion, and to own planets that have few. */
DECOMP(18, 0x19c4, order_freighter, FAR_CDECL)
uint16_t order_freighter(uint32_t fleet, uint32_t home)
{
  enum { FRAME = 132, WAYPOINT_AT = -70, SALVAGE_AT = -52, TARGET_ID_AT = -36, CARGO_HOLD = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t home_id = FAR_AT(struct Planet, home)->id;
  struct Freighter f = {.fleet = FAR_AT(struct Fleet, fleet), .home = home};
  f.scarce = scarce_mineral(FAR_AT(struct Planet, home), &f.mode);
  note_freighters_on_the_way(fleet, home_id);
  f.capacity = (int32_t)CALL(fleet_capacity, ARG32(fleet), CARGO_HOLD);
  f.room = (int32_t)CALL(fleet_cargo_room, ARG32(fleet));
  if (f.capacity <= 0) {
    FRAME_LEAVE();
    return PLANET_NONE;
  }
  f.used_percent = (int16_t)(uint16_t)(idiv32(mul32(f.room, -100), f.capacity) + 100);

  int32_t best;
  uint32_t target = best_planet_for_freight(&f, &best);
  uint16_ua *target_id = &BP_LOCAL(uint16_ua, TARGET_ID_AT);
  *target_id = target == 0 ? PLANET_NONE : FAR_AT(struct Planet, target)->id;
  uint32_ua *salvage = &BP_LOCAL(uint32_ua, SALVAGE_AT);
  *salvage = 0;
  if (CALL16(collect_salvage, ARG32(fleet), f.mode, f.scarce, (uint16_t)f.used_percent, ARG32(f.capacity), ARG32(best), bp_near(SALVAGE_AT),
             bp_near(TARGET_ID_AT)) != 0 &&
      CALL(fleet_cargo_room, ARG32(fleet)) == 0) {
    *salvage = 0; /* the salvage here has filled the hold */
    target = home;
    *target_id = home_id;
  }
  if (*target_id == PLANET_NONE) {
    FRAME_LEAVE();
    return PLANET_NONE;
  }

  struct Waypoint *waypoint;
  if (*salvage != 0) {
    waypoint = start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_MAP_OBJECT, *target_id, FAR_AT(struct MapObject, *salvage)->xy);
    waypoint->flags &= (uint16_t)~WAYPOINT_TASK_NOT_DONE;
    target = 0;
  } else {
    waypoint = start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_PLANET, *target_id, planet_position(*target_id));
    waypoint->flags |= WAYPOINT_TASK_TRANSPORT;
  }
  set_mineral_orders(waypoint, &f, target == 0 ? NULL : FAR_AT(struct Planet, target));
  take_colonists(fleet, home, target, waypoint);
  uint16_t stored = CALL16(set_fleet_destination, ARG32(fleet), bp_near(WAYPOINT_AT), 0);
  uint16_t going_to = stored == 0 ? PLANET_NONE : *target_id;
  FRAME_LEAVE();
  return going_to;
}

/* ---- what a fleet is and what a planet has; searching, splitting, merging and sending fleets ----------------------------------------------------- */

enum {
  DESIGN_CARGO_CAPACITY = 2, /* design_capacity: which capacity */
  BIG_HOLD = 500,
  FAR_AWAY = 10000000 /* more than any square of a distance */
};
static bool hull_is_freighter(uint16_t hull) { return hull <= HULL_SUPER_FREIGHTER || (hull >= HULL_PRIVATEER && hull <= HULL_GALLEON); }
/* The capacity for cargo of one of the player's own designs, and its battle rating. */
static int16_t own_design_hold(uint16_t slot)
{
  return CALLS(design_capacity, ARG32(ds_far((uint16_t)(DS_DEFAULT_SHIP_DESIGNS + slot * sizeof(struct ShipDesign)))), DESIGN_CARGO_CAPACITY);
}
static int32_t own_design_rating(uint16_t slot) { return (int32_t)FAR_AT(struct ShipDesign, player_ship_design(g_current_player, slot))->rating; }

/* fleet_has_warship: does a fleet have a ship for battle: a destroyer to dreadnought, or an armed nubian or meta morph without a big hold?
 * Tag: 18:0x2db2 FUN_1088_2db2, FAR CDECL (fleet: far pointer); AX = 1 or 0. A frigate decides at once: armed 1, unarmed 0. */
DECOMP(18, 0x2db2, fleet_has_warship, FAR_CDECL)
uint16_t fleet_has_warship(uint32_t fleet)
{
  FRAME_ENTER_REGS(4, 2);
  uint16_t answer = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    if (fleet_ships(FAR_AT(struct Fleet, fleet), slot) <= 0) continue;
    int16_t hull = (int16_t)own_ship_design(slot)->hull;
    if (hull == HULL_FRIGATE) {
      answer = own_design_rating(slot) > 0;
      break;
    }
    if ((hull > HULL_FRIGATE && hull <= HULL_DREADNOUGHT) ||
        ((hull == HULL_META_MORPH || hull == HULL_NUBIAN) && own_design_hold(slot) < BIG_HOLD && own_design_rating(slot) > 0)) {
      answer = 1;
      break;
    }
  }
  FRAME_LEAVE();
  return answer;
}

/* fleet_has_scout_or_warship: does a fleet have a ship with one of the hulls scout to dreadnought?
 * Tag: 18:0x2e4e FUN_1088_2e4e, FAR CDECL (fleet: far pointer); AX = 1 or 0. */
DECOMP(18, 0x2e4e, fleet_has_scout_or_warship, FAR_CDECL)
uint16_t fleet_has_scout_or_warship(uint32_t fleet)
{
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    int16_t hull = (int16_t)own_ship_design(slot)->hull;
    if (fleet_ships(FAR_AT(struct Fleet, fleet), slot) > 0 && hull >= HULL_SCOUT && hull <= HULL_DREADNOUGHT) return 1;
  }
  return 0;
}

/* fleet_has_freighter: does a fleet have a freighter, a privateer to galleon, or an armed meta morph with a big hold?
 * Tag: 18:0x2e90 FUN_1088_2e90, FAR CDECL (fleet: far pointer); AX = 1 or 0. */
DECOMP(18, 0x2e90, fleet_has_freighter, FAR_CDECL)
uint16_t fleet_has_freighter(uint32_t fleet)
{
  FRAME_ENTER_REGS(6, 2);
  uint16_t answer = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER && answer == 0; slot++) {
    if (fleet_ships(FAR_AT(struct Fleet, fleet), slot) <= 0) continue;
    uint16_t hull = own_ship_design(slot)->hull;
    answer = hull_is_freighter(hull) || (hull == HULL_META_MORPH && own_design_hold(slot) >= BIG_HOLD && own_design_rating(slot) > 0);
  }
  FRAME_LEAVE();
  return answer;
}
static void add_hub(uint16_t planet_id)
{
  struct FreightHubList *list = freight_hubs();
  struct FreightHub *hub = &list->hubs[list->count];
  hub->planet_id = planet_id;
  hub->fleet_count = 0;
  list->count++;
}
enum { HUBS_MAX = 64, HUB_FLEETS_MAX = 8 };
/* Is a planet without a starbase a good hub: colonists, minerals in the ground and on the surface, 20 mines and 20 factories? */
static bool planet_makes_a_hub(const struct Planet *planet)
{
  enum { HUB_COLONISTS = 80, HUB_WORTH = 7000, HUB_BUILDINGS = 20 };
  if (planet->owner != g_current_player || has_starbase(planet) || colonists_of(planet) < HUB_COLONISTS) return false;
  int32_t worth = 0;
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++)
    worth = add32(worth, add32(square32(planet->mineral_concentration[mineral]) * 4, (int32_t)planet->surface_cargo[mineral]));
  return worth >= HUB_WORTH && (planet->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT >= HUB_BUILDINGS &&
         planet->installations >> PLANET_FACTORIES_SHIFT >= HUB_BUILDINGS;
}
/* Throw out the hubs that are not own planets any more. */
static void drop_lost_hubs(void)
{
  struct FreightHubList *list = freight_hubs();
  int16_t kept = 0;
  for (int16_t n = 0; n < list->count; n++) {
    struct FreightHub *hub = &list->hubs[n];
    if (hub->fleet_count < 0 || hub->fleet_count > HUB_FLEETS_MAX) hub->fleet_count = 0;
    uint32_t planet = CALL(planet_by_id, hub->planet_id);
    if (planet == 0 || FAR_AT(struct Planet, planet)->owner != g_current_player) continue;
    if (kept != n) memmove(&list->hubs[kept], hub, sizeof *hub);
    kept++;
  }
  list->count = kept;
}
/* Every planet with a starbase becomes a hub, then the good planets that are not (for a player of kind 0) within 50 light years of one. */
static void add_new_hubs(void)
{
  enum { HUB_DISTANCE_SQUARED = 50 * 50 };
  const struct FreightHubList *list = freight_hubs();
  uint32_t at;
  for (int16_t n = 0; (at = own_planet_at(n)) != 0; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (has_starbase(planet) && find_hub(planet->id) == list->count && list->count < HUBS_MAX) add_hub(planet->id);
  }
  for (uint16_t n = 0; n < g_planet_count && list->count < HUBS_MAX; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, known_planet_at(n));
    if (!planet_makes_a_hub(planet)) continue;
    int16_t near = 0;
    while (near < list->count && list->hubs[near].planet_id != planet->id &&
           (ai_kind(g_current_player) != PLAYER_AI_KIND_0 ||
            distance_squared_32(planet_position(list->hubs[near].planet_id), planet_position(planet->id)) >= HUB_DISTANCE_SQUARED))
      near++;
    if (near >= list->count) add_hub(planet->id);
  }
}
/* Is a fleet assigned to a hub already? */
static bool fleet_has_hub(uint16_t fleet_id)
{
  const struct FreightHubList *list = freight_hubs();
  for (int16_t n = 0; n < list->count; n++)
    for (int16_t k = 0; k < list->hubs[n].fleet_count; k++)
      if (list->hubs[n].fleet_ids[k] == fleet_id) return true;
  return false;
}

/* The nearest hub with room for one more fleet, NULL = none. */
static struct FreightHub *nearest_hub_with_room(uint32_t place)
{
  struct FreightHubList *list = freight_hubs();
  struct FreightHub *nearest = NULL;
  int32_t best = FAR_AWAY;
  for (int16_t n = 0; n < list->count; n++) {
    struct FreightHub *hub = &list->hubs[n];
    int32_t distance = distance_squared_32(planet_position(hub->planet_id), place);
    if (hub->fleet_count >= HUB_FLEETS_MAX || distance >= best) continue;
    best = distance;
    nearest = hub;
  }
  return nearest;
}
static void give_freighters_a_hub(void)
{
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player || CALL16(fleet_has_freighter, ARG32(at)) == 0 || fleet_has_hub(fleet->id)) continue;
    struct FreightHub *hub = nearest_hub_with_room(fleet->xy);
    if (hub != NULL) hub->fleet_ids[hub->fleet_count++] = fleet->id;
  }
}
/* A hub with few fleets gets one from the first hub that has at least 2 more. */
static void share_freighters(void)
{
  enum { FEW_FLEETS = 4 };
  struct FreightHubList *list = freight_hubs();
  for (int16_t n = 0; n < list->count; n++) {
    struct FreightHub *hub = &list->hubs[n];
    if (hub->fleet_count >= FEW_FLEETS) continue;
    int16_t rich = 0;
    while (rich < list->count && list->hubs[rich].fleet_count < hub->fleet_count + 2) rich++;
    if (rich >= list->count) continue;
    list->hubs[rich].fleet_count--;
    hub->fleet_ids[hub->fleet_count++] = list->hubs[rich].fleet_ids[list->hubs[rich].fleet_count];
  }
}

/* assign_freighters_to_hubs: keep the list of the planets that collect minerals, and give every freighter fleet to one of them.
 * Tag: 18:0x2f12 FUN_1088_2f12, FAR CDECL (no arguments); no result. Players of kind 4 and 5 do not use hubs; the others from turn 20 on.
 * A freighter without a hub goes to the nearest one with room; then hubs with fewer than 4 fleets get one from a hub that has at least 2 more. */
DECOMP(18, 0x2f12, assign_freighters_to_hubs, FAR_CDECL)
void assign_freighters_to_hubs(void)
{
  enum { FIRST_TURN = 20, HEADER_BYTES = 4 };
  FRAME_ENTER_REGS(46, 2);
  uint16_t kind = ai_kind(g_current_player);
  if (kind != PLAYER_AI_KIND_4 && kind != PLAYER_AI_KIND_5) {
    struct FreightHubList *list = freight_hubs();
    if (list->used_bytes <= 2) list->count = 0; /* a new list */
    if (g_current_turn >= FIRST_TURN) {
      if (list->count < 0 || list->count > HUBS_MAX) list->count = 0;
      drop_lost_hubs();
      add_new_hubs();
      give_freighters_a_hub();
      share_freighters();
      list->used_bytes = (uint16_t)(list->count * (int32_t)sizeof(struct FreightHub) + HEADER_BYTES);
    }
  }
  FRAME_LEAVE();
}

/* merge_fleets_of_designs: merge the player's fleets that are at the same place and have a ship of one of the chosen designs.
 * Tag: 18:0x36aa FUN_1088_36aa, FAR CDECL (designs: a mask, bit 0 = design slot 0); no result.
 * It remembers the first fleet at each of up to 32 places. When there are more, the pass is repeated from the first fleet that found
 * no room. */
DECOMP(18, 0x36aa, merge_fleets_of_designs, FAR_CDECL)
void merge_fleets_of_designs(uint16_t designs)
{
  enum { PLACES_MAX = 32 };
  FRAME_ENTER_REGS(186, 2);
  uint32_t places[PLACES_MAX], left_over = 0;
  int16_t place_count = 0, n = 0, left_over_index = 0;
  while (designs != 0) {
    uint32_t at = n < (int16_t)g_fleet_count ? fleet_table_entry((uint16_t)n) : 0;
    if (at == 0) {
      if (left_over == 0) break;
      at = left_over;
      n = left_over_index;
      left_over = 0;
      place_count = 0;
    }
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    uint16_t slot = 0;
    while (slot < SHIP_DESIGNS_PER_PLAYER && !((designs >> slot & 1) != 0 && fleet_ships(fleet, slot) > 0)) slot++;
    if (fleet->owner == g_current_player && slot < SHIP_DESIGNS_PER_PLAYER) {
      int16_t k = 0;
      while (k < place_count && !(FAR_AT(struct Fleet, places[k])->planet_id == fleet->planet_id && FAR_AT(struct Fleet, places[k])->xy == fleet->xy)) k++;
      if (k < place_count) {
        CALL(merge_fleet_into, ARG32(places[k]), ARG32(at), 0);
      } else if (place_count < PLACES_MAX) {
        places[place_count++] = at;
      } else if (left_over == 0) {
        left_over = at;
        left_over_index = n;
      }
    }
    n++;
  }
  FRAME_LEAVE();
}

/* Has a fleet ships of the chosen designs (a byte for each slot) and of others as well? */
static bool is_mixed(const struct Fleet *fleet, const uint8_t *chosen)
{
  bool has_chosen = false, has_other = false;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    if (fleet_ships(fleet, slot) <= 0) continue;
    if (chosen[slot] != 0) has_chosen = true;
    else has_other = true;
  }
  return has_chosen && has_other;
}
/* The first fleet of the player that has to be split, or NULL. */
static const struct Fleet *find_mixed_fleet(const uint8_t *chosen)
{
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner == g_current_player && (fleet->flags & FLEET_FLAG_EMPTY) == 0 && is_mixed(fleet, chosen)) return fleet;
  }
  return NULL;
}

/* split_fleets_by_design: move the ships of the chosen designs out of all fleets that also have others, each time into a new fleet.
 * Tag: 18:0x5bae FUN_1088_5bae, FAR CDECL (chosen: near pointer to a byte for each design slot, not 0 = chosen); no result.
 * It stops when the player has more than 500 fleets. */
DECOMP(18, 0x5bae, split_fleets_by_design, FAR_CDECL)
void split_fleets_by_design(uint16_t chosen_at)
{
  enum { FRAME = 144, NEW_FLEET_AT = -144, FLEETS_MAX = 500 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint8_t *chosen = &NEAR_AT(uint8_t, chosen_at);
  struct Fleet *new_fleet = &BP_LOCAL(struct Fleet, NEW_FLEET_AT), *selected = &NEAR_AT(struct Fleet, DS_CURRENT_FLEET);
  const struct Fleet *mixed;
  while ((player_row(g_current_player)->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK) <= FLEETS_MAX && (mixed = find_mixed_fleet(chosen)) != NULL) {
    select_fleet(mixed);
    uint32_t created = CALL(duplicate_fleet, DS_CURRENT_FLEET);
    *new_fleet = *FAR_AT(struct Fleet, created);
    for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
      if (chosen[slot] == 0) continue;
      new_fleet->ship_count[slot] = selected->ship_count[slot];
      selected->ship_count[slot] = 0;
    }
    CALL(share_out_damage_and_cargo, DS_CURRENT_FLEET, bp_near(NEW_FLEET_AT));
    selected_fleet_io(STORE_SELECTED);
    CALL(fleet_record_io, STORE_SELECTED, bp_near(NEW_FLEET_AT));
  }
  FRAME_LEAVE();
}

/* nearest_fleet_that: the fleet nearest to another one that a filter function accepts.
 * Tag: 18:0x3854 FUN_1088_3854, FAR CDECL (from: far pointer to a fleet, filter: far pointer to a function (from, fleet));
 * DX:AX = far pointer to the fleet or 0. */
DECOMP(18, 0x3854, nearest_fleet_that, FAR_CDECL)
uint32_t nearest_fleet_that(uint32_t from, uint32_t filter)
{
  FRAME_ENTER_REGS(26, 2);
  uint32_t place = FAR_AT(struct Fleet, from)->xy, nearest = 0;
  int32_t best = FAR_AWAY;
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    int32_t distance = distance_squared_32(place, FAR_AT(struct Fleet, at)->xy);
    if (distance >= best || (uint16_t)CALL_AT(filter, ARG32(from), ARG32(at)) == 0) continue;
    nearest = at;
    best = distance;
  }
  FRAME_LEAVE();
  return nearest;
}

/* nearest_planet_that: the nearest known planet to a planet that a filter function accepts.
 * Tag: 18:0x3922 FUN_1088_3922, FAR CDECL (from: far pointer to a planet, filter: far pointer to a function (from, planet)); DX:AX = far
 * pointer to the planet or 0. */
DECOMP(18, 0x3922, nearest_planet_that, FAR_CDECL)
uint32_t nearest_planet_that(uint32_t from, uint32_t filter)
{
  FRAME_ENTER_REGS(30, 2);
  uint32_t place = planet_position(FAR_AT(struct Planet, from)->id), nearest = 0;
  int32_t best = FAR_AWAY;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    int32_t distance = distance_squared_32(place, planet_position(FAR_AT(struct Planet, at)->id));
    if (distance >= best || (uint16_t)CALL_AT(filter, ARG32(from), ARG32(at)) == 0) continue;
    nearest = at;
    best = distance;
  }
  FRAME_LEAVE();
  return nearest;
}

/* best_planet_by: the known planet that a score function rates highest; of equal ones the nearest.
 * Tag: 18:0x39f6 FUN_1088_39f6, FAR CDECL (from: far pointer to a planet, score: far pointer to a function (from, planet)); DX:AX = far pointer
 * to the planet, or 0 when none scores more than 0. */
DECOMP(18, 0x39f6, best_planet_by, FAR_CDECL)
uint32_t best_planet_by(uint32_t from, uint32_t score)
{
  FRAME_ENTER_REGS(30, 2);
  uint32_t place = planet_position(FAR_AT(struct Planet, from)->id), chosen = 0;
  int32_t best_distance = FAR_AWAY;
  int16_t best = 1;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    int32_t distance = distance_squared_32(place, planet_position(FAR_AT(struct Planet, at)->id));
    int16_t points = (int16_t)CALL_AT(score, ARG32(from), ARG32(at));
    if (points < best || (points == best && distance >= best_distance)) continue;
    best = points;
    best_distance = distance;
    chosen = at;
  }
  FRAME_LEAVE();
  return chosen;
}

/* random_planet_within: a random planet of the universe within a distance of a place.
 * Tag: 18:0x3ad8 FUN_1088_3ad8, FAR CDECL (x, y, radius, avoid starbases); AX = the planet id, 0xffff = none.
 * With `avoid` a planet known to have a starbase is drawn again, at most twice. */
DECOMP(18, 0x3ad8, random_planet_within, FAR_CDECL)
uint16_t random_planet_within(uint16_t x, uint16_t y, int16_t radius, uint16_t avoid)
{
  FRAME_ENTER_REGS(16, 2);
  int16_t draws_left = avoid != 0 ? 2 : 0;
  uint16_t chosen;
  bool again;
  do {
    uint16_t found = 1;
    chosen = PLANET_NONE;
    for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) {
      if (distance_squared_32((uint32_t)y << 16 | x, planet_position((uint16_t)id)) > square32(radius)) continue;
      if (CALL16(random_below, found++) == 0) chosen = (uint16_t)id;
    }
    again = false;
    if (chosen != PLANET_NONE && draws_left-- > 0) {
      uint32_t planet = CALL(planet_by_id, chosen);
      again = planet != 0 && (FAR_AT(struct Planet, planet)->flags & PLANET_FLAG_HAS_STARBASE) != 0;
    }
  } while (again);
  FRAME_LEAVE();
  return chosen;
}

/* clear_fleet_task: take away the task at the place where a fleet is.
 * Tag: 18:0x3bb4 FUN_1088_3bb4, FAR CDECL (fleet: far pointer, select: 0 when the fleet is the selected one already); no result. */
DECOMP(18, 0x3bb4, clear_fleet_task, FAR_CDECL)
void clear_fleet_task(uint32_t fleet, uint16_t select)
{
  FRAME_ENTER(0);
  if (select != 0) select_fleet(FAR_AT(struct Fleet, fleet));
  set_selected_task(WAYPOINT_TASK_NONE);
  (void)store_selected_fleet();
  FRAME_LEAVE();
}

/* cb_own_planet_with_starbase: a filter for nearest_planet_that: an own planet with a starbase.
 * Tag: 18:0x3be2 FUN_1088_3be2, FAR CDECL (from: not used, planet: far pointer); AX = 1 or 0. */
DECOMP(18, 0x3be2, cb_own_planet_with_starbase, FAR_CDECL)
uint16_t cb_own_planet_with_starbase(uint32_t from, uint32_t planet)
{
  (void)from;
  const struct Planet *p = FAR_AT(struct Planet, planet);
  return p->owner == g_current_player && has_starbase(p);
}

/* fleet_has_weapons: does a fleet have a ship with a weapon?
 * Tag: 18:0x3c02 FUN_1088_3c02, FAR CDECL (fleet: far pointer); AX = 1 or 0. The owner is taken from the fleet id (bits 9 to 12). */
DECOMP(18, 0x3c02, fleet_has_weapons, FAR_CDECL)
uint16_t fleet_has_weapons(uint32_t fleet)
{
  enum { OWNER_SHIFT = 9, OWNER_BITS = 15 };
  FRAME_ENTER_REGS(6, 2);
  const struct Fleet *f = FAR_AT(struct Fleet, fleet);
  uint16_t answer = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER && answer == 0; slot++) {
    if (fleet_ships(f, slot) == 0) continue;
    answer = CALL16(design_has_weapons, ARG32(player_ship_design(f->id >> OWNER_SHIFT & OWNER_BITS, slot))) != 0;
  }
  FRAME_LEAVE();
  return answer;
}

/* nearest_base_for_fleet: the nearest own planet with a starbase to the place of a fleet.
 * Tag: 18:0x4418 FUN_1088_4418, FAR CDECL (fleet: far pointer, big: only planets with more than 25000 colonists); AX = the planet id, 0xffff = none. */
DECOMP(18, 0x4418, nearest_base_for_fleet, FAR_CDECL)
uint16_t nearest_base_for_fleet(uint32_t fleet, uint16_t big)
{
  enum { BIG_COLONISTS = 250 };
  const struct Waypoint *here = FLEET_WAYPOINT(FAR_AT(struct Fleet, fleet)->waypoints, 0);
  uint32_t place = (uint32_t)here->y << 16 | here->x;
  int32_t best = FAR_AWAY;
  uint16_t nearest = PLANET_NONE;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, known_planet_at(n));
    int32_t distance = distance_squared_32(place, planet_position(planet->id));
    if (distance >= best || planet->owner != g_current_player || !has_starbase(planet)) continue;
    if (big != 0 && colonists_of(planet) <= BIG_COLONISTS) continue;
    best = distance;
    nearest = planet->id;
  }
  return nearest;
}

/* A waypoint to a planet at warp 4 in the frame. Unlike start_waypoint this leaves the fields it does not set as they are: the original forgets
 * to clear them, so what was on the stack goes into the order. */
static void uncleared_waypoint(int16_t at, uint16_t planet_id)
{
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, at);
  set_target(waypoint, WAYPOINT_TARGET_PLANET, planet_id, planet_position(planet_id));
  set_task_and_warp(waypoint, WAYPOINT_TASK_NONE, FLEET_WARP);
}

/* send_fleet_to_refuel: send a fleet to the nearest own starbase.
 * Tag: 18:0x4510 FUN_1088_4510, FAR CDECL (fleet: far pointer, big: only planets with more than 25000 colonists); AX = 0 when there is no such planet
 * or the order was not stored. */
DECOMP(18, 0x4510, send_fleet_to_refuel, FAR_CDECL)
uint16_t send_fleet_to_refuel(uint32_t fleet, uint16_t big)
{
  enum { FRAME = 20, WAYPOINT_AT = -20 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t base = CALL16(nearest_base_for_fleet, ARG32(fleet), big), stored = 0;
  if (base != PLANET_NONE) {
    uncleared_waypoint(WAYPOINT_AT, base);
    stored = CALL16(set_fleet_destination, ARG32(fleet), bp_near(WAYPOINT_AT), 0);
  }
  FRAME_LEAVE();
  return stored;
}

/* send_fleet_to_enemy_planet: send a fleet to the nearest foreign planet in range, else to the nearest planet of all.
 * Tag: 18:0x457a FUN_1088_457a, FAR CDECL (fleet: far pointer, range); no result. Nothing happens when the fleet is there already. */
DECOMP(18, 0x457a, send_fleet_to_enemy_planet, FAR_CDECL)
void send_fleet_to_enemy_planet(uint32_t fleet, int16_t range)
{
  enum { FRAME = 62, WAYPOINT_AT = -58, FOUND_AT = -40, FOUND_ID_AT = -32, FIND_PLANETS = 33 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *f = FAR_AT(struct Fleet, fleet);
  const struct Waypoint *here = waypoint_of(f, 0);
  int32_t distance = FAR_AWAY;
  uint16_t goal = nearest_foreign_planet((uint32_t)here->y << 16 | here->x, &distance);
  bool found = goal != PLANET_NONE;
  if (!found || square32(range) < distance) {
    found = CALL16(find_nearest_object, ARG32(f->xy), FIND_PLANETS, bp_near(FOUND_AT)) != 0;
    goal = BP_LOCAL(uint16_ua, FOUND_ID_AT);
  }
  if (found && goal != f->planet_id) {
    uncleared_waypoint(WAYPOINT_AT, goal);
    CALL(set_fleet_destination, ARG32(fleet), bp_near(WAYPOINT_AT), 0);
  }
  FRAME_LEAVE();
}

/* note_bombers_above: mark the own planets that a fleet of another player with bombers orbits.
 * Tag: 18:0x40ba FUN_1088_40ba, FAR CDECL (no arguments); no result (PlanetInfo.bombers_above). */
DECOMP(18, 0x40ba, note_bombers_above, FAR_CDECL)
void note_bombers_above(void)
{
  FRAME_ENTER_REGS(22, 2);
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner == g_current_player || fleet->planet_id == FLEET_IN_DEEP_SPACE) continue;
    uint16_t slot = 0;
    for (; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
      if (fleet_ships(fleet, slot) <= 0) continue;
      int16_t hull = (int16_t)FAR_AT(struct ShipDesign, player_ship_design(fleet->owner, slot))->hull;
      if (hull >= HULL_MINI_BOMBER && hull <= HULL_B52_BOMBER) break;
    }
    if (slot == SHIP_DESIGNS_PER_PLAYER) continue;
    uint32_t below = CALL(planet_by_id, fleet->planet_id);
    const struct Planet *planet = FAR_AT(struct Planet, below);
    if (planet->owner == g_current_player) planet_info(planet->id)->bombers_above = 1;
  }
  FRAME_LEAVE();
}
