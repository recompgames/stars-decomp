/* Decompiled code segment 24 (NE segment 24, selector 0x00C0).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/ui/test_popups.c.
 *
 * The information pop-ups and the pop-up menus. While the player holds a mouse button on something, a small window tells more about
 * it: the window under the mouse fills the descriptor of src/info.h, show_info_popup measures the text and opens the window, and
 * paint_info_popup draws it. A layout_ function does both for one kind of text: it goes through the same steps with and without
 * drawing, and answers the size that the text takes. */
#include <string.h>

#include "src/info.h"
#include "src/pane.h"

/* ---- text that is measured or drawn ---- */
enum { MARGIN = 4 /* of the text in the window */, WRAPPED_TOP = 2 /* the first line of the texts that are wrapped to a width */ };
enum { MEASURE = 0, DRAW = 1 };
enum { DS_HUNDREDS_FORMAT = 3004 /* near pointer to the format for a number of colonists, which is kept in hundreds */ };

static int16_t text_length(uint16_t text) { return (int16_t)strlen(LINN(text)); }
static uint16_t print_text(uint16_t out, uint16_t number) { return (uint16_t)_wsprintf(ds_far(out), ds_far(game_text(number)), MK_FP(rt_ss, rt_sp)); }
static void draw_centred(uint16_t dc, int16_t x, int16_t y, uint16_t text, uint16_t length) { CALL(draw_text_centred, dc, x, y, text, length); }

/* A text that grows piece by piece. The cursor is in the frame of the layout function, because the text functions move it. */
struct TextFlow {
  uint16_t dc, draw;     /* draw: 0 = only measure */
  int16_t x_at, y_at;    /* the places of the cursor in the frame */
  int16_t widest_at;     /* the place where wrapped text notes its right end, 0 = it does not */
  int16_t widest;        /* the right end of the lines that new_line has closed */
  uint16_t wrap_width;
};
static int16_ua *flow_x(const struct TextFlow *flow) { return &BP_LOCAL(int16_ua, flow->x_at); }
static int16_ua *flow_y(const struct TextFlow *flow) { return &BP_LOCAL(int16_ua, flow->y_at); }
static void start_flow(struct TextFlow *flow, int16_t y) {
  *flow_x(flow) = flow->widest = MARGIN;
  *flow_y(flow) = y;
  if (flow->widest_at != 0) BP_LOCAL(int16_ua, flow->widest_at) = MARGIN;
}
/* Go to the start of the next line; new_line also takes the width of the finished one. */
static void next_line(const struct TextFlow *flow) {
  *flow_x(flow) = MARGIN;
  *flow_y(flow) = (int16_t)(*flow_y(flow) + g_text_line_height);
}
static void new_line(struct TextFlow *flow) {
  if (*flow_x(flow) > flow->widest) flow->widest = *flow_x(flow);
  next_line(flow);
}

/* One piece in the line (length 0 = all of it). */
static void write_piece(const struct TextFlow *flow, uint16_t text, uint16_t length) {
  CALL(draw_text_and_advance, flow->dc, bp_near(flow->x_at), *flow_y(flow), text, length, flow->draw);
}
static void write_text(const struct TextFlow *flow, uint16_t number, uint16_t length) { write_piece(flow, game_text(number), length); }
static void write_name(const struct TextFlow *flow, uint16_t planet) {
  use_bold(flow->dc);
  write_piece(flow, CALL16(planet_name_text, planet), 0);
  use_plain(flow->dc);
}

/* One piece that goes on in the next lines when it does not fit in the wrap width. */
static void wrap_piece(const struct TextFlow *flow, uint16_t text, uint16_t length) {
  CALL(draw_text_wrapped, flow->dc, bp_near(flow->x_at), bp_near(flow->y_at), text, length, MARGIN, flow->wrap_width,
       flow->widest_at != 0 ? bp_near(flow->widest_at) : 0, 0, flow->draw);
}
static void wrap_name(const struct TextFlow *flow, uint16_t planet) {
  use_bold(flow->dc);
  wrap_piece(flow, CALL16(planet_name_text, planet), 0);
}
/* The pieces of the texts about mines, factories and resources: each one selects the bold font first, also when it is a plain one. */
static void wrap_text(const struct TextFlow *flow, uint16_t number) {
  use_bold(flow->dc);
  use_plain(flow->dc);
  wrap_piece(flow, game_text(number), 0);
}
static void wrap_number(const struct TextFlow *flow, uint16_t value) {
  use_bold(flow->dc);
  print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, value);
  wrap_piece(flow, DS_TEXT_BUFFER, 0);
}

/* What a layout function answers: the width in AX and the height in DX. */
static uint32_t text_size(int16_t right, int16_t height) { return MK_FP(height, (uint16_t)(right + MARGIN)); }
static uint32_t wrapped_size(const struct TextFlow *flow) {
  return text_size(BP_LOCAL(int16_ua, flow->widest_at), (int16_t)(*flow_y(flow) + g_text_line_height + 2));
}

/* ---- the window ---- */

/* POPUPWNDPROC: window procedure of the information pop-up, which closes when a mouse button is released.
 * Tag: 24:0x0000 FUN_10b8_0000, FAR PASCAL (window, message, wParam, lParam); DX:AX = the answer to the message.
 * Closing the window can finish a step of the tutorial. */
DECOMP(24, 0x0000, POPUPWNDPROC, FAR_PASCAL)
uint32_t POPUPWNDPROC(uint16_t hwnd, uint16_t msg, uint16_t wparam, uint32_t lparam)
{
  enum { FRAME = 40, PAINT_AT = -40, CLIENT_AT = -8, LOOKED_AT_IT = 4 /* g_tutorial_flags_high */ };
  FRAME_ENTER_REGS(FRAME, 1);
  uint32_t result = 0;
  switch (msg) {
    case WM_CREATE: break;
    case WM_PAINT: {
      uint16_t dc = BeginPaint(hwnd, bp_far(PAINT_AT));
      CALL(paint_info_popup, hwnd, dc);
      EndPaint(hwnd, bp_far(PAINT_AT));
      break;
    }
    case WM_ERASEBKGND: {
      uint16_t kind = INFO_WORD(INFO_KIND);
      if (kind == INFO_KIND_TECH_ITEM || kind == INFO_KIND_DESIGN || kind == INFO_KIND_HULL) {
        GetClientRect(hwnd, bp_far(CLIENT_AT));
        FillRect(wparam, bp_far(CLIENT_AT), g_brush_btnface);
        result = 1;
      } else {
        result = DefWindowProc(hwnd, msg, wparam, lparam);
      }
      break;
    }
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
      if (g_hwnd_info_popup == 0) break;
      DestroyWindow(g_hwnd_info_popup);
      g_hwnd_info_popup = 0;
      INFO_WORD(INFO_KIND) = 0;
      ReleaseCapture();
      if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) {
        g_tutorial_flags_high |= LOOKED_AT_IT;
        CALL(next_tutorial_step);
      }
      break;
    default: result = DefWindowProc(hwnd, msg, wparam, lparam); break;
  }
  FRAME_LEAVE();
  return result;
}

/* ---- the kinds that are not a running text: paint_info_popup draws them, show_info_popup knows their size ---- */
enum {
  UNKNOWN = 590, SHIP_NAME = 597, SHIP_NAME_LENGTH = 9, PLANET_LABEL = 598, WIDEST_ID = 599 /* "9999" */, WIDEST_ID_LENGTH = 4,
  WIDEST_MINERAL_LINE = 600 /* "Mineral Concentration: 0000000kT" */, Y_LABEL = 601, X_LABEL = 602, ID_LABEL = 603, PLAYER_NUMBER = 604,
  CONCENTRATION = 606, ON_SURFACE = 607, MINING_RATE = 608, MINING_RATE_LENGTH = 13, DAMAGE = 822, WIDEST_DAMAGE = 1276 /* "99999@99%" */,
  HOME_WORLD_MARK = 1295 /* " (HW)" */, COUNTS_AS_30 = 1296 /* " (30)" */
};
enum { PAINT_FRAME = 70, CLIENT_AT = -30, DESIGN_NAME_AT = -70 };

static RectUA *client(void) { return &BP_LOCAL(RectUA, CLIENT_AT); }
/* A label or a number that ends at x. */
static void draw_right(uint16_t dc, int16_t x, int16_t y, uint16_t text, uint16_t length) { CALL(draw_text_right, dc, x, y, text, length, 0); }
static void draw_label(uint16_t dc, int16_t x, int16_t y, uint16_t number, uint16_t length) { draw_right(dc, x, y, game_text(number), length); }
/* What was printed into the text buffer. */
static void draw_value(uint16_t dc, int16_t x, int16_t y, uint16_t length) { TextOut(dc, x, y, ds_far(DS_TEXT_BUFFER), (int16_t)length); }
/* The place of line 1 to 3 under the title: the middle one is as far from the top as two lines and their gaps. */
static int16_t second_line(void) { return (int16_t)(g_text_line_height + MARGIN); }
static int16_t third_line(void) { return (int16_t)((g_text_line_height + 2) * 2); }
static int16_t fourth_line(void) { return (int16_t)(3 * g_text_line_height + MARGIN); }
static uint16_t player_name(uint16_t player) { return CALL16(format_player_name, player, 1, 1, 1, 0, 0); }

/* The concentration of a mineral; with a mark on a home world, where it counts as at least 30. */
static uint16_t print_concentration(void) {
  enum { HOME_WORLD_LEAST = 30 };
  int32_t concentration = (int32_t)INFO_DWORD(INFO_CONCENTRATION);
  if (concentration <= 0) return print_text(DS_TEXT_BUFFER, UNKNOWN);
  uint16_t length = (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), g_fmt_long, (uint32_t)concentration);
  if (INFO_DWORD(INFO_IS_HOME_WORLD) == 0) return length;
  return (uint16_t)(length + print_text((uint16_t)(DS_TEXT_BUFFER + length), concentration >= HOME_WORLD_LEAST ? HOME_WORLD_MARK : COUNTS_AS_30));
}
static void paint_mineral(uint16_t dc) {
  enum { DS_KILOTONS = 3030, DS_KILOTONS_A_YEAR = 3036 };
  draw_centred(dc, client()->right >> 1, MARGIN, g_cargo_names[INFO_WORD(INFO_MINERAL)], 0);
  use_plain(dc);
  uint16_t longest = game_text(CONCENTRATION);
  int16_t values = (int16_t)(text_width(dc, longest, text_length(longest)) + MARGIN);

  draw_label(dc, values, second_line(), ON_SURFACE, 0);
  uint16_t length;
  if ((int32_t)INFO_DWORD(INFO_ON_SURFACE) >= 0) {
    length = (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), DS_KILOTONS, INFO_DWORD(INFO_ON_SURFACE));
  } else {
    copy_value(ds_far(game_text(UNKNOWN)));
    length = text_length(DS_TEXT_BUFFER);
  }
  draw_value(dc, values, second_line(), length);

  draw_label(dc, values, third_line(), CONCENTRATION, 0);
  length = print_concentration();
  draw_value(dc, values, third_line(), length);

  if ((int32_t)INFO_DWORD(INFO_MINED) < 0) return;
  draw_label(dc, values, fourth_line(), MINING_RATE, MINING_RATE_LENGTH);
  length = (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), DS_KILOTONS_A_YEAR, INFO_DWORD(INFO_MINED));
  draw_value(dc, values, fourth_line(), length);
}

static void paint_player(uint16_t dc) {
  int16_t middle = client()->right >> 1;
  draw_centred(dc, middle, MARGIN, player_name(INFO_WORD(INFO_PLAYER)), 0);
  uint16_t length = print_value(PLAYER_NUMBER, (uint16_t)(INFO_WORD(INFO_PLAYER) + 1));
  draw_centred(dc, middle, second_line(), DS_TEXT_BUFFER, length);
}

static const struct Fleet *shown_fleet(void) { return FAR_AT(struct Fleet, INFO_DWORD(INFO_FLEET)); }
/* Write the name of a design of the fleet's owner into the frame; the answer is its length. */
static int16_t load_design_name(uint16_t design, int16_t name_at) {
  CALL(design_display_name, map_object_owner((uint8_t)(shown_fleet()->id >> 8)), design, bp_near(name_at));
  return (int16_t)strlen(LIN(bp_far(name_at)));
}
/* "ships@percent": how many ships of a design are damaged, and how much each of them. */
static uint16_t print_damage(uint16_t ships, uint16_t damage) {
  enum { DS_SHIPS_AND_PERCENT = 3047, ALL = 100, PER_PERCENT = 5 };
  int16_t damaged = (int16_t)((int32_t)(int16_t)ships * (damage & FLEET_DAMAGE_PCT_MASK) / ALL);
  uint16_t percent = (uint16_t)(damage / PER_PERCENT >> FLEET_DAMAGE_SHIFT);
  return print_two(DS_SHIPS_AND_PERCENT, damaged <= 0 ? 1 : (uint16_t)damaged, percent == 0 ? 1 : percent);
}
static void paint_fleet_title(uint16_t dc, int16_t counts) {
  enum { DS_NUMBER_SIGN = 3045 };
  use_bold(dc);
  text_at(dc, MARGIN, MARGIN, SHIP_NAME, SHIP_NAME_LENGTH);
  draw_right(dc, counts, MARGIN, DS_NUMBER_SIGN, 1);
  if (INFO_WORD(INFO_DAMAGE_WIDTH) != 0) {
    uint16_t length = load_value(DAMAGE);
    draw_right(dc, (int16_t)(client()->right - MARGIN), MARGIN, DS_TEXT_BUFFER, length);
    PatBlt(dc, MARGIN, (int16_t)(g_text_line_height + 2), (int16_t)(client()->right - 2 * MARGIN), 1, BLACKNESS);
  }
  use_plain(dc);
}
/* Three columns: the designs, the number of ships and, if it is known, the damage, with the damaged designs in red. */
static void paint_fleet(uint16_t dc) {
  enum { RED = 255, BLACK = 0 };
  if ((int16_t)(client()->bottom - client()->top) < (int16_t)(2 * g_text_line_height)) { /* there is no ship */
    uint16_t length = load_value(NONE_TEXT);
    draw_value(dc, MARGIN, MARGIN, length);
    use_plain(dc);
    return;
  }
  int16_t counts = (int16_t)(client()->right - INFO_WORD(INFO_DAMAGE_WIDTH) - MARGIN), y = second_line();
  bool shows_damage = INFO_WORD(INFO_SHOWS_DAMAGE) != 0;
  paint_fleet_title(dc, counts);
  for (uint16_t design = 0; design < SHIP_DESIGNS_PER_PLAYER; design++) {
    uint16_t ships = shown_fleet()->ship_count[design], damage = shown_fleet()->damage[design];
    if ((int16_t)ships <= 0) continue;
    if (shows_damage) SetTextColor(dc, damage != 0 ? RED : BLACK);
    int16_t name_length = load_design_name(design, DESIGN_NAME_AT);
    TextOut(dc, MARGIN, y, bp_far(DESIGN_NAME_AT), name_length);
    uint16_t length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, ships);
    draw_right(dc, counts, y, DS_TEXT_BUFFER, length);
    if (shows_damage && damage != 0) {
      length = print_damage(ships, damage);
      draw_right(dc, (int16_t)(client()->right - MARGIN), y, DS_TEXT_BUFFER, length);
    }
    y = (int16_t)(y + g_text_line_height);
  }
  if (shows_damage) SetTextColor(dc, BLACK);
}

/* The selected planet: name, id (counted from 1) and position. */
static void paint_place(uint16_t dc) {
  uint16_t label = game_text(PLANET_LABEL);
  int16_t values = (int16_t)(text_width(dc, label, text_length(label)) + MARGIN);
  use_bold(dc);
  draw_right(dc, values, MARGIN, label, text_length(label));
  draw_label(dc, values, second_line(), ID_LABEL, 0);
  draw_label(dc, values, third_line(), X_LABEL, 0);
  draw_label(dc, values, fourth_line(), Y_LABEL, 0);

  uint16_t name = CALL16(planet_name_text, g_selected_planet);
  use_plain(dc);
  TextOut(dc, values, MARGIN, ds_far(name), text_length(name));
  uint32_t position = NEAR_AT(struct NearestHit, DS_SELECTED_PLACE).position;
  uint16_t length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, (uint16_t)(g_selected_planet + 1));
  draw_value(dc, values, second_line(), length);
  length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, (uint16_t)position);
  draw_value(dc, values, third_line(), length);
  length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, (uint16_t)(position >> 16));
  draw_value(dc, values, fourth_line(), length);
}

/* A design: the hull with its slots, the name to the right of the picture, and the numbers below. */
static void paint_design(uint16_t window, uint16_t dc) {
  enum { ALL = 0xffff, NUMBERS_TOP = 306, INDENT = 6, PICTURE_WIDTH = 76, NAME_TOP = 6 };
  struct ShipDesign *design = FAR_AT(struct ShipDesign, INFO_DWORD(INFO_DESIGN));
  g_designing_starbases = (int16_t)design->hull >= FIRST_STARBASE_HULL;
  CALL(draw_design_layout, window, dc, bp_near(CLIENT_AT), ALL);
  client()->top = (int16_t)(g_text_line_height + NUMBERS_TOP);
  client()->left = (int16_t)(client()->left + INDENT);
  use_bold(dc);
  SetBkMode(dc, TRANSPARENT);
  copy_value(INFO_DWORD(INFO_DESIGN) + offsetof(struct ShipDesign, name));
  draw_centred(dc, (int16_t)(((client()->right - PICTURE_WIDTH) >> 1) + PICTURE_WIDTH), NAME_TOP, DS_TEXT_BUFFER, 0);
  CALL(draw_design_numbers, window, dc, ALL, bp_near(CLIENT_AT));
}

/* paint_info_popup: draw the pop-up for the thing in the descriptor.
 * Tag: 24:0x00ca FUN_10b8_00ca, FAR CDECL (window, dc); DX:AX = what the last SetBkColor answers. */
DECOMP(24, 0x00ca, paint_info_popup, FAR_CDECL)
uint32_t paint_info_popup(uint16_t hwnd, uint16_t hdc)
{
  enum { WHITE = 16777215, BLACK = 0 };
  FRAME_ENTER_REGS(PAINT_FRAME, 2);
  uint32_t old_back = SetBkColor(hdc, WHITE);
  uint32_t old_color = SetTextColor(hdc, BLACK);
  int16_t old_mode = SetBkMode(hdc, OPAQUE);
  uint16_t old_font = SelectObject(hdc, g_font_arial_bold_8pt);
  GetClientRect(hwnd, bp_far(CLIENT_AT));
  int16_t right = client()->right;
  switch (INFO_WORD(INFO_KIND)) {
    case INFO_KIND_PLANET_MINERAL: paint_mineral(hdc); break;
    case INFO_KIND_PLAYER: paint_player(hdc); break;
    case INFO_KIND_FLEET: paint_fleet(hdc); break;
    case INFO_KIND_PLACE: paint_place(hdc); break;
    case INFO_KIND_ENVIRONMENT: CALL(layout_environment_info, hdc, DRAW); break;
    case INFO_KIND_ZIP_ORDER_HELP: CALL(layout_zip_order_help, hdc, right >> 1, DRAW); break;
    case INFO_KIND_COLONISTS: CALL(layout_colonist_info, hdc, DRAW); break;
    case INFO_KIND_MINE_FACTORY: CALL(layout_mine_factory_info, hdc, right, DRAW); break;
    case INFO_KIND_TECH_ITEM: CALL(paint_tech_item_panel, hdc, right, client()->bottom, DS_INFO + INFO_ITEM); break;
    case INFO_KIND_TEXT: CALL(layout_text_tooltip, hdc, right, DRAW); break;
    case INFO_KIND_DESIGN:
    case INFO_KIND_HULL: paint_design(hwnd, hdc); break;
    case INFO_KIND_RESOURCES: CALL(layout_resource_info, hdc, right, DRAW); break;
    default: break;
  }
  SelectObject(hdc, old_font);
  SetBkMode(hdc, old_mode);
  SetTextColor(hdc, old_color);
  uint32_t result = SetBkColor(hdc, old_back);
  FRAME_LEAVE();
  return result;
}

/* ---- the size of the window ---- */
enum { SHOW_FRAME = 66, POINT_AT = -20, HEIGHT_AT = -14, WIDTH_AT = -6, SHIP_NAME_AT = -66, PADDING = 8 /* both margins */ };

static void set_size(int16_t width, int16_t height) {
  BP_LOCAL(int16_ua, WIDTH_AT) = width;
  BP_LOCAL(int16_ua, HEIGHT_AT) = height;
}
/* The size that a layout function answers, and the border. */
static void set_text_size(uint32_t size) { set_size((int16_t)((uint16_t)size + 2), (int16_t)((uint16_t)(size >> 16) + 2)); }
static int16_t width_of(uint16_t dc, uint16_t text) { return text_width(dc, text, text_length(text)); }
static int16_t larger(int16_t a, int16_t b) { return a > b ? a : b; }

static void measure_mineral(uint16_t dc) {
  int16_t width = width_of(dc, game_text(WIDEST_MINERAL_LINE)), lines = (int32_t)INFO_DWORD(INFO_MINED) >= 0 ? 4 : 3;
  set_size((int16_t)(width + PADDING), (int16_t)(lines * g_text_line_height + PADDING));
}
static void measure_player(uint16_t dc) {
  enum { DS_LONGEST_NUMBER = 3055 /* "Player #16" */, LONGEST_NUMBER_LENGTH = 10 };
  use_bold(dc);
  int16_t name = (int16_t)(width_of(dc, player_name(INFO_WORD(INFO_PLAYER))) + PADDING);
  int16_t number = (int16_t)(text_width(dc, DS_LONGEST_NUMBER, LONGEST_NUMBER_LENGTH) + PADDING);
  set_size(larger(name, number), (int16_t)((g_text_line_height + MARGIN) * 2));
}
/* The columns of the fleet; the width of the third one is noted in the descriptor, 0 = there is no damage to show. */
static void measure_fleet(uint16_t dc) {
  enum { COLUMN_GAPS = 16 };
  int16_t height = (int16_t)(g_text_line_height + PADDING);
  use_bold(dc);
  int16_t names = width_of(dc, game_text(SHIP_NAME)), counts = 0, damages = 0;
  use_plain(dc);
  for (uint16_t design = 0; design < SHIP_DESIGNS_PER_PLAYER; design++) {
    if ((int16_t)shown_fleet()->ship_count[design] <= 0) continue;
    height = (int16_t)(height + g_text_line_height);
    int16_t length = load_design_name(design, SHIP_NAME_AT);
    names = larger((int16_t)GetTextExtent(dc, bp_far(SHIP_NAME_AT), length), names);
    length = print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, shown_fleet()->ship_count[design]);
    counts = larger(text_width(dc, DS_TEXT_BUFFER, (uint16_t)length), counts);
    bool is_damaged = shown_fleet()->damage[design] >> FLEET_DAMAGE_SHIFT != 0;
    if (INFO_WORD(INFO_SHOWS_DAMAGE) != 0 && is_damaged && damages == 0) damages = (int16_t)(width_of(dc, game_text(WIDEST_DAMAGE)) + MARGIN);
  }
  INFO_WORD(INFO_DAMAGE_WIDTH) = (uint16_t)damages;
  set_size((int16_t)(damages + counts + names + COLUMN_GAPS), height);
}
static void measure_place(uint16_t dc) {
  use_bold(dc);
  int16_t labels = (int16_t)(width_of(dc, game_text(PLANET_LABEL)) + PADDING);
  uint16_t name = CALL16(planet_name_text, g_selected_planet);
  use_plain(dc);
  int16_t name_width = width_of(dc, name), id_width = text_width(dc, game_text(WIDEST_ID), WIDEST_ID_LENGTH);
  set_size((int16_t)(labels + larger(name_width, id_width)), (int16_t)((g_text_line_height + 2) * 4));
}
static void measure_item(void) {
  enum { WIDTH = 344, SMALL_FONT = 14, WIDER = 40, LINES = 12, OTHER_HEIGHT = 78 };
  set_size((int16_t)(WIDTH + ((int16_t)g_text_line_height > SMALL_FONT ? WIDER : 0)),
           (int16_t)(LINES * g_text_line_height + g_cell_height_10pt + OTHER_HEIGHT));
}
/* This also tells the ship designer, whose functions draw the design, what to show. */
static void measure_design(void) {
  enum { VIEW_EXISTING = 0, VIEW_HULLS = 1, WIDTH = 340, LINES = 7, ABILITY_LINES = 3, OTHER_HEIGHT = 314, HIGH_DISPLAY = 192 /* g_program_flags_b */ };
  bool is_design = INFO_WORD(INFO_KIND) == INFO_KIND_DESIGN;
  g_designer_view = is_design ? VIEW_EXISTING : VIEW_HULLS;
  g_design_shown = INFO_DWORD(INFO_DESIGN);
  CALL(place_design_slots);
  int16_t lines = (g_program_flags_b & HIGH_DISPLAY) != 0 && is_design ? LINES + ABILITY_LINES : LINES;
  set_size(WIDTH, (int16_t)(lines * g_text_line_height + OTHER_HEIGHT));
}
static void measure_popup(uint16_t dc) {
  enum { WRAP_AT = 200, EMPTY_WIDTH = 120, EMPTY_HEIGHT = 80 };
  switch (INFO_WORD(INFO_KIND)) {
    case INFO_KIND_PLANET_MINERAL: measure_mineral(dc); break;
    case INFO_KIND_PLAYER: measure_player(dc); break;
    case INFO_KIND_FLEET: measure_fleet(dc); break;
    case INFO_KIND_PLACE: measure_place(dc); break;
    case INFO_KIND_ENVIRONMENT: set_text_size(CALL(layout_environment_info, dc, MEASURE)); break;
    case INFO_KIND_ZIP_ORDER_HELP: set_text_size(CALL(layout_zip_order_help, dc, 0, MEASURE)); break;
    case INFO_KIND_COLONISTS: set_text_size(CALL(layout_colonist_info, dc, MEASURE)); break;
    case INFO_KIND_MINE_FACTORY: set_text_size(CALL(layout_mine_factory_info, dc, WRAP_AT, MEASURE)); break;
    case INFO_KIND_TECH_ITEM: measure_item(); break;
    case INFO_KIND_TEXT: set_text_size(CALL(layout_text_tooltip, dc, INFO_WORD(INFO_TEXT_WIDTH), MEASURE)); break;
    case INFO_KIND_DESIGN:
    case INFO_KIND_HULL: measure_design(); break;
    case INFO_KIND_RESOURCES: set_text_size(CALL(layout_resource_info, dc, WRAP_AT, MEASURE)); break;
    case INFO_KIND_EMPTY: set_size(EMPTY_WIDTH, EMPTY_HEIGHT); break;
    default: break;
  }
}

/* The place, or the last one where the window still fits on the screen. The original asks for the size of the screen each time. */
static int16_t fitting_place(int16_t metric, int16_t place, int16_t size) {
  return (int16_t)(GetSystemMetrics(metric) - size) > place ? place : (int16_t)(GetSystemMetrics(metric) - size);
}
static int16_t keep_on_screen(int16_t metric, int16_t place, int16_t size) {
  return fitting_place(metric, place, size) < 0 ? 0 : fitting_place(metric, place, size);
}

/* show_info_popup: open the pop-up for the thing in the descriptor, with its lower right corner at the mouse if it fits there.
 * Tag: 24:0x091e FUN_10b8_091e, FAR CDECL (window, x, y in the window); AX = the window that had the mouse.
 * For an unknown kind the size is what the stack holds, so width and height stay in the frame. */
DECOMP(24, 0x091e, show_info_popup, FAR_CDECL)
uint16_t show_info_popup(uint16_t hwnd, uint16_t x, uint16_t y)
{
  enum { SM_CXSCREEN = 0, SM_CYSCREEN = 1, DS_POPUP_CLASS = 464 };
  FRAME_ENTER_REGS(SHOW_FRAME, 2);
  PointUA *point = &BP_LOCAL(PointUA, POINT_AT);
  point->x = (int16_t)x;
  point->y = (int16_t)y;
  ClientToScreen(hwnd, bp_far(POINT_AT));
  uint16_t dc = GetDC(hwnd);
  uint16_t old_font = SelectObject(dc, g_font_arial_8pt);
  measure_popup(dc);
  SelectObject(dc, old_font);
  ReleaseDC(hwnd, dc);

  int16_t width = BP_LOCAL(int16_ua, WIDTH_AT), height = BP_LOCAL(int16_ua, HEIGHT_AT);
  point->x = keep_on_screen(SM_CXSCREEN, (int16_t)(point->x - width), width);
  point->y = keep_on_screen(SM_CYSCREEN, (int16_t)(point->y - height), height);
  g_hwnd_info_popup = CreateWindow(ds_far(DS_POPUP_CLASS), 0, WS_POPUP | WS_VISIBLE | WS_BORDER, point->x, point->y, width, height,
                                            hwnd, 0, g_app_instance, 0);
  SendMessage(g_hwnd_info_popup, WM_SETFONT, g_font_arial_8pt, 0);
  uint16_t previous = SetCapture(g_hwnd_info_popup);
  FRAME_LEAVE();
  return previous;
}

/* ---- pop-up menus ---- */
enum { MENU_FRAME = 172, MENU_TEXT_AT = -168, MENU_MESSAGE_AT = -40, MENU_POINT_AT = -22 };
enum { FIRST_COMMAND = IDM_POPUP_FIRST, LAST_COMMAND = IDM_POPUP_LAST }; /* the main window takes them for any pop-up menu */
enum { MARKS_FROM_ITEMS = -2 };

/* The two lists that a menu is made of: near pointers, 0 = there is none. */
struct MenuLists {
  uint16_t items;   /* double words: things of the map, or whether an entry has a check mark */
  uint16_t labels;  /* near pointers to texts */
  int16_t count;
  int16_t selected; /* the entry with the check mark, or MARKS_FROM_ITEMS */
};
static uint32_t menu_item(const struct MenuLists *lists, uint16_t n) { return NEAR_AT(uint32_ua, lists->items + n * sizeof(uint32_t)); }
static uint16_t menu_label(const struct MenuLists *lists, uint16_t n) { return NEAR_AT(uint16_ua, lists->labels + n * sizeof(uint16_t)); }

static void append_separator(uint16_t menu) { AppendMenu(menu, MF_SEPARATOR, 0, 0); }
/* Every & is doubled, so that it is shown and does not underline the next letter. */
static void append_entry(uint16_t menu, uint16_t n, uint16_t text, bool is_checked) {
  uint8_t *out = LIN(bp_far(MENU_TEXT_AT));
  for (const uint8_t *in = LINN(text); *in != 0; in++) {
    *out++ = *in;
    if (*in == '&') *out++ = '&';
  }
  *out = 0;
  AppendMenu(menu, is_checked ? MF_CHECKED : 0, (uint16_t)(FIRST_COMMAND + n), bp_far(MENU_TEXT_AT));
}
/* An entry with a label; the label "\xff" is a separator. */
static void append_label(uint16_t menu, uint16_t n, uint16_t label, bool is_checked) {
  enum { SEPARATOR = 0xff };
  if (NEAR_AT(uint8_t, label) == SEPARATOR && NEAR_AT(uint8_t, label + 1) == 0) append_separator(menu);
  else append_entry(menu, n, label, is_checked);
}
/* The name of a thing of the map. */
static uint16_t thing_name(uint32_t thing) {
  enum { DS_DEEP_SPACE = 3066, FLEET_ID = 32768 };
  uint16_t id = (uint16_t)thing;
  if ((thing & THING_IS_SPACE) != 0) return DS_DEEP_SPACE;
  if ((thing & THING_IS_TEXT) != 0) return game_text(id);
  if ((thing & THING_IS_MAP_OBJECT) != 0) return CALL16(map_object_description, id);
  if ((thing & THING_IS_FLEET) != 0) return CALL16(fleet_description, id | FLEET_ID);
  return CALL16(planet_name_text, id);
}
static void append_thing(uint16_t menu, const struct MenuLists *lists, uint16_t n) {
  uint32_t thing = menu_item(lists, n);
  if (thing == UINT32_MAX) append_separator(menu);
  else append_entry(menu, n, thing_name(thing), lists->selected == (int16_t)n);
}
/* A sub-menu: a label 0 at entry n, the title, then its entries up to the next label 0. The answer is the entry where it ends. */
static uint16_t append_submenu(uint16_t menu, uint16_t submenu, const struct MenuLists *lists, uint16_t n) {
  bool has_marks = lists->items != 0;
  uint16_t title = menu_label(lists, (uint16_t)(n + 1));
  bool is_checked = has_marks && (uint16_t)menu_item(lists, (uint16_t)(n + 1)) != 0;
  for (n = (uint16_t)(n + 2); (int16_t)n < lists->count && menu_label(lists, n) != 0; n++) {
    bool is_entry_checked = has_marks ? (uint16_t)menu_item(lists, n) != 0 : lists->selected == (int16_t)n;
    if (!has_marks && is_entry_checked) is_checked = true;
    append_label(submenu, n, menu_label(lists, n), is_entry_checked);
  }
  AppendMenu(menu, (uint16_t)((is_checked ? MF_CHECKED : 0) | MF_POPUP), submenu, ds_far(title));
  return n;
}
/* Open the menu, and read the command that it has sent to the main window: the number of the entry, 0xffff = none. */
static uint16_t track_menu(uint16_t menu, uint16_t submenu, uint16_t right_button) {
  const PointUA *point = &BP_LOCAL(PointUA, MENU_POINT_AT);
  TrackPopupMenu(menu, right_button != 0 ? TPM_RIGHTBUTTON : 0, point->x, point->y, 0, g_main_window, 0);
  DestroyMenu(menu);
  if (submenu != 0) DestroyMenu(submenu);
  bool has_command = PeekMessage(bp_far(MENU_MESSAGE_AT), g_main_window, WM_COMMAND, WM_COMMAND, PM_NOYIELD) != 0;
  uint16_t command = BP_LOCAL(MSG16, MENU_MESSAGE_AT).wParam;
  return has_command && command >= FIRST_COMMAND && command <= LAST_COMMAND ? (uint16_t)(command - FIRST_COMMAND) : 0xffff;
}

/* popup_menu_choose: let the player choose from a pop-up menu at a place in a window.
 * Tag: 24:0x0e24 FUN_10b8_0e24, FAR CDECL (window, x, y, number of entries, items, labels, checked entry, not 0 = the right button chooses too);
 * AX = the chosen entry, also in g_popup_choice, or 0xffff.
 * The entries are things of the map (items: THING_IS_* and an id, a planet if no bit is set, -1 = a separator) or texts (labels). With both
 * lists and the checked entry -2 the texts are shown and the items tell which ones have a check mark. */
DECOMP(24, 0x0e24, popup_menu_choose, FAR_CDECL)
uint16_t popup_menu_choose(uint16_t hwnd, uint16_t x, uint16_t y, int16_t count, uint16_t items, uint16_t labels, int16_t selected,
                           uint16_t right_button)
{
  FRAME_ENTER_REGS(MENU_FRAME, 2);
  const struct MenuLists lists = {items, labels, count, selected};
  bool shows_labels = items == 0 || (selected == MARKS_FROM_ITEMS && labels != 0);
  uint16_t submenu = 0;
  BP_LOCAL(PointUA, MENU_POINT_AT).x = (int16_t)x;
  BP_LOCAL(PointUA, MENU_POINT_AT).y = (int16_t)y;
  ClientToScreen(hwnd, bp_far(MENU_POINT_AT));
  uint16_t menu = CreatePopupMenu();
  g_popup_choice = 0xffff;
  for (uint16_t n = 0; (int16_t)n < count; n++) {
    if (!shows_labels) {
      append_thing(menu, &lists, n);
    } else if (menu_label(&lists, n) == 0) {
      submenu = CreatePopupMenu();
      n = append_submenu(menu, submenu, &lists, n);
    } else {
      bool is_checked = selected == MARKS_FROM_ITEMS ? menu_item(&lists, n) != 0 : selected == (int16_t)n;
      append_label(menu, n, menu_label(&lists, n), is_checked);
    }
  }
  uint16_t choice = track_menu(menu, submenu, right_button);
  if (choice != 0xffff) g_popup_choice = choice;
  FRAME_LEAVE();
  return g_popup_choice;
}

/* ---- the environment of a planet ---- */
enum {
  IF_YOU_TERRAFORM = 354, VALUE_WOULD_IMPROVE = 355, OUTSIDE_THE_RANGE = 356, AWAY_FROM_IDEAL = 357, TO = 586, TO_LENGTH = 4, ON = 587, ON_LENGTH = 4,
  MODIFY_THE = 588, CURRENTLY_IS = 589, IMMUNE_TO = 591, TO_THE_EFFECTS_OF = 592, COLONISTS_PREFER = 593, IS_BETWEEN = 594, AND = 595, AND_LENGTH = 5,
  YOU_POSSESS_TECHNOLOGY = 596, WITHIN_THE_RANGE_OF = 583,
  /* "." for four sentences here and two about colonists: the compiler has kept each copy */
  DS_PERIOD_CURRENT = 3077, DS_PERIOD_IMMUNE = 3079, DS_PERIOD_PREFER = 3081, DS_PERIOD_REACH = 3083, DS_PERIOD_OWN = 3093, DS_PERIOD_ENEMY = 3100
};
enum { ENVIRONMENT_FRAME = 114, SENTENCE_AT = -112 };
enum { NONE = 0xffff };

static uint16_t axis_name(void) { return g_environment_names[INFO_WORD(INFO_AXIS)]; }
/* A value as the player sees it, for example "35C". */
static uint16_t value_text(uint16_t value) { return CALL16(environment_text, INFO_WORD(INFO_AXIS), value); }
static void write_value(const struct TextFlow *flow, uint16_t value) {
  use_bold(flow->dc);
  write_piece(flow, value_text(value), 0);
  use_plain(flow->dc);
}
static bool is_immune(void) { return INFO_WORD(INFO_RANGE_LOW) == NONE; }
static bool can_terraform(void) { return (int16_t)INFO_WORD(INFO_LOWEST_REACHABLE) >= 0; }

/* "Gravity currently is 1.04g." */
static void write_current_value(struct TextFlow *flow) {
  use_bold(flow->dc);
  write_piece(flow, axis_name(), 0);
  use_plain(flow->dc);
  write_text(flow, CURRENTLY_IS, 0);
  if ((int16_t)INFO_WORD(INFO_VALUE) >= 0) {
    write_value(flow, INFO_WORD(INFO_VALUE));
  } else {
    use_bold(flow->dc);
    write_text(flow, UNKNOWN, 0);
    use_plain(flow->dc);
  }
  write_piece(flow, DS_PERIOD_CURRENT, 1);
  new_line(flow);
}
/* "Your colonists prefer planets where the / Gravity is between 0.22g and 4.40g.", or that they are immune to it. */
static void write_habitable_range(struct TextFlow *flow) {
  if (is_immune()) {
    write_text(flow, IMMUNE_TO, 0);
    new_line(flow);
    write_text(flow, TO_THE_EFFECTS_OF, 0);
    write_piece(flow, axis_name(), 0);
    write_piece(flow, DS_PERIOD_IMMUNE, 1);
  } else {
    write_text(flow, COLONISTS_PREFER, 0);
    new_line(flow);
    write_piece(flow, axis_name(), 0);
    write_text(flow, IS_BETWEEN, 0);
    write_value(flow, INFO_WORD(INFO_RANGE_LOW));
    write_text(flow, AND, AND_LENGTH);
    write_value(flow, INFO_WORD(INFO_RANGE_HIGH));
    write_piece(flow, DS_PERIOD_PREFER, 1);
  }
  new_line(flow);
}
/* "You currently possess technology to / modify the Gravity on Alpha / within the range of 0.80g to 1.20g." */
static void write_reachable_range(struct TextFlow *flow) {
  write_text(flow, YOU_POSSESS_TECHNOLOGY, 0);
  new_line(flow);
  write_text(flow, MODIFY_THE, 0);
  write_piece(flow, axis_name(), 0);
  write_text(flow, ON, ON_LENGTH);
  write_name(flow, INFO_WORD(INFO_PLANET));
  new_line(flow);
  write_text(flow, WITHIN_THE_RANGE_OF, 0);
  write_value(flow, INFO_WORD(INFO_LOWEST_REACHABLE));
  write_text(flow, TO, TO_LENGTH);
  write_value(flow, INFO_WORD(INFO_HIGHEST_REACHABLE));
  write_piece(flow, DS_PERIOD_REACH, 1);
  new_line(flow);
}
/* The reachable value that is nearest to the ideal; NONE if none is nearer than the current value. */
static uint16_t best_reachable_value(void) {
  int16_t value = (int16_t)INFO_WORD(INFO_VALUE), ideal = (int16_t)INFO_WORD(INFO_IDEAL);
  int16_t lowest = (int16_t)INFO_WORD(INFO_LOWEST_REACHABLE), highest = (int16_t)INFO_WORD(INFO_HIGHEST_REACHABLE);
  if (value < ideal) {
    if (value >= highest) return NONE;
    return (uint16_t)(highest <= ideal ? highest : ideal);
  }
  if (value <= lowest) return NONE;
  return (uint16_t)(lowest >= ideal ? lowest : ideal);
}
/* "If you were to terraform Gravity to 1.00g, the planet's value would improve to 87%." The new value of the planet is found by changing
 * the planet for a moment. */
static void wrap_improvement(const struct TextFlow *flow, uint16_t best) {
  enum { DS_PERCENT = 3085 };
  uint32_t planet = CALL(planet_by_id, INFO_WORD(INFO_PLANET));
  uint8_t *environment = &FAR_AT(struct Planet, planet)->env_current[INFO_WORD(INFO_AXIS)];
  int16_t before = CALLS(planet_value, ARG32(planet), g_current_player);
  uint8_t saved = *environment;
  *environment = (uint8_t)best;
  int16_t after = CALLS(planet_value, ARG32(planet), g_current_player);
  *environment = saved;
  if (after <= before) return;

  uint16_t length = load_value(IF_YOU_TERRAFORM);
  wrap_piece(flow, DS_TEXT_BUFFER, length);
  use_bold(flow->dc);
  wrap_piece(flow, axis_name(), 0);
  use_plain(flow->dc);
  wrap_piece(flow, game_text(TO), TO_LENGTH);
  use_bold(flow->dc);
  wrap_piece(flow, value_text(best), 0);
  use_plain(flow->dc);
  length = load_value(VALUE_WOULD_IMPROVE);
  wrap_piece(flow, DS_TEXT_BUFFER, length);
  use_bold(flow->dc);
  length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), DS_PERCENT, (uint16_t)after);
  wrap_piece(flow, DS_TEXT_BUFFER, length);
}
/* "This value is 12% away from the ideal value for your race.", or outside its habitable range. */
static void wrap_distance(const struct TextFlow *flow) {
  uint16_t value = INFO_WORD(INFO_VALUE), low = INFO_WORD(INFO_RANGE_LOW), high = INFO_WORD(INFO_RANGE_HIGH);
  int16_t outside; /* below 0: inside, and so far from the ideal */
  if ((int16_t)value < (int16_t)low) outside = diff16(low, value);
  else if ((int16_t)value > (int16_t)high) outside = diff16(value, high);
  else outside = (int16_t)-abs16(diff16(value, INFO_WORD(INFO_IDEAL)));
  load_value(outside < 0 ? AWAY_FROM_IDEAL : OUTSIDE_THE_RANGE);
  uint16_t length = (uint16_t)print_int(bp_far(SENTENCE_AT), DS_TEXT_BUFFER, (uint16_t)abs16(outside));
  use_plain(flow->dc);
  wrap_piece(flow, bp_near(SENTENCE_AT), length);
}

/* layout_environment_info: what gravity, temperature or radiation of a planet mean for the player's race, and what terraforming can do.
 * Tag: 24:0x116a FUN_10b8_116a, FAR CDECL (dc, not 0 = draw); AX = width, DX = height. */
DECOMP(24, 0x116a, layout_environment_info, FAR_CDECL)
uint32_t layout_environment_info(uint16_t hdc, uint16_t draw)
{
  enum { X_AT = -16, Y_AT = -18 };
  FRAME_ENTER_REGS(ENVIRONMENT_FRAME, 2);
  struct TextFlow flow = {.dc = hdc, .draw = draw, .x_at = X_AT, .y_at = Y_AT};
  start_flow(&flow, MARGIN);
  write_current_value(&flow);
  write_habitable_range(&flow);
  if (can_terraform()) write_reachable_range(&flow);

  flow.wrap_width = (uint16_t)(flow.widest - MARGIN);
  if (!is_immune() && INFO_WORD(INFO_VALUE) != INFO_WORD(INFO_IDEAL)) {
    uint16_t best = can_terraform() ? best_reachable_value() : NONE;
    if (best != NONE) wrap_improvement(&flow, best);
    if (INFO_WORD(INFO_VALUE) != NONE) wrap_distance(&flow);
  }
  if (*flow_x(&flow) > MARGIN) next_line(&flow);
  uint32_t size = text_size(flow.widest, (int16_t)(*flow_y(&flow) + MARGIN));
  FRAME_LEAVE();
  return size;
}

/* ---- the colonists of a planet ---- */
enum {
  NO_DEFENSES = 479, HAS_DEFENSES = 480, POPULATION_OF = 524 /* the same words as YOUR_POPULATION */, WILL_GROW = 525, WILL_NOT_GROW = 526,
  OF_YOUR_COLONISTS = 570, SUPPORT_UP_TO = 571, IT_WOULD = 572, IF_YOU_COLONIZE = 573, YOUR_POPULATION = 574, ENEMY_POPULATION = 575,
  IS_APPROXIMATELY = 576, IS_UNKNOWN = 577, IS_UNINHABITED = 578, WILL_KILL_OFF = 579, YOUR_COLONISTS_EACH_TURN = 580, OF_ALL_COLONISTS = 581,
  WILL_SUPPORT = 582, OF = 584, OF_LENGTH = 3, IS = 585, IS_LENGTH = 4
};
enum { COLONISTS_FRAME = 224, PLANET_AT = -74 /* a copy of the planet */, GROWTH_TEXT_AT = -224 };
enum { SEES_POPULATION = 3 /* Planet.info_level */ };

static struct Planet *shown_planet(void) { return &BP_LOCAL(struct Planet, PLANET_AT); }
static bool is_own(void) { return shown_planet()->owner == g_current_player; }

/* A number that was printed in hundreds: "000" is cut to "0". */
static void write_population(const struct TextFlow *flow, uint32_t hundreds) {
  if (hundreds == 0) NEAR_AT(uint8_t, DS_TEXT_BUFFER + 1) = 0;
  write_piece(flow, DS_TEXT_BUFFER, 0);
  use_plain(flow->dc);
}
/* "Your population on Alpha is 120000.", what is known of the population of another player, or that nobody lives there. */
static void write_inhabitants(struct TextFlow *flow) {
  enum { DS_SHORT_HUNDREDS = 3095, ESTIMATE_UNIT = 4 };
  if (is_own()) {
    uint32_t colonists = shown_planet()->surface_cargo[CARGO_COLONISTS];
    write_text(flow, YOUR_POPULATION, 0);
    write_name(flow, INFO_WORD(INFO_PLANET));
    write_text(flow, IS, IS_LENGTH);
    use_bold(flow->dc);
    print_long(ds_far(DS_TEXT_BUFFER), NEAR_AT(uint16_ua, DS_HUNDREDS_FORMAT), colonists);
    write_population(flow, colonists);
    write_piece(flow, DS_PERIOD_OWN, 1);
  } else if (shown_planet()->owner != OWNER_NONE) {
    write_text(flow, ENEMY_POPULATION, 0);
    write_name(flow, INFO_WORD(INFO_PLANET));
    if (shown_planet()->info_level >= SEES_POPULATION) {
      uint16_t estimate = shown_planet()->population_estimate & POPULATION_ESTIMATE_MASK;
      write_text(flow, IS_APPROXIMATELY, 0);
      use_bold(flow->dc);
      print_int(ds_far(DS_TEXT_BUFFER), DS_SHORT_HUNDREDS, (uint16_t)(estimate * ESTIMATE_UNIT));
      write_population(flow, estimate);
    } else {
      write_text(flow, IS_UNKNOWN, 0);
    }
    write_piece(flow, DS_PERIOD_ENEMY, 1);
  } else {
    write_name(flow, INFO_WORD(INFO_PLANET));
    write_text(flow, IS_UNINHABITED, 0);
  }
  new_line(flow);
}
/* "Alpha will kill off approximately 4.5% of / your colonists each turn." */
static void write_deaths(struct TextFlow *flow, int16_t value) {
  enum { PER_PERCENT = 10 };
  write_name(flow, INFO_WORD(INFO_PLANET));
  write_text(flow, WILL_KILL_OFF, 0);
  use_bold(flow->dc);
  uint16_t length = print_two(g_fmt_decimal_percent, (uint16_t)(value / -PER_PERCENT), (uint16_t)(abs16(value) % PER_PERCENT));
  write_piece(flow, DS_TEXT_BUFFER, length);
  use_plain(flow->dc);
  write_text(flow, OF, OF_LENGTH);
  new_line(flow);
  write_text(flow, is_own() ? YOUR_COLONISTS_EACH_TURN : OF_ALL_COLONISTS, 0);
  new_line(flow);
}
/* "Alpha will support a population of up to / 1000000 of your colonists.", or "If you were to colonize Alpha, it would / support up to ..." */
static void write_capacity(struct TextFlow *flow, uint32_t capacity) {
  if (is_own()) {
    write_name(flow, INFO_WORD(INFO_PLANET));
    write_text(flow, WILL_SUPPORT, 0);
  } else {
    use_plain(flow->dc);
    write_text(flow, IF_YOU_COLONIZE, 0);
    write_name(flow, INFO_WORD(INFO_PLANET));
    write_text(flow, IT_WOULD, 0);
  }
  new_line(flow);
  if (!is_own()) write_text(flow, SUPPORT_UP_TO, 0);
  use_bold(flow->dc);
  uint16_t length = (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), NEAR_AT(uint16_ua, DS_HUNDREDS_FORMAT), capacity);
  write_piece(flow, DS_TEXT_BUFFER, length);
  use_plain(flow->dc);
  write_text(flow, OF_YOUR_COLONISTS, 0);
  new_line(flow);
}
/* "Your population on Alpha will grow by 1200 to 121200 next year." */
static void wrap_growth(const struct TextFlow *flow, int16_t value) {
  uint16_t length = CALL16(load_string_near, POPULATION_OF, bp_near(GROWTH_TEXT_AT));
  wrap_piece(flow, bp_near(GROWTH_TEXT_AT), length);
  wrap_name(flow, shown_planet()->id);
  use_plain(flow->dc);
  uint32_t growth = CALL(planet_population_change, ARG32(bp_far(PLANET_AT)), 0);
  if (value != 0 && (int32_t)growth > 0) {
    uint16_t format = game_text(WILL_GROW);
    push32(growth + shown_planet()->surface_cargo[CARGO_COLONISTS]);
    length = (uint16_t)print_long(bp_far(GROWTH_TEXT_AT), format, growth);
    drop_words(2);
  } else {
    length = CALL16(load_string_near, WILL_NOT_GROW, bp_near(GROWTH_TEXT_AT));
  }
  wrap_piece(flow, bp_near(GROWTH_TEXT_AT), length);
  next_line(flow);
}
/* "Alpha has planetary defenses with approximately 45% coverage." */
static void wrap_defenses(const struct TextFlow *flow) {
  enum { COVERAGE_STEP = 6, COVERAGE_LEAST = 3 };
  wrap_name(flow, shown_planet()->id);
  use_plain(flow->dc);
  uint16_t estimate = shown_planet()->population_estimate >> DEFENSE_ESTIMATE_SHIFT;
  if (estimate == 0) {
    uint16_t length = load_value(NO_DEFENSES);
    wrap_piece(flow, DS_TEXT_BUFFER, length);
  } else {
    uint16_t length = (uint16_t)print_int(bp_far(GROWTH_TEXT_AT), game_text(HAS_DEFENSES), (uint16_t)(estimate * COVERAGE_STEP + COVERAGE_LEAST));
    wrap_piece(flow, bp_near(GROWTH_TEXT_AT), length);
  }
  next_line(flow);
}

/* layout_colonist_info: who lives on a planet, how many of the player's colonists it can feed or will kill, and how their number changes;
 * for a planet of another player also its defenses.
 * Tag: 24:0x18a4 FUN_10b8_18a4, FAR CDECL (dc, not 0 = draw); AX = width, DX = height. */
DECOMP(24, 0x18a4, layout_colonist_info, FAR_CDECL)
uint32_t layout_colonist_info(uint16_t hdc, uint16_t draw)
{
  enum { X_AT = -12, Y_AT = -14 };
  FRAME_ENTER_REGS(COLONISTS_FRAME, 2);
  struct TextFlow flow = {.dc = hdc, .draw = draw, .x_at = X_AT, .y_at = Y_AT};
  start_flow(&flow, MARGIN);
  CALL(planet_record_io, INFO_WORD(INFO_PLANET), bp_near(PLANET_AT));
  use_plain(hdc);
  write_inhabitants(&flow);
  if (shown_planet()->info_level >= SEES_POPULATION) {
    uint32_t capacity = CALL(planet_capacity, INFO_WORD(INFO_PLANET), g_current_player);
    int16_t value = CALLS(planet_value, ARG32(bp_far(PLANET_AT)), g_current_player);
    if (value < 0) write_deaths(&flow, value);
    else if ((int32_t)capacity > 0) write_capacity(&flow, capacity);

    flow.wrap_width = (uint16_t)flow.widest;
    bool has_room = (int32_t)capacity > (int32_t)shown_planet()->surface_cargo[CARGO_COLONISTS];
    if (is_own() && value >= 0 && has_room) wrap_growth(&flow, value);
    else if (!is_own() && shown_planet()->owner != OWNER_NONE) wrap_defenses(&flow);
  }
  uint32_t size = text_size(flow.widest, (int16_t)(*flow_y(&flow) + MARGIN));
  FRAME_LEAVE();
  return size;
}

/* ---- the help about ZipOrds ---- */

/* layout_zip_order_help: what a ZipOrd is and what the four sets of transport orders do.
 * Tag: 24:0x208c FUN_10b8_208c, FAR CDECL (dc, middle of the window, not 0 = draw); AX = width, DX = height.
 * The original keeps y in a register, not in the frame. */
DECOMP(24, 0x208c, layout_zip_order_help, FAR_CDECL)
uint32_t layout_zip_order_help(uint16_t hdc, uint16_t center_x, uint16_t draw)
{
  enum { FRAME = 10, X_AT = -6, Y_AT = -4, TITLE = 609, INTRODUCTION = 569 /* its lines are numbered downwards */, INTRODUCTION_LINES = 4, ORDERS = 4 };
  static const struct { uint16_t name, help; } orders[ORDERS] = {{562, 563}, {564, 565}, {560, 561}, {558, 559}}; /* QuikLoad, QuikDrop, WaitLoad, Clear */
  FRAME_ENTER_REGS(FRAME, 2);
  struct TextFlow flow = {.dc = hdc, .draw = draw, .x_at = X_AT, .y_at = Y_AT};
  start_flow(&flow, MARGIN);
  use_bold(hdc);
  if (draw != 0) {
    uint16_t title = game_text(TITLE);
    draw_centred(hdc, (int16_t)center_x, MARGIN, title, (uint16_t)text_length(title));
  }
  next_line(&flow);
  use_plain(hdc);
  for (uint16_t line = 0; line < INTRODUCTION_LINES; line++) {
    write_text(&flow, (uint16_t)(INTRODUCTION - line), 0);
    new_line(&flow);
  }
  for (uint16_t n = 0; n < ORDERS; n++) {
    /* an empty line before the first order, half a line between them */
    *flow_y(&flow) = (int16_t)(*flow_y(&flow) + (n == 0 ? (int16_t)g_text_line_height : (int16_t)g_text_line_height >> 1));
    use_bold(hdc);
    write_text(&flow, orders[n].name, 0);
    use_plain(hdc);
    write_text(&flow, orders[n].help, 0);
    new_line(&flow);
  }
  uint32_t size = text_size(flow.widest, (int16_t)(*flow_y(&flow) + MARGIN));
  FRAME_LEAVE();
  return size;
}

/* ---- texts that are wrapped to the width of the window ---- */

/* "7 Mines" */
static void wrap_count(const struct TextFlow *flow, uint16_t count, uint16_t singular, uint16_t plural) {
  enum { DS_COUNT_AND_NAME = 3139 };
  use_bold(flow->dc);
  push32(ds_far(count == 1 ? singular : plural));
  print_int(ds_far(DS_TEXT_BUFFER), DS_COUNT_AND_NAME, count);
  drop_words(2);
  wrap_piece(flow, DS_TEXT_BUFFER, 0);
}

/* layout_mine_factory_info: how many mines or factories a planet has, may have and can run. "You have 7 Mines on Alpha.  You may build up
 * to 100 Mines; however, your colonists are currently capable of operating only 12 of them."
 * Tag: 24:0x23ba FUN_10b8_23ba, FAR CDECL (dc, width, not 0 = draw); AX = width, DX = height.
 * A race that lives on starbases can build neither, and is told so. */
DECOMP(24, 0x23ba, layout_mine_factory_info, FAR_CDECL)
uint32_t layout_mine_factory_info(uint16_t hdc, uint16_t width, uint16_t draw)
{
  enum { FRAME = 22, X_AT = -18, WIDEST_AT = -16, Y_AT = -14 };
  enum { DS_FACTORY = 3102, DS_FACTORIES = 3110, DS_MINE = 3120, DS_MINES = 3125, DS_TITLE = 3131 /* "%s Info" */ };
  enum { YOU_HAVE = 201, ON_PLANET = 202, YOU_MAY_BUILD = 203, CAN_OPERATE = 204, OF_THEM = 205, NO_FACTORIES = 1244, NO_MINES = 1245 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct TextFlow flow = {.dc = hdc, .draw = draw, .x_at = X_AT, .y_at = Y_AT, .widest_at = WIDEST_AT, .wrap_width = (uint16_t)(width - PADDING)};
  bool are_factories = INFO_WORD(INFO_ARE_FACTORIES) != 0;
  uint16_t singular = are_factories ? DS_FACTORY : DS_MINE, plural = are_factories ? DS_FACTORIES : DS_MINES;
  start_flow(&flow, WRAPPED_TOP);
  use_bold(hdc);
  if (draw != 0) {
    uint16_t length = (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), DS_TITLE, ds_far(singular)); /* the argument is a far pointer */
    draw_centred(hdc, (int16_t)flow.wrap_width >> 1, WRAPPED_TOP, DS_TEXT_BUFFER, length);
  }
  *flow_y(&flow) = (int16_t)(WRAPPED_TOP + g_text_line_height + MARGIN);
  if (is_alternate_reality(g_current_player)) {
    use_plain(hdc);
    wrap_piece(&flow, game_text(are_factories ? NO_FACTORIES : NO_MINES), 0);
  } else {
    wrap_text(&flow, YOU_HAVE);
    wrap_count(&flow, INFO_WORD(INFO_BUILT), singular, plural);
    wrap_text(&flow, ON_PLANET);
    wrap_name(&flow, INFO_WORD(INFO_PLANET));
    wrap_text(&flow, YOU_MAY_BUILD);
    wrap_count(&flow, INFO_WORD(INFO_FULL_COUNT), singular, plural);
    wrap_text(&flow, CAN_OPERATE);
    wrap_number(&flow, INFO_WORD(INFO_OPERABLE));
    wrap_text(&flow, OF_THEM);
  }
  uint32_t size = wrapped_size(&flow);
  FRAME_LEAVE();
  return size;
}

/* layout_resource_info: the resources of a planet and what research takes. "Alpha generates 50 resources each year.  8 of these resources have
 * been allocated to research.  That leaves 42 resources for use by the planet."
 * Tag: 24:0x25a2 FUN_10b8_25a2, FAR CDECL (dc, width, not 0 = draw); AX = width, DX = height.
 * A race that lives on starbases also reads where its resources come from, but only if research takes some. */
DECOMP(24, 0x25a2, layout_resource_info, FAR_CDECL)
uint32_t layout_resource_info(uint16_t hdc, uint16_t width, uint16_t draw)
{
  enum { FRAME = 20, X_AT = -16, WIDEST_AT = -14, Y_AT = -12 };
  enum { TITLE = 557, GENERATES = 233, EACH_YEAR = 234, FOR_RESEARCH = 235, THAT_LEAVES = 236, FOR_THE_PLANET = 237, SQUARE_ROOT = 238 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct TextFlow flow = {.dc = hdc, .draw = draw, .x_at = X_AT, .y_at = Y_AT, .widest_at = WIDEST_AT, .wrap_width = (uint16_t)(width - PADDING)};
  bool lives_on_starbases = is_alternate_reality(g_current_player);
  uint16_t resources = INFO_WORD(INFO_RESOURCES), kept = INFO_WORD(INFO_KEPT);
  start_flow(&flow, WRAPPED_TOP);
  use_bold(hdc);
  if (draw != 0) {
    uint16_t title = game_text(TITLE);
    draw_centred(hdc, (int16_t)flow.wrap_width >> 1, WRAPPED_TOP, title, (uint16_t)text_length(title));
  }
  *flow_y(&flow) = (int16_t)(WRAPPED_TOP + g_text_line_height + MARGIN);
  wrap_name(&flow, INFO_WORD(INFO_PLANET));
  wrap_text(&flow, GENERATES);
  wrap_number(&flow, resources);
  wrap_text(&flow, EACH_YEAR);
  if (diff16(resources, kept) > 0) {
    wrap_number(&flow, (uint16_t)(resources - kept));
  } else {
    use_bold(hdc);
    wrap_piece(&flow, game_text(NONE_TEXT), 0);
  }
  wrap_text(&flow, FOR_RESEARCH);
  if (resources == kept) {
    use_bold(hdc); /* for the next piece, which does not come */
  } else {
    wrap_text(&flow, THAT_LEAVES);
    wrap_number(&flow, kept);
    wrap_text(&flow, FOR_THE_PLANET);
    if (lives_on_starbases) wrap_text(&flow, SQUARE_ROOT);
  }
  uint32_t size = wrapped_size(&flow);
  FRAME_LEAVE();
  return size;
}

/* layout_text_tooltip: any text, wrapped to a width.
 * Tag: 24:0x2738 FUN_10b8_2738, FAR CDECL (dc, width, not 0 = draw); AX = width, DX = height. */
DECOMP(24, 0x2738, layout_text_tooltip, FAR_CDECL)
uint32_t layout_text_tooltip(uint16_t hdc, uint16_t width, uint16_t draw)
{
  enum { FRAME = 10, X_AT = -6, Y_AT = -4, WIDEST_AT = -2 };
  FRAME_ENTER_REGS(FRAME, 1);
  struct TextFlow flow = {.dc = hdc, .draw = draw, .x_at = X_AT, .y_at = Y_AT, .widest_at = WIDEST_AT, .wrap_width = (uint16_t)(width - PADDING)};
  start_flow(&flow, WRAPPED_TOP);
  use_plain(hdc);
  wrap_piece(&flow, INFO_WORD(INFO_TEXT), 0);
  uint32_t size = wrapped_size(&flow);
  FRAME_LEAVE();
  return size;
}
