/* Decompiled code segment 15, part of it: new game wizard. The rest of the segment: game/new_game.c.
 * Oracle: the original machine code, diffed by tests/scenarios/game/test_new_game.c. */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/commdlg.h"
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/kernel.h"
#include "runtime/mem.h"
#include "runtime/menu.h"
#include "src/pane.h"
#include "src/game/new_game_shared.h"

/* ---- the dialogs ---- */

enum { DIALOG_FRAME = 50, DIALOG_BOX_AT = -10, DIALOG_CORNER_AT = -18, DIALOG_PAINT_AT = -50 };
enum {
  RACE_LIST = 2074, SIZE_FIRST = 1000, SIZE_LAST = 1004, DIFFICULTY_FIRST = 200, DIFFICULTY_LAST = 203,
  DENSITY_FIRST = 1005, DENSITY_LAST = 1008, DISTANCE_FIRST = 1009, DISTANCE_LAST = 1012
};
enum { TITLE_DIFFICULTY = 448, TITLE_SIZE = 449, TITLE_RACE = 450, TITLE_DENSITY = 451, TITLE_DISTANCE = 452, TITLE_ADVANCED = 453, TEXT_ADVANCED = 454 };

static RectUA *dialog_box(void) { return &BP_LOCAL(RectUA, DIALOG_BOX_AT); }
static int16_t line_height(void) { return (int16_t)g_text_line_height; }
static void widen_box(void) { CALL(inflate_rect, bp_near(DIALOG_BOX_AT), line_height(), line_height() >> 1); }

/* The title of a group, across its top line. */
static void draw_group_title(uint16_t dc, uint16_t title)
{
  enum { INDENT = 8 };
  const uint16_t length = load_value(title);
  TextOut(dc, (int16_t)(dialog_box()->left + INDENT), (int16_t)(dialog_box()->top - (line_height() >> 1)), ds_far(DS_TEXT_BUFFER), (int16_t)length);
}
/* A frame around the controls from `first` to `last`, with a title. */
static void draw_group(uint16_t window, uint16_t dc, uint16_t first, uint16_t last, uint16_t title, bool set_background)
{
  enum { CORNER_POINT_AT = DIALOG_CORNER_AT + 4 };
  GetWindowRect(GetDlgItem(window, first), bp_far(DIALOG_BOX_AT));
  ScreenToClient(window, bp_far(DIALOG_BOX_AT));
  GetWindowRect(GetDlgItem(window, last), bp_far(DIALOG_CORNER_AT));
  ScreenToClient(window, bp_far(CORNER_POINT_AT));
  dialog_box()->right = BP_LOCAL(RectUA, DIALOG_CORNER_AT).right;
  dialog_box()->bottom = BP_LOCAL(RectUA, DIALOG_CORNER_AT).bottom;
  widen_box();
  CALL(draw_edge, dc, bp_near(DIALOG_BOX_AT), -1);
  use_bold(dc);
  if (set_background) SetBkColor(dc, g_color_btnface);
  draw_group_title(dc, title);
}
/* The list of races, and below it the explanation of the advanced dialog with its button. */
static void draw_race_groups(uint16_t window, uint16_t dc)
{
  enum { ADVANCED_BUTTON = 211, ENOUGH = 1000, WRAPPED = 2064 /* DT_WORDBREAK | DT_NOPREFIX */, SWP_ONLY_MOVE = 5 };
  RectUA *box = dialog_box();
  GetWindowRect(GetDlgItem(window, RACE_LIST), bp_far(DIALOG_BOX_AT));
  MapWindowPoints(0, window, bp_far(DIALOG_BOX_AT), 2);
  widen_box();
  box->bottom = (int16_t)(box->bottom + 2 * line_height());
  CALL(draw_edge, dc, bp_near(DIALOG_BOX_AT), -1);
  use_bold(dc);
  draw_group_title(dc, TITLE_RACE);
  box->top = (int16_t)(box->bottom + 3 * line_height());
  box->bottom = ENOUGH;
  CALL(inflate_rect, bp_near(DIALOG_BOX_AT), -line_height(), 0);
  const uint16_t length = load_value(TEXT_ADVANCED);
  const int16_t height = DrawText(dc, ds_far(DS_TEXT_BUFFER), (int16_t)length, bp_far(DIALOG_BOX_AT), WRAPPED);
  SetWindowPos(GetDlgItem(window, ADVANCED_BUTTON), 0, box->left, (int16_t)(line_height() / 2 + height + box->top), 0, 0, SWP_ONLY_MOVE);
  box->bottom = (int16_t)(2 * line_height() + height + box->top);
  widen_box();
  CALL(draw_edge, dc, bp_near(DIALOG_BOX_AT), -2);
  draw_group_title(dc, TITLE_ADVANCED);
}

static void erase_dialog(uint16_t window, uint16_t dc, int16_t rect_at)
{
  GetClientRect(window, bp_far(rect_at));
  FillRect(dc, bp_far(rect_at), g_brush_btnface);
}
static bool is_control(uint16_t window, uint16_t control, uint16_t first, uint16_t last)
{
  for (uint16_t id = first; id <= last; id++)
    if (GetDlgItem(window, id) == control) return true;
  return false;
}
static uint16_t color_control(uint16_t dc)
{
  SetBkColor(dc, g_color_btnface);
  return g_brush_btnface;
}
/* Which radio button of a group is on; one more than the last when none is. */
static uint16_t checked_button(uint16_t window, uint16_t first, uint16_t last)
{
  uint16_t id = first;
  while (id <= last && IsDlgButtonChecked(window, id) == 0) id++;
  return (uint16_t)(id - first);
}
static uint32_t ask_race_list(uint16_t list, uint16_t message, uint16_t wParam, uint32_t lParam) { return SendMessage(list, message, wParam, lParam); }

enum { STANDARD_RACES = 7 };
static void fill_race_list(uint16_t window)
{
  const uint16_t list = GetDlgItem(window, RACE_LIST);
  ask_race_list(list, CB_RESETCONTENT, 0, 0);
  for (uint16_t i = 0; i < STANDARD_RACES; i++)
    ask_race_list(list, CB_ADDSTRING, 0, ds_far((uint16_t)(DS_STANDARD_RACES + offsetof(struct Player, name) + i * sizeof(struct Player))));
  ask_race_list(list, CB_SETCURSEL, 0, 0);
}
/* Let the race wizard change the race DS:0x51b4; true when the user kept it. */
static bool edit_chosen_race(uint16_t window, uint16_t in_list)
{
  const uint16_t layout = g_race_wizard_layout;
  const bool kept = CALL16(run_race_wizard, window, 0, in_list) != 0;
  g_race_wizard_layout = layout;
  return kept;
}
/* Let the race wizard change a copy of the chosen race; it comes back as the last entry of the list. */
static void customize_race(uint16_t window)
{
  const uint16_t list = GetDlgItem(window, RACE_LIST);
  const uint16_t chosen = (uint16_t)ask_race_list(list, CB_GETCURSEL, 0, 0);
  g_current_turn = chosen; /* the word only holds the choice here */
  const uint16_t race = chosen < STANDARD_RACES ? (uint16_t)(DS_STANDARD_RACES + chosen * sizeof(struct Player)) : g_own_race_at;
  memcpy(&NEAR_AT(struct Player, DS_CHOSEN_RACE), &NEAR_AT(struct Player, race), sizeof(struct Player));
  if (edit_chosen_race(window, 1)) {
    if ((int32_t)ask_race_list(list, CB_GETCOUNT, 0, 0) > STANDARD_RACES) ask_race_list(list, CB_DELETESTRING, STANDARD_RACES, 0);
    ask_race_list(list, CB_ADDSTRING, 0, ds_far(DS_CHOSEN_RACE + offsetof(struct Player, name)));
    ask_race_list(list, CB_SETCURSEL, STANDARD_RACES, 0);
    memcpy(&NEAR_AT(struct Player, g_own_race_at), &NEAR_AT(struct Player, DS_CHOSEN_RACE), sizeof(struct Player));
  }
  SetFocus(window);
}

/* SIMPLENEWGAMEDLG: the first dialog of a new game: the difficulty, the size of the universe and the race of the player.
 * Tag: 15:0x4928 SIMPLENEWGAMEDLG, FAR PASCAL (window, message, wParam, lParam), a dialog procedure.
 * The dialog ends with the id of the button; the number of the chosen race is left in g_current_turn, the difficulty in g_planet_density. */
DECOMP(15, 0x4928, SIMPLENEWGAMEDLG, FAR_PASCAL)
uint16_t SIMPLENEWGAMEDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { CUSTOMIZE_BUTTON = 210, ADVANCED_BUTTON = 211, TUTORIAL_BUTTON = 212, START_BUTTON = 1072, DEFAULT_DIFFICULTY = 201, DEFAULT_SIZE = 1001, HELP_TOPIC = 1002 };
  FRAME_ENTER_REGS(DIALOG_FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT: {
      const uint16_t dc = BeginPaint(window, bp_far(DIALOG_PAINT_AT));
      draw_group(window, dc, DIFFICULTY_FIRST, DIFFICULTY_LAST, TITLE_DIFFICULTY, true);
      draw_group(window, dc, SIZE_FIRST, SIZE_LAST, TITLE_SIZE, false);
      draw_race_groups(window, dc);
      EndPaint(window, bp_far(DIALOG_PAINT_AT));
      answer = 1;
      break;
    }
    case WM_ERASEBKGND:
      erase_dialog(window, wParam, DIALOG_CORNER_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (is_control(window, (uint16_t)lParam, DIFFICULTY_FIRST, DIFFICULTY_LAST) || is_control(window, (uint16_t)lParam, SIZE_FIRST, SIZE_LAST) ||
          lParam >> 16 == CTLCOLOR_STATIC)
        answer = color_control(wParam);
      break;
    case WM_INITDIALOG:
      CheckRadioButton(window, DIFFICULTY_FIRST, DIFFICULTY_LAST, DEFAULT_DIFFICULTY);
      CheckRadioButton(window, SIZE_FIRST, SIZE_LAST, DEFAULT_SIZE);
      fill_race_list(window);
      CALL(window_place, window, DS_NEW_GAME_PLACE, 1);
      answer = 1;
      break;
    case WM_COMMAND:
      if (wParam == CUSTOMIZE_BUTTON) {
        customize_race(window);
        break;
      }
      if (wParam == ID_HELP) {
        WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, HELP_TOPIC);
        answer = 1;
        break;
      }
      if (wParam != START_BUTTON && wParam != IDCANCEL && wParam != ADVANCED_BUTTON && wParam != TUTORIAL_BUTTON) break;
      if (wParam != TUTORIAL_BUTTON) {
        g_planet_density = checked_button(window, DIFFICULTY_FIRST, DIFFICULTY_LAST);
        g_universe_size_index = checked_button(window, SIZE_FIRST, SIZE_LAST);
        g_current_turn = (uint16_t)ask_race_list(GetDlgItem(window, RACE_LIST), CB_GETCURSEL, 0, 0);
      }
      CALL(window_place, window, DS_NEW_GAME_PLACE, 0);
      EndDialog(window, (int16_t)wParam);
      answer = 1;
      break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* The buttons that end a page of the advanced dialogs; the page ends with the place of its button in the table DS:0x140e. */
enum { PAGE_CANCEL, PAGE_BACK, PAGE_NEXT, PAGE_FINISH, CLOSING_BUTTONS };
static uint16_t closing_button_id(uint16_t button) { return NEAR_AT(uint16_ua, DS_CLOSING_BUTTONS + 2 * button); }
static uint16_t closing_button(uint16_t id)
{
  uint16_t button = 0;
  while (button < CLOSING_BUTTONS && closing_button_id(button) != id) button++;
  return button;
}

/* The check boxes of the advanced dialog, in the order of setting_flags. */
enum { TITLE_EDIT = 1030, CLUMPS_BOX = 1050, FLAG_BOXES_FIRST = 1016, FLAG_BOXES_LAST = 1021 };

static void check_box(uint16_t window, uint16_t box, bool on) { SendMessage(GetDlgItem(window, box), BM_SETCHECK, on, 0); }
static void disable_control(uint16_t window, uint16_t id) { EnableWindow(GetDlgItem(window, id), 0); }
static void show_settings(uint16_t window)
{
  enum { TITLE_LENGTH = 31 };
  CheckRadioButton(window, SIZE_FIRST, SIZE_LAST, (int16_t)(g_universe_size_index + SIZE_FIRST));
  CheckRadioButton(window, DENSITY_FIRST, DENSITY_LAST, (int16_t)(g_planet_density + DENSITY_FIRST));
  CheckRadioButton(window, DISTANCE_FIRST, DISTANCE_LAST, (int16_t)(g_starting_distance + DISTANCE_FIRST));
  SetWindowText(GetDlgItem(window, TITLE_EDIT), ds_far(DS_GAME_TITLE));
  SendDlgItemMessage(window, TITLE_EDIT, EM_LIMITTEXT, TITLE_LENGTH, 0);
  for (uint16_t i = 0; i < SETTINGS; i++) check_box(window, (uint16_t)(FLAG_BOXES_FIRST + i), (g_game_flags & setting_flags[i]) != 0);
  check_box(window, CLUMPS_BOX, (g_game_flags_high & GAME_HIGH_CLUMPS) != 0);
}
static void disable_settings(uint16_t window)
{
  enum { MAXIMUM_MINERALS = 1016, SLOW_RESEARCH = 1017, FAST_START = 1018, NO_RANDOM_EVENTS = 1019, COMPUTERS_ALLIED = 1020, PUBLIC_SCORES = 1021 };
  static const uint16_t others[] = {MAXIMUM_MINERALS, SLOW_RESEARCH, FAST_START, NO_RANDOM_EVENTS, CLUMPS_BOX, COMPUTERS_ALLIED, TITLE_EDIT, PUBLIC_SCORES};
  for (uint16_t id = SIZE_FIRST; id <= DISTANCE_LAST; id++) disable_control(window, id);
  for (uint16_t i = 0; i < sizeof others / sizeof others[0]; i++) disable_control(window, others[i]);
}
static void read_settings(uint16_t window)
{
  enum { TITLE_BYTES = 32 };
  g_universe_size_index = checked_button(window, SIZE_FIRST, SIZE_LAST);
  g_planet_density = checked_button(window, DENSITY_FIRST, DENSITY_LAST);
  g_starting_distance = checked_button(window, DISTANCE_FIRST, DISTANCE_LAST);
  for (uint16_t i = 0; i < SETTINGS; i++) {
    const bool on = (IsDlgButtonChecked(window, (int16_t)(FLAG_BOXES_FIRST + i)) & 1) != 0;
    g_game_flags = (uint8_t)((g_game_flags & ~setting_flags[i]) | (on ? setting_flags[i] : 0));
  }
  g_game_flags_high = (uint8_t)((g_game_flags_high & ~GAME_HIGH_CLUMPS) | (IsDlgButtonChecked(window, CLUMPS_BOX) & GAME_HIGH_CLUMPS));
  if (GetWindowText(GetDlgItem(window, TITLE_EDIT), ds_far(DS_GAME_TITLE), TITLE_BYTES) == 0) copy_text(DS_GAME_TITLE, ds_far(DS_GAME_FILE_NAME));
}

/* NEWGAMEDLG: the first page of the advanced dialogs of a new game: the universe, its flags and its title.
 * Tag: 15:0x4efe NEWGAMEDLG, FAR PASCAL (window, message, wParam, lParam), a dialog procedure.
 * It ends with 0 (cancel) to 3, the place of the button in the table DS:0x140e. The controls are disabled when only a view is asked for. */
DECOMP(15, 0x4efe, NEWGAMEDLG, FAR_PASCAL)
uint16_t NEWGAMEDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FIRST_PAGE = 1, HELP_TOPIC = 1012 };
  FRAME_ENTER_REGS(DIALOG_FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT: {
      const uint16_t dc = BeginPaint(window, bp_far(DIALOG_PAINT_AT));
      draw_group(window, dc, SIZE_FIRST, SIZE_LAST, TITLE_SIZE, true);
      draw_group(window, dc, DENSITY_FIRST, DENSITY_LAST, TITLE_DENSITY, true);
      draw_group(window, dc, DISTANCE_FIRST, DISTANCE_LAST, TITLE_DISTANCE, true);
      EndPaint(window, bp_far(DIALOG_PAINT_AT));
      answer = 1;
      break;
    }
    case WM_ERASEBKGND:
      erase_dialog(window, wParam, DIALOG_CORNER_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (is_control(window, (uint16_t)lParam, SIZE_FIRST, FLAG_BOXES_LAST) || lParam >> 16 == CTLCOLOR_STATIC || GetDlgItem(window, CLUMPS_BOX) == (uint16_t)lParam)
        answer = color_control(wParam);
      break;
    case WM_INITDIALOG:
      CALL(set_new_game_title, window, FIRST_PAGE);
      show_settings(window);
      if (g_race_wizard_view_only != 0) disable_settings(window);
      CALL(window_place, window, DS_NEW_GAME_PLACE, 1);
      answer = 1;
      break;
    case WM_COMMAND: {
      if (wParam == ID_HELP) {
        WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, HELP_TOPIC);
        answer = 1;
        break;
      }
      const uint16_t button = closing_button(wParam);
      if (button == CLOSING_BUTTONS) break;
      if (button != 0) read_settings(window);
      CALL(window_place, window, DS_NEW_GAME_PLACE, 0);
      EndDialog(window, (int16_t)button);
      answer = 1;
      break;
    }
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- the players of a new game ---- */
enum { RACE_FILE_NAME_BYTES = 13 };

static uint16_t standard_race(uint16_t number) { return (uint16_t)(DS_STANDARD_RACES + number * sizeof(struct Player)); }
static uint16_t own_race(uint16_t number) { return (uint16_t)(g_own_race_at + number * sizeof(struct Player)); }
static uint16_t own_race_file(uint16_t number) { return (uint16_t)(g_own_race_files_at + number * RACE_FILE_NAME_BYTES); }
static uint16_t played_by(uint16_t choice) { return choice & PLAYED_BY_MASK; }
static uint16_t choice_number(uint16_t choice) { return choice >> CHOICE_SHIFT & CHOICE_NUMBER_MASK; }
static uint8_t choice_of(uint16_t kind, uint16_t number) { return (uint8_t)(number << CHOICE_SHIFT | kind); }

/* One line of the list of players has a diamond, from y = 6 on. */
enum { PLAYERS_TOP = 6, LINE_GAP = 4 };

/* The text buffer from the game text `format` and two names (near). */
static void print_names(uint16_t format, uint16_t first, uint16_t second)
{
  push32(ds_far(second));
  push32(ds_far(first));
  const uint16_t text = game_text(format);
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(text), MK_FP(rt_ss, rt_sp));
  drop_words(4);
}
static void print_race(uint16_t race)
{
  enum { THE_RACE = 767 };
  push32(ds_far(plural_at(race)));
  const uint16_t text = game_text(THE_RACE);
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(text), MK_FP(rt_ss, rt_sp));
  drop_words(2);
}

/* The name of a player of the game that is open, whose settings are only looked at. */
static void load_known_player(uint16_t dc, uint16_t player)
{
  enum { UNKNOWN_PLAYER = 518, DARK_RED = 127, NAME_IS_KNOWN = 1 };
  if ((player_row(player)->status_flags & NAME_IS_KNOWN) == 0) {
    load_value(UNKNOWN_PLAYER);
    return;
  }
  CALL(format_player_name, player, 1, 1, 1, 0, 0);
  if ((player_row(player)->turn_flags & PLAYER_TURN_OUT) == 0) return;
  append_text(DS_TEXT_BUFFER, DS_DECEASED);
  SetTextColor(dc, DARK_RED);
}
/* What is chosen for a place of a new game. */
static void load_choice(uint16_t choice)
{
  enum { RANDOM_TEXT = 517, EXPANSION_TEXT = 519, NO_PLAYER_TEXT = 763, RACE_AND_FILE = 768, COMPUTER_TEXT = 769 };
  const uint16_t number = choice_number(choice);
  switch (played_by(choice)) {
    case PLAYED_BY_NOBODY: load_value(NO_PLAYER_TEXT); break;
    case PLAYED_BY_STANDARD_RACE:
      if (number < RANDOM_RACE) print_race(standard_race(number));
      else load_value(number == RANDOM_RACE ? RANDOM_TEXT : EXPANSION_TEXT);
      break;
    case PLAYED_BY_OWN_RACE: {
      const uint16_t file = own_race_file(number);
      if (NEAR_AT(uint8_t, file) == 0) {
        print_race(own_race(number));
      } else if ((g_report_flags & REPORT_HIDE_NAMES) != 0) {
        push32(ds_far(file));
        _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(DS_FORMAT_FILE_NAME), MK_FP(rt_ss, rt_sp));
        drop_words(2);
      } else {
        print_names(RACE_AND_FILE, plural_at(own_race(number)), file);
      }
      break;
    }
    default:
      print_names(COMPUTER_TEXT, NEAR_AT(uint16_ua, DS_COMPUTER_KINDS + 2 * (number & CHOICE_COMPUTER_MASK)),
                  NEAR_AT(uint16_ua, DS_COMPUTER_LEVELS + 2 * (choice >> CHOICE_LEVEL_SHIFT)));
      break;
  }
}

/* draw_new_players: the list of the 16 players on the second page of the new-game wizard.
 * Tag: 15:0x5f54 FUN_1070_5f54, FAR CDECL (window, dc or 0 for one of its own, not used); no result. */
DECOMP(15, 0x5f54, draw_new_players, FAR_CDECL)
void draw_new_players(uint16_t window, uint16_t dc, uint16_t part)
{
  enum { FRAME = 30, CLIENT_AT = -20, MARK_AT = -28, WIDEST_LABEL = 776, WIDEST_LENGTH = 11, LABEL = 604, MARGIN = 6 };
  (void)part;
  FRAME_ENTER_REGS(FRAME, 2);
  const bool own_dc = dc == 0;
  if (own_dc) dc = GetDC(window);
  GetClientRect(window, bp_far(CLIENT_AT));
  const uint16_t old_mode = (uint16_t)SetBkMode(dc, TRANSPARENT);
  use_bold(dc);
  g_player_marks_x = (uint16_t)(text_width(dc, game_text(WIDEST_LABEL), WIDEST_LENGTH) + 2 * MARGIN);
  const RectUA *mark = &BP_LOCAL(RectUA, MARK_AT);
  int16_t y = PLAYERS_TOP;
  SetRect(bp_far(MARK_AT), (int16_t)g_player_marks_x, y, (int16_t)(g_player_marks_x + line_height() + 1), (int16_t)(line_height() + y + 1));
  for (uint16_t player = 0; player < MAX_PLAYERS; player++) {
    if (g_race_wizard_view_only != 0 && (int16_t)player >= (int16_t)g_player_count) break;
    uint16_t length = print_value(LABEL, (uint16_t)(player + 1));
    NEAR_AT(uint8_t, DS_TEXT_BUFFER + length++) = ':';
    NEAR_AT(uint8_t, DS_TEXT_BUFFER + length) = 0;
    CALL(draw_text_right, dc, (uint16_t)(g_player_marks_x - MARGIN), (uint16_t)y, DS_TEXT_BUFFER, length, 0);
    CALL(draw_diamond_marker, dc, bp_near(MARK_AT), g_brush_blue);
    if (g_race_wizard_view_only != 0) load_known_player(dc, player);
    else load_choice(g_new_game_players[player]);
    TextOut(dc, (int16_t)(mark->right + MARGIN), y, ds_far(DS_TEXT_BUFFER), (int16_t)strlen(LINN(DS_TEXT_BUFFER)));
    SetTextColor(dc, g_color_btntext);
    OffsetRect(bp_far(MARK_AT), 0, (int16_t)(line_height() + LINE_GAP));
    y = (int16_t)(y + line_height() + LINE_GAP);
  }
  SetBkMode(dc, (int16_t)old_mode);
  if (own_dc) ReleaseDC(window, dc);
  FRAME_LEAVE();
}

/* ---- the second page of the wizard: who plays ---- */

enum {
  PLAYERS_FRAME = 80, PLAYERS_POINT_AT = -4, PLAYERS_WINDOW_AT = -14, PLAYERS_CLICK_AT = -20, PLAYERS_BOX_AT = -30, PLAYERS_MESSAGE_AT = -48, PLAYERS_PAINT_AT = -62,
  PLAYERS_MENUS_AT = -76
};
/* The choices of the menu, without MENU_FIRST. */
enum { MENU_FIRST = 15000, MENU_END = 15100, MENU_NEW = 0, MENU_OPEN = 1, MENU_EDIT = 2, MENU_NOBODY = 3, MENU_STANDARD = 16, MENU_OWN = 32, MENU_COMPUTER = 48 };
/* The pop-up menus: standard races, own races, computer players, two that are never made, and the levels for each kind of computer player. */
enum { STANDARD_MENU, OWN_MENU, COMPUTER_MENU, FIRST_LEVEL_MENU = 5, MENUS_DESTROYED = 6 };

/* The line of the list whose diamond is at this place, -1 when there is none. */
static int16_t player_mark_at(int16_t x, int16_t y)
{
  const int16_t left = (int16_t)g_player_marks_x, size = (int16_t)(line_height() + 1), step = (int16_t)(line_height() + LINE_GAP);
  if (x < left || x >= (int16_t)(left + size) || y < PLAYERS_TOP) return -1;
  y = (int16_t)(y - PLAYERS_TOP);
  return y / step >= MAX_PLAYERS || y % step >= size ? -1 : (int16_t)(y / step);
}

/* Move the buttons below the list, and make the dialog as high as that takes. */
static void place_closing_buttons(uint16_t window)
{
  enum { BUTTONS = 5, SPACE = 72, GAP = 6, SWP_ONLY_MOVE = 5, SWP_ONLY_SIZE = 6 };
  const RectUA *box = &BP_LOCAL(RectUA, PLAYERS_BOX_AT), *outside = &BP_LOCAL(RectUA, PLAYERS_WINDOW_AT);
  int16_t y = (int16_t)(MAX_PLAYERS * line_height() + SPACE);
  GetWindowRect(GetDlgItem(window, closing_button_id(0)), bp_far(PLAYERS_BOX_AT));
  const int16_t button_height = (int16_t)(box->bottom - box->top);
  GetWindowRect(window, bp_far(PLAYERS_WINDOW_AT));
  const int16_t height = (int16_t)(outside->bottom - outside->top);
  if ((int16_t)(button_height + y + GAP) <= height) return;
  for (uint16_t i = 0; i < BUTTONS; i++) {
    const uint16_t button = GetDlgItem(window, closing_button_id(i));
    GetWindowRect(button, bp_far(PLAYERS_BOX_AT));
    MapWindowPoints(0, window, bp_far(PLAYERS_BOX_AT), 2);
    OffsetRect(bp_far(PLAYERS_BOX_AT), 0, (int16_t)(y - box->top));
    SetWindowPos(button, 0, box->left, box->top, 0, 0, SWP_ONLY_MOVE);
  }
  y = (int16_t)(box->bottom + GAP);
  GetClientRect(window, bp_far(PLAYERS_BOX_AT));
  if (height < y) SetWindowPos(window, 0, 0, 0, (int16_t)(outside->right - outside->left), (int16_t)(height - box->bottom + y), SWP_ONLY_SIZE);
}

static uint16_t *player_menu(uint16_t n) { return &BP_LOCAL(uint16_t, PLAYERS_MENUS_AT + 2 * n); }
static uint16_t check_mark(bool on) { return on ? MF_CHECKED : 0; }
/* A menu item with a game text, or with the name of a race. The words of AppendMenu are on the stack while the text is made. */
static void append_text_item(uint16_t menu, uint16_t flags, uint16_t id, uint16_t number)
{
  push16(menu);
  push16(flags);
  push16(id);
  const uint16_t text = game_text(number);
  drop_words(3);
  AppendMenu(menu, flags, id, ds_far(text));
}
static void append_race_item(uint16_t menu, uint16_t flags, uint16_t id, uint16_t race)
{
  push16(menu);
  push16(flags);
  push16(id);
  const uint16_t text = CALL16(format_player_name, 0, 1, 1, 1, 0, race);
  drop_words(3);
  AppendMenu(menu, flags, id, ds_far(text));
}

/* The random race and the expansion player get the check mark of the last race. */
static void make_standard_menu(uint16_t choice)
{
  enum { RANDOM_TEXT = 517, EXPANSION_TEXT = 519, FIRST_ID = MENU_FIRST + MENU_STANDARD };
  const uint16_t menu = CreatePopupMenu();
  *player_menu(STANDARD_MENU) = menu;
  uint16_t mark = 0;
  for (uint16_t i = 0; i < RANDOM_RACE; i++) {
    mark = check_mark(choice == choice_of(PLAYED_BY_STANDARD_RACE, i));
    append_race_item(menu, mark, (uint16_t)(FIRST_ID + i), standard_race(i));
  }
  append_text_item(menu, mark, FIRST_ID + RANDOM_RACE, RANDOM_TEXT);
  append_text_item(menu, mark, FIRST_ID + EXPANSION_PLAYER, EXPANSION_TEXT);
}
static void make_own_menu(uint16_t choice)
{
  enum { NEW_TEXT = 765, OPEN_TEXT = 766 };
  const uint16_t menu = CreatePopupMenu();
  *player_menu(OWN_MENU) = menu;
  append_text_item(menu, 0, MENU_FIRST + MENU_NEW, NEW_TEXT);
  append_text_item(menu, 0, MENU_FIRST + MENU_OPEN, OPEN_TEXT);
  for (uint16_t i = 0; (int16_t)i < (int16_t)g_own_race_count; i++)
    append_race_item(menu, check_mark(choice == (uint16_t)(i * CHOICE_STEP + PLAYED_BY_OWN_RACE)), (uint16_t)(MENU_FIRST + MENU_OWN + i), own_race(i));
}
/* The check marks here belong to a wrong choice: that of the next standard race, not that of the computer player. */
static void make_computer_menus(uint16_t choice)
{
  enum { OFF_BY = CHOICE_STEP + PLAYED_BY_STANDARD_RACE, KIND_MASK = 31, LEVEL_STEP = 8 };
  const uint16_t menu = CreatePopupMenu();
  *player_menu(COMPUTER_MENU) = menu;
  for (uint16_t kind = 0; kind < COMPUTER_KINDS; kind++) {
    const uint16_t levels = CreatePopupMenu(), marked = (uint16_t)(kind * CHOICE_STEP + OFF_BY);
    *player_menu((uint16_t)(FIRST_LEVEL_MENU + kind)) = levels;
    for (uint16_t level = 0; level < COMPUTER_LEVELS; level++)
      AppendMenu(levels, check_mark(choice == (uint16_t)(marked + (level << CHOICE_LEVEL_SHIFT))), (uint16_t)(MENU_FIRST + MENU_COMPUTER + level * LEVEL_STEP + kind),
                 ds_far(NEAR_AT(uint16_ua, DS_COMPUTER_LEVELS + 2 * level)));
    AppendMenu(menu, check_mark((choice & KIND_MASK) == marked) | MF_POPUP, levels, ds_far(NEAR_AT(uint16_ua, DS_COMPUTER_KINDS + 2 * kind)));
  }
}
static uint16_t make_players_menu(uint16_t choice)
{
  enum { STANDARD_TEXT = 759, OWN_TEXT = 760, COMPUTER_TEXT = 761, NOBODY_TEXT = 762, EDIT_TEXT = 764 };
  make_standard_menu(choice);
  make_own_menu(choice);
  make_computer_menus(choice);
  const uint16_t menu = CreatePopupMenu(), kind = played_by(choice);
  g_popup_choice = (uint16_t)NO_CHOICE; /* the word of the last menu command */
  append_text_item(menu, check_mark(kind == PLAYED_BY_STANDARD_RACE) | MF_POPUP, *player_menu(STANDARD_MENU), STANDARD_TEXT);
  append_text_item(menu, check_mark(kind == PLAYED_BY_OWN_RACE) | MF_POPUP, *player_menu(OWN_MENU), OWN_TEXT);
  if (kind == PLAYED_BY_STANDARD_RACE || kind == PLAYED_BY_OWN_RACE) append_text_item(menu, 0, MENU_FIRST + MENU_EDIT, EDIT_TEXT);
  AppendMenu(menu, MF_SEPARATOR, 0, 0);
  append_text_item(menu, check_mark(kind == PLAYED_BY_COMPUTER) | MF_POPUP, *player_menu(COMPUTER_MENU), COMPUTER_TEXT);
  AppendMenu(menu, MF_SEPARATOR, 0, 0);
  append_text_item(menu, check_mark(kind == PLAYED_BY_NOBODY), MENU_FIRST + MENU_NOBODY, NOBODY_TEXT);
  return menu;
}
/* Show the menu for a player; the item is in g_popup_choice, -1 for none. Six handles are destroyed: the menus of the last six computer races
 * are forgotten, and two of the six are words that nobody has set. */
static void track_players_menu(uint16_t window, uint16_t choice, bool left_button)
{
  const PointUA *click = &BP_LOCAL(PointUA, PLAYERS_CLICK_AT);
  const MSG16 *message = LIN(bp_far(PLAYERS_MESSAGE_AT));
  const uint16_t menu = make_players_menu(choice);
  TrackPopupMenu(menu, (left_button ? TPM_LEFTBUTTON : TPM_RIGHTBUTTON) | TPM_CENTERALIGN, click->x, click->y, 0, window, 0);
  DestroyMenu(menu);
  for (uint16_t i = 0; i < MENUS_DESTROYED; i++) DestroyMenu(*player_menu(i));
  if (PeekMessage(bp_far(PLAYERS_MESSAGE_AT), window, WM_COMMAND, WM_COMMAND, PM_NOYIELD) == 0) return;
  uint16_t command;
  memcpy(&command, &message->wParam, sizeof command);
  if (command >= MENU_FIRST && command < MENU_END) g_popup_choice = (uint16_t)(command - MENU_FIRST);
}

static void keep_own_race(uint16_t number)
{
  memcpy(&NEAR_AT(struct Player, own_race(number)), &NEAR_AT(struct Player, DS_CHOSEN_RACE), sizeof(struct Player));
  copy_text(own_race_file(number), ds_far(DS_RACE_FILE_NAME));
}
/* Keep the race DS:0x51b4 as another own race; the result is the choice of it. The original means to use one of the 16 places again that no
 * player has, but its test never finds one: a seventeenth race is lost. */
static int16_t add_own_race(void)
{
  if ((int16_t)g_own_race_count >= MAX_PLAYERS) return NO_CHOICE;
  const uint16_t number = g_own_race_count++;
  keep_own_race(number);
  return (int16_t)(number << CHOICE_SHIFT | PLAYED_BY_OWN_RACE);
}
/* "Edit": a standard race becomes an own race, an own race is changed for all its players. */
static int16_t edit_race(uint16_t window, uint16_t choice, bool *changed)
{
  const bool standard = played_by(choice) == PLAYED_BY_STANDARD_RACE;
  const uint16_t number = choice >> CHOICE_SHIFT;
  struct Player *chosen = &NEAR_AT(struct Player, DS_CHOSEN_RACE);
  memcpy(chosen, &NEAR_AT(struct Player, standard ? standard_race(number) : own_race(number)), sizeof *chosen);
  if (!standard) copy_text(DS_RACE_FILE_NAME, ds_far(own_race_file(number)));
  g_player_password = chosen->password;
  g_password_given = 0;
  if (CALL16(ask_password) == 0) return NO_CHOICE;
  if (chosen->password != 0) strcpy((void *)g_race_password_text, (const void *)g_password_text_given);
  else g_race_password_text[0] = 0;
  if (!edit_chosen_race(window, 0)) return NO_CHOICE;
  if (standard) return add_own_race();
  keep_own_race(number);
  *changed = true;
  return (int16_t)choice;
}
/* Do what the menu item says; the result is the new choice, or -1. */
static int16_t do_menu_item(uint16_t window, uint16_t choice, bool *changed)
{
  const int16_t item = (int16_t)g_popup_choice;
  switch (item) {
    case NO_CHOICE: return NO_CHOICE;
    case MENU_NEW:
      memcpy(&NEAR_AT(struct Player, DS_CHOSEN_RACE), &NEAR_AT(struct Player, DS_STANDARD_RACES), sizeof(struct Player));
      return edit_chosen_race(window, 0) ? add_own_race() : NO_CHOICE;
    case MENU_OPEN: return CALLS(open_game_file, window, 1) > 0 ? add_own_race() : NO_CHOICE;
    case MENU_EDIT: return edit_race(window, choice, changed);
    case MENU_NOBODY: return PLAYED_BY_NOBODY;
    default: break;
  }
  if (item >= MENU_COMPUTER) return (int16_t)((item - MENU_COMPUTER) << CHOICE_SHIFT | PLAYED_BY_COMPUTER);
  if (item >= MENU_OWN) return (int16_t)((item - MENU_OWN) << CHOICE_SHIFT | PLAYED_BY_OWN_RACE);
  if (item >= MENU_STANDARD) return (int16_t)((item - MENU_STANDARD) << CHOICE_SHIFT | PLAYED_BY_STANDARD_RACE);
  return NO_CHOICE;
}
/* The players are the first places without a gap: nobody at a place clears those behind it, a new player fills the free places before it. */
static void set_player_choice(uint16_t window, int16_t player, uint8_t choice)
{
  g_new_game_players[player] = choice;
  if (choice == PLAYED_BY_NOBODY) {
    for (int16_t i = (int16_t)(player + 1); i < MAX_PLAYERS; i++) g_new_game_players[i] = PLAYED_BY_NOBODY;
  } else {
    for (int16_t i = (int16_t)(player - 1); i >= 0 && g_new_game_players[i] == PLAYED_BY_NOBODY; i--) g_new_game_players[i] = choice;
  }
  InvalidateRect(window, 0, 1);
}
static void choose_player(uint16_t window, uint32_t place, bool left_button)
{
  BP_LOCAL(uint32_ua, PLAYERS_CLICK_AT) = place;
  const int16_t player = player_mark_at((int16_t)place, (int16_t)(place >> 16));
  if (player < 0) return;
  const uint16_t choice = g_new_game_players[player];
  ClientToScreen(window, bp_far(PLAYERS_CLICK_AT));
  track_players_menu(window, choice, left_button);
  bool changed = false;
  const int16_t new_choice = do_menu_item(window, choice, &changed);
  if (new_choice != NO_CHOICE && (changed || new_choice != (int16_t)choice)) set_player_choice(window, player, (uint8_t)new_choice);
  SetFocus(window);
}

/* The word that says "draw everything" is on the stack already while BeginPaint sends its messages; the drawing function, called with the window
 * and the device context only, finds it as its last argument. */
enum { DRAW_ALL = -1 };
static uint16_t begin_page_paint(uint16_t window, int16_t paint_at)
{
  push16((uint16_t)DRAW_ALL);
  return BeginPaint(window, bp_far(paint_at));
}
static void end_page_paint(uint16_t window, int16_t paint_at)
{
  drop_words(1);
  EndPaint(window, bp_far(paint_at));
}

/* NEWGAMEDLG2: the second page of the advanced dialogs of a new game: who plays.
 * Tag: 15:0x55a6 NEWGAMEDLG2, FAR PASCAL (window, message, wParam, lParam), a dialog procedure.
 * A click on the diamond of a player opens a menu. It ends like the first page (15:0x4efe), but not without a player. */
DECOMP(15, 0x55a6, NEWGAMEDLG2, FAR_PASCAL)
uint16_t NEWGAMEDLG2(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { SECOND_PAGE = 2, HELP_TOPIC = 1020, NEED_A_PLAYER = 385, CONTROLS_FIRST = 401, CONTROLS_LAST = 448 };
  FRAME_ENTER_REGS(PLAYERS_FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT: {
      const uint16_t dc = begin_page_paint(window, PLAYERS_PAINT_AT);
      CALL(draw_new_players, window, dc);
      end_page_paint(window, PLAYERS_PAINT_AT);
      answer = 1;
      break;
    }
    case WM_ERASEBKGND:
      erase_dialog(window, wParam, PLAYERS_BOX_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (is_control(window, (uint16_t)lParam, CONTROLS_FIRST, CONTROLS_LAST) || lParam >> 16 == CTLCOLOR_STATIC) answer = color_control(wParam);
      break;
    case WM_SETCURSOR:
      if (g_race_wizard_view_only != 0) break;
      GetCursorPos(bp_far(PLAYERS_POINT_AT));
      ScreenToClient(window, bp_far(PLAYERS_POINT_AT));
      if (player_mark_at(BP_LOCAL(PointUA, PLAYERS_POINT_AT).x, BP_LOCAL(PointUA, PLAYERS_POINT_AT).y) < 0) break;
      SetCursor(g_cursor_hot_spot);
      answer = 1;
      break;
    case WM_INITDIALOG:
      CALL(set_new_game_title, window, SECOND_PAGE);
      place_closing_buttons(window);
      CALL(window_place, window, DS_NEW_GAME_PLACE, 1);
      answer = 1;
      break;
    case WM_COMMAND: {
      if (wParam == ID_HELP) {
        WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, HELP_TOPIC);
        answer = 1;
        break;
      }
      const uint16_t button = closing_button(wParam);
      if (button == CLOSING_BUTTONS) break;
      if (button != PAGE_CANCEL && g_new_game_players[0] == PLAYED_BY_NOBODY && g_race_wizard_view_only == 0) {
        CALL(show_message, NEED_A_PLAYER, MB_ICONHAND);
        break;
      }
      CALL(window_place, window, DS_NEW_GAME_PLACE, 0);
      EndDialog(window, (int16_t)button);
      answer = 1;
      break;
    }
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
      if (g_race_wizard_view_only == 0) choose_player(window, lParam, message == WM_LBUTTONDOWN);
      break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- the third page of the wizard: the conditions of victory ---- */

enum { VICTORY_BOX_FIRST = 291, VICTORY_BOXES = 7, VICTORY_BOX_LAST = VICTORY_BOX_FIRST + VICTORY_BOXES - 1 };
enum { ARROW_UP = BUTTON_UP | BUTTON_NO_SHAFT | BUTTON_FLAT, ARROW_DOWN = BUTTON_DOWN | BUTTON_NO_SHAFT | BUTTON_FLAT };

/* The check box of a line has this condition; the second line also has the number of fields. */
static uint16_t condition_of_box(uint16_t box) { return (uint16_t)(box < CONDITION_TECH_FIELDS ? box : box + 1); }
/* The rectangle of an arrow button: two for each condition, up and down. */
static uint16_t arrow_at(uint16_t arrow) { return (uint16_t)(g_race_wizard_layout + arrow * sizeof(RectUA)); }

enum { VICTORY_FRAME = 52, VICTORY_CLIENT_AT = -40, VICTORY_LINE_AT = -48 };
struct VictoryDrawing {
  uint16_t window, dc;
  uint16_t part;        /* one condition, or DRAW_ALL */
  uint16_t disabled;    /* BUTTON_DISABLED or 0 */
  uint16_t text;        /* the number of the next text */
  uint16_t condition;
  int16_t digit, x, y;
};
static uint16_t draw_victory_text(struct VictoryDrawing *drawing)
{
  const uint16_t length = load_value(drawing->text++);
  if (drawing->part == (uint16_t)DRAW_ALL) TextOut(drawing->dc, drawing->x, drawing->y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  return (uint16_t)text_width(drawing->dc, DS_TEXT_BUFFER, length);
}
/* Where the text of a line starts: next to its check box; the last two lines are below the boxes. */
static void place_victory_line(struct VictoryDrawing *drawing, uint16_t line)
{
  enum { GAP = 6, NEEDED_LINE = VICTORY_BOXES };
  const RectUA *box = &BP_LOCAL(RectUA, VICTORY_LINE_AT);
  if (line < VICTORY_BOXES) {
    GetWindowRect(GetDlgItem(drawing->window, (uint16_t)(VICTORY_BOX_FIRST + line)), bp_far(VICTORY_LINE_AT));
    MapWindowPoints(0, drawing->window, bp_far(VICTORY_LINE_AT), 2);
    drawing->x = (int16_t)(box->right + 2);
    drawing->y = (int16_t)((int16_t)(box->bottom - box->top) / 2 - (line_height() >> 1) + box->top);
    return;
  }
  drawing->x = box->left;
  drawing->y = (int16_t)(box->bottom + GAP + (line == NEEDED_LINE ? 0 : 3 * line_height() / 2));
}
static void draw_victory_arrows(const struct VictoryDrawing *drawing)
{
  enum { GAP = 4, ABOVE = 3, WIDTH = 15 };
  const uint16_t up = arrow_at((uint16_t)(2 * drawing->condition)), down = (uint16_t)(up + sizeof(RectUA));
  RectUA *place = &NEAR_AT(RectUA, up);
  place->left = (int16_t)(drawing->x + GAP);
  place->top = (int16_t)(drawing->y - ABOVE);
  place->right = (int16_t)(place->left + WIDTH);
  place->bottom = (int16_t)((line_height() >> 1) + place->top + ABOVE);
  NEAR_AT(RectUA, down) = *place;
  OffsetRect(ds_far(down), 0, (int16_t)(place->bottom - place->top - 1));
  if (drawing->part != (uint16_t)DRAW_ALL) return;
  CALL(draw_button, drawing->dc, up, drawing->disabled | ARROW_UP, 0, 0);
  CALL(draw_button, drawing->dc, down, drawing->disabled | ARROW_DOWN, 0, 0);
}
/* A value right-aligned in its column of `digits`, its arrows, and the text behind them. */
static void draw_victory_value(struct VictoryDrawing *drawing, uint16_t digits, bool percent)
{
  enum { GAP = 4 };
  int16_t width = (int16_t)(digits * drawing->digit);
  const uint16_t value = CALL16(victory_condition_value, DS_GAME_HEADER, drawing->condition, 0);
  print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, value);
  if (percent) {
    width = (int16_t)(width + 3 * drawing->digit / 2);
    append_text(DS_TEXT_BUFFER, DS_PERCENT);
  }
  drawing->x = (int16_t)(drawing->x + width);
  if (drawing->part == (uint16_t)DRAW_ALL || drawing->condition == drawing->part || drawing->condition == CONDITIONS_NEEDED)
    CALL(draw_text_right, drawing->dc, (uint16_t)drawing->x, (uint16_t)drawing->y, DS_TEXT_BUFFER, 0, (uint16_t)width);
  draw_victory_arrows(drawing);
  drawing->x = (int16_t)(NEAR_AT(RectUA, arrow_at((uint16_t)(2 * drawing->condition))).right + GAP);
  drawing->x = (int16_t)(drawing->x + draw_victory_text(drawing));
  drawing->condition++;
}

/* draw_victory_conditions: the conditions of victory on the third page of the new-game wizard.
 * Tag: 15:0x64dc FUN_1070_64dc, FAR CDECL (window, dc or 0 for one of its own, a condition or -1 = everything); no result.
 * With a condition only its value is drawn, and the number of conditions that must be met. The places of the arrow buttons are noted. */
DECOMP(15, 0x64dc, draw_victory_conditions, FAR_CDECL)
void draw_victory_conditions(uint16_t window, uint16_t dc, uint16_t part)
{
  enum { LINES = 9, VALUES = 2, FIRST_TEXT = 921 };
  static const struct { uint8_t digits[VALUES]; bool percent; } lines[LINES] = {
      {{3, 0}, true}, {{2, 1}, false}, {{5, 0}, false}, {{3, 0}, true}, {{3, 0}, false}, {{3, 0}, false}, {{3, 0}, false}, {{1, 0}, false}, {{3, 0}, false}};
  FRAME_ENTER_REGS(VICTORY_FRAME, 2);
  const bool own_dc = dc == 0;
  const uint16_t disabled = g_race_wizard_view_only != 0 ? BUTTON_DISABLED : 0;
  if (own_dc) dc = GetDC(window);
  GetClientRect(window, bp_far(VICTORY_CLIENT_AT));
  const uint16_t old_mode = (uint16_t)SetBkMode(dc, OPAQUE);
  const uint32_t old_color = SetBkColor(dc, g_color_btnface);
  use_bold(dc);
  struct VictoryDrawing drawing = {window, dc, part, disabled, FIRST_TEXT, 0, text_width(dc, DS_DIGIT, 1), 0, 0};
  for (uint16_t line = 0; line < LINES; line++) {
    place_victory_line(&drawing, line);
    drawing.x = (int16_t)(drawing.x + draw_victory_text(&drawing));
    draw_victory_value(&drawing, lines[line].digits[0], lines[line].percent);
    if (lines[line].digits[1] != 0) draw_victory_value(&drawing, lines[line].digits[1], false);
    else drawing.text++;
  }
  g_race_wizard_buttons = (uint16_t)(2 * drawing.condition);
  SetBkColor(dc, old_color);
  SetBkMode(dc, (int16_t)old_mode);
  if (own_dc) ReleaseDC(window, dc);
  FRAME_LEAVE();
}

/* press_victory_button: change the value of a condition while the mouse button is down on one of its arrows.
 * Tag: 15:0x6840 FUN_1070_6840, FAR CDECL (window, point: x and y, MK_* keys); AX = 0 when there is no arrow. Shift or Ctrl make steps of five. */
DECOMP(15, 0x6840, press_victory_button, FAR_CDECL)
uint16_t press_victory_button(uint16_t window, uint32_t point, uint16_t keys)
{
  enum { FRAME = 32, BUTTON_AT = -32, REPEAT = 80, BIG_STEP = 5, MK_SHIFT_OR_CONTROL = 12 };
  FRAME_ENTER_REGS(FRAME, 2);
  const int16_t arrow = CALLS(wizard_button_at, ARG32(point));
  if (arrow < 0) {
    FRAME_LEAVE();
    return 0;
  }
  const uint16_t condition = (uint16_t)(arrow >> 1);
  const bool up = (arrow & 1) == 0;
  CALL(init_button, bp_near(BUTTON_AT), window, 0, arrow_at((uint16_t)arrow), up ? ARROW_UP : ARROW_DOWN, REPEAT, 0, 0, 0);
  int16_t step = up ? 1 : -1;
  if ((keys & MK_SHIFT_OR_CONTROL) != 0) step = (int16_t)(step * BIG_STEP);
  while (CALL16(track_button, bp_near(BUTTON_AT)) != 0) {
    const uint16_t value = CALL16(victory_condition_value, DS_GAME_HEADER, condition, 1);
    if (CALL16(set_victory_value, DS_GAME_HEADER, condition, (uint16_t)(value + step)) != value)
      CALL(draw_victory_conditions, window, BP_LOCAL(struct PushButton, BUTTON_AT).dc, condition);
  }
  FRAME_LEAVE();
  return 1;
}

/* set_new_game_title: "step ... of 3" in the title of a page; another text when the settings are only looked at.
 * Tag: 15:0x690e FUN_1070_690e, FAR CDECL (window, page 1 to 3); no result. */
DECOMP(15, 0x690e, set_new_game_title, FAR_CDECL)
void set_new_game_title(uint16_t window, uint16_t page)
{
  enum { FRAME = 50, FORMAT_AT = -50, FIRST_TITLE = 268 };
  FRAME_ENTER(FRAME);
  CALL(load_string_near, (uint16_t)(g_race_wizard_view_only + FIRST_TITLE), bp_near(FORMAT_AT));
  push16(page);
  _wsprintf(ds_far(DS_TEXT_BUFFER), bp_far(FORMAT_AT), MK_FP(rt_ss, rt_sp));
  drop_words(1);
  SetWindowText(window, ds_far(DS_TEXT_BUFFER));
  FRAME_LEAVE();
}

/* NEWGAMEDLG3: the third page of the advanced dialogs of a new game: the conditions of victory.
 * Tag: 15:0x6286 NEWGAMEDLG3, FAR PASCAL (window, message, wParam, lParam), a dialog procedure.
 * It ends like the first page (15:0x4efe). A check box that was clicked also updates how many conditions can be asked for. */
DECOMP(15, 0x6286, NEWGAMEDLG3, FAR_PASCAL)
uint16_t NEWGAMEDLG3(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 46, POINT_AT = -4, CLIENT_AT = -12, PAINT_AT = -44, THIRD_PAGE = 3, HELP_TOPIC = 1021 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT: {
      const uint16_t dc = begin_page_paint(window, PAINT_AT);
      CALL(draw_victory_conditions, window, dc);
      end_page_paint(window, PAINT_AT);
      answer = 1;
      break;
    }
    case WM_ERASEBKGND:
      erase_dialog(window, wParam, CLIENT_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (is_control(window, (uint16_t)lParam, VICTORY_BOX_FIRST, VICTORY_BOX_LAST) || lParam >> 16 == CTLCOLOR_STATIC) answer = color_control(wParam);
      break;
    case WM_SETCURSOR:
      GetCursorPos(bp_far(POINT_AT));
      ScreenToClient(window, bp_far(POINT_AT));
      if (CALLS(wizard_button_at, ARG32(BP_LOCAL(uint32_ua, POINT_AT))) < 0) break;
      SetCursor(g_cursor_hot_spot);
      answer = 1;
      break;
    case WM_INITDIALOG:
      CALL(set_new_game_title, window, THIRD_PAGE);
      for (uint16_t box = 0; box < VICTORY_BOXES; box++) {
        const uint16_t id = (uint16_t)(VICTORY_BOX_FIRST + box);
        check_box(window, id, CALL16(victory_condition_counts, DS_GAME_HEADER, condition_of_box(box)) != 0);
        if (g_race_wizard_view_only != 0) disable_control(window, id);
      }
      CALL(window_place, window, DS_NEW_GAME_PLACE, 1);
      answer = 1;
      break;
    case WM_COMMAND: {
      if (wParam == ID_HELP) {
        WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, HELP_TOPIC);
        answer = 1;
        break;
      }
      const uint16_t button = closing_button(wParam);
      if (button != CLOSING_BUTTONS) {
        CALL(window_place, window, DS_NEW_GAME_PLACE, 0);
        EndDialog(window, (int16_t)button);
        answer = 1;
      } else if (wParam >= VICTORY_BOX_FIRST && wParam <= VICTORY_BOX_LAST) {
        const uint16_t on = (uint16_t)SendMessage(GetDlgItem(window, wParam), BM_GETCHECK, 0, 0);
        CALL(enable_victory_condition, DS_GAME_HEADER, condition_of_box((uint16_t)(wParam - VICTORY_BOX_FIRST)), on);
        CALL(draw_victory_conditions, window, 0, CONDITIONS_NEEDED);
      }
      break;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
      BP_LOCAL(uint32_ua, POINT_AT) = lParam;
      answer = CALL16(press_victory_button, window, ARG32(lParam), wParam);
      break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- a new game from the answers of the user ---- */

/* The text in the frame with a zero for every "|". */
static void split_filter(int16_t at)
{
  for (uint8_t *c = &BP_LOCAL(uint8_t, at); *c != 0; c++)
    if (*c == '|') *c = 0;
}

/* ask_new_game_name: ask where to write a new game.
 * Tag: 15:0x7868 FUN_1070_7868, FAR CDECL (name: near pointer to the proposed name or 0, takes the answer); AX = 0 when the user cancelled.
 * The name always gets the extension xy; a name without an extension gets it without a dot. */
DECOMP(15, 0x7868, ask_new_game_name, FAR_CDECL)
uint16_t ask_new_game_name(uint16_t name)
{
  enum {
    FRAME = 844, EXTENSION_AT = -4, DIALOG_AT = -76, FILE_AT = -332, FILTER_AT = -588, TITLE_AT = -844, NAME_BYTES = 256, FILTER_TEXT = 773,
    FLAGS = OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOREADONLYRETURN
  };
  FRAME_ENTER_REGS(FRAME, 2);
  uint8_t *file = &BP_LOCAL(uint8_t, FILE_AT), *extension = &BP_LOCAL(uint8_t, EXTENSION_AT);
  strcpy((void *)file, name != 0 ? LINN(name) : "");
  CALL(load_string_near, FILTER_TEXT, bp_near(FILTER_AT));
  split_filter(FILTER_AT);
  strcpy((void *)extension, "xy");
  OPENFILENAME16 *dialog = LIN(bp_far(DIALOG_AT));
  memset(dialog, 0, sizeof *dialog);
  dialog->lStructSize = sizeof *dialog;
  dialog->hwndOwner = g_main_window;
  dialog->lpstrFilter = bp_far(FILTER_AT);
  dialog->nFilterIndex = 1;
  dialog->lpstrFile = bp_far(FILE_AT);
  dialog->nMaxFile = NAME_BYTES;
  dialog->lpstrFileTitle = bp_far(TITLE_AT);
  dialog->nMaxFileTitle = NAME_BYTES;
  dialog->lpstrInitialDir = ds_far(DS_LAST_DIRECTORY);
  dialog->lpstrTitle = ds_far(DS_CAPTION_GAME_NAME);
  dialog->lpstrDefExt = bp_far(EXTENSION_AT);
  dialog->Flags = FLAGS;
  const bool answered = GetSaveFileName(bp_far(DIALOG_AT)) != 0;
  if (answered) {
    if (dialog->nFileExtension != 0) strcpy((void *)(file + (int16_t)dialog->nFileExtension), (const void *)extension);
    else strcat((void *)file, (const void *)extension);
    strcpy(LINN(name), (const void *)file);
  }
  FRAME_LEAVE();
  return answered;
}

enum {
  WIZARD_FRAME = 3818, WIZARD_HEADER_AT = -110, WIZARD_LAYOUT_AT = -270, WIZARD_FILES_AT = -478, WIZARD_NAME_AT = -734, WIZARD_RACES_AT = -3806
};
static void save_header(void) { memcpy(&BP_LOCAL(struct GameHeader, WIZARD_HEADER_AT), &NEAR_AT(struct GameHeader, DS_GAME_HEADER), sizeof(struct GameHeader)); }
static void restore_header(void) { memcpy(&NEAR_AT(struct GameHeader, DS_GAME_HEADER), &BP_LOCAL(struct GameHeader, WIZARD_HEADER_AT), sizeof(struct GameHeader)); }

static uint16_t run_dialog(uint16_t window, uint16_t template, uint32_t procedure)
{
  const uint32_t instance = MakeProcInstance(procedure, g_app_instance);
  const uint16_t button = (uint16_t)DialogBox(g_app_instance, template, window, instance);
  FreeProcInstance(instance);
  return button;
}

/* The players of the open game, to look at them. */
static void list_known_players(void)
{
  enum { IS_KNOWN = 1 };
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    if ((player_row(player)->status_flags & IS_KNOWN) == 0) {
      g_new_game_players[player] = choice_of(PLAYED_BY_STANDARD_RACE, RANDOM_RACE);
      continue;
    }
    g_new_game_players[player] = choice_of(PLAYED_BY_OWN_RACE, player);
    memcpy(&NEAR_AT(struct Player, own_race(player)), player_row(player), sizeof(struct Player));
    NEAR_AT(uint8_t, own_race_file(player)) = 0;
  }
}

/* The settings before the user has said anything: four players, and the usual conditions of victory. */
static void set_default_players(void)
{
  memset(&NEAR_AT(struct GameHeader, DS_GAME_HEADER), 0, sizeof(struct GameHeader));
  g_planet_count_in_game = BP_LOCAL(struct GameHeader, WIZARD_HEADER_AT).planet_count;
  g_player_count = BP_LOCAL(struct GameHeader, WIZARD_HEADER_AT).player_count;
  g_new_game_players[0] = choice_of(PLAYED_BY_STANDARD_RACE, 0);
  g_new_game_players[1] = 1 << CHOICE_LEVEL_SHIFT | PLAYED_BY_COMPUTER;
  g_new_game_players[2] = 1 << CHOICE_LEVEL_SHIFT | 1 << CHOICE_SHIFT | PLAYED_BY_COMPUTER;
  g_new_game_players[3] = RANDOM_LEVEL << CHOICE_LEVEL_SHIFT | 2 << CHOICE_SHIFT | PLAYED_BY_COMPUTER;
}
static void set_default_conditions(void)
{
  static const uint8_t conditions[] = {CONDITION_COUNTS | 8, CONDITION_COUNTS | 14, CONDITION_COUNTS | 2, 10, CONDITION_COUNTS | 8, 9, 9, 7, 1};
  memcpy(NEAR_AT(struct GameHeader, DS_GAME_HEADER).victory_conditions, conditions, sizeof conditions);
}
/* The settings of a game from the first, simple dialog: the race that was chosen there, and what the difficulty means; the result is the difficulty. */
static uint16_t use_simple_settings(void)
{
  enum { FIRST_TITLE = 455, SIZES = 5, DISTANT = 2, KEPT_FLAGS = GAME_ONE_PERSON | GAME_TUTORIAL };
  memset(g_new_game_players, 0, MAX_PLAYERS);
  if (g_current_turn < STANDARD_RACES) {
    g_new_game_players[0] = choice_of(PLAYED_BY_STANDARD_RACE, g_current_turn);
  } else {
    g_new_game_players[0] = choice_of(PLAYED_BY_OWN_RACE, 0);
    NEAR_AT(uint8_t, own_race_file(0)) = 0;
    g_own_race_count = 1;
  }
  const uint16_t difficulty = g_planet_density;
  CALL(choose_opponents, 0, difficulty);
  g_planet_density = 1;
  g_starting_distance = (int16_t)difficulty >= HARDER ? DISTANT : 1;
  g_game_flags = (uint8_t)((g_game_flags & KEPT_FLAGS) | (difficulty == EXPERT ? GAME_COMPUTERS_ALLIED : 0));
  CALL(load_string_near, (uint16_t)(FIRST_TITLE + difficulty * SIZES + g_universe_size_index), DS_GAME_TITLE);
  return difficulty;
}

/* Ask for the name of the game file, in the frame. */
static bool ask_name(void)
{
  enum { PROPOSED_NAME = 772 };
  CALL(load_string_near, PROPOSED_NAME, bp_near(WIZARD_NAME_AT));
  return CALL16(ask_new_game_name, bp_near(WIZARD_NAME_AT)) != 0;
}
/* The three pages of the advanced dialogs and the question for the name; true when the game is to be made. */
static bool run_wizard_pages(uint16_t window, uint16_t difficulty)
{
  enum { UNIVERSE_DIALOG = 390, PLAYERS_DIALOG = 391, VICTORY_DIALOG = 392 };
  enum { UNIVERSE_PAGE, PLAYERS_PAGE, VICTORY_PAGE, NAME_PAGE } page = UNIVERSE_PAGE;
  uint16_t shown = 0, button;
  for (;;) {
    switch (page) {
      case UNIVERSE_PAGE:
        button = run_dialog(window, UNIVERSE_DIALOG, FN_NEWGAMEDLG);
        if (button == PAGE_CANCEL) return false;
        CALL(choose_opponents, shown, difficulty);
        page = button == PAGE_FINISH ? NAME_PAGE : PLAYERS_PAGE;
        break;
      case PLAYERS_PAGE:
        button = run_dialog(window, PLAYERS_DIALOG, FN_NEWGAMEDLG2);
        if (button == PAGE_CANCEL) return false;
        if (shown < PLAYERS_PAGE) shown = PLAYERS_PAGE;
        CALL(choose_opponents, shown, difficulty);
        page = button == PAGE_BACK ? UNIVERSE_PAGE : button == PAGE_FINISH ? NAME_PAGE : VICTORY_PAGE;
        break;
      case VICTORY_PAGE:
        button = run_dialog(window, VICTORY_DIALOG, FN_NEWGAMEDLG3);
        if (button == PAGE_CANCEL) return false;
        shown = VICTORY_PAGE;
        page = button == PAGE_BACK ? PLAYERS_PAGE : NAME_PAGE;
        break;
      default:
        if (g_race_wizard_view_only != 0) return false;
        if (ask_name()) return true;
        page = UNIVERSE_PAGE;
        break;
    }
  }
}

/* The record of a player for what was chosen for a place. */
static void make_standard_player(uint16_t player, uint16_t number)
{
  enum { NOBODY_KNOWS = -1 };
  if (number <= RANDOM_RACE) {
    copy_race(player, ds_far(standard_race(number)));
    return;
  }
  copy_race(player, ds_far(standard_race((uint16_t)random_number(STANDARD_RACES))));
  struct Player *row = player_row(player);
  row->status_flags = (uint8_t)((row->status_flags & ~PLAYER_AI_LEVEL_MASK) | PLAYER_STATUS_COMPUTER | PLAYER_AI_KIND_MASK);
  row->password = (uint32_t)NOBODY_KNOWS;
}
static void make_computer_player(uint16_t player, uint16_t choice)
{
  enum { LEVEL_SHIFT = 2, KIND_SHIFT = 5 };
  uint16_t kind = choice_number(choice) & CHOICE_COMPUTER_MASK, level = choice >> CHOICE_LEVEL_SHIFT;
  if (level >= RANDOM_LEVEL) level = (uint16_t)random_number(RANDOM_LEVEL);
  if (kind >= RANDOM_RACE) kind = (uint16_t)random_number(RANDOM_RACE);
  copy_race(player, computer_race(kind, level));
  uint8_t *status = &player_row(player)->status_flags;
  *status = (uint8_t)((*status & ~(PLAYER_AI_LEVEL_MASK | PLAYER_AI_KIND_MASK)) | PLAYER_STATUS_COMPUTER | level << LEVEL_SHIFT | kind << KIND_SHIFT);
}
static void make_players(void)
{
  uint16_t player = 0;
  for (; player < MAX_PLAYERS && g_new_game_players[player] != PLAYED_BY_NOBODY; player++) {
    const uint8_t choice = g_new_game_players[player];
    switch (played_by(choice)) {
      case PLAYED_BY_STANDARD_RACE: make_standard_player(player, choice >> CHOICE_SHIFT); break;
      case PLAYED_BY_OWN_RACE: copy_race(player, ds_far(own_race(choice >> CHOICE_SHIFT))); break;
      case PLAYED_BY_COMPUTER: make_computer_player(player, choice); break;
      default: break;
    }
  }
  g_player_count = player;
}
/* Close the open game and make the new one. */
static void start_new_game(void)
{
  enum { EXTENSION = 3 };
  save_header();
  BP_LOCAL(struct GameHeader, WIZARD_HEADER_AT).turn = 0;
  CALL(close_game);
  restore_header();
  copy_text(DS_GAME_FILE_NAME, bp_far(WIZARD_NAME_AT));
  NEAR_AT(uint8_t, DS_GAME_FILE_NAME + strlen(LINN(DS_GAME_FILE_NAME)) - EXTENSION) = 0;
  make_players();
  check_races();
  make_names_different(true);
  make_emblems_different(true);
  if (g_title_window_done == 0) {
    g_title_window_done = 1;
    DestroyWindow(g_start_window);
    g_start_window = 0;
    ShowWindow(g_main_window, SW_SHOW);
  }
  CALL(create_game, 0);
  if (g_current_player == NO_PLAYER) CALL(run_host_mode);
}

/* new_game_wizard: ask for the settings of a new game and make it, or show the settings of the open one.
 * Tag: 15:0x6ab2 FUN_1070_6ab2, FAR CDECL (parent window, 1 = only show); no result.
 * The own races, their file names and the places of the buttons are in the frame of this function; DGROUP points to them. */
DECOMP(15, 0x6ab2, new_game_wizard, FAR_CDECL)
void new_game_wizard(uint16_t window, uint16_t view_only)
{
  enum { SIMPLE_DIALOG = 209, ADVANCED_BUTTON = 211, TUTORIAL_BUTTON = 212, START_BUTTON = 1072 };
  FRAME_ENTER_REGS(WIZARD_FRAME, 2);
  g_race_wizard_layout = bp_near(WIZARD_LAYOUT_AT);
  g_race_wizard_page = NO_PLAYER;
  g_race_wizard_view_only = view_only;
  const uint8_t was_open = g_program_flags_a & FLAG_A_NEW_GAME_WIZARD;
  g_program_flags_a |= FLAG_A_NEW_GAME_WIZARD;
  g_own_race_at = bp_near(WIZARD_RACES_AT);
  g_own_race_files_at = bp_near(WIZARD_FILES_AT);
  g_own_race_count = 0;
  memset(g_new_game_players, 0, MAX_PLAYERS);
  uint16_t button = ADVANCED_BUTTON, difficulty = 0;
  if (view_only != 0) {
    list_known_players();
  } else {
    save_header();
    set_default_players();
    button = run_dialog(window, SIMPLE_DIALOG, FN_SIMPLENEWGAMEDLG);
    set_default_conditions();
    if (button == START_BUTTON || button == ADVANCED_BUTTON) difficulty = use_simple_settings();
  }
  if (button == TUTORIAL_BUTTON) {
    restore_header();
    CALL(start_tutorial, 0);
  } else if (button != IDCANCEL && (button == START_BUTTON ? ask_name() : run_wizard_pages(window, difficulty))) {
    start_new_game();
  } else if (g_race_wizard_view_only == 0) {
    restore_header();
  }
  g_program_flags_a = (uint8_t)((g_program_flags_a & ~FLAG_A_NEW_GAME_WIZARD) | was_open);
  FRAME_LEAVE();
}
