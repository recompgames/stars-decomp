/* Decompiled code segment 7 (NE segment 7, selector 0x0038).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by
 * tests/scenarios/test_seg07.c; Ghidra's pseudo-C in re/decomp/seg07 is only a reading aid.
 *
 * Segment 7 is the game's record access layer: lookups of planets and map objects by id, the
 * copies between the planet table and the working planet record, and (further on) the player
 * and fleet helpers. This part holds 7:0x0000 to 7:0x250a:
 *   7:0x0000  selection_planet_io: read the selected planet into a buffer when a planet is selected
 *   7:0x0092  planet_copy_with_queue: copy a planet record and its production queue into a buffer
 *   7:0x01a0  map_object_by_id: find a map object (mine field, packet, ...) by its id word
 *   7:0x01e4  planet_by_id: find a planet record of the planet table by its id
 *   7:0x0358  planet_record_io: read a planet record from, or write one back to, the planet table
 *   7:0x0526  fleet_slot_damage_points_maybe: the damage points of one design slot of a fleet
 *   7:0x0598  map_object_record_io: read a map object into a buffer, or write one back
 *   7:0x063e  select_at_place: select what is at a place of the map (a fleet, a planet, a packet)
 *   7:0x079e  ship_design_rating_maybe: a number that rates a ship design from its components
 *   7:0x09ae  refresh_design_ratings: store that rating in every used ship design of every player
 *   7:0x0a0e  design_shield_strength_maybe: the shield points of a ship design
 *   7:0x0af8  starbase_driver_item_maybe: the mass driver type fitted to a planet's starbase
 *   7:0x0b84  format_player_name: "the Name have" style text for a player, in the buffer DS:0x5866
 *   7:0x0d6a  fleet_group_combat_tally_maybe: sums of the electrical parts of a fleet and the fleets with it
 *   7:0x13f4  compare_fleets_by_position: qsort comparator of two fleets by their position dword
 *   7:0x1438  compare_position_with_fleet: the same for a position key against a fleet (bsearch)
 *   7:0x147a  selection_fleet_io: read the selected fleet into a buffer when a fleet is selected
 *   7:0x14a8  fleet_by_id: find a fleet record by its id (bisection over the fleet table)
 *   7:0x153e  fleet_record_io: read a fleet from, or write one back to, the fleet table
 *   7:0x168e  fleet_copy_with_waypoints: copy a fleet record and its waypoint list into a buffer
 *   7:0x1796  object_record_io: planet, fleet or map object record I/O by kind
 *   7:0x11d0  link_fleets_at_same_place: chain the fleets that are at the same position into rings
 *   7:0x17d2  nth_object_at_goto_place_maybe: the n-th fleet or packet at the position being gone to
 *   7:0x1902  map_object_description: the text of a map object (mine field, packet), in DS:0x5866
 *   7:0x1a70  fleet_description: the text "Owner Fleet name" / "Owner Design #n" of a fleet
 *   7:0x1bca  fleet_picture_code_maybe: the picture code (design slot, number, many types) of a fleet
 *   7:0x1c00  design_description: "Design name #n" of one of the current player's designs
 *   7:0x1cce  table_string_text: a string of the string-id table DS:0x29e8, plain or formatted
 *   7:0x1d36  fleet_index_of: the index of a fleet pointer in the fleet table
 *   7:0x1d70  delete_fleet: remove a fleet from the fleet table and free it
 *   7:0x1f2e  create_fleet: add a new fleet of a player (at a planet or in space) to the fleet table
 *   7:0x213c  duplicate_fleet: create a fleet with the settings and waypoints of a fleet record
 *   7:0x250a  split_fleet: split a fleet into one fleet per ship
 *   7:0x2230  merge_fleets: merge the fleets of a list into one fleet
 *   7:0x0262  fleet_decay_factors_maybe: the factors (1 - w * 0.001) ^ n for the ships of one design slot of a fleet (x87)
 * Part 2 (7:0x25ce to 7:0x4eca) follows in the same file, in the order of its task:
 *   7:0x28ea  distance_between_places: the distance of two map positions as a double in DS:0x18fc
 *   7:0x27e4  fleet_main_design_slot_maybe: the design slot with most ships of a fleet and the number of kinds
 *   7:0x3b60  design_cost_words_maybe: four words of a ship design copied out
 *   7:0x3ec2  scramble_char_maybe: a character code mapped to a small number
 *   7:0x2ffe  pack_count_with_exponent: a 32-bit count as a 13-bit mantissa and a 3-bit exponent
 *   7:0x3726  fleet_hull_term_total_maybe: a weighted total over the ship slots of a fleet
 *   7:0x4d22  design_usable_by_player_maybe: may the player use the hull and every part of a design
 *   7:0x4dcc  find_equal_design_maybe: the index of the player's design that equals a given design
 *   7:0x4eca  draw_position_marker: four or three black bars around a point, a cross-like marker
 *   7:0x3b9e  design_display_name: the name of a design, numbered when the player has several of that name
 *   7:0x3cd4  paint_star_field: random stars and sparks painted into a rectangle
 *   7:0x3ef4  check_registration_key: the check of a registration key
 *   7:0x411a  fleet_hull_class_test_maybe: does a fleet have ships of a hull class
 *   7:0x4c90  fleet_total_mass: the mass of the ships and the cargo of a fleet
 *
 * Names: Ghidra's are all generic (FUN_1030_<off>) and no function here has an export name, so the
 * C names describe what each function does (CONVENTIONS rule f); the old Ghidra name is kept in the
 * comment above each function.
 *
 * The functions mirror their original frames (CONVENTIONS rule d): FRAME_ENTER_REGS(n, pushes)
 * with n the ENTER size and one push for each PUSH SI / PUSH DI. Near calls inside the segment are
 * PUSH CS; CALL near, i.e. far calls with a 4-byte return address, so a callee that mirrors a frame
 * is reached through rt_call_far. Callees in other segments that are not decompiled yet: CALL_ORIG. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runtime/fp80.h"
#include "src/crt34.h"
#include "src/stars.h"

/* The working copy of a planet record, a struct Planet in DGROUP (the planet dialogs and the
 * turn generation edit it and write it back with 7:0x0358(-1, ...)). */
#define WORKING_PLANET_OFF 0x4c08
/* A Win16 RECT (four signed words). */
struct Rect16 {
  int16_t left, top, right, bottom;
};
/* The colour and divisor tables of the star field 7:0x3cd4 (the code segment's own data at 7:0x1b to
 * 7:0x8d): star kinds per area / divisor, and sparks (a square colour, a cross colour, a divisor). */
static const uint32_t star_divisor[5] = {0x6d60, 0x6d60, 0xf618, 0x17318, 0x11d28};
static const uint32_t star_color[5] = {0x7f7f7f, 0xffffff, 0xff, 0xff00, 0xff0000};
static const uint32_t spark_color_base[4] = {0x7f7f7f, 0x7f, 0x7f00, 0x7f0000};
static const uint32_t spark_color_cross[4] = {0xc0c0c0, 0xff, 0xff00, 0xff0000};
static const uint32_t spark_divisor[4] = {0x13880, 0x33450, 0x4baf0, 0x3f7a0};
/* Constants of the part 2 functions (7:0x25ce and on). */
enum {
  DS_DISTANCE_RESULT = 0x18fc,        /* the double 7:0x28ea leaves */
  DS_STR_CLOSE_PAREN = 0x0559,        /* ")" (7:0x3b9e) */
  STAR_SEED_LOW = 0x0011,             /* the generator seed words 8:0x0000 gets in 7:0x3cd4 */
  STAR_SEED_HIGH = 0x000b,
  HULL_WEIGHTED_DOWN_1 = 0x19,        /* hull words that count one ship less in 7:0x27e4 */
  HULL_WEIGHTED_DOWN_2 = 0x1a,
  DESIGN_COST_WORDS_AT = 0x2c,        /* ShipDesign bytes copied by 7:0x3b60 (inside unknown_2A) */
  DESIGN_COST_EXTRA_AT = 0x2a,
  CHAR_BIAS_OTHER = 0x16,             /* 7:0x3ec2 */
  CHAR_SMALL_LIMIT = 0x20,
  KEY_BASE = 0x24,                    /* 36 symbols: the registration key is a base 36 number (7:0x3ef4) */
  KEY_RANDOM_RANGE = 0x100,
  CHAR_XOR_KEY = 0x15,
  COUNT_MANTISSA_OVERFLOW_MASK = 0xe000, /* the bits 13 to 15 of the low word that 7:0x2ffe shifts out */
  HULL_RECORD_WORDS_AT = 0x36,        /* words of the hull table record 2:0x50a2 answers, read by 7:0x3726 */
  HULL_FIRST_STARBASE = 0x20,         /* hull words from here on are starbase hulls (7:0x4d22) */
  TECH_KIND_SHIP_HULL = 0x4000,       /* the kind words 2:0x50f8 is asked with for a hull */
  TECH_KIND_STARBASE_HULL = 0x400,
  DESIGN_FLAG_IN_USE_MAYBE = 0x80     /* ShipDesign.flags bit 7 (7:0x4dcc) */
};
/* The current fleet record, a struct Fleet in DGROUP (g_current_fleet_id is its first word). */
#define g_current_fleet_record 0x4b8c

/* The fleet table: DS:0xBA/0xBC is a far pointer to one far pointer per fleet (count g_fleet_count). */
static inline uint16_t fleet_table_off(void) { return (uint16_t)g_fleet_table; }
static inline uint16_t fleet_table_seg(void) { return (uint16_t)(g_fleet_table >> 16); }

/* typed_array_free / typed_array_alloc / typed_array_resize of segment 12 (they mirror a frame). */
static inline void queue_free(FARPTR queue)
{
  uint16_t args[2] = {FP_OFF(queue), FP_SEG(queue)};
  (void)rt_call_far((uint32_t)FN_typed_array_free, FAR_CDECL, args, 2);
}
static inline FARPTR queue_alloc(uint16_t capacity)
{
  uint16_t args[3] = {4, capacity, 0};
  return rt_call_far((uint32_t)FN_typed_array_alloc, FAR_CDECL, args, 3);
}
static inline FARPTR queue_resize(FARPTR queue, uint16_t capacity)
{
  uint16_t args[3] = {FP_OFF(queue), FP_SEG(queue), capacity};
  return rt_call_far((uint32_t)FN_typed_array_resize, FAR_CDECL, args, 3);
}

/* planet_by_id: 7:0x01e4 (Ghidra FUN_1030_01e4), 125 bytes. ENTER 0xa,0; PUSH DI; PUSH SI (a leaf).
 * FAR CDECL (id, signed word at [BP+6]); DX:AX = far pointer to the planet record with that id in
 * the planet table (DS:0xB6/0xB8, stride 0x38), or 0. An id outside 0 .. planet count in the game
 * (DS:0x7a) - 1 gives 0. When the table holds every planet (DS:0x4d96 == DS:0x7a) the planet is at
 * index id; otherwise the table is sorted by id and is searched by bisection. */
DECOMP(7, 0x01e4, planet_by_id, FAR_CDECL)
uint32_t planet_by_id(int16_t id)
{
  if (id < 0 || (int16_t)g_planet_count_in_game <= id) return 0;
  uint16_t table_seg = g_planet_table_segment_maybe;
  if (g_planet_count_in_game == g_planet_count)
    return MK_FP(table_seg, (uint16_t)((uint16_t)id * sizeof(struct Planet) + g_planet_table));
  int16_t below = -1, above = (int16_t)g_planet_count;
  if (above <= 0) return 0;
  do {
    int16_t mid = (int16_t)(above + below) >> 1; /* SAR of the 16-bit sum */
    uint16_t at = (uint16_t)((uint16_t)mid * sizeof(struct Planet) + g_planet_table);
    int16_t found = (int16_t)FAR_REC(struct Planet, table_seg, at)->id;
    if (found < id) {
      below = mid;
    } else {
      if (found <= id) return MK_FP(table_seg, at);
      above = mid;
    }
  } while ((int16_t)(below + 1) < above);
  return 0;
}

/* map_object_by_id: 7:0x01a0 (Ghidra FUN_1030_01a0), 68 bytes. ENTER 8,0; PUSH DI (a leaf).
 * FAR CDECL (id, word at [BP+6]); DX:AX = far pointer to the first map object (stride 0x12, array
 * DS:0x188e/0x1890, count DS:0x1892) whose id word equals id, or 0. The end of the array is the
 * 16-bit offset base + count * 0x12, and the walk only starts when it is above the base. */
DECOMP(7, 0x01a0, map_object_by_id, FAR_CDECL)
uint32_t map_object_by_id(uint16_t id)
{
  uint16_t seg = g_map_objects_segment_maybe; /* segment word of the far pointer DS:0x188e */
  uint16_t end = (uint16_t)(g_map_objects + (uint16_t)(g_map_object_count * sizeof(struct MapObject)));
  for (uint16_t at = g_map_objects; at < end; at = (uint16_t)(at + sizeof(struct MapObject)))
    if (FAR_REC(struct MapObject, seg, at)->id_kind == id) return MK_FP(seg, at);
  return 0;
}

/* map_object_record_io: 7:0x0598 (Ghidra FUN_1030_0598), 166 bytes. ENTER 4,0; PUSH DI; PUSH SI.
 * FAR CDECL (id, signed word at [BP+6]; buf, near pointer to an 0x12-byte map object record in DGROUP
 * at [BP+8]); AX = 1 when the map object exists, else 0 (also 0 when there are no map objects).
 * The map object twin of 7:0x0358: id >= 0 copies the object with that id into buf; id < 0 takes the
 * id from the first word of buf and writes buf over the object, after telling 9:0x6078 (before the
 * record changes) and followed by 31:0x61b0 when bit 3 of DS:0x791 is set and the current player is
 * 0. The frame local BP-4 is the far pointer to the record. */
DECOMP(7, 0x0598, map_object_record_io, FAR_CDECL)
uint16_t map_object_record_io(int16_t id, uint16_t buf)
{
  FRAME_ENTER_REGS(4, 2);
  if ((int16_t)g_map_object_count <= 0) {
    FRAME_LEAVE();
    return 0;
  }
  bool write = false;
  if (id < 0) {
    id = (int16_t)NEAR_AT(uint16_ua, buf);
    write = true;
  }
  uint32_t found = map_object_by_id((uint16_t)id);
  BP_LOCAL(uint32_ua, -4) = found;
  if (found != 0 && buf != 0) {
    struct MapObject *object = FAR_REC(struct MapObject, FP_SEG(found), FP_OFF(found));
    struct MapObject *buf_object = &NEAR_AT(struct MapObject, buf);
    if (write) {
      (void)rt_call_far(MK_FP(SEG_SEL(9), 0x6078), FAR_CDECL, (const uint16_t[]){FP_OFF(found), FP_SEG(found), buf}, 3);
      memcpy(object, buf_object, sizeof(struct MapObject));
      if ((g_ui_flags_b_maybe & 8) != 0 && g_current_player == 0)
        (void)rt_call_far(MK_FP(SEG_SEL(31), 0x61b0), FAR_CDECL, NULL, 0);
    } else {
      memcpy(buf_object, object, sizeof(struct MapObject));
    }
  }
  FRAME_LEAVE();
  return found != 0 ? 1 : 0;
}

/* fleet_slot_damage_points_maybe: 7:0x0526 (Ghidra FUN_1030_0526), 113 bytes. ENTER 4,0; PUSH DI; PUSH SI
 * (a leaf: nothing calls out, so no frame is mirrored). FAR CDECL (fleet, far pointer at [BP+6];
 * slot, design slot index at [BP+0xA]); DX:AX = a signed 32-bit amount.
 * The damage word of the slot (Fleet.damage[slot]) holds the percent of damaged ships (low 7 bits)
 * and the damage per damaged ship (the bits from 7 up). The amount is
 *   ((percent * design strength) low 16 bits / 10, signed) * (damage per ship) low 16 bits
 *   * (ships of the slot, signed word) / 5000 (signed 32-bit division),
 * where the design strength is ShipDesign.strength of the slot in the owner's design table
 * (DS:0xBE + 4 * owner). The slot is not range checked: the offsets wrap in 16 bits. */
DECOMP(7, 0x0526, fleet_slot_damage_points_maybe, FAR_CDECL)
uint32_t fleet_slot_damage_points_maybe(uint32_t fleet, uint16_t slot)
{
  uint16_t seg = FP_SEG(fleet), off = FP_OFF(fleet);
  uint16_t damage = *FAR_REC(uint16_ua, seg, off + offsetof(struct Fleet, damage) + (uint16_t)(slot * 2));
  uint16_t owner = FAR_REC(struct Fleet, seg, off)->owner;
  uint32_t designs = *(uint32_ua *)LINN((uint16_t)(DS_SHIP_DESIGNS + (uint16_t)(owner << 2)));
  uint16_t strength = *FAR_REC(uint16_ua, FP_SEG(designs),
                               FP_OFF(designs) + (uint16_t)((uint16_t)(slot * sizeof(struct ShipDesign)) + offsetof(struct ShipDesign, strength)));
  int16_t scaled = (int16_t)((uint16_t)((damage & FLEET_DAMAGE_PCT_MASK) * strength)) / 10;
  int16_t per_ship = (int16_t)(uint16_t)(scaled * (int32_t)(uint16_t)(damage >> FLEET_DAMAGE_SHIFT));
  int16_t ships = (int16_t)*FAR_REC(uint16_ua, seg, off + offsetof(struct Fleet, ship_count) + (uint16_t)(slot * 2));
  return (uint32_t)((int32_t)per_ship * ships / 5000);
}

/* planet_copy_with_queue: 7:0x0092 (Ghidra FUN_1030_0092), 270 bytes. ENTER 0xa,0; PUSH DI; PUSH SI.
 * FAR CDECL (src, far pointer at [BP+6]; dst, near pointer into DGROUP at [BP+0xA]); AX = 1.
 * Copies the planet record src to the record dst (0x38 bytes) but keeps dst's own production queue
 * pointer (+0x34): the queue of src is copied into the queue block of dst, which is freed when src
 * has none, allocated when dst has none (capacity byte +2 of src's block), and grown when src holds
 * more entries (+3) than dst's block has room for (+2). The frame locals are BP-6 = dst + 0x34,
 * BP-4 = dst's old queue pointer, BP-0xA/-8 = src + 0x34 as a far pointer. */
DECOMP(7, 0x0092, planet_copy_with_queue, FAR_CDECL)
uint16_t planet_copy_with_queue(uint32_t src, uint16_t dst)
{
  FRAME_ENTER_REGS(0xa, 2);
  struct Planet *dst_planet = &NEAR_AT(struct Planet, dst);
  const struct Planet *src_planet = FAR_REC(struct Planet, FP_SEG(src), FP_OFF(src));
  BP_LOCAL(uint16_ua, -6) = (uint16_t)(dst + offsetof(struct Planet, queue));
  BP_LOCAL(FARPTR, -4) = dst_planet->queue;
  memcpy(dst_planet, src_planet, sizeof(struct Planet));
  dst_planet->queue = BP_LOCAL(FARPTR, -4);
  BP_LOCAL(uint16_ua, -0xa) = (uint16_t)(FP_OFF(src) + offsetof(struct Planet, queue));
  BP_LOCAL(uint16_ua, -8) = FP_SEG(src);
  if (src_planet->queue == 0) {
    if (dst_planet->queue != 0) {
      queue_free(dst_planet->queue);
      dst_planet->queue = 0;
    }
    FRAME_LEAVE();
    return 1;
  }
  const struct ProdQueueHdr *src_queue = FAR_REC(struct ProdQueueHdr, FP_SEG(src_planet->queue), FP_OFF(src_planet->queue));
  if (dst_planet->queue == 0) {
    dst_planet->queue = queue_alloc(src_queue->capacity);
  } else {
    const struct ProdQueueHdr *dst_queue = FAR_REC(struct ProdQueueHdr, FP_SEG(dst_planet->queue), FP_OFF(dst_planet->queue));
    if (src_queue->count > dst_queue->capacity) dst_planet->queue = queue_resize(dst_planet->queue, src_queue->capacity);
  }
  src_queue = FAR_REC(struct ProdQueueHdr, FP_SEG(src_planet->queue), FP_OFF(src_planet->queue));
  struct ProdQueueHdr *dst_queue = FAR_REC(struct ProdQueueHdr, FP_SEG(dst_planet->queue), FP_OFF(dst_planet->queue));
  memcpy((uint8_t *)dst_queue + sizeof(struct ProdQueueHdr), (const uint8_t *)src_queue + sizeof(struct ProdQueueHdr),
         (uint16_t)((uint16_t)src_queue->count << 2));
  dst_queue->count = src_queue->count;
  FRAME_LEAVE();
  return 1;
}

/* planet_record_io: 7:0x0358 (Ghidra FUN_1030_0358), 461 bytes. ENTER 4,0; PUSH DI; PUSH SI.
 * FAR CDECL (id, signed word at [BP+6]; buf, near pointer to a 0x38-byte planet record in DGROUP at
 * [BP+8]); AX = 1 when the planet exists, else 0 (also 0 when the planet table is empty).
 * id >= 0: copy the planet with that id from the planet table into buf (the working planet
 * DS:0x4c08 goes through 7:0x0092, so its production queue block is kept and refilled).
 * id < 0: write buf back into the table: the planet id is the first word of buf (0xFFFF = nothing
 * to write: 9:0x5db4 is told so and the answer is 1). The table record gets the production queue of
 * buf (freed, allocated, grown or refilled like 7:0x0092 does the other way) and the first 0x34
 * bytes of buf; 32:0x5308 and 9:0x5db4 are told first (before the record changes), and 31:0x61b0
 * runs after the write when bit 3 of DS:0x791 is set and the current player is 0. */
DECOMP(7, 0x0358, planet_record_io, FAR_CDECL)
uint16_t planet_record_io(int16_t id, uint16_t buf)
{
  FRAME_ENTER_REGS(4, 2);
  bool write = false;
  if ((int16_t)g_planet_count <= 0) {
    FRAME_LEAVE();
    return 0;
  }
  if (id < 0) {
    id = (int16_t)NEAR_AT(uint16_ua, buf);
    if (id == -1) {
      uint16_t args[3] = {0, 0, buf};
      (void)rt_call_far(MK_FP(SEG_SEL(9), 0x5db4), FAR_CDECL, args, 3);
      FRAME_LEAVE();
      return 1;
    }
    write = true;
  }
  uint32_t found = planet_by_id(id);
  BP_LOCAL(uint32_ua, -4) = found;
  if (found != 0 && buf != 0) {
    struct Planet *table_planet = FAR_REC(struct Planet, FP_SEG(found), FP_OFF(found));
    struct Planet *buf_planet = &NEAR_AT(struct Planet, buf);
    if (!write) {
      if (buf == WORKING_PLANET_OFF) {
        uint16_t args[3] = {FP_OFF(found), FP_SEG(found), buf};
        (void)rt_call_far((uint32_t)FN_planet_copy_with_queue, FAR_CDECL, args, 3);
      } else {
        memcpy(buf_planet, table_planet, sizeof(struct Planet));
      }
    } else {
      (void)rt_call_far(MK_FP(SEG_SEL(32), 0x5308), FAR_CDECL, (const uint16_t[]){0, 0}, 2);
      (void)rt_call_far(MK_FP(SEG_SEL(9), 0x5db4), FAR_CDECL,
                        (const uint16_t[]){FP_OFF(found), FP_SEG(found), buf}, 3);
      if (table_planet->queue != buf_planet->queue) {
        bool resize = true;
        if (table_planet->queue == 0) {
          if (buf_planet->queue != 0) {
            const struct ProdQueueHdr *queue = FAR_REC(struct ProdQueueHdr, FP_SEG(buf_planet->queue), FP_OFF(buf_planet->queue));
            table_planet->queue = queue_alloc(queue->count);
          }
        } else if (buf_planet->queue == 0) {
          queue_free(table_planet->queue);
          table_planet->queue = 0;
          resize = false;
        }
        if (resize) {
          const struct ProdQueueHdr *src_queue = FAR_REC(struct ProdQueueHdr, FP_SEG(buf_planet->queue), FP_OFF(buf_planet->queue));
          const struct ProdQueueHdr *dst_queue = FAR_REC(struct ProdQueueHdr, FP_SEG(table_planet->queue), FP_OFF(table_planet->queue));
          if (dst_queue->capacity < src_queue->count)
            table_planet->queue = queue_resize(table_planet->queue, (uint16_t)(src_queue->count + 2));
          src_queue = FAR_REC(struct ProdQueueHdr, FP_SEG(buf_planet->queue), FP_OFF(buf_planet->queue));
          struct ProdQueueHdr *new_queue = FAR_REC(struct ProdQueueHdr, FP_SEG(table_planet->queue), FP_OFF(table_planet->queue));
          memcpy((uint8_t *)new_queue + sizeof(struct ProdQueueHdr), (const uint8_t *)src_queue + sizeof(struct ProdQueueHdr),
                 (uint16_t)((uint16_t)src_queue->count << 2));
          new_queue->count = src_queue->count;
        }
      }
      memcpy(table_planet, buf_planet, offsetof(struct Planet, queue));
      if ((g_ui_flags_b_maybe & 8) != 0 && g_current_player == 0)
        (void)rt_call_far(MK_FP(SEG_SEL(31), 0x61b0), FAR_CDECL, NULL, 0);
    }
  }
  FRAME_LEAVE();
  return found != 0 ? 1 : 0;
}

/* selection_planet_io: 7:0x0000 (Ghidra FUN_1030_0000), 27 bytes. PUSH BP; MOV BP,SP (no locals).
 * FAR CDECL (buf, near pointer to a planet record at [BP+6]); AX = 7:0x0358(selected planet, buf)
 * when the selection mode (DS:0x4b80) is 1 (a planet is selected), else 0. */
DECOMP(7, 0x0000, selection_planet_io, FAR_CDECL)
uint16_t selection_planet_io(uint16_t buf)
{
  FRAME_ENTER(0);
  uint16_t result = 0;
  if (g_selection_mode == 1)
    result = CALL16(planet_record_io, g_selected_planet, buf);
  FRAME_LEAVE();
  return result;
}

/* Window message of a key press (WM_CHAR) and the character 7:0x063e sends to the map window. */
enum { SELECT_PACKET_KEY = 0x76 };
/* The hit-test result 7:0x294e fills (BP-0x1e .. BP-0xe of 7:0x063e; struct NearestHit below): +0 the position,
 * +4 the kind of thing hit (8 = a map object), +0xc the waypoint number (preset to 0xFFFF), +0xe the number of the
 * map object (0xFFFF none). */
enum { HIT_KIND_MAP_OBJECT = 8, HIT_NONE = 0xffff };
#define MAPOBJ_KIND_PACKET 0x20

/* select_at_place: 7:0x063e (Ghidra FUN_1030_063e), 352 bytes. ENTER 0x22,0; PUSH SI. FAR CDECL (place,
 * near pointer to two words at [BP+6]); no result.
 * Selects what the player pointed at. The place is either the pair (word0, word1) = a map position
 * as a dword (x, y), or word0 = 0xFFFF and word1 = a planet index (a fleet id when its bit 15 is set:
 * then that fleet is selected at once through 10:0x26b2(0, id)); a planet index gives the position
 * from the planet position table DS:0x31ba. Then: the first fleet at that position that belongs to
 * the current player is selected (10:0x26b2(0, fleet id)); else the first planet at that position
 * (9:0x2ed8(0, planet index)); else 7:0x294e looks up what is drawn there, and when that is a
 * map object of kind 0x20 (a packet) with warp bits 0 the game redraws (11:0x62f2, 11:0x506c,
 * UpdateWindow, then WM_CHAR 'v' to the map window DS:0x150); otherwise the first fleet found at the
 * position (not the player's own) is selected, if there was one. Frame locals: BP-0xE the position
 * dword, BP-0xA the id of the first other fleet (0xFFFF none), BP-0x1E the hit-test result. */
DECOMP(7, 0x063e, select_at_place, FAR_CDECL)
void select_at_place(uint16_t place)
{
  FRAME_ENTER_REGS(0x22, 1);
  uint16_t word0 = NEAR_AT(uint16_ua, place);
  uint32_t position;
  if (word0 == 0xffff) {
    uint16_t word1 = NEAR_AT(uint16_ua, place + 2);
    if ((word1 & 0x8000) != 0) {
      (void)rt_call_far(MK_FP(SEG_SEL(10), 0x26b2), FAR_CDECL, (const uint16_t[]){0, (uint16_t)(word1 & 0x7fff)}, 2);
      FRAME_LEAVE();
      return;
    }
    uint16_t at = (uint16_t)(word1 << 2);
    position = (uint32_t)NEAR_AT(uint16_ua, at + DS_PLANET_XY) | ((uint32_t)NEAR_AT(uint16_ua, at + DS_PLANET_XY + 2) << 16);
  } else {
    position = (uint32_t)word0 | ((uint32_t)NEAR_AT(uint16_ua, place + 2) << 16);
  }
  BP_LOCAL(uint32_ua, -0xe) = position;
  uint16_t other_fleet = 0xffff;
  BP_LOCAL(uint16_ua, -0xa) = other_fleet;
  int16_t index = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint16_t table_seg = fleet_table_seg();
    uint16_t at = fleet_table_off();
    BP_LOCAL(uint16_ua, -6) = table_seg;
    do {
      uint16_t fleet_off = *FAR_REC(uint16_ua, table_seg, at);
      uint16_t fleet_seg = *FAR_REC(uint16_ua, table_seg, at + 2);
      if (fleet_seg == 0 && fleet_off == 0) break;
      BP_LOCAL(uint16_ua, -2) = fleet_seg;
      const struct Fleet *fleet = FAR_REC(struct Fleet, fleet_seg, fleet_off);
      if (fleet->xy == position) {
        if (fleet->owner == g_current_player) {
          (void)rt_call_far(MK_FP(SEG_SEL(10), 0x26b2), FAR_CDECL, (const uint16_t[]){0, fleet->id}, 2);
          FRAME_LEAVE();
          return;
        }
        if (other_fleet == 0xffff) {
          other_fleet = fleet->id;
          BP_LOCAL(uint16_ua, -0xa) = other_fleet;
        }
      }
      at = (uint16_t)(at + 4);
      index++;
    } while (index < (int16_t)g_fleet_count);
  }
  index = 0;
  if ((int16_t)g_planet_count_in_game > 0) {
    uint16_t at = DS_PLANET_XY;
    do {
      if (position == (uint32_t)NEAR_AT(uint16_ua, at) + ((uint32_t)NEAR_AT(uint16_ua, at + 2) << 16)) {
        (void)rt_call_far(MK_FP(SEG_SEL(9), 0x2ed8), FAR_CDECL, (const uint16_t[]){0, (uint16_t)index}, 2);
        FRAME_LEAVE();
        return;
      }
      at = (uint16_t)(at + 4);
      index++;
    } while (index < (int16_t)g_planet_count_in_game);
  }
  BP_LOCAL(uint16_ua, -0x12) = HIT_NONE;
  uint16_t hit = CALL16(find_nearest_object, (uint16_t)position, (uint16_t)(position >> 16), HIT_KIND_MAP_OBJECT, (uint16_t)(rt_bp - 0x1e));
  if (hit != 0 && BP_LOCAL(uint16_ua, -0x1a) == HIT_KIND_MAP_OBJECT && BP_LOCAL(uint16_ua, -0x10) != HIT_NONE) {
    uint16_t object_off = (uint16_t)((uint16_t)BP_LOCAL(uint16_ua, -0x10) * sizeof(struct MapObject) + g_map_objects);
    uint16_t object_seg = g_map_objects_segment_maybe;
    BP_LOCAL(uint16_ua, -0x22) = object_off;
    BP_LOCAL(uint16_ua, -0x20) = object_seg;
    const struct MapObject *object = FAR_REC(struct MapObject, object_seg, object_off);
    if (map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_PACKET &&
        (*((const uint8_t *)object + 7) & MAPOBJ_PACKET_WARP_MASK) == 0) {
      (void)rt_call_far(MK_FP(SEG_SEL(11), 0x62f2), FAR_CDECL, (const uint16_t[]){(uint16_t)(rt_bp - 0x1e), 1}, 2);
      (void)rt_call_far(MK_FP(SEG_SEL(11), 0x506c), FAR_CDECL,
                        (const uint16_t[]){BP_LOCAL(uint16_ua, -0x1e), BP_LOCAL(uint16_ua, -0x1c), 1}, 3);
      UpdateWindow(g_hwnd_map);
      (void)SendMessage(g_hwnd_map, WM_CHAR, SELECT_PACKET_KEY, 0);
      FRAME_LEAVE();
      return;
    }
  }
  if (other_fleet != 0xffff)
    (void)rt_call_far(MK_FP(SEG_SEL(10), 0x26b2), FAR_CDECL, (const uint16_t[]){0, other_fleet}, 2);
  FRAME_LEAVE();
}

/* Slot categories of a ship design (DesignSlot.category) that 7:0x079e rates, and the offsets of the
 * words it reads from the component's table record (the far pointer 2:0x50f8 stores in the request).
 * The record words have no proven meaning: +0x34 and +0x36 are factors of the category 0x10 and 0x20
 * terms, +0x36 + +0x38 is the category 0x40 term, +0x34 is a percentage for category 0x800, and bit 0
 * of the byte +0x3a divides the category 0x10 term by 3. */
enum {
  SLOT_CATEGORY_HULL_LIKE_MAYBE = 0x10,
  SLOT_CATEGORY_0X20_MAYBE = 0x20,
  SLOT_CATEGORY_0X40_MAYBE = 0x40,
  SLOT_CATEGORY_MODIFIER_MAYBE = 0x800,
  SLOT_CATEGORY_SHIELD_MAYBE = 0x04,  /* 7:0x0a0e */
  SLOT_CATEGORY_SPECIAL_MAYBE = 0x08, /* 7:0x0a0e: items 6 and 9 add 50 and 100 per part */
  SLOT_CATEGORY_DRIVER_MAYBE = 0x200, /* 7:0x0af8: items 0 to 6 */
  SPECIAL_ITEM_50 = 6,
  SPECIAL_ITEM_100 = 9,
  DRIVER_ITEMS = 7,
  PLAYER_TRAIT_SHIELDS_MAYBE = 13,    /* 28:0x2230(player row, 13): +40 percent in 7:0x0a0e */
  SLOT_ITEM_MODIFIER_FIRST = 0x0c, /* items 0x0c and 0x0d of category 0x800 scale the whole rating */
  SLOT_ITEM_MODIFIER_LAST = 0x0d,
  TECH_RECORD_WORD_34 = 0x34,
  TECH_RECORD_WORD_36 = 0x36,
  TECH_RECORD_WORD_38 = 0x38,
  TECH_RECORD_FLAGS_3A = 0x3a,
  SHIP_DESIGN_RATING_OFFSET = 0x87, /* the dword 7:0x09ae stores (ShipDesign padding in stars.h) */
  RATING_FACTOR_NEUTRAL = 1000,
  RATING_FACTOR_MAX = 0xff
};
static inline uint16_t tech_record_word(uint32_t record, uint16_t field)
{
  return *FAR_REC(uint16_ua, FP_SEG(record), FP_OFF(record) + field);
}

/* ship_design_rating_maybe: 7:0x079e (Ghidra FUN_1030_079e), 527 bytes. ENTER 0x26,0; PUSH DI; PUSH SI.
 * FAR CDECL (design, far pointer to a ShipDesign at [BP+6]); DX:AX = a signed 32-bit rating.
 * Walks the design's slots (ShipDesign.slots, slot_count of them); a slot with a non-zero count whose
 * item 2:0x50f8 accepts (its request is the slot's dword copied to BP-0x22, the table record pointer
 * comes back at BP-0x1e) adds to one of three sums by its category:
 *   0x10: (word34 + 3) * word36 * count / 4, divided by 3 more when bit 0 of byte 3a is set   -> sum A
 *   0x20: (word34 - 2) * word36 * count / 2                                                   -> sum B
 *   0x40: (word36 + word38) * count * 2 (16-bit)                                              -> sum C
 *   0x800 with item 0x0c or 0x0d: factor = factor * (word34 + 100) / 100, count times (starts at 1000)
 * Afterwards a factor other than 1000 is divided by 10, capped at 0xFF and A = factor * A / 100; then
 * 30:0x216e(0, 0, 0, design) gives a value v and A += (v - 4) * A / 10. The result is A + B + C. All
 * products wrap in 32 bits (the original's IMUL) and the divisions truncate toward zero. */
DECOMP(7, 0x079e, ship_design_rating_maybe, FAR_CDECL)
uint32_t ship_design_rating_maybe(uint32_t design)
{
  FRAME_ENTER_REGS(0x26, 2);
  uint16_t seg = FP_SEG(design), off = FP_OFF(design);
  uint32_t sum_a = 0, sum_b = 0, sum_c = 0;
  int32_t factor = RATING_FACTOR_NEUTRAL;
  const struct ShipDesign *ship = FAR_REC(struct ShipDesign, seg, off);
  if (ship->slot_count != 0) {
    uint16_t slot_at = (uint16_t)(off + offsetof(struct ShipDesign, slots));
    uint16_t done = 0;
    do {
      BP_LOCAL(struct DesignSlot, -0x22) = *FAR_REC(struct DesignSlot, seg, slot_at);
      uint8_t count = BP_LOCAL(struct DesignSlot, -0x22).count;
      if (count != 0 &&
          CALL16(check_item_usable, (uint16_t)(rt_bp - 0x22)) != 0) {
        struct DesignSlot slot = BP_LOCAL(struct DesignSlot, -0x22);
        uint32_t record = BP_LOCAL(uint32_ua, -0x1e);
        uint16_t word34 = tech_record_word(record, TECH_RECORD_WORD_34), word36 = tech_record_word(record, TECH_RECORD_WORD_36);
        if (slot.category == SLOT_CATEGORY_HULL_LIKE_MAYBE) {
          int32_t term = (int32_t)((uint32_t)((int32_t)(int16_t)(uint16_t)(word34 + 3) * (int16_t)word36) * count) / 4;
          if ((*FAR_REC(uint8_t, FP_SEG(record), FP_OFF(record) + TECH_RECORD_FLAGS_3A) & 1) != 0) term = term / 3;
          sum_a += (uint32_t)term;
        } else if (slot.category == SLOT_CATEGORY_0X20_MAYBE) {
          sum_b += (uint32_t)((int32_t)((uint32_t)((int32_t)(int16_t)(uint16_t)(word34 - 2) * (int16_t)word36) * count) / 2);
        } else if (slot.category == SLOT_CATEGORY_0X40_MAYBE) {
          uint16_t both = (uint16_t)(word36 + tech_record_word(record, TECH_RECORD_WORD_38));
          sum_c += (uint16_t)(2 * (uint16_t)(both * count));
        } else if (slot.category == SLOT_CATEGORY_MODIFIER_MAYBE && slot.item >= SLOT_ITEM_MODIFIER_FIRST &&
                   slot.item <= SLOT_ITEM_MODIFIER_LAST) {
          int32_t percent = (int32_t)(int16_t)word34 + 100;
          BP_LOCAL(uint16_ua, -0x1a) = slot_at;
          for (uint16_t left = count; left != 0; left--) factor = (int32_t)((uint32_t)percent * (uint32_t)factor) / 100;
        }
      }
      slot_at = (uint16_t)(slot_at + sizeof(struct DesignSlot));
      done++;
    } while ((int16_t)FAR_REC(struct ShipDesign, seg, off)->slot_count > (int16_t)done);
  }
  if (factor != RATING_FACTOR_NEUTRAL) {
    factor = factor / 10;
    if (factor > RATING_FACTOR_MAX) factor = RATING_FACTOR_MAX;
    sum_a = (uint32_t)((int32_t)((uint32_t)factor * sum_a) / 100);
  }
  uint16_t level = (uint16_t)CALL_ORIG(30, 0x216e, FAR_CDECL, 8, 0, 0, 0, 0, 0, 0, off, seg);
  int32_t adjust = (int32_t)(uint32_t)((uint32_t)(int32_t)(int16_t)(uint16_t)(level - 4) * sum_a) / 10;
  sum_a += (uint32_t)adjust;
  FRAME_LEAVE();
  return sum_a + sum_b + sum_c;
}

/* refresh_design_ratings: 7:0x09ae (Ghidra FUN_1030_09ae), 96 bytes. ENTER 0xa,0; PUSH DI; PUSH SI.
 * FAR CDECL, no arguments. For every player (DS:0x78 of them) that has a design table (DS:0xBE + 4 *
 * player, 16 designs of 0x8d bytes) stores 7:0x079e(design) in the dword at +0x87 of every design
 * whose byte +0x7c has bit 1 clear. Frame locals: BP-6 the player index, BP-0xA/-8 the design pointer. */
DECOMP(7, 0x09ae, refresh_design_ratings, FAR_CDECL)
void refresh_design_ratings(void)
{
  FRAME_ENTER_REGS(0xa, 2);
  int16_t player = 0;
  if ((int16_t)g_player_count > 0) {
    uint16_t table_at = DS_SHIP_DESIGNS;
    do {
      if (NEAR_AT(uint32_ua, table_at) != 0) {
        BP_LOCAL(uint16_ua, -6) = (uint16_t)player;
        for (uint16_t design_at = 0; (int16_t)design_at < (int16_t)(16 * sizeof(struct ShipDesign));
             design_at = (uint16_t)(design_at + sizeof(struct ShipDesign))) {
          uint32_t designs = NEAR_AT(uint32_ua, table_at);
          uint16_t design_off = (uint16_t)(FP_OFF(designs) + design_at);
          struct ShipDesign *design = FAR_REC(struct ShipDesign, FP_SEG(designs), design_off);
          if ((design->flags & 2) == 0) {
            BP_LOCAL(uint16_ua, -0xa) = design_off;
            BP_LOCAL(uint16_ua, -8) = FP_SEG(designs);
            uint32_t rating = CALL(ship_design_rating_maybe, design_off, FP_SEG(designs));
            design = FAR_REC(struct ShipDesign, BP_LOCAL(uint16_ua, -8), BP_LOCAL(uint16_ua, -0xa));
            *(uint16_ua *)((uint8_t *)design + SHIP_DESIGN_RATING_OFFSET) = (uint16_t)rating;
            *(uint16_ua *)((uint8_t *)design + SHIP_DESIGN_RATING_OFFSET + 2) = (uint16_t)(rating >> 16);
          }
        }
        player = (int16_t)BP_LOCAL(uint16_ua, -6);
      }
      table_at = (uint16_t)(table_at + 4);
      player++;
    } while (player < (int16_t)g_player_count);
  }
  FRAME_LEAVE();
}

/* design_shield_strength_maybe: 7:0x0a0e (Ghidra FUN_1030_0a0e), 234 bytes. ENTER 0x18,0; PUSH DI; PUSH SI.
 * FAR CDECL (design, far pointer to a ShipDesign at [BP+6]; player, player index at [BP+0xA]);
 * DX:AX = the strength (DX is 0). Name provisional: the component category 4 is taken for the shields,
 * 28:0x2230(player row, 13) for a trait that strengthens them by 40 percent.
 * Sums over the design's slots: category 4 (count != 0) adds count * word34 of the item's table record
 * (2:0x50f8 is called on a copy of the slot at BP-0x14 and leaves the record pointer at BP-0x10; the
 * answer of 2:0x50f8 is not used); category 8 adds 50 * count for item 6 (count != 0) and 100 * count
 * for item 9. Each term is a 16-bit product. When the player's trait 13 is set the sum grows by
 * sum * 2 / 5; a sum above 0xFFFF is 0xFFFF. */
DECOMP(7, 0x0a0e, design_shield_strength_maybe, FAR_CDECL)
uint32_t design_shield_strength_maybe(uint32_t design, uint16_t player)
{
  FRAME_ENTER_REGS(0x18, 2);
  uint16_t seg = FP_SEG(design), off = FP_OFF(design);
  uint32_t sum = 0;
  BP_LOCAL(uint16_ua, -0x18) = off;
  BP_LOCAL(uint16_ua, -0x16) = seg;
  uint16_t slot_at = (uint16_t)(off + offsetof(struct ShipDesign, slots));
  for (uint16_t left = FAR_REC(struct ShipDesign, seg, off)->slot_count; left != 0; left--) {
    struct DesignSlot slot = *FAR_REC(struct DesignSlot, seg, slot_at);
    if (slot.category == SLOT_CATEGORY_SHIELD_MAYBE && slot.count != 0) {
      BP_LOCAL(struct DesignSlot, -0x14) = slot;
      (void)CALL(check_item_usable, (uint16_t)(rt_bp - 0x14));
      uint32_t record = BP_LOCAL(uint32_ua, -0x10);
      sum += (uint16_t)(slot.count * tech_record_word(record, TECH_RECORD_WORD_34));
    } else if (slot.category == SLOT_CATEGORY_SPECIAL_MAYBE && slot.count != 0 && slot.item == SPECIAL_ITEM_50) {
      sum += (uint16_t)(50 * slot.count);
    } else if (slot.category == SLOT_CATEGORY_SPECIAL_MAYBE && slot.item == SPECIAL_ITEM_100) {
      sum += (uint16_t)(100 * slot.count);
    }
    slot_at = (uint16_t)(slot_at + sizeof(struct DesignSlot));
  }
  if (CALL16(race_has_trait, (uint16_t)((uint16_t)(player * sizeof(struct Player)) + DS_PLAYERS),
                          PLAYER_TRAIT_SHIELDS_MAYBE) != 0)
    sum += (uint32_t)((int32_t)(sum + sum) / 5);
  if ((sum >> 16) != 0) sum = 0xffff;
  FRAME_LEAVE();
  return (uint16_t)sum;
}

/* starbase_driver_item_maybe: 7:0x0af8 (Ghidra FUN_1030_0af8), 139 bytes. ENTER 0xc,0; PUSH DI; PUSH SI
 * (a leaf). FAR CDECL (planet, far pointer at [BP+6]); AX = the item index (0 to 6) of the first slot of
 * category 0x200 with a non-zero count in the starbase design of the planet, else 0xFFFF (also for a
 * null pointer and for a planet without starbase: bit 1 of Planet.flags). The starbase design is
 * number (low nibble of the byte Planet.starbase) in the owner's table DS:0x10c + 4 * owner. */
DECOMP(7, 0x0af8, starbase_driver_item_maybe, FAR_CDECL)
uint16_t starbase_driver_item_maybe(uint32_t planet)
{
  if (planet == 0) return 0xffff;
  const struct Planet *rec = FAR_REC(struct Planet, FP_SEG(planet), FP_OFF(planet));
  if ((rec->flags & 2) == 0) return 0xffff;
  uint16_t design_number = (uint8_t)(rec->starbase & 0xf);
  uint16_t table_at = (uint16_t)(rec->owner << 2);
  uint16_t off = *(uint16_t *)LINN((uint16_t)(table_at + DS_SB_DESIGNS));
  uint16_t seg = *(uint16_t *)LINN((uint16_t)(table_at + DS_SB_DESIGNS + 2));
  uint16_t design_off = (uint16_t)(off + (uint16_t)(design_number * sizeof(struct ShipDesign)));
  int16_t slots = FAR_REC(struct ShipDesign, seg, design_off)->slot_count;
  uint16_t slot_at = (uint16_t)(design_off + offsetof(struct ShipDesign, slots));
  for (int16_t i = 0; i < slots; i++) {
    const struct DesignSlot *slot = FAR_REC(struct DesignSlot, seg, slot_at);
    if (slot->category == SLOT_CATEGORY_DRIVER_MAYBE && slot->count != 0 && slot->item < DRIVER_ITEMS) return slot->item;
    slot_at = (uint16_t)(slot_at + sizeof(struct DesignSlot));
  }
  return 0xffff;
}

/* Text pieces of 7:0x0b84 in DGROUP (the game's literals). */
enum {
  DS_STR_THE = 0x0508,           /* "the " */
  DS_STR_NO_NAME = 0x050d,       /* "No Name" (8 bytes with the terminator) */
  DS_STR_PLURAL_S = 0x0515,      /* "s" */
  DS_STR_HAVE = 0x0517,          /* " have" */
  DS_STR_ARE = 0x051d,           /* " are" */
  DS_FMT_PLAYER_NUMBER = 0x0522, /* "Player %d" */
  DS_STR_POSSESSIVE = 0x052c,    /* "'s" */
  DS_STR_HAS = 0x052f,           /* " has" */
  DS_STR_IS = 0x0534,            /* " is" */
  DS_PLAYER_NAME_TEXT = 0x5866,  /* the result buffer of 7:0x0b84 (also used by other text functions) */
  PLAYER_NAME_BUFFER_BYTES = 0x32,
  VERB_PLURAL = 1,               /* the last argument of 7:0x0b84: 1 = have/has, 2 = are/is, else no verb */
  VERB_BE = 2
};
/* Appends the NUL-terminated DGROUP text at `text` to the string at `dst` (a host pointer). */
static uint16_t text_length(const uint8_t *text)
{
  uint16_t length = 0;
  while (text[length] != 0) length++;
  return length;
}
static bool same_text(const uint8_t *a, const uint8_t *b)
{
  while (*a == *b) {
    if (*a == 0) return true;
    a++;
    b++;
  }
  return false;
}
static void append_ds_text(uint8_t *dst, uint16_t text)
{
  const uint8_t *src = LINN(text);
  memcpy(dst + text_length(dst), src, (size_t)text_length(src) + 1);
}

/* format_player_name: 7:0x0b84 (Ghidra FUN_1030_0b84), 485 bytes. ENTER 0x32,0; PUSH DI; PUSH SI.
 * FAR CDECL (player, word at [BP+6]; capital, [BP+8]; plural, [BP+0xA]; with_article, [BP+0xC]; verb,
 * [BP+0xE]; row, near pointer to the player row at [BP+0x10], 0 = the row of `player`); AX = 0x5866,
 * the text is built in the local buffer BP-0x32 and copied to DS:0x5866.
 * A player with a name (Player.name, byte at +0x80, not empty): the text is "the " (a capital T when
 * `capital`) or nothing (`with_article` 0), then the plural name Player.plural_name when `plural` is
 * set and it is not empty, else the name; trailing spaces are cut and an empty result becomes "No Name";
 * when `plural` is set and there is no plural name, "s" is appended unless the text ends in "s" or
 * "se". Then " have" (verb 1) or " are" (verb 2).
 * A player without a name: "Player %d" (player + 1 through _wsprintf), then "'s" unless `plural`, then
 * " has" (verb 1) or " is" (verb 2). The frame buffer is the text under construction. */
DECOMP(7, 0x0b84, format_player_name, FAR_CDECL)
uint16_t format_player_name(int16_t player, uint16_t capital, uint16_t plural, uint16_t with_article, uint16_t verb, uint16_t row)
{
  FRAME_ENTER_REGS(0x32, 2);
#define NAME_BUFFER ((uint8_t *)LIN(MK_FP(rt_ss, (uint16_t)(rt_bp - PLAYER_NAME_BUFFER_BYTES))))
  if (row == 0) row = (uint16_t)((uint16_t)(player * sizeof(struct Player)) + DS_PLAYERS);
  if (NEAR_AT(struct Player, row).name[0] != 0) {
    if (with_article != 0) {
      memcpy(NAME_BUFFER, LINN(DS_STR_THE), 5);
      if (capital != 0) NAME_BUFFER[0] = 'T';
    } else {
      NAME_BUFFER[0] = 0;
    }
    uint16_t name_at = (uint16_t)(row + offsetof(struct Player, name));
    if (plural != 0 && NEAR_AT(struct Player, row).plural_name[0] != 0) name_at = (uint16_t)(row + offsetof(struct Player, plural_name));
    append_ds_text(NAME_BUFFER, name_at);
    uint8_t *last = NAME_BUFFER + text_length(NAME_BUFFER) - 1;
    while (*last == ' ' && last >= NAME_BUFFER) {
      *last = 0;
      last--;
    }
    if (last < NAME_BUFFER) memcpy(NAME_BUFFER, LINN(DS_STR_NO_NAME), 8);
    if (plural != 0 && NEAR_AT(struct Player, row).plural_name[0] == 0) {
      const uint8_t *end = NAME_BUFFER + text_length(NAME_BUFFER) - 1;
      if (*end != 's' && (*end != 'e' || end[-1] != 's')) append_ds_text(NAME_BUFFER, DS_STR_PLURAL_S);
    }
    if (verb == VERB_PLURAL) append_ds_text(NAME_BUFFER, DS_STR_HAVE);
    else if (verb == VERB_BE) append_ds_text(NAME_BUFFER, DS_STR_ARE);
  } else {
    uint16_t args_at = (uint16_t)(rt_sp - 2);
    *(uint16_ua *)LIN(MK_FP(rt_ss, args_at)) = (uint16_t)(player + 1);
    (void)_wsprintf(MK_FP(rt_ss, (uint16_t)(rt_bp - PLAYER_NAME_BUFFER_BYTES)), MK_FP(MEM_SEL_DGROUP, DS_FMT_PLAYER_NUMBER),
                    MK_FP(rt_ss, args_at));
    if (plural == 0) append_ds_text(NAME_BUFFER, DS_STR_POSSESSIVE);
    if (verb == VERB_PLURAL) append_ds_text(NAME_BUFFER, DS_STR_HAS);
    else if (verb == VERB_BE) append_ds_text(NAME_BUFFER, DS_STR_IS);
  }
  memcpy(LINN(DS_PLAYER_NAME_TEXT), NAME_BUFFER, text_length(NAME_BUFFER) + 1);
#undef NAME_BUFFER
  FRAME_LEAVE();
  return DS_PLAYER_NAME_TEXT;
}

/* Fleet fields and constants of 7:0x0d6a. */
enum {
  FLEET_FLAG_COUNTED_MAYBE = 0x10,   /* set on every fleet 7:0x0d6a visits (never cleared here) */
  FLEET_NEXT_AT_PLACE_OFFSET = 0x68, /* far pointer to the next fleet of the chain (inside Fleet.next) */
  SLOT_CATEGORY_ELECTRICAL_MAYBE = 0x40,
  SLOT_CATEGORY_0X10_ITEM_0X12 = 0x10,
  SLOT_ITEM_0X12 = 0x12,
  SLOT_CATEGORY_0X1000 = 0x1000,
  SLOT_ITEM_COUNTED_IN_E = 9,
  SLOT_ITEM_COUNTED_IN_B_MAX = 4,
  TALLY_CAP_PER_MILLE = 1000
};

/* fleet_group_combat_tally_maybe: 7:0x0d6a (Ghidra FUN_1030_0d6a), 1125 bytes; x87. ENTER 0x36,0; PUSH DI;
 * PUSH SI. FAR CDECL (fleet, far pointer at [BP+6]; out_a, out_b, out_c, out_d, out_e: near pointers to
 * dwords at [BP+0xA], [BP+0xC], [BP+0xE], [BP+0x10], [BP+0x12]; out_many: near pointer to a word at
 * [BP+0x14]); AX = 1 when any of the five sums is not zero, else 0.
 * Tallies the parts of the fleet and of the fleets that follow it in its chain (Fleet +0x68, only fleets
 * that are not empty, belong to the same owner and sit at the same place: Fleet +6 equal; the chain stops
 * at the first fleet that does not qualify and at the first fleet again), every one marked with
 * FLEET_FLAG_COUNTED_MAYBE. Per design slot of the owner's designs with ships (the signed word
 * Fleet.ship_count) and slot parts (count, a byte):
 *   category 0x40 (electrical parts in the pass-1 names, item index in the slot; 2:0x50f8 finds its table
 *     record, words +0x36 and +0x38): item 9: E += ships * count. Other items with count != 0: with the
 *     record word +0x38 zero the running factor is multiplied by (1 - w36 / 1000) once per part
 *     (ships * count times); else A += w36 * count * ships, D += w38 * count * ships and, for items 0 to
 *     4, B += 3 * count * ships;
 *   category 0x10 item 0x12: A += 20 n, D += 5 n, B += 3 n (n = ships * count);
 *   category 0x1000 item 1: B += 20 n.
 * out_c = ftol(1000 * (1 - factor) + 0.5), at most 1000 (the factor starts at 1.0 and goes through the
 * double [BP-0x26] after each design, as the original stores it); out_many = 1 when more than one fleet
 * was visited. All sums are 32-bit and wrap. Frame slots mirrored: the slot copy BP-0x30 and the table
 * record pointer BP-0x2C (written by 2:0x50f8), the current fleet [BP+6]/[BP+8]. */
DECOMP(7, 0x0d6a, fleet_group_combat_tally_maybe, FAR_CDECL)
uint16_t fleet_group_combat_tally_maybe(uint32_t fleet, uint16_t out_a, uint16_t out_b, uint16_t out_c, uint16_t out_d,
                                        uint16_t out_e, uint16_t out_many)
{
  FRAME_ENTER_REGS(0x36, 2);
  uint16_t first_off = FP_OFF(fleet), first_seg = FP_SEG(fleet);
  uint16_t owner = FAR_REC(struct Fleet, first_seg, first_off)->owner;
  int16_t visited = 0;
  Fp80 factor = fp80_from_i32(1);
  double saved_factor = 0;
  NEAR_AT(uint32_ua, out_e) = 0;
  NEAR_AT(uint32_ua, out_b) = 0;
  NEAR_AT(uint32_ua, out_d) = 0;
  NEAR_AT(uint32_ua, out_c) = 0;
  NEAR_AT(uint32_ua, out_a) = 0;
  uint16_t cur_off = first_off, cur_seg = first_seg;
  while (cur_seg != 0 || cur_off != 0) {
    struct Fleet *current = FAR_REC(struct Fleet, cur_seg, cur_off);
    current->flags |= FLEET_FLAG_COUNTED_MAYBE;
    BP_LOCAL(uint16_ua, 6) = cur_off;
    BP_LOCAL(uint16_ua, 8) = cur_seg;
    uint16_t ships_at = (uint16_t)(cur_off + offsetof(struct Fleet, ship_count));
    for (uint16_t design_at = 0; (int16_t)design_at < (int16_t)(16 * sizeof(struct ShipDesign));
         design_at = (uint16_t)(design_at + sizeof(struct ShipDesign)), ships_at = (uint16_t)(ships_at + 2)) {
      int16_t ships = (int16_t)*FAR_REC(uint16_ua, cur_seg, ships_at);
      if (ships <= 0) continue;
      uint16_t table_at = (uint16_t)((uint16_t)(owner << 2) + DS_SHIP_DESIGNS);
      uint32_t designs = NEAR_AT(uint32_ua, table_at);
      if (FAR_REC(struct ShipDesign, FP_SEG(designs), FP_OFF(designs) + design_at)->slot_count == 0) continue;
      saved_factor = fp80_to_f64(factor);
      uint16_t slot_off = 0;
      int16_t slot_index = 0;
      do {
        designs = NEAR_AT(uint32_ua, table_at);
        uint16_t slot_at = (uint16_t)(FP_OFF(designs) + offsetof(struct ShipDesign, slots) + slot_off + design_at);
        uint16_t slot_seg = FP_SEG(designs);
        uint16_t category = FAR_REC(struct DesignSlot, slot_seg, slot_at)->category;
        if (category == SLOT_CATEGORY_ELECTRICAL_MAYBE) {
          BP_LOCAL(struct DesignSlot, -0x30) = *FAR_REC(struct DesignSlot, slot_seg, slot_at);
          (void)CALL(check_item_usable, (uint16_t)(rt_bp - 0x30));
          uint8_t item = BP_LOCAL(struct DesignSlot, -0x30).item, count = BP_LOCAL(struct DesignSlot, -0x30).count;
          if (item == SLOT_ITEM_COUNTED_IN_E) {
            NEAR_AT(uint32_ua, out_e) += (uint32_t)ships * count;
          } else if (count != 0) {
            uint32_t record = BP_LOCAL(uint32_ua, -0x2c);
            int16_t word36 = (int16_t)tech_record_word(record, TECH_RECORD_WORD_36);
            int16_t word38 = (int16_t)tech_record_word(record, TECH_RECORD_WORD_38);
            if (word38 == 0) {
              int32_t parts = (int32_t)((uint32_t)ships * count);
              Fp80 per_part = fp80_add(fp80_mul(fp80_from_i16(word36), fp80_from_f64(-0.001)), fp80_from_f64(1.0));
              Fp80 running = fp80_from_f64(saved_factor);
              for (int32_t left = parts; left > 0; left--) running = fp80_mul(per_part, running);
              saved_factor = fp80_to_f64(running);
            } else {
              NEAR_AT(uint32_ua, out_a) += (uint32_t)((uint32_t)(int32_t)word36 * count * (uint32_t)(int32_t)ships);
              NEAR_AT(uint32_ua, out_d) += (uint32_t)((uint32_t)(int32_t)word38 * count * (uint32_t)(int32_t)ships);
              if (item <= SLOT_ITEM_COUNTED_IN_B_MAX) NEAR_AT(uint32_ua, out_b) += 3 * ((uint32_t)count * (uint32_t)(int32_t)ships);
            }
          }
        } else if (category == SLOT_CATEGORY_0X10_ITEM_0X12 && FAR_REC(struct DesignSlot, slot_seg, slot_at)->item == SLOT_ITEM_0X12) {
          BP_LOCAL(struct DesignSlot, -0x30) = *FAR_REC(struct DesignSlot, slot_seg, slot_at);
          uint32_t parts = (uint32_t)BP_LOCAL(struct DesignSlot, -0x30).count * (uint32_t)(int32_t)ships;
          NEAR_AT(uint32_ua, out_a) += parts * 20;
          NEAR_AT(uint32_ua, out_d) += parts * 5;
          NEAR_AT(uint32_ua, out_b) += parts * 3;
        } else if (category == SLOT_CATEGORY_0X1000 && FAR_REC(struct DesignSlot, slot_seg, slot_at)->item == 1) {
          BP_LOCAL(struct DesignSlot, -0x30) = *FAR_REC(struct DesignSlot, slot_seg, slot_at);
          NEAR_AT(uint32_ua, out_b) += (uint32_t)BP_LOCAL(struct DesignSlot, -0x30).count * (uint32_t)(int32_t)ships * 20;
        }
        slot_off = (uint16_t)(slot_off + sizeof(struct DesignSlot));
        slot_index++;
        designs = NEAR_AT(uint32_ua, table_at);
      } while ((int16_t)FAR_REC(struct ShipDesign, FP_SEG(designs), FP_OFF(designs) + design_at)->slot_count > slot_index);
      factor = fp80_from_f64(saved_factor);
    }
    visited++;
    uint32_t next = *FAR_REC(uint32_ua, cur_seg, (uint16_t)(cur_off + FLEET_NEXT_AT_PLACE_OFFSET));
    uint16_t next_off = FP_OFF(next), next_seg = FP_SEG(next);
    if (next_seg != 0 || next_off != 0) {
      saved_factor = fp80_to_f64(factor);
      for (;;) {
        const struct Fleet *candidate = FAR_REC(struct Fleet, next_seg, next_off);
        if ((candidate->flags & FLEET_FLAG_EMPTY) == 0 && candidate->owner == owner) break;
        uint32_t following = *FAR_REC(uint32_ua, next_seg, (uint16_t)(next_off + FLEET_NEXT_AT_PLACE_OFFSET));
        next_off = FP_OFF(following);
        next_seg = FP_SEG(following);
        if (next_seg == 0 && next_off == 0) break;
      }
    }
    if ((next_seg == 0 && next_off == 0) || (next_off == first_off && next_seg == first_seg) ||
        FAR_REC(struct Fleet, next_seg, next_off)->planet_id != FAR_REC(struct Fleet, cur_seg, cur_off)->planet_id) {
      next_off = 0;
      next_seg = 0;
    }
    cur_off = next_off;
    cur_seg = next_seg;
  }
  Fp80 scaled = fp80_add(fp80_add(fp80_mul(factor, fp80_from_f64(-1000.0)), fp80_from_f64(1000.0)), fp80_from_f64(0.5));
  uint32_t per_mille = (uint32_t)fp80_to_i32_ftol(scaled);
  NEAR_AT(uint32_ua, out_c) = per_mille;
  if ((int16_t)(per_mille >> 16) >= 0 && ((int16_t)(per_mille >> 16) > 0 || (uint16_t)per_mille >= TALLY_CAP_PER_MILLE))
    NEAR_AT(uint32_ua, out_c) = TALLY_CAP_PER_MILLE;
  NEAR_AT(uint16_ua, out_many) = visited > 1 ? 1 : 0;
  uint16_t any = NEAR_AT(uint32_ua, out_a) != 0 || NEAR_AT(uint32_ua, out_b) != 0 || NEAR_AT(uint32_ua, out_c) != 0 ||
                 NEAR_AT(uint32_ua, out_d) != 0 || NEAR_AT(uint32_ua, out_e) != 0;
  FRAME_LEAVE();
  return any;
}

/* compare_fleets_by_position: 7:0x13f4 (Ghidra FUN_1030_13f4), 68 bytes. ENTER 4,0; PUSH DI; PUSH SI (a leaf).
 * FAR CDECL (a, b: near pointers to far pointers to fleets, at [BP+6] and [BP+8]); AX = -1, 0 or 1: the
 * sign of the 32-bit difference of the position dwords (Fleet.xy) of the two fleets. */
DECOMP(7, 0x13f4, compare_fleets_by_position, FAR_CDECL)
uint16_t compare_fleets_by_position(uint16_t a, uint16_t b)
{
  uint32_t fleet_a = NEAR_AT(uint32_ua, a), fleet_b = NEAR_AT(uint32_ua, b);
  int32_t difference = (int32_t)(FAR_REC(struct Fleet, FP_SEG(fleet_a), FP_OFF(fleet_a))->xy -
                                 FAR_REC(struct Fleet, FP_SEG(fleet_b), FP_OFF(fleet_b))->xy);
  return difference < 0 ? 0xffff : difference != 0 ? 1 : 0;
}

/* compare_position_with_fleet: 7:0x1438 (Ghidra FUN_1030_1438), 65 bytes. ENTER 4,0; PUSH DI (a leaf).
 * FAR CDECL (key, near pointer to a position dword at [BP+6]; fleet, near pointer to a far pointer to a
 * fleet at [BP+8]); AX = -1, 0 or 1: the sign of key - Fleet.xy as a 32-bit difference. */
DECOMP(7, 0x1438, compare_position_with_fleet, FAR_CDECL)
uint16_t compare_position_with_fleet(uint16_t key, uint16_t fleet)
{
  uint32_t fleet_ptr = NEAR_AT(uint32_ua, fleet);
  int32_t difference = (int32_t)(NEAR_AT(uint32_ua, key) - FAR_REC(struct Fleet, FP_SEG(fleet_ptr), FP_OFF(fleet_ptr))->xy);
  return difference < 0 ? 0xffff : difference != 0 ? 1 : 0;
}

enum { FLEET_ID_MASK = 0x1fff, FLEET_ID_PLAYER_MASK = 0x1e00, FLEET_ID_PLAYER_SHIFT = 9 };
/* fleet_by_id: 7:0x14a8 (Ghidra FUN_1030_14a8), 149 bytes. ENTER 0xa,0; PUSH DI; PUSH SI (a leaf).
 * FAR CDECL (id, word at [BP+6]); DX:AX = far pointer to the fleet record with that id, or 0. Bits 9 to
 * 12 of the argument are a player index and bits 13 to 15 are ignored (the original clears them in the
 * argument slot itself, FLEET_ID_MASK keeps the low 13 bits). The fleet table (DS:0xBA/0xBC, a far
 * pointer per fleet, sorted by id; count DS:0x553A) is searched by bisection between the first fleet of
 * that player (the sum of the fleet counts of the players below it, Player.fleet_and_sb_counts & 0xfff,
 * minus one) and the fleet count. */
DECOMP(7, 0x14a8, fleet_by_id, FAR_CDECL)
uint32_t fleet_by_id(uint16_t id)
{
  uint16_t players_below = (uint16_t)((id & FLEET_ID_PLAYER_MASK) >> FLEET_ID_PLAYER_SHIFT);
  id &= FLEET_ID_MASK;
  int16_t first = 0;
  for (uint16_t player = 0; (int16_t)players_below > 0 && player < players_below; player++)
    first = (int16_t)(first + (NEAR_AT(struct Player, DS_PLAYERS + (uint16_t)(player * sizeof(struct Player))).fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK));
  int16_t below = (int16_t)(first - 1), above = (int16_t)g_fleet_count;
  if ((int16_t)(below + 1) >= above) return 0;
  do {
    int16_t mid = (int16_t)(above + below) >> 1;
    uint32_t fleet = *FAR_REC(uint32_ua, fleet_table_seg(), (uint16_t)(mid * 4 + fleet_table_off()));
    int16_t found = (int16_t)FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->id;
    if (found < (int16_t)id) {
      below = mid;
    } else {
      if (found <= (int16_t)id) return fleet;
      above = mid;
    }
  } while ((int16_t)(below + 1) < above);
  return 0;
}

/* The capacity (byte +2) and the count (byte +3) of a typed array block such as a waypoint list. */
static inline uint8_t block_capacity(uint32_t block) { return *FAR_REC(uint8_t, FP_SEG(block), FP_OFF(block) + 2); }
static inline uint8_t block_count(uint32_t block) { return *FAR_REC(uint8_t, FP_SEG(block), FP_OFF(block) + 3); }

/* fleet_copy_with_waypoints: 7:0x168e (Ghidra FUN_1030_168e), 263 bytes. ENTER 0xa,0; PUSH DI; PUSH SI.
 * FAR CDECL (src, far pointer at [BP+6]; dst, near pointer into DGROUP at [BP+0xA]); AX = 1.
 * The fleet twin of 7:0x0092: copies the 0x7c-byte fleet record, but the waypoint list (Fleet.waypoints,
 * entries of 0x12 bytes behind a 4-byte header, capacity byte +2, count byte +3) of the destination
 * keeps its own block: freed when the source has none (the destination then points at nothing),
 * allocated (12:0x0568(0x12, capacity, 0)) when the destination had none, grown (12:0x0528) when the
 * source count exceeds its capacity, then refilled. Frame: BP-6 = dst + 0x64, BP-4 = the destination's
 * old list pointer, BP-0xA/-8 = src + 0x64. */
DECOMP(7, 0x168e, fleet_copy_with_waypoints, FAR_CDECL)
uint16_t fleet_copy_with_waypoints(uint32_t src, uint16_t dst)
{
  FRAME_ENTER_REGS(0xa, 2);
  struct Fleet *dst_fleet = &NEAR_AT(struct Fleet, dst);
  const struct Fleet *src_fleet = FAR_REC(struct Fleet, FP_SEG(src), FP_OFF(src));
  BP_LOCAL(uint16_ua, -6) = (uint16_t)(dst + offsetof(struct Fleet, waypoints));
  BP_LOCAL(FARPTR, -4) = dst_fleet->waypoints;
  memcpy(dst_fleet, src_fleet, sizeof(struct Fleet));
  BP_LOCAL(uint16_ua, -0xa) = (uint16_t)(FP_OFF(src) + offsetof(struct Fleet, waypoints));
  BP_LOCAL(uint16_ua, -8) = FP_SEG(src);
  if (src_fleet->waypoints == 0) {
    if (BP_LOCAL(FARPTR, -4) != 0) {
      uint16_t args[2] = {FP_OFF(BP_LOCAL(FARPTR, -4)), FP_SEG(BP_LOCAL(FARPTR, -4))};
      (void)rt_call_far((uint32_t)FN_typed_array_free, FAR_CDECL, args, 2);
    }
    FRAME_LEAVE();
    return 1;
  }
  dst_fleet->waypoints = BP_LOCAL(FARPTR, -4);
  if (dst_fleet->waypoints == 0) {
    uint16_t args[3] = {sizeof(struct Waypoint), block_capacity(src_fleet->waypoints), 0};
    dst_fleet->waypoints = rt_call_far((uint32_t)FN_typed_array_alloc, FAR_CDECL, args, 3);
  } else if (block_count(src_fleet->waypoints) > block_capacity(dst_fleet->waypoints)) {
    uint16_t args[3] = {FP_OFF(dst_fleet->waypoints), FP_SEG(dst_fleet->waypoints), block_capacity(src_fleet->waypoints)};
    dst_fleet->waypoints = rt_call_far((uint32_t)FN_typed_array_resize, FAR_CDECL, args, 3);
  }
  uint32_t from = src_fleet->waypoints, to = dst_fleet->waypoints;
  memcpy(FAR_REC(uint8_t, FP_SEG(to), FP_OFF(to) + 4), FAR_REC(uint8_t, FP_SEG(from), FP_OFF(from) + 4),
         (uint16_t)(block_count(from) * sizeof(struct Waypoint)));
  *FAR_REC(uint8_t, FP_SEG(to), FP_OFF(to) + 3) = block_count(from);
  FRAME_LEAVE();
  return 1;
}

/* fleet_record_io: 7:0x153e (Ghidra FUN_1030_153e), 336 bytes. ENTER 4,0; PUSH DI; PUSH SI.
 * FAR CDECL (id, signed word at [BP+6]; buf, near pointer to a 0x7c-byte fleet record in DGROUP at
 * [BP+8]); AX = 1 when the fleet exists, else 0 (also 0 when there are no fleets).
 * The fleet twin of 7:0x0358. id >= 0 copies the fleet with that id into buf (the current fleet record
 * DS:0x4b8c goes through 7:0x168e, which keeps its waypoint list block). id < 0 takes the id from the
 * first word of buf and writes buf back: 32:0x5308(1) and 9:0x59d2(fleet, buf) are called first; when
 * the waypoint list pointers differ the fleet's list is grown (12:0x0528 to waypoint_count + 3) if its
 * capacity is below buf's waypoint_count and filled from buf's list (count * 0x12 bytes), the first 0x64
 * bytes of buf are copied over the fleet and 31:0x61b0 runs when bit 3 of DS:0x791 is set and the
 * current player is 0. The fleet's list pointer is assumed non-null (as the original does). */
DECOMP(7, 0x153e, fleet_record_io, FAR_CDECL)
uint16_t fleet_record_io(int16_t id, uint16_t buf)
{
  FRAME_ENTER_REGS(4, 2);
  bool write = false;
  if ((int16_t)g_fleet_count <= 0) {
    FRAME_LEAVE();
    return 0;
  }
  if (id < 0) {
    id = (int16_t)NEAR_AT(uint16_ua, buf);
    write = true;
  }
  uint32_t found = fleet_by_id((uint16_t)id);
  BP_LOCAL(uint32_ua, -4) = found;
  if (found != 0 && buf != 0) {
    struct Fleet *fleet = FAR_REC(struct Fleet, FP_SEG(found), FP_OFF(found));
    struct Fleet *buf_fleet = &NEAR_AT(struct Fleet, buf);
    if (!write) {
      if (buf == g_current_fleet_record) {
        (void)CALL(fleet_copy_with_waypoints, FP_OFF(found), FP_SEG(found), buf);
      } else {
        memcpy(buf_fleet, fleet, sizeof(struct Fleet));
      }
    } else {
      (void)rt_call_far(MK_FP(SEG_SEL(32), 0x5308), FAR_CDECL, (const uint16_t[]){1, 0}, 2);
      (void)rt_call_far(MK_FP(SEG_SEL(9), 0x59d2), FAR_CDECL, (const uint16_t[]){FP_OFF(found), FP_SEG(found), buf}, 3);
      if (fleet->waypoints != buf_fleet->waypoints) {
        if ((int16_t)block_capacity(fleet->waypoints) < (int16_t)buf_fleet->waypoint_count) {
          uint16_t args[3] = {FP_OFF(fleet->waypoints), FP_SEG(fleet->waypoints), (uint16_t)(buf_fleet->waypoint_count + 3)};
          fleet->waypoints = rt_call_far((uint32_t)FN_typed_array_resize, FAR_CDECL, args, 3);
        }
        uint32_t from = buf_fleet->waypoints, to = fleet->waypoints;
        memcpy(FAR_REC(uint8_t, FP_SEG(to), FP_OFF(to) + 4), FAR_REC(uint8_t, FP_SEG(from), FP_OFF(from) + 4),
               (uint16_t)(block_count(from) * sizeof(struct Waypoint)));
        *FAR_REC(uint8_t, FP_SEG(to), FP_OFF(to) + 3) = block_count(from);
      }
      memcpy(fleet, buf_fleet, offsetof(struct Fleet, waypoints));
      if ((g_ui_flags_b_maybe & 8) != 0 && g_current_player == 0)
        (void)rt_call_far(MK_FP(SEG_SEL(31), 0x61b0), FAR_CDECL, NULL, 0);
    }
  }
  FRAME_LEAVE();
  return found != 0 ? 1 : 0;
}

/* selection_fleet_io: 7:0x147a (Ghidra FUN_1030_147a), 46 bytes. PUSH BP; MOV BP,SP; PUSH SI.
 * FAR CDECL (buf, near pointer to a fleet record at [BP+6]); AX = 7:0x153e(id of the selected fleet, buf)
 * when the selection mode (DS:0x4b80) is 2 (a fleet is selected), else 0. The selected fleet is entry
 * DS:0x4b86 of the fleet table. */
DECOMP(7, 0x147a, selection_fleet_io, FAR_CDECL)
uint16_t selection_fleet_io(uint16_t buf)
{
  FRAME_ENTER_REGS(0, 1);
  uint16_t result = 0;
  if (g_selection_mode == 2) {
    uint32_t fleet = *FAR_REC(uint32_ua, fleet_table_seg(), (uint16_t)((uint16_t)(g_selected_fleet << 2) + fleet_table_off()));
    uint16_t id = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->id;
    result = CALL16(fleet_record_io, id, buf);
  }
  FRAME_LEAVE();
  return result;
}

/* object_record_io: 7:0x1796 (Ghidra FUN_1030_1796), 60 bytes. PUSH BP; MOV BP,SP; PUSH SI.
 * FAR CDECL (kind at [BP+6]; id at [BP+8]; buf, near pointer at [BP+0xA]); AX = the answer of the record
 * function of the kind: 2 = fleet (7:0x153e), 1 = planet (7:0x0358), anything else = map object
 * (7:0x0598), each called with (id, buf). */
DECOMP(7, 0x1796, object_record_io, FAR_CDECL)
uint16_t object_record_io(uint16_t kind, uint16_t id, uint16_t buf)
{
  FRAME_ENTER_REGS(0, 1);
  uint16_t off = kind == 2 ? 0x153e : kind == 1 ? 0x0358 : 0x0598;
  uint16_t result = (uint16_t)rt_call_far(MK_FP(SEG_SEL(7), off), FAR_CDECL, (const uint16_t[]){id, buf}, 2);
  FRAME_LEAVE();
  return result;
}

enum { FLEET_FLAG_RING_MAYBE = 0x08, FLEET_PLACE_ARRAY_MAX = 63, FLEET_PLACE_ARRAY_BP = -0x112, FLEET_PLACE_KEY_BP = -0x16 };
#define FLEET_PLACE(k) BP_LOCAL(uint32_ua, (FLEET_PLACE_ARRAY_BP + 4 * (k)))
/* link_fleets_at_same_place: 7:0x11d0 (Ghidra FUN_1030_11d0), 547 bytes. ENTER 0x114,0; PUSH DI; PUSH SI.
 * FAR CDECL, no arguments, no result. Rebuilds the "fleets at the same place" rings (Fleet +0x68, a far
 * pointer to the next fleet; a fleet alone points at itself). First every fleet of the table (DS:0xBA,
 * count DS:0x553A; the walk stops at a null entry) gets next = 0 and Fleet.flags bit 3 cleared. Then
 * every fleet that is not empty (flags bit 2) and not yet linked is looked up among up to 63 "places"
 * kept in the frame array BP-0x112 (one far pointer per distinct position, the first fleet found
 * there): a fleet whose position equals a place's is inserted after that place's fleet in its ring;
 * otherwise it starts a ring of its own and becomes a new place, inserted at the index of the first
 * place whose position (a signed 32-bit compare) is not below its own (at the end when it is above all;
 * the array is moved up with 34:0x05be). When the 63rd place is added the fleets after
 * the current one that are not empty and not linked are looked up with 34:0x0606 (a bsearch over the
 * place array with the comparator 7:0x1438) and linked into the ring of the place they match; then the
 * place array is emptied. Finally bit 2 of DS:0x795 is set. The position key of that search is the
 * frame dword BP-0x16. */
DECOMP(7, 0x11d0, link_fleets_at_same_place, FAR_CDECL)
void link_fleets_at_same_place(void)
{
  FRAME_ENTER_REGS(0x114, 2);
  int16_t index = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint16_t at = 0;
    do {
      uint32_t fleet = *FAR_REC(uint32_ua, fleet_table_seg(), (uint16_t)(fleet_table_off() + at));
      if (fleet == 0) break;
      struct Fleet *record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
      *(uint32_ua *)((uint8_t *)record + FLEET_NEXT_AT_PLACE_OFFSET) = 0;
      record->flags &= (uint8_t)~FLEET_FLAG_RING_MAYBE;
      at = (uint16_t)(at + 4);
      index++;
    } while (index < (int16_t)g_fleet_count);
  }
  int16_t places = 0;
  index = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint16_t at = 0;
    do {
      uint32_t fleet = *FAR_REC(uint32_ua, fleet_table_seg(), (uint16_t)(fleet_table_off() + at));
      uint16_t seg = FP_SEG(fleet), off = FP_OFF(fleet);
      const struct Fleet *record = FAR_REC(struct Fleet, seg, off);
      if ((record->flags & FLEET_FLAG_EMPTY) == 0 && *(uint32_ua *)((const uint8_t *)record + FLEET_NEXT_AT_PLACE_OFFSET) == 0) {
        int16_t slot = 0;
        if (places > 0) {
          bool placed = false;
          for (int16_t k = 0; k < places; k++) {
            uint32_t place = FLEET_PLACE(k);
            const struct Fleet *other = FAR_REC(struct Fleet, FP_SEG(place), FP_OFF(place));
            if ((int32_t)record->xy <= (int32_t)other->xy) {
              slot = k;
              if (other->xy == record->xy) {
                uint32_t following = *(uint32_ua *)((const uint8_t *)other + FLEET_NEXT_AT_PLACE_OFFSET);
                *(uint32_ua *)((uint8_t *)FAR_REC(struct Fleet, seg, off) + FLEET_NEXT_AT_PLACE_OFFSET) = following;
                *(uint32_ua *)((uint8_t *)FAR_REC(struct Fleet, FP_SEG(place), FP_OFF(place)) + FLEET_NEXT_AT_PLACE_OFFSET) = fleet;
                slot = -1;
              }
              placed = true;
              break;
            }
          }
          if (!placed) slot = places;
        }
        if (slot != -1) {
          *(uint32_ua *)((uint8_t *)FAR_REC(struct Fleet, seg, off) + FLEET_NEXT_AT_PLACE_OFFSET) = fleet;
          if (places > slot) {
            (void)CALL_ORIG(34, 0x05be, FAR_CDECL, 3, (uint16_t)(rt_bp + FLEET_PLACE_ARRAY_BP + 4 * (slot + 1)),
                            (uint16_t)(rt_bp + FLEET_PLACE_ARRAY_BP + 4 * slot), (uint16_t)((uint16_t)(places - slot) << 2));
          }
          FLEET_PLACE(slot) = fleet;
          places++;
          if (places >= FLEET_PLACE_ARRAY_MAX) {
            int16_t next = (int16_t)(index + 1);
            if (next < (int16_t)g_fleet_count) {
              uint16_t next_at = (uint16_t)(next << 2);
              do {
                uint32_t candidate = *FAR_REC(uint32_ua, fleet_table_seg(), (uint16_t)(fleet_table_off() + next_at));
                const struct Fleet *cand = FAR_REC(struct Fleet, FP_SEG(candidate), FP_OFF(candidate));
                if ((cand->flags & FLEET_FLAG_EMPTY) == 0 && *(uint32_ua *)((const uint8_t *)cand + FLEET_NEXT_AT_PLACE_OFFSET) == 0) {
                  BP_LOCAL(uint32_ua, FLEET_PLACE_KEY_BP) = cand->xy;
                  uint16_t found = (uint16_t)CALL_ORIG(34, 0x0606, FAR_CDECL, 6, (uint16_t)(rt_bp + FLEET_PLACE_KEY_BP),
                                                       (uint16_t)(rt_bp + FLEET_PLACE_ARRAY_BP), (uint16_t)places, 4, 0x1438, SEG_SEL(7));
                  if (found != 0) {
                    uint32_t match = *(uint32_ua *)LIN(MK_FP(rt_ss, found));
                    uint32_t following = *(uint32_ua *)((uint8_t *)FAR_REC(struct Fleet, FP_SEG(match), FP_OFF(match)) + FLEET_NEXT_AT_PLACE_OFFSET);
                    *(uint32_ua *)((uint8_t *)FAR_REC(struct Fleet, FP_SEG(candidate), FP_OFF(candidate)) + FLEET_NEXT_AT_PLACE_OFFSET) = following;
                    *(uint32_ua *)((uint8_t *)FAR_REC(struct Fleet, FP_SEG(match), FP_OFF(match)) + FLEET_NEXT_AT_PLACE_OFFSET) = candidate;
                  }
                }
                next_at = (uint16_t)(next_at + 4);
                next++;
              } while (next < (int16_t)g_fleet_count);
            }
            places = 0;
          }
        }
      }
      at = (uint16_t)(at + 4);
      index++;
    } while (index < (int16_t)g_fleet_count);
  }
  g_command_line_flags_maybe |= 4;
  FRAME_LEAVE();
}

enum { OBJECT_KIND_FLEET = 2, OBJECT_KIND_MAP_OBJECT = 8, FLEET_ID_NONE = 0xffff };
/* nth_object_at_goto_place_maybe: 7:0x17d2 (Ghidra FUN_1030_17d2), 304 bytes. ENTER 8,0; PUSH DI; PUSH SI
 * (a leaf). FAR CDECL (place, word at [BP+6]; skip, word at [BP+8]; out, near pointer at [BP+0xA];
 * exclude, word at [BP+0xC]); AX = 1 when found, else 0 (also 0 when there are no fleets).
 * Looks for the (skip + 1)-th thing at the position being gone to (DS:0x4b70, dword): first the fleets of
 * the fleet table whose Fleet.planet_id is `place`, whose id is not `exclude` and (when exclude is not
 * 0xFFFF) whose position Fleet.xy equals DS:0x4b70; then the map objects of kind 0x20 (packets) whose
 * position (MapObject +2) equals DS:0x4b70. A hit is copied to `out` (when it is not null): word 0 the
 * id of the thing, word 2 its kind (2 = fleet, 8 = map object), then the 0x7c-byte fleet record or the
 * 0x12-byte map object record from offset 4. The fleet walk stops at a null table entry. */
DECOMP(7, 0x17d2, nth_object_at_goto_place_maybe, FAR_CDECL)
uint16_t nth_object_at_goto_place_maybe(uint16_t place, uint16_t skip, uint16_t out, uint16_t exclude)
{
  if ((int16_t)g_fleet_count <= 0) return 0;
  int16_t index = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint16_t table_seg = fleet_table_seg();
    uint16_t at = fleet_table_off();
    do {
      uint32_t fleet = *FAR_REC(uint32_ua, table_seg, at);
      if (fleet == 0) break;
      const struct Fleet *record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
      if (record->planet_id == place && record->id != exclude && (exclude == FLEET_ID_NONE || record->xy == g_goto_place_xy_maybe)) {
        uint16_t before = skip;
        skip--;
        if (before == 0) {
          if (out != 0) {
            memcpy((uint8_t *)LINN(out) + 4, record, sizeof(struct Fleet));
            NEAR_AT(uint16_ua, out + 2) = OBJECT_KIND_FLEET;
            NEAR_AT(uint16_ua, out) = record->id;
          }
          return 1;
        }
      }
      at = (uint16_t)(at + 4);
      index++;
    } while (index < (int16_t)g_fleet_count);
  }
  uint16_t object_seg = g_map_objects_segment_maybe;
  uint16_t object_at = g_map_objects;
  uint16_t end = (uint16_t)(object_at + (uint16_t)(g_map_object_count * sizeof(struct MapObject)));
  if (end <= object_at) return 0;
  uint16_t remaining = skip;
  do {
    const struct MapObject *object = FAR_REC(struct MapObject, object_seg, object_at);
    if (map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_PACKET && object->xy == g_goto_place_xy_maybe) {
      uint16_t before = remaining;
      remaining--;
      if (before == 0) {
        if (out != 0) {
          memcpy((uint8_t *)LINN(out) + 4, object, sizeof(struct MapObject));
          NEAR_AT(uint16_ua, out + 2) = OBJECT_KIND_MAP_OBJECT;
          NEAR_AT(uint16_ua, out) = object->id_kind;
        }
        return 1;
      }
    }
    object_at = (uint16_t)(object_at + sizeof(struct MapObject));
  } while (object_at < end);
  return 0;
}

/* ---- the text functions of this segment build their answer in DS:0x5866 ---- */
enum {
  DS_FMT_OWNER_PREFIX_1 = 0x0538,   /* "%s " */
  DS_FMT_OWNER_PREFIX_2 = 0x053c,   /* "%s " */
  DS_FMT_OWNER_PREFIX_3 = 0x0540,   /* "%s " */
  DS_FMT_PREFIX_AND_NAME = 0x0544,  /* "%s%s" */
  DS_FMT_PREFIX_NAME_NUMBER = 0x0549, /* "%s%s #%d" */
  DS_FMT_NAME_NUMBER = 0x0552,      /* "%s #%d" */
  DS_TABLE_STRING_IDS = 0x29e8,     /* word per entry: a string id (filled when the game starts) */
  DS_TABLE_MINE_TYPE_NAMES = 0x04c2, /* word per byte value: near pointer to a name text */
  MAPOBJ_MINE_TYPE_OFFSET = 0x0c,    /* MapObject byte that picks the mine field type name */
  STR_MAP_OBJECT_MINE_FIELD_FORMAT = 0x0353, /* string-table ids (8:0x8df4) */
  STR_TABLE_STRING_FORMAT = 0x0354,
  STR_PACKET_FORMAT = 0x0384,
  STR_PACKET_MASS_DRIVER = 0x0385,
  STR_UNKNOWN_NAME = 0x04d9,
  STR_OBJECT_4000 = 0x04d5,
  MAPOBJ_KIND_4000 = 0x40,
  MAPOBJ_KIND_6000 = 0x60,
  STR_OBJECT_6000 = 0x04d6,
  STR_OBJECT_OTHER = 0x04d8,
  TEXT_BUFFER_BYTES = 0x1c,         /* a design name is cut to this many characters before '+' */
  FLEET_PICTURE_MANY_MAYBE = 0x2000
};
/* The word on the emulated stack at `sp` + `at` (the variable arguments the original pushes before a
 * _wsprintf call and 8:0x8df4 sees under its own arguments). */
static void put_stack_word(uint16_t at, uint16_t value)
{
  *(uint16_ua *)LIN(MK_FP(rt_ss, at)) = value;
}
static void copy_ds_text(uint16_t dst, uint16_t src)
{
  memcpy(LINN(dst), LINN(src), (size_t)text_length((const uint8_t *)LINN(src)) + 1);
}

/* fleet_index_of: 7:0x1d36 (Ghidra FUN_1030_1d36), 58 bytes. PUSH BP; MOV BP,SP; PUSH DI (a leaf).
 * FAR CDECL (fleet, far pointer at [BP+6]); AX = the index of that pointer in the fleet table
 * (DS:0xBA, count DS:0x553A), or 0xFFFF. */
DECOMP(7, 0x1d36, fleet_index_of, FAR_CDECL)
uint16_t fleet_index_of(uint32_t fleet)
{
  int16_t index = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint16_t seg = fleet_table_seg(), at = fleet_table_off();
    do {
      if (*FAR_REC(uint32_ua, seg, at) == fleet) return (uint16_t)index;
      at = (uint16_t)(at + 4);
      index++;
    } while (index < (int16_t)g_fleet_count);
  }
  return 0xffff;
}

/* table_string_text: 7:0x1cce (Ghidra FUN_1030_1cce), 103 bytes. ENTER 2,0; PUSH DI; PUSH SI.
 * FAR CDECL (code, word at [BP+6]); AX = 0x5866. The low 15 bits of `code` index the word table
 * DS:0x29e8 (a string id for 8:0x8b56, which answers a near pointer to its text). With bit 15 set the
 * text goes through the format 8:0x8df4(0x354) into DS:0x5866 (_wsprintf, the text as the variable
 * argument); without it the text is copied to DS:0x5866. */
DECOMP(7, 0x1cce, table_string_text, FAR_CDECL)
uint16_t table_string_text(uint16_t code)
{
  FRAME_ENTER_REGS(2, 2);
  uint16_t sp0 = rt_sp;
  uint16_t index = (uint16_t)(code & 0x7fff);
  uint16_t text = (uint16_t)CALL_ORIG(8, 0x8b56, FAR_CDECL, 1, NEAR_AT(uint16_ua, (uint16_t)(index * 2 + DS_TABLE_STRING_IDS)));
  if ((code & 0x8000) != 0) {
    put_stack_word((uint16_t)(sp0 - 4), text);
    put_stack_word((uint16_t)(sp0 - 2), MEM_SEL_DGROUP);
    rt_sp = (uint16_t)(sp0 - 4);
    uint16_t format = CALL16(string_by_number, STR_TABLE_STRING_FORMAT);
    (void)_wsprintf(MK_FP(MEM_SEL_DGROUP, DS_PLAYER_NAME_TEXT), MK_FP(MEM_SEL_DGROUP, format), MK_FP(rt_ss, (uint16_t)(sp0 - 4)));
    rt_sp = sp0;
  } else {
    copy_ds_text(DS_PLAYER_NAME_TEXT, text);
  }
  FRAME_LEAVE();
  return DS_PLAYER_NAME_TEXT;
}

/* fleet_picture_code_maybe: 7:0x1bca (Ghidra FUN_1030_1bca), 54 bytes. ENTER 2,0; PUSH DI; PUSH SI.
 * FAR CDECL (fleet, far pointer at [BP+6]); AX = a picture code: (the design slot 7:0x27e4 answers) << 9
 * | (Fleet.id & 0x1ff), with bit 13 (0x2000) added when 7:0x27e4 reports more than one kind (its out
 * word, the frame slot BP-2, above 1). Name provisional: that 7:0x27e4 picks the main design of the
 * fleet is a reading of its two uses (here and in 7:0x1a70). */
DECOMP(7, 0x1bca, fleet_picture_code_maybe, FAR_CDECL)
uint16_t fleet_picture_code_maybe(uint32_t fleet)
{
  FRAME_ENTER_REGS(2, 2);
  uint16_t slot = CALL16(fleet_main_design_slot_maybe, FP_OFF(fleet), FP_SEG(fleet), (uint16_t)(rt_bp - 2));
  uint16_t code = (uint16_t)(FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->id & 0x1ff);
  code = (uint16_t)(code | (uint16_t)(slot << 9));
  if ((int16_t)BP_LOCAL(uint16_ua, -2) > 1) code = (uint16_t)(code | FLEET_PICTURE_MANY_MAYBE);
  FRAME_LEAVE();
  return code;
}

/* design_description: 7:0x1c00 (Ghidra FUN_1030_1c00), 206 bytes. ENTER 0x2a,0; PUSH DI; PUSH SI.
 * FAR CDECL (code, word at [BP+6]); AX = 0x5866. The text of one design of the current player: bits 9 to
 * 12 of `code` give the design number in the player's ship design table (DS:0xBE + 4 * current player);
 * a free design (flag bit 1 of byte +0x7c) gives the string 8:0x8df4(0x4d9); otherwise the design name
 * (ShipDesign.name, cut to 28 characters, '+' appended when bit 13 of `code` is set) is formatted with
 * "%s #%d" and (code & 0x1ff) + 1 into DS:0x5866 (_wsprintf; the variable arguments are the words the
 * original pushed below the frame). */
DECOMP(7, 0x1c00, design_description, FAR_CDECL)
uint16_t design_description(uint16_t code)
{
  FRAME_ENTER_REGS(0x2a, 2);
  uint16_t sp0 = rt_sp;
  uint16_t number = (uint16_t)((code & FLEET_ID_PLAYER_MASK) >> FLEET_ID_PLAYER_SHIFT);
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(g_current_player << 2) + DS_SHIP_DESIGNS));
  BP_LOCAL(uint32_ua, -0x2a) = designs;
  uint16_t text_off, text_seg;
  if ((FAR_REC(struct ShipDesign, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + (uint16_t)(number * sizeof(struct ShipDesign))))->flags & DESIGN_FLAG_FREE) != 0) {
    text_off = CALL16(string_by_number, STR_UNKNOWN_NAME);
    text_seg = MEM_SEL_DGROUP;
  } else {
    uint16_t name_at = (uint16_t)(FP_OFF(designs) + (uint16_t)(number * sizeof(struct ShipDesign)) + offsetof(struct ShipDesign, name));
    const uint8_t *name = FAR_REC(uint8_t, FP_SEG(designs), name_at);
    uint8_t *local = LIN(MK_FP(rt_ss, (uint16_t)(rt_bp - 0x26)));
    memcpy(local, name, (size_t)text_length(name) + 1);
    int16_t length = (int16_t)text_length(local);
    BP_LOCAL(uint16_ua, -2) = (uint16_t)length;
    uint16_t cut = length > TEXT_BUFFER_BYTES ? TEXT_BUFFER_BYTES : (uint16_t)length;
    if ((code & FLEET_PICTURE_MANY_MAYBE) != 0) {
      local[cut] = '+';
      local[cut + 1] = 0;
    }
    text_off = (uint16_t)(rt_bp - 0x26);
    text_seg = rt_ss;
  }
  put_stack_word((uint16_t)(sp0 - 2), (uint16_t)((code & 0x1ff) + 1));
  put_stack_word((uint16_t)(sp0 - 4), text_seg);
  put_stack_word((uint16_t)(sp0 - 6), text_off);
  (void)_wsprintf(MK_FP(MEM_SEL_DGROUP, DS_PLAYER_NAME_TEXT), MK_FP(MEM_SEL_DGROUP, DS_FMT_NAME_NUMBER), MK_FP(rt_ss, (uint16_t)(sp0 - 6)));
  FRAME_LEAVE();
  return DS_PLAYER_NAME_TEXT;
}

/* The "Owner " prefix of the descriptions of 7:0x1902 and 7:0x1a70: empty for the current player's own
 * things, else the player's name (7:0x0b84(owner), no flags) formatted with `format` ("%s ") into the
 * frame buffer at BP+`buffer_bp`. `sp0` is the stack pointer below the frame pushes: the original
 * pushes the far pointer to the name there (offset, DS) as the variable argument. */
static void owner_prefix(uint16_t owner, int16_t buffer_bp, uint16_t format, uint16_t sp0)
{
  if (owner == g_current_player) {
    *(uint8_t *)LIN(MK_FP(rt_ss, (uint16_t)(rt_bp + buffer_bp))) = 0;
    return;
  }
  uint16_t name = CALL16(format_player_name, owner, 0, 0, 0, 0, 0);
  put_stack_word((uint16_t)(sp0 - 4), name);
  put_stack_word((uint16_t)(sp0 - 2), MEM_SEL_DGROUP);
  (void)_wsprintf(MK_FP(rt_ss, (uint16_t)(rt_bp + buffer_bp)), MK_FP(MEM_SEL_DGROUP, format), MK_FP(rt_ss, (uint16_t)(sp0 - 4)));
}

/* map_object_description: 7:0x1902 (Ghidra FUN_1030_1902), 366 bytes. ENTER 0x3c,0; PUSH DI; PUSH SI.
 * FAR CDECL (id, word at [BP+6]); AX = 0x5866: the text of the map object with that id (7:0x01a0), in
 * DS:0x5866 ("" for an unknown id).
 *   kind 0 (a mine field): "<owner> " (nothing for the current player) and the text 8:0x8df4(0x353) with
 *     the mine field's type name (the near pointer at DS:0x4c2 + 2 * byte +0xc of the object) as the
 *     variable arguments;
 *   kind 0x20 (a packet): with the warp bits (byte +7 & 0x3c) zero the string 8:0x8dc0(0x385) is copied;
 *     else "<owner> " and the text 8:0x8df4(0x384);
 *   other kinds: the string 8:0x8df4(0x4d5) for 0x40, (0x4d6) for 0x60, (0x4d8) otherwise, copied.
 * The prefix buffer is the frame buffer BP-0x3a; the variable argument words are written below the
 * frame where the original pushes them, and 8:0x8df4 is called with SP below them. */
DECOMP(7, 0x1902, map_object_description, FAR_CDECL)
uint16_t map_object_description(uint16_t id)
{
  FRAME_ENTER_REGS(0x3c, 2);
  uint16_t sp0 = rt_sp;
  uint32_t found = map_object_by_id(id);
  if (found == 0) {
    *(uint8_t *)LINN(DS_PLAYER_NAME_TEXT) = 0;
    FRAME_LEAVE();
    return DS_PLAYER_NAME_TEXT;
  }
  const struct MapObject *object = FAR_REC(struct MapObject, FP_SEG(found), FP_OFF(found));
  uint8_t kind = map_object_kind(object->owner_kind_bits);
  if (kind == MAPOBJ_KIND_MINEFIELD) {
    owner_prefix(map_object_owner(object->owner_kind_bits), -0x3a, DS_FMT_OWNER_PREFIX_1, sp0);
    object = FAR_REC(struct MapObject, FP_SEG(found), FP_OFF(found));
    uint16_t type_name = NEAR_AT(uint16_ua, (uint16_t)(*((const uint8_t *)object + MAPOBJ_MINE_TYPE_OFFSET) * 2 + DS_TABLE_MINE_TYPE_NAMES));
    put_stack_word((uint16_t)(sp0 - 2), MEM_SEL_DGROUP);
    put_stack_word((uint16_t)(sp0 - 4), type_name);
    put_stack_word((uint16_t)(sp0 - 6), rt_ss);
    put_stack_word((uint16_t)(sp0 - 8), (uint16_t)(rt_bp - 0x3a));
    rt_sp = (uint16_t)(sp0 - 8);
    uint16_t format = CALL16(string_by_number, STR_MAP_OBJECT_MINE_FIELD_FORMAT);
    (void)_wsprintf(MK_FP(MEM_SEL_DGROUP, DS_PLAYER_NAME_TEXT), MK_FP(MEM_SEL_DGROUP, format), MK_FP(rt_ss, (uint16_t)(sp0 - 8)));
    rt_sp = sp0;
  } else if (kind == MAPOBJ_KIND_PACKET) {
    if ((*((const uint8_t *)object + 7) & MAPOBJ_PACKET_WARP_MASK) == 0) {
      (void)CALL(load_string_near, STR_PACKET_MASS_DRIVER, DS_PLAYER_NAME_TEXT);
    } else {
      owner_prefix(map_object_owner(object->owner_kind_bits), -0x3a, DS_FMT_OWNER_PREFIX_2, sp0);
      put_stack_word((uint16_t)(sp0 - 2), rt_ss);
      put_stack_word((uint16_t)(sp0 - 4), (uint16_t)(rt_bp - 0x3a));
      rt_sp = (uint16_t)(sp0 - 4);
      uint16_t format = CALL16(string_by_number, STR_PACKET_FORMAT);
      (void)_wsprintf(MK_FP(MEM_SEL_DGROUP, DS_PLAYER_NAME_TEXT), MK_FP(MEM_SEL_DGROUP, format), MK_FP(rt_ss, (uint16_t)(sp0 - 4)));
      rt_sp = sp0;
    }
  } else {
    uint16_t string_id = kind == MAPOBJ_KIND_4000 ? STR_OBJECT_4000 : kind == MAPOBJ_KIND_6000 ? STR_OBJECT_6000 : STR_OBJECT_OTHER;
    uint16_t text = CALL16(string_by_number, string_id);
    copy_ds_text(DS_PLAYER_NAME_TEXT, text);
  }
  FRAME_LEAVE();
  return DS_PLAYER_NAME_TEXT;
}

/* fleet_description: 7:0x1a70 (Ghidra FUN_1030_1a70), 345 bytes. ENTER 0x50,0; PUSH DI; PUSH SI.
 * FAR CDECL (id, word at [BP+6]); AX = 0x5866: the text of the fleet with that id (bit 15 ignored; the
 * original clears it in the argument slot) in DS:0x5866. The prefix is the owner's name ("<owner> ",
 * nothing for the current player; the owner is bits 9 to 12 of the id) in the frame buffer BP-0x2e.
 * A fleet with a name (Fleet.name, +0x78): "<owner> <fleet name>". Else the design name of the fleet's
 * main design (7:0x27e4 answers its slot, 0x10 = none, and in BP-0xC the number of kinds): the name of
 * that design of the id's owner (ShipDesign.name, cut to 28 characters, '+' appended when there is more
 * than one kind), or the string 8:0x8df4(0x4d9) when there is no fleet or no design; formatted with
 * "%s%s #%d" and (id & 0x1ff) + 1. The design name is copied to the frame buffer BP-0x50. */
DECOMP(7, 0x1a70, fleet_description, FAR_CDECL)
uint16_t fleet_description(uint16_t id)
{
  FRAME_ENTER_REGS(0x50, 2);
  uint16_t sp0 = rt_sp;
  uint32_t fleet = fleet_by_id((uint16_t)(id & 0x7fff));
  BP_LOCAL(uint32_ua, -4) = fleet;
  BP_LOCAL(uint8_t, 7) = (uint8_t)(BP_LOCAL(uint8_t, 7) & 0x7f);
  uint16_t owner = (uint16_t)((uint16_t)(BP_LOCAL(uint16_ua, 6) & FLEET_ID_PLAYER_MASK) >> FLEET_ID_PLAYER_SHIFT);
  uint16_t number = (uint16_t)(BP_LOCAL(uint16_ua, 6) & 0x1ff);
  owner_prefix(owner, -0x2e, DS_FMT_OWNER_PREFIX_3, sp0);
  if (fleet != 0 && FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->name != 0) {
    uint32_t name = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->name;
    put_stack_word((uint16_t)(sp0 - 2), FP_SEG(name));
    put_stack_word((uint16_t)(sp0 - 4), FP_OFF(name));
    put_stack_word((uint16_t)(sp0 - 6), rt_ss);
    put_stack_word((uint16_t)(sp0 - 8), (uint16_t)(rt_bp - 0x2e));
    (void)_wsprintf(MK_FP(MEM_SEL_DGROUP, DS_PLAYER_NAME_TEXT), MK_FP(MEM_SEL_DGROUP, DS_FMT_PREFIX_AND_NAME), MK_FP(rt_ss, (uint16_t)(sp0 - 8)));
    FRAME_LEAVE();
    return DS_PLAYER_NAME_TEXT;
  }
  uint16_t text_off = 0, text_seg = 0;
  bool have_design = false;
  if (fleet != 0) {
    uint16_t slot = CALL16(fleet_main_design_slot_maybe, FP_OFF(fleet), FP_SEG(fleet), (uint16_t)(rt_bp - 0xc));
    BP_LOCAL(uint16_ua, -6) = slot;
    if (slot != 0x10) {
      uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(owner << 2) + DS_SHIP_DESIGNS));
      uint16_t name_at = (uint16_t)(FP_OFF(designs) + (uint16_t)(slot * sizeof(struct ShipDesign)) + offsetof(struct ShipDesign, name));
      const uint8_t *name = FAR_REC(uint8_t, FP_SEG(designs), name_at);
      uint8_t *local = LIN(MK_FP(rt_ss, (uint16_t)(rt_bp - 0x50)));
      memcpy(local, name, (size_t)text_length(name) + 1);
      int16_t length = (int16_t)text_length(local);
      BP_LOCAL(uint16_ua, -2) = (uint16_t)length;
      uint16_t cut = length > TEXT_BUFFER_BYTES ? TEXT_BUFFER_BYTES : (uint16_t)length;
      if ((int16_t)BP_LOCAL(uint16_ua, -0xc) > 1) {
        local[cut] = '+';
        local[cut + 1] = 0;
      }
      text_off = (uint16_t)(rt_bp - 0x50);
      text_seg = rt_ss;
      have_design = true;
    }
  }
  if (!have_design) {
    text_off = CALL16(string_by_number, STR_UNKNOWN_NAME);
    text_seg = MEM_SEL_DGROUP;
  }
  put_stack_word((uint16_t)(sp0 - 2), (uint16_t)(number + 1));
  put_stack_word((uint16_t)(sp0 - 4), text_seg);
  put_stack_word((uint16_t)(sp0 - 6), text_off);
  put_stack_word((uint16_t)(sp0 - 8), rt_ss);
  put_stack_word((uint16_t)(sp0 - 10), (uint16_t)(rt_bp - 0x2e));
  (void)_wsprintf(MK_FP(MEM_SEL_DGROUP, DS_PLAYER_NAME_TEXT), MK_FP(MEM_SEL_DGROUP, DS_FMT_PREFIX_NAME_NUMBER), MK_FP(rt_ss, (uint16_t)(sp0 - 10)));
  FRAME_LEAVE();
  return DS_PLAYER_NAME_TEXT;
}

/* delete_fleet: 7:0x1d70 (Ghidra FUN_1030_1d70), 445 bytes. ENTER 0xa,0; PUSH DI; PUSH SI.
 * FAR CDECL (id, word at [BP+6]; reselect_kind, word at [BP+8]; reselect_id, word at [BP+0xA]);
 * AX = 1 when the fleet was deleted, 0 when there is no fleet with that id (the table is sorted by id;
 * the search stops at a larger id).
 * Deletes the fleet: when it is the current fleet (DS:0x4b8c) 11:0x4eaa(0, 0) is called first; the
 * fleet is marked empty (flags bit 2), told to 10:0x796c(fleet), its waypoint list and (if it has one)
 * its name are freed (12:0x05be, 12:0x04d0(name, 1)), the fleet count DS:0x553A is decremented and the
 * owner's count (low 12 bits of Player.fleet_and_sb_counts) with it. When `reselect_kind` is 0 and the
 * fleet was at a planet (Fleet +6) of the current player, that planet is selected after all
 * (reselect_kind = 1, reselect_id = the planet id). The table entries after the fleet are moved down
 * (34:0x0c98) and the fleet record is freed (12:0x04d0(fleet, 5)). DS:0x795 bit 2 is cleared. When a
 * current fleet exists (DS:0x4b8c != 0xFFFF): a selected index above the deleted one is decremented;
 * otherwise, if the deleted fleet was the current one, the selection is cleared (reselect_kind 0:
 * DS:0x4b74 and DS:0x4b80 to 0 and 4:0x1e5e) or moved to the fleet (kind 2, 10:0x26b2(0, id)) or the
 * planet (9:0x2ed8(0, id)). Finally 6:0x6a68(DS:0x158) is called when bit 1 of DS:0x790 is clear and
 * DS:0x158 is not 0. */
DECOMP(7, 0x1d70, delete_fleet, FAR_CDECL)
uint16_t delete_fleet(uint16_t id, uint16_t reselect_kind, uint16_t reselect_id)
{
  FRAME_ENTER_REGS(0xa, 2);
  int16_t index = 0;
  uint32_t fleet = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint16_t table_seg = fleet_table_seg();
    uint16_t at = fleet_table_off();
    do {
      fleet = *FAR_REC(uint32_ua, table_seg, at);
      if (fleet == 0 || FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->id == id) break;
      if ((int16_t)id < (int16_t)FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->id) {
        FRAME_LEAVE();
        return 0;
      }
      at = (uint16_t)(at + 4);
      index++;
    } while (index < (int16_t)g_fleet_count);
  }
  if ((int16_t)g_fleet_count == index) {
    FRAME_LEAVE();
    return 0;
  }
  BP_LOCAL(uint32_ua, -0xa) = fleet;
  if (id == g_current_fleet_id) (void)CALL_ORIG(11, 0x4eaa, FAR_CDECL, 2, 0, 0);
  struct Fleet *record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
  record->flags |= FLEET_FLAG_EMPTY;
  (void)CALL_ORIG(10, 0x796c, FAR_CDECL, 2, FP_OFF(fleet), FP_SEG(fleet));
  record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
  (void)CALL(typed_array_free, FP_OFF(record->waypoints), FP_SEG(record->waypoints));
  record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
  if (record->name != 0)
    (void)CALL(heap_free, FP_OFF(record->name), FP_SEG(record->name), 1);
  g_fleet_count--;
  record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
  uint16_t deleted_id = record->id;
  uint16_t *counts = &NEAR_AT(uint16_ua, (uint16_t)(offsetof(struct Player, fleet_and_sb_counts) + DS_PLAYERS + (uint16_t)(record->owner * sizeof(struct Player))));
  *counts = (uint16_t)(*counts ^ (uint16_t)(((uint16_t)(*counts - 1) ^ *counts) & PLAYER_FLEET_COUNT_MASK));
  if (reselect_kind == 0 && record->planet_id != 0xffff) {
    uint32_t planet = planet_by_id((int16_t)record->planet_id);
    if (planet != 0 && FAR_REC(struct Planet, FP_SEG(planet), FP_OFF(planet))->owner == g_current_player) {
      reselect_kind = 1;
      BP_LOCAL(uint16_ua, 8) = 1;
      reselect_id = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->planet_id;
      BP_LOCAL(uint16_ua, 0xa) = reselect_id;
    }
  }
  if ((int16_t)g_fleet_count != index) {
    uint16_t entry = (uint16_t)((uint16_t)(index << 2) + fleet_table_off());
    uint16_t table_seg = fleet_table_seg();
    (void)CALL(far_memmove, entry, table_seg, (uint16_t)(entry + 4), table_seg,
                    (uint16_t)((uint16_t)(g_fleet_count - index) << 2));
  }
  (void)CALL(heap_free, FP_OFF(fleet), FP_SEG(fleet), 5);
  g_command_line_flags_maybe &= 0xfb;
  if (g_current_fleet_id != 0xffff) {
    if (index < (int16_t)g_selected_fleet) {
      g_selected_fleet--;
    } else if (deleted_id == g_current_fleet_id) {
      if (reselect_kind == 0) {
        g_selection_kind_maybe = 0;
        g_selection_mode = 0;
        (void)CALL(select_home_object);
        FRAME_LEAVE();
        return 1;
      }
      g_selection_kind_maybe = 0;
      if (reselect_kind == 2)
        (void)CALL_ORIG(10, 0x26b2, FAR_CDECL, 2, 0, reselect_id);
      else
        (void)CALL_ORIG(9, 0x2ed8, FAR_CDECL, 2, 0, reselect_id);
    }
  }
  if ((g_ui_flags_a_maybe & 2) == 0 && g_hwnd_message_window != 0)
    (void)CALL(update_message_controls, g_hwnd_message_window);
  FRAME_LEAVE();
  return 1;
}

/* create_fleet: 7:0x1f2e (Ghidra FUN_1030_1f2e), 525 bytes. ENTER 0x12,0; PUSH DI; PUSH SI.
 * FAR CDECL (owner, word at [BP+6]; planet_id, word at [BP+8], 0xFFFF = in deep space); DX:AX = the new
 * fleet record. Adds an empty fleet to the table (DS:0xBA, count DS:0x553A), which is kept sorted by
 * owner and then by the low 9 bits of the id: the new fleet takes the first free number of its owner
 * (walking the owner's fleets while their numbers are consecutive from 0) and its table position is
 * where that number belongs. The table is grown (12:0x03ec, heap 6), the tail moved up (34:0x0c98) and
 * the 0x7c-byte record allocated (12:0x0232, heap 5) and zeroed; the owner's count (low 12 bits of
 * Player.fleet_and_sb_counts) goes up. The record gets the id (owner << 9 | number), the owner, version 7,
 * the planet id and, for a planet, its position (DS:0x31ba[planet]), waypoint_count 1, flag bit 1
 * cleared, byte +0x76 bit 4 cleared, and a waypoint list (12:0x0568(0x12, 3, 0), count 1) whose first
 * waypoint is the fleet's position, target the planet id and flags nibble 1 (a planet) or 4 (space)
 * with bit 12 set. A selected fleet index (DS:0x4b86, not 0xFFFF) at or above the new position moves up
 * by one and DS:0x795 bit 2 is cleared. */
DECOMP(7, 0x1f2e, create_fleet, FAR_CDECL)
uint32_t create_fleet(uint16_t owner, uint16_t planet_id)
{
  FRAME_ENTER_REGS(0x12, 2);
  uint16_t previous = 0xffff;
  int16_t position = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint16_t table_seg = fleet_table_seg();
    uint16_t at = fleet_table_off();
    do {
      uint32_t entry = *FAR_REC(uint32_ua, table_seg, at);
      if (entry == 0) break;
      const struct Fleet *other = FAR_REC(struct Fleet, FP_SEG(entry), FP_OFF(entry));
      if ((int16_t)other->owner >= (int16_t)owner) {
        if ((int16_t)other->owner > (int16_t)owner) break;
        if ((uint16_t)((other->id & 0x1ff) - previous - 1) != 0) break;
        previous = (uint16_t)(other->id & 0x1ff);
      }
      at = (uint16_t)(at + 4);
      position++;
    } while (position < (int16_t)g_fleet_count);
  }
  uint32_t table = CALL(heap_realloc, fleet_table_off(), fleet_table_seg(), (uint16_t)((uint16_t)(g_fleet_count + 1) << 2), 6);
  g_fleet_table = table;
  if ((int16_t)g_fleet_count != position) {
    uint16_t entry = (uint16_t)((uint16_t)(position << 2) + FP_OFF(table));
    (void)CALL(far_memmove, (uint16_t)(entry + 4), FP_SEG(table), entry, FP_SEG(table),
                    (uint16_t)((uint16_t)(g_fleet_count - position) << 2));
  }
  uint32_t created = CALL(heap_alloc, sizeof(struct Fleet), 5);
  uint16_t seg = FP_SEG(created), off = FP_OFF(created);
  *FAR_REC(uint32_ua, fleet_table_seg(), (uint16_t)((uint16_t)(position << 2) + fleet_table_off())) = created;
  g_fleet_count++;
  uint16_t *counts = &NEAR_AT(uint16_ua, (uint16_t)(offsetof(struct Player, fleet_and_sb_counts) + DS_PLAYERS + (uint16_t)(owner * sizeof(struct Player))));
  *counts = (uint16_t)(*counts ^ (uint16_t)(((uint16_t)(*counts + 1) ^ *counts) & PLAYER_FLEET_COUNT_MASK));
  memset(FAR_REC(struct Fleet, seg, off), 0, sizeof(struct Fleet));
  struct Fleet *fleet = FAR_REC(struct Fleet, seg, off);
  fleet->id = (uint16_t)((uint16_t)(previous + 1) & 0x1ff);
  fleet->owner = owner;
  fleet->id = (uint16_t)(fleet->id ^ (uint16_t)((fleet->id ^ (uint16_t)(owner << 9)) & FLEET_ID_PLAYER_MASK));
  fleet->version = 7;
  fleet->planet_id = planet_id;
  if (planet_id != 0xffff) fleet->xy = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(planet_id << 2) + DS_PLANET_XY));
  fleet->waypoint_count = 1;
  fleet->flags &= 0xfd;
  uint32_t list = CALL(typed_array_alloc, sizeof(struct Waypoint), 3, 0);
  fleet = FAR_REC(struct Fleet, seg, off);
  fleet->waypoints = list;
  *FAR_REC(uint8_t, FP_SEG(list), FP_OFF(list) + 3) = 1;
  *((uint8_t *)fleet + 0x76) &= 0xef;
  struct Waypoint *first = FAR_REC(struct Waypoint, FP_SEG(list), FP_OFF(list) + sizeof(struct WaypointListHdr));
  first->x = FAR_REC(struct Fleet, seg, off)->x;
  first->y = FAR_REC(struct Fleet, seg, off)->y;
  first->target_id = FAR_REC(struct Fleet, seg, off)->planet_id;
  uint16_t nibble = FAR_REC(struct Fleet, seg, off)->planet_id == 0xffff ? 4 : 1;
  first->flags = (uint16_t)(first->flags ^ (uint16_t)(((nibble << 8) ^ (first->flags & 0x0f00)) & 0x0f00));
  first->flags = (uint16_t)(first->flags & 0xff0f);
  first->flags = (uint16_t)(first->flags | 0x1000);
  first->flags = (uint16_t)(first->flags & 0xfff0);
  if (g_selected_fleet != 0xffff && (int16_t)position <= (int16_t)g_selected_fleet) g_selected_fleet++;
  g_command_line_flags_maybe &= 0xfb;
  FRAME_LEAVE();
  return MK_FP(seg, off);
}

/* duplicate_fleet: 7:0x213c (Ghidra FUN_1030_213c), 243 bytes. ENTER 6,0; PUSH DI; PUSH SI.
 * FAR CDECL (src, near pointer to a fleet record in DGROUP at [BP+6]); DX:AX = the new fleet record.
 * Creates a fleet for the same owner and planet (7:0x1f2e) and gives it src's position (when src is in
 * deep space), flag bit 1, version, battle plan, waypoint count and a copy of its waypoint list (the new
 * list grown with 12:0x0528 to src's list capacity when smaller; count * 0x12 bytes and the count byte
 * copied), then calls 9:0x5768(src.id). */
DECOMP(7, 0x213c, duplicate_fleet, FAR_CDECL)
uint32_t duplicate_fleet(uint16_t buf)
{
  FRAME_ENTER_REGS(6, 2);
  const struct Fleet *src = &NEAR_AT(struct Fleet, buf);
  uint32_t created = CALL(create_fleet, src->owner, src->planet_id);
  BP_LOCAL(uint32_ua, -4) = created;
  uint16_t seg = FP_SEG(created), off = FP_OFF(created);
  if (src->planet_id == 0xffff) FAR_REC(struct Fleet, seg, off)->xy = src->xy;
  struct Fleet *dup = FAR_REC(struct Fleet, seg, off);
  dup->flags = (uint8_t)(dup->flags ^ ((dup->flags ^ src->flags) & 2));
  dup->version = src->version;
  dup->battle_plan = src->battle_plan;
  uint16_t count = block_count(src->waypoints);
  BP_LOCAL(uint16_ua, -6) = count;
  if ((int16_t)block_capacity(dup->waypoints) < (int16_t)count) {
    uint16_t args[3] = {FP_OFF(dup->waypoints), FP_SEG(dup->waypoints), block_capacity(src->waypoints)};
    uint32_t grown = rt_call_far((uint32_t)FN_typed_array_resize, FAR_CDECL, args, 3);
    FAR_REC(struct Fleet, seg, off)->waypoints = grown;
  }
  uint32_t to = FAR_REC(struct Fleet, seg, off)->waypoints, from = src->waypoints;
  memcpy(FAR_REC(uint8_t, FP_SEG(to), FP_OFF(to) + 4), FAR_REC(uint8_t, FP_SEG(from), FP_OFF(from) + 4),
         (uint16_t)(count * sizeof(struct Waypoint)));
  *FAR_REC(uint8_t, FP_SEG(to), FP_OFF(to) + 3) = block_count(from);
  FAR_REC(struct Fleet, seg, off)->waypoint_count = src->waypoint_count;
  (void)CALL_ORIG(9, 0x5768, FAR_CDECL, 1, src->id);
  FRAME_LEAVE();
  return MK_FP(seg, off);
}

/* split_fleet: 7:0x250a (Ghidra FUN_1030_250a), 196 bytes. ENTER 0x8a,0; PUSH DI; PUSH SI.
 * FAR CDECL (buf, near pointer to a fleet record in DGROUP at [BP+6]); AX = 1 when more than one ship was
 * handled (the fleet was split), else 0.
 * Walks the ship counts of the fleet (16 words at +0xc) and, for every ship but the very first one,
 * creates a duplicate fleet (7:0x213c), copies its record to the frame buffer BP-0x8a, moves one ship of
 * that design from the fleet to the new one (the fleet's count down, the buffer's up), tells 10:0x6c1c
 * (fleet, new record) and writes both records back with 7:0x153e(-1, ...). Finally 32:0x5308(0x20001)
 * is called. The remaining-ships counter of a design is read once when the design is reached. */
DECOMP(7, 0x250a, split_fleet, FAR_CDECL)
uint16_t split_fleet(uint16_t buf)
{
  FRAME_ENTER_REGS(0x8a, 2);
  int16_t handled = 0;
  uint16_t new_counts = (uint16_t)(rt_bp - 0x7e);
  uint16_t src_counts = (uint16_t)(buf + offsetof(struct Fleet, ship_count));
  uint16_t remaining = NEAR_AT(uint16_ua, src_counts);
  for (;;) {
    while (remaining != 0) {
      remaining--;
      uint16_t before = (uint16_t)handled;
      handled++;
      if (before == 0) continue;
      uint32_t created = CALL(duplicate_fleet, buf);
      memcpy(LIN(MK_FP(rt_ss, (uint16_t)(rt_bp - 0x8a))), FAR_REC(struct Fleet, FP_SEG(created), FP_OFF(created)), sizeof(struct Fleet));
      NEAR_AT(uint16_ua, src_counts)--;
      *(uint16_t *)LIN(MK_FP(rt_ss, new_counts)) += 1;
      (void)CALL(split_fleet_buffers_maybe, buf, (uint16_t)(rt_bp - 0x8a));
      (void)CALL(fleet_record_io, 0xffff, buf);
      (void)CALL(fleet_record_io, 0xffff, (uint16_t)(rt_bp - 0x8a));
    }
    src_counts = (uint16_t)(src_counts + 2);
    new_counts = (uint16_t)(new_counts + 2);
    if (!(new_counts < (uint16_t)(rt_bp - 0x5e))) break;
    remaining = NEAR_AT(uint16_ua, src_counts);
  }
  (void)CALL_ORIG(32, 0x5308, FAR_CDECL, 2, 1, 2);
  FRAME_LEAVE();
  return handled > 1 ? 1 : 0;
}

/* The cargo dwords of a fleet record: the four cargo values and the fuel dword (+0x5c) behind them. */
enum { FLEET_CARGO_WORDS = 5 };
static inline uint32_ua *fleet_cargo(struct Fleet *fleet) { return (uint32_ua *)&fleet->cargo[0]; }

/* merge_fleets: 7:0x2230 (Ghidra FUN_1030_2230), 729 bytes. ENTER 0x8e,0; PUSH DI; PUSH SI.
 * FAR CDECL (buf, near pointer to a fleet record in DGROUP at [BP+6]); AX = 1 when at least one other
 * fleet was merged and deleted, else 0.
 * Merges the fleets whose ids are listed in the word array DS:0x53a0 (DS:0x27f2 entries, 0xFFFF skipped,
 * unknown ids ignored) into the fleet of `buf`, whose own entry must be in the list (the table record of
 * `buf` is the one with the same low 9 bits of the id; the original writes through it afterwards).
 * Per design slot of every listed fleet with ships and a damage word: the damaged ships are
 * (damage & 0x7f) * ships / 100 (at least 1), added to a per-slot total, and (damage >> 7) times that
 * is added to a per-slot weight. For a listed fleet other than the table record of `buf` the ships are
 * added to buf's counts (at most 0x7ffe) and cleared in the fleet, its five cargo dwords (+0x4c) are
 * added to buf's, and the fleet is deleted with 7:0x1d70(id, 0, 0xFFFF). At the end the table record
 * of buf gets the ship counts of buf, the damage words rebuilt from the totals (percent
 * (total * 100 + ships - 1) / ships in the low 7 bits, weight / total shifted left by 7 above it, 0
 * when there is no damage or no ship) and the cargo of buf; 9:0x5798(buf.id) and 32:0x5308(0x20001)
 * follow. */
DECOMP(7, 0x2230, merge_fleets, FAR_CDECL)
uint16_t merge_fleets(uint16_t buf)
{
  FRAME_ENTER_REGS(0x8e, 2);
  uint32_t weight[16];
  uint16_t damaged_total[16];
  memset(weight, 0, sizeof weight);
  memset(damaged_total, 0, sizeof damaged_total);
  struct Fleet *self = &NEAR_AT(struct Fleet, buf);
  uint32_t record = 0;
  uint16_t merged = 0;
  int16_t listed = 0;
  if ((int16_t)g_merge_fleet_count > 0) {
    uint16_t list_at = 0;
    do {
      uint16_t listed_id = NEAR_AT(uint16_ua, (uint16_t)(g_merge_fleet_indices + list_at));
      if (listed_id != 0xffff) {
        uint32_t fleet = fleet_by_id(listed_id);
        if (fleet != 0) {
          for (uint16_t k = 0; k < 16; k++) {
            struct Fleet *other = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
            uint16_t ships = other->ship_count[k];
            if (ships != 0) {
              uint16_t damage = other->damage[k];
              if (damage != 0) {
                int32_t damaged = (int32_t)(int16_t)(damage & FLEET_DAMAGE_PCT_MASK) * (int16_t)ships;
                uint16_t damaged16 = (uint16_t)idiv32(damaged, 100);
                if (damaged16 == 0) damaged16 = 1;
                damaged_total[k] = (uint16_t)(damaged_total[k] + damaged16);
                weight[k] += (uint32_t)(damage >> FLEET_DAMAGE_SHIFT) * (uint32_t)(int32_t)(int16_t)damaged16;
              }
              if (((other->id ^ self->id) & 0x1ff) != 0) {
                self->ship_count[k] = (uint16_t)(self->ship_count[k] + ships);
                if ((int16_t)self->ship_count[k] < 0) self->ship_count[k] = 0x7ffe;
                FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->ship_count[k] = 0;
              }
            }
          }
          const struct Fleet *other = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
          if (((other->id ^ self->id) & 0x1ff) == 0) {
            record = fleet;
          } else {
            for (uint16_t i = 0; i < FLEET_CARGO_WORDS; i++) fleet_cargo(self)[i] += fleet_cargo((struct Fleet *)other)[i];
            (void)CALL(delete_fleet, other->id, 0, 0xffff);
            merged++;
          }
        }
      }
      list_at = (uint16_t)(list_at + 2);
      listed++;
    } while (listed < (int16_t)g_merge_fleet_count);
  }
  struct Fleet *table_record = FAR_REC(struct Fleet, FP_SEG(record), FP_OFF(record));
  for (uint16_t k = 0; k < 16; k++) {
    uint16_t ships = self->ship_count[k];
    table_record->ship_count[k] = ships;
    if (damaged_total[k] == 0 || ships == 0) {
      table_record->damage[k] = 0;
    } else {
      int32_t total = (int32_t)(int16_t)damaged_total[k];
      int32_t percent = idiv32((int32_t)(uint32_t)(total * 100) + (int32_t)(int16_t)(uint16_t)(ships - 1), (int32_t)(int16_t)ships);
      int32_t average = idiv32((int32_t)weight[k], total);
      table_record->damage[k] = (uint16_t)((uint16_t)((uint16_t)average << FLEET_DAMAGE_SHIFT) | ((uint8_t)percent & FLEET_DAMAGE_PCT_MASK));
    }
  }
  memcpy(fleet_cargo(table_record), fleet_cargo(self), FLEET_CARGO_WORDS * sizeof(uint32_t));
  (void)CALL_ORIG(9, 0x5798, FAR_CDECL, 1, self->id);
  (void)CALL_ORIG(32, 0x5308, FAR_CDECL, 2, 1, 2);
  FRAME_LEAVE();
  return merged != 0 ? 1 : 0;
}

/* The decay constants of 7:0x0262 in DGROUP: 1.0, 0.001 and 0.0005 (doubles). */
enum { DS_F64_ONE = 0x1e98, DS_F64_THOUSANDTH = 0x1ea0, DS_F64_HALF_THOUSANDTH = 0x1ea8, DS_F32_DEFAULT_FACTOR = 0x1e94 };
static Fp80 ds_f64(uint16_t off)
{
  double value;
  memcpy(&value, LINN(off), sizeof value);
  return fp80_from_f64(value);
}
static void store_f32(uint16_t off, Fp80 value)
{
  float f = fp80_to_f32(value);
  memcpy(LINN(off), &f, sizeof f);
}

/* fleet_decay_factors_maybe: 7:0x0262 (Ghidra FUN_1030_0262), 246 bytes; x87 (fp80). ENTER 0x18,0; PUSH SI.
 * FAR CDECL (fleet, far pointer at [BP+6]; out_a, near pointer to a float at [BP+0xA]; out_b, near
 * pointer to a float at [BP+0xC], 0 = none); no result.
 * Name provisional. For a fleet of a player (owner != 0xFFFF) with ships of design slot 6 (the low 12 bits
 * of Fleet.ship_count[6]) the part record 9:0x1586 finds for that owner (the current player DS:0x14c is
 * set to the owner meanwhile; the record pointer comes back in the frame slot BP-0xC) gives w = the signed
 * word at +0x34, and n = the ships, at most the answer of 9:0x4d56(fleet, owner, 0) (a smaller or
 * negative answer replaces it). Then out_a = (1 - w * 0.001) ^ n and out_b = (1 - w * 0.0005) ^ n, both
 * through the C runtime pow (crt_pow_34_0d84) and rounded to floats; every other case gives out_a = 1.0 and
 * out_b = the float at DS:0x1e94 (1.0) when out_b is not null. */
DECOMP(7, 0x0262, fleet_decay_factors_maybe, FAR_CDECL)
void fleet_decay_factors_maybe(uint32_t fleet, uint16_t out_a, uint16_t out_b)
{
  FRAME_ENTER_REGS(0x18, 1);
  Fp80 result = fp80_from_i32(1);
  if (out_b != 0) NEAR_AT(uint32_ua, out_b) = NEAR_AT(uint32_ua, DS_F32_DEFAULT_FACTOR);
  const struct Fleet *record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
  if (record->owner != 0xffff && (record->ship_count[6] & 0xfff) != 0) {
    BP_LOCAL(uint16_ua, -6) = g_current_player;
    g_current_player = record->owner;
    uint16_t found = (uint16_t)CALL_ORIG(9, 0x1586, FAR_CDECL, 1, (uint16_t)(rt_bp - 0x10));
    if (found != 0) {
      record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
      int32_t ships = (int32_t)(record->ship_count[6] & 0xfff);
      int16_t limit = (int16_t)CALL_ORIG(9, 0x4d56, FAR_CDECL, 4, FP_OFF(fleet), FP_SEG(fleet), record->owner, 0);
      BP_LOCAL(uint16_ua, -8) = (uint16_t)limit;
      if ((int32_t)limit < ships) ships = (int32_t)limit;
      uint32_t part = BP_LOCAL(uint32_ua, -0xc);
      Fp80 weight = fp80_from_i16((int16_t)tech_record_word(part, 0x34));
      double weight_saved = fp80_to_f64(weight);
      Fp80 base = fp80_sub(ds_f64(DS_F64_ONE), fp80_mul(weight, ds_f64(DS_F64_THOUSANDTH)));
      result = crt_pow_34_0d84(base, fp80_from_i32(ships));
      if (out_b != 0) {
        Fp80 base_b = fp80_sub(ds_f64(DS_F64_ONE), fp80_mul(fp80_from_f64(weight_saved), ds_f64(DS_F64_HALF_THOUSANDTH)));
        store_f32(out_b, crt_pow_34_0d84(base_b, fp80_from_i32(ships)));
      }
    }
    g_current_player = BP_LOCAL(uint16_ua, -6);
  }
  store_f32(out_a, result);
  FRAME_LEAVE();
}

/* distance_between_places: 7:0x28ea (Ghidra FUN_1030_28ea), 99 bytes; x87. ENTER 0x1c,0; PUSH DI; PUSH SI.
 * FAR CDECL (x1, y1, x2, y2: signed words at [BP+6], [BP+8], [BP+0xA], [BP+0xC]); AX = 0x18fc.
 * The distance of the two positions: sqrt((x2 - x1)^2 + (y2 - y1)^2) through the C runtime's sqrt
 * (crt_sqrt_34_0d68), stored as a double at DS:0x18fc (the sum of the squares is a 32-bit sum, converted
 * as a signed dword). */
DECOMP(7, 0x28ea, distance_between_places, FAR_CDECL)
uint16_t distance_between_places(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
  int32_t dy = (int16_t)(uint16_t)(y2 - y1), dx = (int16_t)(uint16_t)(x2 - x1);
  uint32_t squares = (uint32_t)(dy * dy) + (uint32_t)(dx * dx);
  Fp80 root = crt_sqrt_34_0d68(fp80_from_i32((int32_t)squares));
  double distance = fp80_to_f64(root);
  memcpy(LINN(DS_DISTANCE_RESULT), &distance, sizeof distance);
  return DS_DISTANCE_RESULT;
}

/* fleet_main_design_slot_maybe: 7:0x27e4 (Ghidra FUN_1030_27e4), 120 bytes. ENTER 0x10,0; PUSH DI; PUSH SI
 * (a leaf). FAR CDECL (fleet, far pointer at [BP+6]; kinds, near pointer to a word at [BP+0xA], 0 = none);
 * AX = the design slot (0 to 15) with the most ships (the first one on a tie; 0x10 when no slot has
 * ships); *kinds = the number of slots with ships. A slot whose design hull word (the owner's design,
 * ShipDesign.hull) is 0x19 or 0x1a counts one ship less in the comparison, so it only wins against a
 * smaller number. Ship counts are signed words. */
DECOMP(7, 0x27e4, fleet_main_design_slot_maybe, FAR_CDECL)
uint16_t fleet_main_design_slot_maybe(uint32_t fleet, uint16_t kinds)
{
  uint16_t best_slot = 0x10, count_kinds = 0;
  int16_t best_ships = 0;
  const struct Fleet *record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(record->owner << 2) + DS_SHIP_DESIGNS));
  uint16_t design_at = FP_OFF(designs), ships_at = (uint16_t)(FP_OFF(fleet) + offsetof(struct Fleet, ship_count));
  for (uint16_t slot = 0; slot < 16; slot++) {
    int16_t ships = (int16_t)*FAR_REC(uint16_ua, FP_SEG(fleet), ships_at);
    if (ships > 0) {
      count_kinds++;
      if (ships > best_ships) {
        best_slot = slot;
        best_ships = ships;
        uint16_t hull = FAR_REC(struct ShipDesign, FP_SEG(designs), design_at)->hull;
        if (hull == HULL_WEIGHTED_DOWN_1 || hull == HULL_WEIGHTED_DOWN_2) best_ships--;
      }
    }
    design_at = (uint16_t)(design_at + sizeof(struct ShipDesign));
    ships_at = (uint16_t)(ships_at + 2);
  }
  if (kinds != 0) NEAR_AT(uint16_ua, kinds) = count_kinds;
  return best_slot;
}

/* design_cost_words_maybe: 7:0x3b60 (Ghidra FUN_1030_3b60), 62 bytes. ENTER 4,0; PUSH DI; PUSH SI (a leaf).
 * FAR CDECL (unused, word at [BP+6]; design, far pointer at [BP+8]; out, near pointer at [BP+0xC]); no
 * result. Copies the words at +0x2c, +0x2e, +0x30 of the ship design to out[0..2] and the word at +0x2a to
 * out[3] (the cost words of the design; no field of ShipDesign is proven for them yet). */
DECOMP(7, 0x3b60, design_cost_words_maybe, FAR_CDECL)
void design_cost_words_maybe(uint16_t unused, uint32_t design, uint16_t out)
{
  (void)unused;
  for (uint16_t i = 0; i < 3; i++)
    NEAR_AT(uint16_ua, out + 2 * i) = *FAR_REC(uint16_ua, FP_SEG(design), FP_OFF(design) + DESIGN_COST_WORDS_AT + 2 * i);
  NEAR_AT(uint16_ua, out + 6) = *FAR_REC(uint16_ua, FP_SEG(design), FP_OFF(design) + DESIGN_COST_EXTRA_AT);
}

/* scramble_char_maybe: 7:0x3ec2 (Ghidra FUN_1030_3ec2), 49 bytes. ENTER 4,0 (a leaf, no frame needed).
 * FAR CDECL (ch, a character in the low byte of the word at [BP+6]); DX:AX: AX = the character minus 'A' for
 * the capital letters, else minus 0x16 (signed byte arithmetic in 16 bits), with its low byte xored with 0x15
 * when that result is negative or below 0x20; DX = the sign extension (CWD) of the result before the xor, so
 * the answer is a signed 32-bit number whose low byte callers may xor again (7:0x3ef4 does). */
DECOMP(7, 0x3ec2, scramble_char_maybe, FAR_CDECL)
uint32_t scramble_char_maybe(uint16_t ch)
{
  int8_t c = (int8_t)ch;
  uint16_t value = (uint16_t)((c >= 'A' && c <= 'Z') ? (int16_t)c - 'A' : (int16_t)c - CHAR_BIAS_OTHER);
  uint16_t sign = (int16_t)value < 0 ? 0xffff : 0;
  if ((int16_t)value < 0 || value < CHAR_SMALL_LIMIT) value = (uint16_t)((value & 0xff00) | ((value & 0xff) ^ CHAR_XOR_KEY));
  return ((uint32_t)sign << 16) | value;
}

/* pack_count_with_exponent: 7:0x2ffe (Ghidra FUN_1030_2ffe), 48 bytes. PUSH BP; MOV BP,SP (a leaf).
 * FAR CDECL (value, dword at [BP+6]); AX = (n << 13) | (value >> 2n) & 0xffff, where n is the number of
 * divisions by 4 until the value is below 0x2000 (a 13-bit mantissa and a 3-bit exponent; the exponent
 * wraps in 16 bits like the original's SHL). */
DECOMP(7, 0x2ffe, pack_count_with_exponent, FAR_CDECL)
uint16_t pack_count_with_exponent(uint32_t value)
{
  uint16_t shifts = 0;
  while ((value >> 16) != 0 || (value & COUNT_MANTISSA_OVERFLOW_MASK) != 0) {
    value >>= 2;
    shifts++;
  }
  return (uint16_t)((uint16_t)(shifts << 13) | (uint16_t)value);
}

/* fleet_hull_term_total_maybe: 7:0x3726 (Ghidra FUN_1030_3726), 268 bytes. ENTER 0x1e,0; PUSH DI; PUSH SI.
 * FAR CDECL (fleet, far pointer at [BP+6]; level, signed word at [BP+0xA]; factor, dword at [BP+0xC]);
 * DX:AX = a 32-bit total (0 for a level above 10).
 * Name provisional. For every design slot of the fleet with ships (the owner's design of that slot; its
 * first part slot gives the item index of a hull table record, 2:0x50a2, and its count byte c): when
 * level <= 8, with the record words w[j] at +0x36 + 2 * level + 2 * j: nothing is added when w[0] is not
 * zero, else c, plus 2c when w[1] is zero, plus 3c when w[2] is also zero, plus 4c when level < 8 and w[3]
 * is also zero; the slot adds (signed ship count) * that sum. The result is the total times `factor`
 * (32-bit wrap). */
DECOMP(7, 0x3726, fleet_hull_term_total_maybe, FAR_CDECL)
uint32_t fleet_hull_term_total_maybe(uint32_t fleet, int16_t level, int32_t factor)
{
  FRAME_ENTER_REGS(0x1e, 2);
  uint32_t total = 0;
  if (level > 10) {
    FRAME_LEAVE();
    return 0;
  }
  const struct Fleet *record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(record->owner << 2) + DS_SHIP_DESIGNS));
  uint16_t design_at = FP_OFF(designs), ships_at = (uint16_t)(FP_OFF(fleet) + offsetof(struct Fleet, ship_count));
  for (uint16_t left = 16; left != 0; left--) {
    if (*FAR_REC(uint16_ua, FP_SEG(fleet), ships_at) != 0) {
      uint8_t item = FAR_REC(struct ShipDesign, FP_SEG(designs), design_at)->slots[0].item;
      uint32_t table = CALL(kind1_record, item);
      uint16_t words_at = (uint16_t)(FP_OFF(table) + HULL_RECORD_WORDS_AT);
      uint32_t sum = 0;
      if (level <= 8) {
        const uint16_t *w = FAR_REC(uint16_ua, FP_SEG(table), (uint16_t)(words_at + 2 * level));
        uint8_t count = FAR_REC(struct ShipDesign, FP_SEG(designs), design_at)->slots[0].count;
        uint16_t w0 = w[0], w1 = *FAR_REC(uint16_ua, FP_SEG(table), (uint16_t)(words_at + 2 * level + 2));
        uint16_t w2 = *FAR_REC(uint16_ua, FP_SEG(table), (uint16_t)(words_at + 2 * level + 4));
        uint16_t w3 = *FAR_REC(uint16_ua, FP_SEG(table), (uint16_t)(words_at + 2 * level + 6));
        if (w0 == 0) {
          sum = count;
          if (w1 == 0) {
            sum += 2u * count;
            if (w2 == 0) {
              sum += 3u * count;
              if (level < 8 && w3 == 0) sum += 4u * count;
            }
          }
        }
        total += (uint32_t)((int32_t)(int16_t)*FAR_REC(uint16_ua, FP_SEG(fleet), ships_at)) * sum;
      }
    }
    ships_at = (uint16_t)(ships_at + 2);
    design_at = (uint16_t)(design_at + sizeof(struct ShipDesign));
  }
  FRAME_LEAVE();
  return total * (uint32_t)factor;
}

/* design_usable_by_player_maybe: 7:0x4d22 (Ghidra FUN_1030_4d22), 170 bytes. ENTER 0xe,0; PUSH DI; PUSH SI.
 * FAR CDECL (design, far pointer at [BP+6]; player, word at [BP+0xA]); AX = 1 when the player may use the
 * design, else 0. With the current player (DS:0x14c) set to `player` meanwhile (and restored), the hull
 * (kind 0x4000 with the hull word as index when it is below 0x20, else kind 0x400 with hull - 0x20) and
 * every slot with a non-zero count (the slot dword as the request) must be accepted by 2:0x50f8 (answer
 * 1). The request is the frame slot BP-0xE. */
DECOMP(7, 0x4d22, design_usable_by_player_maybe, FAR_CDECL)
uint16_t design_usable_by_player_maybe(uint32_t design, uint16_t player)
{
  FRAME_ENTER_REGS(0xe, 2);
  BP_LOCAL(uint16_ua, -6) = g_current_player;
  uint16_t hull = FAR_REC(struct ShipDesign, FP_SEG(design), FP_OFF(design))->hull;
  uint8_t index;
  if ((int16_t)hull < HULL_FIRST_STARBASE) {
    BP_LOCAL(uint16_ua, -0xe) = TECH_KIND_SHIP_HULL;
    index = (uint8_t)hull;
  } else {
    BP_LOCAL(uint16_ua, -0xe) = TECH_KIND_STARBASE_HULL;
    index = (uint8_t)(hull - HULL_FIRST_STARBASE);
  }
  BP_LOCAL(uint16_ua, -0xc) = (uint16_t)((uint16_t)(BP_LOCAL(uint8_t, -0xb) << 8) | index);
  g_current_player = player;
  bool usable = CALL16(check_item_usable, (uint16_t)(rt_bp - 0xe)) == 1;
  for (uint16_t i = 0; usable && (uint16_t)(FAR_REC(struct ShipDesign, FP_SEG(design), FP_OFF(design))->slot_count) > i; i++) {
    struct DesignSlot slot = FAR_REC(struct ShipDesign, FP_SEG(design), FP_OFF(design))->slots[i];
    if (slot.count != 0) {
      BP_LOCAL(struct DesignSlot, -0xe) = slot;
      usable = CALL16(check_item_usable, (uint16_t)(rt_bp - 0xe)) == 1;
    }
  }
  g_current_player = BP_LOCAL(uint16_ua, -6);
  FRAME_LEAVE();
  return usable ? 1 : 0;
}

/* find_equal_design_maybe: 7:0x4dcc (Ghidra FUN_1030_4dcc), 253 bytes. ENTER 0x14,0; PUSH DI; PUSH SI
 * (a leaf). FAR CDECL (design, far pointer at [BP+6]; player, word at [BP+0xA]); AX = the number
 * (0 to 15) of the first design of the player's table (DS:0xBE + 4 * player) that is in use (flag bit 1
 * clear), has bit 7 of byte +0x7c set and equals `design`: same hull word, same slot count and, slot by
 * slot, the same count and item bytes and category word (a slot of the given design with count 0 matches
 * anything); 0xFFFF when there is none. */
DECOMP(7, 0x4dcc, find_equal_design_maybe, FAR_CDECL)
uint16_t find_equal_design_maybe(uint32_t design, uint16_t player)
{
  uint32_t table = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(player << 2) + DS_SHIP_DESIGNS));
  uint16_t candidate_at = FP_OFF(table);
  for (uint16_t number = 0; (int16_t)number < 16; number++, candidate_at = (uint16_t)(candidate_at + sizeof(struct ShipDesign))) {
    const struct ShipDesign *candidate = FAR_REC(struct ShipDesign, FP_SEG(table), candidate_at);
    const struct ShipDesign *given = FAR_REC(struct ShipDesign, FP_SEG(design), FP_OFF(design));
    if ((candidate->flags & DESIGN_FLAG_FREE) != 0 || (candidate->flags & DESIGN_FLAG_IN_USE_MAYBE) == 0) continue;
    if (candidate->hull != given->hull || candidate->slot_count != given->slot_count) continue;
    uint16_t same = 0;
    while (same < given->slot_count) {
      given = FAR_REC(struct ShipDesign, FP_SEG(design), FP_OFF(design));
      candidate = FAR_REC(struct ShipDesign, FP_SEG(table), candidate_at);
      const struct DesignSlot *a = &given->slots[same], *b = &candidate->slots[same];
      uint16_t a_tail = (uint16_t)(a->item | (a->count << 8)), b_tail = (uint16_t)(b->item | (b->count << 8));
      uint16_t difference = (uint16_t)(a_tail ^ b_tail);
      if ((difference >> 8) != 0) break;
      if ((a_tail >> 8) != 0 && ((difference & 0xff) != 0 || a->category != b->category)) break;
      same++;
    }
    if (FAR_REC(struct ShipDesign, FP_SEG(design), FP_OFF(design))->slot_count == same) return number;
  }
  return 0xffff;
}

/* draw_position_marker: 7:0x4eca (Ghidra FUN_1030_4eca), 202 bytes. PUSH BP; MOV BP,SP; PUSH DI; PUSH SI.
 * FAR CDECL (hdc, x, y, large; words at [BP+6], [BP+8], [BP+0xA], [BP+0xC]); no result. Paints a marker
 * around (x, y) with black bars (PatBlt BLACKNESS): three overlapping bars (7x3, 3x7 and 5x5) for a
 * small marker, four (11x5, 5x11, 9x7 and 7x9) when `large` is not zero. */
DECOMP(7, 0x4eca, draw_position_marker, FAR_CDECL)
void draw_position_marker(uint16_t hdc, int16_t x, int16_t y, uint16_t large)
{
  FRAME_ENTER_REGS(0, 2);
  if (large == 0) {
    (void)PatBlt(hdc, (int16_t)(x - 3), (int16_t)(y - 1), 7, 3, BLACKNESS);
    (void)PatBlt(hdc, (int16_t)(x - 1), (int16_t)(y - 3), 3, 7, BLACKNESS);
    (void)PatBlt(hdc, (int16_t)(x - 2), (int16_t)(y - 2), 5, 5, BLACKNESS);
  } else {
    (void)PatBlt(hdc, (int16_t)(x - 5), (int16_t)(y - 2), 11, 5, BLACKNESS);
    (void)PatBlt(hdc, (int16_t)(x - 2), (int16_t)(y - 5), 5, 11, BLACKNESS);
    (void)PatBlt(hdc, (int16_t)(x - 4), (int16_t)(y - 3), 9, 7, BLACKNESS);
    (void)PatBlt(hdc, (int16_t)(x - 3), (int16_t)(y - 4), 7, 9, BLACKNESS);
  }
  FRAME_LEAVE();
}

/* design_display_name: 7:0x3b9e (Ghidra FUN_1030_3b9e), 309 bytes. ENTER 0xa,0; PUSH DI; PUSH SI.
 * FAR CDECL (player, word at [BP+6]; number, design number at [BP+8]; out, near pointer to a text buffer at
 * [BP+0xA]); no result. Copies the name of design `number` of the player (DS:0xBE + 4 * player) to `out`
 * ("" for a free design). For a player other than the current one, when other in-use designs of that
 * player have the same name, " (n)" is appended: n is 1 plus the number of same-named designs before this
 * one, the number written by 8:0xb168(n, buffer) and the ")" copied from DS:0x559. */
DECOMP(7, 0x3b9e, design_display_name, FAR_CDECL)
void design_display_name(uint16_t player, uint16_t number, uint16_t out)
{
  FRAME_ENTER_REGS(0xa, 2);
  uint16_t table_at = (uint16_t)((uint16_t)(player << 2) + DS_SHIP_DESIGNS);
  uint32_t designs = NEAR_AT(uint32_ua, table_at);
  uint16_t design_at = (uint16_t)(FP_OFF(designs) + (uint16_t)(number * sizeof(struct ShipDesign)));
  uint8_t *text = LINN(out);
  if ((FAR_REC(struct ShipDesign, FP_SEG(designs), design_at)->flags & DESIGN_FLAG_FREE) != 0) {
    *text = 0;
    FRAME_LEAVE();
    return;
  }
  const uint8_t *name = FAR_REC(uint8_t, FP_SEG(designs), design_at + offsetof(struct ShipDesign, name));
  memcpy(text, name, (size_t)text_length(name) + 1);
  if (player != g_current_player) {
    int16_t ordinal = 1, same = 0;
    uint16_t other_at = 0;
    for (int16_t other = 0; (int16_t)other_at < (int16_t)(16 * sizeof(struct ShipDesign)); other++, other_at = (uint16_t)(other_at + sizeof(struct ShipDesign))) {
      uint32_t table = NEAR_AT(uint32_ua, table_at);
      if (other != (int16_t)number &&
          (FAR_REC(struct ShipDesign, FP_SEG(table), FP_OFF(table) + other_at)->flags & DESIGN_FLAG_FREE) == 0) {
        const uint8_t *other_name = FAR_REC(uint8_t, FP_SEG(table), FP_OFF(table) + other_at + offsetof(struct ShipDesign, name));
        if (same_text(LINN(out), other_name)) {
          same++;
          if (other < (int16_t)number) ordinal++;
        }
      }
    }
    if (same != 0) {
      uint16_t length = text_length(LINN(out));
      ((uint8_t *)LINN(out))[length] = ' ';
      ((uint8_t *)LINN(out))[length + 1] = '(';
      (void)CALL_ORIG(8, 0xb168, FAR_CDECL, 2, (uint16_t)ordinal, (uint16_t)(out + length + 2));
      memcpy((uint8_t *)LINN(out) + text_length(LINN(out)), LINN(DS_STR_CLOSE_PAREN), 2);
    }
  }
  FRAME_LEAVE();
}

/* paint_star_field: 7:0x3cd4 (Ghidra FUN_1030_3cd4), 494 bytes. ENTER 0x22,0; PUSH DI; PUSH SI.
 * FAR CDECL (hdc, word at [BP+6]; rect, near pointer to a RECT at [BP+8]); no result. Paints a random
 * star field into the rectangle shrunk by 3 pixels on every side (InflateRect(-3, -3) on the frame copy
 * BP-0x22): the generator is seeded with 8:0x0000(0x000b, 0x0011) and, per area / divisor stars of five
 * kinds (1x1 opaque ExtTextOut rectangles in the colours of the table at 7:0x7d) and per area / divisor + 1
 * sparks of four kinds (a 3x3 square in the first colour with a plus sign in the second, painted as
 * SetBkColor + ExtTextOut(ETO_OPAQUE) and InflateRect(-1, 0) / (1, -1)), each at 8:0x8730(width) +
 * left, 8:0x8730(height) + top; 8:0x8654 ends the sequence. The star rectangle is the frame slot
 * BP-0x1A. */
DECOMP(7, 0x3cd4, paint_star_field, FAR_CDECL)
void paint_star_field(uint16_t hdc, uint16_t rect)
{
  FRAME_ENTER_REGS(0x22, 2);
  const uint16_t field_bp = (uint16_t)(rt_bp - 0x22), star_bp = (uint16_t)(rt_bp - 0x1a);
  *(struct Rect16 *)LIN(MK_FP(rt_ss, field_bp)) = NEAR_AT(struct Rect16, rect);
  (void)CALL_ORIG(8, 0x0000, FAR_CDECL, 2, STAR_SEED_LOW, STAR_SEED_HIGH);
  InflateRect(MK_FP(rt_ss, field_bp), -3, -3);
  struct Rect16 *field = (struct Rect16 *)LIN(MK_FP(rt_ss, field_bp));
  int16_t height = (int16_t)(field->bottom - field->top), width = (int16_t)(field->right - field->left);
  int32_t area = (int32_t)width * height;
#define STAR_RECT ((struct Rect16 *)LIN(MK_FP(rt_ss, star_bp)))
  for (uint16_t k = 0; k < 5; k++) {
    int16_t count = (int16_t)idiv32(area, (int32_t)star_divisor[k]);
    for (int16_t left_to_do = count; count > 0 && left_to_do != 0; left_to_do--) {
      uint16_t x = (uint16_t)(CALL16(random_below, (uint16_t)width) + (uint16_t)field->left);
      uint16_t y = (uint16_t)(CALL16(random_below, (uint16_t)height) + (uint16_t)field->top);
      STAR_RECT->left = (int16_t)x;
      STAR_RECT->top = (int16_t)y;
      STAR_RECT->right = (int16_t)(x + 1);
      STAR_RECT->bottom = (int16_t)(y + 1);
      (void)SetBkColor(hdc, star_color[k]);
      (void)ExtTextOut(hdc, 0, 0, ETO_OPAQUE, MK_FP(rt_ss, star_bp), 0, 0, 0);
    }
  }
  for (uint16_t k = 0; k < 4; k++) {
    int16_t count = (int16_t)(idiv32(area, (int32_t)spark_divisor[k]) + 1);
    for (int16_t left_to_do = count; count > 0 && left_to_do != 0; left_to_do--) {
      uint16_t x = (uint16_t)(CALL16(random_below, (uint16_t)width) + (uint16_t)field->left);
      uint16_t y = (uint16_t)(CALL16(random_below, (uint16_t)height) + (uint16_t)field->top);
      STAR_RECT->left = (int16_t)x;
      STAR_RECT->top = (int16_t)y;
      STAR_RECT->right = (int16_t)(x + 3);
      STAR_RECT->bottom = (int16_t)(y + 3);
      (void)SetBkColor(hdc, spark_color_base[k]);
      (void)ExtTextOut(hdc, 0, 0, ETO_OPAQUE, MK_FP(rt_ss, star_bp), 0, 0, 0);
      (void)SetBkColor(hdc, spark_color_cross[k]);
      InflateRect(MK_FP(rt_ss, star_bp), -1, 0);
      (void)ExtTextOut(hdc, 0, 0, ETO_OPAQUE, MK_FP(rt_ss, star_bp), 0, 0, 0);
      InflateRect(MK_FP(rt_ss, star_bp), 1, -1);
      (void)ExtTextOut(hdc, 0, 0, ETO_OPAQUE, MK_FP(rt_ss, star_bp), 0, 0, 0);
    }
  }
#undef STAR_RECT
  (void)CALL_ORIG(8, 0x8654, FAR_CDECL, 0);
  FRAME_LEAVE();
}

/* check_registration_key: 7:0x3ef4 (Ghidra FUN_1030_3ef4), 549 bytes. ENTER 0x2a,0; PUSH DI; PUSH SI.
 * FAR CDECL (key, near pointer to the key characters at [BP+6]; out, near pointer to a dword at [BP+8],
 * 0 = none); AX = 1 when the key is valid, else 0.
 * The check of a registration key: the characters 0, 1, 4, 7 and 3 become the number
 * (((c0 * 36 + c1) * 36 + c4) * 36 + c7) * 36 + c3 through 7:0x3ec2 (the first one has the byte xor of
 * 7:0x3ec2 undone); that number is stored through `out`, seeds the game's random generator
 * (8:0x0000(0x000b, 0x0011), 8:0x86cc(number)) and, from its signed shift right by 14, three bytes are
 * drawn (each after (shifted & 0xf) + 1 draws of 8:0x8730(0x100) are thrown away, the shift moving by 4
 * each time) into a 24-bit number; the characters 2, 5 and 6 must be its first three base-36 digits
 * (remainders of signed divisions by 36 through 7:0x3ec2). 8:0x8654 ends the random sequence. */
DECOMP(7, 0x3ef4, check_registration_key, FAR_CDECL)
uint16_t check_registration_key(uint16_t key, uint16_t out)
{
  FRAME_ENTER_REGS(0x2a, 2);
#define KEY_CHAR(i) ((uint16_t)NEAR_AT(uint8_t, (uint16_t)(key + (i))))
  uint32_t number = scramble_char_maybe(KEY_CHAR(0));
  if ((int16_t)(number >> 16) < 0 || ((int16_t)(number >> 16) == 0 && (uint16_t)number < CHAR_SMALL_LIMIT))
    number = (number & 0xffffff00u) | ((number & 0xff) ^ CHAR_XOR_KEY);
  number = number * KEY_BASE + scramble_char_maybe(KEY_CHAR(1));
  number = number * KEY_BASE + scramble_char_maybe(KEY_CHAR(4));
  number = number * KEY_BASE + scramble_char_maybe(KEY_CHAR(7));
  number = number * KEY_BASE + scramble_char_maybe(KEY_CHAR(3));
  if (out != 0) NEAR_AT(uint32_ua, out) = number;
  (void)CALL_ORIG(8, 0x0000, FAR_CDECL, 2, 0x000b, 0x0011);
  (void)CALL_ORIG(8, 0x86cc, FAR_CDECL, 2, (uint16_t)number, (uint16_t)(number >> 16));
  int32_t shifted = (int32_t)number >> 14;
  uint32_t drawn = 0;
  for (uint16_t round = 0; round < 3; round++) {
    for (int32_t skip = (int32_t)((uint8_t)shifted & 0xf); skip >= 0; skip--) (void)CALL(random_below, KEY_RANDOM_RANGE);
    int16_t byte = CALLS(random_below, KEY_RANDOM_RANGE);
    drawn = (drawn << 8) + (uint32_t)(int32_t)byte;
    shifted >>= 4;
  }
  (void)CALL_ORIG(8, 0x8654, FAR_CDECL, 0);
  bool valid = scramble_char_maybe(KEY_CHAR(2)) == (uint32_t)((int32_t)drawn % KEY_BASE);
  if (valid) {
    int32_t rest = (int32_t)drawn / KEY_BASE;
    valid = scramble_char_maybe(KEY_CHAR(5)) == (uint32_t)(rest % KEY_BASE);
    if (valid) valid = scramble_char_maybe(KEY_CHAR(6)) == (uint32_t)((rest / KEY_BASE) % KEY_BASE);
  }
#undef KEY_CHAR
  FRAME_LEAVE();
  return valid ? 1 : 0;
}

enum { HULL_CLASS_MASK = 0x3c, HULL_CLASS_SHIFT = 2, HULL_RECORD_CLASS_AT = 0x7c };
/* fleet_hull_class_test_maybe: 7:0x411a (Ghidra FUN_1030_411a), 429 bytes. ENTER 6,0; PUSH DI; PUSH SI.
 * FAR CDECL (fleet, far pointer at [BP+6]; test, word at [BP+0xA]; other, word at [BP+0xC]); AX = 1 or 0.
 * Name provisional. Looks through the 16 ship slots with ships: the hull class of a slot is bits 2 to 5
 * of byte +0x7c of the hull record 2:0x507c answers for the hull word of the owner's design of that slot.
 *   test 3: 1 when a slot has a class of 2 to 4; test 5: 1 when no slot does (the inverse);
 *   test 4: 1 when a slot has class 1 or 5; test 6: class 7; test 7: class 1;
 *   any other test: 1 when `other` is 0, else 0. */
DECOMP(7, 0x411a, fleet_hull_class_test_maybe, FAR_CDECL)
uint16_t fleet_hull_class_test_maybe(uint32_t fleet, uint16_t test, uint16_t other)
{
  FRAME_ENTER_REGS(6, 2);
  if (test < 3 || test > 7) {
    FRAME_LEAVE();
    return other == 0 ? 1 : 0;
  }
  uint16_t slot = 0;
  for (uint16_t design_at = 0; (int16_t)design_at < (int16_t)(16 * sizeof(struct ShipDesign));
       design_at = (uint16_t)(design_at + sizeof(struct ShipDesign)), slot++) {
    const struct Fleet *record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
    if (record->ship_count[slot] == 0) continue;
    uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(record->owner << 2) + DS_SHIP_DESIGNS));
    uint16_t hull = *FAR_REC(uint16_ua, FP_SEG(designs), FP_OFF(designs) + design_at);
    uint32_t hull_record = CALL(kind4000_400_record, hull);
    uint16_t class_bits = (uint16_t)(*FAR_REC(uint8_t, FP_SEG(hull_record), FP_OFF(hull_record) + HULL_RECORD_CLASS_AT) & HULL_CLASS_MASK);
    uint16_t hull_class = (uint16_t)(class_bits >> HULL_CLASS_SHIFT);
    bool hit;
    if (test == 3 || test == 5) hit = hull_class >= 2 && hull_class <= 4;
    else if (test == 4) hit = hull_class == 1 || hull_class == 5;
    else if (test == 6) hit = hull_class == 7;
    else hit = hull_class == 1;
    if (hit) break;
  }
  bool found = slot != 16;
  FRAME_LEAVE();
  return (test == 5) == found ? 0 : 1;
}

/* fleet_total_mass: 7:0x4c90 (Ghidra FUN_1030_4c90), 145 bytes. ENTER 0x12,0; PUSH DI; PUSH SI (a leaf).
 * FAR CDECL (fleet, far pointer at [BP+6]); DX:AX = the fleet's mass: for every ship slot with a positive
 * count the count times ShipDesign.mass of the owner's design, plus the four cargo dwords of the fleet
 * (Fleet.cargo, +0x4c; the fuel dword behind them is not added). */
DECOMP(7, 0x4c90, fleet_total_mass, FAR_CDECL)
uint32_t fleet_total_mass(uint32_t fleet)
{
  uint32_t total = 0;
  const struct Fleet *record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(record->owner << 2) + DS_SHIP_DESIGNS));
  uint16_t mass_at = (uint16_t)(FP_OFF(designs) + offsetof(struct ShipDesign, mass));
  for (uint16_t slot = 0; slot < 16; slot++) {
    int16_t ships = (int16_t)FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->ship_count[slot];
    if (ships > 0) total += (uint32_t)ships * (uint32_t)*FAR_REC(uint16_ua, FP_SEG(designs), mass_at);
    mass_at = (uint16_t)(mass_at + sizeof(struct ShipDesign));
  }
  for (uint16_t i = 0; i < 4; i++) total += FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->cargo[i];
  return total;
}

enum {
  WAYPOINT_FLAG_FLEET_KEPT_MAYBE = 0x2000, /* bit 13 of the word: the fleet target is not looked up again */
  FLEET_FLAG_WAYPOINT_SELF_MAYBE = 0x80,   /* Fleet.flags bit 7 */
  FLEET_STATE_AT = 0x76,                   /* a byte of Fleet.fld_74 */
  FLEET_STATE_FOLLOWED_ELSEWHERE_MAYBE = 0x20,
  FLEET_STATE_FOLLOWED = 0x40,
  FLEET_COORD_LOW = 1000,                  /* the lowest x and y; the highest is DS:0xB0 + 1000 */
  FLEET_ID_GROUP_MASK = 0xfe00,
  MESSAGE_FLEET_WAYPOINT_LOST = 0xf8,
  BATTLE_PLAN_CLASS_NIBBLE_AT = 2,         /* BattlePlan byte +2: its low nibble is the hull class 7:0x411a asks for */
  MAPOBJ_SEEN_MASK_AT = 8                  /* MapObject.seen_mask: bit (1 << owner) = seen by that player */
};
static inline uint16_t random_below(uint16_t limit)
{
  return CALL16(random_below, limit);
}
static inline struct Waypoint *waypoint_at(FARPTR list, uint16_t at)
{
  return FAR_REC(struct Waypoint, FP_SEG(list), (uint16_t)(FP_OFF(list) + sizeof(struct WaypointListHdr) + at));
}
static inline uint32_t waypoint_position(const struct Waypoint *waypoint)
{
  return (uint32_t)waypoint->x | ((uint32_t)waypoint->y << 16);
}
static inline uint8_t *fleet_state(uint32_t fleet)
{
  return FAR_REC(uint8_t, FP_SEG(fleet), FP_OFF(fleet) + FLEET_STATE_AT);
}
/* fix_fleet_waypoints_maybe: 7:0x42c8 (Ghidra FUN_1030_42c8), 1075 bytes. ENTER 0x30,0; PUSH DI; PUSH SI.
 * FAR CDECL (no arguments). Name provisional. For every fleet of the table (DS:0xBA, count DS:0x553A; the walk
 * ends at the first null entry) it makes the waypoint list agree with the fleet:
 *   - waypoint 0 (unless it already targets a planet or has task 1 or 4, or the fleet has bit 7 of Fleet.flags
 *     set) is turned into "the planet the fleet is at" (Fleet.planet_id) or "deep space" (planet_id 0xffff, target 0);
 *   - a fleet that is not empty (Fleet.flags bit 2) has its x and y brought into 1000 to DS:0xB0 + 1000, in the
 *     fleet and in waypoint 0;
 *   - every later waypoint (from index 1, or from 0 when Fleet.flags bit 7 is set) that targets a map object
 *     (kind 8) takes the object's position, or becomes deep space with its own index as target (and a message
 *     6:0x7344(owner, 0xf8, ...) is posted) when the object is gone or is a kind-0x40 object the owner has not
 *     seen at another position; one that targets a fleet (kind 2, bit 13 of the high byte clear) takes that
 *     fleet's position when the fleet (7:0x14a8) is still where the waypoint is, else follows the fleet that
 *     is at the waypoint's position, has the same upper seven id bits, passes the hull class test 7:0x411a with
 *     the owner's battle plan byte +2 low nibble and weighs most (7:0x4c90; a tie goes to a draw of 8:0x8730(2)),
 *     falling back to a random one of the fleets at that position. The followed fleet gets bit 6 of byte +0x76.
 * Fleet.waypoints is a WaypointListHdr then Waypoint[count]. */
DECOMP(7, 0x42c8, fix_fleet_waypoints_maybe, FAR_CDECL)
void fix_fleet_waypoints_maybe(void)
{
  FRAME_ENTER_REGS(0x30, 2);
  int16_t fleet_number = 0;
  if ((int16_t)g_fleet_count > 0) {
    uint16_t table_at = 0;
    do {
      uint32_t fleet_ptr = *FAR_REC(uint32_ua, fleet_table_seg(), (uint16_t)(fleet_table_off() + table_at));
      if (fleet_ptr == 0) break;
      struct Fleet *fleet = FAR_REC(struct Fleet, FP_SEG(fleet_ptr), FP_OFF(fleet_ptr));
      struct Waypoint *first = waypoint_at(fleet->waypoints, 0);
      if ((first->flags & WAYPOINT_TARGET_MASK) != WAYPOINT_TARGET_PLANET && (first->flags & WAYPOINT_TASK_MASK) != 1 &&
          (first->flags & WAYPOINT_TASK_MASK) != 4 && (fleet->flags & FLEET_FLAG_WAYPOINT_SELF_MAYBE) == 0) {
        if (fleet->planet_id == 0xffff) {
          first->flags = (uint16_t)((first->flags & ~WAYPOINT_TARGET_MASK) | WAYPOINT_TARGET_SPACE);
          first->target_id = 0;
        } else {
          first->flags = (uint16_t)((first->flags & ~WAYPOINT_TARGET_MASK) | WAYPOINT_TARGET_PLANET);
          first->target_id = fleet->planet_id;
        }
      }
      if ((fleet->flags & FLEET_FLAG_EMPTY) == 0) {
        uint16_t high = (uint16_t)(g_universe_size + FLEET_COORD_LOW);
        if ((int16_t)fleet->x < FLEET_COORD_LOW) {
          fleet->x = FLEET_COORD_LOW;
          first->x = FLEET_COORD_LOW;
        } else if ((int16_t)high < (int16_t)fleet->x) {
          fleet->x = high;
          first->x = high;
        }
        if ((int16_t)fleet->y < FLEET_COORD_LOW) {
          fleet->y = FLEET_COORD_LOW;
          first->y = FLEET_COORD_LOW;
        } else if ((int16_t)high < (int16_t)fleet->y) {
          fleet->y = high;
          first->y = high;
        }
        if ((int16_t)fleet->waypoint_count > 1 || (fleet->flags & FLEET_FLAG_WAYPOINT_SELF_MAYBE) != 0) {
          uint16_t index = (fleet->flags & FLEET_FLAG_WAYPOINT_SELF_MAYBE) == 0 ? 1 : 0;
          uint16_t waypoint_at_offset = (uint16_t)(index * sizeof(struct Waypoint));
          if ((int16_t)index < (int16_t)fleet->waypoint_count) {
            do {
              struct Waypoint *waypoint = waypoint_at(fleet->waypoints, waypoint_at_offset);
              uint32_t position = waypoint_position(waypoint);
              if ((waypoint->flags & WAYPOINT_TARGET_MASK) == WAYPOINT_TARGET_MAP_OBJECT) {
                uint32_t object_ptr = CALL(map_object_by_id, waypoint->target_id);
                const struct MapObject *object = object_ptr == 0 ? NULL : FAR_REC(struct MapObject, FP_SEG(object_ptr), FP_OFF(object_ptr));
                bool gone = object == NULL;
                if (!gone && map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_4000) {
                  uint16_t seen = *FAR_REC(uint16_ua, FP_SEG(object_ptr), FP_OFF(object_ptr) + MAPOBJ_SEEN_MASK_AT);
                  uint16_t owner_bit = (uint16_t)(1u << (fleet->owner & 0x1f));
                  gone = (seen & owner_bit) == 0 && object->xy != position;
                }
                if (!gone) {
                  waypoint->x = (uint16_t)(object->xy & 0xffff);
                  waypoint->y = (uint16_t)(object->xy >> 16);
                } else {
                  if (object_ptr != 0)
                    (void)CALL(add_message, fleet->owner, MESSAGE_FLEET_WAYPOINT_LOST, (uint16_t)(fleet->id | 0x8000), fleet->id, 0, 0, 0, 0, 0, 0);
                  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TARGET_MASK) | WAYPOINT_TARGET_SPACE);
                  waypoint->target_id = index;
                }
              } else if ((waypoint->flags & WAYPOINT_TARGET_MASK) == WAYPOINT_TARGET_FLEET &&
                         (waypoint->flags & WAYPOINT_FLAG_FLEET_KEPT_MAYBE) == 0) {
                uint32_t target_ptr = CALL(fleet_by_id, waypoint->target_id);
                const struct Fleet *target = target_ptr == 0 ? NULL : FAR_REC(struct Fleet, FP_SEG(target_ptr), FP_OFF(target_ptr));
                if (target != NULL && target->xy == position &&
                    ((*fleet_state(target_ptr) & FLEET_STATE_FOLLOWED_ELSEWHERE_MAYBE) == 0 || target->owner == fleet->owner)) {
                  *fleet_state(target_ptr) |= FLEET_STATE_FOLLOWED;
                } else {
                  uint32_t fallback = 0, best = 0, best_mass = 0;
                  uint16_t id_group = (uint16_t)(waypoint->target_id & FLEET_ID_GROUP_MASK);
                  uint32_t plans = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(fleet->owner << 2) + DS_BATTLE_PLAN_PTRS));
                  uint16_t wanted_class = (uint16_t)(*FAR_REC(uint8_t, FP_SEG(plans), (uint16_t)(FP_OFF(plans) + fleet->battle_plan * sizeof(struct BattlePlan) + BATTLE_PLAN_CLASS_NIBBLE_AT)) & 0xf);
                  uint16_t matches = 0;
                  int16_t candidate_number = 0;
                  uint16_t candidate_at = 0;
                  if ((int16_t)g_fleet_count > 0) {
                    do {
                      uint32_t candidate_ptr = *FAR_REC(uint32_ua, fleet_table_seg(), (uint16_t)(fleet_table_off() + candidate_at));
                      if (candidate_ptr == 0) break;
                      struct Fleet *candidate = FAR_REC(struct Fleet, FP_SEG(candidate_ptr), FP_OFF(candidate_ptr));
                      if (candidate->xy == position && (candidate->id & FLEET_ID_GROUP_MASK) == id_group) {
                        if (CALL(fleet_hull_class_test_maybe, (uint16_t)FP_OFF(candidate_ptr), (uint16_t)FP_SEG(candidate_ptr), wanted_class, 1) & 0xffff) {
                          uint32_t mass = CALL(fleet_total_mass, (uint16_t)FP_OFF(candidate_ptr), (uint16_t)FP_SEG(candidate_ptr));
                          if ((int32_t)mass > (int32_t)best_mass || (mass == best_mass && random_below(2) == 0)) {
                            best_mass = mass;
                            best = candidate_ptr;
                          }
                        }
                        matches++;
                        if (random_below(matches) == 0 &&
                            (matches == 1 || (*fleet_state(candidate_ptr) & FLEET_STATE_FOLLOWED) == 0 || random_below(2) != 0))
                          fallback = candidate_ptr;
                      }
                      candidate_at = (uint16_t)(candidate_at + 4);
                      candidate_number++;
                    } while (candidate_number < (int16_t)g_fleet_count);
                  }
                  uint32_t chosen = best != 0 ? best : fallback;
                  if (chosen != 0) {
                    const struct Fleet *followed = FAR_REC(struct Fleet, FP_SEG(chosen), FP_OFF(chosen));
                    waypoint->target_id = followed->id;
                    waypoint->x = followed->x;
                    waypoint->y = followed->y;
                    *fleet_state(chosen) |= FLEET_STATE_FOLLOWED;
                  }
                }
              }
              waypoint_at_offset = (uint16_t)(waypoint_at_offset + sizeof(struct Waypoint));
              index++;
            } while ((int16_t)fleet->waypoint_count > (int16_t)index);
          }
        }
      }
      table_at = (uint16_t)(table_at + 4);
      fleet_number++;
    } while (fleet_number < (int16_t)g_fleet_count);
  }
  FRAME_LEAVE();
}

enum { STR_DEEP_SPACE = 0x0351, STR_DEEP_SPACE_AT_FORMAT = 0x0352, TARGET_KIND_TABLE_TEXT = 1, TARGET_KIND_FLEET = 2, TARGET_KIND_MAP_OBJECT = 8 };
/* waypoint_target_text: 7:0x25ce (Ghidra FUN_1030_25ce), 154 bytes. PUSH BP; MOV BP,SP; PUSH DI; PUSH SI.
 * FAR CDECL (kind, word at [BP+6]; id, word at [BP+8]; key, dword at [BP+0xA]); AX = 0x5866: the text of
 * what a waypoint (or similar) targets. The kinds are those of Waypoint.flags: with an id other than 0xffff
 * kind 1 (a planet) gives 7:0x1cce(id), kind 2 (a fleet) 7:0x1a70(id) and kind 8 (a map object)
 * 7:0x1902(id), whose texts are in DS:0x5866. Any other case (another kind, or id 0xffff) is deep space:
 * with key 0xffffffff the string 8:0x8df4(0x351) is copied to DS:0x5866, else key (a position, x then y) is
 * formatted with the string 8:0x8df4(0x352) into DS:0x5866 (_wsprintf, the dword as the variable argument). */
DECOMP(7, 0x25ce, waypoint_target_text, FAR_CDECL)
uint16_t waypoint_target_text(uint16_t kind, uint16_t id, uint32_t key)
{
  FRAME_ENTER_REGS(0, 2);
  uint16_t sp0 = rt_sp;
  if (id != 0xffff) {
    uint16_t callee = kind == TARGET_KIND_TABLE_TEXT ? 0x1cce : kind == TARGET_KIND_FLEET ? 0x1a70 : kind == TARGET_KIND_MAP_OBJECT ? 0x1902 : 0;
    if (callee != 0) {
      uint16_t text = (uint16_t)rt_call_far(MK_FP(SEG_SEL(7), callee), FAR_CDECL, (const uint16_t[]){id}, 1);
      FRAME_LEAVE();
      return text;
    }
  }
  if (key == 0xffffffffu) {
    uint16_t text = CALL16(string_by_number, STR_DEEP_SPACE);
    copy_ds_text(DS_PLAYER_NAME_TEXT, text);
  } else {
    put_stack_word((uint16_t)(sp0 - 4), (uint16_t)key);
    put_stack_word((uint16_t)(sp0 - 2), (uint16_t)(key >> 16));
    rt_sp = (uint16_t)(sp0 - 4);
    uint16_t format = CALL16(string_by_number, STR_DEEP_SPACE_AT_FORMAT);
    (void)_wsprintf(MK_FP(MEM_SEL_DGROUP, DS_PLAYER_NAME_TEXT), MK_FP(MEM_SEL_DGROUP, format), MK_FP(rt_ss, (uint16_t)(sp0 - 4)));
    rt_sp = sp0;
  }
  FRAME_LEAVE();
  return DS_PLAYER_NAME_TEXT;
}

enum {
  SLOT_CATEGORY_MECHANICAL_MAYBE = 0x1000, /* 7:0x4bde (item 9) and 7:0x2dbe (item 4 adds 0x32 to the strength) */
  SLOT_ITEM_PART_9_MAYBE = 9
};
/* fleet_all_designs_have_part_maybe: 7:0x4bde (Ghidra FUN_1030_4bde), 178 bytes. ENTER 0x12,0; PUSH DI; PUSH SI (a leaf).
 * FAR CDECL (fleet, far pointer at [BP+6]); AX = 1 when every design of the owner that has ships in the fleet
 * (the signed count of the slot above 0) holds the part (category 0x1000, item 9) in a slot with a non-zero
 * count (among the first ShipDesign.slot_count slots), else 0 (also 0 for a design with no slots). Name
 * provisional: which part (category bit 12, item 9) it is has not been looked up. */
DECOMP(7, 0x4bde, fleet_all_designs_have_part_maybe, FAR_CDECL)
uint16_t fleet_all_designs_have_part_maybe(uint32_t fleet)
{
  const struct Fleet *record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(record->owner << 2) + DS_SHIP_DESIGNS));
  uint16_t design_at = FP_OFF(designs);
  for (uint16_t design = 0; design < 16; design++) {
    if ((int16_t)FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->ship_count[design] > 0) {
      uint8_t slot_count = *FAR_REC(uint8_t, FP_SEG(designs), (uint16_t)(design_at + offsetof(struct ShipDesign, slot_count)));
      uint16_t slot = 0;
      for (; slot < slot_count; slot++) {
        const struct DesignSlot *part = FAR_REC(struct DesignSlot, FP_SEG(designs),
                                                (uint16_t)(design_at + offsetof(struct ShipDesign, slots) + slot * sizeof(struct DesignSlot)));
        if (part->count != 0 && part->category == SLOT_CATEGORY_MECHANICAL_MAYBE && part->item == SLOT_ITEM_PART_9_MAYBE) break;
      }
      if (slot == slot_count) return 0;
    }
    design_at = (uint16_t)(design_at + sizeof(struct ShipDesign));
  }
  return 1;
}

enum {
  ITEM_REF_AT = -0x1e,        /* BP offset of the item reference (8 bytes) */
  ITEM_RECORD_AT = -0x1a,     /* BP offset of its record pointer */
  ITEM_COST_AT = -0x26,       /* BP offset of the cost answer (4 words) */
  PART_RECORD_MASS_AT = 0x28,
  PART_RECORD_STRENGTH_AT = 0x34,
  HULL_RECORD_STRENGTH_AT = 0x38,
  DESIGN_VERSION_CURRENT = 7,
  RACE_TRAIT_STRENGTH_HALVED_MAYBE = 0xd,
  STRENGTH_PER_FIXED_ITEM = 0x41,
  STRENGTH_PER_MECHANICAL_ITEM = 0x32,
  ITEM_FIXED_A = 3,
  ITEM_FIXED_B = 6,
  ITEM_MECHANICAL_STRENGTH = 4
};
/* recompute_design_stats: 7:0x2dbe (Ghidra FUN_1030_2dbe), 576 bytes. ENTER 0x36,0; PUSH DI; PUSH SI.
 * FAR CDECL (design, far pointer at [BP+6]); no result. Name provisional. Recomputes the totals of a ship design
 * from its hull record (2:0x507c(ShipDesign.hull)) and its parts: each part has an item reference on the frame
 * (BP-0x1e: category word, item and count bytes from the slot, then the far pointer to the part's record that
 * 2:0x50f8 stores) and 10:0x7a92(current player, &item, &cost) answers its cost on the frame (BP-0x26: three
 * mineral words and the resource word, those of the hull for the first call). Written back:
 *   ShipDesign.mass (+0x28)   = the hull record's word +0x28 plus count * the part record's word +0x28;
 *   +0x2a (resources)         = hull cost word 3 plus count * part cost word 3;
 *   +0x2c, +0x2e, +0x30       = the three mineral words the same way (all 16-bit sums);
 *   ShipDesign.strength (+0x38) = the hull record's word +0x38 plus, for each slot with a count: category 4 with
 *     item 3 or 6: count * 0x41; category 8: count * the part record's word +0x34 (halved, signed, when the
 *     design version is 7 and the race trait 28:0x2230(row, 0xd) of the current player is set); category 0x1000
 *     with item 4: count * 0x32;
 *   the rating cache dword at +0x87 = 0xffffffff.
 * The walk is over ShipDesign.slot_count slots (the byte is read again at each step). */
DECOMP(7, 0x2dbe, recompute_design_stats, FAR_CDECL)
void recompute_design_stats(uint32_t design_ptr)
{
  FRAME_ENTER_REGS(0x36, 2);
  uint16_t seg = FP_SEG(design_ptr), off = FP_OFF(design_ptr);
  struct ShipDesign *design = FAR_REC(struct ShipDesign, seg, off);
  uint16_t player_row = (uint16_t)(DS_PLAYERS + (uint16_t)(g_current_player * sizeof(struct Player)));
  bool halved = design->version == DESIGN_VERSION_CURRENT &&
                CALL16(race_has_trait, player_row, RACE_TRAIT_STRENGTH_HALVED_MAYBE) != 0;
  uint32_t hull = CALL(kind4000_400_record, design->hull);
  BP_LOCAL(uint16_ua, ITEM_REF_AT) = 0;
  BP_LOCAL(uint32_ua, ITEM_RECORD_AT) = hull;
  (void)CALL_ORIG(10, 0x7a92, FAR_CDECL, 3, g_current_player, (uint16_t)(rt_bp + ITEM_REF_AT), (uint16_t)(rt_bp + ITEM_COST_AT));
  uint16_t minerals[3];
  for (uint16_t i = 0; i < 3; i++) minerals[i] = BP_LOCAL(uint16_ua, ITEM_COST_AT + 2 * i);
  uint16_t resources = BP_LOCAL(uint16_ua, ITEM_COST_AT + 6);
  uint16_t mass = *FAR_REC(uint16_ua, FP_SEG(hull), FP_OFF(hull) + PART_RECORD_MASS_AT);
  design->strength = *FAR_REC(uint16_ua, FP_SEG(hull), FP_OFF(hull) + HULL_RECORD_STRENGTH_AT);
  uint16_t slot = 0;
  if (design->slot_count != 0) {
    do {
      const struct DesignSlot *part = FAR_REC(struct DesignSlot, seg, (uint16_t)(off + offsetof(struct ShipDesign, slots) + slot * sizeof(struct DesignSlot)));
      if (part->count != 0) {
        BP_LOCAL(uint32_ua, ITEM_REF_AT) = *(const uint32_ua *)part;
        (void)CALL(check_item_usable, (uint16_t)(rt_bp + ITEM_REF_AT));
        (void)CALL_ORIG(10, 0x7a92, FAR_CDECL, 3, g_current_player, (uint16_t)(rt_bp + ITEM_REF_AT), (uint16_t)(rt_bp + ITEM_COST_AT));
        uint16_t count = part->count, category = part->category;
        uint8_t item = part->item;
        for (uint16_t i = 0; i < 3; i++) minerals[i] = (uint16_t)(minerals[i] + (uint16_t)(count * BP_LOCAL(uint16_ua, ITEM_COST_AT + 2 * i)));
        resources = (uint16_t)(resources + (uint16_t)(count * BP_LOCAL(uint16_ua, ITEM_COST_AT + 6)));
        uint32_t record = BP_LOCAL(uint32_ua, ITEM_RECORD_AT);
        mass = (uint16_t)(mass + (uint16_t)(count * *FAR_REC(uint16_ua, FP_SEG(record), FP_OFF(record) + PART_RECORD_MASS_AT)));
        if (category == SLOT_CATEGORY_SHIELD_MAYBE) {
          if (item == ITEM_FIXED_A || item == ITEM_FIXED_B) design->strength = (uint16_t)(design->strength + (uint16_t)(count * STRENGTH_PER_FIXED_ITEM));
        } else if (category == SLOT_CATEGORY_SPECIAL_MAYBE) {
          int16_t added = (int16_t)(count * *FAR_REC(uint16_ua, FP_SEG(record), FP_OFF(record) + PART_RECORD_STRENGTH_AT));
          if (halved) added = (int16_t)(added >> 1);
          design->strength = (uint16_t)(design->strength + (uint16_t)added);
        } else if (category == SLOT_CATEGORY_MECHANICAL_MAYBE && item == ITEM_MECHANICAL_STRENGTH) {
          design->strength = (uint16_t)(design->strength + (uint16_t)(count * STRENGTH_PER_MECHANICAL_ITEM));
        }
      }
      slot++;
    } while ((int16_t)design->slot_count > (int16_t)slot);
  }
  for (uint16_t i = 0; i < 3; i++) *FAR_REC(uint16_ua, seg, (uint16_t)(off + DESIGN_COST_WORDS_AT + 2 * i)) = minerals[i];
  *FAR_REC(uint16_ua, seg, (uint16_t)(off + DESIGN_COST_EXTRA_AT)) = resources;
  design->mass = mass;
  *FAR_REC(uint32_ua, seg, (uint16_t)(off + SHIP_DESIGN_RATING_OFFSET)) = 0xffffffffu;
  FRAME_LEAVE();
}

enum { RATING_A_AT = -0x14, RATING_B_AT = -0x12, RATING_MASK_AT = -0x10, RATING_LOW_START = 100 };
/* fleet_ratings_slow_maybe: 7:0x32a6 (Ghidra FUN_1030_32a6), 196 bytes. ENTER 0x14,0; PUSH DI; PUSH SI.
 * FAR CDECL (fleet, far pointer at [BP+6]; high, near pointer at [BP+0xA]; low, near pointer at [BP+0xC]; mask,
 * near pointer at [BP+0xE]; each of the three may be 0); AX = the largest answer of 7:0x336a(design, owner,
 * &a, &b, &c) over the owner's 16 designs that have ships in the fleet (signed; -1 for none). 7:0x336a
 * works out the three values of one design afresh (7:0x31a2 reads them from the cache in the design instead).
 *   *high (when pointer set) = the largest a (signed, starting at 0);
 *   *low = 100, then the smallest b (signed);
 *   *mask |= c, but only when *mask is already non-zero.
 * The frame slots BP-0x14, BP-0x12 and BP-0x10 are the words 7:0x336a writes through its pointers. */
DECOMP(7, 0x32a6, fleet_ratings_slow_maybe, FAR_CDECL)
uint16_t fleet_ratings_slow_maybe(uint32_t fleet, uint16_t high, uint16_t low, uint16_t mask)
{
  FRAME_ENTER_REGS(0x14, 2);
  uint16_t owner = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->owner;
  int16_t result = -1;
  BP_LOCAL(uint32_ua, RATING_MASK_AT) = 0; /* the mask word and the running largest a (BP-0xE) */
  if (low != 0) NEAR_AT(uint16_ua, low) = RATING_LOW_START;
  uint16_t design_at = 0;
  uint16_t ships_at = (uint16_t)(FP_OFF(fleet) + offsetof(struct Fleet, ship_count));
  do {
    if ((int16_t)*FAR_REC(uint16_ua, FP_SEG(fleet), ships_at) > 0) {
      uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(owner << 2) + DS_SHIP_DESIGNS));
      uint16_t design_off = (uint16_t)(FP_OFF(designs) + design_at);
      int16_t answer = CALLS(design_ratings_maybe, design_off, FP_SEG(designs), owner, (uint16_t)(rt_bp + RATING_A_AT), (uint16_t)(rt_bp + RATING_B_AT), (uint16_t)(rt_bp + RATING_MASK_AT));
      if (low != 0 && BP_LOCAL(int16_ua, RATING_B_AT) < (int16_t)NEAR_AT(uint16_ua, low)) NEAR_AT(uint16_ua, low) = BP_LOCAL(uint16_ua, RATING_B_AT);
      if (mask != 0 && NEAR_AT(uint16_ua, mask) != 0) NEAR_AT(uint16_ua, mask) = (uint16_t)(NEAR_AT(uint16_ua, mask) | BP_LOCAL(uint16_ua, RATING_MASK_AT));
      if (result < answer) result = answer;
      if (BP_LOCAL(int16_ua, RATING_MASK_AT + 2) < BP_LOCAL(int16_ua, RATING_A_AT)) BP_LOCAL(uint16_ua, RATING_MASK_AT + 2) = BP_LOCAL(uint16_ua, RATING_A_AT);
    }
    ships_at = (uint16_t)(ships_at + 2);
    design_at = (uint16_t)(design_at + sizeof(struct ShipDesign));
  } while ((int16_t)design_at < (int16_t)(16 * sizeof(struct ShipDesign)));
  if (high != 0) NEAR_AT(uint16_ua, high) = BP_LOCAL(uint16_ua, RATING_MASK_AT + 2);
  FRAME_LEAVE();
  return (uint16_t)result;
}

enum {
  RATING_CACHE_A_MASK = 0x7ff, RATING_CACHE_A_INVALID = 0x7ff,
  RATING_CACHE_B_SHIFT = 11, RATING_CACHE_B_MASK = 0x7ff,
  RATING_CACHE_C_SHIFT = 22, RATING_CACHE_C_MASK = 0x7f,
  RATING_CACHE_D_SHIFT = 29, RATING_CACHE_D_MASK = 7,
  UI_FLAG_RATING_CACHE_MAYBE = 2
};
/* fleet_ratings_maybe: 7:0x31a2 (Ghidra FUN_1030_31a2), 260 bytes. ENTER 0x16,0; PUSH DI; PUSH SI.
 * FAR CDECL (fleet, far pointer at [BP+6]; high, near pointer at [BP+0xA]; low, near pointer at [BP+0xC]; mask,
 * near pointer at [BP+0xE]; each of the three may be 0); AX = the first value. Without bit 1 of DS:0x790 it
 * answers 7:0x32a6(fleet, high, low, mask). With it, it reads the rating cache dword (ShipDesign +0x87, written
 * by 7:0x09ae / reset to 0xffffffff by 7:0x2dbe) of the owner's 16 designs that have ships in the fleet
 * (signed count above 0) and combines them:
 *   a = bits 0 to 10 (11 bits): the largest, a value of 0x7ff ignored, starting at -1; AX;
 *   b = bits 11 to 21: the largest, starting at 0; stored in *high;
 *   c = bits 22 to 28: the smallest, starting at 100; stored in *low;
 *   d = bits 29 to 31: all ORed; stored in *mask. */
DECOMP(7, 0x31a2, fleet_ratings_maybe, FAR_CDECL)
uint16_t fleet_ratings_maybe(uint32_t fleet, uint16_t high, uint16_t low, uint16_t mask)
{
  FRAME_ENTER_REGS(0x16, 2);
  uint16_t owner = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->owner;
  int16_t best_a = -1, best_b = 0, best_c = RATING_LOW_START;
  uint16_t any_d = 0;
  if ((g_ui_flags_a_maybe & UI_FLAG_RATING_CACHE_MAYBE) == 0) {
    uint16_t answer = CALL16(fleet_ratings_slow_maybe, FP_OFF(fleet), FP_SEG(fleet), high, low, mask);
    FRAME_LEAVE();
    return answer;
  }
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(owner << 2) + DS_SHIP_DESIGNS));
  uint16_t cache_at = (uint16_t)(FP_OFF(designs) + SHIP_DESIGN_RATING_OFFSET);
  uint16_t ships_at = (uint16_t)(FP_OFF(fleet) + offsetof(struct Fleet, ship_count));
  for (uint16_t design = 0; design < 16; design++) {
    if ((int16_t)*FAR_REC(uint16_ua, FP_SEG(fleet), ships_at) > 0) {
      uint32_t cache = *FAR_REC(uint32_ua, FP_SEG(designs), cache_at);
      uint16_t a = (uint16_t)(cache & RATING_CACHE_A_MASK);
      if (a != RATING_CACHE_A_INVALID && best_a < (int16_t)a) best_a = (int16_t)a;
      uint16_t b = (uint16_t)((cache >> RATING_CACHE_B_SHIFT) & RATING_CACHE_B_MASK);
      if ((int16_t)b > best_b) best_b = (int16_t)b;
      uint16_t c = (uint16_t)((cache >> RATING_CACHE_C_SHIFT) & RATING_CACHE_C_MASK);
      if ((int16_t)c < best_c) best_c = (int16_t)c;
      any_d = (uint16_t)(any_d | ((cache >> RATING_CACHE_D_SHIFT) & RATING_CACHE_D_MASK));
    }
    cache_at = (uint16_t)(cache_at + sizeof(struct ShipDesign));
    ships_at = (uint16_t)(ships_at + 2);
  }
  if (high != 0) NEAR_AT(uint16_ua, high) = (uint16_t)best_b;
  if (low != 0) NEAR_AT(uint16_ua, low) = (uint16_t)best_c;
  if (mask != 0) NEAR_AT(uint16_ua, mask) = any_d;
  FRAME_LEAVE();
  return (uint16_t)best_a;
}

enum {
  STR_DISTANCE_FORMAT_NEAR = 0x034f, STR_DISTANCE_FORMAT_FAR = 0x0350,
  DS_F64_DISTANCE_SCALE = 0x1ed0, DS_F64_DISTANCE_BIAS = 0x1ec8,
  DS_DISTANCE_UNIT_LIMIT = 0x267a, DISTANCE_UNIT_LIMIT = 14,
  DISTANCE_PREFIX_NEAR = 0x0d, DISTANCE_PREFIX_FAR = 6
};
/* distance_text: 7:0x285c (Ghidra FUN_1030_285c), 142 bytes; x87. ENTER 8,0 (no pushes).
 * FAR CDECL (from, dword at [BP+6]: x then y words; to, dword at [BP+0xA]); AX = 0x5866. The text of the distance of
 * two map positions: d = ftol(distance * DS:0x1ed0 + DS:0x1ec8) with the distance from 7:0x28ea, formatted into
 * DS:0x5866 with the string 8:0x8df4(0x34f) (when the signed word DS:0x267a is at most 14) or 8:0x8df4(0x350) (_wsprintf,
 * d as the variable argument). The last digits of the result are then shifted and a '.' put in: with n = the
 * length the format gave minus 0xd (first format) or minus 6 (second), DS:0x5866[n] = DS:0x5865[n],
 * DS:0x5865[n] = DS:0x5864[n], DS:0x5864[n] = '.' (so a decimal point before the last digit(s)). */
DECOMP(7, 0x285c, distance_text, FAR_CDECL)
uint16_t distance_text(uint32_t from, uint32_t to)
{
  FRAME_ENTER(8);
  uint16_t sp0 = rt_sp;
  uint16_t at = CALL16(distance_between_places, (uint16_t)from, (uint16_t)(from >> 16), (uint16_t)to, (uint16_t)(to >> 16));
  double distance;
  memcpy(&distance, LINN(at), sizeof distance);
  int32_t scaled = fp80_to_i32_ftol(fp80_add(fp80_mul(fp80_from_f64(distance), ds_f64(DS_F64_DISTANCE_SCALE)), ds_f64(DS_F64_DISTANCE_BIAS)));
  bool far_unit = NEAR_AT(int16_ua, DS_DISTANCE_UNIT_LIMIT) > DISTANCE_UNIT_LIMIT;
  put_stack_word((uint16_t)(sp0 - 4), (uint16_t)scaled);
  put_stack_word((uint16_t)(sp0 - 2), (uint16_t)((uint32_t)scaled >> 16));
  rt_sp = (uint16_t)(sp0 - 4);
  uint16_t format = CALL16(string_by_number, far_unit ? STR_DISTANCE_FORMAT_FAR : STR_DISTANCE_FORMAT_NEAR);
  int16_t length = (int16_t)_wsprintf(MK_FP(MEM_SEL_DGROUP, DS_PLAYER_NAME_TEXT), MK_FP(MEM_SEL_DGROUP, format), MK_FP(rt_ss, (uint16_t)(sp0 - 4)));
  rt_sp = sp0;
  uint16_t point_at = (uint16_t)(length - (far_unit ? DISTANCE_PREFIX_FAR : DISTANCE_PREFIX_NEAR));
  BP_LOCAL(uint16_ua, -6) = point_at;
  NEAR_AT(uint8_t, DS_PLAYER_NAME_TEXT + point_at) = NEAR_AT(uint8_t, DS_PLAYER_NAME_TEXT - 1 + point_at);
  NEAR_AT(uint8_t, DS_PLAYER_NAME_TEXT - 1 + point_at) = NEAR_AT(uint8_t, DS_PLAYER_NAME_TEXT - 2 + point_at);
  NEAR_AT(uint8_t, DS_PLAYER_NAME_TEXT - 2 + point_at) = '.';
  FRAME_LEAVE();
  return DS_PLAYER_NAME_TEXT;
}

enum {
  RACE_VALUE_AT = 0xe,
  RACE_VALUE_DEFENCE_KIND = 8,
  RACE_TRAIT_DEFENCE_MAYBE = 10,
  DEFENCE_SCALE = 0x584, DEFENCE_SCALE_DIVISOR = 1000,
  DEFENCE_POPULATION_AT = 0x28, DEFENCE_POPULATION_FACTOR = 10,
  DEFENCE_PARTS_AT = 0x18, DEFENCE_PARTS_MASK = 0x1f000,
  PLANET_FLAG_STARBASE = 2,
  STARBASE_DESIGN_MASK = 0xf, STARBASE_HULL_MINIMUM = 0x23,
  DS_STARBASE_DESIGNS = 0x010c,
  ITEM_REF_DEFENCE_AT = -0xc, ITEM_REF_DEFENCE_RECORD_AT = -8
};
/* planet_defense_value_maybe: 7:0x302e (Ghidra FUN_1030_302e), 371 bytes; x87. ENTER 0x12,0; PUSH DI; PUSH SI.
 * FAR CDECL (planet, far pointer at [BP+6]; out, near pointer to a word at [BP+0xA], 0 = none); AX = a value. Name
 * provisional (it reads as a defence value of a planet; not checked against the game). The current player
 * (DS:0x14c) is set to the planet's owner while it runs and restored. *out starts at 0.
 *   Owner's race value 28:0x21ee(row, 0xe) == 8: v = ftol(sqrt(10 * the dword at Planet +0x28)) (the product is a
 *     32-bit signed value, through crt_sqrt_34_0d68); with trait 28:0x2230(row, 10) v = 0x584 * v / 1000 (32-bit,
 *     signed) and *out stays 0; without it, when the planet has a starbase (Planet.flags bit 1) whose design
 *     (the starbase design table DS:0x10c + 4 * owner, entry Planet.starbase & 0xf) has a hull word of at
 *     least 0x23, *out = v / 2;
 *   any other race: 0 when the dword at +0x18 has all of 0x1f000 set; else the part record 2:0x5842 finds (the
 *     frame item reference at BP-0xC, the record pointer at BP-8) gives a signed word w at +0x34: *out =
 *     (-w) >> 1 when w < 0; v = |w| (16 bits), doubled with trait 10. */
DECOMP(7, 0x302e, planet_defense_value_maybe, FAR_CDECL)
int16_t planet_defense_value_maybe(uint32_t planet, uint16_t out)
{
  FRAME_ENTER_REGS(0x12, 2);
  const struct Planet *record = FAR_REC(struct Planet, FP_SEG(planet), FP_OFF(planet));
  BP_LOCAL(uint16_ua, -4) = g_current_player;
  uint16_t saved_player = g_current_player;
  g_current_player = record->owner;
  if (out != 0) NEAR_AT(uint16_ua, out) = 0;
  uint16_t owner_row = (uint16_t)(DS_PLAYERS + (uint16_t)(record->owner * sizeof(struct Player)));
  int16_t value;
  if (CALLS(race_attribute, owner_row, RACE_VALUE_AT) == RACE_VALUE_DEFENCE_KIND) {
    uint32_t scaled = *FAR_REC(uint32_ua, FP_SEG(planet), (uint16_t)(FP_OFF(planet) + DEFENCE_POPULATION_AT)) * DEFENCE_POPULATION_FACTOR;
    BP_LOCAL(uint32_ua, -0x10) = scaled;
    value = (int16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(fp80_from_i32((int32_t)scaled)));
    BP_LOCAL(int16_ua, -2) = value;
    uint16_t current_row = (uint16_t)(DS_PLAYERS + (uint16_t)(g_current_player * sizeof(struct Player)));
    if (CALL16(race_has_trait, current_row, RACE_TRAIT_DEFENCE_MAYBE) != 0) {
      value = (int16_t)((int32_t)DEFENCE_SCALE * value / DEFENCE_SCALE_DIVISOR);
      BP_LOCAL(int16_ua, -2) = value;
      if (out != 0) NEAR_AT(uint16_ua, out) = 0;
    } else if (out != 0 && (record->flags & PLANET_FLAG_STARBASE) != 0) {
      uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(record->owner << 2) + DS_STARBASE_DESIGNS));
      uint16_t hull_at = (uint16_t)((*(const uint8_t *)((const uint8_t *)record + offsetof(struct Planet, starbase)) & STARBASE_DESIGN_MASK) * sizeof(struct ShipDesign));
      if ((int16_t)*FAR_REC(uint16_ua, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + hull_at)) >= STARBASE_HULL_MINIMUM)
        NEAR_AT(uint16_ua, out) = (uint16_t)(int16_t)(value / 2);
    }
  } else {
    if ((*FAR_REC(uint32_ua, FP_SEG(planet), (uint16_t)(FP_OFF(planet) + DEFENCE_PARTS_AT)) & DEFENCE_PARTS_MASK) == DEFENCE_PARTS_MASK) {
      g_current_player = BP_LOCAL(uint16_ua, -4);
      FRAME_LEAVE();
      return 0;
    }
    (void)CALL(find_highest_usable_kind8000, (uint16_t)(rt_bp + ITEM_REF_DEFENCE_AT));
    uint32_t part = BP_LOCAL(uint32_ua, ITEM_REF_DEFENCE_RECORD_AT);
    int16_t word = (int16_t)*FAR_REC(uint16_ua, FP_SEG(part), (uint16_t)(FP_OFF(part) + 0x34));
    if (out != 0) {
      BP_LOCAL(int16_ua, -0x12) = word;
      if (word < 0) NEAR_AT(uint16_ua, out) = (uint16_t)((int16_t)(uint16_t)(0 - (uint16_t)word) >> 1);
    }
    value = (int16_t)(word < 0 ? (uint16_t)(0 - (uint16_t)word) : (uint16_t)word);
    BP_LOCAL(int16_ua, -2) = value;
    uint16_t current_row = (uint16_t)(DS_PLAYERS + (uint16_t)(g_current_player * sizeof(struct Player)));
    if (CALL16(race_has_trait, current_row, RACE_TRAIT_DEFENCE_MAYBE) != 0) value = (int16_t)(uint16_t)((uint16_t)value << 1);
  }
  g_current_player = saved_player;
  FRAME_LEAVE();
  return value;
}

struct NearestHit {
  uint32_t position;     /* +0: x (low word) and y */
  uint16_t first_kind;   /* +4: the kind that made the hit (1, 2, 4 or 8; 0 = nothing found) */
  uint16_t kinds;        /* +6: all kinds found at the position */
  uint16_t planet;       /* +8: index in the position table, or 0xffff */
  uint16_t fleet;        /* +0xA: index in the fleet table, or 0xffff */
  uint16_t waypoint;     /* +0xC: waypoint number, or 0xffff */
  uint16_t map_object;   /* +0xE: map object number, or 0xffff */
};
STATIC_SIZE(struct NearestHit, 0x10);
enum {
  NEAREST_PLANETS = 1, NEAREST_FLEETS = 2, NEAREST_WAYPOINTS = 4, NEAREST_MAP_OBJECTS = 8,
  NEAREST_ALL_KINDS = 0xf, NEAREST_NO_SECOND_ROUND = 0x20, NEAREST_NEAR_ONLY = 0x40, NEAREST_EXACT = 0x80,
  NEAREST_RADIUS_UNIT = 0x14, NEAREST_FAR_LIMIT = 1000000000,
  NEAREST_NONE = 0xffff,
  NEAREST_TIES_AFTER_PLANETS = 1, NEAREST_TIES_AFTER_FLEET_OR_PLANET = 3, NEAREST_TIES_AFTER_ANY = 0xb,
  NEAREST_HIT_FRAME_AT = -0x36,
  CURSOR_WAYPOINT_KIND = 2,
  DS_CURSOR_WAYPOINT_KIND = 0x4b74, DS_CURSOR_WAYPOINT_COUNT = 0x4bee, DS_CURSOR_WAYPOINTS = 0x4bf0,
  DS_CURSOR_WAYPOINTS_SEG = 0x4bf2, DS_CURSOR_WAYPOINT_NUMBER = 0x4b88, WAYPOINT_XY_AT = 4
};
static inline int32_t square16(uint16_t difference)
{
  int32_t v = (int16_t)difference;
  return (int32_t)((uint32_t)v * (uint32_t)v);
}
/* The squared distance of (x, y) from (px, py); false when it is above `limit` already after the x term or in all. */
static inline bool within_limit(uint16_t x, uint16_t y, uint16_t px, uint16_t py, int32_t limit, int32_t *distance)
{
  int32_t d = square16((uint16_t)(x - px));
  if (d > limit) return false;
  d = (int32_t)((uint32_t)d + (uint32_t)square16((uint16_t)(y - py)));
  if (d > limit) return false;
  *distance = d;
  return true;
}
/* find_nearest_object: 7:0x294e (Ghidra FUN_1030_294e), 1136 bytes. ENTER 0x36,0; PUSH DI; PUSH SI.
 * FAR CDECL (x, y: words at [BP+6], [BP+8]; kinds, a mask word at [BP+0xA]; out, a near pointer at [BP+0xC] to a
 * NearestHit (16 bytes) or 0); AX = 1 when something was found. Name provisional. Looks for what is nearest to the
 * map position (x, y) among the kinds in `kinds`:
 *   1 the planets (the position table DS:0x31ba, count DS:0x7a),   2 the fleets (the table DS:0xBA, ends at a null),
 *   4 the waypoints of the cursor (when DS:0x4b74 == 2: DS:0x4bee of them, from the last, at DS:0x4bf2:0x4bf0 + 4),
 *   8 the map objects (DS:0x188e, count DS:0x1892);
 * 0x20 means no second round, 0x40 limits the squared distance to 11:0x0ab0(0x14) squared, 0x80 to 0 (an exact
 * hit); else the limit is 1000000000. The squared distance is a 32-bit signed sum of two squares of the 16-bit
 * differences. A nearer thing replaces the hit and resets the other indexes to 0xffff; a thing at the position
 * already found (or at the same distance when no kind in the `ties` mask was found yet) only adds its own index
 * and kind (fleets: only when the current player owns it and the one kept does not; waypoints: only the one
 * DS:0x4b88 names; map objects and planets: the first). The hit is then looked up again at its position with the
 * kinds not asked for, exactly (0xa0 | ~kinds & 0xf), and the indexes and kinds found there are merged in. */
DECOMP(7, 0x294e, find_nearest_object, FAR_CDECL)
uint16_t find_nearest_object(uint16_t x, uint16_t y, uint16_t kinds, uint16_t out)
{
  FRAME_ENTER_REGS(0x36, 2);
  int32_t best = NEAREST_FAR_LIMIT;
  struct NearestHit hit = {0, 0, 0, NEAREST_NONE, NEAREST_NONE, NEAREST_NONE, NEAREST_NONE};
  int32_t distance;
  if ((kinds & NEAREST_NEAR_ONLY) != 0) {
    int32_t radius = (int16_t)CALL_ORIG(11, 0x0ab0, FAR_CDECL, 1, NEAREST_RADIUS_UNIT);
    best = (int32_t)((uint32_t)radius * (uint32_t)radius);
  } else if ((kinds & NEAREST_EXACT) != 0) {
    best = 0;
  }
  if ((kinds & NEAREST_PLANETS) != 0 && (int16_t)g_planet_count_in_game > 0) {
    uint16_t at = DS_PLANET_XY;
    int16_t index = 0;
    do {
      if (within_limit(x, y, NEAR_AT(uint16_ua, at), NEAR_AT(uint16_ua, at + 2), best, &distance) &&
          (distance != best || best == 0)) {
        best = distance;
        hit.position = (uint32_t)NEAR_AT(uint16_ua, at) | ((uint32_t)NEAR_AT(uint16_ua, at + 2) << 16);
        hit.planet = (uint16_t)index;
        hit.first_kind = NEAREST_PLANETS;
        hit.kinds = NEAREST_PLANETS;
      }
      at = (uint16_t)(at + 4);
      index++;
    } while (index < (int16_t)g_planet_count_in_game);
  }
  if ((kinds & NEAREST_FLEETS) != 0 && (int16_t)g_fleet_count > 0) {
    uint16_t table_at = fleet_table_off();
    int16_t index = 0;
    do {
      uint32_t fleet_ptr = *FAR_REC(uint32_ua, fleet_table_seg(), table_at);
      if (fleet_ptr == 0) break;
      const struct Fleet *fleet = FAR_REC(struct Fleet, FP_SEG(fleet_ptr), FP_OFF(fleet_ptr));
      if (within_limit(x, y, fleet->x, fleet->y, best, &distance)) {
        bool here = (distance == best && (hit.first_kind & NEAREST_TIES_AFTER_PLANETS) == 0) || fleet->xy == hit.position;
        if (here) {
          bool add = true;
          if ((hit.kinds & NEAREST_FLEETS) != 0) {
            uint32_t kept_ptr = *FAR_REC(uint32_ua, fleet_table_seg(), (uint16_t)(fleet_table_off() + (uint16_t)(hit.fleet << 2)));
            const struct Fleet *kept = FAR_REC(struct Fleet, FP_SEG(kept_ptr), FP_OFF(kept_ptr));
            if (kept->owner == g_current_player || fleet->owner != g_current_player) add = false;
          }
          if (add) {
            hit.fleet = (uint16_t)index;
            hit.kinds |= NEAREST_FLEETS;
            if (hit.first_kind == 0) {
              hit.position = fleet->xy;
              hit.planet = NEAREST_NONE;
              hit.first_kind = NEAREST_FLEETS;
              hit.kinds = NEAREST_FLEETS;
            }
          }
        } else if (distance < best) {
          best = distance;
          hit.position = fleet->xy;
          hit.fleet = (uint16_t)index;
          hit.planet = NEAREST_NONE;
          hit.first_kind = NEAREST_FLEETS;
          hit.kinds = NEAREST_FLEETS;
        }
      }
      table_at = (uint16_t)(table_at + 4);
      index++;
    } while (index < (int16_t)g_fleet_count);
  }
  if ((kinds & NEAREST_MAP_OBJECTS) != 0) {
    uint16_t seg = g_map_objects_segment_maybe, base = g_map_objects;
    uint16_t end = (uint16_t)(base + (uint16_t)(g_map_object_count * sizeof(struct MapObject)));
    if (end > base) {
      for (uint16_t at = base; at < end; at = (uint16_t)(at + sizeof(struct MapObject))) {
        const struct MapObject *object = FAR_REC(struct MapObject, seg, at);
        if (!within_limit(x, y, (uint16_t)object->xy, (uint16_t)(object->xy >> 16), best, &distance)) continue;
        uint16_t number = (uint16_t)((int16_t)(uint16_t)(at - base) / (int16_t)sizeof(struct MapObject));
        if ((distance == best && (hit.first_kind & NEAREST_TIES_AFTER_FLEET_OR_PLANET) == 0) || object->xy == hit.position) {
          if ((hit.kinds & NEAREST_MAP_OBJECTS) != 0) continue;
          hit.map_object = number;
          hit.kinds |= NEAREST_MAP_OBJECTS;
          if (hit.first_kind != 0) continue;
        } else if (distance < best) {
          best = distance;
        } else {
          continue;
        }
        hit.position = object->xy;
        hit.map_object = number;
        hit.planet = NEAREST_NONE;
        hit.fleet = NEAREST_NONE;
        hit.first_kind = NEAREST_MAP_OBJECTS;
        hit.kinds = NEAREST_MAP_OBJECTS;
      }
    }
  }
  if ((kinds & NEAREST_WAYPOINTS) != 0 && NEAR_AT(uint16_ua, DS_CURSOR_WAYPOINT_KIND) == CURSOR_WAYPOINT_KIND) {
    int16_t number = (int16_t)(NEAR_AT(uint16_ua, DS_CURSOR_WAYPOINT_COUNT) - 1);
    uint16_t seg = NEAR_AT(uint16_ua, DS_CURSOR_WAYPOINTS_SEG);
    uint16_t at = (uint16_t)((uint16_t)(number * sizeof(struct Waypoint)) + NEAR_AT(uint16_ua, DS_CURSOR_WAYPOINTS) + WAYPOINT_XY_AT);
    while (number >= 0) {
      uint32_t position = *FAR_REC(uint32_ua, seg, at);
      if (within_limit(x, y, (uint16_t)position, (uint16_t)(position >> 16), best, &distance)) {
        if ((distance == best && (hit.first_kind & NEAREST_TIES_AFTER_ANY) == 0) || hit.position == position) {
          if ((hit.kinds & NEAREST_WAYPOINTS) != 0 && NEAR_AT(uint16_ua, DS_CURSOR_WAYPOINT_NUMBER) != (uint16_t)number) goto next_waypoint;
          hit.waypoint = (uint16_t)number;
          hit.kinds |= NEAREST_WAYPOINTS;
          if (hit.first_kind != 0) goto next_waypoint;
        } else if (distance < best) {
          best = distance;
        } else {
          goto next_waypoint;
        }
        hit.position = position;
        hit.waypoint = (uint16_t)number;
        hit.map_object = NEAREST_NONE;
        hit.planet = NEAREST_NONE;
        hit.fleet = NEAREST_NONE;
        hit.first_kind = NEAREST_WAYPOINTS;
        hit.kinds = NEAREST_WAYPOINTS;
      }
    next_waypoint:
      at = (uint16_t)(at - sizeof(struct Waypoint));
      number--;
    }
  }
  if ((kinds & NEAREST_NO_SECOND_ROUND) == 0 && hit.first_kind != 0) {
    uint16_t again_kinds = (uint16_t)(((uint16_t)~kinds & NEAREST_ALL_KINDS) | NEAREST_EXACT | NEAREST_NO_SECOND_ROUND);
    uint16_t found = CALL16(find_nearest_object, (uint16_t)hit.position, (uint16_t)(hit.position >> 16), again_kinds,
                                                              (uint16_t)(rt_bp + NEAREST_HIT_FRAME_AT));
    if (found != 0) {
      struct NearestHit again;
      memcpy(&again, LIN(MK_FP(rt_ss, (uint16_t)(rt_bp + NEAREST_HIT_FRAME_AT))), sizeof again);
      if (again.planet != NEAREST_NONE) hit.planet = again.planet;
      if (again.fleet != NEAREST_NONE) hit.fleet = again.fleet;
      if (again.waypoint != NEAREST_NONE) hit.waypoint = again.waypoint;
      if (again.map_object != NEAREST_NONE) hit.map_object = again.map_object;
      hit.kinds = (uint16_t)(hit.kinds | again.kinds);
    }
  }
  if (out != 0) memcpy(LINN(out), &hit, sizeof hit);
  FRAME_LEAVE();
  return hit.first_kind != 0 ? 1 : 0;
}

enum {
  STARGATE_FIND_KINDS = NEAREST_PLANETS | NEAREST_EXACT,
  STARGATE_JUMP_OK = 1, STARGATE_JUMP_WORKS = 2, STARGATE_JUMP_CARGO = 4,
  STARGATE_ANSWER_LOWEST = -2, STARGATE_ANSWER_HIGHEST = 0x7ffd,
  RACE_VALUE_NO_CARGO_FLAG = 7,
  STARGATE_HIT_AT = -0x22, STARGATE_LOSS_AT = -0xe, PLANET_OWNER_NONE = 0xffff
};
/* 7:0x294e(place, planets at the exact position): whether a planet is there; the hit is left at BP-0x22. */
static inline bool planet_at_place(uint32_t place)
{
  return CALL16(find_nearest_object, (uint16_t)place, (uint16_t)(place >> 16), STARGATE_FIND_KINDS, (uint16_t)(rt_bp + STARGATE_HIT_AT)) != 0;
}
/* stargate_jump_check_maybe: 7:0x49b6 (Ghidra FUN_1030_49b6), 552 bytes; x87. ENTER 0x22,0; PUSH DI; PUSH SI.
 * FAR CDECL (fleet, far pointer at [BP+6]; place_a, dword (x, y) at [BP+0xA]; place_b, dword at [BP+0xE]); AX =
 * 0, 0xFFFF or 1 + 2 * (a jump was shown to work) + 4 * (the fleet carries cargo). Name provisional. A reading of
 * a fleet order that goes from place_a to place_b through a stargate: both places are looked up with
 * 7:0x294e(place, 0x81 = planets and the exact position) and the planet there (7:0x01e4); a planet of the fleet's
 * owner with a stargate (7:0x0af8 >= 0) is a usable gate. 0 when place_b has no usable gate and is an unowned
 * planet of this turn (Planet.turn == DS:0x82) or when its planet has no gate item; 0xFFFF when a gate is
 * missing at place_b (or place_a without the fleet being able to use a gate by itself, 7:0x4bde); else every
 * design with ships in the fleet is tried with 16:0x0e10(gate a, gate b, distance (ftol of the 7:0x28ea distance,
 * low word), the design's mass, &loss): an answer of 0xfffe, 0xffff or 0 gives 0, an answer 1 with a loss above 0
 * marks the jump as working; the cargo flag is set when the fleet carries cargo (any of the four cargo dwords
 * above 0) and the race value 28:0x21ee(row, 0xe) is not 7. The hit-test answer is on the frame at BP-0x22
 * (struct NearestHit) and the loss word at BP-0xE. */
DECOMP(7, 0x49b6, stargate_jump_check_maybe, FAR_CDECL)
int16_t stargate_jump_check_maybe(uint32_t fleet, uint32_t place_a, uint32_t place_b)
{
  FRAME_ENTER_REGS(0x22, 2);
  const struct NearestHit *hit = (const struct NearestHit *)LIN(MK_FP(rt_ss, (uint16_t)(rt_bp + STARGATE_HIT_AT)));
  const struct Fleet *record = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet));
  int16_t result;
  bool b_has_no_gate = false;
  int16_t gate_b = 0, gate_a = 0;
  uint32_t planet_b = 0, planet_a = 0;
  bool a_found = false;
  if (!planet_at_place(place_b)) { result = 0; goto leave; }
  planet_b = CALL(planet_by_id, hit->planet);
  if (planet_b != 0 && FAR_REC(struct Planet, FP_SEG(planet_b), FP_OFF(planet_b))->owner == record->owner) {
    gate_b = CALLS(starbase_driver_item_maybe, FP_OFF(planet_b), FP_SEG(planet_b));
    if (gate_b < 0) { result = 0; goto leave; }
  } else {
    if (planet_b != 0) {
      const struct Planet *pb = FAR_REC(struct Planet, FP_SEG(planet_b), FP_OFF(planet_b));
      if (pb->owner == PLANET_OWNER_NONE && pb->turn == g_current_turn) { result = 0; goto leave; }
    }
    b_has_no_gate = true;
  }
  if (planet_at_place(place_a)) {
    a_found = true;
    planet_a = CALL(planet_by_id, hit->planet);
    if (planet_a != 0 && FAR_REC(struct Planet, FP_SEG(planet_a), FP_OFF(planet_a))->owner == record->owner) {
      gate_a = CALLS(starbase_driver_item_maybe, FP_OFF(planet_a), FP_SEG(planet_a));
      if (gate_a >= 0) {
        if (b_has_no_gate) { result = -1; goto leave; }
        goto have_gates;
      }
    }
  }
  if (CALL16(fleet_all_designs_have_part_maybe, FP_OFF(fleet), FP_SEG(fleet)) == 0) {
    if (!a_found) { result = 0; goto leave; }
    if (planet_a != 0) {
      const struct Planet *pa = FAR_REC(struct Planet, FP_SEG(planet_a), FP_OFF(planet_a));
      if (pa->owner == PLANET_OWNER_NONE && pa->turn == g_current_turn) { result = 0; goto leave; }
    }
    result = (planet_a == 0 || FAR_REC(struct Planet, FP_SEG(planet_a), FP_OFF(planet_a))->owner != record->owner) ? -1 : 0;
    goto leave;
  }
  if (b_has_no_gate) { result = -1; goto leave; }
  gate_a = gate_b;
have_gates:;
  bool has_cargo = false;
  uint16_t owner_row = (uint16_t)(DS_PLAYERS + (uint16_t)(FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->owner * sizeof(struct Player)));
  if (CALLS(race_attribute, owner_row, RACE_VALUE_AT) != RACE_VALUE_NO_CARGO_FLAG)
    for (uint16_t i = 0; i < 4; i++)
      if ((int32_t)FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->cargo[i] > 0) has_cargo = true;
  uint16_t at = CALL16(distance_between_places, (uint16_t)place_a, (uint16_t)(place_a >> 16), (uint16_t)place_b, (uint16_t)(place_b >> 16));
  double distance_value;
  memcpy(&distance_value, LINN(at), sizeof distance_value);
  uint16_t distance = (uint16_t)fp80_to_i32_ftol(fp80_from_f64(distance_value));
  bool jump_works = false;
  uint16_t ships_at = (uint16_t)(FP_OFF(fleet) + offsetof(struct Fleet, ship_count));
  uint16_t design_at = 0;
  do {
    if (*FAR_REC(uint16_ua, FP_SEG(fleet), ships_at) != 0) {
      uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->owner << 2) + DS_SHIP_DESIGNS));
      uint16_t mass = *FAR_REC(uint16_ua, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + design_at + offsetof(struct ShipDesign, mass)));
      int16_t answer = CALLS(stargate_jump_loss, (uint16_t)gate_a, (uint16_t)gate_b, distance, mass, (uint16_t)(rt_bp + STARGATE_LOSS_AT));
      if (answer >= STARGATE_ANSWER_LOWEST && answer <= STARGATE_ANSWER_HIGHEST) {
        if (answer <= 0) { result = 0; goto leave; }
        if (answer == 1 && BP_LOCAL(int16_ua, STARGATE_LOSS_AT) > 0) jump_works = true;
      }
    }
    ships_at = (uint16_t)(ships_at + 2);
    design_at = (uint16_t)(design_at + sizeof(struct ShipDesign));
  } while ((int16_t)design_at < (int16_t)(16 * sizeof(struct ShipDesign)));
  result = (int16_t)(STARGATE_JUMP_OK + (jump_works ? STARGATE_JUMP_WORKS : 0) + (has_cargo ? STARGATE_JUMP_CARGO : 0));
leave:
  FRAME_LEAVE();
  return result;
}

enum {
  ROUTE_SPEED_NIBBLE_AT = 0x18,        /* byte of the waypoint list: flags byte of waypoint 1 */
  ROUTE_SPEED_MASK = 0xf0, ROUTE_SPEED_SHIFT = 4, ROUTE_SPEED_SQUARES_BELOW = 11,
  ROUTE_SPEED_STARGATE = 8000, ROUTE_SPEED_TOO_FAR = -3, ROUTE_SPEED_BLOCKED_A = -1, ROUTE_SPEED_BLOCKED_B = -2,
  ROUTE_STRING_STOPPED = 0x321, ROUTE_STRING_TOO_FAR = 0x326, ROUTE_STRING_BLOCKED_A = 0x324, ROUTE_STRING_BLOCKED_B = 0x325,
  ROUTE_STRING_TURNS = 0x320, ROUTE_STRING_TURNS_SINGULAR = 0x48d,
  ROUTE_COLOR_STOPPED = 0xff, ROUTE_COLOR_BLOCKED = 0x7f7f, ROUTE_DISTANCE_AT = -0xe, ROUTE_TOTAL_AT = -0x12
};
/* route_time_text: 7:0x2668 (Ghidra FUN_1030_2668), 379 bytes; x87. ENTER 0x12,0; PUSH DI; PUSH SI.
 * FAR CDECL (hdc, word at [BP+6], 0 = none; fleet, far pointer at [BP+8]; text, near pointer to the output buffer at
 * [BP+0xC]; legs, word at [BP+0xE]; singular, word at [BP+0x10]); AX = the length of the text. Name provisional.
 * Works out how long a fleet needs for the first `legs` legs of its waypoint list (Fleet.waypoints, from waypoint 0 to
 * waypoint 1, 1 to 2, ...). For each leg the distance (7:0x28ea of the two positions, a double kept on the frame at
 * BP-0xE) is divided by a speed taken from the high nibble k of the next waypoint's flags byte (+0x6, byte 0x18 of the
 * pair): k below 11 gives k * k, else 7:0x49b6(fleet, from, to) decides: 0xFFFF gives -3, 0 gives 0, 1 gives 8000
 * (a stargate), other answers -2 (bit 1 clear) or -1. The turns of a leg are 1 when ftol(distance) is no more than
 * the speed, else (ftol(distance) + speed - 1) / speed in 16 bits; they are summed. A speed of 0 stops with the
 * string 8:0x8dc0(0x321) copied to the text and the text colour 0xff when hdc is set; a negative speed does the same
 * with colour 0x7f7f and the string 0x324 (-1), 0x325 (-2) or 0x326. Otherwise the text is the sum formatted with the
 * string 8:0x8df4(0x320, or 0x48d when `singular` is not 0) by _wsprintf; unless the sum is 1 or `singular` is set an
 * 's' is written over the byte after the text (no terminator is added) and the length grows by one. */
DECOMP(7, 0x2668, route_time_text, FAR_CDECL)
uint16_t route_time_text(uint16_t hdc, uint32_t fleet, uint16_t text, uint16_t legs, uint16_t singular)
{
  FRAME_ENTER_REGS(0x12, 2);
  uint16_t sp0 = rt_sp;
  uint32_t list = FAR_REC(struct Fleet, FP_SEG(fleet), FP_OFF(fleet))->waypoints;
  uint16_t waypoint_at = (uint16_t)(FP_OFF(list) + sizeof(struct WaypointListHdr));
  BP_LOCAL(uint16_ua, ROUTE_TOTAL_AT) = 0;
  uint16_t leg = 0;
  BP_LOCAL(uint16_ua, -0x10) = leg;
  int16_t speed;
  if ((int16_t)legs > 0) {
    do {
      const struct Waypoint *from = FAR_REC(struct Waypoint, FP_SEG(list), waypoint_at);
      const struct Waypoint *to = FAR_REC(struct Waypoint, FP_SEG(list), (uint16_t)(waypoint_at + sizeof(struct Waypoint)));
      uint16_t at = CALL16(distance_between_places, from->x, from->y, to->x, to->y);
      memcpy(LIN(MK_FP(rt_ss, (uint16_t)(rt_bp + ROUTE_DISTANCE_AT))), LINN(at), sizeof(double));
      uint16_t nibble = (uint16_t)((*((const uint8_t *)from + ROUTE_SPEED_NIBBLE_AT) & ROUTE_SPEED_MASK) >> ROUTE_SPEED_SHIFT);
      BP_LOCAL(uint16_ua, -2) = nibble;
      if (nibble < ROUTE_SPEED_SQUARES_BELOW) {
        speed = (int16_t)(nibble * nibble);
      } else {
        uint16_t answer = CALL16(stargate_jump_check_maybe, FP_OFF(fleet), FP_SEG(fleet), from->x, from->y, to->x, to->y);
        if (answer == 0xffff) speed = ROUTE_SPEED_TOO_FAR;
        else if (answer == 0) speed = 0;
        else if (answer == 1) speed = ROUTE_SPEED_STARGATE;
        else speed = (answer & 2) == 0 ? ROUTE_SPEED_BLOCKED_B : ROUTE_SPEED_BLOCKED_A;
      }
      if (speed == 0) {
        if (hdc != 0) (void)SetTextColor(hdc, ROUTE_COLOR_STOPPED);
        uint16_t stopped = CALL16(load_string_near, ROUTE_STRING_STOPPED, text);
        FRAME_LEAVE();
        return stopped;
      }
      if (speed < 0) {
        if (hdc != 0) (void)SetTextColor(hdc, ROUTE_COLOR_BLOCKED);
        uint16_t id = speed == ROUTE_SPEED_BLOCKED_A ? ROUTE_STRING_BLOCKED_A : speed == ROUTE_SPEED_BLOCKED_B ? ROUTE_STRING_BLOCKED_B : ROUTE_STRING_TOO_FAR;
        uint16_t blocked = CALL16(load_string_near, id, text);
        FRAME_LEAVE();
        return blocked;
      }
      double distance;
      memcpy(&distance, LIN(MK_FP(rt_ss, (uint16_t)(rt_bp + ROUTE_DISTANCE_AT))), sizeof distance);
      int16_t turns_in_range = (int16_t)fp80_to_i32_ftol(fp80_from_f64(distance));
      if (turns_in_range <= speed) {
        speed = 1;
      } else {
        int16_t whole = (int16_t)fp80_to_i32_ftol(fp80_from_f64(distance));
        speed = (int16_t)(((int32_t)(int16_t)(uint16_t)(whole + speed - 1)) / speed);
      }
      BP_LOCAL(uint16_ua, ROUTE_TOTAL_AT) = (uint16_t)(BP_LOCAL(uint16_ua, ROUTE_TOTAL_AT) + (uint16_t)speed);
      waypoint_at = (uint16_t)(waypoint_at + sizeof(struct Waypoint));
      leg++;
      BP_LOCAL(uint16_ua, -0x10) = leg;
    } while ((int16_t)leg < (int16_t)legs);
  }
  uint16_t total = BP_LOCAL(uint16_ua, ROUTE_TOTAL_AT);
  put_stack_word((uint16_t)(sp0 - 2), total);
  rt_sp = (uint16_t)(sp0 - 2);
  uint16_t format = CALL16(string_by_number, singular == 0 ? ROUTE_STRING_TURNS : ROUTE_STRING_TURNS_SINGULAR);
  uint16_t length = (uint16_t)_wsprintf(MK_FP(MEM_SEL_DGROUP, text), MK_FP(MEM_SEL_DGROUP, format), MK_FP(rt_ss, (uint16_t)(sp0 - 2)));
  rt_sp = sp0;
  if (total != 1 && singular == 0) {
    NEAR_AT(uint8_t, (uint16_t)(text + length)) = 's';
    length++;
  }
  FRAME_LEAVE();
  return length;
}

enum {
  DESIGN_RATING_LIMIT_START = 100,
  DS_F64_RATING_START = 0x1ed8, DS_F64_RATING_START_A = 0x1ee8, DS_F64_RATING_START_B = 0x1ef0, DS_F64_RATING_FACTOR = 0x1ef8,
  DS_PLAYER_RATING_BYTE_AT = 0x1e, DS_DEFENCE_ALTERNATE_MASK = 8, DS_FLAGS_80 = 0x0080,
  RACE_VALUE_RATING_KIND = 9, HULL_RATING_FIRST = 4, HULL_RATING_SECOND = 5, HULL_RATING_THIRD = 6,
  RATING_CATEGORY_WEAPON = 2, ITEM_WEAPON_SPECIAL_45 = 6, ITEM_WEAPON_NO_RANGE = 5, ITEM_WEAPON_SPECIAL_120 = 0xe,
  RATING_COUNT_CATEGORY = 0x800, RATING_COUNT_ITEM = 0xf, RATING_COUNT_TABLE_AT = 0x2f, RATING_COUNT_TABLE_LAST = 0x11,
  RATING_TRAIT_DOUBLE_MAYBE = 10, RATING_NONE = -1
};
/* design_ratings_maybe: 7:0x336a (Ghidra FUN_1030_336a), 955 bytes; x87. ENTER 0x46,0; PUSH DI; PUSH SI.
 * FAR CDECL (design, far pointer at [BP+6]; owner, signed word at [BP+8] (-1 = none); second, near pointer at
 * [BP+0xC], limit, near pointer at [BP+0xE] and flags, near pointer at [BP+0x10], each of the three may be 0);
 * AX = the first rating (-1 when the design has no weapon part and nothing else counts). Name provisional.
 * It sums, over the ShipDesign.slot_count slots with a non-zero count, two weighted sums as doubles on the frame:
 * D1 at BP-0x14 and D2 at BP-0x20, both starting from the double at DS:0x1ed8:
 *   category 2 (a weapon): the part record 2:0x50b0(item) gives w = word +0x34 (signed): D1 += count * w^4, the
 *     flags bit set 1 for the item 5, bits 1 and 2 for 0xe; and k = word +0x36 of the record, replaced by 45 for the
 *     item 6, 0 for 5, 120 for 0xe (others: skipped when k <= 0, 1 gives 50, 2 gives 100, else 200): D2 += count * k^4;
 *   (category, item) = (8, 9), (0x10, 0x12), (4, 6): D1 += count * a^4 and D2 += count * b^4 with (a, b) = (80, 40),
 *     (150, 75), (50, 25);
 *   (0x800, 0xf), only when `limit` is set: a counter grows by count.
 * When the owner is a player whose race value 28:0x21ee(row, 0xe) is 9 and the hull word is 4, 5 or 6, D1 and D2 do
 * not start from DS:0x1ed8: with bit 3 of DS:0x80 they are the doubles DS:0x1ee8 and DS:0x1ef0, else D1 = (T * C)^4
 * and D2 = T^4 with T = 10 * the signed byte at the player row + 0x1e and C the double DS:0x1ef8.
 * The rating (AX) is ftol(sqrt(sqrt(D1))), doubled with the trait 28:0x2230(row, 10) of the owner; -1 when D1 is not
 * above 0 and no weapon was found. *second = ftol(sqrt(sqrt(D2))), *limit = 100 first and later the byte of the
 * table cs:0x2f indexed by the counter (at most 17), *flags = the weapon bits. The fp80 helpers do the arithmetic
 * (doubles are stored with FSTP/FST m64, rounded; 80-bit values stay on the x87 stack). */
DECOMP(7, 0x336a, design_ratings_maybe, FAR_CDECL)
int16_t design_ratings_maybe(uint32_t design, int16_t owner, uint16_t second, uint16_t limit, uint16_t flags)
{
  FRAME_ENTER_REGS(0x46, 2);
  double d1, d2;
  memcpy(&d1, LINN(DS_F64_RATING_START), sizeof d1);
  memcpy(&d2, LINN(DS_F64_RATING_START), sizeof d2);
  uint16_t weapon_found = 0, weapon_bits = 0, counter = 0;
  uint16_t owner_row = (uint16_t)(DS_PLAYERS + (uint16_t)((uint16_t)owner * sizeof(struct Player)));
  bool race_nine = owner != -1 && CALLS(race_attribute, owner_row, RACE_VALUE_AT) == RACE_VALUE_RATING_KIND;
  if (limit != 0) NEAR_AT(uint16_ua, limit) = DESIGN_RATING_LIMIT_START;
  if (race_nine) {
    uint16_t hull = FAR_REC(struct ShipDesign, FP_SEG(design), FP_OFF(design))->hull;
    if (hull == HULL_RATING_FIRST || hull == HULL_RATING_THIRD || hull == HULL_RATING_SECOND) {
      if ((NEAR_AT(uint8_t, DS_FLAGS_80) & DS_DEFENCE_ALTERNATE_MASK) != 0) {
        d1 = fp80_to_f64(ds_f64(DS_F64_RATING_START_A));
        d2 = fp80_to_f64(ds_f64(DS_F64_RATING_START_B));
      } else {
        int16_t scaled = (int16_t)(10 * (int8_t)NEAR_AT(uint8_t, (uint16_t)(owner_row + DS_PLAYER_RATING_BYTE_AT)));
        Fp80 t = fp80_from_i16(scaled);
        Fp80 t_squared = fp80_mul(t, t);
        double stored = fp80_to_f64(t_squared);
        Fp80 t_fourth = fp80_mul(t_squared, fp80_from_f64(stored));
        Fp80 tc = fp80_mul(t, ds_f64(DS_F64_RATING_FACTOR));
        Fp80 tc_squared = fp80_mul(tc, tc);
        Fp80 tc_fourth = fp80_mul(tc_squared, tc_squared);
        d1 = fp80_to_f64(tc_fourth);
        d2 = fp80_to_f64(t_fourth);
      }
    }
  }
  const struct ShipDesign *record = FAR_REC(struct ShipDesign, FP_SEG(design), FP_OFF(design));
  uint16_t slot_count = record->slot_count;
  uint16_t slot_at = (uint16_t)(FP_OFF(design) + offsetof(struct ShipDesign, slots));
  for (uint16_t left = slot_count; left > 0; left--, slot_at = (uint16_t)(slot_at + sizeof(struct DesignSlot))) {
    const struct DesignSlot *part = FAR_REC(struct DesignSlot, FP_SEG(design), slot_at);
    if (part->count == 0) continue;
    int16_t k;
    uint16_t category = part->category;
    uint8_t item = part->item;
    if (category == RATING_CATEGORY_WEAPON) {
      weapon_found = 1;
      uint32_t weapon = CALL(kind2_record, item);
      int16_t w = (int16_t)tech_record_word(weapon, TECH_RECORD_WORD_34);
      Fp80 count = fp80_from_i32((int32_t)part->count);
      Fp80 w_squared = fp80_imul_i16(fp80_from_i16(w), w);
      double w_squared_stored = fp80_to_f64(w_squared);
      Fp80 term = fp80_mul(fp80_mul(count, w_squared), fp80_from_f64(w_squared_stored));
      d1 = fp80_to_f64(fp80_add(term, fp80_from_f64(d1)));
      weapon = CALL(kind2_record, item);
      k = (int16_t)tech_record_word(weapon, TECH_RECORD_WORD_36);
      if (item == ITEM_WEAPON_SPECIAL_45) {
        k = 0x2d;
      } else if (item == ITEM_WEAPON_NO_RANGE) {
        k = 0;
        weapon_bits |= 1;
      } else if (item == ITEM_WEAPON_SPECIAL_120) {
        k = 0x78;
        weapon_bits |= 3;
      } else if (k <= 0) {
        continue;
      } else {
        k = k == 1 ? 0x32 : k == 2 ? 0x64 : 0xc8;
      }
    } else {
      int16_t first, second_k;
      if (category == 8 && item == 9) { first = 0x50; second_k = 0x28; }
      else if (category == 0x10 && item == 0x12) { first = 0x96; second_k = 0x4b; }
      else if (category == 4 && item == 6) { first = 0x32; second_k = 0x19; }
      else {
        if (limit != 0 && category == RATING_COUNT_CATEGORY && item == RATING_COUNT_ITEM) counter = (uint16_t)(counter + part->count);
        continue;
      }
      Fp80 kf = fp80_from_i16(first);
      Fp80 k2 = fp80_mul(kf, kf);
      Fp80 k4 = fp80_mul(k2, k2);
      d1 = fp80_to_f64(fp80_add(fp80_mul(fp80_from_i32((int32_t)part->count), k4), fp80_from_f64(d1)));
      k = second_k;
    }
    Fp80 kf = fp80_from_i16(k);
    Fp80 k2 = fp80_mul(kf, kf);
    Fp80 k4 = fp80_mul(k2, k2);
    d2 = fp80_to_f64(fp80_add(fp80_mul(fp80_from_i32((int32_t)part->count), k4), fp80_from_f64(d2)));
  }
  int16_t rating;
  if (!(0.0 < d1) && weapon_found == 0) {
    rating = RATING_NONE;
  } else {
    Fp80 root = crt_sqrt_34_0d68(crt_sqrt_34_0d68(fp80_from_f64(d1)));
    rating = (int16_t)fp80_to_i32_ftol(root);
    if (owner != -1 &&
        CALL16(race_has_trait, owner_row, RATING_TRAIT_DOUBLE_MAYBE) != 0)
      rating = (int16_t)(uint16_t)((uint16_t)rating + (uint16_t)rating);
  }
  if (second != 0) {
    Fp80 root = crt_sqrt_34_0d68(crt_sqrt_34_0d68(fp80_from_f64(d2)));
    NEAR_AT(uint16_ua, second) = (uint16_t)fp80_to_i32_ftol(root);
  }
  if (flags != 0) NEAR_AT(uint16_ua, flags) = weapon_bits;
  if (limit != 0) {
    uint16_t index = (int16_t)counter >= 0x12 ? RATING_COUNT_TABLE_LAST : counter;
    NEAR_AT(uint16_ua, limit) = *FAR_REC(uint8_t, SEG_SEL(7), RATING_COUNT_TABLE_AT + index);
  }
  FRAME_LEAVE();
  return rating;
}

struct PlayerScore {
  int32_t points;
  int32_t planet_sum;
  uint16_t planets;
  uint16_t gate_starbases;
  uint16_t fleet_packed[3];
  uint16_t tech_total;
};
STATIC_SIZE(struct PlayerScore, 0x14);
enum {
  SCORE_POPULATION_UNIT = 1000, SCORE_POPULATION_MAX = 6, SCORE_PLANET_SUM_DIVISOR = 30, SCORE_POINTS_PER_GATE = 3,
  SCORE_ROW_FLAGS_AT = 0x54, SCORE_ROW_NO_TECH_POINTS = 1, SCORE_ROW_TECH_AT = 0x1a, SCORE_TECH_LEVELS = 6,
  SCORE_RATING_BIG = 2000, SCORE_DESIGN_FREE = 0xffff, SCORE_PLANET_STARBASE_HULL_RECORD_AT = 0x34,
  SCORE_FLEET_SHIFT = 3, DS_PLANET_COUNT_LOADED = 0x4d96, PLANET_POPULATION_AT = 0x28
};
/* player_score_maybe: 7:0x3832 (Ghidra FUN_1030_3832), 814 bytes. ENTER 0x58,0; PUSH DI; PUSH SI.
 * FAR CDECL (player, word at [BP+6]; out, near pointer to a PlayerScore (20 bytes) at [BP+8], 0 = none); DX:AX = the
 * points. Name provisional (it reads as the strength score of one player's empire: planets, starbases, tech levels,
 * designs and fleets). Parts of the points:
 *   each planet of the player (the planet table DS:0xB6, DS:0x4D96 records) counts 1, plus ceil(population / 1000) at most
 *     6 (the dword Planet +0x28); with a starbase (Planet.flags bit 1) whose design's hull record (2:0x507c) has a non-zero
 *     word +0x34 the gate counter grows; 9:0x4de8(planet, player) is added to a sum that gives sum / 30 and 3 points per
 *     gate; the six tech levels (signed bytes of the player row +0x1a to +0x1f, unless bit 0 of the row byte +0x54) give
 *     their sum to the tech total and v, 2v - 3 (4 to 6), 3 * (v - 3) (7 to 9) or 4v - 0x12 as points;
 *   every design that is not free (ShipDesign.flags bit 1) is rated by 7:0x079e: class 0 for no rating, 1 below 2000, else 2
 *     (-1 for a free design); the ships (signed counts above 0) of the player's fleets that are not empty are summed per
 *     class into A0, A1, A2; then points += min(planets, A0) / 2 + 2 * min(planets, A1), and when A2 > 0
 *     points += ((planets * A2) << 3) / (planets + A2) (32-bit);
 *   the three sums are packed with 7:0x2ffe into three words.
 * PlayerScore: +0 points, +4 the 9:0x4de8 sum, +8 planets, +0xA planets with a starbase gate, +0xC three packed
 * fleet sums, +0x12 the tech total. */
DECOMP(7, 0x3832, player_score_maybe, FAR_CDECL)
uint32_t player_score_maybe(uint16_t player, uint16_t out)
{
  FRAME_ENTER_REGS(0x58, 2);
  struct PlayerScore score;
  memset(&score, 0, sizeof score);
  uint16_t planet_seg = g_planet_table_segment_maybe;
  uint16_t planet_end = (uint16_t)(g_planet_table + (uint16_t)(NEAR_AT(uint16_ua, DS_PLANET_COUNT_LOADED) * sizeof(struct Planet)));
  uint16_t planet_at = g_planet_table;
  if (planet_end > planet_at) {
    do {
      const struct Planet *planet = FAR_REC(struct Planet, planet_seg, planet_at);
      if (planet->owner == player) {
        score.planets++;
        int32_t population = (int32_t)*FAR_REC(uint32_ua, planet_seg, (uint16_t)(planet_at + PLANET_POPULATION_AT));
        int32_t points = (int32_t)((uint32_t)population + 999u) / SCORE_POPULATION_UNIT;
        if (points > SCORE_POPULATION_MAX) points = SCORE_POPULATION_MAX;
        score.points = (int32_t)((uint32_t)score.points + (uint32_t)points);
        if ((planet->flags & PLANET_FLAG_STARBASE) != 0) {
          uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((uint16_t)(player << 2) + DS_STARBASE_DESIGNS));
          uint16_t design = (uint16_t)((*((const uint8_t *)planet + offsetof(struct Planet, starbase)) & STARBASE_DESIGN_MASK) * sizeof(struct ShipDesign));
          uint16_t hull = *FAR_REC(uint16_ua, FP_SEG(designs), (uint16_t)(design + FP_OFF(designs)));
          uint32_t hull_record = CALL(kind4000_400_record, hull);
          if (*FAR_REC(uint16_ua, FP_SEG(hull_record), (uint16_t)(FP_OFF(hull_record) + SCORE_PLANET_STARBASE_HULL_RECORD_AT)) != 0) score.gate_starbases++;
        }
        int16_t worth = CALLS(planet_resources_per_year, planet_at, planet_seg, player);
        score.planet_sum = (int32_t)((uint32_t)score.planet_sum + (uint32_t)(int32_t)worth);
      }
      planet_at = (uint16_t)(planet_at + sizeof(struct Planet));
    } while (planet_at < planet_end);
  }
  score.points = (int32_t)((uint32_t)score.points +
                           (uint32_t)(score.planet_sum / SCORE_PLANET_SUM_DIVISOR) + (uint32_t)(int32_t)(int16_t)(3 * score.gate_starbases));
  uint16_t row = (uint16_t)(player * sizeof(struct Player));
  if ((NEAR_AT(uint8_t, (uint16_t)(row + DS_PLAYERS + SCORE_ROW_FLAGS_AT)) & SCORE_ROW_NO_TECH_POINTS) == 0) {
    for (uint16_t i = 0; i < SCORE_TECH_LEVELS; i++) {
      int16_t level = (int8_t)NEAR_AT(uint8_t, (uint16_t)(row + DS_PLAYERS + SCORE_ROW_TECH_AT + i));
      score.tech_total = (uint16_t)(score.tech_total + (uint16_t)level);
      int16_t value = level;
      if (level >= 4) value = level < 7 ? (int16_t)(2 * level - 3) : level < 10 ? (int16_t)(3 * (level - 3)) : (int16_t)(4 * level - 0x12);
      score.points = (int32_t)((uint32_t)score.points + (uint32_t)(int32_t)value);
    }
  }
  uint16_t design_class[16];
  uint16_t designs_at = (uint16_t)((uint16_t)(player << 2) + DS_SHIP_DESIGNS);
  for (uint16_t i = 0; i < 16; i++) {
    uint32_t designs = NEAR_AT(uint32_ua, designs_at);
    uint16_t offset = (uint16_t)(i * sizeof(struct ShipDesign));
    if ((*FAR_REC(uint8_t, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + offset + offsetof(struct ShipDesign, flags))) & DESIGN_FLAG_FREE) != 0) {
      design_class[i] = SCORE_DESIGN_FREE;
    } else {
      int32_t rating = (int32_t)CALL(ship_design_rating_maybe, (uint16_t)(FP_OFF(designs) + offset), FP_SEG(designs));
      design_class[i] = rating <= 0 ? 0 : (uint32_t)rating < SCORE_RATING_BIG ? 1 : 2;
    }
  }
  uint32_t class_sum[3] = {0, 0, 0};
  if ((int16_t)g_fleet_count > 0) {
    int16_t index = 0;
    uint16_t table_at = fleet_table_off();
    do {
      uint32_t fleet_ptr = *FAR_REC(uint32_ua, fleet_table_seg(), table_at);
      if (fleet_ptr == 0) break;
      const struct Fleet *fleet = FAR_REC(struct Fleet, FP_SEG(fleet_ptr), FP_OFF(fleet_ptr));
      if (fleet->owner == player && (fleet->flags & FLEET_FLAG_EMPTY) == 0) {
        for (uint16_t slot = 0; slot < 16; slot++) {
          int16_t ships = (int16_t)fleet->ship_count[slot];
          if (ships > 0 && design_class[slot] != SCORE_DESIGN_FREE)
            class_sum[design_class[slot]] = (uint32_t)(class_sum[design_class[slot]] + (uint32_t)(int32_t)ships);
        }
      }
      table_at = (uint16_t)(table_at + 4);
      index++;
    } while (index < (int16_t)g_fleet_count);
  }
  int32_t planets = score.planets;
  int32_t least_a = planets < (int32_t)class_sum[0] ? planets : (int32_t)class_sum[0];
  int32_t least_b = planets < (int32_t)class_sum[1] ? planets : (int32_t)class_sum[1];
  score.points = (int32_t)((uint32_t)score.points + (uint32_t)(least_a / 2) + ((uint32_t)least_b << 1));
  if ((int32_t)class_sum[2] > 0) {
    int32_t denominator = (int32_t)((uint32_t)planets + class_sum[2]);
    int32_t numerator = (int32_t)(((uint32_t)planets * class_sum[2]) << SCORE_FLEET_SHIFT);
    score.points = (int32_t)((uint32_t)score.points + (uint32_t)(numerator / denominator));
  }
  for (uint16_t k = 0; k < 3; k++) score.fleet_packed[k] = pack_count_with_exponent(class_sum[k]);
  if (out != 0) memcpy(LINN(out), &score, sizeof score);
  FRAME_LEAVE();
  return (uint32_t)score.points;
}

enum {
  POP_DYING_DIVISOR = 10, POP_HUNDREDTHS = 100, POP_CROWDED_FRACTION = 4, POP_CROWD_SCALE = 1000, POP_CROWD_SQUARE_DIVISOR = 562500,
  POP_OVER_MARGIN = 10, POP_OVER_DIVISOR = -10, POP_OVER_OFFSET = 99, POP_OVER_LIMIT = -300, POP_OVER_SHIFT = 2,
  POP_ROUND_THRESHOLD = 10000000, PLANET_FRACTION_AT = 0x14, PLANET_COLONISTS_AT = 0x28,
  UI_FLAG_HALVE_GROWTH_MAYBE = 2, ROW_FLAG_HALVE_GROWTH_MAYBE = 4, POP_NONE = 0xffff
};
/* planet_population_change: 7:0x46fc (Ghidra FUN_1030_46fc), 697 bytes. ENTER 0x14,0; PUSH DI; PUSH SI.
 * FAR CDECL (planet, far pointer at [BP+6]; apply, word at [BP+0xA]); DX:AX = the signed change of the colonists
 * (Planet +0x28, a dword) in one turn, 0 for an unowned planet (owner 0xFFFF) or an empty one. Name provisional.
 * With apply set the change is added to the dword at +0x28 and the byte at +0x14 (the hundredths carried over to the
 * next turn) is replaced. Rate r = 9:0x474c(planet, owner) (signed word); pop = the colonists.
 *   r < 0 (dying off): loss = max(1, (-r * pop) / 10), the change is -(loss / 100) with the remainder (at least 1)
 *     taken from the carried hundredths (borrowing one when they run out);
 *   else the capacity cap = 9:0x48cc(planet id, owner) and the rate times 28:0x41d4(owner) as a 16-bit product (halved when bit 1 of
 *     DS:0x790 and bit 2 of the owner's row byte +0x54 are set) give a growth number g. When cap / 4 < pop (a crowded
 *     planet) with ratio = pop * 1000 / cap: below capacity g = (1000 - ratio)^2 * g / 562500; at capacity plus 10
 *     or more g = (ratio / -10 + 99, at least -300) * 4, and below that (capacity <= pop < capacity + 10) the change is 0.
 *     The change is then (g / 100) * pop, or (g * pop) / 100 when that is below 10^7, divided by 100 with the remainder
 *     (at least 1 when the change is 0) added to the carried hundredths, which carry into the change at 100 or borrow below 0.
 * All the 32-bit products are the low 32 bits of the imul. */
DECOMP(7, 0x46fc, planet_population_change, FAR_CDECL)
int32_t planet_population_change(uint32_t planet, uint16_t apply)
{
  FRAME_ENTER_REGS(0x14, 2);
  struct Planet *record = FAR_REC(struct Planet, FP_SEG(planet), FP_OFF(planet));
  uint32_t *colonists = (uint32_t *)((uint8_t *)record + PLANET_COLONISTS_AT);
  uint16_t owner = record->owner;
  if (owner == POP_NONE || *(uint32_ua *)colonists == 0) {
    FRAME_LEAVE();
    return 0;
  }
  int16_t rate = (int16_t)CALL_ORIG(9, 0x474c, FAR_CDECL, 3, FP_OFF(planet), FP_SEG(planet), owner);
  int32_t pop = (int32_t)*(uint32_ua *)colonists;
  uint8_t carried = *((uint8_t *)record + PLANET_FRACTION_AT);
  int32_t change;
  int16_t hundredths;
  if (rate < 0) {
    int32_t loss = (int32_t)(int16_t)(uint16_t)(0 - (uint16_t)rate);
    loss = (int32_t)((uint32_t)loss * (uint32_t)pop) / POP_DYING_DIVISOR;
    if (loss < 1) loss = 1;
    change = loss / POP_HUNDREDTHS;
    int32_t remainder = loss % POP_HUNDREDTHS;
    if (change == 0 && remainder == 0) remainder = 1;
    hundredths = (int16_t)(carried - (uint16_t)remainder);
    if (hundredths < 0) {
      change++;
      hundredths = (int16_t)(hundredths + POP_HUNDREDTHS);
    }
    change = (int32_t)(0 - (uint32_t)change);
  } else {
    int32_t capacity = (int32_t)CALL_ORIG(9, 0x48cc, FAR_CDECL, 2, record->id, owner);
    int16_t per_turn = (int16_t)CALL_ORIG(28, 0x41d4, FAR_CDECL, 1, owner);
    int32_t growth = (int32_t)(int16_t)(uint16_t)((int32_t)per_turn * (int32_t)rate);
    if ((g_ui_flags_a_maybe & UI_FLAG_HALVE_GROWTH_MAYBE) != 0 &&
        (NEAR_AT(uint8_t, (uint16_t)((uint16_t)(owner * sizeof(struct Player)) + DS_PLAYERS + 0x54)) & ROW_FLAG_HALVE_GROWTH_MAYBE) != 0)
      growth >>= 1;
    if (capacity / POP_CROWDED_FRACTION < pop) {
      int32_t ratio = (int32_t)((uint32_t)pop * POP_CROWD_SCALE) / capacity;
      if (pop < capacity) {
        int32_t gap = POP_CROWD_SCALE - ratio;
        int32_t squared = (int32_t)((uint32_t)gap * (uint32_t)gap);
        growth = (int32_t)((uint32_t)squared * (uint32_t)growth) / POP_CROWD_SQUARE_DIVISOR;
      } else {
        if ((int32_t)((uint32_t)capacity + POP_OVER_MARGIN) > pop) {
          FRAME_LEAVE();
          return 0;
        }
        int32_t over = ratio / POP_OVER_DIVISOR + POP_OVER_OFFSET;
        if (over < POP_OVER_LIMIT) over = POP_OVER_LIMIT;
        growth = (int32_t)((uint32_t)over << POP_OVER_SHIFT);
      }
    }
    int32_t scaled = (int32_t)((uint32_t)(growth / POP_HUNDREDTHS) * (uint32_t)pop);
    if (scaled < POP_ROUND_THRESHOLD) scaled = (int32_t)((uint32_t)growth * (uint32_t)pop) / POP_HUNDREDTHS;
    change = scaled / POP_HUNDREDTHS;
    int32_t remainder = scaled % POP_HUNDREDTHS;
    if (change == 0 && remainder == 0) remainder = 1;
    hundredths = (int16_t)(carried + (uint16_t)remainder);
    if (hundredths >= POP_HUNDREDTHS) {
      change++;
      hundredths = (int16_t)(hundredths - POP_HUNDREDTHS);
    } else if (hundredths < 0) {
      change--;
      hundredths = (int16_t)(hundredths + POP_HUNDREDTHS);
    }
  }
  if (apply != 0) {
    *((uint8_t *)record + PLANET_FRACTION_AT) = (uint8_t)hundredths;
    *(uint32_ua *)colonists = (uint32_t)(*(uint32_ua *)colonists + (uint32_t)change);
  }
  FRAME_LEAVE();
  return change;
}
