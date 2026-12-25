/* Decompiled code segment 18, part of it: shared designs, production and research. The rest of the segment: ai/ai_fleets.c.
 * Oracle: the original machine code, diffed by tests/scenarios/ai/test_ai_fleets.c. */
#include <string.h>
#include "runtime/fp80.h"
#include "src/ai.h"
#include "src/crt34.h"
#include "src/ai/ai_fleets_shared.h"

/* ---- the planets of the player ------------------------------------------------------------------------------------------------------------------- */

/* list_own_planets_shuffled: list the planets of the current player (g_object_ptr_list) in random order.
 * Tag: 18:0x60b2 FUN_1088_60b2, FAR CDECL (no arguments); no result. In the tutorial they stay in the order of the planet table. */
DECOMP(18, 0x60b2, list_own_planets_shuffled, FAR_CDECL)
void list_own_planets_shuffled(void)
{
  FRAME_ENTER_REGS(10, 2);
  g_object_ptr_count = 0;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    if (FAR_AT(struct Planet, at)->owner != g_current_player) continue;
    FAR_AT(uint32_ua, g_object_ptr_list)[g_object_ptr_count] = at;
    g_object_ptr_count++;
  }
  if ((g_program_flags_b & FLAG_B_TUTORIAL) == 0) {
    for (uint16_t n = 0; (int16_t)n < (int16_t)(g_object_ptr_count - 1); n++) {
      uint16_t other = (uint16_t)(CALL16(random_below, (uint16_t)(g_object_ptr_count - n)) + n);
      uint32_ua *list = FAR_AT(uint32_ua, g_object_ptr_list);
      uint32_t kept = list[n];
      list[n] = list[other];
      list[other] = kept;
    }
  }
  FRAME_LEAVE();
}

/* ---- ship designs --------------------------------------------------------------------------------------------------------------- */

/* best_part_for_slot: the best part that the current player can build for one kind of design slot.
 * Tag: 18:0x0366 FUN_1088_0366, FAR CDECL (slot kind, answer: near pointer to a PartQuery); AX = 1 when there is one, else 0.
 * A table in the code segment has the candidates of each slot kind in the order of preference, each a word: the category of the part (a bit
 * number), its best item, and how many items to try from there downwards. */
DECOMP(18, 0x0366, best_part_for_slot, FAR_CDECL)
uint16_t best_part_for_slot(int16_t slot_kind, uint16_t answer)
{
  enum {
    FRAME = 16, QUERY_AT = -16, DS_CANDIDATE_COUNTS = 5644 /* a byte for each slot kind */, CANDIDATES_CS_AT = 471,
    CATEGORY_BITS = 15, ITEM_SHIFT = 4, ITEM_BITS = 31, TRIES_SHIFT = 9, TRIES_BITS = 15, USABLE = 1
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint8_t *counts = &NEAR_AT(uint8_t, DS_CANDIDATE_COUNTS);
  uint16_t first = 0, found = 0;
  for (int16_t kind = 0; kind < slot_kind; kind++) first = (uint16_t)(first + counts[kind]);
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, QUERY_AT);
  for (uint16_t n = 0; n < counts[slot_kind] && !found; n++) {
    uint16_t candidate = *FAR_REC(uint16_ua, SEG_SEL(18), CANDIDATES_CS_AT + 2 * (first + n));
    query->part = (struct DesignSlot){.category = (uint16_t)(1u << (candidate & CATEGORY_BITS)), .item = candidate >> ITEM_SHIFT & ITEM_BITS, .count = 0};
    for (uint16_t tries = candidate >> TRIES_SHIFT & TRIES_BITS; tries > 0 && !found; tries--) {
      found = CALL16(check_item_usable, bp_near(QUERY_AT)) == USABLE;
      if (!found) query->part.item--;
    }
  }
  if (found) NEAR_AT(struct PartQuery, answer) = *query;
  FRAME_LEAVE();
  return found;
}

/* ShipDesign.flags: the number of the design's slot, 16 and up for starbases. */
enum { DESIGN_NUMBER_SHIFT = 2, DESIGN_NUMBER_MASK = 0x7c };
enum { NO_DESIGN = 0xffff, DS_PREVIEW_DESIGN = 9910 /* the design that create_design_in_slot leaves for a negative slot */ };
static bool is_starbase_design(const struct ShipDesign *design) { return (design->flags & DESIGN_NUMBER_MASK) >> DESIGN_NUMBER_SHIFT >= STARBASE_DESIGN_BASE; }
static void set_design_number(struct ShipDesign *design, uint16_t number)
{
  design->flags = (uint8_t)((design->flags & ~DESIGN_NUMBER_MASK) | (number << DESIGN_NUMBER_SHIFT & DESIGN_NUMBER_MASK));
}

/* The current player's ship design or starbase design n, or NULL when that slot is free. */
static const struct ShipDesign *used_design(bool starbase, uint16_t n)
{
  const struct ShipDesign *design = starbase ? own_starbase_design(n) : own_ship_design(n);
  return (design->flags & DESIGN_FLAG_FREE) != 0 ? NULL : design;
}
/* Has a design of the player this name already? A starbase may share its name with one of another hull. */
static bool name_is_taken(const struct ShipDesign *mine, bool starbase, uint16_t count)
{
  for (uint16_t n = 0; n < count; n++) {
    const struct ShipDesign *other = used_design(starbase, n);
    if (other != NULL && (!starbase || other->hull == mine->hull) && strcmp((const void *)mine->name, (const void *)other->name) == 0) return true;
  }
  return false;
}

/* name_new_design: give a new design one of the four pictures of its hull and a name from a list, both unlike those of the player's other designs.
 * Tag: 18:0x041e FUN_1088_041e, FAR CDECL (design: near pointer, first name: string number, count of names, first picture); no result.
 * When all four pictures are in use it takes any. After 20 names that are taken it adds a random number to a name.
 * The original does not check that the pictures of the other designs belong to the hull: others are noted outside of `used`. */
DECOMP(18, 0x041e, name_new_design, FAR_CDECL)
void name_new_design(uint16_t design, uint16_t first_name, uint16_t name_count, uint16_t first_picture)
{
  enum { FRAME = 18, USED_AT = -14, PICTURES = 4, TRIES = 20, NUMBERS = 100, DS_NAME_AND_NUMBER = 5689 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct ShipDesign *mine = &NEAR_AT(struct ShipDesign, design);
  uint16_t name = (uint16_t)(design + offsetof(struct ShipDesign, name));
  bool starbase = is_starbase_design(mine);
  uint16_t count = starbase ? STARBASE_DESIGNS_PER_PLAYER : SHIP_DESIGNS_PER_PLAYER;

  memset(&BP_LOCAL(uint16_ua, USED_AT), 0, PICTURES * sizeof(uint16_t));
  for (uint16_t n = 0; n < count; n++) {
    const struct ShipDesign *other = used_design(starbase, n);
    if (other != NULL && other->hull == mine->hull) BP_LOCAL(uint16_ua, (int16_t)(USED_AT + (uint16_t)(2 * (uint16_t)(other->picture - first_picture)))) = 1;
  }
  uint16_t picture = 0;
  while (picture < PICTURES && BP_LOCAL(uint16_ua, USED_AT + 2 * picture) != 0) picture++;
  if (picture == PICTURES) picture = CALL16(random_below, PICTURES);
  mine->picture = (uint16_t)(first_picture + picture);

  uint16_t tries = 0;
  do {
    uint16_t pick = CALL16(random_below, name_count);
    CALL(load_string_near, (uint16_t)(pick + first_name), name);
  } while (name_is_taken(mine, starbase, count) && ++tries < TRIES);
  if (tries == TRIES) {
    uint16_t number = CALL16(random_below, NUMBERS);
    push16(number);
    uint16_t pick = CALL16(random_below, name_count);
    uint16_t text = CALL16(string_by_number, (uint16_t)(pick + first_name));
    push32(ds_far(text));
    _wsprintf(ds_far(name), ds_far(DS_NAME_AND_NUMBER), MK_FP(rt_ss, rt_sp));
    drop_words(3);
  }
  FRAME_LEAVE();
}

/* Add to the number of ship designs or of starbase designs (the high 4 bits of a word) of the current player. */
static void change_design_count(bool starbase, int16_t by)
{
  struct Player *me = player_row(g_current_player);
  if (!starbase) me->design_count = (uint8_t)(me->design_count + by);
  else me->fleet_and_sb_counts = (uint16_t)(me->fleet_and_sb_counts + by * (PLAYER_FLEET_COUNT_MASK + 1));
}

/* commit_design_to_slot: put a design in a design slot of the current player, as new this turn and with no ships built.
 * Tag: 18:0x0630 FUN_1088_0630, FAR CDECL (design: near pointer, slot: 0 to 15 ships, 16 to 25 starbases); AX = 1.
 * A design with DESIGN_FLAG_FREE empties the slot. The log of orders gets the change; a design that is replaced is logged as deleted first. */
DECOMP(18, 0x0630, commit_design_to_slot, FAR_CDECL)
uint16_t commit_design_to_slot(uint16_t design, int16_t slot)
{
  enum { FRAME = 152, COPY_AT = -148 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct ShipDesign *copy = &BP_LOCAL(struct ShipDesign, COPY_AT);
  *copy = NEAR_AT(struct ShipDesign, design);
  set_design_number(copy, (uint16_t)slot);
  copy->turn_designed = g_current_turn;
  copy->total_remaining = 0;
  copy->total_built = 0;
  CALL(recompute_design_stats, ARG32(bp_far(COPY_AT)));

  bool starbase = slot >= STARBASE_DESIGN_BASE, is_free = (copy->flags & DESIGN_FLAG_FREE) != 0;
  uint32_t old_at = starbase ? player_starbase_design(g_current_player, (uint16_t)(slot - STARBASE_DESIGN_BASE))
                             : player_ship_design(g_current_player, (uint16_t)slot);
  struct ShipDesign *old = FAR_AT(struct ShipDesign, old_at);
  bool was_free = (old->flags & DESIGN_FLAG_FREE) != 0;
  if (was_free != is_free) {
    change_design_count(starbase, is_free ? -1 : 1);
  } else if (!was_free) {
    old->flags |= DESIGN_FLAG_FREE;
    CALL(log_design_change, ARG32(old_at));
  }
  *old = *copy;
  CALL(log_design_change, ARG32(bp_far(COPY_AT)));
  FRAME_LEAVE();
  return 1;
}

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

/* create_design_in_slot: build a design from a hull and a list of slot kinds and put it in a design slot of the current player.
 * Tag: 18:0x0000 FUN_1088_0000, FAR CDECL (slot, hull, slot kinds: far pointer to one byte per hull slot); AX = 1 when it was made.
 * A negative slot is for a starbase hull: the design is only left in the preview buffer. The hull record gives the
 * base values and how many of each part fit; when there is no part for one of the slots there is no design. */
DECOMP(18, 0x0000, create_design_in_slot, FAR_CDECL)
uint16_t create_design_in_slot(int16_t slot, uint16_t hull, uint32_t slot_kinds)
{
  enum { FRAME = 162, DESIGN_AT = -162, QUERY_AT = -20, HULL_RECORD_BYTES = 123 /* as much as a design has in common with it */ };
  FRAME_ENTER_REGS(FRAME, 2);
  struct ShipDesign *design = &BP_LOCAL(struct ShipDesign, DESIGN_AT);
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, QUERY_AT);
  memset(design, 0, sizeof *design);
  if (CALL16(query_part, bp_near(QUERY_AT), slot < 0 ? PARTS_STARBASE_HULLS : PARTS_SHIP_HULLS, hull) != 1) {
    FRAME_LEAVE();
    return 0;
  }
  const struct ShipDesign *base = FAR_AT(struct ShipDesign, query->record);
  memcpy(design, base, HULL_RECORD_BYTES);
  for (uint8_t n = 0; n < base->slot_count; n++) {
    if (CALL16(best_part_for_slot, *FAR_REC(uint8_t, FP_SEG(slot_kinds), FP_OFF(slot_kinds) + n), bp_near(QUERY_AT)) == 0) {
      FRAME_LEAVE();
      return 0;
    }
    query->part.count = base->slots[n].count;
    design->slots[n] = query->part;
  }
  design->slot_count = base->slot_count;
  design->flags &= (uint8_t)~DESIGN_FLAG_FREE;
  uint16_t made = 1;
  if (slot < 0) {
    NEAR_AT(struct ShipDesign, DS_PREVIEW_DESIGN) = *design;
  } else {
    uint16_t first_name, name_count;
    design_name_list((uint8_t)hull, &first_name, &name_count);
    set_design_number(design, (uint16_t)slot);
    CALL(name_new_design, bp_near(DESIGN_AT), first_name, name_count, base->picture);
    made = CALL16(commit_design_to_slot, bp_near(DESIGN_AT), (uint16_t)slot);
  }
  FRAME_LEAVE();
  return made;
}

/* count_ships_and_retire_designs: count the ships of a group of ship designs, find its newest design, and retire the ones that are out of date.
 * Tag: 18:0x5d3c FUN_1088_5d3c, FAR CDECL (first slot, last slot, age in turns, newest: near pointer to a slot number, outdated: near pointer to a byte for
 * each slot); AX = the ships that exist, at most 32000.
 * *newest is 0xffff when all slots are free. A design older than `age` is deleted when no ship of it is left; otherwise outdated[slot] becomes 1. */
DECOMP(18, 0x5d3c, count_ships_and_retire_designs, FAR_CDECL)
uint16_t count_ships_and_retire_designs(int16_t first, int16_t last, uint16_t age, uint16_t newest_at, uint16_t outdated)
{
  enum { FRAME = 150, COPY_AT = -150, SHIPS_MAX = 32000 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t ships = 0;
  uint16_ua *newest = &NEAR_AT(uint16_ua, newest_at);
  *newest = NO_DESIGN;
  for (int16_t n = first; n <= last; n++) {
    uint16_t slot = (uint16_t)n;
    if (design_free(slot)) continue;
    const struct ShipDesign *design = own_ship_design(slot);
    ships += design->total_remaining;
    if (*newest == NO_DESIGN || own_ship_design(*newest)->turn_designed < design->turn_designed) *newest = slot;
    if ((uint16_t)(g_current_turn - design->turn_designed) <= age) continue;
    if (design->total_remaining == 0) drop_design(slot, COPY_AT);
    else NEAR_AT(uint8_t, outdated + slot) = 1;
  }
  FRAME_LEAVE();
  return (uint16_t)(ships > SHIPS_MAX ? SHIPS_MAX : ships);
}

/* ---- research and the need for colonizers -------------------------------------------------------------------------------------------------------- */

/* Write the research order of the current player to the log of orders. */
static void log_research(uint16_t word_at)
{
  enum { LOG_RESEARCH_BYTES = 2 };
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
  uint16_t word_at = bp_near(LOG_WORD_AT);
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

/* Note which of the player's designs are colony ships; *built gets how many ships of them were ever built. False when there is none. */
static bool find_colony_designs(bool *is_colony_ship, uint32_t *built)
{
  bool any = false;
  *built = 0;
  for (uint16_t slot = 0; slot < SHIP_DESIGNS_PER_PLAYER; slot++) {
    const struct ShipDesign *design = own_ship_design(slot);
    is_colony_ship[slot] = !design_free(slot) && (design->hull == HULL_MINI_COLONY_SHIP || design->hull == HULL_COLONY_SHIP);
    if (!is_colony_ship[slot]) continue;
    any = true;
    *built += design->total_built;
  }
  return any;
}
static int16_t count_fleets_with(const bool *designs)
{
  int16_t fleets = 0;
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    uint16_t slot = 0;
    while (slot < SHIP_DESIGNS_PER_PLAYER && !(designs[slot] && fleet_ships(fleet, slot) > 0)) slot++;
    if (fleet->owner == g_current_player && slot < SHIP_DESIGNS_PER_PLAYER) fleets++;
  }
  return fleets;
}
static uint16_t planets_of_all_players(void)
{
  uint16_t planets = 0;
  for (int16_t player = 0; player < (int16_t)g_player_count; player++) {
    const struct Player *row = player_row((uint16_t)player);
    if ((row->status_flags & PLAYER_STATUS_BIT_0) != 0) planets = (uint16_t)(planets + row->planet_count);
  }
  return planets;
}
/* The rules of wants_colony_ship. */
static bool colony_ship_is_due(uint16_t colonizers)
{
  enum { EARLY_TURNS = 30, LOST_SHIPS = 25, FEW_COLONIZERS = 4 };
  if (colonizers != 0) NEAR_AT(uint16_ua, colonizers) = 0;
  if ((player_row(g_current_player)->status_flags & PLAYER_AI_LEVEL_MASK) == 0 && (g_current_turn & 1) != 0) return false;
  if (g_current_turn < EARLY_TURNS) return true;
  bool is_colony_ship[SHIP_DESIGNS_PER_PLAYER];
  uint32_t built;
  if (!find_colony_designs(is_colony_ship, &built)) return false;
  int16_t fleets = count_fleets_with(is_colony_ship);
  if (colonizers != 0) NEAR_AT(uint16_ua, colonizers) = (uint16_t)fleets;
  if ((int16_t)(g_universe_size_index * 20 + 10) < fleets) return false;
  int16_t taken_or_bound = (int16_t)(uint16_t)(planets_of_all_players() + (uint16_t)fleets);
  if ((int16_t)(uint16_t)(g_planet_count_in_game * 4) / 5 < taken_or_bound) return false;
  return built - (uint32_t)(int32_t)taken_or_bound <= LOST_SHIPS || (fleets <= FEW_COLONIZERS && CALL16(random_below, 2) == 0);
}

/* wants_colony_ship: should the computer player build one more colony ship?
 * Tag: 18:0x2ba6 FUN_1088_2ba6, FAR CDECL (colonizers: near pointer that gets the number of fleets with colony ships, or 0); AX = 1 or 0.
 * Always in the first 30 turns (a player of the lowest level only in even turns); later while there are designs for it, fewer such
 * fleets than the size of the universe allows, and more than a fifth of the planets free. When more than 25 ships of these designs
 * were built than there are planets and fleets (the others were lost), only one time in two and with at most 4 such fleets. */
DECOMP(18, 0x2ba6, wants_colony_ship, FAR_CDECL)
uint16_t wants_colony_ship(uint16_t colonizers)
{
  FRAME_ENTER_REGS(58, 2);
  uint16_t answer = colony_ship_is_due(colonizers);
  FRAME_LEAVE();
  return answer;
}

/* ---- production queues ---------------------------------------------------------------------------------------------------------- */

/* Does a production queue have an item of this class with a number from `first` to `last`? */
static bool queue_has(uint32_t queue, uint16_t item_class, uint16_t first, uint16_t last)
{
  for (uint16_t n = 0; n < FAR_AT(struct ListHeader, queue)->count; n++) {
    uint32_t entry = PROD_QUEUE_ENTRY(queue, n);
    if (prod_entry_class(entry) == item_class && prod_entry_item(entry) >= first && prod_entry_item(entry) <= last) return true;
  }
  return false;
}
/* What the selected planet can still add to its open queue: the near address of entry n, and the first entry with some of a planet item left, or -1. */
static uint16_t available_at(int16_t n) { return (uint16_t)(g_available_items + (uint16_t)(n * 4)); }
static uint32_ua *available_item(int16_t n) { return &NEAR_AT(uint32_ua, available_at(n)); }
static int16_t find_available(uint16_t item)
{
  for (int16_t n = 0; n < (int16_t)g_available_item_count; n++) {
    uint32_t entry = *available_item(n);
    if (prod_entry_class(entry) == PROD_CLASS_PLANET && prod_entry_item(entry) == item && prod_entry_quantity(entry) >= 1) return n;
  }
  return -1;
}
static uint32_t with_item(uint32_t entry, uint16_t item) { return (entry & ~(uint32_t)PRODITEM_ITEM_DWORD_MASK) | prod_entry(item, 0, 0); }
static uint32_t with_quantity(uint32_t entry, uint16_t quantity) { return (entry & ~(uint32_t)PRODITEM_QTY_MASK) | prod_entry(0, quantity, 0); }

enum { QUEUE_FULL = 200, QUEUE_GROWTH = 3 };
/* queue_production: put an item in the production queue of the selected planet.
 * Tag: 18:0x2732 FUN_1088_2732, FAR CDECL (item, quantity, item class, position: QUEUE_FRONT, QUEUE_END or QUEUE_ALONE); no result.
 * Nothing happens when the queue already has more than 200 entries. When no queue is being edited the
 * function opens one itself, limits the quantity to what the list of possible items allows, and closes it again. */
DECOMP(18, 0x2732, queue_production, FAR_CDECL)
void queue_production(uint16_t item, uint16_t quantity, uint16_t item_class, uint16_t position)
{
  enum { FRAME = 260, CHOICES_AT = -260 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_current_planet_queue != 0 && FAR_AT(struct ListHeader, g_current_planet_queue)->count > QUEUE_FULL) {
    FRAME_LEAVE();
    return;
  }
  bool opened = g_production_list == 0;
  if (opened) {
    CALL(production_open_queue, bp_near(CHOICES_AT));
    const uint32_ua *choices = &BP_LOCAL(uint32_ua, CHOICES_AT);
    int16_t n = 0;
    while (n < (int16_t)g_available_item_count && (prod_entry_item(choices[n]) != item || prod_entry_class(choices[n]) != item_class)) n++;
    if (n >= (int16_t)g_available_item_count) quantity = 0;
    else if (prod_entry_quantity(choices[n]) < quantity) quantity = prod_entry_quantity(choices[n]);
  }
  if (quantity != 0) {
    struct ListHeader *queue = FAR_AT(struct ListHeader, g_production_list);
    if (position != QUEUE_ALONE && queue->capacity == queue->count) {
      g_production_list = CALL(typed_array_resize, ARG32(g_production_list), (uint16_t)(queue->count + QUEUE_GROWTH));
      queue = FAR_AT(struct ListHeader, g_production_list);
    }
    if (position == QUEUE_ALONE) queue->count = 0;
    uint16_t at = position == QUEUE_FRONT ? 0 : queue->count;
    if (position == QUEUE_FRONT) {
      uint32_t first = g_production_list + sizeof(struct ListHeader);
      CALL(crt_far_memmove, ARG32(first + sizeof(uint32_t)), ARG32(first), (uint16_t)(queue->count * sizeof(uint32_t)));
    }
    PROD_QUEUE_ENTRY(g_production_list, at) = prod_entry(item, quantity, item_class);
    queue->count++;
  }
  if (opened) CALL(production_close_queue, quantity != 0);
  FRAME_LEAVE();
}

/* The resources a planet has for its queue: all of them, or what is left after research (as the selected planet's setting says). */
static int32_t resources_for_queue(uint32_t planet)
{
  int32_t resources = CALLS(planet_resources_per_year, ARG32(planet), g_current_player);
  if ((cursor_planet()->installations_2 & PLANET_LEFTOVER_RESEARCH_ONLY) != 0) return resources;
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
  amounts[MINERAL_COUNT] = (uint32_t)resources_for_queue(planet);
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
    for (int16_t n = 0; n < FAR_AT(struct ListHeader, queue)->count; n++) {
      uint32_t entry = queue + sizeof(struct ListHeader) + (uint16_t)n * sizeof(uint32_t);
      CALL(production_item_cost, ARG32(planet), ARG32(entry), bp_near(ITEM_COST_AT), g_current_player, 0);
      for (uint16_t k = 0; k < COST_WORDS; k++) total[k] += (&BP_LOCAL(uint32_ua, ITEM_COST_AT))[k];
    }
  }
  FRAME_LEAVE();
}

/* How many turns it takes until entry n of the selected planet's queue is done; `never` when it is never done. */
static int16_t queue_finish_turns(uint32_t queue, uint16_t n, int16_t turns_at, int16_t never)
{
  uint16_t at = bp_near(turns_at);
  CALL(production_item_finish_turns, DS_CURSOR_PLANET, MEM_SEL_DGROUP, ARG32(queue), n, at, 0);
  int16_t turns = NEAR_AT(int16_ua, at);
  return turns == -1 ? never : turns;
}

/* Is this an item that gives minerals or colonists later, so that nothing goes in front of it? */
static bool is_investment(uint32_t entry)
{
  uint16_t item = prod_entry_item(entry);
  return prod_entry_class(entry) == PROD_CLASS_PLANET && (item == PROD_MINE || item == PROD_AUTO_ALCHEMY || item == PROD_ALCHEMY || item == PROD_TERRAFORM);
}
/* How many mines the selected planet can still work, and pay for this turn. */
static int32_t mines_to_build(int32_t resources)
{
  int32_t mines = sub32(CALLS(planet_max_mines, ARG32(ds_far(DS_CURSOR_PLANET)), g_current_player, 1),
                        (int32_t)((cursor_planet()->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT));
  if (mines < 0) mines = 0;
  int32_t mine_cost = CALLS(race_attribute, race_of(g_current_player), RACE_ATTR_MINE_COST);
  return mul32(mine_cost, mines) > resources ? idiv32(resources, mine_cost) : mines;
}
/* Take the first entry out of the selected planet's queue. */
static void remove_first_entry(void)
{
  struct ListHeader *queue = FAR_AT(struct ListHeader, g_current_planet_queue);
  queue->count--;
  uint32_t front = g_current_planet_queue + sizeof(struct ListHeader);
  CALL(crt_far_memmove, ARG32(front), ARG32(front + sizeof(uint32_t)), (uint16_t)(queue->count * sizeof(uint32_t)));
}

/* The frame of build_mines_first, and "never" as a number of turns: with the queue as it is, and with a new entry in front. */
enum {
  MINES_FRAME = 302, CHOICES_AT = -298, COST_AT = -42, ITEM_AT = -26, WITH_ALCHEMY_AT = -22, WITH_MINES_AT = -20, NOW_AT = -18,
  NEVER_NOW = 600, NEVER_LATER = 700
};
/* The work of build_mines_first on one planet. */
static void mines_first_on_planet(uint32_t planet)
{
  const struct Planet *p = FAR_AT(struct Planet, planet);
  if (p->queue == 0) return;
  BP_LOCAL(uint32_ua, ITEM_AT) = PROD_QUEUE_ENTRY(p->queue, 0);
  if (is_investment(BP_LOCAL(uint32_ua, ITEM_AT))) return;
  CALL(select_object, OBJECT_PLANET, p->id);
  int16_t turns_now = queue_finish_turns(g_current_planet_queue, 0, NOW_AT, NEVER_NOW);
  if (turns_now == 1) return;
  CALL(production_item_cost, ARG32(planet), ARG32(bp_far(ITEM_AT)), bp_near(COST_AT), g_current_player, 1);
  int32_t resources = resources_for_queue(ds_far(DS_CURSOR_PLANET));
  if (mul32((int16_t)(turns_now - 1), resources) < (&BP_LOCAL(int32_ua, COST_AT))[MINERAL_COUNT]) return; /* it waits for resources */

  int32_t mines = mines_to_build(resources);
  CALL(production_open_queue, bp_near(CHOICES_AT));
  int16_t turns_with_mines = NEVER_LATER;
  if (mines > 0) {
    CALL(queue_production, PROD_MINE, (uint16_t)mines, PROD_CLASS_PLANET, QUEUE_FRONT);
    CALL(production_close_queue, 1);
    turns_with_mines = queue_finish_turns(g_current_planet_queue, 1, WITH_MINES_AT, NEVER_LATER);
    uint32_ua *entry = &PROD_QUEUE_ENTRY(g_current_planet_queue, 0);
    *entry = with_quantity(with_item(*entry, PROD_AUTO_ALCHEMY), 1);
  } else {
    CALL(queue_production, PROD_AUTO_ALCHEMY, 1, PROD_CLASS_PLANET, QUEUE_FRONT);
    CALL(production_close_queue, 1);
  }
  int16_t turns_with_alchemy = queue_finish_turns(g_current_planet_queue, 1, WITH_ALCHEMY_AT, NEVER_LATER);
  if ((turns_with_alchemy < turns_now && turns_with_alchemy < turns_with_mines) || mines < 1) return;
  uint32_ua *entry = &PROD_QUEUE_ENTRY(g_current_planet_queue, 0);
  *entry = with_item(*entry, PROD_MINE);
  if (turns_with_mines <= turns_now) *entry = with_quantity(*entry, (uint16_t)mines);
  else remove_first_entry();
}

/* build_mines_first: put mines in front of a planet's production queue where that gets the first item done sooner.
 * Tag: 18:0x0f1a FUN_1088_0f1a, FAR CDECL (no arguments); no result.
 * Every own planet is selected in turn. When its first item (not a mine, alchemy or terraforming) waits for minerals, not for
 * resources, the mines that the planet can work and pay for this turn are queued in front. That is then compared with alchemy in the
 * same place: alchemy stays when it is quicker than both (and always when no mine can be built); mines stay when they do not delay the item;
 * else the new entry goes. */
DECOMP(18, 0x0f1a, build_mines_first, FAR_CDECL)
void build_mines_first(void)
{
  FRAME_ENTER_REGS(MINES_FRAME, 2);
  uint32_t planet;
  for (int16_t n = 0; (planet = own_planet_at(n)) != 0; n++) mines_first_on_planet(planet);
  FRAME_LEAVE();
}

/* How many defenses a planet builds under attack, and *alchemy: the units of alchemy in front of them. A defense takes 5 of each mineral and is
 * counted as 25 resources; above 5 wanted ones a sixth is taken off. For those that the minerals do not pay for: 5 units of alchemy each. */
static int16_t defenses_to_queue(const int32_ua *budget, int16_t available, int16_t *alchemy)
{
  enum { DEFENSE_MINERALS = 5, DEFENSE_RESOURCES = 25, DEFENSES_MAX = 100, MANY = 5, ALCHEMY_PER_DEFENSE = 5, DEFENSE_WITH_ALCHEMY = 150,
         TRAIT_MINERAL_ALCHEMY = 6, ALCHEMY_COST = 100, ALCHEMY_COST_WITH_TRAIT = 25 };
  *alchemy = 0;
  int16_t affordable = DEFENSES_MAX;
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++)
    if (budget[mineral] / DEFENSE_MINERALS < affordable) affordable = (int16_t)(budget[mineral] / DEFENSE_MINERALS);
  int32_t resources = budget[MINERAL_COUNT];
  int16_t wanted = (int16_t)(resources / DEFENSE_RESOURCES);
  if (wanted > MANY) wanted = (int16_t)(wanted + wanted / -6);
  if (available < wanted) wanted = available;
  if (wanted <= affordable) return wanted;
  resources += resources / -10;
  int16_t each = CALL16(race_has_trait, race_of(g_current_player), TRAIT_MINERAL_ALCHEMY) == 0 ? ALCHEMY_COST : ALCHEMY_COST_WITH_TRAIT;
  int16_t more = (int16_t)idiv32(sub32(resources, (int16_t)(uint16_t)(each * affordable)), DEFENSE_WITH_ALCHEMY);
  if (more < 0) more = 0;
  *alchemy = (int16_t)(more * ALCHEMY_PER_DEFENSE);
  return (int16_t)(affordable + more);
}

/* queue_defenses: put defenses at the front of the queue of a planet, and alchemy when the minerals do not reach for all of them.
 * Tag: 18:0x41f0 FUN_1088_41f0, FAR CDECL (planet: far pointer, choices: near buffer for the list of possible items); no result.
 * Nothing happens while defenses are queued, and below 50 resources. */
DECOMP(18, 0x41f0, queue_defenses, FAR_CDECL)
void queue_defenses(uint32_t planet, uint16_t choices)
{
  enum { FRAME = 30, BUDGET_AT = -26, MIN_RESOURCES = 50 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *p = FAR_AT(struct Planet, planet);
  if (p->queue == 0 || !queue_has(p->queue, PROD_CLASS_PLANET, PROD_DEFENSE, PROD_DEFENSE)) {
    CALL(planet_budget, ARG32(planet), bp_near(BUDGET_AT));
    const int32_ua *budget = &BP_LOCAL(int32_ua, BUDGET_AT);
    if (budget[MINERAL_COUNT] >= MIN_RESOURCES) {
      CALL(select_object, OBJECT_PLANET, p->id);
      CALL(production_open_queue, choices);
      int16_t n = find_available(PROD_DEFENSE), defenses = 0, alchemy = 0;
      if (n >= 0) defenses = defenses_to_queue(budget, (int16_t)prod_entry_quantity(*available_item(n)), &alchemy);
      if (defenses > 0) CALL(queue_production, PROD_DEFENSE, (uint16_t)defenses, PROD_CLASS_PLANET, QUEUE_FRONT);
      if (alchemy > 0) CALL(queue_production, PROD_ALCHEMY, (uint16_t)alchemy, PROD_CLASS_PLANET, QUEUE_FRONT);
      CALL(production_close_queue, defenses > 0 || alchemy > 0);
    }
  }
  FRAME_LEAVE();
}

/* queue_defenses_under_bombers: build defenses on every own planet that bombers orbit.
 * Tag: 18:0x419a FUN_1088_419a, FAR CDECL (choices: near buffer for the list of possible items); no result. */
DECOMP(18, 0x419a, queue_defenses_under_bombers, FAR_CDECL)
void queue_defenses_under_bombers(uint16_t choices)
{
  FRAME_ENTER_REGS(4, 2);
  uint32_t planet;
  for (int16_t n = 0; (planet = own_planet_at(n)) != 0; n++) {
    if (planet_info(FAR_AT(struct Planet, planet)->id)->bombers_above != 0) CALL(queue_defenses, ARG32(planet), choices);
  }
  FRAME_LEAVE();
}

/* ---- starbases and mineral packets ---------------------------------------------------------------------------------------------- */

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

enum { NAMES_STARBASE = 0x421, NAMES_STARBASE_COUNT = 13 };
/* make_starbase_design: design a starbase and put it in a starbase design slot.
 * Tag: 18:0x4bce FUN_1088_4bce, FAR CDECL (slot 0-9, level 1-3, parts: offset in the lists of slot kinds or -1, hull); AX = 1 when it was made.
 * With parts -1 the slot number decides between a fort and a station. Below level 3 slots with 4 or more of a part keep a half (level 2) or
 * a quarter (level 1) of them; at level 1 all players but kind 4 also take one out of the smaller ones (of a lone part only in
 * orbital slots, which leaves none). */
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
    *design = NEAR_AT(struct ShipDesign, DS_PREVIEW_DESIGN);
    for (uint16_t k = 0; level < LEVEL_FULL && k < design->slot_count; k++) {
      struct DesignSlot *part = &design->slots[k];
      if (part->count >= FULL_SLOT) part->count = (uint8_t)(part->count >> (LEVEL_FULL - level));
      else if (level <= LEVEL_LOW && ai_kind(g_current_player) != PLAYER_AI_KIND_4 && (part->category == PARTS_ORBITAL || part->count > 1)) part->count--;
    }
    uint16_t number = (uint16_t)(slot + STARBASE_DESIGN_BASE);
    set_design_number(design, number);
    CALL(name_new_design, bp_near(DESIGN_AT), NAMES_STARBASE, NAMES_STARBASE_COUNT, design->picture);
    made = CALL16(commit_design_to_slot, bp_near(DESIGN_AT), number);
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
  uint16_t estimate = planet->population_estimate;
  if (estimate >> DEFENSE_SHIFT >= STRONG_DEFENSES && (estimate & POPULATION_ESTIMATE_MASK) >= SMALL_POPULATION) return false;
  if (is_alternate_reality(planet->owner)) return false;
  return !has_starbase(planet) || primary_trait(planet->owner) != PRIMARY_TRAIT_PACKET_PHYSICS;
}

/* Has a planet a starbase and the minerals for packets, and is its player one that throws them? */
static bool may_throw_packets(const struct Planet *planet, const int32_ua *minerals)
{
  enum { LEVEL_2 = 4, MIN_MINERALS = 3000 };
  if (ai_kind(g_current_player) == PLAYER_AI_KIND_4 || queue_has(g_production_list, PROD_CLASS_PLANET, PROD_PACKET_IRONIUM, PROD_PACKET_MIXED)) return false;
  if ((player_row(g_current_player)->status_flags & PLAYER_AI_LEVEL_MASK) <= LEVEL_2) return false;
  return add32(add32(minerals[1], minerals[2]), minerals[0]) > MIN_MINERALS && has_starbase(planet);
}
/* A random planet in range that is worth a packet, or NULL. The range is a square, from a table by the number of drivers, and three times as
 * big for a planet with more than 12500 of a mineral on its surface. */
static const struct Planet *choose_packet_target(const struct Planet *thrower, uint16_t two_drivers)
{
  enum { RANGES_CS_AT = 771, MANY_MINERALS = 12500 };
  int32_t range = *FAR_REC(int32_ua, SEG_SEL(18), RANGES_CS_AT + two_drivers * 4);
  uint16_t rich = 0;
  while (rich < MINERAL_COUNT && (int32_t)thrower->surface_cargo[rich] <= MANY_MINERALS) rich++;
  if (rich < MINERAL_COUNT) range *= 3;
  uint16_t targets = 0;
  const struct Planet *target = NULL;
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *other = FAR_AT(struct Planet, known_planet_at(n));
    if (!planet_is_packet_target(other) || distance_squared_32(planet_position(thrower->id), planet_position(other->id)) > range) continue;
    if (CALL16(random_below, ++targets) == 0) target = other;
  }
  return target;
}
static void queue_packets(uint16_t item, uint16_t count) { CALL(queue_production, item, count, PROD_CLASS_PLANET, QUEUE_END); }
/* Mixed packets when there is enough of all three minerals, else packets of what the planet can spare of each. */
static void queue_spare_minerals(const int32_ua *minerals)
{
  enum { EXTRA_GERMANIUM = 20000, EXTRA_PACKETS = 80, PACKET_COST = 200, PACKETS_MAX = 25 };
  if (minerals[2] > EXTRA_GERMANIUM && CALL16(random_below, 3) != 0) queue_packets(PROD_PACKET_IRONIUM + 2, EXTRA_PACKETS);
  if (minerals[0] > 3000 && minerals[1] > 4000 && minerals[2] > 3000) {
    queue_packets(PROD_PACKET_MIXED, 30);
  } else if (minerals[0] > 1500 && minerals[1] > 2250 && minerals[2] > 1500) {
    queue_packets(PROD_PACKET_MIXED, 15);
  } else {
    for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
      int32_t spare = sub32(minerals[mineral], mineral == CARGO_BORANIUM ? 2500 : 1250);
      if (spare <= 0) continue;
      int32_t packets = at_least_one(idiv32(spare, PACKET_COST));
      queue_packets(PROD_PACKET_IRONIUM + mineral, (uint16_t)(packets > PACKETS_MAX ? PACKETS_MAX : packets));
    }
  }
}

/* queue_mineral_packet: now and then a rich planet with a mass driver of warp 10 or more throws minerals at an enemy planet.
 * Tag: 18:0x4cf4 FUN_1088_4cf4, FAR CDECL (planet: far pointer, the selected one with its queue open; minerals: near pointer to the
 * amounts it has); AX = 1 when packets were queued.
 * Not for players of kind 4 and of the two lowest levels, and only one turn in four. The packet is sent at warp 13. */
DECOMP(18, 0x4cf4, queue_mineral_packet, FAR_CDECL)
uint16_t queue_mineral_packet(uint32_t planet, uint16_t minerals)
{
  enum { FRAME = 36, TWO_DRIVERS_AT = -18, MIN_WARP = 10, PACKET_WARP = 13 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *thrower = FAR_AT(struct Planet, planet), *target = NULL;
  const int32_ua *amounts = &NEAR_AT(int32_ua, minerals);
  if (may_throw_packets(thrower, amounts) && CALLS(planet_mass_driver_warp, ARG32(planet), bp_near(TWO_DRIVERS_AT)) >= MIN_WARP && CALL16(random_below, 4) == 0)
    target = choose_packet_target(thrower, BP_LOCAL(uint16_ua, TWO_DRIVERS_AT));
  if (target != NULL) {
    g_cursor_what_word = (uint16_t)((g_cursor_what_word & ~(ROUTE_WARP_MASK | PLANET_ROUTE_TARGET_MASK)) | (PACKET_WARP - ROUTE_WARP_BASE) << ROUTE_WARP_SHIFT |
                                    ((target->id + 1) & PLANET_ROUTE_TARGET_MASK));
    CALL(planet_record_io, STORE_SELECTED, DS_CURSOR_PLANET);
    queue_spare_minerals(amounts);
  }
  FRAME_LEAVE();
  return target != NULL;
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

/* The starbase design to build on a planet that should get its first one, or NO_DESIGN. */
static uint16_t first_starbase_for(uint32_t at, uint16_t design)
{
  enum { MIN_COLONISTS = 80 };
  if (ai_kind(g_current_player) == PLAYER_AI_KIND_4) return CALL16(starbase_design_for_planet, ARG32(at));
  const struct Planet *planet = FAR_AT(struct Planet, at);
  if (has_starbase(planet) && (planet->starbase & PLANET_STARBASE_DESIGN_MASK) < STARBASE_DESIGNS_PER_PLAYER) return NO_DESIGN;
  if (colonists_of(planet) < MIN_COLONISTS || planet_info(planet->id)->own_worth != 0) return NO_DESIGN;
  return find_hub(planet->id) == freight_hubs()->count ? NO_DESIGN : design;
}

/* queue_first_starbases: build a starbase on the planets that should have one.
 * Tag: 18:0x50ee FUN_1088_50ee, FAR CDECL (choices: near buffer for the list of possible items, design); no result.
 * Not for players of kind 5. For kind 4 starbase_design_for_planet chooses the planets and the design; the others take the freight hubs with 8000 colonists
 * that have no starbase and no worth noted. In the tutorial only in the first 30 turns. */
DECOMP(18, 0x50ee, queue_first_starbases, FAR_CDECL)
void queue_first_starbases(uint16_t choices, uint16_t design)
{
  enum { TUTORIAL_GAME_ID = 9236297, LAST_TURN = 30 };
  FRAME_ENTER_REGS(18, 2);
  uint16_t kind = ai_kind(g_current_player);
  bool tutorial = (g_program_flags_b & FLAG_B_TUTORIAL) != 0 || (g_game_id == TUTORIAL_GAME_ID && kind == PLAYER_AI_KIND_1);
  bool builds = kind != PLAYER_AI_KIND_5 && !(tutorial && g_current_turn > LAST_TURN);
  for (uint16_t n = 0; builds && n < g_planet_count; n++) {
    uint32_t at = known_planet_at(n);
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (planet->owner != g_current_player) continue;
    uint16_t wanted = first_starbase_for(at, design);
    if (wanted == NO_DESIGN) continue;
    CALL(select_object, OBJECT_PLANET, planet->id);
    CALL(production_open_queue, choices);
    bool queued = queue_has(g_production_list, PROD_CLASS_STARBASE, STARBASE_DESIGN_BASE, PROD_ITEM_MASK);
    if (!queued) queue_starbase(wanted);
    CALL(production_close_queue, !queued);
  }
  FRAME_LEAVE();
}

/* The design a player of kind 5 should build next on a planet, or -1 for none: g_ai5_starbase_states points to the states of the ten designs. */
static int16_t next_design_by_state(uint32_t planet)
{
  enum { SMALL_DESIGNS = 4, GROUP = 3, CAPACITY_MIN = 15 };
  uint16_t design = (uint16_t)(FAR_AT(struct Planet, planet)->starbase & PLANET_STARBASE_DESIGN_MASK);
  const uint8_t *states = &NEAR_AT(uint8_t, g_ai5_starbase_states);
  bool upgrade = states[design] == DESIGN_OUTDATED || (states[design] == DESIGN_OLD && CALLS(random_below, 100) < 10);
  if (!upgrade) {
    if (design >= SMALL_DESIGNS && design != 6 && design != 9 && CALLS(random_below, 100) < 8) return (int16_t)(design + 1);
    if (design >= SMALL_DESIGNS) return -1;
    int16_t percent = CALLS(planet_capacity_percent, ARG32(planet));
    if (percent <= CAPACITY_MIN || (int16_t)((percent - CAPACITY_MIN) * 6) <= CALLS(random_below, 100)) return -1;
  }
  uint16_t next = (uint16_t)(design + (design < SMALL_DESIGNS ? 1 : GROUP));
  if (design >= SMALL_DESIGNS) return (int16_t)(next >= STARBASE_DESIGNS_PER_PLAYER ? next - 2 * GROUP : next);
  while (next < 9 && NEAR_AT(uint8_t, (uint16_t)(g_ai5_starbase_states + next)) != DESIGN_READY) next++;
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
  uint16_t kind = ai_kind(g_current_player);
  int16_t next = -1;
  if (has_starbase(p) && queue_has(g_production_list, PROD_CLASS_STARBASE, STARBASE_DESIGN_BASE, PROD_ITEM_MASK)) next = -1;
  else if (kind == PLAYER_AI_KIND_5) next = next_design_by_state(planet);
  else if (has_starbase(p) && (kind != PLAYER_AI_KIND_4 || g_current_turn >= KIND_4_FROM_TURN)) next = next_design_by_family(p, base);
  if (next >= 0) queue_starbase((uint16_t)next);
  FRAME_LEAVE();
  return next >= 0;
}

/* ---- the production of all planets ---------------------------------------------------------------------------------------------- */

enum { COST_KINDS = 4 /* the three minerals and the resources */, MOST_AT_ONCE = 4 };
static uint16_t at_most(uint16_t quantity, uint16_t most) { return quantity > most ? most : quantity; }

/* queue_terraforming: queue up to 4 units of terraforming when the environment of a planet is not ideal.
 * Tag: 18:0x5584 FUN_1088_5584, FAR CDECL (planet: far pointer, the selected one with its queue open; available: not used; spent: near pointer to the costs so
 * far); AX = 1 when it was queued, else 0.
 * Not for players of kind 4, below 20000 colonists, and while terraforming is queued. The original means to add the price to `spent`, but it has set the
 * quantity to 0 by then, so nothing is added. */
DECOMP(18, 0x5584, queue_terraforming, FAR_CDECL)
uint16_t queue_terraforming(uint32_t planet, uint16_t available, uint16_t spent)
{
  enum { FRAME = 28, COST_AT = -22, MIN_COLONISTS = 200 };
  (void)available;
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *p = FAR_AT(struct Planet, planet);
  int16_t n = -1;
  if (ai_kind(g_current_player) != PLAYER_AI_KIND_4 && colonists_of(p) >= MIN_COLONISTS &&
      !queue_has(g_production_list, PROD_CLASS_PLANET, PROD_TERRAFORM, PROD_TERRAFORM) &&
      memcmp(p->env_current, player_row(g_current_player)->env_center, sizeof p->env_current) != 0)
    n = find_available(PROD_TERRAFORM);
  if (n >= 0) {
    CALL(queue_production, PROD_TERRAFORM, at_most(prod_entry_quantity(*available_item(n)), MOST_AT_ONCE), PROD_CLASS_PLANET, QUEUE_END);
    *available_item(n) = with_quantity(*available_item(n), 0);
    CALL(production_item_cost, ARG32(planet), ARG32(ds_far(available_at(n))), bp_near(COST_AT), g_current_player, 1);
    uint16_t quantity = at_most(prod_entry_quantity(*available_item(n)), MOST_AT_ONCE);
    for (uint16_t kind = 0; kind < COST_KINDS; kind++) (&NEAR_AT(uint32_ua, spent))[kind] += quantity * (&BP_LOCAL(uint32_ua, COST_AT))[kind];
  }
  FRAME_LEAVE();
  return n >= 0;
}

/* The best planetary scanner that the selected planet can add to its queue (the last one in the list), or -1. */
static int16_t find_best_scanner(void)
{
  int16_t n = (int16_t)(g_available_item_count - 1);
  for (; n >= 0; n--) {
    uint32_t entry = *available_item(n);
    if (prod_entry_class(entry) == PROD_CLASS_PLANET && prod_entry_item(entry) >= PROD_SCANNER_FIRST && prod_entry_item(entry) <= PROD_SCANNER_LAST) break;
  }
  return n;
}
/* Is there still enough of everything that the item costs? */
static bool can_afford(const int32_ua *cost, const int32_ua *available, const int32_ua *spent)
{
  for (uint16_t kind = 0; kind < COST_KINDS; kind++)
    if (cost[kind] > 0 && add32(spent[kind], cost[kind]) > available[kind]) return false;
  return true;
}

/* queue_planetary_scanner: queue the best planetary scanner that is offered when the planet can pay for it now.
 * Tag: 18:0x573e FUN_1088_573e, FAR CDECL (planet: far pointer, the selected one with its queue open; available, spent: near pointers to the minerals and
 * resources it has and to the costs so far); AX = 1 when it was queued (the price is added to `spent`), else 0. Not while a scanner is queued. */
DECOMP(18, 0x573e, queue_planetary_scanner, FAR_CDECL)
uint16_t queue_planetary_scanner(uint32_t planet, uint16_t available, uint16_t spent)
{
  enum { FRAME = 28, COST_AT = -26 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t queued = 0;
  int16_t n = queue_has(g_production_list, PROD_CLASS_PLANET, PROD_SCANNER_FIRST, PROD_SCANNER_LAST) ? -1 : find_best_scanner();
  if (n >= 0) {
    CALL(production_item_cost, ARG32(planet), ARG32(ds_far(available_at(n))), bp_near(COST_AT), g_current_player, 1);
    const int32_ua *cost = &BP_LOCAL(int32_ua, COST_AT);
    int32_ua *spent_so_far = &NEAR_AT(int32_ua, spent);
    if (can_afford(cost, &NEAR_AT(int32_ua, available), spent_so_far)) {
      CALL(queue_production, prod_entry_item(*available_item(n)), 1, PROD_CLASS_PLANET, QUEUE_END);
      for (uint16_t kind = 0; kind < COST_KINDS; kind++) spent_so_far[kind] = add32(spent_so_far[kind], cost[kind]);
      queued = 1;
    }
  }
  FRAME_LEAVE();
  return queued;
}

/* queue_defenses_for_crowded_planet: queue up to 4 defenses on a planet that has fewer than one for each 8000 colonists.
 * Tag: 18:0x58b0 FUN_1088_58b0, FAR CDECL (planet: far pointer, the selected one with its queue open); AX = 1 when they were queued, else 0.
 * Not below 160000 colonists, and not while defenses are queued. */
DECOMP(18, 0x58b0, queue_defenses_for_crowded_planet, FAR_CDECL)
uint16_t queue_defenses_for_crowded_planet(uint32_t planet)
{
  enum { MIN_COLONISTS = 1600, COLONISTS_PER_DEFENSE = 80 };
  FRAME_ENTER_REGS(6, 2);
  const struct Planet *p = FAR_AT(struct Planet, planet);
  int32_t colonists = colonists_of(p), defenses = (int32_t)(p->installations_2 & PLANET_DEFENSES_MASK);
  int16_t n = -1;
  if (colonists >= MIN_COLONISTS && defenses < colonists / COLONISTS_PER_DEFENSE &&
      !queue_has(g_production_list, PROD_CLASS_PLANET, PROD_DEFENSE, PROD_DEFENSE))
    n = find_available(PROD_DEFENSE);
  if (n >= 0) CALL(queue_production, PROD_DEFENSE, at_most(prod_entry_quantity(*available_item(n)), MOST_AT_ONCE), PROD_CLASS_PLANET, QUEUE_END);
  FRAME_LEAVE();
  return n >= 0;
}

/* Is a planet big enough to plan its production? A small one still counts when a worth is noted for it, but not for players of kind 0. */
static bool planet_is_planned(const struct Planet *planet)
{
  enum { MIN_COLONISTS_KIND_0 = 40, MIN_COLONISTS = 60 };
  if (ai_kind(g_current_player) == PLAYER_AI_KIND_0) return colonists_of(planet) >= MIN_COLONISTS_KIND_0;
  return colonists_of(planet) >= MIN_COLONISTS || planet_info(planet->id)->own_worth != 0;
}
/* Does the queue leave some of each mineral? The resources do not matter. */
static bool minerals_reach(const int32_ua *available, const int32_ua *spent)
{
  for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++)
    if (spent[mineral] > available[mineral]) return false;
  return true;
}
/* Add one thing to the open queue of a planet: a better starbase, packets, a scanner or defenses; what fits none of these may get terraforming. */
static bool queue_one_item(uint32_t at, uint16_t base, uint16_t available, uint16_t spent)
{
  uint16_t kind = ai_kind(g_current_player);
  bool queued = false;
  if (kind == PLAYER_AI_KIND_0 || planet_info(FAR_AT(struct Planet, at)->id)->own_worth == 0) {
    queued = CALL16(queue_starbase_upgrade, ARG32(at), base) != 0 || CALL16(queue_mineral_packet, ARG32(at), available) != 0 ||
             CALL16(queue_planetary_scanner, ARG32(at), available, spent) != 0 ||
             CALL16(queue_defenses_for_crowded_planet, ARG32(at), available, spent) != 0; /* it does not read the last two */
  } else if (kind == PLAYER_AI_KIND_4) {
    queued = CALL16(queue_starbase_upgrade, ARG32(at), base) != 0;
  }
  return queued || (kind != PLAYER_AI_KIND_0 && CALL16(queue_terraforming, ARG32(at), available, spent) != 0);
}

/* plan_planet_production: a computer player's production for this turn, after the ships: starbases, scanners, defenses, terraforming and mines.
 * Tag: 18:0x59ba FUN_1088_59ba, FAR CDECL (not used, choices: near buffer for the list of possible items, base: first slot of the newest family of stations,
 * available, spent: near buffers for four dwords each); no result.
 * It also sets the warps of all fleets. Each planet of the player gets at most one thing more, and (but for kind 5) only when its queue leaves enough minerals.
 * Planets under bombers get defenses from a turn on that depends on the size of the universe, but not in the tutorial. */
DECOMP(18, 0x59ba, plan_planet_production, FAR_CDECL)
void plan_planet_production(uint16_t unused, uint16_t choices, uint16_t base, uint16_t available, uint16_t spent)
{
  enum { GAME_TUTORIAL = 8 /* g_game_flags */, TURNS_PER_SIZE = 10 };
  FRAME_ENTER_REGS(14, 2);
  (void)unused;
  CALL(set_all_warps_for_minefields);
  CALL(queue_first_starbases, choices, base);
  uint32_t at;
  for (int16_t n = 0; (at = own_planet_at(n)) != 0; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (!planet_is_planned(planet)) continue;
    CALL(planet_budget, ARG32(at), available);
    CALL(queue_cost, ARG32(at), spent);
    if (ai_kind(g_current_player) != PLAYER_AI_KIND_5 && !minerals_reach(&NEAR_AT(int32_ua, available), &NEAR_AT(int32_ua, spent))) continue;
    CALL(select_object, OBJECT_PLANET, planet->id);
    CALL(production_open_queue, choices);
    bool queued = queue_one_item(at, base, available, spent);
    CALL(production_close_queue, queued);
  }
  if ((g_game_flags & GAME_TUTORIAL) == 0 && (uint16_t)((uint16_t)(g_universe_size_index + 2) * TURNS_PER_SIZE) <= g_current_turn)
    CALL(queue_defenses_under_bombers, choices);
  CALL(build_mines_first);
  FRAME_LEAVE();
}
