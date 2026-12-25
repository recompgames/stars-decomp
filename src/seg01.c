/* Decompiled code segment 1 (NE segment 1, selector 0x0008).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg01.c.
 *
 * The start of the program: loading the brushes, pens, fonts, pictures and buffers, reading the settings from Stars.ini and creating the
 * main window. */
#include <string.h>

#include "src/pane.h"
#include "src/report.h"

static bool is_between(uint8_t c, uint8_t first, uint8_t last) { return c >= first && c <= last; }
static uint8_t text_char(uint16_t at) { return NEAR_AT(uint8_t, at); }

/* ---- the tiles of the panes ----------------------------------------------------------------------------------------------------------- */
enum { TILE_LETTER_SHIFT = 3, TILE_LETTER_MASK = 120 /* PaneTile.flags: the letter that stands for the tile in Stars.ini, 0 = A */ };

/* apply_tile_letters: put the tiles of a pane in the order that Stars.ini tells.
 * Tag: 1:0x1da0 FUN_1000_1da0, FAR CDECL (letters, tiles: near pointers, number of tiles); no result.
 * A capital letter opens the tile, a small one closes it, a star starts the second column. Tiles without a letter keep their order behind
 * the others. */
DECOMP(1, 0x1da0, apply_tile_letters, FAR_CDECL)
void apply_tile_letters(uint16_t str, uint16_t tab, int16_t n)
{
  enum { CAPITAL = 1, SMALL = 2 }; /* g_crt_letter_kinds */
  struct PaneTile *tiles = &NEAR_AT(struct PaneTile, tab);
  uint16_t column = 0;
  int16_t placed = 0;
  for (; text_char(str) != 0; str++) {
    const int8_t c = (int8_t)text_char(str);
    if (c == '*') column = 1;
    const uint8_t kind = g_crt_letter_kinds[c];
    if (c == '*' || (kind & (CAPITAL | SMALL)) == 0) continue;
    const bool open = (kind & CAPITAL) != 0;
    const int16_t letter = (int16_t)(c - (open ? 'A' : 'a'));
    int16_t found = placed;
    while (found < n && (tiles[found].flags & TILE_LETTER_MASK) >> TILE_LETTER_SHIFT != letter) found++;
    if (letter < 0 || found == n) continue;
    struct PaneTile tile = tiles[found];
    tile.flags = (uint16_t)((tile.flags & ~(TILE_COLUMN | TILE_OPEN)) | column | (open ? TILE_OPEN : 0));
    tiles[found] = tiles[placed];
    tiles[placed++] = tile;
  }
  for (; placed < n; placed++) {
    if ((tiles[placed].flags & TILE_COLUMN) < column) tiles[placed].flags = (uint16_t)((tiles[placed].flags & ~TILE_COLUMN) | column);
  }
}

/* lay_out_tiles: compute the first places of the tiles of both panes.
 * Tag: 1:0x0bb4 FUN_1000_0bb4, FAR CDECL (); no result.
 * Before the call `top` holds the number of text lines in the tile and `height` the pixels besides them. */
DECOMP(1, 0x0bb4, lay_out_tiles, FAR_CDECL)
void lay_out_tiles(void)
{
  enum { PANES = 2, GAP = 4, CLOSED_EXTRA = 7 };
  for (uint16_t pane = 0; pane < PANES; pane++) {
    struct PaneTile *tile = &NEAR_AT(struct PaneTile, pane == 0 ? DS_PLANET_TILES : DS_FLEET_TILES);
    uint16_t column = 0;
    uint16_t top = GAP;
    for (uint16_t left = pane == 0 ? PLANET_TILES : FLEET_TILES; left != 0; left--, tile++) {
      if ((tile->flags & TILE_COLUMN) != column) {
        top = GAP;
        column = tile->flags & TILE_COLUMN;
      }
      tile->height = (uint16_t)(tile->height + (uint32_t)tile->top * g_text_line_height);
      tile->top = top;
      tile->flags &= (uint16_t)~(TILE_HIDE | TILE_VALUES_ONLY);
      top = (uint16_t)(top + ((tile->flags & TILE_OPEN) != 0 ? tile->height + GAP : g_text_line_height + CLOSED_EXTRA));
    }
  }
}

/* ---- fonts ---------------------------------------------------------------------------------------------------------------------------- */
enum { DS_FACE_NAMES = 1738, FACES = 4, FACE_BOLD = 1, FACE_BYTES = 32 }; /* Arial, Arial Bold, Arial Italic, Arial Bold Italic */

static uint16_t face_name(uint16_t face) { return (uint16_t)(DS_FACE_NAMES + face * FACE_BYTES); }
static void set_size(struct FontRequest *request, uint16_t dc, int16_t points) {
  enum { POINTS_PER_INCH = 72 };
  request->height = (int16_t)-MulDiv(points, GetDeviceCaps(dc, LOGPIXELSY), POINTS_PER_INCH);
}
static uint16_t font_of_face(uint16_t request, uint16_t face) {
  strcpy((void *)NEAR_AT(struct FontRequest, request).face, LINN(face_name(face)));
  return CreateFontIndirect(ds_far(request));
}
/* The height of a line in the selected font. */
static uint16_t line_height(uint16_t dc) {
  enum { TEXT_METRIC = -38, EXTERNAL_LEADING = TEXT_METRIC + 8 };
  GetTextMetrics(dc, bp_far(TEXT_METRIC));
  return (uint16_t)(BP_LOCAL(uint16_t, EXTERNAL_LEADING) + BP_LOCAL(uint16_t, TEXT_METRIC));
}

/* create_fonts: make the fonts of the game and measure them.
 * Tag: 1:0x08a4 FUN_1000_08a4, FAR CDECL (dc); always 1.
 * A face that Stars.ini does not name gets its Arial name here. */
DECOMP(1, 0x08a4, create_fonts, FAR_CDECL)
uint16_t create_fonts(uint16_t hdc)
{
  enum { LPTR = 64, FIRST_FACE_TEXT = 1307, UPWARDS = 3150 /* tenths of a degree */, DS_EIGHT_CHARS = 1866 /* "888888kT" */, EIGHT_CHARS = 8 };
  enum { TINY = 6, SMALL = 7, NORMAL = 8, LARGE = 10 }; /* points */
  FRAME_ENTER_REGS(38, 2);
  const uint16_t request = LocalAlloc(LPTR, sizeof(struct FontRequest));
  struct FontRequest *font = &NEAR_AT(struct FontRequest, request);
  for (uint16_t face = 0; face < FACES; face++) {
    if (text_char(face_name(face)) == 0) CALL(load_string_near, FIRST_FACE_TEXT + face, face_name(face));
  }
  set_size(font, hdc, LARGE);
  g_font_arial_10pt = font_of_face(request, 0);
  g_font_arial_bold_10pt = font_of_face(request, FACE_BOLD);
  set_size(font, hdc, TINY);
  g_font_arial_6pt = font_of_face(request, 0);
  set_size(font, hdc, SMALL);
  g_font_arial_7pt = font_of_face(request, 0);
  set_size(font, hdc, NORMAL);
  for (uint16_t face = 0; face < FACES; face++) (&g_font_arial_8pt)[face] = font_of_face(request, face);
  font->escapement = UPWARDS;
  g_font_arial_bold_8pt_rotated = font_of_face(request, FACE_BOLD);
  const uint16_t old_font = SelectObject(hdc, g_font_arial_8pt);
  g_text_line_height = line_height(hdc);
  g_text_width_8_chars = (uint16_t)text_width(hdc, DS_EIGHT_CHARS, EIGHT_CHARS);
  SelectObject(hdc, g_font_arial_7pt);
  g_cell_height_7pt = line_height(hdc);
  SelectObject(hdc, g_font_arial_6pt);
  g_cell_height_6pt = line_height(hdc);
  SelectObject(hdc, g_font_arial_10pt);
  g_cell_height_10pt = line_height(hdc);
  SelectObject(hdc, old_font);
  LocalFree(request);
  FRAME_LEAVE();
  return 1;
}

/* ---- Stars.ini ------------------------------------------------------------------------------------------------------------------------ */
/* String numbers of the names in the file. */
enum {
  INI_WINDOWS = 144, INI_FILE_NAME, INI_MISC, INI_ZIP_ORDERS, INI_MAIN, INI_SHIP_TILES, INI_PLANET_TILES, INI_SCAN_ZOOM, INI_SELECTION, INI_FILES, INI_WAIT,
  INI_FILE_1, INI_TURN, INI_SCAN_MODE, INI_SCAN_FILTER, INI_SCAN_ENEMY_FILTER, INI_SCAN_MINES, INI_SCAN_RADAR, INI_MINERAL_SCALE, INI_LAYOUT,
  INI_GLOBAL_SETTINGS, INI_STYLE1_WIDTH, INI_STYLE1_HEIGHT, INI_STYLE1_HEIGHT2, INI_STYLE2_WIDTH, INI_STYLE2_HEIGHT, INI_STYLE2_HEIGHT2, INI_TOOLBAR,
  INI_GAME_ID, INI_RESOLUTION, INI_DEFAULT_PASSWORD, INI_PROGRESS, INI_BACKUPS, INI_PLANET_WINDOW, INI_FLEET_WINDOW, INI_OTHER_FLEET_WINDOW,
  INI_BATTLE_WINDOW, INI_PLANET_COLUMNS, INI_PLANET_SORT, INI_FLEET_COLUMNS, INI_FLEET_SORT, INI_OTHER_FLEET_COLUMNS, INI_OTHER_FLEET_SORT,
  INI_BATTLE_COLUMNS, INI_BATTLE_SORT, INI_REPORT_GRAPH, INI_SOUND, INI_HISTORY, INI_VCR_SPEED, INI_FONTS, INI_FACE, INI_NEW_REPORTS = 198,
  INI_NO_HOST_NAMES, INI_MESSAGE
};
/* The default values, each a text of its own in DGROUP: "X", " " or "". */
enum {
  DS_NO_PLACE = 1882, DS_NO_SETTINGS = 1884, DS_NO_PLANET_TILES = 1886, DS_NO_SHIP_TILES = 1888, DS_NO_SELECTION = 1890, DS_NO_GAME_ID = 1892,
  DS_NO_FILE_1 = 1894, DS_NO_FILE = 1896, DS_NO_PASSWORD = 1898, DS_NO_FACE = 1899, DS_NO_ZIP_ORDERS = 1900, DS_NO_ZIP_PRODUCTION = 1901
};

/* The place of a window as Stars.ini keeps it: a letter and four numbers of four characters. */
struct WindowPlace {
  int16_ua left, top;
  int16_ua right, bottom; /* the width and height for the main window */
  uint8_t flags;
};
enum { PLACE_MAXIMIZED = 1, PLACE_ICONIC = 2, PLACE_KNOWN = 4, PLACE_FLAGS = 7 };
enum { DS_MAIN_WINDOW_PLACE = 9488, NO_PLACE = -32768 };

static bool parse_place(uint16_t at, int16_t numbers[4])
{
  enum { NUMBERS = 4, CHARACTERS = 4, TEN = 10 };
  for (uint16_t n = 0; n < NUMBERS; n++) {
    bool negative = false;
    int16_t value = 0;
    for (uint16_t left = CHARACTERS; left != 0; left--) {
      const uint8_t c = text_char(at++);
      if (c == '-') negative = true;
      else if (is_between(c, '0', '9')) value = (int16_t)(value * TEN + c - '0');
      else return false;
    }
    numbers[n] = negative ? (int16_t)-value : value;
  }
  return true;
}

/* read_window_place: read the place of a window from Stars.ini.
 * Tag: 1:0x0c36 FUN_1000_0c36, FAR CDECL (section, file, number of the key's string, WindowPlace: near pointers); no result.
 * The letter is M (maximized), I (iconic) or R. Without a valid entry the place is NO_PLACE and only the main window counts as maximized. */
DECOMP(1, 0x0c36, read_window_place, FAR_CDECL)
void read_window_place(uint16_t app, uint16_t file, uint16_t id, uint16_t dest)
{
  enum { KEY = -40, TEXT_SIZE = 20, TEXT_LENGTH = 17 };
  FRAME_ENTER_REGS(40, 2);
  CALL(load_string_near, id, bp_near(KEY));
  const uint16_t length = GetPrivateProfileString(ds_far(app), bp_far(KEY), ds_far(DS_NO_PLACE), ds_far(DS_TEXT_BUFFER), TEXT_SIZE, ds_far(file));
  const uint8_t letter = text_char(DS_TEXT_BUFFER);
  int16_t numbers[] = {NO_PLACE, 0, NO_PLACE, 0};
  int16_t parsed[4];
  uint8_t flags = id == INI_MAIN ? PLACE_MAXIMIZED : 0;
  if (length == TEXT_LENGTH && (letter == 'M' || letter == 'R' || letter == 'I') && parse_place(DS_TEXT_BUFFER + 1, parsed)) {
    memcpy(numbers, parsed, sizeof numbers);
    flags = (uint8_t)(PLACE_KNOWN | (letter == 'M' ? PLACE_MAXIMIZED : 0) | (letter == 'I' ? PLACE_ICONIC : 0));
  }
  struct WindowPlace *place = &NEAR_AT(struct WindowPlace, dest);
  memcpy(place, numbers, sizeof numbers);
  place->flags = (uint8_t)((place->flags & ~PLACE_FLAGS) | flags);
  FRAME_LEAVE();
}

/* The frame of read_ini_settings: the names of the file, the section and the key, and a window place. */
enum { FILE_AT = -68, SECTION_AT = -52, KEY_AT = -36, PLACE_AT = -20 };

static void load_name(int16_t at, uint16_t text_number) { CALL(load_string_near, text_number, bp_near(at)); }
static uint16_t ini_number(uint16_t name, int16_t otherwise) {
  load_name(KEY_AT, name);
  return GetPrivateProfileInt(bp_far(SECTION_AT), bp_far(KEY_AT), otherwise, bp_far(FILE_AT));
}
/* The text of the key that is in the frame; its length. */
static uint16_t text_of_key(uint16_t otherwise, uint32_t to, uint16_t size) {
  return GetPrivateProfileString(bp_far(SECTION_AT), bp_far(KEY_AT), ds_far(otherwise), to, size, bp_far(FILE_AT));
}
static uint16_t ini_text(uint16_t name, uint16_t otherwise, uint16_t to, uint16_t size) {
  load_name(KEY_AT, name);
  return text_of_key(otherwise, ds_far(to), size);
}
static void set_flag(uint8_t *flags, uint8_t flag, bool on) { *flags = (uint8_t)((*flags & ~flag) | (on ? flag : 0)); }

static void read_report_place(uint16_t name, uint16_t report_at)
{
  struct Report *report = &NEAR_AT(struct Report, report_at);
  const struct WindowPlace *place = &BP_LOCAL(struct WindowPlace, PLACE_AT);
  CALL(read_window_place, bp_near(SECTION_AT), bp_near(FILE_AT), name, bp_near(PLACE_AT));
  if (place->left == NO_PLACE) return;
  report->x = place->left;
  report->y = place->top;
  report->width = (int16_t)(place->right - place->left);
  report->height = (int16_t)(place->bottom - place->top);
}
/* The columns that a report shows and the one that sorts it. */
static void read_report_columns(uint16_t columns_name, uint16_t report_at)
{
  enum { ASCENDING = 256, COLUMN_MASK = 255, ALL_COLUMNS = -1 };
  struct Report *report = &NEAR_AT(struct Report, report_at);
  report->shown_columns = ini_number(columns_name, ALL_COLUMNS);
  const uint16_t sort = ini_number((uint16_t)(columns_name + 1), 0);
  report->ascending = (sort & ASCENDING) != 0;
  report->sort_column = sort & COLUMN_MASK;
}

static uint16_t pane_size(uint16_t name, int16_t otherwise)
{
  enum { SMALLEST = 10, LARGEST = 2000 };
  const int16_t size = (int16_t)ini_number(name, otherwise);
  return (uint16_t)(size < SMALLEST ? SMALLEST : size > LARGEST ? LARGEST : size);
}

enum { HISTORY_IS_OLD = 2 }; /* g_ui_flags_e_maybe */

static void read_window_settings(void)
{
  enum { PREFERRED_RESOLUTION = 697, SCREEN_CLASS_MASK = 192, SIXTEEN_COLORS = 4, LAYOUTS = 3, WIDTH = 396, HEIGHT = 110, HEIGHT2 = 192 };
  enum { TEXT_SIZE = 20, SETTINGS_SIZE = 40, SERIAL_LENGTH = 28, DS_SERIAL = 2162 /* g_serial_number */, DS_SERIAL_PROOF = 21378 };
  CALL(read_window_place, bp_near(SECTION_AT), bp_near(FILE_AT), INI_MAIN, DS_MAIN_WINDOW_PLACE);
  read_report_place(INI_FLEET_WINDOW, DS_FLEET_REPORT);
  read_report_place(INI_OTHER_FLEET_WINDOW, DS_OTHER_FLEET_REPORT);
  read_report_place(INI_BATTLE_WINDOW, DS_BATTLE_REPORT);
  read_report_place(INI_PLANET_WINDOW, DS_PLANET_REPORT);
  if (ini_number(INI_RESOLUTION, 0) == 0 && ((int16_t)g_screen_bits_per_pixel <= SIXTEEN_COLORS || (g_ui_flags_b_maybe & SCREEN_CLASS_MASK) == 0)) {
    CALL(show_message, PREFERRED_RESOLUTION, MB_ICONHAND);
  }
  const int16_t layout = (int16_t)ini_number(INI_LAYOUT, 1);
  g_panel_layout_mode = (uint16_t)(layout < 0 ? 0 : layout >= LAYOUTS ? LAYOUTS - 1 : layout);
  g_style1_width = pane_size(INI_STYLE1_WIDTH, WIDTH);
  g_style1_height = pane_size(INI_STYLE1_HEIGHT, HEIGHT);
  g_style1_height2 = pane_size(INI_STYLE1_HEIGHT2, HEIGHT2);
  g_style2_width = pane_size(INI_STYLE2_WIDTH, WIDTH);
  g_style2_height = pane_size(INI_STYLE2_HEIGHT, HEIGHT);
  g_style2_height2 = pane_size(INI_STYLE2_HEIGHT2, HEIGHT2);
  enum { TOOLBAR_SHOWN = 128 }; /* g_ui_flags_d_maybe */
  set_flag(&g_ui_flags_d_maybe, TOOLBAR_SHOWN, ini_number(INI_TOOLBAR, 1) != 0);
  if (ini_text(INI_GLOBAL_SETTINGS, DS_NO_SETTINGS, DS_TEXT_BUFFER, SETTINGS_SIZE) == SERIAL_LENGTH) {
    CALL(decode_serial, DS_SERIAL, DS_SERIAL_PROOF, DS_TEXT_BUFFER);
  } else {
    g_serial_number = 0;
  }
  ini_text(INI_PLANET_TILES, DS_NO_PLANET_TILES, DS_TEXT_BUFFER, TEXT_SIZE);
  apply_tile_letters(DS_TEXT_BUFFER, DS_PLANET_TILES, PLANET_TILES);
  ini_text(INI_SHIP_TILES, DS_NO_SHIP_TILES, DS_TEXT_BUFFER, TEXT_SIZE);
  apply_tile_letters(DS_TEXT_BUFFER, DS_FLEET_TILES, FLEET_TILES);
}

/* What was selected when the program ended: P, S or E, the letter of the player and a number; and in which game. */
static void read_selection(void)
{
  enum { SELECTION_SIZE = 20, SHORTEST = 3, NUMBER_AT = 2, ID_SIZE = 10, HEX_DIGIT_BITS = 4, TEN = 10 };
  const uint16_t length = ini_text(INI_SELECTION, DS_NO_SELECTION, DS_TEXT_BUFFER, SELECTION_SIZE);
  STARTUP_OPTIONS &= (uint16_t)~STARTUP_SELECTION_MASK;
  if (length >= SHORTEST) {
    const uint8_t kind = text_char(DS_TEXT_BUFFER), player = text_char(DS_TEXT_BUFFER + 1);
    if (is_between(player, 'B', 'Q')) {
      STARTUP_OPTIONS |= kind == 'P' ? STARTUP_SELECT_PLANET : kind == 'S' ? STARTUP_SELECT_FLEET : kind == 'E' ? STARTUP_SELECT_OTHER_FLEET : 0;
      g_ini_player = (uint16_t)(player - 'B');
    }
    if ((STARTUP_OPTIONS & STARTUP_SELECTION_MASK) != 0) g_ini_selection_id = CALL16(crt_atoi, DS_TEXT_BUFFER + NUMBER_AT);
  }
  g_ini_message_number = ini_number(INI_MESSAGE, 0);
  const uint16_t digits = ini_text(INI_GAME_ID, DS_NO_GAME_ID, DS_TEXT_BUFFER, ID_SIZE);
  uint32_t id = 0;
  for (uint16_t n = 0; n < digits; n++) {
    const uint8_t c = text_char((uint16_t)(DS_TEXT_BUFFER + n));
    id <<= HEX_DIGIT_BITS;
    if (is_between(c, '0', '9')) id += (uint32_t)(c - '0');
    else if (is_between(c, 'a', 'f')) id += (uint32_t)(c - 'a' + TEN);
  }
  g_ini_game_id = id;
}

static void read_scanner_settings(void)
{
  enum { NORMAL_ZOOM = 5, ZOOMS = 9, DEFAULT_ZOOM = 4, ALL_MINES = 15, FULL_RADAR = 100 };
  enum { VIEWS = 6, UNUSED_VIEW_BITS = 49152, DEFAULT_VIEW = VIEW_SCANNER_RANGES | VIEW_MINEFIELDS | VIEW_FLEET_PATHS };
  enum { LEAST_SCALE = 100, MOST_SCALE = 30000, DEFAULT_SCALE = 5000 };
  const uint16_t zoom = ini_number(INI_SCAN_ZOOM, DEFAULT_ZOOM);
  if (zoom >= 1 && zoom <= ZOOMS) g_zoom_preset = (uint16_t)(zoom - NORMAL_ZOOM);
  g_filter_own_designs = ini_number(INI_SCAN_FILTER, 0);
  g_filter_enemy_classes = ini_number(INI_SCAN_ENEMY_FILTER, 0);
  g_map_set_mask = ini_number(INI_SCAN_MINES, ALL_MINES) & ALL_MINES;
  const uint16_t radar = ini_number(INI_SCAN_RADAR, FULL_RADAR);
  g_zoom_percent = radar > FULL_RADAR ? FULL_RADAR : radar;
  g_view_flags = ini_number(INI_SCAN_MODE, DEFAULT_VIEW);
  if ((g_view_flags & (UNUSED_VIEW_BITS | VIEW_MODE_MASK)) >= VIEWS) {
    g_view_flags = 0;
    g_filter_own_designs = 0;
  }
  const int16_t scale = (int16_t)ini_number(INI_MINERAL_SCALE, (int16_t)g_info_zoom_choice);
  g_info_zoom_choice = (uint16_t)(scale < LEAST_SCALE || scale > MOST_SCALE ? DEFAULT_SCALE : scale);
}

/* The game that was open and the menu of the nine games before it. */
static void read_file_names(void)
{
  enum { NAME_SIZE = 256, SHORTEST = 4, RECENT_FILES = 9, FILES_HEAP = 9, DS_GAME_FILE_NAME = 22372 };
  load_name(SECTION_AT, INI_FILES);
  const bool wait = (ini_number(INI_WAIT, 0) & 1) != 0;
  STARTUP_OPTIONS = (uint16_t)((STARTUP_OPTIONS & ~(STARTUP_WAIT | STARTUP_OPEN_FILE)) | (wait ? STARTUP_WAIT : 0));
  if ((int16_t)ini_text(INI_FILE_1, DS_NO_FILE_1, DS_TEXT_BUFFER, NAME_SIZE) >= SHORTEST) {
    STARTUP_OPTIONS |= STARTUP_OPEN_FILE;
    strcpy(LINN(DS_GAME_FILE_NAME), LINN(DS_TEXT_BUFFER));
  }
  if (g_recent_file_names == 0) g_recent_file_names = CALL(heap_alloc, RECENT_FILES * NAME_SIZE, FILES_HEAP);
  uint8_t *names = FAR_AT(uint8_t, g_recent_file_names);
  uint8_t *key = LINN(bp_near(KEY_AT));
  uint8_t *digit = key + strlen((void *)key) - 1;
  for (uint16_t n = 0; n < RECENT_FILES; n++) {
    *digit = (uint8_t)('1' + n);
    if ((int16_t)text_of_key(DS_NO_FILE, g_recent_file_names + n * NAME_SIZE, NAME_SIZE) < SHORTEST) names[n * NAME_SIZE] = 0;
  }
  uint16_t kept = 0;
  for (uint16_t n = 0; n < RECENT_FILES; n++) {
    uint8_t *name = names + n * NAME_SIZE;
    if (*name == 0) continue;
    if (kept != n) {
      strcpy((void *)(names + kept * NAME_SIZE), (void *)name);
      *name = 0;
    }
    kept++;
  }
  g_ini_selection_turn = ini_number(INI_TURN, (int16_t)g_current_turn);
}

static uint16_t number_in_text(uint16_t at) { return CALL16(crt_atoi, DS_TEXT_BUFFER + at); }
/* The day of the last look at the history, and whether that is more than a month ago. A day is 31 * (12 * year + month) + day. */
static void read_history_day(void)
{
  enum { MONTHS = 12, DAYS = 31, DAY_AT = 3, YEAR_AT = 6 }; /* the date is "MM/DD/YY" */
  CALL(crt_strdate, DS_TEXT_BUFFER);
  NEAR_AT(uint8_t, DS_TEXT_BUFFER + YEAR_AT - 1) = 0;
  NEAR_AT(uint8_t, DS_TEXT_BUFFER + DAY_AT - 1) = 0;
  uint16_t today = (uint16_t)(number_in_text(YEAR_AT) * MONTHS);
  today = (uint16_t)((today + number_in_text(0)) * DAYS);
  today = (uint16_t)(today + number_in_text(DAY_AT));
  g_history_day = ini_number(INI_HISTORY, -1);
  if (today < g_history_day) g_history_day = today;
  set_flag(&g_ui_flags_e_maybe, HISTORY_IS_OLD, (uint16_t)(g_history_day + DAYS) <= today);
}

static void read_other_settings(void)
{
  enum { PASSWORD_SIZE = 16, DS_PASSWORD = 10178 /* g_password_from_ini */, MOST_BACKUPS = 999 };
  enum { SHOW_PROGRESS = 4 }; /* g_ui_flags_d_maybe */
  enum { NEW_REPORTS = 32, NO_HOST_NAMES = 64, GRAPH_MASK = 15, LAST_GRAPH = 7 }; /* g_report_flags_maybe */
  load_name(SECTION_AT, INI_MISC);
  ini_text(INI_DEFAULT_PASSWORD, DS_NO_PASSWORD, DS_PASSWORD, PASSWORD_SIZE);
  set_flag(&g_ui_flags_d_maybe, SHOW_PROGRESS, ini_number(INI_PROGRESS, 0) != 0);
  const int16_t backups = (int16_t)ini_number(INI_BACKUPS, 1);
  g_backup_count = (uint16_t)(backups < 1 || backups > MOST_BACKUPS ? 1 : backups);
  set_flag(&g_report_flags_maybe, NEW_REPORTS, ini_number(INI_NEW_REPORTS, 0) != 0);
  set_flag(&g_report_flags_maybe, NO_HOST_NAMES, ini_number(INI_NO_HOST_NAMES, 0) != 0);
  read_report_columns(INI_PLANET_COLUMNS, DS_PLANET_REPORT);
  read_report_columns(INI_FLEET_COLUMNS, DS_FLEET_REPORT);
  read_report_columns(INI_OTHER_FLEET_COLUMNS, DS_OTHER_FLEET_REPORT);
  read_report_columns(INI_BATTLE_COLUMNS, DS_BATTLE_REPORT);
  const uint16_t graph = ini_number(INI_REPORT_GRAPH, LAST_GRAPH) & GRAPH_MASK;
  g_report_flags_maybe = (uint8_t)((g_report_flags_maybe & ~GRAPH_MASK) | (graph > LAST_GRAPH ? LAST_GRAPH : graph));
  load_name(KEY_AT, INI_OTHER_FLEET_SORT); /* not used */
  g_battle_playback_speed = (int16_t)ini_number(INI_VCR_SPEED, 1);
  read_history_day();
}

/* ---- the saved orders and production queues: numbers as letters, a = 0 to p = 15 ---- */
enum { TEXT_SIZE = 80, NAME_LENGTH = 12, LETTERS_PER_WORD = 4 };

static uint16_t letter_value(uint16_t at) { return (uint16_t)(text_char(at) - 'a'); }
static bool are_letters(uint16_t at, uint16_t count)
{
  for (; count != 0; count--) {
    if (!is_between(text_char(at++), 'a', 'p')) return false;
  }
  return true;
}
/* Four letters: the lowest digit first. */
static uint16_t word_of_letters(uint16_t at)
{
  enum { DIGIT_BITS = 4 };
  uint16_t word = 0;
  for (uint16_t n = LETTERS_PER_WORD; n != 0; n--) word = (uint16_t)(word << DIGIT_BITS | letter_value((uint16_t)(at + n - 1)));
  return word;
}
/* Read the text with the name of the section, a prefix and a digit into the text buffer; its length. */
static uint16_t read_numbered(const void *prefix, uint16_t n, uint16_t otherwise)
{
  void *key = LINN(bp_near(KEY_AT));
  strcpy(key, LINN(bp_near(SECTION_AT)));
  strcat(key, prefix);
  const uint8_t digit[] = {(uint8_t)('1' + n), 0};
  strcat(key, (const void *)digit);
  text_of_key(otherwise, ds_far(DS_TEXT_BUFFER), TEXT_SIZE);
  return (uint16_t)strlen(LINN(DS_TEXT_BUFFER));
}

/* The highest digit of a cargo order comes first, then the others from the lowest on. */
static void read_zip_orders(void)
{
  enum { ORDERS = 5, LETTERS = ORDERS * LETTERS_PER_WORD, HIGH_SHIFT = 12, LOW_MASK = 4095 };
  struct ZipOrderSet *set = &NEAR_AT(struct ZipOrderSet, DS_ZIP_ORDER_SETS);
  memset(set, 0, ZIP_ORDER_SETS * sizeof *set);
  for (uint16_t n = 0; n < ZIP_ORDER_SETS; n++, set++) {
    const uint16_t length = read_numbered("", n, DS_NO_ZIP_ORDERS);
    if (length < LETTERS || length > LETTERS + NAME_LENGTH || !are_letters(DS_TEXT_BUFFER, LETTERS)) continue;
    for (uint16_t order = 0; order < ORDERS; order++) {
      const uint16_t at = (uint16_t)(DS_TEXT_BUFFER + order * LETTERS_PER_WORD);
      set->orders[order] = (uint16_t)(letter_value(at) << HIGH_SHIFT | (word_of_letters((uint16_t)(at + 1)) & LOW_MASK));
    }
    strcpy((void *)set->name, LINN(DS_TEXT_BUFFER + LETTERS));
    set->in_use = 1;
  }
}

/* The first letter is the kind, the second the number of items; the default preset is always there. */
static void read_zip_production(void)
{
  enum { PRESETS = 5, ITEMS = 12, SHORTEST = 3, LONGEST = 64, HEAD = 2, AUTOMATIC_ITEMS = 7, DEFAULT_NAME = 554 };
  enum { ITEM_MASK = 63, ONE = 64, MOST = 65280 /* 1020 */, QUANTITY_MASK = 65472 };
  struct ZipPreset *preset = &NEAR_AT(struct ZipPreset, DS_ZIP_PRESETS);
  memset(preset, 0, PRESETS * sizeof *preset);
  for (uint16_t n = 0; n < PRESETS; n++, preset++) {
    const uint16_t length = read_numbered("P", n, DS_NO_ZIP_PRODUCTION);
    const uint16_t count = letter_value(DS_TEXT_BUFFER + 1);
    const uint16_t name = (uint16_t)(DS_TEXT_BUFFER + HEAD + count * LETTERS_PER_WORD);
    if (length < SHORTEST || length > LONGEST || count > ITEMS || !are_letters(DS_TEXT_BUFFER, (uint16_t)(name - DS_TEXT_BUFFER))) continue;
    if (strlen(LINN(name)) > NAME_LENGTH) continue;
    strcpy((void *)preset->name, LINN(name));
    preset->kind = text_char(DS_TEXT_BUFFER) != 'a';
    preset->in_use = 1;
    preset->count = (uint8_t)count;
    for (uint16_t k = 0; k < count; k++) {
      uint16_t item = word_of_letters((uint16_t)(DS_TEXT_BUFFER + HEAD + k * LETTERS_PER_WORD));
      if ((item & QUANTITY_MASK) > MOST) item = (uint16_t)((item & ITEM_MASK) | ONE);
      if ((item & ITEM_MASK) >= AUTOMATIC_ITEMS) item &= QUANTITY_MASK;
      preset->items[k] = item;
    }
  }
  CALL(load_string_near, DEFAULT_NAME, DS_ZIP_PRESETS);
  NEAR_AT(struct ZipPreset, DS_ZIP_PRESETS).in_use = 1;
}

/* read_ini_settings: read all settings from Stars.ini.
 * Tag: 1:0x0d90 FUN_1000_0d90, FAR CDECL (); no result. */
DECOMP(1, 0x0d90, read_ini_settings, FAR_CDECL)
void read_ini_settings(void)
{
  enum { SHORTEST_FACE = 5 };
  FRAME_ENTER_REGS(70, 2);
  STARTUP_OPTIONS &= (uint16_t)~(STARTUP_WAIT | STARTUP_GENERATE | STARTUP_WHEN_COMPLETE);
  load_name(SECTION_AT, INI_WINDOWS);
  load_name(FILE_AT, INI_FILE_NAME);
  read_window_settings();
  read_selection();
  read_scanner_settings();
  read_file_names();
  read_other_settings();
  load_name(SECTION_AT, INI_FONTS);
  for (uint16_t face = 0; face < FACES; face++) {
    ini_text((uint16_t)(INI_FACE + face), DS_NO_FACE, DS_TEXT_BUFFER, TEXT_SIZE);
    const size_t length = strlen(LINN(DS_TEXT_BUFFER));
    if (length >= SHORTEST_FACE && length < FACE_BYTES) strcpy(LINN(face_name(face)), LINN(DS_TEXT_BUFFER));
  }
  load_name(SECTION_AT, INI_ZIP_ORDERS);
  read_zip_orders();
  read_zip_production();
  FRAME_LEAVE();
}

/* ---- the main window ------------------------------------------------------------------------------------------------------------------- */

/* create_main_window: read the settings and create the main window, still hidden, at its last place.
 * Tag: 1:0x0af8 FUN_1000_0af8, FAR CDECL (how to show it); 1 = done, 0 = no window or no shortcut table. */
DECOMP(1, 0x0af8, create_main_window, FAR_CDECL)
uint16_t create_main_window(int16_t cmd_show)
{
  enum { DS_CLASS_NAME = 406 /* "starsframe" */, DS_TITLE = 1875 /* "Stars!" */, OVERLAPPED_WINDOW = 13565952, SHORTCUTS = 116, TITLE_SHORTCUTS = 1080 };
  enum { NO_PLAYER = 0xffff };
  FRAME_ENTER_REGS(8, 2);
  uint16_t result = 0;
  STARTUP_OPTIONS &= (uint16_t)~(STARTUP_OPEN_FILE | STARTUP_WAIT | STARTUP_SELECTION_MASK);
  g_ini_player = NO_PLAYER;
  CALL(read_ini_settings);
  const struct WindowPlace *place = &NEAR_AT(struct WindowPlace, DS_MAIN_WINDOW_PLACE);
  g_main_window = CreateWindow(ds_far(DS_CLASS_NAME), ds_far(DS_TITLE), OVERLAPPED_WINDOW, place->left, place->top, place->right, place->bottom, 0, 0,
                               g_app_instance, 0);
  if (g_main_window != 0 && (g_accel_table_main = LoadAccelerators(g_app_instance, SHORTCUTS)) != 0 &&
      (g_accel_table_alt = LoadAccelerators(g_app_instance, TITLE_SHORTCUTS)) != 0) {
    if (cmd_show == SW_SHOWNORMAL && (place->flags & (PLACE_MAXIMIZED | PLACE_ICONIC)) != 0) cmd_show = SW_SHOWMAXIMIZED;
    ShowWindow(g_main_window, cmd_show);
    ShowWindow(g_main_window, SW_HIDE);
    result = 1;
  }
  FRAME_LEAVE();
  return result;
}

/* ---- what the program loads at its start ------------------------------------------------------------------------------------------------ */
/* Names of resources: texts in DGROUP. */
enum {
  DS_SCREEN50_BMP = 1546, DS_CARGO_BMP = 1558, DS_DOCK_BMP = 1567, DS_SCANNER_CUR = 1575, DS_SCANNER_ADD = 1586, DS_OPEN_GRAB_CUR = 1597,
  DS_CLOSE_GRAB_CUR = 1609, DS_SCANNER_BMP = 1622, DS_UNKNOWN_PLANET_BMP = 1633, DS_STARS_ICO = 1650, DS_HOST_ICO = 1659, DS_WAIT_ICO = 1667,
  DS_BANG1_ICO = 1675, DS_BANG2_ICO = 1684, DS_BANG3_ICO = 1693, DS_TORP1_ICO = 1702, TORP_ICO_BYTES = 9
};
/* Colours: blue * 65536 + green * 256 + red. */
enum {
  RED = 255, GREEN = 65280, BLUE = 16711680, YELLOW = 65535, WHITE = 16777215, DARK_RED = 127, DARK_GREEN = 32512, DARK_BLUE = 8323072,
  DARK_YELLOW = 32639, PURPLE = 8323199, PALE_YELLOW = 10485759, LIGHT_GRAY = 12632256, GRAY = 8421504, PEN_GRAY = 8355711
};

static uint16_t brush_of(uint32_t color) { return CALL16(get_color_brush, ARG32(color)); }
static void make_brushes(uint16_t *brushes, const uint32_t *colors, uint16_t count) {
  for (uint16_t n = 0; n < count; n++) brushes[n] = brush_of(colors[n]);
}
static uint16_t pen_of(uint32_t color) { return CreatePen(PS_SOLID, 1, color); }
static uint16_t pattern_brush(uint32_t name) {
  const uint16_t bitmap = LoadBitmap(g_app_instance, name);
  const uint16_t brush = CreatePatternBrush(bitmap);
  DeleteObject(bitmap);
  return brush;
}
static uint16_t cursor_of(uint32_t name) { return LoadCursor(g_app_instance, name); }
static uint16_t icon_of(uint16_t name) { return LoadIcon(g_app_instance, ds_far(name)); }
static uint16_t picture(uint32_t name) { return LoadBitmap(g_app_instance, name); }
static uint16_t dib(uint16_t number) { return CALL16(load_bitmap, number); }
static uint32_t callback(uint32_t procedure) { return MakeProcInstance(procedure, g_app_instance); }
static uint32_t report_buffer(void) {
  enum { BUFFER_BYTES = 2048, BUFFER_HEAP = 9 };
  return CALL(heap_alloc, BUFFER_BYTES, BUFFER_HEAP);
}

/* The size of the screen: 0 = below 800 x 600, 1 = below 1024 x 768, 2 = below 1111 x 888, 3 = larger. */
static void note_screen_size(void)
{
  enum { SCREEN_CLASS_SHIFT = 6, SCREEN_CLASSES = 3 };              /* g_ui_flags_b_maybe */
  static const int16_t limits[SCREEN_CLASSES][2] = {{800, 600}, {1024, 768}, {1111, 888}};
  const int16_t width = GetSystemMetrics(0), height = GetSystemMetrics(1);
  uint16_t screen_class = 0;
  while (screen_class < SCREEN_CLASSES && width >= limits[screen_class][0] && height >= limits[screen_class][1]) screen_class++;
  g_ui_flags_b_maybe = (uint8_t)((g_ui_flags_b_maybe & ~(SCREEN_CLASSES << SCREEN_CLASS_SHIFT)) | screen_class << SCREEN_CLASS_SHIFT);
}

static void make_brushes_and_pens(void)
{
  enum { MINEFIELD_BMP = 460, MINE_KINDS = 3 };
  static const uint32_t minerals[] = {BLUE, DARK_GREEN, YELLOW, WHITE, RED};
  static const uint32_t environment[] = {DARK_BLUE, BLUE, DARK_RED, RED, DARK_GREEN, GREEN};
  static const uint32_t bars[] = {BLUE, DARK_BLUE, GREEN, DARK_GREEN, YELLOW, DARK_YELLOW, RED, DARK_RED};
  g_brush_scanner_green = brush_of(GREEN);
  g_brush_scanner_yellow = brush_of(YELLOW);
  g_brush_blue = brush_of(BLUE);
  g_brush_scanner_red = brush_of(RED);
  g_brush_yellow_unused = brush_of(YELLOW);
  g_brush_red = brush_of(RED);
  g_brush_dark_blue = brush_of(DARK_BLUE);
  g_brush_dark_green = brush_of(DARK_GREEN);
  g_brush_dark_red = brush_of(DARK_RED);
  g_brush_purple = brush_of(PURPLE);
  g_brush_tooltip_bg = brush_of(PALE_YELLOW);
  g_brush_scan_range = 0;
  make_brushes(g_mineral_brushes, minerals, sizeof minerals / sizeof *minerals);
  make_brushes(g_environment_brushes, environment, sizeof environment / sizeof *environment);
  make_brushes(g_bar_brushes, bars, sizeof bars / sizeof *bars);
  g_brush_yellow = brush_of(YELLOW);
  g_brush_dark_yellow = brush_of(DARK_YELLOW);
  g_brush_light_gray = brush_of(LIGHT_GRAY);
  g_brush_gray = brush_of(GRAY);
  g_pen_green = pen_of(GREEN);
  g_pen_dark_green = pen_of(DARK_GREEN);
  g_pen_blue = pen_of(BLUE);
  g_pen_red = pen_of(RED);
  g_pen_gray_dotted = CreatePen(PS_DOT, 1, PEN_GRAY);
  g_pen_dark_red = pen_of(DARK_RED);
  g_pen_scan_range = 0;
  g_pen_dark_blue = pen_of(DARK_BLUE);
  g_pen_yellow = pen_of(YELLOW);
  g_pen_dark_yellow = pen_of(DARK_YELLOW);
  g_pen_purple = pen_of(PURPLE);
  g_brush_divider_drag = pattern_brush(ds_far(DS_SCREEN50_BMP));
  for (uint16_t kind = 0; kind < MINE_KINDS; kind++) g_minefield_brushes[kind] = pattern_brush((uint32_t)(MINEFIELD_BMP + kind));
  g_brush_pattern_0616 = pattern_brush(ds_far(DS_CARGO_BMP));
  g_brush_pattern_061f = pattern_brush(ds_far(DS_DOCK_BMP));
}

static void load_cursors(void)
{
  enum { DROP_PART = 122, CARRY_PART = 121, DIVIDER_VERTICAL = 258, DIVIDER_HORIZONTAL = 260, DIVIDER_BOTH = 263, INFO_PANEL = 264, HOT_SPOT = 265 };
  g_cursor_scanner = cursor_of(ds_far(DS_SCANNER_CUR));
  g_cursor_scanner_add = cursor_of(ds_far(DS_SCANNER_ADD));
  g_cursor_open_grab = cursor_of(ds_far(DS_OPEN_GRAB_CUR));
  g_cursor_closed_grab = cursor_of(ds_far(DS_CLOSE_GRAB_CUR));
  g_cursor_drop_part = cursor_of(DROP_PART);
  g_cursor_carry_part = cursor_of(CARRY_PART);
  g_cursor_divider_vertical = cursor_of(DIVIDER_VERTICAL);
  g_cursor_divider_horizontal = cursor_of(DIVIDER_HORIZONTAL);
  g_cursor_divider_both = cursor_of(DIVIDER_BOTH);
  g_cursor_info_panel = cursor_of(INFO_PANEL);
  g_cursor_hot_spot = cursor_of(HOT_SPOT);
}

/* Whether all pictures were found that the game cannot do without. */
static bool load_pictures(void)
{
  enum { MAP_SPRITES = 88, COUNT_DIGITS = 249, RES_70 = 112, MAP_OBJECTS = 87, TOOLBAR = 178, SHIPS = 552, SMALL_SHIPS = 557, SHIP_SHEETS = 5, PARTS = 500,
         PART_SHEETS = 7, PLAYER_ICONS = 133, EMBLEMS = 80, SMALL_EMBLEMS = 79, RES_77 = 119, MESSAGE_MASK = 134, MESSAGE_ICONS = 199, RES_437 = 1079 };
  bool found = true;
  g_bitmap_scanner = picture(ds_far(DS_SCANNER_BMP));
  g_bitmap_map_sprites = picture(MAP_SPRITES);
  g_bitmap_info_panel_maybe = picture(ds_far(DS_UNKNOWN_PLANET_BMP));
  g_bitmap_count_digits = picture(COUNT_DIGITS);
  g_res_handle_70 = dib(RES_70);
  g_map_object_pictures = dib(MAP_OBJECTS);
  g_toolbar_glyph_dib = dib(TOOLBAR);
  if (g_res_handle_70 == 0 || g_map_object_pictures == 0 || g_toolbar_glyph_dib == 0) found = false;
  for (uint16_t n = 0; n < SHIP_SHEETS; n++) {
    if ((g_ship_pictures[n] = dib((uint16_t)(SHIPS + n))) == 0) found = false;
    if ((g_small_ship_pictures[n] = dib((uint16_t)(SMALL_SHIPS + n))) == 0) found = false;
  }
  for (uint16_t n = 0; n < PART_SHEETS; n++) {
    if (((&g_part_bitmaps)[n] = dib((uint16_t)(PARTS + n))) == 0) found = false;
  }
  g_palette = CALL16(bitmap_palette, g_palette_source_maybe);
  g_player_icon_sprites = dib(PLAYER_ICONS);
  g_emblems = dib(EMBLEMS);
  g_small_emblems = dib(SMALL_EMBLEMS);
  g_bitmap_res_77 = picture(RES_77);
  g_bitmap_msg_icons_mask = picture(MESSAGE_MASK);
  g_bitmap_msg_icons = picture(MESSAGE_ICONS);
  g_res_handle_437 = dib(RES_437);
  g_icon_idle = icon_of(DS_STARS_ICO);
  g_icon_no_player = icon_of(DS_HOST_ICO);
  g_icon_host_timer_running = icon_of(DS_WAIT_ICO);
  g_icon_damaged = icon_of(DS_BANG1_ICO);
  g_icon_torpedo_hit = icon_of(DS_BANG2_ICO);
  g_icon_ships_lost = icon_of(DS_BANG3_ICO);
  enum { TORPEDO_ICONS = 4 };
  for (uint16_t n = 0; n < TORPEDO_ICONS; n++) g_icons_torpedo[n] = icon_of((uint16_t)(DS_TORP1_ICO + n * TORP_ICO_BYTES));
  return found && g_bitmap_scanner != 0 && g_bitmap_info_panel_maybe != 0 && g_bitmap_res_77 != 0 && g_player_icon_sprites != 0 && g_emblems != 0 &&
         g_small_emblems != 0 && g_bitmap_msg_icons != 0 && g_bitmap_map_sprites != 0 && g_bitmap_msg_icons_mask != 0 && g_icon_no_player != 0 &&
         g_icon_idle != 0 && g_icon_host_timer_running != 0;
}

/* load_resources: load everything that the program needs before it opens its window.
 * Tag: 1:0x0000 FUN_1000_0000, FAR CDECL (); 1 = done, 0 = pictures are missing (the player was told). */
DECOMP(1, 0x0000, load_resources, FAR_CDECL)
uint16_t load_resources(void)
{
  enum { DS_STANDARD_RACE = 3554, HUGE_SIZE = 2000, TINY_SIZE = 10, UNABLE_TO_LOAD = 23 };
  enum { ORDER_LOG_BYTES = 32000, ORDER_HEAP = 4, MESSAGE_BYTES = 65480, MESSAGE_HEAP = 2 };
  enum { FLAG_A_128 = 128, FLAG_B_4 = 4 }; /* bits of g_ui_flags_a_maybe and g_ui_flags_b_maybe */
  FRAME_ENTER_REGS(8, 2);
  note_screen_size();
  g_ui_flags_a_maybe &= (uint8_t)~FLAG_A_128;
  g_ui_flags_b_maybe &= (uint8_t)~FLAG_B_4;
  memcpy(&g_race_edited, LINN(DS_STANDARD_RACE), sizeof(struct Player));
  g_region_huge = CreateRectRgn(-TINY_SIZE, -TINY_SIZE, HUGE_SIZE, HUGE_SIZE);
  g_region_tiny = CreateRectRgn(0, 0, TINY_SIZE, TINY_SIZE);
  make_brushes_and_pens();
  load_cursors();
  const bool found = load_pictures();
  g_order_log = CALL(heap_alloc, ORDER_LOG_BYTES, ORDER_HEAP);
  g_message_buffer = CALL(heap_alloc, MESSAGE_BYTES, MESSAGE_HEAP);
  g_fake_combo_proc_instance = callback(FN_FAKECOMBOPROC);
  g_fake_ce_proc_instance = callback(FN_FAKECEPROC);
  g_fake_edit_proc_instance = callback(FN_FAKEEDITPROC);
  g_fake_list_proc_instance = callback(FN_FAKELISTPROC);
  g_timer_proc = callback(FN_host_timer_proc);
  g_browser_dlg_proc_instance = callback(FN_BROWSERDLG);
  g_report_dlg_proc_instance = callback(FN_REPORTDLG);
  g_progress_dialog_proc = callback(FN_PROGRESSGAUGEDLG);
  CALL(identify_computer);
  g_comment_text_buffer = report_buffer();
  g_other_report_order = report_buffer();
  g_planet_report_order = report_buffer();
  g_fleet_report_order = report_buffer();
  if (!found) CALL(show_message, UNABLE_TO_LOAD, MB_ICONHAND);
  FRAME_LEAVE();
  return found;
}
