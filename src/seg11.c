/* Decompiled code segment 11 (NE segment 11, selector 0x0058), part 1: the scanner, the star map of the main window: its window
 * procedure, the drawing of the map and of the paths of the selection, the circles of scanner ranges and minefields, the ship counts
 * over the fleets and the zoom. */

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

/* The zoom steps of the scanner (g_zoom_preset): the percentage is the name. */
enum { ZOOM_25 = -4, ZOOM_38, ZOOM_50, ZOOM_75, ZOOM_100, ZOOM_125, ZOOM_150, ZOOM_200, ZOOM_400 };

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

/* g_map_set_mask: whose minefields are drawn. */
enum { MINES_OWN = 1, MINES_FRIENDS = 2, MINES_NEUTRALS = 4, MINES_ENEMIES = 8, MINES_OTHERS = MINES_NEUTRALS | MINES_ENEMIES };

/* The byte of Player.relations of the current player about another one. */
enum { RELATION_NEUTRAL = 0, RELATION_FRIEND = 1 };

/* Fleet.state_flags: the direction of an enemy fleet (two signed bytes plus 127), its warp and whether they are known. */
enum { FLEET_HEADING_BIAS = 127, FLEET_WARP_SHIFT = 16, FLEET_WARP_BITS = 15, FLEET_HEADING_KNOWN = 1 << 20 };

/* Fleet.flags bit 3 once a load is over: the fleet's ships are counted in a label already. */
enum { FLEET_LABELLED = 8 };

/* The low ten bits of Planet.driver_target and route_target: 1 + the planet aimed at, 0 = none. */
enum { AIM_MASK = 0x3FF };

enum {
  RGB_BLACK = 0,
  RGB_RED = 255,
  RGB_DARK_YELLOW = 32639,  /* 0x007f7f */
  RGB_OLIVE = 24672,        /* 0x006060 */
  RGB_YELLOW = 65535,       /* 0x00ffff */
  RGB_BLUE = 16711680,      /* 0xff0000 */
  RGB_MAGENTA = 16711935,   /* 0xff00ff */
  RGB_CYAN = 16776960,      /* 0xffff00 */
  RGB_WHITE = 16777215,     /* 0xffffff */
  ROP_ERASE_UNDER = 2229030 /* 0x00220326, DSna: clear where the source is white */
};

enum { PLANETS_AT_MOST = 999 };

/* DS:0x4bf0, the far pointer to the waypoint list of the selected fleet. */
enum { DS_CURSOR_WAYPOINTS = 19440 };

/* The bits of g_ui_flags_d: a "set destination" button is down. */
enum { DEST_DRIVER_DOWN = 1, DEST_ROUTE_DOWN = 32 };

enum { WM_MDIACTIVATE = 546 };

static inline int16_t zoom_preset(void) { return (int16_t)g_zoom_preset; }
static inline int16_t add16(int16_t a, int16_t b) { return (int16_t)(a + b); }
static inline int16_t subtract16(int16_t a, int16_t b) { return (int16_t)(a - b); }

static inline struct Fleet *fleet_at_far(uint32_t fp) { return FAR_AT(struct Fleet, fp); }
static inline struct MapObject *map_object_at(uint16_t off) { return FAR_REC(struct MapObject, g_map_objects_segment_maybe, off); }
static inline uint16_t map_object_end(void) { return (uint16_t)(g_map_objects + (uint16_t)(g_map_object_count * sizeof(struct MapObject))); }
static inline uint8_t relation_to(uint16_t owner) {
  return NEAR_AT(uint8_t, (uint16_t)(DS_PLAYERS + offsetof(struct Player, relations) + (uint16_t)(g_current_player * sizeof(struct Player)) + owner));
}
static inline uint16_t current_player_record(void) { return (uint16_t)(DS_PLAYERS + (uint16_t)(g_current_player * sizeof(struct Player))); }
static inline int16_t planet_x(uint16_t id) { return (int16_t)planet_position(id); }
static inline int16_t planet_y(uint16_t id) { return (int16_t)(planet_position(id) >> 16); }

/* ---- zoom ---------------------------------------------------------------------------------------------------------------------------------- */

/* map_to_pixels: a length of the map as pixels of the scanner at the current zoom.
 * Tag: 11:0x0a18 FUN_1050_0a18, FAR CDECL (length, signed); AX = the pixels. The products wrap in 16 bits. */
DECOMP(11, 0x0a18, map_to_pixels, FAR_CDECL)
int16_t map_to_pixels(int16_t length)
{
  switch (zoom_preset()) {
    case ZOOM_25: return (int16_t)(length >> 2);
    case ZOOM_38: return (int16_t)((int16_t)(length * 3) >> 3);
    case ZOOM_50: return (int16_t)(length >> 1);
    case ZOOM_75: return (int16_t)((int16_t)(length * 3) >> 2);
    case ZOOM_125: return (int16_t)((int16_t)(length * 5) >> 2);
    case ZOOM_150: return (int16_t)((int16_t)(length * 3) >> 1);
    case ZOOM_200: return (int16_t)(length * 2);
    case ZOOM_400: return (int16_t)(length * 4);
    default: return length;
  }
}

/* pixels_to_map: the reverse of map_to_pixels, rounded towards zero.
 * Tag: 11:0x0ab0 FUN_1050_0ab0, FAR CDECL (pixels, signed); AX = the length of the map. */
DECOMP(11, 0x0ab0, pixels_to_map, FAR_CDECL)
int16_t pixels_to_map(int16_t pixels)
{
  switch (zoom_preset()) {
    case ZOOM_25: return (int16_t)(pixels * 4);
    case ZOOM_38: return (int16_t)((int16_t)(pixels * 8) / 3);
    case ZOOM_50: return (int16_t)(pixels * 2);
    case ZOOM_75: return (int16_t)((int16_t)(pixels * 4) / 3);
    case ZOOM_125: return (int16_t)((int16_t)(pixels * 4) / 5);
    case ZOOM_150: return (int16_t)((int16_t)(pixels * 2) / 3);
    case ZOOM_200: return (int16_t)(pixels >> 1);
    case ZOOM_400: return (int16_t)(pixels >> 2);
    default: return pixels;
  }
}

/* ---- ship counts --------------------------------------------------------------------------------------------------------------------------- */

/* The byte of a hull record (2:0x507c) that says which class filter of the view it belongs to. */
struct HullClassByte {
  uint8_t before[124];
  uint8_t bits;
};
_Static_assert(sizeof(struct HullClassByte) == 125, "the byte at +0x7c");
enum { HULL_CLASS_SHIFT = 2, HULL_CLASS_BITS = 15 };

/* An idle fleet: one of the player's own with no place to go and no task that goes on; one of another player counts while it moves. */
static bool is_idle_or_moving(const struct Fleet *fleet) {
  if (fleet->owner == g_current_player) {
    if (fleet->waypoint_count != 1) return false;
    uint16_t task = (uint16_t)(FLEET_WAYPOINT(fleet->waypoints, 0)->flags & WAYPOINT_TASK_MASK);
    return task != WAYPOINT_TASK_LAY_MINES && task != WAYPOINT_TASK_SCRAP && task != WAYPOINT_TASK_REMOTE_MINING && task != WAYPOINT_TASK_PATROL;
  }
  return ((fleet->state_flags >> FLEET_WARP_SHIFT) & FLEET_WARP_BITS) != 0;
}

/* The ships of the designs the player ticked in the view. */
static int32_t ships_of_ticked_designs(const struct Fleet *fleet) {
  int32_t total = 0;
  uint16_t slot = 0;
  for (uint16_t designs = g_filter_own_designs; designs != 0; designs >>= 1, slot++)
    if ((designs & 1) != 0 && fleet_ships(fleet, slot) > 0) total = add32(total, fleet_ships(fleet, slot));
  return total;
}

/* The ships of another player's fleet whose hull belongs to a ticked class. */
static int32_t ships_of_ticked_classes(uint32_t fleet_at) {
  int32_t total = 0;
  uint16_t wanted = 0;
  for (uint16_t classes = g_filter_enemy_classes; classes != 0; classes >>= 1, wanted++) {
    if ((classes & 1) == 0) continue;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
      if (fleet_ships(fleet_at_far(fleet_at), slot) <= 0) continue;
      uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + (uint16_t)(fleet_at_far(fleet_at)->owner * 4)));
      uint16_t design_off = (uint16_t)(FP_OFF(designs) + (uint16_t)(slot * sizeof(struct ShipDesign)));
      uint32_t hull = CALL(kind4000_400_record, FAR_REC(struct ShipDesign, FP_SEG(designs), design_off)->hull);
      uint8_t bits = FAR_AT(struct HullClassByte, hull)->bits;
      if ((uint16_t)((bits >> HULL_CLASS_SHIFT) & HULL_CLASS_BITS) == wanted) total = add32(total, fleet_ships(fleet_at_far(fleet_at), slot));
    }
  }
  return total;
}

static int32_t filtered_ships(uint32_t fleet_at) {
  const struct Fleet *fleet = fleet_at_far(fleet_at);
  uint16_t flags = g_view_flags;
  if ((flags & VIEW_IDLE_FLEETS_ONLY) != 0 && !is_idle_or_moving(fleet)) return 0;
  bool own = fleet->owner == g_current_player;
  if ((flags & VIEW_DESIGN_FILTER) != 0 && own) return ships_of_ticked_designs(fleet);
  if ((flags & VIEW_ENEMY_CLASS_FILTER) != 0 && !own) return ships_of_ticked_classes(fleet_at);
  int32_t total = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) total = add32(total, fleet_ships(fleet, slot));
  return total;
}

/* count_filtered_ships: how many ships of a fleet pass the filters of the view (idle fleets, ticked designs, ticked enemy classes).
 * Tag: 11:0x3638 FUN_1050_3638, FAR CDECL (fleet: far pointer); DX:AX = the count. Without filter the 16 signed counts are added. */
DECOMP(11, 0x3638, count_filtered_ships, FAR_CDECL)
int32_t count_filtered_ships(uint32_t fleet_at)
{
  enum { FRAME = 18 };
  FRAME_ENTER_REGS(FRAME, 2);
  int32_t total = filtered_ships(fleet_at);
  FRAME_LEAVE();
  return total;
}

/* One digit of a ship count, 4 by 7 pixels: in a player's colour the shape is cut out first and then painted. */
static void draw_count_digit(uint16_t dc, uint16_t sprites, int16_t x, int16_t y, uint16_t digit, uint32_t color) {
  enum { DIGIT_WIDE = 4, DIGIT_HIGH = 7 };
  if (color != RGB_WHITE) {
    BitBlt(dc, x, y, DIGIT_WIDE, DIGIT_HIGH, sprites, (int16_t)(digit * DIGIT_WIDE), 0, ROP_ERASE_UNDER);
    SetTextColor(dc, color);
  }
  BitBlt(dc, x, y, DIGIT_WIDE, DIGIT_HIGH, sprites, (int16_t)(digit * DIGIT_WIDE), 0, SRCPAINT);
  if (color != RGB_WHITE) SetTextColor(dc, RGB_WHITE);
}

/* draw_ship_count: write the number of ships of all fleets at one place (at most 99) next to the place, and mark those fleets as counted.
 * Tag: 11:0x3414 FUN_1050_3414, FAR CDECL (fleet: far pointer, the first of the ring Fleet.next; x, y; dc; sprites: a memory dc);
 * no result. The number has the colour of the owner when the view asks for colours and all ships are one other player's. */
DECOMP(11, 0x3414, draw_ship_count, FAR_CDECL)
void draw_ship_count(uint32_t fleet_at, int16_t x, int16_t y, uint16_t dc, uint16_t sprites)
{
  enum { FRAME = 12, OWNER_NOT_SEEN = -1, OWNERS_MIXED = -2, AT_MOST = 99, ONE_DIGIT = 9, TENS_LEFT = 3, NEXT_DIGIT = 5, ABOVE = 7 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t owner = (g_view_flags & VIEW_OWNER_COLORS) != 0 ? OWNER_NOT_SEEN : OWNERS_MIXED;
  int32_t total = 0;
  uint32_t at = fleet_at;
  do {
    int32_t ships = (int32_t)CALL(count_filtered_ships, ARG32(at));
    struct Fleet *fleet = fleet_at_far(at);
    if (ships > 0) {
      total = add32(total, ships);
      if ((int16_t)fleet->owner != owner && owner != OWNERS_MIXED) owner = owner == OWNER_NOT_SEEN ? (int16_t)fleet->owner : OWNERS_MIXED;
    }
    fleet->flags |= FLEET_LABELLED;
    at = fleet->next;
  } while (at != fleet_at);
  if (total > AT_MOST)
    total = AT_MOST;
  else if (total <= 0) {
    FRAME_LEAVE();
    return;
  }
  uint16_t previous = SelectObject(sprites, g_bitmap_count_digits);
  SetBkColor(dc, RGB_BLACK);
  SetTextColor(dc, RGB_WHITE);
  uint32_t color = owner >= 0 && (int16_t)g_current_player != owner ? g_player_colors[owner] : (uint32_t)RGB_WHITE;
  x = (int16_t)(x - 1);
  y = (int16_t)(y - ABOVE);
  if (total > ONE_DIGIT) {
    x = (int16_t)(x - TENS_LEFT);
    draw_count_digit(dc, sprites, x, y, (uint16_t)idiv16((int16_t)total, 10), color);
    x = (int16_t)(x + NEXT_DIGIT);
    total = imod32(total, 10);
  }
  draw_count_digit(dc, sprites, x, y, (uint16_t)total, color);
  SelectObject(sprites, previous);
  FRAME_LEAVE();
}

/* ---- circles ------------------------------------------------------------------------------------------------------------------------------- */

/* The circles add_scanner_circle collects before it draws them, a record in the frame of the map drawing (the arrays too). A circle inside
 * another one is dropped. */
struct CircleBatch {
  uint16_ua x, y, radius; /* near pointers to arrays of words */
  uint16_ua count, room;
  uint16_ua dc;
  RectUA clip;
  uint16_ua covers_clip; /* one circle holds the whole clip box: the others are not drawn */
  uint16_ua two_pass;    /* paint the background of the hatching first, then merge the circles into it (minefields) */
};
_Static_assert(sizeof(struct CircleBatch) == 24, "24 bytes at 11:0x37ba");

/* One circle drawn at once. */
static void draw_circle_box(const struct CircleBatch *batch, uint16_t box_at) {
  const RectUA *box = &NEAR_AT(RectUA, box_at);
  if (batch->two_pass != 0) {
    SetROP2(batch->dc, R2_MASKPEN);
    uint32_t previous = SetBkColor(batch->dc, RGB_WHITE);
    Ellipse(batch->dc, box->left, box->top, box->right, box->bottom);
    SetBkColor(batch->dc, previous);
    SetROP2(batch->dc, R2_MERGEPEN);
  }
  Ellipse(batch->dc, box->left, box->top, box->right, box->bottom);
}

/* Draw what was collected and empty the batch. */
static void draw_collected_circles(struct CircleBatch *batch) {
  bool merge_after = false;
  uint32_t previous = 0;
  if (batch->two_pass != 0) {
    SetROP2(batch->dc, R2_MASKPEN);
    previous = SetBkColor(batch->dc, RGB_WHITE);
    merge_after = true;
  }
  for (;;) {
    for (int16_t i = 0; i < (int16_t)batch->count; i++) {
      int16_t radius = NEAR_AT(int16_ua, (uint16_t)(batch->radius + i * 2));
      if (radius <= 0) continue;
      int16_t x = NEAR_AT(int16_ua, (uint16_t)(batch->x + i * 2)), y = NEAR_AT(int16_ua, (uint16_t)(batch->y + i * 2));
      Ellipse(batch->dc, subtract16(x, radius), subtract16(y, radius), (int16_t)(x + radius + 1), (int16_t)(y + radius + 1));
    }
    if (batch->two_pass == 0 || !merge_after) break;
    merge_after = false;
    SetBkColor(batch->dc, previous);
    SetROP2(batch->dc, R2_MERGEPEN);
  }
  batch->covers_clip = 0;
  batch->count = 0;
}

/* Are the four corners of the clip box inside the circle? */
static bool holds_clip_box(const struct CircleBatch *batch, int16_t center_x, int16_t center_y, int32_t radius_squared) {
  for (uint16_t corner = 0; corner < 4; corner++) {
    int16_t x = corner < 2 ? batch->clip.left : batch->clip.right;
    int16_t y = (corner & 1) != 0 ? batch->clip.top : batch->clip.bottom;
    int16_t dx = subtract16(x, center_x), dy = subtract16(y, center_y);
    if (dx > radius_squared || dy > radius_squared) return false;
    if (add32(mul32(dx, dx), mul32(dy, dy)) > radius_squared) return false;
  }
  return true;
}

/* Keep a new circle unless one of the batch holds it; forget those it holds. */
static void collect_circle(struct CircleBatch *batch, int16_t center_x, int16_t center_y, int16_t radius) {
  int16_t slot = (int16_t)batch->count;
  for (int16_t i = 0; i < (int16_t)batch->count; i++) {
    int16_ua *old_radius = &NEAR_AT(int16_ua, (uint16_t)(batch->radius + i * 2));
    if (*old_radius <= 0) {
      slot = i;
      continue;
    }
    int16_t x = NEAR_AT(int16_ua, (uint16_t)(batch->x + i * 2)), y = NEAR_AT(int16_ua, (uint16_t)(batch->y + i * 2));
    int16_t dx = subtract16(center_x, x), dy = subtract16(center_y, y);
    int32_t distance_squared = add32(mul32(dx, dx), mul32(dy, dy));
    if (*old_radius < radius) {
      Fp80 reach = fp80_add(crt_sqrt_34_0d68(fp80_from_i32(distance_squared)), fp80_from_i16(*old_radius));
      if (extF80_le(reach, fp80_from_i16(radius))) {
        *old_radius = 0;
        slot = i;
      }
    } else if (*old_radius > radius) {
      Fp80 spare = fp80_sub(fp80_from_i16(*old_radius), crt_sqrt_34_0d68(fp80_from_i32(distance_squared)));
      if (!extF80_lt(spare, fp80_from_i16(radius))) return;
    } else if (x == center_x && y == center_y) {
      return;
    }
  }
  NEAR_AT(int16_ua, (uint16_t)(batch->x + slot * 2)) = center_x;
  NEAR_AT(int16_ua, (uint16_t)(batch->y + slot * 2)) = center_y;
  NEAR_AT(int16_ua, (uint16_t)(batch->radius + slot * 2)) = radius;
  if (batch->count == (uint16_t)slot) batch->count++;
}

/* add_scanner_circle: add the circle in a box to a batch of circles, or with no box draw the batch.
 * Tag: 11:0x37ba FUN_1050_37ba, FAR CDECL (batch: near pointer; box: near pointer to a rectangle, or 0); no result.
 * A full batch draws the new circle at once. A circle holding the whole clip box is drawn at once and ends the batch: later ones are
 * ignored until the batch is drawn. */
DECOMP(11, 0x37ba, add_scanner_circle, FAR_CDECL)
void add_scanner_circle(uint16_t batch_at, uint16_t box_at)
{
  enum { FRAME = 42, OVERLAP_AT = -28 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct CircleBatch *batch = &NEAR_AT(struct CircleBatch, batch_at);
  if (box_at == 0) {
    draw_collected_circles(batch);
  } else if (batch->covers_clip == 0 &&
             IntersectRect(bp_far(OVERLAP_AT), ds_far(box_at), ds_far((uint16_t)(batch_at + offsetof(struct CircleBatch, clip)))) != 0) {
    const RectUA *box = &NEAR_AT(RectUA, box_at);
    int16_t radius = (int16_t)(subtract16(box->right, box->left) >> 1);
    int16_t center_x = add16(box->left, radius), center_y = add16(box->top, radius);
    if (holds_clip_box(batch, center_x, center_y, mul32(radius, radius))) {
      batch->covers_clip = 1;
      batch->count = 0;
      draw_circle_box(batch, box_at);
    } else if (batch->count == batch->room) {
      draw_circle_box(batch, box_at);
    } else {
      collect_circle(batch, center_x, center_y, radius);
    }
  }
  FRAME_LEAVE();
}

/* ---- the paths of the selection ------------------------------------------------------------------------------------------------------------ */

/* The x87 constants of DGROUP the arrow of a moving thing is computed with. */
enum {
  DS_ONE = 7936,                /* 1.0 */
  DS_BARB_REACH_SQUARED = 7944, /* 24.0 */
  DS_QUARTER_PI = 7952,
  DS_TICK_LENGTH = 7960, /* 5.0 */
  DS_HALF_UP = 7968,     /* 0.5 */
  DS_HALF_PI = 7976
};
enum {
  PATHS_FRAME = 264,
  PATHS_PLACE_AT = -14, /* the position of the moving thing */
  PATHS_CLIENT_AT = -22,
  PATHS_FROM_AT = -6,
  PATHS_TO_AT = -10,
  PATHS_MARKS_AT = -208 /* a word per waypoint: 1 the leg is flown both ways, 2 the leg is a repeat of an earlier one */
};
enum { LEG_REPEATED = 1, LEG_REPEAT = 2, SPEED_SQUARED_TIMES = 5, TICKS_EACH_WAY = 5, DOT_RADIUS = 5 };

/* The place and the movement of the thing an arrow is drawn for, in map units. */
struct Motion {
  int16_t dx, dy;
  uint32_t speed; /* the length of the arrow: 5 * warp * warp */
};

/* Where the selected mystery trader or mineral packet is heading; false when it goes nowhere. */
static bool map_object_motion(struct Motion *motion) {
  if (g_selection_mode != KIND_PACKET || g_selected_map_object == SELECTION_NONE) return false;
  const struct MapObject *object = map_object_at((uint16_t)(g_map_objects + (uint16_t)(g_selected_map_object * sizeof(struct MapObject))));
  PointUA *place = &BP_LOCAL(PointUA, PATHS_PLACE_AT);
  *(uint32_ua *)place = object->xy;
  uint16_t speed;
  if (map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_TRADER) {
    motion->dx = (int16_t)(object->trader_target_x - (uint16_t)place->x);
    motion->dy = (int16_t)(object->trader_target_y - (uint16_t)place->y);
    speed = (uint16_t)(object->trader_motion & 15);
  } else if (map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_PACKET && (object->packet_target >> 8 & MAPOBJ_PACKET_WARP_MASK) != 0) {
    uint16_t target = (uint16_t)(object->packet_target & AIM_MASK);
    motion->dx = subtract16(planet_x(target), place->x);
    motion->dy = subtract16(planet_y(target), place->y);
    speed = MAPOBJ_PACKET_WARP((uint8_t)(object->packet_target >> 8));
  } else {
    return false;
  }
  if (motion->dx == 0 && motion->dy == 0) return false;
  motion->speed = (uint32_t)speed * speed * SPEED_SQUARED_TIMES;
  return true;
}

/* The heading of the selected fleet of another player, as the last scan saw it. */
static bool fleet_motion(struct Motion *motion) {
  if (g_selection_mode != KIND_FLEET) return false;
  const struct Fleet *fleet = fleet_at_far(fleet_table_entry(g_selected_fleet));
  *(uint32_ua *)&BP_LOCAL(PointUA, PATHS_PLACE_AT) = fleet->xy;
  uint32_t state = fleet->state_flags;
  uint16_t warp = (uint16_t)((state >> FLEET_WARP_SHIFT) & FLEET_WARP_BITS);
  if ((state & FLEET_HEADING_KNOWN) == 0 || warp == 0) return false;
  motion->dx = (int16_t)((uint16_t)(state & 0xFF) - FLEET_HEADING_BIAS);
  motion->dy = (int16_t)((uint16_t)(state >> 8 & 0xFF) - FLEET_HEADING_BIAS);
  if (motion->dx == 0 && motion->dy == 0) return false;
  motion->speed = (uint16_t)((uint16_t)(warp * warp) * SPEED_SQUARED_TIMES);
  return true;
}

/* Keep drawing out of the status line at the bottom of the scanner. */
static void exclude_status_line(uint16_t dc) {
  RectUA *client = &BP_LOCAL(RectUA, PATHS_CLIENT_AT);
  GetClientRect(g_hwnd_map, bp_far(PATHS_CLIENT_AT));
  ExcludeClipRect(dc, client->left, subtract16(client->bottom, (int16_t)g_panel_header_height_maybe), client->right, client->bottom);
}

/* The x87 value `constant` + `ratio` squared: the square is taken of the ratio and of its copy rounded to a double. */
static Fp80 one_plus_square(Fp80 ratio) {
  Fp80 rounded = fp80_from_f64(fp80_to_f64(ratio));
  return fp80_add(fp80_mul(ratio, rounded), fp80_from_f64(NEAR_AT(double, DS_ONE)));
}

/* Half of the arrow: from the centre to its head, in map units, its length the speed. */
static void arrow_half(const struct Motion *motion, int16_t *end_x, int16_t *end_y) {
  if (motion->dx == 0) {
    *end_x = 0;
    *end_y = motion->dy < 0 ? (int16_t)-(uint16_t)motion->speed : (int16_t)motion->speed;
    return;
  }
  int32_t length_squared = mul32((int32_t)motion->speed, (int32_t)motion->speed);
  Fp80 slope = one_plus_square(fp80_idiv_i16(fp80_from_i16(motion->dy), motion->dx));
  int16_t x = (int16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(fp80_div(fp80_from_i32(length_squared), slope)));
  if (motion->dx < 0) x = (int16_t)-x;
  *end_x = x;
  *end_y = (int16_t)idiv32(mul32(x, motion->dy), motion->dx);
}

/* The half of the stroke across the arrow that marks its speed, at right angles to it. */
static void cross_stroke(const struct Motion *motion, int16_t *across_x, int16_t *across_y) {
  enum { STRAIGHT = 4 };
  if (motion->dy == 0) {
    *across_x = 0;
    *across_y = motion->dx < 0 ? -STRAIGHT : STRAIGHT;
    return;
  }
  Fp80 slope = one_plus_square(fp80_idiv_i16(fp80_from_i16((int16_t)-motion->dx), motion->dy));
  int16_t x = (int16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(fp80_div(fp80_from_f64(NEAR_AT(double, DS_BARB_REACH_SQUARED)), slope)));
  if (x == 0) {
    *across_x = 0;
    *across_y = motion->dy < 0 ? -STRAIGHT : STRAIGHT;
    return;
  }
  if (motion->dx > 0) x = (int16_t)-x;
  *across_x = x;
  *across_y = (int16_t)idiv32(mul32(x, motion->dx), motion->dy);
}

/* The two ends of the arrow head, relative to its point: at 45 and 135 degrees behind the direction of travel. */
static void arrow_head(const struct Motion *motion, POINT16 head[2]) {
  double angle = fp80_to_f64(fp80_sub(crt_atan2_34_0de0(fp80_from_i16((int16_t)-motion->dy), fp80_from_i16((int16_t)-motion->dx)),
                                      fp80_from_f64(NEAR_AT(double, DS_QUARTER_PI))));
  for (uint16_t side = 0; side < 2; side++) {
    Fp80 along = fp80_mul(crt_cos_34_0db0(fp80_from_f64(angle)), fp80_from_f64(NEAR_AT(double, DS_TICK_LENGTH)));
    head[side].x = (int16_t)fp80_to_i32_ftol(fp80_add(along, fp80_from_f64(NEAR_AT(double, DS_HALF_UP))));
    Fp80 up = fp80_mul(crt_sin_34_0daa(fp80_from_f64(angle)), fp80_from_f64(NEAR_AT(double, DS_TICK_LENGTH)));
    head[side].y = (int16_t)fp80_to_i32_ftol(fp80_add(up, fp80_from_f64(NEAR_AT(double, DS_HALF_UP))));
    angle = fp80_to_f64(fp80_add(fp80_from_f64(NEAR_AT(double, DS_HALF_PI)), fp80_from_f64(angle)));
  }
}

/* A line through the moving thing, twice as long as the distance of one year, with a mark for each year: arrow heads ahead, strokes
 * behind. The offsets of the marks are rounded as the original rounds them: -5 behind, +5 for the first head, +2 for the later ones. */
static void draw_motion_arrow(uint16_t dc, const struct Motion *motion) {
  exclude_status_line(dc);
  uint16_t previous_pen = SelectObject(dc, g_pen_blue);
  int16_t previous_mode = SetROP2(dc, R2_XORPEN);
  int16_t end_x, end_y;
  arrow_half(motion, &end_x, &end_y);
  CALL(map_to_window, bp_near(PATHS_PLACE_AT));
  end_x = map_to_pixels(end_x);
  end_y = (int16_t)-map_to_pixels(end_y);
  const PointUA *place = &BP_LOCAL(PointUA, PATHS_PLACE_AT);
  MoveTo(dc, subtract16(place->x, end_x), subtract16(place->y, end_y));
  LineTo(dc, add16(end_x, place->x), add16(end_y, place->y));
  int16_t across_x, across_y;
  cross_stroke(motion, &across_x, &across_y);
  POINT16 head[2];
  arrow_head(motion, head);
  int16_t round = -5;
  for (int16_t year = -TICKS_EACH_WAY; year <= TICKS_EACH_WAY; year++) {
    if (year == 0) {
      round = 5;
      continue;
    }
    int32_t along_x = add32(2 * mul32(end_x, year), round), along_y = add32(2 * mul32(end_y, year), round);
    int16_t x = add16((int16_t)idiv32(along_x, 10), place->x), y = add16((int16_t)idiv32(along_y, 10), place->y);
    if (year > 0) {
      for (round = 0; round < 2; round++) {
        MoveTo(dc, add16(head[round].x, x), subtract16(y, head[round].y));
        LineTo(dc, x, y);
      }
    } else {
      MoveTo(dc, add16(across_x, x), add16(across_y, y));
      LineTo(dc, subtract16(x, across_x), subtract16(y, across_y));
      LineTo(dc, subtract16(x, across_x), (int16_t)(y - across_y - 1));
    }
  }
  SetROP2(dc, previous_mode);
  SelectObject(dc, previous_pen);
}

/* Put the screen position of a planet into the frame word pair at PATHS_FROM_AT. */
static void window_place_of_planet(uint16_t id) {
  *(uint32_ua *)&BP_LOCAL(PointUA, PATHS_FROM_AT) = planet_position(id);
  CALL(map_to_window, bp_near(PATHS_FROM_AT));
}

/* A dotted XOR line from the selected planet to the planet it aims at. */
static void draw_aim_line(uint16_t dc, uint16_t pen, uint16_t target) {
  uint16_t previous_pen = SelectObject(dc, pen);
  int16_t previous_mode = SetROP2(dc, R2_XORPEN);
  exclude_status_line(dc);
  const PointUA *point = &BP_LOCAL(PointUA, PATHS_FROM_AT);
  window_place_of_planet(cursor_planet()->id);
  MoveTo(dc, point->x, point->y);
  window_place_of_planet(target);
  LineTo(dc, point->x, point->y);
  SetROP2(dc, previous_mode);
  SelectObject(dc, previous_pen);
}

/* The mass driver target and the route destination of the selected planet. */
static void draw_planet_aims(uint16_t dc) {
  const struct Planet *planet = cursor_planet();
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 && (planet->driver_target & AIM_MASK) != 0)
    draw_aim_line(dc, g_pen_purple, (uint16_t)((planet->driver_target & AIM_MASK) - 1));
  if ((planet->route_target & AIM_MASK) != 0) draw_aim_line(dc, g_pen_dark_green, (uint16_t)((planet->route_target & AIM_MASK) - 1));
}

static uint32_t waypoint_place(uint16_t n) {
  uint32_t list = NEAR_AT(uint32_ua, DS_CURSOR_WAYPOINTS);
  return *(uint32_ua *)FLEET_WAYPOINT(list, n);
}

/* Number the legs of the selected fleet that are flown more than once. */
static void mark_repeated_legs(void) {
  int16_ua *marks = &BP_LOCAL(int16_ua, PATHS_MARKS_AT);
  int16_t count = (int16_t)g_waypoint_count_maybe;
  memset(marks, 0, (uint16_t)(count * 2));
  uint32_t from = waypoint_place(0);
  for (int16_t i = 1; i < count; i++) {
    uint32_t to = waypoint_place((uint16_t)i);
    if (marks[i] == 0) {
      for (int16_t j = (int16_t)(i + 1); j < count; j++) {
        uint32_t other_from = waypoint_place((uint16_t)(j - 1)), other_to = waypoint_place((uint16_t)j);
        if ((from == other_from && to == other_to) || (to == other_from && from == other_to)) {
          marks[i] = LEG_REPEATED;
          marks[j] = LEG_REPEAT;
        }
      }
    }
    from = to;
  }
}

/* Put the screen position of waypoint n into the frame at `at` (PATHS_FROM_AT or PATHS_TO_AT). */
static const PointUA *window_place_of_waypoint(uint16_t n, int16_t at) {
  *(uint32_ua *)&BP_LOCAL(PointUA, at) = waypoint_place(n);
  CALL(map_to_window, bp_near(at));
  return &BP_LOCAL(PointUA, at);
}

static void exclude_waypoint_dot(uint16_t dc, const PointUA *point) {
  ExcludeClipRect(dc, subtract16(point->x, DOT_RADIUS), subtract16(point->y, DOT_RADIUS), (int16_t)(DOT_RADIUS + point->x + 1),
                  (int16_t)(DOT_RADIUS + point->y + 1));
}

/* The route of the selected fleet: with the paths switch on, a solid line first; then an XOR line, its repeated legs in another pen. */
static void draw_waypoint_path(uint16_t dc, uint16_t show) {
  mark_repeated_legs();
  exclude_status_line(dc);
  if (show != 0 && (g_view_flags & VIEW_FLEET_PATHS) != 0) {
    uint16_t previous_pen = SelectObject(dc, g_pen_blue);
    const PointUA *start = window_place_of_waypoint(0, PATHS_FROM_AT);
    MoveTo(dc, start->x, start->y);
    for (int16_t i = 1; i < (int16_t)g_waypoint_count_maybe; i++) {
      const PointUA *point = window_place_of_waypoint((uint16_t)i, PATHS_TO_AT);
      LineTo(dc, point->x, point->y);
      BP_LOCAL(uint32_ua, PATHS_FROM_AT) = BP_LOCAL(uint32_ua, PATHS_TO_AT);
    }
    SelectObject(dc, previous_pen);
  }
  uint16_t previous_pen = SelectObject(dc, g_pen_green);
  int16_t previous_mode = SetROP2(dc, R2_XORPEN);
  const PointUA *start = window_place_of_waypoint(0, PATHS_FROM_AT);
  exclude_waypoint_dot(dc, start);
  MoveTo(dc, start->x, start->y);
  for (int16_t i = 1; i < (int16_t)g_waypoint_count_maybe; i++) {
    const PointUA *point = window_place_of_waypoint((uint16_t)i, PATHS_TO_AT);
    exclude_waypoint_dot(dc, point);
    int16_t mark = (&BP_LOCAL(int16_ua, PATHS_MARKS_AT))[i];
    if (mark == LEG_REPEAT) {
      MoveTo(dc, point->x, point->y);
    } else {
      if (mark == LEG_REPEATED) SelectObject(dc, (g_view_flags & VIEW_FLEET_PATHS) != 0 ? g_pen_yellow : GetStockObject(WHITE_PEN));
      LineTo(dc, point->x, point->y);
      if ((&BP_LOCAL(int16_ua, PATHS_MARKS_AT))[i] == LEG_REPEATED) SelectObject(dc, g_pen_green);
    }
    BP_LOCAL(uint32_ua, PATHS_FROM_AT) = BP_LOCAL(uint32_ua, PATHS_TO_AT);
  }
  SetROP2(dc, previous_mode);
  SelectObject(dc, previous_pen);
  SelectClipRgn(dc, g_region_huge);
}

/* Is there a path to draw: a fleet, a moving object, or a planet that aims at another. */
static bool has_selection_path(void) {
  if (g_selection_kind_maybe == KIND_FLEET || g_selection_mode == KIND_FLEET || g_selection_mode == KIND_PACKET) return true;
  if (g_selection_kind_maybe != KIND_PLANET) return false;
  const struct Planet *planet = cursor_planet();
  return ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 && (planet->driver_target & AIM_MASK) != 0) || (planet->route_target & AIM_MASK) != 0;
}

/* draw_selection_paths: draw the XOR lines that belong to the selection, on the scanner: the arrow of a moving packet, trader or fleet,
 * the targets of the selected planet, or the waypoints of the selected fleet.
 * Tag: 11:0x3b0c FUN_1050_3b0c, FAR CDECL (dc: 0 to use an own one; show: 1 to draw them, 0 to remove them); no result.
 * Drawn a second time the XOR lines go away, so nothing happens while `show` is what was done last (DS:0x55c). */
DECOMP(11, 0x3b0c, draw_selection_paths, FAR_CDECL)
void draw_selection_paths(uint16_t dc, uint16_t show)
{
  FRAME_ENTER_REGS(PATHS_FRAME, 2);
  if (!has_selection_path() || show == g_selection_paths_drawn || (g_ui_flags_e_maybe & 1) != 0) {
    FRAME_LEAVE();
    return;
  }
  g_selection_paths_drawn = show;
  bool own_dc = false;
  if (dc == 0) {
    dc = GetDC(g_hwnd_map);
    own_dc = true;
  }
  struct Motion motion;
  if (map_object_motion(&motion) || fleet_motion(&motion)) draw_motion_arrow(dc, &motion);
  if (g_selection_kind_maybe == KIND_PLANET) {
    draw_planet_aims(dc);
  } else if (g_selection_kind_maybe == KIND_FLEET && (int16_t)g_waypoint_count_maybe > 1) {
    draw_waypoint_path(dc, show);
  }
  if (own_dc) ReleaseDC(g_hwnd_map, dc);
  FRAME_LEAVE();
}

/* ---- the map ------------------------------------------------------------------------------------------------------------------------------- */

/* The frame of draw_scanner_map: the locals callees see. The circle arrays of the scanner ranges are used again, in other roles, by the
 * minefields. */
enum {
  MAP_FRAME = 3178,
  MAP_BOX_AT = -130,          /* a rectangle */
  MAP_CLIP_AT = -146,         /* the paint rectangle as it came */
  MAP_POINT_AT = -122,        /* a point */
  MAP_SPRITE_FROM_AT = -74,   /* a point: where the picture of a fleet is on the sprite sheet */
  MAP_SPRITE_SIZE_AT = -78,   /* and its size */
  MAP_SCAN_BATCH_AT = -1172,
  MAP_SCAN_X_AT = -1672,
  MAP_SCAN_Y_AT = -2172,
  MAP_SCAN_R_AT = -2672,
  MAP_PEN_RANGE_AT = -2674,   /* the penetrating range a callee gives */
  MAP_MINE_BATCH_AT = -2672,
  MAP_MINE_X_AT = -2172,
  MAP_MINE_Y_AT = -1672,
  MAP_MINE_R_AT = -3174,
  MAP_PARTNER_AT = -2172,     /* a point: the other end of a wormhole */
  MAP_PLANET_FLEETS_AT = -1146 /* a byte per planet: 1 an own fleet is drawn there, 2 another one, 3 both */
};
enum {
  MAP_ROOM_FOR_CIRCLES = 250,
  SPRITE_HALF = 2,
  COUNT_ABOVE = 2 /* the ship count stands this far above the picture of the fleet */
};

/* What the map drawing knows about the part of the map it paints. */
struct MapView {
  uint16_t dc, sprites;
  uint16_t mode;                   /* VIEW_* number */
  int16_t brush_x, brush_y;        /* origin of the pattern brushes */
  int16_t x_min, x_max, y_min, y_max; /* the visible part of the map, y_min and x_min inside */
  int16_t x_offset, y_base;        /* screen x = map_to_pixels(x + x_offset), screen y = map_to_pixels(y_base - y) */
  uint32_t goto_place;             /* the marked place, or a place off the map */
};

static bool in_view(const struct MapView *view, int16_t x, int16_t y) {
  return x >= view->x_min && x < view->x_max && y >= view->y_min && y < view->y_max;
}
static int16_t screen_x(const struct MapView *view, int16_t x) { return map_to_pixels(add16(x, view->x_offset)); }
static int16_t screen_y(const struct MapView *view, int16_t y) { return map_to_pixels(subtract16(view->y_base, y)); }

/* The id of the fleet shown in the lower pane and of the one selected on the map, or SELECTION_NONE. */
static void selected_fleet_ids(uint16_t *shown, uint16_t *selected) {
  *shown = g_selection_kind_maybe == KIND_FLEET ? g_current_fleet_id : (uint16_t)SELECTION_NONE;
  *selected = g_selection_mode == KIND_FLEET ? fleet_at_far(fleet_table_entry(g_selected_fleet))->id : (uint16_t)SELECTION_NONE;
}
/* A fleet is drawn when the filters leave ships of it, or when it is selected. */
static bool is_fleet_drawn(uint32_t fleet_at, uint16_t shown, uint16_t selected) {
  int32_t ships = (int32_t)CALL(count_filtered_ships, ARG32(fleet_at));
  return ships > 0 || fleet_at_far(fleet_at)->id == shown || fleet_at_far(fleet_at)->id == selected;
}

/* The planet records from the first to the last (DS:0xb6, DS:0x4d96 of them). */
static uint16_t planet_table_end(void) { return (uint16_t)(g_planet_table + (uint16_t)(g_planet_count * sizeof(struct Planet))); }
static inline uint32_t planet_table_at(uint16_t off) { return MK_FP(g_planet_table_segment_maybe, off); }

/* Scale a range with the range percentage of the view (the scanner zoom slider). */
static int16_t scaled_range(int16_t range) {
  if ((int16_t)g_zoom_percent >= 100) return range;
  return MulDiv(range, (int16_t)g_zoom_percent, 100);
}

/* Add the circle around (x, y) with `radius` to a batch, as a box in the frame. */
static void add_circle(const struct MapView *view, int16_t batch_at, int16_t x, int16_t y, int16_t radius) {
  RectUA *box = &BP_LOCAL(RectUA, MAP_BOX_AT);
  box->left = screen_x(view, subtract16(x, radius));
  box->top = screen_y(view, add16(y, radius));
  box->right = screen_x(view, add16(x, radius));
  box->bottom = map_to_pixels((int16_t)(radius - y + view->y_base));
  CALL(add_scanner_circle, bp_near(batch_at), bp_near(MAP_BOX_AT));
}

static void draw_batch(int16_t batch_at) { CALL(add_scanner_circle, bp_near(batch_at), 0); }

static void start_batch(int16_t batch_at, int16_t x_at, int16_t y_at, int16_t radius_at, uint16_t dc, const RectUA *clip, uint16_t two_pass) {
  struct CircleBatch *batch = &BP_LOCAL(struct CircleBatch, batch_at);
  batch->x = bp_near(x_at);
  batch->y = bp_near(y_at);
  batch->radius = bp_near(radius_at);
  batch->count = 0;
  batch->room = MAP_ROOM_FOR_CIRCLES;
  batch->dc = dc;
  batch->clip = *clip;
  batch->covers_clip = 0;
  batch->two_pass = two_pass;
}

/* ---- scanner ranges */

enum { FOUND_PLANET_PENETRATION = 1, FOUND_FLEET_PENETRATION = 2 };

/* The ranges of the planet scanners (penetrating: half of the normal range) and the fleet scanners; returns which penetrate. */
static uint16_t add_scan_circles(const struct MapView *view, bool penetrating_pass, uint16_t found) {
  bool planets = !penetrating_pass || (found & FOUND_PLANET_PENETRATION) != 0;
  if (planets) {
    uint16_t end = planet_table_end();
    for (uint16_t at = g_planet_table; end > at; at = (uint16_t)(at + sizeof(struct Planet))) {
      if (FAR_AT(struct Planet, planet_table_at(at))->owner != g_current_player) continue;
      int16_t range = CALLS(planet_scanner_range, ARG32(planet_table_at(at)), bp_near(MAP_PEN_RANGE_AT));
      int16_t penetrating = BP_LOCAL(int16_ua, MAP_PEN_RANGE_AT);
      if (penetrating_pass) {
        if (penetrating <= 0) continue;
        range = (int16_t)(range >> 1);
      } else if (penetrating > 0) {
        found |= FOUND_PLANET_PENETRATION;
      }
      range = scaled_range(range);
      uint16_t id = FAR_AT(struct Planet, planet_table_at(at))->id;
      add_circle(view, MAP_SCAN_BATCH_AT, planet_x(id), planet_y(id), range);
    }
  }
  if (penetrating_pass && (found & FOUND_FLEET_PENETRATION) == 0) return found;
  for (int16_t i = 0; i < (int16_t)g_fleet_count; i++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)i);
    if (fleet_at == 0) break;
    if (fleet_at_far(fleet_at)->owner != g_current_player) continue;
    int16_t range = CALLS(fleet_ratings_slow_maybe, ARG32(fleet_at), bp_near(MAP_PEN_RANGE_AT), 0, 0);
    int16_t penetrating = BP_LOCAL(int16_ua, MAP_PEN_RANGE_AT);
    if (!penetrating_pass) {
      if (penetrating > 0) found |= FOUND_FLEET_PENETRATION;
      if (range <= 0) continue;
      range = scaled_range(range);
    } else {
      if (penetrating <= 0) continue;
      if ((int16_t)g_zoom_percent < 100) BP_LOCAL(int16_ua, MAP_PEN_RANGE_AT) = scaled_range(penetrating);
      range = BP_LOCAL(int16_ua, MAP_PEN_RANGE_AT);
    }
    add_circle(view, MAP_SCAN_BATCH_AT, (int16_t)fleet_at_far(fleet_at)->x, (int16_t)fleet_at_far(fleet_at)->y, range);
  }
  return found;
}

/* The own mineral packets of a race that scans with them (PRT Packet Physics). */
static void add_packet_circles(const struct MapView *view) {
  enum { PRIMARY_TRAIT = 14, PACKET_PHYSICS = 6, ID_KIND_SHIFT = 8 };
  if (CALL16(race_attribute, current_player_record(), PRIMARY_TRAIT) != PACKET_PHYSICS) return;
  uint16_t end = map_object_end();
  for (uint16_t at = g_map_objects; end > at; at = (uint16_t)(at + sizeof(struct MapObject))) {
    const struct MapObject *object = map_object_at(at);
    uint8_t bits = object->owner_kind_bits;
    if (map_object_kind(bits) != MAPOBJ_KIND_PACKET || map_object_owner(bits) != g_current_player) continue;
    uint8_t motion = (uint8_t)(object->packet_target >> ID_KIND_SHIFT);
    if ((motion & MAPOBJ_PACKET_WARP_MASK) == 0) continue;
    uint16_t warp = MAPOBJ_PACKET_WARP(motion);
    int16_t range = scaled_range((int16_t)(warp * warp));
    BP_LOCAL(int16_ua, MAP_PEN_RANGE_AT) = range;
    add_circle(view, MAP_SCAN_BATCH_AT, (int16_t)map_object_at(at)->x, (int16_t)map_object_at(at)->y, range);
  }
}

/* The circles of everything that scans: the normal ranges, then the penetrating ones in their own colour. */
static void draw_scanner_ranges(const struct MapView *view, const RectUA *clip, const RectUA *box, uint16_t *old_brush,
                                uint16_t *old_pen) {
  enum { DEEP_COLOR_BITS = 8 };
  uint16_t dc = view->dc;
  start_batch(MAP_SCAN_BATCH_AT, MAP_SCAN_X_AT, MAP_SCAN_Y_AT, MAP_SCAN_R_AT, dc, box, 0);
  IntersectClipRect(dc, clip->left, clip->top, clip->right, clip->bottom);
  *old_brush = SelectObject(dc, g_brush_dark_red);
  *old_pen = SelectObject(dc, g_pen_dark_red);
  uint16_t found = add_scan_circles(view, false, 0);
  draw_batch(MAP_SCAN_BATCH_AT);
  if (g_brush_scan_range == 0)
    g_brush_scan_range = CALL16(get_color_brush, ARG32((int16_t)g_screen_bits_per_pixel > DEEP_COLOR_BITS ? RGB_OLIVE : RGB_DARK_YELLOW));
  if (g_pen_scan_range == 0)
    g_pen_scan_range = CreatePen(PS_SOLID, 1, (int16_t)g_screen_bits_per_pixel > DEEP_COLOR_BITS ? RGB_OLIVE : RGB_DARK_YELLOW);
  SelectObject(dc, g_brush_scan_range);
  SelectObject(dc, g_pen_scan_range);
  add_scan_circles(view, true, found);
  add_packet_circles(view);
  draw_batch(MAP_SCAN_BATCH_AT);
  SelectObject(dc, g_brush_dark_red);
  SelectObject(dc, g_pen_dark_red);
}

/* Draw the picture of a fleet or trader: fleet_sprite / trader_sprite gave place and size on the sheet, centred on (x, y). */
static void blit_sprite(const struct MapView *view, int16_t x, int16_t y, uint32_t rop) {
  const PointUA *from = &BP_LOCAL(PointUA, MAP_SPRITE_FROM_AT), *size = &BP_LOCAL(PointUA, MAP_SPRITE_SIZE_AT);
  BitBlt(view->dc, subtract16(x, (int16_t)(size->x / SPRITE_HALF)), subtract16(y, (int16_t)(size->y / SPRITE_HALF)), size->x, size->y,
         view->sprites, from->x, from->y, rop);
}

static void find_fleet_sprite(uint32_t fleet_at) {
  CALL(fleet_sprite, ARG32(fleet_at), bp_near(MAP_SPRITE_FROM_AT), bp_near(MAP_SPRITE_SIZE_AT));
}

/* The places of the fleets in deep space (black on white: the map under them shows through). */
static void draw_deep_space_fleets(const struct MapView *view) {
  enum { RING = 11, RING_CENTER = 5, RING_X = 11, RING_Y = 80 };
  uint16_t shown, selected;
  selected_fleet_ids(&shown, &selected);
  SelectObject(view->sprites, g_bitmap_map_sprites);
  SetTextColor(view->dc, RGB_BLACK);
  SetBkColor(view->dc, RGB_WHITE);
  for (int16_t i = 0; i < (int16_t)g_fleet_count; i++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)i);
    if (fleet_at == 0) break;
    if (fleet_at_far(fleet_at)->planet_id != FLEET_IN_DEEP_SPACE || !is_fleet_drawn(fleet_at, shown, selected)) continue;
    PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
    *(uint32_ua *)point = fleet_at_far(fleet_at)->xy;
    if (!in_view(view, point->x, point->y)) continue;
    point->x = screen_x(view, point->x);
    point->y = screen_y(view, point->y);
    if (fleet_at_far(fleet_at)->xy == view->goto_place) {
      SelectObject(view->sprites, g_bitmap_scanner);
      BitBlt(view->dc, subtract16(point->x, RING_CENTER), subtract16(point->y, RING_CENTER), RING, RING, view->sprites, RING_X, RING_Y, SRCAND);
      SelectObject(view->sprites, g_bitmap_map_sprites);
    } else {
      find_fleet_sprite(fleet_at);
      blit_sprite(view, point->x, point->y, SRCAND);
    }
  }
  SelectObject(view->sprites, g_bitmap_scanner);
}

/* ---- minefields */

enum { MINE_OWNER_CLASSES = 3, MINE_OWN = 0, MINE_FRIEND = 1, MINE_OTHER = 2, DOT_SMALLEST = 1, DOT_LARGEST = 3 };

/* The colour of the fields of the player, of friends and of the others. */
static const uint32_t mine_colors[MINE_OWNER_CLASSES] = {RGB_BLUE, RGB_YELLOW, RGB_RED};

/* Is the field drawn in this class of owners, as the view settings say? */
static bool is_field_shown(uint16_t owner, uint16_t owner_class) {
  if (owner_class == MINE_OWN) return owner == g_current_player;
  if (owner == g_current_player) return false;
  if ((relation_to(owner) == RELATION_FRIEND) == (owner_class == MINE_OTHER)) return false;
  if (owner_class != MINE_OTHER || (g_map_set_mask & MINES_OTHERS) == MINES_OTHERS) return true;
  return (g_map_set_mask & (relation_to(owner) == RELATION_NEUTRAL ? MINES_NEUTRALS : MINES_ENEMIES)) != 0;
}

/* The circle of a field, its radius the square root of the number of mines. */
static void add_minefield_circle(const struct MapView *view, const struct MapObject *field) {
  PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
  *(uint32_ua *)point = field->xy;
  int16_t radius = (int16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(fp80_from_i32(field->mine_count)));
  add_circle(view, MAP_MINE_BATCH_AT, point->x, point->y, radius);
}

/* A dot at the centre of a field that is not at a planet, in the colour of its class. */
static void mark_minefield_center(const struct MapView *view, uint16_t owner_class) {
  PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
  RectUA *box = &BP_LOCAL(RectUA, MAP_BOX_AT);
  int16_t planet = 0;
  while (planet < (int16_t)g_planet_count_in_game && !(planet_x((uint16_t)planet) == point->x && planet_y((uint16_t)planet) == point->y))
    planet++;
  if ((int16_t)g_planet_count_in_game != planet) return;
  point->x = screen_x(view, point->x);
  point->y = screen_y(view, point->y);
  int16_t size = map_to_pixels(1);
  if (size < DOT_SMALLEST)
    size = DOT_SMALLEST;
  else if (size > DOT_LARGEST)
    size = DOT_LARGEST;
  SetRect(bp_far(MAP_BOX_AT), subtract16(point->x, size), subtract16(point->y, size), (int16_t)(point->x + size + 1),
          (int16_t)(point->y + size + 1));
  SetBkColor(view->dc, mine_colors[owner_class]);
  ExtTextOut(view->dc, box->left, box->top, ETO_OPAQUE, bp_far(MAP_BOX_AT), 0, 0, 0);
  SetBkColor(view->dc, RGB_BLACK);
}

/* The fields of one mine type and one class of owners: for the standard type twice, the second time the detonating ones in magenta. */
static void draw_mine_type(const struct MapView *view, uint16_t owner_class, uint16_t type) {
  uint16_t passes = type == MINE_STANDARD ? 2 : 1;
  for (uint16_t detonating = 0; detonating < passes; detonating++) {
    SetBrushOrg(view->dc, view->brush_x, view->brush_y);
    SelectObject(view->dc, g_minefield_brushes[type]);
    SetTextColor(view->dc, detonating == 0 ? mine_colors[owner_class] : (uint32_t)RGB_MAGENTA);
    uint16_t end = map_object_end();
    for (uint16_t at = g_map_objects; end > at; at = (uint16_t)(at + sizeof(struct MapObject))) {
      const struct MapObject *object = map_object_at(at);
      if (map_object_kind(object->owner_kind_bits) != MAPOBJ_KIND_MINEFIELD || object->mine_type != type) continue;
      if (!is_field_shown(map_object_owner(object->owner_kind_bits), owner_class) || object->detonating != detonating) continue;
      add_minefield_circle(view, object);
      mark_minefield_center(view, owner_class);
    }
    draw_batch(MAP_MINE_BATCH_AT);
  }
}

/* The selected minefield, in cyan over the others. */
static void draw_selected_minefield(const struct MapView *view) {
  uint16_t at = (uint16_t)(g_map_objects + (uint16_t)(g_selected_map_object * sizeof(struct MapObject)));
  const struct MapObject *field = map_object_at(at);
  if (map_object_kind(field->owner_kind_bits) != MAPOBJ_KIND_MINEFIELD) return;
  SetBrushOrg(view->dc, view->brush_x, view->brush_y);
  SelectObject(view->dc, g_minefield_brushes[field->mine_type]);
  SetTextColor(view->dc, RGB_CYAN);
  add_minefield_circle(view, field);
  draw_batch(MAP_MINE_BATCH_AT);
}

/* The minefields: hatched circles per owner class and mine type, painted through pattern brushes. */
static void draw_minefields(const struct MapView *view, const RectUA *clip, const RectUA *box) {
  static const uint16_t class_bits[MINE_OWNER_CLASSES] = {MINES_OWN, MINES_FRIENDS, MINES_OTHERS};
  uint16_t dc = view->dc;
  start_batch(MAP_MINE_BATCH_AT, MAP_MINE_X_AT, MAP_MINE_Y_AT, MAP_MINE_R_AT, dc, box, 1);
  for (uint16_t type = 0; type <= MINE_SPEED_TRAP; type++) UnrealizeObject(g_minefield_brushes[type]);
  SetBrushOrg(dc, view->brush_x, view->brush_y);
  IntersectClipRect(dc, clip->left, clip->top, clip->right, clip->bottom);
  uint16_t old_brush = SelectObject(dc, g_minefield_brushes[MINE_STANDARD]);
  uint16_t old_pen = SelectObject(dc, GetStockObject(NULL_PEN));
  int16_t old_mode = GetROP2(dc);
  SetBkColor(dc, RGB_BLACK);
  for (uint16_t owner_class = 0; owner_class < MINE_OWNER_CLASSES; owner_class++) {
    if ((g_map_set_mask & class_bits[owner_class]) == 0) continue;
    for (uint16_t type = 0; type <= MINE_SPEED_TRAP; type++) draw_mine_type(view, owner_class, type);
  }
  if (g_selection_mode == KIND_PACKET) draw_selected_minefield(view);
  SetROP2(dc, old_mode);
  SelectObject(dc, old_pen);
  SelectObject(dc, old_brush);
}

/* ---- packets, wormholes and traders */

/* The path through a wormhole the player knows, drawn from the end with the lower id. */
static void draw_wormhole_link(const struct MapView *view, const struct MapObject *hole) {
  uint32_t other = CALL(map_object_by_id, hole->wormhole_partner);
  if (other == 0) return;
  const PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
  MoveTo(view->dc, point->x, point->y);
  PointUA *end = &BP_LOCAL(PointUA, MAP_PARTNER_AT);
  *(uint32_ua *)end = FAR_AT(struct MapObject, other)->xy;
  CALL(map_to_window, bp_near(MAP_PARTNER_AT));
  LineTo(view->dc, end->x, end->y);
  LineTo(view->dc, end->x, (int16_t)(end->y + 1));
}

static void draw_wormhole(const struct MapView *view) {
  enum { SIZE = 9, CENTER = 4, MASK_X = 9, ROW = 92 };
  const PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
  BitBlt(view->dc, subtract16(point->x, CENTER), subtract16(point->y, CENTER), SIZE, SIZE, view->sprites, MASK_X, ROW, SRCAND);
  BitBlt(view->dc, subtract16(point->x, CENTER), subtract16(point->y, CENTER), SIZE, SIZE, view->sprites, 0, ROW, SRCPAINT);
}

static void draw_trader(const struct MapView *view, uint16_t at) {
  uint16_t old_bitmap = SelectObject(view->sprites, g_bitmap_map_sprites);
  uint32_t old_text = SetTextColor(view->dc, RGB_CYAN);
  uint32_t old_back = SetBkColor(view->dc, RGB_BLACK);
  const struct MapObject *trader = map_object_at(at);
  CALL(trader_sprite, (uint16_t)(trader->trader_target_x - trader->x), (uint16_t)(trader->trader_target_y - trader->y),
       bp_near(MAP_SPRITE_FROM_AT), bp_near(MAP_SPRITE_SIZE_AT));
  const PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
  blit_sprite(view, point->x, point->y, SRCPAINT);
  SetTextColor(view->dc, old_text);
  SetBkColor(view->dc, old_back);
  SelectObject(view->sprites, old_bitmap);
}

/* A mineral packet: a small frame, red for another player's; salvage, which does not move, a yellow diamond. */
static void draw_packet(const struct MapView *view, uint16_t at) {
  int16_t radius = zoom_preset() > ZOOM_100 ? (zoom_preset() > ZOOM_150 ? 5 : 3) : 2;
  int16_t size = (int16_t)(radius * 2 + 1);
  const PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
  uint16_t dc = view->dc;
  if ((map_object_at(at)->packet_target >> 8 & MAPOBJ_PACKET_WARP_MASK) == 0) {
    SelectObject(dc, g_pen_yellow);
    MoveTo(dc, point->x, (int16_t)(point->y - radius - 1));
    LineTo(dc, (int16_t)(point->x - radius - 1), point->y);
    LineTo(dc, point->x, (int16_t)(radius + point->y + 1));
    LineTo(dc, (int16_t)(radius + point->x + 1), point->y);
    LineTo(dc, point->x, (int16_t)(point->y - radius - 1));
    SelectObject(dc, g_pen_purple);
    return;
  }
  if (map_object_owner(map_object_at(at)->owner_kind_bits) != g_current_player) SelectObject(dc, g_brush_red);
  fill_box(dc, subtract16(point->x, radius), subtract16(point->y, radius), size, 1);
  fill_box(dc, subtract16(point->x, radius), subtract16(point->y, radius), 1, size);
  fill_box(dc, subtract16(point->x, radius), add16(point->y, radius), size, 1);
  fill_box(dc, add16(point->x, radius), subtract16(point->y, radius), 1, size);
  if (map_object_owner(map_object_at(at)->owner_kind_bits) != g_current_player) SelectObject(dc, g_brush_scanner_green);
}

static void draw_map_objects(const struct MapView *view, const RectUA *clip) {
  uint16_t dc = view->dc;
  IntersectClipRect(dc, clip->left, clip->top, clip->right, clip->bottom);
  uint16_t old_brush = SelectObject(dc, g_brush_scanner_green);
  uint16_t old_pen = SelectObject(dc, g_pen_purple);
  uint16_t end = map_object_end();
  for (uint16_t at = g_map_objects; end > at; at = (uint16_t)(at + sizeof(struct MapObject))) {
    uint8_t kind = map_object_kind(map_object_at(at)->owner_kind_bits);
    if (kind != MAPOBJ_KIND_PACKET && kind != MAPOBJ_KIND_WORMHOLE && kind != MAPOBJ_KIND_TRADER) continue;
    *(uint32_ua *)&BP_LOCAL(PointUA, MAP_POINT_AT) = map_object_at(at)->xy;
    CALL(map_to_window, bp_near(MAP_POINT_AT));
    const struct MapObject *object = map_object_at(at);
    if (kind == MAPOBJ_KIND_WORMHOLE && object->wormhole_partner > object->id_kind &&
        (object->traversed_mask & (uint16_t)(1 << g_current_player)) != 0)
      draw_wormhole_link(view, object);
    if (map_object_kind(map_object_at(at)->owner_kind_bits) == MAPOBJ_KIND_WORMHOLE)
      draw_wormhole(view);
    else if (map_object_kind(map_object_at(at)->owner_kind_bits) == MAPOBJ_KIND_TRADER)
      draw_trader(view, at);
    else
      draw_packet(view, at);
  }
  SelectObject(dc, old_brush);
  SelectObject(dc, old_pen);
}

/* ---- the paths of fleets */

/* Lines along the waypoints of every fleet that is shown and has somewhere to go. */
static void draw_fleet_paths(const struct MapView *view) {
  enum { VERSION_CURRENT = 7 };
  uint16_t shown, selected;
  selected_fleet_ids(&shown, &selected);
  uint16_t old_pen = SelectObject(view->dc, g_pen_blue);
  for (int16_t i = 0; i < (int16_t)g_fleet_count; i++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)i);
    if (fleet_at == 0) break;
    const struct Fleet *fleet = fleet_at_far(fleet_at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0 || fleet->version < VERSION_CURRENT) continue;
    if ((int16_t)fleet->waypoint_count <= 1 || !is_fleet_drawn(fleet_at, shown, selected)) continue;
    for (int16_t n = 0; n < (int16_t)fleet_at_far(fleet_at)->waypoint_count; n++) {
      PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
      *(uint32_ua *)point = *(uint32_ua *)FLEET_WAYPOINT(fleet_at_far(fleet_at)->waypoints, n);
      point->x = screen_x(view, point->x);
      point->y = screen_y(view, point->y);
      if (n == 0)
        MoveTo(view->dc, point->x, point->y);
      else
        LineTo(view->dc, point->x, point->y);
    }
  }
  SelectObject(view->dc, old_pen);
}

/* ---- the planet dots and names */

/* The offset of a name below its planet: more room when the population circles are large. */
static int16_t name_offset(uint16_t mode) {
  enum { LARGE_OFFSET = 11 };
  return zoom_preset() >= ZOOM_200 && mode == VIEW_POPULATION ? LARGE_OFFSET : 0;
}

static void select_name_font(uint16_t dc) {
  switch (zoom_preset()) {
    case ZOOM_75: SelectObject(dc, g_font_arial_6pt); break;
    case ZOOM_100:
    case ZOOM_125:
    case ZOOM_150: SelectObject(dc, g_font_arial_8pt); break;
    case ZOOM_200: SelectObject(dc, g_font_arial_bold_8pt); break;
    case ZOOM_400: SelectObject(dc, g_font_arial_bold_10pt); break;
    default: break;
  }
}

/* The name of a planet under it, in the colour of its owner when the view asks for colours. */
static void draw_planet_name(const struct MapView *view, uint16_t id, int16_t x, int16_t y) {
  enum { BELOW = 5 };
  uint16_t dc = view->dc;
  CALL(table_string_text, id);
  if ((g_view_flags & VIEW_OWNER_COLORS) != 0) {
    uint32_t planet = CALL(planet_by_id, id);
    if (planet != 0 && FAR_AT(struct Planet, planet)->owner != OWNER_NONE) {
      uint16_t owner = FAR_AT(struct Planet, planet)->owner;
      SetTextColor(dc, owner == g_current_player ? (uint32_t)RGB_WHITE : g_player_colors[owner]);
    }
  }
  CALL(draw_text_centred, dc, x, (uint16_t)(y + name_offset(view->mode) + BELOW), DS_TEXT_BUFFER, 0);
  if ((g_view_flags & VIEW_OWNER_COLORS) != 0) SetTextColor(dc, RGB_WHITE);
}

/* The dot of each planet (a ring at the marked place) and the names, which also belong to planets just outside the view. */
static void draw_planet_dots(const struct MapView *view) {
  enum { RING = 11, RING_CENTER = 5, RING_Y = 33, RING_MASK_Y = 69, DOT = 3, DOT_X = 11, DOT_Y = 15, NAME_SIDE = 50, NAME_ABOVE = 20 };
  uint16_t dc = view->dc;
  for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) {
    bool visible = in_view(view, planet_x((uint16_t)id), planet_y((uint16_t)id));
    if (!visible && (g_view_flags & VIEW_PLANET_NAMES) == 0) continue;
    PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
    point->x = screen_x(view, planet_x((uint16_t)id));
    point->y = screen_y(view, planet_y((uint16_t)id));
    if (visible) {
      if (planet_position((uint16_t)id) == view->goto_place && view->mode <= VIEW_MINERAL_CONCENTRATION) {
        BitBlt(dc, subtract16(point->x, RING_CENTER), subtract16(point->y, RING_CENTER), RING, RING, view->sprites, 0, RING_MASK_Y, SRCAND);
        BitBlt(dc, subtract16(point->x, RING_CENTER), subtract16(point->y, RING_CENTER), RING, RING, view->sprites, 0, RING_Y, SRCPAINT);
      } else {
        BitBlt(dc, subtract16(point->x, 1), subtract16(point->y, 1), DOT, DOT, view->sprites, DOT_X, DOT_Y, SRCCOPY);
      }
    }
    if ((g_view_flags & VIEW_PLANET_NAMES) == 0 || zoom_preset() < ZOOM_75) continue;
    if (planet_x((uint16_t)id) >= subtract16(view->x_min, NAME_SIDE) && planet_x((uint16_t)id) < add16(view->x_max, NAME_SIDE) &&
        planet_y((uint16_t)id) >= subtract16(view->y_min, NAME_ABOVE) && planet_y((uint16_t)id) < add16(view->y_max, NAME_ABOVE))
      draw_planet_name(view, (uint16_t)id, point->x, point->y);
  }
}

/* The flag under the planet the selection stands on (the marked place) or above the selected place. */
static void draw_selection_flag(const struct MapView *view) {
  enum { FLAG_LEFT = 5, FLAG_TOP = 11, FLAG_WIDE = 11, FLAG_HIGH = 12, FLAG_MASK_Y = 80, FLAG_Y = 57,
         ARROW_LEFT = 3, ARROW_TOP = 7, ARROW_WIDE = 7, ARROW_HIGH = 8, ARROW_X = 22, ARROW_MASK_Y = 80, ARROW_Y = 49 };
  uint16_t dc = view->dc;
  PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
  int16_t below = name_offset(view->mode);
  if (g_selection_kind_maybe != 0 && g_goto_place_xy_maybe == g_selected_place_xy) {
    *(uint32_ua *)point = g_goto_place_xy_maybe;
    CALL(map_to_window, bp_near(MAP_POINT_AT));
    BitBlt(dc, subtract16(point->x, FLAG_LEFT), (int16_t)(point->y + below + FLAG_TOP), FLAG_WIDE, FLAG_HIGH, view->sprites, 0, FLAG_MASK_Y,
           SRCAND);
    BitBlt(dc, subtract16(point->x, FLAG_LEFT), (int16_t)(point->y + below + FLAG_TOP), FLAG_WIDE, FLAG_HIGH, view->sprites, 0, FLAG_Y,
           SRCPAINT);
  } else if (g_selection_mode != 0) {
    *(uint32_ua *)point = g_selected_place_xy;
    CALL(map_to_window, bp_near(MAP_POINT_AT));
    BitBlt(dc, subtract16(point->x, ARROW_LEFT), (int16_t)(point->y + below + ARROW_TOP), ARROW_WIDE, ARROW_HIGH, view->sprites, ARROW_X,
           ARROW_MASK_Y, SRCAND);
    BitBlt(dc, subtract16(point->x, ARROW_LEFT), (int16_t)(point->y + below + ARROW_TOP), ARROW_WIDE, ARROW_HIGH, view->sprites, ARROW_X,
           ARROW_Y, SRCPAINT);
  }
}

/* ---- the planets */

/* What a planet has in orbit, shown as small crosses at its corners. */
struct Orbitals {
  uint16_t starbase; /* 0 none, 1 a starbase, 2 only an orbital fort */
  bool driver, gate;
};

static struct Orbitals orbitals_of(uint32_t planet_at) {
  enum { ORBITAL_FORT_HULL = 32, NO_GATE = 0xFFFF };
  struct Orbitals orbitals = {0, false, false};
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) == 0 || planet->owner == OWNER_NONE) return orbitals;
  orbitals.starbase = 1;
  uint16_t number = (uint16_t)(planet->starbase & PLANET_STARBASE_DESIGN_MASK);
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SB_DESIGNS + (uint16_t)(planet->owner * 4)));
  uint16_t design_off = (uint16_t)(FP_OFF(designs) + (uint16_t)(number * sizeof(struct ShipDesign)));
  if (FAR_REC(struct ShipDesign, FP_SEG(designs), design_off)->hull == ORBITAL_FORT_HULL) orbitals.starbase = 2;
  orbitals.driver = CALLS(planet_mass_driver_warp, ARG32(planet_at), 0) > 0;
  orbitals.gate = CALL16(starbase_driver_item_maybe, ARG32(planet_at)) != NO_GATE;
  return orbitals;
}

/* A cross of `size` pixels: the square is blackened, then the two bars are painted with the brush. */
static void draw_cross(uint16_t dc, uint16_t brush, int16_t left, int16_t top, int16_t size) {
  uint16_t previous = SelectObject(dc, brush);
  PatBlt(dc, left, top, size, size, BLACKNESS);
  fill_box(dc, (int16_t)(left + 1), top, (int16_t)(size - 2), size);
  fill_box(dc, left, (int16_t)(top + 1), size, (int16_t)(size - 2));
  SelectObject(dc, previous);
}

static uint16_t starbase_brush(uint16_t starbase) { return starbase == 2 ? g_brush_dark_blue : g_brush_yellow; }

/* The place of the marked planet: a ring in the colour of its owner and large crosses for starbase, gate and mass driver. */
static void draw_marked_planet(const struct MapView *view, uint16_t owner, const struct Orbitals *orbitals, int16_t x, int16_t y) {
  enum { RING = 11, RING_CENTER = 5, MASK_Y = 69, FRIEND_Y = 22, OTHER_Y = 11, CROSS = 5 };
  uint16_t dc = view->dc;
  int16_t row = owner == g_current_player ? 0 : relation_to(owner) == RELATION_FRIEND ? FRIEND_Y : OTHER_Y;
  BitBlt(dc, subtract16(x, RING_CENTER), subtract16(y, RING_CENTER), RING, RING, view->sprites, 0, MASK_Y, SRCAND);
  BitBlt(dc, subtract16(x, RING_CENTER), subtract16(y, RING_CENTER), RING, RING, view->sprites, 0, row, SRCPAINT);
  if (orbitals->starbase != 0) draw_cross(dc, starbase_brush(orbitals->starbase), (int16_t)(x + 4), subtract16(y, 6), CROSS);
  if (orbitals->gate) draw_cross(dc, g_brush_dark_green, subtract16(x, 7), subtract16(y, 6), CROSS);
  if (orbitals->driver) draw_cross(dc, g_brush_purple, subtract16(x, 2), subtract16(y, 9), CROSS);
}

/* The dot of an owned planet in the colour of its owner, with small marks for starbase, gate and mass driver. */
static void draw_owned_planet(const struct MapView *view, uint16_t owner, const struct Orbitals *orbitals, int16_t x, int16_t y) {
  enum { DOT = 5, DOT_CENTER = 2, DOT_X = 11, FRIEND_Y = 10, OTHER_Y = 5, MARK = 3, GATE_LEFT = 5 };
  uint16_t dc = view->dc;
  int16_t row = owner == g_current_player ? 0 : relation_to(owner) == RELATION_FRIEND ? FRIEND_Y : OTHER_Y;
  BitBlt(dc, subtract16(x, DOT_CENTER), subtract16(y, DOT_CENTER), DOT, DOT, view->sprites, DOT_X, row, SRCCOPY);
  if (orbitals->starbase != 0) {
    uint16_t previous = SelectObject(dc, starbase_brush(orbitals->starbase));
    fill_box(dc, (int16_t)(x + MARK), subtract16(y, 4), MARK, MARK);
    SelectObject(dc, previous);
  }
  if (orbitals->gate) {
    uint16_t previous = SelectObject(dc, g_brush_dark_green);
    PatBlt(dc, subtract16(x, GATE_LEFT), subtract16(y, 4), MARK, MARK, BLACKNESS);
    fill_box(dc, subtract16(x, 4), subtract16(y, 4), 1, MARK);
    fill_box(dc, subtract16(x, GATE_LEFT), subtract16(y, MARK), MARK, 1);
    SelectObject(dc, previous);
  }
  if (orbitals->driver) {
    uint16_t previous = SelectObject(dc, g_brush_purple);
    PatBlt(dc, subtract16(x, 1), subtract16(y, 6), MARK, MARK, BLACKNESS);
    fill_box(dc, x, subtract16(y, 6), 1, MARK);
    fill_box(dc, subtract16(x, 1), subtract16(y, 5), MARK, 1);
    SelectObject(dc, previous);
  }
}

/* Planet shown as a dot: unowned ones gray (hidden under the ring of the marked place), owned ones by owner. */
static void draw_planet_marker(const struct MapView *view, uint32_t planet_at, uint16_t id, const struct Orbitals *orbitals, int16_t x,
                               int16_t y) {
  enum { DOT = 3, DOT_X = 11, DOT_Y = 18 };
  uint16_t owner = FAR_AT(struct Planet, planet_at)->owner;
  if (owner == OWNER_NONE) {
    if (planet_position(id) != view->goto_place)
      BitBlt(view->dc, subtract16(x, 1), subtract16(y, 1), DOT, DOT, view->sprites, DOT_X, DOT_Y, SRCCOPY);
  } else if (planet_position(id) == view->goto_place) {
    draw_marked_planet(view, owner, orbitals, x, y);
  } else {
    draw_owned_planet(view, owner, orbitals, x, y);
  }
}

/* Where the mineral bars go and how large they are, DS:0x562: [0] normal, [1] zoomed out. */
struct BarLayout {
  int16_t left, up, size, width, step;
};
_Static_assert(sizeof(struct BarLayout) == 10, "10 bytes at 11:0x2828");
enum { DS_MINERAL_BARS = 1378, MINERALS = 3, BAR_HIGHEST = 20 };

/* Height of the bar of a mineral in pixels: the amount on the surface against the scale of the graph, or the concentration. */
static int32_t mineral_bar(uint32_t planet_at, uint16_t mineral, bool concentration) {
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if (concentration) {
    uint16_t share = (uint16_t)(planet->mineral_concentration_maybe[mineral] / 5);
    return share > BAR_HIGHEST ? BAR_HIGHEST : share;
  }
  int16_t scale = (int16_t)g_info_zoom_choice;
  int16_t step = (int16_t)(scale / 20), half_step = (int16_t)(scale / 40);
  int32_t height = idiv32(add32(half_step, (int32_t)planet->surface_cargo[mineral]), step);
  return height > BAR_HIGHEST ? BAR_HIGHEST : height;
}

/* Three bars, ironium, boranium, germanium, above the planet. */
static void draw_mineral_bars(const struct MapView *view, uint32_t planet_at, bool concentration, int16_t x, int16_t y) {
  bool zoomed_out = zoom_preset() < ZOOM_100;
  const struct BarLayout *layout = &NEAR_AT(struct BarLayout, (uint16_t)(DS_MINERAL_BARS + (zoomed_out ? sizeof(struct BarLayout) : 0)));
  uint16_t dc = view->dc;
  int16_t left = subtract16(x, layout->left), base = subtract16(y, layout->up);
  uint16_t old_brush = SelectObject(dc, g_brush_btnface);
  fill_box(dc, subtract16(left, 2), base, layout->size, 1);
  fill_box(dc, subtract16(left, 2), (int16_t)(base - layout->size + 1), 1, layout->size);
  for (uint16_t mineral = 0; mineral < MINERALS; mineral++) {
    int32_t height = mineral_bar(planet_at, mineral, concentration);
    if (zoomed_out) height = idiv32(height, 2);
    if (height > 0) {
      SelectObject(dc, g_mineral_brushes[mineral]);
      fill_box(dc, left, subtract16(base, (int16_t)height), layout->width, (int16_t)height);
    }
    left = add16(left, layout->step);
  }
  SelectObject(dc, old_brush);
}

static uint16_t value_brush(bool bad, bool terraformable) {
  return bad ? g_brush_dark_red : terraformable ? g_brush_dark_yellow : g_brush_dark_green;
}
static uint16_t value_pen(bool bad, bool terraformable) { return bad ? g_pen_dark_red : terraformable ? g_pen_dark_yellow : g_pen_dark_green; }

/* A circle around (x, y) that ends one pixel further right and down than the pen does. */
static void draw_dot_circle(uint16_t dc, int16_t x, int16_t y, int16_t radius) {
  Ellipse(dc, subtract16(x, radius), subtract16(y, radius), (int16_t)(radius + x + 1), (int16_t)(radius + y + 1));
}

/* The flag of the owner above a planet of the value view. */
static void draw_owner_flag(const struct MapView *view, uint32_t planet_at, int16_t x, int16_t y) {
  enum { BOX_LEFT = 1, BOX_UP = 20, BOX_WIDE = 9, BOX_HIGH = 8, POLE_UP = 19, POLE_HIGH = 21, CLOTH_WIDE = 7, CLOTH_HIGH = 6 };
  uint16_t dc = view->dc;
  RectUA *box = &BP_LOCAL(RectUA, MAP_BOX_AT);
  box->left = subtract16(x, BOX_LEFT);
  box->right = (int16_t)(box->left + BOX_WIDE);
  box->top = subtract16(y, BOX_UP);
  box->bottom = (int16_t)(box->top + BOX_HIGH);
  FillRect(dc, bp_far(MAP_BOX_AT), GetStockObject(BLACK_BRUSH));
  uint16_t owner = FAR_AT(struct Planet, planet_at)->owner;
  uint16_t brush = g_brush_blue;
  if (owner != g_current_player)
    brush = relation_to(owner) == RELATION_FRIEND ? g_brush_scanner_yellow
            : relation_to(owner) == RELATION_NEUTRAL ? g_brush_dark_red
                                                     : g_brush_scanner_red;
  SelectObject(dc, brush);
  fill_box(dc, x, subtract16(y, POLE_UP), 1, POLE_HIGH);
  fill_box(dc, x, subtract16(y, POLE_UP), CLOTH_WIDE, CLOTH_HIGH);
}

/* The value view: a circle as large as the value of the planet for the player, green, yellow when it takes terraforming, red when
 * the planet would kill colonists. */
static void draw_value_circle(const struct MapView *view, uint32_t planet_at, int16_t x, int16_t y) {
  enum { PRIMARY_TRAIT = 14, CLAIM_ADJUSTER = 3, GOOD_PER_PIXEL = 11, BAD_PER_PIXEL = -5, LARGEST = 10, RING = 2, SMALL = 3 };
  uint16_t dc = view->dc;
  if (FAR_AT(struct Planet, planet_at)->info_level < 3) return;
  bool terraformable = false;
  int16_t value = CALLS(planet_value, ARG32(planet_at), g_current_player);
  if (value < 0 || CALL16(race_attribute, current_player_record(), PRIMARY_TRAIT) == CLAIM_ADJUSTER) {
    value = CALLS(planet_value_for_player, ARG32(planet_at), g_current_player);
    if (value >= 0 && CALL16(race_attribute, current_player_record(), PRIMARY_TRAIT) != CLAIM_ADJUSTER) terraformable = true;
  }
  bool bad = value < 0;
  uint16_t old_brush = SelectObject(dc, value_brush(bad, terraformable));
  uint16_t old_pen = SelectObject(dc, value_pen(bad, terraformable));
  int16_t radius = (int16_t)(idiv16(value, bad ? BAD_PER_PIXEL : GOOD_PER_PIXEL) + RING);
  if (radius > LARGEST) radius = LARGEST;
  draw_dot_circle(dc, x, y, radius);
  radius = (int16_t)(radius - RING);
  if (radius < SMALL) radius = (int16_t)(radius + 1);
  if (radius < 1) radius = 1;
  SelectObject(dc, bad ? g_brush_scanner_red : terraformable ? g_brush_yellow : g_brush_scanner_green);
  SelectObject(dc, bad ? g_pen_red : terraformable ? g_pen_yellow : g_pen_green);
  draw_dot_circle(dc, x, y, radius);
  if (FAR_AT(struct Planet, planet_at)->owner != OWNER_NONE) draw_owner_flag(view, planet_at, x, y);
  SelectObject(dc, old_pen);
  SelectObject(dc, old_brush);
}

/* The population view: a circle that grows with the colonists, in the colour of the owner. */
static void draw_population_circle(const struct MapView *view, uint32_t planet_at, int16_t x, int16_t y) {
  enum { STEPS = 19, SEEN_POPULATION_BITS = 0xFFF, SEEN_UNIT = 4, OWN = 0, FRIEND = 1, OTHER = 3 };
  /* the colonists (in hundreds) from which the circle grows by one pixel */
  static const int16_t sizes[STEPS] = {25,   50,   100,  200,  400,  800,  1000,  1500,  2250,  3000,
                                       4000, 5000, 6000, 7500, 9000, 11000, 14000, 18000, 25000};
  uint16_t dc = view->dc;
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  uint32_t population = planet->owner == g_current_player
                            ? planet->surface_cargo[CARGO_COLONISTS]
                            : (uint32_t)(planet->population_estimate_maybe & SEEN_POPULATION_BITS) * SEEN_UNIT;
  int16_t radius = 0;
  while (radius < STEPS && sizes[radius] <= (int32_t)population) radius++;
  radius = (int16_t)(radius + 2);
  uint16_t side = planet->owner == g_current_player ? OWN : relation_to(planet->owner) == RELATION_FRIEND ? FRIEND : OTHER;
  uint16_t old_brush = SelectObject(dc, side == OWN ? g_brush_scanner_green : side == OTHER ? g_brush_scanner_red : g_brush_yellow);
  uint16_t old_pen = SelectObject(dc, side == OWN ? g_pen_dark_green : side == OTHER ? g_pen_red : g_pen_dark_yellow);
  if (zoom_preset() < ZOOM_200) radius = (int16_t)((int16_t)(radius + 1) >> 1);
  draw_dot_circle(dc, x, y, radius);
  SelectObject(dc, old_pen);
  SelectObject(dc, old_brush);
}

/* What a planet shows in the current view. */
static void draw_planet(const struct MapView *view, uint32_t planet_at, uint16_t id, const struct Orbitals *orbitals, int16_t x, int16_t y) {
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if (view->mode == VIEW_PLANET_VALUE) {
    draw_value_circle(view, planet_at, x, y);
    return;
  }
  if (view->mode == VIEW_SURFACE_MINERALS || view->mode == VIEW_MINERAL_CONCENTRATION) {
    bool concentration = view->mode == VIEW_MINERAL_CONCENTRATION;
    uint8_t known = planet->info_level;
    if (known >= 4 || (concentration && known >= 3)) draw_mineral_bars(view, planet_at, concentration, x, y);
  } else if (view->mode == VIEW_POPULATION) {
    if (planet->info_level >= 3 && planet->owner != OWNER_NONE) {
      draw_population_circle(view, planet_at, x, y);
      return;
    }
    if (planet->owner != OWNER_NONE) return;
  }
  draw_planet_marker(view, planet_at, id, orbitals, x, y);
}

static void draw_planets(const struct MapView *view) {
  uint32_t at = planet_table_at(g_planet_table);
  for (int16_t i = 0; i < (int16_t)g_planet_count; i++, at = MK_FP(FP_SEG(at), (uint16_t)(FP_OFF(at) + sizeof(struct Planet)))) {
    uint16_t id = FAR_AT(struct Planet, at)->id;
    struct Orbitals orbitals = orbitals_of(at);
    if (!in_view(view, planet_x(id), planet_y(id))) continue;
    PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
    point->x = screen_x(view, planet_x(id));
    point->y = screen_y(view, planet_y(id));
    draw_planet(view, at, id, &orbitals, point->x, point->y);
  }
}

/* ---- the fleets */

enum { PLANET_HAS_OWN = 1, PLANET_HAS_OTHER = 2, PLANET_HAS_BOTH = 3 };

/* The ring of the fleets in orbit: one picture for own, another player's or both; large at the marked place. */
static void draw_orbit_ring(const struct MapView *view, uint16_t look, bool marked) {
  enum { BIG = 19, BIG_CENTER = 9, BIG_X = 29, BIG_MASK_Y = 69, SMALL = 11, SMALL_CENTER = 5, SMALL_X = 16, SMALL_MASK_Y = 69 };
  const PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
  uint16_t dc = view->dc;
  if (marked) {
    BitBlt(dc, subtract16(point->x, BIG_CENTER), subtract16(point->y, BIG_CENTER), BIG, BIG, view->sprites, BIG_X, BIG_MASK_Y, SRCAND);
    BitBlt(dc, subtract16(point->x, BIG_CENTER), subtract16(point->y, BIG_CENTER), BIG, BIG, view->sprites, BIG_X, (int16_t)(look * BIG),
           SRCPAINT);
  } else {
    BitBlt(dc, subtract16(point->x, SMALL_CENTER), subtract16(point->y, SMALL_CENTER), SMALL, SMALL, view->sprites, SMALL_X, SMALL_MASK_Y,
           SRCAND);
    BitBlt(dc, subtract16(point->x, SMALL_CENTER), subtract16(point->y, SMALL_CENTER), SMALL, SMALL, view->sprites, SMALL_X,
           (int16_t)(look * SMALL), SRCPAINT);
  }
}

static bool wants_ship_count(uint32_t fleet_at) {
  return (g_view_flags & VIEW_SHIP_COUNTS) != 0 && (fleet_at_far(fleet_at)->flags & FLEET_LABELLED) == 0;
}
static void count_above(const struct MapView *view, uint32_t fleet_at, int16_t x, int16_t y) {
  CALL(draw_ship_count, ARG32(fleet_at), x, y, view->dc, view->sprites);
}

/* A fleet in orbit: the ring round its planet, once for each side. */
static void draw_orbiting_fleet(const struct MapView *view, uint32_t fleet_at, uint16_t other, bool marked) {
  enum { LOOK_RING = 5, LOOK_BIG_RING = 9 };
  uint16_t planet = fleet_at_far(fleet_at)->planet_id;
  uint8_t *drawn = &BP_LOCAL(uint8_t, (int16_t)(MAP_PLANET_FLEETS_AT + (int16_t)planet));
  if (*drawn == PLANET_HAS_BOTH || (int16_t)((int8_t)*drawn - other - 1) == 0 || view->mode > VIEW_MINERAL_CONCENTRATION) return;
  *drawn = (uint8_t)(*drawn + other + 1);
  draw_orbit_ring(view, (uint16_t)((int8_t)*drawn - 1), marked);
  const PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
  if (wants_ship_count(fleet_at))
    count_above(view, fleet_at, point->x, (int16_t)(point->y - (marked ? LOOK_BIG_RING : LOOK_RING) - COUNT_ABOVE));
}

/* A fleet in deep space: its arrow in the colour of its owner, or a small ring at the marked place. */
static void draw_free_fleet(const struct MapView *view, uint32_t fleet_at, uint16_t other, bool marked) {
  enum { RING = 11, RING_CENTER = 5, RING_X = 11, RING_Y = 36, COUNT_UP = 7 };
  uint16_t dc = view->dc;
  const PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
  if (marked) {
    BitBlt(dc, subtract16(point->x, RING_CENTER), subtract16(point->y, RING_CENTER), RING, RING, view->sprites, RING_X,
           (int16_t)(other * RING + RING_Y), SRCPAINT);
    if (wants_ship_count(fleet_at)) count_above(view, fleet_at, point->x, subtract16(point->y, COUNT_UP));
    return;
  }
  SelectObject(view->sprites, g_bitmap_map_sprites);
  uint32_t color = RGB_BLUE;
  if (other != 0) color = relation_to(fleet_at_far(fleet_at)->owner) == RELATION_FRIEND ? RGB_YELLOW : RGB_RED;
  SetTextColor(dc, color);
  SetBkColor(dc, RGB_BLACK);
  find_fleet_sprite(fleet_at);
  blit_sprite(view, point->x, point->y, SRCPAINT);
  if (wants_ship_count(fleet_at)) {
    int16_t high = BP_LOCAL(PointUA, MAP_SPRITE_SIZE_AT).y;
    count_above(view, fleet_at, point->x, (int16_t)(point->y - high / SPRITE_HALF - COUNT_ABOVE));
  }
  SelectObject(view->sprites, g_bitmap_scanner);
}

/* The fleets over the planets: rings for those in orbit, arrows for those in space, ship counts if asked. */
static void draw_fleets(const struct MapView *view) {
  uint16_t old_brush = SelectObject(view->dc, g_brush_scanner_green);
  uint16_t shown, selected;
  selected_fleet_ids(&shown, &selected);
  for (int16_t i = 0; i < (int16_t)g_fleet_count; i++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)i);
    if (fleet_at == 0) break;
    if (!is_fleet_drawn(fleet_at, shown, selected)) continue;
    uint16_t planet = fleet_at_far(fleet_at)->planet_id;
    uint32_t place = planet == FLEET_IN_DEEP_SPACE ? (uint32_t)fleet_at_far(fleet_at)->xy : planet_position(planet);
    PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
    *(uint32_ua *)point = place;
    if (!in_view(view, point->x, point->y)) continue;
    point->x = screen_x(view, point->x);
    point->y = screen_y(view, point->y);
    uint16_t other = fleet_at_far(fleet_at)->owner != g_current_player;
    bool marked = fleet_at_far(fleet_at)->xy == view->goto_place;
    if (planet != FLEET_IN_DEEP_SPACE)
      draw_orbiting_fleet(view, fleet_at, other, marked);
    else
      draw_free_fleet(view, fleet_at, other, marked);
  }
  SelectObject(view->dc, old_brush);
}

/* ---- the whole map */

/* Designs that are free (deleted) do not stay ticked in the design filter. */
static void untick_free_designs(void) {
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    uint16_t at = (uint16_t)(DS_DEFAULT_SHIP_DESIGNS + (uint16_t)(slot * sizeof(struct ShipDesign)));
    if ((NEAR_AT(struct ShipDesign, at).flags & DESIGN_FLAG_FREE) != 0) g_filter_own_designs &= (uint16_t)~(uint16_t)(1u << slot);
  }
}

/* Before the fleets are counted no fleet has a label. */
static void clear_fleet_labels(void) {
  enum { LINKED_BY_COMMAND_LINE = 4 };
  if ((g_command_line_flags_maybe & LINKED_BY_COMMAND_LINE) == 0) {
    CALL(link_fleets_at_same_place, 0);
    return;
  }
  for (int16_t i = 0; i < (int16_t)g_fleet_count; i++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)i);
    if (fleet_at == 0) break;
    fleet_at_far(fleet_at)->flags &= (uint8_t)~FLEET_LABELLED;
  }
}

/* The margin around the painted part inside which things are still drawn, larger when circles and bars reach far out. */
static int16_t drawing_margin(uint16_t mode) {
  enum { NARROW = 9, WIDE = 20 };
  if (zoom_preset() >= ZOOM_200 && mode == VIEW_POPULATION) return WIDE;
  if (zoom_preset() >= ZOOM_100 && (mode == VIEW_SURFACE_MINERALS || mode == VIEW_MINERAL_CONCENTRATION)) return WIDE;
  return NARROW;
}

/* The selection's XOR lines were painted over: draw them again. As the original, a planet without a starbase is left out, so the line
 * to its route target stays gone. */
static void redraw_selection_paths(uint16_t dc, const RectUA *box) {
  if (g_selection_kind_maybe != KIND_FLEET && g_selection_mode != KIND_FLEET && g_selection_mode != KIND_PACKET &&
      !(g_selection_kind_maybe == KIND_PLANET && (cursor_planet()->flags & PLANET_FLAG_HAS_STARBASE) != 0))
    return;
  IntersectClipRect(dc, box->left, box->top, box->right, box->bottom);
  g_selection_paths_drawn = 0;
  CALL(draw_selection_paths, dc, 1);
  SelectClipRgn(dc, g_region_huge);
}

/* draw_scanner_map: paint a part of the scanner: scanner ranges, minefields, packets and wormholes, fleet paths, planets and their
 * names as the view asks, and the fleets.
 * Tag: 11:0x0b46 FUN_1050_0b46, FAR CDECL (dc; box: near pointer to the rectangle to paint); AX = 0.
 * Small parts are painted into a bitmap first and copied (no flicker). Nothing happens without a game or while the window is hidden. */
DECOMP(11, 0x0b46, draw_scanner_map, FAR_CDECL)
uint16_t draw_scanner_map(uint16_t dc, uint16_t box_at)
{
  enum { BUFFERED_AREA = 48000, BRUSH_STEP = 8, EXTRA_BOTTOM = 14, MAP_EDGE = 4000, UI_A_HIDDEN = 2, SCREEN_PIXEL_ALIGN = 7 };
  FRAME_ENTER_REGS(MAP_FRAME, 2);
  uint16_t mode = (uint16_t)(g_view_flags & VIEW_MODE_MASK);
  if (g_fleet_table == 0 || (g_ui_flags_e_maybe & 1) != 0 || (g_ui_flags_a_maybe & UI_A_HIDDEN) != 0) {
    FRAME_LEAVE();
    return 0;
  }
  uint16_t scroll_x = g_map_scroll_x, scroll_y = g_map_scroll_y;
  int16_t brush_x = (int16_t)(map_to_pixels((int16_t)(MAP_EDGE - scroll_x)) & SCREEN_PIXEL_ALIGN);
  int16_t brush_y = (int16_t)(map_to_pixels((int16_t)(MAP_EDGE - scroll_y)) & SCREEN_PIXEL_ALIGN);
  RectUA *frame_box = &BP_LOCAL(RectUA, MAP_BOX_AT);
  GetClientRect(g_hwnd_map, bp_far(MAP_BOX_AT));
  ExcludeClipRect(dc, 0, subtract16(frame_box->bottom, (int16_t)g_panel_header_height_maybe), frame_box->right, frame_box->bottom);
  RectUA *box = &NEAR_AT(RectUA, box_at);
  int32_t area = (int32_t)subtract16(box->bottom, box->top) * subtract16(box->right, box->left);
  uint16_t buffer = 0, screen = 0, old_buffer_bitmap = 0;
  if (area < BUFFERED_AREA) {
    uint16_t memory = CreateCompatibleDC(dc);
    if (memory != 0) {
      buffer = CreateCompatibleBitmap(dc, (int16_t)(box->right - (box->left & ~SCREEN_PIXEL_ALIGN)),
                                      (int16_t)(box->bottom - (box->top & ~SCREEN_PIXEL_ALIGN)));
      if (buffer == 0) DeleteDC(memory);
    }
    if (buffer != 0) {
      screen = dc;
      dc = memory;
      old_buffer_bitmap = SelectObject(dc, buffer);
      SetWindowOrg(dc, (int16_t)(box->left & ~SCREEN_PIXEL_ALIGN), (int16_t)(box->top & ~SCREEN_PIXEL_ALIGN));
      BP_LOCAL(uint32_ua, MAP_POINT_AT) = 0;
      ClientToScreen(g_hwnd_map, bp_far(MAP_POINT_AT));
      const PointUA *origin = &BP_LOCAL(PointUA, MAP_POINT_AT);
      brush_x = (int16_t)((brush_x - origin->x) & SCREEN_PIXEL_ALIGN);
      brush_y = (int16_t)((brush_y - origin->y) & SCREEN_PIXEL_ALIGN);
    }
  }
  FillRect(dc, ds_far(box_at), GetStockObject(BLACK_BRUSH));
  RectUA *clip = &BP_LOCAL(RectUA, MAP_CLIP_AT);
  *clip = *box;
  int16_t margin = drawing_margin(mode);
  CALL(inflate_rect, box_at, margin, margin);
  box->bottom = add16(box->bottom, EXTRA_BOTTOM);
  int16_t wide = pixels_to_map(subtract16(box->right, box->left)), high = pixels_to_map(subtract16(box->bottom, box->top));
  struct MapView view = {0};
  view.dc = dc;
  view.mode = mode;
  view.x_min = add16(pixels_to_map(box->left), (int16_t)scroll_x);
  view.x_max = add16(view.x_min, wide);
  view.y_max = (int16_t)(-(uint16_t)(pixels_to_map(box->top) - g_universe_max_coord_maybe) - scroll_y);
  view.y_min = subtract16(view.y_max, high);
  view.x_offset = (int16_t)-scroll_x;
  view.y_base = (int16_t)(g_universe_max_coord_maybe - scroll_y);
  untick_free_designs();
  uint16_t sprites = CreateCompatibleDC(dc);
  view.sprites = sprites;
  uint16_t old_sprite_bitmap = SelectObject(sprites, g_bitmap_scanner);
  view.goto_place = g_selection_kind_maybe != 0 ? g_goto_place_xy_maybe : (uint32_t)0xfffefffeu;
  clear_fleet_labels();
  view.brush_x = brush_x;
  view.brush_y = brush_y;
  if ((g_view_flags & VIEW_SCANNER_RANGES) != 0) {
    uint16_t old_brush, old_pen;
    draw_scanner_ranges(&view, clip, box, &old_brush, &old_pen);
    if (mode != VIEW_NO_INFORMATION) draw_deep_space_fleets(&view);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
  }
  if ((g_view_flags & VIEW_MINEFIELDS) != 0) draw_minefields(&view, clip, box);
  if (g_map_object_count != 0 && mode != VIEW_NO_INFORMATION) draw_map_objects(&view, clip);
  if ((g_view_flags & VIEW_FLEET_PATHS) != 0 && mode != VIEW_NO_INFORMATION) draw_fleet_paths(&view);
  SelectClipRgn(dc, g_region_huge);
  GetClientRect(g_hwnd_map, bp_far(MAP_BOX_AT));
  ExcludeClipRect(dc, 0, subtract16(frame_box->bottom, (int16_t)g_panel_header_height_maybe), frame_box->right, frame_box->bottom);
  memset(&BP_LOCAL(uint8_t, MAP_PLANET_FLEETS_AT), 0, PLANETS_AT_MOST);
  select_name_font(dc);
  uint32_t old_text = SetTextColor(dc, RGB_WHITE);
  uint32_t old_back = SetBkColor(dc, RGB_BLACK);
  int16_t old_mode = SetBkMode(dc, TRANSPARENT);
  draw_planet_dots(&view);
  SetBkMode(dc, old_mode);
  SetBkColor(dc, old_back);
  SetTextColor(dc, old_text);
  draw_selection_flag(&view);
  if (g_planet_count != 0 && mode != VIEW_NO_INFORMATION) draw_planets(&view);
  if (g_fleet_count != 0 && mode != VIEW_NO_INFORMATION) draw_fleets(&view);
  CALL(inflate_rect, box_at, (uint16_t)-margin, (uint16_t)-margin);
  box->bottom = subtract16(box->bottom, EXTRA_BOTTOM);
  old_text = SetTextColor(dc, RGB_BLACK);
  old_back = GetBkColor(dc);
  redraw_selection_paths(dc, box);
  SetBkColor(dc, old_back);
  SetTextColor(dc, old_text);
  SelectObject(sprites, old_sprite_bitmap);
  DeleteDC(sprites);
  if (screen != 0) {
    SetWindowOrg(dc, 0, 0);
    BitBlt(screen, box->left, box->top, subtract16(box->right, box->left), subtract16(box->bottom, box->top), dc,
           (int16_t)(box->left & SCREEN_PIXEL_ALIGN), (int16_t)(box->top & SCREEN_PIXEL_ALIGN), SRCCOPY);
    SelectObject(dc, old_buffer_bitmap);
    DeleteObject(buffer);
    DeleteDC(dc);
  }
  FRAME_LEAVE();
  return 0;
}

/* ---- the window ---------------------------------------------------------------------------------------------------------------------------- */

enum {
  WND_FRAME = 534,
  WND_FOUND_AT = -42, /* the NearestHit under the mouse */
  WND_CLIENT_AT = -26,
  WND_POINT_AT = -18, /* the mouse position, later in map units */
  WND_PAINT_AT = -74,
  WND_PLANET_AT = -130, /* a planet record */
  WND_ITEMS_AT = -530 /* the entries of the popup menu, a dword each */
};
enum { MENU_ITEMS = 100, MENU_FLEETS_AT_MOST = 98, MENU_SEPARATOR = -1, MENU_FLEET_FLAG = (int32_t)0x80000000u, MENU_OBJECT_FLAG = 0x20000000 };

static struct NearestHit *hit_record(void) { return &BP_LOCAL(struct NearestHit, WND_FOUND_AT); }
static const PointUA *mouse_point(void) { return &BP_LOCAL(PointUA, WND_POINT_AT); }
static uint32_t menu_item(int16_t n) { return NEAR_AT(uint32_ua, (uint16_t)(bp_near(WND_ITEMS_AT) + n * 4)); }
static void set_menu_item(int16_t n, uint32_t value) { NEAR_AT(uint32_ua, (uint16_t)(bp_near(WND_ITEMS_AT) + n * 4)) = value; }
static void select_hit(uint16_t how) { CALL(select_place, bp_near(WND_FOUND_AT), how); }
static void show_marks(uint16_t show) { CALL(show_selection_marks, 0, show); }

/* The planet record of the planet under the mouse, into the frame; false when the game knows nothing about it. */
static bool load_hit_planet(void) { return CALL16(planet_record_io, hit_record()->planet, bp_near(WND_PLANET_AT)) != 0; }
static bool hit_planet_is_own(void) { return BP_LOCAL(struct Planet, WND_PLANET_AT).owner == g_current_player; }

/* Make the thing under the mouse the selection, if it is the player's: a planet, a fleet, or nothing for a map object. */
static void select_found(void) {
  struct NearestHit *found = hit_record();
  if (found->first_kind == NEAREST_FLEETS && fleet_at_far(fleet_table_entry(found->fleet))->owner != g_current_player) return;
  if (found->first_kind == NEAREST_MAP_OBJECTS) return;
  if (found->first_kind == NEAREST_FLEETS) found->waypoint = 0xFFFF;
  select_hit(1);
  show_marks(0);
  uint16_t id = found->first_kind == NEAREST_PLANETS ? found->planet : fleet_at_far(fleet_table_entry(found->fleet))->id;
  CALL(select_object, found->first_kind, id);
  show_marks(1);
  if (found->first_kind == NEAREST_FLEETS && (found->kinds & NEAREST_PLANETS) != 0) {
    found->first_kind = NEAREST_PLANETS;
    select_hit(1);
  }
}

/* Put the planet, the fleets and the map objects at the place into the popup menu; returns the number of entries. */
static int16_t fill_popup_menu(uint32_t place, int16_t *checked) {
  const struct NearestHit *found = hit_record();
  int16_t count = 0;
  if ((found->kinds & NEAREST_PLANETS) != 0) {
    set_menu_item(0, (uint32_t)(int32_t)(int16_t)found->planet);
    set_menu_item(1, (uint32_t)MENU_SEPARATOR);
    count = 2;
    if (g_selection_kind_maybe == KIND_PLANET && g_selected_object_id_maybe == found->planet) *checked = 0;
  }
  for (int16_t i = 0; i < (int16_t)g_fleet_count && count < MENU_FLEETS_AT_MOST; i++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)i);
    if (fleet_at == 0) break;
    const struct Fleet *fleet = fleet_at_far(fleet_at);
    if (fleet->xy != place) continue;
    if (g_selection_kind_maybe == KIND_FLEET && g_selected_object_id_maybe == fleet->id) *checked = count;
    set_menu_item(count, (uint32_t)(int32_t)(int16_t)fleet->id | (uint32_t)MENU_FLEET_FLAG);
    count++;
  }
  if (count == 2 && (found->kinds & NEAREST_PLANETS) != 0) count = 1;
  bool separated = count == 0;
  uint16_t end = map_object_end();
  for (uint16_t at = g_map_objects; end > at; at = (uint16_t)(at + sizeof(struct MapObject))) {
    const struct MapObject *object = map_object_at(at);
    if (object->xy != place) continue;
    if (!separated) {
      set_menu_item(count++, (uint32_t)MENU_SEPARATOR);
      separated = true;
    }
    set_menu_item(count++, (uint32_t)object->id_kind | MENU_OBJECT_FLAG);
    if (count >= MENU_ITEMS) break;
  }
  return count;
}

/* Put what was chosen from the popup menu into the hit record. */
static void take_menu_choice(uint32_t item) {
  struct NearestHit *found = hit_record();
  uint16_t id = (uint16_t)item;
  if ((item & (uint32_t)MENU_FLEET_FLAG) != 0) {
    found->first_kind = NEAREST_FLEETS;
    int16_t index = 0;
    for (; index < (int16_t)g_fleet_count; index++) {
      uint32_t fleet_at = fleet_table_entry((uint16_t)index);
      if (fleet_at == 0 || fleet_at_far(fleet_at)->id == id) break;
    }
    found->fleet = (uint16_t)index;
  } else if ((item & MENU_OBJECT_FLAG) != 0) {
    found->first_kind = NEAREST_MAP_OBJECTS;
    uint16_t end = map_object_end(), at = g_map_objects;
    while (at < end && map_object_at(at)->id_kind != id) at = (uint16_t)(at + sizeof(struct MapObject));
    found->map_object = (uint16_t)idiv16((int16_t)(at - g_map_objects), (int16_t)sizeof(struct MapObject));
  } else {
    found->first_kind = NEAREST_PLANETS;
  }
}

/* The right button: list everything at the place in a popup menu and select the choice. */
static void popup_objects_at_mouse(uint16_t hwnd) {
  struct NearestHit *found = hit_record();
  int16_t checked = -1;
  BP_LOCAL(uint32_ua, WND_POINT_AT) = found->position;
  int16_t count = fill_popup_menu(BP_LOCAL(uint32_ua, WND_POINT_AT), &checked);
  CALL(map_to_window, bp_near(WND_POINT_AT));
  const PointUA *point = mouse_point();
  int16_t choice = CALLS(popup_menu_choose, hwnd, (uint16_t)point->x, (uint16_t)point->y, (uint16_t)count, bp_near(WND_ITEMS_AT), 0,
                         (uint16_t)checked, 1);
  if (choice < 0) return;
  take_menu_choice(menu_item(choice));
  select_hit(2);
  if (found->first_kind == NEAREST_PLANETS && (!load_hit_planet() || !hit_planet_is_own())) return;
  select_found();
}

/* The left button on the map: add a waypoint while the fleet is being given orders, else drag or select what is there. */
static void left_click(uint16_t keys) {
  struct NearestHit *found = hit_record();
  const PointUA *point = mouse_point();
  if (g_selection_kind_maybe == KIND_FLEET && ((keys & MK_SHIFT) != 0 || (g_view_flags & VIEW_ADDING_WAYPOINTS) != 0)) {
    CALL(add_waypoint_at, (uint16_t)point->x, (uint16_t)point->y, bp_near(WND_FOUND_AT));
    return;
  }
  bool same_place = found->position == g_selected_place_xy;
  select_hit(1);
  if (CALL16(waypoint_under_mouse, (uint16_t)point->x, (uint16_t)point->y, 1) != 0 &&
      CALL16(drag_waypoint, (uint16_t)point->x, (uint16_t)point->y) != 0)
    return;
  if (!same_place || (found->first_kind != NEAREST_FLEETS && found->first_kind != NEAREST_PLANETS)) return;
  if (found->position == g_goto_place_xy_maybe) {
    if (CALL16(cycle_selection_at_place, bp_near(WND_FOUND_AT), 1) == 0) return;
  } else if (found->first_kind == NEAREST_PLANETS) {
    if (!load_hit_planet()) return;
    if (!hit_planet_is_own() ||
        ((found->kinds & NEAREST_FLEETS) != 0 && g_selection_kind_maybe == KIND_PLANET && g_selected_object_id_maybe == found->planet)) {
      if ((found->kinds & NEAREST_FLEETS) == 0) return;
      found->first_kind = NEAREST_FLEETS;
    }
  }
  select_found();
}

/* The next click with a destination button down or a modifier key sets where the planet's mass driver shoots or its ships are routed. */
static void set_aim(bool route) {
  struct Planet *planet = cursor_planet();
  CALL(draw_selection_paths, 0, 0);
  uint16_t found = hit_record()->planet;
  uint16_ua *aim = route ? (uint16_ua *)&planet->route_target : (uint16_ua *)&planet->driver_target;
  if (found == planet->id)
    *aim &= (uint16_t)~AIM_MASK;
  else
    *aim ^= (uint16_t)(((uint16_t)(found + 1) ^ *aim) & AIM_MASK);
  CALL(planet_record_io, 0xFFFF, DS_CURSOR_PLANET);
  g_ui_flags_d_maybe &= (uint8_t)~(route ? DEST_ROUTE_DOWN : DEST_DRIVER_DOWN);
  CALL(draw_selection_paths, 0, 1);
  CALL(draw_pane, 0, PART_VALUES_ONLY | (route ? PART_PRODUCTION : PART_STARBASE));
}

/* A click on the map part of the window: find the nearest thing and act on the button. */
static void map_click(uint16_t hwnd, uint16_t msg, uint16_t keys) {
  enum { CLOSE_PIXELS = 1, NEARBY_KINDS = 15 };
  CALL(window_to_map, bp_near(WND_POINT_AT));
  const PointUA *point = mouse_point();
  uint16_t kinds = (g_ui_flags_d_maybe & (DEST_DRIVER_DOWN | DEST_ROUTE_DOWN)) != 0 ? CLOSE_PIXELS : NEARBY_KINDS;
  CALL(find_nearest_object, (uint16_t)point->x, (uint16_t)point->y, kinds, bp_near(WND_FOUND_AT));
  bool aims_driver = (g_ui_flags_d_maybe & DEST_DRIVER_DOWN) != 0 ||
                     (g_selection_kind_maybe == KIND_PLANET && (keys & MK_SHIFT) != 0 &&
                      CALLS(planet_mass_driver_warp, ARG32(ds_far(DS_CURSOR_PLANET)), 0) > 0);
  if (aims_driver && msg == WM_LBUTTONDOWN) {
    set_aim(false);
    return;
  }
  bool aims_route = (g_ui_flags_d_maybe & DEST_ROUTE_DOWN) != 0 || (g_selection_kind_maybe == KIND_PLANET && (keys & MK_CONTROL) != 0);
  if (aims_route && msg == WM_LBUTTONDOWN) {
    set_aim(true);
    return;
  }
  if (msg == WM_MBUTTONDOWN || (msg == WM_RBUTTONDOWN && (keys & MK_SHIFT) != 0))
    CALL(measure_map_distance, bp_near(WND_FOUND_AT), (uint16_t)point->x, (uint16_t)point->y);
  else if (msg == WM_RBUTTONDOWN)
    popup_objects_at_mouse(hwnd);
  else
    left_click(keys);
}

/* A left click on the status line under the map pops up what the line says about the selected place. */
static void status_line_click(uint16_t hwnd, uint16_t msg) {
  const RectUA *client = &BP_LOCAL(RectUA, WND_CLIENT_AT);
  const PointUA *point = mouse_point();
  if (msg != WM_LBUTTONDOWN) return;
  int16_t half_line = (int16_t)((int16_t)g_panel_header_height_maybe >> 1);
  if ((int16_t)(client->bottom - half_line) <= point->y || (g_selection_allowed_mask & 3) == 0) return;
  if (g_selection_mode == KIND_FLEET) {
    INFO_WORD(INFO_KIND) = INFO_KIND_FLEET;
    INFO_DWORD(INFO_ID) = fleet_table_entry(g_selected_fleet);
  } else {
    INFO_WORD(INFO_KIND) = INFO_KIND_PLACE;
  }
  CALL(show_info_popup, hwnd, (uint16_t)point->x, (uint16_t)point->y);
}

static void mouse_button(uint16_t hwnd, uint16_t msg, uint16_t keys, uint32_t position) {
  SetFocus(g_main_window);
  PointUA *point = &BP_LOCAL(PointUA, WND_POINT_AT);
  *(uint32_ua *)point = position;
  RectUA *client = &BP_LOCAL(RectUA, WND_CLIENT_AT);
  GetClientRect(hwnd, bp_far(WND_CLIENT_AT));
  if (subtract16(client->bottom, (int16_t)g_panel_header_height_maybe) > point->y)
    map_click(hwnd, msg, keys);
  else
    status_line_click(hwnd, msg);
}

/* The cursor shows what a click would do: add a waypoint, drag one, or an arrow outside the map. */
static bool set_map_cursor(uint16_t hwnd) {
  PointUA *point = &BP_LOCAL(PointUA, WND_POINT_AT);
  RectUA *client = &BP_LOCAL(RectUA, WND_CLIENT_AT);
  GetCursorPos(bp_far(WND_POINT_AT));
  ScreenToClient(g_hwnd_map, bp_far(WND_POINT_AT));
  GetClientRect(hwnd, bp_far(WND_CLIENT_AT));
  if (PtInRect(bp_far(WND_CLIENT_AT), BP_LOCAL(uint32_ua, WND_POINT_AT)) == 0) return false;
  client->bottom = subtract16(client->bottom, (int16_t)g_panel_header_height_maybe);
  uint16_t cursor = 0;
  if (PtInRect(bp_far(WND_CLIENT_AT), BP_LOCAL(uint32_ua, WND_POINT_AT)) == 0) {
    cursor = LoadCursor(0, IDC_ARROW_ID);
  } else if (g_selection_kind_maybe == KIND_FLEET &&
             ((GetAsyncKeyState(VK_SHIFT) & 0xFFFE) != 0 || (g_view_flags & VIEW_ADDING_WAYPOINTS) != 0)) {
    cursor = g_cursor_scanner_add;
  } else if (CALL16(waypoint_under_mouse, (uint16_t)point->x, (uint16_t)point->y, 0) != 0) {
    cursor = g_cursor_open_grab;
  } else if ((g_ui_flags_d_maybe & (DEST_DRIVER_DOWN | DEST_ROUTE_DOWN)) != 0 ||
             (g_selection_kind_maybe == KIND_PLANET &&
              (((GetAsyncKeyState(VK_SHIFT) & 0xFFFE) != 0 && CALLS(planet_mass_driver_warp, ARG32(ds_far(DS_CURSOR_PLANET)), 0) > 0) ||
               (GetAsyncKeyState(VK_CONTROL) & 0xFFFE) != 0))) {
    cursor = g_cursor_scanner_add;
  } else {
    cursor = g_cursor_scanner;
  }
  SetCursor(cursor);
  return true;
}

/* 'v': flash a cross over the selected place to find it, twice (XOR draws it away again). */
static void flash_selected_place(void) {
  enum { ARM = 300, FLASH_MS = 150, FLASHES = 2 };
  uint16_t dc = GetDC(g_hwnd_map);
  BP_LOCAL(uint32_ua, WND_POINT_AT) = g_selected_place_xy;
  CALL(map_to_window, bp_near(WND_POINT_AT));
  const PointUA *point = mouse_point();
  int16_t old_mode = SetROP2(dc, R2_XORPEN);
  uint16_t old_pen = SelectObject(dc, g_pen_yellow);
  for (uint16_t flash = 0; flash < FLASHES; flash++) {
    MoveTo(dc, subtract16(point->x, ARM), subtract16(point->y, ARM));
    LineTo(dc, add16(point->x, ARM), add16(point->y, ARM));
    MoveTo(dc, subtract16(point->x, ARM), add16(point->y, ARM));
    LineTo(dc, add16(point->x, ARM), subtract16(point->y, ARM));
    if (flash == 0) {
      uint32_t start = GetTickCount();
      if (GetTickCount() < (uint32_t)(start + FLASH_MS)) {
        do {
          Yield();
        } while (GetTickCount() < (uint32_t)(start + FLASH_MS));
      }
    }
  }
  SelectObject(dc, old_pen);
  SetROP2(dc, old_mode);
  ReleaseDC(g_hwnd_map, dc);
}

/* The characters: 'v' finds the selection, '-' zooms out, any other one zooms in (through the View menu command). */
static void scanner_char(uint16_t character) {
  if (character == 'v' || character == 'V') {
    flash_selected_place();
    return;
  }
  int16_t zoom = zoom_preset();
  if (character == '-') {
    zoom = (int16_t)(zoom - 1);
    if (zoom < ZOOM_25) zoom = ZOOM_25;
  } else {
    zoom = (int16_t)(zoom + 1);
    if (zoom > ZOOM_400) zoom = ZOOM_400;
  }
  if (zoom_preset() != zoom) SendMessage(g_main_window, WM_COMMAND, (uint16_t)(zoom + IDM_VIEW_ZOOM_100), 0);
}

/* The scroll bars: move the view by a line, a page or to the thumb, in steps of 4. */
static void scroll_scanner(uint16_t hwnd, uint16_t msg, uint16_t code, uint16_t thumb) {
  enum { THUMB_STEP = ~3 };
  uint16_t step;
  switch (code) {
    case SB_LINEUP: step = (uint16_t)-g_map_scroll_line; break;
    case SB_LINEDOWN: step = g_map_scroll_line; break;
    case SB_PAGEUP: step = (uint16_t)-g_map_scroll_page; break;
    case SB_PAGEDOWN: step = g_map_scroll_page; break;
    case SB_THUMBPOSITION:
    case SB_THUMBTRACK: step = (uint16_t)((uint16_t)(thumb - (msg == WM_VSCROLL ? g_map_scroll_y : g_map_scroll_x)) & THUMB_STEP); break;
    default: step = 0; break;
  }
  if (step == 0) return;
  if (msg == WM_VSCROLL) {
    uint16_t before = g_map_scroll_y;
    SetScrollPos(hwnd, SB_VERT, (int16_t)(before + step), 1);
    g_map_scroll_y = (uint16_t)GetScrollPos(hwnd, SB_VERT);
    CALL(scroll_map_by, 0, (uint16_t)map_to_pixels((int16_t)(before - g_map_scroll_y)));
  } else {
    uint16_t before = g_map_scroll_x;
    SetScrollPos(hwnd, SB_HORZ, (int16_t)(before + step), 1);
    g_map_scroll_x = (uint16_t)GetScrollPos(hwnd, SB_HORZ);
    CALL(scroll_map_by, (uint16_t)map_to_pixels((int16_t)(before - g_map_scroll_x)), 0);
  }
}

/* WM_PAINT of the scanner: the status line under the map, then the map. */
static void paint_scanner(uint16_t hwnd) {
  uint16_t dc = BeginPaint(hwnd, bp_far(WND_PAINT_AT));
  if (g_fleet_table != 0 && (g_ui_flags_e_maybe & 1) == 0) {
    GetClientRect(hwnd, bp_far(WND_CLIENT_AT));
    uint16_t painted = bp_near((int16_t)(WND_PAINT_AT + offsetof(PAINTSTRUCT16, rcPaint)));
    CALL(draw_map_status_line, dc, painted, 0, 1);
    RectUA *client = &BP_LOCAL(RectUA, WND_CLIENT_AT);
    client->bottom = subtract16(client->bottom, (int16_t)g_panel_header_height_maybe); /* nothing reads it */
    CALL(draw_scanner_map, dc, painted);
  }
  EndPaint(hwnd, bp_far(WND_PAINT_AT));
}

/* SCANNERWNDPROC: the window of the scanner (the star map): painting, the mouse, the keys and the scroll bars.
 * Tag: 11:0x0000 SCANNERWNDPROC, FAR PASCAL (window, message, wParam, lParam); DX:AX = 1 for WM_SETCURSOR, 0 for the messages it
 * handles, else DefWindowProc. WM_SIZE and the arrow case of WM_SETCURSOR also go on to DefWindowProc. */
DECOMP(11, 0x0000, SCANNERWNDPROC, FAR_PASCAL)
uint32_t SCANNERWNDPROC(uint16_t hwnd, uint16_t msg, uint16_t wParam, uint32_t lParam)
{
  enum { FIRST_SCROLL = 1000 };
  FRAME_ENTER_REGS(WND_FRAME, 2);
  uint32_t result = 0;
  bool handled = true;
  switch (msg) {
    case WM_CREATE:
      g_map_scroll_y = FIRST_SCROLL;
      g_map_scroll_x = FIRST_SCROLL;
      break;
    case WM_SIZE:
      CALL(set_map_scroll_range, hwnd);
      PostMessage(g_main_window, WM_COMMAND, (uint16_t)(g_zoom_preset + IDM_VIEW_ZOOM_100), 0);
      handled = false;
      break;
    case WM_PAINT: paint_scanner(hwnd); break;
    case WM_SETCURSOR:
      handled = set_map_cursor(hwnd);
      result = handled ? 1 : 0;
      break;
    case WM_CHAR: scanner_char(wParam); break;
    case WM_HSCROLL:
    case WM_VSCROLL: scroll_scanner(hwnd, msg, wParam, (uint16_t)lParam); break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN: mouse_button(hwnd, msg, wParam, lParam); break;
    case WM_MDIACTIVATE: g_hwnd_zoomable_window_maybe = wParam != 0 ? hwnd : 0; break;
    default: handled = false; break;
  }
  if (!handled) result = DefWindowProc(hwnd, msg, wParam, lParam);
  FRAME_LEAVE();
  return result;
}
