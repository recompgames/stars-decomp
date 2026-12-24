/* Decompiled code segment 14, reading and writing the game files (docs/FILE_FORMATS.md). The original's functions are 14:0x0000 to 14:0x71a4.
 * Proven equal to the original machine code by tests/scenarios/test_seg14.c. */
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

/* read_block puts the header of a block in g_block_header_word and its body at DS_BLOCK_DATA. */
enum {
  DS_BLOCK_DATA = 0x4db2, DS_GAME_FILE_NAME = 0x5764, DS_TEXT_BUFFER = 0x5866, DS_MESSAGE_FILTER = 0x5508, DS_NOTES = 0x1604 /* g_planet_flag_table */,
  DS_TITLE = 0x077b, SHOWN_AS_ERROR = MB_ICONHAND,
  NAME_SIZE = 32, /* the room for a name, with its 0 */
  VERSION_MASK = 4064, FORM_WITH_ALL = 7 /* ShipDesign.version, Fleet.version, Planet.info_level: everything is known */,
  WELL_KNOWN = 3 /* Planet.info_level from which its environment is known */
};
/* The heaps of the game (heap_alloc) that hold what comes out of the files. */
enum { HEAP_LISTS = 0, HEAP_NAMES = 1, HEAP_PLANETS = 3, HEAP_FLEETS = 5, HEAP_TABLES = 6, HEAP_DESIGNS = 7, HEAP_MAP_OBJECTS = 10, HEAP_BATTLES = 11 };
/* The files, for open_player_file. */
enum { UNIVERSE_FILE = 0, HOST_FILE = 2, TURN_FILE = 3, HISTORY_FILE = 4, OPEN_READ = 32 };
/* The errors shown when a file is not whole. */
enum { BAD_UNIVERSE = 0, BAD_ORDERS = 1, BAD_HISTORY = 2, BAD_GAME = 3 };

static uint16_t block_type(void) { return BLOCK_TYPE(g_block_header_word); }
static uint16_t block_size(void) { return BLOCK_SIZE(g_block_header_word); }
static uint16_t block_word(uint16_t n) { return NEAR_AT(uint16_ua, DS_BLOCK_DATA + n * sizeof(uint16_t)); }
static uint16_t block_byte(uint16_t n) { return NEAR_AT(uint8_t, DS_BLOCK_DATA + n); }
static uint32_t block_far(void) { return ds_far(DS_BLOCK_DATA); }
static uint32_t planets(void) { return MK_FP(g_planet_table_segment_maybe, g_planet_table); }
static void set_planets(uint32_t table)
{
  g_planet_table = FP_OFF(table);
  g_planet_table_segment_maybe = FP_SEG(table);
}
static uint32_t map_objects(void) { return MK_FP(g_map_objects_segment_maybe, g_map_objects); }
static void set_map_objects(uint32_t table)
{
  g_map_objects = FP_OFF(table);
  g_map_objects_segment_maybe = FP_SEG(table);
}
/* The far pointer `bytes` further on: only the offset changes. */
static uint32_t further(uint32_t at, uint16_t bytes) { return MK_FP(FP_SEG(at), (uint16_t)(FP_OFF(at) + bytes)); }
static uint8_t with_bits(uint8_t flags, uint8_t mask, bool set) { return (uint8_t)(set ? flags | mask : flags & ~mask); }

/* ---- One record ------------------------------------------------------------------------------------------------------------------------------ */

#pragma pack(push, 1)
/* A design in a file, up to its name: a byte with the length of the packed text, or 0 and then the plain text. */
struct DesignHead { uint8_t version, flags, hull, picture; uint16_t mass_or_strength; uint8_t slot_count; };
struct FullDesign { struct DesignHead head; uint16_t turn_designed; uint32_t total_built, total_remaining; struct DesignSlot slots[]; };
/* A BattleStep, followed by its hits, as file versions before 2.80 have it. */
struct OldBattleStep { uint8_t stack, square, target, hit_count, round_and_moves; };
#pragma pack(pop)
_Static_assert(sizeof(struct DesignHead) == 7 && offsetof(struct FullDesign, slots) == 17, "14:0x0000");
_Static_assert(sizeof(struct OldBattleStep) == 5, "14:0x27d4");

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
  uint16_t picture = head->picture, first_picture = FAR_AT(struct ShipDesign, CALL(kind4000_400_record, design->hull))->picture;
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
  enum { FRAME = 4, SIZE_AT = -4, SHORT_RECORD = 8, FIRST_WITH_PLURAL = 1760, TURN_FLAGS_KEPT = 7, DS_CHARACTER_CLASSES = 6485, UPPER_CASE = 1 };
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
  player->turn_flags &= TURN_FLAGS_KEPT;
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
enum { SIZE_CODE = 3, SIZE_CODE_BITS = 2 };

/* The second word of a planet's record: the info level in the low 7 bits and then these. */
enum {
  FILE_INFO_LEVEL = 127, FILE_BIT_7 = 1 << 7, FILE_BIT_8 = 1 << 8, FILE_STARBASE = 1 << 9, FILE_WAS_TERRAFORMED = 1 << 10, FILE_INSTALLATIONS = 1 << 11,
  FILE_BIT_12 = 1 << 12, FILE_CARGO = 1 << 13, FILE_ROUTE = 1 << 14, FILE_UPDATED = 1 << 15
};
/* Bits of the planet that are only carried over, and other values in it. */
enum { PLANET_BIT_0 = 1, PLANET_BIT_2 = 4, INSTALLATIONS_BIT_22 = 1 << 22, NO_SCANNER = 0x1f000, STARBASE_FILE_BIT = 1 << 30 };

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
    planet->mineral_fraction_maybe[n] = (uint8_t)next_amount(codes & SIZE_CODE, at);
  }
  memcpy(planet->mineral_concentration_maybe, LINN(*at), sizeof planet->mineral_concentration_maybe);
  *at = (uint16_t)(*at + sizeof planet->mineral_concentration_maybe);
  if (!read_environment(planet->env_original, planet->env_current, at)) return false;
  if ((block_word(1) & FILE_WAS_TERRAFORMED) != 0 && !read_environment(planet->env_original, NULL, at)) return false;
  if (block_word(0) >> OWNER_SHIFT != NO_OWNER_IN_FILE) {
    planet->population_estimate_maybe = NEAR_AT(uint16_ua, *at);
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
  FAR_AT(struct WaypointListHdr, fleet->waypoints)->count = (uint8_t)fleet->waypoint_count;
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
enum { FRAME = 394, CATCH_AT = -66, PLANET_RECORD_AT = -8, PATH_AT = -362, FILE_KEY_AT = -394, INI_NAME_AT = -378, SECTION_AT = -96,
       QUEUE_YEARS_AT = -72, QUEUE_OUT_AT = -98, SECOND_WARP_AT = -104 };

static bool making_turns(void)
{
  enum { MAKING_TURNS = 2 };
  return (g_ui_flags_a_maybe & MAKING_TURNS) != 0;
}
static uint16_t row_of(uint16_t player) { return (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)); }
static uint32_ua *designs_of(uint16_t tables, uint16_t owner) { return &NEAR_AT(uint32_ua, tables + owner * sizeof(uint32_t)); }
static uint32_t planet_far(uint16_t n) { return further(planets(), (uint16_t)(n * sizeof(struct Planet))); }
static uint32_t object_far(uint16_t n) { return further(map_objects(), (uint16_t)(n * sizeof(struct MapObject))); }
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
    g_start_window_busy_maybe = 0;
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
  g_universe_max_coord_maybe = (uint16_t)(g_universe_size + 2 * MARGIN);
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
  if (planet->queue != 0 && FAR_AT(struct ProdQueueHdr, planet->queue)->capacity <= count) {
    CALL(typed_array_free, ARG32(planet->queue));
    planet->queue = 0;
  }
  if (planet->queue == 0) planet->queue = CALL(typed_array_alloc, sizeof(struct ProdItem), count + SPARE, HEAP_LISTS);
  CALL(crt_far_memmove, ARG32(planet->queue + sizeof(struct ProdQueueHdr)), ARG32(block_far()), block_size());
  FAR_AT(struct ProdQueueHdr, planet->queue)->count = (uint8_t)count;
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
  enum { OUT_OF_THE_GAME = 1 };
  uint16_t count = 0;
  for (uint16_t n = 0; n < most; n++) {
    struct ShipDesign *design = FAR_AT(struct ShipDesign, *designs_of(tables, owner)) + n;
    if ((design->flags & DESIGN_FLAG_FREE) != 0) continue;
    if (owner == g_current_player || making_turns() || (player_row(owner)->turn_flags & OUT_OF_THE_GAME) == 0) count++;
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

static void count_fleet(uint16_t owner)
{
  struct Player *row = player_row(owner);
  uint16_t counts = row->fleet_and_sb_counts;
  row->fleet_and_sb_counts = (uint16_t)((counts & ~PLAYER_FLEET_COUNT_MASK) | ((counts + 1) & PLAYER_FLEET_COUNT_MASK));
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
  uint32_t position = CALL(crt_tell, g_batch_file_handle_maybe);
  if (position == CALL(crt_filelength, g_batch_file_handle_maybe)) return false;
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
  for (uint16_t n = 0; n < FAR_AT(struct ProdQueueHdr, queue)->count; n++) {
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
  enum { ORDERS_ARE_LEFT_ALONE = 2, TWO_POINTERS = 4 };
  if ((g_ui_flags_c_maybe & ORDERS_ARE_LEFT_ALONE) != 0) return true;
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
  enum { NOT_SAVED = 4, FROM_THE_START_AND_ALL_YEARS = 12288, DS_HST = 1922, HST_LENGTH = 3, HOST_BIT_SHIFT = 11 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Loading load = {.player = NO_PLAYER, .is_host = is_letter(extension, 'h', 'H') && is_letter((uint16_t)(extension + 1), 's', 'S')};
  memmove(LINN(DS_GAME_FILE_NAME), LINN(name), strlen(LINN(name)) + 1);
  g_command_line_flags_maybe &= (uint8_t)~NOT_SAVED;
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
    g_ui_flags_c_maybe = with_bits(g_ui_flags_c_maybe, 1, (NEAR_AT(struct FileHeader, DS_BLOCK_DATA).flags >> HOST_BIT_SHIFT & 1) != 0);
  do {
    enum YearResult result = read_year(&load);
    if (result == YEAR_IS_BAD) return refuse_file(BAD_GAME);
    if (result == YEAR_GIVEN_UP) return give_up();
  } while (begin_next_year(&load));
  CALL(close_read_file);
  tell_years(&load);

  if (CALL16(crt_strnicmp, extension, DS_HST, HST_LENGTH) != 0) {
    enum { TUTORIAL_GAME = 8 };
    if (!is_computer(load.player)) {
      warn_of_packets(load.player);
      if ((g_game_flags & TUTORIAL_GAME) == 0) {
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
  enum { HELP_BUTTON = 118, SAVE_BUTTON = 1065, SUBMIT_BUTTON = 1066, DO_NOT_SAVE_BUTTON = 1067, HELP_ON_SAVING = 1090, ONE_TOPIC = 1, SAVE = 1, SAVE_AND_SUBMIT = -1 };
  (void)lParam;
  FRAME_ENTER(0);
  uint16_t handled = message == WM_INITDIALOG;
  if (message == WM_COMMAND) {
    handled = 1;
    if (wParam == SAVE_BUTTON) EndDialog(dialog, SAVE);
    else if (wParam == SUBMIT_BUTTON) EndDialog(dialog, SAVE_AND_SUBMIT);
    else if (wParam == DO_NOT_SAVE_BUTTON) EndDialog(dialog, 0);
    else if (wParam == HELP_BUTTON) WinHelp(dialog, ds_far(g_help_file_name), ONE_TOPIC, HELP_ON_SAVING);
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
  enum { FRAME_SIZE = 6, SINGLE_PLAYER = 4, SAVE_DIALOG = 1068, SAVE_DIALOG_SINGLE = 2025, SUBMITS = 16, SAVE_AND_SUBMIT = -1 };
  FRAME_ENTER_REGS(FRAME_SIZE, 1);
  uint32_t procedure = MakeProcInstance((uint32_t)FN_SAVETURNDLG, g_app_instance);
  int16_t answer = DialogBox(g_app_instance, (g_game_flags & SINGLE_PLAYER) != 0 ? SAVE_DIALOG_SINGLE : SAVE_DIALOG, g_main_window, procedure);
  FreeProcInstance(procedure);
  if (answer != 0) {
    g_ui_flags_a_maybe = with_bits(g_ui_flags_a_maybe, SUBMITS, answer == SAVE_AND_SUBMIT);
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
  enum { DS_STARTUP_OPTIONS = 9498, DS_INI_GAME_ID = 9506, KIND_SHIFT = 5, KIND_BITS = 480 };
  if (g_selection_kind_maybe == 0) return;
  uint16_ua *options = &NEAR_AT(uint16_ua, DS_STARTUP_OPTIONS);
  *options = (uint16_t)((*options & ~KIND_BITS) | ((g_selection_kind_maybe << KIND_SHIFT) & KIND_BITS));
  g_ini_selection_id = g_selected_object_id_maybe;
  g_ini_player_letter_maybe = g_current_player;
  NEAR_AT(uint32_ua, DS_INI_GAME_ID) = g_game_id;
}

/* Everything in the heaps is freed, and nothing may point there any more. */
static void forget_tables(void)
{
  enum { HEAP_COMMENTS = 8, FLAGS_A_KEPT = 255, FLAGS_B_KEPT = 235, DS_FLAGS_E_HIGH = 1941, FLAGS_E_HIGH_KEPT = 251, END_OF_BATTLES = 0xffff };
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
  g_ui_flags_b_maybe &= FLAGS_B_KEPT;
  NEAR_AT(uint8_t, DS_FLAGS_E_HIGH) &= FLAGS_E_HIGH_KEPT;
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
  g_hwnd_zoomable_window_maybe = 0;
  g_selection_mode = 0;
  g_selection_allowed_mask = 0;
  g_selected_fleet = NOTHING;
  g_selection_extra_maybe = NOTHING;
  g_selected_planet = NOTHING;
  g_selection_paths_drawn = 0;
  g_selection_kinds = 0;
  g_selection_kind_maybe = 0;
  g_selected_object_id_maybe = NOTHING;
  g_goto_place_xy_maybe = 0;
  g_cursor_planet_maybe = NOTHING;
  g_current_fleet_id = NOTHING;
  g_waypoint_table = 0;
  g_waypoint_table_segment_maybe = 0;
  g_list_data_ptr_maybe = 0;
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
  enum { EDITING_COMMENT = 1, NO_ORDER = 0xffff, FLAG_C_0 = 1, FLAG_B_0 = 1 };
  push16(rt_entry_di);
  if ((g_ui_flags_b_maybe & EDITING_COMMENT) != 0) CALL(store_edited_comment, 0);
  if (g_current_player != NO_PLAYER && g_unsaved_changes != 0) CALL(ask_to_save_turn);
  forget_tables();
  remember_selection();
  g_current_player = NO_PLAYER;
  g_last_order_at = NO_ORDER;
  g_order_log_length = 0;
  g_message_current_index = 0;
  g_planet_flag_table = 0;
  g_planet_flag_table_segment_maybe = 0;
  CALL(clear_message_store);
  g_player_password = 0;
  g_tick_stamp = 0;
  g_game_id = 0;
  g_player_count = 0;
  g_planet_count_in_game = 0;
  g_unsaved_changes = 0;
  g_current_turn = 0;
  NEAR_AT(struct GameHeader, DS_GAME_HEADER).game_name[0] = 0;
  g_ui_flags_c_maybe &= (uint8_t)~FLAG_C_0;
  g_ui_flags_b_maybe &= (uint8_t)~FLAG_B_0;
  destroy_window(g_hwnd_modeless_dialog);
  destroy_window(g_hwnd_dismissible_window_maybe);
  if (g_hwnd_popup_capture_maybe != 0) {
    DestroyWindow(g_hwnd_popup_capture_maybe);
    g_hwnd_popup_capture_maybe = 0;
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

enum { NO_FILE = 0xffff, ORDERS_FILE = 1, CREATE_FILE = 4114, BAD_FILE = 3, CANNOT_OPEN = 4, CANNOT_WRITE = 22 };
/* Or'ed to the kind of a file, for open_player_file. A turn file can hold several years; its end block tells the last one. */
enum { LAST_YEAR = 8192, FROM_THE_START = 4096, KIND_BITS = 255 };
/* FileHeader.flags. Game flags 9 to 11 go into the top three. */
enum { FILE_SUBMITTED_MARK = 256, FILE_IN_USE = 512, FILE_HAS_YEARS = 1024, FILE_BIT_12_SHIFT = 12, FILE_GAME_FLAGS_SHIFT = 13 };
enum { FROM_START = 0, FROM_END = 2 };

static struct FileHeader *file_header(void) { return &NEAR_AT(struct FileHeader, DS_BLOCK_DATA); }
static int16_t player_of_file(uint16_t salted) { return (int16_t)((int16_t)(salted << 11) >> 11); }

/* report_file_error: note what is wrong with a file and show it, unless the computer players are at work.
 * Tag: 14:0x2c60 FUN_1068_2c60, FAR CDECL (error: the number of the text); no result. */
DECOMP(14, 0x2c60, report_file_error, FAR_CDECL)
void report_file_error(uint16_t error)
{
  FRAME_ENTER(0);
  g_file_error_code_maybe = error;
  if (g_computer_turns_running == 0) CALL(show_message, error, SHOWN_AS_ERROR);
  FRAME_LEAVE();
}

/* note_write_protection: note whether a file of the game cannot be written.
 * Tag: 14:0x2c7c FUN_1068_2c7c, FAR CDECL (kind, player); no result. */
DECOMP(14, 0x2c7c, note_write_protection, FAR_CDECL)
void note_write_protection(uint16_t kind, uint16_t player)
{
  enum { FOR_WRITING = 2, WRITE_PROTECTED = 32 };
  FRAME_ENTER(0);
  CALL(make_file_name, kind, player);
  bool is_protected = CALL16(crt_access, DS_TEXT_BUFFER, FOR_WRITING) != 0;
  g_ui_flags_c_maybe = with_bits(g_ui_flags_c_maybe, WRITE_PROTECTED, is_protected);
  FRAME_LEAVE();
}

/* The flags of the game that can change from year to year are in the header of every file. */
static void take_game_flags(uint16_t file_flags)
{
  enum { FLAGS_SHIFT = 12, FLAGS_BITS = 14 };
  uint8_t *flags = &NEAR_AT(struct GameHeader, DS_GAME_HEADER).flags_81;
  *flags = (uint8_t)((*flags & ~FLAGS_BITS) | ((file_flags >> FLAGS_SHIFT) & FLAGS_BITS));
}

/* Whether the block just read is the header of a file that this version can read, else the error. */
enum { NOT_A_GAME_FILE = 13, FROM_OTHER_GAME = 29, FROM_NEWER_VERSION = 698, FROM_OLDER_VERSION = 1220 };
static uint16_t header_error(void)
{
  enum { MAJOR_SHIFT = 12, MAJOR = 2, OLDEST = 1568, NEWEST = 2624 };
  if (block_type() != BLK_FILE_HEADER) return NOT_A_GAME_FILE;
  uint16_t major = file_header()->version >> MAJOR_SHIFT, minor = file_header()->version & VERSION_MASK;
  if (major == MAJOR && minor >= OLDEST && minor < NEWEST) return 0;
  return major > MAJOR || (major == MAJOR && minor > NEWEST) ? FROM_NEWER_VERSION : FROM_OLDER_VERSION;
}

/* What open_player_file does with a file after looking at its header: use it, or refuse it without a word, or with an error (its number). */
enum { USE_FILE = 0, REFUSE_FILE = 0xffff };

static uint16_t check_header(struct FileHeader *header, uint16_t kind, uint16_t player, bool last_year)
{
  enum { OUT_OF_DATE = 28, HOST_FILE_IN_USE = 21, IN_USE_ACCEPTED = 8, ALSO_NOT_SUBMITTED = 4, NOT_SUBMITTED = 128, TUTORIAL_GAME = 8,
         FLAGS_COMPARED = 7, GAME_FLAGS_SHIFT = 1, YES_OR_NO = MB_TASKMODAL | MB_ICONQUESTION | MB_YESNO, END_SIZE = 4 };
  if (player_of_file(header->player_salt) != (int16_t)player) return BAD_FILE;
  if (g_game_id == 0) return USE_FILE;
  if (header->game_id != g_game_id) return FROM_OTHER_GAME;
  if (kind == HISTORY_FILE) return USE_FILE;
  if (last_year && (header->flags & FILE_HAS_YEARS) != 0) {
    CALL(crt_lseek, g_batch_file_handle_maybe, ARG32((uint32_t)-END_SIZE), FROM_END);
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
  if (kind == HOST_FILE && (g_ui_flags_a_maybe & IN_USE_ACCEPTED) == 0 && (header->flags & FILE_IN_USE) != 0)
    return CALL16(show_message, HOST_FILE_IN_USE, YES_OR_NO) == IDYES ? USE_FILE : REFUSE_FILE;
  if ((header->flags & FILE_SUBMITTED_MARK) == 0 && making_turns() && (g_ui_flags_a_maybe & ALSO_NOT_SUBMITTED) == 0) {
    g_ui_flags_c_maybe |= NOT_SUBMITTED;
    return REFUSE_FILE;
  }
  uint16_t game_flags = NEAR_AT(struct GameHeader, DS_GAME_HEADER).flags_81 >> GAME_FLAGS_SHIFT;
  if (kind == ORDERS_FILE && (g_game_flags & TUTORIAL_GAME) == 0 && (((header->flags >> FILE_GAME_FLAGS_SHIFT) ^ game_flags) & FLAGS_COMPARED) != 0)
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
  enum { FRAME = 46, CATCH_AT = -44, HEADER_AT = -26, ERROR_AT = -6, NOT_SUBMITTED = 128, SUBMITTED = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t quiet = g_computer_turns_running, *error = &BP_LOCAL(uint16_t, ERROR_AT);
  bool last_year = (kind & LAST_YEAR) != 0, from_the_start = (kind & FROM_THE_START) != 0;
  *error = CANNOT_OPEN;
  g_ui_flags_c_maybe &= (uint8_t)~NOT_SUBMITTED;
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
          CALL(crt_lseek, g_batch_file_handle_maybe, ARG32(0), FROM_START);
          CALL(read_block);
        }
        g_catch_buffer = catcher;
        g_file_version = header->version;
        g_ui_flags_c_maybe = with_bits(g_ui_flags_c_maybe, SUBMITTED, (header->flags >> FILE_BIT_12_SHIFT & 1) != 0);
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
  enum { FRAME = 8, NEVER_SET_AT = -2, IN_USE_ACCEPTED = 8, IN_USE = 1, SUBMITTED = 2, HAS_YEARS = 4, IS_COMPUTER = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t quiet = g_computer_turns_running, answer = 0;
  bool accepted = (g_ui_flags_a_maybe & IN_USE_ACCEPTED) != 0;
  if (kind == HOST_FILE) g_ui_flags_a_maybe |= IN_USE_ACCEPTED;
  g_computer_turns_running = 1;
  bool is_open = CALL16(open_player_file, kind, player, OPEN_READ) != 0;
  switch (mark) {
    case IN_USE: answer = !is_open || (file_header()->flags & FILE_IN_USE) != 0; break;
    case SUBMITTED: answer = is_open && (file_header()->flags & FILE_SUBMITTED_MARK) != 0; break;
    case HAS_YEARS: answer = is_open && (file_header()->flags & FILE_HAS_YEARS) != 0; break;
    case IS_COMPUTER: answer = is_open ? player_is_computer(player) : 0; break;
    default: answer = BP_LOCAL(uint16_t, NEVER_SET_AT); break;
  }
  if (is_open) CALL(close_read_file);
  if (kind == HOST_FILE) g_ui_flags_a_maybe = with_bits(g_ui_flags_a_maybe, IN_USE_ACCEPTED, accepted);
  g_computer_turns_running = quiet;
  FRAME_LEAVE();
  return answer;
}

/* The header of a file, at DS_BLOCK_DATA, starts the cipher for the blocks behind it. */
static void start_cipher_of_file(void)
{
  enum { SALT_SHIFT = 5 };
  const struct FileHeader *header = file_header();
  uint16_t salt = (uint16_t)((int16_t)header->player_salt >> SALT_SHIFT), mark = header->flags >> FILE_BIT_12_SHIFT & 1;
  CALL(start_cipher, ARG32(header->game_id), salt, header->turn, player_of_file(header->player_salt), mark);
}

/* read_block: read the next block of the open file, its header to g_block_header_word and its body to DS_BLOCK_DATA, and decipher it.
 * Tag: 14:0x305a FUN_1068_305a, FAR CDECL (); no result. It has no frame.
 * The header of a file is not ciphered; it starts the cipher for the blocks behind it. */
DECOMP(14, 0x305a, read_block, FAR_CDECL)
void read_block(void)
{
  enum { DS_BLOCK_HEADER = 10512 };
  CALL(read_file, ARG32(ds_far(DS_BLOCK_HEADER)), sizeof(struct BlockHeader));
  if (block_size() != 0) CALL(read_file, ARG32(block_far()), block_size());
  if (block_type() == BLK_FILE_HEADER) {
    start_cipher_of_file();
  } else if (block_type() != BLK_END) {
    CALL(cipher_bytes, DS_BLOCK_DATA, block_size());
  }
}

/* is_bad_file_error: whether an error (g_file_error_code_maybe) says that a file is damaged, or that it is not the right one.
 * Tag: 14:0x30d8 FUN_1068_30d8, FAR CDECL (error); AX = 1 or 0. A leaf. */
DECOMP(14, 0x30d8, is_bad_file_error, FAR_CDECL)
uint16_t is_bad_file_error(uint16_t error)
{
  enum { OUT_OF_DATE = 28 };
  return error <= BAD_GAME || error == CANNOT_WRITE || error == OUT_OF_DATE || error == FROM_OTHER_GAME;
}

/* open_file_to_read: open a file, to read or to write; the other functions here work on it.
 * Tag: 14:0x3100 FUN_1068_3100, FAR CDECL (name: near pointer, mode: for OpenFile, with 16384 to show no error); no result: a failure throws.
 * While g_ui_flags_b_maybe has bit 2, a file that is there but cannot be opened (another player may be using it) is tried again every half second for four
 * seconds. */
DECOMP(14, 0x3100, open_file_to_read, FAR_CDECL)
void open_file_to_read(uint16_t name, uint16_t mode)
{
  enum { FRAME = 146, INFO_AT = -146, ERROR_CODE_AT = INFO_AT + 2, SHOW_NO_ERROR = 16384, TRY_AGAIN = 2, NOT_FOUND = 2, WAIT_AT_MOST = 4000, WAIT = 500 };
  FRAME_ENTER_REGS(FRAME, 1);
  bool quiet = (mode & SHOW_NO_ERROR) != 0;
  uint32_t until = 0;
  mode &= (uint16_t)~SHOW_NO_ERROR;
  for (;;) {
    g_batch_file_handle_maybe = (uint16_t)OpenFile(ds_far(name), bp_far(INFO_AT), mode);
    if (g_batch_file_handle_maybe != NO_FILE) break;
    bool give_up_now = (g_ui_flags_b_maybe & TRY_AGAIN) == 0 || BP_LOCAL(uint16_t, ERROR_CODE_AT) == NOT_FOUND;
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
  if (g_batch_file_handle_maybe == NO_FILE) return;
  _lclose((HFILE16)g_batch_file_handle_maybe);
  g_batch_file_handle_maybe = NO_FILE;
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
  } else if (size != 0 && _lread((HFILE16)g_batch_file_handle_maybe, to, size) != size) {
    CALL(report_file_error, BAD_FILE);
    CALL(crt_longjmp, g_catch_buffer, NO_FILE);
  }
  FRAME_LEAVE();
}

/* ---- Writing one record ----------------------------------------------------------------------------------------------------------------------- */

/* A name as the files have it: packed behind a byte with its length, or plain behind a 0 when it is empty or cannot be packed. Answers the place behind.
 * The length is taken from `name` after the copy: 14:0x50d6 puts a plain name of 31 characters over the start of it, and then only one is written. */
static uint16_t put_name(uint32_t name, uint16_t at, int16_t size_at)
{
  uint16_t text = (uint16_t)(at + 1), *size = &BP_LOCAL(uint16_t, size_at);
  *size = NAME_SIZE - 1;
  if (*FAR_AT(uint8_t, name) != 0 && CALL16(pack_text, ARG32(name), ARG32(ds_far(text)), bp_near(size_at)) != 0) {
    NEAR_AT(uint8_t, at) = (uint8_t)*size;
    return (uint16_t)(text + *size);
  }
  memmove(LINN(text), LIN(name), strlen(LIN(name)) + 1);
  NEAR_AT(uint8_t, at) = 0;
  return (uint16_t)(text + strlen(LIN(name)) + 1);
}

/* An amount for a list that next_amount reads: nothing when it is not above 0, else a byte, a word or a long. Its size code goes into `codes`. */
static uint16_t put_amount(uint32_t amount, uint16_t n, uint16_t *codes, uint16_t at)
{
  enum { ONE_BYTE = 1, ONE_WORD = 2, ONE_LONG = 3 };
  if ((int32_t)amount <= 0) return at;
  uint16_t code = amount <= UINT8_MAX ? ONE_BYTE : amount <= UINT16_MAX ? ONE_WORD : ONE_LONG;
  *codes |= (uint16_t)(code << (SIZE_CODE_BITS * n));
  if (code == ONE_BYTE) NEAR_AT(uint8_t, at) = (uint8_t)amount;
  else if (code == ONE_WORD) NEAR_AT(uint16_ua, at) = (uint16_t)amount;
  else NEAR_AT(uint32_ua, at) = amount;
  return (uint16_t)(at + (1 << (code - 1)));
}
static uint16_t put_byte(uint8_t value, uint16_t at)
{
  NEAR_AT(uint8_t, at) = value;
  return (uint16_t)(at + sizeof value);
}
static uint16_t put_word(uint16_t value, uint16_t at)
{
  NEAR_AT(uint16_ua, at) = value;
  return (uint16_t)(at + sizeof value);
}
static uint16_t put_long(uint32_t value, uint16_t at)
{
  NEAR_AT(uint32_ua, at) = value;
  return (uint16_t)(at + sizeof value);
}

/* write_waypoints: write the waypoints of a fleet, each a block; one without a task is cut off behind its flags.
 * Tag: 14:0x3244 FUN_1068_3244, FAR CDECL (fleet: far pointer); no result. */
DECOMP(14, 0x3244, write_waypoints, FAR_CDECL)
void write_waypoints(uint32_t fleet_at)
{
  enum { FRAME = 4, SHORT_SIZE = offsetof(struct Waypoint, cargo_orders) };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint32_t waypoint = further(fleet->waypoints, sizeof(struct WaypointListHdr));
  for (uint16_t left = fleet->waypoint_count; left != 0; left--) {
    bool has_task = (FAR_AT(struct Waypoint, waypoint)->flags & WAYPOINT_TASK_MASK) != WAYPOINT_TASK_NONE;
    if (has_task) CALL(write_block, BLK_WAYPOINT_19, sizeof(struct Waypoint), ARG32(waypoint));
    else CALL(write_block, BLK_WAYPOINT_20, SHORT_SIZE, ARG32(waypoint));
    waypoint = further(waypoint, sizeof(struct Waypoint));
  }
  FRAME_LEAVE();
}

/* write_player: write the record of a player; read_player tells how it looks.
 * Tag: 14:0x32a0 FUN_1068_32a0, FAR CDECL (row: near pointer to a Player, buffer: near pointer to room for the record, or 0); no result.
 * All is told of a player who is out of the game. */
DECOMP(14, 0x32a0, write_player, FAR_CDECL)
void write_player(uint16_t row, uint16_t buffer)
{
  enum { FRAME = 270, BUFFER_AT = -270, SIZE_AT = -6, SHORT_RECORD = 8, OUT_OF_THE_GAME = 1, RELATIONS_AT = offsetof(struct Player, relations) };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Player *player = &NEAR_AT(struct Player, row);
  if (buffer == 0) buffer = bp_near(BUFFER_AT);
  if ((player->turn_flags & OUT_OF_THE_GAME) != 0) player->record_flags |= PLAYER_RECORD_LONG_MASK;
  CALL(crt_memmove, buffer, row, sizeof *player);
  uint16_t at = (uint16_t)(buffer + SHORT_RECORD);
  if ((player->record_flags & PLAYER_RECORD_LONG_MASK) == PLAYER_RECORD_LONG_MASK) {
    uint16_t count = MAX_PLAYERS;
    while (count > 0 && player->relations[count - 1] == 0) count--;
    at = put_byte((uint8_t)count, (uint16_t)(buffer + RELATIONS_AT));
    CALL(crt_memmove, at, row + RELATIONS_AT, count);
    at = (uint16_t)(at + count);
  }
  at = put_name(ds_far((uint16_t)(row + offsetof(struct Player, name))), at, SIZE_AT);
  at = put_name(ds_far((uint16_t)(row + offsetof(struct Player, plural_name))), at, SIZE_AT);
  CALL(write_block, BLK_PLAYER, at - buffer, ARG32(ds_far(buffer)));
  FRAME_LEAVE();
}

/* write_design: write the record of a design; read_design tells how it looks. A design of which not all is known goes by the name of its hull.
 * Tag: 14:0x342a FUN_1068_342a, FAR CDECL (design: far pointer, end: near pointer to a near pointer, or 0); no result.
 * With `end` the record is not written but put where that points, which then points behind it. */
DECOMP(14, 0x342a, write_design, FAR_CDECL)
void write_design(uint32_t design_at, uint16_t end)
{
  enum { FRAME = 178, RECORD_AT = -178, NAME_AT = -36, SIZE_AT = -4, NAME_OFFSET = offsetof(struct ShipDesign, name) };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  struct FullDesign *record = LINN(bp_near(RECORD_AT));
  uint16_t at = (uint16_t)(bp_near(RECORD_AT) + offsetof(struct DesignHead, slot_count)); /* the short form ends before the slot count */
  record->head = (struct DesignHead){design->version, design->flags, (uint8_t)design->hull, (uint8_t)design->picture, design->mass, design->slot_count};
  if (design->version == FORM_WITH_ALL) {
    uint16_t slots_size = (uint16_t)(design->slot_count * sizeof(struct DesignSlot));
    record->head.mass_or_strength = design->strength;
    record->turn_designed = design->turn_designed;
    record->total_built = design->total_built;
    record->total_remaining = design->total_remaining;
    at = (uint16_t)(bp_near(RECORD_AT) + offsetof(struct FullDesign, slots));
    CALL(crt_far_memmove, ARG32(ds_far(at)), ARG32(design_at + offsetof(struct ShipDesign, slots)), slots_size);
    at = (uint16_t)(at + slots_size);
  }
  uint32_t named = design->version == FORM_WITH_ALL ? design_at : CALL(kind4000_400_record, design->hull);
  strcpy(LINN(bp_near(NAME_AT)), LIN(further(named, NAME_OFFSET)));
  at = put_name(bp_far(NAME_AT), at, SIZE_AT);
  uint16_t size = (uint16_t)(at - bp_near(RECORD_AT));
  if (end != 0) {
    CALL(crt_memmove, NEAR_AT(uint16_ua, end), bp_near(RECORD_AT), size);
    NEAR_AT(uint16_ua, end) = (uint16_t)(NEAR_AT(uint16_ua, end) + size);
  } else {
    CALL(write_block, BLK_DESIGN, size, ARG32(bp_far(RECORD_AT)));
  }
  FRAME_LEAVE();
}

#pragma pack(push, 1)
/* The first two words of a planet's record: the id in the low 11 bits and the owner above it, and what the record has (FILE_*). */
struct PlanetHead { uint16_t id_and_owner, contents; };
#pragma pack(pop)

/* Minerals, environment and, of an owned planet, how many live there. */
static uint16_t put_survey(const struct Planet *planet, struct PlanetHead *head, uint16_t at)
{
  uint16_t codes_at = at, codes = 0;
  at++;
  for (uint16_t n = 0; n < MINERAL_COUNT; n++) at = put_amount(planet->mineral_fraction_maybe[n], n, &codes, at);
  NEAR_AT(uint8_t, codes_at) = (uint8_t)codes;
  for (uint16_t n = 0; n < sizeof planet->mineral_concentration_maybe; n++) at = put_byte(planet->mineral_concentration_maybe[n], at);
  for (uint16_t n = 0; n < sizeof planet->env_current; n++) at = put_byte(planet->env_current[n], at);
  if (memcmp(planet->env_current, planet->env_original, sizeof planet->env_current) != 0) {
    head->contents |= FILE_WAS_TERRAFORMED;
    for (uint16_t n = 0; n < sizeof planet->env_original; n++) at = put_byte(planet->env_original[n], at);
  }
  return planet->owner == OWNER_NONE ? at : put_word(planet->population_estimate_maybe, at);
}

/* The colonists are only told of a planet of which everything is known. Nothing is put when there is nothing. */
static uint16_t put_cargo(const struct Planet *planet, struct PlanetHead *head, uint16_t at)
{
  uint16_t codes = 0, end = (uint16_t)(at + 1);
  for (uint16_t n = 0; n <= CARGO_COLONISTS; n++)
    if (n != CARGO_COLONISTS || planet->info_level >= FORM_WITH_ALL) end = put_amount(planet->surface_cargo[n], n, &codes, end);
  NEAR_AT(uint8_t, at) = (uint8_t)codes;
  if (codes == 0) return at;
  head->contents |= FILE_CARGO;
  return end;
}

static bool has_installations(const struct Planet *planet)
{
  enum { MINES_AND_FACTORIES = 0xffffff00 };
  if (planet->owner != OWNER_NONE && ((planet->installations & UINT8_MAX) != 0 || (planet->installations_2 & PLANET_LEFTOVER_RESEARCH_ONLY) != 0)) return true;
  return (planet->installations & MINES_AND_FACTORIES) != 0 || (planet->installations_2 & PLANET_DEFENSES_MASK) != 0 ||
         (planet->installations_2 & NO_SCANNER) != NO_SCANNER;
}

/* What only the owner is told; see read_own_part. */
static uint16_t put_own_part(uint32_t planet_at, struct PlanetHead *head, uint16_t at)
{
  enum { INSTALLATIONS_SIZE = 8 };
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if ((planet->installations_2 & INSTALLATIONS_BIT_22) != 0) head->contents |= FILE_BIT_12;
  if (has_installations(planet)) {
    head->contents |= FILE_INSTALLATIONS;
    CALL(crt_far_memmove, ARG32(ds_far(at)), ARG32(planet_at + offsetof(struct Planet, installations)), INSTALLATIONS_SIZE);
    at = (uint16_t)(at + INSTALLATIONS_SIZE);
  }
  if (planet->owner == OWNER_NONE) return at;
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0) at = put_long(planet->starbase, at);
  if ((planet->route_target & PLANET_ROUTE_TARGET_MASK) != 0) at = put_word(planet->route_target, at);
  return at;
}

/* write_planet: write the record of a planet; read_planet tells how it looks.
 * Tag: 14:0x4926 FUN_1068_4926, FAR CDECL (planet: far pointer, type: BLK_PLANET for the reduced form, with_turn: for a history file, which tells of what
 * year it is); no result.
 * Of a planet of which little is known the reduced form is written, whatever the type. */
DECOMP(14, 0x4926, write_planet, FAR_CDECL)
void write_planet(uint32_t planet_at, uint16_t type, uint16_t with_turn)
{
  enum { FRAME = 98, RECORD_AT = -92, RECORD_ROOM = 80, ID_BITS = 11 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  struct PlanetHead *head = &BP_LOCAL(struct PlanetHead, RECORD_AT);
  memset(head, 0, RECORD_ROOM);
  uint16_t level = planet->info_level & FILE_INFO_LEVEL, start = bp_near(RECORD_AT), at = (uint16_t)(start + sizeof *head);
  if (type == BLK_PLANET && planet->info_level > WELL_KNOWN) level = with_turn != 0 ? WELL_KNOWN : WELL_KNOWN + 1;
  head->id_and_owner = (uint16_t)((planet->id & PLANET_ID_MASK) | planet->owner << ID_BITS);
  head->contents = level;
  if ((planet->flags & PLANET_BIT_0) != 0) head->contents |= FILE_BIT_8;
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0) head->contents |= FILE_STARBASE;
  if ((planet->flags & PLANET_BIT_2) != 0) head->contents |= FILE_BIT_7;
  if ((planet->flags & PLANET_FLAG_UPDATED) != 0) head->contents |= FILE_UPDATED;
  if ((planet->route_target & PLANET_ROUTE_TARGET_MASK) != 0) head->contents |= FILE_ROUTE;
  if (level > 1) at = put_survey(planet, head, at);
  if (level > WELL_KNOWN) at = put_cargo(planet, head, at);
  if (level > WELL_KNOWN && type != BLK_PLANET) {
    at = put_own_part(planet_at, head, at);
    CALL(write_block, BLK_PLANET_13, at - start, ARG32(bp_far(RECORD_AT)));
  } else {
    if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0) at = put_byte(planet->starbase & PLANET_STARBASE_DESIGN_MASK, at);
    if (with_turn != 0) at = put_word(planet->turn, at);
    CALL(write_block, BLK_PLANET, at - start, ARG32(bp_far(RECORD_AT)));
  }
  FRAME_LEAVE();
}

/* The mass of a fleet with its cargo, all that a scanner tells of it. */
static uint32_t fleet_mass(const struct Fleet *fleet)
{
  uint32_t mass = 0, designs = *designs_of(DS_SHIP_DESIGNS, fleet->owner);
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++)
    if (fleet_ships(fleet, n) > 0) mass += (uint32_t)fleet->ship_count[n] * FAR_AT(struct ShipDesign, further(designs, (uint16_t)(n * sizeof(struct ShipDesign))))->mass;
  for (uint16_t n = 0; n <= CARGO_COLONISTS; n++) mass += fleet->cargo[n];
  return mass;
}
/* The ships of each design, all in bytes or all in words, behind a mask of the designs. */
static uint16_t put_ship_counts(const struct Fleet *fleet, struct Fleet *record, uint16_t at)
{
  uint16_t mask = 0;
  bool in_bytes = true;
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
    if (fleet_ships(fleet, n) > 0) mask |= (uint16_t)(1 << n);
    if (fleet_ships(fleet, n) > UINT8_MAX) in_bytes = false;
  }
  record->flags = with_bits(record->flags, FLEET_FLAG_BYTE_COUNTS, in_bytes);
  at = put_word(mask, at);
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++)
    if (fleet_ships(fleet, n) > 0) at = in_bytes ? put_byte((uint8_t)fleet->ship_count[n], at) : put_word(fleet->ship_count[n], at);
  return at;
}
static uint16_t put_fleet_cargo(const struct Fleet *fleet, uint16_t at)
{
  uint16_t codes = 0, end = (uint16_t)(at + sizeof codes);
  for (uint16_t n = 0; n <= CARGO_FUEL; n++) {
    uint32_t amount = n == CARGO_FUEL ? fleet->fuel : fleet->cargo[n];
    if (n < CARGO_COLONISTS || fleet->version == FORM_WITH_ALL) end = put_amount(amount, n, &codes, end);
  }
  put_word(codes, at);
  return end;
}
static uint16_t put_damage(const struct Fleet *fleet, uint16_t at)
{
  uint16_t mask = 0;
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++)
    if (fleet->damage[n] != 0) mask |= (uint16_t)(1 << n);
  at = put_word(mask, at);
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++)
    if (fleet->damage[n] != 0) at = put_word(fleet->damage[n], at);
  return at;
}

/* write_fleet: write a fleet with its waypoints and its name; read_fleet tells how the record looks.
 * Tag: 14:0x4c86 FUN_1068_4c86, FAR CDECL (fleet: far pointer); no result.
 * Of a fleet of which not all is known only the ships, the marks of the turn, the mass and perhaps the minerals are written. */
DECOMP(14, 0x4c86, write_fleet, FAR_CDECL)
void write_fleet(uint32_t fleet_at)
{
  enum { FRAME = 158, RECORD_AT = -152, HEAD_SIZE = offsetof(struct Fleet, ship_count), WITH_CARGO = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint16_t start = bp_near(RECORD_AT);
  CALL(crt_far_memmove, ARG32(bp_far(RECORD_AT)), ARG32(fleet_at), HEAD_SIZE);
  uint16_t at = put_ship_counts(fleet, &NEAR_AT(struct Fleet, start), (uint16_t)(start + HEAD_SIZE));
  if (fleet->version >= WITH_CARGO) at = put_fleet_cargo(fleet, at);
  if (fleet->version < FORM_WITH_ALL) {
    at = put_long(fleet->state_flags, at);
    at = put_long(fleet_mass(fleet), at);
    CALL(write_block, BLK_FLEET_OLD, at - start, ARG32(bp_far(RECORD_AT)));
    FRAME_LEAVE();
    return;
  }
  at = put_damage(fleet, at);
  at = put_byte(fleet->battle_plan, at);
  at = put_byte((uint8_t)fleet->waypoint_count, at);
  CALL(write_block, BLK_FLEET, at - start, ARG32(bp_far(RECORD_AT)));
  CALL(write_waypoints, ARG32(fleet_at));
  if (fleet->name != 0) CALL(write_fleet_name, ARG32(fleet->name));
  FRAME_LEAVE();
}

/* write_fleet_name: write the name that a player gave to a fleet, if there is one.
 * Tag: 14:0x4fa2 FUN_1068_4fa2, FAR CDECL (name: far pointer, or 0); no result. */
DECOMP(14, 0x4fa2, write_fleet_name, FAR_CDECL)
void write_fleet_name(uint32_t name)
{
  enum { FRAME = 36, RECORD_AT = -36, SIZE_AT = -2 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (name != 0 && *FAR_AT(uint8_t, name) != 0) {
    uint16_t end = put_name(name, bp_near(RECORD_AT), SIZE_AT);
    CALL(write_block, BLK_FLEET_NAME, end - bp_near(RECORD_AT), ARG32(bp_far(RECORD_AT)));
  }
  FRAME_LEAVE();
}

/* write_battle_plan: write the record of a battle plan, or log it as an order.
 * Tag: 14:0x50d6 FUN_1068_50d6, FAR CDECL (plan: far pointer, as_order); no result. A deleted plan goes without its name. */
DECOMP(14, 0x50d6, write_battle_plan, FAR_CDECL)
void write_battle_plan(uint32_t plan_at, uint16_t as_order)
{
  enum { FRAME = 72, RECORD_AT = -72, NAME_AT = -36, SIZE_AT = -4, HEAD_SIZE = offsetof(struct BattlePlan, name), SHORT_SIZE = offsetof(struct BattlePlan, targets) };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t size = SHORT_SIZE;
  CALL(crt_far_memmove, ARG32(bp_far(RECORD_AT)), ARG32(plan_at), HEAD_SIZE);
  if ((FAR_AT(struct BattlePlan, plan_at)->flags & BATTLE_PLAN_FLAG_DELETED) == 0) {
    strcpy(LINN(bp_near(NAME_AT)), LIN(further(plan_at, HEAD_SIZE)));
    size = (uint16_t)(put_name(bp_far(NAME_AT), bp_near(RECORD_AT + HEAD_SIZE), SIZE_AT) - bp_near(RECORD_AT));
  }
  if (as_order != 0) CALL(log_order, LOG_BATTLE_PLAN, size, bp_near(RECORD_AT));
  else CALL(write_block, BLK_BATTLE_PLAN, size, ARG32(bp_far(RECORD_AT)));
  FRAME_LEAVE();
}

/* ---- What a player sees ----------------------------------------------------------------------------------------------------------------------- */

/* Fleets, planets and designs with this bit in their flags go into the file that is written next. */
enum { GOES_INTO_FILE = 1, DESIGN_KNOWN = 3 /* the least version of a design that was seen */ };

/* The owner of something that is seen: the player's record goes into the file as well, with the names only. */
static void show_names(struct Player *row)
{
  enum { NAMES_ONLY = 3 };
  row->status_flags |= PLAYER_STATUS_BIT_0;
  row->record_flags = (uint8_t)((row->record_flags & ~PLAYER_RECORD_LONG_MASK) | NAMES_ONLY);
}
static void show_player(uint16_t player)
{
  if ((player_row(player)->status_flags & PLAYER_STATUS_BIT_0) == 0) show_names(player_row(player));
}
/* Puts a starbase design into the file. Answers whether it was not in it yet. */
static bool show_starbase_design(uint16_t owner, struct ShipDesign *design)
{
  if ((design->flags & GOES_INTO_FILE) != 0) return false;
  design->flags |= GOES_INTO_FILE;
  player_row(owner)->fleet_and_sb_counts = (uint16_t)(player_row(owner)->fleet_and_sb_counts + (1 << PLAYER_SB_COUNT_SHIFT));
  return true;
}
static uint32_t design_far(uint16_t tables, uint16_t owner, uint16_t n) { return further(*designs_of(tables, owner), (uint16_t)(n * sizeof(struct ShipDesign))); }

/* show_fleet_to_player: put a fleet into the file that is written next, with the designs of its ships.
 * Tag: 14:0x5028 FUN_1068_5028, FAR CDECL (fleet: far pointer, level: how much the player learns, for Fleet.version); no result. A leaf. */
DECOMP(14, 0x5028, show_fleet_to_player, FAR_CDECL)
void show_fleet_to_player(uint32_t fleet_at, uint16_t level)
{
  enum { SEEN_THIS_TURN = 1 << 20 };
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  if ((fleet->flags & GOES_INTO_FILE) == 0) {
    fleet->flags |= GOES_INTO_FILE;
    fleet->version = 0;
    fleet->state_flags |= SEEN_THIS_TURN;
    count_fleet(fleet->owner);
    for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++)
      if (fleet->ship_count[n] != 0) FAR_AT(struct ShipDesign, design_far(DS_SHIP_DESIGNS, fleet->owner, n))->flags |= GOES_INTO_FILE;
  }
  if (fleet->version < level) fleet->version = (uint8_t)level;
}

/* show_planet_to_player: put a planet into the file that is written next, with its owner and, unless the level is 2, the design of its starbase.
 * Tag: 14:0x51cc FUN_1068_51cc, FAR CDECL (planet: far pointer, player: whose file it is, level: how much the player learns, for Planet.info_level); no
 * result. A leaf. */
DECOMP(14, 0x51cc, show_planet_to_player, FAR_CDECL)
void show_planet_to_player(uint32_t planet_at, uint16_t player, uint16_t level)
{
  enum { WITHOUT_STARBASE = 2 };
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if ((planet->flags & GOES_INTO_FILE) == 0) {
    planet->flags |= GOES_INTO_FILE;
    planet->info_level = 0;
    player_row(player)->planet_count++;
  }
  if (planet->info_level < level) planet->info_level = (uint8_t)level;
  if (planet->owner == OWNER_NONE) return;
  show_player(planet->owner);
  if (level == WITHOUT_STARBASE || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) return;
  struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(DS_SB_DESIGNS, planet->owner, planet->starbase & PLANET_STARBASE_DESIGN_MASK));
  if (show_starbase_design(planet->owner, design)) design->version = 0;
  if (design->version < DESIGN_KNOWN) design->version = DESIGN_KNOWN;
}

/* A stack of ships that fought: the player knows its design now, and the fleet if some of it is left. */
static void show_fleet_of_token(uint16_t player, const struct BattleToken *token)
{
  enum { KNOWN_FROM_BATTLE = 3 };
  struct Fleet *fleet = FAR_AT(struct Fleet, CALL(fleet_by_id, token->object_id));
  if (fleet->owner != player) show_player(fleet->owner);
  struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(DS_SHIP_DESIGNS, fleet->owner, token->design_slot));
  if ((design->flags & GOES_INTO_FILE) == 0) {
    design->flags |= GOES_INTO_FILE;
    player_row(fleet->owner)->design_count++;
  }
  design->version = FORM_WITH_ALL;
  if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) return;
  if ((fleet->flags & GOES_INTO_FILE) == 0) {
    count_fleet(fleet->owner);
    fleet->flags |= GOES_INTO_FILE;
    fleet->version = 0;
  }
  if (fleet->version < KNOWN_FROM_BATTLE) fleet->version = KNOWN_FROM_BATTLE;
}
static void show_starbase_of_token(const struct BattleToken *token)
{
  CALL(planet_by_id, token->object_id); /* the answer is not used */
  struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(DS_SB_DESIGNS, token->owner, (uint16_t)(token->design_slot - STARBASE_DESIGN_BASE)));
  show_starbase_design(token->owner, design);
  design->version = FORM_WITH_ALL;
}
static void show_battle(uint16_t player, uint32_t battle_at)
{
  enum { STARBASE_TOKEN = 1, NO_PLANET = 0xffff };
  const struct BattleRecord *battle = FAR_AT(struct BattleRecord, battle_at);
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++)
    if (other != player && (battle->players & (1 << other)) != 0) show_player(other);
  for (uint16_t n = 0; n < battle->token_count; n++) {
    const struct BattleToken *token = FAR_AT(struct BattleToken, further(battle_at, (uint16_t)(sizeof *battle + n * sizeof *token)));
    if (token->owner == player) continue;
    if (token->kind == STARBASE_TOKEN) show_starbase_of_token(token);
    else show_fleet_of_token(player, token);
  }
  if (battle->planet_id == NO_PLANET) return;
  uint32_t planet = CALL(planet_by_id, battle->planet_id);
  CALL(show_planet_to_player, ARG32(planet), player, 1);
}

/* The block is written and the place behind it is the answer. */
static uint32_t write_piece(uint16_t type, uint32_t at, uint16_t size)
{
  CALL(write_block, type, size, ARG32(at));
  return further(at, size);
}
static uint16_t step_size(uint32_t step)
{
  enum { HIT_SIZE = 8 };
  return (uint16_t)(sizeof(struct BattleStep) + FAR_AT(struct BattleStep, step)->hit_count * HIT_SIZE);
}
/* The steps of a battle in blocks of whole steps. A step that is longer than a block is cut. */
static uint32_t write_steps(uint32_t at, uint16_t left)
{
  enum { TOO_LONG = BLOCK_SIZE_MASK + 1 };
  while (left != 0) {
    uint16_t size = step_size(at);
    if ((int16_t)size >= TOO_LONG) {
      left = (uint16_t)(left - size);
      for (; size > BLOCK_SIZE_MASK; size = (uint16_t)(size - BLOCK_SIZE_MASK)) at = write_piece(BLK_BATTLE_MORE, at, BLOCK_SIZE_MASK);
      at = write_piece(BLK_BATTLE_MORE, at, size);
      continue;
    }
    uint16_t total = 0;
    do {
      total = (uint16_t)(total + size);
      left = (uint16_t)(left - size);
      if (left == 0) break;
      size = step_size(further(at, total));
    } while ((int16_t)(total + size) < TOO_LONG);
    at = write_piece(BLK_BATTLE_MORE, at, total);
  }
  return at;
}
/* The recording of a battle: one block, or if it is too long one with its head and as many stacks as fit, then the other stacks, then the steps. */
static uint32_t write_battle(uint32_t at)
{
  enum { TOO_LONG = BLOCK_SIZE_MASK + 1, WITH_HEAD = 34, WITHOUT_HEAD = 35 };
  const struct BattleRecord *battle = FAR_AT(struct BattleRecord, at);
  if (battle->size < TOO_LONG) return write_piece(BLK_BATTLE, at, battle->size);
  uint16_t left = battle->token_count, first = left < WITH_HEAD ? left : WITH_HEAD;
  uint16_t steps = (uint16_t)(battle->size - sizeof *battle - left * sizeof(struct BattleToken));
  at = write_piece(BLK_BATTLE, at, (uint16_t)(sizeof *battle + first * sizeof(struct BattleToken)));
  for (left = (uint16_t)(left - first); left != 0; left = (uint16_t)(left - first)) {
    first = left < WITHOUT_HEAD ? left : WITHOUT_HEAD;
    at = write_piece(BLK_BATTLE_MORE, at, (uint16_t)(first * sizeof(struct BattleToken)));
  }
  if ((int16_t)steps < TOO_LONG) return write_piece(BLK_BATTLE_MORE, at, steps);
  return write_steps(at, steps);
}

/* write_battles: write the recordings of the battles a player took part in, and put all who fought there into the file.
 * Tag: 14:0x444e FUN_1068_444e, FAR CDECL (player, or -1 for the host's file, which has no battles); no result. */
DECOMP(14, 0x444e, write_battles, FAR_CDECL)
void write_battles(uint16_t player)
{
  enum { FRAME = 38, END_OF_SEGMENT = 0xffff, FIRST_RECORD = sizeof(struct HeapSeg) + sizeof(uint16_t) };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t segment = player == NO_PLAYER || g_battles == g_battles_end ? 0 : g_battle_heap;
  uint32_t battle = further(segment, FIRST_RECORD);
  while (segment != 0) {
    const struct HeapSeg *head = FAR_AT(struct HeapSeg, segment);
    if (head->tail_off <= sizeof *head || FAR_AT(struct BattleRecord, battle)->id == END_OF_SEGMENT) {
      segment = head->next;
      battle = further(segment, FIRST_RECORD);
    } else if ((FAR_AT(struct BattleRecord, battle)->players & (1 << player)) != 0) {
      show_battle(player, battle);
      battle = write_battle(battle);
    } else {
      battle = further(battle, FAR_AT(struct BattleRecord, battle)->size);
    }
  }
  FRAME_LEAVE();
}

/* ---- Patrols and targets that are gone --------------------------------------------------------------------------------------------------------- */

/* These work in the frame of write_game_file. */
enum { OBJECT_COUNT_AT = -34, HIT_AT = -62 };
enum { FLEET_IN_MESSAGE = 32768, FLEET_REPEATS_ORDERS = 2, FLEET_IS_CHASED = FLEET_FLAG_ORDERED };

static uint32_t waypoint_xy(const struct Waypoint *waypoint) { return (uint32_t)waypoint->y << 16 | waypoint->x; }
static void set_waypoint_bits(struct Waypoint *waypoint, uint16_t mask, uint16_t bits) { waypoint->flags = (uint16_t)((waypoint->flags & ~mask) | (bits & mask)); }
static void aim_waypoint(struct Waypoint *waypoint, uint16_t kind, uint16_t id)
{
  set_waypoint_bits(waypoint, WAYPOINT_TARGET_MASK, kind);
  waypoint->target_id = id;
}
/* A waypoint without a target: at the planet that is there, or in deep space. */
static void aim_at_place(struct Waypoint *waypoint, uint16_t id_in_space)
{
  aim_waypoint(waypoint, WAYPOINT_TARGET_SPACE, id_in_space);
  if (CALL16(find_nearest_object, ARG32(waypoint_xy(waypoint)), NEAREST_PLANETS | NEAREST_EXACT, bp_near(HIT_AT)) != 0)
    aim_waypoint(waypoint, WAYPOINT_TARGET_PLANET, BP_LOCAL(struct NearestHit, HIT_AT).planet);
}
static int32_t square(int32_t value) { return (int32_t)((uint32_t)value * (uint32_t)value); }

/* The best fleet to chase: the nearest that no other patrol is after, and only if there is none the nearest of all. 0 = none. */
static uint32_t find_prey(uint16_t player, uint32_t hunter_at, uint32_t place, int32_t *best, bool *is_free)
{
  enum { TARGET_BITS = 15 };
  const struct Fleet *hunter = FAR_AT(struct Fleet, hunter_at);
  uint32_t plans = NEAR_AT(uint32_ua, DS_BATTLE_PLAN_PTRS + hunter->owner * sizeof(uint32_t)), prey = 0;
  uint16_t target = FAR_AT(struct BattlePlan, further(plans, (uint16_t)(hunter->battle_plan * sizeof(struct BattlePlan))))->targets & TARGET_BITS;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) {
    uint32_t other_at = fleet_table_entry(n);
    const struct Fleet *other = FAR_AT(struct Fleet, other_at);
    if ((other->flags & GOES_INTO_FILE) == 0 || other->owner == player) continue;
    int32_t dx = (int16_t)(other->x - (uint16_t)place), dy = (int16_t)(other->y - (uint16_t)(place >> 16));
    int32_t distance = (int32_t)((uint32_t)square(dx) + (uint32_t)square(dy));
    bool other_is_free = (other->flags & FLEET_IS_CHASED) == 0;
    if ((*is_free || !other_is_free) && *best <= distance) continue;
    if (*is_free && !other_is_free) continue;
    if (CALL16(fleet_hull_class_test_maybe, ARG32(other_at), target, 0) == 0) continue;
    if (CALL16(plan_attacks_player, ARG32(hunter_at), other->owner) == 0) continue;
    prey = other_at;
    *best = distance;
    if (other_is_free) *is_free = true;
  }
  return prey;
}

/* Puts a waypoint with the prey behind the first one of a fleet on patrol. A fleet that has nothing else to do comes back to patrol here. */
static void add_chase(uint16_t player, uint32_t hunter_at, uint32_t prey_at)
{
  enum { ON_THE_HUNT = 255 };
  struct Fleet *hunter = FAR_AT(struct Fleet, hunter_at);
  const struct Fleet *prey = FAR_AT(struct Fleet, prey_at);
  if (FAR_AT(struct WaypointListHdr, hunter->waypoints)->capacity <= (int16_t)(hunter->waypoint_count + 1))
    hunter->waypoints = CALL(typed_array_resize, ARG32(hunter->waypoints), hunter->waypoint_count + 2);
  uint32_t second_at = further(hunter->waypoints, sizeof(struct WaypointListHdr) + sizeof(struct Waypoint)), third_at = further(second_at, sizeof(struct Waypoint));
  if ((int16_t)hunter->waypoint_count > 1) CALL(crt_far_memmove, ARG32(third_at), ARG32(second_at), (hunter->waypoint_count - 1) * sizeof(struct Waypoint));
  struct Waypoint *here = FLEET_WAYPOINT(hunter->waypoints, 0), *second = FAR_AT(struct Waypoint, second_at), *third = FAR_AT(struct Waypoint, third_at);
  bool is_alone = hunter->waypoint_count == 1;
  if (is_alone) {
    memset(second, 0, sizeof *second);
    second->flags = WAYPOINT_FLAG_1000 | WAYPOINT_TASK_PATROL;
    second->patrol_warp = here->patrol_warp;
    second->patrol_range = here->patrol_range;
  }
  uint16_t warp = second->patrol_warp != 0 ? second->patrol_warp : CALL16(fleet_best_warp, ARG32(hunter_at), 0);
  set_waypoint_bits(second, WAYPOINT_WARP_MASK, (uint16_t)(warp << WAYPOINT_WARP_SHIFT));
  if (is_alone && (hunter->flags & FLEET_REPEATS_ORDERS) != 0) {
    *third = *here;
    warp = CALL16(fleet_best_warp, ARG32(hunter_at), 0);
    set_waypoint_bits(third, WAYPOINT_WARP_MASK, (uint16_t)(warp << WAYPOINT_WARP_SHIFT));
    hunter->waypoint_count++;
    FAR_AT(struct WaypointListHdr, hunter->waypoints)->count++;
  }
  second->x = prey->x;
  second->y = prey->y;
  aim_waypoint(second, WAYPOINT_TARGET_FLEET, prey->id);
  hunter->waypoint_count++;
  FAR_AT(struct WaypointListHdr, hunter->waypoints)->count++;
  CALL(add_message, player, ON_THE_HUNT, hunter->id | FLEET_IN_MESSAGE, hunter->id, prey->id, 0, 0, 0, 0, 0);
}

/* A fleet on patrol goes after a fleet of the enemy that is near enough. */
static void patrol(uint16_t player, uint32_t fleet_at)
{
  enum { FARTHEST = 100000000, RANGE_UNIT = 50, RANGE_ALL = 550, EVERYWHERE = 10000, NO_CHASE_MARKS = 8 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  const struct Waypoint *here = FLEET_WAYPOINT(fleet->waypoints, 0), *next = FLEET_WAYPOINT(fleet->waypoints, 1);
  bool has_next = (int16_t)fleet->waypoint_count > 1;
  if ((here->flags & WAYPOINT_TASK_MASK) != WAYPOINT_TASK_PATROL) return;
  if (has_next && (next->flags & WAYPOINT_TARGET_MASK) == WAYPOINT_TARGET_FLEET) return; /* it is after one */
  bool returns = fleet->planet_id == FLEET_IN_DEEP_SPACE && has_next && (fleet->flags & FLEET_REPEATS_ORDERS) != 0;
  int32_t best = FARTHEST;
  bool is_free = false;
  uint32_t prey = find_prey(player, fleet_at, returns ? waypoint_xy(next) : fleet->xy, &best, &is_free);
  if (is_free && (g_ui_flags_b_maybe & NO_CHASE_MARKS) == 0) FAR_AT(struct Fleet, prey)->flags |= FLEET_IS_CHASED;
  uint16_t range = (uint16_t)((here->patrol_range + 1) * RANGE_UNIT);
  if (range == RANGE_ALL) range = EVERYWHERE;
  if (prey != 0 && best != 0 && square((int16_t)range) >= best) add_chase(player, fleet_at, prey);
}

/* The marks of what goes into the file that is written next: in packet_target, trader_motion and wormhole_state. A minefield has seen_by_mask. */
enum { PACKET_SEEN = 1 << 15, TRADER_SEEN = 1 << 4, WORMHOLE_SEEN = 1 << 13 };
/* Whether the player whose file it is sees something on the map. */
static bool sees_object(uint16_t player, const struct MapObject *object)
{
  switch (map_object_kind(object->owner_kind_bits)) {
    case MAPOBJ_KIND_MINEFIELD: return (object->seen_by_mask & (1 << player)) != 0;
    case MAPOBJ_KIND_PACKET: return (object->packet_target & PACKET_SEEN) != 0;
    case MAPOBJ_KIND_TRADER: return (object->trader_motion & TRADER_SEEN) != 0;
    default: return (object->wormhole_state & WORMHOLE_SEEN) != 0;
  }
}

/* A waypoint at something on the map that the player does not see any more becomes a place in space (with its own number as id). */
static void check_object_target(uint16_t player, const struct Fleet *fleet, uint16_t n)
{
  enum { LOST_WORMHOLE = 248, LOST_TRADER = 272, LOST_MINEFIELD = 273 };
  struct Waypoint *waypoint = FLEET_WAYPOINT(fleet->waypoints, n);
  uint32_t object_at = CALL(map_object_by_id, waypoint->target_id);
  if (object_at != 0) {
    const struct MapObject *object = FAR_AT(struct MapObject, object_at);
    uint8_t kind = map_object_kind(object->owner_kind_bits);
    if (kind == MAPOBJ_KIND_PACKET || sees_object(player, object)) return;
    uint16_t message = kind == MAPOBJ_KIND_WORMHOLE ? LOST_WORMHOLE : kind == MAPOBJ_KIND_TRADER ? LOST_TRADER : LOST_MINEFIELD;
    CALL(add_message_two_values, fleet->owner, message, fleet->id | FLEET_IN_MESSAGE, fleet->id, 0);
  }
  aim_waypoint(waypoint, WAYPOINT_TARGET_SPACE, n);
}
/* A waypoint at a fleet that is gone or out of sight stays where the fleet was seen last. */
static void check_fleet_target(uint16_t player, const struct Fleet *fleet, uint16_t n)
{
  enum { FLAG_2000 = 0x2000, FLEET_IS_GONE = 40, LOST_AT_PLANET = 41, LOST_IN_SPACE = 42 };
  struct Waypoint *waypoint = FLEET_WAYPOINT(fleet->waypoints, n);
  bool was_marked = (waypoint->flags & FLAG_2000) != 0;
  uint16_t message = FLEET_IS_GONE, value = waypoint->target_id;
  waypoint->flags &= (uint16_t)~FLAG_2000;
  uint32_t target_at = CALL(fleet_by_id, waypoint->target_id);
  if (target_at != 0 && (FAR_AT(struct Fleet, target_at)->flags & FLEET_FLAG_EMPTY) == 0) {
    const struct Fleet *target = FAR_AT(struct Fleet, target_at);
    if ((target->flags & GOES_INTO_FILE) != 0) return;
    bool at_planet = target->planet_id != FLEET_IN_DEEP_SPACE && !was_marked;
    message = at_planet ? LOST_AT_PLANET : LOST_IN_SPACE;
    value = at_planet ? target->planet_id : 0;
  }
  CALL(add_message, player, message, fleet->id | FLEET_IN_MESSAGE, fleet->id, value, 0, 0, 0, 0, 0);
  aim_at_place(waypoint, n);
}

/* The orders of the player's fleets are brought up to date with what the player sees now, when a turn is made. */
static void update_orders(uint16_t player)
{
  enum { OWNER_SHIFT = 9, OWNER_BITS = 15 };
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) {
    uint32_t fleet_at = fleet_table_entry(n);
    struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0 || (fleet->id >> OWNER_SHIFT & OWNER_BITS) != player) continue;
    uint16_t slot = 0;
    while (slot < FLEET_DESIGN_SLOTS && fleet->ship_count[slot] == 0) slot++;
    if (slot == FLEET_DESIGN_SLOTS) {
      fleet->flags |= FLEET_FLAG_EMPTY;
      continue;
    }
    struct Waypoint *here = FLEET_WAYPOINT(fleet->waypoints, 0);
    if ((here->flags & WAYPOINT_TARGET_MASK) == WAYPOINT_TARGET_FLEET) aim_at_place(here, 0);
    if ((here->flags & WAYPOINT_TASK_MASK) == WAYPOINT_TASK_NONE && (int16_t)fleet->waypoint_count > 1) {
      const struct Waypoint *next = FLEET_WAYPOINT(fleet->waypoints, 1);
      if ((next->flags & WAYPOINT_TASK_MASK) == WAYPOINT_TASK_PATROL) { /* the patrol begins on the way there */
        set_waypoint_bits(here, WAYPOINT_TASK_MASK, WAYPOINT_TASK_PATROL);
        here->patrol_warp = next->patrol_warp;
        here->patrol_range = next->patrol_range;
      }
    }
    patrol(player, fleet_at);
    here = FLEET_WAYPOINT(fleet->waypoints, 0); /* the list may have moved */
    if ((here->flags & WAYPOINT_TASK_MASK) == WAYPOINT_TASK_TRANSPORT) continue;
    for (uint16_t k = 1; (int16_t)k < (int16_t)fleet->waypoint_count; k++) {
      uint16_t kind = FLEET_WAYPOINT(fleet->waypoints, k)->flags & WAYPOINT_TARGET_MASK;
      if (kind == WAYPOINT_TARGET_MAP_OBJECT) check_object_target(player, fleet, k);
      else if (kind == WAYPOINT_TARGET_FLEET) check_fleet_target(player, fleet, k);
    }
  }
}

/* ---- Writing a whole file --------------------------------------------------------------------------------------------------------------------- */

static bool is_out_of_the_game(uint16_t player)
{
  enum { OUT_OF_THE_GAME = 1 };
  return (player_row(player)->turn_flags & OUT_OF_THE_GAME) != 0;
}
static bool player_goes_into_file(uint16_t player) { return (player_row(player)->status_flags & PLAYER_STATUS_BIT_0) != 0; }

static void write_players(uint16_t player)
{
  enum { CLAIM_ADJUSTER = 3 };
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++) {
    if (!player_goes_into_file(other) && !is_out_of_the_game(other)) continue;
    if (CALL16(race_attribute, row_of(player), RACE_ATTR_PRIMARY_TRAIT) == CLAIM_ADJUSTER) player_row(other)->record_flags |= PLAYER_RECORD_LONG_MASK;
    CALL(write_player, row_of(other), 0);
  }
}
/* A planet and its production queue. What the player knows of a planet at level 2 is written as level 3, without the starbase. */
static void write_one_planet(uint32_t planet_at)
{
  enum { WITHOUT_STARBASE = 2 };
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if (planet->info_level == FORM_WITH_ALL) {
    CALL(write_planet, ARG32(planet_at), BLK_PLANET_13, 0);
    if (planet->queue == 0) return;
    CALL(write_block, BLK_PROD_QUEUE, FAR_AT(struct ProdQueueHdr, planet->queue)->count * sizeof(struct ProdItem),
         ARG32(further(planet->queue, sizeof(struct ProdQueueHdr))));
    return;
  }
  struct Planet known = *planet;
  if (known.info_level == WITHOUT_STARBASE) {
    planet->flags &= (uint8_t)~PLANET_FLAG_HAS_STARBASE;
    planet->info_level = WELL_KNOWN;
  }
  CALL(write_planet, ARG32(planet_at), BLK_PLANET, 0);
  if (known.info_level == WITHOUT_STARBASE) *planet = known;
}
static void write_planets(void)
{
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_planet_count; n++)
    if ((FAR_AT(struct Planet, planet_far(n))->flags & GOES_INTO_FILE) != 0) write_one_planet(planet_far(n));
}
static void write_designs(uint16_t tables, uint16_t count)
{
  for (uint16_t owner = 0; (int16_t)owner < (int16_t)g_player_count; owner++) {
    if (!player_goes_into_file(owner)) continue;
    for (uint16_t n = 0; n < count; n++) {
      uint32_t design = design_far(tables, owner, n);
      if ((FAR_AT(struct ShipDesign, design)->flags & (DESIGN_FLAG_FREE | GOES_INTO_FILE)) == GOES_INTO_FILE) CALL(write_design, ARG32(design), 0);
    }
  }
}
static void write_fleets(void)
{
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++)
    if ((FAR_AT(struct Fleet, fleet_table_entry(n))->flags & GOES_INTO_FILE) != 0) CALL(write_fleet, ARG32(fleet_table_entry(n)));
}
/* A player sees the scores of others when these are out, or when the game is over, or when scores are public, from the 20th year on. */
static void write_scores(uint16_t player)
{
  enum { GAME_IS_OVER = 1, PUBLIC_SCORES = 64, FIRST_PUBLIC_TURN = 20 };
  if (player == NO_PLAYER || g_score_table == 0) return;
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++) {
    bool are_public = (g_game_flags & PUBLIC_SCORES) != 0 && g_current_turn >= FIRST_PUBLIC_TURN;
    if ((g_ui_flags_c_maybe & GAME_IS_OVER) != 0 || other == player || is_out_of_the_game(other) || are_public)
      CALL(write_block, BLK_SCORE, sizeof(struct ScoreRecord), ARG32(further(g_score_table, (uint16_t)(other * sizeof(struct ScoreRecord)))));
  }
}
/* The host has everything, and a player the own minefields as well as what is in sight. */
static bool object_goes_into_file(uint16_t player, const struct MapObject *object)
{
  if (player == NO_PLAYER) return true;
  if (map_object_owner(object->owner_kind_bits) == player && map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_MINEFIELD) return true;
  return sees_object(player, object);
}
static void write_map_objects(uint16_t player)
{
  uint16_t *count = &BP_LOCAL(uint16_t, OBJECT_COUNT_AT);
  *count = 0;
  for (uint16_t n = 0; n < g_map_object_count; n++)
    if (object_goes_into_file(player, FAR_AT(struct MapObject, object_far(n)))) (*count)++;
  if ((int16_t)*count <= 0) return;
  CALL(write_block, BLK_MAP_OBJECT, sizeof *count, ARG32(bp_far(OBJECT_COUNT_AT)));
  for (uint16_t n = 0; n < g_map_object_count; n++)
    if (object_goes_into_file(player, FAR_AT(struct MapObject, object_far(n)))) CALL(write_block, BLK_MAP_OBJECT, sizeof(struct MapObject), ARG32(object_far(n)));
}
static void write_battle_plans(uint16_t player)
{
  uint16_t first = player == NO_PLAYER ? 0 : player, end = player == NO_PLAYER ? g_player_count : (uint16_t)(player + 1);
  for (uint16_t owner = first; (int16_t)owner < (int16_t)end; owner++) {
    uint32_t plan = NEAR_AT(uint32_ua, DS_BATTLE_PLAN_PTRS + owner * sizeof(uint32_t));
    for (uint16_t n = 0; n < g_battle_plan_counts[owner]; n++, plan = further(plan, sizeof(struct BattlePlan))) CALL(write_battle_plan, ARG32(plan), 0);
  }
}

/* The name of the file for the messages about it. */
static void show_file_name(uint16_t name, uint16_t player)
{
  enum { DS_HOST_FORMAT = 2494, DS_TURN_FORMAT = 2501 };
  bool is_host = player == NO_PLAYER;
  if (!is_host) push16((uint16_t)(player + 1));
  push32(ds_far(name));
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(is_host ? DS_HOST_FORMAT : DS_TURN_FORMAT), MK_FP(rt_ss, rt_sp));
  drop_words(is_host ? 2 : 3);
}

/* write_game_file: write the file of the host, or the turn file of a player with what the player owns and sees.
 * Tag: 14:0x35b0 FUN_1068_35b0, FAR CDECL (name: near pointer to the game's file name, player or -1 for the host, add_year: put the year behind those that
 * are in the turn file already); AX = 0 when that failed, which is shown.
 * An error while writing throws to the catch point set here, which is not put back at the end. */
DECOMP(14, 0x35b0, write_game_file, FAR_CDECL)
uint16_t write_game_file(uint16_t name, uint16_t player, uint16_t add_year)
{
  enum { FRAME = 154, CATCH_AT = -80, DS_PASSWORD = 796, DS_TURN = 130, CANNOT_WRITE_HOST = 19, CANNOT_WRITE_TURN = 527, CANNOT_ADD_YEAR = 528 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  CALL(mark_what_player_sees, player);
  if (making_turns() && player != NO_PLAYER) update_orders(player);
  CALL(mark_comment_authors, player);
  CALL(visit_message_planets, player);
  show_file_name(name, player);
  g_catch_buffer = bp_near(CATCH_AT);
  if (!CATCH_ERRORS(g_catch_buffer) && ((add_year != 0 && CALL16(add_year_to_file, player) != 0) ||
                                                    CALL16(create_player_file, player == NO_PLAYER ? HOST_FILE : TURN_FILE, player, 0) != 0)) {
    CALL(write_battles, player);
    write_players(player);
    if (player == NO_PLAYER && g_player_password != 0) CALL(write_block, BLK_PASSWORD, sizeof g_player_password, ARG32(ds_far(DS_PASSWORD)));
    CALL(write_player_messages, player);
    write_planets();
    write_designs(DS_SHIP_DESIGNS, SHIP_DESIGNS_PER_PLAYER);
    write_fleets();
    write_designs(DS_SB_DESIGNS, STARBASE_DESIGNS_PER_PLAYER);
    write_scores(player);
    write_map_objects(player);
    write_battle_plans(player);
    CALL(write_block, BLK_END, sizeof g_current_turn, ARG32(ds_far(DS_TURN)));
    CALL(close_read_file);
    answer = 1;
  } else {
    g_current_player = player; /* for the name in the message */
    CALL(show_message, add_year != 0 ? CANNOT_ADD_YEAR : player != NO_PLAYER ? CANNOT_WRITE_TURN : CANNOT_WRITE_HOST, SHOWN_AS_ERROR);
    g_current_player = NO_PLAYER;
  }
  CALL(mark_what_player_sees, NO_PLAYER);
  FRAME_LEAVE();
  return answer;
}

/* add_year_to_file: open a player's turn file so that another year can be written behind those in it.
 * Tag: 14:0x441e FUN_1068_441e, FAR CDECL (player); AX = 0 when that failed. */
DECOMP(14, 0x441e, add_year_to_file, FAR_CDECL)
uint16_t add_year_to_file(uint16_t player)
{
  enum { HAS_YEARS = 4, STAY_AT_END = LAST_YEAR };
  FRAME_ENTER_REGS(0, 1);
  uint16_t answer = CALL16(change_file_mark, TURN_FILE | STAY_AT_END, player, HAS_YEARS, 1) != 0;
  if (answer != 0) CALL(write_file_header, player, TURN_FILE, 1);
  FRAME_LEAVE();
  return answer;
}

/* make_file_name: make the name of a file of the game in g_text_buffer; an extension of g_game_file_name is cut off.
 * Tag: 14:0x52bc FUN_1068_52bc, FAR CDECL (kind, player); no result. The universe file ends in xy, the host's in hst, and those of player 1 in x1 (orders),
 * m1 (turn) and h1 (history). */
DECOMP(14, 0x52bc, make_file_name, FAR_CDECL)
void make_file_name(uint16_t kind, uint16_t player)
{
  enum { FRAME = 4, DS_BASE_FORMAT = 2508, DS_XY = 2512, DS_HST = 2515, DS_PLAYER_FORMAT = 2519 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t dot = CALL16(crt_strrchr, DS_GAME_FILE_NAME, '.');
  if (dot != 0) {
    uint16_t slash = CALL16(crt_strrchr, DS_GAME_FILE_NAME, '\\');
    if (slash < dot) NEAR_AT(uint8_t, dot) = 0;
  }
  push32(ds_far(DS_GAME_FILE_NAME));
  uint16_t length = (uint16_t)_wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(DS_BASE_FORMAT), MK_FP(rt_ss, rt_sp));
  drop_words(2);
  if (kind == ORDERS_FILE || kind == TURN_FILE || kind == HISTORY_FILE) {
    push16((uint16_t)(player + 1));
    push16(kind == ORDERS_FILE ? 'x' : kind == HISTORY_FILE ? 'h' : 'm');
    _wsprintf(ds_far((uint16_t)(DS_TEXT_BUFFER + length)), ds_far(DS_PLAYER_FORMAT), MK_FP(rt_ss, rt_sp));
    drop_words(2);
  } else {
    strcat(LINN(DS_TEXT_BUFFER), LINN(kind == HOST_FILE ? DS_HST : DS_XY));
  }
  FRAME_LEAVE();
}

/* create_player_file: create a file of the game and write its header.
 * Tag: 14:0x538c FUN_1068_538c, FAR CDECL (kind, player or -1, name: near pointer to another name for it, or 0); AX = 0 when that failed. */
DECOMP(14, 0x538c, create_player_file, FAR_CDECL)
uint16_t create_player_file(uint16_t kind, uint16_t player, uint16_t name)
{
  enum { FRAME = 22, CATCH_AT = -22 };
  FRAME_ENTER(FRAME);
  if (name == 0) {
    CALL(make_file_name, kind, player);
    name = DS_TEXT_BUFFER;
  }
  uint16_t catcher = g_catch_buffer;
  volatile uint16_t answer = 0;
  g_catch_buffer = bp_near(CATCH_AT);
  if (!CATCH_ERRORS(g_catch_buffer)) {
    CALL(open_file_to_read, name, CREATE_FILE);
    CALL(write_file_header, player, kind, 0);
    answer = 1;
  }
  g_catch_buffer = catcher;
  FRAME_LEAVE();
  return answer;
}

/* write_file_header: write the header block of a file of the game.
 * Tag: 14:0x53f8 FUN_1068_53f8, FAR CDECL (player or -1, kind, a third argument that is not used); no result.
 * The player number is hidden behind a random salt, which is also a part of the key of the cipher. */
DECOMP(14, 0x53f8, write_file_header, FAR_CDECL)
void write_file_header(uint16_t player, uint16_t kind, uint16_t unused)
{
  enum { FRAME = 16, HEADER_AT = -16, DS_SIGNATURE = 2524, VERSION_2_81_10 = 10794, SALTS = 2000, SALT_SHIFT = 5, GAME_FLAGS_SHIFT = 12, GAME_FLAGS = 7 << FILE_GAME_FLAGS_SHIFT,
         ORDERS_DONE = 16, HOST_FILE_OPEN = 8, FILE_BIT_11 = 2048 };
  (void)unused;
  FRAME_ENTER_REGS(FRAME, 2);
  struct FileHeader *header = &BP_LOCAL(struct FileHeader, HEADER_AT);
  header->signature = NEAR_AT(uint32_ua, DS_SIGNATURE);
  header->game_id = g_game_id;
  header->version = VERSION_2_81_10;
  header->turn = g_current_turn;
  uint16_t salt = CALL16(random_below, SALTS);
  salt = (uint16_t)(salt + GetTickCount());
  header->player_salt = (uint16_t)(salt << SALT_SHIFT | (player & FILEHDR_PLAYER_MASK));
  uint16_t flags = (uint16_t)((NEAR_AT(struct GameHeader, DS_GAME_HEADER).flags_81 << GAME_FLAGS_SHIFT & GAME_FLAGS) | (kind & KIND_BITS));
  if ((g_ui_flags_a_maybe & ORDERS_DONE) != 0) flags |= FILE_SUBMITTED_MARK;
  if ((g_ui_flags_a_maybe & HOST_FILE_OPEN) != 0) flags |= FILE_IN_USE;
  if (kind == HOST_FILE && (g_ui_flags_c_maybe & 1) != 0) flags |= FILE_BIT_11;
  header->flags = flags;
  CALL(write_block, BLK_FILE_HEADER, sizeof *header, ARG32(bp_far(HEADER_AT)));
  FRAME_LEAVE();
}

/* Gives a mark of a file header a value, 0 or 1. Answers whether it had another one. */
static bool set_file_mark(struct FileHeader *header, uint16_t mark, uint16_t value)
{
  if ((header->flags & mark) / mark == value) return false;
  header->flags = (uint16_t)((header->flags & ~mark) | ((value & 1) != 0 ? mark : 0));
  return true;
}

/* Makes a player of the open file a computer player, or a human one, in the player's record. Only a computer player of kind 7 can become human. The
 * password is turned over, so that nobody knows it while the computer plays. The rest of the file keeps its cipher. */
enum ComputerMark { COMPUTER_MARK_KEPT, COMPUTER_MARK_CHANGED, COMPUTER_MARK_REFUSED };
static enum ComputerMark change_computer_mark(uint16_t player, uint16_t value, int16_t seed_a_at, int16_t seed_b_at)
{
  enum { FROM_HERE = 1, HUMAN_MADE_COMPUTER = PLAYER_AI_KIND_MASK };
  do {
    CALL(get_cipher_seeds, bp_near(seed_a_at), bp_near(seed_b_at));
    CALL(read_block);
  } while (block_type() != BLK_PLAYER || (int8_t)block_byte(0) != (int16_t)player);
  struct Player *row = &NEAR_AT(struct Player, DS_BLOCK_DATA);
  bool is_computer_now = (row->status_flags & PLAYER_STATUS_COMPUTER) != 0;
  if (is_computer_now == value) return COMPUTER_MARK_KEPT;
  if (is_computer_now) {
    if ((row->status_flags & PLAYER_AI_KIND_MASK) != HUMAN_MADE_COMPUTER) return COMPUTER_MARK_REFUSED;
    row->status_flags &= (uint8_t)~PLAYER_STATUS_COMPUTER;
  } else {
    row->status_flags |= HUMAN_MADE_COMPUTER | PLAYER_STATUS_COMPUTER;
  }
  row->password = ~row->password;
  int16_t back = (int16_t)-(int16_t)(block_size() + sizeof(struct BlockHeader));
  CALL(crt_lseek, g_batch_file_handle_maybe, ARG32((uint32_t)(int32_t)back), FROM_HERE);
  CALL(set_cipher_seeds, ARG32(BP_LOCAL(uint32_ua, seed_a_at)), ARG32(BP_LOCAL(uint32_ua, seed_b_at)));
  CALL(write_block, BLK_PLAYER, block_size(), ARG32(block_far()));
  return COMPUTER_MARK_CHANGED;
}

/* change_file_mark: change a mark of a file on the disk.
 * Tag: 14:0x54ea FUN_1068_54ea, FAR CDECL (kind, with LAST_YEAR to keep the file open at its end; player or -1; mark: 1 = in use, 2 = submitted, 4 = several
 * years, 8 = the player is a computer player; value: 0 or 1); AX = 1 when the file has the mark now.
 * A file that cannot be opened is no error that is shown. Without a game nothing is changed. Where 14:0x2caa says that a file of version 2.82 is too old, this
 * says that it is too new. */
DECOMP(14, 0x54ea, change_file_mark, FAR_CDECL)
uint16_t change_file_mark(uint16_t kind, uint16_t player, uint16_t mark, uint16_t value)
{
  enum { FRAME = 54, CATCH_AT = -52, HEADER_AT = -34, SEED_A_AT = -16, SEED_B_AT = -12, IN_USE = 1, SUBMITTED = 2, HAS_YEARS = 4, IS_COMPUTER = 8,
         READ_AND_WRITE = 18, VERSION_2_82 = 10816, REVISION_BITS = 31 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t quiet = g_computer_turns_running, answer = 0;
  volatile uint16_t error = 0;
  CALL(make_file_name, kind & KIND_BITS, player);
  uint16_t catcher = g_catch_buffer;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(g_catch_buffer)) {
    g_computer_turns_running = quiet;
    if (error != 0) CALL(report_file_error, error);
    CALL(close_read_file);
    g_catch_buffer = catcher;
    FRAME_LEAVE();
    return 0;
  }
  g_computer_turns_running = 1;
  CALL(open_file_to_read, DS_TEXT_BUFFER, READ_AND_WRITE);
  g_computer_turns_running = quiet;
  error = BAD_FILE;
  CALL(read_block);
  struct FileHeader *header = &BP_LOCAL(struct FileHeader, HEADER_AT);
  uint16_t refusal = header_error();
  if (refusal == FROM_OLDER_VERSION && (file_header()->version & ~REVISION_BITS) == VERSION_2_82) refusal = FROM_NEWER_VERSION;
  if (refusal == 0) {
    *header = *file_header();
    if (g_game_id != 0 && header->game_id != g_game_id) refusal = FROM_OTHER_GAME;
  }
  if (refusal != 0) {
    CALL(report_file_error, refusal);
  } else if (g_game_id != 0) {
    bool is_new = false, is_refused = false;
    switch (mark) {
      case IN_USE: is_new = set_file_mark(header, FILE_IN_USE, value); break;
      case SUBMITTED: is_new = set_file_mark(header, FILE_SUBMITTED_MARK, value); break;
      case HAS_YEARS: is_new = set_file_mark(header, FILE_HAS_YEARS, value); break;
      case IS_COMPUTER: {
        enum ComputerMark change = change_computer_mark(player, value, SEED_A_AT, SEED_B_AT);
        is_refused = change == COMPUTER_MARK_REFUSED;
        is_new = change == COMPUTER_MARK_CHANGED && kind == TURN_FILE;
        if (is_new) header->flags &= (uint16_t)~FILE_SUBMITTED_MARK;
        break;
      }
      default: break;
    }
    if (is_new) {
      CALL(crt_lseek, g_batch_file_handle_maybe, ARG32(0), FROM_START);
      CALL(write_block, BLK_FILE_HEADER, sizeof *header, ARG32(bp_far(HEADER_AT)));
    }
    answer = !is_refused;
  }
  if ((kind & LAST_YEAR) != 0 && answer != 0) CALL(crt_lseek, g_batch_file_handle_maybe, ARG32(0), FROM_END);
  else CALL(close_read_file);
  g_catch_buffer = catcher;
  FRAME_LEAVE();
  return answer;
}

/* write_block: write a block to the open file, ciphered. Its body goes through DS_BLOCK_DATA.
 * Tag: 14:0x579a FUN_1068_579a, FAR CDECL (type, size, body: far pointer); no result: a failure throws.
 * The header of a file and the end are not ciphered; the header starts the cipher for the blocks behind it. */
DECOMP(14, 0x579a, write_block, FAR_CDECL)
void write_block(uint16_t type, uint16_t size, uint32_t body)
{
  enum { FRAME = 2, HEADER_AT = -2 };
  FRAME_ENTER_REGS(FRAME, 1);
  if (size != 0) memmove(LINN(DS_BLOCK_DATA), LIN(body), size);
  if (type == BLK_FILE_HEADER) start_cipher_of_file();
  else if (type != BLK_END) CALL(cipher_bytes, DS_BLOCK_DATA, size);
  BP_LOCAL(uint16_t, HEADER_AT) = (uint16_t)(type << BLOCK_TYPE_SHIFT | (size & BLOCK_SIZE_MASK));
  CALL(write_file, ARG32(bp_far(HEADER_AT)), sizeof(struct BlockHeader));
  CALL(write_file, ARG32(block_far()), size);
  FRAME_LEAVE();
}

/* write_file: write to the open file.
 * Tag: 14:0x5836 FUN_1068_5836, FAR CDECL (from: far pointer, size); no result: a failure is shown and throws. */
DECOMP(14, 0x5836, write_file, FAR_CDECL)
void write_file(uint32_t from, uint16_t size)
{
  FRAME_ENTER_REGS(0, 1);
  if (size != 0 && _lwrite((HFILE16)g_batch_file_handle_maybe, from, size) != size) {
    CALL(show_message, CANNOT_WRITE, SHOWN_AS_ERROR);
    CALL(crt_longjmp, g_catch_buffer, NO_FILE);
  }
  FRAME_LEAVE();
}

/* ---- What goes into a player's file ------------------------------------------------------------------------------------------------------------ */

static uint16_t bit_of_player(uint16_t player) { return player == NO_PLAYER ? 0 : (uint16_t)(1 << player); }
static uint16_t primary_trait(uint16_t player) { return CALL16(race_attribute, row_of(player), RACE_ATTR_PRIMARY_TRAIT); }
static void count_design(struct Player *row, uint16_t tables)
{
  if (tables == DS_SHIP_DESIGNS) row->design_count++;
  else row->fleet_and_sb_counts = (uint16_t)(row->fleet_and_sb_counts + (1 << PLAYER_SB_COUNT_SHIFT));
}

/* mark_what_player_sees: mark everything that goes into the turn file of a player, and count it in the players' rows. The writers go by these marks.
 * Tag: 14:0x5872 FUN_1068_5872, FAR CDECL (player, or -1 for the host's file, which has everything); no result. */
DECOMP(14, 0x5872, mark_what_player_sees, FAR_CDECL)
void mark_what_player_sees(uint16_t player)
{
  FRAME_ENTER_REGS(0, 1);
  CALL(mark_own_things, player);
  if (player == NO_PLAYER) {
    player_row(0)->planet_count = g_planet_count_in_game;
  } else {
    CALL(set_progress, PROGRESS_STEP);
    CALL(mark_what_fleets_see, player);
    CALL(set_progress, PROGRESS_STEP);
    CALL(mark_what_planets_see, player);
    CALL(set_progress, PROGRESS_STEP);
    CALL(mark_what_trait_shows, player);
    CALL(mark_known_designs, player);
  }
  FRAME_LEAVE();
}

/* The designs of a player: all go into the player's own file and the host's (`whole`), and none into another one so far. The ships are counted anew. */
static void mark_own_designs(uint16_t owner, uint16_t tables, uint16_t count, bool whole)
{
  for (uint16_t n = 0; n < count; n++) {
    struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(tables, owner, n));
    if (whole && (design->flags & DESIGN_FLAG_FREE) == 0) {
      design->flags |= GOES_INTO_FILE;
      design->version = FORM_WITH_ALL;
      design->total_remaining = 0;
      count_design(player_row(owner), tables);
    } else {
      design->flags &= (uint8_t)~GOES_INTO_FILE;
    }
  }
}
static void mark_own_player(uint16_t player, uint16_t n)
{
  enum { OUT_OF_THE_GAME = 1 };
  struct Player *row = player_row(n);
  bool whole = player == NO_PLAYER || n == player;
  if (whole || (row->turn_flags & OUT_OF_THE_GAME) != 0) {
    row->record_flags |= PLAYER_RECORD_LONG_MASK;
    row->status_flags |= PLAYER_STATUS_BIT_0;
  } else {
    row->status_flags &= (uint8_t)~PLAYER_STATUS_BIT_0;
  }
  row->fleet_and_sb_counts = 0;
  row->design_count = 0;
  mark_own_designs(n, DS_SHIP_DESIGNS, SHIP_DESIGNS_PER_PLAYER, whole);
  mark_own_designs(n, DS_SB_DESIGNS, STARBASE_DESIGNS_PER_PLAYER, whole);
}
static void mark_own_planet(uint16_t player, struct Planet *planet)
{
  if (player != NO_PLAYER && planet->owner != player) {
    planet->flags &= (uint8_t)~GOES_INTO_FILE;
    return;
  }
  planet->flags |= GOES_INTO_FILE;
  planet->info_level = FORM_WITH_ALL;
  if (player != NO_PLAYER) player_row(player)->planet_count++;
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0)
    FAR_AT(struct ShipDesign, design_far(DS_SB_DESIGNS, planet->owner, planet->starbase & PLANET_STARBASE_DESIGN_MASK))->total_remaining++;
}
/* A fleet at a planet tells about it: more with a scanner, and all with one that looks into planets or when it is mining an unowned one. */
static uint16_t what_visitor_learns(uint32_t fleet_at, const struct Planet *planet, int16_t powers_at)
{
  enum { NO_SCANNER_LEVEL = 1, SCANNER_LEVEL = 3, CARGO_LEVEL = 4, SEES_CARGO_OF_PLANETS = 2, FLEET_AT_PLANET = 32 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint16_t level = CALLS(fleet_ratings_maybe, ARG32(fleet_at), 0, 0, bp_near(powers_at)) < 0 ? NO_SCANNER_LEVEL : SCANNER_LEVEL;
  if (BP_LOCAL(int16_t, powers_at) >= SEES_CARGO_OF_PLANETS) level = CARGO_LEVEL;
  if ((fleet->flags & FLEET_AT_PLANET) == 0 || planet->owner != OWNER_NONE) return level;
  if ((FLEET_WAYPOINT(fleet->waypoints, 0)->flags & WAYPOINT_TASK_MASK) != WAYPOINT_TASK_REMOTE_MINING) return level;
  return (int32_t)CALL(fleet_mining_rate, ARG32(fleet_at)) > 0 ? CARGO_LEVEL : level;
}
static void mark_own_fleet(uint16_t player, uint32_t fleet_at, int16_t powers_at)
{
  enum { SEEN_THIS_TURN = 1 << 20 };
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  fleet->state_flags &= ~(uint32_t)SEEN_THIS_TURN;
  fleet->flags &= (uint8_t)~FLEET_FLAG_ORDERED;
  if ((player != NO_PLAYER && fleet->owner != player) || (fleet->flags & FLEET_FLAG_EMPTY) != 0) {
    fleet->flags &= (uint8_t)~GOES_INTO_FILE;
    return;
  }
  fleet->flags |= GOES_INTO_FILE;
  fleet->version = FORM_WITH_ALL;
  count_fleet(fleet->owner);
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
    if (fleet->ship_count[n] == 0) continue;
    struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(DS_SHIP_DESIGNS, fleet->owner, n));
    design->total_remaining += (uint32_t)(int32_t)fleet_ships(fleet, n);
  }
  if (player == NO_PLAYER || fleet->planet_id == FLEET_IN_DEEP_SPACE) return;
  uint32_t planet = planet_far(fleet->planet_id);
  uint16_t level = what_visitor_learns(fleet_at, FAR_AT(struct Planet, planet), powers_at);
  CALL(show_planet_to_player, ARG32(planet), player, level);
}
/* The host sees all; a player so far the traders, the minefields seen before and, with the packet trait, every packet. */
static void mark_own_object(uint16_t player, bool sees_packets, struct MapObject *object)
{
  uint16_t owner = map_object_owner(object->owner_kind_bits);
  switch (map_object_kind(object->owner_kind_bits)) {
    case MAPOBJ_KIND_PACKET:
      object->packet_target = (uint16_t)((object->packet_target & ~PACKET_SEEN) | (sees_packets ? PACKET_SEEN : 0));
      if (sees_packets) show_player(owner);
      break;
    case MAPOBJ_KIND_WORMHOLE:
      object->wormhole_state = (uint16_t)((object->wormhole_state & ~WORMHOLE_SEEN) | (player == NO_PLAYER ? WORMHOLE_SEEN : 0));
      break;
    case MAPOBJ_KIND_TRADER: object->trader_motion |= TRADER_SEEN; break;
    case MAPOBJ_KIND_MINEFIELD:
      if ((object->seen_by_mask & bit_of_player(player)) != 0) show_player(owner);
      break;
    default: break;
  }
}

/* mark_own_things: take the marks of the last file away and mark what the player owns, with the planets that the player's fleets are at.
 * Tag: 14:0x58e4 FUN_1068_58e4, FAR CDECL (player, or -1 for the host's file, which gets everything); no result.
 * Without the ratings kept in the designs 7:0x31a2 adds to the word for the scanner's powers, and that was never cleared: a selector of the planet loop is
 * still in it, so every planet with a visitor is shown with its cargo. In the same way 14:0x5d44 finds the segment of the starbase designs in its word when
 * 14:0x5872 calls it after this.
 * For the host the planets are not counted; 14:0x5872 puts their number in the first row. */
DECOMP(14, 0x58e4, mark_own_things, FAR_CDECL)
void mark_own_things(uint16_t player)
{
  enum { FRAME = 32, POWERS_AT = -6, STARBASE_TABLE_SEGMENT_AT = -28 };
  FRAME_ENTER_REGS(FRAME, 2);
  bool sees_packets = primary_trait(player) == PRIMARY_TRAIT_PACKET_PHYSICS || player == NO_PLAYER;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_player_count; n++) player_row(n)->planet_count = 0;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_player_count; n++) mark_own_player(player, n);
  if (player != NO_PLAYER) BP_LOCAL(uint16_t, STARBASE_TABLE_SEGMENT_AT) = FP_SEG(*designs_of(DS_SB_DESIGNS, player));
  for (uint16_t n = 0; n < g_planet_count; n++) mark_own_planet(player, FAR_AT(struct Planet, planet_far(n)));
  BP_LOCAL(uint16_t, POWERS_AT) = g_planet_table_segment_maybe;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) mark_own_fleet(player, fleet_table_entry(n), POWERS_AT);
  for (uint16_t n = 0; n < g_map_object_count; n++) mark_own_object(player, sees_packets, FAR_AT(struct MapObject, object_far(n)));
  FRAME_LEAVE();
}

/* Something that scans, and what it reaches. Distances are compared squared. The inner range is that of a scanner that looks into planets. */
struct Sight {
  uint16_t player;
  uint32_t place; /* x in the low word, y in the high word */
  int16_t range;
  int32_t range_squared, inner_squared;
  uint16_t cloak_left;    /* the percentage that is left of the cloak of a fleet */
  bool sees_fleet_cargo;  /* of the fleets at the same place */
  bool finds_large_fields; /* a minefield is seen from inside it */
};
enum { PERCENT = 100, NO_LIMIT = 10000 /* the range of a stargate, or a starbase that can be seen from the whole of a range */ };

static int32_t squared(int16_t value) { return square(value); }
static struct Sight new_sight(uint16_t player, uint32_t place, int16_t range, int16_t inner)
{
  return (struct Sight){.player = player, .place = place, .range = range, .range_squared = squared(range), .inner_squared = squared(inner), .cloak_left = PERCENT};
}
static int32_t distance_squared(const struct Sight *sight, uint32_t place)
{
  return add32(squared(abs16(diff16((uint16_t)sight->place, (uint16_t)place))), squared(abs16(diff16((uint16_t)(sight->place >> 16), (uint16_t)(place >> 16)))));
}
/* A range that did not fit in 16 bits is negative, and nothing is in it. */
static bool is_in_range(const struct Sight *sight, uint32_t place) { return sight->range >= 0 && distance_squared(sight, place) <= sight->range_squared; }

/* A cloak of n percent makes the range n percent shorter. */
static int32_t behind_cloak(int32_t range_squared, int16_t cloak)
{
  int32_t left = (int16_t)(PERCENT - cloak);
  return idiv32(mul32(idiv32(mul32(left, range_squared), PERCENT), left), PERCENT);
}
static bool sees_fleet(const struct Sight *sight, uint32_t fleet_at)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  bool in_orbit = fleet->planet_id != FLEET_IN_DEEP_SPACE;
  int32_t distance = distance_squared(sight, fleet->xy);
  if (!is_in_range(sight, fleet->xy) || (in_orbit && distance > sight->inner_squared)) return false;
  int16_t cloak = CALLS(fleet_cloak_percent, ARG32(fleet_at));
  if (sight->cloak_left != PERCENT) cloak = idiv16((int16_t)(sight->cloak_left * cloak), PERCENT);
  if (cloak == 0) return true;
  return behind_cloak(sight->range_squared, cloak) >= distance && (!in_orbit || behind_cloak(sight->inner_squared, cloak) >= distance);
}
static void show_fleets_in_sight(const struct Sight *sight)
{
  enum { SEEN = 3, WITH_CARGO = 4 };
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) {
    uint32_t fleet_at = fleet_table_entry(n);
    const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    if (sight->sees_fleet_cargo && fleet->xy == sight->place && ((fleet->flags & GOES_INTO_FILE) == 0 || fleet->version < WITH_CARGO))
      CALL(show_fleet_to_player, ARG32(fleet_at), WITH_CARGO);
    if ((fleet->flags & GOES_INTO_FILE) == 0 && sees_fleet(sight, fleet_at)) CALL(show_fleet_to_player, ARG32(fleet_at), SEEN);
  }
}

/* Minefields and wormholes are cloaked: a quarter of the range (a sixteenth of its square) finds them, or the inner range, or the whole range once they have
 * been found. */
static bool sees_cloaked_object(const struct Sight *sight, uint16_t found_by, int32_t distance)
{
  enum { QUARTER_SQUARED_SHIFT = 4 };
  return (found_by & bit_of_player(sight->player)) != 0 || distance <= sight->inner_squared || distance <= sight->range_squared >> QUARTER_SQUARED_SHIFT;
}
static bool sees_minefield(const struct Sight *sight, const struct MapObject *field)
{
  int32_t distance = distance_squared(sight, field->xy);
  if (is_in_range(sight, field->xy)) return sees_cloaked_object(sight, field->known_to_mask, distance) || (sight->finds_large_fields && field->mine_count >= distance);
  return sight->finds_large_fields && (distance <= sight->inner_squared || field->mine_count >= distance);
}
static void show_objects_in_sight(const struct Sight *sight)
{
  uint16_t player_bit = bit_of_player(sight->player);
  if (sight->player == NO_PLAYER) return;
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    struct MapObject *object = FAR_AT(struct MapObject, object_far(n));
    uint16_t kind = map_object_kind(object->owner_kind_bits), owner = map_object_owner(object->owner_kind_bits);
    if (kind > MAPOBJ_KIND_TRADER || sees_object(sight->player, object)) continue;
    if (kind == MAPOBJ_KIND_MINEFIELD) {
      if (!sees_minefield(sight, object)) continue;
      object->known_to_mask |= player_bit;
      object->seen_by_mask |= player_bit;
      show_player(owner);
    } else if (!is_in_range(sight, object->xy)) {
      continue;
    } else if (kind == MAPOBJ_KIND_PACKET) {
      object->packet_target |= PACKET_SEEN;
      show_player(owner);
    } else if (kind == MAPOBJ_KIND_TRADER) {
      object->trader_motion |= TRADER_SEEN;
    } else if (sees_cloaked_object(sight, object->seen_mask, distance_squared(sight, object->xy))) {
      object->seen_mask |= player_bit;
      object->wormhole_state |= WORMHOLE_SEEN;
    }
  }
}

/* The dword at +0x87 of a starbase design is the part of the squared range, in ten-thousandths, from which the starbase can be seen. */
static bool sees_starbase(const struct Sight *sight, const struct Planet *planet)
{
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(DS_SB_DESIGNS, planet->owner, planet->starbase & PLANET_STARBASE_DESIGN_MASK));
  int32_t visible = (int32_t)design->rating;
  return visible >= NO_LIMIT || idiv32(mul32(visible, sight->range_squared), NO_LIMIT) >= distance_squared(sight, planet_position(planet->id));
}
enum { PLANET_WITHOUT_STARBASE = 2, PLANET_SEEN = 3 };
static bool is_planet_shown(const struct Planet *planet) { return (planet->flags & GOES_INTO_FILE) != 0 && planet->info_level >= PLANET_SEEN; }
/* A planet is seen without its starbase when that is cloaked. */
static void show_planets_in_sight(const struct Sight *sight)
{
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, planet_far(n));
    if (is_planet_shown(planet) || !is_in_range(sight, planet_position(planet->id))) continue;
    bool has_starbase = (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 && planet->owner != OWNER_NONE;
    CALL(show_planet_to_player, ARG32(planet_far(n)), sight->player, has_starbase && !sees_starbase(sight, planet) ? PLANET_WITHOUT_STARBASE : PLANET_SEEN);
  }
}

/* A fleet of somebody else is only seen here when it is at a planet of the player. */
static void show_visitor(uint16_t player, uint32_t fleet_at)
{
  enum { SEEN = 3 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  if ((fleet->flags & GOES_INTO_FILE) != 0 || fleet->planet_id == FLEET_IN_DEEP_SPACE) return;
  if (FAR_AT(struct Planet, planet_far(fleet->planet_id))->owner == player) CALL(show_fleet_to_player, ARG32(fleet_at), SEEN);
}

/* mark_what_fleets_see: mark the fleets, things on the map and planets that the scanners of a player's fleets reach.
 * Tag: 14:0x5d44 FUN_1068_5d44, FAR CDECL (player); no result.
 * A minefield is also seen by a fleet inside it that has no scanner. The word for the scanner's powers is not cleared first, which matters when the ratings
 * are not kept in the designs (see 14:0x58e4). */
DECOMP(14, 0x5d44, mark_what_fleets_see, FAR_CDECL)
void mark_what_fleets_see(uint16_t player)
{
  enum { FRAME = 64, INNER_AT = -26, POWERS_AT = -28, CLOAK_LEFT_AT = -30, SEES_FLEET_CARGO = 1, SEES_PLANET_CARGO = 2, FLEET_FOUGHT = 16, WITH_CARGO = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) {
    uint32_t fleet_at = fleet_table_entry(n);
    const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    if (fleet->owner != player) {
      show_visitor(player, fleet_at);
      continue;
    }
    bool in_orbit = fleet->planet_id != FLEET_IN_DEEP_SPACE;
    if ((fleet->flags & FLEET_FOUGHT) != 0 && in_orbit) CALL(show_planet_to_player, ARG32(planet_far(fleet->planet_id)), player, PLANET_SEEN);
    int16_t range = CALLS(fleet_ratings_maybe, ARG32(fleet_at), bp_near(INNER_AT), bp_near(CLOAK_LEFT_AT), bp_near(POWERS_AT));
    int16_t inner = BP_LOCAL(int16_t, INNER_AT);
    uint16_t powers = BP_LOCAL(uint16_t, POWERS_AT);
    struct Sight sight = new_sight(player, fleet->xy, range < 0 ? 0 : range, inner);
    sight.cloak_left = BP_LOCAL(uint16_t, CLOAK_LEFT_AT);
    sight.sees_fleet_cargo = (powers & SEES_FLEET_CARGO) != 0;
    sight.finds_large_fields = true;
    show_fleets_in_sight(&sight);
    show_objects_in_sight(&sight);
    if ((powers & SEES_PLANET_CARGO) != 0 && in_orbit) CALL(show_planet_to_player, ARG32(planet_far(fleet->planet_id)), player, WITH_CARGO);
    if (inner <= 0) continue;
    sight = new_sight(player, fleet->xy, inner, inner);
    show_planets_in_sight(&sight);
  }
  FRAME_LEAVE();
}

static struct Sight sight_of_planet(uint16_t player, uint16_t n, int16_t inner_at)
{
  int16_t range = CALLS(planet_scanner_range, ARG32(planet_far(n)), bp_near(inner_at));
  return new_sight(player, planet_position(FAR_AT(struct Planet, planet_far(n))->id), range, BP_LOCAL(int16_t, inner_at));
}
static bool is_planet_of(uint16_t player, uint16_t n) { return FAR_AT(struct Planet, planet_far(n))->owner == player; }
static void show_step(uint16_t player)
{
  if (player != NO_PLAYER) CALL(set_progress, PROGRESS_STEP);
}
/* The Interstellar Traveler's stargates look at the planets with a stargate that they reach. */
static void show_planets_with_gates(const struct Sight *sight)
{
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const struct Planet *planet = FAR_AT(struct Planet, planet_far(n));
    if (is_planet_shown(planet) || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) continue;
    if (CALL16(stargate_range, ARG32(planet_far(n)), 0, 0) == 0) continue;
    if (sight->range < NO_LIMIT && (!is_in_range(sight, planet_position(planet->id)) || !sees_starbase(sight, planet))) continue;
    CALL(show_planet_to_player, ARG32(planet_far(n)), sight->player, PLANET_SEEN);
  }
}
/* The reach of the stargate of each starbase design. Answers whether there is one. */
static bool find_gates(uint16_t player, int16_t *reach)
{
  bool has_gates = false;
  for (uint16_t n = 0; n < STARBASE_DESIGNS_PER_PLAYER; n++) {
    if ((FAR_AT(struct ShipDesign, design_far(DS_SB_DESIGNS, player, n))->flags & DESIGN_FLAG_FREE) != 0) continue;
    reach[n] = CALLS(stargate_range, ARG32(0), player, n);
    if (reach[n] > 0) has_gates = true;
  }
  return has_gates;
}

/* mark_what_planets_see: mark the fleets, things on the map and planets that the scanners of a player's planets reach.
 * Tag: 14:0x6340 FUN_1068_6340, FAR CDECL (player); no result. */
DECOMP(14, 0x6340, mark_what_planets_see, FAR_CDECL)
void mark_what_planets_see(uint16_t player)
{
  enum { FRAME = 106, INNER_AT = -34 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t reach[PLANET_STARBASE_DESIGN_MASK + 1] = {0};
  bool has_gates = primary_trait(player) == PRIMARY_TRAIT_INTERSTELLAR_TRAVELER && find_gates(player, reach);
  show_step(player);
  for (uint16_t n = 0; n < g_planet_count; n++) {
    if (!is_planet_of(player, n)) continue;
    struct Sight sight = sight_of_planet(player, n, INNER_AT);
    show_fleets_in_sight(&sight);
  }
  show_step(player);
  for (uint16_t n = 0; n < g_planet_count; n++) {
    if (!is_planet_of(player, n)) continue;
    struct Sight sight = sight_of_planet(player, n, INNER_AT);
    show_objects_in_sight(&sight);
  }
  show_step(player);
  for (uint16_t n = 0; n < g_planet_count; n++) {
    if (!is_planet_of(player, n)) continue;
    struct Sight sight = sight_of_planet(player, n, INNER_AT);
    const struct Planet *planet = FAR_AT(struct Planet, planet_far(n));
    int16_t range = reach[planet->starbase & PLANET_STARBASE_DESIGN_MASK];
    if (!has_gates || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0 || range <= 0) continue;
    sight = new_sight(player, sight.place, range, range);
    show_planets_with_gates(&sight);
  }
  show_step(player);
  for (uint16_t n = 0; n < g_planet_count; n++) {
    if (!is_planet_of(player, n)) continue;
    struct Sight sight = sight_of_planet(player, n, INNER_AT);
    int16_t inner = BP_LOCAL(int16_t, INNER_AT);
    if (inner <= 0) continue;
    sight = new_sight(player, sight.place, inner, inner);
    show_planets_in_sight(&sight);
  }
  FRAME_LEAVE();
}

/* A packet of the Packet Physics race scans as far as its warp squared, into planets too. */
static void show_what_packets_see(uint16_t player)
{
  enum { BYTE_BITS = 8 };
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    struct MapObject *packet = FAR_AT(struct MapObject, object_far(n));
    if (map_object_kind(packet->owner_kind_bits) != MAPOBJ_KIND_PACKET || map_object_owner(packet->owner_kind_bits) != player) continue;
    if ((packet->packet_target >> BYTE_BITS & MAPOBJ_PACKET_WARP_MASK) == 0) continue; /* salvage */
    packet->packet_target |= PACKET_SEEN;
    int16_t warp = (int16_t)MAPOBJ_PACKET_WARP(packet->packet_target >> BYTE_BITS), range = (int16_t)(warp * warp);
    struct Sight sight = new_sight(player, packet->xy, range, range);
    show_fleets_in_sight(&sight);
    show_objects_in_sight(&sight);
    show_planets_in_sight(&sight);
  }
}
/* The minefields of the Space Demolition race see the fleets in them; the cloak is the chance to stay unseen. */
static void show_what_minefields_see(uint16_t player)
{
  enum { SEEN = 3 };
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    const struct MapObject *field = FAR_AT(struct MapObject, object_far(n));
    if (map_object_kind(field->owner_kind_bits) != MAPOBJ_KIND_MINEFIELD || map_object_owner(field->owner_kind_bits) != player) continue;
    struct Sight sight = new_sight(player, field->xy, 0, 0);
    for (uint16_t k = 0; (int16_t)k < (int16_t)g_fleet_count && fleet_table_entry(k) != 0; k++) {
      uint32_t fleet_at = fleet_table_entry(k);
      const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
      if ((fleet->flags & (GOES_INTO_FILE | FLEET_FLAG_EMPTY)) != 0 || fleet->planet_id != FLEET_IN_DEEP_SPACE) continue;
      if (distance_squared(&sight, fleet->xy) > field->mine_count) continue;
      int16_t cloak = CALLS(fleet_cloak_percent, ARG32(fleet_at));
      if (cloak != 0 && CALLS(random_below, PERCENT) < cloak) continue;
      CALL(show_fleet_to_player, ARG32(fleet_at), SEEN);
    }
  }
}

/* mark_what_trait_shows: mark what the packets of a Packet Physics race or the minefields of a Space Demolition race see.
 * Tag: 14:0x6bc0 FUN_1068_6bc0, FAR CDECL (player); no result. */
DECOMP(14, 0x6bc0, mark_what_trait_shows, FAR_CDECL)
void mark_what_trait_shows(uint16_t player)
{
  enum { FRAME = 58 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t trait = primary_trait(player);
  if (trait == PRIMARY_TRAIT_PACKET_PHYSICS) show_what_packets_see(player);
  else if (trait == PRIMARY_TRAIT_SPACE_DEMOLITION) show_what_minefields_see(player);
  FRAME_LEAVE();
}

/* The designs of another player: those seen in a battle go into the file with all that is known, those of the ships and starbases in sight up to `version`. */
static void mark_designs_of(uint16_t owner, uint16_t tables, uint16_t count, uint16_t player, uint8_t version)
{
  for (uint16_t n = 0; n < count; n++) {
    struct ShipDesign *design = FAR_AT(struct ShipDesign, design_far(tables, owner, n));
    bool is_known = (design->seen_by_players & bit_of_player(player)) != 0;
    if (!is_known && (design->flags & GOES_INTO_FILE) == 0) continue;
    design->flags |= GOES_INTO_FILE;
    design->version = is_known ? FORM_WITH_ALL : version;
    show_names(player_row(owner));
    count_design(player_row(owner), tables);
  }
}

/* mark_known_designs: mark the designs of the other players that the player knows, and count them.
 * Tag: 14:0x71a4 FUN_1068_71a4, FAR CDECL (player); no result. A War Monger knows every design at sight. */
DECOMP(14, 0x71a4, mark_known_designs, FAR_CDECL)
void mark_known_designs(uint16_t player)
{
  enum { FRAME = 18 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint8_t version = primary_trait(player) == PRIMARY_TRAIT_WAR_MONGER ? FORM_WITH_ALL : DESIGN_KNOWN;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_player_count; n++) {
    if (n == player) continue;
    struct Player *row = player_row(n);
    row->design_count = 0;
    mark_designs_of(n, DS_SHIP_DESIGNS, SHIP_DESIGNS_PER_PLAYER, player, version);
    row->fleet_and_sb_counts &= PLAYER_FLEET_COUNT_MASK;
    mark_designs_of(n, DS_SB_DESIGNS, STARBASE_DESIGNS_PER_PLAYER, player, version);
  }
  FRAME_LEAVE();
}
