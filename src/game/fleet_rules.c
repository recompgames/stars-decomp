/* Decompiled code segment 10, part of it: capacity, range, fuel, removing designs, part cost. The rest of the segment: ui/fleet_pane.c, ui/cargo_dialog.c.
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

/* ---- What a fleet can carry, and its waypoints --------------------------------------------------------------------------------------------------- */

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
    uint32_t hull = CALL(hull_by_number, ship->hull);
    total = *FAR_AT(uint16_ua, hull + (what == HOLDS_FUEL ? HULL_FUEL : HULL_CARGO));
    for (uint16_t n = 0; n < ship->slot_count; n++) total = (uint16_t)(total + part_capacity(&ship->slots[n], what));
  }
  FRAME_LEAVE();
  return total;
}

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

/* ---- Amounts of cargo --------------------------------------------------------------------------------------------------------------------- */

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
  bool loads_record = record == 0, on_ground = kind == KIND_PLANET || kind == KIND_SPACE;
  uint16_t io = 0;
  if (loads_record) {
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
  if (loads_record && !has_none && !asks && answer != 0) {
    if (kind == KIND_PACKET) CALL(map_object_record_io, NOBODY, io);
    else if (kind == KIND_PLANET) CALL(planet_record_io, NOBODY, io);
    else if (kind != KIND_SPACE) CALL(fleet_record_io, NOBODY, io);
  }
  FRAME_LEAVE();
  return answer;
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

static inline const struct EngineRecord *engine_record(uint8_t item) { return LIN(CALL(engine_by_number, item)); }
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
  enum { TRAIT_PERCENT = 15, HUNDRED = 100 };
  uint16_t slot = engine_slot(design);
  if (slot == design->slot_count) return NO_ENGINE_USE;
  const struct ShipDesign *hull = LIN(CALL(hull_by_number, design->hull)); /* its slots are laid out like those of a design */
  if (hull->slots[slot].count > design->slots[slot].count) return NO_ENGINE_USE;
  int32_t use = engine_record(design->slots[slot].item)->fuel_use[(int16_t)warp];
  if (efficient) use += use * TRAIT_PERCENT / -HUNDRED;
  if (design->slots[slot].item == ENGINE_HYDRO_RAM_SCOOP) g_program_flags_a |= FLAG_A_RADIATING_ENGINES;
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
  enum { FRAME = 114, USES_AT = -100, KINDS = 4, FROM_LEG = -1, SAMPLE_WAY = 1000, ENDLESS = 1000000000, ROUND_UP = 9, TENTHS = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = fleet_at(fleet_far);
  g_program_flags_a &= (uint8_t)~FLAG_A_RADIATING_ENGINES;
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
  int32_t made = (int32_t)CALL(fleet_fuel_made, ARG32(fleet_far), warp, ARG32((uint32_t)(int32_t)(int16_t)(warp * warp)));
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
  uint32_t hull = CALL(hull_by_number, own_starbase_design((uint16_t)(planet->starbase & PLANET_STARBASE_DESIGN_MASK))->hull);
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

/* share_out_damage_and_cargo: after ships were moved between two fleet records, give each fleet its part of the damage, the fuel and the cargo. The number of
 * ships that moved comes from the fleets as they are stored; a record marked as empty is a new fleet, which had none.
 * Tag: 10:0x6c1c FUN_1048_6c1c, FAR CDECL (first, second: near pointers to fleet records); no result. No damage moves to a new fleet. */
DECOMP(10, 0x6c1c, share_out_damage_and_cargo, FAR_CDECL)
void share_out_damage_and_cargo(uint16_t first, uint16_t second)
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
static struct Planet *planet_at(uint16_t at) { return FAR_REC(struct Planet, g_planet_table_segment, at); }

/* remove_starbase_design: the starbases of a design that is deleted go away, and with them the ships and packets in the queues of their planets.
 * Tag: 10:0x7426 FUN_1048_7426, FAR CDECL (design: number of the starbase design, player); no result. */
DECOMP(10, 0x7426, remove_starbase_design, FAR_CDECL)
void remove_starbase_design(uint16_t design, uint16_t player)
{
  enum { FRAME = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t end = planets_end(), segment = g_planet_table_segment;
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
  CALL(share_out_damage_and_cargo, bp_near(KEPT_AT), bp_near(DROPPED_AT));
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

static inline uint8_t *queue_count(uint32_t queue) { return &FAR_AT(struct ListHeader, queue)->count; }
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
  if (g_selection_kind == KIND_PLANET && g_current_planet_queue != 0) {
    CALL(planet_record_io, g_current_planet_id, DS_CURSOR_PLANET);
    CALL(fill_production_list, g_production_list_box, ARG32(g_current_planet_queue), 0, 0);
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
  CALL(share_out_damage_and_cargo, bp_near(TARGET_AT), bp_near(SOURCE_AT));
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
static void apply_race_prices(const struct PartQuery *ref, uint16_t race, uint16_ua *costs) {
  enum { QUARTER = 2, HALF = 1, RESOURCES = 3 };
  bool weapon = ref->part.category == PART_BEAM_WEAPON || ref->part.category == PART_TORPEDO || ref->part.category == PART_BOMB;
  bool stargate = ref->part.category == PART_ORBITAL && ref->part.item <= LAST_STARGATE;
  if (weapon || stargate || ref->part.category == PART_TERRAFORMING) {
    uint16_t trait = CALL16(race_attribute, race, RACE_ATTR_PRIMARY_TRAIT);
    if ((stargate && trait == PRIMARY_TRAIT_INTERSTELLAR_TRAVELER) || (weapon && trait == PRIMARY_TRAIT_WAR_MONGER)) {
      cut_costs(costs, QUARTER);
    } else if (weapon && trait == PRIMARY_TRAIT_INNER_STRENGTH) {
      for (uint16_t n = 0; n < COSTS; n++) costs[n] = (uint16_t)(costs[n] + (costs[n] >> QUARTER));
    } else if (ref->part.category == PART_TERRAFORMING && trait == PRIMARY_TRAIT_CLAIM_ADJUSTER) {
      costs[RESOURCES] >>= HALF;
    }
  } else if (ref->part.category == PART_ENGINE && CALL16(race_has_trait, race, RACE_TRAIT_CHEAP_ENGINES) != 0) {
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
 * Tag: 10:0x7a92 FUN_1048_7a92, FAR CDECL (player: -1 = the prices of the record, part: near pointer to a PartQuery, costs: near pointer to four words); no
 * result. Bit 6 of g_program_flags_d says that the price is doubled. For terraforming and most planetary parts, which never get cheaper, the game decides that from
 * a local it has not set. */
DECOMP(10, 0x7a92, part_cost, FAR_CDECL)
void part_cost(int16_t player, uint16_t ref_at, uint16_t costs_at)
{
  enum { FRAME = 16, CHEAPER_AT = -6, HUNDRED = 100, NO_PLAYER_GIVEN = -1 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct PartQuery *ref = &NEAR_AT(struct PartQuery, ref_at);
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
  bool fixed_price = (ref->part.category & PART_TERRAFORMING) != 0 || ((ref->part.category & PART_PLANETARY) != 0 && ref->part.item <= LAST_FIXED_PLANETARY);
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
  if (*cheaper < 1 && CALL16(race_has_trait, race, RACE_TRAIT_BLEEDING_EDGE) != 0 && (g_program_flags_e & FLAG_E_PLAIN_PRICES) == 0 && needs_technology(part)) {
    g_program_flags_d |= FLAG_D_DOUBLED_PRICE;
    for (uint16_t n = 0; n < COSTS; n++) costs[n] = (uint16_t)(costs[n] << 1);
  } else {
    g_program_flags_d &= (uint8_t)~FLAG_D_DOUBLED_PRICE;
  }
  FRAME_LEAVE();
}
