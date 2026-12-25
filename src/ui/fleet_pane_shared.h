/* What the files of code segment 10 share: ui/fleet_pane.c, game/fleet_rules.c, ui/cargo_dialog.c. Included by these files only. */
#ifndef STARS_UI_FLEET_PANE_SHARED_H
#define STARS_UI_FLEET_PANE_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/fp80.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/user.h"
#include "src/info.h"
#include "src/pane.h"

/* Functions that another file of the segment calls directly. */
uint16_t can_split_fleet(int32_t total_ships);
uint16_t can_split_all(int32_t total_ships);
uint16_t can_merge_fleets(uint16_t fleet_near);


enum { NOBODY = 0xffff, FULL_REPORT = 7, SWP_MOVE_AND_SIZE = SWP_NOZORDER | SWP_NOACTIVATE };
enum { COMBOS = 3, TASK_COMBO = 0, OPTION_COMBO = 1, CARGO_COMBO = 2, DESIGNS = 16 };
/* What draw_cargo_gauge shows. */
enum { GAUGE_FUEL = 4, GAUGE_CARGO = 5, GAUGE_WARP = 6, GAUGE_PATROL = 7 };

static inline struct Fleet *current_fleet(void) { return &NEAR_AT(struct Fleet, DS_CURRENT_FLEET); }
static inline uint32_t waypoint_position(const struct Waypoint *w) { return *(const uint32_ua *)(const void *)w; }
static inline struct Fleet *fleet_at(uint32_t at) { return LIN(at); }
/* Entry n of the far array of fleets. */
static inline uint32_t fleet_entry(uint32_t table, uint16_t n) {
  return *FAR_REC(uint32_ua, FP_SEG(table), (uint16_t)(FP_OFF(table) + n * sizeof(FARPTR)));
}
static inline uint32_t button_text_color(void) { enum { DS_COLOR_BTNTEXT = 10352 }; return NEAR_AT(uint32_ua, DS_COLOR_BTNTEXT); }
/* The kind of the other side of a cargo transfer that goes into space. */
enum { KIND_SPACE = 4, SHIP_LIST_MARGIN = 10 };

/* Reload the current fleet and redraw what a change of its ships touches. */
static inline void after_ships_change(void) {
  CALL(fill_fleets_combo, g_current_fleet_id);
  CALL(fleet_record_io, g_current_fleet_id, DS_CURRENT_FLEET);
  CALL(fill_fleet_composition_list);
}

/* The two things a ship can carry. */
enum { HOLDS_FUEL = 1, HOLDS_CARGO = 2 };
enum { CARGO_AMOUNTS = 5, MOST_SHIPS = 0x7ffe, PACKET_SIZE_MASK = 0x3fff, PACKET_SIZE_UNIT = 10 };

enum { CLICK_FRAME = 68, BUTTON_AT = -68, HIT_AT = -44, CLICK_CLIENT_AT = -30, MOUSE_AT = -18 };

/* The amount in the record of a fleet; the fuel stands behind the four kinds of cargo. */
static inline int32_t packet_capacity(const struct MapObject *packet) { return (packet->packet_size & PACKET_SIZE_MASK) * PACKET_SIZE_UNIT; }
static inline int32_ua *fleet_amount(uint16_t record, uint16_t cargo) {
  return &NEAR_AT(int32_ua, (uint16_t)(record + offsetof(struct Fleet, cargo) + cargo * sizeof(int32_t)));
}
static inline bool fleet_is_shown(void) { return g_selection_kind == KIND_FLEET; }

/* The far address of waypoint n of a list. */
static inline uint32_t waypoint_address(uint32_t list, int16_t n) {
  return MK_FP(FP_SEG(list), (uint16_t)(FP_OFF(list) + sizeof(struct ListHeader) + n * sizeof(struct Waypoint)));
}
/* Move the waypoints behind number n one place down. */
static inline void close_waypoint_gap(const struct Fleet *fleet, int16_t n) {
  uint32_t to = waypoint_address(fleet->waypoints, n), from = waypoint_address(fleet->waypoints, (int16_t)(n + 1));
  CALL(crt_far_memmove, ARG32(to), ARG32(from), (uint16_t)((fleet->waypoint_count - n - 1) * sizeof(struct Waypoint)));
}
static inline void count_one_waypoint_less(struct Fleet *fleet) {
  fleet->waypoint_count--;
  FAR_AT(struct ListHeader, fleet->waypoints)->count--;
}

#endif /* STARS_UI_FLEET_PANE_SHARED_H */
