/* Decompiled code segment 33 (NE segment 33, selector 0x0108): the things in space that are neither planets nor fleets: their table, where a wormhole may
 * be, the gauge of a mineral packet, and the trade with the mystery trader.
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg33.c. */
#include <string.h>

#include "runtime/fp80.h"
#include "src/crt34.h"
#include "src/pane.h"

static uint16_t player_bit(uint16_t player) { return (uint16_t)(1u << player % 32); }
static int16_t minus16(int16_t a, int16_t b) { return (int16_t)((uint16_t)a - (uint16_t)b); }
static int32_t squared_distance(int16_t dx, int16_t dy) { return add32(mul32(dx, dx), mul32(dy, dy)); }

/* ---- The table of the map objects ---- */

/* MapObject.id_kind: the kind, the owner and a serial number. The table is sorted by it. */
enum { OBJECT_KIND_SHIFT = 13, OBJECT_OWNER_SHIFT = 9, OBJECT_OWNER_MASK = 15, OBJECT_SERIAL_MASK = 511 };

static uint32_t map_object_at(uint16_t n) { return MK_FP(g_map_objects_segment_maybe, (uint16_t)(g_map_objects + n * sizeof(struct MapObject))); }
static struct MapObject *map_object(uint16_t n) { return FAR_AT(struct MapObject, map_object_at(n)); }

/* wormhole_instability: how unstable a wormhole is. It gets worse by one every five years, until the wormhole moves.
 * Tag: 33:0x0742 FUN_1100_0742, FAR CDECL (wormhole: far pointer); AX = 0 (rock solid) to 6. */
DECOMP(33, 0x0742, wormhole_instability, FAR_CDECL)
int16_t wormhole_instability(uint32_t wormhole)
{
  enum { START_MASK = 3, YEARS_SHIFT = 2, YEARS_MASK = 1023, YEARS_PER_STEP = 5, BEST_START = 2, WORST = 6 };
  uint16_t state = FAR_AT(struct MapObject, wormhole)->wormhole_state;
  int16_t instability = (int16_t)((state >> YEARS_SHIFT & YEARS_MASK) / YEARS_PER_STEP + (state & START_MASK) - BEST_START);
  return instability < 0 ? 0 : instability > WORST ? WORST : instability;
}

/* remove_map_object: take an object out of the table; those behind it move up.
 * Tag: 33:0x015a FUN_1100_015a, FAR CDECL (object: far pointer); no result. */
DECOMP(33, 0x015a, remove_map_object, FAR_CDECL)
void remove_map_object(uint16_t offset, uint16_t segment)
{
  enum { SIZE = sizeof(struct MapObject) };
  FRAME_ENTER_REGS(0, 1);
  if (FP_OFF(map_object_at((uint16_t)(g_map_object_count - 1))) > offset) {
    int16_t before = (int16_t)(minus16((int16_t)g_map_objects, (int16_t)offset) / SIZE); /* minus the number of objects before it */
    uint16_t behind = (uint16_t)(before + g_map_object_count - 1);
    CALL(crt_far_memmove, offset, segment, (uint16_t)(offset + SIZE), segment, (uint16_t)(behind * SIZE));
  }
  g_map_object_count--;
  FRAME_LEAVE();
}

/* create_map_object: add an empty object to the table with the next free number for its owner and kind.
 * Tag: 33:0x0000 FUN_1100_0000, FAR CDECL (player, kind: 0 minefield, 1 packet, 2 wormhole, 3 trader); DX:AX = far pointer to it, 0 when there are
 * 4050 objects, or 511 of this kind. */
DECOMP(33, 0x0000, create_map_object, FAR_CDECL)
uint32_t create_map_object(int16_t player, int16_t kind)
{
  enum { FRAME = 24, MOST_OBJECTS = 4050, GROWTH = 10, HEAP = 10, SIZE = sizeof(struct MapObject) };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t count = g_map_object_count, n = 0;
  uint16_t id = (uint16_t)((uint16_t)kind << OBJECT_KIND_SHIFT | ((uint16_t)player & OBJECT_OWNER_MASK) << OBJECT_OWNER_SHIFT);
  bool full = (int16_t)count >= MOST_OBJECTS;
  while (!full && (int16_t)n < (int16_t)count && map_object(n)->id_kind < id) n++;
  while (!full && (int16_t)n < (int16_t)count) {
    full = (id & OBJECT_SERIAL_MASK) == OBJECT_SERIAL_MASK;
    if (full || map_object(n)->id_kind != id) break;
    id++;
    n++;
  }
  if (full) {
    FRAME_LEAVE();
    return 0;
  }
  if ((int16_t)g_map_object_capacity <= (int16_t)count) {
    g_map_object_capacity = (uint16_t)(g_map_object_capacity + GROWTH);
    uint16_t size = (uint16_t)(g_map_object_capacity * SIZE);
    uint32_t table = MK_FP(g_map_objects_segment_maybe, g_map_objects);
    table = table == 0 ? CALL(heap_alloc, size, HEAP) : CALL(heap_realloc, ARG32(table), size, HEAP);
    g_map_objects = FP_OFF(table);
    g_map_objects_segment_maybe = FP_SEG(table);
  }
  const uint32_t at = map_object_at(n);
  if ((int16_t)count > (int16_t)n) CALL(crt_far_memmove, ARG32(map_object_at((uint16_t)(n + 1))), ARG32(at), (uint16_t)((count - n) * SIZE));
  g_map_object_count++;
  *FAR_AT(struct MapObject, at) = (struct MapObject){.id_kind = id};
  FRAME_LEAVE();
  return at;
}

/* ---- Places ---- */

/* How close two places are: 8 = closer than the first limit, then 4, 2, 1, and 0 beyond the last one. The limits are squared distances. */
static uint16_t closeness(int32_t distance, const int32_t limits[4])
{
  for (uint16_t i = 0; i < 4; i++) {
    if (distance < limits[i]) return (uint16_t)(8 >> i);
  }
  return 0;
}

/* Is there something at the place already? */
static bool place_is_taken(uint32_t object_at, uint32_t place)
{
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    if (map_object(n)->xy == place && map_object_at(n) != object_at) return true;
  }
  for (uint16_t planet = 0; (int16_t)planet < (int16_t)g_planet_count_in_game; planet++) {
    if (planet_position(planet) == place) return true;
  }
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++) {
    if (FAR_AT(struct Fleet, fleet_table_entry(n))->xy == place) return true;
  }
  return false;
}

/* map_place_crowding: how bad the place of a wormhole is: off the map or on top of something, or too close to the border, to its other end, to another
 * wormhole or to a planet.
 * Tag: 33:0x0456 FUN_1100_0456, FAR CDECL (wormhole: far pointer); AX = 15 for a place that is not possible, else a bit for each closeness found, 8 =
 * very close to 1 = rather close. */
DECOMP(33, 0x0456, map_place_crowding, FAR_CDECL)
uint16_t map_place_crowding(uint32_t wormhole_at)
{
  enum { FRAME = 32, IMPOSSIBLE = 15, MAP_START = 1000, NEAR_BORDER = 10, BORDER_CROWDING = 4 };
  static const int32_t other_end[] = {5 * 5, 10 * 10, 30 * 30, 70 * 70}, other_wormhole[] = {4 * 4, 8 * 8, 15 * 15, 30 * 30},
                       planet[] = {5 * 5, 10 * 10, 20 * 20, 28 * 28};
  FRAME_ENTER_REGS(FRAME, 2);
  const struct MapObject *wormhole = FAR_AT(struct MapObject, wormhole_at);
  const int16_t x = (int16_t)wormhole->x, y = (int16_t)wormhole->y;
  const int16_t map_end = (int16_t)(MAP_START + UNIVERSE_SIZE_UNIT + g_universe_size_index * UNIVERSE_SIZE_UNIT), inner_end = (int16_t)(map_end - NEAR_BORDER);
  if (x < MAP_START || y < MAP_START || x > map_end || y > map_end || place_is_taken(wormhole_at, wormhole->xy)) {
    FRAME_LEAVE();
    return IMPOSSIBLE;
  }
  uint16_t crowding = x < MAP_START + NEAR_BORDER || y < MAP_START + NEAR_BORDER || x > inner_end || y > inner_end ? BORDER_CROWDING : 0;
  for (uint16_t n = 0; n < g_map_object_count; n++) {
    const struct MapObject *other = map_object(n);
    if (map_object_kind(other->owner_kind_bits) != MAPOBJ_KIND_WORMHOLE || map_object_at(n) == wormhole_at) continue;
    int32_t distance = squared_distance(minus16(x, (int16_t)other->x), minus16(y, (int16_t)other->y));
    crowding |= closeness(distance, other->id_kind == wormhole->wormhole_partner ? other_end : other_wormhole);
  }
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_planet_count_in_game; n++) {
    uint32_t position = planet_position(n);
    crowding |= closeness(squared_distance(minus16(x, (int16_t)FP_OFF(position)), minus16(y, (int16_t)FP_SEG(position))), planet);
  }
  FRAME_LEAVE();
  return crowding;
}

static int16_t planet_x(uint16_t planet) { return (int16_t)planet_position(planet); }
static int16_t planet_y(uint16_t planet) { return (int16_t)(planet_position(planet) >> 16); }

/* count_planets_within: the number of planets in a circle. The planets are sorted by x, so the search starts where the first one should be if they were
 * spread evenly.
 * Tag: 33:0x01a0 FUN_1100_01a0, FAR CDECL (x, y, square of the radius: 32 bits); AX = the number. */
DECOMP(33, 0x01a0, count_planets_within, FAR_CDECL)
int16_t count_planets_within(int16_t x, int16_t y, int32_t squared_radius)
{
  enum { FRAME = 18 };
  FRAME_ENTER_REGS(FRAME, 2);
  double nearly_one;
  memcpy(&nearly_one, g_double_just_below_one, sizeof nearly_one);
  uint16_t radius = (uint16_t)fp80_to_i32_ftol(fp80_add(crt_sqrt_34_0d68(fp80_from_i32(squared_radius)), fp80_from_f64(nearly_one)));
  int16_t west = (int16_t)(x - radius), east = (int16_t)(x + radius), north = (int16_t)(y - radius), south = (int16_t)(y + radius);
  const int16_t planets = (int16_t)g_planet_count_in_game;
  int16_t first_x = planet_x(0), width = minus16(planet_x((uint16_t)(planets - 1)), first_x);
  int16_t n = (int16_t)idiv32(mul32(minus16(x, first_x), planets), width);
  if (n >= planets) n = (int16_t)(planets - 1);
  if (n < 0) n = 0;
  while (n > 0 && planet_x((uint16_t)n) >= west) n--;
  int16_t count = 0;
  for (; n < planets && planet_x((uint16_t)n) <= east; n++) {
    int16_t at_x = planet_x((uint16_t)n), at_y = planet_y((uint16_t)n);
    if (at_x < west || at_y < north || at_y > south) continue;
    if (squared_distance(minus16(at_x, x), minus16(at_y, y)) <= squared_radius) count++;
  }
  FRAME_LEAVE();
  return count;
}

/* draw_packet_gauge: the gauge of a mineral packet: one mineral, or all three in their colours, as a part of the most it holds, with the number of kT.
 * Tag: 33:0x02d6 FUN_1100_02d6, FAR CDECL (dc, rectangle: near pointer, packet: far pointer, what: a mineral, 3 or 4 = an empty gauge, 5 = all); no
 * result. For another `what` the original draws what its stack held. */
DECOMP(33, 0x02d6, draw_packet_gauge, FAR_CDECL)
void draw_packet_gauge(uint16_t dc, uint16_t rect, uint32_t packet_at, int16_t what)
{
  enum { FRAME = 44, AMOUNTS_AT = -44, BRUSHES_AT = -24, ALL = 5, SIZE_MASK = 16383, SIZE_UNIT = 10, DS_NUMBER_FORMAT = 6294, DS_PART_FORMAT = 6300, MARGIN = 3 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct MapObject *packet = FAR_AT(struct MapObject, packet_at);
  uint32_t size = (uint32_t)(packet->packet_size & SIZE_MASK) * SIZE_UNIT;
  bool empty = what >= MINERAL_COUNT && what < ALL;
  uint16_t parts = what == ALL ? MINERAL_COUNT : 1;
  use_bold(dc);
  if (empty) {
    BP_LOCAL(uint16_ua, BRUSHES_AT) = g_brush_btnshadow;
    BP_LOCAL(uint32_ua, AMOUNTS_AT) = size;
  } else if (what >= 0 && what <= ALL) {
    for (uint16_t i = 0; i < parts; i++) {
      uint16_t mineral = what == ALL ? i : (uint16_t)what;
      BP_LOCAL(uint16_ua, BRUSHES_AT + 2 * i) = g_mineral_brushes[mineral];
      BP_LOCAL(int32_ua, AMOUNTS_AT + 4 * i) = packet->minerals[mineral];
    }
  }
  uint32_t amount = CALL(draw_stacked_bar, dc, rect, parts, bp_near(AMOUNTS_AT), bp_near(BRUSHES_AT), ARG32(size));
  int16_t old_mode = SetBkMode(dc, TRANSPARENT);
  if (empty) amount = 0;
  if (parts > 1) push32(size);
  int16_t length = print_long(ds_far(DS_TEXT_BUFFER), parts > 1 ? DS_PART_FORMAT : DS_NUMBER_FORMAT, amount);
  if (parts > 1) drop_words(2);
  int16_t width = text_width(dc, DS_TEXT_BUFFER, (uint16_t)length);
  if ((int16_t)(NEAR_AT(RectUA, rect).right - NEAR_AT(RectUA, rect).left - MARGIN) > width) CALL(draw_text_in_rect, dc, rect, DS_TEXT_BUFFER, (uint16_t)length);
  SetBkMode(dc, old_mode);
  FRAME_LEAVE();
}

/* ---- The mystery trader ---- */

/* learn_special_part: a player gets the plans of a part that cannot be researched.
 * Tag: 33:0x1194 FUN_1100_1194, FAR CDECL (part: 1 << LOOT_*, player, name: near pointer to a word); AX = the message of the trader about it, *name = the part
 * as a value for a message. */
DECOMP(33, 0x1194, learn_special_part, FAR_CDECL)
uint16_t learn_special_part(uint16_t part, int16_t player, uint16_t name)
{
  enum { GOT_PART = 267, GOT_HULL = 268, GOT_PLANETARY_PART = 271, CATEGORY_SHIFT = 8, IS_PART = 49152 };
  static const struct { uint8_t category_bit /* of DesignSlot.category */, item; } parts[] = {
    [LOOT_MULTI_CARGO_POD] = {12, ITEM_MULTI_CARGO_POD}, [LOOT_MULTI_FUNCTION_POD] = {11, ITEM_MULTI_FUNCTION_POD},
    [LOOT_LANGSTON_SHELL] = {2, ITEM_LANGSTON_SHELL}, [LOOT_MEGA_POLY_SHELL] = {3, ITEM_MEGA_POLY_SHELL}, [LOOT_ALIEN_MINER] = {7, ITEM_ALIEN_MINER},
    [LOOT_HUSH_A_BOOM] = {6, ITEM_HUSH_A_BOOM}, [LOOT_ANTI_MATTER_TORPEDO] = {5, ITEM_ANTI_MATTER_TORPEDO},
    [LOOT_MULTI_CONTAINED_MUNITION] = {4, ITEM_MULTI_CONTAINED_MUNITION}, [LOOT_MINI_MORPH] = {14, ITEM_MINI_MORPH},
    [LOOT_ENIGMA_PULSAR] = {0, ITEM_ENIGMA_PULSAR}, [LOOT_GENESIS_DEVICE] = {15, ITEM_GENESIS_DEVICE}, [LOOT_JUMP_GATE] = {12, ITEM_JUMP_GATE}
  };
  player_row((uint16_t)player)->special_parts |= part;
  uint16_t loot = LOOT_JUMP_GATE;
  while (loot > 0 && part != 1 << loot) loot--;
  NEAR_AT(uint16_ua, name) = (uint16_t)(IS_PART | parts[loot].category_bit << CATEGORY_SHIFT | parts[loot].item);
  return loot == LOOT_MINI_MORPH ? GOT_HULL : loot == LOOT_GENESIS_DEVICE ? GOT_PLANETARY_PART : GOT_PART;
}

/* What the trader has to give: a part for each bit of trader_offer, as in Player.special_parts, and behind them a gift of ships. */
enum { TRADER_PARTS = 13, GIFT_OF_SHIPS = 1 << 12, ALL_PARTS = 8191, PRICE = 5000 /* kT of minerals */ };
enum { IS_FLEET = 32768 /* in the subject of a message */, NO_SUBJECT = 0xffff };
enum { NO_ORDERS = 2 /* Player.turn_flags */ };
/* In the frame of meet_mystery_traders. */
enum { GIFT_DESIGN_AT = -194, WANTED_LEVELS_AT = -44, FLEET_AT = -28 /* far pointer to the fleet the trader looked at last */, PART_NAME_AT = -14 };

static uint16_t roll(uint16_t sides) { return CALL16(random_below, sides); }
static uint16_t random_part(void) { return player_bit(roll(TRADER_PARTS)); }
static struct Fleet *met_fleet(void) { return FAR_AT(struct Fleet, BP_LOCAL(uint32_ua, FLEET_AT)); }
static uint16_t met_owner(void) { return met_fleet()->id >> OBJECT_OWNER_SHIFT & OBJECT_OWNER_MASK; }
static uint16_t absorbed_fleet(void) { return CALL16(fleet_name_code, ARG32(BP_LOCAL(uint32_ua, FLEET_AT))); } /* as a value for a message */

/* The technology level where a player can learn no more: 26, or 10 for one without orders. */
static int16_t highest_level(uint16_t player)
{
  enum { WITHOUT_ORDERS = 10 };
  return (player_row(player)->turn_flags & NO_ORDERS) != 0 ? WITHOUT_ORDERS : TECH_LEVEL_MAX;
}
static int16_t sum_of_levels(uint16_t player)
{
  int16_t sum = 0;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) sum = (int16_t)(sum + player_row(player)->tech_levels[field]);
  return sum;
}
static uint16_t lowest_field(uint16_t player)
{
  uint16_t lowest = 0;
  for (uint16_t field = 1; field < TECH_FIELD_COUNT; field++) {
    if (player_row(player)->tech_levels[field] < player_row(player)->tech_levels[lowest]) lowest = field;
  }
  return lowest;
}

/* The trader pays with technology: six advances and one more for each 1200 kT above the price, but fewer for a player who knows much. An advance is
 * the resources that the next level costs, on top of twice what was spent on it before. */
static void teach_technology(uint16_t player, int32_t minerals)
{
  enum { ADVANCES = 6, KT_PER_ADVANCE = 1200, MOST_ADVANCES = 10, TAUGHT_AND_MORE_TO_GET = 265, TAUGHT = 266 };
  int32_t advances = (minerals - PRICE) / KT_PER_ADVANCE + ADVANCES;
  const int16_t known = sum_of_levels(player);
  if (advances > MOST_ADVANCES) advances = MOST_ADVANCES;
  if (known >= 18 * TECH_FIELD_COUNT) advances = 1;
  else if (known >= 16 * TECH_FIELD_COUNT) advances = 2;
  else if (known >= 14 * TECH_FIELD_COUNT) advances -= 3;
  else if (known >= 12 * TECH_FIELD_COUNT) advances -= 2;
  else if (known >= 10 * TECH_FIELD_COUNT) advances -= 1;
  uint16_t fleet = absorbed_fleet();
  bool has_all_parts = (player_row(player)->special_parts & ALL_PARTS) == ALL_PARTS;
  CALL(add_message, met_owner(), has_all_parts ? TAUGHT : TAUGHT_AND_MORE_TO_GET, NO_SUBJECT, fleet, (uint16_t)advances, 0, 0, 0, 0, 0);
  for (; advances != 0; advances--) {
    struct Player *row = player_row(player);
    uint16_t field = roll(4) < 3 ? roll(TECH_FIELD_COUNT) : lowest_field(player);
    if (row->tech_levels[field] >= highest_level(player)) field = lowest_field(player);
    if (row->tech_levels[field] >= highest_level(player)) return;
    memcpy(LIN(bp_far(WANTED_LEVELS_AT)), row->tech_levels, TECH_FIELD_COUNT);
    BP_LOCAL(uint8_t, WANTED_LEVELS_AT + field)++;
    uint16_t saved_player = g_current_player;
    g_current_player = player;
    int32_t cost = (int32_t)CALL(research_cost_to_reach, ARG32(bp_far(WANTED_LEVELS_AT)));
    g_current_player = saved_player;
    row->tech_progress[field] = row->tech_progress[field] * 2 + (uint32_t)(cost > 0 ? cost : 0);
    CALL(do_research, 0);
  }
}

/* The slot for the design of a gift: one that has it already, or a free one; 16 when there is none. */
static uint16_t slot_for_gift(uint16_t player)
{
  int16_t same = CALLS(find_equal_design, ARG32(bp_far(GIFT_DESIGN_AT)), player);
  if (same >= 0) return (uint16_t)same;
  uint16_t slot = 0;
  while (slot < SHIP_DESIGNS_PER_PLAYER && (FAR_AT(struct ShipDesign, player_ship_design(player, slot))->flags & DESIGN_FLAG_FREE) == 0) slot++;
  return slot;
}

static void store_gift_design(uint16_t player, uint16_t slot)
{
  enum { NUMBER_MASK = 124, NUMBER_SHIFT = 2, FROM_ELSEWHERE = 128 };
  uint32_t design_at = player_ship_design(player, slot);
  struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  *design = BP_LOCAL(struct ShipDesign, GIFT_DESIGN_AT);
  design->flags = (uint8_t)((design->flags & ~NUMBER_MASK) | (slot << NUMBER_SHIFT & NUMBER_MASK) | FROM_ELSEWHERE);
  design->total_built = 0;
  design->total_remaining = 0;
  player_row(player)->design_count++;
  g_current_player = met_owner();
  CALL(recompute_design_stats, ARG32(design_at));
  g_current_player = NO_PLAYER;
}

/* How many ships the trader gives: more in later years, and more of the small ones (kind above 0). */
static int16_t size_of_gift(uint16_t kind, bool late)
{
  enum { MOST = 5, YEARS_PER_SHIP = 100, NO_LATE_GIFTS = 4 /* of g_game_flags */ };
  int16_t ships = roll(3) == 0 ? 2 : 1;
  if (late && (g_game_flags & NO_LATE_GIFTS) == 0) ships = (int16_t)(ships + roll((uint16_t)(g_current_turn / YEARS_PER_SHIP + 1)));
  if (ships > MOST) ships = MOST;
  if (kind > 0) ships = (int16_t)(ships + roll((uint16_t)(ships + 1)));
  return ships;
}

/* The trader gives some of its own ships: lifeboats, scouts or probes. The result is true when the new fleet comes before the other one in the table. */
static bool give_ships(uint16_t player)
{
  enum { LATE_TURN = 100, FIRST_GIFT_DESIGN = 2679 /* behind the start of the ready-made designs */, MOST_FLEETS = 512, GOT_SHIPS = 335, NO_ROOM = 336, FUEL = 1 };
  if ((player_row(player)->status_flags & PLAYER_STATUS_COMPUTER) != 0) return false;
  const bool late = g_current_turn > LATE_TURN;
  uint16_t kind = roll(late ? 3 : 4); /* 0 = a lifeboat */
  if (kind > 0) kind = (uint16_t)(roll(2) + 1);
  uint32_t gift_at = CALL(ship_templates) + FIRST_GIFT_DESIGN + kind * sizeof(struct ShipDesign);
  BP_LOCAL(struct ShipDesign, GIFT_DESIGN_AT) = *FAR_AT(struct ShipDesign, gift_at);
  const uint16_t slot = slot_for_gift(player);
  if (slot < SHIP_DESIGNS_PER_PLAYER && (player_row(met_owner())->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK) < MOST_FLEETS) {
    const uint16_t ships = (uint16_t)size_of_gift(kind, late);
    const uint32_t gift_fleet = CALL(create_fleet, player, met_fleet()->planet_id);
    if (gift_fleet != 0) {
      struct Fleet *fleet = FAR_AT(struct Fleet, gift_fleet);
      uint16_t absorbed = absorbed_fleet();
      CALL(add_message_two_values, met_owner(), GOT_SHIPS, (uint16_t)(fleet->id | IS_FLEET), absorbed, ships);
      fleet->xy = met_fleet()->xy;
      *(uint32_ua *)&FLEET_WAYPOINT(fleet->waypoints, 0)->x = fleet->xy;
      fleet->flags |= FLEET_FLAG_STAYED;
      struct ShipDesign *design = FAR_AT(struct ShipDesign, player_ship_design(player, slot));
      if ((design->flags & DESIGN_FLAG_FREE) != 0) store_gift_design(player, slot);
      design->total_built += ships;
      design->total_remaining += ships;
      fleet->ship_count[slot] = ships;
      fleet->fuel = CALL(fleet_capacity, ARG32(gift_fleet), FUEL);
      return (int16_t)fleet->id < (int16_t)met_fleet()->id;
    }
  }
  uint16_t absorbed = absorbed_fleet();
  CALL(add_message_two_values, met_owner(), NO_ROOM, NO_SUBJECT, absorbed, 0);
  return false;
}

/* The trader takes a fleet with enough minerals and gives something for it: what it offers if the player has not got that, else another part, or ships;
 * technology when it offers nothing. The result is that of give_ships. */
static bool trade(struct MapObject *trader, int32_t minerals)
{
  enum { MET_BEFORE = 280, NOTHING_NEW = 270, ORDERS_DONE = 78, TRIES = 25 };
  struct Fleet *fleet = met_fleet();
  const uint16_t player = fleet->owner, subject = (uint16_t)(fleet->id | IS_FLEET), known_parts = player_row(player)->special_parts;
  if ((trader->trader_met_mask & player_bit(player)) != 0) {
    CALL(add_message_two_values, met_owner(), MET_BEFORE, subject, fleet->id, 0);
    return false;
  }
  trader->trader_met_mask |= player_bit(player);
  CALL(delete_messages, player, ORDERS_DONE, subject);
  fleet->flags |= FLEET_FLAG_EMPTY;
  if (trader->trader_offer == 0 || (trader->trader_offer & known_parts) != 0) {
    if (player_row(player)->tech_levels[lowest_field(player)] < highest_level(player)) {
      teach_technology(player, minerals);
      return false;
    }
    if (roll(5) == 0) {
      uint16_t absorbed = absorbed_fleet();
      CALL(add_message_two_values, met_owner(), NOTHING_NEW, NO_SUBJECT, absorbed, 0);
      return false;
    }
  }
  uint16_t part = trader->trader_offer != 0 ? trader->trader_offer : random_part();
  int16_t tries = TRIES;
  while ((known_parts & part) != 0 && tries-- > 0) part = random_part();
  if (tries <= 0 || part == GIFT_OF_SHIPS) return give_ships(player);
  uint16_t message = learn_special_part(part, (int16_t)player, bp_near(PART_NAME_AT));
  uint16_t absorbed = absorbed_fleet();
  CALL(add_message_two_values, met_owner(), message, BP_LOCAL(uint16_ua, PART_NAME_AT), absorbed, 0);
  return false;
}

static void trade_with_fleets(struct MapObject *trader)
{
  enum { REFUSED = 264 };
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count; n++) {
    BP_LOCAL(uint32_ua, FLEET_AT) = fleet_table_entry(n);
    if (fleet_table_entry(n) == 0) break;
    const struct Fleet *fleet = met_fleet();
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0 || fleet->xy != trader->xy) continue;
    int32_t minerals = (int32_t)(fleet->cargo[CARGO_IRONIUM] + fleet->cargo[CARGO_BORANIUM] + fleet->cargo[CARGO_GERMANIUM]);
    if (minerals >= PRICE) {
      if (trade(trader, minerals)) n++;
    } else if ((fleet->flags & FLEET_FLAG_STAYED) == 0) { /* it came this turn */
      CALL(add_message_two_values, met_owner(), REFUSED, (uint16_t)(fleet->id | IS_FLEET), fleet->id, 0);
    }
  }
}

/* A computer player gets the part that the trader offers, or another one that it has not got. */
static bool give_part_to_computer(uint16_t player, uint16_t part)
{
  enum { TRIES = 50 };
  int16_t tries = TRIES;
  if (part == 0) return false;
  while ((player_row(player)->special_parts & part) != 0 && tries-- > 0) part = random_part();
  if (tries <= 0) return false;
  player_row(player)->special_parts |= part;
  return true;
}

/* A computer player gets six technology levels, each in its lowest field. */
static bool teach_computer(uint16_t player)
{
  enum { LEVELS = 6 };
  /* a bug of the original: it asks whether the owner of the last fleet, not this player, has orders */
  if ((highest_level(met_fleet()->owner) - 1) * TECH_FIELD_COUNT <= sum_of_levels(player)) return false;
  for (uint16_t i = 0; i < LEVELS; i++) player_row(player)->tech_levels[lowest_field(player)]++;
  return true;
}

/* Computer players of the better levels need no fleet: they trade from a planet with a starbase within 100 light years, and pay with its minerals: all
 * of them for a part, the price for technology. */
static void trade_with_computer_players(struct MapObject *trader)
{
  enum { REACH = 100, LOWEST_LEVEL = 8, LOW_LEVEL_PRICE = 3500 };
  for (uint16_t n = 0; n < g_planet_count; n++) {
    struct Planet *planet = FAR_REC(struct Planet, g_planet_table_segment_maybe, (uint16_t)(g_planet_table + n * sizeof(struct Planet)));
    const uint16_t player = planet->owner;
    if (player == OWNER_NONE || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) continue;
    const uint8_t status = player_row(player)->status_flags, level = status & PLAYER_AI_LEVEL_MASK;
    if ((status & PLAYER_STATUS_COMPUTER) == 0 || level < LOWEST_LEVEL || (trader->trader_met_mask & player_bit(player)) != 0) continue;
    int16_t dx = minus16(planet_x(planet->id), (int16_t)trader->x), dy = minus16(planet_y(planet->id), (int16_t)trader->y);
    if (dx > REACH) break; /* the planets are sorted by x */
    if (squared_distance(dx, dy) > REACH * REACH) continue;
    int32_t minerals = (int32_t)(planet->surface_cargo[CARGO_IRONIUM] + planet->surface_cargo[CARGO_BORANIUM] + planet->surface_cargo[CARGO_GERMANIUM]);
    const int32_t price = level == LOWEST_LEVEL ? LOW_LEVEL_PRICE : PRICE;
    if (minerals < price) continue;
    if (!give_part_to_computer(player, trader->trader_offer)) {
      if (!teach_computer(player)) continue;
      minerals = price;
    }
    trader->trader_met_mask |= player_bit(player);
    for (int16_t mineral = CARGO_GERMANIUM; mineral >= CARGO_IRONIUM && minerals > 0; mineral--) {
      int32_t taken = (int32_t)planet->surface_cargo[mineral] < minerals ? (int32_t)planet->surface_cargo[mineral] : minerals;
      planet->surface_cargo[mineral] -= (uint32_t)taken;
      minerals = sub32(minerals, taken);
    }
  }
}

/* meet_mystery_traders: every mystery trader trades with the fleets at its place and with the computer players nearby.
 * Tag: 33:0x0784 FUN_1100_0784, FAR CDECL (trade: 0 = do nothing); no result. */
DECOMP(33, 0x0784, meet_mystery_traders, FAR_CDECL)
void meet_mystery_traders(int16_t trades)
{
  enum { FRAME = 208 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (uint16_t n = 0; trades != 0 && n < g_map_object_count; n++) {
    struct MapObject *trader = map_object(n);
    if (map_object_kind(trader->owner_kind_bits) != MAPOBJ_KIND_TRADER) continue;
    trade_with_fleets(trader);
    trade_with_computer_players(trader);
  }
  FRAME_LEAVE();
}
