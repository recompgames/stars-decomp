/* Decompiled code segment 7 (NE segment 7, selector 0x0038): the access to planets, fleets and map objects, their names, and the calculations about fleets,
 * designs and planets.
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg07.c. */
#include <string.h>

#include "runtime/fp80.h"
#include "src/crt34.h"
#include "src/pane.h"
#include "src/stars.h"
#include "src/ui.h"

enum { NONE = 0xffff /* no planet, player, fleet, slot */, FLEETS_LINKED = 4 /* g_command_line_flags_maybe: Fleet.next is valid */, TUTORIAL = 8 /* g_ui_flags_b_maybe */ };
enum { KIND_NOTHING = 0 };
enum { REPORT_PLANETS = 0, REPORT_FLEETS = 1, REPORT_COUNT_CHANGED = 2 };         /* for report_changed */
enum { FLEET_ID_BITS = 0x1fff, FLEET_PLAYER_SHIFT = 9, FLEET_PLAYER_MASK = 0x1e00, FLEET_NUMBER_MASK = 0x1ff }; /* Fleet.id = the player and a number */
enum { MANY_DESIGNS = 0x2000 /* a name code: the fleet has more than one design */, TEXT_FLEET = 1241 };
enum { FLEET_HEAP = 5, FLEET_TABLE_HEAP = 6, NAME_HEAP = 1 };

static bool making_turns(void) { return (g_ui_flags_a_maybe & 2) != 0; }
static struct Fleet *fleet_record(uint32_t fleet) { return FAR_AT(struct Fleet, fleet); }
static uint16_t player_at(uint16_t player) { return (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)); }
static uint32_t planet_at(uint16_t n) { return MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + n * sizeof(struct Planet))); }
static uint32_t map_object_at(uint16_t n) { return MK_FP(g_map_objects_segment_maybe, (uint16_t)(g_map_objects + n * sizeof(struct MapObject))); }
/* How many map objects to walk through: none when the end of the array is past its segment. */
static uint16_t map_objects(void) { return FP_OFF(map_object_at(g_map_object_count)) > g_map_objects ? g_map_object_count : 0; }
static struct ShipDesign *design_of_fleet(const struct Fleet *fleet, uint16_t n) { return FAR_AT(struct ShipDesign, player_ship_design(fleet->owner, n)); }
static uint16_t primary_trait(uint16_t player) { return CALL16(race_attribute, player_at(player), RACE_ATTR_PRIMARY_TRAIT); }
static bool has_trait(uint16_t player, uint16_t trait) { return CALL16(race_has_trait, player_at(player), trait) != 0; }
static void tell_tutorial(void)
{
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0 && g_current_player == 0) CALL(next_tutorial_step);
}
/* -1, 0 or 1. */
static uint16_t sign_of(int32_t difference) { return (uint16_t)(difference < 0 ? -1 : difference > 0); }

/* Lists (production queues and waypoints): a ListHeader and the elements behind it. */
static struct ListHeader *list_header(uint32_t list) { return FAR_AT(struct ListHeader, list); }
static void copy_list(uint32_t to, uint32_t from, uint16_t element_size)
{
  memcpy(list_header(to) + 1, list_header(from) + 1, (uint16_t)(list_header(from)->count * element_size));
  list_header(to)->count = list_header(from)->count;
}
/* The list `to`, made, made larger or freed as needed, with what is in `from`. */
static uint32_t refill_list(uint32_t to, uint32_t from, uint16_t element_size)
{
  if (from == 0) {
    if (to != 0) CALL(typed_array_free, ARG32(to));
    return 0;
  }
  if (to == 0) to = CALL(typed_array_alloc, element_size, list_header(from)->capacity, 0);
  else if (list_header(from)->count > list_header(to)->capacity) to = CALL(typed_array_resize, ARG32(to), list_header(from)->capacity);
  copy_list(to, from, element_size);
  return to;
}
enum { QUEUE_ENTRY_SIZE = 4 };

/* planet_by_id: the far pointer to the planet with an id, or 0.
 * Tag: 7:0x01e4 FUN_1030_01e4, FAR CDECL (id); DX:AX = the pointer. The table is sorted by id; when it holds all planets of the game the id is the index. */
DECOMP(7, 0x01e4, planet_by_id, FAR_CDECL)
uint32_t planet_by_id(int16_t id)
{
  if (id < 0 || id >= (int16_t)g_planet_count_in_game) return 0;
  if (g_planet_count_in_game == g_planet_count) return planet_at((uint16_t)id);
  int16_t below = -1, above = (int16_t)g_planet_count;
  while (below + 1 < above) {
    const int16_t middle = (int16_t)(above + below) >> 1;
    const uint32_t planet = planet_at((uint16_t)middle);
    const int16_t found = (int16_t)FAR_AT(struct Planet, planet)->id;
    if (found == id) return planet;
    if (found < id) below = middle;
    else above = middle;
  }
  return 0;
}

/* map_object_by_id: the far pointer to the map object with an id, or 0.
 * Tag: 7:0x01a0 FUN_1030_01a0, FAR CDECL (id); DX:AX = the pointer. */
DECOMP(7, 0x01a0, map_object_by_id, FAR_CDECL)
uint32_t map_object_by_id(uint16_t id)
{
  for (uint16_t n = 0; n < map_objects(); n++)
    if (FAR_AT(struct MapObject, map_object_at(n))->id_kind == id) return map_object_at(n);
  return 0;
}

/* map_object_record_io: read a map object into a buffer, or write one back.
 * Tag: 7:0x0598 FUN_1030_0598, FAR CDECL (id, or -1 to write; buffer: near pointer); AX = 1 when there is such an object. */
DECOMP(7, 0x0598, map_object_record_io, FAR_CDECL)
uint16_t map_object_record_io(int16_t id, uint16_t buf)
{
  FRAME_ENTER_REGS(4, 2);
  uint32_t found = 0;
  if ((int16_t)g_map_object_count > 0) {
    const bool write = id < 0;
    found = map_object_by_id(write ? NEAR_AT(uint16_ua, buf) : (uint16_t)id);
    if (found != 0 && buf != 0) {
      struct MapObject *object = FAR_AT(struct MapObject, found), *copy = &NEAR_AT(struct MapObject, buf);
      if (write) {
        CALL(log_map_object_changes, ARG32(found), buf);
        memcpy(object, copy, sizeof *object);
        tell_tutorial();
      } else {
        memcpy(copy, object, sizeof *copy);
      }
    }
  }
  FRAME_LEAVE();
  return found != 0;
}

/* fleet_slot_damage: the damage that the ships of one design of a fleet have, in points of armor.
 * Tag: 7:0x0526 FUN_1030_0526, FAR CDECL (fleet: far pointer, design slot); DX:AX = the points. */
DECOMP(7, 0x0526, fleet_slot_damage, FAR_CDECL)
uint32_t fleet_slot_damage(uint32_t fleet, uint16_t slot)
{
  enum { TENTH = 10, REST = 5000 /* percent (100) times the 500 parts of the armor, without the tenth */ };
  const uint16_ua *damages = fleet_record(fleet)->damage, *ships = fleet_record(fleet)->ship_count;
  const uint16_t damage = damages[slot], armor = design_of_fleet(fleet_record(fleet), slot)->strength;
  const int16_t hurt = (int16_t)((damage & FLEET_DAMAGE_PCT_MASK) * armor) / TENTH;
  return (uint32_t)((int16_t)(hurt * (damage >> FLEET_DAMAGE_SHIFT)) * (int16_t)ships[slot] / REST);
}

/* planet_copy_with_queue: copy a planet and its production queue into a buffer that has a queue of its own.
 * Tag: 7:0x0092 FUN_1030_0092, FAR CDECL (from: far pointer, to: near pointer); AX = 1. */
DECOMP(7, 0x0092, planet_copy_with_queue, FAR_CDECL)
uint16_t planet_copy_with_queue(uint32_t src, uint16_t dst)
{
  FRAME_ENTER_REGS(10, 2);
  struct Planet *copy = &NEAR_AT(struct Planet, dst);
  const uint32_t queue = copy->queue;
  memcpy(copy, FAR_AT(struct Planet, src), sizeof *copy);
  copy->queue = queue;
  copy->queue = refill_list(queue, FAR_AT(struct Planet, src)->queue, QUEUE_ENTRY_SIZE);
  FRAME_LEAVE();
  return 1;
}

/* Bring the queue of a planet in the table up to date with that of the buffer. */
static void write_queue(struct Planet *planet, const struct Planet *copy)
{
  enum { ROOM = 2 };
  if (planet->queue == copy->queue) return;
  if (copy->queue == 0) {
    CALL(typed_array_free, ARG32(planet->queue));
    planet->queue = 0;
    return;
  }
  const uint8_t count = list_header(copy->queue)->count;
  if (planet->queue == 0) planet->queue = CALL(typed_array_alloc, QUEUE_ENTRY_SIZE, count, 0);
  if (list_header(planet->queue)->capacity < count) planet->queue = CALL(typed_array_resize, ARG32(planet->queue), (uint16_t)(count + ROOM));
  copy_list(planet->queue, copy->queue, QUEUE_ENTRY_SIZE);
}
/* planet_record_io: read a planet into a buffer, or write one back.
 * Tag: 7:0x0358 FUN_1030_0358, FAR CDECL (id, or -1 to write; buffer: near pointer); AX = 1 when there is such a planet.
 * The buffer of the selected planet has its own copy of the queue. */
DECOMP(7, 0x0358, planet_record_io, FAR_CDECL)
uint16_t planet_record_io(int16_t id, uint16_t buf)
{
  FRAME_ENTER_REGS(4, 2);
  const bool write = id < 0;
  uint32_t found = 0;
  if ((int16_t)g_planet_count > 0) {
    if (write) id = NEAR_AT(int16_ua, buf);
    if (write && id == -1) {
      CALL(log_planet_changes, 0, 0, buf);
      FRAME_LEAVE();
      return 1;
    }
    found = planet_by_id(id);
  }
  if (found != 0 && buf != 0) {
    struct Planet *planet = FAR_AT(struct Planet, found), *copy = &NEAR_AT(struct Planet, buf);
    if (write) {
      CALL(report_changed, REPORT_PLANETS, 0);
      CALL(log_planet_changes, ARG32(found), buf);
      write_queue(planet, copy);
      memcpy(planet, copy, offsetof(struct Planet, queue));
      tell_tutorial();
    } else if (buf == DS_CURSOR_PLANET) {
      CALL(planet_copy_with_queue, ARG32(found), buf);
    } else {
      memcpy(copy, planet, sizeof *copy);
    }
  }
  FRAME_LEAVE();
  return found != 0;
}

/* selection_planet_io: read the selected planet into a buffer.
 * Tag: 7:0x0000 FUN_1030_0000, FAR CDECL (buffer: near pointer); AX = 1, or 0 when no planet is selected. */
DECOMP(7, 0x0000, selection_planet_io, FAR_CDECL)
uint16_t selection_planet_io(uint16_t buf)
{
  FRAME_ENTER(0);
  const uint16_t result = g_selection_mode == KIND_PLANET ? CALL16(planet_record_io, g_selected_planet, buf) : 0;
  FRAME_LEAVE();
  return result;
}

/* Select what is at a position: a fleet of the player, a planet, salvage, or a fleet of somebody else. */
enum { SELECT_FRAME = 34, SELECT_HIT_AT = -30 };
static void select_at_position(uint32_t position)
{
  enum { SALVAGE_KEY = 'v' };
  uint16_t other_fleet = NONE;
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    const uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = fleet_record(at);
    if (fleet->xy != position) continue;
    if (fleet->owner == g_current_player) {
      CALL(show_fleet, 0, fleet->id);
      return;
    }
    if (other_fleet == NONE) other_fleet = fleet->id;
  }
  for (int16_t n = 0; n < (int16_t)g_planet_count_in_game; n++) {
    if (planet_position((uint16_t)n) != position) continue;
    CALL(show_planet, 0, (uint16_t)n);
    return;
  }
  const struct NearestHit *hit = &BP_LOCAL(struct NearestHit, SELECT_HIT_AT);
  BP_LOCAL(struct NearestHit, SELECT_HIT_AT).waypoint = NONE;
  if (CALL16(find_nearest_object, ARG32(position), NEAREST_MAP_OBJECTS, bp_near(SELECT_HIT_AT)) != 0 && hit->first_kind == NEAREST_MAP_OBJECTS && hit->map_object != NONE) {
    const struct MapObject *object = FAR_AT(struct MapObject, map_object_at(hit->map_object));
    if (map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_PACKET && (object->packet_target >> 8 & MAPOBJ_PACKET_WARP_MASK) == 0) {
      CALL(select_place, bp_near(SELECT_HIT_AT), 1);
      CALL(scroll_into_view, ARG32(hit->position), 1);
      UpdateWindow(g_hwnd_map);
      SendMessage(g_hwnd_map, WM_CHAR, SALVAGE_KEY, 0);
      return;
    }
  }
  if (other_fleet != NONE) CALL(show_fleet, 0, other_fleet);
}
/* select_at_place: select what a message or a report points at.
 * Tag: 7:0x063e FUN_1030_063e, FAR CDECL (place: near pointer to two words); no result.
 * The place is a position (x, y), or -1 and a planet id, or -1 and a fleet id with bit 15. */
DECOMP(7, 0x063e, select_at_place, FAR_CDECL)
void select_at_place(uint16_t place)
{
  enum { FLEET_MARK = 32768 };
  FRAME_ENTER_REGS(SELECT_FRAME, 1);
  const uint32_t position = NEAR_AT(uint32_ua, place);
  const uint16_t thing = (uint16_t)(position >> 16);
  if ((uint16_t)position != NONE) select_at_position(position);
  else if ((thing & FLEET_MARK) != 0) CALL(show_fleet, 0, (uint16_t)(thing & ~FLEET_MARK));
  else select_at_position(planet_position(thing));
  FRAME_LEAVE();
}

/* The parts of a design whose effect depends on more than their record. */
enum { ITEM_FIELDED_KELARIUM = 6 /* PARTS_ARMOR */, ITEM_CROBY_SHARMOR = 3 /* PARTS_SHIELDS */, ITEM_RETRO_BOMB = 9 /* PARTS_BOMBS */, LAST_NORMAL_BOMB = 4,
       ITEM_ORBITAL_CONSTRUCTION = 1 /* PARTS_MECHANICAL */, FIRST_CAPACITOR = 12, LAST_CAPACITOR = 13, ITEM_TACHYON_DETECTOR = 15 /* PARTS_ELECTRICAL */ };

/* design_battle_rating: how strong a design is in a battle, for the computer players and the score.
 * Tag: 7:0x079e FUN_1030_079e, FAR CDECL (design: far pointer); DX:AX = the rating.
 * Beams count with their range, a sapper for a third, and grow with the capacitors (at most to 255%) and the battle speed. */
DECOMP(7, 0x079e, design_battle_rating, FAR_CDECL)
uint32_t design_battle_rating(uint32_t design)
{
  enum { FRAME = 38, PART_AT = -34, WHOLE = 1000, MOST_PERCENT = 255, NORMAL_SPEED = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t beams = 0, torpedoes = 0, bombs = 0;
  int32_t capacitors = WHOLE;
  const struct ShipDesign *ship = FAR_AT(struct ShipDesign, design);
  const struct PartQuery *part = &BP_LOCAL(struct PartQuery, PART_AT);
  for (uint16_t n = 0; n < ship->slot_count; n++) {
    const struct DesignSlot *slots = ship->slots;
    BP_LOCAL(struct DesignSlot, PART_AT) = slots[n];
    const uint8_t count = part->part.count;
    if (count == 0 || CALL16(check_item_usable, bp_near(PART_AT)) == 0) continue;
    const struct PartData *data = FAR_AT(struct PartData, part->record);
    switch (part->part.category) {
    case PARTS_BEAMS: {
      const int32_t strength = (int32_t)((uint32_t)((int16_t)(data->value + 3) * data->power) * count) / 4;
      beams += (uint32_t)((data->kind & BEAM_KIND_SAPPER) != 0 ? strength / 3 : strength);
      break;
    }
    case PARTS_TORPEDOES: torpedoes += (uint32_t)((int32_t)((uint32_t)((int16_t)(data->value - 2) * data->power) * count) / 2); break;
    case PARTS_BOMBS: bombs += (uint16_t)((uint16_t)(data->power + data->initiative) * count * 2); break;
    case PARTS_ELECTRICAL:
      if (part->part.item != FIRST_CAPACITOR && part->part.item != LAST_CAPACITOR) break;
      for (uint16_t left = count; left != 0; left--) capacitors = (int32_t)((uint32_t)(data->value + 100) * (uint32_t)capacitors) / 100;
      break;
    default: break;
    }
  }
  if (capacitors != WHOLE) {
    const int32_t percent = capacitors / 10 > MOST_PERCENT ? MOST_PERCENT : capacitors / 10;
    beams = (uint32_t)((int32_t)((uint32_t)percent * beams) / 100);
  }
  const int16_t faster = (int16_t)(CALL16(battle_speed, 0, 0, 0, 0, 0, 0, ARG32(design)) - NORMAL_SPEED);
  beams += (uint32_t)((int32_t)((uint32_t)(int32_t)faster * beams) / 10);
  FRAME_LEAVE();
  return beams + torpedoes + bombs;
}

/* refresh_design_ratings: store the battle rating in every ship design of every player.
 * Tag: 7:0x09ae FUN_1030_09ae, FAR CDECL (); no result. */
DECOMP(7, 0x09ae, refresh_design_ratings, FAR_CDECL)
void refresh_design_ratings(void)
{
  FRAME_ENTER_REGS(10, 2);
  for (int16_t player = 0; player < (int16_t)g_player_count; player++) {
    if (NEAR_AT(uint32_ua, DS_SHIP_DESIGNS + player * sizeof(uint32_t)) == 0) continue;
    for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
      const uint32_t design = player_ship_design((uint16_t)player, n);
      if ((FAR_AT(struct ShipDesign, design)->flags & DESIGN_FLAG_FREE) == 0) FAR_AT(struct ShipDesign, design)->rating = CALL(design_battle_rating, ARG32(design));
    }
  }
  FRAME_LEAVE();
}

/* design_shield_strength: the shields of a design for one player.
 * Tag: 7:0x0a0e FUN_1030_0a0e, FAR CDECL (design: far pointer, player); DX:AX = the points, at most 65535.
 * Two armors are shields too; regenerating shields are 40% stronger. */
DECOMP(7, 0x0a0e, design_shield_strength, FAR_CDECL)
uint32_t design_shield_strength(uint32_t design, uint16_t player)
{
  enum { FRAME = 24, PART_AT = -20, KELARIUM_SHIELD = 50, POLY_SHELL_SHIELD = 100, MOST = 65535 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t shields = 0;
  const struct ShipDesign *ship = FAR_AT(struct ShipDesign, design);
  for (uint16_t n = 0; n < ship->slot_count; n++) {
    const struct DesignSlot *slots = ship->slots, slot = slots[n];
    if (slot.category == PARTS_SHIELDS && slot.count != 0) {
      BP_LOCAL(struct DesignSlot, PART_AT) = slot;
      CALL(check_item_usable, bp_near(PART_AT));
      shields += (uint16_t)(slot.count * FAR_AT(struct PartData, BP_LOCAL(struct PartQuery, PART_AT).record)->value);
    } else if (slot.category == PARTS_ARMOR && slot.item == ITEM_FIELDED_KELARIUM) {
      shields += slot.count * KELARIUM_SHIELD;
    } else if (slot.category == PARTS_ARMOR && slot.item == ITEM_MEGA_POLY_SHELL) {
      shields += slot.count * POLY_SHELL_SHIELD;
    }
  }
  if (has_trait(player, RACE_TRAIT_REGENERATING_SHIELDS)) shields += shields * 2 / 5;
  FRAME_LEAVE();
  return shields > MOST ? MOST : shields;
}

/* planet_stargate: the stargate of a planet's starbase.
 * Tag: 7:0x0af8 FUN_1030_0af8, FAR CDECL (planet: far pointer, or 0); AX = the item (0 to 6), or 0xffff. */
DECOMP(7, 0x0af8, planet_stargate, FAR_CDECL)
uint16_t planet_stargate(uint32_t planet)
{
  if (planet == 0) return NONE;
  const struct Planet *record = FAR_AT(struct Planet, planet);
  if ((record->flags & PLANET_FLAG_HAS_STARBASE) == 0) return NONE;
  const struct ShipDesign *base = FAR_AT(struct ShipDesign, player_starbase_design(record->owner, record->starbase & PLANET_STARBASE_DESIGN_MASK));
  const struct DesignSlot *slots = base->slots;
  for (uint16_t n = 0; n < base->slot_count; n++)
    if (slots[n].category == PARTS_ORBITAL && slots[n].count != 0 && slots[n].item <= ITEM_LAST_STARGATE) return slots[n].item;
  return NONE;
}

/* format_player_name: the name of a player for the middle or the start of a sentence, with a verb.
 * Tag: 7:0x0b84 FUN_1030_0b84, FAR CDECL (player, start of a sentence, plural, with "the", verb: 0 none, 1 have, 2 be, row: near pointer to the player or 0);
 * AX = DS:0x5866, the text. A player without a name is "Player n", with 's unless it is plural. */
DECOMP(7, 0x0b84, format_player_name, FAR_CDECL)
uint16_t format_player_name(int16_t player, uint16_t capital, uint16_t plural, uint16_t with_article, uint16_t verb, uint16_t row)
{
  enum { FRAME = 50, NAME_AT = -50, VERB_HAVE = 1, VERB_BE = 2 };
  enum { DS_THE = 1288, DS_NO_NAME = 1293, DS_S = 1301, DS_HAVE = 1303, DS_ARE = 1309, DS_PLAYER_N = 1314, DS_OF = 1324 /* 's */, DS_HAS = 1327, DS_IS = 1332 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint8_t *name = &BP_LOCAL(uint8_t, NAME_AT);
  const struct Player *record = row != 0 ? &NEAR_AT(struct Player, row) : player_row((uint16_t)player);
  const bool named = record->name[0] != 0;
  if (named) {
    const bool has_plural = record->plural_name[0] != 0;
    strcpy((void *)name, with_article != 0 ? LINN(DS_THE) : (void *)"");
    if (with_article != 0 && capital != 0) name[0] = 'T';
    strcat((void *)name, (const void *)(plural != 0 && has_plural ? record->plural_name : record->name));
    uint8_t *last = name + strlen((void *)name) - 1;
    while (*last == ' ' && last >= name) *last-- = 0;
    if (last < name) strcpy((void *)name, LINN(DS_NO_NAME));
    if (plural != 0 && !has_plural) {
      last = name + strlen((void *)name) - 1;
      if (*last != 's' && (*last != 'e' || last[-1] != 's')) strcat((void *)name, LINN(DS_S));
    }
  } else {
    print_int(bp_far(NAME_AT), DS_PLAYER_N, (uint16_t)(player + 1));
    if (plural == 0) strcat((void *)name, LINN(DS_OF));
  }
  if (verb == VERB_HAVE) strcat((void *)name, LINN(named ? DS_HAVE : DS_HAS));
  else if (verb == VERB_BE) strcat((void *)name, LINN(named ? DS_ARE : DS_IS));
  strcpy(LINN(DS_TEXT_BUFFER), (void *)name);
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

/* The bombs of one or more fleets. */
struct Bombs {
  uint32_t normal;        /* tenths of a percent of the colonists */
  uint32_t least;         /* hundreds of colonists that die at least */
  uint32_t installations; /* mines, factories and defenses */
  uint32_t retro;         /* bombs that undo terraforming */
  double spared;          /* the part of the colonists that survives the smart bombs */
};
enum { BOMBS_FRAME = 54, BOMB_AT = -48 };
static void add_bombs(struct Bombs *all, struct DesignSlot slot, int16_t ships)
{
  enum { LEAST_PER_BOMB = 3, MODULE_KILLS = 20, MUNITION_KILLS = 20, MUNITION_INSTALLATIONS = 5 };
  const uint32_t bombs = (uint32_t)ships * slot.count;
  if (slot.category == PARTS_BOMBS) {
    BP_LOCAL(struct DesignSlot, BOMB_AT) = slot;
    CALL(check_item_usable, bp_near(BOMB_AT));
    if (slot.item == ITEM_RETRO_BOMB) {
      all->retro += bombs;
    } else if (slot.count != 0) {
      const struct PartData *bomb = FAR_AT(struct PartData, BP_LOCAL(struct PartQuery, BOMB_AT).record);
      if (bomb->initiative == 0) { /* a smart bomb */
        const Fp80 spares = fp80_add(fp80_mul(fp80_from_i16(bomb->power), fp80_from_f64(-0.001)), fp80_from_f64(1.0));
        Fp80 spared = fp80_from_f64(all->spared);
        for (uint32_t left = bombs; left != 0; left--) spared = fp80_mul(spares, spared);
        all->spared = fp80_to_f64(spared);
      } else {
        all->normal += (uint32_t)(int32_t)bomb->power * bombs;
        all->installations += (uint32_t)(int32_t)bomb->initiative * bombs;
        if (slot.item <= LAST_NORMAL_BOMB) all->least += LEAST_PER_BOMB * bombs;
      }
    }
  } else if (slot.category == PARTS_BEAMS && slot.item == ITEM_MULTI_CONTAINED_MUNITION) {
    all->normal += bombs * MUNITION_KILLS;
    all->installations += bombs * MUNITION_INSTALLATIONS;
    all->least += bombs * LEAST_PER_BOMB;
  } else if (slot.category == PARTS_MECHANICAL && slot.item == ITEM_ORBITAL_CONSTRUCTION) {
    all->least += bombs * MODULE_KILLS;
  }
}
/* fleet_bombs: what the bombs of a fleet, and of the owner's other fleets at the same planet, do.
 * Tag: 7:0x0d6a FUN_1030_0d6a, FAR CDECL (fleet: far pointer; near pointers to: normal, least, smart (tenths of a percent, at most 1000), installations, retro,
 * and a word: more than one fleet); AX = 1 when there is any bomb; x87. Every fleet it counts is marked, so that it does not bomb again. */
DECOMP(7, 0x0d6a, fleet_bombs, FAR_CDECL)
uint16_t fleet_bombs(uint32_t fleet, uint16_t normal, uint16_t least, uint16_t smart, uint16_t installations, uint16_t retro, uint16_t many)
{
  enum { FLEET_FLAG_BOMBED = 16, ALL = 1000 };
  FRAME_ENTER_REGS(BOMBS_FRAME, 2);
  struct Bombs all = {.spared = 1.0};
  uint16_t fleets = 0;
  for (uint32_t at = fleet; at != 0;) {
    struct Fleet *current = fleet_record(at);
    current->flags |= FLEET_FLAG_BOMBED;
    for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
      if (fleet_ships(current, n) <= 0) continue;
      const struct ShipDesign *design = design_of_fleet(current, n);
      const struct DesignSlot *slots = design->slots;
      for (uint16_t k = 0; k < design->slot_count; k++) add_bombs(&all, slots[k], fleet_ships(current, n));
    }
    fleets++;
    at = current->next;
    while (at != 0 && ((fleet_record(at)->flags & FLEET_FLAG_EMPTY) != 0 || fleet_record(at)->owner != current->owner)) at = fleet_record(at)->next;
    if (at == fleet || (at != 0 && fleet_record(at)->planet_id != current->planet_id)) at = 0;
  }
  int32_t killed = fp80_to_i32_ftol(fp80_add(fp80_add(fp80_mul(fp80_from_f64(all.spared), fp80_from_f64(-1000.0)), fp80_from_f64(1000.0)), fp80_from_f64(0.5)));
  if (killed > ALL) killed = ALL;
  NEAR_AT(uint32_ua, normal) = all.normal;
  NEAR_AT(uint32_ua, least) = all.least;
  NEAR_AT(uint32_ua, smart) = (uint32_t)killed;
  NEAR_AT(uint32_ua, installations) = all.installations;
  NEAR_AT(uint32_ua, retro) = all.retro;
  NEAR_AT(uint16_ua, many) = fleets > 1;
  FRAME_LEAVE();
  return all.normal != 0 || all.least != 0 || killed != 0 || all.installations != 0 || all.retro != 0;
}

/* compare_fleets_by_position: for a sort of fleets by their position.
 * Tag: 7:0x13f4 FUN_1030_13f4, FAR CDECL (two near pointers to far pointers to fleets); AX = -1, 0 or 1. */
DECOMP(7, 0x13f4, compare_fleets_by_position, FAR_CDECL)
uint16_t compare_fleets_by_position(uint16_t a, uint16_t b)
{
  return sign_of((int32_t)(fleet_record(NEAR_AT(uint32_ua, a))->xy - fleet_record(NEAR_AT(uint32_ua, b))->xy));
}

/* compare_position_with_fleet: for a search of a position among sorted fleets.
 * Tag: 7:0x1438 FUN_1030_1438, FAR CDECL (position: near pointer, near pointer to a far pointer to a fleet); AX = -1, 0 or 1. */
DECOMP(7, 0x1438, compare_position_with_fleet, FAR_CDECL)
uint16_t compare_position_with_fleet(uint16_t key, uint16_t fleet)
{
  return sign_of((int32_t)(NEAR_AT(uint32_ua, key) - fleet_record(NEAR_AT(uint32_ua, fleet))->xy));
}

/* fleet_by_id: the far pointer to the fleet with an id, or 0.
 * Tag: 7:0x14a8 FUN_1030_14a8, FAR CDECL (id; bits 13 to 15 do not count); DX:AX = the pointer. The table is sorted by id. */
DECOMP(7, 0x14a8, fleet_by_id, FAR_CDECL)
uint32_t fleet_by_id(uint16_t id)
{
  const uint16_t owner = (id & FLEET_PLAYER_MASK) >> FLEET_PLAYER_SHIFT;
  id &= FLEET_ID_BITS;
  int16_t below = -1, above = (int16_t)g_fleet_count;
  for (uint16_t player = 0; player < owner; player++) below = (int16_t)(below + (player_row(player)->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK));
  while (below + 1 < above) {
    const int16_t middle = (int16_t)(above + below) >> 1;
    const uint32_t fleet = fleet_table_entry((uint16_t)middle);
    const int16_t found = (int16_t)fleet_record(fleet)->id;
    if (found == (int16_t)id) return fleet;
    if (found < (int16_t)id) below = middle;
    else above = middle;
  }
  return 0;
}

/* fleet_copy_with_waypoints: copy a fleet and its waypoints into a buffer that has a list of its own.
 * Tag: 7:0x168e FUN_1030_168e, FAR CDECL (from: far pointer, to: near pointer); AX = 1. */
DECOMP(7, 0x168e, fleet_copy_with_waypoints, FAR_CDECL)
uint16_t fleet_copy_with_waypoints(uint32_t src, uint16_t dst)
{
  FRAME_ENTER_REGS(10, 2);
  struct Fleet *copy = &NEAR_AT(struct Fleet, dst);
  const uint32_t waypoints = copy->waypoints;
  memcpy(copy, fleet_record(src), sizeof *copy);
  copy->waypoints = refill_list(waypoints, fleet_record(src)->waypoints, sizeof(struct Waypoint));
  FRAME_LEAVE();
  return 1;
}

/* fleet_record_io: read a fleet into a buffer, or write one back.
 * Tag: 7:0x153e FUN_1030_153e, FAR CDECL (id, or -1 to write; buffer: near pointer); AX = 1 when there is such a fleet.
 * The buffer of the selected fleet has its own copy of the waypoints. */
DECOMP(7, 0x153e, fleet_record_io, FAR_CDECL)
uint16_t fleet_record_io(int16_t id, uint16_t buf)
{
  enum { ROOM = 3 };
  FRAME_ENTER_REGS(4, 2);
  const bool write = id < 0;
  const uint32_t found = (int16_t)g_fleet_count <= 0 ? 0 : fleet_by_id(write ? NEAR_AT(uint16_ua, buf) : (uint16_t)id);
  if (found != 0 && buf != 0) {
    struct Fleet *fleet = fleet_record(found), *copy = &NEAR_AT(struct Fleet, buf);
    if (write) {
      CALL(report_changed, REPORT_FLEETS, 0);
      CALL(log_fleet_changes, ARG32(found), buf);
      if (fleet->waypoints != copy->waypoints) {
        if (list_header(fleet->waypoints)->capacity < (int16_t)copy->waypoint_count)
          fleet->waypoints = CALL(typed_array_resize, ARG32(fleet->waypoints), (uint16_t)(copy->waypoint_count + ROOM));
        copy_list(fleet->waypoints, copy->waypoints, sizeof(struct Waypoint));
      }
      memcpy(fleet, copy, offsetof(struct Fleet, waypoints));
      tell_tutorial();
    } else if (buf == DS_CURRENT_FLEET) {
      CALL(fleet_copy_with_waypoints, ARG32(found), buf);
    } else {
      memcpy(copy, fleet, sizeof *copy);
    }
  }
  FRAME_LEAVE();
  return found != 0;
}

/* selection_fleet_io: read the selected fleet into a buffer.
 * Tag: 7:0x147a FUN_1030_147a, FAR CDECL (buffer: near pointer); AX = 1, or 0 when no fleet is selected. */
DECOMP(7, 0x147a, selection_fleet_io, FAR_CDECL)
uint16_t selection_fleet_io(uint16_t buf)
{
  FRAME_ENTER_REGS(0, 1);
  const uint16_t result = g_selection_mode == KIND_FLEET ? CALL16(fleet_record_io, fleet_record(fleet_table_entry(g_selected_fleet))->id, buf) : 0;
  FRAME_LEAVE();
  return result;
}

/* object_record_io: read or write a planet, a fleet or a map object.
 * Tag: 7:0x1796 FUN_1030_1796, FAR CDECL (kind, id or -1, buffer: near pointer); AX = 1 when there is such a thing. */
DECOMP(7, 0x1796, object_record_io, FAR_CDECL)
uint16_t object_record_io(uint16_t kind, uint16_t id, uint16_t buf)
{
  FRAME_ENTER_REGS(0, 1);
  const uint16_t result = kind == KIND_FLEET ? CALL16(fleet_record_io, id, buf) : kind == KIND_PLANET ? CALL16(planet_record_io, id, buf) : CALL16(map_object_record_io, id, buf);
  FRAME_LEAVE();
  return result;
}

enum { LINK_FRAME = 276, PLACES_AT = -274, KEY_AT = -22, MOST_PLACES = 63 };
#define PLACE(n) BP_LOCAL(uint32_ua, (PLACES_AT + (int16_t)sizeof(uint32_t) * (n))) /* the first fleet of each place, sorted by position */
static void insert_in_ring(uint32_t ring, uint32_t fleet)
{
  fleet_record(fleet)->next = fleet_record(ring)->next;
  fleet_record(ring)->next = fleet;
}
static bool wants_ring(uint32_t fleet) { return (fleet_record(fleet)->flags & FLEET_FLAG_EMPTY) == 0 && fleet_record(fleet)->next == 0; }
/* link_fleets_at_same_place: chain the fleets that are at the same position into rings (Fleet.next); a fleet that is alone points at itself.
 * Tag: 7:0x11d0 FUN_1030_11d0, FAR CDECL (); no result.
 * It remembers 63 places; when they are full, all fleets that still belong to them are linked and it starts with an empty list again. */
DECOMP(7, 0x11d0, link_fleets_at_same_place, FAR_CDECL)
void link_fleets_at_same_place(void)
{
  FRAME_ENTER_REGS(LINK_FRAME, 2);
  const int16_t count = (int16_t)g_fleet_count;
  for (int16_t n = 0; n < count; n++) {
    const uint32_t fleet = fleet_table_entry((uint16_t)n);
    if (fleet == 0) break;
    fleet_record(fleet)->next = 0;
    fleet_record(fleet)->flags &= (uint8_t)~FLEET_FLAG_HANDLED;
  }
  int16_t places = 0;
  for (int16_t n = 0; n < count; n++) {
    const uint32_t fleet = fleet_table_entry((uint16_t)n);
    if (!wants_ring(fleet)) continue;
    const int32_t position = (int32_t)fleet_record(fleet)->xy;
    int16_t k = 0;
    while (k < places && position > (int32_t)fleet_record(PLACE(k))->xy) k++;
    if (k < places && position == (int32_t)fleet_record(PLACE(k))->xy) {
      insert_in_ring(PLACE(k), fleet);
      continue;
    }
    fleet_record(fleet)->next = fleet;
    const int16_t at = (int16_t)(PLACES_AT + k * sizeof(uint32_t));
    if (places > k) CALL(crt_memmove, bp_near((int16_t)(at + sizeof(uint32_t))), bp_near(at), (uint16_t)((places - k) * sizeof(uint32_t)));
    PLACE(k) = fleet;
    places++;
    if (places < MOST_PLACES) continue;
    for (int16_t later = (int16_t)(n + 1); later < count; later++) {
      const uint32_t other = fleet_table_entry((uint16_t)later);
      if (!wants_ring(other)) continue;
      BP_LOCAL(uint32_ua, KEY_AT) = fleet_record(other)->xy;
      const uint16_t found = CALL16(crt_bsearch, bp_near(KEY_AT), bp_near(PLACES_AT), (uint16_t)places, sizeof(uint32_t), ARG32(FN_compare_position_with_fleet));
      if (found != 0) insert_in_ring(NEAR_AT(uint32_ua, found), other);
    }
    places = 0;
  }
  g_command_line_flags_maybe |= FLEETS_LINKED;
  FRAME_LEAVE();
}

/* What nth_object_at_place leaves. */
struct ObjectCopy {
  uint16_ua id, kind;
  uint8_t record[]; /* a Fleet or a MapObject */
};
static void copy_object(uint16_t out, uint16_t id, uint16_t kind, const void *record, uint16_t size)
{
  if (out == 0) return;
  struct ObjectCopy *copy = &NEAR_AT(struct ObjectCopy, out);
  copy->id = id;
  copy->kind = kind;
  memcpy(copy->record, record, size);
}
/* nth_object_at_place: a fleet or a mineral packet at the place that the panes show.
 * Tag: 7:0x17d2 FUN_1030_17d2, FAR CDECL (planet id of the place, how many to skip, out: near pointer to the id, the kind and a copy, or 0,
 * id of a fleet that does not count: then the others must be exactly at the place, or 0xffff); AX = 1 when there is one. Without any fleet there is none. */
DECOMP(7, 0x17d2, nth_object_at_place, FAR_CDECL)
uint16_t nth_object_at_place(uint16_t place, uint16_t skip, uint16_t out, uint16_t exclude)
{
  if ((int16_t)g_fleet_count <= 0) return 0;
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    const uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = fleet_record(at);
    if (fleet->planet_id != place || fleet->id == exclude || (exclude != NONE && fleet->xy != g_goto_place_xy_maybe)) continue;
    if (skip-- != 0) continue;
    copy_object(out, fleet->id, KIND_FLEET, fleet, sizeof *fleet);
    return 1;
  }
  for (uint16_t n = 0; n < map_objects(); n++) {
    const struct MapObject *object = FAR_AT(struct MapObject, map_object_at(n));
    if (map_object_kind(object->owner_kind_bits) != MAPOBJ_KIND_PACKET || object->xy != g_goto_place_xy_maybe) continue;
    if (skip-- != 0) continue;
    copy_object(out, object->id_kind, KIND_PACKET, object, sizeof *object);
    return 1;
  }
  return 0;
}

/* The names: every function leaves its text in the text buffer and answers its near address. */
static uint16_t print_pushed(uint16_t format, uint16_t words)
{
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(format), MK_FP(rt_ss, rt_sp));
  drop_words(words);
  return DS_TEXT_BUFFER;
}
static uint16_t copy_text(uint16_t text)
{
  strcpy(LINN(DS_TEXT_BUFFER), LINN(text));
  return DS_TEXT_BUFFER;
}
/* The name of the owner and a space, or nothing for the current player, into the frame buffer at BP + at. */
static void print_owner(uint16_t owner, int16_t at, uint16_t format)
{
  if (owner == g_current_player) {
    BP_LOCAL(uint8_t, at) = 0;
    return;
  }
  push32(ds_far(CALL16(format_player_name, owner, 0, 0, 0, 0, 0)));
  _wsprintf(bp_far(at), ds_far(format), MK_FP(rt_ss, rt_sp));
  drop_words(2);
}
/* The name of a design in the frame buffer at BP + at; with a + behind it (and at most 28 characters) when the fleet has other designs too. */
static uint32_t design_name(uint32_t design, bool many, int16_t at)
{
  enum { MOST_LETTERS = 28 };
  uint8_t *name = &BP_LOCAL(uint8_t, at);
  strcpy((void *)name, (const void *)FAR_AT(struct ShipDesign, design)->name);
  if (many) {
    const size_t length = strlen((void *)name);
    strcpy((void *)(name + (length > MOST_LETTERS ? MOST_LETTERS : length)), "+");
  }
  return bp_far(at);
}

/* fleet_index_of: where a fleet is in the fleet table.
 * Tag: 7:0x1d36 FUN_1030_1d36, FAR CDECL (fleet: far pointer); AX = the index, or 0xffff. */
DECOMP(7, 0x1d36, fleet_index_of, FAR_CDECL)
uint16_t fleet_index_of(uint32_t fleet)
{
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++)
    if (fleet_table_entry((uint16_t)n) == fleet) return (uint16_t)n;
  return NONE;
}

/* planet_name_text: the name of a planet, or "Orbiting" and the name.
 * Tag: 7:0x1cce FUN_1030_1cce, FAR CDECL (planet id, with bit 15 for a fleet in its orbit); AX = DS:0x5866, the text. */
DECOMP(7, 0x1cce, planet_name_text, FAR_CDECL)
uint16_t planet_name_text(uint16_t code)
{
  enum { IN_ORBIT = 32768, ORBITING = 852, DS_PLANET_NAMES = 10728 /* the number of the name of each planet */ };
  FRAME_ENTER_REGS(2, 2);
  const uint16_t name = CALL16(planet_name, NEAR_AT(uint16_ua, DS_PLANET_NAMES + (code & ~IN_ORBIT) * sizeof(uint16_t)));
  if ((code & IN_ORBIT) != 0) {
    push32(ds_far(name));
    print_pushed(game_text(ORBITING), 2);
  } else {
    copy_text(name);
  }
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

/* fleet_name_code: the name of a fleet as a number for design_description: the design, whether there are others, and the number of the fleet.
 * Tag: 7:0x1bca FUN_1030_1bca, FAR CDECL (fleet: far pointer); AX = the code. */
DECOMP(7, 0x1bca, fleet_name_code, FAR_CDECL)
uint16_t fleet_name_code(uint32_t fleet)
{
  enum { FRAME = 2, DESIGNS_AT = -2 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t slot = CALL16(fleet_main_design, ARG32(fleet), bp_near(DESIGNS_AT));
  const uint16_t many = BP_LOCAL(int16_ua, DESIGNS_AT) > 1 ? MANY_DESIGNS : 0;
  FRAME_LEAVE();
  return (uint16_t)((fleet_record(fleet)->id & FLEET_NUMBER_MASK) | slot << FLEET_PLAYER_SHIFT | many);
}

/* design_description: the name of a fleet of the current player from its code: "Design #n".
 * Tag: 7:0x1c00 FUN_1030_1c00, FAR CDECL (code of fleet_name_code); AX = DS:0x5866, the text. */
DECOMP(7, 0x1c00, design_description, FAR_CDECL)
uint16_t design_description(uint16_t code)
{
  enum { FRAME = 42, NAME_AT = -38, DS_NAME_NUMBER = 1362 /* %s #%d */ };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint32_t design = player_ship_design(g_current_player, (code & FLEET_PLAYER_MASK) >> FLEET_PLAYER_SHIFT);
  const bool free_slot = (FAR_AT(struct ShipDesign, design)->flags & DESIGN_FLAG_FREE) != 0;
  const uint32_t name = free_slot ? ds_far(game_text(TEXT_FLEET)) : design_name(design, (code & MANY_DESIGNS) != 0, NAME_AT);
  push16((uint16_t)((code & FLEET_NUMBER_MASK) + 1));
  push32(name);
  print_pushed(DS_NAME_NUMBER, 3);
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

/* map_object_description: the name of a map object.
 * Tag: 7:0x1902 FUN_1030_1902, FAR CDECL (id); AX = DS:0x5866, the text; it is empty for an unknown id. */
DECOMP(7, 0x1902, map_object_description, FAR_CDECL)
uint16_t map_object_description(uint16_t id)
{
  enum { FRAME = 60, OWNER_AT = -58, DS_MINEFIELD_OWNER = 1336, DS_PACKET_OWNER = 1340, DS_MINE_TYPES = 1218 };
  enum { MINE_FIELD = 851, PACKET = 900, SALVAGE = 901, WORMHOLE = 1237, TRADER = 1238, SOMETHING = 1240 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint32_t found = map_object_by_id(id);
  if (found == 0) {
    NEAR_AT(uint8_t, DS_TEXT_BUFFER) = 0;
    FRAME_LEAVE();
    return DS_TEXT_BUFFER;
  }
  const struct MapObject *object = FAR_AT(struct MapObject, found);
  const uint8_t kind = map_object_kind(object->owner_kind_bits);
  if (kind == MAPOBJ_KIND_MINEFIELD) {
    print_owner(map_object_owner(object->owner_kind_bits), OWNER_AT, DS_MINEFIELD_OWNER);
    push32(ds_far(NEAR_AT(uint16_ua, DS_MINE_TYPES + object->mine_type * sizeof(uint16_t))));
    push32(bp_far(OWNER_AT));
    print_pushed(game_text(MINE_FIELD), 4);
  } else if (kind != MAPOBJ_KIND_PACKET) {
    copy_text(game_text(kind == MAPOBJ_KIND_WORMHOLE ? WORMHOLE : kind == MAPOBJ_KIND_TRADER ? TRADER : SOMETHING));
  } else if ((object->packet_target >> 8 & MAPOBJ_PACKET_WARP_MASK) == 0) {
    CALL(load_string_near, SALVAGE, DS_TEXT_BUFFER);
  } else {
    print_owner(map_object_owner(object->owner_kind_bits), OWNER_AT, DS_PACKET_OWNER);
    push32(bp_far(OWNER_AT));
    print_pushed(game_text(PACKET), 2);
  }
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

/* fleet_description: the name of a fleet, with its owner when that is another player: the name that the owner gave it, or "Design #n".
 * Tag: 7:0x1a70 FUN_1030_1a70, FAR CDECL (id; bit 15 does not count); AX = DS:0x5866, the text. */
DECOMP(7, 0x1a70, fleet_description, FAR_CDECL)
uint16_t fleet_description(uint16_t id)
{
  enum { FRAME = 80, OWNER_AT = -46, DESIGNS_AT = -12, NAME_AT = -80, DS_OWNER = 1344 /* %s and a space */, DS_OWNER_NAME = 1348, DS_OWNER_NAME_NUMBER = 1353 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint32_t fleet = fleet_by_id(id);
  const uint16_t owner = (id & FLEET_PLAYER_MASK) >> FLEET_PLAYER_SHIFT;
  print_owner(owner, OWNER_AT, DS_OWNER);
  if (fleet != 0 && fleet_record(fleet)->name != 0) {
    push32(fleet_record(fleet)->name);
    push32(bp_far(OWNER_AT));
    print_pushed(DS_OWNER_NAME, 4);
  } else {
    const uint16_t slot = fleet == 0 ? FLEET_DESIGN_SLOTS : CALL16(fleet_main_design, ARG32(fleet), bp_near(DESIGNS_AT));
    const uint32_t name = slot == FLEET_DESIGN_SLOTS ? ds_far(game_text(TEXT_FLEET)) : design_name(player_ship_design(owner, slot), BP_LOCAL(int16_ua, DESIGNS_AT) > 1, NAME_AT);
    push16((uint16_t)((id & FLEET_NUMBER_MASK) + 1));
    push32(name);
    push32(bp_far(OWNER_AT));
    print_pushed(DS_OWNER_NAME_NUMBER, 5);
  }
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

static void add_to_fleet_count(uint16_t player, int16_t more)
{
  uint16_t *counts = &player_row(player)->fleet_and_sb_counts;
  *counts = (uint16_t)((*counts & ~PLAYER_FLEET_COUNT_MASK) | ((*counts + more) & PLAYER_FLEET_COUNT_MASK));
}
/* The far pointer to entry n of the fleet table itself. */
static uint32_t table_slot(int16_t n) { return MK_FP(FP_SEG(g_fleet_table), (uint16_t)(FP_OFF(g_fleet_table) + n * sizeof(uint32_t))); }

/* The index of the fleet with an id, or -1. */
static int16_t find_fleet_index(uint16_t id)
{
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    const uint32_t fleet = fleet_table_entry((uint16_t)n);
    if (fleet == 0 || fleet_record(fleet)->id == id) return n;
    if ((int16_t)id < (int16_t)fleet_record(fleet)->id) return -1;
  }
  return -1;
}
/* delete_fleet: take a fleet out of the game; when it was the selected one something else is selected.
 * Tag: 7:0x1d70 FUN_1030_1d70, FAR CDECL (id, kind to select: planet or fleet, 0 = the planet it was at when that is the player's own, id to select);
 * AX = 1, or 0 when there is no such fleet. */
DECOMP(7, 0x1d70, delete_fleet, FAR_CDECL)
uint16_t delete_fleet(uint16_t id, uint16_t reselect_kind, uint16_t reselect_id)
{
  FRAME_ENTER_REGS(10, 2);
  const int16_t index = find_fleet_index(id);
  if (index < 0) {
    FRAME_LEAVE();
    return 0;
  }
  const uint32_t at = fleet_table_entry((uint16_t)index);
  struct Fleet *fleet = fleet_record(at);
  if (id == g_current_fleet_id) CALL(show_selection_marks, 0, 0);
  fleet->flags |= FLEET_FLAG_EMPTY;
  CALL(retarget_waypoints, ARG32(at));
  CALL(typed_array_free, ARG32(fleet->waypoints));
  if (fleet->name != 0) CALL(heap_free, ARG32(fleet->name), NAME_HEAP);
  g_fleet_count--;
  const uint16_t deleted_id = fleet->id;
  add_to_fleet_count(fleet->owner, -1);
  if (reselect_kind == KIND_NOTHING && fleet->planet_id != NONE) {
    const uint32_t planet = planet_by_id((int16_t)fleet->planet_id);
    if (planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player) {
      reselect_kind = KIND_PLANET;
      reselect_id = fleet->planet_id;
    }
  }
  if ((int16_t)g_fleet_count != index)
    CALL(crt_far_memmove, ARG32(table_slot(index)), ARG32(table_slot((int16_t)(index + 1))), (uint16_t)((g_fleet_count - index) * sizeof(uint32_t)));
  CALL(heap_free, ARG32(at), FLEET_HEAP);
  g_command_line_flags_maybe &= (uint8_t)~FLEETS_LINKED;
  if (g_current_fleet_id != NONE) {
    if (index < (int16_t)g_selected_fleet) {
      g_selected_fleet--;
    } else if (deleted_id == g_current_fleet_id) {
      g_selection_kind_maybe = KIND_NOTHING;
      if (reselect_kind == KIND_NOTHING) {
        g_selection_mode = KIND_NOTHING;
        CALL(select_home_object);
        FRAME_LEAVE();
        return 1;
      }
      if (reselect_kind == KIND_FLEET) CALL(show_fleet, 0, reselect_id);
      else CALL(show_planet, 0, reselect_id);
    }
  }
  if (!making_turns() && g_hwnd_message_window != 0) CALL(update_message_controls, g_hwnd_message_window);
  FRAME_LEAVE();
  return 1;
}

/* create_fleet: make an empty fleet with one waypoint: where it is.
 * Tag: 7:0x1f2e FUN_1030_1f2e, FAR CDECL (owner, planet id or 0xffff); DX:AX = the far pointer to it. It gets the first number that its owner does not use. */
DECOMP(7, 0x1f2e, create_fleet, FAR_CDECL)
uint32_t create_fleet(uint16_t owner, uint16_t planet_id)
{
  enum { VERSION = 7, WAYPOINT_ROOM = 3 };
  FRAME_ENTER_REGS(18, 2);
  uint16_t number = 0;
  int16_t index = 0;
  for (; index < (int16_t)g_fleet_count; index++) {
    const uint32_t other = fleet_table_entry((uint16_t)index);
    if (other == 0 || (int16_t)fleet_record(other)->owner > (int16_t)owner) break;
    if (fleet_record(other)->owner != owner) continue;
    if ((fleet_record(other)->id & FLEET_NUMBER_MASK) != number) break;
    number++;
  }
  g_fleet_table = CALL(heap_realloc, ARG32(g_fleet_table), (uint16_t)((g_fleet_count + 1) * sizeof(uint32_t)), FLEET_TABLE_HEAP);
  if ((int16_t)g_fleet_count != index)
    CALL(crt_far_memmove, ARG32(table_slot((int16_t)(index + 1))), ARG32(table_slot(index)), (uint16_t)((g_fleet_count - index) * sizeof(uint32_t)));
  const uint32_t created = CALL(heap_alloc, sizeof(struct Fleet), FLEET_HEAP);
  *FAR_AT(uint32_ua, table_slot(index)) = created;
  g_fleet_count++;
  add_to_fleet_count(owner, 1);
  struct Fleet *fleet = fleet_record(created);
  memset(fleet, 0, sizeof *fleet);
  fleet->id = (uint16_t)((number & FLEET_NUMBER_MASK) | ((owner << FLEET_PLAYER_SHIFT) & FLEET_PLAYER_MASK));
  fleet->owner = owner;
  fleet->version = VERSION;
  fleet->planet_id = planet_id;
  if (planet_id != NONE) fleet->xy = planet_position(planet_id);
  fleet->waypoint_count = 1;
  fleet->waypoints = CALL(typed_array_alloc, sizeof(struct Waypoint), WAYPOINT_ROOM, 0);
  list_header(fleet->waypoints)->count = 1;
  struct Waypoint *here = FLEET_WAYPOINT(fleet->waypoints, 0);
  here->x = fleet->x;
  here->y = fleet->y;
  here->target_id = planet_id;
  here->flags = (uint16_t)((here->flags & ~(WAYPOINT_TARGET_MASK | WAYPOINT_WARP_MASK | WAYPOINT_TASK_MASK)) | WAYPOINT_FLAG_1000 |
                           (planet_id == NONE ? WAYPOINT_TARGET_SPACE : WAYPOINT_TARGET_PLANET));
  if (g_selected_fleet != NONE && index <= (int16_t)g_selected_fleet) g_selected_fleet++;
  g_command_line_flags_maybe &= (uint8_t)~FLEETS_LINKED;
  FRAME_LEAVE();
  return created;
}

/* duplicate_fleet: make an empty fleet with the place, the battle plan and the waypoints of another one.
 * Tag: 7:0x213c FUN_1030_213c, FAR CDECL (fleet: near pointer); DX:AX = the far pointer to the new one. */
DECOMP(7, 0x213c, duplicate_fleet, FAR_CDECL)
uint32_t duplicate_fleet(uint16_t buf)
{
  enum { REPEATS_ORDERS = 2 };
  FRAME_ENTER_REGS(6, 2);
  const struct Fleet *from = &NEAR_AT(struct Fleet, buf);
  const uint32_t created = CALL(create_fleet, from->owner, from->planet_id);
  struct Fleet *fleet = fleet_record(created);
  if (from->planet_id == NONE) fleet->xy = from->xy;
  fleet->flags = (uint8_t)((fleet->flags & ~REPEATS_ORDERS) | (from->flags & REPEATS_ORDERS));
  fleet->version = from->version;
  fleet->battle_plan = from->battle_plan;
  fleet->waypoints = refill_list(fleet->waypoints, from->waypoints, sizeof(struct Waypoint));
  fleet->waypoint_count = from->waypoint_count;
  CALL(log_split_fleet, from->id);
  FRAME_LEAVE();
  return created;
}

/* split_fleet: make a fleet of every ship of a fleet.
 * Tag: 7:0x250a FUN_1030_250a, FAR CDECL (fleet: near pointer; one ship stays in it); AX = 1 when it had more than one ship. */
DECOMP(7, 0x250a, split_fleet, FAR_CDECL)
uint16_t split_fleet(uint16_t buf)
{
  enum { FRAME = 138, NEW_AT = -138, WRITE_BACK = 65535 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t ships = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
    for (uint16_t left = NEAR_AT(struct Fleet, buf).ship_count[slot]; left != 0; left--) {
      if (ships++ == 0) continue;
      const uint32_t created = CALL(duplicate_fleet, buf);
      struct Fleet *copy = &BP_LOCAL(struct Fleet, NEW_AT);
      memcpy(copy, fleet_record(created), sizeof *copy);
      NEAR_AT(struct Fleet, buf).ship_count[slot]--;
      copy->ship_count[slot]++;
      CALL(split_fleet_buffers_maybe, buf, bp_near(NEW_AT));
      CALL(fleet_record_io, WRITE_BACK, buf);
      CALL(fleet_record_io, WRITE_BACK, bp_near(NEW_AT));
    }
  }
  CALL(report_changed, REPORT_FLEETS, REPORT_COUNT_CHANGED);
  FRAME_LEAVE();
  return ships > 1;
}

/* The damaged ships of each design while fleets are merged. */
struct DamagedShips {
  uint16_t ships[FLEET_DESIGN_SLOTS];
  uint32_t damage[FLEET_DESIGN_SLOTS]; /* the sum over the ships, in 500ths of the armor */
};
static void collect_damage(struct DamagedShips *all, const struct Fleet *fleet, uint16_t slot)
{
  const uint16_t damage = fleet->damage[slot];
  if (damage == 0) return;
  uint16_t hurt = (uint16_t)idiv32((damage & FLEET_DAMAGE_PCT_MASK) * fleet_ships(fleet, slot), 100);
  if (hurt == 0) hurt = 1;
  all->ships[slot] = (uint16_t)(all->ships[slot] + hurt);
  all->damage[slot] += (uint32_t)((damage >> FLEET_DAMAGE_SHIFT) * (int16_t)hurt);
}
static void add_cargo(struct Fleet *to, const struct Fleet *from)
{
  for (uint16_t kind = 0; kind < 4; kind++) to->cargo[kind] += from->cargo[kind];
  to->fuel += from->fuel;
}
/* merge_fleets: put the fleets of the merge dialog's list together.
 * Tag: 7:0x2230 FUN_1030_2230, FAR CDECL (fleet that gets the ships: near pointer; it is in the list too); AX = 1 when another fleet was merged into it.
 * The damage of a design is spread evenly over its damaged ships. */
DECOMP(7, 0x2230, merge_fleets, FAR_CDECL)
uint16_t merge_fleets(uint16_t buf)
{
  enum { MOST_SHIPS = 32766 };
  FRAME_ENTER_REGS(142, 2);
  struct DamagedShips damaged = {0};
  struct Fleet *self = &NEAR_AT(struct Fleet, buf);
  uint32_t record = 0;
  bool merged = false;
  for (int16_t n = 0; n < (int16_t)g_merge_fleet_count; n++) {
    const uint16_t id = NEAR_AT(uint16_ua, g_merge_fleet_indices + n * sizeof(uint16_t));
    const uint32_t at = id == NONE ? 0 : fleet_by_id(id);
    if (at == 0) continue;
    struct Fleet *other = fleet_record(at);
    const bool is_self = ((other->id ^ self->id) & FLEET_NUMBER_MASK) == 0;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
      if (other->ship_count[slot] == 0) continue;
      collect_damage(&damaged, other, slot);
      if (is_self) continue;
      self->ship_count[slot] = (uint16_t)(self->ship_count[slot] + other->ship_count[slot]);
      if (fleet_ships(self, slot) < 0) self->ship_count[slot] = MOST_SHIPS;
      other->ship_count[slot] = 0;
    }
    if (is_self) {
      record = at;
      continue;
    }
    add_cargo(self, other);
    CALL(delete_fleet, other->id, KIND_NOTHING, NONE);
    merged = true;
  }
  struct Fleet *fleet = fleet_record(record);
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
    const int16_t ships = fleet_ships(self, slot), hurt = (int16_t)damaged.ships[slot];
    fleet->ship_count[slot] = (uint16_t)ships;
    fleet->damage[slot] = 0;
    if (hurt == 0 || ships == 0) continue;
    const uint16_t percent = (uint16_t)idiv32(hurt * 100 + (int16_t)(ships - 1), ships), each = (uint16_t)idiv32((int32_t)damaged.damage[slot], hurt);
    fleet->damage[slot] = (uint16_t)(each << FLEET_DAMAGE_SHIFT | (percent & FLEET_DAMAGE_PCT_MASK));
  }
  memcpy(fleet->cargo, self->cargo, sizeof fleet->cargo);
  fleet->fuel = self->fuel;
  CALL(log_merge_fleets, self->id);
  CALL(report_changed, REPORT_FLEETS, REPORT_COUNT_CHANGED);
  FRAME_LEAVE();
  return merged;
}

/* What gets through n defenses that each stop `strength` thousandths of `share`. */
static float defense_leaks(int16_t strength, double share, int32_t defenses)
{
  const Fp80 one = fp80_sub(fp80_from_f64(1.0), fp80_mul(fp80_from_i16(strength), fp80_from_f64(share)));
  return fp80_to_f32(crt_pow_34_0d84(one, fp80_from_i32(defenses)));
}
/* planet_defense_leaks: the part of the bombs that gets through the defenses of a planet.
 * Tag: 7:0x0262 FUN_1030_0262, FAR CDECL (planet: far pointer, out: near pointer to a float, out_smart: the same for smart bombs, or 0); x87.
 * leaks = (1 - strength / 1000) ^ defenses with the best defense the owner can build (9:0x1586 finds it while the owner is made the current
 * player) and the defenses that can be manned; smart bombs meet half the strength. 1.0 without an owner, defenses or a known defense. */
DECOMP(7, 0x0262, planet_defense_leaks, FAR_CDECL)
void planet_defense_leaks(uint32_t planet, uint16_t out, uint16_t out_smart)
{
  enum { FRAME = 24, DEFENSE_AT = -16 };
  FRAME_ENTER_REGS(FRAME, 1);
  const struct Planet *record = FAR_AT(struct Planet, planet);
  int32_t defenses = record->installations_2 & PLANET_DEFENSES_MASK;
  float leaks = 1, leaks_smart = 1;
  if (record->owner != NONE && defenses != 0) {
    const uint16_t current = g_current_player;
    g_current_player = record->owner;
    if (CALL16(best_planet_defense, bp_near(DEFENSE_AT)) != 0) {
      const int16_t manned = CALLS(planet_max_defenses, ARG32(planet), record->owner, 0);
      if (manned < defenses) defenses = manned;
      const int16_t strength = FAR_AT(struct PartData, BP_LOCAL(struct PartQuery, DEFENSE_AT).record)->value;
      leaks = defense_leaks(strength, 0.001, defenses);
      if (out_smart != 0) leaks_smart = defense_leaks(strength, 0.0005, defenses);
    }
    g_current_player = current;
  }
  if (out_smart != 0) NEAR_AT(FloatUA, out_smart) = leaks_smart;
  NEAR_AT(FloatUA, out) = leaks;
  FRAME_LEAVE();
}

/* distance_between_places: how far two positions are apart.
 * Tag: 7:0x28ea FUN_1030_28ea, FAR CDECL (x, y, x, y); AX = the near address of a double, DS:0x18fc; x87. */
DECOMP(7, 0x28ea, distance_between_places, FAR_CDECL)
uint16_t distance_between_places(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
  enum { DS_DISTANCE = 6396 };
  const int32_t dx = (int16_t)(x2 - x1), dy = (int16_t)(y2 - y1);
  const double distance = fp80_to_f64(crt_sqrt_34_0d68(fp80_from_i32((int32_t)((uint32_t)(dy * dy) + (uint32_t)(dx * dx)))));
  memcpy(LINN(DS_DISTANCE), &distance, sizeof distance);
  return DS_DISTANCE;
}
static double distance_of(uint32_t from, uint32_t to)
{
  double distance;
  memcpy(&distance, LINN(CALL16(distance_between_places, ARG32(from), ARG32(to))), sizeof distance);
  return distance;
}

/* fleet_main_design: the design that a fleet has most ships of; it gives the fleet its name.
 * Tag: 7:0x27e4 FUN_1030_27e4, FAR CDECL (fleet: far pointer, out: near pointer to the number of designs in it, or 0); AX = the design slot, 16 = no ships.
 * Fuel transports count one ship less. */
DECOMP(7, 0x27e4, fleet_main_design, FAR_CDECL)
uint16_t fleet_main_design(uint32_t fleet, uint16_t designs)
{
  enum { FUEL_TRANSPORT = 25, SUPER_FUEL_TRANSPORT = 26 };
  uint16_t best = FLEET_DESIGN_SLOTS, count = 0;
  int16_t most = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
    const int16_t ships = fleet_ships(fleet_record(fleet), slot);
    if (ships <= 0) continue;
    count++;
    if (ships <= most) continue;
    const uint16_t hull = design_of_fleet(fleet_record(fleet), slot)->hull;
    best = slot;
    most = (int16_t)(hull == FUEL_TRANSPORT || hull == SUPER_FUEL_TRANSPORT ? ships - 1 : ships);
  }
  if (designs != 0) NEAR_AT(uint16_ua, designs) = count;
  return best;
}

/* copy_design_cost: what a ship of a design costs.
 * Tag: 7:0x3b60 FUN_1030_3b60, FAR CDECL (unused, design: far pointer, out: near pointer to three minerals and the resources); no result. */
DECOMP(7, 0x3b60, copy_design_cost, FAR_CDECL)
void copy_design_cost(uint16_t unused, uint32_t design, uint16_t out)
{
  (void)unused;
  const struct ShipDesign *record = FAR_AT(struct ShipDesign, design);
  uint16_ua *cost = &NEAR_AT(uint16_ua, out);
  memcpy(cost, record->minerals, sizeof record->minerals);
  cost[MINERAL_COUNT] = record->resources;
}

enum { KEY_XOR = 21, KEY_XOR_BELOW = 32 };
/* key_digit: the value of a character of a registration key: A to Z are 0 to 25, 0 to 9 are 26 to 35; values below 32 are scrambled.
 * Tag: 7:0x3ec2 FUN_1030_3ec2, FAR CDECL (character); DX:AX = the value; DX is the sign from before the scrambling. */
DECOMP(7, 0x3ec2, key_digit, FAR_CDECL)
uint32_t key_digit(uint16_t ch)
{
  enum { FIRST_DIGIT = '0' - 26 };
  const int8_t c = (int8_t)ch;
  const int16_t value = (int16_t)(c - (c >= 'A' && c <= 'Z' ? 'A' : FIRST_DIGIT));
  return (uint32_t)(value < KEY_XOR_BELOW ? value ^ KEY_XOR : value);
}

/* pack_count_with_exponent: a number in 16 bits: 13 bits and how often it was divided by 4.
 * Tag: 7:0x2ffe FUN_1030_2ffe, FAR CDECL (dword); AX = the packed number. */
DECOMP(7, 0x2ffe, pack_count_with_exponent, FAR_CDECL)
uint16_t pack_count_with_exponent(uint32_t value)
{
  uint16_t divided = 0;
  for (; value > SCORE_SHIPS_MANTISSA_MASK; value >>= 2) divided++;
  return (uint16_t)(divided << SCORE_SHIPS_EXP_SHIFT | value);
}

/* fleet_fuel_made: the fuel that the ram scoops of a fleet collect on the way.
 * Tag: 7:0x3726 FUN_1030_3726, FAR CDECL (fleet: far pointer, warp, distance: dword); DX:AX = the fuel in mg.
 * An engine that needs no fuel at this warp makes 1; 2, 3 and 4 more when it needs none at one, two and three warps higher. */
DECOMP(7, 0x3726, fleet_fuel_made, FAR_CDECL)
uint32_t fleet_fuel_made(uint32_t fleet, int16_t level, int32_t factor)
{
  enum { TOP_WARP = 10, FASTEST_SCOOPING = 8, STEPS = 4, FUEL_USE = offsetof(struct PartData, power) /* a word for each warp */ };
  FRAME_ENTER_REGS(30, 2);
  uint32_t total = 0;
  for (uint16_t slot = 0; level <= TOP_WARP && slot < FLEET_DESIGN_SLOTS; slot++) {
    if (fleet_record(fleet)->ship_count[slot] == 0) continue;
    const struct DesignSlot engine = design_of_fleet(fleet_record(fleet), slot)->slots[0];
    const uint32_t record = CALL(engine_by_number, engine.item);
    if (level > FASTEST_SCOOPING) continue;
    const uint16_ua *fuel_use = FAR_AT(uint16_ua, record + FUEL_USE);
    uint32_t made = 0;
    for (int16_t step = 0; step < STEPS && level + step <= TOP_WARP && fuel_use[level + step] == 0; step++) made += (uint32_t)(step + 1) * engine.count;
    total += (uint32_t)(int32_t)fleet_ships(fleet_record(fleet), slot) * made;
  }
  FRAME_LEAVE();
  return total * (uint32_t)factor;
}

/* design_usable_by_player: can a player build a design: does the technology suffice for the hull and every part.
 * Tag: 7:0x4d22 FUN_1030_4d22, FAR CDECL (design: far pointer, player); AX = 1 or 0. */
DECOMP(7, 0x4d22, design_usable_by_player, FAR_CDECL)
uint16_t design_usable_by_player(uint32_t design, uint16_t player)
{
  enum { FRAME = 14, PART_AT = -14, USABLE = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t current = g_current_player;
  const struct ShipDesign *ship = FAR_AT(struct ShipDesign, design);
  struct DesignSlot *part = &BP_LOCAL(struct DesignSlot, PART_AT);
  const bool is_ship = (int16_t)ship->hull < FIRST_STARBASE_HULL;
  part->category = is_ship ? PARTS_SHIP_HULLS : PARTS_STARBASE_HULLS;
  part->item = (uint8_t)(is_ship ? ship->hull : ship->hull - FIRST_STARBASE_HULL);
  g_current_player = player;
  bool usable = CALL16(check_item_usable, bp_near(PART_AT)) == USABLE;
  for (uint16_t n = 0; usable && n < ship->slot_count; n++) {
    const struct DesignSlot *slots = ship->slots;
    if (slots[n].count == 0) continue;
    *part = slots[n];
    usable = CALL16(check_item_usable, bp_near(PART_AT)) == USABLE;
  }
  g_current_player = current;
  FRAME_LEAVE();
  return usable;
}

/* Two slots are equal when they hold as many of the same part; an empty slot has no part. */
static bool same_slot(const struct DesignSlot *a, const struct DesignSlot *b)
{
  return a->count == b->count && (a->count == 0 || (a->item == b->item && a->category == b->category));
}
/* find_equal_design: the design of a player that is the same as another one.
 * Tag: 7:0x4dcc FUN_1030_4dcc, FAR CDECL (design: far pointer, player); AX = the slot, or 0xffff. Only designs with flag 128 count. */
DECOMP(7, 0x4dcc, find_equal_design, FAR_CDECL)
uint16_t find_equal_design(uint32_t design, uint16_t player)
{
  enum { COUNTS = 128 };
  const struct ShipDesign *given = FAR_AT(struct ShipDesign, design);
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
    const struct ShipDesign *own = FAR_AT(struct ShipDesign, player_ship_design(player, n));
    if ((own->flags & (DESIGN_FLAG_FREE | COUNTS)) != COUNTS || own->hull != given->hull || own->slot_count != given->slot_count) continue;
    const struct DesignSlot *a = given->slots, *b = own->slots;
    uint16_t same = 0;
    while (same < given->slot_count && same_slot(&a[same], &b[same])) same++;
    if (same == given->slot_count) return n;
  }
  return NONE;
}

/* draw_position_marker: a black blob of 7 or 11 pixels around a point of the map.
 * Tag: 7:0x4eca FUN_1030_4eca, FAR CDECL (device context, x, y, large); no result. */
DECOMP(7, 0x4eca, draw_position_marker, FAR_CDECL)
void draw_position_marker(uint16_t hdc, int16_t x, int16_t y, uint16_t large)
{
  static const struct { uint8_t to_left, to_top; } small_bars[] = {{3, 1}, {1, 3}, {2, 2}}, large_bars[] = {{5, 2}, {2, 5}, {4, 3}, {3, 4}};
  FRAME_ENTER_REGS(0, 2);
  for (uint16_t n = 0; n < (large != 0 ? 4 : 3); n++) {
    const int16_t dx = large != 0 ? large_bars[n].to_left : small_bars[n].to_left, dy = large != 0 ? large_bars[n].to_top : small_bars[n].to_top;
    PatBlt(hdc, (int16_t)(x - dx), (int16_t)(y - dy), (int16_t)(2 * dx + 1), (int16_t)(2 * dy + 1), BLACKNESS);
  }
  FRAME_LEAVE();
}

/* design_display_name: the name of a design; when another player has more than one design of that name, with a Roman number behind it.
 * Tag: 7:0x3b9e FUN_1030_3b9e, FAR CDECL (player, design slot, out: near pointer); no result. */
DECOMP(7, 0x3b9e, design_display_name, FAR_CDECL)
void design_display_name(uint16_t player, uint16_t number, uint16_t out)
{
  enum { DS_CLOSE = 1369 /* ")" */ };
  FRAME_ENTER_REGS(10, 2);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, player_ship_design(player, number));
  uint8_t *text = LINN(out);
  uint16_t same = 0, which = 1;
  *text = 0;
  if ((design->flags & DESIGN_FLAG_FREE) == 0) {
    strcpy((void *)text, (const void *)design->name);
    for (uint16_t n = 0; player != g_current_player && n < FLEET_DESIGN_SLOTS; n++) {
      const struct ShipDesign *other = FAR_AT(struct ShipDesign, player_ship_design(player, n));
      if (n == number || (other->flags & DESIGN_FLAG_FREE) != 0 || strcmp((void *)text, (const void *)other->name) != 0) continue;
      same++;
      if (n < number) which++;
    }
  }
  if (same != 0) {
    strcat((void *)text, " (");
    CALL(roman_number, which, (uint16_t)(out + strlen((void *)text)));
    strcat((void *)text, LINN(DS_CLOSE));
  }
  FRAME_LEAVE();
}

/* The star field: one star for so many pixels. */
enum { GREY = 0x7f7f7f, WHITE = 0xffffff, LIGHT_GREY = 0xc0c0c0, RED = 0xff, GREEN = 0xff00, BLUE = 0xff0000, DARK_RED = 0x7f, DARK_GREEN = 0x7f00, DARK_BLUE = 0x7f0000 };
static const struct { int32_t pixels; uint32_t color; } small_stars[] = {{28000, GREY}, {28000, WHITE}, {63000, RED}, {95000, GREEN}, {73000, BLUE}};
static const struct { int32_t pixels; uint32_t color, cross; } big_stars[] = {
    {80000, GREY, LIGHT_GREY}, {210000, DARK_RED, RED}, {310000, DARK_GREEN, GREEN}, {260000, DARK_BLUE, BLUE}};
enum { FIELD_FRAME = 34, FIELD_AT = -34, STAR_AT = -26 };
static void paint_star(uint16_t dc) { ExtTextOut(dc, 0, 0, ETO_OPAQUE, bp_far(STAR_AT), 0, 0, 0); }
/* A square of `size` pixels somewhere in the field. */
static void place_star(int16_t size)
{
  const RectUA *field = &BP_LOCAL(RectUA, FIELD_AT);
  const int16_t x = (int16_t)(CALL16(random_below, (uint16_t)(field->right - field->left)) + field->left);
  const int16_t y = (int16_t)(CALL16(random_below, (uint16_t)(field->bottom - field->top)) + field->top);
  BP_LOCAL(RectUA, STAR_AT) = (RectUA){x, y, (int16_t)(x + size), (int16_t)(y + size)};
}
/* paint_star_field: a sky with random stars, always the same one.
 * Tag: 7:0x3cd4 FUN_1030_3cd4, FAR CDECL (device context, rectangle: near pointer); no result.
 * It gives use_random_seeds only the first seed: the second is what lies on the stack above it, the caller's SI and DI. So the
 * places of the stars depend on what those registers held, which C cannot know when a message loop calls the window procedure. */
DECOMP(7, 0x3cd4, paint_star_field, FAR_CDECL)
void paint_star_field(uint16_t hdc, uint16_t rect)
{
  enum { SEED = 17, SECOND_SEED = 11, EDGE = 3, BIG = 3 };
  FRAME_ENTER_REGS(FIELD_FRAME, 2);
  const RectUA *field = &BP_LOCAL(RectUA, FIELD_AT);
  BP_LOCAL(RectUA, FIELD_AT) = NEAR_AT(RectUA, rect);
  CALL(use_random_seeds, SEED, SECOND_SEED);
  InflateRect(bp_far(FIELD_AT), -EDGE, -EDGE);
  const int32_t area = (int16_t)(field->right - field->left) * (int16_t)(field->bottom - field->top);
  for (uint16_t kind = 0; kind < 5; kind++) {
    for (int16_t left = (int16_t)idiv32(area, small_stars[kind].pixels); left > 0; left--) {
      place_star(1);
      SetBkColor(hdc, small_stars[kind].color);
      paint_star(hdc);
    }
  }
  for (uint16_t kind = 0; kind < 4; kind++) {
    for (int16_t left = (int16_t)(idiv32(area, big_stars[kind].pixels) + 1); left > 0; left--) {
      place_star(BIG);
      SetBkColor(hdc, big_stars[kind].color);
      paint_star(hdc);
      SetBkColor(hdc, big_stars[kind].cross);
      InflateRect(bp_far(STAR_AT), -1, 0); /* a cross in the square */
      paint_star(hdc);
      InflateRect(bp_far(STAR_AT), 1, -1);
      paint_star(hdc);
    }
  }
  CALL(restore_random_seeds);
  FRAME_LEAVE();
}

/* check_registration_key: is a registration key of 8 characters good?
 * Tag: 7:0x3ef4 FUN_1030_3ef4, FAR CDECL (key: near pointer, out: near pointer to a dword, its number, or 0); AX = 1 or 0.
 * Five of the characters are a number in base 36; the other three must be what the random generator makes with that number as its seed. */
DECOMP(7, 0x3ef4, check_registration_key, FAR_CDECL)
uint16_t check_registration_key(uint16_t key, uint16_t out)
{
  enum { BASE = 36, SEED = 11, SECOND_SEED = 17, NUMBER_SHIFT = 14, BYTE = 256, BYTES = 3, SKIP_MASK = 15 };
  static const uint8_t number_places[] = {1, 4, 7, 3}, check_places[] = {2, 5, 6};
  FRAME_ENTER_REGS(42, 2);
  const uint8_t *letters = LINN(key);
  uint32_t number = key_digit(letters[0]);
  if ((int32_t)number < KEY_XOR_BELOW) number ^= KEY_XOR;
  for (uint16_t n = 0; n < sizeof number_places; n++) number = number * BASE + key_digit(letters[number_places[n]]);
  if (out != 0) NEAR_AT(uint32_ua, out) = number;
  CALL(use_random_seeds, SEED, SECOND_SEED);
  CALL(seed_random_from_time, ARG32(number));
  uint32_t drawn = 0;
  int32_t skips = (int32_t)number >> NUMBER_SHIFT;
  for (uint16_t n = 0; n < BYTES; n++, skips >>= 4) {
    for (int16_t skip = skips & SKIP_MASK; skip >= 0; skip--) CALL(random_below, BYTE);
    drawn = drawn * BYTE + CALL16(random_below, BYTE);
  }
  CALL(restore_random_seeds);
  bool good = true;
  for (uint16_t n = 0; n < sizeof check_places; n++, drawn /= BASE) good = good && key_digit(letters[check_places[n]]) == drawn % BASE;
  FRAME_LEAVE();
  return good;
}

/* What a battle plan can aim at (BattlePlan.targets). */
enum { TARGET_ARMED = 3, TARGET_BOMBERS_AND_FREIGHTERS = 4, TARGET_UNARMED = 5, TARGET_FUEL_TRANSPORTS = 6, TARGET_FREIGHTERS = 7 };
static bool hull_is_target(uint16_t hull, uint16_t target)
{
  enum { ROLE_SHIFT = 10, ROLE_MASK = 15 /* HullRecord.traits */, FREIGHTER = 1, FIRST_WARSHIP = 2, LAST_WARSHIP = 4, BOMBER = 5, FUEL_TRANSPORT = 7 };
  const uint16_t role = FAR_AT(struct HullRecord, CALL(hull_by_number, hull))->traits >> ROLE_SHIFT & ROLE_MASK;
  switch (target) {
  case TARGET_BOMBERS_AND_FREIGHTERS: return role == FREIGHTER || role == BOMBER;
  case TARGET_FUEL_TRANSPORTS: return role == FUEL_TRANSPORT;
  case TARGET_FREIGHTERS: return role == FREIGHTER;
  default: return role >= FIRST_WARSHIP && role <= LAST_WARSHIP;
  }
}
/* fleet_is_target: does a fleet have what a battle plan aims at?
 * Tag: 7:0x411a FUN_1030_411a, FAR CDECL (fleet: far pointer, target of the plan, answer 0 for a target that is no kind of ship); AX = 1 or 0.
 * A fleet counts as unarmed when it has no warship at all. */
DECOMP(7, 0x411a, fleet_is_target, FAR_CDECL)
uint16_t fleet_is_target(uint32_t fleet, uint16_t target, uint16_t only_kinds)
{
  FRAME_ENTER_REGS(6, 2);
  bool result = only_kinds == 0;
  if (target >= TARGET_ARMED && target <= TARGET_FREIGHTERS) {
    bool found = false;
    for (uint16_t slot = 0; !found && slot < FLEET_DESIGN_SLOTS; slot++)
      if (fleet_record(fleet)->ship_count[slot] != 0) found = hull_is_target(design_of_fleet(fleet_record(fleet), slot)->hull, target);
    result = found != (target == TARGET_UNARMED);
  }
  FRAME_LEAVE();
  return result;
}

/* fleet_total_mass: the mass of the ships of a fleet and of its cargo.
 * Tag: 7:0x4c90 FUN_1030_4c90, FAR CDECL (fleet: far pointer); DX:AX = the mass in kT. */
DECOMP(7, 0x4c90, fleet_total_mass, FAR_CDECL)
uint32_t fleet_total_mass(uint32_t fleet)
{
  const struct Fleet *record = fleet_record(fleet);
  uint32_t total = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++)
    if (fleet_ships(record, slot) > 0) total += (uint32_t)fleet_ships(record, slot) * design_of_fleet(record, slot)->mass;
  for (uint16_t kind = 0; kind < 4; kind++) total += record->cargo[kind];
  return total;
}

/* The marks of Fleet.last_move while the turn is made. */
enum { REGROUPED = 32 /* a split or a merge made the fleet what it is */, FOLLOWED = 64 };

static bool may_retarget_start(const struct Fleet *fleet, const struct Waypoint *here)
{
  const uint16_t task = here->flags & WAYPOINT_TASK_MASK;
  return (here->flags & WAYPOINT_TARGET_MASK) != WAYPOINT_TARGET_PLANET && task != WAYPOINT_TASK_TRANSPORT && task != WAYPOINT_TASK_MERGE &&
         (fleet->flags & FLEET_FLAG_ORDERED) == 0;
}
static void set_target(struct Waypoint *waypoint, uint16_t kind, uint16_t id)
{
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TARGET_MASK) | kind);
  waypoint->target_id = id;
}
/* A coordinate inside the universe. */
static uint16_t inside(uint16_t at)
{
  enum { FIRST = 1000 };
  const uint16_t last = (uint16_t)(g_universe_size + FIRST);
  return (int16_t)at < FIRST ? FIRST : (int16_t)at > (int16_t)last ? last : at;
}
/* A waypoint at a map object goes where the object is now. A wormhole that jumped away while the owner did not see its end is lost: then the waypoint is a place in space. */
static void follow_map_object(const struct Fleet *fleet, struct Waypoint *waypoint, uint16_t number)
{
  enum { MSG_WORMHOLE_GONE = 248, FLEET_SUBJECT = 32768 };
  const uint32_t at = CALL(map_object_by_id, waypoint->target_id);
  if (at != 0) {
    const struct MapObject *object = FAR_AT(struct MapObject, at);
    const bool moved = object->x != waypoint->x || object->y != waypoint->y;
    if (map_object_kind(object->owner_kind_bits) != MAPOBJ_KIND_WORMHOLE || !moved || (object->seen_mask >> fleet->owner & 1) != 0) {
      waypoint->x = object->x;
      waypoint->y = object->y;
      return;
    }
    CALL(add_message, fleet->owner, MSG_WORMHOLE_GONE, (uint16_t)(fleet->id | FLEET_SUBJECT), fleet->id, 0, 0, 0, 0, 0, 0);
  }
  set_target(waypoint, WAYPOINT_TARGET_SPACE, number);
}
/* The fleet of the same player at the same position that is most worth following: the heaviest that the battle plan aims at, else any one. */
static uint32_t choose_fleet_to_follow(const struct Fleet *fleet, uint32_t position, uint16_t owner_bits)
{
  enum { PRIMARY_TARGET_MASK = 15 };
  const uint32_t plans = NEAR_AT(uint32_ua, DS_BATTLE_PLAN_PTRS + fleet->owner * sizeof(uint32_t));
  const uint16_t aim = FAR_AT(struct BattlePlan, plans + fleet->battle_plan * sizeof(struct BattlePlan))->targets & PRIMARY_TARGET_MASK;
  uint32_t any = 0, best = 0, best_mass = 0;
  uint16_t candidates = 0;
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    const uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *other = fleet_record(at);
    if (other->xy != position || (other->id & ~FLEET_NUMBER_MASK) != owner_bits) continue;
    if (CALL16(fleet_is_target, ARG32(at), aim, 1) != 0) {
      const uint32_t mass = CALL(fleet_total_mass, ARG32(at));
      if ((int32_t)mass > (int32_t)best_mass || (mass == best_mass && CALL16(random_below, 2) == 0)) {
        best_mass = mass;
        best = at;
      }
    }
    candidates++;
    if (CALL16(random_below, candidates) == 0 && (candidates == 1 || (other->last_move & FOLLOWED) == 0 || CALL16(random_below, 2) != 0)) any = at;
  }
  return best != 0 ? best : any;
}
/* A waypoint at a fleet stays with that fleet while it is where the waypoint is, else it takes another fleet that is there. */
static void follow_fleet(const struct Fleet *fleet, struct Waypoint *waypoint)
{
  const uint32_t position = waypoint->x | (uint32_t)waypoint->y << 16;
  uint32_t target = CALL(fleet_by_id, waypoint->target_id);
  if (target == 0 || fleet_record(target)->xy != position || ((fleet_record(target)->last_move & REGROUPED) != 0 && fleet_record(target)->owner != fleet->owner)) {
    target = choose_fleet_to_follow(fleet, position, waypoint->target_id & ~FLEET_NUMBER_MASK);
    if (target == 0) return;
    waypoint->target_id = fleet_record(target)->id;
    waypoint->x = fleet_record(target)->x;
    waypoint->y = fleet_record(target)->y;
  }
  fleet_record(target)->last_move |= FOLLOWED;
}
/* retarget_all_waypoints: make the waypoints of all fleets agree with where the fleets and their targets are.
 * Tag: 7:0x42c8 FUN_1030_42c8, FAR CDECL (); no result. */
DECOMP(7, 0x42c8, retarget_all_waypoints, FAR_CDECL)
void retarget_all_waypoints(void)
{
  FRAME_ENTER_REGS(48, 2);
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    const uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    struct Fleet *fleet = fleet_record(at);
    struct Waypoint *here = FLEET_WAYPOINT(fleet->waypoints, 0);
    if (may_retarget_start(fleet, here)) {
      if (fleet->planet_id == NONE) set_target(here, WAYPOINT_TARGET_SPACE, 0);
      else set_target(here, WAYPOINT_TARGET_PLANET, fleet->planet_id);
    }
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    if (inside(fleet->x) != fleet->x) here->x = fleet->x = inside(fleet->x);
    if (inside(fleet->y) != fleet->y) here->y = fleet->y = inside(fleet->y);
    for (uint16_t k = (fleet->flags & FLEET_FLAG_ORDERED) == 0; (int16_t)k < (int16_t)fleet->waypoint_count; k++) {
      struct Waypoint *waypoint = FLEET_WAYPOINT(fleet->waypoints, k);
      const uint16_t kind = waypoint->flags & WAYPOINT_TARGET_MASK;
      if (kind == WAYPOINT_TARGET_MAP_OBJECT) follow_map_object(fleet, waypoint, k);
      else if (kind == WAYPOINT_TARGET_FLEET && (waypoint->flags & WAYPOINT_KEEPS_PLACE) == 0) follow_fleet(fleet, waypoint);
    }
  }
  FRAME_LEAVE();
}

/* waypoint_target_text: the name of what a waypoint aims at.
 * Tag: 7:0x25ce FUN_1030_25ce, FAR CDECL (kind, id, position: dword, -1 = unknown); AX = DS:0x5866, the text: a planet, a fleet, a map object, or a place in space. */
DECOMP(7, 0x25ce, waypoint_target_text, FAR_CDECL)
uint16_t waypoint_target_text(uint16_t kind, uint16_t id, uint32_t key)
{
  enum { DEEP_SPACE = 849, SPACE_AT = 850, UNKNOWN = 4294967295 };
  FRAME_ENTER_REGS(0, 2);
  uint16_t text = DS_TEXT_BUFFER;
  if (id != NONE && kind == KIND_PLANET) {
    text = CALL16(planet_name_text, id);
  } else if (id != NONE && kind == KIND_FLEET) {
    text = CALL16(fleet_description, id);
  } else if (id != NONE && kind == KIND_PACKET) {
    text = CALL16(map_object_description, id);
  } else if (key == UNKNOWN) {
    copy_text(game_text(DEEP_SPACE));
  } else {
    push32(key);
    print_pushed(game_text(SPACE_AT), 2);
  }
  FRAME_LEAVE();
  return text;
}

/* fleet_has_jump_gates: does every ship of a fleet have a jump gate?
 * Tag: 7:0x4bde FUN_1030_4bde, FAR CDECL (fleet: far pointer); AX = 1 or 0. */
DECOMP(7, 0x4bde, fleet_has_jump_gates, FAR_CDECL)
uint16_t fleet_has_jump_gates(uint32_t fleet)
{
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
    if (fleet_ships(fleet_record(fleet), n) <= 0) continue;
    const struct ShipDesign *design = design_of_fleet(fleet_record(fleet), n);
    const struct DesignSlot *slots = design->slots;
    uint16_t k = 0;
    while (k < design->slot_count && (slots[k].count == 0 || slots[k].category != PARTS_MECHANICAL || slots[k].item != ITEM_JUMP_GATE)) k++;
    if (k == design->slot_count) return 0;
  }
  return 1;
}

enum { STATS_FRAME = 54, STATS_PART_AT = -30, STATS_COST_AT = -38 };
/* Add what `count` pieces of the part in the frame cost and weigh. */
static void add_part_cost(struct ShipDesign *design, uint16_t count)
{
  CALL(part_cost, g_current_player, bp_near(STATS_PART_AT), bp_near(STATS_COST_AT));
  const uint16_ua *cost = &BP_LOCAL(uint16_ua, STATS_COST_AT);
  uint16_ua *minerals = design->minerals;
  for (uint16_t n = 0; n < MINERAL_COUNT; n++) minerals[n] = (uint16_t)(minerals[n] + count * cost[n]);
  design->resources = (uint16_t)(design->resources + count * cost[MINERAL_COUNT]);
  design->mass = (uint16_t)(design->mass + count * FAR_AT(struct PartData, BP_LOCAL(struct PartQuery, STATS_PART_AT).record)->mass);
}
/* The armor of one piece of the part in the frame. */
static uint16_t part_armor(struct DesignSlot part)
{
  enum { SHIELD_ARMOR = 65, CARGO_POD_ARMOR = 50 };
  switch (part.category) {
  case PARTS_SHIELDS: return part.item == ITEM_CROBY_SHARMOR || part.item == ITEM_LANGSTON_SHELL ? SHIELD_ARMOR : 0;
  case PARTS_ARMOR: return (uint16_t)FAR_AT(struct PartData, BP_LOCAL(struct PartQuery, STATS_PART_AT).record)->value;
  case PARTS_MECHANICAL: return part.item == ITEM_MULTI_CARGO_POD ? CARGO_POD_ARMOR : 0;
  default: return 0;
  }
}
/* recompute_design_stats: work out the mass, the cost and the armor of a design from its hull and its parts.
 * Tag: 7:0x2dbe FUN_1030_2dbe, FAR CDECL (design: far pointer); no result. Regenerating shields halve the armor parts. */
DECOMP(7, 0x2dbe, recompute_design_stats, FAR_CDECL)
void recompute_design_stats(uint32_t design_ptr)
{
  enum { VERSION = 7, RATING_UNKNOWN = 4294967295 };
  FRAME_ENTER_REGS(STATS_FRAME, 2);
  struct ShipDesign *design = FAR_AT(struct ShipDesign, design_ptr);
  struct PartQuery *part = &BP_LOCAL(struct PartQuery, STATS_PART_AT);
  const bool half_armor = design->version == VERSION && has_trait(g_current_player, RACE_TRAIT_REGENERATING_SHIELDS);
  part->part.category = 0;
  part->record = CALL(hull_by_number, design->hull);
  design->mass = design->resources = 0;
  memset(design->minerals, 0, sizeof design->minerals);
  add_part_cost(design, 1);
  design->strength = FAR_AT(struct HullRecord, part->record)->strength;
  for (uint16_t n = 0; n < design->slot_count; n++) {
    const struct DesignSlot *slots = design->slots, slot = slots[n];
    if (slot.count == 0) continue;
    part->part = slot;
    CALL(check_item_usable, bp_near(STATS_PART_AT));
    add_part_cost(design, slot.count);
    const int16_t armor = (int16_t)(slot.count * part_armor(slot));
    design->strength = (uint16_t)(design->strength + (half_armor && slot.category == PARTS_ARMOR ? armor >> 1 : armor));
  }
  design->rating = RATING_UNKNOWN;
  FRAME_LEAVE();
}

/* What the scanners of a design or a fleet can do. */
enum { SEES_ALL_CLOAK = 100 /* percent of a cloak that still works against it */, STEALS_FROM_FLEETS = 1, STEALS_FROM_PLANETS = 2 };
/* fleet_scanner_ranges_slow: fleet_scanner_ranges from the parts of the designs.
 * Tag: 7:0x32a6 FUN_1030_32a6, FAR CDECL (as fleet_scanner_ranges); AX = the normal range, -1 = no scanner. *steals only grows when it is not 0 before. */
DECOMP(7, 0x32a6, fleet_scanner_ranges_slow, FAR_CDECL)
uint16_t fleet_scanner_ranges_slow(uint32_t fleet, uint16_t penetrating, uint16_t cloak, uint16_t steals)
{
  enum { FRAME = 20, PENETRATING_AT = -20, CLOAK_AT = -18, STEALS_AT = -16 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t normal = -1, most_penetrating = 0;
  BP_LOCAL(uint16_ua, STEALS_AT) = 0;
  if (cloak != 0) NEAR_AT(int16_ua, cloak) = SEES_ALL_CLOAK;
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
    if (fleet_ships(fleet_record(fleet), n) <= 0) continue;
    const uint16_t owner = fleet_record(fleet)->owner;
    const int16_t range = CALLS(design_scanner_ranges, ARG32(player_ship_design(owner, n)), owner, bp_near(PENETRATING_AT), bp_near(CLOAK_AT), bp_near(STEALS_AT));
    if (cloak != 0 && BP_LOCAL(int16_ua, CLOAK_AT) < NEAR_AT(int16_ua, cloak)) NEAR_AT(int16_ua, cloak) = BP_LOCAL(int16_ua, CLOAK_AT);
    if (steals != 0 && NEAR_AT(uint16_ua, steals) != 0) NEAR_AT(uint16_ua, steals) |= BP_LOCAL(uint16_ua, STEALS_AT);
    if (range > normal) normal = range;
    if (BP_LOCAL(int16_ua, PENETRATING_AT) > most_penetrating) most_penetrating = BP_LOCAL(int16_ua, PENETRATING_AT);
  }
  if (penetrating != 0) NEAR_AT(int16_ua, penetrating) = most_penetrating;
  FRAME_LEAVE();
  return (uint16_t)normal;
}

/* fleet_scanner_ranges: how far a fleet sees, and more about its scanners.
 * Tag: 7:0x31a2 FUN_1030_31a2, FAR CDECL (fleet: far pointer; near pointers, each may be 0, to: the range inside planets, the percentage of a cloak that
 * still works, STEALS_* bits); AX = the normal range, -1 = no scanner.
 * While the turn is made ShipDesign.rating holds all of it for each design (22:0x0000 packs it). */
DECOMP(7, 0x31a2, fleet_scanner_ranges, FAR_CDECL)
uint16_t fleet_scanner_ranges(uint32_t fleet, uint16_t penetrating, uint16_t cloak, uint16_t steals)
{
  enum { RANGE_MASK = 2047, NO_SCANNER = 2047, PENETRATING_SHIFT = 11, CLOAK_SHIFT = 22, CLOAK_MASK = 127, STEALS_SHIFT = 29 };
  FRAME_ENTER_REGS(22, 2);
  if (!making_turns()) {
    const uint16_t answer = CALL16(fleet_scanner_ranges_slow, ARG32(fleet), penetrating, cloak, steals);
    FRAME_LEAVE();
    return answer;
  }
  int16_t normal = -1, most_penetrating = 0, least_cloak = SEES_ALL_CLOAK;
  uint16_t all_steals = 0;
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
    if (fleet_ships(fleet_record(fleet), n) <= 0) continue;
    const uint32_t packed = design_of_fleet(fleet_record(fleet), n)->rating;
    const int16_t range = packed & RANGE_MASK, inside_planets = packed >> PENETRATING_SHIFT & RANGE_MASK, cloaked = packed >> CLOAK_SHIFT & CLOAK_MASK;
    if (range != NO_SCANNER && range > normal) normal = range;
    if (inside_planets > most_penetrating) most_penetrating = inside_planets;
    if (cloaked < least_cloak) least_cloak = cloaked;
    all_steals |= (uint16_t)(packed >> STEALS_SHIFT);
  }
  if (penetrating != 0) NEAR_AT(int16_ua, penetrating) = most_penetrating;
  if (cloak != 0) NEAR_AT(int16_ua, cloak) = least_cloak;
  if (steals != 0) NEAR_AT(uint16_ua, steals) = all_steals;
  FRAME_LEAVE();
  return (uint16_t)normal;
}

/* distance_text: the distance of two positions with two decimals: "12.34 Light Years".
 * Tag: 7:0x285c FUN_1030_285c, FAR CDECL (from, to: dwords x and y); AX = DS:0x5866, the text; x87. With a big font the unit is short. */
DECOMP(7, 0x285c, distance_text, FAR_CDECL)
uint16_t distance_text(uint32_t from, uint32_t to)
{
  enum { LIGHT_YEARS = 847, L_Y = 848, BIG_LINES = 14, AFTER_POINT = 2, LIGHT_YEARS_LETTERS = 13, L_Y_LETTERS = 6 };
  FRAME_ENTER(8);
  const int32_t hundredths = fp80_to_i32_ftol(fp80_add(fp80_mul(fp80_from_f64(distance_of(from, to)), fp80_from_f64(100.0)), fp80_from_f64(0.5)));
  const bool short_unit = (int16_t)g_text_line_height > BIG_LINES;
  const uint16_t length = print_long_value(short_unit ? L_Y : LIGHT_YEARS, (uint32_t)hundredths);
  /* the two last digits move over the first blank behind the number to make room for the point */
  uint8_t *point = &NEAR_AT(uint8_t, DS_TEXT_BUFFER + length - (short_unit ? L_Y_LETTERS : LIGHT_YEARS_LETTERS) - AFTER_POINT);
  memmove(point + 1, point, AFTER_POINT);
  *point = '.';
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

/* planet_scanner_range: how far the scanner of a planet sees, in light years.
 * Tag: 7:0x302e FUN_1030_302e, FAR CDECL (planet: far pointer, out: near pointer to the range inside planets, or 0); AX = the range; x87.
 * Alternate Reality has no planet scanner: sqrt(colonists / 10), and half of it inside planets from an Ultra Station on. The others have the
 * best scanner the owner can build when the planet has one; a negative range in its record means that it also sees half as far inside
 * planets. A race without advanced scanners sees twice as far (Alternate Reality 1.412 times) but not inside planets. */
DECOMP(7, 0x302e, planet_scanner_range, FAR_CDECL)
int16_t planet_scanner_range(uint32_t planet, uint16_t out)
{
  enum { FRAME = 18, SCANNER_AT = -12, NO_SCANNER = 126976 /* installations_2 */, ULTRA_STATION = 35, ROOT_2 = 1412, THOUSAND = 1000, TENTHS = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *record = FAR_AT(struct Planet, planet);
  const uint16_t current = g_current_player;
  int16_t range = 0, penetrating = 0;
  g_current_player = record->owner;
  if (primary_trait(record->owner) == PRIMARY_TRAIT_ALTERNATE_REALITY) {
    range = (int16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(fp80_from_i32((int32_t)(record->surface_cargo[3] * TENTHS))));
    if (has_trait(g_current_player, RACE_TRAIT_NO_ADVANCED_SCANNERS)) {
      range = (int16_t)(ROOT_2 * range / THOUSAND);
    } else if ((record->flags & PLANET_FLAG_HAS_STARBASE) != 0) {
      const uint32_t base = player_starbase_design(record->owner, record->starbase & PLANET_STARBASE_DESIGN_MASK);
      if ((int16_t)FAR_AT(struct ShipDesign, base)->hull >= ULTRA_STATION) penetrating = (int16_t)(range / 2);
    }
  } else if ((record->installations_2 & NO_SCANNER) != NO_SCANNER) {
    CALL(best_planet_scanner, bp_near(SCANNER_AT));
    range = FAR_AT(struct PartData, BP_LOCAL(struct PartQuery, SCANNER_AT).record)->value;
    if (range < 0) {
      range = (int16_t)-range;
      penetrating = range >> 1;
    }
    if (has_trait(g_current_player, RACE_TRAIT_NO_ADVANCED_SCANNERS)) range = (int16_t)(range * 2);
  }
  if (out != 0) NEAR_AT(int16_ua, out) = penetrating;
  g_current_player = current;
  FRAME_LEAVE();
  return range;
}

/* A search for the nearest thing. */
struct Search {
  uint16_t x, y;
  int32_t limit; /* the square of the greatest distance that still counts */
  struct NearestHit hit;
};
static int32_t square(int16_t difference) { return difference * difference; }
/* The square of the distance to a position, or -1 when it is too far. */
static int32_t distance_if_near(const struct Search *search, uint32_t position)
{
  const int32_t across = square((int16_t)(search->x - (uint16_t)position));
  if (across > search->limit) return -1;
  const int32_t distance = (int32_t)((uint32_t)across + (uint32_t)square((int16_t)(search->y - (uint16_t)(position >> 16))));
  return distance > search->limit ? -1 : distance;
}
static void set_hit(struct NearestHit *hit, uint16_t kind, uint16_t number)
{
  if (kind == NEAREST_PLANETS) hit->planet = number;
  else if (kind == NEAREST_FLEETS) hit->fleet = number;
  else if (kind == NEAREST_WAYPOINTS) hit->waypoint = number;
  else hit->map_object = number;
  hit->kinds |= kind;
}
static void new_hit(struct NearestHit *hit, uint16_t kind, uint16_t number, uint32_t position)
{
  *hit = (struct NearestHit){position, kind, 0, NONE, NONE, NONE, NONE};
  set_hit(hit, kind, number);
}
/* Take a thing when it is nearer than the hit. When it is at the same position, or as near as a hit of none of the kinds in `before`, it only comes with
 * the hit; then `better` says whether it takes the place of one of its own kind. */
static void offer(struct Search *search, uint16_t kind, uint16_t before, uint16_t number, uint32_t position, bool better)
{
  struct NearestHit *hit = &search->hit;
  const int32_t distance = distance_if_near(search, position);
  if (distance < 0) return;
  if ((distance == search->limit && (hit->first_kind & before) == 0) || position == hit->position) {
    if ((hit->kinds & kind) != 0 && !better) return;
    if (hit->first_kind != 0) set_hit(hit, kind, number);
    else new_hit(hit, kind, number, position);
  } else if (distance < search->limit) {
    search->limit = distance;
    new_hit(hit, kind, number, position);
  }
}
static void search_planets(struct Search *search)
{
  for (int16_t n = 0; n < (int16_t)g_planet_count_in_game; n++) {
    const uint32_t position = planet_position((uint16_t)n);
    const int32_t distance = distance_if_near(search, position);
    if (distance < 0 || (distance == search->limit && distance != 0)) continue;
    search->limit = distance;
    new_hit(&search->hit, NEAREST_PLANETS, (uint16_t)n, position);
  }
}
/* A fleet of the player is better than one of somebody else. */
static void search_fleets(struct Search *search)
{
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    const uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = fleet_record(at);
    const uint16_t kept = search->hit.fleet;
    const bool better = fleet->owner == g_current_player && (kept == NONE || fleet_record(fleet_table_entry(kept))->owner != g_current_player);
    offer(search, NEAREST_FLEETS, NEAREST_PLANETS, (uint16_t)n, fleet->xy, better);
  }
}
/* The waypoints of the selected fleet; the selected one is better than the others. */
static void search_waypoints(struct Search *search)
{
  const struct Fleet *fleet = &NEAR_AT(struct Fleet, DS_CURRENT_FLEET);
  if (g_selection_kind_maybe != KIND_FLEET) return;
  for (int16_t n = (int16_t)(fleet->waypoint_count - 1); n >= 0; n--) {
    const struct Waypoint *waypoint = FLEET_WAYPOINT(fleet->waypoints, n);
    offer(search, NEAREST_WAYPOINTS, NEAREST_PLANETS | NEAREST_FLEETS | NEAREST_MAP_OBJECTS, (uint16_t)n, waypoint->x | (uint32_t)waypoint->y << 16,
          g_selection_extra_maybe == (uint16_t)n);
  }
}
/* find_nearest_object: what is nearest to a position of the map.
 * Tag: 7:0x294e FUN_1030_294e, FAR CDECL (x, y, NEAREST_* bits, out: near pointer to a struct NearestHit, or 0); AX = 1 when there is something.
 * A second search adds the things of the other kinds that are exactly where the hit is. */
DECOMP(7, 0x294e, find_nearest_object, FAR_CDECL)
uint16_t find_nearest_object(uint16_t x, uint16_t y, uint16_t kinds, uint16_t out)
{
  enum { FRAME = 54, AGAIN_AT = -54, NEAR_PIXELS = 20, ANYWHERE = 1000000000 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Search search = {x, y, ANYWHERE, {0, 0, 0, NONE, NONE, NONE, NONE}};
  struct NearestHit *hit = &search.hit;
  if ((kinds & NEAREST_NEAR_ONLY) != 0) search.limit = square(CALLS(pixels_to_map, NEAR_PIXELS));
  else if ((kinds & NEAREST_EXACT) != 0) search.limit = 0;
  if ((kinds & NEAREST_PLANETS) != 0) search_planets(&search);
  if ((kinds & NEAREST_FLEETS) != 0) search_fleets(&search);
  for (uint16_t n = 0; (kinds & NEAREST_MAP_OBJECTS) != 0 && n < map_objects(); n++)
    offer(&search, NEAREST_MAP_OBJECTS, NEAREST_PLANETS | NEAREST_FLEETS, n, FAR_AT(struct MapObject, map_object_at(n))->xy, false);
  if ((kinds & NEAREST_WAYPOINTS) != 0) search_waypoints(&search);
  if ((kinds & NEAREST_NO_SECOND_ROUND) == 0 && hit->first_kind != 0) {
    const uint16_t others = (uint16_t)((~kinds & NEAREST_ALL_KINDS) | NEAREST_EXACT | NEAREST_NO_SECOND_ROUND);
    if (CALL16(find_nearest_object, ARG32(hit->position), others, bp_near(AGAIN_AT)) != 0) {
      const struct NearestHit again = BP_LOCAL(struct NearestHit, AGAIN_AT);
      if (again.planet != NONE) hit->planet = again.planet;
      if (again.fleet != NONE) hit->fleet = again.fleet;
      if (again.waypoint != NONE) hit->waypoint = again.waypoint;
      if (again.map_object != NONE) hit->map_object = again.map_object;
      hit->kinds |= again.kinds;
    }
  }
  if (out != 0) memcpy(LINN(out), hit, sizeof *hit);
  FRAME_LEAVE();
  return hit->first_kind != 0;
}

/* What a jump through stargates does to a fleet: these, or with JUMP_POSSIBLE some of the bits. */
enum { JUMP_UNKNOWN = -1, JUMP_NEVER = 0, JUMP_POSSIBLE = 1, JUMP_DANGER = 2 /* ships can be lost */, JUMP_UNLOAD = 4 /* the cargo cannot come along */ };
enum { JUMP_FRAME = 34, JUMP_HIT_AT = -34, JUMP_LOSS_AT = -14 };
/* One end of a jump. */
struct JumpEnd {
  bool is_planet;
  bool is_own;      /* the owner of the fleet has the planet */
  bool is_deserted; /* nobody had it this year */
  int16_t gate;     /* the item, -1 = none */
};
static struct JumpEnd look_at_jump_end(uint32_t position, uint16_t owner)
{
  struct JumpEnd end = {.gate = -1};
  end.is_planet = CALL16(find_nearest_object, ARG32(position), NEAREST_PLANETS | NEAREST_EXACT, bp_near(JUMP_HIT_AT)) != 0;
  if (!end.is_planet) return end;
  const uint32_t at = CALL(planet_by_id, BP_LOCAL(struct NearestHit, JUMP_HIT_AT).planet);
  if (at == 0) return end;
  const struct Planet *planet = FAR_AT(struct Planet, at);
  end.is_own = planet->owner == owner;
  end.is_deserted = planet->owner == NONE && planet->turn == g_current_turn;
  if (end.is_own) end.gate = CALLS(planet_stargate, ARG32(at));
  return end;
}
/* The jump between two gates of the player. */
static int16_t check_jump_between(uint32_t fleet, int16_t from_gate, int16_t to_gate, uint32_t from, uint32_t to)
{
  enum { LOWEST = -2, HIGHEST = 32765 /* other answers do not count */ };
  const struct Fleet *record = fleet_record(fleet);
  int16_t result = JUMP_POSSIBLE;
  if (primary_trait(record->owner) != PRIMARY_TRAIT_INTERSTELLAR_TRAVELER)
    for (uint16_t kind = 0; kind < 4; kind++)
      if ((int32_t)record->cargo[kind] > 0) result |= JUMP_UNLOAD;
  const uint16_t distance = (uint16_t)fp80_to_i32_ftol(fp80_from_f64(distance_of(from, to)));
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
    if (record->ship_count[slot] == 0) continue;
    const int16_t answer = CALLS(stargate_jump_loss, (uint16_t)from_gate, (uint16_t)to_gate, distance, design_of_fleet(record, slot)->mass, bp_near(JUMP_LOSS_AT));
    if (answer < LOWEST || answer > HIGHEST) continue;
    if (answer <= 0) return JUMP_NEVER;
    if (answer == 1 && BP_LOCAL(int16_ua, JUMP_LOSS_AT) > 0) result |= JUMP_DANGER;
  }
  return result;
}
static int16_t check_jump(uint32_t fleet, uint32_t from, uint32_t to)
{
  const uint16_t owner = fleet_record(fleet)->owner;
  const struct JumpEnd end = look_at_jump_end(to, owner);
  if (!end.is_planet || end.is_deserted || (end.is_own && end.gate < 0)) return JUMP_NEVER;
  const struct JumpEnd start = look_at_jump_end(from, owner);
  int16_t start_gate = start.gate;
  if (start_gate < 0) {
    if (CALL16(fleet_has_jump_gates, ARG32(fleet)) == 0) return !start.is_planet || start.is_deserted || start.is_own ? JUMP_NEVER : JUMP_UNKNOWN;
    start_gate = end.gate;
  }
  return end.is_own ? check_jump_between(fleet, start_gate, end.gate, from, to) : JUMP_UNKNOWN;
}
/* check_stargate_jump: can a fleet jump from one place to another?
 * Tag: 7:0x49b6 FUN_1030_49b6, FAR CDECL (fleet: far pointer, from, to: dwords x and y); AX = JUMP_*; x87.
 * A fleet with jump gates needs no stargate at the start. What gates other players have is not known. */
DECOMP(7, 0x49b6, check_stargate_jump, FAR_CDECL)
int16_t check_stargate_jump(uint32_t fleet, uint32_t place_a, uint32_t place_b)
{
  FRAME_ENTER_REGS(JUMP_FRAME, 2);
  const int16_t result = check_jump(fleet, place_a, place_b);
  FRAME_LEAVE();
  return result;
}

/* route_time_text: how many years a fleet needs for the first legs of its route, or why it cannot do it.
 * Tag: 7:0x2668 FUN_1030_2668, FAR CDECL (device context whose text color shows a problem, or 0, fleet: far pointer, out: near pointer, legs, short: "3y");
 * AX = the length; x87. The s of "years" is written behind the text without a 0 after it. */
DECOMP(7, 0x2668, route_time_text, FAR_CDECL)
uint16_t route_time_text(uint16_t hdc, uint32_t fleet, uint16_t text, uint16_t legs, uint16_t singular)
{
  enum { YEARS = 800, NEVER = 801, DANGER = 804, UNLOAD = 805, UNCERTAIN = 806, YEARS_SHORT = 1165, STARGATE = 11 /* in the place of the warp */, PROBLEM_COLOR = 32639 };
  FRAME_ENTER_REGS(18, 2);
  uint16_t years = 0, problem = 0;
  for (int16_t leg = 0; problem == 0 && leg < (int16_t)legs; leg++) {
    const struct Waypoint *from = FLEET_WAYPOINT(fleet_record(fleet)->waypoints, leg), *to = from + 1;
    const uint32_t start = from->x | (uint32_t)from->y << 16, end = to->x | (uint32_t)to->y << 16;
    const int16_t distance = (int16_t)fp80_to_i32_ftol(fp80_from_f64(distance_of(start, end))), warp = (to->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT;
    int16_t speed = (int16_t)(warp * warp);
    if (warp >= STARGATE) {
      const int16_t jump = CALLS(check_stargate_jump, ARG32(fleet), ARG32(start), ARG32(end));
      speed = 8000;
      if (jump != JUMP_POSSIBLE) problem = jump == JUMP_UNKNOWN ? UNCERTAIN : jump == JUMP_NEVER ? NEVER : (jump & JUMP_DANGER) != 0 ? DANGER : UNLOAD;
    } else if (warp == 0) {
      problem = NEVER;
    }
    if (problem == 0) years = (uint16_t)(years + (distance <= speed ? 1 : (int16_t)(distance + speed - 1) / speed));
  }
  uint16_t length;
  if (problem != 0) {
    if (hdc != 0) SetTextColor(hdc, problem == NEVER ? RED : PROBLEM_COLOR);
    length = CALL16(load_string_near, problem, text);
  } else {
    length = (uint16_t)print_int(ds_far(text), game_text(singular == 0 ? YEARS : YEARS_SHORT), years);
    if (years != 1 && singular == 0) NEAR_AT(uint8_t, text + length++) = 's';
  }
  FRAME_LEAVE();
  return length;
}

static double fourth_power(int16_t range) { return (double)range * range * ((double)range * range); }
static int16_t fourth_root(double sum) { return (int16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(crt_sqrt_34_0d68(fp80_from_f64(sum)))); }
/* The scanners of a design. More scanners see farther: the fourth powers of the ranges are added. */
struct ScannerSums {
  double normal, penetrating;
  bool any;         /* it has a scanner */
  uint16_t steals;
  uint16_t tachyon; /* detectors */
};
static void add_ranges(struct ScannerSums *sums, uint8_t count, int16_t normal, int16_t penetrating)
{
  sums->normal += count * fourth_power(normal);
  sums->penetrating += count * fourth_power(penetrating);
}
static void add_scanner(struct ScannerSums *sums, struct DesignSlot slot)
{
  enum { PICK_POCKET = 5, ROBBER_BARON = 14, CHAMELEON_RANGE = 45, ROBBER_BARON_RANGE = 120, CODED = 3 };
  static const uint8_t coded_ranges[CODED] = {50, 100, 200}; /* for 1, 2 and more in the record */
  const uint32_t record = CALL(scanner_by_number, slot.item);
  CALL(scanner_by_number, slot.item);
  const int16_t range = FAR_AT(struct PartData, record)->value, code = FAR_AT(struct PartData, record)->power;
  int16_t penetrating = code <= 0 ? 0 : coded_ranges[code < CODED ? code - 1 : CODED - 1];
  sums->any = true;
  if (slot.item == ITEM_CHAMELEON_SCANNER) {
    penetrating = CHAMELEON_RANGE;
  } else if (slot.item == PICK_POCKET) {
    penetrating = 0;
    sums->steals |= STEALS_FROM_FLEETS;
  } else if (slot.item == ROBBER_BARON) {
    penetrating = ROBBER_BARON_RANGE;
    sums->steals |= STEALS_FROM_FLEETS | STEALS_FROM_PLANETS;
  }
  add_ranges(sums, slot.count, range, penetrating);
}
/* Jacks of all trades have scanners in these hulls: 20 light years for each level in electronics, half of that inside planets. */
static void add_built_in_scanner(struct ScannerSums *sums, uint16_t player)
{
  enum { ELECTRONICS = 4, TUTORIAL_LEVEL = 2, NORMAL_PER_LEVEL = 20, PENETRATING_PER_LEVEL = 10, TUTORIAL_GAME = 8 };
  const int16_t level = (g_game_flags & TUTORIAL_GAME) != 0 ? TUTORIAL_LEVEL : player_row(player)->tech_levels[ELECTRONICS];
  add_ranges(sums, 1, (int16_t)(NORMAL_PER_LEVEL * level), (int16_t)(PENETRATING_PER_LEVEL * level));
}
/* design_scanner_ranges: how far a design sees, and more about its scanners.
 * Tag: 7:0x336a FUN_1030_336a, FAR CDECL (design: far pointer, owner or -1, near pointers as in fleet_scanner_ranges); AX = the normal range, -1 = no
 * scanner; x87. Some shields, armors and weapons see too. A race without advanced scanners sees twice as far. */
DECOMP(7, 0x336a, design_scanner_ranges, FAR_CDECL)
int16_t design_scanner_ranges(uint32_t design, int16_t owner, uint16_t penetrating, uint16_t cloak, uint16_t steals)
{
  enum { SCOUT = 4, DESTROYER = 6, POLY_SHELL_RANGE = 80, MUNITION_RANGE = 150, LANGSTON_RANGE = 50 /* half of each inside planets */ };
  /* the percentage of a cloak that still works against so many tachyon detectors */
  static const uint8_t cloak_left[] = {100, 95, 93, 91, 90, 89, 88, 87, 86, 86, 85, 84, 84, 83, 83, 82, 82, 81};
  FRAME_ENTER_REGS(70, 2);
  struct ScannerSums sums = {0};
  const struct ShipDesign *ship = FAR_AT(struct ShipDesign, design);
  const bool is_player = owner != -1;
  if (is_player && primary_trait((uint16_t)owner) == PRIMARY_TRAIT_ALL_TRADES && ship->hull >= SCOUT && ship->hull <= DESTROYER) add_built_in_scanner(&sums, (uint16_t)owner);
  for (uint16_t n = 0; n < ship->slot_count; n++) {
    const struct DesignSlot *slots = ship->slots, slot = slots[n];
    if (slot.count == 0) continue;
    if (slot.category == PARTS_SCANNERS) add_scanner(&sums, slot);
    else if (slot.category == PARTS_ARMOR && slot.item == ITEM_MEGA_POLY_SHELL) add_ranges(&sums, slot.count, POLY_SHELL_RANGE, POLY_SHELL_RANGE / 2);
    else if (slot.category == PARTS_BEAMS && slot.item == ITEM_MULTI_CONTAINED_MUNITION) add_ranges(&sums, slot.count, MUNITION_RANGE, MUNITION_RANGE / 2);
    else if (slot.category == PARTS_SHIELDS && slot.item == ITEM_LANGSTON_SHELL) add_ranges(&sums, slot.count, LANGSTON_RANGE, LANGSTON_RANGE / 2);
    else if (slot.category == PARTS_ELECTRICAL && slot.item == ITEM_TACHYON_DETECTOR) sums.tachyon = (uint16_t)(sums.tachyon + slot.count);
  }
  int16_t range = -1;
  if (sums.normal > 0 || sums.any) {
    range = fourth_root(sums.normal);
    if (is_player && has_trait((uint16_t)owner, RACE_TRAIT_NO_ADVANCED_SCANNERS)) range = (int16_t)(range * 2);
  }
  if (penetrating != 0) NEAR_AT(int16_ua, penetrating) = fourth_root(sums.penetrating);
  if (steals != 0) NEAR_AT(uint16_ua, steals) = sums.steals;
  if (cloak != 0) NEAR_AT(uint16_ua, cloak) = cloak_left[sums.tachyon < sizeof cloak_left ? sums.tachyon : sizeof cloak_left - 1];
  FRAME_LEAVE();
  return range;
}

/* What makes the score of a player. */
struct ScoreParts {
  int32_t points;
  int32_t resources;
  uint16_t planets;
  uint16_t starbases;     /* that can build ships */
  uint16_t ships[3];      /* unarmed, escort and capital ships, packed */
  uint16_t tech;          /* the sum of the levels */
};
STATIC_SIZE(struct ScoreParts, 20);
/* 1 to 6 points for the colonists of each planet, 3 for each starbase with a dock, and 1 for each 30 resources. */
static void score_planets(struct ScoreParts *score, uint16_t player)
{
  enum { COLONISTS_PER_POINT = 1000 /* in hundreds */, MOST_FOR_COLONISTS = 6, RESOURCES_PER_POINT = 30, FOR_STARBASE = 3 };
  for (uint16_t n = 0; n < g_planet_count; n++) {
    const uint32_t at = planet_at(n);
    const struct Planet *planet = FAR_AT(struct Planet, at);
    if (planet->owner != player) continue;
    score->planets++;
    const int32_t points = (int32_t)(planet->surface_cargo[3] + COLONISTS_PER_POINT - 1) / COLONISTS_PER_POINT;
    score->points += points > MOST_FOR_COLONISTS ? MOST_FOR_COLONISTS : points;
    if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0) {
      const uint32_t base = player_starbase_design(player, planet->starbase & PLANET_STARBASE_DESIGN_MASK);
      if (FAR_AT(struct HullRecord, CALL(hull_by_number, FAR_AT(struct ShipDesign, base)->hull))->hold != 0) score->starbases++;
    }
    score->resources += CALLS(planet_resources_per_year, ARG32(at), player);
  }
  score->points += score->resources / RESOURCES_PER_POINT + FOR_STARBASE * score->starbases;
}
/* 1 point for each level up to 3, 2 for 4 to 6, 3 for 7 to 9 and 4 from 10 on. */
static void score_technology(struct ScoreParts *score, const struct Player *player)
{
  const int8_t *levels = player->tech_levels;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    const int16_t level = levels[field];
    score->tech = (uint16_t)(score->tech + level);
    score->points += level < 4 ? level : level < 7 ? 2 * level - 3 : level < 10 ? 3 * level - 9 : 4 * level - 18;
  }
}
/* Half a point for an unarmed ship and 2 for an escort, but not for more ships than planets; capital ships count 8 * ships * planets / (ships + planets). */
static void score_ships(struct ScoreParts *score, uint16_t player)
{
  enum { UNARMED = 0, ESCORT = 1, CAPITAL = 2, CLASSES = 3, NOT_USED = 3, CAPITAL_RATING = 2000 };
  uint16_t class_of[FLEET_DESIGN_SLOTS];
  for (uint16_t n = 0; n < FLEET_DESIGN_SLOTS; n++) {
    const uint32_t design = player_ship_design(player, n);
    class_of[n] = NOT_USED;
    if ((FAR_AT(struct ShipDesign, design)->flags & DESIGN_FLAG_FREE) != 0) continue;
    const int32_t rating = (int32_t)CALL(design_battle_rating, ARG32(design));
    class_of[n] = rating <= 0 ? UNARMED : rating < CAPITAL_RATING ? ESCORT : CAPITAL;
  }
  int32_t ships[CLASSES + 1] = {0};
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    const uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = fleet_record(at);
    if (fleet->owner != player || (fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++)
      if (fleet_ships(fleet, slot) > 0) ships[class_of[slot]] += fleet_ships(fleet, slot);
  }
  const int32_t planets = score->planets;
  score->points += (ships[UNARMED] < planets ? ships[UNARMED] : planets) / 2 + (ships[ESCORT] < planets ? ships[ESCORT] : planets) * 2;
  if (ships[CAPITAL] > 0) score->points += (int32_t)((uint32_t)planets * (uint32_t)ships[CAPITAL] * 8) / (planets + ships[CAPITAL]);
  for (uint16_t n = 0; n < CLASSES; n++) score->ships[n] = pack_count_with_exponent((uint32_t)ships[n]);
}
/* player_score: the score of a player.
 * Tag: 7:0x3832 FUN_1030_3832, FAR CDECL (player, out: near pointer to a struct ScoreParts, or 0); DX:AX = the points. */
DECOMP(7, 0x3832, player_score, FAR_CDECL)
uint32_t player_score(uint16_t player, uint16_t out)
{
  enum { OUT_OF_THE_GAME = 1 /* Player.turn_flags */ };
  FRAME_ENTER_REGS(88, 2);
  struct ScoreParts score = {0};
  score_planets(&score, player);
  if ((player_row(player)->turn_flags & OUT_OF_THE_GAME) == 0) score_technology(&score, player_row(player));
  score_ships(&score, player);
  if (out != 0) memcpy(LINN(out), &score, sizeof score);
  FRAME_LEAVE();
  return (uint32_t)score.points;
}

/* The growth rate of a planet in hundredths of a percent: less above a quarter of its capacity, negative when it is too full. */
static int32_t crowded_rate(int32_t rate, int32_t colonists, int32_t capacity)
{
  enum { WHOLE = 1000, QUARTER_LEFT_SQUARED = 562500 /* 750 * 750 */, MOST_DYING = -300 };
  if (capacity / 4 >= colonists) return rate;
  const int32_t filled = (int32_t)((uint32_t)colonists * WHOLE) / capacity;
  if (colonists < capacity) return (int32_t)((uint32_t)((WHOLE - filled) * (WHOLE - filled)) * (uint32_t)rate) / QUARTER_LEFT_SQUARED;
  const int32_t dying = 99 - filled / 10;
  return (dying < MOST_DYING ? MOST_DYING : dying) * 4;
}
/* planet_population_change: how many colonists (in hundreds) a planet gets or loses in a year.
 * Tag: 7:0x46fc FUN_1030_46fc, FAR CDECL (planet: far pointer, apply it); DX:AX = the change.
 * Planet.installations keeps the hundredths in its low byte. On a bad planet a tenth of its (negative) value in percent dies. */
DECOMP(7, 0x46fc, planet_population_change, FAR_CDECL)
int32_t planet_population_change(uint32_t planet, uint16_t apply)
{
  enum { HUNDREDTHS = 100, BIG = 10000000, ABOUT_FULL = 10, HALF_GROWTH = 4 /* Player.turn_flags */ };
  FRAME_ENTER_REGS(20, 2);
  struct Planet *record = FAR_AT(struct Planet, planet);
  const int32_t colonists = (int32_t)record->surface_cargo[3];
  const uint16_t owner = record->owner;
  if (owner == NONE || colonists == 0) {
    FRAME_LEAVE();
    return 0;
  }
  uint8_t *kept = (uint8_t *)&record->installations;
  const int16_t value = CALLS(planet_value, ARG32(planet), owner);
  int32_t change; /* in hundredths */
  if (value < 0) {
    change = (int32_t)((uint32_t)-value * (uint32_t)colonists) / 10;
    change = change < 1 ? -1 : -change;
  } else {
    const int32_t capacity = (int32_t)CALL(planet_capacity, record->id, owner);
    int32_t rate = (int16_t)(CALLS(race_growth_rate, owner) * value);
    if (making_turns() && (player_row(owner)->turn_flags & HALF_GROWTH) != 0) rate >>= 1;
    if (colonists >= capacity && colonists < add32(capacity, ABOUT_FULL)) {
      FRAME_LEAVE();
      return 0;
    }
    rate = crowded_rate(rate, colonists, capacity);
    change = (int32_t)((uint32_t)(rate / HUNDREDTHS) * (uint32_t)colonists);
    if (change < BIG) change = (int32_t)((uint32_t)rate * (uint32_t)colonists) / HUNDREDTHS;
    if (change == 0) change = 1;
  }
  int32_t whole = change / HUNDREDTHS;
  int16_t rest = (int16_t)(*kept + change % HUNDREDTHS);
  if (rest >= HUNDREDTHS && value >= 0) {
    whole++;
    rest = (int16_t)(rest - HUNDREDTHS);
  } else if (rest < 0) {
    whole--;
    rest = (int16_t)(rest + HUNDREDTHS);
  }
  if (apply != 0) {
    *kept = (uint8_t)rest;
    record->surface_cargo[3] += (uint32_t)whole;
  }
  FRAME_LEAVE();
  return whole;
}
