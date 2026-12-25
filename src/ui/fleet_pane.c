/* Decompiled code segment 10 (NE segment 10, selector 0x0050): the pane of the selected fleet. Its tiles (waypoints, waypoint task, location, fuel
 * and cargo, composition), what the controls of the pane do, the fleet the pane shows, the mouse in the pane
 * and the lists of its controls.
 * The rest of the segment: game/fleet_rules.c (capacity, range, fuel, removing designs, part cost), ui/cargo_dialog.c (moving cargo and ships). */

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
#include "src/ui/fleet_pane_shared.h"
enum { FLEET_FLAG_REPEAT_ORDERS = 0x02, REPEAT_SHIFT = 1 };
/* The places of the fleet tiles that the mouse can hit, besides those of pane.h. */
enum { SPOT_WARP = 0, SPOT_FUEL = 2, SPOT_CARGO = 3, SPOT_TRANSPORT_MARKER = 5, SPOT_WAYPOINT_MARKER = 12, SPOT_PATROL_WARP = 18 };
/* The parameters of the tasks without cargo are kept in the first two cargo orders of the waypoint. */
enum { TASK_YEARS_OR_PLAYER = 0, TASK_PATROL_RANGE = 1 };
enum { DS_CARGO_UNIT_NAMES = 2918 }; /* g_cargo_unit_names */
static inline struct Waypoint *current_waypoint(int16_t n) { return FLEET_WAYPOINT(current_fleet()->waypoints, n); }
static inline uint16_t waypoint_task(const struct Waypoint *w) { return w->flags & WAYPOINT_TASK_MASK; }
static inline uint16_t waypoint_target_kind(const struct Waypoint *w) { return (w->flags & WAYPOINT_TARGET_MASK) >> 8; }
static inline bool is_compact(void) { return (g_program_flags_c & FLAG_C_COMPACT_PANE) != 0; }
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
    uint16_t length = load_value((int16_t)g_selected_waypoint_index > 0 ? COMING_FROM : NEXT_WAYPOINT);
    TextOut(dc, left, y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  }

  /* the waypoint before the selected one, or, for the first one, the one after it */
  use_plain(dc);
  struct Waypoint *from = &BP_LOCAL(struct Waypoint, FROM_AT);
  uint16_t target = DS_EMPTY_TEXT;
  int16_t shown = 0, index = (int16_t)g_selected_waypoint_index;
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
  if ((int16_t)current_fleet()->waypoint_count <= 1 || g_selected_waypoint_index == 0) remove_spot(SPOT_WARP);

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
    if (g_selected_waypoint_index != 0) {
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
  ShowWindow(g_hwnd_amount_edit, SW_HIDE);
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
  SetWindowPos(g_hwnd_amount_edit, 0, (int16_t)(area->right - column - 4), area->y, edit_width, (int16_t)g_combo_height, flags);
  EnableWindow(g_hwnd_amount_edit, amount);
  ShowWindow(g_hwnd_amount_edit, SW_SHOW);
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
      if (waypoint_target_kind(current_waypoint((int16_t)g_selected_waypoint_index)) == (WAYPOINT_TARGET_FLEET >> 8)) break;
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
  const struct Waypoint *waypoint = current_waypoint((int16_t)g_selected_waypoint_index);
  uint32_t planet = 0;
  if (waypoint_target_kind(waypoint) == (WAYPOINT_TARGET_PLANET >> 8)) planet = CALL(planet_by_id, waypoint->target_id);

  if (task == WAYPOINT_TASK_TRANSPORT) {
    show_transport_controls(dc, &area);
  } else {
    ShowWindow(g_order_combos[CARGO_COMBO], SW_HIDE);
    ShowWindow(g_hwnd_amount_edit, SW_HIDE);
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
  uint16_t title = fleet->planet_id != NOBODY ? CALL16(planet_name_text, fleet->planet_id | PLANET_NAME) : game_text(DEEP_SPACE);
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
  EnableWindow(g_pane_buttons[PANE_GOTO], fleet->planet_id != NOBODY && g_current_planet_owner == g_current_player);
  uint16_t text = game_text(fleet->planet_id != NOBODY ? TRANSFER : JETTISON);
  SetWindowText(g_pane_buttons[PANE_JETTISON], ds_far(text));
  if (fleet->planet_id == NOBODY) {
    uint32_t objects = MK_FP(g_map_objects_segment, g_map_objects);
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

/* The id of the other thing picked in the list of the fleets here: fills FOUND_AT and returns false when nothing is picked. */
static bool picked_thing_here(void) {
  uint32_t line = SendMessage(g_fleets_combo, CB_GETCURSEL, 0, 0);
  if (line == UINT32_MAX) return false;
  return CALL16(nth_object_at_place, g_current_planet_id, (uint16_t)line, bp_near(FOUND_AT), g_current_fleet_id) != 0;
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
  INFO_DWORD(INFO_DESIGN) = ds_far((uint16_t)(design * sizeof(struct ShipDesign) + DS_DESIGNS));
  INFO_WORD(INFO_IS_FOREIGN) = 0;
  INFO_WORD(INFO_SHOWS_DAMAGE) = 1;
  INFO_WORD(INFO_IS_TOKEN) = 0;
  INFO_WORD(INFO_FROM_MAP) = 0;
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
  if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) CALL(next_tutorial_step);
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
  struct Waypoint *waypoint = current_waypoint((int16_t)g_selected_waypoint_index);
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
      current_waypoint((int16_t)g_selected_waypoint_index)->target_id = fleet_at(other)->id;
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
  struct Waypoint *waypoint = current_waypoint((int16_t)g_selected_waypoint_index);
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
    current_waypoint((int16_t)g_selected_waypoint_index)->cargo_orders[TASK_PATROL_RANGE] = (uint16_t)line;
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
  struct Waypoint *waypoint = current_waypoint((int16_t)g_selected_waypoint_index);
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
  GetWindowText(g_hwnd_amount_edit, bp_far(TYPED_AT), TYPED_SIZE);
  int16_t typed = CALLS(crt_atoi, bp_near(TYPED_AT));
  int16_t value = typed < 0 ? 0 : typed;
  int16_t most = percent ? MOST_PERCENT : MOST_AMOUNT;
  if (value > most) value = most;
  if (value != typed) {
    CALL(show_message, BAD_AMOUNT, ICON_STOP);
    print_int(ds_far(DS_TEXT_BUFFER), g_fmt_int, (uint16_t)value);
    SetWindowText(g_hwnd_amount_edit, ds_far(DS_TEXT_BUFFER));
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
    if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) CALL(next_tutorial_step);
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
  } else if (control == g_hwnd_amount_edit && code == EN_CHANGE) {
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
    else if (g_selection_kind == KIND_FLEET && fleet_at(found)->xy == current_fleet()->xy) previous = g_current_fleet_id;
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
  uint16_t current = g_selection_kind == KIND_FLEET ? g_current_fleet_id : NOBODY;
  uint16_t line = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint32_t table = g_fleet_table;
    for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
      const struct Fleet *fleet = fleet_at(fleet_entry(table, (uint16_t)n));
      if (fleet->id == id) break;
      if (fleet->xy == g_selected_object_xy && fleet->id != current) line++;
    }
  }
  SendMessage(g_fleets_combo, CB_SETCURSEL, line, 0);
  CALL(draw_pane, 0, PARTS);
  FRAME_LEAVE();
}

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
    const struct Waypoint *waypoint = current_waypoint((int16_t)g_selected_waypoint_index);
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
    uint16_t slot = CALL16(fleet_main_design, ARG32(fleet), bp_near(KINDS_ARGUMENT_AT));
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

/* ---- The mouse in the pane ----------------------------------------------------------------------------------------------------------------- */

enum { FIXED_ORDER_SETS = 4, CARGO_KINDS = 5 };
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
static inline struct Waypoint *selected_waypoint(void) { return current_waypoint((int16_t)g_selected_waypoint_index); }
static inline struct Fleet *other_fleet(void) { return &BP_LOCAL(struct Fleet, OTHER_FLEET_AT); }
static bool point_in_spot(uint16_t spot) { return PtInRect(ds_far(spot_at(spot)), BP_LOCAL(uint32_ua, POINT_AT)) != 0; }
static void show_help_at_point(void) { CALL(show_info_popup, g_hwnd_command_pane, ARG32(BP_LOCAL(uint32_ua, POINT_AT))); }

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
  int16_t choice = CALLS(popup_menu_choose, g_hwnd_command_pane, ARG32(BP_LOCAL(uint32_ua, POINT_AT)), count, 0, bp_near(LABELS_AT), NO_CHECK, 1);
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

static inline uint32_ua *target_entry(int16_t n) { return &BP_LOCAL(uint32_ua, TARGETS_AT + 4 * n); }

/* List the fleets, then the map objects at the place of the waypoint behind the planet or the empty space there. Result: the number of
 * entries; *checked becomes the entry of the fleet the waypoint aims at. */
static int16_t list_targets(const struct Waypoint *waypoint, uint16_t *checked) {
  const struct NearestHit *here = &BP_LOCAL(struct NearestHit, HERE_AT);
  *target_entry(0) = here->planet == NOBODY ? THING_IS_SPACE : (uint32_t)(int32_t)(int16_t)here->planet;
  *target_entry(1) = UINT32_MAX;
  int16_t count = 2;
  for (int16_t n = 0; n < (int16_t)g_fleet_count && count < TARGETS_MOST; n++) {
    uint32_t at = fleet_entry(g_fleet_table, (uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = fleet_at(at);
    if (fleet->xy != here->position || fleet->id == g_current_fleet_id) continue;
    if (waypoint_target_kind(waypoint) == WAYPOINT_TARGET_FLEET >> 8 && fleet->id == waypoint->target_id) *checked = (uint16_t)count;
    *target_entry(count++) = (uint32_t)(int32_t)(int16_t)fleet->id | THING_IS_FLEET;
  }
  if (count == 2) count = 1; /* no line below a single entry */
  bool line_drawn = false;
  uint16_t end = (uint16_t)(g_map_objects + g_map_object_count * sizeof(struct MapObject));
  for (uint16_t at = g_map_objects; at < end && count < TARGETS_MOST; at = (uint16_t)(at + sizeof(struct MapObject))) {
    const struct MapObject *object = FAR_REC(struct MapObject, g_map_objects_segment, at);
    if (object->xy != here->position) continue;
    if (!line_drawn) *target_entry(count++) = UINT32_MAX;
    line_drawn = true;
    if (count >= TARGETS_MOST) break;
    *target_entry(count++) = object->id_kind | (uint32_t)THING_IS_MAP_OBJECT;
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
  int16_t choice = CALLS(popup_menu_choose, g_hwnd_command_pane, ARG32(BP_LOCAL(uint32_ua, POINT_AT)), (uint16_t)count, bp_near(TARGETS_AT), 0, checked, 1);
  if (choice < 0) return;
  uint32_t target = *target_entry(choice);
  uint16_t id = (uint16_t)target;
  if (choice == 0 && target == THING_IS_SPACE) {
    kind = WAYPOINT_TARGET_SPACE;
    id = NOBODY;
  } else if ((target & THING_IS_MAP_OBJECT) != 0) {
    kind = WAYPOINT_TARGET_MAP_OBJECT;
  } else if ((target & THING_IS_FLEET) != 0) {
    kind = WAYPOINT_TARGET_FLEET;
  } else {
    kind = WAYPOINT_TARGET_PLANET;
    id = (uint16_t)*target_entry(0);
  }
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TARGET_MASK) | kind);
  waypoint->target_id = id;
  save_current_fleet();
  CALL(fill_waypoint_list);
  CALL(select_waypoint_line, g_selected_waypoint_index);
}

/* A click at the cargo gauge of the fleet: the transfer dialog with the planet or with empty space; not when a mineral packet is here. */
static void transfer_with_planet_or_space(void) {
  if (current_fleet()->planet_id != NOBODY) {
    CALL(open_cargo_dialog, g_current_fleet_id, KIND_FLEET, current_fleet()->planet_id, KIND_PLANET, 0);
    return;
  }
  uint16_t end = (uint16_t)(g_map_objects + g_map_object_count * sizeof(struct MapObject));
  for (uint16_t at = g_map_objects; at < end; at = (uint16_t)(at + sizeof(struct MapObject))) {
    const struct MapObject *object = FAR_REC(struct MapObject, g_map_objects_segment, at);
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
  if (CALL16(nth_object_at_place, g_current_planet_id, (uint16_t)line, bp_near(OTHER_THING_AT), shown) == 0) return;
  CALL(open_cargo_dialog, g_selected_object_id, g_selection_kind, BP_LOCAL(uint16_ua, OTHER_THING_AT), BP_LOCAL(uint16_ua, OTHER_THING_AT + 2), 0);
}

/* The fuel gauge of the other fleet here moves fuel between it and the shown one. False when it is not a fleet of the player. */
static bool start_fuel_drag(struct GaugeDrag *drag) {
  bool two_fleets = fleet_is_shown();
  uint16_t place = two_fleets ? current_fleet()->planet_id : g_current_planet_id, shown = two_fleets ? g_current_fleet_id : NOBODY;
  uint16_t line = (uint16_t)SendMessage(g_fleets_combo, CB_GETCURSEL, 0, 0);
  CALL(nth_object_at_place, place, line, bp_near(OTHER_THING_AT), shown);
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
        if ((panel_kind & KIND_PLANET) != 0 && g_selected_planet == g_current_planet_id) CALL(invalidate_info_areas);
      }
      break;
  }
}

/* Follow the mouse until its button is released. The result is that of the last API call. */
static uint16_t run_drag(struct GaugeDrag *drag) {
  const RectUA *gauge = pane_spot(drag->spot);
  int32_t width = (int16_t)(gauge->right - gauge->left - 2), half_step = idiv32(width, add32(drag->total, 1)) >> 1;
  uint16_t dc = GetDC(g_hwnd_command_pane);
  SetCapture(g_hwnd_command_pane);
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
  return (uint16_t)ReleaseDC(g_hwnd_command_pane, dc);
}

/* fleet_pane_mouse: the mouse is over the tiles of the pane of the selected fleet, or over the gauges it shares with the pane of a planet: open the
 * menus of the blue diamonds (right button) or their help (left button), open the transfer dialog, or drag a gauge.
 * Tag: 10:0x4e38 FUN_1048_4e38, FAR CDECL (x, y, keys: not used, asking: 1 = give the cursor only, right: 1 = the right button); AX = a cursor or 0;
 * after a drag the result of ReleaseDC. The original also has code for dragging the fleet's own fuel gauge, which nothing starts. */
DECOMP(10, 0x4e38, fleet_pane_mouse, FAR_CDECL)
uint16_t fleet_pane_mouse(uint16_t x, uint16_t y, uint16_t keys, uint16_t asking, uint16_t right)
{
  enum { DIAMOND_HELP = 393, HELP_WIDTH = 180 };
  (void)x, (void)y, (void)keys;
  FRAME_ENTER_REGS(MOUSE_FRAME, 2);
  uint16_t answer = 0;
  bool orders_diamond = false, waypoint_diamond = false;
  if (g_selection_kind != 0) {
    orders_diamond = point_in_spot(SPOT_TRANSPORT_MARKER);
    waypoint_diamond = !orders_diamond && point_in_spot(SPOT_WAYPOINT_MARKER);
  }
  if (g_selection_kind == 0) {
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
      INFO_WORD(INFO_TEXT_WIDTH) = HELP_WIDTH;
      INFO_WORD(INFO_TEXT) = DS_LONG_TEXT;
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
  CALL(select_waypoint_line, g_selected_waypoint_index);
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
    SetWindowText(g_hwnd_amount_edit, ds_far(DS_TEXT_BUFFER));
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

/* delete_selected_waypoint: delete the selected waypoint of the fleet, and the next one too when the fleet would then go from a place to the same
 * place. The first waypoint, where the fleet is, cannot be deleted.
 * Tag: 10:0x606a FUN_1048_606a, FAR CDECL (go_back: 0 = select the waypoint that followed, else the one before); no result. */
DECOMP(10, 0x606a, delete_selected_waypoint, FAR_CDECL)
void delete_selected_waypoint(uint16_t go_back)
{
  enum { FRAME = 50, NEAREST_AT = -46, CORNERS_AT = -30, AREA_AT = -18, SELECT_AGAIN = 65534 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = current_fleet();
  int16_t index = (int16_t)g_selected_waypoint_index;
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
  close_waypoint_gap(fleet, (int16_t)g_selected_waypoint_index);
  count_one_waypoint_less(fleet);
  g_selected_waypoint_index--;
  index = (int16_t)g_selected_waypoint_index;
  if ((int16_t)(fleet->waypoint_count - 1) > index &&
      waypoint_position(current_waypoint((int16_t)(index + 1))) == waypoint_position(current_waypoint(index))) {
    close_waypoint_gap(fleet, (int16_t)(index + 1));
    count_one_waypoint_less(fleet);
  }
  if (go_back == 0 && (int16_t)(fleet->waypoint_count - 1) > index) g_selected_waypoint_index++;
  CALL(show_selection_marks, 0, 0);
  save_current_fleet();
  uint32_t place = waypoint_position(selected_waypoint());
  CALL(find_nearest_object, ARG32(place), NEAREST_EXACT | NEAREST_ALL_KINDS, bp_near(NEAREST_AT));
  g_selected_waypoint_index = SELECT_AGAIN;
  CALL(select_place, bp_near(NEAREST_AT), 1);
  if ((g_view_flags & VIEW_FLEET_PATHS) != 0) {
    for (int16_t n = 0; n < corner_count; n++) CALL(map_to_window, bp_near((int16_t)(CORNERS_AT + 4 * n)));
    CALL(rect_around_points, bp_near(AREA_AT), bp_near(CORNERS_AT), (uint16_t)corner_count);
    InvalidateRect(g_hwnd_map, bp_far(AREA_AT), 1);
  }
  FRAME_LEAVE();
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
