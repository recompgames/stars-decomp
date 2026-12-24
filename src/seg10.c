/* Decompiled code segment 10 (NE segment 10, selector 0x0050): the pane of the selected fleet. Its tiles (waypoints, waypoint task, location, fuel
 * and cargo, composition), what the controls of the pane do, the fleet the pane shows and what a fleet can carry;
 * the dialog that moves cargo or ships between two things; the mouse in the pane and the lists of its controls; the fuel a route burns, the
 * range and the best warp of a fleet; and what happens to fleets, queues and waypoints when ships, designs or fleets go away. */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/ctl.h"
#include "runtime/fp80.h"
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

/* ---- The transfer dialog ------------------------------------------------------------------------------------------------------------------- */

#pragma pack(push, 1)
/* One of the two things that exchange cargo or ships: the left one is number 0. */
struct CargoSide {
  uint16_t id, kind; /* KIND_* */
  union {
    struct Fleet fleet;
    struct Planet planet; /* also open space: a planet without a name that holds what the fleet threw away */
    struct MapObject packet;
  };
};
/* A button or a gauge of the dialog. */
struct CargoSpot {
  RectUA place;
  uint16_t face; /* BUTTON_* bits */
  uint16_t what; /* a CARGO_* kind or a slot of a design; GAUGE_OF is added for a gauge */
  uint16_t flags;
};
#pragma pack(pop)
_Static_assert(sizeof(struct CargoSide) == 128 && sizeof(struct CargoSpot) == 14, "10:0x319a");

enum { TRANSFER_CARGO = 0, TRANSFER_SHIPS = 1, NO_TRANSFER = 0xffff }; /* g_transfer_mode */
enum { SPOT_IS_BUTTON = 1, SPOT_SIDE_SHIFT = 2, SPOT_SIDE_MASK = 12, GAUGE_OF = 128, GAUGE_KIND_MASK = 127, SPOTS_MOST = 30 };
enum { CARGO_AMOUNTS = 5, MOST_SHIPS = 0x7ffe, PACKET_SIZE_MASK = 0x3fff, PACKET_SIZE_UNIT = 10 };
enum { DRAW_EVERYTHING = -1, DRAW_BUTTONS = -2 }; /* what a drawing function gets instead of one kind of cargo or one line */
enum { ROW_GAP = 6, SIDE_MARGIN = 4, CAPTIONS_END = 75, VALUES_START = 81, FIRST_CAPTION = 424, FIRST_CARGO_CAPTION = 426 };

static inline uint16_t side_at(uint16_t side) { return (uint16_t)(g_cargo_sides + side * sizeof(struct CargoSide)); }
static inline struct CargoSide *cargo_side(uint16_t side) { return &NEAR_AT(struct CargoSide, side_at(side)); }
static inline uint16_t record_of_side(uint16_t side) { return (uint16_t)(side_at(side) + offsetof(struct CargoSide, fleet)); }
static inline uint16_t cargo_spot_at(uint16_t n) { return (uint16_t)(g_cargo_spots + n * sizeof(struct CargoSpot)); }
static inline struct CargoSpot *cargo_spot(uint16_t n) { return &NEAR_AT(struct CargoSpot, cargo_spot_at(n)); }
static inline uint16_t side_of_spot(const struct CargoSpot *spot) { return (spot->flags & SPOT_SIDE_MASK) >> SPOT_SIDE_SHIFT; }
static inline uint16_t other_side(uint16_t side) { return side == 0; }
static inline uint16_t listed_design(uint16_t n) { return NEAR_AT(uint16_ua, (uint16_t)(g_listed_designs + n * sizeof(uint16_t))); }
static inline int16_t row_height(void) { return (int16_t)(g_text_line_height + ROW_GAP); }
static inline bool moves_ships(void) { return g_transfer_mode == TRANSFER_SHIPS; }
/* Is this line to be drawn, when `which` or everything is asked for? */
static inline bool is_asked(int16_t which, uint16_t line) { return which == DRAW_EVERYTHING || which == (int16_t)line; }
/* The most a packet can hold, in kT. */
static inline int32_t packet_capacity(const struct MapObject *packet) { return (packet->packet_size & PACKET_SIZE_MASK) * PACKET_SIZE_UNIT; }

/* ---- Pictures and gauges of a fleet -------------------------------------------------------------------------------------------------------- */

/* The colour of a warp gauge: warp 10 is red like the fuel when it can be flown, and yellow when it burns the ships; above it is the stargate. */
static uint16_t warp_brush(uint16_t warp) {
  enum { TOP_WARP = 10 };
  bool too_fast = warp > TOP_WARP || (warp == TOP_WARP && CALLS(fleet_best_warp, ARG32(ds_far(DS_CURRENT_FLEET)), 0) < TOP_WARP);
  return g_mineral_brushes[too_fast ? CARGO_GERMANIUM : CARGO_FUEL];
}

/* Write the text of a gauge into the text buffer; the result is its length. */
static uint16_t gauge_text(uint16_t what, uint32_t shown, uint32_t total) {
  enum { STARGATE = 11, WARP_STOPPED = 855, WARP_NUMBER = 856, OF_CARGO = 858, OF_FUEL = 859, KILOTONS = 875, USE_STARGATE = 899, AUTOMATIC = 1273 };
  switch (what) {
    case GAUGE_WARP:
      if (shown == 0) return load_value(WARP_STOPPED);
      return (int32_t)shown >= STARGATE ? load_value(USE_STARGATE) : print_long_value(WARP_NUMBER, shown);
    case GAUGE_PATROL: return shown == 0 ? load_value(AUTOMATIC) : print_long_value(WARP_NUMBER, shown);
    case GAUGE_FUEL:
    case GAUGE_CARGO: {
      uint16_t format = game_text(what == GAUGE_FUEL ? OF_FUEL : OF_CARGO);
      push32(total);
      uint16_t length = (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), format, shown);
      drop_words(2);
      return length;
    }
    default: return print_long_value(KILOTONS, shown);
  }
}

/* draw_cargo_gauge: a bar with a text for the fuel or the cargo of a fleet, or for the warp of the selected waypoint.
 * Tag: 10:0x2ab0 FUN_1048_2ab0, FAR CDECL (dc, rectangle: near pointer, fleet: far pointer or 0 for the selected one, what: a CARGO_* kind or
 * GAUGE_*); no result. The text is left out when it is wider than the bar. */
DECOMP(10, 0x2ab0, draw_cargo_gauge, FAR_CDECL)
void draw_cargo_gauge(uint16_t dc, uint16_t place_at, uint32_t fleet, uint16_t what)
{
  enum { FRAME = 42, AMOUNTS_AT = -42, BRUSHES_AT = -22, KINDS = 4, WARPS = 11, PATROL_WARPS = 10, TRANSPARENT_TEXT = 1, TEXT_MARGIN = 3 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (fleet == 0) fleet = ds_far(DS_CURRENT_FLEET);
  use_bold(dc);
  uint32_t total = CALL(fleet_capacity, ARG32(fleet), HOLDS_CARGO);
  int16_t pieces = 1;
  if (what == GAUGE_CARGO) {
    pieces = KINDS;
    for (uint16_t n = 0; n < KINDS; n++) {
      BP_LOCAL(uint16_ua, (int16_t)(BRUSHES_AT + 2 * n)) = g_mineral_brushes[n];
      BP_LOCAL(uint32_ua, (int16_t)(AMOUNTS_AT + 4 * n)) = fleet_at(fleet)->cargo[n];
    }
  } else if (what == GAUGE_WARP || what == GAUGE_PATROL) {
    const struct Waypoint *waypoint = current_waypoint((int16_t)g_selected_waypoint_index_maybe);
    uint16_t warp = what == GAUGE_WARP ? (waypoint->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT : waypoint->cargo_orders[TASK_YEARS_OR_PLAYER];
    total = what == GAUGE_WARP ? WARPS : PATROL_WARPS;
    BP_LOCAL(uint32_ua, AMOUNTS_AT) = warp;
    BP_LOCAL(uint16_ua, BRUSHES_AT) = warp_brush(warp);
  } else {
    BP_LOCAL(uint16_ua, BRUSHES_AT) = g_mineral_brushes[what];
    BP_LOCAL(uint32_ua, AMOUNTS_AT) = what == GAUGE_FUEL ? fleet_at(fleet)->fuel : fleet_at(fleet)->cargo[what];
    if (what == GAUGE_FUEL) total = CALL(fleet_capacity, ARG32(fleet), HOLDS_FUEL);
  }
  uint32_t shown = CALL(draw_stacked_bar, dc, place_at, pieces, bp_near(AMOUNTS_AT), bp_near(BRUSHES_AT), ARG32(total));
  uint16_t old_mode = (uint16_t)SetBkMode(dc, TRANSPARENT_TEXT);
  uint16_t length = gauge_text(what, shown, total);
  const RectUA *place = &NEAR_AT(RectUA, place_at);
  int16_t width = text_width(dc, DS_TEXT_BUFFER, length);
  if ((int16_t)(place->right - place->left - TEXT_MARGIN) > width) CALL(draw_text_in_rect, dc, place_at, DS_TEXT_BUFFER, length);
  SetBkMode(dc, (int16_t)old_mode);
  FRAME_LEAVE();
}

/* A frame that looks pressed in, 68 pixels wide. */
static void draw_picture_frame(uint16_t dc, int16_t x, int16_t y) {
  enum { EDGE = 68, INNER = 66 };
  uint16_t old = SelectObject(dc, g_brush_btnshadow);
  fill_box(dc, x, y, EDGE, 2);
  fill_box(dc, x, y, 2, EDGE);
  SelectObject(dc, g_brush_btnhighlight);
  fill_box(dc, (int16_t)(x + 2), (int16_t)(y + INNER), INNER, 1);
  fill_box(dc, (int16_t)(x + 3), (int16_t)(y + INNER), INNER - 1, 1);
  fill_box(dc, (int16_t)(x + INNER), (int16_t)(y + 2), 1, INNER - 2);
  fill_box(dc, (int16_t)(x + INNER + 1), (int16_t)(y + 1), 1, INNER - 1);
  SelectObject(dc, old);
}

/* Draw picture n of a bitmap that has them in four rows of eight, the first row at the bottom. */
static void draw_from_sheet(uint16_t dc, int16_t x, int16_t y, int16_t size, uint16_t bitmap, uint16_t column, uint16_t row) {
  enum { LAST_ROW = 3 };
  CALL(draw_bitmap, dc, x, y, size, size, bitmap, column * size, (LAST_ROW - row) * size, size, size, ARG32(SRCCOPY));
}

/* A white plus sign in up to three corners of the picture: the fleet has more kinds of ships. */
static void mark_more_kinds(uint16_t dc, int16_t x, int16_t y, int16_t kinds, int16_t size, int16_t length, int16_t thickness) {
  enum { KINDS_SHOWN = 4, BORDER = 2 };
  if (kinds > KINDS_SHOWN) kinds = KINDS_SHOWN;
  int16_t middle = (int16_t)((length - 1) / 2), far_end = (int16_t)(size - length - BORDER);
  for (int16_t n = 0; n < kinds - 1; n++) {
    bool bottom = (n & 2) != 0, right = bottom != ((n & 1) != 0);
    int16_t left = (int16_t)(x + (right ? far_end : BORDER)), top = (int16_t)(y + (bottom ? far_end : BORDER));
    PatBlt(dc, left, (int16_t)(top + middle), length, thickness, WHITENESS);
    PatBlt(dc, (int16_t)(left + middle), top, thickness, length, WHITENESS);
  }
}

/* The number of kinds in the upper left corner and that of ships in the upper right one, when they are more than one. */
static void write_ship_counts(uint16_t dc, int16_t x, int16_t y, int16_t kinds, int16_t ships, int16_t size) {
  enum { WHITE = 16777215 };
  SelectObject(dc, g_font_arial_7pt);
  SetTextColor(dc, WHITE);
  if (kinds > 1) {
    int16_t length = print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, (uint16_t)kinds);
    TextOut(dc, (int16_t)(x + 1), (int16_t)(y + 1), ds_far(DS_TEXT_BUFFER), length);
  }
  if (ships > 1) {
    int16_t length = print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, (uint16_t)ships);
    int16_t width = text_width(dc, DS_TEXT_BUFFER, (uint16_t)length);
    TextOut(dc, (int16_t)(size - width + x - 1), (int16_t)(y + 1), ds_far(DS_TEXT_BUFFER), length);
  }
}

/* draw_fleet_picture: the picture of a fleet or of a ship design, with the emblem of its owner and marks for more kinds and ships.
 * Tag: 10:0x2d28 FUN_1048_2d28, FAR CDECL (fleet: far pointer, dc, x, y, framed, picture: -1 for the design with the most ships of the fleet,
 * kinds: how many designs, only used with a given picture, small, emblem: -1 for none, ships: 0 for marks instead of numbers); no result. */
DECOMP(10, 0x2d28, draw_fleet_picture, FAR_CDECL)
void draw_fleet_picture(uint32_t fleet, uint16_t dc, int16_t x, int16_t y, uint16_t framed, int16_t picture, int16_t kinds, uint16_t small,
                        int16_t emblem, int16_t ships)
{
  enum { FRAME = 18, KINDS_ARGUMENT_AT = 20, PICTURES = 148, SMALL = 32, LARGE = 64, SMALL_EMBLEM = 8, LARGE_EMBLEM = 16, BORDER = 2 };
  enum { ROW_BITS = 3, COLUMN_SHIFT = 2, COLUMN_BITS = 7, SHEET_SHIFT = 5, EMBLEM_ROW_SHIFT = 3 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (framed != 0) {
    draw_picture_frame(dc, x, y);
    x = (int16_t)(x + BORDER);
    y = (int16_t)(y + BORDER);
  }
  if (picture < 0) {
    uint16_t slot = CALL16(fleet_main_design_slot_maybe, ARG32(fleet), bp_near(KINDS_ARGUMENT_AT));
    kinds = (int16_t)BP_LOCAL(uint16_ua, KINDS_ARGUMENT_AT);
    uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + fleet_at(fleet)->owner * sizeof(FARPTR)));
    picture = (int16_t)FAR_REC(struct ShipDesign, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + slot * sizeof(struct ShipDesign)))->picture;
  }
  uint16_t number = (uint16_t)imod16(picture, PICTURES);
  SelectPalette(dc, g_palette, 0);
  RealizePalette(dc);
  int16_t size = small != 0 ? SMALL : LARGE, emblem_size = small != 0 ? SMALL_EMBLEM : LARGE_EMBLEM;
  const uint16_t *sheets = small != 0 ? g_small_ship_pictures : g_ship_pictures;
  draw_from_sheet(dc, x, y, size, sheets[number >> SHEET_SHIFT], number >> COLUMN_SHIFT & COLUMN_BITS, number & ROW_BITS);
  if (emblem >= 0) {
    uint16_t emblems = small != 0 ? g_small_emblems : g_emblems;
    draw_from_sheet(dc, x, (int16_t)(y + size - emblem_size), emblem_size, emblems, emblem & COLUMN_BITS, emblem >> EMBLEM_ROW_SHIFT & ROW_BITS);
  }
  if (ships != 0 && small == 0) write_ship_counts(dc, x, y, kinds, ships, size);
  else mark_more_kinds(dc, x, y, kinds, size, small != 0 ? 5 : 8, small != 0 ? 1 : 2);
  FRAME_LEAVE();
}

/* ---- Opening the transfer dialog ---------------------------------------------------------------------------------------------------------- */

/* count_dumped_cargo: a callback for for_each_order: add what the order made a fleet throw into space to the contents of that space.
 * Tag: 10:0x30e8 FUN_1048_30e8, FAR CDECL (order: far pointer to a CargoOrder, kind: LOG_*, length, space: far pointer to a Planet, fleet: id);
 * AX = 1, go on. The amounts of an order are the changes of the fleet. Orders with amounts of four bytes are not counted. */
DECOMP(10, 0x30e8, count_dumped_cargo, FAR_CDECL)
uint16_t count_dumped_cargo(uint32_t order_far, uint16_t kind, uint16_t length, uint32_t space, uint16_t fleet)
{
  enum { FLEET_TO_SPACE = KIND_FLEET | KIND_SPACE << 4 };
  (void)length;
  if (kind != LOG_CARGO_BYTES && kind != LOG_CARGO_WORDS) return 1;
  const struct CargoOrder *order = LIN(order_far);
  if (order->kinds != FLEET_TO_SPACE || order->from != fleet) return 1;
  uint16_t used = 0;
  for (uint16_t n = 0; n < CARGO_AMOUNTS; n++) {
    if ((order->which >> n & 1) == 0) continue;
    int16_t amount = kind == LOG_CARGO_BYTES ? (int8_t)order->amounts[used] : *(const int16_ua *)(const void *)&order->amounts[used * sizeof(int16_t)];
    uint32_ua *total = FAR_REC(uint32_ua, FP_SEG(space), (uint16_t)(FP_OFF(space) + offsetof(struct Planet, surface_cargo) + n * sizeof(uint32_t)));
    *total -= (uint32_t)amount;
    used++;
  }
  return 1;
}

/* The frame of open_cargo_dialog: the records behind g_cargo_sides, g_cargo_spots and g_listed_designs are its locals. */
enum {
  DIALOG_FRAME = 724, SPOTS_AT = -720, SIDES_AT = -300, LISTED_AT = -44, MAP_RECT_AT = -12, MAP_POINT_AT = -4, SIDES = 2,
  COLONISTS_UNKNOWN = -1 /* no planet is concerned, or its colonists did not change */
};

/* Load what the record of a side says. *colonists: those of the planet. */
static bool load_side(uint16_t side, uint16_t first_id, int32_t *colonists) {
  struct CargoSide *s = cargo_side(side);
  if (s->kind != KIND_SPACE) {
    if (CALL16(object_record_io, s->kind, s->id, record_of_side(side)) == 0) return false;
    if (s->kind == KIND_PLANET) *colonists = (int32_t)s->planet.surface_cargo[CARGO_COLONISTS];
  } else if (moves_ships()) { /* a split: the ships go to a new fleet, always the second side */
    uint32_t created = CALL(duplicate_fleet, record_of_side(0));
    cargo_side(1)->fleet = *fleet_at(created);
    cargo_side(1)->id = fleet_at(created)->id;
    cargo_side(1)->kind = KIND_FLEET;
  } else {
    s->planet.id = NOBODY;
    memset(s->planet.surface_cargo, 0, sizeof s->planet.surface_cargo);
    CALL(for_each_order, ARG32(FN_count_dumped_cargo), record_of_side(side), MEM_SEL_DGROUP, first_id);
  }
  return true;
}

/* The designs that either fleet has ships of. */
static void list_designs(void) {
  g_listed_design_count = 0;
  for (uint16_t slot = 0; slot < DESIGNS; slot++) {
    if (cargo_side(0)->fleet.ship_count[slot] == 0 && (cargo_side(1)->kind != KIND_FLEET || cargo_side(1)->fleet.ship_count[slot] == 0)) continue;
    BP_LOCAL(uint16_ua, (int16_t)(LISTED_AT + g_listed_design_count * 2)) = slot;
    g_listed_design_count++;
  }
  g_listed_designs = bp_near(LISTED_AT);
}

static bool has_no_ships(const struct Fleet *fleet) {
  for (uint16_t slot = 0; slot < DESIGNS; slot++)
    if (fleet->ship_count[slot] != 0) return false;
  return true;
}

/* Write the records of both sides back. The result is the side whose fleet has given all its ships away, or -1. */
static int16_t store_sides(int32_t *colonists) {
  int16_t gone = -1;
  for (uint16_t side = 0; side < SIDES; side++) {
    const struct CargoSide *s = cargo_side(side);
    switch (s->kind) {
      case KIND_PLANET:
      case KIND_SPACE:
        CALL(planet_record_io, NOBODY, record_of_side(side));
        if (s->kind == KIND_PLANET && (int32_t)s->planet.surface_cargo[CARGO_COLONISTS] == *colonists) *colonists = COLONISTS_UNKNOWN;
        break;
      case KIND_FLEET:
        CALL(fleet_record_io, NOBODY, record_of_side(side));
        if (moves_ships() && has_no_ships(&s->fleet)) gone = (int16_t)side;
        break;
      case KIND_PACKET: CALL(map_object_record_io, NOBODY, record_of_side(side)); break;
      default: break;
    }
  }
  return gone;
}

/* Show the selected thing again, in the pane and in the information panel. */
static void refresh_selection(void) {
  enum { PLANET_PARTS = PART_REPAINT | PART_MINERALS | PART_FLEETS | PART_STATUS | PART_PRODUCTION, FLEET_PARTS = 33717 /* as after a split */ };
  uint16_t parts = PLANET_PARTS;
  if (g_selection_kind_maybe == KIND_PLANET) {
    CALL(planet_record_io, cursor_planet()->id, DS_CURSOR_PLANET);
    CALL(fill_production_list, 0, 0, 0, 0, 0);
  } else {
    parts = FLEET_PARTS;
    CALL(fleet_record_io, g_current_fleet_id, DS_CURRENT_FLEET);
    CALL(fill_fleet_composition_list);
  }
  CALL(draw_pane, 0, parts);
  if (g_selection_mode == KIND_FLEET) InvalidateRect(g_hwnd_info_panel, 0, 1);
  else CALL(invalidate_info_areas);
}

/* The map shows amounts of colonists or minerals, and the scanner range of a planet that depends on its colonists: draw what may have changed. */
static void refresh_map(int32_t colonists) {
  enum { AROUND = 20 };
  uint16_t view = g_view_flags & VIEW_MODE_MASK;
  if (colonists != COLONISTS_UNKNOWN && is_alternate_reality(g_current_player) && (g_view_flags & VIEW_SCANNER_RANGES) != 0) {
    InvalidateRect(g_hwnd_map, 0, 0);
  } else if ((colonists != COLONISTS_UNKNOWN && view == VIEW_POPULATION) || view == VIEW_SURFACE_MINERALS) {
    BP_LOCAL(uint32_ua, MAP_POINT_AT) = g_goto_place_xy_maybe;
    CALL(map_to_window, bp_near(MAP_POINT_AT));
    const PointUA *point = &BP_LOCAL(PointUA, MAP_POINT_AT);
    RectUA *place = &BP_LOCAL(RectUA, MAP_RECT_AT);
    *place = (RectUA){point->x, point->y, point->x, point->y};
    InflateRect(bp_far(MAP_RECT_AT), AROUND, AROUND);
    place->top = (int16_t)(place->top - AROUND);
    InvalidateRect(g_hwnd_map, bp_far(MAP_RECT_AT), 0);
  }
}

static void teach_next_step(void) {
  if ((g_ui_flags_b_maybe & TEACHING) != 0) CALL(next_tutorial_step);
}

static uint16_t run_transfer_dialog(void) {
  enum { TRANSFER_DIALOG = 91 };
  uint32_t proc = MakeProcInstance(FN_TRANSFERDLG, g_app_instance);
  uint16_t answer = (uint16_t)DialogBox(g_app_instance, TRANSFER_DIALOG, g_main_window, proc);
  FreeProcInstance(proc);
  return answer;
}

/* The new fleet of a split got no ships, or the dialog was cancelled: it goes away again. */
static void undo_split(void) {
  CALL(delete_fleet, cargo_side(1)->fleet.id, 0, 0);
  CALL(take_back_last_order, LOG_SPLIT_FLEET);
}

/* open_cargo_dialog: let the player move cargo, or ships, between two things at one place, and carry it out.
 * Tag: 10:0x319a FUN_1048_319a, FAR CDECL (id and kind of the first thing, id and kind of the second one, ships: 0 = cargo, 1 = ships); AX = 0.
 * Ships and space make a split. Two quirks are kept: the mode stays set when a record is not found, and 16 listed designs make 32 buttons while the
 * frame has room for 30, so that the last two are written over the first side (the original
 * then ends in a protection fault). */
DECOMP(10, 0x319a, open_cargo_dialog, FAR_CDECL)
uint16_t open_cargo_dialog(uint16_t first_id, uint16_t first_kind, uint16_t second_id, uint16_t second_kind, uint16_t ships)
{
  FRAME_ENTER_REGS(DIALOG_FRAME, 2);
  int32_t colonists = COLONISTS_UNKNOWN;
  g_cargo_sides = bp_near(SIDES_AT);
  *(uint32_ua *)cargo_side(0) = first_id | (uint32_t)first_kind << 16;
  *(uint32_ua *)cargo_side(1) = second_id | (uint32_t)second_kind << 16;
  g_transfer_mode = ships;
  for (uint16_t side = 0; side < SIDES; side++) {
    if (!load_side(side, first_id, &colonists)) {
      FRAME_LEAVE();
      return 0;
    }
  }
  if (moves_ships()) list_designs();
  g_cargo_spots = bp_near(SPOTS_AT);
  g_cargo_spot_count = SPOTS_MOST;
  teach_next_step();
  uint16_t accepted = run_transfer_dialog();
  bool splits = ships == TRANSFER_SHIPS && second_kind == KIND_SPACE;
  bool nothing_split = false;
  if (accepted != 0 && ships == TRANSFER_SHIPS) {
    uint16_t slot = 0;
    while (slot < DESIGNS && (int16_t)cargo_side(1)->fleet.ship_count[slot] <= 0) slot++;
    nothing_split = splits && slot == DESIGNS;
    if (!nothing_split) CALL(split_fleet_buffers_maybe, record_of_side(0), record_of_side(1));
  }
  if (accepted == 0 || nothing_split) {
    if (splits) undo_split();
  } else {
    int16_t gone = store_sides(&colonists);
    if (gone != -1) CALL(delete_fleet, cargo_side((uint16_t)gone)->fleet.id, KIND_FLEET, cargo_side(other_side((uint16_t)gone))->fleet.id);
    if (ships == TRANSFER_SHIPS) {
      CALL(fill_fleets_combo, g_current_fleet_id);
      if ((g_view_flags & VIEW_FLEET_PATHS) != 0) InvalidateRect(g_hwnd_map, 0, 1);
    }
    refresh_selection();
    refresh_map(colonists);
  }
  g_transfer_mode = NO_TRANSFER;
  FRAME_LEAVE();
  return 0;
}

static void open_transfer_help(uint16_t window) {
  enum { HELP_ONE_TOPIC = 1, SHIPS_TOPIC = 1080, CARGO_TOPIC = 1075 };
  WinHelp(window, ds_far(g_help_file_name), HELP_ONE_TOPIC, moves_ships() ? SHIPS_TOPIC : CARGO_TOPIC);
}

/* TRANSFERDLG: the dialog that moves cargo or ships between two things.
 * Tag: 10:0x3580 TRANSFERDLG, FAR PASCAL (window, message, wParam, lParam); AX = 1 when the message was handled. */
DECOMP(10, 0x3580, TRANSFERDLG, FAR_PASCAL)
uint16_t TRANSFERDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 40, PAINT_AT = -40, CLIENT_AT = -8, HELP_BUTTON = 118, SHIPS_TITLE = 854, DS_DIALOG_PLACE = 2388 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t handled = 1;
  switch (message) {
    case WM_PAINT: {
      uint16_t dc = BeginPaint(window, bp_far(PAINT_AT));
      GetClientRect(window, bp_far(CLIENT_AT));
      CALL(draw_cargo_dialog, window, dc, bp_near(CLIENT_AT), DRAW_EVERYTHING);
      EndPaint(window, bp_far(PAINT_AT));
      break;
    }
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(CLIENT_AT));
      FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
      break;
    case WM_INITDIALOG:
      CALL(window_place, window, DS_DIALOG_PLACE, 1);
      GetClientRect(window, bp_far(CLIENT_AT));
      CALL(layout_cargo_dialog, bp_near(CLIENT_AT));
      if (moves_ships()) SetWindowText(window, ds_far(game_text(SHIPS_TITLE)));
      teach_next_step();
      break;
    case WM_COMMAND:
      if (wParam == IDOK || wParam == IDCANCEL) {
        CALL(window_place, window, DS_DIALOG_PLACE, 0);
        EndDialog(window, wParam == IDOK);
        teach_next_step();
      } else if (wParam == HELP_BUTTON) {
        open_transfer_help(window);
      } else {
        handled = 0;
      }
      break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: handled = CALL16(cargo_dialog_click, window, ARG32(lParam), wParam); break;
    default: handled = 0; break;
  }
  FRAME_LEAVE();
  return handled;
}

/* ---- The mouse in the transfer dialog ----------------------------------------------------------------------------------------------------- */

enum { CLICK_FRAME = 68, BUTTON_AT = -68, HIT_AT = -44, CLICK_CLIENT_AT = -30, MOUSE_AT = -18 };

/* How much of this cargo the side can hold. */
static int32_t side_capacity(uint16_t side, uint16_t cargo) {
  if (side == 1 && cargo_side(1)->kind == KIND_PACKET) return packet_capacity(&cargo_side(1)->packet);
  return (int32_t)CALL(fleet_capacity, ARG32(ds_far(record_of_side(side))), cargo == CARGO_FUEL ? HOLDS_FUEL : HOLDS_CARGO);
}
/* change_cargo for a side of the dialog. */
static int32_t change_side(uint16_t side, uint16_t cargo, int32_t change) {
  const struct CargoSide *s = cargo_side(side);
  return (int32_t)CALL(change_cargo, s->kind, s->id, cargo, ARG32(change), record_of_side(side));
}
/* Move cargo so that the amount of a side changes by this much, and show it. */
static void change_and_draw(uint16_t window, uint16_t dc, uint16_t side, uint16_t cargo, int32_t change) {
  int32_t to_left = side == 0 ? change : sub32(0, change);
  if (CALL(move_between_sides, cargo, ARG32(to_left)) != 0) CALL(draw_cargo_dialog, window, dc, bp_near(CLICK_CLIENT_AT), cargo);
}

/* The gauge follows the mouse while its button is down. */
static void drag_gauge(uint16_t window, uint16_t side, uint16_t cargo) {
  const struct CargoSpot *hit = &BP_LOCAL(struct CargoSpot, HIT_AT);
  const PointUA *mouse = &BP_LOCAL(PointUA, MOUSE_AT);
  SetCapture(window);
  int16_t last_x = -1, last_y = -1;
  while (CALL16(left_button_down, bp_near(MOUSE_AT)) != 0) {
    if (mouse->x == last_x && mouse->y == last_y) continue;
    last_x = mouse->x;
    last_y = mouse->y;
    int32_t capacity = side_capacity(side, cargo);
    int16_t width = (int16_t)(hit->place.right - hit->place.left - 2), along = (int16_t)(mouse->x - hit->place.left);
    int32_t wanted = idiv32(mul32(along, capacity), width);
    change_and_draw(window, 0, side, cargo, sub32(wanted, change_side(side, cargo, 0)));
  }
  ReleaseCapture();
}

/* Move up to `step` ships of a design to this side. The most a fleet has of one design is 32766; when the step would lead over it, one ship moves. */
static bool take_ships(uint16_t side, uint16_t design, int16_t step) {
  uint16_ua *mine = &cargo_side(side)->fleet.ship_count[design], *others = &cargo_side(other_side(side))->fleet.ship_count[design];
  int16_t moved = (int16_t)*others <= step ? (int16_t)*others : step;
  if (moved == 0) return false;
  if ((int16_t)*mine >= (int16_t)(MOST_SHIPS - moved)) moved = 1;
  *mine = (uint16_t)(*mine + moved);
  *others = (uint16_t)(*others - moved);
  return true;
}

/* The button moves 1, with the shift key 10, with the control key 100, with both 1000, again and again while it is held down. */
static void hold_button(uint16_t window, uint16_t keys, uint16_t line, uint16_t side, uint16_t what) {
  enum { REPEAT_AFTER = 80 };
  CALL(init_button, bp_near(BUTTON_AT), window, 0, bp_near(HIT_AT), BP_LOCAL(struct CargoSpot, HIT_AT).face, REPEAT_AFTER, 0, 0, 0);
  bool shift = (keys & MK_SHIFT) != 0;
  int16_t step = (keys & MK_CONTROL) != 0 ? (shift ? 1000 : 100) : shift ? 10 : 1;
  const struct PushButton *button = &BP_LOCAL(struct PushButton, BUTTON_AT);
  while (CALL16(track_button, bp_near(BUTTON_AT)) != 0) {
    if (!moves_ships()) {
      if (what < CARGO_AMOUNTS) change_and_draw(window, button->dc, side, what, step);
    } else if (take_ships(side, what, step)) {
      CALL(draw_cargo_dialog, window, button->dc, bp_near(CLICK_CLIENT_AT), line);
    }
  }
}

/* May the player drag this gauge? Fuel and colonists do not go into a packet; otherwise the thing must be theirs. */
static bool can_drag(uint16_t side, uint16_t cargo) {
  if (cargo > CARGO_FUEL) return false;
  if (cargo_side(1)->kind == KIND_PACKET) {
    if (cargo == CARGO_FUEL || cargo == CARGO_COLONISTS) return false;
    return true;
  }
  return cargo_side(side)->fleet.owner == g_current_player;
}

/* cargo_dialog_click: the left mouse button went down in the transfer dialog: on a button or on a gauge.
 * Tag: 10:0x36e2 FUN_1048_36e2, FAR CDECL (window, x, y, keys: MK_* bits); AX = 1 when something was hit. */
DECOMP(10, 0x36e2, cargo_dialog_click, FAR_CDECL)
uint16_t cargo_dialog_click(uint16_t window, int16_t x, int16_t y, uint16_t keys)
{
  FRAME_ENTER_REGS(CLICK_FRAME, 2);
  GetClientRect(window, bp_far(CLICK_CLIENT_AT));
  PointUA *mouse = &BP_LOCAL(PointUA, MOUSE_AT);
  mouse->x = x;
  mouse->y = y;
  int16_t n = 0, count = (int16_t)g_cargo_spot_count;
  for (; n < count; n++) {
    if ((cargo_spot((uint16_t)n)->face & BUTTON_DISABLED) != 0) continue;
    if (PtInRect(ds_far(cargo_spot_at((uint16_t)n)), BP_LOCAL(uint32_ua, MOUSE_AT)) != 0) break;
  }
  if (n == count) {
    FRAME_LEAVE();
    return 0;
  }
  struct CargoSpot *hit = &BP_LOCAL(struct CargoSpot, HIT_AT);
  *hit = *cargo_spot((uint16_t)n);
  uint16_t what = hit->what & GAUGE_KIND_MASK, side = side_of_spot(hit);
  if ((hit->flags & SPOT_IS_BUTTON) != 0) hold_button(window, keys, (uint16_t)(n / 2), side, what);
  else if (can_drag(side, what)) drag_gauge(window, side, what);
  CALL(update_cargo_buttons);
  CALL(draw_cargo_dialog, window, 0, bp_near(CLICK_CLIENT_AT), DRAW_BUTTONS);
  FRAME_LEAVE();
  return 1;
}

/* ---- Amounts of cargo --------------------------------------------------------------------------------------------------------------------- */

/* fleet_cargo_room: how much more cargo the ships of a fleet can take.
 * Tag: 10:0x3a80 FUN_1048_3a80, FAR CDECL (fleet: far pointer); DX:AX = kT. */
DECOMP(10, 0x3a80, fleet_cargo_room, FAR_CDECL)
uint32_t fleet_cargo_room(uint32_t fleet)
{
  enum { FRAME = 4, LOADED_AT = -4, KINDS = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_ua *loaded = &BP_LOCAL(uint32_ua, LOADED_AT);
  *loaded = 0;
  for (uint16_t n = 0; n < KINDS; n++) *loaded += fleet_at(fleet)->cargo[n];
  uint32_t capacity = CALL(fleet_capacity, ARG32(fleet), HOLDS_CARGO);
  uint32_t room = capacity - *loaded;
  FRAME_LEAVE();
  return room;
}

/* fleet_fuel_room: how much more fuel the ships of a fleet can take.
 * Tag: 10:0x3ac6 FUN_1048_3ac6, FAR CDECL (fleet: far pointer); DX:AX = mg. */
DECOMP(10, 0x3ac6, fleet_fuel_room, FAR_CDECL)
uint32_t fleet_fuel_room(uint32_t fleet)
{
  enum { FRAME = 0 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t capacity = CALL(fleet_capacity, ARG32(fleet), HOLDS_FUEL);
  uint32_t room = capacity - fleet_at(fleet)->fuel;
  FRAME_LEAVE();
  return room;
}

/* A change that would lead below zero takes only what is there. */
static int32_t no_more_than_there(int32_t amount, int32_t change) { return add32(amount, change) < 0 ? sub32(0, amount) : change; }

static int32_t change_packet(struct MapObject *packet, uint16_t cargo, int32_t change) {
  change = no_more_than_there(packet->minerals[cargo], change);
  int32_t room = packet_capacity(packet);
  for (uint16_t n = 0; n < MINERAL_COUNT; n++) room -= packet->minerals[n];
  if (change > room) change = room;
  packet->minerals[cargo] = (int16_t)(packet->minerals[cargo] + change);
  return change;
}

/* The amount in the record of a fleet; the fuel stands behind the four kinds of cargo. */
static int32_ua *fleet_amount(uint16_t record, uint16_t cargo) {
  return &NEAR_AT(int32_ua, (uint16_t)(record + offsetof(struct Fleet, cargo) + cargo * sizeof(int32_t)));
}

static int32_t change_fleet(uint16_t record, uint16_t cargo, int32_t change) {
  int32_ua *amount = fleet_amount(record, cargo);
  change = no_more_than_there(*amount, change);
  if (cargo == CARGO_COLONISTS && NEAR_AT(struct Fleet, record).version != FULL_REPORT) change = 0; /* they do not go to fleets of others */
  int32_t room = (int32_t)(cargo == CARGO_FUEL ? CALL(fleet_fuel_room, ARG32(ds_far(record))) : CALL(fleet_cargo_room, ARG32(ds_far(record))));
  if (change > room) change = room;
  *amount = add32(*amount, change);
  return change;
}

static int32_t change_planet(struct Planet *planet, uint16_t cargo, int32_t change) {
  change = no_more_than_there((int32_t)planet->surface_cargo[cargo], change);
  planet->surface_cargo[cargo] += (uint32_t)change;
  return change;
}

/* change_cargo: ask for an amount of cargo of a thing, or change it as far as the thing can give or take.
 * Tag: 10:0x3aec FUN_1048_3aec, FAR CDECL (kind: KIND_*, id, cargo: CARGO_*, change: 0 = ask, dword, record: near pointer, or 0: the record is loaded
 * and, when it changed, written back); DX:AX = the amount, or the change that was made. Planets have no fuel, packets only minerals; space takes
 * everything. A cargo above 4 changes nothing and the answer is the asked change. */
DECOMP(10, 0x3aec, change_cargo, FAR_CDECL)
int32_t change_cargo(uint16_t kind, uint16_t id, int16_t cargo, int32_t change, uint16_t record)
{
  enum { FRAME = 144, RECORD_AT = -134 };
  FRAME_ENTER_REGS(FRAME, 2);
  bool is_own = record == 0, on_ground = kind == KIND_PLANET || kind == KIND_SPACE;
  uint16_t io = 0;
  if (is_own) {
    record = bp_near(RECORD_AT);
    io = bp_near(RECORD_AT);
    if (kind == KIND_PACKET) CALL(map_object_record_io, id, io);
    else if (kind == KIND_PLANET) CALL(planet_record_io, id, io);
    else if (kind == KIND_SPACE) memset(LINN(io), 0, sizeof(struct Planet));
    else CALL(fleet_record_io, id, io);
  }
  bool has_none = kind == KIND_PACKET ? cargo >= MINERAL_COUNT : on_ground && cargo == CARGO_FUEL;
  bool asks = change == 0 && cargo <= CARGO_FUEL;
  int32_t answer = change;
  if (has_none) {
    answer = 0;
  } else if (kind == KIND_PACKET) {
    struct MapObject *packet = &NEAR_AT(struct MapObject, record);
    answer = asks ? packet->minerals[cargo] : change_packet(packet, (uint16_t)cargo, change);
  } else if (cargo <= CARGO_FUEL) {
    if (on_ground) {
      struct Planet *planet = &NEAR_AT(struct Planet, record);
      answer = asks ? (int32_t)planet->surface_cargo[cargo] : change_planet(planet, (uint16_t)cargo, change);
    } else {
      answer = asks ? *fleet_amount(record, (uint16_t)cargo) : change_fleet(record, (uint16_t)cargo, change);
    }
  }
  if (is_own && !has_none && !asks && answer != 0) {
    if (kind == KIND_PACKET) CALL(map_object_record_io, NOBODY, io);
    else if (kind == KIND_PLANET) CALL(planet_record_io, NOBODY, io);
    else if (kind != KIND_SPACE) CALL(fleet_record_io, NOBODY, io);
  }
  FRAME_LEAVE();
  return answer;
}

/* move_between_sides: move cargo from one side of the transfer dialog to the other, as much as there is and as fits.
 * Tag: 10:0x3dc8 FUN_1048_3dc8, FAR CDECL (cargo: CARGO_*, amount: dword, above 0 = to the left); DX:AX = the amount that was moved. */
DECOMP(10, 0x3dc8, move_between_sides, FAR_CDECL)
int32_t move_between_sides(uint16_t cargo, int32_t amount)
{
  enum { FRAME = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  int32_t moved = 0;
  if (amount != 0) {
    uint16_t giver = amount > 0;
    if (amount < 0) amount = sub32(0, amount);
    int32_t there = change_side(giver, cargo, 0);
    if (there < amount) amount = there;
    if (amount != 0) moved = change_side(other_side(giver), cargo, amount);
    if (moved != 0) change_side(giver, cargo, sub32(0, moved));
  }
  FRAME_LEAVE();
  return moved;
}

/* Can the button that moves this to a side do anything? */
static bool can_receive(uint16_t side, uint16_t what) {
  const struct CargoSide *taker = cargo_side(side);
  if (moves_ships()) return taker->fleet.ship_count[what] != MOST_SHIPS && cargo_side(other_side(side))->fleet.ship_count[what] != 0;
  if (change_side(other_side(side), what, 0) == 0) return false;
  if (taker->kind == KIND_PLANET) return what != CARGO_FUEL;
  if (taker->kind != KIND_FLEET) return true;
  uint32_t fleet = ds_far(record_of_side(side));
  return (what == CARGO_FUEL ? CALL(fleet_fuel_room, ARG32(fleet)) : CALL(fleet_cargo_room, ARG32(fleet))) != 0;
}

/* update_cargo_buttons: switch the buttons of the transfer dialog on or off.
 * Tag: 10:0x3ea0 FUN_1048_3ea0, FAR CDECL (); no result. */
DECOMP(10, 0x3ea0, update_cargo_buttons, FAR_CDECL)
void update_cargo_buttons(void)
{
  enum { FRAME = 14 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (int16_t n = 0; n < (int16_t)g_cargo_spot_count; n++) {
    struct CargoSpot *spot = cargo_spot((uint16_t)n);
    if ((spot->flags & SPOT_IS_BUTTON) == 0 || (!moves_ships() && (int16_t)spot->what > CARGO_FUEL)) continue;
    bool enabled = can_receive(side_of_spot(spot), spot->what);
    spot->face = (uint16_t)(enabled ? spot->face & ~BUTTON_DISABLED : spot->face | BUTTON_DISABLED);
  }
  FRAME_LEAVE();
}

/* ---- Layout and drawing of the transfer dialog --------------------------------------------------------------------------------------------- */

/* draw_cargo_dialog: draw the transfer dialog or a part of it.
 * Tag: 10:0x3fe8 FUN_1048_3fe8, FAR CDECL (window, dc or 0, client rectangle: near pointer, which: a line, DRAW_EVERYTHING or DRAW_BUTTONS); no
 * result. */
DECOMP(10, 0x3fe8, draw_cargo_dialog, FAR_CDECL)
void draw_cargo_dialog(uint16_t window, uint16_t dc, uint16_t client_at, int16_t which)
{
  enum { FRAME = 26, PLACES_AT = -22 };
  FRAME_ENTER_REGS(FRAME, 2);
  bool own_dc = dc == 0;
  if (own_dc) dc = GetDC(window);
  const RectUA *client = &NEAR_AT(RectUA, client_at);
  if (which < 0) {
    PatBlt(dc, (int16_t)(client->right >> 1), 0, 1, client->bottom, BLACKNESS);
    for (int16_t n = 0; n < (int16_t)g_cargo_spot_count; n++) {
      const struct CargoSpot *spot = cargo_spot((uint16_t)n);
      if ((spot->flags & SPOT_IS_BUTTON) != 0) CALL(draw_button, dc, cargo_spot_at((uint16_t)n), spot->face, 0, 0);
    }
  }
  if (which != DRAW_BUTTONS) {
    CALL(place_cargo_sides, client_at, bp_near(PLACES_AT), bp_near(PLACES_AT + 8));
    for (uint16_t side = 0; side < SIDES; side++) {
      uint16_t place = (uint16_t)(bp_near(PLACES_AT) + side * sizeof(RectUA)), kind = cargo_side(side)->kind;
      if (moves_ships()) CALL(draw_ships_side, dc, place, record_of_side(side), which);
      else if (kind == KIND_FLEET) CALL(draw_fleet_side, dc, place, record_of_side(side), which);
      else if (kind == KIND_PLANET || kind == KIND_SPACE) CALL(draw_planet_side, dc, place, record_of_side(side), which);
      else if (kind == KIND_PACKET) CALL(draw_packet_side, dc, place, record_of_side(side), which);
    }
  }
  if (own_dc) ReleaseDC(window, dc);
  FRAME_LEAVE();
}

/* place_cargo_sides: where the two sides of the transfer dialog are: its halves without a margin, which is wider at the line with the buttons.
 * Tag: 10:0x4124 FUN_1048_4124, FAR CDECL (client rectangle, left: out, right: out, near pointers to rectangles); no result. */
DECOMP(10, 0x4124, place_cargo_sides, FAR_CDECL)
void place_cargo_sides(uint16_t client_at, uint16_t left_at, uint16_t right_at)
{
  enum { FRAME = 0, MARGIN = 7 };
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *client = &NEAR_AT(RectUA, client_at);
  SetRect(ds_far(left_at), 0, 0, (int16_t)(client->right >> 1), client->bottom);
  CALL(inflate_rect, left_at, -MARGIN - g_text_line_height, -SIDE_MARGIN);
  RectUA *left = &NEAR_AT(RectUA, left_at), *right = &NEAR_AT(RectUA, right_at);
  left->left = (int16_t)(left->left - g_text_line_height - 1);
  SetRect(ds_far(right_at), (int16_t)(client->right >> 1), 0, client->right, client->bottom);
  CALL(inflate_rect, right_at, -MARGIN - g_text_line_height, -SIDE_MARGIN);
  right->right = (int16_t)(right->right + g_text_line_height + 1);
  FRAME_LEAVE();
}

enum { LAYOUT_FRAME = 50, GAUGE_PLACE_AT = -50, RIGHT_PLACE_AT = -34, LEFT_PLACE_AT = -42, SPOT_PLACE_AT = -26, FUEL_ROWS_UP = 6 };

/* Fill the next record of g_cargo_spots from the rectangle at SPOT_PLACE_AT. The other bits of the flags are not cleared. */
static struct CargoSpot *add_spot(uint16_t *count, uint16_t face, uint16_t what, uint16_t side, uint16_t is_button) {
  struct CargoSpot *spot = cargo_spot((*count)++);
  spot->place = BP_LOCAL(RectUA, SPOT_PLACE_AT);
  spot->face = face;
  spot->what = what;
  spot->flags = (uint16_t)((spot->flags & ~(SPOT_SIDE_MASK | SPOT_IS_BUTTON)) | side << SPOT_SIDE_SHIFT | is_button);
  return spot;
}

/* Two arrows for each line, in the middle of the dialog. The fuel is above the cargo. A packet takes only minerals. */
static void add_buttons(uint16_t *count, int16_t middle) {
  enum { FIRST_Y = 10, GONE = -100 };
  bool has_packet = cargo_side(1)->kind == KIND_PACKET, ships = moves_ships();
  int16_t y = (int16_t)(g_text_line_height + FIRST_Y), rows = ships ? (int16_t)g_listed_design_count : CARGO_AMOUNTS, line = (int16_t)g_text_line_height;
  if (!ships) y = (int16_t)(y + 2 * row_height());
  for (int16_t row = 0; row < rows; row++) {
    if (row == CARGO_FUEL && !ships) y = (int16_t)(y - FUEL_ROWS_UP * row_height());
    SetRect(bp_far(SPOT_PLACE_AT), (int16_t)(middle - line - 2), y, (int16_t)(middle + 1), (int16_t)(y + line + 3));
    for (uint16_t side = 0; side < SIDES; side++) {
      bool useless = has_packet && row >= CARGO_FUEL;
      uint16_t what = ships ? listed_design((uint16_t)row) : (uint16_t)row;
      struct CargoSpot *spot = add_spot(count, side == 0 ? BUTTON_LEFT : BUTTON_RIGHT, what, side, !useless);
      if (useless) spot->place.bottom = GONE;
      CALL(offset_rect, bp_near(SPOT_PLACE_AT), line + 2, 0);
    }
    y = (int16_t)(y + row_height());
  }
}

/* The gauges of a side, which the mouse can drag. */
static void add_gauges(uint16_t *count, uint16_t side) {
  enum { BEFORE_GAUGE = 10 };
  const RectUA *place = &BP_LOCAL(RectUA, GAUGE_PLACE_AT);
  SetRect(bp_far(SPOT_PLACE_AT), (int16_t)(place->left + CAPTIONS_END + BEFORE_GAUGE), (int16_t)(place->top + row_height()),
          (int16_t)(place->right - SIDE_MARGIN), (int16_t)(place->top + 2 * (g_text_line_height + 3)));
  for (uint16_t cargo = 0; cargo < CARGO_AMOUNTS; cargo++) {
    if (cargo == 0) CALL(offset_rect, bp_near(SPOT_PLACE_AT), 0, 2 * row_height());
    else if (cargo == CARGO_FUEL) CALL(offset_rect, bp_near(SPOT_PLACE_AT), 0, -FUEL_ROWS_UP * row_height());
    add_spot(count, 0, cargo + GAUGE_OF, side, 0);
    CALL(offset_rect, bp_near(SPOT_PLACE_AT), 0, row_height());
  }
}

/* layout_cargo_dialog: give the buttons and gauges of the transfer dialog their places.
 * Tag: 10:0x4196 FUN_1048_4196, FAR CDECL (client rectangle: near pointer); AX = 1. Planets have no gauges. */
DECOMP(10, 0x4196, layout_cargo_dialog, FAR_CDECL)
uint16_t layout_cargo_dialog(uint16_t client_at)
{
  FRAME_ENTER_REGS(LAYOUT_FRAME, 2);
  uint16_t count = 0;
  add_buttons(&count, (int16_t)(NEAR_AT(RectUA, client_at).right >> 1));
  CALL(place_cargo_sides, client_at, bp_near(LEFT_PLACE_AT), bp_near(RIGHT_PLACE_AT));
  for (uint16_t side = 0; side < SIDES && !moves_ships(); side++) {
    if (cargo_side(side)->kind == KIND_PLANET) continue;
    BP_LOCAL(RectUA, GAUGE_PLACE_AT) = side == 0 ? BP_LOCAL(RectUA, LEFT_PLACE_AT) : BP_LOCAL(RectUA, RIGHT_PLACE_AT);
    add_gauges(&count, side);
  }
  g_cargo_spot_count = count;
  CALL(update_cargo_buttons);
  FRAME_LEAVE();
  return 1;
}

/* The two frames of a side, around it and around its title, and the colours for what follows. The result is the bottom of the title. The rectangle
 * in the frame of the caller becomes that of the title. */
static int16_t begin_side(uint16_t dc, int16_t rect_at, int16_t which) {
  SetTextColor(dc, button_text_color());
  SetBkColor(dc, g_color_btnface);
  use_bold(dc);
  if (which == DRAW_EVERYTHING) CALL(draw_edge, dc, bp_near(rect_at), 0);
  CALL(inflate_rect, bp_near(rect_at), -1, -1);
  RectUA *rect = &BP_LOCAL(RectUA, rect_at);
  rect->bottom = (int16_t)(rect->top + g_text_line_height + 2);
  if (which == DRAW_EVERYTHING) CALL(draw_edge, dc, bp_near(rect_at), 0);
  return rect->bottom;
}
/* A copy of the rectangle of a side that is as high as it is wide. */
static void copy_as_square(int16_t rect_at, const RectUA *place) {
  BP_LOCAL(RectUA, rect_at) = (RectUA){place->left, place->top, place->right, (int16_t)(place->top - place->left + place->right)};
}
static void draw_caption(uint16_t dc, int16_t x, int16_t y, uint16_t number) {
  uint16_t text = game_text(number);
  CALL(draw_text_right, dc, x + CAPTIONS_END, y, text, 0, 0);
}
/* An amount in a box, which is pressed in when it was asked for alone. */
static void draw_boxed_amount(uint16_t dc, uint16_t box, int16_t right, int16_t y, uint16_t format, uint32_t amount, bool pressed) {
  CALL(draw_edge, dc, box, pressed);
  uint16_t length = print_long_value(format, amount);
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, 0);
}
/* The game asks for the name with the length 0 of the drawing call on the stack already, and the name's format gets addresses in the stack. */
static void draw_fleet_title(uint16_t dc, int16_t rect_at, uint16_t id) {
  push16(0);
  uint16_t title = CALL16(fleet_description, id);
  drop_words(1);
  CALL(draw_text_in_rect, dc, bp_near(rect_at), title, 0);
}
static void next_row(int16_t rect_at) { CALL(offset_rect, bp_near(rect_at), 0, row_height()); }

/* draw_packet_side: a mineral packet in the transfer dialog.
 * Tag: 10:0x44f2 FUN_1048_44f2, FAR CDECL (dc, place: near pointer to a rectangle, packet: near pointer to a MapObject, which); no result. */
DECOMP(10, 0x44f2, draw_packet_side, FAR_CDECL)
void draw_packet_side(uint16_t dc, uint16_t place_at, uint16_t packet, int16_t which)
{
  enum { FRAME = 22, TITLE_AT = -14, GAUGE_AT = -22, TOTAL_CAPTION = 430, TOTAL_GAUGE = 5 };
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *place = &NEAR_AT(RectUA, place_at);
  copy_as_square(TITLE_AT, place);
  int16_t bottom = begin_side(dc, TITLE_AT, which);
  if (which == DRAW_EVERYTHING) {
    push16(0); /* as in draw_fleet_title */
    uint16_t title = CALL16(map_object_description, NEAR_AT(struct MapObject, packet).id_kind);
    drop_words(1);
    CALL(draw_text_in_rect, dc, bp_near(TITLE_AT), title, 0);
  }
  int16_t left = (int16_t)(place->left + SIDE_MARGIN), right = (int16_t)(place->right - SIDE_MARGIN), y = (int16_t)(bottom + 3 + row_height());
  if (which == DRAW_EVERYTHING) {
    use_bold(dc);
    for (uint16_t row = 0; row <= MINERAL_COUNT; row++)
      draw_caption(dc, left, (int16_t)(y + row * row_height()), row == 0 ? TOTAL_CAPTION : FIRST_CARGO_CAPTION + row - 1);
  }
  if (which != CARGO_FUEL && which != CARGO_COLONISTS) {
    SetRect(bp_far(GAUGE_AT), (int16_t)(left + VALUES_START), y, right, (int16_t)(y + g_text_line_height));
    CALL(draw_packet_gauge, dc, bp_near(GAUGE_AT), ARG32(ds_far(packet)), TOTAL_GAUGE);
    for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
      next_row(GAUGE_AT);
      if (is_asked(which, mineral)) CALL(draw_packet_gauge, dc, bp_near(GAUGE_AT), ARG32(ds_far(packet)), mineral);
      if (which == (int16_t)mineral) break;
    }
  }
  FRAME_LEAVE();
}

/* The fuel and cargo of a fleet of another player: numbers, because what it can hold is not known. */
static void draw_foreign_amounts(uint16_t dc, int16_t box_at, int16_t x, int16_t y, const struct Fleet *fleet, int16_t which) {
  enum { KILOTONS = 875, FUEL_AMOUNT = 876, ROWS = 6, TOTAL_ROW = 1 };
  int16_t right = (int16_t)(x + g_text_width_8_chars);
  SetRect(bp_far(box_at), (int16_t)(x - 2), (int16_t)(y - 1), (int16_t)(right + 2), (int16_t)(y + g_text_line_height + 1));
  for (uint16_t row = 0; row < ROWS; row++) {
    uint16_t cargo = row == 0 ? CARGO_FUEL : (uint16_t)(row - TOTAL_ROW - 1);
    if (row != TOTAL_ROW && is_asked(which, cargo)) {
      uint32_t amount = cargo == CARGO_FUEL ? fleet->fuel : fleet->cargo[cargo];
      draw_boxed_amount(dc, bp_near(box_at), right, y, cargo == CARGO_FUEL ? FUEL_AMOUNT : KILOTONS, amount, which == (int16_t)cargo);
    }
    next_row(box_at);
    y = (int16_t)(y + row_height());
  }
}

/* The gauges of a fleet of the player: the fuel, all cargo, and each kind of cargo. */
static void draw_own_gauges(uint16_t dc, int16_t gauge_at, uint32_t fleet, int16_t which) {
  if (is_asked(which, CARGO_FUEL)) CALL(draw_cargo_gauge, dc, bp_near(gauge_at), ARG32(fleet), GAUGE_FUEL);
  if (which == CARGO_FUEL) return;
  next_row(gauge_at);
  CALL(draw_cargo_gauge, dc, bp_near(gauge_at), ARG32(fleet), GAUGE_CARGO);
  for (uint16_t cargo = 0; cargo <= CARGO_COLONISTS; cargo++) {
    next_row(gauge_at);
    if (is_asked(which, cargo)) CALL(draw_cargo_gauge, dc, bp_near(gauge_at), ARG32(fleet), cargo);
    if (which == (int16_t)cargo) return;
  }
}

/* draw_fleet_side: a fleet in the transfer dialog, when cargo is moved.
 * Tag: 10:0x46b0 FUN_1048_46b0, FAR CDECL (dc, place: near pointer to a rectangle, fleet: near pointer, which: a CARGO_* kind or
 * DRAW_EVERYTHING); no result. */
DECOMP(10, 0x46b0, draw_fleet_side, FAR_CDECL)
void draw_fleet_side(uint16_t dc, uint16_t place_at, uint16_t fleet_near, int16_t which)
{
  enum { FRAME = 150, FLEET_AT = -150, GAUGE_AT = -26, TITLE_AT = -18, CAPTIONS = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = &BP_LOCAL(struct Fleet, FLEET_AT);
  *fleet = NEAR_AT(struct Fleet, fleet_near);
  const RectUA *place = &NEAR_AT(RectUA, place_at);
  copy_as_square(TITLE_AT, place);
  int16_t y = (int16_t)(begin_side(dc, TITLE_AT, which) + 3), left = (int16_t)(place->left + SIDE_MARGIN), values = (int16_t)(left + VALUES_START);
  if (which == DRAW_EVERYTHING) {
    draw_fleet_title(dc, TITLE_AT, fleet->id);
    use_bold(dc);
    for (uint16_t row = 0; row < CAPTIONS; row++) draw_caption(dc, left, (int16_t)(y + row * row_height()), FIRST_CAPTION + row);
  }
  if (fleet->owner != g_current_player) {
    draw_foreign_amounts(dc, TITLE_AT, values, y, fleet, which);
  } else {
    SetRect(bp_far(GAUGE_AT), values, y, (int16_t)(place->right - SIDE_MARGIN), (int16_t)(y + g_text_line_height));
    draw_own_gauges(dc, GAUGE_AT, bp_far(FLEET_AT), which);
  }
  FRAME_LEAVE();
}

/* draw_ships_side: a fleet in the transfer dialog, when ships are moved: how many it has of each listed design.
 * Tag: 10:0x49d6 FUN_1048_49d6, FAR CDECL (dc, place: near pointer to a rectangle, fleet: near pointer, which: a line of the list or
 * DRAW_EVERYTHING); no result. */
DECOMP(10, 0x49d6, draw_ships_side, FAR_CDECL)
void draw_ships_side(uint16_t dc, uint16_t place_at, uint16_t fleet_near, int16_t which)
{
  enum { FRAME = 140, RECT_AT = -16, BEFORE_NUMBER = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = &NEAR_AT(struct Fleet, fleet_near);
  const RectUA *place = &NEAR_AT(RectUA, place_at);
  BP_LOCAL(RectUA, RECT_AT) = *place;
  int16_t y = (int16_t)(begin_side(dc, RECT_AT, which) + 3), width = (int16_t)g_text_width_8_chars, left = (int16_t)(place->right - width - 6);
  if (which == DRAW_EVERYTHING) {
    draw_fleet_title(dc, RECT_AT, fleet->id);
    use_bold(dc);
    for (int16_t row = 0; row < (int16_t)g_listed_design_count; row++) {
      uint16_t name = (uint16_t)(DS_DEFAULT_SHIP_DESIGNS + listed_design((uint16_t)row) * sizeof(struct ShipDesign) + offsetof(struct ShipDesign, name));
      CALL(draw_text_right, dc, left - BEFORE_NUMBER, y + row * row_height(), name, 0, 0);
    }
  }
  SetRect(bp_far(RECT_AT), (int16_t)(left - 2), (int16_t)(y - 1), (int16_t)(left + width + 2), (int16_t)(y + g_text_line_height + 1));
  for (int16_t row = 0; row < (int16_t)g_listed_design_count; row++) {
    if (is_asked(which, (uint16_t)row)) {
      CALL(draw_edge, dc, bp_near(RECT_AT), which == row);
      int16_t length = print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, fleet->ship_count[listed_design((uint16_t)row)]);
      CALL(draw_text_right, dc, left + width, y, DS_TEXT_BUFFER, length, 0);
      if (which == row) break;
    }
    next_row(RECT_AT);
    y = (int16_t)(y + row_height());
  }
  FRAME_LEAVE();
}

/* draw_planet_side: a planet, or open space, in the transfer dialog.
 * Tag: 10:0x4bda FUN_1048_4bda, FAR CDECL (dc, place: near pointer to a rectangle, planet: near pointer, which: a CARGO_* kind or
 * DRAW_EVERYTHING); no result. */
DECOMP(10, 0x4bda, draw_planet_side, FAR_CDECL)
void draw_planet_side(uint16_t dc, uint16_t place_at, uint16_t planet_near, int16_t which)
{
  enum { FRAME = 74, RECT_AT = -18, SPACE_TITLE = 849, KILOTONS = 875, KINDS = 4, FIRST_ROW = 2, EXTRA_WIDTH = 12 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = &NEAR_AT(struct Planet, planet_near);
  const RectUA *place = &NEAR_AT(RectUA, place_at);
  copy_as_square(RECT_AT, place);
  int16_t y = (int16_t)(begin_side(dc, RECT_AT, which) + 3), left = (int16_t)(place->left + SIDE_MARGIN);
  if (which == DRAW_EVERYTHING) {
    uint16_t title = planet->id != NOBODY ? CALL16(table_string_text, planet->id) : game_text(SPACE_TITLE);
    CALL(draw_text_in_rect, dc, bp_near(RECT_AT), title, 0);
    use_bold(dc);
    for (uint16_t row = 0; row < KINDS; row++) draw_caption(dc, left, (int16_t)(y + (row + FIRST_ROW) * row_height()), FIRST_CARGO_CAPTION + row);
  }
  int16_t values = (int16_t)(left + VALUES_START), right = (int16_t)(values + g_text_width_8_chars + EXTRA_WIDTH);
  SetRect(bp_far(RECT_AT), (int16_t)(values - 2), (int16_t)(y - 1), (int16_t)(right + 2), (int16_t)(y + g_text_line_height + 1));
  y = (int16_t)(y + FIRST_ROW * row_height());
  CALL(offset_rect, bp_near(RECT_AT), 0, FIRST_ROW * row_height());
  for (uint16_t cargo = 0; cargo < KINDS; cargo++) {
    if (is_asked(which, cargo)) draw_boxed_amount(dc, bp_near(RECT_AT), right, y, KILOTONS, planet->surface_cargo[cargo], which == (int16_t)cargo);
    if (which == (int16_t)cargo) break;
    next_row(RECT_AT);
    y = (int16_t)(y + row_height());
  }
  FRAME_LEAVE();
}

/* ---- The mouse in the pane ----------------------------------------------------------------------------------------------------------------- */

#pragma pack(push, 1)
/* A ready-made set of transport orders, which the menu of the blue diamond offers. */
struct ZipOrderSet {
  uint16_t orders[5]; /* as Waypoint.cargo_orders */
  uint8_t name[13];
  uint8_t in_use;
};
#pragma pack(pop)
_Static_assert(sizeof(struct ZipOrderSet) == 24, "24 bytes at DS:0x5448, 16:0x0000");
enum { DS_ZIP_ORDER_SETS = 21576, ZIP_ORDER_SETS = 4, FIXED_ORDER_SETS = 4, CARGO_KINDS = 5 };
/* The frame of fleet_pane_mouse and the places in it. */
enum {
  MOUSE_FRAME = 746, POINT_AT = 6, OTHER_THING_AT = -342, OTHER_FLEET_AT = -338, OLD_SETS_AT = -214, LABELS_AT = -32, SEPARATOR_AT = -10,
  TARGETS_AT = -742, TARGETS_MOST = 100, HERE_AT = -62, TWO_DRIVERS_AT = -34
};
/* A gauge that is dragged with the mouse. */
struct GaugeDrag {
  uint16_t spot, gauge;      /* the SPOT_* of the pane, and what draw_cargo_gauge shows there */
  int32_t shown, total;      /* the value now and at the right end */
  int32_t least, most;       /* the values it can take */
  int16_t driver_warp;       /* the safe speed of the mass driver */
};

static inline struct ZipOrderSet *zip_order_set(uint16_t n) {
  return &NEAR_AT(struct ZipOrderSet, (uint16_t)(DS_ZIP_ORDER_SETS + n * sizeof(struct ZipOrderSet)));
}
static inline struct Waypoint *selected_waypoint(void) { return current_waypoint((int16_t)g_selected_waypoint_index_maybe); }
static inline bool fleet_is_shown(void) { return g_selection_kind_maybe == KIND_FLEET; }
static inline struct Fleet *other_fleet(void) { return &BP_LOCAL(struct Fleet, OTHER_FLEET_AT); }
static bool point_in_spot(uint16_t spot) { return PtInRect(ds_far(spot_at(spot)), BP_LOCAL(uint32_ua, POINT_AT)) != 0; }
static void show_help_at_point(void) { CALL(show_info_popup, g_hwnd_top_left_panel_maybe, ARG32(BP_LOCAL(uint32_ua, POINT_AT))); }

/* Change the action of a cargo order; its amount stays. */
static void set_order_action(uint16_ua *order, uint16_t action) { *order = (uint16_t)((*order & ORDER_AMOUNT_MASK) | action << ORDER_TYPE_SHIFT); }

/* The orders of one of the four fixed entries of the menu. */
static void apply_fixed_orders(struct Waypoint *waypoint, uint16_t choice) {
  enum { LOAD_OPTIMAL, UNLOAD_EVERYTHING, WAIT_FOR_MINERALS, CLEAR_ORDERS, FULL_PERCENT = 100 };
  uint16_ua *orders = (uint16_ua *)(void *)((uint8_t *)waypoint + offsetof(struct Waypoint, cargo_orders));
  if (choice == CLEAR_ORDERS) {
    for (uint16_t n = 0; n < CARGO_KINDS; n++) orders[n] = 0;
    return;
  }
  if (choice > CLEAR_ORDERS) return;
  set_order_action(&orders[CARGO_FUEL], ORDER_LOAD_DUNNAGE);
  for (uint16_t n = 0; n < MINERAL_COUNT; n++) {
    if (choice == WAIT_FOR_MINERALS) orders[n] = ORDER_WAIT_FOR_PERCENT << ORDER_TYPE_SHIFT | FULL_PERCENT;
    else set_order_action(&orders[n], choice == LOAD_OPTIMAL ? ORDER_LOAD_ALL : ORDER_UNLOAD_ALL);
  }
  set_order_action(&orders[CARGO_COLONISTS], choice == UNLOAD_EVERYTHING ? ORDER_UNLOAD_ALL : ORDER_NONE);
}

/* The dialog that edits the player's own order sets; Cancel puts the old ones back. */
static void customize_order_sets(void) {
  enum { ZIP_ORDER_DIALOG = 89, ALL_SETS = ZIP_ORDER_SETS * sizeof(struct ZipOrderSet) };
  memcpy(LIN(bp_far(OLD_SETS_AT)), LINN(DS_ZIP_ORDER_SETS), ALL_SETS);
  uint32_t proc = MakeProcInstance(FN_ZIPORDERDLG, g_app_instance);
  int16_t accepted = DialogBox(g_app_instance, MK_FP(0, ZIP_ORDER_DIALOG), g_main_window, proc);
  FreeProcInstance(proc);
  if (accepted == 0) memcpy(LINN(DS_ZIP_ORDER_SETS), LIN(bp_far(OLD_SETS_AT)), ALL_SETS);
}

/* The menu of the blue diamond in the task tile: ready-made transport orders for the selected waypoint. */
static void transport_orders_menu(void) {
  enum { DS_FIXED_NAMES = 2254, CUSTOMIZE = 1199, SEPARATOR = 0xff, NO_CHECK = 0xffff, PARTS = 256 };
  BP_LOCAL(uint16_ua, SEPARATOR_AT) = SEPARATOR;
  uint16_ua *labels = &BP_LOCAL(uint16_ua, LABELS_AT);
  uint16_t count = 0;
  for (; count < FIXED_ORDER_SETS; count++) labels[count] = NEAR_AT(uint16_ua, DS_FIXED_NAMES + 2 * count);
  labels[count++] = bp_near(SEPARATOR_AT);
  uint16_t fixed = count;
  for (uint16_t n = 0; n < ZIP_ORDER_SETS; n++)
    if (zip_order_set(n)->in_use != 0) labels[count++] = (uint16_t)(DS_ZIP_ORDER_SETS + n * sizeof(struct ZipOrderSet) + offsetof(struct ZipOrderSet, name));
  if (count > fixed) labels[count++] = bp_near(SEPARATOR_AT);
  labels[count++] = game_text(CUSTOMIZE);
  int16_t choice = CALLS(popup_menu_choose, g_hwnd_top_left_panel_maybe, ARG32(BP_LOCAL(uint32_ua, POINT_AT)), count, 0, bp_near(LABELS_AT), NO_CHECK, 1);
  if (choice == count - 1) {
    customize_order_sets();
    return;
  }
  if (choice == -1) return;
  if (choice > FIXED_ORDER_SETS) {
    uint16_t n = 0;
    for (int16_t skip = (int16_t)(choice - fixed); zip_order_set(n)->in_use == 0 || skip-- > 0;) n++;
    memcpy(selected_waypoint()->cargo_orders, zip_order_set(n)->orders, sizeof zip_order_set(n)->orders);
  } else {
    apply_fixed_orders(selected_waypoint(), (uint16_t)choice);
  }
  save_current_fleet();
  CALL(fill_task_combos, 1);
  CALL(draw_pane, 0, PARTS);
}

/* An entry of the menu of targets, as popup_menu_choose wants it: the id of the thing and what it is. */
enum { TARGET_IS_SPACE = 0x10000000, TARGET_IS_MAP_OBJECT = 0x20000000 };
#define TARGET_IS_FLEET 0x80000000u
static inline uint32_ua *target_entry(int16_t n) { return &BP_LOCAL(uint32_ua, TARGETS_AT + 4 * n); }

/* List the fleets, then the map objects at the place of the waypoint behind the planet or the empty space there. Result: the number of
 * entries; *checked becomes the entry of the fleet the waypoint aims at. */
static int16_t list_targets(const struct Waypoint *waypoint, uint16_t *checked) {
  const struct NearestHit *here = &BP_LOCAL(struct NearestHit, HERE_AT);
  *target_entry(0) = here->planet == NOBODY ? TARGET_IS_SPACE : (uint32_t)(int32_t)(int16_t)here->planet;
  *target_entry(1) = UINT32_MAX;
  int16_t count = 2;
  for (int16_t n = 0; n < (int16_t)g_fleet_count && count < TARGETS_MOST; n++) {
    uint32_t at = fleet_entry(g_fleet_table, (uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = fleet_at(at);
    if (fleet->xy != here->position || fleet->id == g_current_fleet_id) continue;
    if (waypoint_target_kind(waypoint) == WAYPOINT_TARGET_FLEET >> 8 && fleet->id == waypoint->target_id) *checked = (uint16_t)count;
    *target_entry(count++) = (uint32_t)(int32_t)(int16_t)fleet->id | TARGET_IS_FLEET;
  }
  if (count == 2) count = 1; /* no line below a single entry */
  bool line_drawn = false;
  uint16_t end = (uint16_t)(g_map_objects + g_map_object_count * sizeof(struct MapObject));
  for (uint16_t at = g_map_objects; at < end && count < TARGETS_MOST; at = (uint16_t)(at + sizeof(struct MapObject))) {
    const struct MapObject *object = FAR_REC(struct MapObject, g_map_objects_segment_maybe, at);
    if (object->xy != here->position) continue;
    if (!line_drawn) *target_entry(count++) = UINT32_MAX;
    line_drawn = true;
    if (count >= TARGETS_MOST) break;
    *target_entry(count++) = object->id_kind | (uint32_t)TARGET_IS_MAP_OBJECT;
  }
  return count;
}

/* The menu of the blue diamond in the waypoint tile: aim the selected waypoint at another thing at the same place. */
static void waypoint_target_menu(void) {
  struct Waypoint *waypoint = selected_waypoint();
  CALL(find_nearest_object, ARG32(waypoint_position(waypoint)), NEAREST_EXACT | NEAREST_ALL_KINDS, bp_near(HERE_AT));
  uint16_t kind = waypoint->flags & WAYPOINT_TARGET_MASK;
  uint16_t checked = kind == WAYPOINT_TARGET_PLANET || kind == WAYPOINT_TARGET_SPACE ? 0 : NOBODY;
  int16_t count = list_targets(waypoint, &checked);
  int16_t choice = CALLS(popup_menu_choose, g_hwnd_top_left_panel_maybe, ARG32(BP_LOCAL(uint32_ua, POINT_AT)), (uint16_t)count, bp_near(TARGETS_AT), 0, checked, 1);
  if (choice < 0) return;
  uint32_t target = *target_entry(choice);
  uint16_t id = (uint16_t)target;
  if (choice == 0 && target == TARGET_IS_SPACE) {
    kind = WAYPOINT_TARGET_SPACE;
    id = NOBODY;
  } else if ((target & TARGET_IS_MAP_OBJECT) != 0) {
    kind = WAYPOINT_TARGET_MAP_OBJECT;
  } else if ((target & TARGET_IS_FLEET) != 0) {
    kind = WAYPOINT_TARGET_FLEET;
  } else {
    kind = WAYPOINT_TARGET_PLANET;
    id = (uint16_t)*target_entry(0);
  }
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TARGET_MASK) | kind);
  waypoint->target_id = id;
  save_current_fleet();
  CALL(fill_waypoint_list);
  CALL(select_waypoint_line, g_selected_waypoint_index_maybe);
}

/* A click at the cargo gauge of the fleet: the transfer dialog with the planet or with empty space; not when a mineral packet is here. */
static void transfer_with_planet_or_space(void) {
  if (current_fleet()->planet_id != NOBODY) {
    CALL(open_cargo_dialog, g_current_fleet_id, KIND_FLEET, current_fleet()->planet_id, KIND_PLANET, 0);
    return;
  }
  uint16_t end = (uint16_t)(g_map_objects + g_map_object_count * sizeof(struct MapObject));
  for (uint16_t at = g_map_objects; at < end; at = (uint16_t)(at + sizeof(struct MapObject))) {
    const struct MapObject *object = FAR_REC(struct MapObject, g_map_objects_segment_maybe, at);
    if (map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_PACKET && object->xy == current_fleet()->xy) {
      MessageBeep(0);
      return;
    }
  }
  CALL(open_cargo_dialog, g_current_fleet_id, KIND_FLEET, NOBODY, KIND_SPACE, 0);
}

/* A click at the cargo gauge of the other thing here: the transfer dialog with it. */
static void transfer_with_picked_thing(void) {
  uint32_t line = SendMessage(g_fleets_combo, CB_GETCURSEL, 0, 0);
  if (line == UINT32_MAX) return;
  uint16_t shown = fleet_is_shown() ? g_current_fleet_id : NOBODY;
  if (CALL16(nth_object_at_goto_place_maybe, g_cursor_planet_maybe, (uint16_t)line, bp_near(OTHER_THING_AT), shown) == 0) return;
  CALL(open_cargo_dialog, g_selected_object_id_maybe, g_selection_kind_maybe, BP_LOCAL(uint16_ua, OTHER_THING_AT), BP_LOCAL(uint16_ua, OTHER_THING_AT + 2), 0);
}

/* The fuel gauge of the other fleet here moves fuel between it and the shown one. False when it is not a fleet of the player. */
static bool start_fuel_drag(struct GaugeDrag *drag) {
  bool two_fleets = fleet_is_shown();
  uint16_t place = two_fleets ? current_fleet()->planet_id : g_cursor_planet_maybe, shown = two_fleets ? g_current_fleet_id : NOBODY;
  uint16_t line = (uint16_t)SendMessage(g_fleets_combo, CB_GETCURSEL, 0, 0);
  CALL(nth_object_at_goto_place_maybe, place, line, bp_near(OTHER_THING_AT), shown);
  if (BP_LOCAL(uint16_ua, OTHER_THING_AT + 2) != KIND_FLEET || other_fleet()->owner != g_current_player) return false;
  drag->spot = SPOT_OTHER_FUEL;
  drag->gauge = GAUGE_FUEL;
  drag->total = (int32_t)CALL(fleet_capacity, ARG32(bp_far(OTHER_FLEET_AT)), HOLDS_FUEL);
  drag->shown = drag->most = (int32_t)other_fleet()->fuel;
  if (two_fleets) {
    drag->most = add32(drag->shown, (int32_t)current_fleet()->fuel);
    int32_t room = (int32_t)CALL(fleet_capacity, ARG32(ds_far(DS_CURRENT_FLEET)), HOLDS_FUEL);
    drag->least = sub32(drag->most, room);
  }
  return true;
}

enum { PACKET_WARP_SHIFT = 10, PACKET_WARP_MASK = 15360, PACKET_WARP_BASE = 4 }; /* the speed of packets in g_cursor_what_word */

/* Which gauge the mouse button went down on; false when it was none that can be dragged now. A pane without a fleet answers with nothing when it is
 * asked for a cursor over a warp gauge. */
static bool start_drag(struct GaugeDrag *drag, bool asking) {
  enum { WARPS = 11, PATROL_WARPS = 10 };
  if (point_in_spot(SPOT_WARP)) {
    if (!fleet_is_shown() && asking) return false;
    *drag = (struct GaugeDrag){.spot = SPOT_WARP, .gauge = GAUGE_WARP, .total = WARPS, .most = WARPS};
    drag->shown = (selected_waypoint()->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT;
    return true;
  }
  if (point_in_spot(SPOT_DRIVER_WARP)) {
    drag->spot = SPOT_DRIVER_WARP;
    drag->driver_warp = CALLS(planet_mass_driver_warp, ARG32(ds_far(DS_CURSOR_PLANET)), bp_near(TWO_DRIVERS_AT));
    drag->total = drag->most = (int16_t)(drag->driver_warp - 1);
    drag->least = 1;
    drag->shown = (g_cursor_what_word & PACKET_WARP_MASK) >> PACKET_WARP_SHIFT;
    return true;
  }
  if (point_in_spot(SPOT_OTHER_FUEL)) return start_fuel_drag(drag);
  if (point_in_spot(SPOT_CARGO)) {
    if (asking) return true;
    transfer_with_planet_or_space();
    return false;
  }
  if (point_in_spot(SPOT_OTHER_CARGO)) {
    if (asking) return true;
    transfer_with_picked_thing();
    return false;
  }
  if (!point_in_spot(SPOT_PATROL_WARP) || (!fleet_is_shown() && asking)) return false;
  const struct Waypoint *waypoint = selected_waypoint();
  if (waypoint_task(waypoint) != WAYPOINT_TASK_PATROL) return false;
  *drag = (struct GaugeDrag){.spot = SPOT_PATROL_WARP, .gauge = GAUGE_PATROL, .total = PATROL_WARPS, .most = PATROL_WARPS};
  drag->shown = waypoint->cargo_orders[TASK_YEARS_OR_PLAYER];
  return true;
}

/* Store the value the gauge was dragged to and draw what shows it. */
static void drag_gauge_to(uint16_t dc, const struct GaugeDrag *drag, int32_t value) {
  enum { WARP_PARTS = 16416, PATROL_PARTS = 16640, FLEET_PARTS = 16385 };
  struct Waypoint *waypoint;
  switch (drag->spot) {
    case SPOT_WARP:
      waypoint = selected_waypoint();
      waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_WARP_MASK) | ((uint16_t)value << WAYPOINT_WARP_SHIFT & WAYPOINT_WARP_MASK));
      CALL(draw_pane, 0, WARP_PARTS);
      break;
    case SPOT_PATROL_WARP:
      selected_waypoint()->cargo_orders[TASK_YEARS_OR_PLAYER] = (uint16_t)value;
      CALL(draw_pane, 0, PATROL_PARTS);
      break;
    case SPOT_DRIVER_WARP: {
      int16_t best = BP_LOCAL(uint16_ua, TWO_DRIVERS_AT) != 0 ? (int16_t)-drag->driver_warp : drag->driver_warp;
      CALL(draw_warp_bar, dc, spot_at(SPOT_DRIVER_WARP), (uint16_t)best, (uint16_t)(value + PACKET_WARP_BASE));
      break;
    }
    case SPOT_OTHER_FUEL:
      if (fleet_is_shown()) {
        current_fleet()->fuel += (uint32_t)sub32(drag->shown, value);
        CALL(draw_cargo_gauge, dc, spot_at(SPOT_FUEL), ARG32(ds_far(DS_CURRENT_FLEET)), drag->gauge);
      } else {
        CALL(draw_pane, 0, FLEET_PARTS);
      }
      other_fleet()->fuel = (uint32_t)value;
      CALL(draw_cargo_gauge, dc, spot_at(SPOT_OTHER_FUEL), ARG32(bp_far(OTHER_FLEET_AT)), drag->gauge);
      break;
  }
}

/* The mouse button is up again: save what the gauge changed. */
static void finish_drag(const struct GaugeDrag *drag, uint16_t panel_kind) {
  enum { FUEL_PARTS = 16929 };
  switch (drag->spot) {
    case SPOT_WARP:
    case SPOT_PATROL_WARP: save_current_fleet(); break;
    case SPOT_DRIVER_WARP:
      if ((g_cursor_what_word & PACKET_WARP_MASK) >> PACKET_WARP_SHIFT == (uint16_t)drag->shown) break;
      g_cursor_what_word = (uint16_t)((g_cursor_what_word & ~PACKET_WARP_MASK) | ((uint16_t)drag->shown << PACKET_WARP_SHIFT & PACKET_WARP_MASK));
      CALL(planet_record_io, NOBODY, DS_CURSOR_PLANET);
      break;
    case SPOT_OTHER_FUEL:
      CALL(fleet_record_io, NOBODY, bp_near(OTHER_FLEET_AT));
      if (fleet_is_shown()) {
        save_current_fleet();
        CALL(draw_pane, 0, FUEL_PARTS);
      } else {
        CALL(planet_record_io, NOBODY, DS_CURSOR_PLANET);
        if ((panel_kind & KIND_PLANET) != 0 && g_selected_planet == g_cursor_planet_maybe) CALL(invalidate_info_areas);
      }
      break;
  }
}

/* Follow the mouse until its button is released. The result is that of the last API call. */
static uint16_t run_drag(struct GaugeDrag *drag) {
  const RectUA *gauge = pane_spot(drag->spot);
  int32_t width = (int16_t)(gauge->right - gauge->left - 2), half_step = idiv32(width, add32(drag->total, 1)) >> 1;
  uint16_t dc = GetDC(g_hwnd_top_left_panel_maybe);
  SetCapture(g_hwnd_top_left_panel_maybe);
  if (drag->most > drag->total) drag->most = drag->total;
  if (drag->least < 0) drag->least = 0;
  const PointUA *mouse = &BP_LOCAL(PointUA, POINT_AT);
  PointUA last = {-1, -1};
  for (bool first = true; first || CALL16(left_button_down, bp_near(POINT_AT)) != 0; first = false) {
    if (mouse->x == last.x && mouse->y == last.y) continue;
    last = *mouse;
    int32_t from_left = add32((int16_t)(mouse->x - gauge->left), half_step);
    int32_t value = idiv32(mul32(from_left, drag->total), width);
    if (value > drag->most) value = drag->most;
    if (value < drag->least) value = drag->least;
    if (value == drag->shown) continue;
    drag_gauge_to(dc, drag, value);
    drag->shown = value;
  }
  enum { FROM_LIST = 4 };
  finish_drag(drag, g_selection_mode == FROM_LIST ? g_selection_allowed_mask : g_selection_mode);
  ReleaseCapture();
  return (uint16_t)ReleaseDC(g_hwnd_top_left_panel_maybe, dc);
}

/* fleet_pane_mouse: the mouse is over the tiles of the pane of the selected fleet, or over the gauges it shares with the pane of a planet: open the
 * menus of the blue diamonds (right button) or their help (left button), open the transfer dialog, or drag a gauge.
 * Tag: 10:0x4e38 FUN_1048_4e38, FAR CDECL (x, y, keys: not used, asking: 1 = give the cursor only, right: 1 = the right button); AX = a cursor or 0;
 * after a drag the result of ReleaseDC. The original also has code for dragging the fleet's own fuel gauge, which nothing starts. */
DECOMP(10, 0x4e38, fleet_pane_mouse, FAR_CDECL)
uint16_t fleet_pane_mouse(uint16_t x, uint16_t y, uint16_t keys, uint16_t asking, uint16_t right)
{
  enum { DIAMOND_HELP = 393, DS_LONG_TEXT = 19590, HELP_WIDTH = 180 };
  (void)x, (void)y, (void)keys;
  FRAME_ENTER_REGS(MOUSE_FRAME, 2);
  uint16_t answer = 0;
  bool orders_diamond = false, waypoint_diamond = false;
  if (g_selection_kind_maybe != 0) {
    orders_diamond = point_in_spot(SPOT_TRANSPORT_MARKER);
    waypoint_diamond = !orders_diamond && point_in_spot(SPOT_WAYPOINT_MARKER);
  }
  if (g_selection_kind_maybe == 0) {
    /* nothing is shown */
  } else if ((orders_diamond || waypoint_diamond) && asking != 0) {
    answer = g_cursor_info_panel;
  } else if (orders_diamond) {
    if (right != 0) {
      transport_orders_menu();
    } else {
      INFO_WORD(INFO_KIND) = INFO_KIND_ZIP_ORDER_HELP;
      show_help_at_point();
    }
  } else if (waypoint_diamond) {
    if (right != 0) {
      waypoint_target_menu();
    } else {
      INFO_WORD(INFO_KIND) = INFO_KIND_TEXT;
      INFO_WORD(INFO_ID) = HELP_WIDTH;
      INFO_WORD(INFO_ARG_4) = DS_LONG_TEXT;
      CALL(load_string_near, DIAMOND_HELP, DS_LONG_TEXT);
      show_help_at_point();
    }
  } else if (right == 0) {
    struct GaugeDrag drag = {0};
    if (start_drag(&drag, asking != 0)) answer = asking != 0 ? g_cursor_hot_spot : run_drag(&drag);
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- The lists of the pane ------------------------------------------------------------------------------------------------------------------- */

static void add_to_list(uint16_t list, uint16_t text) { SendMessage(list, LB_ADDSTRING, 0, ds_far(text)); }
static void add_to_combo(uint16_t combo, uint16_t text) { SendMessage(combo, CB_ADDSTRING, 0, ds_far(text)); }
static uint32_t select_in_combo(uint16_t combo, uint16_t line) { return SendMessage(combo, CB_SETCURSEL, line, 0); }

/* fill_fleet_composition_list: list the ships of the fleet by design, with the letter whose code is the damage in percent in front (the list draws
 * it as a picture of the damage).
 * Tag: 10:0x5a06 FUN_1048_5a06, FAR CDECL (); no result. */
DECOMP(10, 0x5a06, fill_fleet_composition_list, FAR_CDECL)
void fill_fleet_composition_list(void)
{
  enum { FRAME = 10, DS_LINE_FORMAT = 2392, HALF_A_PERCENT = 250, PER_PERCENT = 500, NOT_DAMAGED = ' ' };
  FRAME_ENTER_REGS(FRAME, 2);
  SendMessage(g_fleet_composition_list, LB_RESETCONTENT, 0, 0);
  for (uint16_t n = 0; n < DESIGNS; n++) {
    int16_t ships = fleet_ships(current_fleet(), n);
    if (ships <= 0) continue;
    uint16_t damage = current_fleet()->damage[n];
    uint32_t hurt = (uint32_t)(damage >> FLEET_DAMAGE_SHIFT) * (damage & FLEET_DAMAGE_PCT_MASK);
    int32_t percent = (int32_t)(hurt + HALF_A_PERCENT) / PER_PERCENT;
    push32(ds_far((uint16_t)(DS_DEFAULT_SHIP_DESIGNS + n * sizeof(struct ShipDesign) + offsetof(struct ShipDesign, name))));
    push16((uint16_t)ships);
    push16(percent != 0 ? (uint16_t)(int8_t)percent : NOT_DAMAGED);
    _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(DS_LINE_FORMAT), MK_FP(rt_ss, rt_sp));
    drop_words(4);
    add_to_list(g_fleet_composition_list, percent > 0 ? DS_TEXT_BUFFER : DS_TEXT_BUFFER + 1);
  }
  FRAME_LEAVE();
}

/* fill_waypoint_list: list the targets of the waypoints of the fleet and select the selected one.
 * Tag: 10:0x5ab8 FUN_1048_5ab8, FAR CDECL (); no result. */
DECOMP(10, 0x5ab8, fill_waypoint_list, FAR_CDECL)
void fill_waypoint_list(void)
{
  enum { FRAME = 24, WAYPOINT_AT = -24, PARTS = PART_WAYPOINTS | PART_TASK };
  FRAME_ENTER_REGS(FRAME, 2);
  SendMessage(g_waypoint_list, LB_RESETCONTENT, 0, 0);
  for (int16_t n = 0; n < (int16_t)current_fleet()->waypoint_count; n++) {
    struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, WAYPOINT_AT);
    *waypoint = *current_waypoint(n);
    add_to_list(g_waypoint_list, target_text(waypoint));
  }
  CALL(select_waypoint_line, g_selected_waypoint_index_maybe);
  if (fleet_is_shown()) CALL(draw_pane, 0, PARTS);
  FRAME_LEAVE();
}

/* select_waypoint_line: select a line of the waypoint list, scroll it into view and fill the lists of the task tile for it.
 * Tag: 10:0x5b60 FUN_1048_5b60, FAR CDECL (line); no result. */
DECOMP(10, 0x5b60, select_waypoint_line, FAR_CDECL)
void select_waypoint_line(int16_t line)
{
  FRAME_ENTER_REGS(0, 1);
  SendMessage(g_waypoint_list, LB_SETCURSEL, (uint16_t)line, 0);
  int16_t lines_above = is_compact() ? 1 : 2;
  if (line > lines_above) SendMessage(g_waypoint_list, LB_SETTOPINDEX, (uint16_t)(line - lines_above), 0);
  UpdateWindow(g_waypoint_list);
  CALL(fill_task_combos, 0);
  FRAME_LEAVE();
}

/* The cargo that a line of the list of cargo stands for: fuel is the first one. */
static uint16_t cargo_of_line(uint16_t line) { return line == 0 ? CARGO_FUEL : (uint16_t)(line - 1); }

/* The kinds of cargo the fleet can carry, marked when the waypoint has an order for them. Result: the line of `cargo`, or of the first kind with an
 * order when it is NOBODY. */
static uint16_t list_cargo(uint16_t combo, uint16_t cargo) {
  enum { MARKED = '*', NOT_MARKED = ' ' };
  uint16_t lines = CALL(fleet_capacity, ARG32(ds_far(DS_CURRENT_FLEET)), HOLDS_CARGO) != 0 ? CARGO_KINDS : 1;
  for (uint16_t line = 0; line < lines; line++) {
    uint16_t kind = cargo_of_line(line);
    strcpy(LINN(DS_TEXT_BUFFER + 1), LINN(g_cargo_names[kind]));
    bool ordered = *cargo_order(kind) >> ORDER_TYPE_SHIFT != 0;
    NEAR_AT(uint8_t, DS_TEXT_BUFFER) = ordered ? MARKED : NOT_MARKED;
    if (ordered && cargo == NOBODY) cargo = kind;
    add_to_combo(combo, DS_TEXT_BUFFER);
  }
  return cargo == NOBODY || cargo == CARGO_FUEL ? 0 : (uint16_t)(cargo + 1);
}

/* How far away a patrol attacks. */
static void list_patrol_ranges(uint16_t combo) {
  enum { WITHIN_RANGE = 1188, ANY_ENEMY = 1189, RANGE_STEP = 50, RANGES_END = 600 };
  uint16_t format = game_text(WITHIN_RANGE);
  for (uint16_t range = RANGE_STEP; range < RANGES_END; range = (uint16_t)(range + RANGE_STEP)) {
    print_int(ds_far(DS_TEXT_BUFFER), format, range);
    add_to_combo(combo, DS_TEXT_BUFFER);
  }
  add_to_combo(combo, game_text(ANY_ENEMY));
}

/* The other players, who can get the fleet; the names start one place to the right. */
static void list_receivers(uint16_t combo) {
  enum { RECEIVER_AT = -100 };
  BP_LOCAL(uint8_t, RECEIVER_AT) = ' ';
  for (int16_t player = 0; player < (int16_t)g_player_count; player++) {
    if (player == (int16_t)g_current_player) continue;
    uint16_t name = CALL16(format_player_name, (uint16_t)player, 1, 1, 1, 0, 0);
    strcpy(LIN(bp_far(RECEIVER_AT + 1)), LINN(name));
    SendMessage(combo, CB_ADDSTRING, 0, bp_far(RECEIVER_AT));
  }
}

/* How long the fleet lays mines. */
static void list_mine_years(uint16_t combo) {
  enum { FOR_YEARS = 884, FOREVER = 885, LINES = 5 };
  for (uint16_t line = 0; line < LINES; line++) {
    print_two(game_text(FOR_YEARS), (uint16_t)(line + 1), line == 0 ? ' ' : 's');
    add_to_combo(combo, DS_TEXT_BUFFER);
  }
  add_to_combo(combo, game_text(FOREVER));
}

/* What a transport can do with the cargo; the order "dunnage" has another name for fuel. */
static void list_cargo_orders(uint16_t combo, bool fuel) {
  enum { FIRST_ORDER = 109, DUNNAGE = 116, ORDERS_END = 119, OPTIMAL_FUEL = 119 };
  for (uint16_t text = FIRST_ORDER; text < ORDERS_END; text++) add_to_combo(combo, game_text(text == DUNNAGE && fuel ? OPTIMAL_FUEL : text));
}

/* fill_task_combos: fill the lists of the task tile for the selected waypoint and select what it says.
 * Tag: 10:0x5bc4 FUN_1048_5bc4, FAR CDECL (from: what the player changed, only what depends on it is filled); no result. 0 = another waypoint, 1 = the
 * task, 2 = the kind of cargo, 3 = the order for the cargo, 4 = nothing. */
DECOMP(10, 0x5bc4, fill_task_combos, FAR_CDECL)
void fill_task_combos(int16_t from)
{
  enum { FRAME = 100, FROM_WAYPOINT = 0, FROM_TASK = 1, FROM_CARGO = 2, FROM_ORDER = 3, DS_AMOUNT_FORMAT = 2401 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t options = g_order_combos[OPTION_COMBO], orders = g_order_combos[CARGO_COMBO];
  uint32_t task = from == FROM_WAYPOINT ? select_in_combo(g_order_combos[TASK_COMBO], waypoint_task(selected_waypoint()))
                                        : SendMessage(g_order_combos[TASK_COMBO], CB_GETCURSEL, 0, 0);
  bool transport = task == WAYPOINT_TASK_TRANSPORT;
  uint16_t cargo = NOBODY;
  uint32_t option = 0;
  if (from > FROM_TASK) {
    option = SendMessage(options, CB_GETCURSEL, 0, 0);
    cargo = cargo_of_line((uint16_t)option);
  }
  if (from <= FROM_TASK || (transport && from <= FROM_ORDER)) {
    SendMessage(options, CB_RESETCONTENT, 0, 0);
    const struct Waypoint *waypoint = selected_waypoint();
    if (transport) {
      option = select_in_combo(options, list_cargo(options, cargo));
    } else if (task == WAYPOINT_TASK_PATROL) {
      list_patrol_ranges(options);
      option = select_in_combo(options, waypoint->cargo_orders[TASK_PATROL_RANGE]);
    } else if (task == WAYPOINT_TASK_TRANSFER) {
      list_receivers(options);
      option = select_in_combo(options, waypoint->cargo_orders[TASK_YEARS_OR_PLAYER]);
    } else if (task == WAYPOINT_TASK_LAY_MINES) {
      list_mine_years(options);
      option = select_in_combo(options, waypoint->cargo_orders[TASK_YEARS_OR_PLAYER]);
    }
  }
  cargo = cargo_of_line((uint16_t)option);
  if (from > FROM_CARGO) {
    SendMessage(orders, CB_GETCURSEL, 0, 0);
  } else {
    SendMessage(orders, CB_RESETCONTENT, 0, 0);
    if (transport) {
      list_cargo_orders(orders, option == 0);
      select_in_combo(orders, *cargo_order(cargo) >> ORDER_TYPE_SHIFT);
    }
  }
  if (from <= FROM_ORDER && transport) {
    print_int(ds_far(DS_TEXT_BUFFER), DS_AMOUNT_FORMAT, *cargo_order(cargo) & ORDER_AMOUNT_MASK);
    SetWindowText(g_hwnd_text_control_a_maybe, ds_far(DS_TEXT_BUFFER));
  }
  FRAME_LEAVE();
}

/* fill_battle_plan_combo: list "Battle Plans..." and the battle plans of the player.
 * Tag: 10:0x5faa FUN_1048_5faa, FAR CDECL (line: the one to select); no result. */
DECOMP(10, 0x5faa, fill_battle_plan_combo, FAR_CDECL)
void fill_battle_plan_combo(uint16_t line)
{
  enum { FRAME = 4, EDIT_PLANS = 883 };
  FRAME_ENTER_REGS(FRAME, 2);
  SendMessage(g_battle_plan_combo, CB_RESETCONTENT, 0, 0);
  load_value(EDIT_PLANS);
  add_to_combo(g_battle_plan_combo, DS_TEXT_BUFFER);
  uint32_t plans = NEAR_AT(uint32_ua, (uint16_t)(DS_BATTLE_PLAN_PTRS + g_current_player * sizeof(FARPTR)));
  for (int16_t n = 0; n < g_battle_plan_counts[g_current_player]; n++) {
    copy_value(MK_FP(FP_SEG(plans), (uint16_t)(FP_OFF(plans) + n * sizeof(struct BattlePlan) + offsetof(struct BattlePlan, name))));
    add_to_combo(g_battle_plan_combo, DS_TEXT_BUFFER);
  }
  select_in_combo(g_battle_plan_combo, line);
  FRAME_LEAVE();
}

/* ---- Waypoints that go away ------------------------------------------------------------------------------------------------------------------ */

/* The far address of waypoint n of a list. */
static inline uint32_t waypoint_address(uint32_t list, int16_t n) {
  return MK_FP(FP_SEG(list), (uint16_t)(FP_OFF(list) + sizeof(struct WaypointListHdr) + n * sizeof(struct Waypoint)));
}
/* Move the waypoints behind number n one place down. */
static void close_waypoint_gap(const struct Fleet *fleet, int16_t n) {
  uint32_t to = waypoint_address(fleet->waypoints, n), from = waypoint_address(fleet->waypoints, (int16_t)(n + 1));
  CALL(far_memmove, ARG32(to), ARG32(from), (uint16_t)((fleet->waypoint_count - n - 1) * sizeof(struct Waypoint)));
}
static void count_one_waypoint_less(struct Fleet *fleet) {
  fleet->waypoint_count--;
  FAR_AT(struct WaypointListHdr, fleet->waypoints)->count--;
}

/* delete_selected_waypoint: delete the selected waypoint of the fleet, and the next one too when the fleet would then go from a place to the same
 * place. The first waypoint, where the fleet is, cannot be deleted.
 * Tag: 10:0x606a FUN_1048_606a, FAR CDECL (go_back: 0 = select the waypoint that followed, else the one before); no result. */
DECOMP(10, 0x606a, delete_selected_waypoint, FAR_CDECL)
void delete_selected_waypoint(uint16_t go_back)
{
  enum { FRAME = 50, NEAREST_AT = -46, CORNERS_AT = -30, AREA_AT = -18, SELECT_AGAIN = 65534 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = current_fleet();
  int16_t index = (int16_t)g_selected_waypoint_index_maybe;
  if ((int16_t)fleet->waypoint_count < 2 || index == 0) {
    MessageBeep(MB_ICONASTERISK);
    FRAME_LEAVE();
    return;
  }
  /* the corners of the path that changes on the map */
  uint32_ua *corners = &BP_LOCAL(uint32_ua, CORNERS_AT);
  int16_t corner_count = 0;
  if ((g_view_flags & VIEW_FLEET_PATHS) != 0) {
    corners[0] = waypoint_position(current_waypoint(index));
    corners[1] = waypoint_position(current_waypoint((int16_t)(index - 1)));
    corner_count = 2;
    if ((int16_t)(fleet->waypoint_count - 1) > index) corners[corner_count++] = waypoint_position(current_waypoint((int16_t)(index + 1)));
  }
  CALL(show_selection_marks, 0, 0);
  close_waypoint_gap(fleet, (int16_t)g_selected_waypoint_index_maybe);
  count_one_waypoint_less(fleet);
  g_selected_waypoint_index_maybe--;
  index = (int16_t)g_selected_waypoint_index_maybe;
  if ((int16_t)(fleet->waypoint_count - 1) > index &&
      waypoint_position(current_waypoint((int16_t)(index + 1))) == waypoint_position(current_waypoint(index))) {
    close_waypoint_gap(fleet, (int16_t)(index + 1));
    count_one_waypoint_less(fleet);
  }
  if (go_back == 0 && (int16_t)(fleet->waypoint_count - 1) > index) g_selected_waypoint_index_maybe++;
  CALL(show_selection_marks, 0, 0);
  save_current_fleet();
  uint32_t place = waypoint_position(selected_waypoint());
  CALL(find_nearest_object, ARG32(place), NEAREST_EXACT | NEAREST_ALL_KINDS, bp_near(NEAREST_AT));
  g_selected_waypoint_index_maybe = SELECT_AGAIN;
  CALL(select_place, bp_near(NEAREST_AT), 1);
  if ((g_view_flags & VIEW_FLEET_PATHS) != 0) {
    for (int16_t n = 0; n < corner_count; n++) CALL(map_to_window, bp_near((int16_t)(CORNERS_AT + 4 * n)));
    CALL(rect_around_points, bp_near(AREA_AT), bp_near(CORNERS_AT), (uint16_t)corner_count);
    InvalidateRect(g_hwnd_map, bp_far(AREA_AT), 1);
  }
  FRAME_LEAVE();
}

/* remove_waypoint: a waypoint of a fleet is done. With repeated orders it goes to the end of the list instead, unless there are only two or it leads to the
 * same place as the last one.
 * Tag: 10:0x6230 FUN_1048_6230, FAR CDECL (fleet: far pointer, n, repeat); no result. */
DECOMP(10, 0x6230, remove_waypoint, FAR_CDECL)
void remove_waypoint(uint32_t fleet_far, int16_t n, uint16_t repeat)
{
  enum { FRAME = 22, SAVED_AT = -18, NEVER_REPEATED = 86 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = fleet_at(fleet_far);
  bool again = repeat != 0 && n != NEVER_REPEATED && fleet->waypoint_count != 2;
  if (again) {
    const struct Waypoint *done = LIN(waypoint_address(fleet->waypoints, n));
    const struct Waypoint *last = LIN(waypoint_address(fleet->waypoints, (int16_t)(fleet->waypoint_count - 1)));
    again = waypoint_position(done) != waypoint_position(last);
    if (again) BP_LOCAL(struct Waypoint, SAVED_AT) = *done;
  }
  close_waypoint_gap(fleet, n);
  if (again) *FAR_AT(struct Waypoint, waypoint_address(fleet->waypoints, (int16_t)(fleet->waypoint_count - 1))) = BP_LOCAL(struct Waypoint, SAVED_AT);
  else count_one_waypoint_less(fleet);
  FRAME_LEAVE();
}

/* ---- Fuel, range and warp ---------------------------------------------------------------------------------------------------------------------- */

enum { PART_ENGINE = 1 /* DesignSlot.category of an engine */, WARP_COUNT = 11, WARP_STARGATE = 11 };
#pragma pack(push, 1)
/* What the records of parts and hulls in code segment 2 have in common. */
struct PartRecord {
  uint16_t number;
  int8_t tech[TECH_FIELD_COUNT]; /* the levels it needs */
  uint8_t name[32];
  uint16_t mass, resources, minerals[MINERAL_COUNT];
  uint16_t picture;
};
struct EngineRecord {
  struct PartRecord part;
  uint16_t kind;
  int16_t fuel_use[WARP_STARGATE + 1]; /* at each warp: mg of fuel for a light year and 200 kT; the last one is always 0 */
};
#pragma pack(pop)
_Static_assert(sizeof(struct EngineRecord) == 78 && offsetof(struct EngineRecord, fuel_use) == 54, "2:0x50a2");
/* The engines with a rule of their own. */
enum {
  ENGINE_INTERSPACE_10 = 7, ENGINE_ENIGMA_PULSAR = 8, ENGINE_TRANS_STAR_10 = 9, ENGINE_HYDRO_RAM_SCOOP = 10, ENGINE_MIZER_SCOOP = 14, ENGINE_GALAXY_SCOOP = 15
};

static inline const struct EngineRecord *engine_record(uint8_t item) { return LIN(CALL(kind1_record, item)); }
/* Design n of the ships of a player, as a far pointer. */
static inline uint32_t design_address(uint16_t player, uint16_t n) {
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + player * sizeof(FARPTR)));
  return MK_FP(FP_SEG(designs), (uint16_t)(FP_OFF(designs) + n * sizeof(struct ShipDesign)));
}
/* The slot with the engines; slot_count when there is none. */
static uint16_t engine_slot(const struct ShipDesign *design) {
  uint16_t slot = 0;
  while (slot < design->slot_count && design->slots[slot].category != PART_ENGINE) slot++;
  return slot;
}

static Fp80 ds_double(uint16_t at) {
  double value;
  memcpy(&value, LINN(at), sizeof value);
  return fp80_from_f64(value);
}
enum { DS_ALMOST_ONE = 8056, DS_FUEL_PER_KT = 8064, DS_ROUND_DISTANCE_UP = 8072, DS_ONE = 8080 }; /* the doubles 0.9999, 0.0005, 0.99999 and 1.0 */

static Fp80 distance_between(uint32_t from, uint32_t to) { return ds_double(CALL16(distance_between_places, ARG32(from), ARG32(to))); }

enum { NO_ENGINE_USE = 99999, HIGHEST_USE = 999999 };
/* The fuel the engines of a design need at a warp. Sets a flag of the user interface when they harm colonists. */
static int32_t design_fuel_use(const struct ShipDesign *design, uint16_t warp, bool efficient) {
  enum { TRAIT_PERCENT = 15, HUNDRED = 100, RADIATING_ENGINE = 64 };
  uint16_t slot = engine_slot(design);
  if (slot == design->slot_count) return NO_ENGINE_USE;
  const struct ShipDesign *hull = LIN(CALL(kind4000_400_record, design->hull)); /* its slots are laid out like those of a design */
  if (hull->slots[slot].count > design->slots[slot].count) return NO_ENGINE_USE;
  int32_t use = engine_record(design->slots[slot].item)->fuel_use[(int16_t)warp];
  if (efficient) use += use * TRAIT_PERCENT / -HUNDRED;
  if (design->slots[slot].item == ENGINE_HYDRO_RAM_SCOOP) g_ui_flags_a_maybe |= RADIATING_ENGINE;
  return use;
}

/* Ten times the fuel that ships of a mass (kT) burn on their way. Large products are worked out with floating point. */
static int32_t fuel_burned(int32_t use, int32_t distance, int32_t mass) {
  enum { LIGHT = 200, HEAVY = 4000, VERY_HEAVY = 20000, FAR_WAY = 500000, SHORT_WAY = 100000, MASS_UNIT = 2000 };
  int32_t way = mul32(use, distance);
  if (mass >= LIGHT && (way >= FAR_WAY || mass >= HEAVY) && (way >= SHORT_WAY || mass >= VERY_HEAVY))
    return fp80_to_i32_ftol(fp80_mul(fp80_imul_i32(fp80_from_i32(way), mass), ds_double(DS_FUEL_PER_KT)));
  return mul32(way, mass) / MASS_UNIT;
}

/* fleet_range: the fuel a fleet needs for a distance, or how far its fuel takes it. The cargo is put into the ships that burn the least.
 * Tag: 10:0x6312 FUN_1048_6312, FAR CDECL (fleet: far pointer, leg: the waypoint it starts from, warp: -1 = that of the leg, distance: 32 bits, -1 = that of
 * the leg, want_range); DX:AX = the fuel in mg, or the range in light years with 1000000000 for one without end. */
DECOMP(10, 0x6312, fleet_range, FAR_CDECL)
int32_t fleet_range(uint32_t fleet_far, int16_t leg, int16_t warp, int32_t distance, uint16_t want_range)
{
  enum { FRAME = 114, USES_AT = -100, KINDS = 4, FROM_LEG = -1, SAMPLE_WAY = 1000, ENDLESS = 1000000000, ROUND_UP = 9, TENTHS = 10, RADIATING_ENGINE = 64 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = fleet_at(fleet_far);
  g_ui_flags_a_maybe &= (uint8_t)~RADIATING_ENGINE;
  if (warp == FROM_LEG) warp = (FLEET_WAYPOINT(fleet->waypoints, leg + 1)->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT;
  bool efficient = CALL16(race_has_trait, DS_PLAYERS + fleet->owner * sizeof(struct Player), RACE_TRAIT_FUEL_EFFICIENCY) != 0;
  int32_ua *uses = &BP_LOCAL(int32_ua, USES_AT);
  for (uint16_t n = 0; n < DESIGNS; n++)
    if (fleet->ship_count[n] != 0) uses[n] = design_fuel_use(LIN(design_address(fleet->owner, n)), (uint16_t)warp, efficient);
  int32_t cargo = 0;
  for (uint16_t n = 0; n < KINDS; n++) cargo = add32(cargo, (int32_t)fleet->cargo[n]);
  if (distance == FROM_LEG) {
    if (want_range != 0) {
      distance = SAMPLE_WAY;
    } else {
      uint32_t from = waypoint_position(FLEET_WAYPOINT(fleet->waypoints, leg)), to = waypoint_position(FLEET_WAYPOINT(fleet->waypoints, leg + 1));
      distance = (int16_t)fp80_to_i32_ftol(fp80_add(distance_between(from, to), ds_double(DS_ALMOST_ONE)));
    }
  }

  /* the designs by the fuel they use, the lowest first */
  int32_t total = 0, use = 0, next;
  do {
    next = HIGHEST_USE;
    for (uint16_t n = 0; n < DESIGNS; n++) {
      int16_t ships = fleet_ships(fleet, n);
      if (ships <= 0) continue;
      if (uses[n] > use && uses[n] < next) next = uses[n];
      if (uses[n] != use) continue;
      uint32_t design = design_address(fleet->owner, n);
      int32_t carried = mul32(CALLS(design_capacity, ARG32(design), HOLDS_CARGO), ships);
      if (carried > cargo) carried = cargo;
      cargo = sub32(cargo, carried);
      if (use > 0) total = add32(total, fuel_burned(use, distance, add32(mul32(ships, FAR_AT(struct ShipDesign, design)->mass), carried)));
    }
    if (next != HIGHEST_USE) use = next;
  } while (next != HIGHEST_USE);

  if (want_range == 0) total = add32(total, ROUND_UP);
  total /= TENTHS;
  if (want_range != 0) total = total == 0 ? ENDLESS : idiv32(mul32((int32_t)fleet->fuel, SAMPLE_WAY), total);
  FRAME_LEAVE();
  return total;
}

/* FAKEEDITPROC: the window procedure of the edit box for amounts: it takes no characters but digits and the backspace.
 * Tag: 10:0x674e FAKEEDITPROC, FAR PASCAL (window, message, wParam, lParam); DX:AX = the answer to the message. */
DECOMP(10, 0x674e, FAKEEDITPROC, FAR_PASCAL)
uint32_t FAKEEDITPROC(uint16_t window, uint16_t message, uint16_t wparam, uint32_t lparam)
{
  enum { BACKSPACE = 8 };
  FRAME_ENTER(0);
  uint32_t answer = 0;
  if (message != WM_CHAR || (wparam >= '0' && wparam <= '9') || wparam == BACKSPACE)
    answer = CallWindowProc(g_edit_window_proc, window, message, wparam, lparam);
  FRAME_LEAVE();
  return answer;
}

/* The best warp of an engine that is not above `warp`: one that is not wasteful, and, unless `fastest`, a slower one that needs no fuel at all. */
static int16_t engine_best_warp(const struct EngineRecord *engine, uint8_t item, int16_t warp, bool fastest) {
  enum { WASTEFUL = 120, TOP_WARP = 10, SAFE_WARP = 9, FREE_WARPS = 3, SLOWEST_FREE = 4 };
  while (warp > 0 && engine->fuel_use[warp] > WASTEFUL) warp--;
  if (warp <= 0) return warp;
  if (engine->fuel_use[warp] > 0 && !fastest && item != ENGINE_MIZER_SCOOP && item != ENGINE_GALAXY_SCOOP) {
    for (int16_t less = 1; less <= FREE_WARPS && warp >= SLOWEST_FREE + less; less++) {
      if (engine->fuel_use[warp - less] != 0) continue;
      warp = (int16_t)(warp - less);
      break;
    }
  }
  bool stands_top_warp = (item >= ENGINE_INTERSPACE_10 && item <= ENGINE_TRANS_STAR_10) || item == ENGINE_MIZER_SCOOP || item == ENGINE_GALAXY_SCOOP;
  return warp == TOP_WARP && !stands_top_warp ? SAFE_WARP : warp;
}

/* fleet_best_warp: the warp a fleet should travel at: the best one that suits the engines of all its ships.
 * Tag: 10:0x678c FUN_1048_678c, FAR CDECL (fleet: far pointer, 0 = the selected one, fastest: 1 = do not go slower to save fuel); AX = the warp, 0 when a
 * ship has no engine. */
DECOMP(10, 0x678c, fleet_best_warp, FAR_CDECL)
int16_t fleet_best_warp(uint32_t fleet_far, uint16_t fastest)
{
  enum { FRAME = 26, TOP_WARP = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = fleet_far == 0 ? current_fleet() : fleet_at(fleet_far);
  int16_t warp = TOP_WARP;
  for (uint16_t n = 0; n < DESIGNS; n++) {
    if (fleet_ships(fleet, n) <= 0) continue;
    const struct ShipDesign *design = LIN(design_address(fleet->owner, n));
    uint16_t slot = engine_slot(design);
    if (slot == design->slot_count) {
      warp = 0;
      break;
    }
    uint8_t item = design->slots[slot].item;
    warp = engine_best_warp(engine_record(item), item, warp, fastest != 0);
  }
  FRAME_LEAVE();
  return warp;
}

/* The fuel a fleet makes in a year at a warp: its ram scoops, and its fuel transports. */
static int32_t fuel_made_per_year(uint32_t fleet_far, uint16_t warp) {
  enum { FUEL_TRANSPORT = 25, SUPER_FUEL_TRANSPORT = 26, MADE_BY_TRANSPORT = 200 };
  int32_t made = (int32_t)CALL(fleet_hull_term_total_maybe, ARG32(fleet_far), warp, ARG32((uint32_t)(int32_t)(int16_t)(warp * warp)));
  for (uint16_t n = 0; n < DESIGNS; n++) {
    int16_t ships = fleet_ships(fleet_at(fleet_far), n);
    if (ships == 0) continue;
    uint16_t hull = FAR_AT(struct ShipDesign, design_address(g_current_player, n))->hull;
    if (hull == FUEL_TRANSPORT || hull == SUPER_FUEL_TRANSPORT) made = add32(made, ships * MADE_BY_TRANSPORT);
  }
  return made;
}

/* The fuel for the way between a waypoint and the next. A way of more than a year is also worked out year by year, with the fuel the fleet makes on it. */
static int32_t leg_fuel_use(uint32_t fleet_far, int16_t leg) {
  enum { WHOLE_LEG = 0xffff };
  const struct Fleet *fleet = fleet_at(fleet_far);
  const struct Waypoint *from = FLEET_WAYPOINT(fleet->waypoints, leg), *to = FLEET_WAYPOINT(fleet->waypoints, leg + 1);
  int16_t warp = (to->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT;
  if (warp <= 0 || warp >= WARP_COUNT) return 0;
  Fp80 length = fp80_add(distance_between(waypoint_position(from), waypoint_position(to)), ds_double(DS_ROUND_DISTANCE_UP));
  double stored = fp80_to_f64(length);
  int16_t distance = (int16_t)fp80_to_i32_ftol(length);
  Fp80 time = fp80_mul(fp80_div(ds_double(DS_ONE), fp80_imul_i16(fp80_from_i16(warp), warp)), fp80_from_f64(stored));
  int16_t years = (int16_t)fp80_to_i32_ftol(fp80_add(fp80_mul(time, ds_double(DS_ONE)), ds_double(DS_ALMOST_ONE)));
  int32_t fuel = (int32_t)CALL(fleet_range, ARG32(fleet_far), (uint16_t)leg, (uint16_t)warp, WHOLE_LEG, WHOLE_LEG, 0);
  if (years <= 1) return fuel;

  int32_t year_way = (int16_t)(warp * warp), full_years = (int16_t)(years - 1);
  int32_t year_fuel = (int32_t)CALL(fleet_range, ARG32(fleet_far), (uint16_t)leg, (uint16_t)warp, ARG32((uint32_t)year_way), 0);
  int32_t rest = (int16_t)(uint16_t)(distance - (uint32_t)(years - 1) * (uint32_t)(warp * warp));
  int32_t rest_fuel = (int32_t)CALL(fleet_range, ARG32(fleet_far), (uint16_t)leg, (uint16_t)warp, ARG32((uint32_t)rest), 0);
  int32_t by_years = add32(mul32(year_fuel, full_years), rest_fuel);
  if (by_years > fuel) fuel = by_years;
  int32_t made = fuel_made_per_year(fleet_far, (uint16_t)warp);
  if (made <= 0) return fuel;
  if (year_fuel > made) year_fuel = add32(year_fuel, mul32(sub32(year_fuel, made), full_years));
  return year_fuel < fuel ? year_fuel : fuel;
}

/* Whether a fleet can fill its tanks at the target of a waypoint: a planet of the player with a starbase that has a dock. */
static bool refuels_at(const struct Waypoint *waypoint) {
  enum { HULL_DOCK = 52 };
  if ((waypoint->flags & WAYPOINT_TARGET_MASK) != WAYPOINT_TARGET_PLANET) return false;
  uint32_t planet_far = CALL(planet_by_id, waypoint->target_id);
  if (planet_far == 0) return false;
  const struct Planet *planet = LIN(planet_far);
  if (planet->owner != g_current_player || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) return false;
  uint32_t hull = CALL(kind4000_400_record, own_starbase_design((uint16_t)(planet->starbase & PLANET_STARBASE_DESIGN_MASK))->hull);
  return *FAR_AT(uint16_ua, hull + HULL_DOCK) != 0;
}

/* route_fuel_use: the fuel a fleet must have at the start to reach a waypoint of its route, with stops at the starbases on the way.
 * Tag: 10:0x6948 FUN_1048_6948, FAR CDECL (fleet: far pointer, legs: the number of the waypoint, a word that is not used); DX:AX = the fuel in mg. */
DECOMP(10, 0x6948, route_fuel_use, FAR_CDECL)
int32_t route_fuel_use(uint32_t fleet_far, int16_t legs, uint16_t unused)
{
  enum { FRAME = 68 };
  (void)unused;
  FRAME_ENTER_REGS(FRAME, 2);
  int32_t since_refuel = 0, most = 0;
  for (int16_t leg = 0; leg < legs; leg++) {
    since_refuel = add32(since_refuel, leg_fuel_use(fleet_far, leg));
    if (since_refuel > most) most = since_refuel;
    if (refuels_at(FLEET_WAYPOINT(fleet_at(fleet_far)->waypoints, leg + 1))) since_refuel = 0;
  }
  FRAME_LEAVE();
  return most;
}

/* ---- Ships that move between fleets ------------------------------------------------------------------------------------------------------------- */

enum { PAIR = 2, HUNDRED_PERCENT = 100 };

/* How many ships of a design are damaged. */
static int32_t damaged_ships(const struct Fleet *fleet, uint16_t n) {
  int16_t ships = fleet_ships(fleet, n);
  return ships > 0 ? mul32(fleet->damage[n] & FLEET_DAMAGE_PCT_MASK, ships) / HUNDRED_PERCENT : 0;
}
static void set_damaged_ships(struct Fleet *fleet, uint16_t n, int32_t damaged) {
  int16_t ships = fleet_ships(fleet, n);
  int32_t percent = idiv32(sub32(add32(mul32(damaged, HUNDRED_PERCENT), ships), 1), ships);
  fleet->damage[n] = (uint16_t)((fleet->damage[n] & ~FLEET_DAMAGE_PCT_MASK) | (percent & FLEET_DAMAGE_PCT_MASK));
}

/* `moved` ships of design n went from one fleet to the other: damaged ships go first, and those of the fleet that gets them have the average damage. */
static void move_damage(const struct Fleet *old_from, const struct Fleet *old_to, struct Fleet *from, struct Fleet *to, uint16_t n, int16_t moved) {
  int32_t damaged_from = damaged_ships(old_from, n), damaged_to = damaged_ships(old_to, n);
  if (damaged_from == 0 && damaged_to == 0) return;
  int32_t damaged_moved = moved < damaged_from ? moved : damaged_from;
  if (damaged_from != 0) {
    uint16_t damage = (uint16_t)(from->damage[n] & ~FLEET_DAMAGE_PCT_MASK);
    if (damaged_to != 0) {
      int16_t ships = fleet_ships(to, n);
      int32_t sum = add32(mul32(old_to->damage[n] >> FLEET_DAMAGE_SHIFT, damaged_to), mul32(old_from->damage[n] >> FLEET_DAMAGE_SHIFT, damaged_moved));
      damage = (uint16_t)(idiv32(sub32(add32(sum, ships), 1), ships) << FLEET_DAMAGE_SHIFT);
    }
    to->damage[n] = (uint16_t)(damage | (to->damage[n] & FLEET_DAMAGE_PCT_MASK));
  }
  set_damaged_ships(to, n, add32(damaged_moved, damaged_to));
  if (damaged_from == 0) return;
  if (damaged_moved == damaged_from) from->damage[n] = 0;
  else set_damaged_ships(from, n, sub32(damaged_from, damaged_moved));
}

/* part / whole of the amount; large numbers are worked out with floating point. */
static int32_t share_of(int32_t part, int32_t whole, int32_t amount) {
  enum { LARGE = 45000 };
  if (part <= LARGE && amount <= LARGE) return idiv32(mul32(part, amount), whole);
  return fp80_to_i32_ftol(fp80_imul_i32(fp80_idiv_i32(fp80_from_i32(part), whole), amount));
}

/* The room for fuel or cargo that a fleet had, and the part of it that left with its ships. */
struct FleetRoom { int32_t before, moved; };

/* Take the cargo that left with the ships from the changes of a fleet: a share of every kind, then what rounding left over from the first kinds. */
static void share_cargo(uint16_t record, const struct FleetRoom *room, int32_t *changes) {
  enum { KINDS = 4 };
  int32_t cargo = 0;
  for (uint16_t n = 0; n < KINDS; n++) cargo = add32(cargo, *fleet_amount(record, n));
  int32_t moved = share_of(room->moved, room->before, cargo), left = moved;
  if (moved == 0 || cargo == 0) return;
  for (uint16_t n = 0; n < KINDS; n++) {
    int32_t share = share_of(moved, cargo, *fleet_amount(record, n));
    if (left <= share) share = left;
    changes[n] = sub32(changes[n], share);
    left = sub32(left, share);
  }
  for (uint16_t n = 0; n < KINDS && left > 0; n++) {
    if (add32(*fleet_amount(record, n), changes[n]) <= 0) continue;
    changes[n]--;
    left--;
  }
}

/* split_fleet_buffers_maybe: after ships were moved between two fleet records, give each fleet its part of the damage, the fuel and the cargo. The number of
 * ships that moved comes from the fleets as they are stored; a record marked as empty is a new fleet, which had none.
 * Tag: 10:0x6c1c FUN_1048_6c1c, FAR CDECL (first, second: near pointers to fleet records); no result. No damage moves to a new fleet. */
DECOMP(10, 0x6c1c, split_fleet_buffers_maybe, FAR_CDECL)
void split_fleet_buffers_maybe(uint16_t first, uint16_t second)
{
  enum { FRAME = 478, OLD_AT = -418 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t records[PAIR] = {first, second};
  uint16_t owner = NEAR_AT(struct Fleet, first).owner;
  int32_t changes[PAIR][CARGO_AMOUNTS] = {{0}};
  struct FleetRoom fuel[PAIR] = {{0, 0}}, cargo[PAIR] = {{0, 0}};
  struct Fleet *old = &BP_LOCAL(struct Fleet, OLD_AT);
  bool is_new = false;
  for (uint16_t k = 0; k < PAIR; k++) {
    const struct Fleet *fleet = &NEAR_AT(struct Fleet, records[k]);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) {
      is_new = true;
      memset(&old[k], 0, sizeof old[k]);
      old[k].owner = owner;
    } else {
      CALL(fleet_record_io, fleet->id, bp_near((int16_t)(OLD_AT + k * (int16_t)sizeof(struct Fleet))));
    }
  }

  for (uint16_t n = 0; n < DESIGNS; n++) {
    if (old[0].ship_count[n] == 0 && old[1].ship_count[n] == 0) continue;
    uint32_t design = design_address(owner, n);
    int16_t fuel_each = CALLS(design_capacity, ARG32(design), HOLDS_FUEL), cargo_each = CALLS(design_capacity, ARG32(design), HOLDS_CARGO);
    int16_t lost[PAIR];
    for (uint16_t k = 0; k < PAIR; k++) {
      int16_t before = fleet_ships(&old[k], n);
      lost[k] = (int16_t)(before - fleet_ships(&NEAR_AT(struct Fleet, records[k]), n));
      if (before == 0) continue;
      fuel[k].before = add32(fuel[k].before, mul32(fuel_each, before));
      cargo[k].before = add32(cargo[k].before, mul32(cargo_each, before));
      if (lost[k] <= 0) continue;
      fuel[k].moved = add32(fuel[k].moved, mul32(lost[k], fuel_each));
      cargo[k].moved = add32(cargo[k].moved, mul32(lost[k], cargo_each));
    }
    if (is_new || (int16_t)(lost[0] + lost[1]) != 0 || lost[0] == 0) continue;
    uint16_t from = lost[0] < 0, to = !from;
    move_damage(&old[from], &old[to], &NEAR_AT(struct Fleet, records[from]), &NEAR_AT(struct Fleet, records[to]), n, lost[from]);
  }

  for (uint16_t k = 0; k < PAIR; k++) {
    if (fuel[k].before != 0) changes[k][CARGO_FUEL] = sub32(0, share_of(fuel[k].moved, fuel[k].before, *fleet_amount(records[k], CARGO_FUEL)));
    if (cargo[k].before != 0) share_cargo(records[k], &cargo[k], changes[k]);
  }
  for (uint16_t k = 0; k < PAIR; k++) {
    for (uint16_t n = 0; n < CARGO_AMOUNTS; n++) {
      int32_ua *mine = fleet_amount(records[k], n), *others = fleet_amount(records[k == 0], n);
      *mine = add32(*mine, changes[k][n]);
      *others = sub32(*others, changes[k][n]);
    }
  }
  FRAME_LEAVE();
}

/* ---- Designs and fleets that go away --------------------------------------------------------------------------------------------------------------- */

/* The end of the planet table, as an offset. */
static uint16_t planets_end(void) { return (uint16_t)(g_planet_table + g_planet_count * sizeof(struct Planet)); }
static struct Planet *planet_at(uint16_t at) { return FAR_REC(struct Planet, g_planet_table_segment_maybe, at); }

/* remove_starbase_design: the starbases of a design that is deleted go away, and with them the ships and packets in the queues of their planets.
 * Tag: 10:0x7426 FUN_1048_7426, FAR CDECL (design: number of the starbase design, player); no result. */
DECOMP(10, 0x7426, remove_starbase_design, FAR_CDECL)
void remove_starbase_design(uint16_t design, uint16_t player)
{
  enum { FRAME = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t end = planets_end(), segment = g_planet_table_segment_maybe;
  for (uint16_t at = g_planet_table; at < end; at = (uint16_t)(at + sizeof(struct Planet))) {
    struct Planet *planet = planet_at(at);
    if (planet->owner != player || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) continue;
    if ((planet->starbase & PLANET_STARBASE_DESIGN_MASK) != design) continue;
    planet->flags &= (uint8_t)~PLANET_FLAG_HAS_STARBASE;
    CALL(drop_queued_ships, at, segment);
    CALL(drop_queued_packets, at, segment);
  }
  FRAME_LEAVE();
}

/* Take the ships of design n away from a fleet that has others too: they become a new fleet, which is forgotten with its part of the fuel and cargo. */
static void drop_ships(uint32_t fleet_far, uint16_t n, uint16_t player) {
  enum { KEPT_AT = -262, DROPPED_AT = -138, FLEET_OWNER_SHIFT = 9, FLEET_OWNER_MASK = 7680, PARTS = 33717 };
  struct Fleet *fleet = fleet_at(fleet_far), *kept = &BP_LOCAL(struct Fleet, KEPT_AT), *dropped = &BP_LOCAL(struct Fleet, DROPPED_AT);
  memset(dropped, 0, sizeof *dropped);
  dropped->id = (uint16_t)(player << FLEET_OWNER_SHIFT) & FLEET_OWNER_MASK;
  dropped->flags = FLEET_FLAG_EMPTY;
  dropped->ship_count[n] = fleet->ship_count[n];
  *kept = *fleet;
  kept->ship_count[n] = 0;
  CALL(split_fleet_buffers_maybe, bp_near(KEPT_AT), bp_near(DROPPED_AT));
  *fleet = *kept;
  if (!fleet_is_shown() || kept->id != g_current_fleet_id) return;
  CALL(fleet_record_io, kept->id, DS_CURRENT_FLEET);
  CALL(show_selection_marks, 0, 0);
  after_ships_change();
  CALL(draw_pane, 0, PARTS);
  InvalidateRect(g_hwnd_info_panel, 0, 1);
}

/* remove_design_from_fleets: a design is deleted: its ships or starbases go away, and it leaves the production queues.
 * Tag: 10:0x748c FUN_1048_748c, FAR CDECL (design: from 16 on a starbase, player); no result. */
DECOMP(10, 0x748c, remove_design_from_fleets, FAR_CDECL)
void remove_design_from_fleets(int16_t design, uint16_t player)
{
  enum { FRAME = 264, PLANET_REPORT = 0, FLEET_REPORT = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (design >= STARBASE_DESIGN_BASE) {
    CALL(remove_starbase_design, (uint16_t)(design - STARBASE_DESIGN_BASE), player);
    CALL(report_changed, PLANET_REPORT, 1);
  } else {
    for (int16_t n = 0; n < (int16_t)g_fleet_count;) {
      uint32_t at = fleet_entry(g_fleet_table, (uint16_t)n);
      const struct Fleet *fleet = fleet_at(at);
      n++;
      if (fleet->owner != player || fleet_ships(fleet, (uint16_t)design) <= 0) continue;
      uint16_t other = 0;
      while (other < DESIGNS && (other == design || fleet->ship_count[other] == 0)) other++;
      if (other < DESIGNS) {
        drop_ships(at, (uint16_t)design, player);
        continue;
      }
      fleet_at(at)->ship_count[design] = 0;
      CALL(delete_fleet, fleet->id, 0, NOBODY);
      n--; /* the next fleet has moved to this place */
    }
    CALL(report_changed, FLEET_REPORT, 1);
  }
  CALL(remove_design_from_queues, (uint16_t)design);
  FRAME_LEAVE();
}

static inline uint8_t *queue_count(uint32_t queue) { return &FAR_AT(struct ProdQueueHdr, queue)->count; }
static bool has_queue(const struct Planet *planet) { return planet->queue != 0 && *queue_count(planet->queue) != 0; }
static bool builds_design(uint32_t entry, uint16_t design) { return prod_entry_class(entry) == PROD_CLASS_STARBASE && prod_entry_item(entry) == design; }

/* remove_design_from_queues: take a design out of the production queues of the player's planets; a queue that gets empty is freed.
 * Tag: 10:0x7680 FUN_1048_7680, FAR CDECL (design: from 16 on a starbase); no result. */
DECOMP(10, 0x7680, remove_design_from_queues, FAR_CDECL)
void remove_design_from_queues(uint16_t design)
{
  enum { FRAME = 16 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t end = planets_end();
  for (uint16_t at = g_planet_table; at < end; at = (uint16_t)(at + sizeof(struct Planet))) {
    struct Planet *planet = planet_at(at);
    if (!has_queue(planet) || planet->owner != g_current_player) continue;
    uint32_t queue = planet->queue;
    uint16_t kept = 0;
    for (uint16_t n = 0; n < *queue_count(queue); n++) {
      uint32_t entry = PROD_QUEUE_ENTRY(queue, n);
      if (!builds_design(entry, design)) PROD_QUEUE_ENTRY(queue, kept++) = entry;
    }
    if (kept == 0) {
      CALL(typed_array_free, ARG32(queue));
      planet->queue = 0;
    } else {
      *queue_count(queue) = (uint8_t)kept;
    }
  }
  if (g_selection_kind_maybe == KIND_PLANET && g_list_data_ptr_maybe != 0) {
    CALL(planet_record_io, g_cursor_planet_maybe, DS_CURSOR_PLANET);
    CALL(fill_production_list, g_production_list_box, ARG32(g_list_data_ptr_maybe), 0, 0);
  }
  FRAME_LEAVE();
}

/* count_queued_ships: how many ships or starbases of a design are in the production queues of the player's planets.
 * Tag: 10:0x77cc FUN_1048_77cc, FAR CDECL (design: from 16 on a starbase, out: near pointer); AX = the number, *out = 1 when one of them is partly built. */
DECOMP(10, 0x77cc, count_queued_ships, FAR_CDECL)
uint16_t count_queued_ships(uint16_t design, uint16_t begun_at)
{
  enum { DONE_PART = 133169152 }; /* bits 20 to 26 of an entry */
  uint16_t total = 0, end = planets_end();
  NEAR_AT(uint16_ua, begun_at) = 0;
  for (uint16_t at = g_planet_table; at < end; at = (uint16_t)(at + sizeof(struct Planet))) {
    const struct Planet *planet = planet_at(at);
    if (!has_queue(planet) || planet->owner != g_current_player) continue;
    for (uint16_t n = 0; n < *queue_count(planet->queue); n++) {
      uint32_t entry = PROD_QUEUE_ENTRY(planet->queue, n);
      if (!builds_design(entry, design)) continue;
      total = (uint16_t)(total + prod_entry_quantity(entry));
      if ((entry & DONE_PART) != 0) NEAR_AT(uint16_ua, begun_at) = 1;
    }
  }
  return total;
}

/* merge_fleet_into: put all ships of a fleet into another one.
 * Tag: 10:0x78b6 FUN_1048_78b6, FAR CDECL (target, source: far pointers, keep: 1 = only mark the source as empty, 0 = delete it); no result. */
DECOMP(10, 0x78b6, merge_fleet_into, FAR_CDECL)
void merge_fleet_into(uint32_t target_far, uint32_t source_far, uint16_t keep)
{
  enum { FRAME = 250, TARGET_AT = -250, SOURCE_AT = -126, FLEET_REPORT = 1, CHANGE = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *target = &BP_LOCAL(struct Fleet, TARGET_AT), *source = &BP_LOCAL(struct Fleet, SOURCE_AT);
  *target = *fleet_at(target_far);
  *source = *fleet_at(source_far);
  for (uint16_t n = 0; n < DESIGNS; n++) {
    target->ship_count[n] = (uint16_t)(target->ship_count[n] + source->ship_count[n]);
    source->ship_count[n] = 0;
  }
  CALL(split_fleet_buffers_maybe, bp_near(TARGET_AT), bp_near(SOURCE_AT));
  CALL(fleet_record_io, NOBODY, bp_near(TARGET_AT));
  CALL(fleet_record_io, NOBODY, bp_near(SOURCE_AT));
  if (keep != 0) {
    fleet_at(source_far)->flags |= FLEET_FLAG_EMPTY;
  } else {
    CALL(delete_fleet, source->id, KIND_FLEET, target->id);
    CALL(report_changed, FLEET_REPORT, CHANGE);
  }
  FRAME_LEAVE();
}

/* retarget_waypoints: a fleet is about to be deleted: the waypoints of all fleets that aim at it aim at another fleet or at the planet at its place, or else at
 * empty space.
 * Tag: 10:0x796c FUN_1048_796c, FAR CDECL (fleet: far pointer); no result. While it looks for the other thing it moves the fleet one light year away. For empty
 * space the game stores the number of the waypoint as the target. */
DECOMP(10, 0x796c, retarget_waypoints, FAR_CDECL)
void retarget_waypoints(uint32_t gone_far)
{
  enum { FRAME = 34, HIT_AT = -34 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (int16_t i = 0; i < (int16_t)g_fleet_count; i++) {
    uint32_t at = fleet_entry(g_fleet_table, (uint16_t)i);
    if (at == 0) break;
    const struct Fleet *fleet = fleet_at(at);
    if (fleet->waypoints == 0) continue;
    for (int16_t n = (int16_t)(fleet->waypoint_count - 1); n >= 0; n--) {
      struct Waypoint *waypoint = FLEET_WAYPOINT(fleet->waypoints, n);
      struct Fleet *gone = fleet_at(gone_far);
      if ((waypoint->flags & WAYPOINT_TARGET_MASK) != WAYPOINT_TARGET_FLEET || waypoint->target_id != gone->id) continue;
      uint32_t place = gone->xy;
      gone->x++;
      uint16_t kind = WAYPOINT_TARGET_SPACE, target = (uint16_t)n;
      if (CALL16(find_nearest_object, ARG32(place), NEAREST_EXACT | NEAREST_PLANETS | NEAREST_FLEETS, bp_near(HIT_AT)) != 0) {
        const struct NearestHit *hit = &BP_LOCAL(struct NearestHit, HIT_AT);
        bool to_fleet = (hit->kinds & NEAREST_FLEETS) != 0;
        kind = to_fleet ? WAYPOINT_TARGET_FLEET : WAYPOINT_TARGET_PLANET;
        target = to_fleet ? fleet_at(fleet_entry(g_fleet_table, hit->fleet))->id : hit->planet;
      }
      gone->x--;
      waypoint->target_id = target;
      waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TARGET_MASK) | kind);
    }
  }
  FRAME_LEAVE();
}

/* ---- What a part costs ---------------------------------------------------------------------------------------------------------------------------- */

#pragma pack(push, 1)
/* A part or hull, with its record in code segment 2. */
struct PartRef {
  uint16_t category;
  uint8_t item, count;
  uint32_t record; /* far pointer to a PartRecord */
};
#pragma pack(pop)
enum { COSTS = 4 }; /* the three minerals and the resources */
enum {
  PART_BEAM_WEAPON = 16, PART_TORPEDO = 32, PART_BOMB = 64, PART_ORBITAL = 512, PART_TERRAFORMING = 8192, PART_PLANETARY = 32768, LAST_STARGATE = 6,
  LAST_FIXED_PLANETARY = 13
};

/* By how many levels the player's technology is above what the part needs, in the field where it is the least. */
static int16_t levels_above(const struct PartRecord *part, const struct Player *player) {
  enum { MOST_LEVELS = 100 };
  int16_t least = MOST_LEVELS;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    int16_t above = (int16_t)(player->tech_levels[field] - part->tech[field]);
    if (part->tech[field] > 0 && above < least) least = above;
  }
  if (least != MOST_LEVELS) return least;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++)
    if (player->tech_levels[field] < least) least = player->tech_levels[field];
  return least;
}

/* The percentage by which a part gets cheaper with better technology. */
static int16_t miniaturization(int16_t levels, bool bleeding_edge) {
  enum { MOST_LEVELS = 19, EACH = 4, MOST = 75, BLEEDING_EACH = 5, BLEEDING_MOST = 80 };
  if (levels > MOST_LEVELS) levels = MOST_LEVELS;
  int16_t percent = (int16_t)(levels * (bleeding_edge ? BLEEDING_EACH : EACH)), most = bleeding_edge ? BLEEDING_MOST : MOST;
  return percent < most ? percent : most;
}

static void cut_costs(uint16_ua *costs, uint16_t shift) {
  for (uint16_t n = 0; n < COSTS; n++) costs[n] = (uint16_t)(costs[n] - (costs[n] >> shift));
}

/* What the traits of the race change: a quarter more or less for its special parts, half the price for cheap engines. */
static void apply_race_prices(const struct PartRef *ref, uint16_t race, uint16_ua *costs) {
  enum { QUARTER = 2, HALF = 1, RESOURCES = 3 };
  bool weapon = ref->category == PART_BEAM_WEAPON || ref->category == PART_TORPEDO || ref->category == PART_BOMB;
  bool stargate = ref->category == PART_ORBITAL && ref->item <= LAST_STARGATE;
  if (weapon || stargate || ref->category == PART_TERRAFORMING) {
    uint16_t trait = CALL16(race_attribute, race, RACE_ATTR_PRIMARY_TRAIT);
    if ((stargate && trait == PRIMARY_TRAIT_INTERSTELLAR_TRAVELER) || (weapon && trait == PRIMARY_TRAIT_WAR_MONGER)) {
      cut_costs(costs, QUARTER);
    } else if (weapon && trait == PRIMARY_TRAIT_INNER_STRENGTH) {
      for (uint16_t n = 0; n < COSTS; n++) costs[n] = (uint16_t)(costs[n] + (costs[n] >> QUARTER));
    } else if (ref->category == PART_TERRAFORMING && trait == PRIMARY_TRAIT_CLAIM_ADJUSTER) {
      costs[RESOURCES] >>= HALF;
    }
  } else if (ref->category == PART_ENGINE && CALL16(race_has_trait, race, RACE_TRAIT_CHEAP_ENGINES) != 0) {
    cut_costs(costs, HALF);
  }
}

static bool needs_technology(const struct PartRecord *part) {
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++)
    if (part->tech[field] > 0) return true;
  return false;
}

/* part_cost: what a part or hull costs a player: the prices of its record, less for technology above what it needs and changed by the traits of the race.
 * With bleeding edge technology a part costs twice as much until the player is one level above it.
 * Tag: 10:0x7a92 FUN_1048_7a92, FAR CDECL (player: -1 = the prices of the record, part: near pointer to a PartRef, costs: near pointer to four words); no
 * result. Bit 6 of g_ui_flags_d says that the price is doubled. For terraforming and most planetary parts, which never get cheaper, the game decides that from
 * a local it has not set. */
DECOMP(10, 0x7a92, part_cost, FAR_CDECL)
void part_cost(int16_t player, uint16_t ref_at, uint16_t costs_at)
{
  enum { FRAME = 16, CHEAPER_AT = -6, DOUBLED = 64, NO_DOUBLING = 8, HUNDRED = 100, NO_PLAYER_GIVEN = -1 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct PartRef *ref = &NEAR_AT(struct PartRef, ref_at);
  const struct PartRecord *part = LIN(ref->record);
  uint16_ua *costs = &NEAR_AT(uint16_ua, costs_at);
  for (uint16_t n = 0; n < MINERAL_COUNT; n++) costs[n] = part->minerals[n];
  costs[MINERAL_COUNT] = part->resources;
  if (player == NO_PLAYER_GIVEN) {
    FRAME_LEAVE();
    return;
  }

  uint16_t race = (uint16_t)(DS_PLAYERS + player * (int16_t)sizeof(struct Player));
  int16_ua *cheaper = &BP_LOCAL(int16_ua, CHEAPER_AT);
  bool fixed_price = (ref->category & PART_TERRAFORMING) != 0 || ((ref->category & PART_PLANETARY) != 0 && ref->item <= LAST_FIXED_PLANETARY);
  if (!fixed_price) {
    *cheaper = levels_above(part, &NEAR_AT(struct Player, race));
    if (*cheaper >= 1) {
      *cheaper = miniaturization(*cheaper, CALL16(race_has_trait, race, RACE_TRAIT_BLEEDING_EDGE) != 0);
      for (uint16_t n = 0; n < COSTS; n++) {
        if (costs[n] == 0) continue;
        costs[n] = (uint16_t)(costs[n] - MulDiv((int16_t)costs[n], *cheaper, HUNDRED));
        if (costs[n] == 0) costs[n] = 1;
      }
    }
  }
  apply_race_prices(ref, race, costs);
  if (*cheaper < 1 && CALL16(race_has_trait, race, RACE_TRAIT_BLEEDING_EDGE) != 0 && (g_ui_flags_e_maybe & NO_DOUBLING) == 0 && needs_technology(part)) {
    g_ui_flags_d_maybe |= DOUBLED;
    for (uint16_t n = 0; n < COSTS; n++) costs[n] = (uint16_t)(costs[n] << 1);
  } else {
    g_ui_flags_d_maybe &= (uint8_t)~DOUBLED;
  }
  FRAME_LEAVE();
}
