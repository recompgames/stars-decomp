/* Decompiled code segment 32, part of it: scores, victory conditions, chart. The rest of the segment: ui/reports.c, files/map_export.c.
 * Oracle: the original machine code, diffed by tests/scenarios/ui/test_reports.c. */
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

/* ---- the scores ------------------------------------------------------------------------------------------------------------------------------- */

/* What the dialog shows: bits 3 and 4 of g_program_flags_f. The low bits of g_report_flags say which number the chart is about. */
enum { VIEW_SCORES, VIEW_CONDITIONS, VIEW_CHART, SCORE_VIEWS };
/* The rows of the score sheet, and the numbers that the chart can show (all but the rank). */
enum { SCORE_PLANETS, SCORE_STARBASES, SCORE_UNARMED, SCORE_ESCORTS, SCORE_CAPITAL_SHIPS, SCORE_TECH, SCORE_RESOURCES, SCORE_SCORE, SCORE_RANK, SCORE_ROWS };
enum { SCORE_CAPTIONS = 431, HISTORY_TEXT = 949, FIRST_ROW_Y = 88 };

static uint16_t score_view(void) { return (g_program_flags_f & FLAG_F_SCORE_VIEW_MASK) >> FLAG_F_SCORE_VIEW_SHIFT; }
static uint32_t score_at(uint16_t player) { return further(g_score_table, (uint16_t)(player * sizeof(struct ScoreRecord))); }
static int16_t players(void) { return (int16_t)g_player_count; }
/* Rows and the columns of names are one and a half lines apart. */
static int16_t lines_and_a_half(int16_t lines) { return (int16_t)((int16_t)(3 * (int16_t)(line_height() * lines)) / 2); }

/* score_number: a number of the score record of a player.
 * Tag: 32:0x2228 FUN_10f8_2228, FAR CDECL (score: far pointer, row: SCORE_PLANETS to SCORE_SCORE); DX:AX = the number, 0 for another row. */
DECOMP(32, 0x2228, score_number, FAR_CDECL)
int32_t score_number(uint32_t score, uint16_t row)
{
  if (row > SCORE_SCORE) return 0;
  const struct ScoreRecord *record = FAR_AT(struct ScoreRecord, score);
  switch (row) {
    case SCORE_PLANETS: return (int16_t)record->planets;
    case SCORE_STARBASES: return (int16_t)record->starbases;
    case SCORE_TECH: return (int16_t)record->tech;
    case SCORE_RESOURCES: return (int32_t)record->resources;
    case SCORE_SCORE: return (int32_t)record->score;
    default: {
      uint16_t ships = record->ships[row - SCORE_UNARMED];
      return (int32_t)((uint32_t)(ships & SCORE_SHIPS_MANTISSA_MASK) << 2 * (ships >> SCORE_SHIPS_EXP_SHIFT));
    }
  }
}

static bool is_out_of_the_game(uint16_t player)
{
  return (player_row(player)->status_flags & PLAYER_STATUS_BIT_0) != 0 && (player_row(player)->turn_flags & 1) != 0;
}
static bool is_winner(uint16_t player) { return (FAR_AT(struct ScoreRecord, score_at(player))->id_flags & SCORE_WINNER) != 0; }
/* The names of the players, slanting, above their columns, which are `step` pixels apart. */
static void draw_player_names(uint16_t dc, int16_t x, int16_t step)
{
  enum { NAMES_Y = 84 };
  const Fp80 slant = fp80_from_f64(0.7071135624381276); /* the sine of 45 degrees, nearly */
  for (int16_t player = 0; player < players(); player++, x = (int16_t)(x + step)) {
    uint16_t name = CALL16(format_player_name, player, 1, 1, 1, 0, 0), length = text_length(name);
    int16_t along = (int16_t)fp80_to_i32_ftol(fp80_mul(fp80_from_i32((uint16_t)text_width(dc, name, length)), slant));
    uint32_t color = is_winner((uint16_t)player) ? BLUE : BLACK;
    if (is_out_of_the_game((uint16_t)player)) color = GRAY;
    SetTextColor(dc, color);
    TextOut(dc, (int16_t)(lines_and_a_half(1) - along + x), (int16_t)(NAMES_Y - line_height() / 2 - along), ds_far(name), (int16_t)length);
  }
}
/* A line between two columns, over `half_lines` half lines. */
static void draw_column_line(uint16_t dc, int16_t x, int16_t half_lines)
{
  fill_box(dc, x, (int16_t)(FIRST_ROW_Y - line_height() / 4), 1, (int16_t)((int16_t)(line_height() * half_lines) / 2 + 1));
}
static void draw_row_line(uint16_t dc, int16_t y, int16_t width)
{
  fill_box(dc, (int16_t)(g_score_captions_width + 4), (int16_t)(y - line_height() / 4), width, 1);
}

/* place_score_dialog: give the dialog the size and the title that a view needs, and put its buttons at the bottom.
 * Tag: 32:0x0d70 FUN_10f8_0d70, FAR CDECL (window, view: VIEW_*); no result. */
DECOMP(32, 0x0d70, place_score_dialog, FAR_CDECL)
void place_score_dialog(uint16_t window, uint16_t view)
{
  enum { FRAME = 26, WINDOW_BOX_AT = -26, BOX_AT = -18, NO_MOVE_NO_ORDER = 6, NO_SIZE_NO_ORDER = 5, TITLES = 1193, LONGEST_SCORE_CAPTION = 433,
         LONGEST_CONDITION = 930, FEWEST_PLAYERS = 4, CHART_WIDTH = 600, CHART_HEIGHT = 400, BUTTON_GAP = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t dc = GetDC(window);
  use_bold(dc);
  int16_t digit = text_width(dc, DS_DIGIT_1, 1), width = CHART_WIDTH, height = CHART_HEIGHT;
  if (view != VIEW_CHART) {
    uint16_t caption = game_text(view == VIEW_SCORES ? LONGEST_SCORE_CAPTION : LONGEST_CONDITION);
    int16_t captions = text_width(dc, caption, text_length(caption)), columns = players() < FEWEST_PLAYERS ? FEWEST_PLAYERS : players();
    captions = (int16_t)(captions + (view == VIEW_SCORES ? 8 : 6 * digit));
    g_score_captions_width = (uint16_t)captions;
    width = (int16_t)((view == VIEW_SCORES ? 5 * (int16_t)(columns * digit) : lines_and_a_half(columns)) + captions + 8);
    height = (int16_t)((int16_t)(33 * line_height()) / 2 + FIRST_ROW_Y);
  }
  ReleaseDC(window, dc);
  GetWindowRect(window, bp_far(WINDOW_BOX_AT));
  GetClientRect(window, bp_far(BOX_AT));
  const RectUA *whole = &BP_LOCAL(RectUA, WINDOW_BOX_AT), *box = &BP_LOCAL(RectUA, BOX_AT);
  int16_t old_right = box->right, old_bottom = box->bottom;
  SetWindowPos(window, 0, 0, 0, (int16_t)(whole->right - whole->left - old_right + width), (int16_t)(height - whole->top - old_bottom + whole->bottom),
               NO_MOVE_NO_ORDER);
  GetWindowRect(GetDlgItem(window, ID_CLOSE), bp_far(BOX_AT));
  MapWindowPoints(0, window, bp_far(BOX_AT), 2);
  OffsetRect(bp_far(BOX_AT), 0, (int16_t)(height - box->bottom - 4));
  int16_t button = (int16_t)(box->right - box->left), gap = (int16_t)((int16_t)(width - 3 * button) / BUTTON_GAP);
  SetWindowPos(GetDlgItem(window, ID_NEXT_VIEW), 0, gap, box->top, 0, 0, NO_SIZE_NO_ORDER);
  SetWindowPos(GetDlgItem(window, ID_CLOSE), 0, (int16_t)(2 * gap + button), box->top, 0, 0, NO_SIZE_NO_ORDER);
  SetWindowPos(GetDlgItem(window, ID_HELP), 0, (int16_t)(3 * gap + 2 * button), box->top, 0, 0, NO_SIZE_NO_ORDER);
  SetWindowText(window, ds_far(game_text((uint16_t)(TITLES + view))));
  FRAME_LEAVE();
}

/* The check marks: which conditions of victory each player meets. The mark of a condition that does not count, or of a player who is out, is gray, and
 * that of a winner is blue. */
enum { MARK_WIDTH = 14, MARK_HEIGHT = 12, CONDITION_ROWS = 7, SCORE_MET_SHIFT = 6 };
static bool condition_counts(uint16_t condition) { return CALL16(victory_condition_counts, DS_GAME, condition) != 0; }
static void draw_mark_in_color(uint16_t dc, uint16_t icons, int16_t x, int16_t y, uint32_t color)
{
  SetTextColor(dc, color);
  SetBkColor(dc, BLACK);
  BitBlt(dc, x, y, MARK_WIDTH, MARK_HEIGHT, icons, 0, 0, SRCPAINT);
  SetTextColor(dc, BLACK);
  SetBkColor(dc, WHITE);
}
static void draw_condition_marks(uint16_t dc, uint16_t icons, uint16_t player, int16_t x, int16_t top)
{
  uint16_t met = (FAR_AT(struct ScoreRecord, score_at(player))->id_flags & SCORE_MET_MASK) >> SCORE_MET_SHIFT;
  for (int16_t row = 0; row < CONDITION_ROWS; row++, met >>= 1) {
    if ((met & 1) == 0) continue;
    int16_t y = (int16_t)(lines_and_a_half(row) + top);
    BitBlt(dc, x, y, MARK_WIDTH, MARK_HEIGHT, icons, 0, 0, SRCAND);
    /* The row about the technology has two of the numbers of GameHeader.victory_conditions. */
    if (is_out_of_the_game(player) || !condition_counts((uint16_t)(row + (row > 1)))) draw_mark_in_color(dc, icons, x, y, g_color_btnshadow);
    else if (is_winner(player)) draw_mark_in_color(dc, icons, x, y, BLUE);
  }
}
static void draw_all_marks(uint16_t dc)
{
  enum { HALF_LINES = 21 };
  uint16_t icons = CreateCompatibleDC(dc), old = SelectObject(icons, g_bitmap_msg_icons);
  SetTextColor(dc, BLACK);
  SetBkColor(dc, WHITE);
  int16_t x = (int16_t)(g_score_captions_width + 4), step = lines_and_a_half(1);
  int16_t inset = (int16_t)((int16_t)(step - MARK_HEIGHT) / 2), top = (int16_t)((int16_t)(step - 11) / 2 - line_height() / 4 + FIRST_ROW_Y);
  for (int16_t player = 0; player < players(); player++) {
    draw_condition_marks(dc, icons, (uint16_t)player, (int16_t)(x + inset), top);
    draw_column_line(dc, x, HALF_LINES);
    x = (int16_t)(x + step);
  }
  draw_column_line(dc, x, HALF_LINES);
  SelectObject(icons, old);
  DeleteDC(icons);
}

/* One condition is a sentence of pieces: a caption, a number, the text behind it, and for the technology a second number and text. It is done twice: first
 * only the width is added up, then it is drawn so that it ends at the columns. */
struct ConditionText { uint16_t dc, text, condition; int16_t row, x, y; bool draw; };
static void put_piece(struct ConditionText *at, uint16_t length)
{
  if (at->draw) TextOut(at->dc, at->x, at->y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  at->x = (int16_t)(at->x + text_width(at->dc, DS_TEXT_BUFFER, length));
}
static void put_number_and_text(struct ConditionText *at)
{
  enum { PERCENT = 100, OF_PLANETS_TEXT = 948, SPACE = 4 };
  uint16_t value = CALL16(victory_condition_value, DS_GAME, at->condition, 0), text = at->text;
  if (at->row == 0) { /* a part of all planets, shown as a number of planets */
    text = OF_PLANETS_TEXT;
    value = (uint16_t)idiv32((int32_t)(int16_t)value * (int16_t)g_planet_count_in_game, PERCENT);
  }
  uint16_t length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, value);
  if (at->row == 3) {
    strcat(LINN(DS_TEXT_BUFFER), LINN(DS_PERCENT_SIGN));
    length++;
  }
  put_piece(at, length);
  if (at->row != 2 && at->row != 3) at->x = (int16_t)(at->x + SPACE);
  put_piece(at, load_value(text));
  at->condition++;
  at->text++;
}
static void put_condition(struct ConditionText *at)
{
  uint16_t length = load_value(at->text++);
  if (at->draw) SetTextColor(at->dc, at->row < CONDITION_ROWS && !condition_counts(at->condition) ? GRAY : BLACK);
  put_piece(at, length);
  put_number_and_text(at);
  if (at->row == 1) put_number_and_text(at);
  else at->text++;
}

/* draw_victory_conditions_sheet: draw which conditions of victory there are and which of them each player meets.
 * Tag: 32:0x0fa8 FUN_10f8_0fa8, FAR CDECL (dc); no result. */
DECOMP(32, 0x0fa8, draw_victory_conditions_sheet, FAR_CDECL)
void draw_victory_conditions_sheet(uint16_t dc)
{
  enum { FRAME = 34, FIRST_TEXT = 921, ROWS = 9 };
  FRAME_ENTER_REGS(FRAME, 2);
  SetBkMode(dc, TRANSPARENT);
  SelectObject(dc, g_font_arial_bold_8pt_rotated);
  draw_player_names(dc, (int16_t)g_score_captions_width, lines_and_a_half(1));
  use_bold(dc);
  SelectObject(dc, g_brush_btnshadow);
  text_width(dc, DS_DIGIT_2, 1);
  draw_all_marks(dc);
  struct ConditionText next = {.dc = dc, .text = FIRST_TEXT, .y = FIRST_ROW_Y};
  for (; next.row < ROWS; next.row++) {
    struct ConditionText measured = next;
    measured.x = 0;
    measured.draw = false;
    put_condition(&measured);
    next.x = next.row < CONDITION_ROWS ? (int16_t)(g_score_captions_width - measured.x) : 8;
    next.draw = true;
    if (next.row <= CONDITION_ROWS) draw_row_line(dc, next.y, lines_and_a_half(players()));
    if (next.row == CONDITION_ROWS) next.y = (int16_t)(next.y + line_height() / 2);
    put_condition(&next);
    next.y = (int16_t)(next.y + lines_and_a_half(1));
  }
  FRAME_LEAVE();
}

/* The number in a row of the score sheet, -1 = nothing is known about the player. */
static int32_t sheet_number(uint16_t player, uint16_t row)
{
  const struct ScoreRecord *score = FAR_AT(struct ScoreRecord, score_at(player));
  if ((score->id_flags & SCORE_VALID) == 0) return -1;
  return row == SCORE_RANK ? (int16_t)score->rank : score_number(score_at(player), row);
}
/* The numbers of a row, the best one in blue. */
static void draw_score_row(uint16_t dc, uint16_t row, int16_t y, int16_t step, int16_t length_at)
{
  int32_t best = 0;
  for (int16_t player = 0; player < players(); player++) {
    int32_t number = sheet_number((uint16_t)player, row);
    if (number > best) best = number;
  }
  if (row == SCORE_RANK) best = 1;
  int16_t right = (int16_t)(step + g_score_captions_width + 2);
  for (int16_t player = 0; player < players(); player++, right = (int16_t)(right + step)) {
    int32_t number = sheet_number((uint16_t)player, row);
    if (number < 0 || is_out_of_the_game((uint16_t)player)) continue;
    SetTextColor(dc, number == best ? BLUE : BLACK);
    uint16_t text = CALL16(format_short, ARG32(number), bp_near(length_at));
    CALL(draw_text_right, dc, right, y, text, BP_LOCAL(uint16_ua, length_at), 0);
  }
}

/* draw_score_sheet: draw the table with the scores of the players.
 * Tag: 32:0x158e FUN_10f8_158e, FAR CDECL (dc); no result. */
DECOMP(32, 0x158e, draw_score_sheet, FAR_CDECL)
void draw_score_sheet(uint16_t dc)
{
  enum { FRAME = 42, LENGTH_AT = -24, HALF_LINES = 27, DIGITS = 5 };
  FRAME_ENTER_REGS(FRAME, 2);
  SetBkMode(dc, TRANSPARENT);
  use_bold(dc);
  int16_t digit = text_width(dc, DS_DIGIT_3, 1), step = (int16_t)(DIGITS * digit);
  SelectObject(dc, g_font_arial_bold_8pt_rotated);
  draw_player_names(dc, (int16_t)((int16_t)(step - lines_and_a_half(1)) / 2 + g_score_captions_width), step);
  use_bold(dc);
  SelectObject(dc, g_brush_btnshadow);
  int16_t x = (int16_t)(g_score_captions_width + 4), y = FIRST_ROW_Y, width = (int16_t)(DIGITS * (int16_t)(digit * players()));
  for (int16_t player = 0; player <= players(); player++, x = (int16_t)(x + step)) draw_column_line(dc, x, HALF_LINES);
  SetTextColor(dc, BLACK);
  for (uint16_t row = 0; row < SCORE_ROWS; row++) {
    draw_row_line(dc, y, width);
    BP_LOCAL(uint16_ua, LENGTH_AT) = load_value((uint16_t)(SCORE_CAPTIONS + row));
    SetTextColor(dc, BLACK);
    CALL(draw_text_right, dc, g_score_captions_width, y, DS_TEXT_BUFFER, BP_LOCAL(uint16_ua, LENGTH_AT), 0);
    draw_score_row(dc, row, y, step, LENGTH_AT);
    y = (int16_t)(y + lines_and_a_half(1));
  }
  draw_row_line(dc, y, width);
  FRAME_LEAVE();
}

/* ---- the chart -------------------------------------------------------------------------------------------------------------------------------- */

/* The frame of draw_score_chart. */
enum { CHART_FRAME = 170, CHART_TEXT_AT = -168, CHART_MARKER_AT = -68, CHART_TITLE_AT = -60, CHART_BOX_AT = -52 };
struct Chart {
  uint16_t dc, number;  /* SCORE_PLANETS to SCORE_SCORE */
  int16_t width, height;
  uint16_t first_turn;
  int32_t years, most;  /* what the width and the height stand for */
};
static const RectUA *chart_box(void) { return &BP_LOCAL(RectUA, CHART_BOX_AT); }
static uint32_t history(uint16_t player) { return g_score_history[player]; }
static int16_t history_length(uint16_t player) { return (int16_t)g_score_history_counts[player]; }
static uint32_t past_score(uint16_t player, int16_t n) { return further(history(player), (uint16_t)(n * (int16_t)sizeof(struct ScoreRecord))); }
static uint32_t curve_color(uint16_t player) { return g_current_player == player ? WHITE : g_player_colors[player]; }

/* The title is a menu button for the number that is shown. */
static void draw_chart_title(uint16_t dc)
{
  enum { MARKER_LEFT = 15 };
  RectUA *title = &BP_LOCAL(RectUA, CHART_TITLE_AT);
  *title = *chart_box();
  title->top = (int16_t)(line_height() / 2);
  title->bottom = (int16_t)(title->top + g_cell_height_10pt);
  uint16_t length = CALL16(load_string_near, HISTORY_TEXT, bp_near(CHART_TEXT_AT)), number_text = (uint16_t)(bp_near(CHART_TEXT_AT) + length);
  length = CALL16(load_string_near, (g_report_flags & REPORT_CHART_MASK) + SCORE_CAPTIONS, number_text);
  NEAR_AT(uint8_t, number_text + length - 1) = 0; /* without the colon */
  SelectObject(dc, g_font_arial_bold_10pt);
  SetTextColor(dc, g_color_btntext);
  CALL(draw_text_in_rect, dc, bp_near(CHART_TITLE_AT), bp_near(CHART_TEXT_AT), 0);
  int16_t top = BP_LOCAL(RectUA, CHART_TITLE_AT).top;
  SetRect(bp_far(CHART_MARKER_AT), MARKER_LEFT, top, (int16_t)(g_cell_height_10pt + MARKER_LEFT), (int16_t)(top + g_cell_height_10pt));
  CALL(draw_diamond_marker, dc, bp_near(CHART_MARKER_AT), g_brush_blue);
}
/* The black field of the chart with an edge that looks sunken. */
static void draw_chart_field(uint16_t dc, int16_t width, int16_t height)
{
  int16_t left = chart_box()->left, top = chart_box()->top, right = chart_box()->right, bottom = chart_box()->bottom;
  PatBlt(dc, left, top, width, height, BLACKNESS);
  SelectObject(dc, g_brush_btnhighlight);
  fill_box(dc, (int16_t)(left - 1), bottom, (int16_t)(width + 3), 1);
  fill_box(dc, (int16_t)(left - 2), (int16_t)(bottom + 1), (int16_t)(width + 4), 1);
  fill_box(dc, right, (int16_t)(top - 1), 1, (int16_t)(height + 3));
  fill_box(dc, (int16_t)(right + 1), (int16_t)(top - 2), 1, (int16_t)(height + 4));
  SelectObject(dc, g_brush_btnshadow);
  fill_box(dc, (int16_t)(left - 2), (int16_t)(top - 2), (int16_t)(width + 3), 1);
  fill_box(dc, (int16_t)(left - 2), (int16_t)(top - 1), (int16_t)(width + 2), 1);
  fill_box(dc, (int16_t)(left - 2), (int16_t)(top - 2), 1, (int16_t)(height + 3));
  fill_box(dc, (int16_t)(left - 1), (int16_t)(top - 2), 1, (int16_t)(height + 2));
}
/* The years below the chart, and a line for each inside it. The chart has the last hundred years. */
static void choose_years(struct Chart *chart)
{
  enum { MOST_YEARS = 100, SHORT_CHART = 50 };
  chart->first_turn = g_current_turn > MOST_YEARS ? (uint16_t)(g_current_turn - MOST_YEARS) : 0;
  int32_t years = (uint16_t)(g_current_turn + 4) / 5 * 5;
  if (years > MOST_YEARS) years = MOST_YEARS;
  else if (years > SHORT_CHART) years = (years + 5) / 10 * 10;
  chart->years = years;
}
static void draw_years(const struct Chart *chart)
{
  enum { SHORT_CHART = 50, FIRST_YEAR = 2400 };
  int16_t step = chart->years <= SHORT_CHART ? 5 : 10, steps = idiv16((int16_t)chart->years, step);
  for (int16_t n = 0; steps > 0 && n <= steps; n++) {
    int16_t x = (int16_t)(idiv16((int16_t)(n * chart->width), steps) + chart_box()->left);
    uint16_t length = (uint16_t)print_int(bp_far(CHART_TEXT_AT), g_fmt_int, (uint16_t)(chart->first_turn + n * step + FIRST_YEAR));
    CALL(draw_text_centred, chart->dc, x, chart_box()->bottom + 6, bp_near(CHART_TEXT_AT), length);
    if (n > 0 && n < steps) fill_box(chart->dc, x, (int16_t)(chart_box()->top - 2), 1, (int16_t)(chart->height + 4));
  }
}
/* The greatest number that is known, at least 5, or below 0 when nothing is known. It counts the years before the first one of the chart too. */
static int32_t greatest_number(uint16_t number)
{
  enum { LEAST = 5 };
  int32_t most = -1;
  for (int16_t player = 0; player < players(); player++) {
    if (history((uint16_t)player) == 0) continue;
    for (int16_t n = 0; n < history_length((uint16_t)player); n++) {
      int32_t value = score_number(past_score((uint16_t)player, n), number);
      if (value > most) most = value;
    }
  }
  return most >= 0 && most < LEAST ? LEAST : most;
}
/* How far apart the numbers to the left of the chart are. */
static int32_t number_step(int32_t most)
{
  static const struct { int16_t most, step; } steps[] = {{12, 1}, {25, 2}, {60, 5}, {120, 10}, {300, 25}, {600, 50}, {1200, 100}, {6000, 500}, {12000, 1000}};
  enum { STEPS = sizeof steps / sizeof steps[0], MOST_LINES = 12, ROUND = 500 };
  for (uint16_t n = 0; n < STEPS; n++)
    if (most <= steps[n].most) return steps[n].step;
  return most / MOST_LINES / ROUND * ROUND;
}
static void draw_numbers(const struct Chart *chart)
{
  int32_t step = number_step(chart->most);
  int16_t half_line = (int16_t)(line_height() / 2);
  for (int32_t number = step; number < chart->most; number = add32(number, step)) {
    int16_t y = (int16_t)(chart_box()->bottom - idiv32(mul32(chart->height, number), chart->most));
    if (y < (int16_t)(half_line + chart_box()->top)) break;
    uint16_t length = (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), g_fmt_long, (uint32_t)number);
    CALL(draw_text_right, chart->dc, chart_box()->left - 6, y - half_line, DS_TEXT_BUFFER, length, 0);
    fill_box(chart->dc, (int16_t)(chart_box()->left - 2), y, (int16_t)(chart->width + 4), 1);
  }
}
static void draw_legend(uint16_t dc)
{
  int16_t x = (int16_t)(chart_box()->left + 6), y = (int16_t)(chart_box()->top + 6);
  for (int16_t player = 0; player < players(); player++) {
    if (history((uint16_t)player) == 0) continue;
    uint16_t name = CALL16(format_player_name, player, 1, 1, 0, 0, 0);
    SetTextColor(dc, curve_color((uint16_t)player));
    TextOut(dc, x, y, ds_far(name), (int16_t)text_length(name));
    y = (int16_t)(y + line_height());
  }
}
/* The curve of a player; a single year is only a point. */
static void draw_curve(const struct Chart *chart, uint16_t player)
{
  uint16_t pen = CreatePen(0, 1, curve_color(player)), old = SelectObject(chart->dc, pen);
  int16_t points = 0, x = 0, y = 0;
  for (int16_t n = 0; n < history_length(player); n++) {
    uint32_t score = past_score(player, n);
    uint16_t turn = FAR_AT(struct ScoreRecord, score)->rank; /* a record of the history has the turn there */
    if (turn < chart->first_turn || turn > (uint16_t)(chart->first_turn + chart->years)) continue;
    int32_t value = score_number(score, chart->number);
    x = (int16_t)(idiv32(mul32((uint16_t)(turn - chart->first_turn), chart->width), chart->years) + chart_box()->left);
    y = (int16_t)(chart_box()->bottom - idiv32(mul32(chart->height, value), chart->most));
    if (points++ == 0) MoveTo(chart->dc, x, y);
    else LineTo(chart->dc, x, y);
  }
  if (points == 1) SetPixel(chart->dc, x, y, curve_color(player));
  SelectObject(chart->dc, old);
  DeleteObject(pen);
}

/* draw_score_chart: draw the chart of one of the numbers of the score sheet over the past years, a curve for each player.
 * Tag: 32:0x1a0e FUN_10f8_1a0e, FAR CDECL (dc); no result. */
DECOMP(32, 0x1a0e, draw_score_chart, FAR_CDECL)
void draw_score_chart(uint16_t dc)
{
  enum { MARGIN = -48, LINES_BELOW = 4, EDGE = -2 };
  FRAME_ENTER_REGS(CHART_FRAME, 2);
  SetBkMode(dc, TRANSPARENT);
  GetClientRect(g_score_window, bp_far(CHART_BOX_AT));
  CALL(inflate_rect, bp_near(CHART_BOX_AT), MARGIN, 0);
  RectUA *box = &BP_LOCAL(RectUA, CHART_BOX_AT);
  box->top = (int16_t)(g_cell_height_10pt + g_text_line_height);
  box->bottom = (int16_t)(box->bottom - LINES_BELOW * line_height());
  draw_chart_title(dc);
  struct Chart chart = {.dc = dc, .number = g_report_flags & REPORT_CHART_MASK};
  chart.width = (int16_t)(chart_box()->right - chart_box()->left);
  chart.height = (int16_t)(chart_box()->bottom - chart_box()->top);
  draw_chart_field(dc, chart.width, chart.height);
  chart.width = (int16_t)(chart.width - 4);
  chart.height = (int16_t)(chart.height - 4);
  CALL(inflate_rect, bp_near(CHART_BOX_AT), EDGE, EDGE);
  choose_years(&chart);
  use_bold(dc);
  draw_years(&chart);
  chart.most = greatest_number(chart.number);
  if (chart.most >= 0) {
    draw_numbers(&chart);
    draw_legend(dc);
    for (int16_t player = 0; player < players(); player++)
      if (history((uint16_t)player) != 0) draw_curve(&chart, (uint16_t)player);
  }
  FRAME_LEAVE();
}

/* The frame of SCOREXDLG. */
enum { SCORE_FRAME = 126, SCORE_CHECKS_AT = -124, SCORE_PREFIX_AT = -76, SCORE_PAINT_AT = -54, SCORE_LABELS_AT = -46, SCORE_BOX_AT = -22, SCORE_POINT_AT = -4 };
/* Is a height in the window that of the title of the chart? */
static bool in_chart_title(int16_t y) { return y > 2 && (int16_t)(g_cell_height_10pt + g_text_line_height - 2) > y; }
static void next_score_view(uint16_t window)
{
  uint16_t view = (uint16_t)((score_view() + 1) % SCORE_VIEWS);
  g_program_flags_f = (uint8_t)((g_program_flags_f & ~FLAG_F_SCORE_VIEW_MASK) | view << FLAG_F_SCORE_VIEW_SHIFT);
  InvalidateRect(window, 0, 1);
  CALL(place_score_dialog, window, score_view());
  tutorial_step();
}
/* The menu of the title: which number the chart shows. */
static void chart_menu(uint16_t window, uint16_t x, uint16_t y)
{
  enum { NUMBERS = 8, TEXT_SIZE = 30, WITH_CHECKS = -2, NO_CHOICE = -1 };
  uint16_t length = CALL16(load_string_near, HISTORY_TEXT, bp_near(SCORE_PREFIX_AT));
  for (uint16_t n = 0; n < NUMBERS; n++) {
    uint16_t text = (uint16_t)(DS_TEXT_BUFFER + n * TEXT_SIZE), number_text = (uint16_t)(text + length);
    strcpy(LINN(text), LINN(bp_near(SCORE_PREFIX_AT)));
    uint16_t number_length = CALL16(load_string_near, SCORE_CAPTIONS + n, number_text);
    NEAR_AT(uint8_t, number_text + number_length - 1) = 0;
    BP_LOCAL(uint32_ua, SCORE_CHECKS_AT + n * 4) = (g_report_flags & REPORT_CHART_MASK) == n;
    BP_LOCAL(uint16_ua, SCORE_LABELS_AT + n * 2) = text;
  }
  int16_t choice = CALLS(popup_menu_choose, window, x, y, NUMBERS, bp_near(SCORE_CHECKS_AT), bp_near(SCORE_LABELS_AT), WITH_CHECKS, 0);
  if (choice == NO_CHOICE) return;
  g_report_flags = (uint8_t)((g_report_flags & ~REPORT_CHART_MASK) | (choice & REPORT_CHART_MASK));
  g_program_flags_e |= FLAG_E_REPORTS_CHANGED;
  InvalidateRect(window, 0, 1);
}
static uint16_t score_command(uint16_t window, uint16_t id)
{
  enum { SCORE_TOPIC = 1109 };
  switch (id) {
    case ID_CLOSE:
      CALL(window_place, window, DS_SCORE_WINDOW_PLACE, 0);
      EndDialog(window, BP_LOCAL(int16_ua, SCORE_POINT_AT + 2)); /* never set: nobody looks at the answer */
      g_score_window_open = 0;
      g_score_window = 0;
      tutorial_step();
      return 1;
    case ID_HELP: WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, SCORE_TOPIC); return 1;
    case ID_NEXT_VIEW: next_score_view(window); return 0;
    default: return 0;
  }
}
static void paint_scores(uint16_t window)
{
  uint16_t dc = BeginPaint(window, bp_far(SCORE_PAINT_AT));
  switch (score_view()) {
    case VIEW_CHART: CALL(draw_score_chart, dc); break;
    case VIEW_SCORES: CALL(draw_score_sheet, dc); break;
    default: CALL(draw_victory_conditions_sheet, dc);
  }
  EndPaint(window, bp_far(SCORE_PAINT_AT));
}

/* SCOREXDLG: the dialog with the scores, the conditions of victory and the chart; one of its buttons goes from one to the next.
 * Tag: 32:0x0a66 SCOREXDLG, FAR PASCAL (window, message, wParam, lParam); AX = the answer. */
DECOMP(32, 0x0a66, SCOREXDLG, FAR_PASCAL)
uint16_t SCOREXDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  FRAME_ENTER_REGS(SCORE_FRAME, 2);
  uint16_t answer = 1, x = (uint16_t)lParam, y = (uint16_t)(lParam >> 16);
  switch (message) {
    case WM_PAINT: paint_scores(window); break;
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(SCORE_BOX_AT));
      FillRect(wParam, bp_far(SCORE_BOX_AT), g_brush_btnface);
      break;
    case WM_SETCURSOR:
      answer = 0;
      if (score_view() != VIEW_CHART) break;
      GetCursorPos(bp_far(SCORE_POINT_AT));
      ScreenToClient(window, bp_far(SCORE_POINT_AT));
      if (!in_chart_title(BP_LOCAL(PointUA, SCORE_POINT_AT).y)) break;
      SetCursor(g_cursor_hot_spot);
      answer = 1;
      break;
    case WM_INITDIALOG:
      CALL(place_score_dialog, window, score_view());
      g_score_window_open = 1;
      CALL(window_place, window, DS_SCORE_WINDOW_PLACE, 1);
      g_score_window = window;
      tutorial_step();
      break;
    case WM_COMMAND: answer = score_command(window, wParam); break;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN:
      answer = 0;
      if (score_view() == VIEW_CHART && in_chart_title((int16_t)y)) chart_menu(window, x, y);
      break;
    default: answer = 0;
  }
  FRAME_LEAVE();
  return answer;
}
