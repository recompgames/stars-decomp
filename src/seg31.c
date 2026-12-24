/* Decompiled code segment 31 (NE segment 31, selector 0x00F8): the tutorial, 36 years of a sample game. Its window shows eight paragraphs at a time; the
 * game asks after everything the player does whether the paragraph was obeyed (next_tutorial_step), and marks the paragraph that is next.
 * The rest of the segment (31:0x01ae to 0x5c1d) is data: two default production queues, four sets of cargo orders, and the packed text. */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/menu.h"
#include "runtime/user.h"
#include "src/pane.h"

/* g_tutorial_flags and g_tutorial_flags_high. Together they are one word; the count of repeated warnings lies across both bytes. */
enum {
  WINDOW_SHOWN = 1, SETTINGS_CHANGED = 2, ORDER_SEEN = 4, YEAR_DONE = 8 /* only the next year is left to do */, TUTORIAL_OVER = 16,
  QUIET = 32 /* look only, give no warnings */, WARNINGS_SHIFT = 6, WARNINGS_MASK = 448
};
enum {
  GAME_PLAYS = 2 /* the player asked to have this year done for them */, SEEN = 4 /* the player looked at what the step wants to show */, TOOLBAR_WAS_SHOWN = 8,
  PRODUCTION_WAS_SET = 16, TUTORIAL_LEFT = 32, FIRST_CLOSE = 64 /* closing the window explains once how to get it back */
};
/* Bits of g_ui_flags_a_maybe, _b, _d and _e, of g_game_flags and g_startup_options. */
enum { MAKING_TURNS = 2, TUTORIAL_RUNS = 8, TOOLBAR_SHOWN = 128, SETTINGS_TO_SAVE = 32, TUTORIAL_GAME = 8, OPEN_QUIETLY = 1 };

/* The topics of the help file. */
enum {
  HELP_READ_ONLY_TOPIC = 1 /* HELP_CONTEXT of WinHelp */, HELP_SHIP_DESIGNER = 1001, HELP_PRODUCTION = 1059, HELP_DESIGNER_WINDOW = 1066, HELP_RESEARCH = 1070,
  HELP_CARGO = 1075, HELP_ORDER_SETS = 1098, HELP_MERGE = 1107, HELP_FIRST_PRODUCTION = 1507, HELP_FLEETS_HERE = 1510, HELP_ORBITING = 1514,
  HELP_COMPOSITION = 1516, HELP_OTHER_FLEETS = 1517, HELP_WAYPOINTS = 1518, HELP_WAYPOINT_TASK = 1519, HELP_ORDER_DIAMOND = 1520, HELP_COLONIZE = 1522,
  HELP_SELECT = 1526, HELP_LAY_MINES = 1528, HELP_ROUTE = 1531, HELP_DESIGN_SLOT = 3039, HELP_EDIT_DESIGN = 3040, HELP_FLEET_NAME = 3054, HELP_ADD_WAYPOINT = 3062,
  HELP_MOVE_WAYPOINT = 3063, HELP_PATROL = 3095, HELP_BATTLE_PLANS = 3105, HELP_DEFAULT_QUEUE = 3117, HELP_NEXT_YEAR = 3510, HELP_NEXT_FLEET = 6001,
  HELP_MESSAGES = 14001, HELP_VIEW = 14008, HELP_ZOOM = 14022, HELP_SCANNER = 14034
};
enum { NONE = 0xffff /* no warning yet, a closed dialog */, ANY = 0xffff /* any warp, task, amount or view will do */, ALL_MESSAGES = 9999 };
enum { WARNING_ICON = 16, INFORMATION_ICON = 64, QUESTION = 8228 /* yes or no, no is the default */, YES = 6 };
enum { ID_CLOSE = 2, ID_HELP = 118, ID_PANIC = 2503, ID_PANIC_REPLAY = 2505, ID_PANIC_PLAY = 2506 };
enum { IDD_TUTORIAL = 2502, IDD_PANIC = 2504, RESTART_YEAR = 1126 /* message to the main window */ };
enum { PARAGRAPHS_PER_STEP = 8, END_OF_TUTORIAL = 640, LAST_YEAR = 36 };

/* Places in this segment and in DGROUP. */
enum {
  CS_DEFAULT_QUEUES = 430, CS_ORDERS_LOAD_COLONISTS = 482, CS_ORDERS_UNLOAD_COLONISTS = 492, CS_ORDERS_LOAD_ALL = 502, CS_ORDERS_UNLOAD_ALL = 512,
  CS_LETTERS = 522, CS_TEXT_STARTS = 598, CS_TEXT_LENGTHS = 618, CS_TEXT = 1258, PANICDLG_AT = 23582,
  DS_WINDOW_PLACE = 5696, DS_XY_EXTENSION = 5700, DS_TURN_EXTENSION = 5704, DS_CHARACTER_CLASSES = 6485, UPPER_CASE = 1, DS_DEFAULT_QUEUE = 9604,
  DS_TUTORIAL_QUEUE = 9764, DS_TUTORIAL_STATE = 21488, TUTORIAL_STATE_SIZE = 44, DS_SAVED_QUEUE = 21506, DS_ORDER_SETS = 21576, DS_GAME_FILE_NAME = 22372, DS_SHOWN_WAYPOINTS = 19440
};

/* The game of the tutorial: its planets, its fleets by the number that the player sees, and its designs. */
enum {
  LEVER = 0, SPEED_BUMP = 1, OXYGEN = 2, NO_VACANCY = 3, MOZART = 4, WALLABY = 5, LA_TE_DA = 6, MOHOLDI = 7, SLIME = 8, HIHO = 9, HACKER = 10, NEIL = 11,
  PRUNE = 12, STOVE_TOP = 13 /* the home planet */, SHAGGY_DOG = 14, ALEXANDER = 15, PLANET_90210 = 16, SEA_SQUARED = 17, RED_STORM = 18, MOBIUS = 19,
  CASTLE = 20, DWARTE = 21, KALAMAZOO = 22, BLOOP = 23
};
enum {
  FLEET_1 = 0, FLEET_2, FLEET_3, FLEET_4, FLEET_5, FLEET_6, FLEET_7, FLEET_8, FLEET_9, FLEET_10, FLEET_11, FLEET_12, FLEET_13, FLEET_14, FLEET_15,
  ENEMY_FLEET_1 = 512, ENEMY_FLEET_5 = 516, ENEMY_FLEET_6 = 517
};
enum {
  ARMED_PROBE = 0, SANTA_MARIA = 2, TEAMSTER = 3, MINI_MINER = 6, MINE_LAYER = 7, DESTROYER = 8, BOMBER = 9, GATER = 17 /* starbase design 1 */
};
/* What a planet builds (class PROD_CLASS_PLANET); ships and starbases are designs (BUILD_DESIGN). */
enum { AUTO_MINES = 0, AUTO_FACTORIES = 1, AUTO_MIN_TERRAFORM = 4, AUTO_MAX_TERRAFORM = 5, FACTORIES = 7, BUILD_DESIGN = 2 };
/* The views of the ship designer (g_designer_view), and the categories of parts. */
enum { VIEW_EXISTING = 0, VIEW_HULLS = 1, VIEW_EDIT = 4, ID_DESIGN_CHOICE = 2074 };
enum {
  ENGINE = 1, SCANNER = 2, ARMOR = 8, BEAM_WEAPON = 16, BOMB = 64, MINING_ROBOT = 128, MINE_DISPENSER = 256, ORBITAL = 512, ELECTRICAL = 2048, MECHANICAL = 4096
};
enum { VIEW_NORMAL = 0, VIEW_KIND_MASK = 15, VIEW_KINDS = 6 };

#pragma pack(push, 1)
/* One of the four sets of cargo orders in the menu of the blue diamond (also in src/seg10.c). */
struct ZipOrderSet {
  uint16_t orders[5]; /* as Waypoint.cargo_orders */
  uint8_t name[13];
  uint8_t in_use;
};
/* A default production queue: the fields of struct ZipPreset from `kind` on. */
struct DefaultQueue {
  uint8_t kind, count;
  uint16_t items[12];
};
/* The report that is open (g_report_fields_ptr_maybe). */
struct OpenReport {
  uint8_t other_fields_maybe[10];
  uint16_t sort_column, sort_forward;
  uint8_t more_fields_maybe[32];
  uint16_t mineral_shown; /* what the mineral columns are sorted by: 3 = the weighted average */
};
#pragma pack(pop)
STATIC_SIZE(struct ZipOrderSet, 24);
STATIC_SIZE(struct DefaultQueue, 26);
STATIC_OFFSET(struct OpenReport, sort_column, 10);
STATIC_OFFSET(struct OpenReport, mineral_shown, 46);

static uint32_t code_far(uint16_t at) { return MK_FP(SEG_SEL(31), at); }
static struct DefaultQueue *default_queue(void) { return &NEAR_AT(struct DefaultQueue, DS_DEFAULT_QUEUE); }
static uint8_t *tutorial_queue_in_use(void) { return &NEAR_AT(struct ZipPreset, DS_TUTORIAL_QUEUE - offsetof(struct ZipPreset, kind)).in_use; }
static const struct ShipDesign *shown_design(void) { return FAR_AT(struct ShipDesign, g_design_shown); }
static bool game_plays(void) { return (g_tutorial_flags_high & GAME_PLAYS) != 0; }
static bool making_turns(void) { return (g_ui_flags_a_maybe & MAKING_TURNS) != 0; }

/* show_tutorial_window: show or hide the window of the tutorial, when there is one.
 * Tag: 31:0x5cc2 FUN_10f0_5cc2, FAR CDECL (show); no result. */
DECOMP(31, 0x5cc2, show_tutorial_window, FAR_CDECL)
void show_tutorial_window(uint16_t show)
{
  FRAME_ENTER_REGS(0, 1);
  if (g_tutorial_window != 0) {
    ShowWindow(g_tutorial_window, show != 0 ? SW_SHOW : SW_HIDE);
    g_tutorial_flags = (uint8_t)((g_tutorial_flags & ~WINDOW_SHOWN) | (show & WINDOW_SHOWN));
  }
  FRAME_LEAVE();
}

/* unpack_tutorial_text: a paragraph of the tutorial as text. The text is packed in half bytes: the values up to and including the first one that is not
 * 15 are added up to the place of the letter in a list of letters, the most frequent ones first. 64 paragraphs make a block, which has a
 * place in the text; a byte per paragraph holds its length in half bytes.
 * Tag: 31:0x6524 FUN_10f0_6524, FAR CDECL (near buffer, paragraph); AX = the length. A leaf. */
DECOMP(31, 0x6524, unpack_tutorial_text, FAR_CDECL)
uint16_t unpack_tutorial_text(uint16_t buffer, uint16_t paragraph)
{
  enum { BLOCK_SHIFT = 6, BLOCK_MASK = 63, HALF_BYTE = 4, MORE = 15 };
  if (g_tutorial_cached_paragraph_maybe == paragraph) return (uint16_t)strlen(LINN(buffer));
  int16_t block = (int16_t)((int16_t)paragraph >> BLOCK_SHIFT);
  const uint8_t *lengths = LIN(code_far((uint16_t)(CS_TEXT_LENGTHS + (uint16_t)(block << BLOCK_SHIFT))));
  uint16_t half_bytes = 0;
  uint16_t in_block = paragraph & BLOCK_MASK;
  for (uint16_t n = 0; n < in_block; n++) half_bytes = (uint16_t)(half_bytes + lengths[n]);
  uint16_t at = (uint16_t)(*FAR_REC(uint16_ua, SEG_SEL(31), CS_TEXT_STARTS + block * (int16_t)sizeof(uint16_t)) + CS_TEXT + ((int16_t)half_bytes >> 1));
  bool high_half = (half_bytes & 1) == 0;
  uint16_t to = buffer, letter = 0;
  for (uint16_t left = lengths[in_block]; left != 0; left--) {
    uint8_t packed = *FAR_REC(uint8_t, SEG_SEL(31), at);
    uint16_t value = high_half ? packed >> HALF_BYTE : packed & MORE;
    if (!high_half) at++;
    high_half = !high_half;
    letter = (uint16_t)(letter + value);
    if (value == MORE) continue;
    NEAR_AT(uint8_t, to++) = *FAR_REC(uint8_t, SEG_SEL(31), CS_LETTERS + letter);
    letter = 0;
  }
  NEAR_AT(uint8_t, to) = 0;
  return (uint16_t)(to - buffer);
}

/* The frame of paint_tutorial. */
enum { PAINT_FRAME = 316, TEXT_AT = -316, PAINT_AT = -60, BUTTON_AT = -28, BOX_AT = -20, PEN_X_AT = -12, PEN_Y_AT = -10 };

/* The frame around the text, dark on the left and at the top, light on the other sides. */
static void draw_sunken_frame(uint16_t dc)
{
  const RectUA *box = &BP_LOCAL(RectUA, BOX_AT);
  SelectObject(dc, g_brush_btnshadow);
  fill_box(dc, box->left, box->top, diff16(box->right, box->left), 1);
  fill_box(dc, box->left, box->top, 1, diff16(box->bottom, box->top));
  SelectObject(dc, g_brush_btnhighlight);
  fill_box(dc, box->left, (int16_t)(box->bottom - 1), diff16(box->right, box->left), 1);
  fill_box(dc, (int16_t)(box->right - 1), box->top, 1, diff16(box->bottom, box->top));
}
static void set_text_colors(uint16_t dc, uint32_t text, uint32_t background)
{
  SetTextColor(dc, text);
  SetBkColor(dc, background);
}

/* paint_tutorial: WM_PAINT of the tutorial window: a sunken frame over the buttons and in it the eight paragraphs of the step. A paragraph that starts with a
 * capital starts a new line; the paragraph that is next is shown with the colors of text and background exchanged. A paragraph of one letter ends the step.
 * Tag: 31:0x5cf4 FUN_10f0_5cf4, FAR CDECL (window); no result. The pen's x is not set when the first paragraph does not start with a capital. */
DECOMP(31, 0x5cf4, paint_tutorial, FAR_CDECL)
void paint_tutorial(uint16_t window)
{
  enum { FIRST_BUTTON = 2, NOTHING = 1 };
  FRAME_ENTER_REGS(PAINT_FRAME, 2);
  uint16_t dc = BeginPaint(window, bp_far(PAINT_AT));
  SetBkColor(dc, g_color_btnface);
  SelectObject(dc, g_font_arial_8pt);
  GetWindowRect(window, bp_far(BOX_AT));
  GetWindowRect(GetDlgItem(window, FIRST_BUTTON), bp_far(BUTTON_AT));
  RectUA *box = &BP_LOCAL(RectUA, BOX_AT);
  box->bottom = BP_LOCAL(RectUA, BUTTON_AT).top;
  ScreenToClient(window, bp_far(BOX_AT));
  ScreenToClient(window, bp_far(BOX_AT + (int16_t)sizeof(POINT16)));
  box->top = (int16_t)(box->top + 2 * g_text_line_height);
  box->bottom = (int16_t)(box->bottom - g_text_line_height);
  box->left = (int16_t)(box->left + g_text_line_height);
  box->right = (int16_t)(box->right - g_text_line_height);
  draw_sunken_frame(dc);
  int16_t margin = (int16_t)-((int16_t)g_text_line_height / 2);
  CALL(inflate_rect, bp_near(BOX_AT), margin, margin);
  BP_LOCAL(int16_t, PEN_Y_AT) = box->top;
  FillRect(dc, bp_far(BOX_AT), g_brush_btnface);
  SetTextColor(dc, g_color_btntext);
  for (int16_t n = 0; n < PARAGRAPHS_PER_STEP; n++) {
    uint16_t length = CALL16(unpack_tutorial_text, bp_near(TEXT_AT), g_tutorial_step + n);
    if (length == NOTHING) break;
    bool new_line = (NEAR_AT(uint8_t, DS_CHARACTER_CLASSES + BP_LOCAL(int8_t, TEXT_AT)) & UPPER_CASE) != 0;
    if (new_line) {
      BP_LOCAL(int16_t, PEN_X_AT) = box->left;
      if (n != 0) BP_LOCAL(int16_t, PEN_Y_AT) = (int16_t)(BP_LOCAL(int16_t, PEN_Y_AT) + (int16_t)g_text_line_height / 2);
    }
    bool is_next = (uint16_t)(g_tutorial_step + n) == g_tutorial_paragraph;
    if (is_next) set_text_colors(dc, g_color_btnface, g_color_btntext);
    CALL(draw_text_wrapped, dc, bp_near(PEN_X_AT), bp_near(PEN_Y_AT), bp_near(TEXT_AT), length, box->left, box->right - box->left, 0, n != 0 && new_line, 1);
    if ((uint16_t)(g_tutorial_step + n) == g_tutorial_paragraph) set_text_colors(dc, g_color_btntext, g_color_btnface);
  }
  EndPaint(window, bp_far(PAINT_AT));
  FRAME_LEAVE();
}

/* The toolbar on or off, with the check mark of its menu item. */
static void toggle_toolbar(void)
{
  uint16_t menu = CALL16(get_main_submenu, g_main_window, 1);
  g_ui_flags_d_maybe ^= TOOLBAR_SHOWN;
  CheckMenuItem(menu, IDM_VIEW_TOOLBAR, (g_ui_flags_d_maybe & TOOLBAR_SHOWN) != 0 ? MF_CHECKED : 0);
  CALL(layout_panels);
}

/* save_settings_for_tutorial: keep the player's view, zoom, toolbar, default production queue and sorting of the fleet report, and set what the tutorial
 * expects; a game that is open and is not the tutorial's is closed.
 * Tag: 31:0x6346 FUN_10f0_6346, FAR CDECL (no arguments); no result. PUSH DI, PUSH SI without a frame. */
DECOMP(31, 0x6346, save_settings_for_tutorial, FAR_CDECL)
void save_settings_for_tutorial(void)
{
  push16(0);
  push16(0);
  g_tutorial_flags &= (uint8_t)~SETTINGS_CHANGED;
  g_tutorial_saved_view_flags = g_view_flags;
  g_tutorial_saved_zoom = g_zoom_preset;
  uint8_t kept = (uint8_t)(g_tutorial_flags_high & ~(TOOLBAR_WAS_SHOWN | PRODUCTION_WAS_SET));
  if ((g_ui_flags_d_maybe & TOOLBAR_SHOWN) != 0) kept |= TOOLBAR_WAS_SHOWN;
  if ((g_zip_preset0_in_use & 1) != 0) kept |= PRODUCTION_WAS_SET;
  g_tutorial_flags_high = kept;
  NEAR_AT(struct DefaultQueue, DS_SAVED_QUEUE) = *default_queue();
  *default_queue() = NEAR_AT(struct DefaultQueue, DS_TUTORIAL_QUEUE);
  g_zip_preset0_in_use = *tutorial_queue_in_use();
  if ((g_ui_flags_d_maybe & TOOLBAR_SHOWN) == 0) toggle_toolbar();
  g_tutorial_saved_sort_column = g_fleet_report_sort_column;
  if (g_fleet_report_sort_column != 1 || g_fleet_report_sort_forward == 0) {
    g_fleet_report_sort_column = 1;
    g_fleet_report_sort_forward = 1;
    CALL(report_changed, 1, 0);
  }
  if (g_game_id != 0 && (g_game_flags & TUTORIAL_GAME) == 0) CALL(close_game);
  drop_words(2);
}

/* restore_settings_after_tutorial: the player's settings are put back; the default production queue of the tutorial is kept for the next time.
 * Tag: 31:0x6436 FUN_10f0_6436, FAR CDECL (no arguments); no result. PUSH DI, PUSH SI without a frame. */
DECOMP(31, 0x6436, restore_settings_after_tutorial, FAR_CDECL)
void restore_settings_after_tutorial(void)
{
  push16(0);
  push16(0);
  g_view_flags = g_tutorial_saved_view_flags;
  g_zoom_preset = g_tutorial_saved_zoom;
  NEAR_AT(struct DefaultQueue, DS_TUTORIAL_QUEUE) = *default_queue();
  *tutorial_queue_in_use() = g_zip_preset0_in_use;
  *default_queue() = NEAR_AT(struct DefaultQueue, DS_SAVED_QUEUE);
  g_zip_preset0_in_use = (g_tutorial_flags_high & PRODUCTION_WAS_SET) != 0;
  if (((g_tutorial_flags_high & TOOLBAR_WAS_SHOWN) != 0) != ((g_ui_flags_d_maybe & TOOLBAR_SHOWN) != 0)) toggle_toolbar();
  if (g_tutorial_saved_sort_column != g_fleet_report_sort_column) {
    g_fleet_report_sort_column = g_tutorial_saved_sort_column;
    CALL(report_changed, 1, 1);
  }
  drop_words(2);
}

/* end_tutorial: the tutorial is over: its window goes away, the game becomes an ordinary one.
 * Tag: 31:0x62ea FUN_10f0_62ea, FAR CDECL (put the settings back); no result. TUTORIAL_LEFT is set and cleared again at once. */
DECOMP(31, 0x62ea, end_tutorial, FAR_CDECL)
void end_tutorial(uint16_t restore)
{
  FRAME_ENTER_DI(0);
  if ((g_ui_flags_b_maybe & TUTORIAL_RUNS) != 0) {
    g_ui_flags_b_maybe &= (uint8_t)~TUTORIAL_RUNS;
    if (g_tutorial_window != 0) DestroyWindow(g_tutorial_window);
    g_game_flags &= (uint8_t)~TUTORIAL_GAME;
    if (restore != 0) CALL(restore_settings_after_tutorial);
    else g_tutorial_flags_high |= TUTORIAL_LEFT;
    memset(LINN(DS_TUTORIAL_STATE), 0, TUTORIAL_STATE_SIZE);
    uint32_t now = GetTickCount();
    CALL(seed_random_from_time, ARG32(now));
  }
  FRAME_LEAVE();
}

/* The button "Panic!": the player can have the year done for them or go back to its start; the main window does it. */
static void panic(uint16_t window)
{
  uint32_t procedure = MakeProcInstance(code_far(PANICDLG_AT), g_app_instance);
  uint16_t choice = (uint16_t)DialogBox(g_app_instance, IDD_PANIC, window, procedure);
  FreeProcInstance(procedure);
  if (choice == 0) return;
  g_tutorial_flags_high = (uint8_t)((g_tutorial_flags_high & ~GAME_PLAYS) | (choice == ID_PANIC_PLAY ? GAME_PLAYS : 0));
  PostMessage(g_main_window, RESTART_YEAR, choice, 0);
}
static void show_help(uint16_t window) { WinHelp(window, ds_far(g_help_file_name), HELP_READ_ONLY_TOPIC, (uint32_t)(int32_t)(int16_t)g_tutorial_help); }

/* TUTORDLG: the window of the tutorial. Closing it only hides it. Keys go to the main window.
 * Tag: 31:0x0000 TUTORDLG, FAR PASCAL (window, message, wParam, lParam); AX = 1 when the message is done. */
DECOMP(31, 0x0000, TUTORDLG, FAR_PASCAL)
uint16_t TUTORDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 14, CLIENT_AT = -14, HELP_MENU = 5, TOPMOST = 0xffff, HOW_TO_REOPEN = 1291 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t done = 1;
  switch (message) {
    case WM_INITDIALOG:
      g_tutorial_window = window;
      SetWindowPos(window, TOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
      CALL(window_place, window, DS_WINDOW_PLACE, 1);
      break;
    case WM_DESTROY: {
      CALL(window_place, window, DS_WINDOW_PLACE, 0);
      g_tutorial_window = 0;
      uint16_t menu = CALL16(get_main_submenu, g_main_window, HELP_MENU);
      CheckMenuItem(menu, IDM_HELP_TUTORIAL, 0);
      EndDialog(window, 1);
      CALL(end_tutorial, 1);
      break;
    }
    case WM_PAINT:
      CALL(paint_tutorial, window);
      break;
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(CLIENT_AT));
      FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
      break;
    case WM_CHAR:
      PostMessage(g_main_window, WM_CHAR, wParam, lParam);
      done = 0;
      break;
    case WM_COMMAND:
      if (wParam == ID_CLOSE) {
        CALL(show_tutorial_window, 0);
        if ((g_tutorial_flags_high & FIRST_CLOSE) != 0) {
          CALL(show_message, HOW_TO_REOPEN, INFORMATION_ICON);
          g_tutorial_flags_high &= (uint8_t)~FIRST_CLOSE;
        }
      } else if (wParam == ID_HELP) {
        show_help(window);
      } else {
        if (wParam == ID_PANIC) panic(window);
        done = 0;
      }
      break;
    default: done = 0;
  }
  FRAME_LEAVE();
  return done;
}

/* PANICDLG: the dialog of the button "Panic!"; it ends with the button that was pressed, or 0.
 * Tag: 31:0x5c1e PANICDLG, FAR PASCAL (window, message, wParam, lParam); AX = 1 when the message is done, or the brush of a static text. */
DECOMP(31, 0x5c1e, PANICDLG, FAR_PASCAL)
uint16_t PANICDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 8, CLIENT_AT = -8, CONTROL_KIND_SHIFT = 16, STATIC_TEXT = 6 };
  FRAME_ENTER(FRAME);
  uint16_t answer = 1;
  if (message == WM_ERASEBKGND) {
    GetClientRect(window, bp_far(CLIENT_AT));
    FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
  } else if (message == WM_CTLCOLOR && lParam >> CONTROL_KIND_SHIFT == STATIC_TEXT) {
    SetBkColor(wParam, g_color_btnface);
    answer = g_brush_btnface;
  } else if (message == WM_COMMAND && wParam == ID_CLOSE) {
    EndDialog(window, 0);
  } else if (message == WM_COMMAND && wParam == ID_HELP) {
    show_help(window);
  } else if (message == WM_COMMAND && (wParam == ID_PANIC_REPLAY || wParam == ID_PANIC_PLAY)) {
    EndDialog(window, (int16_t)wParam);
  } else {
    answer = 0;
  }
  FRAME_LEAVE();
  return answer;
}

static void close_start_window(void)
{
  if (g_start_window_busy_maybe != 0) return;
  g_start_window_busy_maybe = 1;
  DestroyWindow(g_start_window);
  g_start_window = 0;
  ShowWindow(g_main_window, SW_SHOW);
}
/* The zoom that suits the width of the screen. */
static uint16_t zoom_for_screen(void)
{
  enum { SVGA = 800, XGA = 1024, SXGA = 1280 };
  int16_t width = GetSystemMetrics(0);
  return width >= SXGA ? 3 : width >= XGA ? 2 : width >= SVGA ? 1 : 0;
}
static uint8_t *file_name(uint16_t at) { return &NEAR_AT(uint8_t, DS_GAME_FILE_NAME + at); }
static void add_extension(uint16_t extension) { strcat((void *)file_name(0), LINN(extension)); }
/* A tutorial game may be on the disk: go on with it, unless the player wants to start anew. */
static void continue_saved_game(uint16_t name_length)
{
  enum { START_ANEW = 484 };
  add_extension(DS_XY_EXTENSION);
  if (CALL16(crt_access, DS_GAME_FILE_NAME, 0) != NONE && CALL16(show_message, START_ANEW, QUESTION) != YES) {
    *file_name(name_length) = 0;
    add_extension(DS_TURN_EXTENSION);
    g_startup_options |= OPEN_QUIETLY;
    if (CALLS(open_game_file, g_main_window, 0) > 0) CALL(update_caption_and_panels);
    g_startup_options &= (uint8_t)~OPEN_QUIETLY;
  }
  *file_name(name_length) = 0;
}
/* Open the saved game of the tutorial or make a new one. */
static void open_tutorial_game(bool always_new)
{
  enum { GAME_NAME = 482 };
  uint16_t name_length = CALL16(load_string_near, GAME_NAME, DS_GAME_FILE_NAME);
  if (!always_new) continue_saved_game(name_length);
  if (g_game_id == 0) {
    CALL(create_tutorial_game);
    memset(default_queue(), 0, sizeof(struct DefaultQueue));
    g_zip_preset0_in_use = 1;
    g_ui_flags_e_maybe |= SETTINGS_TO_SAVE;
  }
  CALL(update_main_menu, 0);
  PostMessage(g_main_window, WM_COMMAND, CMD_GAME_LOADED, 0);
  close_start_window();
  ShowWindow(g_main_window, SW_SHOW);
}
/* Find the step that the year has got to, from its first one on. */
static void find_step(void)
{
  g_tutorial_last_warning = NONE;
  g_tutorial_flags_high |= FIRST_CLOSE;
  g_tutorial_step = 0;
  g_tutorial_paragraph = 0;
  g_tutorial_flags_high &= (uint8_t)~SEEN;
  bool done = CALL16(check_tutorial_step) != 0;
  while (done && (g_tutorial_flags & YEAR_DONE) == 0) {
    g_tutorial_step = (uint16_t)(g_tutorial_step + PARAGRAPHS_PER_STEP);
    done = CALL16(check_tutorial_step) != 0;
  }
}

/* start_tutorial: start the tutorial, or show its window again when it runs already.
 * Tag: 31:0x5f14 FUN_10f0_5f14, FAR CDECL (1 = always make a new game); no result. */
DECOMP(31, 0x5f14, start_tutorial, FAR_CDECL)
void start_tutorial(uint16_t always_new)
{
  enum { FRAME = 2, NO_MEMORY = 26, FIRST_VIEW = 1248 };
  FRAME_ENTER_REGS(FRAME, 2);
  if ((g_ui_flags_b_maybe & TUTORIAL_RUNS) == 0) {
    memset(LINN(DS_TUTORIAL_STATE), 0, TUTORIAL_STATE_SIZE);
    if (g_proc_instance_extra_maybe == 0) {
      g_proc_instance_extra_maybe = MakeProcInstance(code_far(0), g_app_instance);
      if (g_proc_instance_extra_maybe == 0) {
        CALL(show_message, NO_MEMORY, WARNING_ICON);
        FRAME_LEAVE();
        return;
      }
    }
    g_ui_flags_b_maybe |= TUTORIAL_RUNS;
    CALL(save_settings_for_tutorial);
    close_start_window();
    g_view_flags = FIRST_VIEW;
    g_zoom_preset = zoom_for_screen();
    if (g_game_id == 0) open_tutorial_game(always_new != 0);
    find_step();
    if ((g_tutorial_flags & TUTORIAL_OVER) != 0) {
      CALL(end_tutorial, 0);
      FRAME_LEAVE();
      return;
    }
    if (g_tutorial_window == 0) CreateDialog(g_app_instance, IDD_TUTORIAL, g_main_window, g_proc_instance_extra_maybe);
    if (g_tutorial_step != 0) {
      if ((g_tutorial_flags & YEAR_DONE) == 0) g_tutorial_step = (uint16_t)(g_tutorial_step - PARAGRAPHS_PER_STEP);
      g_tutorial_paragraph = g_tutorial_step;
      CALL(next_tutorial_step);
    }
  }
  CALL(show_tutorial_window, 1);
  InvalidateRect(g_tutorial_window, 0, 1);
  FRAME_LEAVE();
}

/* Go to the first step that is not done yet, without warnings. */
static void skip_done_steps(void)
{
  do {
    g_tutorial_step = (uint16_t)(g_tutorial_step + PARAGRAPHS_PER_STEP);
    g_tutorial_paragraph = g_tutorial_step;
    g_tutorial_last_warning = NONE;
    g_tutorial_flags |= QUIET;
    g_tutorial_flags_high &= (uint8_t)~SEEN;
  } while (CALL16(check_tutorial_step) != 0 && (g_tutorial_flags & YEAR_DONE) == 0);
  g_tutorial_flags &= (uint8_t)~QUIET;
}

/* next_tutorial_step: the player did something: look how far the step is now, go to the next one when it is done, and show the paragraph that is next.
 * Tag: 31:0x61b0 FUN_10f0_61b0, FAR CDECL (no arguments); no result. */
DECOMP(31, 0x61b0, next_tutorial_step, FAR_CDECL)
void next_tutorial_step(void)
{
  enum { FRAME = 60, TITLE_AT = -60, TEXT_BOX_AT = -10, TITLE_FORMAT = 1213, ALL_DONE = 516 };
  FRAME_ENTER_REGS(FRAME, 2);
  g_tutorial_flags &= (uint8_t)~ORDER_SEEN;
  uint16_t before = g_tutorial_paragraph;
  bool done = CALL16(check_tutorial_step) != 0;
  bool changed = g_tutorial_paragraph != before;
  if (done) {
    if ((g_tutorial_flags & YEAR_DONE) != 0) {
      g_tutorial_help = HELP_NEXT_YEAR;
    } else {
      skip_done_steps();
      changed = true;
    }
    if ((int16_t)g_tutorial_step >= END_OF_TUTORIAL || (g_tutorial_flags & TUTORIAL_OVER) != 0) {
      if (g_tutorial_last_warning != ALL_DONE) CALL(warn_in_tutorial, ALL_DONE);
      CALL(end_tutorial, 0);
      FRAME_LEAVE();
      return;
    }
  }
  if (changed) {
    push16((uint16_t)((int16_t)g_tutorial_step / PARAGRAPHS_PER_STEP + 1));
    uint16_t format = CALL16(string_by_number, TITLE_FORMAT);
    _wsprintf(bp_far(TITLE_AT), ds_far(format), MK_FP(rt_ss, rt_sp));
    drop_words(1);
    SetWindowText(g_tutorial_window, bp_far(TITLE_AT));
    CALL(show_tutorial_window, 1);
    GetWindowRect(g_tutorial_window, bp_far(TEXT_BOX_AT));
    ScreenToClient(g_tutorial_window, bp_far(TEXT_BOX_AT));
    ScreenToClient(g_tutorial_window, bp_far(TEXT_BOX_AT + (int16_t)sizeof(POINT16)));
    CALL(inflate_rect, bp_near(TEXT_BOX_AT), -g_text_line_height, -2 * g_text_line_height);
    InvalidateRect(g_tutorial_window, bp_far(TEXT_BOX_AT), 1);
  }
  FRAME_LEAVE();
}

/* confirm_end_of_tutorial: the player wants to leave the tutorial; before year 30 they are asked whether they are sure.
 * Tag: 31:0x64f8 FUN_10f0_64f8, FAR CDECL (no arguments); AX = 1: it has ended. No frame. */
DECOMP(31, 0x64f8, confirm_end_of_tutorial, FAR_CDECL)
uint16_t confirm_end_of_tutorial(void)
{
  enum { LAST_YEARS = 30, REALLY_LEAVE = 485 };
  if (g_current_turn < LAST_YEARS && CALL16(show_message, REALLY_LEAVE, QUESTION) != YES) return 0;
  CALL(end_tutorial, 1);
  return 1;
}

/* warn_in_tutorial: tell the player what they did wrong. The same warning again is held back three times and given the fourth time.
 * Tag: 31:0x9c58 FUN_10f0_9c58, FAR CDECL (string number); no result. */
DECOMP(31, 0x9c58, warn_in_tutorial, FAR_CDECL)
void warn_in_tutorial(uint16_t warning)
{
  enum { HELD_BACK = 3 };
  FRAME_ENTER(0);
  if ((g_tutorial_flags & QUIET) != 0) {
    g_tutorial_last_warning = NONE;
  } else {
    uint16_ua *flags = &NEAR_AT(uint16_ua, DS_TUTORIAL_STATE);
    uint16_t times = HELD_BACK;
    if (g_tutorial_last_warning == warning) {
      times = (uint16_t)((*flags & WARNINGS_MASK) >> WARNINGS_SHIFT);
      *flags = (uint16_t)((*flags & ~WARNINGS_MASK) | ((times + 1) << WARNINGS_SHIFT & WARNINGS_MASK));
    }
    if (times >= HELD_BACK) {
      *flags = (uint16_t)(*flags & ~WARNINGS_MASK);
      g_tutorial_last_warning = warning;
      CALL(show_message, warning, WARNING_ICON);
    }
  }
  FRAME_LEAVE();
}

/* ---- what the player did ----
 * Each check answers 1 when the thing is done, and sets g_tutorial_help to the topic that explains how to do it when it is not. */

/* check_order_set: has the player made this set of cargo orders? When the game plays, it makes the set.
 * Tag: 31:0x9a84 FUN_10f0_9a84, FAR CDECL (set, far orders, string number of the name); AX = done. */
DECOMP(31, 0x9a84, check_order_set, FAR_CDECL)
uint16_t check_order_set(uint16_t which, uint32_t orders, uint16_t name)
{
  enum { FRAME = 42, NAME_AT = -40, ACTION_MASK = 61440, CARGO_KINDS = 5, WRONG_NAME = 514 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t help = g_tutorial_help, done = 0;
  g_tutorial_help = HELP_ORDER_SETS;
  struct ZipOrderSet *set = &NEAR_AT(struct ZipOrderSet, DS_ORDER_SETS + which * sizeof(struct ZipOrderSet));
  const uint16_ua *wanted = FAR_AT(uint16_ua, orders);
  uint16_t name_at = (uint16_t)(DS_ORDER_SETS + which * sizeof(struct ZipOrderSet) + offsetof(struct ZipOrderSet, name));
  if (game_plays()) {
    set->in_use = 1;
    for (uint16_t kind = 0; kind < CARGO_KINDS; kind++) set->orders[kind] = (uint16_t)((wanted[kind] & ACTION_MASK) | (set->orders[kind] & ORDER_AMOUNT_MASK));
    CALL(load_string_near, name, bp_near(NAME_AT));
    memcpy(LINN(name_at), LIN(bp_far(NAME_AT)), strlen(LIN(bp_far(NAME_AT))) + 1);
    done = 1;
  } else if (set->in_use == 0) {
    if (g_hwnd_zip_order_dialog_maybe == 0) g_tutorial_help = HELP_ORDER_DIAMOND;
  } else {
    g_tutorial_help = HELP_WAYPOINT_TASK;
    uint16_t kind = 0;
    while (kind < CARGO_KINDS && (((wanted[kind] ^ set->orders[kind]) & ACTION_MASK) == 0 || (set->orders[kind] & ACTION_MASK) == 0)) kind++;
    if (kind == CARGO_KINDS) {
      CALL(load_string_near, name, bp_near(NAME_AT));
      if (CALL16(crt_stricmp, bp_near(NAME_AT), name_at) == 0) {
        g_tutorial_help = help;
        done = 1;
      } else {
        CALL(warn_in_tutorial, WRONG_NAME);
      }
    }
  }
  FRAME_LEAVE();
  return done;
}

/* check_default_queue: has the player imported this default production queue? When the game plays, it sets the queue.
 * Tag: 31:0x9baa FUN_10f0_9baa, FAR CDECL (0 or 1: the queue in the table of the tutorial); AX = done. A leaf; the help topic is not put back. */
DECOMP(31, 0x9baa, check_default_queue, FAR_CDECL)
uint16_t check_default_queue(uint16_t which)
{
  const struct DefaultQueue *wanted = FAR_REC(struct DefaultQueue, SEG_SEL(31), CS_DEFAULT_QUEUES + which * sizeof(struct DefaultQueue));
  struct DefaultQueue *queue = default_queue();
  g_tutorial_help = HELP_DEFAULT_QUEUE;
  if (game_plays()) {
    g_zip_preset0_in_use = 1;
    *queue = *wanted;
  } else {
    if (g_zip_preset0_in_use == 0 || queue->kind != wanted->kind || queue->count != wanted->count) return 0;
    if (memcmp(queue->items, wanted->items, wanted->count * sizeof(uint16_t)) != 0) return 0;
  }
  g_ui_flags_e_maybe |= SETTINGS_TO_SAVE;
  return 1;
}

/* check_scanner_view: does the scanner show this view (0 to 5: the kind of view, above: these flags) at this zoom?
 * Tag: 31:0x9ca8 FUN_10f0_9ca8, FAR CDECL (view or ANY, zoom or ANY); AX = done. A leaf. */
DECOMP(31, 0x9ca8, check_scanner_view, FAR_CDECL)
uint16_t check_scanner_view(uint16_t view, uint16_t zoom)
{
  uint16_t help = g_tutorial_help;
  if (game_plays()) return 1;
  g_tutorial_help = HELP_VIEW;
  uint16_t looked_at = (int16_t)view < VIEW_KINDS ? VIEW_KIND_MASK : view;
  if (view != ANY && g_view_flags != view && (g_view_flags & looked_at) != view) return 0;
  if (zoom != ANY && zoom != g_zoom_preset) {
    g_tutorial_help = HELP_ZOOM;
    return 0;
  }
  g_tutorial_help = help;
  return 1;
}

/* check_fleet_name: has the fleet this name? NONE: it has no name of its own. No step of the tutorial asks for it.
 * Tag: 31:0x9d08 FUN_10f0_9d08, FAR CDECL (fleet, string number); AX = done, also when there is no such fleet. */
DECOMP(31, 0x9d08, check_fleet_name, FAR_CDECL)
uint16_t check_fleet_name(uint16_t id, uint16_t name)
{
  enum { FRAME = 38, NAME_AT = -38, WRONG_FLEET_NAME = 1214 };
  FRAME_ENTER_DI(FRAME);
  uint16_t help = g_tutorial_help, done = 1;
  g_tutorial_help = HELP_FLEET_NAME;
  uint32_t fleet = CALL(fleet_by_id, id);
  if (fleet != 0) {
    if (FAR_AT(struct Fleet, fleet)->name == 0) {
      done = name == NONE;
    } else {
      CALL(load_string_near, name, bp_near(NAME_AT));
      done = CALL16(crt_far_stricmp, ARG32(bp_far(NAME_AT)), ARG32(FAR_AT(struct Fleet, fleet)->name)) == 0;
      if (done == 0) CALL(warn_in_tutorial, WRONG_FLEET_NAME);
    }
    if (done != 0) g_tutorial_help = help;
  }
  FRAME_LEAVE();
  return done;
}

/* Is this object shown in the Summary pane? */
static bool is_in_summary(uint16_t kind, uint16_t id)
{
  if (g_selection_mode != kind) return false;
  switch (kind) {
    case OBJECT_PLANET: return g_selected_planet == id;
    case OBJECT_FLEET: {
      if (g_selected_fleet == SELECTION_NONE) return false;
      uint32_t fleet = *FAR_REC(uint32_ua, FP_SEG(g_fleet_table), FP_OFF(g_fleet_table) + g_selected_fleet * sizeof(FARPTR));
      return FAR_AT(struct Fleet, fleet)->id == id;
    }
    case OBJECT_MAP_OBJECT:
      if (id == ANY) return true;
      return FAR_REC(struct MapObject, g_map_objects_segment_maybe, g_map_objects + g_selected_map_object * sizeof(struct MapObject))->id_kind == id;
    default: return false;
  }
}

/* check_summary: does the Summary pane show this object? Always done while turns are made.
 * Tag: 31:0x9d8a FUN_10f0_9d8a, FAR CDECL (OBJECT_ kind, id; ANY = any map object); AX = done. A leaf. */
DECOMP(31, 0x9d8a, check_summary, FAR_CDECL)
uint16_t check_summary(uint16_t kind, uint16_t id)
{
  if (making_turns() || is_in_summary(kind, id)) return 1;
  g_tutorial_help = HELP_SCANNER;
  return 0;
}

/* How the player gets to this planet or fleet from where they are now. */
static uint16_t help_to_command(uint16_t kind, uint16_t id)
{
  if ((kind == OBJECT_FLEET ? OBJECT_FLEET : OBJECT_PLANET) == g_message_goto_kind && g_message_goto_subject == id) return HELP_MESSAGES;
  if (kind == OBJECT_PLANET && g_selection_kind_maybe == OBJECT_FLEET && g_cursor_target_maybe == id) return HELP_ORBITING;
  if (kind == OBJECT_FLEET && g_selection_kind_maybe == OBJECT_PLANET &&
      FAR_AT(struct Fleet, CALL(fleet_by_id, id))->planet_id == g_cursor_planet_maybe)
    return HELP_FLEETS_HERE;
  return HELP_SELECT;
}

/* check_command: does the player command this planet or fleet (is it in the Command pane)? Always done while turns are made or the game plays.
 * Tag: 31:0x9e1a FUN_10f0_9e1a, FAR CDECL (OBJECT_PLANET or OBJECT_FLEET, id); AX = done. */
DECOMP(31, 0x9e1a, check_command, FAR_CDECL)
uint16_t check_command(uint16_t kind, uint16_t id)
{
  enum { FRAME = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t help = g_tutorial_help;
  uint16_t done = 1;
  if (!game_plays() && !making_turns()) {
    g_tutorial_help = help_to_command(kind, id);
    done = (kind == OBJECT_PLANET && g_selection_kind_maybe == OBJECT_PLANET && id == g_cursor_planet_maybe) ||
           (kind == OBJECT_FLEET && g_selection_kind_maybe == OBJECT_FLEET && id == g_current_fleet_id);
    if (done != 0) g_tutorial_help = help;
  }
  FRAME_LEAVE();
  return done;
}

/* Is the message of this kind shown, or (filter) are the messages of this kind filtered out? When the game plays, it filters them out. */
static bool message_is_dealt_with(uint16_t id, bool filter)
{
  enum { BITS_SHIFT = 3, BIT_MASK = 7 };
  if (!filter) return CALL16(message_id, g_message_current_index) == id;
  if ((g_message_filter[(int16_t)id >> BITS_SHIFT] & 1 << (id & BIT_MASK)) != 0) return true;
  if (!game_plays()) return false;
  CALL(set_message_filter, id, 1);
  return true;
}

/* check_messages: has the player read this many messages, and is a message of this kind shown or filtered out? Always done while turns are made.
 * Tag: 31:0x9eee FUN_10f0_9eee, FAR CDECL (number of messages, ALL_MESSAGES or ANY; message id or ANY; filtered out); AX = done. */
DECOMP(31, 0x9eee, check_messages, FAR_CDECL)
uint16_t check_messages(uint16_t count, uint16_t id, uint16_t filter)
{
  FRAME_ENTER_REGS(0, 2);
  uint16_t help = g_tutorial_help;
  bool done = true;
  if (!making_turns()) {
    g_tutorial_help = HELP_MESSAGES;
    if (count == ALL_MESSAGES) done = CALL16(next_message_index, 0) == NONE;
    else if (count != ANY) done = (int16_t)g_message_current_index >= (int16_t)count;
    if (done && id != ANY) done = message_is_dealt_with(id, filter != 0);
    if (done) g_tutorial_help = help;
  }
  FRAME_LEAVE();
  return done;
}

/* check_research: is this the field that is researched, the one after it (6 = the same) and the share of the resources?
 * Tag: 31:0x9fae FUN_10f0_9fae, FAR CDECL (field, next field, percent); AX = done. A leaf. */
DECOMP(31, 0x9fae, check_research, FAR_CDECL)
uint16_t check_research(uint16_t field, uint16_t next, uint16_t percent)
{
  enum { FIELD_MASK = 15, NEXT_SHIFT = 4 };
  const struct Player *player = player_row(0);
  if ((player->research_fields & FIELD_MASK) == field && (uint16_t)((int8_t)player->research_fields >> NEXT_SHIFT) == next &&
      (uint16_t)player->research_percent == percent)
    return 1;
  g_tutorial_help = HELP_RESEARCH;
  return 0;
}

/* The end of a check that looks at a planet or fleet: when it is not done, the player is first told how to command the object, if they do not. */
static uint16_t end_check(bool done, uint16_t kind, uint16_t id, uint16_t help_before)
{
  uint16_t help = g_tutorial_help;
  if (done) g_tutorial_help = help_before;
  else if (CALL16(check_command, kind, id) != 0) g_tutorial_help = help;
  return done;
}

static uint16_t waypoint_task(const struct Waypoint *waypoint) { return waypoint->flags & WAYPOINT_TASK_MASK; }
static const struct Waypoint *fleet_waypoint(uint32_t fleet, uint16_t n) { return FLEET_WAYPOINT(FAR_AT(struct Fleet, fleet)->waypoints, n); }

/* Compare the waypoint at WAYPOINT_AT with what the player should have made. */
enum { WAYPOINT_FRAME = 26, WAYPOINT_AT = -26 };
static bool is_waypoint(uint16_t kind, uint16_t target, uint16_t task, uint16_t warp)
{
  enum { TARGET_KIND_SHIFT = 8, TARGET_KIND_MASK = 15, ID_MASK = 32767, WRONG_PLACE = 488, NEEDS_NO_TASK = 489, NEEDS_TASK = 490 };
  const struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, WAYPOINT_AT);
  if ((target & ID_MASK) != ID_MASK && ((waypoint->flags >> TARGET_KIND_SHIFT & TARGET_KIND_MASK) != kind || waypoint->target_id != target)) {
    CALL(warn_in_tutorial, WRONG_PLACE);
    g_tutorial_help = HELP_MOVE_WAYPOINT;
    return false;
  }
  if (waypoint_task(waypoint) != task && task != ANY) {
    g_tutorial_help = HELP_WAYPOINT_TASK;
    if (waypoint_task(waypoint) != WAYPOINT_TASK_NONE) CALL(warn_in_tutorial, task == WAYPOINT_TASK_NONE ? NEEDS_NO_TASK : NEEDS_TASK);
    return false;
  }
  g_tutorial_help = HELP_WAYPOINTS;
  return warp == ANY || (waypoint->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT == warp;
}

/* check_waypoint: is the waypoint of a fleet what the tutorial asks for? A wrong place or task is warned about.
 * Tag: 31:0x9fe0 FUN_10f0_9fe0, FAR CDECL (fleet, number of the waypoint, OBJECT_ kind of the target, target or ANY, task or ANY, warp or ANY); AX = done. */
DECOMP(31, 0x9fe0, check_waypoint, FAR_CDECL)
uint16_t check_waypoint(uint16_t id, uint16_t number, uint16_t kind, uint16_t target, uint16_t task, uint16_t warp)
{
  FRAME_ENTER_REGS(WAYPOINT_FRAME, 2);
  uint16_t help = g_tutorial_help;
  uint32_t fleet = CALL(fleet_by_id, id);
  bool done = false;
  g_tutorial_help = HELP_SELECT;
  if (fleet != 0) {
    g_tutorial_help = HELP_ADD_WAYPOINT;
    if ((int16_t)FAR_AT(struct Fleet, fleet)->waypoint_count >= (int16_t)(number + 1)) {
      BP_LOCAL(struct Waypoint, WAYPOINT_AT) = *fleet_waypoint(fleet, number);
      done = is_waypoint(kind, target, task, warp);
    }
  }
  uint16_t answer = end_check(done, OBJECT_FLEET, id, help);
  FRAME_LEAVE();
  return answer;
}

/* check_route: do the new ships of this planet get a route to that one?
 * Tag: 31:0xa10c FUN_10f0_a10c, FAR CDECL (planet, planet); AX = done. */
DECOMP(31, 0xa10c, check_route, FAR_CDECL)
uint16_t check_route(uint16_t id, uint16_t target)
{
  enum { FRAME = 4, ROUTE_MASK = 1023 };
  FRAME_ENTER_REGS(FRAME, 1);
  uint16_t help = g_tutorial_help, done = 0;
  uint32_t planet = CALL(planet_by_id, id);
  if (planet != 0) {
    g_tutorial_help = HELP_ROUTE;
    done = (uint16_t)((FAR_AT(struct Planet, planet)->route_target & ROUTE_MASK) - target) == 1;
    if (done != 0) g_tutorial_help = help;
  }
  FRAME_LEAVE();
  return done;
}

/* A target of a waypoint with TARGET_IS_FLEET set is a fleet, otherwise a planet. */
enum { TARGET_IS_FLEET = 32768, TARGET_ID_MASK = 32767 };
static uint16_t target_kind(uint16_t target) { return (target & TARGET_IS_FLEET) != 0 ? OBJECT_FLEET : OBJECT_PLANET; }

/* check_mine_laying: does the fleet lay mines at this waypoint for so many years? No step of the tutorial asks for it.
 * Tag: 31:0xa150 FUN_10f0_a150, FAR CDECL (fleet, number of the waypoint, target, years); AX = done. */
DECOMP(31, 0xa150, check_mine_laying, FAR_CDECL)
uint16_t check_mine_laying(uint16_t id, uint16_t number, uint16_t target, uint16_t years)
{
  enum { FRAME = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t help = g_tutorial_help, done = 0;
  uint32_t fleet = CALL(fleet_by_id, id);
  if (fleet != 0) {
    g_tutorial_help = HELP_LAY_MINES;
    done = CALL16(check_waypoint, id, number, target_kind(target), target & TARGET_ID_MASK, WAYPOINT_TASK_LAY_MINES, ANY) != 0 &&
           fleet_waypoint(fleet, number)->cargo_orders[0] == years;
    if (done != 0) g_tutorial_help = help;
  }
  FRAME_LEAVE();
  return done;
}

/* check_colonizer: is the fleet on its way to colonize this planet? A fleet that is still at the home planet must have its holds full of colonists.
 * Tag: 31:0xa1cc FUN_10f0_a1cc, FAR CDECL (fleet, planet, warp or ANY); AX = done. */
DECOMP(31, 0xa1cc, check_colonizer, FAR_CDECL)
uint16_t check_colonizer(uint16_t id, uint16_t planet, uint16_t warp)
{
  enum { FRAME = 10, HOLD = 25 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t help = g_tutorial_help, done = 0;
  uint32_t fleet = CALL(fleet_by_id, id);
  if (fleet != 0) {
    const struct Fleet *record = FAR_AT(struct Fleet, fleet);
    g_tutorial_help = HELP_COLONIZE;
    uint16_t ships = 0;
    for (uint16_t n = 0; n < sizeof record->ship_count / sizeof record->ship_count[0]; n++) ships = (uint16_t)(ships + record->ship_count[n]);
    done = (record->planet_id != STOVE_TOP || CALL16(check_fleet_cargo, ARG32(fleet), 0, 0, 0, ships * HOLD) != 0) &&
           CALL16(check_waypoint, id, 1, OBJECT_PLANET, planet, WAYPOINT_TASK_COLONIZE, warp) != 0;
    if (done != 0) g_tutorial_help = help;
  }
  FRAME_LEAVE();
  return done;
}

/* check_patrol: does the fleet patrol at this waypoint, at this warp and range? No step of the tutorial asks for it.
 * Tag: 31:0xa264 FUN_10f0_a264, FAR CDECL (fleet, number of the waypoint, target, warp or ANY, warp of the chase: not looked at, range or ANY); AX = done. */
DECOMP(31, 0xa264, check_patrol, FAR_CDECL)
uint16_t check_patrol(uint16_t id, uint16_t number, uint16_t target, uint16_t warp, uint16_t chase_warp, uint16_t range)
{
  (void)chase_warp;
  enum { FRAME = 6 };
  FRAME_ENTER_REGS(FRAME, 1);
  uint16_t help = g_tutorial_help, done = 0;
  uint32_t fleet = CALL(fleet_by_id, id);
  if (fleet != 0) {
    g_tutorial_help = HELP_PATROL;
    if (CALL16(check_waypoint, id, number, target_kind(target), target & TARGET_ID_MASK, WAYPOINT_TASK_PATROL, warp) != 0) {
      done = range == ANY || fleet_waypoint(fleet, number)->patrol_range == range;
      g_tutorial_help = done != 0 ? help : HELP_WAYPOINT_TASK;
    }
  }
  FRAME_LEAVE();
  return done;
}

/* The five cargo orders of a waypoint against the ones that are wanted; the amount counts only for the actions with an exact amount. */
static bool same_orders(const uint16_ua *have, const uint16_ua *wanted)
{
  enum { CARGO_KINDS = 5, WRONG_ORDER = 610 };
  for (uint16_t kind = 0; kind < CARGO_KINDS; kind++) {
    uint16_t differs = have[kind] ^ wanted[kind], action = have[kind] >> ORDER_TYPE_SHIFT;
    if (differs >> ORDER_TYPE_SHIFT != 0) {
      if (action != ORDER_NONE) CALL(warn_in_tutorial, WRONG_ORDER);
      return false;
    }
    if ((action == ORDER_UNLOAD_EXACT || action == ORDER_SET_AMOUNT) && (differs & ORDER_AMOUNT_MASK) != 0) return false;
  }
  return true;
}

/* check_transport: has the waypoint the transport task with these cargo orders?
 * Tag: 31:0xa2ea FUN_10f0_a2ea, FAR CDECL (fleet, number of the waypoint, target, warp or ANY, far orders); AX = done. */
DECOMP(31, 0xa2ea, check_transport, FAR_CDECL)
uint16_t check_transport(uint16_t id, uint16_t number, uint16_t target, uint16_t warp, uint32_t orders)
{
  enum { FRAME = 30, ORDERS_AT = -30 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t help = g_tutorial_help, done = 0;
  uint32_t fleet = CALL(fleet_by_id, id);
  if (fleet != 0 && CALL16(check_waypoint, id, number, target_kind(target), target & TARGET_ID_MASK, WAYPOINT_TASK_TRANSPORT, warp) != 0) {
    BP_LOCAL(struct Waypoint, ORDERS_AT) = *fleet_waypoint(fleet, number);
    g_tutorial_help = HELP_WAYPOINT_TASK;
    bool same = same_orders((const uint16_ua *)&BP_LOCAL(struct Waypoint, ORDERS_AT).cargo_orders, FAR_AT(uint16_ua, orders));
    done = end_check(same, OBJECT_FLEET, id, help);
  }
  FRAME_LEAVE();
  return done;
}

/* Compare an entry of a production queue; the answer is the warning, or 0. */
static uint16_t wrong_queue_entry(const struct Planet *planet, uint32_t entry, uint16_t item_class, uint16_t item, uint16_t quantity, uint16_t leftover)
{
  enum { WRONG_ITEM = 487, WRONG_QUANTITY = 492, WRONG_LEFTOVER = 1290 };
  if (prod_entry_class(entry) != item_class || prod_entry_item(entry) != item) return WRONG_ITEM;
  if (prod_entry_quantity(entry) != quantity) return WRONG_QUANTITY;
  if (leftover != ANY && ((planet->installations_2 & PLANET_LEFTOVER_RESEARCH_ONLY) != 0 ? 1 : 0) != leftover) return WRONG_LEFTOVER;
  return 0;
}

/* check_queue: is this entry in the production queue of the planet?
 * Tag: 31:0xa404 FUN_10f0_a404, FAR CDECL (planet, entry, class, item, quantity, 1 = research gets only what is left, or ANY); AX = done. */
DECOMP(31, 0xa404, check_queue, FAR_CDECL)
uint16_t check_queue(uint16_t id, uint16_t number, uint16_t item_class, uint16_t item, uint16_t quantity, uint16_t leftover)
{
  enum { FRAME = 12, FIRST_YEARS = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t help = g_tutorial_help;
  bool done = false;
  g_tutorial_help = g_current_turn < FIRST_YEARS ? HELP_FIRST_PRODUCTION : HELP_PRODUCTION;
  uint32_t planet = CALL(planet_by_id, id);
  if (planet != 0) {
    const struct Planet *record = FAR_AT(struct Planet, planet);
    if (record->queue != 0 && FAR_AT(struct ProdQueueHdr, record->queue)->count > (int16_t)number) {
      uint16_t warning = wrong_queue_entry(record, PROD_QUEUE_ENTRY(record->queue, number), item_class, item, quantity, leftover);
      if (warning != 0) CALL(warn_in_tutorial, warning);
      done = warning == 0;
    }
  }
  uint16_t answer = end_check(done, OBJECT_PLANET, id, help);
  FRAME_LEAVE();
  return answer;
}

/* check_battle_plans: has the player at least this many battle plans? No step of the tutorial asks for it.
 * Tag: 31:0xa51e FUN_10f0_a51e, FAR CDECL (number); AX = done. A leaf. */
DECOMP(31, 0xa51e, check_battle_plans, FAR_CDECL)
uint16_t check_battle_plans(uint16_t number)
{
  if ((int16_t)number >= 0 && g_battle_plan_counts[0] >= (int16_t)number) return 1;
  g_tutorial_help = HELP_BATTLE_PLANS;
  return 0;
}

/* check_fleet_cargo: does the fleet carry exactly this? Cargo of a kind it should not have is warned about.
 * Tag: 31:0xa548 FUN_10f0_a548, FAR CDECL (far fleet, ironium, boranium, germanium, colonists); AX = done, 0 when there is no fleet. */
DECOMP(31, 0xa548, check_fleet_cargo, FAR_CDECL)
uint16_t check_fleet_cargo(uint32_t fleet, uint16_t ironium, uint16_t boranium, uint16_t germanium, uint16_t colonists)
{
  enum { FRAME = 4, KINDS = 4, WRONG_CARGO = 491 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  if (fleet != 0) {
    uint16_t help = g_tutorial_help;
    const struct Fleet *record = FAR_AT(struct Fleet, fleet);
    const uint16_t wanted[KINDS] = {ironium, boranium, germanium, colonists};
    bool same = true, wrong = false;
    g_tutorial_help = HELP_CARGO;
    for (uint16_t kind = 0; kind < KINDS; kind++) {
      if (wanted[kind] == 0 && record->cargo[kind] != 0) wrong = true;
      if (record->cargo[kind] != (uint32_t)(int32_t)(int16_t)wanted[kind]) same = false;
    }
    if (wrong) CALL(warn_in_tutorial, WRONG_CARGO);
    answer = end_check(same, OBJECT_FLEET, record->id, help);
  }
  FRAME_LEAVE();
  return answer;
}

/* check_design_slot: has the design in the designer this part in a slot? Fewer than wanted, but at least `least`, is not yet done but right so far.
 * Tag: 31:0xa630 FUN_10f0_a630, FAR CDECL (slot, near DesignSlot, least number); AX = done. An empty slot that should be empty leaves the help topic changed. */
DECOMP(31, 0xa630, check_design_slot, FAR_CDECL)
uint16_t check_design_slot(uint16_t slot, uint16_t wanted_at, uint16_t least)
{
  enum { FRAME = 8, WRONG_NUMBER = 497, WRONG_PART = 498 };
  FRAME_ENTER_REGS(FRAME, 1);
  uint16_t help = g_tutorial_help, done = 0;
  g_tutorial_help = g_designer_window == 0 ? HELP_DESIGNER_WINDOW : HELP_EDIT_DESIGN;
  if (g_designer_window != 0 && g_designer_view == VIEW_EDIT) {
    const struct DesignSlot *have = &shown_design()->slots[(int16_t)slot];
    const struct DesignSlot *wanted = &NEAR_AT(struct DesignSlot, wanted_at);
    uint16_t most = wanted->count > least ? wanted->count : least, fewest = wanted->count > least ? least : wanted->count;
    if (wanted->count == 0 && have->count == 0) {
      done = 1;
    } else {
      bool in_range = have->count >= fewest && have->count <= most;
      bool same_part = have->category == wanted->category && have->item == wanted->item;
      done = have->count == wanted->count && same_part;
      if (!in_range) CALL(warn_in_tutorial, WRONG_NUMBER);
      else if (have->count == wanted->count && !same_part) CALL(warn_in_tutorial, WRONG_PART);
      g_tutorial_help = done != 0 ? help : HELP_DESIGN_SLOT;
    }
  }
  FRAME_LEAVE();
  return done;
}

/* check_designer: does the ship designer show this view with this choice in its list?
 * Tag: 31:0xa6e8 FUN_10f0_a6e8, FAR CDECL (view or ANY, choice or ANY); AX = done, 0 while the designer is closed. */
DECOMP(31, 0xa6e8, check_designer, FAR_CDECL)
uint16_t check_designer(uint16_t view, uint16_t choice)
{
  enum { FRAME = 2 };
  FRAME_ENTER_DI(FRAME);
  uint16_t help = g_tutorial_help, done = 0;
  g_tutorial_help = HELP_DESIGNER_WINDOW;
  if (g_designer_window != 0 && (view == ANY || g_designer_view == view)) {
    uint16_t chosen = (uint16_t)SendMessage(GetDlgItem(g_designer_window, ID_DESIGN_CHOICE), CB_GETCURSEL, 0, 0);
    done = choice == ANY || chosen == choice;
    if (done != 0) g_tutorial_help = help;
  }
  FRAME_LEAVE();
  return done;
}

/* ---- the 36 years ----
 * The number of a step is the number of its first paragraph. A function per year answers whether the step is done; when it is not, it has marked the
 * paragraph that is next. Fleets are named by the number the player sees; the numbers of fleets that are gone are used again. */

static void mark(uint16_t paragraph) { g_tutorial_paragraph = paragraph; }
/* This paragraph is next: the step is not done. */
static bool next_is(uint16_t paragraph)
{
  mark(paragraph);
  return false;
}
static bool next_with_help(uint16_t paragraph, uint16_t help)
{
  g_tutorial_help = help;
  return next_is(paragraph);
}
static void forget_seen(void) { g_tutorial_flags_high &= (uint8_t)~SEEN; }
static bool next_unseen(uint16_t paragraph)
{
  mark(paragraph);
  forget_seen();
  return false;
}
/* The player has seen it now; this paragraph is next. */
static bool next_seen(uint16_t paragraph)
{
  mark(paragraph);
  g_tutorial_flags_high |= SEEN;
  return false;
}
static bool done_unseen(void)
{
  forget_seen();
  return true;
}
/* Nothing is left to do but to generate the next year. */
static bool year_done(uint16_t paragraph)
{
  mark(paragraph);
  g_tutorial_flags |= YEAR_DONE;
  return true;
}
static bool year_done_unseen(uint16_t paragraph)
{
  year_done(paragraph);
  return done_unseen();
}
static bool seen(void) { return (g_tutorial_flags_high & SEEN) != 0; }
static bool seen_or_played(void) { return (g_tutorial_flags_high & (SEEN | GAME_PLAYS)) != 0; }
static void be_quiet(void) { g_tutorial_flags |= QUIET; }
static void may_warn(void) { g_tutorial_flags &= (uint8_t)~QUIET; }

static bool commands_fleet(uint16_t fleet) { return CALL16(check_command, OBJECT_FLEET, fleet) != 0; }
static bool commands_planet(uint16_t planet) { return CALL16(check_command, OBJECT_PLANET, planet) != 0; }
static bool summary_of_fleet(uint16_t fleet) { return CALL16(check_summary, OBJECT_FLEET, fleet) != 0; }
static bool summary_of_planet(uint16_t planet) { return CALL16(check_summary, OBJECT_PLANET, planet) != 0; }
static bool messages_read(uint16_t count) { return CALL16(check_messages, count, ANY, 0) != 0; }
static bool all_messages_read(void) { return messages_read(ALL_MESSAGES); }
static bool filtered_out(uint16_t message) { return CALL16(check_messages, ANY, message, 1) != 0; }
static bool researches(uint16_t field, uint16_t next, uint16_t percent) { return CALL16(check_research, field, next, percent) != 0; }
static bool scanner_shows(uint16_t view) { return CALL16(check_scanner_view, view, ANY) != 0; }

/* The waypoint `number` of a fleet. */
static bool goes_to(uint16_t fleet, uint16_t number, uint16_t planet, uint16_t task) { return CALL16(check_waypoint, fleet, number, OBJECT_PLANET, planet, task, ANY) != 0; }
static bool goes_to_fleet(uint16_t fleet, uint16_t number, uint16_t target, uint16_t task) { return CALL16(check_waypoint, fleet, number, OBJECT_FLEET, target, task, ANY) != 0; }
static bool colonizes(uint16_t fleet, uint16_t planet) { return CALL16(check_colonizer, fleet, planet, ANY) != 0; }
static bool transports(uint16_t fleet, uint16_t number, uint16_t planet, uint16_t orders) { return CALL16(check_transport, fleet, number, planet, ANY, ARG32(code_far(orders))) != 0; }
/* The first waypoints of a fleet, one paragraph each; the paragraph of the first one is marked already. */
static bool has_course(uint16_t fleet, uint16_t first_paragraph, const uint16_t *planets, uint16_t count)
{
  for (uint16_t n = 0; n < count; n++) {
    if (n != 0) mark(first_paragraph + n);
    if (!goes_to(fleet, n + 1, planets[n], WAYPOINT_TASK_NONE)) return false;
  }
  return true;
}
static const struct Fleet *fleet_record(uint16_t fleet) { return FAR_AT(struct Fleet, CALL(fleet_by_id, fleet)); }
static bool fleet_exists(uint16_t fleet) { return CALL(fleet_by_id, fleet) != 0; }
static int16_t waypoints_of(uint16_t fleet) { return (int16_t)fleet_record(fleet)->waypoint_count; }
static bool carries_colonists(uint16_t fleet, uint16_t colonists)
{
  uint32_t record = CALL(fleet_by_id, fleet);
  return CALL16(check_fleet_cargo, ARG32(record), 0, 0, 0, colonists) != 0;
}
/* The check box "repeat orders". */
static bool repeats_orders(uint16_t fleet)
{
  enum { REPEATS = 2 };
  return (fleet_record(fleet)->flags & REPEATS) != 0;
}

/* The original does not look whether the planet has a queue: it reads the length through the null pointer, which gives 0 in the emulator. */
static uint8_t queue_length(uint16_t planet)
{
  const struct Planet *record = FAR_AT(struct Planet, CALL(planet_by_id, planet));
  if (record->queue == 0) return 0;
  return FAR_AT(struct ProdQueueHdr, record->queue)->count;
}
/* `leftover`: whether the planet gives research only what is left, or ANY. */
static bool builds(uint16_t planet, uint16_t entry, uint16_t item, uint16_t quantity, uint16_t leftover) { return CALL16(check_queue, planet, entry, PROD_CLASS_PLANET, item, quantity, leftover) != 0; }
static bool builds_ships(uint16_t entry, uint16_t design, uint16_t quantity) { return CALL16(check_queue, STOVE_TOP, entry, BUILD_DESIGN, design, quantity, 0) != 0; }
static bool production_is_open(void) { return g_production_list != 0; }
static bool research_is_open(void) { return g_research_percent_edited != NONE; }

enum { TRANSFER_CLOSED = 0xffff, SPLITTING = 1 };

static bool year_0(void)
{
  enum { SAME_FIELD = 6 };
  switch (g_tutorial_step) {
    case 0:
      mark(5);
      return all_messages_read();
    case 8:
      mark(11);
      if (!commands_fleet(FLEET_1)) return false;
      mark(15);
      return goes_to(FLEET_1, 1, PRUNE, WAYPOINT_TASK_NONE);
    case 16:
      mark(18);
      if (!commands_fleet(FLEET_2)) {
        g_tutorial_help = HELP_NEXT_FLEET;
        return false;
      }
      mark(21);
      return goes_to(FLEET_2, 1, PLANET_90210, WAYPOINT_TASK_NONE);
    case 24:
      if (commands_fleet(FLEET_5)) {
        mark(31);
        return goes_to(FLEET_5, 1, ALEXANDER, WAYPOINT_TASK_NONE);
      }
      if (commands_fleet(FLEET_4)) return next_is(29);
      return next_is(commands_fleet(FLEET_3) ? 27 : 25);
    case 32:
      if (commands_fleet(FLEET_5) && !seen_or_played()) return next_is(32);
      if (commands_fleet(FLEET_6) && !seen_or_played()) return next_is(34);
      if (researches(1, SAME_FIELD, 15)) return year_done(39);
      return next_is(research_is_open() ? 38 : 37);
    default: return false;
  }
}

static bool year_1(void)
{
  if (g_tutorial_step != 40) return true;
  if (builds(STOVE_TOP, 0, FACTORIES, 20, 0)) return year_done(47);
  return next_is(production_is_open() ? 43 : 42);
}

static bool scouts_are_sent(void)
{
  static const uint16_t course[] = {HIHO, NO_VACANCY, SLIME, WALLABY, OXYGEN};
  if (goes_to(FLEET_2, 1, DWARTE, WAYPOINT_TASK_NONE)) return true;
  mark(commands_fleet(FLEET_1) ? 50 : 48);
  if (!has_course(FLEET_1, 50, course, sizeof course / sizeof course[0])) return false;
  mark(55);
  return commands_fleet(FLEET_2);
}
static bool second_scout_is_sent(void)
{
  static const uint16_t course[] = {DWARTE, MOBIUS, CASTLE, MOHOLDI};
  if (goes_to(FLEET_5, 1, SHAGGY_DOG, WAYPOINT_TASK_NONE)) return true;
  mark(57);
  if (!has_course(FLEET_2, 57, course, sizeof course / sizeof course[0])) return false;
  mark(messages_read(2) ? 63 : 61);
  return commands_fleet(FLEET_5);
}
static bool destroyer_is_sent(void)
{
  static const uint16_t course[] = {SHAGGY_DOG, SEA_SQUARED, RED_STORM, BLOOP, KALAMAZOO};
  if (goes_to(FLEET_6, 1, PRUNE, WAYPOINT_TASK_REMOTE_MINING)) return true;
  mark(64);
  if (!has_course(FLEET_5, 64, course, sizeof course / sizeof course[0])) return false;
  mark(messages_read(4) ? 71 : 69);
  return summary_of_planet(PRUNE);
}
static bool year_2(void)
{
  switch (g_tutorial_step) {
    case 48: return scouts_are_sent();
    case 56: return second_scout_is_sent();
    case 64: return destroyer_is_sent();
    case 72:
      if (colonizes(FLEET_3, PLANET_90210)) return true;
      if (goes_to(FLEET_6, 1, PRUNE, WAYPOINT_TASK_REMOTE_MINING)) return done_unseen();
      if (goes_to(FLEET_6, 1, PRUNE, WAYPOINT_TASK_NONE)) return next_is(79);
      return next_is(commands_fleet(FLEET_6) ? 77 : 76);
    case 80:
      if (colonizes(FLEET_3, PLANET_90210)) return true;
      if (summary_of_planet(PLANET_90210)) return true;
      if (!summary_of_planet(ALEXANDER)) return false;
      if (all_messages_read()) return next_is(86);
      return next_is(seen() ? 84 : 83);
    case 88:
      if (!carries_colonists(FLEET_3, 25)) {
        if (!commands_fleet(FLEET_3)) return next_is(89);
        return g_transfer_mode == TRANSFER_CLOSED ? next_with_help(90, HELP_ORBITING) : next_is(91);
      }
      if (colonizes(FLEET_3, PLANET_90210)) return year_done(95);
      if (goes_to(FLEET_3, 1, PLANET_90210, WAYPOINT_TASK_NONE)) return next_is(93);
      return next_is(commands_fleet(FLEET_3) ? 92 : 89);
    default: return true;
  }
}

static bool year_3(void)
{
  enum { MESSAGE_QUEUE_EMPTY_maybe = 54, SHORTER_COURSE = 6 };
  switch (g_tutorial_step) {
    case 96:
      if (!filtered_out(MESSAGE_QUEUE_EMPTY_maybe)) return next_is(97);
      if (builds(STOVE_TOP, 0, AUTO_FACTORIES, 30, 0)) return true;
      if (!messages_read(1) || !commands_planet(STOVE_TOP)) return next_is(98);
      return next_is(production_is_open() ? 102 : 101);
    case 104:
      if (builds(PLANET_90210, 0, FACTORIES, 3, 1) && builds(PLANET_90210, 1, PROD_MINE, 3, 1)) {
        if (carries_colonists(FLEET_4, 210)) return true;
        if (!commands_fleet(FLEET_4)) return next_is(109);
        return next_is(g_transfer_mode == TRANSFER_CLOSED ? 110 : 111);
      }
      if (!messages_read(3) || !commands_planet(PLANET_90210)) return next_is(104);
      return next_is(production_is_open() ? 107 : 106);
    case 112:
      if (!transports(FLEET_4, 1, PLANET_90210, CS_ORDERS_UNLOAD_ALL)) {
        if (goes_to(FLEET_4, 1, PLANET_90210, WAYPOINT_TASK_TRANSPORT)) return next_is(114);
        return next_is(goes_to(FLEET_4, 1, PLANET_90210, ANY) ? 113 : 112);
      }
      if (waypoints_of(FLEET_1) < SHORTER_COURSE || commands_fleet(FLEET_1)) return true;
      return next_is(summary_of_planet(HIHO) ? 118 : 115);
    case 120:
      if (waypoints_of(FLEET_1) != SHORTER_COURSE) return year_done_unseen(127);
      return next_is(summary_of_planet(HIHO) ? 123 : 121);
    default: return true;
  }
}

static bool year_4(void)
{
  enum { WHOLE_COURSE = 6 };
  switch (g_tutorial_step) {
    case 128:
      if (waypoints_of(FLEET_5) == WHOLE_COURSE) {
        if (commands_fleet(FLEET_5)) return next_is(summary_of_planet(SHAGGY_DOG) ? 132 : 131);
        return next_is(summary_of_planet(SHAGGY_DOG) || summary_of_fleet(FLEET_5) ? 130 : 128);
      }
      if (queue_length(STOVE_TOP) == 3 || commands_planet(STOVE_TOP)) return true;
      return next_is(summary_of_planet(DWARTE) ? 135 : 133);
    case 136:
      if (queue_length(STOVE_TOP) == 3 && builds_ships(1, SANTA_MARIA, 1)) return year_done(143);
      return next_is(production_is_open() ? 137 : 136);
    default: return true;
  }
}

static bool year_5(void)
{
  enum { SHORTER_COURSE = 5 };
  switch (g_tutorial_step) {
    case 144:
      if (carries_colonists(FLEET_3, 25)) {
        if (goes_to(FLEET_3, 1, SHAGGY_DOG, ANY)) return true;
        return next_is(scanner_shows(VIEW_PLANET_VALUE) ? 151 : 150);
      }
      if (!commands_fleet(FLEET_3)) return next_is(144);
      return next_is(g_transfer_mode == TRANSFER_CLOSED ? 146 : 148);
    case 152:
      if (!colonizes(FLEET_3, SHAGGY_DOG)) return next_is(152);
      if (!goes_to(FLEET_4, 1, STOVE_TOP, ANY)) {
        if (!scanner_shows(VIEW_NORMAL)) return next_is(153);
        return next_is(commands_fleet(FLEET_4) ? 155 : 154);
      }
      if (waypoints_of(FLEET_1) != SHORTER_COURSE) return year_done(159);
      if (all_messages_read()) return next_is(158);
      return next_is(commands_planet(PLANET_90210) ? 158 : 156);
    default: return true;
  }
}

static bool year_6(void)
{
  switch (g_tutorial_step) {
    case 160:
      if (transports(FLEET_4, 1, PRUNE, CS_ORDERS_LOAD_ALL)) {
        mark(166);
        return goes_to(FLEET_4, 2, STOVE_TOP, ANY);
      }
      if (goes_to(FLEET_4, 1, PRUNE, WAYPOINT_TASK_TRANSPORT)) return next_is(165);
      if (goes_to(FLEET_4, 1, PRUNE, ANY)) return next_is(164);
      return next_is(commands_fleet(FLEET_4) ? 163 : 160);
    case 168: {
      be_quiet();
      bool unloads = transports(FLEET_4, 2, STOVE_TOP, CS_ORDERS_UNLOAD_ALL);
      may_warn();
      if (!unloads) return next_is(170);
      next_with_help(171, HELP_WAYPOINTS);
      if (!repeats_orders(FLEET_4)) return false;
      g_tutorial_help = HELP_PRODUCTION;
      if (queue_length(STOVE_TOP) == 3 && builds_ships(1, SANTA_MARIA, 1)) return year_done(175);
      return next_is(commands_planet(STOVE_TOP) ? 174 : 173);
    }
    default: return true;
  }
}

static bool year_7(void)
{
  enum { MESSAGE_MINES_BUILT = 56 };
  switch (g_tutorial_step) {
    case 176:
      if (!carries_colonists(FLEET_7, 25)) return next_is(176);
      if (!colonizes(FLEET_7, RED_STORM)) return next_is(scanner_shows(VIEW_PLANET_VALUE) ? 179 : 177);
      g_tutorial_help = HELP_FIRST_PRODUCTION;
      if (queue_length(STOVE_TOP) < 3 || !builds_ships(1, SANTA_MARIA, 3)) return next_is(181);
      return scanner_shows(VIEW_NORMAL) || next_is(182);
    case 184:
      if (!filtered_out(MESSAGE_MINES_BUILT)) return next_is(messages_read(3) ? 186 : 184);
      if (builds(PLANET_90210, 0, AUTO_FACTORIES, 10, 1) && builds(PLANET_90210, 1, AUTO_MINES, 10, 1)) {
        next_unseen(190);
        return all_messages_read();
      }
      if (!commands_planet(PLANET_90210)) return next_is(messages_read(4) ? 188 : 187);
      return next_is(production_is_open() ? 189 : 188);
    case 192:
      if (!seen_or_played()) {
        if (!summary_of_fleet(ENEMY_FLEET_1)) return next_is(192);
        g_tutorial_flags_high |= SEEN;
      }
      g_tutorial_help = HELP_FIRST_PRODUCTION;
      if (queue_length(STOVE_TOP) < 4 || !builds_ships(2, ARMED_PROBE, 2)) return next_is(196);
      return year_done(198);
    default: return true;
  }
}

static uint16_t fleets_owned(void)
{
  enum { FLEET_COUNT_MASK = 4095 };
  return player_row(0)->fleet_and_sb_counts & FLEET_COUNT_MASK;
}

/* Two new colony ships go to Slime and Sea Squared. */
static bool colony_ships_are_split(void)
{
  enum { FLEETS_BEFORE = 9, FLEETS_AFTER = 11 };
  if (fleets_owned() == FLEETS_AFTER && colonizes(FLEET_11, SLIME)) return true;
  if (fleets_owned() == FLEETS_BEFORE || g_transfer_mode == SPLITTING) {
    if (!commands_fleet(FLEET_8)) return next_is(200);
    return next_is(g_transfer_mode == SPLITTING ? 203 : 202);
  }
  return next_is(carries_colonists(FLEET_8, 50) && goes_to(FLEET_8, 1, SLIME, WAYPOINT_TASK_COLONIZE) ? 206 : 205);
}
static bool year_8(void)
{
  enum { MESSAGE_WALLABY_maybe = 45, SAME_FIELD = 6 };
  bool done;
  switch (g_tutorial_step) {
    case 200: return colony_ships_are_split();
    case 208:
      be_quiet();
      done = colonizes(FLEET_8, SEA_SQUARED);
      may_warn();
      if (!done) {
        colonizes(FLEET_8, SLIME);
        return next_is(209);
      }
      if (goes_to(FLEET_9, 1, HIHO, ANY)) return done_unseen();
      return next_is(commands_fleet(FLEET_9) ? 214 : 212);
    case 216:
      may_warn();
      if (!filtered_out(MESSAGE_WALLABY_maybe)) return next_unseen(216);
      be_quiet();
      if (researches(1, SAME_FIELD, 30)) {
        may_warn();
        return true;
      }
      if (!all_messages_read()) return next_unseen(217);
      if (!seen_or_played()) return next_is(summary_of_planet(WALLABY) ? 219 : 217);
      mark(221);
      return research_is_open() && done_unseen();
    case 224:
      if (research_is_open()) return next_is(seen() ? 228 : 226);
      return researches(1, SAME_FIELD, 30) ? year_done(230) : next_is(228);
    default: return true;
  }
}

static bool year_9(void)
{
  enum { MESSAGE_FLEET_ARRIVED_maybe = 125 };
  switch (g_tutorial_step) {
    case 232:
      be_quiet();
      if (researches(1, 3, 30)) {
        may_warn();
        mark(238);
        return filtered_out(MESSAGE_FLEET_ARRIVED_maybe);
      }
      mark(research_is_open() ? 236 : 232);
      may_warn();
      return false;
    case 240:
      if (!colonizes(FLEET_10, OXYGEN)) {
        if (commands_fleet(FLEET_10)) return next_is(carries_colonists(FLEET_10, 25) ? 243 : 242);
        return next_is(summary_of_planet(OXYGEN) ? 241 : 240);
      }
      be_quiet();
      if (goes_to(FLEET_1, 1, MOZART, ANY)) {
        may_warn();
        return year_done(247);
      }
      goes_to(FLEET_1, 1, OXYGEN, ANY);
      mark(245);
      may_warn();
      return false;
    default: return true;
  }
}

/* A colony ship and a freighter are in the queue of Stove Top. */
static bool next_ships_are_ordered(void)
{
  if (queue_length(STOVE_TOP) >= 3 && builds_ships(1, SANTA_MARIA, 1)) {
    if (queue_length(STOVE_TOP) >= 4 && builds_ships(2, TEAMSTER, 1)) return year_done(263);
    return next_with_help(262, HELP_PRODUCTION);
  }
  g_tutorial_help = HELP_PRODUCTION;
  if (!seen() && !commands_planet(STOVE_TOP)) {
    if (!summary_of_planet(BLOOP)) return next_is(259);
    g_tutorial_flags_high |= SEEN;
  }
  return next_is(260);
}
static bool year_10(void)
{
  enum { MESSAGE_SHIP_DISMANTLED = 89 };
  switch (g_tutorial_step) {
    case 248:
      if (!filtered_out(MESSAGE_SHIP_DISMANTLED)) return next_unseen(248);
      if (builds(SHAGGY_DOG, 0, AUTO_FACTORIES, 3, 1) && builds(SHAGGY_DOG, 1, AUTO_MINES, 3, 1)) {
        if (CALL16(check_default_queue, 0) != 0) return true;
        if (!production_is_open()) return next_is(254);
        return g_zip_production_name_x != NONE || next_is(255);
      }
      if (!commands_planet(SHAGGY_DOG)) return next_is(249);
      return next_is(production_is_open() ? 251 : 250);
    case 256:
      if (CALL16(check_default_queue, 0) == 0) return next_is(256);
      if (!seen() && production_is_open()) return next_is(257);
      return next_ships_are_ordered();
    default: return true;
  }
}

/* The new freighter takes colonists to Wallaby. The choice of the action is looked at in the Waypoint Task tile itself. */
static bool wallaby_gets_colonists(void)
{
  enum { CHOICE_UNLOAD_ALL_maybe = 4, CARGO_CHOICE = 1 };
  if (!colonizes(FLEET_3, MOZART)) return next_is(commands_fleet(FLEET_3) ? 274 : 272);
  if (!carries_colonists(FLEET_12, 210)) return next_is(commands_fleet(FLEET_12) ? 276 : 275);
  if (!goes_to(FLEET_12, 1, WALLABY, ANY)) return next_is(276);
  if (!goes_to(FLEET_12, 1, WALLABY, WAYPOINT_TASK_TRANSPORT)) return next_is(277);
  if (transports(FLEET_12, 1, WALLABY, CS_ORDERS_UNLOAD_COLONISTS)) return done_unseen();
  if (commands_fleet(FLEET_12)) {
    uint32_t waypoints = NEAR_AT(uint32_ua, DS_SHOWN_WAYPOINTS);
    if (waypoint_task(FLEET_WAYPOINT(waypoints, g_selected_waypoint_index_maybe)) == WAYPOINT_TASK_TRANSPORT &&
        SendMessage(g_order_combos[CARGO_CHOICE], CB_GETCURSEL, 0, 0) == CHOICE_UNLOAD_ALL_maybe)
      return next_is(279);
  }
  return next_is(278);
}
static bool year_11(void)
{
  switch (g_tutorial_step) {
    case 264:
      if (!goes_to(FLEET_1, 1, HACKER, ANY)) return next_is(commands_fleet(FLEET_1) ? 265 : 264);
      if (!goes_to(FLEET_2, 1, STOVE_TOP, WAYPOINT_TASK_SCRAP)) return next_is(commands_fleet(FLEET_2) ? 268 : 266);
      if (!goes_to(FLEET_5, 1, STOVE_TOP, ANY)) return next_is(269);
      return goes_to_fleet(FLEET_9, 1, ENEMY_FLEET_1, ANY) || next_is(271);
    case 272: return wallaby_gets_colonists();
    case 280:
      if (queue_length(STOVE_TOP) < 2 || !builds(STOVE_TOP, 0, PROD_MINE, 70, 0)) return next_is(280);
      if (!researches(3, 5, 30)) return next_is(research_is_open() ? 282 : 281);
      if (commands_fleet(FLEET_9)) return true;
      if (seen() && messages_read(11) && g_hwnd_modeless_dialog == 0) return next_is(messages_read(13) ? 286 : 285);
      return g_hwnd_modeless_dialog == 0 ? next_is(283) : next_seen(284);
    case 288:
      if (!seen_or_played()) return next_is(g_battle_tokens == 0 ? 289 : 290);
      return year_done(all_messages_read() ? 295 : 291);
    default: return true;
  }
}

static bool year_12(void)
{
  switch (g_tutorial_step) {
    case 296:
      if (queue_length(SLIME) > 2 || summary_of_fleet(FLEET_4)) return true;
      if (CALL16(check_summary, OBJECT_MAP_OBJECT, ANY) != 0) return next_is(303);
      return next_is(messages_read(1) && commands_fleet(FLEET_9) ? 300 : 297);
    case 304:
      if (!messages_read(5)) return next_is(306);
      if (!messages_read(6)) return next_is(308);
      mark(310);
      return commands_planet(RED_STORM);
    case 312:
      if (queue_length(STOVE_TOP) >= 3 && builds_ships(1, TEAMSTER, 2)) return year_done(319);
      if (queue_length(SLIME) >= 3 && builds(SLIME, 0, PROD_TERRAFORM, 2, 1)) return next_is(318);
      return next_is(commands_planet(SLIME) ? 316 : 313);
    default: return true;
  }
}

/* A part that a slot of the design should hold; the DesignSlot is written into the frame, where check_design_slot reads it. */
static uint16_t part_at(int16_t at, uint16_t category, uint8_t item, uint8_t count)
{
  BP_LOCAL(struct DesignSlot, at) = (struct DesignSlot){category, item, count};
  return bp_near(at);
}
static bool slot_holds(uint16_t slot, uint16_t part, uint16_t least) { return CALL16(check_design_slot, slot, part, least) != 0; }
static uint8_t parts_in_slot(uint16_t slot) { return shown_design()->slots[slot].count; }
static bool designer_shows(uint16_t view, uint16_t choice) { return CALL16(check_designer, view, choice) != 0; }
static bool designer_is_open(void) { return g_designer_window != 0; }
static uint8_t designs_made(void) { return player_row(0)->design_count; }
/* The two parts that a step of check_tutorial_step looks for. */
enum { STEP_FRAME = 8, FIRST_PART_AT = -4, SECOND_PART_AT = -8 };

static bool mini_miner_is_designed(void)
{
  uint16_t engine = part_at(FIRST_PART_AT, ENGINE, 3, 1), scanner = part_at(SECOND_PART_AT, SCANNER, 1, 1);
  if (!designer_is_open() && designs_made() == 7) return true;
  if (!designer_shows(VIEW_EDIT, ANY)) {
    if (designer_shows(VIEW_HULLS, 7)) return next_is(330);
    return next_is(designer_shows(VIEW_HULLS, ANY) ? 329 : 328);
  }
  g_tutorial_help = HELP_DESIGN_SLOT;
  if (parts_in_slot(0) == 0 || !slot_holds(0, engine, 1)) return next_is(332);
  if (parts_in_slot(1) == 0 || !slot_holds(1, scanner, 1)) return next_is(333);
  if (parts_in_slot(2) != 0 && parts_in_slot(3) != 0) return true;
  return next_is(designer_shows(VIEW_EDIT, 8) ? 335 : 334);
}
static bool mini_miner_is_ordered(void)
{
  if (designer_is_open()) return next_is(designer_shows(VIEW_EDIT, ANY) ? 337 : 338);
  if (queue_length(STOVE_TOP) < 3) return next_is(339);
  if (queue_length(STOVE_TOP) == 3 && !builds_ships(1, MINI_MINER, 1)) return next_is(339);
  if (queue_length(STOVE_TOP) >= 4 && builds(STOVE_TOP, 0, PROD_MINE, 100, 0)) return true;
  return next_unseen(production_is_open() ? 342 : 341);
}
static bool year_13(void)
{
  switch (g_tutorial_step) {
    case 320:
      if (designs_made() == 7) return true;
      if (!transports(FLEET_1, 1, SLIME, CS_ORDERS_UNLOAD_COLONISTS)) return next_unseen(carries_colonists(FLEET_1, 210) ? 321 : 320);
      if (!messages_read(3)) return next_is(322);
      if (!researches(5, 2, 30)) return next_is(324);
      if (!seen_or_played()) return g_hwnd_modeless_dialog == 0 ? next_is(325) : next_seen(327);
      mark(327);
      return designer_is_open();
    case 328: return mini_miner_is_designed();
    case 336: return mini_miner_is_ordered();
    case 344:
      if (!seen_or_played()) return next_is(344);
      if (!all_messages_read()) return next_is(345);
      return goes_to(FLEET_9, 1, STOVE_TOP, ANY) ? year_done(350) : next_is(348);
    default: return true;
  }
}

static bool year_14(void)
{
  if (g_tutorial_step != 352) return true;
  if (queue_length(OXYGEN) >= 3 && builds(OXYGEN, 0, AUTO_MIN_TERRAFORM, 2, 1) && CALL16(check_default_queue, 1) != 0) return year_done(358);
  if (commands_planet(OXYGEN)) return next_is(356);
  return next_is(commands_planet(SEA_SQUARED) ? 354 : 352);
}

static const struct OpenReport *open_report(void) { return &NEAR_AT(struct OpenReport, g_report_fields_ptr_maybe); }
static bool report_is_open(void) { return g_report_fields_ptr_maybe != 0; }

static bool year_15(void)
{
  enum { VALUE_COLUMN = 4 };
  switch (g_tutorial_step) {
    case 360:
      if (!goes_to(FLEET_9, 1, NEIL, ANY)) return next_is(360);
      if (!carries_colonists(FLEET_7, 210)) return next_unseen(361);
      if (!seen_or_played()) {
        if (!report_is_open()) return next_is(363);
        return next_seen(open_report()->sort_column == VALUE_COLUMN ? 366 : 364);
      }
      return transports(FLEET_7, 1, WALLABY, CS_ORDERS_UNLOAD_COLONISTS) || next_is(367);
    case 368:
      if (!seen_or_played()) return research_is_open() ? next_seen(371) : next_is(368);
      return goes_to(FLEET_12, 1, STOVE_TOP, ANY) ? year_done(374) : next_is(372);
    default: return true;
  }
}

/* QUIET is left on while the new miner has no course yet. */
static bool year_16(void)
{
  if (g_tutorial_step != 376) return true;
  if (!goes_to(FLEET_5, 1, WALLABY, ANY)) return next_is(376);
  be_quiet();
  if (waypoints_of(FLEET_8) == 1) return next_is(commands_fleet(FLEET_8) ? 378 : 377);
  bool only_at_prune = goes_to(FLEET_8, 1, PRUNE, ANY);
  may_warn();
  if (only_at_prune || !goes_to_fleet(FLEET_8, 1, FLEET_6, WAYPOINT_TASK_MERGE)) return next_is(378);
  if (queue_length(STOVE_TOP) >= 2 && builds(STOVE_TOP, 0, AUTO_FACTORIES, 60, 0) && builds(STOVE_TOP, 1, AUTO_MINES, 60, 0))
    return researches(2, 3, 30) ? year_done(383) : next_is(382);
  return next_is(production_is_open() ? 381 : 380);
}

static bool year_17(void)
{
  if (g_tutorial_step != 384) return true;
  if (goes_to(FLEET_1, 1, STOVE_TOP, ANY)) return year_done(387);
  return next_is(all_messages_read() ? 385 : 384);
}

static bool year_18(void)
{
  if (g_tutorial_step != 392) return true;
  if (queue_length(STOVE_TOP) < 3 || !builds_ships(0, TEAMSTER, 1)) return next_is(392);
  if (!messages_read(5)) return next_unseen(393);
  if (!seen_or_played()) {
    if (!commands_planet(PLANET_90210)) return next_is(393);
    return next_is(research_is_open() ? 396 : 395);
  }
  return research_is_open() ? next_is(398) : year_done(399);
}

/* The second waypoint of a freighter is Stove Top, where it loads colonists. */
static bool comes_back_for_colonists(uint16_t fleet)
{
  be_quiet();
  bool loads = transports(fleet, 2, STOVE_TOP, CS_ORDERS_LOAD_COLONISTS);
  may_warn();
  return loads;
}
static bool year_19(void)
{
  switch (g_tutorial_step) {
    case 400:
      if (!carries_colonists(FLEET_12, 210)) return next_is(400);
      if (!transports(FLEET_12, 1, WALLABY, CS_ORDERS_UNLOAD_COLONISTS)) return next_is(401);
      if (!comes_back_for_colonists(FLEET_12)) return next_is(402);
      next_with_help(403, HELP_WAYPOINTS);
      if (!repeats_orders(FLEET_12)) return false;
      return carries_colonists(FLEET_2, 210) || next_is(commands_fleet(FLEET_2) ? 407 : 406);
    case 408:
      if (!transports(FLEET_2, 1, OXYGEN, CS_ORDERS_UNLOAD_COLONISTS)) return next_is(408);
      if (!comes_back_for_colonists(FLEET_2)) return next_is(409);
      next_with_help(410, HELP_WAYPOINTS);
      if (!repeats_orders(FLEET_2)) return false;
      if (queue_length(PLANET_90210) < 3 || !builds(PLANET_90210, 2, AUTO_MAX_TERRAFORM, 1, 1)) return next_is(412);
      return goes_to(FLEET_7, 1, STOVE_TOP, ANY) ? year_done(414) : next_is(413);
    default: return true;
  }
}

static uint16_t starbase_designs_made(void)
{
  enum { STARBASE_COUNT_SHIFT = 12 };
  return player_row(0)->fleet_and_sb_counts >> STARBASE_COUNT_SHIFT;
}
static bool year_20(void)
{
  if (g_tutorial_step != 416) return true;
  if (!goes_to(FLEET_9, 1, LA_TE_DA, ANY)) return next_is(416);
  if (!researches(3, 1, 30)) return next_is(417);
  bool one_design = starbase_designs_made() == 1;
  if (!designer_is_open()) {
    if (one_design) return next_is(418);
    return queue_length(STOVE_TOP) >= 4 && builds_ships(1, GATER, 1) ? year_done(423) : next_is(422);
  }
  if ((!designer_shows(VIEW_EDIT, ANY) || g_designing_starbases == 0) && one_design) return next_is(419);
  return next_is(parts_in_slot(0) != 0 ? 421 : 420);
}

static bool year_21(void)
{
  enum { NAME_DROP_COLONISTS = 515, CONCENTRATION_COLUMN = 11, WEIGHTED_AVERAGE = 3 };
  switch (g_tutorial_step) {
    case 424:
      if (!carries_colonists(FLEET_1, 210)) return next_is(424);
      if (!transports(FLEET_1, 1, WALLABY, CS_ORDERS_UNLOAD_COLONISTS)) return next_is(425);
      if (CALL16(check_order_set, 0, ARG32(code_far(CS_ORDERS_UNLOAD_COLONISTS)), NAME_DROP_COLONISTS) == 0)
        return next_is(g_hwnd_zip_order_dialog_maybe != 0 ? 428 : 427);
      if (!comes_back_for_colonists(FLEET_1)) return next_is(430);
      next_with_help(431, HELP_WAYPOINTS);
      return repeats_orders(FLEET_1);
    case 432:
      if (!all_messages_read()) return next_is(432);
      if (seen_or_played()) return year_done(439);
      if (!report_is_open()) return next_is(434);
      if (open_report()->sort_column == CONCENTRATION_COLUMN && open_report()->sort_forward == 0 && open_report()->mineral_shown == WEIGHTED_AVERAGE)
        return next_seen(439);
      return next_is(435);
    default: return true;
  }
}

static bool mine_layer_is_designed(void)
{
  uint16_t engine = part_at(FIRST_PART_AT, ENGINE, 4, 1), dispensers = part_at(SECOND_PART_AT, MINE_DISPENSER, 1, 3);
  if (!designer_is_open()) return next_with_help(450, HELP_SHIP_DESIGNER);
  if ((int8_t)designs_made() < 8 && !designer_shows(VIEW_EDIT, ANY)) return next_is(451);
  g_tutorial_help = HELP_DESIGN_SLOT;
  if (parts_in_slot(0) == 0 || !slot_holds(0, engine, 1)) return next_is(452);
  if (parts_in_slot(2) == 0 || !slot_holds(2, dispensers, 1)) return next_is(453);
  return next_is(454);
}
static bool year_22(void)
{
  enum { FUEL_WANTED = 383 };
  switch (g_tutorial_step) {
    case 440:
      if (fleet_record(FLEET_4)->fuel == FUEL_WANTED) return true;
      if (!commands_fleet(FLEET_4)) return next_is(440);
      return next_with_help(445, HELP_OTHER_FLEETS);
    case 448: {
      if (queue_length(STOVE_TOP) < 4 || !builds_ships(1, TEAMSTER, 1)) return next_is(448);
      if (!researches(1, 2, 30)) return next_is(449);
      if (!all_messages_read()) return next_is(450);
      if ((int8_t)designs_made() < 8 || designer_is_open()) return mine_layer_is_designed();
      bool ordered = queue_length(STOVE_TOP) >= 5 && builds_ships(2, MINE_LAYER, 1);
      mark(455);
      return ordered;
    }
    case 456:
      if (goes_to_fleet(FLEET_5, 1, ENEMY_FLEET_5, ANY)) return year_done_unseen(461);
      if (commands_fleet(FLEET_5)) return next_is(459);
      return next_is(summary_of_fleet(ENEMY_FLEET_5) ? 458 : 456);
    default: return true;
  }
}

static bool freighters_are_merged(void)
{
  if (!carries_colonists(FLEET_7, 210) || !goes_to(FLEET_7, 1, SEA_SQUARED, ANY)) return next_is(472);
  if (!goes_to(FLEET_7, 1, SEA_SQUARED, WAYPOINT_TASK_TRANSPORT)) return next_is(473);
  if (!transports(FLEET_7, 1, SEA_SQUARED, CS_ORDERS_UNLOAD_COLONISTS)) return next_with_help(474, HELP_ORDER_DIAMOND);
  if (!fleet_exists(FLEET_3)) return done_unseen();
  if (!messages_read(3)) return next_is(475);
  if (!commands_fleet(FLEET_4)) return next_with_help(commands_fleet(FLEET_3) ? 477 : 475, HELP_OTHER_FLEETS);
  return g_merge_fleet_indices == 0 ? next_with_help(478, HELP_COMPOSITION) : next_with_help(479, HELP_MERGE);
}
/* The last part of year 23: the damaged enemy is followed, and Armed Probe #9 guards Lever. */
static bool enemy_is_followed(void)
{
  if (!messages_read(14) || (!commands_fleet(FLEET_5) && !commands_fleet(FLEET_9)) || !seen_or_played()) {
    if (g_battle_tokens != 0) g_tutorial_flags_high |= SEEN;
    return next_is(482);
  }
  if ((fleet_waypoint(CALL(fleet_by_id, FLEET_5), 0)->flags & WAYPOINT_TARGET_MASK) != WAYPOINT_TARGET_FLEET) return next_with_help(484, HELP_WAYPOINTS);
  if (waypoints_of(FLEET_9) >= 3) return goes_to(FLEET_9, 2, LEVER, ANY) ? year_done(487) : next_is(487);
  if (!all_messages_read() || !commands_fleet(FLEET_9)) return next_is(485);
  be_quiet();
  bool at_speed_bump = goes_to(FLEET_9, 1, SPEED_BUMP, ANY);
  if (at_speed_bump) {
    mark(487);
  } else {
    may_warn();
    goes_to(FLEET_9, 1, LA_TE_DA, ANY);
    mark(486);
  }
  may_warn();
  return false;
}
static bool year_23(void)
{
  enum { POPULATION_COLUMN = 2 };
  switch (g_tutorial_step) {
    case 464:
      if (carries_colonists(FLEET_7, 210)) return true;
      if (!messages_read(1) && !commands_fleet(FLEET_5)) return next_unseen(464);
      if (!messages_read(2) && !commands_fleet(FLEET_7)) return next_is(468);
      if (seen_or_played()) return true;
      if (!report_is_open() || open_report()->sort_column != POPULATION_COLUMN) return next_is(469);
      return next_seen(471);
    case 472: return freighters_are_merged();
    case 480:
      if (!goes_to(FLEET_8, 0, STOVE_TOP, WAYPOINT_TASK_LAY_MINES)) return next_is(480);
      if (queue_length(STOVE_TOP) < 3 || !builds_ships(0, MINI_MINER, 1)) return next_unseen(481);
      return enemy_is_followed();
    default: return true;
  }
}

static bool year_24(void)
{
  if (g_tutorial_step != 488) return true;
  if (!goes_to(FLEET_5, 1, WALLABY, ANY)) return next_is(488);
  be_quiet();
  bool merges = goes_to_fleet(FLEET_3, 1, FLEET_6, WAYPOINT_TASK_MERGE);
  may_warn();
  if (!merges) {
    goes_to(FLEET_3, 1, PRUNE, ANY);
    return next_is(489);
  }
  return all_messages_read() ? year_done(492) : next_is(490);
}

/* The Santa Maria gets the better engine. */
static bool colony_ship_is_improved(void)
{
  enum { NEW_ENGINE = 4 };
  if (!messages_read(3)) return next_is(496);
  bool improved = own_ship_design(SANTA_MARIA)->slots[0].item == NEW_ENGINE;
  if (improved && !designer_is_open()) return true;
  uint16_t colony_module = part_at(FIRST_PART_AT, MECHANICAL, 0, 1);
  if (!scanner_shows(VIEW_PLANET_VALUE)) return next_is(497);
  if (!designer_is_open()) return next_with_help(499, HELP_SHIP_DESIGNER);
  if (improved) return next_is(503);
  if (!designer_shows(VIEW_EDIT, ANY)) return next_is(designer_shows(VIEW_EXISTING, 2) ? 501 : 500);
  const struct DesignSlot *engine = &shown_design()->slots[0];
  return next_is(engine->count != 0 && engine->item == NEW_ENGINE && slot_holds(1, colony_module, 1) ? 503 : 502);
}
static bool year_25(void)
{
  switch (g_tutorial_step) {
    case 496: return colony_ship_is_improved();
    case 504:
      if (queue_length(STOVE_TOP) < 3 || !builds_ships(0, SANTA_MARIA, 3)) return next_is(504);
      if (!messages_read(4)) return next_is(505);
      if (queue_length(SEA_SQUARED) != 3 || !builds(SEA_SQUARED, 2, AUTO_MAX_TERRAFORM, 2, 1)) return next_is(commands_planet(SEA_SQUARED) ? 507 : 505);
      if (!messages_read(6) || !researches(2, 3, 30)) return next_is(508);
      return all_messages_read() ? year_done_unseen(511) : next_is(509);
    default: return true;
  }
}

/* Three colony ships go to Lever, Speed Bump and Bloop. */
static bool three_colony_ships_are_sent(void)
{
  enum { FLEETS_BEFORE = 10 };
  if (!messages_read(4)) return next_is(512);
  if (fleets_owned() == FLEETS_BEFORE && !colonizes(FLEET_10, LEVER)) return next_is(commands_fleet(FLEET_10) ? 514 : 513);
  if (fleets_owned() == FLEETS_BEFORE) return next_is(515);
  be_quiet();
  if (!colonizes(FLEET_10, SPEED_BUMP)) {
    may_warn();
    colonizes(FLEET_10, LEVER);
    return next_is(516);
  }
  if (!colonizes(FLEET_11, BLOOP)) {
    may_warn();
    colonizes(FLEET_11, LEVER);
    return next_is(517);
  }
  may_warn();
  return all_messages_read() || next_is(518);
}
static bool year_26(void)
{
  switch (g_tutorial_step) {
    case 512: return three_colony_ships_are_sent();
    case 520: {
      if (queue_length(STOVE_TOP) < 4 || !builds_ships(1, TEAMSTER, 3)) return next_is(521);
      be_quiet();
      bool follows = goes_to_fleet(FLEET_5, 1, ENEMY_FLEET_6, ANY);
      may_warn();
      if (follows) return year_done(527);
      colonizes(FLEET_5, WALLABY);
      return next_is(summary_of_fleet(ENEMY_FLEET_6) || summary_of_fleet(FLEET_5) || commands_fleet(FLEET_5) ? 525 : 523);
    }
    default: return true;
  }
}

static bool destroyer_is_designed(void)
{
  if (!designer_is_open() && (int8_t)designs_made() >= 9)
    return queue_length(STOVE_TOP) >= 3 && builds_ships(0, DESTROYER, 10) ? year_done(551) : next_is(550);
  if (!designer_shows(VIEW_EDIT, ANY)) return next_is((int8_t)designs_made() >= 9 ? 549 : 545);
  if (parts_in_slot(0) != 1 || parts_in_slot(1) != 1 || parts_in_slot(2) != 1 || parts_in_slot(3) != 1 || parts_in_slot(4) != 2) return next_is(546);
  return next_is(parts_in_slot(5) == 1 && parts_in_slot(6) == 1 ? 549 : 547);
}
static bool year_27(void)
{
  enum { NEW_FLEET_GONE_maybe = 4 /* Fleet.flags */ };
  switch (g_tutorial_step) {
    case 528: {
      be_quiet();
      bool follows = goes_to_fleet(FLEET_5, 0, ENEMY_FLEET_6, ANY);
      may_warn();
      if (!follows) return commands_fleet(FLEET_5) ? next_with_help(530, HELP_WAYPOINTS) : next_is(528);
      if (!messages_read(1)) return next_is(532);
      if (!fleet_exists(FLEET_13) || (fleet_record(FLEET_13)->flags & NEW_FLEET_GONE_maybe) != 0 || carries_colonists(FLEET_13, 630)) return true;
      if (commands_fleet(FLEET_13)) return next_is(535);
      return next_is(commands_fleet(FLEET_9) ? 534 : 532);
    }
    case 536:
      if (fleet_exists(FLEET_13)) return commands_fleet(FLEET_12) && g_merge_fleet_indices == 0 ? next_with_help(537, HELP_COMPOSITION) : next_is(537);
      if (!messages_read(8)) return next_is(538);
      if (!all_messages_read()) return next_is(540);
      next_with_help(542, HELP_NEXT_FLEET);
      return designer_is_open() || designs_made() == 9;
    case 544: return destroyer_is_designed();
    default: return true;
  }
}

static bool year_28(void)
{
  if (g_tutorial_step != 552) return true;
  if (!goes_to(FLEET_5, 1, WALLABY, ANY)) return next_is(commands_fleet(FLEET_5) ? 554 : 552);
  if (!messages_read(6)) return next_is(555);
  if (!goes_to(FLEET_13, 1, HACKER, ANY)) return next_is(commands_fleet(FLEET_13) ? 556 : 555);
  return all_messages_read() ? year_done_unseen(559) : next_is(557);
}

static bool bomber_is_designed(void)
{
  enum { NEW_DESIGN = 9, SLOT_FREE = 2 /* ShipDesign.flags */ };
  if (!designer_is_open()) {
    if ((int8_t)designs_made() < 10) return next_with_help(577, HELP_NEXT_FLEET);
    return queue_length(STOVE_TOP) >= 3 && builds_ships(0, BOMBER, 10) ? year_done_unseen(583) : next_is(582);
  }
  if ((own_ship_design(NEW_DESIGN)->flags & SLOT_FREE) == 0 && !designer_shows(VIEW_EDIT, ANY)) return next_is(581);
  if (!designer_shows(VIEW_EDIT, ANY)) return next_is(578);
  if (parts_in_slot(0) != 2) return next_is(579);
  return next_is(parts_in_slot(1) == 4 && parts_in_slot(2) == 4 && parts_in_slot(3) == 1 ? 581 : 580);
}
static bool year_29(void)
{
  enum { SLOW = 5 };
  bool done;
  switch (g_tutorial_step) {
    case 560:
      be_quiet();
      done = CALL16(check_waypoint, FLEET_4, 1, OBJECT_PLANET, STOVE_TOP, ANY, SLOW) != 0;
      may_warn();
      if (!done) return next_is(commands_fleet(FLEET_4) ? 562 : 560);
      if (!messages_read(6)) return next_is(564);
      if (!goes_to(FLEET_14, 1, HACKER, ANY)) return next_is(565);
      return CALL16(check_route, STOVE_TOP, HACKER) != 0 || next_is(567);
    case 568:
      if (!messages_read(17)) return next_is(569);
      if (!researches(3, 0, 30)) return next_is(570);
      if (!all_messages_read()) return next_is(571);
      be_quiet();
      done = goes_to(FLEET_7, 0, SEA_SQUARED, WAYPOINT_TASK_SCRAP);
      may_warn();
      return done || next_is(commands_fleet(FLEET_7) ? 574 : 572);
    case 576: return bomber_is_designed();
    default: return true;
  }
}

static bool year_30(void)
{
  if (g_tutorial_step != 584) return true;
  if (!messages_read(5)) return next_is(586);
  if (!all_messages_read()) return next_is(commands_fleet(FLEET_15) ? 588 : 586);
  return year_done_unseen(590);
}
static bool year_31(void)
{
  if (g_tutorial_step != 592) return true;
  if (!messages_read(6) || !commands_planet(WALLABY)) return next_is(592);
  if (queue_length(WALLABY) < 4 || !builds(WALLABY, 0, PROD_MINE, 100, 1)) return next_is(594);
  return all_messages_read() ? year_done_unseen(598) : next_is(596);
}
/* The year ends with reading all messages; its last paragraph is marked already. */
static bool only_messages_left(uint16_t paragraph)
{
  mark(paragraph);
  return all_messages_read() && year_done_unseen(paragraph);
}
static bool year_32(void)
{
  if (g_tutorial_step != 600) return true;
  if (!messages_read(2)) return next_is(600);
  if (!seen_or_played()) return next_is(602);
  if (!messages_read(18)) return next_is(commands_fleet(FLEET_13) ? 604 : 600);
  return only_messages_left(606);
}
static bool year_33(void)
{
  if (g_tutorial_step != 608) return true;
  if (!messages_read(10)) return next_is(608);
  if (queue_length(STOVE_TOP) < 3 || !builds_ships(0, BOMBER, 10)) return next_is(commands_planet(STOVE_TOP) ? 609 : 608);
  return all_messages_read() ? year_done_unseen(612) : next_is(611);
}
static bool year_34(void) { return g_tutorial_step != 616 || only_messages_left(619); }
static bool year_35(void)
{
  if (g_tutorial_step != 624) return true;
  return all_messages_read() ? year_done_unseen(628) : next_is(624);
}
static bool year_36(void)
{
  if (g_tutorial_step != 632) return true;
  return all_messages_read() ? year_done_unseen(637) : next_is(636);
}

/* check_tutorial_step: is the step of this year done? If not, the paragraph that is next is marked and g_tutorial_help set. A step that belongs to
 * another year is done. After the last year the tutorial is over.
 * Tag: 31:0x663a FUN_10f0_663a, FAR CDECL (no arguments); AX = done. 13386 bytes with its jump tables. */
DECOMP(31, 0x663a, check_tutorial_step, FAR_CDECL)
uint16_t check_tutorial_step(void)
{
  typedef bool Year(void);
  static Year *const years[] = {year_0,  year_1,  year_2,  year_3,  year_4,  year_5,  year_6,  year_7,  year_8,  year_9,  year_10, year_11, year_12,
                                year_13, year_14, year_15, year_16, year_17, year_18, year_19, year_20, year_21, year_22, year_23, year_24, year_25,
                                year_26, year_27, year_28, year_29, year_30, year_31, year_32, year_33, year_34, year_35, year_36};
  FRAME_ENTER_REGS(STEP_FRAME, 1);
  bool done = true;
  if (g_current_turn > LAST_YEAR) g_tutorial_flags |= TUTORIAL_OVER | YEAR_DONE;
  else done = years[g_current_turn]();
  FRAME_LEAVE();
  return done;
}

/* ---- what the player may do in the ship designer ---- */

/* The buttons of the ship designer that ask first. */
enum { DO_DELETE = 0, DO_COPY = 1, DO_EDIT = 2, DO_ACCEPT = 3, DO_LEAVE_EDIT_maybe = 4 };
/* The warnings (string numbers). */
enum {
  NOT_DELETE = 493, NOT_NOW = 494, DESIGNED_ALREADY = 495, CHOOSE_STARBASE = 496, FINISH_DESIGN = 499, NOT_THIS_STEP = 500, WRONG_PICTURE = 501, DESTROYER_PARTS = 502,
  MISSING_PARTS = 503, MINE_LAYER_PARTS = 504, BOMBER_PARTS = 505, CHOOSE_OTHER_HULL = 506, CHOOSE_COLONIZER = 507, NAME_GATER = 508, NAME_MINE_LAYER = 509,
  GATER_PARTS = 511
};
enum { ALLOWED = 0, GATER_NAME = 1219, MINE_LAYER_NAME = 513 };
/* The frame of tutorial_allows: the parts that a design must have. */
enum { ALLOWS_FRAME = 20, PART_A_AT = -4, PART_B_AT = -8, PART_C_AT = -12, PART_D_AT = -16, PART_E_AT = -20 };

/* The hull that is copied this year, and the number of designs once that is done. */
static uint16_t warning_for_copy(void)
{
  static const struct { uint16_t turn, step, designs, hull; } copies[] = {{13, 328, 7, 7}, {22, 448, 8, 3}, {27, 544, 9, 4}, {29, 576, 10, 8}};
  enum { GATER_TURN = 20, GATER_STEP = 416 };
  if (g_current_turn == GATER_TURN && g_tutorial_step == GATER_STEP) {
    if (starbase_designs_made() == 2) return DESIGNED_ALREADY;
    return designer_shows(VIEW_EXISTING, 0) && g_designing_starbases != 0 ? ALLOWED : CHOOSE_STARBASE;
  }
  for (uint16_t n = 0; n < sizeof copies / sizeof copies[0]; n++) {
    if (g_current_turn != copies[n].turn || g_tutorial_step != copies[n].step) continue;
    if (designs_made() == copies[n].designs) return DESIGNED_ALREADY;
    return designer_shows(VIEW_HULLS, copies[n].hull) ? ALLOWED : CHOOSE_OTHER_HULL;
  }
  return NOT_NOW;
}
static uint16_t warning_for_edit(void)
{
  enum { EDIT_TURN = 25, EDIT_STEP = 496 };
  if (g_current_turn != EDIT_TURN || g_tutorial_step != EDIT_STEP) return NOT_NOW;
  return designer_shows(VIEW_EXISTING, 2) ? ALLOWED : CHOOSE_COLONIZER;
}

/* Has the design another name than this string? */
static bool is_named_otherwise(uint16_t name)
{
  uint32_t given = MK_FP(FP_SEG(g_design_shown), FP_OFF(g_design_shown) + offsetof(struct ShipDesign, name));
  push32(given);
  uint16_t wanted = CALL16(string_by_number, name);
  drop_words(2);
  return CALL16(crt_far_stricmp, ARG32(ds_far(wanted)), ARG32(given)) != 0;
}
static uint16_t warning_for_mini_miner(void)
{
  uint16_t scanner = part_at(PART_B_AT, SCANNER, 1, 1), engine = part_at(PART_C_AT, ENGINE, 3, 1), robot = part_at(PART_A_AT, MINING_ROBOT, 2, 1);
  return slot_holds(0, engine, 1) && slot_holds(1, scanner, 1) && slot_holds(2, robot, 1) && slot_holds(3, robot, 1) ? ALLOWED : MISSING_PARTS;
}
static uint16_t warning_for_gater(void)
{
  enum { PICTURE = 137 };
  if (!slot_holds(0, part_at(PART_A_AT, ORBITAL, 0, 1), 1)) return GATER_PARTS;
  if (is_named_otherwise(GATER_NAME)) return NAME_GATER;
  return shown_design()->picture == PICTURE ? ALLOWED : WRONG_PICTURE;
}
static uint16_t warning_for_mine_layer(void)
{
  uint16_t dispensers = part_at(PART_B_AT, MINE_DISPENSER, 1, 3), engine = part_at(PART_A_AT, ENGINE, 4, 1);
  if (!slot_holds(0, engine, 1) || !slot_holds(2, dispensers, 3)) return MINE_LAYER_PARTS;
  return is_named_otherwise(MINE_LAYER_NAME) ? NAME_MINE_LAYER : ALLOWED;
}
static uint16_t warning_for_colony_ship(void)
{
  uint16_t module = part_at(PART_B_AT, MECHANICAL, 0, 1), engine = part_at(PART_A_AT, ENGINE, 4, 1);
  return slot_holds(0, engine, 1) && slot_holds(1, module, 1) ? ALLOWED : MISSING_PARTS;
}
static uint16_t warning_for_destroyer(void)
{
  enum { PICTURE = 25 };
  uint16_t engine = part_at(PART_B_AT, ENGINE, 10, 1), tank = part_at(PART_C_AT, MECHANICAL, 5, 1), computer = part_at(PART_D_AT, ELECTRICAL, 5, 1);
  uint16_t laser = part_at(PART_A_AT, BEAM_WEAPON, 3, 1), armor = part_at(PART_E_AT, ARMOR, 2, 2);
  bool complete = slot_holds(0, engine, 1) && slot_holds(1, laser, 1) && slot_holds(2, laser, 1) && slot_holds(3, laser, 1) && slot_holds(4, armor, 2) &&
                  slot_holds(5, tank, 1) && slot_holds(6, computer, 1);
  if (!complete) return DESTROYER_PARTS;
  return shown_design()->picture == PICTURE ? ALLOWED : WRONG_PICTURE;
}
static uint16_t warning_for_bomber(void)
{
  uint16_t engine = part_at(PART_B_AT, ENGINE, 10, 2), tank = part_at(PART_C_AT, MECHANICAL, 5, 1), bombs = part_at(PART_A_AT, BOMB, 1, 4);
  return slot_holds(0, engine, 2) && slot_holds(1, bombs, 4) && slot_holds(2, bombs, 4) && slot_holds(3, tank, 1) ? ALLOWED : BOMBER_PARTS;
}
/* The design that is accepted this year. */
static uint16_t warning_for_accept(void)
{
  switch (g_current_turn) {
    case 13: return g_tutorial_step == 336 ? warning_for_mini_miner() : NOT_THIS_STEP;
    case 20: return g_tutorial_step == 416 ? warning_for_gater() : NOT_THIS_STEP;
    case 22: return g_tutorial_step == 448 ? warning_for_mine_layer() : NOT_THIS_STEP;
    case 25: return warning_for_colony_ship();
    case 27: return g_tutorial_step == 544 ? warning_for_destroyer() : NOT_THIS_STEP;
    case 29: return g_tutorial_step == 576 ? warning_for_bomber() : NOT_THIS_STEP;
    default: return NOT_NOW;
  }
}

/* tutorial_allows: may the player press this button of the ship designer now? If not, they are told why.
 * Tag: 31:0xa748 FUN_10f0_a748, FAR CDECL (DO_ action); AX = allowed. 1066 bytes with its jump table. */
DECOMP(31, 0xa748, tutorial_allows, FAR_CDECL)
uint16_t tutorial_allows(uint16_t action)
{
  FRAME_ENTER(ALLOWS_FRAME);
  bool allowed = false;
  if (action <= DO_LEAVE_EDIT_maybe) {
    uint16_t warning = FINISH_DESIGN;
    if (action == DO_DELETE) warning = NOT_DELETE;
    else if (action == DO_COPY) warning = warning_for_copy();
    else if (action == DO_EDIT) warning = warning_for_edit();
    else if (action == DO_ACCEPT) warning = warning_for_accept();
    allowed = warning == ALLOWED;
    if (!allowed) CALL(warn_in_tutorial, warning);
  }
  FRAME_LEAVE();
  return allowed;
}

/* tutorial_allows_merge: are the right fleets selected in the Merge Fleets dialog: the first two in year 23, two others in year 27?
 * Tag: 31:0xab72 FUN_10f0_ab72, FAR CDECL (no arguments); AX = allowed. No frame. */
DECOMP(31, 0xab72, tutorial_allows_merge, FAR_CDECL)
uint16_t tutorial_allows_merge(void)
{
  enum { FREIGHTER_YEAR = 23, COLONIST_YEAR = 27, NO_MERGE_NOW = 512, WRONG_FLEETS = 510, CHOICES = 4 };
  if (g_current_turn != FREIGHTER_YEAR && g_current_turn != COLONIST_YEAR) {
    CALL(warn_in_tutorial, NO_MERGE_NOW);
    return 0;
  }
  bool right = true;
  for (uint16_t n = 0; n < CHOICES; n++) {
    bool wanted = (n < CHOICES / 2) == (g_current_turn == FREIGHTER_YEAR);
    bool selected = NEAR_AT(uint16_ua, g_merge_fleet_indices + n * sizeof(uint16_t)) != NONE;
    if (selected != wanted) right = false;
  }
  if (right) return 1;
  CALL(warn_in_tutorial, WRONG_FLEETS);
  g_tutorial_help = HELP_MERGE;
  return 0;
}
