/* Decompiled code segment 22 (NE segment 22, selector 0x00B0): the making of a turn (generate_turn): the orders of the players are read, everything moves, the
 * fleets carry out the orders at their waypoints, and the new files are written. The production, the battles and so on are in the segments 23 and 30.
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg22.c.
 *
 * A helper without a DECOMP line has no frame: it works in the frame of the function that calls it. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runtime/fp80.h"
#include "src/crt34.h"
#include "src/stars.h"
#include "src/pane.h"
#include "src/ui.h"

/* Flags. */
enum {
  REPEATABLE_TURN = 8,          /* g_ui_flags_b_maybe: a fixed seed, and the first player needs no orders file */
  GENERATING = 2,               /* in both bytes of UI flags */
  OUT_OF_THE_GAME = 1, NO_ORDERS_EXPECTED = 2, KEY_PROBLEM = 4, /* Player.turn_flags; the last: a bad serial number, or one that another player has too */
  FOLLOWS_FLEET = 128,          /* Fleet.flags: its only waypoint is another fleet */
  HOME_PLANET = 4, WAS_OWNED = 32, /* Planet.flags; the second: it had an owner at the start of this phase of the orders */
  OLD_TECHNOLOGY = 128          /* ShipDesign.flags: a design that its owner cannot build; as scrap it is worth a quarter */
};
enum { RADIATING_ENGINES = 64 /* g_ui_flags_a_maybe: set by fleet_range */ };
typedef double f64_ua __attribute__((aligned(1)));
typedef float f32_ua __attribute__((aligned(1)));

static uint16_t player_bit(uint16_t player) { return (uint16_t)(1u << player % 32); }
static uint16_t player_row_address(uint16_t player) { return (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)); }
static uint16_t rand_below(uint16_t n) { return CALL16(random_below, n); }
static uint16_t player_race(uint16_t player) { return CALL16(race_attribute, player_row_address(player), RACE_ATTR_PRIMARY_TRAIT); }
static uint8_t relation_to(uint16_t player, uint16_t other) { return *(player_row(player)->relations + other); }
/* Is a player a friend of another one? (The first can be no player at all.) */
static bool is_friend(uint16_t player, uint16_t other)
{
  enum { FRIEND = 1 };
  return relation_to(player, other) == FRIEND;
}
/* A message for a player; the subject is a planet id, a fleet id with FLEET_SUBJECT_FLAG, or a MSG_SUBJECT_ value. */
enum { FLEET_SUBJECT_FLAG = 32768, MSG_SUBJECT_MAP_OBJECT = 0xfffa, MSG_SUBJECT_PLAYERS = 0xfffb, MSG_SUBJECT_NONE = 0xffff };
static void send_message(uint16_t player, uint16_t id, uint16_t subject, uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3,
                         uint16_t v4, uint16_t v5, uint16_t v6)
{
  CALL(add_message, player, id, subject, v0, v1, v2, v3, v4, v5, v6);
}
static void send_message2(uint16_t player, uint16_t id, uint16_t subject, uint16_t v0, uint16_t v1)
{
  CALL(add_message_two_values, player, id, subject, v0, v1);
}
/* A message to the owner of a fleet about it. */
static void fleet_message2(uint16_t owner, uint16_t id, uint16_t fleet_id, uint16_t v0, uint16_t v1)
{
  send_message2(owner, id, (uint16_t)(fleet_id | FLEET_SUBJECT_FLAG), v0, v1);
}

static uint32_t player_designs(uint16_t player) { return player_ship_design(player, 0); }
static struct ShipDesign *design_of(uint32_t designs, uint16_t slot)
{
  return FAR_REC(struct ShipDesign, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + (uint16_t)(slot * sizeof(struct ShipDesign))));
}
static void design_seen_by(struct ShipDesign *design, uint16_t players) { design->seen_by_players |= players; }
static struct ShipDesign *starbase_of(const struct Planet *planet)
{
  return FAR_AT(struct ShipDesign, player_starbase_design(planet->owner, planet->starbase & PLANET_STARBASE_DESIGN_MASK));
}

/* Entry n of the fleets, of the map objects and of all planets; 0 = there are no more. */
static uint32_t fleet_at(uint16_t n) { return (int16_t)n < (int16_t)g_fleet_count ? fleet_table_entry(n) : 0; }
static uint32_t map_object_at(uint16_t n)
{
  return n < g_map_object_count ? MK_FP(g_map_objects_segment_maybe, (uint16_t)(g_map_objects + n * sizeof(struct MapObject))) : 0;
}
static uint32_t planet_at(uint16_t n) { return MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + n * sizeof(struct Planet))); }

static uint16_t waypoint_warp(const struct Waypoint *w) { return (w->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT; }
static uint16_t waypoint_task(const struct Waypoint *w) { return w->flags & WAYPOINT_TASK_MASK; }
static uint16_t waypoint_target_kind(const struct Waypoint *w) { return w->flags >> 8 & 15; } /* OBJECT_* */
static uint32_t waypoint_xy(const struct Waypoint *w) { return *(const uint32_ua *)&w->x; }
static void set_waypoint_xy(struct Waypoint *w, uint32_t xy) { *(uint32_ua *)&w->x = xy; }

static bool player_trait(uint16_t player, uint16_t n) { return CALL16(race_has_trait, player_row_address(player), n) != 0; }
static uint32_t planet_by_id(uint16_t id) { return CALL(planet_by_id, id); }
static uint32_t map_object_by_id(uint16_t id) { return CALL(map_object_by_id, id); }
static uint32_t fleet_by_id(uint16_t id) { return CALL(fleet_by_id, id); }
static double points_distance(uint32_t from, uint32_t to) { return NEAR_AT(f64_ua, CALL16(distance_between_places, ARG32(from), ARG32(to))); }
static int16_t to_int(Fp80 value) { return (int16_t)fp80_to_i32_ftol(value); }
static int32_t squared_length(int16_t dx, int16_t dy) { return add32(mul32(dx, dx), mul32(dy, dy)); }
/* What fleet_range answers: how far the fleet can go with its fuel, or how much fuel it needs for a distance; at a warp, or at that of its next waypoint. */
enum { ITS_WARP = 0xffff, FUEL_NEEDED = 0, RANGE_WITH_FUEL = 1, ANY_DISTANCE = -1 };
static int32_t fleet_fuel_figure(uint32_t fleet, uint16_t warp, int32_t distance, uint16_t which)
{
  return (int32_t)CALL(fleet_range, ARG32(fleet), 0, warp, ARG32((uint32_t)distance), which);
}
static uint32_t fleet_max_fuel(uint32_t fleet) { enum { FUEL_TANKS = 1 }; return CALL(fleet_capacity, ARG32(fleet), FUEL_TANKS); }

/* Packets: MapObject.packet_target is the planet they fly to, and their warp. Salvage has no warp. */
enum { PACKET_TARGET_MASK = 1023, PACKET_WARP_MASK = 15360 };
static int16_t packet_speed(const struct MapObject *packet) { return (int16_t)MAPOBJ_PACKET_WARP(packet->packet_target >> 8); }
static uint16_t fleet_id_owner(uint16_t id) { return id >> 9 & 15; }
/* The fleets of a player with a bad serial number do not move every eighth year. */
static bool fleets_on_strike(uint16_t player)
{
  enum { YEARS = 8 };
  return g_current_turn > 10 && player % YEARS == g_current_turn % YEARS;
}

/* ---- fuel ---- */

/* Is a fleet at a starbase with a dock, of its owner or of a friend? */
static bool can_refuel(const struct Fleet *fleet)
{
  if (fleet->planet_id == PLANET_NONE) return false;
  const struct Planet *planet = FAR_AT(struct Planet, planet_at(fleet->planet_id));
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) == 0 || planet->owner == OWNER_NONE) return false;
  if (planet->owner != fleet->owner && !is_friend(planet->owner, fleet->owner)) return false;
  return FAR_AT(struct ShipDesign, CALL(hull_by_number, starbase_of(planet)->hull))->dock_capacity != 0;
}
/* The fuel that the ships of a fleet make in a year. */
static uint32_t generated_fuel(const struct Fleet *fleet)
{
  enum { HULL_FUEL_TRANSPORT = 25, HULL_SUPER_FUEL_XPORT = 26, ITEM_ANTI_MATTER_GENERATOR = 16, MADE_BY_TRANSPORT = 200, MADE_BY_GENERATOR = 50 };
  uint32_t made = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
    const int32_t ships = fleet_ships(fleet, slot);
    if (ships == 0) continue;
    const struct ShipDesign *design = design_of(player_designs(fleet->owner), slot);
    for (uint16_t part = 0; part < design->slot_count; part++) {
      const struct DesignSlot *s = &design->slots[part];
      if (s->category == PARTS_ELECTRICAL && s->item == ITEM_ANTI_MATTER_GENERATOR) made += (uint32_t)mul32(ships, s->count) * MADE_BY_GENERATOR;
    }
    if (design->hull == HULL_FUEL_TRANSPORT || design->hull == HULL_SUPER_FUEL_XPORT) made += (uint32_t)(ships * MADE_BY_TRANSPORT);
  }
  return made;
}

/* regenerate_fleet_fuel: fill the tanks of the fleets at friendly starbases; the others get what their ships make.
 * Tag: 22:0x1cfa FUN_10a8_1cfa, FAR CDECL (); no result. */
DECOMP(22, 0x1cfa, regenerate_fleet_fuel, FAR_CDECL)
void regenerate_fleet_fuel(void)
{
  enum { FRAME = 48 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t at;
  for (uint16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    bool fill = can_refuel(fleet);
    const uint32_t made = fill ? 0 : generated_fuel(fleet);
    if (made != 0) {
      fill = (int32_t)fleet_max_fuel(at) < (int32_t)(fleet->fuel + made);
      if (!fill) fleet->fuel += made;
    }
    if (fill) fleet->fuel = fleet_max_fuel(at);
  }
  FRAME_LEAVE();
}

/* run_fleet_order_phases: carry out the orders at the waypoints, before or after the fleets move; after it there are also battles and the mystery trader.
 * Tag: 22:0x0e92 FUN_10a8_0e92, FAR CDECL (after the movement: 0 or 1); no result. */
DECOMP(22, 0x0e92, run_fleet_order_phases, FAR_CDECL)
void run_fleet_order_phases(uint16_t after)
{
  enum { FRAME = 8, FIRST_BATTLE = 1, BATTLE_TURN_SHIFT = 8, BATTLE_TURN_MASK = 15 };
  FRAME_ENTER_DI(FRAME);
  for (uint16_t n = 0; n < g_planet_count; n++) {
    struct Planet *planet = FAR_AT(struct Planet, planet_at(n));
    planet->flags = (uint8_t)((planet->flags & ~WAS_OWNED) | (planet->owner != OWNER_NONE ? WAS_OWNED : 0));
  }
  if (after != 0) {
    g_next_battle_id = (uint16_t)((g_current_turn & BATTLE_TURN_MASK) << BATTLE_TURN_SHIFT | FIRST_BATTLE);
    CALL(fight_all_battles, after);
  }
  CALL(meet_mystery_traders, after);
  for (uint16_t n = 0; after != 0 && n < g_planet_count; n++) FAR_AT(struct Planet, planet_at(n))->turn = 0;
  CALL(execute_waypoint_orders, after == 0 ? 1 : 3);
  CALL(resolve_landings);
  CALL(do_research, 0);
  CALL(execute_waypoint_orders, after == 0 ? 2 : 4);
  if (after == 0) CALL(deliver_gifts);
  FRAME_LEAVE();
}

/* ---- 22:0x0f6e move_map_objects: what happens to a map object in one phase ---- */

/* What the walk over the map objects does with the object it just handled. */
enum ObjectOutcome {
  OBJECT_KEEPS,  /* it stays */
  OBJECT_DELETE, /* it is to be deleted */
  OBJECT_GONE    /* a callee already deleted it */
};
/* The map: it starts at 1000 in both directions and is a multiple of 400 light years wide. */
enum { MAP_START = 1000 };
static uint16_t map_width(void) { return (uint16_t)((g_universe_size_index + 1) * UNIVERSE_SIZE_UNIT); }

/* Stack slots of move_map_objects. The first two are read before they are written: the first read sees what the stack held. */
enum {
  LAST_CROWDING_AT = -86,   /* what map_place_crowding said about the last place tried for a wormhole */
  LAST_MESSAGE_AT = -58,    /* the id of the last message about a trader or a packet that hit */
  LIMIT_COSTS_AT = -84, HIGHEST_AT = -66, LOWEST_AT = -72, /* three words each: what terraform_limits answers */
  LEAKS_AT = -40,           /* a float: the part of an attack that the defenses let through */
  TWO_DRIVERS_AT = -26
};

/* A wormhole gets older and drifts a little; an unstable one may jump to a place far away. */
static void move_wormhole(uint32_t at)
{
  enum { TRIES = 100, WORST = 16, DRIFT = 12, START_MASK = 3, AGE_ONE = 1 << 2, AGE_MASK = 1023 << 2 };
  struct MapObject *hole = FAR_AT(struct MapObject, at);
  const uint32_t old_xy = hole->xy, old_x = hole->x, old_y = hole->y;
  const bool jumps = CALLS(wormhole_instability, ARG32(at)) > (int16_t)rand_below(100);
  if (jumps) {
    hole->seen_mask = 0;
    hole->wormhole_state &= (uint16_t)~AGE_MASK;
  } else {
    hole->wormhole_state = (uint16_t)((hole->wormhole_state & ~AGE_MASK) | ((hole->wormhole_state + AGE_ONE) & AGE_MASK));
  }
  int16_t best = WORST;
  uint32_t best_xy = 0;
  uint16_t crowding = BP_LOCAL(uint16_ua, LAST_CROWDING_AT);
  for (uint16_t i = 0; i < TRIES; i++) {
    hole->x = (uint16_t)(jumps ? rand_below(map_width()) + MAP_START : rand_below(2 * DRIFT + 1) + old_x - DRIFT);
    hole->y = (uint16_t)(jumps ? rand_below(map_width()) + MAP_START : rand_below(2 * DRIFT + 1) + old_y - DRIFT);
    if (hole->xy == old_xy) continue;
    crowding = CALL16(map_place_crowding, ARG32(at));
    if (crowding == 0) break;
    if (best > (int16_t)crowding) {
      best = (int16_t)crowding;
      best_xy = hole->xy;
    }
  }
  BP_LOCAL(uint16_ua, LAST_CROWDING_AT) = crowding;
  if (crowding != 0) hole->xy = best_xy;
}

/* One step on a straight line from `from`, each coordinate rounded away from zero. */
static uint32_t step_toward(uint32_t from, uint32_t target, Fp80 ratio)
{
  const uint16_t x = (uint16_t)from, y = (uint16_t)(from >> 16);
  const int16_t dx = diff16((uint16_t)target, x), dy = diff16((uint16_t)(target >> 16), y);
  const uint16_t new_x = (uint16_t)(x + to_int(fp80_add(fp80_mul(ratio, fp80_from_i16(dx)), fp80_from_f64((int16_t)(uint16_t)target <= (int16_t)x ? -0.5 : 0.5))));
  const uint16_t new_y = (uint16_t)(y + to_int(fp80_add(fp80_mul(ratio, fp80_from_i16(dy)), fp80_from_f64((int16_t)(target >> 16) <= (int16_t)y ? -0.5 : 0.5))));
  return (uint32_t)new_y << 16 | new_x;
}
/* Move a packet or a trader `speed` light years towards its target; true = it gets there. *distance becomes the distance before the step. */
static bool object_step_toward(struct MapObject *object, uint32_t target, int16_t speed, int16_t *distance)
{
  const double exact = points_distance(object->xy, target);
  *distance = to_int(fp80_from_f64(exact));
  if (*distance <= speed) return true;
  const uint32_t place = step_toward(object->xy, target, fp80_div(fp80_from_i16(speed), fp80_from_f64(exact)));
  if (place == target) return true;
  object->xy = place;
  return false;
}

/* The mystery trader picks a new target near the border of the map: one coordinate at the low or the high edge, the other anywhere along it. */
static void trader_pick_target(struct MapObject *trader)
{
  enum { MARGIN = 20 };
  const uint16_t edge = rand_below(2) != 0 ? MAP_START + MARGIN : (uint16_t)(MAP_START + map_width() - MARGIN);
  const uint16_t along = (uint16_t)(rand_below((uint16_t)(map_width() - 2 * MARGIN + 1)) + MAP_START + MARGIN);
  const bool swap = rand_below(2) != 0;
  trader->trader_target_x = swap ? along : edge;
  trader->trader_target_y = swap ? edge : along;
}
static bool other_trader_exists(uint32_t trader)
{
  uint32_t at;
  for (uint16_t n = 0; (at = map_object_at(n)) != 0; n++)
    if (at != trader && map_object_kind(FAR_AT(struct MapObject, at)->owner_kind_bits) == MAPOBJ_KIND_TRADER) return true;
  return false;
}
/* The mystery trader now and then goes faster, and perhaps to another place. At its target it leaves, or turns back a bit slower. */
static enum ObjectOutcome move_trader(uint32_t at, bool *moved_any)
{
  enum { WARP_MASK = 15, FASTEST = 13, SLOWEST = 6, CHANGED_COURSE = 304, ANOTHER_PASS = 192 };
  uint16_ua *message = &BP_LOCAL(uint16_ua, LAST_MESSAGE_AT);
  struct MapObject *trader = FAR_AT(struct MapObject, at);
  int16_t warp = trader->trader_motion & WARP_MASK;
  bool new_target = false, changes = false;
  if (warp < FASTEST && rand_below(25) == 0) {
    *message = CHANGED_COURSE;
    changes = true;
    new_target = rand_below(3) == 0;
  }
  for (;;) {
    if (new_target) trader_pick_target(trader);
    if (changes) {
      trader->trader_motion = (uint16_t)((trader->trader_motion & ~WARP_MASK) | ((warp + 1) & WARP_MASK));
      for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) send_message2(player, *message, MSG_SUBJECT_MAP_OBJECT, trader->id_kind, 0);
    }
    warp = trader->trader_motion & WARP_MASK;
    const uint32_t target = (uint32_t)trader->trader_target_y << 16 | trader->trader_target_x;
    *moved_any = true;
    if (*message == ANOTHER_PASS) return OBJECT_KEEPS;
    int16_t distance;
    if (!object_step_toward(trader, target, (int16_t)(warp * warp), &distance)) return OBJECT_KEEPS;
    if (other_trader_exists(at) || rand_below(2) == 0) return OBJECT_DELETE;
    trader->xy = target;
    warp = (int16_t)(warp - 2 < SLOWEST ? SLOWEST : warp - 2);
    *message = ANOTHER_PASS;
    new_target = true;
    changes = true;
  }
}

/* ---- mineral packets ---- */

enum { ENVIRONMENT_AXES = 3, ENVIRONMENT_MIDDLE = 50, ENVIRONMENT_HIGHEST = 99, NO_LIMIT = -1 };
static bool is_immune(uint16_t player, uint16_t axis) { return player_row(player)->env_low[axis] < 0; }
/* A race that is immune wants an extreme value: at most `steps` away from the middle, on the side where the default is. */
static int16_t shift_to_extreme(int8_t original, int8_t value, int16_t steps)
{
  const int16_t room = (int16_t)(original < ENVIRONMENT_MIDDLE ? value - 1 : ENVIRONMENT_HIGHEST - value);
  const int16_t shift = room > steps ? steps : room;
  return (int16_t)(original < ENVIRONMENT_MIDDLE ? -shift : shift);
}
/* A message to the owner of a packet about the planet it changed. The id after it is that for the owner of the planet, but a bug of the original sends that one
 * to the owner of the packet too. */
static void environment_message(uint16_t id, uint16_t packet_owner, const struct Planet *planet, uint16_t rises, uint16_t axis, uint16_t value)
{
  send_message(packet_owner, id, planet->id, rises, axis, planet->id, value, 0, 0, 0);
  if (planet->owner != OWNER_NONE && planet->owner != packet_owner) send_message(packet_owner, (uint16_t)(id + 1), planet->id, rises, axis, planet->id, value, 0, 0, 0);
}
/* A packet of a packet physics race terraforms: `permanent` steps of the default value of an environment axis, and `steps` of the value now. */
static void packet_terraforms(uint32_t planet_far, uint16_t packet_owner, uint16_t axis, int16_t steps, int16_t permanent)
{
  enum { DEFAULT_CHANGED = 305, VALUE_CHANGED = 307, VALUE_AXIS_SHIFT = 8, THIS_YEAR = 1 };
  struct Planet *planet = FAR_AT(struct Planet, planet_far);
  if (permanent > 0) {
    const int8_t original = (int8_t)planet->env_original[axis], ideal = player_row(packet_owner)->env_center[axis];
    int16_t shift;
    if (is_immune(packet_owner, axis)) shift = shift_to_extreme(original, original, permanent);
    else if (original < ideal) shift = (int16_t)(original + permanent > ideal ? ideal - original : permanent);
    else shift = (int16_t)(original - permanent < ideal ? ideal - original : -permanent);
    if (shift != 0) {
      environment_message(DEFAULT_CHANGED, packet_owner, planet, shift > 0, axis, (uint16_t)(shift < 0 ? -shift : shift));
      planet->env_original[axis] = (uint8_t)(planet->env_original[axis] + shift);
    }
  }
  if (steps <= 0) return;
  g_current_player = packet_owner;
  const bool possible = CALL16(terraform_limits, ARG32(planet_far), bp_near(LOWEST_AT), bp_near(HIGHEST_AT), bp_near(LIMIT_COSTS_AT), THIS_YEAR) != 0;
  g_current_player = NO_PLAYER;
  if (!possible) return;
  const int8_t value = (int8_t)planet->env_current[axis];
  const int16_t lowest = (&BP_LOCAL(int16_ua, LOWEST_AT))[axis], highest = (&BP_LOCAL(int16_ua, HIGHEST_AT))[axis];
  int16_t shift = 0;
  if (is_immune(packet_owner, axis)) shift = shift_to_extreme((int8_t)planet->env_original[axis], value, (int16_t)(steps / 2));
  else if (lowest != NO_LIMIT) shift = (int16_t)((int16_t)(value - lowest) >= steps ? -steps : -(value - lowest));
  else if (highest != NO_LIMIT) shift = (int16_t)(highest - value) < steps ? (int16_t)(highest - value) : steps;
  if (shift == 0) return;
  planet->env_current[axis] = (uint8_t)(planet->env_current[axis] + shift);
  environment_message(VALUE_CHANGED, packet_owner, planet, shift > 0, axis, (uint16_t)((int8_t)planet->env_current[axis] | axis << VALUE_AXIS_SHIFT));
}

/* A packet arrives at its planet. Mass drivers catch as much as the square of their warp is of the square of its warp (in thousandths); a ninth of the rest lands
 * too, but it does damage. */
static enum ObjectOutcome packet_arrives(uint32_t at)
{
  enum { ALL = 1000, KT_PER_DAMAGE = 160, DAMAGE_PER_DEFENSE = 20, DEFENSES_MASK = 4095, KT_PER_ROLL = 100 };
  enum { CAUGHT = 213, HARMLESS = 326, ANNIHILATED = 218, KILLED = 216, KILLED_PARTLY_CAUGHT = 214, KILLED_WITH_DEFENSES = 217, KILLED_WITH_DEFENSES_PARTLY_CAUGHT = 215 };
  struct MapObject *packet = FAR_AT(struct MapObject, at);
  const uint32_t planet_far = planet_at(packet->packet_target & PACKET_TARGET_MASK);
  struct Planet *planet = FAR_AT(struct Planet, planet_far);
  const uint16_t packet_owner = map_object_owner(packet->owner_kind_bits);
  const int16_t packet_warp = packet_speed(packet);
  int16_t catcher_warp = CALLS(planet_mass_driver_warp, ARG32(planet_far), bp_near(TWO_DRIVERS_AT));
  if (BP_LOCAL(uint16_ua, TWO_DRIVERS_AT) != 0) catcher_warp++;
  if (catcher_warp > 0 && player_race(packet_owner) == PRIMARY_TRAIT_PACKET_PHYSICS) design_seen_by(starbase_of(planet), player_bit(packet_owner));
  const bool terraforms = player_race(packet_owner) == PRIMARY_TRAIT_PACKET_PHYSICS;
  int16_t catcher_power = (int16_t)(catcher_warp * catcher_warp);
  const int16_t packet_power = (int16_t)(packet_warp * packet_warp);
  if (player_race(planet->owner) == PRIMARY_TRAIT_INTERSTELLAR_TRAVELER) catcher_power /= 2;
  int16_t caught = 0, resistance = catcher_warp; /* a quirk: the warp, but the power when only a part is caught */
  if (packet_power <= catcher_power) {
    caught = ALL;
  } else if (catcher_warp > 0) {
    resistance = catcher_power;
    caught = (int16_t)((int32_t)catcher_power * ALL / packet_power);
  }
  int16_t missed[MINERAL_COUNT];
  for (uint16_t i = 0; i < MINERAL_COUNT; i++) missed[i] = (int16_t)((int32_t)packet->minerals[i] * (ALL - caught) / ALL);
  const int16_t landing = (int16_t)((ALL - caught) / 9 + caught);
  int32_t size = 0;
  for (uint16_t i = 0; i < MINERAL_COUNT; i++) {
    if (packet->minerals[i] < 0) packet->minerals[i] = 0;
    size += packet->minerals[i];
    planet->surface_cargo[i] += (uint32_t)((int32_t)packet->minerals[i] * landing / ALL);
  }
  if (caught != ALL) {
    const int32_t damage = mul32((int16_t)(packet_power - resistance), size) / KT_PER_DAMAGE;
    for (uint16_t axis = 0; terraforms && axis < ENVIRONMENT_AXES; axis++) {
      int16_t steps = 0, permanent = 0;
      for (int16_t left = missed[axis]; left > 0; left = (int16_t)(left - KT_PER_ROLL)) {
        if ((left > KT_PER_ROLL ? KT_PER_ROLL : left) <= (int16_t)rand_below(200)) continue;
        steps++;
        if (rand_below(10) == 0) permanent++;
      }
      packet_terraforms(planet_far, packet_owner, axis, steps, permanent);
    }
    if (planet->owner == OWNER_NONE) return OBJECT_DELETE;
    CALL(planet_defense_leaks, ARG32(planet_far), bp_near(LEAKS_AT), 0);
    const int32_t kills = fp80_to_i32_ftol(fp80_imul_i32(fp80_from_f32(BP_LOCAL(f32_ua, LEAKS_AT)), damage)); /* thousandths of what is there */
    if (kills != 0 && player_race(planet->owner) != PRIMARY_TRAIT_ALTERNATE_REALITY) {
      const uint16_t id = planet->id;
      const int32_t colonists = (int32_t)planet->surface_cargo[CARGO_COLONISTS];
      int32_t dead = mul32(colonists, kills) / ALL;
      if (dead < kills) dead = kills;
      if (colonists <= dead || dead < 0) {
        send_message2(planet->owner, ANNIHILATED, id, id, packet_owner);
        CALL(abandon_planet, ARG32(planet_far));
        return OBJECT_DELETE;
      }
      const int32_t defenses = (int32_t)(planet->installations_2 & DEFENSES_MASK);
      int32_t destroyed = mul32(defenses, kills) / ALL;
      if (destroyed == 0 && defenses != 0) destroyed = rand_below(DAMAGE_PER_DEFENSE) < kills;
      if (kills / DAMAGE_PER_DEFENSE > destroyed) destroyed = kills / DAMAGE_PER_DEFENSE;
      if (defenses < destroyed) destroyed = defenses;
      const uint16_t message = destroyed == 0 ? (resistance == 0 ? KILLED : KILLED_PARTLY_CAUGHT) : resistance == 0 ? KILLED_WITH_DEFENSES : KILLED_WITH_DEFENSES_PARTLY_CAUGHT;
      BP_LOCAL(uint16_ua, LAST_MESSAGE_AT) = message;
      send_message(planet->owner, message, id, id, ARG32((uint32_t)size), packet_owner, (uint16_t)dead, (uint16_t)destroyed, 0);
      planet->installations_2 = (planet->installations_2 & ~(uint32_t)DEFENSES_MASK) | (uint32_t)(defenses - destroyed);
      planet->surface_cargo[CARGO_COLONISTS] -= (uint32_t)dead;
      return OBJECT_DELETE;
    }
  }
  send_message(planet->owner, resistance > 0 ? CAUGHT : HARMLESS, planet->id, planet->id, packet_owner, ARG32((uint32_t)size), 0, 0, 0);
  return OBJECT_DELETE;
}

/* A mineral packet moves on. A new one goes half as far in the second phase; one that moved in the first phase does not move again. */
static enum ObjectOutcome move_packet(uint32_t at, uint16_t phase, bool *moved_any)
{
  enum { HAS_MOVED = 16384, HALF_A_YEAR = 50 };
  struct MapObject *packet = FAR_AT(struct MapObject, at);
  if ((packet->packet_target & PACKET_WARP_MASK) == 0 || (phase != 0 && (packet->packet_target & HAS_MOVED) != 0)) return OBJECT_KEEPS;
  if (packet->minerals[0] == 0 && packet->minerals[1] == 0 && packet->minerals[2] == 0) return OBJECT_DELETE;
  packet->packet_target |= HAS_MOVED;
  *moved_any = true;
  const int16_t warp = packet_speed(packet), speed = (int16_t)(phase != 0 ? warp * warp / 2 : warp * warp);
  int16_t distance;
  if (!object_step_toward(packet, planet_position(packet->packet_target & PACKET_TARGET_MASK), speed, &distance)) {
    if (phase == 0) return OBJECT_KEEPS;
    return CALL(wear_down_packet, ARG32(at), HALF_A_YEAR) != 0 ? OBJECT_GONE : OBJECT_KEEPS;
  }
  int16_t percent = MulDiv(distance, 100, speed); /* of a year */
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  if (phase != 0) percent /= 2;
  return CALL(wear_down_packet, ARG32(at), percent) != 0 ? OBJECT_GONE : packet_arrives(at);
}

/* move_map_objects: the packets move in both phases of the turn, the mystery trader in the first and the wormholes in the second.
 * Tag: 22:0x0f6e FUN_10a8_0f6e, FAR CDECL (phase: 0 or 1); no result. */
DECOMP(22, 0x0f6e, move_map_objects, FAR_CDECL)
void move_map_objects(uint16_t phase)
{
  enum { FRAME = 112 };
  FRAME_ENTER_REGS(FRAME, 2);
  bool moved_any = false;
  uint16_t n = 0;
  uint32_t at;
  while ((at = map_object_at(n)) != 0) {
    const uint8_t kind = map_object_kind(FAR_AT(struct MapObject, at)->owner_kind_bits);
    enum ObjectOutcome outcome = OBJECT_KEEPS;
    if (kind == MAPOBJ_KIND_WORMHOLE && phase != 0) move_wormhole(at);
    else if (kind == MAPOBJ_KIND_TRADER && phase == 0) outcome = move_trader(at, &moved_any);
    else if (kind == MAPOBJ_KIND_PACKET) outcome = move_packet(at, phase, &moved_any);
    if (outcome == OBJECT_DELETE) CALL(remove_map_object, ARG32(at));
    if (outcome == OBJECT_KEEPS) n++;
  }
  if (moved_any) CALL(retarget_all_waypoints);
  FRAME_LEAVE();
}

/* ---- 22:0x1f18 move_fleets ---- */

enum { STARGATE_WARP = 11, WARP_WITH_DANGER = 10, MADE_BY_VERSION = 7 /* Fleet.version */ };
/* Stack slots of move_fleets that a callee gets the address of, and one that is kept from fleet to fleet. */
enum {
  DISTANCE_AT = -42,                     /* fleet_hits_minefield: how far the fleet goes */
  FOUND_AT = -20, FOUND_PLANET_AT = -12, /* what find_nearest_object finds */
  JUMPING_FLEET_AT = -364, LOST_SHIPS_AT = -240,
  ENOUGH_FUEL_AT = -86                   /* had the fleet enough fuel? A fleet that takes a stargate finds the answer of the one before it here. */
};

/* Move the cargo of a fleet to the planet, because it cannot go through a stargate. */
static void unload_at_stargate(struct Fleet *fleet, struct Planet *planet)
{
  enum { MINERALS_UNLOADED = 236, COLONISTS_UNLOADED = 237, BOTH_UNLOADED = 238 };
  const uint32_t colonists = fleet->cargo[CARGO_COLONISTS], minerals = fleet->cargo[CARGO_IRONIUM] + fleet->cargo[CARGO_BORANIUM] + fleet->cargo[CARGO_GERMANIUM];
  for (uint16_t cargo = CARGO_IRONIUM; cargo <= CARGO_COLONISTS; cargo++) {
    planet->surface_cargo[cargo] += fleet->cargo[cargo];
    fleet->cargo[cargo] = 0;
  }
  for (uint16_t i = 0; i < 2; i++) { /* the owner of the fleet, and that of the planet */
    const uint16_t player = i == 0 ? fleet->owner : planet->owner, subject = i == 0 ? (uint16_t)(fleet->id | FLEET_SUBJECT_FLAG) : planet->id;
    if (i == 1 && player == fleet->owner) break;
    if (colonists != 0 && minerals != 0) send_message(player, BOTH_UNLOADED, subject, fleet->id, ARG32(colonists), ARG32(minerals), planet->id, 0);
    else if (colonists != 0) send_message(player, COLONISTS_UNLOADED, subject, fleet->id, ARG32(colonists), planet->id, 0, 0, 0);
    else if (minerals != 0) send_message(player, MINERALS_UNLOADED, subject, fleet->id, ARG32(minerals), planet->id, 0, 0, 0);
  }
}
/* The id of the planet at a place, or the number of planets. */
static uint16_t planet_index_at(uint32_t xy)
{
  uint16_t planet = 0;
  while ((int16_t)planet < (int16_t)g_planet_count_in_game && planet_position(planet) != xy) planet++;
  return planet;
}
/* A fleet goes through a stargate, from the one of the planet where it is, or with jump gates of its own; false = it cannot (a message says why). */
static bool fleet_enters_stargate(uint32_t at, const struct Waypoint *here, const struct Waypoint *goal)
{
  enum { NO_GATE = 0xffff, NAMES_PLANET = 0xffff /* in a place for a message: the other word is a planet id */ };
  enum { NO_GATE_HERE = 222, GATE_HERE_IS_FOREIGN = 230, NO_PLANET_THERE = 327, NO_GATE_THERE = 226, GATE_THERE_IS_FOREIGN = 229, HAS_COLONISTS = 350 };
  struct Fleet *fleet = FAR_AT(struct Fleet, at);
  const uint16_t owner = fleet->owner, id = fleet->id, subject = (uint16_t)(id | FLEET_SUBJECT_FLAG);
  g_ui_flags_a_maybe &= (uint8_t)~RADIATING_ENGINES;
  uint32_t place = waypoint_xy(here);
  struct Planet *start = NULL;
  uint16_t gate_here = NO_GATE;
  if (waypoint_target_kind(here) == OBJECT_PLANET) {
    place = (uint32_t)here->target_id << 16 | NAMES_PLANET;
    const uint32_t start_at = planet_by_id(here->target_id);
    start = FAR_AT(struct Planet, start_at);
    gate_here = CALL16(planet_stargate, ARG32(start_at));
  }
  const bool own_gates = gate_here == NO_GATE;
  if (own_gates && CALL16(fleet_has_jump_gates, ARG32(at)) == 0) {
    send_message(owner, NO_GATE_HERE, subject, id, ARG32(place), 0, 0, 0, 0);
    return false;
  }
  if (!own_gates && start->owner != owner && !is_friend(start->owner, owner)) {
    send_message(owner, GATE_HERE_IS_FOREIGN, subject, id, start->id, start->id, 0, 0, 0, 0);
    return false;
  }
  const uint32_t target = waypoint_xy(goal);
  const uint16_t goal_id = waypoint_target_kind(goal) == OBJECT_PLANET ? goal->target_id : planet_index_at(target);
  if (waypoint_target_kind(goal) != OBJECT_PLANET && (int16_t)goal_id >= (int16_t)g_planet_count_in_game) {
    send_message(owner, NO_PLANET_THERE, subject, id, ARG32(target), 0, 0, 0, 0);
    return false;
  }
  const uint32_t goal_at = planet_by_id(goal_id);
  const struct Planet *planet = FAR_AT(struct Planet, goal_at);
  const uint16_t gate_there = CALL16(planet_stargate, ARG32(goal_at));
  if (gate_there == NO_GATE) {
    send_message(owner, NO_GATE_THERE, subject, id, planet->id, NAMES_PLANET, goal_id, 0, 0, 0);
    return false;
  }
  if (planet->owner != owner && !is_friend(planet->owner, owner)) {
    send_message(owner, GATE_THERE_IS_FOREIGN, subject, id, planet->id, planet->id, planet->id, 0, 0, 0);
    return false;
  }
  if (!own_gates && player_race(owner) != PRIMARY_TRAIT_INTERSTELLAR_TRAVELER) {
    if ((int32_t)fleet->cargo[CARGO_COLONISTS] > 0 && start->owner != owner) {
      fleet_message2(owner, HAS_COLONISTS, id, id, start->id);
      return false;
    }
    unload_at_stargate(fleet, start);
  }
  const uint16_t distance = (uint16_t)to_int(fp80_from_f64(points_distance(waypoint_xy(here), target)));
  if (CALL16(apply_stargate_losses, ARG32(at), own_gates ? gate_there : gate_here, gate_there, distance) == 0) return false;
  fleet->flags &= (uint8_t)~FLEET_FLAG_STAYED;
  CALL(freeze_waypoints_aimed_at_fleet, ARG32(at));
  return true;
}

/* At warp 10 one ship in ten is lost, but not those with an engine made for it. False = the whole fleet is lost. */
static bool survives_warp_10(struct Fleet *fleet)
{
  enum { ITEM_INTERSPACE_10 = 7, ITEM_TRANS_STAR_10 = 9, ITEM_MIZER_SCOOP = 14 };
  enum { FLEET_DESTROYED = 225, ONE_SHIP_LOST = 223, SHIPS_LOST = 224 };
  const uint32_t designs = player_designs(fleet->owner);
  struct Fleet *left = &BP_LOCAL(struct Fleet, JUMPING_FLEET_AT), *lost = &BP_LOCAL(struct Fleet, LOST_SHIPS_AT);
  *left = *fleet;
  memset(lost, 0, sizeof *lost);
  bool all_lost = true;
  int16_t lost_ships = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
    if (left->ship_count[slot] != 0) {
      const uint8_t engine = design_of(designs, slot)->slots[0].item;
      const bool is_safe = engine == ITEM_INTERSPACE_10 || engine == ITEM_ENIGMA_PULSAR || engine == ITEM_TRANS_STAR_10 || engine == ITEM_MIZER_SCOOP || engine == ITEM_GALAXY_SCOOP;
      for (uint16_t n = is_safe ? 0 : fleet->ship_count[slot]; n != 0; n--) {
        if (rand_below(10) != 0) continue;
        lost_ships++;
        left->ship_count[slot]--;
        lost->ship_count[slot]++;
      }
    }
    if (fleet_ships(left, slot) > 0) all_lost = false;
  }
  if (all_lost) {
    fleet->flags |= FLEET_FLAG_EMPTY;
    fleet_message2(fleet->owner, FLEET_DESTROYED, fleet->id, fleet->id, 0);
    return false;
  }
  if (lost_ships > 0) {
    lost->owner = left->owner;
    lost->flags |= FLEET_FLAG_EMPTY;
    lost->version = MADE_BY_VERSION;
    CALL(split_fleet_buffers_maybe, bp_near(JUMPING_FLEET_AT), bp_near(LOST_SHIPS_AT));
    *fleet = *left;
    if (lost_ships == 1) fleet_message2(fleet->owner, ONE_SHIP_LOST, fleet->id, fleet->id, 0);
    else fleet_message2(fleet->owner, SHIPS_LOST, fleet->id, (uint16_t)lost_ships, fleet->id);
  }
  return true;
}

/* Engines that radiate kill colonists, unless the race likes radiation of 85 and more. */
static void radiation_kills_colonists(struct Fleet *fleet)
{
  enum { RADIATION = 2, TOLERABLE = 85, KILLED_BY_RADIATION = 116 };
  const struct Player *race = player_row(fleet->owner);
  const int16_t sum = (int16_t)(race->env_high[RADIATION] + race->env_low[RADIATION]);
  if (sum >= 2 * TOLERABLE || race->env_high[RADIATION] == -1) return;
  const int32_t percent = (TOLERABLE + 1 - sum / 2) >> 1, colonists = (int32_t)fleet->cargo[CARGO_COLONISTS];
  int32_t dead = mul32(colonists, percent) / 100;
  if (dead < 1) dead = 1;
  if (colonists < dead) dead = colonists;
  fleet_message2(fleet->owner, KILLED_BY_RADIATION, fleet->id, (uint16_t)dead, fleet->id);
  fleet->cargo[CARGO_COLONISTS] -= (uint32_t)dead;
}
/* Colonists of an alternate reality race die in space: three percent a year. */
static void travel_kills_colonists(struct Fleet *fleet)
{
  enum { SAFE = 10, KILLED_BY_WARP = 193 };
  const int32_t colonists = (int32_t)fleet->cargo[CARGO_COLONISTS];
  if (colonists <= SAFE || player_race(fleet->owner) != PRIMARY_TRAIT_ALTERNATE_REALITY) return;
  const int32_t dead = mul32(add32(colonists, SAFE + 1), 3) / 100;
  if (dead <= 0) return;
  fleet->cargo[CARGO_COLONISTS] -= (uint32_t)dead;
  send_message(fleet->owner, KILLED_BY_WARP, (uint16_t)(fleet->id | FLEET_SUBJECT_FLAG), ARG32((uint32_t)dead), fleet->id, 0, 0, 0, 0);
}

/* Can the fleet move at all this turn? The fleets of a player with a bad serial number refuse now and then; cheap engines may fail above warp 6. */
static bool fleet_starts(const struct Fleet *fleet, const struct Waypoint *goal, uint16_t pass)
{
  enum { REFUSES_TO_MOVE = 258, ENGINES_FAIL = 242 };
  if ((player_row(fleet->owner)->turn_flags & KEY_PROBLEM) != 0) {
    if (fleets_on_strike(fleet->owner)) return false;
    if (rand_below(4) == 0) {
      send_message2(fleet->owner, REFUSES_TO_MOVE, MSG_SUBJECT_PLAYERS, fleet->id, 0);
      return false;
    }
  }
  if (pass == 0 && waypoint_warp(goal) > 6 && waypoint_warp(goal) != STARGATE_WARP && player_trait(fleet->owner, RACE_TRAIT_CHEAP_ENGINES) && rand_below(10) == 0) {
    fleet_message2(fleet->owner, ENGINES_FAIL, fleet->id, fleet->id, 0);
    return false;
  }
  return true;
}
/* Note the direction of a move, and its warp. */
static void note_heading(struct Fleet *fleet, int16_t dx, int16_t dy, uint16_t warp)
{
  enum { MIDDLE = 127, HAS_MOVED = 16 };
  if (dx == 0 && dy == 0) return;
  while (abs16(dx) > MIDDLE || abs16(dy) > MIDDLE) {
    dx /= 2;
    dy /= 2;
  }
  fleet->heading[0] = (uint8_t)(dx + MIDDLE);
  fleet->heading[1] = (uint8_t)(dy + MIDDLE);
  fleet->last_move = (uint8_t)((fleet->last_move & 0xe0) | HAS_MOVED | warp);
}
/* A fleet without fuel goes on at the fastest warp that takes none. */
static void slow_down(uint32_t at, struct Waypoint *goal)
{
  enum { SLOWER = 139, NO_FUEL = 39 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  uint16_t warp = 0;
  do {
    warp++;
  } while (fleet_fuel_figure(at, warp, ANY_DISTANCE, FUEL_NEEDED) == 0 && warp < 10);
  if (warp > 1) {
    goal->flags = (uint16_t)((goal->flags & ~WAYPOINT_WARP_MASK) | (warp - 1) << WAYPOINT_WARP_SHIFT);
    fleet_message2(fleet->owner, SLOWER, fleet->id, fleet->id, (uint16_t)(warp - 1));
  } else {
    fleet_message2(fleet->owner, NO_FUEL, fleet->id, fleet->id, 0);
  }
}
static void scoop_fuel(uint32_t at, uint16_t warp, int32_t distance)
{
  enum { MOST_SHOWN = 32500, SCOOPS_MADE_FUEL = 243 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if ((int32_t)CALL(fleet_fuel_room, ARG32(at)) <= 0) return;
  const int32_t made = (int32_t)CALL(fleet_fuel_made, ARG32(at), warp, ARG32((uint32_t)distance));
  if (made <= 0) return;
  CALL(change_cargo, OBJECT_FLEET, fleet->id, CARGO_FUEL, ARG32((uint32_t)made), 0);
  fleet_message2(fleet->owner, SCOOPS_MADE_FUEL, fleet->id, fleet->id, (uint16_t)(made > MOST_SHOWN ? MOST_SHOWN : made));
}

/* What became of a fleet on its way through space. */
enum Travel { TRAVEL_STOPS /* nothing more to do for it */, TRAVEL_GOES_ON, TRAVEL_ARRIVES };
/* One fleet moves through space. One that follows another fleet waits for it: it moves in the later passes, a fifth of its way at a time until the other one has
 * done its move. */
static enum Travel travel(uint32_t at, uint16_t pass, struct Waypoint *goal, bool *all_done)
{
  struct Fleet *fleet = FAR_AT(struct Fleet, at);
  const struct Fleet *followed = pass > 0 ? FAR_AT(struct Fleet, fleet->next) : NULL; /* in the first pass there is something else in it */
  const uint32_t start = fleet->xy;
  if (pass > 0 && (goal->flags & WAYPOINT_KEEPS_PLACE) == 0) set_waypoint_xy(goal, followed->xy);
  const uint32_t target = waypoint_xy(goal);
  const int16_t warp = (int16_t)waypoint_warp(goal), year = (int16_t)(warp * warp);
  int32_t range = fleet_fuel_figure(at, ITS_WARP, ANY_DISTANCE, RANGE_WITH_FUEL);
  const bool enough_fuel = (int32_t)fleet->fuel >= fleet_fuel_figure(at, ITS_WARP, ANY_DISTANCE, FUEL_NEEDED);
  BP_LOCAL(uint16_ua, ENOUGH_FUEL_AT) = enough_fuel;
  if (enough_fuel && year >= range) range = year;
  int32_t move = year;
  if (pass == 0) {
    travel_kills_colonists(fleet);
    if (warp == WARP_WITH_DANGER && !survives_warp_10(fleet)) return TRAVEL_STOPS;
    if (waypoint_target_kind(goal) == OBJECT_FLEET) {
      fleet->next = fleet_by_id(goal->target_id);
      if (fleet->next != 0) {
        *all_done = false;
        fleet->flags &= (uint8_t)~FLEET_FLAG_HANDLED;
        fleet->chase_left = (uint16_t)year;
        fleet->chase_done = 0;
        fleet->chase_fuel = 0;
        return TRAVEL_STOPS;
      }
    }
  } else {
    const int16_t left = (int16_t)fleet->chase_left, fifth = (int16_t)((int16_t)(left + fleet->chase_done + 4) / 5);
    move = (followed->flags & FLEET_FLAG_HANDLED) != 0 || fifth > left ? left : fifth;
    range -= (int16_t)fleet->chase_done;
    if (range < 0) range = 0;
  }
  const double distance = points_distance(start, target);
  const int32_t whole_distance = to_int(fp80_add(fp80_from_f64(0.9999), fp80_from_f64(distance)));
  if (whole_distance <= move) move = whole_distance;
  int32_t fuel_used = 1;
  if (move > range) {
    fleet->fuel = 0;
    move = range;
  } else {
    if (pass > 0) fleet->fuel += fleet->chase_fuel; /* the fuel is worked out for the whole way again */
    const int32_t before = pass > 0 ? (int16_t)fleet->chase_done : 0;
    fuel_used = fleet_fuel_figure(at, ITS_WARP, move + before, FUEL_NEEDED);
    if (pass > 0) fleet->chase_fuel = (uint32_t)fuel_used;
    fleet->fuel -= (uint32_t)fuel_used;
    if ((int32_t)fleet->fuel < 0) fleet->fuel = 0;
  }
  bool out_of_fuel = false;
  if (fleet->fuel == 0 && fuel_used > 0 && !enough_fuel) {
    const bool gets_there = extF80_lt(fp80_from_f64(distance), fp80_sub(fp80_from_i32(move), fp80_from_f64(-0.99999)));
    if (!gets_there || range == 0) {
      slow_down(at, goal);
      out_of_fuel = true;
    }
  }
  if (range == 0) return TRAVEL_STOPS;
  fleet->flags &= (uint8_t)~FLEET_FLAG_STAYED;
  const int16_t dx = diff16((uint16_t)target, (uint16_t)start), dy = diff16((uint16_t)(target >> 16), (uint16_t)(start >> 16));
  note_heading(fleet, dx, dy, waypoint_warp(goal));
  const int32_t to_go = fp80_to_i32_ftol(fp80_sub(fp80_from_f64(distance), fp80_from_f64(0.99999)));
  BP_LOCAL(int16_ua, DISTANCE_AT) = (int16_t)(to_go <= move ? to_go : move);
  if (CALL16(fleet_hits_minefield, ARG32(at), bp_near(DISTANCE_AT), 0, 0) == 0) {
    fleet->chase_left = 0;
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) return TRAVEL_STOPS;
    if (BP_LOCAL(int16_ua, DISTANCE_AT) < to_go) move = BP_LOCAL(int16_ua, DISTANCE_AT);
  } else if (!out_of_fuel) {
    scoop_fuel(at, waypoint_warp(goal), to_go > move ? move : to_go);
  }
  if (to_go < move || to_go <= 0) return TRAVEL_ARRIVES;
  fleet->xy = step_toward(start, target, fp80_from_f64(fp80_to_f64(fp80_div(fp80_from_i32(move), fp80_from_f64(distance)))));
  fleet->planet_id = PLANET_NONE;
  if (pass > 0 && (int16_t)fleet->chase_left > 0) {
    fleet->chase_done = (uint16_t)(fleet->chase_done + move);
    fleet->chase_left = (uint16_t)(fleet->chase_left - move);
    if ((int16_t)fleet->chase_left > 0 && !out_of_fuel) {
      *all_done = false;
      fleet->flags &= (uint8_t)~FLEET_FLAG_HANDLED;
    }
  }
  return TRAVEL_GOES_ON;
}
/* A fleet that is at the wormhole it was sent to comes out at the other end. */
static void go_through_wormhole(uint32_t at, struct Waypoint *goal)
{
  struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (fleet->xy != waypoint_xy(goal) || waypoint_target_kind(goal) != OBJECT_MAP_OBJECT) return;
  const uint32_t hole_at = map_object_by_id(goal->target_id);
  if (hole_at == 0) return;
  struct MapObject *hole = FAR_AT(struct MapObject, hole_at);
  if (map_object_kind(hole->owner_kind_bits) != MAPOBJ_KIND_WORMHOLE) return;
  struct MapObject *other = FAR_AT(struct MapObject, map_object_by_id(hole->wormhole_partner));
  CALL(freeze_waypoints_aimed_at_fleet, ARG32(at));
  hole->traversed_mask |= player_bit(fleet->owner);
  other->traversed_mask |= player_bit(fleet->owner);
  other->seen_mask |= player_bit(fleet->owner);
  fleet->xy = other->xy;
  set_waypoint_xy(goal, other->xy);
}

/* One fleet in one pass. */
static void move_one_fleet(uint32_t at, uint16_t pass, bool *all_done)
{
  enum { FIND_PLANETS_HERE = 129, COLONISTS_AT_RISK = 1 };
  struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (pass == 0) {
    fleet->state_flags = 0;
    fleet->flags |= FLEET_FLAG_STAYED;
  }
  if ((fleet->flags & FLEET_FLAG_EMPTY) != 0 || (pass > 0 && (fleet->flags & FLEET_FLAG_HANDLED) != 0)) return;
  fleet->flags |= FLEET_FLAG_HANDLED;
  struct Waypoint *here = FLEET_WAYPOINT(fleet->waypoints, 0), *goal = FLEET_WAYPOINT(fleet->waypoints, 1);
  if (waypoint_task(here) == WAYPOINT_TASK_TRANSPORT || waypoint_task(here) == WAYPOINT_TASK_LAY_MINES) return; /* it is not done with that */
  if ((int16_t)fleet->waypoint_count <= 1 || waypoint_warp(goal) == 0 || !fleet_starts(fleet, goal, pass)) return;
  enum Travel result = TRAVEL_ARRIVES;
  if (waypoint_warp(goal) < STARGATE_WARP) result = travel(at, pass, goal, all_done);
  else if (!fleet_enters_stargate(at, here, goal)) return;
  if (result == TRAVEL_STOPS) return;
  if (result == TRAVEL_ARRIVES) {
    fleet->xy = waypoint_xy(goal);
    fleet->planet_id = waypoint_target_kind(goal) == OBJECT_PLANET ? goal->target_id : PLANET_NONE;
    if (pass > 0) FAR_AT(struct Fleet, fleet->next)->flags |= FLEET_FLAG_HANDLED;
  }
  if ((g_ui_flags_a_maybe & RADIATING_ENGINES) != 0 && (int32_t)fleet->cargo[CARGO_COLONISTS] > 0 && pass <= COLONISTS_AT_RISK) radiation_kills_colonists(fleet);
  go_through_wormhole(at, goal);
  if (fleet->planet_id == PLANET_NONE && CALL16(find_nearest_object, ARG32(fleet->xy), FIND_PLANETS_HERE, bp_near(FOUND_AT)) != 0)
    fleet->planet_id = BP_LOCAL(uint16_ua, FOUND_PLANET_AT);
  set_waypoint_xy(here, fleet->xy);
  here->target_id = fleet->planet_id;
  here->flags = (uint16_t)((here->flags & ~WAYPOINT_TARGET_MASK) | (fleet->planet_id == PLANET_NONE ? WAYPOINT_TARGET_SPACE : WAYPOINT_TARGET_PLANET));
  if (BP_LOCAL(uint16_ua, ENOUGH_FUEL_AT) == 0) return;
  /* It had enough for the whole way; rounding must not leave it without. */
  const int32_t needed = fleet_fuel_figure(at, ITS_WARP, ANY_DISTANCE, FUEL_NEEDED);
  if ((int32_t)fleet->fuel >= needed) return;
  fleet->fuel = (int32_t)fleet_max_fuel(at) > needed ? (uint32_t)needed : fleet_max_fuel(at);
}

/* move_fleets: every fleet moves a year on its way. Fleets that follow others need more passes, at most 11.
 * Tag: 22:0x1f18 FUN_10a8_1f18, FAR CDECL (); no result. */
DECOMP(22, 0x1f18, move_fleets, FAR_CDECL)
void move_fleets(void)
{
  enum { FRAME = 364, PASSES = 11 };
  FRAME_ENTER_REGS(FRAME, 2);
  bool all_done = (int16_t)g_fleet_count <= 0;
  if (!all_done) {
    for (uint16_t pass = 0; !all_done && pass < PASSES; pass++) {
      all_done = true;
      uint32_t at;
      for (uint16_t n = 0; (at = fleet_at(n)) != 0; n++) move_one_fleet(at, pass, &all_done);
    }
    CALL(update_fleet_waypoints);
  }
  FRAME_LEAVE();
}

/* ---- 22:0x30b6 fleet_hits_minefield ---- */

/* Tables in the code segment, by mine type: the chance of a hit for each light year and warp too fast, in thousandths; the least damage for a fleet and the damage
 * for each engine (each for ships without and with a ram scoop); and the warp that is safe. */
enum { MINE_TABLES = 3694, HIT_CHANCE = 0, FLEET_DAMAGE = 3, SHIP_DAMAGE = 9, SAFE_WARP = 15 };
static int16_t mine_table(uint16_t n) { return *FAR_REC(int16_ua, SEG_SEL(22), (uint16_t)(MINE_TABLES + n * sizeof(uint16_t))); }

enum { MINE_TYPES = 3, MAX_CROSSINGS = 8 };

/* The parts of the course (distance along the segment, in whole units) that lie inside the enemy fields, per field
 * type: sorted, merged intervals [lo, hi]. */
struct MineCrossings {
  uint16_t count[MINE_TYPES];
  int16_t lo[MINE_TYPES][MAX_CROSSINGS];
  int16_t hi[MINE_TYPES][MAX_CROSSINGS];
};

/* Adds the interval [t_in, t_out] to the list of `type`, keeping it sorted and merging the intervals that touch it
 * (a gap of one unit still counts as touching); a ninth interval is dropped. */
static void mine_crossing_add(struct MineCrossings *c, uint16_t type, int16_t t_in, int16_t t_out)
{
  int16_t *lo = c->lo[type], *hi = c->hi[type];
  uint16_t at = 0;
  /* the first interval that ends at or after the start of the new one */
  if ((int16_t)c->count[type] > 0) {
    do {
      if (t_in <= hi[at]) break;
      at++;
    } while ((int16_t)c->count[type] > (int16_t)at);
  }
  if (c->count[type] == at) { /* behind all of them */
    if ((int16_t)at >= MAX_CROSSINGS) return;
    lo[at] = t_in;
    hi[at] = t_out;
    c->count[type]++;
    return;
  }
  if ((int16_t)(uint16_t)(lo[at] - 1) > t_out) { /* in front of interval `at`, not touching it */
    if ((int16_t)c->count[type] >= MAX_CROSSINGS) return;
    for (uint16_t i = c->count[type]; i > at; i--) {
      lo[i] = lo[i - 1];
      hi[i] = hi[i - 1];
    }
    lo[at] = t_in;
    hi[at] = t_out;
    c->count[type]++;
    return;
  }
  /* it touches interval `at`: widen that one, then swallow the following intervals that start inside it */
  if (lo[at] > t_in) lo[at] = t_in;
  if (hi[at] >= t_out) return;
  hi[at] = t_out;
  uint16_t next = (uint16_t)(at + 1);
  if ((int16_t)c->count[type] > (int16_t)next) {
    do {
      if (t_out < lo[next]) break;
      next++;
    } while ((int16_t)c->count[type] > (int16_t)next);
  }
  if (hi[next - 1] > t_out) hi[at] = hi[next - 1];
  for (uint16_t i = next; i < c->count[type]; i++) {
    lo[at + 1 + (i - next)] = lo[i];
    hi[at + 1 + (i - next)] = hi[i];
  }
  c->count[type] = (uint16_t)(c->count[type] + (uint16_t)((at + 1) - next));
}

static bool has_ram_scoop(const struct ShipDesign *design)
{
  enum { ENGINE_FUEL_AT_WARP_5 = 62 }; /* in the record of an engine: a scoop needs none */
  return *FAR_AT(uint16_ua, CALL(engine_by_number, design->slots[0].item) + ENGINE_FUEL_AT_WARP_5) == 0;
}
/* Map object n when it is a minefield that a player has to fear, else NULL. */
static struct MapObject *hostile_minefield(uint16_t n, uint16_t player)
{
  struct MapObject *field = FAR_AT(struct MapObject, map_object_at(n));
  const uint16_t owner = map_object_owner(field->owner_kind_bits);
  return owner != player && map_object_kind(field->owner_kind_bits) == MAPOBJ_KIND_MINEFIELD && !is_friend(owner, player) ? field : NULL;
}

/* Stack slots of fleet_hits_minefield whose address a callee gets. */
enum {
  ENTRY_AT = -50, EXIT_AT = -48,        /* where the course enters and leaves a field */
  HIT_PLACE_AT = -58,
  SALVAGE_AT = -70,                     /* far pointer to the salvage of the lost ships */
  DAMAGED_FLEET_AT = -336, LOSSES_AT = -460 /* the fleet, and a fleet of the ships it loses */
};

/* Find where a fleet that goes too fast hits a mine: each light year inside the fields is rolled for, in order, each type for itself.
 * The result is the distance, or NO_HIT; *type becomes the type of the mines. */
enum { NO_HIT = -1 };
static int16_t first_hit(const struct MineCrossings *crossings, uint16_t warp, uint16_t safe_bonus, uint16_t *type)
{
  uint16_t used[MINE_TYPES] = {0, 0, 0};
  for (;;) {
    int16_t start = 10000;
    uint16_t next = MINE_TYPES;
    for (uint16_t t = 0; t < MINE_TYPES; t++) {
      if (used[t] >= crossings->count[t] || crossings->lo[t][used[t]] >= start) continue;
      start = crossings->lo[t][used[t]];
      next = t;
    }
    if (next == MINE_TYPES) return NO_HIT;
    const int16_t length = diff16((uint16_t)crossings->hi[next][used[next]], (uint16_t)start);
    const int16_t too_fast = (int16_t)(warp - mine_table((uint16_t)(SAFE_WARP + next)) - safe_bonus);
    const int16_t chance = (int16_t)(too_fast * mine_table((uint16_t)(HIT_CHANCE + next)));
    for (int16_t i = 0; too_fast > 0 && i < length; i++) {
      if ((int16_t)rand_below(1000) >= chance) continue;
      *type = next;
      return (int16_t)(start + i);
    }
    used[next]++;
  }
}

/* What the mines did. */
struct MineDamage {
  uint16_t victims[FLEET_DESIGN_SLOTS], victim_count; /* the design slots that were hit */
  uint16_t killed;                                    /* ships */
  uint32_t total;
};
/* The mines damage or destroy the ships of a fleet, design by design. False = nothing happened (only for a given field). */
static bool damage_fleet(struct Fleet *fleet, const struct MapObject *given, uint16_t type, int32_t total_ships, bool scoops, struct MineDamage *result)
{
  enum { HULL_MINI_MINE_LAYER = 27, HULL_SUPER_MINE_LAYER = 28, SMALL_FLEET = 5, ALL_SHIPS = 100 /* percent */, FULL_DAMAGE = 500 };
  const int16_t for_each_engine = mine_table((uint16_t)(SHIP_DAMAGE + type * 2 + scoops));
  if (for_each_engine == 0) return true;
  const uint32_t designs = player_designs(fleet->owner);
  int16_t extra = (int16_t)(mine_table((uint16_t)(FLEET_DAMAGE + type * 2 + scoops)) - (int16_t)(for_each_engine * (int16_t)total_ships)); /* only for the first design */
  if (total_ships >= SMALL_FLEET || extra < 0) extra = 0;
  struct Fleet *left = &BP_LOCAL(struct Fleet, DAMAGED_FLEET_AT), *lost = &BP_LOCAL(struct Fleet, LOSSES_AT);
  *left = *fleet;
  memset(lost, 0, sizeof *lost);
  lost->owner = left->owner;
  lost->flags |= FLEET_FLAG_EMPTY;
  lost->version = MADE_BY_VERSION;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
    const int32_t ships = fleet_ships(fleet, slot);
    if (ships <= 0) continue;
    const struct ShipDesign *design = design_of(designs, slot);
    if (given != NULL && map_object_owner(given->owner_kind_bits) == fleet->owner && (design->hull == HULL_MINI_MINE_LAYER || design->hull == HULL_SUPER_MINE_LAYER)) continue;
    result->victims[result->victim_count++] = slot;
    const int32_t shields = mul32((int32_t)CALL(design_shield_strength, ARG32(player_ship_design(fleet->owner, slot)), fleet->owner), ships);
    const int32_t damage = mul32(add32(mul32(ships, for_each_engine), extra), design->slots[0].count);
    result->total += (uint32_t)damage;
    const int32_t hurt_ships = (int32_t)(fleet->damage[slot] & FLEET_DAMAGE_PCT_MASK) * ships / 100;
    const int32_t before = mul32(mul32(hurt_ships, design->strength), fleet->damage[slot] >> FLEET_DAMAGE_SHIFT) / FULL_DAMAGE;
    const int32_t absorbed = damage >> 1 <= shields ? damage >> 1 : shields; /* at most half of it */
    const int32_t for_each_ship = add32(sub32(before, absorbed), damage) / ships;
    extra = 0;
    if (design->strength < for_each_ship) {
      result->killed = (uint16_t)(result->killed + ships);
      lost->ship_count[slot] = (uint16_t)ships;
      left->ship_count[slot] = 0;
    } else {
      const uint16_t level = (uint16_t)((uint16_t)(mul32(for_each_ship, FULL_DAMAGE) / design->strength) << FLEET_DAMAGE_SHIFT);
      left->damage[slot] = (uint16_t)((level == 0 ? 1 << FLEET_DAMAGE_SHIFT : level) | ALL_SHIPS);
    }
  }
  if (given != NULL && result->total == 0) return false;
  const bool destroyed = (int16_t)result->killed == total_ships;
  if (!destroyed) CALL(split_fleet_buffers_maybe, bp_near(DAMAGED_FLEET_AT), bp_near(LOSSES_AT));
  *fleet = *left;
  if (destroyed) fleet->flags |= FLEET_FLAG_EMPTY;
  return true;
}
/* The cargo of lost ships becomes salvage, added to what is at that place already. */
static void leave_salvage(uint32_t at)
{
  uint32_t object, salvage = 0;
  for (uint16_t n = 0; salvage == 0 && (object = map_object_at(n)) != 0; n++) {
    const struct MapObject *o = FAR_AT(struct MapObject, object);
    if (o->xy == BP_LOCAL(uint32_ua, HIT_PLACE_AT) && map_object_kind(o->owner_kind_bits) == MAPOBJ_KIND_PACKET && (o->packet_target & PACKET_WARP_MASK) == 0) salvage = object;
  }
  BP_LOCAL(uint32_ua, SALVAGE_AT) = salvage;
  CALL(add_salvage, bp_near(SALVAGE_AT), ARG32(at + offsetof(struct Fleet, cargo)), fleet_id_owner(BP_LOCAL(struct Fleet, DAMAGED_FLEET_AT).id), bp_near(HIT_PLACE_AT));
}
/* The minefield of the right type whose edge is nearest to the hit. */
static uint32_t field_that_hit(uint16_t player, uint16_t type)
{
  const uint32_t hit = BP_LOCAL(uint32_ua, HIT_PLACE_AT);
  int32_t nearest = 100000000;
  uint32_t found = 0;
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    const struct MapObject *field = hostile_minefield(n, player);
    if (field == NULL || field->mine_type != type) continue;
    const int32_t edge = sub32(squared_length(diff16(field->x, (uint16_t)hit), diff16(field->y, (uint16_t)(hit >> 16))), field->mine_count);
    if (edge >= nearest) continue;
    nearest = edge;
    found = map_object_at(n);
  }
  return found;
}
/* A space demolition race learns the designs that hit its mines. */
static void field_owner_learns(const struct Fleet *fleet, uint16_t mine_owner, const struct MineDamage *damage)
{
  if (player_race(mine_owner) != PRIMARY_TRAIT_SPACE_DEMOLITION) return;
  const uint32_t designs = player_designs(fleet->owner);
  for (uint16_t slot = 0; damage->victim_count == 0 && slot < FLEET_DESIGN_SLOTS; slot++)
    if (fleet_ships(fleet, slot) > 0) design_seen_by(design_of(designs, slot), player_bit(mine_owner));
  for (uint16_t i = 0; i < damage->victim_count; i++) design_seen_by(design_of(designs, damage->victims[i]), player_bit(mine_owner));
}
/* Messages about the hit to the owner of the fleet (not when the field is his own) and to that of the field. */
static void report_mine_hit(const struct Fleet *fleet, const struct MapObject *field, bool given, uint16_t type, uint16_t killed, uint16_t damage, int32_t total_ships)
{
  enum { STOPPED = 197, DAMAGED, SHIPS_LOST, DESTROYED_WITH_SALVAGE, FIELD_STOPPED, FIELD_DAMAGED, FIELD_KILLED, FIELD_DESTROYED };
  enum { DESTROYED = 351, DAMAGED_BY_BLAST, SHIPS_LOST_BY_BLAST, DESTROYED_BY_OWN_BLAST, BLAST_DAMAGED, BLAST_KILLED };
  const uint16_t owner = fleet->owner, mine_owner = map_object_owner(field->owner_kind_bits), id = (uint16_t)(fleet->id | FLEET_SUBJECT_FLAG);
  const bool own_field = mine_owner == owner;
  const uint32_t place = BP_LOCAL(uint32_ua, HIT_PLACE_AT), salvage = BP_LOCAL(uint32_ua, SALVAGE_AT);
  if (damage == 0) {
    if (!own_field) send_message(owner, STOPPED, id, id, mine_owner, type, ARG32(place), 0, 0);
    send_message(mine_owner, FIELD_STOPPED, id, id, type, ARG32(place), 0, 0, 0);
  } else if (killed == 0) {
    if (!own_field) send_message(owner, given ? DAMAGED_BY_BLAST : DAMAGED, id, id, mine_owner, type, ARG32(place), damage, 0);
    send_message(mine_owner, given ? BLAST_DAMAGED : FIELD_DAMAGED, id, id, type, ARG32(place), damage, 0, 0);
  } else if ((int16_t)killed < total_ships) {
    if (!own_field) send_message(owner, given ? SHIPS_LOST_BY_BLAST : SHIPS_LOST, id, id, mine_owner, type, ARG32(place), damage, killed);
    send_message(mine_owner, given ? BLAST_KILLED : FIELD_KILLED, id, id, type, ARG32(place), damage, killed, 0);
  } else {
    const uint32_t lost = bp_far(LOSSES_AT);
    FAR_AT(struct Fleet, lost)->id = fleet->id;
    const uint16_t subject = salvage != 0 ? FAR_AT(struct MapObject, salvage)->id_kind : field->id_kind;
    if (!own_field) {
      const uint16_t name = CALL16(fleet_name_code, ARG32(lost));
      if (salvage != 0) send_message(owner, DESTROYED_WITH_SALVAGE, MSG_SUBJECT_MAP_OBJECT, subject, name, mine_owner, type, ARG32(place), 0);
      else send_message(owner, DESTROYED, MSG_SUBJECT_NONE, name, mine_owner, type, ARG32(place), 0, 0);
    }
    if (salvage == 0 && own_field) {
      const uint16_t name = CALL16(fleet_name_code, ARG32(lost));
      send_message(mine_owner, DESTROYED_BY_OWN_BLAST, MSG_SUBJECT_NONE, name, type, ARG32(place), 0, 0, 0);
    } else {
      send_message(mine_owner, FIELD_DESTROYED, MSG_SUBJECT_MAP_OBJECT, subject, fleet->id, type, ARG32(place), 0, 0);
    }
  }
}
/* The mines that blew up are gone: a twentieth of the field, at least 10, but of a big field a hundredth. */
static void shrink_minefield(uint32_t at, uint16_t player)
{
  enum { BIG_LOSS = 50, LEAST_LOSS = 10 };
  struct MapObject *field = FAR_AT(struct MapObject, at);
  int32_t loss = field->mine_count / 20;
  if (loss > BIG_LOSS) loss = field->mine_count / 100 < BIG_LOSS ? BIG_LOSS : field->mine_count / 100;
  else if (loss < LEAST_LOSS) loss = LEAST_LOSS;
  if (field->mine_count > loss) {
    field->mine_count -= loss;
    field->seen_by_mask |= player_bit(player);
    field->known_to_mask |= player_bit(player);
  } else {
    CALL(remove_map_object, ARG32(at));
  }
}

/* fleet_hits_minefield: does a fleet hit mines on its way to the next waypoint, and what is left of it? With a given field (one that its owner blows up) it
 * is hit for certain.
 * Tag: 22:0x30b6 FUN_10a8_30b6, FAR CDECL (fleet: far pointer, distance: near pointer, becomes the way up to the hit, field: far pointer or 0);
 * AX = 1 when nothing happened, 0 when it was hit (or the given field did no damage). */
DECOMP(22, 0x30b6, fleet_hits_minefield, FAR_CDECL)
uint16_t fleet_hits_minefield(uint32_t fleet_at, uint16_t distance_at, uint32_t given_at)
{
  enum { FRAME = 558, LEAST_SAFE_WARP = 3, FASTEST = 10, MOST_SHOWN = 32760 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  const struct MapObject *given = given_at != 0 ? FAR_AT(struct MapObject, given_at) : NULL;
  const uint16_t owner = fleet->owner, race = player_race(owner);
  const uint16_t safe_bonus = race == PRIMARY_TRAIT_SPACE_DEMOLITION ? 2 : race == PRIMARY_TRAIT_SUPER_STEALTH ? 1 : 0;
  BP_LOCAL(uint32_ua, SALVAGE_AT) = 0;
  const uint32_t start = fleet->xy, end = given != NULL ? 0 : waypoint_xy(FLEET_WAYPOINT(fleet->waypoints, 1));
  uint16_t type = given != NULL ? given->mine_type : 0;
  int16_t hit_distance = 0;
  uint16_t warp = LEAST_SAFE_WARP;
  struct MineCrossings crossings = {0};
  if (given == NULL) {
    const int16_t distance = NEAR_AT(int16_ua, distance_at);
    while (warp < FASTEST && warp * warp < (int16_t)(distance - 1)) warp++;
    if (LEAST_SAFE_WARP + safe_bonus >= warp || start == end) {
      FRAME_LEAVE();
      return 1;
    }
    for (uint16_t n = 0; n < g_map_object_count; n++) {
      const struct MapObject *field = hostile_minefield(n, owner);
      if (field == NULL) continue;
      if (CALL16(route_in_circle, ARG32(start), ARG32(end), ARG32(field->xy), ARG32((uint32_t)field->mine_count), distance, bp_near(ENTRY_AT), bp_near(EXIT_AT)) == 0) continue;
      mine_crossing_add(&crossings, field->mine_type, BP_LOCAL(int16_ua, ENTRY_AT), BP_LOCAL(int16_ua, EXIT_AT));
    }
    if (crossings.count[0] + crossings.count[1] + crossings.count[2] == 0) {
      FRAME_LEAVE();
      return 1;
    }
  }
  int32_t total_ships = 0;
  bool scoops = false;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
    if (fleet_ships(fleet, slot) <= 0) continue;
    total_ships += fleet_ships(fleet, slot);
    if (has_ram_scoop(design_of(player_designs(owner), slot))) scoops = true;
  }
  if (given == NULL) {
    hit_distance = first_hit(&crossings, warp, safe_bonus, &type);
    if (hit_distance == NO_HIT) {
      FRAME_LEAVE();
      return 1;
    }
  }
  struct MineDamage damage = {.killed = 0};
  if (!damage_fleet(fleet, given, type, total_ships, scoops, &damage)) {
    FRAME_LEAVE();
    return 0;
  }
  uint32_t field_at = given_at;
  if (given == NULL) {
    const int16_t dx = diff16((uint16_t)end, (uint16_t)start), dy = diff16((uint16_t)(end >> 16), (uint16_t)(start >> 16));
    const int16_t length = to_int(fp80_add(crt_sqrt_34_0d68(fp80_from_i32(squared_length(dx, dy))), fp80_from_f64(0.5)));
    const uint16_t x = (uint16_t)(MulDiv(dx, hit_distance, length) + (uint16_t)start), y = (uint16_t)(MulDiv(dy, hit_distance, length) + (uint16_t)(start >> 16));
    BP_LOCAL(uint32_ua, HIT_PLACE_AT) = (uint32_t)y << 16 | x;
    if (damage.killed != 0) leave_salvage(fleet_at);
    field_at = field_that_hit(owner, type);
  } else {
    BP_LOCAL(uint32_ua, HIT_PLACE_AT) = given->xy;
  }
  const struct MapObject *field = FAR_AT(struct MapObject, field_at);
  field_owner_learns(fleet, map_object_owner(field->owner_kind_bits), &damage);
  report_mine_hit(fleet, field, given != NULL, type, damage.killed, (uint16_t)((int32_t)damage.total > MOST_SHOWN ? MOST_SHOWN : damage.total), total_ships);
  if (given == NULL) {
    shrink_minefield(field_at, owner);
    NEAR_AT(int16_ua, distance_at) = hit_distance;
  }
  fleet->flags |= FLEET_FLAG_HURT;
  FRAME_LEAVE();
  return 0;
}

/* ---- 22:0x0000 generate_turn ---- */

/* Strings in the data segment. */
enum {
  DS_BACKUP_FOLDER = 22321,                                       /* the name of the backup folder; empty = no such folder */
  DS_EXT_HST = 2448, /* hst */ DS_X_N = 2452, /* %s.x%d */ DS_DOT_X_N = 2459 /* .x%d */, DS_DOT_HST = 2464, DS_DOT_HST_BACKUP = 2469 /* both .hst */
};
/* The progress bar (out of 1000) during the turn. */
enum {
  PROGRESS_LOAD = 360, PROGRESS_TABLES_READY = 370, PROGRESS_ORDERS = 60 /* for all players */, PROGRESS_ORDERS_READ = 440, PROGRESS_RACES = 530, PROGRESS_MOVEMENT = 550,
  PROGRESS_PRODUCTION = 650, PROGRESS_PLANETS = 700, PROGRESS_SECOND_MAP_OBJECTS = 750, PROGRESS_FUEL = 770, PROGRESS_AFTER_TURN = 850, PROGRESS_AFTER_ESTIMATES = 852,
  PROGRESS_SCORES = 854, PROGRESS_BACKUP = 856, PROGRESS_BACKUP_SPAN = 17, PROGRESS_WRITE = 875, PROGRESS_WRITE_SPAN = 122, PROGRESS_FILES_WRITTEN = 998, PROGRESS_DONE = 1000
};
/* Stack slots of generate_turn whose address a callee gets. */
enum { CATCH_BUFFER_AT = -74, BACKUP_PATH_AT = -350, ATTACK_AT = -32, DEFENSE_AT = -30, SPEED_AT = -22 };

static void show_progress(uint16_t position) { CALL(set_progress, position); }
/* The share of a progress step that each of the players and the host file gets. */
static uint16_t progress_share(uint16_t step) { return (uint16_t)((int16_t)step / (int16_t)(g_player_count + 1)); }
enum { TURN_HEAP = 6 };
static uint32_t turn_alloc(uint16_t size) { return CALL(heap_alloc, size, TURN_HEAP); }
static void turn_free(uint32_ua *block)
{
  CALL(heap_free, ARG32(*block), TURN_HEAP);
  *block = 0;
}
static bool file_exists(uint16_t path) { return CALL16(crt_access, path, 0) != 0xffff; }
/* A string in the data segment (the stack is in it too). */
static void *ds_text(uint16_t at) { return LINN(at); }

/* ---- loading ---- */

/* Files from an older version have no player number in Player.record_flags: when none of the players has one, the players are numbered. */
static void number_players_of_old_file(void)
{
  enum { NEW_VERSION = 61440 /* any of these bits */, PLAYER_NUMBER_MASK = 248, PLAYER_NUMBER_SHIFT = 3 };
  if ((g_file_version & NEW_VERSION) != 0) return;
  uint16_t player = 0;
  for (; (int16_t)player < (int16_t)g_player_count; player++)
    if ((player_row(player)->record_flags & PLAYER_NUMBER_MASK) != 0) break;
  if (player != g_player_count) return;
  for (player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    struct Player *row = player_row(player);
    row->record_flags = (uint8_t)((row->record_flags & ~PLAYER_NUMBER_MASK) | ((player << PLAYER_NUMBER_SHIFT) & PLAYER_NUMBER_MASK));
  }
}

/* The work tables of the turn. */
static void allocate_turn_tables(void)
{
  enum { LANDINGS_SIZE = 12000, TRANSFERS_SIZE = 25000 };
  g_landings = turn_alloc(LANDINGS_SIZE);
  g_foreign_transfers = turn_alloc(TRANSFERS_SIZE);
  const uint16_t size = (uint16_t)(g_planet_count_in_game * sizeof(uint16_t));
  g_planet_scrap_resources = turn_alloc(size);
  memset(LIN(g_planet_scrap_resources), 0, size);
  g_player_key_table = turn_alloc((uint16_t)(g_player_count * sizeof(struct OrdersKey)));
}
static void release_turn_tables(void)
{
  turn_free((uint32_ua *)&g_planet_scrap_resources);
  turn_free((uint32_ua *)&g_player_key_table);
  turn_free((uint32_ua *)&g_landings);
  turn_free((uint32_ua *)&g_foreign_transfers);
}

enum { NO_KEY = -1 };
/* Read the orders file of every player and carry them out. False when a file
 * cannot be read (after the message box). */
static bool read_orders_files(void)
{
  enum { CANNOT_READ_ORDERS = 1 };
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    push16((uint16_t)(player + 1));
    push32(ds_far(DS_GAME_FILE_NAME));
    _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(DS_X_N), MK_FP(rt_ss, rt_sp));
    drop_words(3);
    g_current_player = player;
    orders_key(player)->key = (uint32_t)NO_KEY;
    if (CALL16(load_orders, DS_TEXT_BUFFER) != 0 && CALL16(replay_orders) == 0) {
      CALL(show_message, CANNOT_READ_ORDERS, MB_ICONHAND);
      return false;
    }
    show_progress((uint16_t)(MulDiv(PROGRESS_ORDERS, (int16_t)(player + 1), (int16_t)g_player_count) + PROGRESS_TABLES_READY));
  }
  return true;
}

/* A player whose orders file is looked at: he is not marked as having none and is not a computer player. */
static bool player_expects_orders(uint16_t player)
{
  return (player_row(player)->turn_flags & NO_ORDERS_EXPECTED) == 0 && (player_row(player)->status_flags & PLAYER_STATUS_COMPUTER) == 0;
}
/* Look at the serial numbers in the orders files: a player whose number is not a real one has a problem, and so have two players with the same number from
 * different computers. */
static void check_orders_keys(void)
{
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    struct Player *row = player_row(player);
    const struct OrdersKey *mine = orders_key(player);
    const bool expected = player_expects_orders(player) && !(player == 0 && (g_ui_flags_b_maybe & REPEATABLE_TURN) != 0);
    if (expected && mine->key == (uint32_t)NO_KEY) continue;
    row->turn_flags &= (uint16_t)~KEY_PROBLEM;
    if (!expected) continue;
    if (CALL16(is_serial_number, ARG32(mine->key)) == 0) {
      row->turn_flags |= KEY_PROBLEM;
      continue;
    }
    for (uint16_t earlier = 0; earlier < player; earlier++) {
      const struct OrdersKey *other = orders_key(earlier);
      if (!player_expects_orders(earlier) || other->key != mine->key || memcmp(mine->proof, other->proof, sizeof mine->proof) == 0) continue;
      player_row(earlier)->turn_flags |= KEY_PROBLEM;
      row->turn_flags |= KEY_PROBLEM;
    }
  }
}
/* Tell the players with a problem; every eighth year nothing of theirs moves. */
static void report_orders_key_problems(void)
{
  enum { USURPER = 256, SAME_AS_OTHER, STRIKE = 259 };
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    if ((player_row(player)->turn_flags & KEY_PROBLEM) == 0) continue;
    const uint16_t other = CALL16(find_player_key_conflict, player);
    send_message2(player, other == NO_PLAYER ? USURPER : SAME_AS_OTHER, MSG_SUBJECT_PLAYERS, other, 0);
    if (fleets_on_strike(player)) send_message2(player, STRIKE, MSG_SUBJECT_PLAYERS, 0, 0);
  }
}

/* The first slot of a ship design must hold an engine. */
static void repair_design_first_slots(void)
{
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
      struct ShipDesign *design = design_of(player_designs(player), slot);
      if ((design->flags & DESIGN_FLAG_FREE) != 0 || design->slots[0].category == PARTS_ENGINES) continue;
      design->slots[0].category = PARTS_ENGINES;
      design->slots[0].item = 1;
      if (design->slots[0].count < 1) design->slots[0].count = 1;
    }
  }
}

/* ---- fleets that follow fleets ---- */

/* Is the only waypoint of a fleet another fleet? */
static bool only_follows_fleet(const struct Fleet *fleet)
{
  return fleet->waypoint_count == 1 && waypoint_target_kind(FLEET_WAYPOINT(fleet->waypoints, 0)) == OBJECT_FLEET;
}
/* Note which fleets follow a fleet; is there one? */
static bool mark_followers(void)
{
  bool any = false;
  uint32_t at;
  for (uint16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    fleet->flags &= (uint8_t) ~(FLEET_FLAG_HURT | FOLLOWS_FLEET);
    if (!only_follows_fleet(fleet)) continue;
    any = true;
    fleet->flags |= FOLLOWS_FLEET;
  }
  return any;
}
/* A follower gets a second waypoint: that of the fleet it follows, but with its own orders. */
static void take_route_of(struct Fleet *fleet, const struct Fleet *followed)
{
  if (FAR_AT(struct ListHeader, fleet->waypoints)->capacity <= 1) fleet->waypoints = CALL(typed_array_resize, ARG32(fleet->waypoints), 2);
  struct Waypoint *second = FLEET_WAYPOINT(fleet->waypoints, 1);
  *second = *FLEET_WAYPOINT(followed->waypoints, 1);
  memcpy(second->cargo_orders, FLEET_WAYPOINT(fleet->waypoints, 0)->cargo_orders, sizeof second->cargo_orders);
  fleet->waypoint_count = 2;
  FAR_AT(struct ListHeader, fleet->waypoints)->count = 2;
}
/* The followers take the route of the fleet they follow; one that follows a follower gets it in a later pass. */
static void resolve_followers(void)
{
  enum { PASSES = 8, LEADER_DOES_NOT_MOVE = 312 };
  bool changed = true;
  for (uint16_t pass = 0; pass < PASSES && changed; pass++) {
    changed = false;
    uint32_t at;
    for (uint16_t n = 0; (at = fleet_at(n)) != 0; n++) {
      struct Fleet *fleet = FAR_AT(struct Fleet, at);
      if ((fleet->flags & FOLLOWS_FLEET) == 0 || fleet->waypoint_count != 1) continue;
      if (!only_follows_fleet(fleet)) {
        fleet->flags &= (uint8_t)~FOLLOWS_FLEET;
        continue;
      }
      const uint32_t followed_at = fleet_by_id(FLEET_WAYPOINT(fleet->waypoints, 0)->target_id);
      const struct Fleet *followed = FAR_AT(struct Fleet, followed_at);
      if (followed_at == 0 || (followed->waypoint_count == 1 && !only_follows_fleet(followed))) {
        send_message(fleet->owner, LEADER_DOES_NOT_MOVE, (uint16_t)(fleet->id | FLEET_SUBJECT_FLAG), fleet->id, 0, 0, 0, 0, 0, 0);
        fleet->flags &= (uint8_t)~FOLLOWS_FLEET;
      } else if (followed->waypoint_count != 1) {
        changed = true;
        take_route_of(fleet, followed);
      }
    }
  }
}

/* ---- the turn ---- */

/* Bring the race of a player back inside the rules. When its advantage points are negative, the race of a human player gets worse step by step until they are not:
 * less growth, then the research and the other cheap things, then fewer resources from the colonists. */
static bool race_is_legal(uint16_t player) { return CALLS(race_points, player_row_address(player)) >= 0; }
static void repair_player_race(uint16_t player)
{
  enum { RACE_CHANGED = 279, HIGHEST_GROWTH = 20, NORMAL_RESEARCH = 15 /* percent */, FIRST_RESEARCH_COST = 8, LAST_RESEARCH_COST = 13, FEWEST_RESOURCES = 25 };
  struct Player *race = player_row(player);
  for (uint16_t n = 0; n < sizeof race->attrs; n++) {
    const uint16_t value = CALL16(race_attribute, player_row_address(player), n);
    CALL(set_race_attribute, player_row_address(player), n, value); /* this keeps it inside its limits */
  }
  if (race->research_percent < 0 || race->research_percent > 100) race->research_percent = NORMAL_RESEARCH;
  if (race->growth_rate < 0) race->growth_rate = 1;
  if (race->growth_rate > HIGHEST_GROWTH) race->growth_rate = HIGHEST_GROWTH;
  if (race_is_legal(player) || (race->status_flags & PLAYER_STATUS_COMPUTER) != 0) return;
  send_message2(player, RACE_CHANGED, MSG_SUBJECT_NONE, 0, 0);
  while (race->growth_rate > 1) {
    race->growth_rate--;
    if (race_is_legal(player)) return;
  }
  for (uint16_t n = FIRST_RESEARCH_COST; n <= LAST_RESEARCH_COST; n++) {
    race->attrs[n] = 0;
    if (race_is_legal(player)) return;
  }
  while (race->attrs[RACE_ATTR_COLONISTS_PER_RESOURCE] < FEWEST_RESOURCES) {
    race->attrs[RACE_ATTR_COLONISTS_PER_RESOURCE]++;
    if (race_is_legal(player)) return;
  }
}

static void flag_home_planets(void)
{
  for (uint16_t n = 0; n < g_planet_count; n++) FAR_AT(struct Planet, planet_at(n))->flags &= (uint8_t)~HOME_PLANET;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) FAR_AT(struct Planet, planet_at(player_row(player)->home_planet_id))->flags |= HOME_PLANET;
}

/* The parts of the turn between the orders and the scores. */
static void run_turn_phases(void)
{
  show_progress(PROGRESS_ORDERS_READ);
  CALL(run_fleet_order_phases, 0);
  show_progress(PROGRESS_RACES);
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) repair_player_race(player);
  CALL(hide_minefields);
  CALL(move_map_objects, 0);
  show_progress(PROGRESS_MOVEMENT);
  CALL(move_fleets);
  flag_home_planets();
  show_progress(PROGRESS_PRODUCTION);
  CALL(wear_down_map_objects);
  CALL(grow_colonists_in_fleets);
  show_progress(PROGRESS_PLANETS);
  CALL(run_planet_production);
  show_progress(PROGRESS_SECOND_MAP_OBJECTS);
  CALL(move_map_objects, 1);
  show_progress(PROGRESS_FUEL);
  CALL(regenerate_fleet_fuel);
  CALL(run_fleet_order_phases, 1);
  CALL(sweep_mines);
  CALL(repair_ships_and_starbases);
  CALL(terraform_for_claim_adjusters);
  CALL(terraform_from_orbit);
  show_progress(PROGRESS_AFTER_TURN);
  CALL(punish_bad_keys);
  CALL(retarget_all_waypoints);
  CALL(update_estimates);
  show_progress(PROGRESS_AFTER_ESTIMATES);
  CALL(change_file_mark, 2, NO_PLAYER, 1, 0);
  CALL(make_backup_folder);
  g_current_turn++;
}

/* ---- the scores and the files ---- */

/* The path of the backup copies: the folder of the game, the backup folder, and the name of the game. */
static void build_backup_path(uint16_t backup)
{
  uint8_t *path = ds_text(backup), *game = ds_text(DS_GAME_FILE_NAME);
  const uint16_t slash = CALL16(crt_strrchr, DS_GAME_FILE_NAME, '\\');
  const uint16_t folder_length = slash == 0 ? 0 : (uint16_t)(slash - DS_GAME_FILE_NAME + 1);
  memcpy(path, game, folder_length);
  strcpy((void *)(path + folder_length), (void *)g_backup_folder);
  strcat((void *)path, (void *)(game + folder_length));
}

/* Give the designs of a player their ratings, with which the computer players compare them. */
static void rate_designs(uint16_t player)
{
  enum { RATING_MASK = 2047, SPEED_MASK = 7, DEFENSE_MASK = 127, ATTACK_SHIFT = 11, DEFENSE_SHIFT = 22, SPEED_SHIFT = 29 };
  for (uint16_t slot = 0; slot < STARBASE_DESIGNS_PER_PLAYER; slot++) {
    const uint32_t at = player_starbase_design(player, slot);
    struct ShipDesign *design = FAR_AT(struct ShipDesign, at);
    if ((design->flags & DESIGN_FLAG_FREE) != 0) continue;
    const int16_t visible = (int16_t)(100 - CALL16(design_cloak_percent, ARG32(at), player, 0));
    design->rating = (uint32_t)(visible * visible);
  }
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    const uint32_t at = player_ship_design(player, slot);
    struct ShipDesign *design = FAR_AT(struct ShipDesign, at);
    if ((design->flags & DESIGN_FLAG_FREE) != 0) continue;
    const uint32_t rating = CALL16(design_scanner_ranges, ARG32(at), player, bp_near(ATTACK_AT), bp_near(DEFENSE_AT), bp_near(SPEED_AT)) & RATING_MASK;
    design->rating = rating | (uint32_t)(BP_LOCAL(uint16_ua, ATTACK_AT) & RATING_MASK) << ATTACK_SHIFT | (uint32_t)(BP_LOCAL(uint16_ua, DEFENSE_AT) & DEFENSE_MASK) << DEFENSE_SHIFT |
                     (uint32_t)(BP_LOCAL(uint16_ua, SPEED_AT) & SPEED_MASK) << SPEED_SHIFT;
    if (CALL16(design_usable_by_player, ARG32(at), player) == 0) design->flags |= OLD_TECHNOLOGY;
  }
}

static void move_file(uint16_t from, uint16_t to) { CALL(crt_rename, from, to); }
/* Move the old files of the game to the backup folder, the one of the host last. The turn file of a player without an orders file is only copied. */
static void back_up_old_files(uint16_t name_end, uint16_t backup, uint16_t backup_end, uint8_t *had_no_orders_file)
{
  uint16_t progress = PROGRESS_BACKUP;
  uint8_t *extension = ds_text(name_end), *backup_extension = ds_text(backup_end);
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    show_progress(progress);
    progress = (uint16_t)(progress + progress_share(PROGRESS_BACKUP_SPAN));
    print_int(ds_far(name_end), DS_DOT_X_N, (uint16_t)(player + 1));
    strcpy((void *)backup_extension, (void *)extension);
    CALL(crt_remove, backup);
    had_no_orders_file[player] = !file_exists(DS_GAME_FILE_NAME);
    if (!had_no_orders_file[player]) move_file(DS_GAME_FILE_NAME, backup);
    backup_extension[1] = 'm'; /* the turn files: .m1 and so on */
    extension[1] = 'm';
    CALL(crt_remove, backup);
    if (had_no_orders_file[player]) CALL(copy_game_file, DS_GAME_FILE_NAME, backup);
    else move_file(DS_GAME_FILE_NAME, backup);
    *extension = 0;
  }
  show_progress(progress);
  strcpy((void *)extension, ds_text(DS_DOT_HST));
  strcpy((void *)backup_extension, ds_text(DS_DOT_HST_BACKUP));
  CALL(crt_remove, backup);
  move_file(DS_GAME_FILE_NAME, backup);
  *extension = 0;
}

/* Write the new files: one for each player, then that of the host. */
static void write_new_files(const uint8_t *had_no_orders_file)
{
  enum { TAGS = 8, TAG_SHIFT = 1, TAG_MASK = 14 }; /* a random number that all files of a turn share */
  uint16_t progress = PROGRESS_WRITE;
  struct GameHeader *header = &NEAR_AT(struct GameHeader, DS_GAME_HEADER);
  header->flags_81 = (uint8_t)((header->flags_81 & ~TAG_MASK) | rand_below(TAGS) << TAG_SHIFT);
  for (uint16_t player = 0; (int16_t)player <= (int16_t)g_player_count; player++) {
    const bool host = player == g_player_count;
    show_progress(progress);
    progress = (uint16_t)(progress + progress_share(PROGRESS_WRITE_SPAN));
    CALL(write_game_file, DS_GAME_FILE_NAME, host ? PLAYER_INDEX_HOST : player, !host && had_no_orders_file[player]);
  }
}

/* The turn after the orders are read: the follow orders, the phases, the scores, the backups and the new files. */
static void generate_and_write_turn(void)
{
  const bool followers = mark_followers();
  CALL(retarget_all_waypoints);
  if (followers) resolve_followers();
  run_turn_phases();
  const uint16_t name_end = (uint16_t)(DS_GAME_FILE_NAME + strlen(ds_text(DS_GAME_FILE_NAME)));
  const uint16_t backup = bp_near(BACKUP_PATH_AT);
  build_backup_path(backup);
  const uint16_t backup_end = (uint16_t)(backup + strlen(ds_text(backup)));
  show_progress(PROGRESS_SCORES);
  CALL(update_scores);
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) rate_designs(player);
  uint8_t had_no_orders_file[MAX_PLAYERS] = {0};
  back_up_old_files(name_end, backup, backup_end, had_no_orders_file);
  write_new_files(had_no_orders_file);
  show_progress(PROGRESS_FILES_WRITTEN);
  g_order_log_length = 0;
}

/* generate_turn: make the next turn of the game: load the host file and the orders of the players, let the year pass, and write the new files (the old ones go to
 * the backup folder).
 * Tag: 22:0x0000 FUN_10a8_0000, FAR CDECL (); AX = 1 when it was made, 0 when a file could not be read. The catch buffer stays in this frame; g_current_player ends
 * as NO_PLAYER. */
DECOMP(22, 0x0000, generate_turn, FAR_CDECL)
uint16_t generate_turn(void)
{
  enum { FRAME = 362, CURSOR_WAIT = 32514, FIXED_SEED = 1234567890 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t generated = 0;
  const uint16_t old_cursor = (uint16_t)SetCursor(LoadCursor(0, CURSOR_WAIT));
  CALL(close_game);
  if ((g_ui_flags_b_maybe & REPEATABLE_TURN) != 0) CALL(seed_random, ARG32(FIXED_SEED));
  const uint16_t was_computer_turn = g_computer_turns_running;
  g_computer_turns_running = 1;
  show_progress(PROGRESS_LOAD);
  const bool loaded = CALL16(load_game, DS_GAME_FILE_NAME, DS_EXT_HST) != 0;
  g_computer_turns_running = was_computer_turn;
  if (!loaded) {
    SetCursor(old_cursor);
    FRAME_LEAVE();
    return 0;
  }
  number_players_of_old_file();
  g_catch_buffer = bp_near(CATCH_BUFFER_AT);
  if (!CATCH_ERRORS(bp_near(CATCH_BUFFER_AT))) {
    allocate_turn_tables();
    show_progress(PROGRESS_TABLES_READY);
    g_ui_flags_a_maybe |= GENERATING;
    g_ui_flags_b_maybe |= GENERATING;
    g_landing_count = 0;
    g_foreign_transfer_count = 0;
    g_message_buffer_used = 0;
    if (read_orders_files()) {
      g_current_player = NO_PLAYER;
      check_orders_keys();
      report_orders_key_problems();
      repair_design_first_slots();
      generate_and_write_turn();
      generated = 1;
    }
  }
  show_progress(PROGRESS_DONE);
  release_turn_tables();
  g_ui_flags_a_maybe &= (uint8_t)~GENERATING;
  g_ui_flags_b_maybe &= (uint8_t)~GENERATING;
  g_current_player = NO_PLAYER;
  if (generated != 0 && (STARTUP_OPTIONS & STARTUP_GENERATE) != 0) g_quit_exit_code = 1;
  SetCursor(old_cursor);
  FRAME_LEAVE();
  return generated;
}

/* ---- 22:0x3ec6 execute_waypoint_orders ---- */

/* The phases of a turn in which the orders are carried out: 1 and 2 before the fleets move, 3 and 4 after it. The odd ones unload, the even ones load. */
enum { PHASE_FIRST = 1, PHASE_AFTER_MOVE = 3, PHASE_LAST = 4 };
enum { RELATION_ENEMY = 2, FUEL_CAPACITY = 1, CARGO_CAPACITY = 2 /* fleet_capacity */, PLAYER_NAME_FLAG = 48 /* or-ed into a player to name him in a message */ };
enum { FIRST_PLACE_IS_OBJECT = 0xfffe, FIRST_PLACE_IS_ID = 0xffff }; /* the first word of a place in a message; else x */
/* The messages of execute_waypoint_orders. */
enum {
  MSG_LOADED = 43 /* +1 for colonists */, MSG_UNLOADED = 45 /* +1 for colonists */, MSG_WAITS_FOR_FUEL = 60, MSG_TANKS_TOO_SMALL = 61, MSG_ORDERS_DONE = 78,
  MSG_COLONIZE_NO_PLANET = 81, MSG_COLONIZE_POPULATED = 82, MSG_COLONIZE_NO_COLONISTS = 83, MSG_COLONIZE_NO_MODULE = 84, MSG_LAND_UNINHABITED = 85,
  MSG_LAND_REFUSED_BY_CREW = 86, MSG_SCRAPPED = 89 /* +1 at a starbase */, MSG_SCRAP_IN_SPACE = 91, MSG_SCRAP_RESOURCES = 92 /* +1 at a starbase */,
  MSG_MINING_NO_MODULES = 117, MSG_MINING_INHABITED = 118, MSG_MINING_IN_SPACE = 119, MSG_LOADED_BY_MINING_ROBOTS = 125, MSG_NO_MINE_LAYERS = 191,
  MSG_MINES_LAID = 195, MSG_MINES_ADDED = 196, MSG_MERGE_NO_TARGET = 245, MSG_MERGE_OTHER_PLAYER = 246, MSG_MERGED = 247, MSG_STOLEN = 281,
  MSG_NOT_CARGO = 286, MSG_CANT_LOAD_PLANET = 287, MSG_CANT_LOAD_FLEET = 288, MSG_NOT_ENOUGH_FOR_SET_AMOUNT = 289 /* +1 for colonists */,
  MSG_CANT_LOAD_SPACE = 291, MSG_CANT_LOAD_FUEL = 294, MSG_REROUTED = 295 /* +1 when it has not enough fuel */, MSG_LAND_UNDER_STARBASE = 309,
  MSG_SCRAP_NEW_PART = 316, MSG_SCRAP_NEW_LEVEL = 317, MSG_SCRAP_OWNER_RESOURCES_LESS = 318, MSG_SCRAP_OWNER_RESOURCES_MORE = 319,
  MSG_SCRAP_OWNER = 320 /* +1 at a starbase */, MSG_SCRAP_OWNER_RESOURCES = 322 /* +1 at a starbase */, MSG_GIFT_TO_DEAD = 328, MSG_GIFT_HAS_COLONISTS = 329,
  MSG_GIFT_NO_ROOM = 330, MSG_GIFT_NO_ROOM_HERE = 331, MSG_GIFT_SNUBBED = 332, MSG_GIFT_GIVEN = 333, MSG_GIFT_RECEIVED = 334,
  MSG_COLONISTS_TO_OTHER_PLAYER = 341, MSG_COLONISTS_TO_SPACE = 357, MSG_TOO_MANY_OBJECTS = 382
};

/* Stack slots: callees get their addresses, or they are read before they are written (what an earlier fleet left). */
enum {
  WAYPOINT_AT = -106, PLANET_AT = -194, PLANET_CARGO_AT = -166, DESIGN_AT = -336, RIGHTS_AT = -48, FIRST_PLACE_AT = -74, LAST_MOVED_AT = -64,
  PLANET_ID_OR_LOOT_AT = -46, SALVAGE_OUT_AT = -60, MINED_AT = -24
};
#define WP_COPY BP_LOCAL(struct Waypoint, WAYPOINT_AT)    /* the first waypoint of the fleet that is handled */
#define PLANET_HERE BP_LOCAL(struct Planet, PLANET_AT)    /* the planet where it is */
#define RIGHTS BP_LOCAL(uint16_ua, RIGHTS_AT)             /* what it may take from its target: 0 nothing */
#define FIRST_PLACE BP_LOCAL(uint16_ua, FIRST_PLACE_AT)   /* the first word of the place in the messages */
#define LAST_MOVED BP_LOCAL(uint32_ua, LAST_MOVED_AT)     /* what the last transfer took from or gave to the target */
#define SCRAP_SUBJECT BP_LOCAL(uint16_ua, PLANET_ID_OR_LOOT_AT) /* the planet, or what learn_from_wreckage answers there */

/* The cargo of a fleet, with the fuel as the last one. */
static uint32_t fleet_cargo(const struct Fleet *fleet, uint16_t cargo) { return cargo == CARGO_FUEL ? fleet->fuel : fleet->cargo[cargo]; }
static bool read_planet_here(uint16_t id) { return CALL16(planet_record_io, id, bp_near(PLANET_AT)) != 0; }
static void check_rights(uint32_t fleet) { CALL(fleet_scanner_ranges_slow, ARG32(fleet), 0, 0, bp_near(RIGHTS_AT)); }
static uint32_t fleet_max_capacity(uint32_t fleet, uint16_t which) { return CALL(fleet_capacity, ARG32(fleet), which); }
static int32_t cargo_room(uint32_t fleet) { return (int32_t)CALL(fleet_cargo_room, ARG32(fleet)); }
static int32_t fuel_room(uint32_t fleet) { return (int32_t)CALL(fleet_fuel_room, ARG32(fleet)); }
/* Add to (or take from) the cargo of an object; the result is what was moved. */
static int32_t move_cargo(uint16_t object_kind, uint16_t id, uint16_t cargo, int32_t delta) { return (int32_t)CALL(change_cargo, object_kind, id, cargo, ARG32((uint32_t)delta), 0); }
static uint16_t fleet_name(uint32_t fleet) { return CALL16(fleet_name_code, ARG32(fleet)); }
static void delete_order_messages(const struct Fleet *fleet) { CALL(delete_messages, fleet->owner, MSG_ORDERS_DONE, (uint16_t)(fleet->id | FLEET_SUBJECT_FLAG)); }
static uint32_t mining_rate(uint32_t fleet) { return CALL(fleet_mining_rate, ARG32(fleet)); }
/* A message to the owner of a fleet about it. */
static void order_message2(const struct Fleet *f, uint16_t id, uint16_t v1) { send_message2(f->owner, id, (uint16_t)(f->id | FLEET_SUBJECT_FLAG), f->id, v1); }

/* The end of an order that is done or cannot be done: when the fleet has only its own position as a waypoint and still holds a task,
 * the earlier "done" messages go and a new one is sent; the task is cleared. */
static void finish_order(uint32_t fleet)
{
  struct Fleet *f = FAR_AT(struct Fleet, fleet);
  struct Waypoint *first = FLEET_WAYPOINT(FAR_AT(struct Fleet, fleet)->waypoints, 0);
  if (f->waypoint_count == 1 && (f->flags & FLEET_FLAG_EMPTY) == 0 && waypoint_task(first) != WAYPOINT_TASK_NONE) {
    delete_order_messages(f);
    order_message2(f, MSG_ORDERS_DONE, 0);
  }
  first->flags = (uint16_t)(first->flags & ~WAYPOINT_TASK_MASK);
}

/* ---- transport orders ---- */

/* The state of the transport order of one fleet. The target is a planet (the one the fleet is at), a fleet, a point or a salvage object;
 * the cargo moves with the target, or with the planet when the target is a fleet that works for the planet. */
struct Transport {
  uint32_t fleet;
  uint16_t phase;
  bool loading;        /* an even phase loads, an odd one unloads */
  uint16_t kind;       /* what the first waypoint points at */
  uint32_t target;     /* the target fleet */
  uint32_t object;     /* the target salvage object */
  uint16_t loc_b;      /* the second location word of the messages: the target id, or a coordinate */
  bool foreign;        /* the target belongs to somebody else and answers to 7:0x32a6 */
  bool planet_instead; /* the target fleet has no cargo room: the planet takes its place */
  uint16_t via_planet; /* 1: the target fleet mines the planet we are at, 2: it was found there; the planet takes the cargo */
  uint16_t pass;       /* 0, then 1 when a dunnage order waits for the second pass, 2 in that pass */
  bool satisfied;      /* every order is done */
  bool waits_done;     /* no "wait for percent" order is still unmet */
  bool dunnage_fuel;   /* a fuel dunnage order was found */
  uint32_t dunnage_fuel_taken;
};

/* Find the target of the first waypoint. False when the order is over without a message (the caller then finishes the order). */
static bool resolve_transport_target(struct Transport *t, bool planet_found)
{
  struct Fleet *f = FAR_AT(struct Fleet, t->fleet);
  switch (t->kind) {
    case OBJECT_PLANET:
      FIRST_PLACE = FIRST_PLACE_IS_ID;
      RIGHTS = f->owner == PLANET_HERE.owner ? 3 : 0;
      if (RIGHTS != 0) break;
      check_rights(t->fleet);
      if (RIGHTS == 1) RIGHTS = 0;
      if (RIGHTS != 0) t->foreign = true;
      if (RIGHTS != 0 || PLANET_HERE.owner != OWNER_NONE) break;
      /* an unowned planet and no rights: a mining fleet of the player's in orbit stands in for the planet */
      uint32_t other;
      for (uint16_t n = 0; (other = fleet_at(n)) != 0; n++) {
        const struct Fleet *o = FAR_AT(struct Fleet, other);
        if ((o->flags & FLEET_FLAG_EMPTY) == 0 && o->owner == f->owner && o->planet_id == f->planet_id &&
            other != t->fleet && (o->flags & FLEET_FLAG_STAYED) != 0) {
          if ((int32_t)mining_rate(other) > 0) {
            t->via_planet = 2;
            RIGHTS = 1;
            WP_COPY.flags = (uint16_t)((WP_COPY.flags & ~(WAYPOINT_TARGET_MASK & ~WAYPOINT_TARGET_FLEET)) | WAYPOINT_TARGET_FLEET);
            WP_COPY.target_id = o->id;
            FIRST_PLACE = FIRST_PLACE_IS_ID;
            t->loc_b = (uint16_t)(o->id | FLEET_SUBJECT_FLAG);
            t->target = other;
            break;
          }
        }
      }
      break;
    case OBJECT_FLEET: {
      t->target = fleet_by_id(WP_COPY.target_id);
      const struct Fleet *target = FAR_AT(struct Fleet, t->target);
      t->loc_b = (uint16_t)(t->loc_b | FLEET_SUBJECT_FLAG);
      FIRST_PLACE = FIRST_PLACE_IS_ID;
      RIGHTS = target->owner == f->owner ? 1 : 0;
      if (RIGHTS == 0) {
        check_rights(t->fleet);
        if (RIGHTS != 0) t->foreign = true;
        break;
      }
      if ((target->flags & FLEET_FLAG_STAYED) == 0 || !planet_found) break;
      if ((int32_t)mining_rate(t->target) > 0 && (PLANET_HERE.owner == OWNER_NONE || f->owner == PLANET_HERE.owner)) {
        t->via_planet = 1; /* the target fleet mines this planet: its minerals are the planet's */
        FIRST_PLACE = FIRST_PLACE_IS_ID;
        t->loc_b = (uint16_t)(target->id | FLEET_SUBJECT_FLAG);
        break;
      }
      if (fleet_max_capacity(t->target, CARGO_CAPACITY) != 0) break;
      if (f->owner == PLANET_HERE.owner) {
        t->planet_instead = true; /* the target fleet has no cargo room: our own planet takes its place */
        FIRST_PLACE = FIRST_PLACE_IS_ID;
        t->loc_b = (uint16_t)(target->id | FLEET_SUBJECT_FLAG);
      }
      break;
    }
    case OBJECT_SPACE:
      FIRST_PLACE = WP_COPY.x;
      t->loc_b = WP_COPY.y;
      break;
    case OBJECT_MAP_OBJECT:
      t->object = map_object_by_id(WP_COPY.target_id);
      FIRST_PLACE = FIRST_PLACE_IS_OBJECT;
      break;
    default:
      break;
  }
  t->kind = waypoint_target_kind(&WP_COPY); /* the waypoint may just have been re-aimed at a fleet */
  t->loading = t->phase % 2 == 0;
  t->dunnage_fuel = false;
  if (t->kind == OBJECT_MAP_OBJECT) {
    if (t->object == 0) return false;
    const struct MapObject *object = FAR_AT(struct MapObject, t->object);
    if (map_object_kind(object->owner_kind_bits) != MAPOBJ_KIND_PACKET) {
      send_message2(f->owner, MSG_NOT_CARGO, (uint16_t)(f->id | FLEET_SUBJECT_FLAG), f->id, (uint16_t)(object->id_kind >> 13));
      return false;
    }
  }
  return true;
}

/* How much of a cargo the target holds, for the loading orders. */
static uint32_t cargo_available(const struct Transport *t, uint16_t k)
{
  switch (t->kind) {
    case OBJECT_MAP_OBJECT:
      if (k < MINERAL_COUNT) return (uint32_t)(int32_t)FAR_AT(struct MapObject, t->object)->minerals[k];
      return 0;
    case OBJECT_FLEET:
      if ((t->via_planet == 0 && !t->planet_instead) || k == CARGO_FUEL) return fleet_cargo(FAR_AT(struct Fleet, t->target), k);
      __attribute__((fallthrough)); /* the planet holds the cargo */
    case OBJECT_PLANET:
      if (k < CARGO_FUEL) return PLANET_HERE.surface_cargo[k];
      return 0;
    default:
      return 0;
  }
}

/* A percentage order works on the fleet's capacity (cut to 2000000); the arithmetic keeps the product inside 32 bits. */
static uint32_t percent_of_capacity(uint32_t fleet, uint16_t k, uint16_t percent)
{
  enum { MOST = 2000000 };
  int32_t capacity = (int32_t)fleet_max_capacity(fleet, k == CARGO_FUEL ? FUEL_CAPACITY : CARGO_CAPACITY);
  if (capacity > MOST) capacity = MOST;
  if (capacity > 65535) return (uint32_t)((int32_t)percent * idiv32(capacity, 100));
  return ((uint32_t)percent * (uint32_t)capacity) / 100u;
}

/* The message about a refused load in the last phase: the target kind decides which. */
static uint16_t cant_load_message(uint16_t kind)
{
  /* only planet, fleet and point targets reach this: every other kind has full rights */
  return kind == OBJECT_PLANET ? MSG_CANT_LOAD_PLANET : kind == OBJECT_FLEET ? MSG_CANT_LOAD_FLEET : MSG_CANT_LOAD_SPACE;
}

/* Load one cargo from the target into the fleet. True when the order ends (the last phase could not load). */
static bool load_cargo(struct Transport *t, uint16_t k, uint16_t type, uint32_t amount, uint32_t available)
{
  struct Fleet *f = FAR_AT(struct Fleet, t->fleet);
  if (!t->loading) return false;
  const int32_t room = k == CARGO_FUEL ? fuel_room(t->fleet) : cargo_room(t->fleet);
  if (room <= (int32_t)amount) amount = (uint32_t)room;
  if (RIGHTS == 0 || t->kind == OBJECT_SPACE) {
    if (k == CARGO_FUEL && t->dunnage_fuel) return false;
    if (t->phase == PHASE_LAST) {
      send_message2(f->owner, cant_load_message(t->kind), (uint16_t)(f->id | FLEET_SUBJECT_FLAG), f->id, k);
      return true;
    }
    t->satisfied = false;
    return false;
  }
  if (t->foreign && (k == CARGO_COLONISTS || k == CARGO_FUEL)) t->satisfied = true;
  if (amount == 0) {
    if (type == ORDER_WAIT_FOR_PERCENT) {
      if (k == CARGO_FUEL)
        t->satisfied = false;
      else
        t->waits_done = false;
    }
    return false;
  }
  const uint16_t subject = (uint16_t)(f->id | FLEET_SUBJECT_FLAG);
  const uint16_t message = k == CARGO_COLONISTS ? MSG_LOADED + 1 : MSG_LOADED;
  int32_t moved = (int32_t)available <= (int32_t)amount ? (int32_t)available : (int32_t)amount;
  LAST_MOVED = (uint32_t)move_cargo(t->kind, WP_COPY.target_id, k, -moved);
  if (LAST_MOVED != 0) {
    moved = move_cargo(OBJECT_FLEET, f->id, k, -(int32_t)LAST_MOVED);
    if (moved != 0) {
      if (t->kind == OBJECT_FLEET && FAR_AT(struct Fleet, t->target)->owner != f->owner)
        send_message(f->owner, MSG_STOLEN, subject, f->id, ARG32((uint32_t)moved), k,
                     (uint16_t)(t->loc_b & ~FLEET_SUBJECT_FLAG), 0, 0);
      else
        send_message(f->owner, message, subject, f->id, ARG32((uint32_t)moved), k, FIRST_PLACE, t->loc_b, 0);
    }
  }
  if (t->planet_instead || t->via_planet != 0) {
    const int32_t shortfall = (int32_t)(LAST_MOVED + amount);
    if (shortfall != 0) {
      LAST_MOVED = (uint32_t)move_cargo(OBJECT_PLANET, PLANET_HERE.id, k, -shortfall);
      if (LAST_MOVED != 0) {
        moved = move_cargo(OBJECT_FLEET, f->id, k, -(int32_t)LAST_MOVED);
        if (t->via_planet != 0)
          send_message(f->owner, MSG_LOADED_BY_MINING_ROBOTS, subject, f->id, ARG32((uint32_t)moved), k,
                       FAR_AT(struct Fleet, t->target)->id, PLANET_HERE.id, 0);
        else
          send_message(f->owner, message, subject, f->id, ARG32((uint32_t)moved), k, FIRST_PLACE, PLANET_HERE.id, 0);
      } else {
        moved = 0;
      }
    }
  }
  if (moved != (int32_t)amount && (type == ORDER_WAIT_FOR_PERCENT || type == ORDER_FILL_TO_PERCENT)) t->satisfied = false;
  if (moved != 0 && type == ORDER_LOAD_DUNNAGE && k == CARGO_FUEL) t->dunnage_fuel_taken = (uint32_t)moved;
  return false;
}

/* Unload one cargo from the fleet into the target. True when the order ends (a message says why). */
static bool unload_cargo(struct Transport *t, uint16_t k, uint32_t amount)
{
  struct Fleet *f = FAR_AT(struct Fleet, t->fleet);
  const uint16_t subject = (uint16_t)(f->id | FLEET_SUBJECT_FLAG);
  if (t->loading) return false;
  bool invaded = false;
  if (k == CARGO_COLONISTS && t->kind == OBJECT_PLANET && f->owner != PLANET_HERE.owner) {
    /* colonists on somebody else's planet (or an unowned one) are an invasion */
    uint16_t refusal = 0;
    if (PLANET_HERE.owner == OWNER_NONE && (PLANET_HERE.flags & WAS_OWNED) == 0)
      refusal = MSG_LAND_UNINHABITED;
    else if (player_race(f->owner) == PRIMARY_TRAIT_ALTERNATE_REALITY)
      refusal = MSG_LAND_REFUSED_BY_CREW;
    else if ((PLANET_HERE.flags & PLANET_FLAG_HAS_STARBASE) != 0)
      refusal = MSG_LAND_UNDER_STARBASE;
    if (refusal != 0) {
      send_message2(f->owner, refusal, subject, f->id, PLANET_HERE.id);
      return true;
    }
    CALL(add_landing, ARG32(t->fleet), ARG32(ds_far(bp_near(PLANET_AT))), ARG32(amount));
    invaded = true;
  }
  if (!invaded) {
    if (k == CARGO_COLONISTS && t->kind == OBJECT_FLEET && f->owner != fleet_id_owner(WP_COPY.target_id)) {
      send_message2(f->owner, MSG_COLONISTS_TO_OTHER_PLAYER, subject, f->id, PLANET_HERE.id);
      return true;
    }
    if (t->kind == OBJECT_FLEET && relation_to(FAR_AT(struct Fleet, t->target)->owner, f->owner) == RELATION_ENEMY) {
      amount = 0;
    } else {
      if (k == CARGO_COLONISTS && t->kind == OBJECT_SPACE) {
        send_message2(f->owner, MSG_COLONISTS_TO_SPACE, subject, f->id, 0);
        return true;
      }
      if (amount != 0) {
        const uint16_t message = k == CARGO_COLONISTS ? MSG_UNLOADED + 1 : MSG_UNLOADED;
        if (t->planet_instead && k != CARGO_FUEL) {
          const int32_t moved = move_cargo(OBJECT_PLANET, PLANET_HERE.id, k, (int32_t)amount);
          send_message(f->owner, message, subject, f->id, ARG32((uint32_t)moved), k, FIRST_PLACE, PLANET_HERE.id, 0);
        } else {
          const int32_t moved = move_cargo(t->kind, WP_COPY.target_id, k, (int32_t)amount);
          if (moved > 0)
            send_message(f->owner, message, subject, f->id, ARG32((uint32_t)moved), k, FIRST_PLACE, t->loc_b, 0);
          amount = (uint32_t)moved;
        }
      }
    }
  }
  if (amount != 0) (void)move_cargo(OBJECT_FLEET, f->id, k, -(int32_t)amount);
  WP_COPY.cargo_orders[k] = (uint16_t)(WP_COPY.cargo_orders[k] & ORDER_AMOUNT_MASK); /* the order is used up */
  return false;
}

/* One cargo slot of a transport order. True when the order ends. */
static bool transport_slot(struct Transport *t, uint16_t k)
{
  const uint16_t order = WP_COPY.cargo_orders[k];
  const uint16_t type = (uint16_t)(order >> ORDER_TYPE_SHIFT);
  const uint16_t amount_field = (uint16_t)(order & ORDER_AMOUNT_MASK);
  if (type == 0) return false;
  if (t->pass == 2 && type != ORDER_LOAD_DUNNAGE) return false;
  if (k == CARGO_FUEL && t->kind != OBJECT_FLEET && t->kind != OBJECT_SPACE) return false;
  if (k >= CARGO_COLONISTS && t->kind == OBJECT_MAP_OBJECT) return false;
  const uint32_t available = cargo_available(t, k);
  const uint32_t carried = fleet_cargo(FAR_AT(struct Fleet, t->fleet), k);
  uint32_t wanted;
  switch (type) {
    case ORDER_LOAD_ALL:
      if (!t->loading) return false;
      wanted = available;
      break;
    case ORDER_UNLOAD_ALL:
      if (t->loading) return false;
      wanted = carried;
      break;
    case ORDER_LOAD_EXACT:
      if (!t->loading) return false;
      wanted = amount_field;
      break;
    case ORDER_UNLOAD_EXACT:
      if (t->loading) return false;
      wanted = amount_field;
      break;
    case ORDER_FILL_TO_PERCENT:
    case ORDER_WAIT_FOR_PERCENT:
      if (!t->loading) return false;
      wanted = percent_of_capacity(t->fleet, k, amount_field);
      break;
    case ORDER_LOAD_DUNNAGE:
      wanted = available;
      break;
    case ORDER_SET_AMOUNT:
    case ORDER_SET_WAYPOINT:
      wanted = amount_field;
      break;
    default:
      return false;
  }
  switch (type) {
    case ORDER_LOAD_ALL:
    case ORDER_LOAD_EXACT:
    case ORDER_FILL_TO_PERCENT:
    case ORDER_WAIT_FOR_PERCENT:
      return load_cargo(t, k, type, wanted, available);
    case ORDER_UNLOAD_ALL:
    case ORDER_UNLOAD_EXACT:
      return unload_cargo(t, k, carried <= wanted ? carried : wanted);
    case ORDER_LOAD_DUNNAGE:
      if (k == CARGO_FUEL) {
        t->dunnage_fuel_taken = 0;
        t->dunnage_fuel = true;
        return false;
      }
      if (!t->loading) return false;
      if ((int16_t)t->pass < 2) {
        t->pass = 1; /* the minerals wait for the second pass */
        return false;
      }
      if (available == 0) return false;
      return load_cargo(t, k, type, available, available);
    case ORDER_SET_AMOUNT: {
      const int32_t difference = (int32_t)(wanted - carried); /* what the fleet still needs, or minus what it has too much */
      if (difference < 0) {
        if (t->loading) return false;
        return unload_cargo(t, k, (uint32_t)-difference);
      }
      if (!t->loading) return false;
      if ((int32_t)available < difference) {
        t->satisfied = false;
        if (t->phase == PHASE_LAST) {
          const struct Fleet *f = FAR_AT(struct Fleet, t->fleet);
          send_message(f->owner, (uint16_t)(MSG_NOT_ENOUGH_FOR_SET_AMOUNT + (k == CARGO_COLONISTS ? 1 : 0)), (uint16_t)(f->id | FLEET_SUBJECT_FLAG),
                       f->id, k, amount_field, 0, FIRST_PLACE, t->loc_b, 0);
        }
      }
      return load_cargo(t, k, type, (uint32_t)difference, available);
    }
    case ORDER_SET_WAYPOINT: {
      const int32_t difference = (int32_t)(available - wanted); /* what the target holds too much, or minus what it lacks */
      if (difference >= 0) {
        if (!t->loading) return false;
        return load_cargo(t, k, type, (uint32_t)difference, available);
      }
      if (t->loading) return false;
      const uint32_t lack = (uint32_t)-difference;
      return unload_cargo(t, k, (int32_t)lack > (int32_t)carried ? carried : lack);
    }
    default:
      return false;
  }
}

/* The fuel the fleet needs for its next leg (10:0x6312 with the warp of the next waypoint and any distance). */
static int32_t fuel_to_next_waypoint(uint32_t fleet) { return (int32_t)fleet_fuel_figure(fleet, ITS_WARP, ANY_DISTANCE, FUEL_NEEDED); }

/* A fuel dunnage order gives the target the fuel the fleet does not need for its next leg (all of it when there is no next leg).
 * False when the fleet is short of fuel for the leg: the messages say so and the step ends there. */
static bool give_surplus_fuel(struct Transport *t)
{
  struct Fleet *f = FAR_AT(struct Fleet, t->fleet);
  const uint16_t subject = (uint16_t)(f->id | FLEET_SUBJECT_FLAG);
  uint32_t excess;
  int32_t moved;
  if ((int16_t)f->waypoint_count <= 1) {
    excess = f->fuel;
  } else {
    int32_t need = fuel_to_next_waypoint(t->fleet);
    if ((int32_t)f->fuel < need) {
      t->satisfied = false;
      if (t->dunnage_fuel_taken != 0)
        send_message(f->owner, MSG_LOADED, subject, f->id, ARG32(t->dunnage_fuel_taken), CARGO_FUEL,
                     FIRST_PLACE, t->loc_b, 0);
      if (t->phase == PHASE_LAST && RIGHTS == 0) {
        send_message(f->owner, MSG_CANT_LOAD_FUEL, subject, f->id, FIRST_PLACE, t->loc_b, 0, 0, 0, 0);
      } else if (t->phase == 2) {
        const int32_t capacity = (int32_t)fleet_max_capacity(t->fleet, FUEL_CAPACITY);
        if (capacity < need) {
          send_message(f->owner, MSG_TANKS_TOO_SMALL, subject, f->id, ARG32((uint32_t)capacity), ARG32((uint32_t)need), 0, 0);
        } else {
          const uint32_t shortfall = (uint32_t)need - f->fuel;
          if (t->via_planet == 2) t->loc_b = PLANET_HERE.id;
          send_message(f->owner, MSG_WAITS_FOR_FUEL, subject, FIRST_PLACE, t->loc_b, f->id, ARG32(shortfall), 0, 0);
        }
      }
      return false;
    }
    if ((int32_t)f->fuel == need) return true;
    const uint32_t keep = f->fuel;
    do {
      f->fuel = (uint32_t)need;
      need = fuel_to_next_waypoint(t->fleet);
    } while ((int32_t)f->fuel > need);
    excess = keep - (uint32_t)need;
    f->fuel = keep;
  }
  if (excess != 0) {
    LAST_MOVED = (uint32_t)move_cargo(t->kind, WP_COPY.target_id, CARGO_FUEL, (int32_t)excess);
    moved = 0;
    if (LAST_MOVED != 0) moved = move_cargo(OBJECT_FLEET, f->id, CARGO_FUEL, -(int32_t)LAST_MOVED);
  } else {
    moved = 0;
  }
  if (LAST_MOVED != 0) {
    moved += (int32_t)t->dunnage_fuel_taken;
    if (moved > 0)
      send_message(f->owner, MSG_LOADED, subject, f->id, ARG32((uint32_t)moved), CARGO_FUEL, FIRST_PLACE, t->loc_b, 0);
    else if (moved < 0)
      send_message(f->owner, MSG_UNLOADED, subject, f->id, ARG32((uint32_t)-moved), CARGO_FUEL, FIRST_PLACE,
                   t->loc_b, 0);
  }
  return true;
}

/* The transport order of a fleet: the cargo slots in order (twice when dunnage waits), the fuel dunnage, and then either the order is
 * over (the last phase and every order met) or the waypoint, possibly re-aimed, goes back into the fleet. */
static void carry_out_transport(uint16_t phase, uint32_t fleet)
{
  struct Fleet *f = FAR_AT(struct Fleet, fleet);
  struct Transport t;
  memset(&t, 0, sizeof t);
  t.fleet = fleet;
  t.phase = phase;
  t.kind = waypoint_target_kind(&WP_COPY);
  t.satisfied = true;
  t.waits_done = true;
  RIGHTS = 1;
  const bool planet_found = f->planet_id != FLEET_IN_DEEP_SPACE && read_planet_here(f->planet_id);
  t.loc_b = WP_COPY.target_id;
  if (!resolve_transport_target(&t, planet_found)) {
    finish_order(fleet);
    return;
  }
  for (;;) {
    for (uint16_t k = 0; k < CARGO_FUEL + 1; k++) {
      if (transport_slot(&t, k)) {
        finish_order(fleet);
        return;
      }
    }
    if (t.dunnage_fuel && t.loading && t.pass != 1 && give_surplus_fuel(&t) && t.satisfied && t.waits_done) WP_COPY.cargo_orders[CARGO_FUEL] = 0;
    if (!t.waits_done && cargo_room(fleet) > 0) t.satisfied = false;
    if (t.satisfied && t.pass == 1 && (cargo_room(fleet) > 0 || t.dunnage_fuel)) {
      t.pass = 2; /* the minerals that waited for the end load now */
      continue;
    }
    break;
  }
  if (t.satisfied && t.loading) {
    finish_order(fleet);
    return;
  }
  if (t.via_planet == 2) {
    WP_COPY.target_id = PLANET_HERE.id;
    WP_COPY.flags = (uint16_t)((WP_COPY.flags & ~(WAYPOINT_TARGET_MASK & ~WAYPOINT_TARGET_PLANET)) | WAYPOINT_TARGET_PLANET);
  }
  *FLEET_WAYPOINT(FAR_AT(struct Fleet, fleet)->waypoints, 0) = WP_COPY;
}

/* ---- remote mining, route, merge, transfer ---- */

/* Remote mining (phase 3): the fleet in orbit of an unowned planet mines it with its mining rate (16:0x193e). */
static void remote_mining_order(uint16_t phase, uint32_t fleet)
{
  struct Fleet *f = FAR_AT(struct Fleet, fleet);
  if (phase != PHASE_AFTER_MOVE || (f->flags & FLEET_FLAG_STAYED) == 0) return;
  if (f->planet_id == FLEET_IN_DEEP_SPACE) {
    order_message2(f, MSG_MINING_IN_SPACE, 0);
    finish_order(fleet);
    return;
  }
  const uint32_t planet = planet_by_id(f->planet_id);
  if (planet == 0) {
    finish_order(fleet);
    return;
  }
  const struct Planet *p = FAR_AT(struct Planet, planet);
  const uint32_t rate = mining_rate(fleet);
  if (rate == 0) {
    order_message2(f, MSG_MINING_NO_MODULES, p->id);
    finish_order(fleet);
    return;
  }
  if (p->owner != OWNER_NONE) {
    if (player_race(f->owner) == PRIMARY_TRAIT_ALTERNATE_REALITY) return;
    order_message2(f, MSG_MINING_INHABITED, p->id);
    finish_order(fleet);
    return;
  }
  CALL(planet_mineral_output, ARG32(planet), bp_near(MINED_AT), ARG32(rate), 1);
}

/* Route: a fleet that waits at a planet with a route target is sent on to it (16:0x13f8). In the last phase another fleet's route
 * may turn into a merge (16:0x17c2 sets the task); True then. */
static bool route_order(uint16_t phase, uint32_t fleet)
{
  struct Fleet *f = FAR_AT(struct Fleet, fleet);
  if (f->waypoint_count != 1 || f->planet_id == FLEET_IN_DEEP_SPACE) return false;
  const uint32_t planet = planet_by_id(f->planet_id);
  const struct Planet *p = FAR_AT(struct Planet, planet);
  if (p->owner == f->owner && (p->route_target & PLANET_ROUTE_TARGET_MASK) != 0) {
    CALL(route_fleet_from_planet, ARG32(fleet), ARG32(planet));
    const uint16_t message = (uint16_t)(MSG_REROUTED + (waypoint_warp(FLEET_WAYPOINT(FAR_AT(struct Fleet, fleet)->waypoints, 1)) == 0 ? 1 : 0));
    send_message(f->owner, message, (uint16_t)(f->id | FLEET_SUBJECT_FLAG), f->id, f->planet_id,
                 (uint16_t)((p->route_target & PLANET_ROUTE_TARGET_MASK) - 1), 0, 0, 0, 0);
    return false;
  }
  if (phase != PHASE_LAST) return false;
  CALL(set_mining_waypoint_task, ARG32(fleet), ARG32(planet));
  WP_COPY = *FLEET_WAYPOINT(FAR_AT(struct Fleet, fleet)->waypoints, 0);
  return waypoint_task(&WP_COPY) == WAYPOINT_TASK_MERGE;
}

/* Merge (even phases): the fleet joins the fleet its waypoint points at, if it is the same player's. */
static void merge_order(uint16_t phase, uint32_t fleet)
{
  struct Fleet *f = FAR_AT(struct Fleet, fleet);
  if ((phase & 1) != 0) return;
  if (waypoint_target_kind(&WP_COPY) == OBJECT_FLEET) {
    const uint32_t target = fleet_by_id(WP_COPY.target_id);
    const struct Fleet *t = FAR_AT(struct Fleet, target);
    if (target != 0 && (t->flags & FLEET_FLAG_EMPTY) == 0) {
      if (target == fleet) {
        finish_order(fleet);
        return;
      }
      if (t->owner != f->owner) {
        order_message2(f, MSG_MERGE_OTHER_PLAYER, 0);
      } else {
        send_message2(f->owner, MSG_MERGED, (uint16_t)(t->id | FLEET_SUBJECT_FLAG), fleet_name(fleet), t->id);
        delete_order_messages(f);
        CALL(merge_fleet_into, ARG32(target), ARG32(fleet), 1);
      }
      finish_order(fleet);
      return;
    }
  }
  order_message2(f, MSG_MERGE_NO_TARGET, 0);
  finish_order(fleet);
}

/* A message that a transfer of the fleet fails: to its owner, and to the player who would have got it. */
static void transfer_refused_no_room(const struct Fleet *f, uint16_t recipient)
{
  send_message2(f->owner, MSG_GIFT_NO_ROOM, (uint16_t)(f->id | FLEET_SUBJECT_FLAG), f->id, (uint16_t)(recipient | PLAYER_NAME_FLAG));
  send_message2(recipient, MSG_GIFT_NO_ROOM_HERE, NO_PLAYER, (uint16_t)(f->owner | PLAYER_NAME_FLAG), 0);
}

/* Transfer (last phase): the whole fleet goes to another player (counted without the fleet's owner) who is human, not at war with the
 * owner and has room: the designs the new owner lacks are copied into his free slots, and a new fleet is made at the same place. */
static void transfer_order(uint32_t fleet, uint16_t *fleet_index)
{
  struct Fleet *f = FAR_AT(struct Fleet, fleet);
  uint16_t recipient = WP_COPY.cargo_orders[0];
  if ((int16_t)f->owner <= (int16_t)recipient) recipient++;
  const uint16_t subject = (uint16_t)(f->id | FLEET_SUBJECT_FLAG);
  if ((int16_t)recipient < 0 || (int16_t)g_player_count <= (int16_t)recipient || (player_row(recipient)->turn_flags & OUT_OF_THE_GAME) != 0) {
    order_message2(f, MSG_GIFT_TO_DEAD, 0);
    finish_order(fleet);
    return;
  }
  if ((player_row(recipient)->status_flags & PLAYER_STATUS_COMPUTER) != 0 || relation_to(recipient, f->owner) == RELATION_ENEMY) {
    send_message2(f->owner, MSG_GIFT_SNUBBED, subject, (uint16_t)(recipient | PLAYER_NAME_FLAG), 0);
    finish_order(fleet);
    return;
  }
  if ((int32_t)f->cargo[CARGO_COLONISTS] > 0) {
    order_message2(f, MSG_GIFT_HAS_COLONISTS, 0);
    finish_order(fleet);
    return;
  }
  /* the design of each slot the fleet uses, in the new owner's list: the same design, or a free slot of his */
  enum { NOT_USED = 0xffff, MOST_FLEETS = 512, SLOT_SHIFT = 2, SLOT_MASK = 124 /* ShipDesign.flags */ };
  uint16_t remap[SHIP_DESIGNS_PER_PLAYER];
  uint16_t cursor = 0xffff;
  const uint32_t from_designs = player_designs(f->owner);
  const uint32_t to_designs = player_designs(recipient);
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    if (f->ship_count[slot] == 0) {
      remap[slot] = 0xffff;
      continue;
    }
    uint16_t found = CALL16(find_equal_design, ARG32(player_ship_design(f->owner, slot)), recipient);
    if (found == 0xffff) {
      do {
        cursor++;
      } while (cursor < SHIP_DESIGNS_PER_PLAYER && (design_of(to_designs, cursor)->flags & DESIGN_FLAG_FREE) == 0);
      if (cursor >= SHIP_DESIGNS_PER_PLAYER) {
        transfer_refused_no_room(f, recipient);
        finish_order(fleet);
        return;
      }
      found = cursor;
    }
    remap[slot] = found;
  }
  uint32_t made = 0;
  if ((player_row(recipient)->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK) < MOST_FLEETS)
    made = (uint32_t)CALL(create_fleet, recipient, f->planet_id); /* a new fleet of his at the same planet */
  if (made == 0) {
    transfer_refused_no_room(f, recipient);
    finish_order(fleet);
    return;
  }
  struct Fleet *nf = FAR_AT(struct Fleet, made);
  if ((int16_t)f->owner > (int16_t)recipient) (*fleet_index)++;
  nf->xy = f->xy;
  set_waypoint_xy(FLEET_WAYPOINT(nf->waypoints, 0), f->xy);
  memcpy(nf->cargo, f->cargo, sizeof nf->cargo);
  nf->fuel = f->fuel;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    if ((int16_t)f->ship_count[slot] <= 0) continue;
    const uint16_t to_slot = remap[slot];
    struct ShipDesign *design = design_of(to_designs, to_slot);
    if ((design->flags & DESIGN_FLAG_FREE) != 0) {
      memcpy(design, design_of(from_designs, slot), sizeof *design);
      design->flags = (uint8_t)((design->flags & ~SLOT_MASK) | ((to_slot << SLOT_SHIFT) & SLOT_MASK));
      design->flags |= OLD_TECHNOLOGY;
      design->total_built = 0;
      design->total_remaining = 0;
      player_row(recipient)->design_count++;
    }
    nf->ship_count[to_slot] = (uint16_t)(nf->ship_count[to_slot] + f->ship_count[slot]);
    nf->damage[to_slot] = f->damage[slot];
    design->total_built += (uint32_t)(int32_t)(int16_t)f->ship_count[slot];
    design->total_remaining += (uint32_t)(int32_t)(int16_t)f->ship_count[slot];
  }
  f->flags |= FLEET_FLAG_EMPTY;
  send_message2(f->owner, MSG_GIFT_GIVEN, (uint16_t)(nf->id | FLEET_SUBJECT_FLAG), fleet_name(fleet),
                (uint16_t)(recipient | PLAYER_NAME_FLAG));
  send_message2(recipient, MSG_GIFT_RECEIVED, (uint16_t)(nf->id | FLEET_SUBJECT_FLAG), (uint16_t)(f->owner | PLAYER_NAME_FLAG),
                fleet_name(made));
  f->flags |= FLEET_FLAG_EMPTY;
}

/* ---- mines ---- */

/* The nearest minefield of its owner and of a type that a fleet is in, or NULL. */
static struct MapObject *own_minefield_around(const struct Fleet *fleet, uint16_t type)
{
  struct MapObject *found = NULL;
  int32_t nearest = 10000000;
  uint32_t at;
  for (uint16_t n = 0; (at = map_object_at(n)) != 0; n++) {
    struct MapObject *field = FAR_AT(struct MapObject, at);
    if (map_object_owner(field->owner_kind_bits) != fleet->owner || map_object_kind(field->owner_kind_bits) != MAPOBJ_KIND_MINEFIELD || field->mine_type != type) continue;
    const int32_t distance = squared_length(diff16(fleet->x, field->x), diff16(fleet->y, field->y));
    if (distance > field->mine_count || distance >= nearest) continue;
    nearest = distance;
    found = field;
  }
  return found;
}
/* Lay mines (phase 3): a fleet with the order lays the mines it can: into the nearest minefield of its own that it is inside (one
 * below the size limit; the field grows and its centre moves toward the fleet), else into a new field. A race 5 fleet with no task
 * does it when its next waypoint says so. */
static void lay_mines_order(uint16_t phase, uint32_t fleet, uint16_t task)
{
  enum { ALL_TYPES = 0xffff, ANY_SLOT = 0xffff, FOREVER = 5 /* the years to lay mines */, FULL_FIELD = 1000000, NEW_MINEFIELD = 0 };
  struct Fleet *f = FAR_AT(struct Fleet, fleet);
  if (task == WAYPOINT_TASK_NONE) {
    if ((int16_t)f->waypoint_count <= 1 || player_race(f->owner) != PRIMARY_TRAIT_SPACE_DEMOLITION ||
        waypoint_task(FLEET_WAYPOINT(FAR_AT(struct Fleet, fleet)->waypoints, 1)) != WAYPOINT_TASK_LAY_MINES)
      return;
  }
  if (phase != PHASE_AFTER_MOVE) return;
  if ((f->flags & FLEET_FLAG_STAYED) == 0 && player_race(f->owner) != PRIMARY_TRAIT_SPACE_DEMOLITION) return;
  if (CALL(fleet_mine_laying_rate, ARG32(fleet), ALL_TYPES, ANY_SLOT) == 0) {
    order_message2(f, MSG_NO_MINE_LAYERS, 0);
    finish_order(fleet);
    return;
  }
  if (waypoint_task(&WP_COPY) == WAYPOINT_TASK_LAY_MINES) {
    struct Waypoint *first = FLEET_WAYPOINT(FAR_AT(struct Fleet, fleet)->waypoints, 0);
    const uint16_t years = first->cargo_orders[0];
    if (years == 0)
      first->flags = (uint16_t)(first->flags & ~WAYPOINT_TASK_MASK);
    else if (years != FOREVER)
      first->cargo_orders[0] = (uint16_t)(years - 1);
  }
  uint16_t message = MSG_MINES_LAID; /* once a field has been added to, the original keeps saying so for the later types */
  for (uint16_t type = 0; type < MINE_TYPES; type++) {
    int32_t laid = (int32_t)CALL(fleet_mine_laying_rate, ARG32(fleet), type, ANY_SLOT);
    if (laid == 0) continue;
    if ((f->flags & FLEET_FLAG_STAYED) == 0) laid = idiv32(laid, 2);
    struct MapObject *field = own_minefield_around(f, type);
    if (field != NULL && field->mine_count < FULL_FIELD) {
      const int32_t old_size = field->mine_count, new_size = add32(old_size, laid); /* its middle moves to the new mines */
      const uint16_t x = (uint16_t)idiv32(add32(mul32((int16_t)field->x, old_size), mul32((int16_t)f->x, laid)), new_size);
      const uint16_t y = (uint16_t)idiv32(add32(mul32((int16_t)field->y, old_size), mul32((int16_t)f->y, laid)), new_size);
      field->xy = (uint32_t)y << 16 | x;
      field->mine_count = new_size;
      message = MSG_MINES_ADDED;
    } else {
      const uint32_t made = CALL(create_map_object, f->owner, NEW_MINEFIELD);
      if (made == 0) {
        order_message2(f, MSG_TOO_MANY_OBJECTS, 0);
        continue;
      }
      field = FAR_AT(struct MapObject, made);
      field->xy = f->xy;
      field->mine_count = laid;
      field->mine_type = (uint8_t)type;
    }
    send_message(f->owner, message, (uint16_t)(f->id | FLEET_SUBJECT_FLAG), f->id, ARG32((uint32_t)laid), 0, 0, 0, 0);
  }
}

/* ---- colonize and scrap ---- */

enum { SCRAPPING = 8 /* g_ui_flags_e_maybe */, NO_DETAIL = 3 /* what a stack slot holds here; the message does not show it */, LOOT_TALLY_SIZE = 19, LAST_COLONY_MODULE = 1 /* the colonization module and the orbital construction module */ };

/* What a player learns from the parts of the ships that are scrapped at his starbase: a new part (below 0), a tech level (above 0) or nothing. */
static int16_t learn_from_scrapping(uint16_t player) { return CALLS(learn_from_wreckage, player, 0, 0, 0xffff, bp_near(PLANET_ID_OR_LOOT_AT)); }

/* The design of a slot as the scrap value counts it: the real one, or (for a race with trait 12) a copy that 7:0x2dbe adjusts. */
static const struct ShipDesign *design_for_scrap(uint32_t designs, uint16_t slot, bool copy)
{
  const struct ShipDesign *design = design_of(designs, slot);
  if (!copy) return design;
  struct ShipDesign *now = &BP_LOCAL(struct ShipDesign, DESIGN_AT);
  *now = *design;
  CALL(recompute_design_stats, ARG32(ds_far(bp_near(DESIGN_AT))));
  return now;
}

/* What the ships of a fleet are worth in one mineral, or in resources: the designs' costs times the ships, a quarter of that for the
 * designs flagged ShipDesign.flags bit 7. */
static uint32_t ships_value(const struct Fleet *f, bool resources, uint16_t mineral, bool copy)
{
  uint32_t value = 0;
  const uint32_t designs = player_designs(f->owner);
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    const int16_t count = (int16_t)f->ship_count[slot];
    if (count <= 0) continue;
    const struct ShipDesign *design = design_for_scrap(designs, slot, copy);
    uint32_t amount = (uint32_t)count * (uint32_t)(resources ? design->resources : design->minerals[mineral]);
    if ((design->flags & OLD_TECHNOLOGY) != 0) amount = (uint32_t)idiv32((int32_t)amount, 4);
    value += amount;
  }
  return value;
}

/* How much of the ships' value comes back: 3/4 for a colony ship, 4/5 at a starbase (9/10 when the planet's owner has trait 5), a third
 * at a planet without one (9/20 with the trait) and in deep space. */
static uint32_t recovered_value(uint32_t value, uint16_t task, bool starbase, bool bonus, bool in_space)
{
  if (task == WAYPOINT_TASK_COLONIZE) return (uint32_t)idiv32((int32_t)(value * 3u), 4);
  if (in_space) return (uint32_t)idiv32((int32_t)value, 3);
  if (starbase) return (uint32_t)(bonus ? idiv32((int32_t)(value * 9u), 10) : idiv32((int32_t)(value * 4u), 5));
  return (uint32_t)(bonus ? idiv32((int32_t)(value * 9u), 20) : idiv32((int32_t)value, 3));
}

/* The fleet is used up: the colonists found the colony (colonize) or join the planet's if it is the owner's (scrap). */
static void finish_scrap(uint32_t fleet, uint16_t task)
{
  struct Fleet *f = FAR_AT(struct Fleet, fleet);
  g_current_player = NO_PLAYER;
  g_ui_flags_e_maybe &= (uint8_t)~SCRAPPING;
  delete_order_messages(f);
  f->flags |= FLEET_FLAG_EMPTY;
  if (task == WAYPOINT_TASK_COLONIZE) {
    CALL(add_landing, ARG32(fleet), ARG32(ds_far(bp_near(PLANET_AT))), ARG32(f->cargo[CARGO_COLONISTS]));
  } else if (f->planet_id != FLEET_IN_DEEP_SPACE) {
    struct Planet *p = FAR_AT(struct Planet, planet_at(f->planet_id));
    if (p->owner == f->owner) p->surface_cargo[CARGO_COLONISTS] += f->cargo[CARGO_COLONISTS];
  }
  finish_order(fleet);
}

/* The messages about a scrap at a planet whose owner has trait 5: he also gets the resources of the ships. */
static void report_scrap_with_resources(uint32_t fleet, uint32_t total, uint32_t resources, bool starbase)
{
  const struct Fleet *f = FAR_AT(struct Fleet, fleet);
  const uint16_t plus = starbase ? 1 : 0;
  send_message(f->owner, (uint16_t)(MSG_SCRAP_RESOURCES + plus), SCRAP_SUBJECT, fleet_name(fleet), ARG32(total),
               PLANET_HERE.id, ARG32(resources), 0);
  uint16_t message = (uint16_t)(MSG_SCRAP_OWNER_RESOURCES + plus);
  uint16_t detail = NO_DETAIL;
  if (starbase) {
    const int16_t answer = learn_from_scrapping(PLANET_HERE.owner);
    if (answer != 0) {
      message = answer < 0 ? MSG_SCRAP_OWNER_RESOURCES_LESS : MSG_SCRAP_OWNER_RESOURCES_MORE;
      detail = answer < 0 ? (uint16_t)(0xffff - (uint16_t)answer) : (uint16_t)(answer - 1);
    } else {
      detail = 0;
      SCRAP_SUBJECT = PLANET_HERE.id;
    }
  } else {
    SCRAP_SUBJECT = PLANET_HERE.id;
  }
  send_message(PLANET_HERE.owner, message, SCRAP_SUBJECT, f->id, ARG32(total), PLANET_HERE.id, ARG32(resources), detail);
}

/* The messages about a scrap into minerals: in deep space the salvage is created (30:0x183a), at a planet its owner is told. */
static void report_scrap(uint32_t fleet, uint32_t total, bool starbase)
{
  const struct Fleet *f = FAR_AT(struct Fleet, fleet);
  if (PLANET_HERE.id == PLANET_NONE) {
    BP_LOCAL(uint32_ua, SALVAGE_OUT_AT) = 0;
    CALL(add_salvage, bp_near(SALVAGE_OUT_AT), ARG32(ds_far(bp_near(PLANET_CARGO_AT))), fleet_id_owner(f->id), bp_near(WAYPOINT_AT));
    const uint16_t salvage_id = FAR_AT(struct MapObject, BP_LOCAL(uint32_ua, SALVAGE_OUT_AT))->id_kind;
    send_message2(f->owner, MSG_SCRAP_IN_SPACE, MSG_SUBJECT_MAP_OBJECT, salvage_id, fleet_name(fleet));
    return;
  }
  const uint16_t plus = starbase ? 1 : 0;
  send_message(f->owner, (uint16_t)(MSG_SCRAPPED + plus), SCRAP_SUBJECT, fleet_name(fleet), ARG32(total),
               PLANET_HERE.id, 0, 0, 0);
  uint16_t message = (uint16_t)(MSG_SCRAP_OWNER + plus);
  uint16_t detail = NO_DETAIL;
  if (starbase) {
    const int16_t answer = learn_from_scrapping(PLANET_HERE.owner);
    if (answer != 0) {
      message = answer < 0 ? MSG_SCRAP_NEW_PART : MSG_SCRAP_NEW_LEVEL;
      detail = answer < 0 ? (uint16_t)(0xffff - (uint16_t)answer) : (uint16_t)(answer - 1);
    } else {
      detail = 0;
      SCRAP_SUBJECT = PLANET_HERE.id;
    }
  }
  send_message(PLANET_HERE.owner, message, SCRAP_SUBJECT, f->id, ARG32(total), PLANET_HERE.id, detail, 0, 0);
}

/* Colonize (any phase) and scrap (phase 1): a colony ship founds a colony, a scrapped fleet gives its ships' value to the planet (or
 * as salvage in space) with its minerals and colonists; the fleet is gone afterwards. */
static void colonize_or_scrap_order(uint32_t fleet, uint16_t task)
{
  struct Fleet *f = FAR_AT(struct Fleet, fleet);
  const uint16_t subject = (uint16_t)(f->id | FLEET_SUBJECT_FLAG);
  if (f->planet_id == FLEET_IN_DEEP_SPACE) {
    if (task == WAYPOINT_TASK_COLONIZE) {
      order_message2(f, MSG_COLONIZE_NO_PLANET, 0);
      finish_order(fleet);
      return;
    }
    PLANET_HERE.id = PLANET_NONE;
    PLANET_HERE.owner = OWNER_NONE;
    PLANET_HERE.flags = (uint8_t)(PLANET_HERE.flags & ~PLANET_FLAG_HAS_STARBASE);
  } else if (!read_planet_here(f->planet_id) && task == WAYPOINT_TASK_COLONIZE) {
    finish_order(fleet);
    return;
  }
  if (task == WAYPOINT_TASK_COLONIZE) {
    if (PLANET_HERE.owner != OWNER_NONE) {
      send_message(f->owner, MSG_COLONIZE_POPULATED, subject, f->id, PLANET_HERE.id, PLANET_HERE.id, 0, 0, 0, 0);
      finish_order(fleet);
      return;
    }
    if (f->cargo[CARGO_COLONISTS] == 0) {
      order_message2(f, MSG_COLONIZE_NO_COLONISTS, PLANET_HERE.id);
      finish_order(fleet);
      return;
    }
  }
  /* does any ship carry a colonisation part (category 0x1000, item 0 or 1)? */
  memset(g_loot_tech_levels, 0, LOOT_TALLY_SIZE);
  bool colony_part = false;
  const uint32_t designs = player_designs(f->owner);
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    if ((int16_t)f->ship_count[slot] <= 0) continue;
    CALL(tally_design_parts, ARG32(player_ship_design(f->owner, slot)), f->owner);
    const struct ShipDesign *design = design_of(designs, slot);
    for (uint16_t part = 0; part < design->slot_count; part++)
      if (design->slots[part].category == PARTS_MECHANICAL && design->slots[part].item <= LAST_COLONY_MODULE) colony_part = true;
  }
  if (task == WAYPOINT_TASK_COLONIZE && !colony_part) {
    send_message(f->owner, MSG_COLONIZE_NO_MODULE, subject, f->id, PLANET_HERE.id, f->id, 0, 0, 0, 0);
    finish_order(fleet);
    return;
  }
  /* the value of the ships and the cargo in each mineral goes to the planet (or into the scrap array) */
  const bool starbase = (PLANET_HERE.flags & PLANET_FLAG_HAS_STARBASE) != 0;
  const bool bonus = task == WAYPOINT_TASK_SCRAP && PLANET_HERE.owner != OWNER_NONE && player_trait(PLANET_HERE.owner, RACE_TRAIT_ULTIMATE_RECYCLING);
  const bool copy = player_trait(f->owner, RACE_TRAIT_BLEEDING_EDGE);
  g_ui_flags_e_maybe |= SCRAPPING;
  g_current_player = f->owner;
  uint32_t total = 0;
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
    const uint32_t value = recovered_value(ships_value(f, false, mineral, copy), task, starbase, bonus, PLANET_HERE.id == PLANET_NONE) + f->cargo[mineral];
    total += value;
    if (PLANET_HERE.id == PLANET_NONE)
      PLANET_HERE.surface_cargo[mineral] = value;
    else
      FAR_AT(struct Planet, planet_at(PLANET_HERE.id))->surface_cargo[mineral] +=
          value;
  }
  SCRAP_SUBJECT = PLANET_HERE.id;
  if (bonus) {
    /* the owner of the planet also gets the resources of the ships, shared out by 9:0x4de8 */
    uint32_t resources = ships_value(f, true, 0, copy);
    if ((int32_t)resources > 0xffff) resources = 0xffff;
    uint16_ua *extra = FAR_AT(uint16_ua, g_planet_scrap_resources + (uint16_t)(PLANET_HERE.id * sizeof(uint16_t)));
    *extra = (uint16_t)(*extra + resources);
    if ((int32_t)resources > 0 && PLANET_HERE.owner != OWNER_NONE) {
      const int32_t share = CALLS(planet_resources_per_year, ARG32(ds_far(bp_near(PLANET_AT))), PLANET_HERE.owner);
      resources = (uint32_t)idiv32((int32_t)(resources * (uint32_t)share), (int32_t)(resources + (uint32_t)share));
    }
    report_scrap_with_resources(fleet, total, resources, starbase);
  } else {
    report_scrap(fleet, total, starbase);
  }
  finish_scrap(fleet, task);
}

/* The order of the first waypoint of one fleet, by its task. */
static void run_waypoint_order(uint16_t phase, uint32_t fleet, uint16_t *fleet_index)
{
  WP_COPY = *FLEET_WAYPOINT(FAR_AT(struct Fleet, fleet)->waypoints, 0);
  const uint16_t task = waypoint_task(&WP_COPY);
  switch (task) {
    case WAYPOINT_TASK_TRANSPORT:
      carry_out_transport(phase, fleet);
      break;
    case WAYPOINT_TASK_SCRAP:
      if (phase != PHASE_FIRST) break;
      colonize_or_scrap_order(fleet, task);
      break;
    case WAYPOINT_TASK_COLONIZE:
      colonize_or_scrap_order(fleet, task);
      break;
    case WAYPOINT_TASK_REMOTE_MINING:
      remote_mining_order(phase, fleet);
      break;
    case WAYPOINT_TASK_ROUTE:
      if (route_order(phase, fleet)) merge_order(phase, fleet);
      break;
    case WAYPOINT_TASK_MERGE:
      merge_order(phase, fleet);
      break;
    case WAYPOINT_TASK_TRANSFER:
      if (phase == PHASE_LAST) transfer_order(fleet, fleet_index);
      break;
    case WAYPOINT_TASK_NONE:
    case WAYPOINT_TASK_LAY_MINES:
      lay_mines_order(phase, fleet, task);
      break;
    default:
      break;
  }
}

/* execute_waypoint_orders: every fleet carries out the order at the waypoint where it is, as far as it belongs to this phase.
 * Tag: 22:0x3ec6 FUN_10a8_3ec6, FAR CDECL (phase: PHASE_); no result. */
DECOMP(22, 0x3ec6, execute_waypoint_orders, FAR_CDECL)
void execute_waypoint_orders(uint16_t phase)
{
  enum { FRAME = 366, ORDERS_DONE = 128, DONE_IN_PHASE = 96 }; /* the last two: Fleet.last_move */
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t at;
  for (uint16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (phase == PHASE_FIRST) fleet->last_move &= (uint8_t)~DONE_IN_PHASE;
    if ((fleet->flags & FLEET_FLAG_EMPTY) == 0 && (fleet->last_move & ORDERS_DONE) == 0) run_waypoint_order(phase, at, &n);
  }
  FRAME_LEAVE();
}
