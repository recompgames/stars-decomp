/* Decompiled code segment 16 (NE segment 16, selector 0x0080): the dialogs for zip orders, names and merging fleets, stargate jumps, waypoints that
 * follow a fleet, and what the parts of a fleet add up to (mining, mine laying, beams, cloaking).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg16.c.
 * Near calls inside the segment are PUSH CS; CALL near, i.e. far calls with a 4-byte return address. */
#include <string.h>

#include "runtime/fp80.h"
#include "src/pane.h"

/* ---- Dialogs ---- */

enum { HELP_BUTTON = 118, HELP_ONE_TOPIC = 1, PLACE_SAVE = 0, PLACE_RESTORE = 1, TUTORIAL = 8 /* of g_ui_flags_b_maybe */ };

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
  WinHelp(window, ds_far(g_help_file_name), HELP_ONE_TOPIC, topic);
  return 1;
}
static void tell_tutorial(void)
{
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0) CALL(next_tutorial_step);
}

/* The dialog of the zip orders. */
enum {
  FIRST_SET_BUTTON = 1073, LAST_SET_BUTTON = 1076, IMPORT_BUTTON = 2070, CLEAR_BUTTON = 2071, RENAME_BUTTON = 1051, HIDDEN_BUTTON = 1047,
  DS_ZIP_DIALOG_PLACE = 6314, UNUSED_SET_TEXT = 1197, CUSTOM_SET_TEXT = 1198,
  ZIP_ORDERS_CHANGED = 16 /* of g_ui_flags_e_maybe */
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
  g_hwnd_zip_order_dialog_maybe = window;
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
      uint32_t waypoints = MK_FP(g_waypoint_table_segment_maybe, g_waypoint_table);
      zip_set(g_dialog_choice)->in_use = 1;
      memcpy(zip_set(g_dialog_choice)->orders, FLEET_WAYPOINT(waypoints, g_selected_waypoint_index_maybe)->cargo_orders, sizeof zip_set(0)->orders);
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
      g_hwnd_zip_order_dialog_maybe = 0;
      CALL(window_place, window, DS_ZIP_DIALOG_PLACE, PLACE_SAVE);
      EndDialog(window, button == IDOK);
      tell_tutorial();
      return 1;
    case IMPORT_BUTTON:
    case RENAME_BUTTON:
      name_zip_set(window, button == IMPORT_BUTTON);
      g_ui_flags_e_maybe |= ZIP_ORDERS_CHANGED;
      return 0;
    case CLEAR_BUTTON:
      zip_set(g_dialog_choice)->in_use = 0;
      print_value(UNUSED_SET_TEXT, (uint16_t)(g_dialog_choice + 1));
      SetWindowText(GetDlgItem(window, (int16_t)(FIRST_SET_BUTTON + g_dialog_choice)), ds_far(DS_TEXT_BUFFER));
      InvalidateRect(window, 0, 1);
      g_ui_flags_e_maybe |= ZIP_ORDERS_CHANGED;
      return 0;
    case HELP_BUTTON: return show_help(window, HELP_TOPIC);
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
  bool template = g_hwnd_zip_order_dialog_maybe == 0;
  if (message == WM_ERASEBKGND) {
    result = erase_background(window, wParam, CLIENT_AT);
  } else if (message == WM_CTLCOLOR && FP_SEG(lParam) == CTLCOLOR_STATIC) {
    result = use_dialog_color(wParam);
  } else if (message == WM_INITDIALOG) {
    result = open_name_dialog(window, template ? TEMPLATE_TITLE : ZIP_TITLE, LONGEST);
  } else if (message == WM_COMMAND && (wParam == IDOK || wParam == IDCANCEL)) {
    if (wParam == IDOK) GetDlgItemText(window, NAME_EDIT, ds_far(DS_TEXT_BUFFER), LONGEST + 2);
    result = close_name_dialog(window, wParam);
  } else if (message == WM_COMMAND && wParam == HELP_BUTTON) {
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
  } else if (message == WM_COMMAND && wParam == HELP_BUTTON) {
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
      if (button == IDOK && (g_ui_flags_b_maybe & TUTORIAL) != 0 && CALL16(tutorial_allows_merge) == 0) return 1;
      CALL(window_place, window, DS_MERGE_DIALOG_PLACE, PLACE_SAVE);
      EndDialog(window, button == IDOK);
      return 1;
    case HELP_BUTTON: return show_help(window, HELP_TOPIC);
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

/* ---- What the parts of a fleet add up to ---- */

/* A far pointer to the record of a part: the query lies in the frame, where check_item_usable adds the pointer. */
static uint32_t part_record(int16_t query_at)
{
  CALL(check_item_usable, bp_near(query_at));
  return BP_LOCAL(struct PartQuery, query_at).record;
}
static const struct PartData *slot_part(int16_t query_at, const struct DesignSlot *slot)
{
  BP_LOCAL(struct PartQuery, query_at).part = *slot;
  return FAR_AT(struct PartData, part_record(query_at));
}
static const struct ShipDesign *fleet_design(const struct Fleet *fleet, uint16_t n) { return FAR_AT(struct ShipDesign, player_ship_design(fleet->owner, n)); }
static uint16_t primary_trait(uint16_t player) { return CALL16(race_attribute, (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)), RACE_ATTR_PRIMARY_TRAIT); }

/* Has the fleet a ship with one of the hulls (a bit for each)? The processor takes a shift count modulo 32. */
static uint16_t has_hull_in(uint32_t fleet_at, uint32_t hulls)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  for (uint16_t i = 0; i < SHIP_DESIGNS_PER_PLAYER; i++) {
    if (fleet->ship_count[i] != 0 && (hulls >> fleet_design(fleet, i)->hull % 32 & 1) != 0) return 1;
  }
  return 0;
}

/* fleet_has_colony_hull: has a fleet a Mini-Colony Ship or a Colony Ship?
 * Tag: 16:0x16f6 FUN_1078_16f6, FAR CDECL (fleet: far pointer); AX = 1 or 0. */
DECOMP(16, 0x16f6, fleet_has_colony_hull, FAR_CDECL)
uint16_t fleet_has_colony_hull(uint32_t fleet)
{
  enum { MINI_COLONY_SHIP = 14, COLONY_SHIP = 15 };
  return has_hull_in(fleet, 1u << MINI_COLONY_SHIP | 1u << COLONY_SHIP);
}

/* fleet_has_scout_frigate_destroyer: has a fleet a Scout, a Frigate or a Destroyer?
 * Tag: 16:0x175c FUN_1078_175c, FAR CDECL (fleet: far pointer); AX = 1 or 0. */
DECOMP(16, 0x175c, fleet_has_scout_frigate_destroyer, FAR_CDECL)
uint16_t fleet_has_scout_frigate_destroyer(uint32_t fleet)
{
  enum { SCOUT = 4, FRIGATE = 5, DESTROYER = 6 };
  return has_hull_in(fleet, 1u << SCOUT | 1u << FRIGATE | 1u << DESTROYER);
}

/* slot_cloak_units: how many units of cloaking the parts in a slot of a design give for each kT of the ship.
 * Tag: 16:0x20c8 FUN_1078_20c8, FAR CDECL (slot: far pointer to a DesignSlot); AX = the units. */
DECOMP(16, 0x20c8, slot_cloak_units, FAR_CDECL)
uint16_t slot_cloak_units(uint32_t slot_at)
{
  enum { FRAME = 10, QUERY_AT = -10 };
  static const struct { uint16_t category; uint8_t item, units; } cloaking_parts[] = {
    {PARTS_ENGINES, ITEM_ENIGMA_PULSAR, 20}, {PARTS_SCANNERS, ITEM_CHAMELEON_SCANNER, 40}, {PARTS_SHIELDS, ITEM_SHADOW_SHIELD, 70},
    {PARTS_SHIELDS, ITEM_LANGSTON_SHELL, 20}, {PARTS_ARMOR, ITEM_DEPLETED_NEUTRONIUM, 50}, {PARTS_ARMOR, ITEM_MEGA_POLY_SHELL, 40},
    {PARTS_BEAMS, ITEM_MULTI_CONTAINED_MUNITION, 20}, {PARTS_ROBOTS, ITEM_ALIEN_MINER, 60}, {PARTS_ROBOTS, ITEM_ORBITAL_ADJUSTER, 50},
    {PARTS_MECHANICAL, ITEM_MULTI_CARGO_POD, 20}
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct DesignSlot *slot = FAR_AT(struct DesignSlot, slot_at);
  uint16_t units = 0;
  if (slot->count != 0) {
    for (uint16_t i = 0; i < sizeof cloaking_parts / sizeof *cloaking_parts; i++) {
      if (cloaking_parts[i].category == slot->category && cloaking_parts[i].item == slot->item) units = cloaking_parts[i].units;
    }
    if (slot->category == PARTS_ELECTRICAL && slot->item <= ITEM_MULTI_FUNCTION_POD) units = (uint16_t)slot_part(QUERY_AT, slot)->value;
  }
  FRAME_LEAVE();
  return (uint16_t)(slot->count * units);
}

/* design_beam_rating: how strong the beam weapons of a design are: the power times the square of the range. Gatling guns count with range 4, sappers
 * not at all; a starbase reaches one square further.
 * Tag: 16:0x1d1c FUN_1078_1d1c, FAR CDECL (design: far pointer); DX:AX = the rating, never negative. */
DECOMP(16, 0x1d1c, design_beam_rating, FAR_CDECL)
uint32_t design_beam_rating(uint32_t design_at)
{
  enum { FRAME = 30, QUERY_AT = -26, GATLING_RANGE = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  int32_t further = (int16_t)design->hull >= FIRST_STARBASE_HULL ? 1 : 0;
  int32_t total = 0;
  for (uint16_t i = 0; i < design->slot_count; i++) {
    if (design->slots[i].category != PARTS_BEAMS) continue;
    const struct PartData *weapon = slot_part(QUERY_AT, &design->slots[i]);
    bool gatling = (weapon->kind & BEAM_KIND_GATLING) != 0;
    if (!gatling && (weapon->kind & BEAM_KIND_SAPPER) != 0) continue;
    int32_t range = (gatling ? GATLING_RANGE : weapon->value) + further;
    total = add32(total, mul32(mul32(mul32(design->slots[i].count, weapon->power), range), range));
  }
  FRAME_LEAVE();
  return total > 0 ? (uint32_t)total : 0;
}

/* fleet_beam_rating: how strong the beam weapons of all ships of a fleet are, for sweeping mines.
 * Tag: 16:0x1ca2 FUN_1078_1ca2, FAR CDECL (fleet: far pointer); DX:AX = the rating, never negative. */
DECOMP(16, 0x1ca2, fleet_beam_rating, FAR_CDECL)
uint32_t fleet_beam_rating(uint32_t fleet_at)
{
  enum { FRAME = 14 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  int32_t total = 0;
  for (uint16_t i = 0; i < SHIP_DESIGNS_PER_PLAYER; i++) {
    if (fleet_ships(fleet, i) <= 0) continue;
    int32_t rating = (int32_t)CALL(design_beam_rating, ARG32(player_ship_design(fleet->owner, i)));
    total = add32(total, mul32(fleet_ships(fleet, i), rating));
  }
  FRAME_LEAVE();
  return total > 0 ? (uint32_t)total : 0;
}

enum { MOST_MINING = 4000 };

/* fleet_mining_rate: how much a fleet with mining robots takes out of a planet each year.
 * Tag: 16:0x193e FUN_1078_193e, FAR CDECL (fleet: far pointer); DX:AX = the rate, at most 4000. */
DECOMP(16, 0x193e, fleet_mining_rate, FAR_CDECL)
uint32_t fleet_mining_rate(uint32_t fleet_at)
{
  enum { FRAME = 34, QUERY_AT = -34 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  int32_t total = 0;
  for (uint16_t i = 0; i < SHIP_DESIGNS_PER_PLAYER; i++) {
    if (fleet_ships(fleet, i) <= 0) continue;
    const struct ShipDesign *design = fleet_design(fleet, i);
    int32_t rate = 0;
    for (uint16_t n = 0; n < design->slot_count; n++) {
      const struct DesignSlot *slot = &design->slots[n];
      if (slot->category == PARTS_ROBOTS && slot->item < ITEM_ORBITAL_ADJUSTER) rate = add32(rate, mul32(slot_part(QUERY_AT, slot)->value, slot->count));
    }
    total = add32(total, mul32(fleet_ships(fleet, i), rate));
  }
  FRAME_LEAVE();
  return (uint32_t)(total > MOST_MINING ? MOST_MINING : total);
}

/* fleet_orbital_adjusters: the number of Orbital Adjusters in a fleet.
 * Tag: 16:0x1a34 FUN_1078_1a34, FAR CDECL (fleet: far pointer); DX:AX = the number. */
DECOMP(16, 0x1a34, fleet_orbital_adjusters, FAR_CDECL)
uint32_t fleet_orbital_adjusters(uint32_t fleet_at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  int32_t total = 0;
  for (uint16_t i = 0; i < SHIP_DESIGNS_PER_PLAYER; i++) {
    if (fleet_ships(fleet, i) <= 0) continue;
    const struct ShipDesign *design = fleet_design(fleet, i);
    int32_t adjusters = 0;
    for (uint16_t n = 0; n < design->slot_count; n++) {
      if (design->slots[n].category == PARTS_ROBOTS && design->slots[n].item == ITEM_ORBITAL_ADJUSTER) adjusters += design->slots[n].count;
    }
    total = add32(total, mul32(fleet_ships(fleet, i), adjusters));
  }
  return (uint32_t)total;
}

/* fleet_mine_laying_rate: how many mines of a kind a fleet lays in a year. The hulls that are made for it lay twice as many. A Multi Contained
 * Munition lays standard mines too.
 * Tag: 16:0x1aea FUN_1078_1aea, FAR CDECL (fleet: far pointer, kind: MINE_* or -1 = all, design: -1 = all); DX:AX = the number, 100000000 when it is
 * too large. */
DECOMP(16, 0x1aea, fleet_mine_laying_rate, FAR_CDECL)
uint32_t fleet_mine_laying_rate(uint32_t fleet_at, int16_t kind, int16_t only_design)
{
  enum { FRAME = 44, QUERY_AT = -42, ALL = -1, FIRST_HEAVY = 4, FIRST_SPEED_TRAP = 7, LAST = 9, MINI_MINE_LAYER = 27, SUPER_MINE_LAYER = 28, MUNITION_RATE = 4,
         UNIT = 10, MOST_UNITS = 10000000, TOO_MANY = 100000000 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint8_t first = kind == MINE_HEAVY ? FIRST_HEAVY : kind == MINE_SPEED_TRAP ? FIRST_SPEED_TRAP : 0;
  uint8_t last = kind == MINE_STANDARD ? FIRST_HEAVY - 1 : kind == MINE_HEAVY ? FIRST_SPEED_TRAP - 1 : LAST;
  int32_t total = 0;
  for (int16_t i = 0; i < SHIP_DESIGNS_PER_PLAYER; i++) {
    if (fleet_ships(fleet, (uint16_t)i) <= 0 || (only_design != ALL && only_design != i)) continue;
    const struct ShipDesign *design = fleet_design(fleet, (uint16_t)i);
    int32_t rate = 0;
    for (uint16_t n = 0; n < design->slot_count; n++) {
      const struct DesignSlot *slot = &design->slots[n];
      if (slot->category == PARTS_MINE_LAYERS && slot->item >= first && slot->item <= last) {
        rate = add32(rate, mul32(slot->count, slot_part(QUERY_AT, slot)->value));
      } else if (kind <= MINE_STANDARD && slot->category == PARTS_BEAMS && slot->item == ITEM_MULTI_CONTAINED_MUNITION) {
        rate = add32(rate, slot->count * MUNITION_RATE);
      }
    }
    if (design->hull == MINI_MINE_LAYER || design->hull == SUPER_MINE_LAYER) rate = add32(rate, rate);
    total = add32(total, mul32(fleet_ships(fleet, (uint16_t)i), rate));
  }
  FRAME_LEAVE();
  return total > MOST_UNITS || total < 0 ? TOO_MANY : (uint32_t)(total * UNIT);
}

/* A wreck teaches the highest technology levels that its parts need. */
static const struct PartData *note_tech_levels(uint32_t part_at)
{
  const struct PartData *part = FAR_AT(struct PartData, part_at);
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    if (part->tech[field] >= g_loot_tech_levels[field]) g_loot_tech_levels[field] = (uint8_t)part->tech[field];
  }
  return part;
}

/* tally_design_parts: add a design that is lost to what others can learn from the wrecks: the technology levels it needs and its parts that cannot be
 * researched, up to 25 of each.
 * Tag: 16:0x244c FUN_1078_244c, FAR CDECL (design: far pointer, player: its owner); no result. */
DECOMP(16, 0x244c, tally_design_parts, FAR_CDECL)
void tally_design_parts(uint32_t design_at, uint16_t player)
{
  enum { FRAME = 18, QUERY_AT = -18, MOST_PARTS = 25 };
  static const struct { uint16_t category; uint8_t item, loot; } special_parts[] = {
    {PARTS_ENGINES, ITEM_ENIGMA_PULSAR, LOOT_ENIGMA_PULSAR}, {PARTS_SHIELDS, ITEM_LANGSTON_SHELL, LOOT_LANGSTON_SHELL},
    {PARTS_ARMOR, ITEM_MEGA_POLY_SHELL, LOOT_MEGA_POLY_SHELL}, {PARTS_BEAMS, ITEM_MULTI_CONTAINED_MUNITION, LOOT_MULTI_CONTAINED_MUNITION},
    {PARTS_TORPEDOES, ITEM_ANTI_MATTER_TORPEDO, LOOT_ANTI_MATTER_TORPEDO}, {PARTS_BOMBS, ITEM_HUSH_A_BOOM, LOOT_HUSH_A_BOOM},
    {PARTS_ROBOTS, ITEM_ALIEN_MINER, LOOT_ALIEN_MINER}, {PARTS_ELECTRICAL, ITEM_MULTI_FUNCTION_POD, LOOT_MULTI_FUNCTION_POD},
    {PARTS_MECHANICAL, ITEM_MULTI_CARGO_POD, LOOT_MULTI_CARGO_POD}, {PARTS_MECHANICAL, ITEM_JUMP_GATE, LOOT_JUMP_GATE}
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  uint16_t saved_player = g_current_player;
  g_current_player = player;
  BP_LOCAL(struct PartQuery, QUERY_AT).part.category = PARTS_SHIP_HULLS;
  BP_LOCAL(struct PartQuery, QUERY_AT).part.item = (uint8_t)design->hull;
  note_tech_levels(part_record(QUERY_AT));
  for (uint16_t n = 0; n < design->slot_count; n++) {
    const struct DesignSlot *slot = &design->slots[n];
    if (slot->count == 0) continue;
    slot_part(QUERY_AT, slot);
    note_tech_levels(BP_LOCAL(struct PartQuery, QUERY_AT).record);
    for (uint16_t i = 0; i < sizeof special_parts / sizeof *special_parts; i++) {
      if (special_parts[i].category != slot->category || special_parts[i].item != slot->item) continue;
      uint8_t *parts = &g_loot_part_chances[special_parts[i].loot];
      if (*parts >= MOST_PARTS) continue;
      *parts = (uint8_t)(*parts + slot->count);
      if (*parts > MOST_PARTS) *parts = MOST_PARTS;
    }
  }
  g_current_player = saved_player;
  FRAME_LEAVE();
}

/* The percentage of cloaking for a number of units per kT: each further percent takes more units. */
static uint16_t cloak_percent(int16_t units)
{
  enum { FIRST_STEP = 100, SECOND_STEP = 200, THIRD_STEP = 312, FOURTH_STEP = 512, NEARLY_ALL = 768, ALL = 1000 };
  if (units <= FIRST_STEP) return (uint16_t)(units >> 1);
  units = (int16_t)(units - FIRST_STEP);
  if (units <= SECOND_STEP) return (uint16_t)(50 + units / 8);
  units = (int16_t)(units - SECOND_STEP);
  if (units <= THIRD_STEP) return (uint16_t)(75 + units / 24);
  units = (int16_t)(units - THIRD_STEP);
  if (units <= FOURTH_STEP) return (uint16_t)(88 + units / 64);
  return units >= ALL ? 98 : units >= NEARLY_ALL ? 97 : 96;
}

/* fleet_cloak_percent: how well a fleet is cloaked. The units of each ship count with its mass; cargo makes the fleet easier to see, except for a race
 * with super stealth, whose ships also have 300 units of their own. Large sums go on in floating point.
 * Tag: 16:0x1e02 FUN_1078_1e02, FAR CDECL (fleet: far pointer); AX = 0 to 98 percent. */
DECOMP(16, 0x1e02, fleet_cloak_percent, FAR_CDECL)
uint16_t fleet_cloak_percent(uint32_t fleet_at)
{
  enum { FRAME = 58, STEALTH_UNITS = 300, MANY_UNITS = 4000, LARGE_MASS = 500000, LARGE_CLOAKED = 100000000, LARGE_TOTAL_MASS = 50000000 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  int32_t total_mass = 0, cloaked = 0; /* cloaked: units times mass */
  double large_mass = 0, large_cloaked = 0;
  bool large = false;
  for (uint16_t i = 0; i < SHIP_DESIGNS_PER_PLAYER; i++) {
    if (fleet_ships(fleet, i) <= 0) continue;
    const struct ShipDesign *design = fleet_design(fleet, i);
    int32_t mass = mul32(fleet_ships(fleet, i), design->mass);
    int32_t units = primary_trait(fleet->owner) == PRIMARY_TRAIT_SUPER_STEALTH ? STEALTH_UNITS : 0;
    uint32_t slot_at = player_ship_design(fleet->owner, i) + offsetof(struct ShipDesign, slots);
    for (uint16_t n = 0; n < design->slot_count; n++) {
      units = add32(units, CALLS(slot_cloak_units, (uint16_t)(FP_OFF(slot_at) + n * sizeof(struct DesignSlot)), FP_SEG(slot_at)));
    }
    if (units > 0) {
      if (!large && (units > MANY_UNITS || mass > LARGE_MASS || cloaked > LARGE_CLOAKED || total_mass > LARGE_TOTAL_MASS)) {
        large_cloaked = fp80_to_f64(fp80_from_i32(cloaked));
        large_mass = fp80_to_f64(fp80_from_i32(total_mass));
        large = true;
      }
      if (large) large_cloaked = fp80_to_f64(fp80_add(fp80_mul(fp80_from_i32(units), fp80_from_i32(mass)), fp80_from_f64(large_cloaked)));
      else cloaked = add32(cloaked, mul32(units, mass));
    }
    if (large) large_mass = fp80_to_f64(fp80_add(fp80_from_i32(mass), fp80_from_f64(large_mass)));
    else total_mass = add32(total_mass, mass);
  }
  uint16_t percent = 0;
  if (large || cloaked != 0) {
    if (primary_trait(fleet->owner) != PRIMARY_TRAIT_SUPER_STEALTH) {
      Fp80 sum = fp80_from_f64(large_mass);
      for (uint16_t kind = CARGO_IRONIUM; kind <= CARGO_COLONISTS; kind++) {
        sum = fp80_add(fp80_from_i32((int32_t)fleet->cargo[kind]), sum);
        total_mass = add32(total_mass, (int32_t)fleet->cargo[kind]);
      }
      large_mass = fp80_to_f64(sum);
    }
    int32_t units = large ? fp80_to_i32_ftol(fp80_div(fp80_from_f64(large_cloaked), fp80_from_f64(large_mass))) : idiv32(cloaked, total_mass);
    if (units >= 0) percent = cloak_percent((int16_t)units);
  }
  FRAME_LEAVE();
  return percent;
}

/* ---- Stargates ---- */

enum { GATE_JUMP_SAFE_OR_HURT = 1, GATE_JUMP_ALL_LOST = 0, GATE_OUT_OF_RANGE = 0xffff, GATE_TOO_HEAVY = 0xfffe }; /* results of stargate_jump_loss */
enum { PERCENT = 100 };

/* The part of a load beyond the limit of a gate that gets through, in 1/10000: none at five times the limit. */
enum { GATE_OVERLOAD = 5, GATE_WHOLE = 10000, GATE_PER_LIMIT = 2500 };
static int32_t gate_part(int32_t limit, int32_t load) { return idiv32(mul32(mul32(limit, GATE_OVERLOAD) - load, GATE_PER_LIMIT), limit); }

/* stargate_jump_loss: how much damage a ship takes that jumps from one stargate to another. Up to the range of the first gate and the mass limits of
 * both there is none; up to five times as much it grows; beyond that the jump is refused.
 * Tag: 16:0x0e10 FUN_1078_0e10, FAR CDECL (from, to: stargate items, distance, mass, loss: near pointer to a word); AX = 1 with *loss = the percentage, 0
 * with *loss = 100 when no ship can get through, 0xffff = too far, 0xfffe = too heavy. */
DECOMP(16, 0x0e10, stargate_jump_loss, FAR_CDECL)
uint16_t stargate_jump_loss(uint16_t from, uint16_t to, int16_t distance, int16_t mass, uint16_t loss)
{
  enum { FRAME = 34, FROM_AT = -16, TO_AT = -24, ANY_RANGE = -1, LONGEST_RANGE = 8000 };
  FRAME_ENTER_REGS(FRAME, 2);
  BP_LOCAL(struct PartQuery, TO_AT).part.category = PARTS_ORBITAL;
  BP_LOCAL(struct PartQuery, FROM_AT).part.category = PARTS_ORBITAL;
  BP_LOCAL(struct PartQuery, FROM_AT).part.item = (uint8_t)from;
  BP_LOCAL(struct PartQuery, TO_AT).part.item = (uint8_t)to;
  const struct PartData *first = FAR_AT(struct PartData, part_record(FROM_AT));
  const struct PartData *second = FAR_AT(struct PartData, part_record(TO_AT));
  int32_t range = first->power == ANY_RANGE ? LONGEST_RANGE : first->power;
  const int16_t limits[] = {first->value, second->value}; /* not above 0: any mass */
  uint16_t result = GATE_JUMP_SAFE_OR_HURT;
  if (mul32(range, GATE_OVERLOAD) < distance) result = GATE_OUT_OF_RANGE;
  for (uint16_t i = 0; i < 2 && result == GATE_JUMP_SAFE_OR_HURT; i++) {
    if (limits[i] > 0 && limits[i] * GATE_OVERLOAD < mass) result = GATE_TOO_HEAVY;
  }
  if (result == GATE_JUMP_SAFE_OR_HURT) {
    int32_t arrives = range < distance ? gate_part(range, distance) : GATE_WHOLE;
    if (arrives <= 0) result = GATE_JUMP_ALL_LOST;
    for (uint16_t i = 0; i < 2 && result == GATE_JUMP_SAFE_OR_HURT; i++) {
      if (limits[i] <= 0 || limits[i] >= mass) continue;
      int32_t part = gate_part(limits[i], mass);
      if (part <= 0) result = GATE_JUMP_ALL_LOST;
      else arrives = idiv32(mul32(part, arrives), GATE_WHOLE);
    }
    NEAR_AT(uint16_ua, loss) = result == GATE_JUMP_ALL_LOST ? PERCENT : (uint16_t)((GATE_WHOLE - arrives) / PERCENT);
  }
  FRAME_LEAVE();
  return result;
}

/* A message about a fleet; a subject with the top bit set is a fleet. */
static void tell_owner(const struct Fleet *fleet, uint16_t message, uint16_t from, uint16_t to, uint16_t value, uint16_t second_value)
{
  enum { IS_FLEET = 32768 };
  CALL(add_message, fleet->owner, message, (uint16_t)(fleet->id | IS_FLEET), fleet->id, from, to, value, second_value, 0, 0);
}

/* In the frame of apply_stargate_losses: the ships that are lost and the ships that arrive, as fleets, and the percentage of damage for each design. */
enum { LOST_FLEET_AT = -318, ARRIVING_FLEET_AT = -194, JUMP_LOSS_AT = -70 };
static struct Fleet *arriving(void) { return &BP_LOCAL(struct Fleet, ARRIVING_FLEET_AT); }
static struct Fleet *lost_ships(void) { return &BP_LOCAL(struct Fleet, LOST_FLEET_AT); }
static uint16_ua *jump_loss(uint16_t design) { return &BP_LOCAL(uint16_ua, JUMP_LOSS_AT + 2 * design); }

/* The planet the fleet jumps to: that of waypoint 1, or the one at its place. */
static uint16_t gate_destination(void)
{
  const struct Waypoint *next = FLEET_WAYPOINT(arriving()->waypoints, 1);
  if ((next->flags & WAYPOINT_TARGET_MASK) == WAYPOINT_TARGET_PLANET) return next->target_id;
  uint16_t planet = 0;
  while ((int16_t)planet < (int16_t)g_planet_count_in_game && planet_position(planet) != *(const uint32_ua *)&next->x) planet++;
  return planet;
}

static int32_t at_least_1(int32_t value) { return value == 0 ? 1 : value; }

/* The ships of one design take the damage of the jump. Every ship is lost with a chance of a third of the percentage (never with the interstellar
 * travelers); what the others take can finish those that were damaged before. The number that is lost. */
static int32_t damage_ships(uint16_t design, int16_t percent, uint16_t trait, int16_t strength)
{
  enum { DAMAGE_UNIT = 500, LOSS_PART = 3 };
  struct Fleet *fleet = arriving();
  const uint16_t damage = fleet->damage[design];
  const uint16_t old_damage = damage >> FLEET_DAMAGE_SHIFT; /* of each damaged ship, in 1/500 of its strength */
  int16_t ships = fleet_ships(fleet, design), left = ships;
  int16_t damaged = damage == 0 ? 0 : (int16_t)at_least_1(idiv32((damage & FLEET_DAMAGE_PCT_MASK) * ships, PERCENT));
  uint8_t chance = trait == PRIMARY_TRAIT_INTERSTELLAR_TRAVELER ? 0 : (uint8_t)(percent / LOSS_PART);
  if (chance != 0) {
    for (int16_t ship = 0; ship < ships; ship++) {
      if (CALLS(random_below, PERCENT) >= chance) continue;
      left--;
      if (damaged != 0 && CALL16(random_below, DAMAGE_UNIT) < old_damage) damaged--;
    }
  }
  if (left != 0) {
    int16_t had = damage == 0 ? 0 : (int16_t)at_least_1((int16_t)idiv32(mul32(old_damage, strength), DAMAGE_UNIT));
    int16_t takes = (int16_t)at_least_1((int16_t)idiv32(mul32(percent, strength), PERCENT));
    if (damaged != 0 && (int16_t)(takes + had) >= strength) left = (int16_t)(left - damaged);
    if (left != 0) {
      int32_t each = idiv32(add32(mul32(takes, left), mul32(had, damaged)), left);
      uint16_t share = (uint16_t)at_least_1((uint16_t)idiv32(mul32(each, DAMAGE_UNIT), strength));
      fleet->damage[design] = (uint16_t)(share << FLEET_DAMAGE_SHIFT | PERCENT); /* now all of them are damaged */
    }
  }
  fleet->ship_count[design] = (uint16_t)left;
  if (left == 0) fleet->damage[design] = 0;
  return ships - left;
}

/* Tells how many ships were lost, and gives their part of the cargo, the fuel and the damage up. */
static void settle_losses(const struct Fleet *fleet, uint16_t destination, int32_t lost, int32_t ships)
{
  enum { FEW_LOST = 232, SOME_LOST = 233, MANY_LOST = 234, UNBELIEVABLE = 235, FULL_RECORD = 7 };
  const uint16_t low = (uint16_t)lost, high = (uint16_t)((uint32_t)lost >> 16);
  if (high != 0) tell_owner(fleet, UNBELIEVABLE, fleet->planet_id, destination, low, high);
  else tell_owner(fleet, ships / 4 > lost ? FEW_LOST : ships / 2 < lost ? MANY_LOST : SOME_LOST, fleet->planet_id, destination, low, 0);
  lost_ships()->owner = arriving()->owner;
  lost_ships()->flags |= FLEET_FLAG_EMPTY;
  lost_ships()->version = FULL_RECORD;
  CALL(split_fleet_buffers_maybe, bp_near(ARRIVING_FLEET_AT), bp_near(LOST_FLEET_AT));
}

/* apply_stargate_losses: a fleet jumps through a stargate: ships are damaged or lost when the distance or their mass is more than the gates are made for.
 * Tag: 16:0x0962 FUN_1078_0962, FAR CDECL (fleet: far pointer, from, to: stargate items, distance); AX = 1 when the fleet arrives, 0 when it stays
 * where it is or is lost. */
DECOMP(16, 0x0962, apply_stargate_losses, FAR_CDECL)
uint16_t apply_stargate_losses(uint32_t fleet_at, uint16_t from, uint16_t to, uint16_t distance)
{
  enum { FRAME = 318, TOO_FAR = 227, TOO_HEAVY = 228, NEVER_ARRIVED = 231 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  memset(jump_loss(0), 0, FLEET_DESIGN_SLOTS * sizeof(uint16_t));
  *arriving() = *fleet;
  uint16_t destination = gate_destination();
  int16_t designs_left = 0;
  int32_t ships = 0, lost = 0;
  for (uint16_t i = 0; i < SHIP_DESIGNS_PER_PLAYER; i++) {
    if (arriving()->ship_count[i] == 0) continue;
    designs_left++;
    ships += fleet_ships(arriving(), i);
    uint16_t result = CALL16(stargate_jump_loss, from, to, distance, fleet_design(arriving(), i)->mass, bp_near((int16_t)(JUMP_LOSS_AT + 2 * i)));
    if (result == GATE_TOO_HEAVY || result == GATE_OUT_OF_RANGE) {
      bool heavy = result == GATE_TOO_HEAVY;
      tell_owner(arriving(), heavy ? TOO_HEAVY : TOO_FAR, arriving()->planet_id, destination, heavy ? i : 0, 0);
      FRAME_LEAVE();
      return 0;
    }
    if (result == GATE_JUMP_ALL_LOST) designs_left--;
    else arriving()->flags |= FLEET_FLAG_HURT;
  }
  if (designs_left != 0) {
    memset(lost_ships(), 0, sizeof(struct Fleet));
    for (uint16_t i = 0; i < SHIP_DESIGNS_PER_PLAYER; i++) {
      const int16_t percent = (int16_t)*jump_loss(i);
      if (arriving()->ship_count[i] == 0 || percent == 0) continue;
      if (percent == PERCENT) {
        lost += fleet_ships(arriving(), i);
        arriving()->ship_count[i] = 0;
        arriving()->damage[i] = 0;
      } else {
        int16_t strength = (int16_t)fleet_design(fleet, i)->strength;
        lost += damage_ships(i, percent, primary_trait(fleet->owner), strength);
      }
      if (arriving()->ship_count[i] == 0) designs_left--;
      lost_ships()->ship_count[i] = (uint16_t)(fleet->ship_count[i] - arriving()->ship_count[i]);
    }
  }
  if (designs_left == 0) {
    fleet->flags |= FLEET_FLAG_EMPTY;
    tell_owner(arriving(), NEVER_ARRIVED, arriving()->planet_id, destination, 0, 0);
    FRAME_LEAVE();
    return 0;
  }
  if (lost != 0) settle_losses(fleet, destination, lost, ships);
  *fleet = *arriving();
  FRAME_LEAVE();
  return 1;
}

/* ---- Waypoints ---- */

static void set_task(struct Waypoint *waypoint, uint16_t task) { waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TASK_MASK) | task); }
static void set_target(struct Waypoint *waypoint, uint16_t kind, uint16_t id)
{
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TARGET_MASK) | kind);
  waypoint->target_id = id;
}
static void set_warp(struct Waypoint *waypoint, int16_t warp)
{
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_WARP_MASK) | ((uint16_t)warp << WAYPOINT_WARP_SHIFT & WAYPOINT_WARP_MASK));
}
static uint16_t task_of(const struct Waypoint *waypoint) { return waypoint->flags & WAYPOINT_TASK_MASK; }
static uint16_t target_of(const struct Waypoint *waypoint) { return waypoint->flags & WAYPOINT_TARGET_MASK; }

/* freeze_waypoints_aimed_at_fleet: a fleet jumps through a stargate: the fleets of other players that follow it keep going to where it was.
 * Tag: 16:0x133e FUN_1078_133e, FAR CDECL (fleet: far pointer); no result. */
DECOMP(16, 0x133e, freeze_waypoints_aimed_at_fleet, FAR_CDECL)
void freeze_waypoints_aimed_at_fleet(uint32_t fleet_at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) {
    const struct Fleet *other = FAR_AT(struct Fleet, fleet_table_entry(n));
    if (other->owner == fleet->owner) continue;
    for (int16_t k = 1; k < (int16_t)other->waypoint_count; k++) {
      struct Waypoint *waypoint = FLEET_WAYPOINT(other->waypoints, k);
      if (target_of(waypoint) != WAYPOINT_TARGET_FLEET || waypoint->target_id != fleet->id) continue;
      waypoint->flags |= WAYPOINT_KEEPS_PLACE;
      waypoint->x = fleet->x;
      waypoint->y = fleet->y;
    }
  }
}

/* Another fleet of the owner at the same place that can mine and has room for more robots, as a far pointer, or 0. The fleets are in the order of
 * their owners. */
static uint32_t miners_to_join(uint32_t fleet_at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry(n);
    if (at == 0) break;
    const struct Fleet *other = FAR_AT(struct Fleet, at);
    if ((int16_t)other->owner < (int16_t)fleet->owner || (other->flags & FLEET_FLAG_EMPTY) != 0 || at == fleet_at) continue;
    if (other->owner != fleet->owner) break;
    if (other->xy != fleet->xy) continue;
    int32_t rate = (int32_t)CALL(fleet_mining_rate, ARG32(at));
    if (rate > 0 && rate < MOST_MINING) return at;
  }
  return 0;
}

/* set_mining_waypoint_task: a new fleet with mining robots gets to work: it joins a fleet there that can mine, or mines itself. The planet must be
 * free, or belong to the same player when that lives in starbases.
 * Tag: 16:0x17c2 FUN_1078_17c2, FAR CDECL (fleet: far pointer, planet: far pointer); no result. */
DECOMP(16, 0x17c2, set_mining_waypoint_task, FAR_CDECL)
void set_mining_waypoint_task(uint32_t fleet_at, uint32_t planet_at)
{
  enum { FRAME = 18 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  struct Waypoint *here = FLEET_WAYPOINT(fleet->waypoints, 0);
  bool unowned = planet->owner == OWNER_NONE;
  bool may_mine = unowned || (primary_trait(fleet->owner) == PRIMARY_TRAIT_ALTERNATE_REALITY && planet->owner == fleet->owner);
  if (may_mine && CALL(fleet_mining_rate, ARG32(fleet_at)) != 0) {
    uint32_t other = unowned ? miners_to_join(fleet_at) : 0;
    if (other != 0) {
      set_task(here, WAYPOINT_TASK_MERGE);
      set_target(here, WAYPOINT_TARGET_FLEET, FAR_AT(struct Fleet, other)->id);
    } else {
      set_task(here, WAYPOINT_TASK_REMOTE_MINING);
    }
  }
  fleet->battle_plan = 0;
  FRAME_LEAVE();
}

/* The waypoints that follow a fleet move with it; when that fleet is gone they become places in space. */
static void follow_fleets(struct Fleet *fleet)
{
  for (int16_t k = 1; k < (int16_t)fleet->waypoint_count; k++) {
    struct Waypoint *waypoint = FLEET_WAYPOINT(fleet->waypoints, k);
    if (target_of(waypoint) != WAYPOINT_TARGET_FLEET) continue;
    fleet->next = CALL(fleet_by_id, waypoint->target_id);
    if (fleet->next == 0) {
      set_target(waypoint, WAYPOINT_TARGET_SPACE, 0);
      continue;
    }
    if ((waypoint->flags & WAYPOINT_KEEPS_PLACE) == 0) *(uint32_ua *)&waypoint->x = FAR_AT(struct Fleet, fleet->next)->xy;
    fleet->next = 0;
  }
}

/* Has a fleet with only one waypoint left done all it was told? */
static bool has_no_orders(const struct Fleet *fleet)
{
  switch (task_of(FLEET_WAYPOINT(fleet->waypoints, 0))) {
    case WAYPOINT_TASK_ROUTE: {
      if (fleet->planet_id == FLEET_IN_DEEP_SPACE) return true;
      const struct Planet *planet = FAR_AT(struct Planet, CALL(planet_by_id, fleet->planet_id));
      return planet->owner != fleet->owner || (planet->route_target & PLANET_ROUTE_TARGET_MASK) == 0;
    }
    case WAYPOINT_TASK_TRANSPORT:
    case WAYPOINT_TASK_COLONIZE:
    case WAYPOINT_TASK_REMOTE_MINING:
    case WAYPOINT_TASK_SCRAP:
    case WAYPOINT_TASK_LAY_MINES:
    case WAYPOINT_TASK_PATROL: return false;
    default: return true;
  }
}

/* update_fleet_waypoints: after the fleets have moved: take the waypoints away that were reached, and tell the owners of fleets without orders.
 * Tag: 16:0x1060 FUN_1078_1060, FAR CDECL; no result. */
DECOMP(16, 0x1060, update_fleet_waypoints, FAR_CDECL)
void update_fleet_waypoints(void)
{
  enum { FRAME = 12, ORDERS_DONE = 78, FOLLOWED = 311, FLEET_FOLLOWS = FLEET_FLAG_ORDERED /* set when it moved after another one */, REPEATS = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) {
    uint32_t at = fleet_table_entry(n);
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((int16_t)fleet->waypoint_count <= 1) continue;
    if ((fleet->flags & FLEET_FOLLOWS) != 0) {
      CALL(remove_waypoint, ARG32(at), 1, 0);
      tell_owner(fleet, FOLLOWED, 0, 0, 0, 0);
      continue;
    }
    follow_fleets(fleet);
    struct Waypoint *here = FLEET_WAYPOINT(fleet->waypoints, 0), *next = FLEET_WAYPOINT(fleet->waypoints, 1);
    if (*(const uint32_ua *)&next->x != fleet->xy) continue;
    *here = *next;
    if (target_of(here) == WAYPOINT_TARGET_FLEET && task_of(here) != WAYPOINT_TASK_TRANSPORT && task_of(here) != WAYPOINT_TASK_MERGE) {
      bool in_space = fleet->planet_id == FLEET_IN_DEEP_SPACE;
      set_target(here, in_space ? WAYPOINT_TARGET_SPACE : WAYPOINT_TARGET_PLANET, in_space ? 0 : fleet->planet_id);
    }
    bool patrol_chase = task_of(next) == WAYPOINT_TASK_PATROL && target_of(next) == WAYPOINT_TARGET_FLEET;
    CALL(remove_waypoint, ARG32(at), 1, !patrol_chase && (fleet->flags & REPEATS) != 0);
    if (fleet->waypoint_count == 1 && has_no_orders(fleet)) tell_owner(fleet, ORDERS_DONE, 0, 0, 0, 0);
  }
  FRAME_LEAVE();
}

static Fp80 ds_double(uint16_t at)
{
  double value;
  memcpy(&value, LINN(at), sizeof value);
  return fp80_from_f64(value);
}

enum { WARP_STARGATE = 11, SAFEST_FAST_WARP = 9 };

/* Can the fleet jump from one planet to another through their stargates without damage? */
static bool can_use_gates(const struct Fleet *fleet, uint32_t from_at, uint32_t to_at, int32_t distance, int16_t loss_at)
{
  enum { NO_GATE = -1 };
  int16_t to_gate = CALLS(planet_stargate, ARG32(to_at)), from_gate = CALLS(planet_stargate, ARG32(from_at));
  for (uint16_t kind = CARGO_IRONIUM; kind <= CARGO_COLONISTS; kind++) {
    if (fleet->cargo[kind] != 0) return false;
  }
  if (to_gate == NO_GATE || from_gate == NO_GATE) return false;
  int16_t heaviest = 0;
  for (uint16_t i = 0; i < SHIP_DESIGNS_PER_PLAYER; i++) {
    if (fleet->ship_count[i] != 0 && (int16_t)fleet_design(fleet, i)->mass > heaviest) heaviest = (int16_t)fleet_design(fleet, i)->mass;
  }
  uint16_t result = CALL16(stargate_jump_loss, (uint16_t)from_gate, (uint16_t)to_gate, (uint16_t)distance, (uint16_t)heaviest, bp_near(loss_at));
  return result == GATE_JUMP_SAFE_OR_HURT && BP_LOCAL(uint16_ua, loss_at) == 0;
}

static bool has_dock(const struct Planet *planet, uint16_t player)
{
  uint16_t design = planet->starbase_low & PLANET_STARBASE_DESIGN_MASK;
  uint16_t hull = FAR_AT(struct ShipDesign, player_starbase_design(player, design))->hull;
  return FAR_AT(struct HullRecord, CALL(hull_by_number, hull))->hold != 0;
}

/* The lowest warp that takes as many years as the given one, or a lower one when the fuel does not last. */
static int16_t saving_warp(uint32_t fleet_at, int16_t warp, int32_t distance)
{
  enum { LOWEST = 2, FUEL_NEEDED = 0 };
  int32_t years = idiv32(idiv32(distance, warp), warp);
  while (warp > LOWEST && idiv32(idiv32(distance, warp - 1), warp - 1) <= years) warp--;
  for (; warp != 0; warp--) {
    int32_t needs = (int32_t)CALL(fleet_range, ARG32(fleet_at), 0, (uint16_t)warp, ARG32((uint32_t)distance), FUEL_NEEDED);
    if ((int32_t)FAR_AT(struct Fleet, fleet_at)->fuel >= needs) break;
  }
  return warp;
}

/* route_fleet_from_planet: send a fleet from a planet to the one that the planet routes its fleets to. It goes through stargates when that is safe,
 * else with a warp that its fuel lasts for; where it can refuel it goes as fast as its range allows.
 * Tag: 16:0x13f8 FUN_1078_13f8, FAR CDECL (fleet: far pointer, planet: far pointer); no result. */
DECOMP(16, 0x13f8, route_fleet_from_planet, FAR_CDECL)
void route_fleet_from_planet(uint32_t fleet_at, uint32_t planet_at)
{
  enum { FRAME = 38, LOSS_AT = -26, DS_NEARLY_ONE = 8324 /* a double */, RANGE_WANTED = 1, FULL_RANGE = -1 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  fleet->waypoint_count = 2;
  FAR_AT(struct ListHeader, fleet->waypoints)->count = 2;
  struct Waypoint *next = FLEET_WAYPOINT(fleet->waypoints, 1);
  uint16_t destination = (uint16_t)((planet->route_target & PLANET_ROUTE_TARGET_MASK) - 1);
  set_task(next, WAYPOINT_TASK_ROUTE);
  set_target(next, WAYPOINT_TARGET_PLANET, destination);
  uint32_t other_at = CALL(planet_by_id, destination);
  const struct Planet *other = FAR_AT(struct Planet, other_at);
  *(uint32_ua *)&next->x = planet_position(destination);
  next->flags |= WAYPOINT_FLAG_1000;
  int16_t warp = CALLS(fleet_best_warp, ARG32(fleet_at), 0);
  uint16_t length = CALL16(distance_between_places, fleet->x, fleet->y, next->x, next->y);
  int32_t distance = fp80_to_i32_ftol(fp80_add(ds_double(length), ds_double(DS_NEARLY_ONE)));
  if (planet->owner == other->owner && (planet->flags & other->flags & PLANET_FLAG_HAS_STARBASE) != 0) {
    if (can_use_gates(fleet, planet_at, other_at, distance, LOSS_AT)) warp = WARP_STARGATE;
    if (warp < SAFEST_FAST_WARP && has_dock(other, fleet->owner)) {
      for (warp = SAFEST_FAST_WARP; warp > 0; warp--) {
        if ((int32_t)CALL(fleet_range, ARG32(fleet_at), 0, (uint16_t)warp, ARG32(FULL_RANGE), RANGE_WANTED) >= distance) break;
      }
      set_warp(next, warp);
    }
  }
  if (warp < WARP_STARGATE && warp != 0) warp = saving_warp(fleet_at, warp, distance);
  set_warp(next, warp);
  FRAME_LEAVE();
}
