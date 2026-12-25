/* The panes of the main window that show the selected planet or fleet (segments 9 and 10). A pane is a pile of tiles in up to two columns; every
 * tile has a title with a small button that opens and closes it. */
#ifndef STARS_SRC_PANE_H
#define STARS_SRC_PANE_H

#include "src/ui.h"

/* 16 bytes; 6 for a planet at DS:0x07c2 and 7 for a fleet at DS:0x08d6. */
struct PaneTile {
  uint16_ua top, height; /* pixels; the height counts when it is open */
  uint16_ua parts;       /* the PART_* bit of the tile */
  uint32_ua draw;        /* FAR CDECL (dc, tile: near pointer, thing: near pointer to the planet or fleet, or 0) */
  uint16_ua flags;       /* TILE_* bits */
  uint16_ua unknown_0c, unknown_0e;
};
_Static_assert(sizeof(struct PaneTile) == 16, "16 bytes at 9:0x07e0");
enum {
  DS_PLANET_TILES = 1986, PLANET_TILES = 6, DS_FLEET_TILES = 2262, FLEET_TILES = 7, DS_CURRENT_FLEET = 19340,
  TILE_COLUMN = 7, TILE_OPEN = 128,
  TILE_OTHERS = 256,       /* shows other things than the selected one: draw gets no thing */
  TILE_NAMES_THING = 512,  /* the title depends on the selected thing */
  TILE_REPAINT = 1024,     /* PART_REPAINT was asked for */
  TILE_HIDE = 2048,        /* take the controls away before they get new places */
  TILE_VALUES_ONLY = 4096, /* PART_VALUES_ONLY was asked for: the captions are there already */
  TILE_REPAINT_BIT = 10, TILE_VALUES_ONLY_BIT = 12
};
/* What draw_pane (9:0x07e0) has to draw. */
enum {
  PART_MINERALS = 1, PART_FLEETS = 4, PART_STATUS = 8, PART_PRODUCTION = 64, PART_PICTURE = 128, PART_STARBASE = 256, PART_ALL = 4095,
  PART_VALUES_ONLY = 16384, PART_REPAINT = 32768
};
enum { PART_CARGO = 1, PART_WAYPOINTS = 32, PART_LOCATION = 64, PART_TASK = 256, PART_COMPOSITION = 512 }; /* the tiles of a fleet */
enum { KIND_PLANET = 1, KIND_FLEET = 2, KIND_PACKET = 8 }; /* g_selection_kind and the kind word of an ObjectAt */

/* The bits of g_view_flags: the low four pick what the planets show, the others are the toolbar switches and filters. */
enum {
  VIEW_MODE_MASK = 15,
  VIEW_SURFACE_MINERALS = 1,
  VIEW_MINERAL_CONCENTRATION = 2,
  VIEW_PLANET_VALUE = 3,
  VIEW_POPULATION = 4,
  VIEW_NO_INFORMATION = 5,
  VIEW_ADDING_WAYPOINTS = 16,
  VIEW_SCANNER_RANGES = 32,
  VIEW_MINEFIELDS = 64,
  VIEW_FLEET_PATHS = 128,
  VIEW_IDLE_FLEETS_ONLY = 256,
  VIEW_DESIGN_FILTER = 512,
  VIEW_PLANET_NAMES = 1024,
  VIEW_ENEMY_CLASS_FILTER = 2048,
  VIEW_SHIP_COUNTS = 4096,
  VIEW_OWNER_COLORS = 8192
};
/* The buttons of the panes: indexes of g_pane_buttons. */
enum {
  PANE_CARGO, PANE_GOTO_FLEET, PANE_MERGE, PANE_GOTO, PANE_PREVIOUS, PANE_NEXT, PANE_RENAME, PANE_JETTISON, PANE_SPLIT, PANE_SPLIT_ALL,
  PANE_MERGE_FLEETS, PANE_CHANGE, PANE_CLEAR, PANE_BUTTONS
};

/* The places in a pane that the mouse can hit: 19 rectangles at DS:0x4aca, off the pane (top -5, bottom -6) when they are not shown. */
enum { DS_PANE_SPOTS = 19146, PANE_SPOTS = 19, SPOT_GONE_TOP = -5, SPOT_GONE_BOTTOM = -6 };
enum {
  SPOT_OTHER_FUEL = 1, SPOT_OTHER_CARGO = 4, SPOT_MINERALS = 6, SPOT_MINES = 7, SPOT_RESOURCES = 8, SPOT_POPULATION = 9, SPOT_DEFENSES = 10,
  SPOT_SCANNER = 11, SPOT_SET_DESTINATION = 13, SPOT_STARBASE = 14, SPOT_DRIVER_WARP = 15, SPOT_DRIVER = 16, SPOT_ROUTE = 17
};
static inline uint16_t spot_at(uint16_t spot) { return (uint16_t)(DS_PANE_SPOTS + spot * sizeof(RectUA)); }
static inline RectUA *pane_spot(uint16_t spot) { return &NEAR_AT(RectUA, spot_at(spot)); }
static inline void remove_spot(uint16_t spot) {
  pane_spot(spot)->top = SPOT_GONE_TOP;
  pane_spot(spot)->bottom = SPOT_GONE_BOTTOM;
}

/* Small pieces every tile is made of. */
static inline uint16_t game_text(uint16_t number) { return CALL16(string_by_number, number); }
static inline void use_bold(uint16_t dc) { SelectObject(dc, g_font_arial_bold_8pt); }
static inline void use_plain(uint16_t dc) { SelectObject(dc, g_font_arial_8pt); }
static inline void text_at(uint16_t dc, int16_t x, int16_t y, uint16_t number, uint16_t length) {
  TextOut(dc, x, y, ds_far(game_text(number)), (int16_t)length);
}
/* A line in the highlight colour. */
static inline void draw_line(uint16_t dc, int16_t x, int16_t y, int16_t width) {
  uint16_t old = SelectObject(dc, g_brush_btnhighlight);
  fill_box(dc, x, y, width, 1);
  SelectObject(dc, old);
}
static inline void show_button(uint16_t button, int16_t how) { ShowWindow(g_pane_buttons[button], how); }

/* The game's text buffer DS:0x5866, where a value is written before it is drawn. */
enum { NONE_TEXT = 605, OF_TEXT = 733 };
static inline uint16_t load_value(uint16_t number) { return CALL16(load_string_near, number, DS_TEXT_BUFFER); }
static inline uint16_t print_value(uint16_t number, uint16_t value) {
  return (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), game_text(number), value);
}
static inline uint16_t print_long_value(uint16_t number, uint32_t value) {
  return (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), game_text(number), value);
}
/* The near format string with two words. */
static inline uint16_t print_two(uint16_t format, uint16_t first, uint16_t second) {
  push16(second);
  uint16_t length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), format, first);
  drop_words(1);
  return length;
}
static inline void copy_value(uint32_t text) { strcpy(LINN(DS_TEXT_BUFFER), LIN(text)); }

/* An entry of the menu of the things at a place, as popup_menu_choose wants it: the id of the thing and what it is. */
enum { THING_IS_SPACE = 0x10000000, THING_IS_MAP_OBJECT = 0x20000000, THING_IS_TEXT = 0x40000000 /* the id is the number of a game text */ };
#define THING_IS_FLEET 0x80000000u

static inline struct Planet *cursor_planet(void) { return &NEAR_AT(struct Planet, DS_CURSOR_PLANET); }
static inline bool is_alternate_reality(uint16_t player) {
  return CALL16(race_attribute, DS_PLAYERS + player * sizeof(struct Player), RACE_ATTR_PRIMARY_TRAIT) == PRIMARY_TRAIT_ALTERNATE_REALITY;
}

#endif /* STARS_SRC_PANE_H */
