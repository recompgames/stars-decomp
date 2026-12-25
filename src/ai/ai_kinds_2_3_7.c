/* Decompiled code segment 19 (NE segment 19, selector 0x0098).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/ai/test_ai_kinds_2_3_7.c.
 *
 * The turns of three kinds of computer player, which 17:0x0000 (ai_player_turn) starts by the kind in Player.status_flags:
 *   2 (19:0x0400) mines with freighters from a few big starbases and attacks with bombers and battleships,
 *   3 (19:0x1594) is a smaller version of it with remote miners,
 *   7 (19:0x0000) only scouts and settles.
 * The races are in the table at 15:0x0061: kind 2 Automitrons, kind 3 Rototills. Kind 7 is the seat of a person that the computer plays. */
#include <string.h>

#include "src/ai.h"

/* ---- pieces that the turns share ---- */

static uint32_t planet_table_at(uint16_t n) { return MK_FP(g_planet_table_segment, (uint16_t)(g_planet_table + n * sizeof(struct Planet))); }
static uint8_t engine_of(uint16_t slot) { return own_ship_design(slot)->slots[0].item; } /* the engine is always in the first slot of a hull */
enum { ENGINE_SECOND_BEST = 1, ENGINE_GOOD = 2, ENGINE_BETTER = 10, NO_FUEL = 2 /* less than this */, NO_DESIGN = 0xffff };
enum { SLOT_SCOUT = 0, SLOT_COLONY = 1 }; /* the same for all */

/* Is the selected fleet, which is `fleet`, at an own planet? */
static bool at_own_planet(const struct Fleet *fleet) { return fleet->planet_id != PLANET_NONE && cursor_planet()->owner == g_current_player; }
static void note_colonizer_bound(uint16_t planet_id) { planet_info(planet_id)->colonize_state = PLANET_COLONIZE_BOUND; }

/* What a colony ship that has no order should do. */
enum { COLONIZER_GOES, COLONIZER_WAITS, COLONIZER_SCRAPPED };
/* It can go when it has colonists or is at an own planet with at least `colonists_min` (hundreds) of them. An empty one waits at a starbase or goes to
 * one, but it is of no use when it cannot get there. */
static uint16_t colonizer_decision(uint32_t at, int32_t colonists_min)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if ((at_own_planet(fleet) && colonists_of(cursor_planet()) >= colonists_min) || fleet->cargo[CARGO_COLONISTS] != 0) return COLONIZER_GOES;
  if (NEAR_AT(struct Fleet, DS_CURRENT_FLEET).planet_id != PLANET_NONE && cursor_planet()->owner == g_current_player && has_starbase(cursor_planet()))
    return COLONIZER_WAITS;
  if (engine_of(SLOT_COLONY) < ENGINE_GOOD) return COLONIZER_SCRAPPED;
  return CALL16(send_fleet_to_refuel, ARG32(at), 0) != 0 ? COLONIZER_WAITS : COLONIZER_SCRAPPED;
}

/* The unowned planets that the player knows well and could live on, if need be after terraforming. */
static uint16_t count_good_planets(void)
{
  enum { WELL_KNOWN = 3 };
  uint16_t count = 0;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = planet_table_at(n);
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (planet->owner != OWNER_NONE || planet->info_level < WELL_KNOWN) continue;
    if (CALLS(planet_value_for_player, ARG32(at), g_current_player) > 0) count++;
  }
  return count;
}
/* Note about a planet: a foreign one that the player could live on as a target, an own one where nobody can live as one to supply. True when it is not
 * one of these. */
static bool note_planet_worth(uint32_t at)
{
  const struct Planet *planet = FAR_AT(struct Planet, at);
  if (planet->owner != g_current_player && planet->owner != OWNER_NONE) {
    planet_info(planet->id)->attack_worth = (uint8_t)(has_starbase(planet) + 1);
    if (CALLS(planet_value_for_player, ARG32(at), g_current_player) > 0) planet_info(planet->id)->foreign_worth = 1;
    return false;
  }
  if (planet->owner == g_current_player && CALLS(planet_value, ARG32(at), g_current_player) < 0) {
    planet_info(planet->id)->own_worth = 1;
    return false;
  }
  return true;
}
/* Is a ship, or (starbase) a starbase, in the queue that is being edited? The starbase of design 0 is not noticed. */
static bool builds_already(bool starbase)
{
  uint8_t entries = FAR_AT(struct ListHeader, g_production_list)->count;
  for (uint8_t n = 0; n < entries; n++) {
    uint32_t entry = PROD_QUEUE_ENTRY(g_production_list, n);
    if (prod_entry_class(entry) != PROD_CLASS_STARBASE) continue;
    if (starbase ? prod_entry_item(entry) > STARBASE_DESIGN_BASE : prod_entry_item(entry) < STARBASE_DESIGN_BASE) return true;
  }
  return false;
}

/* The planet a fleet is bound for, or where it is; PLANET_NONE when it is on the way to something else. */
static uint16_t planet_of_fleet(const struct Fleet *fleet)
{
  if (!has_next_waypoint(fleet)) return fleet->planet_id;
  return heads_for_planet(fleet) ? waypoint_of(fleet, 1)->target_id : PLANET_NONE;
}
static void stop_fleet(uint32_t at)
{
  select_fleet(FAR_AT(struct Fleet, at));
  g_waypoint_count = 1;
  FAR_REC(struct ListHeader, g_waypoint_table_segment, g_waypoint_table)->count = 1;
  selected_fleet_io(STORE_SELECTED);
  CALL(clear_fleet_task, ARG32(at), 0);
}
/* Freighters and colony ships that are bound for a planet which another player has taken: colonists aboard invade a planet that is noted as a
 * target, all others stop. waypoint_at: a local of the frame for the new waypoint. */
static void check_target_of_transport(uint32_t at, int16_t waypoint_at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  bool freighter = CALL16(fleet_has_freighter, ARG32(at)) != 0;
  if (!freighter && fleet->ship_count[SLOT_COLONY] == 0) return;
  uint16_t planet_id = planet_of_fleet(fleet);
  if (planet_id == PLANET_NONE) return;
  bool target = planet_info(planet_id)->foreign_worth != 0;
  uint32_t planet = CALL(planet_by_id, planet_id);
  if (planet == 0 && !freighter && !target) return;
  if (planet != 0 && (FAR_AT(struct Planet, planet)->owner == OWNER_NONE || FAR_AT(struct Planet, planet)->owner == g_current_player)) return;
  if (!target || (int32_t)fleet->cargo[CARGO_COLONISTS] <= 0 || is_alternate_reality(FAR_AT(struct Planet, planet)->owner)) {
    stop_fleet(at);
    return;
  }
  struct Waypoint *landing = &BP_LOCAL(struct Waypoint, waypoint_at);
  memset(landing, 0, sizeof *landing);
  set_target(landing, WAYPOINT_TARGET_PLANET, planet_id, planet_position(planet_id));
  landing->flags |= WAYPOINT_TASK_TRANSPORT;
  landing->cargo_orders[CARGO_COLONISTS] = ORDER_UNLOAD_ALL << ORDER_TYPE_SHIFT;
  select_fleet(fleet);
  *selected_waypoint(selected_waypoint(0)->target_id == planet_id ? 0 : 1) = *landing;
  selected_fleet_io(STORE_SELECTED);
  planet_info(planet_id)->foreign_worth |= WORTH_TAKEN;
}

/* The fleets that the attacks need: chains through Fleet.next. */
struct FleetChains { uint32_t own, foreign; };
static void put_in_chain(uint32_t *chain, uint32_t at)
{
  FAR_AT(struct Fleet, at)->next = *chain;
  *chain = at;
}

/* Where a warfleet at a foreign planet may go on from: only when warships of an enemy are there does it leave. */
static bool enemy_warship_here(uint32_t enemies, const struct Fleet *fleet)
{
  for (uint32_t at = enemies; at != 0; at = FAR_AT(struct Fleet, at)->next)
    if (FAR_AT(struct Fleet, at)->xy == fleet->xy && CALL16(fleet_has_warship, ARG32(at)) != 0) return true;
  return false;
}
/* Send a warfleet to the best foreign planet, seen from a planet. waypoint_at: a local of the frame; the fields that are not set keep what the stack held. */
static void attack_from(uint32_t from, uint32_t fleet, int16_t waypoint_at)
{
  enum { ATTACK_WARP = 4 };
  uint32_t target = planet_to_attack(from);
  if (target == 0) return;
  uint16_t id = FAR_AT(struct Planet, target)->id;
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, waypoint_at);
  planet_info(id)->attack_worth |= WORTH_TAKEN;
  set_target(waypoint, WAYPOINT_TARGET_PLANET, id, planet_position(id));
  set_task_and_warp(waypoint, WAYPOINT_TASK_NONE, ATTACK_WARP);
  CALL(set_fleet_destination, ARG32(fleet), (uint16_t)(rt_bp + waypoint_at), 0);
}
static bool has_either(const struct Fleet *fleet, uint16_t slot, int16_t count) /* of a slot and the next one */
{
  return fleet_ships(fleet, slot) >= count || fleet_ships(fleet, slot + 1) >= count;
}

static uint32_t first_own_starbase(void)
{
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = planet_table_at(n);
    if (FAR_AT(struct Planet, at)->owner == g_current_player && has_starbase(FAR_AT(struct Planet, at))) return at;
  }
  return 0;
}
/* The planet of the hub that a freighter belongs to, 0 = none. */
static uint32_t hub_of_freighter(uint16_t fleet_id)
{
  const struct FreightHubList *list = freight_hubs();
  for (int16_t n = 0; n < list->count; n++)
    for (int16_t k = 0; k < list->hubs[n].fleet_count; k++)
      if (list->hubs[n].fleet_ids[k] == fleet_id) return CALL(planet_by_id, list->hubs[n].planet_id);
  return 0;
}
/* Give a freighter an order; false when the player has no starbase any more, and then no other fleet gets an order either. *home becomes the first own
 * starbase. */
static bool send_freighter(uint32_t fleet, uint32_t *home)
{
  *home = first_own_starbase();
  if (*home == 0) return false;
  uint32_t hub = hub_of_freighter(FAR_AT(struct Fleet, fleet)->id);
  if (hub == 0) hub = *home;
  CALL(order_freighter, ARG32(fleet), ARG32(hub));
  return true;
}
/* wormhole_at: the local of the frame where order_scout notes a wormhole. */
static void send_scout(uint32_t at, const struct FleetChains *chains, int16_t wormhole_at)
{
  CALL(order_scout, ARG32(at), ARG32(chains->own), ARG32(chains->foreign), spares_computers(), (uint16_t)(rt_bp + wormhole_at));
}

/* ---- the kind 7 ---- */

/* ai7_turn: the turn of a computer player of kind 7.
 * Tag: 19:0x0000 FUN_1090_0000, FAR CDECL (choices: near buffer for the list of items a planet can build); no result.
 * Scouts go to unexplored planets (or into a wormhole), colony ships to planets to settle. A scout without fuel that is not at home is scrapped; a colony
 * ship tries to refuel first. */
DECOMP(19, 0x0000, ai7_turn, FAR_CDECL)
void ai7_turn(uint16_t choices)
{
  enum {
    FRAME = 64, WAYPOINT_AT = -64, BUDGET_AT = -46, COST_AT = -30, WORMHOLE_AT = -14, DESIGN_AT = -10,
    RESEARCH_FROM_TURN = 20, RESEARCH_PERCENT = 15, SCOUT_FUEL = 50, SCOUT_WARP = 4, COLONISTS_MIN = 50, COLONIZER_FUEL = 100, COLONISTS_ABOARD = 25
  };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t goal = CALL16(choose_research, 0, 0, 0, (uint16_t)(rt_bp + DESIGN_AT), g_current_turn < RESEARCH_FROM_TURN ? 0 : RESEARCH_PERCENT);
  g_colonize_states_noted = 0;
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player || has_next_waypoint(fleet)) continue;
    fleet->flags &= (uint8_t)~FLEET_FLAG_ORDERED;
    select_fleet(fleet);
    if (fleet_has_scout_frigate_destroyer(at) != 0) {
      if ((int32_t)fleet->fuel < NO_FUEL && !at_own_planet(fleet)) {
        store_scrap_task();
        continue;
      }
      uint16_t planet_id = CALL16(nearest_unexplored_planet, ARG32(at), (uint16_t)(rt_bp + WORMHOLE_AT));
      if (planet_id == PLANET_NONE) {
        uint32_t wormhole = BP_LOCAL(uint32_ua, WORMHOLE_AT);
        if (wormhole != 0) CALL(send_fleet_to_map_object, ARG32(at), ARG32(wormhole));
        continue;
      }
      select_fleet(fleet);
      if (at_own_planet(fleet)) {
        load_cargo(fleet, CARGO_FUEL, SCOUT_FUEL);
        selected_fleet_io(fleet->id);
      }
      struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, WAYPOINT_AT);
      set_target(waypoint, WAYPOINT_TARGET_PLANET, planet_id, planet_position(planet_id));
      set_task_and_warp(waypoint, WAYPOINT_TASK_NONE, SCOUT_WARP);
      CALL(set_fleet_destination, ARG32(at), (uint16_t)(rt_bp + WAYPOINT_AT), 0);
      note_colonizer_bound(planet_id);
    } else if (fleet_has_colony_hull(at) != 0) {
      if (!(at_own_planet(fleet) && colonists_of(cursor_planet()) >= COLONISTS_MIN) && fleet->fuel == 0) {
        bool at_starbase = NEAR_AT(struct Fleet, DS_CURRENT_FLEET).planet_id != PLANET_NONE && cursor_planet()->owner == g_current_player &&
                           has_starbase(cursor_planet());
        if (at_starbase || CALL16(send_fleet_to_refuel, ARG32(at), 0) == 0) store_scrap_task();
        continue;
      }
      uint16_t planet_id = CALL16(nearest_planet_to_colonize, ARG32(at), 0);
      if (planet_id == PLANET_NONE) continue;
      select_fleet(fleet);
      if (at_own_planet(fleet)) {
        load_cargo(fleet, CARGO_FUEL, COLONIZER_FUEL);
        move_colonists(fleet, COLONISTS_ABOARD);
      }
      CALL(send_colonizer, ARG32(at), planet_id);
      note_colonizer_bound(planet_id);
    }
  }
  CALL(plan_planet_production, goal, choices, BP_LOCAL(uint16_ua, DESIGN_AT), (uint16_t)(rt_bp + BUDGET_AT), (uint16_t)(rt_bp + COST_AT));
  CALL(queue_mines_and_factories);
  FRAME_LEAVE();
}

/* ---- the kind 2 ---- */

/* Its ship designs, by slot. All but the first two and the guard come in pairs, and the newer one is built. */
enum { SLOT_BOMBER = 2, SLOT_FREIGHTER = 4, SLOT_MINES = 6, SLOT_BATTLESHIP = 9, SLOT_CRUISER = 11, SLOT_DEFENDER = 14 };

/* ai2_warfleet_strong_enough: has a fleet enough warships to attack?
 * Tag: 19:0x03a0 FUN_1090_03a0, FAR CDECL (fleet: far pointer, mode: below 2 = any fleet will do); AX = 1 or 0. Battleships count twice. */
DECOMP(19, 0x03a0, ai2_warfleet_strong_enough, FAR_CDECL)
uint16_t ai2_warfleet_strong_enough(uint32_t fleet, int16_t mode)
{
  const uint16_ua *ships = FAR_AT(struct Fleet, fleet)->ship_count;
  uint16_t strength = (uint16_t)(ships[SLOT_CRUISER] + ships[SLOT_CRUISER + 1] + 2 * (ships[SLOT_BATTLESHIP] + ships[SLOT_BATTLESHIP + 1]));
  return mode < 2 || g_attack_warships <= (int16_t)strength;
}

/* The parts of its designs for 18:0x0000, lists in the code segment. */
enum { PARTS_CS_AT = 727 };
/* The technology levels that a design waits for, in the order of Player.tech_levels. */
struct DesignPlan {
  uint8_t slot, hull;
  uint8_t tries, choices; /* how often to try one of the lists, which are list_bytes apart */
  uint8_t parts, list_bytes;
  int8_t levels[TECH_FIELD_COUNT];
};
static const struct DesignPlan first_designs[] = {
    {SLOT_FREIGHTER, HULL_MEDIUM_FREIGHTER, 1, 0, 98, 0, {0, 0, 5, 0, 0, 0}},
    {SLOT_FREIGHTER + 1, HULL_SUPER_FREIGHTER, 1, 0, 117, 0, {0, 0, 7, 0, 0, 0}},
    {SLOT_DEFENDER, HULL_DESTROYER, 4, 1, 12, 0, {0, 5, 5, 4, 6, 0}},
};
static const struct DesignPlan later_designs[] = {
    {SLOT_MINES, HULL_PRIVATEER, 1, 0, 112, 0, {0, 0, 5, 4, 0, 6}},
    {SLOT_BOMBER, HULL_B17_BOMBER, 1, 0, 101, 0, {0, 8, 7, 6, 7, 0}},
    {SLOT_BOMBER + 1, HULL_B52_BOMBER, 1, 0, 105, 0, {0, 11, 9, 15, 12, 0}},
    {SLOT_BATTLESHIP, HULL_BATTLESHIP, 5, 4, 54, 11, {0, 5, 7, 13, 6, 0}},
};
static bool make_design(uint16_t slot, uint16_t hull, uint16_t parts) { return CALL16(create_design_in_slot, slot, hull, PARTS_CS_AT + parts, SEG_SEL(19)) != 0; }
static void make_planned_design(const struct DesignPlan *plan)
{
  if (!design_free(plan->slot)) return;
  const int8_t *levels = player_row(g_current_player)->tech_levels;
  for (uint16_t field = 1; field < TECH_FIELD_COUNT; field++)
    if (levels[field] < plan->levels[field] && plan->levels[field] != 0) return;
  for (uint16_t n = 0; n < plan->tries; n++) {
    uint16_t list = plan->choices != 0 ? CALL16(random_below, plan->choices) : 0;
    if (make_design(plan->slot, plan->hull, (uint16_t)(plan->parts + list * plan->list_bytes))) return;
  }
}

/* ai2_create_designs: fill the free ship design slots of a computer player of kind 2 as its technology allows.
 * Tag: 19:0x12f0 FUN_1090_12f0, FAR CDECL (no arguments); no result. The scout and the colony ship are designed anew whenever none is left. */
DECOMP(19, 0x12f0, ai2_create_designs, FAR_CDECL)
void ai2_create_designs(void)
{
  enum { FRAME = 144, COPY_AT = -142, PARTS_COLONY = 0, PARTS_SCOUT = 3 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (uint16_t n = 0; n < sizeof first_designs / sizeof first_designs[0]; n++) make_planned_design(&first_designs[n]);
  for (int16_t slot = SLOT_COLONY; slot >= SLOT_SCOUT; slot--) {
    if (!design_free((uint16_t)slot)) {
      if (own_ship_design((uint16_t)slot)->total_remaining != 0) continue;
      drop_design((uint16_t)slot, COPY_AT);
    }
    if (slot == SLOT_COLONY) make_design(SLOT_COLONY, HULL_MEDIUM_FREIGHTER, PARTS_COLONY);
    else make_design(SLOT_SCOUT, HULL_SCOUT, PARTS_SCOUT);
  }
  for (uint16_t n = 0; n < sizeof later_designs / sizeof later_designs[0]; n++) make_planned_design(&later_designs[n]);
  FRAME_LEAVE();
}

/* The frame of ai2_turn: what the functions it calls fill in. */
enum {
  AI2_FRAME = 148, AI2_WAYPOINT_AT = -142, AI2_LANDING_AT = -124, AI2_COST_AT = -106, AI2_BUDGET_AT = -90, AI2_STALE_AT = -74, AI2_PRICE_AT = -58,
  AI2_WORMHOLE_AT = -40, NEWEST_BATTLESHIP_AT = -26, NEWEST_BOMBER_AT = -24, NEWEST_FREIGHTER_AT = -22, NEWEST_CRUISER_AT = -20, AI2_DESIGN_AT = -18
};
struct Ai2Designs {
  uint16_t battleship, bomber, freighter, cruiser; /* the newest designs, NO_DESIGN = none */
  int16_t freighters;                              /* the number of ships */
  uint16_t good_planets;
};
/* The newest design of a pair, and its ships; old ones without ships are given up. */
static uint16_t newest_of_pair(uint16_t slot, uint16_t age, int16_t newest_at, int16_t *ships)
{
  int16_t count = CALLS(count_ships_and_retire_designs, slot, slot + 1, age, (uint16_t)(rt_bp + newest_at), (uint16_t)(rt_bp + AI2_STALE_AT));
  if (ships != NULL) *ships = count;
  return BP_LOCAL(uint16_ua, newest_at);
}

/* How many of a sort the first own fleet at a planet has that has some. */
static int16_t ships_at(uint16_t planet_id, uint16_t slot)
{
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->planet_id == planet_id && fleet_ships(fleet, slot) > 0 && fleet->owner == g_current_player) return fleet_ships(fleet, slot);
  }
  return 0;
}
/* Does the first own fleet at a planet that is strong enough to attack have enough bombers? */
static bool warfleet_has_bombers(uint16_t planet_id)
{
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->planet_id != planet_id || fleet->owner != g_current_player || ai2_warfleet_strong_enough(at, 2) == 0) continue;
    return (int16_t)(uint16_t)(fleet->ship_count[SLOT_BOMBER] + fleet->ship_count[SLOT_BOMBER + 1]) >= g_attack_bombers;
  }
  return false;
}
enum { BUILT_NOTHING, BUILT_SOME, CANNOT_PAY };
/* Queue up to five ships of a design, as many as can be paid with what the queue leaves; nothing when there are `enough` of them in the game. */
static uint16_t queue_affordable(uint32_t planet, uint16_t design, uint16_t enough, bool *queued)
{
  enum { AT_ONCE = 5, AMOUNTS = 4 };
  if (design == NO_DESIGN || own_ship_design(design)->total_remaining >= enough) return BUILT_NOTHING;
  int32_t left[AMOUNTS];
  budget_left(planet, AI2_BUDGET_AT, AI2_COST_AT, left);
  for (uint16_t kind = 0; kind < AMOUNTS; kind++)
    if (left[kind] < 0) return CANNOT_PAY;
  for (uint16_t n = 0; n < AT_ONCE; n++) {
    CALL(copy_design_cost, g_current_player, DS_DEFAULT_SHIP_DESIGNS + design * sizeof(struct ShipDesign), MEM_SEL_DGROUP, (uint16_t)(rt_bp + AI2_PRICE_AT));
    for (uint16_t kind = 0; kind < AMOUNTS; kind++) {
      left[kind] = sub32(left[kind], BP_LOCAL(uint16_ua, AI2_PRICE_AT + kind * 2));
      if (left[kind] < 0) return CANNOT_PAY;
    }
    queue_ships(design, 1);
    *queued = true;
  }
  return BUILT_SOME;
}
/* Queue ships at a big starbase of the kind 2; true when something was queued. */
static bool ai2_build(uint32_t at, const struct Ai2Designs *designs)
{
  enum { FREIGHTER_TECH = 5, PROPULSION = 2, PLANETS_PER_FREIGHTER = 10, FREIGHTERS_PER_HUB = 2, EARLY_TURNS = 10, MINELAYERS_FEW = 10, MINELAYERS_ENOUGH = 17,
         MINELAYERS_BUILT = 3, BOMBERS_BUILT = 4 };
  const struct Planet *planet = FAR_AT(struct Planet, at);
  const struct Player *player = player_row(g_current_player);
  bool queued = false;
  int16_t wanted = (int16_t)player->planet_count / PLANETS_PER_FREIGHTER;
  int16_t for_hubs = (int16_t)(uint16_t)(freight_hubs()->count * FREIGHTERS_PER_HUB);
  if (wanted < for_hubs) wanted = for_hubs;
  if (player->tech_levels[PROPULSION] >= FREIGHTER_TECH && designs->freighter != NO_DESIGN &&
      (designs->freighters < wanted || ((int16_t)(uint16_t)(wanted * 10) / 7 > designs->freighters && CALL16(random_below, 4) == 0))) {
    queue_ships(designs->freighter, 1);
    queued = true;
  }
  if (designs->good_planets != 0 && own_ship_design(SLOT_COLONY)->total_remaining == 0 && g_current_turn > EARLY_TURNS) {
    queue_ships(SLOT_COLONY, 1);
    queued = true;
  }
  CALL(race_growth_rate, g_current_player); /* the original does not use these two */
  CALL(planet_resources_per_year, ARG32(at), g_current_player);
  if (!design_free(SLOT_MINES) && CALL16(random_below, 3) == 0) {
    int16_t here = ships_at(planet->id, SLOT_MINES);
    if ((here < MINELAYERS_FEW || (here < MINELAYERS_ENOUGH && CALL16(random_below, 8) == 0)) && CALL16(random_below, here * 2 + 1) == 0) {
      queue_ships(SLOT_MINES, MINELAYERS_BUILT);
      queued = true;
    }
  }
  if (designs->bomber != NO_DESIGN && warfleet_has_bombers(planet->id)) {
    queue_ships(designs->bomber, BOMBERS_BUILT);
    return true;
  }
  int16_t planets = (int16_t)g_planet_count_in_game;
  if (queue_affordable(at, designs->cruiser, (uint16_t)(planets / 12 + 8), &queued) != CANNOT_PAY)
    queue_affordable(at, designs->battleship, (uint16_t)(planets / 24 + 4), &queued);
  return queued;
}

/* Give a fleet of the kind 2 its order; false when no other fleet is to get one. *home: see send_freighter. */
static bool ai2_order_fleet(uint32_t at, const struct FleetChains *chains, uint32_t *home)
{
  enum { LAY_YEARS = 5, COLONISTS_MIN = 200, COLONISTS_ABOARD = 150, BOMBERS_MIN = 2, BATTLESHIPS_MIN = 3 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  bool stranded = engine_of(SLOT_SCOUT) < ENGINE_BETTER && (int32_t)fleet->fuel < NO_FUEL;
  if (has_next_waypoint(fleet)) {
    if (stranded) scrap_fleet(fleet);
  } else if (fleet->ship_count[SLOT_MINES] != 0) {
    if (fleet->waypoint_count != 1 || (waypoint_of(fleet, 0)->flags & WAYPOINT_TASK_MASK) != WAYPOINT_TASK_NONE) return true;
    lay_mines_here(fleet, LAY_YEARS);
  } else if (fleet->ship_count[SLOT_COLONY] != 0) {
    uint16_t decision = COLONIZER_SCRAPPED;
    if (own_ship_design(SLOT_COLONY)->hull == HULL_MEDIUM_FREIGHTER) {
      select_fleet(fleet);
      decision = colonizer_decision(at, COLONISTS_MIN);
    }
    if (decision == COLONIZER_SCRAPPED) scrap_fleet(fleet);
    if (decision != COLONIZER_GOES) return true;
    BP_LOCAL(uint32_ua, AI2_WORMHOLE_AT) = 0;
    uint16_t planet_id = CALL16(nearest_planet_to_colonize, ARG32(at), 0);
    if (at_own_planet(fleet)) {
      select_fleet(fleet);
      move_colonists(fleet, COLONISTS_ABOARD);
    }
    if (planet_id == PLANET_NONE) return true;
    CALL(send_colonizer, ARG32(at), planet_id);
    note_colonizer_bound(planet_id);
  } else if (CALL16(fleet_has_freighter, ARG32(at)) != 0) {
    return send_freighter(at, home);
  } else if (fleet->ship_count[SLOT_BOMBER] != 0 || fleet->ship_count[SLOT_BOMBER + 1] != 0) {
    uint32_t from = *home; /* in deep space: a bug of the original, see ai2_turn */
    select_fleet(fleet);
    if (fleet->planet_id != PLANET_NONE) {
      from = CALL(planet_by_id, fleet->planet_id);
      const struct Planet *planet = FAR_AT(struct Planet, from);
      if (planet->owner == g_current_player) {
        if (has_starbase(planet) && !(has_either(fleet, SLOT_BOMBER, BOMBERS_MIN) && has_either(fleet, SLOT_BATTLESHIP, BATTLESHIPS_MIN))) return true;
        selected_fleet_io(fleet->id);
      } else if (planet->owner != OWNER_NONE && !enemy_warship_here(chains->foreign, fleet)) {
        return true;
      }
    }
    attack_from(from, at, AI2_WAYPOINT_AT);
  } else if (fleet->ship_count[SLOT_SCOUT] != 0) {
    select_fleet(fleet);
    if (stranded) scrap_fleet(fleet);
    else send_scout(at, chains, AI2_WORMHOLE_AT);
  }
  return true;
}

/* ai2_turn: the turn of a computer player of kind 2.
 * Tag: 19:0x0400 FUN_1090_0400, FAR CDECL (choices: near buffer for the list of items a planet can build); no result. */
DECOMP(19, 0x0400, ai2_turn, FAR_CDECL)
void ai2_turn(uint16_t choices)
{
  enum {
    GOALS_CS_AT = 709, GOALS = 18, RESEARCH_FROM_TURN = 10, RESEARCH_PERCENT = 20, MERGE_DEFENDERS_FROM = 30, MERGE_FROM = 50, SPLIT_FROM = 60, BIG_COLONISTS = 1500,
    WARSHIP_DESIGNS = 3 << SLOT_BOMBER | 3 << SLOT_BATTLESHIP | 3 << SLOT_CRUISER, MINES_DESIGN = 1 << SLOT_MINES, DEFENDER_DESIGN = 1 << SLOT_DEFENDER
  };
  FRAME_ENTER_REGS(AI2_FRAME, 2);
  uint16_t goal = CALL16(choose_research, GOALS_CS_AT, SEG_SEL(19), GOALS, (uint16_t)(rt_bp + AI2_DESIGN_AT),
                         g_current_turn < RESEARCH_FROM_TURN ? 0 : RESEARCH_PERCENT);
  if (g_current_turn > MERGE_FROM) {
    CALL(merge_fleets_of_designs, WARSHIP_DESIGNS);
    CALL(merge_fleets_of_designs, MINES_DESIGN);
  }
  if (g_current_turn > MERGE_DEFENDERS_FROM) CALL(merge_fleets_of_designs, DEFENDER_DESIGN);
  set_fleet_limits(&g_attack_warships);
  memset(&BP_LOCAL(uint8_t, AI2_STALE_AT), 0, SHIP_DESIGNS_PER_PLAYER);
  uint16_t age = g_current_turn < 120 ? 50 : g_current_turn < 200 ? 70 : 100;
  struct Ai2Designs designs;
  designs.cruiser = newest_of_pair(SLOT_CRUISER, age, NEWEST_CRUISER_AT, NULL);
  designs.freighter = newest_of_pair(SLOT_FREIGHTER, age, NEWEST_FREIGHTER_AT, &designs.freighters);
  designs.bomber = newest_of_pair(SLOT_BOMBER, age, NEWEST_BOMBER_AT, NULL);
  designs.battleship = newest_of_pair(SLOT_BATTLESHIP, age, NEWEST_BATTLESHIP_AT, NULL);
  if (g_current_turn > SPLIT_FROM) CALL(split_fleets_by_design, (uint16_t)(rt_bp + AI2_STALE_AT));
  CALL(ai2_create_designs, goal);

  designs.good_planets = count_good_planets();
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = planet_table_at(n);
    const struct Planet *planet = FAR_AT(struct Planet, at);
    planet_info(planet->id)->fleet_bound = 1;
    if (!note_planet_worth(at) || !has_starbase(planet) || colonists_of(planet) < BIG_COLONISTS) continue;
    CALL(select_object, OBJECT_PLANET, planet->id);
    CALL(production_open_queue, choices);
    bool queued = !builds_already(false) && ai2_build(at, &designs);
    CALL(production_close_queue, queued);
  }

  struct FleetChains chains = {0, 0};
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player) {
      put_in_chain(&chains.foreign, at);
      continue;
    }
    if (CALL16(fleet_has_warship, ARG32(at)) != 0) put_in_chain(&chains.own, at);
    fleet->flags &= (uint8_t)~FLEET_FLAG_ORDERED;
    check_target_of_transport(at, AI2_LANDING_AT);
  }
  g_colonize_states_noted = 0;
  /* A warfleet in deep space looks for targets around `home`. A bug of the original: until a freighter has set it, it is the end of the planet table. */
  uint32_t home = planet_table_at(g_planet_count);
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    if (FAR_AT(struct Fleet, at)->owner == g_current_player && !ai2_order_fleet(at, &chains, &home)) break;
  }
  CALL(plan_planet_production, goal, choices, BP_LOCAL(uint16_ua, AI2_DESIGN_AT), (uint16_t)(rt_bp + AI2_BUDGET_AT), (uint16_t)(rt_bp + AI2_COST_AT));
  CALL(queue_mines_and_factories);
  FRAME_LEAVE();
}

/* ---- the kind 3 ---- */

enum { SLOT_REMOTE_MINER = 7 /* and 8 */, SLOT_WARFLEET = 13 /* and 14 */ };
enum { AI3_FRAME = 114, AI3_WAYPOINT_AT = -110, AI3_LANDING_AT = -92, AI3_BUDGET_AT = -74, AI3_COST_AT = -58, AI3_WORMHOLE_AT = -30, AI3_DESIGN_AT = -20 };
static bool has_miners(const struct Fleet *fleet) { return fleet->ship_count[SLOT_REMOTE_MINER] != 0 || fleet->ship_count[SLOT_REMOTE_MINER + 1] != 0; }

/* ai3_turn_nop: an empty function that ai3_turn calls; what it had to do is gone.
 * Tag: 19:0x212e FUN_1090_212e, FAR CDECL (the result of choose_research); no result. */
DECOMP(19, 0x212e, ai3_turn_nop, FAR_CDECL)
void ai3_turn_nop(uint16_t unused)
{
  (void)unused;
}

/* How much an unowned planet is worth for remote mining: half its mineral concentrations, 75 for a high one. */
static void note_mining_worth(const struct Planet *planet)
{
  enum { WELL_KNOWN = 3, HIGH = 66, WORTH_HIGH = 75, WORTH_MAX = 127 };
  if (planet->owner != OWNER_NONE || planet->info_level < WELL_KNOWN) return;
  uint8_t worth = 0;
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) {
    uint8_t concentration = planet->mineral_concentration[kind];
    worth = (uint8_t)(worth + (concentration > HIGH ? WORTH_HIGH : concentration >> 1));
  }
  planet_info(planet->id)->unowned_worth = worth > WORTH_MAX ? WORTH_MAX : worth;
}

/* A fleet of remote miners takes its planet; false when that belongs to somebody by now. True, too, when the fleet is on its way to no planet. */
static bool check_miner(const struct Fleet *fleet)
{
  uint16_t planet_id = fleet->planet_id;
  if (planet_id != PLANET_NONE) {
    uint32_t planet = CALL(planet_by_id, planet_id);
    if (FAR_AT(struct Planet, planet)->owner != OWNER_NONE) return false;
  } else {
    if (!has_next_waypoint(fleet)) return true;
    planet_id = waypoint_of(fleet, 1)->target_id;
  }
  planet_info(planet_id)->unowned_worth |= WORTH_TAKEN;
  return true;
}
/* Send remote miners on when their planet is not worth it any more. */
static void send_miner_on(uint32_t at)
{
  enum { STAY_WORTH = 4, MINER_WARP = 6 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (fleet->planet_id == PLANET_NONE) return;
  select_fleet(fleet);
  if (planet_info(fleet->planet_id)->unowned_worth >= STAY_WORTH) return;
  uint32_t target = CALL(best_planet_by, DS_CURSOR_PLANET, MEM_SEL_DGROUP, ARG32(FN_cb_score_mining_planet));
  if (target == 0) return;
  uint16_t id = FAR_AT(struct Planet, target)->id;
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, AI3_WAYPOINT_AT);
  set_target(waypoint, WAYPOINT_TARGET_PLANET, id, planet_position(id));
  set_task_and_warp(waypoint, WAYPOINT_TASK_REMOTE_MINING, MINER_WARP);
  CALL(set_fleet_destination, ARG32(at), (uint16_t)(rt_bp + AI3_WAYPOINT_AT), 1);
  planet_info(id)->unowned_worth |= WORTH_TAKEN;
  planet_info(fleet->planet_id)->unowned_worth &= WORTH_TAKEN;
}

/* Give a fleet of the kind 3 its order; false when no other fleet is to get one. *home: see send_freighter. */
static bool ai3_order_fleet(uint32_t at, const struct FleetChains *chains, uint32_t *home)
{
  enum { COLONISTS_MIN = 50, COLONISTS_ABOARD = 25, WARSHIPS_MIN = 2 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (has_miners(fleet)) {
    send_miner_on(at);
  } else if (has_next_waypoint(fleet)) {
    return true;
  } else if (fleet->ship_count[SLOT_COLONY] != 0) {
    select_fleet(fleet);
    uint16_t decision = colonizer_decision(at, COLONISTS_MIN);
    if (decision == COLONIZER_SCRAPPED) scrap_fleet(fleet);
    if (decision != COLONIZER_GOES) return true;
    BP_LOCAL(uint32_ua, AI3_WORMHOLE_AT) = 0;
    uint16_t wormhole_at = engine_of(SLOT_COLONY) >= ENGINE_GOOD ? (uint16_t)(rt_bp + AI3_WORMHOLE_AT) : 0;
    uint16_t planet_id = CALL16(nearest_planet_to_colonize, ARG32(at), wormhole_at);
    if (at_own_planet(fleet)) {
      select_fleet(fleet);
      move_colonists(fleet, COLONISTS_ABOARD);
    }
    uint32_t wormhole = BP_LOCAL(uint32_ua, AI3_WORMHOLE_AT);
    if (planet_id != PLANET_NONE) {
      CALL(send_colonizer, ARG32(at), planet_id);
      note_colonizer_bound(planet_id);
    } else if (wormhole != 0) {
      CALL(send_fleet_to_map_object, ARG32(at), ARG32(wormhole));
    }
  } else if (CALL16(fleet_has_freighter, ARG32(at)) != 0) {
    return send_freighter(at, home);
  } else if (fleet->ship_count[SLOT_WARFLEET] != 0 || fleet->ship_count[SLOT_WARFLEET + 1] != 0) {
    uint32_t from = *home;
    select_fleet(fleet);
    if (fleet->planet_id != PLANET_NONE) {
      from = CALL(planet_by_id, fleet->planet_id);
      const struct Planet *planet = FAR_AT(struct Planet, from);
      if (planet->owner == g_current_player) {
        if (has_starbase(planet) && !has_either(fleet, SLOT_WARFLEET, WARSHIPS_MIN)) return true;
        selected_fleet_io(fleet->id);
      } else if (planet->owner != OWNER_NONE && !enemy_warship_here(chains->foreign, fleet)) {
        return true;
      }
    }
    attack_from(from, at, AI3_WAYPOINT_AT);
  } else if (fleet->ship_count[SLOT_SCOUT] != 0) {
    select_fleet(fleet);
    if (engine_of(SLOT_SCOUT) == ENGINE_SECOND_BEST && (int32_t)fleet->fuel < NO_FUEL) scrap_fleet(fleet);
    else send_scout(at, chains, AI3_WORMHOLE_AT);
  }
  return true;
}

/* ai3_turn: the turn of a computer player of kind 3.
 * Tag: 19:0x1594 FUN_1090_1594, FAR CDECL (choices: near buffer for the list of items a planet can build); no result. */
DECOMP(19, 0x1594, ai3_turn, FAR_CDECL)
void ai3_turn(uint16_t choices)
{
  enum { RESEARCH_FROM_TURN = 20, RESEARCH_PERCENT = 15, BIG_COLONISTS = 1000 };
  FRAME_ENTER_REGS(AI3_FRAME, 2);
  bool colonizer_queued = false; /* one a turn */
  uint16_t goal = CALL16(choose_research, 0, 0, 0, (uint16_t)(rt_bp + AI3_DESIGN_AT), g_current_turn < RESEARCH_FROM_TURN ? 0 : RESEARCH_PERCENT);
  ai3_turn_nop(goal);
  uint16_t good_planets = count_good_planets();
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = planet_table_at(n);
    const struct Planet *planet = FAR_AT(struct Planet, at);
    planet_info(planet->id)->fleet_bound = 1;
    note_mining_worth(planet);
    if (!note_planet_worth(at) || !has_starbase(planet) || colonists_of(planet) < BIG_COLONISTS) continue;
    CALL(select_object, OBJECT_PLANET, planet->id);
    CALL(production_open_queue, choices);
    bool queued = false;
    if (!builds_already(true)) {
      uint32_t colonizers = own_ship_design(SLOT_COLONY)->total_remaining;
      if (g_current_turn == 0) { /* two scouts; closed as if nothing was queued */
        queue_ships(SLOT_SCOUT, 1);
        queue_ships(SLOT_SCOUT, 1);
      } else if (!colonizer_queued && (colonizers == 0 || colonizers + 1 < good_planets)) {
        colonizer_queued = queued = true;
        queue_ships(SLOT_COLONY, 1);
      }
    }
    CALL(production_close_queue, queued);
  }

  struct FleetChains chains = {0, 0};
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player) {
      put_in_chain(&chains.foreign, at);
      continue;
    }
    if (CALL16(fleet_has_scout_or_warship, ARG32(at)) != 0) put_in_chain(&chains.own, at);
    fleet->flags &= (uint8_t)~FLEET_FLAG_ORDERED;
    if (!has_miners(fleet) || (int16_t)fleet->waypoint_count < 1) check_target_of_transport(at, AI3_LANDING_AT);
    else if (!check_miner(fleet)) stop_fleet(at);
  }
  g_colonize_states_noted = 0;
  /* Where a warfleet in deep space looks for targets from. A bug of the original: before a freighter has set it, it is no planet at all but a pointer
   * made of the note whether a colony ship was queued. */
  uint32_t home = MK_FP(colonizer_queued, 0);
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    if (FAR_AT(struct Fleet, at)->owner == g_current_player && !ai3_order_fleet(at, &chains, &home)) break;
  }
  CALL(plan_planet_production, goal, choices, BP_LOCAL(uint16_ua, AI3_DESIGN_AT), (uint16_t)(rt_bp + AI3_BUDGET_AT), (uint16_t)(rt_bp + AI3_COST_AT));
  CALL(queue_mines_and_factories);
  FRAME_LEAVE();
}
