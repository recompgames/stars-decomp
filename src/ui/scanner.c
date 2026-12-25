/* Decompiled code segment 11 (NE segment 11, selector 0x0058): the scanner, the star map of the main window: its window
 * procedure, the drawing of the map and of the paths of the selection, the circles of scanner ranges and minefields, the ship counts
 * over the fleets, the zoom, the status line, scrolling, the selection, adding and dragging waypoints and the find dialog.
 * The rest of the segment: ui/scanner_draw.c (drawing the map and its status line). */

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
#include "src/ui/scanner_shared.h"

enum { WM_MDIACTIVATE = 546 };

/* DS:0x4b7c, the selected place, a NearestHit. */
typedef double __attribute__((aligned(1))) DoubleUA;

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
    if (g_selection_kind == KIND_PLANET && g_selected_object_id == found->planet) *checked = 0;
  }
  for (int16_t i = 0; i < (int16_t)g_fleet_count && count < MENU_FLEETS_AT_MOST; i++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)i);
    if (fleet_at == 0) break;
    const struct Fleet *fleet = fleet_at_far(fleet_at);
    if (fleet->xy != place) continue;
    if (g_selection_kind == KIND_FLEET && g_selected_object_id == fleet->id) *checked = count;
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
  if (g_selection_kind == KIND_FLEET && ((keys & MK_SHIFT) != 0 || (g_view_flags & VIEW_ADDING_WAYPOINTS) != 0)) {
    CALL(add_waypoint_at, (uint16_t)point->x, (uint16_t)point->y, bp_near(WND_FOUND_AT));
    return;
  }
  bool same_place = found->position == g_selected_place_xy;
  select_hit(1);
  if (CALL16(waypoint_under_mouse, (uint16_t)point->x, (uint16_t)point->y, 1) != 0 &&
      CALL16(drag_waypoint, (uint16_t)point->x, (uint16_t)point->y) != 0)
    return;
  if (!same_place || (found->first_kind != NEAREST_FLEETS && found->first_kind != NEAREST_PLANETS)) return;
  if (found->position == g_selected_object_xy) {
    if (CALL16(cycle_selection_at_place, bp_near(WND_FOUND_AT), 1) == 0) return;
  } else if (found->first_kind == NEAREST_PLANETS) {
    if (!load_hit_planet()) return;
    if (!hit_planet_is_own() ||
        ((found->kinds & NEAREST_FLEETS) != 0 && g_selection_kind == KIND_PLANET && g_selected_object_id == found->planet)) {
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
  g_program_flags_d &= (uint8_t)~(route ? FLAG_D_ROUTE_BUTTON : FLAG_D_DRIVER_BUTTON);
  CALL(draw_selection_paths, 0, 1);
  CALL(draw_pane, 0, PART_VALUES_ONLY | (route ? PART_PRODUCTION : PART_STARBASE));
}

/* A click on the map part of the window: find the nearest thing and act on the button. */
static void map_click(uint16_t hwnd, uint16_t msg, uint16_t keys) {
  enum { CLOSE_PIXELS = 1, NEARBY_KINDS = 15 };
  CALL(window_to_map, bp_near(WND_POINT_AT));
  const PointUA *point = mouse_point();
  uint16_t kinds = (g_program_flags_d & (FLAG_D_DRIVER_BUTTON | FLAG_D_ROUTE_BUTTON)) != 0 ? CLOSE_PIXELS : NEARBY_KINDS;
  CALL(find_nearest_object, (uint16_t)point->x, (uint16_t)point->y, kinds, bp_near(WND_FOUND_AT));
  bool aims_driver = (g_program_flags_d & FLAG_D_DRIVER_BUTTON) != 0 ||
                     (g_selection_kind == KIND_PLANET && (keys & MK_SHIFT) != 0 &&
                      CALLS(planet_mass_driver_warp, ARG32(ds_far(DS_CURSOR_PLANET)), 0) > 0);
  if (aims_driver && msg == WM_LBUTTONDOWN) {
    set_aim(false);
    return;
  }
  bool aims_route = (g_program_flags_d & FLAG_D_ROUTE_BUTTON) != 0 || (g_selection_kind == KIND_PLANET && (keys & MK_CONTROL) != 0);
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
  int16_t half_line = (int16_t)((int16_t)g_map_status_height >> 1);
  if ((int16_t)(client->bottom - half_line) <= point->y || (g_selection_allowed_mask & 3) == 0) return;
  if (g_selection_mode == KIND_FLEET) {
    INFO_WORD(INFO_KIND) = INFO_KIND_FLEET;
    INFO_DWORD(INFO_FLEET) = fleet_table_entry(g_selected_fleet);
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
  if (subtract16(client->bottom, (int16_t)g_map_status_height) > point->y)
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
  client->bottom = subtract16(client->bottom, (int16_t)g_map_status_height);
  uint16_t cursor = 0;
  if (PtInRect(bp_far(WND_CLIENT_AT), BP_LOCAL(uint32_ua, WND_POINT_AT)) == 0) {
    cursor = LoadCursor(0, IDC_ARROW_ID);
  } else if (g_selection_kind == KIND_FLEET &&
             ((GetAsyncKeyState(VK_SHIFT) & 0xFFFE) != 0 || (g_view_flags & VIEW_ADDING_WAYPOINTS) != 0)) {
    cursor = g_cursor_scanner_add;
  } else if (CALL16(waypoint_under_mouse, (uint16_t)point->x, (uint16_t)point->y, 0) != 0) {
    cursor = g_cursor_open_grab;
  } else if ((g_program_flags_d & (FLAG_D_DRIVER_BUTTON | FLAG_D_ROUTE_BUTTON)) != 0 ||
             (g_selection_kind == KIND_PLANET &&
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
  if (g_fleet_table != 0 && (g_program_flags_e & FLAG_E_LOADING) == 0) {
    GetClientRect(hwnd, bp_far(WND_CLIENT_AT));
    uint16_t painted = bp_near((int16_t)(WND_PAINT_AT + offsetof(PAINTSTRUCT16, rcPaint)));
    CALL(draw_map_status_line, dc, painted, 0, 1);
    RectUA *client = &BP_LOCAL(RectUA, WND_CLIENT_AT);
    client->bottom = subtract16(client->bottom, (int16_t)g_map_status_height); /* nothing reads it */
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
    case WM_MDIACTIVATE: g_hwnd_active_mdi_child = wParam != 0 ? hwnd : 0; break;
    default: handled = false; break;
  }
  if (!handled) result = DefWindowProc(hwnd, msg, wParam, lParam);
  FRAME_LEAVE();
  return result;
}

/* ---- scrolling ------------------------------------------------------------------------------------------------------------------------------ */

/* The highest scroll position that keeps `shown` map units in view, rounded up to a step. */
static int16_t last_scroll_position(int16_t shown) {
  int16_t last = larger((int16_t)(g_map_extent - shown - MAP_ORIGIN), MAP_ORIGIN);
  return (int16_t)((last + 3) & SCROLL_STEP_MASK);
}

/* set_map_scroll_range: fit the ranges of the scroll bars, the page and the line to the size of the scanner and the zoom.
 * Tag: 11:0x4c62 FUN_1050_4c62, FAR CDECL (window); no result. SetScrollRange can show or hide a bar, and the WM_SIZE of that runs this
 * function again; the outer call then stops, which the flag DS:0x5cc tells it. */
DECOMP(11, 0x4c62, set_map_scroll_range, FAR_CDECL)
void set_map_scroll_range(uint16_t window)
{
  enum { FRAME = 10, CLIENT_AT = -10, PAGE_PART = 3, LINE_PART = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  g_map_scroll_range_pending = 1;
  GetClientRect(window, bp_far(CLIENT_AT));
  const RectUA *client = &BP_LOCAL(RectUA, CLIENT_AT);
  int16_t width = pixels_to_map(client->right);
  int16_t height = pixels_to_map(subtract16(client->bottom, (int16_t)g_map_status_height));
  int16_t last_y = last_scroll_position(height);
  SetScrollRange(window, SB_HORZ, MAP_ORIGIN, last_scroll_position(width), 1);
  if (g_map_scroll_range_pending != 0) {
    SetScrollRange(window, SB_VERT, MAP_ORIGIN, last_y, 1);
    if (g_map_scroll_range_pending != 0) {
      int16_t page = (int16_t)(smaller(width, height) / PAGE_PART & SCROLL_STEP_MASK);
      g_map_scroll_page = (uint16_t)page;
      g_map_scroll_line = (uint16_t)((page / LINE_PART + 2) & SCROLL_STEP_MASK);
      g_map_scroll_range_pending = 0;
    }
  }
  FRAME_LEAVE();
}

enum { SCROLL_FRAME = 26, SCROLL_CLIENT_AT = -10, SCROLL_COLUMN_AT = -18, SCROLL_ROW_AT = -26 };

/* Move the picture and draw the strips that come into view: the row first, then the column beside it. */
static void scroll_picture(uint16_t dc, int16_t dx, int16_t dy) {
  RectUA *client = &BP_LOCAL(RectUA, SCROLL_CLIENT_AT);
  client->bottom = subtract16(client->bottom, (int16_t)g_map_status_height);
  UpdateWindow(g_hwnd_map);
  ScrollWindow(g_hwnd_map, dx, dy, bp_far(SCROLL_CLIENT_AT), bp_far(SCROLL_CLIENT_AT));
  if (dy > 0) {
    SetRect(bp_far(SCROLL_ROW_AT), 0, 0, client->right, dy);
    client->top = add16(client->top, dy);
  } else if (dy < 0) {
    SetRect(bp_far(SCROLL_ROW_AT), 0, add16(client->bottom, dy), client->right, client->bottom);
    client->bottom = add16(client->bottom, dy);
  }
  if (dx > 0) {
    SetRect(bp_far(SCROLL_COLUMN_AT), 0, client->top, dx, client->bottom);
  } else if (dx < 0) {
    BP_LOCAL(RectUA, SCROLL_COLUMN_AT) = *client;
    BP_LOCAL(RectUA, SCROLL_COLUMN_AT).left = add16(client->right, dx);
  }
  if (dx != 0) ValidateRect(g_hwnd_map, bp_far(SCROLL_COLUMN_AT));
  if (dy != 0) ValidateRect(g_hwnd_map, bp_far(SCROLL_ROW_AT));
  if (dx != 0) CALL(draw_scanner_map, dc, bp_near(SCROLL_COLUMN_AT));
  if (dy != 0) CALL(draw_scanner_map, dc, bp_near(SCROLL_ROW_AT));
  UpdateWindow(g_hwnd_map);
}

/* scroll_map_by: move the picture of the star map by some pixels and draw what comes into view.
 * Tag: 11:0x4d26 FUN_1050_4d26, FAR CDECL (dx, dy: signed pixels); no result. More than half the window, or a dialog that may lie over
 * the map, draws the whole map again. */
DECOMP(11, 0x4d26, scroll_map_by, FAR_CDECL)
void scroll_map_by(int16_t dx, int16_t dy)
{
  FRAME_ENTER_REGS(SCROLL_FRAME, 2);
  if ((dx != 0 || dy != 0) && IsWindowVisible(g_hwnd_map) != 0 && (g_program_flags_e & FLAG_E_LOADING) == 0) {
    uint16_t dc = GetDC(g_hwnd_map);
    GetClientRect(g_hwnd_map, bp_far(SCROLL_CLIENT_AT));
    const RectUA *client = &BP_LOCAL(RectUA, SCROLL_CLIENT_AT);
    if (client->right >> 1 < abs16(dx) || client->bottom >> 1 < abs16(dy) || g_production_dialog_running != 0 || g_hwnd_modeless_dialog != 0)
      CALL(draw_scanner_map, dc, bp_near(SCROLL_CLIENT_AT));
    else
      scroll_picture(dc, dx, dy);
    ReleaseDC(g_hwnd_map, dc);
  }
  FRAME_LEAVE();
}

/* scroll_map_to: scroll the star map so that a place comes to the middle of the window, as far as the edges of the map allow.
 * Tag: 11:0x5142 FUN_1050_5142, FAR CDECL (x, y: map units; draw_now: 0 leaves the drawing to WM_PAINT); no result. */
DECOMP(11, 0x5142, scroll_map_to, FAR_CDECL)
void scroll_map_to(int16_t x, int16_t y, uint16_t draw_now)
{
  enum { FRAME = 16, CLIENT_AT = -16 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_hwnd_map != 0) {
    GetClientRect(g_hwnd_map, bp_far(CLIENT_AT));
    const RectUA *client = &BP_LOCAL(RectUA, CLIENT_AT);
    int16_t width = pixels_to_map(client->right);
    int16_t height = pixels_to_map(subtract16(client->bottom, (int16_t)g_map_status_height));
    int16_t old_x = (int16_t)g_map_scroll_x, old_y = (int16_t)g_map_scroll_y, edge = (int16_t)g_map_extent;
    int16_t upper = smaller(add16((int16_t)(height >> 1), y), subtract16(edge, MAP_ORIGIN));
    upper = larger(upper, add16(height, MAP_ORIGIN));
    int16_t new_y = (int16_t)((larger(subtract16(edge, upper), MAP_ORIGIN) + 2) & SCROLL_STEP_MASK);
    int16_t left = larger(subtract16(x, (int16_t)(width >> 1)), MAP_ORIGIN);
    left = larger(smaller(left, (int16_t)(edge - width - MAP_ORIGIN)), MAP_ORIGIN);
    int16_t new_x = (int16_t)((left + 2) & SCROLL_STEP_MASK);
    if (new_x != old_x || new_y != old_y) {
      g_map_scroll_x = (uint16_t)new_x;
      SetScrollPos(g_hwnd_map, SB_HORZ, new_x, 1);
      g_map_scroll_y = (uint16_t)new_y;
      SetScrollPos(g_hwnd_map, SB_VERT, new_y, 1);
      if (draw_now != 0)
        CALL(scroll_map_by, (uint16_t)map_to_pixels(subtract16(old_x, new_x)), (uint16_t)map_to_pixels(subtract16(old_y, new_y)));
      else
        InvalidateRect(g_hwnd_map, 0, 0);
    }
  }
  FRAME_LEAVE();
}

/* How far a coordinate lies outside a range; negative below it. */
static int16_t outside_range(int16_t value, int16_t low, int16_t high) {
  if (low > value) return subtract16(value, low);
  return high < value ? subtract16(value, high) : 0;
}

/* scroll_into_view: scroll the star map just far enough that a place is at least 10 units inside the window.
 * Tag: 11:0x506c FUN_1050_506c, FAR CDECL (place: x and y; draw_now: as for scroll_map_to); AX = 1 when it was in view already, else 0. */
DECOMP(11, 0x506c, scroll_into_view, FAR_CDECL)
uint16_t scroll_into_view(uint32_t place, uint16_t draw_now)
{
  enum { FRAME = 12, VIEW_AT = -12, INSET = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  RectUA *view = &BP_LOCAL(RectUA, VIEW_AT);
  GetClientRect(g_hwnd_map, bp_far(VIEW_AT));
  int16_t width = pixels_to_map(view->right);
  int16_t height = pixels_to_map(subtract16(view->bottom, (int16_t)g_map_status_height));
  int16_t left = (int16_t)g_map_scroll_x, bottom = (int16_t)(g_map_extent - g_map_scroll_y);
  view->left = add16(left, INSET);
  view->right = (int16_t)(left + width - 2 * INSET);
  view->bottom = subtract16(bottom, INSET);
  view->top = (int16_t)(view->bottom - height + 2 * INSET);
  uint16_t visible = PtInRect(bp_far(VIEW_AT), place) != 0;
  if (!visible) {
    int16_t middle_x = (int16_t)((width >> 1) + left);
    int16_t middle_y = (int16_t)(g_map_extent - (height >> 1) - g_map_scroll_y);
    middle_x = add16(middle_x, outside_range((int16_t)place, view->left, view->right));
    middle_y = add16(middle_y, outside_range((int16_t)(place >> 16), view->top, view->bottom));
    CALL(scroll_map_to, (uint16_t)middle_x, (uint16_t)middle_y, draw_now);
  }
  FRAME_LEAVE();
  return visible;
}

/* ---- the selection -------------------------------------------------------------------------------------------------------------------------- */

enum { SELECT_FRAME = 20, SELECT_FIELD_AT = -12 };

/* The window rectangle around the selected minefield, into the frame; false when no minefield is selected. */
static bool selected_minefield_box(void) {
  if (g_selection_mode != NEAREST_MAP_OBJECTS || map_object_kind(selected_map_object()->owner_kind_bits) != MAPOBJ_KIND_MINEFIELD) return false;
  const struct MapObject *field = selected_map_object();
  Fp80 radius_up = fp80_add(crt_sqrt_34_0d68(fp80_from_i32(field->mine_count)), fp80_from_f64(NEAR_AT(double, DS_ONE)));
  uint16_t radius = (uint16_t)fp80_to_i32_ftol(radius_up);
  RectUA *box = &BP_LOCAL(RectUA, SELECT_FIELD_AT);
  *box = (RectUA){(int16_t)(field->x - radius), (int16_t)(field->y + radius), (int16_t)(field->x + radius), (int16_t)(field->y - radius)};
  map_to_window(bp_near(SELECT_FIELD_AT));
  map_to_window(bp_near(SELECT_FIELD_AT + (int16_t)offsetof(RECT16, right)));
  InflateRect(bp_far(SELECT_FIELD_AT), 1, 1);
  return true;
}
static void redraw_minefield_box(void) {
  uint16_t dc = GetDC(g_hwnd_map);
  CALL(draw_scanner_map, dc, bp_near(SELECT_FIELD_AT));
  ReleaseDC(g_hwnd_map, dc);
}

/* Show the information about the selected place again. */
static void refresh_info_panel(void) {
  InvalidateRect(g_hwnd_info_panel, 0, 1);
  CALL(update_info_header, g_hwnd_info_panel);
}

/* select_place: make a place the selected place: its marks on the map, the status line, the information panel and, when it is another
 * waypoint of the selected fleet, the waypoint list.
 * Tag: 11:0x62f2 FUN_1050_62f2, FAR CDECL (place: near pointer to a NearestHit; how: 0 looks up what is there first, 1 prefers a planet at
 * the place, 2 takes the thing as it is); no result. A selected minefield is drawn again before and after, as its hatching changes. */
DECOMP(11, 0x62f2, select_place, FAR_CDECL)
void select_place(uint16_t place_at, uint16_t how)
{
  enum { LOOK_UP = 0, AS_IT_IS = 2, WAYPOINT_PARTS = PART_WAYPOINTS | PART_TASK | 2, OBJECT_PARTS = PART_VALUES_ONLY | 2, SCANNER_CHANGED = 3
         };
  FRAME_ENTER_REGS(SELECT_FRAME, 2);
  struct NearestHit *place = &NEAR_AT(struct NearestHit, place_at);
  if (how == LOOK_UP) CALL(find_nearest_object, ARG32(place->position), place->first_kind, place_at);
  if (memcmp(place, selected_place(), sizeof *place) != 0) {
    bool other_waypoint = place->waypoint != SELECTION_NONE && place->waypoint != g_selected_waypoint_index;
    bool was_minefield = selected_minefield_box();
    CALL(show_selection_marks, 0, SELECTION_NONE);
    *selected_place() = *place;
    if ((g_selection_allowed_mask & NEAREST_PLANETS) != 0 && how != AS_IT_IS) g_selection_mode = NEAREST_PLANETS;
    if (other_waypoint) {
      g_selected_waypoint_index = place->waypoint;
      CALL(fill_waypoint_list);
      CALL(select_waypoint_line, place->waypoint);
      CALL(fill_task_combos, 0);
      CALL(draw_pane, 0, WAYPOINT_PARTS);
    }
    CALL(show_selection_marks, 0, 1);
    if (other_waypoint) CALL(scroll_into_view, ARG32(place->position), 1);
    CALL(draw_map_status_line, 0, 0, 0, 0);
    refresh_info_panel();
    if (was_minefield) redraw_minefield_box();
    if (selected_minefield_box()) redraw_minefield_box();
    if (g_current_planet_id != PLANET_NONE) CALL(draw_pane, 0, OBJECT_PARTS);
    CALL(report_changed, SCANNER_CHANGED, 0);
    if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0 && g_current_player == 0) CALL(next_tutorial_step);
  }
  FRAME_LEAVE();
}

/* Is the fleet at the place, and the player's own if only those count? */
static bool is_fleet_at(const struct Fleet *fleet, uint32_t place, bool own_only) {
  return fleet->xy == place && (!own_only || fleet->owner == g_current_player);
}

/* The next fleet at the place of the selected object, after the selected one (from the start when that is no fleet). */
static int16_t next_fleet_at_place(bool own_only, bool *passed_selected) {
  bool passed = g_selection_kind != KIND_FLEET;
  int16_t n = 0;
  for (; n < (int16_t)g_fleet_count; n++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)n);
    if (fleet_at == 0) break;
    const struct Fleet *fleet = fleet_at_far(fleet_at);
    if (!passed) passed = fleet->id == g_selected_object_id;
    else if (is_fleet_at(fleet, g_selected_object_xy, own_only)) break;
  }
  *passed_selected = passed;
  return n;
}

/* cycle_selection_at_place: a click on the selected object: find the next thing at that place, the fleets one after the other, then the
 * player's planet, then the first fleet again.
 * Tag: 11:0x65c8 FUN_1050_65c8, FAR CDECL (hit: near pointer to the NearestHit of the click, whose kind and index are set; own_only: 1 for
 * the player's fleets only); AX = 0 when there is nothing else. */
DECOMP(11, 0x65c8, cycle_selection_at_place, FAR_CDECL)
uint16_t cycle_selection_at_place(uint16_t hit_at, uint16_t own_only)
{
  struct NearestHit *hit = &NEAR_AT(struct NearestHit, hit_at);
  int16_t count = (int16_t)g_fleet_count;
  bool passed_selected;
  int16_t n = next_fleet_at_place(own_only != 0, &passed_selected);
  if (!passed_selected) return 0;
  if (n >= count) {
    if ((g_selection_kinds & NEAREST_PLANETS) != 0 && g_current_planet_owner == g_current_player) {
      hit->first_kind = NEAREST_PLANETS;
      hit->planet = g_current_planet_id;
      return 1;
    }
    uint32_t fleet_at = 0;
    for (n = 0; n < count; n++) {
      fleet_at = fleet_table_entry((uint16_t)n);
      if (fleet_at == 0 || is_fleet_at(fleet_at_far(fleet_at), hit->position, own_only != 0)) break;
    }
    if (n >= count || fleet_at_far(fleet_at)->id == g_selected_object_id) return 0;
  }
  hit->fleet = (uint16_t)n;
  hit->first_kind = NEAREST_FLEETS;
  return 1;
}

/* ---- waypoints ------------------------------------------------------------------------------------------------------------------------------ */

static uint32_t waypoint_at(uint16_t n) {
  uint32_t list = NEAR_AT(uint32_ua, DS_CURSOR_WAYPOINTS);
  return MK_FP(FP_SEG(list), (uint16_t)(FP_OFF(list) + sizeof(struct ListHeader) + n * sizeof(struct Waypoint)));
}
static struct Waypoint *waypoint_far(uint32_t at) { return FAR_AT(struct Waypoint, at); }
static uint32_ua *waypoint_xy(uint32_t at) { return FAR_AT(uint32_ua, at); }
static bool has_later_waypoint(void) { return (int16_t)(g_waypoint_count - 1) > (int16_t)g_selected_waypoint_index; }
static void set_waypoint_warp(uint32_t at, uint16_t warp) {
  struct Waypoint *waypoint = waypoint_far(at);
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_WARP_MASK) | ((uint16_t)(warp << WAYPOINT_WARP_SHIFT) & WAYPOINT_WARP_MASK));
}
static void set_waypoint_target_kind(uint32_t at, uint16_t kind) {
  enum { TARGET_SHIFT = 8 };
  struct Waypoint *waypoint = waypoint_far(at);
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TARGET_MASK) | ((uint16_t)(kind << TARGET_SHIFT) & WAYPOINT_TARGET_MASK));
}
static uint16_t waypoint_warp(uint32_t at) { return (uint16_t)((waypoint_far(at)->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT); }
static void save_selected_fleet(void) { CALL(fleet_record_io, SELECTION_NONE, DS_CURRENT_FLEET); }
/* The number of the waypoint, from the second on, at a place; the number of waypoints when there is none. */
static int16_t find_waypoint_at(uint32_t place) {
  int16_t n = 1;
  while (n < (int16_t)g_waypoint_count && waypoint_place((uint16_t)n) != place) n++;
  return n;
}
/* The id a waypoint or the status line needs of the thing that was hit: of a planet, fleet or map object, else the waypoint number. */
static uint16_t hit_id(const struct NearestHit *hit) {
  switch (hit->first_kind) {
    case NEAREST_PLANETS: return hit->planet;
    case NEAREST_FLEETS: return fleet_at_far(fleet_table_entry(hit->fleet))->id;
    case NEAREST_MAP_OBJECTS: return map_object_number(hit->map_object)->id_kind;
    default: return hit->waypoint;
  }
}

/* A fleet that does not come back: it colonizes, is scrapped, or carries a colony module. */
static bool flies_one_way(const struct Fleet *fleet, const struct Waypoint *waypoint) {
  enum { MECHANICAL = 4096, LAST_COLONY_MODULE = 1 };
  uint16_t task = (uint16_t)(waypoint->flags & WAYPOINT_TASK_MASK);
  if (task == WAYPOINT_TASK_COLONIZE || task == WAYPOINT_TASK_SCRAP) return true;
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + (uint16_t)(fleet->owner * 4)));
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
    if (fleet_ships(fleet, n) <= 0) continue;
    const struct ShipDesign *design = FAR_REC(struct ShipDesign, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + n * sizeof(struct ShipDesign)));
    for (uint16_t slot = 0; slot < design->slot_count; slot++)
      if (design->slots[slot].category == MECHANICAL && design->slots[slot].item <= LAST_COLONY_MODULE) return true;
  }
  return false;
}

static int32_t fuel_to_waypoint(uint32_t fleet_at, uint16_t number) { return (int32_t)CALL(route_fuel_use, ARG32(fleet_at), number, 1); }
static int32_t fuel_tanks(uint32_t fleet_at) { return (int32_t)CALL(fleet_capacity, ARG32(fleet_at), 1); }
static uint16_t starbase_hull(const struct Planet *planet) { return own_starbase_design((uint16_t)(planet->starbase & 15))->hull; }

/* Is the planet an own one with a dock, where the fleet gets new fuel? */
static bool can_refuel_at(uint32_t planet_at) {
  enum { HULL_DOCK = 52 };
  if (planet_at == 0) return false;
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) == 0 || planet->owner != g_current_player) return false;
  uint32_t hull = CALL(hull_by_number, starbase_hull(planet));
  return *FAR_AT(uint16_ua, hull + HULL_DOCK) != 0;
}

/* The highest warp above `base` the fuel is enough for: all of it to an own dock or one way, else half of it. */
static int16_t warp_for_fuel(uint32_t fleet_at, uint32_t at, uint16_t number, uint32_t planet_at, bool one_way, int16_t base, int16_t warp) {
  uint16_t old_warp = waypoint_warp(at);
  for (; warp > base; warp--) {
    set_waypoint_warp(at, (uint16_t)warp);
    int32_t needed = fuel_to_waypoint(fleet_at, number);
    if ((int32_t)fleet_at_far(fleet_at)->fuel < needed) continue;
    if (can_refuel_at(planet_at) || (int32_t)fleet_at_far(fleet_at)->fuel / 2 >= needed || one_way) break;
  }
  set_waypoint_warp(at, old_warp);
  return warp;
}

/* A warp above the free one for a leg into foreign or empty space: that of the leg before, and one more when most of the fuel is left. */
static int16_t faster_warp(uint32_t fleet_at, uint32_t at, uint16_t number, uint32_t planet_at, int16_t base) {
  enum { SAFE_WARP = 10, FUEL_TENTHS = 7 };
  int16_t warp = base;
  if ((int16_t)number > 1) {
    uint16_t before = waypoint_warp(at - sizeof(struct Waypoint));
    if (before > (uint16_t)warp && before <= SAFE_WARP) warp = (int16_t)before;
  }
  int32_t tenth = fuel_tanks(fleet_at) / 10;
  if (tenth <= fuel_to_waypoint(fleet_at, number)) return warp;
  if (mul32(fuel_tanks(fleet_at), FUEL_TENTHS) / 10 > (int32_t)fleet_at_far(fleet_at)->fuel) return warp;
  return warp_for_fuel(fleet_at, at, number, planet_at, false, base, (int16_t)(warp + 1));
}

/* The years a leg takes at a warp speed. */
static int16_t years_at_warp(int16_t distance, int16_t warp) {
  int16_t per_year = (int16_t)(warp * warp);
  return idiv16((int16_t)(distance + per_year - 1), per_year);
}

/* waypoint_optimal_warp: the warp speed a new leg of a fleet gets: as fast as the fuel allows, but no faster than its whole years need.
 * Tag: 11:0x5650 FUN_1050_5650, FAR CDECL (fleet, waypoint: far pointers, the waypoint one of the fleet's list); AX = the warp, 11 for a
 * jump through a stargate. fleet_best_warp is asked about the selected fleet, whatever fleet is given. While DS:0x15fe is set (the computer
 * players) a fleet that comes back may use all its fuel too, but is held to the second answer of fleet_best_warp, unless the leg ends at an
 * own planet whose starbase has another hull than 32. */
DECOMP(11, 0x5650, waypoint_optimal_warp, FAR_CDECL)
uint16_t waypoint_optimal_warp(uint32_t fleet_at, uint32_t at)
{
  enum { FRAME = 52, HIT_AT = -42, FASTEST = 9, STARGATE_WARP = 11, SMALLEST_BASE_HULL = 32 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t warp = CALLS(fleet_best_warp, 0, 0, 0), limit = 0;
  if (g_computer_player_runs != 0) limit = CALLS(fleet_best_warp, 0, 0, 1);
  const struct Fleet *fleet = fleet_at_far(fleet_at);
  int16_t number = (int16_t)(fleet->waypoint_count - 1);
  uint32_t list = fleet->waypoints;
  while (number >= 0 && MK_FP(FP_SEG(list), (uint16_t)(FP_OFF(list) + sizeof(struct ListHeader) + number * (int16_t)sizeof(struct Waypoint))) != at)
    number--;
  if (number <= 0) {
    FRAME_LEAVE();
    return (uint16_t)warp;
  }
  bool one_way = flies_one_way(fleet, waypoint_far(at)), limited = false;
  if (!one_way && g_computer_player_runs != 0) one_way = limited = true;
  if (warp < FASTEST) {
    uint32_t planet_at = 0;
    if (CALL16(find_nearest_object, ARG32(*waypoint_xy(at)), NEAREST_PLANETS | NEAREST_EXACT, bp_near(HIT_AT)) != 0)
      planet_at = CALL(planet_by_id, BP_LOCAL(struct NearestHit, HIT_AT).planet);
    const struct Planet *planet = planet_at != 0 ? FAR_AT(struct Planet, planet_at) : NULL;
    if (!one_way && (planet == NULL || (planet->owner != OWNER_NONE && planet->owner != g_current_player))) {
      warp = faster_warp(fleet_at, at, (uint16_t)number, planet_at, warp);
    } else {
      if (limited && planet != NULL && planet->owner == g_current_player && starbase_hull(planet) != SMALLEST_BASE_HULL) limited = false;
      warp = warp_for_fuel(fleet_at, at, (uint16_t)number, planet_at, one_way, warp, FASTEST);
    }
  }
  if (limited && limit < warp) warp = limit;
  uint32_t before_at = at - sizeof(struct Waypoint);
  int16_t years = 2;
  if (warp > 1 && (waypoint_far(at)->flags & WAYPOINT_TARGET_MASK) != WAYPOINT_TARGET_FLEET) {
    uint16_t distance_at = CALL16(distance_between_places, ARG32(*waypoint_xy(at)), ARG32(*waypoint_xy(before_at)));
    int16_t distance = (int16_t)fp80_to_i32_ftol(fp80_from_f64(NEAR_AT(DoubleUA, distance_at)));
    years = years_at_warp(distance, warp);
    while (warp > 2 && years_at_warp(distance, (int16_t)(warp - 1)) == years) warp--;
  }
  if (years > 1 && CALL16(check_stargate_jump, ARG32(fleet_at), ARG32(*waypoint_xy(before_at)), ARG32(*waypoint_xy(at))) == 1)
    warp = STARGATE_WARP;
  FRAME_LEAVE();
  return (uint16_t)(warp > STARGATE_WARP ? FASTEST : warp);
}

/* Is the place farther than 20 pixels from what was found near it? The square of the 20 pixels is taken in 16 bits. */
static bool is_far_from(int16_t dx, int16_t dy) {
  enum { NEAR_PIXELS = 20 };
  int16_t near_by = pixels_to_map(NEAR_PIXELS);
  return add32(mul32(dx, dx), mul32(dy, dy)) > (int16_t)(near_by * near_by);
}

/* Make room in the list after the selected waypoint and answer the new entry, a copy of the selected one. */
static uint32_t insert_waypoint(void) {
  enum { ROOM_FOR_MORE = 3, SIZE = sizeof(struct Waypoint) };
  uint32_t list = NEAR_AT(uint32_ua, DS_CURSOR_WAYPOINTS);
  uint16_t capacity = FAR_AT(struct ListHeader, list)->capacity;
  if (capacity == g_waypoint_count) {
    list = CALL(typed_array_resize, ARG32(list), (uint16_t)(capacity + ROOM_FOR_MORE));
    NEAR_AT(uint32_ua, DS_CURSOR_WAYPOINTS) = list;
  }
  uint32_t added = waypoint_at((uint16_t)(g_selected_waypoint_index + 1));
  uint16_t later = (uint16_t)(g_waypoint_count - g_selected_waypoint_index - 1);
  if (later != 0) CALL(crt_far_memmove, ARG32(added + SIZE), ARG32(added), (uint16_t)(later * SIZE));
  *waypoint_far(added) = *waypoint_far(added - SIZE);
  return added;
}

/* Mine laying without an end at the waypoint before stops now that the route goes on from there. */
static void drop_endless_mine_laying(uint32_t before_at) {
  enum { FOR_EVER = 5 };
  struct Waypoint *before = waypoint_far(before_at);
  if ((before->flags & WAYPOINT_TASK_MASK) != WAYPOINT_TASK_LAY_MINES || before->cargo_orders[0] != FOR_EVER) return;
  memset(before->cargo_orders, 0, sizeof before->cargo_orders);
  before->flags &= (uint16_t)~WAYPOINT_TASK_MASK;
  save_selected_fleet();
}

static uint16_t refuse_waypoint(void) {
  enum { TOO_MANY = 1287, WAYPOINTS_AT_MOST = 86 };
  MessageBeep(MB_ICONASTERISK);
  print_int(ds_far(DS_TEXT_BUFFER), game_text(TOO_MANY), WAYPOINTS_AT_MOST);
  MessageBox(GetFocus(), ds_far(DS_TEXT_BUFFER), ds_far(DS_STARS_TITLE), MB_ICONHAND);
  return 0;
}

enum { ADD_FRAME = 34, ADD_BOX_AT = -18, ADD_POINTS_AT = -30 };

/* add_waypoint_at: give the selected fleet a new waypoint after the selected one, at a place or at the thing found near it.
 * Tag: 11:0x52ee FUN_1050_52ee, FAR CDECL (x, y: map units; hit: near pointer to the NearestHit there, changed); AX = 1 when it was added.
 * Nothing is added at the place of the waypoint before or after it, or beyond 87 waypoints. */
DECOMP(11, 0x52ee, add_waypoint_at, FAR_CDECL)
uint16_t add_waypoint_at(int16_t x, int16_t y, uint16_t hit_at)
{
  enum { MOST_WAYPOINTS = 87 };
  FRAME_ENTER_REGS(ADD_FRAME, 2);
  struct NearestHit *hit = &NEAR_AT(struct NearestHit, hit_at);
  uint16_t selected = g_selected_waypoint_index;
  uint32_t clicked = (uint16_t)x | (uint32_t)(uint16_t)y << 16;
  if (g_waypoint_count == MOST_WAYPOINTS) {
    uint16_t refused = refuse_waypoint();
    FRAME_LEAVE();
    return refused;
  }
  uint32_ua *points = &BP_LOCAL(uint32_ua, ADD_POINTS_AT);
  uint16_t point_count = has_later_waypoint() ? 3 : 2;
  if ((g_view_flags & VIEW_FLEET_PATHS) != 0) {
    points[0] = clicked;
    points[1] = hit->position;
    if (point_count > 2) points[2] = waypoint_place((uint16_t)(selected + 1));
  }
  int16_t dy = (int16_t)((uint16_t)y - (uint16_t)(hit->position >> 16));
  if (is_far_from((int16_t)((uint16_t)x - (uint16_t)hit->position), dy))
    *hit = (struct NearestHit){clicked, NEAREST_WAYPOINTS, NEAREST_WAYPOINTS, SELECTION_NONE, SELECTION_NONE, (uint16_t)(selected + 1), hit->map_object};
  if (waypoint_place(selected) == hit->position || (has_later_waypoint() && waypoint_place((uint16_t)(selected + 1)) == hit->position)) {
    FRAME_LEAVE();
    return 0;
  }
  uint16_t dc = GetDC(g_hwnd_map);
  CALL(draw_selection_paths, dc, 0);
  uint32_t added = insert_waypoint();
  *waypoint_xy(added) = hit->position;
  waypoint_far(added)->target_id = hit->first_kind != 0 ? hit_id(hit) : (uint16_t)dy;
  set_waypoint_target_kind(added, hit->first_kind);
  g_waypoint_count++;
  FAR_AT(struct ListHeader, NEAR_AT(uint32_ua, DS_CURSOR_WAYPOINTS))->count++;
  uint16_t warp = CALL16(waypoint_optimal_warp, ARG32(ds_far(DS_CURRENT_FLEET)), ARG32(added));
  set_waypoint_warp(added, warp);
  hit->first_kind = NEAREST_WAYPOINTS;
  hit->kinds |= NEAREST_WAYPOINTS;
  hit->waypoint = (uint16_t)(g_selected_waypoint_index + 1);
  CALL(show_selection_marks, 0, 0);
  save_selected_fleet();
  drop_endless_mine_laying(added - sizeof(struct Waypoint));
  CALL(select_place, hit_at, 1);
  ReleaseDC(g_hwnd_map, dc);
  if ((g_view_flags & VIEW_FLEET_PATHS) != 0) {
    for (uint16_t n = 0; n < point_count; n++) map_to_window((uint16_t)(bp_near(ADD_POINTS_AT) + n * sizeof(PointUA)));
    CALL(rect_around_points, bp_near(ADD_BOX_AT), bp_near(ADD_POINTS_AT), point_count);
    InvalidateRect(g_hwnd_map, bp_far(ADD_BOX_AT), 0);
  }
  FRAME_LEAVE();
  return 1;
}

/* The arguments x and y as a point in the frame: the original passes their address. */
enum { ARGUMENTS_AT = 6 };

/* waypoint_under_mouse: is there a waypoint of the selected fleet that can be dragged? The place where the fleet is does not count unless
 * its route comes back to it.
 * Tag: 11:0x5aaa FUN_1050_5aaa, FAR CDECL (x, y; map_units: 0 when they are window coordinates); AX = 1 or 0. */
DECOMP(11, 0x5aaa, waypoint_under_mouse, FAR_CDECL)
uint16_t waypoint_under_mouse(int16_t x, int16_t y, uint16_t map_units)
{
  enum { FRAME = 16, HIT_AT = -16 };
  FRAME_ENTER(FRAME);
  uint16_t found = 0;
  if (g_selection_kind != KIND_FLEET) {
    FRAME_LEAVE();
    return found;
  }
  BP_LOCAL(PointUA, ARGUMENTS_AT) = (PointUA){x, y};
  if (map_units == 0) window_to_map(bp_near(ARGUMENTS_AT));
  const struct NearestHit *hit = &BP_LOCAL(struct NearestHit, HIT_AT);
  if (CALL16(find_nearest_object, ARG32(BP_LOCAL(uint32_ua, ARGUMENTS_AT)), NEAREST_ALL_KINDS | NEAREST_NEAR_ONLY, bp_near(HIT_AT)) != 0 &&
      (hit->kinds & NEAREST_WAYPOINTS) != 0)
    found = hit->position != g_selected_object_xy || find_waypoint_at(hit->position) != (int16_t)g_waypoint_count;
  FRAME_LEAVE();
  return found;
}

/* select_waypoint: make a waypoint of the selected fleet the selected one.
 * Tag: 11:0x62b2 FUN_1050_62b2, FAR CDECL (n); AX = n. */
DECOMP(11, 0x62b2, select_waypoint, FAR_CDECL)
uint16_t select_waypoint(uint16_t n)
{
  enum { FRAME = 16, HIT_AT = -16 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_selected_waypoint_index != n) {
    CALL(find_nearest_object, ARG32(waypoint_place(n)), NEAREST_WAYPOINTS, bp_near(HIT_AT));
    BP_LOCAL(struct NearestHit, HIT_AT).waypoint = n;
    CALL(select_place, bp_near(HIT_AT), 1);
  }
  FRAME_LEAVE();
  return n;
}

/* ---- dragging and measuring ----------------------------------------------------------------------------------------------------------------- */

/* Keep the mouse position on the map part of the window. */
static void keep_on_map(PointUA *mouse, const RectUA *map) {
  mouse->x = larger(smaller(mouse->x, map->right), 0);
  mouse->y = larger(smaller(mouse->y, map->bottom), 0);
}

/* What a drag snaps to: things near the mouse, with Shift only those at the very place. */
static uint16_t snapping_kinds(void) {
  bool shift = (GetAsyncKeyState(VK_SHIFT) & 0xFFFE) != 0;
  return NEAREST_ALL_KINDS | (shift ? NEAREST_EXACT : NEAREST_NEAR_ONLY);
}

/* The status line about what the mouse is over. */
static void show_hit_status(uint16_t dc, int16_t subject_at, const struct NearestHit *hit, uint32_t place, uint16_t deep_space, uint16_t from) {
  bool in_space = hit->first_kind == 0;
  uint16_t id = in_space ? SELECTION_NONE : hit_id(hit);
  BP_LOCAL(struct StatusSubject, subject_at) = (struct StatusSubject){hit->first_kind, id, place, in_space ? deep_space : 0, from};
  CALL(draw_map_status_line, dc, 0, bp_near(subject_at), 0);
}

enum {
  DRAG_FRAME = 90,
  DRAG_MOUSE_AT = -18,
  DRAG_PLACE_AT = -22, /* the mouse in map units */
  DRAG_CLIENT_AT = -38,
  DRAG_SUBJECT_AT = -50,
  DRAG_POINTS_AT = -66,
  DRAG_HIT_AT = -82
};
static uint32_ua *drag_points(void) { return &BP_LOCAL(uint32_ua, DRAG_POINTS_AT); }
static struct NearestHit *drag_hit(void) { return &BP_LOCAL(struct NearestHit, DRAG_HIT_AT); }
static void flip_drag_lines(uint16_t dc, uint16_t count) { CALL(draw_drag_lines, dc, bp_near(DRAG_POINTS_AT), count); }

/* The dragged waypoint follows the mouse, or snaps to a thing near it. */
static void drag_to_mouse(uint16_t dc, uint16_t count) {
  struct NearestHit *hit = drag_hit();
  BP_LOCAL(uint32_ua, DRAG_PLACE_AT) = BP_LOCAL(uint32_ua, DRAG_MOUSE_AT);
  window_to_map(bp_near(DRAG_PLACE_AT));
  uint16_t kinds = snapping_kinds();
  CALL(find_nearest_object, ARG32(BP_LOCAL(uint32_ua, DRAG_PLACE_AT)), kinds, bp_near(DRAG_HIT_AT));
  flip_drag_lines(dc, count);
  uint32_t place = hit->first_kind == 0 ? BP_LOCAL(uint32_ua, DRAG_PLACE_AT) : hit->position;
  drag_points()[DRAG_NOW] = place;
  map_to_window(bp_near(DRAG_POINTS_AT));
  flip_drag_lines(dc, count);
  show_hit_status(dc, DRAG_SUBJECT_AT, hit, place, DS_DRAG_DEEP_SPACE, 0);
}

/* Follow the mouse until the button is released. The waypoint only starts to move once the mouse has left it. */
static void follow_drag(uint16_t dc, uint16_t count) {
  PointUA *mouse = &BP_LOCAL(PointUA, DRAG_MOUSE_AT);
  uint32_ua *last = &BP_LOCAL(uint32_ua, ARGUMENTS_AT);
  bool at_rest = true;
  while (CALL16(left_button_down, bp_near(DRAG_MOUSE_AT)) != 0) {
    keep_on_map(mouse, &BP_LOCAL(RectUA, DRAG_CLIENT_AT));
    if (*(uint32_ua *)mouse == *last) continue;
    if (!at_rest || CALL16(waypoint_under_mouse, ARG32(*(uint32_ua *)mouse), 0) == 0) {
      at_rest = false;
      drag_to_mouse(dc, count);
    }
    *last = *(uint32_ua *)mouse;
  }
}

/* With the paths switch on: the two legs as the map shows them, in blue. */
static void draw_blue_legs(uint16_t dc, uint16_t count, bool clip_first) {
  if ((g_view_flags & VIEW_FLEET_PATHS) == 0) return;
  const PointUA *points = &BP_LOCAL(PointUA, DRAG_POINTS_AT);
  const RectUA *client = &BP_LOCAL(RectUA, DRAG_CLIENT_AT);
  if (clip_first) exclude_line_under_map(dc, client);
  uint16_t old_pen = SelectObject(dc, g_pen_blue);
  MoveTo(dc, points[DRAG_BEFORE].x, points[DRAG_BEFORE].y);
  LineTo(dc, points[DRAG_NOW].x, points[DRAG_NOW].y);
  if (count > DRAG_AFTER) {
    if (!clip_first) exclude_line_under_map(dc, client);
    LineTo(dc, points[DRAG_AFTER].x, points[DRAG_AFTER].y);
  }
  SelectObject(dc, old_pen);
}

/* The lines of the drag go away and the waypoint is drawn at its old place again. */
static void draw_legs_as_before(uint16_t dc, uint16_t count, bool clip_first) {
  draw_blue_legs(dc, count, clip_first);
  flip_drag_lines(dc, count);
  drag_points()[DRAG_NOW] = drag_points()[DRAG_START];
  draw_blue_legs(dc, count, clip_first);
  flip_drag_lines(dc, count);
}

/* Give the selected waypoint its new place and target. */
static void move_selected_waypoint(void) {
  enum { NO_WAYPOINT_SHOWN = 0xFFFE };
  struct NearestHit *hit = drag_hit();
  CALL(show_selection_marks, 0, 0);
  uint16_t id = hit_id(hit);
  uint32_t at = waypoint_at(g_selected_waypoint_index);
  set_waypoint_target_kind(at, hit->first_kind);
  waypoint_far(at)->target_id = id;
  *waypoint_xy(at) = hit->position;
  uint16_t warp = CALL16(waypoint_optimal_warp, ARG32(ds_far(DS_CURRENT_FLEET)), ARG32(at));
  set_waypoint_warp(at, warp);
  save_selected_fleet();
  hit->waypoint = g_selected_waypoint_index;
  hit->kinds |= NEAREST_WAYPOINTS;
  g_selected_waypoint_index = NO_WAYPOINT_SHOWN; /* so that select_place shows it anew */
  CALL(select_place, bp_near(DRAG_HIT_AT), 1);
}

/* Is the waypoint dropped on the one before it (1) or after it (2)? */
enum { DROPPED_ELSEWHERE, DROPPED_ON_BEFORE, DROPPED_ON_AFTER };
static uint16_t dropped_on(uint32_t before) {
  uint32_t place = drag_hit()->position;
  if (place == before) return DROPPED_ON_BEFORE;
  return has_later_waypoint() && waypoint_place((uint16_t)(g_selected_waypoint_index + 1)) == place ? DROPPED_ON_AFTER : DROPPED_ELSEWHERE;
}

/* The button is released: put the waypoint down. Answers false when it was dropped on a neighbour, which can delete it. */
static bool drop_waypoint(uint16_t dc, uint16_t count, uint32_t before) {
  enum { DELETE_WAYPOINT = 97, YES_OR_NO = 8228 };
  struct NearestHit *hit = drag_hit();
  if (hit->first_kind == 0) {
    hit->position = BP_LOCAL(uint32_ua, DRAG_PLACE_AT);
    hit->first_kind = NEAREST_WAYPOINTS;
    hit->waypoint = g_selected_waypoint_index;
  }
  uint16_t onto = dropped_on(before);
  GetClientRect(g_hwnd_map, bp_far(DRAG_CLIENT_AT));
  if (onto == DROPPED_ELSEWHERE) {
    draw_legs_as_before(dc, count, true);
    move_selected_waypoint();
    return true;
  }
  bool confirmed = CALL16(show_message, DELETE_WAYPOINT, YES_OR_NO) == IDYES;
  draw_legs_as_before(dc, count, false);
  if (confirmed) CALL(delete_selected_waypoint, onto == DROPPED_ON_BEFORE);
  return false;
}

/* drag_waypoint: drag the selected waypoint with the mouse, to a new place or onto a neighbour to delete it.
 * Tag: 11:0x5b26 FUN_1050_5b26, FAR CDECL (x, y: map units of the click); AX = 1 when it was moved.
 * At the place where the fleet is the later waypoint there is dragged. After a drop on a neighbour the mouse capture and the cursor are
 * not given back here. */
DECOMP(11, 0x5b26, drag_waypoint, FAR_CDECL)
uint16_t drag_waypoint(int16_t x, int16_t y)
{
  FRAME_ENTER_REGS(DRAG_FRAME, 2);
  BP_LOCAL(PointUA, ARGUMENTS_AT) = (PointUA){x, y};
  map_to_window(bp_near(ARGUMENTS_AT));
  if (g_selected_waypoint_index == 0) {
    int16_t n = find_waypoint_at(NEAR_AT(struct Fleet, DS_CURRENT_FLEET).xy);
    CALL(select_waypoint, (uint16_t)n);
  }
  uint16_t selected = g_selected_waypoint_index;
  uint32_t before = waypoint_place((uint16_t)(selected - 1));
  uint32_ua *points = drag_points();
  points[DRAG_BEFORE] = before;
  uint16_t count = (uint16_t)(selected + 1) == g_waypoint_count ? DRAG_AFTER : DRAG_POINTS;
  if (count == DRAG_POINTS) points[DRAG_AFTER] = waypoint_place((uint16_t)(selected + 1));
  points[DRAG_NOW] = points[DRAG_START] = waypoint_place(selected);
  for (uint16_t n = 0; n < count; n++) map_to_window((uint16_t)(bp_near(DRAG_POINTS_AT) + n * sizeof(PointUA)));
  RectUA *client = &BP_LOCAL(RectUA, DRAG_CLIENT_AT);
  GetClientRect(g_hwnd_map, bp_far(DRAG_CLIENT_AT));
  client->bottom = subtract16(client->bottom, (int16_t)g_map_status_height);
  uint16_t dc = GetDC(g_hwnd_map);
  uint16_t old_cursor = SetCursor(g_cursor_closed_grab);
  SetCapture(g_hwnd_map);
  BP_LOCAL(uint32_ua, DRAG_MOUSE_AT) = BP_LOCAL(uint32_ua, ARGUMENTS_AT);
  follow_drag(dc, count);
  bool moved = points[DRAG_START] != points[DRAG_NOW];
  if (!moved || drop_waypoint(dc, count, before)) {
    CALL(draw_map_status_line, dc, 0, 0, 0);
    ReleaseCapture();
    SetCursor(old_cursor);
    refresh_info_panel();
  }
  ReleaseDC(g_hwnd_map, dc);
  if (moved && (g_view_flags & VIEW_FLEET_PATHS) != 0) {
    points[DRAG_START] = BP_LOCAL(uint32_ua, DRAG_MOUSE_AT);
    CALL(rect_around_points, bp_near(DRAG_CLIENT_AT), bp_near(DRAG_POINTS_AT), count);
    dc = GetDC(g_hwnd_map);
    CALL(draw_scanner_map, dc, bp_near(DRAG_CLIENT_AT));
    ReleaseDC(g_hwnd_map, dc);
  }
  FRAME_LEAVE();
  return moved;
}

enum {
  MEASURE_FRAME = 60,
  MEASURE_MOUSE_AT = -12,
  MEASURE_PLACE_AT = -16, /* the mouse in map units, or the thing it snaps to */
  MEASURE_START_AT = -20,
  MEASURE_CLIENT_AT = -32,
  MEASURE_SUBJECT_AT = -44,
  MEASURE_HIT_AT = -60
};

/* The XOR line from the start to a window point. */
static void flip_measure_line(uint16_t dc, const PointUA *to) {
  const PointUA *start = &BP_LOCAL(PointUA, MEASURE_START_AT);
  MoveTo(dc, start->x, start->y);
  LineTo(dc, to->x, to->y);
}

/* measure_map_distance: while the button is held down, draw a line from a place to the mouse and show the distance in the status line.
 * Tag: 11:0x6b0a FUN_1050_6b0a, FAR CDECL (start: near pointer to the NearestHit of the click; x, y: map units of the click); AX = 1 when a
 * line was drawn. The line begins once the mouse is 3 units away. */
DECOMP(11, 0x6b0a, measure_map_distance, FAR_CDECL)
uint16_t measure_map_distance(uint16_t start_at, int16_t x, int16_t y)
{
  enum { BEGIN_AT = 3 };
  FRAME_ENTER_REGS(MEASURE_FRAME, 2);
  uint32_t shown = NEAR_AT(struct NearestHit, start_at).position;
  BP_LOCAL(uint32_ua, MEASURE_START_AT) = shown;
  map_to_window(bp_near(MEASURE_START_AT));
  RectUA *client = &BP_LOCAL(RectUA, MEASURE_CLIENT_AT);
  GetClientRect(g_hwnd_map, bp_far(MEASURE_CLIENT_AT));
  client->bottom = subtract16(client->bottom, (int16_t)g_map_status_height);
  uint16_t dc = GetDC(g_hwnd_map);
  SetCapture(g_hwnd_map);
  uint16_t old_pen = SelectObject(dc, g_pen_green);
  int16_t old_mode = SetROP2(dc, R2_XORPEN);
  PointUA *mouse = &BP_LOCAL(PointUA, MEASURE_MOUSE_AT), *place = &BP_LOCAL(PointUA, MEASURE_PLACE_AT);
  *mouse = (PointUA){x, y};
  map_to_window(bp_near(MEASURE_MOUSE_AT));
  PointUA line_end = {x, y};
  bool drawn = false;
  while (CALL16(right_button_down, bp_near(MEASURE_MOUSE_AT)) != 0) {
    const struct NearestHit *hit = &BP_LOCAL(struct NearestHit, MEASURE_HIT_AT);
    keep_on_map(mouse, client);
    *place = *mouse;
    window_to_map(bp_near(MEASURE_PLACE_AT));
    uint16_t kinds = snapping_kinds();
    if (CALL16(find_nearest_object, ARG32(*(uint32_ua *)place), kinds, bp_near(MEASURE_HIT_AT)) != 0) *(uint32_ua *)place = hit->position;
    if (*(uint32_ua *)place == shown) continue;
    *mouse = *place;
    map_to_window(bp_near(MEASURE_MOUSE_AT));
    if (drawn) flip_measure_line(dc, &line_end);
    else if (abs16(subtract16(place->x, (int16_t)shown)) < BEGIN_AT && abs16(subtract16(place->y, (int16_t)(shown >> 16))) < BEGIN_AT) continue;
    drawn = true;
    flip_measure_line(dc, mouse);
    show_hit_status(dc, MEASURE_SUBJECT_AT, hit, *(uint32_ua *)place, DS_MEASURE_DEEP_SPACE, start_at);
    line_end = *mouse;
    shown = *(uint32_ua *)place;
  }
  if (drawn) flip_measure_line(dc, &line_end);
  SetROP2(dc, old_mode);
  SelectObject(dc, old_pen);
  CALL(draw_map_status_line, dc, 0, 0, 0);
  ReleaseCapture();
  ReleaseDC(g_hwnd_map, dc);
  FRAME_LEAVE();
  return drawn;
}

/* ---- the find dialog ------------------------------------------------------------------------------------------------------------------------ */

/* The name a text function writes, asked for with `words` words of the compare that follows on the stack already (its frame shows in the log). */
static uint16_t name_below(uint32_t function, uint16_t id, uint16_t words) {
  rt_sp = (uint16_t)(rt_sp - 2 * words);
  uint16_t text = (uint16_t)rt_call_far(function, FAR_CDECL, &id, 1);
  drop_words(words);
  return text;
}

static uint16_t skip_spaces(uint16_t at) {
  while (NEAR_AT(uint8_t, at) == ' ') at++;
  return at;
}

/* The planet whose name is the text, or else the first one whose name starts with it; -1 when there is none. */
static int16_t find_planet_by_name(uint16_t name, bool *exact) {
  int16_t starts_with = -1;
  *exact = false;
  for (int16_t n = 0; n < (int16_t)g_planet_count_in_game; n++) {
    uint16_t number = (&g_planet_name_numbers)[n];
    uint16_t planet = name_below(FN_planet_name, number, 1);
    if (CALL16(crt_stricmp, planet, name) == 0) {
      *exact = true;
      return n;
    }
    if (starts_with != -1) continue;
    planet = name_below(FN_planet_name, number, 2);
    if (CALL16(crt_strnicmp, planet, name, (uint16_t)strlen(LINN(name))) == 0) starts_with = n;
  }
  return starts_with;
}

/* "Fleet #12", "#12" or "12": the player's own fleet of that number; 0 when the text is no such number or there is no such fleet. */
static uint32_t find_fleet_by_number(uint16_t name) {
  enum { FLEET_WORD_LENGTH = 5, HIGHEST = 512, OWNER_SHIFT = 9 };
  uint16_t at = name;
  if (CALL16(crt_strnicmp, name, DS_FLEET_WORD, FLEET_WORD_LENGTH) == 0) at = (uint16_t)(name + FLEET_WORD_LENGTH + 1);
  at = skip_spaces(at);
  if (NEAR_AT(uint8_t, at) == '#') at++;
  at = skip_spaces(at);
  if (NEAR_AT(uint8_t, at) == '0') return 0;
  int16_t number = 0;
  uint16_t digits = 0;
  for (; NEAR_AT(uint8_t, at) >= '0' && NEAR_AT(uint8_t, at) <= '9'; at++, digits++) {
    number = (int16_t)(number * 10 + NEAR_AT(uint8_t, at) - '0');
    if (number > HIGHEST) return 0;
  }
  return digits != 0 ? CALL(fleet_by_id, (uint16_t)(g_current_player << OWNER_SHIFT | (uint16_t)(number - 1))) : 0;
}

static uint32_t find_fleet_by_name(uint16_t name) {
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)n);
    if (fleet_at == 0) break;
    uint16_t text = name_below(FN_fleet_description, fleet_at_far(fleet_at)->id, 1);
    if (CALL16(crt_stricmp, text, name) == 0) return fleet_at;
  }
  return 0;
}

/* find_by_name: select the planet or fleet of a name and flash a cross over it: a planet of that name, the own fleet of that number, a
 * fleet of that name, or a planet whose name starts like that.
 * Tag: 11:0x6814 FUN_1050_6814, FAR CDECL (name: near pointer); AX = 1 when something was found. */
DECOMP(11, 0x6814, find_by_name, FAR_CDECL)
uint16_t find_by_name(uint16_t name)
{
  enum { FRAME = 22, HIT_AT = -22, AS_IT_IS = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct NearestHit *hit = &BP_LOCAL(struct NearestHit, HIT_AT);
  bool exact;
  int16_t planet = find_planet_by_name(name, &exact);
  uint32_t fleet_at = 0;
  if (!exact) {
    fleet_at = find_fleet_by_number(name);
    if (fleet_at == 0) fleet_at = find_fleet_by_name(name);
  }
  if (fleet_at != 0) {
    CALL(find_nearest_object, ARG32(fleet_at_far(fleet_at)->xy), NEAREST_FLEETS, bp_near(HIT_AT));
    hit->fleet = CALL16(fleet_index_of, ARG32(fleet_at));
    CALL(select_place, bp_near(HIT_AT), AS_IT_IS);
  } else if (planet >= 0) {
    CALL(find_nearest_object, ARG32(planet_position((uint16_t)planet)), NEAREST_PLANETS, bp_near(HIT_AT));
    CALL(select_place, bp_near(HIT_AT), 1);
  } else {
    FRAME_LEAVE();
    return 0;
  }
  CALL(scroll_into_view, ARG32(hit->position), 1);
  UpdateWindow(g_hwnd_map);
  SendMessage(g_hwnd_map, WM_CHAR, 'v', 0);
  FRAME_LEAVE();
  return 1;
}

enum { FIND_FRAME = 48, FIND_CLIENT_AT = -8, FIND_NAME_AT = -48, FIND_NAME_BOX = 268, FIND_NAME_LENGTH = 39 };

/* The buttons of the find dialog; answers 1 when the message was used. A name that is not found keeps the dialog open. */
static uint16_t find_command(uint16_t window, uint16_t button) {
  enum { HELP_FIND = 1085, NOT_FOUND = 520, SELECT_ALL = (int32_t)0xFFFF0000u };
  if (button == ID_HELP) {
    WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, HELP_FIND);
    return 1;
  }
  if (button != IDOK && button != IDCANCEL) return 0;
  if (button == IDOK) {
    GetDlgItemText(window, FIND_NAME_BOX, bp_far(FIND_NAME_AT), FIND_NAME_LENGTH + 1);
    if (CALL16(find_by_name, bp_near(FIND_NAME_AT)) == 0) {
      CALL(show_message, NOT_FOUND, MB_ICONHAND);
      SetFocus(GetDlgItem(window, FIND_NAME_BOX));
      SendDlgItemMessage(window, FIND_NAME_BOX, EM_SETSEL, 0, (uint32_t)SELECT_ALL);
      return 0;
    }
  }
  CALL(window_place, window, DS_FIND_PLACE, 0);
  EndDialog(window, button == IDOK);
  return 1;
}

/* FINDDLG: the dialog "Find": ask for the name of a planet or fleet and select it.
 * Tag: 11:0x66d6 FINDDLG, FAR PASCAL (window, message, wParam, lParam); AX = 1 when the message was used, a brush for WM_CTLCOLOR. */
DECOMP(11, 0x66d6, FINDDLG, FAR_PASCAL)
uint16_t FINDDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  FRAME_ENTER_REGS(FIND_FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(FIND_CLIENT_AT));
      FillRect(wParam, bp_far(FIND_CLIENT_AT), g_brush_btnface);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if ((uint16_t)(lParam >> 16) != CTLCOLOR_STATIC) break;
      SetBkColor(wParam, g_color_btnface);
      answer = g_brush_btnface;
      break;
    case WM_INITDIALOG:
      CALL(window_place, window, DS_FIND_PLACE, 1);
      SendDlgItemMessage(window, FIND_NAME_BOX, EM_LIMITTEXT, FIND_NAME_LENGTH, 0);
      answer = 1;
      break;
    case WM_COMMAND: answer = find_command(window, wParam); break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}
