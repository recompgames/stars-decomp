/* Decompiled code segment 3 (NE segment 3, selector 0x0018).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg03.c.
 *
 * The main program: start-up, the command line, the message loop with its keyboard shortcuts, the clean-up at the end, and the
 * About and ordering-information dialogs. */
#include <string.h>

#include "src/pane.h"

enum { YES = 1, NO = 0 };

/* ---- the About box and the ordering information ------------------------------------------------------------------------------------- */
enum { ID_ORDERING_INFO = 118, ID_VERSION = 1025, ID_CREDITS = 1055 };

/* format_version_string: write the version of the program, "Version 2.60i", into the text buffer.
 * Tag: 3:0x0c7a FUN_1010_0c7a, FAR CDECL (); near address of the text. */
DECOMP(3, 0x0c7a, format_version_string, FAR_CDECL)
uint16_t format_version_string(void)
{
  /* lint: leaf-frame-ok the original has no BP frame; it only pushes the values for _wsprintf */
  enum { MAJOR = 2, MINOR = 60, VERSION_FORMAT = 551 /* "Version %d.%02d%c" */ };
  push16('i');
  push16(MINOR);
  push16(MAJOR);
  const uint16_t format = CALL16(string_by_number, VERSION_FORMAT);
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(format), MK_FP(rt_ss, rt_sp));
  drop_words(3);
  return DS_TEXT_BUFFER;
}

/* The gray background of both dialogs. */
static void fill_background(uint16_t window, uint16_t dc, uint32_t rect) {
  GetClientRect(window, rect);
  FillRect(dc, rect, g_brush_btnface);
}
static uint16_t color_static_text(uint16_t dc, uint32_t control) {
  if ((uint16_t)(control >> 16) != CTLCOLOR_STATIC) return 0;
  SetBkColor(dc, g_color_btnface);
  return g_brush_btnface;
}

/* ORDERINFODLG: the dialog that tells how to order the game.
 * Tag: 3:0x0ec2 ORDERINFODLG, FAR PASCAL (window, message, wParam, lParam); 1 = handled, or a brush. */
DECOMP(3, 0x0ec2, ORDERINFODLG, FAR_PASCAL)
uint16_t ORDERINFODLG(uint16_t hwnd, uint16_t msg, uint16_t wParam, uint32_t lParam)
{
  FRAME_ENTER(8);
  uint16_t result = 0;
  if (msg == WM_ERASEBKGND) {
    fill_background(hwnd, wParam, bp_far(-8));
    result = 1;
  } else if (msg == WM_CTLCOLOR) {
    result = color_static_text(wParam, lParam);
  } else if (msg == WM_COMMAND && (wParam == IDOK || wParam == IDCANCEL)) {
    EndDialog(hwnd, 1);
    result = 1;
  }
  FRAME_LEAVE();
  return result;
}

/* The credits roll upwards: g_credits_first_line is the line at the top (negative: empty lines before the first one) and
 * g_credits_pixel_offset the part of it that has left the control. */
enum { CREDITS_TEXT = 624, CREDITS_LINES = 69, CREDITS_FIRST = -11, CREDITS_LAST = 70, CREDITS_SHOWN = 10, CREDITS_STEP = 2 };

static void roll_credits(uint16_t dialog)
{
  enum { RECT_AT = -12, FAR_BELOW = 1000, WHOLE_TEXT = 0xffff };
  const uint16_t control = GetDlgItem(dialog, ID_CREDITS);
  g_credits_pixel_offset += CREDITS_STEP;
  if ((int16_t)g_credits_pixel_offset >= (int16_t)g_text_line_height) {
    g_credits_pixel_offset = 0;
    g_credits_first_line++;
    if ((int16_t)g_credits_first_line > CREDITS_LAST) g_credits_first_line = (uint16_t)CREDITS_FIRST;
  }
  RectUA *rect = &BP_LOCAL(RectUA, RECT_AT);
  GetClientRect(control, bp_far(RECT_AT));
  const uint16_t dc = GetDC(control);
  SelectObject(dc, g_font_arial_bold_8pt);
  SetBkMode(dc, OPAQUE);
  SetBkColor(dc, g_color_btnface);
  SetTextColor(dc, g_color_btntext);
  IntersectClipRect(dc, 0, 0, rect->right, rect->bottom);
  rect->top = (int16_t)(rect->top - g_credits_pixel_offset);
  rect->bottom = (int16_t)(rect->top + g_text_line_height);
  for (int16_t line = (int16_t)g_credits_first_line; line < (int16_t)(g_credits_first_line + CREDITS_SHOWN) && line < CREDITS_LINES; line++) {
    if (line >= 0) {
      push16(WHOLE_TEXT);
      const uint16_t text = CALL16(string_by_number, (uint16_t)(line + CREDITS_TEXT));
      CALL(draw_text_in_rect, dc, bp_near(RECT_AT), text);
      drop_words(1);
    }
    OffsetRect(bp_far(RECT_AT), 0, (int16_t)g_text_line_height);
  }
  rect->bottom = FAR_BELOW;
  FillRect(dc, bp_far(RECT_AT), g_brush_btnface);
  SelectClipRgn(dc, 0);
  ReleaseDC(dialog, dc);
}

/* ABOUT: the About box with its rolling credits.
 * Tag: 3:0x0ca0 ABOUT, FAR PASCAL (window, message, wParam, lParam); 1 = handled, or a brush.
 * The device context of the credits is released with the handle of the dialog instead of the control's. */
DECOMP(3, 0x0ca0, ABOUT, FAR_PASCAL)
uint16_t ABOUT(uint16_t hwnd, uint16_t msg, uint16_t wParam, uint32_t lParam)
{
  enum { CREDITS_TIMER = 14, CREDITS_INTERVAL = 50 /* milliseconds */ };
  FRAME_ENTER_REGS(12, 2);
  uint16_t result = 0;
  if (msg == WM_ERASEBKGND) {
    fill_background(hwnd, wParam, bp_far(-12));
    result = 1;
  } else if (msg == WM_CTLCOLOR) {
    result = color_static_text(wParam, lParam);
  } else if (msg == WM_INITDIALOG) {
    g_credits_first_line = (uint16_t)CREDITS_FIRST;
    g_credits_pixel_offset = 0;
    const uint16_t control = GetDlgItem(hwnd, ID_VERSION);
    push16(control);
    const uint16_t version = CALL16(format_version_string);
    drop_words(1);
    SetWindowText(control, ds_far(version));
    g_timer_id = SetTimer(hwnd, CREDITS_TIMER, CREDITS_INTERVAL, 0);
    result = 1;
  } else if (msg == WM_COMMAND && (wParam == IDOK || wParam == IDCANCEL)) {
    KillTimer(hwnd, g_timer_id);
    g_timer_id = 0;
    EndDialog(hwnd, 1);
    result = 1;
  } else if (msg == WM_COMMAND && wParam == ID_ORDERING_INFO) {
    const uint32_t procedure = MakeProcInstance((uint32_t)FN_ORDERINFODLG, g_app_instance);
    DialogBox(g_app_instance, IDD_ORDERING, hwnd, procedure);
    FreeProcInstance(procedure);
  } else if (msg == WM_TIMER) {
    roll_credits(hwnd);
  }
  FRAME_LEAVE();
  return result;
}

/* ---- keyboard shortcuts -------------------------------------------------------------------------------------------------------------- */

/* filter_char_message: let + - and v work in the scanner wherever the focus is.
 * Tag: 3:0x0f3a FUN_1010_0f3a, FAR CDECL (window, character, lParam); 1 = the scanner got the character.
 * Not while the player types a message. */
DECOMP(3, 0x0f3a, filter_char_message, FAR_CDECL)
uint16_t filter_char_message(uint16_t hwnd, uint16_t ch, uint32_t lParam)
{
  FRAME_ENTER_REGS(0, 2);
  (void)hwnd;
  uint16_t handled = NO;
  if ((g_hwnd_map != 0 && (ch == '+' || ch == '-')) || ch == 'v' || ch == 'V') {
    const uint16_t focus = GetFocus();
    if (g_hwnd_message_window == 0 || focus != g_hwnd_msg_comment_edit) {
      SendMessage(g_hwnd_map, WM_CHAR, ch, lParam);
      handled = YES;
    }
  }
  FRAME_LEAVE();
  return handled;
}

enum { VK_COMMA = 188, VK_PERIOD = 190, VK_LEFT_BRACKET = 219, VK_RIGHT_BRACKET = 221 };
/* Switches of the toolbar: arguments of toolbar_set_item. The first six are the views. */
enum { SWITCH_SCANNER_RANGES = 7, SWITCH_MINEFIELDS = 8, SWITCH_FLEET_PATHS = 9, SWITCH_PLANET_NAMES = 11, SWITCH_SHIP_COUNTS = 17 };

static bool is_digit(uint16_t key) { return key >= '0' && key <= '9'; }
static bool is_scroll_key(uint16_t key) { return key == VK_DOWN || key == VK_UP || key == VK_HOME || key == VK_END; }
static bool is_shortcut(uint16_t key) {
  return key == VK_BACK || key == VK_DELETE || is_scroll_key(key) || is_digit(key) || key == VK_COMMA || key == VK_PERIOD ||
         key == VK_LEFT_BRACKET || key == VK_RIGHT_BRACKET;
}
/* Whether the control with the focus needs the keys itself. */
static bool uses_keyboard(uint16_t focus)
{
  enum { ID_DIALOG_TEXT = 267, ORDER_COMBOS = 3 };
  if (g_hwnd_message_window == 0) return false;
  if (g_hwnd_toolbar_maybe != 0 &&
      (focus == g_hwnd_toolbar_maybe || GetParent(focus) == g_hwnd_toolbar_maybe || GetParent(GetParent(focus)) == g_hwnd_toolbar_maybe)) return true;
  for (uint16_t n = 0; n < ORDER_COMBOS; n++) {
    if (focus == g_order_combos[n]) return true;
  }
  if (focus == g_fleet_composition_list || focus == g_production_list_box || focus == g_hwnd_msg_comment_edit || focus == g_hwnd_msg_recipient_combo ||
      focus == g_hwnd_text_control_a_maybe || focus == g_hwnd_msg_long_edit || focus == g_fleets_combo) return true;
  return g_hwnd_modeless_dialog != 0 && GetDlgItem(g_hwnd_modeless_dialog, ID_DIALOG_TEXT) == focus;
}

/* 1 to 6 choose what the planets show; 7, 8, 9 and 0 turn a layer of the map on or off. */
static void press_digit(uint16_t key)
{
  uint16_t item = (uint16_t)(key - '1');
  uint16_t on = YES;
  if (key >= '1' && key <= '6') {
    if ((g_view_flags & VIEW_MODE_MASK) == item) return;
  } else {
    if (key == '9') item = SWITCH_FLEET_PATHS;
    else if (key == '0') item = GetKeyState(VK_SHIFT) < 0 ? SWITCH_SHIP_COUNTS : SWITCH_PLANET_NAMES;
    else item = key == '7' ? SWITCH_SCANNER_RANGES : SWITCH_MINEFIELDS;
    on = toolbar_item_is_on(item) == 0;
  }
  CALL(toolbar_set_item, item, on);
  InvalidateRect(g_hwnd_toolbar_maybe, 0, 0);
}

/* Comma and period: the fleet flies slower or faster to the selected waypoint. */
static void change_warp(int16_t by)
{
  enum { FASTEST = 11, WRITE_BACK = 0xffff };
  const int16_t selected = (int16_t)g_selected_waypoint_index_maybe;
  if (g_selection_kind_maybe != KIND_FLEET || (selected <= 0 && (int16_t)g_waypoint_count_maybe <= 1)) return;
  const uint32_t list = MK_FP(g_waypoint_table_segment_maybe, g_waypoint_table);
  struct Waypoint *waypoint = FLEET_WAYPOINT(list, selected > 0 ? selected : 1);
  const int16_t warp = (int16_t)(((waypoint->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT) + by);
  if (warp < 0 || warp > FASTEST) return;
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_WARP_MASK) | (warp << WAYPOINT_WARP_SHIFT));
  CALL(fleet_record_io, WRITE_BACK, DS_CURRENT_FLEET);
  CALL(draw_pane, 0, PART_VALUES_ONLY | PART_COMPOSITION | PART_WAYPOINTS);
}

/* Escape closes the topmost of the tool windows. */
static bool escape_closes_window(void)
{
  if (g_hwnd_modeless_dialog != 0) {
    const uint16_t active = GetActiveWindow();
    if (active == g_hwnd_modeless_dialog) {
      DestroyWindow(active);
      return true;
    }
  }
  if (g_hwnd_popup_capture_maybe != 0) {
    SendMessage(g_hwnd_popup_capture_maybe, WM_LBUTTONUP, 0, 0);
    return true;
  }
  if (g_report_window != 0) {
    DestroyWindow(g_report_window);
    return true;
  }
  return false;
}

/* filter_key_message: the keyboard shortcuts of the main window.
 * Tag: 3:0x0f90 FUN_1010_0f90, FAR CDECL (window, message, key, lParam); 1 = handled, the message loop drops the message.
 * The message is WM_KEYDOWN or WM_KEYUP. Shift changes the mouse pointer over the scanner. */
DECOMP(3, 0x0f90, filter_key_message, FAR_CDECL)
uint16_t filter_key_message(uint16_t hwnd, uint16_t msg, uint16_t key, uint32_t lParam)
{
  enum { MOUSE_AT = -4, REPORT_KEY = 2, PREVIOUS_REPORT = 65534, NEXT_REPORT = 65535 };
  FRAME_ENTER_REGS(8, 2);
  (void)hwnd;
  uint16_t handled = YES;
  if (msg == WM_KEYDOWN && key == VK_ESCAPE && escape_closes_window()) goto done;
  if (msg == WM_KEYUP && g_hwnd_toolbar_maybe != 0 && (key == VK_ESCAPE || key == VK_RETURN)) {
    const uint16_t parent = GetParent(GetFocus());
    if (parent == g_hwnd_toolbar_maybe || GetParent(parent) == g_hwnd_toolbar_maybe) CALL(toolbar_zoom_update, key == VK_ESCAPE);
  }
  if (key == VK_SHIFT && g_hwnd_map != 0) {
    GetCursorPos(bp_far(MOUSE_AT));
    const uint16_t under_mouse = WindowFromPoint(BP_LOCAL(uint32_t, MOUSE_AT));
    if (under_mouse == g_hwnd_map) SendMessage(under_mouse, WM_SETCURSOR, under_mouse, 0);
  }
  handled = NO;
  if (msg != WM_KEYDOWN || !is_shortcut(key)) goto done;
  const uint16_t focus = GetFocus();
  if (uses_keyboard(focus) || (is_scroll_key(key) && focus == g_waypoint_list)) goto done;
  handled = YES;
  if (is_digit(key)) {
    press_digit(key);
  } else if (key == VK_BACK || key == VK_DELETE) {
    if (g_selection_kind_maybe == KIND_FLEET) CALL(delete_selected_waypoint, VK_BACK);
  } else if (is_scroll_key(key)) {
    SendMessage(g_hwnd_message_window, WM_KEYDOWN, key, lParam);
  } else if (key == VK_COMMA || key == VK_PERIOD) {
    change_warp(key == VK_COMMA ? -1 : 1);
  } else {
    CALL(report_click, 0, 0, REPORT_KEY, 0, key == VK_LEFT_BRACKET ? PREVIOUS_REPORT : NEXT_REPORT);
  }
done:
  FRAME_LEAVE();
  return handled;
}

/* ---- players and colours -------------------------------------------------------------------------------------------------------------- */

/* find_player_key_conflict: find a player who uses the serial number of another player on a different computer.
 * Tag: 3:0x04a2 FUN_1010_04a2, FAR CDECL (player); the number of the other player, -1 = none, or no valid serial number.
 * Only players whose key is already known to be bad are compared. */
DECOMP(3, 0x04a2, find_player_key_conflict, FAR_CDECL)
int16_t find_player_key_conflict(int16_t n)
{
  enum { BAD_KEY = 4 }; /* Player.turn_flags */
  FRAME_ENTER_REGS(8, 2);
  const struct OrdersKey *mine = orders_key((uint16_t)n);
  int16_t result = -1;
  if (CALL16(is_serial_number, ARG32(mine->key)) != 0) {
    for (int16_t other = 0; other < (int16_t)g_player_count; other++) {
      const struct OrdersKey *theirs = orders_key((uint16_t)other);
      if (other != n && (player_row((uint16_t)other)->turn_flags & BAD_KEY) != 0 && theirs->key == mine->key &&
          memcmp(theirs->proof, mine->proof, sizeof mine->proof) != 0) {
        result = other;
        break;
      }
    }
  }
  FRAME_LEAVE();
  return result;
}

static void release_brush(uint16_t brush) {
  if (brush != 0) CALL(release_color_brush, brush);
}
static uint16_t brush_of(uint32_t color) { return CALL16(get_color_brush, ARG32(color)); }
/* Give a color table entry of a bitmap resource the color of the button face. */
static void patch_bitmap_color(uint16_t resource, uint16_t at)
{
  if (resource == 0) return;
  const uint32_t bitmap = GlobalLock(resource);
  uint8_t *entry = FAR_AT(uint8_t, bitmap + at); /* blue, green, red */
  entry[2] = (uint8_t)g_color_btnface;
  entry[1] = (uint8_t)(g_color_btnface >> 8);
  entry[0] = (uint8_t)(g_color_btnface >> 16);
  GlobalUnlock(resource);
}

/* update_system_colors: take over the colours and sizes of Windows, at the start and whenever the user changes them.
 * Tag: 3:0x054c FUN_1010_054c, FAR CDECL (); always 1.
 * Two bitmaps with a gray background get the new background colour. */
DECOMP(3, 0x054c, update_system_colors, FAR_CDECL)
uint16_t update_system_colors(void)
{
  /* lint: leaf-frame-ok the original has no BP frame, it only saves DI and SI */
  enum { COLOR_BACKGROUND = 1, COLOR_WINDOW = 5, COLOR_WINDOWFRAME = 6, COLOR_WINDOWTEXT = 8, COLOR_BTNFACE = 15, COLOR_BTNSHADOW = 16, COLOR_BTNTEXT = 18, COLOR_BTNHIGHLIGHT = 20 };
  enum { SM_CYCAPTION = 4, SM_CXFRAME = 32, SM_CYFRAME = 33 };   enum { BACKGROUND_OF_437 = 1036, BACKGROUND_OF_TOOLBAR = 1052 };
  push16(0);
  push16(0);
  release_brush(g_brush_btnface);
  release_brush(g_brush_btnhighlight);
  release_brush(g_brush_btnshadow);
  release_brush(g_brush_btntext);
  release_brush(g_brush_windowtext);
  release_brush(g_brush_window);
  release_brush(g_brush_windowframe);
  release_brush(g_brush_background);
  g_brush_btnface = brush_of(g_color_btnface = GetSysColor(COLOR_BTNFACE));
  g_brush_btnhighlight = brush_of(g_color_btnhighlight = GetSysColor(COLOR_BTNHIGHLIGHT));
  g_brush_btnshadow = brush_of(g_color_btnshadow = GetSysColor(COLOR_BTNSHADOW));
  g_brush_btntext = brush_of(g_color_btntext = GetSysColor(COLOR_BTNTEXT));
  g_brush_windowframe = brush_of(GetSysColor(COLOR_WINDOWFRAME));
  g_brush_background = brush_of(GetSysColor(COLOR_BACKGROUND));
  g_brush_window = brush_of(g_color_window = GetSysColor(COLOR_WINDOW));
  g_brush_windowtext = brush_of(g_color_windowtext = GetSysColor(COLOR_WINDOWTEXT));
  g_caption_height = (uint16_t)GetSystemMetrics(SM_CYCAPTION);
  g_frame_width = (uint16_t)GetSystemMetrics(SM_CXFRAME);
  g_frame_height = (uint16_t)GetSystemMetrics(SM_CYFRAME);
  patch_bitmap_color(g_res_handle_437, BACKGROUND_OF_437);
  patch_bitmap_color(g_toolbar_glyph_dib, BACKGROUND_OF_TOOLBAR);
  const uint16_t screen = GetDC(0);
  const uint16_t bits = (uint16_t)GetDeviceCaps(screen, BITSPIXEL);
  g_screen_bits_per_pixel = (uint16_t)((uint32_t)bits * (uint16_t)GetDeviceCaps(screen, PLANES));
  ReleaseDC(0, screen);
  drop_words(2);
  return 1;
}

/* ---- the end of the program ---------------------------------------------------------------------------------------------------------- */
#define COUNT_OF(array) (sizeof(array) / sizeof(array)[0])

static void release_brushes(const uint16_t *brushes, uint16_t count) {
  for (uint16_t n = 0; n < count; n++) CALL(release_color_brush, brushes[n]);
}
static void delete_objects(const uint16_t *objects, uint16_t count) {
  for (uint16_t n = 0; n < count; n++) DeleteObject(objects[n]);
}
static void free_resource(uint16_t resource) {
  GlobalUnlock(resource);
  FreeResource(resource);
}

/* release_all_resources: give everything back to Windows: brushes, pens, fonts, bitmaps, cursors, icons, resources and memory.
 * The procedure instances of the report and the progress window (load_resources) are not freed.
 * Tag: 3:0x0766 FUN_1010_0766, FAR CDECL (); no result. */
DECOMP(3, 0x0766, release_all_resources, FAR_CDECL)
void release_all_resources(void)
{
  enum { MESSAGE_HEAP = 2, ORDER_HEAP = 4, SHIP_PICTURE_SHEETS = 5, PART_BITMAPS = 7 };
  FRAME_ENTER_REGS(2, 2);
  const uint16_t optional_brushes[] = {
    g_brush_btnface, g_brush_btnhighlight, g_brush_btnshadow, g_brush_btntext, g_brush_windowtext, g_brush_window, g_brush_windowframe,
    g_brush_background, g_brush_red, g_brush_dark_green, g_brush_dark_blue, g_brush_purple, g_brush_tooltip_bg,
    g_mineral_brushes[0], g_mineral_brushes[1], g_mineral_brushes[2], g_mineral_brushes[3], g_mineral_brushes[4]
  };
  for (uint16_t n = 0; n < COUNT_OF(optional_brushes); n++) release_brush(optional_brushes[n]);
  release_brushes(g_environment_brushes, 6);
  release_brushes(g_bar_brushes, 8);
  FreeProcInstance(g_fake_combo_proc_instance);
  FreeProcInstance(g_fake_ce_proc_instance);
  FreeProcInstance(g_fake_edit_proc_instance);
  FreeProcInstance(g_fake_list_proc_instance);
  FreeProcInstance(g_timer_proc);
  FreeProcInstance(g_browser_dlg_proc_instance);
  if (g_proc_instance_extra_maybe != 0) FreeProcInstance(g_proc_instance_extra_maybe);
  DeleteObject(g_region_huge);
  DeleteObject(g_region_tiny);
  SetCursor(LoadCursor(0, IDC_ARROW_ID));
  const uint16_t cursors[] = {
    g_cursor_scanner, g_cursor_open_grab, g_cursor_closed_grab, g_cursor_scanner_add, g_cursor_drop_part, g_cursor_carry_part,
    g_cursor_divider_vertical, g_cursor_divider_horizontal, g_cursor_divider_both, g_cursor_info_panel, g_cursor_hot_spot
  };
  for (uint16_t n = 0; n < COUNT_OF(cursors); n++) DestroyCursor(cursors[n]);
  const uint16_t bitmaps[] = {g_bitmap_scanner, g_bitmap_count_digits, g_bitmap_map_sprites, g_bitmap_info_panel_maybe};
  delete_objects(bitmaps, COUNT_OF(bitmaps));
  const uint16_t icons[] = {
    g_icon_idle, g_icon_no_player, g_icon_host_timer_running, g_icon_damaged, g_icon_torpedo_hit, g_icon_ships_lost,
    g_icons_torpedo[0], g_icons_torpedo[1], g_icons_torpedo[2], g_icons_torpedo[3]
  };
  for (uint16_t n = 0; n < COUNT_OF(icons); n++) DestroyIcon(icons[n]);
  free_resource(g_res_handle_70);
  free_resource(g_map_object_pictures);
  free_resource(g_toolbar_glyph_dib);
  free_resource(g_player_icon_sprites);
  free_resource(g_emblems);
  free_resource(g_small_emblems);
  DeleteObject(g_bitmap_res_77);
  DeleteObject(g_bitmap_msg_icons_mask);
  DeleteObject(g_bitmap_msg_icons);
  FreeResource(g_res_handle_437);
  for (uint16_t n = 0; n < SHIP_PICTURE_SHEETS; n++) {
    free_resource(g_ship_pictures[n]);
    free_resource(g_small_ship_pictures[n]);
  }
  for (uint16_t n = 0; n < PART_BITMAPS; n++) free_resource((&g_part_bitmaps)[n]);
  CALL(heap_free, ARG32(g_order_log), ORDER_HEAP);
  g_order_log = 0;
  CALL(heap_free, ARG32(g_message_buffer), MESSAGE_HEAP);
  g_message_buffer = 0;
  DeleteObject(g_palette);
  if (g_title_palette != 0) DeleteObject(g_title_palette);
  const uint16_t scanner_brushes[] = {
    g_brush_scanner_green, g_brush_scanner_yellow, g_brush_blue, g_brush_scanner_red, g_brush_yellow_unused, g_brush_dark_red
  };
  release_brushes(scanner_brushes, COUNT_OF(scanner_brushes));
  release_brush(g_brush_scan_range);
  const uint16_t other_brushes[] = {g_brush_light_gray, g_brush_gray, g_brush_yellow, g_brush_dark_yellow};
  release_brushes(other_brushes, COUNT_OF(other_brushes));
  const uint16_t objects[] = {
    g_brush_divider_drag, g_minefield_brushes[0], g_minefield_brushes[1], g_minefield_brushes[2], g_brush_pattern_0616, g_brush_pattern_061f,
    g_pen_green, g_pen_dark_green, g_pen_purple, g_pen_blue, g_pen_red, g_pen_gray_dotted, g_pen_dark_red
  };
  delete_objects(objects, COUNT_OF(objects));
  if (g_pen_scan_range != 0) DeleteObject(g_pen_scan_range);
  const uint16_t pens_and_fonts[] = {
    g_pen_dark_blue, g_pen_yellow, g_pen_dark_yellow, g_font_arial_10pt, g_font_arial_bold_10pt, g_font_arial_8pt, g_font_arial_bold_8pt,
    g_font_arial_italic_8pt, g_font_arial_bold_italic_8pt, g_font_arial_bold_8pt_rotated, g_font_arial_6pt, g_font_arial_7pt
  };
  delete_objects(pens_and_fonts, COUNT_OF(pens_and_fonts));
  for (uint16_t heap = 0; heap < GAME_HEAP_COUNT; heap++) CALL(heap_free_chain, ARG32((&NEAR_AT(uint32_ua, DS_HEAP_HEADS))[heap]));
  FRAME_LEAVE();
}

/* ---- the command line ----------------------------------------------------------------------------------------------------------------- */
enum { DS_PASSWORD_TEXT = 9568, PASSWORD_LENGTH = 15 };

static bool is_word_char(uint8_t c) { return c != 0 && c != ' '; }

/* read_batch_file_name: load the batch file named on the command line and take the game file of its first line.
 * Tag: 3:0x03e0 FUN_1010_03e0, FAR CDECL (); 1 = the name is in g_game_file_name, 0 = no such file, the name is empty.
 * The text stays in memory: g_file_text_ptr is the next line, g_file_text_end the end. The last character of a line, the CR, is cut
 * off, also when the only line has none. */
DECOMP(3, 0x03e0, read_batch_file_name, FAR_CDECL)
int16_t read_batch_file_name(void)
{
  enum { CATCH_BUFFER = -24, READ_SHARED = 32, TEXT_HEAP = 9 };
  FRAME_ENTER_REGS(24, 1);
  int16_t result = NO;
  g_catch_buffer = bp_near(CATCH_BUFFER);
  if (!CATCH_ERRORS(bp_near(CATCH_BUFFER))) {
    CALL(open_file_to_read, DS_GAME_FILE_NAME, READ_SHARED);
    push16(TEXT_HEAP);
    const uint16_t size = CALL16(crt_filelength, g_batch_file_handle_maybe);
    const uint32_t text = CALL(heap_alloc, size);
    drop_words(1);
    g_file_text_ptr = FP_OFF(text);
    g_file_text_ptr_segment_maybe = FP_SEG(text);
    CALL(read_file, ARG32(text), size);
    g_file_text_end = (uint16_t)(g_file_text_ptr + size);
    g_file_text_end_segment_maybe = g_file_text_ptr_segment_maybe;
    uint16_t to = DS_GAME_FILE_NAME;
    for (; *FAR_REC(uint8_t, g_file_text_ptr_segment_maybe, g_file_text_ptr) != '\n'; g_file_text_ptr++) {
      if (g_file_text_ptr == g_file_text_end && g_file_text_ptr_segment_maybe == g_file_text_end_segment_maybe) break;
      NEAR_AT(uint8_t, to++) = *FAR_REC(uint8_t, g_file_text_ptr_segment_maybe, g_file_text_ptr);
    }
    g_file_text_ptr++;
    NEAR_AT(uint8_t, to - 1) = 0;
    result = YES;
  }
  g_catch_buffer = 0;
  CALL(close_read_file);
  if (result == NO) NEAR_AT(uint8_t, DS_GAME_FILE_NAME) = 0;
  FRAME_LEAVE();
  return result;
}

/* The place in the command line that is read. */
struct CommandLine {
  uint16_t segment, at;
};
static uint8_t char_at(const struct CommandLine *line, uint16_t ahead) { return *FAR_REC(uint8_t, line->segment, (uint16_t)(line->at + ahead)); }
/* Copy a word of at most so many characters to a text in DGROUP. */
static void copy_word(struct CommandLine *line, uint16_t to, uint16_t most)
{
  uint16_t length = 0;
  for (; is_word_char(char_at(line, 0)) && length < most; line->at++) NEAR_AT(uint8_t, to + length++) = char_at(line, 0);
  NEAR_AT(uint8_t, to + length) = 0;
}
/* The same for the word after an option letter; the place is left at the last character of the word. */
static void copy_next_word(struct CommandLine *line, uint16_t to, uint16_t most)
{
  do line->at++; while (char_at(line, 0) == ' ');
  copy_word(line, to, most);
  line->at--;
}

enum { ANY_LENGTH = 0xffff };

static void read_option(struct CommandLine *line)
{
  enum { MOST_TURNS = 1000, TEN = 10 };
  enum { NO_HINT = 2 };            /* g_command_line_flags_maybe: no hint in the password question */
  enum { LEAVE_WINDOWS = 64 };     /* g_ui_flags_c_maybe */
  switch (char_at(line, 0)) {
  case 'A': case 'a': STARTUP_OPTIONS |= STARTUP_CREATE_GAME; break;
  case 'B': case 'b':
    copy_next_word(line, DS_GAME_FILE_NAME, ANY_LENGTH);
    if (CALL16(read_batch_file_name) != 0) STARTUP_OPTIONS |= STARTUP_BATCH | STARTUP_GENERATE | STARTUP_HAS_FILE | STARTUP_OPEN_FILE;
    break;
  case 'C': case 'c':
    if (NEAR_AT(uint8_t, DS_GAME_FILE_NAME) != 0) STARTUP_OPTIONS |= STARTUP_HAS_FILE;
    else STARTUP_OPTIONS &= (uint16_t)~STARTUP_HAS_FILE;
    break;
  case 'D': case 'd':
    for (line->at++; is_word_char(char_at(line, 0)); line->at++) {
      const uint8_t what = char_at(line, 0);
      if (what == 'p' || what == 'P') STARTUP_OPTIONS |= STARTUP_DUMP_PLANETS;
      else if (what == 'f' || what == 'F') STARTUP_OPTIONS |= STARTUP_DUMP_FLEETS;
      else if (what == 'm' || what == 'M') STARTUP_OPTIONS |= STARTUP_DUMP_UNIVERSE;
    }
    line->at--;
    break;
  case 'G': case 'g': {
    STARTUP_OPTIONS |= STARTUP_GENERATE;
    uint16_t turns = 0;
    for (; is_digit(char_at(line, 1)); line->at++) {
      if (turns < MOST_TURNS) turns = (uint16_t)(turns * TEN + char_at(line, 1) - '0');
      if (turns > MOST_TURNS) turns = MOST_TURNS;
    }
    if (turns > 0) g_cmdline_turn_count = (uint16_t)(turns - 1);
    break;
  }
  case 'H': case 'h': g_command_line_flags_maybe |= NO_HINT; break;
  case 'P': case 'p':
    copy_next_word(line, DS_PASSWORD_TEXT, PASSWORD_LENGTH);
    g_password_given = CALL(password_hash, DS_PASSWORD_TEXT);
    break;
  case 'T': case 't': STARTUP_OPTIONS |= STARTUP_WHEN_COMPLETE; break;
  case 'W': case 'w': STARTUP_OPTIONS |= STARTUP_WAIT; break;
  case 'X': case 'x': g_ui_flags_c_maybe |= LEAVE_WINDOWS; break;
  }
}

/* A word is the name of a game file, or option letters after a - or /. */
static void read_command_line(uint32_t text)
{
  struct CommandLine line = {FP_SEG(text), FP_OFF(text)};
  while (char_at(&line, 0) != 0) {
    while (char_at(&line, 0) == ' ') line.at++;
    if (char_at(&line, 0) != '-' && char_at(&line, 0) != '/') {
      copy_word(&line, DS_GAME_FILE_NAME, ANY_LENGTH);
      STARTUP_OPTIONS |= STARTUP_OPEN_FILE | STARTUP_HAS_FILE;
    } else {
      for (line.at++; is_word_char(char_at(&line, 0)); line.at++) read_option(&line);
    }
  }
}

/* ---- the program ---------------------------------------------------------------------------------------------------------------------- */

static bool is_accelerator(uint32_t message, uint16_t table) { return TranslateAccelerator(g_main_window, table, message) != 0; }

/* Get and handle messages until WM_QUIT. The title screen has other menu shortcuts and no keyboard shortcuts. */
static void run_message_loop(int16_t message_at)
{
  const uint32_t message = bp_far(message_at);
  const MSG16 *msg = &BP_LOCAL(MSG16, message_at);
  while (GetMessage(message, 0, 0, 0) != 0) {
    const bool title_shown = g_start_window != 0;
    if (title_shown ? is_accelerator(message, g_accel_table_alt) : IsIconic(g_main_window) == 0 && is_accelerator(message, g_accel_table_main)) continue;
    TranslateMessage(message);
    if (!title_shown) {
      if ((msg->message == WM_KEYDOWN || msg->message == WM_KEYUP) &&
          CALL16(filter_key_message, msg->hwnd, msg->message, msg->wParam, ARG32(msg->lParam)) != 0) continue;
      if (msg->message == WM_CHAR && CALL16(filter_char_message, msg->hwnd, msg->wParam, ARG32(msg->lParam)) != 0) continue;
    }
    DispatchMessage(message);
  }
}

/* WinMain: the program.
 * Tag: 3:0x0000 FUN_1010_0000, FAR PASCAL (instance, previous instance, command line, how to show the window); the exit code.
 * The game itself starts with a message to the main window, when the loop runs. */
DECOMP(3, 0x0000, WinMain, FAR_PASCAL)
uint16_t WinMain(uint16_t hInstance, uint16_t hPrevInstance, uint32_t lpCmdLine, uint16_t nCmdShow)
{
  enum { MESSAGE = -24, WM_START_GAME = 1124, CANNOT_INITIALIZE = 24, TUTORIAL_BYTES = 44, PENDING_BYTES = 10 };
  FRAME_ENTER_REGS(24, 2);
  uint16_t exit_code = 0;
  g_app_instance = hInstance;
  NEAR_AT(uint8_t, DS_GAME_FILE_NAME) = 0;
  STARTUP_OPTIONS = 0;
  memset(&g_tutorial_flags, 0, TUTORIAL_BYTES);
  memset(&g_host_pending_a_maybe, 0, PENDING_BYTES);
  g_host_pending_b_maybe = 1;
  if (hPrevInstance == 0 && CALL16(register_window_classes) == 0) goto fatal;
  const uint32_t now = GetTickCount();
  CALL(seed_random_from_time, ARG32(now));
  if (CALL16(load_resources) == 0) goto out;
  if (CALL16(update_system_colors) == 0 || CALL16(create_main_window, nCmdShow) == 0) goto fatal;
  read_command_line(lpCmdLine);
  PostMessage(g_main_window, WM_START_GAME, 0, 0);
  run_message_loop(MESSAGE);
  CALL(release_all_resources);
  exit_code = BP_LOCAL(MSG16, MESSAGE).wParam;
  goto out;
fatal:
  CALL(show_message, CANNOT_INITIALIZE, MB_ICONHAND);
out:
  FRAME_LEAVE();
  return exit_code;
}
