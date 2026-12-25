/* Decompiled code segment 27 (NE segment 27, selector 0x00D8): the research dialog and the technology browser, and what research costs.
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg27.c. */
#include <string.h>

#include "src/info.h"
#include "src/pane.h"
#include "src/ui.h"

/* Tables in this code segment. */
enum { LEVEL_COSTS = 1614 /* a dword for each technology level */, BROWSER_KINDS = 1580 /* the PARTS_* categories in the order of the list; the first is not used */, LAST_KIND = 16 };
/* In the data segment. */
enum {
  DS_RESEARCH_PLACE = 3340, DS_BROWSER_PLACE = 3386, /* where the windows were the last time */
  DS_LEVEL = 3346, DS_999999 = 3352, DS_FIELD_AND_LEVEL = 3359 /* %s, Tech Level %d */, DS_100 = 3377, DS_PERCENT = 3381, DS_PERCENT_DRAWN = 3383, DS_99 = 3392, DS_KT = 3395,
  DS_BLEEDING_EDGE = 3398, DS_0 = 3412, DS_MG = 3414 /* %dmg */, DS_NUM_SAMPLE = 3419, DS_STANDARD = 3423, DS_SMART = 3432, DS_NUM = 3438, DS_0_OF_AXIS = 3442,
  DS_BROWSER_CLASS = 476,
  DS_BROWSER_ITEM = 9514,                            /* struct PartQuery: what the browser shows */
  DS_BROWSER_HULL = 9910,                            /* a copy of its hull for the pop-up */
  DS_PERCENT_UP = 10710, DS_PERCENT_DOWN = 10718,    /* the rectangles of the two arrows of the research percentage */
  DS_COMING_ITEMS = 19538, MOST_COMING_ITEMS = 8     /* struct DesignSlot: the list in the research dialog */
};
enum { SLOW_TECH = 2 /* g_game_flags: slower tech advances */, TUTORIAL = 8 /* g_ui_flags_b_maybe */, NO_COST = 0xffffffff /* it cannot be researched */ };
enum { BLACK = 0, DARK_RED = 127, DARK_GREEN = 32512, DARK_BLUE = 8323072, YELLOW = 65535 };
/* Texts of both windows. */
enum { SAME_FIELD = 83, FIELD_NAMES = 84, SHORT_FIELD_NAMES = 91 /* Ener: and so on */, SMALL_LINES = 14 /* above that the texts are bigger than normal */ };

static uint16_t my_row(void) { return (uint16_t)(DS_PLAYERS + g_current_player * sizeof(struct Player)); }
static struct Player *me(void) { return player_row(g_current_player); }
static bool i_have_trait(uint16_t trait) { return CALL16(race_has_trait, my_row(), trait) != 0; }
/* The far pointer to planet n when it belongs to the current player, else 0. */
static uint32_t own_planet(uint16_t n)
{
  const uint32_t at = MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + n * sizeof(struct Planet)));
  return FAR_AT(struct Planet, at)->owner == g_current_player ? at : 0;
}
static int16_t text_line(void) { return (int16_t)g_text_line_height; }
static int16_t line_and_half(void) { return (int16_t)((int16_t)(text_line() * 3) / 2); }
static void tutorial_step(void)
{
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0) CALL(next_tutorial_step);
}
static int16_t print_number(uint16_t value) { return print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, value); }
static void text_out(uint16_t dc, int16_t x, int16_t y, uint16_t text, uint16_t length) { TextOut(dc, x, y, ds_far(text), (int16_t)length); }
/* A text that ends at x. */
static void text_before(uint16_t dc, int16_t x, int16_t y, uint16_t text, uint16_t length) { CALL(draw_text_right, dc, x, y, text, length, 0); }
static void text_around(uint16_t dc, int16_t x, int16_t y, uint16_t text, uint16_t length) { CALL(draw_text_centred, dc, x, y, text, length); }
static void place_control(uint16_t window, uint16_t id, int16_t x, int16_t y, int16_t width, int16_t height, uint16_t flags)
{
  SetWindowPos(GetDlgItem(window, (int16_t)id), 0, x, y, width, height, SWP_NOZORDER | flags);
}
/* Does a WM_CTLCOLOR message come from a static text or from one of the controls first to last? */
static bool has_dialog_color(uint16_t window, uint32_t lParam, uint16_t first, uint16_t last)
{
  for (uint16_t id = first; id <= last; id++)
    if (GetDlgItem(window, (int16_t)id) == FP_OFF(lParam)) return true;
  return FP_SEG(lParam) == CTLCOLOR_STATIC;
}
/* Is a part usable? 0: there is no such part, 1: yes, 0xffff: this player never gets it, else 1 + the level that the current field needs for it. The answer also has its
 * record in the query. */
enum { NO_SUCH_PART = 0, USABLE = 1, NEVER_USABLE = 0xffff };
static uint16_t part_state(uint16_t query) { return CALL16(check_item_usable, query); }

/* ---- what research costs ---- */

/* special_item_missing: is a part one of the twelve that cannot be researched (they come from the mystery trader), and the player does not have it?
 * Tag: 27:0x4af6 FUN_10d0_4af6, FAR CDECL (near pointer to a struct PartQuery); AX = 0 or 1. */
DECOMP(27, 0x4af6, special_item_missing, FAR_CDECL)
uint16_t special_item_missing(uint16_t query)
{
  /* in the order of the bits of Player.special_parts */
  static const struct { uint16_t category; uint8_t item; } specials[] = {
      {PARTS_MECHANICAL, ITEM_MULTI_CARGO_POD}, {PARTS_ELECTRICAL, ITEM_MULTI_FUNCTION_POD}, {PARTS_SHIELDS, ITEM_LANGSTON_SHELL}, {PARTS_ARMOR, ITEM_MEGA_POLY_SHELL},
      {PARTS_ROBOTS, ITEM_ALIEN_MINER}, {PARTS_BOMBS, ITEM_HUSH_A_BOOM}, {PARTS_TORPEDOES, ITEM_ANTI_MATTER_TORPEDO}, {PARTS_BEAMS, ITEM_MULTI_CONTAINED_MUNITION},
      {PARTS_SHIP_HULLS, ITEM_MINI_MORPH}, {PARTS_ENGINES, ITEM_ENIGMA_PULSAR}, {PARTS_PLANETARY, ITEM_GENESIS_DEVICE}, {PARTS_MECHANICAL, ITEM_JUMP_GATE},
  };
  FRAME_ENTER_REGS(0, 2);
  const struct DesignSlot *part = &NEAR_AT(struct PartQuery, query).part;
  bool missing = false;
  for (uint16_t n = 0; g_current_player != NO_PLAYER && n < sizeof specials / sizeof specials[0]; n++)
    if (specials[n].category == part->category && specials[n].item == part->item) missing = (me()->special_parts & 1 << n) == 0;
  FRAME_LEAVE();
  return missing;
}

/* research_level_cost: what a technology level costs: a price for the level, and 10 more for each level that the player has in any field. Fields that are expensive
 * for the race cost 75 percent more, cheap ones half; with slow tech advances everything costs twice as much.
 * Tag: 27:0x1546 FUN_10d0_1546, FAR CDECL (field, level, player); DX:AX. */
DECOMP(27, 0x1546, research_level_cost, FAR_CDECL)
uint32_t research_level_cost(int16_t field, int16_t level, int16_t player)
{
  enum { FRAME = 8, EXPENSIVE = 0, NORMAL = 1, FOR_EACH_LEVEL = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t levels = 0;
  for (uint16_t n = 0; n < TECH_FIELD_COUNT; n++) levels = (int16_t)(levels + player_row((uint16_t)player)->tech_levels[n]);
  uint32_t cost = *FAR_REC(uint32_ua, SEG_SEL(27), (uint16_t)(LEVEL_COSTS + level * (int16_t)sizeof(uint32_t))) + (uint32_t)(int32_t)(int16_t)(levels * FOR_EACH_LEVEL);
  const int16_t price = CALLS(race_attribute, DS_PLAYERS + player * (int16_t)sizeof(struct Player), RACE_ATTR_RESEARCH_COSTS + field);
  if (price <= EXPENSIVE) cost = cost * 2 - (uint32_t)((int32_t)cost >> 2);
  else if (price > NORMAL) cost = (uint32_t)((int32_t)cost / 2);
  if ((g_game_flags & SLOW_TECH) != 0) cost *= 2;
  FRAME_LEAVE();
  return cost;
}
/* The field can be one of the other choices of the list too: then these read what follows, as the original does. */
static int8_t my_level(uint16_t field)
{
  const int8_t *levels = me()->tech_levels;
  return levels[field];
}
static uint32_t cost_of_next_level(uint16_t field) { return CALL(research_level_cost, field, my_level(field) + 1, g_current_player); }
/* What the player has spent already on the next level of a field, in the prices of this game. */
static uint32_t spent_on_field(uint16_t field)
{
  const uint32_ua *progress = me()->tech_progress;
  return progress[field] * ((g_game_flags & SLOW_TECH) != 0 ? 2 : 1);
}

/* research_budget_at_percent: what the current player would spend on research in a year if he gave it a percentage. On a planet with a production queue it is what the
 * queue leaves.
 * Tag: 27:0x492e FUN_10d0_492e, FAR CDECL (percent); DX:AX. */
DECOMP(27, 0x492e, research_budget_at_percent, FAR_CDECL)
uint32_t research_budget_at_percent(uint8_t percent)
{
  enum { FRAME = 22, FOR_RESEARCH_AT = -20, DONE_AT = -22, NO_ITEM = 0xffff };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t total = 0;
  const int8_t old_percent = me()->research_percent;
  me()->research_percent = (int8_t)percent;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const uint32_t at = own_planet(n);
    if (at == 0) continue;
    int16_t resources = CALLS(planet_resources_per_year, ARG32(at), g_current_player);
    const uint32_t queue = FAR_AT(struct Planet, at)->queue;
    if (queue != 0 && FAR_AT(struct ListHeader, queue)->count != 0) {
      CALL(production_simulate_queue, ARG32(at), 0, 0, NO_ITEM, bp_near(FOR_RESEARCH_AT), bp_near(DONE_AT));
      resources = BP_LOCAL(int16_ua, FOR_RESEARCH_AT);
    }
    total += (uint32_t)(int32_t)resources;
  }
  me()->research_percent = old_percent;
  FRAME_LEAVE();
  return total;
}

/* research_cost_to_reach: what the current player still has to spend to reach six technology levels.
 * Tag: 27:0x49ee FUN_10d0_49ee, FAR CDECL (far pointer to the levels); DX:AX = the cost, -1 when a level is above the highest. */
DECOMP(27, 0x49ee, research_cost_to_reach, FAR_CDECL)
uint32_t research_cost_to_reach(uint32_t target_levels)
{
  enum { FRAME = 24 };
  FRAME_ENTER_REGS(FRAME, 2);
  const int8_t *target = FAR_AT(int8_t, target_levels);
  int8_t *levels = me()->tech_levels, old_levels[TECH_FIELD_COUNT];
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    if (target[field] <= TECH_LEVEL_MAX) continue;
    FRAME_LEAVE();
    return NO_COST;
  }
  uint32_t total = 0;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    old_levels[field] = levels[field];
    if (target[field] <= levels[field]) continue;
    uint32_t cost = 0 - spent_on_field(field);
    for (; levels[field] < target[field]; levels[field]++) cost += cost_of_next_level(field); /* each level makes the next ones dearer */
    if ((int32_t)cost > 0) total += cost;
  }
  memcpy(levels, old_levels, sizeof old_levels);
  FRAME_LEAVE();
  return total;
}

/* ---- the research dialog ---- */

enum {
  FIRST_FIELD_BUTTON = 1073, LAST_FIELD_BUTTON = 1078, NEXT_FIELD_COMBO = 1083, RESEARCH_HELP = 118, /* controls */
  NEXT_SAME = 6, NEXT_LOWEST = 7 /* the field to research next, besides the fields; in the list the first comes before the fields */
};
/* What paint_research_dialog draws. In the low byte the left half, in the high byte the right one. */
enum {
  PAINT_STATUS = 3, PAINT_LATER = 4 /* only ask for a new painting of what depends on the field */, PAINT_LEFT = 15,
  PAINT_COST = 768, PAINT_COST_NUMBERS = 512, PAINT_ALLOCATION = 1024, PAINT_INCOME = 2048, PAINT_SPENT = 4096, PAINT_PERCENT_LABEL = 8192, PAINT_PERCENT = 16384, PAINT_ALL = 0xffff
};
enum { CURRENT_TEXT = 440, FIELD_OF_STUDY_TEXT = 441, BUDGET_SAMPLE_TEXT = 894, YOUR_RACE_HAS_TEXT = 1275, NAME_MARGIN = 13, NO_NOTES = -1 };

/* research_dialog_click: a click in the research dialog: on the arrows of the percentage (it repeats; with Shift in steps of 10), on a coming item, or on the notes about
 * the race; the last two show a pop-up.
 * Tag: 27:0x134c FUN_10d0_134c, FAR CDECL (window, x, y, keys); AX = 1 when it hit something. */
DECOMP(27, 0x134c, research_dialog_click, FAR_CDECL)
uint16_t research_dialog_click(uint16_t hwnd, int16_t x, int16_t y, uint16_t modifiers)
{
  enum { FRAME = 44, BUTTON_AT = -42, CLIENT_AT = -18, REPEAT_AFTER = 80, NOTE_LINES = 3, GENERALIZED_HELP = 320, BLEEDING_EDGE_HELP = 328 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint32_t point = (uint32_t)(uint16_t)y << 16 | (uint16_t)x;
  const bool up = PtInRect(ds_far(DS_PERCENT_UP), point) != 0;
  if (up || PtInRect(ds_far(DS_PERCENT_DOWN), point) != 0) {
    GetClientRect(hwnd, bp_far(CLIENT_AT));
    CALL(init_button, bp_near(BUTTON_AT), hwnd, 0, up ? DS_PERCENT_UP : DS_PERCENT_DOWN, BUTTON_NO_SHAFT | BUTTON_FLAT | (up ? BUTTON_UP : BUTTON_DOWN), REPEAT_AFTER, 0, 0, 0);
    const int16_t step = (int16_t)((up ? 1 : -1) * ((modifiers & MK_SHIFT) != 0 ? 10 : 1));
    while (CALL16(track_button, bp_near(BUTTON_AT)) != 0) {
      int16_t percent = (int16_t)(g_research_percent_edited + step);
      if (percent < 0) percent = 0;
      if (percent > 100) percent = 100;
      if ((uint16_t)percent == g_research_percent_edited) continue;
      g_research_percent_edited = (uint16_t)percent;
      g_research_budget = CALL(research_budget_at_percent, ARG32((uint32_t)percent));
      CALL(paint_research_dialog, hwnd, BP_LOCAL(struct PushButton, BUTTON_AT).dc, bp_near(CLIENT_AT), PAINT_PERCENT | PAINT_COST_NUMBERS);
    }
    FRAME_LEAVE();
    return 1;
  }
  const int16_t line = text_line(), list_top = (int16_t)g_dialog_list_y, notes_top = (int16_t)g_research_notes_top;
  if (y >= list_top && y < (int16_t)((int16_t)g_research_item_count * line + list_top) && x >= NAME_MARGIN && x <= (int16_t)(g_research_right_x - NAME_MARGIN)) {
    *(struct DesignSlot *)&INFO_WORD(INFO_ID) = (&NEAR_AT(struct DesignSlot, DS_COMING_ITEMS))[(int16_t)(y - list_top) / line];
    part_state(DS_INFO + INFO_ID);
    INFO_WORD(INFO_KIND) = INFO_KIND_TECH_ITEM;
  } else {
    if (notes_top == NO_NOTES || y < notes_top || y >= (int16_t)(line * NOTE_LINES + notes_top) || x <= (int16_t)g_research_right_x) {
      FRAME_LEAVE();
      return 0;
    }
    uint16_t help = BLEEDING_EDGE_HELP;
    if (i_have_trait(RACE_TRAIT_GENERALIZED_RESEARCH) && ((int16_t)(line_and_half() + notes_top) > y || !i_have_trait(RACE_TRAIT_BLEEDING_EDGE))) help = GENERALIZED_HELP;
    INFO_WORD(INFO_ARG_4) = game_text(help);
    INFO_WORD(INFO_ID) = g_research_right_width;
    INFO_WORD(INFO_KIND) = INFO_KIND_TEXT;
  }
  CALL(show_info_popup, hwnd, x, y);
  FRAME_LEAVE();
  return 1;
}

/* Stack slots of RESEARCHDLG. */
enum { RESEARCH_PAINT_AT = -64, RESEARCH_WINDOW_AT = -32, RESEARCH_CLIENT_AT = -24, RESEARCH_ORDER_AT = -10, RESEARCH_MOUSE_AT = -4 };

/* Set up the research dialog: the size of everything depends on the font. */
static void init_research_dialog(uint16_t window)
{
  enum { BUTTON_MARK = 64, LIST_ENTRIES = 8, FIRST_LABEL = 76, LAST_LABEL = 81, RIGHT_MARGIN = 48, MIDDLE_MARGIN = 40, BUTTON_WIDTH = 70, CLOSE_LEFT = 152, HELP_LEFT = 76, RIGHT_LINES = 10 };
  g_research_percent_edited = (uint16_t)(int16_t)me()->research_percent;
  g_dialog_choice = me()->research_fields & RESEARCH_NOW_MASK;
  CheckRadioButton(window, FIRST_FIELD_BUTTON, LAST_FIELD_BUTTON, (int16_t)(g_dialog_choice + FIRST_FIELD_BUTTON));
  const uint16_t dc = GetDC(window), old_font = SelectObject(dc, g_font_arial_bold_8pt);
  const int16_t current_width = text_width(dc, game_text(CURRENT_TEXT), 7), line = text_line(), row = line_and_half();
  g_research_radio_width = 0;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    const int16_t width = text_width(dc, DS_TEXT_BUFFER, load_value((uint16_t)(FIELD_NAMES + field)));
    if ((int16_t)g_research_radio_width < width) g_research_radio_width = (uint16_t)width;
    const uint16_t button = GetDlgItem(window, (int16_t)(FIRST_FIELD_BUTTON + field));
    SetWindowText(button, ds_far(DS_TEXT_BUFFER));
    SendMessage(button, WM_SETFONT, g_font_arial_bold_8pt, 0);
  }
  g_research_radio_width = (uint16_t)(g_research_radio_width + BUTTON_MARK);
  int16_t y = (int16_t)(line * 4 - (line >> 1) + 1);
  for (uint16_t id = FIRST_FIELD_BUTTON; id <= LAST_FIELD_BUTTON; id++) {
    place_control(window, id, 16, y, (int16_t)g_research_radio_width, row, SWP_SHOWWINDOW);
    y = (int16_t)(y + row);
  }
  const uint16_t combo = GetDlgItem(window, NEXT_FIELD_COMBO);
  for (uint16_t n = 0; n < LIST_ENTRIES; n++) SendMessage(combo, CB_ADDSTRING, 0, ds_far(game_text((uint16_t)(SAME_FIELD + n))));
  const int16_t next = (int16_t)((int8_t)me()->research_fields >> RESEARCH_NEXT_SHIFT);
  SendMessage(combo, CB_SETCURSEL, (uint16_t)(next == NEXT_SAME ? 0 : next < NEXT_SAME ? next + 1 : next), 0);
  g_research_right_x = (uint16_t)(current_width + g_research_radio_width + MIDDLE_MARGIN);
  g_research_label_width = 0;
  for (uint16_t label = FIRST_LABEL; label <= LAST_LABEL; label++) {
    const int16_t width = text_width(dc, DS_TEXT_BUFFER, load_value(label));
    if ((int16_t)g_research_label_width < width) g_research_label_width = (uint16_t)width;
  }
  g_research_right_width = (uint16_t)(g_research_label_width + text_width(dc, game_text(BUDGET_SAMPLE_TEXT), 7) + RIGHT_MARGIN);
  y = (int16_t)(y + line * RIGHT_LINES);
  const int16_t right = (int16_t)(g_research_right_width + g_research_right_x);
  place_control(window, IDCANCEL, (int16_t)(right - CLOSE_LEFT), (int16_t)(y - row - 8), BUTTON_WIDTH, row, SWP_SHOWWINDOW);
  place_control(window, RESEARCH_HELP, (int16_t)(right - HELP_LEFT), (int16_t)(y - row - 8), BUTTON_WIDTH, row, SWP_SHOWWINDOW);
  GetWindowRect(window, bp_far(RESEARCH_WINDOW_AT));
  GetClientRect(window, bp_far(RESEARCH_CLIENT_AT));
  const RectUA *outer = &BP_LOCAL(RectUA, RESEARCH_WINDOW_AT), *client = &BP_LOCAL(RectUA, RESEARCH_CLIENT_AT);
  SetWindowPos(window, 0, 0, 0, (int16_t)(outer->right - outer->left - client->right + right), (int16_t)(outer->bottom - outer->top - client->bottom + y), SWP_NOMOVE | SWP_NOZORDER);
  CALL(window_place, window, DS_RESEARCH_PLACE, 1);
  SelectObject(dc, old_font);
  ReleaseDC(window, dc);
  g_all_planets_resources = 0;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const uint32_t at = own_planet(n);
    if (at != 0) g_all_planets_resources += (uint32_t)(int32_t)CALLS(planet_resources_per_year, ARG32(at), g_current_player);
  }
  g_research_budget = CALL(research_budget_at_percent, ARG32((uint32_t)(int16_t)g_research_percent_edited));
  tutorial_step();
}

/* Keep what the player chose; true = it is something new. */
static bool save_research(uint16_t window)
{
  enum { TUTORIAL_RESEARCH = 4 };
  struct Player *player = me();
  int16_t next = (int16_t)SendMessage(GetDlgItem(window, NEXT_FIELD_COMBO), CB_GETCURSEL, 0, 0);
  if (next == 0) next = NEXT_SAME;
  else if (next <= NEXT_SAME) next--;
  if ((player->research_fields & RESEARCH_NOW_MASK) == g_dialog_choice && (int8_t)player->research_fields >> RESEARCH_NEXT_SHIFT == next &&
      player->research_percent == (int16_t)g_research_percent_edited)
    return false;
  player->research_percent = (int8_t)g_research_percent_edited;
  player->research_fields = (uint8_t)(next << RESEARCH_NEXT_SHIFT | ((uint8_t)g_dialog_choice & RESEARCH_NOW_MASK));
  BP_LOCAL(uint16_ua, RESEARCH_ORDER_AT) = (uint16_t)((player->research_fields << 8) + g_research_percent_edited);
  CALL(log_order, LOG_RESEARCH, sizeof(uint16_t), bp_near(RESEARCH_ORDER_AT));
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0 && g_current_player == 0) {
    g_tutorial_flags |= TUTORIAL_RESEARCH;
    CALL(next_tutorial_step);
  }
  return true;
}
static uint16_t research_command(uint16_t window, uint16_t id, uint16_t notification)
{
  enum { HELP_CONTEXT = 1, RESEARCH_TOPIC = 1070 };
  if (notification == 0 && id >= FIRST_FIELD_BUTTON && id <= LAST_FIELD_BUTTON) {
    if (IsDlgButtonChecked(window, (int16_t)id) == 0) return 0;
    g_dialog_choice = (uint16_t)(id - FIRST_FIELD_BUTTON);
    GetClientRect(window, bp_far(RESEARCH_CLIENT_AT));
    CALL(paint_research_dialog, window, 0, bp_near(RESEARCH_CLIENT_AT), PAINT_LATER);
    return 0;
  }
  if (id == IDCANCEL) {
    const bool changed = save_research(window);
    CALL(window_place, window, DS_RESEARCH_PLACE, 0);
    EndDialog(window, changed);
    g_research_percent_edited = 0xffff;
    tutorial_step();
    return 1;
  }
  if (id != RESEARCH_HELP) return 0;
  WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, RESEARCH_TOPIC);
  return 1;
}
/* Is the mouse over something that has a pop-up? */
static bool over_research_help(int16_t x, int16_t y)
{
  const int16_t right_x = (int16_t)g_research_right_x, list_top = (int16_t)g_dialog_list_y, notes_top = (int16_t)g_research_notes_top;
  if (x >= NAME_MARGIN && x < (int16_t)(right_x - NAME_MARGIN + 1) && y >= list_top && y < (int16_t)((int16_t)g_research_item_count * text_line() + list_top)) return true;
  return notes_top != NO_NOTES && y >= notes_top && y < (int16_t)(2 * text_line() + notes_top) && x > right_x;
}

/* RESEARCHDLG: the dialog where the player chooses the field of research, the next one, and the share of the resources.
 * Tag: 27:0x0000 (its export name), FAR PASCAL (window, message, wParam, lParam); AX. WM_SETCURSOR away from the pop-up places runs into the code for WM_COMMAND. */
DECOMP(27, 0x0000, RESEARCHDLG, FAR_PASCAL)
uint16_t RESEARCHDLG(uint16_t hwnd, uint16_t msg, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 66 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t result = 0;
  switch (msg) {
    case WM_PAINT: {
      const uint16_t dc = BeginPaint(hwnd, bp_far(RESEARCH_PAINT_AT));
      GetClientRect(hwnd, bp_far(RESEARCH_CLIENT_AT));
      CALL(paint_research_dialog, hwnd, dc, bp_near(RESEARCH_CLIENT_AT), PAINT_ALL);
      EndPaint(hwnd, bp_far(RESEARCH_PAINT_AT));
      result = 1;
      break;
    }
    case WM_ERASEBKGND:
      GetClientRect(hwnd, bp_far(RESEARCH_CLIENT_AT));
      FillRect(wParam, bp_far(RESEARCH_CLIENT_AT), g_brush_btnface);
      result = 1;
      break;
    case WM_CTLCOLOR:
      if (!has_dialog_color(hwnd, lParam, FIRST_FIELD_BUTTON, LAST_FIELD_BUTTON)) break;
      SetBkColor(wParam, g_color_btnface);
      result = g_brush_btnface;
      break;
    case WM_SETCURSOR: {
      const PointUA *mouse = &BP_LOCAL(PointUA, RESEARCH_MOUSE_AT);
      GetCursorPos(bp_far(RESEARCH_MOUSE_AT));
      ScreenToClient(hwnd, bp_far(RESEARCH_MOUSE_AT));
      if (over_research_help(mouse->x, mouse->y)) {
        SetCursor(g_cursor_info_panel);
        result = 1;
        break;
      }
    }
      __attribute__((fallthrough));
    case WM_COMMAND: result = research_command(hwnd, wParam, FP_SEG(lParam)); break;
    case WM_INITDIALOG:
      init_research_dialog(hwnd);
      result = 1;
      break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: result = CALL16(research_dialog_click, hwnd, ARG32(lParam), wParam); break;
    default: break;
  }
  FRAME_LEAVE();
  return result;
}

/* ---- 27:0x06ba paint_research_dialog ---- */

enum { NAME_AT = -80, COMBO_AT = -50, ITEM_AT = -42, BOX_AT = -34 };
#define BOX BP_LOCAL(RectUA, BOX_AT) /* where the next line goes, and the ends of the box */

static void move_down(int16_t pixels) { BOX.top = (int16_t)(BOX.top + pixels); }
/* The edge of a box, and its title on it. */
static void draw_titled_box(uint16_t dc, uint16_t title)
{
  CALL(draw_edge, dc, bp_near(BOX_AT), -1);
  const uint16_t length = load_value(title);
  text_out(dc, (int16_t)(BOX.left + 8), (int16_t)(BOX.top - (text_line() >> 1)), DS_TEXT_BUFFER, length);
}
/* Let Windows ask for a new painting of the inside of a box. */
static void paint_box_later(uint16_t window)
{
  CALL(inflate_rect, bp_near(BOX_AT), -6, -(text_line() >> 1));
  move_down((int16_t)(text_line() >> 1));
  InvalidateRect(window, bp_far(BOX_AT), 1);
}
static void draw_label(uint16_t dc, int16_t x, uint16_t number) { text_before(dc, x, BOX.top, game_text(number), 0); }

/* The box with the levels of the player. */
static void draw_technology_status(uint16_t dc, int16_t current_width)
{
  enum { TITLE = 68 };
  const int16_t line = text_line();
  draw_titled_box(dc, TITLE);
  move_down((int16_t)(line >> 1));
  text_at(dc, (int16_t)(BOX.right - current_width - 8), BOX.top, CURRENT_TEXT, 7);
  move_down(line);
  text_at(dc, (int16_t)(BOX.left + 26), BOX.top, FIELD_OF_STUDY_TEXT, 14);
  const int16_t level_x = (int16_t)(BOX.right - (current_width >> 1) - 8);
  text_around(dc, level_x, BOX.top, DS_LEVEL, 5);
  PatBlt(dc, (int16_t)(BOX.left + 8), (int16_t)(BOX.top + line), (int16_t)(BOX.right - BOX.left - 16), 1, BLACKNESS);
  move_down((int16_t)((line >> 2) + line + 2));
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    text_around(dc, level_x, BOX.top, DS_TEXT_BUFFER, (uint16_t)print_number((uint16_t)(int16_t)me()->tech_levels[field]));
    move_down(line_and_half());
  }
}
/* The box with the parts that the field that is shown brings: green when it takes one more level, blue up to 4. */
static void draw_coming_items(uint16_t dc)
{
  enum { TITLE = 69, FAR_AWAY = 9 };
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, ITEM_AT);
  struct Player *player = me();
  const int16_t line = text_line();
  draw_titled_box(dc, TITLE);
  const uint8_t field_now = player->research_fields & RESEARCH_NOW_MASK;
  g_research_item_count = 0;
  g_dialog_list_y = (uint16_t)(BOX.top + line);
  bool full = false;
  for (int16_t levels = 1; levels <= FAR_AWAY && !full; levels++) {
    SetTextColor(dc, levels == 1 ? DARK_GREEN : levels <= 4 ? DARK_BLUE : BLACK);
    player->research_fields = (uint8_t)((player->research_fields & ~RESEARCH_NOW_MASK) | g_dialog_choice);
    for (uint16_t category = PARTS_ENGINES; category != 0 && !full; category = (uint16_t)(category << 1)) {
      query->part.category = category;
      for (uint16_t item = 0;; item++) {
        query->part.item = (uint8_t)item;
        const uint16_t state = part_state(bp_near(ITEM_AT));
        if (state == NO_SUCH_PART) break;
        /* with total terraforming nobody needs the terraforming for one axis */
        if (query->part.category == PARTS_TERRAFORMING && i_have_trait(RACE_TRAIT_TOTAL_TERRAFORMING) && (query->part.item == 8 || query->part.item == 12 || query->part.item == 16)) break;
        const int16_t needs = (int16_t)(state - 1);
        if (needs < levels || needs > (levels == FAR_AWAY ? TECH_LEVEL_MAX : levels)) continue;
        move_down(line);
        if ((int16_t)(BOX.top + line) > BOX.bottom) {
          full = true;
          break;
        }
        copy_value(query->record + offsetof(struct PartData, name));
        text_out(dc, (int16_t)(BOX.left + 8), BOX.top, DS_TEXT_BUFFER, (uint16_t)strlen(LINN(DS_TEXT_BUFFER)));
        if ((int16_t)g_research_item_count < MOST_COMING_ITEMS) (&NEAR_AT(struct DesignSlot, DS_COMING_ITEMS))[g_research_item_count++] = query->part;
      }
    }
  }
  player->research_fields = (uint8_t)((player->research_fields & ~RESEARCH_NOW_MASK) | field_now);
  SetTextColor(dc, BLACK);
}
/* The box about the field that is shown: its next level, what that costs, and how long it takes. */
static void draw_current_research(uint16_t window, uint16_t dc, bool numbers_only, int16_t value_x, int16_t sample_width)
{
  enum { TITLE = 70, NEEDED = 76, TIME_LEFT = 77, NEXT_FIELD = 82, MAXED_OUT = 825, NEVER = 826, YEARS = 827, COMBO_LEFT = 60, COMBO_LINES = 9 };
  const int16_t line = text_line();
  uint32_t cost = NO_COST;
  if (my_level(g_dialog_choice) < TECH_LEVEL_MAX) {
    cost = cost_of_next_level(g_dialog_choice) - spent_on_field(g_dialog_choice);
    if ((int32_t)cost < 0) cost = 0;
  }
  if (numbers_only) {
    move_down((int16_t)(2 * line_and_half() + line));
    const uint16_t old_brush = SelectObject(dc, g_brush_btnface);
    fill_box(dc, value_x, BOX.top, sample_width, line);
    SelectObject(dc, old_brush);
  } else {
    draw_titled_box(dc, TITLE);
    move_down(line);
    CALL(load_string_near, g_dialog_choice + FIELD_NAMES, bp_near(NAME_AT));
    push16((uint16_t)(my_level(g_dialog_choice) + 1));
    push32(bp_far(NAME_AT));
    const int16_t length = _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(DS_FIELD_AND_LEVEL), MK_FP(rt_ss, rt_sp));
    drop_words(3);
    text_before(dc, value_x, BOX.top, DS_TEXT_BUFFER, (uint16_t)length);
    move_down(line_and_half());
    draw_label(dc, value_x, NEEDED);
    const uint16_t written = (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), g_fmt_long, cost);
    if (cost == NO_COST) text_at(dc, value_x, BOX.top, MAXED_OUT, 9);
    else text_out(dc, value_x, BOX.top, DS_TEXT_BUFFER, written);
    move_down(line_and_half());
    draw_label(dc, value_x, TIME_LEFT);
  }
  if (cost == NO_COST) {
    text_at(dc, value_x, BOX.top, MAXED_OUT, 9);
  } else if (cost != 0 && g_research_budget == 0) {
    text_at(dc, value_x, BOX.top, NEVER, 12);
  } else {
    uint32_t years = 1;
    if (cost != 0) {
      int32_t budget = (int32_t)g_research_budget; /* with generalized research half of it goes to the other fields */
      if (i_have_trait(RACE_TRAIT_GENERALIZED_RESEARCH)) budget -= budget >> 1;
      years = (uint32_t)idiv32((int32_t)((uint32_t)budget + cost - 1), budget);
    }
    const uint16_t format = game_text(YEARS);
    push16(years == 1 ? ' ' : 's');
    const int16_t length = print_long(ds_far(DS_TEXT_BUFFER), format, years);
    drop_words(1);
    text_out(dc, value_x, BOX.top, DS_TEXT_BUFFER, (uint16_t)length);
  }
  text_before(dc, (int16_t)(value_x - COMBO_LEFT), (int16_t)(BOX.top + line + 5), game_text(NEXT_FIELD), 0);
  GetClientRect(GetDlgItem(window, NEXT_FIELD_COMBO), bp_far(COMBO_AT));
  MapWindowPoints(GetDlgItem(window, NEXT_FIELD_COMBO), window, bp_far(COMBO_AT), 2);
  if ((int16_t)(value_x - BP_LOCAL(RectUA, COMBO_AT).left) != COMBO_LEFT)
    place_control(window, NEXT_FIELD_COMBO, (int16_t)(value_x - COMBO_LEFT), (int16_t)(BOX.top + line + 2), (int16_t)(BOX.right - value_x + 50), (int16_t)(line * COMBO_LINES), SWP_NOREDRAW);
}
/* A number in the box about the resources. */
static void draw_amount(uint16_t dc, int16_t x, uint32_t amount, int16_t clear)
{
  const int16_t length = print_long(ds_far(DS_TEXT_BUFFER), g_fmt_long, amount);
  CALL(draw_text_right, dc, x, BOX.top, DS_TEXT_BUFFER, length, clear);
}
static void draw_percent_buttons(uint16_t dc, int16_t x)
{
  enum { WIDTH = 15 };
  const int16_t left = (int16_t)(text_width(dc, DS_PERCENT, 1) + x + 4);
  text_out(dc, x, BOX.top, DS_PERCENT_DRAWN, 1);
  RectUA *up = &NEAR_AT(RectUA, DS_PERCENT_UP);
  *up = (RECT16){left, (int16_t)(BOX.top - 4), (int16_t)(left + WIDTH), (int16_t)((text_line() >> 1) + BOX.top + 1)};
  NEAR_AT(RectUA, DS_PERCENT_DOWN) = *up;
  OffsetRect(ds_far(DS_PERCENT_DOWN), 0, (int16_t)(up->bottom - up->top - 1));
  CALL(draw_button, dc, DS_PERCENT_UP, BUTTON_NO_SHAFT | BUTTON_FLAT | BUTTON_UP, 0, 0);
  CALL(draw_button, dc, DS_PERCENT_DOWN, BUTTON_NO_SHAFT | BUTTON_FLAT | BUTTON_DOWN, 0, 0);
}
/* The box about the resources: those of all planets, what research got and gets. */
static void draw_allocation(uint16_t dc, uint16_t what, int16_t value_x, int16_t sample_width)
{
  enum { TITLE = 71, INCOME = 78, SPENT_LAST_YEAR = 79, BUDGETED = 80, NEXT_BUDGET = 81 };
  const int16_t numbers_x = (int16_t)(value_x + sample_width);
  const bool numbers_only = (what & PAINT_PERCENT) != 0 && (what & PAINT_LEFT) == 0;
  if ((what & PAINT_ALLOCATION) != 0) draw_titled_box(dc, TITLE);
  move_down(text_line());
  if ((what & PAINT_INCOME) != 0) {
    draw_label(dc, value_x, INCOME);
    draw_amount(dc, numbers_x, g_all_planets_resources, 0);
  }
  move_down(line_and_half());
  if ((what & PAINT_SPENT) != 0) {
    draw_label(dc, value_x, SPENT_LAST_YEAR);
    draw_amount(dc, numbers_x, me()->research_last_year_maybe, 0);
  }
  move_down(line_and_half());
  int16_t clear = 0;
  if ((what & PAINT_PERCENT_LABEL) != 0) draw_label(dc, value_x, BUDGETED);
  else if (numbers_only) clear = text_width(dc, DS_100, 3);
  const int16_t length = print_number(g_research_percent_edited);
  CALL(draw_text_right, dc, numbers_x, BOX.top, DS_TEXT_BUFFER, length, clear);
  if (!numbers_only) draw_percent_buttons(dc, numbers_x);
  move_down(line_and_half());
  if (!numbers_only) draw_label(dc, value_x, NEXT_BUDGET);
  draw_amount(dc, numbers_x, g_research_budget, sample_width);
}
/* "Your race has ..." for the two traits that matter for research. */
static void draw_race_notes(uint16_t dc)
{
  static const struct { uint16_t trait, text; } notes[] = {{RACE_TRAIT_GENERALIZED_RESEARCH, 306}, {RACE_TRAIT_BLEEDING_EDGE, 314}};
  g_research_notes_top = (uint16_t)NO_NOTES;
  if (!i_have_trait(RACE_TRAIT_GENERALIZED_RESEARCH) && !i_have_trait(RACE_TRAIT_BLEEDING_EDGE)) return;
  const int16_t length = (int16_t)CALL16(load_string_near, YOUR_RACE_HAS_TEXT, bp_near(NAME_AT));
  use_bold(dc);
  BOX.left = (int16_t)(g_research_right_x + 8);
  move_down((int16_t)(text_line() * 3));
  g_research_notes_top = (uint16_t)BOX.top;
  const int16_t width = (int16_t)GetTextExtent(dc, bp_far(NAME_AT), length);
  for (uint16_t n = 0; n < 2; n++) {
    if (!i_have_trait(notes[n].trait)) continue;
    TextOut(dc, BOX.left, BOX.top, bp_far(NAME_AT), length);
    text_out(dc, (int16_t)(BOX.left + width), BOX.top, DS_TEXT_BUFFER, load_value(notes[n].text));
    move_down((int16_t)(text_line() + 2));
  }
}

/* paint_research_dialog: draw the research dialog, or a part of it: on the left the levels of the player and the parts that will come, on the right the cost of the next
 * level and the resources.
 * Tag: 27:0x06ba FUN_10d0_06ba, FAR CDECL (window, device context or 0, near pointer to the client rectangle, PAINT_*); no result. */
DECOMP(27, 0x06ba, paint_research_dialog, FAR_CDECL)
void paint_research_dialog(uint16_t hwnd, uint16_t hdc, uint16_t clip_rect, uint16_t what)
{
  enum { FRAME = 82, LEFT_LINES = 13, RIGHT_LINES = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t dc = hdc != 0 ? hdc : GetDC(hwnd);
  const int16_t line = text_line(), right_x = (int16_t)g_research_right_x;
  const uint16_t old_font = SelectObject(dc, g_font_arial_bold_8pt);
  const uint32_t old_color = SetTextColor(dc, BLACK), old_background = SetBkColor(dc, g_color_btnface);
  const bool later = (what & PAINT_LATER) != 0 && (what & PAINT_STATUS) == 0;
  if ((uint8_t)what != 0) {
    const int16_t current_width = text_width(dc, game_text(CURRENT_TEXT), 7);
    SetRect(bp_far(BOX_AT), 8, line, (int16_t)(right_x - 8), (int16_t)(LEFT_LINES * line));
    if ((what & PAINT_STATUS) != 0) draw_technology_status(dc, current_width);
    SetRect(bp_far(BOX_AT), 8, (int16_t)(line_and_half() + BOX.bottom), (int16_t)(right_x - 8), (int16_t)(NEAR_AT(RectUA, clip_rect).bottom - 8));
    if (later) paint_box_later(hwnd);
    else draw_coming_items(dc);
  }
  SetRect(bp_far(BOX_AT), (int16_t)(right_x + 8), line, (int16_t)(g_research_right_width + right_x - 8), (int16_t)(line * RIGHT_LINES));
  const int16_t value_x = (int16_t)(BOX.left + g_research_label_width + 8), sample_width = text_width(dc, DS_999999, 6);
  if (later) {
    paint_box_later(hwnd);
  } else {
    if ((what & PAINT_COST) != 0) draw_current_research(hwnd, dc, (what & PAINT_COST_NUMBERS) != 0 && (what & PAINT_LEFT) == 0, value_x, sample_width);
    BOX.top = (int16_t)(line_and_half() + BOX.bottom);
    BOX.bottom = (int16_t)(line * RIGHT_LINES + BOX.top);
    draw_allocation(dc, what, value_x, sample_width);
    draw_race_notes(dc);
  }
  SetBkColor(dc, old_background);
  SetTextColor(dc, old_color);
  SelectObject(dc, old_font);
  if (hdc == 0) ReleaseDC(hwnd, dc);
  FRAME_LEAVE();
}

/* ---- the technology browser ---- */

enum { ONLY_USABLE = 266 /* a check box */, KIND_COMBO = 267, PREVIOUS_ITEM = 1070, NEXT_ITEM = 1071 }; /* controls */
static struct PartQuery *browser_item(void) { return &NEAR_AT(struct PartQuery, DS_BROWSER_ITEM); }
static uint16_t kind_at(uint16_t place) { return *FAR_REC(uint16_ua, SEG_SEL(27), (uint16_t)(BROWSER_KINDS + place * sizeof(uint16_t))); }
static void repaint_browser_panel(void) { InvalidateRect(g_browser_panel, 0, 1); }

static void forget_browser(uint16_t window)
{
  enum { HELP_MENU = 5, BROWSER_COMMAND = 256 };
  CALL(window_place, window, DS_BROWSER_PLACE, 0);
  g_hwnd_modeless_dialog = 0;
  g_browser_shows_item = 0;
  CheckMenuItem(CALL16(get_main_submenu, g_main_window, HELP_MENU), BROWSER_COMMAND, 0);
}
/* Another kind was picked from the list: show its first part, or the first one that the player can use. */
static void show_first_of_kind(uint16_t window)
{
  const bool only_usable = IsDlgButtonChecked(window, ONLY_USABLE) != 0;
  const int32_t chosen = (int32_t)SendMessage(GetDlgItem(window, KIND_COMBO), CB_GETCURSEL, 0, 0);
  if (chosen < 0) return;
  struct PartQuery *shown = browser_item();
  shown->part.category = kind_at(chosen == 0 ? 1 : (uint16_t)chosen);
  shown->part.item = 0;
  for (;;) {
    const uint16_t state = part_state(DS_BROWSER_ITEM);
    if (state == NO_SUCH_PART) shown->record = 0;
    if (state == NO_SUCH_PART || state == USABLE || !only_usable) break;
    shown->part.item++;
  }
  repaint_browser_panel();
}
/* Go to the next or the previous part that may be shown, of one kind or of all kinds. */
static void step_browser(uint16_t window, bool forward)
{
  enum { MOST_TRIES = 350, FAR_BACK = 100 }; /* an item above that: it went back over the first one */
  struct PartQuery *shown = browser_item();
  const uint8_t first_item = shown->part.item;
  const bool all_kinds = SendMessage(GetDlgItem(window, KIND_COMBO), CB_GETCURSEL, 0, 0) == 0;
  uint16_t first_kind = 0;
  while (first_kind <= LAST_KIND && kind_at(first_kind) != shown->part.category) first_kind++;
  const bool only_usable = IsDlgButtonChecked(window, ONLY_USABLE) != 0;
  uint16_t kind = first_kind, state = NO_SUCH_PART, tries = 0;
  bool step = true;
  for (;;) {
    if (step) {
      shown->part.item = (uint8_t)(shown->part.item + (forward ? 1 : -1));
      if (shown->part.item == first_item && !all_kinds) break;
    }
    if (tries++ > MOST_TRIES) {
      shown->record = 0;
      repaint_browser_panel();
      return;
    }
    state = part_state(DS_BROWSER_ITEM);
    step = true;
    if (state != NO_SUCH_PART) {
      if (state == USABLE || (!only_usable && (state != NEVER_USABLE || CALL16(special_item_missing, DS_BROWSER_ITEM) == 0))) break;
    } else if (forward) {
      if (all_kinds) {
        kind = kind >= LAST_KIND ? 1 : kind + 1;
        shown->part.category = kind_at(kind);
      } else if (shown->part.item == 0) {
        shown->record = 0;
        break;
      }
      shown->part.item = 0;
      step = false;
    } else if (shown->part.item == 0 && !all_kinds) {
      shown->record = 0;
      break;
    } else if (all_kinds && shown->part.item > FAR_BACK) {
      kind = kind <= 1 ? LAST_KIND : kind - 1;
      shown->part.category = kind_at(kind);
      shown->part.item = FAR_BACK;
      step = false;
    }
  }
  if (shown->part.item == first_item && kind == first_kind) {
    if (state == USABLE || !only_usable || part_state(DS_BROWSER_ITEM) == USABLE) return;
    shown->record = 0;
  }
  repaint_browser_panel();
}
static uint16_t browser_command(uint16_t window, uint16_t id, uint16_t notification)
{
  if (id == IDCANCEL) {
    forget_browser(window);
    EndDialog(window, 1);
    tutorial_step();
    return 1;
  }
  if (id == KIND_COMBO && notification == CBN_SELCHANGE) show_first_of_kind(window);
  if (id == NEXT_ITEM || id == PREVIOUS_ITEM) step_browser(window, id == NEXT_ITEM);
  return 0;
}
static void init_browser(uint16_t window)
{
  enum {
    SM_CYCAPTION = 4, SM_CXDLGFRAME = 7, SM_CYDLGFRAME = 8, HALF_WIDTH = 179, HEIGHT = 103, EXTRA_WIDTH = 40, PANEL_WIDTH = 344, PANEL_HEIGHT = 78, RIGHT_EDGE = 350, COMBO_HALF = 166, COMBO_LINES = 18, PANEL_LINES = 12,
    ALL_KINDS = 1070, MOST_TEXT = 80, GAP = 6
  };
  g_hwnd_modeless_dialog = window;
  const int16_t line = text_line(), row = line_and_half(), extra = line > SMALL_LINES ? EXTRA_WIDTH : 0, title = (int16_t)g_cell_height_10pt;
  const int16_t width = (int16_t)(2 * (GetSystemMetrics(SM_CXDLGFRAME) + HALF_WIDTH) + extra);
  int16_t height = (int16_t)(GetSystemMetrics(SM_CYDLGFRAME) * 2);
  height = (int16_t)(height + GetSystemMetrics(SM_CYCAPTION) + line * 15 + title + HEIGHT);
  SetWindowPos(window, 0, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER);
  CALL(window_place, window, DS_BROWSER_PLACE, 1);
  const uint16_t dc = GetDC(window), old_font = SelectObject(dc, g_font_arial_bold_8pt), combo = GetDlgItem(window, KIND_COMBO);
  const int16_t length = GetDlgItemText(window, PREVIOUS_ITEM, ds_far(DS_TEXT_BUFFER), MOST_TEXT);
  const int16_t button = (int16_t)(text_width(dc, DS_TEXT_BUFFER, (uint16_t)length) + 14), right_x = (int16_t)(extra - button + RIGHT_EDGE);
  place_control(window, PREVIOUS_ITEM, GAP, GAP, button, row, 0);
  place_control(window, NEXT_ITEM, right_x, GAP, button, row, 0);
  SetWindowPos(combo, 0, (int16_t)(button + 2 * GAP), GAP, (int16_t)((COMBO_HALF - button) * 2 + extra), (int16_t)(line * COMBO_LINES), SWP_NOZORDER);
  const int16_t bottom_y = (int16_t)(row + (line + 8) * PANEL_LINES + title);
  place_control(window, IDCANCEL, right_x, bottom_y, button, row, 0);
  place_control(window, ONLY_USABLE, GAP, bottom_y, (int16_t)(right_x - GAP), row, 0);
  SelectObject(dc, old_font);
  ReleaseDC(window, dc);
  if (g_browser_shows_item == 0) {
    browser_item()->part.category = PARTS_ARMOR;
    browser_item()->part.item = 0;
  }
  part_state(DS_BROWSER_ITEM);
  g_browser_panel = CreateWindow(ds_far(DS_BROWSER_CLASS), 0, WS_CHILD | WS_VISIBLE, GAP, (int16_t)(row + 2 * GAP), (int16_t)(extra + PANEL_WIDTH),
                                 (int16_t)(line * PANEL_LINES + title + PANEL_HEIGHT), window, 0, g_app_instance, 0);
  for (uint16_t n = 0; n <= LAST_KIND; n++) SendMessage(combo, CB_ADDSTRING, 0, ds_far(game_text((uint16_t)(ALL_KINDS + n))));
  SendMessage(combo, CB_SETCURSEL, 0, 0);
  tutorial_step();
}

/* BROWSERDLG: the technology browser: it steps through all parts and hulls, of one kind or of all, and on request only those that the player can use.
 * Tag: 27:0x1604 (its export name), FAR PASCAL (window, message, wParam, lParam); AX. */
DECOMP(27, 0x1604, BROWSERDLG, FAR_PASCAL)
uint16_t BROWSERDLG(uint16_t hwnd, uint16_t msg, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 60, PAINT_AT = -56, CLIENT_AT = -24 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t result = 0;
  switch (msg) {
    case WM_DESTROY: forget_browser(hwnd); break;
    case WM_PAINT:
      BeginPaint(hwnd, bp_far(PAINT_AT));
      EndPaint(hwnd, bp_far(PAINT_AT));
      result = 1;
      break;
    case WM_ERASEBKGND:
      GetClientRect(hwnd, bp_far(CLIENT_AT));
      FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
      result = 1;
      break;
    case WM_CTLCOLOR:
      if (!has_dialog_color(hwnd, lParam, ONLY_USABLE, KIND_COMBO)) break;
      SetBkColor(wParam, g_color_btnface);
      result = g_brush_btnface;
      break;
    case WM_INITDIALOG:
      init_browser(hwnd);
      result = 1;
      break;
    case WM_COMMAND: result = browser_command(hwnd, wParam, FP_SEG(lParam)); break;
    default: break;
  }
  FRAME_LEAVE();
  return result;
}

enum { PICTURE_SIZE = 64, PICTURE_LEFT = 5, PICTURE_GAP = 5 /* below the name */ };
/* Show the slots of the hull in the browser, without parts. */
static void show_hull_popup(uint16_t window, uint32_t point)
{
  const struct DesignSlot *part = &browser_item()->part;
  struct ShipDesign *copy = &NEAR_AT(struct ShipDesign, DS_BROWSER_HULL);
  INFO_WORD(INFO_KIND) = INFO_KIND_DESIGN_B;
  const uint32_t hull = part->category == PARTS_STARBASE_HULLS ? CALL(starbase_hull_by_number, part->item) : CALL(hull_by_number, part->item);
  memcpy(copy, LIN(hull), offsetof(struct ShipDesign, version));
  for (uint16_t n = 0; n < copy->slot_count; n++) copy->slots[n].count = 0;
  INFO_DWORD(INFO_ID) = ds_far(DS_BROWSER_HULL);
  INFO_WORD(INFO_ARG_6) = 0;
  CALL(show_info_popup, window, ARG32(point));
}

/* BROWSERWNDPROC: the window with the item in the technology browser. The picture of a hull has a pop-up with its slots.
 * Tag: 27:0x1c68 (its export name), FAR PASCAL (window, message, wParam, lParam); DX:AX. */
DECOMP(27, 0x1c68, BROWSERWNDPROC, FAR_PASCAL)
uint32_t BROWSERWNDPROC(uint16_t hwnd, uint16_t msg, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 44, PAINT_AT = -44, CLIENT_AT = -12, MOUSE_AT = -4 };
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *client = &BP_LOCAL(RectUA, CLIENT_AT);
  const PointUA *mouse = &BP_LOCAL(PointUA, MOUSE_AT);
  uint32_t result = 1;

  switch (msg) {
    case WM_CREATE: result = 0; break;
    case WM_PAINT: {
      const uint16_t dc = BeginPaint(hwnd, bp_far(PAINT_AT));
      GetClientRect(hwnd, bp_far(CLIENT_AT));
      CALL(paint_tech_item_panel, dc, client->right, client->bottom, DS_BROWSER_ITEM);
      EndPaint(hwnd, bp_far(PAINT_AT));
      result = 0;
      break;
    }
    case WM_ERASEBKGND:
      GetClientRect(hwnd, bp_far(CLIENT_AT));
      FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
      break;
    case WM_SETCURSOR:
    case WM_LBUTTONDOWN: {
      if (msg == WM_SETCURSOR) {
        GetCursorPos(bp_far(MOUSE_AT));
        ScreenToClient(hwnd, bp_far(MOUSE_AT));
      } else {
        BP_LOCAL(uint32_ua, MOUSE_AT) = lParam;
      }
      const uint16_t category = browser_item()->part.category;
      const int16_t top = (int16_t)(g_cell_height_10pt + PICTURE_GAP);
      const bool in_picture = (category == PARTS_SHIP_HULLS || category == PARTS_STARBASE_HULLS) && g_designer_window == 0 && mouse->x >= PICTURE_LEFT && mouse->x < PICTURE_LEFT + PICTURE_SIZE &&
                   mouse->y >= top && mouse->y < (int16_t)(top + PICTURE_SIZE);
      if (in_picture && msg == WM_LBUTTONDOWN) show_hull_popup(hwnd, lParam);
      else if (in_picture) SetCursor(g_cursor_info_panel);
      else result = DefWindowProc(hwnd, msg, wParam, lParam);
      break;
    }
    default: result = DefWindowProc(hwnd, msg, wParam, lParam); break;
  }
  FRAME_LEAVE();
  return result;
}

/* ---- 27:0x1e06 paint_tech_item_panel: what is special about each kind of part ---- */

/* Stack slots whose addresses the text functions get. */
enum {
  LONG_FORMAT_AT = -310, FORMAT_AT = -260, COSTS_AT = -60 /* three minerals and the resources */, PANEL_AT = -52, X_AT = -42, DIGITS_AT = -40, Y_AT = -38, REMARK_AT = -8
};
#define PANEL BP_LOCAL(RectUA, PANEL_AT) /* the box for what is special; its top moves down with the lines */
#define PEN_X BP_LOCAL(int16_ua, X_AT)   /* where draw_text_wrapped and draw_text_and_advance go on */
#define PEN_Y BP_LOCAL(int16_ua, Y_AT)

/* Each paint function draws in the box and answers the number of the remark for the bottom of the window: who can use the part. */
enum { NO_REMARK = 0xffff, ORIGIN_UNKNOWN = 913, UNLIMITED = 732, ANY_AMOUNT = 0xffff /* in a record */, WARP_LABEL = 836, RANGE_TEXT = 49, PENETRATING_TEXT = 52 };

static int16_t panel_width(void) { return (int16_t)(PANEL.right - PANEL.left); }
static void next_panel_line(void) { PANEL.top = (int16_t)(PANEL.top + text_line()); }
static void begin_panel(void)
{
  CALL(inflate_rect, bp_near(PANEL_AT), -4, -4);
  PEN_X = PANEL.left;
  PEN_Y = PANEL.top;
}
static void begin_text(uint16_t dc)
{
  begin_panel();
  use_bold(dc);
  use_plain(dc);
}
/* The text in the buffer, wrapped at the right end of the box, from the pen on or on a new line. */
static void wrap_text(uint16_t dc, uint16_t length, bool new_line)
{
  CALL(draw_text_wrapped, dc, bp_near(X_AT), bp_near(Y_AT), DS_TEXT_BUFFER, length, PANEL.left, panel_width(), 0, new_line, 1);
}
/* The same with Windows, from the top of the box on; the result is the height. */
static int16_t fill_panel(uint16_t dc, uint16_t length) { return DrawText(dc, ds_far(DS_TEXT_BUFFER), (int16_t)length, bp_far(PANEL_AT), DT_WORDBREAK | DT_NOPREFIX); }
/* A format is loaded into the frame, and the result goes to the text buffer. */
static uint16_t print_long_format(uint16_t number, uint16_t value)
{
  CALL(load_string_near, number, bp_near(LONG_FORMAT_AT));
  return (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), bp_near(LONG_FORMAT_AT), value);
}
/* A label that ends at x and a number after it. */
static void draw_figure(uint16_t dc, int16_t x, int16_t y, uint16_t label, uint16_t format, uint16_t value)
{
  const uint16_t length = load_value(label);
  use_bold(dc);
  text_before(dc, x, y, DS_TEXT_BUFFER, length);
  use_plain(dc);
  text_out(dc, x, y, DS_TEXT_BUFFER, (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), format, value));
}
/* A bold label at the pen; the pen is then behind it. */
static void label_at_pen(uint16_t dc, uint16_t label)
{
  use_bold(dc);
  CALL(draw_text_and_advance, dc, bp_near(X_AT), PEN_Y, game_text(label), 0, 1);
  use_plain(dc);
}

/* The percentages at the left of a chart, with a mark at each; every value is the one before less `step`, or half of it when step is 0. */
static void draw_axis_value(uint16_t dc, int16_t x, int16_t y, uint16_t percent)
{
  const int16_t length = print_int(ds_far(DS_TEXT_BUFFER), g_fmt_percent, percent);
  text_before(dc, x, (int16_t)(y - (text_line() >> 1)), DS_TEXT_BUFFER, (uint16_t)length);
  PatBlt(dc, (int16_t)(x + 4), y, 5, 1, BLACKNESS);
}
static void draw_chart_title(uint16_t dc, uint16_t title)
{
  use_bold(dc);
  PANEL.right = (int16_t)(PANEL.right - 2);
  text_around(dc, (int16_t)((panel_width() >> 1) + PANEL.left), PANEL.top, DS_TEXT_BUFFER, load_value(title));
  next_panel_line();
}
/* The two axes of a chart. */
struct Chart {
  int16_t axis_x, axis_y;   /* the zero point */
  int16_t column, row;      /* the size of a step */
};
static struct Chart begin_chart(uint16_t dc, int16_t label_width, int16_t columns, int16_t rows, int16_t margin)
{
  const int16_t height = (int16_t)(PANEL.bottom - PANEL.top - text_line());
  const struct Chart chart = {(int16_t)(PANEL.left + label_width + 6), (int16_t)(PANEL.bottom - text_line() - 4), (int16_t)((int16_t)(panel_width() - label_width - margin) / columns),
                              (int16_t)((int16_t)(height - 8) / rows)};
  PatBlt(dc, chart.axis_x, PANEL.top, 1, (int16_t)(height - 4), BLACKNESS);
  PatBlt(dc, chart.axis_x, chart.axis_y, (int16_t)(panel_width() - label_width - 6), 1, BLACKNESS);
  return chart;
}

/* Engines: a chart of the fuel at each warp; its scale doubles from line to line. */
static uint16_t paint_engine(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { CHART_TITLE = 39, HIGHEST = 800, FULL = 100, LOWEST = 25, SCALE_ROWS = 6, WARPS = 10, GOOD_FUEL = 120, ITEM_INTERSPACE_10 = 7, ITEM_TRANS_STAR_10 = 9, ITEM_MIZER_SCOOP = 14 };
  enum { FIRST_NO_SCOOPS = 11, LAST_NO_SCOOPS = 14, NOT_WITHOUT_SCOOPS = 392 };
  static const uint16_t remarks[] = {41, 42, 43, 44, 45, 916};
  const uint8_t item = query->part.item;
  const int16_ua *fuel = (const int16_ua *)&part->power; /* percent, for warp 0 to 10 */
  draw_chart_title(dc, CHART_TITLE);
  const int16_t label_width = text_width(dc, game_text(WARP_LABEL), 4);
  const struct Chart chart = begin_chart(dc, label_width, WARPS, SCALE_ROWS, 8);
  const int16_t label_x = (int16_t)(PANEL.left + label_width), label_y = (int16_t)(PANEL.bottom - text_line());
  SetTextColor(dc, DARK_RED);
  int16_t y = (int16_t)(chart.axis_y - SCALE_ROWS * chart.row);
  for (int16_t percent = HIGHEST; percent >= LOWEST; percent = (int16_t)(percent / 2)) {
    if (percent == FULL) {
      SetTextColor(dc, BLACK);
      SelectObject(dc, g_brush_gray);
      fill_box(dc, (int16_t)(label_x + 4), y, (int16_t)(panel_width() - label_width - 4), 1);
    }
    draw_axis_value(dc, label_x, y, (uint16_t)percent);
    y = (int16_t)(y + chart.row);
  }
  text_before(dc, label_x, label_y, game_text(WARP_LABEL), 4);
  const int16_t half_digit = (int16_t)(text_width(dc, DS_0, 1) >> 1);
  const uint32_t old_color = SetTextColor(dc, g_color_btntext);
  const bool safe_at_10 = item == ITEM_INTERSPACE_10 || item == ITEM_ENIGMA_PULSAR || item == ITEM_TRANS_STAR_10 || item == ITEM_MIZER_SCOOP || item == ITEM_GALAXY_SCOOP;
  uint8_t *digits = &BP_LOCAL(uint8_t, DIGITS_AT);
  int16_t x = chart.axis_x;
  for (int16_t warp = 0; warp <= WARPS; warp++) {
    digits[0] = (uint8_t)(warp == WARPS ? '1' : '0' + warp);
    if (warp == WARPS) digits[1] = '0';
    if (warp == WARPS && !safe_at_10) { /* a yellow column */
      const uint16_t old_brush = SelectObject(dc, g_minefield_brushes[0]);
      SetTextColor(dc, YELLOW);
      const uint32_t old_background = SetBkColor(dc, g_color_btnface);
      fill_box(dc, (int16_t)(x - chart.column + 1), PANEL.top, chart.column, (int16_t)(chart.axis_y - PANEL.top));
      SetBkColor(dc, old_background);
      SelectObject(dc, old_brush);
    }
    /* blue: the last warp that is good for the fuel */
    const bool best = fuel[warp] <= GOOD_FUEL && ((warp == WARPS && safe_at_10) || fuel[warp + 1] > GOOD_FUEL || (warp == WARPS - 1 && !safe_at_10));
    SetTextColor(dc, best ? DARK_BLUE : g_color_btntext);
    const int16_t count = warp == WARPS ? 2 : 1;
    TextOut(dc, (int16_t)(x - count * half_digit), label_y, bp_far(DIGITS_AT), count);
    if (warp > 0) PatBlt(dc, x, (int16_t)(label_y - 6), 1, 5, BLACKNESS);
    x = (int16_t)(x + chart.column);
  }
  SetTextColor(dc, old_color);
  const uint16_t old_pen = SelectObject(dc, g_pen_dark_blue);
  x = chart.axis_x;
  for (int16_t warp = 0; warp <= WARPS; warp++) {
    int16_t scale = LOWEST;
    y = chart.axis_y;
    for (; scale <= fuel[warp]; scale = (int16_t)(scale * 2)) y = (int16_t)(y - chart.row);
    if (scale > LOWEST) {
      const int16_t half = (int16_t)(scale / 2);
      y = (int16_t)(y - (int16_t)(MulDiv((int16_t)(fuel[warp] - half), 100, half) * chart.row) / 100);
    } else if (fuel[warp] == 0) {
      y--;
    } else {
      const int16_t rise = (int16_t)((int16_t)(fuel[warp] * chart.row * 4) / 100);
      y = (int16_t)(y - (rise < 1 ? 1 : rise));
    }
    if (warp == 0) MoveTo(dc, x, y);
    else LineTo(dc, x, y);
    x = (int16_t)(x + chart.column);
  }
  SelectObject(dc, old_pen);
  const uint16_t kind = (uint16_t)(part->value - 1);
  if (kind < sizeof remarks / sizeof remarks[0]) return remarks[kind];
  return item >= FIRST_NO_SCOOPS && item <= LAST_NO_SCOOPS ? NOT_WITHOUT_SCOOPS : NO_REMARK;
}

/* Scanners: how far they see fleets, and planets (here power is a class). */
static uint16_t paint_scanner(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { NO_RANGE = 50, NO_PLANETS = 51, STEALS_ALL = 53, STEALS_FLEETS = 54, STEALS_BOTH = 55, STEALING = 4, ITEM_PICK_POCKET = 5, ITEM_ROBBER_BARON = 14, SUPER_STEALTH_ONLY = 56, NOT_WITH_TRAIT = 352 };
  begin_panel();
  use_plain(dc);
  const int16_t height = fill_panel(dc, part->value == 0 ? load_value(NO_RANGE) : print_long_format(RANGE_TEXT, (uint16_t)part->value));
  PANEL.top = (int16_t)(PANEL.top + (text_line() >> 1) + height);
  if (part->power == 0) {
    fill_panel(dc, load_value(NO_PLANETS));
    return NO_REMARK;
  }
  if (part->power == STEALING) {
    fill_panel(dc, load_value(query->part.item == ITEM_PICK_POCKET ? STEALS_FLEETS : query->part.item == ITEM_ROBBER_BARON ? STEALS_BOTH : STEALS_ALL));
    return SUPER_STEALTH_ONLY;
  }
  fill_panel(dc, print_long_format(PENETRATING_TEXT, part->power == 1 ? 50 : part->power == 2 ? 100 : 200));
  return NOT_WITH_TRAIT;
}

/* Shields and armor: the strength, and what else some of them do. */
static uint16_t paint_protection(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { SHIELD_STRENGTH = 837, ARMOR_STRENGTH = 838 };
  static const struct { uint16_t category, item, text, remark; } extras[] = {
      {PARTS_SHIELDS, 3 /* croby sharmor */, 63, 59},   {PARTS_SHIELDS, ITEM_SHADOW_SHIELD, 60, 58},      {PARTS_SHIELDS, ITEM_LANGSTON_SHELL, 64, ORIGIN_UNKNOWN},
      {PARTS_ARMOR, 6 /* fielded kelarium */, 62, 1221}, {PARTS_ARMOR, ITEM_DEPLETED_NEUTRONIUM, 61, 58}, {PARTS_ARMOR, ITEM_MEGA_POLY_SHELL, 917, ORIGIN_UNKNOWN},
  };
  begin_panel();
  label_at_pen(dc, query->part.category == PARTS_SHIELDS ? SHIELD_STRENGTH : ARMOR_STRENGTH);
  CALL(draw_text_and_advance, dc, bp_near(X_AT), PEN_Y, DS_TEXT_BUFFER, print_number((uint16_t)part->value), 1);
  for (uint16_t n = 0; n < sizeof extras / sizeof extras[0]; n++) {
    if (extras[n].category != query->part.category || extras[n].item != query->part.item) continue;
    PANEL.top = (int16_t)(PANEL.top + text_line() + 4);
    const uint16_t length = load_value(extras[n].text);
    if (extras[n].item == ITEM_MEGA_POLY_SHELL) use_plain(dc);
    fill_panel(dc, length);
    return extras[n].remark;
  }
  return NO_REMARK;
}

/* The power, the range and the initiative of a weapon. The result is the y below them. */
enum { POWER_LABEL = 839, WEAPON_RANGE_LABEL = 840, INITIATIVE_LABEL = 75, ACCURACY_LABEL = 841 };
static int16_t weapon_x(void) { return (int16_t)(panel_width() / 4 + PANEL.left); }
static int16_t draw_weapon(uint16_t dc, const struct PartData *part)
{
  CALL(inflate_rect, bp_near(PANEL_AT), -4, -4);
  const int16_t x = weapon_x(), y = PANEL.top, line = text_line();
  draw_figure(dc, x, y, POWER_LABEL, g_fmt_int, (uint16_t)part->power);
  draw_figure(dc, x, (int16_t)(y + line), WEAPON_RANGE_LABEL, g_fmt_int, (uint16_t)part->value);
  draw_figure(dc, x, (int16_t)(y + 2 * line), INITIATIVE_LABEL, g_fmt_int, (uint16_t)part->initiative);
  return (int16_t)(y + 2 * line);
}
static void add_to_panel(uint16_t dc, uint16_t length) { PANEL.top = (int16_t)(PANEL.top + fill_panel(dc, length)); }
static uint16_t paint_beam(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { ONLY_SHIELDS = 1253, HITS_ALL = 1254, SWEEPS_MINES = 1255, MUNITION_TEXT = 918, MUNITION_TEXT_2 = 919, MINI_GUN = 2, BLUNDERBUSS = 14, BIG_MUTHA_CANNON = 16 };
  PANEL.top = (int16_t)(draw_weapon(dc, part) + line_and_half());
  const uint8_t item = query->part.item;
  if (part->kind != 0) {
    SelectObject(dc, g_font_arial_7pt);
    if ((part->kind & BEAM_KIND_SAPPER) != 0) add_to_panel(dc, load_value(ONLY_SHIELDS));
    if ((part->kind & BEAM_KIND_GATLING) != 0) {
      add_to_panel(dc, load_value(HITS_ALL));
      fill_panel(dc, print_value(SWEEPS_MINES, (uint16_t)(part->power * 16)));
    }
    use_plain(dc);
  } else if (item == ITEM_MULTI_CONTAINED_MUNITION) {
    SelectObject(dc, g_font_arial_7pt);
    add_to_panel(dc, load_value(MUNITION_TEXT));
    fill_panel(dc, load_value(MUNITION_TEXT_2));
    return ORIGIN_UNKNOWN;
  }
  return item == MINI_GUN ? 337 : item == BLUNDERBUSS || item == BIG_MUTHA_CANNON ? 338 : NO_REMARK;
}
static uint16_t paint_torpedo(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { FIRST_CAPITAL_MISSILE = 8, LAST_CAPITAL_MISSILE = 11, DOUBLE_DAMAGE = 1306 };
  const int16_t y = draw_weapon(dc, part);
  draw_figure(dc, weapon_x(), (int16_t)(y + text_line()), ACCURACY_LABEL, g_fmt_int, part->kind); /* of a torpedo it is the accuracy */
  if (query->part.item == ITEM_ANTI_MATTER_TORPEDO) return ORIGIN_UNKNOWN;
  return query->part.item >= FIRST_CAPITAL_MISSILE && query->part.item <= LAST_CAPITAL_MISSILE ? DOUBLE_DAMAGE : NO_REMARK;
}

/* Bombs: what they do to the colonists (power: tenths of a percent) and to the installations. */
static uint16_t paint_bomb(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { LAST_NORMAL = 4, RETRO_BOMB = 9, FIRST_SMART = 10, LAST_SMART = 14, LEAST_KILLED = 300 };
  enum { RETRO_TEXT = 349, NO_KILLS = 443, KILLS = 444, AT_LEAST = 445, SMART_TEXT = 1284, NO_INSTALLATIONS = 446, INSTALLATIONS = 447, RETRO_REMARK = 347, SMART_REMARK = 65 };
  const uint8_t item = query->part.item;
  const bool smart = item >= FIRST_SMART && item <= LAST_SMART;
  begin_text(dc);
  uint16_t length;
  if (item == RETRO_BOMB) {
    length = load_value(RETRO_TEXT);
  } else if (part->power == 0) {
    length = load_value(NO_KILLS);
  } else {
    load_value(KILLS);
    push16((uint16_t)(part->power % 10));
    length = (uint16_t)print_int(bp_far(FORMAT_AT), DS_TEXT_BUFFER, (uint16_t)(part->power / 10));
    drop_words(1);
    if (item <= LAST_NORMAL || smart) {
      load_value(smart ? SMART_TEXT : AT_LEAST);
      length = (uint16_t)(length + print_int(bp_far((int16_t)(FORMAT_AT + length)), DS_TEXT_BUFFER, LEAST_KILLED));
    }
    copy_value(bp_far(FORMAT_AT));
  }
  wrap_text(dc, length, false);
  PEN_X = PANEL.left;
  PEN_Y = (int16_t)(PEN_Y + (text_line() >> 1));
  if (item == RETRO_BOMB) return RETRO_REMARK;
  if (part->initiative == 0) {
    length = load_value(NO_INSTALLATIONS);
  } else {
    CALL(load_string_near, INSTALLATIONS, bp_near(FORMAT_AT));
    length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), bp_near(FORMAT_AT), (uint16_t)part->initiative);
  }
  wrap_text(dc, length, true);
  return smart ? SMART_REMARK : item == ITEM_HUSH_A_BOOM ? ORIGIN_UNKNOWN : NO_REMARK;
}

static uint16_t paint_robot(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { MIDGET_MINER = 0, MINI_MINER = 1, ULTRA_MINER = 5, ADJUSTER_TEXT = 348, ADJUSTER_REMARK = 347, MINES = 219, OF_EACH = 220, ALSO_CLOAKS = 221, WITH_TRAIT = 330, NOT_WITH_TRAIT = 332 };
  const uint8_t item = query->part.item;
  begin_text(dc);
  if (item > ITEM_ORBITAL_ADJUSTER) return NO_REMARK;
  if (item == ITEM_ORBITAL_ADJUSTER) {
    wrap_text(dc, load_value(ADJUSTER_TEXT), false);
    return ADJUSTER_REMARK;
  }
  uint16_t length = load_value(MINES);
  length = (uint16_t)(length + print_int(ds_far((uint16_t)(DS_TEXT_BUFFER + length)), g_fmt_int, (uint16_t)part->value));
  length = (uint16_t)(length + CALL16(load_string_near, OF_EACH, DS_TEXT_BUFFER + length));
  if (item == ITEM_ALIEN_MINER) length = (uint16_t)(length + CALL16(load_string_near, ALSO_CLOAKS, DS_TEXT_BUFFER + length));
  wrap_text(dc, length, false);
  if (item == ITEM_ALIEN_MINER) return ORIGIN_UNKNOWN;
  return item == MIDGET_MINER || item == ULTRA_MINER ? WITH_TRAIT : item == MINI_MINER ? NO_REMARK : NOT_WITH_TRAIT;
}

struct MineNumbers {
  uint16_t safe_warp, hit_chance /* thousandths */, ship, ship_with_scoop, fleet, fleet_with_scoops;
};
/* Mine layers: how many mines, and what the mines of that type do (the numbers of 22:0x0e6e). In parentheses: to fleets with ram scoops. */
static uint16_t paint_mine_layer(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { FIRST_LABEL = 710, LABELS = 5, SCOOPS_TEXT = 715, WARP = 857, TENTHS = 895, FLEET_DAMAGE = 896, SHIP_DAMAGE = 897, ITEMS_OF_TYPE = 3, MINES_PER_UNIT = 10 };
  enum { MINE_DISPENSER_50 = 1, SPEED_TRAP_20 = 7, NOT_FOR_WAR_MONGER = 1285, ONLY_WITH_TRAIT = 333, ONLY_SPACE_DEMOLITION = 334 };
  static const struct MineNumbers types[] = {
      {4, 3, 100, 125, 500, 600}, {6, 10, 500, 600, 2000, 2500}, {5, 35, 0, 0, 0, 0}}; /* standard, heavy, speed trap */
  const uint8_t item = query->part.item;
  int16_t label_width = -1;
  CALL(inflate_rect, bp_near(PANEL_AT), -4, -4);
  use_bold(dc);
  for (int16_t n = LABELS - 1; n >= 0; n--) { /* the last label is the longest */
    const uint16_t length = load_value((uint16_t)(FIRST_LABEL + n));
    if (label_width == -1) label_width = text_width(dc, DS_TEXT_BUFFER, length);
    text_before(dc, (int16_t)(PANEL.left + label_width), (int16_t)(PANEL.top + n * text_line()), DS_TEXT_BUFFER, length);
  }
  use_plain(dc);
  const uint16_t type = item == 0 ? 0 : (uint16_t)((item - 1) / ITEMS_OF_TYPE);
  /* a mine layer after the last one (there is none) shows what the stack holds */
  const struct MineNumbers mines = type < sizeof types / sizeof types[0] ? types[type] :
      (struct MineNumbers){BP_LOCAL(uint16_ua, -6), BP_LOCAL(uint16_ua, -4), BP_LOCAL(uint16_ua, -8), BP_LOCAL(uint16_ua, -10), BP_LOCAL(uint16_ua, -12), BP_LOCAL(uint16_ua, -18)};
  const int16_t x = (int16_t)(label_width + PANEL.left + 4);
  for (uint16_t n = 0; n < LABELS; n++) {
    uint16_t length;
    switch (n) {
      case 0: length = (uint16_t)print_number((uint16_t)(part->value * MINES_PER_UNIT)); break;
      case 1: length = print_value(WARP, mines.safe_warp); break;
      case 2: length = print_two(game_text(TENTHS), mines.hit_chance / 10, mines.hit_chance % 10); break;
      case 3: length = print_two(game_text(SHIP_DAMAGE), mines.ship, mines.ship_with_scoop); break;
      default: length = print_two(game_text(FLEET_DAMAGE), mines.fleet, mines.fleet_with_scoops); break;
    }
    text_out(dc, x, PANEL.top, DS_TEXT_BUFFER, length);
    next_panel_line();
  }
  SelectObject(dc, g_font_arial_7pt);
  fill_panel(dc, load_value(SCOOPS_TEXT));
  if (type >= sizeof types / sizeof types[0]) return NO_REMARK;
  return item == MINE_DISPENSER_50 ? NOT_FOR_WAR_MONGER : item == SPEED_TRAP_20 ? ONLY_SPACE_DEMOLITION : ONLY_WITH_TRAIT;
}

/* A stargate: the greatest mass (value) and distance (power) that are safe; the result is the warning text about more than that, 0 = there is no limit. */
static uint16_t draw_stargate_limits(uint16_t dc, const struct PartData *part)
{
  enum { MASS_LABEL = 1089, DISTANCE_LABEL = 1090, LIGHT_YEARS = 792, BOTH_LIMITS = 1091, DISTANCE_LIMIT, MASS_LIMIT, AT_MOST = 5 /* times the limit */ };
  const uint16_t mass = (uint16_t)part->value, distance = (uint16_t)part->power;
  label_at_pen(dc, MASS_LABEL);
  uint16_t length = mass == ANY_AMOUNT ? load_value(UNLIMITED) : (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_ptr_word_maybe, mass);
  CALL(draw_text_and_advance, dc, bp_near(X_AT), PEN_Y, DS_TEXT_BUFFER, length, 1);
  PEN_X = PANEL.left;
  PEN_Y = (int16_t)(PEN_Y + text_line());
  label_at_pen(dc, DISTANCE_LABEL);
  length = distance == ANY_AMOUNT ? load_value(UNLIMITED) : print_value(LIGHT_YEARS, distance);
  CALL(draw_text_and_advance, dc, bp_near(X_AT), PEN_Y, DS_TEXT_BUFFER, length, 1);
  if (mass == ANY_AMOUNT) return distance == ANY_AMOUNT ? 0 : print_value(DISTANCE_LIMIT, (uint16_t)(distance * AT_MOST));
  if (distance == ANY_AMOUNT) return print_value(MASS_LIMIT, (uint16_t)(mass * AT_MOST));
  return print_two(game_text(BOTH_LIMITS), (uint16_t)(mass * AT_MOST), (uint16_t)(distance * AT_MOST));
}
/* Stargates and mass drivers. */
static uint16_t paint_orbital(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { NO_STRING = 0xffff, STARGATE_TEXT = 720, DRIVER_TEXT = 721, DRIVER_WARNING = 1094, FAST_DRIVER_WARNING, FIRST_FAST_DRIVER = 8, SPEED_5_DRIVER = 7 };
  enum { NOT_WITH_TRAIT = 66, ONLY_TRAVELER = 46, ONLY_PACKET_PHYSICS = 47 };
  static const uint16_t remarks[] = {NOT_WITH_TRAIT, ONLY_TRAVELER, NOT_WITH_TRAIT, NOT_WITH_TRAIT, ONLY_TRAVELER, ONLY_TRAVELER, ONLY_TRAVELER, ONLY_PACKET_PHYSICS, ONLY_PACKET_PHYSICS,
                                     NO_REMARK, ONLY_PACKET_PHYSICS, ONLY_PACKET_PHYSICS, NO_REMARK, ONLY_PACKET_PHYSICS, ONLY_PACKET_PHYSICS, ONLY_PACKET_PHYSICS};
  const uint8_t item = query->part.item;
  begin_text(dc);
  if (item >= sizeof remarks / sizeof remarks[0]) {
    wrap_text(dc, load_value(NO_STRING), false);
    return NO_REMARK;
  }
  wrap_text(dc, load_value(item <= ITEM_LAST_STARGATE ? STARGATE_TEXT : DRIVER_TEXT), false);
  PEN_X = PANEL.left;
  PEN_Y = (int16_t)(PEN_Y + line_and_half());
  uint16_t length;
  if (item <= ITEM_LAST_STARGATE) {
    length = draw_stargate_limits(dc, part);
    if (length == 0) return remarks[item];
  } else {
    label_at_pen(dc, WARP_LABEL);
    CALL(draw_text_and_advance, dc, bp_near(X_AT), PEN_Y, DS_TEXT_BUFFER, print_number((uint16_t)part->value), 1);
    PEN_Y = (int16_t)(PEN_Y + text_line());
    length = load_value(item >= FIRST_FAST_DRIVER ? FAST_DRIVER_WARNING : DRIVER_WARNING);
  }
  PEN_X = PANEL.left;
  PEN_Y = (int16_t)(PEN_Y + (text_line() > SMALL_LINES ? 0 : 4) + text_line());
  SelectObject(dc, g_font_arial_7pt);
  SetTextColor(dc, DARK_RED);
  wrap_text(dc, length, false);
  use_plain(dc);
  SetTextColor(dc, BLACK);
  return remarks[item];
}

enum { FUEL_LABEL = 72, CARGO_LABEL, ARMOR_LABEL };
static uint16_t hull_initiative(const struct HullRecord *hull)
{
  return FAR_AT(struct HullRecord, CALL(hull_by_number, hull->number))->traits & HULL_INITIATIVE_MASK;
}
static uint16_t paint_starbase_hull(uint16_t dc, const struct PartQuery *query, const struct HullRecord *hull)
{
  enum { HAS_DOCK = 718, NO_DOCK = 719, DOCK_LABEL = 1250, SPACE_DOCK = 1, ULTRA_STATION = 3, DEATH_STAR = 4, WITH_LESSER_TRAIT = 717, ONLY_ALTERNATE_REALITY = 342 };
  begin_panel();
  use_plain(dc);
  wrap_text(dc, load_value(hull->hold != 0 ? HAS_DOCK : NO_DOCK), false);
  const int16_t x = (int16_t)(panel_width() / 2 + PANEL.left);
  int16_t y = (int16_t)(PANEL.top + text_line() * 3);
  if (hull->hold != 0) {
    const uint16_t length = load_value(DOCK_LABEL);
    use_bold(dc);
    text_before(dc, x, y, DS_TEXT_BUFFER, length);
    use_plain(dc);
    text_out(dc, x, y, DS_TEXT_BUFFER, hull->hold == ANY_AMOUNT ? load_value(UNLIMITED) : (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_ptr_word_maybe, hull->hold));
  }
  y = (int16_t)(y + line_and_half());
  draw_figure(dc, x, y, ARMOR_LABEL, g_fmt_int, hull->strength);
  draw_figure(dc, x, (int16_t)(y + line_and_half()), INITIATIVE_LABEL, g_fmt_int, hull_initiative(hull));
  const uint8_t item = query->part.item;
  return item == SPACE_DOCK || item == ULTRA_STATION ? WITH_LESSER_TRAIT : item == DEATH_STAR ? ONLY_ALTERNATE_REALITY : NO_REMARK;
}

/* Electrical and mechanical parts have a text, which can hold a number. */
struct PartText {
  uint16_t text, value /* 0: no number, OF_PART: that of the part */, remark;
};
enum { OF_PART = 0xffff };
static uint16_t paint_part_text(uint16_t dc, const struct PartText *text, const struct PartData *part)
{
  begin_text(dc);
  if (text == NULL) return NO_REMARK;
  wrap_text(dc, text->value == 0 ? load_value(text->text) : print_value(text->text, text->value == OF_PART ? (uint16_t)part->value : text->value), false);
  return text->remark;
}
static uint16_t paint_electrical(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { FIRST_COMPUTER = 5, LAST_COMPUTER = 7, COMPUTER_TEXT = 912, CLOAK = 216, JAMMER = 911, CAPACITOR = 909, SUPER_STEALTH_ONLY = 57, JAMMER_REMARK = 910 };
  static const struct PartText texts[] = {
      {215, 0, SUPER_STEALTH_ONLY}, {CLOAK, 35, NO_REMARK}, {CLOAK, 55, NO_REMARK}, {CLOAK, 85, SUPER_STEALTH_ONLY}, {217, 0, ORIGIN_UNKNOWN}, {0}, {0}, {0} /* the computers */,
      {JAMMER, OF_PART, JAMMER_REMARK}, {JAMMER, OF_PART, NO_REMARK}, {JAMMER, OF_PART, NO_REMARK}, {JAMMER, OF_PART, JAMMER_REMARK},
      {CAPACITOR, 10, NO_REMARK}, {CAPACITOR, 20, 905}, {906, 0, 903} /* energy dampener */, {907, 0, 902} /* tachyon detector */, {908, 0, 904} /* anti-matter generator */};
  const uint8_t item = query->part.item;
  if (item < FIRST_COMPUTER || item > LAST_COMPUTER) return paint_part_text(dc, item < sizeof texts / sizeof texts[0] ? &texts[item] : NULL, part);
  begin_text(dc);
  wrap_text(dc, print_two(game_text(COMPUTER_TEXT), (uint16_t)part->value, (uint16_t)(item - FIRST_COMPUTER + 1)), false); /* accuracy, initiative */
  return NO_REMARK;
}
static uint16_t paint_mechanical(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { CARGO_POD = 209, FUEL_TANK = 208, THRUSTER = 390 };
  static const struct PartText texts[] = {{211, 0, 345}, {212, 0, 346}, {CARGO_POD, 50, NO_REMARK}, {CARGO_POD, 100, NO_REMARK}, {210, 0, ORIGIN_UNKNOWN}, {FUEL_TANK, 250, NO_REMARK},
                                          {FUEL_TANK, 500, NO_REMARK}, {THRUSTER, 4, NO_REMARK}, {THRUSTER, 2, NO_REMARK}, {213, 0, ORIGIN_UNKNOWN}, {214, 0, NO_REMARK}};
  return paint_part_text(dc, query->part.item < sizeof texts / sizeof texts[0] ? &texts[query->part.item] : NULL, part);
}

static uint16_t paint_terraforming(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { LAST_TOTAL = 7, TOTAL_TEXT = 350, ONE_AXIS_TEXT = 351, ITEMS_OF_AXIS = 4, TOTAL_REMARK = 344 };
  const uint8_t item = query->part.item;
  begin_text(dc);
  uint16_t length;
  if (item <= LAST_TOTAL) {
    length = print_long_format(TOTAL_TEXT, (uint16_t)part->value);
  } else {
    CALL(load_string_near, ONE_AXIS_TEXT, bp_near(LONG_FORMAT_AT));
    push16((uint16_t)part->value);
    push32(ds_far(g_environment_names[(item - LAST_TOTAL - 1) / ITEMS_OF_AXIS]));
    length = (uint16_t)_wsprintf(ds_far(DS_TEXT_BUFFER), bp_far(LONG_FORMAT_AT), MK_FP(rt_ss, rt_sp));
    drop_words(3);
  }
  if ((int16_t)length > 0) wrap_text(dc, length, false);
  return item <= LAST_TOTAL ? TOTAL_REMARK : NO_REMARK;
}

static uint16_t ship_hull_remark(uint16_t hull)
{
  static const struct { uint16_t hull, remark; } remarks[] = {
      {3, 341},  {4, 48},   {5, 48},   {6, 48},   {8, 339},  {10, 339}, {12, 340}, {14, 335}, {18, 340}, {20, 331}, {22, 331},
      {23, 336}, {24, 331}, {25, 341}, {27, 353}, {28, 353}, {ITEM_MINI_MORPH, 914}, {31, 335}};
  for (uint16_t n = 0; n < sizeof remarks / sizeof remarks[0]; n++)
    if (remarks[n].hull == hull) return remarks[n].remark;
  return NO_REMARK;
}
static uint16_t paint_ship_hull(uint16_t dc, const struct PartQuery *query, const struct HullRecord *hull)
{
  enum { FUEL_TRANSPORT = 25, SUPER_FUEL_XPORT = 26, MINI_MINE_LAYER = 27, SUPER_MINE_LAYER = 28, MAKES_FUEL = 1190, LAYS_DOUBLE = 1191 };
  const uint8_t item = query->part.item;
  begin_panel();
  const int16_t x = (int16_t)(panel_width() / 2 + PANEL.left), row = line_and_half();
  draw_figure(dc, x, PANEL.top, FUEL_LABEL, DS_MG, hull->fuel);
  draw_figure(dc, x, (int16_t)(PANEL.top + row), CARGO_LABEL, g_fmt_ptr_word_maybe, hull->hold);
  draw_figure(dc, x, (int16_t)(PANEL.top + 2 * row), ARMOR_LABEL, g_fmt_int, hull->strength);
  draw_figure(dc, x, (int16_t)(PANEL.top + 3 * row), INITIATIVE_LABEL, g_fmt_int, hull_initiative(hull));
  PEN_Y = (int16_t)(PANEL.top + 4 * row);
  uint16_t length = 0;
  if (item == FUEL_TRANSPORT || item == SUPER_FUEL_XPORT) length = print_value(MAKES_FUEL, item == FUEL_TRANSPORT ? 5 : 10 /* percent of repair */);
  else if (item == MINI_MINE_LAYER || item == SUPER_MINE_LAYER) length = load_value(LAYS_DOUBLE);
  if (length != 0) {
    use_plain(dc);
    wrap_text(dc, length, false);
  }
  return ship_hull_remark(item);
}

/* Planetary defenses: a chart of how much a number of them covers, against normal bombs and (half as good) against smart bombs. */
static void draw_defense_chart(uint16_t dc, const struct PartData *defense)
{
  enum { CHART_TITLE = 40, STEPS = 5, STEP = 20, ALL = 1000, ALL_SQUARED = 1000000 };
  draw_chart_title(dc, CHART_TITLE);
  const int16_t line = text_line(), label_width = text_width(dc, DS_NUM_SAMPLE, 3);
  const struct Chart chart = begin_chart(dc, label_width, STEPS, STEPS, 10);
  const int16_t label_x = (int16_t)(PANEL.left + label_width), label_y = (int16_t)(PANEL.bottom - line);
  SetTextColor(dc, DARK_BLUE);
  text_before(dc, PANEL.right, (int16_t)(PANEL.bottom - 3 * (line + 1)), DS_STANDARD, 8);
  SetTextColor(dc, DARK_RED);
  text_before(dc, PANEL.right, (int16_t)(PANEL.bottom - 2 * (line + 2)), DS_SMART, 5);
  SetTextColor(dc, BLACK);
  int16_t y = (int16_t)(chart.axis_y - STEPS * chart.row);
  for (int16_t percent = 100; percent > 0; percent = (int16_t)(percent - STEP)) {
    draw_axis_value(dc, label_x, y, (uint16_t)percent);
    y = (int16_t)(y + chart.row);
  }
  text_before(dc, label_x, label_y, DS_NUM, 3);
  const int16_t digit = text_width(dc, DS_0_OF_AXIS, 1);
  int16_t x = chart.axis_x;
  for (int16_t number = 0; number <= 100; number = (int16_t)(number + STEP)) {
    const int16_t length = print_number((uint16_t)number), half_width = (int16_t)(number == 0 ? digit >> 1 : number == 100 ? digit * 3 / 2 : digit);
    text_out(dc, (int16_t)(x - half_width), label_y, DS_TEXT_BUFFER, (uint16_t)length);
    if (number > 0) PatBlt(dc, x, (int16_t)(label_y - 6), 1, 5, BLACKNESS);
    x = (int16_t)(x + chart.column);
  }
  const uint16_t old_pen = SelectObject(dc, g_pen_dark_blue);
  for (int16_t smart = 0; smart <= 1; smart++) {
    const int32_t leaks = (int16_t)(ALL - (smart ? defense->value / 2 : defense->value)); /* one defense, in thousandths */
    int32_t through = ALL_SQUARED;
    for (int16_t number = 0; number <= 100; number++) {
      x = (int16_t)(MulDiv(number, chart.column, STEP) + chart.axis_x);
      y = (int16_t)((int16_t)(mul32(through - ALL_SQUARED, chart.row) / (ALL_SQUARED / STEPS)) + chart.axis_y);
      through = mul32(leaks, through) / ALL;
      if (number == 0) MoveTo(dc, x, y);
      else LineTo(dc, x, y);
    }
    SelectObject(dc, g_pen_dark_red);
  }
  SelectObject(dc, old_pen);
}
/* Planetary scanners (a negative range: it sees through planets for half of that), defenses, and the genesis device. */
static uint16_t paint_planetary(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { LAST_SCANNER = 8, LAST_FREE_DEFENSE = 10, NOT_FOR_ALTERNATE_REALITY = 1248, NOT_WITH_TRAIT = 343, NOT_WITH_SCANNER_TRAIT = 352, GENESIS_TEXT = 920, PROCESS_UNKNOWN = 915 };
  const uint8_t item = query->part.item;
  begin_text(dc);
  if (item > ITEM_GENESIS_DEVICE) return NO_REMARK;
  if (item == ITEM_GENESIS_DEVICE) {
    wrap_text(dc, load_value(GENESIS_TEXT), false);
    return PROCESS_UNKNOWN;
  }
  if (item > LAST_SCANNER) {
    draw_defense_chart(dc, part);
    return item > LAST_FREE_DEFENSE ? NOT_WITH_TRAIT : NOT_FOR_ALTERNATE_REALITY;
  }
  const int16_t range = part->value;
  wrap_text(dc, print_long_format(RANGE_TEXT, (uint16_t)(range < 0 ? -range : range)), false);
  if (range >= 0) return NOT_FOR_ALTERNATE_REALITY;
  PEN_X = PANEL.left;
  PEN_Y = (int16_t)(PEN_Y + line_and_half());
  wrap_text(dc, print_long_format(PENETRATING_TEXT, (uint16_t)(-range >> 1)), false);
  return NOT_WITH_SCANNER_TRAIT;
}

static uint16_t paint_special(uint16_t dc, const struct PartQuery *query)
{
  const struct PartData *part = FAR_AT(struct PartData, query->record);
  const struct HullRecord *hull = FAR_AT(struct HullRecord, query->record);
  switch (query->part.category) {
    case PARTS_ENGINES: return paint_engine(dc, query, part);
    case PARTS_SCANNERS: return paint_scanner(dc, query, part);
    case PARTS_SHIELDS:
    case PARTS_ARMOR: return paint_protection(dc, query, part);
    case PARTS_BEAMS: return paint_beam(dc, query, part);
    case PARTS_TORPEDOES: return paint_torpedo(dc, query, part);
    case PARTS_BOMBS: return paint_bomb(dc, query, part);
    case PARTS_ROBOTS: return paint_robot(dc, query, part);
    case PARTS_MINE_LAYERS: return paint_mine_layer(dc, query, part);
    case PARTS_ORBITAL: return paint_orbital(dc, query, part);
    case PARTS_STARBASE_HULLS: return paint_starbase_hull(dc, query, hull);
    case PARTS_ELECTRICAL: return paint_electrical(dc, query, part);
    case PARTS_MECHANICAL: return paint_mechanical(dc, query, part);
    case PARTS_TERRAFORMING: return paint_terraforming(dc, query, part);
    case PARTS_SHIP_HULLS: return paint_ship_hull(dc, query, hull);
    case PARTS_PLANETARY: return paint_planetary(dc, query, part);
    default: return NO_REMARK;
  }
}

/* ---- what every item has ---- */

enum { LEFT_MIDDLE = 37 /* the middle of the column under the picture */, BELOW_PICTURE = 71, NO_TECH_NEEDED = 830 };

static void draw_item_picture(uint16_t dc, const struct PartQuery *query, const struct PartData *part)
{
  enum { PER_ROW = 8, ROWS = 4, PER_BITMAP_LOG2 = 5 };
  const uint16_t y = (uint16_t)(g_cell_height_10pt + PICTURE_GAP), picture = part->picture;
  if (query->part.category == PARTS_SHIP_HULLS || query->part.category == PARTS_STARBASE_HULLS) {
    CALL(draw_fleet_picture, 0, 0, dc, PICTURE_LEFT, y, 0, picture, 0, 0, 0xffff, 0);
    return;
  }
  SelectPalette(dc, g_palette, 0);
  RealizePalette(dc);
  const uint16_t row_from_bottom = ROWS - 1 - picture / PER_ROW % ROWS;
  CALL(draw_bitmap, dc, PICTURE_LEFT, y, PICTURE_SIZE, PICTURE_SIZE, (&g_part_bitmaps)[(int16_t)picture >> PER_BITMAP_LOG2], picture % PER_ROW * PICTURE_SIZE, row_from_bottom * PICTURE_SIZE, PICTURE_SIZE,
       PICTURE_SIZE, ARG32(SRCCOPY));
}
/* The levels that an item needs, red when the player is below. *column becomes the right end of the numbers; the result is the y of the last line. */
static int16_t draw_tech_needed(uint16_t dc, const struct PartData *part, int16_t *column)
{
  enum { TITLE = 829 };
  int16_t y = (int16_t)(g_cell_height_10pt + BELOW_PICTURE), label_width = 0;
  use_bold(dc);
  text_at(dc, 5, y, TITLE, 9);
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    const int16_t width = text_width(dc, DS_TEXT_BUFFER, load_value((uint16_t)(SHORT_FIELD_NAMES + field)));
    if (width > label_width) label_width = width;
  }
  label_width = (int16_t)(label_width + 5);
  *column = (int16_t)(text_width(dc, DS_99, 2) + label_width);
  bool any = false;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    if (part->tech[field] <= 0) continue;
    any = true;
    y = (int16_t)(y + text_line());
    SetTextColor(dc, part->tech[field] <= me()->tech_levels[field] ? BLACK : DARK_RED);
    text_before(dc, label_width, y, DS_TEXT_BUFFER, load_value((uint16_t)(SHORT_FIELD_NAMES + field)));
    SetTextColor(dc, BLACK);
    text_before(dc, *column, y, DS_TEXT_BUFFER, (uint16_t)print_number((uint16_t)(int16_t)part->tech[field]));
  }
  if (any) return y;
  y = (int16_t)(y + text_line());
  text_around(dc, LEFT_MIDDLE, y, game_text(NO_TECH_NEEDED), 12);
  return y;
}
/* What the player still has to research for it. */
static void draw_research_cost(uint16_t dc, int16_t y, int32_t cost)
{
  enum { COST_IN_THOUSANDS = 831, COST = 832, UNAVAILABLE = 833, AVAILABLE = 834, BIG = 99999 };
  if (cost > 0) {
    const uint16_t length = cost > BIG ? print_long_value(COST_IN_THOUSANDS, (uint32_t)((cost + 500) / 1000)) : print_long_value(COST, (uint32_t)cost);
    text_out(dc, 5, y, DS_TEXT_BUFFER, length);
  } else if ((uint32_t)cost != NO_COST) { /* nothing to pay; a cost beyond 31 bits also ends here */
    text_around(dc, LEFT_MIDDLE, y, game_text(AVAILABLE), 9);
  } else {
    SetTextColor(dc, DARK_RED);
    text_around(dc, LEFT_MIDDLE, y, game_text(UNAVAILABLE), 7);
    SetTextColor(dc, BLACK);
  }
}
/* What it costs to build, and its mass. */
static void draw_build_cost(uint16_t dc, uint16_t query_at, const struct PartData *part)
{
  enum { KINDS = 6, RESOURCES = 5 /* in the lists of names and colors; 3 and 4 are the colonists and the fuel */, LEFT = 77, ROWS = 4, MASS_TEXT = 835 };
  const int16_t line = text_line(), top = (int16_t)(g_cell_height_10pt + PICTURE_GAP + (line * ROWS < PICTURE_SIZE ? (16 - line) * ROWS / 2 : 0));
  const uint16_t category = NEAR_AT(struct PartQuery, query_at).part.category;
  int16_t name_x = 0, y = top;
  for (uint16_t n = 0; n < KINDS; n++) {
    const uint32_t name = ds_far(g_cargo_names[n]);
    const int16_t width = (int16_t)GetTextExtent(dc, name, (int16_t)lstrlen(name));
    if (width > name_x) name_x = width;
  }
  name_x = (int16_t)(name_x + LEFT);
  const int16_t amount_x = (int16_t)(name_x + g_text_width_8_chars);
  CALL(part_cost, g_current_player, query_at, bp_near(COSTS_AT));
  const int16_ua *costs = &BP_LOCAL(int16_ua, COSTS_AT);
  for (uint16_t n = 0; n <= MINERAL_COUNT; n++) {
    const uint16_t kind = n < MINERAL_COUNT ? n : RESOURCES;
    use_bold(dc);
    SetTextColor(dc, g_cargo_colors[kind]);
    text_before(dc, name_x, y, g_cargo_names[kind], 0);
    use_plain(dc);
    SetTextColor(dc, g_color_windowtext);
    const bool half_price = category == PARTS_STARBASE_HULLS || category == PARTS_ORBITAL;
    text_before(dc, amount_x, y, DS_TEXT_BUFFER, (uint16_t)print_number((uint16_t)(costs[n] - (half_price ? costs[n] / 2 : 0))));
    if (kind != RESOURCES) text_out(dc, amount_x, y, DS_KT, 2);
    y = (int16_t)(y + line);
  }
  BP_LOCAL(int16_ua, -10) = top; /* for paint_mine_layer */
  BP_LOCAL(int16_ua, -6) = y;
  BP_LOCAL(int16_ua, -4) = 2 * KINDS;
  use_bold(dc);
  if (part->mass != 0) text_out(dc, (int16_t)(amount_x + 32), top, DS_TEXT_BUFFER, print_value(MASS_TEXT, part->mass));
}
/* A box of one pixel with one brush at the top and left, and another at the bottom and right. */
static void draw_frame(uint16_t dc, int16_t left, int16_t top, int16_t right, int16_t bottom, uint16_t first_brush, uint16_t second_brush)
{
  SelectObject(dc, first_brush);
  fill_box(dc, left, top, (int16_t)(right - left), 1);
  fill_box(dc, left, top, 1, (int16_t)(bottom - top));
  SelectObject(dc, second_brush);
  fill_box(dc, left, (int16_t)(bottom - 1), (int16_t)(right - left), 1);
  fill_box(dc, (int16_t)(right - 1), top, 1, (int16_t)(bottom - top));
}

/* paint_tech_item_panel: draw a part or a hull in the technology browser and in the pop-up: its name and picture, the levels it needs, what it costs, and what is special
 * about it.
 * Tag: 27:0x1e06 FUN_10d0_1e06, FAR CDECL (device context, width, height, near pointer to a struct PartQuery); no result. */
DECOMP(27, 0x1e06, paint_tech_item_panel, FAR_CDECL)
void paint_tech_item_panel(uint16_t hdc, int16_t width, int16_t height, uint16_t req)
{
  enum { FRAME = 312, NO_ITEM = 828, LEAST_LEFT = 73, BLEEDING_EDGE_PRICE = 64 /* g_ui_flags_d_maybe, from part_cost */ };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct PartQuery *query = &NEAR_AT(struct PartQuery, req);
  const int16_t line = text_line(), remark_top = (int16_t)(height - 2 * line);
  SelectObject(hdc, g_brush_btnshadow);
  fill_box(hdc, 0, (int16_t)(height - 1), width, 1);
  fill_box(hdc, (int16_t)(width - 1), 0, 1, height);
  SelectObject(hdc, g_brush_btnhighlight);
  fill_box(hdc, 0, 0, width, 1);
  fill_box(hdc, 0, 0, 1, height);
  fill_box(hdc, 4, (int16_t)(remark_top - 2), (int16_t)(width - 8), 1);
  SetBkMode(hdc, TRANSPARENT);
  if (query->record == 0) {
    SetRect(bp_far(PANEL_AT), 5, 5, (int16_t)(width - 5), (int16_t)(height - 5));
    CALL(draw_text_diagonal, hdc, bp_near(PANEL_AT), game_text(NO_ITEM), 14);
    FRAME_LEAVE();
    return;
  }
  const struct PartData *part = FAR_AT(struct PartData, query->record);
  SelectObject(hdc, g_font_arial_bold_10pt);
  copy_value(query->record + offsetof(struct PartData, name));
  text_around(hdc, (int16_t)(width >> 1), 3, DS_TEXT_BUFFER, 0);
  draw_item_picture(hdc, query, part);
  int16_t tech_right;
  const int16_t tech_bottom = draw_tech_needed(hdc, part, &tech_right);
  BP_LOCAL(int16_ua, -8) = tech_right; /* for paint_mine_layer */
  uint32_t cost = NO_COST;
  if ((int16_t)part_state(req) > 0) cost = CALL(research_cost_to_reach, ARG32(query->record + offsetof(struct PartData, tech)));
  draw_research_cost(hdc, (int16_t)(line + tech_bottom + 4), (int32_t)cost);
  draw_build_cost(hdc, req, part);
  SetRect(bp_far(PANEL_AT), (int16_t)(tech_right + 4 < LEAST_LEFT ? LEAST_LEFT : tech_right + 4), (int16_t)(g_cell_height_10pt + BELOW_PICTURE), (int16_t)(width - 5), (int16_t)(remark_top - 9));
  if (line > SMALL_LINES) PANEL.left = (int16_t)(PANEL.left + 4);
  draw_frame(hdc, PANEL.left, PANEL.top, PANEL.right, PANEL.bottom, g_brush_btnshadow, g_brush_btnhighlight);
  CALL(inflate_rect, bp_near(PANEL_AT), -3, -3);
  if ((g_ui_flags_d_maybe & BLEEDING_EDGE_PRICE) != 0 && cost == 0) {
    SetTextColor(hdc, g_color_btnhighlight);
    CALL(draw_text_diagonal, hdc, bp_near(PANEL_AT), DS_BLEEDING_EDGE, 13);
    SetTextColor(hdc, g_color_windowtext);
  }
  const uint16_t remark = paint_special(hdc, query);
  if (remark != NO_REMARK) {
    const uint16_t length = load_value(remark);
    SetRect(bp_far(REMARK_AT), 4, remark_top, (int16_t)(width - 4), (int16_t)(height - 5));
    SelectObject(hdc, line > SMALL_LINES ? g_font_arial_6pt : g_font_arial_7pt);
    SetTextColor(hdc, cost == NO_COST ? DARK_RED : BLACK);
    DrawText(hdc, ds_far(DS_TEXT_BUFFER), (int16_t)length, bp_far(REMARK_AT), DT_WORDBREAK | DT_NOPREFIX);
    if (cost == NO_COST) SetTextColor(hdc, BLACK);
  }
  FRAME_LEAVE();
}
