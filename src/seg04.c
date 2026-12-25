/* Decompiled code segment 4 (NE segment 4, selector 0x0020).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg04.c.
 *
 * The main window of the game (FRAMEWNDPROC) with its menu, its panes and the dividers between them, the title window (TITLEWNDPROC), the host mode
 * dialogs, opening game files, and the ini file with the settings. */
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
  DS_BUTTON = 998, DS_BIG_TITLE = 1005, DS_RIGHTS = 1012, DS_STANDARD_RACE = 3554, DS_RACE_PASSWORD = 5172, DS_RACE_FILE_NAME = 5188,
  DS_CHOSEN_RACE = 20916, DS_BLOCK_DATA = 19890, DS_GAME_FILE_NAME = 22372, DS_SELECTION = 19316, DS_SELECTED_ID = 19320, DS_SELECTED_FLEET_ID = 19334,
  DS_GOTO_PLACE = 19312
};
enum { DIVIDER = 8 /* pixels between the panes */, DIVIDER_X = 1, DIVIDER_Y1 = 2, DIVIDER_Y2 = 4, LEFT_LEAST = 198, LEFT_MOST = 396, TOOLBAR_HEIGHT = 36 };
enum { NO_FILE_ERROR = 0xffff, CANNOT_OPEN_TURN = 27, NEW_TURN_IS_THERE = 694, ALREADY_HOSTED = 98, FORCE_TURNS = 1312 };
/* Messages that the game sends to its main window, and those that the runtime has no name for. */
enum { MSG_START = 1124, MSG_HOST_MODE = 1125, MSG_RESTART_YEAR = 1126, WM_WININICHANGE = 26, WM_QUERYNEWPALETTE = 783, WM_PALETTECHANGED = 785 };
enum { HELP_CONTEXT = 1, HELP_CONTENTS = 3, HELP_HOST_MODE = 1088, SM_CXSCREEN = 0, SM_CYSCREEN = 1 };
enum { YES_OR_NO = MB_TASKMODAL | MB_ICONQUESTION | MB_YESNO, YES_NO_OR_CANCEL = MB_TASKMODAL | MB_ICONQUESTION | MB_YESNOCANCEL };
enum { GAME_ONE_PERSON = 4, GAME_TUTORIAL = 8 }; /* g_game_flags */
enum { ORDERS_FILE = 1, HOST_FILE = 2, TURN_FILE = 3, MARK_IN_USE = 1, MARK_TURNED_IN = 2, MARK_COMPUTER = 8, OPEN_READ = 32 }; /* open_player_file, change_file_mark */
enum { ID_HELP = 118 };
enum { MENU_FILE, MENU_VIEW, MENU_REPORT = 4, MENU_HELP = 5, VIEW_ZOOM = 3, VIEW_LAYOUT = 4 };
enum { IDM_RECENT_GAME = 4300, RECENT_GAMES = 9, RECENT_NAME_SIZE = 256 };

static inline bool has_planet_table(void) { return (g_planet_table | g_planet_table_segment_maybe) != 0; }
static inline bool has_player(void) { return g_current_player != NO_PLAYER; }
static inline bool is_playing(void) { return g_game_id != 0 && has_player(); }
static inline bool is_tutorial(void) { return (g_ui_flags_b_maybe & UIB_TUTORIAL) != 0; }
static inline bool is_for_one_person(void) { return (g_game_flags & GAME_ONE_PERSON) != 0; }
static inline bool has_game_file(void) { return NEAR_AT(uint8_t, DS_GAME_FILE_NAME) != 0; }
static inline bool starts_with(uint16_t option) { return (STARTUP_OPTIONS & option) != 0; }
static inline void set_selection_to_restore(uint16_t kind) {
  STARTUP_OPTIONS = (uint16_t)((STARTUP_OPTIONS & ~STARTUP_SELECTION_MASK) | kind << STARTUP_SELECTION_SHIFT);
}
static inline uint8_t with_bits(uint8_t flags, uint8_t bits, bool on) { return (uint8_t)(on ? flags | bits : flags & ~bits); }
static inline bool is_down(uint16_t key) { return (int16_t)GetAsyncKeyState(key) < 0; }
static inline void copy_text(uint16_t to, uint16_t from) { strcpy(LINN(to), LINN(from)); }
static inline void add_text(uint16_t to, uint16_t from) { strcat(LINN(to), LINN(from)); }

/* _wsprintf with the arguments as words in the order of memory. The second one takes a text of the game as the format and writes to the text
 * buffer; the original pushes the arguments before it looks the text up. */
static void push_words(uint16_t count, const uint16_t *words) {
  while (count != 0) push16(words[--count]);
}
static uint16_t print_words(uint32_t out, uint32_t format, uint16_t count, const uint16_t *words) {
  push_words(count, words);
  uint16_t length = (uint16_t)_wsprintf(out, format, MK_FP(rt_ss, rt_sp));
  drop_words(count);
  return length;
}
static uint16_t print_text_words(uint16_t number, uint16_t count, const uint16_t *words) {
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
static uint16_t run_dialog(uint32_t procedure, uint16_t template, uint16_t parent) {
  uint32_t instance = MakeProcInstance(procedure, g_app_instance);
  uint16_t answer = (uint16_t)DialogBox(g_app_instance, template, parent, instance);
  FreeProcInstance(instance);
  return answer;
}
static void send_game_loaded(void) { SendMessage(g_main_window, WM_COMMAND, CMD_GAME_LOADED, 0); }
static void enable_control(uint16_t window, uint16_t id, bool on) { EnableWindow(GetDlgItem(window, (int16_t)id), on); }
static void repaint(uint16_t window) { InvalidateRect(window, 0, true); }
/* The background of a window or dialog in the colour of the buttons. */
static void paint_background(uint16_t window, uint16_t dc, int16_t client_at) {
  GetClientRect(window, bp_far(client_at));
  FillRect(dc, bp_far(client_at), g_brush_btnface);
}

/* Read the turn file of a player, in place of the game that is open. Its extension is made in the frame at BP + extension_at. */
static bool open_turn_of(uint16_t player, int16_t extension_at) {
  print_int(bp_far(extension_at), g_fmt_player_number, (uint16_t)(player + 1));
  CALL(close_game);
  return CALL16(load_game, DS_GAME_FILE_NAME, bp_near(extension_at)) != 0;
}
static void say_turn_cannot_be_opened(void) { CALL(show_message, CANNOT_OPEN_TURN, MB_ICONHAND); }

/* The title window, which covers the screen. */
static void open_title_window(uint16_t title) {
  int16_t width = (int16_t)GetSystemMetrics(SM_CXSCREEN);
  int16_t height = (int16_t)GetSystemMetrics(SM_CYSCREEN);
  g_start_window = CreateWindow(ds_far(DS_CLASS_TITLE), ds_far(title), WS_POPUP | WS_VISIBLE, 0, 0, width, height, g_main_window, 0, g_app_instance, 0);
  g_title_window_done = 0;
}
static void close_title_window(void) {
  if (g_title_window_done != 0) return;
  g_title_window_done = 1;
  DestroyWindow(g_start_window);
  g_start_window = 0;
}

/* Let the computer players play, then generate the turn. */
static void make_turn(void) {
  CALL(run_computer_player_turns);
  CALL(generate_turn);
}
static void show_progress_if_wanted(void) {
  if ((g_ui_flags_d_maybe & UID_SHOW_PROGRESS) != 0) CALL(open_progress_window);
}

/* Make the game an icon and look every ten seconds whether there is something to do; the first look is at once. */
static void start_waiting(uint16_t what_for) {
  enum { TEN_SECONDS = 10000 };
  ShowWindow(g_main_window, SW_SHOWMINIMIZED);
  g_timer_id = SetTimer(0, what_for, TEN_SECONDS, g_timer_proc);
  g_timer_state = what_for;
  const uint16_t words[] = {0, 0, g_timer_id, 0, 0};
  rt_call_far((uint32_t)FN_host_timer_proc, FAR_PASCAL, words, sizeof words / sizeof words[0]);
}
/* Nobody may see a game twice as its host: mark the host's file, unless it is write protected. */
static void mark_host_file(bool in_use) {
  if ((g_ui_flags_c_maybe & UIC_WRITE_PROTECTED) == 0) CALL(change_file_mark, HOST_FILE, PLAYER_INDEX_HOST, MARK_IN_USE, in_use);
}

/* host_options_paint_nop: paint the dialog of the host options, which has nothing to paint.
 * Tag: 4:0x4db8 FUN_1018_4db8, FAR CDECL (window, dc, a word that is always -1); no result. The original is a single RETF. */
DECOMP(4, 0x4db8, host_options_paint_nop, FAR_CDECL)
void host_options_paint_nop(void)
{
}

/* get_main_submenu: one of the pop-up menus of the menu bar.
 * Tag: 4:0x3b30 FUN_1018_3b30, FAR CDECL (window, position); AX = the menu.
 * A maximized child window would put its system menu in front of the others. */
DECOMP(4, 0x3b30, get_main_submenu, FAR_CDECL)
uint16_t get_main_submenu(uint16_t hwnd, int16_t pos)
{
  FRAME_ENTER_REGS(0, 1);
  uint16_t before = g_hwnd_zoomable_window_maybe != 0 && IsZoomed(g_hwnd_zoomable_window_maybe) != 0;
  uint16_t menu = GetSubMenu(GetMenu(hwnd), (int16_t)(before + (uint16_t)pos));
  FRAME_LEAVE();
  return menu;
}
static uint16_t view_menu(void) { return CALL16(get_main_submenu, g_main_window, MENU_VIEW); }

/* get_normal_window_rect: where a window is when it is neither maximized nor an icon.
 * Tag: 4:0x4fd6 FUN_1018_4fd6, FAR CDECL (window, near pointer for left, top, width and height); no result. */
DECOMP(4, 0x4fd6, get_normal_window_rect, FAR_CDECL)
void get_normal_window_rect(uint16_t hwnd, uint16_t rect)
{
  enum { FRAME = 22, PLACEMENT_AT = -22 };
  FRAME_ENTER_REGS(FRAME, 2);
  BP_LOCAL(WINDOWPLACEMENT16, PLACEMENT_AT).length = sizeof(WINDOWPLACEMENT16);
  GetWindowPlacement(hwnd, bp_far(PLACEMENT_AT));
  RectUA *place = &NEAR_AT(RectUA, rect);
  *place = BP_LOCAL(WINDOWPLACEMENT16, PLACEMENT_AT).rcNormalPosition;
  place->right = (int16_t)(place->right - place->left);
  place->bottom = (int16_t)(place->bottom - place->top);
  FRAME_LEAVE();
}

enum { WINDOW_STATE_FORMAT = 780 /* "%c%04d%04d%04d%04d" */, MAXIMIZED = 'M', NORMAL = 'R', ICONIC = 'I' };

/* format_window_state: write the state and the place of a window as the ini file keeps them.
 * Tag: 4:0x500c FUN_1018_500c, FAR CDECL (not used, window); AX = the length of the text in g_text_buffer. */
DECOMP(4, 0x500c, format_window_state, FAR_CDECL)
uint16_t format_window_state(uint16_t unused, uint16_t hwnd)
{
  enum { FRAME = 10, PLACE_AT = -10 };
  FRAME_ENTER_REGS(FRAME, 1);
  (void)unused;
  uint16_t state = MAXIMIZED;
  if (IsZoomed(hwnd) == 0) state = IsIconic(hwnd) == 0 ? NORMAL : ICONIC;
  CALL(get_normal_window_rect, hwnd, bp_near(PLACE_AT));
  RectUA place = BP_LOCAL(RectUA, PLACE_AT);
  uint16_t length = PRINT_TEXT(WINDOW_STATE_FORMAT, state, (uint16_t)place.left, (uint16_t)place.top, (uint16_t)place.right, (uint16_t)place.bottom);
  FRAME_LEAVE();
  return length;
}

/* In the medium and the small layout a pane is below the map. */
static bool has_pane_below_map(void) { return g_panel_layout_mode == LAYOUT_MEDIUM || g_panel_layout_mode == LAYOUT_SMALL; }
static bool is_on_divider(int16_t at, uint16_t divider) { return at >= (int16_t)divider && at < (int16_t)(divider + DIVIDER); }

/* hit_test_dividers: which of the dividers between the panes are at a point.
 * Tag: 4:0x18b0 FUN_1018_18b0, FAR CDECL (x, y, near pointer for the DIVIDER_* bits or 0); AX = the cursor for them, 0 = no divider. */
DECOMP(4, 0x18b0, hit_test_dividers, FAR_CDECL)
uint16_t hit_test_dividers(int16_t x, int16_t y, uint16_t out)
{
  bool is_left = x < (int16_t)(g_divider_x + DIVIDER), is_right = x >= (int16_t)g_divider_x;
  bool vertical = is_left && is_right;
  bool upper = is_left && is_on_divider(y, g_divider_y1);
  bool lower = (has_pane_below_map() ? is_right : is_left) && is_on_divider(y, g_divider_y2);
  if (out != 0) NEAR_AT(uint16_ua, out) = (uint16_t)((vertical ? DIVIDER_X : 0) | (upper ? DIVIDER_Y1 : 0) | (lower ? DIVIDER_Y2 : 0));
  if (upper || lower) return vertical ? g_cursor_divider_both : g_cursor_divider_horizontal;
  return vertical ? g_cursor_divider_vertical : 0;
}

static bool is_computer(uint16_t player) { return (player_row(player)->status_flags & PLAYER_STATUS_COMPUTER) != 0; }

/* The state of the turn file of a person, for which check_orders_file has given an error or none. */
static int16_t turn_state(uint16_t player, uint16_t error) {
  enum { IS_OUT_OF_DATE = 28, IS_FROM_OTHER_GAME = 29, IS_OUT_OF_GAME = 1 };
  if (error == IS_OUT_OF_DATE) return TURN_WRONG_YEAR;
  if (error == IS_FROM_OTHER_GAME) return TURN_WRONG_GAME;
  if (error != 0) return TURN_CORRUPTED;
  if ((player_row(player)->turn_flags & IS_OUT_OF_GAME) != 0) return TURN_DEAD;
  return (g_ui_flags_c_maybe & UIC_PARTLY_DONE) != 0 ? TURN_PARTLY_DONE : TURN_MISSING;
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
  g_ui_flags_a_maybe |= UIA_MAKING_TURNS;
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
  g_ui_flags_a_maybe &= (uint8_t)~UIA_MAKING_TURNS;
  g_ui_flags_c_maybe = with_bits(g_ui_flags_c_maybe, UIC_NO_PEOPLE, computers == g_player_count);
  g_computer_turns_running = 0;
  FRAME_LEAVE();
  return missing;
}

/* refresh_turn_states_as_host: the same while no player is the current one.
 * Tag: 4:0x451c FUN_1018_451c, FAR CDECL (); AX = the number of players whose turn is still out. */
DECOMP(4, 0x451c, refresh_turn_states_as_host, FAR_CDECL)
uint16_t refresh_turn_states_as_host(void)
{
  enum { FRAME = 4, FLAGS = UIA_HOSTING | UIA_MAKING_TURNS };
  FRAME_ENTER_REGS(FRAME, 2);
  uint8_t old_flags = g_ui_flags_a_maybe & FLAGS;
  uint16_t player = g_current_player;
  g_current_player = NO_PLAYER;
  g_ui_flags_a_maybe = (uint8_t)((g_ui_flags_a_maybe & ~FLAGS) | UIA_HOSTING);
  uint16_t missing = CALL16(refresh_turn_states);
  g_ui_flags_a_maybe = (uint8_t)((g_ui_flags_a_maybe & ~FLAGS) | old_flags);
  g_current_player = player;
  FRAME_LEAVE();
  return missing;
}

static bool is_own_planet(uint32_t planet) { return planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player; }

/* The home planet of the current player, or another planet of theirs, 0 = none. */
static uint32_t home_or_first_planet(void) {
  uint32_t home = CALL(planet_by_id, player_row(g_current_player)->home_planet_id);
  if (is_own_planet(home)) return home;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t planet = MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + n * sizeof(struct Planet)));
    if (is_own_planet(planet)) return planet;
  }
  return 0;
}

/* select_home_object: select the home planet of the current player, or else their first planet or fleet.
 * Tag: 4:0x1e5e FUN_1018_1e5e, FAR CDECL (); AX = 0 when the player has nothing left. */
DECOMP(4, 0x1e5e, select_home_object, FAR_CDECL)
uint16_t select_home_object(void)
{
  enum { FRAME = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t planet = home_or_first_planet();
  if (planet != 0) {
    CALL(show_planet, 0, FAR_AT(struct Planet, planet)->id);
    FRAME_LEAVE();
    return 1;
  }
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count; n++) {
    uint32_t fleet = fleet_table_entry(n);
    if (fleet == 0) break;
    if (FAR_AT(struct Fleet, fleet)->owner == g_current_player) {
      CALL(show_fleet, 0, FAR_AT(struct Fleet, fleet)->id);
      FRAME_LEAVE();
      return 1;
    }
  }
  FRAME_LEAVE();
  return 0;
}

static uint16_t selection_to_restore(void) { return (STARTUP_OPTIONS & STARTUP_SELECTION_MASK) >> STARTUP_SELECTION_SHIFT; }
/* What was selected is gone: go to the home planet. */
static void restore_home_planet(void) {
  set_selection_to_restore(KIND_PLANET);
  g_ini_selection_id = player_row(g_current_player)->home_planet_id;
}
/* Show the message that was read last. */
static void restore_message(void) {
  enum { ORDER_SEEN = 4 };
  g_message_current_index = (uint16_t)(g_ini_message_number - 1);
  if ((int16_t)g_message_current_index >= (int16_t)(g_message_count + g_comment_chain_count)) g_message_current_index = 0xffff;
  g_message_current_index = CALL16(next_message_index, 0);
  g_ui_flags_b_maybe &= (uint8_t)~UIB_BUTTON_IS_VIEW;
  CALL(update_message_controls, g_hwnd_message_window);
  repaint(g_hwnd_message_window);
  if (is_tutorial()) {
    g_tutorial_flags |= ORDER_SEEN;
    CALL(next_tutorial_step);
  }
}

/* sync_selected_object: after a game was loaded, select what was selected at the end of the last session, and show the message that was read then.
 * Tag: 4:0x197a FUN_1018_197a, FAR CDECL (); no result. For another game or player, and when the thing is gone, it is the home planet. */
DECOMP(4, 0x197a, sync_selected_object, FAR_CDECL)
void sync_selected_object(void)
{
  enum { FRAME = 4 };
  FRAME_ENTER_REGS(FRAME, 1);
  if (g_ini_player != g_current_player || g_ini_game_id != g_game_id) {
    restore_home_planet();
  } else {
    if (selection_to_restore() == KIND_FLEET) {
      if (CALL(fleet_by_id, g_ini_selection_id) != 0) {
        CALL(show_fleet, 0, g_ini_selection_id);
        set_selection_to_restore(0);
      } else {
        restore_home_planet();
      }
    } else if (selection_to_restore() == KIND_PLANET) {
      if (is_own_planet(CALL(planet_by_id, g_ini_selection_id))) {
        CALL(show_planet, 0, g_ini_selection_id);
        set_selection_to_restore(0);
      } else {
        restore_home_planet();
      }
    }
    if (g_ini_selection_turn == g_current_turn && (int16_t)g_ini_message_number > 0) restore_message();
  }
  if (selection_to_restore() != 0) {
    if (g_ini_selection_id != PLANET_NONE && is_own_planet(CALL(planet_by_id, g_ini_selection_id))) CALL(show_planet, 0, g_ini_selection_id);
    else CALL(select_home_object);
    set_selection_to_restore(0);
  }
  FRAME_LEAVE();
}

/* ---- the key of the ini file that holds the serial number ---- */

/* The key is this block with its bytes shuffled, written with 6 bits a character. The digits are random numbers that depend on the serial number and
 * on the computer, two in a byte, and at the end the exclusive or of the bytes before the last one. */
enum { COMPUTER_ID_SIZE = 11, KEY_DIGITS = 6, KEY_SIZE = 21, KEY_CHARACTERS = 28, CHARACTER_BITS = 6, SEED_A = 11, SEED_B = 17, DIGITS = 16 };
#pragma pack(push, 1)
struct SerialKey {
  uint32_t serial;
  uint8_t computer[COMPUTER_ID_SIZE];
  uint8_t digits[KEY_DIGITS];
};
#pragma pack(pop)
STATIC_SIZE(struct SerialKey, KEY_SIZE);
/* The table at 4:0x02b5: byte i of the shuffled block is byte key_order[i] of the block. */
static const uint8_t key_order[KEY_SIZE] = {11, 4, 5, 16, 17, 12, 19, 15, 10, 1, 14, 13, 3, 18, 2, 20, 9, 7, 0, 8, 6};

/* The digits that belong to a serial number and a computer. */
static void make_key_digits(struct SerialKey *key) {
  CALL(use_random_seeds, SEED_A, SEED_B);
  CALL(seed_random, ARG32(key->serial));
  memset(key->digits, 0, KEY_DIGITS);
  for (uint16_t i = 0; i < COMPUTER_ID_SIZE; i++) {
    for (uint16_t n = key->computer[i]; n != 0; n--) CALL(random_below, DIGITS);
    key->digits[i / 2] |= (uint8_t)(CALL16(random_below, DIGITS) << (i % 2 * 4));
  }
  uint8_t sum = 0;
  for (uint16_t i = 0; i < offsetof(struct SerialKey, digits); i++) sum ^= ((const uint8_t *)key)[i];
  key->digits[KEY_DIGITS - 1] |= (uint8_t)(sum << 4);
  CALL(restore_random_seeds);
}

/* encode_serial: make the text that the ini file keeps of the serial number and the computer it was entered on.
 * Tag: 4:0x1af2 FUN_1018_1af2, FAR CDECL (serial number: dword, computer: near pointer to 11 bytes, near pointer for 28 characters and a 0); no
 * result. */
DECOMP(4, 0x1af2, encode_serial, FAR_CDECL)
void encode_serial(uint32_t serial, uint16_t computer, uint16_t out)
{
  enum { FRAME = 54, CAPITALS = 26, LETTERS = 52, LETTERS_AND_DIGITS = 62 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct SerialKey key;
  key.serial = serial;
  memcpy(key.computer, LINN(computer), COMPUTER_ID_SIZE);
  make_key_digits(&key);
  uint32_t bits = 0;
  uint16_t bit_count = 0, next = 0;
  for (uint16_t i = 0; i < KEY_CHARACTERS; i++) {
    if (bit_count < CHARACTER_BITS) {
      bits |= (uint32_t)((const uint8_t *)&key)[key_order[next++]] << bit_count;
      bit_count += 8;
    }
    uint8_t value = bits & ((1 << CHARACTER_BITS) - 1);
    bits >>= CHARACTER_BITS;
    bit_count -= CHARACTER_BITS;
    NEAR_AT(uint8_t, out + i) = (uint8_t)(value < CAPITALS             ? 'A' + value
                                          : value < LETTERS            ? 'a' + value - CAPITALS
                                          : value < LETTERS_AND_DIGITS ? '0' + value - LETTERS
                                          : value == LETTERS_AND_DIGITS ? '-'
                                                                        : '*');
  }
  NEAR_AT(uint8_t, out + KEY_CHARACTERS) = 0;
  FRAME_LEAVE();
}

static uint8_t character_value(uint8_t c) {
  enum { SMALL_LETTERS = 26, FIGURES = 52, DASH = 62, ANY_OTHER = 63 };
  if (c >= 'A' && c <= 'Z') return (uint8_t)(c - 'A');
  if (c >= 'a' && c <= 'z') return (uint8_t)(c - 'a' + SMALL_LETTERS);
  if (c >= '0' && c <= '9') return (uint8_t)(c - '0' + FIGURES);
  return c == '-' ? DASH : ANY_OTHER;
}

/* decode_serial: read the text that encode_serial made.
 * Tag: 4:0x1c78 FUN_1018_1c78, FAR CDECL (near pointer for the serial number, near pointer for the 11 bytes of the computer, near pointer to the
 * text); AX = 1 when it is a good one, else both results are 0. */
DECOMP(4, 0x1c78, decode_serial, FAR_CDECL)
uint16_t decode_serial(uint16_t serial, uint16_t computer, uint16_t text)
{
  enum { FRAME = 58 };
  FRAME_ENTER_REGS(FRAME, 2);
  NEAR_AT(uint32_ua, serial) = 0;
  memset(LINN(computer), 0, COMPUTER_ID_SIZE);
  struct SerialKey key;
  uint32_t bits = 0;
  uint16_t bit_count = 0;
  for (uint16_t i = 0; i < KEY_SIZE; i++) {
    for (; bit_count < 8; bit_count += CHARACTER_BITS) bits |= (uint32_t)character_value(NEAR_AT(uint8_t, text++)) << bit_count;
    ((uint8_t *)&key)[key_order[i]] = (uint8_t)bits;
    bits >>= 8;
    bit_count -= 8;
  }
  bool good = CALL16(is_serial_number, ARG32(key.serial)) != 0;
  if (good) {
    struct SerialKey right = key;
    make_key_digits(&right);
    good = memcmp(&key, &right, KEY_SIZE) == 0;
  }
  if (good) {
    NEAR_AT(uint32_ua, serial) = key.serial;
    memcpy(LINN(computer), key.computer, COMPUTER_ID_SIZE);
  }
  FRAME_LEAVE();
  return good;
}

/* ---- playing and opening games ---- */

/* run_computer_player_turns: let the computer players play their turn, once a turn.
 * Tag: 4:0x39f8 FUN_1018_39f8, FAR CDECL (); no result. A computer player whose orders file is there already does not play again. */
DECOMP(4, 0x39f8, run_computer_player_turns, FAR_CDECL)
void run_computer_player_turns(void)
{
  enum { FRAME = 44, FULL_PROGRESS = 340 };
  FRAME_ENTER_REGS(FRAME, 2);
  if ((g_ui_flags_b_maybe & UIB_COMPUTERS_DONE) != 0) {
    FRAME_LEAVE();
    return;
  }
  bool turned_in = (g_ui_flags_a_maybe & UIA_TURN_IN) != 0, hosting = (g_ui_flags_a_maybe & UIA_HOSTING) != 0, played = false;
  if (!hosting) {
    CALL(close_game);
    CALL(load_game, DS_GAME_FILE_NAME, DS_HST_BEFORE);
  }
  /* Playing loads another game, so the kinds of the players are noted first. */
  uint16_t kinds[MAX_PLAYERS];
  for (int16_t i = 0; i < (int16_t)g_player_count; i++) kinds[i] = (uint16_t)(player_row((uint16_t)i)->record_flags | player_row((uint16_t)i)->status_flags << 8);
  g_ui_flags_a_maybe |= UIA_TURN_IN;
  uint16_t was_running = g_computer_turns_running;
  g_computer_turns_running = 1;
  for (int16_t i = 0; i < (int16_t)g_player_count; i++) {
    int16_t progress = MulDiv(FULL_PROGRESS, (int16_t)(i + 1), (int16_t)g_player_count);
    CALL(set_progress, (uint16_t)progress);
    if ((kinds[i] >> 8 & PLAYER_STATUS_COMPUTER) == 0) continue;
    played = true;
    g_ui_flags_a_maybe |= UIA_HOSTING | UIA_MAKING_TURNS;
    bool has_orders = CALL16(open_player_file, ORDERS_FILE, (uint16_t)i, OPEN_READ) != 0;
    g_ui_flags_a_maybe = with_bits(g_ui_flags_a_maybe & (uint8_t)~UIA_MAKING_TURNS, UIA_HOSTING, hosting);
    if (has_orders) CALL(close_read_file);
    else CALL(ai_player_turn, (uint16_t)i, kinds[i]);
  }
  g_ui_flags_a_maybe = with_bits(g_ui_flags_a_maybe, UIA_TURN_IN, turned_in);
  if (played) {
    CALL(close_game);
    CALL(load_game, DS_GAME_FILE_NAME, DS_HST_AFTER);
  }
  g_computer_turns_running = was_running;
  g_ui_flags_b_maybe |= UIB_COMPUTERS_DONE;
  FRAME_LEAVE();
}

enum { NOT_A_RACE = 0, IS_RACE = 1, RACE_IS_REFUSED = 0xffff }; /* the results of read_race_file */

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
  if ((g_ui_flags_c_maybe & UIC_NO_PEOPLE) != 0) {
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
      if (starts_with(STARTUP_GENERATE)) {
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
  if ((g_ui_flags_a_maybe & UIA_HOSTING) == 0) {
    mark_host_file(true);
    g_ui_flags_a_maybe |= UIA_HOSTING;
  }
  ShowWindow(g_main_window, SW_HIDE);
  uint16_t choice = AUTO_GENERATE;
  if (starts_with(STARTUP_WAIT)) STARTUP_OPTIONS &= (uint16_t)~STARTUP_WAIT;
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
    g_ui_flags_a_maybe &= (uint8_t)~UIA_HOSTING;
    CALL(close_game);
    if (!starts_with(STARTUP_GENERATE)) open_title_window(DS_HOST_TITLE);
  }
  FRAME_LEAVE();
}

/* A pane of the main window. It gets its place later. */
static uint16_t create_pane(uint16_t class_name, int16_t away, int16_t width, int16_t height) {
  return CreateWindow(ds_far(class_name), 0, WS_CHILD | WS_VISIBLE, away, away, width, height, g_main_window, 0, g_app_instance, 0);
}
/* The name of the game file without its path, at most 8 characters in small letters, and ".m" with the number of the player. */
static void print_short_file_name(int16_t out_at) {
  enum { LONGEST = 8 };
  uint16_t start = (uint16_t)(DS_GAME_FILE_NAME + strlen(LINN(DS_GAME_FILE_NAME)) - 1);
  while (start > DS_GAME_FILE_NAME && NEAR_AT(uint8_t, start - 1) != '\\' && NEAR_AT(uint8_t, start - 1) != ':') start--;
  BP_LOCAL(uint8_t, out_at + LONGEST) = 0;
  CALL(crt_strncpy, bp_near(out_at), start, LONGEST);
  CALL(crt_strlwr, bp_near(out_at));
  uint16_t end = (uint16_t)(bp_near(out_at) + strlen(LIN(bp_far(out_at))));
  print_int(MK_FP(rt_ss, end), DS_TURN_SUFFIX, (uint16_t)(g_current_player + 1));
}

/* update_caption_and_panels: after a game was loaded, write its name and that of the player in the caption, and make the panes or repaint them.
 * Tag: 4:0x02ca FUN_1018_02ca, FAR CDECL (); no result. For the host there is only the caption.
 * The width and the height that the pane of the mines is made with are words of the frame that were never set; layout_panels corrects them. */
DECOMP(4, 0x02ca, update_caption_and_panels, FAR_CDECL)
void update_caption_and_panels(void)
{
  enum { FRAME = 122, CAPTION_AT = -120, FILE_AT = -20, NEVER_SET_WIDTH_AT = -4, NEVER_SET_HEIGHT_AT = -2, MAP_AWAY = -200, AWAY = -500, SMALL = 10, MAP_START = 1000 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (!has_player()) {
    PRINT(bp_far(CAPTION_AT), ds_far(DS_HOST_CAPTION), ARG32(ds_far(DS_GAME_NAME)));
    SetWindowText(g_main_window, bp_far(CAPTION_AT));
    FRAME_LEAVE();
    return;
  }
  print_short_file_name(FILE_AT);
  push32(bp_far(FILE_AT));
  uint16_t name = CALL16(format_player_name, g_current_player, 0, 1, 0, 0, 0);
  push32(ds_far(name));
  push32(ds_far(DS_GAME_NAME));
  _wsprintf(bp_far(CAPTION_AT), ds_far(DS_PLAYER_CAPTION), MK_FP(rt_ss, rt_sp));
  drop_words(6);
  SetWindowText(g_main_window, bp_far(CAPTION_AT));

  if (g_hwnd_map == 0) {
    g_hwnd_map = create_pane(DS_CLASS_SCANNER, MAP_AWAY, SMALL, SMALL);
  } else {
    repaint(g_hwnd_map);
    g_map_scroll_y = MAP_START;
    g_map_scroll_x = MAP_START;
    CALL(set_map_scroll_range, g_hwnd_map);
  }
  if (g_hwnd_info_panel == 0) g_hwnd_info_panel = create_pane(DS_CLASS_MINES, AWAY, BP_LOCAL(int16_ua, NEVER_SET_WIDTH_AT), BP_LOCAL(int16_ua, NEVER_SET_HEIGHT_AT));
  else repaint(g_hwnd_info_panel);
  if (g_hwnd_top_left_panel_maybe == 0) g_hwnd_top_left_panel_maybe = create_pane(DS_CLASS_PLANET, AWAY, SMALL, SMALL);
  else repaint(g_hwnd_top_left_panel_maybe);
  if (g_hwnd_toolbar_maybe == 0) g_hwnd_toolbar_maybe = create_pane(DS_CLASS_TOOLBAR, AWAY, SMALL, SMALL);
  else repaint(g_hwnd_toolbar_maybe);
  if (g_hwnd_message_window != 0) DestroyWindow(g_hwnd_message_window);
  g_hwnd_message_window = create_pane(DS_CLASS_MESSAGES, AWAY, SMALL, SMALL);
  CALL(layout_panels);
  FRAME_LEAVE();
}

/* Let the player choose a file; the path goes to the frame. */
static bool ask_for_file(uint16_t hwnd, bool only_races, int16_t dialog_at, int16_t path_at, int16_t filter_at, int16_t title_at) {
  enum { RACE_FILTER = 774, GAME_FILTER = 775, PATH_SIZE = 256 };
  BP_LOCAL(uint8_t, path_at) = 0;
  CALL(load_string_near, only_races ? RACE_FILTER : GAME_FILTER, bp_near(filter_at));
  for (uint8_t *c = LIN(bp_far(filter_at)); *c != 0; c++) {
    if (*c == '|') *c = 0;
  }
  OPENFILENAME16 *dialog = LIN(bp_far(dialog_at));
  memset(dialog, 0, sizeof *dialog);
  dialog->lStructSize = sizeof *dialog;
  dialog->hwndOwner = hwnd;
  dialog->lpstrFilter = bp_far(filter_at);
  dialog->nFilterIndex = 1;
  dialog->lpstrFile = bp_far(path_at);
  dialog->nMaxFile = PATH_SIZE;
  dialog->lpstrFileTitle = bp_far(title_at);
  dialog->nMaxFileTitle = PATH_SIZE;
  dialog->lpstrInitialDir = ds_far(DS_INITIAL_DIRECTORY);
  dialog->Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
  return GetOpenFileName(bp_far(dialog_at)) != 0;
}
/* Take the file that was named at the start. Without an extension it is the file of the host. */
static void take_named_file(int16_t dialog_at, int16_t path_at) {
  copy_text(bp_near(path_at), DS_GAME_FILE_NAME);
  uint16_t slash = CALL16(crt_strrchr, DS_GAME_FILE_NAME, '\\');
  NEAR_AT(uint8_t, slash) = 0; /* of a name without a path that is DS:0 */
  uint16_t dot = CALL16(crt_strrchr, bp_near(path_at), '.');
  if (dot == 0) {
    CALL(make_file_name, HOST_FILE, PLAYER_INDEX_HOST);
    copy_text(bp_near(path_at), DS_TEXT_BUFFER);
    dot = CALL16(crt_strrchr, bp_near(path_at), '.');
  }
  OPENFILENAME16 *dialog = LIN(bp_far(dialog_at));
  dialog->nFileExtension = (uint16_t)(dot - bp_near(path_at) + 1);
  dialog->nFileOffset = 0;
}
/* The game was named at the start: keep its directory for the next open dialog, and see whether what the ini file says about the selection is about it. */
static void note_named_game(uint16_t path) {
  STARTUP_OPTIONS &= (uint16_t)~STARTUP_OPEN_FILE;
  uint16_t slash = CALL16(crt_strrchr, path, '\\');
  if (slash != 0) {
    uint16_t length = (uint16_t)(slash - path);
    CALL(crt_strncpy, DS_INITIAL_DIRECTORY, path, length);
    NEAR_AT(uint8_t, DS_INITIAL_DIRECTORY + length) = 0;
  }
  if (!has_player() && !starts_with(STARTUP_GENERATE)) g_ui_flags_e_maybe |= UIE_FOR_HOST;
  if (g_ini_game_id != g_game_id || g_ini_selection_turn < g_current_turn) STARTUP_OPTIONS &= (uint16_t)~STARTUP_WHEN_COMPLETE;
}
static void select_nothing(void) {
  NEAR_AT(uint32_ua, DS_SELECTION) = 0;
  NEAR_AT(uint32_ua, DS_SELECTED_ID) = (uint32_t)-1;
  g_selection_allowed_mask = 0;
  g_selection_mode = 0;
  NEAR_AT(uint32_ua, DS_SELECTED_FLEET_ID) = (uint32_t)-1;
  g_selected_planet = SELECTION_NONE;
  g_selection_paths_drawn = 0;
}

/* open_game_file: open a file that the player chooses, or the one that was named at the start: a game, or a race for the race wizard.
 * Tag: 4:0x3b66 FUN_1018_3b66, FAR CDECL (parent window, 1 = only read a race); AX = 1 when a game was opened that is not for the host, 0 otherwise,
 * -1 when the file was refused; for a race the result of read_race_file.
 * Host mode is over when this returns. */
DECOMP(4, 0x3b66, open_game_file, FAR_CDECL)
uint16_t open_game_file(uint16_t hwnd, uint16_t only_race)
{
  enum { FRAME = 842, DIALOG_AT = -74, PATH_AT = -330, FILTER_AT = -586, TITLE_AT = -842 };
  FRAME_ENTER_REGS(FRAME, 2);
  const OPENFILENAME16 *dialog = LIN(bp_far(DIALOG_AT));
  if (starts_with(STARTUP_OPEN_FILE)) {
    take_named_file(DIALOG_AT, PATH_AT);
    g_computer_turns_running = 1;
  } else if (!ask_for_file(hwnd, only_race != 0, DIALOG_AT, PATH_AT, FILTER_AT, TITLE_AT)) {
    FRAME_LEAVE();
    return 0;
  }
  NEAR_AT(uint8_t, DS_INITIAL_DIRECTORY) = 0;
  uint16_t name = (uint16_t)(bp_near(PATH_AT) + dialog->nFileOffset);
  uint16_t race = CALL16(read_race_file, name, only_race == 0);
  if (only_race != 0) {
    if ((int16_t)race > 0) copy_text(DS_RACE_FILE_NAME, name);
    FRAME_LEAVE();
    return race;
  }
  if (race != NOT_A_RACE) {
    if (starts_with(STARTUP_OPEN_FILE) && g_serial_number == 0) race = RACE_IS_REFUSED;
    g_computer_turns_running = 0;
    STARTUP_OPTIONS &= (uint16_t)~STARTUP_OPEN_FILE;
    if (race != RACE_IS_REFUSED) CALL(run_race_wizard, hwnd, 0, 0);
    FRAME_LEAVE();
    return race == RACE_IS_REFUSED ? RACE_IS_REFUSED : 0;
  }
  uint16_t extension = (uint16_t)(bp_near(PATH_AT) + dialog->nFileExtension);
  NEAR_AT(uint8_t, extension - 1) = 0;
  CALL(close_game);
  copy_text(DS_GAME_FILE_NAME, bp_near(PATH_AT));
  if (CALL16(load_game, bp_near(PATH_AT), extension) == 0) {
    if (starts_with(STARTUP_OPEN_FILE)) {
      STARTUP_OPTIONS = 0;
      g_computer_turns_running = 0;
    }
    FRAME_LEAVE();
    return 0;
  }
  if (starts_with(STARTUP_OPEN_FILE)) {
    g_computer_turns_running = 0;
    note_named_game(bp_near(PATH_AT));
  }
  select_nothing();
  CALL(update_caption_and_panels);
  if (!has_player()) {
    if (g_start_window != 0) close_title_window();
    CALL(run_host_mode);
    FRAME_LEAVE();
    return 0;
  }
  bool restores = selection_to_restore() != 0;
  send_game_loaded();
  if (!restores || selection_to_restore() != 0) {
    set_selection_to_restore(0);
    if (g_planet_count != 0) CALL(select_home_object);
  }
  FRAME_LEAVE();
  return 1;
}

/* register_window_classes: register the classes of all the windows of the game.
 * Tag: 4:0x0000 FUN_1018_0000, FAR CDECL (); AX = 0 when one of them could not be registered.
 * A window without a cursor of its own keeps the arrow of the class before it. */
DECOMP(4, 0x0000, register_window_classes, FAR_CDECL)
uint16_t register_window_classes(void)
{
  enum { FRAME = 26, CLASS_AT = -26, CS_SAVEBITS = 2048, WORKSPACE = 13 /* COLOR_APPWORKSPACE + 1 */, REDRAWS = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS };
  static const struct { uint32_t procedure; uint16_t style, name, brush; bool loads_arrow; } classes[] = {
    {FN_FRAMEWNDPROC, REDRAWS, DS_CLASS_FRAME, WORKSPACE, true},
    {FN_MESSAGEWNDPROC, REDRAWS | CS_NOCLOSE, DS_CLASS_MESSAGES, LTGRAY_BRUSH, false},
    {FN_SCANNERWNDPROC, REDRAWS | CS_NOCLOSE, DS_CLASS_SCANNER, BLACK_BRUSH, false},
    {FN_MINEWNDPROC, REDRAWS | CS_NOCLOSE, DS_CLASS_MINES, LTGRAY_BRUSH, false},
    {FN_TBWNDPROC, CS_NOCLOSE | CS_DBLCLKS, DS_CLASS_TOOLBAR, LTGRAY_BRUSH, false},
    {FN_PLANETWNDPROC, CS_NOCLOSE, DS_CLASS_PLANET, LTGRAY_BRUSH, false},
    {FN_POPUPWNDPROC, CS_NOCLOSE | CS_SAVEBITS, DS_CLASS_POPUP, WHITE_BRUSH, false},
    {FN_TOOLTIPWNDPROC, CS_NOCLOSE | CS_SAVEBITS, DS_CLASS_TOOLTIP, WHITE_BRUSH, false},
    {FN_BROWSERWNDPROC, CS_NOCLOSE, DS_CLASS_BROWSER, LTGRAY_BRUSH, false},
    {FN_TITLEWNDPROC, 0, DS_CLASS_TITLE, BLACK_BRUSH, true},
    {FN_REPORTDLG, REDRAWS, DS_CLASS_REPORT, LTGRAY_BRUSH, true},
  };
  FRAME_ENTER(FRAME);
  WNDCLASS16 *class = LIN(bp_far(CLASS_AT));
  class->cbClsExtra = 0;
  class->cbWndExtra = 0;
  class->hInstance = g_app_instance;
  class->hIcon = 0;
  bool good = true;
  for (uint16_t i = 0; good && i < sizeof classes / sizeof classes[0]; i++) {
    bool is_frame = classes[i].brush == WORKSPACE;
    class->style = classes[i].style;
    class->lpfnWndProc = classes[i].procedure;
    if (classes[i].loads_arrow) class->hCursor = LoadCursor(0, IDC_ARROW_ID);
    class->hbrBackground = is_frame ? WORKSPACE : GetStockObject((int16_t)classes[i].brush);
    class->lpszMenuName = is_frame ? ds_far(DS_MENU) : 0;
    class->lpszClassName = ds_far(classes[i].name);
    good = RegisterClass(bp_far(CLASS_AT)) != 0;
  }
  FRAME_LEAVE();
  return good;
}

/* ---- the places of the panes ---- */

/* The heights that the pane of the messages and that of the mines need at least. */
enum { MESSAGE_AND_MINE_LINES = 13 };
static int16_t least_message_height(void) { return (int16_t)(((int16_t)(MESSAGE_AND_MINE_LINES * g_text_line_height) >> 1) + 10); }
static int16_t least_mine_height(void) { return (int16_t)(MESSAGE_AND_MINE_LINES * g_text_line_height - 36); }
static int16_t larger(int16_t a, int16_t b) { return a < b ? b : a; }
static void move_pane(uint16_t window, int16_t x, int16_t y, int16_t width, int16_t height) { MoveWindow(window, x, y, width, height, true); }

/* Put the toolbar at the top, or out of sight; the result is the height that it takes. */
static int16_t place_toolbar(int16_t x, int16_t width) {
  enum { AWAY = -100, SMALL = 50 };
  if ((g_ui_flags_d_maybe & UID_TOOLBAR) == 0) {
    move_pane(g_hwnd_toolbar_maybe, 0, AWAY, SMALL, SMALL);
    return 0;
  }
  move_pane(g_hwnd_toolbar_maybe, x, 0, width, TOOLBAR_HEIGHT);
  return TOOLBAR_HEIGHT;
}
/* The divider between the left column and the map: the column is as wide as was asked for, as long as the map keeps its least width. */
static void place_vertical_divider(int16_t wanted, int16_t least_map) {
  int16_t x = (int16_t)(g_client_width - (uint16_t)wanted) >= least_map ? wanted : (int16_t)(g_client_width - least_map);
  g_divider_x = (uint16_t)larger(x, LEFT_LEAST);
}

/* The planet, the messages and the mines are a column to the left of the map. */
static void place_large_layout(void) {
  enum { LEAST_MAP = 100, LEAST_PLANET = 50 };
  place_vertical_divider((int16_t)g_style1_width, LEAST_MAP);
  int16_t least_messages = least_message_height(), least_mines = least_mine_height();
  int16_t messages = larger(least_messages, (int16_t)g_style1_height), mines = larger(least_mines, (int16_t)g_style1_height2);
  g_style1_height = (uint16_t)messages;
  g_style1_height2 = (uint16_t)mines;
  if ((int16_t)(g_client_height - mines - messages - 2 * DIVIDER) < LEAST_PLANET) {
    int16_t together = (int16_t)(mines + messages), room = (int16_t)(g_client_height - (LEAST_PLANET + 2 * DIVIDER));
    messages = MulDiv(room, messages, together);
    mines = MulDiv(room, mines, together);
    if (least_messages > messages) {
      mines = (int16_t)(mines + messages - least_messages);
      messages = least_messages;
    } else if (least_mines > mines) {
      messages = (int16_t)(messages + mines - least_mines);
      mines = least_mines;
    }
  }
  g_divider_y1 = (uint16_t)(g_client_height - mines - messages - 2 * DIVIDER);
  g_divider_y2 = (uint16_t)(g_divider_y1 + messages + DIVIDER);
  if (g_hwnd_map == 0) return;
  int16_t right = (int16_t)(g_divider_x + DIVIDER), right_width = (int16_t)(g_client_width - g_divider_x - DIVIDER), left_width = (int16_t)g_divider_x;
  int16_t top = place_toolbar(right, right_width);
  move_pane(g_hwnd_map, right, top, right_width, (int16_t)(g_client_height - top));
  move_pane(g_hwnd_top_left_panel_maybe, 0, 0, left_width, (int16_t)g_divider_y1);
  move_pane(g_hwnd_message_window, 0, (int16_t)(g_divider_y1 + DIVIDER), left_width, messages);
  move_pane(g_hwnd_info_panel, 0, (int16_t)(g_divider_y2 + DIVIDER), left_width, mines);
}

/* The mines are below the map, the messages below the planet. */
static void place_small_layout(void) {
  enum { LEAST_MAP = 200, LEAST_TOP = 100 };
  place_vertical_divider((int16_t)g_style2_width, LEAST_MAP);
  int16_t messages = larger(least_message_height(), (int16_t)g_style2_height), mines = larger(least_mine_height(), (int16_t)g_style2_height2);
  g_style2_height = (uint16_t)messages;
  g_style2_height2 = (uint16_t)mines;
  if ((int16_t)(g_client_height - messages - DIVIDER) < LEAST_TOP) messages = (int16_t)(g_client_height - (LEAST_TOP + DIVIDER));
  if ((int16_t)(g_client_height - mines - DIVIDER) < LEAST_TOP) mines = (int16_t)(g_client_height - (LEAST_TOP + DIVIDER));
  g_divider_y1 = (uint16_t)(g_client_height - messages - DIVIDER);
  g_divider_y2 = (uint16_t)(g_client_height - mines - DIVIDER);
  if (g_hwnd_map == 0) return;
  int16_t right = (int16_t)(g_divider_x + DIVIDER), right_width = (int16_t)(g_client_width - g_divider_x - DIVIDER), left_width = (int16_t)g_divider_x;
  int16_t top = place_toolbar(0, (int16_t)g_client_width);
  move_pane(g_hwnd_map, right, top, right_width, (int16_t)(g_divider_y2 - top));
  move_pane(g_hwnd_top_left_panel_maybe, 0, top, left_width, (int16_t)(g_divider_y1 - top));
  move_pane(g_hwnd_message_window, 0, (int16_t)(g_divider_y1 + DIVIDER), left_width, messages);
  move_pane(g_hwnd_info_panel, right, (int16_t)(g_divider_y2 + DIVIDER), right_width, mines);
}

/* layout_panels: put the panes of the main window in their places, and check the layout in the menu.
 * Tag: 4:0x5d98 FUN_1018_5d98, FAR CDECL (); no result. */
DECOMP(4, 0x5d98, layout_panels, FAR_CDECL)
void layout_panels(void)
{
  enum { FRAME = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_main_window != 0 && IsIconic(g_main_window) == 0) {
    if (has_pane_below_map()) place_small_layout();
    else place_large_layout();
    uint16_t menu = GetSubMenu(view_menu(), VIEW_LAYOUT);
    for (uint16_t id = IDM_VIEW_LAYOUT_LARGE; id <= IDM_VIEW_LAYOUT_SMALL; id++) {
      CheckMenuItem(menu, id, (uint16_t)(id - g_panel_layout_mode) == IDM_VIEW_LAYOUT_LARGE ? MF_CHECKED : 0);
    }
  }
  FRAME_LEAVE();
}

/* ---- dragging the dividers ---- */

enum { BAR = 6 /* a divider is 8 pixels wide, the bar that is dragged goes from 1 to 6 */ };
static void invert(uint16_t dc, uint16_t x, uint16_t y, uint16_t width, uint16_t height) {
  PatBlt(dc, (int16_t)x, (int16_t)y, (int16_t)width, (int16_t)height, PATINVERT);
}
static void invert_vertical_bar(uint16_t dc, uint16_t x) { invert(dc, (uint16_t)(x + 1), 0, BAR, g_client_height); }
/* The bar at the left, below the planet or the messages. */
static void invert_left_bar(uint16_t dc, uint16_t divider_x, uint16_t y) { invert(dc, 0, (uint16_t)(y + 1), (uint16_t)(divider_x + 1), BAR); }
/* The bar at the second horizontal divider: at the left in the large layout, else below the map. */
static void invert_lower_bar(uint16_t dc, uint16_t divider_x, uint16_t y, bool at_left) {
  if (at_left) invert_left_bar(dc, divider_x, y);
  else invert(dc, (uint16_t)(divider_x + BAR + 1), (uint16_t)(y + 1), (uint16_t)(g_client_width - divider_x - (BAR + 1)), BAR);
}

/* How far the vertical divider may move to the side. */
static uint16_t limit_dx(uint16_t dx, int16_t least_map) {
  if ((int16_t)(dx + g_divider_x) < LEFT_LEAST) dx = (uint16_t)(LEFT_LEAST - g_divider_x);
  if ((int16_t)(g_client_width - dx - g_divider_x) < least_map) dx = (uint16_t)(g_client_width - g_divider_x - least_map);
  if ((int16_t)(dx + g_divider_x) > LEFT_MOST) dx = (uint16_t)(LEFT_MOST - g_divider_x);
  return dx;
}
/* How far the horizontal dividers may move up or down. */
static uint16_t limit_dy(uint16_t dy, uint16_t dividers) {
  enum { LEAST_PLANET = 50, LEAST_TOP = 100 };
  bool below = has_pane_below_map();
  uint16_t messages = (uint16_t)((below ? g_client_height : g_divider_y2) - g_divider_y1 - DIVIDER);
  if ((dividers & DIVIDER_Y1) != 0) {
    int16_t least_planet = below ? LEAST_TOP : LEAST_PLANET;
    if ((int16_t)(dy + g_divider_y1) < least_planet) dy = (uint16_t)(least_planet - g_divider_y1);
    else if ((int16_t)(messages - dy) < least_message_height()) dy = (uint16_t)(messages - least_message_height());
  }
  if ((dividers & DIVIDER_Y2) != 0) {
    /* What is above the divider: the map, or the messages. For the map the original turns the sign of the limit round. */
    uint16_t above = below ? g_divider_y2 : messages;
    int16_t least_above = below ? LEAST_TOP : least_message_height();
    if ((int16_t)(above + dy) < least_above) dy = (uint16_t)(below ? above - least_above : least_above - above);
    else if ((int16_t)(g_client_height - dy - g_divider_y2 - DIVIDER) < least_mine_height())
      dy = (uint16_t)(g_client_height - least_mine_height() - g_divider_y2 - DIVIDER);
  }
  return dy;
}
/* Take the vertical bar from where it was, `moved` pixels to the left, and draw it at x. When the two places overlap only the edges change. */
static void move_vertical_bar(uint16_t dc, uint16_t x, int16_t moved) {
  if (moved == 0) return;
  if (abs16(moved) >= BAR) {
    invert_vertical_bar(dc, (uint16_t)(x - moved));
    invert_vertical_bar(dc, x);
    return;
  }
  uint16_t left = (uint16_t)((moved > 0 ? x - moved : x) + 1), width = (uint16_t)abs16(moved);
  invert(dc, left, 0, width, g_client_height);
  invert(dc, (uint16_t)(left + BAR), 0, width, g_client_height);
}

/* drag_divider_bars: draw the bars of the dividers that are dragged, inverted, and take the old ones away.
 * Tag: 4:0x143a FUN_1018_143a, FAR CDECL (dc, DIVIDER_* bits, dx, dy: how far the mouse has moved since the start, last: near pointer to how far it
 * has moved since the last call, or 0); DX:AX = dy and dx, as far as the limits allow. */
DECOMP(4, 0x143a, drag_divider_bars, FAR_CDECL)
uint32_t drag_divider_bars(uint16_t hdc, uint16_t dividers, uint16_t dx, uint16_t dy, uint16_t last)
{
  enum { FRAME = 20, LEAST_MAP = 100, LEAST_MAP_SMALL = 200 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t old_dx = 0;
  if (last != 0) {
    old_dx = (uint16_t)(dx - (uint16_t)NEAR_AT(PointUA, last).x);
    if (dividers != DIVIDER_X) CALL(drag_divider_bars, hdc, dividers, old_dx, (uint16_t)(dy - (uint16_t)NEAR_AT(PointUA, last).y), 0);
  }
  int16_t least_map = has_pane_below_map() ? LEAST_MAP_SMALL : LEAST_MAP;
  dx = limit_dx(dx, least_map);
  dy = limit_dy(dy, dividers);
  bool is_large = g_panel_layout_mode == LAYOUT_LARGE;
  uint16_t x = (uint16_t)(dx + g_divider_x);
  switch (dividers) {
    case DIVIDER_Y1:
      dx = 0;
      invert_left_bar(hdc, g_divider_x, (uint16_t)(dy + g_divider_y1));
      break;
    case DIVIDER_X | DIVIDER_Y1:
      invert_vertical_bar(hdc, x);
      invert_left_bar(hdc, x, (uint16_t)(dy + g_divider_y1));
      break;
    case DIVIDER_Y2:
      dx = 0;
      invert_lower_bar(hdc, g_divider_x, (uint16_t)(dy + g_divider_y2), is_large);
      break;
    case DIVIDER_X | DIVIDER_Y2:
      invert_vertical_bar(hdc, x);
      invert_lower_bar(hdc, x, (uint16_t)(dy + g_divider_y2), is_large);
      break;
    case DIVIDER_X | DIVIDER_Y1 | DIVIDER_Y2:
      invert_vertical_bar(hdc, x);
      invert_left_bar(hdc, x, (uint16_t)(dy + g_divider_y1));
      invert_lower_bar(hdc, x, (uint16_t)(dy + g_divider_y2), false);
      break;
    default:
      dy = 0;
      if (last != 0) move_vertical_bar(hdc, x, (int16_t)(dx - limit_dx(old_dx, least_map)));
      else invert_vertical_bar(hdc, x);
      break;
  }
  FRAME_LEAVE();
  return (uint32_t)dy << 16 | dx;
}

/* Let the player drag the dividers at a point, until the button is up, and keep the new sizes of the panes. */
static void drag_dividers(uint16_t hwnd, uint32_t point) {
  enum { MOUSE_AT = -10, DIVIDERS_AT = -6, STEP_AT = -30 };
  BP_LOCAL(uint32_ua, MOUSE_AT) = point;
  if (CALL16(hit_test_dividers, ARG32(point), bp_near(DIVIDERS_AT)) == 0) return;
  uint16_t dividers = BP_LOCAL(uint16_ua, DIVIDERS_AT);
  uint16_t dc = GetDC(hwnd);
  uint16_t old_brush = SelectObject(dc, g_brush_divider_drag);
  CALL(drag_divider_bars, dc, dividers, 0, 0, 0);
  PointUA start = BP_LOCAL(PointUA, MOUSE_AT), last = start;
  uint16_t dx = 0, dy = 0;
  uint32_t moved = 0;
  SetCapture(hwnd);
  while (CALL16(left_button_down, bp_near(MOUSE_AT)) != 0) {
    PointUA mouse = BP_LOCAL(PointUA, MOUSE_AT);
    if (mouse.x == last.x && mouse.y == last.y) continue;
    dx = (uint16_t)(mouse.x - start.x);
    dy = (uint16_t)(mouse.y - start.y);
    BP_LOCAL(PointUA, STEP_AT).x = (int16_t)(mouse.x - last.x);
    BP_LOCAL(PointUA, STEP_AT).y = (int16_t)(mouse.y - last.y);
    moved = CALL(drag_divider_bars, dc, dividers, dx, dy, bp_near(STEP_AT));
    last = mouse;
  }
  CALL(drag_divider_bars, dc, dividers, dx, dy, 0);
  ReleaseCapture();
  SelectObject(dc, old_brush);
  ReleaseDC(hwnd, dc);
  if (moved == 0) return;

  bool is_large = g_panel_layout_mode == LAYOUT_LARGE;
  uint16_t moved_x = (uint16_t)moved, moved_y = (uint16_t)(moved >> 16);
  if ((dividers & DIVIDER_X) != 0) {
    if (is_large) g_style1_width = (uint16_t)(moved_x + g_divider_x);
    else g_style2_width = (uint16_t)(moved_x + g_divider_x);
  }
  if ((dividers & DIVIDER_Y1) != 0) {
    if (is_large) g_style1_height = (uint16_t)(g_divider_y2 - moved_y - g_divider_y1 - DIVIDER);
    else g_style2_height = (uint16_t)(g_client_height - moved_y - g_divider_y1 - DIVIDER);
  }
  if ((dividers & DIVIDER_Y2) != 0) {
    uint16_t mines = (uint16_t)(g_client_height - moved_y - g_divider_y2 - DIVIDER);
    if (is_large) {
      g_style1_height = (uint16_t)(moved_y - g_divider_y1 + g_divider_y2 - DIVIDER);
      g_style1_height2 = mines;
    } else {
      g_style2_height2 = mines;
    }
  }
  repaint(hwnd);
  CALL(layout_panels);
}

/* ---- the main window ---- */

static uint16_t player_icon(void) { return g_timer_id == 0 ? g_icon_idle : g_icon_host_timer_running; }
/* A line of the frame around the panes, with the brush that is selected. */
static void line(uint16_t dc, uint16_t x, uint16_t y, uint16_t width, uint16_t height) { fill_box(dc, (int16_t)x, (int16_t)y, (int16_t)width, (int16_t)height); }

/* The dividers between the panes: a dark line of two pixels and a light one of one pixel each. */
static void paint_dividers(uint16_t dc) {
  const uint16_t x = g_divider_x, y1 = g_divider_y1, y2 = g_divider_y2, width = g_client_width, height = g_client_height;
  const uint16_t dark_x = (uint16_t)(x + 5), light_x = (uint16_t)(x + 1), to_dark = (uint16_t)(x + 2), y1_end = (uint16_t)(y1 + 6), y2_end = (uint16_t)(y2 + 6);
  const uint16_t top = (g_ui_flags_d_maybe & UID_TOOLBAR) != 0 ? TOOLBAR_HEIGHT : 0;
  if (!has_pane_below_map()) {
    line(dc, dark_x, 0, 2, height);
    line(dc, 0, (uint16_t)(y1 + 5), to_dark, 2);
    line(dc, 0, (uint16_t)(y2 + 5), to_dark, 2);
    SelectObject(dc, g_brush_btnhighlight);
    line(dc, light_x, 0, 1, (uint16_t)(y1 + 2));
    line(dc, 0, (uint16_t)(y1 + 1), light_x, 1);
    line(dc, light_x, y1_end, 1, (uint16_t)(y2 - y1 - 4));
    line(dc, 0, (uint16_t)(y2 + 1), light_x, 1);
    line(dc, light_x, y2_end, 1, (uint16_t)(height - y2 - 6));
  } else {
    line(dc, dark_x, top, 2, (uint16_t)(y2 - top + 2));
    line(dc, 0, (uint16_t)(y1 + 5), to_dark, 2);
    line(dc, dark_x, (uint16_t)(y2 + 5), (uint16_t)(width - x - 5), 2);
    line(dc, dark_x, y2_end, 2, (uint16_t)(height - y2 - 5));
    SelectObject(dc, g_brush_btnhighlight);
    line(dc, light_x, top, 1, (uint16_t)(y1 - top + 2));
    line(dc, 0, (uint16_t)(y1 + 1), light_x, 1);
    line(dc, light_x, y1_end, 1, (uint16_t)(height - y1 - 6));
    line(dc, (uint16_t)(x + 6), (uint16_t)(y2 + 1), (uint16_t)(width - x - 6), 1);
  }
}

static void set_up_main_window(uint16_t hwnd) {
  enum { METRICS_AT = -34, HEADER_MARGIN = 12 };
  uint16_t dc = GetDC(hwnd);
  CALL(create_fonts, dc);
  GetTextMetrics(dc, bp_far(METRICS_AT));
  g_text_metrics_height = BP_LOCAL(uint16_ua, METRICS_AT);
  g_panel_header_height_maybe = (uint16_t)((g_text_line_height + HEADER_MARGIN) * 2);
  ReleaseDC(hwnd, dc);
  CALL(lay_out_tiles);
  CALL(set_compact_pane, g_panel_layout_mode == LAYOUT_SMALL);
}

static void quit(void) {
  if ((g_ui_flags_c_maybe & UIC_EXIT_WINDOWS) == 0) PostQuitMessage((int16_t)g_quit_exit_code);
  else ExitWindows((uint32_t)(int16_t)g_quit_exit_code, 0);
}

static void paint_main_window(uint16_t hwnd) {
  enum { ICON_PAINT_AT = -34, PAINT_AT = -36, ICON_MARGIN = 2 };
  if (IsIconic(hwnd) != 0) {
    uint16_t dc = BeginPaint(hwnd, bp_far(ICON_PAINT_AT));
    DrawIcon(dc, ICON_MARGIN, ICON_MARGIN, !has_player() && g_game_id != 0 ? g_icon_no_player : player_icon());
    EndPaint(hwnd, bp_far(ICON_PAINT_AT));
    return;
  }
  uint16_t dc = BeginPaint(hwnd, bp_far(PAINT_AT));
  uint16_t old_brush = SelectObject(dc, g_brush_btnshadow);
  paint_dividers(dc);
  SelectObject(dc, old_brush);
  EndPaint(hwnd, bp_far(PAINT_AT));
}

/* The background without the place of the map; the icon stands on the colour of the desktop. True when the message is answered with 1. */
static bool erase_main_window(uint16_t hwnd, uint16_t dc) {
  enum { MAP_AT = -8, CLIENT_AT = -16, POINTS_OF_RECT = 2 };
  if (IsIconic(hwnd) != 0) {
    GetClientRect(hwnd, bp_far(MAP_AT));
    FillRect(dc, bp_far(MAP_AT), g_brush_background);
    return false;
  }
  GetClientRect(hwnd, bp_far(CLIENT_AT));
  if (g_hwnd_map != 0) {
    GetClientRect(g_hwnd_map, bp_far(MAP_AT));
    MapWindowPoints(g_hwnd_map, hwnd, bp_far(MAP_AT), POINTS_OF_RECT);
    RectUA map = BP_LOCAL(RectUA, MAP_AT);
    ExcludeClipRect(dc, map.left, map.top, map.right, map.bottom);
  }
  FillRect(dc, bp_far(CLIENT_AT), g_brush_btnface);
  return true;
}

/* The cursor over a divider. */
static bool set_divider_cursor(uint16_t hwnd) {
  enum { MOUSE_AT = -4, CLIENT_AT = -12 };
  if (IsIconic(hwnd) != 0) return false;
  GetCursorPos(bp_far(MOUSE_AT));
  ScreenToClient(g_main_window, bp_far(MOUSE_AT));
  GetClientRect(hwnd, bp_far(CLIENT_AT));
  uint32_t mouse = BP_LOCAL(uint32_ua, MOUSE_AT);
  if (PtInRect(bp_far(CLIENT_AT), mouse) == 0) return false;
  uint16_t cursor = CALL16(hit_test_dividers, ARG32(mouse), 0);
  if (cursor == 0) return false;
  SetCursor(cursor);
  return true;
}

/* A key: + and - zoom the map or go through the messages, F and Q belong to the selected thing, N and P go to the next and the previous one. */
static void type_character(uint16_t key, uint32_t lParam) {
  bool plus_or_minus = key == '-' || key == '+';
  if (g_hwnd_map != 0 && plus_or_minus) {
    SendMessage(g_hwnd_map, WM_CHAR, key, lParam);
  } else if (g_hwnd_message_window != 0 && (plus_or_minus || key == '\r')) {
    SendMessage(g_hwnd_message_window, WM_CHAR, key, lParam);
  } else if (g_hwnd_top_left_panel_maybe != 0 && (key == 'f' || key == 'F')) {
    SendMessage(g_hwnd_top_left_panel_maybe, WM_CHAR, key, lParam);
  } else if (g_hwnd_top_left_panel_maybe != 0 && g_selection_kind_maybe == KIND_PLANET && (key == 'q' || key == 'Q')) {
    CALL(production_dialog, 0);
  } else if ((g_selection_kind_maybe & (KIND_PLANET | KIND_FLEET)) != 0) {
    uint16_t step = 0, id = 0;
    if (key == 'n') step = 1;
    else if (key == 'p') step = (uint16_t)-1;
    else if ((key == 'N' || key == 'P') && g_selection_kind_maybe == KIND_PLANET) id = CALL16(neighbour_with_dock, g_cursor_planet_maybe, key == 'N');
    else if (key == 'N') step = 1;
    else if (key == 'P') step = (uint16_t)-1;
    else if ((key == 'r' || key == 'R') && g_selection_kind_maybe == KIND_FLEET)
      CALL(fleet_pane_command, g_hwnd_top_left_panel_maybe, 0, g_pane_buttons[PANE_RENAME], 0);
    if (step == 0 && id == 0) return;
    if (g_selection_kind_maybe == KIND_FLEET) CALL(show_fleet, step, id);
    else CALL(show_planet, step, id);
  }
}

static void load_new_turn(int16_t extension_at) {
  if (open_turn_of(g_current_player, extension_at)) CALL(update_caption_and_panels);
  else say_turn_cannot_be_opened();
}
static void post_wait_command(void) { PostMessage(g_main_window, WM_COMMAND, IDM_TURN_WAIT, 0); }

/* The icon becomes a window again: stop waiting, and load the new turn or take back the one that was turned in, if the player wants that. True when the
 * window stays an icon. */
static bool restore_main_window(uint16_t hwnd) {
  enum { EXTENSION_AT = -4, LOAD_NEW_TURN = 693, UNSUBMIT = 394, IS_BEING_GENERATED = 395, MAP_START = 1000 };
  bool waited = g_timer_id != 0;
  if (waited) {
    KillTimer(0, g_timer_id);
    g_timer_id = 0;
    CALL(update_caption_and_panels);
  }
  if (has_player() && CALL16(has_newer_turn, g_current_player) != 0) {
    uint16_t answer = IDYES;
    if (waited) CALL(show_message, NEW_TURN_IS_THERE, MB_ICONASTERISK);
    else answer = CALL16(show_message, LOAD_NEW_TURN, YES_NO_OR_CANCEL);
    if (answer == IDYES) {
      load_new_turn(EXTENSION_AT);
    } else if (answer == IDCANCEL) {
      if (waited) post_wait_command();
      else PostMessage(g_main_window, WM_SYSCOMMAND, SC_MINIMIZE, 0);
      return true;
    }
    send_game_loaded();
    return false;
  }
  if (!waited) return false;
  if (g_timer_state == TIMER_HOST) {
    PostMessage(hwnd, MSG_HOST_MODE, 0, 0);
    return false;
  }
  if (g_timer_state == TIMER_WAIT_FOR_TURN) {
    uint16_t answer = CALL16(show_message, UNSUBMIT, YES_NO_OR_CANCEL);
    if (answer == IDYES && CALL16(change_file_mark, ORDERS_FILE, g_current_player, MARK_TURNED_IN, 0) == 0) {
      CALL(show_message, IS_BEING_GENERATED, MB_ICONHAND);
      load_new_turn(EXTENSION_AT);
    }
    if (answer == IDCANCEL) {
      post_wait_command();
      return true;
    }
  }
  send_game_loaded();
  PointUA place = NEAR_AT(PointUA, DS_GOTO_PLACE);
  if (place.x > MAP_START && place.y > MAP_START) CALL(scroll_map_to, (uint16_t)place.x, (uint16_t)place.y, 1);
  return false;
}

/* The palette was lost or another window took it: true when colours changed. */
static bool realize_palette(uint16_t hwnd, uint16_t palette) {
  uint16_t dc = GetDC(hwnd);
  uint16_t old_palette = SelectPalette(dc, palette, 0);
  uint16_t changed = RealizePalette(dc);
  SelectPalette(dc, old_palette, 0);
  ReleaseDC(hwnd, dc);
  if (changed == 0) return false;
  repaint(hwnd);
  return true;
}

/* ---- the start of the program ---- */

static bool has_more_files(void) { return starts_with(STARTUP_BATCH) && g_file_text_end > g_file_text_ptr; }
/* Take the next name from the text with the names of the games: a line of its own. */
static void take_next_file_name(void) {
  CALL(close_game);
  uint16_t to = DS_GAME_FILE_NAME;
  for (;;) {
    uint8_t c = *FAR_REC(uint8_t, g_file_text_ptr_segment_maybe, g_file_text_ptr);
    if (c == '\n' || (g_file_text_end == g_file_text_ptr && g_file_text_end_segment_maybe == g_file_text_ptr_segment_maybe)) break;
    NEAR_AT(uint8_t, to++) = c;
    g_file_text_ptr++;
  }
  g_file_text_ptr++;
  NEAR_AT(uint8_t, to - 1) = 0; /* over the carriage return */
  STARTUP_OPTIONS |= STARTUP_OPEN_FILE;
}
/* Generate the turns that the command line asks for, for each of its games. True when the last one is not complete and is to be opened, false when the
 * program is to end. */
static bool generate_turns_of_command_line(void) {
  for (;;) {
    bool is_complete = !(starts_with(STARTUP_WAIT) || starts_with(STARTUP_WHEN_COMPLETE)) || CALL16(refresh_turn_states_as_host) == 0;
    if (is_complete) make_turn();
    else if (!starts_with(STARTUP_WHEN_COMPLETE)) return true;
    if (has_more_files()) {
      take_next_file_name();
    } else {
      if (!is_complete || g_cmdline_turn_count == 0) return false;
      g_cmdline_turn_count--;
    }
  }
}

/* Ask for the serial number when there is none, or when it was entered on another computer. Without one the program ends. */
static void check_registration(void) {
  enum { SERIAL_AT = -4 };
  if (g_serial_number != 0 && memcmp(g_serial_computer_id, g_computer_id, COMPUTER_ID_SIZE) == 0) return;
  g_msgdlg_text_index = g_serial_number != 0;
  bool stays = false;
  if (run_dialog((uint32_t)FN_MSGDLG, IDD_SERIAL, g_start_window != 0 ? g_start_window : g_main_window) == 0) {
    g_serial_number = 0;
  } else if (CALL16(check_registration_key, DS_TEXT_BUFFER, bp_near(SERIAL_AT)) != 0) {
    g_serial_number = BP_LOCAL(uint32_ua, SERIAL_AT);
    memcpy(g_serial_computer_id, g_computer_id, COMPUTER_ID_SIZE);
    stays = true;
  } else {
    stays = g_serial_number != 0;
  }
  if (!stays) {
    memcpy(g_serial_computer_id, g_computer_id, COMPUTER_ID_SIZE);
    PostQuitMessage((int16_t)g_quit_exit_code);
  }
  CALL(save_settings);
}

/* Do what the command line asks for with the file it names. */
enum StartResult { SHOW_TITLE, SHOW_GAME, QUIT };
static enum StartResult start_with_file(uint16_t hwnd) {
  enum { DUMPS = STARTUP_DUMP_FLEETS | STARTUP_DUMP_PLANETS | STARTUP_DUMP_UNIVERSE };
  STARTUP_OPTIONS &= (uint16_t)~STARTUP_HAS_FILE;
  if (starts_with(STARTUP_CREATE_GAME)) {
    if (g_serial_number != 0) CALL(create_game_from_definition, DS_GAME_FILE_NAME);
    return QUIT;
  }
  if (starts_with(STARTUP_GENERATE) && !generate_turns_of_command_line()) return QUIT;
  CALL(frame_on_command, hwnd, IDM_FILE_OPEN);
  if (starts_with(STARTUP_WHEN_COMPLETE)) return QUIT;
  if (starts_with(STARTUP_GENERATE)) return SHOW_GAME;
  if (g_game_id == 0) return SHOW_TITLE;
  if (has_player() && starts_with(DUMPS)) {
    if (starts_with(STARTUP_DUMP_UNIVERSE)) PostMessage(g_main_window, WM_COMMAND, IDM_DUMP_UNIVERSE, 0);
    if (starts_with(STARTUP_DUMP_PLANETS)) PostMessage(g_main_window, WM_COMMAND, IDM_DUMP_PLANET, 0);
    if (starts_with(STARTUP_DUMP_FLEETS)) PostMessage(g_main_window, WM_COMMAND, IDM_DUMP_FLEET, 0);
    return QUIT;
  }
  ShowWindow(g_main_window, SW_SHOW);
  CALL(update_main_menu, 0);
  PostMessage(g_main_window, WM_COMMAND, CMD_GAME_LOADED, 0);
  if (starts_with(STARTUP_WAIT)) {
    STARTUP_OPTIONS &= (uint16_t)~STARTUP_WAIT;
    CALL(frame_on_command, hwnd, IDM_TURN_WAIT);
  }
  return SHOW_GAME;
}
static void start_program(uint16_t hwnd) {
  g_current_player = NO_PLAYER;
  enum StartResult result = starts_with(STARTUP_HAS_FILE) ? start_with_file(hwnd) : SHOW_TITLE;
  if (result == QUIT) {
    quit();
    return;
  }
  if (result == SHOW_TITLE) {
    if (g_start_window == 0) open_title_window(DS_FIRST_TITLE);
    STARTUP_OPTIONS &= (uint16_t)~STARTUP_OPEN_FILE;
    CALL(close_game);
  }
  check_registration();
}

/* The tutorial starts its year again, or, with play, does what the player had to do. */
static void restart_tutorial_year(bool play) {
  enum { YEAR_DONE = 8, GAME_PLAYS = 2 };
  CALL(show_tutorial_window, 0);
  g_unsaved_changes = 0;
  CALL(close_game);
  uint16_t was_running = g_computer_turns_running;
  g_computer_turns_running = 1;
  g_ui_flags_c_maybe |= UIC_LEAVE_ORDERS;
  bool loaded = CALL16(load_game, DS_GAME_FILE_NAME, DS_FIRST_TURN) != 0;
  g_ui_flags_c_maybe &= (uint8_t)~UIC_LEAVE_ORDERS;
  g_computer_turns_running = was_running;
  if (!loaded) return;
  g_current_player = 0;
  if (play) {
    g_ui_flags_a_maybe |= UIA_MAKING_TURNS;
    PRINT(ds_far(DS_TEXT_BUFFER), ds_far(DSSTR_X1), ARG32(ds_far(DS_GAME_FILE_NAME)));
    if (CALL16(load_orders, DS_TEXT_BUFFER) != 0) CALL(replay_orders);
    g_ui_flags_a_maybe &= (uint8_t)~UIA_MAKING_TURNS;
  }
  CALL(update_caption_and_panels);
  send_game_loaded();
  if (play) SendMessage(g_hwnd_message_window, WM_KEYDOWN, VK_END, 0);
  g_tutorial_step = 0;
  g_tutorial_flags &= (uint8_t)~YEAR_DONE;
  g_tutorial_flags_high = with_bits(g_tutorial_flags_high, GAME_PLAYS, play);
  CALL(next_tutorial_step);
}

/* FRAMEWNDPROC: the window procedure of the main window.
 * Tag: 4:0x0528 FRAMEWNDPROC, FAR PASCAL (window, message, wParam, lParam: dword); DX:AX = the answer.
 * The game itself sends MSG_START, MSG_HOST_MODE and, from the tutorial, MSG_RESTART_YEAR. */
DECOMP(4, 0x0528, FRAMEWNDPROC, FAR_PASCAL)
uint32_t FRAMEWNDPROC(uint16_t hwnd, uint16_t msg, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 36, SYSTEM_COMMAND_MASK = 65520, LEAST_WIDTH = 520, LEAST_HEIGHT = 380, ORDER_SEEN = 4, PLAY_THE_YEAR = 2506 };
  FRAME_ENTER_REGS(FRAME, 2);
  bool is_answered = true;
  uint32_t answer = 0;
  switch (msg) {
    case WM_CREATE:
      set_up_main_window(hwnd);
      break;
    case WM_DESTROY:
      if (g_timer_id != 0) KillTimer(0, g_timer_id);
      CALL(save_settings);
      g_timer_id = 0;
      if ((g_ui_flags_a_maybe & UIA_HOSTING) != 0) CALL(change_file_mark, HOST_FILE, PLAYER_INDEX_HOST, MARK_IN_USE, 0);
      CALL(close_game);
      quit();
      break;
    case WM_SIZE:
      is_answered = wParam == SIZE_MAXIMIZED || wParam == SIZE_RESTORED;
      if (is_answered) {
        g_client_width = (uint16_t)lParam;
        g_client_height = (uint16_t)(lParam >> 16);
        CALL(layout_panels);
      }
      break;
    case WM_ACTIVATE:
      break;
    case WM_PAINT:
      paint_main_window(hwnd);
      break;
    case WM_CLOSE:
      DestroyWindow(hwnd);
      break;
    case WM_ERASEBKGND:
      answer = erase_main_window(hwnd, wParam);
      break;
    case WM_SYSCOLORCHANGE:
    case WM_WININICHANGE:
      CALL(update_system_colors);
      break;
    case WM_SETCURSOR:
      answer = is_answered = set_divider_cursor(hwnd);
      break;
    case WM_GETMINMAXINFO:
      FAR_AT(MINMAXINFO16, lParam)->ptMinTrackSize = (POINT16){LEAST_WIDTH, LEAST_HEIGHT};
      break;
    case WM_QUERYDRAGICON:
      answer = has_player() ? player_icon() : g_icon_no_player;
      break;
    case WM_CHAR:
      type_character(wParam, lParam);
      break;
    case WM_COMMAND:
      CALL(frame_on_command, hwnd, wParam);
      break;
    case WM_SYSCOMMAND:
      is_answered = ((wParam & SYSTEM_COMMAND_MASK) == SC_MAXIMIZE || (wParam & SYSTEM_COMMAND_MASK) == SC_RESTORE) && restore_main_window(hwnd);
      answer = is_answered;
      break;
    case WM_INITMENU:
      CALL(update_main_menu, wParam);
      break;
    case WM_ENTERIDLE:
      if (is_tutorial() && (g_tutorial_flags & ORDER_SEEN) != 0) CALL(next_tutorial_step);
      break;
    case WM_LBUTTONDOWN:
      drag_dividers(hwnd, lParam);
      break;
    case WM_PALETTECHANGED:
    case WM_QUERYNEWPALETTE:
      if (msg == WM_PALETTECHANGED && wParam == hwnd) break;
      if (g_start_window != 0) answer = SendMessage(g_start_window, msg, wParam, lParam);
      else answer = realize_palette(hwnd, g_palette);
      break;
    case MSG_START:
      start_program(hwnd);
      break;
    case MSG_HOST_MODE:
      CALL(run_host_mode);
      answer = 1;
      break;
    case MSG_RESTART_YEAR:
      restart_tutorial_year(wParam == PLAY_THE_YEAR);
      break;
    default:
      is_answered = false;
  }
  if (!is_answered) answer = DefWindowProc(hwnd, msg, wParam, lParam);
  FRAME_LEAVE();
  return answer;
}

/* ---- the commands of the menu, the toolbar and the keys ---- */

/* The commands that are not in the menu; the names of the others are in src/stars.h. Many commands have a second number for a key or a button. */
enum {
  CMD_SCORE = 96, CMD_DELETE_WAYPOINT_BACK = 103 /* and select the one before */, CMD_DELETE_WAYPOINT = 104, CMD_GENERATE = 108, CMD_OPEN = 109, CMD_NEW = 110,
  CMD_SAVE = 111, CMD_RESEARCH = 135, CMD_TECH_BROWSER = 136, CMD_SHIP_DESIGN = 137, CMD_HELP = 138, CMD_RACE = 157, CMD_GAME_PARAMS = 159,
  CMD_TITLE_BUTTON_FIRST = 250, CMD_TITLE_BUTTON_LAST = 253, CMD_SAVE_SUBMIT = 1064, CMD_RELATIONS = 2009, CMD_WAIT = 2010, CMD_BATTLE_PLANS = 2011,
  CMD_NEXT_REPORT = 2302, CMD_HELP_SECOND_TOPIC = 2497, CMD_TUTORIAL = 2500, CMD_FIND = 4201
};
/* The places in the frame of frame_on_command that callees see. */
enum { EXTENSION_AT = -56, TIMER_INFO_AT = -22, NOW_AT = -8, MAP_RECT_AT = -80, RECENT_PATH_AT = -336 };

static void check_item(uint16_t menu, uint16_t id, bool on) { CheckMenuItem(menu, id, on ? MF_CHECKED : 0); }
/* The question whether to make several turns in a row. */
static bool may_force_turns(uint16_t caption) {
  PRINT_TEXT(FORCE_TURNS, g_turns_to_generate);
  return MessageBox(GetFocus(), ds_far(DS_TEXT_BUFFER), ds_far(caption), MB_TASKMODAL | MB_ICONEXCLAMATION | MB_YESNO) == IDYES;
}
static void show_loaded_turn(void) {
  CALL(update_caption_and_panels);
  send_game_loaded();
}
static void save_turn(uint16_t player) {
  CALL(save_orders, DS_GAME_FILE_NAME, player);
  CALL(write_history_file, player);
}

/* The turn has been generated while the player was still at it: load the new one. */
static void take_generated_turn(void) {
  enum { CHANGES_ARE_LOST = 695 };
  CALL(write_history_file, g_current_player);
  if (g_unsaved_changes != 0) {
    if (CALL16(show_message, CHANGES_ARE_LOST, MB_ICONEXCLAMATION | MB_OKCANCEL) == IDCANCEL) return;
  } else {
    CALL(show_message, NEW_TURN_IS_THERE, MB_ICONASTERISK);
  }
  uint16_t player = g_current_player;
  g_unsaved_changes = 0;
  if (open_turn_of(player, EXTENSION_AT)) show_loaded_turn();
  else say_turn_cannot_be_opened();
}

/* Turn in and wait for the next turn as an icon. */
static void wait_for_turn(void) {
  if (!has_planet_table() || !has_player() || is_for_one_person()) return;
  if (CALL16(has_newer_turn, g_current_player) != 0) {
    take_generated_turn();
    return;
  }
  g_ui_flags_a_maybe |= UIA_TURN_IN;
  save_turn(g_current_player);
  SetWindowText(g_main_window, ds_far(DS_WAITING));
  start_waiting(TIMER_WAIT_FOR_TURN);
}

struct TimerInfo { uint32_t size, since_start, this_vm; };
static uint32_t milliseconds(void) {
  TimerCount(bp_far(TIMER_INFO_AT));
  return BP_LOCAL(struct TimerInfo, TIMER_INFO_AT).since_start;
}
/* The tutorial does not generate its turns: they are in the program. The progress bar moves for half a second.
 * The bar starts at a place that depends on a word of the frame that was never set. */
static bool make_tutorial_turn(uint16_t player, uint16_t *cursor) {
  enum { LAST_YEAR = 35, SEED_A = 722, SEED_B = 18838, SHOWN_FOR = 500 };
  CALL(seed_random, SEED_A, SEED_B);
  CALL(write_history_file, player);
  bool written = CALL16(write_tutorial_file, (uint16_t)(g_current_turn + 1)) != 0;
  if (written && g_current_turn == LAST_YEAR) written = CALL16(write_tutorial_file, (uint16_t)(g_current_turn + 2)) != 0;
  if (!written) {
    CALL(show_message, g_file_error_code_maybe, MB_ICONHAND);
    return false;
  }
  copy_text(DS_TEXT_BUFFER, DS_GAME_FILE_NAME);
  add_text(DS_TEXT_BUFFER, DS_FIRST_ORDERS);
  CALL(crt_remove, DS_TEXT_BUFFER);
  CALL(set_game_changed, 0);
  CALL(open_progress_window);
  BP_LOCAL(struct TimerInfo, TIMER_INFO_AT).size = sizeof(struct TimerInfo);
  uint32_t start = milliseconds(), now;
  do {
    CALL(set_progress, (uint16_t)(2 * (BP_LOCAL(uint16_ua, NOW_AT) - (uint16_t)start)));
    now = milliseconds();
    BP_LOCAL(uint32_ua, NOW_AT) = now;
  } while (now >= start && start + SHOWN_FOR > now);
  *cursor = (uint16_t)(start >> 16); /* the original takes the cursor from a word that holds something else here */
  return true;
}

/* Generate turns on this computer, one or as many as the command says. Holding Shift and Control ends it. */
static uint16_t generate_turns_here(uint16_t player, bool several) {
  uint16_t cursor = SetCursor(LoadCursor(0, IDC_WAIT_ID));
  save_turn(player);
  for (;;) {
    CALL(open_progress_window);
    make_turn();
    if (!several) break;
    g_turns_to_generate--;
    if ((int16_t)g_turns_to_generate <= 0) break;
    CALL(close_progress_window);
    if (is_down(VK_SHIFT) && is_down(VK_CONTROL)) break;
  }
  g_turns_to_generate = 0;
  return cursor;
}

/* Generate the next turn, or, in a game with more people, wait for it. */
static void generate_command(uint16_t id) {
  enum { TASKS_LEFT = 486, YEAR_DONE = 8, GAME_PLAYS = 2, LAST_TUTORIAL_TURN = 35 };
  uint16_t player = g_current_player, cursor;
  g_turns_to_generate = id == IDM_TURNS_100 ? 100 : id == IDM_TURNS_1000 ? 1000 : id == IDM_TURNS_10 ? 10 : 0;
  bool several = g_turns_to_generate != 0;
  if (is_for_one_person() && several && !may_force_turns(DS_FORCE_CAPTION)) return;
  if (!has_player()) return;
  if (is_tutorial()) {
    CALL(next_tutorial_step);
    if ((g_tutorial_flags & YEAR_DONE) == 0) {
      CALL(show_message, TASKS_LEFT, MB_ICONHAND);
      return;
    }
    CALL(show_tutorial_window, 0);
  }
  if (is_tutorial() && g_current_turn <= LAST_TUTORIAL_TURN) {
    if (!make_tutorial_turn(player, &cursor)) return;
  } else {
    if (!is_for_one_person()) {
      wait_for_turn();
      return;
    }
    g_file_error_code_maybe = NO_FILE_ERROR;
    if (CALL16(file_has_mark, HOST_FILE, PLAYER_INDEX_HOST, MARK_IN_USE) != 0) {
      if (CALL16(is_bad_file_error, g_file_error_code_maybe) != 0) CALL(show_message, g_file_error_code_maybe, MB_ICONHAND);
      else if (CALL16(show_message, ALREADY_HOSTED, YES_OR_NO) == IDYES) wait_for_turn();
      return;
    }
    cursor = generate_turns_here(player, several);
  }
  CALL(close_game);
  print_int(bp_far(EXTENSION_AT), g_fmt_player_number, (uint16_t)(player + 1));
  if (CALL16(load_game, DS_GAME_FILE_NAME, bp_near(EXTENSION_AT)) == 0) {
    SetCursor(cursor);
    CALL(close_progress_window);
    say_turn_cannot_be_opened();
    return;
  }
  CALL(close_progress_window);
  g_current_player = player;
  show_loaded_turn();
  SetCursor(cursor);
  if (is_tutorial()) {
    g_tutorial_flags &= (uint8_t)~YEAR_DONE;
    g_tutorial_flags_high &= (uint8_t)~GAME_PLAYS;
    CALL(next_tutorial_step);
  }
}

static bool may_leave_tutorial(void) { return !is_tutorial() || CALL16(confirm_end_of_tutorial) != 0; }

static void open_command(uint16_t hwnd) {
  if (!may_leave_tutorial() || CALLS(open_game_file, hwnd, 0) <= 0) return;
  CALL(update_main_menu, 0);
  if (g_timer_id == 0) PostMessage(hwnd, WM_COMMAND, CMD_GAME_LOADED, 0);
  if ((g_game_flags & GAME_TUTORIAL) != 0 && g_current_player == 0) CALL(start_tutorial, 0);
}
static void show_only_title(void) {
  open_title_window(DS_CLOSED_TITLE);
  ShowWindow(g_main_window, SW_HIDE);
}
static void close_command(void) {
  if (!may_leave_tutorial()) return;
  CALL(save_settings);
  CALL(close_game);
  copy_text(DS_GAME_FILE_NAME, DS_TEXT_BUFFER); /* a file name that is no name of a game */
  set_selection_to_restore(0);
  g_ini_selection_id = 0;
  g_ini_player = NO_PLAYER;
  CALL(update_main_menu, 0);
  show_only_title();
}
static void save_command(bool turn_in) {
  enum { NO_GAME = 14 };
  if (g_hwnd_map == 0) {
    CALL(show_message, NO_GAME, MB_ICONHAND);
  } else if (!has_player()) {
    CALL(write_game_file, DS_GAME_FILE_NAME, g_current_player, 0);
  } else if (CALL16(has_newer_turn, g_current_player) != 0) {
    take_generated_turn();
  } else {
    g_ui_flags_a_maybe = with_bits(g_ui_flags_a_maybe, UIA_TURN_IN, turn_in);
    save_turn(g_current_player);
  }
}
/* Open one of the games that were played last. */
static void open_recent_game(uint16_t id) {
  enum { CANNOT_OPEN = 4 };
  if (g_recent_file_names == 0) return;
  uint32_t name = MK_FP(FP_SEG(g_recent_file_names), (uint16_t)(FP_OFF(g_recent_file_names) + (id - IDM_RECENT_GAME) * RECENT_NAME_SIZE));
  if (*FAR_AT(uint8_t, name) == 0) return;
  strcpy(LIN(bp_far(RECENT_PATH_AT)), LIN(name));
  uint16_t dot = CALL16(crt_strrchr, bp_near(RECENT_PATH_AT), '.');
  if (dot == 0) return;
  NEAR_AT(uint8_t, dot) = 0;
  CALL(close_game);
  if (CALL16(load_game, bp_near(RECENT_PATH_AT), (uint16_t)(dot + 1)) == 0) {
    CALL(show_message, CANNOT_OPEN, MB_ICONHAND);
    show_only_title();
  } else if (has_player()) {
    show_loaded_turn();
  } else {
    CALL(run_host_mode);
  }
}

static void design_command(void) {
  enum { WIDTH = 610, HEIGHT = 450 };
  if (g_hwnd_popup_capture_maybe != 0) SendMessage(g_hwnd_popup_capture_maybe, WM_RBUTTONUP, 0, 0);
  CALL(open_ship_designer, WIDTH, HEIGHT);
}
static void research_command(void) {
  if (run_dialog((uint32_t)FN_RESEARCHDLG, IDD_RESEARCH, g_main_window) == 0 || g_selection_kind_maybe != KIND_PLANET) return;
  if (g_list_data_ptr_maybe != 0) CALL(fill_production_list, g_production_list_box, ARG32(g_list_data_ptr_maybe), 0, 0);
  CALL(draw_pane, 0, PART_PRODUCTION | PART_STATUS);
}
static void password_command(void) {
  if (is_for_one_person() && (int32_t)g_player_password <= 0) return;
  if (CALL16(ask_password) != 0) run_dialog((uint32_t)FN_NEWPASSWORDDLG, IDD_CHANGE_PASSWORD, g_main_window);
}
static void layout_command(uint16_t layout) {
  g_panel_layout_mode = layout;
  repaint(g_main_window);
  CALL(set_compact_pane, layout == LAYOUT_SMALL);
  CALL(layout_panels);
}
static void browser_command(uint16_t hwnd) {
  bool opens = g_hwnd_modeless_dialog == 0;
  if (opens) CreateDialog(g_app_instance, IDD_TECH_BROWSER, g_main_window, g_browser_dlg_proc_instance);
  else DestroyWindow(g_hwnd_modeless_dialog);
  check_item(CALL16(get_main_submenu, hwnd, MENU_HELP), IDM_HELP_TECH_BROWSER, opens);
}
static void toolbar_command(uint16_t hwnd) {
  uint16_t menu = CALL16(get_main_submenu, hwnd, MENU_VIEW);
  g_ui_flags_d_maybe ^= UID_TOOLBAR;
  check_item(menu, IDM_VIEW_TOOLBAR, (g_ui_flags_d_maybe & UID_TOOLBAR) != 0);
  CALL(layout_panels);
}
static void owner_colors_command(uint16_t hwnd) {
  uint16_t menu = CALL16(get_main_submenu, hwnd, MENU_VIEW);
  g_view_flags ^= VIEW_OWNER_COLORS;
  check_item(menu, IDM_VIEW_PLAYER_COLORS, (g_view_flags & VIEW_OWNER_COLORS) != 0);
  g_ui_flags_e_maybe |= UIE_VIEW_CHANGED;
  if ((g_view_flags & (VIEW_PLANET_NAMES | VIEW_SHIP_COUNTS)) != 0) InvalidateRect(g_hwnd_map, 0, false);
}

enum { FULL_SIZE_ITEM = 4 /* of the zoom menu; g_zoom_preset is 0 for it */ };
/* Another zoom: the selected place, or the middle of the map, stays in the middle. */
static void zoom_command(uint16_t hwnd, uint16_t id) {
  enum { NO_GAME = 15 };
  if (g_hwnd_map == 0) {
    CALL(show_message, NO_GAME, MB_ICONHAND);
    return;
  }
  uint16_t menu = GetSubMenu(CALL16(get_main_submenu, hwnd, MENU_VIEW), VIEW_ZOOM);
  CheckMenuItem(menu, (uint16_t)(g_zoom_preset + FULL_SIZE_ITEM), MF_BYPOSITION);
  GetClientRect(g_hwnd_map, bp_far(MAP_RECT_AT));
  RectUA map = BP_LOCAL(RectUA, MAP_RECT_AT);
  uint16_t half_width = (uint16_t)(CALLS(pixels_to_map, (uint16_t)map.right) >> 1);
  uint16_t half_height = (uint16_t)(CALLS(pixels_to_map, (uint16_t)map.bottom) >> 1);
  uint16_t x = (uint16_t)(g_map_scroll_x + half_width), y = (uint16_t)(g_universe_max_coord_maybe - g_map_scroll_y - half_height);
  g_zoom_preset = (uint16_t)(id - IDM_VIEW_ZOOM_100);
  CheckMenuItem(menu, (uint16_t)(g_zoom_preset + FULL_SIZE_ITEM), MF_BYPOSITION | MF_CHECKED);
  DrawMenuBar(hwnd);
  CALL(set_map_scroll_range, g_hwnd_map);
  repaint(g_hwnd_map);
  if (g_selection_mode != 0) {
    x = (uint16_t)g_selected_place_xy;
    y = (uint16_t)(g_selected_place_xy >> 16);
  }
  CALL(scroll_map_to, x, y, 0);
}

static uint16_t count_planets(void) {
  uint16_t count = 0;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    count += FAR_REC(struct Planet, g_planet_table_segment_maybe, g_planet_table + n * sizeof(struct Planet))->owner == g_current_player;
  }
  return count;
}
static uint16_t count_fleets(bool own) {
  uint16_t count = 0;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) {
    count += (FAR_AT(struct Fleet, fleet_table_entry(n))->owner == g_current_player) == own;
  }
  return count;
}
/* The report after the one that is open. */
static uint16_t next_report(void) {
  if (g_report_window == 0) return IDM_REPORT_PLANETS;
  if (g_report == DS_PLANET_REPORT) return IDM_REPORT_FLEETS;
  return g_report == DS_FLEET_REPORT ? IDM_REPORT_ENEMY_FLEETS : IDM_REPORT_BATTLES;
}
/* Open a report in place of the one that is open; the battles, when they are open, are closed instead. */
static void report_command(uint16_t hwnd, uint16_t id) {
  enum { PLANETS_TITLE = 1160, FLEETS_TITLE = 1161, OTHER_FLEETS_TITLE = 1162, BATTLES_TITLE = 1163, START_SIZE = 100 };
  uint16_t menu = CALL16(get_main_submenu, hwnd, MENU_REPORT);
  while (g_report_window != 0) {
    bool only_closes = id == IDM_REPORT_BATTLES && g_report == DS_BATTLE_REPORT;
    DestroyWindow(g_report_window);
    check_item(menu, id == IDM_REPORT_FLEETS ? IDM_REPORT_FLEETS : IDM_REPORT_PLANETS, false);
    if (only_closes) return;
  }
  uint16_t title, count;
  if (id == IDM_REPORT_FLEETS) {
    g_report = DS_FLEET_REPORT;
    title = FLEETS_TITLE;
    count = count_fleets(true);
  } else if (id == IDM_REPORT_ENEMY_FLEETS) {
    g_report = DS_OTHER_FLEET_REPORT;
    title = OTHER_FLEETS_TITLE;
    count = count_fleets(false);
  } else if (id == IDM_REPORT_BATTLES) {
    g_report = DS_BATTLE_REPORT;
    title = BATTLES_TITLE;
    count = CALL16(count_battles);
  } else {
    g_report = DS_PLANET_REPORT;
    title = PLANETS_TITLE;
    count = count_planets();
  }
  PRINT_TEXT(title, count, count == 1 ? ' ' : 's');
  g_report_window = CreateWindow(ds_far(DS_CLASS_REPORT), ds_far(DS_TEXT_BUFFER), WS_POPUP | WS_OVERLAPPEDWINDOW, 0, 0, START_SIZE, START_SIZE, g_main_window, 0,
                                 g_app_instance, 0);
  SetWindowPos(g_report_window, 0, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_SHOWWINDOW);
  check_item(menu, id, true);
}

/* A game was loaded: show it. */
static void show_loaded_game(void) {
  if (g_hwnd_map == 0) return;
  g_ui_flags_e_maybe |= UIE_LOADING;
  CALL(sync_selected_object);
  CALL(layout_panels);
  g_ui_flags_e_maybe &= (uint8_t)~UIE_LOADING;
  repaint(g_hwnd_map);
  UpdateWindow(g_hwnd_map);
}

/* ---- printing the map ---- */

/* The printed map: a square with the title and the legend below it or to its right. It can be spread over several pages; each page prints all of it,
 * shifted. Lengths are in dots of the printer. */
struct MapPrint {
  uint16_t dc;
  uint16_t font, small_font;               /* 0 = none */
  uint16_t line_height, small_line_height;
  uint16_t size, inner_size;               /* of the square, and without its margins */
  uint16_t title_x, title_y, legend_x, legend_y;
  uint16_t x, y;                           /* the corner of the square on the page */
};
enum { MAP_MARGIN = 32, MAP_START = 1000 /* where the coordinates start */ };
enum { LINE_HEIGHT_AT = -24, SMALL_LINE_HEIGHT_AT = -26, PRINT_DIALOG_AT = -136 };
#pragma pack(push, 1)
struct PrintDialog {
  uint32_t size;
  uint16_t owner, mode, names, dc; /* handles */
  uint32_t flags;
  uint8_t unused[36];
};
#pragma pack(pop)
STATIC_SIZE(struct PrintDialog, PRINTDLG16_SIZE);

static void use_font(const struct MapPrint *map, uint16_t font) {
  if (font != 0) SelectObject(map->dc, font);
}
/* So many half lines, in dots. */
static int16_t half_lines(const struct MapPrint *map, uint16_t count) { return (int16_t)((int16_t)(map->line_height * count) / 2); }
static void print_near(const struct MapPrint *map, uint16_t x, uint16_t y, uint16_t text, uint16_t length) {
  TextOut(map->dc, (int16_t)x, (int16_t)y, ds_far(text), (int16_t)length);
}
static uint16_t text_length(uint16_t text) { return (uint16_t)strlen(LINN(text)); }

/* The name of the game, the player and the year. */
static void print_map_title(const struct MapPrint *map) {
  enum { MAP_TITLE = 1297, YEAR = 1298, FIRST_YEAR = 2400 };
  uint16_t length = load_value(MAP_TITLE);
  uint16_t x = (uint16_t)(map->x + map->title_x), y = (uint16_t)(map->y + map->title_y);
  print_near(map, x, y, DS_TEXT_BUFFER, length);
  y = (uint16_t)(y + map->line_height);
  print_near(map, x, y, DS_GAME_NAME, text_length(DS_GAME_NAME));
  y = (uint16_t)(y + map->line_height);
  uint16_t name = CALL16(format_player_name, g_current_player, 1, 1, 1, 0, 0);
  print_near(map, x, y, name, text_length(name));
  y = (uint16_t)(y + map->line_height);
  length = PRINT_TEXT(YEAR, (uint16_t)(g_current_turn + FIRST_YEAR));
  print_near(map, x, y, DS_TEXT_BUFFER, length);
}
/* What the marks of the planets mean: the texts, then a mark in front of each. */
static void print_map_legend(const struct MapPrint *map) {
  enum { LEGEND = 1299, LEGEND_LINES = 5 };
  uint16_t x = (uint16_t)(map->x + map->legend_x), top = (uint16_t)(map->y + map->legend_y);
  for (uint16_t i = 0; i < LEGEND_LINES; i++) {
    uint16_t length = load_value((uint16_t)(LEGEND + i));
    print_near(map, x, (uint16_t)(top + i * map->line_height), DS_TEXT_BUFFER, length);
  }
  use_font(map, map->small_font);
  int16_t half_small = (int16_t)((int16_t)map->small_line_height / 2);
  CALL(draw_text_centred, map->dc, x, (uint16_t)(half_lines(map, 3) - half_small + top), DS_LEGEND_FORT, 1);
  CALL(draw_text_centred, map->dc, x, (uint16_t)(half_lines(map, 5) - half_small + top), DS_LEGEND_STARBASE, 1);
  CALL(draw_text_centred, map->dc, x, (uint16_t)(half_lines(map, 9) - map->small_line_height + top + 8), DS_LEGEND_PLAYER, 1);
  use_font(map, map->font);
  CALL(draw_position_marker, map->dc, x, (uint16_t)(half_lines(map, 1) + top - 4), 1);
  CALL(draw_position_marker, map->dc, x, (uint16_t)(half_lines(map, 7) + top - 4), 0);
  CALL(draw_position_marker, map->dc, x, (uint16_t)(half_lines(map, 9) + top + 8), 0);
}
/* The dot of the page for a distance from the edge of the map. */
static uint16_t map_dot(const struct MapPrint *map, uint16_t distance, uint16_t corner) {
  int32_t product = (int32_t)((uint32_t)(int32_t)(int16_t)distance * (uint32_t)(int32_t)(int16_t)map->inner_size);
  return (uint16_t)((uint32_t)idiv32(product, (int16_t)g_universe_size) + corner + MAP_MARGIN);
}
static void planet_dots(const struct MapPrint *map, uint16_t planet_id, uint16_t *x, uint16_t *y) {
  uint32_t place = planet_position(planet_id);
  *x = map_dot(map, (uint16_t)((uint16_t)place - MAP_START), map->x);
  *y = map_dot(map, (uint16_t)(g_universe_max_coord_maybe - (uint16_t)(place >> 16) - MAP_START), map->y);
}
/* The marks of the planets that the player knows an owner of: the own ones, with their starbases, and the numbers of the other players. */
static void print_owners(const struct MapPrint *map) {
  enum { ORBITAL_FORT = 32 };
  use_font(map, map->small_font);
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *planet = FAR_REC(struct Planet, g_planet_table_segment_maybe, g_planet_table + n * sizeof(struct Planet));
    uint16_t x, y;
    planet_dots(map, planet->id, &x, &y);
    if (planet->owner == g_current_player) {
      if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0) {
        bool is_fort = own_starbase_design(planet->starbase & PLANET_STARBASE_DESIGN_MASK)->hull == ORBITAL_FORT;
        CALL(draw_text_centred, map->dc, x, (uint16_t)(y - map->small_line_height + 4), is_fort ? DS_FORT : DS_STARBASE, 1);
      }
      CALL(draw_position_marker, map->dc, x, y, 1);
    } else if (planet->owner != OWNER_NONE) {
      uint16_t length = PRINT(ds_far(DS_TEXT_BUFFER), ds_far(g_fmt_int), (uint16_t)(planet->owner + 1));
      CALL(draw_text_centred, map->dc, x, (uint16_t)(y - map->small_line_height), DS_TEXT_BUFFER, length);
    }
  }
}
static void print_planets(const struct MapPrint *map) {
  enum { BELOW = 14 };
  for (uint16_t id = 0; (int16_t)id < (int16_t)g_planet_count_in_game; id++) {
    uint16_t x, y;
    planet_dots(map, id, &x, &y);
    CALL(draw_position_marker, map->dc, x, y, 0);
    if ((g_view_flags & VIEW_PLANET_NAMES) != 0) {
      push16(0); /* the last argument of draw_text_centred is on the stack already */
      uint16_t name = CALL16(table_string_text, id);
      drop_words(1);
      CALL(draw_text_centred, map->dc, x, (uint16_t)(y + BELOW), name, 0);
    }
  }
}
/* One page. The original starts a new document for each page. */
static void print_map_page(const struct MapPrint *map) {
  enum { STARTDOC = 10, NEWFRAME = 1, DOCUMENT_NAME = 1297 };
  bool shows_owners = (g_view_flags & VIEW_MODE_MASK) != VIEW_NO_INFORMATION;
  uint16_t length = load_value(DOCUMENT_NAME);
  Escape(map->dc, STARTDOC, (int16_t)length, ds_far(DS_TEXT_BUFFER), 0);
  Rectangle(map->dc, (int16_t)map->x, (int16_t)map->y, (int16_t)(map->x + map->size), (int16_t)(map->y + map->size));
  uint16_t old_font = map->font != 0 ? SelectObject(map->dc, map->font) : 0;
  print_map_title(map);
  if (shows_owners) {
    print_map_legend(map);
    print_owners(map);
  }
  use_font(map, map->font);
  print_planets(map);
  use_font(map, old_font);
  Escape(map->dc, NEWFRAME, 0, 0, 0);
}
/* Make the square as large as the pages allow, with room for the title and the legend at the longer side. */
static void place_printed_map(struct MapPrint *map, int32_t width, int32_t height, int16_t dots_per_inch_x, int16_t dots_per_inch_y) {
  enum { MOST_DOTS = 32000 };
  if (width > MOST_DOTS) width = MOST_DOTS;
  if (height > MOST_DOTS) height = MOST_DOTS;
  if (height > width) {
    if (height - dots_per_inch_y < width) width = height - dots_per_inch_y;
    map->size = (uint16_t)width;
    map->title_x = MAP_MARGIN;
    map->title_y = (uint16_t)(map->size + MAP_MARGIN);
    map->legend_x = (uint16_t)((int16_t)map->size / 2);
    map->legend_y = map->title_y;
  } else {
    int32_t beside = width - (int16_t)(3 * dots_per_inch_x) / 2;
    if (beside < height) height = beside;
    map->size = (uint16_t)height;
    map->title_x = (uint16_t)(map->size + MAP_MARGIN);
    map->title_y = MAP_MARGIN;
    map->legend_x = map->title_x;
    map->legend_y = (uint16_t)((int16_t)map->size / 2);
  }
  map->inner_size = (uint16_t)(map->size - 2 * MAP_MARGIN);
}
static void print_map_command(void) {
  enum { CANNOT_PRINT = 1305, POINTS = 8, SMALL_POINTS = 5, ENDDOC = 11 };
  if (run_dialog((uint32_t)FN_PRINTMAPDLG, IDD_PRINT_MAP, g_main_window) == 0) return;
  uint16_t columns = g_map_pages[0], rows = g_map_pages[1];
  struct PrintDialog *dialog = LIN(bp_far(PRINT_DIALOG_AT));
  memset(dialog, 0, sizeof *dialog);
  dialog->size = sizeof *dialog;
  dialog->flags = PD_RETURNDC | PD_RETURNDEFAULT;
  if (PrintDlg(bp_far(PRINT_DIALOG_AT)) == 0) {
    CALL(show_message, CANNOT_PRINT, MB_ICONHAND);
    return;
  }
  struct MapPrint map = {.dc = dialog->dc};
  int16_t page_width = GetDeviceCaps(map.dc, HORZRES), page_height = GetDeviceCaps(map.dc, VERTRES);
  int16_t dots_per_inch_x = GetDeviceCaps(map.dc, LOGPIXELSX), dots_per_inch_y = GetDeviceCaps(map.dc, LOGPIXELSY);
  map.font = CALL16(make_font, map.dc, POINTS, bp_near(LINE_HEIGHT_AT));
  map.small_font = CALL16(make_font, map.dc, SMALL_POINTS, bp_near(SMALL_LINE_HEIGHT_AT));
  map.line_height = BP_LOCAL(uint16_ua, LINE_HEIGHT_AT);
  map.small_line_height = BP_LOCAL(uint16_ua, SMALL_LINE_HEIGHT_AT);
  SetBkMode(map.dc, TRANSPARENT);
  /* The longer row of pages goes along the shorter side of a page. */
  if ((page_height < page_width) == ((int16_t)rows < (int16_t)columns)) {
    uint16_t swapped = columns;
    columns = rows;
    rows = swapped;
  }
  place_printed_map(&map, (int32_t)page_width * (int16_t)columns, (int32_t)page_height * (int16_t)rows, dots_per_inch_x, dots_per_inch_y);
  for (int16_t column = 0; column < (int16_t)columns; column++) {
    for (int16_t row = 0; row < (int16_t)rows; row++) {
      map.x = (uint16_t)-(column * page_width);
      map.y = (uint16_t)-(row * page_height);
      print_map_page(&map);
    }
  }
  Escape(map.dc, ENDDOC, 0, 0, 0);
  if (map.font != 0) DeleteObject(map.font);
  if (map.small_font != 0) DeleteObject(map.small_font);
  DeleteDC(map.dc);
  if (dialog->mode != 0) GlobalFree(dialog->mode);
  if (dialog->names != 0) GlobalFree(dialog->names);
}

/* The commands that need an open game with a player. True when the command is one of them. */
static bool do_player_command(uint16_t hwnd, uint16_t id) {
  switch (id) {
    case IDM_CMD_SHIP_DESIGN:
    case CMD_SHIP_DESIGN:
      if (is_playing()) design_command();
      return true;
    case IDM_CMD_RESEARCH:
    case CMD_RESEARCH:
      if (is_playing()) research_command();
      return true;
    case CMD_TECH_BROWSER:
    case IDM_HELP_TECH_BROWSER:
      if (is_playing()) browser_command(hwnd);
      return true;
    case IDM_VIEW_RACE:
    case CMD_RACE:
      if (is_playing()) {
        NEAR_AT(struct Player, DS_CHOSEN_RACE) = *player_row(g_current_player);
        CALL(run_race_wizard, hwnd, 1, 0);
      }
      return true;
    case IDM_VIEW_GAME_PARAMS:
    case CMD_GAME_PARAMS:
      if (is_playing()) CALL(new_game_wizard, hwnd, 1);
      return true;
    case IDM_CMD_CHANGE_PASSWORD:
      if (is_playing()) password_command();
      return true;
    case CMD_RELATIONS:
    case IDM_CMD_RELATIONS:
      if (is_playing() && !is_for_one_person()) run_dialog((uint32_t)FN_RELATIONSDLG, IDD_RELATIONS, g_main_window);
      return true;
    case CMD_BATTLE_PLANS:
    case IDM_CMD_BATTLE_PLANS:
      if (is_playing()) run_dialog((uint32_t)FN_BATTLEPLANSDLG, IDD_BATTLE_PLANS, g_main_window);
      return true;
    case CMD_NEXT_REPORT:
      id = next_report();
      /* fall through */
    case IDM_REPORT_PLANETS:
    case IDM_REPORT_FLEETS:
    case IDM_REPORT_ENEMY_FLEETS:
    case IDM_REPORT_BATTLES:
      if (is_playing()) report_command(hwnd, id);
      return true;
    default:
      return false;
  }
}

/* Every other command. False when Windows is to have it too. */
static bool do_command(uint16_t hwnd, uint16_t id) {
  enum { INTRODUCTION = 4501, SECOND_TOPIC = 13002 };
  switch (id) {
    case IDM_DUMP_FLEET: CALL(write_fleet_file); break;
    case IDM_DUMP_PLANET: CALL(write_planet_file); break;
    case IDM_DUMP_UNIVERSE: CALL(write_map_file); break;
    case IDM_REPORT_SCORE:
    case CMD_SCORE:
      if (has_player()) run_dialog((uint32_t)FN_SCOREXDLG, IDD_SCORE, hwnd);
      break;
    case IDM_HELP_ABOUT: run_dialog((uint32_t)FN_ABOUT, IDD_ABOUT, hwnd); break;
    case CMD_DELETE_WAYPOINT_BACK:
    case CMD_DELETE_WAYPOINT:
      if (g_selection_kind_maybe == KIND_FLEET && GetFocus() != g_hwnd_text_control_a_maybe) CALL(delete_selected_waypoint, id == CMD_DELETE_WAYPOINT_BACK);
      return false;
    case IDM_TURN_GENERATE:
      if (!is_for_one_person() && CALL16(show_message, ALREADY_HOSTED, YES_OR_NO) != IDYES) break;
      generate_command(id);
      break;
    case CMD_GENERATE:
    case IDM_TURNS_10:
    case IDM_TURNS_100:
    case IDM_TURNS_1000: generate_command(id); break;
    case IDM_TURN_WAIT:
    case CMD_WAIT: wait_for_turn(); break;
    case CMD_OPEN:
    case IDM_FILE_OPEN: open_command(hwnd); break;
    case CMD_NEW:
    case IDM_FILE_NEW:
      if (may_leave_tutorial()) CALL(new_game_wizard, hwnd, 0);
      break;
    case CMD_SAVE:
    case IDM_FILE_SAVE: save_command(false); break;
    case CMD_SAVE_SUBMIT:
    case IDM_FILE_SAVE_SUBMIT: save_command(true); break;
    case IDM_FILE_CLOSE: close_command(); break;
    case IDM_FILE_RACE_WIZARD:
      NEAR_AT(struct Player, DS_CHOSEN_RACE) = NEAR_AT(struct Player, DS_STANDARD_RACE);
      CALL(run_race_wizard, hwnd, 0, 0);
      break;
    case IDM_FILE_PRINT_MAP:
      if (has_player()) print_map_command();
      break;
    case IDM_FILE_EXIT: SendMessage(hwnd, WM_CLOSE, 0, 0); break;
    case IDM_VIEW_LAYOUT_LARGE:
    case IDM_VIEW_LAYOUT_MEDIUM:
    case IDM_VIEW_LAYOUT_SMALL:
      if (has_player()) layout_command((uint16_t)(id - IDM_VIEW_LAYOUT_LARGE));
      break;
    case IDM_VIEW_TOOLBAR: toolbar_command(hwnd); break;
    case IDM_VIEW_PLAYER_COLORS: owner_colors_command(hwnd); break;
    case IDM_VIEW_FIND:
    case CMD_FIND:
      if (has_player()) run_dialog((uint32_t)FN_FINDDLG, IDD_FIND, hwnd);
      break;
    case CMD_HELP:
    case IDM_HELP_PLAYERS_GUIDE: WinHelp(hwnd, ds_far(g_help_file_name), HELP_CONTENTS, 0); break;
    case CMD_HELP_SECOND_TOPIC:
    case IDM_HELP_INTRO: WinHelp(hwnd, ds_far(g_help_file_name), HELP_CONTEXT, id == IDM_HELP_INTRO ? INTRODUCTION : SECOND_TOPIC); break;
    case CMD_TUTORIAL:
    case IDM_HELP_TUTORIAL:
      if (is_tutorial()) CALL(show_tutorial_window, 1);
      else CALL(start_tutorial, 0);
      break;
    case CMD_GAME_LOADED: show_loaded_game(); break;
    default:
      if (id >= CMD_TITLE_BUTTON_FIRST && id <= CMD_TITLE_BUTTON_LAST) {
        if (g_start_window != 0) PostMessage(g_start_window, WM_COMMAND, (uint16_t)(id - CMD_TITLE_BUTTON_FIRST), 0);
      } else if (id >= IDM_VIEW_ZOOM_25 && id <= IDM_VIEW_ZOOM_400) {
        zoom_command(hwnd, id);
      } else if (id >= IDM_RECENT_GAME && id < IDM_RECENT_GAME + RECENT_GAMES) {
        open_recent_game(id);
      } else {
        return false;
      }
  }
  return true;
}

/* frame_on_command: carry out a command of the menu, the toolbar or a key.
 * Tag: 4:0x1f40 FUN_1018_1f40, FAR CDECL (window, IDM_* or CMD_*); no result. The items of a pop-up menu only leave their number. */
DECOMP(4, 0x1f40, frame_on_command, FAR_CDECL)
void frame_on_command(uint16_t hwnd, uint16_t id)
{
  enum { FRAME = 382 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (id >= IDM_RECENT_FILE_FIRST && id <= IDM_RECENT_FILE_LAST) g_recent_file_slot = (uint16_t)(id - IDM_RECENT_FILE_FIRST);
  else if (!do_player_command(hwnd, id) && !do_command(hwnd, id)) DefWindowProc(hwnd, WM_COMMAND, id, 0);
  FRAME_LEAVE();
}

/* One item of the file menu for each game that was played last: "&1 name". */
static void list_recent_games(uint16_t file_menu) {
  enum { ITEMS_BEFORE = 9 };
  for (uint16_t n = 0; n < RECENT_GAMES; n++) DeleteMenu(file_menu, (uint16_t)(IDM_RECENT_GAME + n), 0);
  for (uint16_t n = 0; n < RECENT_GAMES; n++) {
    const uint8_t *name = FAR_REC(uint8_t, FP_SEG(g_recent_file_names), FP_OFF(g_recent_file_names) + n * RECENT_NAME_SIZE);
    if (*name == 0) break;
    const uint8_t number[] = {'&', (uint8_t)('1' + n), ' ', 0};
    strcpy(LINN(DS_TEXT_BUFFER), (const void *)number);
    strcat(LINN(DS_TEXT_BUFFER), (const void *)name);
    InsertMenu(file_menu, (uint16_t)(n + ITEMS_BEFORE), MF_BYPOSITION, (uint16_t)(IDM_RECENT_GAME + n), ds_far(DS_TEXT_BUFFER));
  }
}
static void enable_item(uint16_t menu, uint16_t id, bool on) { EnableMenuItem(menu, id, on ? MF_ENABLED : MF_GRAYED | MF_DISABLED); }

/* update_main_menu: bring the menu up to date before it is shown.
 * Tag: 4:0x379a FUN_1018_379a, FAR CDECL (menu bar, 0 = that of the main window); no result.
 * The layout item is checked by its position, for which the original takes the number of the layout. */
DECOMP(4, 0x379a, update_main_menu, FAR_CDECL)
void update_main_menu(uint16_t menu)
{
  enum { FRAME = 10, ITEM_NOT_IN_THIS_VERSION = 2450, ITEM_IS_OFF = 16 /* g_ui_flags_d_maybe */, VIEW_ITEM = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (menu == 0) menu = GetMenu(g_main_window);
  list_recent_games(CALL16(get_main_submenu, g_main_window, MENU_FILE));
  bool with_others = has_game_file() && !is_for_one_person();
  enable_item(menu, IDM_TURN_WAIT, with_others);
  enable_item(menu, IDM_TURN_GENERATE, has_game_file());
  enable_item(menu, IDM_CMD_CHANGE_PASSWORD, with_others || (has_game_file() && (int32_t)g_player_password > 0));
  enable_item(menu, IDM_CMD_RELATIONS, with_others);
  enable_item(menu, IDM_FILE_SAVE_SUBMIT, with_others);
  enable_item(menu, ITEM_NOT_IN_THIS_VERSION, (g_ui_flags_d_maybe & ITEM_IS_OFF) == 0);
  uint16_t view = view_menu();
  check_item(view, IDM_VIEW_TOOLBAR, (g_ui_flags_d_maybe & UID_TOOLBAR) != 0);
  check_item(view, IDM_VIEW_PLAYER_COLORS, (g_view_flags & VIEW_OWNER_COLORS) != 0);
  bool has_map = g_hwnd_map != 0;
  EnableMenuItem(GetMenu(g_main_window), VIEW_ITEM, has_map ? MF_BYPOSITION : MF_BYPOSITION | MF_GRAYED | MF_DISABLED);
  if (has_map) {
    uint16_t zoom = GetSubMenu(view_menu(), VIEW_ZOOM);
    CheckMenuItem(zoom, (uint16_t)(g_zoom_preset + FULL_SIZE_ITEM), MF_BYPOSITION | MF_CHECKED);
    int16_t items = (int16_t)GetMenuItemCount(zoom);
    for (int16_t i = 0; i < items; i++) EnableMenuItem(zoom, (uint16_t)i, MF_BYPOSITION);
    CheckMenuItem(GetSubMenu(view_menu(), VIEW_LAYOUT), g_panel_layout_mode, MF_BYPOSITION | MF_CHECKED);
  }
  DrawMenuBar(g_main_window);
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
  if ((g_report_flags_maybe & REPORT_HIDE_NAMES) != 0) return PRINT(ds_far(DS_TEXT_BUFFER), ds_far(DS_ONLY_STATE), ARG32(bp_far(state_at)));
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
  enable_control(hwnd, ID_AUTO_GENERATE, (g_ui_flags_c_maybe & forbidden_by) == 0 && (g_host_pending_a_maybe != 0 || g_host_pending_b_maybe != 0));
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
  return id >= IDM_RECENT_FILE_FIRST && id <= IDM_RECENT_FILE_LAST ? (uint16_t)(id - IDM_RECENT_FILE_FIRST) : 0xffff;
}
/* Let the host say who plays for a player: a person can go on holiday and come back. A player who was made for the computer stays with it. */
static void change_player(uint16_t hwnd, uint16_t player, bool left_button) {
  uint16_t old = played_by(player), menu = CreatePopupMenu();
  g_recent_file_slot = 0xffff;
  for (uint16_t n = PLAYED_BY_HUMAN; n <= PLAYED_BY_NOBODY; n++) {
    load_value((uint16_t)(PLAYED_BY_TEXTS + n));
    bool is_possible = (n == PLAYED_BY_COMPUTER) == (old == PLAYED_BY_COMPUTER);
    AppendMenu(menu, (uint16_t)((n == old ? MF_CHECKED : 0) | (is_possible ? 0 : MF_GRAYED | MF_DISABLED)), (uint16_t)(IDM_RECENT_FILE_FIRST + n),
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
  g_ui_flags_b_maybe &= (uint8_t)~UIB_COMPUTERS_DONE;
  g_host_timer_busy = 1;
  CALL(refresh_turn_states);
  enable_auto_generate(hwnd, UIC_NO_PEOPLE);
  CALL(paint_host_player_list, hwnd, 0);
  g_host_timer_busy = 0;
}

static void start_host_dialog(uint16_t hwnd) {
  enum { TEN_SECONDS = 10000 };
  bool may_write = (g_ui_flags_c_maybe & UIC_WRITE_PROTECTED) == 0;
  CALL(window_place, hwnd, DS_HOST_PLACE, 1);
  SetWindowText(GetDlgItem(hwnd, ID_HOST_GAME_NAME), ds_far(DS_GAME_NAME));
  SetWindowText(GetDlgItem(hwnd, ID_HOST_FILE_NAME), ds_far(DS_GAME_FILE_NAME));
  enable_auto_generate(hwnd, UIC_WRITE_PROTECTED);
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
  else if (id == IDCANCEL && (g_ui_flags_e_maybe & UIE_FOR_HOST) != 0) PostQuitMessage((int16_t)g_quit_exit_code);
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
      if (answer != 0 && (g_ui_flags_c_maybe & UIC_WRITE_PROTECTED) == 0) enable_auto_generate(hwnd, UIC_NO_PEOPLE);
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
      if ((g_ui_flags_c_maybe & UIC_WRITE_PROTECTED) == 0) enable_auto_generate(hwnd, UIC_NO_PEOPLE);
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

/* ---- the ini file ---- */

/* The sections and keys of the ini file, by the numbers of their texts. */
enum {
  INI_WINDOWS = 144, INI_FILE_NAME, INI_MISC, INI_ZIP_ORDERS, INI_MAIN, INI_SHIP_TILES, INI_PLANET_TILES, INI_SCAN_ZOOM, INI_SELECTION, INI_FILES, INI_WAIT,
  INI_FILE_1, INI_TURN, INI_SCAN_MODE, INI_SCAN_FILTER, INI_SCAN_ENEMY_FILTER, INI_SCAN_MINES, INI_SCAN_RADAR, INI_MINERAL_SCALE, INI_LAYOUT, INI_SERIAL,
  INI_STYLE_1_WIDTH, INI_STYLE_1_HEIGHT, INI_STYLE_1_HEIGHT_2, INI_STYLE_2_WIDTH, INI_STYLE_2_HEIGHT, INI_STYLE_2_HEIGHT_2, INI_TOOLBAR, INI_GAME_ID,
  INI_RESOLUTION, INI_PLANET_REPORT_PLACE = 177, INI_FLEET_REPORT_PLACE, INI_OTHER_FLEET_REPORT_PLACE, INI_BATTLE_REPORT_PLACE, INI_REPORT_COLUMNS,
  INI_REPORT_CHART = 189, INI_HISTORY_DAY = 191, INI_BATTLE_SPEED, INI_MESSAGE = 200
};
/* The places in the frame of save_settings, and the string "%d" there. */
enum { INI_FILE_AT = -64, INI_SECTION_AT = -48, INI_KEY_AT = -32, INI_FORMAT_AT = -16 };

static void open_section(uint16_t section) { CALL(load_string_near, section, bp_near(INI_SECTION_AT)); }
static void take_key(uint16_t key) { CALL(load_string_near, key, bp_near(INI_KEY_AT)); }
/* Write what is in the text buffer. */
static void put_text(void) { WritePrivateProfileString(bp_far(INI_SECTION_AT), bp_far(INI_KEY_AT), ds_far(DS_TEXT_BUFFER), bp_far(INI_FILE_AT)); }
static void put_formatted(uint16_t key, uint32_t format, uint16_t value) {
  take_key(key);
  PRINT(ds_far(DS_TEXT_BUFFER), format, value);
  put_text();
}
static void put_number(uint16_t key, uint16_t value) { put_formatted(key, bp_far(INI_FORMAT_AT), value); }
static void put_int(uint16_t key, uint16_t value) { put_formatted(key, ds_far(g_fmt_int), value); }
static void put_view_number(uint16_t key, uint16_t value) {
  enum { DECIMAL = 10 };
  CALL(crt_itoa, value, DS_TEXT_BUFFER, DECIMAL);
  take_key(key);
  put_text();
}
/* The place of the window of a report. */
static void put_report_place(uint16_t key, uint16_t report_at) {
  const struct Report *report = &NEAR_AT(struct Report, report_at);
  take_key(key);
  PRINT_TEXT(WINDOW_STATE_FORMAT, MAXIMIZED, (uint16_t)report->x, (uint16_t)report->y, (uint16_t)(report->x + report->width),
             (uint16_t)(report->y + report->height));
  put_text();
}

/* The tiles of a pane: a letter for each, large when it is open, and a star where the next column starts.
 * The result is the address of the flags of the last tile that started a column, which is left in the frame. */
static uint16_t put_tiles(uint16_t key, uint16_t tiles, uint16_t count) {
  enum { FLAGS = 10, PICTURE_SHIFT = 3, PICTURE = 15 };
  take_key(key);
  uint16_t out = DS_TEXT_BUFFER, column = 0, last_start = (uint16_t)(tiles + FLAGS);
  for (uint16_t i = 0; i < count; i++) {
    uint16_t at = (uint16_t)(tiles + i * sizeof(struct PaneTile)), flags = NEAR_AT(struct PaneTile, at).flags;
    if ((flags & TILE_COLUMN) > column) last_start = (uint16_t)(at + FLAGS);
    for (; column < (flags & TILE_COLUMN); column++) NEAR_AT(uint8_t, out++) = '*';
    NEAR_AT(uint8_t, out++) = (uint8_t)(((flags & TILE_OPEN) != 0 ? 'A' : 'a') + ((flags >> PICTURE_SHIFT) & PICTURE));
  }
  NEAR_AT(uint8_t, out) = 0;
  put_text();
  return last_start;
}

/* What is selected: a letter for its kind, one for the player, and its number. For a kind without a letter the original writes a byte of the frame. */
static void put_selection(uint8_t never_set) {
  enum { SELECTION_FORMAT = 781 /* "%c%c%d" */, KIND_NOTHING = 0, KIND_EMPTY_SPACE = 4 };
  uint8_t kind = never_set;
  if (g_selection_kind_maybe == KIND_NOTHING) kind = 'N';
  else if (g_selection_kind_maybe == KIND_PLANET) kind = 'P';
  else if (g_selection_kind_maybe == KIND_FLEET) kind = 'S';
  else if (g_selection_kind_maybe == KIND_EMPTY_SPACE) kind = 'E';
  take_key(INI_SELECTION);
  PRINT_TEXT(SELECTION_FORMAT, (uint16_t)(int8_t)kind, (uint16_t)(int8_t)(g_current_player + 'B'), g_selected_object_id_maybe);
  put_text();
}

/* The columns that each report shows and how it is sorted. */
static void put_reports(void) {
  enum { ASCENDING = 256 };
  for (uint16_t n = REPORT_PLANETS; n <= REPORT_BATTLES; n++) {
    const struct Report *report = &NEAR_AT(struct Report, DS_PLANET_REPORT + n * sizeof(struct Report));
    put_int((uint16_t)(INI_REPORT_COLUMNS + 2 * n), (uint16_t)report->shown_columns);
    put_int((uint16_t)(INI_REPORT_COLUMNS + 2 * n + 1), (uint16_t)(report->sort_column | (report->ascending != 0 ? ASCENDING : 0)));
  }
  put_int(INI_REPORT_CHART, g_report_flags_maybe & REPORT_CHART_MASK);
}

/* The ready-made orders and production queues: each half byte is a letter from 'a'. */
static uint8_t letter(uint16_t value) { return (uint8_t)(value + 'a'); }
static void add_half_byte(uint16_t *out, uint16_t word, uint16_t shift) {
  enum { HALF_BYTE = 15 };
  NEAR_AT(uint8_t, (*out)++) = letter((word >> shift) & HALF_BYTE);
}
/* The key is the name of the section with, for a queue, a P, and the number of the entry. */
static void make_zip_key(bool is_queue, uint16_t n) {
  uint8_t *key = LIN(bp_far(INI_KEY_AT));
  strcpy((void *)key, LIN(bp_far(INI_SECTION_AT)));
  key += strlen((const void *)key);
  if (is_queue) *key++ = 'P';
  key[0] = (uint8_t)('1' + n);
  key[1] = 0;
}
static void put_zip_orders(void) {
  enum { ORDERS = 5 };
  open_section(INI_ZIP_ORDERS);
  for (uint16_t n = 0; n < ZIP_ORDER_SETS; n++) {
    const struct ZipOrderSet *set = &NEAR_AT(struct ZipOrderSet, DS_ZIP_ORDER_SETS + n * sizeof(struct ZipOrderSet));
    make_zip_key(false, n);
    uint16_t out = DS_TEXT_BUFFER;
    if (set->in_use != 0) {
      for (uint16_t i = 0; i < ORDERS; i++) {
        add_half_byte(&out, set->orders[i], 12);
        add_half_byte(&out, set->orders[i], 0);
        add_half_byte(&out, set->orders[i], 4);
        add_half_byte(&out, set->orders[i], 8);
      }
      strcpy(LINN(out), (const void *)set->name);
    } else {
      NEAR_AT(uint8_t, out) = 0;
    }
    put_text();
  }
}
static void put_zip_queues(void) {
  enum { QUEUES = 5 /* the last one is the default */ };
  for (uint16_t n = 0; n < QUEUES; n++) {
    const struct ZipPreset *queue = &NEAR_AT(struct ZipPreset, DS_ZIP_PRESETS + n * sizeof(struct ZipPreset));
    open_section(INI_ZIP_ORDERS);
    make_zip_key(true, n);
    uint16_t out = DS_TEXT_BUFFER;
    if (queue->in_use != 0) {
      NEAR_AT(uint8_t, out++) = letter(queue->kind);
      NEAR_AT(uint8_t, out++) = letter(queue->count);
      for (uint16_t i = 0; i < queue->count; i++) {
        for (uint16_t shift = 0; shift < 16; shift += 4) add_half_byte(&out, queue->items[i], shift);
      }
      strcpy(LINN(out), (const void *)queue->name);
    } else {
      NEAR_AT(uint8_t, out) = 0;
    }
    put_text();
  }
}

/* What the ini file keeps about the game that is open. */
static void put_game(void) {
  open_section(INI_FILES);
  take_key(INI_WAIT);
  NEAR_AT(uint8_t, DS_TEXT_BUFFER) = g_timer_id == 0 ? '0' : '1'; /* a bug of the original: the rest of the last number stays behind it */
  put_text();
  if ((g_command_line_flags_maybe & CMDLINE_ORDERS_SAVED) != 0) {
    put_view_number(INI_TURN, g_current_turn);
    g_command_line_flags_maybe &= (uint8_t)~CMDLINE_ORDERS_SAVED;
  }
  take_key(INI_FILE_1);
  PRINT(ds_far(DS_TEXT_BUFFER), ds_far(DS_FILE_AND_PLAYER), ARG32(ds_far(DS_GAME_FILE_NAME)), (uint16_t)(g_current_player + 1));
  put_text();
}

/* save_settings: write the settings to the ini file.
 * Tag: 4:0x506c FUN_1018_506c, FAR CDECL (); no result. The view, the reports and the ready-made orders are written only when they were changed. */
DECOMP(4, 0x506c, save_settings, FAR_CDECL)
void save_settings(void)
{
  enum { FRAME = 64, FEW_COLORS = 1, SMALL_DISPLAY = 2, SIXTEEN_COLORS = 4 /* bits per pixel */ };
  static const uint8_t number_format[] = "%d";
  FRAME_ENTER_REGS(FRAME, 2);
  strcpy(LIN(bp_far(INI_FORMAT_AT)), (const void *)number_format);
  open_section(INI_WINDOWS);
  CALL(load_string_near, INI_FILE_NAME, bp_near(INI_FILE_AT));
  take_key(INI_SERIAL);
  CALL(encode_serial, ARG32(g_serial_number), DS_REGISTERED_COMPUTER_ID, DS_TEXT_BUFFER);
  put_text();
  bool few_colors = (int16_t)g_screen_bits_per_pixel <= SIXTEEN_COLORS, small_display = (g_ui_flags_b_maybe & UIB_DISPLAY_MASK) == 0;
  put_number(INI_RESOLUTION, (uint16_t)((few_colors ? FEW_COLORS : 0) | (small_display ? SMALL_DISPLAY : 0)));
  take_key(INI_MAIN);
  CALL(format_window_state, DS_TEXT_BUFFER, g_main_window);
  put_text();
  put_report_place(INI_FLEET_REPORT_PLACE, DS_FLEET_REPORT);
  put_report_place(INI_OTHER_FLEET_REPORT_PLACE, DS_OTHER_FLEET_REPORT);
  put_report_place(INI_BATTLE_REPORT_PLACE, DS_BATTLE_REPORT);
  put_report_place(INI_PLANET_REPORT_PLACE, DS_PLANET_REPORT);
  put_number(INI_LAYOUT, g_panel_layout_mode);
  put_number(INI_STYLE_1_WIDTH, g_style1_width);
  put_number(INI_STYLE_1_HEIGHT, g_style1_height);
  put_number(INI_STYLE_1_HEIGHT_2, g_style1_height2);
  put_number(INI_STYLE_2_WIDTH, g_style2_width);
  put_number(INI_STYLE_2_HEIGHT, g_style2_height);
  put_number(INI_STYLE_2_HEIGHT_2, g_style2_height2);
  put_number(INI_TOOLBAR, (g_ui_flags_d_maybe & UID_TOOLBAR) != 0);
  put_tiles(INI_PLANET_TILES, DS_PLANET_TILES, PLANET_TILES);
  uint16_t never_set = put_tiles(INI_SHIP_TILES, DS_FLEET_TILES, FLEET_TILES);
  put_selection((uint8_t)(never_set >> 8));
  put_int(INI_MESSAGE, g_message_current_index);
  take_key(INI_GAME_ID);
  PRINT(ds_far(DS_TEXT_BUFFER), ds_far(DS_LONG_HEX), ARG32(g_game_id));
  put_text();
  take_key(INI_SCAN_ZOOM);
  NEAR_AT(uint8_t, DS_TEXT_BUFFER) = (uint8_t)(g_zoom_preset + '5');
  NEAR_AT(uint8_t, DS_TEXT_BUFFER + 1) = 0;
  put_text();
  if ((g_ui_flags_e_maybe & UIE_VIEW_CHANGED) != 0) {
    put_view_number(INI_SCAN_MODE, g_view_flags);
    put_view_number(INI_SCAN_FILTER, g_filter_own_designs);
    put_view_number(INI_SCAN_ENEMY_FILTER, g_filter_enemy_classes);
    put_view_number(INI_SCAN_MINES, g_map_set_mask);
    put_view_number(INI_SCAN_RADAR, g_zoom_percent);
  }
  put_view_number(INI_MINERAL_SCALE, g_info_zoom_choice);
  if (has_player()) put_game();
  open_section(INI_MISC);
  if ((g_ui_flags_e_maybe & UIE_REPORTS_CHANGED) != 0) put_reports();
  put_int(INI_HISTORY_DAY, g_history_day);
  put_int(INI_BATTLE_SPEED, (uint16_t)g_battle_playback_speed);
  if ((g_ui_flags_e_maybe & UIE_ZIP_ORDERS_CHANGED) != 0) put_zip_orders();
  if ((g_ui_flags_e_maybe & UIE_ZIP_QUEUES_CHANGED) != 0) put_zip_queues();
  FRAME_LEAVE();
}

/* ---- the title window ---- */

/* The buttons: their numbers are their ids and places in g_title_buttons, and TITLE_BUTTON_TEXTS + n is the text. */
enum { TITLE_NEW, TITLE_OPEN, TITLE_CONTINUE, TITLE_EXIT, TITLE_BUTTONS, TITLE_BUTTON_TEXTS = 475 };
enum { COLORS_256 = 8 /* bits per pixel */, SMALL_SCREEN_HEIGHT = 500 };
/* So many half lines of text. */
static int16_t half_text_lines(uint16_t count) { return (int16_t)((int16_t)(g_text_line_height * count) / 2); }

static void create_title_buttons(uint16_t hwnd) {
  enum { TITLE_PICTURE = 449, CLIENT_AT = -30, LEAST_WIDTH = 120, LOW_SCREEN_HEIGHT = 650 };
  if ((int16_t)g_screen_bits_per_pixel >= COLORS_256 && (g_ui_flags_b_maybe & UIB_DISPLAY_MASK) != 0) {
    g_title_picture = CALL16(load_bitmap, TITLE_PICTURE);
    if (g_title_palette == 0 && g_title_picture != 0) g_title_palette = CALL16(bitmap_palette, g_title_picture);
  }
  GetClientRect(hwnd, bp_far(CLIENT_AT));
  RectUA client = BP_LOCAL(RectUA, CLIENT_AT);
  int16_t width = client.right >> 3;
  if (width < LEAST_WIDTH) width = LEAST_WIDTH;
  if (client.bottom < LOW_SCREEN_HEIGHT) width = (int16_t)(width + width / 6);
  int16_t gap = (int16_t)(client.right - TITLE_BUTTONS * width) >> 2;
  int16_t height = client.bottom > SMALL_SCREEN_HEIGHT ? half_text_lines(5) : (int16_t)(2 * g_text_line_height);
  int16_t x = gap >> 1;
  for (uint16_t n = 0; n < TITLE_BUTTONS; n++) {
    uint16_t text = game_text((uint16_t)(TITLE_BUTTON_TEXTS + n));
    int16_t y = (int16_t)(client.bottom - half_text_lines(5) - height);
    g_title_buttons[n] = CreateWindow(ds_far(DS_BUTTON), ds_far(text), WS_CHILD | WS_VISIBLE, x, y, width, height, hwnd, n, g_app_instance, 0);
    if (n == TITLE_CONTINUE && (!has_game_file() || CALL16(crt_access, DS_GAME_FILE_NAME, 0) == 0xffff)) EnableWindow(g_title_buttons[n], false);
    if (client.bottom < SMALL_SCREEN_HEIGHT) SendMessage(g_title_buttons[n], WM_SETFONT, g_font_arial_bold_8pt, 0);
    x = (int16_t)(x + gap + width);
  }
}

/* The places in the frame of TITLEWNDPROC while it paints. */
enum { TITLE_ICON_PAINT_AT = -62, TITLE_PAINT_AT = -70, TITLE_BUTTON_AT = -38, TITLE_NAME_AT = -22, TITLE_CLIENT_AT = -14 };

/* Without the picture there are stars, and the name of the game in large letters. The font is described in the near heap at font_at. */
static void paint_title_without_picture(uint16_t dc, uint16_t font_at) {
  enum { NAME_LENGTH = 6, FACE_NAME = 18, DS_ARIAL_BLACK = 1834 };
  CALL(paint_star_field, dc, bp_near(TITLE_CLIENT_AT));
  RectUA name = BP_LOCAL(RectUA, TITLE_CLIENT_AT);
  NEAR_AT(int16_ua, font_at) = (int16_t)(name.bottom / -3);
  copy_text((uint16_t)(font_at + FACE_NAME), DS_ARIAL_BLACK);
  uint16_t font = CreateFontIndirect(ds_far(font_at));
  SetTextColor(dc, GDI_RGB(155, 0, 155));
  if (font == 0) return;
  uint16_t old_font = SelectObject(dc, font);
  SetBkMode(dc, TRANSPARENT);
  name.bottom = (int16_t)((int16_t)(3 * name.bottom) / 4);
  BP_LOCAL(RectUA, TITLE_NAME_AT) = name;
  CALL(draw_text_in_rect, dc, bp_near(TITLE_NAME_AT), DS_BIG_TITLE, NAME_LENGTH);
  SelectObject(dc, old_font);
  DeleteObject(font);
}
static void paint_title(uint16_t hwnd) {
  enum { ICON_MARGIN = 2, FONT_SIZE = 50, PICTURE_WIDTH = 800, PICTURE_HEIGHT = 600, RIGHTS_LENGTH = 34, FONT_AT = -4, DC_AT = -2 };
  if (IsIconic(hwnd) != 0) {
    uint16_t dc = BeginPaint(hwnd, bp_far(TITLE_ICON_PAINT_AT));
    DrawIcon(dc, ICON_MARGIN, ICON_MARGIN, g_icon_idle);
    EndPaint(hwnd, bp_far(TITLE_ICON_PAINT_AT));
    return;
  }
  uint16_t font_at = LocalAlloc(LMEM_ZEROINIT, FONT_SIZE);
  uint16_t dc = BeginPaint(hwnd, bp_far(TITLE_PAINT_AT));
  BP_LOCAL(uint16_ua, FONT_AT) = font_at; /* both stay behind on the stack, where VCRDLG (29:0x084e) reads its result */
  BP_LOCAL(uint16_ua, DC_AT) = dc;
  SelectObject(dc, g_brush_btnface);
  GetClientRect(hwnd, bp_far(TITLE_CLIENT_AT));
  bool has_colors = (int16_t)g_screen_bits_per_pixel >= COLORS_256;
  if (has_colors) SetTextColor(dc, GDI_PALETTERGB(255, 127, 255));
  if (has_colors && g_title_picture != 0) {
    SelectPalette(dc, g_title_palette, 0);
    RealizePalette(dc);
    uint16_t height = (uint16_t)GetSystemMetrics(SM_CYSCREEN);
    uint16_t width = (uint16_t)GetSystemMetrics(SM_CXSCREEN);
    CALL(draw_bitmap, dc, 0, 0, width, height, g_title_picture, 0, 0, PICTURE_WIDTH, PICTURE_HEIGHT, ARG32(SRCCOPY));
  } else {
    paint_title_without_picture(dc, font_at);
  }
  /* The version and the rights, above the buttons. */
  SelectObject(dc, g_font_arial_bold_10pt);
  SetBkMode(dc, TRANSPARENT);
  CALL(format_version_string);
  GetWindowRect(g_title_buttons[TITLE_NEW], bp_far(TITLE_BUTTON_AT));
  int16_t top = (int16_t)(BP_LOCAL(RectUA, TITLE_BUTTON_AT).top - half_text_lines(9));
  BP_LOCAL(RectUA, TITLE_CLIENT_AT).top = top;
  BP_LOCAL(RectUA, TITLE_CLIENT_AT).bottom = (int16_t)(top + half_text_lines(3));
  CALL(draw_text_in_rect, dc, bp_near(TITLE_CLIENT_AT), DS_TEXT_BUFFER, text_length(DS_TEXT_BUFFER));
  OffsetRect(bp_far(TITLE_CLIENT_AT), 0, half_text_lines(3));
  CALL(draw_text_in_rect, dc, bp_near(TITLE_CLIENT_AT), DS_RIGHTS, RIGHTS_LENGTH);
  EndPaint(hwnd, bp_far(TITLE_PAINT_AT));
  LocalFree(font_at);
}

static void leave_program(void) {
  if ((g_ui_flags_c_maybe & UIC_EXIT_WINDOWS) == 0) CALL(save_settings);
  quit();
}
static void title_new_game(uint16_t hwnd) {
  CALL(new_game_wizard, hwnd, 0);
  if (!has_planet_table() && g_game_id == 0) {
    SetFocus(hwnd);
    return;
  }
  close_title_window();
  ShowWindow(g_main_window, SW_SHOW);
}
static void title_open_game(uint16_t hwnd, bool last_one) {
  if (last_one) STARTUP_OPTIONS |= STARTUP_OPEN_FILE;
  if (CALLS(open_game_file, hwnd, 0) <= 0) {
    SetFocus(hwnd);
  } else {
    close_title_window();
    if (has_player()) ShowWindow(g_main_window, SW_SHOW);
    CALL(update_main_menu, 0);
    PostMessage(g_main_window, WM_COMMAND, CMD_GAME_LOADED, 0);
    if ((g_game_flags & GAME_TUTORIAL) != 0 && g_current_player == 0) CALL(start_tutorial, 0);
  }
  STARTUP_OPTIONS &= (uint16_t)~STARTUP_OPEN_FILE;
}

/* TITLEWNDPROC: the title window, which covers the screen until a game is open: a picture and four buttons.
 * Tag: 4:0x60f6 TITLEWNDPROC, FAR PASCAL (window, message, wParam, lParam); DX:AX = the answer to the message. */
DECOMP(4, 0x60f6, TITLEWNDPROC, FAR_PASCAL)
uint32_t TITLEWNDPROC(uint16_t hwnd, uint16_t msg, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 70 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t answer = 0;
  switch (msg) {
    case WM_CREATE: create_title_buttons(hwnd); break;
    case WM_PAINT: paint_title(hwnd); break;
    case WM_COMMAND:
      if (wParam == TITLE_NEW) title_new_game(hwnd);
      else if (wParam == TITLE_OPEN || wParam == TITLE_CONTINUE) title_open_game(hwnd, wParam == TITLE_CONTINUE);
      else if (wParam == TITLE_EXIT) leave_program();
      break;
    case WM_PALETTECHANGED:
      if (wParam == hwnd) break;
      /* fall through */
    case WM_QUERYNEWPALETTE:
      if ((int16_t)g_screen_bits_per_pixel >= COLORS_256) answer = realize_palette(hwnd, g_title_palette);
      break;
    case WM_DESTROY:
      if (g_title_picture != 0) {
        GlobalUnlock(g_title_picture);
        FreeResource(g_title_picture);
        g_title_picture = 0;
      }
      if (g_title_window_done == 0) leave_program();
      /* fall through */
    default: answer = DefWindowProc(hwnd, msg, wParam, lParam);
  }
  FRAME_LEAVE();
  return answer;
}
