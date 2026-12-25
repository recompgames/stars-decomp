/* Decompiled code segment 20 (NE segment 20, selector 0x00A0): the turn of a computer player of kind 5 (ai_player_turn in segment 17 picks it). It lives on
 * warfleets with bombers, mines unowned planets with robots and throws minerals from planet to planet.
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg20.c.
 *
 * A helper without a DECOMP line has no frame: it works in the frame of the function that calls it. */
#include <string.h>

#include "src/pane.h"

enum { NO_DESIGN = 0xffff, WHOLE_RECORD = 0xffff /* store a buffer in the record it came from */ };
enum { COMPUTERS_ALLIED = 16 /* g_game_flags: the computer players spare each other */, COMPUTERS_ALLIED_SHIFT = 4 };
/* Player.tech_levels */
enum { ENERGY, WEAPONS, PROPULSION, CONSTRUCTION, ELECTRONICS, BIOTECHNOLOGY };
/* What the design slots are for. Slot 7 has a second design of a colony ship until it is needed for a battleship. */
enum {
  MINE_LAYER = 0, COLONY_SHIP = 1, WARSHIP = 2, WARSHIP_LAST = 4, BATTLESHIP = 5, BATTLESHIP_LAST = 7, SPARE_COLONY_SHIP = 7, BOMBER = 8, BOMBER_LAST = 9,
  FREIGHTER = 10, FREIGHTER_LAST = 11, RAIDER = 12, RAIDER_LAST = 13, ROBOT_MINER = 14, ROBOT_MINER_LAST = 15
};

/* ---- the tables of the game ---- */

static struct Player *me(void) { return player_row(g_current_player); }
static uint16_t my_level(void) { return (me()->status_flags & PLAYER_AI_LEVEL_MASK) / 4; }
static struct Fleet *selected_fleet(void) { return &NEAR_AT(struct Fleet, DS_CURRENT_FLEET); }
static struct Waypoint *selected_waypoint(uint16_t n) { return FLEET_WAYPOINT(selected_fleet()->waypoints, n); }
/* Entry n of the fleets, of the own planets and of all known planets; 0 = there are no more. */
static uint32_t fleet_at(int16_t n) { return n < (int16_t)g_fleet_count ? fleet_table_entry((uint16_t)n) : 0; }
static uint32_t own_planet_at(int16_t n) { return n < (int16_t)g_object_ptr_count ? own_planet_entry((uint16_t)n) : 0; }
static uint32_t known_planet_at(uint16_t n)
{
  return n < g_planet_count ? MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + n * sizeof(struct Planet))) : 0;
}
static bool has_starbase(const struct Planet *planet) { return (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0; }
static int32_t colonists_of(const struct Planet *planet) { return (int32_t)planet->surface_cargo[CARGO_COLONISTS]; }
static uint16_t sum_of_concentrations(const struct Planet *planet)
{
  return (uint16_t)(planet->mineral_concentration_maybe[0] + planet->mineral_concentration_maybe[1] + planet->mineral_concentration_maybe[2]);
}
/* The first mineral of which a planet has less than this, or MINERAL_COUNT. */
static uint16_t first_short_mineral(const struct Planet *planet, int32_t wanted)
{
  uint16_t mineral = 0;
  while (mineral < MINERAL_COUNT && (int32_t)planet->surface_cargo[mineral] >= wanted) mineral++;
  return mineral;
}
static bool design_is_free(uint16_t slot) { return (own_ship_design(slot)->flags & DESIGN_FLAG_FREE) != 0; }
static bool computers_allied(void) { return (g_game_flags & COMPUTERS_ALLIED) != 0; }
static uint16_t roll(uint16_t sides) { return CALL16(random_below, sides); }
static int32_t distance_between(uint32_t place, uint32_t other) { return (int32_t)CALL(distance_squared, ARG32(place), ARG32(other)); }

/* ---- orders for a fleet ---- */

static void select_fleet(const struct Fleet *fleet) { CALL(select_object, OBJECT_FLEET, fleet->id); }
static void store_selected_fleet(void) { CALL(fleet_record_io, WHOLE_RECORD, DS_CURRENT_FLEET); }
static uint16_t task_here(const struct Fleet *fleet) { return FLEET_WAYPOINT(fleet->waypoints, 0)->flags & WAYPOINT_TASK_MASK; }
static bool is_under_way(const struct Fleet *fleet) { return (int16_t)fleet->waypoint_count > 1; }
/* Is the fleet under way to a target of this kind (WAYPOINT_TARGET_*)? */
static bool heads_for(const struct Fleet *fleet, uint16_t target_kind)
{
  return is_under_way(fleet) && (FLEET_WAYPOINT(fleet->waypoints, 1)->flags & WAYPOINT_TARGET_MASK) == target_kind;
}
/* Take the waypoints away. */
static void stop_fleet(const struct Fleet *fleet)
{
  select_fleet(fleet);
  selected_fleet()->waypoint_count = 1;
  FAR_AT(struct ListHeader, selected_fleet()->waypoints)->count = 1;
  store_selected_fleet();
}
static void give_task_here(const struct Fleet *fleet, uint16_t task)
{
  enum { FOR_EVER = 5 /* years to lay mines */ };
  select_fleet(fleet);
  struct Waypoint *here = selected_waypoint(0);
  here->flags = (uint16_t)((here->flags & ~WAYPOINT_TASK_MASK) | task);
  if (task == WAYPOINT_TASK_LAY_MINES) here->cargo_orders[0] = here->cargo_orders[1] = FOR_EVER;
  store_selected_fleet();
}
/* Fill in where the new waypoint in the frame is and what to do there (order: warp and task), and send a fleet there. The top bits of the flags and all other
 * fields stay as they are: that is what the stack held when the caller did not clear the waypoint. */
enum { WARP_4 = 4 << WAYPOINT_WARP_SHIFT, WARP_6 = 6 << WAYPOINT_WARP_SHIFT, WAYPOINT_KEPT_BITS = 57344 };
static uint16_t send_fleet(uint32_t fleet, int16_t waypoint_at, uint16_t target_kind, uint16_t target_id, uint32_t place, uint16_t order)
{
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, waypoint_at);
  waypoint->x = (uint16_t)place;
  waypoint->y = (uint16_t)(place >> 16);
  waypoint->target_id = target_id;
  waypoint->flags = (uint16_t)((waypoint->flags & WAYPOINT_KEPT_BITS) | WAYPOINT_FLAG_1000 | target_kind | order);
  return CALL16(set_fleet_destination, ARG32(fleet), bp_near(waypoint_at), 0);
}
static uint16_t send_to_planet(uint32_t fleet, int16_t waypoint_at, uint16_t planet_id, uint16_t order)
{
  return send_fleet(fleet, waypoint_at, WAYPOINT_TARGET_PLANET, planet_id, planet_position(planet_id), order);
}
static void load_cargo(const struct Fleet *fleet, uint16_t cargo, uint16_t amount)
{
  CALL(move_cargo, OBJECT_PLANET, fleet->planet_id, OBJECT_FLEET, fleet->id, cargo, amount);
  CALL(fleet_record_io, fleet->id, DS_CURRENT_FLEET);
}
/* The best planet to attack, seen from a planet; when the computer players are allied, first one of the others. 0 = none. */
static uint32_t planet_to_attack(uint32_t from)
{
  uint32_t target = computers_allied() ? CALL(best_planet_by, ARG32(from), ARG32(FN_cb_score_human_planet_by_distance)) : 0;
  if (target == 0) target = CALL(best_planet_by, ARG32(from), ARG32(FN_cb_score_planet_by_distance));
  return target;
}

/* ai5_fleet_strong_enough: does a fleet have enough warships to attack? A battleship counts two, and one with bombs helps when it is needed.
 * Tag: 20:0x2cbc FUN_1098_2cbc, FAR CDECL (fleet: far pointer, strength: near pointer or 0); AX = 1, with the strength stored, or 0. */
DECOMP(20, 0x2cbc, ai5_fleet_strong_enough, FAR_CDECL)
uint16_t ai5_fleet_strong_enough(uint32_t fleet_at, uint16_t out)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint16_t strength = 0;
  for (uint16_t slot = WARSHIP; slot <= BATTLESHIP_LAST; slot++) strength = (uint16_t)(strength + fleet->ship_count[slot] * (slot < BATTLESHIP ? 1 : 2));
  if (g_ai_threshold_0 > (int16_t)strength) {
    for (uint16_t slot = BOMBER; slot <= BOMBER_LAST; slot++)
      if (!design_is_free(slot) && own_ship_design(slot)->hull == HULL_BATTLESHIP) strength = (uint16_t)(strength + fleet->ship_count[slot] * 2);
    if (g_ai_threshold_0 >= (int16_t)strength) return 0;
  }
  if (out != 0) NEAR_AT(uint16_ua, out) = strength;
  return 1;
}

/* ai5_send_fleet_to_best_planet: send robot miners to the own planet within 72 light years that has the richest ground.
 * Tag: 20:0x2286 FUN_1098_2286, FAR CDECL (fleet: far pointer); AX = what set_fleet_destination answers, 0 = the fleet stays, no planet is a fifth
 * better. */
DECOMP(20, 0x2286, ai5_send_fleet_to_best_planet, FAR_CDECL)
uint16_t ai5_send_fleet_to_best_planet(uint32_t at)
{
  enum { FRAME = 34, WAYPOINT_AT = -34, RANGE = 72 * 72 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  uint32_t planet_at, best_planet = 0;
  int16_t score_here = 0, best_score = 0;
  for (int16_t n = 0; (planet_at = own_planet_at(n)) != 0; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, planet_at);
    if (distance_between(fleet->xy, planet_position(planet->id)) >= RANGE) continue;
    const uint8_t *concentration = planet->mineral_concentration_maybe;
    int16_t score = (int16_t)(concentration[CARGO_IRONIUM] * 8 + concentration[CARGO_BORANIUM] * 10 + concentration[CARGO_GERMANIUM] * 7);
    if (fleet->planet_id == planet->id) score_here = score;
    if (best_score < score) {
      best_planet = planet_at;
      best_score = score;
    }
  }
  uint16_t sent = 0;
  if (best_planet != 0 && (int16_t)(score_here * 6) / 5 < best_score)
    sent = send_to_planet(at, WAYPOINT_AT, FAR_AT(struct Planet, best_planet)->id, WARP_6 | WAYPOINT_TASK_NONE);
  FRAME_LEAVE();
  return sent;
}

/* ---- the orders of a warfleet ---- */

/* Has the roll of the dice for a fleet that is `times` as strong as it needs to be come out right? */
static bool strong_and_lucky(int16_t strength, int16_t times, int16_t chance) { return g_ai_threshold_0 * times < strength && CALLS(random_below, 10) < chance; }
enum { STRONG = 60, VERY_STRONG = 120 };
static bool very_strong_and_lucky(int16_t strength) { return strength > VERY_STRONG && roll(10) < 7; }

/* Should a fleet at an own planet go and attack? */
static bool starts_attack(int16_t strength, int16_t bombers)
{
  if (g_ai_threshold_0 <= strength && g_ai_threshold_2 <= bombers) return true;
  if (my_level() <= 1 || (g_ai_threshold_0 * 2 >= strength && strength < STRONG)) return false;
  return roll(10) < 5 || strong_and_lucky(strength, 3, 7) || very_strong_and_lucky(strength);
}
/* Does a fleet keep the target it is under way to? The waypoint is in the frame. */
static bool keeps_target(const struct Fleet *fleet, const struct Waypoint *waypoint)
{
  enum { NEAR = 250 * 250 };
  int32_t distance = distance_between(fleet->xy, *(const uint32_ua *)waypoint);
  if ((waypoint->flags & WAYPOINT_TARGET_MASK) == WAYPOINT_TARGET_FLEET) return distance <= NEAR;
  if ((waypoint->flags & WAYPOINT_TARGET_MASK) != WAYPOINT_TARGET_PLANET) return false;
  uint32_t at = CALL(planet_by_id, waypoint->target_id);
  if (at == 0) return true;
  const struct Planet *planet = FAR_AT(struct Planet, at);
  return (planet->owner != OWNER_NONE && (planet->owner != g_current_player || has_starbase(planet))) || planet->turn != g_current_turn;
}

/* ai5_order_fleet: a warfleet goes on with what it does, attacks a planet, goes home to a starbase, or hunts the nearest foreign fleet.
 * Tag: 20:0x2998 FUN_1098_2998, FAR CDECL (fleet: far pointer); no result.
 * A bug of the original: when ai5_fleet_strong_enough answers 0 the strength is what the stack held. */
DECOMP(20, 0x2998, ai5_order_fleet, FAR_CDECL)
void ai5_order_fleet(uint32_t at)
{
  enum { FRAME = 28, WAYPOINT_AT = -28, STRENGTH_AT = -10, ENEMY_RANGE = 450 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (is_under_way(fleet)) {
    BP_LOCAL(struct Waypoint, WAYPOINT_AT) = *FLEET_WAYPOINT(fleet->waypoints, 1);
    if (keeps_target(fleet, &BP_LOCAL(struct Waypoint, WAYPOINT_AT))) {
      FRAME_LEAVE();
      return;
    }
  }
  (void)ai5_fleet_strong_enough(at, bp_near(STRENGTH_AT));
  const int16_t strength = BP_LOCAL(int16_ua, STRENGTH_AT), bombers = (int16_t)(fleet->ship_count[BOMBER] + fleet->ship_count[BOMBER_LAST]);
  fleet->flags |= FLEET_FLAG_ORDERED;
  select_fleet(fleet);
  if (fleet->planet_id == PLANET_NONE) {
    CALL(send_fleet_to_enemy_planet, ARG32(at), ENEMY_RANGE);
    FRAME_LEAVE();
    return;
  }
  uint32_t here = CALL(planet_by_id, fleet->planet_id);
  const uint16_t owner = FAR_AT(struct Planet, here)->owner;
  bool attack = false, go_home = false;
  if (owner == g_current_player) {
    attack = starts_attack(strength, bombers);
  } else if (g_ai_threshold_1 <= strength && g_ai_threshold_3 <= bombers) {
    attack = owner == OWNER_NONE; /* else the siege goes on */
  } else {
    CALL(clear_fleet_task, ARG32(at), 0);
    attack = my_level() > 1 && (strong_and_lucky(strength, 2, 5) || strong_and_lucky(strength, 4, 7) || very_strong_and_lucky(strength));
    go_home = !attack;
  }
  if (attack || go_home) {
    uint32_t target = attack ? planet_to_attack(here) : CALL(nearest_planet_that, ARG32(here), ARG32(FN_cb_own_planet_with_starbase));
    if (target != 0) {
      uint16_t planet_id = FAR_AT(struct Planet, target)->id;
      planet_info(planet_id)->attack_worth |= WORTH_TAKEN;
      (void)send_to_planet(at, WAYPOINT_AT, planet_id, WARP_4 | WAYPOINT_TASK_NONE);
    } else if ((target = CALL(nearest_fleet_that, ARG32(at), ARG32(FN_cb_owner_not_current_player))) != 0) {
      const struct Fleet *enemy = FAR_AT(struct Fleet, target);
      (void)send_fleet(at, WAYPOINT_AT, WAYPOINT_TARGET_FLEET, enemy->id, enemy->xy, WARP_4 | WAYPOINT_TASK_NONE);
    }
  }
  FRAME_LEAVE();
}

/* ---- the orders of a freighter ---- */

enum { FREIGHTER_RANGE = 200 * 200, FAR_TRIP = 150 * 150, LONG_TRIP = 100 * 100, MIDDLE_TRIP = 50 * 50 };

/* The part of a cargo that a freighter takes: what fits in its hold. */
static int32_t load_for(uint32_t at, int32_t share)
{
  enum { CARGO_ROOM = 2 };
  uint32_t room = CALL(fleet_capacity, ARG32(at), CARGO_ROOM);
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) room -= FAR_AT(struct Fleet, at)->cargo[mineral];
  return share < (int32_t)room ? share : (int32_t)room;
}
/* How many resources a planet makes less in a year without some of its colonists. */
static int16_t resources_from(uint32_t planet, uint32_t colonists)
{
  uint32_ua *all = (uint32_ua *)&FAR_AT(struct Planet, planet)->surface_cargo[CARGO_COLONISTS];
  uint16_t with = CALL16(planet_resources_per_year, ARG32(planet), g_current_player);
  *all -= colonists;
  uint16_t without = CALL16(planet_resources_per_year, ARG32(planet), g_current_player);
  *all += colonists;
  return (int16_t)(with - without);
}
/* Move colonists from a full planet to the planet where they work best; some die on a long trip. The result is that planet, 0 = it is not worth it. */
static uint32_t load_colonists(uint32_t at, uint32_t here)
{
  enum { FULL_PERCENT = 25, COLONISTS_TO_LEAVE = 1000, BOUND = 1 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  const struct Planet *start = FAR_AT(struct Planet, here);
  if (here == 0 || start->owner != g_current_player || CALLS(planet_capacity_percent, ARG32(here)) <= FULL_PERCENT || colonists_of(start) < COLONISTS_TO_LEAVE)
    return 0;
  const int32_t amount = load_for(at, colonists_of(start) / 20);
  if (amount <= 0) return 0;
  const int16_t loss = resources_from(here, (uint32_t)amount);
  int16_t best_gain = 0;
  uint32_t planet_at, target = 0;
  for (int16_t n = 0; (planet_at = own_planet_at(n)) != 0; n++) {
    struct Planet *planet = FAR_AT(struct Planet, planet_at);
    if (planet_at == here || (planet_info(planet->id)->freighter_bound & BOUND) != 0) continue;
    int32_t distance = distance_between(fleet->xy, planet_position(planet->id));
    if (distance > FREIGHTER_RANGE) continue;
    int32_t dead_percent = distance > FAR_TRIP ? 12 : distance > LONG_TRIP ? 9 : distance > MIDDLE_TRIP ? 6 : 3;
    uint32_t arriving = (uint32_t)(amount - mul32(dead_percent, amount) / 100);
    planet->surface_cargo[CARGO_COLONISTS] += arriving;
    int16_t gain = resources_from(planet_at, arriving);
    planet->surface_cargo[CARGO_COLONISTS] -= arriving;
    if (gain > best_gain) {
      best_gain = gain;
      target = planet_at;
    }
  }
  if (target == 0 || (int16_t)(loss + 5) > best_gain || ((int16_t)(loss + 10) > best_gain && g_current_turn > 80) ||
      ((int16_t)(loss + 15) > best_gain && g_current_turn > 160)) return 0;
  select_fleet(fleet);
  load_cargo(fleet, CARGO_COLONISTS, (uint16_t)amount);
  planet_info(FAR_AT(struct Planet, target)->id)->freighter_bound |= BOUND;
  return target;
}
/* Take a mineral from a planet that has plenty to the one that has least of it; 0 = no planet is that short. */
static uint32_t load_minerals(uint32_t at, uint32_t here)
{
  enum { PLENTY = 2500, LITTLE = 1000, VERY_LITTLE = 200 };
  if (here == 0) return 0;
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  const struct Planet *start = FAR_AT(struct Planet, here);
  uint16_t mineral = 0;
  while (mineral < MINERAL_COUNT && (int32_t)start->surface_cargo[mineral] < PLENTY) mineral++;
  if (mineral == MINERAL_COUNT) return 0;
  int32_t least = LITTLE;
  uint32_t planet_at, target = 0;
  for (int16_t n = 0; (planet_at = own_planet_at(n)) != 0; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, planet_at);
    if (planet_at == here || distance_between(fleet->xy, planet_position(planet->id)) > FREIGHTER_RANGE) continue;
    if ((int32_t)planet->surface_cargo[mineral] >= least) continue;
    least = (int32_t)planet->surface_cargo[mineral];
    target = planet_at;
  }
  if (target == 0 || least >= VERY_LITTLE) return 0;
  const int32_t amount = load_for(at, (int32_t)start->surface_cargo[mineral] / 5);
  if (amount > 0) select_fleet(fleet);
  load_cargo(fleet, mineral, (uint16_t)amount);
  return target;
}
/* The fullest planet; far ones count a few percent less. */
static uint32_t fullest_planet(uint32_t at, uint32_t here)
{
  int16_t best = 0;
  uint32_t planet, target = 0;
  for (int16_t n = 0; (planet = own_planet_at(n)) != 0; n++) {
    if (planet == here) continue;
    int32_t distance = distance_between(FAR_AT(struct Fleet, at)->xy, planet_position(FAR_AT(struct Planet, planet)->id));
    if (distance > FREIGHTER_RANGE) continue;
    int16_t percent = (int16_t)(CALL16(planet_capacity_percent, ARG32(planet)) - (distance > FAR_TRIP ? 6 : distance > LONG_TRIP ? 4 : distance > MIDDLE_TRIP ? 2 : 0));
    if (best >= percent) continue;
    best = percent;
    target = planet;
  }
  return target;
}

/* ai5_choose_target_planet: load a freighter with colonists or minerals and send it to the planet that needs them; an empty one goes to a full planet.
 * Tag: 20:0x23ba FUN_1098_23ba, FAR CDECL (fleet: far pointer); AX = the planet id, 0xffff = it stays. */
DECOMP(20, 0x23ba, ai5_choose_target_planet, FAR_CDECL)
uint16_t ai5_choose_target_planet(uint32_t at)
{
  enum { FRAME = 56, WAYPOINT_AT = -48 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t here = 0, target = 0;
  uint16_t goal = PLANET_NONE;
  if (FAR_AT(struct Fleet, at)->planet_id != PLANET_NONE) {
    here = CALL(planet_by_id, FAR_AT(struct Fleet, at)->planet_id);
    target = load_colonists(at, here);
    if (target == 0) target = load_minerals(at, here);
  }
  if (target == 0) target = fullest_planet(at, here);
  if (target != 0) {
    struct Waypoint *waypoint = memset(&BP_LOCAL(struct Waypoint, WAYPOINT_AT), 0, sizeof(struct Waypoint));
    for (uint16_t cargo = CARGO_IRONIUM; cargo <= CARGO_COLONISTS; cargo++) waypoint->cargo_orders[cargo] = ORDER_UNLOAD_ALL << ORDER_TYPE_SHIFT;
    uint16_t planet_id = FAR_AT(struct Planet, target)->id;
    if (send_to_planet(at, WAYPOINT_AT, planet_id, WARP_4 | WAYPOINT_TASK_TRANSPORT) != 0) goal = planet_id;
  }
  FRAME_LEAVE();
  return goal;
}

/* ---- designs ---- */

/* The data behind the functions in the code segment: lists of parts for the designs (one slot kind for each slot of the hull), with for each list where it
 * starts, and the list of research goals. The far pointers go to functions of segment 18. */
enum { PART_LISTS = 7265, GOALS = 7575, GOAL_COUNT = 8 };
static const uint8_t part_lists[] = {0,  7,   14,  21,  28,  35,  42,  49,  56,  63,  70,  74,  85,  96,  107, 118,
                                     129, 140, 151, 162, 173, 175, 181, 187, 191, 194, 201, 208, 215, 222, 235};
enum {
  DESTROYER_LIST = 0, NEW_DESTROYER_LIST = 4, B52_LIST = 8, MINE_LAYER_LIST = 10, BATTLESHIP_LIST = 11, NEW_BATTLESHIP_LIST = 15, BOMBER_LIST = 19,
  COLONY_SHIP_LIST = 20, MINER_LIST = 21, ULTRA_MINER_LIST = 22, MINI_MINER_LIST = 23, FREIGHTER_LIST = 24, CRUISER_LIST = 25, NUBIAN_BATTLESHIP_LIST = 29,
  NUBIAN_RAIDER_LIST = 30, LISTS = 4 /* from each of the lists with a choice */, TRIES = 5
};

static bool make_design(uint16_t slot, uint16_t hull, uint16_t list) { return CALL16(create_design_in_slot, slot, hull, PART_LISTS + part_lists[list], SEG_SEL(20)) != 0; }
/* A design with one of four lists of parts, picked at random; the race may not have the parts of all of them. */
static void random_design(uint16_t slot, uint16_t hull, uint16_t first_list)
{
  for (int16_t i = 0; i < TRIES && !make_design(slot, hull, (uint16_t)(first_list + roll(LISTS))); i++) {}
}
/* Is the design in the slot before this one more than `turns` old? */
static bool design_before_older_than(uint16_t slot, uint16_t turns) { return (uint16_t)(g_current_turn - own_ship_design((uint16_t)(slot - 1))->turn_designed) > turns; }
static bool slot_is_next(uint16_t slot, uint16_t first, uint16_t turns)
{
  return design_is_free(slot) && (slot == first || (!design_is_free((uint16_t)(slot - 1)) && design_before_older_than(slot, turns)));
}
/* Delete a design; the copy that is stored is in the frame of the caller. */
static void delete_design(uint16_t slot, int16_t copy_at)
{
  struct ShipDesign *copy = &BP_LOCAL(struct ShipDesign, copy_at);
  memcpy(copy, own_ship_design(slot), sizeof *copy);
  copy->flags |= DESIGN_FLAG_FREE;
  CALL(commit_design_to_slot_maybe, bp_near(copy_at), slot);
}
static bool has_no_ships(uint16_t slot) { return own_ship_design(slot)->total_remaining == 0; }
/* Can the player build a part? */
enum { PART_AT = -16 /* a PartRequest in the frame of ai5_turn and ai5_create_designs */ };
static bool can_build(uint16_t category, uint16_t item) { return CALL16(query_part, bp_near(PART_AT), category, item) == 1; }
static bool has_galaxy_scoop(uint16_t slot) { return own_ship_design(slot)->slots[0].item == ITEM_GALAXY_SCOOP; }

/* ai5_create_designs: the new ship designs of a computer player of kind 5.
 * Tag: 20:0x1da0 FUN_1098_1da0, FAR CDECL (); no result. */
DECOMP(20, 0x1da0, ai5_create_designs, FAR_CDECL)
void ai5_create_designs(void)
{
  enum { FRAME = 160, OLD_DESIGN_AT = -158 };
  FRAME_ENTER_REGS(FRAME, 2);
  const int8_t *tech = me()->tech_levels;
  for (uint16_t slot = ROBOT_MINER; slot <= ROBOT_MINER_LAST; slot++) {
    const bool good_player = my_level() >= 2;
    if (!design_is_free(slot) || (good_player && slot == ROBOT_MINER_LAST && tech[CONSTRUCTION] < 15)) continue;
    if (make_design(slot, good_player ? HULL_ULTRA_MINER : HULL_MAXI_MINER, good_player ? ULTRA_MINER_LIST : MINER_LIST) || slot != ROBOT_MINER) continue;
    if (good_player) (void)make_design(slot, HULL_MINER, ULTRA_MINER_LIST);
    else (void)make_design(slot, HULL_MINI_MINER, MINI_MINER_LIST);
  }
  if (design_is_free(RAIDER) && tech[WEAPONS] >= 5 && tech[PROPULSION] >= 6 && !make_design(RAIDER, HULL_NUBIAN, NUBIAN_RAIDER_LIST))
    random_design(RAIDER, HULL_DESTROYER, DESTROYER_LIST);
  if (design_is_free(RAIDER_LAST) && tech[WEAPONS] >= 10 && tech[PROPULSION] >= 9 && !make_design(RAIDER_LAST, HULL_NUBIAN, NUBIAN_RAIDER_LIST))
    random_design(RAIDER_LAST, HULL_DESTROYER, NEW_DESTROYER_LIST);
  if (design_is_free(FREIGHTER) && !make_design(FREIGHTER, HULL_LARGE_FREIGHTER, FREIGHTER_LIST)) (void)make_design(FREIGHTER, HULL_MEDIUM_FREIGHTER, FREIGHTER_LIST);
  if (design_is_free(FREIGHTER_LAST)) (void)make_design(FREIGHTER_LAST, HULL_LARGE_FREIGHTER, FREIGHTER_LIST);
  if (g_current_turn < 20 && !design_is_free(WARSHIP) && has_no_ships(WARSHIP)) delete_design(WARSHIP, OLD_DESIGN_AT);
  for (uint16_t slot = WARSHIP; slot <= WARSHIP_LAST; slot++)
    if (design_is_free(slot) && (slot == WARSHIP || design_before_older_than(slot, 20))) random_design(slot, HULL_CRUISER, CRUISER_LIST);
  if (g_current_turn < 40 && design_is_free(SPARE_COLONY_SHIP)) (void)make_design(SPARE_COLONY_SHIP, HULL_COLONY_SHIP, COLONY_SHIP_LIST);
  if (can_build(PARTS_ENGINES, ITEM_GALAXY_SCOOP) && !design_is_free(COLONY_SHIP) && has_no_ships(COLONY_SHIP) && !has_galaxy_scoop(COLONY_SHIP)) {
    delete_design(COLONY_SHIP, OLD_DESIGN_AT);
    (void)make_design(COLONY_SHIP, HULL_COLONY_SHIP, COLONY_SHIP_LIST);
  }
  for (uint16_t slot = BATTLESHIP; slot <= BATTLESHIP_LAST; slot++) {
    if (!slot_is_next(slot, BATTLESHIP, 20)) continue;
    uint16_t lists = slot == BATTLESHIP ? BATTLESHIP_LIST : NEW_BATTLESHIP_LIST;
    if (slot == BATTLESHIP_LAST && roll(2) != 0) lists = BATTLESHIP_LIST;
    if (roll(3) == 0 || !make_design(slot, HULL_NUBIAN, NUBIAN_BATTLESHIP_LIST)) random_design(slot, HULL_BATTLESHIP, lists);
  }
  for (uint16_t slot = BOMBER; slot <= BOMBER_LAST; slot++) {
    if (tech[WEAPONS] < 14 || !slot_is_next(slot, BOMBER, 15)) continue;
    if (!make_design(slot, HULL_BATTLESHIP, BOMBER_LIST)) (void)make_design(slot, HULL_B52_BOMBER, (uint16_t)(B52_LIST + slot - BOMBER));
  }
  if (own_ship_design(MINE_LAYER)->hull != HULL_FRIGATE && my_level() > 1 && has_no_ships(MINE_LAYER) && tech[BIOTECHNOLOGY] >= 4 && tech[ELECTRONICS] >= 5 &&
      tech[CONSTRUCTION] >= 6 && tech[PROPULSION] >= 6 && tech[ENERGY] >= 6) {
    delete_design(MINE_LAYER, OLD_DESIGN_AT);
    (void)make_design(MINE_LAYER, HULL_FRIGATE, MINE_LAYER_LIST);
  }
  FRAME_LEAVE();
}

/* ---- the turn: the designs and the ships there are ---- */

/* The frame of ai5_turn: what callees get the address of. */
enum {
  WAYPOINT_AT = -316 /* a waypoint, and before that a design to delete */, NEWEST_MINER_AT = -156, NEWEST_BATTLESHIP_AT = -154, NEWEST_WARSHIP_AT = -152,
  NEWEST_FREIGHTER_AT = -150, NEWEST_RAIDER_AT = -148, NEWEST_BOMBER_AT = -146, COLONIZERS_AT = -122, TWO_DRIVERS_AT = -114,
  CHOSEN_AT = -106 /* 16 bytes: the designs to split off, and later 10 bytes: the states of the starbase designs */,
  OUTDATED_AT = -96 /* 16 bytes: not 0 = ships of this design slot are out of date */, SHIP_COST_AT = -80, WORMHOLE_AT = -72,
  SPENT_AT = -56 /* four dwords: what the production queue of the planet costs */, BUDGET_AT = -40 /* four dwords: what the planet can spend */
};
struct Plan {
  uint16_t scratch; /* near pointer to a buffer for the production queue */
  uint16_t raider, robot_miner, freighter, bomber, warship, battleship; /* the newest design of each group, or NO_DESIGN */
  uint16_t colony_ship, last_battleship;
  bool has_spare_colony_ship, wants_colony_ship;
  int16_t raiders; /* ships; the rest are fleets, and the colony ships also those in the queues */
  int16_t miner_fleets, mine_layer_fleets, mine_layer_fleets_before, freighter_fleets, raider_fleets, warfleets, colonizers;
  int16_t genesis_devices; /* to build this turn */
};
static uint8_t *outdated(uint16_t slot) { return &BP_LOCAL(uint8_t, OUTDATED_AT + slot); }

/* The number of ships of some designs; the word at newest_at becomes the newest of them (or NO_DESIGN), and the old ones are noted. */
static int16_t count_ships(uint16_t first, uint16_t last, uint16_t life, int16_t newest_at)
{
  return CALLS(design_range_summary_maybe, first, last, life, bp_near(newest_at), bp_near(OUTDATED_AT));
}
/* Split the ships of two designs off from fleets with others. A bug of the original: it clears only ten of the 16 bytes of its list, so designs stay chosen, and
 * the last six lie on the first six of the outdated designs. */
static void split_off(uint16_t first, uint16_t last)
{
  enum { CHOSEN = 2, CLEARED = 10 };
  memset(&BP_LOCAL(uint8_t, CHOSEN_AT), 0, CLEARED);
  BP_LOCAL(uint8_t, CHOSEN_AT + first) = BP_LOCAL(uint8_t, CHOSEN_AT + last) = CHOSEN;
  CALL(split_fleets_by_design_maybe, bp_near(CHOSEN_AT));
}
/* The mask of the design slots first to last. */
static uint16_t slots(uint16_t first, uint16_t last) { return (uint16_t)((2u << last) - (1u << first)); }

/* How many warships and bombers a fleet needs to attack (g_ai_threshold_0 and _2) and to go on when it has lost some (_1 and _3): more as the game goes on. */
static void set_attack_strength(void)
{
  enum { MOST_WARSHIPS = 50, MOST_BOMBERS = 12, MOST_BOMBERS_LEFT = 3 };
  int16_t warships = g_current_turn > 130 ? (int16_t)((g_current_turn - 120) / 20 + 6) : 6;
  int16_t bombers = g_current_turn > 115 ? (int16_t)((g_current_turn - 100) / 22 + 6) : 6;
  if (warships > MOST_WARSHIPS) warships = MOST_WARSHIPS;
  if (bombers > MOST_BOMBERS) bombers = MOST_BOMBERS;
  g_ai_threshold_0 = (uint8_t)warships;
  g_ai_threshold_1 = (uint8_t)(warships / 2);
  g_ai_threshold_2 = (uint8_t)bombers;
  g_ai_threshold_3 = (uint8_t)(bombers / 2 - 1 > MOST_BOMBERS_LEFT ? MOST_BOMBERS_LEFT : bombers / 2 - 1);
}
/* Make room for a better robot miner: with the alien miner, or with the galaxy scoop. */
static void replace_robot_miner(void)
{
  enum { ROBOTS = 2 /* the slot of the hull */, REPLACED = 3 };
  if (design_is_free(ROBOT_MINER_LAST) || !can_build(PARTS_ROBOTS, ITEM_ALIEN_MINER)) return;
  uint16_t slot = ROBOT_MINER;
  if (own_ship_design(ROBOT_MINER)->slots[ROBOTS].item == ITEM_ALIEN_MINER) {
    slot = ROBOT_MINER_LAST;
    if (own_ship_design(ROBOT_MINER_LAST)->slots[ROBOTS].item == ITEM_ALIEN_MINER || !can_build(PARTS_ENGINES, ITEM_GALAXY_SCOOP) || has_galaxy_scoop(ROBOT_MINER)) return;
  }
  if (has_no_ships(slot)) delete_design(slot, WAYPOINT_AT);
  else *outdated(ROBOT_MINER) = REPLACED; /* a bug of the original: also when it is the last one */
}
static void renew_designs(struct Plan *plan)
{
  enum { MINER_LIFE = 5000, OUTDATED = 2 };
  const uint16_t life = g_current_turn < 120 ? 50 : g_current_turn < 200 ? 70 : 100;
  memset(outdated(0), 0, FLEET_DESIGN_SLOTS);
  plan->raiders = count_ships(RAIDER, RAIDER_LAST, life, NEWEST_RAIDER_AT);
  for (uint16_t slot = RAIDER; slot <= RAIDER_LAST; slot++)
    if (*outdated(slot) != 0 && !design_is_free(slot) && own_ship_design(slot)->hull == HULL_NUBIAN) *outdated(slot) = 0;
  (void)count_ships(ROBOT_MINER, ROBOT_MINER_LAST, MINER_LIFE, NEWEST_MINER_AT);
  replace_robot_miner();
  (void)count_ships(FREIGHTER, FREIGHTER_LAST, life, NEWEST_FREIGHTER_AT);
  (void)count_ships(BOMBER, BOMBER_LAST, life, NEWEST_BOMBER_AT);
  (void)count_ships(WARSHIP, WARSHIP_LAST, life, NEWEST_WARSHIP_AT);
  (void)count_ships(BATTLESHIP, plan->last_battleship, life, NEWEST_BATTLESHIP_AT);
  if (g_current_turn > 80) {
    CALL(split_fleets_by_design_maybe, bp_near(OUTDATED_AT));
    split_off(MINE_LAYER, MINE_LAYER);
    split_off(COLONY_SHIP, COLONY_SHIP);
    split_off(ROBOT_MINER, ROBOT_MINER_LAST);
    split_off(FREIGHTER, FREIGHTER_LAST);
  }
  CALL(ai5_create_designs);
  CALL(starbase_design_states, bp_near(CHOSEN_AT));
  g_ai5_starbase_states = bp_near(CHOSEN_AT);
  plan->raider = BP_LOCAL(uint16_ua, NEWEST_RAIDER_AT);
  plan->robot_miner = BP_LOCAL(uint16_ua, NEWEST_MINER_AT);
  plan->freighter = BP_LOCAL(uint16_ua, NEWEST_FREIGHTER_AT);
  plan->bomber = BP_LOCAL(uint16_ua, NEWEST_BOMBER_AT);
  plan->warship = BP_LOCAL(uint16_ua, NEWEST_WARSHIP_AT);
  plan->battleship = BP_LOCAL(uint16_ua, NEWEST_BATTLESHIP_AT);
  plan->wants_colony_ship = CALL16(wants_colony_ship, bp_near(COLONIZERS_AT)) != 0;
  plan->colonizers = BP_LOCAL(int16_ua, COLONIZERS_AT);
  const bool spare_is_good = !design_is_free(SPARE_COLONY_SHIP) && own_ship_design(SPARE_COLONY_SHIP)->hull == HULL_COLONY_SHIP;
  plan->colony_ship = has_galaxy_scoop(COLONY_SHIP) || !spare_is_good ? COLONY_SHIP : SPARE_COLONY_SHIP;
  if (plan->colony_ship == COLONY_SHIP && plan->has_spare_colony_ship && design_before_older_than(COLONY_SHIP + 1, 5)) *outdated(SPARE_COLONY_SHIP) = OUTDATED;
}

/* Is one of two designs in the fleet? */
static bool has_design(const struct Fleet *fleet, uint16_t first) { return (fleet->ship_count[first] | fleet->ship_count[first + 1]) != 0; }
static void count_fleets(struct Plan *plan)
{
  enum { BOUND = 1 };
  uint32_t at;
  for (uint16_t id = 0; (int16_t)id < (int16_t)g_planet_count_in_game; id++) planet_info(id)->freighter_bound = 0;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player) continue;
    if (plan->robot_miner != NO_DESIGN && has_design(fleet, ROBOT_MINER)) plan->miner_fleets++;
    if (fleet->ship_count[MINE_LAYER] != 0) plan->mine_layer_fleets++;
    if (plan->raider != NO_DESIGN && has_design(fleet, RAIDER)) plan->raider_fleets++;
    if (plan->freighter != NO_DESIGN && has_design(fleet, FREIGHTER)) {
      plan->freighter_fleets++;
      if (fleet->planet_id == PLANET_NONE && heads_for(fleet, WAYPOINT_TARGET_PLANET) && (int32_t)fleet->cargo[CARGO_COLONISTS] > 0)
        planet_info(FLEET_WAYPOINT(fleet->waypoints, 1)->target_id)->freighter_bound |= BOUND;
    }
    uint16_t slot = WARSHIP;
    while (slot <= BOMBER_LAST && fleet->ship_count[slot] == 0) slot++;
    if (slot <= BOMBER_LAST) plan->warfleets++;
  }
  plan->mine_layer_fleets_before = plan->mine_layer_fleets;
}
static void note_own_planets(void)
{
  uint32_t at;
  for (uint16_t id = 0; (int16_t)id < (int16_t)g_planet_count_in_game; id++) planet_info(id)->taken = 0;
  for (int16_t n = 0; (at = own_planet_at(n)) != 0; n++) planet_info(FAR_AT(struct Planet, at)->id)->taken = 1;
}
/* What the planets of the others are worth: more with more people and with a starbase. */
static void rate_foreign_planets(void)
{
  enum { PEOPLE_PER_POINT = 250, MOST_POINTS = 6 };
  uint32_t at;
  for (uint16_t n = 0; (at = known_planet_at(n)) != 0; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (planet->owner == g_current_player || planet->owner == OWNER_NONE) continue;
    uint16_t worth = (uint16_t)((planet->population_estimate_maybe & POPULATION_ESTIMATE_MASK) / PEOPLE_PER_POINT + 1);
    if (worth > MOST_POINTS) worth = MOST_POINTS;
    planet_info(planet->id)->attack_worth = (uint8_t)(worth + (has_starbase(planet) ? 1 : 0));
    planet_info(planet->id)->fleet_bound = 1;
  }
}

/* ---- the turn: what a planet builds ---- */

static void queue_ships(uint16_t design, uint16_t quantity) { CALL(queue_production, design, quantity, PROD_CLASS_SHIP, QUEUE_END); }
static void queue_item(uint16_t item, uint16_t quantity) { CALL(queue_production, item, quantity, PROD_CLASS_PLANET, QUEUE_END); }
/* The production queue is in g_production_list while it is open: does it have an item from first to last? */
static bool is_queued(uint16_t item_class, uint16_t first, uint16_t last)
{
  uint32_t queue = g_production_list;
  for (uint16_t n = 0; n < FAR_AT(struct ListHeader, queue)->count; n++) {
    uint32_t entry = PROD_QUEUE_ENTRY(queue, n);
    if (prod_entry_class(entry) == item_class && prod_entry_item(entry) >= first && prod_entry_item(entry) <= last) return true;
  }
  return false;
}
/* A rich planet may throw a fifth of a mineral to the planet in range with the least of it; both need a fast mass driver. True = done, and the queue is closed. */
static bool throw_packet(uint32_t from)
{
  enum { MIN_WARP = 10, COLONISTS = 10000, PLENTY = 5000, LITTLE = 100000, RANGE = 302 * 302, MOST = 20000, KT_PER_PACKET = 100 };
  enum { ROUTE_WARP_MASK = 15360, ROUTE_WARP_11 = (11 - 4) << 10 }; /* the speed of the packets, less 4, in g_cursor_what_word */
  const struct Planet *thrower = FAR_AT(struct Planet, from);
  if (g_current_turn <= 120 || CALLS(planet_mass_driver_warp, ARG32(from), bp_near(TWO_DRIVERS_AT)) < MIN_WARP || colonists_of(thrower) <= COLONISTS ||
      roll(4) != 0 || is_queued(PROD_CLASS_PLANET, PROD_PACKET_IRONIUM, PROD_PACKET_MIXED)) return false;
  const uint16_t start = roll(MINERAL_COUNT);
  uint16_t tried = 0;
  while (tried < MINERAL_COUNT && (int32_t)thrower->surface_cargo[(start + tried) % MINERAL_COUNT] <= PLENTY) tried++;
  if (tried == MINERAL_COUNT) return false;
  const uint16_t mineral = (start + tried) % MINERAL_COUNT;
  uint32_t at, target = 0;
  int32_t least = LITTLE;
  for (int16_t n = 0; (at = own_planet_at(n)) != 0; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if ((int32_t)planet->surface_cargo[mineral] >= least || CALLS(planet_mass_driver_warp, ARG32(at), bp_near(TWO_DRIVERS_AT)) < MIN_WARP ||
        distance_between(planet_position(thrower->id), planet_position(planet->id)) >= RANGE) continue;
    least = (int32_t)planet->surface_cargo[mineral];
    target = at;
  }
  int32_t share = (int32_t)thrower->surface_cargo[mineral] / 5;
  if (target == 0 || share <= least) return false;
  if (share > MOST) share = MOST;
  queue_item((uint16_t)(PROD_PACKET_IRONIUM + mineral), (uint16_t)(share / KT_PER_PACKET));
  CALL(production_close_queue, 1);
  g_cursor_what_word = (uint16_t)((g_cursor_what_word & ~(ROUTE_WARP_MASK | PLANET_ROUTE_TARGET_MASK)) | ROUTE_WARP_11 |
                                  ((FAR_AT(struct Planet, target)->id + 1) & PLANET_ROUTE_TARGET_MASK));
  CALL(planet_record_io, WHOLE_RECORD, DS_CURSOR_PLANET);
  return true;
}
/* One colony ship, and up to two more from a planet that grows fast. False = the planet is too poor to build any ship. */
static bool queue_colony_ships(uint32_t at, struct Plan *plan, int16_t resources, uint16_t *queued)
{
  enum { MIN_MINERALS = 30, FAST_GROWTH = 2300, FASTER_GROWTH = 3600 };
  const bool enough = !plan->wants_colony_ship || (plan->colonizers > 40 && (g_current_turn > 120 || plan->colonizers > 100));
  if ((enough && CALLS(random_below, 100) >= 8) || (plan->colonizers >= 50 && g_current_turn > 120)) return true;
  const struct Planet *planet = FAR_AT(struct Planet, at);
  if (first_short_mineral(planet, MIN_MINERALS) < MINERAL_COUNT) return false;
  if (CALL16(nearest_free_planet_check_maybe, ARG32(at)) == 0) return true;
  plan->colonizers++;
  queue_ships(plan->colony_ship, 1);
  *queued = 1;
  if (g_current_turn < 5) return false;
  const int32_t colonists = colonists_of(planet);
  const int32_t growth = mul32(CALLS(race_growth_rate, g_current_player), colonists);
  if (growth > FAST_GROWTH && resources > 35 && my_level() > 0) {
    plan->colonizers++;
    queue_ships(plan->colony_ship, 1);
    if (growth > FASTER_GROWTH && resources > 50 && my_level() > 1) queue_ships(plan->colony_ship, 1);
  }
  return true;
}
/* The first own fleet at a planet with ships of a design, 0 = none. */
static uint32_t fleet_with_design(uint16_t planet_id, uint16_t design)
{
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->planet_id == planet_id && fleet_ships(fleet, design) > 0 && fleet->owner == g_current_player) break;
  }
  return at;
}
static bool wants_robot_miner(const struct Planet *planet, const struct Plan *plan)
{
  enum { MOST_FLEETS = 60, MOST_SHIPS = 5000, ENOUGH_RATE = 1000, MIN_VALUE = 150 };
  if (plan->robot_miner == NO_DESIGN || plan->miner_fleets >= MOST_FLEETS || own_ship_design(plan->robot_miner)->total_remaining >= MOST_SHIPS || roll(2) != 0) return false;
  uint32_t miners = fleet_with_design(planet->id, plan->robot_miner);
  int32_t rate = miners != 0 ? (int32_t)CALL(fleet_mining_rate, ARG32(miners)) : 0;
  int16_t value = (int16_t)(sum_of_concentrations(planet) * 3);
  return rate <= ENOUGH_RATE && ((value > rate && value > MIN_VALUE) || (plan->miner_fleets < MOST_FLEETS / 2 && roll(10) != 0));
}
/* Mine layers: the more there are at the planet already, the less likely. */
static bool wants_mine_layers(const struct Planet *planet, const struct Plan *plan)
{
  enum { MOST_FLEETS = 60, MOST_SHIPS = 7500 };
  /* a bug of the original: it asks how many robot miners there are */
  if (own_ship_design(MINE_LAYER)->hull != HULL_FRIGATE || plan->mine_layer_fleets >= MOST_FLEETS || own_ship_design(plan->robot_miner)->total_remaining >= MOST_SHIPS ||
      roll(4) != 0) return false;
  uint32_t layers = fleet_with_design(planet->id, MINE_LAYER);
  int16_t have = layers != 0 ? fleet_ships(FAR_AT(struct Fleet, layers), MINE_LAYER) : 0;
  if (have >= 10 && (have >= 17 || roll(10) != 0)) return false;
  return roll((uint16_t)(have * 2 + 1)) == 0;
}
/* Bombers for a warfleet at the planet that has not enough of them, or when there are very many warfleets. */
static bool wants_bombers(uint16_t planet_id, const struct Plan *plan, int16_t resources)
{
  if (plan->bomber == NO_DESIGN || plan->warfleets >= 140 || (plan->warfleets >= 60 && resources <= 2000)) return false;
  if (plan->warfleets > 110 && roll(3) == 0) return true;
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->planet_id != planet_id || fleet->owner != g_current_player || ai5_fleet_strong_enough(at, 0) == 0) continue;
    return (int16_t)(fleet->ship_count[BOMBER] + fleet->ship_count[BOMBER_LAST]) < g_ai_threshold_2;
  }
  return false;
}
/* A genesis device for a big planet whose ground is empty. */
static bool wants_genesis_device(const struct Planet *planet, const struct Plan *plan)
{
  enum { COLONISTS = 10000, MINERALS = 2000 };
  if (plan->genesis_devices <= 0 || colonists_of(planet) <= COLONISTS || is_queued(PROD_CLASS_PLANET, PROD_GENESIS_DEVICE, PROD_GENESIS_DEVICE) ||
      first_short_mineral(planet, MINERALS) == CARGO_GERMANIUM) return false;
  uint16_t left = sum_of_concentrations(planet);
  return left < 15 || (left < 30 && roll(3) != 0) || (left < 60 && roll(5) != 0);
}
/* How many ships of a design the planet can pay for beyond its queue. */
static uint16_t affordable_ships(uint32_t planet, uint16_t design)
{
  enum { PRICES = 4, MOST = 20 };
  CALL(planet_budget, ARG32(planet), bp_near(BUDGET_AT));
  CALL(queue_cost, ARG32(planet), bp_near(SPENT_AT));
  uint32_ua *budget = &BP_LOCAL(uint32_ua, BUDGET_AT);
  for (uint16_t i = 0; i < PRICES; i++) {
    budget[i] -= (&BP_LOCAL(uint32_ua, SPENT_AT))[i];
    if ((int32_t)budget[i] < 0) return 0;
  }
  CALL(copy_design_cost, g_current_player, (uint16_t)(DS_DEFAULT_SHIP_DESIGNS + design * sizeof(struct ShipDesign)), MEM_SEL_DGROUP, bp_near(SHIP_COST_AT));
  for (uint16_t ships = 0; ships < MOST; ships++) {
    for (uint16_t i = 0; i < PRICES; i++) {
      budget[i] -= (&BP_LOCAL(uint16_ua, SHIP_COST_AT))[i];
      if ((int32_t)budget[i] < 0) return ships;
    }
  }
  return MOST;
}
/* Fill the open queue of a planet; the result is 1 when something was added. */
static uint16_t build_ships(uint32_t at, struct Plan *plan, int16_t resources)
{
  enum { PLENTY = 5000, MOST_RAIDERS = 2000, TERRAFORMING = 75 };
  const struct Planet *planet = FAR_AT(struct Planet, at);
  uint16_t queued = 0;
  if (plan->freighter != NO_DESIGN && plan->freighter_fleets < 64 && (int16_t)me()->planet_count / 4 > plan->freighter_fleets && roll(3) == 0) {
    plan->freighter_fleets++;
    queue_ships(plan->freighter, 1);
    queued = 1;
  }
  if (!queue_colony_ships(at, plan, resources, &queued)) return queued;
  if (wants_robot_miner(planet, plan)) {
    plan->miner_fleets++;
    queue_ships(plan->robot_miner, 1);
    queued = 1;
  }
  if (wants_mine_layers(planet, plan)) {
    plan->mine_layer_fleets = (int16_t)(plan->mine_layer_fleets + 3);
    queue_ships(MINE_LAYER, 4);
    queued = 1;
  }
  const bool many = first_short_mineral(planet, PLENTY) == CARGO_GERMANIUM; /* the other two are for warships */
  if (wants_bombers(planet->id, plan, resources)) {
    plan->warfleets = (int16_t)(plan->warfleets + 2);
    queue_ships(plan->bomber, many ? 12 : 4);
    return 1;
  }
  if (wants_genesis_device(planet, plan)) {
    plan->genesis_devices--;
    queue_item(PROD_GENESIS_DEVICE, 1);
    queue_item(PROD_TERRAFORM, TERRAFORMING);
    queued = 1;
  }
  if (plan->warship != NO_DESIGN && plan->warfleets < 130 && g_current_turn > 20 && (plan->warfleets < 50 || resources > 2000) && (many || roll(3) == 0)) {
    uint16_t design = plan->battleship != NO_DESIGN && roll(3) == 0 ? plan->battleship : plan->warship;
    plan->warfleets++;
    queue_ships(design, many ? 10 : 2);
    queued = 1;
    if (many) return queued;
  }
  if (plan->raider != NO_DESIGN && plan->raider_fleets < (g_current_turn < 120 ? 80 : 60) && plan->raiders < MOST_RAIDERS) {
    uint16_t ships = affordable_ships(at, plan->raider);
    if (ships > 0) {
      queue_ships(plan->raider, ships);
      plan->raider_fleets++;
      queued = 1;
    }
  }
  return queued;
}
static void look_at_planet(uint32_t at, struct Plan *plan)
{
  enum { MIN_COLONISTS = 200, STARBASE_DESIGN_MASK = 15, FULL_QUEUE = 24 };
  const struct Planet *planet = FAR_AT(struct Planet, at);
  if (!has_starbase(planet) || colonists_of(planet) < MIN_COLONISTS) return;
  const uint16_t starbase = planet->starbase & STARBASE_DESIGN_MASK;
  if (starbase == 0 || (starbase == 1 && g_current_turn > 25)) return;
  CALL(select_object, OBJECT_PLANET, planet->id);
  if (planet->queue != 0 && FAR_AT(struct ListHeader, planet->queue)->count >= FULL_QUEUE) return;
  CALL(production_open_queue, plan->scratch);
  if (is_queued(PROD_CLASS_SHIP, 0, STARBASE_DESIGN_BASE - 1)) {
    CALL(production_close_queue, 0);
    return;
  }
  int16_t resources = CALLS(planet_resources_per_year, ARG32(at), g_current_player);
  if (throw_packet(at)) return;
  uint16_t queued = build_ships(at, plan, resources);
  CALL(production_close_queue, queued);
}

/* ---- the turn: what the fleets do ---- */

/* Join the nearest fleet with ships of some designs when there are many such fleets: always above `most`, two times in three above `many`. */
static bool joins_others(uint32_t at, int16_t fleets, int16_t most, int16_t many, uint16_t first, uint16_t last)
{
  enum { NEAR = 72, FAR = 108 };
  return (fleets > most || (fleets > many && roll(3) != 0)) && CALL16(follow_nearest_fleet_maybe, ARG32(at), first, last, ARG32(NEAR), ARG32(FAR)) != 0;
}
/* Mine layers lay mines where they are; big groups move on now and then. The result says whether order_colonizer looks at the fleet too. */
static bool order_mine_layers(uint32_t at, const struct Plan *plan)
{
  enum { BIG_GROUP = 7, RANGE = 105 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (is_under_way(fleet)) {
    if (task_here(fleet) != WAYPOINT_TASK_NONE) CALL(clear_fleet_task, ARG32(at), 1);
    return false;
  }
  if (joins_others(at, plan->mine_layer_fleets_before, 55, 40, MINE_LAYER, MINE_LAYER)) return false;
  if (fleet_ships(fleet, MINE_LAYER) >= BIG_GROUP && roll(5) == 0) {
    uint16_t planet = CALL16(random_planet_within, fleet->x, fleet->y, RANGE, 1);
    if (planet != PLANET_NONE && planet != fleet->planet_id) {
      CALL(clear_fleet_task, ARG32(at), 1);
      (void)send_to_planet(at, WAYPOINT_AT, planet, WARP_4 | WAYPOINT_TASK_LAY_MINES);
      return true;
    }
  }
  if (task_here(fleet) == WAYPOINT_TASK_LAY_MINES) return true;
  give_task_here(fleet, WAYPOINT_TASK_LAY_MINES);
  return false;
}
/* Robot miners mine where they are; from an own planet with poor ground they go to a better one. The result is as above. */
static bool order_robot_miners(uint32_t at, const struct Plan *plan)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (joins_others(at, plan->miner_fleets, 58, 48, ROBOT_MINER, ROBOT_MINER_LAST)) return false;
  if (task_here(fleet) != WAYPOINT_TASK_REMOTE_MINING) {
    give_task_here(fleet, WAYPOINT_TASK_REMOTE_MINING);
    return false;
  }
  if (fleet->planet_id != PLANET_NONE) {
    uint32_t planet = CALL(planet_by_id, fleet->planet_id);
    if (planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player) {
      uint16_t left = sum_of_concentrations(FAR_AT(struct Planet, planet));
      if (left < 30 || (left < 60 && roll(3) == 0)) {
        CALL(ai5_send_fleet_to_best_planet, ARG32(at));
        return false;
      }
    }
  }
  if (roll(10) == 0) CALL(ai5_send_fleet_to_best_planet, ARG32(at));
  return true;
}
/* A warfleet marks the planet it is at or goes to as taken. */
static void look_at_warfleet(const struct Fleet *fleet, uint16_t last_battleship)
{
  uint16_t slot = WARSHIP;
  while (slot <= last_battleship && fleet_ships(fleet, slot) <= 0) slot++;
  if (slot > last_battleship) return;
  uint16_t planet = heads_for(fleet, WAYPOINT_TARGET_PLANET) ? FLEET_WAYPOINT(fleet->waypoints, 1)->target_id : fleet->planet_id;
  if (planet != PLANET_NONE && planet_info(planet)->attack_worth != 0) planet_info(planet)->attack_worth |= WORTH_TAKEN;
}
/* Stop a freighter without colonists whose planet is not an own one (any more). */
static void look_at_freighter(uint32_t at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  uint16_t planet_id = fleet->planet_id;
  if (is_under_way(fleet) && task_here(fleet) == WAYPOINT_TASK_NONE)
    planet_id = heads_for(fleet, WAYPOINT_TARGET_PLANET) ? FLEET_WAYPOINT(fleet->waypoints, 1)->target_id : PLANET_NONE;
  if (planet_id == PLANET_NONE) return;
  uint32_t planet = CALL(planet_by_id, planet_id);
  if ((planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player) || fleet->cargo[CARGO_COLONISTS] != 0) return;
  stop_fleet(fleet);
  CALL(clear_fleet_task, ARG32(at), 0);
}
/* Colonists and a planet for a colony ship, or a wormhole to look behind; else it is scrapped at the planet where it is. */
static void find_place_to_colonize(uint32_t at)
{
  enum { MOST_COLONISTS = 25 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  uint16_t planet = CALL16(nearest_planet_to_colonize, ARG32(at), bp_near(WORMHOLE_AT));
  uint32_t wormhole = BP_LOCAL(uint32_ua, WORMHOLE_AT);
  if (planet == PLANET_NONE && wormhole == 0) {
    if (fleet->planet_id != PLANET_NONE) give_task_here(fleet, WAYPOINT_TASK_SCRAP);
    return;
  }
  select_fleet(fleet);
  if (fleet->planet_id != PLANET_NONE) {
    uint32_t here = CALL(planet_by_id, fleet->planet_id);
    int32_t colonists = here != 0 ? colonists_of(FAR_AT(struct Planet, here)) / 10 : 0;
    load_cargo(fleet, CARGO_COLONISTS, (uint16_t)(colonists > MOST_COLONISTS ? MOST_COLONISTS : colonists));
  }
  if (planet != PLANET_NONE) CALL(send_colonizer, ARG32(at), planet);
  else CALL(send_fleet_to_map_object, ARG32(at), ARG32(wormhole));
}
/* The orders of the colony ships; in the first turns the other ships are scrapped. */
static void order_colonizer(uint32_t at, const struct Plan *plan)
{
  enum { FEW_PEOPLE = 50 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  const bool has_spare_design = plan->has_spare_colony_ship && fleet->ship_count[SPARE_COLONY_SHIP] != 0;
  if (g_current_turn <= 10 && (fleet_ships(fleet, MINE_LAYER) > 0 || fleet->ship_count[WARSHIP] != 0)) {
    give_task_here(fleet, WAYPOINT_TASK_SCRAP);
    return;
  }
  if (is_under_way(fleet)) {
    if (!has_spare_design || *outdated(SPARE_COLONY_SHIP) == 0) return;
    stop_fleet(fleet);
    CALL(send_fleet_to_refuel, ARG32(at), 0);
    return;
  }
  if (fleet->ship_count[COLONY_SHIP] == 0 && !has_spare_design) return;
  if (fleet->planet_id != PLANET_NONE && plan->has_spare_colony_ship && plan->colony_ship == COLONY_SHIP) {
    give_task_here(fleet, WAYPOINT_TASK_SCRAP);
    return;
  }
  if (fleet->planet_id != PLANET_NONE && my_level() > 1) {
    uint32_t planet_at = CALL(planet_by_id, fleet->planet_id);
    const struct Planet *planet = planet_at != 0 ? FAR_AT(struct Planet, planet_at) : NULL;
    if (planet != NULL && planet->owner == OWNER_NONE) {
      if (fleet->cargo[CARGO_COLONISTS] == 0) CALL(send_fleet_to_refuel, ARG32(at), 1);
      else give_task_here(fleet, WAYPOINT_TASK_COLONIZE);
      return;
    }
    if (planet != NULL && planet->owner != g_current_player && !has_starbase(planet) &&
        (planet->population_estimate_maybe & POPULATION_ESTIMATE_MASK) < FEW_PEOPLE) return;
  }
  find_place_to_colonize(at);
}
static void look_at_fleet(uint32_t at, const struct Plan *plan, uint32_t *own_fleets)
{
  struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (fleet_ships(fleet, MINE_LAYER) > 0 && g_current_turn > 40) {
    if (!order_mine_layers(at, plan)) return;
  } else if ((fleet_ships(fleet, ROBOT_MINER) > 0 || fleet_ships(fleet, ROBOT_MINER_LAST) > 0) && fleet->waypoint_count == 1) {
    if (!order_robot_miners(at, plan)) return;
  } else if (CALL16(fleet_has_warship, ARG32(at)) != 0) {
    fleet->next = *own_fleets;
    *own_fleets = at;
    look_at_warfleet(fleet, plan->last_battleship);
  } else if (CALL16(fleet_has_freighter, ARG32(at)) != 0) {
    look_at_freighter(at);
  }
  order_colonizer(at, plan);
}
/* Has the fleet only ships of outdated designs? */
static bool all_outdated(const struct Fleet *fleet)
{
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++)
    if (fleet_ships(fleet, slot) > 0 && *outdated(slot) == 0) return false;
  return true;
}
/* Get rid of an outdated fleet: scrap it at an own planet, best at a starbase, or bring it there. True = the fleet has its order. */
static bool retire_fleet(uint32_t at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (fleet->planet_id != PLANET_NONE) {
    uint32_t planet = CALL(planet_by_id, fleet->planet_id);
    if (planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player && (has_starbase(FAR_AT(struct Planet, planet)) || roll(5) == 0)) {
      give_task_here(fleet, WAYPOINT_TASK_SCRAP);
      return true;
    }
  } else if (heads_for(fleet, WAYPOINT_TARGET_PLANET)) {
    return true;
  }
  return CALL16(send_fleet_to_refuel, ARG32(at), 0) != 0;
}
/* When there are many warfleets a small one may join another; else it gets its own orders. */
static void order_warfleet(uint32_t at, const struct Plan *plan)
{
  enum { NEAR = 100, FAR = 200 };
  if (plan->warfleets > 100 || (plan->warfleets > 90 && roll(3) == 0)) {
    int32_t ships = 0;
    for (uint16_t slot = WARSHIP; slot <= BOMBER_LAST; slot++) ships += fleet_ships(FAR_AT(struct Fleet, at), slot);
    if ((CALLS(random_below, 100) > ships - 10 || roll(20) == 0) &&
        CALL16(follow_nearest_fleet_maybe, ARG32(at), WARSHIP, BOMBER_LAST, ARG32(NEAR), ARG32(FAR)) != 0) return;
  }
  CALL(ai5_order_fleet, ARG32(at));
}
/* Raiders gather while there are many of them, else they attack. */
static void order_raiders(uint32_t at, const struct Plan *plan, uint32_t own_fleets, uint32_t enemies)
{
  enum { NEAR = 36, FAR = 72, BIG_FLEET = 20 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  const bool late = g_current_turn > 120;
  if (plan->raider_fleets > (late ? 50 : 70) || (plan->raider_fleets > (late ? 40 : 60) && roll(3) == 0)) {
    /* a bug of the original: without a design it takes the word before the numbers of ships */
    int16_t ships = plan->raider != NO_DESIGN ? fleet_ships(fleet, plan->raider) : (int16_t)fleet->y;
    if ((ships < BIG_FLEET || roll(20) == 0) && CALL16(follow_nearest_fleet_maybe, ARG32(at), RAIDER, RAIDER_LAST, ARG32(NEAR), ARG32(FAR)) != 0) return;
  }
  CALL(order_attack, ARG32(at), ARG32(own_fleets), ARG32(enemies), (g_game_flags & COMPUTERS_ALLIED) >> COMPUTERS_ALLIED_SHIFT);
}

/* ai5_turn: the turn of a computer player of kind 5.
 * Tag: 20:0x0000 FUN_1098_0000, FAR CDECL (scratch: near pointer to 256 bytes for the production queue); no result.
 * Kept as it is: any fleet, of any player, that goes to a map object more than 200 light years away is stopped. */
DECOMP(20, 0x0000, ai5_turn, FAR_CDECL)
void ai5_turn(uint16_t scratch)
{
  enum { FRAME = 334, FREIGHTER_PLAN = 4, MAP_OBJECT_LIMIT = 200 * 200, PLANETS_PER_DEVICE = 20, MOST_DEVICES = 10, RESEARCH_PERCENT = 15 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Plan plan = {.scratch = scratch};
  uint32_t at;
  const uint16_t goal = CALL16(choose_research, GOALS, SEG_SEL(20), GOAL_COUNT, 0, RESEARCH_PERCENT);
  if (g_current_turn < 40 || (!design_is_free(SPARE_COLONY_SHIP) && own_ship_design(SPARE_COLONY_SHIP)->hull == HULL_COLONY_SHIP)) {
    plan.has_spare_colony_ship = true;
    if (can_build(PARTS_ENGINES, ITEM_GALAXY_SCOOP) && has_no_ships(SPARE_COLONY_SHIP)) {
      delete_design(SPARE_COLONY_SHIP, WAYPOINT_AT);
      plan.has_spare_colony_ship = false;
    }
  }
  plan.last_battleship = plan.has_spare_colony_ship ? BATTLESHIP_LAST - 1 : BATTLESHIP_LAST;
  CALL(merge_fleets_of_designs, slots(WARSHIP, plan.last_battleship) | slots(BOMBER, BOMBER_LAST));
  CALL(merge_fleets_of_designs, slots(MINE_LAYER, MINE_LAYER));
  CALL(merge_fleets_of_designs, slots(ROBOT_MINER, ROBOT_MINER_LAST));
  CALL(merge_fleets_of_designs, slots(RAIDER, RAIDER_LAST));
  set_attack_strength();
  renew_designs(&plan);
  count_fleets(&plan);
  note_own_planets();
  /* a bug of the original: it asks for the engine with the number of the genesis device in the production queue */
  if (g_current_turn > 120 && can_build(PARTS_ENGINES, PROD_GENESIS_DEVICE)) {
    plan.genesis_devices = (int16_t)me()->planet_count / PLANETS_PER_DEVICE;
    if (plan.genesis_devices > MOST_DEVICES) plan.genesis_devices = MOST_DEVICES;
  }
  CALL(set_progress, (uint16_t)PROGRESS_STEP_4);
  rate_foreign_planets();
  for (int16_t n = 0; (at = own_planet_at(n)) != 0; n++) look_at_planet(at, &plan);
  CALL(set_progress, (uint16_t)PROGRESS_STEP_4);

  uint32_t own_fleets = 0, enemies = 0;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (heads_for(fleet, WAYPOINT_TARGET_MAP_OBJECT)) {
      const struct Waypoint *next = FLEET_WAYPOINT(fleet->waypoints, 1);
      int16_t dx = diff16(fleet->x, next->x), dy = diff16(fleet->y, next->y);
      if (add32(mul32(dx, dx), mul32(dy, dy)) > MAP_OBJECT_LIMIT) stop_fleet(fleet);
    }
    if (fleet->owner == g_current_player) {
      look_at_fleet(at, &plan, &own_fleets);
    } else {
      fleet->next = enemies;
      enemies = at;
    }
  }
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player || is_under_way(fleet) || CALL16(fleet_has_freighter, ARG32(at)) == 0) continue;
    if (fleet->battle_plan != FREIGHTER_PLAN) {
      select_fleet(fleet);
      selected_fleet()->battle_plan = FREIGHTER_PLAN;
      store_selected_fleet();
    }
    CALL(ai5_choose_target_planet, ARG32(at));
  }
  CALL(set_progress, (uint16_t)PROGRESS_STEP_4);
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player || (all_outdated(fleet) && retire_fleet(at))) continue;
    uint16_t slot = WARSHIP;
    while (slot <= BOMBER_LAST && (fleet_ships(fleet, slot) <= 0 || (slot == SPARE_COLONY_SHIP && plan.has_spare_colony_ship))) slot++;
    if (slot <= BOMBER_LAST) order_warfleet(at, &plan);
    else if (CALL16(fleet_has_warship, ARG32(at)) != 0 && !heads_for(fleet, WAYPOINT_TARGET_FLEET)) order_raiders(at, &plan, own_fleets, enemies);
  }
  CALL(plan_planet_production, goal, scratch, 0, bp_near(BUDGET_AT), bp_near(SPENT_AT));
  CALL(queue_mines_and_factories);
  FRAME_LEAVE();
}
