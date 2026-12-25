/* Decompiled code segment 32 (NE segment 32, selector 0x0100): the report windows, which list the own planets, the own fleets, the fleets of others or
 * the battles in a table that can be sorted and scrolled (REPORTDLG).
 * The rest of the segment: files/map_export.c (map, planet and fleet text files, map printing), ui/scores.c (scores, victory conditions, chart). */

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
#include "src/ui/reports_shared.h"
enum { SCROLL_BAR_WIDTH = 2, SCROLL_BAR_HEIGHT = 3 }; /* for GetSystemMetrics */
/* Bits of the g_ui_flags_ words. */
/* Texts of the game: the captions of the columns, then others. */
enum {
  PLANET_CAPTIONS = 1096, FLEET_CAPTIONS = 1121, OTHER_FLEET_CAPTIONS = 1133, BATTLE_CAPTIONS = 1145,
  NO_TASK_TEXT = 99, TRANSPORT_TEXT = 100, NO_ORDER_TEXT = 109 /* then one for each ORDER_* */, LOAD_OPTIMAL_TEXT = 119, SPACE_TEXT = 850,
  WIDEST_PRODUCTION = 1111, FULL_VALUE_TEXT = 1112, WIDEST_RESOURCES = 1113, RESOURCES_PLACE = 1114, RESOURCES_LEFT = 1115,
  SORT_TEXT = 1116, HIDE_TEXT = 1118, COLUMN_TEXT = 1119, SHOW_TEXT = 1120, DELAYED_TEXT = 1164
};
enum { EVERY_CARGO = 4, EVERY_MINERAL = 3 }; /* struct Report.sort_cargo: by the sum */

static struct Report *report(void) { return &NEAR_AT(struct Report, g_report); }
static uint16_t report_place(void) { return (uint16_t)(g_report + offsetof(struct Report, x)); }
static int16_t row_height(void) { return (int16_t)(line_height() + 4); }
static int16_t heading_height(void) { return (int16_t)(line_height() + 6); }
static int16_t rows_height(void) { return (int16_t)(report()->rows_shown * row_height()); }

static bool column_is_visible(int16_t column)
{
  return (report()->shown_columns & (uint32_t)1 << column) != 0 && (column == 0 || report()->first_column <= column);
}
static int16_t column_width(int16_t column) { return (int16_t)(2 * report()->half_widths[column]); }
static uint16_t row_number(uint32_t order, int16_t row) { return *FAR_AT(uint16_ua, further(order, (uint16_t)(2 * row))); }
static const struct BattleRecord *battle(uint32_t at) { return FAR_AT(struct BattleRecord, at); }
static int32_t population(uint32_t at) { return (int32_t)planet(at)->surface_cargo[CARGO_COLONISTS]; }
static uint16_t defenses(const struct Planet *home) { return (uint16_t)(home->installations_2 & PLANET_DEFENSES_MASK); }
/* What is left of the resources of a year after the share for research. */
static uint16_t without_research(const struct Planet *home, uint16_t resources)
{
  enum { WHOLE = 100 };
  if ((home->installations_2 & PLANET_LEFTOVER_RESEARCH_ONLY) != 0) return resources;
  return (uint16_t)(resources - MulDiv((int16_t)resources, player_row(g_current_player)->research_percent, WHOLE));
}
/* The far pointer to the name of a design of the own ships, or of those of the owner of the fleet. */
static uint32_t composition_name(uint32_t which, uint16_t slot, bool other)
{
  uint32_t design = other ? ship_design_at(fleet(which)->owner, slot) : ds_far((uint16_t)(DS_DEFAULT_SHIP_DESIGNS + slot * sizeof(struct ShipDesign)));
  return design_name(design);
}
static uint16_t plain_fleet_number(uint32_t which) { return fleet(which)->id & FLEET_NUMBER_MASK; }
static int16_t hull_of_column(uint16_t column)
{
  switch (column) {
    case OTHER_SHIPS: return ANY_HULL;
    case OTHER_SCOUTS: return SCOUT_HULL;
    case OTHER_WARSHIPS: return WARSHIP_HULL;
    case OTHER_BOMBERS: return BOMBER_HULL;
    case OTHER_UTILITY: return UTILITY_HULL;
    default: return UNARMED_HULL;
  }
}

/* What the columns of the battle report count, as bits for count_battle_ships. */
enum { OWN_STARBASES = 5, STARBASES_OF_OTHERS = 6 };
static uint32_t ships_in_battle(uint32_t which, uint16_t column)
{
  static const uint8_t masks[BATTLE_COLUMNS] = {[BATTLE_UNITS] = 255, [BATTLE_OURS] = 253, [BATTLE_THEIRS] = 254, [BATTLE_UNARMED] = 11, [BATTLE_SCOUTS] = 19,
                                                [BATTLE_WARSHIPS] = 35, [BATTLE_BOMBERS] = 67, [BATTLE_UTILITY] = 131, [BATTLE_OURS_LEFT] = 253,
                                                [BATTLE_THEIRS_LEFT] = 254};
  uint32_t ships = masks[column] == 0 ? 0 : CALL(count_battle_ships, ARG32(which), masks[column]);
  switch (column) {
    case BATTLE_OUR_DEAD: case BATTLE_THEIR_DEAD: return CALL(count_ships_lost, ARG32(which), column == BATTLE_OUR_DEAD);
    case BATTLE_OURS_LEFT: case BATTLE_THEIRS_LEFT: return ships - CALL(count_ships_lost, ARG32(which), column == BATTLE_OURS_LEFT);
    default: return ships;
  }
}

/* The name of a planet, or the coordinates of a place in space, which are written to `out`. */
static uint16_t place_text(uint16_t planet_id, uint32_t xy, uint32_t out)
{
  if (planet_id != PLANET_NONE) return CALL16(planet_name_text, planet_id);
  print_long(out, game_text(SPACE_TEXT), xy);
  return FP_OFF(out);
}

/* ---- the window ------------------------------------------------------------------------------------------------------------------------------ */

enum { PLACE_HIDDEN = SWP_NOZORDER | SWP_HIDEWINDOW, PLACE_SHOWN = SWP_NOZORDER | SWP_SHOWWINDOW };
enum { BAR_SIZE = 50 /* until the window knows its size */, FAR_BEYOND = 2000 };

static uint16_t new_scroll_bar(uint16_t class_name, uint32_t style, uint16_t window)
{
  return CreateWindow(ds_far(class_name), 0, WS_CHILD | style, 0, 0, BAR_SIZE, BAR_SIZE, window, 0, g_app_instance, 0);
}
static void create_report(uint16_t window)
{
  enum { NO_MOVE = 14 };
  g_report_window = window;
  uint16_t dc = GetDC(window);
  use_bold(dc);
  for (int16_t column = 0; column < report()->column_count; column++) {
    int16_t width = CALLS(column_caption, report()->kind, column, DS_TEXT_BUFFER, dc);
    report()->half_widths[column] = (uint8_t)(width / 2);
  }
  ReleaseDC(window, dc);
  CALL(sort_report, report()->kind, report()->sort_column);
  SetWindowPos(window, 0, 0, 0, report()->width, report()->height, NO_MOVE);
  CALL(window_place, window, report_place(), 1);
  uint16_t bar = new_scroll_bar(DS_SCROLL_BAR_CLASS, SBS_VERT, window);
  report()->vertical_bar = bar;
  bar = new_scroll_bar(DS_SCROLL_BAR_CLASS_2, SBS_HORZ, window);
  report()->horizontal_bar = bar;
  tutorial_step();
}
static void size_report(uint16_t window, int16_t box_at)
{
  enum { AROUND_ROWS = 36 };
  GetClientRect(window, bp_far(box_at));
  int16_t fit = idiv16((int16_t)(BP_LOCAL(RectUA, box_at).bottom - AROUND_ROWS), row_height());
  report()->rows_shown = fit <= report()->row_count ? fit : report()->row_count;
  uint16_t how = PLACE_HIDDEN;
  if (report()->row_count <= report()->rows_shown) {
    report()->first_row = 0;
    SetScrollPos(report()->vertical_bar, SB_CTL, 0, 0);
  } else {
    how = PLACE_SHOWN;
    int16_t most = diff16((uint16_t)report()->row_count, (uint16_t)report()->rows_shown);
    if ((int16_t)(report()->first_row + report()->rows_shown) > report()->row_count && report()->first_row > 0) report()->first_row = most < 0 ? 0 : most;
    SetScrollPos(report()->vertical_bar, SB_CTL, report()->first_row, 0);
    SetScrollRange(report()->vertical_bar, SB_CTL, 0, most, 1);
  }
  int16_t width = (int16_t)GetSystemMetrics(SCROLL_BAR_WIDTH);
  SetWindowPos(report()->vertical_bar, 0, (int16_t)(BP_LOCAL(RectUA, box_at).right - width), heading_height(), width, (int16_t)(rows_height() + 1), how);
  CALL(place_column_bar);
}
static void destroy_report(uint16_t window, int16_t box_at)
{
  enum { REPORT_MENU = 4 };
  static const uint16_t items[] = {IDM_REPORT_PLANETS, IDM_REPORT_FLEETS, IDM_REPORT_ENEMY_FLEETS, IDM_REPORT_BATTLES};
  CALL(window_place, window, report_place(), 0);
  GetWindowRect(window, bp_far(box_at));
  const RectUA *box = &BP_LOCAL(RectUA, box_at);
  report()->width = (int16_t)(box->right - box->left);
  report()->height = (int16_t)(box->bottom - box->top);
  g_report_window = 0;
  g_browser_shows_item = 0;
  uint16_t menu = CALL16(get_main_submenu, g_main_window, REPORT_MENU);
  CheckMenuItem(menu, items[report()->kind], MF_UNCHECKED);
  g_report = 0;
  tutorial_step();
}
/* Where a message of a scroll bar asks to go; `page` is the step for a click beside the thumb. */
static int16_t scroll_target(uint16_t request, int16_t from, int16_t thumb, int16_t page, int16_t most)
{
  int16_t to = from;
  switch (request) {
    case SB_LINEUP: to--; break;
    case SB_LINEDOWN: to++; break;
    case SB_PAGEUP: to = (int16_t)(to - page); break;
    case SB_PAGEDOWN: to = (int16_t)(to + page); break;
    case SB_THUMBPOSITION: case SB_THUMBTRACK: to = thumb; break;
    case SB_TOP: to = 0; break;
    case SB_BOTTOM: to = FAR_BEYOND; break;
    default: break;
  }
  if (to > most) to = most;
  return to < 0 ? 0 : to;
}
static void scroll_columns(uint16_t window, uint16_t request, uint16_t bar, int16_t thumb)
{
  enum { PAGE = 3 };
  int16_t from = GetScrollPos(bar, SB_CTL);
  int16_t to = scroll_target(request, from, thumb, PAGE, report()->most_scrolled);
  if (to == from) return;
  SetScrollPos(bar, SB_CTL, to, 1);
  to = GetScrollPos(bar, SB_CTL);
  if (to == from) return;
  int16_t column = 1;
  for (; column < report()->column_count; column++) /* hidden columns do not count as a step */
    if ((report()->shown_columns & (uint32_t)1 << column) != 0 && to-- <= 0) break;
  report()->first_column = column;
  InvalidateRect(window, 0, 1);
  UpdateWindow(window);
}
static void scroll_rows(uint16_t window, uint16_t request, uint16_t bar, int16_t thumb, int16_t box_at)
{
  int16_t from = GetScrollPos(bar, SB_CTL);
  int16_t to = scroll_target(request, from, thumb, (int16_t)(report()->rows_shown - 1), (int16_t)(report()->row_count - report()->rows_shown));
  if (to == from) return;
  report()->first_row = to;
  GetClientRect(window, bp_far(box_at));
  RectUA *box = &BP_LOCAL(RectUA, box_at);
  box->left = 2;
  box->right = (int16_t)(box->right - GetSystemMetrics(SCROLL_BAR_WIDTH));
  box->top = heading_height();
  box->bottom = (int16_t)(box->top + rows_height());
  ScrollWindow(window, 0, (int16_t)((from - to) * row_height()), bp_far(box_at), bp_far(box_at));
  SetScrollPos(bar, SB_CTL, to, 1);
  UpdateWindow(window);
}
/* A click: on a heading it opens a menu, on a cell it does what the column is for. */
static void click_report(uint16_t message, int16_t x, int16_t y)
{
  enum { HEADING = -1 };
  if (y < 2 || x < 2) return;
  int16_t row = HEADING;
  if (heading_height() <= y) {
    row = idiv16((int16_t)(y - line_height() - 6), row_height());
    if (row >= report()->rows_shown) return;
    row = (int16_t)(row + report()->first_row);
  }
  int16_t right = 2, column = 0;
  for (; column < report()->column_count; column++) {
    if (!column_is_visible(column)) continue;
    right = (int16_t)(right + column_width(column));
    if (right > x) break;
  }
  if (column >= report()->column_count) return;
  if (row == HEADING) CALL(column_menu, x, y, column, message == WM_RBUTTONDOWN);
  else CALL(report_click, x, y, report()->kind, column, row);
  tutorial_step();
}

/* REPORTDLG: the window procedure of the report windows; g_report says which report it is.
 * Tag: 32:0x0000 REPORTDLG, FAR PASCAL (window, message, wParam, lParam); DX:AX = the answer.
 * WM_CREATE answers 1. */
DECOMP(32, 0x0000, REPORTDLG, FAR_PASCAL)
uint32_t REPORTDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 54, BOX_AT = -20, PAINT_AT = -52, PAINT_BOX_AT = -48, LEAST_SIZE_AT = 12, LEAST_WIDTH = 300, LEAST_HEIGHT = 220, CLOSE = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t answer = 0;
  bool handled = true;
  uint16_t low = (uint16_t)lParam, high = (uint16_t)(lParam >> 16), dc;
  switch (message) {
    case WM_CREATE:
      create_report(window);
      size_report(window, BOX_AT);
      answer = 1;
      break;
    case WM_SIZE:
      size_report(window, BOX_AT);
      break;
    case WM_PAINT:
      push16(bp_near(PAINT_BOX_AT)); /* the original has it on the stack while BeginPaint erases the window */
      dc = BeginPaint(window, bp_far(PAINT_AT));
      drop_words(1);
      CALL(draw_report, window, dc, bp_near(PAINT_BOX_AT));
      EndPaint(window, bp_far(PAINT_AT));
      g_program_flags_d &= (uint8_t)~FLAG_D_REPAINT_CELLS;
      answer = 1;
      break;
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(BOX_AT));
      FillRect(wParam, bp_far(BOX_AT), g_brush_btnface);
      answer = 1;
      break;
    case WM_GETMINMAXINFO: {
      PointUA *least = FAR_AT(PointUA, further(lParam, LEAST_SIZE_AT));
      least->x = LEAST_WIDTH;
      least->y = LEAST_HEIGHT;
      break;
    }
    case WM_COMMAND:
      handled = wParam == CLOSE;
      if (handled) DestroyWindow(window);
      answer = 1;
      break;
    case WM_HSCROLL:
      scroll_columns(window, wParam, high, (int16_t)low);
      break;
    case WM_VSCROLL:
      scroll_rows(window, wParam, high, (int16_t)low, BOX_AT);
      break;
    case WM_DESTROY:
      destroy_report(window, BOX_AT);
      handled = false;
      break;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN:
      click_report(message, (int16_t)low, (int16_t)high);
      handled = false;
      break;
    default:
      handled = false;
  }
  if (!handled) answer = DefWindowProc(window, message, wParam, lParam);
  FRAME_LEAVE();
  return answer;
}

/* place_column_bar: put the horizontal scroll bar below the rows, or hide it when all the columns fit into the window.
 * Tag: 32:0x0654 FUN_10f8_0654, FAR CDECL (); no result.
 * A bug that is kept: the bits of the hidden columns are looked up one too high, so a hidden column takes away the room of the one before it. */
DECOMP(32, 0x0654, place_column_bar, FAR_CDECL)
void place_column_bar(void)
{
  enum { FRAME = 22, BOX_AT = -22, BELOW_ROWS = 7 };
  FRAME_ENTER_REGS(FRAME, 2);
  GetClientRect(g_report_window, bp_far(BOX_AT));
  int16_t corner = (int16_t)GetSystemMetrics(SCROLL_BAR_WIDTH);
  int16_t left = (int16_t)(2 * (report()->half_widths[0] + 1)), right = BP_LOCAL(RectUA, BOX_AT).right;
  int16_t room = (int16_t)(right - left - corner - 2), scrolled = 0, needed = 0;
  int16_t bit = (int16_t)(uint16_t)((uint32_t)1 << report()->column_count);
  for (int16_t column = (int16_t)(report()->column_count - 1); column > 0; column--, bit = (int16_t)(bit >> 1)) {
    if ((report()->shown_columns & (uint32_t)(int32_t)bit) == 0) continue;
    if (report()->first_column > column) scrolled++;
    room = (int16_t)(room - column_width(column));
    if (room < 0) needed++;
  }
  report()->most_scrolled = 0;
  uint16_t how = PLACE_HIDDEN;
  if (needed == 0) {
    report()->first_column = 1;
    SetScrollPos(report()->horizontal_bar, SB_CTL, 0, 0);
  } else {
    how = PLACE_SHOWN;
    if (scrolled > needed) {
      scrolled = 0;
      report()->first_column = 1;
    }
    SetScrollPos(report()->horizontal_bar, SB_CTL, scrolled, 0);
    SetScrollRange(report()->horizontal_bar, SB_CTL, 0, needed, 1);
    report()->most_scrolled = needed;
  }
  int16_t height = (int16_t)GetSystemMetrics(SCROLL_BAR_HEIGHT);
  SetWindowPos(report()->horizontal_bar, 0, left, (int16_t)(rows_height() + line_height() + BELOW_ROWS), (int16_t)(right - left - corner), height, how);
  FRAME_LEAVE();
}

/* ---- drawing the table ----------------------------------------------------------------------------------------------------------------------- */

static void draw_headings(uint16_t dc, int16_t text_at, int16_t box_at)
{
  int16_t left = 2;
  for (int16_t column = 0; column < report()->column_count; column++) {
    if (!column_is_visible(column)) continue;
    int16_t width = CALLS(column_caption, report()->kind, column, bp_near(text_at), dc);
    report()->half_widths[column] = (uint8_t)(width / 2);
    int16_t next = (int16_t)(left + width);
    SetRect(bp_far(box_at), left, 2, (int16_t)(next - 1), heading_height());
    if ((g_program_flags_d & FLAG_D_REPAINT_CELLS) != 0) FillRect(dc, bp_far(box_at), g_brush_btnface);
    const RectUA *box = &BP_LOCAL(RectUA, box_at);
    if (column == 0) {
      TextOut(dc, (int16_t)(box->left + 3), (int16_t)(box->top + 2), bp_far(text_at), (int16_t)text_length(bp_near(text_at)));
    } else {
      int16_t middle = (int16_t)((int16_t)(box->right - box->left) / 2 + box->left);
      CALL(draw_text_centred, dc, middle, box->top + 2, bp_near(text_at), 0);
    }
    CALL(draw_edge, dc, bp_near(box_at), 0);
    left = next;
  }
}
/* A row with the lines around its cells. */
static void draw_row(uint16_t dc, const RectUA *paint, int16_t row, int16_t y, int16_t box_at)
{
  if (paint->top <= y && paint->bottom >= y) {
    SelectObject(dc, g_brush_btnshadow);
    fill_box(dc, 2, y, 1, row_height());
  }
  int16_t left = 2;
  for (int16_t column = 0; column < report()->column_count; column++) {
    if (!column_is_visible(column)) continue;
    int16_t width = column_width(column), next = (int16_t)(left + width);
    if ((int16_t)(paint->top - line_height() - 4) <= y && paint->bottom >= y) {
      SelectObject(dc, g_brush_btnshadow);
      fill_box(dc, (int16_t)(next - 1), y, 1, row_height());
      fill_box(dc, left, (int16_t)(y + row_height()), width, 1);
      SetRect(bp_far(box_at), (int16_t)(left + 2), (int16_t)(y + 2), (int16_t)(next - 3), (int16_t)(y + line_height() + 3));
      if ((g_program_flags_d & FLAG_D_REPAINT_CELLS) != 0) FillRect(dc, bp_far(box_at), g_brush_btnface);
      CALL(draw_cell, dc, bp_near(box_at), report()->kind, row, column);
    }
    left = next;
  }
}

/* draw_report: draw the headings and the rows that lie in the part of the window that has to be painted.
 * Tag: 32:0x0798 FUN_10f8_0798, FAR CDECL (window: not used, dc, paint_at: near pointer to the rectangle to paint); no result. */
DECOMP(32, 0x0798, draw_report, FAR_CDECL)
void draw_report(uint16_t window, uint16_t dc, uint16_t paint_at)
{
  enum { FRAME = 66, TEXT_AT = -62, BOX_AT = -22 };
  (void)window;
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *paint = &NEAR_AT(RectUA, paint_at);
  use_bold(dc);
  SetBkMode(dc, TRANSPARENT);
  if (paint->top <= heading_height()) draw_headings(dc, TEXT_AT, BOX_AT);
  int16_t end = (int16_t)(report()->first_row + report()->rows_shown), y = 2;
  if (end > report()->row_count) end = report()->row_count;
  for (int16_t row = report()->first_row; row < end; row++) {
    y = (int16_t)(y + row_height());
    draw_row(dc, paint, row, y, BOX_AT);
  }
  FRAME_LEAVE();
}

/* The width of a text of the game, which is loaded to the near address `buffer`. */
static int16_t loaded_width(uint16_t dc, uint16_t number, uint16_t buffer)
{
  uint16_t length = CALL16(load_string_near, number, buffer);
  return text_width(dc, buffer, length);
}
static int16_t two_and_a_half(int16_t width) { return (int16_t)(width / 2 + 2 * width); }
static int16_t planet_column_width(uint16_t column, int16_t caption, int16_t digit, uint16_t dc, uint16_t buffer)
{
  int16_t least = 0;
  switch (column) {
    case PLANET_NAME: return (int16_t)(2 * caption);
    case PLANET_PRODUCTION: return (int16_t)(3 * caption + 20);
    case PLANET_STARBASE: case PLANET_DRIVER: case PLANET_ROUTE: least = (int16_t)(15 * digit); break;
    case PLANET_CAPACITY: least = (int16_t)(4 * digit + 2); break;
    case PLANET_VALUE: least = loaded_width(dc, WIDEST_PRODUCTION, buffer); break;
    case PLANET_MINES: case PLANET_FACTORIES: least = (int16_t)(5 * digit); break;
    case PLANET_MINERALS: least = (int16_t)(14 * digit); break;
    case PLANET_MINING_RATE: case PLANET_CONCENTRATION: least = (int16_t)(11 * digit); break;
    case PLANET_RESOURCES: least = loaded_width(dc, WIDEST_RESOURCES, buffer); break;
    default: return caption;
  }
  return caption < least ? least : caption;
}
static int16_t fleet_column_width(uint16_t column, int16_t caption, int16_t digit)
{
  switch (column) {
    case FLEET_LOCATION: return two_and_a_half(caption);
    case FLEET_ETA: return (int16_t)(2 * caption - digit);
    case FLEET_TASK: return (int16_t)(caption / 2 + 4 * caption);
    case FLEET_FUEL: return caption < 5 * digit ? (int16_t)(5 * digit) : caption;
    case FLEET_CARGO: return caption < 19 * digit ? (int16_t)(19 * digit) : caption;
    case FLEET_NAME: case FLEET_ID: case FLEET_DESTINATION: case FLEET_COMPOSITION: case FLEET_PLAN: case FLEET_MASS: return (int16_t)(2 * caption);
    default: return caption;
  }
}
static int16_t other_fleet_column_width(uint16_t column, int16_t caption)
{
  switch (column) {
    case FLEET_NAME: return (int16_t)(3 * caption);
    case FLEET_ID: case OTHER_COMPOSITION: return (int16_t)(2 * caption);
    case FLEET_LOCATION: return two_and_a_half(caption);
    default: return caption;
  }
}

/* column_caption: the caption of a column of a report, and how wide the column has to be.
 * Tag: 32:0x22ba FUN_10f8_22ba, FAR CDECL (kind: REPORT_*, column, out: near pointer, dc); AX = the width in pixels, an even number. */
DECOMP(32, 0x22ba, column_caption, FAR_CDECL)
int16_t column_caption(uint16_t kind, uint16_t column, uint16_t out, uint16_t dc)
{
  enum { FRAME = 44, TEXT_AT = -44 };
  FRAME_ENTER_REGS(FRAME, 2);
  static const uint16_t captions[] = {PLANET_CAPTIONS, FLEET_CAPTIONS, OTHER_FLEET_CAPTIONS, BATTLE_CAPTIONS};
  BP_LOCAL(uint8_t, TEXT_AT) = '8';
  int16_t digit = text_width(dc, bp_near(TEXT_AT), 1);
  if (kind > REPORT_BATTLES) {
    NEAR_AT(uint8_t, out) = 0;
    FRAME_LEAVE();
    return 0;
  }
  int16_t width = loaded_width(dc, (uint16_t)(captions[kind] + column), out);
  switch (kind) {
    case REPORT_PLANETS: width = planet_column_width(column, width, digit, dc, bp_near(TEXT_AT)); break;
    case REPORT_FLEETS: width = fleet_column_width(column, width, digit); break;
    case REPORT_OTHER_FLEETS: width = other_fleet_column_width(column, width); break;
    default: if (column == BATTLE_LOCATION) width = two_and_a_half(width);
  }
  FRAME_LEAVE();
  return (int16_t)((int16_t)(width + 6) / 2 * 2);
}

/* ---- the cells -------------------------------------------------------------------------------------------------------------------------------- */
struct Cell {
  uint16_t dc, box; /* near pointer to its rectangle */
  int16_t digit;    /* the width of one */
  uint16_t column;
};
static RectUA *box_of(const struct Cell *cell) { return &NEAR_AT(RectUA, cell->box); }
static uint32_t value_text(void) { return bp_far(VALUE_AT); }

/* A text at the left side of the cell, cut off at its edge. */
static void draw_clipped(const struct Cell *cell, uint32_t text)
{
  uint16_t length = (uint16_t)strlen(LIN(text));
  ExtTextOut(cell->dc, box_of(cell)->left, box_of(cell)->top, ETO_CLIPPED, ds_far(cell->box), text, length, 0);
}
static void draw_right(const struct Cell *cell, int16_t right, uint16_t text, uint16_t length)
{
  CALL(draw_text_right, cell->dc, right, box_of(cell)->top, text, length, 0);
}
static void draw_value(const struct Cell *cell, uint16_t length) { draw_right(cell, box_of(cell)->right, bp_near(VALUE_AT), length); }
enum { PLAIN = -1 /* no colour of a mineral */ };
static void draw_amount(const struct Cell *cell, int16_t x, int16_t color, uint32_t amount)
{
  CALL(draw_quantity, cell->dc, x, box_of(cell)->top, color, ARG32(amount));
}
static void draw_count(const struct Cell *cell, uint32_t count) { draw_amount(cell, (int16_t)(box_of(cell)->right - 2), PLAIN, count); }
static void start_cell(uint16_t dc)
{
  use_bold(dc);
  SetTextColor(dc, BLACK);
  SetBkMode(dc, TRANSPARENT);
}

/* One of the small squares behind the name of a planet, `place` squares down. */
static void draw_mark(const struct Cell *cell, int16_t place, int16_t size, uint16_t brush)
{
  RectUA *mark = &BP_LOCAL(RectUA, MARK_AT);
  mark->top = (int16_t)(box_of(cell)->top + place * (size + 1));
  mark->bottom = (int16_t)(mark->top + size);
  FillRect(cell->dc, bp_far(MARK_AT), brush);
}
/* The marks of a starbase: yellow with a dock or blue without one, purple for a mass driver, green for a stargate. */
static void draw_starbase_marks(const struct Cell *cell, uint32_t which)
{
  if (!has_starbase(which)) return;
  RectUA *mark = &BP_LOCAL(RectUA, MARK_AT);
  *mark = *box_of(cell);
  int16_t size = (int16_t)((int16_t)(mark->bottom - mark->top) / 3 - 1);
  mark->left = (int16_t)(mark->right - size);
  uint32_t hull = CALL(hull_by_number, FAR_AT(struct ShipDesign, starbase_design_at(planet(which), g_current_player))->hull);
  draw_mark(cell, 0, size, FAR_AT(struct HullRecord, hull)->hold == 0 ? g_brush_dark_blue : g_brush_yellow);
  if (CALLS(planet_mass_driver_warp, ARG32(which), 0) > 0) draw_mark(cell, 1, size, g_brush_purple);
  if (CALLS(planet_stargate, ARG32(which)) != -1) draw_mark(cell, 2, size, g_brush_dark_green);
}
static void draw_planet_name(const struct Cell *cell, uint32_t which)
{
  if (g_selection_kind == KIND_PLANET && planet(which)->id == cursor_planet()->id) SetTextColor(cell->dc, DARK_RED);
  draw_clipped(cell, ds_far(CALL16(planet_name_text, planet(which)->id)));
  draw_starbase_marks(cell, which);
}
static void draw_population(const struct Cell *cell, uint32_t which)
{
  enum { HUNDREDS = 100 };
  int32_t capacity = (int32_t)CALL(planet_capacity, planet(which)->id, planet(which)->owner);
  if (population(which) > capacity) SetTextColor(cell->dc, RED);
  draw_value(cell, CALL16(format_with_commas, bp_near(VALUE_AT), ARG32((uint32_t)mul32(population(which), HUNDREDS))));
}
/* The value of the planet and, when terraforming would make it better, what it could be. */
static void draw_planet_value(const struct Cell *cell, uint32_t which)
{
  enum { POOR = 10 };
  int16_t place = loaded_width(cell->dc, FULL_VALUE_TEXT, bp_near(VALUE_AT));
  int16_t value = CALLS(planet_value, ARG32(which), g_current_player);
  uint16_t length = (uint16_t)print_int(value_text(), g_fmt_percent, (uint16_t)value);
  if (value <= POOR) SetTextColor(cell->dc, value < 0 ? RED : DARK_YELLOW);
  draw_right(cell, (int16_t)(place + box_of(cell)->left), bp_near(VALUE_AT), length);
  int16_t possible = CALLS(planet_value_for_player, ARG32(which), g_current_player);
  if (possible <= value) return;
  if (possible > 0) SetTextColor(cell->dc, possible <= POOR ? DARK_YELLOW : BLACK);
  draw_value(cell, (uint16_t)print_int(value_text(), DS_POSSIBLE_VALUE, (uint16_t)possible));
}
/* The first line of the production queue. The function that writes it works on the selected planet, so this one takes its place for a moment. */
static void draw_production(const struct Cell *cell, uint32_t which)
{
  memcpy(&BP_LOCAL(struct Planet, KEPT_PLANET_AT), cursor_planet(), sizeof(struct Planet));
  memcpy(cursor_planet(), planet(which), sizeof(struct Planet));
  CALL(fill_production_list, 0, ARG32(0), ARG32(which));
  memcpy(cursor_planet(), &BP_LOCAL(struct Planet, KEPT_PLANET_AT), sizeof(struct Planet));
  CALL(draw_list_line, cell->dc, cell->box, DS_TEXT_BUFFER, 0, 0, 2);
}
/* A number of installations, green when there are as many as the planet can use, red when there are more. */
static void draw_installations(const struct Cell *cell, int16_t count, int16_t most, uint16_t length)
{
  if (most <= count) SetTextColor(cell->dc, most == count ? DARK_GREEN : RED);
  draw_value(cell, length);
}
static void draw_defenses(const struct Cell *cell, uint32_t which)
{
  int16_t count = (int16_t)defenses(planet(which)), most = CALLS(planet_max_defenses, ARG32(which), g_current_player, 0);
  uint16_t length = 3;
  if (count > 0) {
    float coverage = defense_coverage(which, LEAK_AT);
    int16_t percent = whole_percent(coverage);
    push16(percent_hundredths(coverage, percent));
    length = (uint16_t)print_int(value_text(), g_fmt_decimal_percent, (uint16_t)percent);
    drop_words(1);
  } else {
    memset(LIN(value_text()), '-', length);
  }
  draw_installations(cell, count, most, length);
}
static void draw_planet_minerals(const struct Cell *cell, uint32_t which)
{
  int16_t start = 4, step = 5; /* digits */
  if (cell->column == PLANET_MINING_RATE) {
    start = 3;
    step = 4;
    CALL(planet_mineral_output, ARG32(which), bp_near(OUTPUT_AT), ARG32(UINT32_MAX), 0);
  } else if (cell->column == PLANET_CONCENTRATION) {
    start = 3;
    step = 4;
  }
  int16_t x = (int16_t)(start * cell->digit + box_of(cell)->left);
  for (int16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
    uint32_t amount;
    if (cell->column == PLANET_MINERALS) amount = planet(which)->surface_cargo[mineral];
    else if (cell->column == PLANET_MINING_RATE) amount = BP_LOCAL(uint32_ua, OUTPUT_AT + mineral * 4);
    else amount = planet(which)->mineral_concentration[mineral];
    draw_amount(cell, x, mineral, amount);
    x = (int16_t)(x + step * cell->digit);
  }
}
static void draw_resources(const struct Cell *cell, uint32_t which)
{
  int16_t place = loaded_width(cell->dc, RESOURCES_PLACE, bp_near(VALUE_AT));
  uint16_t resources = CALL16(planet_resources_per_year, ARG32(which), g_current_player);
  uint16_t left = without_research(planet(which), resources);
  CALL(load_string_near, RESOURCES_LEFT, bp_near(VALUE_AT));
  push16(left);
  uint16_t length = (uint16_t)_wsprintf(ds_far(DS_TEXT_BUFFER), value_text(), MK_FP(rt_ss, rt_sp));
  drop_words(1);
  draw_right(cell, (int16_t)(box_of(cell)->left + place), DS_TEXT_BUFFER, length);
  draw_value(cell, (uint16_t)print_int(value_text(), g_fmt_int, resources));
}
/* The planet of a word with a planet number and one in its low bits, 0 = none: the target of the mass driver or of the new ships. */
static uint16_t target_text(uint16_t word)
{
  uint16_t target = word & PLANET_ROUTE_TARGET_MASK;
  return target == 0 ? g_none_text : CALL16(planet_name_text, target - 1);
}
static void draw_planet_cell(const struct Cell *cell, uint32_t which)
{
  int16_t count, most;
  switch (cell->column) {
    case PLANET_NAME: draw_planet_name(cell, which); break;
    case PLANET_STARBASE:
      draw_clipped(cell, has_starbase(which) ? design_name(starbase_design_at(planet(which), g_current_player)) : ds_far(g_none_text));
      break;
    case PLANET_POPULATION: draw_population(cell, which); break;
    case PLANET_CAPACITY: draw_value(cell, (uint16_t)print_int(value_text(), g_fmt_percent, CALL16(planet_capacity_percent, ARG32(which)))); break;
    case PLANET_VALUE: draw_planet_value(cell, which); break;
    case PLANET_PRODUCTION: draw_production(cell, which); break;
    case PLANET_MINES: case PLANET_FACTORIES:
      if (cell->column == PLANET_MINES) {
        count = (int16_t)mines(planet(which));
        most = CALLS(planet_max_mines, ARG32(which), g_current_player, 0);
      } else {
        count = (int16_t)factories(planet(which));
        most = CALLS(planet_max_factories, ARG32(which), g_current_player, 0);
      }
      draw_installations(cell, count, most, CALL16(format_with_commas, bp_near(VALUE_AT), ARG32(count)));
      break;
    case PLANET_DEFENSES: draw_defenses(cell, which); break;
    case PLANET_MINERALS: case PLANET_MINING_RATE: case PLANET_CONCENTRATION: draw_planet_minerals(cell, which); break;
    case PLANET_RESOURCES: draw_resources(cell, which); break;
    case PLANET_DRIVER: draw_clipped(cell, ds_far(target_text(planet(which)->driver_target))); break;
    case PLANET_ROUTE: draw_clipped(cell, ds_far(target_text(planet(which)->route_target))); break;
    default: break;
  }
}
/* Does the fuel of the fleet last to its next waypoint? */
static bool has_fuel(uint32_t which)
{
  int32_t needed = (int32_t)CALL(fleet_range, ARG32(which), 0, warp_of(waypoint(which, 1)), ARG32(UINT32_MAX), 0);
  return (int32_t)fleet(which)->fuel >= needed;
}
static void draw_fleet_name(const struct Cell *cell, uint32_t which, bool selected)
{
  if (selected) SetTextColor(cell->dc, DARK_RED);
  draw_clipped(cell, ds_far(CALL16(fleet_description, fleet(which)->id)));
}
static void draw_fleet_number(const struct Cell *cell, uint32_t which, uint16_t format)
{
  uint16_t length = (uint16_t)print_int(value_text(), format, (uint16_t)(plain_fleet_number(which) + 1));
  draw_right(cell, (int16_t)(box_of(cell)->right - 2), bp_near(VALUE_AT), length);
}
static void draw_fleet_location(const struct Cell *cell, uint32_t which)
{
  draw_clipped(cell, ds_far(place_text(fleet(which)->planet_id, fleet(which)->xy, value_text())));
}
static int16_t place_of_plus(const struct Cell *cell, int16_t room)
{
  return (int16_t)(room - text_width(cell->dc, bp_near(SIGN_AT), 1) + box_of(cell)->right);
}
/* The most important design of a fleet and the number of its ships, with a plus sign when there are other designs too. */
static void draw_composition(const struct Cell *cell, uint32_t which, bool other)
{
  int16_t room = (int16_t)(6 * cell->digit);
  uint16_t slot = CALL16(fleet_main_design, ARG32(which), bp_near(KINDS_AT));
  if (!other && fleet(which)->damage[slot] != 0) SetTextColor(cell->dc, RED);
  box_of(cell)->right = (int16_t)(box_of(cell)->right - room);
  draw_clipped(cell, composition_name(which, slot, other));
  uint16_t length = (uint16_t)print_int(value_text(), g_fmt_int, fleet(which)->ship_count[slot]);
  BP_LOCAL(uint8_t, SIGN_AT) = '+';
  draw_right(cell, place_of_plus(cell, room), bp_near(VALUE_AT), length);
  if (BP_LOCAL(int16_ua, KINDS_AT) > 1) TextOut(cell->dc, place_of_plus(cell, room), box_of(cell)->top, bp_far(SIGN_AT), 1);
}
static void draw_task(const struct Cell *cell, uint32_t which)
{
  uint16_t text = CALL16(fleet_task_text, ARG32(which), bp_near(COLOR_AT));
  int16_t color = BP_LOCAL(int16_ua, COLOR_AT);
  if (color != PLAIN) SetTextColor(cell->dc, g_cargo_colors[color]);
  draw_clipped(cell, ds_far(text));
}
static void draw_cloak(const struct Cell *cell, uint32_t which)
{
  uint16_t percent = CALL16(fleet_cloak_percent, ARG32(which)), text = g_none_text, length;
  if (percent == 0) {
    length = text_length(text);
  } else {
    text = bp_near(VALUE_AT);
    length = (uint16_t)print_int(value_text(), g_fmt_percent, percent);
  }
  draw_right(cell, (int16_t)(box_of(cell)->right - 5), text, length);
}
static void draw_battle_plan(const struct Cell *cell, uint32_t which)
{
  uint16_t owner = fleet(which)->id >> FLEET_OWNER_SHIFT & FLEET_OWNER_MASK;
  uint32_t plans = NEAR_AT(uint32_ua, DS_BATTLE_PLAN_PTRS + owner * sizeof(FARPTR));
  uint32_t plan = further(plans, (uint16_t)(fleet(which)->battle_plan * sizeof(struct BattlePlan)));
  strcpy(LIN(value_text()), LIN(further(plan, offsetof(struct BattlePlan, name))));
  draw_clipped(cell, value_text());
}
static void draw_fleet_cell(const struct Cell *cell, uint32_t which)
{
  int16_t start = (int16_t)(4 * cell->digit);
  uint16_t text;
  switch (cell->column) {
    case FLEET_NAME: draw_fleet_name(cell, which, g_selection_kind == KIND_FLEET && g_current_fleet_id == fleet(which)->id); break;
    case FLEET_ID: draw_fleet_number(cell, which, DS_FLEET_NUMBER); break;
    case FLEET_LOCATION: draw_fleet_location(cell, which); break;
    case FLEET_DESTINATION: draw_clipped(cell, ds_far(CALL16(fleet_destination_text, ARG32(which), cell->dc))); break;
    case FLEET_ETA:
      text = CALL16(fleet_eta_text, cell->dc, ARG32(which), 0);
      draw_right(cell, box_of(cell)->right, text, text_length(text));
      break;
    case FLEET_TASK: draw_task(cell, which); break;
    case FLEET_FUEL: {
      bool enough = (int16_t)fleet(which)->waypoint_count <= 1 || has_fuel(which);
      draw_amount(cell, (int16_t)(start + box_of(cell)->left), enough ? PLAIN : 0, fleet(which)->fuel);
      break;
    }
    case FLEET_CARGO:
      for (int16_t kind = 0; kind <= CARGO_COLONISTS; kind++)
        draw_amount(cell, (int16_t)(start + box_of(cell)->left + kind * 5 * cell->digit), kind, fleet(which)->cargo[kind]);
      break;
    case FLEET_COMPOSITION: draw_composition(cell, which, false); break;
    case FLEET_CLOAK: draw_cloak(cell, which); break;
    case FLEET_PLAN: draw_battle_plan(cell, which); break;
    case FLEET_MASS: draw_count(cell, CALL(fleet_total_mass, ARG32(which))); break;
    default: break;
  }
}
/* The mass that a scanner reported; it is kept where an own fleet has the damage of its first two designs. */
static uint32_t seen_mass(uint32_t which) { return (uint32_t)fleet(which)->damage[0] | (uint32_t)fleet(which)->damage[1] << 16; }
static void draw_other_fleet_cell(const struct Cell *cell, uint32_t which)
{
  switch (cell->column) {
    case FLEET_NAME: {
      bool selected = g_selection_mode == KIND_FLEET && fleet(fleet_table_entry(g_selected_fleet))->id == fleet(which)->id;
      draw_fleet_name(cell, which, selected);
      break;
    }
    case FLEET_ID: draw_fleet_number(cell, which, DS_OTHER_FLEET_NUMBER); break;
    case FLEET_LOCATION: draw_fleet_location(cell, which); break;
    case OTHER_WARP: {
      int16_t warp = seen_warp(which);
      uint16_t text = DS_UNKNOWN_WARP, length = 2;
      if (warp > 0) {
        text = bp_near(VALUE_AT);
        length = (uint16_t)print_int(value_text(), DS_WARP, (uint16_t)warp);
      }
      draw_right(cell, (int16_t)(box_of(cell)->right - 2), text, length);
      break;
    }
    case OTHER_MASS: draw_count(cell, seen_mass(which)); break;
    case OTHER_COMPOSITION: draw_composition(cell, which, true); break;
    default:
      if (cell->column <= OTHER_UTILITY) draw_count(cell, (uint32_t)ships_of_kind(which, hull_of_column(cell->column)));
  }
}
static void draw_battle_cell(const struct Cell *cell, uint32_t which)
{
  uint16_t text;
  switch (cell->column) {
    case BATTLE_LOCATION:
      text = place_text(battle(which)->planet_id, battle(which)->xy, value_text());
      if (battle(which)->xy == g_selected_place_xy) SetTextColor(cell->dc, DARK_RED);
      draw_clipped(cell, ds_far(text));
      break;
    case BATTLE_STARBASE: {
      uint8_t whose = ' ';
      if (CALL(count_battle_ships, ARG32(which), OWN_STARBASES) != 0) whose = 'O';
      else if (CALL(count_battle_ships, ARG32(which), STARBASES_OF_OTHERS) != 0) whose = 'T';
      BP_LOCAL(uint8_t, SIGN_AT) = whose;
      int16_t middle = (int16_t)((int16_t)(box_of(cell)->right - box_of(cell)->left) / 2 + box_of(cell)->left);
      CALL(draw_text_centred, cell->dc, middle, box_of(cell)->top, bp_near(SIGN_AT), 1);
      break;
    }
    case BATTLE_SIDES: draw_count(cell, battle(which)->side_count); break;
    default:
      if (cell->column < BATTLE_COLUMNS) draw_count(cell, ships_in_battle(which, cell->column));
  }
}

/* draw_cell: draw what a report says in one cell.
 * Tag: 32:0x24e2 FUN_10f8_24e2, FAR CDECL (dc, box: near pointer to the rectangle of the cell, kind: REPORT_*, row, column); no result.
 * The columns with the main design of a fleet make the rectangle of the caller smaller. */
DECOMP(32, 0x24e2, draw_cell, FAR_CDECL)
void draw_cell(uint16_t dc, uint16_t box, uint16_t kind, int16_t row, uint16_t column)
{
  FRAME_ENTER_REGS(CELL_FRAME, 2);
  BP_LOCAL(uint8_t, VALUE_AT) = '8';
  struct Cell cell = {dc, box, text_width(dc, bp_near(VALUE_AT), 1), column};
  uint32_t which;
  switch (kind) {
    case REPORT_PLANETS:
      which = planet_entry(row_number(g_planet_report_order, row));
      start_cell(dc);
      draw_planet_cell(&cell, which);
      break;
    case REPORT_FLEETS:
      which = fleet_table_entry(row_number(g_fleet_report_order, row));
      start_cell(dc);
      draw_fleet_cell(&cell, which);
      break;
    case REPORT_OTHER_FLEETS:
      which = fleet_table_entry(row_number(g_other_report_order, row));
      start_cell(dc);
      draw_other_fleet_cell(&cell, which);
      break;
    case REPORT_BATTLES:
      which = CALL(nth_battle, row_number(g_other_report_order, row));
      if (which == 0) break;
      start_cell(dc);
      draw_battle_cell(&cell, which);
      break;
    default: break;
  }
  FRAME_LEAVE();
}

/* draw_quantity: draw a number that ends at x, in the colour of a mineral.
 * Tag: 32:0x357a FUN_10f8_357a, FAR CDECL (dc, x, y, color: CARGO_* kind or below 0 = black, value: 32 bits, below 0 = not known); no result. */
DECOMP(32, 0x357a, draw_quantity, FAR_CDECL)
void draw_quantity(uint16_t dc, int16_t x, int16_t y, int16_t color, int32_t value)
{
  enum { FRAME = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  SetTextColor(dc, color < 0 ? BLACK : g_cargo_colors[color]);
  uint16_t text = g_none_text;
  if (value < 0) BP_LOCAL(uint16_ua, -FRAME) = text_length(text);
  else text = CALL16(format_short, ARG32(value), bp_near(-FRAME));
  CALL(draw_text_right, dc, x, y, text, BP_LOCAL(uint16_ua, -FRAME), 0);
  FRAME_LEAVE();
}

/* ---- where a fleet goes and what it does ------------------------------------------------------------------------------------------------------ */

static bool task_not_done(const struct Waypoint *point) { return (point->flags & WAYPOINT_TASK_NOT_DONE) != 0; }
static uint16_t order_type(uint16_t order) { return order >> ORDER_TYPE_SHIFT; }
static bool waits_for_cargo(const struct Waypoint *here, uint16_t kinds)
{
  for (uint16_t kind = 0; kind < kinds; kind++)
    if (order_type(here->cargo_orders[kind]) == ORDER_WAIT_FOR_PERCENT) return true;
  return false;
}
/* Does the fleet leave this year? It stays for good when it has nowhere to go or its task uses it up. */
enum Departure { LEAVES, DELAYED, STAYS };
static enum Departure departure(uint32_t which)
{
  const struct Waypoint *here = waypoint(which, 0);
  if ((int16_t)fleet(which)->waypoint_count <= 1) return STAYS;
  if (!task_not_done(here)) return LEAVES;
  switch (here->flags & WAYPOINT_TASK_MASK) {
    case WAYPOINT_TASK_TRANSPORT: return waits_for_cargo(here, CARGO_FUEL + 1) ? DELAYED : LEAVES;
    case WAYPOINT_TASK_COLONIZE: return (here->flags & WAYPOINT_TARGET_MASK) == WAYPOINT_TARGET_PLANET ? STAYS : LEAVES;
    case WAYPOINT_TASK_MERGE: case WAYPOINT_TASK_SCRAP: return STAYS;
    case WAYPOINT_TASK_LAY_MINES: return DELAYED;
    default: return LEAVES;
  }
}

/* fleet_destination_text: the name of the next waypoint of a fleet.
 * Tag: 32:0x35f0 FUN_10f8_35f0, FAR CDECL (fleet: far pointer, dc: gets the colour for a delayed fleet, or 0); AX = near pointer to the text. */
DECOMP(32, 0x35f0, fleet_destination_text, FAR_CDECL)
uint16_t fleet_destination_text(uint32_t which, uint16_t dc)
{
  enum { FRAME = 20, TARGET_SHIFT = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t text = g_none_text;
  enum Departure when = departure(which);
  if (when == DELAYED) {
    if (dc != 0) SetTextColor(dc, DARK_RED);
    text = game_text(DELAYED_TEXT);
  } else if (when == LEAVES) {
    const struct Waypoint *next = waypoint(which, 1);
    text = CALL16(waypoint_target_text, (next->flags & WAYPOINT_TARGET_MASK) >> TARGET_SHIFT, next->target_id, next->x, next->y);
  }
  FRAME_LEAVE();
  return text;
}

/* fleet_does_not_leave: has a fleet no destination it goes to this year?
 * Tag: 32:0x36d6 FUN_10f8_36d6, FAR CDECL (fleet: far pointer); AX = 1 or 0. */
DECOMP(32, 0x36d6, fleet_does_not_leave, FAR_CDECL)
uint16_t fleet_does_not_leave(uint32_t which) { return departure(which) != LEAVES; }

/* The number a text starts with. */
static uint16_t number_in(const uint8_t *text)
{
  uint16_t number = 0;
  for (; *text >= '0' && *text <= '9'; text++) number = (uint16_t)(10 * number + *text - '0');
  return number;
}

/* fleet_eta_text: how long a fleet travels to its next waypoint.
 * Tag: 32:0x3758 FUN_10f8_3758, FAR CDECL (dc: gets the colour red when the fuel does not last, or 0, fleet: far pointer, years: near pointer or 0);
 * AX = near pointer to the text. *years = the number in the text, 32000 when there is none, 0 when the fleet does not leave. */
DECOMP(32, 0x3758, fleet_eta_text, FAR_CDECL)
uint16_t fleet_eta_text(uint16_t dc, uint32_t which, uint16_t years)
{
  enum { FRAME = 24, NEVER = 32000 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t text = g_none_text, number = 0;
  if (departure(which) == LEAVES) {
    text = DS_TEXT_BUFFER;
    CALL(route_time_text, dc, ARG32(which), DS_TEXT_BUFFER, 1, 1);
    if (dc != 0 && !has_fuel(which)) SetTextColor(dc, RED);
    number = number_in(LINN(DS_TEXT_BUFFER));
    if (number == 0) number = NEVER;
  }
  if (years != 0) NEAR_AT(uint16_ua, years) = number;
  FRAME_LEAVE();
  return text;
}

/* A text of the game and a number, written to the text buffer. */
static uint16_t text_and_number(uint16_t format, uint16_t text, uint16_t number)
{
  push16(number);
  print_long(ds_far(DS_TEXT_BUFFER), format, ds_far(text));
  drop_words(1);
  return DS_TEXT_BUFFER;
}
/* The name of a ready-made set of orders (Quick Load, Quick Drop and Wait Load come with the game) that the waypoint has, or 0. */
static uint16_t order_set_name(const struct Waypoint *point)
{
  for (uint16_t n = 0; n < ZIP_ORDER_SETS; n++) {
    uint16_t at = (uint16_t)(DS_ZIP_ORDER_SETS + n * sizeof(struct ZipOrderSet));
    const struct ZipOrderSet *set = &NEAR_AT(struct ZipOrderSet, at);
    if (set->in_use != 0 && memcmp(set->orders, point->cargo_orders, sizeof set->orders) == 0) return (uint16_t)(at + offsetof(struct ZipOrderSet, name));
  }
  uint16_t minerals = order_type(point->cargo_orders[0]), colonists = order_type(point->cargo_orders[CARGO_COLONISTS]);
  if (order_type(point->cargo_orders[CARGO_FUEL]) != ORDER_LOAD_DUNNAGE) return 0;
  if (colonists != ORDER_NONE && (colonists != ORDER_UNLOAD_ALL || minerals != ORDER_UNLOAD_ALL)) return 0;
  for (uint16_t mineral = 1; mineral < MINERAL_COUNT; mineral++)
    if (order_type(point->cargo_orders[mineral]) != minerals) return 0;
  switch (minerals) {
    case ORDER_LOAD_ALL: return NEAR_AT(uint16_ua, DS_FIXED_ORDER_NAMES);
    case ORDER_UNLOAD_ALL: return NEAR_AT(uint16_ua, DS_FIXED_ORDER_NAMES + 2);
    case ORDER_WAIT_FOR_PERCENT: return NEAR_AT(uint16_ua, DS_FIXED_ORDER_NAMES + 4);
    default: return 0;
  }
}
/* The orders of a transport task: the one with the highest number stands for all of them, and *color is its kind of cargo. */
static uint16_t transport_text(const struct Waypoint *point, uint16_t color)
{
  enum { DOTS = 3 };
  uint16_t text = order_set_name(point);
  if (text != 0) return text;
  uint16_t type = ORDER_NONE, kind = 0;
  for (int16_t n = CARGO_FUEL; n >= 0; n--)
    if (order_type(point->cargo_orders[n]) > type) {
      type = order_type(point->cargo_orders[n]);
      kind = (uint16_t)n;
    }
  if (type == ORDER_NONE) return game_text(TRANSPORT_TEXT);
  uint16_t amount = point->cargo_orders[kind] & ORDER_AMOUNT_MASK, format = kind == CARGO_FUEL ? DS_FUEL_ORDER : DS_CARGO_ORDER;
  NEAR_AT(uint16_ua, color) = kind;
  switch (type) {
    case ORDER_LOAD_ALL: case ORDER_UNLOAD_ALL: return game_text((uint16_t)(NO_ORDER_TEXT + type));
    case ORDER_LOAD_DUNNAGE: return game_text(kind == CARGO_FUEL ? LOAD_OPTIMAL_TEXT : NO_ORDER_TEXT + ORDER_LOAD_DUNNAGE);
    case ORDER_FILL_TO_PERCENT: case ORDER_WAIT_FOR_PERCENT: format = DS_PERCENT_ORDER; break;
    case ORDER_UNLOAD_EXACT: case ORDER_SET_AMOUNT: case ORDER_SET_WAYPOINT: break;
    default: return g_none_text;
  }
  text = game_text((uint16_t)(NO_ORDER_TEXT + type));
  NEAR_AT(uint8_t, text + text_length(text) - DOTS) = 0;
  return text_and_number(format, text, amount);
}
static uint16_t task_text(const struct Waypoint *point, uint16_t color)
{
  enum { MOST_YEARS = 5, MOST_RANGE = 11, RANGE_STEP = 50 };
  uint16_t task = point->flags & WAYPOINT_TASK_MASK, text = (uint16_t)(NO_TASK_TEXT + task);
  switch (task) {
    case WAYPOINT_TASK_TRANSPORT: return transport_text(point, color);
    case WAYPOINT_TASK_LAY_MINES: /* for some years; then the word is not a warp */
      if (point->patrol_warp < MOST_YEARS) return text_and_number(DS_YEARS_ORDER, game_text(text), (uint16_t)(point->patrol_warp + 1));
      break;
    case WAYPOINT_TASK_PATROL:
      if (point->patrol_range < MOST_RANGE) return text_and_number(DS_RANGE_ORDER, game_text(text), (uint16_t)((point->patrol_range + 1) * RANGE_STEP));
      break;
    default: return game_text(text);
  }
  CALL(load_string_near, text, DS_TEXT_BUFFER);
  return DS_TEXT_BUFFER;
}

/* fleet_task_text: what a fleet does: the task at its place while it is not done, else the one at the next waypoint.
 * Tag: 32:0x38b4 FUN_10f8_38b4, FAR CDECL (fleet: far pointer, color: near pointer); AX = near pointer to the text.
 * *color = the kind of cargo that the text is about, -1 = none. Two things that are kept: an order to wait for fuel does not keep the task at this place,
 * and "Load Exactly" has no text. */
DECOMP(32, 0x38b4, fleet_task_text, FAR_CDECL)
uint16_t fleet_task_text(uint32_t which, uint16_t color)
{
  enum { FRAME = 32 };
  FRAME_ENTER_REGS(FRAME, 2);
  NEAR_AT(uint16_ua, color) = (uint16_t)PLAIN;
  const struct Waypoint *point = waypoint(which, 0);
  bool stays = false;
  if (task_not_done(point)) {
    switch (point->flags & WAYPOINT_TASK_MASK) {
      case WAYPOINT_TASK_TRANSPORT: stays = waits_for_cargo(point, CARGO_COLONISTS + 1); break;
      case WAYPOINT_TASK_COLONIZE: case WAYPOINT_TASK_MERGE: case WAYPOINT_TASK_SCRAP: case WAYPOINT_TASK_LAY_MINES: case WAYPOINT_TASK_ROUTE: stays = true; break;
      default: break;
    }
  }
  if (!stays && (int16_t)fleet(which)->waypoint_count > 1) point = waypoint(which, 1);
  uint16_t text = task_not_done(point) ? task_text(point, color) : g_none_text;
  FRAME_LEAVE();
  return text;
}

/* ---- sorting ---------------------------------------------------------------------------------------------------------------------------------- */

/* The rows of a report in the order of the tables, written to `list`; the answer is their number. */
static int16_t own_planets(uint16_t list)
{
  int16_t rows = 0;
  uint16_t end = (uint16_t)(g_planet_table + g_planet_count * sizeof(struct Planet));
  uint16_t n = 0;
  for (uint16_t at = g_planet_table; at < end; at = (uint16_t)(at + sizeof(struct Planet)), n++) {
    const struct Planet *home = FAR_REC(struct Planet, g_planet_table_segment, at);
    if (home->owner == g_current_player && home->info_level == ALL_KNOWN) NEAR_AT(uint16_ua, list + 2 * rows++) = n;
  }
  return rows;
}
static int16_t fleets_of(uint16_t list, bool own, int16_t most)
{
  int16_t rows = 0;
  for (int16_t n = 0; n < (int16_t)g_fleet_count && rows < most; n++) {
    uint32_t which = fleet_table_entry((uint16_t)n);
    if (which == 0) break;
    bool is_own = (fleet(which)->id >> FLEET_OWNER_SHIFT & FLEET_OWNER_MASK) == g_current_player;
    if (is_own == own) NEAR_AT(uint16_ua, list + 2 * rows++) = (uint16_t)n;
  }
  return rows;
}
static int16_t every_battle(uint16_t list)
{
  int16_t rows = CALLS(count_battles);
  for (int16_t n = 0; n < rows; n++) NEAR_AT(uint16_ua, list + 2 * n) = (uint16_t)n;
  return rows;
}

/* sort_report: find the rows of a report and put them into the order of a column.
 * Tag: 32:0x3bb2 FUN_10f8_3bb2, FAR CDECL (kind: REPORT_*, column); no result.
 * The report is g_report. Without a window an order that is up to date stays as it is. The fleets of others and the battles share one list, so sorting
 * one of them spoils the other. */
DECOMP(32, 0x3bb2, sort_report, FAR_CDECL)
void sort_report(uint16_t kind, uint16_t column)
{
  enum { FRAME = 2062, LIST_AT = -2062, MOST_OTHERS = 1020 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (report()->sort_column != column) {
    g_second_sort_column = report()->sort_column;
    g_second_sort_cargo = report()->sort_cargo;
    g_second_sort_ascending = report()->ascending;
    report()->sort_column = column;
    g_program_flags_e |= FLAG_E_REPORTS_CHANGED;
  }
  if ((g_report_window == 0 && report()->sorted != 0) || kind > REPORT_BATTLES) {
    FRAME_LEAVE();
    return;
  }
  uint16_t list = bp_near(LIST_AT);
  int16_t rows = 0;
  switch (kind) {
    case REPORT_PLANETS:
      g_report_order = g_planet_report_order;
      rows = own_planets(list);
      break;
    case REPORT_FLEETS:
      g_report_order = g_fleet_report_order;
      rows = fleets_of(list, true, INT16_MAX);
      break;
    case REPORT_OTHER_FLEETS:
      g_report_order = g_other_report_order;
      g_battle_report_sorted = 0;
      rows = fleets_of(list, false, MOST_OTHERS);
      break;
    default:
      g_report_order = g_other_report_order;
      g_other_fleet_report_sorted = 0;
      rows = every_battle(list);
  }
  report()->row_count = rows;
  CALL(crt_qsort, list, rows, sizeof(uint16_t), ARG32((uint32_t)FN_compare_report_rows));
  if (rows > 0) memcpy(LIN(g_report_order), LINN(list), (uint16_t)(2 * rows));
  report()->sorted = 1;
  FRAME_LEAVE();
}

/* The frame of compare_report_rows. */
enum { COMPARE_FRAME = 140, FIRST_TEXT_AT = -140, AMOUNTS_AT = -58, SECOND_VALUE_AT = -34, FIRST_VALUE_AT = -32, SECOND_LEAK_AT = -18, FIRST_LEAK_AT = -14 };
struct RowPair { uint32_t first, second; }; /* far pointers to two planets, fleets or battles */

static int16_t sign_of(int32_t difference) { return difference < 0 ? -1 : difference > 0; }
static int16_t order_of(uint32_t first, uint32_t second) { return sign_of((int32_t)(first - second)); }
static int16_t text_order(const void *first, const void *second) { return sign_of(strcmp(first, second)); }
/* The texts of two rows share a buffer, so the first one is put away. */
static void keep_first_text(uint16_t text) { strcpy(LINN(bp_near(FIRST_TEXT_AT)), LINN(text)); }
static int16_t compare_with_first(uint16_t text) { return text_order(LINN(bp_near(FIRST_TEXT_AT)), LINN(text)); }
static int16_t compare_places(uint16_t first_planet, uint32_t first_xy, uint16_t second_planet, uint32_t second_xy)
{
  uint16_t text = place_text(first_planet, first_xy, bp_far(FIRST_TEXT_AT));
  if (text != bp_near(FIRST_TEXT_AT)) keep_first_text(text);
  return compare_with_first(place_text(second_planet, second_xy, ds_far(DS_TEXT_BUFFER)));
}
/* What is there comes before what is not; true when both are there and have to be compared. */
static bool both_present(bool first, bool second, int16_t *result)
{
  *result = first ? -1 : second;
  return first && second;
}
static int16_t compare_starbases(const struct RowPair *rows)
{
  int16_t result;
  if (!both_present(has_starbase(rows->first), has_starbase(rows->second), &result)) return result;
  return text_order(LIN(design_name(starbase_design_at(planet(rows->first), g_current_player))), LIN(design_name(starbase_design_at(planet(rows->second), g_current_player))));
}
static int16_t compare_targets(uint16_t first, uint16_t second)
{
  int16_t result;
  if (!both_present((first & PLANET_ROUTE_TARGET_MASK) != 0, (second & PLANET_ROUTE_TARGET_MASK) != 0, &result)) return result;
  keep_first_text(target_text(first));
  return compare_with_first(target_text(second));
}
static int16_t compare_production(const struct RowPair *rows)
{
  enum { SKIPPED = 6 }; /* what a line of the list has before the name */
  CALL(fill_production_list, 0, ARG32(0), ARG32(rows->first));
  keep_first_text(DS_TEXT_BUFFER);
  CALL(fill_production_list, 0, ARG32(0), ARG32(rows->second));
  return text_order(LINN(bp_near(FIRST_TEXT_AT + SKIPPED)), LINN((uint16_t)(DS_TEXT_BUFFER + SKIPPED)));
}
/* A planet without defenses gets a number far above any coverage. */
static float coverage_rank(uint32_t which, int16_t leak_at)
{
  return defenses(planet(which)) == 0 ? NEAR_AT(FloatUA, DS_NO_DEFENSE_RANK) : defense_coverage(which, leak_at);
}
static int16_t compare_coverage(const struct RowPair *rows)
{
  float first = coverage_rank(rows->first, FIRST_LEAK_AT), second = coverage_rank(rows->second, SECOND_LEAK_AT);
  return second > first ? -1 : second < first;
}
/* The amount of one mineral, or of all of them. */
static uint32_t mineral_amount(uint32_t which, uint16_t column, uint16_t cargo)
{
  if (column == PLANET_MINING_RATE) CALL(planet_mineral_output, ARG32(which), bp_near(AMOUNTS_AT), ARG32(UINT32_MAX), 0);
  uint32_t sum = 0;
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
    if (cargo != EVERY_MINERAL && cargo != mineral) continue;
    if (column == PLANET_MINERALS) sum += planet(which)->surface_cargo[mineral];
    else if (column == PLANET_MINING_RATE) sum += BP_LOCAL(uint32_ua, AMOUNTS_AT + mineral * 4);
    else sum += planet(which)->mineral_concentration[mineral];
  }
  return sum;
}
static uint16_t planet_number(uint32_t which, uint16_t column)
{
  switch (column) {
    case PLANET_POPULATION: return (uint16_t)population(which);
    case PLANET_CAPACITY: return CALL16(planet_capacity_percent, ARG32(which));
    case PLANET_VALUE: return CALL16(planet_value, ARG32(which), g_current_player);
    case PLANET_MINES: return mines(planet(which));
    case PLANET_FACTORIES: return factories(planet(which));
    case PLANET_RESOURCES: return CALL16(planet_resources_per_year, ARG32(which), g_current_player);
    default: return 0;
  }
}
static int16_t compare_planets(const struct RowPair *rows, uint16_t column, uint16_t cargo)
{
  switch (column) {
    case PLANET_NAME:
      keep_first_text(CALL16(planet_name_text, planet(rows->first)->id));
      return compare_with_first(CALL16(planet_name_text, planet(rows->second)->id));
    case PLANET_STARBASE: return compare_starbases(rows);
    case PLANET_PRODUCTION: return compare_production(rows);
    case PLANET_DEFENSES: return compare_coverage(rows);
    case PLANET_DRIVER: return compare_targets(planet(rows->first)->driver_target, planet(rows->second)->driver_target);
    case PLANET_ROUTE: return compare_targets(planet(rows->first)->route_target, planet(rows->second)->route_target);
    case PLANET_MINERALS: case PLANET_MINING_RATE: case PLANET_CONCENTRATION: {
      uint32_t first = mineral_amount(rows->first, column, cargo), second = mineral_amount(rows->second, column, cargo);
      return column == PLANET_MINERALS ? order_of(first, second) : diff16((uint16_t)first, (uint16_t)second);
    }
    default: {
      uint16_t first = planet_number(rows->first, column);
      return diff16(first, planet_number(rows->second, column));
    }
  }
}

/* The main designs by name, then by the number of ships, the slot and the number of other designs. */
static int16_t compare_compositions(const struct RowPair *rows, bool other)
{
  uint16_t first = CALL16(fleet_main_design, ARG32(rows->first), bp_near(FIRST_VALUE_AT));
  uint16_t second = CALL16(fleet_main_design, ARG32(rows->second), bp_near(SECOND_VALUE_AT));
  int16_t result = 0;
  if (first != second) result = text_order(LIN(composition_name(rows->first, first, other)), LIN(composition_name(rows->second, second, other)));
  if (result == 0) result = diff16(fleet(rows->first)->ship_count[first], fleet(rows->second)->ship_count[second]);
  if (result == 0) result = diff16(first, second);
  return result != 0 ? result : diff16(BP_LOCAL(uint16_ua, FIRST_VALUE_AT), BP_LOCAL(uint16_ua, SECOND_VALUE_AT));
}
static int16_t compare_tasks(const struct RowPair *rows)
{
  keep_first_text(CALL16(fleet_task_text, ARG32(rows->first), bp_near(FIRST_VALUE_AT)));
  int16_t result = compare_with_first(CALL16(fleet_task_text, ARG32(rows->second), bp_near(SECOND_VALUE_AT)));
  if (result != 0) return result;
  return sign_of(BP_LOCAL(int16_ua, FIRST_VALUE_AT) - BP_LOCAL(int16_ua, SECOND_VALUE_AT));
}
static int16_t compare_arrivals(const struct RowPair *rows)
{
  CALL(fleet_eta_text, 0, ARG32(rows->first), bp_near(FIRST_VALUE_AT));
  CALL(fleet_eta_text, 0, ARG32(rows->second), bp_near(SECOND_VALUE_AT));
  return diff16(BP_LOCAL(uint16_ua, FIRST_VALUE_AT), BP_LOCAL(uint16_ua, SECOND_VALUE_AT));
}
static uint32_t cargo_amount(uint32_t which, uint16_t cargo)
{
  if (cargo != EVERY_CARGO) return fleet(which)->cargo[cargo];
  uint32_t sum = 0;
  for (uint16_t kind = 0; kind <= CARGO_COLONISTS; kind++) sum += fleet(which)->cargo[kind];
  return sum;
}
static int16_t compare_descriptions(const struct RowPair *rows)
{
  keep_first_text(CALL16(fleet_description, fleet(rows->first)->id));
  return compare_with_first(CALL16(fleet_description, fleet(rows->second)->id));
}
static int16_t compare_fleet_places(const struct RowPair *rows)
{
  const struct Fleet *first = fleet(rows->first), *second = fleet(rows->second);
  return compare_places(first->planet_id, first->xy, second->planet_id, second->xy);
}
static int16_t compare_fleets(const struct RowPair *rows, uint16_t column, uint16_t *cargo)
{
  switch (column) {
    case FLEET_NAME: return compare_descriptions(rows);
    case FLEET_ID: return sign_of((int16_t)fleet(rows->first)->id - (int16_t)fleet(rows->second)->id);
    case FLEET_LOCATION: return compare_fleet_places(rows);
    case FLEET_DESTINATION:
      keep_first_text(CALL16(fleet_destination_text, ARG32(rows->first), 0));
      return compare_with_first(CALL16(fleet_destination_text, ARG32(rows->second), 0));
    case FLEET_ETA: return compare_arrivals(rows);
    case FLEET_TASK: return compare_tasks(rows);
    case FLEET_FUEL:
      *cargo = CARGO_FUEL;
      return order_of(fleet(rows->first)->fuel, fleet(rows->second)->fuel);
    case FLEET_CARGO: return order_of(cargo_amount(rows->first, *cargo), cargo_amount(rows->second, *cargo));
    case FLEET_COMPOSITION: return compare_compositions(rows, false);
    case FLEET_CLOAK: {
      int16_t first = CALLS(fleet_cloak_percent, ARG32(rows->first));
      return sign_of(first - CALLS(fleet_cloak_percent, ARG32(rows->second)));
    }
    case FLEET_PLAN: return (int16_t)(fleet(rows->first)->battle_plan - fleet(rows->second)->battle_plan);
    case FLEET_MASS: {
      uint32_t first = CALL(fleet_total_mass, ARG32(rows->first));
      return order_of(first, CALL(fleet_total_mass, ARG32(rows->second)));
    }
    default: return 0;
  }
}
static int16_t compare_other_fleets(const struct RowPair *rows, uint16_t column)
{
  switch (column) {
    case FLEET_NAME: return compare_descriptions(rows);
    case FLEET_ID: return sign_of(plain_fleet_number(rows->first) - plain_fleet_number(rows->second));
    case FLEET_LOCATION: return compare_fleet_places(rows);
    case OTHER_WARP: return sign_of(seen_warp(rows->first) - seen_warp(rows->second));
    case OTHER_MASS: return order_of(seen_mass(rows->first), seen_mass(rows->second));
    case OTHER_COMPOSITION: return compare_compositions(rows, true);
    default:
      if (column > OTHER_UTILITY) return 0;
      return order_of((uint32_t)ships_of_kind(rows->first, hull_of_column(column)), (uint32_t)ships_of_kind(rows->second, hull_of_column(column)));
  }
}
static uint32_t battle_number(uint32_t which, uint16_t column)
{
  if (column == BATTLE_SIDES) return battle(which)->side_count;
  if (column != BATTLE_STARBASE) return ships_in_battle(which, column);
  uint32_t own = CALL(count_battle_ships, ARG32(which), OWN_STARBASES);
  return own != 0 ? own : 2 * CALL(count_battle_ships, ARG32(which), STARBASES_OF_OTHERS);
}
static int16_t compare_battles(const struct RowPair *rows, uint16_t column)
{
  if (rows->first == 0 || rows->second == 0 || column >= BATTLE_COLUMNS) return 0;
  const struct BattleRecord *first = battle(rows->first), *second = battle(rows->second);
  if (column == BATTLE_LOCATION) return compare_places(first->planet_id, first->xy, second->planet_id, second->xy);
  uint32_t number = battle_number(rows->first, column);
  return order_of(number, battle_number(rows->second, column));
}
static int16_t compare_by_column(uint16_t kind, uint16_t column, uint16_t *cargo, uint16_t first, uint16_t second)
{
  struct RowPair rows;
  switch (kind) {
    case REPORT_PLANETS:
      rows = (struct RowPair){planet_entry(first), planet_entry(second)};
      return compare_planets(&rows, column, *cargo);
    case REPORT_FLEETS: case REPORT_OTHER_FLEETS:
      rows = (struct RowPair){fleet_table_entry(first), fleet_table_entry(second)};
      return kind == REPORT_FLEETS ? compare_fleets(&rows, column, cargo) : compare_other_fleets(&rows, column);
    case REPORT_BATTLES:
      rows.first = CALL(nth_battle, first);
      rows.second = CALL(nth_battle, second);
      return compare_battles(&rows, column);
    default: return 0;
  }
}

/* compare_report_rows: the order of two rows of the report, by the column it is sorted by and, when that says nothing, by the one before.
 * Tag: 32:0x3dc6 FUN_10f8_3dc6, FAR CDECL (first, second: near pointers to numbers of planets, fleets or battles); AX below, equal to or above 0.
 * Differences are taken in 16 bits, so the populations of large planets can come out in the wrong order. */
DECOMP(32, 0x3dc6, compare_report_rows, FAR_CDECL)
int16_t compare_report_rows(uint16_t first, uint16_t second)
{
  FRAME_ENTER_REGS(COMPARE_FRAME, 2);
  uint16_t kind = report()->kind, column = report()->sort_column, cargo = report()->sort_cargo, ascending = report()->ascending;
  int16_t result;
  for (bool again = false;; again = true) {
    result = compare_by_column(kind, column, &cargo, NEAR_AT(uint16_ua, first), NEAR_AT(uint16_ua, second));
    if (ascending == 0) result = (int16_t)(uint16_t)-result;
    if (result != 0 || again || (column == g_second_sort_column && cargo == g_second_sort_cargo) || (int16_t)g_second_sort_column < 0) break;
    column = g_second_sort_column;
    cargo = g_second_sort_cargo;
    ascending = g_second_sort_ascending;
  }
  FRAME_LEAVE();
  return result;
}

/* ---- the menu of a heading -------------------------------------------------------------------------------------------------------------------- */

/* The frame of column_menu: the texts of the lines, near pointers to them, and the parts that the texts are made of. */
enum { MENU_FRAME = 1854, MENU_TEXTS_AT = -1852, MENU_LABELS_AT = -252, COLUMN_WORD_AT = -124, CAPTION_AT = -74, MENU_TEXT_SIZE = 50, MENU_LINES = 32 };
enum { MENU_SEPARATOR = 255, NO_LINE = -1 };

static uint16_t menu_text(int16_t line) { return bp_near((int16_t)(MENU_TEXTS_AT + line * MENU_TEXT_SIZE)); }
static void separator_line(int16_t line)
{
  NEAR_AT(uint8_t, menu_text(line)) = MENU_SEPARATOR;
  NEAR_AT(uint8_t, menu_text(line) + 1) = 0;
}
/* "<text of the game><caption>" and, when asked for, " column". */
static void caption_line(int16_t line, uint16_t number, bool with_column)
{
  uint16_t length = CALL16(load_string_near, number, menu_text(line));
  strcpy(LINN((uint16_t)(menu_text(line) + length)), LINN(bp_near(CAPTION_AT)));
  if (!with_column) return;
  CALL(load_string_near, COLUMN_TEXT, bp_near(COLUMN_WORD_AT));
  strcat(LINN(menu_text(line)), LINN(bp_near(COLUMN_WORD_AT)));
}
static bool has_cargo_lines(uint16_t column)
{
  if (report()->kind == REPORT_PLANETS) return column == PLANET_MINERALS || column == PLANET_MINING_RATE || column == PLANET_CONCENTRATION;
  return report()->kind == REPORT_FLEETS && column == FLEET_CARGO;
}
static int16_t cargo_kinds(void) { return report()->kind == REPORT_FLEETS ? 4 : 3; }
/* A block of lines about sorting: one line, or a title with the kinds of cargo and their sum below it. */
static int16_t sort_lines(int16_t line, uint16_t number, bool with_cargo)
{
  caption_line(line++, number, false);
  if (!with_cargo) return line;
  strcpy(LINN(menu_text(line)), LINN(menu_text((int16_t)(line - 1))));
  NEAR_AT(uint8_t, menu_text((int16_t)(line - 1))) = 0;
  line++;
  for (int16_t kind = 0; kind < cargo_kinds(); kind++) strcpy(LINN(menu_text(line++)), LINN(g_cargo_names[kind]));
  separator_line(line++);
  strcpy(LINN(menu_text(line++)), LINN(DS_WEIGHTED_AVERAGE));
  NEAR_AT(uint8_t, menu_text(line++)) = 0;
  return line;
}
/* Sort by the column. With kinds of cargo a block of the menu has `lines_around` lines besides them. A bug that is kept: the line about the sum of the
 * first block of the fleets is one too far down, so it sorts in reverse. */
static void sort_by_choice(uint16_t column, int16_t choice, int16_t lines_around)
{
  g_second_sort_column = report()->sort_column;
  g_second_sort_cargo = report()->sort_cargo;
  g_second_sort_ascending = report()->ascending;
  report()->sort_column = column;
  if (lines_around == 0) {
    report()->ascending = choice < 1;
  } else {
    report()->sort_cargo = (uint16_t)imod16((int16_t)(choice - 2), (int16_t)(lines_around + cargo_kinds()));
    if ((int16_t)report()->sort_cargo > cargo_kinds()) report()->sort_cargo = (uint16_t)cargo_kinds();
    report()->ascending = lines_around + 2 > choice;
  }
  CALL(sort_report, report()->kind, column);
}

/* column_menu: the menu of the heading of a column: sort by it, hide it, or show a column that is hidden.
 * Tag: 32:0x4e6a FUN_10f8_4e6a, FAR CDECL (x, y, column, right_button); no result. */
DECOMP(32, 0x4e6a, column_menu, FAR_CDECL)
void column_menu(uint16_t x, uint16_t y, uint16_t column, uint16_t right_button)
{
  FRAME_ENTER_REGS(MENU_FRAME, 2);
  uint8_t hidden_columns[MENU_LINES];
  uint16_t dc = GetDC(g_report_window);
  CALL(column_caption, report()->kind, column, bp_near(CAPTION_AT), dc);
  bool with_cargo = has_cargo_lines(column);
  int16_t line = sort_lines(0, SORT_TEXT, with_cargo);
  line = sort_lines(line, SORT_TEXT + 1, with_cargo);
  separator_line(line++);
  int16_t hide_line = line, sort_end = line;
  caption_line(line++, HIDE_TEXT, true);
  separator_line(line++);
  if (column == 0) { /* the names always stay */
    line = (int16_t)(line - 2);
    hide_line = NO_LINE;
  }
  int16_t first_hidden = line;
  for (int16_t n = 0; n < report()->column_count; n++) {
    if ((report()->shown_columns & (uint32_t)1 << n) != 0) continue;
    CALL(column_caption, report()->kind, n, bp_near(CAPTION_AT), dc);
    caption_line(line, SHOW_TEXT, true);
    hidden_columns[line++] = (uint8_t)n;
  }
  if (line == first_hidden) line--;
  ReleaseDC(g_report_window, dc);
  for (int16_t n = 0; n < line; n++) BP_LOCAL(uint16_ua, MENU_LABELS_AT + 2 * n) = NEAR_AT(uint8_t, menu_text(n)) != 0 ? menu_text(n) : 0;
  int16_t choice = CALLS(popup_menu_choose, g_report_window, x, y, line, 0, bp_near(MENU_LABELS_AT), NO_LINE, right_button);
  if (choice >= 0) {
    g_program_flags_e |= FLAG_E_REPORTS_CHANGED;
    if (choice < sort_end) {
      sort_by_choice(column, choice, with_cargo ? 5 : 0);
    } else if (choice == hide_line) {
      report()->shown_columns &= ~((uint32_t)1 << column);
      CALL(place_column_bar);
    } else if (choice >= first_hidden) {
      report()->shown_columns |= (uint32_t)1 << hidden_columns[choice];
      CALL(place_column_bar);
    }
    InvalidateRect(g_report_window, 0, 1);
  }
  FRAME_LEAVE();
}

/* report_changed: the things in a report changed: paint its window again, and sort it when that is asked for.
 * Tag: 32:0x5308 FUN_10f8_5308, FAR CDECL (kind: REPORT_PLANETS or REPORT_FLEETS, or the kind of the open report; how: 0 = only paint it, 1 = sort it,
 * 2 = sort it and paint the headings too); no result.
 * Bugs that are kept: how = 0 marks the open report as not sorted, also when it is one of another kind, and without an open report leaves g_report set. */
DECOMP(32, 0x5308, report_changed, FAR_CDECL)
void report_changed(uint16_t kind, uint16_t how)
{
  enum { FRAME = 18, BOX_AT = -18, WHOLE_WINDOW = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  if ((g_program_flags_a & FLAG_A_MAKING_TURNS) != 0 || g_computer_player_runs != 0) {
    FRAME_LEAVE();
    return;
  }
  uint16_t open_report = g_report, closed_report = kind == REPORT_PLANETS ? DS_PLANET_REPORT : DS_FLEET_REPORT;
  uint32_t open_order = g_report_order;
  if (g_report_window != 0 && report()->kind == kind) {
    GetClientRect(g_report_window, bp_far(BOX_AT));
    if (how != WHOLE_WINDOW) {
      RectUA *box = &BP_LOCAL(RectUA, BOX_AT);
      box->top = heading_height();
      box->bottom = (int16_t)(box->top + rows_height());
    }
    InvalidateRect(g_report_window, bp_far(BOX_AT), how == WHOLE_WINDOW);
    g_program_flags_d |= FLAG_D_REPAINT_CELLS;
  } else if (open_report == 0 || (how != 0 && report()->kind != kind)) {
    g_report = closed_report;
  }
  bool other_report = g_report != open_report;
  report()->sorted = 0;
  if (how != 0) {
    CALL(sort_report, report()->kind, report()->sort_column);
    if (other_report) {
      g_report = open_report;
      if (open_report != 0) g_report_order = open_order;
    }
  }
  FRAME_LEAVE();
}

/* ---- a click on a cell ------------------------------------------------------------------------------------------------------------------------- */

enum { CLICK_FRAME = 58, HIT_AT = -58, BATTLE_PLACE_AT = -26, MINING_AT = -42 };

static void show_popup(uint16_t kind, int16_t x, int16_t y)
{
  INFO_WORD(INFO_KIND) = kind;
  CALL(show_info_popup, g_report_window, x, y);
}
static void show_starbase(int16_t x, int16_t y)
{
  INFO_DWORD(INFO_DESIGN) = starbase_design_at(cursor_planet(), g_current_player);
  INFO_WORD(INFO_IS_FOREIGN) = 0;
  INFO_WORD(INFO_SHOWS_DAMAGE) = 1;
  INFO_DWORD(INFO_IS_TOKEN) = 0;
  show_popup(INFO_KIND_DESIGN, x, y);
}
static void show_installations(uint16_t column, int16_t x, int16_t y)
{
  bool is_factories = column == PLANET_FACTORIES;
  uint32_t home = ds_far(DS_CURSOR_PLANET);
  INFO_WORD(INFO_PLANET) = cursor_planet()->id;
  INFO_WORD(INFO_ARE_FACTORIES) = is_factories;
  if (is_factories) {
    INFO_WORD(INFO_FULL_COUNT) = CALL16(planet_full_factories, ARG32(home), g_current_player);
    INFO_WORD(INFO_BUILT) = factories(cursor_planet());
    INFO_WORD(INFO_OPERABLE) = CALL16(planet_max_factories, ARG32(home), g_current_player, 0);
  } else {
    INFO_WORD(INFO_FULL_COUNT) = CALL16(planet_full_mines, ARG32(home), g_current_player);
    INFO_WORD(INFO_BUILT) = mines(cursor_planet());
    INFO_WORD(INFO_OPERABLE) = CALL16(planet_max_mines, ARG32(home), g_current_player, 0);
  }
  show_popup(INFO_KIND_MINE_FACTORY, x, y);
}
/* The mineral in whose third of the column the mouse is. A click behind the last one counts as a fourth, but the window
 * never sends one. */
static int16_t mineral_under(int16_t column, int16_t x)
{
  int16_t left = 2, mineral = 0;
  for (int16_t n = 0; n < column; n++)
    if (column_is_visible(n)) left = (int16_t)(left + column_width(n));
  int16_t width = column_width(column), end = width;
  while (mineral < MINERAL_COUNT && end / 3 <= (int16_t)(x - left)) {
    end = (int16_t)(end + width);
    mineral++;
  }
  return mineral;
}
static void show_mineral(int16_t column, int16_t x, int16_t y)
{
  int16_t mineral = mineral_under(column, x);
  INFO_DWORD(INFO_MINERAL) = (uint32_t)(int32_t)mineral;
  INFO_DWORD(INFO_ON_SURFACE) = cursor_planet()->surface_cargo[mineral];
  INFO_DWORD(INFO_CONCENTRATION) = NEAR_AT(uint8_t, DS_CURSOR_PLANET + offsetof(struct Planet, mineral_concentration) + (uint16_t)mineral);
  CALL(planet_mineral_output, ARG32(ds_far(DS_CURSOR_PLANET)), bp_near(MINING_AT), ARG32(UINT32_MAX), 0);
  INFO_DWORD(INFO_MINED) = BP_LOCAL(uint32_ua, MINING_AT + mineral * 4);
  show_popup(INFO_KIND_PLANET_MINERAL, x, y);
}
static void show_resources(int16_t x, int16_t y)
{
  INFO_WORD(INFO_PLANET) = cursor_planet()->id;
  uint16_t resources = CALL16(planet_resources_per_year, ARG32(ds_far(DS_CURSOR_PLANET)), g_current_player);
  INFO_WORD(INFO_RESOURCES) = resources;
  INFO_WORD(INFO_KEPT) = without_research(cursor_planet(), resources);
  show_popup(INFO_KIND_RESOURCES, x, y);
}
static void click_planet(int16_t x, int16_t y, int16_t column, int16_t row)
{
  enum { MARKS_ROOM = 4 };
  uint32_t which = planet_entry(row_number(g_planet_report_order, row));
  if (g_production_dialog != 0) {
    MessageBeep(0);
    return;
  }
  CALL(show_planet, 0, planet(which)->id);
  CALL(report_changed, REPORT_PLANETS, 0);
  switch (column) {
    case PLANET_NAME:
      if (has_starbase(which) && (int16_t)(2 * (report()->half_widths[0] - MARKS_ROOM)) < x) show_starbase(x, y);
      break;
    case PLANET_STARBASE:
      if (has_starbase(which)) show_starbase(x, y);
      break;
    case PLANET_POPULATION: case PLANET_VALUE:
      INFO_WORD(INFO_PLANET) = cursor_planet()->id;
      show_popup(INFO_KIND_COLONISTS, x, y);
      break;
    case PLANET_PRODUCTION:
      if (g_production_dialog == 0) CALL(production_dialog, 0);
      break;
    case PLANET_MINES: case PLANET_FACTORIES: show_installations((uint16_t)column, x, y); break;
    case PLANET_DEFENSES:
      if (defenses(cursor_planet()) == 0) break;
      CALL(best_planet_defense, DS_INFO + INFO_ITEM);
      show_popup(INFO_KIND_TECH_ITEM, x, y);
      break;
    case PLANET_MINERALS: case PLANET_MINING_RATE: case PLANET_CONCENTRATION: show_mineral(column, x, y); break;
    case PLANET_RESOURCES: show_resources(x, y); break;
    default: break;
  }
}
static bool cargo_is_moved(void) { return g_transfer_mode != UINT16_MAX; }
static void click_fleet(int16_t x, int16_t y, int16_t column, int16_t row)
{
  uint32_t which = fleet_table_entry(row_number(g_fleet_report_order, row));
  if (cargo_is_moved()) {
    MessageBeep(0);
    return;
  }
  CALL(show_fleet, 0, fleet(which)->id);
  CALL(report_changed, REPORT_FLEETS, 0);
  switch (column) {
    case FLEET_DESTINATION: case FLEET_ETA: case FLEET_TASK:
      if (CALL16(fleet_does_not_leave, ARG32(which)) != 0) break;
      SendMessage(g_waypoint_list, LB_SETCURSEL, 1, 0);
      CALL(select_waypoint, 1);
      break;
    case FLEET_FUEL: case FLEET_CARGO:
      if (cargo_is_moved()) break;
      if (g_current_fleet_planet != PLANET_NONE) CALL(open_cargo_dialog, g_current_fleet_id, OBJECT_FLEET, g_current_fleet_planet, OBJECT_PLANET, 0);
      else CALL(open_cargo_dialog, g_current_fleet_id, OBJECT_FLEET, PLANET_NONE, OBJECT_SPACE, 0);
      break;
    case FLEET_COMPOSITION:
      INFO_WORD(INFO_SHOWS_DAMAGE) = 1;
      INFO_DWORD(INFO_FLEET) = which;
      show_popup(INFO_KIND_FLEET, x, y);
      break;
    default: break;
  }
}
enum { NEXT_ROW = -1, ROW_BEFORE = -2 };
/* The row after or before the one that was shown last; behind the last one comes the first. */
static int16_t neighbour_row(int16_t which)
{
  g_other_fleet_row = (uint16_t)(which == NEXT_ROW ? g_other_fleet_row + 1 : g_other_fleet_row - 1);
  int16_t row = (int16_t)g_other_fleet_row;
  if (row >= report()->row_count) g_other_fleet_row = 0;
  else if (row < 0) g_other_fleet_row = (uint16_t)(report()->row_count - 1);
  return (int16_t)g_other_fleet_row;
}
static void click_other_fleet(int16_t row)
{
  if (g_report != DS_OTHER_FLEET_REPORT || row < ROW_BEFORE) return;
  if (row < 0) row = neighbour_row(row);
  uint16_t number = row_number(g_other_report_order, row);
  uint32_t which = fleet_table_entry(number);
  if (cargo_is_moved()) {
    MessageBeep(0);
    return;
  }
  CALL(find_nearest_object, ARG32(fleet(which)->xy), NEAREST_FLEETS, bp_near(HIT_AT));
  BP_LOCAL(struct NearestHit, HIT_AT).fleet = number;
  CALL(select_place, bp_near(HIT_AT), OBJECT_FLEET);
  CALL(scroll_into_view, ARG32(fleet(which)->xy), 1);
  g_other_fleet_row = (uint16_t)row;
  CALL(report_changed, REPORT_OTHER_FLEETS, 0);
}
/* The first click shows the place of a battle, the next one opens the battle viewer. */
static void click_battle(int16_t row)
{
  uint32_t which = CALL(nth_battle, row_number(g_other_report_order, row));
  if (which == 0) return;
  if (battle(which)->xy != g_selected_place_xy) {
    struct NearestHit *place = &BP_LOCAL(struct NearestHit, BATTLE_PLACE_AT);
    place->position = battle(which)->xy;
    place->first_kind = NEAREST_ALL_KINDS | NEAREST_EXACT;
    CALL(select_place, bp_near(BATTLE_PLACE_AT), 0);
    CALL(scroll_map_to, ARG32(BP_LOCAL(struct NearestHit, BATTLE_PLACE_AT).position), 1);
    CALL(report_changed, REPORT_PLANETS, 0);
    if (battle(which)->xy == g_selected_place_xy) return;
  }
  if (g_battle_window == 0) CALL(open_battle_viewer, battle(which)->id);
}

/* report_click: a click on a cell of a report: select the thing of its row, and show more about what the column says.
 * Tag: 32:0x5418 FUN_10f8_5418, FAR CDECL (x, y, kind: REPORT_*, column, row); no result.
 * In the report about the fleets of others row -1 is the next one and -2 the one before (keys of the main window). After a click on a battle it is the report
 * about planets, not the open one, that is told to paint itself again: a bug that is kept. */
DECOMP(32, 0x5418, report_click, FAR_CDECL)
void report_click(int16_t x, int16_t y, uint16_t kind, int16_t column, int16_t row)
{
  FRAME_ENTER_REGS(CLICK_FRAME, 2);
  uint16_t dc = GetDC(g_report_window);
  switch (kind) {
    case REPORT_PLANETS: click_planet(x, y, column, row); break;
    case REPORT_FLEETS: click_fleet(x, y, column, row); break;
    case REPORT_OTHER_FLEETS: click_other_fleet(row); break;
    case REPORT_BATTLES: click_battle(row); break;
    default: break;
  }
  ReleaseDC(g_report_window, dc);
  FRAME_LEAVE();
}
