/* Decompiled code segment 28 (NE segment 28, selector 0x00E0).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg28.c.
 *
 * The custom race wizard: six dialog pages that change one race, the struct Player at DS_WIZARD_RACE, and the functions that read and set the
 * attributes and lesser traits of a race. The race can also only be looked at (g_race_wizard_view_only). */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/commdlg.h"
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/fp80.h"
#include "runtime/kernel.h"
#include "runtime/mem.h"
#include "src/ui.h"

/* Places in DGROUP. */
enum {
  DS_STANDARD_RACES = 3554, DS_ENVIRONMENT_NAMES = 1166, DS_RACE_PASSWORD = 5172, DS_RACE_FILE_NAME = 5188, DS_TITLE_STARS = 5204, DS_DEFAULT_FILE = 5211,
  DS_PAGE_PLACE = 5144, DS_CAPTION_PREDEFINED = 5220, DS_WIDEST_AXIS_NAME = 5237, DS_WIDEST_VALUE = 5250, DS_WIDEST_PERCENT = 5256,
  DS_NOT_AVAILABLE = 5260, DS_TO = 5264, DS_WIDEN = 5267, DS_NARROW = 5277, DS_WIDEST_PERCENT_AGAIN = 5287, DS_DIGIT = 5291, DS_UNIT = 5293,
  DS_HUNDREDS = 5296, DS_KILOTONS = 5299, DS_DESCRIPTION_BOX = 9790, DS_WIZARD_RACE = 20916, DS_TEXT_BUFFER = 22630, DS_PREVIOUS_PICTURE = 23016,
  DS_NEXT_PICTURE = 23024, DS_WORD_RESEARCH = 5302, DS_WIDEST_POINTS = 5312, DS_POINTS_FACE = 5319, DS_WIDEST_POINTS_AGAIN = 5330, DS_POINTS_LEFT = 5337,
  DS_ADVANTAGE = 5349, DS_POINTS_LEFT_AGAIN = 5359, DS_RACE_FILTER = 5371, DS_RACE_EXTENSION = 5395, DS_RANDOM = 5398,
  DS_ONE_PERCENT = 8224, DS_IMMUNE_WIDTH = 8232, DS_A_TENTH = 8240, DS_HALF = 8248
};
/* The pages of the wizard: g_race_wizard_page. */
enum { PAGE_NAME = 1, PAGE_PRIMARY_TRAIT = 2, PAGE_LESSER_TRAITS = 3, PAGE_ENVIRONMENT = 4, PAGE_PRODUCTION = 5, PAGE_RESEARCH = 6, PAGES = 6 };
/* How a page ends: the place of its button in g_closing_buttons. */
enum { END_CANCEL = 0, END_BACK = 1, END_NEXT = 2, END_FINISH = 3, CLOSING_BUTTONS = 4 };
enum { STANDARD_RACES = 7, NAME_BYTES = 32, PICTURES = 32, PICTURE_SIZE = 32, WHOLE_PAGE = -1, REPEAT_AFTER = 80 };
enum { HELP_BUTTON = 118, NEXT_BUTTON = 1071 };

static struct Player *wizard_race(void) { return &NEAR_AT(struct Player, DS_WIZARD_RACE); }
static uint16_t standard_race(uint16_t n) { return (uint16_t)(DS_STANDARD_RACES + n * sizeof(struct Player)); }
static int16_t line_height(void) { return (int16_t)g_text_line_height; }
/* The rectangles of the page that the mouse can hit, in the frame of run_race_wizard. */
static uint16_t button_at(int16_t n) { return (uint16_t)(g_race_wizard_layout + n * (int16_t)sizeof(RectUA)); }
static RectUA *button_box(int16_t n) { return &NEAR_AT(RectUA, button_at(n)); }
static uint16_t load_text(uint16_t number) { return CALL16(load_string_near, number, DS_TEXT_BUFFER); }

/* ---- the attributes of a race ---- */

/* race_attribute: read one of the numbers that the race wizard sets (RACE_ATTR_).
 * Tag: 28:0x21ee FUN_10d8_21ee, FAR CDECL (race: near pointer to a Player, attribute); AX = the value. */
DECOMP(28, 0x21ee, race_attribute, FAR_CDECL)
int16_t race_attribute(uint16_t race, uint16_t attribute) { return NEAR_AT(struct Player, race).attrs[attribute]; }

/* The lowest and the highest value of an attribute, two tables in the code segment. */
enum { CS_HIGHEST = 768, CS_LOWEST = 784, CS_SHOWN_ATTRIBUTE = 800, CS_DIGITS = 807, CS_LINES_BELOW = 814 };
static int16_t table_value(uint16_t table, uint16_t n) { return *FAR_AT(const int8_t, MK_FP(SEG_SEL(28), (uint16_t)(table + n))); }

/* set_race_attribute: change one of the numbers of a race, but keep it between its limits.
 * Tag: 28:0x2200 FUN_10d8_2200, FAR CDECL (race: near pointer to a Player, attribute, value); AX = the value that was stored. */
DECOMP(28, 0x2200, set_race_attribute, FAR_CDECL)
int16_t set_race_attribute(uint16_t race, uint16_t attribute, int16_t value)
{
  const int16_t lowest = table_value(CS_LOWEST, attribute), highest = table_value(CS_HIGHEST, attribute);
  if (value < lowest) value = lowest;
  if (value > highest) value = highest;
  NEAR_AT(struct Player, race).attrs[attribute] = (int8_t)value;
  return value;
}

enum { TRAIT_BIT_MASK = 31 };
/* race_has_trait: ask for a lesser trait of a race (RACE_TRAIT_).
 * Tag: 28:0x2230 FUN_10d8_2230, FAR CDECL (race: near pointer to a Player, trait); AX = 1 or 0. */
DECOMP(28, 0x2230, race_has_trait, FAR_CDECL)
uint16_t race_has_trait(uint16_t race, uint16_t trait) { return NEAR_AT(struct Player, race).trait_bits >> (trait & TRAIT_BIT_MASK) & 1; }

/* set_race_trait: give a race a lesser trait or take it away.
 * Tag: 28:0x2254 FUN_10d8_2254, FAR CDECL (race: near pointer to a Player, trait, on); no result. */
DECOMP(28, 0x2254, set_race_trait, FAR_CDECL)
void set_race_trait(uint16_t race, uint16_t trait, uint16_t on)
{
  const uint8_t number = (uint8_t)trait;
  const uint32_t bit = number > TRAIT_BIT_MASK ? 0 : (uint32_t)1 << number;
  uint32_ua *bits = (uint32_ua *)&NEAR_AT(struct Player, race).trait_bits;
  *bits = on != 0 ? *bits | bit : *bits & ~bit;
}

static bool lives_in_starbases(void) { return race_attribute(DS_WIZARD_RACE, RACE_ATTR_PRIMARY_TRAIT) == PRIMARY_TRAIT_ALTERNATE_REALITY; }
static uint8_t race_picture(const struct Player *race) { return race->record_flags >> PLAYER_PICTURE_SHIFT; }
static void set_picture(uint8_t picture)
{
  struct Player *race = wizard_race();
  race->record_flags = (uint8_t)((race->record_flags & PLAYER_RECORD_LONG_MASK) | picture << PLAYER_PICTURE_SHIFT);
}

/* ---- the wizard ---- */

/* Shows one page; the result is END_ something. */
static int16_t show_page(uint16_t page)
{
  enum { PAGE_1_PROC = 822, PAGE_2_PROC = 8844, PAGE_3_PROC = 9876, PAGE_4_PROC = 3226, PAGE_5_PROC = 6980, PAGE_6_PROC = 10660 };
  static const struct { uint16_t procedure, template; } pages[PAGES] = {
      {PAGE_1_PROC, 146}, {PAGE_2_PROC, 149}, {PAGE_3_PROC, 150}, {PAGE_4_PROC, 147}, {PAGE_5_PROC, 148}, {PAGE_6_PROC, 151}};
  g_race_wizard_page = page;
  const uint32_t procedure = MakeProcInstance(MK_FP(SEG_SEL(28), pages[page - 1].procedure), g_app_instance);
  const int16_t end = DialogBox(g_app_instance, pages[page - 1].template, g_race_wizard_parent, procedure);
  FreeProcInstance(procedure);
  return end;
}
static void complain_about_points(int16_t missing)
{
  enum { TOO_MANY_POINTS = 1286 };
  const uint16_t format = CALL16(string_by_number, TOO_MANY_POINTS);
  print_int(ds_far(DS_TEXT_BUFFER), format, (uint16_t)missing);
  MessageBox(GetFocus(), ds_far(DS_TEXT_BUFFER), ds_far(DS_TITLE_STARS), MB_ICONHAND);
}
/* Asks for the password again and writes the race file. */
static bool save_race(void)
{
  enum { ASK_AGAIN = -5 };
  g_player_password = CALL(password_hash, DS_RACE_PASSWORD);
  g_password_given = (uint32_t)ASK_AGAIN;
  if (CALL16(ask_password) == 0) return false;
  return CALL16(save_race_file, g_race_file_name != 0 ? DS_RACE_FILE_NAME : DS_DEFAULT_FILE, DS_WIZARD_RACE) != 0;
}

/* run_race_wizard: let the player change the race at DS_WIZARD_RACE, or only look at it, page by page, and save it in a race file.
 * Tag: 28:0x0000 FUN_10d8_0000, FAR CDECL (parent window, view only; the callers push a third word that is not used); AX = 1 when the race was saved.
 * The first page takes Back as Next. After a failed save the wizard starts again at the first page. */
DECOMP(28, 0x0000, run_race_wizard, FAR_CDECL)
uint16_t run_race_wizard(uint16_t parent, uint16_t view_only)
{
  enum { FRAME = 164, LAYOUT_AT = -140 };
  FRAME_ENTER_REGS(FRAME, 2);
  g_race_wizard_layout = bp_near(LAYOUT_AT);
  g_race_wizard_view_only = view_only;
  g_race_wizard_parent = parent;
  uint16_t page = PAGE_NAME, saved = 0;
  while (saved == 0) {
    const int16_t end = show_page(page);
    if (end == END_CANCEL) break;
    if (end == END_BACK && page != PAGE_NAME) {
      page--;
    } else if (end != END_FINISH && page != PAGE_RESEARCH) {
      page++;
    } else {
      if (view_only != 0) break;
      const int16_t points = CALLS(race_points, DS_WIZARD_RACE);
      if (points < 0) {
        complain_about_points((int16_t)-points);
      } else {
        saved = save_race();
        page = PAGE_NAME;
      }
    }
  }
  FRAME_LEAVE();
  return saved;
}

/* ---- what all pages do ---- */

static void erase_page(uint16_t window, uint16_t dc, int16_t box_at)
{
  GetClientRect(window, bp_far(box_at));
  FillRect(dc, bp_far(box_at), g_brush_btnface);
}
/* Is it one of the controls from `first` to `last` of the page? */
static bool is_control(uint16_t window, uint16_t control, uint16_t first, uint16_t last)
{
  uint16_t id = first;
  while (id <= last && GetDlgItem(window, id) != control) id++;
  return id <= last;
}
static uint16_t use_page_color(uint16_t dc)
{
  SetBkColor(dc, g_color_btnface);
  return g_brush_btnface;
}
/* WM_CTLCOLOR: the controls from `first` to `last` and the static texts get the color of the page. */
static uint16_t color_control(uint16_t window, uint16_t dc, uint32_t lParam, uint16_t first, uint16_t last)
{
  return is_control(window, (uint16_t)lParam, first, last) || lParam >> 16 == CTLCOLOR_STATIC ? use_page_color(dc) : 0;
}
static void disable_controls(uint16_t window, uint16_t first, uint16_t last)
{
  for (uint16_t id = first; id <= last; id++) EnableWindow(GetDlgItem(window, id), 0);
}
static void show_help(uint16_t window, uint16_t topic)
{
  enum { HELP_ONE_TOPIC = 1 };
  WinHelp(window, ds_far(g_help_file_name), HELP_ONE_TOPIC, topic);
}
/* What a button does with the page: END_ something, or CLOSING_BUTTONS for the other buttons. */
static uint16_t page_end(uint16_t button)
{
  uint16_t end = 0;
  while (end < CLOSING_BUTTONS && g_closing_buttons[end] != button) end++;
  return end;
}
static void close_page(uint16_t window, uint16_t end)
{
  CALL(window_place, window, DS_PAGE_PLACE, 0);
  EndDialog(window, (int16_t)end);
}
/* WM_COMMAND of the buttons that every page has; false when it is another control. */
static bool common_command(uint16_t window, uint16_t button, uint16_t help_topic)
{
  if (button == HELP_BUTTON) {
    show_help(window, help_topic);
    return true;
  }
  const uint16_t end = page_end(button);
  if (end == CLOSING_BUTTONS) return false;
  close_page(window, end);
  return true;
}
static uint16_t ask_button(uint16_t window, uint16_t id) { return (uint16_t)SendMessage(GetDlgItem(window, id), BM_GETCHECK, 0, 0); }
/* WM_SETCURSOR: a hand over the buttons that the game draws itself. */
static uint16_t set_page_cursor(uint16_t window, int16_t point_at)
{
  GetCursorPos(bp_far(point_at));
  ScreenToClient(window, bp_far(point_at));
  if (CALLS(wizard_button_at, ARG32(BP_LOCAL(uint32_ua, point_at))) < 0) return 0;
  SetCursor(g_cursor_hot_spot);
  return 1;
}
/* The rectangle around the controls from `first` to `last`, in the frame at `box_at`; the one at `corner_at` is used for the last one. */
static RectUA *box_around(uint16_t window, uint16_t first, uint16_t last, int16_t box_at, int16_t corner_at)
{
  enum { END_POINT = 4 };
  RectUA *box = &BP_LOCAL(RectUA, box_at);
  const RectUA *corner = &BP_LOCAL(RectUA, corner_at);
  GetWindowRect(GetDlgItem(window, first), bp_far(box_at));
  ScreenToClient(window, bp_far(box_at));
  GetWindowRect(GetDlgItem(window, last), bp_far(corner_at));
  ScreenToClient(window, bp_far((int16_t)(corner_at + END_POINT)));
  box->right = corner->right;
  box->bottom = corner->bottom;
  return box;
}
/* The title of a frame, across its top line. */
static void draw_title(uint16_t dc, const RectUA *box, uint16_t text, uint16_t length)
{
  enum { INDENT = 8 };
  TextOut(dc, (int16_t)(box->left + INDENT), (int16_t)(box->top - (line_height() >> 1)), ds_far(text), (int16_t)length);
}

/* wizard_button_at: find the drawn button of the page under the mouse.
 * Tag: 28:0x17a6 FUN_10d8_17a6, FAR CDECL (point: x and y); AX = its number, or -1.
 * Nothing can be hit when the race is only shown, nor the buttons of an environment axis to which the race is immune. */
DECOMP(28, 0x17a6, wizard_button_at, FAR_CDECL)
int16_t wizard_button_at(uint32_t point)
{
  enum { BUTTONS_OF_AXIS = 5, DS_HIGHEST_VALUES = DS_WIZARD_RACE + offsetof(struct Player, env_high) };
  FRAME_ENTER_REGS(0, 2);
  const int16_t count = (int16_t)g_race_wizard_buttons;
  int16_t found = -1;
  if (g_race_wizard_view_only == 0) {
    int16_t n = 0;
    while (n < count && PtInRect(ds_far(button_at(n)), point) == 0) n++;
    /* the two buttons behind the axes ask for the byte behind the highest values, the growth rate, which is never negative */
    if (n < count && (g_race_wizard_page != PAGE_ENVIRONMENT || NEAR_AT(int8_t, DS_HIGHEST_VALUES + n / BUTTONS_OF_AXIS) >= 0)) found = n;
  }
  FRAME_LEAVE();
  return found;
}

/* ---- page 1: the names, the password and the picture ---- */

enum {
  PASSWORD_EDIT = 269, NAME_EDIT = 268, PLURAL_EDIT = 2075, RACE_FIRST = 271, RACE_RANDOM = 277, RACE_CUSTOM = 278, SPARE_POINTS_LIST = 2074,
  LONGEST_NAME = 15, NAME_ROOM = 16
};
enum { PAGE1_BOX_AT = -26, PAGE1_FRAME_AT = -18, PAGE1_PAINT_AT = -58, PAGE1_BUTTON_AT = -50, PAGE1_BUTTON_TEXT_AT = -42, POINT_SIZE = 4 };

/* The radio button that is on; one more than the last when none is. */
static uint16_t checked_race(uint16_t window)
{
  uint16_t id = RACE_FIRST;
  while (id <= RACE_CUSTOM && IsDlgButtonChecked(window, id) == 0) id++;
  return id;
}
static uint16_t race_of_button(uint16_t id) { return id <= RACE_RANDOM ? standard_race((uint16_t)(id - RACE_FIRST)) : DS_WIZARD_RACE; }
static void use_palette(uint16_t dc)
{
  SelectPalette(dc, g_palette, 0);
  RealizePalette(dc);
}
static void draw_picture(uint16_t dc, int16_t x, int16_t y, uint16_t picture)
{
  enum { IN_ROW = 8, LAST_ROW_AT = 96 /* the bitmap is upside down */ };
  CALL(draw_bitmap, dc, x, y, PICTURE_SIZE, PICTURE_SIZE, g_player_icon_sprites, picture % IN_ROW * PICTURE_SIZE,
       LAST_ROW_AT - picture / IN_ROW * PICTURE_SIZE, PICTURE_SIZE, PICTURE_SIZE, ARG32(SRCCOPY));
}
/* The buttons below the picture. */
static void draw_picture_buttons(uint16_t dc, int16_t x, int16_t y)
{
  enum { INDENT = 2, BELOW = 35, SIZE = 14 };
  SetRect(ds_far(DS_PREVIOUS_PICTURE), (int16_t)(x + INDENT), (int16_t)(y + BELOW), (int16_t)(x + INDENT + SIZE), (int16_t)(y + BELOW + SIZE));
  NEAR_AT(RectUA, DS_NEXT_PICTURE) = NEAR_AT(RectUA, DS_PREVIOUS_PICTURE);
  OffsetRect(ds_far(DS_NEXT_PICTURE), SIZE, 0);
  CALL(draw_button, dc, DS_PREVIOUS_PICTURE, BUTTON_LEFT | BUTTON_NO_SHAFT, 0, 0);
  CALL(draw_button, dc, DS_NEXT_PICTURE, BUTTON_RIGHT | BUTTON_NO_SHAFT, 0, 0);
}
static void paint_names(uint16_t window)
{
  enum { CAPTION_LENGTH = 16 };
  const uint16_t dc = BeginPaint(window, bp_far(PAGE1_PAINT_AT)), race = race_of_button(checked_race(window));
  GetClientRect(window, bp_far(PAGE1_BOX_AT));
  CALL(draw_race_points, dc, bp_near(PAGE1_BOX_AT), race);
  const RectUA *box = box_around(window, RACE_FIRST, RACE_CUSTOM, PAGE1_FRAME_AT, PAGE1_BOX_AT);
  CALL(inflate_rect, bp_near(PAGE1_FRAME_AT), line_height(), line_height() >> 1);
  CALL(draw_edge, dc, bp_near(PAGE1_FRAME_AT), -1);
  SelectObject(dc, g_font_arial_bold_8pt);
  SetBkColor(dc, g_color_btnface);
  draw_title(dc, box, DS_CAPTION_PREDEFINED, CAPTION_LENGTH);
  GetWindowRect(GetDlgItem(window, SPARE_POINTS_LIST), bp_far(PAGE1_FRAME_AT));
  ScreenToClient(window, bp_far(PAGE1_FRAME_AT + POINT_SIZE));
  const int16_t x = (int16_t)(box->right + PICTURE_SIZE), y = (int16_t)(box->bottom - PICTURE_SIZE);
  use_palette(dc);
  draw_picture(dc, x, y, race_picture(wizard_race()));
  if (g_race_wizard_view_only == 0) draw_picture_buttons(dc, x, y);
  EndPaint(window, bp_far(PAGE1_PAINT_AT));
}
/* Which of the predefined races the race is, STANDARD_RACES when none; another picture makes no difference. */
static uint16_t find_standard_race(void)
{
  const uint8_t picture = race_picture(wizard_race());
  uint16_t n = 0;
  for (; n < STANDARD_RACES; n++) {
    const struct Player *standard = &NEAR_AT(struct Player, standard_race(n));
    set_picture(race_picture(standard));
    if (memcmp(wizard_race(), standard, offsetof(struct Player, name)) == 0) break;
  }
  set_picture(picture);
  return n;
}
static void init_names(uint16_t window)
{
  enum { GAME_TUTORIAL = 8, FIRST_SPARE_USE = 258, LAST_SPARE_USE = 262, LONGEST_PASSWORD = 16 };
  struct Player *race = wizard_race();
  const uint32_t name = ds_far(DS_WIZARD_RACE + offsetof(struct Player, name));
  CALL(set_wizard_title, window, g_race_wizard_page);
  SetDlgItemText(window, NAME_EDIT, name);
  SetDlgItemText(window, PLURAL_EDIT, ds_far(DS_WIZARD_RACE + offsetof(struct Player, plural_name)));
  if (race->name[0] == 0) {
    GetDlgItemText(window, RACE_FIRST, name, NAME_ROOM);
    SetDlgItemText(window, NAME_EDIT, name);
  }
  CALL(window_place, window, DS_PAGE_PLACE, 1);
  const bool tutorial = (g_game_flags & GAME_TUTORIAL) != 0 && g_current_player == 0 && g_race_wizard_view_only != 0; /* its race is always the first */
  CheckRadioButton(window, RACE_FIRST, RACE_CUSTOM, (int16_t)(RACE_FIRST + (tutorial ? 0 : find_standard_race())));
  SendDlgItemMessage(window, NAME_EDIT, EM_LIMITTEXT, LONGEST_NAME, 0);
  SendDlgItemMessage(window, PLURAL_EDIT, EM_LIMITTEXT, LONGEST_NAME, 0);
  SendDlgItemMessage(window, PASSWORD_EDIT, EM_LIMITTEXT, LONGEST_PASSWORD, 0);
  const uint16_t list = GetDlgItem(window, SPARE_POINTS_LIST);
  for (uint16_t use = FIRST_SPARE_USE; use <= LAST_SPARE_USE; use++) {
    const uint16_t text = CALL16(string_by_number, use);
    SendMessage(list, CB_ADDSTRING, 0, ds_far(text));
  }
  SendMessage(list, CB_SETCURSEL, (uint16_t)race_attribute(DS_WIZARD_RACE, RACE_ATTR_SPARE_POINTS), 0);
  if (race->password != 0) SetDlgItemText(window, PASSWORD_EDIT, ds_far(DS_RACE_PASSWORD));
  if (g_race_wizard_view_only != 0) {
    disable_controls(window, NAME_EDIT, PASSWORD_EDIT);
    disable_controls(window, PLURAL_EDIT, PLURAL_EDIT);
    disable_controls(window, RACE_FIRST, RACE_CUSTOM);
    EnableWindow(list, 0);
  }
}
/* The page is left: take over the chosen race, the names, the use of the spare points and the password. */
static void read_names(uint16_t window)
{
  struct Player *race = wizard_race();
  const uint8_t picture = race_picture(race);
  const uint16_t chosen = checked_race(window);
  if (chosen <= RACE_RANDOM) memcpy(race, &NEAR_AT(struct Player, race_of_button(chosen)), sizeof *race);
  GetDlgItemText(window, NAME_EDIT, ds_far(DS_WIZARD_RACE + offsetof(struct Player, name)), NAME_ROOM);
  GetDlgItemText(window, PLURAL_EDIT, ds_far(DS_WIZARD_RACE + offsetof(struct Player, plural_name)), NAME_ROOM);
  GetDlgItemText(window, PASSWORD_EDIT, ds_far(DS_RACE_PASSWORD), NAME_ROOM);
  const int16_t use = (int16_t)SendMessage(GetDlgItem(window, SPARE_POINTS_LIST), CB_GETCURSEL, 0, 0);
  set_race_attribute(DS_WIZARD_RACE, RACE_ATTR_SPARE_POINTS, use);
  race->password = CALL(password_hash, DS_RACE_PASSWORD);
  set_picture(picture);
}
/* Takes the names as they are typed now. */
static void read_typed_names(uint16_t window)
{
  struct Player *race = wizard_race();
  memset(race->name, 0, NAME_BYTES);
  GetDlgItemText(window, NAME_EDIT, ds_far(DS_WIZARD_RACE + offsetof(struct Player, name)), NAME_ROOM);
  memset(race->plural_name, 0, NAME_BYTES);
  GetDlgItemText(window, PLURAL_EDIT, ds_far(DS_WIZARD_RACE + offsetof(struct Player, plural_name)), NAME_ROOM);
}
static bool is_standard_name(const uint8_t *name)
{
  for (uint16_t n = 0; n < STANDARD_RACES; n++)
    if (strcmp((const void *)name, (const void *)NEAR_AT(struct Player, standard_race(n)).name) == 0) return true;
  return false;
}
static void take_standard_names(uint16_t window, uint16_t standard)
{
  struct Player *race = wizard_race();
  memset(race->name, 0, NAME_BYTES);
  strcpy((void *)race->name, (const void *)NEAR_AT(struct Player, standard).name);
  SetDlgItemText(window, NAME_EDIT, ds_far(DS_WIZARD_RACE + offsetof(struct Player, name)));
  memset(race->plural_name, 0, NAME_BYTES);
  const uint16_t plural = CALL16(format_player_name, 0, 1, 1, 0, 0, DS_WIZARD_RACE);
  strcpy((void *)race->plural_name, (const void *)&NEAR_AT(uint8_t, plural));
  SetDlgItemText(window, PLURAL_EDIT, ds_far(DS_WIZARD_RACE + offsetof(struct Player, plural_name)));
}
/* A click on one of the races. Only its picture is taken now, and its name unless the player has typed an own one. */
static void choose_race(uint16_t window, uint16_t id)
{
  read_typed_names(window);
  GetDlgItemText(window, id, bp_far(PAGE1_BUTTON_TEXT_AT), NAME_ROOM); /* not used */
  const uint16_t chosen = race_of_button(id);
  if (is_standard_name(wizard_race()->name) && id < RACE_CUSTOM) take_standard_names(window, chosen);
  CALL(redraw_race_points, window);
  const uint16_t use = (uint16_t)race_attribute(chosen, RACE_ATTR_SPARE_POINTS);
  SendMessage(GetDlgItem(window, SPARE_POINTS_LIST), CB_SETCURSEL, use, 0);
  EnableWindow(GetDlgItem(window, NEXT_BUTTON), id != RACE_RANDOM);
  set_picture(race_picture(&NEAR_AT(struct Player, chosen)));
  RectUA *box = &BP_LOCAL(RectUA, PAGE1_BOX_AT);
  GetWindowRect(GetDlgItem(window, SPARE_POINTS_LIST), bp_far(PAGE1_BOX_AT));
  ScreenToClient(window, bp_far(PAGE1_BOX_AT + POINT_SIZE));
  box->left = (int16_t)(box->right + PICTURE_SIZE);
  box->right = (int16_t)(box->left + PICTURE_SIZE);
  box->top = (int16_t)(box->bottom - PICTURE_SIZE);
  InvalidateRect(window, bp_far(PAGE1_BOX_AT), 1);
}
static uint16_t names_command(uint16_t window, uint16_t id, uint16_t notification)
{
  enum { HELP_TOPIC = 1023 };
  if (id == HELP_BUTTON) {
    show_help(window, HELP_TOPIC);
    return 1;
  }
  const uint16_t end = page_end(id);
  if (end != CLOSING_BUTTONS) {
    if (end != END_CANCEL) read_names(window);
    close_page(window, end);
    return 1;
  }
  if (notification == BN_CLICKED && id >= RACE_FIRST && id <= RACE_CUSTOM) choose_race(window, id);
  return 0;
}
/* The buttons below the picture show the previous or the next one, again and again while the mouse button is down. */
static uint16_t names_click(uint16_t window, uint32_t point)
{
  enum { PICTURE_LEFT = 2, PICTURE_ABOVE = 35 };
  if (g_race_wizard_view_only != 0) return 0;
  if (PtInRect(ds_far(DS_PREVIOUS_PICTURE), point) == 0 && PtInRect(ds_far(DS_NEXT_PICTURE), point) == 0) return 0;
  const bool previous = PtInRect(ds_far(DS_PREVIOUS_PICTURE), point) != 0;
  const uint16_t button = previous ? DS_PREVIOUS_PICTURE : DS_NEXT_PICTURE, face = (previous ? BUTTON_LEFT : BUTTON_RIGHT) | BUTTON_NO_SHAFT;
  uint8_t picture = race_picture(wizard_race());
  const uint16_t dc = GetDC(window);
  use_palette(dc);
  CALL(init_button, bp_near(PAGE1_BUTTON_AT), window, 0, button, face, REPEAT_AFTER, 0, 0, 0);
  while (CALL16(track_button, bp_near(PAGE1_BUTTON_AT)) != 0) {
    const RectUA *box = &NEAR_AT(RectUA, DS_PREVIOUS_PICTURE);
    picture = (uint8_t)((picture + PICTURES + (previous ? -1 : 1)) % PICTURES);
    draw_picture(dc, (int16_t)(box->left - PICTURE_LEFT), (int16_t)(box->top - PICTURE_ABOVE), picture);
  }
  set_picture(picture);
  ReleaseDC(window, dc);
  return 1;
}

/* RACEWIZARDDLG1: the first page of the race wizard: a predefined race or an own one, its names, picture and password.
 * Tag: 28:0x0336 RACEWIZARDDLG1, FAR PASCAL (window, message, wParam, lParam), a dialog procedure. */
DECOMP(28, 0x0336, RACEWIZARDDLG1, FAR_PASCAL)
uint16_t RACEWIZARDDLG1(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 60 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT:
      paint_names(window);
      answer = 1;
      break;
    case WM_ERASEBKGND:
      erase_page(window, wParam, PAGE1_BOX_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR: answer = color_control(window, wParam, lParam, RACE_FIRST, RACE_CUSTOM); break;
    case WM_INITDIALOG:
      init_names(window);
      answer = 1;
      break;
    case WM_COMMAND: answer = names_command(window, wParam, (uint16_t)(lParam >> 16)); break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: answer = names_click(window, lParam); break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- page 4: the environment ---- */

/* The buttons of the page: five for each axis, then the two that change the growth rate. */
enum { AXES = 3, BUTTONS_OF_AXIS = 5, GROWTH_UP = 15, GROWTH_DOWN = 16, ENVIRONMENT_BUTTONS = 17 };
enum { AXIS_LOWER, AXIS_BAR, AXIS_HIGHER, AXIS_WIDEN, AXIS_NARROW };
enum { IMMUNE_FIRST = 291, IMMUNE_LAST = 293, GROWTH_TEXT = 241, BUTTON_WIDTH = 15, BUTTON_GAP = 3, SMALL_BUTTON = BUTTON_NO_SHAFT | BUTTON_FLAT };
/* What draw_environment draws: bit n is axis n. */
enum { DRAW_GROWTH = 8, DRAW_AXES = 7, DRAW_BUTTONS = 65520, DRAW_WITH_BUTTONS = 65280, ODDS_UNKNOWN = 65535, ODDS_LOST = 65534 };
enum { PERCENT = 100, FRESH_LOW = 20, FRESH_HIGH = 80, FRESH_CENTER = 50 };

static bool is_immune(uint16_t axis) { return wizard_race()->env_high[axis] < 0; }
static uint16_t axis_button(uint16_t axis, uint16_t kind) { return (uint16_t)(BUTTONS_OF_AXIS * axis + kind); }
/* A button of the size of the scroll arrows and a second one below it. */
static void place_button_pair(int16_t first, int16_t left, int16_t top)
{
  RectUA *upper = button_box(first), *lower = button_box((int16_t)(first + 1));
  upper->left = left;
  upper->top = top;
  upper->right = (int16_t)(left + BUTTON_WIDTH);
  upper->bottom = (int16_t)((line_height() >> 1) + top + BUTTON_GAP);
  *lower = *upper;
  OffsetRect(ds_far(button_at((int16_t)(first + 1))), 0, (int16_t)(upper->bottom - upper->top - 1));
}
/* The buttons and the bar of the first axis, copied below it for the other two. */
static void place_axis_buttons(int16_t left, int16_t width, int16_t height)
{
  enum { GAP = 6, BELOW = 4, LINE_GAP = 2 };
  const int16_t top = (int16_t)(3 * line_height()), bottom = (int16_t)(top + height), right = (int16_t)(left + width), wide = (int16_t)(3 * height);
  const int16_t second_top = (int16_t)(bottom + BELOW), second_bottom = (int16_t)(2 * (height + LINE_GAP) + top);
  SetRect(ds_far(button_at(AXIS_LOWER)), left, top, (int16_t)(left + height), bottom);
  SetRect(ds_far(button_at(AXIS_BAR)), (int16_t)(left + height + GAP), top, (int16_t)(right - height - GAP), bottom);
  SetRect(ds_far(button_at(AXIS_HIGHER)), (int16_t)(right - height), top, right, bottom);
  SetRect(ds_far(button_at(AXIS_WIDEN)), left, second_top, (int16_t)(left + wide), second_bottom);
  SetRect(ds_far(button_at(AXIS_NARROW)), (int16_t)(right - wide), second_top, right, second_bottom);
  for (int16_t kind = 0; kind < BUTTONS_OF_AXIS; kind++) {
    for (int16_t axis = 1; axis < AXES; axis++) {
      const int16_t copy = (int16_t)axis_button((uint16_t)axis, (uint16_t)kind);
      *button_box(copy) = *button_box(kind);
      OffsetRect(ds_far(button_at(copy)), 0, (int16_t)(axis * wide));
    }
  }
}
static void place_immune_boxes(uint16_t window, int16_t left, int16_t width, int16_t height)
{
  enum { GAP = 2 };
  const int16_t indent = (int16_t)(3 * (height + GAP));
  for (uint16_t axis = 0; axis < AXES; axis++) {
    const uint16_t id = (uint16_t)(IMMUNE_FIRST + axis);
    SetWindowPos(GetDlgItem(window, id), 0, (int16_t)(indent + left), button_box((int16_t)axis_button(axis, AXIS_WIDEN))->top, (int16_t)(width - 2 * indent),
                 height, SWP_NOZORDER);
    CheckDlgButton(window, id, is_immune(axis));
  }
}
enum { PAGE4_POINT_AT = -4, PAGE4_BOX_AT = -22, PAGE4_PAINT_AT = -54 };
static void init_environment(uint16_t window)
{
  enum { NAME_LENGTH = 12, VALUE_LENGTH = 5, PERCENT_LENGTH = 3, MARGIN = 10, GAP = 4 };
  CALL(set_wizard_title, window, g_race_wizard_page);
  g_shown_planet_odds = ODDS_UNKNOWN;
  const uint16_t dc = GetDC(window);
  GetClientRect(window, bp_far(PAGE4_BOX_AT));
  const uint16_t old_font = SelectObject(dc, g_font_arial_bold_8pt);
  const int16_t left = (int16_t)(text_width(dc, DS_WIDEST_AXIS_NAME, NAME_LENGTH) + MARGIN);
  const int16_t values = (int16_t)(text_width(dc, DS_WIDEST_VALUE, VALUE_LENGTH) + MARGIN);
  const int16_t width = (int16_t)(BP_LOCAL(RectUA, PAGE4_BOX_AT).right - values - left), height = (int16_t)(3 * line_height()) / 2;
  place_axis_buttons(left, width, height);
  place_immune_boxes(window, left, width, height);
  const uint16_t length = load_text(GROWTH_TEXT);
  const int16_t caption = text_width(dc, DS_TEXT_BUFFER, length), percent = text_width(dc, DS_WIDEST_PERCENT, PERCENT_LENGTH);
  place_button_pair(GROWTH_UP, (int16_t)(caption + percent + left + GAP), (int16_t)(9 * height + 3 * line_height() - BUTTON_GAP));
  g_race_wizard_buttons = ENVIRONMENT_BUTTONS;
  SelectObject(dc, old_font);
  ReleaseDC(window, dc);
  if (g_race_wizard_view_only != 0) disable_controls(window, IMMUNE_FIRST, IMMUNE_LAST);
  CALL(window_place, window, DS_PAGE_PLACE, 1);
}
static uint16_t environment_command(uint16_t window, uint16_t id)
{
  enum { HELP_TOPIC = 1053 };
  if (common_command(window, id, HELP_TOPIC)) return 1;
  if (id < IMMUNE_FIRST || id > IMMUNE_LAST) return 0;
  const uint16_t axis = (uint16_t)(id - IMMUNE_FIRST);
  const bool immune = ask_button(window, id) == 1;
  struct Player *race = wizard_race();
  race->env_low[axis] = immune ? -1 : FRESH_LOW;
  race->env_high[axis] = immune ? -1 : FRESH_HIGH;
  race->env_center[axis] = immune ? -1 : FRESH_CENTER;
  CALL(draw_environment, window, 0, 1 << axis | DRAW_WITH_BUTTONS);
  return 0;
}

/* RACEWIZARDDLG2: the fourth page of the race wizard: the habitable range of each environment axis and the growth rate.
 * Tag: 28:0x0c9a RACEWIZARDDLG2, FAR PASCAL (window, message, wParam, lParam), a dialog procedure. */
DECOMP(28, 0x0c9a, RACEWIZARDDLG2, FAR_PASCAL)
uint16_t RACEWIZARDDLG2(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 72 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT: {
      const uint16_t dc = BeginPaint(window, bp_far(PAGE4_PAINT_AT));
      g_shown_planet_odds = ODDS_LOST;
      CALL(draw_environment, window, dc, WHOLE_PAGE);
      EndPaint(window, bp_far(PAGE4_PAINT_AT));
      answer = 1;
      break;
    }
    case WM_ERASEBKGND:
      erase_page(window, wParam, PAGE4_BOX_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR: answer = color_control(window, wParam, lParam, IMMUNE_FIRST, IMMUNE_LAST); break;
    case WM_SETCURSOR: answer = set_page_cursor(window, PAGE4_POINT_AT); break;
    case WM_INITDIALOG:
      init_environment(window);
      answer = 1;
      break;
    case WM_COMMAND: answer = environment_command(window, wParam); break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: answer = CALL16(environment_click, window, ARG32(lParam), wParam); break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* The range of an axis in words, right of its bar, and its name when the whole page is drawn. */
static void draw_axis_texts(uint16_t dc, uint16_t axis, bool whole_page, int16_t client_right)
{
  enum { NAME_GAP = 4 };
  const struct Player *race = wizard_race();
  const int16_t left = button_box(AXIS_HIGHER)->right, middle = (int16_t)((int16_t)(client_right - left) / 2 + left);
  const RectUA *higher = button_box((int16_t)axis_button(axis, AXIS_HIGHER)), *first = button_box((int16_t)axis_button(axis, AXIS_LOWER));
  if (!whole_page) {
    SelectObject(dc, g_brush_btnface);
    fill_box(dc, left, higher->top, (int16_t)(client_right - left), (int16_t)(button_box((int16_t)axis_button(axis, AXIS_NARROW))->bottom - higher->top));
  }
  const int16_t top = (int16_t)(higher->top + 1);
  if (is_immune(axis)) {
    CALL(draw_text_centred, dc, middle, top + line_height(), DS_NOT_AVAILABLE, 3);
  } else {
    const uint16_t low = CALL16(environment_text, axis, race->env_low[axis]);
    CALL(draw_text_centred, dc, middle, top, low, 0);
    CALL(draw_text_centred, dc, middle, top + line_height(), DS_TO, 2);
    const uint16_t high = CALL16(environment_text, axis, race->env_high[axis]);
    CALL(draw_text_centred, dc, middle, top + 2 * line_height(), high, 0);
  }
  if (whole_page)
    CALL(draw_text_right, dc, first->left - NAME_GAP, line_height() / 4 + first->top, NEAR_AT(uint16_ua, DS_ENVIRONMENT_NAMES + 2 * axis), 0, 0);
}
/* The black bar of an axis with the habitable range in its color. */
static void draw_axis_bar(uint16_t dc, uint16_t axis)
{
  const RectUA *bar = button_box((int16_t)axis_button(axis, AXIS_BAR));
  PatBlt(dc, bar->left, bar->top, (int16_t)(bar->right - bar->left), (int16_t)(bar->bottom - bar->top), BLACKNESS);
  if (is_immune(axis)) return;
  const int16_t low = wizard_race()->env_low[axis], high = wizard_race()->env_high[axis];
  const int16_t width = (int16_t)(bar->right - bar->left - 2), height = (int16_t)(bar->bottom - bar->top - 2);
  SelectObject(dc, g_environment_brushes[2 * axis]);
  const int16_t left = (int16_t)(MulDiv(low, width, PERCENT) + bar->left + 1);
  fill_box(dc, left, (int16_t)(bar->top + 1), MulDiv((int16_t)(high - low), width, PERCENT), height);
}
static void draw_axis_buttons(uint16_t dc, uint16_t axis, uint16_t parts, uint16_t disabled)
{
  const uint16_t face = disabled | (is_immune(axis) ? BUTTON_DISABLED : 0);
  const bool with_buttons = (parts & DRAW_BUTTONS) != 0;
  if (with_buttons) CALL(draw_button, dc, button_at((int16_t)axis_button(axis, AXIS_LOWER)), BUTTON_LEFT | face, 0, 0);
  if ((parts & 1 << axis) != 0) draw_axis_bar(dc, axis);
  if (!with_buttons) return;
  CALL(draw_button, dc, button_at((int16_t)axis_button(axis, AXIS_HIGHER)), BUTTON_RIGHT | face, 0, 0);
  CALL(draw_button, dc, button_at((int16_t)axis_button(axis, AXIS_WIDEN)), BUTTON_NO_ARROW | face, 0, DS_WIDEN);
  CALL(draw_button, dc, button_at((int16_t)axis_button(axis, AXIS_NARROW)), BUTTON_NO_ARROW | face, 0, DS_NARROW);
}
static void draw_growth_rate(uint16_t dc, bool whole_page, uint16_t disabled)
{
  enum { TEXT_LENGTH = 3, GAP = 4 };
  const RectUA *up = button_box(GROWTH_UP);
  const int16_t top = (int16_t)(up->top + BUTTON_GAP);
  if (whole_page) {
    const uint16_t length = load_text(GROWTH_TEXT);
    TextOut(dc, button_box(AXIS_LOWER)->left, top, ds_far(DS_TEXT_BUFFER), (int16_t)length);
    CALL(draw_button, dc, button_at(GROWTH_UP), BUTTON_UP | SMALL_BUTTON | disabled, 0, 0);
    CALL(draw_button, dc, button_at(GROWTH_DOWN), BUTTON_DOWN | SMALL_BUTTON | disabled, 0, 0);
  } else {
    const int16_t width = text_width(dc, DS_WIDEST_PERCENT_AGAIN, TEXT_LENGTH);
    SelectObject(dc, g_brush_btnface);
    fill_box(dc, (int16_t)(up->left - width - GAP), top, width, line_height());
  }
  const int16_t length = print_int(ds_far(DS_TEXT_BUFFER), g_fmt_percent, (uint16_t)wizard_race()->growth_rate);
  CALL(draw_text_right, dc, up->left - GAP, top, DS_TEXT_BUFFER, length, 0);
}

/* How many of 100 planets have a habitable value on an axis. The values near the ends of gravity and temperature are rare, so
 * a value below 10 or from 90 on counts less. */
static int32_t chances_of_axis(uint16_t axis, int32_t chances)
{
  enum { RARE_BELOW = 10, RARE_FROM = 90, EVENLY_SPREAD = 2 /* radiation */, WEIGHT_SUM = 9 };
  const int16_t low = wizard_race()->env_low[axis], high = wizard_race()->env_high[axis];
  if (high < 0 || high - low == PERCENT) return mul32(PERCENT, chances);
  if (axis == EVENLY_SPREAD) return mul32(high - low, chances);
  int32_t sum = 0;
  for (int16_t value = low; value <= high; value++) sum += value < RARE_BELOW ? value : value < RARE_FROM ? RARE_BELOW : PERCENT - value;
  return idiv32(mul32(sum, chances), WEIGHT_SUM);
}
enum { ENVIRONMENT_BOX_AT = -28 };
/* The sentence that tells how many planets the race can live on, when the number has changed. */
static void draw_planet_odds(uint16_t dc)
{
  enum { FORMAT_AT = -128, ONE_IN = 387, ALL_PLANETS = 388, NEARLY_ALL = 389, EVERY_CHANCE = 1000000, BELOW = 8, INDENT = 20, ALL_SHOWN_AS = 0 };
  int32_t chances = 1;
  for (uint16_t axis = 0; axis < AXES; axis++) chances = chances_of_axis(axis, chances);
  if (chances < 1) chances = 1;
  const int32_t odds = idiv32(chances / 2 + EVERY_CHANCE, chances);
  const uint16_t shown = chances == EVERY_CHANCE ? ALL_SHOWN_AS : (uint16_t)odds;
  if (g_shown_planet_odds == shown) return;
  g_shown_planet_odds = shown;
  uint16_t length;
  if (odds == 1) {
    length = load_text(chances == EVERY_CHANCE ? ALL_PLANETS : NEARLY_ALL);
  } else {
    CALL(load_string_near, ONE_IN, bp_near(FORMAT_AT));
    push32((uint32_t)odds);
    length = (uint16_t)_wsprintf(ds_far(DS_TEXT_BUFFER), bp_far(FORMAT_AT), MK_FP(rt_ss, rt_sp));
    drop_words(2);
  }
  RectUA *box = &BP_LOCAL(RectUA, ENVIRONMENT_BOX_AT);
  box->left = button_box(AXIS_LOWER)->left;
  box->top = (int16_t)(button_box(GROWTH_UP)->top + line_height() + BELOW);
  box->right = (int16_t)(button_box(GROWTH_UP)->right + INDENT);
  box->bottom = (int16_t)(3 * line_height() + box->top);
  SelectObject(dc, g_brush_btnface);
  fill_box(dc, box->left, box->top, (int16_t)(box->right - box->left), (int16_t)(box->bottom - box->top));
  DrawText(dc, ds_far(DS_TEXT_BUFFER), (int16_t)length, bp_far(ENVIRONMENT_BOX_AT), DT_WORDBREAK);
}

/* draw_environment: draw the environment page or a part of it.
 * Tag: 28:0x11a8 FUN_10d8_11a8, FAR CDECL (window, dc or 0 for one of its own, parts: WHOLE_PAGE or DRAW_ bits); no result. */
DECOMP(28, 0x11a8, draw_environment, FAR_CDECL)
void draw_environment(uint16_t window, uint16_t dc, uint16_t parts)
{
  enum { FRAME = 132 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t disabled = g_race_wizard_view_only != 0 ? BUTTON_DISABLED : 0;
  const bool whole_page = parts == (uint16_t)WHOLE_PAGE, own_dc = dc == 0;
  if (own_dc) dc = GetDC(window);
  GetClientRect(window, bp_far(ENVIRONMENT_BOX_AT));
  const int16_t client_right = BP_LOCAL(RectUA, ENVIRONMENT_BOX_AT).right;
  CALL(draw_race_points, dc, bp_near(ENVIRONMENT_BOX_AT), 0);
  const uint16_t old_mode = SetBkMode(dc, TRANSPARENT);
  SelectObject(dc, g_font_arial_bold_8pt);
  for (uint16_t axis = 0; axis < AXES; axis++)
    if ((parts & 1 << axis) != 0) draw_axis_texts(dc, axis, whole_page, client_right);
  for (uint16_t axis = 0; axis < AXES; axis++) draw_axis_buttons(dc, axis, parts, disabled);
  if ((parts & DRAW_GROWTH) != 0) draw_growth_rate(dc, whole_page, disabled);
  if ((parts & DRAW_AXES) != 0) draw_planet_odds(dc);
  SetBkMode(dc, old_mode);
  if (own_dc) ReleaseDC(window, dc);
  FRAME_LEAVE();
}

/* The best value of an axis is the middle of its range. */
static void set_center(uint16_t axis)
{
  struct Player *race = wizard_race();
  race->env_center[axis] = (int8_t)((race->env_high[axis] - race->env_low[axis]) / 2 + race->env_low[axis]);
}
enum { CLICK_BUTTON_AT = -36, CLICK_POINT_AT = 8 /* the argument x, y */ };
/* The habitable range follows the mouse until the button comes up; its width stays. */
static void drag_range(uint16_t window, uint16_t axis)
{
  struct Player *race = wizard_race();
  const RectUA *bar = button_box((int16_t)axis_button(axis, AXIS_BAR));
  PointUA *mouse = &BP_LOCAL(PointUA, CLICK_POINT_AT);
  SetCapture(window);
  SetCursor(g_cursor_closed_grab);
  const int16_t half = (int16_t)(race->env_high[axis] - race->env_low[axis]) / 2;
  while (CALL16(left_button_down, bp_near(CLICK_POINT_AT)) != 0) {
    if (mouse->x < bar->left) mouse->x = bar->left;
    if (mouse->x > bar->right) mouse->x = bar->right;
    int16_t center = MulDiv((int16_t)(mouse->x - bar->left), PERCENT, (int16_t)(bar->right - bar->left));
    if (center > PERCENT - half) center = (int16_t)(PERCENT - half);
    if (center < half) center = half;
    if (race->env_high[axis] - half == center) continue;
    race->env_low[axis] = (int8_t)(center - half);
    race->env_high[axis] = (int8_t)(center + half);
    set_center(axis);
    CALL(draw_environment, window, 0, 1 << axis);
  }
  ReleaseCapture();
}
/* What one step of a button does: it moves the range or makes it wider at both ends. */
struct RangeStep { int16_t move, widen; };
static void change_growth(uint16_t window, int16_t step)
{
  enum { HIGHEST_GROWTH = 20 };
  struct Player *race = wizard_race();
  int8_t rate = (int8_t)(race->growth_rate + step);
  if (rate < 1) rate = 1;
  if (rate > HIGHEST_GROWTH) rate = HIGHEST_GROWTH;
  if (rate == race->growth_rate) return;
  race->growth_rate = rate;
  CALL(draw_environment, window, BP_LOCAL(struct PushButton, CLICK_BUTTON_AT).dc, DRAW_GROWTH);
}
/* The range stays between 0 and 100 and at least 20 wide. */
static void change_range(uint16_t window, uint16_t axis, struct RangeStep step)
{
  enum { NARROWEST = 20 };
  struct Player *race = wizard_race();
  int8_t low = (int8_t)(race->env_low[axis] - step.widen + step.move), high = (int8_t)(race->env_high[axis] + step.move + step.widen);
  if (high > PERCENT) {
    low = (int8_t)(low + PERCENT - high);
    high = PERCENT;
  }
  if (low < 0) {
    high = (int8_t)(high - low > PERCENT ? PERCENT : high - low);
    low = 0;
  }
  if (high - low < NARROWEST) {
    const int16_t missing = (int16_t)((NARROWEST - (high - low)) >> 1);
    low = (int8_t)(low - missing);
    high = (int8_t)(high + missing);
  }
  if (low == race->env_low[axis] && high == race->env_high[axis]) return;
  race->env_low[axis] = low;
  race->env_high[axis] = high;
  set_center(axis);
  CALL(draw_environment, window, BP_LOCAL(struct PushButton, CLICK_BUTTON_AT).dc, 1 << axis);
}
/* Follows one of the buttons that are not a bar. */
static void press_environment_button(uint16_t window, int16_t button, bool fast)
{
  enum { FAST = 10 };
  static const struct { struct RangeStep step; uint16_t face; } kinds[BUTTONS_OF_AXIS] = {
      [AXIS_LOWER] = {{-1, 0}, BUTTON_LEFT}, [AXIS_HIGHER] = {{1, 0}, BUTTON_RIGHT}, [AXIS_WIDEN] = {{0, 1}, BUTTON_NO_ARROW}, [AXIS_NARROW] = {{0, -1}, BUTTON_NO_ARROW}};
  const bool growth = button >= GROWTH_UP;
  const uint16_t kind = (uint16_t)(button % BUTTONS_OF_AXIS), axis = (uint16_t)(button / BUTTONS_OF_AXIS);
  struct RangeStep step = growth ? (struct RangeStep){button == GROWTH_UP ? 1 : -1, 0} : kinds[kind].step;
  const uint16_t face = growth ? SMALL_BUTTON | (button == GROWTH_UP ? BUTTON_UP : BUTTON_DOWN) : kinds[kind].face;
  const uint16_t text = growth || kind < AXIS_WIDEN ? 0 : g_range_button_texts[kind - AXIS_WIDEN];
  CALL(init_button, bp_near(CLICK_BUTTON_AT), window, 0, button_at(button), face, REPEAT_AFTER, 0, 0, text);
  if (fast) step = (struct RangeStep){(int16_t)(FAST * step.move), (int16_t)(FAST * step.widen)};
  while (CALL16(track_button, bp_near(CLICK_BUTTON_AT)) != 0) {
    if (growth) change_growth(window, step.move);
    else change_range(window, axis, step);
  }
  if (!growth) set_center(axis);
}

/* environment_click: the mouse button goes down on the environment page: drag the bar of an axis or press a button.
 * Tag: 28:0x1806 FUN_10d8_1806, FAR CDECL (window, x, y, keys: MK_SHIFT makes the steps ten times as large); AX = 1 when something was hit.
 * The argument x, y follows the mouse while a bar is dragged. */
DECOMP(28, 0x1806, environment_click, FAR_CDECL)
uint16_t environment_click(uint16_t window, uint32_t point, uint16_t keys)
{
  enum { FRAME = 40 };
  FRAME_ENTER_REGS(FRAME, 2);
  const int16_t button = CALLS(wizard_button_at, ARG32(point));
  if (button >= 0) {
    if (button % BUTTONS_OF_AXIS == AXIS_BAR && button < GROWTH_UP) drag_range(window, (uint16_t)(button / BUTTONS_OF_AXIS));
    else press_environment_button(window, button, (keys & MK_SHIFT) != 0);
  }
  FRAME_LEAVE();
  return button >= 0;
}

/* ---- page 5: the production ---- */

enum { LIGHT_FACTORIES_BOX = 291, PRODUCTION_LINES = 7, PRODUCTION_BUTTONS = 14, PAGE5_POINT_AT = -4, PAGE5_BOX_AT = -12, PAGE5_PAINT_AT = -44 };

static void init_production(uint16_t window)
{
  CALL(set_wizard_title, window, g_race_wizard_page);
  SendMessage(GetDlgItem(window, LIGHT_FACTORIES_BOX), BM_SETCHECK, race_has_trait(DS_WIZARD_RACE, RACE_TRAIT_LIGHT_FACTORIES), 0);
  if (g_race_wizard_view_only != 0 || lives_in_starbases()) disable_controls(window, LIGHT_FACTORIES_BOX, LIGHT_FACTORIES_BOX);
  CALL(window_place, window, DS_PAGE_PLACE, 1);
}
static uint16_t production_command(uint16_t window, uint16_t id)
{
  enum { HELP_TOPIC = 1056, ONLY_POINTS = 99 /* a line that does not exist */ };
  if (common_command(window, id, HELP_TOPIC)) return 1;
  if (id == LIGHT_FACTORIES_BOX) {
    set_race_trait(DS_WIZARD_RACE, RACE_TRAIT_LIGHT_FACTORIES, ask_button(window, id));
    CALL(draw_production, window, 0, ONLY_POINTS);
  }
  return 0;
}

/* RACEWIZARDDLG3: the fifth page of the race wizard: what colonists, factories and mines produce and cost.
 * Tag: 28:0x1b44 RACEWIZARDDLG3, FAR PASCAL (window, message, wParam, lParam), a dialog procedure. */
DECOMP(28, 0x1b44, RACEWIZARDDLG3, FAR_PASCAL)
uint16_t RACEWIZARDDLG3(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 44 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT: {
      push16((uint16_t)WHOLE_PAGE); /* the last argument of draw_production is there already when BeginPaint has the page erased */
      const uint16_t dc = BeginPaint(window, bp_far(PAGE5_PAINT_AT));
      drop_words(1);
      CALL(draw_production, window, dc, WHOLE_PAGE);
      EndPaint(window, bp_far(PAGE5_PAINT_AT));
      answer = 1;
      break;
    }
    case WM_ERASEBKGND:
      erase_page(window, wParam, PAGE5_BOX_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR: answer = color_control(window, wParam, lParam, LIGHT_FACTORIES_BOX, LIGHT_FACTORIES_BOX); break;
    case WM_SETCURSOR: answer = set_page_cursor(window, PAGE5_POINT_AT); break;
    case WM_INITDIALOG:
      init_production(window);
      answer = 1;
      break;
    case WM_COMMAND: answer = production_command(window, wParam); break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: answer = CALL16(production_click, window, ARG32(lParam), wParam); break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* The page as it is drawn. */
struct ProductionPage {
  uint16_t dc, only_line; /* WHOLE_PAGE or the line that has changed */
  uint16_t disabled;      /* BUTTON_DISABLED or 0 */
  int16_t digit_width, unit_width;
  bool starbases;         /* the race lives in starbases: only the first line counts, with other words */
};
/* The number of a line with its unit, right-aligned behind the text in front of it; returns where it ends. */
static int16_t draw_line_value(const struct ProductionPage *page, uint16_t line, int16_t text_end, int16_t y)
{
  /* the table has the digits of the largest number; a negative one tells that a unit follows */
  const int16_t digits = table_value(CS_DIGITS, line);
  int16_t width = (int16_t)(abs16(digits) * page->digit_width);
  print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, (uint16_t)race_attribute(DS_WIZARD_RACE, (uint16_t)table_value(CS_SHOWN_ATTRIBUTE, line)));
  if (digits < 0 && (line > 0 || !page->starbases)) {
    width = (int16_t)(width + page->unit_width);
    strcat((void *)&NEAR_AT(uint8_t, DS_TEXT_BUFFER), (const void *)&NEAR_AT(uint8_t, line == 0 ? DS_HUNDREDS : DS_KILOTONS));
  }
  const int16_t right = (int16_t)(text_end + width);
  if (page->only_line == (uint16_t)WHOLE_PAGE || page->only_line == line) CALL(draw_text_right, page->dc, right, y, DS_TEXT_BUFFER, 0, width);
  return right;
}
static void draw_production_line(const struct ProductionPage *page, uint16_t line, int16_t y)
{
  enum { FIRST_TEXT = 242, STARBASES_TEXT = 256, LEFT = 6, GAP = 4 };
  const bool whole_page = page->only_line == (uint16_t)WHOLE_PAGE;
  const uint16_t text = (uint16_t)(page->starbases && line == 0 ? STARBASES_TEXT : FIRST_TEXT + 2 * line);
  const int16_t first = (int16_t)(2 * line), second = (int16_t)(first + 1);
  uint16_t length = load_text(text);
  if (whole_page) TextOut(page->dc, LEFT, y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  const int16_t text_end = (int16_t)(text_width(page->dc, DS_TEXT_BUFFER, length) + LEFT);
  const int16_t right = draw_line_value(page, line, text_end, y);
  place_button_pair(first, (int16_t)(right + GAP), (int16_t)(y - BUTTON_GAP));
  if (!whole_page) return;
  CALL(draw_button, page->dc, button_at(first), BUTTON_UP | SMALL_BUTTON | page->disabled, 0, 0);
  CALL(draw_button, page->dc, button_at(second), BUTTON_DOWN | SMALL_BUTTON | page->disabled, 0, 0);
  length = load_text((uint16_t)(text + 1));
  TextOut(page->dc, (int16_t)(button_box(first)->right + GAP), y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
}

/* draw_production: draw the production page, or one line of it; the points are always drawn.
 * Tag: 28:0x1d60 FUN_10d8_1d60, FAR CDECL (window, dc or 0 for one of its own, line: WHOLE_PAGE or the only line to draw); no result.
 * The buttons get their places here. */
DECOMP(28, 0x1d60, draw_production, FAR_CDECL)
void draw_production(uint16_t window, uint16_t dc, uint16_t only_line)
{
  enum { FRAME = 40, CLIENT_AT = -40, BOX_BEFORE_LINE = 4 /* the check box stands between the factories and the mines */, LEFT = 6, LINE_GAP = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct ProductionPage page = {dc, only_line, g_race_wizard_view_only != 0 ? BUTTON_DISABLED : 0, 0, 0, lives_in_starbases()};
  if (dc == 0) page.dc = GetDC(window);
  GetClientRect(window, bp_far(CLIENT_AT));
  CALL(draw_race_points, page.dc, bp_near(CLIENT_AT), 0);
  const uint16_t old_mode = SetBkMode(page.dc, OPAQUE);
  const uint32_t old_color = SetBkColor(page.dc, g_color_btnface);
  SetTextColor(page.dc, g_color_windowtext);
  SelectObject(page.dc, g_font_arial_bold_8pt);
  int16_t y = (int16_t)(3 * (line_height() + LINE_GAP));
  page.digit_width = text_width(page.dc, DS_DIGIT, 1);
  page.unit_width = text_width(page.dc, DS_UNIT, 2);
  for (uint16_t line = 0; line < PRODUCTION_LINES; line++) {
    if (line == 1 && page.starbases) {
      SetTextColor(page.dc, g_color_btnshadow);
      page.disabled = BUTTON_DISABLED;
    }
    if (line == BOX_BEFORE_LINE) {
      if (only_line == (uint16_t)WHOLE_PAGE)
        SetWindowPos(GetDlgItem(window, LIGHT_FACTORIES_BOX), 0, LEFT, y, (int16_t)(BP_LOCAL(RectUA, CLIENT_AT).right - 2 * LEFT),
                     (int16_t)(3 * line_height()) / 2, SWP_NOZORDER);
      y = (int16_t)(y + (int16_t)(5 * line_height()) / 2);
    }
    draw_production_line(&page, line, y);
    y = (int16_t)(y + (int16_t)(table_value(CS_LINES_BELOW, line) * line_height()) / 2);
  }
  g_race_wizard_buttons = page.starbases ? 2 : PRODUCTION_BUTTONS;
  SetBkColor(page.dc, old_color);
  SetBkMode(page.dc, old_mode);
  if (dc == 0) ReleaseDC(window, page.dc);
  FRAME_LEAVE();
}

/* production_click: the mouse button goes down on the production page: change the number of a line while it is held down.
 * Tag: 28:0x2116 FUN_10d8_2116, FAR CDECL (window, x, y, keys: MK_SHIFT makes the steps three times as large); AX = 1 when a button was hit. */
DECOMP(28, 0x2116, production_click, FAR_CDECL)
uint16_t production_click(uint16_t window, uint32_t point, uint16_t keys)
{
  enum { FRAME = 32, BUTTON_AT = -32, FAST = 3 };
  FRAME_ENTER_REGS(FRAME, 2);
  const int16_t button = CALLS(wizard_button_at, ARG32(point));
  if (button >= 0) {
    const uint16_t line = (uint16_t)(button / 2);
    const bool up = button % 2 == 0;
    CALL(init_button, bp_near(BUTTON_AT), window, 0, button_at(button), SMALL_BUTTON | (up ? BUTTON_UP : BUTTON_DOWN), REPEAT_AFTER, 0, 0, 0);
    const int16_t step = (int16_t)((up ? 1 : -1) * ((keys & MK_SHIFT) != 0 ? FAST : 1));
    while (CALL16(track_button, bp_near(BUTTON_AT)) != 0) {
      const uint16_t attribute = (uint16_t)table_value(CS_SHOWN_ATTRIBUTE, line);
      const int16_t before = race_attribute(DS_WIZARD_RACE, attribute);
      if (set_race_attribute(DS_WIZARD_RACE, attribute, (int16_t)(before + step)) != before)
        CALL(draw_production, window, BP_LOCAL(struct PushButton, BUTTON_AT).dc, line);
    }
  }
  FRAME_LEAVE();
  return button >= 0;
}

/* ---- page 2: the primary trait ---- */

enum { TRAIT_FIRST = 271, TRAIT_LAST = 280, PAGE2_BOX_AT = -14, PAGE2_FRAME_AT = -22, PAGE2_PAINT_AT = -54, DESCRIPTION_INDENT = 12 };

/* The text of a description, inside its frame. */
static void draw_description(uint16_t dc, uint32_t text, uint16_t length, int16_t box_at)
{
  enum { BELOW_TITLE = 4 };
  CALL(inflate_rect, bp_near(box_at), -2 - line_height(), -(line_height() >> 1));
  RectUA *box = &BP_LOCAL(RectUA, box_at);
  box->top = (int16_t)(box->top + BELOW_TITLE);
  DrawText(dc, text, (int16_t)length, bp_far(box_at), DT_WORDBREAK);
}
static void paint_primary_traits(uint16_t window)
{
  enum { TEXT_AT = -654, TITLE_TRAITS = 270, TITLE_DESCRIPTION = 271, DESCRIPTIONS = 272, DESCRIPTION_PARTS = 3, ABOVE_BUTTONS = 6, ABOVE_TRAITS = 4 };
  RectUA *box = &BP_LOCAL(RectUA, PAGE2_BOX_AT);
  const uint16_t dc = BeginPaint(window, bp_far(PAGE2_PAINT_AT));
  GetClientRect(window, bp_far(PAGE2_BOX_AT));
  CALL(draw_race_points, dc, bp_near(PAGE2_BOX_AT), 0);
  SelectObject(dc, g_font_arial_bold_8pt);
  SetBkColor(dc, g_color_btnface);
  RectUA *traits = box_around(window, TRAIT_FIRST, TRAIT_LAST, PAGE2_FRAME_AT, PAGE2_BOX_AT);
  CALL(inflate_rect, bp_near(PAGE2_FRAME_AT), line_height() + 2, line_height() >> 1);
  traits->top = (int16_t)(traits->top - ABOVE_TRAITS);
  CALL(draw_edge, dc, bp_near(PAGE2_FRAME_AT), -1);
  draw_title(dc, traits, DS_TEXT_BUFFER, load_text(TITLE_TRAITS));
  GetClientRect(window, bp_far(PAGE2_BOX_AT));
  box->top = (int16_t)(traits->bottom + DESCRIPTION_INDENT);
  box->left = (int16_t)(box->left + DESCRIPTION_INDENT);
  box->right = (int16_t)(box->right - DESCRIPTION_INDENT);
  GetWindowRect(GetDlgItem(window, HELP_BUTTON), bp_far(PAGE2_FRAME_AT));
  ScreenToClient(window, bp_far(PAGE2_FRAME_AT));
  box->bottom = (int16_t)(traits->top - ABOVE_BUTTONS);
  CALL(draw_edge, dc, bp_near(PAGE2_BOX_AT), -1);
  draw_title(dc, box, DS_TEXT_BUFFER, load_text(TITLE_DESCRIPTION));
  const uint16_t first = (uint16_t)(DESCRIPTIONS + DESCRIPTION_PARTS * race_attribute(DS_WIZARD_RACE, RACE_ATTR_PRIMARY_TRAIT));
  uint16_t length = 0;
  for (uint16_t part = 0; part < DESCRIPTION_PARTS; part++)
    length = (uint16_t)(length + CALL16(load_string_near, first + part, bp_near((int16_t)(TEXT_AT + length))));
  draw_description(dc, bp_far(TEXT_AT), length, PAGE2_BOX_AT);
  NEAR_AT(RectUA, DS_DESCRIPTION_BOX) = *box;
  EndPaint(window, bp_far(PAGE2_PAINT_AT));
}
static void init_primary_traits(uint16_t window)
{
  CALL(set_wizard_title, window, g_race_wizard_page);
  CheckRadioButton(window, TRAIT_FIRST, TRAIT_LAST, (int16_t)(TRAIT_FIRST + race_attribute(DS_WIZARD_RACE, RACE_ATTR_PRIMARY_TRAIT)));
  if (g_race_wizard_view_only != 0) disable_controls(window, TRAIT_FIRST, TRAIT_LAST);
  CALL(window_place, window, DS_PAGE_PLACE, 1);
}
/* A race that lives in starbases has no factories and mines: they go back to their default values. */
static void reset_production(void)
{
  enum { DEFAULT_VALUE = 10, DEFAULT_MINE_COST = 5 };
  for (uint16_t attribute = RACE_ATTR_FACTORY_OUTPUT; attribute <= RACE_ATTR_MINES_OPERATED; attribute++)
    set_race_attribute(DS_WIZARD_RACE, attribute, attribute == RACE_ATTR_MINE_COST ? DEFAULT_MINE_COST : DEFAULT_VALUE);
  set_race_trait(DS_WIZARD_RACE, RACE_TRAIT_LIGHT_FACTORIES, 0);
}
static void show_change(uint16_t window)
{
  CALL(redraw_race_points, window);
  InvalidateRect(window, ds_far(DS_DESCRIPTION_BOX), 0);
}
static uint16_t primary_trait_command(uint16_t window, uint16_t id, uint16_t notification)
{
  enum { HELP_TOPIC = 1032 };
  if (common_command(window, id, HELP_TOPIC)) return 1;
  if (notification != BN_CLICKED || id < TRAIT_FIRST || id > TRAIT_LAST) return 0;
  set_race_attribute(DS_WIZARD_RACE, RACE_ATTR_PRIMARY_TRAIT, (int16_t)(id - TRAIT_FIRST));
  if (lives_in_starbases()) reset_production();
  show_change(window);
  return 0;
}

/* RACEWIZARDDLG4: the second page of the race wizard: the primary trait with its description.
 * Tag: 28:0x228c RACEWIZARDDLG4, FAR PASCAL (window, message, wParam, lParam), a dialog procedure. */
DECOMP(28, 0x228c, RACEWIZARDDLG4, FAR_PASCAL)
uint16_t RACEWIZARDDLG4(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 654 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT:
      paint_primary_traits(window);
      answer = 1;
      break;
    case WM_ERASEBKGND:
      erase_page(window, wParam, PAGE2_BOX_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR: answer = color_control(window, wParam, lParam, TRAIT_FIRST, TRAIT_LAST); break;
    case WM_INITDIALOG:
      init_primary_traits(window);
      answer = 1;
      break;
    case WM_COMMAND: answer = primary_trait_command(window, wParam, (uint16_t)(lParam >> 16)); break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- page 3: the lesser traits ---- */

enum {
  LESSER_FIRST = 291, LESSER_LAST = 304, TRAIT_NAMES = 302, TRAIT_DESCRIPTIONS = 316, PAGE3_BOX_AT = -18, PAGE3_CONTROL_AT = -10, PAGE3_PAINT_AT = -50
};
/* The word that counts landings while the orders are carried out holds here the lesser trait whose description is shown. */
#define g_described_trait g_landing_count

static void paint_lesser_traits(uint16_t window)
{
  RectUA *box = &BP_LOCAL(RectUA, PAGE3_BOX_AT);
  const RectUA *control = &BP_LOCAL(RectUA, PAGE3_CONTROL_AT);
  const uint16_t dc = BeginPaint(window, bp_far(PAGE3_PAINT_AT));
  GetClientRect(window, bp_far(PAGE3_BOX_AT));
  CALL(draw_race_points, dc, bp_near(PAGE3_BOX_AT), 0);
  SelectObject(dc, g_font_arial_bold_8pt);
  SetBkColor(dc, g_color_btnface);
  GetWindowRect(GetDlgItem(window, LESSER_LAST), bp_far(PAGE3_CONTROL_AT));
  ScreenToClient(window, bp_far(PAGE3_CONTROL_AT + POINT_SIZE));
  GetClientRect(window, bp_far(PAGE3_BOX_AT));
  box->top = (int16_t)(control->bottom + DESCRIPTION_INDENT);
  box->left = (int16_t)(box->left + DESCRIPTION_INDENT);
  box->right = (int16_t)(box->right - DESCRIPTION_INDENT);
  GetWindowRect(GetDlgItem(window, HELP_BUTTON), bp_far(PAGE3_CONTROL_AT));
  ScreenToClient(window, bp_far(PAGE3_CONTROL_AT));
  box->bottom = (int16_t)(control->top - DESCRIPTION_INDENT);
  CALL(draw_edge, dc, bp_near(PAGE3_BOX_AT), -1);
  RectUA *repaint = &NEAR_AT(RectUA, DS_DESCRIPTION_BOX);
  *repaint = *box;
  repaint->top = (int16_t)(repaint->top - (line_height() >> 1)); /* with the title */
  draw_title(dc, box, DS_TEXT_BUFFER, load_text((uint16_t)(TRAIT_NAMES + g_described_trait)));
  const uint16_t length = load_text((uint16_t)(TRAIT_DESCRIPTIONS + g_described_trait));
  draw_description(dc, ds_far(DS_TEXT_BUFFER), length, PAGE3_BOX_AT);
  EndPaint(window, bp_far(PAGE3_PAINT_AT));
}
static void init_lesser_traits(uint16_t window)
{
  CALL(set_wizard_title, window, g_race_wizard_page);
  g_described_trait = 0;
  for (uint16_t trait = 0; trait < RACE_TRAITS; trait++) {
    const uint16_t box = GetDlgItem(window, (int16_t)(LESSER_FIRST + trait)), name = CALL16(string_by_number, TRAIT_NAMES + trait);
    SetWindowText(box, ds_far(name));
    SendMessage(box, BM_SETCHECK, race_has_trait(DS_WIZARD_RACE, trait), 0);
    if (g_race_wizard_view_only != 0) EnableWindow(box, 0);
  }
  CALL(window_place, window, DS_PAGE_PLACE, 1);
}
static uint16_t lesser_trait_command(uint16_t window, uint16_t id)
{
  enum { HELP_TOPIC = 1041 };
  if (common_command(window, id, HELP_TOPIC)) return 1;
  if (id < LESSER_FIRST || id > LESSER_LAST) return 0;
  const uint16_t on = ask_button(window, id);
  g_described_trait = (uint16_t)(id - LESSER_FIRST);
  set_race_trait(DS_WIZARD_RACE, g_described_trait, on);
  show_change(window);
  return 0;
}

/* RACEWIZARDDLG5: the third page of the race wizard: the lesser traits; the one that was clicked last is described.
 * Tag: 28:0x2694 RACEWIZARDDLG5, FAR PASCAL (window, message, wParam, lParam), a dialog procedure. */
DECOMP(28, 0x2694, RACEWIZARDDLG5, FAR_PASCAL)
uint16_t RACEWIZARDDLG5(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 50 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT:
      paint_lesser_traits(window);
      answer = 1;
      break;
    case WM_ERASEBKGND:
      erase_page(window, wParam, PAGE3_BOX_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR: answer = color_control(window, wParam, lParam, LESSER_FIRST, LESSER_LAST); break;
    case WM_INITDIALOG:
      init_lesser_traits(window);
      answer = 1;
      break;
    case WM_COMMAND: answer = lesser_trait_command(window, wParam); break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- page 6: the research ---- */

enum {
  COST_FIRST = 271, COST_LAST = 288, COSTS = 3 /* expensive, normal, cheap */, HEAD_START_BOX = 291, PAGE6_BOX_AT = -14, PAGE6_CORNER_AT = -22,
  PAGE6_PAINT_AT = -54
};

/* A frame with a title around the three buttons of a field. */
static void draw_field_frame(uint16_t window, uint16_t dc, uint16_t field)
{
  enum { FIELD_NAMES = 84 };
  const uint16_t first = (uint16_t)(COST_FIRST + COSTS * field);
  const RectUA *box = box_around(window, first, (uint16_t)(first + COSTS - 1), PAGE6_BOX_AT, PAGE6_CORNER_AT);
  CALL(inflate_rect, bp_near(PAGE6_BOX_AT), line_height(), line_height() >> 1);
  CALL(draw_edge, dc, bp_near(PAGE6_BOX_AT), -1);
  uint16_t length = load_text((uint16_t)(FIELD_NAMES + field));
  length = (uint16_t)(length + _wsprintf(ds_far((uint16_t)(DS_TEXT_BUFFER + length)), ds_far(DS_WORD_RESEARCH), MK_FP(rt_ss, rt_sp)));
  draw_title(dc, box, DS_TEXT_BUFFER, length);
}
static void paint_research(uint16_t window)
{
  const uint16_t dc = BeginPaint(window, bp_far(PAGE6_PAINT_AT));
  GetClientRect(window, bp_far(PAGE6_CORNER_AT));
  CALL(draw_race_points, dc, bp_near(PAGE6_CORNER_AT), 0);
  SelectObject(dc, g_font_arial_bold_8pt);
  SetBkColor(dc, g_color_btnface);
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) draw_field_frame(window, dc, field);
  EndPaint(window, bp_far(PAGE6_PAINT_AT));
}
static void init_research(uint16_t window)
{
  enum { HEAD_START_TEXT = 1222, HEAD_START = 3, HEAD_START_ALL_TRADES = 4 };
  CALL(set_wizard_title, window, g_race_wizard_page);
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    const uint16_t first = (uint16_t)(COST_FIRST + COSTS * field);
    const int16_t cost = race_attribute(DS_WIZARD_RACE, (uint16_t)(RACE_ATTR_RESEARCH_COSTS + field));
    CheckRadioButton(window, first, (uint16_t)(first + COSTS - 1), (int16_t)(first + cost));
  }
  if (g_race_wizard_view_only != 0) disable_controls(window, COST_FIRST, COST_LAST);
  const bool all_trades = race_attribute(DS_WIZARD_RACE, RACE_ATTR_PRIMARY_TRAIT) == PRIMARY_TRAIT_ALL_TRADES;
  const uint16_t format = CALL16(string_by_number, HEAD_START_TEXT);
  print_int(ds_far(DS_TEXT_BUFFER), format, all_trades ? HEAD_START_ALL_TRADES : HEAD_START);
  SetWindowText(GetDlgItem(window, HEAD_START_BOX), ds_far(DS_TEXT_BUFFER));
  SendMessage(GetDlgItem(window, HEAD_START_BOX), BM_SETCHECK, race_has_trait(DS_WIZARD_RACE, RACE_TRAIT_HEAD_START), 0);
  if (g_race_wizard_view_only != 0) disable_controls(window, HEAD_START_BOX, HEAD_START_BOX);
  CALL(window_place, window, DS_PAGE_PLACE, 1);
}
static uint16_t research_command(uint16_t window, uint16_t id, uint16_t notification)
{
  enum { HELP_TOPIC = 1057 };
  if (common_command(window, id, HELP_TOPIC)) return 1;
  if (notification == BN_CLICKED && id >= COST_FIRST && id <= COST_LAST) {
    const uint16_t button = (uint16_t)(id - COST_FIRST);
    set_race_attribute(DS_WIZARD_RACE, (uint16_t)(RACE_ATTR_RESEARCH_COSTS + button / COSTS), (int16_t)(button % COSTS));
  } else if (id == HEAD_START_BOX) {
    set_race_trait(DS_WIZARD_RACE, RACE_TRAIT_HEAD_START, ask_button(window, id));
  } else {
    return 0;
  }
  CALL(redraw_race_points, window);
  return 0;
}

/* RACEWIZARDDLG6: the sixth page of the race wizard: what research costs in each field, and whether expensive fields start at a higher level.
 * Tag: 28:0x29a4 RACEWIZARDDLG6, FAR PASCAL (window, message, wParam, lParam), a dialog procedure. */
DECOMP(28, 0x29a4, RACEWIZARDDLG6, FAR_PASCAL)
uint16_t RACEWIZARDDLG6(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 54 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t control = (uint16_t)lParam;
  uint16_t answer = 0;
  switch (message) {
    case WM_PAINT:
      paint_research(window);
      answer = 1;
      break;
    case WM_ERASEBKGND:
      erase_page(window, wParam, PAGE6_CORNER_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (is_control(window, control, COST_FIRST, COST_LAST)) answer = use_page_color(wParam);
      else answer = color_control(window, wParam, lParam, HEAD_START_BOX, HEAD_START_BOX);
      break;
    case WM_INITDIALOG:
      init_research(window);
      answer = 1;
      break;
    case WM_COMMAND: answer = research_command(window, wParam, (uint16_t)(lParam >> 16)); break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- the points in the corner of every page, and the title ---- */

/* The large font of the points while it is selected, and the room that they need. */
struct PointsFont { uint16_t request, handle, old_font; int16_t width, height; };

static struct PointsFont select_points_font(uint16_t dc, uint16_t request, uint16_t face, uint16_t widest, int16_t metrics_at)
{
  enum { HEIGHT = -24, WIDEST_LENGTH = 6, MARGIN = 8, EXTERNAL_LEADING = 8 };
  struct FontRequest *wanted = &NEAR_AT(struct FontRequest, request);
  wanted->height = HEIGHT;
  strcpy((void *)wanted->face, LINN(face));
  struct PointsFont font = {.request = request, .handle = CreateFontIndirect(ds_far(request))};
  font.old_font = SelectObject(dc, font.handle);
  GetTextMetrics(dc, bp_far(metrics_at));
  font.height = (int16_t)(BP_LOCAL(int16_ua, metrics_at) + BP_LOCAL(int16_ua, metrics_at + EXTERNAL_LEADING));
  font.width = (int16_t)(text_width(dc, widest, WIDEST_LENGTH) + MARGIN);
  return font;
}
static void free_points_font(uint16_t dc, const struct PointsFont *font)
{
  SelectObject(dc, font->old_font);
  DeleteObject(font->handle);
  LocalFree(font->request);
}
/* From the client area of the page to its upper right corner, where the points stand. */
static void fit_points_box(RectUA *box, const struct PointsFont *font)
{
  enum { MARGIN = 4 };
  box->left = (int16_t)(box->right - font->width);
  box->bottom = (int16_t)(box->top + font->height + MARGIN);
}

/* redraw_race_points: have the points of the race drawn again after a change.
 * Tag: 28:0x36cc FUN_10d8_36cc, FAR CDECL (window); no result.
 * The room is measured in the plain font of the game, though the points are drawn in the bold one. */
DECOMP(28, 0x36cc, redraw_race_points, FAR_CDECL)
void redraw_race_points(uint16_t window)
{
  enum { FRAME = 52, BOX_AT = -20, METRICS_AT = -52 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t request = LocalAlloc(LMEM_ZEROINIT, LOGFONT16_SIZE), dc = GetDC(window);
  const struct PointsFont font = select_points_font(dc, request, DS_FACE_NAME, DS_WIDEST_POINTS, METRICS_AT);
  GetClientRect(window, bp_far(BOX_AT));
  fit_points_box(&BP_LOCAL(RectUA, BOX_AT), &font);
  free_points_font(dc, &font);
  ReleaseDC(window, dc);
  InvalidateRect(window, bp_far(BOX_AT), 1);
  FRAME_LEAVE();
}

/* Two lines, a thick one inside a thin one, on the left of the points and below them. */
static void draw_points_corner(uint16_t dc, const RectUA *box)
{
  enum { THICK = 2, OUTSIDE = 4 };
  const int16_t left = box->left, bottom = box->bottom, width = diff16(box->right, left);
  PatBlt(dc, (int16_t)(left - 1), 0, 1, (int16_t)(bottom + 1), BLACKNESS);
  PatBlt(dc, (int16_t)(left - OUTSIDE), 0, THICK, (int16_t)(bottom + OUTSIDE), BLACKNESS);
  PatBlt(dc, left, bottom, width, 1, BLACKNESS);
  PatBlt(dc, (int16_t)(left - THICK), (int16_t)(bottom + THICK), (int16_t)(width + THICK), THICK, BLACKNESS);
}

/* draw_race_points: draw the advantage points that are left in the upper right corner of a page, dark red when there are too few.
 * Tag: 28:0x37ac FUN_10d8_37ac, FAR CDECL (dc, client area: near pointer to a rectangle, race: near pointer to a Player, or 0 for the race of the
 * wizard); no result. */
DECOMP(28, 0x37ac, draw_race_points, FAR_CDECL)
void draw_race_points(uint16_t dc, uint16_t client, uint16_t race)
{
  enum { FRAME = 58, BOX_AT = -24, METRICS_AT = -56, DARK_RED = 127, FIRST_LINE = 3, ADVANTAGE_LENGTH = 9, POINTS_LEFT_LENGTH = 11, GAP = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  RectUA *box = &BP_LOCAL(RectUA, BOX_AT);
  const uint16_t request = LocalAlloc(LMEM_ZEROINIT, LOGFONT16_SIZE);
  const struct PointsFont font = select_points_font(dc, request, DS_POINTS_FACE, DS_WIDEST_POINTS_AGAIN, METRICS_AT);
  *box = NEAR_AT(RectUA, client);
  fit_points_box(box, &font);
  const int16_t points = CALLS(race_points, race != 0 ? race : DS_WIZARD_RACE);
  const uint16_t old_mode = SetBkMode(dc, OPAQUE);
  const uint32_t old_text_color = SetTextColor(dc, points < 0 ? DARK_RED : 0), old_color = SetBkColor(dc, g_color_btnface);
  print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, (uint16_t)points);
  CALL(draw_text_in_rect, dc, bp_near(BOX_AT), DS_TEXT_BUFFER, -1);
  SetTextColor(dc, 0);
  SelectObject(dc, g_font_arial_bold_8pt);
  const int16_t caption_width = text_width(dc, DS_POINTS_LEFT, POINTS_LEFT_LENGTH);
  CALL(draw_text_right, dc, box->left, FIRST_LINE, DS_ADVANTAGE, ADVANTAGE_LENGTH, 0);
  CALL(draw_text_right, dc, box->left, line_height() + FIRST_LINE, DS_POINTS_LEFT_AGAIN, POINTS_LEFT_LENGTH, 0);
  box->left = (int16_t)(box->left - (caption_width + GAP));
  draw_points_corner(dc, box);
  SetBkColor(dc, old_color);
  SetTextColor(dc, old_text_color);
  SetBkMode(dc, old_mode);
  free_points_font(dc, &font);
  FRAME_LEAVE();
}

/* set_wizard_title: put the number of the page into the title of the wizard.
 * Tag: 28:0x3b38 FUN_10d8_3b38, FAR CDECL (window, page); no result. There is another title when the race is only shown. */
DECOMP(28, 0x3b38, set_wizard_title, FAR_CDECL)
void set_wizard_title(uint16_t window, uint16_t page)
{
  enum { FRAME = 50, FORMAT_AT = -50, TITLE_TEXT = 266 };
  FRAME_ENTER(FRAME);
  CALL(load_string_near, TITLE_TEXT + g_race_wizard_view_only, bp_near(FORMAT_AT));
  print_int(ds_far(DS_TEXT_BUFFER), bp_near(FORMAT_AT), page);
  SetWindowText(window, ds_far(DS_TEXT_BUFFER));
  FRAME_LEAVE();
}

/* ---- the race file ---- */

/* save_race_file: ask for a file name and write a race into that file.
 * Tag: 28:0x39d8 FUN_10d8_39d8, FAR CDECL (name: near pointer to the proposed name or 0, race: near pointer to a Player); AX = 1 when it was written.
 * The name without its directory is proposed the next time. */
DECOMP(28, 0x39d8, save_race_file, FAR_CDECL)
uint16_t save_race_file(uint16_t name, uint16_t race)
{
  enum {
    FRAME = 1096, DIALOG_AT = -72, FILE_AT = -328, DIRECTORY_AT = -584, FILTER_AT = -840, TITLE_AT = -1096, NAME_ROOM_BYTES = 256, FILTER_BYTES = 24,
    FLAGS = OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOREADONLYRETURN, RACE_FILE = 5, CANNOT_CREATE = 263
  };
  FRAME_ENTER_REGS(FRAME, 2);
  uint8_t *file = &BP_LOCAL(uint8_t, FILE_AT), *filter = &BP_LOCAL(uint8_t, FILTER_AT);
  if (name != 0) strcpy((void *)file, LINN(name));
  else file[0] = 0;
  BP_LOCAL(uint8_t, DIRECTORY_AT) = 0;
  memcpy(filter, LINN(DS_RACE_FILTER), FILTER_BYTES);
  for (uint8_t *c = filter; *c != 0; c++)
    if (*c == '|') *c = 0;
  OPENFILENAME16 *dialog = LIN(bp_far(DIALOG_AT));
  memset(dialog, 0, sizeof *dialog);
  dialog->lStructSize = sizeof *dialog;
  dialog->hwndOwner = g_race_wizard_parent;
  dialog->lpstrFilter = bp_far(FILTER_AT);
  dialog->nFilterIndex = 1;
  dialog->lpstrFile = bp_far(FILE_AT);
  dialog->nMaxFile = NAME_ROOM_BYTES;
  dialog->lpstrFileTitle = bp_far(TITLE_AT);
  dialog->nMaxFileTitle = NAME_ROOM_BYTES;
  dialog->lpstrInitialDir = bp_far(DIRECTORY_AT);
  dialog->lpstrDefExt = ds_far(DS_RACE_EXTENSION);
  dialog->Flags = FLAGS;
  uint16_t saved = 0;
  if (GetSaveFileName(bp_far(DIALOG_AT)) != 0) {
    saved = CALL16(create_player_file, RACE_FILE, NO_PLAYER, bp_near(FILE_AT)) != 0;
    if (saved != 0) {
      CALL(write_player, race, 0);
      CALL(write_block, BLK_END, 0, ARG32(0));
      CALL(close_read_file);
      strcpy(LINN(DS_RACE_FILE_NAME), (const void *)(file + (int16_t)dialog->nFileOffset));
    } else {
      CALL(show_message, CANNOT_CREATE, MB_ICONHAND);
    }
  }
  FRAME_LEAVE();
  return saved;
}

/* ---- what a race costs ---- */

enum { IMMUNE = -1, FULL_LOW = 0, FULL_CENTER = 50, FULL_HIGH = PERCENT };

/* The values of one environment axis that are looked at. */
struct AxisSamples { int16_t low, width, count; };

static struct AxisSamples axis_samples(const struct Player *race, uint16_t axis, int16_t terraforming)
{
  enum { IMMUNE_VALUE = 50, SAMPLES = 11 };
  if (race->env_center[axis] < 0) return (struct AxisSamples){IMMUNE_VALUE, SAMPLES, 1};
  const int16_t low = (int16_t)(race->env_low[axis] - terraforming), high = (int16_t)(race->env_high[axis] + terraforming);
  const int16_t first = low < 0 ? 0 : low;
  return (struct AxisSamples){first, (int16_t)((high > PERCENT ? PERCENT : high) - first), SAMPLES};
}
/* One of the values, after the planet has been terraformed; `change` tells by how much and keeps its value when nothing can be done. */
static uint8_t sample_value(const struct Player *race, uint16_t axis, struct AxisSamples samples, int16_t n, int16_t terraforming, int16_t *change)
{
  const int16_t center = race->env_center[axis];
  int16_t value = samples.low;
  if (n > 0) value = (int16_t)(value + idiv16((int16_t)(n * samples.width), (int16_t)(samples.count - 1)));
  if (terraforming == 0 || center < 0) return (uint8_t)value;
  const int16_t missing = (int16_t)(center - value);
  if (abs16(missing) <= terraforming) *change = 0;
  else *change = (int16_t)(missing < 0 ? missing + terraforming : missing - terraforming);
  return (uint8_t)(center - *change);
}
/* The square of the value of the planet, less what all the terraforming costs. */
static int32_t rate_planet(int16_t planet_at, const int16_t *changes, int16_t terraforming)
{
  int32_t value = CALLS(planet_value, ARG32(bp_far(planet_at)), 0);
  const int16_t all_changes = (int16_t)(changes[0] + changes[1] + changes[2]);
  if (all_changes > terraforming) {
    value -= all_changes - terraforming;
    if (value < 0) value = 0;
  }
  return mul32(value, value);
}
static Fp80 constant(uint16_t at) { return fp80_from_f64(NEAR_AT(double, at)); }
/* What the sum over an axis counts: the more, the wider the axis is. */
static Fp80 weigh_axis(const struct Player *race, uint16_t axis, struct AxisSamples samples, double sum)
{
  const Fp80 weight = race->env_center[axis] < 0 ? constant(DS_IMMUNE_WIDTH) : fp80_mul(fp80_from_i16(samples.width), constant(DS_ONE_PERCENT));
  return fp80_mul(weight, fp80_from_f64(sum));
}
/* All planets that the race could find, terraformed by so much. */
static Fp80 rate_planets(uint16_t race_at, int16_t planet_at, int16_t terraforming, int16_t weight, int16_t *changes)
{
  enum { IMMUNE_WEIGHT = 11 };
  const struct Player *race = &NEAR_AT(struct Player, race_at);
  uint8_t *environment = BP_LOCAL(struct Planet, planet_at).env_current;
  struct AxisSamples axes[AXES];
  for (uint16_t axis = 0; axis < AXES; axis++) axes[axis] = axis_samples(race, axis, terraforming);
  double gravity_sum = 0;
  for (int16_t i = 0; i < axes[0].count; i++) {
    environment[0] = sample_value(race, 0, axes[0], i, terraforming, &changes[0]);
    double temperature_sum = 0;
    for (int16_t j = 0; j < axes[1].count; j++) {
      environment[1] = sample_value(race, 1, axes[1], j, terraforming, &changes[1]);
      int32_t sum = 0;
      for (int16_t k = 0; k < axes[2].count; k++) {
        environment[2] = sample_value(race, 2, axes[2], k, terraforming, &changes[2]);
        sum = add32(sum, mul32(rate_planet(planet_at, changes, terraforming), weight));
      }
      sum = race->env_center[2] < 0 ? mul32(sum, IMMUNE_WEIGHT) : idiv32(mul32(sum, axes[2].width), PERCENT);
      temperature_sum = fp80_to_f64(fp80_add(fp80_from_i32(sum), fp80_from_f64(temperature_sum)));
    }
    const Fp80 weighed = weigh_axis(race, 1, axes[1], temperature_sum);
    gravity_sum = fp80_to_f64(fp80_add(weighed, fp80_from_f64(gravity_sum)));
  }
  return weigh_axis(race, 0, axes[0], gravity_sum);
}

/* rate_environment: how good the planets of a universe are for a race: the sum over up to 11 values of each environment axis, at the start, after some
 * terraforming and after all that is possible.
 * Tag: 28:0x3278 FUN_10d8_3278, FAR CDECL (race: near pointer to a Player); DX:AX = the rating.
 * The race takes the place of player 0 for the time being, because planet_value asks for a player. */
DECOMP(28, 0x3278, rate_environment, FAR_CDECL)
int32_t rate_environment(uint16_t race)
{
  enum { FRAME = 326, SAVED_AT = -326, PLANET_AT = -134, STAGES = 3 };
  static const struct { int16_t normal, total, weight; } stages[STAGES] = {{0, 0, 7}, {5, 8, 5}, {15, 17, 6}};
  FRAME_ENTER_REGS(FRAME, 2);
  struct Player *first_player = player_row(0);
  memcpy(&BP_LOCAL(struct Player, SAVED_AT), first_player, sizeof *first_player);
  const bool total_terraforming = race_has_trait(race, RACE_TRAIT_TOTAL_TERRAFORMING) != 0;
  memmove(first_player, &NEAR_AT(struct Player, race), sizeof *first_player);
  int16_t changes[AXES] = {0, 0, 0};
  Fp80 rating = fp80_from_f64(0);
  for (uint16_t stage = 0; stage < STAGES; stage++) {
    const int16_t terraforming = total_terraforming ? stages[stage].total : stages[stage].normal;
    const Fp80 before = fp80_from_f64(fp80_to_f64(rating));
    rating = fp80_add(rate_planets(race, PLANET_AT, terraforming, stages[stage].weight, changes), before);
  }
  memcpy(first_player, &BP_LOCAL(struct Player, SAVED_AT), sizeof *first_player);
  const int32_t rounded = fp80_to_i32_ftol(fp80_add(fp80_mul(rating, constant(DS_A_TENTH)), constant(DS_HALF)));
  FRAME_LEAVE();
  return rounded;
}

/* Three tables of words in the code segment. */
enum { CS_RESEARCH_POINTS = 706, CS_LESSER_TRAIT_POINTS = 720, CS_PRIMARY_TRAIT_POINTS = 748 };
static int16_t points_table(uint16_t table, int16_t n) { return *FAR_AT(const int16_ua, MK_FP(SEG_SEL(28), (uint16_t)(table + n * 2))); }

/* The points that every race starts with, and more for one that grows slowly. */
static int32_t starting_points(int16_t growth)
{
  enum { START = 1650, SLOW = 5, FOR_SLOW = 4200, FIRST_MEDIUM = 6 };
  static const int16_t medium[] = {5250, 3900, 2250, 1875};
  if (growth <= SLOW) return START + (SLOW + 1 - growth) * FOR_SLOW;
  const uint16_t n = (uint16_t)(growth - FIRST_MEDIUM);
  return n < sizeof medium / sizeof medium[0] ? medium[n] : START;
}
/* How much the good planets weigh, by the growth of the race. */
static int16_t growth_weight(int16_t growth)
{
  enum { SLOW = 5, MEDIUM = 13, FASTEST = 20, FASTEST_WEIGHT = 45, FAST_OFFSET = 6 };
  if (growth <= SLOW) return growth;
  if (growth <= MEDIUM) return (int16_t)(2 * growth - SLOW);
  return growth < FASTEST ? (int16_t)(3 * (growth - FAST_OFFSET)) : FASTEST_WEIGHT;
}
/* Pays for the distance of the ideal values from the middle; immunities cost something from the second on. */
static int32_t environment_points(const struct Player *race, int16_t *immunities)
{
  enum { MIDDLE = 50, FOR_DISTANCE = 4, FOR_IMMUNITIES = 150 };
  int32_t points = 0;
  *immunities = 0;
  for (uint16_t axis = 0; axis < AXES; axis++) {
    if (race->env_center[axis] < 0) ++*immunities;
    else points += abs16((int16_t)(race->env_center[axis] - MIDDLE)) * FOR_DISTANCE;
  }
  return *immunities > 1 ? points - FOR_IMMUNITIES : points;
}
/* Many good factories cost more for a race that grows fast. */
static int32_t factory_growth_points(uint16_t race, int16_t growth, int16_t immunities)
{
  enum { NORMAL = 10, FOR_IMMUNE = 2, FOR_OTHERS = 9 };
  int16_t operated = race_attribute(race, RACE_ATTR_FACTORIES_OPERATED), output = race_attribute(race, RACE_ATTR_FACTORY_OUTPUT);
  if (operated <= NORMAL && output <= NORMAL) return 0;
  operated = (int16_t)(operated > NORMAL ? operated - NORMAL + 1 : 1);
  output = (int16_t)(output > NORMAL ? output - NORMAL + 1 : 1);
  output = (int16_t)(output * (race_attribute(race, RACE_ATTR_PRIMARY_TRAIT) == PRIMARY_TRAIT_HYPER_EXPANSION ? 3 : 2));
  return -idiv32(mul32(mul32(output, operated), growth), immunities >= 2 ? FOR_IMMUNE : FOR_OTHERS);
}
static int16_t colonist_points(uint16_t race)
{
  enum { MOST = 25, NORMAL = 10, FOR_EACH = 120, BEST = 7, FOR_BEST = -2400, FOR_8 = -1260, FOR_9 = -600 };
  const int16_t colonists = race_attribute(race, RACE_ATTR_COLONISTS_PER_RESOURCE);
  if (colonists <= BEST) return FOR_BEST;
  if (colonists == BEST + 1) return FOR_8;
  if (colonists == BEST + 2) return FOR_9;
  return (int16_t)(((colonists > MOST ? MOST : colonists) - NORMAL) * FOR_EACH);
}
/* How far an attribute is below its normal value. */
static int16_t below_normal(uint16_t race, uint16_t attribute, int16_t normal) { return (int16_t)(normal - race_attribute(race, attribute)); }
/* A number that costs more on one side of the normal value than on the other. */
static int16_t two_sided(int16_t below, int16_t for_below, int16_t for_above) { return (int16_t)(below * (below > 0 ? for_below : for_above)); }

enum { NORMAL_VALUE = 10, FOR_OPERATED_BELOW = 40, FOR_OPERATED_ABOVE = 35, FOR_OUTPUT_BELOW = 100 };
static int16_t factory_points(uint16_t race)
{
  enum { FOR_OUTPUT_ABOVE = 121, FOR_DEAR = -55, FOR_CHEAP = -60, MOST = 700, FOR_GOOD_OUTPUT = 60 };
  enum { MANY = -7, VERY_MANY = -11, NEARLY_ALL = -14, FOR_MANY = 30, FOR_VERY_MANY = 45, FOR_ALL = -360 };
  const int16_t output = below_normal(race, RACE_ATTR_FACTORY_OUTPUT, NORMAL_VALUE), cost = below_normal(race, RACE_ATTR_FACTORY_COST, NORMAL_VALUE);
  const int16_t operated = below_normal(race, RACE_ATTR_FACTORIES_OPERATED, NORMAL_VALUE);
  int16_t points = two_sided(output, FOR_OUTPUT_BELOW, FOR_OUTPUT_ABOVE);
  points = (int16_t)(points + cost * (cost < 0 ? FOR_DEAR : cost * FOR_CHEAP));
  points = (int16_t)(points + two_sided(operated, FOR_OPERATED_BELOW, FOR_OPERATED_ABOVE));
  if (points > MOST) points = (int16_t)((points - MOST) / 3 + MOST);
  if (operated < NEARLY_ALL) points = (int16_t)(points + FOR_ALL);
  else if (operated < VERY_MANY) points = (int16_t)(points + (operated - MANY) * FOR_VERY_MANY);
  else if (operated <= MANY) points = (int16_t)(points + (operated - MANY - 1) * FOR_MANY);
  if (output <= -3) points = (int16_t)(points + (output + 2) * FOR_GOOD_OUTPUT);
  return points;
}
static int16_t mine_points(uint16_t race)
{
  enum { FOR_OUTPUT_ABOVE = 169, NORMAL_COST = 3, FOR_COST = -65, FOR_NOT_CHEAP = 80, FOR_CHEAP = -360 };
  const int16_t output = below_normal(race, RACE_ATTR_MINE_OUTPUT, NORMAL_VALUE), cost = below_normal(race, RACE_ATTR_MINE_COST, NORMAL_COST);
  const int16_t operated = below_normal(race, RACE_ATTR_MINES_OPERATED, NORMAL_VALUE);
  return (int16_t)(two_sided(output, FOR_OUTPUT_BELOW, FOR_OUTPUT_ABOVE) + (cost > 0 ? FOR_CHEAP : cost * FOR_COST + FOR_NOT_CHEAP) +
                   two_sided(operated, FOR_OPERATED_BELOW, FOR_OPERATED_ABOVE));
}
/* The lesser traits: each has its price; many of them, or many more of one kind than of the other, cost more. */
static int32_t lesser_trait_points(uint16_t race, int16_t primary)
{
  enum { FREE_TRAITS = 4, FOR_MANY = 10, FREE_DIFFERENCE = 3, FOR_BAD = 60, FOR_GOOD = 40, NO_SCANNERS_PACKETS = 280, NO_SCANNERS_STEALTH = 200, NO_SCANNERS_ALL = 40 };
  int32_t points = 0;
  int16_t good = 0, bad = 0;
  for (uint16_t trait = 0; trait < RACE_TRAITS; trait++) {
    if (race_has_trait(race, trait) == 0) continue;
    const int16_t price = points_table(CS_LESSER_TRAIT_POINTS, (int16_t)trait);
    if (price < 0) good++;
    else bad++;
    points += price;
  }
  const int16_t all = (int16_t)(good + bad);
  if (all > FREE_TRAITS) points -= all * (all - FREE_TRAITS) * FOR_MANY;
  if (bad - good > FREE_DIFFERENCE) points -= (bad - good - FREE_DIFFERENCE) * FOR_BAD;
  if (good - bad > FREE_DIFFERENCE) points -= (good - bad - FREE_DIFFERENCE) * FOR_GOOD;
  if (race_has_trait(race, RACE_TRAIT_NO_ADVANCED_SCANNERS) != 0) {
    if (primary == PRIMARY_TRAIT_PACKET_PHYSICS) points -= NO_SCANNERS_PACKETS;
    if (primary == PRIMARY_TRAIT_SUPER_STEALTH) points -= NO_SCANNERS_STEALTH;
    if (primary == PRIMARY_TRAIT_ALL_TRADES) points -= NO_SCANNERS_ALL;
  }
  return points;
}
static int32_t research_points(uint16_t race)
{
  enum { FOR_CHEAP = 130, ALL_CHEAP = 6, BACK_FOR_6 = 1430, BACK_FOR_5 = 520, VERY_DEAR = -4, GOOD_COLONISTS = 10, FOR_GOOD_COLONISTS = 190 };
  int16_t cheap = 0;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) cheap = (int16_t)(cheap + race_attribute(race, (uint16_t)(RACE_ATTR_RESEARCH_COSTS + field)) - 1);
  if (cheap > 0) return (int16_t)(cheap * cheap * -FOR_CHEAP) + (cheap == ALL_CHEAP ? BACK_FOR_6 : cheap == ALL_CHEAP - 1 ? BACK_FOR_5 : 0);
  if (cheap == 0) return 0;
  const bool good_colonists = cheap < VERY_DEAR && race_attribute(race, RACE_ATTR_COLONISTS_PER_RESOURCE) < GOOD_COLONISTS;
  return points_table(CS_RESEARCH_POINTS, (int16_t)-cheap) - (good_colonists ? FOR_GOOD_COLONISTS : 0);
}

/* race_points: count the advantage points that a race has left; below 0 it is not allowed.
 * Tag: 28:0x2d30 FUN_10d8_2d30, FAR CDECL (race: near pointer to a Player); DX:AX = the points (the callers use AX). */
DECOMP(28, 0x2d30, race_points, FAR_CDECL)
int32_t race_points(uint16_t race)
{
  enum { FRAME = 26, FASTEST = 20, RATING_UNIT = 2000, RATING_SHARE = 24, FOR_LIGHT_FACTORIES = 175, FOR_HEAD_START = 180, FOR_CHEAP_ENERGY = 100, CHEAP = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Player *row = &NEAR_AT(struct Player, race);
  const int16_t primary = race_attribute(race, RACE_ATTR_PRIMARY_TRAIT);
  const int32_t rating = idiv32((int32_t)CALL(rate_environment, race), RATING_UNIT);
  const int16_t growth = row->growth_rate > FASTEST ? FASTEST : row->growth_rate < 1 ? 1 : row->growth_rate;
  int16_t immunities;
  int32_t points = starting_points(growth) - idiv32(mul32(rating, growth_weight(growth)), RATING_SHARE);
  points += environment_points(row, &immunities);
  points += factory_growth_points(race, growth, immunities) + colonist_points(race) + factory_points(race);
  if (race_has_trait(race, RACE_TRAIT_LIGHT_FACTORIES) != 0) points -= FOR_LIGHT_FACTORIES;
  points += mine_points(race) - points_table(CS_PRIMARY_TRAIT_POINTS, primary);
  points += lesser_trait_points(race, primary) + research_points(race);
  if (race_has_trait(race, RACE_TRAIT_HEAD_START) != 0) points -= FOR_HEAD_START;
  /* a race that lives in starbases gets its resources from its energy technology */
  if (primary == PRIMARY_TRAIT_ALTERNATE_REALITY && race_attribute(race, RACE_ATTR_RESEARCH_COSTS) == CHEAP) points -= FOR_CHEAP_ENERGY;
  FRAME_LEAVE();
  return points / 3;
}

/* race_growth_rate: the population growth of a player's race in percent per year, twice as much for a race with hyper expansion.
 * Tag: 28:0x41d4 FUN_10d8_41d4, FAR CDECL (player); AX = the percentage. */
DECOMP(28, 0x41d4, race_growth_rate, FAR_CDECL)
int16_t race_growth_rate(uint16_t player)
{
  FRAME_ENTER_REGS(2, 1);
  const uint16_t race = (uint16_t)(DS_PLAYERS + player * sizeof(struct Player));
  const int16_t rate = NEAR_AT(struct Player, race).growth_rate, trait = (int16_t)CALL16(race_attribute, race, RACE_ATTR_PRIMARY_TRAIT);
  FRAME_LEAVE();
  return (int16_t)(trait == PRIMARY_TRAIT_HYPER_EXPANSION ? 2 * rate : rate);
}

/* ---- a random race ---- */

enum { FEWEST_POINTS = 0, MOST_POINTS = 50, ALL_VALUES = 101 };

static int16_t roll(int16_t below) { return CALLS(random_below, below); }
static void set_axis(struct Player *race, uint16_t axis, int16_t low, int16_t center, int16_t high)
{
  race->env_low[axis] = (int8_t)low;
  race->env_center[axis] = (int8_t)center;
  race->env_high[axis] = (int8_t)high;
}
static void make_immune(struct Player *race, uint16_t axis) { set_axis(race, axis, IMMUNE, IMMUNE, IMMUNE); }
static void take_all_values(struct Player *race, uint16_t axis) { set_axis(race, axis, FULL_LOW, FULL_CENTER, FULL_HIGH); }

/* Some axes take all values; the others keep the range that the race had before. */
static void widen_some_axes(struct Player *race)
{
  for (uint16_t axis = 0; axis < AXES; axis++) {
    bool keep = roll(2) != 0;
    if (axis == AXES - 1 && race->env_center[0] == race->env_center[1]) keep = race->env_center[0] != 0;
    if (keep) race->growth_rate = (int8_t)(roll(4) + 2); /* of no use, the growth is chosen again */
    else take_all_values(race, axis);
  }
}
/* Ranges of a random width at a random place; sometimes one axis is special. */
static void choose_ranges(struct Player *race, int16_t kind)
{
  enum { WIDTHS = 40, NARROWEST = 10, WITH_IMMUNITY = 12, WITH_ALL_VALUES = 14, WITH_NARROW = 17, NARROW_PLACES = 81, NARROW_WIDTH = 20 };
  for (uint16_t axis = 0; axis < AXES; axis++) {
    const int16_t half = (int16_t)(roll(WIDTHS) + NARROWEST), low = roll((int16_t)(ALL_VALUES - 2 * half));
    set_axis(race, axis, low, (int16_t)(low + half), (int16_t)(low + 2 * half));
  }
  if (kind >= WITH_NARROW) return;
  const uint16_t axis = (uint16_t)roll(AXES);
  if (kind < WITH_IMMUNITY) {
    make_immune(race, axis);
  } else if (kind < WITH_ALL_VALUES) {
    take_all_values(race, axis);
  } else {
    const int16_t low = roll(NARROW_PLACES);
    set_axis(race, axis, low, (int16_t)(low + NARROW_WIDTH / 2), (int16_t)(low + NARROW_WIDTH));
  }
}
static void choose_environment(struct Player *race)
{
  enum { KINDS = 25, ALL_IMMUNE = 4, ALL_VALUES_KIND = 7, SOME_AXES = 9 };
  const int16_t kind = roll(KINDS);
  int16_t slowest = 2, rates = 4;
  if (kind < ALL_IMMUNE) {
    for (uint16_t axis = 0; axis < AXES; axis++) make_immune(race, axis);
  } else if (kind < ALL_VALUES_KIND) {
    for (uint16_t axis = 0; axis < AXES; axis++) take_all_values(race, axis);
    slowest = 3;
  } else if (kind < SOME_AXES) {
    widen_some_axes(race);
    rates = 5;
  } else {
    choose_ranges(race, kind);
    slowest = 7;
    rates = 9;
  }
  race->growth_rate = (int8_t)(roll(rates) + slowest);
}
static void choose_attributes(uint16_t race)
{
  enum { SPARE_USES = 5, ATTRIBUTES_OF_PAGES = 8 };
  int8_t *attributes = NEAR_AT(struct Player, race).attrs;
  if (roll(3) == 0) {
    memcpy(attributes, NEAR_AT(struct Player, DS_STANDARD_RACES).attrs, RACE_ATTR_SPARE_POINTS);
    attributes[RACE_ATTR_SPARE_POINTS] = (int8_t)roll(SPARE_USES);
    return;
  }
  for (uint16_t n = 0; n < ATTRIBUTES_OF_PAGES; n++) {
    const int16_t lowest = table_value(CS_LOWEST, n), highest = table_value(CS_HIGHEST, n);
    attributes[n] = (int8_t)(lowest + roll((int16_t)(highest - lowest + 1)));
  }
}
static void choose_traits(uint16_t race)
{
  enum { PRIMARY_TRAITS = 10 };
  const bool mixed_costs = roll(COSTS) != 0;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++)
    set_race_attribute(race, (uint16_t)(RACE_ATTR_RESEARCH_COSTS + field), mixed_costs ? roll(COSTS) : 1);
  set_race_attribute(race, RACE_ATTR_PRIMARY_TRAIT, roll(PRIMARY_TRAITS));
  const bool lesser_traits = roll(4) != 0;
  for (uint16_t trait = 0; trait < RACE_TRAITS; trait++) set_race_trait(race, trait, lesser_traits ? (uint16_t)roll(2) : 0);
  set_race_trait(race, RACE_TRAIT_HEAD_START, (uint16_t)roll(2));
  set_race_trait(race, RACE_TRAIT_LIGHT_FACTORIES, (uint16_t)roll(2));
}
static void choose_name(struct Player *race)
{
  enum { RANDOM_NAMES = 24 };
  if (strcmp((const void *)race->name, LINN(DS_RANDOM)) == 0) strcpy((void *)race->name, LINN(g_random_race_names[roll(RANDOM_NAMES)]));
}

/* How far the points of the race are from the allowed ones, as a number that shall go down. */
static int16_t points_excess(int16_t points)
{
  const int16_t too_many = (int16_t)(points - MOST_POINTS), too_few = (int16_t)-points;
  return too_many < too_few ? too_few : too_many;
}
static bool is_better(uint16_t race, int16_t excess) { return points_excess(CALLS(race_points, race)) < excess; }

/* The try_ functions change one thing of the race and take it back when that did not help. */
static void try_research_cost(uint16_t race, int16_t excess)
{
  const uint16_t attribute = (uint16_t)(RACE_ATTR_RESEARCH_COSTS + roll(TECH_FIELD_COUNT));
  int8_t *cost = &NEAR_AT(struct Player, race).attrs[attribute];
  const int8_t before = *cost;
  if (before > 0) {
    *cost = (int8_t)(before - 1);
    if (is_better(race, excess)) return;
    *cost = before;
  }
  if (before < COSTS - 1) {
    *cost = (int8_t)(before + 1);
    if (is_better(race, excess)) return;
    *cost = before;
  }
}
static void try_lesser_trait(uint16_t race, int16_t excess)
{
  const uint16_t trait = (uint16_t)roll(RACE_TRAITS), before = race_has_trait(race, trait);
  for (uint16_t on = 0; on <= 1; on++) {
    set_race_trait(race, trait, on);
    if (is_better(race, excess)) return;
  }
  set_race_trait(race, trait, before);
}
static void try_attribute(uint16_t race, int16_t excess)
{
  const uint16_t attribute = (uint16_t)roll(RACE_ATTR_SPARE_POINTS);
  const int16_t before = race_attribute(race, attribute);
  for (int16_t step = -1; step <= 1; step += 2) {
    set_race_attribute(race, attribute, (int16_t)(before + step));
    if (is_better(race, excess)) return;
  }
  set_race_attribute(race, attribute, before);
}
static void try_growth(uint16_t race, int16_t excess)
{
  enum { FASTEST = 15 };
  int8_t *growth = &NEAR_AT(struct Player, race).growth_rate;
  const int8_t before = *growth;
  if (before > 1) {
    *growth = (int8_t)(before - 1);
    if (is_better(race, excess)) return;
  }
  if (before < FASTEST) {
    *growth = (int8_t)(before + 1);
    if (is_better(race, excess)) return;
  }
  *growth = before;
}
/* An immunity becomes a range, a range becomes an immunity. */
static void try_immunity(uint16_t race, int16_t excess)
{
  enum { PLACES = 31, HALF_WIDTH = 35 };
  struct Player *row = &NEAR_AT(struct Player, race);
  const uint16_t axis = (uint16_t)roll(AXES);
  const int8_t low = row->env_low[axis], center = row->env_center[axis], high = row->env_high[axis];
  if (center < 0) {
    const int16_t place = roll(PLACES);
    set_axis(row, axis, place, (int16_t)(place + HALF_WIDTH), (int16_t)(place + 2 * HALF_WIDTH));
    if (!is_better(race, excess)) make_immune(row, axis);
  } else {
    make_immune(row, axis);
    if (!is_better(race, excess)) set_axis(row, axis, low, center, high);
  }
}
/* One random step towards the allowed points. */
static void improve_race(uint16_t race, int16_t excess)
{
  enum { STEPS = 10, RESEARCH_STEPS = 3, TRAIT_STEPS = 6, ATTRIBUTE_STEPS = 9 };
  const int16_t step = roll(STEPS);
  if (step < RESEARCH_STEPS) try_research_cost(race, excess);
  else if (step < TRAIT_STEPS) try_lesser_trait(race, excess);
  else if (step < ATTRIBUTE_STEPS) try_attribute(race, excess);
  else if (roll(2) != 0) try_growth(race, excess);
  else try_immunity(race, excess);
}

/* randomize_race: make up a race for a player who takes a random one: roll everything, then change it step by step until 0 to 50 points are left.
 * Tag: 28:0x3b74 FUN_10d8_3b74, FAR CDECL (race: near pointer to a Player); no result.
 * A race named "Random" gets a name of the list. When 251 steps are not enough it becomes the first standard race with the chosen name. */
DECOMP(28, 0x3b74, randomize_race, FAR_CDECL)
void randomize_race(uint16_t race)
{
  enum { FRAME = 206, MOST_STEPS = 251 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Player *row = &NEAR_AT(struct Player, race);
  choose_environment(row);
  choose_traits(race);
  choose_attributes(race);
  choose_name(row);
  int16_t points = CALLS(race_points, race);
  for (uint16_t step = 0; step < MOST_STEPS && (points < FEWEST_POINTS || points > MOST_POINTS); step++) {
    improve_race(race, points_excess(points));
    points = CALLS(race_points, race);
  }
  if (points < FEWEST_POINTS || points > MOST_POINTS) {
    uint8_t name[NAME_BYTES];
    memcpy(name, row->name, NAME_BYTES);
    memcpy(row, &NEAR_AT(struct Player, DS_STANDARD_RACES), sizeof *row);
    strcpy((void *)row->name, (const void *)name);
  }
  FRAME_LEAVE();
}
