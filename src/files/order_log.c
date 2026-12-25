/* Decompiled code segment 9, part of it: log of the player's orders, replay, order and history files. The rest of the segment: ui/planet_pane.c, game/planet_economy.c.
 * Oracle: the original machine code, diffed by tests/scenarios/ui/test_planet_pane.c. */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/fp80.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/mem.h"
#include "runtime/user.h"
#include "src/crt34.h"
#include "src/info.h"
#include "src/pane.h"
#include "src/ui/planet_pane_shared.h"

/* ---- The log of the player's orders ---------------------------------------------------------------------------------------------------------- */

/* Every order the player gives becomes a record of g_order_log: a header word (BLOCK_MAKE(kind, length), LOG_* kinds) and its data. The log is the
 * body of the orders file. Carrying it out again brings a turn that was just loaded to the state in which the player left it, and it is how the host
 * learns what the players want. */
enum {
  FLEET_REGROUPED = 1 << 21,    /* Fleet.state_flags: a split or a merge made this fleet what it is */
  
  DS_WAITING_CARGO = 0x2744, DS_WAITING_SHIPS = 0x276e,
  HEADER_SIZE = 2, NO_ORDER = 0xffff, CARGO_KINDS = 5
};

#pragma pack(push, 1)
/* What changed on board of a thing: OBJECT_* kind; amounts of CARGO_* kinds. */
struct CargoChange { uint16_t id, kind; int32_t amount[CARGO_KINDS]; };
struct ShipsChange { uint16_t id, kind; int16_t count[FLEET_DESIGN_SLOTS]; };
/* The data of the orders. kinds: the OBJECT_* kind of `from` in the low half, that of `to` in the high half. which: one bit per amount that follows. */
struct ShipsOrder { uint16_t from, to; uint8_t kinds; uint16_t which; int16_t counts[FLEET_DESIGN_SLOTS]; };
struct WaypointOrder { uint16_t fleet, number; struct Waypoint waypoint; };
struct ValueOrder { uint16_t id, value; };
struct SettingsOrder { uint16_t planet; uint32_t settings; };
struct TaskOrder { uint16_t fleet, waypoint, task; };
struct NameOrder { uint16_t id, kind; uint8_t packed_length, text[33]; };
/* The block in front of the log in an orders file. */
struct OrdersInfo { uint16_t log_length; uint32_t key; uint8_t computer[11]; };
#pragma pack(pop)
_Static_assert(sizeof(struct CargoChange) == 24 && sizeof(struct ShipsChange) == 36 && sizeof(struct WaypointOrder) == 22, "9:0x59d2");
_Static_assert(sizeof(struct OrdersInfo) == 17, "9:0x78a0, 9:0x651e");

static bool making_turns(void) { return (g_program_flags_a & FLAG_A_MAKING_TURNS) != 0; }

static void tutorial_saw_order(void)
{
  if ((g_program_flags_b & FLAG_B_TUTORIAL) == 0 || g_current_player != 0) return;
  g_tutorial_flags |= TUTORIAL_CHECK_DUE;
  CALL(next_tutorial_step);
}

/* set_game_changed: remember whether there are orders that no file holds yet.
 * Tag: 9:0x641c FUN_1040_641c, FAR CDECL (changed); no result. The message pane shows the difference. */
DECOMP(9, 0x641c, set_game_changed, FAR_CDECL)
void set_game_changed(uint16_t changed)
{
  FRAME_ENTER(0);
  if (g_unsaved_changes != changed) {
    g_unsaved_changes = changed;
    if (g_computer_player_runs == 0) CALL(update_message_controls, g_hwnd_message_window);
  }
  FRAME_LEAVE();
}

/* log_order: append an order to the log.
 * Tag: 9:0x6372 FUN_1040_6372, FAR CDECL (kind: LOG_*, length, data: near pointer); no result.
 * Nothing is logged while the log itself is carried out. A full log is only reported: the order is still written behind it. */
DECOMP(9, 0x6372, log_order, FAR_CDECL)
void log_order(uint16_t kind, uint16_t length, uint16_t data)
{
  enum { FRAME = 6, LOG_SIZE = 32000, LOG_IS_FULL = 16 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_order_log_closed == 0) {
    if ((int16_t)(length + g_order_log_length + HEADER_SIZE) > LOG_SIZE) CALL(show_message, LOG_IS_FULL, MB_ICONHAND);
    CALL(set_game_changed, 1);
    g_last_order_at = g_order_log_length;
    uint32_t record = g_order_log + g_last_order_at;
    *FAR_AT(uint16_ua, record) = BLOCK_MAKE(kind, length);
    if ((int16_t)length > 0) memcpy(LIN(record + HEADER_SIZE), LINN(data), length);
    g_order_log_length = (uint16_t)(g_order_log_length + length + HEADER_SIZE);
    if (kind != 0) g_last_order_header = BLOCK_MAKE(kind, length);
  }
  FRAME_LEAVE();
}

/* read_last_order: the newest order of the log.
 * Tag: 9:0x643e FUN_1040_643e, FAR CDECL (header: out, near pointer, data: out, near pointer); AX = 0 when there is none. */
DECOMP(9, 0x643e, read_last_order, FAR_CDECL)
uint16_t read_last_order(uint16_t header, uint16_t data)
{
  if (g_last_order_at == NO_ORDER) return 0;
  uint32_t record = g_order_log + g_last_order_at;
  uint16_t word = *FAR_AT(uint16_ua, record);
  NEAR_AT(uint16_ua, header) = word;
  memcpy(LINN(data), LIN(record + HEADER_SIZE), BLOCK_SIZE(word));
  return 1;
}

/* Is the newest order of this kind? Its data is then at g_block_data. header_at: a word in the frame. */
static bool last_order_is(uint16_t kind, int16_t header_at)
{
  return CALL16(read_last_order, bp_near(header_at), DS_BLOCK_DATA) != 0 && BLOCK_TYPE(BP_LOCAL(uint16_ua, header_at)) == kind;
}
/* The order that follows says the same again with a newer value. */
static void replace_last_order(void) { g_order_log_length = g_last_order_at; }

/* take_back_last_order: remove the newest order from the log.
 * Tag: 9:0x635e FUN_1040_635e, FAR CDECL (); no result. The one caller (10:0x319a) passes the kind, which is not read. */
DECOMP(9, 0x635e, take_back_last_order, FAR_CDECL)
void take_back_last_order(void)
{
  uint16_t length = BLOCK_SIZE(g_last_order_header);
  g_order_log_length = (uint16_t)(g_order_log_length - (length + HEADER_SIZE));
  g_last_order_header = length;
}

/* log_transfer: log that cargo went from one thing to another.
 * Tag: 9:0x6136 FUN_1040_6136, FAR CDECL (from, to: near pointers to a CargoChange); no result.
 * The amounts are the changes of `from`; the greatest decides whether bytes, words or longs are written. A bug of the game is
 * kept: its record has room for four longs, and the upper half of a fifth one is written over the kind of the order. */
DECOMP(9, 0x6136, log_transfer, FAR_CDECL)
void log_transfer(uint16_t from_at, uint16_t to_at)
{
  enum { FRAME = 32, ORDER_AT = -32, FOUR_LONGS = 16, HIGH_WORD = 16 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct CargoChange *from = &NEAR_AT(struct CargoChange, from_at), *to = &NEAR_AT(struct CargoChange, to_at);
  int32_t greatest = 0;
  uint8_t which = 0;
  for (uint16_t cargo = 0; cargo < CARGO_KINDS; cargo++) {
    int32_t amount = from->amount[cargo];
    if (amount != 0) which |= (uint8_t)(1 << cargo);
    if (amount < 0) amount = sub32(0, amount);
    if (amount > greatest) greatest = amount;
  }
  if (which != 0) {
    struct CargoOrder *order = &BP_LOCAL(struct CargoOrder, ORDER_AT);
    uint16_t kind = greatest <= INT8_MAX ? LOG_CARGO_BYTES : greatest <= INT16_MAX ? LOG_CARGO_WORDS : LOG_CARGO_LONGS;
    uint16_t size = kind == LOG_CARGO_BYTES ? sizeof(int8_t) : kind == LOG_CARGO_WORDS ? sizeof(int16_t) : sizeof(int32_t), used = 0;
    order->from = from->id;
    order->to = to->id;
    order->kinds = (uint8_t)((from->kind & 15) | to->kind << 4);
    order->which = which;
    for (uint16_t cargo = 0; cargo < CARGO_KINDS; cargo++) {
      if (from->amount[cargo] == 0) continue;
      memcpy(order->amounts + used, &from->amount[cargo], size);
      used = (uint16_t)(used + size);
    }
    if (kind == LOG_CARGO_LONGS && used > FOUR_LONGS) kind = (uint16_t)((uint32_t)from->amount[CARGO_KINDS - 1] >> HIGH_WORD);
    CALL(log_order, kind, offsetof(struct CargoOrder, amounts) + used, bp_near(ORDER_AT));
  }
  FRAME_LEAVE();
}

/* log_ship_move: log that ships went from one fleet to another.
 * Tag: 9:0x62ac FUN_1040_62ac, FAR CDECL (from, to: near pointers to a ShipsChange); no result. The counts are the changes of `from`. */
DECOMP(9, 0x62ac, log_ship_move, FAR_CDECL)
void log_ship_move(uint16_t from_at, uint16_t to_at)
{
  enum { FRAME = 54, ORDER_AT = -54 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct ShipsChange *from = &NEAR_AT(struct ShipsChange, from_at), *to = &NEAR_AT(struct ShipsChange, to_at);
  struct ShipsOrder *order = &BP_LOCAL(struct ShipsOrder, ORDER_AT);
  uint16_t which = 0, moved = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++)
    if (from->count[slot] != 0) which |= (uint16_t)(1 << slot);
  if (which != 0) {
    order->from = from->id;
    order->to = to->id;
    order->kinds = (uint8_t)((from->kind & 15) | to->kind << 4);
    order->which = which;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++)
      if (from->count[slot] != 0) order->counts[moved++] = from->count[slot];
    CALL(log_order, LOG_MOVE_SHIPS, offsetof(struct ShipsOrder, counts) + moved * sizeof(int16_t), bp_near(ORDER_AT));
  }
  FRAME_LEAVE();
}

/* A transfer changes two things, and each reports its own half. The first half waits; the second makes the order. */
static void half_of_transfer(uint16_t change_at)
{
  if (g_cargo_change_waits != 0) {
    CALL(log_transfer, DS_WAITING_CARGO, change_at);
    g_cargo_change_waits = 0;
  } else {
    NEAR_AT(struct CargoChange, DS_WAITING_CARGO) = NEAR_AT(struct CargoChange, change_at);
    g_cargo_change_waits = 1;
  }
}
static void half_of_ship_move(uint16_t change_at)
{
  if (g_ships_change_waits != 0) {
    CALL(log_ship_move, DS_WAITING_SHIPS, change_at);
    g_ships_change_waits = 0;
  } else {
    NEAR_AT(struct ShipsChange, DS_WAITING_SHIPS) = NEAR_AT(struct ShipsChange, change_at);
    g_ships_change_waits = 1;
  }
}

static int32_t fleet_cargo(const struct Fleet *fleet, uint16_t cargo) { return (int32_t)(cargo == CARGO_FUEL ? fleet->fuel : fleet->cargo[cargo]); }

/* The parts of log_fleet_changes; they work in its frame. */
enum { FLEET_RECORD_AT = -36, FLEET_VALUE_AT = -14, FLEET_HEADER_AT = -10 };

static void log_fleet_value(uint16_t kind, uint16_t fleet, uint16_t value)
{
  BP_LOCAL(struct ValueOrder, FLEET_VALUE_AT) = (struct ValueOrder){fleet, value};
  CALL(log_order, kind, sizeof(struct ValueOrder), bp_near(FLEET_VALUE_AT));
}

static void log_waypoints(const struct Fleet *before, const struct Fleet *after)
{
  enum { TWO_WAYPOINTS = 0x8000 };
  int16_t had = (int16_t)before->waypoint_count, has = (int16_t)after->waypoint_count, added = (int16_t)(has - had), first = 0;
  while (first < had && first < has &&
         memcmp(FLEET_WAYPOINT(before->waypoints, first), FLEET_WAYPOINT(after->waypoints, first), sizeof(struct Waypoint)) == 0) first++;
  if (first == had && added == 0) return;
  if (added < 0) {
    log_fleet_value(LOG_DELETE_WAYPOINT, after->id, (uint16_t)(first | (added == -2 ? TWO_WAYPOINTS : 0)));
    return;
  }
  if (added == 0 && last_order_is(LOG_CHANGE_WAYPOINT, FLEET_HEADER_AT)) {
    const struct WaypointOrder *last = &NEAR_AT(struct WaypointOrder, DS_BLOCK_DATA);
    if (last->fleet == after->id && last->number == (uint16_t)first) replace_last_order();
  }
  struct WaypointOrder *order = &BP_LOCAL(struct WaypointOrder, FLEET_RECORD_AT);
  order->fleet = after->id;
  order->number = (uint16_t)first;
  order->waypoint = *FLEET_WAYPOINT(after->waypoints, first);
  uint16_t length = sizeof *order;
  while (length != 0 && ((const uint8_t *)order)[length - 1] == 0) length--; /* zeros at the end are left out */
  CALL(log_order, added > 0 ? LOG_ADD_WAYPOINT : LOG_CHANGE_WAYPOINT, length, bp_near(FLEET_RECORD_AT));
}

/* log_fleet_changes: log what is different in the new record of a fleet.
 * Tag: 9:0x59d2 FUN_1040_59d2, FAR CDECL (before: far pointer to the fleet, after: near pointer to its new record); no result.
 * Ships and cargo that moved are half of an exchange with another thing, and then nothing else is looked at. */
DECOMP(9, 0x59d2, log_fleet_changes, FAR_CDECL)
void log_fleet_changes(uint32_t before_at, uint16_t after_at)
{
  enum { FRAME = 52, SHIPS_AT = -48 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (!making_turns()) {
    const struct Fleet *before = FAR_AT(struct Fleet, before_at), *after = &NEAR_AT(struct Fleet, after_at);
    struct ShipsChange *ships = &BP_LOCAL(struct ShipsChange, SHIPS_AT);
    struct CargoChange *cargo = &BP_LOCAL(struct CargoChange, FLEET_RECORD_AT);
    bool moved = false;
    ships->id = before->id;
    ships->kind = OBJECT_FLEET;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
      ships->count[slot] = (int16_t)(after->ship_count[slot] - before->ship_count[slot]);
      moved |= ships->count[slot] != 0;
    }
    if (moved) {
      half_of_ship_move(bp_near(SHIPS_AT));
      FRAME_LEAVE();
      return;
    }
    cargo->id = before->id;
    cargo->kind = OBJECT_FLEET;
    for (uint16_t kind = 0; kind < CARGO_KINDS; kind++) {
      cargo->amount[kind] = sub32(fleet_cargo(after, kind), fleet_cargo(before, kind));
      moved |= cargo->amount[kind] != 0;
    }
    if (moved) {
      half_of_transfer(bp_near(FLEET_RECORD_AT));
      FRAME_LEAVE();
      return;
    }
    if (before->battle_plan != after->battle_plan) log_fleet_value(LOG_FLEET_PLAN, after->id, after->battle_plan);
    if (((before->flags ^ after->flags) & FLEET_FLAG_REPEATS_ORDERS) != 0) log_fleet_value(LOG_REPEAT_ORDERS, after->id, (after->flags & FLEET_FLAG_REPEATS_ORDERS) != 0);
    log_waypoints(before, after);
  }
  FRAME_LEAVE();
}

/* The parts of log_planet_changes; they work in its frame. */
enum { PLANET_CHANGE_AT = -38, PLANET_HEADER_AT = -14 };

static void log_production(const struct Planet *before, const struct Planet *after)
{
  if (after->queue == 0) {
    if (before->queue != 0) CALL(log_order, LOG_PRODUCTION, sizeof before->id, bp_near(PLANET_CHANGE_AT)); /* only the planet's id: an empty queue */
    return;
  }
  uint16_t count = FAR_AT(struct ListHeader, after->queue)->count, length = (uint16_t)(count * sizeof(struct ProdItem));
  if (before->queue != 0 && FAR_AT(struct ListHeader, before->queue)->count == count &&
      memcmp(LIN(before->queue + sizeof(struct ListHeader)), LIN(after->queue + sizeof(struct ListHeader)), length) == 0) return;
  if (last_order_is(LOG_PRODUCTION, PLANET_HEADER_AT) && NEAR_AT(uint16_t, DS_BLOCK_DATA) == before->id) replace_last_order();
  NEAR_AT(uint16_t, DS_BLOCK_DATA) = before->id;
  CALL(crt_far_memmove, ARG32(ds_far(DS_BLOCK_DATA + sizeof before->id)), ARG32(after->queue + sizeof(struct ListHeader)), length);
  CALL(log_order, LOG_PRODUCTION, length + sizeof before->id, DS_BLOCK_DATA);
}

/* The settings of a planet in one long: bit 0 = everything goes to research, bits 1-10 the target and bits 11-14 the warp of its mass driver,
 * bits 15-24 the planet to which it routes new fleets. Planet.starbase holds the two of the mass driver in bits 16-29. */
enum { DRIVER_SHIFT = 16, DRIVER_MASK = 0x3fff, SETTINGS_DRIVER_SHIFT = 1, SETTINGS_ROUTE_SHIFT = 15 };

static uint32_t planet_settings(const struct Planet *planet)
{
  return (uint32_t)((planet->installations_2 & ALL_TO_RESEARCH) != 0) | (planet->starbase >> DRIVER_SHIFT & DRIVER_MASK) << SETTINGS_DRIVER_SHIFT |
         (uint32_t)(planet->route_target & PLANET_ROUTE_TARGET_MASK) << SETTINGS_ROUTE_SHIFT;
}

/* log_planet_changes: log what is different in the new record of a planet.
 * Tag: 9:0x5db4 FUN_1040_5db4, FAR CDECL (before: far pointer to the planet, after: near pointer to its new record); no result.
 * Without a planet the cargo that left the other thing went into space, and that completes the transfer. */
DECOMP(9, 0x5db4, log_planet_changes, FAR_CDECL)
void log_planet_changes(uint32_t before_at, uint16_t after_at)
{
  enum { FRAME = 44 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (!making_turns()) {
    struct CargoChange *change = &BP_LOCAL(struct CargoChange, PLANET_CHANGE_AT);
    if (before_at == 0) {
      if (g_cargo_change_waits != 0) {
        change->id = NOBODY;
        change->kind = OBJECT_SPACE;
        for (uint16_t cargo = 0; cargo < CARGO_KINDS; cargo++)
          change->amount[cargo] = sub32(0, NEAR_AT(struct CargoChange, DS_WAITING_CARGO).amount[cargo]);
        half_of_transfer(bp_near(PLANET_CHANGE_AT));
      }
    } else {
      const struct Planet *before = FAR_AT(struct Planet, before_at), *after = &NEAR_AT(struct Planet, after_at);
      bool moved = false;
      change->id = before->id;
      change->kind = OBJECT_PLANET;
      for (uint16_t cargo = 0; cargo < CARGO_FUEL; cargo++) {
        change->amount[cargo] = sub32((int32_t)after->surface_cargo[cargo], (int32_t)before->surface_cargo[cargo]);
        moved |= change->amount[cargo] != 0;
      }
      change->amount[CARGO_FUEL] = 0;
      if (moved) half_of_transfer(bp_near(PLANET_CHANGE_AT));
      log_production(before, after);
      if (planet_settings(before) != planet_settings(after)) {
        NEAR_AT(struct SettingsOrder, DS_BLOCK_DATA) = (struct SettingsOrder){after->id, planet_settings(after)};
        CALL(log_order, LOG_PLANET_SETTINGS, sizeof(struct SettingsOrder), DS_BLOCK_DATA);
      }
    }
  }
  FRAME_LEAVE();
}

/* log_map_object_changes: log the minerals that moved to or from a packet or salvage.
 * Tag: 9:0x6078 FUN_1040_6078, FAR CDECL (before: far pointer to the map object, after: near pointer to its new record); no result. */
DECOMP(9, 0x6078, log_map_object_changes, FAR_CDECL)
void log_map_object_changes(uint32_t before_at, uint16_t after_at)
{
  enum { FRAME = 36, CHANGE_AT = -36 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (!making_turns()) {
    const struct MapObject *before = FAR_AT(struct MapObject, before_at), *after = &NEAR_AT(struct MapObject, after_at);
    struct CargoChange *change = &BP_LOCAL(struct CargoChange, CHANGE_AT);
    bool moved = false;
    memset(change, 0, sizeof *change);
    change->id = after->id_kind;
    change->kind = OBJECT_MAP_OBJECT;
    for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
      change->amount[mineral] = (int16_t)(after->minerals[mineral] - before->minerals[mineral]);
      moved |= change->amount[mineral] != 0;
    }
    if (moved) half_of_transfer(bp_near(CHANGE_AT));
  }
  FRAME_LEAVE();
}

/* log_split_fleet: log that a fleet was split into single ships.
 * Tag: 9:0x5768 FUN_1040_5768, FAR CDECL (fleet: id); no result. The host only marks the fleet. */
DECOMP(9, 0x5768, log_split_fleet, FAR_CDECL)
void log_split_fleet(uint16_t fleet)
{
  enum { ARGUMENT_AT = 6 };
  FRAME_ENTER(0);
  if (making_turns()) FAR_AT(struct Fleet, CALL(fleet_by_id, fleet))->state_flags |= FLEET_REGROUPED;
  else CALL(log_order, LOG_SPLIT_FLEET, sizeof fleet, bp_near(ARGUMENT_AT));
  FRAME_LEAVE();
}

/* log_merge_fleets: log which fleets joined a fleet.
 * Tag: 9:0x5798 FUN_1040_5798, FAR CDECL (fleet: id of the fleet that remains); no result.
 * The others are the list at DS:0x53a0 that the merge itself worked from; -1 ends it early. */
DECOMP(9, 0x5798, log_merge_fleets, FAR_CDECL)
void log_merge_fleets(uint16_t fleet)
{
  enum { FRAME = 1028, FLEETS_AT = -1028 };
  FRAME_ENTER_REGS(FRAME, 1);
  if (!making_turns()) {
    uint16_ua *fleets = &BP_LOCAL(uint16_ua, FLEETS_AT);
    const uint16_ua *merged = &NEAR_AT(uint16_ua, g_merge_fleet_indices);
    uint16_t count = 0;
    fleets[count++] = fleet;
    for (int16_t n = 0; n < (int16_t)g_merge_fleet_count; n++)
      if (merged[n] != NOBODY && merged[n] != fleet) fleets[count++] = merged[n];
    CALL(log_order, LOG_MERGE_FLEETS, count * sizeof fleet, bp_near(FLEETS_AT));
  }
  FRAME_LEAVE();
}

/* log_design_change: log a new or a deleted ship or starbase design.
 * Tag: 9:0x57f6 FUN_1040_57f6, FAR CDECL (design: far pointer); no result.
 * The first word: bit 0 = a new design (its record follows), bits 4-7 the player, bits 8-12 the number of the design; bits 13-15 are whatever was
 * on the stack. */
DECOMP(9, 0x57f6, log_design_change, FAR_CDECL)
void log_design_change(uint32_t design_at)
{
  enum { FRAME = 146, ORDER_AT = -146, DESIGN_AT = -144, END_AT = -2, LEFT_OVER = 57344, NUMBER_SHIFT = 2, NUMBER_MASK = 31, NEWEST_VERSION = 7 };
  FRAME_ENTER_REGS(FRAME, 1);
  if (!making_turns()) {
    struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
    uint16_ua *order = &BP_LOCAL(uint16_ua, ORDER_AT);
    *order = (uint16_t)((*order & LEFT_OVER) | (design->flags >> NUMBER_SHIFT & NUMBER_MASK) << 8 | (g_current_player & 15) << 4);
    uint16_t length = sizeof *order;
    if ((design->flags & DESIGN_FLAG_FREE) == 0) {
      *order |= 1;
      design->version = NEWEST_VERSION;
      BP_LOCAL(uint16_t, END_AT) = bp_near(DESIGN_AT);
      CALL(write_design, ARG32(design_at), bp_near(END_AT));
      length = (uint16_t)(BP_LOCAL(uint16_t, END_AT) - bp_near(ORDER_AT));
    }
    CALL(log_order, LOG_DESIGN, length, bp_near(ORDER_AT));
    tutorial_saw_order();
  }
  FRAME_LEAVE();
}

/* log_relations: log what the player thinks of the others (friend, neutral, enemy).
 * Tag: 9:0x5d32 FUN_1040_5d32, FAR CDECL (); no result. */
DECOMP(9, 0x5d32, log_relations, FAR_CDECL)
void log_relations(void)
{
  enum { FRAME = 2, HEADER_AT = -2 };
  FRAME_ENTER(FRAME);
  if (last_order_is(LOG_RELATIONS, HEADER_AT)) replace_last_order();
  CALL(log_order, LOG_RELATIONS, g_player_count, race_of(g_current_player) + offsetof(struct Player, relations));
  tutorial_saw_order();
  FRAME_LEAVE();
}

/* log_battle_plan: log a new, changed or deleted battle plan.
 * Tag: 9:0x5d8a FUN_1040_5d8a, FAR CDECL (plan: near pointer to a BattlePlan); no result. */
DECOMP(9, 0x5d8a, log_battle_plan, FAR_CDECL)
void log_battle_plan(uint16_t plan)
{
  enum { TO_THE_LOG = 1 };
  FRAME_ENTER(0);
  CALL(write_battle_plan, ARG32(ds_far(plan)), TO_THE_LOG);
  tutorial_saw_order();
  FRAME_LEAVE();
}

/* A copy on heap 1 of a text; the fleet keeps it as its name. */
static void set_fleet_name(uint32_t fleet_at, uint32_t text)
{
  uint16_t size = (uint16_t)(strlen(LIN(text)) + 1);
  uint32_t name = CALL(heap_alloc, size, HEAP_NAMES);
  FAR_AT(struct Fleet, fleet_at)->name = name;
  memcpy(LIN(name), LIN(text), size);
}

/* rename_fleet: give a fleet a name, or take its name away, and log it.
 * Tag: 9:0x589c FUN_1040_589c, FAR CDECL (kind: OBJECT_FLEET, fleet: id, name: near pointer or 0); no result. */
DECOMP(9, 0x589c, rename_fleet, FAR_CDECL)
void rename_fleet(uint16_t kind, uint16_t id, uint16_t name)
{
  enum { FRAME = 44, ORDER_AT = -44, PACKED_AT = -39, LENGTH_AT = -6 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t fleet_at = CALL(fleet_by_id, id);
  if (fleet_at != 0) {
    struct NameOrder *order = &BP_LOCAL(struct NameOrder, ORDER_AT);
    uint16_t length = 1;
    if (FAR_AT(struct Fleet, fleet_at)->name != 0) CALL(heap_free, ARG32(FAR_AT(struct Fleet, fleet_at)->name), HEAP_NAMES);
    order->packed_length = 0;
    if (name != 0 && NEAR_AT(uint8_t, name) != 0) {
      BP_LOCAL(uint16_t, LENGTH_AT) = (uint16_t)strlen(LINN(name));
      set_fleet_name(fleet_at, ds_far(name));
      if (CALL16(pack_text, ARG32(ds_far(name)), ARG32(bp_far(PACKED_AT)), bp_near(LENGTH_AT)) != 0) {
        length = BP_LOCAL(uint16_t, LENGTH_AT);
        order->packed_length = (uint8_t)length;
      } else {
        length = (uint16_t)(BP_LOCAL(uint16_t, LENGTH_AT) + 1);
        strcpy((void *)order->text, LINN(name));
      }
    } else {
      order->text[0] = 0;
      FAR_AT(struct Fleet, fleet_at)->name = 0;
    }
    order->id = id;
    order->kind = kind;
    CALL(log_order, LOG_FLEET_NAME, length + offsetof(struct NameOrder, text), bp_near(ORDER_AT));
    if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) CALL(next_tutorial_step);
  }
  FRAME_LEAVE();
}

/* ---- Carrying out the orders ----------------------------------------------------------------------------------------------------------------- */

/* The functions below work in the frame of carry_out_order, which holds a record of each of the two things an order is about: a Fleet, a Planet or a
 * MapObject. The first two begin with the id and the owner. They answer whether the order could be carried out. */
enum { FIRST_AT = -332, SECOND_AT = -204, MERGED_FLEETS_AT = -1360, SAVE_RECORD = 0xffff };
enum { FULL_WAYPOINT_ORDER = sizeof(struct WaypointOrder), WAYPOINT_ORDER_HEAD = offsetof(struct WaypointOrder, waypoint), WAYPOINT_FLAG_2000 = 0x2000 };

static struct Fleet *first_thing(void) { return &BP_LOCAL(struct Fleet, FIRST_AT); }
static struct Fleet *second_thing(void) { return &BP_LOCAL(struct Fleet, SECOND_AT); }
static bool read_thing(uint16_t kind, uint16_t id, int16_t at) { return CALL16(object_record_io, kind, id, bp_near(at)) != 0; }

/* The player reads that a transfer did not go as ordered. The cargo of a fleet and of a planet with the same id differ in the top bit. */
static void report_shortage(const struct CargoOrder *order, uint16_t cargo, int32_t wanted, int32_t got)
{
  enum { NOT_ALL_MOVED = 221, IS_FLEET = 0x8000 };
  uint16_t thing = (uint16_t)(first_thing()->id | ((order->kinds & 15) == OBJECT_FLEET ? IS_FLEET : 0));
  CALL(add_message, first_thing()->owner, NOT_ALL_MOVED, thing, thing, (uint16_t)(wanted - got), cargo, (uint16_t)wanted, 0, 0, 0);
}

/* Colonists that a fleet puts on a planet of another player land there as an army when the turn is made. A negative number goes back on board. */
static void change_landing(int32_t back_on_board)
{
  struct Landing *landings = FAR_AT(struct Landing, g_landings);
  const struct Fleet *fleet = first_thing(), *planet = second_thing();
  int16_t n = 0;
  if (back_on_board > 0) {
    for (; n < (int16_t)g_landing_count && back_on_board > 0; n++) {
      if (landings[n].planet != planet->id || landings[n].owner != fleet->owner) continue;
      int32_t part = landings[n].colonists < back_on_board ? landings[n].colonists : back_on_board;
      back_on_board = sub32(back_on_board, part);
      landings[n].colonists = sub32(landings[n].colonists, part);
    }
    return;
  }
  while (n < (int16_t)g_landing_count && (landings[n].fleet != fleet->id || landings[n].planet != planet->id)) n++;
  if (n == (int16_t)g_landing_count) {
    landings[n].fleet = fleet->id;
    landings[n].owner = fleet->owner;
    landings[n].planet = planet->id;
    landings[n].colonists = 0;
    landings[n].flags = (uint16_t)((landings[n].flags & ~LANDING_MAY_SETTLE) | (planet->owner != OWNER_NONE));
    g_landing_count++;
  }
  landings[n].colonists = sub32(landings[n].colonists, back_on_board);
}

/* Cargo taken from a thing of another player first comes out of what this player's fleets gave to it before. Returns what is still to be taken.
 * (The original can also add a gift to the list here, but only in a round that never takes from the second thing, so that code cannot run.) */
static int32_t take_back_gifts(const struct CargoOrder *order, uint16_t cargo, int32_t wanted)
{
  enum { OWNER_BITS = 0xfe00 /* of a fleet's id */ };
  struct ForeignTransfer *gift = FAR_AT(struct ForeignTransfer, g_foreign_transfers);
  for (uint16_t n = 0; n < g_foreign_transfer_count && wanted > 0; n++, gift++) {
    if (gift->kinds >> 4 != order->kinds >> 4 || gift->to != order->to || (gift->kinds & 15) != OBJECT_FLEET || ((gift->from ^ order->from) & OWNER_BITS) != 0)
      continue;
    int32_t part = gift->amount[cargo] < wanted ? gift->amount[cargo] : wanted;
    wanted = sub32(wanted, part);
    gift->amount[cargo] = sub32(gift->amount[cargo], part);
  }
  return wanted;
}

/* Change the cargo of the first thing by the ordered amount; what really moved is what the second thing gets. */
static void change_first_cargo(const struct CargoOrder *order, uint16_t cargo, int32_t *amount)
{
  int32_t got = (int32_t)CALL(change_cargo, order->kinds & 15, order->from, cargo, ARG32(*amount), bp_near(FIRST_AT));
  if (got == *amount) return;
  report_shortage(order, cargo, *amount, got);
  *amount = got;
}

/* The same for the second thing, whose cargo changes the other way. */
static void change_second_cargo(const struct CargoOrder *order, uint16_t cargo, int32_t *amount)
{
  enum { PACKET_GAVE_LESS = 219, PACKET_GAVE_NOTHING = 220, IS_FLEET = 0x8000 };
  uint16_t kind = order->kinds >> 4, owner = first_thing()->owner;
  int32_t wanted = *amount;
  if (kind == OBJECT_SPACE) return;
  if (making_turns() && owner != second_thing()->owner) {
    if (cargo == CARGO_COLONISTS && kind == OBJECT_PLANET && (order->kinds & 15) == OBJECT_FLEET) {
      change_landing(wanted);
      return;
    }
    if (kind != OBJECT_MAP_OBJECT && wanted > 0) {
      wanted = take_back_gifts(order, cargo, wanted);
      if (wanted <= 0) return;
    }
  }
  int32_t change = sub32(0, wanted), got = (int32_t)CALL(change_cargo, kind, order->to, cargo, ARG32(change), bp_near(SECOND_AT));
  if (got == change) return;
  *amount = sub32(0, got);
  if (kind == OBJECT_MAP_OBJECT) {
    uint16_t id = first_thing()->id;
    CALL(add_message, owner, got != 0 ? PACKET_GAVE_LESS : PACKET_GAVE_NOTHING, id | IS_FLEET, id, cargo, (uint16_t)-got, cargo, 0, 0, 0);
  } else {
    report_shortage(order, cargo, change, got);
  }
}

static int32_t ordered_amount(const struct CargoOrder *order, uint16_t kind, uint16_t n)
{
  if (kind == LOG_CARGO_BYTES) return (int8_t)order->amounts[n];
  if (kind == LOG_CARGO_WORDS) return ((const int16_ua *)order->amounts)[n];
  return ((const int32_ua *)order->amounts)[n];
}

static bool carry_cargo(uint16_t order_kind, const struct CargoOrder *order)
{
  enum { OWNER_SHIFT = 9, OWNER_MASK = 15 /* of a fleet's id */, ROUNDS = 2 };
  uint16_t from_kind = order->kinds & 15, to_kind = order->kinds >> 4, amounts = 0;
  int32_t change[CARGO_KINDS]; /* of the first thing */
  if (!read_thing(from_kind, order->from, FIRST_AT)) return false;
  second_thing()->id = NOBODY;
  /* A fleet of somebody else that is gone by now is no error. */
  if (to_kind != OBJECT_SPACE && !read_thing(to_kind, order->to, SECOND_AT))
    return to_kind == OBJECT_FLEET && (order->to >> OWNER_SHIFT & OWNER_MASK) != g_current_player;
  for (uint16_t cargo = 0; cargo < CARGO_KINDS; cargo++) change[cargo] = (order->which >> cargo & 1) != 0 ? ordered_amount(order, order_kind, amounts++) : 0;
  /* In the first round the cargo is taken from the thing that loses it, in the second it is given to the other. */
  for (uint16_t round = 0; round < ROUNDS; round++)
    for (uint16_t cargo = 0; cargo < CARGO_KINDS; cargo++) {
      if (change[cargo] == 0) continue;
      if ((change[cargo] < 0) == (round == 0)) change_first_cargo(order, cargo, &change[cargo]);
      else change_second_cargo(order, cargo, &change[cargo]);
    }
  if (from_kind == OBJECT_FLEET) CALL(fleet_record_io, SAVE_RECORD, bp_near(FIRST_AT));
  else CALL(planet_record_io, SAVE_RECORD, bp_near(FIRST_AT));
  if (to_kind == OBJECT_FLEET) CALL(fleet_record_io, SAVE_RECORD, bp_near(SECOND_AT));
  else if (to_kind == OBJECT_PLANET || to_kind == OBJECT_SPACE) CALL(planet_record_io, SAVE_RECORD, bp_near(SECOND_AT));
  else if (to_kind == OBJECT_MAP_OBJECT) CALL(map_object_record_io, SAVE_RECORD, bp_near(SECOND_AT));
  return true;
}

static uint32_t waypoint_far(const struct Fleet *fleet, int16_t n)
{
  return MK_FP(FP_SEG(fleet->waypoints), (uint16_t)(FP_OFF(fleet->waypoints) + sizeof(struct ListHeader) + n * (int16_t)sizeof(struct Waypoint)));
}
static struct ListHeader *waypoint_list(const struct Fleet *fleet) { return FAR_AT(struct ListHeader, fleet->waypoints); }

static bool delete_waypoint(const struct ValueOrder *order)
{
  enum { TWO_WAYPOINTS = 0x8000, NUMBER_MASK = 0x7fff };
  uint32_t fleet_at = CALL(fleet_by_id, order->id);
  if (fleet_at == 0) return false;
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  int16_t count = (int16_t)fleet->waypoint_count, number = (int16_t)(order->value & NUMBER_MASK), more = (order->value & TWO_WAYPOINTS) != 0;
  if (count <= 0 || number >= count || (more != 0 && count <= number + 1)) return false;
  CALL(crt_far_memmove, ARG32(waypoint_far(fleet, number)), ARG32(waypoint_far(fleet, (int16_t)(number + more + 1))),
       (count - more - number - 1) * sizeof(struct Waypoint));
  fleet->waypoint_count = (uint16_t)(fleet->waypoint_count - (more + 1));
  waypoint_list(fleet)->count = (uint8_t)(waypoint_list(fleet)->count - (more + 1));
  return true;
}

/* The order holds the waypoint without the zeros at its end. */
static void set_waypoint(const struct Fleet *fleet, int16_t number, uint32_t order_at, uint16_t length)
{
  uint32_t waypoint = waypoint_far(fleet, number);
  if (length < FULL_WAYPOINT_ORDER) memset(LIN(waypoint), 0, sizeof(struct Waypoint));
  CALL(crt_far_memmove, ARG32(waypoint), ARG32(order_at + WAYPOINT_ORDER_HEAD), length - WAYPOINT_ORDER_HEAD);
  FAR_AT(struct Waypoint, waypoint)->flags &= (uint16_t)~WAYPOINT_FLAG_2000;
}

static bool add_waypoint(uint32_t order_at, uint16_t length)
{
  enum { ROOM_FOR_MORE = 3 };
  const struct WaypointOrder *order = FAR_AT(struct WaypointOrder, order_at);
  uint32_t fleet_at = CALL(fleet_by_id, order->fleet);
  if (fleet_at == 0) return false;
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  int16_t number = (int16_t)order->number;
  if (number < 0 || (int16_t)fleet->waypoint_count < number) return false;
  uint16_t capacity = waypoint_list(fleet)->capacity;
  if (capacity == fleet->waypoint_count) fleet->waypoints = CALL(typed_array_resize, ARG32(fleet->waypoints), capacity + ROOM_FOR_MORE);
  CALL(crt_far_memmove, ARG32(waypoint_far(fleet, (int16_t)(number + 1))), ARG32(waypoint_far(fleet, number)),
       (fleet->waypoint_count - number) * sizeof(struct Waypoint));
  set_waypoint(fleet, number, order_at, length);
  fleet->waypoint_count++;
  waypoint_list(fleet)->count++;
  return true;
}

static bool change_waypoint(uint32_t order_at, uint16_t length)
{
  const struct WaypointOrder *order = FAR_AT(struct WaypointOrder, order_at);
  uint32_t fleet_at = CALL(fleet_by_id, order->fleet);
  if (fleet_at == 0) return false;
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  int16_t count = (int16_t)fleet->waypoint_count, number = (int16_t)order->number;
  if (count < 0 || count <= number) return false;
  set_waypoint(fleet, number, order_at, length);
  return true;
}

static bool repeat_orders(const struct ValueOrder *order)
{
  uint32_t fleet_at = CALL(fleet_by_id, order->id);
  if (fleet_at == 0) return false;
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  fleet->flags = (uint8_t)((fleet->flags & ~FLEET_FLAG_REPEATS_ORDERS) | ((order->value & 1) != 0 ? FLEET_FLAG_REPEATS_ORDERS : 0));
  return true;
}

static bool set_waypoint_task(const struct TaskOrder *order)
{
  uint32_t fleet_at = CALL(fleet_by_id, order->fleet);
  if (fleet_at == 0) return false;
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  if ((int16_t)order->waypoint >= (int16_t)fleet->waypoint_count || (int16_t)order->task > WAYPOINT_TASK_TRANSFER) return false;
  struct Waypoint *waypoint = FAR_AT(struct Waypoint, waypoint_far(fleet, (int16_t)order->waypoint));
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TASK_MASK) | (order->task & WAYPOINT_TASK_MASK));
  return true;
}

/* A change of a number of ships is cut so that the number stays between 0 and 32765; only from 32766 on it counts as too many. */
enum { MOST_SHIPS = 32765, TOO_MANY_SHIPS = MOST_SHIPS + 1 };

static int32_t first_ships_change(int16_t ships, int32_t change)
{
  if (add32(ships, change) < 0) return (int16_t)-(uint16_t)ships;
  return (int16_t)(uint16_t)(TOO_MANY_SHIPS - ships) > change ? change : (int16_t)(uint16_t)(MOST_SHIPS - ships);
}
static int32_t second_ships_change(int16_t ships, int32_t change)
{
  if (sub32(ships, change) < 0) return ships;
  return (int16_t)(uint16_t)(TOO_MANY_SHIPS - ships) > sub32(0, change) ? change : (int16_t)(uint16_t)(ships - MOST_SHIPS);
}

static bool move_ships(const struct ShipsOrder *order)
{
  enum { ROUNDS = 2 };
  if (!read_thing(OBJECT_FLEET, order->from, FIRST_AT) || !read_thing(OBJECT_FLEET, order->to, SECOND_AT)) return false;
  if (first_thing()->owner != second_thing()->owner) return false;
  /* The fleet that loses ships goes first. */
  for (uint16_t round = 0; round < ROUNDS; round++) {
    const int16_ua *counts = order->counts;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
      if ((order->which >> slot & 1) == 0) continue;
      uint16_ua *first = &first_thing()->ship_count[slot], *second = &second_thing()->ship_count[slot];
      int32_t change = *counts++;
      if ((change < 0) == (round == 0)) {
        change = first_ships_change((int16_t)*first, change);
        *first = (uint16_t)(*first + (uint16_t)change);
      }
      if ((change < 0) == (round != 0)) {
        change = second_ships_change((int16_t)*second, change);
        *second = (uint16_t)(*second - (uint16_t)change);
      }
    }
  }
  CALL(share_out_damage_and_cargo, bp_near(FIRST_AT), bp_near(SECOND_AT));
  for (int16_t at = FIRST_AT; at <= SECOND_AT; at += SECOND_AT - FIRST_AT) {
    const struct Fleet *fleet = &BP_LOCAL(struct Fleet, at);
    CALL(fleet_record_io, SAVE_RECORD, bp_near(at));
    uint32_t saved = CALL(fleet_by_id, fleet->id);
    if (saved != 0) FAR_AT(struct Fleet, saved)->state_flags |= FLEET_REGROUPED;
    uint16_t slot = 0;
    while (slot < FLEET_DESIGN_SLOTS && fleet->ship_count[slot] == 0) slot++;
    if (slot == FLEET_DESIGN_SLOTS) CALL(delete_fleet, fleet->id, 0, 0);
  }
  return true;
}

static uint32_t fleet_in_table(int16_t n) { return *FAR_AT(uint32_ua, g_fleet_table + (uint32_t)n * sizeof(uint32_t)); }
static void add_to_merge(struct Fleet *fleet)
{
  BP_LOCAL(uint16_ua, MERGED_FLEETS_AT + 2 * (int16_t)g_merge_fleet_count) = fleet->id;
  g_merge_fleet_count++;
  fleet->state_flags |= FLEET_REGROUPED;
}

/* fleets: the ids of the order; only one means all fleets of the player at that place. */
static bool join_fleets(const uint16_ua *fleets, uint16_t length)
{
  uint32_t at = 0;
  if (!read_thing(OBJECT_FLEET, fleets[0], FIRST_AT)) return false;
  g_merge_fleet_indices = bp_near(MERGED_FLEETS_AT);
  g_merge_fleet_count = 0;
  if (length == sizeof fleets[0]) {
    for (int16_t n = 0; n < (int16_t)g_fleet_count && (at = fleet_in_table(n)) != 0; n++) {
      struct Fleet *fleet = FAR_AT(struct Fleet, at);
      if (fleet->owner == g_current_player && (fleet->flags & FLEET_FLAG_EMPTY) == 0 && fleet->xy == first_thing()->xy) add_to_merge(fleet);
    }
  } else {
    for (uint16_t k = 0; k < length / sizeof fleets[0]; k++) {
      int16_t n = 0;
      while (n < (int16_t)g_fleet_count && (at = fleet_in_table(n)) != 0 && FAR_AT(struct Fleet, at)->id != fleets[k]) n++;
      if (n < (int16_t)g_fleet_count && at != 0) add_to_merge(FAR_AT(struct Fleet, at));
    }
  }
  return CALL16(merge_fleets, bp_near(FIRST_AT)) != 0;
}

/* The first word of the order is explained at log_design_change. A design of which ships exist cannot be replaced. */
static bool change_design(uint32_t order_at)
{
  enum { DELETE = 0, STORE = 1, OWNER_SHIFT = 4, NUMBER_MASK = 31, NUMBER_END = STARBASE_DESIGN_BASE + STARBASE_DESIGNS_PER_PLAYER, ONE_STARBASE = 1 << PLAYER_SB_COUNT_SHIFT };
  const uint8_t *order = FAR_AT(uint8_t, order_at);
  uint16_t what = order[0] & 15, owner = order[0] >> OWNER_SHIFT, number = order[1] & NUMBER_MASK;
  if (owner >= (int16_t)g_player_count || owner != g_current_player || number >= NUMBER_END) return false;
  bool starbase = number >= STARBASE_DESIGN_BASE;
  uint32_t table = NEAR_AT(uint32_ua, (starbase ? DS_SB_DESIGNS : DS_SHIP_DESIGNS) + owner * sizeof(uint32_t));
  uint16_t place = (uint16_t)((starbase ? number - STARBASE_DESIGN_BASE : number) * sizeof(struct ShipDesign));
  struct ShipDesign *design = FAR_AT(struct ShipDesign, table + place);
  struct Player *player = player_row(owner);
  bool is_free = (design->flags & DESIGN_FLAG_FREE) != 0;
  if (!is_free && design->total_remaining != 0 && what != DELETE) return false;
  if (what == DELETE && !is_free) {
    CALL(remove_design_from_fleets, number, g_current_player);
    design->flags |= DESIGN_FLAG_FREE;
    if (starbase) player->fleet_and_sb_counts = (uint16_t)(player->fleet_and_sb_counts - ONE_STARBASE);
    else player->design_count--;
  } else if (what == STORE) {
    if (is_free && starbase) player->fleet_and_sb_counts = (uint16_t)(player->fleet_and_sb_counts + ONE_STARBASE);
    else if (is_free) player->design_count++;
    CALL(read_design, ARG32(order_at + sizeof(uint16_t)), ARG32(table));
  }
  return true;
}

/* What is already done of an item stays with it as long as the item is in the queue; an item that was not there starts at nothing. */
static void keep_progress(uint32_t queue, uint32_ua *items, uint16_t count)
{
  enum { DONE = 0x7f << 20, SAME_ITEM = PROD_ITEM_MASK << PROD_ITEM_SHIFT | PROD_CLASS_MASK << PROD_CLASS_DWORD_SHIFT };
  uint16_t had = FAR_AT(struct ListHeader, queue)->count;
  for (uint16_t n = 0; n < count; n++) {
    if ((items[n] & DONE) == 0) continue;
    uint16_t old = 0;
    while (old < had && ((PROD_QUEUE_ENTRY(queue, old) & DONE) == 0 || ((PROD_QUEUE_ENTRY(queue, old) ^ items[n]) & SAME_ITEM) != 0)) old++;
    if (old < had) PROD_QUEUE_ENTRY(queue, old) &= ~(uint32_t)DONE;
    else items[n] &= ~(uint32_t)DONE;
  }
}

static bool change_production(uint32_t order_at, uint16_t length)
{
  enum { ROOM_FOR_MORE = 2 };
  uint16_t id = *FAR_AT(uint16_ua, order_at), n = 0;
  uint32_t planets = MK_FP(g_planet_table_segment, g_planet_table);
  while (n < g_planet_count && FAR_AT(struct Planet, planets)[n].id != id) n++;
  if (n == g_planet_count) return false;
  struct Planet *planet = &FAR_AT(struct Planet, planets)[n];
  if (planet->owner != g_current_player) return false;
  int16_t count = (int16_t)((uint16_t)(length - sizeof id) / sizeof(struct ProdItem));
  if (count <= 0) {
    if (planet->queue != 0) {
      CALL(heap_free, ARG32(planet->queue), HEAP_LISTS);
      planet->queue = 0;
    }
    return true;
  }
  if (planet->queue == 0) planet->queue = CALL(typed_array_alloc, sizeof(struct ProdItem), count + ROOM_FOR_MORE, HEAP_LISTS);
  else if (FAR_AT(struct ListHeader, planet->queue)->capacity < count)
    planet->queue = CALL(typed_array_resize, ARG32(planet->queue), count + ROOM_FOR_MORE);
  keep_progress(planet->queue, FAR_AT(uint32_ua, order_at + sizeof id), (uint16_t)count);
  CALL(crt_far_memmove, ARG32(planet->queue + sizeof(struct ListHeader)), ARG32(order_at + sizeof id), count * sizeof(struct ProdItem));
  FAR_AT(struct ListHeader, planet->queue)->count = (uint8_t)count;
  return true;
}

/* The first byte of a battle plan: the player and, in the high half, the number of the plan. */
static bool change_battle_plan(uint32_t order_at)
{
  enum { NUMBER_SHIFT = 4, LAST_TACTIC = 6, LAST_TARGET = 8 };
  const struct BattlePlan *order = FAR_AT(struct BattlePlan, order_at);
  uint16_t number = order->owner_and_number >> NUMBER_SHIFT;
  bool deleted = (order->flags & BATTLE_PLAN_FLAG_DELETED) != 0;
  if ((order->owner_and_number & 15) != g_current_player || g_battle_plan_counts[g_current_player] < number) return deleted;
  if (deleted) {
    CALL(delete_battle_plan, number, 0);
    return true;
  }
  if ((order->flags & 15) > LAST_TACTIC || (order->targets & 15) > LAST_TARGET || order->targets >> 4 > LAST_TARGET) return false;
  if (g_battle_plan_counts[g_current_player] == number) g_battle_plan_counts[g_current_player]++;
  CALL(read_battle_plan, ARG32(order_at), ARG32(NEAR_AT(uint32_ua, DS_BATTLE_PLAN_PTRS + g_current_player * sizeof(uint32_t)) + number * sizeof(struct BattlePlan)), number);
  return true;
}

/* The next field may be 6 (the same field again) or 7 (the cheapest one). */
static bool change_research(const uint8_t *order)
{
  enum { ALL = 100, LAST_NEXT_FIELD = TECH_FIELD_COUNT + 1 };
  struct Player *player = player_row(g_current_player);
  int8_t percent = (int8_t)order[0];
  if (percent < 0 || percent > ALL) return false;
  player->research_percent = percent;
  if ((order[1] & RESEARCH_NOW_MASK) >= TECH_FIELD_COUNT || order[1] >> RESEARCH_NEXT_SHIFT > LAST_NEXT_FIELD) return false;
  player->research_fields = order[1];
  return true;
}

static bool change_planet_settings(const struct SettingsOrder *order)
{
  uint32_t planet_at = CALL(planet_by_id, order->planet), settings = order->settings;
  if (planet_at == 0) return false;
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if (planet->owner != g_current_player) return false;
  planet->installations_2 = (planet->installations_2 & ~(uint32_t)ALL_TO_RESEARCH) | ((settings & 1) != 0 ? ALL_TO_RESEARCH : 0);
  planet->starbase = (planet->starbase & ~((uint32_t)DRIVER_MASK << DRIVER_SHIFT)) | (settings >> SETTINGS_DRIVER_SHIFT & DRIVER_MASK) << DRIVER_SHIFT;
  planet->route_target = (uint16_t)((planet->route_target & ~PLANET_ROUTE_TARGET_MASK) | (settings >> SETTINGS_ROUTE_SHIFT & PLANET_ROUTE_TARGET_MASK));
  return true;
}

static bool change_fleet_plan(const struct ValueOrder *order)
{
  uint32_t fleet_at = CALL(fleet_by_id, order->id);
  if (fleet_at == 0) return false;
  FAR_AT(struct Fleet, fleet_at)->battle_plan = (uint8_t)order->value;
  return true;
}

static bool change_minefield(const struct ValueOrder *order)
{
  uint32_t field_at = CALL(map_object_by_id, order->id);
  if (field_at == 0) return false;
  struct MapObject *field = FAR_AT(struct MapObject, field_at);
  if ((field->owner_kind_bits & MAPOBJ_KIND_MASK) != 0) return false; /* no minefield */
  field->detonating = (uint8_t)order->value;
  return true;
}

static bool change_fleet_name(uint32_t order_at)
{
  enum { NAME_AT = -80, MOST_AT = -2, NAME_SIZE = 32 };
  const struct NameOrder *order = FAR_AT(struct NameOrder, order_at);
  uint32_t text = order_at + offsetof(struct NameOrder, text), fleet_at = CALL(fleet_by_id, order->id);
  if (fleet_at == 0) return false;
  BP_LOCAL(uint16_t, MOST_AT) = NAME_SIZE;
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  if (fleet->name != 0) CALL(heap_free, ARG32(fleet->name), HEAP_NAMES);
  if (order->packed_length != 0 && CALL16(unpack_text, ARG32(text), order->packed_length, ARG32(bp_far(NAME_AT)), bp_near(MOST_AT)) != 0)
    set_fleet_name(fleet_at, bp_far(NAME_AT));
  else if (order->text[0] == 0) fleet->name = 0;
  else set_fleet_name(fleet_at, text);
  return true;
}

/* carry_out_order: do what an order of the log says.
 * Tag: 9:0x651e FUN_1040_651e, FAR CDECL (kind: LOG_*, length, order: far pointer to the data); AX = 0 when it cannot be done.
 * The host uses it for the orders of every player, the player's own program for the orders given before the game was closed. Kinds it does not know
 * are passed over. */
DECOMP(9, 0x651e, carry_out_order, FAR_CDECL)
uint16_t carry_out_order(uint16_t kind, uint16_t length, uint32_t order)
{
  enum { FRAME = 1380 };
  bool done = true;
  FRAME_ENTER_REGS(FRAME, 2);
  struct Player *player = player_row(g_current_player);
  switch (kind) {
    case LOG_CARGO_BYTES:
    case LOG_CARGO_WORDS:
    case LOG_CARGO_LONGS: done = carry_cargo(kind, FAR_AT(struct CargoOrder, order)); break;
    case LOG_DELETE_WAYPOINT: done = delete_waypoint(FAR_AT(struct ValueOrder, order)); break;
    case LOG_ADD_WAYPOINT: done = add_waypoint(order, length); break;
    case LOG_CHANGE_WAYPOINT: done = change_waypoint(order, length); break;
    case LOG_REPEAT_ORDERS: done = repeat_orders(FAR_AT(struct ValueOrder, order)); break;
    case LOG_WAYPOINT_TASK: done = set_waypoint_task(FAR_AT(struct TaskOrder, order)); break;
    case LOG_MOVE_SHIPS: done = move_ships(FAR_AT(struct ShipsOrder, order)); break;
    case LOG_SPLIT_FLEET: done = read_thing(OBJECT_FLEET, *FAR_AT(uint16_ua, order), FIRST_AT) && CALL(duplicate_fleet, bp_near(FIRST_AT)) != 0; break;
    case LOG_MERGE_FLEETS: done = join_fleets(FAR_AT(uint16_ua, order), length); break;
    case LOG_DESIGN: done = change_design(order); break;
    case LOG_PRODUCTION: done = change_production(order, length); break;
    case LOG_BATTLE_PLAN: done = change_battle_plan(order); break;
    case LOG_RESEARCH: done = change_research(FAR_AT(uint8_t, order)); break;
    case LOG_PLANET_SETTINGS: done = change_planet_settings(FAR_AT(struct SettingsOrder, order)); break;
    case LOG_PASSWORD:
      if (making_turns()) player->password = *FAR_AT(uint32_ua, order);
      break;
    case LOG_RELATIONS: memcpy(LINN(race_of(g_current_player) + offsetof(struct Player, relations)), LIN(order), g_player_count); break;
    case LOG_FLEET_PLAN: done = change_fleet_plan(FAR_AT(struct ValueOrder, order)); break;
    case LOG_DETONATE: done = change_minefield(FAR_AT(struct ValueOrder, order)); break;
    case LOG_FLEET_NAME: done = change_fleet_name(order); break;
    case LOG_ZIP_PRODUCTION:
      if (!making_turns()) break;
      done = length <= sizeof player->zip_production;
      if (done) memcpy(player->zip_production, LIN(order), length);
      break;
    default: break;
  }
  FRAME_LEAVE();
  return done;
}

static uint16_t order_at(uint16_t at) { return *FAR_AT(uint16_ua, g_order_log + at); }

/* replay_orders: carry out the whole log again.
 * Tag: 9:0x649a FUN_1040_649a, FAR CDECL (); AX = 1 when every order could be carried out. */
DECOMP(9, 0x649a, replay_orders, FAR_CDECL)
uint16_t replay_orders(void)
{
  enum { FRAME = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t done = 1, closed = g_order_log_closed;
  if (g_order_log_length != 0) {
    g_order_log_closed = 1;
    for (int16_t at = 0; (int16_t)g_order_log_length > at; at = (int16_t)(at + BLOCK_SIZE(order_at((uint16_t)at)) + HEADER_SIZE)) {
      uint16_t header = order_at((uint16_t)at);
      done &= CALL16(carry_out_order, BLOCK_TYPE(header), BLOCK_SIZE(header), ARG32(g_order_log + (uint16_t)at + HEADER_SIZE));
    }
    g_order_log_closed = closed;
    g_program_flags_f &= (uint8_t)~FLAG_F_FLEETS_LINKED;
  }
  FRAME_LEAVE();
  return done;
}

/* for_each_order: call a function for every order of the log until it answers 0.
 * Tag: 9:0x8432 FUN_1040_8432, FAR CDECL (function: far pointer to a CDECL function (order: far pointer, kind, length, thing, id), thing: far
 * pointer, id, both only handed on); no result. */
DECOMP(9, 0x8432, for_each_order, FAR_CDECL)
void for_each_order(uint32_t function, uint32_t thing, uint16_t id)
{
  enum { FRAME = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t at = 0;
  while ((int16_t)g_order_log_length > at) {
    uint16_t header = order_at((uint16_t)at);
    uint16_t more = (uint16_t)CALL_AT(function, ARG32(g_order_log + (uint16_t)at + HEADER_SIZE), BLOCK_TYPE(header), BLOCK_SIZE(header), ARG32(thing), id);
    if (more == 0) break;
    at = (int16_t)(at + BLOCK_SIZE(order_at((uint16_t)at)) + HEADER_SIZE);
  }
  FRAME_LEAVE();
}

/* ---- The files of a player --------------------------------------------------------------------------------------------------------------------- */

/* A file error throws to the catch point at g_catch_buffer. The functions below set their own and put the old one back. The turns of the tutorial are
 * resources: files one after the other, behind a byte with their number. read_file takes its data from g_file_in_memory while that is not 0. */
enum { SHOWN_AS_ERROR = MB_ICONHAND, CREATE_FILE = 4114, NO_FILE = 0xffff, BAD_FILE = 3 };

static struct FileHeader *file_header(void) { return &NEAR_AT(struct FileHeader, DS_BLOCK_DATA); }

static void release_file_in_memory(uint16_t resource)
{
  GlobalUnlock(resource);
  FreeResource(resource);
}
static uint16_t next_block_header(void) { return *FAR_AT(uint16_ua, g_file_in_memory); }
static void skip_files(uint16_t count)
{
  for (; count != 0; count--)
    do g_file_in_memory += BLOCK_SIZE(next_block_header()) + HEADER_SIZE;
    while (BLOCK_TYPE(next_block_header()) != BLK_FILE_HEADER);
}

/* The key and the computer that wrote the orders: the host finds out that way whether two players use the same copy of the game. */
static void note_orders_key(void)
{
  if (!making_turns() || g_player_key_table == 0) return;
  struct OrdersKey *key = orders_key(g_current_player);
  memset(key, 0, sizeof *key);
  if (BLOCK_SIZE(g_block_header_word) != sizeof(struct OrdersInfo)) return;
  const struct OrdersInfo *info = &NEAR_AT(struct OrdersInfo, DS_BLOCK_DATA);
  key->key = info->key;
  memcpy(key->proof, info->computer, sizeof key->proof);
}

static void read_log(int16_t length)
{
  for (int16_t at = 0; at < length; at = (int16_t)(at + BLOCK_SIZE(g_block_header_word) + HEADER_SIZE)) {
    CALL(read_block);
    CALL(crt_far_memmove, ARG32(g_order_log + (uint16_t)at), ARG32(ds_far(DS_BLOCK_HEADER)), HEADER_SIZE);
    CALL(crt_far_memmove, ARG32(g_order_log + (uint16_t)at + HEADER_SIZE), ARG32(ds_far(DS_BLOCK_DATA)), BLOCK_SIZE(g_block_header_word));
  }
}

/* The player's own messages follow the log; they go to the end of the list. */
static void read_comments(void)
{
  uint32_t last = ds_far(DS_OWN_COMMENTS);
  while (*FAR_AT(uint32_ua, last) != 0) last = *FAR_AT(uint32_ua, last);
  while (BLOCK_TYPE(g_block_header_word) == BLK_MESSAGE_OUT) {
    uint32_t comment = CALL(heap_alloc, BLOCK_SIZE(g_block_header_word), HEAP_COMMENTS);
    *FAR_AT(uint32_ua, last) = comment;
    memcpy(LIN(comment), LINN(DS_BLOCK_DATA), BLOCK_SIZE(g_block_header_word));
    FAR_AT(struct Comment, comment)->next = 0;
    g_own_comment_count++;
    last = comment;
    CALL(read_block);
  }
}

/* load_orders: read an orders file into the log and the list of the player's messages.
 * Tag: 9:0x78a0 FUN_1040_78a0, FAR CDECL (name: near pointer to the file's name); AX = 0 when it could not be read.
 * Orders for another game or an earlier turn are not read, and that is no error. */
DECOMP(9, 0x78a0, load_orders, FAR_CDECL)
uint16_t load_orders(uint16_t name)
{
  enum { FRAME = 30, CATCH_AT = -30, RESOURCE_AT = -10, OPEN_READ = 16416, TUTORIAL_ORDERS = 10001, TUTORIAL_FILE = 10000,
         ORDERS_FROM_THE_FUTURE = 30 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t *resource = &BP_LOCAL(uint16_t, RESOURCE_AT), catcher = g_catch_buffer, answer = 1;
  g_order_log_length = 0;
  g_last_order_at = NO_ORDER;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(g_catch_buffer)) {
    g_catch_buffer = catcher;
    answer = g_file_in_memory == 0 && g_read_file_handle == NO_FILE;
    if (g_file_in_memory != 0) release_file_in_memory(*resource);
    else if (g_read_file_handle != NO_FILE) CALL(close_read_file);
    FRAME_LEAVE();
    return answer;
  }
  bool in_file = true;
  if ((g_game_flags & GAME_TUTORIAL) != 0 && g_current_player == 0 && making_turns()) {
    *resource = LoadResource(g_app_instance, FindResource(g_app_instance, TUTORIAL_ORDERS, TUTORIAL_FILE));
    if (*resource != 0) g_file_in_memory = LockResource(*resource);
    if (*resource == 0 || g_file_in_memory == 0) {
      g_catch_buffer = catcher;
      FRAME_LEAVE();
      return 0;
    }
    if (*FAR_AT(uint8_t, g_file_in_memory) <= g_current_turn) {
      g_file_in_memory = 0;
      release_file_in_memory(*resource);
    } else {
      g_file_in_memory++;
      skip_files(g_current_turn);
      in_file = false;
    }
  }
  if (in_file) CALL(open_file_to_read, name, OPEN_READ);
  CALL(read_block);
  if (g_game_id == file_header()->game_id && g_current_turn < file_header()->turn) CALL(report_file_error, ORDERS_FROM_THE_FUTURE);
  if (g_game_id == file_header()->game_id && g_current_turn == file_header()->turn) {
    uint16_t from_shareware = (file_header()->flags & FILE_FROM_SHAREWARE) != 0;
    g_file_version = file_header()->version;
    g_program_flags_c = (uint8_t)((g_program_flags_c & ~FLAG_C_FROM_SHAREWARE) | (from_shareware ? FLAG_C_FROM_SHAREWARE : 0));
    if (making_turns()) {
      struct Player *player = player_row(g_current_player);
      player->turn_flags = (uint16_t)((player->turn_flags & ~PLAYER_TURN_SHAREWARE) | (from_shareware ? PLAYER_TURN_SHAREWARE : 0));
    }
    CALL(read_block);
    int16_t length = NEAR_AT(int16_t, DS_BLOCK_DATA);
    note_orders_key();
    read_log(length);
    CALL(read_block);
    read_comments();
    answer = BLOCK_TYPE(g_block_header_word) == BLK_END;
    if (answer != 0) g_order_log_length = (uint16_t)length;
    if (g_file_in_memory != 0) {
      release_file_in_memory(*resource);
      g_file_in_memory = 0;
    } else {
      CALL(close_read_file);
    }
    g_catch_buffer = catcher;
    CALL(set_game_changed, 0);
  } else {
    if (g_file_in_memory != 0) {
      g_file_in_memory = 0;
      release_file_in_memory(*resource);
    } else {
      CALL(close_read_file);
    }
    g_catch_buffer = catcher;
  }
  FRAME_LEAVE();
  return answer;
}

/* check_orders_file: read the orders file of a player through to see whether it is whole.
 * Tag: 9:0x7c26 FUN_1040_7c26, FAR CDECL (player, error: out, near pointer); AX = 0 when it is not, and then error gets the reason. No reason is given
 * when there is no file. A file that cannot be opened leaves the catch point of this function set. */
DECOMP(9, 0x7c26, check_orders_file, FAR_CDECL)
uint16_t check_orders_file(uint16_t player, uint16_t error)
{
  enum { FRAME = 26, CATCH_AT = -26, ORDERS_FILE = 1, OPEN_READ = 32, NOT_FOUND = 4 };
  FRAME_ENTER(FRAME);
  uint16_t catcher = g_catch_buffer;
  volatile uint16_t whole = 1;
  g_order_log_length = 0;
  g_last_order_at = NO_ORDER;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(g_catch_buffer)) {
    g_catch_buffer = catcher;
    if (g_read_file_handle != NO_FILE) {
      CALL(close_read_file);
      NEAR_AT(uint16_ua, error) = BAD_FILE;
      whole = 0;
    }
    FRAME_LEAVE();
    return whole;
  }
  g_file_error = 0;
  if (CALL16(open_player_file, ORDERS_FILE, player, OPEN_READ) == 0) {
    if (g_file_error != NOT_FOUND) NEAR_AT(uint16_ua, error) = g_file_error;
    FRAME_LEAVE();
    return 0;
  }
  CALL(read_block);
  int16_t length = NEAR_AT(int16_t, DS_BLOCK_DATA);
  for (int16_t at = 0; at < length; at = (int16_t)(at + BLOCK_SIZE(g_block_header_word) + HEADER_SIZE)) CALL(read_block);
  do CALL(read_block);
  while (BLOCK_TYPE(g_block_header_word) == BLK_MESSAGE_OUT);
  if (BLOCK_TYPE(g_block_header_word) == BLK_END) {
    g_order_log_length = (uint16_t)length;
  } else {
    NEAR_AT(uint16_ua, error) = BAD_FILE;
    whole = 0;
  }
  CALL(close_read_file);
  g_catch_buffer = catcher;
  FRAME_LEAVE();
  return whole;
}

/* save_orders: write the log and the player's messages to the orders file.
 * Tag: 9:0x7d1e FUN_1040_7d1e, FAR CDECL (name: near pointer to the game's file name, player); AX = 0 when that failed.
 * A default production queue that is new since the turn was loaded is logged first. */
DECOMP(9, 0x7d1e, save_orders, FAR_CDECL)
uint16_t save_orders(uint16_t name, uint16_t player)
{
  enum { FRAME = 48, CATCH_AT = -46, INFO_AT = -28, ORDERS_FILE = 1, CANNOT_WRITE_ORDERS = 17, DS_ZIP_DEFAULT = DS_ZIP_PRESETS + offsetof(struct ZipPreset, kind) };
  FRAME_ENTER_REGS(FRAME, 2);
  if (player == g_current_player && (player_row(player)->status_flags & PLAYER_STATUS_COMPUTER) == 0) {
    uint16_t length = (uint16_t)((NEAR_AT(struct ZipPreset, DS_ZIP_PRESETS).count + 1) * sizeof(uint16_t));
    if (memcmp(player_row(player)->zip_production, LINN(DS_ZIP_DEFAULT), length) != 0) CALL(log_order, LOG_ZIP_PRODUCTION, length, DS_ZIP_DEFAULT);
  }
  memmove(LINN(DS_GAME_FILE_NAME), LINN(name), strlen(LINN(name)) + 1);
  if (CALL16(create_player_file, ORDERS_FILE, player, 0) == 0) {
    CALL(show_message, CANNOT_WRITE_ORDERS, SHOWN_AS_ERROR);
    FRAME_LEAVE();
    return 0;
  }
  uint16_t catcher = g_catch_buffer;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(g_catch_buffer)) {
    g_catch_buffer = catcher;
    CALL(close_read_file);
    FRAME_LEAVE();
    return 0;
  }
  struct OrdersInfo *info = &BP_LOCAL(struct OrdersInfo, INFO_AT);
  info->log_length = g_order_log_length;
  info->key = g_serial_number;
  memcpy(info->computer, g_computer_id, sizeof info->computer);
  CALL(write_block, BLK_ORDERS_INFO, sizeof *info, ARG32(bp_far(INFO_AT)));
  for (int16_t at = 0; (int16_t)g_order_log_length > at; at = (int16_t)(at + BLOCK_SIZE(order_at((uint16_t)at)) + HEADER_SIZE)) {
    uint16_t header = order_at((uint16_t)at);
    CALL(write_block, BLOCK_TYPE(header), BLOCK_SIZE(header), ARG32(g_order_log + (uint16_t)at + HEADER_SIZE));
  }
  uint32_t comment = g_own_comment_list;
  for (uint16_t left = g_own_comment_count; left != 0; left--) {
    CALL(write_block, BLK_MESSAGE_OUT, abs16(FAR_AT(struct Comment, comment)->length) + sizeof(struct Comment), ARG32(comment));
    comment = FAR_AT(struct Comment, comment)->next;
  }
  CALL(write_block, BLK_END, 0, ARG32(0));
  CALL(close_read_file);
  g_catch_buffer = catcher;
  CALL(set_game_changed, 0);
  g_program_flags_f |= FLAG_F_ORDERS_SAVED;
  FRAME_LEAVE();
  return 1;
}

/* write_tutorial_file: write a turn of the tutorial to disk.
 * Tag: 9:0x7eea FUN_1040_7eea, FAR CDECL (number: the turn, from 32 on a host file); AX = 1, 0 = it failed, 2 = there is no such turn.
 * Turns below 32 become the turn file of player 1 (.m1). Of the files from 32 on only number 37 gets the name of a host file (.hst). */
DECOMP(9, 0x7eea, write_tutorial_file, FAR_CDECL)
uint16_t write_tutorial_file(uint16_t number)
{
  enum { FRAME = 56, NAME_AT = -56, CATCH_AT = -26, RESOURCE_AT = -8, NO_SUCH_TURN = 2, SECOND_SET = 32, HOST_FILE = 37, TUTORIAL_NAME = 482,
         FIRST_FILES = 10003, FIRST_TYPE = 10002, SECOND_FILES = 10005, SECOND_TYPE = 10004, DS_DOT_HST = 2422, DS_DOT_M1 = 2427 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t *resource = &BP_LOCAL(uint16_t, RESOURCE_AT), catcher = g_catch_buffer;
  volatile uint16_t answer = 0;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(g_catch_buffer)) {
    g_catch_buffer = catcher;
    if (g_file_in_memory != 0) release_file_in_memory(*resource);
    else if (g_read_file_handle == NO_FILE) answer = 1;
    else CALL(close_read_file);
    FRAME_LEAVE();
    return answer;
  }
  bool second = (int16_t)number >= SECOND_SET;
  uint16_t skipped = second ? (uint16_t)(number - SECOND_SET) : number;
  *resource = LoadResource(g_app_instance, second ? FindResource(g_app_instance, SECOND_FILES, SECOND_TYPE) : FindResource(g_app_instance, FIRST_FILES, FIRST_TYPE));
  if (*resource != 0) g_file_in_memory = LockResource(*resource);
  if (*resource != 0 && g_file_in_memory != 0) {
    if (*FAR_AT(uint8_t, g_file_in_memory) <= (int16_t)skipped) {
      answer = NO_SUCH_TURN;
    } else {
      g_file_in_memory++;
      skip_files(skipped);
      uint16_t length = CALL16(load_string_near, TUTORIAL_NAME, bp_near(NAME_AT));
      strcpy(LINN(bp_near(NAME_AT) + length), LINN(number == HOST_FILE ? DS_DOT_HST : DS_DOT_M1));
      CALL(open_file_to_read, bp_near(NAME_AT), CREATE_FILE);
      do {
        uint16_t size = (uint16_t)(BLOCK_SIZE(next_block_header()) + HEADER_SIZE);
        CALL(write_file, ARG32(g_file_in_memory), size);
        g_file_in_memory += size;
      } while (BLOCK_TYPE(next_block_header()) != BLK_FILE_HEADER);
      CALL(close_read_file);
      answer = 1;
    }
    g_file_in_memory = 0;
    release_file_in_memory(*resource);
  }
  g_catch_buffer = catcher;
  FRAME_LEAVE();
  return answer;
}

/* The designs of the others that this player has seen. */
static void write_seen_designs(uint16_t player, uint16_t tables, uint16_t designs)
{
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++) {
    if ((player_row(other)->status_flags & PLAYER_STATUS_BIT_0) == 0 || other == player) continue;
    uint32_t design = NEAR_AT(uint32_ua, tables + other * sizeof(uint32_t));
    for (uint16_t n = 0; n < designs; n++, design += sizeof(struct ShipDesign))
      if ((FAR_AT(struct ShipDesign, design)->flags & DESIGN_FLAG_FREE) == 0) CALL(write_design, ARG32(design), 0);
  }
}

static void write_scores(void)
{
  enum { YEARS_KEPT = 100 };
  uint16_t oldest = g_current_turn <= YEARS_KEPT ? 0 : (uint16_t)(g_current_turn - YEARS_KEPT);
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    if (g_score_history[player] == 0) continue;
    for (int16_t n = 0; n < (int16_t)g_score_history_counts[player]; n++) {
      uint32_t score = g_score_history[player] + (uint32_t)n * sizeof(struct ScoreRecord);
      if (FAR_AT(struct ScoreRecord, score)->rank >= oldest) CALL(write_block, BLK_SCORE, sizeof(struct ScoreRecord), ARG32(score));
    }
  }
}

/* What the computer player remembers (its first word is the size of it all), in blocks of the greatest size. */
static void write_notes(void)
{
  uint32_t notes = NEAR_AT(uint32_ua, DS_NOTES);
  if (notes == 0 || *FAR_AT(uint16_ua, notes) <= sizeof(uint16_t)) return;
  uint16_t left = *FAR_AT(uint16_ua, notes);
  while ((int16_t)left > BLOCK_SIZE_MASK) {
    CALL(write_block, BLK_NOTES, BLOCK_SIZE_MASK, ARG32(notes));
    notes += BLOCK_SIZE_MASK;
    left = (uint16_t)(left - BLOCK_SIZE_MASK);
  }
  CALL(write_block, BLK_NOTES, left, ARG32(notes));
}

/* write_history_file: write all that a player knows about the universe from earlier turns to the player's history file.
 * Tag: 9:0x80da FUN_1040_80da, FAR CDECL (player); AX = 0 when that failed. */
DECOMP(9, 0x80da, write_history_file, FAR_CDECL)
uint16_t write_history_file(uint16_t player)
{
  enum { FRAME = 46, CATCH_AT = -42, COUNTS_AT = -22, HISTORY_FILE = 4, CANNOT_WRITE_HISTORY = 18, WELL_KNOWN = 3, ALWAYS = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (CALL16(create_player_file, HISTORY_FILE, player, 0) == 0) {
    CALL(show_message, CANNOT_WRITE_HISTORY, SHOWN_AS_ERROR);
    FRAME_LEAVE();
    return 0;
  }
  uint16_t catcher = g_catch_buffer;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(g_catch_buffer)) {
    g_catch_buffer = catcher;
    CALL(close_read_file);
    FRAME_LEAVE();
    return 0;
  }
  struct ValueOrder *counts = &BP_LOCAL(struct ValueOrder, COUNTS_AT); /* planets, fleets */
  *counts = (struct ValueOrder){g_planet_count, player_row(player)->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK};
  CALL(write_block, BLK_HISTORY, sizeof *counts, ARG32(bp_far(COUNTS_AT)));
  uint32_t planet = MK_FP(g_planet_table_segment, g_planet_table);
  for (int16_t n = 0; n < (int16_t)g_planet_count; n++, planet += sizeof(struct Planet))
    CALL(write_planet, ARG32(planet), FAR_AT(struct Planet, planet)->info_level >= WELL_KNOWN ? BLK_PLANET : BLK_PLANET_OLD, ALWAYS);
  CALL(write_block, BLK_MESSAGE_FILTER, g_message_filter_size, ARG32(ds_far(DS_MESSAGE_FILTER)));
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++)
    if (other != player && (player_row(other)->record_flags & PLAYER_RECORD_LONG_MASK) != 0) CALL(write_player, race_of(other), 0);
  write_seen_designs(player, DS_SHIP_DESIGNS, SHIP_DESIGNS_PER_PLAYER);
  write_seen_designs(player, DS_SB_DESIGNS, STARBASE_DESIGNS_PER_PLAYER);
  write_scores();
  write_notes();
  CALL(write_block, BLK_END, 0, ARG32(0));
  CALL(close_read_file);
  g_catch_buffer = catcher;
  FRAME_LEAVE();
  return 1;
}
