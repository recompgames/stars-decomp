/* What the files of code segment 11 share: ui/scanner.c, ui/scanner_draw.c. Included by these files only. */
#ifndef STARS_UI_SCANNER_SHARED_H
#define STARS_UI_SCANNER_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/fp80.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/text.h"
#include "runtime/user.h"
#include "src/crt34.h"
#include "src/info.h"
#include "src/pane.h"

/* Functions that another file of the segment calls directly. */
int16_t map_to_pixels(int16_t length);
int16_t pixels_to_map(int16_t pixels);
void map_to_window(uint16_t point_at);
void window_to_map(uint16_t point_at);


/* The zoom steps of the scanner (g_zoom_preset): the percentage is the name. */
enum { ZOOM_25 = -4, ZOOM_38, ZOOM_50, ZOOM_75, ZOOM_100, ZOOM_125, ZOOM_150, ZOOM_200, ZOOM_400 };

/* The low ten bits of Planet.driver_target and route_target: 1 + the planet aimed at, 0 = none. */
enum { AIM_MASK = 0x3FF };

/* DS:0x4bf0, the far pointer to the waypoint list of the selected fleet. */
enum { DS_CURSOR_WAYPOINTS = 19440 };

static inline int16_t zoom_preset(void) { return (int16_t)g_zoom_preset; }
static inline int16_t add16(int16_t a, int16_t b) { return (int16_t)(a + b); }
static inline int16_t subtract16(int16_t a, int16_t b) { return (int16_t)(a - b); }

static inline struct Fleet *fleet_at_far(uint32_t fp) { return FAR_AT(struct Fleet, fp); }
static inline struct MapObject *map_object_at(uint16_t off) { return FAR_REC(struct MapObject, g_map_objects_segment, off); }
static inline uint16_t map_object_end(void) { return (uint16_t)(g_map_objects + (uint16_t)(g_map_object_count * sizeof(struct MapObject))); }

static inline struct MapObject *map_object_number(uint16_t n) { return map_object_at((uint16_t)(g_map_objects + (uint16_t)(n * sizeof(struct MapObject)))); }
static inline struct MapObject *selected_map_object(void) { return map_object_number(g_selected_map_object); }

/* The x87 constants of DGROUP the arrow of a moving thing is computed with. */
enum {
  DS_ONE = 7936,                /* 1.0 */
  DS_BARB_REACH_SQUARED = 7944, /* 24.0 */
  DS_QUARTER_PI = 7952,
  DS_TICK_LENGTH = 7960, /* 5.0 */
  DS_HALF_UP = 7968,     /* 0.5 */
  DS_HALF_PI = 7976
};

static inline uint32_t waypoint_place(uint16_t n) {
  uint32_t list = NEAR_AT(uint32_ua, DS_CURSOR_WAYPOINTS);
  return *(uint32_ua *)FLEET_WAYPOINT(list, n);
}

/* What the status line shows instead of the selected place, while the mouse drags a waypoint or measures a distance. */
struct StatusSubject {
  uint16_ua kind; /* NEAREST_* of the thing, 0 for a point in space */
  uint16_ua id;
  uint32_ua place;
  uint16_ua text; /* near pointer to the name, or 0 for the name of the thing */
  uint16_ua from; /* near pointer to the place the distance is measured from, or 0 for the selected object */
};
_Static_assert(sizeof(struct StatusSubject) == 12, "12 bytes at 11:0x44bc");
/* The texts of DGROUP the scanner uses. */
enum {
  DS_ID_WIDEST = 1400,    /* "ID #000" */
  DS_ID_FORMAT = 1408,    /* "ID #%d" */
  DS_WP_FORMAT = 1415,    /* "WP #%d" */
  DS_X_WIDEST = 1422,     /* "X: 8888" */
  DS_X_FORMAT = 1430,     /* "X: %d" */
  DS_Y_FORMAT = 1436,     /* "Y: %d" */
  DS_DEEP_WAYPOINT = 1442, /* "Deep Space Waypoint" */
  DS_LY = 1462,           /* "ly" */
  DS_LIGHT_YEARS = 1465,  /* "light years" */
  DS_FROM = 1477,         /* " from " */
  DS_STARS_TITLE = 1486,  /* "Stars!" */
  DS_DRAG_DEEP_SPACE = 1493, /* "Deep Space" */
  DS_FIND_PLACE = 1504,   /* where the find dialog was last */
  DS_FLEET_WORD = 1508,   /* "Fleet" */
  DS_MEASURE_DEEP_SPACE = 1514 /* "Deep Space" */
};

/* The map begins at 1000; the scroll positions are multiples of 4. */
enum { MAP_ORIGIN = 1000, SCROLL_STEP_MASK = ~3 };

static inline int16_t smaller(int16_t a, int16_t b) { return a < b ? a : b; }
static inline int16_t larger(int16_t a, int16_t b) { return a > b ? a : b; }

static inline struct NearestHit *selected_place(void) { return &NEAR_AT(struct NearestHit, DS_SELECTED_PLACE); }

/* The window points of a drag: where the waypoint is now and was at the start, the waypoint before it, and the one after it if any. */
enum { DRAG_NOW, DRAG_START, DRAG_BEFORE, DRAG_AFTER, DRAG_POINTS };

/* The part of the window under the map belongs to the status line. */
static inline void exclude_line_under_map(uint16_t dc, const RectUA *client) {
  ExcludeClipRect(dc, 0, subtract16(client->bottom, (int16_t)g_map_status_height), client->right, client->bottom);
}

#endif /* STARS_UI_SCANNER_SHARED_H */
