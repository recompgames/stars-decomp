/* What the files of code segment 4 share: app/main_window.c, app/host_mode.c. Included by these files only. */
#ifndef STARS_APP_MAIN_WINDOW_SHARED_H
#define STARS_APP_MAIN_WINDOW_SHARED_H

#include <string.h>
#include "src/pane.h"
#include "src/report.h"


/* Strings and tables in DGROUP. */
enum {
  DS_GAME_NAME = 144, DS_CLASS_FRAME = 406, DS_CLASS_SCANNER = 418, DS_CLASS_MINES = 428, DS_CLASS_PLANET = 438, DS_CLASS_MESSAGES = 450, DS_CLASS_POPUP = 464,
  DS_CLASS_BROWSER = 476, DS_CLASS_TITLE = 490, DS_CLASS_REPORT = 502, DS_CLASS_TOOLBAR = 514, DS_CLASS_TOOLTIP = 522, DS_INITIAL_DIRECTORY = 530,
  DS_MENU = 804, DS_TURN_SUFFIX = 814 /* ".m%d" */, DS_PLAYER_CAPTION = 819, DS_HOST_CAPTION = 844, DS_FIRST_TITLE = 872, DS_FIRST_TURN = 879 /* "m1" */,
  DS_LEGEND_FORT = 890 /* "|" */, DS_LEGEND_STARBASE = 892 /* "+" */, DS_LEGEND_PLAYER = 894 /* "2" */, DS_FORT = 896 /* "|" */, DS_STARBASE = 898 /* "+" */,
  DS_FORCE_CAPTION = 900, DS_FIRST_ORDERS = 907 /* ".x1" */, DS_WAITING = 911, DS_CLOSED_TITLE = 934, DS_HST_BEFORE = 941 /* "hst" */, DS_HST_AFTER = 945,
  DS_HOST_TITLE = 949, DS_ONLY_STATE = 956 /* " %s" */, DS_HOST_PLACE = 962, DS_HOST_FORCE_CAPTION = 966, DS_PLURAL = 973 /* "s" */, DS_LONG_HEX = 975, DS_FILE_AND_PLAYER = 979 /* "%s,%d" */, DS_REGISTERED_COMPUTER_ID = 21378,
  DS_BUTTON = 998, DS_BIG_TITLE = 1005, DS_RIGHTS = 1012,
  DS_SELECTION = 19316, DS_SELECTED_ID = 19320, DS_SELECTED_FLEET_ID = 19334,
  DS_GOTO_PLACE = 19312
};
enum { NO_FILE_ERROR = 0xffff, CANNOT_OPEN_TURN = 27, NEW_TURN_IS_THERE = 694, ALREADY_HOSTED = 98, FORCE_TURNS = 1312 };
enum { HELP_HOST_MODE = 1088, SM_CXSCREEN = 0, SM_CYSCREEN = 1 };
enum { ORDERS_FILE = 1, HOST_FILE = 2, TURN_FILE = 3, MARK_IN_USE = 1, MARK_TURNED_IN = 2, MARK_COMPUTER = 8, OPEN_READ = 32 }; /* open_player_file, change_file_mark */
static inline bool has_startup_option(uint16_t option) { return (STARTUP_OPTIONS & option) != 0; }
static inline uint8_t with_bits(uint8_t flags, uint8_t bits, bool on) { return (uint8_t)(on ? flags | bits : flags & ~bits); }
static inline bool is_down(uint16_t key) { return (int16_t)GetAsyncKeyState(key) < 0; }
static inline void copy_text(uint16_t to, uint16_t from) { strcpy(LINN(to), LINN(from)); }
static inline void add_text(uint16_t to, uint16_t from) { strcat(LINN(to), LINN(from)); }

/* _wsprintf with the arguments as words in the order of memory. The second one takes a text of the game as the format and writes to the text
 * buffer; the original pushes the arguments before it looks the text up. */
static inline void push_words(uint16_t count, const uint16_t *words) {
  while (count != 0) push16(words[--count]);
}
static inline uint16_t print_words(uint32_t out, uint32_t format, uint16_t count, const uint16_t *words) {
  push_words(count, words);
  uint16_t length = (uint16_t)_wsprintf(out, format, MK_FP(rt_ss, rt_sp));
  drop_words(count);
  return length;
}
static inline uint16_t print_text_words(uint16_t number, uint16_t count, const uint16_t *words) {
  push_words(count, words);
  uint16_t format = game_text(number);
  uint16_t length = (uint16_t)_wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(format), MK_FP(rt_ss, rt_sp));
  drop_words(count);
  return length;
}
#define WORDS(...) (uint16_t)(sizeof((const uint16_t[]){__VA_ARGS__}) / sizeof(uint16_t)), (const uint16_t[]){__VA_ARGS__}
#define PRINT(out, format, ...) print_words((out), (format), WORDS(__VA_ARGS__))
#define PRINT_TEXT(number, ...) print_text_words((number), WORDS(__VA_ARGS__))

/* Run a dialog of the game over a window. */
static inline uint16_t run_dialog(uint32_t procedure, uint16_t template, uint16_t parent) {
  uint32_t instance = MakeProcInstance(procedure, g_app_instance);
  uint16_t answer = (uint16_t)DialogBox(g_app_instance, template, parent, instance);
  FreeProcInstance(instance);
  return answer;
}
static inline void repaint(uint16_t window) { InvalidateRect(window, 0, true); }

/* Read the turn file of a player, in place of the game that is open. Its extension is made in the frame at BP + extension_at. */
static inline bool open_turn_of(uint16_t player, int16_t extension_at) {
  print_int(bp_far(extension_at), g_fmt_player_number, (uint16_t)(player + 1));
  CALL(close_game);
  return CALL16(load_game, DS_GAME_FILE_NAME, bp_near(extension_at)) != 0;
}
static inline void say_turn_cannot_be_opened(void) { CALL(show_message, CANNOT_OPEN_TURN, MB_ICONHAND); }

/* The title window, which covers the screen. */
static inline void open_title_window(uint16_t title) {
  int16_t width = (int16_t)GetSystemMetrics(SM_CXSCREEN);
  int16_t height = (int16_t)GetSystemMetrics(SM_CYSCREEN);
  g_start_window = CreateWindow(ds_far(DS_CLASS_TITLE), ds_far(title), WS_POPUP | WS_VISIBLE, 0, 0, width, height, g_main_window, 0, g_app_instance, 0);
  g_title_window_done = 0;
}

/* Let the computer players play, then generate the turn. */
static inline void make_turn(void) {
  CALL(run_computer_player_turns);
  CALL(generate_turn);
}

/* Make the game an icon and look every ten seconds whether there is something to do; the first look is at once. */
static inline void start_waiting(uint16_t what_for) {
  enum { TEN_SECONDS = 10000 };
  ShowWindow(g_main_window, SW_SHOWMINIMIZED);
  g_timer_id = SetTimer(0, what_for, TEN_SECONDS, g_timer_proc);
  g_timer_state = what_for;
  const uint16_t words[] = {0, 0, g_timer_id, 0, 0};
  rt_call_far((uint32_t)FN_host_timer_proc, FAR_PASCAL, words, sizeof words / sizeof words[0]);
}

enum { NOT_A_RACE = 0, IS_RACE = 1, RACE_IS_REFUSED = 0xffff }; /* the results of read_race_file */
/* The places in the frame of frame_on_command that callees see. */
enum { EXTENSION_AT = -56, TIMER_INFO_AT = -22, NOW_AT = -8, MAP_RECT_AT = -80, RECENT_PATH_AT = -336 };
/* The question whether to make several turns in a row. */
static inline bool may_force_turns(uint16_t caption) {
  PRINT_TEXT(FORCE_TURNS, g_turns_to_generate);
  return MessageBox(GetFocus(), ds_far(DS_TEXT_BUFFER), ds_far(caption), MB_TASKMODAL | MB_ICONEXCLAMATION | MB_YESNO) == IDYES;
}

#endif /* STARS_APP_MAIN_WINDOW_SHARED_H */
