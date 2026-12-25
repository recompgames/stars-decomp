/* Decompiled code segment 2 (NE segment 2, selector 0x0010).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg02.c.
 *
 * The parts and hulls: their tables lie in this code segment, and the functions tell where a record is and whether the race of the
 * current player may build it. */
#include <string.h>

#include "src/stars.h"

/* The tables of the parts: DesignSlot.category, the number of parts, the bytes of a record and the place of the first one. */
enum {
  PART_ENGINE = 1, PART_SCANNER = 2, PART_SHIELD = 4, PART_ARMOR = 8, PART_BEAM = 16, PART_TORPEDO = 32, PART_BOMB = 64, PART_MINING_ROBOT = 128,
  PART_MINE_LAYER = 256, PART_ORBITAL = 512, PART_STARBASE_HULL = 1024, PART_ELECTRICAL = 2048, PART_MECHANICAL = 4096, PART_TERRAFORMING = 8192,
  PART_SHIP_HULL = 16384, PART_PLANETARY = 32768
};
struct PartTable {
  uint16_t category, count, record_size, first;
};
enum {
  SHIP_HULLS = 32, HULL_SIZE = sizeof(struct HullRecord), SHIP_HULLS_AT = 5292, STARBASE_HULLS_AT = 1475, STARBASE_TEMPLATES_AT = 911, SHIP_TEMPLATES_AT = 2190,
  ENGINE_SIZE = 78, ENGINES_AT = 19356, SCANNER_SIZE = 56, SCANNERS_AT = 17812, PART_SIZE = 54, PLANETARY_AT = 13978
};
static const struct PartTable part_tables[] = {
  {PART_ENGINE, 16, ENGINE_SIZE, ENGINES_AT}, {PART_SCANNER, 16, SCANNER_SIZE, SCANNERS_AT}, {PART_SHIELD, 10, PART_SIZE, 17272},
  {PART_ARMOR, 12, PART_SIZE, 18708}, {PART_BEAM, 24, 60, 9868}, {PART_TORPEDO, 12, 60, 11308}, {PART_BOMB, 15, 58, 12028},
  {PART_MINING_ROBOT, 8, PART_SIZE, 14788}, {PART_MINE_LAYER, 10, PART_SIZE, 15220}, {PART_ORBITAL, 16, 56, 15},
  {PART_STARBASE_HULL, 5, HULL_SIZE, STARBASE_HULLS_AT}, {PART_ELECTRICAL, 17, PART_SIZE, 16354}, {PART_MECHANICAL, 11, PART_SIZE, 15760},
  {PART_TERRAFORMING, 20, PART_SIZE, 12898}, {PART_SHIP_HULL, SHIP_HULLS, HULL_SIZE, SHIP_HULLS_AT}, {PART_PLANETARY, 15, PART_SIZE, PLANETARY_AT}
};

static uint32_t table_record(uint16_t first, uint16_t size, uint16_t number) { return MK_FP(SEG_SEL(2), (uint16_t)(first + number * size)); }

/* starbase_hull_by_number: the record of a starbase hull.
 * Tag: 2:0x0000 FUN_1008_0000, FAR CDECL (number); far address of a HullRecord. */
DECOMP(2, 0x0000, starbase_hull_by_number, FAR_CDECL)
uint32_t starbase_hull_by_number(int16_t index)
{
  return table_record(STARBASE_HULLS_AT, HULL_SIZE, (uint16_t)index);
}

/* hull_by_number: the record of a hull: ships first, then the starbases.
 * Tag: 2:0x507c FUN_1008_507c, FAR CDECL (number); far address of a HullRecord. */
DECOMP(2, 0x507c, hull_by_number, FAR_CDECL)
uint32_t hull_by_number(int16_t index)
{
  FRAME_ENTER_REGS(0, 1);
  const uint32_t record = index >= SHIP_HULLS ? CALL(starbase_hull_by_number, (uint16_t)(index - SHIP_HULLS))
                                              : table_record(SHIP_HULLS_AT, HULL_SIZE, (uint16_t)index);
  FRAME_LEAVE();
  return record;
}

/* engine_by_number: the record of an engine.
 * Tag: 2:0x50a2 FUN_1008_50a2, FAR CDECL (number); far address. */
DECOMP(2, 0x50a2, engine_by_number, FAR_CDECL)
uint32_t engine_by_number(int16_t index)
{
  return table_record(ENGINES_AT, ENGINE_SIZE, (uint16_t)index);
}

/* scanner_by_number: the record of a ship scanner.
 * Tag: 2:0x50b0 FUN_1008_50b0, FAR CDECL (number); far address. */
DECOMP(2, 0x50b0, scanner_by_number, FAR_CDECL)
uint32_t scanner_by_number(int16_t index)
{
  return table_record(SCANNERS_AT, SCANNER_SIZE, (uint16_t)index);
}

/* ship_templates: the ready-made ship designs.
 * Tag: 2:0x50be FUN_1008_50be, FAR CDECL (); far address of the first. */
DECOMP(2, 0x50be, ship_templates, FAR_CDECL)
uint32_t ship_templates(void)
{
  return MK_FP(SEG_SEL(2), SHIP_TEMPLATES_AT);
}

/* starbase_templates: the ready-made starbase designs.
 * Tag: 2:0x50c4 FUN_1008_50c4, FAR CDECL (); far address of the first. */
DECOMP(2, 0x50c4, starbase_templates, FAR_CDECL)
uint32_t starbase_templates(void)
{
  return MK_FP(SEG_SEL(2), STARBASE_TEMPLATES_AT);
}

/* planetary_part_by_number: the record of something that is built on the ground: scanners, defenses and the Genesis Device.
 * Tag: 2:0x50ca FUN_1008_50ca, FAR CDECL (number); far address. */
DECOMP(2, 0x50ca, planetary_part_by_number, FAR_CDECL)
uint32_t planetary_part_by_number(int16_t index)
{
  return table_record(PLANETARY_AT, PART_SIZE, (uint16_t)index);
}

/* ---- who may build what ---------------------------------------------------------------------------------------------------------------- */
enum { TRAIT_ADVANCED_MINING = 2, TRAIT_IMPROVED_STARBASES = 3, TRAIT_NO_RAM_SCOOPS = 7, TRAIT_BASIC_MINING_ONLY = 9 };
/* The items that only some races get, by category. */
enum { SETTLERS_DELIGHT = 0, FUEL_MIZER = 2, INTERSPACE_10 = 7, RAM_SCOOP_FIRST = 10, GALAXY_SCOOP = 15 };
enum { PICK_POCKET = 5, CHAMELEON = 6, FERRET = 7, DOLPHIN = 8, ELEPHANT = 12, ROBBER_BARON = 14 };
enum { CROBY_SHARMOR = 3, SHADOW_SHIELD = 4, FIELDED_KELARIUM = 6, DEPLETED_NEUTRONIUM = 7 };
enum { MINI_GUN = 2, GATLING_NEUTRINO_CANNON = 14, BLUNDERBUSS = 16, RETRO_BOMB = 9, SMART_BOMB = 10 };
enum { ROBO_MIDGET_MINER = 0, ROBO_MINI_MINER = 1, ROBO_ULTRA_MINER = 5, ALIEN_MINER = 6, ORBITAL_ADJUSTER = 7 };
enum { MINE_DISPENSER_50 = 1, SPEED_TRAP_20 = 7 };
enum { STARGATE_ANY_300 = 1, STARGATE_100_ANY = 4, STARGATE_LAST = 6, MASS_DRIVER_7 = 9, ULTRA_DRIVER_10 = 12 };
enum { SPACE_DOCK = 1, ULTRA_STATION = 3, DEATH_STAR = 4 };
enum {
  TRANSPORT_CLOAKING = 0, ULTRA_STEALTH_CLOAK = 3, JAMMER_10 = 8, JAMMER_50 = 11, FLUX_CAPACITOR = 13, ENERGY_DAMPENER = 14, TACHYON_DETECTOR = 15,
  ANTIMATTER_GENERATOR = 16
};
enum { COLONIZATION_MODULE = 0, ORBITAL_CONSTRUCTION_MODULE = 1, TOTAL_TERRAFORM_LAST = 7 };
enum {
  SUPER_FREIGHTER = 3, BATTLE_CRUISER = 8, DREADNOUGHT = 10, ROGUE = 12, MINI_COLONY_SHIP = 14, STEALTH_BOMBER = 18, MIDGET_MINER = 20, MINER = 22,
  MAXI_MINER = 23, ULTRA_MINER = 24, FUEL_TRANSPORT = 25, MINI_MINE_LAYER = 27, SUPER_MINE_LAYER = 28, META_MORPH = 31
};
enum { PLANET_SCANNER_LAST = 8, LASER_BATTERY = 11, NEUTRON_SHIELD = 13, PENETRATING_RANGE_AT = 52 /* negative: an advanced scanner */ };

static uint16_t current_race(void) { return (uint16_t)(DS_PLAYERS + (uint16_t)(g_current_player * sizeof(struct Player))); }
static bool has_trait(uint16_t trait) { return CALL16(race_has_trait, current_race(), trait) != 0; }

/* Whether the primary trait and the other traits of the race let it use a part. */
static bool fits_race(const struct PartQuery *query, uint16_t race)
{
  const bool hyper_expansion = race == PRIMARY_TRAIT_HYPER_EXPANSION, super_stealth = race == PRIMARY_TRAIT_SUPER_STEALTH;
  const bool war_monger = race == PRIMARY_TRAIT_WAR_MONGER, claim_adjuster = race == PRIMARY_TRAIT_CLAIM_ADJUSTER;
  const bool inner_strength = race == PRIMARY_TRAIT_INNER_STRENGTH, space_demolition = race == PRIMARY_TRAIT_SPACE_DEMOLITION;
  const bool interstellar_traveler = race == PRIMARY_TRAIT_INTERSTELLAR_TRAVELER, alternate_reality = race == PRIMARY_TRAIT_ALTERNATE_REALITY;
  const uint8_t item = query->part.item;
  switch (query->part.category) {
  case PART_ENGINE:
    if (item == SETTLERS_DELIGHT) return hyper_expansion;
    if (item == INTERSPACE_10) return has_trait(TRAIT_NO_RAM_SCOOPS);
    if (item >= RAM_SCOOP_FIRST && has_trait(TRAIT_NO_RAM_SCOOPS)) return false;
    return (item != GALAXY_SCOOP && item != FUEL_MIZER) || has_trait(RACE_TRAIT_FUEL_EFFICIENCY);
  case PART_SCANNER:
    if (item == FERRET || item == DOLPHIN || item == ELEPHANT) return !has_trait(RACE_TRAIT_NO_ADVANCED_SCANNERS);
    return (item != PICK_POCKET && item != CHAMELEON && item != ROBBER_BARON) || super_stealth;
  case PART_SHIELD: return item == SHADOW_SHIELD ? super_stealth : item != CROBY_SHARMOR || inner_strength;
  case PART_ARMOR: return item == DEPLETED_NEUTRONIUM ? super_stealth : item != FIELDED_KELARIUM || inner_strength;
  case PART_BEAM:
    if (item == MINI_GUN) return inner_strength;
    return (item != BLUNDERBUSS && item != GATLING_NEUTRINO_CANNON) || war_monger;
  case PART_BOMB:
    if (item == RETRO_BOMB) return claim_adjuster;
    return item < SMART_BOMB || !inner_strength;
  case PART_MINING_ROBOT:
    if (item == ORBITAL_ADJUSTER) return claim_adjuster;
    if (item == ROBO_MINI_MINER || item == ALIEN_MINER) return true;
    if (has_trait(TRAIT_BASIC_MINING_ONLY)) return false;
    return (item != ROBO_MIDGET_MINER && item != ROBO_ULTRA_MINER) || has_trait(TRAIT_ADVANCED_MINING);
  case PART_MINE_LAYER:
    if (item == MINE_DISPENSER_50) return !war_monger;
    return space_demolition || (item == SPEED_TRAP_20 && inner_strength);
  case PART_ORBITAL:
    if (item > STARGATE_LAST) return item == MASS_DRIVER_7 || item == ULTRA_DRIVER_10 || race == PRIMARY_TRAIT_PACKET_PHYSICS;
    if (item == STARGATE_ANY_300 || item >= STARGATE_100_ANY) return interstellar_traveler;
    return !hyper_expansion;
  case PART_STARBASE_HULL:
    if (item == SPACE_DOCK || item == ULTRA_STATION) return has_trait(TRAIT_IMPROVED_STARBASES);
    return item != DEATH_STAR || alternate_reality;
  case PART_ELECTRICAL:
    switch (item) {
    case TRANSPORT_CLOAKING: case ULTRA_STEALTH_CLOAK: return super_stealth;
    case JAMMER_10: case JAMMER_50: case TACHYON_DETECTOR: return inner_strength;
    case FLUX_CAPACITOR: return hyper_expansion;
    case ENERGY_DAMPENER: return space_demolition;
    case ANTIMATTER_GENERATOR: return interstellar_traveler;
    default: return true;
    }
  case PART_MECHANICAL: return item == COLONIZATION_MODULE ? !alternate_reality : item != ORBITAL_CONSTRUCTION_MODULE || alternate_reality;
  case PART_TERRAFORMING: return item > TOTAL_TERRAFORM_LAST || has_trait(RACE_TRAIT_TOTAL_TERRAFORMING);
  case PART_SHIP_HULL:
    switch (item) {
    case MINI_COLONY_SHIP: case META_MORPH: return hyper_expansion;
    case FUEL_TRANSPORT: case SUPER_FREIGHTER: return inner_strength;
    case MAXI_MINER: return !has_trait(TRAIT_BASIC_MINING_ONLY);
    case MIDGET_MINER: case MINER: case ULTRA_MINER: return !has_trait(TRAIT_BASIC_MINING_ONLY) && has_trait(TRAIT_ADVANCED_MINING);
    case DREADNOUGHT: case BATTLE_CRUISER: return war_monger;
    case ROGUE: case STEALTH_BOMBER: return super_stealth;
    case MINI_MINE_LAYER: case SUPER_MINE_LAYER: return space_demolition;
    default: return true;
    }
  case PART_PLANETARY:
    if (item <= PLANET_SCANNER_LAST && *FAR_AT(int16_ua, query->record + PENETRATING_RANGE_AT) < 0 && has_trait(RACE_TRAIT_NO_ADVANCED_SCANNERS)) return false;
    if (item <= NEUTRON_SHIELD && alternate_reality) return false;
    return item < LASER_BATTERY || item > NEUTRON_SHIELD || !war_monger;
  default: return true;
  }
}

/* check_item_usable: whether the current player can build a part, and where its record is.
 * Tag: 2:0x50f8 FUN_1008_50f8, FAR CDECL (PartQuery: near pointer); 0 = no such part, 0xffff = not for this race, otherwise the answer of
 * check_tech_requirements.
 * Shields, armor and beam weapons are checked against the race even without a current player. */
DECOMP(2, 0x50f8, check_item_usable, FAR_CDECL)
uint16_t check_item_usable(uint16_t p)
{
  enum { NO_SUCH_PART = 0, NOT_FOR_THIS_RACE = 0xffff, TECH_AT = 2 };
  FRAME_ENTER_REGS(6, 2);
  uint16_t result = NO_SUCH_PART;
  struct PartQuery *query = &NEAR_AT(struct PartQuery, p);
  const uint16_t race = CALL16(race_attribute, current_race(), RACE_ATTR_PRIMARY_TRAIT);
  for (uint16_t n = 0; n < sizeof part_tables / sizeof *part_tables; n++) {
    const struct PartTable *table = &part_tables[n];
    if (table->category != query->part.category || query->part.item >= table->count) continue;
    query->record = table_record(table->first, table->record_size, query->part.item);
    const bool ask_race = g_current_player != NO_PLAYER || (table->category & (PART_SHIELD | PART_ARMOR | PART_BEAM)) != 0;
    if (ask_race && (!fits_race(query, race) || CALL16(special_item_missing_maybe, p) != 0)) result = NOT_FOR_THIS_RACE;
    else result = CALL16(check_tech_requirements, (uint16_t)(FP_OFF(query->record) + TECH_AT), FP_SEG(query->record));
  }
  FRAME_LEAVE();
  return result;
}

/* query_part: fill in a query and check it.
 * Tag: 2:0x50d8 FUN_1008_50d8, FAR CDECL (PartQuery: near pointer, category, item); the answer of check_item_usable. */
DECOMP(2, 0x50d8, query_part, FAR_CDECL)
uint16_t query_part(uint16_t p, uint16_t kind, uint8_t index)
{
  FRAME_ENTER(0);
  NEAR_AT(struct PartQuery, p).part = (struct DesignSlot){.category = kind, .item = index, .count = 0};
  const uint16_t result = CALL16(check_item_usable, p);
  FRAME_LEAVE();
  return result;
}

/* best_planet_scanner: find the best planetary scanner that the current player can build now.
 * Tag: 2:0x5842 FUN_1008_5842, FAR CDECL (PartQuery: near pointer, gets the scanner); 0 = found, otherwise the answer for the simplest
 * scanner, less 1. */
DECOMP(2, 0x5842, best_planet_scanner, FAR_CDECL)
uint16_t best_planet_scanner(uint16_t p)
{
  FRAME_ENTER_REGS(0, 1);
  struct DesignSlot *part = &NEAR_AT(struct PartQuery, p).part;
  part->item = PLANET_SCANNER_LAST;
  part->category = PART_PLANETARY;
  uint16_t result;
  while ((result = (uint16_t)(CALL16(check_item_usable, p) - 1)) != 0 && part->item != 0) part->item--;
  FRAME_LEAVE();
  return result;
}

/* check_tech_requirements: compare the technology of the current player with what a part needs.
 * Tag: 2:0x587a FUN_1008_587a, FAR CDECL (six levels: far pointer); 1 = can be built, the missing levels + 1 when only the field that is
 * researched now is short, otherwise 99. */
DECOMP(2, 0x587a, check_tech_requirements, FAR_CDECL)
uint16_t check_tech_requirements(uint32_t item)
{
  enum { FIELDS = 6, CAN_BUILD = 1, FAR_AWAY = 99 };
  const struct Player *player = player_row(g_current_player);
  const int8_t *needed = FAR_AT(int8_t, item);
  uint16_t fields_short = 0;
  uint16_t result = FAR_AWAY;
  for (uint16_t field = 0; field < FIELDS; field++) {
    const int16_t missing = (int16_t)(needed[field] - player->tech_levels[field]);
    if (missing <= 0) continue;
    fields_short++;
    if ((player->research_fields & RESEARCH_NOW_MASK) == field) result = (uint16_t)(missing + 1);
  }
  return fields_short == 0 ? CAN_BUILD : fields_short == 1 ? result : FAR_AWAY;
}
