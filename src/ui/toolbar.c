/* Decompiled code segment 13 (NE segment 13, selector 0x0068): the toolbar of the main window and its tooltip.
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/ui/test_toolbar.c.
 * Near calls inside the segment are PUSH CS; CALL near, so they are far calls with a 4-byte return address. */
#include <string.h>

#include "src/pane.h"

/* The items of the toolbar. The first six pick what the planets show and are the values of the mode in g_view_flags. */
enum {
  TOOL_LAST_MODE = 5,
  TOOL_ADD_WAYPOINTS = 6,
  TOOL_SCANNER_RANGES = 7,
  TOOL_MINEFIELDS = 8,       /* a menu: the fields of whom */
  TOOL_FLEET_PATHS = 9,
  TOOL_IDLE_FLEETS = 10,
  TOOL_PLANET_NAMES = 11,
  TOOL_DESIGN_FILTER = 12,
  TOOL_DESIGN_MENU = 13,     /* the narrow button behind it: which designs */
  TOOL_ENEMY_FILTER = 14,
  TOOL_ENEMY_MENU = 15,      /* the narrow button behind it: which classes */
  TOOL_ZOOM = 16,            /* a menu */
  TOOL_SHIP_COUNTS = 17,
  GAP = -1, NARROW_GAP = -2, ZOOM_BOX = -3
};
/* The bar: the buttons are 28 pixels high and start 4 pixels from its corner. */
enum { BAR_MARGIN = 4, BUTTON_HEIGHT = 28, BAR_ITEMS = 29 };
/* The messages the windows of this segment send each other, and the timer of the tooltip. */
enum { SHOW_TOOLTIP = 1523 /* wParam 0 = after a while */, ZOOM_ENTERED = 1524, TOOLTIP_TIMER = 926, NO_TIMER = 0xffff, NO_ITEM = 0xffff };
enum { DS_TOOLTIP_CLASS = 522, DS_COMBO_CLASS = 6340, DS_TOOLTIP_PLACE = 10696 /* the item on the screen, a rectangle */, TOOLTIP_MARGIN = 3 };

/* The toolbar items in bar order (29 bytes at 13:0x0521). */
static const int8_t bar_items[BAR_ITEMS] = {0, 1, 2, 3, 4, TOOL_LAST_MODE, GAP, TOOL_ADD_WAYPOINTS, GAP, TOOL_SCANNER_RANGES, NARROW_GAP, ZOOM_BOX, GAP,
                                            TOOL_MINEFIELDS, GAP, TOOL_FLEET_PATHS, GAP, TOOL_PLANET_NAMES, TOOL_SHIP_COUNTS, GAP, TOOL_IDLE_FLEETS, GAP,
                                            TOOL_DESIGN_FILTER, TOOL_DESIGN_MENU, GAP, TOOL_ENEMY_FILTER, TOOL_ENEMY_MENU, GAP, TOOL_ZOOM};

/* toolbar_item_width: the width in pixels of a button, of a gap or of the zoom box, which is wider with a large font.
 * Tag: 13:0x08b0 FUN_1060_08b0, FAR CDECL (item); AX = the width. */
DECOMP(13, 0x08b0, toolbar_item_width, FAR_CDECL)
uint16_t toolbar_item_width(int16_t item)
{
  enum { BUTTON = 29, MENU_BUTTON = 11, LARGE_FONT = 16 };
  switch (item) {
    case TOOL_DESIGN_MENU:
    case TOOL_ENEMY_MENU: return MENU_BUTTON;
    case GAP: return 6;
    case NARROW_GAP: return 2;
    case ZOOM_BOX: return (int16_t)g_text_line_height < LARGE_FONT ? 60 : 70;
    default: return item >= 0 ? BUTTON : 0;
  }
}

/* The bit of g_view_flags that a tool switches, 0 = it does not switch one. */
static uint16_t view_bit(uint16_t item)
{
  switch (item) {
    case TOOL_ADD_WAYPOINTS: return VIEW_ADDING_WAYPOINTS;
    case TOOL_SCANNER_RANGES: return VIEW_SCANNER_RANGES;
    case TOOL_FLEET_PATHS: return VIEW_FLEET_PATHS;
    case TOOL_IDLE_FLEETS: return VIEW_IDLE_FLEETS_ONLY;
    case TOOL_PLANET_NAMES: return VIEW_PLANET_NAMES;
    case TOOL_DESIGN_FILTER: return VIEW_DESIGN_FILTER;
    case TOOL_ENEMY_FILTER: return VIEW_ENEMY_CLASS_FILTER;
    case TOOL_SHIP_COUNTS: return VIEW_SHIP_COUNTS;
    default: return 0;
  }
}

enum { ALL_MINEFIELDS = 15, MINEFIELD_SETS = 4 };

/* toolbar_item_is_on: is a toolbar item switched on? The minefields only count as on when those of everybody are shown.
 * Tag: 13:0x0902 FUN_1060_0902, FAR CDECL (item); AX = 1 or 0. */
DECOMP(13, 0x0902, toolbar_item_is_on, FAR_CDECL)
uint16_t toolbar_item_is_on(uint16_t item)
{
  if (item <= TOOL_LAST_MODE) return (g_view_flags & VIEW_MODE_MASK) == item;
  if (item == TOOL_MINEFIELDS) return (g_view_flags & VIEW_MINEFIELDS) != 0 && g_map_set_mask == ALL_MINEFIELDS;
  return (g_view_flags & view_bit(item)) != 0;
}

/* toolbar_hit_test: which item is under a point of the bar? The point becomes the upper left corner of the item.
 * Tag: 13:0x0844 FUN_1060_0844, FAR CDECL (point: near pointer); AX = the item or gap, -1 when nothing is there. */
DECOMP(13, 0x0844, toolbar_hit_test, FAR_CDECL)
int16_t toolbar_hit_test(uint16_t point_at)
{
  enum { FRAME = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  PointUA *point = &NEAR_AT(PointUA, point_at);
  int16_t hit = GAP;
  if (point->x >= BAR_MARGIN && point->y >= BAR_MARGIN && point->y < BAR_MARGIN + BUTTON_HEIGHT) {
    int16_t left = BAR_MARGIN;
    for (uint16_t i = 0; i < BAR_ITEMS; i++) {
      int16_t right = (int16_t)(left + toolbar_item_width(bar_items[i]));
      if (right > point->x) {
        *point = (PointUA){left, BAR_MARGIN};
        hit = bar_items[i];
        break;
      }
      left = right;
    }
  }
  FRAME_LEAVE();
  return hit;
}

/* toolbar_paint_button: draw a button of the bar with its picture; pressed moves the picture by that many pixels (2: the mouse is down on a tool that is on).
 * Tag: 13:0x05a4 FUN_1060_05a4, FAR CDECL (dc, x, y, item, pressed). */
DECOMP(13, 0x05a4, toolbar_paint_button, FAR_CDECL)
void toolbar_paint_button(uint16_t dc, uint16_t x, uint16_t y, uint16_t item, uint16_t pressed)
{
  enum { FRAME = 22, GLYPH = 24, GLYPH_ROWS = 23, NARROW_GLYPH = 7, SIDE = BUTTON_HEIGHT - 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t width = (int16_t)toolbar_item_width((int16_t)item), inner = (int16_t)(width - 4);
  int16_t left = (int16_t)x, top = (int16_t)y, right = (int16_t)(x + width);
  int16_t bottom = (int16_t)(y + BUTTON_HEIGHT);
  uint16_t glyph_width = width < GLYPH ? NARROW_GLYPH : GLYPH;
  uint16_t upper = pressed != 0 ? g_brush_btnshadow : g_brush_btnhighlight;
  uint16_t lower = pressed != 0 ? g_brush_btnhighlight : g_brush_btnshadow;

  SelectObject(dc, upper);
  fill_box(dc, (int16_t)(left + 2), top, inner, 1);
  fill_box(dc, left, (int16_t)(top + 2), 1, SIDE);
  fill_box(dc, (int16_t)(left + 1), (int16_t)(top + 1), 1, 1);
  fill_box(dc, (int16_t)(left + 1), (int16_t)(bottom - 2), 1, 1);
  SelectObject(dc, lower);
  fill_box(dc, (int16_t)(left + 2), (int16_t)(bottom - 1), inner, 1);
  fill_box(dc, (int16_t)(right - 1), (int16_t)(top + 2), 1, SIDE);
  fill_box(dc, (int16_t)(right - 2), (int16_t)(top + 1), 1, 1);
  fill_box(dc, (int16_t)(right - 2), (int16_t)(bottom - 2), 1, 1);
  SelectObject(dc, g_brush_btnface);
  fill_box(dc, (int16_t)(left + 2), (int16_t)(top + 1), inner, 1);
  fill_box(dc, (int16_t)(left + 1), (int16_t)(top + 2), 1, SIDE);
  if (pressed != 0) {
    fill_box(dc, (int16_t)(left + 2), (int16_t)(top + 2), inner, (int16_t)pressed);
    fill_box(dc, (int16_t)(left + 2), (int16_t)(top + 2), (int16_t)pressed, SIDE);
    if (pressed == 1) {
      fill_box(dc, (int16_t)(left + 2), (int16_t)(bottom - 2), inner, 1);
      fill_box(dc, (int16_t)(right - 2), (int16_t)(top + 2), 1, SIDE);
    }
  } else {
    fill_box(dc, (int16_t)(left + 2), (int16_t)(bottom - 3), inner, 2);
    fill_box(dc, (int16_t)(right - 3), (int16_t)(top + 2), 2, SIDE);
  }
  CALL(draw_bitmap, dc, (uint16_t)(pressed + x + 2), (uint16_t)(pressed + y + 2), glyph_width, GLYPH_ROWS, g_toolbar_glyph_dib, (uint16_t)(item * GLYPH), 0,
       glyph_width, GLYPH_ROWS, ARG32(SRCCOPY));
  if ((int16_t)pressed > 1) {
    SelectObject(dc, g_brush_btnhighlight);
    fill_box(dc, (int16_t)(right - 2), (int16_t)(bottom - 2), 1, 1);
  }
  FRAME_LEAVE();
}

/* toolbar_paint_bar: draw every button of the bar.
 * Tag: 13:0x053e FUN_1060_053e, FAR CDECL (dc, rectangle: not used). */
DECOMP(13, 0x053e, toolbar_paint_bar, FAR_CDECL)
void toolbar_paint_bar(uint16_t dc, uint16_t rect)
{
  enum { FRAME = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  (void)rect;
  SelectPalette(dc, g_palette, 0);
  RealizePalette(dc);
  uint16_t x = BAR_MARGIN;
  for (uint16_t i = 0; i < BAR_ITEMS; i++) {
    int16_t item = bar_items[i];
    if (item >= 0) CALL(toolbar_paint_button, dc, x, BAR_MARGIN, (uint16_t)item, toolbar_item_is_on((uint16_t)item));
    x = (uint16_t)(x + toolbar_item_width(item));
  }
  FRAME_LEAVE();
}

/* The number in the text buffer, with or without a percent sign behind it; 0 when it is something else. */
static uint16_t typed_percentage(void)
{
  const uint8_t *text = LINN(DS_TEXT_BUFFER);
  uint16_t percent = 0;
  for (; *text >= '0' && *text <= '9'; text++) percent = (uint16_t)(percent * 10 + *text - '0');
  return *text == 0 || *text == '%' ? percent : 0;
}

/* toolbar_scanner_percent_update: the box for the range of the scanners: take the percentage that was typed (keep 0) or show the present one again, keep it in
 * 3 to 100 and redraw the map when it is new. A new percentage switches the scanner ranges on.
 * Tag: 13:0x0fb8 FUN_1060_0fb8, FAR CDECL (keep: 0 = read the box). */
DECOMP(13, 0x0fb8, toolbar_scanner_percent_update, FAR_CDECL)
void toolbar_scanner_percent_update(uint16_t keep)
{
  enum { TEXT_LENGTH = 20, LEAST = 3, MOST = 100, LIST_STEP = 10 };
  FRAME_ENTER_REGS(0, 2);
  g_program_flags_e |= FLAG_E_VIEW_CHANGED;
  int16_t percent = (int16_t)g_scanner_percent;
  if (keep == 0) {
    GetWindowText(g_hwnd_scanner_percent_combo, ds_far(DS_TEXT_BUFFER), TEXT_LENGTH);
    percent = (int16_t)typed_percentage();
  }
  if (percent < LEAST) percent = LEAST;
  if (percent > MOST) percent = MOST;
  SendMessage(g_hwnd_scanner_percent_combo, CB_SETCURSEL, (uint16_t)((MOST - percent) / LIST_STEP), 0);
  print_int(ds_far(DS_TEXT_BUFFER), g_fmt_percent, (uint16_t)percent);
  SetWindowText(g_hwnd_scanner_percent_combo, ds_far(DS_TEXT_BUFFER));
  if ((int16_t)g_scanner_percent != percent) {
    g_scanner_percent = (uint16_t)percent;
    if ((g_view_flags & VIEW_SCANNER_RANGES) == 0) InvalidateRect(g_hwnd_toolbar, 0, 1);
    g_view_flags |= VIEW_SCANNER_RANGES;
    InvalidateRect(g_hwnd_map, 0, 1);
  }
  SetFocus(g_main_window);
  FRAME_LEAVE();
}

/* A menu that a tool opens, as popup_menu_choose takes it: a near pointer to the text and a dword (1 = checked) for each entry, both in the frame. */
struct ToolMenu { int16_t texts_at, checks_at, point_at; uint16_t count; };
enum { ALL_TEXT = 1260, FILTER_FIRST = 4 /* the first entry behind All, Invert, None and the line */, NOT_CHOSEN = -1 };

static void add_entry(struct ToolMenu *menu, uint16_t text, uint16_t checked)
{
  BP_LOCAL(uint32_ua, menu->checks_at + menu->count * 4) = checked;
  BP_LOCAL(uint16_ua, menu->texts_at + menu->count * 2) = text;
  menu->count++;
}
static void add_string(struct ToolMenu *menu, uint16_t number, uint16_t text, uint16_t checked)
{
  add_entry(menu, text, checked);
  CALL(load_string_near, number, text);
}
static void add_line(struct ToolMenu *menu, uint16_t text)
{
  NEAR_AT(uint8_t, text) = 0xff;
  NEAR_AT(uint8_t, text + 1) = 0;
  add_entry(menu, text, 0);
}
/* "All", "Invert" and "None" and a line. */
static void add_filter_entries(struct ToolMenu *menu, uint16_t texts, uint16_t line)
{
  enum { TEXT_SIZE = 20 };
  for (uint16_t i = 0; i < FILTER_FIRST - 1; i++) add_string(menu, (uint16_t)(ALL_TEXT + i), (uint16_t)(texts + i * TEXT_SIZE), 0);
  add_line(menu, line);
}
/* The number of the entry that is chosen, or NOT_CHOSEN. */
static int16_t choose(const struct ToolMenu *menu)
{
  enum { CHECKS_IN_LIST = 0xfffe };
  GetCursorPos(bp_far(menu->point_at));
  ScreenToClient(g_hwnd_toolbar, bp_far(menu->point_at));
  return CALLS(popup_menu_choose, g_hwnd_toolbar, ARG32(BP_LOCAL(uint32_ua, menu->point_at)), menu->count, bp_near(menu->checks_at),
               bp_near(menu->texts_at), CHECKS_IN_LIST, 0);
}
/* After a choice in the menu of a filter: the filter goes on when `chosen` is not empty. Is it on now? */
static bool filter_is_on(uint16_t bit, uint16_t chosen)
{
  if ((g_view_flags & bit) == 0 && chosen != 0) {
    g_view_flags |= bit;
    InvalidateRect(g_hwnd_toolbar, 0, 1);
  }
  return (g_view_flags & bit) != 0;
}

/* The processor takes a shift count modulo 32. */
static uint16_t shift_count(int16_t n) { return (uint16_t)n % 32; }

/* The menu of the minefields: All, None and one for each set of owners. Did the map change? */
static bool choose_minefields(void)
{
  enum { ALL_FIELDS_TEXT = 1263, NO_FIELDS_TEXT = 1264, FIRST_SET_TEXT = 1265, TEXT_SIZE = 30, DS_FIRST_TEXTS = DS_TEXT_BUFFER + 160, DS_LINE = DS_TEXT_BUFFER + 250,
         ALL = 0, FIRST_SET = 3 };
  struct ToolMenu menu = {-38, -86, -14, 0};
  if ((g_view_flags & VIEW_MINEFIELDS) == 0) g_map_set_mask = 0;
  add_string(&menu, ALL_FIELDS_TEXT, DS_FIRST_TEXTS, g_map_set_mask == ALL_MINEFIELDS);
  add_string(&menu, NO_FIELDS_TEXT, DS_FIRST_TEXTS + TEXT_SIZE, g_map_set_mask == 0);
  add_line(&menu, DS_LINE);
  for (uint16_t set = 0; set < MINEFIELD_SETS; set++) {
    add_string(&menu, (uint16_t)(FIRST_SET_TEXT + set), (uint16_t)(DS_TEXT_BUFFER + set * TEXT_SIZE), g_map_set_mask >> set & 1);
  }
  int16_t choice = choose(&menu);
  if (choice == NOT_CHOSEN) return false;
  if (choice >= FIRST_SET) g_map_set_mask ^= (uint16_t)(1u << shift_count(choice - FIRST_SET));
  else g_map_set_mask = choice == ALL ? ALL_MINEFIELDS : 0;
  if (g_map_set_mask != 0) g_view_flags |= VIEW_MINEFIELDS;
  else g_view_flags &= (uint16_t)~VIEW_MINEFIELDS;
  InvalidateRect(g_hwnd_toolbar, 0, 1);
  return true;
}

static bool design_in_use(uint16_t design) { return (own_ship_design(design)->flags & DESIGN_FLAG_FREE) == 0; }

/* The menu of the own designs. Did the map change? */
static bool choose_designs(void)
{
  enum { ALL_DESIGNS = 0xffff, DS_LINE = DS_TEXT_BUFFER + 200, ALL = 0, INVERT = 1 };
  struct ToolMenu menu = {-54, -134, -14, 0};
  add_filter_entries(&menu, DS_TEXT_BUFFER, DS_LINE);
  for (uint16_t design = 0; design < SHIP_DESIGNS_PER_PLAYER; design++) {
    uint16_t name = (uint16_t)(DS_DEFAULT_SHIP_DESIGNS + design * sizeof(struct ShipDesign) + offsetof(struct ShipDesign, name));
    if (design_in_use(design)) add_entry(&menu, name, g_filter_own_designs >> design & 1);
  }
  int16_t choice = choose(&menu);
  if (choice == NOT_CHOSEN) return false;
  uint16_t changed = ALL_DESIGNS;
  if (choice >= FILTER_FIRST) {
    uint16_t design = 0;
    for (int16_t left = (int16_t)(choice - FILTER_FIRST); design < SHIP_DESIGNS_PER_PLAYER; design++) {
      if (design_in_use(design) && --left < 0) break;
    }
    changed = (uint16_t)(1u << design);
    g_filter_own_designs ^= changed;
  } else if (choice == INVERT) {
    g_filter_own_designs = (uint16_t)~g_filter_own_designs;
  } else {
    g_filter_own_designs = choice == ALL ? ALL_DESIGNS : 0;
  }
  return filter_is_on(VIEW_DESIGN_FILTER, g_filter_own_designs & changed);
}

/* The menu of the classes of enemy ships. Did the map change? */
static bool choose_enemy_classes(void)
{
  enum { CLASSES = 8, ALL_CLASSES = 255, FIRST_CLASS_TEXT = 377, TEXT_SIZE = 20, DS_FIRST_TEXTS = DS_TEXT_BUFFER + 160, DS_LINE = DS_TEXT_BUFFER + 250,
         ALL = 0, INVERT = 1 };
  struct ToolMenu menu = {-36, -84, -12, 0};
  add_filter_entries(&menu, DS_FIRST_TEXTS, DS_LINE);
  for (uint16_t i = 0; i < CLASSES; i++) {
    add_string(&menu, (uint16_t)(FIRST_CLASS_TEXT + i), (uint16_t)(DS_TEXT_BUFFER + i * TEXT_SIZE), g_filter_enemy_classes >> i & 1);
  }
  int16_t choice = choose(&menu);
  if (choice == NOT_CHOSEN) return false;
  uint16_t changed = 0xffff;
  if (choice >= FILTER_FIRST) {
    changed = (uint16_t)(1u << shift_count(choice - FILTER_FIRST));
    g_filter_enemy_classes ^= changed;
  } else if (choice == INVERT) {
    g_filter_enemy_classes ^= ALL_CLASSES;
  } else {
    g_filter_enemy_classes = choice == ALL ? ALL_CLASSES : 0;
  }
  return filter_is_on(VIEW_ENEMY_CLASS_FILTER, g_filter_enemy_classes & changed);
}

/* The menu of the zoom: the main window carries the choice out, as from its own menu. */
static void choose_zoom(void)
{
  enum { ZOOMS = 9, TEXT_SIZE = 8, PRESET_OF_FIRST = -4 };
  static const uint16_t percentages[ZOOMS] = {25, 38, 50, 75, 100, 125, 150, 200, 400}; /* 13:0x050f */
  struct ToolMenu menu = {-30, -66, -12, 0};
  for (uint16_t i = 0; i < ZOOMS; i++) {
    uint16_t text = (uint16_t)(DS_TEXT_BUFFER + i * TEXT_SIZE);
    add_entry(&menu, text, (int16_t)(g_zoom_preset - i) == PRESET_OF_FIRST);
    print_int(ds_far(text), g_fmt_percent, percentages[i]);
  }
  int16_t choice = choose(&menu);
  if (choice != NOT_CHOSEN) CALL(frame_on_command, g_main_window, (uint16_t)(IDM_VIEW_ZOOM_25 + choice));
}

/* Does what the item is for. Did the map change? */
static bool use_tool(uint16_t item, uint16_t on)
{
  enum { OTHER_VIEW_BITS = 0x3fff & ~VIEW_MODE_MASK };
  if (item <= TOOL_LAST_MODE) {
    if (on != 0) g_view_flags = (uint16_t)((g_view_flags & OTHER_VIEW_BITS) + item);
    return on != 0;
  }
  switch (item) {
    case TOOL_MINEFIELDS: return choose_minefields();
    case TOOL_DESIGN_MENU: return choose_designs();
    case TOOL_ENEMY_MENU: return choose_enemy_classes();
    case TOOL_ZOOM: choose_zoom(); return false;
    default: break;
  }
  uint16_t bit = view_bit(item);
  if (on != 0) g_view_flags |= bit;
  else g_view_flags &= (uint16_t)~bit;
  return bit != 0;
}

/* toolbar_set_item: switch a toolbar item on or off, or open its menu, and redraw the map.
 * Tag: 13:0x09ae FUN_1060_09ae, FAR CDECL (item, on). */
DECOMP(13, 0x09ae, toolbar_set_item, FAR_CDECL)
void toolbar_set_item(uint16_t item, uint16_t on)
{
  enum { FRAME = 134 };
  FRAME_ENTER_REGS(FRAME, 2);
  g_program_flags_e |= FLAG_E_VIEW_CHANGED;
  if (use_tool(item, on)) {
    if (item != TOOL_ADD_WAYPOINTS) InvalidateRect(g_hwnd_map, 0, 1);
    if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) CALL(next_tutorial_step);
  }
  FRAME_LEAVE();
}

/* tooltip_update: show the tooltip of a string for an item of the screen, or take it away (text below 0 or no rectangle). It comes at once
 * when another one was there less than 0.4 seconds ago, else after a while.
 * Tag: 13:0x109e FUN_1060_109e, FAR CDECL (string number, rectangle on the screen: near pointer). */
DECOMP(13, 0x109e, tooltip_update, FAR_CDECL)
void tooltip_update(uint16_t text, uint16_t rect)
{
  enum { FRAME = 8, ANY_PLACE = 100, SOON_AFTER = 400, KEEP_PLACE = SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE };
  FRAME_ENTER_REGS(FRAME, 2);
  bool visible = g_hwnd_tooltip != 0 && IsWindowVisible(g_hwnd_tooltip) != 0;
  if ((int16_t)text < 0 || rect == 0) {
    if (g_hwnd_tooltip != 0) DestroyWindow(g_hwnd_tooltip);
    if (visible) g_tooltip_hide_tick = GetTickCount();
  } else if (text != g_tooltip_item_id || EqualRect(ds_far(rect), ds_far(DS_TOOLTIP_PLACE)) == 0) {
    g_tooltip_item_id = text;
    uint16_t length = load_value(text);
    NEAR_AT(RectUA, DS_TOOLTIP_PLACE) = NEAR_AT(RectUA, rect);
    uint16_t dc = GetDC(0);
    uint16_t old_font = SelectObject(dc, g_font_arial_8pt);
    g_tooltip_width = (uint16_t)text_width(dc, DS_TEXT_BUFFER, length);
    SelectObject(dc, old_font);
    ReleaseDC(0, dc);
    int16_t width = (int16_t)(g_tooltip_width + 2 * TOOLTIP_MARGIN), height = (int16_t)(g_text_line_height + 2 * TOOLTIP_MARGIN);
    if (g_hwnd_tooltip == 0) {
      CreateWindow(ds_far(DS_TOOLTIP_CLASS), 0, WS_POPUP, ANY_PLACE, ANY_PLACE, width, height, g_hwnd_toolbar, 0, g_app_instance, 0);
    } else {
      InvalidateRect(g_hwnd_tooltip, 0, 1);
    }
    SetWindowPos(g_hwnd_tooltip, HWND_TOPMOST, 0, 0, width, height, KEEP_PLACE);
    bool at_once = GetTickCount() <= g_tooltip_hide_tick + SOON_AFTER || visible;
    const uint16_t show[] = {g_hwnd_tooltip, SHOW_TOOLTIP, at_once, 0, 0};
    rt_call_far((uint32_t)FN_TOOLTIPWNDPROC, FAR_PASCAL, show, 5);
  }
  FRAME_LEAVE();
}

enum { TIP_PAINT_AT = -48, TIP_CLIENT_AT = -16, TIP_CURSOR_AT = -8 }; /* in the frame of TOOLTIPWNDPROC */

static void stop_tooltip_timer(uint16_t window)
{
  if (g_tooltip_timer != NO_TIMER) KillTimer(window, g_tooltip_timer);
}
static void start_tooltip_timer(uint16_t window, uint16_t milliseconds)
{
  stop_tooltip_timer(window);
  g_tooltip_timer = SetTimer(window, TOOLTIP_TIMER, milliseconds, 0) != 0 ? TOOLTIP_TIMER : NO_TIMER;
}

static void paint_tooltip(uint16_t window)
{
  uint16_t dc = BeginPaint(window, bp_far(TIP_PAINT_AT));
  GetClientRect(window, bp_far(TIP_CLIENT_AT));
  FrameRect(dc, bp_far(TIP_CLIENT_AT), g_brush_windowframe);
  use_plain(dc);
  uint16_t length = load_value(g_tooltip_item_id);
  int16_t old_mode = SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, g_color_windowtext);
  ExtTextOut(dc, TOOLTIP_MARGIN, TOOLTIP_MARGIN, 0, 0, ds_far(DS_TEXT_BUFFER), length, 0);
  SetBkMode(dc, old_mode);
  EndPaint(window, bp_far(TIP_PAINT_AT));
}

/* Shows the tooltip under the mouse, or checks one that is there: it goes when the mouse leaves the item, or after ten seconds. */
static void show_tooltip(uint16_t window, bool tick)
{
  enum { LONGEST = 10000, CHECK_AFTER = 50, FROM_RIGHT = 5, SHOW_THERE = SWP_NOOWNERZORDER | SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOSIZE };
  bool visible = tick && IsWindowVisible(window) != 0;
  uint32_t now = GetTickCount();
  if (visible) g_tooltip_hide_tick = now;
  else g_tooltip_last_move_tick = now;
  GetCursorPos(bp_far(TIP_CURSOR_AT));
  bool stays = PtInRect(ds_far(DS_TOOLTIP_PLACE), BP_LOCAL(uint32_ua, TIP_CURSOR_AT)) != 0;
  if (visible && stays && g_tooltip_last_move_tick + LONGEST >= g_tooltip_hide_tick) return;
  if (visible || !stays) {
    DestroyWindow(window);
    return;
  }
  ScreenToClient(g_main_window, bp_far(TIP_CURSOR_AT));
  PointUA *cursor = &BP_LOCAL(PointUA, TIP_CURSOR_AT);
  if ((int16_t)(cursor->x + g_tooltip_width) > (int16_t)g_client_width) cursor->x = (int16_t)(g_client_width - g_tooltip_width - FROM_RIGHT);
  ClientToScreen(g_main_window, bp_far(TIP_CURSOR_AT));
  int16_t below = (int16_t)((int16_t)(g_text_line_height * 3) / 2);
  SetWindowPos(window, HWND_TOPMOST, cursor->x, (int16_t)(below + cursor->y), 0, 0, SHOW_THERE);
  UpdateWindow(window);
  start_tooltip_timer(window, CHECK_AFTER);
}

/* TOOLTIPWNDPROC: the window procedure of the tooltip. SHOW_TOOLTIP with wParam 0 waits 0.7 seconds first; a click or a move of the mouse on
 * the tooltip takes it away.
 * Tag: 13:0x1224, FAR PASCAL (window, message, wParam, lParam); DX:AX = the result. */
DECOMP(13, 0x1224, TOOLTIPWNDPROC, FAR_PASCAL)
uint32_t TOOLTIPWNDPROC(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 48, SHOW_AFTER = 700 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t result = 0;
  switch (message) {
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(TIP_CLIENT_AT));
      FillRect(wParam, bp_far(TIP_CLIENT_AT), g_brush_tooltip_bg);
      result = 1;
      break;
    case WM_PAINT:
      paint_tooltip(window);
      break;
    case WM_CREATE:
      g_hwnd_tooltip = window;
      result = DefWindowProc(window, message, wParam, lParam);
      break;
    case WM_DESTROY:
      g_hwnd_tooltip = 0;
      stop_tooltip_timer(window);
      g_tooltip_timer = NO_TIMER;
      g_tooltip_item_id = NO_ITEM;
      result = DefWindowProc(window, message, wParam, lParam);
      break;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
      DestroyWindow(window);
      break;
    case SHOW_TOOLTIP:
      if (wParam != 0) show_tooltip(window, false);
      else start_tooltip_timer(window, SHOW_AFTER);
      break;
    default:
      if (message == WM_TIMER && wParam == TOOLTIP_TIMER) show_tooltip(window, true);
      else result = DefWindowProc(window, message, wParam, lParam);
  }
  FRAME_LEAVE();
  return result;
}

/* The zoom box and its edit control show their mouse messages to the toolbar first, for the tooltip. */
static uint32_t pass_to_control(uint32_t procedure, uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  if (message == WM_MOUSEMOVE) {
    const uint16_t words[] = {window, message, wParam, FP_SEG(lParam), FP_OFF(lParam)};
    rt_call_far((uint32_t)FN_TBWNDPROC, FAR_PASCAL, words, 5);
  } else if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) {
    CALL(tooltip_update, NO_ITEM, 0);
  }
  return CallWindowProc(procedure, window, message, wParam, lParam);
}

/* FAKECOMBOPROC: the window procedure in front of that of the zoom box.
 * Tag: 13:0x14bc, FAR PASCAL (window, message, wParam, lParam); DX:AX = the result. */
DECOMP(13, 0x14bc, FAKECOMBOPROC, FAR_PASCAL)
uint32_t FAKECOMBOPROC(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  FRAME_ENTER(0);
  uint32_t result = pass_to_control(g_combo_old_wndproc, window, message, wParam, lParam);
  FRAME_LEAVE();
  return result;
}

/* FAKECEPROC: the window procedure in front of that of the edit control in the zoom box.
 * Tag: 13:0x1508, FAR PASCAL (window, message, wParam, lParam); DX:AX = the result. */
DECOMP(13, 0x1508, FAKECEPROC, FAR_PASCAL)
uint32_t FAKECEPROC(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  FRAME_ENTER(0);
  uint32_t result = pass_to_control(g_edit_old_wndproc, window, message, wParam, lParam);
  FRAME_LEAVE();
  return result;
}

/* In the frame of TBWNDPROC. */
enum { BAR_PAINT_AT = -62, BAR_RECT_AT = -30, BAR_ITEM_AT = -22 /* the corner of the item */, BAR_MOUSE_AT = -18, BAR_INSIDE_AT = -2 };

static void create_zoom_box(uint16_t window, int16_t x, uint16_t width)
{
  enum { LINES = 11, FULL = 100, STEP = 10, NOT_LISTED = 0xffff, INNER_HEIGHT = 20, HEIGHT_ABOVE_LINES = 28, LIST_LINES = 4 };
  int16_t line = (int16_t)g_text_line_height;
  int16_t y = (int16_t)((int16_t)(INNER_HEIGHT - line) / 2 + BAR_MARGIN);
  g_hwnd_scanner_percent_combo = CreateWindow(ds_far(DS_COMBO_CLASS), 0, WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_AUTOHSCROLL | CBS_DROPDOWN, x, y, (int16_t)width,
                                   (int16_t)(line * LINES + HEIGHT_ABOVE_LINES), window, 0, g_app_instance, 0);
  SendMessage(g_hwnd_scanner_percent_combo, WM_SETFONT, g_font_arial_bold_8pt, 0);
  uint16_t selected = NOT_LISTED, row = 0;
  for (uint16_t percent = FULL; percent > 0; percent = (uint16_t)(percent - STEP), row++) {
    if (percent == g_scanner_percent) selected = row;
    print_int(ds_far(DS_TEXT_BUFFER), g_fmt_percent, percent);
    SendMessage(g_hwnd_scanner_percent_combo, CB_ADDSTRING, 0, ds_far(DS_TEXT_BUFFER));
  }
  SendMessage(g_hwnd_scanner_percent_combo, CB_SETEXTENDEDUI, LIST_LINES, 0);
  SendMessage(g_hwnd_scanner_percent_combo, CB_SETCURSEL, selected, 0);
  print_int(ds_far(DS_TEXT_BUFFER), g_fmt_percent, g_scanner_percent);
  SetWindowText(g_hwnd_scanner_percent_combo, ds_far(DS_TEXT_BUFFER));
  g_combo_old_wndproc = GetWindowLong(g_hwnd_scanner_percent_combo, GWL_WNDPROC);
  SetWindowLong(g_hwnd_scanner_percent_combo, GWL_WNDPROC, g_fake_combo_proc_instance);
  uint16_t edit = GetWindow(g_hwnd_scanner_percent_combo, GW_CHILD);
  if (edit != 0) {
    g_edit_old_wndproc = GetWindowLong(edit, GWL_WNDPROC);
    SetWindowLong(edit, GWL_WNDPROC, g_fake_ce_proc_instance);
  }
}

static void paint_toolbar(uint16_t window)
{
  uint16_t dc = BeginPaint(window, bp_far(BAR_PAINT_AT));
  GetClientRect(window, bp_far(BAR_RECT_AT));
  int16_t right = BP_LOCAL(RectUA, BAR_RECT_AT).right, bottom = BP_LOCAL(RectUA, BAR_RECT_AT).bottom;
  PatBlt(dc, 0, 0, right, 1, BLACKNESS);
  PatBlt(dc, 0, (int16_t)(bottom - 1), right, 1, BLACKNESS);
  if (g_panel_layout_mode == 0) PatBlt(dc, 0, 0, 1, bottom, BLACKNESS);
  CALL(toolbar_paint_bar, dc, bp_near(BAR_RECT_AT));
  EndPaint(window, bp_far(BAR_PAINT_AT));
}

/* The mouse moved to a point of a window (the bar or the zoom box): show the tooltip of the item there. */
static void show_item_tooltip(uint16_t window, uint32_t point)
{
  enum { FIRST_TOOL_TEXT = 358, ZOOM_BOX_TEXT = 376 };
  BP_LOCAL(uint32_ua, BAR_MOUSE_AT) = point;
  if (g_hwnd_toolbar != window) MapWindowPoints(window, g_hwnd_toolbar, bp_far(BAR_MOUSE_AT), 1);
  if (BP_LOCAL(uint32_ua, BAR_MOUSE_AT) == g_toolbar_last_mouse) return;
  g_toolbar_last_mouse = BP_LOCAL(uint32_ua, BAR_MOUSE_AT);
  int16_t item = CALLS(toolbar_hit_test, bp_near(BAR_MOUSE_AT));
  if (item < 0 && item != ZOOM_BOX) return;
  PointUA *corner = &BP_LOCAL(PointUA, BAR_MOUSE_AT);
  BP_LOCAL(RectUA, BAR_RECT_AT) = (RectUA){corner->x, corner->y, (int16_t)(corner->x + toolbar_item_width(item)), BUTTON_HEIGHT};
  MapWindowPoints(g_hwnd_toolbar, 0, bp_far(BAR_RECT_AT), 2);
  CALL(tooltip_update, item == ZOOM_BOX ? ZOOM_BOX_TEXT : (uint16_t)(FIRST_TOOL_TEXT + item), bp_near(BAR_RECT_AT));
}

/* A click on the bar. The button follows the mouse until it is let go; the tool is switched when that happens on the button. When the button is
 * up already at the first look, the original decides with what the stack held at BAR_INSIDE_AT. */
static void click_toolbar(uint16_t window, uint32_t point)
{
  enum { NOT_DRAWN = 0xffff };
  CALL(tooltip_update, NO_ITEM, 0);
  BP_LOCAL(uint32_ua, BAR_MOUSE_AT) = point;
  BP_LOCAL(uint32_ua, BAR_ITEM_AT) = point;
  int16_t item = CALLS(toolbar_hit_test, bp_near(BAR_ITEM_AT));
  if (item < 0) return;
  uint16_t on = toolbar_item_is_on((uint16_t)item);
  if (on != 0 && item <= TOOL_LAST_MODE) {
    MessageBeep(0);
    return;
  }
  if (item == TOOL_DESIGN_MENU || item == TOOL_ENEMY_MENU || item == TOOL_ZOOM || item == TOOL_MINEFIELDS) {
    CALL(toolbar_set_item, (uint16_t)item, on == 0);
    return;
  }
  uint16_t x = (uint16_t)BP_LOCAL(PointUA, BAR_ITEM_AT).x, y = (uint16_t)BP_LOCAL(PointUA, BAR_ITEM_AT).y;
  BP_LOCAL(RectUA, BAR_RECT_AT) = (RectUA){(int16_t)x, (int16_t)y, (int16_t)(x + toolbar_item_width(item)), (int16_t)(y + BUTTON_HEIGHT)};
  uint16_t dc = GetDC(window);
  SelectPalette(dc, g_palette, 0);
  RealizePalette(dc);
  SetCapture(window);
  uint16_t drawn = NOT_DRAWN;
  while (CALL16(left_button_down, bp_near(BAR_MOUSE_AT)) != 0) {
    uint16_t inside = PtInRect(bp_far(BAR_RECT_AT), BP_LOCAL(uint32_ua, BAR_MOUSE_AT));
    if (inside != drawn) CALL(toolbar_paint_button, dc, x, y, (uint16_t)item, (uint16_t)(on + inside));
    drawn = inside;
    BP_LOCAL(uint16_ua, BAR_INSIDE_AT) = inside;
  }
  ReleaseCapture();
  if (BP_LOCAL(uint16_ua, BAR_INSIDE_AT) != 0) {
    CALL(toolbar_set_item, (uint16_t)item, on == 0);
    on = toolbar_item_is_on((uint16_t)item);
  }
  if (item <= TOOL_LAST_MODE) {
    GetClientRect(window, bp_far(BAR_RECT_AT));
    CALL(toolbar_paint_bar, dc, bp_near(BAR_RECT_AT));
  } else {
    CALL(toolbar_paint_button, dc, x, y, (uint16_t)item, on);
  }
  ReleaseDC(window, dc);
}

/* TBWNDPROC: the window procedure of the toolbar.
 * Tag: 13:0x0000, FAR PASCAL (window, message, wParam, lParam); DX:AX = the result (for WM_ERASEBKGND and WM_SETCURSOR the original leaves DX as
 * it was on entry; here it is 0). */
DECOMP(13, 0x0000, TBWNDPROC, FAR_PASCAL)
uint32_t TBWNDPROC(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 62, CBN_LIST_CLOSED = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t result = 0;
  switch (message) {
    case WM_CREATE: {
      uint16_t x = BAR_MARGIN;
      for (uint16_t i = 0; i < BAR_ITEMS; i++) {
        uint16_t width = toolbar_item_width(bar_items[i]);
        if (bar_items[i] == ZOOM_BOX) create_zoom_box(window, (int16_t)x, width);
        x = (uint16_t)(x + width);
      }
      break;
    }
    case WM_PAINT:
      paint_toolbar(window);
      break;
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(BAR_RECT_AT));
      FillRect(wParam, bp_far(BAR_RECT_AT), g_brush_btnface);
      result = 1;
      break;
    case WM_CTLCOLOR:
      SetBkColor(wParam, g_color_btnface);
      result = g_brush_btnface;
      break;
    case WM_SETCURSOR:
      SetCursor(LoadCursor(0, IDC_ARROW_ID));
      result = 1;
      break;
    case WM_COMMAND:
      if (FP_OFF(lParam) == g_hwnd_scanner_percent_combo && FP_SEG(lParam) == CBN_LIST_CLOSED) PostMessage(window, ZOOM_ENTERED, 0, 0);
      break;
    case WM_MOUSEMOVE:
      show_item_tooltip(window, lParam);
      break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
      click_toolbar(window, lParam);
      break;
    case ZOOM_ENTERED:
      CALL(toolbar_scanner_percent_update, 0);
      break;
    default:
      result = DefWindowProc(window, message, wParam, lParam);
  }
  FRAME_LEAVE();
  return result;
}
