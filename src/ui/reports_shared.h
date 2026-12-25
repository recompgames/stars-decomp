/* What the files of code segment 32 share: ui/reports.c, files/map_export.c, ui/scores.c. Included by these files only. */
#ifndef STARS_UI_REPORTS_SHARED_H
#define STARS_UI_REPORTS_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/fp80.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/menu.h"
#include "runtime/user.h"
#include "src/info.h"
#include "src/pane.h"
#include "src/report.h"


/* Colours and brushes. */
enum { BLACK = 0, RED = 255, DARK_RED = 127, DARK_GREEN = 32512, DARK_YELLOW = 32639, GRAY = 8355711, BLUE = 16711680, WHITE = 16777215 };
/* DGROUP data without a type of its own. */
enum {
  DS_SCROLL_BAR_CLASS = 6022, DS_SCROLL_BAR_CLASS_2 = 6032, DS_SCORE_WINDOW_PLACE = 6042, DS_DIGIT_1 = 6050, DS_DIGIT_2 = 6052, DS_PERCENT_SIGN = 6054,
  DS_DIGIT_3 = 6056, DS_POSSIBLE_VALUE = 6058, DS_FLEET_NUMBER = 6065, DS_OTHER_FLEET_NUMBER = 6068, DS_UNKNOWN_WARP = 6071, DS_WARP = 6074,
  DS_PERCENT_ORDER = 6077, DS_FUEL_ORDER = 6085, DS_CARGO_ORDER = 6093, DS_YEARS_ORDER = 6101, DS_RANGE_ORDER = 6109, DS_WEIGHTED_AVERAGE = 6122,
  DS_FIXED_ORDER_NAMES = 2254, DS_NO_DEFENSE_RANK = 8312, DS_GAME = 112
};
enum { FLEET_OWNER_SHIFT = 9, FLEET_OWNER_MASK = 15, FLEET_NUMBER_MASK = 511 };
static inline int16_t line_height(void) { return (int16_t)g_text_line_height; }
static inline uint32_t further(uint32_t at, uint16_t bytes) { return MK_FP(FP_SEG(at), FP_OFF(at) + bytes); }
static inline uint16_t text_length(uint16_t text) { return (uint16_t)strlen(LINN(text)); }
static inline void tutorial_step(void)
{
  if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) CALL(next_tutorial_step);
}

/* The things in the rows. */
enum { ALL_KNOWN = 7 /* struct Planet.info_level, struct Fleet.version: it is an own one */ };
static inline uint32_t planet_entry(uint16_t n) { return MK_FP(g_planet_table_segment, g_planet_table + n * sizeof(struct Planet)); }
static inline const struct Planet *planet(uint32_t at) { return FAR_AT(struct Planet, at); }
static inline const struct Fleet *fleet(uint32_t at) { return FAR_AT(struct Fleet, at); }
static inline bool has_starbase(uint32_t at) { return (planet(at)->flags & PLANET_FLAG_HAS_STARBASE) != 0; }
static inline uint32_t starbase_design_at(const struct Planet *home, uint16_t owner)
{
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SB_DESIGNS + owner * sizeof(FARPTR)));
  return further(designs, (uint16_t)((home->starbase & PLANET_STARBASE_DESIGN_MASK) * sizeof(struct ShipDesign)));
}
static inline uint16_t mines(const struct Planet *home) { return (uint16_t)((home->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT); }
static inline uint16_t factories(const struct Planet *home) { return (uint16_t)(home->installations >> PLANET_FACTORIES_SHIFT); }
static inline uint32_t ship_design_at(uint16_t owner, uint16_t slot)
{
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + owner * sizeof(FARPTR)));
  return further(designs, (uint16_t)(slot * sizeof(struct ShipDesign)));
}
static inline uint32_t design_name(uint32_t design) { return further(design, offsetof(struct ShipDesign, name)); }
/* The warp a scanner saw the fleet of another player go with, -1 = not known. */
static inline int16_t seen_warp(uint32_t which)
{
  enum { WARP_KNOWN = 1048576, WARP_SHIFT = 16, WARP_MASK = 15 };
  uint32_t state = fleet(which)->state_flags;
  return (state & WARP_KNOWN) != 0 ? (int16_t)(state >> WARP_SHIFT & WARP_MASK) : -1;
}
/* The kind of a hull: the names of the columns about the fleets of others. */
enum { ANY_HULL = -1, UNARMED_HULL = 0, SCOUT_HULL = 2, WARSHIP_HULL = 3, UTILITY_HULL = 4, BOMBER_HULL = 5 };
static inline int16_t kind_of_hull(uint16_t hull)
{
  enum { KIND_MASK = 15360, KIND_SHIFT = 10 };
  uint32_t record = CALL(hull_by_number, hull);
  int16_t kind = (int16_t)((FAR_AT(struct HullRecord, record)->traits & KIND_MASK) >> KIND_SHIFT);
  return kind < SCOUT_HULL || kind > BOMBER_HULL ? UNARMED_HULL : kind;
}
static inline int32_t ships_of_kind(uint32_t which, int16_t kind)
{
  uint32_t ships = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
    int16_t count = fleet_ships(fleet(which), slot);
    if (count == 0) continue;
    if (kind != ANY_HULL && kind_of_hull(FAR_AT(struct ShipDesign, ship_design_at(fleet(which)->owner, slot))->hull) != kind) continue;
    ships += (uint32_t)(int32_t)count;
  }
  return (int32_t)ships;
}

/* The frame of draw_cell. */
enum {
  CELL_FRAME = 180, VALUE_AT = -174, KEPT_PLANET_AT = -74, OUTPUT_AT = -34, MARK_AT = -26, KINDS_AT = -18, COLOR_AT = -16, SIGN_AT = -7, LENGTH_AT = -6,
  LEAK_AT = -4
};
/* The part of the bombs that the defenses of a planet stop, 0 to 1. */
static inline float defense_coverage(uint32_t which, int16_t leak_at)
{
  CALL(planet_defense_leaks, ARG32(which), bp_near(leak_at), 0);
  return fp80_to_f32(fp80_sub(fp80_from_i32(1), fp80_from_f32(BP_LOCAL(FloatUA, leak_at))));
}
static inline int16_t whole_percent(float part) { return (int16_t)fp80_to_i32_ftol(fp80_mul(fp80_from_f32(100.0f), fp80_from_f32(part))); }
/* The hundredths of a percent that the whole percent leave. */
static inline uint16_t percent_hundredths(float part, int16_t percent)
{
  Fp80 rest = fp80_add(fp80_mul(fp80_from_i16(percent), fp80_from_f64(-0.01)), fp80_from_f32(part));
  return (uint16_t)fp80_to_i32_ftol(fp80_mul(rest, fp80_from_f64(10000.0)));
}

static inline const struct Waypoint *waypoint(uint32_t which, uint16_t n) { return FLEET_WAYPOINT(fleet(which)->waypoints, n); }
static inline uint16_t warp_of(const struct Waypoint *point) { return (point->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT; }
enum { ID_CLOSE = 2, ID_NEXT_VIEW = 198 };
static inline uint32_t ship_count(uint32_t which)
{
  uint32_t ships = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) ships += (uint32_t)(int32_t)fleet_ships(fleet(which), slot);
  return ships;
}

#endif /* STARS_UI_REPORTS_SHARED_H */
