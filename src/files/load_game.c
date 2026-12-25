/* Decompiled code segment 14, reading and writing the game files (docs/FILE_FORMATS.md). The original's functions are 14:0x0000 to 14:0x71a4.
 * Proven equal to the original machine code by tests/scenarios/files/test_load_game.c.
 * The rest of the segment: files/save_game.c (writing files), files/visibility.c (what a player may see in a new file). */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/kernel.h"
#include "runtime/kernel_file.h"
#include "runtime/mem.h"
#include "runtime/user.h"
#include "src/ui.h"
#include "src/files/load_game_shared.h"

/* The frame of the function that reads a file; its helpers work in it. */
enum { FRAME = 394, CATCH_AT = -66, PLANET_RECORD_AT = -8, PATH_AT = -362, FILE_KEY_AT = -394, INI_NAME_AT = -378, SECTION_AT = -96,
       QUEUE_YEARS_AT = -72, QUEUE_OUT_AT = -98, SECOND_WARP_AT = -104 };
/* The errors shown when a file is not whole. */
enum { BAD_UNIVERSE = 0, BAD_ORDERS = 1, BAD_HISTORY = 2, BAD_GAME = 3 };
static uint16_t block_word(uint16_t n) { return NEAR_AT(uint16_ua, DS_BLOCK_DATA + n * sizeof(uint16_t)); }
static void set_planets(uint32_t table)
{
  g_planet_table = FP_OFF(table);
  g_planet_table_segment = FP_SEG(table);
}
static void set_map_objects(uint32_t table)
{
  g_map_objects = FP_OFF(table);
  g_map_objects_segment = FP_SEG(table);
}

/* ---- One record ------------------------------------------------------------------------------------------------------------------------------ */

/* read_design: put a ship or starbase design from a file in its place among the designs of a player.
 * Tag: 14:0x0000 FUN_1068_0000, FAR CDECL (record: far pointer, designs: far pointer to the player's 16 ship or 10 starbase designs); no result.
 * Of a design of somebody else only the hull, the picture, the mass and the name are known; such a record does not replace a full one of the same
 * look.
 * The original goes on with 330 bytes of code that never run: they take the parts that do not fit the hull or that are not allowed out of a full design
 * and work out its mass, but they stand behind a test that is only passed by a full design and one that such a design cannot pass. */
DECOMP(14, 0x0000, read_design, FAR_CDECL)
void read_design(uint32_t record, uint32_t designs)
{
  enum { FRAME = 224, DESIGN_AT = -214, PACKED_AT = -72, SIZE_AT = -6, PICTURES_PER_HULL = 4, NUMBER_SHIFT = 2, NUMBER_MASK = 31 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct ShipDesign *design = &BP_LOCAL(struct ShipDesign, DESIGN_AT);
  const struct DesignHead *head = FAR_AT(struct DesignHead, record);
  uint32_t text = record + sizeof *head - 1; /* the short form has no slot count */
  bool is_full = head->version == FORM_WITH_ALL;
  memset(design, 0, sizeof *design);
  design->hull = head->hull;
  design->version = head->version;
  design->flags = head->flags;
  design->slot_count = head->slot_count;
  if (is_full) {
    const struct FullDesign *full = FAR_AT(struct FullDesign, record);
    uint16_t slots_size = (uint16_t)(head->slot_count * sizeof(struct DesignSlot));
    design->strength = head->mass_or_strength;
    design->turn_designed = full->turn_designed;
    design->total_built = full->total_built;
    design->total_remaining = full->total_remaining;
    text = record + offsetof(struct FullDesign, slots);
    CALL(crt_far_memmove, ARG32(bp_far(DESIGN_AT + (int16_t)offsetof(struct ShipDesign, slots))), ARG32(text), slots_size);
    text += slots_size;
  } else {
    design->mass = head->mass_or_strength;
  }
  uint16_t picture = head->picture, first_picture = FAR_AT(struct ShipDesign, CALL(hull_by_number, design->hull))->picture;
  if ((int16_t)picture < (int16_t)first_picture || (int16_t)(first_picture + PICTURES_PER_HULL) <= (int16_t)picture)
    picture = (picture & (PICTURES_PER_HULL - 1)) | first_picture;
  design->picture = picture;
  uint16_t length = *FAR_AT(uint8_t, text);
  text++;
  if (length == 0) {
    strcpy((void *)design->name, LIN(text));
  } else {
    BP_LOCAL(uint16_t, SIZE_AT) = NAME_SIZE;
    CALL(crt_far_memmove, ARG32(bp_far(PACKED_AT)), ARG32(text), length);
    CALL(unpack_text, ARG32(bp_far(PACKED_AT)), length, ARG32(bp_far(DESIGN_AT + (int16_t)offsetof(struct ShipDesign, name))), bp_near(SIZE_AT));
  }
  uint16_t number = (design->flags >> NUMBER_SHIFT) & NUMBER_MASK;
  if (number >= STARBASE_DESIGN_BASE) number -= STARBASE_DESIGN_BASE;
  uint32_t place = designs + number * sizeof *design;
  const struct ShipDesign *known = FAR_AT(struct ShipDesign, place);
  if (is_full || (known->flags & DESIGN_FLAG_FREE) != 0 || known->version < FORM_WITH_ALL || known->hull != design->hull || known->picture != design->picture)
    memcpy(LIN(place), design, sizeof *design);
  uint8_t version = known->version;
  if (version < FORM_WITH_ALL || (version == FORM_WITH_ALL && g_current_player != NO_PLAYER)) CALL(recompute_design_stats, ARG32(place));
  FRAME_LEAVE();
}

/* A name in a player's record: packed behind a byte with its length, or plain behind a 0. Answers the place behind it. */
static uint16_t read_player_name(uint16_t name, uint16_t record_at, int16_t size_at)
{
  uint16_t length = NEAR_AT(uint8_t, record_at), text = (uint16_t)(record_at + 1);
  if (length == 0) {
    strcpy(LINN(name), LINN(text));
    return (uint16_t)(text + strlen(LINN(name)) + 1);
  }
  BP_LOCAL(uint16_t, size_at) = NAME_SIZE;
  CALL(unpack_text, ARG32(ds_far(text)), length, ARG32(ds_far(name)), bp_near(size_at));
  return (uint16_t)(text + length);
}

/* read_player: make a player's row from the record in a file.
 * Tag: 14:0x0370 FUN_1068_0370, FAR CDECL (row: near pointer to a Player, record: near pointer); no result.
 * The short record of a player of whom little is known has the first 8 bytes and the names only. Before file version 2.55 there was no plural name in
 * the file; it is made from the name. */
DECOMP(14, 0x0370, read_player, FAR_CDECL)
void read_player(uint16_t row, uint16_t record)
{
  enum { FRAME = 4, SIZE_AT = -4, SHORT_RECORD = 8, FIRST_WITH_PLURAL = 1760, UPPER_CASE = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Player *player = &NEAR_AT(struct Player, row);
  const struct Player *from = &NEAR_AT(struct Player, record);
  uint16_t at = SHORT_RECORD, relations = offsetof(struct Player, relations), plural = (uint16_t)(row + offsetof(struct Player, plural_name));
  memset(player, 0, sizeof *player);
  if ((from->record_flags & PLAYER_RECORD_LONG_MASK) == PLAYER_RECORD_LONG_MASK) {
    uint16_t length = from->relations[0]; /* in the file a byte with their number comes first */
    CALL(crt_memmove, row, record, relations);
    CALL(crt_memmove, row + relations, record + relations + 1, length);
    at = (uint16_t)(relations + 1 + length);
  } else {
    CALL(crt_memmove, row, record, SHORT_RECORD);
  }
  uint16_t behind = read_player_name((uint16_t)(row + offsetof(struct Player, name)), (uint16_t)(record + at), SIZE_AT);
  if ((g_file_version & VERSION_MASK) < FIRST_WITH_PLURAL) {
    uint16_t capital = NEAR_AT(uint8_t, DS_CHARACTER_CLASSES + (int8_t)player->name[0]) & UPPER_CASE;
    uint16_t text = CALL16(format_player_name, 0, capital, 1, 0, 0, row);
    strcpy(LINN(plural), LINN(text));
  } else {
    read_player_name(plural, behind, SIZE_AT);
  }
  player->turn_flags &= PLAYER_TURN_KEPT;
  FRAME_LEAVE();
}

/* The next amount of a list in which two bits for each tell its size: none, a byte, a word or a long. */
static uint32_t next_amount(uint16_t size_code, uint16_t *at)
{
  enum { NONE = 0, ONE_BYTE = 1, ONE_WORD = 2 };
  uint16_t from = *at;
  if (size_code == NONE) return 0;
  *at = (uint16_t)(from + (1 << (size_code - 1)));
  return size_code == ONE_BYTE ? NEAR_AT(uint8_t, from) : size_code == ONE_WORD ? NEAR_AT(uint16_ua, from) : NEAR_AT(uint32_ua, from);
}

/* Three percentages. False when one is more than 100. */
static bool read_environment(uint8_t *to, uint8_t *copy, uint16_t *at)
{
  enum { MOST = 100 };
  for (uint16_t n = 0; n < sizeof((struct Planet *)0)->env_current; n++, (*at)++) {
    uint8_t value = NEAR_AT(uint8_t, *at);
    if (value > MOST) return false;
    to[n] = value;
    if (copy != NULL) copy[n] = value;
  }
  return true;
}

/* The part of the record that is there from info level 3 on: minerals and environment. */
static bool read_survey(struct Planet *planet, uint16_t *at)
{
  enum { NO_OWNER_IN_FILE = 31, OWNER_SHIFT = 11 };
  uint16_t codes = NEAR_AT(uint8_t, *at);
  (*at)++;
  for (uint16_t n = 0; n < MINERAL_COUNT; n++, codes >>= SIZE_CODE_BITS) {
    if ((codes & SIZE_CODE) > 1) return false;
    planet->mineral_fraction[n] = (uint8_t)next_amount(codes & SIZE_CODE, at);
  }
  memcpy(planet->mineral_concentration, LINN(*at), sizeof planet->mineral_concentration);
  *at = (uint16_t)(*at + sizeof planet->mineral_concentration);
  if (!read_environment(planet->env_original, planet->env_current, at)) return false;
  if ((block_word(1) & FILE_WAS_TERRAFORMED) != 0 && !read_environment(planet->env_original, NULL, at)) return false;
  if (block_word(0) >> OWNER_SHIFT != NO_OWNER_IN_FILE) {
    planet->population_estimate = NEAR_AT(uint16_ua, *at);
    *at = (uint16_t)(*at + sizeof(uint16_t));
  }
  return true;
}

static void read_cargo(struct Planet *planet, uint16_t *at)
{
  uint16_t codes = NEAR_AT(uint8_t, *at);
  (*at)++;
  for (uint16_t n = 0; n <= CARGO_COLONISTS; n++, codes >>= SIZE_CODE_BITS) planet->surface_cargo[n] = next_amount(codes & SIZE_CODE, at);
}

/* What only the owner's own record has: mines, factories and defenses, the whole starbase and the route. */
static void read_own_part(struct Planet *planet, uint16_t at)
{
  enum { INSTALLATIONS_SIZE = 8 };
  uint16_t contents = block_word(1);
  if ((contents & FILE_INSTALLATIONS) != 0) {
    memcpy(&planet->installations, LINN(at), INSTALLATIONS_SIZE);
    at = (uint16_t)(at + INSTALLATIONS_SIZE);
  } else {
    uint32_t bit = (contents & FILE_BIT_12) != 0 ? INSTALLATIONS_BIT_22 : 0;
    planet->installations_2 = (planet->installations_2 & ~(uint32_t)(INSTALLATIONS_BIT_22 | PLANET_DEFENSES_MASK)) | bit | NO_SCANNER;
  }
  if (planet->owner == OWNER_NONE) return;
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0) {
    planet->starbase = NEAR_AT(uint32_ua, at) & ~(uint32_t)STARBASE_FILE_BIT;
    at = (uint16_t)(at + sizeof planet->starbase);
  }
  if ((contents & FILE_ROUTE) != 0) planet->route_target = NEAR_AT(uint16_ua, at);
}

/* The player hears of a planet that was seen for the first time, and what it is worth to the race. */
static void report_new_planet(uint16_t player, uint32_t planet_at)
{
  enum { TO_THE_END = 0, FOUND_OWNED = 170, OWNER_ARGUMENT = 48, FOUND_HOSTILE = 171, FOUND_HABITABLE = 172, FOUND_UNKNOWN = 173, FOUND_TERRAFORMABLE = 174,
         FOUND_BY_ADJUSTER = 349, CLAIM_ADJUSTER = 3, HOSTILE_SCALE = 10 };
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  uint16_t id = planet->id, message = FOUND_HOSTILE;
  if (planet->owner != OWNER_NONE) {
    CALL(add_player_message, TO_THE_END, FOUND_OWNED, id, id, planet->owner | OWNER_ARGUMENT);
    return;
  }
  if (planet->info_level <= 1) {
    CALL(add_player_message, TO_THE_END, FOUND_UNKNOWN, id, id, 0);
    return;
  }
  if (CALL16(race_attribute, DS_PLAYERS + player * sizeof(struct Player), RACE_ATTR_PRIMARY_TRAIT) == CLAIM_ADJUSTER) {
    uint16_t percent = CALL16(planet_value_for_player, ARG32(planet_at), player);
    CALL(add_player_message, TO_THE_END, FOUND_BY_ADJUSTER, id, id, percent);
    return;
  }
  uint16_t worth = CALL16(planet_value, ARG32(planet_at), player), scale = HOSTILE_SCALE;
  if ((int16_t)worth > 0) {
    message = FOUND_HABITABLE;
    scale = CALL16(race_growth_rate, player);
  } else {
    uint16_t terraformed = CALL16(planet_value_for_player, ARG32(planet_at), player);
    if ((int16_t)terraformed > 0) {
      message = FOUND_TERRAFORMABLE;
      worth = terraformed;
      scale = CALL16(race_growth_rate, player);
    }
  }
  worth = (uint16_t)((uint32_t)worth * scale);
  CALL(add_player_message, TO_THE_END, message, id, abs16((int16_t)worth), id);
}

/* read_planet: bring what is known of a planet up to date from the block that was just read.
 * Tag: 14:0x1f0c FUN_1068_1f0c, FAR CDECL (player or -1, planet: far pointer, from_history: the block is from a history file, is_known: the planet record
 * holds what is known already); AX = 0 when the block is not in order.
 * A planet that was never seen before is reported to the player. */
DECOMP(14, 0x1f0c, read_planet, FAR_CDECL)
uint16_t read_planet(uint16_t player, uint32_t planet_at, uint16_t from_history, uint16_t is_known)
{
  enum { FRAME = 18, HEAD_SIZE = 4, ID_BITS = 11 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  bool is_new = false;
  uint16_t contents = block_word(1), level = contents & FILE_INFO_LEVEL, at = DS_BLOCK_DATA + HEAD_SIZE;
  if (is_known == 0) memset(planet, 0, sizeof *planet);
  if (from_history == 0 && player != NO_PLAYER) {
    is_new = is_known == 0 || ((planet->flags & PLANET_FLAG_UPDATED) != 0 && planet->turn == g_current_turn);
    planet->flags = with_bits(planet->flags, PLANET_FLAG_UPDATED, is_new);
  } else {
    planet->flags = with_bits(planet->flags, PLANET_FLAG_UPDATED, (contents & FILE_UPDATED) != 0);
  }
  planet->id = (uint16_t)((int16_t)(block_word(0) << (16 - ID_BITS)) >> (16 - ID_BITS));
  planet->owner = (uint16_t)((int16_t)block_word(0) >> ID_BITS);
  if (planet->info_level < level) planet->info_level = (uint8_t)level;
  planet->flags = with_bits(planet->flags, PLANET_BIT_0, (contents & FILE_BIT_8) != 0);
  planet->flags = with_bits(planet->flags, PLANET_FLAG_HAS_STARBASE, (contents & FILE_STARBASE) != 0 && planet->owner != OWNER_NONE);
  planet->flags = with_bits(planet->flags, PLANET_BIT_2, (contents & FILE_BIT_7) != 0);
  if (from_history == 0) planet->turn = g_current_turn;

  bool is_whole = false;
  if (level >= WELL_KNOWN) {
    if (!read_survey(planet, &at)) {
      FRAME_LEAVE();
      return 0;
    }
    if (planet->info_level > WELL_KNOWN) {
      if ((contents & FILE_CARGO) != 0) read_cargo(planet, &at);
      is_whole = block_type() != BLK_PLANET;
    }
  }
  if (is_whole) {
    read_own_part(planet, at);
    FRAME_LEAVE();
    return 1;
  }
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0) {
    planet->starbase = (planet->starbase & ~(uint32_t)PLANET_STARBASE_DESIGN_MASK) | (NEAR_AT(uint8_t, at) & PLANET_STARBASE_DESIGN_MASK);
    at++;
  }
  if (from_history != 0) planet->turn = NEAR_AT(uint16_ua, at);
  else if (is_new) report_new_planet(player, planet_at);
  FRAME_LEAVE();
  return 1;
}

/* The ships of each design, for the designs that have a bit in the mask. Answers the place behind them. */
static uint16_t read_ship_counts(struct Fleet *fleet, uint16_t mask, uint16_t at)
{
  bool in_bytes = (fleet->flags & FLEET_FLAG_BYTE_COUNTS) != 0, any = false;
  for (uint16_t n = 0; mask != 0; n++, mask >>= 1) {
    if ((mask & 1) == 0) continue;
    uint16_t count = in_bytes ? NEAR_AT(uint8_t, at) : NEAR_AT(uint16_ua, at);
    at = (uint16_t)(at + (in_bytes ? sizeof(uint8_t) : sizeof(uint16_t)));
    fleet->ship_count[n] = count;
    any |= count != 0;
  }
  if (!any) fleet->flags |= FLEET_FLAG_EMPTY;
  return at;
}
static uint16_t read_damage(struct Fleet *fleet, uint16_t at)
{
  enum { MOST_DAMAGE = 499 };
  uint16_t mask = NEAR_AT(uint16_ua, at);
  at = (uint16_t)(at + sizeof mask);
  for (uint16_t n = 0; mask != 0; n++, mask >>= 1) {
    if ((mask & 1) == 0) continue;
    uint16_t damage = NEAR_AT(uint16_ua, at);
    at = (uint16_t)(at + sizeof damage);
    if (damage >> FLEET_DAMAGE_SHIFT > MOST_DAMAGE) damage = (uint16_t)((damage & FLEET_DAMAGE_PCT_MASK) | MOST_DAMAGE << FLEET_DAMAGE_SHIFT);
    fleet->damage[n] = damage;
  }
  return at;
}

/* The waypoints are blocks of their own. False when one is missing. */
static bool read_waypoints(struct Fleet *fleet)
{
  enum { FLAG_2000 = 0x2000 };
  uint16_t count = fleet->waypoint_count;
  fleet->waypoints = CALL(typed_array_alloc, sizeof(struct Waypoint), count + 1, HEAP_LISTS);
  memset(FLEET_WAYPOINT(fleet->waypoints, 0), 0, (uint16_t)((count + 1) * sizeof(struct Waypoint)));
  for (uint16_t n = 0; n < count; n++) {
    memset(LINN(DS_BLOCK_DATA), 0, sizeof(struct Waypoint));
    CALL(read_block);
    if (block_type() != BLK_WAYPOINT_19 && block_type() != BLK_WAYPOINT_20) return false;
    struct Waypoint *waypoint = FLEET_WAYPOINT(fleet->waypoints, n);
    memcpy(waypoint, LINN(DS_BLOCK_DATA), sizeof *waypoint);
    waypoint->flags &= (uint16_t)~FLAG_2000;
  }
  FAR_AT(struct ListHeader, fleet->waypoints)->count = (uint8_t)fleet->waypoint_count;
  return true;
}

/* A fleet at a planet has to be where the planet is. In the first year a new fleet without damage is moved there. */
static bool check_place(struct Fleet *fleet, bool has_damage)
{
  if (fleet->planet_id == FLEET_IN_DEEP_SPACE) return true;
  if ((int16_t)fleet->planet_id > (int16_t)g_planet_count_in_game) fleet->planet_id = FLEET_IN_DEEP_SPACE;
  if (planet_position(fleet->planet_id) == fleet->xy) return true;
  if (has_damage || g_current_turn != 0) return false;
  fleet->xy = planet_position(fleet->planet_id);
  return true;
}

static void read_fleet_name(struct Fleet *fleet, int16_t name_at, int16_t size_at)
{
  uint16_t length = (uint16_t)(int8_t)block_byte(0);
  uint32_t text = ds_far(DS_BLOCK_DATA + 1);
  if (length != 0) {
    BP_LOCAL(uint16_t, size_at) = NAME_SIZE;
    CALL(unpack_text, ARG32(text), length, ARG32(bp_far(name_at)), bp_near(size_at));
    text = bp_far(name_at);
  }
  uint16_t size = (uint16_t)(strlen(LIN(text)) + 1);
  fleet->name = CALL(heap_alloc, size, HEAP_NAMES);
  strcpy(LIN(fleet->name), LIN(text));
}

/* read_fleet: make a fleet from the block that was just read and the blocks with its waypoints and its name, and read the block behind them.
 * Tag: 14:0x235e FUN_1068_235e, FAR CDECL (fleet: far pointer to the room for it); AX = 0 when the blocks are not in order, which is shown.
 * Of a fleet of somebody else (version below 7) there are only the ships, the cargo, the mass and marks of the turn.
 * An id one above the last planet passes as a planet: the comparison is off by one. */
DECOMP(14, 0x235e, read_fleet, FAR_CDECL)
uint16_t read_fleet(uint32_t fleet_at)
{
  enum { FRAME = 40, NAME_AT = -38, SIZE_AT = -4, HEAD_SIZE = offsetof(struct Fleet, ship_count), WITH_CARGO = 4, CARGO_KINDS = 5 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  memset(fleet, 0, sizeof *fleet);
  CALL(crt_far_memmove, ARG32(fleet_at), ARG32(block_far()), HEAD_SIZE);
  uint16_t at = DS_BLOCK_DATA + HEAD_SIZE, mask = NEAR_AT(uint16_ua, at);
  at = read_ship_counts(fleet, mask, (uint16_t)(at + sizeof mask));
  if (fleet->version >= WITH_CARGO) {
    uint16_t codes = NEAR_AT(uint16_ua, at);
    at = (uint16_t)(at + sizeof codes);
    for (uint16_t n = 0; n < CARGO_KINDS; n++, codes >>= SIZE_CODE_BITS) {
      uint32_t amount = next_amount(codes & SIZE_CODE, &at);
      if (n == CARGO_FUEL) fleet->fuel = amount;
      else fleet->cargo[n] = amount;
    }
  }
  if (fleet->version < FORM_WITH_ALL) {
    fleet->state_flags = NEAR_AT(uint32_ua, at);
    memcpy(fleet->damage, LINN((uint16_t)(at + sizeof fleet->state_flags)), sizeof(uint32_t)); /* the mass of the fleet stands there */
    CALL(read_block);
    FRAME_LEAVE();
    return 1;
  }
  bool is_good = block_type() == BLK_FLEET;
  if (is_good) {
    bool has_damage = NEAR_AT(uint16_ua, at) != 0;
    at = read_damage(fleet, at);
    fleet->battle_plan = NEAR_AT(uint8_t, at);
    fleet->waypoint_count = NEAR_AT(uint8_t, at + 1);
    is_good = read_waypoints(fleet) && check_place(fleet, has_damage);
  }
  if (!is_good) {
    CALL(show_message, BAD_GAME, SHOWN_AS_ERROR);
    FRAME_LEAVE();
    return 0;
  }
  CALL(read_block);
  if (block_type() == BLK_FLEET_NAME) {
    read_fleet_name(fleet, NAME_AT, SIZE_AT);
    CALL(read_block);
  } else {
    fleet->name = 0;
  }
  FRAME_LEAVE();
  return 1;
}

/* read_battle_plan: make a battle plan from its record in a file.
 * Tag: 14:0x271a FUN_1068_271a, FAR CDECL (record: far pointer, plan: far pointer, number: of the plan); no result. */
DECOMP(14, 0x271a, read_battle_plan, FAR_CDECL)
void read_battle_plan(uint32_t record, uint32_t plan_at, uint16_t number)
{
  enum { FRAME = 70, NAME_AT = -70, PACKED_AT = -36, SIZE_AT = -2, HEAD_SIZE = offsetof(struct BattlePlan, name), OWNER_MASK = 15, NUMBER_SHIFT = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct BattlePlan *plan = FAR_AT(struct BattlePlan, plan_at);
  CALL(crt_far_memmove, ARG32(plan_at), ARG32(record), HEAD_SIZE);
  uint16_t length = *FAR_AT(uint8_t, record + HEAD_SIZE);
  uint32_t text = record + HEAD_SIZE + 1;
  if (length == 0) {
    strcpy((void *)plan->name, LIN(text));
  } else {
    BP_LOCAL(uint16_t, SIZE_AT) = NAME_SIZE;
    CALL(crt_far_memmove, ARG32(bp_far(PACKED_AT)), ARG32(text), NAME_SIZE);
    CALL(unpack_text, ARG32(bp_far(PACKED_AT)), length, ARG32(bp_far(NAME_AT)), bp_near(SIZE_AT));
    CALL(crt_far_memmove, ARG32(plan_at + HEAD_SIZE), ARG32(bp_far(NAME_AT)), BP_LOCAL(uint16_t, SIZE_AT));
  }
  plan->owner_and_number = (uint8_t)((plan->owner_and_number & OWNER_MASK) | number << NUMBER_SHIFT);
  FRAME_LEAVE();
}

/* The steps of a battle: what was a byte is a word now, and the bytes behind it moved up into an unused one. */
static void convert_steps(uint32_t battle)
{
  enum { HIT_SIZE = 8 };
  const struct BattleRecord *record = FAR_AT(struct BattleRecord, battle);
  uint16_t end = (uint16_t)(FP_OFF(battle) + record->size);
  uint16_t at = (uint16_t)(FP_OFF(battle) + sizeof *record + record->token_count * sizeof(struct BattleToken));
  while (at < end) {
    struct OldBattleStep old = *FAR_REC(struct OldBattleStep, FP_SEG(battle), at);
    *FAR_REC(struct BattleStep, FP_SEG(battle), at) = (struct BattleStep){old.stack, old.square, old.hit_count, old.round_and_moves, old.target};
    at = (uint16_t)(at + sizeof(struct BattleStep) + old.hit_count * HIT_SIZE);
  }
}

/* convert_old_battles: bring the battle recordings of a file version before 2.80 (g_file_version) to the form of today.
 * Tag: 14:0x27d4 FUN_1068_27d4, FAR CDECL (); no result. */
DECOMP(14, 0x27d4, convert_old_battles, FAR_CDECL)
void convert_old_battles(void)
{
  enum { END_OF_SEGMENT = 0xffff, FIRST_RECORD = sizeof(struct HeapSeg) + sizeof(uint16_t) };
  for (uint32_t segment = g_battle_heap; segment != 0; segment = FAR_AT(struct HeapSeg, segment)->next) {
    if (segment != g_battle_heap && FAR_AT(struct HeapSeg, segment)->tail_off <= sizeof(struct HeapSeg)) return;
    uint32_t battle = further(segment, FIRST_RECORD);
    while (FAR_AT(struct BattleRecord, battle)->id != END_OF_SEGMENT) {
      uint16_t size = FAR_AT(struct BattleRecord, battle)->size;
      if (size == 0) return;
      convert_steps(battle);
      battle = further(battle, size);
    }
  }
}

/* ---- The whole game -------------------------------------------------------------------------------------------------------------------------- */

/* The functions below work in the frame of load_game. A turn file can hold several years, one file behind the other. */
struct Loading {
  uint16_t player;        /* -1 for the host */
  bool is_host;           /* the host's file, else a turn file */
  int16_t years;          /* read so far */
  uint16_t known_planets; /* the planets in the table before the year that is read now: from the history file or the year before it */
  uint16_t planet_room;   /* for so many the table has room */
};
static int16_t starbase_designs(uint16_t player) { return (int16_t)(player_row(player)->fleet_and_sb_counts >> PLAYER_SB_COUNT_SHIFT); }

/* Nothing was loaded: forget what was read and show the start window again. */
static uint16_t give_up(void)
{
  enum { DS_START_CLASS = 490, DS_START_TITLE = 1908, SCREEN_WIDTH = 0, SCREEN_HEIGHT = 1 };
  g_unsaved_changes = 0;
  CALL(close_game);
  CALL(close_read_file);
  if (g_start_window == 0) {
    int16_t width = GetSystemMetrics(SCREEN_WIDTH), height = GetSystemMetrics(SCREEN_HEIGHT);
    g_start_window = CreateWindow(ds_far(DS_START_CLASS), ds_far(DS_START_TITLE), WS_POPUP | WS_VISIBLE, 0, 0, width, height, g_main_window, 0, g_app_instance, 0);
    g_title_window_done = 0;
    ShowWindow(g_main_window, SW_HIDE);
  }
  FRAME_LEAVE();
  return 0;
}
static uint16_t refuse_file(uint16_t error)
{
  CALL(show_message, error, SHOWN_AS_ERROR);
  return give_up();
}

/* The universe file: the settings of the game, and where the planets are and which names they have. */
static bool read_universe(void)
{
  enum { MARGIN = 1000, NAMES = 1000, FIELD_BITS = 1023, Y_SHIFT = 10, Y_BITS = 4095, NAME_SHIFT = 22 };
  CALL(read_block);
  if (block_type() != BLK_GAME_HEADER) return false;
  memcpy(LINN(DS_GAME_HEADER), LINN(DS_BLOCK_DATA), sizeof(struct GameHeader));
  g_universe_size = (uint16_t)((g_universe_size_index + 1) * UNIVERSE_SIZE_UNIT);
  g_map_extent = (uint16_t)(g_universe_size + 2 * MARGIN);
  g_unsaved_changes = 0;
  uint16_t x = MARGIN;
  for (int16_t n = 0; n < (int16_t)g_planet_count_in_game; n++) {
    CALL(read_file, ARG32(bp_far(PLANET_RECORD_AT)), sizeof(uint32_t));
    uint32_t record = BP_LOCAL(uint32_t, PLANET_RECORD_AT);
    uint16_t y = (record >> Y_SHIFT) & Y_BITS, name = (uint16_t)(record >> NAME_SHIFT);
    x = (uint16_t)(x + (record & FIELD_BITS)); /* the planets are sorted by x */
    (&g_planet_xy_table)[n] = (uint32_t)y << 16 | x;
    (&g_planet_name_numbers)[n] = name;
    int16_t edge = (int16_t)(g_universe_size + MARGIN);
    if ((int16_t)x >= edge || (int16_t)y >= edge || name >= NAMES) return false;
  }
  CALL(read_block);
  if (block_type() != BLK_END) return false;
  CALL(close_read_file);
  return true;
}

static void make_design_table(uint16_t tables, uint16_t owner, uint16_t count)
{
  uint32_t table = CALL(heap_alloc, count * sizeof(struct ShipDesign), HEAP_DESIGNS);
  *designs_of(tables, owner) = table;
}
static void clear_design_table(uint16_t tables, uint16_t owner, uint16_t count)
{
  struct ShipDesign *designs = FAR_AT(struct ShipDesign, *designs_of(tables, owner));
  for (uint16_t n = 0; n < count; n++) {
    designs[n].flags |= DESIGN_FLAG_FREE;
    designs[n].seen_by_players = 0;
  }
}

/* A design of another player, from the history file. */
static void read_remembered_design(uint16_t tables, uint16_t owner, uint16_t count)
{
  if (*designs_of(tables, owner) == 0) {
    make_design_table(tables, owner, count);
    clear_design_table(tables, owner, count);
  }
  uint16_t player = g_current_player;
  g_current_player = player == NO_PLAYER ? owner : NO_PLAYER;
  CALL(read_design, ARG32(block_far()), ARG32(*designs_of(tables, owner)));
  g_current_player = player;
}
/* First the ship designs of all players and then those of starbases. The rows of the players tell how many there are of each. */
static void read_remembered_designs(void)
{
  enum { ONE_STARBASE_DESIGN = 1 << PLAYER_SB_COUNT_SHIFT };
  uint16_t owner = 0;
  while (block_type() == BLK_DESIGN) {
    while ((int16_t)owner < (int16_t)g_player_count && player_row(owner)->design_count == 0) owner++;
    if (owner == g_player_count) break;
    read_remembered_design(DS_SHIP_DESIGNS, owner, SHIP_DESIGNS_PER_PLAYER);
    player_row(owner)->design_count--;
    CALL(read_block);
  }
  owner = 0;
  while (block_type() == BLK_DESIGN) {
    while ((int16_t)owner < (int16_t)g_player_count && starbase_designs(owner) == 0) owner++;
    if (owner == g_player_count) break;
    read_remembered_design(DS_SB_DESIGNS, owner, STARBASE_DESIGNS_PER_PLAYER);
    player_row(owner)->fleet_and_sb_counts -= ONE_STARBASE_DESIGN;
    CALL(read_block);
  }
}

static struct ScoreRecord *score_of_year(uint16_t player, uint16_t n) { return FAR_AT(struct ScoreRecord, g_score_history[player]) + n; }

/* Put a score in the player's history, which is sorted by year. A year that is there already is replaced. When it is full the oldest year goes. */
static void keep_score(uint16_t player, uint32_t score_at)
{
  enum { HAS_YEAR = 1 << 15, MOST_YEARS = 101 };
  const struct ScoreRecord *score = FAR_AT(struct ScoreRecord, score_at);
  if (g_score_history[player] == 0) {
    uint32_t history = CALL(heap_alloc, MOST_YEARS * sizeof *score, HEAP_TABLES);
    g_score_history[player] = history;
    g_score_history_counts[player] = 0;
  }
  if (g_score_history[player] == 0) return;
  uint16_t year = (score->id_flags & HAS_YEAR) != 0 ? score->rank : g_current_turn;
  int16_t count = (int16_t)g_score_history_counts[player], n = 0;
  while (n < count && score_of_year(player, (uint16_t)n)->rank < year) n++;
  bool is_there = n < count && score_of_year(player, (uint16_t)n)->rank == year;
  if (n < MOST_YEARS && (is_there || n >= count)) {
    if (n == count) g_score_history_counts[player]++;
  } else if (count >= MOST_YEARS) {
    uint32_t oldest = g_score_history[player];
    if (n > 1) CALL(crt_far_memmove, ARG32(oldest), ARG32(further(oldest, sizeof *score)), (n - 1) * sizeof *score);
    if (n > 0) n--;
  } else {
    uint32_t place = further(g_score_history[player], (uint16_t)(n * sizeof *score));
    CALL(crt_far_memmove, ARG32(further(place, sizeof *score)), ARG32(place), (count - n) * sizeof *score);
    g_score_history_counts[player]++;
  }
  struct ScoreRecord *kept = score_of_year(player, (uint16_t)n);
  *kept = *score;
  kept->rank = year;
  kept->id_flags |= HAS_YEAR;
}

/* The notes of a computer player, in as many blocks as it takes. */
static bool read_notes(void)
{
  enum { NOTES_SIZE = 8096 };
  if (block_type() != BLK_NOTES) return true;
  if (NEAR_AT(uint32_ua, DS_NOTES) == 0) {
    uint32_t notes = CALL(heap_alloc, NOTES_SIZE, HEAP_TABLES);
    NEAR_AT(uint32_ua, DS_NOTES) = notes;
    if (notes == 0) return false;
  }
  for (uint32_t at = NEAR_AT(uint32_ua, DS_NOTES); block_type() == BLK_NOTES;) {
    uint16_t size = block_size();
    CALL(crt_far_memmove, ARG32(at), ARG32(block_far()), size);
    at = further(at, size);
    CALL(read_block);
  }
  return true;
}

static bool make_map_object_table(void)
{
  uint16_t size = (uint16_t)(g_map_object_capacity * sizeof(struct MapObject));
  set_map_objects(CALL(heap_alloc, size, HEAP_MAP_OBJECTS));
  if (map_objects() == 0) return false;
  memset(LIN(map_objects()), 0, size);
  return true;
}

static bool read_remembered_objects(void)
{
  enum { SPARE = 10, MOST_OBJECTS = 4050 };
  if (block_type() != BLK_MAP_OBJECT) return true;
  g_map_object_count = block_word(0);
  g_map_object_capacity = (uint16_t)(g_map_object_count + SPARE);
  if ((int16_t)g_map_object_capacity > MOST_OBJECTS) g_map_object_capacity = MOST_OBJECTS;
  if (!make_map_object_table()) return false;
  CALL(read_block);
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_map_object_count; n++) {
    if (block_type() != BLK_MAP_OBJECT) return false;
    memcpy(LIN(object_far(n)), LINN(DS_BLOCK_DATA), block_size());
    CALL(read_block);
  }
  return true;
}

/* The planet was the player's own; whether it still is the turn file tells. */
static void forget_ownership(struct Planet *planet)
{
  planet->owner = OWNER_NONE;
  planet->info_level = WELL_KNOWN;
}

/* The history file: all that the player knew about the universe before this turn. */
static bool read_history(struct Loading *load)
{
  enum { MOST_PLANETS = 1000 };
  CALL(read_block);
  if (block_type() != BLK_HISTORY) return false;
  load->known_planets = block_word(0);
  load->planet_room = (uint16_t)(load->known_planets + block_word(1));
  if ((int16_t)load->planet_room > MOST_PLANETS) load->planet_room = MOST_PLANETS;
  uint16_t room = (int16_t)load->planet_room >= 1 ? load->planet_room : 1;
  set_planets(CALL(heap_alloc, room * sizeof(struct Planet), HEAP_PLANETS));
  CALL(read_block);
  for (uint16_t n = 0; (int16_t)n < (int16_t)load->known_planets; n++) {
    uint32_t planet = planet_far(n);
    if (block_type() != BLK_PLANET || CALL16(read_planet, load->player, ARG32(planet), 1, 0) == 0) return false;
    if (FAR_AT(struct Planet, planet)->owner == load->player) forget_ownership(FAR_AT(struct Planet, planet));
    CALL(read_block);
  }
  if (block_type() == BLK_MESSAGE_FILTER) {
    if (block_size() > g_message_filter_size) return false;
    memcpy(LINN(DS_MESSAGE_FILTER), LINN(DS_BLOCK_DATA), block_size());
    CALL(read_block);
  }
  while (block_type() == BLK_PLAYER) {
    uint16_t other = (uint16_t)(int8_t)block_byte(0);
    CALL(read_player, row_of(other), DS_BLOCK_DATA);
    player_row(other)->planet_count = 0;
    player_row(other)->fleet_and_sb_counts &= (uint16_t)~PLAYER_FLEET_COUNT_MASK;
    CALL(read_block);
  }
  read_remembered_designs();
  while (block_type() == BLK_SCORE) {
    keep_score(block_word(0) & SCORE_ID_MASK, block_far());
    CALL(read_block);
  }
  return read_notes() && read_remembered_objects();
}

static void start_without_history(struct Loading *load)
{
  load->known_planets = 0;
  CALL(heap_free, ARG32(planets()), HEAP_PLANETS);
  set_planets(0);
  g_map_object_count = 0;
  CALL(heap_free, ARG32(map_objects()), HEAP_MAP_OBJECTS);
  set_map_objects(0);
}

/* Keep a piece of a battle recording. A recording does not go across two segments: when it does not fit in the rest of this one, a new one begins. */
static void keep_battle(void)
{
  enum { SEGMENT_SIZE = 65480, END_OF_SEGMENT = 0xffff };
  if (block_type() != BLK_BATTLE_MORE) {
    if (g_battles == 0) {
      uint32_t first = CALL(heap_alloc, SEGMENT_SIZE, HEAP_BATTLES);
      g_battles = first;
      g_battles_end = first;
    }
    uint32_t left = (uint32_t)SEGMENT_SIZE - FP_OFF(g_battles_end);
    if (left < NEAR_AT(struct BattleRecord, DS_BLOCK_DATA).size) {
      *FAR_AT(uint16_ua, g_battles_end) = END_OF_SEGMENT;
      uint32_t next = CALL(heap_alloc, SEGMENT_SIZE, HEAP_BATTLES);
      g_battles_end = next;
    }
  }
  CALL(crt_far_memmove, ARG32(g_battles_end), ARG32(block_far()), block_size());
  g_battles_end = further(g_battles_end, block_size());
}
static void read_battles(void)
{
  enum { END_OF_SEGMENT = 0xffff, FIRST_WITH_NEW_BATTLES = 2560 };
  CALL(read_block);
  while (block_type() == BLK_BATTLE || block_type() == BLK_BATTLE_MORE) {
    keep_battle();
    CALL(read_block);
  }
  if (g_battles_end == 0) return;
  *FAR_AT(uint16_ua, g_battles_end) = END_OF_SEGMENT;
  if ((g_file_version & VERSION_MASK) < FIRST_WITH_NEW_BATTLES) CALL(convert_old_battles);
}

/* The rows of the players; their counts say how many planets and fleets follow. */
static void read_players(const struct Loading *load)
{
  while (block_type() == BLK_PLAYER) {
    uint16_t player = (uint16_t)(int8_t)block_byte(0);
    CALL(read_player, row_of(player), DS_BLOCK_DATA);
    struct Player *row = player_row(player);
    g_planet_count = (uint16_t)(g_planet_count + row->planet_count);
    row->planet_count = 0;
    g_fleet_count = (uint16_t)(g_fleet_count + (row->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK));
    row->fleet_and_sb_counts &= (uint16_t)~PLAYER_FLEET_COUNT_MASK;
    CALL(read_block);
  }
  if (!load->is_host) {
    g_player_password = player_row(load->player)->password;
  } else if (block_type() == BLK_PASSWORD) {
    g_player_password = NEAR_AT(uint32_ua, DS_BLOCK_DATA);
    CALL(read_block);
  } else {
    g_player_password = 0;
  }
}

/* The production queue of a planet. The one it had is used again when it is large enough. */
static void read_queue(uint32_t planet_at)
{
  enum { SPARE = 2 };
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  uint16_t count = (uint16_t)(block_size() / sizeof(struct ProdItem));
  if (planet->queue != 0 && FAR_AT(struct ListHeader, planet->queue)->capacity <= count) {
    CALL(typed_array_free, ARG32(planet->queue));
    planet->queue = 0;
  }
  if (planet->queue == 0) planet->queue = CALL(typed_array_alloc, sizeof(struct ProdItem), count + SPARE, HEAP_LISTS);
  CALL(crt_far_memmove, ARG32(planet->queue + sizeof(struct ListHeader)), ARG32(block_far()), block_size());
  FAR_AT(struct ListHeader, planet->queue)->count = (uint8_t)count;
  CALL(read_block);
}

/* The place in the table for the planet of the block, from planet number n on: the table is sorted by id. known tells whether the planet was there. */
static uint16_t find_planet_place(struct Loading *load, uint16_t n, uint16_t *known)
{
  enum { MORE_ROOM = 8, ID_BITS = 11 };
  int16_t id = (int16_t)((int16_t)(block_word(0) << (16 - ID_BITS)) >> (16 - ID_BITS));
  while ((int16_t)load->known_planets > (int16_t)n && id > (int16_t)FAR_AT(struct Planet, planet_far(n))->id) n++;
  *known = (int16_t)load->known_planets > (int16_t)n && id == (int16_t)FAR_AT(struct Planet, planet_far(n))->id;
  if (*known != 0) return n;
  if (load->known_planets == load->planet_room) {
    load->planet_room += MORE_ROOM;
    set_planets(CALL(heap_realloc, ARG32(planets()), load->planet_room * sizeof(struct Planet), HEAP_PLANETS));
  }
  if ((int16_t)load->known_planets > (int16_t)n)
    CALL(crt_far_memmove, ARG32(planet_far((uint16_t)(n + 1))), ARG32(planet_far(n)), (load->known_planets - n) * sizeof(struct Planet));
  load->known_planets++;
  return n;
}
static bool read_planets(struct Loading *load)
{
  if (planets() == 0) {
    load->planet_room = (int16_t)g_planet_count >= 1 ? g_planet_count : 1;
    set_planets(CALL(heap_alloc, load->planet_room * sizeof(struct Planet), HEAP_PLANETS));
  }
  uint16_t place = 0;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_planet_count; n++) {
    uint16_t known = 0;
    if (load->known_planets != 0) place = find_planet_place(load, place, &known);
    else place = n;
    uint32_t planet = planet_far(place);
    if (CALL16(read_planet, load->player, ARG32(planet), 0, known) == 0) return false;
    if (FAR_AT(struct Planet, planet)->owner != OWNER_NONE) player_row(FAR_AT(struct Planet, planet)->owner)->planet_count++;
    CALL(read_block);
    if (block_type() == BLK_PROD_QUEUE) read_queue(planet);
  }
  if (load->known_planets != 0) g_planet_count = load->known_planets;
  return true;
}

/* The designs of one player. read_design treats those of the current player and, for the host, each player's as that player's own. */
static bool read_designs(uint16_t tables, uint16_t owner, int16_t count)
{
  uint16_t player = g_current_player;
  bool is_good = true;
  if (player == NO_PLAYER) g_current_player = owner;
  else if (player != owner) g_current_player = NO_PLAYER;
  for (int16_t n = 0; n < count && is_good; n++) {
    is_good = block_type() == BLK_DESIGN;
    if (!is_good) break;
    CALL(read_design, ARG32(block_far()), ARG32(*designs_of(tables, owner)));
    CALL(read_block);
  }
  g_current_player = player;
  return is_good;
}
/* The number of designs in a table. Those of a player who is out of the game are taken away, but not while the host makes turns. */
static uint16_t count_designs(uint16_t tables, uint16_t owner, uint16_t most)
{
  uint16_t count = 0;
  for (uint16_t n = 0; n < most; n++) {
    struct ShipDesign *design = FAR_AT(struct ShipDesign, *designs_of(tables, owner)) + n;
    if ((design->flags & DESIGN_FLAG_FREE) != 0) continue;
    if (owner == g_current_player || making_turns() || (player_row(owner)->turn_flags & PLAYER_TURN_OUT) == 0) count++;
    else design->flags |= DESIGN_FLAG_FREE;
  }
  return count;
}

static bool read_ship_designs(const struct Loading *load)
{
  for (uint16_t owner = 0; (int16_t)owner < (int16_t)g_player_count; owner++) {
    if (owner == load->player) {
      *designs_of(DS_SHIP_DESIGNS, owner) = ds_far(DS_DEFAULT_SHIP_DESIGNS);
      clear_design_table(DS_SHIP_DESIGNS, owner, SHIP_DESIGNS_PER_PLAYER);
    } else if ((player_row(owner)->status_flags & PLAYER_STATUS_BIT_0) == 0) {
      continue;
    } else if (*designs_of(DS_SHIP_DESIGNS, owner) == 0) {
      make_design_table(DS_SHIP_DESIGNS, owner, SHIP_DESIGNS_PER_PLAYER);
      clear_design_table(DS_SHIP_DESIGNS, owner, SHIP_DESIGNS_PER_PLAYER);
    }
    if (!read_designs(DS_SHIP_DESIGNS, owner, (int8_t)player_row(owner)->design_count)) return false;
  }
  for (uint16_t owner = 0; (int16_t)owner < (int16_t)g_player_count; owner++) {
    player_row(owner)->design_count = 0;
    if (*designs_of(DS_SHIP_DESIGNS, owner) != 0) player_row(owner)->design_count = (uint8_t)count_designs(DS_SHIP_DESIGNS, owner, SHIP_DESIGNS_PER_PLAYER);
  }
  return true;
}
static bool read_starbase_designs(void)
{
  for (uint16_t owner = 0; (int16_t)owner < (int16_t)g_player_count; owner++) {
    if ((player_row(owner)->status_flags & PLAYER_STATUS_BIT_0) == 0) continue;
    if (*designs_of(DS_SB_DESIGNS, owner) == 0) {
      make_design_table(DS_SB_DESIGNS, owner, STARBASE_DESIGNS_PER_PLAYER);
      clear_design_table(DS_SB_DESIGNS, owner, STARBASE_DESIGNS_PER_PLAYER);
    }
    if (!read_designs(DS_SB_DESIGNS, owner, starbase_designs(owner))) return false;
  }
  for (uint16_t owner = 0; (int16_t)owner < (int16_t)g_player_count; owner++) {
    uint16_t count = *designs_of(DS_SB_DESIGNS, owner) != 0 ? count_designs(DS_SB_DESIGNS, owner, STARBASE_DESIGNS_PER_PLAYER) : 0;
    struct Player *row = player_row(owner);
    row->fleet_and_sb_counts = (uint16_t)((row->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK) | count << PLAYER_SB_COUNT_SHIFT);
  }
  return true;
}
static bool read_fleets(void)
{
  uint16_t room = (int16_t)g_fleet_count >= 1 ? g_fleet_count : 1;
  uint32_t table = CALL(heap_alloc, room * sizeof(uint32_t), HEAP_TABLES);
  g_fleet_table = table;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count; n++) {
    uint32_t fleet = CALL(heap_alloc, sizeof(struct Fleet), HEAP_FLEETS);
    *FAR_AT(uint32_ua, further(g_fleet_table, (uint16_t)(n * sizeof(uint32_t)))) = fleet;
    if (CALL16(read_fleet, ARG32(fleet)) == 0) return false;
    count_fleet(FAR_AT(struct Fleet, fleet)->owner);
  }
  return true;
}

static void read_scores(void)
{
  if (g_score_table == 0) {
    uint16_t size = (uint16_t)(g_player_count * sizeof(struct ScoreRecord));
    uint32_t table = CALL(heap_alloc, size, HEAP_TABLES);
    g_score_table = table;
    memset(LIN(table), 0, size);
  }
  while (block_type() == BLK_SCORE) {
    uint16_t player = block_word(0) & SCORE_ID_MASK;
    uint32_t score = further(g_score_table, (uint16_t)(player * sizeof(struct ScoreRecord)));
    memcpy(LIN(score), LINN(DS_BLOCK_DATA), sizeof(struct ScoreRecord));
    keep_score(player, score);
    CALL(read_block);
  }
}

/* The place of the map object of the block, from number n on: the table is sorted by id. A new object gets an empty record there. */
static uint16_t find_object_place(uint16_t n)
{
  enum { MORE_ROOM = 8 };
  uint16_t id = block_word(0);
  while ((int16_t)n < (int16_t)g_map_object_count && FAR_AT(struct MapObject, object_far(n))->id_kind < id) n++;
  if ((int16_t)n < (int16_t)g_map_object_count && FAR_AT(struct MapObject, object_far(n))->id_kind == id) return n;
  if (g_map_object_capacity == g_map_object_count) {
    g_map_object_capacity += MORE_ROOM;
    set_map_objects(CALL(heap_realloc, ARG32(map_objects()), g_map_object_capacity * sizeof(struct MapObject), HEAP_MAP_OBJECTS));
  }
  if ((int16_t)n < (int16_t)g_map_object_count) {
    CALL(crt_far_memmove, ARG32(object_far((uint16_t)(n + 1))), ARG32(object_far(n)), (g_map_object_count - n) * sizeof(struct MapObject));
    memset(LIN(object_far(n)), 0, sizeof(struct MapObject));
  }
  g_map_object_count++;
  return n;
}
/* The map objects of the year. Those of the history file are thrown away first; only a count that was left without a table makes this merge. */
static bool read_map_objects(void)
{
  enum { LEAST_ROOM = 10 };
  if (map_objects() != 0) {
    CALL(heap_free, ARG32(map_objects()), HEAP_MAP_OBJECTS);
    set_map_objects(0);
    g_map_object_count = 0;
  }
  if (block_type() != BLK_MAP_OBJECT) {
    g_map_object_count = 0;
    g_map_object_capacity = LEAST_ROOM;
    set_map_objects(CALL(heap_alloc, LEAST_ROOM * sizeof(struct MapObject), HEAP_MAP_OBJECTS));
    return true;
  }
  bool merges = (int16_t)g_map_object_count > 0;
  uint16_t total = block_word(0);
  g_map_object_capacity = (int16_t)total >= LEAST_ROOM ? total : LEAST_ROOM;
  if (!make_map_object_table()) return false;
  CALL(read_block);
  uint16_t place = 0;
  for (uint16_t n = 0; (int16_t)n < (int16_t)total; n++, place++) {
    if (merges) place = find_object_place(place);
    else g_map_object_count++;
    struct MapObject *object = FAR_AT(struct MapObject, object_far(place));
    memcpy(object, LINN(DS_BLOCK_DATA), block_size());
    object->turn = g_current_turn;
    CALL(read_block);
  }
  return true;
}

static void read_battle_plans(void)
{
  enum { OWNER_MASK = 15 };
  uint16_t player = g_current_player;
  while (block_type() == BLK_BATTLE_PLAN) {
    uint16_t owner = block_byte(0) & OWNER_MASK;
    g_current_player = owner;
    if (*designs_of(DS_BATTLE_PLAN_PTRS, owner) == 0) {
      uint32_t table = CALL(heap_alloc, BATTLE_PLANS_PER_PLAYER * sizeof(struct BattlePlan), HEAP_DESIGNS);
      *designs_of(DS_BATTLE_PLAN_PTRS, owner) = table;
    }
    uint16_t number = g_battle_plan_counts[owner];
    uint32_t plan = further(*designs_of(DS_BATTLE_PLAN_PTRS, owner), (uint16_t)(number * sizeof(struct BattlePlan)));
    CALL(read_battle_plan, ARG32(block_far()), ARG32(plan), number);
    g_battle_plan_counts[owner]++;
    CALL(read_block);
  }
  g_current_player = player;
}

/* Everything of one year. What went wrong in it: nothing, an error to be shown, or one that needs no message any more. */
enum YearResult { YEAR_READ, YEAR_IS_BAD, YEAR_GIVEN_UP };
static enum YearResult read_year(struct Loading *load)
{
  load->years++;
  g_planet_count = 0;
  g_fleet_count = 0;
  read_battles();
  read_players(load);
  if (CALL16(ask_password) == 0) return YEAR_GIVEN_UP;
  CALL(load_player_messages);
  CALL(heap_reset, HEAP_FLEETS);
  CALL(heap_reset, HEAP_LISTS);
  CALL(heap_free, ARG32(g_fleet_table), HEAP_TABLES);
  g_fleet_table = 0;
  if (!read_planets(load) || !read_ship_designs(load)) return YEAR_IS_BAD;
  if (!read_fleets()) return YEAR_GIVEN_UP;
  if (!read_starbase_designs()) return YEAR_IS_BAD;
  read_scores();
  if (!read_map_objects()) return YEAR_GIVEN_UP;
  if (block_type() == BLK_IGNORED_22) CALL(read_block);
  read_battle_plans();
  return block_type() == BLK_END ? YEAR_READ : YEAR_IS_BAD;
}

/* Whether another year follows in the file. Then what the player owned is made ready for it. */
static bool begin_next_year(struct Loading *load)
{
  enum { DATA_BEHIND_THE_END = 550 };
  uint32_t position = CALL(crt_tell, g_read_file_handle);
  if (position == CALL(crt_filelength, g_read_file_handle)) return false;
  CALL(read_block);
  if (block_type() != BLK_FILE_HEADER) {
    CALL(show_message, DATA_BEHIND_THE_END, SHOWN_AS_ERROR);
    return false;
  }
  g_current_turn = NEAR_AT(struct FileHeader, DS_BLOCK_DATA).turn;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    struct Player *row = player_row(player);
    row->design_count = 0;
    row->fleet_and_sb_counts = 0;
    row->planet_count = 0;
    g_battle_plan_counts[player] = 0;
  }
  for (uint32_t at = planets(), end = planet_far(g_planet_count); FP_OFF(at) < FP_OFF(end); at = further(at, sizeof(struct Planet))) {
    struct Planet *planet = FAR_AT(struct Planet, at);
    if (planet->owner != load->player) continue;
    forget_ownership(planet);
    if (planet->queue == 0) continue;
    CALL(typed_array_free, ARG32(planet->queue));
    planet->queue = 0;
  }
  load->known_planets = g_planet_count;
  return true;
}

static bool is_computer(uint16_t player) { return (player_row(player)->status_flags & PLAYER_STATUS_COMPUTER) != 0; }

static void tell_years(const struct Loading *load)
{
  enum { YEARS_READ = 529, SHOWN_AS_NOTE = MB_ICONASTERISK };
  if (load->years <= 1 || is_computer(load->player)) return;
  uint16_t format = CALL16(string_by_number, YEARS_READ);
  print_int(ds_far(DS_TEXT_BUFFER), format, (uint16_t)load->years);
  MessageBox(GetFocus(), ds_far(DS_TEXT_BUFFER), ds_far(DS_TITLE), SHOWN_AS_NOTE);
}

/* A message for each packet on its way to a planet of the player that is too fast for the mass drivers there. */
static void warn_of_packets(uint16_t player)
{
  enum { TO_THE_END = 0, PACKET_TOO_FAST = 337, ABOUT_OBJECT = -6, TARGET_MASK = 1023 };
  for (uint32_t at = map_objects(), end = object_far(g_map_object_count); FP_OFF(at) < FP_OFF(end); at = further(at, sizeof(struct MapObject))) {
    const struct MapObject *object = FAR_AT(struct MapObject, at);
    uint8_t warp = (uint8_t)(object->packet_target >> 8);
    if (map_object_kind(object->owner_kind_bits) != MAPOBJ_KIND_PACKET || (warp & MAPOBJ_PACKET_WARP_MASK) == 0) continue;
    uint32_t planet = CALL(planet_by_id, object->packet_target & TARGET_MASK);
    if (planet == 0 || FAR_AT(struct Planet, planet)->owner != player) continue;
    int16_t caught = CALLS(planet_mass_driver_warp, ARG32(planet), bp_near(SECOND_WARP_AT));
    caught = (int16_t)(caught + BP_LOCAL(int16_t, SECOND_WARP_AT));
    if ((int16_t)MAPOBJ_PACKET_WARP(warp) > caught)
      CALL(add_player_message, TO_THE_END, PACKET_TOO_FAST, ABOUT_OBJECT, object->id_kind, FAR_AT(struct Planet, planet)->id);
  }
}

/* Whether all in the production queue will be done next year, and it is not just made of the items that are always there. */
static bool queue_runs_empty(uint32_t planet)
{
  enum { AUTO_ITEMS = 7 };
  uint32_t queue = FAR_AT(struct Planet, planet)->queue;
  bool runs_empty = false;
  for (uint16_t n = 0; n < FAR_AT(struct ListHeader, queue)->count; n++) {
    CALL(production_simulate_queue, ARG32(planet), ARG32(0), n, bp_near(QUEUE_OUT_AT), bp_near(QUEUE_YEARS_AT));
    int16_t years = BP_LOCAL(int16_t, QUEUE_YEARS_AT);
    if (years > 1) return false;
    uint32_t entry = PROD_QUEUE_ENTRY(queue, n);
    if (years == 1 && (prod_entry_class(entry) != PROD_CLASS_PLANET || prod_entry_item(entry) >= AUTO_ITEMS)) runs_empty = true;
  }
  return runs_empty;
}
static void tell_of_queues(uint16_t player)
{
  enum { TO_THE_END = 0, QUEUE_RUNS_EMPTY = 338, ORBITAL_FORT = 32 };
  for (uint32_t at = planets(), end = planet_far(g_planet_count); FP_OFF(at) < FP_OFF(end); at = further(at, sizeof(struct Planet))) {
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (planet->owner != player || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0 || planet->queue == 0) continue;
    uint32_t design = further(*designs_of(DS_SB_DESIGNS, player), (uint16_t)((planet->starbase & PLANET_STARBASE_DESIGN_MASK) * sizeof(struct ShipDesign)));
    if (FAR_AT(struct ShipDesign, design)->hull == ORBITAL_FORT) continue;
    if (queue_runs_empty(at)) CALL(add_player_message, TO_THE_END, QUEUE_RUNS_EMPTY, planet->id, planet->id, 0);
  }
}
static void tell_of_battles(void)
{
  enum { TO_THE_FRONT = 1, ONE_BATTLE = 339, ABOUT_BATTLES = -7 };
  int16_t battles = CALLS(count_battles);
  if (battles > 0) CALL(add_player_message, TO_THE_FRONT, ONE_BATTLE + (battles > 1), ABOUT_BATTLES, battles, 0);
}

/* The player's orders of an earlier sitting. */
static bool carry_out_saved_orders(uint16_t name, uint16_t extension)
{
  enum { TWO_POINTERS = 4 };
  if ((g_program_flags_c & FLAG_C_LEAVE_ORDERS) != 0) return true;
  push32(ds_far((uint16_t)(extension + 1)));
  push32(ds_far(name));
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(DSSTR_XSUF), MK_FP(rt_ss, rt_sp));
  drop_words(TWO_POINTERS);
  return CALL16(load_orders, DS_TEXT_BUFFER) != 0 && CALL16(replay_orders) != 0;
}

static void count_possessions(void)
{
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    player_row(player)->fleet_and_sb_counts &= (uint16_t)~PLAYER_FLEET_COUNT_MASK;
    player_row(player)->planet_count = 0;
  }
  for (uint32_t at = planets(), end = planet_far(g_planet_count); FP_OFF(at) < FP_OFF(end); at = further(at, sizeof(struct Planet))) {
    struct Planet *planet = FAR_AT(struct Planet, at);
    if (planet->owner == OWNER_NONE) planet->flags &= (uint8_t)~PLANET_FLAG_HAS_STARBASE;
    else player_row(planet->owner)->planet_count++;
  }
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) count_fleet(FAR_AT(struct Fleet, fleet_table_entry(n))->owner);
}

static uint32_t recent_file(uint16_t n)
{
  enum { PATH_ROOM = 256 };
  return further(g_recent_file_names, (uint16_t)(n * PATH_ROOM));
}
/* Put the file at the top of the list of recent files in the File menu, and write the list to the ini file. */
static void remember_file(uint16_t name, uint16_t extension)
{
  enum { RECENT_FILES = 9, DS_DOT = 1933, INI_FILE_NAME = 145, FILES_SECTION = 153, FILE_KEY = 155 };
  uint8_t *path = &BP_LOCAL(uint8_t, PATH_AT), *key = &BP_LOCAL(uint8_t, FILE_KEY_AT);
  strcpy((void *)path, LINN(name));
  strcat((void *)path, LINN(DS_DOT));
  strcat((void *)path, LINN(extension));
  if (CALL16(crt_far_stricmp, ARG32(bp_far(PATH_AT)), ARG32(recent_file(0))) == 0) return;
  uint16_t n = 1;
  while (n < RECENT_FILES - 1) {
    if (CALL16(crt_far_stricmp, ARG32(bp_far(PATH_AT)), ARG32(recent_file(n))) == 0) break;
    n++;
  }
  for (; n >= 1; n--) strcpy(LIN(recent_file(n)), LIN(recent_file((uint16_t)(n - 1))));
  strcpy(LIN(recent_file(0)), (void *)path);
  CALL(load_string_near, INI_FILE_NAME, bp_near(INI_NAME_AT));
  CALL(load_string_near, FILES_SECTION, bp_near(SECTION_AT));
  CALL(load_string_near, FILE_KEY, bp_near(FILE_KEY_AT));
  uint8_t *digit = key + strlen((void *)key) - 1;
  for (n = 0; n < RECENT_FILES; n++) {
    *digit = (uint8_t)('1' + n);
    strcpy((void *)path, LIN(recent_file(n)));
    WritePrivateProfileString(bp_far(SECTION_AT), bp_far(FILE_KEY_AT), bp_far(PATH_AT), bp_far(INI_NAME_AT));
  }
}

static bool is_letter(uint16_t at, uint8_t lower, uint8_t upper) { return NEAR_AT(uint8_t, at) == lower || NEAR_AT(uint8_t, at) == upper; }

/* load_game: load a game from its files: the universe, for a player the history, the turn file (or for the host the host's file) and the orders given
 * so far.
 * Tag: 14:0x0508 FUN_1068_0508, FAR CDECL (name: near pointer to the path without an extension, extension: near pointer, "hst" or "m" and the number of the
 * player); AX = 0 when that failed, and then no game is loaded.
 * An error while reading throws to the catch point set here, which is not put back at the end. */
DECOMP(14, 0x0508, load_game, FAR_CDECL)
uint16_t load_game(uint16_t name, uint16_t extension)
{
  enum { FROM_THE_START_AND_ALL_YEARS = 12288, DS_HST = 1922, HST_LENGTH = 3 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Loading load = {.player = NO_PLAYER, .is_host = is_letter(extension, 'h', 'H') && is_letter((uint16_t)(extension + 1), 's', 'S')};
  memmove(LINN(DS_GAME_FILE_NAME), LINN(name), strlen(LINN(name)) + 1);
  g_program_flags_f &= (uint8_t)~FLAG_F_FLEETS_LINKED;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(g_catch_buffer)) return give_up();
  if (CALL16(open_player_file, UNIVERSE_FILE, NO_PLAYER, OPEN_READ) == 0) return give_up();
  if (!read_universe()) return refuse_file(BAD_UNIVERSE);

  if (!load.is_host) load.player = (uint16_t)(CALL16(crt_atoi, extension + 1) - 1);
  CALL(clear_message_store);
  memset(LINN(DS_PLAYERS), 0, (uint16_t)(g_player_count * sizeof(struct Player)));
  CALL(heap_reset, HEAP_DESIGNS);
  uint16_t turns_running = g_computer_turns_running;
  g_computer_turns_running = 1; /* a history file that is missing is no error */
  g_current_player = load.player;
  bool has_history = false;
  if (load.player != NO_PLAYER && CALL16(open_player_file, HISTORY_FILE, load.player, OPEN_READ) != 0) {
    has_history = read_history(&load);
    CALL(close_read_file);
    if (!has_history) CALL(show_message, BAD_HISTORY, SHOWN_AS_ERROR);
  }
  if (!has_history) start_without_history(&load);
  g_computer_turns_running = turns_running;

  uint16_t kind = load.is_host ? HOST_FILE : TURN_FILE;
  CALL(note_write_protection, kind, load.player);
  if (CALL16(open_player_file, load.is_host ? kind : kind | FROM_THE_START_AND_ALL_YEARS, load.player, OPEN_READ) == 0) return give_up();
  if (load.player == NO_PLAYER)
    g_program_flags_c = with_bits(g_program_flags_c, FLAG_C_GAME_OVER, (NEAR_AT(struct FileHeader, DS_BLOCK_DATA).flags & FILE_GAME_OVER) != 0);
  do {
    enum YearResult result = read_year(&load);
    if (result == YEAR_IS_BAD) return refuse_file(BAD_GAME);
    if (result == YEAR_GIVEN_UP) return give_up();
  } while (begin_next_year(&load));
  CALL(close_read_file);
  tell_years(&load);

  if (CALL16(crt_strnicmp, extension, DS_HST, HST_LENGTH) != 0) {
    if (!is_computer(load.player)) {
      warn_of_packets(load.player);
      if ((g_game_flags & GAME_TUTORIAL) == 0) {
        tell_of_queues(load.player);
        tell_of_battles();
      }
    }
    if (!carry_out_saved_orders(name, extension)) return refuse_file(BAD_ORDERS);
    count_possessions();
  }
  g_current_player = load.player;
  if (load.player != NO_PLAYER && !is_computer(load.player) && g_recent_file_names != 0) remember_file(name, extension);
  FRAME_LEAVE();
  return 1;
}

/* ---- Saving before the game is closed -------------------------------------------------------------------------------------------------------- */

/* SAVETURNDLG: the dialog that asks whether to save the turn.
 * Tag: 14:0x2898 FUN_1068_2898, FAR PASCAL (dialog, message, wParam, lParam); AX = 1 for a message that it handled.
 * The result of the dialog is 1 to save, -1 to save and submit, 0 to do neither. */
DECOMP(14, 0x2898, SAVETURNDLG, FAR_PASCAL)
uint16_t SAVETURNDLG(uint16_t dialog, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { SAVE_BUTTON = 1065, SUBMIT_BUTTON = 1066, DO_NOT_SAVE_BUTTON = 1067, HELP_ON_SAVING = 1090, SAVE = 1, SAVE_AND_SUBMIT = -1 };
  (void)lParam;
  FRAME_ENTER(0);
  uint16_t handled = message == WM_INITDIALOG;
  if (message == WM_COMMAND) {
    handled = 1;
    if (wParam == SAVE_BUTTON) EndDialog(dialog, SAVE);
    else if (wParam == SUBMIT_BUTTON) EndDialog(dialog, SAVE_AND_SUBMIT);
    else if (wParam == DO_NOT_SAVE_BUTTON) EndDialog(dialog, 0);
    else if (wParam == ID_HELP) WinHelp(dialog, ds_far(g_help_file_name), HELP_CONTEXT, HELP_ON_SAVING);
    else handled = 0;
  }
  FRAME_LEAVE();
  return handled;
}

/* ask_to_save_turn: ask the player whether to save the orders and what is known of the universe, and do it.
 * Tag: 14:0x2908 FUN_1068_2908, FAR CDECL (); no result.
 * In a game with one player there is nothing to submit; it gets a dialog without that button. */
DECOMP(14, 0x2908, ask_to_save_turn, FAR_CDECL)
void ask_to_save_turn(void)
{
  enum { FRAME_SIZE = 6, SAVE_DIALOG = 1068, SAVE_DIALOG_SINGLE = 2025, SAVE_AND_SUBMIT = -1 };
  FRAME_ENTER_REGS(FRAME_SIZE, 1);
  uint32_t procedure = MakeProcInstance((uint32_t)FN_SAVETURNDLG, g_app_instance);
  int16_t answer = DialogBox(g_app_instance, (g_game_flags & GAME_ONE_PERSON) != 0 ? SAVE_DIALOG_SINGLE : SAVE_DIALOG, g_main_window, procedure);
  FreeProcInstance(procedure);
  if (answer != 0) {
    g_program_flags_a = with_bits(g_program_flags_a, FLAG_A_TURN_IN, answer == SAVE_AND_SUBMIT);
    CALL(save_orders, DS_GAME_FILE_NAME, g_current_player);
    CALL(write_history_file, g_current_player);
  }
  FRAME_LEAVE();
}

/* ---- Closing a game --------------------------------------------------------------------------------------------------------------------------- */

static void destroy_window(uint16_t window)
{
  if (window != 0) DestroyWindow(window);
}

/* What is selected goes into the settings, so that it can be selected again when the same game is opened. */
static void remember_selection(void)
{
  enum { DS_INI_GAME_ID = 9506, KIND_SHIFT = 5, KIND_BITS = 480 };
  if (g_selection_kind == 0) return;
  uint16_ua *options = &NEAR_AT(uint16_ua, DS_STARTUP_OPTIONS);
  *options = (uint16_t)((*options & ~KIND_BITS) | ((g_selection_kind << KIND_SHIFT) & KIND_BITS));
  g_ini_selection_id = g_selected_object_id;
  g_ini_player = g_current_player;
  NEAR_AT(uint32_ua, DS_INI_GAME_ID) = g_game_id;
}

/* Everything in the heaps is freed, and nothing may point there any more. */
static void forget_tables(void)
{
  enum { END_OF_BATTLES = 0xffff };
  CALL(heap_reset, HEAP_PLANETS);
  set_planets(0);
  g_planet_count = 0;
  CALL(heap_reset, HEAP_FLEETS);
  g_fleet_table = 0;
  g_fleet_count = 0;
  CALL(heap_reset, HEAP_MAP_OBJECTS);
  set_map_objects(0);
  g_score_table = 0;
  g_map_object_count = 0;
  g_map_object_capacity = 0;
  g_fleet_report_sorted = 0;
  g_planet_report_sorted = 0;
  g_battle_report_sorted = 0;
  g_other_fleet_report_sorted = 0;
  memset(g_score_history, 0, MAX_PLAYERS * sizeof(uint32_t));
  g_battles_of_turn = 0;
  g_battles = 0;
  g_battles_end = 0;
  g_program_flags_b &= (uint8_t)~(FLAG_B_COMPUTERS_DONE | FLAG_B_GOTO_VIEWS);
  g_program_flags_f &= (uint8_t)~FLAG_F_FLEETS_LINKED;
  CALL(heap_reset, HEAP_BATTLES);
  if (g_battle_heap != 0) *FAR_AT(uint16_ua, further(g_battle_heap, sizeof(struct HeapSeg) + sizeof(uint16_t))) = END_OF_BATTLES;
  CALL(heap_reset, HEAP_TABLES);
  CALL(heap_reset, HEAP_NAMES);
  CALL(heap_reset, HEAP_DESIGNS);
  CALL(heap_reset, HEAP_LISTS);
  CALL(heap_reset, HEAP_COMMENTS);
  memset(g_battle_plan_counts, 0, MAX_PLAYERS);
  memset(LINN(DS_BATTLE_PLAN_PTRS), 0, MAX_PLAYERS * sizeof(uint32_t));
  memset(LINN(DS_SB_DESIGNS), 0, MAX_PLAYERS * sizeof(uint32_t));
  memset(LINN(DS_SHIP_DESIGNS), 0, MAX_PLAYERS * sizeof(uint32_t));
}

static void forget_selection(void)
{
  enum { NOTHING = 0xffff };
  g_hwnd_active_mdi_child = 0;
  g_selection_mode = 0;
  g_selection_allowed_mask = 0;
  g_selected_fleet = NOTHING;
  g_selected_place_waypoint = NOTHING;
  g_selected_planet = NOTHING;
  g_selection_paths_drawn = 0;
  g_selection_kinds = 0;
  g_selection_kind = 0;
  g_selected_object_id = NOTHING;
  g_selected_object_xy = 0;
  g_current_planet_id = NOTHING;
  g_current_fleet_id = NOTHING;
  g_waypoint_table = 0;
  g_waypoint_table_segment = 0;
  g_current_planet_queue = 0;
  g_production_list_width = 0;
  g_amount_edit_width = 0;
  g_composition_list_width = 0;
  g_waypoint_list_width = 0;
  g_fleets_combo_width = 0;
  g_task_combo_width = 0;
  g_task_option_combo_width = 0;
  g_cargo_order_combo_width = 0;
}

/* close_game: forget the game that is loaded, after asking whether to save the turn, and close the windows that belong to it.
 * Tag: 14:0x2992 FUN_1068_2992, FAR CDECL (); no result. */
DECOMP(14, 0x2992, close_game, FAR_CDECL)
void close_game(void)
{
  /* lint: leaf-frame-ok the original has no BP frame, only PUSH DI, which push16 and drop_words stand for */
  enum { NO_ORDER = 0xffff };
  push16(rt_entry_di);
  if ((g_program_flags_b & FLAG_B_WRITING) != 0) CALL(store_edited_comment, 0);
  if (g_current_player != NO_PLAYER && g_unsaved_changes != 0) CALL(ask_to_save_turn);
  forget_tables();
  remember_selection();
  g_current_player = NO_PLAYER;
  g_last_order_at = NO_ORDER;
  g_order_log_length = 0;
  g_message_current_index = 0;
  g_ai_memory = 0;
  g_ai_memory_segment = 0;
  CALL(clear_message_store);
  g_player_password = 0;
  g_tick_stamp = 0;
  g_game_id = 0;
  g_player_count = 0;
  g_planet_count_in_game = 0;
  g_unsaved_changes = 0;
  g_current_turn = 0;
  NEAR_AT(struct GameHeader, DS_GAME_HEADER).game_name[0] = 0;
  g_program_flags_c &= (uint8_t)~FLAG_C_GAME_OVER;
  g_program_flags_b &= (uint8_t)~FLAG_B_WRITING;
  destroy_window(g_hwnd_modeless_dialog);
  destroy_window(g_report_window);
  if (g_hwnd_info_popup != 0) {
    DestroyWindow(g_hwnd_info_popup);
    g_hwnd_info_popup = 0;
  }
  forget_selection();
  drop_words(1);
}

/* is_serial_number: whether a number can be a serial number of the game.
 * Tag: 14:0x2bb4 FUN_1068_2bb4, FAR CDECL (number: 32 bits); AX = 1 or 0. A leaf.
 * It is five digits to the base of 36: the first tells the kind of copy, and the other four must make a number from 100 to 1500000. */
DECOMP(14, 0x2bb4, is_serial_number, FAR_CDECL)
uint16_t is_serial_number(uint32_t number)
{
  enum { FIRST_DIGIT_UNIT = 36 * 36 * 36 * 36, LOWEST = 100, HIGHEST = 1500000 };
  uint32_t kind = number / FIRST_DIGIT_UNIT, rest = number % FIRST_DIGIT_UNIT;
  if (rest < LOWEST || rest > HIGHEST) return 0;
  switch (kind) {
    case 2: case 4: case 6: case 7: case 8: case 9: case 10: case 11: case 12: case 15: case 18: case 22: return 1;
    default: return 0;
  }
}

/* ---- Files and their blocks ------------------------------------------------------------------------------------------------------------------- */

/* report_file_error: note what is wrong with a file and show it, unless the computer players are at work.
 * Tag: 14:0x2c60 FUN_1068_2c60, FAR CDECL (error: the number of the text); no result. */
DECOMP(14, 0x2c60, report_file_error, FAR_CDECL)
void report_file_error(uint16_t error)
{
  FRAME_ENTER(0);
  g_file_error = error;
  if (g_computer_turns_running == 0) CALL(show_message, error, SHOWN_AS_ERROR);
  FRAME_LEAVE();
}

/* note_write_protection: note whether a file of the game cannot be written.
 * Tag: 14:0x2c7c FUN_1068_2c7c, FAR CDECL (kind, player); no result. */
DECOMP(14, 0x2c7c, note_write_protection, FAR_CDECL)
void note_write_protection(uint16_t kind, uint16_t player)
{
  enum { FOR_WRITING = 2 };
  FRAME_ENTER(0);
  CALL(make_file_name, kind, player);
  bool is_protected = CALL16(crt_access, DS_TEXT_BUFFER, FOR_WRITING) != 0;
  g_program_flags_c = with_bits(g_program_flags_c, FLAG_C_WRITE_PROTECTED, is_protected);
  FRAME_LEAVE();
}

/* The flags of the game that can change from year to year are in the header of every file. */
static void take_game_flags(uint16_t file_flags)
{
  enum { FLAGS_SHIFT = 12, FLAGS_BITS = 14 };
  uint8_t *flags = &NEAR_AT(struct GameHeader, DS_GAME_HEADER).flags_81;
  *flags = (uint8_t)((*flags & ~FLAGS_BITS) | ((file_flags >> FLAGS_SHIFT) & FLAGS_BITS));
}

/* What open_player_file does with a file after looking at its header: use it, or refuse it without a word, or with an error (its number). */
enum { USE_FILE = 0, REFUSE_FILE = 0xffff };

static uint16_t check_header(struct FileHeader *header, uint16_t kind, uint16_t player, bool last_year)
{
  enum { OUT_OF_DATE = 28, HOST_FILE_IN_USE = 21,
         FLAGS_COMPARED = 7, GAME_FLAGS_SHIFT = 1, YES_OR_NO = MB_TASKMODAL | MB_ICONQUESTION | MB_YESNO, END_SIZE = 4 };
  if (player_of_file(header->player_salt) != (int16_t)player) return BAD_FILE;
  if (g_game_id == 0) return USE_FILE;
  if (header->game_id != g_game_id) return FROM_OTHER_GAME;
  if (kind == HISTORY_FILE) return USE_FILE;
  if (last_year && (header->flags & FILE_HAS_YEARS) != 0) {
    CALL(crt_lseek, g_read_file_handle, ARG32((uint32_t)-END_SIZE), FROM_END);
    CALL(read_block);
    if (block_type() != BLK_END && block_size() != sizeof(uint16_t)) return REFUSE_FILE;
    header->turn = block_word(0);
    take_game_flags(header->flags);
  }
  if (g_current_turn == 0 && header->turn != 0) {
    g_current_turn = header->turn;
    take_game_flags(header->flags);
    return USE_FILE;
  }
  if (header->turn != g_current_turn) return OUT_OF_DATE;
  if (kind == HOST_FILE && (g_program_flags_a & FLAG_A_HOSTING) == 0 && (header->flags & FILE_IN_USE) != 0)
    return CALL16(show_message, HOST_FILE_IN_USE, YES_OR_NO) == IDYES ? USE_FILE : REFUSE_FILE;
  if ((header->flags & FILE_TURNED_IN) == 0 && making_turns() && (g_program_flags_a & FLAG_A_ACCEPT_UNFINISHED) == 0) {
    g_program_flags_c |= FLAG_C_NOT_TURNED_IN;
    return REFUSE_FILE;
  }
  uint16_t game_flags = NEAR_AT(struct GameHeader, DS_GAME_HEADER).flags_81 >> GAME_FLAGS_SHIFT;
  if (kind == ORDERS_FILE && (g_game_flags & GAME_TUTORIAL) == 0 && (((header->flags >> FILE_GAME_FLAGS_SHIFT) ^ game_flags) & FLAGS_COMPARED) != 0)
    return FROM_OTHER_GAME;
  return USE_FILE;
}

/* open_player_file: open a file of the game, read its header and see whether it fits the game that is loaded.
 * Tag: 14:0x2caa FUN_1068_2caa, FAR CDECL (kind with LAST_YEAR or FROM_THE_START, player or -1, mode for OpenFile); AX = 1 when the file is open.
 * Before a game is loaded the turn is taken from the file. While the file is opened no error is shown at once; it is shown here. A file of version 2.82 is
 * too new and yet is said to be too old. */
DECOMP(14, 0x2caa, open_player_file, FAR_CDECL)
uint16_t open_player_file(uint16_t kind, uint16_t player, uint16_t mode)
{
  enum { FRAME = 46, CATCH_AT = -44, HEADER_AT = -26, ERROR_AT = -6 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t quiet = g_computer_turns_running, *error = &BP_LOCAL(uint16_t, ERROR_AT);
  bool last_year = (kind & LAST_YEAR) != 0, from_the_start = (kind & FROM_THE_START) != 0;
  *error = CANNOT_OPEN;
  g_program_flags_c &= (uint8_t)~FLAG_C_NOT_TURNED_IN;
  kind &= KIND_BITS;
  CALL(make_file_name, kind, player);
  uint16_t catcher = g_catch_buffer, verdict;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(g_catch_buffer)) {
    g_computer_turns_running = quiet;
    verdict = *error;
  } else {
    g_computer_turns_running = 1;
    CALL(open_file_to_read, DS_TEXT_BUFFER, mode);
    g_computer_turns_running = quiet;
    *error = BAD_FILE;
    CALL(read_block);
    verdict = header_error();
    if (verdict == 0) {
      struct FileHeader *header = &BP_LOCAL(struct FileHeader, HEADER_AT);
      *header = *file_header();
      verdict = check_header(header, kind, player, last_year);
      if (verdict == USE_FILE) {
        if (from_the_start) {
          CALL(crt_lseek, g_read_file_handle, ARG32(0), FROM_START);
          CALL(read_block);
        }
        g_catch_buffer = catcher;
        g_file_version = header->version;
        g_program_flags_c = with_bits(g_program_flags_c, FLAG_C_FROM_SHAREWARE, (header->flags & FILE_FROM_SHAREWARE) != 0);
        FRAME_LEAVE();
        return 1;
      }
    }
  }
  if (verdict != REFUSE_FILE) CALL(report_file_error, verdict);
  CALL(close_read_file);
  g_catch_buffer = catcher;
  FRAME_LEAVE();
  return 0;
}

/* has_newer_turn: whether the player's turn file is of a later year than the one that is loaded.
 * Tag: 14:0x2f40 FUN_1068_2f40, FAR CDECL (player); AX = 1 or 0.
 * Errors are not shown, and g_computer_turns_running stays set. */
DECOMP(14, 0x2f40, has_newer_turn, FAR_CDECL)
uint16_t has_newer_turn(uint16_t player)
{
  enum { FRAME = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t turn = g_current_turn, newer = 0;
  g_computer_turns_running = 1;
  g_current_turn = 0; /* so that open_player_file takes the turn from the file */
  if (CALL16(open_player_file, TURN_FILE | LAST_YEAR, player, OPEN_READ) != 0) {
    CALL(close_read_file);
    newer = g_current_turn > turn;
  }
  g_current_turn = turn;
  FRAME_LEAVE();
  return newer;
}

/* The computer bit in the first player record of a file. */
static uint16_t player_is_computer(uint16_t player)
{
  do CALL(read_block);
  while (block_type() != BLK_PLAYER && (int8_t)block_byte(0) != (int16_t)player);
  return (NEAR_AT(struct Player, DS_BLOCK_DATA).status_flags & PLAYER_STATUS_COMPUTER) != 0;
}

/* file_has_mark: look up a mark in a file of the game, without showing errors.
 * Tag: 14:0x2f88 FUN_1068_2f88, FAR CDECL (kind, player or -1, mark: 1 = in use, 2 = submitted, 4 = several years, 8 = the player is a computer player);
 * AX = 1 or 0.
 * A file that cannot be opened counts as in use. For mark 8 the original stops at the first player record, whoever it is of; it was to go on until the
 * right one. For any other mark the answer is a word of the frame that was never set. */
DECOMP(14, 0x2f88, file_has_mark, FAR_CDECL)
uint16_t file_has_mark(uint16_t kind, uint16_t player, uint16_t mark)
{
  enum { FRAME = 8, NEVER_SET_AT = -2, IN_USE = 1, SUBMITTED = 2, HAS_YEARS = 4, IS_COMPUTER = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t quiet = g_computer_turns_running, answer = 0;
  bool accepted = (g_program_flags_a & FLAG_A_HOSTING) != 0;
  if (kind == HOST_FILE) g_program_flags_a |= FLAG_A_HOSTING;
  g_computer_turns_running = 1;
  bool is_open = CALL16(open_player_file, kind, player, OPEN_READ) != 0;
  switch (mark) {
    case IN_USE: answer = !is_open || (file_header()->flags & FILE_IN_USE) != 0; break;
    case SUBMITTED: answer = is_open && (file_header()->flags & FILE_TURNED_IN) != 0; break;
    case HAS_YEARS: answer = is_open && (file_header()->flags & FILE_HAS_YEARS) != 0; break;
    case IS_COMPUTER: answer = is_open ? player_is_computer(player) : 0; break;
    default: answer = BP_LOCAL(uint16_t, NEVER_SET_AT); break;
  }
  if (is_open) CALL(close_read_file);
  if (kind == HOST_FILE) g_program_flags_a = with_bits(g_program_flags_a, FLAG_A_HOSTING, accepted);
  g_computer_turns_running = quiet;
  FRAME_LEAVE();
  return answer;
}

/* read_block: read the next block of the open file, its header to g_block_header_word and its body to DS_BLOCK_DATA, and decipher it.
 * Tag: 14:0x305a FUN_1068_305a, FAR CDECL (); no result. It has no frame.
 * The header of a file is not ciphered; it starts the cipher for the blocks behind it. */
DECOMP(14, 0x305a, read_block, FAR_CDECL)
void read_block(void)
{
  CALL(read_file, ARG32(ds_far(DS_BLOCK_HEADER)), sizeof(struct BlockHeader));
  if (block_size() != 0) CALL(read_file, ARG32(block_far()), block_size());
  if (block_type() == BLK_FILE_HEADER) {
    start_cipher_of_file();
  } else if (block_type() != BLK_END) {
    CALL(cipher_bytes, DS_BLOCK_DATA, block_size());
  }
}

/* is_bad_file_error: whether an error (g_file_error) says that a file is damaged, or that it is not the right one.
 * Tag: 14:0x30d8 FUN_1068_30d8, FAR CDECL (error); AX = 1 or 0. A leaf. */
DECOMP(14, 0x30d8, is_bad_file_error, FAR_CDECL)
uint16_t is_bad_file_error(uint16_t error)
{
  enum { OUT_OF_DATE = 28 };
  return error <= BAD_GAME || error == CANNOT_WRITE || error == OUT_OF_DATE || error == FROM_OTHER_GAME;
}

/* open_file_to_read: open a file, to read or to write; the other functions here work on it.
 * Tag: 14:0x3100 FUN_1068_3100, FAR CDECL (name: near pointer, mode: for OpenFile, with 16384 to show no error); no result: a failure throws.
 * While g_program_flags_b has bit 2, a file that is there but cannot be opened (another player may be using it) is tried again every half second for four
 * seconds. */
DECOMP(14, 0x3100, open_file_to_read, FAR_CDECL)
void open_file_to_read(uint16_t name, uint16_t mode)
{
  enum { FRAME = 146, INFO_AT = -146, ERROR_CODE_AT = INFO_AT + 2, SHOW_NO_ERROR = 16384, NOT_FOUND = 2, WAIT_AT_MOST = 4000, WAIT = 500 };
  FRAME_ENTER_REGS(FRAME, 1);
  bool quiet = (mode & SHOW_NO_ERROR) != 0;
  uint32_t until = 0;
  mode &= (uint16_t)~SHOW_NO_ERROR;
  for (;;) {
    g_read_file_handle = (uint16_t)OpenFile(ds_far(name), bp_far(INFO_AT), mode);
    if (g_read_file_handle != NO_FILE) break;
    bool give_up_now = (g_program_flags_b & FLAG_B_RETRY_OPEN) == 0 || BP_LOCAL(uint16_t, ERROR_CODE_AT) == NOT_FOUND;
    uint32_t now = give_up_now ? 0 : GetTickCount();
    if (!give_up_now && until == 0) until = now + WAIT_AT_MOST;
    if (give_up_now || now >= until) {
      if (!quiet) CALL(report_file_error, CANNOT_OPEN);
      CALL(crt_longjmp, g_catch_buffer, NO_FILE);
      break;
    }
    now += WAIT;
    while (GetTickCount() < now) {}
  }
  FRAME_LEAVE();
}

/* close_read_file: close the open file, if there is one.
 * Tag: 14:0x31c2 FUN_1068_31c2, FAR CDECL (); no result. */
DECOMP(14, 0x31c2, close_read_file, FAR_CDECL)
void close_read_file(void)
{
  /* lint: leaf-frame-ok the original has no frame and pushes nothing */
  if (g_read_file_handle == NO_FILE) return;
  _lclose((HFILE16)g_read_file_handle);
  g_read_file_handle = NO_FILE;
}

/* read_file: read from the open file, or from the file in memory (g_file_in_memory) while there is one.
 * Tag: 14:0x31da FUN_1068_31da, FAR CDECL (to: far pointer, size); no result: a file that is too short throws. */
DECOMP(14, 0x31da, read_file, FAR_CDECL)
void read_file(uint32_t to, uint16_t size)
{
  FRAME_ENTER_REGS(0, 2);
  if (size != 0 && g_file_in_memory != 0) {
    memmove(LIN(to), LIN(g_file_in_memory), size);
    g_file_in_memory = further(g_file_in_memory, size);
  } else if (size != 0 && _lread((HFILE16)g_read_file_handle, to, size) != size) {
    CALL(report_file_error, BAD_FILE);
    CALL(crt_longjmp, g_catch_buffer, NO_FILE);
  }
  FRAME_LEAVE();
}
