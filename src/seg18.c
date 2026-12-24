#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runtime/fp80.h"
#include "src/crt34.h"
#include "src/stars.h"

/* The double DS:0x2050: the rounding constant added to the square root of a mine count in 18:0x5e0e. */
enum { DS_F64_MINEFIELD_ROUNDING = 0x2050, MINEFIELD_COUNT_AT = 6 };
static Fp80 ds_f64(uint16_t off)
{
  double value;
  memcpy(&value, LINN(off), sizeof value);
  return fp80_from_f64(value);
}

/* The fleet table: DS:0xBA/0xBC is a far pointer to one far pointer per fleet (count DS:0x553A). */
static inline uint16_t fleet_table_off(void) { return (uint16_t)g_fleet_table; }
static inline uint16_t fleet_table_seg(void) { return (uint16_t)(g_fleet_table >> 16); }

/* Decompiled code segment 18 (NE segment 18, selector 0x0090), the part 0x5584 to 0x60b2.
 * Original: stars26i.exe. Oracle: the original machine code, diffed by
 * tests/scenarios/test_seg18.c; Ghidra's pseudo-C in re/decomp/seg18 is only a reading aid.
 *
 * Segment 18 is the helper layer of the computer players (the callers are segments 17, 19 and 21).
 * This part holds the helpers that look at the production list and at the planets of the computer
 * player (the player DS:0x14c):
 *   18:0x5584 queue_terraform_item_maybe                  queue a terraforming item on a populated planet whose environment is off
 *   18:0x573e queue_stock_item_if_affordable_maybe        queue the last stock item (0x4800 to 0x6800) the planet can pay for
 *   18:0x58b0 queue_auto_item_for_crowded_planet_maybe    queue item 9 (auto-build) on a planet with many colonists
 *   18:0x59ba plan_planet_production                      decide the production of every planet of the player
 *   18:0x5bae split_fleets_by_design_maybe                split off the ships of the chosen designs into new fleets
 *   18:0x5d3c design_range_summary_maybe                  total of the ship counts of a design range and the design to replace
 *   18:0x5e0e square_minefield_counts                     round the mine count of every minefield to a perfect square (x87)
 *   18:0x5e82 follow_nearest_fleet_maybe                  point a fleet at the nearest other fleet of the player
 *   18:0x5fe6 nearest_free_planet_check_maybe             is the nearest planet that is still free close enough (random)
 *   18:0x60b2 list_own_planets_shuffled                   list the planets of the player in random order
 * Names: Ghidra's are all generic (FUN_1088_<off>) and none has an export name, so the C names
 * describe what each function does (CONVENTIONS rule f); they are descriptive, not the game's.
 *
 * The functions mirror their original frames (CONVENTIONS rule d): FRAME_ENTER_REGS(n, pushes) with
 * n the ENTER size and one push for each PUSH SI / PUSH DI. Near calls inside the segment are
 * PUSH CS; CALL near, i.e. far calls with a 4-byte return address, so a callee that mirrors a frame is
 * reached through rt_call_far. Callees in other segments that are not decompiled yet: CALL_ORIG. */
/* square_minefield_counts: 18:0x5e0e (Ghidra FUN_1088_5e0e), 116 bytes; x87. ENTER 8,0; PUSH SI.
 * FAR CDECL (no arguments); no result. For every map object of kind 0 (a minefield; the array DS:0x188e, count
 * DS:0x1892, 0x12 bytes each) the mine count (the dword at +6) is replaced by n * n with
 * n = ftol(sqrt(count) + the double DS:0x2050): the count is rounded to the square of the rounded square root.
 * The square root is the C runtime's (crt_sqrt_34_0d68; a negative count would be its domain error and is not
 * modelled), the sum is an fp80 addition. */
DECOMP(18, 0x5e0e, square_minefield_counts, FAR_CDECL)
void square_minefield_counts(void)
{
  FRAME_ENTER_REGS(8, 1);
  uint16_t seg = g_map_objects_segment_maybe;
  uint16_t end = (uint16_t)(g_map_objects + (uint16_t)(g_map_object_count * sizeof(struct MapObject)));
  if (end > g_map_objects) {
    Fp80 rounding = ds_f64(DS_F64_MINEFIELD_ROUNDING);
    for (uint16_t at = g_map_objects; at < end; at = (uint16_t)(at + sizeof(struct MapObject))) {
      struct MapObject *object = FAR_REC(struct MapObject, seg, at);
      if (map_object_kind(object->owner_kind_bits) != MAPOBJ_KIND_MINEFIELD) continue;
      int32_t count = (int32_t)*FAR_REC(uint32_ua, seg, (uint16_t)(at + MINEFIELD_COUNT_AT));
      Fp80 root = crt_sqrt_34_0d68(fp80_from_i32(count));
      int32_t n = fp80_to_i32_ftol(fp80_add(root, rounding));
      *FAR_REC(uint32_ua, seg, (uint16_t)(at + MINEFIELD_COUNT_AT)) = (uint32_t)n * (uint32_t)n;
    }
  }
  FRAME_LEAVE();
}

enum {
  NEAREST_PLANET_START = 10000000, NEAREST_PLANET_TURN = 0x3c, NEAREST_PLANET_FREE_AT = 13, PLANET_INFO_BYTES = 0x10,
  NEAREST_PLANET_FAR = 0x1de84, NEAREST_PLANET_MIDDLE = 0x15f90, NEAREST_PLANET_NEAR = 0xf424
};
/* nearest_free_planet_check_maybe: 18:0x5fe6 (Ghidra FUN_1088_5fe6), 203 bytes. ENTER 0x12,0; PUSH DI; PUSH SI.
 * FAR CDECL (planet, far pointer at [BP+6] to the planet's number word); AX = 1 or 0. Name provisional. Before
 * turn 60 (DS:0x82) the answer is 1. After it the smallest squared distance (8:0xbc50, signed 32 bit, start
 * 10000000) from the planet's position (DS:0x31ba) to every planet whose byte +0xd in the 16-byte info array
 * (DS:0x1600/0x1602) is 0 (a free planet; the planet itself counts when its byte is 0) decides:
 * above 0x1de84 (121476) 0; above 0x15f90 (90000) 0 when 8:0x8730(2) is not 0; at most 0xf424 (62500) 1;
 * else 1 when 8:0x8730(2) is 0, otherwise 0. */
DECOMP(18, 0x5fe6, nearest_free_planet_check_maybe, FAR_CDECL)
uint16_t nearest_free_planet_check_maybe(uint32_t planet)
{
  FRAME_ENTER_REGS(18, 2);
  int32_t best = NEAREST_PLANET_START;
  uint16_t number = *FAR_REC(uint16_ua, FP_SEG(planet), FP_OFF(planet));
  uint32_t position = NEAR_AT(uint32_ua, (uint16_t)(DS_PLANET_XY + number * 4));
  if (g_current_turn < NEAREST_PLANET_TURN) {
    FRAME_LEAVE();
    return 1;
  }
  uint16_t info_at = (uint16_t)(g_planet_info_array + NEAREST_PLANET_FREE_AT);
  int16_t index = 0;
  if ((int16_t)g_planet_count_in_game > 0) {
    uint16_t xy_at = DS_PLANET_XY;
    do {
      if (*FAR_REC(uint8_t, g_planet_info_array_segment, info_at) == 0) {
        int32_t distance = (int32_t)CALL(distance_squared, (uint16_t)NEAR_AT(uint32_ua, xy_at), (uint16_t)(NEAR_AT(uint32_ua, xy_at) >> 16),
                                              (uint16_t)position, (uint16_t)(position >> 16));
        if (distance < best) best = distance;
      }
      xy_at = (uint16_t)(xy_at + 4);
      info_at = (uint16_t)(info_at + PLANET_INFO_BYTES);
      index++;
    } while (index < (int16_t)g_planet_count_in_game);
  }
  uint16_t result;
  if (best > NEAREST_PLANET_FAR) {
    result = 0;
  } else if (best > NEAREST_PLANET_MIDDLE && CALL16(random_below, 2) != 0) {
    result = 0;
  } else if (best <= NEAREST_PLANET_NEAR) {
    result = 1;
  } else {
    result = CALL16(random_below, 2) == 0 ? 1 : 0;
  }
  FRAME_LEAVE();
  return result;
}

enum { OWN_PLANETS_NO_SHUFFLE = 8 };
/* list_own_planets_shuffled: 18:0x60b2 (Ghidra FUN_1088_60b2), 190 bytes. ENTER 0xa,0; PUSH DI; PUSH SI.
 * FAR CDECL (no arguments); no result. Fills the list of far pointers DS:0x1608 (count DS:0x4b62) with the planets
 * of the planet table (DS:0xB6, DS:0x4D96 records) whose owner is the current player DS:0x14c, in table order;
 * unless bit 3 of DS:0x791 is set it then shuffles the list: for i from 0 to count - 2 the entry i is swapped with
 * entry i + 8:0x8730(count - i). */
DECOMP(18, 0x60b2, list_own_planets_shuffled, FAR_CDECL)
void list_own_planets_shuffled(void)
{
  FRAME_ENTER_REGS(10, 2);
  g_object_ptr_count = 0;
  uint16_t seg = g_planet_table_segment_maybe;
  uint16_t at = g_planet_table;
  uint16_t end = (uint16_t)(at + (uint16_t)(g_planet_count * sizeof(struct Planet)));
  if (end > at) {
    do {
      if (FAR_REC(struct Planet, seg, at)->owner == g_current_player) {
        uint32_ua *entry = (uint32_ua *)LIN(MK_FP((uint16_t)(g_object_ptr_list >> 16), (uint16_t)((uint16_t)(g_object_ptr_count << 2) + (uint16_t)g_object_ptr_list)));
        *(uint32_ua *)entry = MK_FP(seg, at);
        g_object_ptr_count++;
      }
      at = (uint16_t)(at + sizeof(struct Planet));
    } while (at < end);
  }
  if ((g_ui_flags_b_maybe & OWN_PLANETS_NO_SHUFFLE) == 0 && (int16_t)(g_object_ptr_count - 1) > 0) {
    uint16_t i = 0;
    uint16_t entry_at = 0;
    do {
      uint16_t other = (uint16_t)(CALL16(random_below, (uint16_t)(g_object_ptr_count - i)) + i);
      uint16_t other_at = (uint16_t)(other << 2);
      uint32_t kept = *FAR_REC(uint32_ua, (uint16_t)(g_object_ptr_list >> 16), (uint16_t)((uint16_t)g_object_ptr_list + entry_at));
      uint32_t swapped = *FAR_REC(uint32_ua, (uint16_t)(g_object_ptr_list >> 16), (uint16_t)((uint16_t)g_object_ptr_list + other_at));
      *FAR_REC(uint32_ua, (uint16_t)(g_object_ptr_list >> 16), (uint16_t)((uint16_t)g_object_ptr_list + entry_at)) = swapped;
      *FAR_REC(uint32_ua, (uint16_t)(g_object_ptr_list >> 16), (uint16_t)((uint16_t)g_object_ptr_list + other_at)) = kept;
      entry_at = (uint16_t)(entry_at + 4);
      i++;
    } while ((int16_t)(g_object_ptr_count - 1) > (int16_t)i);
  }
  FRAME_LEAVE();
}

enum { DESIGN_ARRAY_FREE_FLAG = 2, DESIGN_COPY_AT = -150, DESIGN_RANGE_MAX = 0x7d00 };
/* design_range_summary_maybe: 18:0x5d3c (Ghidra FUN_1088_5d3c), 210 bytes. ENTER 0x96,0; PUSH DI; PUSH SI.
 * FAR CDECL (first, last: signed words at [BP+6], [BP+8]; age, word at [BP+0xA]; newest, near pointer to a word at
 * [BP+0xC]; stale, near pointer to a byte array at [BP+0xE]); AX = the sum of the build progress dwords
 * (ShipDesign +0x83) of the designs first..last in the design array DS:0x417a (ShipDesign[16]) that are not free
 * (flag bit 1 of +0x7c), at most 0x7d00. Name provisional. *newest = the design with the greatest stamp
 * (the word +0x7d), the first one on a tie, 0xffff when there is none. A design whose stamp is more than `age`
 * turns behind DS:0x82 (unsigned 16-bit difference) is dropped: with a build progress of 0 a copy of the design
 * with the free flag set is handed to 18:0x0630(copy, design number) (the copy is the frame buffer BP-0x96), else
 * stale[design number] = 1. */
DECOMP(18, 0x5d3c, design_range_summary_maybe, FAR_CDECL)
uint16_t design_range_summary_maybe(int16_t first, int16_t last, uint16_t age, uint16_t newest, uint16_t stale)
{
  FRAME_ENTER_REGS(150, 2);
  uint32_t total = 0;
  NEAR_AT(uint16_ua, newest) = 0xffff;
  for (int16_t number = first; number <= last; number++) {
    uint16_t design_at = (uint16_t)(DS_DEFAULT_SHIP_DESIGNS + (uint16_t)(number * sizeof(struct ShipDesign)));
    struct ShipDesign *design = (struct ShipDesign *)LINN(design_at);
    if ((design->flags & DESIGN_ARRAY_FREE_FLAG) != 0) continue;
    total += design->total_remaining;
    if (NEAR_AT(uint16_ua, newest) == 0xffff ||
        ((struct ShipDesign *)LINN((uint16_t)(DS_DEFAULT_SHIP_DESIGNS + (uint16_t)(NEAR_AT(uint16_ua, newest) * sizeof(struct ShipDesign)))))->turn_designed <
            design->turn_designed)
      NEAR_AT(uint16_ua, newest) = (uint16_t)number;
    if ((uint16_t)(g_current_turn - design->turn_designed) > age) {
      if (design->total_remaining == 0) {
        uint8_t *copy = (uint8_t *)LIN(MK_FP(rt_ss, (uint16_t)(rt_bp + DESIGN_COPY_AT)));
        memcpy(copy, design, sizeof(struct ShipDesign));
        copy[offsetof(struct ShipDesign, flags)] |= DESIGN_ARRAY_FREE_FLAG;
        (void)CALL(commit_design_to_slot_maybe, (uint16_t)(rt_bp + DESIGN_COPY_AT), (uint16_t)number);
      } else {
        NEAR_AT(uint8_t, (uint16_t)(number + stale)) = 1;
      }
    }
  }
  if (total > DESIGN_RANGE_MAX) total = DESIGN_RANGE_MAX;
  FRAME_LEAVE();
  return (uint16_t)total;
}

enum {
  SPLIT_DESIGNS = 16, SPLIT_MAX_FLEETS = 0x1f4, DS_FLEET_BUFFER = 0x4b8c, SELECT_FLEET_KIND = 2,
  PLAYER_ROW_COUNTS_AT = 4, SPLIT_COPY_AT = -144, SPLIT_NO_RECORD_ID = 0xffff
};
/* split_fleets_by_design_maybe: 18:0x5bae (Ghidra FUN_1088_5bae), 397 bytes. ENTER 0x90,0; PUSH DI; PUSH SI.
 * FAR CDECL (chosen, near pointer to 16 flag bytes, one per design, at [BP+6]); no result. Name provisional. While the
 * current player (DS:0x14c) has at most 500 fleets (Player.fleet_and_sb_counts & 0xfff) it looks (from fleet 0, the
 * table DS:0xBA ends at a null entry) for a fleet that is not empty (Fleet.flags bit 2) with ships (signed counts
 * above 0) of both a chosen design (flag byte non-zero) and an unchosen one, and splits it: the fleet is selected
 * (9:0x2a74(2, id)), 7:0x213c(DS:0x4b8c) makes a new fleet with the same settings, a copy of it goes to the frame
 * buffer BP-0x90, the ships of every chosen design move from the fleet buffer DS:0x4b8c (count set to 0) into the copy,
 * 10:0x6c1c(DS:0x4b8c, copy) is told, and both records are written back with 7:0x153e(0xffff, record). Then the search
 * starts again. Nothing happens when no design is chosen. */
DECOMP(18, 0x5bae, split_fleets_by_design_maybe, FAR_CDECL)
void split_fleets_by_design_maybe(uint16_t chosen)
{
  FRAME_ENTER_REGS(144, 2);
  int16_t first = -1;
  for (int16_t design = 0; design < SPLIT_DESIGNS; design++)
    if (NEAR_AT(uint8_t, (uint16_t)(chosen + design)) != 0 && first == -1) first = design;
  if (first == -1) {
    FRAME_LEAVE();
    return;
  }
  for (;;) {
    uint16_t row = (uint16_t)(g_current_player * sizeof(struct Player));
    if ((NEAR_AT(uint16_ua, (uint16_t)(row + DS_PLAYERS + PLAYER_ROW_COUNTS_AT)) & PLAYER_FLEET_COUNT_MASK) > SPLIT_MAX_FLEETS) break;
    if ((int16_t)g_fleet_count <= 0) break;
    bool split_done = false;
    uint16_t table_at = fleet_table_off();
    uint16_t table_seg = fleet_table_seg();
    int16_t index = 0;
    do {
      uint32_t fleet_ptr = *FAR_REC(uint32_ua, table_seg, table_at);
      if (fleet_ptr == 0) {
        FRAME_LEAVE();
        return;
      }
      const struct Fleet *fleet = FAR_REC(struct Fleet, FP_SEG(fleet_ptr), FP_OFF(fleet_ptr));
      if (fleet->owner == g_current_player && (fleet->flags & FLEET_FLAG_EMPTY) == 0) {
        bool has_chosen = false, has_other = false, mixed = false;
        for (int16_t design = 0; design < SPLIT_DESIGNS && !mixed; design++) {
          if ((int16_t)fleet->ship_count[design] <= 0) continue;
          if (NEAR_AT(uint8_t, (uint16_t)(chosen + design)) != 0) {
            if (has_other) mixed = true;
            else has_chosen = true;
          } else {
            if (has_chosen) mixed = true;
            else has_other = true;
          }
        }
        if (mixed) {
          (void)CALL(select_object, SELECT_FLEET_KIND, fleet->id);
          uint32_t created = CALL(duplicate_fleet, DS_FLEET_BUFFER);
          struct Fleet *copy = (struct Fleet *)LIN(MK_FP(rt_ss, (uint16_t)(rt_bp + SPLIT_COPY_AT)));
          memcpy(copy, FAR_REC(struct Fleet, FP_SEG(created), FP_OFF(created)), sizeof(struct Fleet));
          struct Fleet *buffer = (struct Fleet *)LINN(DS_FLEET_BUFFER);
          for (int16_t design = 0; design < SPLIT_DESIGNS; design++) {
            if (NEAR_AT(uint8_t, (uint16_t)(chosen + design)) == 0) continue;
            copy->ship_count[design] = buffer->ship_count[design];
            buffer->ship_count[design] = 0;
          }
          (void)CALL(split_fleet_buffers_maybe, DS_FLEET_BUFFER, (uint16_t)(rt_bp + SPLIT_COPY_AT));
          (void)CALL(fleet_record_io, SPLIT_NO_RECORD_ID, DS_FLEET_BUFFER);
          (void)CALL(fleet_record_io, SPLIT_NO_RECORD_ID, (uint16_t)(rt_bp + SPLIT_COPY_AT));
          split_done = true;
          break;
        }
      }
      table_at = (uint16_t)(table_at + 4);
      index++;
    } while (index < (int16_t)g_fleet_count);
    if (!split_done) break;
  }
  FRAME_LEAVE();
}

enum {
  FOLLOW_NO_BEST = 9999999, FOLLOW_WAYPOINT_AT = -38, FOLLOW_TARGET_AT = -34, FOLLOW_FLAGS_AT = -32,
  FOLLOW_FLAGS_HIGH_KEEP = 0xf2, FOLLOW_FLAGS_HIGH_FLEET = 0x02, FOLLOW_FLAGS_HIGH_SET = 0x10,
  FOLLOW_FLAGS_LOW_KEEP_HIGH_NIBBLE = 0xf0, FOLLOW_FLAGS_LOW_MASK = 0x6f, FOLLOW_FLAGS_LOW_SET = 0x60
};
/* follow_nearest_fleet_maybe: 18:0x5e82 (Ghidra FUN_1088_5e82), 356 bytes. ENTER 0x26,0; PUSH DI; PUSH SI.
 * FAR CDECL (fleet, far pointer at [BP+6]; lowest, highest: signed design numbers at [BP+0xA], [BP+0xC]; near_limit,
 * far_limit: dwords at [BP+0xE], [BP+0x12]); AX = 1 when the fleet was given a new waypoint, else 0. Name provisional.
 * Looks through the fleet table (DS:0xBA, count DS:0x553A, it ends at a null entry) for the nearest (squared distance, 8:0xbc50
 * of the two positions at Fleet +8) fleet of the current player DS:0x14c that has ships (a non-zero count word) of a design
 * from `lowest` to `highest`; the walk ends when it reaches `fleet` itself. When there is one and its squared distance is at
 * most near_limit^2, or at most far_limit^2 and 8:0x8730(2) is not 0, then 18:0x3bb4(fleet, 1) is called and a waypoint
 * is built on the frame (BP-0x26: the position of that fleet, its id as the target, flags word: high byte
 * (stale bits & 0xe2) | 0x12 and low byte 0x60 (fleet target); the other bytes stay as the stack held them) and
 * handed to 18:0x2664(fleet, waypoint, 0). */
DECOMP(18, 0x5e82, follow_nearest_fleet_maybe, FAR_CDECL)
uint16_t follow_nearest_fleet_maybe(uint32_t fleet, int16_t lowest, int16_t highest, int32_t near_limit, int32_t far_limit)
{
  FRAME_ENTER_REGS(38, 2);
  uint32_t best_fleet = 0;
  int32_t best = FOLLOW_NO_BEST;
  if ((int16_t)g_fleet_count > 0) {
    uint16_t table_at = 0;
    int16_t index = 0;
    do {
      uint32_t entry = *FAR_REC(uint32_ua, fleet_table_seg(), (uint16_t)(fleet_table_off() + table_at));
      if (entry == 0) break;
      const struct Fleet *other = FAR_REC(struct Fleet, FP_SEG(entry), FP_OFF(entry));
      if (other->owner == g_current_player) {
        if (entry == fleet) break;
        bool has_ships = false;
        for (int16_t design = lowest; design <= highest && !has_ships; design++)
          has_ships = *FAR_REC(uint16_ua, FP_SEG(entry), (uint16_t)(FP_OFF(entry) + offsetof(struct Fleet, ship_count) + (uint16_t)(design * 2))) != 0;
        if (has_ships) {
          int32_t distance = (int32_t)CALL(distance_squared, (uint16_t)FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->xy,
                                                (uint16_t)(FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->xy >> 16), (uint16_t)other->xy,
                                                (uint16_t)(other->xy >> 16));
          if (distance < best) {
            best = distance;
            best_fleet = entry;
          }
        }
      }
      table_at = (uint16_t)(table_at + 4);
      index++;
    } while (index < (int16_t)g_fleet_count);
  }
  uint16_t result = 0;
  if (best_fleet != 0) {
    bool accept = (int32_t)((uint32_t)near_limit * (uint32_t)near_limit) >= best;
    if (!accept && (int32_t)((uint32_t)far_limit * (uint32_t)far_limit) >= best && CALL16(random_below, 2) != 0) accept = true;
    if (accept) {
      (void)CALL(clear_fleet_task, FP_OFF(fleet), FP_SEG(fleet), 1);
      const struct Fleet *target = FAR_REC(struct Fleet, FP_SEG(best_fleet), FP_OFF(best_fleet));
      BP_LOCAL(uint16_ua, FOLLOW_TARGET_AT) = target->id;
      BP_LOCAL(uint8_t, FOLLOW_FLAGS_AT + 1) = (uint8_t)((BP_LOCAL(uint8_t, FOLLOW_FLAGS_AT + 1) & FOLLOW_FLAGS_HIGH_KEEP) | FOLLOW_FLAGS_HIGH_FLEET);
      BP_LOCAL(uint32_ua, FOLLOW_WAYPOINT_AT) = target->xy;
      BP_LOCAL(uint8_t, FOLLOW_FLAGS_AT) = (uint8_t)(BP_LOCAL(uint8_t, FOLLOW_FLAGS_AT) & FOLLOW_FLAGS_LOW_KEEP_HIGH_NIBBLE);
      BP_LOCAL(uint8_t, FOLLOW_FLAGS_AT + 1) = (uint8_t)(BP_LOCAL(uint8_t, FOLLOW_FLAGS_AT + 1) | FOLLOW_FLAGS_HIGH_SET);
      BP_LOCAL(uint8_t, FOLLOW_FLAGS_AT) = (uint8_t)((BP_LOCAL(uint8_t, FOLLOW_FLAGS_AT) & FOLLOW_FLAGS_LOW_MASK) | FOLLOW_FLAGS_LOW_SET);
      (void)CALL(set_fleet_destination, FP_OFF(fleet), FP_SEG(fleet), (uint16_t)(rt_bp + FOLLOW_WAYPOINT_AT), 0);
      result = 1;
    }
  }
  FRAME_LEAVE();
  return result;
}

enum {
  CROWDED_COLONISTS_MIN = 0x640, CROWDED_COLONISTS_DIVISOR = 0x50, CROWDED_DEFENCE_AT = 24, CROWDED_DEFENCE_MASK = 0xfff,
  PRODITEM_ITEM_NINE = 0x2400, CROWDED_ITEM_NINE = 9, CROWDED_QUANTITY_MAX = 4, CROWDED_QUEUE_FLAGS = 0x10001,
  PRODLIST_COUNT_AT = 3, PRODLIST_ENTRIES_AT = 4
};
/* queue_auto_item_for_crowded_planet_maybe: 18:0x58b0 (Ghidra FUN_1088_58b0), 266 bytes. ENTER 6,0; PUSH DI; PUSH SI.
 * FAR CDECL (planet, far pointer at [BP+6]); AX = 1 when 18:0x2732 was called, else 0. Name provisional. For a planet with
 * at least 1600 colonists (the dword at +0x28) whose colonists / 80 are more than its word +0x18 & 0xfff: unless an
 * item of the production list DS:0xcd2 (far pointer; count byte +3, ProdItem entries from +4) is the item 9 (kind bits
 * (w1 & 0xe) == 2 and (dword & 0x1fc00) == 0x2400), the planet's entry list (DS:0x5a62, count DS:0x6686) is searched for
 * the first item 9 with a non-zero quantity (word & 0x3ff); then 18:0x2732(9, min(quantity, 4), 0x10001) is called. */
DECOMP(18, 0x58b0, queue_auto_item_for_crowded_planet_maybe, FAR_CDECL)
uint16_t queue_auto_item_for_crowded_planet_maybe(uint32_t planet)
{
  FRAME_ENTER_REGS(6, 2);
  const struct Planet *record = FAR_REC(struct Planet, FP_SEG(planet), FP_OFF(planet));
  int32_t colonists = (int32_t)record->surface_cargo[3];
  if (colonists < CROWDED_COLONISTS_MIN) goto none;
  {
    int32_t wanted = colonists / CROWDED_COLONISTS_DIVISOR;
    uint16_t defence = (uint16_t)(*FAR_REC(uint16_ua, FP_SEG(planet), (uint16_t)(FP_OFF(planet) + CROWDED_DEFENCE_AT)) & CROWDED_DEFENCE_MASK);
    int16_t wanted_high = (int16_t)((uint32_t)wanted >> 16);
    if (wanted_high < 0 || (wanted_high == 0 && defence >= (uint16_t)wanted)) goto none;
  }
  {
    uint32_t list = g_production_list;
    uint8_t count = *FAR_REC(uint8_t, FP_SEG(list), (uint16_t)(FP_OFF(list) + PRODLIST_COUNT_AT));
    uint16_t at = (uint16_t)(FP_OFF(list) + PRODLIST_ENTRIES_AT);
    for (uint16_t i = 0; i < count; i++, at = (uint16_t)(at + sizeof(struct ProdItem))) {
      const struct ProdItem *item = FAR_REC(struct ProdItem, FP_SEG(list), at);
      uint32_t both = (uint32_t)item->w0 | ((uint32_t)item->w1 << 16);
      if ((item->w1 & PRODITEM_W1_KIND_MASK) == PRODITEM_W1_KIND_SPECIAL && (both & PRODITEM_ITEM_DWORD_MASK) == PRODITEM_ITEM_NINE) goto none;
    }
  }
  {
    int16_t index = 0;
    uint16_t at = g_entry_list_ptr_maybe;
    if ((int16_t)g_entry_list_count_maybe > 0) {
      do {
        const struct ProdItem *item = (const struct ProdItem *)LINN(at);
        uint32_t both = (uint32_t)item->w0 | ((uint32_t)item->w1 << 16);
        if ((item->w1 & PRODITEM_W1_KIND_MASK) == PRODITEM_W1_KIND_SPECIAL && (both & PRODITEM_ITEM_DWORD_MASK) == PRODITEM_ITEM_NINE &&
            (item->w0 & PRODITEM_QTY_MASK) >= 1)
          break;
        at = (uint16_t)(at + sizeof(struct ProdItem));
        index++;
      } while (index < (int16_t)g_entry_list_count_maybe);
    }
    if ((int16_t)g_entry_list_count_maybe <= index) goto none;
    int16_t quantity = (int16_t)(((struct ProdItem *)LINN((uint16_t)(g_entry_list_ptr_maybe + (uint16_t)(index << 2))))->w0 & PRODITEM_QTY_MASK);
    if (quantity > CROWDED_QUANTITY_MAX) quantity = CROWDED_QUANTITY_MAX;
    (void)CALL(queue_production, CROWDED_ITEM_NINE, (uint16_t)quantity, (uint16_t)CROWDED_QUEUE_FLAGS, (uint16_t)(CROWDED_QUEUE_FLAGS >> 16));
    FRAME_LEAVE();
    return 1;
  }
none:
  FRAME_LEAVE();
  return 0;
}

enum {
  STOCK_ITEM_FIRST = 0x4800, STOCK_ITEM_LAST = 0x6800, STOCK_COST_AT = -26, STOCK_RESOURCES = 4, STOCK_ITEM_BITS = 0x7f,
  STOCK_ITEM_SHIFT = 10, STOCK_QUANTITY = 1, STOCK_QUEUE_FLAGS = 0x10001
};
/* queue_stock_item_if_affordable_maybe: 18:0x573e (Ghidra FUN_1088_573e), 370 bytes. ENTER 0x1c,0; PUSH DI; PUSH SI.
 * FAR CDECL (planet, far pointer at [BP+6]; available, near pointer to four dwords at [BP+0xA]; spent, near pointer to
 * four dwords at [BP+0xC]); AX = 1 when 18:0x2732 was called, else 0. Name provisional. 0 when an item of the production list
 * DS:0xcd2 (far pointer; count byte +3; ProdItem entries from +4) has the kind bits (w1 & 0xe) == 2 and an item field
 * ((w0 | w1 << 16) & 0x1fc00) from 0x4800 to 0x6800. Else the last such item of the planet's entry list (DS:0x5a62, count
 * DS:0x6686) is costed by 26:0x21e4(planet, item, cost on the frame at BP-0x1a (four dwords), DS:0x14c, 1); when for every
 * positive cost spent[k] + cost[k] is at most available[k] (signed), 18:0x2732(item index, 1, 0x10001) is called, the
 * costs are added to spent and the answer is 1. */
DECOMP(18, 0x573e, queue_stock_item_if_affordable_maybe, FAR_CDECL)
uint16_t queue_stock_item_if_affordable_maybe(uint32_t planet, uint16_t available, uint16_t spent)
{
  FRAME_ENTER_REGS(28, 2);
  {
    uint32_t list = g_production_list;
    uint8_t count = *FAR_REC(uint8_t, FP_SEG(list), (uint16_t)(FP_OFF(list) + PRODLIST_COUNT_AT));
    uint16_t at = (uint16_t)(FP_OFF(list) + PRODLIST_ENTRIES_AT);
    for (uint16_t i = 0; i < count; i++, at = (uint16_t)(at + sizeof(struct ProdItem))) {
      const struct ProdItem *item = FAR_REC(struct ProdItem, FP_SEG(list), at);
      uint32_t both = (uint32_t)item->w0 | ((uint32_t)item->w1 << 16);
      uint32_t field = both & PRODITEM_ITEM_DWORD_MASK;
      if ((item->w1 & PRODITEM_W1_KIND_MASK) == PRODITEM_W1_KIND_SPECIAL && field >= STOCK_ITEM_FIRST && field <= STOCK_ITEM_LAST) goto none;
    }
  }
  int16_t index = (int16_t)(g_entry_list_count_maybe - 1);
  for (; index >= 0; index--) {
    const struct ProdItem *item = (const struct ProdItem *)LINN((uint16_t)(g_entry_list_ptr_maybe + (uint16_t)(index << 2)));
    uint32_t field = ((uint32_t)item->w0 | ((uint32_t)item->w1 << 16)) & PRODITEM_ITEM_DWORD_MASK;
    if ((item->w1 & PRODITEM_W1_KIND_MASK) == PRODITEM_W1_KIND_SPECIAL && field >= STOCK_ITEM_FIRST && field <= STOCK_ITEM_LAST) break;
  }
  if (index < 0) goto none;
  (void)CALL(production_item_cost, FP_OFF(planet), FP_SEG(planet), (uint16_t)(g_entry_list_ptr_maybe + (uint16_t)(index << 2)), MEM_SEL_DGROUP,
                                       (uint16_t)(rt_bp + STOCK_COST_AT), g_current_player, STOCK_QUANTITY);
  {
    uint16_t resource;
    for (resource = 0; resource < STOCK_RESOURCES; resource++) {
      int32_t cost = BP_LOCAL(int32_ua, STOCK_COST_AT + 4 * resource);
      if (cost > 0 &&
          (int32_t)((uint32_t)NEAR_AT(int32_ua, (uint16_t)(spent + 4 * resource)) + (uint32_t)cost) > NEAR_AT(int32_ua, (uint16_t)(available + 4 * resource)))
        break;
    }
    if (resource != STOCK_RESOURCES) goto none;
  }
  {
    uint32_t entry = *(uint32_ua *)LINN((uint16_t)(g_entry_list_ptr_maybe + (uint16_t)(index << 2)));
    (void)CALL(queue_production, (uint16_t)((entry >> STOCK_ITEM_SHIFT) & STOCK_ITEM_BITS), STOCK_QUANTITY, (uint16_t)STOCK_QUEUE_FLAGS,
                    (uint16_t)(STOCK_QUEUE_FLAGS >> 16));
    for (uint16_t resource = 0; resource < STOCK_RESOURCES; resource++)
      NEAR_AT(uint32_ua, (uint16_t)(spent + 4 * resource)) = (uint32_t)(NEAR_AT(uint32_ua, (uint16_t)(spent + 4 * resource)) +
                                                                       (uint32_t)BP_LOCAL(int32_ua, STOCK_COST_AT + 4 * resource));
  }
  FRAME_LEAVE();
  return 1;
none:
  FRAME_LEAVE();
  return 0;
}

enum {
  TERRAFORM_ITEM_FIELD = 0x3000, TERRAFORM_PLAYER_KIND_AT = 7, TERRAFORM_PLAYER_KIND_MASK = 0xe0, TERRAFORM_PLAYER_KIND_NONE = 0x80,
  TERRAFORM_MIN_COLONISTS = 0xc8, TERRAFORM_AXES = 3, TERRAFORM_PLANET_ENV_AT = 12, TERRAFORM_PLAYER_ENV_AT = 16,
  TERRAFORM_COST_AT = -22, TERRAFORM_QUANTITY_MAX = 4, TERRAFORM_QUEUE_FLAGS = 0x10001, TERRAFORM_QUANTITY_KEEP = 0xfc00
};
/* queue_terraform_item_maybe: 18:0x5584 (Ghidra FUN_1088_5584), 442 bytes. ENTER 0x1c,0; PUSH DI; PUSH SI.
 * FAR CDECL (planet, far pointer at [BP+6]; spent, near pointer to four dwords at [BP+0xC]); AX = 1 when 18:0x2732 was
 * called, else 0. Name provisional (item 12 of the auto-build class, read here as terraforming; not checked against the game). 0 when the
 * current player's row has the kind 0x80 in the high bits of byte +7, when the planet has fewer than 200 colonists (dword
 * +0x28), when the production list DS:0xcd2 holds an item 12 (kind bits (w1 & 0xe) == 2, (dword & 0x1fc00) == 0x3000), when
 * the planet's three environment bytes (+0xc) are equal to the player's (row +0x10 to +0x12; the axis with the greatest
 * distance is looked for, none gives 0) or when the entry list (DS:0x5a62, count DS:0x6686) holds no such item with a quantity.
 * Else 18:0x2732(item index, min(quantity, 4), 0x10001) is called, the entry's quantity is cleared (w0 & 0xfc00), 26:0x21e4(planet,
 * entry, cost on the frame at BP-0x16, DS:0x14c, 1) costs it and spent[k] += min(quantity, 4) * cost[k] with the quantity read
 * again after the clear (so 0 unless 26:0x21e4 changes it). */
DECOMP(18, 0x5584, queue_terraform_item_maybe, FAR_CDECL)
uint16_t queue_terraform_item_maybe(uint32_t planet, uint16_t spent)
{
  FRAME_ENTER_REGS(28, 2);
  uint16_t row = (uint16_t)(g_current_player * sizeof(struct Player));
  if ((NEAR_AT(uint8_t, (uint16_t)(row + DS_PLAYERS + TERRAFORM_PLAYER_KIND_AT)) & TERRAFORM_PLAYER_KIND_MASK) == TERRAFORM_PLAYER_KIND_NONE) goto none;
  if ((int32_t)FAR_REC(struct Planet, FP_SEG(planet), FP_OFF(planet))->surface_cargo[3] < TERRAFORM_MIN_COLONISTS) goto none;
  {
    uint32_t list = g_production_list;
    uint8_t count = *FAR_REC(uint8_t, FP_SEG(list), (uint16_t)(FP_OFF(list) + PRODLIST_COUNT_AT));
    uint16_t at = (uint16_t)(FP_OFF(list) + PRODLIST_ENTRIES_AT);
    for (uint16_t i = 0; i < count; i++, at = (uint16_t)(at + sizeof(struct ProdItem))) {
      const struct ProdItem *item = FAR_REC(struct ProdItem, FP_SEG(list), at);
      uint32_t both = (uint32_t)item->w0 | ((uint32_t)item->w1 << 16);
      if ((item->w1 & PRODITEM_W1_KIND_MASK) == PRODITEM_W1_KIND_SPECIAL && (both & PRODITEM_ITEM_DWORD_MASK) == TERRAFORM_ITEM_FIELD) goto none;
    }
  }
  {
    int16_t axis_best = -1, distance_best = 0;
    for (int16_t axis = 0; axis < TERRAFORM_AXES; axis++) {
      int16_t wanted = (int8_t)NEAR_AT(uint8_t, (uint16_t)(row + DS_PLAYERS + TERRAFORM_PLAYER_ENV_AT + axis));
      int16_t have = (int8_t)*FAR_REC(uint8_t, FP_SEG(planet), (uint16_t)(FP_OFF(planet) + TERRAFORM_PLANET_ENV_AT + axis));
      int16_t distance = (int16_t)(have - wanted);
      if (distance < 0) distance = (int16_t)-distance;
      if (distance > distance_best) {
        axis_best = axis;
        distance_best = distance;
      }
    }
    if (axis_best == -1) goto none;
  }
  {
    int16_t index = 0;
    uint16_t at = g_entry_list_ptr_maybe;
    if ((int16_t)g_entry_list_count_maybe > 0) {
      do {
        const struct ProdItem *item = (const struct ProdItem *)LINN(at);
        uint32_t both = (uint32_t)item->w0 | ((uint32_t)item->w1 << 16);
        if ((item->w1 & PRODITEM_W1_KIND_MASK) == PRODITEM_W1_KIND_SPECIAL && (both & PRODITEM_ITEM_DWORD_MASK) == TERRAFORM_ITEM_FIELD &&
            (item->w0 & PRODITEM_QTY_MASK) >= 1)
          break;
        at = (uint16_t)(at + sizeof(struct ProdItem));
        index++;
      } while (index < (int16_t)g_entry_list_count_maybe);
    }
    if ((int16_t)g_entry_list_count_maybe <= index) goto none;
    uint16_t entry_at = (uint16_t)(index << 2);
    struct ProdItem *entry = (struct ProdItem *)LINN((uint16_t)(g_entry_list_ptr_maybe + entry_at));
    int16_t quantity = (int16_t)(entry->w0 & PRODITEM_QTY_MASK);
    if (quantity > TERRAFORM_QUANTITY_MAX) quantity = TERRAFORM_QUANTITY_MAX;
    uint32_t both = (uint32_t)entry->w0 | ((uint32_t)entry->w1 << 16);
    (void)CALL(queue_production, (uint16_t)((both >> STOCK_ITEM_SHIFT) & STOCK_ITEM_BITS), (uint16_t)quantity,
                    (uint16_t)TERRAFORM_QUEUE_FLAGS, (uint16_t)(TERRAFORM_QUEUE_FLAGS >> 16));
    ((struct ProdItem *)LINN((uint16_t)(g_entry_list_ptr_maybe + entry_at)))->w0 &= TERRAFORM_QUANTITY_KEEP;
    (void)CALL(production_item_cost, FP_OFF(planet), FP_SEG(planet), (uint16_t)(entry_at + g_entry_list_ptr_maybe), MEM_SEL_DGROUP,
                                         (uint16_t)(rt_bp + TERRAFORM_COST_AT), g_current_player, 1);
    for (uint16_t resource = 0; resource < STOCK_RESOURCES; resource++) {
      int16_t again = (int16_t)(((struct ProdItem *)LINN((uint16_t)(g_entry_list_ptr_maybe + entry_at)))->w0 & PRODITEM_QTY_MASK);
      if (again > TERRAFORM_QUANTITY_MAX) again = TERRAFORM_QUANTITY_MAX;
      NEAR_AT(uint32_ua, (uint16_t)(spent + 4 * resource)) = (uint32_t)(NEAR_AT(uint32_ua, (uint16_t)(spent + 4 * resource)) +
                                                                       (uint32_t)((int32_t)again * BP_LOCAL(int32_ua, TERRAFORM_COST_AT + 4 * resource)));
    }
  }
  FRAME_LEAVE();
  return 1;
none:
  FRAME_LEAVE();
  return 0;
}

enum {
  PLAN_KIND_NONE = 0, PLAN_KIND_SPENDS = 0xa0, PLAN_COLONISTS_MIN_KIND_NONE = 0x28, PLAN_COLONISTS_MIN = 0x3c,
  PLAN_INFO_BUSY_AT = 2, PLAN_AFFORDABLE_MIN = 3, PLAN_SELECT_PLANET = 1, PLAN_LATE_SKIP_FLAG = 8, PLAN_SIZE_BIAS = 2,
  PLAN_TURNS_PER_SIZE = 10
};
/* plan_planet_production: 18:0x59ba (Ghidra FUN_1088_59ba), 500 bytes. ENTER 0xe,0; PUSH DI; PUSH SI.
 * FAR CDECL (unused word at [BP+6]; turn_arg at [BP+8]; third word at [BP+0xA], which with [BP+8] is the dword given to
 * 18:0x50ee and alone the last argument of 18:0x52b6; available, near pointer to four dwords at [BP+0xC]; spent, near
 * pointer to four dwords at [BP+0xE]). No result. Name provisional. The production planner of the computer players:
 * 18:0x2aa4() and 18:0x50ee(turn_arg, third) run first, then every planet of the far pointer list DS:0x1608 (count
 * DS:0x4b62, read again for each planet; a null pointer ends the walk) is looked at. With the kind bits (byte +7 & 0xe0)
 * of the current player's row (DS:0x14c) at 0 the planet needs 0x28 colonists (dword +0x28, signed), otherwise 0x3c
 * colonists or the byte +2 of its 16-byte entry (id * 16) in the info array DS:0x1600 not 0. Such a planet is filled
 * into 18:0x3558(planet, available) and 18:0x3600(planet, spent), skipped unless kind 0xa0 has spent[k] <= available[k]
 * (signed) for at least three of the four amounts, and handled with 9:0x2a74(1, planet id) and 26:0x0100(turn_arg).
 * Then, for kind 0 or a planet with the info byte 0, the planner tries 18:0x52b6, 18:0x4cf4, 18:0x573e and 18:0x58b0 in
 * that order until one answers non-zero; for kind 0x80 only 18:0x52b6; for any other kind none of them. A kind other
 * than 0 that has still queued nothing then tries 18:0x5584. 26:0x0810(queued) closes the planet. At the end, unless
 * flag 8 of DS:0x80 is set, 18:0x419a(turn_arg) is called when (DS:0x74 + 2) * 10 <= the turn DS:0x82 (unsigned, 16 bit),
 * and 18:0x0f1a() finishes. */
DECOMP(18, 0x59ba, plan_planet_production, FAR_CDECL)
void plan_planet_production(uint16_t unused_arg, uint16_t turn_arg, uint16_t third, uint16_t available, uint16_t spent)
{
  FRAME_ENTER_REGS(14, 2);
  (void)unused_arg;
  (void)CALL(set_all_warps_for_minefields);
  (void)CALL(queue_first_starbases, turn_arg, third);
  if ((int16_t)g_object_ptr_count > 0) {
    uint16_t at = 0;
    int16_t visited = 0;
    do {
      uint32_t planet_ptr = *FAR_REC(uint32_ua, (uint16_t)(g_object_ptr_list >> 16), (uint16_t)((uint16_t)g_object_ptr_list + at));
      if (planet_ptr == 0) break;
      uint16_t row = (uint16_t)(g_current_player * sizeof(struct Player));
      uint8_t kind = (uint8_t)(NEAR_AT(uint8_t, (uint16_t)(row + DS_PLAYERS + TERRAFORM_PLAYER_KIND_AT)) & TERRAFORM_PLAYER_KIND_MASK);
      const struct Planet *planet = FAR_REC(struct Planet, FP_SEG(planet_ptr), FP_OFF(planet_ptr));
      int32_t colonists = (int32_t)planet->surface_cargo[3];
      uint16_t info_at = (uint16_t)(g_planet_info_array + (uint16_t)(planet->id << 4) + PLAN_INFO_BUSY_AT);
      bool skip;
      if (kind == PLAN_KIND_NONE) skip = colonists < PLAN_COLONISTS_MIN_KIND_NONE;
      else skip = colonists < PLAN_COLONISTS_MIN && *FAR_REC(uint8_t, g_planet_info_array_segment, info_at) == 0;
      if (!skip) {
        (void)CALL(planet_budget, FP_OFF(planet_ptr), FP_SEG(planet_ptr), available);
        (void)CALL(queue_cost, FP_OFF(planet_ptr), FP_SEG(planet_ptr), spent);
        bool go = true;
        if (kind != PLAN_KIND_SPENDS) {
          uint16_t resource;
          for (resource = 0; resource < STOCK_RESOURCES; resource++)
            if (NEAR_AT(int32_ua, (uint16_t)(spent + 4 * resource)) > NEAR_AT(int32_ua, (uint16_t)(available + 4 * resource))) break;
          go = resource >= PLAN_AFFORDABLE_MIN;
        }
        if (go) {
          uint16_t queued = 0;
          const uint16_t at_planet[] = {FP_OFF(planet_ptr), FP_SEG(planet_ptr), available, spent};
          (void)CALL(select_object, PLAN_SELECT_PLANET, planet->id);
          (void)rt_call_far((uint32_t)FN_production_open_queue, FAR_CDECL, &turn_arg, 1);
          uint16_t info_busy = *FAR_REC(uint8_t, g_planet_info_array_segment, (uint16_t)(g_planet_info_array + (uint16_t)(planet->id << 4) + PLAN_INFO_BUSY_AT));
          if (kind == PLAN_KIND_NONE || info_busy == 0) {
            if (CALL16(queue_starbase_upgrade, FP_OFF(planet_ptr), FP_SEG(planet_ptr), third) != 0 ||
                CALL16(queue_mineral_packet, FP_OFF(planet_ptr), FP_SEG(planet_ptr), available) != 0 ||
                (uint16_t)rt_call_far((uint32_t)FN_queue_stock_item_if_affordable_maybe, FAR_CDECL, at_planet, 4) != 0 ||
                (uint16_t)rt_call_far((uint32_t)FN_queue_auto_item_for_crowded_planet_maybe, FAR_CDECL, at_planet, 4) != 0)
              queued = 1;
          } else if (kind == TERRAFORM_PLAYER_KIND_NONE) {
            if (CALL16(queue_starbase_upgrade, FP_OFF(planet_ptr), FP_SEG(planet_ptr), third) != 0) queued = 1;
          }
          if (kind != PLAN_KIND_NONE && queued == 0 && (uint16_t)rt_call_far((uint32_t)FN_queue_terraform_item_maybe, FAR_CDECL, at_planet, 4) != 0) queued = 1;
          (void)rt_call_far((uint32_t)FN_production_close_queue, FAR_CDECL, &queued, 1);
        }
      }
      at = (uint16_t)(at + 4);
      visited++;
    } while (visited < (int16_t)g_object_ptr_count);
  }
  if ((g_game_flags & PLAN_LATE_SKIP_FLAG) == 0 &&
      (uint16_t)((uint16_t)(g_universe_size_index + PLAN_SIZE_BIAS) * PLAN_TURNS_PER_SIZE) <= g_current_turn)
    (void)CALL(queue_defenses_under_bombers, turn_arg);
  (void)CALL(build_mines_first);
  FRAME_LEAVE();
}

/* ---- Part 1: 18:0x0000 to 0x2aa4 (the design builder, the queue helpers and the fleet/planet tables) ---- */

enum {
  SLOT_COUNTS_AT = 5644, SLOT_TABLE_CS_AT = 471, SLOT_KIND_MASK = 0xf, SLOT_INDEX_MASK = 0x1f0, SLOT_INDEX_SHIFT = 4,
  SLOT_TRIES_MASK = 0x1e00, SLOT_TRIES_SHIFT = 9, SLOT_RECORD_AT = -16, SLOT_RECORD_INDEX_AT = -14, SLOT_RECORD_POINTER_AT = -12,
  ITEM_REQUEST_ACCEPTED = 1
};
/* first_usable_item_for_slot_maybe: 18:0x0366 (Ghidra FUN_1088_0366), 184 bytes. ENTER 0x10,0; PUSH DI; PUSH SI.
 * FAR CDECL (slot, a near pointer to an 8-byte item request record at [BP+8]); AX = 1 when an item was found (the record
 * is then copied into *out), else 0. Name provisional. The code segment holds, from cs:0x1d7, one word for every
 * candidate of every slot kind; the byte DS:0x160c + k counts the words of slot kind k. A word names a kind
 * (1 << (w & 0xf)), the highest index of that kind ((w & 0x1f0) >> 4) and how many indexes to try, counting down
 * ((w & 0x1e00) >> 9). The first (kind, index) that 2:0x50f8 (check_item_usable) accepts for the current player
 * is the answer. The request record is on the frame at BP-0x10: kind word, index word, then the table pointer
 * 2:0x50f8 stores (four bytes the original never clears; they are copied out as they are). */
DECOMP(18, 0x0366, first_usable_item_for_slot_maybe, FAR_CDECL)
uint16_t first_usable_item_for_slot_maybe(int16_t slot, uint16_t out)
{
  FRAME_ENTER_REGS(16, 2);
  uint16_t before = 0;
  for (int16_t earlier = 0; earlier < slot; earlier++) before = (uint16_t)(before + NEAR_AT(uint8_t, SLOT_COUNTS_AT + earlier));
  int16_t candidates = (int16_t)NEAR_AT(uint8_t, (uint16_t)(SLOT_COUNTS_AT + (uint16_t)slot));
  uint16_t word_at = (uint16_t)(SLOT_TABLE_CS_AT + 2 * before);
  while (candidates-- > 0) {
    uint16_t word = *(uint16_ua *)LIN(MK_FP(SEG_SEL(18), word_at));
    BP_LOCAL(uint16_ua, SLOT_RECORD_AT) = (uint16_t)(1u << (word & SLOT_KIND_MASK));
    BP_LOCAL(uint16_ua, SLOT_RECORD_INDEX_AT) = (uint16_t)((word & SLOT_INDEX_MASK) >> SLOT_INDEX_SHIFT);
    for (int16_t tries = (int16_t)((word & SLOT_TRIES_MASK) >> SLOT_TRIES_SHIFT); tries-- > 0;) {
      uint16_t request = (uint16_t)(rt_bp + SLOT_RECORD_AT);
      if ((uint16_t)rt_call_far((uint32_t)FN_check_item_usable, FAR_CDECL, &request, 1) == ITEM_REQUEST_ACCEPTED) {
        NEAR_AT(uint32_ua, out) = BP_LOCAL(uint32_ua, SLOT_RECORD_AT);
        NEAR_AT(uint32_ua, out + 4) = BP_LOCAL(uint32_ua, SLOT_RECORD_POINTER_AT);
        FRAME_LEAVE();
        return 1;
      }
      BP_LOCAL(uint8_t, SLOT_RECORD_INDEX_AT) = (uint8_t)(BP_LOCAL(uint8_t, SLOT_RECORD_INDEX_AT) - 1);
    }
    word_at = (uint16_t)(word_at + 2);
  }
  FRAME_LEAVE();
  return 0;
}

/* True when the two zero-terminated texts are equal (the original compares the second text's length plus its terminator). */
static bool same_text(const uint8_t *a, const uint8_t *b)
{
  while (*a == *b) {
    if (*a == 0) return true;
    a++;
    b++;
  }
  return false;
}

enum {
  DESIGN_NAME_KIND_MASK = 0x7c, DESIGN_NAME_KIND_STARBASE = 0x40, DESIGN_NAME_SLOTS = 4, DESIGN_NAME_TRIES = 20, DESIGN_NAME_USED_AT = -14,
  DESIGN_NAME_COUNTER_AT = -6, DESIGN_NAME_FALLBACK_DRAW = 100, DS_FMT_DESIGN_NAME = 0x1639
};
/* name_new_design_maybe: 18:0x041e (Ghidra FUN_1088_041e), 529 bytes. ENTER 0x12,0; PUSH DI; PUSH SI.
 * FAR CDECL (design, a near pointer to a ShipDesign record; name_base [BP+8]; name_range [BP+0xA]; index_start [BP+0xC]); no
 * result. Name provisional. Gives a new design a name index and a name no other design of the player has. The designs it
 * compares with are the 16 of the default ship design array (DS:0x417a) when the design's kind bits (flags & 0x7c) are
 * below 0x40, else the 10 starbase designs of the current player (the far pointer DS:0x10c + 4 * DS:0x14c). Of the
 * designs that are not free (flag 2 clear) and have the same hull word, the offsets word +0x32 - index_start mark the four
 * slots used[] on the frame at BP-0xe (the original does not check the range; neither does this); the design's own +0x32 becomes
 * index_start + the first unused slot (a random slot when all four are used, 8:0x8730(4)). Then up to 20 times a name is made
 * with 8:0x8dc0(8:0x8730(name_range) + name_base, design + 8) until no compared design has the same name. After 20 failures
 * the name is _wsprintf(design + 8, DS:0x1639, the string 8:0x8df4(random + name_base) as a far pointer, then a random
 * number below 100): the number is drawn first and the original leaves it on the stack, where the format reads it. The starbase designs
 * only count as taking a name when they also have the design's hull word; the ship designs count whatever their hull. */
DECOMP(18, 0x041e, name_new_design_maybe, FAR_CDECL)
void name_new_design_maybe(uint16_t design, uint16_t name_base, uint16_t name_range, uint16_t index_start)
{
  FRAME_ENTER_REGS(18, 2);
  struct ShipDesign *mine = (struct ShipDesign *)LINN(design);
  BP_LOCAL(uint32_ua, DESIGN_NAME_USED_AT) = 0;
  BP_LOCAL(uint32_ua, DESIGN_NAME_USED_AT + 4) = 0;
  uint32_t starbase_designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(g_current_player << 2) + DS_SB_DESIGNS));
  bool starbase = (uint8_t)(mine->flags & DESIGN_NAME_KIND_MASK) >= DESIGN_NAME_KIND_STARBASE;
  uint16_t count = starbase ? STARBASE_DESIGNS_PER_PLAYER : SHIP_DESIGNS_PER_PLAYER;
  for (uint16_t k = 0; k < count; k++) {
    const struct ShipDesign *other = starbase ? FAR_REC(struct ShipDesign, FP_SEG(starbase_designs), (uint16_t)(FP_OFF(starbase_designs) + k * sizeof(struct ShipDesign)))
                                              : (const struct ShipDesign *)LINN((uint16_t)(DS_DEFAULT_SHIP_DESIGNS + k * sizeof(struct ShipDesign)));
    if ((other->flags & DESIGN_FLAG_FREE) == 0 && other->hull == mine->hull)
      BP_LOCAL(uint16_ua, (int16_t)(DESIGN_NAME_USED_AT + (uint16_t)(2 * (uint16_t)(other->picture - index_start)))) = 1;
  }
  uint16_t slot = 0;
  while (slot < DESIGN_NAME_SLOTS && BP_LOCAL(uint16_ua, DESIGN_NAME_USED_AT + 2 * slot) != 0) slot++;
  if (slot == DESIGN_NAME_SLOTS) slot = CALL16(random_below, DESIGN_NAME_SLOTS);
  mine->picture = (uint16_t)(index_start + slot);
  BP_LOCAL(int16_ua, DESIGN_NAME_COUNTER_AT) = 0;
  for (;;) {
    uint16_t pick = CALL16(random_below, name_range);
    (void)CALL(load_string_near, (uint16_t)(pick + name_base), (uint16_t)(design + offsetof(struct ShipDesign, name)));
    bool taken = false;
    for (uint16_t k = 0; k < count && !taken; k++) {
      const struct ShipDesign *other = starbase ? FAR_REC(struct ShipDesign, FP_SEG(starbase_designs), (uint16_t)(FP_OFF(starbase_designs) + k * sizeof(struct ShipDesign)))
                                                : (const struct ShipDesign *)LINN((uint16_t)(DS_DEFAULT_SHIP_DESIGNS + k * sizeof(struct ShipDesign)));
      taken = (other->flags & DESIGN_FLAG_FREE) == 0 && (!starbase || other->hull == mine->hull) &&
              same_text(mine->name, other->name);
    }
    if (!taken) break;
    if (++BP_LOCAL(int16_ua, DESIGN_NAME_COUNTER_AT) >= DESIGN_NAME_TRIES) {
      uint16_t sp0 = rt_sp;
      uint16_t number = CALL16(random_below, DESIGN_NAME_FALLBACK_DRAW);
      uint16_t draw = CALL16(random_below, name_range);
      uint16_t text = CALL16(string_by_number, (uint16_t)(draw + name_base));
      *(uint16_ua *)LIN(MK_FP(rt_ss, (uint16_t)(sp0 - 6))) = text;
      *(uint16_ua *)LIN(MK_FP(rt_ss, (uint16_t)(sp0 - 4))) = MEM_SEL_DGROUP;
      *(uint16_ua *)LIN(MK_FP(rt_ss, (uint16_t)(sp0 - 2))) = number;
      (void)_wsprintf(MK_FP(MEM_SEL_DGROUP, (uint16_t)(design + offsetof(struct ShipDesign, name))), MK_FP(MEM_SEL_DGROUP, DS_FMT_DESIGN_NAME),
                      MK_FP(rt_ss, (uint16_t)(sp0 - 6)));
      break;
    }
  }
  FRAME_LEAVE();
}

enum {
  COMMIT_FRAME_BYTES = 0x98, COMMIT_COPY_AT = -148, COMMIT_SHIP_SLOTS = 0x10, COMMIT_KIND_SHIFT = 2, PLAYER_ROW_SHIP_DESIGNS_AT = 1,
  PLAYER_ROW_STARBASE_DESIGNS_AT = 4, DESIGN_COUNT_NIBBLE_SHIFT = 12, DESIGN_COUNT_LOW_MASK = 0x0fff
};
/* commit_design_to_slot_maybe: 18:0x0630 (Ghidra FUN_1088_0630), 287 bytes. ENTER 0x98,0; PUSH DI; PUSH SI.
 * FAR CDECL (design, a near pointer to a ShipDesign record; slot [BP+8]: 0 to 15 a ship design slot of the current player,
 * 16 and more the starbase design slot - 16); AX = 1. Name provisional. Stores a design in a slot of the current player:
 * the record is copied to the frame (BP-0x94), its kind bits (flags & 0x7c) become slot << 2, its turn stamp (+0x7d) the
 * current turn DS:0x82 and its dwords +0x7f and +0x83 are cleared; 7:0x2dbe (recompute_design_stats) works the copy out.
 * The slot is DS:0xbe[player] + slot * 0x8d (ship designs) or DS:0x10c[player] + (slot - 16) * 0x8d (starbase designs). When the
 * free flag (2) of the old and the new design differs, the count of designs of the player changes by +1 (the new one is used) or
 * -1 (the new one is free): the byte +1 of the player row for a ship design, the top nibble of the word +4 for a starbase design.
 * When both have the same free flag and the old slot is in use, it is marked free and 9:0x57f6 is told (the old design goes
 * away). Then the copy replaces the slot and 9:0x57f6 is called with the copy. */
DECOMP(18, 0x0630, commit_design_to_slot_maybe, FAR_CDECL)
uint16_t commit_design_to_slot_maybe(uint16_t design, int16_t slot)
{
  FRAME_ENTER_REGS(COMMIT_FRAME_BYTES, 2);
  struct ShipDesign *copy = &BP_LOCAL(struct ShipDesign, COMMIT_COPY_AT);
  memcpy(copy, LINN(design), sizeof *copy);
  copy->flags = (uint8_t)(copy->flags ^ (((uint8_t)(slot << COMMIT_KIND_SHIFT) ^ copy->flags) & DESIGN_NAME_KIND_MASK));
  copy->turn_designed = g_current_turn;
  copy->total_remaining = 0;
  copy->total_built = 0;
  uint32_t table;
  int16_t index;
  if (slot < COMMIT_SHIP_SLOTS) {
    table = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(g_current_player << 2) + DS_SHIP_DESIGNS));
    index = slot;
  } else {
    table = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(g_current_player << 2) + DS_SB_DESIGNS));
    index = (int16_t)(slot - COMMIT_SHIP_SLOTS);
  }
  (void)CALL(recompute_design_stats, (uint16_t)(rt_bp + COMMIT_COPY_AT), rt_ss);
  uint16_t slot_off = (uint16_t)((uint16_t)(index * sizeof(struct ShipDesign)) + FP_OFF(table));
  struct ShipDesign *old = FAR_REC(struct ShipDesign, FP_SEG(table), slot_off);
  if (((old->flags ^ copy->flags) & DESIGN_FLAG_FREE) != 0) {
    int16_t step = (copy->flags & DESIGN_FLAG_FREE) == 0 ? 1 : -1;
    uint16_t row = (uint16_t)(g_current_player * sizeof(struct Player));
    if (slot < COMMIT_SHIP_SLOTS) {
      NEAR_AT(uint8_t, (uint16_t)(row + DS_PLAYERS + PLAYER_ROW_SHIP_DESIGNS_AT)) =
          (uint8_t)(NEAR_AT(uint8_t, (uint16_t)(row + DS_PLAYERS + PLAYER_ROW_SHIP_DESIGNS_AT)) + step);
    } else {
      uint16_t counts = NEAR_AT(uint16_ua, (uint16_t)(row + DS_PLAYERS + PLAYER_ROW_STARBASE_DESIGNS_AT));
      uint16_t moved = (uint16_t)(counts + (uint16_t)((uint16_t)step << DESIGN_COUNT_NIBBLE_SHIFT));
      NEAR_AT(uint16_ua, (uint16_t)(row + DS_PLAYERS + PLAYER_ROW_STARBASE_DESIGNS_AT)) = (uint16_t)((moved & ~DESIGN_COUNT_LOW_MASK) | (counts & DESIGN_COUNT_LOW_MASK));
    }
  } else if ((old->flags & DESIGN_FLAG_FREE) == 0) {
    old->flags = (uint8_t)(old->flags | DESIGN_FLAG_FREE);
    (void)CALL(log_design_change, slot_off, FP_SEG(table));
  }
  memcpy(FAR_REC(struct ShipDesign, FP_SEG(table), slot_off), copy, sizeof *copy);
  (void)CALL(log_design_change, (uint16_t)(rt_bp + COMMIT_COPY_AT), rt_ss);
  FRAME_LEAVE();
  return 1;
}

/* ---- the first part of the segment: designs, cargo, orders of a fleet, production of mines, research ---- */

/* The distance between two coordinates of a map axis, without its sign. */
static inline int16_t axis_distance(uint16_t a, uint16_t b) { return abs16(diff16(a, b)); }
/* The square of a 16-bit value as a 32-bit product. */
static inline int32_t square32(int32_t v) { return mul32(v, v); }

enum { CATEGORY_SHIP_HULL = 0x4000, CATEGORY_STARBASE_HULL = 0x0400, HULL_COPY_BYTES = 0x7b, DS_PREVIEW_DESIGN = 0x26b6 };
enum {
  /* sets of hulls, one bit per hull number: freighters 0-3, scout and frigate 4-5, destroyer 6, warships 7-10, privateers 11-13,
   * colony ships 14-15, bombers 16-19, miners 20-24 */
  HULLS_FREIGHTER = 0xf, HULLS_SCOUT = 0x70, HULLS_DESTROYER = 0x40, HULLS_WARSHIP = 0x780, HULLS_PRIVATEER = 0x3800, HULLS_COLONY = 0xc000,
  HULLS_BOMBER = 0xf0000, HULLS_MINER = 0x1f00000,
  /* the first name of the list for each set (string numbers) */
  NAMES_SCOUT = 0x3c3, NAMES_WARSHIP = 0x3cd, NAMES_BOMBER = 0x3dd, NAMES_MINER = 0x3e9, NAMES_COLONY = 0x3f1, NAMES_FREIGHTER = 0x3f9,
  NAMES_PRIVATEER = 0x401, NAMES_OTHER = 0x409, NAMES_DESTROYER = 0x411
};
static void design_name_list(uint8_t hull, uint16_t *first_name, uint16_t *name_count)
{
  static const struct { uint32_t hulls; uint16_t first, count; } lists[] = {
      {HULLS_WARSHIP, NAMES_WARSHIP, 16}, {HULLS_DESTROYER, NAMES_DESTROYER, 16}, {HULLS_SCOUT, NAMES_SCOUT, 10}, {HULLS_BOMBER, NAMES_BOMBER, 12},
      {HULLS_FREIGHTER, NAMES_FREIGHTER, 8}, {HULLS_MINER, NAMES_MINER, 8}, {HULLS_PRIVATEER, NAMES_PRIVATEER, 8}, {HULLS_COLONY, NAMES_COLONY, 8},
  };
  uint32_t bit = (uint32_t)1 << (hull & 31); /* SHL takes the count modulo 32 */
  *first_name = NAMES_OTHER;
  *name_count = 8;
  for (uint16_t i = 0; i < sizeof lists / sizeof lists[0]; i++) {
    if ((bit & lists[i].hulls) == 0) continue;
    *first_name = lists[i].first;
    *name_count = lists[i].count;
    return;
  }
}
/* create_design_in_slot: build a design from a hull and a list of parts and put it in a design slot of the current player.
 * Tag: 18:0x0000 FUN_1088_0000, FAR CDECL (slot, hull, parts: far pointer to one slot-kind byte per hull slot); AX = 1 when it was made.
 * A negative slot only previews: the hull is a starbase hull and the design is left in DS:0x26b6. The hull record gives the
 * base values and how many of each part fit; first_usable_item_for_slot_maybe picks the best part the player can build for each slot
 * kind, and when one slot stays empty there is no design. The name comes from the word list for that class of hull. */
DECOMP(18, 0x0000, create_design_in_slot, FAR_CDECL)
uint16_t create_design_in_slot(int16_t slot, uint16_t hull, uint32_t parts)
{
  enum { FRAME = 162, DESIGN_AT = -162, ITEM_AT = -20, ITEM_WORD_AT = -18, HULL_RECORD_AT = -16 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct ShipDesign *design = &BP_LOCAL(struct ShipDesign, DESIGN_AT);
  memset(design, 0, sizeof *design);
  uint16_t item = (uint16_t)(rt_bp + ITEM_AT);
  if (CALL16(set_item_and_check, item, slot < 0 ? CATEGORY_STARBASE_HULL : CATEGORY_SHIP_HULL, hull) != 1) {
    FRAME_LEAVE();
    return 0;
  }
  uint32_t hull_record = BP_LOCAL(uint32_ua, HULL_RECORD_AT);
  const struct ShipDesign *base = FAR_AT(struct ShipDesign, hull_record);
  memcpy(design, base, HULL_COPY_BYTES);
  uint8_t used = 0;
  while (used < base->slot_count) {
    uint8_t slot_kind = *FAR_REC(uint8_t, FP_SEG(parts), FP_OFF(parts) + used);
    if (CALL16(first_usable_item_for_slot_maybe, slot_kind, item) == 0) {
      FRAME_LEAVE();
      return 0;
    }
    struct DesignSlot *part = &BP_LOCAL(struct DesignSlot, ITEM_AT);
    part->count = base->slots[used].count;
    design->slots[used] = *part;
    used++;
  }
  design->slot_count = used;
  design->flags &= (uint8_t)~DESIGN_FLAG_FREE;
  if (slot < 0) {
    memcpy(LINN((uint16_t)DS_PREVIEW_DESIGN), design, sizeof *design);
    FRAME_LEAVE();
    return 1;
  }
  uint16_t first_name, name_count;
  design_name_list((uint8_t)hull, &first_name, &name_count);
  design->flags = (uint8_t)((design->flags & ~DESIGN_NAME_KIND_MASK) | ((uint8_t)(slot << COMMIT_KIND_SHIFT) & DESIGN_NAME_KIND_MASK));
  uint16_t design_at = (uint16_t)(rt_bp + DESIGN_AT);
  CALL(name_new_design_maybe, design_at, first_name, name_count, base->picture);
  uint16_t made = CALL16(commit_design_to_slot_maybe, design_at, (uint16_t)slot);
  FRAME_LEAVE();
  return made;
}

/* move_cargo: move up to `amount` of one kind of cargo from one object to another; a negative amount moves it the other way.
 * Tag: 18:0x0750 FUN_1088_0750, FAR CDECL (from kind, from id, to kind, to id, cargo, amount); AX = what was moved.
 * Objects are OBJECT_* kinds. change_cargo with a delta of 0 answers how much there is; the receiver may take less than offered. */
DECOMP(18, 0x0750, move_cargo, FAR_CDECL)
int16_t move_cargo(uint16_t from_kind, uint16_t from_id, uint16_t to_kind, uint16_t to_id, uint16_t cargo, int16_t amount)
{
  FRAME_ENTER_REGS(4, 2);
  if (amount < 0) {
    uint16_t kind = from_kind, id = from_id;
    from_kind = to_kind;
    from_id = to_id;
    to_kind = kind;
    to_id = id;
    amount = (int16_t)-(uint16_t)amount;
  }
  int16_t moved = 0;
  if (amount != 0) {
    int32_t there = (int32_t)CALL(change_cargo, from_kind, from_id, cargo, ARG32(0), 0);
    if (there < amount) amount = (int16_t)there;
    if (amount != 0) {
      moved = CALLS(change_cargo, to_kind, to_id, cargo, ARG32((int32_t)amount), 0);
      if (moved != 0) CALL(change_cargo, from_kind, from_id, cargo, ARG32((int32_t)(int16_t)-(uint16_t)moved), 0);
    }
  }
  FRAME_LEAVE();
  return moved;
}

/* land_colonists: move up to `amount` colonists from a fleet to a planet.
 * Tag: 18:0x07ee FUN_1088_07ee, FAR CDECL (fleet id, planet id, amount); AX = how many were moved. */
DECOMP(18, 0x07ee, land_colonists, FAR_CDECL)
int16_t land_colonists(uint16_t fleet_id, uint16_t planet_id, int16_t amount)
{
  FRAME_ENTER_REGS(4, 2);
  if (amount != 0) {
    int32_t aboard = (int32_t)CALL(change_cargo, OBJECT_FLEET, fleet_id, CARGO_COLONISTS, ARG32(0), 0);
    if (aboard < amount) amount = (int16_t)aboard;
    if (amount != 0) {
      CALL(change_cargo, OBJECT_FLEET, fleet_id, CARGO_COLONISTS, ARG32((int32_t)(int16_t)-(uint16_t)amount), 0);
      CALL(change_cargo, OBJECT_PLANET, planet_id, CARGO_COLONISTS, ARG32((int32_t)amount), 0);
    }
  }
  FRAME_LEAVE();
  return amount;
}

enum { DS_SELECTED_FLEET = 0x4b8c, WAYPOINT_COPY_BYTES = 0x12 };
static uint16_t store_selected_fleet(void) { return CALL16(fleet_record_io, 0xffff, DS_SELECTED_FLEET); }
/* set_fleet_destination: give a fleet one new waypoint after its first (or its last) one and drop the rest.
 * Tag: 18:0x2664 FUN_1088_2664, FAR CDECL (fleet: far pointer, waypoint: near pointer, after_last); AX = what fleet_record_io answers.
 * The fleet becomes the selected one, so its record and its waypoint list are the buffers DS:0x4b8c and DS:0x4bf0; the list
 * grows when it is full. A waypoint at the same place as the one before it replaces that one. */
DECOMP(18, 0x2664, set_fleet_destination, FAR_CDECL)
uint16_t set_fleet_destination(uint32_t fleet, uint16_t waypoint, int16_t after_last)
{
  FRAME_ENTER_REGS(6, 2);
  CALL(select_object, OBJECT_FLEET, FAR_AT(struct Fleet, fleet)->id);
  uint32_t list = MK_FP(g_waypoint_table_segment_maybe, g_waypoint_table);
  uint16_t capacity = FAR_REC(uint8_t, FP_SEG(list), FP_OFF(list))[2];
  if (capacity == g_waypoint_count_maybe) {
    list = CALL(typed_array_resize, ARG32(list), (uint16_t)(capacity + 1));
    g_waypoint_table = FP_OFF(list);
    g_waypoint_table_segment_maybe = FP_SEG(list);
  }
  int16_t before = after_last == 0 ? 0 : (int16_t)(g_waypoint_count_maybe - 1);
  const struct Waypoint *wanted = (const struct Waypoint *)LINN(waypoint);
  const struct Waypoint *last = FLEET_WAYPOINT(list, before);
  if (last->x != wanted->x || last->y != wanted->y) {
    before++;
  } else if ((int16_t)g_waypoint_count_maybe > 1) {
    g_waypoint_count_maybe = 1;
    (void)store_selected_fleet();
  }
  list = MK_FP(g_waypoint_table_segment_maybe, g_waypoint_table);
  memcpy(FLEET_WAYPOINT(list, before), LINN(waypoint), WAYPOINT_COPY_BYTES);
  g_waypoint_count_maybe = (uint16_t)(before + 1);
  FAR_AT(struct WaypointListHdr, list)->count = (uint8_t)g_waypoint_count_maybe;
  uint16_t stored = store_selected_fleet();
  FRAME_LEAVE();
  return stored;
}

/* ---- where a fleet goes: colonizers, wormholes, minefields, attacks, freight ---- */

/* The far pointers of the segment's tables, which the game keeps as separate offset and segment words. */
static uint32_t map_object_at(uint16_t n) { return MK_FP(g_map_objects_segment_maybe, (uint16_t)(g_map_objects + (uint16_t)(n * sizeof(struct MapObject)))); }
static uint32_t known_planet_at(uint16_t n) { return MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + (uint16_t)(n * sizeof(struct Planet)))); }
static uint16_t ai_kind(uint16_t player) { return player_row(player)->status_flags & PLAYER_AI_KIND_MASK; }
/* These two kinds of computer player colonize without looking at how good a planet is, and count unknown planets as free. */
static bool ai_colonizes_anything(uint16_t player) { return ai_kind(player) == PLAYER_AI_KIND_0 || ai_kind(player) == PLAYER_AI_KIND_5; }
static const struct Waypoint *next_waypoint(const struct Fleet *fleet) { return FLEET_WAYPOINT(fleet->waypoints, 1); }
/* Is the fleet under way to a target of this kind (WAYPOINT_TARGET_*)? */
static bool heads_for(const struct Fleet *fleet, uint16_t target_kind)
{
  return (int16_t)fleet->waypoint_count > 1 && (next_waypoint(fleet)->flags & WAYPOINT_TARGET_MASK) == target_kind;
}
/* The square of the distance between two places (x low word, y high word); the differences are 16-bit. */
static int32_t distance_squared_32(uint32_t a, uint32_t b)
{
  return add32(square32(diff16((uint16_t)a, (uint16_t)b)), square32(diff16((uint16_t)(a >> 16), (uint16_t)(b >> 16))));
}
/* The turns a trip takes at warp 5 (25 light years a turn), rounded up. */
enum { WARP_5_DISTANCE = 25, FLEET_ORDER_WARP = 4 << WAYPOINT_WARP_SHIFT };
static int32_t turns_at_warp_5(uint32_t from, uint32_t to)
{
  Fp80 distance = crt_sqrt_34_0d68(fp80_from_i32(distance_squared_32(from, to)));
  return idiv32(add32(fp80_to_i32_ftol(distance), WARP_5_DISTANCE - 1), WARP_5_DISTANCE);
}
static int32_t at_least_one(int32_t v) { return v < 1 ? 1 : v; }

/* Fill in the warp of a new waypoint, give it to the fleet and mark the fleet as having orders; 1 when it was stored. */
static uint16_t send_along(uint32_t fleet, struct Waypoint *waypoint, uint16_t waypoint_at)
{
  waypoint->flags |= (uint16_t)(CALL16(fleet_best_warp, ARG32(fleet), 1) << WAYPOINT_WARP_SHIFT) & WAYPOINT_WARP_MASK;
  if (CALL16(set_fleet_destination, ARG32(fleet), waypoint_at, 0) == 0) return 0;
  FAR_AT(struct Fleet, fleet)->flags |= FLEET_FLAG_ORDERED;
  return 1;
}

/* send_colonizer: send a fleet to a planet to colonize it, at its best warp.
 * Tag: 18:0x0864 FUN_1088_0864, FAR CDECL (fleet: far pointer, planet id); AX = 1 when the order was stored, else 0. */
DECOMP(18, 0x0864, send_colonizer, FAR_CDECL)
uint16_t send_colonizer(uint32_t fleet, uint16_t planet_id)
{
  enum { FRAME = 18, WAYPOINT_AT = -18 };
  FRAME_ENTER_REGS(FRAME, 2);
  CALL(select_object, OBJECT_FLEET, FAR_AT(struct Fleet, fleet)->id);
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, WAYPOINT_AT);
  memset(waypoint, 0, sizeof *waypoint);
  uint32_t place = planet_position(planet_id);
  waypoint->x = (uint16_t)place;
  waypoint->y = (uint16_t)(place >> 16);
  waypoint->target_id = planet_id;
  waypoint->flags = WAYPOINT_TARGET_PLANET | WAYPOINT_TASK_COLONIZE | WAYPOINT_FLAG_1000;
  uint16_t sent = send_along(fleet, waypoint, (uint16_t)(rt_bp + WAYPOINT_AT));
  FRAME_LEAVE();
  return sent;
}

/* send_fleet_to_map_object: send a fleet to a map object (a wormhole), at its best warp and without a task.
 * Tag: 18:0x08fe FUN_1088_08fe, FAR CDECL (fleet: far pointer, object: far pointer); AX = 1 when the order was stored, else 0. */
DECOMP(18, 0x08fe, send_fleet_to_map_object, FAR_CDECL)
uint16_t send_fleet_to_map_object(uint32_t fleet, uint32_t object)
{
  enum { FRAME = 18, WAYPOINT_AT = -18 };
  FRAME_ENTER_REGS(FRAME, 2);
  CALL(select_object, OBJECT_FLEET, FAR_AT(struct Fleet, fleet)->id);
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, WAYPOINT_AT);
  memset(waypoint, 0, sizeof *waypoint);
  const struct MapObject *target = FAR_AT(struct MapObject, object);
  waypoint->x = target->x;
  waypoint->y = target->y;
  waypoint->target_id = target->id_kind;
  waypoint->flags = WAYPOINT_TARGET_MAP_OBJECT;
  uint16_t sent = send_along(fleet, waypoint, (uint16_t)(rt_bp + WAYPOINT_AT));
  FRAME_LEAVE();
  return sent;
}

enum { WORMHOLE_RANGE_SQUARED = 216 * 216, NO_DISTANCE_YET = 1000000 };
/* wormhole_worth_trying: pick a wormhole near a place, or none.
 * Tag: 18:0x0c48 FUN_1088_0c48, FAR CDECL (place: near pointer to x and y, distance squared to the best planet); DX:AX = far pointer to the
 * map object or 0. Wormholes farther than twice the distance to that planet, or than 216 light years, do not count.
 * One the player has gone through before is worth 10 to 70 percent by its stability (33:0x0742: 0 = rock solid), an untried one 90
 * when it is nearer than the planet, else 50; the best one is then taken with that probability.
 * The square of the distance is cut to 16 bits, as in the original, so some far wormholes look near. */
DECOMP(18, 0x0c48, wormhole_worth_trying, FAR_CDECL)
uint32_t wormhole_worth_trying(uint16_t place, int32_t planet_distance)
{
  FRAME_ENTER_REGS(26, 2);
  uint16_t player_bit = (uint16_t)(1u << (g_current_player & 31));
  int32_t best_distance = NO_DISTANCE_YET;
  int16_t best_chance = 0;
  uint32_t best = 0;
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    uint32_t at = map_object_at(n);
    const struct MapObject *object = FAR_AT(struct MapObject, at);
    if (map_object_kind(object->owner_kind_bits) != MAPOBJ_KIND_WORMHOLE) continue;
    uint32_t from = NEAR_AT(uint32_ua, place);
    int32_t distance = (int16_t)distance_squared_32(from, object->xy);
    if (distance > mul32(planet_distance, 4) || distance > WORMHOLE_RANGE_SQUARED) continue;
    int16_t chance;
    if ((object->traversed_mask & player_bit) != 0) chance = (int16_t)((7 - CALL16(wormhole_instability, ARG32(at))) * 10);
    else chance = distance <= planet_distance ? 90 : 50;
    if (chance < best_chance || (chance == best_chance && distance >= best_distance)) continue;
    best_chance = chance;
    best = at;
    best_distance = distance;
  }
  if (best != 0 && CALLS(random_below, 100) >= best_chance) best = 0;
  FRAME_LEAVE();
  return best;
}

/* The nearest planet whose colonize_state is `state` (0xffff = none); *distance gets the square of its distance. */
static uint16_t nearest_planet_in_state(uint32_t from, uint8_t state, int32_t *distance)
{
  uint16_t nearest = 0xffff;
  *distance = 99999999;
  for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) {
    if (planet_info((uint16_t)id)->colonize_state != state) continue;
    uint32_t place = planet_position((uint16_t)id);
    int32_t dx = axis_distance((uint16_t)from, (uint16_t)place), dy = axis_distance((uint16_t)(from >> 16), (uint16_t)(place >> 16));
    if (dx >= *distance || dy >= *distance || square32(dx) >= *distance) continue;
    int32_t squared = add32(square32(dx), square32(dy));
    if (squared >= *distance) continue;
    *distance = squared;
    nearest = (uint16_t)id;
  }
  return nearest;
}
/* Fill PlanetInfo.colonize_state of all planets: what a colonizer has to know about each. */
static void note_colonize_states(uint32_t fleet, uint8_t unknown_state)
{
  for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) planet_info((uint16_t)id)->colonize_state = unknown_state;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    const struct Planet *planet = FAR_AT(struct Planet, at);
    uint8_t state = PLANET_COLONIZE_FREE;
    if (planet->owner != OWNER_NONE) state = planet->owner == g_current_player ? PLANET_COLONIZE_OWN : PLANET_COLONIZE_FOREIGN;
    else if (!ai_colonizes_anything(g_current_player) && CALLS(planet_value_for_player, ARG32(at), g_current_player) < 0) state = PLANET_COLONIZE_HOSTILE;
    planet_info(planet->id)->colonize_state = state;
  }
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *other = FAR_AT(struct Fleet, at);
    if (other->owner != g_current_player || at == fleet || !heads_for(other, WAYPOINT_TARGET_PLANET)) continue;
    const struct Waypoint *next = next_waypoint(other);
    if (!ai_colonizes_anything(g_current_player) || (next->flags & WAYPOINT_TASK_MASK) == WAYPOINT_TASK_COLONIZE)
      planet_info(next->target_id)->colonize_state = PLANET_COLONIZE_BOUND;
  }
}

/* nearest_planet_to_colonize: the nearest planet that a colonizer can take, or a wormhole to go through instead.
 * Tag: 18:0x098a FUN_1088_098a, FAR CDECL (fleet: far pointer, wormhole: near pointer to a far pointer, or 0); AX = the planet id, 0xffff = none.
 * The states of the planets are noted once a turn (DS:0x255c is the "noted" flag), by the careless kinds of computer player each time.
 * In the first 120 turns a fleet that is still at an own planet may get a wormhole; then the answer is 0xffff. */
DECOMP(18, 0x098a, nearest_planet_to_colonize, FAR_CDECL)
uint16_t nearest_planet_to_colonize(uint32_t fleet, uint16_t wormhole)
{
  enum { FRAME = 28, PLACE_AT = -26, WORMHOLE_TURNS = 120 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (ai_colonizes_anything(g_current_player)) note_colonize_states(fleet, PLANET_COLONIZE_FREE);
  else if (g_colonize_states_noted == 0) note_colonize_states(fleet, PLANET_COLONIZE_UNKNOWN);
  const struct Fleet *colonizer = FAR_AT(struct Fleet, fleet);
  BP_LOCAL(uint32_ua, PLACE_AT) = colonizer->xy;
  int32_t distance;
  uint16_t nearest = nearest_planet_in_state(colonizer->xy, PLANET_COLONIZE_FREE, &distance);
  g_colonize_states_noted = 1;
  if (wormhole != 0) {
    NEAR_AT(uint32_ua, wormhole) = 0;
    if (colonizer->planet_id != PLANET_NONE && g_current_turn < WORMHOLE_TURNS) {
      uint32_t planet = CALL(planet_by_id, colonizer->planet_id);
      if (planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player)
        NEAR_AT(uint32_ua, wormhole) = CALL(wormhole_worth_trying, (uint16_t)(rt_bp + PLACE_AT), ARG32(distance));
    }
    if (NEAR_AT(uint32_ua, wormhole) != 0) nearest = PLANET_NONE;
  }
  FRAME_LEAVE();
  return nearest;
}

/* fleet_rating: how strong a fleet is: the sum of ships times ShipDesign.rating.
 * Tag: 18:0x0d7e FUN_1088_0d7e, FAR CDECL (fleet: far pointer), DX:AX = the sum; adding stops when it runs over into the sign. */
DECOMP(18, 0x0d7e, fleet_rating, FAR_CDECL)
int32_t fleet_rating(uint32_t fleet)
{
  const struct Fleet *f = FAR_AT(struct Fleet, fleet);
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + (uint16_t)(f->owner * 4)));
  int32_t total = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER && total >= 0; slot++) {
    int16_t ships = fleet_ships(f, slot);
    if (ships == 0) continue;
    const struct ShipDesign *design = FAR_REC(struct ShipDesign, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + (uint16_t)(slot * sizeof(struct ShipDesign))));
    total = add32(total, mul32(ships, (int32_t)design->rating));
  }
  return total;
}

/* nearest_unexplored_planet: the nearest planet that nobody has looked at yet, or now and then a wormhole.
 * Tag: 18:0x0dee FUN_1088_0dee, FAR CDECL (fleet: far pointer, wormhole: near pointer to a far pointer, or 0); AX = the planet id, 0xffff = none. */
DECOMP(18, 0x0dee, nearest_unexplored_planet, FAR_CDECL)
uint16_t nearest_unexplored_planet(uint32_t fleet, uint16_t wormhole)
{
  enum { FRAME = 28, PLACE_AT = -28, WORMHOLE_PERCENT = 5 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_colonize_states_noted == 0) CALL(nearest_planet_to_colonize, ARG32(fleet), 0);
  const struct Fleet *scout = FAR_AT(struct Fleet, fleet);
  BP_LOCAL(uint32_ua, PLACE_AT) = scout->xy;
  int32_t distance;
  uint16_t nearest = nearest_planet_in_state(scout->xy, PLANET_COLONIZE_UNKNOWN, &distance);
  if (wormhole != 0) {
    NEAR_AT(uint32_ua, wormhole) = 0;
    if (scout->planet_id != PLANET_NONE && CALLS(random_below, 100) < WORMHOLE_PERCENT)
      NEAR_AT(uint32_ua, wormhole) = CALL(wormhole_worth_trying, (uint16_t)(rt_bp + PLACE_AT), ARG32(distance));
    if (NEAR_AT(uint32_ua, wormhole) != 0) nearest = PLANET_NONE;
  }
  FRAME_LEAVE();
  return nearest;
}

enum { QUEUE_FRONT = 0, QUEUE_END = 1, QUEUE_ALONE = 2, QUEUE_FULL = 200, QUEUE_GROWTH = 3 };
/* queue_production: put an item in the production queue of the selected planet.
 * Tag: 18:0x2732 FUN_1088_2732, FAR CDECL (item, quantity, item class, position: QUEUE_FRONT, QUEUE_END or QUEUE_ALONE); no result.
 * Nothing happens when the queue already has more than 200 entries. When no queue is being edited (DS:0xcd2 is 0) the
 * function opens one itself, limits the quantity to what the list of possible items allows, and closes it again. */
DECOMP(18, 0x2732, queue_production, FAR_CDECL)
void queue_production(uint16_t item, uint16_t quantity, uint16_t item_class, uint16_t position)
{
  enum { FRAME = 260, CHOICES_AT = -260 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_list_data_ptr_maybe != 0 && FAR_AT(struct ProdQueueHdr, g_list_data_ptr_maybe)->count > QUEUE_FULL) {
    FRAME_LEAVE();
    return;
  }
  bool opened = g_production_list == 0;
  if (opened) {
    CALL(production_open_queue, (uint16_t)(rt_bp + CHOICES_AT));
    const uint32_ua *choices = &BP_LOCAL(uint32_ua, CHOICES_AT);
    int16_t n = 0;
    while (n < (int16_t)g_entry_list_count_maybe && (prod_entry_item(choices[n]) != item || prod_entry_class(choices[n]) != item_class)) n++;
    if (n >= (int16_t)g_entry_list_count_maybe) quantity = 0;
    else if (prod_entry_quantity(choices[n]) < quantity) quantity = prod_entry_quantity(choices[n]);
  }
  if (quantity != 0) {
    struct ProdQueueHdr *queue = FAR_AT(struct ProdQueueHdr, g_production_list);
    if (position != QUEUE_ALONE && queue->capacity == queue->count) {
      g_production_list = CALL(typed_array_resize, ARG32(g_production_list), (uint16_t)(queue->count + QUEUE_GROWTH));
      queue = FAR_AT(struct ProdQueueHdr, g_production_list);
    }
    if (position == QUEUE_ALONE) queue->count = 0;
    uint16_t at = position == QUEUE_FRONT ? 0 : queue->count;
    if (position == QUEUE_FRONT) {
      uint32_t first = g_production_list + sizeof(struct ProdQueueHdr);
      CALL(far_memmove, ARG32(first + sizeof(uint32_t)), ARG32(first), (uint16_t)(queue->count * sizeof(uint32_t)));
    }
    PROD_QUEUE_ENTRY(g_production_list, at) = prod_entry(item, quantity, item_class);
    queue->count++;
  }
  if (opened) CALL(production_close_queue, quantity != 0);
  FRAME_LEAVE();
}

/* fleet_in_minefield: is a fleet inside a minefield (a field's mine count is its radius squared)?
 * Tag: 18:0x123c FUN_1088_123c, FAR CDECL (fleet: far pointer, minefield: far pointer); AX = 1 or 0. */
DECOMP(18, 0x123c, fleet_in_minefield, FAR_CDECL)
uint16_t fleet_in_minefield(uint32_t fleet, uint32_t minefield)
{
  const struct MapObject *field = FAR_AT(struct MapObject, minefield);
  return field->mine_count > distance_squared_32(FAR_AT(struct Fleet, fleet)->xy, field->xy);
}

/* Is this map object a minefield of another player that is dangerous to cross (speed traps only stop a fleet)? */
static bool dangerous_minefield(const struct MapObject *object)
{
  return map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_MINEFIELD && map_object_owner(object->owner_kind_bits) != g_current_player &&
         object->mine_type != MINE_SPEED_TRAP;
}

enum { MINEFIELDS_NOT_LISTED = -1 };
/* set_warp_for_minefields: slow a fleet down when it is inside an enemy minefield, else give it the best warp for its trip.
 * Tag: 18:0x12ba FUN_1088_12ba, FAR CDECL (fleet: far pointer, limit: not used, count, fields: near list of far pointers); no result.
 * The list holds the dangerous minefields; count 0xffff means that there were too many, so all map objects are looked at. */
DECOMP(18, 0x12ba, set_warp_for_minefields, FAR_CDECL)
void set_warp_for_minefields(uint32_t fleet, uint16_t limit, int16_t count, uint16_t fields)
{
  (void)limit;
  FRAME_ENTER_REGS(10, 2);
  uint32_t inside = 0;
  if (count == MINEFIELDS_NOT_LISTED) {
    for (uint16_t n = 0; n < g_map_object_count && inside == 0; n++) {
      uint32_t at = map_object_at(n);
      if (dangerous_minefield(FAR_AT(struct MapObject, at)) && CALL16(fleet_in_minefield, ARG32(fleet), ARG32(at)) != 0) inside = at;
    }
  } else {
    for (int16_t n = 0; n < count && inside == 0; n++) {
      uint32_t at = NEAR_AT(uint32_ua, (uint16_t)(fields + (uint16_t)(n * 4)));
      if (CALL16(fleet_in_minefield, ARG32(fleet), ARG32(at)) != 0) inside = at;
    }
  }
  const struct Fleet *f = FAR_AT(struct Fleet, fleet);
  CALL(select_object, OBJECT_FLEET, f->id);
  uint16_t warp;
  if (inside != 0) {
    switch (FAR_AT(struct MapObject, inside)->mine_type) {
    case MINE_HEAVY: warp = 6; break;
    case MINE_SPEED_TRAP: warp = CALLS(random_below, 10) < 7 ? 5 : 6; break;
    default: warp = CALLS(random_below, 10) < 4 ? 4 : 5; break;
    }
    uint16_t row = (uint16_t)(DS_PLAYERS + (uint16_t)(g_current_player * sizeof(struct Player)));
    if (CALL16(race_attribute, row, RACE_ATTR_PRIMARY_TRAIT) == PRIMARY_TRAIT_SUPER_STEALTH) warp++;
  } else {
    warp = CALL16(waypoint_optimal_warp, ARG32(fleet), ARG32(f->waypoints + sizeof(struct WaypointListHdr) + sizeof(struct Waypoint)));
  }
  if ((next_waypoint(f)->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT != warp) {
    struct Waypoint *next = FLEET_WAYPOINT(MK_FP(g_waypoint_table_segment_maybe, g_waypoint_table), 1);
    next->flags = (uint16_t)((next->flags & ~WAYPOINT_WARP_MASK) | ((uint16_t)(warp << WAYPOINT_WARP_SHIFT) & WAYPOINT_WARP_MASK));
    (void)store_selected_fleet();
  }
  FRAME_LEAVE();
}

/* set_all_warps_for_minefields: do set_warp_for_minefields for every fleet of the player that is under way.
 * Tag: 18:0x2aa4 FUN_1088_2aa4, FAR CDECL (no arguments); no result.
 * The dangerous minefields are listed once; the list has room for 100. The limit it works out for each fleet is not used by
 * set_warp_for_minefields. */
DECOMP(18, 0x2aa4, set_all_warps_for_minefields, FAR_CDECL)
void set_all_warps_for_minefields(void)
{
  enum { FRAME = 412, FIELDS_AT = -412, FIELDS_MAX = 100, EARLY_TURNS = 5, LIMIT_EARLY = 16, LIMIT_FREIGHTER = 30, LIMIT_NONE = 0xffff };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t count = 0;
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    uint32_t at = map_object_at(n);
    if (!dangerous_minefield(FAR_AT(struct MapObject, at))) continue;
    if (count == FIELDS_MAX) {
      count = MINEFIELDS_NOT_LISTED;
      break;
    }
    BP_LOCAL(uint32_ua, (int16_t)(FIELDS_AT + count * 4)) = at;
    count++;
  }
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player || (int16_t)fleet->waypoint_count <= 1) continue;
    uint16_t limit = LIMIT_NONE;
    if (ai_kind(g_current_player) != PLAYER_AI_KIND_0 && g_current_turn < EARLY_TURNS) limit = LIMIT_EARLY;
    else if (CALL16(fleet_has_freighter, ARG32(at)) != 0) limit = LIMIT_FREIGHTER;
    CALL(set_warp_for_minefields, ARG32(at), limit, (uint16_t)count, (uint16_t)(rt_bp + FIELDS_AT));
  }
  FRAME_LEAVE();
}

/* The waypoint of an attack or a freight trip in the frame: warp 4, no task yet. */
static struct Waypoint *start_waypoint(int16_t at, uint16_t target_kind, uint16_t target_id, uint32_t place)
{
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, at);
  memset(waypoint, 0, sizeof *waypoint);
  waypoint->x = (uint16_t)place;
  waypoint->y = (uint16_t)(place >> 16);
  waypoint->target_id = target_id;
  waypoint->flags = (uint16_t)(target_kind | WAYPOINT_FLAG_1000 | FLEET_ORDER_WARP);
  return waypoint;
}
/* Is this fleet (one with a second waypoint) on its way to that target? */
static bool heads_for_target(const struct Fleet *fleet, uint16_t target_kind, uint16_t target_id)
{
  return heads_for(fleet, target_kind) && next_waypoint(fleet)->target_id == target_id;
}
/* The ships of all designs of a fleet, and of the other fleets of a chain that head for one enemy fleet. */
static int16_t ships_in_fleet(const struct Fleet *fleet)
{
  uint16_t ships = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) ships = (uint16_t)(ships + fleet->ship_count[slot]);
  return (int16_t)ships;
}
static int16_t ships_already_after(uint32_t own_fleets, uint32_t except, uint16_t enemy_id)
{
  uint16_t ships = 0;
  for (uint32_t at = own_fleets; at != 0; at = FAR_AT(struct Fleet, at)->next) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (at != except && heads_for_target(fleet, WAYPOINT_TARGET_FLEET, enemy_id)) ships = (uint16_t)(ships + (uint16_t)ships_in_fleet(fleet));
  }
  return (int16_t)ships;
}
enum { ATTACK_RANGE_SQUARED = 180 * 180, TANK = 1, NO_ORDER = 0xffff };
/* The enemy fleet to attack: the nearest one, but one that other fleets are after is passed over one time in three, and one that far more
 * than `ships` ships are after one time in fifteen. */
static uint32_t choose_enemy_fleet(uint32_t fleet, uint32_t own_fleets, uint32_t enemies, bool spare_computers, int16_t ships, int32_t *distance)
{
  const struct Fleet *attacker = FAR_AT(struct Fleet, fleet);
  uint32_t chosen = 0;
  *distance = NO_DISTANCE_YET;
  for (uint32_t at = enemies; at != 0; at = FAR_AT(struct Fleet, at)->next) {
    const struct Fleet *enemy = FAR_AT(struct Fleet, at);
    if (spare_computers && (player_row(enemy->owner)->status_flags & PLAYER_STATUS_COMPUTER) != 0) continue;
    int16_t others = ships_already_after(own_fleets, fleet, enemy->id);
    if (others > 0 && CALL16(random_below, 3) == 0) continue;
    if ((int16_t)(uint16_t)(others * 5) > ships && CALL16(random_below, 15) == 0) continue;
    int32_t squared = distance_squared_32(enemy->xy, attacker->xy);
    if (squared >= *distance) continue;
    *distance = squared;
    chosen = at;
  }
  return chosen;
}
/* Is another fleet of the chain on its way to this planet? */
static bool planet_has_visitor(uint32_t own_fleets, uint32_t except, uint16_t planet_id)
{
  for (uint32_t at = own_fleets; at != 0; at = FAR_AT(struct Fleet, at)->next)
    if (at != except && heads_for_target(FAR_AT(struct Fleet, at), WAYPOINT_TARGET_PLANET, planet_id)) return true;
  return false;
}
/* The known planet nearest to an enemy fleet that no other fleet of the chain heads for. */
static uint16_t planet_near_enemy(uint32_t fleet, uint32_t own_fleets, uint32_t enemy)
{
  uint32_t place = FAR_AT(struct Fleet, enemy)->xy;
  uint16_t goal = PLANET_NONE;
  int32_t best = NO_DISTANCE_YET;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint16_t id = FAR_AT(struct Planet, known_planet_at(n))->id;
    int32_t squared = distance_squared_32(planet_position(id), place);
    if (squared >= best || planet_has_visitor(own_fleets, fleet, id)) continue;
    best = squared;
    goal = id;
  }
  return goal;
}

/* order_attack: send a warfleet to an enemy fleet nearby, else to a planet from which it can go on.
 * Tag: 18:0x1434 FUN_1088_1434, FAR CDECL (fleet: far pointer, own fleets: first of a chain, enemy fleets: first of a chain, spare computers);
 * AX = 0xffff when no order was stored or the fleet keeps the planet it heads for, else 0.
 * An enemy nearer than 180 light years is attacked directly. Farther away the fleet first refuels when its tank is less than half
 * full, then goes to the known planet nearest to the enemy that no other fleet heads for. Without an enemy it goes to the nearest foreign
 * planet, then to the nearest planet that no fleet is bound for, and at last to a random one. With `spare_computers` fleets of
 * computer players are left alone unless there is nothing else. */
DECOMP(18, 0x1434, order_attack, FAR_CDECL)
uint16_t order_attack(uint32_t fleet, uint32_t own_fleets, uint32_t enemies, uint16_t spare_computers)
{
  enum { FRAME = 66, WAYPOINT_AT = -50 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *attacker = FAR_AT(struct Fleet, fleet);
  int32_t distance;
  uint32_t enemy = choose_enemy_fleet(fleet, own_fleets, enemies, spare_computers != 0, ships_in_fleet(attacker), &distance);
  if (distance < ATTACK_RANGE_SQUARED) {
    const struct Fleet *target = FAR_AT(struct Fleet, enemy);
    start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_FLEET, target->id, target->xy);
  } else {
    if (enemy == 0 && spare_computers != 0) {
      uint16_t answer = CALL16(order_attack, ARG32(fleet), ARG32(own_fleets), ARG32(enemies), 0);
      FRAME_LEAVE();
      return answer;
    }
    if (enemy != 0) {
      push32(2); /* the divisor waits on the stack; send_fleet_to_refuel leaves some of these bytes in its waypoint */
      int32_t tank = (int32_t)CALL(fleet_fuel_capacity, ARG32(fleet), TANK);
      drop_words(2);
      if (idiv32(tank, 2) > (int32_t)attacker->fuel && CALL16(send_fleet_to_refuel, ARG32(fleet), 0) != 0) {
        FRAME_LEAVE();
        return 0;
      }
    }
    uint16_t goal = enemy == 0 ? PLANET_NONE : planet_near_enemy(fleet, own_fleets, enemy);
    int32_t best;
    if (goal == PLANET_NONE || goal == attacker->planet_id) {
      goal = PLANET_NONE;
      best = NO_DISTANCE_YET;
      for (uint16_t n = 0; n < g_planet_count; n++) {
        const struct Planet *planet = FAR_AT(struct Planet, known_planet_at(n));
        if (planet->owner == OWNER_NONE || planet->owner == g_current_player) continue;
        int32_t squared = distance_squared_32(planet_position(planet->id), attacker->xy);
        if (squared >= best) continue;
        best = squared;
        goal = planet->id;
      }
    }
    if (goal == PLANET_NONE || goal == attacker->planet_id) {
      goal = PLANET_NONE;
      best = NO_DISTANCE_YET;
      for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) {
        if (planet_info((uint16_t)id)->fleet_bound != 0) continue;
        int32_t squared = distance_squared_32(planet_position((uint16_t)id), attacker->xy);
        if (squared >= best) continue;
        best = squared;
        goal = (uint16_t)id;
      }
      if (goal == PLANET_NONE) goal = CALL16(random_below, g_planet_count_in_game);
    }
    if (heads_for(attacker, WAYPOINT_TARGET_PLANET)) {
      FRAME_LEAVE();
      return NO_ORDER;
    }
    start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_PLANET, goal, planet_position(goal));
  }
  uint16_t stored = CALL16(set_fleet_destination, ARG32(fleet), (uint16_t)(rt_bp + WAYPOINT_AT), 0);
  FRAME_LEAVE();
  return stored == 0 ? NO_ORDER : 0;
}

/* How the freight functions weigh the three minerals: all count in full, one is scarce (the others count half), or only that one counts. */
enum { FREIGHT_ALL = 0, FREIGHT_PREFER_SCARCE = 1, FREIGHT_ONLY_SCARCE = 2, FREIGHT_MIN_AMOUNT = 10 };
/* What part of the hold (0 to 100 percent) an amount fills, given the percentage already in use. The trap of a zero capacity stays. */
static int16_t hold_percent(int32_t amount, int32_t capacity, int16_t used_percent)
{
  int16_t percent = (int16_t)idiv32(mul32(amount, 100), capacity), room = (int16_t)(100 - used_percent);
  return percent > room ? room : percent;
}
/* The worth of a trip: 100 times the percentage (a 16-bit product) for each turn it takes. */
static int32_t trip_score(int16_t percent, int32_t turns) { return idiv32((int16_t)(uint16_t)(percent * 100), turns); }

/* collect_salvage: pick up salvage where a freighter is, and look for salvage nearby that is worth more than its best trip so far.
 * Tag: 18:0x23da FUN_1088_23da, FAR CDECL (fleet: far pointer, FREIGHT_* mode, scarce mineral, percent of the hold in use, capacity: dword,
 * best score: dword, found: near pointer to a far pointer, found id: near pointer); x87; AX = 1 when something was picked up.
 * Salvage is a mineral packet that does not move. Only its distance to the east and north is limited (200 light years): the original
 * takes the greater of the two differences without dropping their signs. */
DECOMP(18, 0x23da, collect_salvage, FAR_CDECL)
uint16_t collect_salvage(uint32_t fleet, uint16_t mode, uint16_t scarce, int16_t used_percent, int32_t capacity, int32_t best_score, uint16_t found,
                         uint16_t found_id)
{
  enum { SALVAGE_RANGE = 200 };
  FRAME_ENTER_REGS(68, 2);
  const struct Fleet *freighter = FAR_AT(struct Fleet, fleet);
  uint32_t place = freighter->xy;
  uint16_t picked_up = 0;
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    uint32_t at = map_object_at(n);
    const struct MapObject *salvage = FAR_AT(struct MapObject, at);
    if (map_object_kind(salvage->owner_kind_bits) != MAPOBJ_KIND_PACKET || (salvage->packet_target >> 8 & MAPOBJ_PACKET_WARP_MASK) != 0) continue;
    int16_t dx = diff16((uint16_t)place, salvage->x), dy = diff16((uint16_t)(place >> 16), salvage->y);
    if (dx == 0 && dy == 0) {
      if (mode != FREIGHT_ALL && salvage->minerals[scarce] != 0)
        CALL(move_cargo, OBJECT_MAP_OBJECT, salvage->id_kind, OBJECT_FLEET, freighter->id, scarce, (uint16_t)salvage->minerals[scarce]);
      for (uint16_t mineral = 0; mineral < MINERAL_COUNT && mode != FREIGHT_ONLY_SCARCE; mineral++)
        if (salvage->minerals[mineral] != 0)
          CALL(move_cargo, OBJECT_MAP_OBJECT, salvage->id_kind, OBJECT_FLEET, freighter->id, mineral, (uint16_t)salvage->minerals[mineral]);
      picked_up = 1;
      CALL(fleet_record_io, freighter->id, DS_SELECTED_FLEET);
      continue;
    }
    if ((dx > dy ? dx : dy) > SALVAGE_RANGE) continue;
    int32_t amount = 0;
    if (mode == FREIGHT_ONLY_SCARCE) amount = salvage->minerals[scarce];
    else
      for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++)
        amount += mode == FREIGHT_ALL || mineral == scarce ? salvage->minerals[mineral] : salvage->minerals[mineral] >> 1;
    if (amount < FREIGHT_MIN_AMOUNT) continue;
    int16_t percent = hold_percent(amount, capacity, used_percent);
    int32_t score = trip_score(percent, at_least_one(turns_at_warp_5(place, salvage->xy)));
    if (score <= best_score) continue;
    best_score = score;
    NEAR_AT(uint32_ua, found) = at;
    NEAR_AT(uint16_ua, found_id) = salvage->id_kind;
  }
  FRAME_LEAVE();
  return picked_up;
}

/* Write the research order of the current player to the log of orders. */
static void log_research(uint16_t word_at)
{
  enum { LOG_RESEARCH = 34, LOG_RESEARCH_BYTES = 2 };
  const struct Player *me = player_row(g_current_player);
  NEAR_AT(uint16_ua, word_at) = (uint16_t)((me->research_fields << 8) + (int8_t)me->research_percent);
  CALL(log_order, LOG_RESEARCH, LOG_RESEARCH_BYTES, word_at);
}

/* choose_research: set what the current player's research points go to, following a list of goals.
 * Tag: 18:0x28fc FUN_1088_28fc, FAR CDECL (goals: far pointer to bytes field * 32 + level, count, design state: near pointer or 0, percent);
 * AX = the index of the first goal that is not reached, or 926 when there is none.
 * When the goal is one level away the field of the next goal becomes the "next" field. Without a goal the lowest field gets the points;
 * when all fields are at level 24 nothing goes into research. With `design_state` the design goals and the notes about the planets are renewed
 * first. */
DECOMP(18, 0x28fc, choose_research, FAR_CDECL)
int16_t choose_research(uint32_t goals, int16_t count, uint16_t design_state, uint16_t percent)
{
  enum { FRAME = 6, LOG_WORD_AT = -4, GOAL_LEVEL_MASK = 31, GOAL_FIELD_SHIFT = 5, AI_TECH_LEVEL_MAX = 24, NO_GOAL = 926 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (design_state != 0) {
    CALL(update_starbase_designs);
    NEAR_AT(uint16_ua, design_state) = CALL16(newest_station_design);
    CALL(assign_freighters_to_hubs);
  }
  uint16_t word_at = (uint16_t)(rt_bp + LOG_WORD_AT);
  struct Player *me = player_row(g_current_player);
  me->research_percent = (int8_t)percent;
  uint16_t field = 0;
  while (field < TECH_FIELD_COUNT && (int8_t)me->tech_levels[field] >= AI_TECH_LEVEL_MAX) field++;
  if (field == TECH_FIELD_COUNT) {
    me->research_percent = 0;
    log_research(word_at);
  }
  for (int16_t n = 0; n < count; n++) {
    uint8_t goal = *FAR_REC(uint8_t, FP_SEG(goals), (uint16_t)(FP_OFF(goals) + (uint16_t)n));
    int16_t level = (int8_t)me->tech_levels[goal >> GOAL_FIELD_SHIFT], wanted = goal & GOAL_LEVEL_MASK;
    if (level >= wanted) continue;
    me->research_fields = (uint8_t)((me->research_fields & ~RESEARCH_NOW_MASK) | goal >> GOAL_FIELD_SHIFT);
    if (n < count - 1 && wanted - level == 1) {
      uint8_t following = *FAR_REC(uint8_t, FP_SEG(goals), (uint16_t)(FP_OFF(goals) + (uint16_t)(n + 1)));
      me->research_fields = (uint8_t)(following >> GOAL_FIELD_SHIFT << RESEARCH_NEXT_SHIFT | (me->research_fields & RESEARCH_NOW_MASK));
    }
    log_research(word_at);
    FRAME_LEAVE();
    return n;
  }
  uint16_t lowest = 0;
  for (field = 1; field < TECH_FIELD_COUNT; field++)
    if ((int8_t)me->tech_levels[lowest] > (int8_t)me->tech_levels[field]) lowest = field;
  if ((me->research_fields & RESEARCH_NOW_MASK) != lowest) {
    /* The original compares the field with 26 here and would stop the research; a field is never above 5. */
    me->research_fields = (uint8_t)((me->research_fields & ~RESEARCH_NOW_MASK) | lowest);
    log_research(word_at);
  }
  FRAME_LEAVE();
  return NO_GOAL;
}

/* How many turns it takes until entry n of the selected planet's queue is done; `never` when it is never done. */
static int16_t queue_finish_turns(uint32_t queue, uint16_t n, int16_t turns_at, int16_t never)
{
  uint16_t at = (uint16_t)(rt_bp + turns_at);
  CALL(production_item_finish_turns, DS_CURSOR_PLANET, MEM_SEL_DGROUP, ARG32(queue), n, at, 0);
  int16_t turns = NEAR_AT(int16_ua, at);
  return turns == -1 ? never : turns;
}

/* build_mines_first: put mines in front of a planet's production queue where that gets the first item done sooner.
 * Tag: 18:0x0f1a FUN_1088_0f1a, FAR CDECL (no arguments); no result.
 * Every own planet is selected in turn. When its first item (not a mine, alchemy or terraforming) waits for minerals, not for
 * resources, the mines that the planet can work and pay for this turn are queued in front. That is then compared with alchemy in the
 * same place: alchemy stays when it is quicker than both; mines stay when they do not delay the item; else the new entry goes. */
DECOMP(18, 0x0f1a, build_mines_first, FAR_CDECL)
void build_mines_first(void)
{
  enum {
    FRAME = 302, CHOICES_AT = -298, COST_AT = -42, ITEM_AT = -26, WITH_ALCHEMY_AT = -22, WITH_MINES_AT = -20, NOW_AT = -18,
    RESOURCES = 3, NEVER_NOW = 600, NEVER_LATER = 700
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *selected = (const struct Planet *)LINN(DS_CURSOR_PLANET);
  uint16_t cursor = DS_CURSOR_PLANET;
  for (int16_t n = 0; n < (int16_t)g_object_ptr_count; n++) {
    uint32_t planet = own_planet_entry((uint16_t)n);
    if (planet == 0) break;
    const struct Planet *p = FAR_AT(struct Planet, planet);
    if (p->queue == 0) continue;
    uint32_t first = PROD_QUEUE_ENTRY(p->queue, 0);
    BP_LOCAL(uint32_ua, ITEM_AT) = first;
    uint16_t item = prod_entry_item(first);
    if (prod_entry_class(first) == PROD_CLASS_PLANET && (item == PROD_MINE || item == PROD_AUTO_ALCHEMY || item == PROD_ALCHEMY || item == PROD_TERRAFORM)) continue;
    CALL(select_object, OBJECT_PLANET, p->id);
    int16_t turns_now = queue_finish_turns(g_list_data_ptr_maybe, 0, NOW_AT, NEVER_NOW);
    if (turns_now == 1) continue;
    CALL(production_item_cost, ARG32(planet), (uint16_t)(rt_bp + ITEM_AT), rt_ss, (uint16_t)(rt_bp + COST_AT), g_current_player, 1);
    int32_t resources = CALLS(planet_resources_per_year, cursor, MEM_SEL_DGROUP, g_current_player);
    if ((selected->installations_2 & PLANET_LEFTOVER_RESEARCH_ONLY) == 0)
      resources = add32(resources, idiv32(mul32((int8_t)player_row(g_current_player)->research_percent, resources), -100));
    if (mul32((int16_t)(turns_now - 1), resources) < (&BP_LOCAL(int32_ua, COST_AT))[RESOURCES]) continue;
    int32_t mines = sub32(CALLS(planet_max_mines, cursor, MEM_SEL_DGROUP, g_current_player, 1),
                          (int32_t)((selected->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT));
    if (mines < 0) mines = 0;
    uint16_t row = (uint16_t)(DS_PLAYERS + (uint16_t)(g_current_player * sizeof(struct Player)));
    int32_t mine_cost = CALLS(race_attribute, row, RACE_ATTR_MINE_COST);
    if (mul32(mine_cost, mines) > resources) mines = idiv32(resources, mine_cost);
    CALL(production_open_queue, (uint16_t)(rt_bp + CHOICES_AT));
    int16_t turns_with_mines = NEVER_LATER;
    if (mines > 0) {
      CALL(queue_production, PROD_MINE, (uint16_t)mines, PROD_CLASS_PLANET, QUEUE_FRONT);
      CALL(production_close_queue, 1);
      turns_with_mines = queue_finish_turns(g_list_data_ptr_maybe, 1, WITH_MINES_AT, NEVER_LATER);
      uint32_ua *entry = &PROD_QUEUE_ENTRY(g_list_data_ptr_maybe, 0);
      *entry = (*entry & ~(uint32_t)(PRODITEM_QTY_MASK | PRODITEM_ITEM_DWORD_MASK)) | prod_entry(PROD_AUTO_ALCHEMY, 1, 0);
    } else {
      CALL(queue_production, PROD_AUTO_ALCHEMY, 1, PROD_CLASS_PLANET, QUEUE_FRONT);
      CALL(production_close_queue, 1);
    }
    int16_t turns_with_alchemy = queue_finish_turns(g_list_data_ptr_maybe, 1, WITH_ALCHEMY_AT, NEVER_LATER);
    if ((turns_with_alchemy < turns_now && turns_with_alchemy < turns_with_mines) || mines < 1) continue;
    uint32_ua *entry = &PROD_QUEUE_ENTRY(g_list_data_ptr_maybe, 0);
    *entry = (*entry & ~(uint32_t)PRODITEM_ITEM_DWORD_MASK) | prod_entry(PROD_MINE, 0, 0);
    if (turns_with_mines <= turns_now) {
      *entry = (*entry & ~(uint32_t)PRODITEM_QTY_MASK) | prod_entry(0, (uint16_t)mines, 0);
    } else {
      struct ProdQueueHdr *queue = FAR_AT(struct ProdQueueHdr, g_list_data_ptr_maybe);
      queue->count--;
      uint32_t front = g_list_data_ptr_maybe + sizeof(struct ProdQueueHdr);
      CALL(far_memmove, ARG32(front), ARG32(front + sizeof(uint32_t)), (uint16_t)(queue->count * sizeof(uint32_t)));
    }
  }
  FRAME_LEAVE();
}

/* ---- freighters ---- */

/* The mineral the home planet has least of, and how badly it is needed: FREIGHT_* by comparing it with the second lowest. */
static uint16_t scarce_mineral(const struct Planet *home, uint16_t *mode)
{
  int32_t lowest = 1000000000, second = 1000000000;
  uint16_t scarce = 0;
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
    int32_t amount = (int32_t)home->surface_cargo[mineral];
    if (amount >= lowest) continue;
    second = lowest;
    lowest = amount;
    scarce = mineral;
  }
  *mode = (uint16_t)((second >> 1 > lowest) + (second >> 2 > lowest));
  return scarce;
}
/* Note in PlanetInfo.freighter_bound which planets a fleet with the same first design is already on its way to (the home planet excepted). */
static void note_freighters_on_the_way(uint32_t fleet, uint16_t home_id)
{
  const struct Fleet *freighter = FAR_AT(struct Fleet, fleet);
  for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) planet_info((uint16_t)id)->freighter_bound = 0;
  uint16_t design = 0;
  while (design < SHIP_DESIGNS_PER_PLAYER && fleet_ships(freighter, design) <= 0) design++;
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *other = FAR_AT(struct Fleet, at);
    if (other->owner != g_current_player || at == fleet || !heads_for(other, WAYPOINT_TARGET_PLANET)) continue;
    /* a fleet without ships has design 16 here: the original then looks at the word behind the counts */
    if (*(const uint16_ua *)((const uint8_t *)other + offsetof(struct Fleet, ship_count) + 2 * design) == 0) continue;
    uint16_t target = next_waypoint(other)->target_id;
    if (target != home_id) planet_info(target)->freighter_bound = 1;
  }
}
/* Does an own planet build a starbase (class 2, design 16 and up) first? */
static bool builds_starbase(const struct Planet *planet)
{
  if (planet->queue == 0) return false;
  uint32_t first = PROD_QUEUE_ENTRY(planet->queue, 0);
  return prod_entry_class(first) == PROD_CLASS_STARBASE && prod_entry_item(first) >= STARBASE_DESIGN_BASE;
}

/* The worth of sending the freighter to one planet; 0 = do not go there. */
struct Freighter { const struct Fleet *fleet; uint32_t home; uint16_t mode, scarce; int16_t used_percent; int32_t capacity; };
static int32_t planet_trip_score(const struct Freighter *f, uint32_t at)
{
  enum { INFO_VALUE_MASK = 0x7f, INFO_SET = 0x80, TRIP_FIRST = 25000, COLONISTS_PERCENT = 65 };
  const struct Planet *planet = FAR_AT(struct Planet, at), *home = FAR_AT(struct Planet, f->home);
  const struct PlanetInfo *info = planet_info(planet->id);
  bool at_home = f->fleet->planet_id == home->id;
  uint32_t from = f->fleet->xy, to = planet_position(planet->id);
  if (planet->owner == OWNER_NONE && (info->unowned_worth & INFO_SET) != 0)
    return idiv32((int16_t)(uint16_t)((info->unowned_worth & INFO_VALUE_MASK) * 500), at_least_one(turns_at_warp_5(from, to)));
  if (planet->owner != g_current_player) {
    if (ai_kind(g_current_player) == PLAYER_AI_KIND_0 && at_home) {
      /* an invasion: enough colonists at home for the few that live there */
      int32_t colonists = (int32_t)home->surface_cargo[CARGO_COLONISTS];
      uint16_t defenders = planet->population_estimate_maybe & POPULATION_ESTIMATE_MASK;
      if ((colonists > 1100 && defenders < 62) || (colonists > 300 && defenders < 15))
        return trip_score(COLONISTS_PERCENT, at_least_one(turns_at_warp_5(from, to)));
    }
    if (info->foreign_worth == 0 || (info->foreign_worth & INFO_SET) != 0 || !at_home) return 0;
  }
  if (at == f->home) {
    if (f->used_percent < 35) return 0;
    if (f->used_percent == 100) return TRIP_FIRST;
    int32_t turns = turns_at_warp_5(from, to);
    return turns == 0 ? 0 : idiv32((int16_t)(uint16_t)(f->used_percent * 20), turns);
  }
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 || builds_starbase(planet)) return 0;
  if (info->own_worth != 0 && (info->own_worth & INFO_SET) == 0 && at_home) return TRIP_FIRST;
  int32_t amount = 0;
  if (f->mode == FREIGHT_ONLY_SCARCE) amount = (int32_t)planet->surface_cargo[f->scarce];
  else
    for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
      int32_t there = (int32_t)planet->surface_cargo[mineral];
      amount = add32(amount, f->mode == FREIGHT_ALL || mineral == f->scarce ? there : there >> 1);
    }
  if (amount < FREIGHT_MIN_AMOUNT) return 0;
  return trip_score(hold_percent(amount, f->capacity, f->used_percent), at_least_one(turns_at_warp_5(from, to)));
}

/* What part of the home planet's colonists a freighter takes along to another own planet: 0 = none. */
static int32_t colonists_for_own_planet(int32_t at_home, int32_t there)
{
  if (there >= 1000 || idiv32(mul32(there, 3), 2) >= at_home || at_home <= 500) return 0;
  int32_t percent = at_home > 2000 ? 10 : at_home > 1500 ? 8 : at_home > 1000 ? 5 : idiv32(at_home - 400, 100);
  return idiv32(mul32(at_home, percent), 100);
}
static void set_cargo_order(struct Waypoint *waypoint, uint16_t cargo, uint16_t order)
{
  waypoint->cargo_orders[cargo] = (uint16_t)((waypoint->cargo_orders[cargo] & ORDER_AMOUNT_MASK) | order << ORDER_TYPE_SHIFT);
}
/* Load colonists at the home planet for the trip and order them to be unloaded at the end of it. */
static void take_colonists(uint32_t fleet, uint32_t home, uint32_t target, struct Waypoint *waypoint)
{
  enum { COLONIST_LOAD_MAX = 1000, FOREIGN_LOAD_BIG = 300, FOREIGN_LOAD_SMALL = 100 };
  const struct Fleet *freighter = FAR_AT(struct Fleet, fleet);
  const struct Planet *from = FAR_AT(struct Planet, home), *to = target == 0 ? NULL : FAR_AT(struct Planet, target);
  int32_t at_home = (int32_t)from->surface_cargo[CARGO_COLONISTS];
  bool leaving_home = freighter->planet_id == from->id, inhabited = to != NULL && to->owner != OWNER_NONE;
  int32_t there = inhabited ? (int32_t)to->surface_cargo[CARGO_COLONISTS] : 0;
  uint16_t kind = ai_kind(g_current_player);
  if (kind == PLAYER_AI_KIND_1) {
    if (leaving_home) {
      CALL(select_object, OBJECT_FLEET, freighter->id);
      if (at_home > 1200 && inhabited && there < at_home)
        CALL(move_cargo, OBJECT_PLANET, freighter->planet_id, OBJECT_FLEET, freighter->id, CARGO_COLONISTS, COLONIST_LOAD_MAX);
      CALL(fleet_record_io, freighter->id, DS_SELECTED_FLEET);
    }
    if (inhabited && target != home) set_cargo_order(waypoint, CARGO_COLONISTS, ORDER_UNLOAD_ALL);
    return;
  }
  if (kind != PLAYER_AI_KIND_0 || !leaving_home || !inhabited) return;
  int32_t load;
  if (to->owner != g_current_player) {
    CALL(select_object, OBJECT_FLEET, freighter->id);
    load = (int32_t)from->surface_cargo[CARGO_COLONISTS] > 900 ? FOREIGN_LOAD_BIG : FOREIGN_LOAD_SMALL;
  } else {
    load = colonists_for_own_planet(at_home, there);
    if (load == 0) return;
    CALL(select_object, OBJECT_FLEET, freighter->id);
  }
  CALL(move_cargo, OBJECT_PLANET, freighter->planet_id, OBJECT_FLEET, freighter->id, CARGO_COLONISTS, (uint16_t)load);
  CALL(fleet_record_io, freighter->id, DS_SELECTED_FLEET);
  set_cargo_order(waypoint, CARGO_COLONISTS, ORDER_UNLOAD_ALL);
}

/* order_freighter: send a freighter to the planet (or salvage) whose minerals are worth most per turn of travel, or back home.
 * Tag: 18:0x19c4 FUN_1088_19c4, FAR CDECL (fleet: far pointer, home: far pointer to the planet that needs the minerals); x87; AX = the id of the
 * target, 0xffff when the fleet has no hold, nothing is worth a trip or the order was not stored.
 * A trip scores 100 times the percentage of the hold it fills for each turn at warp 5. Computer players of kind 0 and 1 also take
 * colonists along from the home planet: to weak foreign planets as an invasion, and to own planets that have few. */
DECOMP(18, 0x19c4, order_freighter, FAR_CDECL)
uint16_t order_freighter(uint32_t fleet, uint32_t home)
{
  enum { FRAME = 132, WAYPOINT_AT = -70, SALVAGE_AT = -52, TARGET_ID_AT = -36, CARGO_HOLD = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *freighter = FAR_AT(struct Fleet, fleet);
  uint16_t home_id = FAR_AT(struct Planet, home)->id;
  struct Freighter f = {.fleet = freighter, .home = home};
  f.scarce = scarce_mineral(FAR_AT(struct Planet, home), &f.mode);
  note_freighters_on_the_way(fleet, home_id);
  f.capacity = (int32_t)CALL(fleet_fuel_capacity, ARG32(fleet), CARGO_HOLD);
  int32_t room = (int32_t)CALL(fleet_cargo_room, ARG32(fleet));
  if (f.capacity <= 0) {
    FRAME_LEAVE();
    return PLANET_NONE;
  }
  f.used_percent = (int16_t)(uint16_t)(idiv32(mul32(room, -100), f.capacity) + 100);
  int32_t best = 0;
  uint32_t target = 0;
  uint16_t *target_id = &BP_LOCAL(uint16_ua, TARGET_ID_AT);
  *target_id = PLANET_NONE;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    uint16_t id = FAR_AT(struct Planet, at)->id;
    if (id == freighter->planet_id || planet_info(id)->freighter_bound != 0) continue;
    int32_t score = planet_trip_score(&f, at);
    if (score <= best) continue;
    best = score;
    target = at;
    *target_id = id;
  }
  uint32_ua *salvage = &BP_LOCAL(uint32_ua, SALVAGE_AT);
  *salvage = 0;
  if (CALL16(collect_salvage, ARG32(fleet), f.mode, f.scarce, (uint16_t)f.used_percent, ARG32(f.capacity), ARG32(best), (uint16_t)(rt_bp + SALVAGE_AT),
             (uint16_t)(rt_bp + TARGET_ID_AT)) != 0 &&
      CALL(fleet_cargo_room, ARG32(fleet)) == 0) {
    *salvage = 0;
    target = home;
    *target_id = home_id;
  }
  if (*target_id == PLANET_NONE) {
    FRAME_LEAVE();
    return PLANET_NONE;
  }
  struct Waypoint *waypoint;
  if (*salvage != 0) waypoint = start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_MAP_OBJECT, *target_id, FAR_AT(struct MapObject, *salvage)->xy);
  else waypoint = start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_PLANET, *target_id, planet_position(*target_id));
  waypoint->flags |= WAYPOINT_TASK_TRANSPORT;
  bool going_home = *salvage == 0 && *target_id == home_id;
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) set_cargo_order(waypoint, mineral, going_home ? ORDER_UNLOAD_ALL : ORDER_LOAD_ALL);
  take_colonists(fleet, home, *salvage == 0 ? target : 0, waypoint);
  if (*salvage != 0) {
    waypoint->flags &= (uint16_t)~(WAYPOINT_FLAG_1000 | WAYPOINT_TASK_MASK);
  } else if (!going_home && f.mode != FREIGHT_ALL) {
    const struct Planet *source = FAR_AT(struct Planet, target);
    bool enough = f.mode == FREIGHT_ONLY_SCARCE || (int32_t)source->surface_cargo[f.scarce] >= room;
    for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
      if (enough) {
        if (mineral != f.scarce) set_cargo_order(waypoint, mineral, ORDER_NONE);
      } else if (source->owner != OWNER_NONE) {
        waypoint->cargo_orders[mineral] = (uint16_t)(ORDER_FILL_TO_PERCENT << ORDER_TYPE_SHIFT | (mineral == f.scarce ? 66 : 33));
      }
    }
  }
  uint16_t stored = CALL16(set_fleet_destination, ARG32(fleet), (uint16_t)(rt_bp + WAYPOINT_AT), 0);
  uint16_t going_to = stored == 0 ? PLANET_NONE : *target_id;
  FRAME_LEAVE();
  return going_to;
}

/* ---- what a fleet is, what a planet has, and searches through the fleets and planets ---- */

enum {
  /* ShipDesign.hull of ships; starbase hulls start at 32 */
  HULL_SMALL_FREIGHTER = 0, HULL_SUPER_FREIGHTER = 3, HULL_SCOUT = 4, HULL_FRIGATE = 5, HULL_DREADNOUGHT = 10, HULL_PRIVATEER = 11, HULL_GALLEON = 13,
  HULL_MINI_COLONY_SHIP = 14, HULL_COLONY_SHIP = 15, HULL_MINI_BOMBER = 16, HULL_B52_BOMBER = 19, HULL_NUBIAN = 29, HULL_META_MORPH = 31, HULL_STARBASE_FIRST = 32,
  DESIGN_CARGO_CAPACITY = 2, /* design_capacity: which capacity */
  BIG_HOLD = 500,
  FAR_AWAY = 10000000 /* more than any square of a distance */
};
static bool hull_is_freighter(uint16_t hull) { return hull <= HULL_SUPER_FREIGHTER || (hull >= HULL_PRIVATEER && hull <= HULL_GALLEON); }
/* The capacity for cargo of one of the player's own designs, and its battle rating. */
static int16_t own_design_hold(uint16_t slot) { return CALLS(design_capacity, (uint16_t)(DS_DEFAULT_SHIP_DESIGNS + slot * sizeof(struct ShipDesign)), MEM_SEL_DGROUP, DESIGN_CARGO_CAPACITY); }
static int32_t own_design_rating(uint16_t slot)
{
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + (uint16_t)(g_current_player * 4)));
  return (int32_t)FAR_REC(struct ShipDesign, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + (uint16_t)(slot * sizeof(struct ShipDesign))))->rating;
}

/* wants_colony_ship: should the computer player build one more colony ship?
 * Tag: 18:0x2ba6 FUN_1088_2ba6, FAR CDECL (colonizers: near pointer that gets the number of fleets with colony ships, or 0); AX = 1 or 0.
 * Always in the first 30 turns (a player of the lowest level only in even turns); later while there are designs for it, fewer such
 * fleets than the size of the universe allows, and more than a fifth of the planets free. When more than 25 ships of these designs
 * were built than there are planets and fleets (the others were lost), only one time in two and with at most 4 such fleets. */
DECOMP(18, 0x2ba6, wants_colony_ship, FAR_CDECL)
uint16_t wants_colony_ship(uint16_t colonizers)
{
  enum { EARLY_TURNS = 30, LOST_SHIPS = 25, FEW_COLONIZERS = 4 };
  FRAME_ENTER_REGS(58, 2);
  uint16_t answer = 0;
  if (colonizers != 0) NEAR_AT(uint16_ua, colonizers) = 0;
  if ((player_row(g_current_player)->status_flags & PLAYER_AI_LEVEL_MASK) == 0 && (g_current_turn & 1) != 0) goto done;
  answer = 1;
  if (g_current_turn < EARLY_TURNS) goto done;
  answer = 0;
  bool colony_design[SHIP_DESIGNS_PER_PLAYER], any = false;
  uint32_t built = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    const struct ShipDesign *design = own_ship_design(slot);
    colony_design[slot] = (design->flags & DESIGN_FLAG_FREE) == 0 && (design->hull == HULL_MINI_COLONY_SHIP || design->hull == HULL_COLONY_SHIP);
    if (!colony_design[slot]) continue;
    any = true;
    built += design->total_built;
  }
  if (!any) goto done;
  int16_t fleets = 0;
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player) continue;
    uint16_t slot = 0;
    while (slot < SHIP_DESIGNS_PER_PLAYER && !(colony_design[slot] && fleet_ships(fleet, slot) > 0)) slot++;
    if (slot < SHIP_DESIGNS_PER_PLAYER) fleets++;
  }
  if (colonizers != 0) NEAR_AT(uint16_ua, colonizers) = (uint16_t)fleets;
  if ((int16_t)(g_universe_size_index * 20 + 10) < fleets) goto done;
  uint16_t taken = 0;
  for (int16_t player = 0; player < (int16_t)g_player_count; player++)
    if ((player_row((uint16_t)player)->status_flags & PLAYER_STATUS_BIT_0) != 0) taken = (uint16_t)(taken + player_row((uint16_t)player)->planet_count);
  int16_t taken_or_bound = (int16_t)(uint16_t)(taken + (uint16_t)fleets);
  if ((int16_t)(uint16_t)(g_planet_count_in_game * 4) / 5 < taken_or_bound) goto done;
  if (built - (uint32_t)(int32_t)taken_or_bound > LOST_SHIPS && (fleets > FEW_COLONIZERS || CALL16(random_below, 2) != 0)) goto done;
  answer = 1;
done:
  FRAME_LEAVE();
  return answer;
}

/* fleet_has_warship: does a fleet have a ship for battle: a destroyer to dreadnought, or an armed nubian or meta morph without a big hold?
 * Tag: 18:0x2db2 FUN_1088_2db2, FAR CDECL (fleet: far pointer); AX = 1 or 0. A frigate decides at once: armed 1, unarmed 0. */
DECOMP(18, 0x2db2, fleet_has_warship, FAR_CDECL)
uint16_t fleet_has_warship(uint32_t fleet)
{
  FRAME_ENTER_REGS(4, 2);
  uint16_t answer = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    if (fleet_ships(FAR_AT(struct Fleet, fleet), slot) <= 0) continue;
    int16_t hull = (int16_t)own_ship_design(slot)->hull;
    if (hull == HULL_FRIGATE) {
      answer = own_design_rating(slot) > 0;
      break;
    }
    if ((hull > HULL_FRIGATE && hull <= HULL_DREADNOUGHT) ||
        ((hull == HULL_META_MORPH || hull == HULL_NUBIAN) && own_design_hold(slot) < BIG_HOLD && own_design_rating(slot) > 0)) {
      answer = 1;
      break;
    }
  }
  FRAME_LEAVE();
  return answer;
}

/* fleet_has_scout_or_warship: does a fleet have a ship with one of the hulls scout to dreadnought?
 * Tag: 18:0x2e4e FUN_1088_2e4e, FAR CDECL (fleet: far pointer); AX = 1 or 0. */
DECOMP(18, 0x2e4e, fleet_has_scout_or_warship, FAR_CDECL)
uint16_t fleet_has_scout_or_warship(uint32_t fleet)
{
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    int16_t hull = (int16_t)own_ship_design(slot)->hull;
    if (fleet_ships(FAR_AT(struct Fleet, fleet), slot) > 0 && hull >= HULL_SCOUT && hull <= HULL_DREADNOUGHT) return 1;
  }
  return 0;
}

/* fleet_has_freighter: does a fleet have a freighter, a privateer to galleon, or an armed meta morph with a big hold?
 * Tag: 18:0x2e90 FUN_1088_2e90, FAR CDECL (fleet: far pointer); AX = 1 or 0. */
DECOMP(18, 0x2e90, fleet_has_freighter, FAR_CDECL)
uint16_t fleet_has_freighter(uint32_t fleet)
{
  FRAME_ENTER_REGS(6, 2);
  uint16_t answer = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER && answer == 0; slot++) {
    if (fleet_ships(FAR_AT(struct Fleet, fleet), slot) <= 0) continue;
    uint16_t hull = own_ship_design(slot)->hull;
    answer = hull_is_freighter(hull) || (hull == HULL_META_MORPH && own_design_hold(slot) >= BIG_HOLD && own_design_rating(slot) > 0);
  }
  FRAME_LEAVE();
  return answer;
}

/* Has the freight hub list an entry for this planet? Its number, or the number of hubs when it has none. */
static int16_t find_hub(uint16_t planet_id)
{
  const struct FreightHubList *list = freight_hubs();
  int16_t n = 0;
  while (n < list->count && list->hubs[n].planet_id != planet_id) n++;
  return n;
}
static void add_hub(uint16_t planet_id)
{
  struct FreightHubList *list = freight_hubs();
  struct FreightHub *hub = FAR_REC(struct FreightHub, g_planet_flag_table_segment_maybe,
                                   (uint16_t)(g_planet_flag_table + offsetof(struct FreightHubList, hubs) + (uint16_t)(list->count * (int32_t)sizeof(struct FreightHub))));
  hub->planet_id = planet_id;
  hub->fleet_count = 0;
  list->count++;
}
enum { HUBS_MAX = 64, HUB_FLEETS_MAX = 8 };
/* Is a planet without a starbase a good hub: colonists, minerals in the ground and on the surface, 20 mines and 20 factories? */
static bool planet_makes_a_hub(const struct Planet *planet)
{
  enum { HUB_COLONISTS = 80, HUB_WORTH = 7000, HUB_BUILDINGS = 20 };
  if (planet->owner != g_current_player || (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 || (int32_t)planet->surface_cargo[CARGO_COLONISTS] < HUB_COLONISTS) return false;
  int32_t worth = 0;
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++)
    worth = add32(worth, add32(square32(planet->mineral_concentration_maybe[mineral]) * 4, (int32_t)planet->surface_cargo[mineral]));
  return worth >= HUB_WORTH && (planet->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT >= HUB_BUILDINGS &&
         planet->installations >> PLANET_FACTORIES_SHIFT >= HUB_BUILDINGS;
}
/* Throw out the hubs that are not own planets any more. */
static void drop_lost_hubs(void)
{
  struct FreightHubList *list = freight_hubs();
  int16_t kept = 0;
  for (int16_t n = 0; n < list->count; n++) {
    struct FreightHub *hub = &list->hubs[n];
    if (hub->fleet_count < 0 || hub->fleet_count > HUB_FLEETS_MAX) hub->fleet_count = 0;
    uint32_t planet = CALL(planet_by_id, hub->planet_id);
    if (planet == 0 || FAR_AT(struct Planet, planet)->owner != g_current_player) continue;
    if (kept != n) memmove(&list->hubs[kept], hub, sizeof *hub);
    kept++;
  }
  list->count = kept;
}
/* Every planet with a starbase becomes a hub, then the good planets that are not (for a player of kind 0) within 50 light years of one. */
static void add_new_hubs(void)
{
  enum { HUB_DISTANCE_SQUARED = 50 * 50 };
  const struct FreightHubList *list = freight_hubs();
  for (int16_t n = 0; n < (int16_t)g_object_ptr_count; n++) {
    uint32_t at = own_planet_entry((uint16_t)n);
    if (at == 0) break;
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 && find_hub(planet->id) == list->count && list->count < HUBS_MAX) add_hub(planet->id);
  }
  for (uint16_t n = 0; n < g_planet_count && list->count < HUBS_MAX; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, known_planet_at(n));
    if (!planet_makes_a_hub(planet)) continue;
    int16_t near = 0;
    while (near < list->count && list->hubs[near].planet_id != planet->id &&
           (ai_kind(g_current_player) != PLAYER_AI_KIND_0 ||
            distance_squared_32(planet_position(list->hubs[near].planet_id), planet_position(planet->id)) >= HUB_DISTANCE_SQUARED))
      near++;
    if (near >= list->count) add_hub(planet->id);
  }
}
/* Is a fleet assigned to a hub already? */
static bool fleet_has_hub(uint16_t fleet_id)
{
  const struct FreightHubList *list = freight_hubs();
  for (int16_t n = 0; n < list->count; n++)
    for (int16_t k = 0; k < list->hubs[n].fleet_count; k++)
      if (list->hubs[n].fleet_ids[k] == fleet_id) return true;
  return false;
}

/* assign_freighters_to_hubs: keep the list of the planets that collect minerals, and give every freighter fleet to one of them.
 * Tag: 18:0x2f12 FUN_1088_2f12, FAR CDECL (no arguments); no result. Players of kind 4 and 5 do not use hubs; the others from turn 20 on.
 * A freighter without a hub goes to the nearest one with room; then hubs with fewer than 4 fleets get one from a hub that has at least 2 more. */
DECOMP(18, 0x2f12, assign_freighters_to_hubs, FAR_CDECL)
void assign_freighters_to_hubs(void)
{
  enum { FIRST_TURN = 20, HEADER_BYTES = 4, FEW_FLEETS = 4 };
  FRAME_ENTER_REGS(46, 2);
  uint16_t kind = ai_kind(g_current_player);
  if (kind == PLAYER_AI_KIND_4 || kind == PLAYER_AI_KIND_5) goto done;
  struct FreightHubList *list = freight_hubs();
  if (list->used_bytes <= 2) list->count = 0;
  if (g_current_turn < FIRST_TURN) goto done;
  if (list->count < 0 || list->count > HUBS_MAX) list->count = 0;
  drop_lost_hubs();
  add_new_hubs();
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player || CALL16(fleet_has_freighter, ARG32(at)) == 0 || fleet_has_hub(fleet->id)) continue;
    int16_t nearest = -1;
    int32_t best = FAR_AWAY;
    for (int16_t k = 0; k < list->count; k++) {
      if (list->hubs[k].fleet_count >= HUB_FLEETS_MAX) continue;
      int32_t distance = distance_squared_32(planet_position(list->hubs[k].planet_id), fleet->xy);
      if (distance >= best) continue;
      best = distance;
      nearest = k;
    }
    if (nearest < 0) continue;
    struct FreightHub *hub = &list->hubs[nearest];
    hub->fleet_ids[hub->fleet_count++] = fleet->id;
  }
  for (int16_t n = 0; n < list->count; n++) {
    struct FreightHub *hub = &list->hubs[n];
    if (hub->fleet_count >= FEW_FLEETS) continue;
    int16_t rich = 0;
    while (rich < list->count && list->hubs[rich].fleet_count < hub->fleet_count + 2) rich++;
    if (rich >= list->count) continue;
    list->hubs[rich].fleet_count--;
    hub->fleet_ids[hub->fleet_count++] = list->hubs[rich].fleet_ids[list->hubs[rich].fleet_count];
  }
  list->used_bytes = (uint16_t)(list->count * (int32_t)sizeof(struct FreightHub) + HEADER_BYTES);
done:
  FRAME_LEAVE();
}

/* The resources a planet has for its queue: all of them, or what is left after research (as the selected planet's setting says). */
static int32_t resources_for_queue(uint16_t planet_off, uint16_t planet_seg)
{
  int32_t resources = CALLS(planet_resources_per_year, planet_off, planet_seg, g_current_player);
  if ((((const struct Planet *)LINN(DS_CURSOR_PLANET))->installations_2 & PLANET_LEFTOVER_RESEARCH_ONLY) != 0) return resources;
  return add32(resources, idiv32(mul32((int8_t)player_row(g_current_player)->research_percent, resources), -100));
}

/* planet_budget: what a planet can spend this turn: its minerals (on the surface and from its mines) and its resources.
 * Tag: 18:0x3558 FUN_1088_3558, FAR CDECL (planet: far pointer, budget: near pointer to four dwords); no result. */
DECOMP(18, 0x3558, planet_budget, FAR_CDECL)
void planet_budget(uint32_t planet, uint16_t budget)
{
  FRAME_ENTER_REGS(8, 2);
  CALL(planet_mineral_output, ARG32(planet), budget, 0xffff, 0xffff, 0);
  uint32_ua *amounts = &NEAR_AT(uint32_ua, budget);
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) amounts[mineral] += FAR_AT(struct Planet, planet)->surface_cargo[mineral];
  amounts[MINERAL_COUNT] = (uint32_t)resources_for_queue(FP_OFF(planet), FP_SEG(planet));
  FRAME_LEAVE();
}

/* queue_cost: what the whole production queue of a planet costs.
 * Tag: 18:0x3600 FUN_1088_3600, FAR CDECL (planet: far pointer, cost: near pointer to four dwords: the minerals, the resources); no result. */
DECOMP(18, 0x3600, queue_cost, FAR_CDECL)
void queue_cost(uint32_t planet, uint16_t cost)
{
  enum { FRAME = 30, ITEM_COST_AT = -30, COST_WORDS = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_ua *total = &NEAR_AT(uint32_ua, cost);
  memset(total, 0, COST_WORDS * sizeof *total);
  uint32_t queue = FAR_AT(struct Planet, planet)->queue;
  if (queue != 0) {
    for (int16_t n = 0; n < FAR_AT(struct ProdQueueHdr, queue)->count; n++) {
      uint32_t entry = queue + sizeof(struct ProdQueueHdr) + (uint16_t)n * sizeof(uint32_t);
      CALL(production_item_cost, ARG32(planet), ARG32(entry), (uint16_t)(rt_bp + ITEM_COST_AT), g_current_player, 0);
      for (uint16_t k = 0; k < COST_WORDS; k++) total[k] += (&BP_LOCAL(uint32_ua, ITEM_COST_AT))[k];
    }
  }
  FRAME_LEAVE();
}

/* merge_fleets_of_designs: merge the player's fleets that are at the same place and have a ship of one of the chosen designs.
 * Tag: 18:0x36aa FUN_1088_36aa, FAR CDECL (designs: a mask, bit 0 = design slot 0); no result.
 * It remembers the first fleet at each of up to 32 places. When there are more, the pass is repeated from the first fleet that found
 * no room. */
DECOMP(18, 0x36aa, merge_fleets_of_designs, FAR_CDECL)
void merge_fleets_of_designs(uint16_t designs)
{
  enum { PLACES_MAX = 32 };
  FRAME_ENTER_REGS(186, 2);
  uint32_t places[PLACES_MAX], left_over = 0;
  int16_t place_count = 0, n = 0, left_over_index = 0;
  while (designs != 0) {
    uint32_t at = n < (int16_t)g_fleet_count ? fleet_table_entry((uint16_t)n) : 0;
    if (at == 0) {
      if (left_over == 0) break;
      at = left_over;
      n = left_over_index;
      left_over = 0;
      place_count = 0;
    }
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    uint16_t slot = 0;
    while (slot < SHIP_DESIGNS_PER_PLAYER && !((designs >> slot & 1) != 0 && fleet_ships(fleet, slot) > 0)) slot++;
    if (fleet->owner == g_current_player && slot < SHIP_DESIGNS_PER_PLAYER) {
      int16_t k = 0;
      while (k < place_count && !(FAR_AT(struct Fleet, places[k])->planet_id == fleet->planet_id && FAR_AT(struct Fleet, places[k])->xy == fleet->xy)) k++;
      if (k < place_count) {
        CALL(merge_fleet_into, ARG32(places[k]), ARG32(at), 0);
      } else if (place_count < PLACES_MAX) {
        places[place_count++] = at;
      } else if (left_over == 0) {
        left_over = at;
        left_over_index = n;
      }
    }
    n++;
  }
  FRAME_LEAVE();
}

/* nearest_fleet_that: the nearest fleet to a planet or fleet that a filter function accepts.
 * Tag: 18:0x3854 FUN_1088_3854, FAR CDECL (from: far pointer to a record with its place at +8, filter: far pointer to a function (from, fleet));
 * DX:AX = far pointer to the fleet or 0. */
DECOMP(18, 0x3854, nearest_fleet_that, FAR_CDECL)
uint32_t nearest_fleet_that(uint32_t from, uint32_t filter)
{
  FRAME_ENTER_REGS(26, 2);
  uint32_t place = FAR_AT(struct Fleet, from)->xy, nearest = 0;
  int32_t best = FAR_AWAY;
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    int32_t distance = distance_squared_32(place, FAR_AT(struct Fleet, at)->xy);
    if (distance >= best || (uint16_t)CALL_AT(filter, ARG32(from), ARG32(at)) == 0) continue;
    nearest = at;
    best = distance;
  }
  FRAME_LEAVE();
  return nearest;
}

/* nearest_planet_that: the nearest known planet to a planet that a filter function accepts.
 * Tag: 18:0x3922 FUN_1088_3922, FAR CDECL (from: far pointer to a planet, filter: far pointer to a function (from, planet)); DX:AX = far
 * pointer to the planet or 0. */
DECOMP(18, 0x3922, nearest_planet_that, FAR_CDECL)
uint32_t nearest_planet_that(uint32_t from, uint32_t filter)
{
  FRAME_ENTER_REGS(30, 2);
  uint32_t place = planet_position(FAR_AT(struct Planet, from)->id), nearest = 0;
  int32_t best = FAR_AWAY;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    int32_t distance = distance_squared_32(place, planet_position(FAR_AT(struct Planet, at)->id));
    if (distance >= best || (uint16_t)CALL_AT(filter, ARG32(from), ARG32(at)) == 0) continue;
    nearest = at;
    best = distance;
  }
  FRAME_LEAVE();
  return nearest;
}

/* best_planet_by: the known planet that a score function rates highest; of equal ones the nearest.
 * Tag: 18:0x39f6 FUN_1088_39f6, FAR CDECL (from: far pointer to a planet, score: far pointer to a function (from, planet)); DX:AX = far pointer
 * to the planet, or 0 when none scores more than 0. */
DECOMP(18, 0x39f6, best_planet_by, FAR_CDECL)
uint32_t best_planet_by(uint32_t from, uint32_t score)
{
  FRAME_ENTER_REGS(30, 2);
  uint32_t place = planet_position(FAR_AT(struct Planet, from)->id), chosen = 0;
  int32_t best_distance = FAR_AWAY;
  int16_t best = 1;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    int32_t distance = distance_squared_32(place, planet_position(FAR_AT(struct Planet, at)->id));
    int16_t points = (int16_t)CALL_AT(score, ARG32(from), ARG32(at));
    if (points < best || (points == best && distance >= best_distance)) continue;
    best = points;
    best_distance = distance;
    chosen = at;
  }
  FRAME_LEAVE();
  return chosen;
}

/* random_planet_within: a random planet of the universe within a distance of a place.
 * Tag: 18:0x3ad8 FUN_1088_3ad8, FAR CDECL (x, y, radius, avoid starbases); AX = the planet id, 0xffff = none.
 * With `avoid` a planet known to have a starbase is drawn again, at most twice. */
DECOMP(18, 0x3ad8, random_planet_within, FAR_CDECL)
uint16_t random_planet_within(uint16_t x, uint16_t y, int16_t radius, uint16_t avoid)
{
  FRAME_ENTER_REGS(16, 2);
  int16_t draws_left = avoid != 0 ? 2 : 0;
  uint16_t chosen;
  bool again;
  do {
    uint16_t found = 1;
    chosen = PLANET_NONE;
    for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++) {
      if (distance_squared_32((uint32_t)y << 16 | x, planet_position((uint16_t)id)) > square32(radius)) continue;
      if (CALL16(random_below, found++) == 0) chosen = (uint16_t)id;
    }
    again = false;
    if (chosen != PLANET_NONE && draws_left-- > 0) {
      uint32_t planet = CALL(planet_by_id, chosen);
      again = planet != 0 && (FAR_AT(struct Planet, planet)->flags & PLANET_FLAG_HAS_STARBASE) != 0;
    }
  } while (again);
  FRAME_LEAVE();
  return chosen;
}

/* clear_fleet_task: take away the task at the place where a fleet is.
 * Tag: 18:0x3bb4 FUN_1088_3bb4, FAR CDECL (fleet: far pointer, select: 0 when the fleet is the selected one already); no result. */
DECOMP(18, 0x3bb4, clear_fleet_task, FAR_CDECL)
void clear_fleet_task(uint32_t fleet, uint16_t select)
{
  FRAME_ENTER(0);
  if (select != 0) CALL(select_object, OBJECT_FLEET, FAR_AT(struct Fleet, fleet)->id);
  FLEET_WAYPOINT(MK_FP(g_waypoint_table_segment_maybe, g_waypoint_table), 0)->flags &= (uint16_t)~WAYPOINT_TASK_MASK;
  (void)store_selected_fleet();
  FRAME_LEAVE();
}

/* cb_own_planet_with_starbase: a filter for nearest_planet_that: an own planet with a starbase.
 * Tag: 18:0x3be2 FUN_1088_3be2, FAR CDECL (from: not used, planet: far pointer); AX = 1 or 0. */
DECOMP(18, 0x3be2, cb_own_planet_with_starbase, FAR_CDECL)
uint16_t cb_own_planet_with_starbase(uint32_t from, uint32_t planet)
{
  (void)from;
  const struct Planet *p = FAR_AT(struct Planet, planet);
  return p->owner == g_current_player && (p->flags & PLANET_FLAG_HAS_STARBASE) != 0;
}

/* fleet_has_weapons: does a fleet have a ship with a weapon?
 * Tag: 18:0x3c02 FUN_1088_3c02, FAR CDECL (fleet: far pointer); AX = 1 or 0. The owner is taken from the fleet id (bits 9 to 12). */
DECOMP(18, 0x3c02, fleet_has_weapons, FAR_CDECL)
uint16_t fleet_has_weapons(uint32_t fleet)
{
  enum { OWNER_SHIFT = 9, OWNER_BITS = 15 };
  FRAME_ENTER_REGS(6, 2);
  const struct Fleet *f = FAR_AT(struct Fleet, fleet);
  uint16_t answer = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER && answer == 0; slot++) {
    if (fleet_ships(f, slot) == 0) continue;
    uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + (f->id >> OWNER_SHIFT & OWNER_BITS) * 4));
    answer = CALL16(design_has_weapons, (uint16_t)(FP_OFF(designs) + (uint16_t)(slot * sizeof(struct ShipDesign))), FP_SEG(designs)) != 0;
  }
  FRAME_LEAVE();
  return answer;
}

/* nearest_base_for_fleet: the nearest own planet with a starbase to the place of a fleet.
 * Tag: 18:0x4418 FUN_1088_4418, FAR CDECL (fleet: far pointer, big: only planets with more than 25000 colonists); AX = the planet id, 0xffff = none. */
DECOMP(18, 0x4418, nearest_base_for_fleet, FAR_CDECL)
uint16_t nearest_base_for_fleet(uint32_t fleet, uint16_t big)
{
  enum { BIG_COLONISTS = 250 };
  const struct Waypoint *here = FLEET_WAYPOINT(FAR_AT(struct Fleet, fleet)->waypoints, 0);
  uint32_t place = (uint32_t)here->y << 16 | here->x;
  int32_t best = FAR_AWAY;
  uint16_t nearest = PLANET_NONE;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, known_planet_at(n));
    int32_t distance = distance_squared_32(place, planet_position(planet->id));
    if (distance >= best || planet->owner != g_current_player || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) continue;
    if (big != 0 && (int32_t)planet->surface_cargo[CARGO_COLONISTS] <= BIG_COLONISTS) continue;
    best = distance;
    nearest = planet->id;
  }
  return nearest;
}

/* A waypoint to a planet at warp 4 in the frame. Unlike start_waypoint this leaves the fields it does not set as they are: the original forgets
 * to clear them, so what was on the stack goes into the order. */
static void uncleared_waypoint(int16_t at, uint16_t planet_id)
{
  enum { CLEARED_BITS = 0x0eff };
  struct Waypoint *waypoint = &BP_LOCAL(struct Waypoint, at);
  uint32_t place = planet_position(planet_id);
  waypoint->x = (uint16_t)place;
  waypoint->y = (uint16_t)(place >> 16);
  waypoint->target_id = planet_id;
  waypoint->flags = (uint16_t)((waypoint->flags & ~CLEARED_BITS) | WAYPOINT_TARGET_PLANET | WAYPOINT_FLAG_1000 | FLEET_ORDER_WARP);
}

/* send_fleet_to_refuel: send a fleet to the nearest own starbase.
 * Tag: 18:0x4510 FUN_1088_4510, FAR CDECL (fleet: far pointer, big: only planets with more than 25000 colonists); AX = 0 when there is no such planet
 * or the order was not stored. */
DECOMP(18, 0x4510, send_fleet_to_refuel, FAR_CDECL)
uint16_t send_fleet_to_refuel(uint32_t fleet, uint16_t big)
{
  enum { FRAME = 20, WAYPOINT_AT = -20 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t base = CALL16(nearest_base_for_fleet, ARG32(fleet), big), stored = 0;
  if (base != PLANET_NONE) {
    uncleared_waypoint(WAYPOINT_AT, base);
    stored = CALL16(set_fleet_destination, ARG32(fleet), (uint16_t)(rt_bp + WAYPOINT_AT), 0);
  }
  FRAME_LEAVE();
  return stored;
}

/* send_fleet_to_enemy_planet: send a fleet to the nearest foreign planet in range, else to the nearest planet of all.
 * Tag: 18:0x457a FUN_1088_457a, FAR CDECL (fleet: far pointer, range); no result. Nothing happens when the fleet is there already. */
DECOMP(18, 0x457a, send_fleet_to_enemy_planet, FAR_CDECL)
void send_fleet_to_enemy_planet(uint32_t fleet, int16_t range)
{
  enum { FRAME = 62, WAYPOINT_AT = -58, FOUND_AT = -40, FOUND_ID_AT = -32, FIND_PLANETS = 33 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *f = FAR_AT(struct Fleet, fleet);
  const struct Waypoint *here = FLEET_WAYPOINT(f->waypoints, 0);
  uint32_t place = (uint32_t)here->y << 16 | here->x;
  int32_t best = FAR_AWAY;
  uint16_t goal = PLANET_NONE;
  bool found = false;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, known_planet_at(n));
    int32_t distance = distance_squared_32(place, planet_position(planet->id));
    if (distance >= best || planet->owner == g_current_player || planet->owner == OWNER_NONE) continue;
    best = distance;
    goal = planet->id;
    found = true;
  }
  if (!found || square32(range) < best) {
    found = CALL16(find_nearest_object, ARG32(f->xy), FIND_PLANETS, (uint16_t)(rt_bp + FOUND_AT)) != 0;
    goal = BP_LOCAL(uint16_ua, FOUND_ID_AT);
  }
  if (found && goal != f->planet_id) {
    uncleared_waypoint(WAYPOINT_AT, goal);
    CALL(set_fleet_destination, ARG32(fleet), (uint16_t)(rt_bp + WAYPOINT_AT), 0);
  }
  FRAME_LEAVE();
}

enum { SCORE_BY_DISTANCE_AT = 0x216c }; /* cb_score_planet_by_distance in segment 17 */
/* order_scout: send a scout to explore, or an armed one to an enemy fleet nearby.
 * Tag: 18:0x3c64 FUN_1088_3c64, FAR CDECL (fleet: far pointer, own fleets: first of a chain, enemy fleets: first of a chain, spare computers, wormhole:
 * near pointer to a far pointer, or 0); AX = 0xffff when no order was stored or the fleet keeps the planet it heads for, else 0.
 * An armed fleet does what order_attack does for the nearest enemy. All others go to the nearest unexplored planet or a wormhole; when all
 * is explored to the planet 17:0x216c scores best from the home planet, and without a home planet to a random one. */
DECOMP(18, 0x3c64, order_scout, FAR_CDECL)
uint16_t order_scout(uint32_t fleet, uint32_t own_fleets, uint32_t enemies, uint16_t spare_computers, uint16_t wormhole)
{
  enum { FRAME = 54, WAYPOINT_AT = -46, WAYPOINT_END = -28, SAVED_DI_AT = -76 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *scout = FAR_AT(struct Fleet, fleet);
  uint32_t enemy = 0;
  int32_t distance = NO_DISTANCE_YET;
  uint16_t goal = PLANET_NONE;
  struct Waypoint *waypoint = NULL;
  if (CALL16(fleet_has_weapons, ARG32(fleet)) != 0) {
    /* the DI that fleet_has_weapons saved below this frame: send_fleet_to_refuel leaves it in its waypoint */
    BP_LOCAL(uint16_ua, SAVED_DI_AT) = (uint16_t)(rt_bp + WAYPOINT_END);
    enemy = choose_enemy_fleet(fleet, own_fleets, enemies, spare_computers != 0, INT16_MAX, &distance); /* it does not count ships */
    if (distance < ATTACK_RANGE_SQUARED) {
      const struct Fleet *target = FAR_AT(struct Fleet, enemy);
      waypoint = start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_FLEET, target->id, target->xy);
    } else if (enemy == 0 && spare_computers != 0) {
      uint16_t answer = CALL16(order_scout, ARG32(fleet), ARG32(own_fleets), ARG32(enemies), 0, wormhole);
      FRAME_LEAVE();
      return answer;
    } else if (enemy != 0) {
      push32(2); /* the divisor waits on the stack; send_fleet_to_refuel leaves some of these bytes in its waypoint */
      int32_t tank = (int32_t)CALL(fleet_fuel_capacity, ARG32(fleet), TANK);
      drop_words(2);
      if (idiv32(tank, 2) > (int32_t)scout->fuel && CALL16(send_fleet_to_refuel, ARG32(fleet), 0) != 0) {
        FRAME_LEAVE();
        return 0;
      }
      goal = planet_near_enemy(fleet, own_fleets, enemy);
      if (goal == scout->planet_id) goal = PLANET_NONE;
    }
  }
  if (waypoint == NULL && goal == PLANET_NONE) {
    goal = CALL16(nearest_unexplored_planet, ARG32(fleet), wormhole);
    uint32_t hole = wormhole == 0 ? 0 : NEAR_AT(uint32_ua, wormhole);
    if (hole != 0) {
      const struct MapObject *object = FAR_AT(struct MapObject, hole);
      waypoint = start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_MAP_OBJECT, object->id_kind, object->xy);
    } else if (goal == PLANET_NONE) {
      uint16_t home = player_row(g_current_player)->home_planet_id;
      uint32_t from = home == PLANET_NONE ? 0 : CALL(planet_by_id, home);
      uint32_t best = home == PLANET_NONE ? 0 : CALL(best_planet_by, ARG32(from), SCORE_BY_DISTANCE_AT, SEG_SEL(17));
      goal = best != 0 ? FAR_AT(struct Planet, best)->id : CALL16(random_below, g_planet_count_in_game);
    }
  }
  if (waypoint == NULL) waypoint = start_waypoint(WAYPOINT_AT, WAYPOINT_TARGET_PLANET, goal, planet_position(goal));
  bool to_planet = (waypoint->flags & WAYPOINT_TARGET_MASK) == WAYPOINT_TARGET_PLANET;
  if (to_planet && heads_for(scout, WAYPOINT_TARGET_PLANET)) {
    FRAME_LEAVE();
    return NO_ORDER;
  }
  if (to_planet) planet_info(waypoint->target_id)->colonize_state = PLANET_COLONIZE_BOUND;
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_WARP_MASK) |
                               ((uint16_t)(CALL16(fleet_best_warp, ARG32(fleet), 1) << WAYPOINT_WARP_SHIFT) & WAYPOINT_WARP_MASK));
  uint16_t stored = CALL16(set_fleet_destination, ARG32(fleet), (uint16_t)(rt_bp + WAYPOINT_AT), 0);
  FRAME_LEAVE();
  return stored == 0 ? NO_ORDER : 0;
}

/* ---- starbases, their designs, and what planets in danger or with a mass driver build ---- */

/* Does a production queue have an item of this class with a number from `first` to `last`? */
static bool queue_has(uint32_t queue, uint16_t item_class, uint16_t first, uint16_t last)
{
  for (uint16_t n = 0; n < FAR_AT(struct ProdQueueHdr, queue)->count; n++) {
    uint32_t entry = PROD_QUEUE_ENTRY(queue, n);
    if (prod_entry_class(entry) == item_class && prod_entry_item(entry) >= first && prod_entry_item(entry) <= last) return true;
  }
  return false;
}

/* note_bombers_above: mark the own planets that a fleet of another player with bombers orbits.
 * Tag: 18:0x40ba FUN_1088_40ba, FAR CDECL (no arguments); no result (PlanetInfo.bombers_above). */
DECOMP(18, 0x40ba, note_bombers_above, FAR_CDECL)
void note_bombers_above(void)
{
  FRAME_ENTER_REGS(22, 2);
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner == g_current_player || fleet->planet_id == FLEET_IN_DEEP_SPACE) continue;
    uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + (uint16_t)(fleet->owner * 4)));
    uint16_t slot = 0;
    for (; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
      if (fleet_ships(fleet, slot) <= 0) continue;
      int16_t hull = (int16_t)FAR_REC(struct ShipDesign, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + (uint16_t)(slot * sizeof(struct ShipDesign))))->hull;
      if (hull >= HULL_MINI_BOMBER && hull <= HULL_B52_BOMBER) break;
    }
    if (slot == SHIP_DESIGNS_PER_PLAYER) continue;
    uint32_t below = CALL(planet_by_id, fleet->planet_id);
    const struct Planet *planet = FAR_AT(struct Planet, below);
    if (planet->owner == g_current_player) planet_info(planet->id)->bombers_above = 1;
  }
  FRAME_LEAVE();
}

/* queue_defenses: put defenses at the front of the queue of a planet, and alchemy when the minerals do not reach for all of them.
 * Tag: 18:0x41f0 FUN_1088_41f0, FAR CDECL (planet: far pointer, choices: near buffer for the list of possible items); no result.
 * Nothing happens while defenses are queued, and below 50 resources. A defense costs 5 of each mineral and is counted as 25
 * resources; above 5 wanted ones it takes a sixth off. For the defenses the minerals do not pay for, five units of alchemy each. */
DECOMP(18, 0x41f0, queue_defenses, FAR_CDECL)
void queue_defenses(uint32_t planet, uint16_t choices)
{
  enum {
    FRAME = 30, BUDGET_AT = -26, MIN_RESOURCES = 50, DEFENSE_MINERALS = 5, DEFENSE_RESOURCES = 25, DEFENSES_MAX = 100, MANY_DEFENSES = 5,
    ALCHEMY_PER_DEFENSE = 5, DEFENSE_WITH_ALCHEMY = 150, RACE_TRAIT_6 = 6, EACH_WITH_TRAIT = 25, EACH_WITHOUT = 100
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *p = FAR_AT(struct Planet, planet);
  if (p->queue != 0 && queue_has(p->queue, PROD_CLASS_PLANET, PROD_DEFENSE, PROD_DEFENSE)) goto done;
  CALL(planet_budget, ARG32(planet), (uint16_t)(rt_bp + BUDGET_AT));
  const int32_ua *budget = &BP_LOCAL(int32_ua, BUDGET_AT);
  int32_t resources = budget[MINERAL_COUNT];
  if (resources < MIN_RESOURCES) goto done;
  CALL(select_object, OBJECT_PLANET, p->id);
  CALL(production_open_queue, choices);
  int16_t n = 0;
  uint32_t choice = 0;
  for (; n < (int16_t)g_entry_list_count_maybe; n++) {
    choice = NEAR_AT(uint32_ua, (uint16_t)(g_entry_list_ptr_maybe + n * 4));
    if (prod_entry_class(choice) == PROD_CLASS_PLANET && prod_entry_item(choice) == PROD_DEFENSE && prod_entry_quantity(choice) >= 1) break;
  }
  if (n == (int16_t)g_entry_list_count_maybe) {
    CALL(production_close_queue, 0);
    goto done;
  }
  int16_t affordable = DEFENSES_MAX;
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++)
    if (budget[mineral] / DEFENSE_MINERALS < affordable) affordable = (int16_t)(budget[mineral] / DEFENSE_MINERALS);
  int16_t wanted = (int16_t)(resources / DEFENSE_RESOURCES);
  if (wanted > MANY_DEFENSES) wanted = (int16_t)(wanted + wanted / -6);
  resources += resources / -10;
  if ((int16_t)prod_entry_quantity(choice) < wanted) wanted = (int16_t)prod_entry_quantity(choice);
  int16_t defenses = wanted, alchemy = 0;
  if (wanted > affordable) {
    uint16_t row = (uint16_t)(DS_PLAYERS + (uint16_t)(g_current_player * sizeof(struct Player)));
    int16_t each = CALL16(race_has_trait, row, RACE_TRAIT_6) == 0 ? EACH_WITHOUT : EACH_WITH_TRAIT;
    int16_t more = (int16_t)idiv32(sub32(resources, (int16_t)(uint16_t)(each * affordable)), DEFENSE_WITH_ALCHEMY);
    if (more < 0) more = 0;
    defenses = (int16_t)(affordable + more);
    alchemy = (int16_t)(more * ALCHEMY_PER_DEFENSE);
  }
  if (defenses > 0) CALL(queue_production, PROD_DEFENSE, (uint16_t)defenses, PROD_CLASS_PLANET, QUEUE_FRONT);
  if (alchemy > 0) CALL(queue_production, PROD_ALCHEMY, (uint16_t)alchemy, PROD_CLASS_PLANET, QUEUE_FRONT);
  CALL(production_close_queue, defenses > 0 || alchemy > 0);
done:
  FRAME_LEAVE();
}

/* queue_defenses_under_bombers: build defenses on every own planet that bombers orbit.
 * Tag: 18:0x419a FUN_1088_419a, FAR CDECL (choices: near buffer for the list of possible items); no result. */
DECOMP(18, 0x419a, queue_defenses_under_bombers, FAR_CDECL)
void queue_defenses_under_bombers(uint16_t choices)
{
  FRAME_ENTER_REGS(4, 2);
  for (int16_t n = 0; n < (int16_t)g_object_ptr_count; n++) {
    uint32_t planet = own_planet_entry((uint16_t)n);
    if (planet == 0) break;
    if (planet_info(FAR_AT(struct Planet, planet)->id)->bombers_above != 0) CALL(queue_defenses, ARG32(planet), choices);
  }
  FRAME_LEAVE();
}

enum {
  /* The ten starbase designs of a computer player: forts in 1, 3, 6, 8 and stations in 0, 2, 4, 5, 7, 9, as two families from slot 0 and
   * slot 5, so that a new family can be made while starbases of the old one are still in use. Levels 1 to 3: how well it is armed. */
  STATION_FAMILY = 0, FORT_FAMILY = 1, SECOND_FAMILY = 5,
  LEVEL_LOW = 1, LEVEL_MIDDLE = 2, LEVEL_FULL = 3,
  STARBASE_HULL_FORT = 0, STARBASE_HULL_STATION = 2,
  PARTS_CS_AT = 785, STATION_PARTS = 0, FORT_PARTS = 12
};
static bool is_fort_slot(uint16_t design) { return design == 1 || design == 3 || design == 6 || design == 8; }
static bool starbase_design_free(uint16_t n) { return (own_starbase_design(n)->flags & DESIGN_FLAG_FREE) != 0; }
static bool starbase_design_in_use(uint16_t n) { return !starbase_design_free(n) && own_starbase_design(n)->total_remaining != 0; }

enum { CATEGORY_200 = 0x200, NAMES_STARBASE = 0x421, NAMES_STARBASE_COUNT = 13, MASK_DESIGN_NUMBER = 0x7c };
/* make_starbase_design: design a starbase and put it in a starbase design slot.
 * Tag: 18:0x4bce FUN_1088_4bce, FAR CDECL (slot 0-9, level 1-3, parts: offset in the lists of slot kinds or -1, hull); AX = 1 when it was made.
 * With parts -1 the slot number decides between a fort and a station. Below level 3 slots with 4 or more of a part keep a half (level 2) or
 * a quarter (level 1) of them; at level 1 all players but kind 4 also take one out of the smaller ones (of a lone part only in
 * slots of category 0x200, which leaves none). */
DECOMP(18, 0x4bce, make_starbase_design, FAR_CDECL)
uint16_t make_starbase_design(uint16_t slot, int16_t level, int16_t parts, uint16_t hull)
{
  enum { FRAME = 144, DESIGN_AT = -144, FULL_SLOT = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (parts < 0) {
    bool fort = is_fort_slot(slot);
    parts = fort ? FORT_PARTS : STATION_PARTS;
    hull = fort ? STARBASE_HULL_FORT : STARBASE_HULL_STATION;
    if (fort && level == LEVEL_MIDDLE) level++;
  }
  uint16_t made = CALL16(create_design_in_slot, 0xffff, hull, (uint16_t)(PARTS_CS_AT + parts), SEG_SEL(18));
  if (made != 0) {
    struct ShipDesign *design = &BP_LOCAL(struct ShipDesign, DESIGN_AT);
    memcpy(design, LINN((uint16_t)DS_PREVIEW_DESIGN), sizeof *design);
    for (uint16_t k = 0; level < LEVEL_FULL && k < design->slot_count; k++) {
      struct DesignSlot *part = &design->slots[k];
      if (part->count >= FULL_SLOT) part->count = (uint8_t)(part->count >> (LEVEL_FULL - level));
      else if (level <= LEVEL_LOW && ai_kind(g_current_player) != PLAYER_AI_KIND_4 && (part->category == CATEGORY_200 || part->count > 1)) part->count--;
    }
    uint16_t number = (uint16_t)(slot + STARBASE_DESIGN_BASE);
    design->flags = (uint8_t)((design->flags & ~MASK_DESIGN_NUMBER) | (uint8_t)(number << 2 & MASK_DESIGN_NUMBER));
    uint16_t design_at = (uint16_t)(rt_bp + DESIGN_AT);
    CALL(name_new_design_maybe, design_at, NAMES_STARBASE, NAMES_STARBASE_COUNT, design->picture);
    made = CALL16(commit_design_to_slot_maybe, design_at, number);
  }
  FRAME_LEAVE();
  return made;
}

/* The newest of the forts or of the stations when it is at least 40 turns old, or -1. */
static int16_t newest_design_if_old(bool forts)
{
  enum { OLD_TURNS = 40 };
  uint16_t newest_turn = 0;
  int16_t newest = -1;
  for (uint16_t n = 0; n < STARBASE_DESIGNS_PER_PLAYER; n++) {
    if (is_fort_slot(n) != forts || starbase_design_free(n) || own_starbase_design(n)->turn_designed < newest_turn) continue;
    newest_turn = own_starbase_design(n)->turn_designed;
    newest = (int16_t)n;
  }
  return newest >= 0 && (uint16_t)(newest_turn + OLD_TURNS) <= g_current_turn ? newest : -1;
}

/* update_starbase_designs: make the starbase designs a computer player does not have yet, and new ones when the old ones are out of date.
 * Tag: 18:0x46ce FUN_1088_46ce, FAR CDECL (no arguments); no result.
 * From turn 50 on, when the newest fort (or station) is 40 turns old, the family it does not belong to is made again, unless starbases of
 * that family are still in use. */
DECOMP(18, 0x46ce, update_starbase_designs, FAR_CDECL)
void update_starbase_designs(void)
{
  enum { NO_PARTS = 0xffff, RENEW_FROM_TURN = 50 };
  FRAME_ENTER_REGS(14, 2);
  if (starbase_design_free(2)) {
    CALL(make_starbase_design, 2, LEVEL_MIDDLE, NO_PARTS, NO_PARTS);
    CALL(make_starbase_design, 4, LEVEL_FULL, NO_PARTS, NO_PARTS);
  }
  if (starbase_design_free(1)) CALL(make_starbase_design, 1, LEVEL_LOW, NO_PARTS, NO_PARTS);
  if (starbase_design_free(3)) CALL(make_starbase_design, 3, LEVEL_MIDDLE, NO_PARTS, NO_PARTS);
  if (g_current_turn >= RENEW_FROM_TURN) {
    int16_t newest = newest_design_if_old(false);
    if (newest >= 0) {
      uint16_t base = newest < SECOND_FAMILY ? SECOND_FAMILY : STATION_FAMILY;
      if (!starbase_design_in_use(base) && !starbase_design_in_use(base + 2) && !starbase_design_in_use(base + 4)) {
        CALL(make_starbase_design, base, LEVEL_LOW, NO_PARTS, NO_PARTS);
        CALL(make_starbase_design, base + 2, LEVEL_MIDDLE, NO_PARTS, NO_PARTS);
        CALL(make_starbase_design, base + 4, LEVEL_FULL, NO_PARTS, NO_PARTS);
      }
    }
    newest = newest_design_if_old(true);
    if (newest >= 0) {
      uint16_t base = newest < SECOND_FAMILY ? SECOND_FAMILY + FORT_FAMILY : FORT_FAMILY;
      if (!starbase_design_in_use(base) && !starbase_design_in_use(base + 2)) {
        CALL(make_starbase_design, base, LEVEL_LOW, NO_PARTS, NO_PARTS);
        CALL(make_starbase_design, base + 2, LEVEL_MIDDLE, NO_PARTS, NO_PARTS);
      }
    }
  }
  FRAME_LEAVE();
}

/* The state of each starbase design in the list that starbase_design_states fills. */
enum { DESIGN_READY = 0, DESIGN_MISSING = 1, DESIGN_OLD = 2, DESIGN_OUTDATED = 3 };
/* The state of design 1, 2 or 3 of a player of kind 4: old after 35 turns, outdated after 50; an early small fort after turn 25.
 * A slot without starbases gets a new design. */
static uint8_t renew_small_design(uint16_t n)
{
  enum { SMALL_PARTS_CS_AT = 778, OLD_AGE = 35, OUTDATED_AGE = 50, SMALL_FORT_TURN = 25, FORT_SLOTS = 8 };
  if (!starbase_design_in_use(n)) {
    uint8_t parts = *(uint8_t *)LIN(MK_FP(SEG_SEL(18), (uint16_t)(SMALL_PARTS_CS_AT + n)));
    return CALL16(make_starbase_design, n, n < 3 ? LEVEL_LOW : LEVEL_MIDDLE, parts, n) != 0 ? DESIGN_READY : DESIGN_MISSING;
  }
  int16_t age = (int16_t)(uint16_t)(g_current_turn - own_starbase_design(n)->turn_designed);
  if (age >= OLD_AGE) return age >= OUTDATED_AGE ? DESIGN_OUTDATED : DESIGN_OLD;
  return g_current_turn > SMALL_FORT_TURN && n == 1 && own_starbase_design(n)->slot_count != FORT_SLOTS ? DESIGN_OUTDATED : DESIGN_READY;
}
/* Make the three designs of a group again when none of them is in use: each with the biggest hull that works. */
static void renew_design_group(uint16_t first)
{
  enum { GROUP = 3, BIG_HULL = 4, SMALL_HULL = 2, BIG_PARTS_CS_AT = 780 };
  if (starbase_design_in_use(first) || starbase_design_in_use(first + 1) || starbase_design_in_use(first + 2)) return;
  for (uint16_t k = 0; k < GROUP; k++) {
    for (uint16_t hull = BIG_HULL; hull >= SMALL_HULL; hull--) {
      uint8_t parts = *(uint8_t *)LIN(MK_FP(SEG_SEL(18), (uint16_t)(BIG_PARTS_CS_AT + hull)));
      if (CALL16(make_starbase_design, first + k, k + 1, parts, hull) != 0) break;
    }
  }
}

/* starbase_design_states: renew the starbase designs of a player of kind 4 and say which of them are due for replacement.
 * Tag: 18:0x4912 FUN_1088_4912, FAR CDECL (states: near pointer to ten bytes, DESIGN_*); no result.
 * Designs 1 to 3 are small; of the old ones only the most urgent keeps its state. Designs 4 to 6 and 7 to 9 are two groups: the older group is old,
 * or outdated after 30 turns. While the newest group has hulls below 4 and 3, designs 3 and 2 count as old. */
DECOMP(18, 0x4912, starbase_design_states, FAR_CDECL)
void starbase_design_states(uint16_t states_at)
{
  enum { SMALL_LAST = 3, GROUP_A = 4, GROUP_B = 7, OUTDATED_GROUP_AGE = 30, HULL_4 = 4, HULL_3 = 3 };
  FRAME_ENTER_REGS(14, 2);
  uint8_t *states = &NEAR_AT(uint8_t, states_at);
  states[0] = DESIGN_READY;
  for (uint16_t n = 1; n <= SMALL_LAST; n++) states[n] = renew_small_design(n);
  uint16_t urgent = 0;
  for (uint16_t n = 1; n <= SMALL_LAST; n++) {
    if (states[n] < DESIGN_OLD) continue;
    if (urgent == 0 || states[urgent] < states[n] ||
        (states[urgent] == states[n] && own_starbase_design(urgent)->turn_designed > own_starbase_design(n)->turn_designed))
      urgent = n;
  }
  for (uint16_t n = 1; n <= SMALL_LAST; n++)
    if (states[n] >= DESIGN_OLD && n != urgent) states[n] = DESIGN_READY;
  renew_design_group(GROUP_A);
  renew_design_group(GROUP_B);
  for (uint16_t n = GROUP_A; n < STARBASE_DESIGNS_PER_PLAYER; n++) states[n] = starbase_design_free(n) ? DESIGN_MISSING : DESIGN_READY;
  bool b_newer = own_starbase_design(GROUP_A)->turn_designed < own_starbase_design(GROUP_B)->turn_designed;
  uint16_t newer = b_newer ? GROUP_B : GROUP_A, older = b_newer ? GROUP_A : GROUP_B;
  uint16_t age = (uint16_t)(g_current_turn - own_starbase_design(older)->turn_designed);
  memset(states + older, age >= OUTDATED_GROUP_AGE ? DESIGN_OUTDATED : DESIGN_OLD, 3);
  int16_t hull = (int16_t)(uint16_t)(own_starbase_design(newer)->hull - HULL_STARBASE_FIRST);
  if (hull < HULL_4) states[3] = DESIGN_OLD;
  if (hull < HULL_3) states[2] = DESIGN_OLD;
  FRAME_LEAVE();
}

/* Is this planet worth a mineral packet: a foreign planet seen in the last two turns whose defenses are not strong, whose owner lives on planets, and
 * whose starbase (if any) will not catch it? */
static bool planet_is_packet_target(const struct Planet *planet)
{
  enum { DEFENSE_SHIFT = 12, STRONG_DEFENSES = 14, SMALL_POPULATION = 750 };
  if (planet->owner == OWNER_NONE || planet->owner == g_current_player || (uint16_t)(planet->turn + 2) < g_current_turn) return false;
  uint16_t estimate = planet->population_estimate_maybe;
  if (estimate >> DEFENSE_SHIFT >= STRONG_DEFENSES && (estimate & POPULATION_ESTIMATE_MASK) >= SMALL_POPULATION) return false;
  uint16_t row = (uint16_t)(DS_PLAYERS + (uint16_t)(planet->owner * sizeof(struct Player)));
  if (CALL16(race_attribute, row, RACE_ATTR_PRIMARY_TRAIT) == PRIMARY_TRAIT_ALTERNATE_REALITY) return false;
  return (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0 || CALL16(race_attribute, row, RACE_ATTR_PRIMARY_TRAIT) != PRIMARY_TRAIT_PACKET_PHYSICS;
}

enum { ROUTE_WARP_MASK = 0x3c00 }; /* Planet.route_target: the warp of the packets, less 4 */
/* queue_mineral_packet: now and then a rich planet with a mass driver of warp 10 or more throws minerals at an enemy planet.
 * Tag: 18:0x4cf4 FUN_1088_4cf4, FAR CDECL (planet: far pointer, the selected one with its queue open; minerals: near pointer to the
 * amounts it has); AX = 1 when packets were queued.
 * Not for players of kind 4 and of the two lowest levels, and only one turn in four. The packet is sent at warp 13 to a random target in range; the
 * range (a table by the number of drivers) is a square and three times as big for a planet with more than 12500 of a mineral on its surface. */
DECOMP(18, 0x4cf4, queue_mineral_packet, FAR_CDECL)
uint16_t queue_mineral_packet(uint32_t planet, uint16_t minerals)
{
  enum {
    FRAME = 36, TWO_DRIVERS_AT = -18, RANGES_CS_AT = 771, LEVEL_2 = 4, MIN_MINERALS = 3000, MIN_WARP = 10, MANY_MINERALS = 12500, PACKET_WARP = 13,
    ROUTE_WARP_BASE = 4, ROUTE_WARP_SHIFT = 10, EXTRA_GERMANIUM = 20000, EXTRA_PACKETS = 80, PACKET_COST = 200, PACKETS_MAX = 25
  };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t queued = 0;
  const struct Planet *thrower = FAR_AT(struct Planet, planet);
  uint16_t status = player_row(g_current_player)->status_flags;
  if (ai_kind(g_current_player) == PLAYER_AI_KIND_4 || queue_has(g_production_list, PROD_CLASS_PLANET, PROD_PACKET_IRONIUM, PROD_PACKET_MIXED)) goto done;
  if ((status & PLAYER_AI_LEVEL_MASK) <= LEVEL_2) goto done;
  const int32_ua *amounts = &NEAR_AT(int32_ua, minerals);
  if (add32(add32(amounts[1], amounts[2]), amounts[0]) <= MIN_MINERALS || (thrower->flags & PLANET_FLAG_HAS_STARBASE) == 0) goto done;
  if (CALLS(planet_mass_driver_warp, ARG32(planet), (uint16_t)(rt_bp + TWO_DRIVERS_AT)) < MIN_WARP || CALL16(random_below, 4) != 0) goto done;
  uint32_t place = planet_position(thrower->id);
  uint16_t rich = 0;
  while (rich < MINERAL_COUNT && (int32_t)thrower->surface_cargo[rich] <= MANY_MINERALS) rich++;
  int32_t range = *(int32_ua *)LIN(MK_FP(SEG_SEL(18), (uint16_t)(RANGES_CS_AT + BP_LOCAL(uint16_ua, TWO_DRIVERS_AT) * 4)));
  if (rich < MINERAL_COUNT) range *= 3;
  uint16_t targets = 0;
  const struct Planet *target = NULL;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *other = FAR_AT(struct Planet, known_planet_at(n));
    if (!planet_is_packet_target(other) || distance_squared_32(place, planet_position(other->id)) > range) continue;
    if (CALL16(random_below, ++targets) == 0) target = other;
  }
  if (target == NULL) goto done;
  g_cursor_what_word = (uint16_t)((g_cursor_what_word & ~(ROUTE_WARP_MASK | PLANET_ROUTE_TARGET_MASK)) | (PACKET_WARP - ROUTE_WARP_BASE) << ROUTE_WARP_SHIFT |
                                  ((target->id + 1) & PLANET_ROUTE_TARGET_MASK));
  CALL(planet_record_io, 0xffff, DS_CURSOR_PLANET);
  if (amounts[2] > EXTRA_GERMANIUM && CALL16(random_below, 3) != 0) CALL(queue_production, PROD_PACKET_IRONIUM + 2, EXTRA_PACKETS, PROD_CLASS_PLANET, QUEUE_END);
  if (amounts[0] > 3000 && amounts[1] > 4000 && amounts[2] > 3000) {
    CALL(queue_production, PROD_PACKET_MIXED, 30, PROD_CLASS_PLANET, QUEUE_END);
  } else if (amounts[0] > 1500 && amounts[1] > 2250 && amounts[2] > 1500) {
    CALL(queue_production, PROD_PACKET_MIXED, 15, PROD_CLASS_PLANET, QUEUE_END);
  } else {
    for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
      int32_t spare = sub32(amounts[mineral], mineral == CARGO_BORANIUM ? 2500 : 1250);
      if (spare <= 0) continue;
      int32_t packets = at_least_one(idiv32(spare, PACKET_COST));
      CALL(queue_production, PROD_PACKET_IRONIUM + mineral, (uint16_t)(packets > PACKETS_MAX ? PACKETS_MAX : packets), PROD_CLASS_PLANET, QUEUE_END);
    }
  }
  queued = 1;
done:
  FRAME_LEAVE();
  return queued;
}

/* newest_fort_design: the first slot of the family of forts that was designed last.
 * Tag: 18:0x50a0 FUN_1088_50a0, FAR CDECL (no arguments); AX = 6 or 1. */
DECOMP(18, 0x50a0, newest_fort_design, FAR_CDECL)
uint16_t newest_fort_design(void)
{
  enum { SECOND_FORT = SECOND_FAMILY + FORT_FAMILY };
  bool second = !starbase_design_free(SECOND_FORT) && own_starbase_design(SECOND_FORT)->turn_designed > own_starbase_design(FORT_FAMILY)->turn_designed;
  return second ? SECOND_FORT : FORT_FAMILY;
}

/* newest_station_design: the first slot of the family of stations that was designed last.
 * Tag: 18:0x50c8 FUN_1088_50c8, FAR CDECL (no arguments); AX = 5 or 0. */
DECOMP(18, 0x50c8, newest_station_design, FAR_CDECL)
uint16_t newest_station_design(void)
{
  bool second = !starbase_design_free(SECOND_FAMILY) && own_starbase_design(SECOND_FAMILY)->turn_designed > own_starbase_design(STATION_FAMILY)->turn_designed;
  return second ? SECOND_FAMILY : STATION_FAMILY;
}

static void queue_starbase(uint16_t design) { CALL(queue_production, design + STARBASE_DESIGN_BASE, 1, PROD_CLASS_STARBASE, QUEUE_END); }

enum { FIXED_GAME_ID = 0x8cef49 };
/* queue_first_starbases: build a starbase on the planets that should have one.
 * Tag: 18:0x50ee FUN_1088_50ee, FAR CDECL (choices: near buffer for the list of possible items, design); no result.
 * Not for players of kind 5. Kind 4 lets 21:0x2bf8 choose the planets and the design; the others take the freight hubs with 8000 colonists that have
 * no starbase and no worth noted. In one fixed game, and with bit 3 of DS:0x791, only in the first 30 turns. */
DECOMP(18, 0x50ee, queue_first_starbases, FAR_CDECL)
void queue_first_starbases(uint16_t choices, uint16_t design)
{
  enum { UI_B_BIT_3 = 8, LAST_TURN = 30, MIN_COLONISTS = 80, DESIGN_LAST = 9 };
  FRAME_ENTER_REGS(18, 2);
  uint16_t kind = ai_kind(g_current_player);
  bool early_only = (g_ui_flags_b_maybe & UI_B_BIT_3) != 0 || (g_game_id == FIXED_GAME_ID && kind == PLAYER_AI_KIND_1);
  if (kind == PLAYER_AI_KIND_5 || (early_only && g_current_turn > LAST_TURN)) goto done;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (planet->owner != g_current_player) continue;
    if (kind == PLAYER_AI_KIND_4) {
      design = CALL16(starbase_design_for_planet_maybe, ARG32(at));
      if (design == 0xffff) continue;
    } else {
      if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 && (planet->starbase & PLANET_STARBASE_DESIGN_MASK) <= DESIGN_LAST) continue;
      if ((int32_t)planet->surface_cargo[CARGO_COLONISTS] < MIN_COLONISTS || planet_info(planet->id)->own_worth != 0) continue;
      if (find_hub(planet->id) == freight_hubs()->count) continue;
    }
    CALL(select_object, OBJECT_PLANET, planet->id);
    CALL(production_open_queue, choices);
    bool queued = queue_has(g_production_list, PROD_CLASS_STARBASE, STARBASE_DESIGN_BASE, PROD_ITEM_MASK);
    if (!queued) queue_starbase(design);
    CALL(production_close_queue, !queued);
  }
done:
  FRAME_LEAVE();
}

/* The design a player of kind 5 should build next on a planet, or -1 for none: DS:0x5392 points to the states of the ten designs. */
static int16_t next_design_by_state(uint32_t planet)
{
  enum { SMALL_DESIGNS = 4, GROUP = 3, CAPACITY_MIN = 15 };
  uint16_t design = (uint16_t)(FAR_AT(struct Planet, planet)->starbase & PLANET_STARBASE_DESIGN_MASK);
  const uint8_t *states = &NEAR_AT(uint8_t, g_DAT_1110_5392);
  bool upgrade = states[design] == DESIGN_OUTDATED || (states[design] == DESIGN_OLD && CALLS(random_below, 100) < 10);
  if (!upgrade) {
    if (design >= SMALL_DESIGNS && design != 6 && design != 9 && CALLS(random_below, 100) < 8) return (int16_t)(design + 1);
    if (design >= SMALL_DESIGNS) return -1;
    int16_t percent = CALLS(planet_capacity_percent, ARG32(planet));
    if (percent <= CAPACITY_MIN || (int16_t)((percent - CAPACITY_MIN) * 6) <= CALLS(random_below, 100)) return -1;
  }
  uint16_t next = (uint16_t)(design + (design < SMALL_DESIGNS ? 1 : GROUP));
  if (design >= SMALL_DESIGNS) return (int16_t)(next >= STARBASE_DESIGNS_PER_PLAYER ? next - 2 * GROUP : next);
  while (next < 9 && NEAR_AT(uint8_t, (uint16_t)(g_DAT_1110_5392 + next)) != DESIGN_READY) next++;
  return (int16_t)next;
}
/* The design the other players should build next on a planet with a starbase, or -1: the next level of the newest family when the planet has 200 of
 * each mineral (6 percent), or the same level of the newest family (5 percent and more the longer that family exists). */
static int16_t next_design_by_family(const struct Planet *planet, uint16_t base)
{
  enum { PER_FAMILY = 5, MIN_MINERALS = 200, NEW_TURNS = 10, LONG_TURNS = 50 };
  uint16_t design = (uint16_t)(planet->starbase & PLANET_STARBASE_DESIGN_MASK), level = (uint16_t)(design % PER_FAMILY);
  bool fort = is_fort_slot(design);
  int16_t last_level = fort ? 2 : 4;
  if (fort) base = CALL16(newest_fort_design);
  if (design >= base && design <= (uint16_t)(last_level + base)) {
    if ((int16_t)level >= last_level || starbase_design_free(design + 2) || CALLS(random_below, 100) >= 6) return -1;
    for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++)
      if ((int32_t)planet->surface_cargo[mineral] < MIN_MINERALS) return -1;
    return (int16_t)(design + 2);
  }
  int16_t age = (int16_t)(uint16_t)(g_current_turn - own_starbase_design(base)->turn_designed - NEW_TURNS);
  if (age < 0) age = 0;
  else if (age < LONG_TURNS) age /= 2;
  if (CALLS(random_below, 100) >= (int16_t)(age + 5)) return -1;
  return (int16_t)(uint16_t)(level + base - (fort ? 1 : 0));
}

/* queue_starbase_upgrade: now and then put a better starbase in the open queue of a planet.
 * Tag: 18:0x52b6 FUN_1088_52b6, FAR CDECL (planet: far pointer, base: first slot of the newest family of stations); AX = 1 when it did.
 * Not while a starbase is queued. Players of kind 4 start at turn 40. */
DECOMP(18, 0x52b6, queue_starbase_upgrade, FAR_CDECL)
uint16_t queue_starbase_upgrade(uint32_t planet, uint16_t base)
{
  enum { KIND_4_FROM_TURN = 40 };
  FRAME_ENTER_REGS(12, 2);
  const struct Planet *p = FAR_AT(struct Planet, planet);
  bool has_starbase = (p->flags & PLANET_FLAG_HAS_STARBASE) != 0;
  uint16_t kind = ai_kind(g_current_player);
  int16_t next = -1;
  if (has_starbase && queue_has(g_production_list, PROD_CLASS_STARBASE, STARBASE_DESIGN_BASE, PROD_ITEM_MASK)) next = -1;
  else if (kind == PLAYER_AI_KIND_5) next = next_design_by_state(planet);
  else if (has_starbase && (kind != PLAYER_AI_KIND_4 || g_current_turn >= KIND_4_FROM_TURN)) next = next_design_by_family(p, base);
  if (next >= 0) queue_starbase((uint16_t)next);
  FRAME_LEAVE();
  return next >= 0;
}
