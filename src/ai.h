/* Small pieces that the turns of the computer players are made of (segments 19 and 21). */
#ifndef STARS_SRC_AI_H
#define STARS_SRC_AI_H

#include <string.h>

#include "src/pane.h"
#include "src/stars.h"

/* ---- planets and designs ---- */

static inline bool has_starbase(const struct Planet *planet) { return (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0; }
static inline int32_t colonists_of(const struct Planet *planet) { return (int32_t)planet->surface_cargo[CARGO_COLONISTS]; }
static inline bool design_free(uint16_t slot) { return (own_ship_design(slot)->flags & DESIGN_FLAG_FREE) != 0; }
static inline void queue_ships(uint16_t slot, uint16_t count) { CALL(queue_production, slot, count, PROD_CLASS_STARBASE, QUEUE_END); }
/* Give up a design of which no ship is left. copy_at: the local of the frame for the copy that 18:0x0630 gets. */
static inline void drop_design(uint16_t slot, int16_t copy_at)
{
  struct ShipDesign *copy = &BP_LOCAL(struct ShipDesign, copy_at);
  *copy = *own_ship_design(slot);
  copy->flags |= DESIGN_FLAG_FREE;
  CALL(commit_design_to_slot_maybe, (uint16_t)(rt_bp + copy_at), slot);
}

/* The minerals and resources that the production queue of a planet leaves over. */
static inline void budget_left(uint32_t planet, int16_t budget_at, int16_t cost_at, int32_t *left)
{
  CALL(planet_budget, ARG32(planet), (uint16_t)(rt_bp + budget_at));
  CALL(queue_cost, ARG32(planet), (uint16_t)(rt_bp + cost_at));
  for (uint16_t kind = 0; kind <= MINERAL_COUNT; kind++)
    left[kind] = sub32(BP_LOCAL(int32_ua, budget_at + kind * 4), BP_LOCAL(int32_ua, cost_at + kind * 4));
}

/* ---- fleets ---- */

static inline bool has_next_waypoint(const struct Fleet *fleet) { return (int16_t)fleet->waypoint_count > 1; }
static inline const struct Waypoint *waypoint_of(const struct Fleet *fleet, uint16_t n) { return FLEET_WAYPOINT(fleet->waypoints, n); }
static inline uint16_t target_kind(const struct Waypoint *waypoint) { return waypoint->flags & WAYPOINT_TARGET_MASK; }
static inline bool heads_for_planet(const struct Fleet *fleet) { return has_next_waypoint(fleet) && target_kind(waypoint_of(fleet, 1)) == WAYPOINT_TARGET_PLANET; }
static inline void select_fleet(const struct Fleet *fleet) { CALL(select_object, OBJECT_FLEET, fleet->id); }
/* Read the record of a fleet into the selected one, or (0xffff) write the selected one back. */
static inline void selected_fleet_io(uint16_t fleet_id) { CALL(fleet_record_io, fleet_id, DS_CURRENT_FLEET); }
enum { STORE_SELECTED = 0xffff };
static inline struct Waypoint *selected_waypoint(uint16_t n) { return FLEET_WAYPOINT(MK_FP(g_waypoint_table_segment_maybe, g_waypoint_table), n); }
/* From the planet where the fleet is to the fleet; below 0 the other way. */
static inline void load_cargo(const struct Fleet *fleet, uint16_t cargo, int16_t amount)
{
  CALL(move_cargo, OBJECT_PLANET, fleet->planet_id, OBJECT_FLEET, fleet->id, cargo, amount);
}
static inline void move_colonists(const struct Fleet *fleet, int16_t amount)
{
  load_cargo(fleet, CARGO_COLONISTS, amount);
  selected_fleet_io(fleet->id);
}
/* Set the target of a waypoint. Fields that no caller sets keep what the stack held, as in the original. */
static inline void set_target(struct Waypoint *waypoint, uint16_t kind, uint16_t id, uint32_t place)
{
  waypoint->target_id = id;
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TARGET_MASK) | kind | WAYPOINT_FLAG_1000);
  waypoint->x = (uint16_t)place;
  waypoint->y = (uint16_t)(place >> 16);
}
static inline void set_task_and_warp(struct Waypoint *waypoint, uint16_t task, uint16_t warp)
{
  waypoint->flags = (uint16_t)((waypoint->flags & ~(WAYPOINT_TASK_MASK | WAYPOINT_WARP_MASK)) | task | (warp << WAYPOINT_WARP_SHIFT & WAYPOINT_WARP_MASK));
}
static inline void set_selected_task(uint16_t task) { selected_waypoint(0)->flags = (uint16_t)((selected_waypoint(0)->flags & ~WAYPOINT_TASK_MASK) | task); }

/* Order the selected fleet to scrap itself. */
static inline void store_scrap_task(void)
{
  set_selected_task(WAYPOINT_TASK_SCRAP);
  selected_fleet_io(STORE_SELECTED);
}
static inline void scrap_fleet(const struct Fleet *fleet)
{
  select_fleet(fleet);
  store_scrap_task();
}
/* For this task the two words of a patrol hold the number of years. */
static inline void lay_mines_here(const struct Fleet *fleet, uint16_t years)
{
  select_fleet(fleet);
  set_selected_task(WAYPOINT_TASK_LAY_MINES);
  selected_waypoint(0)->patrol_warp = years;
  selected_waypoint(0)->patrol_range = years;
  selected_fleet_io(STORE_SELECTED);
}

/* The sizes that a warfleet should have before it attacks, by the turn: fighters and bombers for an own planet, and for a foreign one; four bytes.
 * Returns the greatest number of bombers. */
static inline uint16_t set_fleet_limits(uint8_t *limits)
{
  int16_t fighters = 3, bombers = 6;
  if (g_current_turn > 130) fighters = (int16_t)((g_current_turn - 120) / 20 + 3);
  if (fighters > 50) fighters = 50;
  if (g_current_turn > 115) bombers = (int16_t)((g_current_turn - 100) / 22 + 6);
  if (bombers > 12) bombers = 12;
  limits[0] = (uint8_t)fighters;
  limits[1] = (uint8_t)fighters >> 1;
  limits[2] = (uint8_t)bombers;
  limits[3] = (uint8_t)(bombers / 2 - 1 > 3 ? 3 : bombers / 2 - 1);
  return (uint16_t)bombers;
}
/* Bit 4 of the game flags: the computer players leave each other alone as long as there is somebody else. */
enum { GAME_FLAG_SPARE_COMPUTERS = 16 };
static inline bool spares_computers(void) { return (g_game_flags & GAME_FLAG_SPARE_COMPUTERS) != 0; }
/* The foreign planet that a warfleet at the planet `from` attacks next, 0 = none. */
static inline uint32_t planet_to_attack(uint32_t from)
{
  uint32_t target = spares_computers() ? CALL(best_planet_by, ARG32(from), ARG32(FN_cb_score_human_planet_by_distance)) : 0;
  return target != 0 ? target : CALL(best_planet_by, ARG32(from), ARG32(FN_cb_score_planet_by_distance));
}

#endif /* STARS_SRC_AI_H */
