/* Decompiled code segment 23 (NE segment 23, selector 0x00B8): what happens on the planets when the host makes a turn. Mining, production and
 * research, the growth of the colonies, landings of troops and settlers, gifts of cargo, repairs, terraforming by fleets, comets. Segment 22
 * (generate_turn) calls these functions one after the other. */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/fp80.h"
#include "src/gamefn.h"
#include "src/globals.h"
#include "src/stars.h"
#include "src/ui.h"

/* Things in a message: a fleet has the top bit set. A player number in a text has one of these bits as well, which choose how he is named. */
enum { IS_FLEET = 0x8000, AS_NAME = 0x20, AS_PLURAL = 0x30, AS_PLURAL_START = 0xb0 };
/* Planet.installations_2. */
enum {
  SCANNER_SHIFT = 12, SCANNER_MASK = 0x1f000 /* all set = no scanner */, HAS_ARTIFACT = 1 << 22
};
/* MapObject.packet_size: the size of a packet, and how much faster than safe it flies. */
enum { PACKET_SIZE_MASK = 0x3fff, PACKET_OVER_SPEED_SHIFT = 14 };
/* Planet.driver_target. */
enum { DRIVER_WARP_SHIFT = 10, DRIVER_WARP_MASK = 0x3c00, STARBASE_NOT_REPAIRED = 0x4000 };
enum { GAME_SLOW_TECH = 2, GAME_NO_RANDOM_EVENTS = 0x80 }; /* g_game_flags */
enum { PLAYER_IS_OUT = 1, PLAYER_NO_ORDERS = 2, PLAYER_BAD_ORDERS = 4 }; /* Player.turn_flags */
/* What a message is about, when it is no planet and no fleet. */
enum { ABOUT_MAP_OBJECT = 0xfffa, ABOUT_VICTORY = 0xfffc, ABOUT_SHIP_DESIGNS = 0xfffd, ABOUT_RESEARCH = 0xfffe };
enum { MAKING_TURNS = 2 };                                   /* g_ui_flags_a_maybe */
enum { TWELVE_BITS = 0xfff, PERCENT = 100, ENVIRONMENT_AXES = 3, ENVIRONMENT_MIN = 1, ENVIRONMENT_MAX = 99, RELATION_FRIEND = 1 };
/* The items of class PROD_CLASS_PLANET that stars.h does not name. The first seven are the automatic ones, which stay in the queue. */
enum {
  PROD_AUTO_MINES = 0, PROD_AUTO_FACTORIES = 1, PROD_AUTO_DEFENSES = 2, PROD_AUTO_MIN_TERRAFORM = 4, PROD_AUTO_MAX_TERRAFORM = 5, PROD_AUTO_PACKETS = 6,
  PROD_FACTORY = 7, PROD_GENESIS = 13, PROD_SCANNER_FIRST = 18, PROD_SCANNER_LAST = 26, PROD_BEST_SCANNER = 27
};
/* The part of the next piece that is paid already, in percent, in an entry of the queue. */
enum { PROD_PERCENT_SHIFT = 20, PROD_PERCENT_MASK = 0x7f };

/* What work_on_production_entry reports. From STOPPED_* on the planet has nothing left for the entries behind it. */
enum {
  ALL_BUILT = 0, AUTO_BUILT = 1, AUTO_HAD_NOTHING = 2, AUTO_BUILT_NO_MINERALS = 3, AUTO_NO_MINERALS = 4,
  STOPPED_AFTER_SOME = 5, STOPPED_WITH_PROGRESS = 6, STOPPED_WITHOUT_PROGRESS = 7
};

enum { DS_F32_QUARTER = 0x1fd4, DS_F64_TEN_THOUSAND = 0x1fe0, DS_F64_HUNDRED = 0x1fe8, DS_F64_HALF = 0x1ff0 };
static Fp80 ds_f64(uint16_t at)
{
  double value;
  memcpy(&value, LINN(at), sizeof value);
  return fp80_from_f64(value);
}

/* ---- Planets, players and messages ------------------------------------------------------------------------------------------------------ */

static struct Planet *planet_at(uint32_t planet) { return FAR_AT(struct Planet, planet); }
static uint32_t next_planet(uint32_t planet) { return MK_FP(FP_SEG(planet), (uint16_t)(FP_OFF(planet) + sizeof(struct Planet))); }
/* The offset behind the last planet of the table. */
static uint16_t planets_end(void) { return (uint16_t)(g_planet_table + (uint16_t)(g_planet_count * sizeof(struct Planet))); }
static uint32_t planet_number(uint16_t n) { return MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + (uint16_t)(n * sizeof(struct Planet)))); }

static uint16_t player_address(uint16_t player) { return (uint16_t)(DS_PLAYERS + (uint16_t)(player * sizeof(struct Player))); }
static uint16_t primary_trait(uint16_t player) { return CALL16(race_attribute, player_address(player), RACE_ATTR_PRIMARY_TRAIT); }
static uint32_t design_in(uint16_t tables, uint16_t player, uint16_t n)
{
  uint32_t designs = NEAR_AT(uint32_ua, tables + player * sizeof(FARPTR));
  return MK_FP(FP_SEG(designs), (uint16_t)(FP_OFF(designs) + (uint16_t)(n * sizeof(struct ShipDesign))));
}
static struct ShipDesign *ship_design(uint16_t player, uint16_t n) { return FAR_AT(struct ShipDesign, design_in(DS_SHIP_DESIGNS, player, n)); }
static struct ShipDesign *starbase_design(uint16_t player, uint16_t n) { return FAR_AT(struct ShipDesign, design_in(DS_SB_DESIGNS, player, n)); }

static uint16_t roll(uint16_t limit) { return CALL16(random_below, limit); }
static int16_t value_to_owner(uint32_t planet) { return CALLS(planet_value, ARG32(planet), planet_at(planet)->owner); }
/* A message to the owner of a planet that is about this planet only. */
static void tell_owner(uint32_t planet, uint16_t message, uint16_t value)
{
  uint16_t id = planet_at(planet)->id;
  CALL(add_message_two_values, planet_at(planet)->owner, message, id, id, value);
}

/* Change one value of an environment, which stays from 1 to 99. */
static int16_t shift_environment(uint8_t *value, int16_t step)
{
  int16_t moved = (int16_t)((int8_t)*value + step);
  if (moved > ENVIRONMENT_MAX) moved = ENVIRONMENT_MAX;
  if (moved < ENVIRONMENT_MIN) moved = ENVIRONMENT_MIN;
  *value = (uint8_t)moved;
  return moved;
}

static uint16_t mines_of(const struct Planet *planet) { return (uint16_t)(planet->installations >> PLANET_MINES_SHIFT & TWELVE_BITS); }
static uint16_t factories_of(const struct Planet *planet) { return (uint16_t)(planet->installations >> PLANET_FACTORIES_SHIFT); }
static uint16_t defenses_of(const struct Planet *planet) { return (uint16_t)(planet->installations_2 & PLANET_DEFENSES_MASK); }
static void set_bits(uint32_ua *word, uint32_t mask, uint32_t bits) { *word = (*word & ~mask) | (bits & mask); }
static void set_bits16(uint16_ua *word, uint16_t mask, uint16_t bits) { *word = (uint16_t)((*word & ~mask) | (bits & mask)); }

/* ---- The production queue --------------------------------------------------------------------------------------------------------------- */

static struct ProdQueueHdr *queue_of(uint32_t planet) { return FAR_AT(struct ProdQueueHdr, planet_at(planet)->queue); }
static uint32_t entry_address(uint32_t queue, uint16_t n)
{
  return MK_FP(FP_SEG(queue), (uint16_t)(FP_OFF(queue) + sizeof(struct ProdQueueHdr) + n * sizeof(uint32_t)));
}
static uint32_ua *queue_entry(uint32_t planet, uint16_t n) { return FAR_AT(uint32_ua, entry_address(planet_at(planet)->queue, n)); }
static uint16_t entry_percent(uint32_t entry) { return (uint16_t)(entry >> PROD_PERCENT_SHIFT & PROD_PERCENT_MASK); }
static uint32_t with_percent(uint32_t entry, uint32_t percent)
{
  return (entry & ~((uint32_t)PROD_PERCENT_MASK << PROD_PERCENT_SHIFT)) | (percent & PROD_PERCENT_MASK) << PROD_PERCENT_SHIFT;
}
static uint32_t with_quantity(uint32_t entry, uint16_t quantity) { return (entry & ~(uint32_t)PRODITEM_QTY_MASK) | (quantity & PRODITEM_QTY_MASK); }
static bool is_automatic(uint32_t entry) { return prod_entry_class(entry) == PROD_CLASS_PLANET && prod_entry_item(entry) < PROD_FACTORY; }
static bool is_auto_alchemy(uint32_t entry) { return prod_entry_class(entry) == PROD_CLASS_PLANET && prod_entry_item(entry) == PROD_AUTO_ALCHEMY; }

/* Whether the planet has a mass driver and a target for it. */
static bool can_send_packets(uint32_t planet)
{
  return CALL16(planet_mass_driver_warp, ARG32(planet), 0) != 0 && (planet_at(planet)->driver_target & PLANET_ROUTE_TARGET_MASK) != 0;
}

/* How many more of an installation the planet can have: what it can run now or what it can run when it is full, the larger one. */
static int16_t room_for(uint32_t planet, uint16_t item)
{
  const struct Planet *p = planet_at(planet);
  int16_t full, most;
  uint16_t there;
  if (item == PROD_FACTORY) {
    full = CALLS(planet_full_factories, ARG32(planet), p->owner);
    most = CALLS(planet_max_factories, ARG32(planet), p->owner, 1);
    there = factories_of(p);
  } else if (item == PROD_MINE) {
    full = CALLS(planet_full_mines, ARG32(planet), p->owner);
    most = CALLS(planet_max_mines, ARG32(planet), p->owner, 1);
    there = mines_of(p);
  } else {
    full = CALLS(planet_full_defenses, ARG32(planet), p->owner);
    most = CALLS(planet_max_defenses, ARG32(planet), p->owner, 1);
    there = defenses_of(p);
  }
  return diff16((uint16_t)(most > full ? most : full), there);
}

/* Look at entry n before work starts: false when it cannot be carried out and has to go. A quantity that is too high is reduced. */
static bool check_entry(uint32_t planet, uint16_t n)
{
  enum { SCANNER_THERE = 185, NO_DRIVER = 297, TOO_MANY = 298, TOO_MUCH_TERRAFORMING = 303 };
  uint32_t entry = *queue_entry(planet, n);
  if (prod_entry_class(entry) != PROD_CLASS_PLANET) return true;
  uint16_t item = prod_entry_item(entry), message = TOO_MANY;
  int16_t room;
  if (item >= PROD_SCANNER_FIRST && item <= PROD_BEST_SCANNER) {
    if ((planet_at(planet)->installations_2 & SCANNER_MASK) == SCANNER_MASK) return true;
    tell_owner(planet, SCANNER_THERE, 0);
    return false;
  }
  if (item >= PROD_PACKET_IRONIUM && item <= PROD_PACKET_MIXED) {
    if (can_send_packets(planet)) return true;
    tell_owner(planet, NO_DRIVER, 0);
    return false;
  }
  if (item == PROD_FACTORY || item == PROD_MINE || item == PROD_DEFENSE) {
    room = room_for(planet, item);
  } else if (item == PROD_TERRAFORM) {
    room = CALLS(terraform_steps_left, ARG32(planet));
    message = TOO_MUCH_TERRAFORMING;
  } else {
    return true;
  }
  if ((int16_t)prod_entry_quantity(entry) <= room) return true;
  tell_owner(planet, message, 0);
  if (room <= 0) return false;
  *queue_entry(planet, n) = with_quantity(entry, (uint16_t)room);
  return true;
}

/* Take `count` entries from entry n on out of the queue. An empty queue is freed. */
static void remove_entries(uint32_t planet, uint16_t n, uint16_t count)
{
  uint16_t entries = queue_of(planet)->count, behind = (uint16_t)(n + count);
  if (entries == count) {
    CALL(typed_array_free, ARG32(planet_at(planet)->queue));
    planet_at(planet)->queue = 0;
    return;
  }
  if ((int16_t)entries > (int16_t)behind) {
    uint32_t queue = planet_at(planet)->queue;
    CALL(crt_far_memmove, ARG32(entry_address(queue, n)), ARG32(entry_address(queue, behind)), (uint16_t)((entries - behind) * sizeof(uint32_t)));
  }
  queue_of(planet)->count = (uint8_t)(queue_of(planet)->count - count);
}

/* What is begun of an automatic entry becomes an entry of its own, the first one of the queue. */
static void put_first(uint32_t planet, uint32_t entry)
{
  struct Planet *p = planet_at(planet);
  if (queue_of(planet)->capacity == queue_of(planet)->count)
    p->queue = CALL(typed_array_resize, ARG32(p->queue), (uint16_t)(queue_of(planet)->count + 1));
  CALL(crt_far_memmove, ARG32(entry_address(p->queue, 1)), ARG32(entry_address(p->queue, 0)), (uint16_t)(queue_of(planet)->count * sizeof(uint32_t)));
  *queue_entry(planet, 0) = entry;
  queue_of(planet)->count++;
}

/* The resources of a planet in this year, with those of the ships that were scrapped there. */
static int32_t resources_this_year(uint32_t planet)
{
  const struct Planet *p = planet_at(planet);
  int32_t resources = CALLS(planet_resources_per_year, ARG32(planet), p->owner);
  if (resources == 0) return 0;
  int32_t scrap = FAR_AT(uint16_ua, g_planet_scrap_resources)[p->id];
  return scrap == 0 ? resources : add32(resources, idiv32(mul32(scrap, resources), add32(scrap, resources)));
}
static void add_research(uint16_t player, int32_t resources) { player_row(player)->research_last_year_maybe += (uint32_t)resources; }

/* Locals of run_planet_production whose address goes to a callee. */
enum { STOCK_AT = -42, REMAINDER_AT = -22, OUTCOME_AT = -16 };

/* Work on entry n with the stock of the planet and give the planet what is ready. The result is one of ALL_BUILT to STOPPED_WITHOUT_PROGRESS. */
static int16_t work_on_entry(uint32_t planet, uint16_t n, bool with_alchemy)
{
  BP_LOCAL(uint16_ua, REMAINDER_AT) &= (uint16_t)~PRODITEM_QTY_MASK;
  int16_t built = CALLS(work_on_production_entry, ARG32(planet), ARG32(entry_address(planet_at(planet)->queue, n)), bp_near(REMAINDER_AT),
                        bp_near(STOCK_AT), with_alchemy, bp_near(OUTCOME_AT), 0);
  if (built > 0) {
    uint32_ua *entry = queue_entry(planet, n);
    if (CALL16(deliver_production, ARG32(planet), prod_entry_class(*entry), prod_entry_item(*entry), (uint16_t)built, bp_near(STOCK_AT)) == 0 && !is_automatic(*entry))
      *entry = with_quantity(*entry, 0);
  }
  return BP_LOCAL(int16_t, OUTCOME_AT);
}

/* Work through the queue of a planet. Returns whether every order is done, so that its owner has to be told. */
static bool run_queue(uint32_t planet)
{
  bool with_alchemy = false, all_done = true;
  uint16_t n = 0;
  while (planet_at(planet)->queue != 0 && queue_of(planet)->count > (int16_t)n) {
    int16_t outcome = ALL_BUILT;
    if (prod_entry_quantity(*queue_entry(planet, n)) != 0 && check_entry(planet, n)) {
      if (is_auto_alchemy(*queue_entry(planet, n)) && queue_of(planet)->count - 1 > (int16_t)n) {
        /* alchemy helps the entry behind it */
        with_alchemy = true;
        n++;
        continue;
      }
      outcome = work_on_entry(planet, n, with_alchemy);
      if (outcome == AUTO_BUILT_NO_MINERALS || outcome == AUTO_NO_MINERALS) all_done = false;
      if (outcome >= STOPPED_AFTER_SOME) {
        uint32_t remainder = BP_LOCAL(uint32_ua, REMAINDER_AT);
        if (prod_entry_quantity(remainder) != 0) put_first(planet, remainder);
        break;
      }
    }
    if (outcome == ALL_BUILT) {
      uint16_t done = with_alchemy ? 2 : 1;
      n = (uint16_t)(n + 1 - done);
      remove_entries(planet, n, done);
    } else {
      n++;
    }
    with_alchemy = false;
  }
  return planet_at(planet)->queue == 0 || (queue_of(planet)->count <= (int16_t)n && all_done);
}

/* The year of a planet with a queue: the share of research first (unless the planet gives only what is left), then production, then the rest for research. */
static void produce_on_planet(uint32_t planet)
{
  enum { KEEP = 4, OF = 5, QUEUE_DONE = 62 };
  struct Planet *p = planet_at(planet);
  int32_ua *stock = &BP_LOCAL(int32_ua, STOCK_AT), *resources = &stock[MINERAL_COUNT];
  memcpy(stock, p->surface_cargo, sizeof p->surface_cargo);
  *resources = resources_this_year(planet);
  if ((player_row(p->owner)->turn_flags & PLAYER_BAD_ORDERS) != 0) *resources = idiv32(mul32(*resources, KEEP), OF);
  if (*resources == 0) return;
  if ((p->installations_2 & PLANET_LEFTOVER_RESEARCH_ONLY) == 0) {
    int32_t share = idiv32(mul32(player_row(p->owner)->research_percent, *resources), PERCENT);
    *resources = sub32(*resources, share);
    add_research(p->owner, share);
  }
  if (run_queue(planet)) tell_owner(planet, QUEUE_DONE, 0);
  memcpy(p->surface_cargo, stock, MINERAL_COUNT * sizeof *stock);
  add_research(p->owner, *resources);
}

/* run_planet_production: mining, production, research and growth of all planets for one year, and the random events.
 * Tag: 23:0x0000 FUN_10b0_0000, FAR CDECL (no arguments); no result.
 * A planet whose queue is there but has no entries gives nothing to research. */
DECOMP(23, 0x0000, run_planet_production, FAR_CDECL)
void run_planet_production(void)
{
  enum { FRAME = 50, NO_QUEUE = 63 };
  FRAME_ENTER_REGS(FRAME, 2);
  CALL(mine_minerals);
  for (int16_t player = 0; player < (int16_t)g_player_count; player++) player_row((uint16_t)player)->research_last_year_maybe = 0;
  const uint16_t end = planets_end();
  for (uint32_t planet = planet_number(0); FP_OFF(planet) < end; planet = next_planet(planet)) {
    const struct Planet *p = planet_at(planet);
    if (p->owner == OWNER_NONE) continue;
    if (p->queue == 0) {
      tell_owner(planet, NO_QUEUE, 0);
      add_research(p->owner, resources_this_year(planet));
    } else if (queue_of(planet)->count != 0) {
      produce_on_planet(planet);
    }
  }
  CALL(change_populations);
  CALL(do_research, 1);
  if ((g_game_flags & GAME_NO_RANDOM_EVENTS) == 0) CALL(run_random_events);
  FRAME_LEAVE();
}

/* An automatic entry: what it builds, and how many the planet can use now. */
static int16_t automatic_limit(uint32_t planet, uint16_t item, uint16_t *builds)
{
  enum { NO_LIMIT = 1000 };
  const struct Planet *p = planet_at(planet);
  int16_t limit = NO_LIMIT;
  switch (item) {
    case PROD_AUTO_MINES:
      *builds = PROD_MINE;
      return diff16(CALL16(planet_max_mines, ARG32(planet), p->owner, 1), mines_of(p));
    case PROD_AUTO_FACTORIES:
      *builds = PROD_FACTORY;
      return diff16(CALL16(planet_max_factories, ARG32(planet), p->owner, 1), factories_of(p));
    case PROD_AUTO_DEFENSES:
      *builds = PROD_DEFENSE;
      return diff16(CALL16(planet_max_defenses, ARG32(planet), p->owner, 1), defenses_of(p));
    case PROD_AUTO_ALCHEMY:
      *builds = PROD_ALCHEMY;
      return limit;
    case PROD_AUTO_PACKETS:
      *builds = PROD_PACKET_MIXED;
      return can_send_packets(planet) ? limit : 0;
    default:
      *builds = PROD_TERRAFORM;
      limit = CALLS(terraform_steps_left, ARG32(planet));
      /* the least terraforming is enough when the colony does not shrink and can live there */
      if (limit > 0 && item == PROD_AUTO_MIN_TERRAFORM && (int32_t)CALL(planet_population_change, ARG32(planet), 0) >= 0 && value_to_owner(planet) > 0) return 0;
      return limit;
  }
}

/* The state of the piece that is being paid: its cost, what of it is paid, and the stock of the planet (three minerals and the resources). */
enum { COST_KINDS = 4, RESOURCES = 3 };
struct Payment { int32_ua *cost, *stock; int32_t paid[COST_KINDS]; };
/* Why the piece cannot be finished: the percentage that can be reached, how much is missing of what limits it, and what kinds were found missing. */
struct Shortage { int32_t percent, missing; bool minerals, resources; };

static bool can_finish(const struct Payment *pay)
{
  for (uint16_t k = 0; k < COST_KINDS; k++)
    if (sub32(pay->cost[k], pay->paid[k]) > pay->stock[k]) return false;
  return true;
}
/* The percentage that `have` out of `cost` pays: the most whose price, rounded down, is still covered. */
static int32_t percent_paid(int32_t have, int32_t cost)
{
  int32_t above = sub32(idiv32(mul32(add32(have, 1), PERCENT), cost), 1), below = idiv32(mul32(have, PERCENT), cost);
  return above >= below ? above : below;
}
static struct Shortage find_shortage(const struct Payment *pay)
{
  struct Shortage lack = {PERCENT, 0, false, false};
  for (uint16_t k = 0; k < COST_KINDS; k++) {
    if (pay->cost[k] <= 0) continue;
    int32_t percent = pay->cost[k] <= pay->stock[k] ? PERCENT : percent_paid(add32(pay->paid[k], pay->stock[k]), pay->cost[k]);
    if (percent >= lack.percent) continue;
    lack.percent = percent;
    lack.missing = sub32(sub32(pay->cost[k], pay->paid[k]), pay->stock[k]);
    if (k == RESOURCES) lack.resources = true;
    else lack.minerals = true;
  }
  return lack;
}

/* Turn resources into minerals until the shortage is gone. Returns the kT of each mineral. */
static int32_t transmute(struct Payment *pay, int32_t price, int32_t missing)
{
  int32_t amount = idiv32(pay->stock[RESOURCES], price);
  if (amount > missing) amount = missing;
  if (amount <= 0) return amount;
  for (uint16_t k = 0; k < MINERAL_COUNT; k++) pay->stock[k] = add32(pay->stock[k], amount);
  pay->stock[RESOURCES] = sub32(pay->stock[RESOURCES], mul32(amount, price));
  return amount;
}

/* The report of work_on_production_entry (see the constants ALL_BUILT to STOPPED_WITHOUT_PROGRESS). */
static uint16_t outcome_of(uint32_t entry, bool automatic, bool no_minerals, int16_t built, uint16_t percent_before)
{
  if (no_minerals) return built > 0 ? AUTO_BUILT_NO_MINERALS : AUTO_NO_MINERALS;
  if (automatic && prod_entry_quantity(entry) == 0) return built > 0 ? AUTO_BUILT : AUTO_HAD_NOTHING;
  if (built == 0) return entry_percent(entry) == percent_before ? STOPPED_WITHOUT_PROGRESS : STOPPED_WITH_PROGRESS;
  return prod_entry_quantity(entry) == 0 ? ALL_BUILT : STOPPED_AFTER_SOME;
}

/* work_on_production_entry: pay for as many pieces of an entry of a production queue as the stock allows, and for a part of the next one.
 * Tag: 23:0x0756 FUN_10b0_0756, FAR CDECL (planet: far, entry: far, remainder: near pointer to an entry or 0, stock: near pointer to 4 longs,
 * with_alchemy, outcome: near pointer or 0, estimate_only); AX = the number of pieces that are ready.
 * An automatic entry is not changed; the piece it began goes to `remainder` as an ordinary entry. With alchemy, missing minerals are made
 * from resources; when the resources end first, `remainder` becomes an entry for the part of the next alchemy.
 * estimate_only (26:0x29da, which counts the years) changes no entry and sends no message. */
DECOMP(23, 0x0756, work_on_production_entry, FAR_CDECL)
int16_t work_on_production_entry(uint32_t planet, uint32_t entry_at, uint16_t remainder_at, uint16_t stock_at, uint16_t with_alchemy, uint16_t outcome_at,
                                 uint16_t estimate_only)
{
  enum { FRAME = 80, COST_AT = -52, CHEAP_ALCHEMY = 25, ALCHEMY = 100, TRAIT_ALCHEMY = 6, ALCHEMY_REPORT = 140 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t entry = *FAR_AT(uint32_ua, entry_at);
  const uint16_t percent_before = entry_percent(entry), owner = planet_at(planet)->owner;
  struct Payment pay = {&BP_LOCAL(int32_ua, COST_AT), &NEAR_AT(int32_ua, stock_at), {0}};
  CALL(production_item_cost, ARG32(planet), ARG32(entry_at), bp_near(COST_AT), owner, 1);

  const bool automatic = is_automatic(entry);
  bool no_minerals = false;
  uint16_t builds = 0, transmuted = 0;
  int16_t built = 0;
  if (automatic) {
    int16_t limit = automatic_limit(planet, prod_entry_item(entry), &builds);
    if (limit < 0) limit = 0;
    if (prod_entry_quantity(entry) > (uint16_t)limit || is_auto_alchemy(entry)) entry = with_quantity(entry, (uint16_t)limit);
  }
  for (uint16_t k = 0; k < COST_KINDS; k++) pay.paid[k] = (int32_t)((uint32_t)mul32(entry_percent(entry), pay.cost[k]) / PERCENT);

  while (prod_entry_quantity(entry) != 0) {
    if (can_finish(&pay)) {
      built++;
      entry = with_percent(with_quantity(entry, (uint16_t)(entry - 1)), 0);
      for (uint16_t k = 0; k < COST_KINDS; k++) {
        pay.stock[k] = add32(pay.stock[k], sub32(pay.paid[k], pay.cost[k]));
        pay.paid[k] = 0;
      }
      continue;
    }
    struct Shortage lack = find_shortage(&pay);
    if (lack.minerals && automatic) {
      no_minerals = with_alchemy == 0;
      if (no_minerals) break;
    } else {
      for (uint16_t k = 0; k < COST_KINDS; k++) {
        int32_t part = sub32(idiv32(mul32(pay.cost[k], lack.percent), PERCENT), pay.paid[k]);
        pay.stock[k] = sub32(pay.stock[k], part);
        pay.paid[k] = add32(pay.paid[k], part);
      }
      entry = with_percent(entry, (uint32_t)lack.percent);
      if (with_alchemy == 0 || lack.resources) break;
    }
    int32_t price = CALL16(race_has_trait, player_address(planet_at(planet)->owner), TRAIT_ALCHEMY) != 0 ? CHEAP_ALCHEMY : ALCHEMY;
    int32_t made = transmute(&pay, price, lack.missing);
    if (made > 0) transmuted = (uint16_t)(transmuted + made);
    if (made == lack.missing) continue;
    if (pay.stock[RESOURCES] > 0 && remainder_at != 0) {
      int32_t percent = percent_paid(pay.stock[RESOURCES], price);
      NEAR_AT(uint32_ua, remainder_at) = with_percent(prod_entry(PROD_ALCHEMY, 1, PROD_CLASS_PLANET), (uint32_t)percent);
      pay.stock[RESOURCES] = add32(pay.stock[RESOURCES], idiv32(mul32(percent, price), -PERCENT));
    }
    break;
  }

  if (built > 0 && prod_entry_class(entry) == PROD_CLASS_PLANET && (prod_entry_item(entry) == PROD_ALCHEMY || prod_entry_item(entry) == PROD_AUTO_ALCHEMY)) {
    transmuted = (uint16_t)(transmuted + built);
    for (uint16_t k = 0; k < MINERAL_COUNT; k++) pay.stock[k] = add32(pay.stock[k], built);
  }
  if (transmuted != 0 && estimate_only == 0 && (g_ui_flags_a_maybe & MAKING_TURNS) != 0) tell_owner(planet, ALCHEMY_REPORT, transmuted);
  if (outcome_at != 0) NEAR_AT(uint16_ua, outcome_at) = outcome_of(entry, automatic, no_minerals, built, percent_before);
  if (!automatic) {
    if (estimate_only == 0) *FAR_AT(uint32_ua, entry_at) = entry;
  } else if (remainder_at != 0 && prod_entry_quantity(NEAR_AT(uint32_ua, remainder_at)) == 0 && entry_percent(entry) != 0) {
    const uint32_t replaced = PRODITEM_ITEM_DWORD_MASK | PRODITEM_QTY_MASK;
    NEAR_AT(uint32_ua, remainder_at) = (entry & ~replaced) | prod_entry(builds, 1, 0);
  }
  FRAME_LEAVE();
  return built;
}

/* ---- What production gives the planet --------------------------------------------------------------------------------------------------- */

/* A design in a message: the player and the number of the design. */
static uint16_t design_in_text(uint16_t player, uint16_t n) { return (uint16_t)(player << 5 | n); }

static bool can_build(uint16_t player, uint32_t design)
{
  return (FAR_AT(struct ShipDesign, design)->flags & DESIGN_FLAG_FREE) == 0 && CALL16(design_usable_by_player_maybe, ARG32(design), player) != 0;
}

enum { DRIVER_SPEED_AT = -16 }; /* deliver_production's local for the second result of planet_mass_driver_warp */

static bool deliver_starbase(uint32_t planet, uint16_t n)
{
  enum { NEW_STARBASE = 205, NEW_STARBASE_DOCK = 206, NEW_STARBASE_ANY_SHIP = 207, ANY_SHIP = 0xffff, HULL_DOCK = 0x34 };
  struct Planet *p = planet_at(planet);
  const uint16_t owner = p->owner;
  const uint32_t design_at = design_in(DS_SB_DESIGNS, owner, n);
  struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  if (!can_build(owner, design_at)) return false;
  uint16_t message = design->dock_capacity == 0 ? NEW_STARBASE : design->dock_capacity == ANY_SHIP ? NEW_STARBASE_ANY_SHIP : NEW_STARBASE_DOCK;
  uint16_t dock = *FAR_AT(uint16_ua, CALL(kind4000_400_record, design->hull) + HULL_DOCK);
  CALL(add_message, owner, message, p->id, p->id, design_in_text(owner, (uint16_t)(n + STARBASE_DESIGN_BASE)), dock, 0, 0, 0, 0);

  if ((p->flags & PLANET_FLAG_HAS_STARBASE) != 0 &&
      (int16_t)starbase_design(owner, p->starbase_low & PLANET_STARBASE_DESIGN_MASK)->hull > (int16_t)design->hull)
    CALL(drop_queued_ships, ARG32(planet));
  if ((p->flags & PLANET_FLAG_HAS_STARBASE) != 0) starbase_design(owner, p->starbase_low & PLANET_STARBASE_DESIGN_MASK)->total_remaining--;
  else p->flags |= PLANET_FLAG_HAS_STARBASE;
  set_bits16((uint16_ua *)&p->starbase_low, PLANET_STARBASE_DESIGN_MASK, n);

  int16_t warp = CALLS(planet_mass_driver_warp, ARG32(planet), bp_near(DRIVER_SPEED_AT));
  if (warp > 0) {
    uint16_t speed = (uint16_t)(BP_LOCAL(uint16_ua, DRIVER_SPEED_AT) + warp - MAPOBJ_PACKET_WARP_BASE);
    set_bits16((uint16_ua *)&p->driver_target, DRIVER_WARP_MASK, (uint16_t)(speed << DRIVER_WARP_SHIFT));
  } else {
    p->driver_target &= (uint16_t)~(DRIVER_WARP_MASK | PLANET_ROUTE_TARGET_MASK);
    CALL(drop_queued_packets, ARG32(planet));
  }
  design->total_built++;
  design->total_remaining++;
  return true;
}

/* The fleet of the owner at the planet that can take `count` more ships of a design, 0 = none. */
static uint32_t find_fleet_with_room(const struct Planet *planet, uint16_t design, int16_t count)
{
  enum { MOST_SHIPS = 0x7ffe };
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    const struct Fleet *fleet = at == 0 ? NULL : FAR_AT(struct Fleet, at);
    if (fleet == NULL || (int16_t)fleet->owner > (int16_t)planet->owner) return 0;
    if (fleet->owner != planet->owner) continue;
    const struct Waypoint *here = FLEET_WAYPOINT(fleet->waypoints, 0);
    if (((uint32_t)here->y << 16 | here->x) == planet_position(planet->id) && fleet_ships(fleet, design) < diff16(MOST_SHIPS, (uint16_t)count)) return at;
  }
  return 0;
}

/* Spread the damage of the ships of a design over the ones that join them, before their number changes. */
static void spread_damage(struct Fleet *fleet, uint16_t design, int16_t joining)
{
  enum { STRENGTH_PARTS = 10, PARTS = 50, FIVE = 5 };
  const uint16_t damage = fleet->damage[design];
  const int16_t ships = fleet_ships(fleet, design);
  fleet->damage[design] = 0;
  if (ships == 0 || damage >> FLEET_DAMAGE_SHIFT == 0) return;
  const int32_t strength = ship_design(fleet->owner, design)->strength, total = (int16_t)(ships + joining);
  int16_t damaged = (int16_t)idiv32(mul32(damage & FLEET_DAMAGE_PCT_MASK, ships), PERCENT);
  if (damaged == 0) damaged = 1;
  int32_t hurt = idiv32(mul32(idiv32(mul32(damage >> FLEET_DAMAGE_SHIFT, strength), STRENGTH_PARTS), damaged), PARTS);
  uint16_t percent = (uint16_t)idiv32(mul32(damaged, PERCENT), total) & FLEET_DAMAGE_PCT_MASK;
  if (percent == 0) percent = 1;
  damaged = (int16_t)idiv32(mul32(percent, total), PERCENT);
  if (damaged == 0) damaged = 1;
  uint16_t level = (uint16_t)idiv32(mul32(idiv32(mul32(hurt, FIVE), damaged), PERCENT), strength);
  fleet->damage[design] = (uint16_t)(level << FLEET_DAMAGE_SHIFT | percent);
}

/* The player has as many fleets as he may have: the new ships join one that is there. */
static bool join_fleet(uint32_t planet, uint16_t design, int16_t count)
{
  enum { SHIPS_LOST = 186, SHIPS_JOINED = 313 };
  const struct Planet *p = planet_at(planet);
  const uint16_t in_text = design_in_text(p->owner, design);
  const uint32_t fleet_at = find_fleet_with_room(p, design, count);
  if (fleet_at == 0) {
    CALL(add_message, p->owner, SHIPS_LOST, p->id, p->id, (uint16_t)count, in_text, 0, 0, 0, 0);
    return false;
  }
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  spread_damage(fleet, design, count);
  CALL(add_new_ships, p->owner, ARG32(fleet_at), design, (uint16_t)count);
  CALL(add_message, p->owner, SHIPS_JOINED, fleet->id | IS_FLEET, p->id, (uint16_t)count, in_text, fleet->id, 0, 0, 0);
  return true;
}

static bool deliver_ships(uint32_t planet, uint16_t design, int16_t count)
{
  /* Each message has a form for one ship and behind it one for more ships. */
  enum { PLANS_LOST = 79, SHIP_BUILT = 47, SHIP_BUILT_AND_ROUTED = 49, SHIP_BUILT_NO_FUEL = 51, MOST_FLEETS = 512 };
  const struct Planet *p = planet_at(planet);
  const uint16_t owner = p->owner;
  if ((p->flags & PLANET_FLAG_HAS_STARBASE) == 0) return false;
  if (!can_build(owner, design_in(DS_SHIP_DESIGNS, owner, design))) {
    CALL(add_message_two_values, owner, PLANS_LOST, p->id, (uint16_t)(design + 1), 0);
    return false;
  }
  if ((player_row(owner)->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK) == MOST_FLEETS) return join_fleet(planet, design, count);

  const uint32_t fleet_at = CALL(create_fleet, owner, p->id);
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  CALL(add_new_ships, owner, ARG32(fleet_at), design, (uint16_t)count);
  fleet->fuel = CALL(fleet_capacity, ARG32(fleet_at), 1);
  const uint16_t in_text = design_in_text(owner, design), route = p->route_target & PLANET_ROUTE_TARGET_MASK, target = (uint16_t)(route - 1);
  uint16_t message = SHIP_BUILT;
  if (route != 0) {
    CALL(route_fleet_from_planet, ARG32(fleet_at), ARG32(planet));
    message = (FLEET_WAYPOINT(fleet->waypoints, 1)->flags & WAYPOINT_WARP_MASK) == 0 ? SHIP_BUILT_NO_FUEL : SHIP_BUILT_AND_ROUTED;
  } else {
    CALL(set_mining_waypoint_task, ARG32(fleet_at), ARG32(planet));
  }
  const uint16_t in_message = fleet->id | IS_FLEET;
  if (count != 1) CALL(add_message, owner, (uint16_t)(message + 1), in_message, p->id, (uint16_t)count, in_text, route != 0 ? target : 0, 0, 0, 0);
  else if (route != 0) CALL(add_message, owner, message, in_message, p->id, in_text, target, 0, 0, 0, 0);
  else CALL(add_message_two_values, owner, message, in_message, p->id, in_text);
  return true;
}

/* Mines, factories or defenses: no more than the planet can have. One message stands for all that were built in the year. */
static bool deliver_installations(uint32_t planet, uint16_t item, int16_t count)
{
  enum { FACTORY_BUILT = 53, MINE_BUILT = 55, DEFENSE_BUILT = 57 /* and behind each its form for more than one */ };
  struct Planet *p = planet_at(planet);
  uint16_t message, full;
  int16_t room;
  if (item == PROD_MINE || item == PROD_AUTO_MINES) {
    message = MINE_BUILT;
    full = CALL16(planet_full_mines, ARG32(planet), p->owner);
    room = diff16(full, mines_of(p));
  } else if (item == PROD_FACTORY || item == PROD_AUTO_FACTORIES) {
    message = FACTORY_BUILT;
    full = CALL16(planet_full_factories, ARG32(planet), p->owner);
    room = diff16(full, factories_of(p));
  } else {
    message = DEFENSE_BUILT;
    full = CALL16(planet_full_defenses, ARG32(planet), p->owner);
    room = diff16(full, defenses_of(p));
  }
  if (count > room) count = room;
  if (count <= 0) return false;
  const uint32_t more = (uint32_t)count;
  if (message == MINE_BUILT) set_bits((uint32_ua *)&p->installations, PLANET_MINES_MASK, p->installations + (more << PLANET_MINES_SHIFT));
  else if (message == FACTORY_BUILT) p->installations += more << PLANET_FACTORIES_SHIFT;
  else set_bits((uint32_ua *)&p->installations_2, PLANET_DEFENSES_MASK, p->installations_2 + more);

  count = (int16_t)(count + CALL16(delete_messages, p->owner, message, p->id));
  if (count > 1) CALL(add_message_two_values, p->owner, (uint16_t)(message + 1), p->id, (uint16_t)count, p->id);
  else tell_owner(planet, message, 0);
  return true;
}

/* The packet of the owner that starts here this year with the same target and speed and can take more, NULL = none. */
static struct MapObject *find_packet(const struct Planet *planet, uint16_t warp_code, uint16_t over_speed)
{
  enum { FULL_SIZE = 1630 };
  const uint16_t end = (uint16_t)(g_map_objects + (uint16_t)(g_map_object_count * sizeof(struct MapObject)));
  for (uint16_t at = g_map_objects; at < end; at = (uint16_t)(at + sizeof(struct MapObject))) {
    struct MapObject *object = FAR_REC(struct MapObject, g_map_objects_segment_maybe, at);
    if (map_object_owner(object->owner_kind_bits) == planet->owner && map_object_kind(object->owner_kind_bits) == MAPOBJ_KIND_PACKET &&
        object->xy == planet_position(planet->id) && (object->packet_target & DRIVER_WARP_MASK) >> DRIVER_WARP_SHIFT == warp_code &&
        (planet->driver_target & PLANET_ROUTE_TARGET_MASK) - (object->packet_target & PLANET_ROUTE_TARGET_MASK) == 1 &&
        object->packet_size >> PACKET_OVER_SPEED_SHIFT == over_speed && (object->packet_size & PACKET_SIZE_MASK) < FULL_SIZE)
      return object;
  }
  return NULL;
}

static bool deliver_packet(uint32_t planet, uint16_t item, int16_t count)
{
  enum {
    NO_DRIVER = 209, NO_TARGET = 210, PACKET_SENT = 211, PACKET_COMBINED = 212, NO_ROOM_FOR_PACKET = 297,
    MIXED_EACH = 40, MIXED_EACH_PHYSICS = 25, SINGLE = 100, SINGLE_PHYSICS = 70, MOST_MINERALS = 0x7ff8, SIZE_UNIT = 10, SLOWEST = 5, MOST_OVER_SPEED = 3
  };
  const struct Planet *p = planet_at(planet);
  const uint16_t trait = primary_trait(p->owner), driver = CALL16(planet_mass_driver_warp, ARG32(planet), bp_near(DRIVER_SPEED_AT));
  const uint16_t route = p->driver_target & PLANET_ROUTE_TARGET_MASK, target = (uint16_t)(route - 1);
  if (driver == 0 || route == 0) {
    tell_owner(planet, driver == 0 ? NO_DRIVER : NO_TARGET, 0);
    return false;
  }
  if (item == PROD_AUTO_PACKETS) item = PROD_PACKET_MIXED;
  const bool mixed = item == PROD_PACKET_MIXED, physics = trait == PRIMARY_TRAIT_PACKET_PHYSICS;
  const int16_t each = mixed ? (physics ? MIXED_EACH_PHYSICS : MIXED_EACH) : (physics ? SINGLE_PHYSICS : SINGLE);
  int16_t amount[MINERAL_COUNT];
  for (uint16_t k = 0; k < MINERAL_COUNT; k++) {
    int32_t minerals = mixed || item - k == PROD_PACKET_IRONIUM ? each * count : 0;
    amount[k] = (int16_t)(minerals > MOST_MINERALS ? MOST_MINERALS : minerals);
  }

  const int16_t safe = (int16_t)(BP_LOCAL(uint16_ua, DRIVER_SPEED_AT) + driver);
  int16_t warp = (int16_t)(((p->driver_target & DRIVER_WARP_MASK) >> DRIVER_WARP_SHIFT) + MAPOBJ_PACKET_WARP_BASE);
  if (warp < SLOWEST || (int16_t)(driver + MOST_OVER_SPEED) < warp) warp = safe;
  int16_t over_speed = safe >= warp ? 0 : (int16_t)(warp - safe);
  if (trait == PRIMARY_TRAIT_INTERSTELLAR_TRAVELER && over_speed < MOST_OVER_SPEED) over_speed++;
  const uint16_t warp_code = (uint16_t)(warp - MAPOBJ_PACKET_WARP_BASE);

  struct MapObject *packet = find_packet(p, warp_code, (uint16_t)over_speed);
  const bool combined = packet != NULL;
  if (!combined) {
    uint32_t object = CALL(create_map_object, p->owner, 1);
    if (object == 0) {
      tell_owner(planet, NO_ROOM_FOR_PACKET, 0);
      return true;
    }
    packet = FAR_AT(struct MapObject, object);
  } else {
    packet->packet_size &= (uint16_t)~PACKET_SIZE_MASK;
  }
  uint16_t size = packet->packet_size;
  for (uint16_t k = 0; k < MINERAL_COUNT; k++) {
    int16_t minerals = combined ? (int16_t)(packet->minerals[k] + amount[k]) : amount[k];
    if (combined && minerals < 0) minerals = MOST_MINERALS;
    packet->minerals[k] = minerals;
    size = (uint16_t)(size + (int16_t)(minerals + SIZE_UNIT - 1) / SIZE_UNIT);
  }
  set_bits16((uint16_ua *)&packet->packet_size, PACKET_SIZE_MASK, size);
  if (!combined) {
    set_bits16((uint16_ua *)&packet->packet_size, (uint16_t)~PACKET_SIZE_MASK, (uint16_t)(over_speed << PACKET_OVER_SPEED_SHIFT));
    set_bits16((uint16_ua *)&packet->packet_target, DRIVER_WARP_MASK, (uint16_t)(warp_code << DRIVER_WARP_SHIFT));
    set_bits16((uint16_ua *)&packet->packet_target, PLANET_ROUTE_TARGET_MASK, target);
    packet->xy = planet_position(p->id);
  }
  tell_owner(planet, combined ? PACKET_COMBINED : PACKET_SENT, target);
  return true;
}

/* The Genesis Device: a new world with a new environment and new minerals; everything that was built on it is gone. */
static void rebuild_planet(uint32_t planet)
{
  enum { REBORN = 283, HALF_ENVIRONMENT = 50, HALF_CONCENTRATION = 40, LEAST_CONCENTRATION = 25 };
  struct Planet *p = planet_at(planet);
  for (int16_t player = 0; player < (int16_t)g_player_count; player++) CALL(add_message_two_values, (uint16_t)player, REBORN, p->id, p->id, 0);
  if (primary_trait(p->owner) != PRIMARY_TRAIT_ALTERNATE_REALITY) {
    p->installations &= (1u << PLANET_MINES_SHIFT) - 1;
    set_bits((uint32_ua *)&p->installations_2, SCANNER_MASK | PLANET_DEFENSES_MASK, SCANNER_MASK);
  }
  for (uint16_t k = 0; k < ENVIRONMENT_AXES; k++) {
    p->surface_cargo[k] = 0;
    uint16_t value = roll(HALF_ENVIRONMENT);
    value = (uint16_t)(value + roll(HALF_ENVIRONMENT) + 1);
    p->env_original[k] = p->env_current[k] = (uint8_t)value;
    uint16_t minerals = roll(HALF_CONCENTRATION);
    minerals = (uint16_t)(minerals + roll(HALF_CONCENTRATION) + LEAST_CONCENTRATION);
    p->mineral_concentration_maybe[k] = (uint8_t)minerals;
  }
}

static void deliver_scanner(uint32_t planet, uint16_t item)
{
  enum { SCANNER_AT = -8, SCANNER_ITEM_AT = SCANNER_AT + 2, SCANNER_BUILT = 124, SCANNER_KIND = 0x8000 };
  struct Planet *p = planet_at(planet);
  uint16_t scanner = (uint16_t)(item - PROD_SCANNER_FIRST);
  if (item == PROD_BEST_SCANNER) {
    g_current_player = p->owner;
    CALL(best_planet_scanner, bp_near(SCANNER_AT));
    g_current_player = NO_PLAYER;
    scanner = BP_LOCAL(uint8_t, SCANNER_ITEM_AT);
  }
  CALL(add_message, p->owner, SCANNER_BUILT, p->id, p->id, SCANNER_KIND, scanner, 0, 0, 0, 0);
  set_bits((uint32_ua *)&p->installations_2, SCANNER_MASK, (uint32_t)scanner << SCANNER_SHIFT);
}

/* The axis and the direction in a result of best_terraform_axis: axis + 1, negative to make the value lower. */
static uint16_t axis_number(int16_t axis) { return (uint16_t)(abs16(axis) - 1); }
static int16_t axis_step(int16_t axis) { return axis > 0 ? 1 : -1; }

static void deliver_terraforming(uint32_t planet, uint16_t count)
{
  enum { TERRAFORMED = 123 };
  struct Planet *p = planet_at(planet);
  for (; count != 0; count--) {
    int16_t axis = CALLS(best_terraform_axis, ARG32(planet), 1);
    if (axis == 0) continue;
    uint16_t k = axis_number(axis);
    int16_t value = shift_environment(&p->env_current[k], axis_step(axis));
    CALL(add_message, p->owner, TERRAFORMED, p->id, p->id, axis > 0, k, (uint16_t)((k << 8) + value), 0, 0, 0);
  }
}

/* deliver_production: a planet gets what its production has finished: ships, a starbase, installations, packets, terraforming.
 * Tag: 23:0x0e68 FUN_10b0_0e68, FAR CDECL (planet: far, item_class, item, count, stock: not used); AX = 1, or 0 when nothing came of it. */
DECOMP(23, 0x0e68, deliver_production, FAR_CDECL)
uint16_t deliver_production(uint32_t planet, uint16_t item_class, int16_t item, int16_t count, uint16_t stock)
{
  enum { FRAME = 62 };
  FRAME_ENTER_REGS(FRAME, 2);
  (void)stock;
  bool delivered = false;
  if (item_class == PROD_CLASS_STARBASE) {
    delivered = item >= STARBASE_DESIGN_BASE ? deliver_starbase(planet, (uint16_t)(item - STARBASE_DESIGN_BASE)) : deliver_ships(planet, (uint16_t)item, count);
  } else if (item_class == PROD_CLASS_PLANET) {
    switch (item) {
      case PROD_AUTO_MINES: case PROD_MINE: case PROD_AUTO_FACTORIES: case PROD_FACTORY: case PROD_AUTO_DEFENSES: case PROD_DEFENSE:
        delivered = deliver_installations(planet, (uint16_t)item, count);
        break;
      case PROD_AUTO_PACKETS: case PROD_PACKET_IRONIUM: case PROD_PACKET_IRONIUM + 1: case PROD_PACKET_IRONIUM + 2: case PROD_PACKET_MIXED:
        delivered = deliver_packet(planet, (uint16_t)item, count);
        break;
      case PROD_AUTO_MIN_TERRAFORM: case PROD_AUTO_MAX_TERRAFORM: case PROD_TERRAFORM:
        deliver_terraforming(planet, (uint16_t)count);
        delivered = true;
        break;
      case PROD_GENESIS:
        rebuild_planet(planet);
        delivered = true;
        break;
      default:
        if (item >= PROD_SCANNER_FIRST && item <= PROD_BEST_SCANNER) deliver_scanner(planet, (uint16_t)item);
        delivered = item >= PROD_AUTO_MINES && item <= PROD_BEST_SCANNER; /* alchemy is in the stock already */
        break;
    }
  }
  FRAME_LEAVE();
  return delivered;
}

/* add_new_ships: put new ships of a design into a fleet and count them for the design.
 * Tag: 23:0x1bc6 FUN_10b0_1bc6, FAR CDECL (player, fleet: far, design, count); no result. */
DECOMP(23, 0x1bc6, add_new_ships, FAR_CDECL)
void add_new_ships(uint16_t player, uint32_t fleet, uint16_t design, int16_t count)
{
  FAR_AT(struct Fleet, fleet)->ship_count[design] = (uint16_t)(FAR_AT(struct Fleet, fleet)->ship_count[design] + count);
  struct ShipDesign *record = ship_design(player, design);
  record->total_remaining += (uint32_t)(int32_t)count;
  record->total_built += (uint32_t)(int32_t)count;
}

/* ---- Landings and gifts ----------------------------------------------------------------------------------------------------------------- */

/* run_random_events: the four kinds of events that chance can bring in a year.
 * Tag: 23:0x1c1a FUN_10b0_1c1a, FAR CDECL (no arguments); no result. It has no frame. */
DECOMP(23, 0x1c1a, run_random_events, FAR_CDECL)
void run_random_events(void)
{
  CALL(strike_with_comet);
  CALL(change_climate);
  CALL(find_minerals);
  CALL(send_mystery_trader);
}

static uint16_t giver_kind(const struct ForeignTransfer *gift) { return gift->kinds & 0xf; }
static uint16_t taker_kind(const struct ForeignTransfer *gift) { return gift->kinds >> 4; }

/* Tell both players what came of a gift of `amount`. `kind` is the index of the cargo.
 * The texts for colonists are used for the last kind, which is fuel, and not for the colonists (a slip of the original). */
static void report_gift(const struct ForeignTransfer *gift, uint16_t giver_owner, uint16_t taker_owner, uint16_t kind, int32_t amount, int32_t got)
{
  /* each with its form for colonists behind it, and NOTHING_CAME further on the forms for a complete loss */
  enum { GIVEN = 66, RECEIVED = 68, GIVEN_LESS = 70, RECEIVED_LESS = 72, NOTHING_CAME = 4, COLONIST_TEXT = CARGO_FUEL };
  const uint16_t colonists = kind == COLONIST_TEXT, nothing = got == 0 ? NOTHING_CAME : 0;
  const uint16_t giver = (uint16_t)(gift->from | (giver_kind(gift) == OBJECT_FLEET ? IS_FLEET : 0));
  const uint16_t taker = (uint16_t)(gift->to | (taker_kind(gift) == OBJECT_FLEET ? IS_FLEET : 0));
  if (got == amount) {
    CALL(add_message, giver_owner, (uint16_t)(GIVEN + colonists), giver, giver, ARG32(amount), kind, taker, 0, 0);
    CALL(add_message, taker_owner, (uint16_t)(RECEIVED + colonists), taker, taker, ARG32(amount), kind, giver, 0, 0);
    return;
  }
  CALL(add_message, giver_owner, (uint16_t)(GIVEN_LESS + colonists + nothing), giver, giver, ARG32(amount), kind, taker, ARG32(got));
  if (got == 0) CALL(add_message, taker_owner, (uint16_t)(RECEIVED_LESS + colonists + nothing), taker, taker, ARG32(amount), kind, giver, 0, 0);
  else CALL(add_message, taker_owner, (uint16_t)(RECEIVED_LESS + colonists), taker, taker, ARG32(got), kind, giver, ARG32(amount));
}

/* deliver_gifts: the cargo that players gave to fleets and planets of others arrives (g_foreign_transfers).
 * Tag: 23:0x1c2c FUN_10b0_1c2c, FAR CDECL (no arguments); no result. */
DECOMP(23, 0x1c2c, deliver_gifts, FAR_CDECL)
void deliver_gifts(void)
{
  enum { FRAME = 290, TAKER_AT = -150, CARGO_KINDS = 5, FLEET_OWNER_SHIFT = 9, FLEET_OWNER_MASK = 15 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t end = (uint16_t)(FP_OFF(g_foreign_transfers) + (uint16_t)(g_foreign_transfer_count * sizeof(struct ForeignTransfer)));
  for (uint16_t at = FP_OFF(g_foreign_transfers); at < end; at = (uint16_t)(at + sizeof(struct ForeignTransfer))) {
    const struct ForeignTransfer *gift = FAR_REC(struct ForeignTransfer, FP_SEG(g_foreign_transfers), at);
    if (CALL16(object_record_io, taker_kind(gift), gift->to, bp_near(TAKER_AT)) == 0) continue;
    uint16_t giver_owner = gift->from >> FLEET_OWNER_SHIFT & FLEET_OWNER_MASK;
    if (giver_kind(gift) == OBJECT_PLANET) giver_owner = planet_at(CALL(planet_by_id, gift->from))->owner;
    for (uint16_t kind = 0; kind < CARGO_KINDS; kind++) {
      int32_t amount = gift->amount[kind];
      if (amount == 0) continue;
      int32_t got = (int32_t)CALL(change_cargo, taker_kind(gift), gift->to, kind, ARG32(amount), 0);
      report_gift(gift, giver_owner, BP_LOCAL(struct Fleet, TAKER_AT).owner, kind, amount, got); /* a planet has its owner at the same place */
    }
  }
  FRAME_LEAVE();
}

/* Everything that comes down on one planet in a year. */
struct Invasion {
  uint16_t planet, defender;                          /* the planet's id and its owner before the landing */
  int32_t landed[MAX_PLAYERS], strength[MAX_PLAYERS]; /* the colonists of each player, and what they are worth after the defenses */
  int32_t total_strength, defense;
  int32_t best, second;                               /* the strengths of the two strongest */
  uint16_t winner, sides;
  bool tie;
};
enum { INVADED_AT = -240, LEAKS_AT = -182 }; /* the locals of resolve_landings: the planet's record and the part that gets through its defenses */
static struct Planet *invaded(void) { return &BP_LOCAL(struct Planet, INVADED_AT); }
static float defense_leaks(void) { return BP_LOCAL(FloatUA, LEAKS_AT); }

/* Let the colonists of one landing down. */
static void land(struct Invasion *invasion, const struct Landing *landing)
{
  enum { NOT_COLONIZED = 2, CANNOT_LIVE_THERE = 87, KILLED_BY_STARBASE = 88, WAR_MONGER = 165, NOT_FIGHTING = 0, OTHERS = 110 };
  const uint16_t trait = primary_trait(landing->owner), planet = invaded()->id;
  const bool owned = invaded()->owner != OWNER_NONE, may_settle = (landing->flags & LANDING_MAY_SETTLE) != 0;
  if (trait == PRIMARY_TRAIT_ALTERNATE_REALITY && (!may_settle || owned)) {
    CALL(add_message_two_values, landing->owner, CANNOT_LIVE_THERE, planet, planet, 0);
  } else if (!owned && !may_settle) {
    CALL(add_message, landing->owner, NOT_COLONIZED, planet, ARG32(landing->colonists), planet, 0, 0, 0, 0);
  } else if (owned && (invaded()->flags & PLANET_FLAG_HAS_STARBASE) != 0) {
    CALL(add_message_two_values, landing->owner, KILLED_BY_STARBASE, planet, planet, 0);
  } else {
    int32_t percent = trait == PRIMARY_TRAIT_WAR_MONGER ? WAR_MONGER : trait == PRIMARY_TRAIT_ALTERNATE_REALITY ? NOT_FIGHTING : OTHERS;
    int32_t strength = idiv32(mul32(landing->colonists, percent), PERCENT);
    strength = fp80_to_i32_ftol(fp80_mul(fp80_from_i32(strength), fp80_from_f32(defense_leaks())));
    invasion->landed[landing->owner] = add32(invasion->landed[landing->owner], landing->colonists);
    invasion->strength[landing->owner] = add32(invasion->strength[landing->owner], strength);
    invasion->total_strength = add32(invasion->total_strength, strength);
  }
}

/* The attack fails: the defender and everybody who took part hear about it. */
static void report_repelled(const struct Invasion *invasion)
{
  enum { MASSACRED = 0, MASSACRED_AFTER_DEFENSES = 1, REPELLED = 3, REPELLED_WITH_DEFENSES = 4 };
  const uint16_t planet = invaded()->id, owner = invaded()->owner;
  for (uint16_t player = 0; player < MAX_PLAYERS; player++) {
    const uint32_t landed = (uint32_t)invasion->landed[player];
    if (landed == 0) continue;
    if (defense_leaks() == 1.0f) {
      CALL(add_message, player, MASSACRED, planet, ARG32(landed), planet, owner | AS_PLURAL, 0, 0, 0);
      CALL(add_message, owner, REPELLED, planet, planet, ARG32(landed), player | AS_PLURAL, 0, 0, 0);
    } else {
      Fp80 stopped = fp80_sub(fp80_from_i32(1), fp80_from_f32(defense_leaks()));
      uint16_t shot = (uint16_t)fp80_to_i32_ftol(fp80_mul(stopped, ds_f64(DS_F64_TEN_THOUSAND)));
      CALL(add_message, player, MASSACRED_AFTER_DEFENSES, planet, ARG32(landed), planet, shot, owner | AS_PLURAL, 0, 0);
      CALL(add_message, owner, REPELLED_WITH_DEFENSES, planet, planet, ARG32(landed), player | AS_PLURAL, 0, 0, 0);
    }
  }
}

/* Whether the owner of the planet keeps it. If not, the planet is given up. */
static bool defend(struct Invasion *invasion)
{
  enum { INNER_STRENGTH = 200, OTHERS = 100 };
  int32_ua *colonists = (int32_ua *)&invaded()->surface_cargo[CARGO_COLONISTS];
  int32_t percent = primary_trait(invaded()->owner) == PRIMARY_TRAIT_INNER_STRENGTH ? INNER_STRENGTH : OTHERS;
  invasion->defense = idiv32(mul32(*colonists, percent), PERCENT);
  if (invasion->defense > invasion->total_strength) {
    report_repelled(invasion);
    *colonists = sub32(*colonists, idiv32(mul32(*colonists, invasion->total_strength), invasion->defense));
    return true;
  }
  CALL(abandon_planet, ARG32(bp_far(INVADED_AT)));
  return false;
}

static void find_winner(struct Invasion *invasion)
{
  invasion->best = -1;
  for (int16_t player = 0; player < (int16_t)g_player_count; player++) {
    if (invasion->landed[player] == 0) continue;
    int32_t strength = invasion->strength[player];
    invasion->sides++;
    if (strength < invasion->best) continue;
    invasion->tie = strength == invasion->best;
    if (invasion->tie) continue;
    invasion->second = invasion->best;
    invasion->best = strength;
    invasion->winner = (uint16_t)player;
  }
}

/* Nobody wins: all troops are dead and the planet is free. */
static void report_tie(const struct Invasion *invasion)
{
  enum { ALL_KILLED = 5, NOBODY_SURVIVED = 6 };
  const uint16_t planet = invaded()->id;
  for (int16_t player = 0; player < (int16_t)g_player_count; player++)
    if (invasion->landed[player] != 0) CALL(add_message_two_values, (uint16_t)player, NOBODY_SURVIVED, planet, invasion->sides, planet);
  if (invasion->defender == OWNER_NONE) return;
  CALL(add_message_two_values, invasion->defender, ALL_KILLED, planet, invasion->sides, planet);
  invaded()->owner = OWNER_NONE;
}

/* The planet had an owner, and one of the attackers takes it. The winner can learn from the technology he finds. */
static void report_conquest(const struct Invasion *invasion)
{
  enum { OVERRUN = 7, CONQUERED = 12, LANDED_IN_VAIN = 13, LEARNED_ON_PLANET = 239, NO_PLACE = 0xffff, PART_KINDS = 13 };
  const uint16_t planet = invaded()->id, winner = invasion->winner;
  for (uint16_t player = 0; player < MAX_PLAYERS; player++) {
    if (invasion->landed[player] == 0) continue;
    if (player == winner) CALL(add_message_two_values, player, CONQUERED, planet, invasion->defender | AS_NAME, planet);
    else CALL(add_message_two_values, player, LANDED_IN_VAIN, planet, planet, 0);
  }
  CALL(add_message, invasion->defender, OVERRUN, planet, winner | AS_PLURAL, planet, ARG32(invasion->landed[winner]), 0, 0, 0);
  memset(g_loot_part_chances, 0, PART_KINDS);
  memcpy(g_loot_tech_levels, player_row(invasion->defender)->tech_levels, TECH_FIELD_COUNT);
  CALL(learn_from_wreckage, winner, NO_PLACE, planet, LEARNED_ON_PLANET, 0);
  invaded()->owner = OWNER_NONE;
}

/* The planet was free: one player settles there, perhaps against others who came at the same time. */
static void report_settlement(const struct Invasion *invasion)
{
  enum { WON_RACE = 8, LOST_RACE = 9, SETTLED = 10, SETTLED_IN_ORBIT = 11 };
  const uint16_t planet = invaded()->id, winner = invasion->winner;
  if ((int16_t)invasion->sides <= 1) {
    uint16_t message = primary_trait(winner) == PRIMARY_TRAIT_ALTERNATE_REALITY ? SETTLED_IN_ORBIT : SETTLED;
    CALL(add_message_two_values, winner, message, planet, planet, 0);
    return;
  }
  for (uint16_t player = 0; player < MAX_PLAYERS; player++) {
    if (invasion->landed[player] == 0) continue;
    if (player == winner) CALL(add_message_two_values, player, WON_RACE, planet, invasion->sides, planet);
    else CALL(add_message, player, LOST_RACE, planet, invasion->sides, planet, winner | AS_PLURAL_START, 0, 0, 0, 0);
  }
}

/* A new colony gets the default production of its owner, without the items that his race cannot use. */
static void set_default_queue(uint16_t owner)
{
  enum { ITEM_MASK = 0x3f, QUANTITY_SHIFT = 6, LEFTOVER_ONLY = 1, FLAGS_AT = 0, COUNT_AT = 1, ITEMS_AT = 2, FOR_QUEUES = 4 };
  const uint8_t *zip = player_row(owner)->zip_production;
  const uint16_t count = zip[COUNT_AT];
  struct Planet *planet = invaded();
  set_bits((uint32_ua *)&planet->installations_2, PLANET_LEFTOVER_RESEARCH_ONLY, (zip[FLAGS_AT] & LEFTOVER_ONLY) != 0 ? PLANET_LEFTOVER_RESEARCH_ONLY : 0);
  if (count == 0) return;
  planet->queue = CALL(typed_array_alloc, FOR_QUEUES, count, 0);
  const uint16_t trait = primary_trait(owner);
  uint16_t used = 0;
  for (uint16_t n = 0; n < count; n++) {
    uint16_t order = ((const uint16_ua *)(zip + ITEMS_AT))[n], item = order & ITEM_MASK;
    if (trait == PRIMARY_TRAIT_ALTERNATE_REALITY && item <= PROD_AUTO_DEFENSES) continue;
    if (trait == PRIMARY_TRAIT_CLAIM_ADJUSTER && (item == PROD_AUTO_MIN_TERRAFORM || item == PROD_AUTO_MAX_TERRAFORM)) continue;
    PROD_QUEUE_ENTRY(planet->queue, used) = prod_entry(item, order >> QUANTITY_SHIFT, PROD_CLASS_PLANET);
    used++;
  }
  FAR_AT(struct ProdQueueHdr, planet->queue)->count = (uint8_t)used;
  planet_at(CALL(planet_by_id, planet->id))->queue = planet->queue;
}

/* The colonists of the winner that are still alive after the fights with the defender and then with the second strongest. */
static int32_t survivors_of(const struct Invasion *invasion)
{
  int32_t left = invasion->landed[invasion->winner];
  if (invasion->total_strength != 0 && invasion->best != 0) {
    int32_t strength = idiv32(mul32(sub32(invasion->total_strength, invasion->defense), invasion->best), invasion->total_strength);
    left = idiv32(mul32(left, strength), invasion->best);
  }
  if (invasion->second > 0) left = idiv32(mul32(sub32(invasion->best, invasion->second), left), invasion->best);
  return left < 1 ? 1 : left;
}

static void take_planet(const struct Invasion *invasion)
{
  const uint16_t winner = invasion->winner;
  if (invasion->tie) {
    report_tie(invasion);
    return;
  }
  if (invasion->defender != OWNER_NONE) report_conquest(invasion);
  else report_settlement(invasion);
  set_default_queue(winner);
  struct Planet *planet = invaded();
  planet->owner = winner;
  if (primary_trait(winner) == PRIMARY_TRAIT_ALTERNATE_REALITY) { /* the colony lives in a starbase of the first design */
    planet->flags |= PLANET_FLAG_HAS_STARBASE;
    planet->starbase_low &= (uint16_t)~PLANET_STARBASE_DESIGN_MASK;
    starbase_design(winner, 0)->total_remaining++;
    starbase_design(winner, 0)->total_built++;
  }
  planet->surface_cargo[CARGO_COLONISTS] = (uint32_t)survivors_of(invasion);
}

/* The first colony of a planet finds what is hidden there: resources for one field of research. */
static void find_artifact(void)
{
  enum { ARTIFACT_FOUND = 94, A_PLACE_ITSELF = 0xfffe, LEAST = 100, SPREAD = 301, SMALL_COLONY = 10 };
  struct Planet *planet = invaded();
  if (planet->owner == OWNER_NONE || (planet->installations_2 & HAS_ARTIFACT) == 0) return;
  planet->installations_2 &= ~(uint32_t)HAS_ARTIFACT;
  if ((g_game_flags & GAME_NO_RANDOM_EVENTS) != 0) return;
  const uint16_t field = roll(TECH_FIELD_COUNT);
  int16_t resources = (int16_t)(roll(SPREAD) + LEAST);
  const int32_t colonists = (int32_t)planet->surface_cargo[CARGO_COLONISTS];
  if (colonists < SMALL_COLONY) resources = (int16_t)((int16_t)(colonists * resources) / SMALL_COLONY);
  CALL(add_message, planet->owner, ARTIFACT_FOUND, A_PLACE_ITSELF, planet->id, field, (uint16_t)resources, 0, 0, 0, 0);
  player_row(planet->owner)->tech_progress[field] += (uint32_t)(int32_t)resources;
}

/* resolve_landings: the colonists that fleets dropped fight for the planets or settle there (g_landings).
 * Tag: 23:0x1e82 FUN_10b0_1e82, FAR CDECL (no arguments); no result.
 * All landings on a planet are taken together. Two attackers of the same strength kill each other, whoever else has come. */
DECOMP(23, 0x1e82, resolve_landings, FAR_CDECL)
void resolve_landings(void)
{
  enum { FRAME = 256, DONE = 0xffff, WRITE = 0xffff };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t segment = FP_SEG(g_landings), end = (uint16_t)(FP_OFF(g_landings) + (uint16_t)(g_landing_count * sizeof(struct Landing)));
  for (uint16_t first = FP_OFF(g_landings); first < end; first = (uint16_t)(first + sizeof(struct Landing))) {
    const struct Landing *landing = FAR_REC(struct Landing, segment, first);
    if (landing->planet == DONE || landing->colonists == 0) continue;
    struct Invasion invasion = {.planet = landing->planet};
    CALL(planet_record_io, invasion.planet, bp_near(INVADED_AT));
    invasion.defender = invaded()->owner;
    CALL(planet_defense_leaks, ARG32(bp_far(INVADED_AT)), bp_near(LEAKS_AT), 0);
    /* the defenses stop only three quarters of the troops that they stop of the bombs */
    Fp80 leaks = fp80_from_f32(defense_leaks()), stopped = fp80_sub(fp80_from_i32(1), leaks);
    BP_LOCAL(FloatUA, LEAKS_AT) = fp80_to_f32(fp80_add(fp80_mul(stopped, fp80_from_f32(NEAR_AT(FloatUA, DS_F32_QUARTER))), leaks));
    for (uint16_t at = first; at < end; at = (uint16_t)(at + sizeof(struct Landing))) {
      struct Landing *next = FAR_REC(struct Landing, segment, at);
      if (next->planet != invasion.planet) continue;
      land(&invasion, next);
      next->planet = DONE;
    }
    if (invaded()->owner == OWNER_NONE || !defend(&invasion)) {
      find_winner(&invasion);
      if (invasion.best < 0) continue; /* nobody is alive */
      take_planet(&invasion);
    }
    find_artifact();
    CALL(planet_record_io, WRITE, bp_near(INVADED_AT));
  }
  g_landing_count = 0;
  FRAME_LEAVE();
}

/* ---- Repairs ---------------------------------------------------------------------------------------------------------------------------- */

static bool has_dock(const struct Planet *planet)
{
  enum { HULL_DOCK = 0x34 };
  uint16_t hull = starbase_design(planet->owner, planet->starbase_low & PLANET_STARBASE_DESIGN_MASK)->hull;
  return *FAR_AT(uint16_ua, CALL(kind4000_400_record, hull) + HULL_DOCK) != 0;
}

/* The repair of a fleet in a year without its own repair ships, in units of 0.2 percent. */
static uint16_t repair_rate(const struct Fleet *fleet)
{
  enum { FLEET_STANDS_STILL = 32, MOVING = 5, IN_SPACE = 10, AT_PLANET = 15, AT_OWN_PLANET = 25, AT_STARBASE = 40, AT_DOCK = 100 };
  if ((fleet->flags & FLEET_STANDS_STILL) == 0) return MOVING;
  if (fleet->planet_id == FLEET_IN_DEEP_SPACE) return IN_SPACE;
  const struct Planet *planet = planet_at(CALL(planet_by_id, fleet->planet_id));
  if (planet->owner != fleet->owner) return AT_PLANET;
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) == 0 || (planet->driver_target & STARBASE_NOT_REPAIRED) != 0) return AT_OWN_PLANET;
  return has_dock(planet) ? AT_DOCK : AT_STARBASE;
}

/* What the best fuel transport of a fleet adds to its repair. */
static uint16_t repair_ship_bonus(const struct Fleet *fleet)
{
  enum { FUEL_TRANSPORT = 25, SUPER_FUEL_TRANSPORT = 26, SMALL_BONUS = 25, GREAT_BONUS = 50 };
  uint16_t bonus = 0;
  for (uint16_t design = 0; design < FLEET_DESIGN_SLOTS; design++) {
    if (fleet->ship_count[design] == 0) continue;
    uint16_t hull = ship_design(fleet->owner, design)->hull;
    if (hull == SUPER_FUEL_TRANSPORT) bonus = GREAT_BONUS;
    else if (hull == FUEL_TRANSPORT && bonus == 0) bonus = SMALL_BONUS;
  }
  return bonus;
}

static void repair_fleet(struct Fleet *fleet)
{
  bool damaged = false;
  for (uint16_t design = 0; design < FLEET_DESIGN_SLOTS; design++) damaged = damaged || fleet->damage[design] != 0;
  if (!damaged) return;
  uint16_t rate = repair_rate(fleet);
  if (primary_trait(fleet->owner) == PRIMARY_TRAIT_INNER_STRENGTH) rate = (uint16_t)(rate * 2);
  rate = (uint16_t)(rate + repair_ship_bonus(fleet));
  for (uint16_t design = 0; design < FLEET_DESIGN_SLOTS; design++) {
    uint16_t damage = fleet->damage[design];
    if (damage != 0) fleet->damage[design] = damage >> FLEET_DAMAGE_SHIFT <= rate ? 0 : (uint16_t)(damage - (rate << FLEET_DAMAGE_SHIFT));
  }
}

/* repair_ships_and_starbases: the damage that is repaired in a year.
 * Tag: 23:0x28de FUN_10b0_28de, FAR CDECL (no arguments); no result.
 * A fleet that a minefield has hit in this year is not repaired. */
DECOMP(23, 0x28de, repair_ships_and_starbases, FAR_CDECL)
void repair_ships_and_starbases(void)
{
  enum { FRAME = 26, FLEET_HIT_MINES = 64, STARBASE_DAMAGE_SHIFT = 4, STARBASE_RATE = 50, STARBASE_RATE_INNER_STRENGTH = 75 };
  FRAME_ENTER_REGS(FRAME, 1);
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((fleet->flags & (FLEET_FLAG_EMPTY | FLEET_HIT_MINES)) == 0) repair_fleet(fleet);
  }
  const uint16_t end = planets_end();
  for (uint32_t at = planet_number(0); FP_OFF(at) < end; at = next_planet(at)) {
    struct Planet *planet = planet_at(at);
    if ((planet->flags & PLANET_FLAG_HAS_STARBASE) == 0 || (planet->driver_target & STARBASE_NOT_REPAIRED) != 0) continue;
    uint16_t rate = primary_trait(planet->owner) == PRIMARY_TRAIT_INNER_STRENGTH ? STARBASE_RATE_INNER_STRENGTH : STARBASE_RATE;
    uint16_t damage = planet->starbase_low >> STARBASE_DAMAGE_SHIFT;
    damage = damage < rate ? 0 : (uint16_t)(damage - rate);
    planet->starbase_low = (uint16_t)(damage << STARBASE_DAMAGE_SHIFT | (planet->starbase_low & PLANET_STARBASE_DESIGN_MASK));
  }
  FRAME_LEAVE();
}

/* ---- Terraforming without production ---------------------------------------------------------------------------------------------------- */

/* Now and then the lasting environment of a planet comes one point nearer to what its owner likes. Small colonies do it less often. */
static void improve_original_environment(uint32_t planet)
{
  enum { IMPROVED = 348, IMMUNE = -1, ONE_IN = 10, LARGE_COLONY = 1000 };
  struct Planet *p = planet_at(planet);
  const uint16_t axis = roll(ENVIRONMENT_AXES);
  const int8_t ideal = player_row(p->owner)->env_center[axis];
  const int32_t colonists = (int32_t)p->surface_cargo[CARGO_COLONISTS];
  if (ideal == IMMUNE || ideal == (int8_t)p->env_original[axis] || roll(ONE_IN) != 0) return;
  if (colonists < LARGE_COLONY && (int16_t)colonists <= (int16_t)roll(LARGE_COLONY)) return;
  p->env_original[axis] = (uint8_t)(p->env_original[axis] + (ideal < (int8_t)p->env_original[axis] ? -1 : 1));
  tell_owner(planet, IMPROVED, axis);
}

/* terraform_for_claim_adjusters: the planets of the race 'Claim Adjuster' become as good as its technology allows, at no cost.
 * Tag: 23:0x2ba4 FUN_10b0_2ba4, FAR CDECL (no arguments); no result. */
DECOMP(23, 0x2ba4, terraform_for_claim_adjusters, FAR_CDECL)
void terraform_for_claim_adjusters(void)
{
  enum { FRAME = 62, BETTER_AT = -42, OTHER_AT = -48, STEPS_AT = -54, NO_CHANGE = 0xffff, TERRAFORMED_TO = 342 };
  FRAME_ENTER_REGS(FRAME, 1);
  bool adjuster[MAX_PLAYERS] = {false}, any = false;
  for (int16_t player = 0; player < (int16_t)g_player_count; player++) {
    adjuster[player] = primary_trait((uint16_t)player) == PRIMARY_TRAIT_CLAIM_ADJUSTER;
    any = any || adjuster[player];
  }
  const uint16_t end = any ? planets_end() : 0;
  for (uint32_t planet = planet_number(0); FP_OFF(planet) < end; planet = next_planet(planet)) {
    struct Planet *p = planet_at(planet);
    if (p->owner == OWNER_NONE || !adjuster[p->owner]) continue;
    improve_original_environment(planet);
    if (CALL16(terraform_limits, ARG32(planet), bp_near(BETTER_AT), bp_near(OTHER_AT), bp_near(STEPS_AT), 1) == 0) continue;
    const uint16_ua *better = &BP_LOCAL(uint16_ua, BETTER_AT), *other = &BP_LOCAL(uint16_ua, OTHER_AT);
    for (uint16_t axis = 0; axis < ENVIRONMENT_AXES; axis++) {
      if (better[axis] != NO_CHANGE) p->env_current[axis] = (uint8_t)better[axis];
      else if (other[axis] != NO_CHANGE) p->env_current[axis] = (uint8_t)other[axis];
    }
    tell_owner(planet, TERRAFORMED_TO, (uint16_t)value_to_owner(planet));
  }
  FRAME_LEAVE();
}

/* One fleet with orbital adjusters improves a planet of a friend, or spoils one of somebody else that has no starbase. */
static void adjust_planet(const struct Fleet *fleet, uint32_t planet, int32_t adjusters)
{
  /* each with a form behind it for "the value cannot be changed any more" */
  enum { IMPROVED = 300, DEGRADED = 346 };
  struct Planet *p = planet_at(planet);
  const bool own = p->owner == fleet->owner, friendly = own || player_row(fleet->owner)->relations[p->owner] == RELATION_FRIEND;
  if (!friendly && (p->flags & PLANET_FLAG_HAS_STARBASE) != 0) return;
  const int16_t before = value_to_owner(planet);
  for (; adjusters > 0; adjusters--) {
    int16_t axis = CALLS(best_adjuster_axis, ARG32(planet), fleet->owner, friendly);
    if (axis == 0) break;
    shift_environment(&p->env_current[axis_number(axis)], axis_step(axis));
  }
  const int16_t after = value_to_owner(planet);
  const uint16_t message = friendly ? IMPROVED : DEGRADED;
  CALL(add_message, fleet->owner, (uint16_t)(message + (after == before)), fleet->id | IS_FLEET, fleet->id, p->id, (uint16_t)before, (uint16_t)after, 0, 0, 0);
  if (!own && after != before) CALL(add_message, p->owner, message, p->id, fleet->id, p->id, (uint16_t)before, (uint16_t)after, 0, 0, 0);
}

/* terraform_from_orbit: the fleets with orbital adjusters change the planets below them.
 * Tag: 23:0x2dc0 FUN_10b0_2dc0, FAR CDECL (no arguments); no result.
 * The planet's id is used as its place in the table of planets, which is right only on the host. */
DECOMP(23, 0x2dc0, terraform_from_orbit, FAR_CDECL)
void terraform_from_orbit(void)
{
  enum { FRAME = 32 };
  FRAME_ENTER_REGS(FRAME, 1);
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0 || fleet->planet_id == FLEET_IN_DEEP_SPACE) continue;
    const uint32_t planet = planet_number(fleet->planet_id);
    if (planet_at(planet)->owner == OWNER_NONE) continue;
    int32_t adjusters = (int32_t)CALL(fleet_orbital_adjusters, ARG32(at));
    if (adjusters > 0) adjust_planet(fleet, planet, adjusters);
  }
  FRAME_LEAVE();
}

/* ---- Colonies --------------------------------------------------------------------------------------------------------------------------- */

/* add_landing: a fleet with the order to colonize drops its colonists on a planet; they land when all fleets have done their orders.
 * Tag: 23:0x2fda FUN_10b0_2fda, FAR CDECL (fleet: far, planet: far, colonists: long); AX = 0 when the list is full. Otherwise it is not 0: 1
 * for no colonists, else the low word of their number (so 65536 of them look like a full list). */
DECOMP(23, 0x2fda, add_landing, FAR_CDECL)
uint16_t add_landing(uint32_t fleet_at, uint32_t planet, int32_t colonists)
{
  enum { MOST_LANDINGS = 1000 };
  if (colonists <= 0) return 1;
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  struct Landing *landing = FAR_AT(struct Landing, g_landings);
  int16_t n = 0;
  while (n < (int16_t)g_landing_count && (landing->fleet != fleet->id || landing->planet != planet_at(planet)->id)) n++, landing++;
  if (n == (int16_t)g_landing_count) {
    if (n >= MOST_LANDINGS) return 0;
    landing->fleet = fleet->id;
    landing->owner = fleet->owner;
    landing->planet = planet_at(planet)->id;
    landing->colonists = 0;
    landing->flags |= LANDING_MAY_SETTLE;
    g_landing_count++;
  }
  landing->colonists = add32(landing->colonists, colonists);
  return (uint16_t)colonists;
}

/* change_populations: the colonies grow or shrink, and planets without colonists are given up.
 * Tag: 23:0x3086 FUN_10b0_3086, FAR CDECL (no arguments); no result.
 * Whether an empty colony "died off" or "jumped ship" depends on the last change that was counted, which can be that of an earlier planet (or
 * nothing at all: the local is not set before the first one). */
DECOMP(23, 0x3086, change_populations, FAR_CDECL)
void change_populations(void)
{
  enum { FRAME = 16, CHANGE_AT = -12, DIED_OFF = 35, DECREASED = 37, OVERCROWDED = 38, JUMPED_SHIP = 64 /* the forms for a starbase colony: + 1 */ };
  FRAME_ENTER(FRAME);
  int32_ua *change = &BP_LOCAL(int32_ua, CHANGE_AT);
  const uint16_t end = planets_end();
  for (uint32_t planet = planet_number(0); FP_OFF(planet) < end; planet = next_planet(planet)) {
    const struct Planet *p = planet_at(planet);
    if (p->owner != OWNER_NONE && p->surface_cargo[CARGO_COLONISTS] != 0) {
      *change = (int32_t)CALL(planet_population_change, ARG32(planet), 1);
      const int32_t left = (int32_t)p->surface_cargo[CARGO_COLONISTS];
      if (*change < 0 && left > 0) {
        if (value_to_owner(planet) < 0) CALL(add_message, p->owner, DECREASED, p->id, p->id, ARG32(sub32(left, *change)), ARG32(left), 0, 0);
        else CALL(add_message, p->owner, OVERCROWDED, p->id, p->id, ARG32(sub32(0, *change)), 0, 0, 0, 0);
      }
    }
    if (p->owner != OWNER_NONE && p->surface_cargo[CARGO_COLONISTS] == 0) {
      uint16_t in_orbit = primary_trait(p->owner) == PRIMARY_TRAIT_ALTERNATE_REALITY;
      tell_owner(planet, (uint16_t)((*change < 0 ? DIED_OFF : JUMPED_SHIP) + in_orbit), 0);
      CALL(abandon_planet, ARG32(planet));
    }
    if (p->owner == OWNER_NONE) CALL(abandon_planet, ARG32(planet));
  }
  FRAME_LEAVE();
}

/* update_estimates: what other players will read about a planet: about how many colonists it has, and how strong its defenses are.
 * Tag: 23:0x31da FUN_10b0_31da, FAR CDECL (no arguments); no result.
 * The number (in units of 4) is changed by chance by up to an eighth. The defenses are given in 15 steps. */
DECOMP(23, 0x31da, update_estimates, FAR_CDECL)
void update_estimates(void)
{
  enum { FRAME = 16, LEAKS_AT = -12, MOST = 4090, DEFENSE_TOP = 104, DEFENSE_STEP = 6, DEFENSE_STEPS = 15, DEFENSE_SHIFT = 12 };
  FRAME_ENTER(FRAME);
  const uint16_t end = planets_end();
  for (uint32_t at = planet_number(0); FP_OFF(at) < end; at = next_planet(at)) {
    struct Planet *planet = planet_at(at);
    const int32_t colonists = (int32_t)planet->surface_cargo[CARGO_COLONISTS];
    if (colonists == 0) {
      planet->population_estimate_maybe = 0;
      continue;
    }
    int32_t estimate = 0;
    if (primary_trait(planet->owner) != PRIMARY_TRAIT_ALTERNATE_REALITY) {
      int32_t error = sub32((int16_t)roll((uint16_t)(colonists >> 2)), colonists >> 3);
      estimate = add32(colonists, error) >> 2;
      if (estimate > MOST) estimate = MOST;
      if (estimate < 1) estimate = 1;
    }
    int32_t defense = 0;
    set_bits16((uint16_ua *)&planet->population_estimate_maybe, POPULATION_ESTIMATE_MASK, (uint16_t)estimate);
    if (defenses_of(planet) != 0) {
      CALL(planet_defense_leaks, ARG32(at), bp_near(LEAKS_AT), 0);
      Fp80 percent = fp80_add(fp80_mul(fp80_from_f32(BP_LOCAL(FloatUA, LEAKS_AT)), ds_f64(DS_F64_HUNDRED)), ds_f64(DS_F64_HALF));
      defense = idiv32(sub32(DEFENSE_TOP, fp80_to_i32_ftol(percent)), DEFENSE_STEP);
      if (defense < 1) defense = 1;
      if (defense > DEFENSE_STEPS) defense = DEFENSE_STEPS;
    }
    set_bits16((uint16_ua *)&planet->population_estimate_maybe, (uint16_t)~POPULATION_ESTIMATE_MASK, (uint16_t)(defense << DEFENSE_SHIFT));
  }
  FRAME_LEAVE();
}

/* mine_minerals: the mines of all planets work for a year.
 * Tag: 23:0x3360 FUN_10b0_3360, FAR CDECL (no arguments); no result. */
DECOMP(23, 0x3360, mine_minerals, FAR_CDECL)
void mine_minerals(void)
{
  enum { FRAME = 20, OUTPUT_AT = -20, ITS_OWN = 0xffff, REALLY = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t end = planets_end();
  for (uint32_t planet = planet_number(0); FP_OFF(planet) < end; planet = next_planet(planet))
    CALL(planet_mineral_output, ARG32(planet), bp_near(OUTPUT_AT), ITS_OWN, ITS_OWN, REALLY);
  FRAME_LEAVE();
}

/* ---- The comet -------------------------------------------------------------------------------------------------------------------------- */

/* The comet kills colonists of a planet with an owner: a quarter for the smallest one, 85 percent for the largest. */
static void kill_with_comet(struct Planet *planet, int16_t size)
{
  enum { LEAST_PERCENT = 25, PERCENT_PER_SIZE = 20 };
  if (planet->owner == OWNER_NONE || primary_trait(planet->owner) == PRIMARY_TRAIT_ALTERNATE_REALITY) return;
  int32_t colonists = (int32_t)planet->surface_cargo[CARGO_COLONISTS];
  planet->surface_cargo[CARGO_COLONISTS] = (uint32_t)add32(colonists, idiv32(mul32(colonists, size * PERCENT_PER_SIZE + LEAST_PERCENT), -PERCENT));
}

enum { HUGE_COMET = 3 }; /* the largest size of a comet, the smallest is 0; it changes size + 1 minerals and axes, at most three */

/* The minerals of the comet: a little of each, and much of `size + 1` kinds that chance picks. */
static void add_comet_minerals(struct Planet *planet, int16_t size, const uint16_t *kinds, int32_t *amounts)
{
  enum { MUCH = 17000, AT_LEAST = 3000, RICHER = 50, HUGE_RICHER = 15, MOST_CONCENTRATION = 200, SURFACE_SHIFT = 4 };
  for (int16_t n = 0; n <= size && n < MINERAL_COUNT; n++) {
    uint16_t kind = kinds[n];
    amounts[kind] += (int16_t)(roll(MUCH) + AT_LEAST);
    int16_t concentration = (int16_t)(planet->mineral_concentration_maybe[kind] + roll(RICHER) + RICHER);
    if (size == HUGE_COMET) concentration = (int16_t)(concentration + roll(HUGE_RICHER) + HUGE_RICHER);
    planet->mineral_concentration_maybe[kind] = (uint8_t)(concentration > MOST_CONCENTRATION ? MOST_CONCENTRATION : concentration);
  }
  for (uint16_t k = 0; k < MINERAL_COUNT; k++) planet->surface_cargo[k] += (uint32_t)(amounts[k] >> SURFACE_SHIFT);
}

/* The axes that change are always the first size + 1 ones, although the message names others (a slip of the original). */
static void change_comet_environment(struct Planet *planet, int16_t size)
{
  enum { STEP = 3 };
  for (int16_t axis = 0; axis <= size && axis < ENVIRONMENT_AXES; axis++) {
    int16_t step = (int16_t)(roll(STEP) + STEP);
    if (size == HUGE_COMET) step = (int16_t)(step + roll(STEP) + STEP);
    if (roll(2) != 0) step = (int16_t)-step;
    shift_environment(&planet->env_current[axis], step);
    shift_environment(&planet->env_original[axis], step);
  }
}

static void swap_numbers(uint16_t *a, uint16_t *b)
{
  uint16_t kept = *a;
  *a = *b;
  *b = kept;
}

/* strike_with_comet: in one year of twenty a comet falls on a planet. Colonies are safe for the first 20 years, empty planets for 10.
 * Tag: 23:0x33aa FUN_10b0_33aa, FAR CDECL (no arguments); no result. */
DECOMP(23, 0x33aa, strike_with_comet, FAR_CDECL)
void strike_with_comet(void)
{
  enum { FRAME = 44, ONE_YEAR_IN = 20, SIZES = 4, SMALL_COLONY = 50, COLONY_SAFE_TURNS = 20, SAFE_TURNS = 10, A_LITTLE = 250, AT_LEAST = 50,
         HIT_A_PLANET = 131, HIT_YOUR_PLANET = 135 /* + the size */ };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint32_t at = roll(ONE_YEAR_IN) != 0 ? 0 : planet_number(roll(g_planet_count));
  struct Planet *planet = at == 0 ? NULL : planet_at(at);
  const bool colony = planet != NULL && planet->owner != OWNER_NONE && (int32_t)planet->surface_cargo[CARGO_COLONISTS] > SMALL_COLONY;
  if (planet == NULL || g_current_turn < (colony ? COLONY_SAFE_TURNS : SAFE_TURNS)) {
    FRAME_LEAVE();
    return;
  }
  const int16_t size = (int16_t)roll(SIZES);
  uint16_t axes[ENVIRONMENT_AXES] = {0, 1, 2}, kinds[MINERAL_COUNT] = {0, 1, 2};
  int32_t amounts[MINERAL_COUNT];
  for (uint16_t n = 0; n < ENVIRONMENT_AXES; n++) swap_numbers(&axes[n], &axes[roll(ENVIRONMENT_AXES)]);
  for (uint16_t n = 0; n < MINERAL_COUNT; n++) amounts[n] = (int16_t)(roll(A_LITTLE) + AT_LEAST);
  for (uint16_t n = 0; n < MINERAL_COUNT - 1; n++) swap_numbers(&kinds[n], &kinds[n + roll((uint16_t)(MINERAL_COUNT - n))]);

  for (int16_t player = 0; player < (int16_t)g_player_count; player++) {
    bool his = planet->owner == (uint16_t)player && primary_trait((uint16_t)player) != PRIMARY_TRAIT_ALTERNATE_REALITY;
    CALL(add_message, (uint16_t)player, (uint16_t)((his ? HIT_YOUR_PLANET : HIT_A_PLANET) + size), planet->id, planet->id, axes[0], axes[1], axes[2], 0, 0, 0);
  }
  kill_with_comet(planet, size);
  add_comet_minerals(planet, size, kinds, amounts);
  change_comet_environment(planet, size);
  CALL(keep_automatic_production, ARG32(at));
  FRAME_LEAVE();
}

/* keep_automatic_production: a disaster ends all production of a planet but the automatic entries.
 * Tag: 23:0x36d6 FUN_10b0_36d6, FAR CDECL (planet: far); no result. A queue without entries left is freed. */
DECOMP(23, 0x36d6, keep_automatic_production, FAR_CDECL)
void keep_automatic_production(uint32_t planet)
{
  enum { FRAME = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (planet_at(planet)->queue != 0) {
    uint16_t kept = 0;
    for (uint16_t n = 0; n < queue_of(planet)->count; n++) {
      uint32_t entry = *queue_entry(planet, n);
      if (is_automatic(entry)) *queue_entry(planet, kept++) = entry;
    }
    if (kept > 0) {
      queue_of(planet)->count = (uint8_t)kept;
    } else {
      CALL(typed_array_free, ARG32(planet_at(planet)->queue));
      planet_at(planet)->queue = 0;
    }
  }
  FRAME_LEAVE();
}

/* ---- Other events ------------------------------------------------------------------------------------------------------------------------ */

/* change_climate: in one year of twenty an axis of the environment of a planet changes for ever. Colonies are safe for the first 20 years.
 * Tag: 23:0x3784 FUN_10b0_3784, FAR CDECL (no arguments); no result. */
DECOMP(23, 0x3784, change_climate, FAR_CDECL)
void change_climate(void)
{
  enum { FRAME = 6, ONE_YEAR_IN = 20, SMALL_COLONY = 50, COLONY_SAFE_TURNS = 20, STEP = 3, CLIMATE_CHANGED = 253 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (roll(ONE_YEAR_IN) == 0) {
    const uint32_t at = planet_number(roll(g_planet_count));
    struct Planet *planet = planet_at(at);
    const bool colony = planet->owner != OWNER_NONE && (int32_t)planet->surface_cargo[CARGO_COLONISTS] > SMALL_COLONY;
    if (!colony || g_current_turn >= COLONY_SAFE_TURNS) {
      const uint16_t axis = roll(ENVIRONMENT_AXES);
      if (planet->owner != OWNER_NONE) tell_owner(at, CLIMATE_CHANGED, axis);
      int16_t step = (int16_t)(roll(STEP) + STEP);
      if (step == STEP) step = (int16_t)(step + roll(STEP) + STEP);
      if (roll(2) != 0) step = (int16_t)-step;
      shift_environment(&planet->env_current[axis], step);
      shift_environment(&planet->env_original[axis], step);
      CALL(keep_automatic_production, ARG32(at));
    }
  }
  FRAME_LEAVE();
}

/* find_minerals: now and then (more often in a large universe) a deposit makes a planet richer in one mineral. Not in the first 10 years.
 * Tag: 23:0x3898 FUN_10b0_3898, FAR CDECL (no arguments); no result.
 * The owner gets his message even if the planet is so rich already that nothing changes. */
DECOMP(23, 0x3898, find_minerals, FAR_CDECL)
void find_minerals(void)
{
  enum { FRAME = 4, YEARS = 15 /* less one for each step of the size */, SAFE_TURNS = 10, RICH = 180, RICHER = 15, AT_LEAST = 5, DEPOSIT_FOUND = 254 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (roll((uint16_t)(YEARS - g_universe_size_index)) == 0) {
    const uint32_t at = planet_number(roll(g_planet_count));
    if (g_current_turn >= SAFE_TURNS) {
      struct Planet *planet = planet_at(at);
      const uint16_t kind = roll(MINERAL_COUNT);
      if (planet->owner != OWNER_NONE) CALL(add_message, planet->owner, DEPOSIT_FOUND, planet->id, planet->id, kind, 0, 0, 0, 0, 0);
      uint8_t *concentration = &planet->mineral_concentration_maybe[kind];
      if (*concentration < RICH) *concentration = (uint8_t)(*concentration + roll(RICHER) + AT_LEAST);
    }
  }
  FRAME_LEAVE();
}

/* ---- The mystery trader ------------------------------------------------------------------------------------------------------------------ */

/* The chance of a trader in this year is one in so many, 0 = none. Some years of each century are better, the other odd years have none. */
static uint16_t trader_odds(void)
{
  enum { CENTURY = 100, BEST_YEAR = 71, SECOND_YEAR = 33, CYCLE_MASK = 127, THIRD_YEAR = 49, BEST = 2, SECOND = 3, THIRD = 4, EVEN_YEAR = 7 };
  if (g_current_turn % CENTURY == BEST_YEAR) return BEST;
  if (g_current_turn % CENTURY == SECOND_YEAR) return SECOND;
  if ((g_current_turn & CYCLE_MASK) == THIRD_YEAR) return THIRD;
  return (g_current_turn & 1) != 0 ? 0 : EVEN_YEAR;
}

/* The trader flies from one edge of the universe to the opposite one, between random points of them. */
static void set_trader_course(struct MapObject *trader)
{
  enum { LOW_EDGE = 1020, HIGH_EDGE = 1380, ALONG = 361, SIZE_STEP = 400 };
  const uint16_t extent = (uint16_t)(g_universe_size_index * SIZE_STEP), high_edge = (uint16_t)(extent + HIGH_EDGE);
  uint16_t along[2];
  for (uint16_t end = 0; end < 2; end++) along[end] = (uint16_t)(roll((uint16_t)(extent + ALONG)) + LOW_EDGE);
  const bool upwards = roll(2) == 0;
  const uint16_t from_edge = upwards ? LOW_EDGE : high_edge, to_edge = upwards ? high_edge : LOW_EDGE;
  const bool edge_is_x = roll(2) != 0;
  trader->x = edge_is_x ? from_edge : along[0];
  trader->y = edge_is_x ? along[0] : from_edge;
  trader->trader_target_x = edge_is_x ? to_edge : along[1];
  trader->trader_target_y = edge_is_x ? along[1] : to_edge;
}

enum { TRADER_WARP_MASK = 15 }; /* MapObject.trader_motion */

/* What the trader has: one of 13 things, or research (0), more often if it is slow and early in the game. */
static uint16_t choose_trader_offer(uint16_t warp)
{
  enum { EARLY = 100, MIDDLE = 250, EARLY_CHANCE = 5, MIDDLE_CHANCE = 3, LATE_CHANCE = 2, SLOW = 9, FAST = 11, OF = 10, LAST_KIND_ODDS = 6, KINDS = 13 };
  enum { LAST_KIND = 1 << 12, RARE_A = 1 << 6, RARE_B = 1 << 7, RARE_C = 1 << 10, RARE_D = 1 << 11, B_FROM = 120, C_FROM = 150, D_FROM = 180 };
  int16_t chance = g_current_turn < EARLY ? EARLY_CHANCE : g_current_turn < MIDDLE ? MIDDLE_CHANCE : LATE_CHANCE;
  if (warp <= SLOW) chance++;
  else if (warp >= FAST) chance--;
  if ((int16_t)roll(OF) < chance) return roll(LAST_KIND_ODDS) == 0 ? LAST_KIND : 0;
  uint16_t offer = (uint16_t)(1 << roll(KINDS));
  if (offer != RARE_A && offer != RARE_B && offer != RARE_C && offer != RARE_D) return offer;
  offer = (uint16_t)(1 << roll(KINDS));
  const bool too_early = (offer == RARE_B && g_current_turn < B_FROM) || (offer == RARE_C && g_current_turn < C_FROM) ||
                         (offer == RARE_D && g_current_turn < D_FROM);
  return too_early && roll(2) != 0 ? 0 : offer;
}

/* send_mystery_trader: from turn 40 on a mystery trader may enter the universe, and everybody hears of it.
 * Tag: 23:0x3932 FUN_10b0_3932, FAR CDECL (no arguments); no result. */
DECOMP(23, 0x3932, send_mystery_trader, FAR_CDECL)
void send_mystery_trader(void)
{
  enum { FRAME = 12, FIRST_TURN = 40, TRADER = 3 /* the kind for create_map_object */, SLOWEST = 8, SPEEDS = 5, TRADER_SEEN = 299 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t odds = g_current_turn < FIRST_TURN ? 0 : trader_odds();
  const uint32_t at = odds != 0 && roll(odds) == 0 ? CALL(create_map_object, 0, TRADER) : 0;
  if (at != 0) {
    struct MapObject *trader = FAR_AT(struct MapObject, at);
    const uint16_t warp = (uint16_t)(roll(SPEEDS) + SLOWEST);
    trader->trader_motion = (uint16_t)((trader->trader_motion & ~TRADER_WARP_MASK) | warp);
    set_trader_course(trader);
    trader->trader_offer = choose_trader_offer(warp);
    for (int16_t player = 0; player < (int16_t)g_player_count; player++)
      CALL(add_message_two_values, (uint16_t)player, TRADER_SEEN, ABOUT_MAP_OBJECT, trader->id_kind, 0);
  }
  FRAME_LEAVE();
}

/* ---- Scores and victory ------------------------------------------------------------------------------------------------------------------ */

enum { GAME_IS_WON = 1 /* g_ui_flags_c_maybe */, YOU_ARE_DEAD = 184 };

struct Standing {
  int32_t score[MAX_PLAYERS], best, second;
  uint8_t met[MAX_PLAYERS]; /* the conditions that count and that the player meets */
  uint16_t leader;
  int16_t leaders, out;
};

static struct ScoreRecord *score_record(uint16_t player)
{
  return FAR_REC(struct ScoreRecord, FP_SEG(g_score_table), (uint16_t)(FP_OFF(g_score_table) + (uint16_t)(player * sizeof(struct ScoreRecord))));
}
static bool is_out(uint16_t player) { return (player_row(player)->turn_flags & PLAYER_IS_OUT) != 0; }
static int16_t condition_value(uint16_t condition) { return CALLS(victory_condition_value, DS_GAME_HEADER, condition, 0); }
static void meets(struct Standing *all, uint16_t player, uint16_t flag, uint16_t condition)
{
  score_record(player)->id_flags |= flag;
  if (CALL16(victory_condition_counts, DS_GAME_HEADER, condition) != 0) all->met[player]++;
}

/* A player without planets and ships is out of the game, and the others hear about it. */
static void check_if_out(uint16_t player)
{
  enum { PLAYER_ELIMINATED = 187 };
  const struct ScoreRecord *record = score_record(player);
  if (record->planets != 0 || record->ships[0] != 0 || record->ships[1] != 0 || record->ships[2] != 0 || is_out(player)) return;
  player_row(player)->turn_flags |= PLAYER_IS_OUT;
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++)
    if (other != player) CALL(add_message_front, other, PLAYER_ELIMINATED, ABOUT_VICTORY, player | AS_PLURAL, 0, 0, 0, 0, 0, 0);
}

/* The conditions of victory that a player meets by himself. */
static void check_own_conditions(struct Standing *all, uint16_t player)
{
  enum { CAPITAL = 2 /* the third class of ScoreRecord.ships */, BITS_PER_EXPONENT = 2, RESOURCE_UNIT = 1000 };
  const struct ScoreRecord *record = score_record(player);
  const int16_t percent = condition_value(CONDITION_PLANETS);
  if (MulDiv((int16_t)g_planet_count, percent, PERCENT) <= (int16_t)record->planets) meets(all, player, SCORE_MET_PLANETS, CONDITION_PLANETS);

  const uint16_t packed = record->ships[CAPITAL];
  const int32_t ships = (packed & SCORE_SHIPS_MANTISSA_MASK) << (packed >> SCORE_SHIPS_EXP_SHIFT) * BITS_PER_EXPONENT;
  if (condition_value(CONDITION_CAPITAL_SHIPS) <= ships) meets(all, player, SCORE_MET_CAPITAL_SHIPS, CONDITION_CAPITAL_SHIPS);
  if (condition_value(CONDITION_SCORE) <= all->score[player]) meets(all, player, SCORE_MET_SCORE, CONDITION_SCORE);

  int16_t fields = 0;
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++)
    if (player_row(player)->tech_levels[field] >= condition_value(CONDITION_TECH_LEVEL)) fields++;
  if (condition_value(CONDITION_TECH_FIELDS) <= fields) meets(all, player, SCORE_MET_TECH, CONDITION_TECH_LEVEL);
  if (condition_value(CONDITION_CAPACITY) <= idiv32((int32_t)record->resources, RESOURCE_UNIT)) meets(all, player, SCORE_MET_CAPACITY, CONDITION_CAPACITY);
}

/* Rank the players by score and find the best and the second score. If several share the first rank the last one of them is the leader. */
static void rank_players(struct Standing *all)
{
  const int16_t players = (int16_t)g_player_count;
  for (uint16_t player = 0; (int16_t)player < players; player++) {
    if (is_out(player)) all->out++;
    uint16_t rank = 1;
    for (int16_t other = 0; other < players; other++)
      if (all->score[other] > all->score[player]) rank++;
    player_row(player)->rank = rank;
    if (rank == 1) {
      all->leader = player;
      all->best = all->score[player];
      all->leaders++;
    } else if (rank == 2) {
      all->second = all->score[player];
    }
  }
  if (all->leaders > 1) all->second = all->best;
  for (uint16_t player = 0; (int16_t)player < players; player++) score_record(player)->rank = player_row(player)->rank;
}

/* Everybody else is out: the leader has won. */
static void announce_last_one(uint16_t leader)
{
  enum { YOU_ALONE_ARE_LEFT = 188 };
  g_ui_flags_c_maybe |= GAME_IS_WON;
  if (!is_out(leader)) CALL(add_message_front, leader, YOU_ALONE_ARE_LEFT, ABOUT_VICTORY, 0, 0, 0, 0, 0, 0, 0);
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++)
    if (player != leader) CALL(add_message_front, player, YOU_ARE_DEAD, ABOUT_VICTORY, 0, 0, 0, 0, 0, 0, 0);
}

/* The players who meet enough conditions, as a mask. */
static uint16_t find_winners(const struct Standing *all)
{
  const int16_t needed = condition_value(CONDITIONS_NEEDED);
  uint16_t winners = 0;
  if (needed < 1) return 0;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    if (all->met[player] < needed) continue;
    score_record(player)->id_flags |= SCORE_WINNER;
    winners |= (uint16_t)(1 << player);
  }
  return winners;
}

static void announce_winners(uint16_t winners)
{
  enum { OTHERS_WON = 181, YOU_WON = 182, YOU_AND_OTHERS_WON = 183 };
  g_ui_flags_c_maybe |= GAME_IS_WON;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    const uint16_t himself = (uint16_t)(1 << player);
    uint16_t message = OTHERS_WON, named = winners;
    if (is_out(player)) {
      message = YOU_ARE_DEAD;
    } else if (winners == himself) {
      message = YOU_WON;
    } else if ((winners & himself) != 0) {
      message = YOU_AND_OTHERS_WON;
      named = (uint16_t)(winners & ~himself);
    }
    CALL(add_message_front, player, message, ABOUT_VICTORY, named, 0, 0, 0, 0, 0, 0);
  }
}

/* update_scores: the scores and ranks of the players for this year, who is out of the game, and whether somebody has won it.
 * Tag: 23:0x3b78 FUN_10b0_3b78, FAR CDECL (no arguments); no result; bit 0 of g_ui_flags_c_maybe is set when the game is won.
 * The scores are records in the table g_score_table. A game with one player has no conditions of victory. */
DECOMP(23, 0x3b78, update_scores, FAR_CDECL)
void update_scores(void)
{
  enum { FRAME = 130, PARTS_AT = -62, PARTS_SIZE = sizeof(struct ScoreRecord) - offsetof(struct ScoreRecord, score) };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Standing all = {0};
  g_ui_flags_c_maybe &= (uint8_t)~GAME_IS_WON;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    struct ScoreRecord *record = score_record(player);
    all.score[player] = (int32_t)CALL(player_score_maybe, player, bp_near(PARTS_AT));
    memcpy(&record->score, LIN(bp_far(PARTS_AT)), PARTS_SIZE);
    set_bits16((uint16_ua *)&record->id_flags, SCORE_ID_MASK, player);
    record->id_flags = (uint16_t)((record->id_flags | SCORE_VALID) & ~SCORE_MET_MASK);
    check_if_out(player);
    check_own_conditions(&all, player);
  }
  if (g_player_count == 1) {
    score_record(0)->rank = 1;
    FRAME_LEAVE();
    return;
  }
  rank_players(&all);
  if (condition_value(CONDITION_HIGHEST_SCORE) <= (int16_t)g_current_turn && all.leaders == 1)
    meets(&all, all.leader, SCORE_MET_HIGHEST, CONDITION_HIGHEST_SCORE);
  if (all.out + 1 >= (int16_t)g_player_count) {
    announce_last_one(all.leader);
  } else {
    const int32_t percent = (int16_t)(condition_value(CONDITION_SECOND_PLACE) + PERCENT);
    if (idiv32(mul32(percent, all.second), PERCENT) <= all.best) meets(&all, all.leader, SCORE_MET_SECOND_PLACE, CONDITION_SECOND_PLACE);
    if ((uint16_t)condition_value(CONDITION_YEARS) <= g_current_turn) {
      const uint16_t winners = find_winners(&all);
      if (winners != 0) announce_winners(winners);
    }
  }
  FRAME_LEAVE();
}

/* make_backup_folder: make the folder for the backup of this turn and leave its name, with a backslash behind it, in g_backup_folder.
 * Tag: 23:0x40f4 FUN_10b0_40f4, FAR CDECL (no arguments); no result.
 * With one backup the folder is "backup", otherwise "backup0", "backup1"... in turn. The original has no BP frame, only two saved registers. */
DECOMP(23, 0x40f4, make_backup_folder, FAR_CDECL)
void make_backup_folder(void)
{
  enum { SAVED = 2, DS_FOLDER = 22321, DS_ONE_FOLDER = 2476 /* "backup" */, DS_FORMAT = 2483 /* "backup%d" */, DS_BACKSLASH = 2492 };
  FRAME_ENTER(SAVED);
  if ((int16_t)g_backup_count <= 1) {
    strcpy(LINN(DS_FOLDER), LINN(DS_ONE_FOLDER));
  } else {
    const uint32_t folder = MK_FP(MEM_SEL_DGROUP, DS_FOLDER), format = MK_FP(MEM_SEL_DGROUP, DS_FORMAT);
    const uint16_t kept_sp = rt_sp;
    push16((uint16_t)(g_current_turn % g_backup_count));
    const uint32_t values = MK_FP(rt_ss, rt_sp);
    push32(format);
    push32(folder);
    _wsprintf(folder, format, values);
    rt_sp = kept_sp;
  }
  CALL(crt_mkdir, DS_FOLDER);
  strcat(LINN(DS_FOLDER), LINN(DS_BACKSLASH));
  FRAME_LEAVE();
}

/* ---- Packets, salvage and minefields ----------------------------------------------------------------------------------------------------- */

static struct MapObject *object_at(uint32_t object) { return FAR_AT(struct MapObject, object); }

/* A walk over the map objects. The end is found once, at the start. */
struct ObjectWalk { uint32_t at; uint16_t end; };
static struct ObjectWalk all_objects(void)
{
  const uint16_t end = (uint16_t)(g_map_objects + (uint16_t)(g_map_object_count * sizeof(struct MapObject)));
  return (struct ObjectWalk){MK_FP(g_map_objects_segment_maybe, g_map_objects), end};
}
static bool has_object(const struct ObjectWalk *walk) { return FP_OFF(walk->at) < walk->end; }
static void next_object(struct ObjectWalk *walk) { walk->at = MK_FP(FP_SEG(walk->at), (uint16_t)(FP_OFF(walk->at) + sizeof(struct MapObject))); }
/* The object of the walk is gone: the one behind it has its place now. */
static void step_back(struct ObjectWalk *walk)
{
  walk->at = MK_FP(FP_SEG(walk->at), (uint16_t)(FP_OFF(walk->at) - sizeof(struct MapObject)));
  walk->end = (uint16_t)(walk->end - sizeof(struct MapObject));
}

/* What is left in a packet or in salvage, `total` kT: the size of the object, or its end. Returns whether it is gone. */
static bool set_packet_size(uint32_t packet, int32_t total)
{
  enum { UNIT = 10 };
  if (total == 0) {
    CALL(remove_map_object, ARG32(packet));
    return true;
  }
  set_bits16((uint16_ua *)&object_at(packet)->packet_size, PACKET_SIZE_MASK, (uint16_t)idiv32(add32(total, UNIT - 1), UNIT));
  return false;
}

/* wear_down_packet: a mineral packet that flies faster than is safe for it loses minerals.
 * Tag: 23:0x4166 FUN_10b0_4166, FAR CDECL (packet: far, percent of the year that it flew); AX = 1 when nothing is left of it.
 * It loses 10, 25 or 50 percent of each mineral in a year and at least 10 kT, half of that for the race of packet physics. */
DECOMP(23, 0x4166, wear_down_packet, FAR_CDECL)
uint16_t wear_down_packet(uint32_t packet, int16_t percent)
{
  enum { FRAME = 20, LEAST = 10, LEAST_PHYSICS = 5, WHOLE = 10000 /* percent of percent */ };
  static const int16_t rates[] = {0, 10, 25, 50};
  FRAME_ENTER_REGS(FRAME, 2);
  struct MapObject *object = object_at(packet);
  bool gone = false;
  int16_t rate = rates[object->packet_size >> PACKET_OVER_SPEED_SHIFT];
  if (rate != 0) {
    uint16_t least = LEAST;
    if (primary_trait(map_object_owner(object->owner_kind_bits)) == PRIMARY_TRAIT_PACKET_PHYSICS) {
      rate = (int16_t)(rate / 2);
      least = LEAST_PHYSICS;
    }
    int32_t total = 0;
    for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) {
      const int16_t amount = object->minerals[kind];
      if (amount == 0) continue;
      uint16_t loss = (uint16_t)idiv32(mul32(amount * rate, percent), WHOLE);
      if (loss < least) loss = least;
      if ((int16_t)loss > amount) loss = (uint16_t)amount;
      object->minerals[kind] = diff16((uint16_t)amount, loss);
      total += object->minerals[kind];
    }
    gone = set_packet_size(packet, total);
  }
  FRAME_LEAVE();
  return gone;
}

/* Salvage loses a tenth of each mineral, and at least 10 kT. In its first year it loses nothing. Returns whether it is gone. */
static bool wear_down_salvage(uint32_t salvage)
{
  enum { IS_NEW = 0x4000 /* packet_target */, PART = 10, LEAST = 10 };
  struct MapObject *object = object_at(salvage);
  if ((object->packet_target & IS_NEW) != 0) {
    object->packet_target &= (uint16_t)~IS_NEW;
    return false;
  }
  int32_t total = 0;
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) {
    int16_t amount = object->minerals[kind], loss = (int16_t)(amount / PART);
    if (amount == 0) continue;
    if (loss < LEAST) loss = LEAST;
    amount = diff16((uint16_t)amount, (uint16_t)loss);
    object->minerals[kind] = amount < 0 ? 0 : amount;
    total += object->minerals[kind];
  }
  return set_packet_size(salvage, total);
}

static int32_t distance_squared(uint16_t x, uint16_t y, const struct MapObject *object)
{
  const int32_t dx = diff16(x, object->x), dy = diff16(y, object->y);
  return add32(mul32(dx, dx), mul32(dy, dy));
}

enum { FLEET_HIT_BY_MINES = 0x10 }; /* Fleet.flags: a field has gone off below the fleet in this year */

/* The owner sets off the minefield: it hits every fleet in it that no other field has hit yet. */
static void detonate(uint32_t minefield)
{
  const int32_t reach = object_at(minefield)->mine_count;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count; n++) {
    const uint32_t at = fleet_table_entry(n);
    if (at == 0) return;
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((fleet->flags & (FLEET_FLAG_EMPTY | FLEET_HIT_BY_MINES)) != 0 || distance_squared(fleet->x, fleet->y, object_at(minefield)) > reach) continue;
    CALL(fleet_hits_minefield, ARG32(at), 0, ARG32(minefield));
    FAR_AT(struct Fleet, at)->flags |= FLEET_HIT_BY_MINES;
  }
}

/* A minefield loses 2 percent, 4 more for each planet in it (1 for the race of space demolition), and 25 more when it goes off. Returns whether it is
 * gone. */
static bool wear_down_minefield(uint32_t minefield)
{
  enum { BASE = 2, PER_PLANET = 4, MOST = 50, DETONATION = 25, LEAST = 10 };
  struct MapObject *field = object_at(minefield);
  const int16_t per_planet = primary_trait(map_object_owner(field->owner_kind_bits)) == PRIMARY_TRAIT_SPACE_DEMOLITION ? 1 : PER_PLANET;
  if (field->detonating != 0) detonate(minefield);
  field = object_at(minefield); /* the salvage of the ships that it destroyed may have moved the table */
  const int16_t planets = CALLS(count_planets_within, field->x, field->y, ARG32((uint32_t)field->mine_count));
  int32_t percent = (int16_t)(planets * per_planet + BASE);
  if (percent > MOST) percent = MOST;
  if (field->detonating != 0) percent += DETONATION;
  int32_t loss = idiv32(mul32(field->mine_count, percent), PERCENT);
  if (loss < percent) loss = percent;
  if (field->mine_type != MINE_SPEED_TRAP && loss < LEAST) loss = LEAST;
  if (field->mine_count > loss) {
    field->mine_count -= loss;
    return false;
  }
  CALL(remove_map_object, ARG32(minefield));
  return true;
}

/* wear_down_map_objects: a year goes by for the packets, the salvage and the minefields. Fields that are set to detonate go off.
 * Tag: 23:0x42a0 FUN_10b0_42a0, FAR CDECL (no arguments); no result. */
DECOMP(23, 0x42a0, wear_down_map_objects, FAR_CDECL)
void wear_down_map_objects(void)
{
  enum { FRAME = 32, PACKET_WARP = 15360 /* packet_target; 0 = salvage */ };
  FRAME_ENTER_REGS(FRAME, 2);
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count && fleet_table_entry(n) != 0; n++)
    FAR_AT(struct Fleet, fleet_table_entry(n))->flags &= (uint8_t)~FLEET_HIT_BY_MINES;
  for (struct ObjectWalk walk = all_objects(); has_object(&walk); next_object(&walk)) {
    const struct MapObject *object = object_at(walk.at);
    const uint8_t kind = map_object_kind(object->owner_kind_bits);
    bool gone = false;
    if (kind == MAPOBJ_KIND_MINEFIELD) gone = wear_down_minefield(walk.at);
    else if (kind == MAPOBJ_KIND_PACKET && (object->packet_target & PACKET_WARP) == 0) gone = wear_down_salvage(walk.at);
    else if (kind == MAPOBJ_KIND_PACKET) gone = CALL16(wear_down_packet, ARG32(walk.at), PERCENT) != 0;
    if (gone) step_back(&walk);
  }
  FRAME_LEAVE();
}

/* hide_minefields: a new year begins and nobody sees a minefield yet.
 * Tag: 23:0x4592 FUN_10b0_4592, FAR CDECL (no arguments); no result. */
DECOMP(23, 0x4592, hide_minefields, FAR_CDECL)
void hide_minefields(void)
{
  for (struct ObjectWalk walk = all_objects(); has_object(&walk); next_object(&walk))
    if (map_object_kind(object_at(walk.at)->owner_kind_bits) == MAPOBJ_KIND_MINEFIELD) object_at(walk.at)->seen_by_mask = 0;
}

/* ---- Mine sweeping ----------------------------------------------------------------------------------------------------------------------- */

/* Who sweeps: a fleet, or the starbase of a planet. */
struct Sweeper {
  uint32_t fleet;   /* the fleet; for a starbase the last fleet of the table (see sweep_mines) */
  bool is_starbase;
  int32_t rating;   /* how many mines it can sweep in a year */
  uint16_t owner, x, y;
  uint16_t message, subject, id; /* the report to the owner */
};

static bool may_sweep(const struct Sweeper *sweeper, uint16_t field_owner)
{
  if (field_owner == sweeper->owner) return false;
  if (sweeper->is_starbase) return player_row(sweeper->owner)->relations[field_owner] != RELATION_FRIEND;
  return CALL16(plan_attacks_player, ARG32(sweeper->fleet), field_owner) != 0;
}

/* How many mines go. The field does not shrink further than to the sweeper, who is then just outside. */
static int32_t mines_swept(const struct Sweeper *sweeper, const struct MapObject *field, int32_t distance)
{
  enum { SPEED_TRAP_PART = 3, LEAST = 2 };
  int32_t swept = field->mine_type == MINE_SPEED_TRAP ? sweeper->rating / SPEED_TRAP_PART : sweeper->rating;
  if (swept < LEAST) swept = LEAST;
  if (sub32(field->mine_count, swept) < sub32(distance, 1)) swept = add32(sub32(field->mine_count, distance), 1);
  return swept > field->mine_count ? field->mine_count : swept;
}

/* Sweep all the enemy minefields that the sweeper is in. */
static void sweep_around(const struct Sweeper *sweeper)
{
  enum { YOUR_FIELD_SWEPT = 190 };
  for (struct ObjectWalk walk = all_objects(); has_object(&walk); next_object(&walk)) {
    struct MapObject *field = object_at(walk.at);
    const uint16_t owner = map_object_owner(field->owner_kind_bits);
    if (map_object_kind(field->owner_kind_bits) != MAPOBJ_KIND_MINEFIELD || !may_sweep(sweeper, owner)) continue;
    const int32_t distance = distance_squared(sweeper->x, sweeper->y, field);
    if (distance > field->mine_count) continue;
    const int32_t swept = mines_swept(sweeper, field, distance);
    CALL(add_message, sweeper->owner, sweeper->message, sweeper->subject, sweeper->id, ARG32((uint32_t)swept), owner, field->mine_type, field->x, field->y);
    CALL(add_message, owner, YOUR_FIELD_SWEPT, ABOUT_MAP_OBJECT, field->id_kind, ARG32((uint32_t)swept), field->mine_type, field->x, field->y, 0);
    field->mine_count = sub32(field->mine_count, swept);
    if (field->mine_count > 0) {
      field->known_to_mask |= (uint16_t)(1 << (FAR_AT(struct Fleet, sweeper->fleet)->owner));
    } else {
      CALL(remove_map_object, ARG32(walk.at));
      step_back(&walk);
    }
  }
}

/* sweep_mines: fleets and starbases with beam weapons sweep the minefields of their enemies.
 * Tag: 23:0x45c4 FUN_10b0_45c4, FAR CDECL (no arguments); no result.
 * A bug of the original: when a starbase has swept a part of a field, the field becomes known to the owner of the last fleet of the table, not to the
 * owner of the starbase. (Without any fleet the original reads an address that it never set; the C stops there.) */
DECOMP(23, 0x45c4, sweep_mines, FAR_CDECL)
void sweep_mines(void)
{
  enum { FRAME = 56, FLEET_SWEPT = 194, STARBASE_SWEPT = 244 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t last_fleet = 0;
  for (uint16_t n = 0; (int16_t)n < (int16_t)g_fleet_count; n++) {
    last_fleet = fleet_table_entry(n);
    if (last_fleet == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, last_fleet);
    const int32_t rating = (int32_t)CALL(fleet_beam_rating, ARG32(last_fleet));
    if (rating <= 0 || (fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    const struct Sweeper sweeper = {last_fleet, false, rating, fleet->owner, fleet->x, fleet->y, FLEET_SWEPT, fleet->id | IS_FLEET, fleet->id};
    sweep_around(&sweeper);
  }
  const uint16_t end = planets_end();
  for (uint32_t at = planet_number(0); FP_OFF(at) < end; at = next_planet(at)) {
    const struct Planet *planet = planet_at(at);
    if ((planet->flags & PLANET_FLAG_HAS_STARBASE) == 0 || planet->owner == OWNER_NONE) continue;
    const uint32_t design = design_in(DS_SB_DESIGNS, planet->owner, planet->starbase & PLANET_STARBASE_DESIGN_MASK);
    const int32_t rating = (int32_t)CALL(design_beam_rating, ARG32(design));
    if (rating <= 0) continue;
    const uint32_t place = planet_position(planet->id);
    const struct Sweeper sweeper = {last_fleet, true, rating, planet->owner, (uint16_t)place, (uint16_t)(place >> 16), STARBASE_SWEPT, planet->id, planet->id};
    sweep_around(&sweeper);
  }
  FRAME_LEAVE();
}

/* ---- Colonists on board ------------------------------------------------------------------------------------------------------------------ */

/* The colonists that found no room in the fleet go down to the planet below it, if it belongs to the same player. */
static void land_newborn(const struct Fleet *fleet, int32_t colonists)
{
  enum { NEWBORN_LANDED = 344 };
  if (fleet->planet_id == PLANET_NONE) return;
  const uint32_t at = CALL(planet_by_id, fleet->planet_id);
  if (at == 0 || planet_at(at)->owner != fleet->owner) return;
  planet_at(at)->surface_cargo[CARGO_COLONISTS] += (uint32_t)colonists;
  CALL(add_message, fleet->owner, NEWBORN_LANDED, fleet->id | IS_FLEET, fleet->id, ARG32((uint32_t)colonists), fleet->planet_id, 0, 0, 0);
}

/* grow_colonists_in_fleets: the colonists of the inner strength races have children on their ships, at half the growth rate of the race.
 * Tag: 23:0x4aa4 FUN_10b0_4aa4, FAR CDECL (no arguments); no result. */
DECOMP(23, 0x4aa4, grow_colonists_in_fleets, FAR_CDECL)
void grow_colonists_in_fleets(void)
{
  enum { FRAME = 34, HALF_PERCENT = 200, ODDS = 3, BORN_ON_BOARD = 251 };
  FRAME_ENTER_REGS(FRAME, 2);
  bool grows[MAX_PLAYERS] = {false}, any = false;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    grows[player] = primary_trait(player) == PRIMARY_TRAIT_INNER_STRENGTH;
    any = any || grows[player];
  }
  for (uint16_t n = 0; any && (int16_t)n < (int16_t)g_fleet_count; n++) {
    const uint32_t at = fleet_table_entry(n);
    if (at == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    const int32_t colonists = (int32_t)fleet->cargo[CARGO_COLONISTS];
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0 || !grows[fleet->owner] || colonists == 0) continue;
    int32_t born = idiv32(mul32(colonists, player_row(fleet->owner)->growth_rate), HALF_PERCENT);
    if (born <= 0) {
      if (roll(ODDS) != 0) continue;
      born = 1;
    }
    const int32_t stay = (int32_t)CALL(change_cargo, OBJECT_FLEET, fleet->id, CARGO_COLONISTS, ARG32((uint32_t)born), 0);
    if (stay > 0) CALL(add_message_two_values, fleet->owner, BORN_ON_BOARD, fleet->id | IS_FLEET, fleet->id, (uint16_t)stay);
    if (stay < born) land_newborn(fleet, sub32(born, stay));
  }
  FRAME_LEAVE();
}

/* ---- Research ---------------------------------------------------------------------------------------------------------------------------- */

/* An item as check_item_usable takes it: its class and number, and the record of the item that the answer brings. */
#pragma pack(push, 1)
struct ItemQuery { struct DesignSlot slot; FARPTR record; };
#pragma pack(pop)
STATIC_SIZE(struct ItemQuery, 8);
enum { QUERY_AT = -48 }; /* do_research's local */

enum { FIELD_SAME = 6 /* go on in the field */, FIELD_LOWEST = 7 /* change to the field with the lowest level */ }; /* the field to research next */

/* The research of one player. */
struct Research {
  uint16_t player, now, next;
  uint16_t generalized;   /* 0 = no, 1 = yes, 2 = yes and the income is shared out already */
  bool income_left;       /* the income of the year goes to the field that is researched now */
  bool again;             /* another round over the fields is needed */
  int32_t *spent;         /* what each field got from all players in this year */
};

static bool slow_tech(void) { return (g_game_flags & GAME_SLOW_TECH) != 0; }
/* With slow technology everything costs twice as much: the points are counted twice and halved again to keep them. */
static int32_t half_up(int32_t points) { return add32(points, 1) >> 1; }
static uint32_ua *progress_of(uint16_t player, uint16_t field) { return (uint32_ua *)&player_row(player)->tech_progress[field]; }

static uint16_t lowest_field(uint16_t player)
{
  const int8_t *levels = player_row(player)->tech_levels;
  uint16_t lowest = 0;
  for (uint16_t field = 1; field < TECH_FIELD_COUNT; field++)
    if (levels[field] < levels[lowest]) lowest = field;
  return lowest;
}

/* The points for the field that is researched now: the income of the year. Generalized research gives half of it to the field and 15 percent to each
 * of the others. */
static int32_t take_income(struct Research *research)
{
  enum { OTHERS_PART = 3, OF = 20 };
  const int32_t income = (int32_t)player_row(research->player)->research_last_year_maybe;
  if (research->generalized == 0) {
    research->spent[research->now] = add32(research->spent[research->now], income);
    return income;
  }
  research->again = true;
  research->generalized = 2;
  const int32_t half = idiv32(add32(income, 1), 2);
  research->spent[research->now] = add32(research->spent[research->now], half);
  for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
    if (field == research->now) continue;
    const int32_t part = idiv32(add32(mul32(income, OTHERS_PART), OF - 1), OF);
    *progress_of(research->player, field) += (uint32_t)(slow_tech() ? part / 2 : part);
    research->spent[field] = add32(research->spent[field], part);
  }
  return half;
}

/* No more levels in a field: it is at the top, or the player gave no orders or bad ones and has level 10. */
static bool field_is_closed(uint16_t player, uint16_t field)
{
  enum { MOST_WITHOUT_ORDERS = 10 };
  const int8_t level = player_row(player)->tech_levels[field];
  return level >= TECH_LEVEL_MAX || ((player_row(player)->turn_flags & (PLAYER_NO_ORDERS | PLAYER_BAD_ORDERS)) != 0 && level >= MOST_WITHOUT_ORDERS);
}

/* Tell the player about one item that the new level has given him. */
static void report_item(uint16_t player, uint16_t field, uint16_t item_class, uint16_t class_number, uint16_t item)
{
  enum { STARBASE_HULL = 1 << 10, TERRAFORMING = 1 << 13, SHIP_HULL = 1 << 14, PLANETARY = 1 << 15 };
  enum { FIRST_DEFENSE = 9, LAST_DEFENSE = 13, LAST_SCANNER = 8, FIRST_OLD_GRAVITY = 8, FIRST_OLD_TEMPERATURE = 12, FIRST_OLD_RADIATION = 16 };
  enum { NEW_ITEM = 95, NEW_SHIP_HULL = 120, NEW_STARBASE_HULL = 208, NEW_DEFENSE = 325, NEW_SCANNER = 343, TOTAL_TERRAFORMING = 1 };
  enum { ITEM_SUBJECT = 0xc0, CLASS_SHIFT = 8 };
  uint16_t message = NEW_ITEM, subject = (uint16_t)((class_number | ITEM_SUBJECT) << CLASS_SHIFT | item);
  if (item_class == STARBASE_HULL || item_class == SHIP_HULL) {
    message = item_class == SHIP_HULL ? NEW_SHIP_HULL : NEW_STARBASE_HULL;
    subject = ABOUT_SHIP_DESIGNS;
  } else if (item_class == TERRAFORMING && CALL16(race_has_trait, player_address(player), TOTAL_TERRAFORMING) != 0) {
    /* the first step of each axis is no news for a race that can change all of them together */
    if (item == FIRST_OLD_GRAVITY || item == FIRST_OLD_TEMPERATURE || item == FIRST_OLD_RADIATION) return;
  } else if (item_class == PLANETARY && item >= FIRST_DEFENSE && item <= LAST_DEFENSE) {
    message = NEW_DEFENSE;
  } else if (item_class == PLANETARY && item <= LAST_SCANNER) {
    message = NEW_SCANNER;
  }
  CALL(add_message, player, message, subject, field, item_class, item, 0, 0, 0, 0);
}

/* Find the items that the player can use since he has the new level of this field: they need exactly that level. */
static void report_new_items(uint16_t player, uint16_t field)
{
  enum { NO_ITEM = 0, USABLE = 1, NEEDED_LEVELS_AT = 2 };
  struct ItemQuery *query = &BP_LOCAL(struct ItemQuery, QUERY_AT);
  for (uint16_t item_class = 1, class_number = 0; item_class != 0; item_class = (uint16_t)(item_class << 1), class_number++) {
    query->slot.category = item_class;
    for (uint16_t item = 0;; item++) {
      query->slot.item = (uint8_t)item;
      const uint16_t usable = CALL16(check_item_usable, bp_near(QUERY_AT));
      if (usable == NO_ITEM) break;
      if (usable != USABLE) continue;
      const int8_t *needed = FAR_AT(int8_t, MK_FP(FP_SEG(query->record), (uint16_t)(FP_OFF(query->record) + NEEDED_LEVELS_AT)));
      if (needed[field] == player_row(player)->tech_levels[field]) report_item(player, field, item_class, class_number, item);
    }
  }
}

/* The player reaches the next level of a field. Returns whether it was the field he works on and he wants another one now. */
static bool reach_level(struct Research *research, uint16_t field)
{
  enum { LEVEL_REACHED = 80, LEVEL_REACHED_GENERALIZED = 310 };
  const uint16_t player = research->player;
  const int8_t level = ++player_row(player)->tech_levels[field];
  uint16_t shown = research->now;
  if (level == TECH_LEVEL_MAX && research->next == FIELD_SAME) research->next = FIELD_LOWEST;
  const bool changes = research->now == field && research->next != FIELD_SAME;
  if (changes) shown = research->next == FIELD_LOWEST ? lowest_field(player) : research->next;
  CALL(add_message, player, research->generalized == 0 ? LEVEL_REACHED : LEVEL_REACHED_GENERALIZED, ABOUT_RESEARCH, (uint16_t)level, field, shown, 0, 0, 0, 0);
  report_new_items(player, field);
  return changes;
}

/* The player goes on in another field and takes the points that are left with him. */
static void change_field(struct Research *research, uint16_t old_field, int32_t points)
{
  struct Player *player = player_row(research->player);
  if (research->next == FIELD_LOWEST) {
    research->now = lowest_field(research->player);
    player->research_fields = (uint8_t)((player->research_fields & ~RESEARCH_NOW_MASK) | research->now);
  } else {
    research->now = research->next;
    research->next = FIELD_SAME;
    player->research_fields = (uint8_t)(FIELD_SAME << RESEARCH_NEXT_SHIFT | research->now);
  }
  *progress_of(research->player, old_field) = 0;
  *progress_of(research->player, research->now) += (uint32_t)(slow_tech() ? half_up(points) : points);
  research->income_left = false;
  research->again = true;
}

/* Spend the points of a field on its next levels. */
static void research_field(struct Research *research, uint16_t field)
{
  const uint16_t player = research->player;
  int32_t points = (int32_t)*progress_of(player, field);
  if (slow_tech()) points = add32(points, points);
  if (field == research->now && research->income_left && research->generalized < 2) points = add32(points, take_income(research));
  bool changes = false;
  while (!field_is_closed(player, field)) {
    const uint16_t next_level = (uint16_t)(player_row(player)->tech_levels[field] + 1);
    const int32_t cost = (int32_t)CALL(research_level_cost, field, next_level, player);
    if (cost > points) {
      *progress_of(player, field) = (uint32_t)(slow_tech() ? half_up(points) : points);
      return;
    }
    points = sub32(points, cost);
    if (reach_level(research, field)) changes = true;
    if ((research->income_left || changes || research->next == FIELD_LOWEST) && research->next != FIELD_SAME && research->now == field) {
      change_field(research, field, points);
      return;
    }
  }
}

/* The super stealth races learn from the others: in each field half of what a player spent on the average. Returns whether anybody got something. */
static bool steal_research(const int32_t *spent, int16_t players_left)
{
  enum { STOLEN = 345 };
  bool any = false;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    if (primary_trait(player) != PRIMARY_TRAIT_SUPER_STEALTH) continue;
    for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) {
      if (spent[field] <= 0) continue;
      const int32_t stolen = spent[field] / players_left / 2;
      if (stolen <= 1) continue;
      any = true;
      CALL(add_message_two_values, player, STOLEN, ABOUT_RESEARCH, field, (uint16_t)stolen);
      *progress_of(player, field) += (uint32_t)(slow_tech() ? half_up(stolen) : stolen);
    }
  }
  return any;
}

/* do_research: every player spends his research points, reaches new levels and hears what he can build with them.
 * Tag: 23:0x4c50 FUN_10b0_4c50, FAR CDECL (with_income: 0 = only the points that the fields have already); no result.
 * With income the super stealth races steal research at the end, and then all fields are looked at again. When a field is closed (at level 26, or at 10
 * without orders) the points of the year that went into it are lost. */
DECOMP(23, 0x4c50, do_research, FAR_CDECL)
void do_research(uint16_t with_income)
{
  enum { FRAME = 74, GENERALIZED_RESEARCH = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  int32_t spent[TECH_FIELD_COUNT] = {0};
  int16_t players_left = 0;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    const uint8_t fields = player_row(player)->research_fields;
    struct Research research = {.player = player, .income_left = with_income != 0, .spent = spent};
    research.generalized = CALL16(race_has_trait, player_address(player), GENERALIZED_RESEARCH);
    research.now = fields & RESEARCH_NOW_MASK;
    research.next = fields >> RESEARCH_NEXT_SHIFT;
    g_current_player = player;
    if (!is_out(player)) players_left++;
    do {
      research.again = false;
      for (uint16_t field = 0; field < TECH_FIELD_COUNT; field++) research_field(&research, field);
    } while (research.again);
  }
  g_current_player = OWNER_NONE;
  if (with_income != 0 && players_left > 1 && steal_research(spent, players_left)) CALL(do_research, 0);
  FRAME_LEAVE();
}

/* best_adjuster_axis: which axis of a planet the orbital adjusters of a player should change.
 * Tag: 23:0x523e FUN_10b0_523e, FAR CDECL (planet: far, player: who adjusts, better: 1 = improve it, 0 = spoil it); AX = as best_terraform_axis.
 * For that question the owner of the planet gets the record of the player, with his technology, but keeps the environment that he likes. */
DECOMP(23, 0x523e, best_adjuster_axis, FAR_CDECL)
int16_t best_adjuster_axis(uint32_t planet, uint16_t player, uint16_t better)
{
  enum { FRAME = 196, KEPT_AT = -196, LIKES_SIZE = 9 /* the centers and the limits of the three axes */ };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Player *owner = player_row(planet_at(planet)->owner), *kept = &BP_LOCAL(struct Player, KEPT_AT);
  *kept = *owner;
  memmove(owner, player_row(player), sizeof *owner);
  memcpy(owner->env_center, kept->env_center, LIKES_SIZE);
  const int16_t axis = CALLS(best_terraform_axis, ARG32(planet), better);
  *owner = *kept;
  FRAME_LEAVE();
  return axis;
}
