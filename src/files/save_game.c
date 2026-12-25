/* Decompiled code segment 14, part of it: writing files. The rest of the segment: files/load_game.c, files/visibility.c.
 * Oracle: the original machine code, diffed by tests/scenarios/files/test_load_game.c. */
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
  uint32_t waypoint = further(fleet->waypoints, sizeof(struct ListHeader));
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
  enum { FRAME = 270, BUFFER_AT = -270, SIZE_AT = -6, SHORT_RECORD = 8, RELATIONS_AT = offsetof(struct Player, relations) };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Player *player = &NEAR_AT(struct Player, row);
  if (buffer == 0) buffer = bp_near(BUFFER_AT);
  if ((player->turn_flags & PLAYER_TURN_OUT) != 0) player->record_flags |= PLAYER_RECORD_LONG_MASK;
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
  uint32_t named = design->version == FORM_WITH_ALL ? design_at : CALL(hull_by_number, design->hull);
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
  for (uint16_t n = 0; n < MINERAL_COUNT; n++) at = put_amount(planet->mineral_fraction[n], n, &codes, at);
  NEAR_AT(uint8_t, codes_at) = (uint8_t)codes;
  for (uint16_t n = 0; n < sizeof planet->mineral_concentration; n++) at = put_byte(planet->mineral_concentration[n], at);
  for (uint16_t n = 0; n < sizeof planet->env_current; n++) at = put_byte(planet->env_current[n], at);
  if (memcmp(planet->env_current, planet->env_original, sizeof planet->env_current) != 0) {
    head->contents |= FILE_WAS_TERRAFORMED;
    for (uint16_t n = 0; n < sizeof planet->env_original; n++) at = put_byte(planet->env_original[n], at);
  }
  return planet->owner == OWNER_NONE ? at : put_word(planet->population_estimate, at);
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
enum { FLEET_IN_MESSAGE = 32768, FLEET_IS_CHASED = FLEET_FLAG_ORDERED };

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
    if (CALL16(fleet_is_target, ARG32(other_at), target, 0) == 0) continue;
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
  if (FAR_AT(struct ListHeader, hunter->waypoints)->capacity <= (int16_t)(hunter->waypoint_count + 1))
    hunter->waypoints = CALL(typed_array_resize, ARG32(hunter->waypoints), hunter->waypoint_count + 2);
  uint32_t second_at = further(hunter->waypoints, sizeof(struct ListHeader) + sizeof(struct Waypoint)), third_at = further(second_at, sizeof(struct Waypoint));
  if ((int16_t)hunter->waypoint_count > 1) CALL(crt_far_memmove, ARG32(third_at), ARG32(second_at), (hunter->waypoint_count - 1) * sizeof(struct Waypoint));
  struct Waypoint *here = FLEET_WAYPOINT(hunter->waypoints, 0), *second = FAR_AT(struct Waypoint, second_at), *third = FAR_AT(struct Waypoint, third_at);
  bool is_alone = hunter->waypoint_count == 1;
  if (is_alone) {
    memset(second, 0, sizeof *second);
    second->flags = WAYPOINT_TASK_NOT_DONE | WAYPOINT_TASK_PATROL;
    second->patrol_warp = here->patrol_warp;
    second->patrol_range = here->patrol_range;
  }
  uint16_t warp = second->patrol_warp != 0 ? second->patrol_warp : CALL16(fleet_best_warp, ARG32(hunter_at), 0);
  set_waypoint_bits(second, WAYPOINT_WARP_MASK, (uint16_t)(warp << WAYPOINT_WARP_SHIFT));
  if (is_alone && (hunter->flags & FLEET_FLAG_REPEATS_ORDERS) != 0) {
    *third = *here;
    warp = CALL16(fleet_best_warp, ARG32(hunter_at), 0);
    set_waypoint_bits(third, WAYPOINT_WARP_MASK, (uint16_t)(warp << WAYPOINT_WARP_SHIFT));
    hunter->waypoint_count++;
    FAR_AT(struct ListHeader, hunter->waypoints)->count++;
  }
  second->x = prey->x;
  second->y = prey->y;
  aim_waypoint(second, WAYPOINT_TARGET_FLEET, prey->id);
  hunter->waypoint_count++;
  FAR_AT(struct ListHeader, hunter->waypoints)->count++;
  CALL(add_message, player, ON_THE_HUNT, hunter->id | FLEET_IN_MESSAGE, hunter->id, prey->id, 0, 0, 0, 0, 0);
}

/* A fleet on patrol goes after a fleet of the enemy that is near enough. */
static void patrol(uint16_t player, uint32_t fleet_at)
{
  enum { FARTHEST = 100000000, RANGE_UNIT = 50, RANGE_ALL = 550, EVERYWHERE = 10000 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  const struct Waypoint *here = FLEET_WAYPOINT(fleet->waypoints, 0), *next = FLEET_WAYPOINT(fleet->waypoints, 1);
  bool has_next = (int16_t)fleet->waypoint_count > 1;
  if ((here->flags & WAYPOINT_TASK_MASK) != WAYPOINT_TASK_PATROL) return;
  if (has_next && (next->flags & WAYPOINT_TARGET_MASK) == WAYPOINT_TARGET_FLEET) return; /* it is after one */
  bool returns = fleet->planet_id == FLEET_IN_DEEP_SPACE && has_next && (fleet->flags & FLEET_FLAG_REPEATS_ORDERS) != 0;
  int32_t best = FARTHEST;
  bool is_free = false;
  uint32_t prey = find_prey(player, fleet_at, returns ? waypoint_xy(next) : fleet->xy, &best, &is_free);
  if (is_free && (g_program_flags_b & FLAG_B_TUTORIAL) == 0) FAR_AT(struct Fleet, prey)->flags |= FLEET_IS_CHASED;
  uint16_t range = (uint16_t)((here->patrol_range + 1) * RANGE_UNIT);
  if (range == RANGE_ALL) range = EVERYWHERE;
  if (prey != 0 && best != 0 && square((int16_t)range) >= best) add_chase(player, fleet_at, prey);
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
  return (player_row(player)->turn_flags & PLAYER_TURN_OUT) != 0;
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
    CALL(write_block, BLK_PROD_QUEUE, FAR_AT(struct ListHeader, planet->queue)->count * sizeof(struct ProdItem),
         ARG32(further(planet->queue, sizeof(struct ListHeader))));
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
  enum { FIRST_PUBLIC_TURN = 20 };
  if (player == NO_PLAYER || g_score_table == 0) return;
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++) {
    bool are_public = (g_game_flags & GAME_PUBLIC_SCORES) != 0 && g_current_turn >= FIRST_PUBLIC_TURN;
    if ((g_program_flags_c & FLAG_C_GAME_OVER) != 0 || other == player || is_out_of_the_game(other) || are_public)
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
  CALL(show_message_planets, player);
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
  enum { FRAME = 16, HEADER_AT = -16, DS_SIGNATURE = 2524, VERSION_2_81_10 = 10794, SALTS = 2000, SALT_SHIFT = 5, GAME_FLAGS_SHIFT = 12, GAME_FLAGS = 7 << FILE_GAME_FLAGS_SHIFT
         };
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
  if ((g_program_flags_a & FLAG_A_TURN_IN) != 0) flags |= FILE_TURNED_IN;
  if ((g_program_flags_a & FLAG_A_HOSTING) != 0) flags |= FILE_IN_USE;
  if (kind == HOST_FILE && (g_program_flags_c & FLAG_C_GAME_OVER) != 0) flags |= FILE_GAME_OVER;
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
  CALL(crt_lseek, g_read_file_handle, ARG32((uint32_t)(int32_t)back), FROM_HERE);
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
      case SUBMITTED: is_new = set_file_mark(header, FILE_TURNED_IN, value); break;
      case HAS_YEARS: is_new = set_file_mark(header, FILE_HAS_YEARS, value); break;
      case IS_COMPUTER: {
        enum ComputerMark change = change_computer_mark(player, value, SEED_A_AT, SEED_B_AT);
        is_refused = change == COMPUTER_MARK_REFUSED;
        is_new = change == COMPUTER_MARK_CHANGED && kind == TURN_FILE;
        if (is_new) header->flags &= (uint16_t)~FILE_TURNED_IN;
        break;
      }
      default: break;
    }
    if (is_new) {
      CALL(crt_lseek, g_read_file_handle, ARG32(0), FROM_START);
      CALL(write_block, BLK_FILE_HEADER, sizeof *header, ARG32(bp_far(HEADER_AT)));
    }
    answer = !is_refused;
  }
  if ((kind & LAST_YEAR) != 0 && answer != 0) CALL(crt_lseek, g_read_file_handle, ARG32(0), FROM_END);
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
  if (size != 0 && _lwrite((HFILE16)g_read_file_handle, from, size) != size) {
    CALL(show_message, CANNOT_WRITE, SHOWN_AS_ERROR);
    CALL(crt_longjmp, g_catch_buffer, NO_FILE);
  }
  FRAME_LEAVE();
}
