/* Decompiled code segment 25 (NE segment 25, selector 0x00C8): the ship designer. Its dialog (SLOTDLG) shows the player's designs, the hulls,
 * the designs of enemies and the parts; a design is made by dragging parts into the slots of a hull. */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/ctl.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/user.h"
#include "src/info.h"
#include "src/pane.h"

/* What the designer shows (g_designer_view), in the order of the radio buttons. */
enum { VIEW_EXISTING = 0, VIEW_HULLS = 1, VIEW_ENEMY = 2, VIEW_PARTS = 3, VIEW_EDIT = 4 };

/* The controls of the dialog. */
enum {
  ID_DONE = 1, ID_CANCEL = 2, ID_HELP = 118, ID_PART_LIST = 2060, ID_SHIPS = 2064, ID_STARBASES = 2065, ID_FIRST_VIEW = 2066, ID_LAST_VIEW = 2069,
  ID_COPY = 2070, ID_DELETE = 2071, ID_EDIT = 2072, ID_COMBO = 2074, ID_NAME = 2075
};

/* DGROUP data without a type of its own. */
enum {
  DS_EDITED_DESIGN = 9910, DS_CARGO_BOX = 9790, DS_SLOT_PLACES = 10562, DS_BACK_ARROW = 23016, DS_NEXT_ARROW = 23024, DS_PART_BITMAPS = 10248,
  DS_INFO_TEXT = 19590, DS_WINDOW_PLACE = 3192, DS_DONE = 3200
};

/* The categories of parts, one bit each, as in DesignSlot.category. */
enum { CATEGORY_ENGINE = 1, CATEGORY_ORBITAL = 512, CATEGORY_STARBASE_HULL = 1024, CATEGORY_ELECTRICAL = 2048, CATEGORY_MECHANICAL = 4096, CATEGORY_SHIP_HULL = 16384 };

enum {
  NOTHING_SELECTED = -2, LIST_SELECTED = -1, SLOT_SIZE = 64, FIRST_STARBASE = 32, SHIP_HULLS = 32, STARBASE_HULLS = 5, FIRST_STARBASE_DESIGN = 16,
  DESIGN_NUMBER_SHIFT = 2, DESIGN_NUMBER_MASK = 31, DESIGN_FLAG_FOREIGN_HULL = 128, TUTORIAL = 8, ONE_STARBASE_DESIGN = 4096,
  LAYOUT_VERSION = 7 /* ShipDesign.version */, PICTURE_COLUMN_MASK = 7, PICTURE_ROW_MASK = 24, PICTURE_ROW_SHIFT = 3, PICTURE_SHEET_SHIFT = 5
};

static struct ShipDesign *shown_design(void) { return FAR_AT(struct ShipDesign, g_design_shown); }
static struct ShipDesign *edited_design(void) { return &NEAR_AT(struct ShipDesign, DS_EDITED_DESIGN); }
static const struct HullRecord *hull_record(uint16_t hull) { return FAR_AT(struct HullRecord, CALL(kind4000_400_record, hull)); }
static uint16_t slot_place(int16_t slot) { return (uint16_t)(DS_SLOT_PLACES + slot * (int16_t)sizeof(RectUA)); }
static uint16_t control(uint16_t window, uint16_t id) { return GetDlgItem(window, (int16_t)id); }
static void show_control(uint16_t window, uint16_t id, int16_t how) { ShowWindow(control(window, id), how); }
static void enable_control(uint16_t id, bool enabled) { EnableWindow(control(g_designer_window, id), enabled); }
static void tell_tutorial(void) {
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0) CALL(next_tutorial_step);
}
static int16_t picture_column_x(uint16_t picture) { return (int16_t)((picture & PICTURE_COLUMN_MASK) * SLOT_SIZE); }
static int16_t picture_row(uint16_t picture) { return (int16_t)((picture & PICTURE_ROW_MASK) >> PICTURE_ROW_SHIFT); }
static uint32_t point_of(const PointUA *at) { return *(const uint32_ua *)at; }

/* The picture of a part. */
static void draw_part(uint16_t dc, int16_t x, int16_t y, uint16_t picture) {
  enum { LAST_ROW = 3 };
  uint16_t bitmap = NEAR_AT(uint16_ua, (uint16_t)(DS_PART_BITMAPS + (picture >> PICTURE_SHEET_SHIFT) * sizeof(uint16_t)));
  CALL(draw_bitmap, dc, x, y, SLOT_SIZE, SLOT_SIZE, bitmap, picture_column_x(picture), (LAST_ROW - picture_row(picture)) * SLOT_SIZE, SLOT_SIZE, SLOT_SIZE,
       ARG32(SRCCOPY));
}

/* A line of the part list starts with letters for the category, the item and the picture, then comes the name. This is what the line in the text buffer
 * stands for. */
enum { LETTERS = 26, FIRST_LETTER = 'A', LISTED_CATEGORY = 0, LISTED_ITEM = 1, LISTED_PICTURE = 2, LISTED_NAME = 4 };
static struct DesignSlot listed_part(void) {
  const int8_t *text = &NEAR_AT(int8_t, DS_TEXT_BUFFER);
  return (struct DesignSlot){(uint16_t)(1u << ((text[LISTED_CATEGORY] - FIRST_LETTER) & 31)), (uint8_t)(text[LISTED_ITEM] - FIRST_LETTER), 1};
}
static uint16_t listed_picture(void) {
  const int8_t *letters = &NEAR_AT(int8_t, DS_TEXT_BUFFER + LISTED_PICTURE);
  return (uint16_t)(letters[0] - FIRST_LETTER + LETTERS * (letters[1] - FIRST_LETTER));
}

/* open_ship_designer: run the ship designer, and fill the production list again afterwards.
 * Tag: 25:0x0000 FUN_10c0_0000, FAR CDECL (width, height of the client area); AX = 0. */
DECOMP(25, 0x0000, open_ship_designer, FAR_CDECL)
uint16_t open_ship_designer(uint16_t width, uint16_t height)
{
  enum { FRAME = 4, SLOTDLG_AT = 502, TEMPLATE = 92, HIGH_DISPLAY = 192, EXTRA_LINES = 3, PLANET_SELECTED = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  g_designer_width = width;
  g_designer_height = height;
  if ((g_ui_flags_b_maybe & HIGH_DISPLAY) != 0) g_designer_height = (uint16_t)(g_designer_height + EXTRA_LINES * g_text_line_height);
  g_designing_starbases = 0;
  g_design_shown = CALL(nth_own_design, 0);
  uint32_t procedure = MakeProcInstance(MK_FP(SEG_SEL(25), SLOTDLG_AT), g_app_instance);
  DialogBox(g_app_instance, TEMPLATE, g_main_window, procedure);
  FreeProcInstance(procedure);
  if (g_selection_kind_maybe == PLANET_SELECTED && g_list_data_ptr_maybe != 0)
    CALL(fill_production_list, g_production_list_box, ARG32(g_list_data_ptr_maybe), 0, 0);
  FRAME_LEAVE();
  return 0;
}

/* show_designer_buttons: show or hide the buttons that choose a design; while they are hidden, "OK" is there and "Done" is "Cancel".
 * Tag: 25:0x011a FUN_10c0_011a, FAR CDECL (window, how: SW_SHOW or SW_HIDE); no result. */
DECOMP(25, 0x011a, show_designer_buttons, FAR_CDECL)
void show_designer_buttons(uint16_t window, uint16_t how)
{
  enum { DONE_TEXT = 722, CANCEL_TEXT = 723 };
  static const uint16_t buttons[] = {ID_COPY, ID_EDIT, ID_DELETE, ID_SHIPS, ID_STARBASES, ID_FIRST_VIEW, ID_FIRST_VIEW + 1, ID_FIRST_VIEW + 2, ID_LAST_VIEW};
  FRAME_ENTER_REGS(0, 2);
  for (uint16_t n = 0; n < sizeof buttons / sizeof buttons[0]; n++) show_control(window, buttons[n], (int16_t)how);
  show_control(window, ID_DONE, how == SW_SHOW ? SW_HIDE : SW_SHOW);
  SetDlgItemText(window, ID_CANCEL, ds_far(game_text(how == SW_SHOW ? DONE_TEXT : CANCEL_TEXT)));
  FRAME_LEAVE();
}

/* ---- The dialog procedure ---------------------------------------------------------------------------------------------------------------------- */

/* The frame of SLOTDLG. Some places hold different things for different messages. */
enum {
  DIALOG_FRAME = 128, DONE_PART_AT = -120, PAINT_AT = -80, WINDOW_AT = -48, GROUP_AT = -40, CLIENT_AT = -32, QUERY_AT = -24, HULL_QUERY_AT = -16, MOUSE_AT = -4,
  BEGUN_AT = -4, SHOWN_BEGUN_AT = -2
};

/* The name of a design, as a far pointer. */
static uint32_t name_of(uint32_t design) { return design + offsetof(struct ShipDesign, name); }
/* The number of a design among those of its player, starbases from 16 on. */
static uint16_t design_number(const struct ShipDesign *design) { return (design->flags >> DESIGN_NUMBER_SHIFT) & DESIGN_NUMBER_MASK; }
static bool is_hull_usable(uint16_t query) { return CALL16(check_item_usable, query) == 1; }
static uint32_t own_design_address(uint16_t n) {
  if (g_designing_starbases == 0) return ds_far((uint16_t)(DS_DEFAULT_SHIP_DESIGNS + n * sizeof(struct ShipDesign)));
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SB_DESIGNS + g_current_player * sizeof(FARPTR)));
  return MK_FP(FP_SEG(designs), (uint16_t)(FP_OFF(designs) + n * sizeof(struct ShipDesign)));
}
/* The starbases of a race with alternate reality: it always keeps its first design. */
static bool shows_living_starbases(void) { return g_designing_starbases != 0 && is_alternate_reality(g_current_player); }

/* One design more or less in the record of the player. */
static void count_design(int16_t change) {
  struct Player *me = player_row(g_current_player);
  if (g_designing_starbases != 0) me->fleet_and_sb_counts = (uint16_t)(me->fleet_and_sb_counts + change * ONE_STARBASE_DESIGN);
  else me->design_count = (uint8_t)(me->design_count + change);
}

/* The categories the part list shows for line n of the combo box; line 0 is all parts. The tables are in the code segment. */
enum { STARBASE_CATEGORIES_CS_AT = 157, SHIP_CATEGORIES_CS_AT = 199 };
static uint16_t categories_in(uint16_t table, uint16_t line) { return *FAR_REC(uint16_ua, SEG_SEL(25), (uint16_t)(table + line * sizeof(uint16_t))); }
static uint16_t listed_categories(uint16_t line) {
  return categories_in(g_designing_starbases != 0 ? STARBASE_CATEGORIES_CS_AT : SHIP_CATEGORIES_CS_AT, line);
}
static void list_parts(uint16_t window, uint16_t categories) { CALL(fill_part_list, control(window, ID_PART_LIST), categories); }

/* The left edge of the part of the dialog with the hull. */
static int16_t hull_left(int16_t right) {
  enum { HULL_WIDTH = 352 };
  int16_t middle = (int16_t)(right >> 1), beside_hull = (int16_t)(right - HULL_WIDTH);
  return middle <= beside_hull ? middle : beside_hull;
}
static void repaint_hull(uint16_t window) {
  RectUA *client = &BP_LOCAL(RectUA, CLIENT_AT);
  GetClientRect(window, bp_far(CLIENT_AT));
  client->left = hull_left(client->right);
  InvalidateRect(window, bp_far(CLIENT_AT), 1);
}

/* A frame with a title around a column of radio buttons. */
static void draw_group(uint16_t window, uint16_t dc, uint16_t first, uint16_t last, uint16_t title, int16_t title_length) {
  enum { TITLE_INDENT = 8, CORNER = 4, RAISED = -1 };
  RectUA *group = &BP_LOCAL(RectUA, GROUP_AT);
  const RectUA *lowest = &BP_LOCAL(RectUA, CLIENT_AT);
  GetWindowRect(control(window, first), bp_far(GROUP_AT));
  ScreenToClient(window, bp_far(GROUP_AT));
  GetWindowRect(control(window, last), bp_far(CLIENT_AT));
  ScreenToClient(window, bp_far(CLIENT_AT + CORNER));
  group->right = lowest->right;
  group->bottom = lowest->bottom;
  CALL(inflate_rect, bp_near(GROUP_AT), g_text_line_height, (int16_t)g_text_line_height >> 1);
  CALL(draw_edge, dc, bp_near(GROUP_AT), RAISED);
  SetBkColor(dc, g_color_btnface);
  SelectObject(dc, g_font_arial_bold_8pt);
  TextOut(dc, (int16_t)(group->left + TITLE_INDENT), (int16_t)(group->top - ((int16_t)g_text_line_height >> 1)), ds_far(game_text(title)), title_length);
  SelectObject(dc, g_font_arial_8pt);
}

static void paint_designer(uint16_t window) {
  enum { DESIGN_TITLE = 724, VIEW_TITLE = 725, ALL = -1 };
  uint16_t dc = BeginPaint(window, bp_far(PAINT_AT));
  if (g_designer_view != VIEW_EDIT) {
    draw_group(window, dc, ID_SHIPS, ID_STARBASES, DESIGN_TITLE, 6);
    draw_group(window, dc, ID_FIRST_VIEW, ID_LAST_VIEW, VIEW_TITLE, 4);
  }
  GetClientRect(window, bp_far(CLIENT_AT));
  CALL(draw_design_layout, window, dc, bp_near(CLIENT_AT), ALL);
  CALL(draw_part_details, window, dc, ALL);
  CALL(draw_design_numbers, window, dc, ALL, 0);
  EndPaint(window, bp_far(PAINT_AT));
}

/* The radio buttons and the other text control have the colour of the dialog. AX = the brush, or 0. */
static uint16_t control_color(uint16_t window, uint16_t dc, uint16_t colored) {
  enum { ID_TEXT = 1035 };
  uint16_t id = ID_SHIPS;
  while (id <= ID_LAST_VIEW && control(window, id) != colored) id++;
  if (id > ID_LAST_VIEW && control(window, ID_TEXT) != colored) return 0;
  SetBkColor(dc, g_color_btnface);
  return g_brush_btnface;
}

/* A hand over the two arrows below the picture of the hull. */
static bool set_arrow_cursor(uint16_t window) {
  GetCursorPos(bp_far(MOUSE_AT));
  ScreenToClient(window, bp_far(MOUSE_AT));
  uint32_t mouse = point_of(&BP_LOCAL(PointUA, MOUSE_AT));
  if (PtInRect(ds_far(DS_BACK_ARROW), mouse) == 0 && PtInRect(ds_far(DS_NEXT_ARROW), mouse) == 0) return false;
  SetCursor(g_cursor_hot_spot);
  return true;
}

static void draw_part_line(uint32_t item_at) {
  enum { NO_ITEM = 65535, FOCUS_OF_NOTHING = -2, LINE_INSET = -4 };
  const DRAWITEMSTRUCT16 *item = FAR_AT(DRAWITEMSTRUCT16, item_at);
  if (item->itemID == NO_ITEM) {
    CALL(draw_item_focus, ARG32(item_at), FOCUS_OF_NOTHING);
  } else if (item->itemAction == ODA_DRAWENTIRE || item->itemAction == ODA_SELECT || item->itemAction == ODA_FOCUS) {
    CALL(draw_part_list_item, ARG32(item_at), LINE_INSET);
  }
}

static void place_part_list(uint16_t list) {
  enum { FROM_RIGHT = 256, TOP = 32, WIDTH = 240, HEIGHT = 266 };
  SetWindowPos(list, 0, (int16_t)(g_designer_width - FROM_RIGHT), TOP, WIDTH, HEIGHT, SWP_NOZORDER);
}

/* A button in the lower right corner. */
static void place_button(uint16_t window, uint16_t id, uint16_t from_right, uint16_t flags) {
  enum { WIDTH = 60, MARGIN = 6 };
  int16_t height = (int16_t)((int16_t)(3 * g_text_line_height) / 2);
  SetWindowPos(control(window, id), 0, (int16_t)(g_designer_width - from_right), (int16_t)(g_designer_height - height - MARGIN), WIDTH, height, flags);
}

static void init_designer(uint16_t window) {
  enum { COMBO_FROM_RIGHT = 264, COMBO_TOP = 8, COMBO_WIDTH = 240, COMBO_HEIGHT = 100, DETAILS_TOP = 340 };
  enum { OK_FROM_RIGHT = 198, CANCEL_FROM_RIGHT = 132, HELP_FROM_RIGHT = 66 };
  g_design_is_new = 0;
  g_designer_window = window;
  GetWindowRect(window, bp_far(WINDOW_AT));
  GetClientRect(window, bp_far(CLIENT_AT));
  const RectUA *outside = &BP_LOCAL(RectUA, WINDOW_AT), *client = &BP_LOCAL(RectUA, CLIENT_AT);
  SetWindowPos(window, 0, 0, 0, (int16_t)(outside->right - outside->left - client->right + g_designer_width),
               (int16_t)(outside->bottom - outside->top - client->bottom + g_designer_height), SWP_NOMOVE | SWP_NOZORDER);
  CALL(window_place, window, DS_WINDOW_PLACE, 1);
  CALL(place_design_slots);
  uint16_t list = control(window, ID_PART_LIST);
  place_part_list(list);
  CALL(fill_part_list, list, categories_in(SHIP_CATEGORIES_CS_AT, 0));
  g_design_details_top = DETAILS_TOP;
  g_part_list_procedure = GetWindowLong(list, GWL_WNDPROC);
  SetWindowLong(list, GWL_WNDPROC, g_fake_list_proc_instance);
  CheckRadioButton(window, ID_SHIPS, ID_STARBASES, ID_SHIPS);
  CheckRadioButton(window, ID_FIRST_VIEW, ID_LAST_VIEW, ID_FIRST_VIEW);
  g_designer_view = VIEW_EXISTING;
  uint16_t combo = control(window, ID_COMBO);
  SetWindowPos(combo, 0, (int16_t)(g_designer_width - COMBO_FROM_RIGHT), COMBO_TOP, COMBO_WIDTH, COMBO_HEIGHT, SWP_NOZORDER);
  CALL(fill_design_combo, combo, g_designer_view);
  place_button(window, ID_DONE, OK_FROM_RIGHT, SWP_NOZORDER | SWP_HIDEWINDOW);
  place_button(window, ID_CANCEL, CANCEL_FROM_RIGHT, SWP_NOZORDER);
  place_button(window, ID_HELP, HELP_FROM_RIGHT, SWP_NOZORDER);
  SetDlgItemText(window, ID_CANCEL, ds_far(DS_DONE));
  tell_tutorial();
}

/* Whether hull n is allowed by the technology and the race; `query_at` is where the question lies in the frame. */
static bool may_build_hull(int16_t query_at, uint8_t n) {
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, query_at);
  query->part.category = g_designing_starbases != 0 ? CATEGORY_STARBASE_HULL : CATEGORY_SHIP_HULL;
  query->part.item = n;
  return is_hull_usable(bp_near(query_at));
}
/* The hull in line `line` of the combo box, which only lists the ones the player can build. */
static uint16_t listed_hull(int16_t query_at, int32_t line) {
  int16_t count = g_designing_starbases != 0 ? STARBASE_HULLS : SHIP_HULLS, n = 0;
  for (; n < count; n++)
    if (may_build_hull(query_at, (uint8_t)n) && line-- <= 0) break;
  return (uint16_t)(g_designing_starbases != 0 ? n + FIRST_STARBASE : n);
}
/* The hull fields of a design; the slots get what the hull says about them. */
static void copy_hull(uint32_t design, uint16_t hull) { memcpy(LIN(design), hull_record(hull), offsetof(struct ShipDesign, version)); }

/* Show a hull without any parts. */
static void show_bare_hull(uint16_t hull) {
  struct ShipDesign *design = edited_design();
  copy_hull(ds_far(DS_EDITED_DESIGN), hull);
  design->hull = (uint8_t)hull;
  for (uint16_t n = 0; n < design->slot_count; n++) design->slots[n].count = 0;
  g_design_shown = ds_far(DS_EDITED_DESIGN);
  CALL(recompute_design_stats, ARG32(g_design_shown));
}

/* Show the player's design in line `line`; only one of which nothing was built or ordered can be edited. */
static void show_own_design(int32_t line) {
  bool living = shows_living_starbases();
  g_design_shown = CALL(nth_own_design, line);
  CALL(count_queued_ships, design_number(shown_design()), bp_near(SHOWN_BEGUN_AT)); /* the number itself is not looked at */
  bool unused = shown_design()->total_remaining == 0;
  enable_control(ID_EDIT, unused && BP_LOCAL(uint16_ua, SHOWN_BEGUN_AT) == 0 && (!living || line > 0));
  if (living) enable_control(ID_DELETE, line > 0 && shown_design()->total_remaining == 0);
}

/* Show what the chosen line of the combo box stands for. */
static void show_chosen(uint16_t window) {
  enum { ALL = -1, NO_LINE = -1 };
  int32_t line = (int32_t)SendMessage(control(window, ID_COMBO), CB_GETCURSEL, 0, 0);
  if (g_designer_view == VIEW_PARTS || g_designer_view == VIEW_EDIT) {
    list_parts(window, line == NO_LINE ? 0 : listed_categories((uint16_t)line));
  } else if (g_designer_view <= VIEW_ENEMY) {
    if (g_designer_view == VIEW_EXISTING && line != NO_LINE) {
      show_own_design(line);
    } else if (g_designer_view == VIEW_HULLS && line != NO_LINE) {
      show_bare_hull(listed_hull(HULL_QUERY_AT, line));
    } else if (line != NO_LINE) {
      g_design_shown = CALL(nth_foreign_design, line);
      if (shown_design()->version != LAYOUT_VERSION) show_bare_hull(shown_design()->hull);
    }
    CALL(place_design_slots);
    repaint_hull(window);
  }
  CALL(select_design_slot, NOTHING_SELECTED);
  CALL(draw_design_numbers, window, 0, ALL, 0);
  if (g_design_shown == 0) {
    enable_control(ID_DELETE, false);
    enable_control(ID_EDIT, false);
    enable_control(ID_COPY, false);
  }
  tell_tutorial();
}

/* One of the radio buttons "Ship" and "Starbase". */
static void choose_kind(uint16_t window, uint16_t starbases) {
  g_designing_starbases = starbases;
  repaint_hull(window);
  g_design_shown = 0;
  g_design_is_new = 0;
  list_parts(window, listed_categories(0));
  uint16_t combo = control(window, ID_COMBO);
  CALL(fill_design_combo, combo, g_designer_view);
  SendMessage(combo, CB_SETCURSEL, 0, 0);
  show_chosen(window);
}

/* One of the four radio buttons for the view; line `line` of the combo box is chosen. */
static void choose_view(uint16_t window, uint16_t id, uint16_t line) {
  enum { FROM_RIGHT = 256, NOT_AT_PARTS = 8, TOP = 8 };
  RectUA *client = &BP_LOCAL(RectUA, CLIENT_AT);
  g_design_shown = 0;
  g_design_is_new = 0;
  g_designer_view = (uint16_t)(id - ID_FIRST_VIEW);
  uint16_t combo = control(window, ID_COMBO);
  CALL(place_design_slots);
  CALL(fill_design_combo, combo, g_designer_view);
  SendMessage(combo, CB_SETCURSEL, line, 0);
  SetWindowPos(combo, 0, (int16_t)(g_designer_width - (id == ID_LAST_VIEW ? 0 : NOT_AT_PARTS) - FROM_RIGHT), TOP, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
  GetClientRect(window, bp_far(CLIENT_AT));
  int16_t left = client->left;
  client->left = hull_left(client->right);
  InvalidateRect(window, bp_far(CLIENT_AT), 1);
  client->right = client->left;
  client->left = left;
  client->top = (int16_t)g_design_details_top;
  InvalidateRect(window, bp_far(CLIENT_AT), 1);
  uint16_t list = control(window, ID_PART_LIST);
  ShowWindow(list, g_designer_view == VIEW_PARTS ? SW_SHOW : SW_HIDE);
  if (id != ID_LAST_VIEW) show_chosen(window);
  else tell_tutorial();
}

/* The player typed in the name of the design: it is kept as short as the lists can show it. */
static void name_changed(uint16_t window, uint16_t edit) {
  enum { LONGEST = 250, WIDTH = 160, NAME_PART = 256 };
  g_rename_edit_reentry_guard = 1;
  GetWindowText(edit, ds_far(DS_TEXT_BUFFER), LONGEST);
  uint32_t selection = SendMessage(edit, EM_GETSEL, 0, 0);
  if (CALL16(cut_text_to_width, ARG32(ds_far(DS_TEXT_BUFFER)), WIDTH) == 0) {
    SetWindowText(edit, ds_far(DS_TEXT_BUFFER));
    SendMessage(edit, EM_SETSEL, 0, selection);
  }
  lstrcpy(name_of(g_design_shown), ds_far(DS_TEXT_BUFFER));
  CALL(draw_design_numbers, window, 0, NAME_PART, 0);
  g_rename_edit_reentry_guard = 0;
  tell_tutorial();
}

/* Write the question whether a design is really to be deleted, although ships of it exist or are ordered. */
static void write_delete_question(uint32_t design_at, uint16_t queued) {
  enum { ABOUT_SHIPS = 613, ABOUT_STARBASES = 616, PARTLY_BUILT = 727, ONLY_QUEUED = 1, ONLY_BUILT = 2 };
  enum { DS_NOT_BEGUN = 3205, DS_NO_S = 3206, DS_S = 3207, DS_QUEUE_NOT_BEGUN = 3209, DS_QUEUE_NO_S = 3210, DS_QUEUE_S = 3211, DS_BUILT_NO_S = 3213, DS_BUILT_S = 3214 };
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  uint16_t text = g_designing_starbases != 0 ? ABOUT_STARBASES : ABOUT_SHIPS, words;
  CALL(load_string_near, PARTLY_BUILT, bp_near(DONE_PART_AT));
  bool begun = BP_LOCAL(uint16_ua, BEGUN_AT) != 0;
  if (design->total_remaining != 0 && queued != 0) {
    push32(ds_far(begun ? bp_near(DONE_PART_AT) : DS_NOT_BEGUN));
    push16(queued);
    push32(ds_far(design->total_remaining == 1 ? DS_NO_S : DS_S));
    push32(name_of(design_at));
    push16((uint16_t)design->total_remaining);
    words = 8;
  } else if (queued != 0) {
    text += ONLY_QUEUED;
    push32(ds_far(begun ? bp_near(DONE_PART_AT) : DS_QUEUE_NOT_BEGUN));
    push32(ds_far(queued == 1 ? DS_QUEUE_NO_S : DS_QUEUE_S));
    push32(name_of(design_at));
    push16(queued);
    words = 7;
  } else {
    text += ONLY_BUILT;
    push32(ds_far(design->total_remaining == 1 ? DS_BUILT_NO_S : DS_BUILT_S));
    push32(name_of(design_at));
    push16((uint16_t)design->total_remaining);
    words = 5;
  }
  uint16_t arguments = rt_sp;
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(game_text(text)), MK_FP(rt_ss, arguments));
  drop_words(words);
}

/* The button "Delete". Answers whether a design was deleted that had only just been made. `line` gets its line in the combo box. */
static bool delete_design(uint16_t window, uint16_t *line_out) {
  enum { STEP = 0, TITLE = 726, YES_NO_SECOND = 8228 };
  BP_LOCAL(uint16_ua, BEGUN_AT) = 0;
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0 && CALL16(tutorial_allows, STEP) == 0) return false;
  uint16_t combo = control(window, ID_COMBO);
  int32_t line = (int32_t)SendMessage(combo, CB_GETCURSEL, 0, 0);
  *line_out = (uint16_t)line;
  uint32_t design_at = CALL(nth_own_design, line);
  if (line < 0 || design_at == 0) return false;
  if (line == 0 && shows_living_starbases()) return false;
  struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  uint16_t queued = CALL16(count_queued_ships, design_number(design), bp_near(BEGUN_AT));
  if (design->total_remaining != 0 || queued != 0) {
    write_delete_question(design_at, queued);
    uint16_t focus = GetFocus();
    int16_t answer = MessageBox(focus, ds_far(DS_TEXT_BUFFER), ds_far(game_text(TITLE)), YES_NO_SECOND);
    SetFocus(window);
    if (answer == IDNO) return false;
    if (design->total_remaining != 0) {
      CALL(remove_design_from_fleets, design_number(design), g_current_player);
      InvalidateRect(g_hwnd_map, 0, 1);
      InvalidateRect(g_hwnd_message_window, 0, 1);
    } else {
      CALL(remove_design_from_queues, design_number(design));
    }
  }
  design->flags |= DESIGN_FLAG_FREE;
  design->total_built = 0;
  design->total_remaining = 0;
  count_design(-1);
  CALL(log_design_change, ARG32(design_at));
  CALL(fill_design_combo, combo, g_designer_view);
  g_design_shown = CALL(nth_own_design, 0);
  if (shows_living_starbases() || g_design_shown == 0) {
    enable_control(ID_DELETE, false);
    enable_control(ID_EDIT, false);
    if (g_design_shown == 0) enable_control(ID_COPY, false);
  }
  CALL(place_design_slots);
  repaint_hull(window);
  return g_design_is_new != 0;
}

/* Take the shown design into the hull and the part list, so that its parts can be moved. */
static void edit_shown_design(uint16_t window) {
  enum { LIST_LEFT = 16, LIST_TOP = 32, COMBO_TOP = 8, NAME_FROM_RIGHT = 264, NAME_WIDTH = 240, DS_EDITED_NAME = 9918, LONGEST_NAME = 31 };
  enum { MOVE_AND_SHOW = SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW };
  if (g_design_shown == 0) return;
  InvalidateRect(window, 0, 1);
  g_designer_view = VIEW_EDIT;
  g_edited_design_number = design_number(shown_design());
  *edited_design() = *shown_design();
  g_design_shown = ds_far(DS_EDITED_DESIGN);
  list_parts(window, listed_categories(0));
  CALL(fill_design_combo, control(window, ID_COMBO), g_designer_view);
  CALL(show_designer_buttons, window, SW_HIDE);
  SetWindowPos(control(window, ID_PART_LIST), 0, LIST_LEFT, LIST_TOP, 0, 0, MOVE_AND_SHOW);
  SetWindowPos(control(window, ID_COMBO), 0, LIST_LEFT, COMBO_TOP, 0, 0, MOVE_AND_SHOW);
  SetWindowPos(control(window, ID_NAME), 0, (int16_t)(g_designer_width - NAME_FROM_RIGHT), COMBO_TOP, NAME_WIDTH, (int16_t)(3 * g_text_line_height) >> 1,
               SWP_NOZORDER | SWP_SHOWWINDOW);
  SetWindowText(control(window, ID_NAME), ds_far(DS_EDITED_NAME));
  SendMessage(control(window, ID_NAME), EM_LIMITTEXT, LONGEST_NAME, 0);
  tell_tutorial();
}

/* The first unused design of the player; the number of designs there can be when all are in use. */
static uint16_t free_design(void) {
  uint16_t count = g_designing_starbases != 0 ? STARBASE_DESIGNS_PER_PLAYER : SHIP_DESIGNS_PER_PLAYER, n = 0;
  while (n < count && (FAR_AT(struct ShipDesign, own_design_address(n))->flags & DESIGN_FLAG_FREE) == 0) n++;
  return n;
}

/* Make a design with nothing in its slots from the hull in line `line`. */
static void design_from_hull(uint32_t target, int32_t line) {
  uint16_t hull = listed_hull(QUERY_AT, line);
  struct ShipDesign *design = FAR_AT(struct ShipDesign, target);
  memset(design, 0, sizeof *design);
  copy_hull(target, hull);
  design->version = LAYOUT_VERSION;
  memset(design->slots, 0, sizeof design->slots);
}

/* Take the parts that the player cannot build out of a design. */
static void remove_foreign_parts(struct ShipDesign *design) {
  for (uint16_t n = 0; n < design->slot_count; n++) {
    if (design->slots[n].count == 0) continue;
    BP_LOCAL(struct PartQuery, QUERY_AT).part = design->slots[n];
    if (!is_hull_usable(bp_near(QUERY_AT))) design->slots[n].count = 0;
  }
}

/* Copy the design in line `line` of the player, or of the others, into a free one. Answers whether that was possible. */
static bool design_from_design(uint32_t target, int32_t line) {
  enum { CANNOT_BUILD_HULL = 1283, ICON_STOP = 16 };
  bool own = g_designer_view == VIEW_EXISTING;
  uint32_t source_at = own ? CALL(nth_own_design, line) : CALL(nth_foreign_design, line);
  const struct ShipDesign *source = FAR_AT(struct ShipDesign, source_at);
  if (!own || (source->flags & DESIGN_FLAG_FOREIGN_HULL) != 0) {
    uint8_t hull = (uint8_t)source->hull;
    if (!may_build_hull(QUERY_AT, (uint8_t)(g_designing_starbases != 0 ? hull - FIRST_STARBASE : hull))) {
      CALL(show_message, CANNOT_BUILD_HULL, ICON_STOP);
      return false;
    }
  }
  struct ShipDesign *design = FAR_AT(struct ShipDesign, target);
  *design = *source;
  design->total_remaining = 0;
  design->total_built = 0;
  if (own && (design->flags & DESIGN_FLAG_FOREIGN_HULL) == 0) {
    CALL(number_design_copy, ARG32(name_of(target)));
  } else {
    design->flags &= (uint8_t)~DESIGN_FLAG_FOREIGN_HULL;
    remove_foreign_parts(design);
  }
  return true;
}

/* The button "Copy": a new design from the shown one or from a hull, which is then edited. */
static void copy_design(uint16_t window) {
  enum { STEP = 1 };
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0 && CALL16(tutorial_allows, STEP) == 0) return;
  uint16_t combo = control(window, ID_COMBO);
  int32_t line = (int32_t)SendMessage(combo, CB_GETCURSEL, 0, 0);
  if (line < 0) return;
  uint16_t slot = free_design();
  uint32_t target = own_design_address(slot);
  if (g_designer_view == VIEW_EXISTING || g_designer_view == VIEW_ENEMY) {
    if (!design_from_design(target, line)) return;
  } else {
    design_from_hull(target, line);
  }
  struct ShipDesign *design = FAR_AT(struct ShipDesign, target);
  CheckRadioButton(window, ID_FIRST_VIEW, ID_LAST_VIEW, ID_FIRST_VIEW);
  design->turn_designed = g_current_turn;
  uint16_t number = (uint16_t)(g_designing_starbases != 0 ? slot + FIRST_STARBASE_DESIGN : slot);
  design->flags = (uint8_t)((design->flags & ~(DESIGN_NUMBER_MASK << DESIGN_NUMBER_SHIFT)) | (number & DESIGN_NUMBER_MASK) << DESIGN_NUMBER_SHIFT);
  CALL(recompute_design_stats, ARG32(target));
  count_design(1);
  CALL(log_design_change, ARG32(target));
  CALL(fill_design_combo, combo, g_designer_view);
  SendMessage(combo, CB_SETCURSEL, slot, 0);
  enable_control(ID_EDIT, true);
  g_design_shown = target;
  CALL(place_design_slots);
  g_design_is_new = 1;
  edit_shown_design(window);
}

/* The button "Edit". */
static void edit_design(uint16_t window) {
  enum { STEP = 2 };
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0 && CALL16(tutorial_allows, STEP) == 0) return;
  if (g_designing_starbases != 0 && design_number(shown_design()) == FIRST_STARBASE_DESIGN && is_alternate_reality(g_current_player)) return;
  edit_shown_design(window);
}

/* Copy the edited design to its place among the designs of the player and answer the far pointer to it. */
static uint32_t store_edited_design(void) {
  uint32_t place = own_design_address((uint16_t)(g_edited_design_number - (g_designing_starbases != 0 ? FIRST_STARBASE_DESIGN : 0)));
  *FAR_AT(struct ShipDesign, place) = *edited_design();
  return place;
}

/* Keep the edited design under the name that was typed in. Answers whether it was good; `line` gets its line in the combo box. */
static bool accept_design(uint16_t window, uint16_t *line) {
  enum { NO_ENGINES = 240, ICON_STOP = 16, STEP = 3, DS_EDITED_NAME = 9918, NAME_SIZE = 32 };
  struct ShipDesign *design = edited_design();
  if (g_designing_starbases == 0 && design->slots[0].count == 0) {
    CALL(show_message, NO_ENGINES, ICON_STOP);
    return false;
  }
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0 && CALL16(tutorial_allows, STEP) == 0) return false;
  GetWindowText(control(window, ID_NAME), ds_far(DS_EDITED_NAME), NAME_SIZE);
  design->total_built = 0;
  design->total_remaining = 0;
  design->flags &= (uint8_t)~DESIGN_FLAG_FREE;
  CALL(recompute_design_stats, ARG32(ds_far(DS_EDITED_DESIGN)));
  uint32_t place = store_edited_design();
  CALL(log_design_change, ARG32(g_designing_starbases != 0 ? ds_far(DS_EDITED_DESIGN) : place));
  int16_t before = (int16_t)(g_edited_design_number - (g_designing_starbases != 0 ? FIRST_STARBASE_DESIGN : 0));
  for (int16_t n = 0; n < before; n++)
    if ((FAR_AT(struct ShipDesign, own_design_address((uint16_t)n))->flags & DESIGN_FLAG_FREE) == 0) ++*line;
  return true;
}

/* Give the place of a new design back that was not accepted. */
static void drop_new_design(void) {
  uint32_t design = ds_far(DS_EDITED_DESIGN);
  if (g_designing_starbases != 0) {
    edited_design()->flags |= DESIGN_FLAG_FREE;
    (void)store_edited_design();
  } else {
    design = own_design_address(g_edited_design_number);
    FAR_AT(struct ShipDesign, design)->flags |= DESIGN_FLAG_FREE;
  }
  count_design(-1);
  CALL(log_design_change, ARG32(design));
}

/* "OK" and "Cancel" while a design is edited: back to the existing designs. */
static void end_editing(uint16_t window, uint16_t id) {
  enum { STEP = 4 };
  uint16_t line = 0;
  if (id == ID_DONE) {
    if (!accept_design(window, &line)) return;
  } else if ((g_ui_flags_b_maybe & TUTORIAL) != 0 && CALL16(tutorial_allows, STEP) == 0) {
    return;
  }
  InvalidateRect(window, 0, 1);
  CALL(show_designer_buttons, window, SW_SHOW);
  show_control(window, ID_NAME, SW_HIDE);
  uint16_t list = control(window, ID_PART_LIST);
  CALL(fill_part_list, list, listed_categories(0));
  place_part_list(list);
  show_control(window, ID_PART_LIST, SW_HIDE);
  bool useless = g_designing_starbases == 0 && shown_design()->slots[0].count == 0;
  if (g_design_is_new != 0 && (id == ID_CANCEL || useless)) drop_new_design();
  choose_view(window, ID_FIRST_VIEW, line);
}

static void close_designer(uint16_t window, uint16_t id) {
  CALL(select_design_slot, NOTHING_SELECTED);
  CALL(window_place, window, DS_WINDOW_PLACE, 0);
  g_designer_window = 0;
  EndDialog(window, id == ID_DONE);
  tell_tutorial();
}

static void show_help(uint16_t window) {
  enum { HELP_EDITING = 3039, HELP_DESIGNS = 1066, HELP_ABOUT = 1 };
  WinHelp(window, ds_far(g_help_file_name), HELP_ABOUT, g_designer_view == VIEW_EDIT ? HELP_EDITING : HELP_DESIGNS);
}

/* WM_COMMAND. AX = 1 when the dialog is closed or the help is shown. */
static uint16_t designer_command(uint16_t window, uint16_t id, uint16_t sender, uint16_t event) {
  uint16_t line;
  switch (id) {
    case ID_SHIPS:
    case ID_STARBASES:
      if (event == BN_CLICKED) choose_kind(window, (uint16_t)(id - ID_SHIPS));
      break;
    case ID_FIRST_VIEW:
    case ID_FIRST_VIEW + 1:
    case ID_FIRST_VIEW + 2:
    case ID_LAST_VIEW:
      if (event == BN_CLICKED) choose_view(window, id, 0);
      break;
    case ID_NAME:
      if (event == EN_UPDATE && g_rename_edit_reentry_guard == 0) name_changed(window, sender);
      break;
    case ID_COMBO:
      if (event == CBN_SELCHANGE) show_chosen(window);
      break;
    case ID_PART_LIST:
      if (event == LBN_SELCHANGE) CALL(select_design_slot, LIST_SELECTED);
      break;
    case ID_DELETE:
      if (event == BN_CLICKED && delete_design(window, &line)) choose_view(window, ID_DELETE, line);
      break;
    case ID_COPY:
      if (event == BN_CLICKED) copy_design(window);
      else tell_tutorial();
      break;
    case ID_EDIT:
      edit_design(window);
      break;
    case ID_DONE:
    case ID_CANCEL:
      if (g_designer_view != VIEW_EDIT) {
        close_designer(window, id);
        return 1;
      }
      end_editing(window, id);
      break;
    case ID_HELP:
      show_help(window);
      return 1;
    default:
      break;
  }
  return 0;
}

/* SLOTDLG: the dialog procedure of the ship designer.
 * Tag: 25:0x01f6 SLOTDLG, FAR PASCAL (window, message, wParam, lParam); AX = 1 when the message is done, or the brush of a control. */
DECOMP(25, 0x01f6, SLOTDLG, FAR_PASCAL)
uint16_t SLOTDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { LINE_HEIGHT = 66 };
  FRAME_ENTER_REGS(DIALOG_FRAME, 2);
  uint16_t answer = 1;
  switch (message) {
    case WM_PAINT:
      paint_designer(window);
      break;
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(CLIENT_AT));
      FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
      break;
    case WM_CTLCOLOR:
      answer = control_color(window, wParam, (uint16_t)lParam);
      break;
    case WM_SETCURSOR:
      answer = set_arrow_cursor(window);
      break;
    case WM_DRAWITEM:
      draw_part_line(lParam);
      break;
    case WM_MEASUREITEM:
      FAR_AT(MEASUREITEMSTRUCT16, lParam)->itemHeight = LINE_HEIGHT;
      break;
    case WM_INITDIALOG:
      init_designer(window);
      break;
    case WM_COMMAND:
      answer = designer_command(window, wParam, (uint16_t)lParam, (uint16_t)(lParam >> 16));
      break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
      answer = CALL16(designer_mouse_down, window, ARG32(lParam), wParam, 0, message == WM_RBUTTONDOWN);
      break;
    default:
      answer = 0;
      break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- The hull with its slots ---------------------------------------------------------------------------------------------------------------------- */

enum { LAYOUT_FRAME = 46, SLOT_QUERY_AT = -46, BOX_AT = -38, HULL_SPACE_DOCK = 33, HULL_DEATH_STAR = 36 };

static int16_t hull_picture_left(void) {
  enum { POPUP_LEFT = 4, FROM_RIGHT = 338 };
  return g_designer_window == 0 ? POPUP_LEFT : (int16_t)(g_designer_width - FROM_RIGHT);
}
static void draw_hull_picture(uint16_t dc) {
  enum { TOP = 6, FRAMED = 1, NO_EMBLEM = -1 };
  CALL(draw_fleet_picture, 0, 0, dc, hull_picture_left(), TOP, FRAMED, shown_design()->picture, 0, 0, NO_EMBLEM, 0);
}
/* The two arrows that change the picture while the design is edited. Otherwise their rectangles are empty. */
static void draw_picture_arrows(uint16_t dc) {
  enum { ARROW_LEFT = 21, ARROW_TOP = 75, ARROW_SIZE = 14, NO_TOP = -5, NO_BOTTOM = -6 };
  RectUA *back = &NEAR_AT(RectUA, DS_BACK_ARROW), *next = &NEAR_AT(RectUA, DS_NEXT_ARROW);
  if (g_designer_view != VIEW_EDIT) {
    back->top = next->top = NO_TOP;
    back->bottom = next->bottom = NO_BOTTOM;
    return;
  }
  int16_t left = (int16_t)(hull_picture_left() + ARROW_LEFT);
  SetRect(ds_far(DS_BACK_ARROW), left, ARROW_TOP, (int16_t)(left + ARROW_SIZE), ARROW_TOP + ARROW_SIZE);
  *next = *back;
  OffsetRect(ds_far(DS_NEXT_ARROW), ARROW_SIZE, 0);
  CALL(draw_button, dc, DS_BACK_ARROW, BUTTON_LEFT | BUTTON_NO_SHAFT, 0, 0);
  CALL(draw_button, dc, DS_NEXT_ARROW, BUTTON_RIGHT | BUTTON_NO_SHAFT, 0, 0);
}

/* The cargo hold of a ship or the dock of a starbase, which is round for two of them. */
static void draw_hold_box(uint16_t dc, const struct HullRecord *hull) {
  enum { ROUND_MARGIN = 12 };
  RectUA *box = &BP_LOCAL(RectUA, BOX_AT);
  *box = NEAR_AT(RectUA, DS_CARGO_BOX);
  if (g_designing_starbases != 0 && (hull->number == HULL_SPACE_DOCK || hull->number == HULL_DEATH_STAR)) {
    uint16_t old_brush = SelectObject(dc, g_brush_pattern_061f);
    uint16_t old_pen = SelectObject(dc, GetStockObject(BLACK_PEN));
    Ellipse(dc, (int16_t)(box->left - ROUND_MARGIN), (int16_t)(box->top - ROUND_MARGIN), (int16_t)(box->right + ROUND_MARGIN),
            (int16_t)(box->bottom + ROUND_MARGIN));
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    return;
  }
  FillRect(dc, ds_far(DS_CARGO_BOX), GetStockObject(BLACK_BRUSH));
  box->top++;
  box->bottom--;
  box->left++;
  box->right--;
  FillRect(dc, bp_far(BOX_AT), g_designing_starbases != 0 ? g_brush_pattern_061f : g_brush_pattern_0616);
}

/* Three lines in the box: what it is, how much fits in, "max". */
static void write_hold(uint16_t dc, const struct HullRecord *hull) {
  enum { CARGO = 728, DOCK = 730, MAX = 731, UNLIMITED = 732, SPACE = 816, ANY_SIZE = 65535, CARGO_CAPACITY = 2 };
  RectUA *box = &BP_LOCAL(RectUA, BOX_AT);
  box->bottom = (int16_t)((int16_t)(box->bottom - box->top) / 2 + box->top);
  if (g_designing_starbases == 0) {
    CALL(draw_text_in_rect, dc, bp_near(BOX_AT), game_text(CARGO), 5);
    uint16_t capacity = CALL16(design_capacity, ARG32(g_design_shown), CARGO_CAPACITY);
    print_int(ds_far(DS_TEXT_BUFFER), g_fmt_ptr_word_maybe, capacity);
    CALL(draw_text_in_rect, dc, DS_CARGO_BOX, DS_TEXT_BUFFER, 0);
  } else {
    if (hull->hold == ANY_SIZE) {
      CALL(draw_text_in_rect, dc, bp_near(BOX_AT), game_text(UNLIMITED), 9);
    } else {
      print_int(ds_far(DS_TEXT_BUFFER), g_fmt_ptr_word_maybe, hull->hold);
      CALL(draw_text_in_rect, dc, bp_near(BOX_AT), DS_TEXT_BUFFER, 0);
    }
    CALL(draw_text_in_rect, dc, DS_CARGO_BOX, game_text(SPACE), 5);
  }
  box->top = box->bottom;
  box->bottom = (int16_t)(NEAR_AT(RectUA, DS_CARGO_BOX).bottom - 1);
  uint16_t last_line = game_text(g_designing_starbases != 0 ? DOCK : MAX);
  CALL(draw_text_in_rect, dc, bp_near(BOX_AT), last_line, g_designing_starbases != 0 ? 4 : 3);
}

/* The picture of the part in a slot, with rounded corners unless it can be taken out. AX = the length of the text below it. */
static uint16_t draw_filled_slot(uint16_t dc, uint16_t memory, const RectUA *place, const struct DesignSlot *part, const struct DesignSlot *room) {
  enum { CORNERS = 4, NEAR_EDGE = 3, FAR_EDGE = 57, CORNER_SIZE = 4, CORNER_X = 22, CORNER_Y = 33 };
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, SLOT_QUERY_AT);
  uint8_t count = part->count;
  query->part = *part;
  CALL(check_item_usable, bp_near(SLOT_QUERY_AT));
  draw_part(dc, place->left, place->top, FAR_AT(struct HullRecord, query->record)->picture);
  if (g_designer_view != VIEW_EDIT) {
    SelectObject(memory, g_bitmap_scanner);
    for (int16_t n = 0; n < CORNERS; n++) {
      int16_t x = n < 2 ? NEAR_EDGE : FAR_EDGE, y = (n & 1) != 0 ? NEAR_EDGE : FAR_EDGE;
      BitBlt(dc, (int16_t)(place->left + x), (int16_t)(place->top + y), CORNER_SIZE, CORNER_SIZE, memory, CORNER_X, CORNER_Y, SRCCOPY);
    }
  }
  if (count == 1 && room->count == 1 && query->part.category == CATEGORY_ORBITAL) {
    NEAR_AT(uint8_t, DS_TEXT_BUFFER) = 0;
    return 0;
  }
  return print_two(game_text(OF_TEXT), count, room->count);
}

/* The picture of what an empty slot takes. AX = the length of the text below it. */
static uint16_t draw_empty_slot(uint16_t dc, uint16_t memory, const RectUA *place, const struct DesignSlot *room) {
  enum { NEEDS = 738, UP_TO = 739 };
  SelectObject(memory, g_bitmap_res_77);
  uint16_t picture = CALL16(empty_slot_picture, room->category);
  BitBlt(dc, place->left, place->top, SLOT_SIZE, SLOT_SIZE, memory, picture_column_x(picture), (int16_t)(picture_row(picture) * SLOT_SIZE), SRCCOPY);
  return print_value((room->category & CATEGORY_ENGINE) != 0 ? NEEDS : UP_TO, room->count);
}

static void draw_slot(uint16_t dc, uint16_t memory, int16_t slot, const struct HullRecord *hull) {
  enum { TEXT_MARGIN = 4, WHITE = 16777215 };
  uint16_t at = slot_place(slot);
  const RectUA *place = &NEAR_AT(RectUA, at);
  FillRect(dc, ds_far(at), g_brush_divider_drag);
  const struct DesignSlot *part = &shown_design()->slots[slot], *room = &hull->slots[slot];
  uint16_t length = part->count != 0 ? draw_filled_slot(dc, memory, place, part, room) : draw_empty_slot(dc, memory, place, room);
  CALL(draw_text_centred, dc, place->left + SLOT_SIZE / 2, place->bottom - g_cell_height_6pt - TEXT_MARGIN, DS_TEXT_BUFFER, length);
  if (slot != (int16_t)g_design_slot_selected) return;
  uint32_t old_color = SetBkColor(dc, WHITE);
  FrameRect(dc, ds_far(at), g_brush_divider_drag);
  CALL(inflate_rect, at, -1, -1);
  FrameRect(dc, ds_far(at), g_brush_divider_drag);
  CALL(inflate_rect, at, 1, 1);
  SetBkColor(dc, old_color);
}

/* "n of m": how many ships of the design are left and how many were built, in the largest font that fits. */
static void draw_built_count(uint16_t dc) {
  enum { WIDTH = 60, HEIGHT = 30, WIDEST = 50, LEFT_OF_BUILT = 734 };
  int16_t x = (int16_t)g_built_count_left, y = (int16_t)g_built_count_top;
  SetRect(bp_far(BOX_AT), x, y, (int16_t)(x + WIDTH), (int16_t)(y + HEIGHT));
  SelectPalette(dc, g_palette, 0);
  RealizePalette(dc);
  CALL(draw_bitmap, dc, x, y, WIDTH, HEIGHT, g_res_handle_437, 0, 0, WIDTH, HEIGHT, ARG32(SRCCOPY));
  const struct ShipDesign *design = shown_design();
  push32(design->total_built);
  uint16_t length = print_long_value(LEFT_OF_BUILT, design->total_remaining);
  drop_words(2);
  SelectObject(dc, g_font_arial_bold_8pt);
  if ((uint16_t)text_width(dc, DS_TEXT_BUFFER, length) > WIDEST) {
    SelectObject(dc, g_font_arial_7pt);
    if ((uint16_t)text_width(dc, DS_TEXT_BUFFER, length) > WIDEST) SelectObject(dc, g_font_arial_6pt);
  }
  CALL(draw_text_in_rect, dc, bp_near(BOX_AT), DS_TEXT_BUFFER, length);
}

/* draw_design_layout: draw the shown design: the picture of its hull, the cargo hold or dock, and the slots with their parts.
 * Tag: 25:0x185e FUN_10c0_185e, FAR CDECL (window, dc or 0, a word it does not read, slot or -1 for all); no result. */
DECOMP(25, 0x185e, draw_design_layout, FAR_CDECL)
void draw_design_layout(uint16_t window, uint16_t dc, uint16_t client, int16_t only_slot)
{
  enum { ALL = -1 };
  (void)client;
  FRAME_ENTER_REGS(LAYOUT_FRAME, 2);
  if (g_designer_view == VIEW_PARTS || g_design_shown == 0) {
    FRAME_LEAVE();
    return;
  }
  const struct HullRecord *hull = hull_record(shown_design()->hull);
  int16_t slots = hull->slot_count;
  bool own_dc = dc == 0;
  if (own_dc) dc = GetDC(window);
  draw_hull_picture(dc);
  uint16_t memory = CreateCompatibleDC(dc);
  uint16_t old_bitmap = SelectObject(memory, g_bitmap_scanner);
  draw_picture_arrows(dc);
  SelectObject(dc, g_font_arial_bold_8pt);
  uint16_t old_mode = (uint16_t)SetBkMode(dc, TRANSPARENT);
  if (hull->hold != 0) {
    draw_hold_box(dc, hull);
    write_hold(dc, hull);
  }
  int16_t first = only_slot == ALL ? 0 : only_slot, end = only_slot == ALL ? slots : (int16_t)(only_slot + 1);
  for (int16_t slot = first; slot < end; slot++) draw_slot(dc, memory, slot, hull);
  if ((g_hwnd_popup_capture_maybe == 0 || INFO_WORD(INFO_ARG_8) == 0) && g_designer_view == VIEW_EXISTING) draw_built_count(dc);
  SetBkMode(dc, (int16_t)old_mode);
  SelectObject(memory, old_bitmap);
  DeleteDC(memory);
  if (own_dc) ReleaseDC(window, dc);
  FRAME_LEAVE();
}

/* ---- The mouse in the hull and in the part list ----------------------------------------------------------------------------------------------------- */

enum {
  MOUSE_FRAME = 102, BUTTON_AT = -100, CLICKED_QUERY_AT = -76, CHANGED_AT = -68, START_AT = -60, START_END_AT = -56, POINT_AT = -30,
  AROUND = 192 /* the size of the bitmap in which the part is moved: three slots */
};

/* The arrows below the picture of the hull: the next or the previous one of its four pictures, as long as the button is held. */
static void change_picture(uint16_t window, uint32_t click) {
  enum { PICTURE_FROM_RIGHT = 336, PICTURE_TOP = 8, REPEAT_AFTER = 80, VARIANT_MASK = 3, NO_EMBLEM = -1 };
  bool back = PtInRect(ds_far(DS_BACK_ARROW), click) != 0;
  int16_t step = back ? -1 : 1;
  uint16_t picture = shown_design()->picture, variant = picture & VARIANT_MASK, first = (uint16_t)(picture - variant);
  int16_t left = (int16_t)(g_designer_width - PICTURE_FROM_RIGHT);
  CALL(init_button, bp_near(BUTTON_AT), window, 0, back ? DS_BACK_ARROW : DS_NEXT_ARROW, (back ? BUTTON_LEFT : BUTTON_RIGHT) | BUTTON_NO_SHAFT, REPEAT_AFTER, 0, 0,
       0);
  while (CALL16(track_button, bp_near(BUTTON_AT)) != 0) {
    variant = (uint16_t)(step + variant) & VARIANT_MASK;
    CALL(draw_fleet_picture, 0, 0, BP_LOCAL(struct PushButton, BUTTON_AT).dc, left, PICTURE_TOP, 0, variant + first, 0, 0, NO_EMBLEM, 0);
  }
  shown_design()->picture = (uint16_t)(variant + first);
}

/* What is dragged, and where from. */
struct Dragged {
  uint32_t part;    /* the four bytes of a DesignSlot */
  uint16_t picture;
  int16_t slot;     /* LIST_SELECTED for a part from the list */
};

/* The part in the slot under the mouse. Answers false when there is none; an empty slot is only selected. */
static bool take_from_slot(uint16_t window, int16_t slots, struct Dragged *dragged) {
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, CLICKED_QUERY_AT);
  GetClientRect(window, bp_far(CHANGED_AT));
  int16_t slot = 0;
  while (slot < slots && PtInRect(ds_far(slot_place(slot)), point_of(&BP_LOCAL(PointUA, POINT_AT))) == 0) slot++;
  if (slot == slots) return false;
  dragged->slot = slot;
  struct DesignSlot part = shown_design()->slots[slot];
  if (part.count == 0) {
    CALL(select_design_slot, slot);
    return false;
  }
  query->part = part;
  memcpy(&dragged->part, &part, sizeof part);
  CALL(check_item_usable, bp_near(CLICKED_QUERY_AT));
  dragged->picture = FAR_AT(struct HullRecord, query->record)->picture;
  BP_LOCAL(RectUA, START_AT) = NEAR_AT(RectUA, slot_place(slot));
  return true;
}

/* The part in the selected line of the part list, whose text starts with letters for the category, the item and the picture. */
static bool take_from_list(uint16_t list, int16_t y, struct Dragged *dragged) {
  enum { LINE = 66, LEFT = 2, NO_LINE = 65535 };
  uint16_t line = (uint16_t)SendMessage(list, LB_GETCURSEL, 0, 0);
  if (line == NO_LINE) return false;
  SendMessage(list, LB_GETTEXT, line, ds_far(DS_TEXT_BUFFER));
  dragged->picture = listed_picture();
  dragged->slot = LIST_SELECTED;
  struct DesignSlot part = listed_part();
  memcpy(&dragged->part, &part, sizeof part);
  int16_t top = (int16_t)(y / LINE * LINE + 1);
  BP_LOCAL(RectUA, START_AT) = (RectUA){LEFT, top, LEFT + SLOT_SIZE, (int16_t)(top + SLOT_SIZE)};
  static const int16_t points[] = {START_AT, START_END_AT, POINT_AT}; /* from the client area of the list to that of the designer */
  for (uint16_t n = 0; n < 3; n++) ClientToScreen(list, bp_far(points[n]));
  for (uint16_t n = 0; n < 3; n++) ScreenToClient(g_designer_window, bp_far(points[n]));
  return true;
}

/* The text why this hull can never take the part, or 0. */
static uint16_t why_not_on_hull(uint32_t dragged) {
  enum { ONLY_MINI_COLONIZER = 264, ONLY_COLONIZER = 265, ONLY_PEACEFUL = 386, MINI_COLONIZER = 14, COLONIZER = 15, ARMED_TRAITS = 960 };
  enum { ENGINE_SETTLERS_DELIGHT = 0, MECHANICAL_ORBITAL_CONSTRUCTION = 1, ELECTRICAL_TRANSPORT_CLOAKING = 0 };
  struct DesignSlot part;
  memcpy(&part, &dragged, sizeof part);
  uint16_t hull = shown_design()->hull;
  if (part.category == CATEGORY_ENGINE && part.item == ENGINE_SETTLERS_DELIGHT && hull != MINI_COLONIZER) return ONLY_MINI_COLONIZER;
  if (part.category == CATEGORY_MECHANICAL && part.item == MECHANICAL_ORBITAL_CONSTRUCTION && hull != COLONIZER) return ONLY_COLONIZER;
  if (part.category == CATEGORY_ELECTRICAL && part.item == ELECTRICAL_TRANSPORT_CLOAKING && (hull_record(hull)->traits & ARMED_TRAITS) != 0) return ONLY_PEACEFUL;
  return 0;
}

static void explain(uint16_t window, uint16_t x, uint16_t y, uint16_t text) {
  enum { TEXT_WIDTH = 180 };
  INFO_WORD(INFO_KIND) = INFO_KIND_TEXT;
  INFO_WORD(INFO_ID) = TEXT_WIDTH;
  INFO_WORD(INFO_ARG_4) = DS_INFO_TEXT;
  CALL(load_string_near, text, DS_INFO_TEXT);
  CALL(show_info_popup, window, x, y);
}

/* A drag in progress. */
struct Drag {
  uint16_t dc, saved_dc, work_dc;
  uint16_t saved, work;       /* bitmaps: what the part hides, and room for a part that moves over its old place */
  PointUA offset, last;       /* how far the part is from its start, and where the mouse was */
};

/* Put the background back where the part was, and draw the part at the new place, far from the old one. */
static void move_far(const struct Drag *drag, uint16_t picture) {
  const RectUA *start = &BP_LOCAL(RectUA, START_AT);
  int16_t x = (int16_t)(drag->offset.x + start->left), y = (int16_t)(drag->offset.y + start->top);
  BitBlt(drag->saved_dc, 0, 0, SLOT_SIZE, SLOT_SIZE, drag->dc, x, y, SRCCOPY);
  draw_part(drag->dc, x, y, picture);
}
static void restore_background(const struct Drag *drag) {
  const RectUA *start = &BP_LOCAL(RectUA, START_AT);
  BitBlt(drag->dc, (int16_t)(drag->offset.x + start->left), (int16_t)(drag->offset.y + start->top), SLOT_SIZE, SLOT_SIZE, drag->saved_dc, 0, 0, SRCCOPY);
}
/* The surroundings of the part with the background put back, in the work bitmap. */
static void copy_surroundings(const struct Drag *drag) {
  const RectUA *start = &BP_LOCAL(RectUA, START_AT);
  BitBlt(drag->work_dc, 0, 0, AROUND, AROUND, drag->dc, (int16_t)(drag->offset.x - SLOT_SIZE + start->left), (int16_t)(drag->offset.y - SLOT_SIZE + start->top),
         SRCCOPY);
  BitBlt(drag->work_dc, SLOT_SIZE, SLOT_SIZE, SLOT_SIZE, SLOT_SIZE, drag->saved_dc, 0, 0, SRCCOPY);
}
/* A small move: draw the part in the work bitmap and copy the changed rectangle to the screen at once, so that nothing flickers. */
static void move_near(const struct Drag *drag, uint16_t picture, int16_t dx, int16_t dy) {
  int16_t from_x = (int16_t)(SLOT_SIZE + dx), from_y = (int16_t)(SLOT_SIZE + dy);
  BitBlt(drag->saved_dc, 0, 0, SLOT_SIZE, SLOT_SIZE, drag->work_dc, from_x, from_y, SRCCOPY);
  draw_part(drag->work_dc, from_x, from_y, picture);
  RectUA *changed = &BP_LOCAL(RectUA, CHANGED_AT);
  *changed = BP_LOCAL(RectUA, START_AT);
  CALL(offset_rect, bp_near(CHANGED_AT), drag->offset.x, drag->offset.y);
  if (dx > 0) changed->left = (int16_t)(changed->left - dx), from_x = SLOT_SIZE;
  else changed->right = (int16_t)(changed->right - dx);
  if (dy > 0) changed->top = (int16_t)(changed->top - dy), from_y = SLOT_SIZE;
  else changed->bottom = (int16_t)(changed->bottom - dy);
  BitBlt(drag->dc, changed->left, changed->top, (int16_t)(changed->right - changed->left), (int16_t)(changed->bottom - changed->top), drag->work_dc, from_x, from_y,
         SRCCOPY);
}

/* What drop_part answers. */
enum { DROP_FITS = -1, DROP_ELSEWHERE = 0, DROP_OUTSIDE = 1, DROP_SAME_SLOT = 2, DROP_NOT_ALLOWED = 3 };

/* Drop the part at the mouse, or only ask what would happen. */
static int16_t drop_at_mouse(const struct Dragged *dragged, bool only_ask) {
  uint32_t mouse = point_of(&BP_LOCAL(PointUA, POINT_AT));
  return CALLS(drop_part, ARG32(mouse), ARG32(dragged->part), dragged->slot, only_ask);
}
static void set_drag_cursor(const struct Dragged *dragged) {
  int16_t result = drop_at_mouse(dragged, true);
  if (result <= DROP_FITS || result == DROP_SAME_SLOT) SetCursor(LoadCursor(0, IDC_ARROW_ID));
  else SetCursor(result == DROP_OUTSIDE && dragged->slot >= 0 ? g_cursor_drop_part : g_cursor_carry_part);
}

/* Move the part with the mouse until the button is released, then drop it. */
static void drag_part(uint16_t window, int16_t start_x, int16_t start_y, const struct Dragged *dragged) {
  const PointUA *mouse = &BP_LOCAL(PointUA, POINT_AT);
  struct Drag drag = {.last = {-1, -1}};
  drag.dc = GetDC(window);
  SelectPalette(drag.dc, g_palette, 0);
  RealizePalette(drag.dc);
  drag.saved_dc = CreateCompatibleDC(drag.dc);
  drag.work_dc = CreateCompatibleDC(drag.dc);
  SelectPalette(drag.work_dc, g_palette, 0);
  RealizePalette(drag.work_dc);
  drag.saved = CreateCompatibleBitmap(drag.dc, SLOT_SIZE, SLOT_SIZE);
  uint16_t old_saved = SelectObject(drag.saved_dc, drag.saved);
  drag.work = CreateCompatibleBitmap(drag.dc, AROUND, AROUND);
  uint16_t old_work = SelectObject(drag.work_dc, drag.work);
  SetCapture(window);
  bool moved = false;
  while (CALL16(left_button_down, bp_near(POINT_AT)) != 0) {
    if (drag.last.x == mouse->x && drag.last.y == mouse->y) continue;
    int16_t dx = (int16_t)(mouse->x - drag.last.x), dy = (int16_t)(mouse->y - drag.last.y);
    bool overlaps = moved && abs16(dx) < SLOT_SIZE && abs16(dy) < SLOT_SIZE;
    if (moved) {
      SelectObject(drag.saved_dc, drag.saved);
      if (overlaps) copy_surroundings(&drag);
      else restore_background(&drag);
    }
    moved = true;
    drag.last = *mouse;
    drag.offset = (PointUA){(int16_t)(mouse->x - start_x), (int16_t)(mouse->y - start_y)};
    SelectObject(drag.saved_dc, drag.saved);
    if (overlaps) move_near(&drag, dragged->picture, dx, dy);
    else move_far(&drag, dragged->picture);
    set_drag_cursor(dragged);
  }
  if (moved) {
    SelectObject(drag.saved_dc, drag.saved);
    restore_background(&drag);
  }
  ReleaseCapture();
  SelectObject(drag.saved_dc, old_saved);
  SelectObject(drag.work_dc, old_work);
  DeleteObject(drag.saved);
  DeleteObject(drag.work);
  DeleteDC(drag.saved_dc);
  DeleteDC(drag.work_dc);
  (void)drop_at_mouse(dragged, false);
  ReleaseDC(window, drag.dc);
}

/* The mouse button went down at a slot or in the part list. */
static uint16_t part_clicked(uint16_t window, uint16_t x, uint16_t y, bool from_list, bool right_button, int16_t slots) {
  struct Dragged dragged;
  if (from_list) {
    if (!take_from_list(window, (int16_t)y, &dragged)) return 0;
    window = g_designer_window;
    x = (uint16_t)BP_LOCAL(PointUA, POINT_AT).x;
    y = (uint16_t)BP_LOCAL(PointUA, POINT_AT).y;
    uint16_t reason = why_not_on_hull(dragged.part);
    if (reason != 0) {
      explain(window, x, y, reason);
      return 1;
    }
  } else if (!take_from_slot(window, slots, &dragged)) {
    return 0;
  }
  CALL(select_design_slot, dragged.slot);
  if (right_button) {
    NEAR_AT(struct PartQuery, DS_INFO + INFO_ID) = BP_LOCAL(struct PartQuery, CLICKED_QUERY_AT);
    INFO_WORD(INFO_KIND) = INFO_KIND_TECH_ITEM;
    CALL(show_info_popup, window, x, y);
    return 1;
  }
  if (g_designer_view != VIEW_EDIT) return 0;
  drag_part(window, (int16_t)x, (int16_t)y, &dragged);
  return 1;
}

/* designer_mouse_down: a mouse button in the designer: change the picture of the hull, explain a part, or drag one.
 * Tag: 25:0x1f4c FUN_10c0_1f4c, FAR CDECL (window: the designer or its part list, x, y, a word it does not read, from_list, right_button); AX = 1 when
 * something was done. */
DECOMP(25, 0x1f4c, designer_mouse_down, FAR_CDECL)
uint16_t designer_mouse_down(uint16_t window, uint16_t x, uint16_t y, uint16_t keys, uint16_t from_list, uint16_t right_button)
{
  (void)keys;
  FRAME_ENTER_REGS(MOUSE_FRAME, 2);
  uint16_t answer = 0;
  if (g_design_shown != 0) {
    BP_LOCAL(PointUA, POINT_AT) = (PointUA){(int16_t)x, (int16_t)y};
    uint32_t click = point_of(&BP_LOCAL(PointUA, POINT_AT));
    int16_t slots = hull_record(shown_design()->hull)->slot_count;
    if (right_button == 0 && g_designer_window != 0 && (PtInRect(ds_far(DS_BACK_ARROW), click) != 0 || PtInRect(ds_far(DS_NEXT_ARROW), click) != 0)) {
      change_picture(window, click);
      answer = 1;
    } else {
      answer = part_clicked(window, x, y, from_list != 0, right_button != 0, slots);
    }
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- The numbers of a part and of a design ---------------------------------------------------------------------------------------------------------- */

enum { KT_TEXT = 749, MASS_TEXT = 623, DS_COUNT_FORMAT = 3216, DS_COUNT_FORMAT_2 = 3223, INDENT = 8, COSTS = 4, RESOURCES_COST = 3, RESOURCES_NAME = 5 };

/* The name of a mineral or of the resources in its colour, and what is left of the colours and fonts for the number behind it. */
static void draw_cost_name(uint16_t dc, int16_t x, int16_t y, uint16_t cost) {
  uint16_t n = cost == RESOURCES_COST ? RESOURCES_NAME : cost;
  use_bold(dc);
  SetTextColor(dc, g_cargo_colors[n]);
  uint32_t name = ds_far(g_cargo_names[n]);
  TextOut(dc, x, y, name, (int16_t)lstrlen(name));
  use_plain(dc);
  SetTextColor(dc, g_color_windowtext);
}
/* The number in the text buffer; minerals are in kT. */
static void draw_cost_amount(uint16_t dc, int16_t right, int16_t y, uint16_t length, uint16_t cost) {
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, g_text_width_8_chars);
  if (cost != RESOURCES_COST) text_at(dc, right, y, KT_TEXT, 2);
}
static void draw_text_buffer(uint16_t dc, const RectUA *area, uint16_t length) {
  TextOut(dc, area->left, area->top, ds_far(DS_TEXT_BUFFER), (int16_t)length);
}
static void next_line(RectUA *area) { area->top = (int16_t)(area->top + g_text_line_height); }

enum { DETAILS_FRAME = 134, WORDS_AT = -134, WORDS_SIZE = 80, COSTS_AT = -54, DETAIL_QUERY_AT = -46, AREA_AT = -38, PEN_X_AT = -20 };

/* The name of a category without its plural. No name of version 2.6i has the brackets that the second half looks for. */
static void make_singular(void) {
  uint8_t *start = LIN(bp_far(WORDS_AT)), *last = start + strlen(LIN(bp_far(WORDS_AT))) - 1;
  if (last[0] == 's') {
    bool is_es = last[-1] == 'e' && last[-2] == 'o';
    last[is_es ? -1 : 0] = 0;
    return;
  }
  /* "...s (...)" */
  while (last > start && *last != '(') last--;
  if (*last == '(' && last > start + 1 && last[-1] == ' ' && last[-2] == 's') {
    uint16_t rest = (uint16_t)(strlen((const void *)last) + 2);
    memmove(last - 2, last - 1, rest);
  }
}

/* An empty slot: how many parts of which categories it takes. */
static void describe_room(uint16_t dc, RectUA *area, struct DesignSlot room) {
  enum { NEEDS = 744, UP_TO = 745, ONE = 746, OR = 747, KINDS = 14, KIND_NAMES_CS_AT = 225, KIND_CATEGORIES_CS_AT = 253 };
  uint16_t length = load_value((room.category & CATEGORY_ENGINE) != 0 ? NEEDS : UP_TO);
  bool many = room.count != 1;
  if (many) print_int(ds_far((uint16_t)(DS_TEXT_BUFFER + length)), DS_COUNT_FORMAT, room.count);
  else CALL(load_string_near, ONE, DS_TEXT_BUFFER + length);
  uint16_t left = room.category;
  while (left != 0) {
    uint16_t kind = 0;
    while (kind < KINDS && (categories_in(KIND_CATEGORIES_CS_AT, kind) & left) != categories_in(KIND_CATEGORIES_CS_AT, kind)) kind++;
    if (kind < KINDS) left &= (uint16_t)~categories_in(KIND_CATEGORIES_CS_AT, kind);
    CALL(load_string_near, categories_in(KIND_NAMES_CS_AT, kind), bp_near(WORDS_AT));
    if (!many) make_singular();
    if ((left & (left - 1)) != 0) strcat(LIN(bp_far(WORDS_AT)), ", ");
    else if (left != 0) strcat(LIN(bp_far(WORDS_AT)), LINN(game_text(OR)));
    strcat(LINN(DS_TEXT_BUFFER), LIN(bp_far(WORDS_AT)));
  }
  BP_LOCAL(int16_ua, PEN_X_AT) = area->left;
  CALL(draw_text_wrapped, dc, bp_near(PEN_X_AT), bp_near(AREA_AT + 2), DS_TEXT_BUFFER, 0, area->left, area->right - area->left, 0, 0, 1);
}

/* What the parts cost and weigh. */
static void describe_part(uint16_t dc, RectUA *area, struct DesignSlot part) {
  enum { ONE = 746, COST_OF = 751, UNIT_ROOM = 64 };
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, DETAIL_QUERY_AT);
  query->part = part;
  CALL(check_item_usable, bp_near(DETAIL_QUERY_AT));
  int16_t kt_width = text_width(dc, game_text(KT_TEXT), 2);
  if (part.count == 1) CALL(load_string_near, ONE, bp_near(WORDS_AT));
  else print_int(bp_far(WORDS_AT), DS_COUNT_FORMAT_2, part.count);
  const struct HullRecord *record = FAR_AT(struct HullRecord, query->record);
  strcat(LIN(bp_far(WORDS_AT)), LIN(query->record + offsetof(struct HullRecord, name)));
  if (part.count != 1) strcat(LIN(bp_far(WORDS_AT)), "s");
  draw_text_buffer(dc, area, print_long_value(COST_OF, bp_far(WORDS_AT)));
  area->left = (int16_t)(area->left + INDENT);
  area->right = (int16_t)(area->right - INDENT);
  CALL(part_cost, g_current_player, bp_near(DETAIL_QUERY_AT), bp_near(COSTS_AT));
  int16_t right = (int16_t)(area->right - kt_width - UNIT_ROOM);
  for (uint16_t cost = 0; cost < COSTS; cost++) {
    next_line(area);
    draw_cost_name(dc, area->left, area->top, cost);
    uint32_t amount = (uint32_t)part.count * BP_LOCAL(uint16_ua, COSTS_AT + cost * 2);
    draw_cost_amount(dc, right, area->top, (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), g_fmt_long, amount), cost);
  }
  if (g_designing_starbases != 0) return;
  area->left = (int16_t)(area->left - INDENT);
  next_line(area);
  use_bold(dc);
  draw_text_buffer(dc, area, print_long_value(MASS_TEXT, (uint32_t)((int16_t)record->mass * part.count)));
}

/* draw_part_details: below the hull, what the selected part costs, or what the selected empty slot takes.
 * Tag: 25:0x2718 FUN_10c0_2718, FAR CDECL (window, dc or 0, a word it does not read); no result. */
DECOMP(25, 0x2718, draw_part_details, FAR_CDECL)
void draw_part_details(uint16_t window, uint16_t dc, uint16_t all)
{
  enum { BOTTOM_MARGIN = 8, LEFT = 8, RIGHT = 264, NO_LINE = -1 };
  (void)all;
  FRAME_ENTER_REGS(DETAILS_FRAME, 2);
  bool own_dc = dc == 0;
  if (own_dc) dc = GetDC(window);
  GetClientRect(g_designer_window, bp_far(AREA_AT));
  RectUA *area = &BP_LOCAL(RectUA, AREA_AT);
  *area = (RectUA){LEFT, (int16_t)g_design_details_top, RIGHT, (int16_t)(area->bottom - BOTTOM_MARGIN)};
  use_bold(dc);
  uint32_t old_color = SetTextColor(dc, 0), old_background = SetBkColor(dc, g_color_btnface);
  FillRect(dc, bp_far(AREA_AT), g_brush_btnface);
  if (g_designing_starbases != 0) next_line(area);
  int16_t selected = (int16_t)g_design_slot_selected;
  if (selected == LIST_SELECTED) {
    int16_t line = (int16_t)SendMessage(control(g_designer_window, ID_PART_LIST), LB_GETCURSEL, 0, 0);
    if (line != NO_LINE) {
      SendMessage(control(g_designer_window, ID_PART_LIST), LB_GETTEXT, (uint16_t)line, ds_far(DS_TEXT_BUFFER));
      describe_part(dc, area, listed_part());
    }
  } else if (selected != NOTHING_SELECTED && g_design_shown != 0) {
    struct DesignSlot part = shown_design()->slots[selected], room = hull_record(shown_design()->hull)->slots[selected];
    if (part.count != 0) describe_part(dc, area, part);
    else describe_room(dc, area, room);
  }
  use_plain(dc);
  SetTextColor(dc, old_color);
  SetBkColor(dc, old_background);
  if (own_dc) ReleaseDC(window, dc);
  FRAME_LEAVE();
}

/* The percentage of the accuracy of torpedoes that is left when one part of a design jams them. */
static int16_t accuracy_left(int16_t query_at) {
  enum { ALL = 100, CATEGORY_SHIELD = 4, CATEGORY_SCANNER = 8, CATEGORY_ARMOR = 128 };
  enum { FIRST_JAMMER = 8, LAST_JAMMER = 11, ELECTRICAL_4 = 4, SCANNER_9 = 9, ARMOR_6 = 6, SHIELD_6 = 6 };
  const struct PartQuery *query = &BP_LOCAL(struct PartQuery, query_at);
  uint8_t item = query->part.item;
  switch (query->part.category) {
    case CATEGORY_ELECTRICAL:
      if (item >= FIRST_JAMMER && item <= LAST_JAMMER) {
        CALL(check_item_usable, bp_near(query_at));
        return (int16_t)(ALL - FAR_AT(struct HullRecord, query->record)->strength_of_part);
      }
      return item == ELECTRICAL_4 ? 90 : ALL;
    case CATEGORY_SCANNER: return item == SCANNER_9 ? 80 : ALL;
    case CATEGORY_ARMOR: return item == ARMOR_6 ? 70 : ALL;
    case CATEGORY_SHIELD: return item == SHIELD_6 ? 95 : ALL;
    default: return ALL;
  }
}

/* design_jam_percent: how well a design makes torpedoes miss. A starbase loses a quarter of it.
 * Tag: 25:0x2d7c FUN_10c0_2d7c, FAR CDECL (design: far pointer); AX = percent, at most 95. */
DECOMP(25, 0x2d7c, design_jam_percent, FAR_CDECL)
int16_t design_jam_percent(uint32_t design_at)
{
  enum { FRAME = 24, JAM_QUERY_AT = -22, ALL = 100, FULL = 10000, LEAST = 100, HALF = 50, MOST = 95, STARBASE_LOSS = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  int32_t left = FULL; /* hundredths of a percent */
  for (uint16_t slot = 0; slot < design->slot_count; slot++) {
    BP_LOCAL(struct PartQuery, JAM_QUERY_AT).part = design->slots[slot];
    int16_t part_leaves = accuracy_left(JAM_QUERY_AT);
    if (part_leaves >= ALL) continue;
    for (uint16_t n = design->slots[slot].count; n > 0; n--) left = left * part_leaves / ALL;
  }
  if (left < LEAST) left = LEAST;
  int16_t percent = (int16_t)(ALL - (left + HALF) / ALL);
  if ((int16_t)design->hull > FIRST_STARBASE) percent = (int16_t)(percent - percent / STARBASE_LOSS);
  if (percent > MOST) percent = MOST;
  FRAME_LEAVE();
  return percent;
}

enum {
  NUMBERS_FRAME = 76, HULL_WORD_AT = -70, DESIGN_COSTS_AT = -50, NUMBERS_AREA_AT = -42, ARMOR_AT = -34, SHIELDS_AT = -30, SHIPS_AT = -20, DAMAGE_AT = -18,
  SECOND_RATING_AT = -16, PERCENT_RATING_AT = -4
};

/* Whether the window of the battle viewer shows the numbers of a token instead of those of a new ship. */
static bool shows_token(void) { return g_hwnd_popup_capture_maybe != 0 && INFO_WORD(INFO_KIND) == INFO_KIND_DESIGN && INFO_WORD(INFO_ARG_A) != 0; }
static const struct BattleToken *shown_token(void) {
  return FAR_REC(struct BattleToken, FP_SEG(g_battle_tokens), (uint16_t)(FP_OFF(g_battle_tokens) + g_selected_token * sizeof(struct BattleToken)));
}

/* A number at the right edge, for `extra` pixels more than eight characters. */
static void draw_number(uint16_t dc, const RectUA *area, uint16_t length, int16_t extra) {
  CALL(draw_text_right, dc, area->right - INDENT, area->top, DS_TEXT_BUFFER, length, g_text_width_8_chars + extra);
}
/* The caption of a number; the area then begins at the next line. */
static void draw_caption(uint16_t dc, RectUA *area, uint16_t text, uint16_t length) {
  text_at(dc, area->left, area->top, text, length);
  next_line(area);
}
static void draw_loaded_caption(uint16_t dc, RectUA *area, uint16_t text) {
  draw_text_buffer(dc, area, load_value(text));
  next_line(area);
}
/* With a large font the short form of a caption is used: the string after the long one. */
static bool has_large_font(void) {
  enum { SMALL = 14 };
  return (int16_t)g_text_line_height > SMALL;
}

/* The armor and the shields of all ships of the token, and its damage. Answers false when no ship is left. */
static bool read_token(void) {
  CALL(stack_after_step, (uint16_t)g_selected_token, bp_near(ARMOR_AT), bp_near(DAMAGE_AT), bp_near(SHIELDS_AT), bp_near(SHIPS_AT));
  uint32_ua *shields = &BP_LOCAL(uint32_ua, SHIELDS_AT); /* so far what they have lost */
  int32_t left = sub32(shown_token()->shields, (int32_t)*shields);
  int16_t ships = BP_LOCAL(int16_ua, SHIPS_AT);
  *shields = (uint32_t)mul32(left < 0 ? 0 : left, ships);
  return ships != 0;
}

static uint16_t write_title(RectUA *area) {
  enum { HULL = 752, COST_OF_ONE = 753, COST = 817, DS_NOTHING = 3260 };
  if (g_hwnd_popup_capture_maybe != 0 && g_designing_starbases != 0) {
    next_line(area);
    return load_value(COST);
  }
  CALL(load_string_near, HULL, bp_near(HULL_WORD_AT));
  push32(g_designer_view == VIEW_HULLS ? bp_far(HULL_WORD_AT) : ds_far(DS_NOTHING));
  uint16_t length = print_long_value(COST_OF_ONE, name_of(g_design_shown));
  drop_words(2);
  return length;
}

/* Starbases cost half, and a fifth less for the races that are good at them. */
static void read_design_costs(void) {
  enum { IMPROVED_STARBASES = 3, FIFTH = 5 };
  uint16_ua *costs = &BP_LOCAL(uint16_ua, DESIGN_COSTS_AT);
  CALL(design_cost_words_maybe, g_current_player, ARG32(g_design_shown), bp_near(DESIGN_COSTS_AT));
  if (g_designing_starbases == 0) return;
  bool cheaper = CALL16(race_has_trait, DS_PLAYERS + g_current_player * sizeof(struct Player), IMPROVED_STARBASES) != 0 || is_alternate_reality(g_current_player);
  for (uint16_t n = 0; n < COSTS; n++) {
    if (cheaper) costs[n] = (uint16_t)(costs[n] - costs[n] / FIFTH);
    costs[n] = (uint16_t)(costs[n] - (costs[n] >> 1));
  }
}

static void draw_design_costs(uint16_t dc, RectUA *area, int16_t names_width, int16_t kt_width) {
  draw_text_buffer(dc, area, write_title(area));
  area->left = (int16_t)(area->left + INDENT);
  area->right = (int16_t)(area->right - INDENT);
  read_design_costs();
  int16_t right = (int16_t)(names_width - kt_width + area->left + g_text_width_8_chars);
  for (uint16_t cost = 0; cost < COSTS; cost++) {
    next_line(area);
    draw_cost_name(dc, area->left, area->top, cost);
    uint16_t length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, BP_LOCAL(uint16_ua, DESIGN_COSTS_AT + cost * 2));
    draw_cost_amount(dc, right, area->top, length, cost);
  }
  area->left = (int16_t)(area->left - INDENT);
  next_line(area);
  use_bold(dc);
  if (g_designing_starbases != 0) return;
  draw_text_buffer(dc, area, print_long_value(MASS_TEXT, shows_token() ? shown_token()->mass : shown_design()->mass));
}

/* Fuel, armor, shields and the rating, in the second column. */
static void draw_design_strength(uint16_t dc, RectUA *area) {
  enum { NONE_LEFT = 536, FUEL = 754, ARMOR = 755, SHIELDS = 756, RATING = 757, ARMOR_FORMAT = 823, FUEL_CAPACITY = 1, WIDER = 10, DS_FUEL_FORMAT = 3261, DS_SHIELDS_FORMAT = 3266 };
  if (g_designing_starbases == 0 && !shows_token()) {
    uint16_t fuel = CALL16(design_capacity, ARG32(g_design_shown), FUEL_CAPACITY);
    draw_number(dc, area, (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), DS_FUEL_FORMAT, fuel), 0);
    draw_caption(dc, area, FUEL, 9);
  }
  draw_number(dc, area, print_long_value(ARMOR_FORMAT, BP_LOCAL(uint32_ua, ARMOR_AT)), WIDER);
  draw_caption(dc, area, ARMOR, 6);
  if (g_designer_view == VIEW_HULLS) {
    next_line(area);
    return;
  }
  uint32_t shields = BP_LOCAL(uint32_ua, SHIELDS_AT);
  uint16_t format = shields != 0 ? DS_SHIELDS_FORMAT : game_text(NONE_LEFT);
  draw_number(dc, area, (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), format, shields), WIDER);
  draw_caption(dc, area, SHIELDS, 8);
  uint32_t rating = CALL(ship_design_rating_maybe, ARG32(g_design_shown));
  shown_design()->rating = rating;
  if (rating == 0) return;
  draw_number(dc, area, (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), g_fmt_long, rating), 0);
  draw_caption(dc, area, RATING, 7);
}

/* The ranges of the scanners of a ship; nothing without a scanner. */
static void draw_scanner(uint16_t dc, RectUA *area) {
  enum { LONG_CAPTION = 1182, TWO_NUMBERS = 1184, THREE_NUMBERS = 1185, ANYONE = -1, ALL = 100, WIDER = 40 };
  int16_t range = CALLS(design_ratings_maybe, ARG32(g_design_shown), g_designer_view == VIEW_ENEMY ? ANYONE : g_current_player, bp_near(SECOND_RATING_AT),
                        bp_near(PERCENT_RATING_AT), 0);
  if (range <= 0) return;
  uint16_t second = BP_LOCAL(uint16_ua, SECOND_RATING_AT), percent = BP_LOCAL(uint16_ua, PERCENT_RATING_AT), length;
  if ((int16_t)percent >= ALL) {
    length = print_two(game_text(TWO_NUMBERS), (uint16_t)range, second);
  } else {
    push16(percent);
    length = print_two(game_text(THREE_NUMBERS), (uint16_t)range, second);
    drop_words(1);
  }
  draw_number(dc, area, length, WIDER);
  draw_loaded_caption(dc, area, has_large_font() ? LONG_CAPTION + 1 : LONG_CAPTION);
}

/* How many people live in a starbase of a race with alternate reality. */
static void draw_population(uint16_t dc, RectUA *area) {
  enum { LONG_CAPTION = 1256, DS_PEOPLE_IN_HULL = 2196, HUNDREDS = 100, WIDER = 16 };
  if (!is_alternate_reality(g_current_player)) return;
  uint32_t people = NEAR_AT(uint32_ua, (uint16_t)(DS_PEOPLE_IN_HULL + (shown_design()->hull - FIRST_STARBASE) * sizeof(uint32_t))) * HUNDREDS;
  draw_number(dc, area, CALL16(format_with_commas, DS_TEXT_BUFFER, ARG32(people)), WIDER);
  draw_loaded_caption(dc, area, has_large_font() ? LONG_CAPTION + 1 : LONG_CAPTION);
}

/* What only a high display has room for: cloak and jammers, initiative and moves in a battle, scanners. */
static void draw_design_abilities(uint16_t dc, RectUA *area) {
  enum { CLOAK_AND_JAM = 898, CLOAK_CAPTION = 1181, INITIATIVE_AND_MOVES = 1186, INITIATIVE_CAPTION = 1179, ANYONE = -1, DS_MOVES = 3230, MOVES_SIZE = 3 };
  uint16_t cloak = CALL16(design_cloak_percent, ARG32(g_design_shown), g_designer_view == VIEW_ENEMY ? ANYONE : g_current_player, 0);
  uint16_t jam = CALL16(design_jam_percent, ARG32(g_design_shown));
  draw_number(dc, area, print_two(game_text(CLOAK_AND_JAM), cloak, jam), 0);
  draw_loaded_caption(dc, area, CLOAK_CAPTION);
  uint16_t initiative = CALL16(design_initiative, ARG32(g_design_shown), 0), moves = 0; /* 0 is "--", then come the speeds */
  if (g_designing_starbases == 0 && shown_design()->slots[0].count != 0) moves = (uint16_t)(CALL16(battle_speed, 0, 0, 0, 0, 0, 0, ARG32(g_design_shown)) + 1);
  push32(ds_far((uint16_t)(DS_MOVES + moves * MOVES_SIZE)));
  uint16_t length = print_value(INITIATIVE_AND_MOVES, initiative);
  drop_words(2);
  draw_number(dc, area, length, 0);
  draw_loaded_caption(dc, area, has_large_font() ? INITIATIVE_CAPTION + 1 : INITIATIVE_CAPTION);
  if (g_designing_starbases == 0) draw_scanner(dc, area);
  else draw_population(dc, area);
}

/* The ships of the shown design in the fleet, or the starbase of the planet, that the small window is about, and their damage. */
static void read_damage(void) {
  enum { DAMAGE_MASK = 65408, ALL_SHIPS = 100, NUMBER_OF_SHIP = 31 };
  uint16_t ships, damage;
  bool from_tables = INFO_WORD(INFO_ARG_C) != 0;
  if (g_designing_starbases == 0) {
    uint16_t slot = design_number(shown_design()) & NUMBER_OF_SHIP;
    const struct Fleet *fleet = from_tables ? FAR_AT(struct Fleet, fleet_table_entry(g_selected_fleet)) : &NEAR_AT(struct Fleet, DS_CURRENT_FLEET);
    ships = fleet->ship_count[slot];
    damage = fleet->damage[slot];
  } else {
    const struct Planet *planet = from_tables ? FAR_AT(struct Planet, CALL(planet_by_id, g_selected_planet)) : cursor_planet();
    ships = 1;
    damage = (uint16_t)(planet->starbase_low << 3) & DAMAGE_MASK;
    if (damage != 0) damage |= ALL_SHIPS;
  }
  BP_LOCAL(uint16_ua, SHIPS_AT) = ships;
  BP_LOCAL(uint16_ua, DAMAGE_AT) = damage;
}

/* The damage in red: "ships@percent", or only the percentage of a starbase. */
static void draw_damage(uint16_t dc, RectUA *area) {
  enum { DAMAGE_CAPTION = 758, SHIPS_AND_PERCENT = 1167, DARK_RED = 127, PER_PERCENT = 5, ALL = 100, WIDER = 15 };
  if (g_hwnd_popup_capture_maybe == 0 || INFO_WORD(INFO_KIND) != INFO_KIND_DESIGN || INFO_WORD(INFO_ARG_6) == 0) return;
  if (!shows_token()) read_damage();
  uint16_t damage = BP_LOCAL(uint16_ua, DAMAGE_AT);
  if (damage == 0) return;
  SetTextColor(dc, DARK_RED);
  uint16_t percent = (uint16_t)(damage / PER_PERCENT >> FLEET_DAMAGE_SHIFT);
  if (percent == 0) percent = 1;
  int16_t hurt = (int16_t)(BP_LOCAL(int16_ua, SHIPS_AT) * (damage & FLEET_DAMAGE_PCT_MASK) / ALL);
  if (hurt <= 0) hurt = 1;
  uint16_t length;
  if (g_designing_starbases != 0) {
    length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_percent, percent);
  } else {
    push16(percent);
    length = print_long_value(SHIPS_AND_PERCENT, (uint32_t)(int32_t)hurt);
    drop_words(1);
  }
  draw_number(dc, area, length, WIDER);
  draw_caption(dc, area, DAMAGE_CAPTION, 7);
}

/* Where the numbers go in the designer: below the hull. */
static void clear_numbers(uint16_t window, uint16_t dc, RectUA *area) {
  enum { BOTTOM_MARGIN = 32, RIGHT_MARGIN = 4, WIDTH = 320 };
  GetClientRect(window, bp_far(NUMBERS_AREA_AT));
  area->bottom = (int16_t)(area->bottom - BOTTOM_MARGIN);
  area->right = (int16_t)(area->right - RIGHT_MARGIN);
  area->left = (int16_t)(area->right - WIDTH);
  area->top = (int16_t)(g_design_details_top + (g_designing_starbases != 0 ? g_text_line_height : 0));
  FillRect(dc, bp_far(NUMBERS_AREA_AT), g_brush_btnface);
}

static void draw_numbers(uint16_t dc, RectUA *area) {
  enum { WIDEST_NAME = 2, NAME_GAP = 6, COLUMN_GAP = 24, COST_LINES = 4, HIGH_DISPLAY = 192 };
  use_plain(dc);
  int16_t kt_width = text_width(dc, game_text(KT_TEXT), 2);
  use_bold(dc);
  uint16_t name = g_cargo_names[WIDEST_NAME];
  int16_t names_width = (int16_t)(text_width(dc, name, (uint16_t)strlen(LINN(name))) + NAME_GAP);
  uint32_t old_color = SetTextColor(dc, 0), old_background = SetBkColor(dc, g_color_btnface);
  bool any_ships = true;
  if (shows_token()) {
    any_ships = read_token();
  } else {
    BP_LOCAL(uint32_ua, ARMOR_AT) = shown_design()->strength;
    BP_LOCAL(uint32_ua, SHIELDS_AT) = CALL(design_shield_strength_maybe, ARG32(g_design_shown), g_current_player);
  }
  if (any_ships) {
    draw_design_costs(dc, area, names_width, kt_width);
    area->top = (int16_t)(area->top - COST_LINES * g_text_line_height);
    area->left = (int16_t)(area->left + names_width + g_text_width_8_chars + COLUMN_GAP);
    draw_design_strength(dc, area);
    if ((g_ui_flags_b_maybe & HIGH_DISPLAY) != 0 && g_designer_view != VIEW_HULLS) draw_design_abilities(dc, area);
    draw_damage(dc, area);
  }
  use_plain(dc);
  SetTextColor(dc, old_color);
  SetBkColor(dc, old_background);
}

/* draw_design_numbers: what the shown design costs and what it can do; also in the small windows about a design, with the damage of its ships there.
 * Tag: 25:0x2ed6 FUN_10c0_2ed6, FAR CDECL (window, dc or 0, a word it does not read, place: near pointer to a rectangle, or 0 = below the hull); no result. */
DECOMP(25, 0x2ed6, draw_design_numbers, FAR_CDECL)
void draw_design_numbers(uint16_t window, uint16_t dc, uint16_t parts, uint16_t place)
{
  (void)parts;
  FRAME_ENTER_REGS(NUMBERS_FRAME, 2);
  if (g_designer_view != VIEW_PARTS) {
    bool own_dc = dc == 0;
    if (own_dc) dc = GetDC(window);
    RectUA *area = &BP_LOCAL(RectUA, NUMBERS_AREA_AT);
    if (place == 0) clear_numbers(window, dc, area);
    else *area = NEAR_AT(RectUA, place);
    if (g_design_shown != 0) draw_numbers(dc, area);
    if (own_dc) ReleaseDC(window, dc);
  }
  FRAME_LEAVE();
}

/* ---- Selecting and dropping parts ------------------------------------------------------------------------------------------------------------------- */

/* select_design_slot: another slot, the part list or nothing is selected: draw the frames of the slots and the text about the part.
 * Tag: 25:0x39c0 FUN_10c0_39c0, FAR CDECL (slot, LIST_SELECTED or NOTHING_SELECTED); no result. */
DECOMP(25, 0x39c0, select_design_slot, FAR_CDECL)
void select_design_slot(int16_t slot)
{
  enum { FRAME = 8, RECT_AT = -8, ALL = -1 };
  FRAME_ENTER_REGS(FRAME, 1);
  int16_t before = (int16_t)g_design_slot_selected;
  if (before != slot) {
    g_design_slot_selected = (uint16_t)slot;
    GetClientRect(g_designer_window, bp_far(RECT_AT));
    if (before >= 0) CALL(draw_design_layout, g_designer_window, 0, bp_near(RECT_AT), before);
    if (slot >= 0) CALL(draw_design_layout, g_designer_window, 0, bp_near(RECT_AT), slot);
  }
  if (before != slot || slot == LIST_SELECTED) CALL(draw_part_details, g_designer_window, 0, ALL);
  FRAME_LEAVE();
}

enum { DROP_FRAME = 28, DESIGNER_AT = -18, WHOLE_STACK = 100 /* more than any slot takes */ };

/* How many parts are dropped: one, four with Shift, all with Ctrl. */
static uint8_t dropped_count(uint8_t count, bool from_list) {
  enum { SOME = 4, PRESSED = 65534 };
  if ((GetAsyncKeyState(VK_CONTROL) & PRESSED) != 0) return from_list ? WHOLE_STACK : count;
  if ((GetAsyncKeyState(VK_SHIFT) & PRESSED) != 0) return from_list || count > SOME ? SOME : count;
  return from_list ? count : 1;
}
static void repaint_details(void) {
  BP_LOCAL(RectUA, DESIGNER_AT).top = (int16_t)g_design_details_top;
  InvalidateRect(g_designer_window, bp_far(DESIGNER_AT), 1);
}

/* Parts were dropped outside the hull: they leave their slot. */
static void take_out(int16_t from, uint8_t count) {
  enum { ALL = -1 };
  struct DesignSlot *slot = &shown_design()->slots[from];
  if ((slot->category & CATEGORY_ENGINE) != 0) count = WHOLE_STACK;
  slot->count = (uint8_t)(slot->count > count ? slot->count - count : 0);
  CALL(recompute_design_stats, ARG32(g_design_shown));
  GetClientRect(g_designer_window, bp_far(DESIGNER_AT));
  CALL(draw_design_layout, g_designer_window, 0, bp_near(DESIGNER_AT), from);
  repaint_details();
  CALL(draw_part_details, g_designer_window, 0, ALL);
  CALL(draw_design_numbers, g_designer_window, 0, ALL, 0);
  tell_tutorial();
}

/* Put parts into a slot, as many as fit, and take them out of the slot they came from. */
static void put_into(int16_t slot, int16_t from, struct DesignSlot part, uint8_t most) {
  struct ShipDesign *design = shown_design();
  uint8_t before = design->slots[slot].count;
  uint16_t sum = (uint16_t)(before + part.count);
  part.count = (uint8_t)(sum < most ? sum : most);
  if (from >= 0) design->slots[from].count = (uint8_t)(design->slots[from].count - part.count + before);
  design->slots[slot] = part;
  CALL(recompute_design_stats, ARG32(g_design_shown));
  CALL(select_design_slot, slot);
  GetClientRect(g_designer_window, bp_far(DESIGNER_AT));
  repaint_details();
  tell_tutorial();
}

/* A slot takes parts while there is room, when it is empty and made for them or has the same ones. */
static bool takes_part(const struct DesignSlot *slot, const struct DesignSlot *room, const struct DesignSlot *part) {
  if (room->count <= slot->count) return false;
  if (slot->count == 0) return (room->category & part->category) != 0;
  return slot->category == part->category && slot->item == part->item;
}

static int16_t drop_into_slot(int16_t slot, int16_t from, struct DesignSlot part, bool only_ask) {
  const struct DesignSlot *room = &hull_record(shown_design()->hull)->slots[slot];
  if ((room->category & CATEGORY_ENGINE) != 0) part.count = WHOLE_STACK;
  if (slot == from) return DROP_SAME_SLOT;
  if (!takes_part(&shown_design()->slots[slot], room, &part)) {
    if (!only_ask) MessageBeep(0);
    return DROP_NOT_ALLOWED;
  }
  if (!only_ask) put_into(slot, from, part, room->count);
  return DROP_FITS;
}

/* drop_part: a dragged part is dropped at the mouse, or, with only_ask, what would happen then.
 * Tag: 25:0x3a32 FUN_10c0_3a32, FAR CDECL (mouse: a point, part: a DesignSlot, from: its slot or -1 for the part list, only_ask); AX = a DROP_ value.
 * Engines always go all together. */
DECOMP(25, 0x3a32, drop_part, FAR_CDECL)
int16_t drop_part(uint32_t mouse, uint32_t dragged, int16_t from, uint16_t only_ask)
{
  FRAME_ENTER_REGS(DROP_FRAME, 2);
  struct DesignSlot part;
  memcpy(&part, &dragged, sizeof part);
  GetClientRect(g_designer_window, bp_far(DESIGNER_AT));
  part.count = dropped_count(part.count, from < 0);
  int16_t slots = hull_record(shown_design()->hull)->slot_count, slot = 0;
  while (slot < slots && PtInRect(ds_far(slot_place(slot)), mouse) == 0) slot++;
  int16_t answer;
  if (slot < slots) {
    answer = drop_into_slot(slot, from, part, only_ask != 0);
  } else if (BP_LOCAL(RectUA, DESIGNER_AT).right >> 1 <= (int16_t)mouse) {
    answer = DROP_ELSEWHERE;
  } else {
    if (only_ask == 0 && from >= 0) take_out(from, part.count);
    answer = DROP_OUTSIDE;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- The lists -------------------------------------------------------------------------------------------------------------------------------------- */

/* draw_part_list_item: draw a line of the part list: the picture and the name.
 * Tag: 25:0x3d1a FUN_10c0_3d1a, FAR CDECL (item: far pointer to a DRAWITEMSTRUCT, inset of the focus); no result. */
DECOMP(25, 0x3d1a, draw_part_list_item, FAR_CDECL)
void draw_part_list_item(uint32_t item_at, int16_t inset)
{
  enum { FRAME = 22, LINE_AT = -18, MARGIN_X = -2, MARGIN_Y = -1, NAME_LEFT = 66, WHITE = 16777215 };
  FRAME_ENTER_REGS(FRAME, 2);
  const DRAWITEMSTRUCT16 *item = FAR_AT(DRAWITEMSTRUCT16, item_at);
  uint32_t item_rect = item_at + offsetof(DRAWITEMSTRUCT16, rcItem);
  bool focus = (item->itemState & ODS_FOCUS) != 0;
  uint16_t dc = item->hDC;
  CopyRect(bp_far(LINE_AT), item_rect);
  FillRect(dc, item_rect, GetStockObject(focus ? BLACK_BRUSH : WHITE_BRUSH));
  InflateRect(bp_far(LINE_AT), MARGIN_X, MARGIN_Y);
  SendMessage(item->hwndItem, LB_GETTEXT, item->itemID, ds_far(DS_TEXT_BUFFER));
  SelectPalette(dc, g_palette, 0);
  RealizePalette(dc);
  const RectUA *line = &BP_LOCAL(RectUA, LINE_AT);
  draw_part(dc, line->left, line->top, listed_picture());
  uint32_t color = g_color_window;
  if (!focus) color = color == 0 ? WHITE : 0;
  uint32_t old_color = SetTextColor(dc, color);
  int16_t old_mode = (int16_t)SetBkMode(dc, TRANSPARENT);
  enum { DS_NAME = DS_TEXT_BUFFER + LISTED_NAME };
  TextOut(dc, (int16_t)(line->left + NAME_LEFT), (int16_t)(line->top + SLOT_SIZE / 2 - ((int16_t)g_text_line_height >> 1)), ds_far(DS_NAME),
          (int16_t)strlen(LINN(DS_NAME)));
  SetTextColor(dc, old_color);
  SetBkMode(dc, old_mode);
  CALL(draw_item_focus, ARG32(item_at), inset + 2);
  FRAME_LEAVE();
}

static int16_t designs_per_player(void) { return g_designing_starbases != 0 ? STARBASE_DESIGNS_PER_PLAYER : SHIP_DESIGNS_PER_PLAYER; }
/* The designs of a player, ships or starbases, as a far pointer; 0 = nothing is known of them. */
static uint32_t designs_of(uint16_t player) {
  return NEAR_AT(uint32_ua, (uint16_t)((g_designing_starbases != 0 ? DS_SB_DESIGNS : DS_SHIP_DESIGNS) + player * sizeof(FARPTR)));
}
static uint32_t design_at_number(uint32_t designs, int16_t n) {
  return MK_FP(FP_SEG(designs), (uint16_t)(FP_OFF(designs) + n * (int16_t)sizeof(struct ShipDesign)));
}
static bool is_design_used(uint32_t design) { return (FAR_AT(struct ShipDesign, design)->flags & DESIGN_FLAG_FREE) == 0; }

/* The far pointer to the design in use that has `*before` others before it, or 0; `*before` is what is still to be skipped. */
static uint32_t used_design(uint32_t designs, int16_t *before) {
  for (int16_t n = 0; n < designs_per_player(); n++) {
    uint32_t design = design_at_number(designs, n);
    if (is_design_used(design) && (*before)-- == 0) return design;
  }
  return 0;
}

/* nth_own_design: the design in line `line` of the existing ships or starbases.
 * Tag: 25:0x3ec6 FUN_10c0_3ec6, FAR CDECL (line); DX:AX = far pointer to the ShipDesign, or 0. */
DECOMP(25, 0x3ec6, nth_own_design, FAR_CDECL)
uint32_t nth_own_design(int16_t line)
{
  return used_design(own_design_address(0), &line);
}

/* nth_foreign_design: the design in line `line` of those the other players are known to have.
 * Tag: 25:0x3f58 FUN_10c0_3f58, FAR CDECL (line); DX:AX = far pointer to the ShipDesign, or 0. */
DECOMP(25, 0x3f58, nth_foreign_design, FAR_CDECL)
uint32_t nth_foreign_design(int16_t line)
{
  uint32_t design = 0;
  for (int16_t player = 0; design == 0 && player < (int16_t)g_player_count; player++) {
    uint32_t designs = designs_of((uint16_t)player);
    if (designs != 0 && player != (int16_t)g_current_player) design = used_design(designs, &line);
  }
  return design;
}

enum { COMBO_FRAME = 38, COMBO_AT = -36, COMBO_QUERY_AT = -28, COMBO_BEGUN_AT = -20 };

static void add_line(uint16_t combo, uint32_t text) { SendMessage(combo, CB_ADDSTRING, 0, text); }

/* The player's designs. The first one is going to be selected, so the buttons are set for it. */
static void add_own_designs(uint16_t combo) {
  bool first = true;
  for (int16_t n = 0; n < designs_per_player(); n++) {
    uint32_t design = own_design_address((uint16_t)n);
    if (!is_design_used(design)) continue;
    if (first) {
      CALL(count_queued_ships, g_designing_starbases != 0 ? n + FIRST_STARBASE_DESIGN : n, bp_near(COMBO_BEGUN_AT));
      enable_control(ID_EDIT, FAR_AT(struct ShipDesign, design)->total_remaining == 0 && BP_LOCAL(uint16_ua, COMBO_BEGUN_AT) == 0);
      enable_control(ID_DELETE, true);
      first = false;
    }
    add_line(combo, name_of(design));
  }
}
static void add_hulls(uint16_t combo) {
  int16_t count = g_designing_starbases != 0 ? STARBASE_HULLS : SHIP_HULLS;
  for (int16_t n = 0; n < count; n++)
    if (may_build_hull(COMBO_QUERY_AT, (uint8_t)n)) add_line(combo, BP_LOCAL(struct PartQuery, COMBO_QUERY_AT).record + offsetof(struct HullRecord, name));
}
/* The designs of the others, after the name of their owner. */
static void add_foreign_designs(uint16_t combo) {
  enum { DS_NAME_FORMAT = 3272 };
  for (int16_t player = 0; player < (int16_t)g_player_count; player++) {
    uint32_t designs = designs_of((uint16_t)player);
    if (player == (int16_t)g_current_player || designs == 0) continue;
    for (int16_t n = 0; n < designs_per_player(); n++) {
      uint32_t design = design_at_number(designs, n);
      if (!is_design_used(design)) continue;
      CALL(format_player_name, player, 1, 0, 0, 0, 0);
      print_long(ds_far((uint16_t)(DS_TEXT_BUFFER + strlen(LINN(DS_TEXT_BUFFER)))), DS_NAME_FORMAT, name_of(design));
      add_line(combo, ds_far(DS_TEXT_BUFFER));
    }
  }
}
/* The names of what listed_categories shows. */
static void add_categories(uint16_t combo) {
  enum { STARBASE_NAMES_CS_AT = 141, STARBASE_LINES = 8, SHIP_NAMES_CS_AT = 173, SHIP_LINES = 13 };
  bool starbases = g_designing_starbases != 0;
  for (uint16_t line = 0; line < (starbases ? STARBASE_LINES : SHIP_LINES); line++)
    add_line(combo, ds_far(game_text(categories_in(starbases ? STARBASE_NAMES_CS_AT : SHIP_NAMES_CS_AT, line))));
}
/* The open list has room for all lines, up to 32. */
static void size_combo(uint16_t combo) {
  enum { MOST_LINES = 32, FRAME_HEIGHT = 8 };
  int16_t lines = (int16_t)SendMessage(combo, CB_GETCOUNT, 0, 0);
  if (lines > MOST_LINES) lines = MOST_LINES;
  GetWindowRect(combo, bp_far(COMBO_AT));
  const RectUA *now = &BP_LOCAL(RectUA, COMBO_AT);
  int16_t line_height = (int16_t)(has_large_font() ? g_text_line_height : g_text_line_height - 1);
  int16_t height = (int16_t)((lines + 1) * line_height + has_large_font() + FRAME_HEIGHT);
  SetWindowPos(combo, 0, 0, 0, (int16_t)(now->right - now->left), height, SWP_NOMOVE | SWP_NOZORDER);
}

/* fill_design_combo: fill the combo box above the hull with what the view shows: designs, hulls or categories of parts; the first line is selected.
 * Tag: 25:0x4054 FUN_10c0_4054, FAR CDECL (combo box, view); no result. It also enables the buttons that make sense then. */
DECOMP(25, 0x4054, fill_design_combo, FAR_CDECL)
void fill_design_combo(uint16_t combo, uint16_t view)
{
  FRAME_ENTER_REGS(COMBO_FRAME, 2);
  SendMessage(combo, CB_RESETCONTENT, 0, 0);
  if (view != VIEW_EXISTING) {
    enable_control(ID_DELETE, false);
    enable_control(ID_EDIT, false);
  }
  enable_control(ID_COPY, view <= VIEW_ENEMY && free_design() < designs_per_player());
  switch (view) {
    case VIEW_HULLS: add_hulls(combo); break;
    case VIEW_ENEMY: add_foreign_designs(combo); break;
    case VIEW_PARTS:
    case VIEW_EDIT: add_categories(combo); break;
    default: add_own_designs(combo); break;
  }
  size_combo(combo);
  SendMessage(combo, CB_SETCURSEL, 0, 0);
  FRAME_LEAVE();
}

/* fill_part_list: fill the list with the parts of some categories that the player can build.
 * Tag: 25:0x4420 FUN_10c0_4420, FAR CDECL (list box, categories: bit mask); no result.
 * A starbase cannot have the electrical parts 15 and 16. */
DECOMP(25, 0x4420, fill_part_list, FAR_CDECL)
void fill_part_list(uint16_t list, uint16_t categories)
{
  enum { FRAME = 212, LINE_AT = -212, PART_QUERY_AT = -12, CATEGORIES = 16, NO_SUCH_PART = 0, USABLE = 1, ELECTRICAL_15 = 15, ELECTRICAL_16 = 16 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, PART_QUERY_AT);
  uint8_t *line = &BP_LOCAL(uint8_t, LINE_AT);
  SendMessage(list, LB_RESETCONTENT, 0, 0);
  for (uint16_t n = 0; n < CATEGORIES; n++) {
    uint16_t category = (uint16_t)(1u << n);
    if ((categories & category) == 0) continue;
    line[LISTED_CATEGORY] = (uint8_t)(FIRST_LETTER + n);
    query->part.category = category;
    for (uint8_t item = 0;; item++) {
      query->part.item = item;
      uint16_t usable = CALL16(check_item_usable, bp_near(PART_QUERY_AT));
      if (usable == NO_SUCH_PART) break;
      if (usable != USABLE) continue;
      if (g_designing_starbases != 0 && category == CATEGORY_ELECTRICAL && (item == ELECTRICAL_15 || item == ELECTRICAL_16)) continue;
      int16_t picture = (int16_t)FAR_AT(struct HullRecord, query->record)->picture;
      line[LISTED_ITEM] = (uint8_t)(FIRST_LETTER + item);
      line[LISTED_PICTURE] = (uint8_t)(FIRST_LETTER + picture % LETTERS);
      line[LISTED_PICTURE + 1] = (uint8_t)(FIRST_LETTER + picture / LETTERS);
      strcpy(LIN(bp_far(LINE_AT + LISTED_NAME)), LIN(query->record + offsetof(struct HullRecord, name)));
      SendMessage(list, LB_ADDSTRING, 0, bp_far(LINE_AT));
    }
  }
  FRAME_LEAVE();
}

/* ---- Places and pictures of the slots --------------------------------------------------------------------------------------------------------------- */

/* A corner in the layout of a hull: a byte with x in the low half and y in the high half, in steps of half a slot. */
static PointUA layout_corner(uint8_t packed, PointUA origin) {
  enum { X_MASK = 15, Y_SHIFT = 4, STEP = SLOT_SIZE / 2 };
  return (PointUA){(int16_t)((packed & X_MASK) * STEP + origin.x), (int16_t)((packed >> Y_SHIFT) * STEP + origin.y)};
}

/* place_design_slots: compute where the slots, the cargo hold and the number of ships of the shown design are, in the designer or in a small window.
 * Tag: 25:0x450c FUN_10c0_450c, FAR CDECL (); no result. */
DECOMP(25, 0x450c, place_design_slots, FAR_CDECL)
void place_design_slots(void)
{
  enum { FRAME = 14, POPUP_MARGIN = 12, FROM_RIGHT = 330, TOP = 32, COUNT_LEFT = 258, COUNT_TOP = 273 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_design_shown != 0) {
    const struct HullRecord *hull = hull_record(shown_design()->hull);
    PointUA origin = {(int16_t)(g_designer_width - FROM_RIGHT), TOP};
    if (g_designer_window == 0) origin = (PointUA){POPUP_MARGIN, (int16_t)(g_text_line_height + POPUP_MARGIN)};
    for (int16_t slot = 0; slot < hull->slot_count; slot++) {
      PointUA corner = layout_corner(hull->slot_places[slot], origin);
      NEAR_AT(RectUA, slot_place(slot)) = (RectUA){corner.x, corner.y, (int16_t)(corner.x + SLOT_SIZE), (int16_t)(corner.y + SLOT_SIZE)};
    }
    if (hull->hold != 0) {
      PointUA start = layout_corner(hull->hold_start, origin), end = layout_corner(hull->hold_end, origin);
      NEAR_AT(RectUA, DS_CARGO_BOX) = (RectUA){start.x, start.y, end.x, end.y};
    }
    g_built_count_left = (uint16_t)(origin.x + COUNT_LEFT);
    g_built_count_top = (uint16_t)(origin.y + COUNT_TOP);
  }
  FRAME_LEAVE();
}

/* empty_slot_picture: the number of the picture of an empty slot that takes these categories.
 * Tag: 25:0x460e FUN_10c0_460e, FAR CDECL (categories: bit mask); AX = the number, 0 also for a mask that no hull has. */
DECOMP(25, 0x460e, empty_slot_picture, FAR_CDECL)
uint16_t empty_slot_picture(uint16_t categories)
{
  enum { PICTURES = 21 };
  for (uint16_t n = 0; n < PICTURES; n++)
    if (g_slot_categories[n] == categories) return n;
  return 0;
}

/* The small window about the selected part of the list. */
static void explain_listed_part(uint16_t list, uint16_t x, uint16_t y) {
  enum { NO_LINE = 65535 };
  uint16_t line = (uint16_t)SendMessage(list, LB_GETCURSEL, 0, 0);
  if (line == NO_LINE) return;
  SendMessage(list, LB_GETTEXT, line, ds_far(DS_TEXT_BUFFER));
  struct DesignSlot part = listed_part();
  struct PartQuery *query = &NEAR_AT(struct PartQuery, DS_INFO + INFO_ID);
  query->part.category = part.category;
  query->part.item = part.item;
  CALL(check_item_usable, DS_INFO + INFO_ID);
  INFO_WORD(INFO_KIND) = INFO_KIND_TECH_ITEM;
  CALL(show_info_popup, list, x, y);
}

/* FAKELISTPROC: the window procedure of the part list: its pictures can be dragged, and explained with the right button.
 * Tag: 25:0x4632 FAKELISTPROC, FAR PASCAL (window, message, wParam, lParam); DX:AX = 1 when the cursor is set, else what the list box answers. */
DECOMP(25, 0x4632, FAKELISTPROC, FAR_PASCAL)
uint32_t FAKELISTPROC(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 4, POINT = -4 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t x = (uint16_t)lParam, y = (uint16_t)(lParam >> 16);
  bool right_button = message == WM_RBUTTONDOWN;
  uint32_t answer = 0;
  bool done = false;
  if (message == WM_SETCURSOR) {
    GetCursorPos(bp_far(POINT));
    ScreenToClient(window, bp_far(POINT));
    if (BP_LOCAL(PointUA, POINT).x < SLOT_SIZE) {
      SetCursor(g_cursor_hot_spot);
      answer = 1;
      done = true;
    }
  } else if ((right_button || (message == WM_LBUTTONDOWN && g_designer_view == VIEW_EDIT)) && x < SLOT_SIZE) {
    CallWindowProc(g_part_list_procedure, window, WM_LBUTTONDOWN, wParam, lParam); /* selects the line */
    CallWindowProc(g_part_list_procedure, window, WM_LBUTTONUP, wParam, lParam);
    if (right_button) explain_listed_part(window, x, y);
    else CALL(designer_mouse_down, window, x, y, wParam, 1, 0);
    done = true;
  }
  if (!done) answer = CallWindowProc(g_part_list_procedure, window, message, wParam, lParam);
  FRAME_LEAVE();
  return answer;
}

/* ---- Names and production queues -------------------------------------------------------------------------------------------------------------------- */

/* number_design_copy: change the name of a copied design: " (2)" is added, or the digit at the end goes up; 0 follows 9.
 * Tag: 25:0x4768 FUN_10c0_4768, FAR CDECL (name: far pointer); no result. */
DECOMP(25, 0x4768, number_design_copy, FAR_CDECL)
void number_design_copy(uint32_t name)
{
  enum { FRAME = 6, LONGEST = 27, WIDTH = 160 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t length = (uint16_t)strlen(LIN(name));
  if (length <= LONGEST) {
    uint8_t *end = FAR_AT(uint8_t, name) + length;
    if (end[-1] == ')' && end[-2] >= '0' && end[-2] <= '9' && end[-3] == '(') end[-2] = (uint8_t)(end[-2] == '9' ? '0' : end[-2] + 1);
    else strcat(LIN(name), " (2)");
  }
  CALL(cut_text_to_width, ARG32(name), WIDTH);
  FRAME_LEAVE();
}

enum { QUEUE_FRAME = 10 };

static bool is_packet(uint32_t entry) {
  uint16_t item = prod_entry_item(entry);
  return prod_entry_class(entry) == PROD_CLASS_PLANET && item >= PROD_PACKET_IRONIUM && item <= PROD_PACKET_MIXED;
}
static bool is_ship(uint32_t entry) { return prod_entry_class(entry) == PROD_CLASS_STARBASE && prod_entry_item(entry) < STARBASE_DESIGN_BASE; }
/* Nothing of a starbase in the queue is done any more (the first seven bits of the number are cleared). */
static uint32_t started_anew(uint32_t entry) {
  enum { DONE_BITS = 133169152 };
  return prod_entry_class(entry) == PROD_CLASS_STARBASE ? entry & ~(uint32_t)DONE_BITS : entry;
}

/* Take the ships or the packets out of the production queue of a planet, and show the queue again when the planet is selected. */
static void drop_queued(uint32_t planet_at, bool ships) {
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if (planet->queue == 0) return;
  struct ProdQueueHdr *queue = FAR_AT(struct ProdQueueHdr, planet->queue);
  if (queue->count == 0) return;
  uint16_t kept = 0;
  for (uint16_t n = 0; n < queue->count; n++) {
    uint32_t entry = PROD_QUEUE_ENTRY(planet->queue, n);
    if (ships ? is_ship(entry) : is_packet(entry)) continue;
    if (ships) PROD_QUEUE_ENTRY(planet->queue, n) = entry = started_anew(entry);
    PROD_QUEUE_ENTRY(planet->queue, kept) = entry;
    kept++;
  }
  if (kept == 0) {
    CALL(typed_array_free, ARG32(planet->queue));
    planet->queue = 0;
  } else {
    queue->count = (uint8_t)kept;
  }
  if (g_selection_kind_maybe != KIND_PLANET || cursor_planet()->id != planet->id) return;
  CALL(planet_record_io, planet->id, DS_CURSOR_PLANET);
  CALL(fill_production_list, g_production_list_box, ARG32(g_list_data_ptr_maybe), 0, 0);
}

/* drop_queued_packets: a planet lost its mass driver: no packets are built any more.
 * Tag: 25:0x47ea FUN_10c0_47ea, FAR CDECL (planet: far pointer); no result. */
DECOMP(25, 0x47ea, drop_queued_packets, FAR_CDECL)
void drop_queued_packets(uint32_t planet)
{
  FRAME_ENTER_REGS(QUEUE_FRAME, 2);
  drop_queued(planet, false);
  FRAME_LEAVE();
}

/* drop_queued_ships: a planet lost its dock: no ships are built any more, and starbases are begun anew.
 * Tag: 25:0x4900 FUN_10c0_4900, FAR CDECL (planet: far pointer); no result. */
DECOMP(25, 0x4900, drop_queued_ships, FAR_CDECL)
void drop_queued_ships(uint32_t planet)
{
  FRAME_ENTER_REGS(QUEUE_FRAME, 2);
  drop_queued(planet, true);
  FRAME_LEAVE();
}
