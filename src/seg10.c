/* Decompiled code segment 10 (NE segment 10, selector 0x0050): the pane of the selected fleet. Its tiles (waypoints, waypoint task, location, fuel
 * and cargo, composition), what the controls of the pane do, the fleet the pane shows and what a fleet can carry. */

#include <stdbool.h>
#include <string.h>

#include "runtime/ctl.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/user.h"
#include "src/info.h"
#include "src/pane.h"

enum { NOBODY = 0xffff, COMPACT = 8, TEACHING = 8, FULL_REPORT = 7, SWP_MOVE_AND_SIZE = SWP_NOZORDER | SWP_NOACTIVATE };
enum { COMBOS = 3, TASK_COMBO = 0, OPTION_COMBO = 1, CARGO_COMBO = 2, DESIGNS = 16 };
enum { FLEET_FLAG_REPEAT_ORDERS = 0x02, REPEAT_SHIFT = 1 };
/* The places of the fleet tiles that the mouse can hit, besides those of pane.h. */
enum { SPOT_WARP = 0, SPOT_FUEL = 2, SPOT_CARGO = 3, SPOT_TRANSPORT_MARKER = 5, SPOT_WAYPOINT_MARKER = 12, SPOT_PATROL_WARP = 18 };
/* What draw_cargo_gauge shows. */
enum { GAUGE_FUEL = 4, GAUGE_CARGO = 5, GAUGE_WARP = 6, GAUGE_PATROL = 7 };
/* The parameters of the tasks without cargo are kept in the first two cargo orders of the waypoint. */
enum { TASK_YEARS_OR_PLAYER = 0, TASK_PATROL_RANGE = 1 };
enum { DS_CARGO_UNIT_NAMES = 2918 }; /* g_cargo_unit_names */

static inline struct Fleet *current_fleet(void) { return &NEAR_AT(struct Fleet, DS_CURRENT_FLEET); }
static inline struct Waypoint *current_waypoint(int16_t n) { return FLEET_WAYPOINT(current_fleet()->waypoints, n); }
static inline uint16_t waypoint_task(const struct Waypoint *w) { return w->flags & WAYPOINT_TASK_MASK; }
static inline uint16_t waypoint_target_kind(const struct Waypoint *w) { return (w->flags & WAYPOINT_TARGET_MASK) >> 8; }
static inline uint32_t waypoint_position(const struct Waypoint *w) { return *(const uint32_ua *)(const void *)w; }
static inline struct Fleet *fleet_at(uint32_t at) { return LIN(at); }
/* Entry n of the far array of fleets. */
static inline uint32_t fleet_entry(uint32_t table, uint16_t n) {
  return *FAR_REC(uint32_ua, FP_SEG(table), (uint16_t)(FP_OFF(table) + n * sizeof(FARPTR)));
}
static inline uint32_t button_text_color(void) { enum { DS_COLOR_BTNTEXT = 10352 }; return NEAR_AT(uint32_ua, DS_COLOR_BTNTEXT); }
static inline bool is_compact(void) { return (g_ui_flags_c_maybe & COMPACT) != 0; }
static inline bool values_only(const struct PaneTile *tile) { return (tile->flags & TILE_VALUES_ONLY) != 0; }
static inline void save_current_fleet(void) { CALL(fleet_record_io, NOBODY, DS_CURRENT_FLEET); }

/* SetWindowPos flags for a control that had the width *last: with the same width its size is left alone, when may_keep allows it. */
static uint16_t size_flags(uint16_t *last, uint16_t width, bool may_keep) {
  if (width == *last && may_keep) return SWP_MOVE_AND_SIZE | SWP_NOSIZE;
  *last = width;
  return SWP_MOVE_AND_SIZE;
}

/* ---- The waypoint tile ------------------------------------------------------------------------------------------------------------------- */

static void hide_waypoint_controls(void) {
  ShowWindow(g_waypoint_list, SW_HIDE);
  ShowWindow(g_repeat_orders_box, SW_HIDE);
}

/* The text that names the target of a waypoint. */
static uint16_t target_text(const struct Waypoint *w) {
  return CALL16(waypoint_target_text, waypoint_target_kind(w), w->target_id, ARG32(waypoint_position(w)));
}

/* draw_waypoint_tile: the list of the fleet's waypoints and, for the selected one, where it leads from or to, how far, at which warp, how
 * long and how much fuel the way takes, and the box "repeat orders".
 * Tag: 10:0x0000 FUN_1048_0000, FAR CDECL (dc, tile, fleet: near pointers); no result. At the last line the game passes the length of the
 * fuel amount with the text of the target, which is the same buffer. */
DECOMP(10, 0x0000, draw_waypoint_tile, FAR_CDECL)
void draw_waypoint_tile(uint16_t dc, uint16_t tile_at, uint16_t thing)
{
  enum { FRAME = 74, PLACE_AT = -44, CLIENT_AT = -36, GAUGE_AT = -52, FROM_AT = -70 };
  enum {
    TITLE = 880, COMING_FROM = 881, NEXT_WAYPOINT = 882, DISTANCE = 879, DISTANCE_LENGTH = 8, WARP_FACTOR = 877, TRAVEL_TIME = 878, FUEL_USAGE = 874,
    FUEL_AMOUNT = 876, WARP_NUMBER = 857, USE_STARGATE = 899, CAPTION_LENGTH = 11, FUEL_USAGE_LENGTH = 14, DS_EMPTY_TEXT = 2374, MARGIN = 4,
    LINES_COMPACT = 3, LINES = 4, WARPS = 11, RED = 255, BLACK = 0, FUEL_MARGIN = 20
  };
  FRAME_ENTER_REGS(FRAME, 2);
  struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  if ((tile->flags & TILE_HIDE) != 0) {
    remove_spot(SPOT_WARP);
    remove_spot(SPOT_WAYPOINT_MARKER);
    hide_waypoint_controls();
    tile->flags &= (uint16_t)~TILE_HIDE;
  }
  const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
  uint16_t title = game_text(TITLE);
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(PLACE_AT), title) == 0) {
    hide_waypoint_controls();
    FRAME_LEAVE();
    return;
  }
  int16_t left = (int16_t)(place->left + MARGIN), right = (int16_t)(place->right - MARGIN);
  int16_t y = (int16_t)(place->top + (is_compact() ? 2 : 4));
  remove_spot(SPOT_WAYPOINT_MARKER);
  RectUA *client = &BP_LOCAL(RectUA, CLIENT_AT);
  GetClientRect(g_waypoint_list, bp_far(CLIENT_AT));
  g_waypoint_list_height = (uint16_t)((is_compact() ? LINES_COMPACT : LINES) * (g_text_line_height + 2));
  int16_t width = (int16_t)(right - left);
  int16_t short_by = (int16_t)(g_waypoint_list_height - client->bottom + client->top);
  uint16_t flags = size_flags(&g_waypoint_list_width, (uint16_t)width, short_by >= 0 && (int16_t)g_text_line_height > short_by);
  SetWindowPos(g_waypoint_list, 0, left, y, width, (int16_t)g_waypoint_list_height, flags);
  ShowWindow(g_waypoint_list, SW_SHOW);
  GetClientRect(g_waypoint_list, bp_far(CLIENT_AT));
  g_waypoint_list_height = (uint16_t)(client->bottom - client->top);
  y = (int16_t)(y + g_waypoint_list_height + (is_compact() ? 2 : 4));
  use_bold(dc);
  if (!values_only(tile)) {
    client->top = y;
    client->bottom = (int16_t)(y + g_text_line_height);
    client->left = left;
    client->right = right;
    FillRect(dc, bp_far(CLIENT_AT), g_brush_btnface);
  }

  /* the captions on the left are as wide as the longer of the first two */
  uint32_t size = GetTextExtent(dc, ds_far(DS_TEXT_BUFFER), (int16_t)load_value(COMING_FROM));
  uint32_t other = GetTextExtent(dc, ds_far(DS_TEXT_BUFFER), (int16_t)load_value(NEXT_WAYPOINT));
  if ((int32_t)other > (int32_t)size) size = other;
  int16_t captions = (int16_t)size, value_width = (int16_t)(right - captions - left);
  if (!values_only(tile)) {
    uint16_t length = load_value((int16_t)g_selected_waypoint_index_maybe > 0 ? COMING_FROM : NEXT_WAYPOINT);
    TextOut(dc, left, y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  }

  /* the waypoint before the selected one, or, for the first one, the one after it */
  use_plain(dc);
  struct Waypoint *from = &BP_LOCAL(struct Waypoint, FROM_AT);
  uint16_t target = DS_EMPTY_TEXT;
  int16_t shown = 0, index = (int16_t)g_selected_waypoint_index_maybe;
  if (index > 0) {
    *from = *current_waypoint((int16_t)(index - 1));
    target = target_text(from);
    shown = index;
  } else if ((int16_t)current_fleet()->waypoint_count > 1) {
    *from = *current_waypoint(1);
    target = target_text(from);
    *from = *current_waypoint(0);
    shown = 1;
  }
  CALL(draw_text_right, dc, right, y, target, 0, value_width);
  y = (int16_t)(y + g_text_line_height);
  if ((int16_t)current_fleet()->waypoint_count <= 1 || g_selected_waypoint_index_maybe == 0) remove_spot(SPOT_WARP);

  if ((int16_t)current_fleet()->waypoint_count <= 1) {
    SetRect(bp_far(PLACE_AT), (int16_t)(left - 1), y, (int16_t)(right - 1), (int16_t)(g_text_line_height * LINES + y));
    FillRect(dc, bp_far(PLACE_AT), g_brush_btnface);
    y = (int16_t)(y + g_text_line_height * LINES - (is_compact() ? 2 : 0));
  } else {
    if (!values_only(tile)) {
      use_bold(dc);
      text_at(dc, left, y, DISTANCE, DISTANCE_LENGTH);
    }
    use_plain(dc);
    const struct Waypoint *to = current_waypoint(shown);
    uint32_t to_position = waypoint_position(to);
    uint16_t distance = CALL16(distance_text, ARG32(waypoint_position(from)), ARG32(to_position));
    CALL(draw_text_right, dc, right, y, distance, 0, value_width);
    y = (int16_t)(y + g_text_line_height - (is_compact() ? 1 : 0));
    use_bold(dc);
    if (!values_only(tile)) text_at(dc, left, y, WARP_FACTOR, CAPTION_LENGTH);
    int16_t warp = (int16_t)((to->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT);
    if (g_selected_waypoint_index_maybe != 0) {
      RectUA *gauge = &BP_LOCAL(RectUA, GAUGE_AT);
      SetRect(bp_far(GAUGE_AT), (int16_t)(captions + left), y, (int16_t)(right - 1), (int16_t)(y + g_text_line_height));
      *pane_spot(SPOT_WARP) = *gauge;
      CALL(draw_cargo_gauge, dc, bp_near(GAUGE_AT), 0, 0, GAUGE_WARP);
    } else {
      use_plain(dc);
      uint16_t length = warp < WARPS ? print_value(WARP_NUMBER, (uint16_t)warp) : load_value(USE_STARGATE);
      CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, value_width);
    }
    y = (int16_t)(y + g_text_line_height);
    if (!values_only(tile)) {
      use_bold(dc);
      text_at(dc, left, y, TRAVEL_TIME, CAPTION_LENGTH);
    }
    use_plain(dc);
    uint16_t length = CALL16(route_time_text, dc, ARG32(ds_far(thing)), DS_TEXT_BUFFER, shown, 0);
    CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, value_width);
    SetTextColor(dc, BLACK);
    y = (int16_t)(y + g_text_line_height - (is_compact() ? 1 : 0));
    if (!values_only(tile)) {
      use_bold(dc);
      text_at(dc, left, y, FUEL_USAGE, FUEL_USAGE_LENGTH);
    }
    use_plain(dc);
    int32_t fuel = (int32_t)CALL(route_fuel_use, ARG32(ds_far(DS_CURRENT_FLEET)), shown, 0);
    length = print_long_value(FUEL_AMOUNT, (uint32_t)fuel);
    if (fuel > (int32_t)current_fleet()->fuel) SetTextColor(dc, RED);
    CALL(draw_text_right, dc, right, y, target, length, (uint16_t)(value_width - FUEL_MARGIN));
    if (fuel > (int32_t)current_fleet()->fuel) SetTextColor(dc, BLACK);
    y = (int16_t)(y + g_text_line_height);
  }

  SendMessage(g_repeat_orders_box, BM_SETCHECK, (current_fleet()->flags & FLEET_FLAG_REPEAT_ORDERS) >> REPEAT_SHIFT, 0);
  SetWindowPos(g_repeat_orders_box, 0, left, y, 0, 0, SWP_MOVE_AND_SIZE | SWP_NOSIZE);
  ShowWindow(g_repeat_orders_box, SW_SHOW);
  int16_t box = (int16_t)(g_text_line_height | 1);
  SetRect(ds_far(spot_at(SPOT_WAYPOINT_MARKER)), (int16_t)(right - box), y, right, (int16_t)(y + box));
  CALL(draw_diamond_marker, dc, spot_at(SPOT_WAYPOINT_MARKER), g_brush_blue);
  FRAME_LEAVE();
}

/* ---- The waypoint task tile -------------------------------------------------------------------------------------------------------------- */

/* The frame of draw_waypoint_task_tile and the places in it. */
enum { TASK_FRAME = 62, TASK_PLACE_AT = -42, DIAMOND_AT = -8, PATROL_AT = -34, MINERALS_AT = -58, CURSOR_AT = -20 };
/* Where the next control of the tile goes. */
struct TaskArea {
  int16_t x, right, y, bottom, width;
  int16_t label;    /* the width of the caption left of the second list */
  int16_t note_top; /* where the text under the lists starts */
};
enum { NOTE_DARK_RED = 127 };

static void hide_task_controls(void) {
  for (uint16_t n = 0; n < COMBOS; n++) ShowWindow(g_order_combos[n], SW_HIDE);
  ShowWindow(g_hwnd_text_control_a_maybe, SW_HIDE);
}

/* The rectangle from x to the right edge of the tile between top and bottom, two pixels wider than the controls. */
static void set_below(const struct TaskArea *area, int16_t top) {
  SetRect(bp_far(TASK_PLACE_AT), (int16_t)(area->x - 1), top, (int16_t)(area->right + 1), (int16_t)(area->bottom + 2));
}
static void clear_below(uint16_t dc, const struct TaskArea *area, int16_t top) {
  set_below(area, top);
  FillRect(dc, bp_far(TASK_PLACE_AT), g_brush_btnface);
}

/* The list under the task: what a transport carries, the ships to intercept, the player who gets the fleet, the years to lay mines. */
static void show_option_combo(uint16_t dc, uint16_t task, struct TaskArea *area) {
  enum { WARP_FACTOR = 877, INTERCEPT = 1259, DS_TO_TEXT = 2375, TO_LENGTH = 4, TRANSPORT_ITEMS = 6, DIAMOND_GAP = 8, FUDGE = 5 };
  uint16_t height = g_combo_height;
  int16_t width = area->width;
  if (task == WAYPOINT_TASK_TRANSPORT) {
    width = (int16_t)(area->width - height + 2);
  } else if (task == WAYPOINT_TASK_PATROL) {
    use_bold(dc);
    uint16_t measured = game_text(WARP_FACTOR);
    area->label = (int16_t)(GetTextExtent(dc, ds_far(measured), (int16_t)strlen(LINN(measured))) + 2);
    uint16_t text = game_text(INTERCEPT), length = (uint16_t)strlen(LINN(text));
    SetRect(bp_far(TASK_PLACE_AT), area->x, (int16_t)(area->y + 4), (int16_t)(area->label + area->x), area->bottom);
    int16_t end = (int16_t)(area->label + area->x);
    FillRect(dc, bp_far(TASK_PLACE_AT), g_brush_btnface);
    DrawText(dc, ds_far(text), (int16_t)length, bp_far(TASK_PLACE_AT), DT_NOPREFIX);
    width = (int16_t)(area->width - area->label - 2);
    area->x = (int16_t)(end + 2);
  } else if (task == WAYPOINT_TASK_TRANSFER) {
    use_bold(dc);
    int16_t to_width = (int16_t)(GetTextExtent(dc, ds_far(DS_TO_TEXT), TO_LENGTH) + 2);
    int16_t end = (int16_t)(to_width + area->x);
    SetRect(bp_far(TASK_PLACE_AT), area->x, (int16_t)(area->y + 4), end, area->bottom);
    FillRect(dc, bp_far(TASK_PLACE_AT), g_brush_btnface);
    DrawText(dc, ds_far(DS_TO_TEXT), TO_LENGTH, bp_far(TASK_PLACE_AT), DT_NOPREFIX);
    width = (int16_t)(area->width - to_width - 2);
    area->x = (int16_t)(end + 2);
    area->label = to_width;
  }
  uint16_t flags = size_flags(&g_task_option_combo_width, (uint16_t)width, true);
  SetWindowPos(g_order_combos[OPTION_COMBO], 0, area->x, area->y, width, (int16_t)(TRANSPORT_ITEMS * g_combo_height), flags);
  ShowWindow(g_order_combos[OPTION_COMBO], SW_SHOW);

  if (task == WAYPOINT_TASK_TRANSPORT) {
    /* the mark right of the list opens the ready-made transport orders */
    int16_t box = (int16_t)(g_combo_height | 1);
    RectUA *mark = &BP_LOCAL(RectUA, DIAMOND_AT);
    SetRect(bp_far(DIAMOND_AT), (int16_t)(area->x + area->width - box + DIAMOND_GAP), (int16_t)(area->y + 3), (int16_t)(area->x + area->width),
            (int16_t)(box + area->y - FUDGE));
    *pane_spot(SPOT_TRANSPORT_MARKER) = *mark;
    CALL(draw_diamond_marker, dc, bp_near(DIAMOND_AT), g_brush_blue);
  } else if (task == WAYPOINT_TASK_PATROL) {
    area->y = (int16_t)(area->y + g_combo_height + 4);
    RectUA *gauge = &BP_LOCAL(RectUA, PATROL_AT);
    SetRect(bp_far(PATROL_AT), (int16_t)(area->x - area->label - 2), area->y, (int16_t)(area->right - 1), (int16_t)(area->y + g_text_line_height));
    use_bold(dc);
    uint16_t text = game_text(WARP_FACTOR);
    DrawText(dc, ds_far(text), (int16_t)strlen(LINN(text)), bp_far(PATROL_AT), DT_NOPREFIX);
    gauge->left = (int16_t)(gauge->left + area->label + 2);
    *pane_spot(SPOT_PATROL_WARP) = *gauge;
    CALL(draw_cargo_gauge, dc, bp_near(PATROL_AT), 0, 0, GAUGE_PATROL);
  }
}

/* The controls of a transport order: the list of orders and, when the order takes an amount, the edit box and its unit. */
static void show_transport_controls(uint16_t dc, const struct TaskArea *area) {
  enum { UNIT_LENGTH = 2, AMOUNT_SAMPLE = 872, SAMPLE_LENGTH = 9, ORDER_LINES = 9, GAP = 8, PERCENT_UNIT = 5 };
  int16_t unit_width = 0;
  for (uint16_t n = 0; n <= CARGO_FUEL; n++)
    if ((int16_t)GetTextExtent(dc, ds_far(g_cargo_unit_names[n]), UNIT_LENGTH) > unit_width)
      unit_width = (int16_t)GetTextExtent(dc, ds_far(g_cargo_unit_names[n]), UNIT_LENGTH);
  uint16_t mode = (uint16_t)SendMessage(g_order_combos[OPTION_COMBO], CB_GETCURSEL, 0, 0);
  uint16_t cargo = mode == 0 ? CARGO_FUEL : (uint16_t)(mode - 1);
  use_bold(dc);
  uint16_t sample = game_text(AMOUNT_SAMPLE);
  int16_t column = (int16_t)GetTextExtent(dc, ds_far(sample), SAMPLE_LENGTH);
  int16_t width = (int16_t)(area->width - (column + GAP));
  uint16_t flags = size_flags(&g_cargo_order_combo_width, (uint16_t)width, true);
  SetWindowPos(g_order_combos[CARGO_COMBO], 0, area->x, area->y, width, (int16_t)(ORDER_LINES * g_combo_height), flags);
  ShowWindow(g_order_combos[CARGO_COMBO], SW_SHOW);
  bool amount = true;
  uint32_t action = SendMessage(g_order_combos[CARGO_COMBO], CB_GETCURSEL, 0, 0);
  if (action <= ORDER_UNLOAD_ALL || action == ORDER_LOAD_DUNNAGE) amount = false;
  else if (action == ORDER_FILL_TO_PERCENT || action == ORDER_WAIT_FOR_PERCENT) cargo = PERCENT_UNIT;
  uint16_t unit = NEAR_AT(uint16_ua, (uint16_t)(DS_CARGO_UNIT_NAMES + 2 * cargo)); /* the index wraps in the segment */
  int16_t edit_width = (int16_t)(column - unit_width);
  flags = size_flags(&g_amount_edit_width, (uint16_t)edit_width, true);
  SetWindowPos(g_hwnd_text_control_a_maybe, 0, (int16_t)(area->right - column - 4), area->y, edit_width, (int16_t)g_combo_height, flags);
  EnableWindow(g_hwnd_text_control_a_maybe, amount);
  ShowWindow(g_hwnd_text_control_a_maybe, SW_SHOW);
  SetRect(bp_far(TASK_PLACE_AT), (int16_t)(area->right - unit_width - 1), (int16_t)(area->y + 2), (int16_t)(area->right - 1), area->bottom);
  FillRect(dc, bp_far(TASK_PLACE_AT), g_brush_btnface);
  if (amount) DrawText(dc, ds_far(unit), UNIT_LENGTH, bp_far(TASK_PLACE_AT), DT_NOPREFIX);
}

/* Draw the text in the rectangle of the note and put the text colour back. */
static void draw_note_text(uint16_t dc, uint16_t text) {
  DrawText(dc, ds_far(text), (int16_t)strlen(LINN(text)), bp_far(TASK_PLACE_AT), DT_WORDBREAK | DT_NOPREFIX);
  SetTextColor(dc, button_text_color());
}
static void set_note_rect(const struct TaskArea *area) {
  SetRect(bp_far(TASK_PLACE_AT), area->x, area->note_top, area->right, (int16_t)(area->bottom + 2));
}
/* A note under the lists in the small font. */
static void draw_note(uint16_t dc, const struct TaskArea *area, uint16_t text, uint32_t color) {
  SetTextColor(dc, color);
  set_note_rect(area);
  SelectObject(dc, g_font_arial_7pt);
  draw_note_text(dc, text);
}

/* Whether the fleet has a design with a colonization module or an orbital construction module. */
static bool has_colonization_module(void) {
  enum { SLOT_MECHANICAL = 4096, COLONIZATION_MODULE = 0, ORBITAL_CONSTRUCTION = 1 };
  const struct Fleet *fleet = current_fleet();
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + fleet->owner * sizeof(FARPTR)));
  for (uint16_t n = 0; n < DESIGNS; n++) {
    if ((int16_t)fleet->ship_count[n] <= 0) continue;
    const struct ShipDesign *design = LIN(MK_FP(FP_SEG(designs), (uint16_t)(FP_OFF(designs) + n * sizeof(struct ShipDesign))));
    if (design->slot_count == 0) continue;
    int16_t i = 0;
    do {
      const struct DesignSlot *slot = &design->slots[i];
      if (slot->category == SLOT_MECHANICAL && (slot->item == COLONIZATION_MODULE || slot->item == ORBITAL_CONSTRUCTION)) return true;
      i++;
    } while (design->slot_count > i);
  }
  return false;
}

/* What a remote mining task will bring home every year, or why it brings nothing. */
static void draw_mining(uint16_t dc, struct TaskArea *area, uint32_t planet) {
  enum {
    NO_MINING_MODULES = 222, NOT_MINEABLE = 225, NO_PLANET_DATA = 239, RATE_TITLE = 871, RATE_TITLE_LENGTH = 21, SMALL_FROM = 14, KNOWN = 1,
    DS_KT_TEXT = 2380, KT_LENGTH = 4
  };
  int32_t rate = (int32_t)CALL(fleet_mining_rate, ARG32(ds_far(DS_CURRENT_FLEET)));
  const struct Planet *target = planet != 0 ? LIN(planet) : 0;
  uint16_t message = 0;
  if (rate <= 0) {
    message = NO_MINING_MODULES;
  } else if (planet == 0 || (target->owner != NOBODY && !(target->owner == current_fleet()->owner && is_alternate_reality(g_current_player)))) {
    message = NOT_MINEABLE;
  }
  uint16_t line = 0;
  if (message != 0) {
    SelectObject(dc, (int16_t)g_text_line_height > SMALL_FROM ? g_font_arial_6pt : g_font_arial_7pt);
  } else if ((int16_t)g_text_line_height > SMALL_FROM) {
    SelectObject(dc, g_font_arial_7pt);
    line = g_cell_height_7pt;
  } else {
    use_plain(dc);
    line = g_text_line_height;
  }
  if (message == 0 && target->info_level <= KNOWN) message = NO_PLANET_DATA;
  if (message != 0) {
    SetTextColor(dc, message == NOT_MINEABLE ? button_text_color() : NOTE_DARK_RED);
    uint16_t text = game_text(message);
    set_note_rect(area);
    draw_note_text(dc, text);
    return;
  }

  CALL(planet_mineral_output, ARG32(planet), bp_near(MINERALS_AT), ARG32((uint32_t)rate), 0);
  text_at(dc, area->x, area->note_top, RATE_TITLE, RATE_TITLE_LENGTH);
  area->note_top = (int16_t)(area->note_top + line);
  BP_LOCAL(uint16_ua, CURSOR_AT) = (uint16_t)area->x;
  for (uint16_t n = 0; n < MINERAL_COUNT; n++) {
    SetTextColor(dc, g_cargo_colors[n]);
    uint16_t length = (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), g_fmt_long, BP_LOCAL(uint32_ua, MINERALS_AT + 4 * (int16_t)n));
    CALL(draw_text_and_advance, dc, bp_near(CURSOR_AT), area->note_top, DS_TEXT_BUFFER, length, 1);
    SetTextColor(dc, button_text_color());
    CALL(draw_text_and_advance, dc, bp_near(CURSOR_AT), area->note_top, DS_KT_TEXT, KT_LENGTH, 1);
  }
  SetTextColor(dc, button_text_color());
}

/* The note that says what a task other than transport will do, or why it will not. */
static void draw_task_note(uint16_t dc, uint16_t task, struct TaskArea *area) {
  enum {
    SCRAP_NOTE = 37, MERGE_NEEDS_FLEET = 1218, NO_MINE_PODS = 226, MINES_PER_YEAR = 229, REMEMBER_COLONISTS = 218, DISMANTLE_NOTE = 36,
    CANNOT_COLONIZE = 35, ANY = -1
  };
  switch (task) {
    case WAYPOINT_TASK_SCRAP: {
      draw_note(dc, area, game_text(SCRAP_NOTE), NOTE_DARK_RED);
      break;
    }
    case WAYPOINT_TASK_MERGE: {
      if (waypoint_target_kind(current_waypoint((int16_t)g_selected_waypoint_index_maybe)) == (WAYPOINT_TARGET_FLEET >> 8)) break;
      draw_note(dc, area, game_text(MERGE_NEEDS_FLEET), NOTE_DARK_RED);
      break;
    }
    case WAYPOINT_TASK_LAY_MINES: {
      area->note_top = area->y;
      int32_t rate = (int32_t)CALL(fleet_mine_laying_rate, ARG32(ds_far(DS_CURRENT_FLEET)), (uint16_t)ANY, (uint16_t)ANY);
      uint16_t text = DS_TEXT_BUFFER;
      if (rate > 0) print_long_value(MINES_PER_YEAR, (uint32_t)rate);
      else text = game_text(NO_MINE_PODS);
      draw_note(dc, area, text, NOTE_DARK_RED);
      break;
    }
    case WAYPOINT_TASK_COLONIZE: {
      uint16_t message = CANNOT_COLONIZE;
      if (has_colonization_module()) message = current_fleet()->cargo[CARGO_COLONISTS] == 0 ? REMEMBER_COLONISTS : DISMANTLE_NOTE;
      uint16_t text = game_text(message);
      draw_note(dc, area, text, message == DISMANTLE_NOTE ? button_text_color() : NOTE_DARK_RED);
      break;
    }
    default: break;
  }
}

/* draw_waypoint_task_tile: the list with the task of the selected waypoint and the controls and notes that go with that task.
 * Tag: 10:0x06bc FUN_1048_06bc, FAR CDECL (dc, tile: near pointer, thing: not used); no result. The patrol task measures "Warp Factor" to
 * place the word "Intercept". */
DECOMP(10, 0x06bc, draw_waypoint_task_tile, FAR_CDECL)
void draw_waypoint_task_tile(uint16_t dc, uint16_t tile_at, uint16_t thing)
{
  enum { TITLE = 873, MARGIN = 4, TASK_LINES = 10 };
  (void)thing;
  FRAME_ENTER_REGS(TASK_FRAME, 2);
  struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  if ((tile->flags & TILE_HIDE) != 0) {
    hide_task_controls();
    tile->flags &= (uint16_t)~TILE_HIDE;
    remove_spot(SPOT_TRANSPORT_MARKER);
    remove_spot(SPOT_PATROL_WARP);
  }
  uint16_t title = game_text(TITLE);
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(TASK_PLACE_AT), title) == 0) {
    hide_task_controls();
    FRAME_LEAVE();
    return;
  }
  const RectUA *place = &BP_LOCAL(RectUA, TASK_PLACE_AT);
  struct TaskArea area = {0};
  area.x = (int16_t)(place->left + MARGIN);
  area.right = (int16_t)(place->right - MARGIN);
  area.y = (int16_t)(place->top + (is_compact() ? 2 : 4));
  area.bottom = (int16_t)(place->bottom - MARGIN);
  area.width = (int16_t)(area.right - area.x);
  remove_spot(SPOT_TRANSPORT_MARKER);
  uint16_t flags = size_flags(&g_task_combo_width, (uint16_t)area.width, true);
  SetWindowPos(g_order_combos[TASK_COMBO], 0, area.x, area.y, area.width, (int16_t)(TASK_LINES * g_text_line_height + g_combo_height), flags);
  ShowWindow(g_order_combos[TASK_COMBO], SW_SHOW);
  area.y = (int16_t)(area.y + g_combo_height + 3);
  area.note_top = area.y;
  uint16_t task = (uint16_t)SendMessage(g_order_combos[TASK_COMBO], CB_GETCURSEL, 0, 0);
  if (IsWindowVisible(g_order_combos[OPTION_COMBO]) == 0) clear_below(dc, &area, area.y);
  else if (IsWindowVisible(g_order_combos[CARGO_COMBO]) == 0) clear_below(dc, &area, (int16_t)(area.y + g_combo_height + 3));

  if (task == WAYPOINT_TASK_TRANSPORT || task == WAYPOINT_TASK_LAY_MINES || task == WAYPOINT_TASK_PATROL || task == WAYPOINT_TASK_TRANSFER) {
    show_option_combo(dc, task, &area);
  } else if (IsWindowVisible(g_order_combos[OPTION_COMBO]) != 0) {
    ShowWindow(g_order_combos[OPTION_COMBO], SW_HIDE);
    clear_below(dc, &area, area.y);
  }
  area.y = (int16_t)(area.y + g_combo_height + 3);
  const struct Waypoint *waypoint = current_waypoint((int16_t)g_selected_waypoint_index_maybe);
  uint32_t planet = 0;
  if (waypoint_target_kind(waypoint) == (WAYPOINT_TARGET_PLANET >> 8)) planet = CALL(planet_by_id, waypoint->target_id);

  if (task == WAYPOINT_TASK_TRANSPORT) {
    show_transport_controls(dc, &area);
  } else {
    ShowWindow(g_order_combos[CARGO_COMBO], SW_HIDE);
    ShowWindow(g_hwnd_text_control_a_maybe, SW_HIDE);
  }
  if (task == WAYPOINT_TASK_REMOTE_MINING) draw_mining(dc, &area, planet);
  else draw_task_note(dc, task, &area);
  FRAME_LEAVE();
}

/* ---- The location tile ------------------------------------------------------------------------------------------------------------------- */

/* draw_fleet_location_tile: the planet the fleet orbits, or deep space, with the buttons Goto and Transfer or Jettison.
 * Tag: 10:0x1106 FUN_1048_1106, FAR CDECL (dc, tile, fleet: near pointers); no result. Jettison is offered only where no packet lies yet. */
DECOMP(10, 0x1106, draw_fleet_location_tile, FAR_CDECL)
void draw_fleet_location_tile(uint16_t dc, uint16_t tile_at, uint16_t thing)
{
  enum { FRAME = 26, PLACE_AT = -24, DEEP_SPACE = 870, JETTISON = 868, TRANSFER = 869, PLANET_NAME = 32768, MARGIN = 4, BUTTON_SPACE = 20 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  const struct Fleet *fleet = &NEAR_AT(struct Fleet, thing);
  uint16_t title = fleet->planet_id != NOBODY ? CALL16(table_string_text, fleet->planet_id | PLANET_NAME) : game_text(DEEP_SPACE);
  if ((tile->flags & TILE_HIDE) != 0) {
    show_button(PANE_GOTO, SW_HIDE);
    show_button(PANE_JETTISON, SW_HIDE);
    tile->flags &= (uint16_t)~TILE_HIDE;
  }
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(PLACE_AT), title) == 0) {
    show_button(PANE_GOTO, SW_HIDE);
    show_button(PANE_JETTISON, SW_HIDE);
    FRAME_LEAVE();
    return;
  }
  const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
  int16_t x = (int16_t)(place->left + MARGIN), y = (int16_t)(place->top + (is_compact() ? 1 : 4));
  int16_t width = idiv16((int16_t)(place->right - x - BUTTON_SPACE), 3);
  int16_t height = (int16_t)((int16_t)(3 * g_text_line_height) >> 1);
  EnableWindow(g_pane_buttons[PANE_GOTO], fleet->planet_id != NOBODY && g_cursor_owner_maybe == g_current_player);
  uint16_t text = game_text(fleet->planet_id != NOBODY ? TRANSFER : JETTISON);
  SetWindowText(g_pane_buttons[PANE_JETTISON], ds_far(text));
  if (fleet->planet_id == NOBODY) {
    uint32_t objects = MK_FP(g_map_objects_segment_maybe, g_map_objects);
    uint16_t at = FP_OFF(objects), end = (uint16_t)(at + g_map_object_count * sizeof(struct MapObject));
    if (end > at) {
      for (; at < end; at = (uint16_t)(at + sizeof(struct MapObject))) {
        const struct MapObject *object = FAR_REC(struct MapObject, FP_SEG(objects), at);
        if (map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_PACKET && object->xy == fleet->xy) break;
      }
    }
    EnableWindow(g_pane_buttons[PANE_JETTISON], at == end);
  } else {
    EnableWindow(g_pane_buttons[PANE_JETTISON], 1);
  }
  if (!values_only(tile)) {
    int16_t step = (int16_t)(2 * (width + 8));
    for (uint16_t n = PANE_GOTO; n <= PANE_JETTISON; n += PANE_JETTISON - PANE_GOTO) {
      SetWindowPos(g_pane_buttons[n], 0, x, y, width, height, SWP_MOVE_AND_SIZE);
      show_button(n, SW_SHOW);
      x = (int16_t)(x + step);
    }
  }
  FRAME_LEAVE();
}

/* ---- The fuel and cargo tile ------------------------------------------------------------------------------------------------------------- */

/* draw_fleet_cargo_tile: the gauges of the fleet's fuel and cargo and the amount of every kind of cargo.
 * Tag: 10:0x12d0 FUN_1048_12d0, FAR CDECL (dc, tile, fleet: near pointers); no result. It does not clear the tile's hide flag. */
DECOMP(10, 0x12d0, draw_fleet_cargo_tile, FAR_CDECL)
void draw_fleet_cargo_tile(uint16_t dc, uint16_t tile_at, uint16_t thing)
{
  enum { FRAME = 32, PLACE_AT = -32, GAUGE_AT = -24 };
  enum { TITLE = 867, CARGO = 728, CARGO_LENGTH = 6, FUEL = 729, FUEL_LENGTH = 5, KILOTONS = 875, COLONISTS = 429, COLONISTS_LENGTH = 9, MARGIN = 4, WHITE = 16777215 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  if ((tile->flags & TILE_HIDE) != 0) {
    remove_spot(SPOT_FUEL);
    remove_spot(SPOT_CARGO);
  }
  uint16_t title = game_text(TITLE);
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(PLACE_AT), title) != 0) {
    const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
    RectUA *gauge = &BP_LOCAL(RectUA, GAUGE_AT);
    int16_t x = (int16_t)(place->left + MARGIN), right = (int16_t)(place->right - MARGIN), y = (int16_t)(place->top + 1);
    int16_t width = (int16_t)g_text_width_8_chars;
    use_bold(dc);
    uint16_t caption = game_text(CARGO);
    int16_t captions = (int16_t)GetTextExtent(dc, ds_far(caption), CARGO_LENGTH);
    if (!values_only(tile)) text_at(dc, x, y, FUEL, FUEL_LENGTH);
    SetRect(bp_far(GAUGE_AT), (int16_t)(captions + x), y, right, (int16_t)(y + g_text_line_height));
    *pane_spot(SPOT_FUEL) = *gauge;
    CALL(draw_cargo_gauge, dc, bp_near(GAUGE_AT), ARG32(ds_far(thing)), GAUGE_FUEL);
    y = (int16_t)(y + (is_compact() ? 2 : 4) + g_text_line_height);
    if (!values_only(tile)) text_at(dc, x, y, CARGO, CARGO_LENGTH);
    SetRect(bp_far(GAUGE_AT), (int16_t)(captions + x), y, right, (int16_t)(y + g_text_line_height));
    *pane_spot(SPOT_CARGO) = *gauge;
    CALL(draw_cargo_gauge, dc, bp_near(GAUGE_AT), ARG32(ds_far(thing)), GAUGE_CARGO);
    y = (int16_t)(y + g_text_line_height + 4);
    if (!is_compact()) {
      const struct Fleet *fleet = &NEAR_AT(struct Fleet, thing);
      for (uint16_t n = 0; n < MINERAL_COUNT; n++) {
        if (!values_only(tile)) {
          use_bold(dc);
          SetTextColor(dc, g_cargo_colors[n]);
          TextOut(dc, x, y, ds_far(g_cargo_names[n]), (int16_t)lstrlen(ds_far(g_cargo_names[n])));
        }
        use_plain(dc);
        SetTextColor(dc, button_text_color());
        uint16_t length = print_long_value(KILOTONS, fleet->cargo[n]);
        CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
        y = (int16_t)(y + g_text_line_height);
      }
      if (!values_only(tile)) {
        use_bold(dc);
        SetTextColor(dc, WHITE);
        text_at(dc, x, y, COLONISTS, COLONISTS_LENGTH);
        use_plain(dc);
        SetTextColor(dc, button_text_color());
      }
      uint16_t length = print_long_value(KILOTONS, fleet->cargo[CARGO_COLONISTS]);
      CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
    }
  }
  FRAME_LEAVE();
}

/* ---- The composition tile ---------------------------------------------------------------------------------------------------------------- */

/* can_split_fleet: whether the fleet of total_ships ships may be split, which needs a free fleet number and two ships.
 * Tag: 10:0x19d8 FUN_1048_19d8, FAR CDECL (total_ships: a dword); AX = 0 or 1. */
DECOMP(10, 0x19d8, can_split_fleet, FAR_CDECL)
uint16_t can_split_fleet(int32_t total_ships)
{
  enum { MOST_FLEETS = 512 };
  return (player_row(g_current_player)->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK) != MOST_FLEETS && total_ships > 1;
}

/* can_split_all: whether every ship of the fleet may become a fleet of its own, within the limit of 512 fleets.
 * Tag: 10:0x19fe FUN_1048_19fe, FAR CDECL (total_ships: a dword); AX = 0 or 1. */
DECOMP(10, 0x19fe, can_split_all, FAR_CDECL)
uint16_t can_split_all(int32_t total_ships)
{
  enum { MOST_FLEETS = 512 };
  int32_t after = add32((int32_t)(player_row(g_current_player)->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK), sub32(total_ships, 1));
  return after <= MOST_FLEETS && total_ships > 1;
}

/* can_merge_fleets: whether there is another fleet of the owner at the place of the current one and all their ships fit into one fleet.
 * Tag: 10:0x1a38 FUN_1048_1a38, FAR CDECL (fleet: near pointer, the current fleet); AX = 0 or 1. The place is that of the current fleet. */
DECOMP(10, 0x1a38, can_merge_fleets, FAR_CDECL)
uint16_t can_merge_fleets(uint16_t fleet_near)
{
  enum { MOST_SHIPS = 32767 };
  const struct Fleet *fleet = &NEAR_AT(struct Fleet, fleet_near);
  uint32_t ships = 0;
  int16_t fleets = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint32_t table = g_fleet_table;
    for (int16_t i = 0; i < (int16_t)g_fleet_count; i++) {
      uint32_t at = fleet_entry(table, (uint16_t)i);
      if (at == 0) break;
      const struct Fleet *other = fleet_at(at);
      if (other->owner != fleet->owner || other->xy != current_fleet()->xy) continue;
      fleets++;
      for (uint16_t n = 0; n < DESIGNS; n++) ships = (uint32_t)add32((int32_t)ships, (int16_t)other->ship_count[n]);
    }
  }
  if (fleets == 1) return 0;
  uint16_t count = player_row(fleet->owner)->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK;
  return (int32_t)ships <= (int32_t)(uint16_t)(MOST_SHIPS - count);
}

/* Hide the list, the three buttons and the battle plan of the composition tile. */
static void hide_composition_controls(void) {
  ShowWindow(g_fleet_composition_list, SW_HIDE);
  for (uint16_t n = PANE_SPLIT; n <= PANE_MERGE_FLEETS; n++) show_button(n, SW_HIDE);
  ShowWindow(g_battle_plan_combo, SW_HIDE);
}

/* draw_fleet_composition_tile: the ships of the fleet with its battle plan, estimated range and cloaking, and the buttons Split, Split All
 * and Merge.
 * Tag: 10:0x1590 FUN_1048_1590, FAR CDECL (dc, tile, fleet: near pointers); no result. A range of 1000000000 or more reads Infinite. */
DECOMP(10, 0x1590, draw_fleet_composition_tile, FAR_CDECL)
void draw_fleet_composition_tile(uint16_t dc, uint16_t tile_at, uint16_t thing)
{
  enum { FRAME = 36, PLACE_AT = -24, CLIENT_AT = -32 };
  enum {
    TITLE = 865, BATTLE_PLAN = 1258, EST_RANGE = 862, EST_RANGE_LENGTH = 10, RANGE_SAMPLE = 866, SAMPLE_LENGTH = 9, INFINITE_RANGE = 861,
    RANGE_FORMAT = 863, CLOAKED = 860, CLOAKED_LENGTH = 15, MARGIN = 4, LIST_LINES_COMPACT = 3, LIST_LINES = 5, BATTLE_LINES = 5,
    BUTTONS_SPACE = 16, ENDLESS = 1000000000, NO_LEG = 0xffff
  };
  FRAME_ENTER_REGS(FRAME, 2);
  struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  if ((tile->flags & TILE_HIDE) != 0) {
    hide_composition_controls();
    tile->flags &= (uint16_t)~TILE_HIDE;
  }
  uint16_t title = game_text(TITLE);
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(PLACE_AT), title) == 0) {
    hide_composition_controls();
    FRAME_LEAVE();
    return;
  }
  const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT), *client = &BP_LOCAL(RectUA, CLIENT_AT);
  int16_t x = (int16_t)(place->left + MARGIN), right = (int16_t)(place->right - MARGIN), y = (int16_t)(place->top + 3);
  GetClientRect(g_fleet_composition_list, bp_far(CLIENT_AT));
  g_composition_list_height = (uint16_t)((is_compact() ? LIST_LINES_COMPACT : LIST_LINES) * (g_text_line_height + 2));
  int16_t short_by = (int16_t)(g_composition_list_height - client->bottom + client->top);
  int16_t width = (int16_t)(right - x);
  uint16_t flags = size_flags(&g_composition_list_width, (uint16_t)width, short_by >= 0 && short_by < (int16_t)g_text_line_height);
  SetWindowPos(g_fleet_composition_list, 0, x, y, width, (int16_t)g_composition_list_height, flags);
  ShowWindow(g_fleet_composition_list, SW_SHOW);
  GetClientRect(g_fleet_composition_list, bp_far(CLIENT_AT));
  g_composition_list_height = (uint16_t)(client->bottom - client->top);
  y = (int16_t)(y + g_composition_list_height + (is_compact() ? 2 : 4));

  use_bold(dc);
  uint16_t length = load_value(BATTLE_PLAN);
  int16_t label = (int16_t)GetTextExtent(dc, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  if (!values_only(tile)) TextOut(dc, x, (int16_t)(y + 4), ds_far(DS_TEXT_BUFFER), (int16_t)length);
  int16_t plan_width = (int16_t)(right - label - x);
  flags = size_flags(&g_battle_plan_combo_width, (uint16_t)plan_width, true);
  SetWindowPos(g_battle_plan_combo, 0, (int16_t)(label + x), y, (int16_t)g_battle_plan_combo_width, (int16_t)(BATTLE_LINES * g_combo_height), flags);
  ShowWindow(g_battle_plan_combo, SW_SHOW);
  y = (int16_t)(y + g_combo_height + 3);

  uint16_t measured = game_text(EST_RANGE);
  GetTextExtent(dc, ds_far(measured), EST_RANGE_LENGTH);
  if (!values_only(tile)) text_at(dc, x, y, EST_RANGE, EST_RANGE_LENGTH);
  use_plain(dc);
  uint16_t sample = game_text(RANGE_SAMPLE);
  int16_t value_width = (int16_t)GetTextExtent(dc, ds_far(sample), SAMPLE_LENGTH);
  uint16_t warp = CALL16(fleet_best_warp, 0, 0, 0);
  int32_t range = (int32_t)CALL(fleet_range, ARG32(ds_far(DS_CURRENT_FLEET)), 0, warp, NO_LEG, NO_LEG, 1);
  length = range >= ENDLESS ? load_value(INFINITE_RANGE) : print_long_value(RANGE_FORMAT, (uint32_t)range);
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, value_width);
  if (!is_compact()) {
    y = (int16_t)(y + g_text_line_height);
    if (!values_only(tile)) {
      use_bold(dc);
      text_at(dc, x, y, CLOAKED, CLOAKED_LENGTH);
    }
    use_plain(dc);
    uint16_t percent = CALL16(fleet_cloak_percent, ARG32(ds_far(DS_CURRENT_FLEET)));
    length = percent == 0 ? load_value(NONE_TEXT) : (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_percent, percent);
    CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, value_width);
  }
  y = (int16_t)(y + g_text_line_height - (is_compact() ? 1 : 0) + 2);

  int16_t button_x = x, button_width = idiv16((int16_t)(width - BUTTONS_SPACE), 3);
  for (uint16_t n = PANE_SPLIT; n <= PANE_MERGE_FLEETS; n++) {
    int16_t line = (int16_t)g_text_line_height;
    SetWindowPos(g_pane_buttons[n], 0, button_x, y, button_width, (int16_t)((line >> 1) + line), SWP_MOVE_AND_SIZE);
    show_button(n, SW_SHOW);
    button_x = (int16_t)(button_x + button_width + 8);
  }
  int32_t ships = 0;
  for (uint16_t n = 0; n < DESIGNS; n++) ships = add32(ships, (int16_t)current_fleet()->ship_count[n]);
  EnableWindow(g_pane_buttons[PANE_SPLIT], can_split_fleet(ships));
  EnableWindow(g_pane_buttons[PANE_SPLIT_ALL], can_split_all(ships));
  EnableWindow(g_pane_buttons[PANE_MERGE_FLEETS], can_merge_fleets(thing));
  FRAME_LEAVE();
}

/* ---- What the controls of the pane do ---------------------------------------------------------------------------------------------------- */

/* The frame of fleet_pane_command and the places in it. */
enum { COMMAND_FRAME = 1216, TYPED_AT = -16, NAME_AT = -50, FOUND_AT = -178, MERGE_AT = -1202 };
/* The kind of the other side of a cargo transfer that goes into space. */
enum { KIND_SPACE = 4, SHIP_LIST_MARGIN = 10 };

/* The id of the other thing picked in the list of the fleets here: fills FOUND_AT and returns false when nothing is picked. */
static bool picked_thing_here(void) {
  uint32_t line = SendMessage(g_fleets_combo, CB_GETCURSEL, 0, 0);
  if (line == UINT32_MAX) return false;
  return CALL16(nth_object_at_goto_place_maybe, g_cursor_planet_maybe, (uint16_t)line, bp_near(FOUND_AT), g_current_fleet_id) != 0;
}

/* Reload the current fleet and redraw what a change of its ships touches. */
static void after_ships_change(void) {
  CALL(fill_fleets_combo, g_current_fleet_id);
  CALL(fleet_record_io, g_current_fleet_id, DS_CURRENT_FLEET);
  CALL(fill_fleet_composition_list);
}

/* The button Rename: ask for a new name of the fleet. */
static void rename_current_fleet(uint16_t window) {
  enum { RENAME_DIALOG = 2019, DS_DIALOG_PLACE = 2216, PARTS = 32928 };
  uint16_t description = CALL16(fleet_description, g_current_fleet_id);
  memmove(LINN(DS_TEXT_BUFFER), LINN(description), strlen(LINN(description)) + 1);
  CALL(window_place, window, DS_DIALOG_PLACE, 0);
  uint32_t proc = MakeProcInstance(FN_RENAMEDLG, g_app_instance);
  int16_t accepted = DialogBox(g_app_instance, MK_FP(0, RENAME_DIALOG), g_main_window, proc);
  FreeProcInstance(proc);
  if (accepted == 0) return;
  strcpy(LIN(bp_far(NAME_AT)), LINN(DS_TEXT_BUFFER));
  description = CALL16(fleet_description, g_current_fleet_id);
  if (strcmp(LIN(bp_far(NAME_AT)), LINN(description)) == 0) return;
  CALL(rename_fleet, KIND_FLEET, g_current_fleet_id, bp_near(NAME_AT));
  CALL(report_changed, 1, 1);
  CALL(fill_waypoint_list);
  CALL(draw_pane, 0, PARTS);
  InvalidateRect(g_hwnd_message_window, 0, 1);
  InvalidateRect(g_hwnd_map, 0, 1);
  CALL(update_info_header, g_hwnd_info_panel);
}

/* The list of the ships: show the design of the line that was clicked. */
static void show_picked_design(void) {
  int32_t line = (int32_t)SendMessage(g_fleet_composition_list, LB_GETCURSEL, 0, 0);
  if (line < 0) return;
  uint16_t design = 0;
  for (; design < DESIGNS; design++)
    if ((int16_t)current_fleet()->ship_count[design] > 0 && line-- <= 0) break;
  enum { DS_DESIGNS = 16762 };
  INFO_WORD(INFO_KIND) = INFO_KIND_DESIGN;
  INFO_WORD(INFO_ID) = (uint16_t)(design * sizeof(struct ShipDesign) + DS_DESIGNS);
  INFO_WORD(INFO_ARG_4) = MEM_SEL_DGROUP;
  INFO_WORD(INFO_ARG_8) = 0;
  INFO_WORD(INFO_ARG_6) = 1;
  INFO_WORD(INFO_ARG_A) = 0;
  INFO_WORD(INFO_ARG_C) = 0;
  CALL(show_info_popup, g_fleet_composition_list, SHIP_LIST_MARGIN, SHIP_LIST_MARGIN);
}

/* The battle plan was picked; line 0 opens the dialog of the battle plans. */
static void pick_battle_plan(void) {
  enum { BATTLE_PLAN_DIALOG = 2013 };
  uint32_t line = SendMessage(g_battle_plan_combo, CB_GETCURSEL, 0, 0);
  if (line == UINT32_MAX) return;
  uint8_t plan;
  if (line == 0) {
    uint32_t proc = MakeProcInstance(FN_BATTLEPLANSDLG, g_app_instance);
    line = (uint32_t)(int32_t)DialogBox(g_app_instance, MK_FP(0, BATTLE_PLAN_DIALOG), g_main_window, proc);
    FreeProcInstance(proc);
    plan = (uint8_t)line;
  } else {
    plan = (uint8_t)(line - 1);
  }
  current_fleet()->battle_plan = plan;
  save_current_fleet();
}

/* Choose the fleets to merge with the current one in the dialog, and merge them. */
static void merge_fleets_here(void) {
  enum { MERGE_DIALOG = 82, PARTS = 33717, UPDATE_PATHS = 128 };
  g_merge_fleet_indices = bp_near(MERGE_AT);
  g_merge_fleet_count = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint32_t table = g_fleet_table;
    for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
      uint32_t at = fleet_entry(table, (uint16_t)n);
      if (at == 0) break;
      const struct Fleet *fleet = fleet_at(at);
      if (fleet->owner == g_current_player && (fleet->flags & FLEET_FLAG_EMPTY) == 0 && fleet->xy == current_fleet()->xy) {
        BP_LOCAL(uint16_ua, MERGE_AT + 2 * (int16_t)g_merge_fleet_count) = (uint16_t)n;
        g_merge_fleet_count++;
      }
    }
  }
  uint32_t first = 0;
  uint32_t proc = MakeProcInstance(FN_MERGEFLEETSDLG, g_app_instance);
  if (DialogBox(g_app_instance, MK_FP(0, MERGE_DIALOG), g_main_window, proc) != 0) {
    /* the dialog left the indexes of the chosen fleets and NOBODY for the others: replace them by the ids */
    for (int16_t i = 0; i < (int16_t)g_merge_fleet_count; i++) {
      uint16_t entry = (uint16_t)(g_merge_fleet_indices + 2 * i);
      if (NEAR_AT(uint16_ua, entry) == NOBODY) continue;
      uint32_t at = fleet_entry(g_fleet_table, NEAR_AT(uint16_ua, entry));
      if (fleet_at(at)->id == g_current_fleet_id) first = at;
      NEAR_AT(uint16_ua, entry) = fleet_at(at)->id;
    }
    int16_t i;
    for (i = 0; i < (int16_t)g_merge_fleet_count; i++) {
      uint16_t entry = (uint16_t)(g_merge_fleet_indices + 2 * i);
      if (NEAR_AT(uint16_ua, entry) == NOBODY) continue;
      if (first == 0) first = CALL(fleet_by_id, NEAR_AT(uint16_ua, entry));
      else if (fleet_at(first)->id != NEAR_AT(uint16_ua, entry)) break;
    }
    if (i == (int16_t)g_merge_fleet_count) first = 0; /* only one fleet was chosen */
    else if (fleet_at(first)->id != g_current_fleet_id) CALL(show_fleet, 0, fleet_at(first)->id);
  }
  FreeProcInstance(proc);
  if (first == 0) return;
  CALL(merge_fleets, DS_CURRENT_FLEET);
  after_ships_change();
  CALL(draw_pane, 0, PARTS);
  InvalidateRect(g_hwnd_info_panel, 0, 1);
  if ((g_view_flags & UPDATE_PATHS) != 0) InvalidateRect(g_hwnd_map, 0, 1);
  g_merge_fleet_indices = 0;
  g_merge_fleet_count = 0;
  if ((g_ui_flags_b_maybe & TEACHING) != 0) CALL(next_tutorial_step);
}

/* The fleet with ships of the design the current fleet has most of, at the place of the waypoint: the one that has that design and waits
 * there, or else the last one with it, or one that waits there without it, or any other fleet of the player. */
static uint32_t fleet_to_merge_with(const struct Waypoint *waypoint) {
  uint16_t main_design = 0;
  for (uint16_t n = 1; n < DESIGNS; n++)
    if ((int16_t)current_fleet()->ship_count[main_design] < (int16_t)current_fleet()->ship_count[n]) main_design = n;
  uint32_t best = 0;
  if ((int16_t)g_fleet_count <= 0) return 0;
  uint32_t table = g_fleet_table;
  for (int16_t i = 0; i < (int16_t)g_fleet_count; i++) {
    uint32_t at = fleet_entry(table, (uint16_t)i);
    if (at == 0) break;
    const struct Fleet *fleet = fleet_at(at);
    if (fleet->xy != waypoint_position(waypoint) || fleet->owner != g_current_player || (fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    if (fleet->id == g_current_fleet_id) continue;
    if ((int16_t)fleet->ship_count[main_design] > 0) {
      best = at;
      if (fleet->waypoint_count == 1) break;
    } else if (best == 0 || ((int16_t)fleet_at(best)->waypoint_count > 1 && fleet->waypoint_count == 1)) {
      best = at;
    }
  }
  return best;
}

/* A task was picked for the selected waypoint: set it with its default parameters; a merge task aims at a fleet at the same place. */
static void pick_waypoint_task(void) {
  enum { LAY_FOR_YEARS = 5, PARTS = 33024 };
  uint32_t line = SendMessage(g_order_combos[TASK_COMBO], CB_GETCURSEL, 0, 0);
  struct Waypoint *waypoint = current_waypoint((int16_t)g_selected_waypoint_index_maybe);
  uint16_t old = waypoint_task(waypoint), task = (uint16_t)line;
  if (old == task) return;
  if (line == WAYPOINT_TASK_REMOTE_MINING || old == WAYPOINT_TASK_REMOTE_MINING) InvalidateRect(g_hwnd_info_panel, 0, 1);
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TASK_MASK) | (task & WAYPOINT_TASK_MASK));
  memset(waypoint->cargo_orders, 0, sizeof waypoint->cargo_orders);
  if (task == WAYPOINT_TASK_PATROL) {
    waypoint->cargo_orders[TASK_PATROL_RANGE] = 0;
    waypoint->cargo_orders[TASK_YEARS_OR_PLAYER] = 0;
  } else if (task == WAYPOINT_TASK_TRANSFER) {
    waypoint->cargo_orders[TASK_YEARS_OR_PLAYER] = 0;
  } else if (task == WAYPOINT_TASK_LAY_MINES) {
    waypoint->cargo_orders[TASK_YEARS_OR_PLAYER] = LAY_FOR_YEARS;
  } else if (task == WAYPOINT_TASK_MERGE && waypoint_target_kind(waypoint) != (WAYPOINT_TARGET_FLEET >> 8)) {
    uint32_t other = fleet_to_merge_with(waypoint);
    if (other != 0) {
      waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TARGET_MASK) | WAYPOINT_TARGET_FLEET);
      current_waypoint((int16_t)g_selected_waypoint_index_maybe)->target_id = fleet_at(other)->id;
      save_current_fleet();
      CALL(fill_waypoint_list);
    }
  }
  save_current_fleet();
  CALL(fill_task_combos, 1);
  CALL(draw_pane, 0, PARTS);
}

/* Something was picked in the list under the task. */
static void pick_task_option(void) {
  enum { PARTS = 256 };
  uint32_t line = SendMessage(g_order_combos[OPTION_COMBO], CB_GETCURSEL, 0, 0);
  struct Waypoint *waypoint = current_waypoint((int16_t)g_selected_waypoint_index_maybe);
  uint16_t task = waypoint_task(waypoint);
  if (task == WAYPOINT_TASK_PATROL || task == WAYPOINT_TASK_TRANSFER) {
    waypoint->cargo_orders[task == WAYPOINT_TASK_PATROL ? TASK_PATROL_RANGE : TASK_YEARS_OR_PLAYER] = (uint16_t)line;
    save_current_fleet();
    CALL(fill_task_combos, 1);
  } else if (task == WAYPOINT_TASK_TRANSPORT) {
    CALL(fill_task_combos, 2);
    CALL(draw_pane, 0, PARTS);
  } else {
    waypoint->cargo_orders[TASK_YEARS_OR_PLAYER] = (uint16_t)line;
    current_waypoint((int16_t)g_selected_waypoint_index_maybe)->cargo_orders[TASK_PATROL_RANGE] = (uint16_t)line;
    save_current_fleet();
  }
}

/* The cargo the list under the task stands on: the first line is fuel, the others ironium to colonists. */
static uint16_t picked_cargo(void) {
  uint32_t mode = SendMessage(g_order_combos[OPTION_COMBO], CB_GETCURSEL, 0, 0);
  return mode == 0 ? CARGO_FUEL : (uint16_t)(mode - 1);
}

/* The cargo order of the selected waypoint for the cargo. The offset wraps at 64 KiB: a list without a selection gives a cargo two words
 * before the first one. */
static uint16_ua *cargo_order(uint16_t cargo) {
  struct Waypoint *waypoint = current_waypoint((int16_t)g_selected_waypoint_index_maybe);
  uint32_t list = current_fleet()->waypoints;
  uint16_t at = (uint16_t)(FP_OFF(list) + ((uint8_t *)waypoint->cargo_orders - (uint8_t *)LIN(list)) + 2 * cargo);
  return FAR_REC(uint16_ua, FP_SEG(list), at);
}

/* A transport order was picked for the cargo: its amount stays. */
static void pick_cargo_order(void) {
  enum { PARTS = 256 };
  uint16_t line = (uint16_t)SendMessage(g_order_combos[CARGO_COMBO], CB_GETCURSEL, 0, 0);
  uint16_t cargo = picked_cargo();
  uint16_ua *order = cargo_order(cargo);
  *order = (uint16_t)((uint16_t)(line << ORDER_TYPE_SHIFT) | (*order & ORDER_AMOUNT_MASK));
  save_current_fleet();
  CALL(fill_task_combos, 3);
  CALL(draw_pane, 0, PARTS);
}

/* An amount was typed into the edit box: keep it in range (100 percent, otherwise 4000), say so when it was not, and store it. */
static void type_cargo_amount(void) {
  enum { TYPED_SIZE = 8, MOST_PERCENT = 100, MOST_AMOUNT = 4000, BAD_AMOUNT = 31, ICON_STOP = 16 };
  uint32_t action = SendMessage(g_order_combos[CARGO_COMBO], CB_GETCURSEL, 0, 0);
  bool percent = action - ORDER_FILL_TO_PERCENT <= 1;
  GetWindowText(g_hwnd_text_control_a_maybe, bp_far(TYPED_AT), TYPED_SIZE);
  int16_t typed = CALLS(parse_number, bp_near(TYPED_AT));
  int16_t value = typed < 0 ? 0 : typed;
  int16_t most = percent ? MOST_PERCENT : MOST_AMOUNT;
  if (value > most) value = most;
  if (value != typed) {
    CALL(show_message, BAD_AMOUNT, ICON_STOP);
    print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, (uint16_t)value);
    SetWindowText(g_hwnd_text_control_a_maybe, ds_far(DS_TEXT_BUFFER));
  }
  uint16_t cargo = picked_cargo();
  uint16_ua *order = cargo_order(cargo);
  *order = (uint16_t)((*order & ~ORDER_AMOUNT_MASK) | (value & ORDER_AMOUNT_MASK));
  save_current_fleet();
}

/* The box "repeat orders". */
static void toggle_repeat_orders(void) {
  uint32_t checked = SendMessage(g_repeat_orders_box, BM_GETCHECK, 0, 0);
  struct Fleet *fleet = current_fleet();
  fleet->flags = (uint8_t)((fleet->flags & ~FLEET_FLAG_REPEAT_ORDERS) | ((checked & 1) << REPEAT_SHIFT));
  save_current_fleet();
}

/* fleet_pane_command: a button, list or box of the pane of the fleet was used.
 * Tag: 10:0x1aec FUN_1048_1aec, FAR CDECL (window, wParam: not used, control: the window of the control, code: its notification); no
 * result. Buttons and boxes act on a click (code 0), lists on a change of their selection, the edit box on a change of its text. */
DECOMP(10, 0x1aec, fleet_pane_command, FAR_CDECL)
void fleet_pane_command(uint16_t window, uint16_t wparam, uint16_t control, uint16_t code)
{
  enum { PARTS_FLEETS = 32772, UPDATE_PATHS = 128, SPLIT_PARTS = 33717 };
  (void)wparam;
  FRAME_ENTER_REGS(COMMAND_FRAME, 2);
  if (code == BN_CLICKED) SetFocus(g_main_window);
  bool click = code == BN_CLICKED;
  if (control == g_pane_buttons[PANE_PREVIOUS] && click) {
    CALL(show_fleet, (uint16_t)-1, 0);
  } else if (control == g_pane_buttons[PANE_NEXT] && click) {
    CALL(show_fleet, 1, 0);
  } else if (control == g_pane_buttons[PANE_RENAME] && click) {
    rename_current_fleet(window);
  } else if (control == g_pane_buttons[PANE_GOTO] && click) {
    CALL(show_planet, 0, current_fleet()->planet_id);
    CALL(select_fleet_in_combo, g_current_fleet_id);
  } else if (control == g_pane_buttons[PANE_JETTISON] && click) {
    if (current_fleet()->planet_id != NOBODY)
      CALL(open_cargo_dialog, g_current_fleet_id, KIND_FLEET, current_fleet()->planet_id, KIND_PLANET, 0);
    else CALL(open_cargo_dialog, g_current_fleet_id, KIND_FLEET, NOBODY, KIND_SPACE, 0);
  } else if (control == g_fleets_combo) {
    if (code == CBN_SELCHANGE) CALL(draw_pane, 0, PARTS_FLEETS);
  } else if (control == g_waypoint_list) {
    if (code == LBN_SELCHANGE) CALL(select_waypoint, (uint16_t)SendMessage(g_waypoint_list, LB_GETCURSEL, 0, 0));
  } else if (control == g_fleet_composition_list) {
    if (code == LBN_SELCHANGE) show_picked_design();
  } else if (control == g_battle_plan_combo) {
    if (code == CBN_SELCHANGE) pick_battle_plan();
  } else if (control == g_pane_buttons[PANE_CARGO] && click) {
    if (picked_thing_here())
      CALL(open_cargo_dialog, g_current_fleet_id, KIND_FLEET, BP_LOCAL(uint16_ua, FOUND_AT), BP_LOCAL(uint16_ua, FOUND_AT + 2), 0);
  } else if (control == g_pane_buttons[PANE_GOTO_FLEET] && click) {
    if (picked_thing_here() && BP_LOCAL(uint16_ua, FOUND_AT + 2) == KIND_FLEET) CALL(show_fleet, 0, BP_LOCAL(uint16_ua, FOUND_AT));
  } else if (control == g_pane_buttons[PANE_MERGE] && click) {
    if (picked_thing_here() && BP_LOCAL(uint16_ua, FOUND_AT + 2) == KIND_FLEET) {
      CALL(open_cargo_dialog, g_current_fleet_id, KIND_FLEET, BP_LOCAL(uint16_ua, FOUND_AT), KIND_FLEET, 1);
      if ((g_view_flags & UPDATE_PATHS) != 0) InvalidateRect(g_hwnd_map, 0, 1);
      CALL(report_changed, 1, 1);
    }
  } else if (control == g_pane_buttons[PANE_SPLIT] && click) {
    CALL(open_cargo_dialog, g_current_fleet_id, KIND_FLEET, NOBODY, KIND_SPACE, 1);
    CALL(report_changed, 1, 1);
    if ((g_ui_flags_b_maybe & TEACHING) != 0) CALL(next_tutorial_step);
  } else if (control == g_pane_buttons[PANE_SPLIT_ALL] && click) {
    CALL(split_fleet, DS_CURRENT_FLEET);
    after_ships_change();
    CALL(draw_pane, 0, SPLIT_PARTS);
    InvalidateRect(g_hwnd_info_panel, 0, 1);
  } else if (control == g_pane_buttons[PANE_MERGE_FLEETS] && click) {
    merge_fleets_here();
  } else if (control == g_repeat_orders_box && click) {
    toggle_repeat_orders();
  } else if (control == g_order_combos[TASK_COMBO]) {
    if (code == CBN_SELCHANGE) pick_waypoint_task();
  } else if (control == g_order_combos[OPTION_COMBO]) {
    if (code == CBN_SELCHANGE) pick_task_option();
  } else if (control == g_order_combos[CARGO_COMBO]) {
    if (code == CBN_SELCHANGE) pick_cargo_order();
  } else if (control == g_hwnd_text_control_a_maybe && code == EN_CHANGE) {
    type_cargo_amount();
  }
  FRAME_LEAVE();
}

/* ---- The fleet of the pane --------------------------------------------------------------------------------------------------------------- */

/* The index in the table of fleets of the own fleet that comes step places after (or before) the fleet id in the order of the fleet report. */
static uint16_t fleet_in_report(int16_t step, uint16_t id) {
  int16_t count = (int16_t)(player_row(g_current_player)->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK), at = 0;
  if (count > 0) {
    uint32_t order = g_fleet_report_order;
    do {
      uint16_t index = *FAR_REC(uint16_ua, FP_SEG(order), (uint16_t)(FP_OFF(order) + 2 * at));
      if (fleet_at(fleet_entry(g_fleet_table, index))->id == id) break;
      at++;
    } while (count > at);
  }
  at = (int16_t)(at + step);
  if (!(count > at)) at = 0;
  else if (at < 0) at = (int16_t)(count - 1);
  uint32_t order = g_fleet_report_order;
  return *FAR_REC(uint16_ua, FP_SEG(order), (uint16_t)(FP_OFF(order) + 2 * at));
}

/* show_fleet: make another fleet the selected one and move the map to it. With step 0 it is the fleet id, otherwise the own fleet that comes
 * step places after the current one in the fleet report.
 * Tag: 10:0x26b2 FUN_1048_26b2, FAR CDECL (step, id); no result. A fleet of another player is only shown on the map. */
DECOMP(10, 0x26b2, show_fleet, FAR_CDECL)
void show_fleet(int16_t step, uint16_t id)
{
  enum { FRAME = 30, PLACE_AT = -28 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t previous = NOBODY;
  if ((int16_t)g_fleet_count <= 0) {
    FRAME_LEAVE();
    return;
  }
  if (step != 0) id = g_current_fleet_id;
  if (g_fleet_report_sorted == 0) CALL(report_changed, 1, 1);
  uint32_t table = g_fleet_table;
  int16_t n = 0;
  while (n < (int16_t)g_fleet_count && fleet_at(fleet_entry(table, (uint16_t)n))->id != id) n++;
  if (n == (int16_t)g_fleet_count) {
    FRAME_LEAVE();
    return;
  }
  uint32_t found = fleet_entry(table, (uint16_t)n);
  bool own = fleet_at(found)->owner == g_current_player;
  struct NearestHit *place = &BP_LOCAL(struct NearestHit, PLACE_AT);
  uint32_t position;
  if (own) {
    if (step != 0) n = (int16_t)fleet_in_report(step, id);
    else if (g_selection_kind_maybe == KIND_FLEET && fleet_at(found)->xy == current_fleet()->xy) previous = g_current_fleet_id;
    found = fleet_entry(g_fleet_table, (uint16_t)n);
    uint16_t new_id = fleet_at(found)->id;
    position = fleet_at(found)->xy;
    place->position = position;
    place->first_kind = NEAREST_EXACT | NEAREST_FLEETS;
    CALL(select_place, bp_near(PLACE_AT), 0);
    CALL(show_selection_marks, 0, 0);
    CALL(select_object, KIND_FLEET, new_id);
    CALL(show_selection_marks, 0, 1);
  } else {
    position = fleet_at(found)->xy;
    place->position = position;
    place->first_kind = NEAREST_EXACT | NEAREST_PLANETS | NEAREST_FLEETS;
    CALL(select_place, bp_near(PLACE_AT), 0);
  }
  CALL(scroll_map_to, ARG32(position), 1);
  CALL(draw_map_status_line, 0, 0, 0, 0);
  InvalidateRect(g_hwnd_info_panel, 0, 1);
  CALL(update_info_header, g_hwnd_info_panel);
  if (previous != NOBODY) CALL(select_fleet_in_combo, previous);
  FRAME_LEAVE();
}

/* select_fleet_in_combo: select in the list of the fleets here the line of the fleet id (the current fleet is not listed) and redraw the pane.
 * Tag: 10:0x28a4 FUN_1048_28a4, FAR CDECL (id); no result. */
DECOMP(10, 0x28a4, select_fleet_in_combo, FAR_CDECL)
void select_fleet_in_combo(uint16_t id)
{
  enum { FRAME = 16, PARTS = 16388 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t current = g_selection_kind_maybe == KIND_FLEET ? g_current_fleet_id : NOBODY;
  uint16_t line = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint32_t table = g_fleet_table;
    for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
      const struct Fleet *fleet = fleet_at(fleet_entry(table, (uint16_t)n));
      if (fleet->id == id) break;
      if (fleet->xy == g_goto_place_xy_maybe && fleet->id != current) line++;
    }
  }
  SendMessage(g_fleets_combo, CB_SETCURSEL, line, 0);
  CALL(draw_pane, 0, PARTS);
  FRAME_LEAVE();
}

/* ---- What a fleet can carry -------------------------------------------------------------------------------------------------------------- */

/* The two things a ship can carry. */
enum { HOLDS_FUEL = 1, HOLDS_CARGO = 2 };

/* fleet_capacity: the fuel (what = 1) or cargo (what = 2) that all the ships of the fleet can hold; 32000 for a fleet that is not fully
 * known.
 * Tag: 10:0x292a FUN_1048_292a, FAR CDECL (fleet: far pointer, what); DX:AX = the capacity. */
DECOMP(10, 0x292a, fleet_capacity, FAR_CDECL)
uint32_t fleet_capacity(uint32_t fleet, int16_t what)
{
  enum { FRAME = 10, SELECTOR_AT = -8, TOTAL_AT = -6, UNKNOWN_CAPACITY = 32000 };
  FRAME_ENTER_REGS(FRAME, 2);
  /* Both stay in the frame: 18:0x1434 and 18:0x3c64 build a waypoint on the same stack bytes and never set all of it. */
  int32_ua *total = &BP_LOCAL(int32_ua, TOTAL_AT);
  *total = 0;
  if (fleet_at(fleet)->version != FULL_REPORT) {
    FRAME_LEAVE();
    return UNKNOWN_CAPACITY;
  }
  BP_LOCAL(uint16_ua, SELECTOR_AT) = FP_SEG(fleet);
  for (uint16_t n = 0; n < DESIGNS; n++) {
    if (fleet_at(fleet)->ship_count[n] == 0) continue;
    uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + fleet_at(fleet)->owner * sizeof(FARPTR)));
    uint32_t design = MK_FP(FP_SEG(designs), (uint16_t)(FP_OFF(designs) + n * sizeof(struct ShipDesign)));
    int16_t each = CALLS(design_capacity, ARG32(design), what);
    *total = add32(*total, mul32(each, (int16_t)fleet_at(fleet)->ship_count[n]));
  }
  uint32_t answer = (uint32_t)*total;
  FRAME_LEAVE();
  return answer;
}

/* What a part adds to the fuel (what = 1) or the cargo (what = 2) of a ship. */
static uint16_t part_capacity(const struct DesignSlot *slot, int16_t what) {
  enum {
    SLOT_MECHANICAL = 4096, SLOT_ELECTRICAL = 2048, CARGO_POD = 2, SUPER_CARGO_POD = 3, MULTI_CARGO_POD = 4, FUEL_TANK = 5, SUPER_FUEL_TANK = 6,
    ANTIMATTER_GENERATOR = 16, CARGO_POD_HOLDS = 50, SUPER_CARGO_POD_HOLDS = 100, MULTI_CARGO_POD_HOLDS = 250, FUEL_TANK_HOLDS = 250,
    SUPER_FUEL_TANK_HOLDS = 500, ANTIMATTER_HOLDS = 200
  };
  uint16_t each = 0;
  if (what == HOLDS_FUEL) {
    if (slot->category == SLOT_MECHANICAL) each = slot->item == FUEL_TANK ? FUEL_TANK_HOLDS : slot->item == SUPER_FUEL_TANK ? SUPER_FUEL_TANK_HOLDS : 0;
    else if (slot->category == SLOT_ELECTRICAL && slot->item == ANTIMATTER_GENERATOR) each = ANTIMATTER_HOLDS;
  } else if (slot->category == SLOT_MECHANICAL) {
    each = slot->item == CARGO_POD         ? CARGO_POD_HOLDS
           : slot->item == SUPER_CARGO_POD ? SUPER_CARGO_POD_HOLDS
           : slot->item == MULTI_CARGO_POD ? MULTI_CARGO_POD_HOLDS
                                           : 0;
  }
  return (uint16_t)(each * slot->count);
}

/* design_capacity: the fuel (what = 1) or cargo (what = 2) one ship of the design holds, from its hull and its parts.
 * Tag: 10:0x29a0 FUN_1048_29a0, FAR CDECL (design: far pointer, what); AX = the capacity, 0 for any other what. */
DECOMP(10, 0x29a0, design_capacity, FAR_CDECL)
uint16_t design_capacity(uint32_t design, int16_t what)
{
  enum { FRAME = 16, HULL_CARGO = 52, HULL_FUEL = 54 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t total = 0;
  if (what == HOLDS_FUEL || what == HOLDS_CARGO) {
    const struct ShipDesign *ship = LIN(design);
    uint32_t hull = CALL(kind4000_400_record, ship->hull);
    total = *FAR_AT(uint16_ua, hull + (what == HOLDS_FUEL ? HULL_FUEL : HULL_CARGO));
    for (uint16_t n = 0; n < ship->slot_count; n++) total = (uint16_t)(total + part_capacity(&ship->slots[n], what));
  }
  FRAME_LEAVE();
  return total;
}
