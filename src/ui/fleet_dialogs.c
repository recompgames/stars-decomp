/* Decompiled code segment 16, part of it: zip orders, rename, merge. The rest of the segment: game/fleet_abilities.c.
 * Oracle: the original machine code, diffed by tests/scenarios/game/test_fleet_abilities.c. */
#include <string.h>
#include "runtime/fp80.h"
#include "src/pane.h"

/* ---- Dialogs ---- */

enum { PLACE_SAVE = 0, PLACE_RESTORE = 1 };

static uint16_t erase_background(uint16_t window, uint16_t dc, int16_t rect_at)
{
  GetClientRect(window, bp_far(rect_at));
  FillRect(dc, bp_far(rect_at), g_brush_btnface);
  return 1;
}
/* WM_CTLCOLOR for the controls that have the colour of the dialog. */
static uint16_t use_dialog_color(uint16_t dc)
{
  SetBkColor(dc, g_color_btnface);
  return g_brush_btnface;
}
static uint16_t show_help(uint16_t window, uint16_t topic)
{
  WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, topic);
  return 1;
}
static void tell_tutorial(void)
{
  if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) CALL(next_tutorial_step);
}

/* The dialog of the zip orders. */
enum {
  FIRST_SET_BUTTON = 1073, LAST_SET_BUTTON = 1076, IMPORT_BUTTON = 2070, CLEAR_BUTTON = 2071, RENAME_BUTTON = 1051, HIDDEN_BUTTON = 1047,
  DS_ZIP_DIALOG_PLACE = 6314, UNUSED_SET_TEXT = 1197, CUSTOM_SET_TEXT = 1198
};

static uint16_t zip_set_at(uint16_t n) { return (uint16_t)(DS_ZIP_ORDER_SETS + n * sizeof(struct ZipOrderSet)); }
static struct ZipOrderSet *zip_set(uint16_t n) { return &NEAR_AT(struct ZipOrderSet, zip_set_at(n)); }

/* A text for a button: every & twice, because a single one would underline the next letter. */
static void copy_button_text(uint16_t to, const uint8_t *text)
{
  uint8_t *out = LINN(to);
  for (; *text != 0; text++) {
    *out++ = *text;
    if (*text == '&') *out++ = '&';
  }
  *out = 0;
}

/* zip_enable_preset_buttons: the buttons Clear and Rename of the zip order dialog only work for a set that is in use.
 * Tag: 16:0x0606 FUN_1078_0606, FAR CDECL (window, set); AX = the result of the last EnableWindow. */
DECOMP(16, 0x0606, zip_enable_preset_buttons, FAR_CDECL)
uint16_t zip_enable_preset_buttons(uint16_t window, uint16_t set)
{
  FRAME_ENTER_REGS(0, 2);
  uint16_t enable = zip_set(set)->in_use;
  EnableWindow(GetDlgItem(window, CLEAR_BUTTON), enable);
  uint16_t result = EnableWindow(GetDlgItem(window, RENAME_BUTTON), enable);
  FRAME_LEAVE();
  return result;
}

/* In the frame of ZIPORDERDLG; the client rectangle also takes the place of the last radio button. */
enum { ZIP_PAINT_AT = -60, ZIP_CLIENT_AT = -28, ZIP_CORNER_AT = -24 /* its right, bottom */, ZIP_BOX_AT = -20 };

/* The orders of the set in the order of the cargo kinds, at the right of their names. */
static void draw_orders(uint16_t dc, int16_t y, const uint16_t *orders)
{
  enum { KINDS = 5, WIDEST_NAME = CARGO_GERMANIUM, NAME_LENGTH = 9, MARGIN = 8, GAP = 6, FIRST_ORDER_TEXT = 109, DOTS = 3, DS_KT_FORMAT = 6320 };
  uint16_t right = (uint16_t)(text_width(dc, g_cargo_names[WIDEST_NAME], NAME_LENGTH) + MARGIN);
  for (uint16_t kind = 0; kind < KINDS; kind++) {
    SetTextColor(dc, g_cargo_colors[kind]);
    CALL(draw_text_right, dc, right, (uint16_t)y, g_cargo_names[kind], 0, 0);
    SetTextColor(dc, 0);
    uint16_t order = orders[kind];
    uint16_t length = load_value((uint16_t)(FIRST_ORDER_TEXT + (order >> ORDER_TYPE_SHIFT)));
    /* "Load Exactly...": the amount takes the place of the dots */
    if (NEAR_AT(uint8_t, DS_TEXT_BUFFER + length - 1) == '.') print_int(ds_far((uint16_t)(DS_TEXT_BUFFER + length - DOTS)), DS_KT_FORMAT, order & ORDER_AMOUNT_MASK);
    TextOut(dc, (int16_t)(right + GAP), y, ds_far(DS_TEXT_BUFFER), (int16_t)strlen(LINN(DS_TEXT_BUFFER)));
    y = (int16_t)(y + g_text_line_height);
  }
}

static void paint_zip_orders(uint16_t window)
{
  enum { SUNKEN = 0xffff, TITLE_TEXT = 1200, EMPTY_TEXT = 1207, TITLE_INDENT = 8, BELOW_BOX = 8, EMPTY_LEFT = 12 };
  uint16_t dc = BeginPaint(window, bp_far(ZIP_PAINT_AT));
  GetClientRect(window, bp_far(ZIP_CLIENT_AT));
  GetWindowRect(GetDlgItem(window, FIRST_SET_BUTTON), bp_far(ZIP_BOX_AT));
  ScreenToClient(window, bp_far(ZIP_BOX_AT));
  GetWindowRect(GetDlgItem(window, LAST_SET_BUTTON), bp_far(ZIP_CLIENT_AT));
  ScreenToClient(window, bp_far(ZIP_CORNER_AT));
  RectUA *box = &BP_LOCAL(RectUA, ZIP_BOX_AT);
  box->right = BP_LOCAL(RectUA, ZIP_CLIENT_AT).right;
  box->bottom = BP_LOCAL(RectUA, ZIP_CLIENT_AT).bottom;
  int16_t line = (int16_t)g_text_line_height, half_line = line >> 1;
  CALL(inflate_rect, bp_near(ZIP_BOX_AT), (uint16_t)line, (uint16_t)half_line);
  CALL(draw_edge, dc, bp_near(ZIP_BOX_AT), SUNKEN);
  use_bold(dc);
  SetBkColor(dc, g_color_btnface);
  int16_t length = (int16_t)load_value(TITLE_TEXT);
  TextOut(dc, (int16_t)(box->left + TITLE_INDENT), (int16_t)(box->top - half_line), ds_far(DS_TEXT_BUFFER), length);
  int16_t y = (int16_t)(box->bottom + BELOW_BOX);
  if (zip_set(g_dialog_choice)->in_use != 0) {
    draw_orders(dc, y, zip_set(g_dialog_choice)->orders);
  } else {
    length = (int16_t)load_value(EMPTY_TEXT);
    TextOut(dc, EMPTY_LEFT, y, ds_far(DS_TEXT_BUFFER), length);
  }
  EndPaint(window, bp_far(ZIP_PAINT_AT));
}

static void open_zip_orders(uint16_t window)
{
  enum { TITLE_TEXT = 555 };
  SetWindowText(window, ds_far(game_text(TITLE_TEXT)));
  ShowWindow(GetDlgItem(window, HIDDEN_BUTTON), SW_HIDE);
  g_hwnd_zip_order_dialog = window;
  CheckRadioButton(window, FIRST_SET_BUTTON, LAST_SET_BUTTON, FIRST_SET_BUTTON);
  CALL(zip_enable_preset_buttons, window, 0);
  g_dialog_choice = 0;
  for (uint16_t n = 0; n < ZIP_ORDER_SETS; n++) {
    if (zip_set(n)->in_use != 0) copy_button_text(DS_TEXT_BUFFER, zip_set(n)->name);
    else print_value(UNUSED_SET_TEXT, (uint16_t)(n + 1));
    SetWindowText(GetDlgItem(window, (int16_t)(FIRST_SET_BUTTON + n)), ds_far(DS_TEXT_BUFFER));
  }
  CALL(window_place, window, DS_ZIP_DIALOG_PLACE, PLACE_RESTORE);
}

/* Asks for a name for the set that is shown; Import also takes the orders of the selected waypoint over. */
static void name_zip_set(uint16_t window, bool import)
{
  enum { NAME_DIALOG = 2019, DS_BUTTON_TEXT = DS_TEXT_BUFFER + 64 };
  if (zip_set(g_dialog_choice)->in_use != 0) strcpy(LINN(DS_TEXT_BUFFER), (const void *)zip_set(g_dialog_choice)->name);
  else print_value(CUSTOM_SET_TEXT, g_dialog_choice);
  uint32_t procedure = MakeProcInstance((uint32_t)FN_RENAMEZIPDLG, g_app_instance);
  if (DialogBox(g_app_instance, NAME_DIALOG, g_main_window, procedure) != 0) {
    if (NEAR_AT(uint8_t, DS_TEXT_BUFFER) == 0) print_value(CUSTOM_SET_TEXT, g_dialog_choice);
    strcpy((void *)zip_set(g_dialog_choice)->name, LINN(DS_TEXT_BUFFER));
    copy_button_text(DS_BUTTON_TEXT, LINN(DS_TEXT_BUFFER));
    SetWindowText(GetDlgItem(window, (int16_t)(FIRST_SET_BUTTON + g_dialog_choice)), ds_far(DS_BUTTON_TEXT));
    if (import) {
      uint32_t waypoints = MK_FP(g_waypoint_table_segment, g_waypoint_table);
      zip_set(g_dialog_choice)->in_use = 1;
      memcpy(zip_set(g_dialog_choice)->orders, FLEET_WAYPOINT(waypoints, g_selected_waypoint_index)->cargo_orders, sizeof zip_set(0)->orders);
      InvalidateRect(window, 0, 1);
    }
    CALL(zip_enable_preset_buttons, window, g_dialog_choice);
  }
  FreeProcInstance(procedure);
  SetFocus(window);
}

static uint16_t zip_orders_command(uint16_t window, uint16_t button, bool clicked)
{
  enum { HELP_TOPIC = 1098 };
  if (clicked && button >= FIRST_SET_BUTTON && button <= LAST_SET_BUTTON) {
    g_dialog_choice = (uint16_t)(button - FIRST_SET_BUTTON);
    CALL(zip_enable_preset_buttons, window, g_dialog_choice);
    InvalidateRect(window, 0, 1);
    return 0;
  }
  switch (button) {
    case IDOK:
    case IDCANCEL:
      g_hwnd_zip_order_dialog = 0;
      CALL(window_place, window, DS_ZIP_DIALOG_PLACE, PLACE_SAVE);
      EndDialog(window, button == IDOK);
      tell_tutorial();
      return 1;
    case IMPORT_BUTTON:
    case RENAME_BUTTON:
      name_zip_set(window, button == IMPORT_BUTTON);
      g_program_flags_e |= FLAG_E_ZIP_ORDERS_CHANGED;
      return 0;
    case CLEAR_BUTTON:
      zip_set(g_dialog_choice)->in_use = 0;
      print_value(UNUSED_SET_TEXT, (uint16_t)(g_dialog_choice + 1));
      SetWindowText(GetDlgItem(window, (int16_t)(FIRST_SET_BUTTON + g_dialog_choice)), ds_far(DS_TEXT_BUFFER));
      InvalidateRect(window, 0, 1);
      g_program_flags_e |= FLAG_E_ZIP_ORDERS_CHANGED;
      return 0;
    case ID_HELP: return show_help(window, HELP_TOPIC);
    default: return 0;
  }
}

/* ZIPORDERDLG: the dialog for the four ready-made sets of transport orders: import one from the selected waypoint, rename it, clear it.
 * Tag: 16:0x0000, FAR PASCAL (window, message, wParam, lParam); AX = 1 for the messages it handles, or a brush. */
DECOMP(16, 0x0000, ZIPORDERDLG, FAR_PASCAL)
uint16_t ZIPORDERDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 62 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t result = 0;
  switch (message) {
    case WM_PAINT:
      paint_zip_orders(window);
      result = 1;
      break;
    case WM_ERASEBKGND:
      result = erase_background(window, wParam, ZIP_CLIENT_AT);
      break;
    case WM_CTLCOLOR:
      for (int16_t button = FIRST_SET_BUTTON; button <= LAST_SET_BUTTON; button++) {
        if (GetDlgItem(window, button) != FP_OFF(lParam)) continue;
        result = use_dialog_color(wParam);
        break;
      }
      break;
    case WM_INITDIALOG:
      open_zip_orders(window);
      tell_tutorial();
      result = 1;
      break;
    case WM_COMMAND:
      result = zip_orders_command(window, wParam, FP_SEG(lParam) == BN_CLICKED);
      break;
    default: break;
  }
  FRAME_LEAVE();
  return result;
}

/* The two dialogs that ask for a name. It goes in and out through the game's text buffer. */
enum { NAME_EDIT = 268, DS_NAME_DIALOG_PLACE = 2216 };

static uint16_t open_name_dialog(uint16_t window, uint16_t title, uint16_t longest)
{
  enum { INDENT = 70, ONLY_MOVE = SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE };
  SetWindowText(window, ds_far(game_text(title)));
  SetWindowPos(window, 0, (int16_t)(g_dialog_offset_x + INDENT), (int16_t)(g_dialog_offset_y + INDENT), 0, 0, ONLY_MOVE);
  SendDlgItemMessage(window, NAME_EDIT, EM_LIMITTEXT, longest, 0);
  SetWindowText(GetDlgItem(window, NAME_EDIT), ds_far(DS_TEXT_BUFFER));
  CALL(window_place, window, DS_NAME_DIALOG_PLACE, PLACE_RESTORE);
  return 1;
}
static uint16_t close_name_dialog(uint16_t window, uint16_t button)
{
  CALL(window_place, window, DS_NAME_DIALOG_PLACE, PLACE_SAVE);
  EndDialog(window, button == IDOK);
  return 1;
}

/* RENAMEZIPDLG: asks for the name of a set of zip orders or, when that dialog is not open, of a production template.
 * Tag: 16:0x063e, FAR PASCAL (window, message, wParam, lParam); AX = 1 for the messages it handles, or a brush. */
DECOMP(16, 0x063e, RENAMEZIPDLG, FAR_PASCAL)
uint16_t RENAMEZIPDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 8, CLIENT_AT = -8, ZIP_TITLE = 1201, TEMPLATE_TITLE = 1202, LONGEST = 12, ZIP_TOPIC = 3103, TEMPLATE_TOPIC = 1106 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t result = 0;
  bool template = g_hwnd_zip_order_dialog == 0;
  if (message == WM_ERASEBKGND) {
    result = erase_background(window, wParam, CLIENT_AT);
  } else if (message == WM_CTLCOLOR && FP_SEG(lParam) == CTLCOLOR_STATIC) {
    result = use_dialog_color(wParam);
  } else if (message == WM_INITDIALOG) {
    result = open_name_dialog(window, template ? TEMPLATE_TITLE : ZIP_TITLE, LONGEST);
  } else if (message == WM_COMMAND && (wParam == IDOK || wParam == IDCANCEL)) {
    if (wParam == IDOK) GetDlgItemText(window, NAME_EDIT, ds_far(DS_TEXT_BUFFER), LONGEST + 2);
    result = close_name_dialog(window, wParam);
  } else if (message == WM_COMMAND && wParam == ID_HELP) {
    result = show_help(window, template ? TEMPLATE_TOPIC : ZIP_TOPIC);
  }
  FRAME_LEAVE();
  return result;
}

/* RENAMEDLG: asks for the name of a fleet, which may be 160 pixels wide; what is typed beyond that is cut off at once.
 * Tag: 16:0x0794, FAR PASCAL (window, message, wParam, lParam); AX = 1 for the messages it handles, or a brush. */
DECOMP(16, 0x0794, RENAMEDLG, FAR_PASCAL)
uint16_t RENAMEDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 12, CLIENT_AT = -12, TITLE = 716, LONGEST = 31, WIDEST = 160, BUFFER_SIZE = 250, HELP_TOPIC = 1095 };
  FRAME_ENTER_REGS(FRAME, 1);
  uint16_t result = 0;
  if (message == WM_ERASEBKGND) {
    result = erase_background(window, wParam, CLIENT_AT);
  } else if (message == WM_CTLCOLOR && FP_SEG(lParam) == CTLCOLOR_STATIC) {
    result = use_dialog_color(wParam);
  } else if (message == WM_INITDIALOG) {
    result = open_name_dialog(window, TITLE, LONGEST);
  } else if (message == WM_COMMAND && (wParam == IDOK || wParam == IDCANCEL)) {
    if (wParam == IDOK) {
      GetDlgItemText(window, NAME_EDIT, ds_far(DS_TEXT_BUFFER), LONGEST + 1);
      CALL(cut_text_to_width, ARG32(ds_far(DS_TEXT_BUFFER)), WIDEST);
    }
    result = close_name_dialog(window, wParam);
  } else if (message == WM_COMMAND && wParam == NAME_EDIT && FP_SEG(lParam) == EN_UPDATE && g_rename_edit_reentry_guard == 0) {
    uint16_t edit = FP_OFF(lParam);
    g_rename_edit_reentry_guard = 1;
    GetWindowText(edit, ds_far(DS_TEXT_BUFFER), BUFFER_SIZE);
    uint32_t selection = SendMessage(edit, EM_GETSEL, 0, 0);
    if (CALL16(cut_text_to_width, ARG32(ds_far(DS_TEXT_BUFFER)), WIDEST) == 0) {
      SetWindowText(edit, ds_far(DS_TEXT_BUFFER));
      SendMessage(edit, EM_SETSEL, 0, selection);
    }
    g_rename_edit_reentry_guard = 0;
  } else if (message == WM_COMMAND && wParam == ID_HELP) {
    result = show_help(window, HELP_TOPIC);
  }
  FRAME_LEAVE();
  return result;
}

/* The dialog that merges fleets. */
enum { MERGE_LIST = 81, SELECT_ALL_BUTTON = 2040, SELECT_NONE_BUTTON = 2041, DS_MERGE_DIALOG_PLACE = 6326, MERGE_NAME_AT = -94 };
static uint16_ua *merge_fleet(int16_t line) { return &NEAR_AT(uint16_ua, (uint16_t)(g_merge_fleet_indices + 2 * line)); }

/* A line for each fleet; one with more orders gets a star. With two fleets both are selected, else only the current one. */
static void fill_merge_list(uint16_t window)
{
  enum { DS_STAR = 6330 };
  for (int16_t line = 0; line < (int16_t)g_merge_fleet_count; line++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_table_entry(*merge_fleet(line)));
    uint16_t name = CALL16(fleet_description, fleet->id);
    strcpy(LIN(bp_far(MERGE_NAME_AT)), LINN(name));
    if ((int16_t)fleet->waypoint_count > 1) strcat(LIN(bp_far(MERGE_NAME_AT)), LINN((uint16_t)DS_STAR));
    SendMessage(GetDlgItem(window, MERGE_LIST), LB_ADDSTRING, 0, bp_far(MERGE_NAME_AT));
    SendMessage(GetDlgItem(window, MERGE_LIST), LB_SETSEL, g_merge_fleet_count == 2 || fleet->id == g_current_fleet_id, (uint32_t)line);
  }
}

static uint16_t merge_command(uint16_t window, uint16_t button)
{
  enum { NOT_MERGED = 0xffff, HELP_TOPIC = 1107 };
  switch (button) {
    case IDOK:
    case IDCANCEL:
      for (int16_t line = 0; line < (int16_t)g_merge_fleet_count; line++) {
        if (SendMessage(GetDlgItem(window, MERGE_LIST), LB_GETSEL, (uint16_t)line, 0) == 0) *merge_fleet(line) = NOT_MERGED;
      }
      if (button == IDOK && (g_program_flags_b & FLAG_B_TUTORIAL) != 0 && CALL16(tutorial_allows_merge) == 0) return 1;
      CALL(window_place, window, DS_MERGE_DIALOG_PLACE, PLACE_SAVE);
      EndDialog(window, button == IDOK);
      return 1;
    case ID_HELP: return show_help(window, HELP_TOPIC);
    case SELECT_ALL_BUTTON:
    case SELECT_NONE_BUTTON:
      for (int16_t line = 0; line < (int16_t)g_merge_fleet_count; line++) {
        SendMessage(GetDlgItem(window, MERGE_LIST), LB_SETSEL, button == SELECT_ALL_BUTTON, (uint32_t)line);
      }
      return 1;
    default: return 0;
  }
}

/* MERGEFLEETSDLG: the dialog that picks the fleets to merge out of those listed at g_merge_fleet_indices; the others get 0xffff there.
 * Tag: 16:0x21bc, FAR PASCAL (window, message, wParam, lParam); AX = 1 for the messages it handles, or a brush. */
DECOMP(16, 0x21bc, MERGEFLEETSDLG, FAR_PASCAL)
uint16_t MERGEFLEETSDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 96, CLIENT_AT = -14 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t result = 0;
  if (message == WM_ERASEBKGND) {
    result = erase_background(window, wParam, CLIENT_AT);
  } else if (message == WM_CTLCOLOR) {
    if (GetDlgItem(window, MERGE_LIST) != FP_OFF(lParam)) result = use_dialog_color(wParam);
  } else if (message == WM_INITDIALOG) {
    CALL(window_place, window, DS_MERGE_DIALOG_PLACE, PLACE_RESTORE);
    fill_merge_list(window);
    tell_tutorial();
    result = 1;
  } else if (message == WM_COMMAND) {
    result = merge_command(window, wParam);
  }
  FRAME_LEAVE();
  return result;
}
