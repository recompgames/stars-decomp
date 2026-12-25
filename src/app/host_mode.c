/* Decompiled code segment 4, part of it: host mode and hotseat: turn states, making turns, host dialogs. The rest of the segment: app/main_window.c.
 * Oracle: the original machine code, diffed by tests/scenarios/app/test_main_window.c. */
#include <string.h>
#include "src/pane.h"
#include "src/report.h"
#include "src/app/main_window_shared.h"
static void enable_control(uint16_t window, uint16_t id, bool on) { EnableWindow(GetDlgItem(window, (int16_t)id), on); }
/* The background of a window or dialog in the colour of the buttons. */
static void paint_background(uint16_t window, uint16_t dc, int16_t client_at) {
  GetClientRect(window, bp_far(client_at));
  FillRect(dc, bp_far(client_at), g_brush_btnface);
}
static void show_progress_if_wanted(void) {
  if ((g_program_flags_d & FLAG_D_SHOW_PROGRESS) != 0) CALL(open_progress_window);
}
/* Nobody may see a game twice as its host: mark the host's file, unless it is write protected. */
static void mark_host_file(bool in_use) {
  if ((g_program_flags_c & FLAG_C_WRITE_PROTECTED) == 0) CALL(change_file_mark, HOST_FILE, PLAYER_INDEX_HOST, MARK_IN_USE, in_use);
}

/* host_options_paint_nop: paint the dialog of the host options, which has nothing to paint.
 * Tag: 4:0x4db8 FUN_1018_4db8, FAR CDECL (window, dc, a word that is always -1); no result. The original is a single RETF. */
DECOMP(4, 0x4db8, host_options_paint_nop, FAR_CDECL)
void host_options_paint_nop(void)
{
}

static bool is_computer(uint16_t player) { return (player_row(player)->status_flags & PLAYER_STATUS_COMPUTER) != 0; }

/* The state of the turn file of a person, for which check_orders_file has given an error or none. */
static int16_t turn_state(uint16_t player, uint16_t error) {
  enum { IS_OUT_OF_DATE = 28, IS_FROM_OTHER_GAME = 29 };
  if (error == IS_OUT_OF_DATE) return TURN_WRONG_YEAR;
  if (error == IS_FROM_OTHER_GAME) return TURN_WRONG_GAME;
  if (error != 0) return TURN_CORRUPTED;
  if ((player_row(player)->turn_flags & PLAYER_TURN_OUT) != 0) return TURN_DEAD;
  return (g_program_flags_c & FLAG_C_NOT_TURNED_IN) != 0 ? TURN_PARTLY_DONE : TURN_MISSING;
}

/* refresh_turn_states: look at the orders files to see which players have turned in, and note the time when something changed.
 * Tag: 4:0x4580 FUN_1018_4580, FAR CDECL (); AX = the number of players whose turn is still out. */
DECOMP(4, 0x4580, refresh_turn_states, FAR_CDECL)
uint16_t refresh_turn_states(void)
{
  enum { FRAME = 10, ERROR_AT = -10 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t missing = 0, computers = 0;
  g_computer_turns_running = 1;
  g_program_flags_a |= FLAG_A_MAKING_TURNS;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    int16_t old = g_turn_states[player];
    BP_LOCAL(uint16_ua, ERROR_AT) = 0;
    if (!is_computer(player) && CALL16(check_orders_file, player, bp_near(ERROR_AT)) == 0) {
      g_turn_states[player] = turn_state(player, BP_LOCAL(uint16_ua, ERROR_AT));
      if (g_turn_states[player] == TURN_MISSING || g_turn_states[player] == TURN_PARTLY_DONE) missing++;
    } else {
      if (is_computer(player)) computers++;
      g_turn_states[player] = TURN_IN;
    }
    if (g_tick_stamp == 0 || old != g_turn_states[player]) g_tick_stamp = GetTickCount();
  }
  g_program_flags_a &= (uint8_t)~FLAG_A_MAKING_TURNS;
  g_program_flags_c = with_bits(g_program_flags_c, FLAG_C_NO_PEOPLE, computers == g_player_count);
  g_computer_turns_running = 0;
  FRAME_LEAVE();
  return missing;
}

/* refresh_turn_states_as_host: the same while no player is the current one.
 * Tag: 4:0x451c FUN_1018_451c, FAR CDECL (); AX = the number of players whose turn is still out. */
DECOMP(4, 0x451c, refresh_turn_states_as_host, FAR_CDECL)
uint16_t refresh_turn_states_as_host(void)
{
  enum { FRAME = 4, FLAGS = FLAG_A_HOSTING | FLAG_A_MAKING_TURNS };
  FRAME_ENTER_REGS(FRAME, 2);
  uint8_t old_flags = g_program_flags_a & FLAGS;
  uint16_t player = g_current_player;
  g_current_player = NO_PLAYER;
  g_program_flags_a = (uint8_t)((g_program_flags_a & ~FLAGS) | FLAG_A_HOSTING);
  uint16_t missing = CALL16(refresh_turn_states);
  g_program_flags_a = (uint8_t)((g_program_flags_a & ~FLAGS) | old_flags);
  g_current_player = player;
  FRAME_LEAVE();
  return missing;
}

/* ---- playing and opening games ---- */

/* run_computer_player_turns: let the computer players play their turn, once a turn.
 * Tag: 4:0x39f8 FUN_1018_39f8, FAR CDECL (); no result. A computer player whose orders file is there already does not play again. */
DECOMP(4, 0x39f8, run_computer_player_turns, FAR_CDECL)
void run_computer_player_turns(void)
{
  enum { FRAME = 44, FULL_PROGRESS = 340 };
  FRAME_ENTER_REGS(FRAME, 2);
  if ((g_program_flags_b & FLAG_B_COMPUTERS_DONE) != 0) {
    FRAME_LEAVE();
    return;
  }
  bool turned_in = (g_program_flags_a & FLAG_A_TURN_IN) != 0, hosting = (g_program_flags_a & FLAG_A_HOSTING) != 0, played = false;
  if (!hosting) {
    CALL(close_game);
    CALL(load_game, DS_GAME_FILE_NAME, DS_HST_BEFORE);
  }
  /* Playing loads another game, so the kinds of the players are noted first. */
  uint16_t kinds[MAX_PLAYERS];
  for (int16_t i = 0; i < (int16_t)g_player_count; i++) kinds[i] = (uint16_t)(player_row((uint16_t)i)->record_flags | player_row((uint16_t)i)->status_flags << 8);
  g_program_flags_a |= FLAG_A_TURN_IN;
  uint16_t was_running = g_computer_turns_running;
  g_computer_turns_running = 1;
  for (int16_t i = 0; i < (int16_t)g_player_count; i++) {
    int16_t progress = MulDiv(FULL_PROGRESS, (int16_t)(i + 1), (int16_t)g_player_count);
    CALL(set_progress, (uint16_t)progress);
    if ((kinds[i] >> 8 & PLAYER_STATUS_COMPUTER) == 0) continue;
    played = true;
    g_program_flags_a |= FLAG_A_HOSTING | FLAG_A_MAKING_TURNS;
    bool has_orders = CALL16(open_player_file, ORDERS_FILE, (uint16_t)i, OPEN_READ) != 0;
    g_program_flags_a = with_bits(g_program_flags_a & (uint8_t)~FLAG_A_MAKING_TURNS, FLAG_A_HOSTING, hosting);
    if (has_orders) CALL(close_read_file);
    else CALL(ai_player_turn, (uint16_t)i, kinds[i]);
  }
  g_program_flags_a = with_bits(g_program_flags_a, FLAG_A_TURN_IN, turned_in);
  if (played) {
    CALL(close_game);
    CALL(load_game, DS_GAME_FILE_NAME, DS_HST_AFTER);
  }
  g_computer_turns_running = was_running;
  g_program_flags_b |= FLAG_B_COMPUTERS_DONE;
  FRAME_LEAVE();
}

/* Whether the block that was read is the header of a file of this version of the game. */
static bool is_good_header(void) {
  enum { MAJOR_SHIFT = 12, MAJOR = 2, MINOR_MASK = 4064, OLDEST = 1568, TOO_NEW = 2624 };
  uint16_t version = NEAR_AT(struct FileHeader, DS_BLOCK_DATA).version;
  return BLOCK_TYPE(g_block_header_word) == BLK_FILE_HEADER && version >> MAJOR_SHIFT == MAJOR && (version & MINOR_MASK) >= OLDEST &&
         (version & MINOR_MASK) < TOO_NEW;
}
/* Ask for the password of a race. */
static bool may_use_race(uint32_t password) {
  uint32_t of_player = g_player_password;
  g_player_password = password;
  bool may = CALL16(ask_password) != 0;
  g_player_password = of_player;
  return may;
}

/* read_race_file: read a race file, when the file is one, to where the race wizard and the new game take the race from.
 * Tag: 4:0x3ecc FUN_1018_3ecc, FAR CDECL (name: near pointer, 1 = ask for the password of the race); AX = 1, 0 when it is no race file or a damaged
 * one, -1 when its version is wrong or the password. The reason is shown unless a caller shows no errors (g_computer_turns_running).
 * An error in reading comes back at the catch point. */
DECOMP(4, 0x3ecc, read_race_file, FAR_CDECL)
uint16_t read_race_file(uint16_t name, uint16_t ask)
{
  enum { FRAME = 222, RACE_AT = -222, CATCH_AT = -30, RACE_FILE = 5, IS_CORRUPT = 3, OTHER_VERSION = 13, NO_MESSAGE = 0xffff };
  FRAME_ENTER_REGS(FRAME, 2);
  volatile uint16_t message = NO_MESSAGE, result = NOT_A_RACE;
  uint16_t was_running = g_computer_turns_running, old_catch = g_catch_buffer;
  g_computer_turns_running = 1;
  g_catch_buffer = bp_near(CATCH_AT);
  if (!CATCH_ERRORS(bp_near(CATCH_AT))) {
    CALL(open_file_to_read, name, OPEN_READ);
    CALL(read_block);
    if (!is_good_header()) {
      message = OTHER_VERSION;
      result = RACE_IS_REFUSED;
    } else {
      const struct FileHeader *header = &NEAR_AT(struct FileHeader, DS_BLOCK_DATA);
      g_file_version = header->version;
      bool is_race = (header->flags & 0xff) == RACE_FILE;
      if (is_race) {
        CALL(read_block);
        is_race = BLOCK_TYPE(g_block_header_word) == BLK_PLAYER;
      }
      if (is_race) {
        message = IS_CORRUPT;
        CALL(read_player, bp_near(RACE_AT), DS_BLOCK_DATA);
        CALL(read_block);
        if (BLOCK_TYPE(g_block_header_word) == BLK_END) {
          uint32_t password = BP_LOCAL(struct Player, RACE_AT).password;
          if (ask == 0 || may_use_race(password)) {
            if (password != 0) strcpy(LINN(DS_RACE_PASSWORD), (const void *)g_password_text_given);
            else NEAR_AT(uint8_t, DS_RACE_PASSWORD) = 0;
            NEAR_AT(struct Player, DS_CHOSEN_RACE) = BP_LOCAL(struct Player, RACE_AT);
            copy_text(DS_RACE_FILE_NAME, name);
            result = IS_RACE;
          } else {
            result = RACE_IS_REFUSED;
          }
        }
      }
    }
  }
  CALL(close_read_file);
  g_computer_turns_running = was_running;
  g_catch_buffer = old_catch;
  if (result != IS_RACE && was_running == 0 && message != NO_MESSAGE) {
    copy_text(DS_TEXT_BUFFER, name);
    CALL(show_message, message, MB_ICONHAND);
  }
  uint16_t answer = result;
  FRAME_LEAVE();
  return answer;
}

/* The timer waits for the next turn: when it is there, load it and call the player. */
static bool take_new_turn(uint16_t hwnd, int16_t extension_at) {
  enum { NEW_TURN_CAPTION = 777, ONE_SECOND = 1000 };
  if (CALL16(has_newer_turn, g_current_player) == 0) return false;
  uint16_t player = g_current_player;
  KillTimer(hwnd, g_timer_id);
  if (!open_turn_of(player, extension_at)) {
    say_turn_cannot_be_opened();
    return false;
  }
  g_current_player = player;
  CALL(update_caption_and_panels);
  g_timer_id = SetTimer(0, TIMER_TURN_IS_THERE, ONE_SECOND, g_timer_proc);
  g_timer_state = TIMER_TURN_IS_THERE;
  FlashWindow(g_main_window, true);
  push16(g_main_window); /* the first argument of SetWindowText is on the stack already */
  uint16_t caption = game_text(NEW_TURN_CAPTION);
  drop_words(1);
  SetWindowText(g_main_window, ds_far(caption));
  MessageBeep(MB_ICONEXCLAMATION);
  return true;
}
/* The timer of the host: how many players are still out goes to the caption. False when there are no people in the game any more. */
static bool show_players_out(uint16_t hwnd, uint16_t *out) {
  enum { ONLY_COMPUTERS = 696, PLAYERS_OUT = 778, PLAYERS_OUT_END = 779, ID_AUTO_GENERATE = 1032 };
  *out = CALL16(refresh_turn_states);
  if ((g_program_flags_c & FLAG_C_NO_PEOPLE) != 0) {
    CALL(show_message, ONLY_COMPUTERS, MB_ICONHAND);
    enable_control(hwnd, ID_AUTO_GENERATE, false);
    return false;
  }
  PRINT_TEXT(PLAYERS_OUT, *out);
  if (*out != 1) add_text(DS_TEXT_BUFFER, DS_PLURAL);
  add_text(DS_TEXT_BUFFER, game_text(PLAYERS_OUT_END));
  SetWindowText(g_main_window, ds_far(DS_TEXT_BUFFER));
  return true;
}
/* The window in front of the main window may be a message box of it. */
static void repaint_window_in_front(void) {
  uint16_t window = GetWindow(g_main_window, GW_HWNDPREV);
  if (GetWindow(window, GW_OWNER) == g_main_window) repaint(window);
}

/* host_timer_proc: look again while the game is an icon: for the next turn of the player, or, as the host, whether everybody has turned in; then the
 * turn is generated.
 * Tag: 4:0x4dba FUN_1018_4dba, FAR PASCAL (window, message, timer, time: dword; only the window is used); no result. */
DECOMP(4, 0x4dba, host_timer_proc, FAR_PASCAL)
void host_timer_proc(uint16_t hwnd, uint16_t msg, uint16_t id, uint32_t time)
{
  enum { FRAME = 10, EXTENSION_AT = -10 };
  FRAME_ENTER_REGS(FRAME, 2);
  (void)msg;
  (void)id;
  (void)time;
  if (g_host_timer_busy != 0) {
    FRAME_LEAVE();
    return;
  }
  g_host_timer_busy = 1;
  uint16_t was_running = g_computer_turns_running, out;
  if (g_timer_state == TIMER_WAIT_FOR_TURN) {
    if (take_new_turn(hwnd, EXTENSION_AT)) repaint_window_in_front();
  } else if (g_timer_state == TIMER_TURN_IS_THERE) {
    FlashWindow(g_main_window, true);
  } else {
    while (show_players_out(hwnd, &out)) {
      repaint_window_in_front();
      if (out != 0) break;
      show_progress_if_wanted();
      make_turn();
      CALL(close_progress_window);
      if (has_startup_option(STARTUP_GENERATE)) {
        PostQuitMessage((int16_t)g_quit_exit_code);
        break;
      }
      CALL(run_computer_player_turns);
    }
  }
  g_host_timer_busy = 0;
  g_computer_turns_running = was_running;
  FRAME_LEAVE();
}

/* One more of the turns that the host asked for, unless a key is held down. */
static bool makes_another_turn(void) {
  if (g_turns_to_generate == 0) return false;
  g_turns_to_generate--;
  return !is_down(VK_SHIFT) && !is_down(VK_CONTROL);
}

/* run_host_mode: show the host mode dialog, again after each turn, until the host closes it or lets the game wait for the players.
 * Tag: 4:0x4090 FUN_1018_4090, FAR CDECL (); no result. */
DECOMP(4, 0x4090, run_host_mode, FAR_CDECL)
void run_host_mode(void)
{
  enum { FRAME = 12, CLOSE = 0, AUTO_GENERATE = 0xffff };
  FRAME_ENTER_REGS(FRAME, 1);
  if ((g_program_flags_a & FLAG_A_HOSTING) == 0) {
    mark_host_file(true);
    g_program_flags_a |= FLAG_A_HOSTING;
  }
  ShowWindow(g_main_window, SW_HIDE);
  uint16_t choice = AUTO_GENERATE;
  if (has_startup_option(STARTUP_WAIT)) STARTUP_OPTIONS &= (uint16_t)~STARTUP_WAIT;
  else choice = run_dialog((uint32_t)FN_HOSTMODEDIALOG, IDD_HOST_MODE, g_main_window);
  while (choice != AUTO_GENERATE && choice != CLOSE) {
    do {
      show_progress_if_wanted();
      make_turn();
    } while (makes_another_turn());
    g_turns_to_generate = 0;
    CALL(close_progress_window);
    choice = run_dialog((uint32_t)FN_HOSTMODEDIALOG, IDD_HOST_MODE, g_main_window);
  }
  if (choice == AUTO_GENERATE) {
    start_waiting(TIMER_HOST);
  } else {
    mark_host_file(false);
    g_program_flags_a &= (uint8_t)~FLAG_A_HOSTING;
    CALL(close_game);
    if (!has_startup_option(STARTUP_GENERATE)) open_title_window(DS_HOST_TITLE);
  }
  FRAME_LEAVE();
}

/* ---- the dialogs of the host ---- */

/* Dialogs of the game paint themselves in the colour of the buttons; this answers WM_CTLCOLOR. */
static uint16_t color_control(uint16_t dc) {
  SetBkColor(dc, g_color_btnface);
  return g_brush_btnface;
}
static void show_host_help(uint16_t hwnd) { WinHelp(hwnd, ds_far(g_help_file_name), HELP_CONTEXT, HELP_HOST_MODE); }

/* HOSTOPTIONSDIALOG: the options for generating turns automatically.
 * Tag: 4:0x4cec HOSTOPTIONSDIALOG, FAR PASCAL (window, message, wParam, lParam); AX = 1 when the message was used, or the brush of the controls. */
DECOMP(4, 0x4cec, HOSTOPTIONSDIALOG, FAR_PASCAL)
uint16_t HOSTOPTIONSDIALOG(uint16_t hwnd, uint16_t msg, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 40, PAINT_AT = -40, CLIENT_AT = -8 };
  FRAME_ENTER_REGS(FRAME, 1);
  (void)lParam;
  uint16_t answer = 1;
  if (msg == WM_PAINT) {
    push16(0xffff); /* the last argument of host_options_paint_nop is on the stack already */
    uint16_t dc = BeginPaint(hwnd, bp_far(PAINT_AT));
    drop_words(1);
    CALL(host_options_paint_nop, hwnd, dc, 0xffff);
    EndPaint(hwnd, bp_far(PAINT_AT));
  } else if (msg == WM_ERASEBKGND || msg == WM_INITDIALOG) {
    paint_background(hwnd, wParam, CLIENT_AT);
  } else if (msg == WM_CTLCOLOR) {
    answer = color_control(wParam);
  } else if (msg == WM_COMMAND && (wParam == IDOK || wParam == IDCANCEL)) {
    EndDialog(hwnd, wParam == IDOK);
  } else if (msg == WM_COMMAND && wParam == ID_HELP) {
    show_host_help(hwnd);
  } else {
    answer = 0;
  }
  FRAME_LEAVE();
  return answer;
}

/* The list of the players: a button with a diamond for each, then "#1:" and the state. */
enum { LIST_LEFT = 6, LIST_TOP = 48, LIST_GAP = 4 };
static uint16_t list_row_height(void) { return (uint16_t)(g_text_line_height + LIST_GAP); }

static void print_time_since_last_turn(void) {
  enum { SECONDS_AGO = 740, MINUTES_AGO, HOURS_AGO, DAYS_AGO };
  enum { TICKS_IN_SECOND = 1000, SECONDS_IN_MINUTE = 60, MINUTES_IN_HOUR = 60, HOURS_IN_DAY = 24 };
  uint32_t elapsed = (GetTickCount() - g_tick_stamp) / TICKS_IN_SECOND;
  uint32_t all_minutes = elapsed / SECONDS_IN_MINUTE;
  uint16_t seconds = (uint16_t)(elapsed % SECONDS_IN_MINUTE), minutes = (uint16_t)(all_minutes % MINUTES_IN_HOUR);
  uint16_t hours = (uint16_t)(all_minutes / MINUTES_IN_HOUR);
  if (all_minutes == 0) PRINT_TEXT(SECONDS_AGO, seconds);
  else if (hours == 0) PRINT_TEXT(MINUTES_AGO, minutes, seconds);
  else if (hours < HOURS_IN_DAY) PRINT_TEXT(HOURS_AGO, hours, minutes, seconds);
  else PRINT_TEXT(DAYS_AGO, (uint16_t)(hours / HOURS_IN_DAY), (uint16_t)(hours % HOURS_IN_DAY), minutes, seconds);
}
/* "The Humans are turned in.", or only the state when the names are hidden. The state is in the frame at BP + state_at. */
static uint16_t print_player_state(uint16_t player, int16_t state_at) {
  enum { PLAYER_IS = 748 };
  if ((g_report_flags & REPORT_HIDE_NAMES) != 0) return PRINT(ds_far(DS_TEXT_BUFFER), ds_far(DS_ONLY_STATE), ARG32(bp_far(state_at)));
  push32(bp_far(state_at));
  uint16_t name = CALL16(format_player_name, player, 1, 1, 1, 0, 0);
  push32(ds_far(name));
  uint16_t format = game_text(PLAYER_IS);
  uint16_t length = (uint16_t)_wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(format), MK_FP(rt_ss, rt_sp));
  drop_words(4);
  return length;
}

/* paint_host_player_list: write the players with the states of their turns, the year, and how long ago something changed.
 * Tag: 4:0x41f8 FUN_1018_41f8, FAR CDECL (dialog, dc or 0 = get one); no result. */
DECOMP(4, 0x41f8, paint_host_player_list, FAR_CDECL)
void paint_host_player_list(uint16_t hwnd, uint16_t hdc)
{
  enum { FRAME = 56, STATE_AT = -56, BUTTON_AT = -26 };
  enum { NUMBER = 736, WIDEST_NUMBER = 737, WIDEST_LENGTH = 4, NEXT_YEAR = 2401, ID_YEAR = 2016, ID_TIME = 2017 };
  enum { DARK_RED = 127, DARK_GREEN = 32512, SPACE = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t dc = hdc != 0 ? hdc : GetDC(hwnd);
  int16_t old_mode = (int16_t)SetBkMode(dc, OPAQUE);
  uint32_t old_color = SetBkColor(dc, g_color_btnface);
  SelectObject(dc, g_font_arial_bold_8pt);
  push16(dc); /* the first argument of GetTextExtent is on the stack already */
  uint16_t widest = game_text(WIDEST_NUMBER);
  drop_words(1);
  uint16_t number_right = (uint16_t)((uint16_t)GetTextExtent(dc, ds_far(widest), WIDEST_LENGTH) + g_text_line_height + SPACE);
  uint16_t y = LIST_TOP;
  SetRect(bp_far(BUTTON_AT), LIST_LEFT, LIST_TOP, (int16_t)(g_text_line_height + LIST_LEFT + 1), (int16_t)(g_text_line_height + LIST_TOP + 1));
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    CALL(draw_diamond_marker, dc, bp_near(BUTTON_AT), g_brush_blue);
    uint16_t length = PRINT_TEXT(NUMBER, (uint16_t)(player + 1), 0);
    CALL(draw_text_right, dc, number_right, y, DS_TEXT_BUFFER, length, 0);
    SetTextColor(dc, g_turn_states[player] > 0 ? DARK_RED : DARK_GREEN);
    CALL(load_string_near, (uint16_t)(g_turn_states[player] + TURN_STATE_TEXTS), bp_near(STATE_AT));
    length = print_player_state(player, STATE_AT);
    TextOut(dc, (int16_t)(number_right + LIST_GAP), (int16_t)y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
    SetTextColor(dc, g_color_windowtext);
    OffsetRect(bp_far(BUTTON_AT), 0, (int16_t)list_row_height());
    y = (uint16_t)(y + list_row_height());
  }
  print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, (uint16_t)(g_current_turn + NEXT_YEAR));
  SetWindowText(GetDlgItem(hwnd, ID_YEAR), ds_far(DS_TEXT_BUFFER));
  print_time_since_last_turn();
  SetWindowText(GetDlgItem(hwnd, ID_TIME), ds_far(DS_TEXT_BUFFER));
  SetBkMode(dc, old_mode);
  SetBkColor(dc, old_color);
  if (hdc == 0) ReleaseDC(hwnd, dc);
  FRAME_LEAVE();
}

/* The controls of the host mode dialog, and what it answers. */
enum { ID_AUTO_OPTIONS = 1029, ID_GENERATE_NOW = 1031, ID_AUTO_GENERATE = 1032, ID_HOST_GAME_NAME, ID_HOST_FILE_NAME, ID_HOST_PASSWORD = 2015 };
enum { HOST_POINT_AT = -12, HOST_CLIENT_AT = -20, HOST_MESSAGE_AT = -38, HOST_PAINT_AT = -52 };

/* Turns can be generated automatically unless one of the flags forbids it. The two words are set when the program starts. */
static void enable_auto_generate(uint16_t hwnd, uint8_t forbidden_by) {
  enable_control(hwnd, ID_AUTO_GENERATE, (g_program_flags_c & forbidden_by) == 0 && (g_host_pending_a_maybe != 0 || g_host_pending_b_maybe != 0));
}
static void refresh_list(uint16_t hwnd) {
  CALL(refresh_turn_states);
  CALL(paint_host_player_list, hwnd, 0);
}

/* The player whose button is under the mouse, or NO_PLAYER. The point is left in the frame. */
static uint16_t player_under_mouse(uint16_t hwnd) {
  GetCursorPos(bp_far(HOST_POINT_AT));
  ScreenToClient(hwnd, bp_far(HOST_POINT_AT));
  int16_t x = BP_LOCAL(int16_ua, HOST_POINT_AT), y = BP_LOCAL(int16_ua, HOST_POINT_AT + 2);
  if (x < LIST_LEFT || x >= (int16_t)(g_text_line_height + LIST_LEFT + 1) || y < LIST_TOP) return NO_PLAYER;
  int16_t row_height = (int16_t)list_row_height(), below_top = (int16_t)(y - LIST_TOP);
  int16_t player = idiv16(below_top, row_height);
  if (player >= (int16_t)g_player_count || imod16(below_top, row_height) >= (int16_t)(g_text_line_height + 1)) return NO_PLAYER;
  return (uint16_t)player;
}

/* Who plays for a player: the texts are PLAYED_BY_TEXTS + n. */
enum { PLAYED_BY_HUMAN, PLAYED_BY_COMPUTER, PLAYED_BY_NOBODY, PLAYED_BY_TEXTS = 521, KIND_NOBODY = 224 /* the kind of computer player */ };
static uint16_t played_by(uint16_t player) {
  if (!is_computer(player)) return PLAYED_BY_HUMAN;
  return (player_row(player)->status_flags & KIND_NOBODY) == KIND_NOBODY ? PLAYED_BY_NOBODY : PLAYED_BY_COMPUTER;
}
/* The choice of a pop-up menu, whose command is still in the queue; 0xffff = nothing. */
static uint16_t chosen_item(uint16_t hwnd) {
  if (PeekMessage(bp_far(HOST_MESSAGE_AT), hwnd, WM_COMMAND, WM_COMMAND, PM_NOYIELD) == 0) return 0xffff;
  uint16_t id = BP_LOCAL(MSG16, HOST_MESSAGE_AT).wParam;
  return id >= IDM_POPUP_FIRST && id <= IDM_POPUP_LAST ? (uint16_t)(id - IDM_POPUP_FIRST) : 0xffff;
}
/* Let the host say who plays for a player: a person can go on holiday and come back. A player who was made for the computer stays with it. */
static void change_player(uint16_t hwnd, uint16_t player, bool left_button) {
  uint16_t old = played_by(player), menu = CreatePopupMenu();
  g_popup_choice = 0xffff;
  for (uint16_t n = PLAYED_BY_HUMAN; n <= PLAYED_BY_NOBODY; n++) {
    load_value((uint16_t)(PLAYED_BY_TEXTS + n));
    bool is_possible = (n == PLAYED_BY_COMPUTER) == (old == PLAYED_BY_COMPUTER);
    AppendMenu(menu, (uint16_t)((n == old ? MF_CHECKED : 0) | (is_possible ? 0 : MF_GRAYED | MF_DISABLED)), (uint16_t)(IDM_POPUP_FIRST + n),
               ds_far(DS_TEXT_BUFFER));
  }
  ClientToScreen(hwnd, bp_far(HOST_POINT_AT));
  TrackPopupMenu(menu, (left_button ? 0 : TPM_RIGHTBUTTON) | TPM_CENTERALIGN, BP_LOCAL(int16_ua, HOST_POINT_AT), BP_LOCAL(int16_ua, HOST_POINT_AT + 2), 0, hwnd, 0);
  DestroyMenu(menu);
  uint16_t chosen = chosen_item(hwnd);
  if (chosen == 0xffff || chosen == old) return;
  struct Player *row = player_row(player);
  row->status_flags = with_bits(row->status_flags, PLAYER_STATUS_COMPUTER, (int16_t)chosen > 0);
  if (chosen == PLAYED_BY_NOBODY) row->status_flags |= KIND_NOBODY;
  row->password = ~row->password; /* nobody can open the turn */
  CALL(change_file_mark, TURN_FILE, player, MARK_COMPUTER, chosen != PLAYED_BY_HUMAN);
  CALL(change_file_mark, HOST_FILE, player, MARK_COMPUTER, chosen != PLAYED_BY_HUMAN);
  g_program_flags_b &= (uint8_t)~FLAG_B_COMPUTERS_DONE;
  g_host_timer_busy = 1;
  CALL(refresh_turn_states);
  enable_auto_generate(hwnd, FLAG_C_NO_PEOPLE);
  CALL(paint_host_player_list, hwnd, 0);
  g_host_timer_busy = 0;
}

static void start_host_dialog(uint16_t hwnd) {
  enum { TEN_SECONDS = 10000 };
  bool may_write = (g_program_flags_c & FLAG_C_WRITE_PROTECTED) == 0;
  CALL(window_place, hwnd, DS_HOST_PLACE, 1);
  SetWindowText(GetDlgItem(hwnd, ID_HOST_GAME_NAME), ds_far(DS_GAME_NAME));
  SetWindowText(GetDlgItem(hwnd, ID_HOST_FILE_NAME), ds_far(DS_GAME_FILE_NAME));
  enable_auto_generate(hwnd, FLAG_C_WRITE_PROTECTED);
  enable_control(hwnd, ID_GENERATE_NOW, may_write);
  enable_control(hwnd, ID_HOST_PASSWORD, may_write);
  g_timer_id = SetTimer(hwnd, TIMER_HOST, TEN_SECONDS, 0);
}
static void look_at_turns(uint16_t hwnd) {
  if (g_host_timer_busy != 0) return;
  g_host_timer_busy = 1;
  refresh_list(hwnd);
  g_host_timer_busy = 0;
}
/* Shift and Control ask for more turns than one. False when the host thinks better of it. */
static bool may_generate(void) {
  enum { NOT_ALL_TURNED_IN = 612, FEW = 10, MANY = 100, MOST = 1000 };
  if (is_down(VK_SHIFT)) g_turns_to_generate = is_down(VK_CONTROL) ? MOST : FEW;
  else g_turns_to_generate = is_down(VK_CONTROL) ? MANY : 0;
  if (g_turns_to_generate == 0) {
    return CALL16(refresh_turn_states) == 0 || CALL16(show_message, NOT_ALL_TURNED_IN, MB_SYSTEMMODAL | MB_ICONQUESTION | MB_YESNO) == IDYES;
  }
  if (may_force_turns(DS_HOST_FORCE_CAPTION)) return true;
  g_turns_to_generate = 0;
  return false;
}
/* End the dialog; its answer is 1 = generate, 0 = cancel, -1 = generate automatically. */
static void end_host_dialog(uint16_t hwnd, uint16_t id) {
  CALL(window_place, hwnd, DS_HOST_PLACE, 0);
  EndDialog(hwnd, id == IDCANCEL ? 0 : id == ID_AUTO_GENERATE ? -1 : 1);
  if (id == ID_AUTO_GENERATE) CALL(run_computer_player_turns);
  else if (id == IDCANCEL && (g_program_flags_e & FLAG_E_FOR_HOST) != 0) PostQuitMessage((int16_t)g_quit_exit_code);
}
static uint16_t host_command(uint16_t hwnd, uint16_t id) {
  uint16_t answer;
  switch (id) {
    case ID_GENERATE_NOW:
      if (!may_generate()) return 1;
      /* fall through */
    case IDCANCEL:
    case ID_AUTO_GENERATE: end_host_dialog(hwnd, id); return 1;
    case ID_HOST_PASSWORD:
      if (CALL16(ask_password) == 0) return 0;
      answer = run_dialog((uint32_t)FN_NEWPASSWORDDLG, IDD_CHANGE_PASSWORD, hwnd);
      SetFocus(hwnd);
      return answer;
    case ID_AUTO_OPTIONS:
      answer = run_dialog((uint32_t)FN_HOSTOPTIONSDIALOG, IDD_AUTO_GENERATE, hwnd);
      SetFocus(hwnd);
      if (answer != 0 && (g_program_flags_c & FLAG_C_WRITE_PROTECTED) == 0) enable_auto_generate(hwnd, FLAG_C_NO_PEOPLE);
      return answer;
    case ID_HELP: show_host_help(hwnd); return 1;
    default: return 0;
  }
}

/* HOSTMODEDIALOG: the dialog in which the host sees who has turned in, says who plays for a player, and has the next turn generated.
 * Tag: 4:0x467c HOSTMODEDIALOG, FAR PASCAL (window, message, wParam, lParam); AX = 1 when the message was used, the brush of the controls, or the answer of
 * a dialog that was opened. */
DECOMP(4, 0x467c, HOSTMODEDIALOG, FAR_PASCAL)
uint16_t HOSTMODEDIALOG(uint16_t hwnd, uint16_t msg, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 66 };
  FRAME_ENTER_REGS(FRAME, 2);
  (void)lParam;
  uint16_t answer = 0, dc, player;
  switch (msg) {
    case WM_DESTROY:
      KillTimer(hwnd, g_timer_id);
      g_timer_id = 0;
      break;
    case WM_PAINT:
      dc = BeginPaint(hwnd, bp_far(HOST_PAINT_AT));
      if (g_tick_stamp == 0) CALL(refresh_turn_states);
      if ((g_program_flags_c & FLAG_C_WRITE_PROTECTED) == 0) enable_auto_generate(hwnd, FLAG_C_NO_PEOPLE);
      CALL(paint_host_player_list, hwnd, dc);
      EndPaint(hwnd, bp_far(HOST_PAINT_AT));
      answer = 1;
      break;
    case WM_ERASEBKGND:
      paint_background(hwnd, wParam, HOST_CLIENT_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR: answer = color_control(wParam); break;
    case WM_SETCURSOR:
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
      player = player_under_mouse(hwnd);
      if (player == NO_PLAYER) break;
      if (msg == WM_SETCURSOR) {
        SetCursor(g_cursor_hot_spot);
        answer = 1;
      } else {
        change_player(hwnd, player, msg == WM_LBUTTONDOWN);
      }
      break;
    case WM_INITDIALOG:
      start_host_dialog(hwnd);
      look_at_turns(hwnd);
      answer = 1;
      break;
    case WM_TIMER: look_at_turns(hwnd); break;
    case WM_COMMAND: answer = host_command(hwnd, wParam); break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}
