/* Decompiled code segment 17 (NE segment 17, selector 0x0088): the turn of a computer player, and the first two of its kinds.
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg17.c.
 *
 * ai_player_turn runs the turn of one computer player and picks the turn function of its kind. The kinds 0 and 1 are here: ai0_turn and
 * ai1_turn, each with its designs (ai0_create_designs, ai1_create_designs). A turn chooses the research, renews the designs, looks over the planets, gives the planets
 * something to build and the fleets something to do. The helpers all kinds share are in segment 18; the kinds 2, 3 and 7 are in segment 19, 4 in 21
 * and 5 in 20.
 *
 * A helper without a DECOMP line has no frame: it works in the frame of the turn function that calls it (SHARED FRAME below). */
#include <string.h>

#include "src/pane.h"

/* SHARED FRAME: locals that callees get the address of; ai0_turn and ai1_turn have them at the same place. */
enum {
  WAYPOINT_AT = -132, /* a struct Waypoint */
  SPENT_AT = -114,    /* four dwords: what the production queue of the planet costs */
  BUDGET_AT = -98,    /* four dwords: what the planet can spend */
  OUTDATED_AT = -82   /* 16 bytes: not 0 = ships of this design slot are out of date */
};
enum { NO_DESIGN = 0xffff, WHOLE_RECORD = 0xffff /* store a buffer in the record it came from */ };
enum { COMPUTERS_ALLIED = 16 /* g_game_flags: the computer players spare each other */, COMPUTERS_ALLIED_SHIFT = 4 };
/* Player.tech_levels */
enum { ENERGY, WEAPONS, PROPULSION, CONSTRUCTION, ELECTRONICS, BIOTECHNOLOGY };
/* What the design slots of the two kinds are for. */
enum { COLONY_SHIP = 1 };
enum {
  AI0_MINE_LAYER = 0, AI0_WARSHIP = 2, AI0_WARSHIP_LAST = 5, AI0_BATTLESHIP = 6, AI0_BATTLESHIP_LAST = 7, AI0_BOMBER = 9, AI0_BOMBER_LAST = 10,
  AI0_FREIGHTER = 11, AI0_FREIGHTER_LAST = 13, AI0_RAIDER = 14, AI0_RAIDER_LAST = 15
};
enum {
  AI1_SCOUT = 0, AI1_MINER = 2, AI1_MINER_LAST = 3, AI1_BATTLESHIP = 4, AI1_BATTLESHIP_LAST = 5, AI1_OLD_WARSHIP = 6, AI1_OLD_WARSHIP_LAST = 7, AI1_FREIGHTER = 8,
  AI1_FREIGHTER_LAST = 9, AI1_DESTROYER = 10, AI1_DESTROYER_LAST = 11, AI1_MINE_LAYER = 12, AI1_BOMBER = 13, AI1_BOMBER_LAST = 14, AI1_ROGUE = 15
};

/* The data between the first two functions of the code segment: lists of research goals and lists of parts for the designs (one slot kind for each
 * slot of the hull), and for each list of parts where it starts. The far pointers go to functions of segment 18. */
enum { AI1_GOALS = 517, AI1_GOAL_COUNT = 31, AI0_PARTS = 548, AI1_PARTS = 925, AI0_GOALS = 1085, AI0_GOAL_COUNT = 36 };
static const uint16_t ai0_part_lists[] = {0,   7,   14,  21,  28,  35,  42,  49,  56,  63,  70,  77,  84,  91,  98,  103, 108, 115, 122,
                                          129, 136, 143, 150, 157, 164, 171, 178, 182, 193, 204, 215, 226, 237, 248, 259, 270, 277, 288};
static const uint8_t ai1_part_lists[] = {0, 2, 6, 13, 20, 27, 34, 41, 48, 59, 70, 81, 92, 101, 106, 111, 119, 123, 129};
static uint32_t code_at(uint16_t offset) { return MK_FP(SEG_SEL(17), offset); }

/* ---- the tables of the game ---- */

static struct Player *me(void) { return player_row(g_current_player); }
static uint16_t my_level(void) { return (me()->status_flags & PLAYER_AI_LEVEL_MASK) / 4; }
static struct Fleet *selected_fleet(void) { return &NEAR_AT(struct Fleet, DS_CURRENT_FLEET); }
static struct Waypoint *selected_waypoint(uint16_t n) { return FLEET_WAYPOINT(selected_fleet()->waypoints, n); }
/* Entry n of the fleets, of the own planets and of all known planets; 0 = there are no more. */
static uint32_t fleet_at(int16_t n) { return n < (int16_t)g_fleet_count ? fleet_table_entry((uint16_t)n) : 0; }
static uint32_t own_planet_at(int16_t n) { return n < (int16_t)g_object_ptr_count ? own_planet_entry((uint16_t)n) : 0; }
static uint32_t known_planet_at(uint16_t n)
{
  return n < g_planet_count ? MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + n * sizeof(struct Planet))) : 0;
}
static bool has_starbase(const struct Planet *planet) { return (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0; }
static int32_t colonists_of(const struct Planet *planet) { return (int32_t)planet->surface_cargo[CARGO_COLONISTS]; }
static bool design_is_free(uint16_t slot) { return (own_ship_design(slot)->flags & DESIGN_FLAG_FREE) != 0; }
static bool computers_allied(void) { return (g_game_flags & COMPUTERS_ALLIED) != 0; }

/* ---- callbacks: which planet or fleet ---- */

/* What a fleet can fight with: a warship counts one and a battleship two. */
static int16_t warship_strength(const struct Fleet *fleet)
{
  uint16_t sum = 0;
  for (uint16_t slot = AI0_WARSHIP; slot <= AI0_BATTLESHIP_LAST; slot++)
    sum = (uint16_t)(sum + fleet->ship_count[slot] * (slot < AI0_BATTLESHIP ? 1 : 2));
  return (int16_t)sum;
}

/* fleet_meets_ship_threshold: does a fleet have enough warships to go with bombers?
 * Tag: 17:0x20f4 FUN_1080_20f4, FAR CDECL (fleet: far pointer, mode: below 2 the answer is always yes); AX = 1 or 0.
 * The twin of 19:0x03a0 for the design slots of kind 0; ai1_turn uses it too, though its slots mean something else. */
DECOMP(17, 0x20f4, fleet_meets_ship_threshold, FAR_CDECL)
uint16_t fleet_meets_ship_threshold(uint32_t fleet, int16_t mode)
{
  int16_t strength = warship_strength(FAR_AT(struct Fleet, fleet));
  return mode < 2 || g_ai_threshold_0 <= strength;
}

/* cb_owner_not_current_player: filter for nearest_fleet_that: a fleet of somebody else.
 * Tag: 17:0x2154 FUN_1080_2154, FAR CDECL (from: not used, thing: far pointer to a fleet or planet); AX = 1 or 0. */
DECOMP(17, 0x2154, cb_owner_not_current_player, FAR_CDECL)
uint16_t cb_owner_not_current_player(uint32_t from, uint32_t thing)
{
  (void)from;
  return FAR_AT(struct Planet, thing)->owner != g_current_player;
}

/* The more a planet is worth the nearer it is: this is added for the square of its distance. */
static uint8_t distance_bonus(int32_t squared)
{
  static const struct { int32_t below; uint8_t bonus; } steps[] = {{50 * 50, 7}, {100 * 100, 5}, {150 * 150, 4}, {200 * 200, 3}, {300 * 300, 2}, {500 * 500, 1}};
  for (uint16_t i = 0; i < sizeof steps / sizeof steps[0]; i++)
    if (squared < steps[i].below) return steps[i].bonus;
  return 0;
}
/* The score of a planet to attack: what it is worth and how near it is. One that a fleet is bound for already counts only one time in four. */
static uint16_t score_attack(uint32_t from, uint32_t planet)
{
  uint16_t id = FAR_AT(struct Planet, planet)->id;
  uint8_t score = planet_info(id)->attack_worth;
  if (score == 0) return 0;
  uint32_t there = planet_position(id), here = planet_position(FAR_AT(struct Planet, from)->id);
  score = (uint8_t)(score + distance_bonus((int32_t)CALL(distance_squared, ARG32(here), ARG32(there))));
  if ((score & WORTH_TAKEN) != 0 && CALL16(random_below, 4) != 0) return 0;
  return score;
}

/* cb_score_planet_by_distance: score function for best_planet_by: a planet to attack.
 * Tag: 17:0x216c FUN_1080_216c, FAR CDECL (from, planet: far pointers to planets); AX = the score, 0 = not this one. */
DECOMP(17, 0x216c, cb_score_planet_by_distance, FAR_CDECL)
uint16_t cb_score_planet_by_distance(uint32_t from, uint32_t planet)
{
  FRAME_ENTER_REGS(6, 2);
  uint16_t score = planet == from ? 0 : score_attack(from, planet);
  FRAME_LEAVE();
  return score;
}

/* cb_score_human_planet_by_distance: the same, but only planets of players that are no computer players.
 * Tag: 17:0x2252 FUN_1080_2252, FAR CDECL (from, planet: far pointers to planets); AX = the score, 0 = not this one. */
DECOMP(17, 0x2252, cb_score_human_planet_by_distance, FAR_CDECL)
uint16_t cb_score_human_planet_by_distance(uint32_t from, uint32_t planet)
{
  FRAME_ENTER_REGS(6, 2);
  uint16_t score = 0;
  if (planet != from && (player_row(FAR_AT(struct Planet, planet)->owner)->status_flags & PLAYER_STATUS_COMPUTER) == 0) score = score_attack(from, planet);
  FRAME_LEAVE();
  return score;
}

/* cb_score_mining_planet: score function for best_planet_by: an unowned planet to mine from orbit.
 * Tag: 17:0x3c30 FUN_1080_3c30, FAR CDECL (from, planet: far pointers to planets); AX = the score, 0 = not this one.
 * A planet that miners are at or bound for counts only one time in four. */
DECOMP(17, 0x3c30, cb_score_mining_planet, FAR_CDECL)
uint16_t cb_score_mining_planet(uint32_t from, uint32_t planet)
{
  FRAME_ENTER_REGS(2, 2);
  uint8_t score = planet == from ? 0 : planet_info(FAR_AT(struct Planet, planet)->id)->unowned_worth;
  if (score != 0 && CALLS(random_below, 100) >= 25 && (score & WORTH_TAKEN) != 0) score = 0;
  FRAME_LEAVE();
  return score;
}

/* cb_score_invasion_planet: filter for nearest_planet_that: a planet without a starbase where the race can live, to drop colonists on.
 * Tag: 17:0x3c82 FUN_1080_3c82, FAR CDECL (from, planet: far pointers to planets); AX = how good it is, 0 = not this one.
 * An alternate reality race lives in its starbases. (The original also has the random test for a planet that is taken, but it asks before for an
 * attack_worth of exactly 1, so it never gets there.) */
DECOMP(17, 0x3c82, cb_score_invasion_planet, FAR_CDECL)
uint16_t cb_score_invasion_planet(uint32_t from, uint32_t planet)
{
  FRAME_ENTER_REGS(2, 1);
  uint8_t score = 0;
  const struct PlanetInfo *info = planet_info(FAR_AT(struct Planet, planet)->id);
  if (planet != from && info->attack_worth == 1 && info->foreign_worth != 0 && !is_alternate_reality(FAR_AT(struct Planet, planet)->owner))
    score = info->foreign_worth;
  FRAME_LEAVE();
  return score;
}

/* ai_player_turn: the turn of one computer player.
 * Tag: 17:0x0000 FUN_1080_0000, FAR CDECL (player, type: the word with the record and status flags to give him first, 0xffff = as he is); no result.
 * It loads the player's game file, gets the tables all kinds work with (a note for each planet, the list of the own planets, and the freight hubs, which come from the
 * history file if there is one), runs the turn function for his kind and saves the orders and the history. */
DECOMP(17, 0x0000, ai_player_turn, FAR_CDECL)
void ai_player_turn(uint16_t player, uint16_t type)
{
  enum { FRAME = 262, PLAYER_BEFORE_AT = -2, NUMBER_AT = -6, SCRATCH_AT = -262 };
  enum { DS_GAME_FILE_NAME = 22372, TURN_HEAP = 6, HUB_TABLE_BYTES = 8192, HUB_HEADER_WORD = 2, AS_HE_IS = 0xffff, PLAYER_IS_OUT = 1, KIND_SHIFT = 5 };
  FRAME_ENTER_REGS(FRAME, 2);
  BP_LOCAL(uint16_ua, PLAYER_BEFORE_AT) = g_current_player; /* right behind the four bytes for the number, so in the frame */
  g_busy_flag_maybe = 1;
  print_int(bp_far(NUMBER_AT), g_fmt_player_number, (uint16_t)(player + 1));
  CALL(close_game);
  if (CALL16(load_game, DS_GAME_FILE_NAME, bp_near(NUMBER_AT)) != 0) {
    if ((me()->turn_flags & PLAYER_IS_OUT) == 0) {
      uint16_t info_bytes = (uint16_t)(g_planet_count_in_game * sizeof(struct PlanetInfo));
      uint32_t table = CALL(heap_alloc, info_bytes, TURN_HEAP);
      g_planet_info_array = FP_OFF(table);
      g_planet_info_array_segment = FP_SEG(table);
      g_object_ptr_list = CALL(heap_alloc, (uint16_t)(g_planet_count_in_game * sizeof(uint32_t)), TURN_HEAP);
      if ((g_planet_flag_table | g_planet_flag_table_segment_maybe) == 0) {
        table = CALL(heap_alloc, HUB_TABLE_BYTES, TURN_HEAP);
        g_planet_flag_table = FP_OFF(table);
        g_planet_flag_table_segment_maybe = FP_SEG(table);
        if (table != 0) freight_hubs()->used_bytes = HUB_HEADER_WORD;
      }
      if ((g_planet_info_array | g_planet_info_array_segment) != 0 && (g_planet_flag_table | g_planet_flag_table_segment_maybe) != 0 && g_object_ptr_list != 0) {
        memset(planet_info(0), 0, info_bytes);
        CALL(refresh_design_ratings);
        CALL(note_bombers_above);
        CALL(square_minefield_counts);
        CALL(list_own_planets_shuffled);
        if (type != AS_HE_IS) {
          player_row(player)->record_flags = (uint8_t)type;
          player_row(player)->status_flags = (uint8_t)(type >> 8);
        }
        uint16_t scratch = bp_near(SCRATCH_AT); /* 256 bytes for the production queue */
        switch (player_row(player)->status_flags >> KIND_SHIFT) {
          case 0: CALL(ai0_turn, scratch); break;
          case 1: CALL(ai1_turn, scratch); break;
          case 2: CALL(ai2_turn, scratch); break;
          case 3: CALL(ai3_turn, scratch); break;
          case 4: CALL(ai4_turn, scratch); break;
          case 5: CALL(ai5_turn, scratch); break;
          case 7: CALL(ai7_turn, scratch); break;
          default: break;
        }
      }
    }
    CALL(save_orders, DS_GAME_FILE_NAME, player);
    CALL(write_history_file, player);
    if (g_object_ptr_list != 0) {
      CALL(heap_free, ARG32(g_object_ptr_list), TURN_HEAP);
      g_object_ptr_list = 0;
    }
    if ((g_planet_flag_table | g_planet_flag_table_segment_maybe) != 0) {
      CALL(heap_free, g_planet_info_array, g_planet_info_array_segment, TURN_HEAP);
      CALL(heap_free, g_planet_flag_table, g_planet_flag_table_segment_maybe, TURN_HEAP);
      g_planet_info_array = g_planet_info_array_segment = 0;
      g_planet_flag_table = g_planet_flag_table_segment_maybe = 0;
    }
  }
  g_current_player = BP_LOCAL(uint16_ua, PLAYER_BEFORE_AT);
  g_busy_flag_maybe = 0;
  FRAME_LEAVE();
}

/* ---- designs ---- */

/* Does the player have these technology levels? */
enum { ANY = INT8_MIN };
static bool has_tech(int8_t energy, int8_t weapons, int8_t propulsion, int8_t construction, int8_t electronics, int8_t biotechnology)
{
  const int8_t *have = me()->tech_levels;
  return have[ENERGY] >= energy && have[WEAPONS] >= weapons && have[PROPULSION] >= propulsion && have[CONSTRUCTION] >= construction &&
         have[ELECTRONICS] >= electronics && have[BIOTECHNOLOGY] >= biotechnology;
}
static bool ai0_design(uint16_t slot, uint16_t hull, uint16_t list) { return CALL16(create_design_in_slot, slot, hull, AI0_PARTS + ai0_part_lists[list], SEG_SEL(17)) != 0; }
static bool ai1_design(uint16_t slot, uint16_t hull, uint16_t list) { return CALL16(create_design_in_slot, slot, hull, AI1_PARTS + ai1_part_lists[list], SEG_SEL(17)) != 0; }
/* A design with one of `count` lists of parts, picked at random; the race may not have the parts of all of them. */
enum { TRIES = 5 };
static bool random_design(bool (*make)(uint16_t, uint16_t, uint16_t), uint16_t slot, uint16_t hull, uint16_t first_list, uint16_t count, int16_t tries)
{
  for (; tries > 0; tries--) {
    uint16_t list = (uint16_t)(first_list + CALL16(random_below, count));
    if (make(slot, hull, list)) return true;
  }
  return false;
}
/* Is the design in the slot before this one more than `turns` old? */
static bool design_before_older_than(uint16_t slot, uint16_t turns) { return (uint16_t)(g_current_turn - own_ship_design((uint16_t)(slot - 1))->turn_designed) > turns; }
/* Can a new design go into the slot of a group? Only when the one before it is there for some time. */
static bool slot_is_next(uint16_t slot, uint16_t first, uint16_t turns)
{
  return design_is_free(slot) && (slot == first || (!design_is_free((uint16_t)(slot - 1)) && design_before_older_than(slot, turns)));
}
/* Delete a design; the copy that is stored is in the frame of the caller. */
enum { OLD_DESIGN_AT = -142 };
static void delete_design(uint16_t slot)
{
  struct ShipDesign *copy = &BP_LOCAL(struct ShipDesign, OLD_DESIGN_AT);
  memcpy(copy, own_ship_design(slot), sizeof *copy);
  copy->flags |= DESIGN_FLAG_FREE;
  CALL(commit_design_to_slot_maybe, bp_near(OLD_DESIGN_AT), slot);
}

/* ai0_create_designs: the new ship designs of a computer player of kind 0.
 * Tag: 17:0x1730 FUN_1080_1730, FAR CDECL (); no result.
 * Kept as it is: when the nubian for slot 14 can be made it is made five times over. */
DECOMP(17, 0x1730, ai0_create_designs, FAR_CDECL)
void ai0_create_designs(void)
{
  enum { FRAME = 144, PRIVATEER_LIST = 14, MORPH_FREIGHTER_LIST = 8, MORPH_FREIGHTER_LISTS = 6, LISTS = 4, MORPH_LIST = 0, DESTROYER_LIST = 16, NEW_DESTROYER_LIST = 20,
         B52_LIST = 24, FRIGATE_LIST = 26, BATTLESHIP_LIST = 27, NEW_BATTLESHIP_LIST = 31, BOMBER_LIST = 36, NUBIAN_LIST = 37 };
  FRAME_ENTER_REGS(FRAME, 2);
  int8_t construction = 4;
  for (uint16_t slot = AI0_FREIGHTER; slot <= AI0_FREIGHTER_LAST; slot++, construction += 3) {
    if (!design_is_free(slot) || !has_tech(ANY, ANY, 2, construction, ANY, ANY) || (slot != AI0_FREIGHTER && !design_before_older_than(slot, 14))) continue;
    if (me()->tech_levels[CONSTRUCTION] < 10) (void)ai0_design(slot, HULL_PRIVATEER, slot == AI0_FREIGHTER ? PRIVATEER_LIST : PRIVATEER_LIST + 1);
    else (void)random_design(ai0_design, slot, HULL_META_MORPH, MORPH_FREIGHTER_LIST, MORPH_FREIGHTER_LISTS, TRIES);
  }
  if (design_is_free(AI0_RAIDER) && has_tech(2, 5, 6, 6, 6, ANY)) {
    for (int16_t i = 0; i < TRIES; i++)
      if (!ai0_design(AI0_RAIDER, HULL_NUBIAN, NUBIAN_LIST) && random_design(ai0_design, AI0_RAIDER, HULL_DESTROYER, DESTROYER_LIST, LISTS, 1)) break;
  }
  if (design_is_free(AI0_RAIDER_LAST) && has_tech(ANY, 14, 9, 8, 10, ANY) && !ai0_design(AI0_RAIDER_LAST, HULL_NUBIAN, NUBIAN_LIST))
    (void)random_design(ai0_design, AI0_RAIDER_LAST, HULL_DESTROYER, NEW_DESTROYER_LIST, LISTS, TRIES);
  for (uint16_t slot = AI0_WARSHIP; slot <= AI0_WARSHIP_LAST; slot++)
    if (has_tech(6, 10, 9, 10, ANY, ANY) && slot_is_next(slot, AI0_WARSHIP, 12))
      (void)random_design(ai0_design, slot, HULL_META_MORPH, (slot & 1) != 0 ? MORPH_LIST + LISTS : MORPH_LIST, LISTS, TRIES);
  for (uint16_t slot = AI0_BATTLESHIP; slot <= AI0_BATTLESHIP_LAST; slot++)
    if (has_tech(6, 15, 12, 12, 10, 4) && slot_is_next(slot, AI0_BATTLESHIP, 20))
      (void)random_design(ai0_design, slot, HULL_BATTLESHIP, slot == AI0_BATTLESHIP ? BATTLESHIP_LIST : NEW_BATTLESHIP_LIST, LISTS, TRIES);
  for (uint16_t slot = AI0_BOMBER; slot <= AI0_BOMBER_LAST; slot++)
    if (has_tech(ANY, 14, ANY, ANY, ANY, ANY) && slot_is_next(slot, AI0_BOMBER, 15) && !ai0_design(slot, HULL_BATTLESHIP, BOMBER_LIST))
      (void)ai0_design(slot, HULL_B52_BOMBER, slot == AI0_BOMBER ? B52_LIST : B52_LIST + 1);
  if (own_ship_design(AI0_MINE_LAYER)->hull != HULL_FRIGATE && my_level() > 1 && own_ship_design(AI0_MINE_LAYER)->total_remaining == 0 && has_tech(6, ANY, 6, 6, 5, 4)) {
    delete_design(AI0_MINE_LAYER);
    (void)ai0_design(AI0_MINE_LAYER, HULL_FRIGATE, FRIGATE_LIST);
  }
  FRAME_LEAVE();
}

/* Can the design in a slot be replaced: is it free, or are there no ships of it? */
static bool slot_is_unused(uint16_t slot) { return design_is_free(slot) || own_ship_design(slot)->total_remaining == 0; }

/* ai1_create_designs: the new ship designs of a computer player of kind 1.
 * Tag: 17:0x38b0 FUN_1080_38b0, FAR CDECL (the caller pushes a word that is not used); no result. */
DECOMP(17, 0x38b0, ai1_create_designs, FAR_CDECL)
void ai1_create_designs(void)
{
  enum { FRAME = 144, COLONY_LIST = 0, FRIGATE_LIST = 1, DESTROYER_LIST = 2, BATTLESHIP_LIST = 8, BATTLESHIP_LISTS = 4, ROGUE_LIST = 12, BOMBER_LIST = 13,
         MINE_LAYER_LIST = 14, GALLEON_LIST = 15, MINER_LIST = 17 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (design_is_free(AI1_FREIGHTER) && has_tech(ANY, ANY, 5, 8, ANY, ANY)) (void)ai1_design(AI1_FREIGHTER, HULL_ROGUE, ROGUE_LIST);
  if (design_is_free(AI1_FREIGHTER_LAST) && has_tech(ANY, ANY, 7, 11, ANY, ANY)) (void)ai1_design(AI1_FREIGHTER_LAST, HULL_GALLEON, GALLEON_LIST);
  if (design_is_free(AI1_DESTROYER) && has_tech(ANY, 5, 5, 4, 5, ANY)) (void)random_design(ai1_design, AI1_DESTROYER, HULL_DESTROYER, DESTROYER_LIST, 1, 4);
  if (slot_is_unused(COLONY_SHIP)) {
    if (!design_is_free(COLONY_SHIP) && own_ship_design(COLONY_SHIP)->hull != HULL_PRIVATEER) delete_design(COLONY_SHIP);
    (void)ai1_design(COLONY_SHIP, HULL_COLONY_SHIP, COLONY_LIST);
  }
  if (slot_is_unused(AI1_SCOUT)) {
    if (!design_is_free(AI1_SCOUT)) delete_design(AI1_SCOUT);
    (void)ai1_design(AI1_SCOUT, HULL_FRIGATE, FRIGATE_LIST);
  }
  if (slot_is_unused(AI1_MINER) && has_tech(ANY, ANY, ANY, 7, 4, ANY)) {
    if (!design_is_free(AI1_MINER)) delete_design(AI1_MINER);
    (void)ai1_design(AI1_MINER, HULL_MINER, MINER_LIST);
  }
  if (slot_is_unused(AI1_MINE_LAYER) && has_tech(ANY, ANY, ANY, 4, ANY, 4)) (void)ai1_design(AI1_MINE_LAYER, HULL_PRIVATEER, MINE_LAYER_LIST);
  if (design_is_free(AI1_BOMBER) && has_tech(ANY, 8, ANY, 6, 7, ANY)) (void)ai1_design(AI1_BOMBER, HULL_STEALTH_BOMBER, BOMBER_LIST);
  if (design_is_free(AI1_BOMBER_LAST) && has_tech(ANY, 11, 9, 15, 12, ANY)) (void)ai1_design(AI1_BOMBER_LAST, HULL_STEALTH_BOMBER, BOMBER_LIST);
  if (design_is_free(AI1_BATTLESHIP) && has_tech(ANY, 5, 7, 13, 6, ANY))
    (void)random_design(ai1_design, AI1_BATTLESHIP, HULL_BATTLESHIP, BATTLESHIP_LIST, BATTLESHIP_LISTS, TRIES);
  if (design_is_free(AI1_ROGUE) && has_tech(ANY, 5, 7, 13, 6, ANY))
    for (int16_t i = 0; i < TRIES && !ai1_design(AI1_ROGUE, HULL_ROGUE, ROGUE_LIST); i++) {}
  FRAME_LEAVE();
}

/* ---- orders for a fleet ---- */

static void select_fleet(const struct Fleet *fleet) { CALL(select_object, OBJECT_FLEET, fleet->id); }
static void store_selected_fleet(void) { CALL(fleet_record_io, WHOLE_RECORD, DS_CURRENT_FLEET); }
static uint16_t waypoint_task(const struct Fleet *fleet, uint16_t n) { return FLEET_WAYPOINT(fleet->waypoints, n)->flags & WAYPOINT_TASK_MASK; }
static bool is_under_way(const struct Fleet *fleet) { return (int16_t)fleet->waypoint_count > 1; }
/* Is the fleet under way to a target of this kind (WAYPOINT_TARGET_*)? */
static bool heads_for(const struct Fleet *fleet, uint16_t target_kind)
{
  return is_under_way(fleet) && (FLEET_WAYPOINT(fleet->waypoints, 1)->flags & WAYPOINT_TARGET_MASK) == target_kind;
}
/* The planet where the fleet is or, when it is under way, goes to. */
static uint16_t planet_ahead(const struct Fleet *fleet)
{
  if (!is_under_way(fleet)) return fleet->planet_id;
  return heads_for(fleet, WAYPOINT_TARGET_PLANET) ? FLEET_WAYPOINT(fleet->waypoints, 1)->target_id : PLANET_NONE;
}
/* Take the waypoints away. */
static void stop_fleet(const struct Fleet *fleet)
{
  select_fleet(fleet);
  selected_fleet()->waypoint_count = 1;
  FAR_AT(struct WaypointListHdr, selected_fleet()->waypoints)->count = 1;
  store_selected_fleet();
}
static void give_task_here(const struct Fleet *fleet, uint16_t task)
{
  enum { FOR_EVER = 5 /* years to lay mines */ };
  select_fleet(fleet);
  struct Waypoint *here = selected_waypoint(0);
  here->flags = (uint16_t)((here->flags & ~WAYPOINT_TASK_MASK) | task);
  if (task == WAYPOINT_TASK_LAY_MINES) here->cargo_orders[0] = here->cargo_orders[1] = FOR_EVER;
  store_selected_fleet();
}
/* Fill in where a new waypoint is and what to do there (order: warp and task). The top bits of the flags and all other fields stay as they are, and that is what
 * the stack held when the caller did not clear the waypoint. */
enum { ATTACK_WARP = 4 << WAYPOINT_WARP_SHIFT, WARP_6 = 6 << WAYPOINT_WARP_SHIFT, WAYPOINT_KEPT_BITS = 57344 };
static void aim_waypoint(struct Waypoint *waypoint, uint16_t target_kind, uint16_t target_id, uint32_t place, uint16_t order)
{
  waypoint->x = (uint16_t)place;
  waypoint->y = (uint16_t)(place >> 16);
  waypoint->target_id = target_id;
  waypoint->flags = (uint16_t)((waypoint->flags & WAYPOINT_KEPT_BITS) | WAYPOINT_FLAG_1000 | target_kind | order);
}
static void aim_at_planet(struct Waypoint *waypoint, uint16_t planet_id, uint16_t order)
{
  aim_waypoint(waypoint, WAYPOINT_TARGET_PLANET, planet_id, planet_position(planet_id), order);
}
static struct Waypoint *cleared_waypoint(void) { return memset(&BP_LOCAL(struct Waypoint, WAYPOINT_AT), 0, sizeof(struct Waypoint)); }
static uint16_t send_to_waypoint(uint32_t fleet, uint16_t after_last) { return CALL16(set_fleet_destination, ARG32(fleet), bp_near(WAYPOINT_AT), after_last); }
/* A cleared waypoint at a planet where all colonists are dropped. */
static struct Waypoint *invasion_waypoint(uint16_t planet_id, uint16_t warp)
{
  struct Waypoint *waypoint = cleared_waypoint();
  aim_at_planet(waypoint, planet_id, warp | WAYPOINT_TASK_TRANSPORT);
  waypoint->cargo_orders[CARGO_COLONISTS] = ORDER_UNLOAD_ALL << ORDER_TYPE_SHIFT;
  return waypoint;
}
static void load_colonists(const struct Fleet *fleet, uint16_t amount)
{
  CALL(move_cargo, OBJECT_PLANET, fleet->planet_id, OBJECT_FLEET, fleet->id, CARGO_COLONISTS, amount);
  CALL(fleet_record_io, fleet->id, DS_CURRENT_FLEET);
}
/* The best planet to attack, seen from a planet; when the computer players are allied, first one of the others. 0 = none. */
static uint32_t planet_to_attack(uint32_t from)
{
  uint32_t target = computers_allied() ? CALL(best_planet_by, ARG32(from), ARG32(FN_cb_score_human_planet_by_distance)) : 0;
  if (target == 0) target = CALL(best_planet_by, ARG32(from), ARG32(FN_cb_score_planet_by_distance));
  return target;
}
/* Has the roll of the dice for a fleet that is `times` as strong as it needs to be come out right? */
static bool strong_and_lucky(int16_t strength, int16_t times, int16_t chance) { return g_ai_threshold_0 * times < strength && CALLS(random_below, 10) < chance; }

/* How many of `carried` colonists to land on a planet of somebody else; 0 = it is no use. */
static int32_t colonists_to_land(const struct Planet *planet, int32_t carried)
{
  enum { DEFENSE_SHIFT = 12, COLONISTS_PER_UNIT = 400, MOST = 30000 };
  uint16_t estimate = planet->population_estimate_maybe;
  int32_t leak = idiv32(mul32(-1 - (estimate >> DEFENSE_SHIFT), 18), 4) + 100; /* percent */
  int32_t needed = idiv32((estimate & POPULATION_ESTIMATE_MASK) * COLONISTS_PER_UNIT, leak);
  bool worth_it = needed < idiv32(carried, 5) || (needed < 200 && carried > 350) || (needed < 10 && carried > 150);
  if (!worth_it) return 0;
  int32_t land = idiv32(carried, 2), safe = idiv32(mul32(needed, 5), 4);
  if (land < safe) land = safe;
  if (land > carried) land = carried;
  return land > MOST ? MOST : land;
}

/* ai0_fleet_orders: what a fleet with warships or bombers of a computer player of kind 0 does next.
 * Tag: 17:0x1b70 FUN_1080_1b70, FAR CDECL (fleet: far pointer); AX = 0xffff when it got a new target that could not be stored, else 0.
 * A fleet on its way to a planet goes on, unless that planet is its own by now. At an own starbase it waits until it is strong enough, then it loads
 * colonists and attacks. At a foreign planet a strong fleet lands them; a weak one goes home. */
DECOMP(17, 0x1b70, ai0_fleet_orders, FAR_CDECL)
uint16_t ai0_fleet_orders(uint32_t fleet_far)
{
  enum { FRAME = 34, NEXT_AT = -30, CHASE_LIMIT = 250 * 250, ENEMY_RANGE = 150, STRONG = 120, FAIR = 60 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_far);
  struct Waypoint *next = &BP_LOCAL(struct Waypoint, NEXT_AT);
  bool attack = false;
  uint16_t result = 0;
  if (is_under_way(fleet)) {
    memcpy(next, FLEET_WAYPOINT(fleet->waypoints, 1), sizeof *next);
    int32_t distance = (int32_t)CALL(distance_squared, ARG32(fleet->xy), next->x, next->y);
    uint16_t kind = next->flags & WAYPOINT_TARGET_MASK;
    if (kind == WAYPOINT_TARGET_FLEET && distance <= CHASE_LIMIT) goto done;
    if (kind == WAYPOINT_TARGET_PLANET) {
      uint32_t there = CALL(planet_by_id, next->target_id);
      if (there == 0) goto done;
      const struct Planet *target = FAR_AT(struct Planet, there);
      if (target->owner != OWNER_NONE && (target->owner != g_current_player || has_starbase(target))) goto done;
      if (target->turn != g_current_turn) goto done;
    }
  }
  int16_t strength = warship_strength(fleet), bombers = (int16_t)(fleet->ship_count[AI0_BOMBER] + fleet->ship_count[AI0_BOMBER_LAST]);
  fleet->flags |= FLEET_FLAG_ORDERED;
  select_fleet(fleet);
  if (fleet->planet_id == PLANET_NONE) {
    CALL(send_fleet_to_enemy_planet, ARG32(fleet_far), ENEMY_RANGE);
    goto done;
  }
  uint32_t planet_far = CALL(planet_by_id, fleet->planet_id);
  const struct Planet *planet = FAR_AT(struct Planet, planet_far);
  if (planet->owner == g_current_player && has_starbase(planet)) {
    if (g_ai_threshold_0 <= strength && g_ai_threshold_2 <= bombers) {
      int32_t there = colonists_of(cursor_planet());
      int32_t amount = there > 3000 ? idiv32(there, 10) : there > 2000 ? idiv32(there, 15) : there > 1000 ? idiv32(there, 20) : 0;
      if (amount > 0) load_colonists(fleet, (uint16_t)amount);
    } else {
      if (my_level() <= 1 || (g_ai_threshold_0 * 2 >= strength && strength < FAIR)) goto done;
      if (CALLS(random_below, 10) >= 5 && !strong_and_lucky(strength, 3, 7) && (strength <= STRONG || CALLS(random_below, 10) >= 7)) goto done;
    }
    attack = true;
  } else if (g_ai_threshold_1 <= strength && g_ai_threshold_3 <= bombers) {
    if (planet->owner == g_current_player) {
      if (colonists_of(planet) > 1000) load_colonists(fleet, (uint16_t)idiv16((int16_t)(uint16_t)planet->surface_cargo[CARGO_COLONISTS], 5));
    } else if (planet->owner != OWNER_NONE) {
      int32_t land = colonists_to_land(planet, (int32_t)fleet->cargo[CARGO_COLONISTS]);
      if (land != 0) {
        CALL(land_colonists, fleet->id, planet->id, (uint16_t)land);
        CALL(fleet_record_io, fleet->id, DS_CURRENT_FLEET);
      }
      goto done;
    }
    attack = true;
  } else {
    CALL(clear_fleet_task, ARG32(fleet_far), 0);
    attack = my_level() > 1 && (strong_and_lucky(strength, 2, 5) || strong_and_lucky(strength, 4, 7) || (strength > STRONG && CALLS(random_below, 10) < 7));
  }
  uint32_t target = attack ? planet_to_attack(planet_far) : CALL(nearest_planet_that, ARG32(planet_far), ARG32(FN_cb_own_planet_with_starbase));
  if (target != 0) {
    uint16_t id = FAR_AT(struct Planet, target)->id;
    planet_info(id)->attack_worth |= WORTH_TAKEN;
    aim_at_planet(next, id, ATTACK_WARP);
  } else {
    target = CALL(nearest_fleet_that, ARG32(fleet_far), ARG32(FN_cb_owner_not_current_player));
    if (target == 0) goto done;
    const struct Fleet *enemy = FAR_AT(struct Fleet, target);
    aim_waypoint(next, WAYPOINT_TARGET_FLEET, enemy->id, enemy->xy, ATTACK_WARP);
  }
  if (CALL16(set_fleet_destination, ARG32(fleet_far), bp_near(NEXT_AT), 0) == 0) result = 0xffff;
done:
  FRAME_LEAVE();
  return result;
}

/* ---- what both turns do ---- */

/* How many warships and bombers a fleet needs to attack (g_ai_threshold_0 and _2) and to go on when it has lost some (_1 and _3): more as the game goes on. */
static void set_attack_strength(int16_t warships)
{
  enum { MOST_WARSHIPS = 50, MOST_BOMBERS = 12, MOST_BOMBERS_LEFT = 3 };
  if (g_current_turn > 130) warships = (int16_t)((g_current_turn - 120) / 20 + warships);
  if (warships > MOST_WARSHIPS) warships = MOST_WARSHIPS;
  g_ai_threshold_0 = (uint8_t)warships;
  g_ai_threshold_1 = (uint8_t)(warships / 2);
  int16_t bombers = g_current_turn > 115 ? (int16_t)((g_current_turn - 100) / 22 + 6) : 6;
  if (bombers > MOST_BOMBERS) bombers = MOST_BOMBERS;
  g_ai_threshold_2 = (uint8_t)bombers;
  g_ai_threshold_3 = (uint8_t)(bombers / 2 - 1 > MOST_BOMBERS_LEFT ? MOST_BOMBERS_LEFT : bombers / 2 - 1);
}
/* After how many turns a design is out of date. */
static uint16_t design_life(void) { return g_current_turn < 120 ? 50 : g_current_turn < 200 ? 70 : 100; }
/* The mask of the design slots first to last. */
static uint16_t slots(uint16_t first, uint16_t last) { return (uint16_t)((2u << last) - (1u << first)); }
/* The number of ships of some designs; the word at newest_at becomes the newest of them (or NO_DESIGN), and OUTDATED_AT notes the old ones. */
static int16_t count_ships(uint16_t first, uint16_t last, uint16_t life, int16_t newest_at)
{
  return CALLS(design_range_summary_maybe, first, last, life, bp_near(newest_at), bp_near(OUTDATED_AT));
}

/* The production queue is in g_production_list while it is open: does it have a ship already? */
static bool ship_is_queued(void)
{
  uint32_t queue = g_production_list;
  for (uint16_t n = 0; n < FAR_AT(struct ProdQueueHdr, queue)->count; n++) {
    uint32_t entry = PROD_QUEUE_ENTRY(queue, n);
    if (prod_entry_class(entry) == PROD_CLASS_SHIP && prod_entry_item(entry) < STARBASE_DESIGN_BASE) return true;
  }
  return false;
}
static void queue_ships(uint16_t design, uint16_t quantity)
{
  enum { QUEUE_END = 1 };
  CALL(queue_production, design, quantity, PROD_CLASS_SHIP, QUEUE_END);
}
/* Work out what the planet can spend beyond its queue; false = the queue takes all of something. */
static bool budget_beyond_queue(uint32_t planet)
{
  CALL(planet_budget, ARG32(planet), bp_near(BUDGET_AT));
  CALL(queue_cost, ARG32(planet), bp_near(SPENT_AT));
  uint32_ua *budget = &BP_LOCAL(uint32_ua, BUDGET_AT), *spent = &BP_LOCAL(uint32_ua, SPENT_AT);
  for (uint16_t i = 0; i < 4; i++) {
    budget[i] -= spent[i];
    if ((int32_t)budget[i] < 0) return false;
  }
  return true;
}
/* Take the cost of a ship (or three fifths of it) from the budget; false = there is not enough. The cost comes into the frame at cost_at. */
static bool pay_for_ship(uint16_t design, int16_t cost_at, bool three_fifths)
{
  CALL(design_cost_words_maybe, g_current_player, (uint16_t)(DS_DEFAULT_SHIP_DESIGNS + design * sizeof(struct ShipDesign)), MEM_SEL_DGROUP, bp_near(cost_at));
  uint32_ua *budget = &BP_LOCAL(uint32_ua, BUDGET_AT);
  const uint16_ua *cost = &BP_LOCAL(uint16_ua, cost_at);
  for (uint16_t i = 0; i < 4; i++) {
    budget[i] -= three_fifths ? (uint16_t)(cost[i] * 3) / 5 : cost[i];
    if ((int32_t)budget[i] < 0) return false;
  }
  return true;
}
/* Up to five more ships of a design while there are fewer than `wanted`; false = the planet can pay no more. */
static bool keep_in_stock(uint32_t planet, uint16_t design, int16_t wanted, int16_t cost_at, uint16_t *queued)
{
  enum { MOST_AT_ONCE = 5 };
  if (design == NO_DESIGN || own_ship_design(design)->total_remaining >= (uint16_t)wanted) return true;
  if (!budget_beyond_queue(planet)) return false;
  for (int16_t i = 0; i < MOST_AT_ONCE; i++) {
    if (!pay_for_ship(design, cost_at, false)) return false;
    *queued = 1;
    queue_ships(design, 1);
  }
  return true;
}
/* Perhaps some mine layers: the more the first own fleet at the planet has already, the less likely. */
static bool queue_mine_layers(uint16_t planet_id, uint16_t design, uint16_t quantity, uint16_t odds_when_many)
{
  int16_t have = 0;
  uint32_t at;
  for (int16_t n = 0; have == 0 && (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->planet_id == planet_id && fleet_ships(fleet, design) > 0 && fleet->owner == g_current_player) have = fleet_ships(fleet, design);
  }
  if (have >= 10 && (have >= 17 || CALL16(random_below, odds_when_many) != 0)) return false;
  if (CALL16(random_below, (uint16_t)(have * 2 + 1)) != 0) return false;
  queue_ships(design, quantity);
  return true;
}
/* The first own fleet at a planet with enough warships to attack, or NULL. */
static const struct Fleet *attack_fleet_at(uint16_t planet_id)
{
  uint32_t at;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->planet_id == planet_id && fleet->owner == g_current_player && fleet_meets_ship_threshold(at, 2) != 0) return fleet;
  }
  return NULL;
}
/* Select a planet and open its production queue; false = the queue has a ship already and is closed again. */
static bool open_ship_queue(const struct Planet *planet, uint16_t scratch)
{
  CALL(select_object, OBJECT_PLANET, planet->id);
  CALL(production_open_queue, scratch);
  if (!ship_is_queued()) return true;
  CALL(production_close_queue, 0);
  return false;
}
/* The first own planet with a starbase, where freighters start from. Without one it is 0 or, with `or_last`, the last own planet. */
static uint32_t home_planet(bool or_last)
{
  uint32_t at, last = 0;
  for (int16_t n = 0; n < (int16_t)g_object_ptr_count; n++) {
    at = own_planet_entry((uint16_t)n);
    if (at == 0 || has_starbase(FAR_AT(struct Planet, at))) return at;
    last = at;
  }
  return or_last ? last : 0;
}
/* Send a freighter off from the hub it belongs to, or from the home planet. */
static void send_freighter(uint32_t fleet, uint32_t home)
{
  const struct FreightHubList *list = freight_hubs();
  for (int16_t n = 0; n < list->count; n++) {
    const struct FreightHub *hub = &list->hubs[n];
    int16_t k = 0;
    while (k < hub->fleet_count && hub->fleet_ids[k] != FAR_AT(struct Fleet, fleet)->id) k++;
    if (k >= hub->fleet_count) continue;
    uint32_t planet = CALL(planet_by_id, hub->planet_id);
    if (planet != 0) home = planet;
    break;
  }
  CALL(order_freighter, ARG32(fleet), ARG32(home));
}
static void add_to_chain(uint32_t *chain, uint32_t fleet)
{
  FAR_AT(struct Fleet, fleet)->next = *chain;
  *chain = fleet;
}

/* ---- the turn of kind 0 ---- */

/* The newest design of each group (or NO_DESIGN), what there is of them and what is wanted. */
struct Ai0Plan {
  uint16_t scratch, raider, freighter, bomber, warship, battleship;
  int16_t freighters, colonizers;
  bool wants_colony_ship;
};
enum { AI0_RAIDER_AT = -24, AI0_FREIGHTER_AT = -26, AI0_BOMBER_AT = -28, AI0_WARSHIP_AT = -30, AI0_BATTLESHIP_AT = -32, AI0_COLONIZERS_AT = -34, AI0_COST_AT = -64 };

static void ai0_count_ships(struct Ai0Plan *plan)
{
  uint16_t life = design_life();
  memset(&BP_LOCAL(uint8_t, OUTDATED_AT), 0, FLEET_DESIGN_SLOTS);
  (void)count_ships(AI0_RAIDER, AI0_RAIDER_LAST, life, AI0_RAIDER_AT);
  for (uint16_t slot = AI0_RAIDER; slot <= AI0_RAIDER_LAST; slot++) /* a nubian is never out of date */
    if (!design_is_free(slot) && own_ship_design(slot)->hull == HULL_NUBIAN) BP_LOCAL(uint8_t, OUTDATED_AT + slot) = 0;
  plan->freighters = count_ships(AI0_FREIGHTER, AI0_FREIGHTER_LAST, life, AI0_FREIGHTER_AT);
  (void)count_ships(AI0_BOMBER, AI0_BOMBER_LAST, life, AI0_BOMBER_AT);
  (void)count_ships(AI0_WARSHIP, AI0_WARSHIP_LAST, life, AI0_WARSHIP_AT);
  (void)count_ships(AI0_BATTLESHIP, AI0_BATTLESHIP_LAST, (uint16_t)(life * 3) / 2, AI0_BATTLESHIP_AT);
  plan->raider = BP_LOCAL(uint16_ua, AI0_RAIDER_AT);
  plan->freighter = BP_LOCAL(uint16_ua, AI0_FREIGHTER_AT);
  plan->bomber = BP_LOCAL(uint16_ua, AI0_BOMBER_AT);
  plan->warship = BP_LOCAL(uint16_ua, AI0_WARSHIP_AT);
  plan->battleship = BP_LOCAL(uint16_ua, AI0_BATTLESHIP_AT);
}

/* Split the outdated ships off the fleets, and then the mine layers, the colony ships and the freighters. */
static void ai0_split_fleets(void)
{
  enum { CHOSEN_AT = -16, CHOSEN = 2 };
  static const uint8_t groups[][2] = {{AI0_MINE_LAYER, AI0_MINE_LAYER}, {COLONY_SHIP, COLONY_SHIP}, {AI0_FREIGHTER, AI0_FREIGHTER_LAST}};
  CALL(split_fleets_by_design_maybe, bp_near(OUTDATED_AT));
  for (uint16_t i = 0; i < sizeof groups / sizeof groups[0]; i++) {
    uint8_t *chosen = &BP_LOCAL(uint8_t, CHOSEN_AT);
    memset(chosen, 0, FLEET_DESIGN_SLOTS);
    memset(chosen + groups[i][0], CHOSEN, (size_t)(groups[i][1] - groups[i][0] + 1));
    CALL(split_fleets_by_design_maybe, bp_near(CHOSEN_AT));
  }
}

/* Note what the known planets of the others are worth: more people and a starbase make them a better target. */
static void ai0_rate_planets(void)
{
  enum { PEOPLE_PER_POINT = 250, MOST_POINTS = 6 };
  uint32_t at;
  for (uint16_t n = 0; (at = known_planet_at(n)) != 0; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (planet->owner == g_current_player || planet->owner == OWNER_NONE) continue;
    uint16_t worth = (planet->population_estimate_maybe & POPULATION_ESTIMATE_MASK) / PEOPLE_PER_POINT + 1;
    if (worth > MOST_POINTS) worth = MOST_POINTS;
    planet_info(planet->id)->attack_worth = (uint8_t)(worth + has_starbase(planet));
    planet_info(planet->id)->fleet_bound = 1;
  }
}

/* Colony ships for a planet; a big one builds more at a time when the player's level is higher. */
static bool ai0_queue_colony_ships(uint32_t planet, const struct Ai0Plan *plan)
{
  if (!plan->wants_colony_ship && (plan->colonizers > 25 || CALL16(random_below, (uint16_t)(freight_hubs()->count * 8)) != 0)) return false;
  if (g_current_turn < 5) return false;
  if (g_current_turn <= 20) queue_ships(COLONY_SHIP, 1);
  queue_ships(COLONY_SHIP, 1);
  int32_t colonists = colonists_of(FAR_AT(struct Planet, planet));
  int32_t growth = mul32(CALLS(race_growth_rate, g_current_player), colonists);
  int16_t resources = CALLS(planet_resources_per_year, ARG32(planet), g_current_player);
  if (growth > 2300 && resources > 35 && my_level() > 0) {
    queue_ships(COLONY_SHIP, 1);
    if (growth > 3600 && resources > 50 && my_level() > 1) queue_ships(COLONY_SHIP, 1);
  }
  return true;
}

/* What a planet with a starbase builds. The first thing it cannot pay for, or bombers for a fleet that waits for them, end the list. */
static void ai0_build_ships(uint32_t planet_far, const struct Ai0Plan *plan)
{
  enum { MUCH = 5000 };
  const struct Planet *planet = FAR_AT(struct Planet, planet_far);
  if (!open_ship_queue(planet, plan->scratch)) return;
  uint16_t queued = 0;
  int16_t wanted = (int16_t)me()->planet_count / 8, hubs = (int16_t)(freight_hubs()->count * 4);
  if (wanted < hubs) wanted = hubs;
  if (plan->freighter != NO_DESIGN &&
      ((int16_t)(uint16_t)(wanted * 8) / 10 > plan->freighters || (plan->freighters < wanted && CALL16(random_below, 3) == 0))) {
    queue_ships(plan->freighter, 1);
    queued = 1;
  }
  if (ai0_queue_colony_ships(planet_far, plan)) queued = 1;
  if (own_ship_design(AI0_MINE_LAYER)->hull == HULL_FRIGATE && CALL16(random_below, 4) == 0 && queue_mine_layers(planet->id, AI0_MINE_LAYER, 4, 10)) queued = 1;

  /* Kept as it is: a planet is rich when it has much of the first two minerals but not of the third. */
  const uint32_t *minerals = planet->surface_cargo;
  bool rich = (int32_t)minerals[CARGO_IRONIUM] >= MUCH && (int32_t)minerals[CARGO_BORANIUM] >= MUCH && (int32_t)minerals[CARGO_GERMANIUM] < MUCH;
  if (plan->bomber != NO_DESIGN) {
    const struct Fleet *fleet = attack_fleet_at(planet->id);
    if (fleet != NULL && (int16_t)(fleet->ship_count[AI0_BOMBER] + fleet->ship_count[AI0_BOMBER_LAST]) < g_ai_threshold_2) {
      queue_ships(plan->bomber, rich ? 6 : 4);
      queued = 1;
      goto close;
    }
  }
  if (plan->warship != NO_DESIGN && (own_ship_design(plan->warship)->total_remaining < (uint16_t)((int16_t)g_planet_count_in_game / 7 + 6) || CALL16(random_below, 2) != 0)) {
    uint16_t design = plan->battleship != NO_DESIGN && CALL16(random_below, 2) == 0 ? plan->battleship : plan->warship;
    if (!budget_beyond_queue(planet_far)) goto close;
    if (pay_for_ship(design, AI0_COST_AT, true)) {
      queue_ships(design, rich ? 5 : 1);
      queued = 1;
    }
  }
  (void)keep_in_stock(planet_far, plan->raider, (int16_t)((int16_t)g_planet_count_in_game / 12 + 8), AI0_COST_AT, &queued);
close:
  CALL(production_close_queue, queued);
}

/* Is there something for the mine layers of a fleet to do, or do they go to another planet first? True = the fleet has its order. */
static bool ai0_order_mine_layer(uint32_t at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (fleet_ships(fleet, AI0_MINE_LAYER) >= 7 && CALL16(random_below, 5) == 0) {
    uint16_t planet = CALL16(random_planet_within, ARG32(fleet->xy), 105, 1);
    if (planet != PLANET_NONE && fleet->planet_id != planet) {
      CALL(clear_fleet_task, ARG32(at), 1);
      aim_at_planet(&BP_LOCAL(struct Waypoint, WAYPOINT_AT), planet, ATTACK_WARP);
      (void)send_to_waypoint(at, 0);
      return false;
    }
  }
  if (waypoint_task(fleet, 0) != WAYPOINT_TASK_NONE) return false;
  give_task_here(fleet, WAYPOINT_TASK_LAY_MINES);
  return true;
}
/* A warfleet stops laying mines; note the planet it is at or goes to as taken. */
static void ai0_look_at_warfleet(uint32_t at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (waypoint_task(fleet, 0) == WAYPOINT_TASK_LAY_MINES) CALL(clear_fleet_task, ARG32(at), 1);
  uint16_t slot = AI0_WARSHIP;
  while (slot <= AI0_BATTLESHIP_LAST && fleet_ships(fleet, slot) <= 0) slot++;
  if (slot > AI0_BATTLESHIP_LAST) return;
  uint16_t planet = heads_for(fleet, WAYPOINT_TARGET_PLANET) ? planet_ahead(fleet) : fleet->planet_id;
  if (planet != PLANET_NONE && planet_info(planet)->attack_worth != 0) planet_info(planet)->attack_worth |= WORTH_TAKEN;
}
/* Stop an empty freighter that is at or bound for a planet that is not the player's own. */
static void ai0_look_at_freighter(uint32_t at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  uint16_t id = is_under_way(fleet) && waypoint_task(fleet, 0) != WAYPOINT_TASK_NONE ? fleet->planet_id : planet_ahead(fleet);
  if (id == PLANET_NONE) return;
  uint32_t planet = CALL(planet_by_id, id);
  if ((planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player) || fleet->cargo[CARGO_COLONISTS] != 0) return;
  stop_fleet(fleet);
  CALL(clear_fleet_task, ARG32(at), 0);
}
/* Drop the colonists of a fleet on the planet of somebody else where it is, and go home then. False = it is not at such a planet. */
static bool ai0_drop_colonists(uint32_t at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (my_level() <= 1 || fleet->planet_id == PLANET_NONE) return false;
  uint32_t planet_far = CALL(planet_by_id, fleet->planet_id);
  if (planet_far == 0) return false;
  const struct Planet *planet = FAR_AT(struct Planet, planet_far);
  if (planet->owner == OWNER_NONE || planet->owner == g_current_player || (int32_t)fleet->cargo[CARGO_COLONISTS] <= 0 || is_alternate_reality(planet->owner)) return false;
  const struct Waypoint *waypoint = invasion_waypoint(planet->id, 0);
  select_fleet(fleet);
  *selected_waypoint(0) = *waypoint;
  store_selected_fleet();
  uint32_t base = CALL(nearest_planet_that, ARG32(planet_far), ARG32(FN_cb_own_planet_with_starbase));
  if (base != 0) {
    aim_at_planet(cleared_waypoint(), FAR_AT(struct Planet, base)->id, ATTACK_WARP);
    (void)send_to_waypoint(at, 0);
  }
  return true;
}
/* A fleet with colony ships that waits: colonists and a planet for them, or a wormhole to look behind; else it is scrapped at the planet where it is. */
static void ai0_order_colonizer(uint32_t at)
{
  enum { WORMHOLE_AT = -46, COLONISTS = 10 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (ai0_drop_colonists(at)) return;
  uint16_t planet = CALL16(nearest_planet_to_colonize, ARG32(at), bp_near(WORMHOLE_AT));
  uint32_t wormhole = BP_LOCAL(uint32_ua, WORMHOLE_AT);
  if (planet == PLANET_NONE && wormhole == 0) {
    if (fleet->planet_id != PLANET_NONE) give_task_here(fleet, WAYPOINT_TASK_SCRAP);
    return;
  }
  select_fleet(fleet);
  if (fleet->planet_id != PLANET_NONE) load_colonists(fleet, COLONISTS);
  if (planet != PLANET_NONE) CALL(send_colonizer, ARG32(at), planet);
  else CALL(send_fleet_to_map_object, ARG32(at), ARG32(wormhole));
}
/* The first look at an own fleet. */
static void ai0_look_at_fleet(uint32_t at, uint32_t *own_fleets)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (fleet_ships(fleet, AI0_MINE_LAYER) > 0 && g_current_turn > 40 && fleet->waypoint_count == 1) {
    if (ai0_order_mine_layer(at)) return;
  } else if (CALL16(fleet_has_warship, ARG32(at)) != 0) {
    add_to_chain(own_fleets, at);
    ai0_look_at_warfleet(at);
  } else if (CALL16(fleet_has_freighter, ARG32(at)) != 0) {
    ai0_look_at_freighter(at);
  }
  if (g_current_turn <= 20 && fleet_ships(fleet, AI0_MINE_LAYER) > 0) give_task_here(fleet, WAYPOINT_TASK_SCRAP);
  else if (!is_under_way(fleet) && fleet->ship_count[COLONY_SHIP] != 0 && (g_current_turn >= 5 || g_starting_distance == 0)) ai0_order_colonizer(at);
}
/* Has the fleet only ships of outdated designs? */
static bool all_outdated(const struct Fleet *fleet)
{
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++)
    if (fleet_ships(fleet, slot) > 0 && BP_LOCAL(uint8_t, OUTDATED_AT + slot) == 0) return false;
  return true;
}
/* Get rid of an outdated fleet: scrap it at an own planet, best at a starbase, or bring it there. True = the fleet has its order. */
static bool retire_fleet(uint32_t at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (fleet->planet_id != PLANET_NONE) {
    uint32_t planet = CALL(planet_by_id, fleet->planet_id);
    if (planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player && (has_starbase(FAR_AT(struct Planet, planet)) || CALL16(random_below, 5) == 0)) {
      give_task_here(fleet, WAYPOINT_TASK_SCRAP);
      return true;
    }
  } else if (heads_for(fleet, WAYPOINT_TARGET_PLANET)) {
    return true;
  }
  return CALL16(send_fleet_to_refuel, ARG32(at), 0) != 0;
}
/* Raiders gather while there are many of them, else they attack. */
static void ai0_order_raiders(uint32_t at, const struct Ai0Plan *plan, int16_t raider_fleets, uint32_t own_fleets, uint32_t enemies)
{
  enum { NEAR = 36, FAR = 72, BIG_FLEET = 20 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  bool late = g_current_turn > 120;
  if ((raider_fleets > (late ? 50 : 70) || (raider_fleets > (late ? 40 : 60) && CALL16(random_below, 3) == 0)) &&
      (fleet_ships(fleet, plan->raider) < BIG_FLEET || CALL16(random_below, 20) == 0) &&
      CALL16(follow_nearest_fleet_maybe, ARG32(at), AI0_RAIDER, AI0_RAIDER_LAST, ARG32(NEAR), ARG32(FAR)) != 0) return;
  CALL(order_attack, ARG32(at), ARG32(own_fleets), ARG32(enemies), (g_game_flags & COMPUTERS_ALLIED) >> COMPUTERS_ALLIED_SHIFT);
}

/* ai0_turn: the turn of a computer player of kind 0.
 * Tag: 17:0x0462 FUN_1080_0462, FAR CDECL (scratch: near pointer to 256 bytes for the production queue); no result.
 * Kept as it is: any fleet, of any player, that goes to a map object more than 200 light years away is stopped. */
DECOMP(17, 0x0462, ai0_turn, FAR_CDECL)
void ai0_turn(uint16_t scratch)
{
  enum { FRAME = 146, STATION_AT = -22, FREIGHTER_PLAN = 4, MAP_OBJECT_LIMIT = 200 * 200, COLONISTS_TO_BUILD = 200 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Ai0Plan plan = {.scratch = scratch};
  uint32_t at;
  uint16_t goal = CALL16(choose_research, ARG32(code_at(AI0_GOALS)), AI0_GOAL_COUNT, bp_near(STATION_AT), g_current_turn < 10 ? 0 : 15);
  if (g_current_turn > 50) {
    CALL(merge_fleets_of_designs, slots(AI0_WARSHIP, AI0_BATTLESHIP_LAST) | slots(AI0_BOMBER, AI0_BOMBER_LAST));
    CALL(merge_fleets_of_designs, slots(AI0_MINE_LAYER, AI0_MINE_LAYER));
    CALL(merge_fleets_of_designs, slots(AI0_RAIDER, AI0_RAIDER_LAST));
  }
  set_attack_strength(4);
  ai0_count_ships(&plan);
  if (g_current_turn > 80) ai0_split_fleets();
  CALL(ai0_create_designs);
  int16_t raider_fleets = 0;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner == g_current_player && plan.raider != NO_DESIGN && (fleet->ship_count[AI0_RAIDER] | fleet->ship_count[AI0_RAIDER_LAST]) != 0) raider_fleets++;
  }
  plan.wants_colony_ship = CALL16(wants_colony_ship, bp_near(AI0_COLONIZERS_AT)) != 0;
  plan.colonizers = (int16_t)BP_LOCAL(uint16_ua, AI0_COLONIZERS_AT);
  CALL(set_progress, (uint16_t)PROGRESS_STEP_4);
  ai0_rate_planets();
  for (int16_t n = 0; (at = own_planet_at(n)) != 0; n++)
    if (has_starbase(FAR_AT(struct Planet, at)) && colonists_of(FAR_AT(struct Planet, at)) >= COLONISTS_TO_BUILD) ai0_build_ships(at, &plan);
  CALL(set_progress, (uint16_t)PROGRESS_STEP_4);

  uint32_t own_fleets = 0, enemies = 0;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (heads_for(fleet, WAYPOINT_TARGET_MAP_OBJECT)) {
      const struct Waypoint *next = FLEET_WAYPOINT(fleet->waypoints, 1);
      int16_t dx = diff16(fleet->x, next->x), dy = diff16(fleet->y, next->y);
      if (add32(mul32(dx, dx), mul32(dy, dy)) > MAP_OBJECT_LIMIT) stop_fleet(fleet);
    }
    if (fleet->owner == g_current_player) ai0_look_at_fleet(at, &own_fleets);
    else add_to_chain(&enemies, at);
  }
  uint32_t home = home_planet(false);
  if (home != 0) {
    for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
      const struct Fleet *fleet = FAR_AT(struct Fleet, at);
      if (fleet->owner != g_current_player || is_under_way(fleet) || CALL16(fleet_has_freighter, ARG32(at)) == 0) continue;
      if (fleet->battle_plan != FREIGHTER_PLAN) {
        select_fleet(fleet);
        selected_fleet()->battle_plan = FREIGHTER_PLAN;
        store_selected_fleet();
      }
      send_freighter(at, home);
    }
    CALL(set_progress, (uint16_t)PROGRESS_STEP_4);
  }
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner != g_current_player || (all_outdated(fleet) && retire_fleet(at))) continue;
    uint16_t slot = AI0_WARSHIP;
    while (slot <= AI0_BOMBER_LAST && fleet_ships(fleet, slot) <= 0) slot++;
    if (slot <= AI0_BOMBER_LAST) CALL(ai0_fleet_orders, ARG32(at));
    else if (CALL16(fleet_has_warship, ARG32(at)) != 0 && !heads_for(fleet, WAYPOINT_TARGET_FLEET)) ai0_order_raiders(at, &plan, raider_fleets, own_fleets, enemies);
  }
  CALL(plan_planet_production, goal, scratch, BP_LOCAL(uint16_ua, STATION_AT), bp_near(BUDGET_AT), bp_near(SPENT_AT));
  CALL(queue_mines_and_factories);
  FRAME_LEAVE();
}

/* ---- the turn of kind 1 ---- */

struct Ai1Plan {
  uint16_t scratch, old_warship, freighter, bomber, battleship, rogue, destroyer;
  int16_t freighters, good_planets, foreign_planets; /* unowned and foreign planets where the race can live */
};
enum { AI1_OLD_WARSHIP_AT = -22, AI1_FREIGHTER_AT = -24, AI1_BOMBER_AT = -26, AI1_BATTLESHIP_AT = -28, AI1_MINE_LAYER_AT = -30, AI1_ROGUE_AT = -32, AI1_MINER_AT = -34,
       AI1_DESTROYER_AT = -36, AI1_COST_AT = -66, KNOWN_WELL = 3 /* Planet.info_level */ };

static void ai1_count_ships(struct Ai1Plan *plan)
{
  uint16_t life = design_life();
  memset(&BP_LOCAL(uint8_t, OUTDATED_AT), 0, FLEET_DESIGN_SLOTS);
  (void)count_ships(AI1_OLD_WARSHIP, AI1_OLD_WARSHIP_LAST, life, AI1_OLD_WARSHIP_AT);
  plan->freighters = count_ships(AI1_FREIGHTER, AI1_FREIGHTER_LAST, life, AI1_FREIGHTER_AT);
  (void)count_ships(AI1_BOMBER, AI1_BOMBER_LAST, life, AI1_BOMBER_AT);
  (void)count_ships(AI1_BATTLESHIP, AI1_BATTLESHIP_LAST, life, AI1_BATTLESHIP_AT);
  (void)count_ships(AI1_MINE_LAYER, AI1_MINE_LAYER, life, AI1_MINE_LAYER_AT);
  (void)count_ships(AI1_ROGUE, AI1_ROGUE, life, AI1_ROGUE_AT);
  if (me()->tech_levels[CONSTRUCTION] >= 7) (void)count_ships(AI1_MINER, AI1_MINER_LAST, life, AI1_MINER_AT);
  (void)count_ships(AI1_DESTROYER, AI1_DESTROYER_LAST, life, AI1_DESTROYER_AT);
  plan->old_warship = BP_LOCAL(uint16_ua, AI1_OLD_WARSHIP_AT);
  plan->freighter = BP_LOCAL(uint16_ua, AI1_FREIGHTER_AT);
  plan->bomber = BP_LOCAL(uint16_ua, AI1_BOMBER_AT);
  plan->battleship = BP_LOCAL(uint16_ua, AI1_BATTLESHIP_AT);
  plan->rogue = BP_LOCAL(uint16_ua, AI1_ROGUE_AT);
  plan->destroyer = BP_LOCAL(uint16_ua, AI1_DESTROYER_AT);
}

/* Scouts: many in the first turn, later a new one when too many are lost. */
static bool ai1_queue_scouts(void)
{
  int16_t planets = (int16_t)g_planet_count_in_game;
  const struct ShipDesign *scout = own_ship_design(AI1_SCOUT);
  if (g_current_turn == 0) {
    for (int16_t left = planets; left > 0; left = (int16_t)(left - (left > 190 ? 100 : 30))) queue_ships(AI1_SCOUT, 1);
    return planets > 0;
  }
  if (design_is_free(AI1_SCOUT) || scout->hull != HULL_FRIGATE) return false;
  int16_t wanted = planets / 4 > 32 ? 32 : planets / 4;
  if (scout->total_remaining >= (uint16_t)wanted || scout->total_built / 10 >= scout->total_remaining) return false;
  queue_ships(AI1_SCOUT, 1);
  return true;
}

/* What a planet with a starbase builds; it ends as in ai0_build_ships. */
static void ai1_build_ships(uint32_t planet_far, const struct Ai1Plan *plan)
{
  const struct Planet *planet = FAR_AT(struct Planet, planet_far);
  if (!open_ship_queue(planet, plan->scratch)) return;
  uint16_t queued = ai1_queue_scouts();
  int16_t wanted = (int16_t)me()->planet_count / 10, hubs = (int16_t)(freight_hubs()->count * 2), planets = (int16_t)g_planet_count_in_game;
  if (wanted < hubs) wanted = hubs;
  if (me()->tech_levels[PROPULSION] >= 5 && plan->freighter != NO_DESIGN &&
      (plan->freighters < wanted || ((int16_t)(uint16_t)(wanted * 10) / 7 > plan->freighters && CALL16(random_below, 4) == 0))) {
    queue_ships(plan->freighter, 1);
    queued = 1;
  }
  if ((plan->good_planets != 0 || plan->foreign_planets != 0) && own_ship_design(COLONY_SHIP)->total_remaining < 2) {
    for (uint16_t i = 0; i < 4; i++) queue_ships(COLONY_SHIP, 1);
    queued = 1;
  }
  CALL(race_growth_rate, g_current_player); /* neither result is used */
  CALL(planet_resources_per_year, ARG32(planet_far), g_current_player);
  if (!design_is_free(AI1_MINE_LAYER) && CALL16(random_below, 3) == 0 && queue_mine_layers(planet->id, AI1_MINE_LAYER, 3, 8)) queued = 1;
  if (plan->bomber != NO_DESIGN) {
    const struct Fleet *fleet = attack_fleet_at(planet->id);
    if (fleet != NULL && (int16_t)(fleet->ship_count[AI1_BOMBER] + fleet->ship_count[AI1_BOMBER_LAST]) >= g_ai_threshold_2) {
      queue_ships(plan->bomber, 4);
      queued = 1;
      goto close;
    }
  }
  if (keep_in_stock(planet_far, plan->battleship, (int16_t)(planets / 24 + 4), AI1_COST_AT, &queued) &&
      keep_in_stock(planet_far, plan->old_warship, (int16_t)(planets / 12 + 8), AI1_COST_AT, &queued) &&
      keep_in_stock(planet_far, plan->destroyer, (int16_t)(planets / 4 + 12), AI1_COST_AT, &queued) && !design_is_free(AI1_ROGUE))
    (void)keep_in_stock(planet_far, plan->rogue, (int16_t)(planets / 12 + 8), AI1_COST_AT, &queued);
close:
  CALL(production_close_queue, queued);
}

/* A small planet gives research only what its queue leaves. */
static void ai1_set_small_planet(const struct Planet *planet, int32_t colonists_needed)
{
  CALL(select_object, OBJECT_PLANET, planet->id);
  uint32_t *wanted = &cursor_planet()->installations_2;
  *wanted &= ~(uint32_t)PLANET_LEFTOVER_RESEARCH_ONLY;
  if (colonists_of(planet) < colonists_needed) *wanted |= PLANET_LEFTOVER_RESEARCH_ONLY;
  if (((planet->installations_2 ^ *wanted) & PLANET_LEFTOVER_RESEARCH_ONLY) != 0) CALL(planet_record_io, WHOLE_RECORD, DS_CURSOR_PLANET);
}

/* Note what a planet is worth, and let an own one build. */
static void ai1_look_at_planet(uint32_t at, struct Ai1Plan *plan)
{
  enum { RICH = 66, RICH_WORTH = 75, MOST_WORTH = 127, COLONISTS_TO_BUILD = 200 };
  const struct Planet *planet = FAR_AT(struct Planet, at);
  struct PlanetInfo *info = planet_info(planet->id);
  info->fleet_bound = 1;
  if (planet->owner == g_current_player) {
    if (CALLS(planet_value, ARG32(at), g_current_player) < 0) info->own_worth = 1;
    else if (has_starbase(planet) && colonists_of(planet) >= COLONISTS_TO_BUILD) ai1_build_ships(at, plan);
    else ai1_set_small_planet(planet, COLONISTS_TO_BUILD);
  } else if (planet->owner != OWNER_NONE) {
    info->attack_worth = has_starbase(planet) ? 2 : 1;
    int16_t value = CALLS(planet_value_for_player, ARG32(at), g_current_player);
    if (value > 0) {
      info->foreign_worth = (uint8_t)value;
      plan->foreign_planets++;
    }
  } else if (planet->info_level >= KNOWN_WELL) {
    uint8_t worth = 0;
    for (uint16_t i = 0; i < MINERAL_COUNT; i++) {
      uint8_t concentration = planet->mineral_concentration_maybe[i];
      worth = (uint8_t)(worth + (concentration > RICH ? RICH_WORTH : concentration / 2));
    }
    info->unowned_worth = worth > MOST_WORTH ? MOST_WORTH : worth;
  }
}

static void ai1_stop(uint32_t at)
{
  stop_fleet(FAR_AT(struct Fleet, at));
  CALL(clear_fleet_task, ARG32(at), 0);
}
/* Is this a planet of somebody else? */
static bool is_foreign(uint32_t planet) { return FAR_AT(struct Planet, planet)->owner != OWNER_NONE && FAR_AT(struct Planet, planet)->owner != g_current_player; }

/* Look at a fleet that carries colonists or freight when its target may have changed hands: colonists go on to invade, the others stop. */
static void ai1_check_target(uint32_t at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  uint16_t id = planet_ahead(fleet);
  bool colonizer = fleet->ship_count[AI1_FREIGHTER] == 0 && fleet->ship_count[AI1_FREIGHTER_LAST] == 0;
  if (colonizer && fleet->ship_count[COLONY_SHIP] == 0) return;
  if (id == PLANET_NONE) {
    if (!colonizer && heads_for(fleet, WAYPOINT_TARGET_SPACE)) ai1_stop(at);
    return;
  }
  if (colonizer && planet_info(id)->foreign_worth == 0) {
    uint32_t there = CALL(planet_by_id, id);
    if (there != 0 && is_foreign(there)) ai1_stop(at);
    return;
  }
  uint32_t planet_far = CALL(planet_by_id, id);
  if (planet_far != 0 && !is_foreign(planet_far)) return;
  if (planet_info(id)->foreign_worth == 0 || (int32_t)fleet->cargo[CARGO_COLONISTS] <= 0 || is_alternate_reality(FAR_AT(struct Planet, planet_far)->owner) ||
      has_starbase(FAR_AT(struct Planet, planet_far))) {
    ai1_stop(at);
    return;
  }
  const struct Waypoint *waypoint = invasion_waypoint(id, 0);
  select_fleet(fleet);
  const struct Waypoint *here = selected_waypoint(0);
  bool is_there = here->target_id == id && (here->flags & WAYPOINT_TARGET_MASK) == WAYPOINT_TARGET_PLANET;
  *selected_waypoint(is_there ? 0 : 1) = *waypoint;
  store_selected_fleet();
  planet_info(id)->foreign_worth |= WORTH_TAKEN;
  CALL(send_fleet_to_refuel, ARG32(at), 0);
}

static bool has_miners(const struct Fleet *fleet) { return fleet->ship_count[AI1_MINER] != 0 || fleet->ship_count[AI1_MINER_LAST] != 0; }
/* The first look at an own fleet. */
static void ai1_look_at_fleet(uint32_t at, uint32_t *own_fleets)
{
  struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (CALL16(fleet_has_scout_or_warship, ARG32(at)) != 0) add_to_chain(own_fleets, at);
  fleet->flags &= (uint8_t)~FLEET_FLAG_ORDERED;
  if (!has_miners(fleet) || waypoint_task(fleet, (uint16_t)(fleet->waypoint_count - 1)) == WAYPOINT_TASK_NONE) {
    ai1_check_target(at);
    return;
  }
  uint16_t mined = fleet->planet_id;
  if (mined != PLANET_NONE) {
    if (FAR_AT(struct Planet, CALL(planet_by_id, mined))->owner != OWNER_NONE) {
      ai1_stop(at);
      return;
    }
  } else {
    if (!is_under_way(fleet)) return;
    struct Waypoint *next = FLEET_WAYPOINT(fleet->waypoints, 1);
    next->flags = (uint16_t)((next->flags & ~WAYPOINT_TASK_MASK) | WAYPOINT_TASK_REMOTE_MINING);
    mined = next->target_id;
  }
  planet_info(mined)->unowned_worth |= WORTH_TAKEN;
}

/* Miners go on to the next planet when little is left at the one where they are. */
static void ai1_order_miner(uint32_t at)
{
  enum { STILL_WORTH_IT = 4 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (g_current_turn == 0) {
    give_task_here(fleet, WAYPOINT_TASK_SCRAP);
    return;
  }
  if (fleet->planet_id == PLANET_NONE) return;
  select_fleet(fleet);
  if (planet_info(fleet->planet_id)->unowned_worth >= STILL_WORTH_IT) return;
  uint32_t target = CALL(best_planet_by, DS_CURSOR_PLANET, MEM_SEL_DGROUP, ARG32(FN_cb_score_mining_planet));
  if (target == 0) return;
  uint16_t id = FAR_AT(struct Planet, target)->id;
  aim_at_planet(cleared_waypoint(), id, WARP_6 | WAYPOINT_TASK_REMOTE_MINING);
  (void)send_to_waypoint(at, 1);
  planet_info(id)->unowned_worth |= WORTH_TAKEN;
  planet_info(fleet->planet_id)->unowned_worth &= WORTH_TAKEN;
}
/* Colony ships: to a planet that can be colonized, else to a weak planet of somebody else. (The original has code to go through a wormhole then, but it never
 * asks nearest_planet_to_colonize for one.) */
static void ai1_order_colonizer(uint32_t at, uint32_t home)
{
  enum { ENOUGH_COLONISTS = 50, COLONISTS = 25, NO_WORMHOLE = 0, SLOW_ENGINE = 2 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  const struct Planet *here = cursor_planet();
  select_fleet(fleet);
  bool can_load = fleet->planet_id != PLANET_NONE && here->owner == g_current_player && colonists_of(here) >= ENOUGH_COLONISTS;
  if (!can_load && fleet->cargo[CARGO_COLONISTS] == 0) {
    if (selected_fleet()->planet_id != PLANET_NONE && here->owner == g_current_player && has_starbase(here)) return;
    if (own_ship_design(COLONY_SHIP)->slots[0].item <= SLOW_ENGINE || CALL16(send_fleet_to_refuel, ARG32(at), 0) == 0) give_task_here(fleet, WAYPOINT_TASK_SCRAP);
    return;
  }
  uint16_t planet = CALL16(nearest_planet_to_colonize, ARG32(at), NO_WORMHOLE);
  uint32_t from = home;
  if (fleet->planet_id != PLANET_NONE && here->owner == g_current_player) {
    select_fleet(fleet);
    load_colonists(fleet, COLONISTS);
    from = CALL(planet_by_id, fleet->planet_id);
  }
  if (planet != PLANET_NONE) {
    CALL(send_colonizer, ARG32(at), planet);
    planet_info(planet)->colonize_state = PLANET_COLONIZE_BOUND;
    return;
  }
  uint32_t target = from != 0 ? CALL(nearest_planet_that, ARG32(from), ARG32(FN_cb_score_invasion_planet)) : 0;
  if (target == 0) return;
  uint16_t id = FAR_AT(struct Planet, target)->id;
  planet_info(id)->attack_worth |= WORTH_TAKEN;
  (void)invasion_waypoint(id, WARP_6);
  (void)send_to_waypoint(at, 0);
}
/* Is there a warfleet of somebody else at the place of a fleet? */
static bool warfleet_here(const struct Fleet *fleet, uint32_t enemies)
{
  for (uint32_t at = enemies; at != 0; at = FAR_AT(struct Fleet, at)->next)
    if (FAR_AT(struct Fleet, at)->xy == fleet->xy && CALL16(fleet_has_warship, ARG32(at)) != 0) return true;
  return false;
}
/* Bombers wait at an own starbase until they are enough and go on from a foreign planet only when a warfleet comes; otherwise they get the next target. */
static void ai1_order_bomber(uint32_t at, uint32_t home, uint32_t enemies)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  uint32_t from = home;
  select_fleet(fleet);
  if (fleet->planet_id != PLANET_NONE) {
    from = CALL(planet_by_id, fleet->planet_id);
    const struct Planet *planet = FAR_AT(struct Planet, from);
    if (planet->owner == g_current_player) {
      if (has_starbase(planet) && ((int16_t)(fleet->ship_count[AI1_BOMBER] + fleet->ship_count[AI1_BOMBER_LAST]) < g_ai_threshold_2 ||
                                   (int16_t)(fleet->ship_count[AI1_BATTLESHIP] + fleet->ship_count[AI1_BATTLESHIP_LAST]) < g_ai_threshold_1)) return;
      CALL(fleet_record_io, fleet->id, DS_CURRENT_FLEET);
    } else if (planet->owner != OWNER_NONE && !warfleet_here(fleet, enemies)) {
      return;
    }
  }
  uint32_t target = planet_to_attack(from);
  if (target == 0) return;
  uint16_t id = FAR_AT(struct Planet, target)->id;
  planet_info(id)->attack_worth |= WORTH_TAKEN;
  aim_at_planet(&BP_LOCAL(struct Waypoint, WAYPOINT_AT), id, ATTACK_WARP);
  (void)send_to_waypoint(at, 0);
}
/* Scouts and destroyers explore; the scouts of the start are scrapped when there are better ones to build. */
static void ai1_order_scout(uint32_t at, uint32_t own_fleets, uint32_t enemies)
{
  enum { WORMHOLE_AT = -50 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, at);
  if (fleet->ship_count[AI1_SCOUT] != 0 && me()->tech_levels[CONSTRUCTION] >= 6 && own_ship_design(AI1_SCOUT)->hull == HULL_SCOUT) {
    give_task_here(fleet, WAYPOINT_TASK_SCRAP);
    return;
  }
  select_fleet(fleet);
  CALL(order_scout, ARG32(at), ARG32(own_fleets), ARG32(enemies), (g_game_flags & COMPUTERS_ALLIED) >> COMPUTERS_ALLIED_SHIFT, bp_near(WORMHOLE_AT));
}

/* ai1_turn: the turn of a computer player of kind 1.
 * Tag: 17:0x234e FUN_1080_234e, FAR CDECL (scratch: near pointer to 256 bytes for the production queue); no result.
 * Kept as it is: a freighter without a home planet to go to ends the orders for all fleets behind it. */
DECOMP(17, 0x234e, ai1_turn, FAR_CDECL)
void ai1_turn(uint16_t scratch)
{
  enum { FRAME = 138, STATION_AT = -20 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Ai1Plan plan = {.scratch = scratch};
  uint32_t at;
  uint16_t goal = CALL16(choose_research, ARG32(code_at(AI1_GOALS)), AI1_GOAL_COUNT, bp_near(STATION_AT), 15);
  if (!design_is_free(AI1_BOMBER)) CALL(merge_fleets_of_designs, slots(AI1_BOMBER, AI1_ROGUE) | slots(AI1_BATTLESHIP, AI1_OLD_WARSHIP_LAST));
  if (!design_is_free(AI1_MINE_LAYER)) CALL(merge_fleets_of_designs, slots(AI1_MINE_LAYER, AI1_MINE_LAYER));
  if (!design_is_free(AI1_DESTROYER)) CALL(merge_fleets_of_designs, slots(AI1_DESTROYER, AI1_DESTROYER_LAST));
  if (!design_is_free(AI1_MINER)) CALL(merge_fleets_of_designs, slots(AI1_MINER, AI1_MINER_LAST));
  set_attack_strength(3);
  ai1_count_ships(&plan);
  if (g_current_turn > 60) CALL(split_fleets_by_design_maybe, bp_near(OUTDATED_AT));
  CALL(ai1_create_designs, goal);
  for (uint16_t n = 0; (at = known_planet_at(n)) != 0; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (planet->owner == OWNER_NONE && planet->info_level >= KNOWN_WELL && CALLS(planet_value_for_player, ARG32(at), g_current_player) > 0) plan.good_planets++;
  }
  for (uint16_t n = 0; (at = known_planet_at(n)) != 0; n++) ai1_look_at_planet(at, &plan);

  uint32_t home = home_planet(true), own_fleets = 0, enemies = 0;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    if (FAR_AT(struct Fleet, at)->owner == g_current_player) ai1_look_at_fleet(at, &own_fleets);
    else add_to_chain(&enemies, at);
  }
  g_colonize_states_noted = 0;
  for (int16_t n = 0; (at = fleet_at(n)) != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    const uint16_t *ships = fleet->ship_count;
    if (fleet->owner != g_current_player) continue;
    if (has_miners(fleet)) {
      ai1_order_miner(at);
    } else if (is_under_way(fleet)) {
      continue;
    } else if (ships[COLONY_SHIP] != 0) {
      ai1_order_colonizer(at, home);
    } else if (ships[AI1_FREIGHTER] != 0 || ships[AI1_FREIGHTER_LAST] != 0) {
      if (g_current_turn == 0) {
        select_fleet(fleet);
        give_task_here(fleet, WAYPOINT_TASK_SCRAP);
      } else if (home == 0) {
        break;
      } else {
        send_freighter(at, home);
      }
    } else if (ships[AI1_BOMBER] != 0 || ships[AI1_BOMBER_LAST] != 0) {
      ai1_order_bomber(at, home, enemies);
    } else if (ships[AI1_SCOUT] != 0 || ships[AI1_DESTROYER] != 0 || ships[AI1_DESTROYER_LAST] != 0) {
      ai1_order_scout(at, own_fleets, enemies);
    } else if (ships[AI1_MINE_LAYER] != 0 && fleet->waypoint_count == 1 && waypoint_task(fleet, 0) == WAYPOINT_TASK_NONE) {
      give_task_here(fleet, WAYPOINT_TASK_LAY_MINES);
    }
  }
  CALL(plan_planet_production, goal, scratch, BP_LOCAL(uint16_ua, STATION_AT), bp_near(BUDGET_AT), bp_near(SPENT_AT));
  CALL(queue_mines_and_factories);
  FRAME_LEAVE();
}
