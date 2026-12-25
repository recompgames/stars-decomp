/* Decompiled code segment 10, part of it: moving cargo and ships. The rest of the segment: ui/fleet_pane.c, game/fleet_rules.c.
 * Oracle: the original machine code, diffed by tests/scenarios/ui/test_fleet_pane.c. */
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
  if (g_selection_kind == KIND_PLANET) {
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
    BP_LOCAL(uint32_ua, MAP_POINT_AT) = g_selected_object_xy;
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
  if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) CALL(next_tutorial_step);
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
    if (!nothing_split) CALL(share_out_damage_and_cargo, record_of_side(0), record_of_side(1));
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
  enum { SHIPS_TOPIC = 1080, CARGO_TOPIC = 1075 };
  WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, moves_ships() ? SHIPS_TOPIC : CARGO_TOPIC);
}

/* TRANSFERDLG: the dialog that moves cargo or ships between two things.
 * Tag: 10:0x3580 TRANSFERDLG, FAR PASCAL (window, message, wParam, lParam); AX = 1 when the message was handled. */
DECOMP(10, 0x3580, TRANSFERDLG, FAR_PASCAL)
uint16_t TRANSFERDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 40, PAINT_AT = -40, CLIENT_AT = -8, SHIPS_TITLE = 854, DS_DIALOG_PLACE = 2388 };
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
      } else if (wParam == ID_HELP) {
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
    uint16_t title = planet->id != NOBODY ? CALL16(planet_name_text, planet->id) : game_text(SPACE_TITLE);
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
