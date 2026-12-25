/* Decompiled code segment 9, part of it: planet value, capacity, mines, factories, defenses. The rest of the segment: ui/planet_pane.c, files/order_log.c.
 * Oracle: the original machine code, diffed by tests/scenarios/ui/test_planet_pane.c. */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/fp80.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/mem.h"
#include "runtime/user.h"
#include "src/crt34.h"
#include "src/info.h"
#include "src/pane.h"
#include "src/ui/planet_pane_shared.h"

/* best_planet_defense: find the best defense the current player can build.
 * Tag: 9:0x1586 FUN_1040_1586, FAR CDECL (out: near pointer to the 8 bytes of an item reference); AX = 1 when there is one, else 0 (and the
 * reference is that of the first defense). */
DECOMP(9, 0x1586, best_planet_defense, FAR_CDECL)
uint16_t best_planet_defense(uint16_t out)
{
  enum { FRAME = 12, ITEM_AT = -12, NUMBER_AT = -10, PLANET_ITEMS = 32768, FIRST_DEFENSE = 9, DEFENSES = 5, USABLE = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  BP_LOCAL(uint16_ua, ITEM_AT) = PLANET_ITEMS;
  uint8_t *number = &BP_LOCAL(uint8_t, NUMBER_AT);
  *number = FIRST_DEFENSE;
  int16_t usable = 0;
  while (CALL16(check_item_usable, bp_near(ITEM_AT)) == USABLE) {
    ++*number;
    if (++usable == DEFENSES) break;
  }
  *number = (uint8_t)(FIRST_DEFENSE + (usable > 0 ? usable - 1 : 0));
  CALL(check_item_usable, bp_near(ITEM_AT));
  memcpy(LINN(out), &BP_LOCAL(uint8_t, ITEM_AT), 8);
  FRAME_LEAVE();
  return usable > 0;
}

/* production_item_finish_turns: say when an item of the production queue will be ready.
 * Tag: 9:0x2112 FUN_1040_2112, FAR CDECL (planet: far pointer, queue: far pointer, 0 for that of the planet, item: its index, first, last: near
 * pointers to the years the first and the last of it are ready in, or 0); AX = near pointer to the text buffer with the text. */
DECOMP(9, 0x2112, production_item_finish_turns, FAR_CDECL)
uint16_t production_item_finish_turns(uint32_t planet, uint32_t queue, int16_t item, uint16_t first_out, uint16_t last_out)
{
  enum {
    FRAME = 10, FIRST_AT = -4, LAST_AT = -6, TOO_LONG = 100, UNKNOWN = 590, FROM_YEAR = 798, BETWEEN_YEARS = 799, YEARS = 800, NEVER = 801, SKIPPED = 802,
    AS_NEEDED = 803, DS_PLURAL_S = 2166, AUTO_BUILD_ITEMS = 7
  };
  FRAME_ENTER_REGS(FRAME, 2);
  if (queue == 0) queue = FAR_AT(struct Planet, planet)->queue;
  CALL(production_simulate_queue, ARG32(planet), ARG32(queue), item, bp_near(FIRST_AT), bp_near(LAST_AT));
  int16_t first = BP_LOCAL(int16_ua, FIRST_AT), last = BP_LOCAL(int16_ua, LAST_AT);
  if (first == TOO_LONG) {
    uint16_t text = NEVER;
    if (queue != 0 && (int16_t)FAR_AT(struct ListHeader, queue)->count > item) {
      const struct ProdItem *entry = FAR_REC(struct ProdItem, FP_SEG(queue), FP_OFF(queue) + sizeof(struct ListHeader) + item * (int32_t)sizeof(struct ProdItem));
      if (prod_item_class(entry) == PROD_CLASS_PLANET && prod_item_index(entry) < AUTO_BUILD_ITEMS) text = UNKNOWN;
    }
    load_value(text);
  } else if (last == TOO_LONG) {
    print_value(FROM_YEAR, (uint16_t)first);
  } else if (last != first) {
    print_two(game_text(BETWEEN_YEARS), (uint16_t)first, (uint16_t)last);
  } else if (first == 0) {
    load_value(SKIPPED);
  } else if (first == -1) {
    load_value(AS_NEEDED);
  } else {
    print_value(YEARS, (uint16_t)first);
    if (first != 1) strcat(LINN(DS_TEXT_BUFFER), LINN(DS_PLURAL_S));
  }
  if (first_out != 0) NEAR_AT(uint16_ua, first_out) = BP_LOCAL(uint16_ua, FIRST_AT);
  if (last_out != 0) NEAR_AT(uint16_ua, last_out) = BP_LOCAL(uint16_ua, LAST_AT);
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

/* ---- What a planet can do for its people --------------------------------------------------------------------------------------------------- */
static int16_t race_number(uint16_t player, uint16_t attribute) { return CALLS(race_attribute, race_of(player), attribute); }

/* planet_value: how good a planet is for the race of a player.
 * Tag: 9:0x474c FUN_1040_474c, FAR CDECL (planet: far pointer, player); AX = percent: 100 = ideal, below 0 = nobody can live there.
 * An axis at its ideal value or one the race does not feel counts fully; the squares of the three axes are added up, and an axis in the outer half
 * of the range takes some more off. Outside the range every point costs a percent, 15 at most for each axis. */
DECOMP(9, 0x474c, planet_value, FAR_CDECL)
int16_t planet_value(uint32_t planet_at, uint16_t player)
{
  enum { FRAME = 26, FULL = 100, ONE = 10000, WORST = 15, AXES = 3, DS_A_THIRD = 8024, DS_ROUND = 8032 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  const struct Player *race = player_row(player);
  int32_t squares = 0, outside = 0, factor = ONE;
  for (uint16_t axis = 0; axis < AXES; axis++) {
    int16_t now = (int8_t)planet->env_current[axis], ideal = race->env_center[axis], low = race->env_low[axis], high = race->env_high[axis];
    if (high < 0) { /* the race does not feel it */
      squares += ONE;
    } else if (low <= now && now <= high) {
      int16_t away = abs16(diff16((uint16_t)now, (uint16_t)ideal)), reach = (int16_t)(ideal > now ? ideal - low : high - ideal);
      int16_t good = (int16_t)(FULL - idiv16((int16_t)(away * FULL), reach));
      squares += good * good;
      int16_t outer = (int16_t)(2 * away - reach);
      if (outer > 0) factor = idiv32(mul32((int16_t)(2 * reach - outer), factor), (int16_t)(2 * reach));
    } else {
      int16_t beyond = (int16_t)(low > now ? low - now : now - high);
      outside += beyond > WORST ? WORST : beyond;
    }
  }
  int16_t value = (int16_t)-outside;
  if (outside == 0) {
    Fp80 root = crt_sqrt_34_0d68(fp80_mul(fp80_from_i32(squares), fp80_from_f64(NEAR_AT(double, DS_A_THIRD))));
    int32_t mean = fp80_to_i32_ftol(fp80_add(root, fp80_from_f64(NEAR_AT(double, DS_ROUND))));
    value = (int16_t)idiv32(mul32(mean, factor), ONE);
  }
  FRAME_LEAVE();
  return value;
}

/* The lowest and the highest value one of gravity, temperature and radiation can be brought to; -1 = not in that direction. */
static void axis_limits(int16_t now, int16_t original, int16_t ideal, int16_t range, bool better, int16_t *low_out, int16_t *high_out)
{
  enum { SMALLEST = 1, LARGEST = 99 };
  int16_t low = (int16_t)(original - range), high = (int16_t)(original + range);
  low = now <= low ? -1 : low < SMALLEST ? SMALLEST : low;
  high = now >= high ? -1 : high > LARGEST ? LARGEST : high;
  if (better) {
    /* only toward the ideal value, and not past it */
    if (ideal <= now) high = -1;
    if (ideal >= now) low = -1;
    if (low != -1 && low < ideal) low = ideal;
    if (high != -1 && high > ideal) high = ideal;
  } else {
    /* only the direction that ends farther from the ideal value; none when the planet is already as far away as that */
    int16_t away = abs16((int16_t)(now - ideal));
    int16_t away_low = low != -1 ? abs16((int16_t)(low - ideal)) : 0, away_high = high != -1 ? abs16((int16_t)(high - ideal)) : 0;
    bool far_enough = away >= away_low && away >= away_high;
    if (far_enough || away_high > away_low) low = -1;
    if (far_enough || away_high <= away_low) high = -1;
  }
  *low_out = low;
  *high_out = high;
}

/* terraform_limits: how far the current player can terraform a planet.
 * Tag: 9:0x5220 FUN_1040_5220, FAR CDECL (planet: far pointer, lowest, highest, cost: out, near pointers to three words each, better: 1 = toward the
 * ideal values of the race, 0 = away from them); AX = 1 when anything can be changed. A limit is 0xffff where nothing can be done.
 * The host has no race: the owner of the planet counts. */
DECOMP(9, 0x5220, terraform_limits, FAR_CDECL)
uint16_t terraform_limits(uint32_t planet_at, uint16_t lowest_at, uint16_t highest_at, uint16_t cost_at, uint16_t better)
{
  enum {
    FRAME = 34, ITEM_AT = -26, NUMBER_AT = -24, RECORD_AT = -22, TERRAFORMING = 8192, TOTAL_ITEMS = 8, AXIS_ITEMS = 4, AXES = 3, USABLE = 1, NOTHING = 0xffff
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  uint16_t real_player = g_current_player;
  if (real_player == NO_PLAYER) g_current_player = planet->owner;
  uint16_ua *lowest = LINN(lowest_at), *highest = LINN(highest_at), *cost = LINN(cost_at);
  int16_t range[AXES] = {0, 0, 0};
  bool possible = false;

  /* the best total terraforming, then what is better for a single axis */
  BP_LOCAL(uint16_ua, ITEM_AT) = TERRAFORMING;
  for (int16_t axis = -1; axis < AXES; axis++) {
    int32_t first = axis < 0 ? 0 : TOTAL_ITEMS + axis * AXIS_ITEMS, number = axis < 0 ? TOTAL_ITEMS : AXIS_ITEMS;
    while (--number >= 0) {
      BP_LOCAL(uint8_t, NUMBER_AT) = (uint8_t)(first + number);
      if (CALL16(check_item_usable, bp_near(ITEM_AT)) == USABLE) break;
    }
    if (number < 0) continue;
    const struct PartData *item = FAR_AT(struct PartData, BP_LOCAL(uint32_ua, RECORD_AT));
    int16_t reach = item->value; /* clicks in each direction */
    for (int16_t n = 0; n < AXES; n++) {
      if (axis >= 0 && (n != axis || reach <= range[n])) continue;
      range[n] = reach;
      cost[n] = item->resources;
      possible = true;
    }
  }

  if (possible) {
    const struct Player *race = player_row(g_current_player);
    for (uint16_t axis = 0; axis < AXES; axis++) {
      int16_t low = -1, high = -1;
      if (range[axis] != 0 && race->env_low[axis] != -1)
        axis_limits((int8_t)planet->env_current[axis], (int8_t)planet->env_original[axis], race->env_center[axis], range[axis], better != 0, &low, &high);
      lowest[axis] = (uint16_t)low;
      highest[axis] = (uint16_t)high;
    }
    possible = false;
    for (uint16_t axis = 0; axis < AXES; axis++) possible |= highest[axis] != NOTHING || lowest[axis] != NOTHING;
  }
  g_current_player = real_player;
  FRAME_LEAVE();
  return possible;
}

/* planet_value_for_player: the value of a planet after the best terraforming the current player can do.
 * Tag: 9:0x462a FUN_1040_462a, FAR CDECL (planet: far pointer, player); AX = percent like 9:0x474c. The planet is changed while it is valued. */
DECOMP(9, 0x462a, planet_value_for_player, FAR_CDECL)
int16_t planet_value_for_player(uint32_t planet_at, uint16_t player)
{
  enum { FRAME = 34, COST_AT = -28, LOWEST_AT = -16, HIGHEST_AT = -10, AXES = 3, BETTER = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t value;
  if (CALL16(terraform_limits, ARG32(planet_at), bp_near(LOWEST_AT), bp_near(HIGHEST_AT), bp_near(COST_AT), BETTER) == 0) {
    value = CALLS(planet_value, ARG32(planet_at), player);
  } else {
    struct Planet *planet = FAR_AT(struct Planet, planet_at);
    const struct Player *race = player_row(player);
    const int16_ua *lowest = &BP_LOCAL(int16_ua, LOWEST_AT), *highest = &BP_LOCAL(int16_ua, HIGHEST_AT);
    uint8_t before[AXES];
    memcpy(before, planet->env_current, AXES);
    for (uint16_t axis = 0; axis < AXES; axis++) {
      int16_t now = (int8_t)planet->env_current[axis], ideal = race->env_center[axis], wanted = -1;
      if (race->env_low[axis] == -1 || ideal == now) continue;
      if (ideal > now && highest[axis] > now) wanted = ideal < highest[axis] ? ideal : highest[axis];
      if (ideal < now && lowest[axis] != -1 && lowest[axis] < now) wanted = ideal > lowest[axis] ? ideal : lowest[axis];
      if (wanted != -1) planet->env_current[axis] = (uint8_t)wanted;
    }
    value = CALLS(planet_value, ARG32(planet_at), g_current_player);
    memcpy(planet->env_current, before, AXES);
  }
  FRAME_LEAVE();
  return value;
}

/* terraform_steps_left: by how many points the current player can still improve a planet, all axes together.
 * Tag: 9:0x51bc FUN_1040_51bc, FAR CDECL (planet: far pointer); AX = the number of points. */
DECOMP(9, 0x51bc, terraform_steps_left, FAR_CDECL)
int16_t terraform_steps_left(uint32_t planet_at)
{
  enum { FRAME = 18, COST_AT = -18, LOWEST_AT = -12, HIGHEST_AT = -6, AXES = 3, BETTER = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t steps = 0;
  if (CALL16(terraform_limits, ARG32(planet_at), bp_near(LOWEST_AT), bp_near(HIGHEST_AT), bp_near(COST_AT), BETTER) != 0) {
    const struct Planet *planet = FAR_AT(struct Planet, planet_at);
    const int16_ua *lowest = &BP_LOCAL(int16_ua, LOWEST_AT), *highest = &BP_LOCAL(int16_ua, HIGHEST_AT);
    for (uint16_t axis = 0; axis < AXES; axis++) {
      int16_t now = (int8_t)planet->env_current[axis];
      if (lowest[axis] != -1) steps = (int16_t)(steps + now - lowest[axis]);
      if (highest[axis] != -1) steps = (int16_t)(steps + highest[axis] - now);
    }
  }
  FRAME_LEAVE();
  return steps;
}

/* best_terraform_axis: the axis of a planet where a point of terraforming changes its value most for its owner.
 * Tag: 9:0x3d50 FUN_1040_3d50, FAR CDECL (planet: far pointer, better: 1 = improve it, 0 = spoil it); AX = the number of the axis from 1, negative
 * when it has to go down, 0 when nothing can be done. The owner plays the current player and the planet is changed while this is worked out. */
DECOMP(9, 0x3d50, best_terraform_axis, FAR_CDECL)
int16_t best_terraform_axis(uint32_t planet_at, uint16_t better)
{
  enum { FRAME = 40, LOWEST_AT = -22, HIGHEST_AT = -40, COST_AT = -34, AXES = 3, HUNDRED = 100 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  uint16_t real_player = g_current_player, owner = planet->owner;
  int16_t answer = 0;
  if (owner != OWNER_NONE) {
    g_current_player = owner;
    if (CALL16(terraform_limits, ARG32(planet_at), bp_near(LOWEST_AT), bp_near(HIGHEST_AT), bp_near(COST_AT), better) != 0) {
      const int16_ua *lowest = &BP_LOCAL(int16_ua, LOWEST_AT), *highest = &BP_LOCAL(int16_ua, HIGHEST_AT);
      int16_t value = CALLS(planet_value, ARG32(planet_at), owner), effect[AXES], best = 0;
      for (uint16_t axis = 0; axis < AXES; axis++) {
        int16_t limit = lowest[axis] != -1 ? lowest[axis] : highest[axis], now = (int8_t)planet->env_current[axis];
        effect[axis] = 0;
        if (limit == -1) continue;
        planet->env_current[axis] = (uint8_t)limit;
        int16_t change = abs16((int16_t)(CALLS(planet_value, ARG32(planet_at), owner) - value));
        effect[axis] = (int16_t)(idiv16((int16_t)(change * HUNDRED), abs16((int16_t)(now - limit))) + 1);
        planet->env_current[axis] = (uint8_t)now;
      }
      for (int16_t axis = 1; axis < AXES; axis++)
        if (effect[best] < effect[axis]) best = axis;
      answer = (int16_t)(lowest[best] != -1 ? -1 - best : best + 1);
    }
    g_current_player = real_player;
  }
  FRAME_LEAVE();
  return answer;
}

/* planet_capacity: how many colonists a planet can hold for a player, in hundreds of people.
 * Tag: 9:0x48cc FUN_1040_48cc, FAR CDECL (planet id, player); DX:AX = the number. A race of alternate reality lives in its starbase, so the hull
 * counts; for the others the value of the planet does, half for hyper expansion, a fifth more for a jack of all trades. */
DECOMP(9, 0x48cc, planet_capacity, FAR_CDECL)
int32_t planet_capacity(uint16_t id, uint16_t player)
{
  enum {
    FRAME = 66, PLANET_AT = -64, HYPER_EXPANSION = 0, JACK_OF_ALL_TRADES = 9, ONLY_BASIC_REMOTE_MINING = 9, FIRST_BASE_HULL = 32,
    SMALLEST_VALUE = 5, LOWEST = 500, HUNDRED = 100
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = &BP_LOCAL(struct Planet, PLANET_AT);
  CALL(planet_record_io, id, bp_near(PLANET_AT));
  int32_t people;
  if (is_alternate_reality(player)) {
    if (planet->owner != player || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) {
      FRAME_LEAVE();
      return 0;
    }
    uint32_t designs = NEAR_AT(uint32_ua, DS_SB_DESIGNS + player * 4);
    const struct ShipDesign *base = FAR_AT(struct ShipDesign, designs) + (planet->starbase & PLANET_STARBASE_DESIGN_MASK);
    people = NEAR_AT(int32_ua, DS_PEOPLE_IN_HULL + (base->hull - FIRST_BASE_HULL) * 4);
  } else {
    int16_t value = CALLS(planet_value, ARG32(bp_far(PLANET_AT)), player);
    people = value < SMALLEST_VALUE ? LOWEST : value * HUNDRED;
    if (race_number(player, RACE_ATTR_PRIMARY_TRAIT) == HYPER_EXPANSION) people -= people / 2;
    else if (race_number(player, RACE_ATTR_PRIMARY_TRAIT) == JACK_OF_ALL_TRADES) people += people / 5;
  }
  if (CALL16(race_has_trait, race_of(player), ONLY_BASIC_REMOTE_MINING) != 0) people = add32(people, people / 10);
  FRAME_LEAVE();
  return people;
}

/* planet_capacity_percent: how full a planet is for the current player.
 * Tag: 9:0x45aa FUN_1040_45aa, FAR CDECL (planet: far pointer); AX = percent, rounded, 999 at most. */
DECOMP(9, 0x45aa, planet_capacity_percent, FAR_CDECL)
uint16_t planet_capacity_percent(uint32_t planet_at)
{
  enum { FRAME = 12, HUNDRED = 100, MOST = 999 };
  FRAME_ENTER_REGS(FRAME, 1);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  int32_t capacity = (int32_t)CALL(planet_capacity, planet->id, g_current_player), percent = 0;
  if (capacity > 0) percent = idiv32(add32(capacity / 2, mul32((int32_t)planet->surface_cargo[CARGO_COLONISTS], HUNDRED)), capacity);
  FRAME_LEAVE();
  return (uint16_t)(percent > MOST ? MOST : percent);
}

/* The mines or factories a full planet can use: `each` for every hundred units of its capacity, ten at least. A race of alternate reality has none. */
static int16_t works_of_full_planet(uint32_t planet_at, uint16_t player, uint16_t attribute)
{
  enum { HUNDRED = 100, FEWEST = 10 };
  int32_t capacity = (int32_t)CALL(planet_capacity, FAR_AT(struct Planet, planet_at)->id, player);
  int32_t works = idiv32(mul32(race_number(player, attribute), capacity), HUNDRED);
  return is_alternate_reality(player) ? 0 : works < FEWEST ? FEWEST : (int16_t)works;
}
/* The mines or factories the colonists can run, `most` at most and one at least. */
static int16_t works_people_run(uint32_t planet_at, uint16_t player, bool next_year, int16_t most, uint16_t attribute)
{
  enum { HUNDRED = 100 };
  int16_t each = race_number(player, attribute);
  int32_t works = idiv32(mul32(each, colonists(planet_at, next_year)), HUNDRED);
  if (works > most) works = most;
  return is_alternate_reality(player) ? 0 : (int16_t)works <= 0 ? 1 : (int16_t)works;
}
enum { RACE_COLONISTS_PER_RESOURCE = 0, RACE_FACTORY_OUTPUT = 1, RACE_FACTORIES = 3, RACE_MINES = 6 }; /* more numbers for race_attribute */

/* planet_full_mines: the mines a planet can use when it is full of people.
 * Tag: 9:0x49ea FUN_1040_49ea, FAR CDECL (planet: far pointer, player); AX = the number. */
DECOMP(9, 0x49ea, planet_full_mines, FAR_CDECL)
int16_t planet_full_mines(uint32_t planet_at, uint16_t player)
{
  enum { FRAME = 10 };
  FRAME_ENTER_REGS(FRAME, 1);
  int16_t mines = works_of_full_planet(planet_at, player, RACE_MINES);
  FRAME_LEAVE();
  return mines;
}

/* planet_max_mines: the mines the colonists of a planet can run.
 * Tag: 9:0x4a62 FUN_1040_4a62, FAR CDECL (planet: far pointer, player, next_year: 1 = after a year of growth); AX = the number. */
DECOMP(9, 0x4a62, planet_max_mines, FAR_CDECL)
int16_t planet_max_mines(uint32_t planet_at, uint16_t player, uint16_t next_year)
{
  enum { FRAME = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t most = CALLS(planet_full_mines, ARG32(planet_at), player), mines = works_people_run(planet_at, player, next_year != 0, most, RACE_MINES);
  FRAME_LEAVE();
  return mines;
}

/* planet_mines_at_work: the mines of a planet that work now.
 * Tag: 9:0x4b0c FUN_1040_4b0c, FAR CDECL (planet: far pointer); AX = the number. With alternate reality it is the square root of the colonists. */
DECOMP(9, 0x4b0c, planet_mines_at_work, FAR_CDECL)
int16_t planet_mines_at_work(uint32_t planet_at)
{
  enum { FRAME = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  int16_t mines = 0;
  if (planet->owner != OWNER_NONE) {
    if (is_alternate_reality(planet->owner)) {
      mines = (int16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(fp80_from_i32((int32_t)planet->surface_cargo[CARGO_COLONISTS])));
    } else {
      mines = (int16_t)((planet->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT);
      int16_t most = CALLS(planet_max_mines, ARG32(planet_at), planet->owner, 0);
      if (most < mines) mines = most;
    }
  }
  FRAME_LEAVE();
  return mines;
}

/* planet_factories_at_work: the factories of a planet that work now.
 * Tag: 9:0x4b8e FUN_1040_4b8e, FAR CDECL (planet: far pointer); AX = the number. */
DECOMP(9, 0x4b8e, planet_factories_at_work, FAR_CDECL)
int16_t planet_factories_at_work(uint32_t planet_at)
{
  enum { FRAME = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  int16_t factories = 0;
  if (planet->owner != OWNER_NONE && !is_alternate_reality(planet->owner)) {
    factories = (int16_t)(planet->installations >> PLANET_FACTORIES_SHIFT);
    int16_t most = CALLS(planet_max_factories, ARG32(planet_at), planet->owner, 0);
    if (most < factories) factories = most;
  }
  FRAME_LEAVE();
  return factories;
}

/* planet_full_factories: the factories a planet can use when it is full of people.
 * Tag: 9:0x4bec FUN_1040_4bec, FAR CDECL (planet: far pointer, player); AX = the number. */
DECOMP(9, 0x4bec, planet_full_factories, FAR_CDECL)
int16_t planet_full_factories(uint32_t planet_at, uint16_t player)
{
  enum { FRAME = 10 };
  FRAME_ENTER_REGS(FRAME, 1);
  int16_t factories = works_of_full_planet(planet_at, player, RACE_FACTORIES);
  FRAME_LEAVE();
  return factories;
}

/* planet_max_factories: the factories the colonists of a planet can run.
 * Tag: 9:0x4c64 FUN_1040_4c64, FAR CDECL (planet: far pointer, player, next_year: 1 = after a year of growth); AX = the number. */
DECOMP(9, 0x4c64, planet_max_factories, FAR_CDECL)
int16_t planet_max_factories(uint32_t planet_at, uint16_t player, uint16_t next_year)
{
  enum { FRAME = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t most = CALLS(planet_full_factories, ARG32(planet_at), player);
  int16_t factories = works_people_run(planet_at, player, next_year != 0, most, RACE_FACTORIES);
  FRAME_LEAVE();
  return factories;
}

/* planet_full_defenses: the defenses a planet can use when it is full of people.
 * Tag: 9:0x4d0e FUN_1040_4d0e, FAR CDECL (planet: far pointer, player); AX = four for each percent of its value, 10 to 100. */
DECOMP(9, 0x4d0e, planet_full_defenses, FAR_CDECL)
int16_t planet_full_defenses(uint32_t planet_at, uint16_t player)
{
  enum { PUSHES = 2, FEWEST = 10, MOST = 100 };
  FRAME_ENTER_REGS(0, PUSHES);
  int16_t defenses = (int16_t)(CALLS(planet_value, ARG32(planet_at), player) * 4);
  defenses = defenses < FEWEST ? FEWEST : defenses > MOST ? MOST : defenses;
  if (is_alternate_reality(player)) defenses = 0;
  FRAME_LEAVE();
  return defenses;
}

/* planet_max_defenses: the defenses the colonists of a planet can man.
 * Tag: 9:0x4d56 FUN_1040_4d56, FAR CDECL (planet: far pointer, player, next_year: 1 = after a year of growth); AX = one for every 2500 people. */
DECOMP(9, 0x4d56, planet_max_defenses, FAR_CDECL)
int16_t planet_max_defenses(uint32_t planet_at, uint16_t player, uint16_t next_year)
{
  enum { FRAME = 8, CREW = 25, MOST = 1000 };
  FRAME_ENTER_REGS(FRAME, 1);
  int16_t most = CALLS(planet_full_defenses, ARG32(planet_at), player);
  int32_t manned = add32(colonists(planet_at, next_year != 0), CREW - 1) / CREW;
  int16_t defenses = (int16_t)(manned > MOST ? MOST : manned);
  if (defenses > most) defenses = most;
  if (is_alternate_reality(player)) defenses = 0;
  FRAME_LEAVE();
  return defenses;
}

/* planet_resources_per_year: the resources a planet makes in a year for a player.
 * Tag: 9:0x4de8 FUN_1040_4de8, FAR CDECL (planet: far pointer, player); AX = the number, 1 at least where people live.
 * People above the capacity work half, and those above twice the capacity not at all. With alternate reality the energy technology counts instead
 * of factories. */
DECOMP(9, 0x4de8, planet_resources_per_year, FAR_CDECL)
int16_t planet_resources_per_year(uint32_t planet_at, uint16_t player)
{
  enum { FRAME = 16, WORST_VALUE = 25, DS_A_TENTH = 8040, DS_ROUND = 8048, FACTORIES_COUNTED = 10 };
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if (planet->surface_cargo[CARGO_COLONISTS] == 0) return 0;
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t each = race_number(player, RACE_COLONISTS_PER_RESOURCE), resources;
  int32_t people = (int32_t)planet->surface_cargo[CARGO_COLONISTS], capacity = (int32_t)CALL(planet_capacity, planet->id, player);
  if (capacity < people) {
    people = add32(sub32(people, capacity) / 2, capacity);
    if (people > mul32(2, capacity)) people = mul32(2, capacity);
  }
  if (is_alternate_reality(player)) {
    int16_t energy = player_row(player)->tech_levels[0], value = CALLS(planet_value, ARG32(planet_at), player);
    if (energy < 1) energy = 1;
    if (value < WORST_VALUE) value = WORST_VALUE;
    Fp80 made = crt_sqrt_34_0d68(fp80_mul(fp80_div(fp80_from_i32(people), fp80_from_i16(each)), fp80_from_i16(energy)));
    made = fp80_mul(fp80_mul(made, fp80_from_i16(value)), fp80_from_f64(NEAR_AT(double, DS_A_TENTH)));
    resources = (int16_t)fp80_to_i32_ftol(fp80_add(made, fp80_from_f64(NEAR_AT(double, DS_ROUND))));
  } else {
    resources = (int16_t)idiv32(people, each);
    int16_t factories = CALLS(planet_max_factories, ARG32(planet_at), player, 0), built = (int16_t)(planet->installations >> PLANET_FACTORIES_SHIFT);
    if (built < factories) factories = built;
    resources = (int16_t)(resources + (race_number(player, RACE_FACTORY_OUTPUT) * factories + FACTORIES_COUNTED - 1) / FACTORIES_COUNTED);
  }
  FRAME_LEAVE();
  return resources == 0 ? 1 : resources;
}

/* ---- What a starbase can do, and terraforming in the queue --------------------------------------------------------------------------------------- */

/* planet_mass_driver_warp: how fast the mass drivers of a planet throw.
 * Tag: 9:0x4f76 FUN_1040_4f76, FAR CDECL (planet: far pointer, two: out, near pointer or 0); AX = the warp, 0 without a driver.
 * two = 1 when there are two of the best ones: they work together. The starbase of another player has to be known in full. */
DECOMP(9, 0x4f76, planet_mass_driver_warp, FAR_CDECL)
int16_t planet_mass_driver_warp(uint32_t planet_at, uint16_t two_at)
{
  enum { KNOWN_IN_FULL = 7 };
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  int16_t best = 0;
  uint16_t two = 0;
  if (two_at != 0) NEAR_AT(uint16_ua, two_at) = 0;
  if (planet->owner == OWNER_NONE || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) return 0;
  uint32_t designs = NEAR_AT(uint32_ua, DS_SB_DESIGNS + planet->owner * 4);
  const struct ShipDesign *base = FAR_AT(struct ShipDesign, designs) + (planet->starbase & PLANET_STARBASE_DESIGN_MASK);
  if (planet->owner != g_current_player && g_current_player != NO_PLAYER && base->version != KNOWN_IN_FULL) return 0;
  for (uint16_t n = 0; n < base->slot_count; n++) {
    const struct DesignSlot *slot = &base->slots[n];
    if (slot->category != SLOT_ORBITAL || slot->count == 0 || slot->item < DRIVER_FIRST || slot->item > DRIVER_LAST) continue;
    int16_t warp = (int16_t)(slot->item - DRIVER_WARP_OF_ITEM);
    if (warp >= best) two = warp == best;
    if (warp > best) best = warp;
  }
  if (two_at != 0) NEAR_AT(uint16_ua, two_at) = two;
  return best;
}

/* stargate_range: how far the first stargate of a starbase reaches.
 * Tag: 9:0x5078 FUN_1040_5078, FAR CDECL (planet: far pointer, or 0 to ask about a design, player, design number); AX = light years, 10000 for a gate
 * without a limit, 0 without a gate. */
DECOMP(9, 0x5078, stargate_range, FAR_CDECL)
int16_t stargate_range(uint32_t planet_at, uint16_t player, uint16_t number)
{
  enum { FRAME = 22, ITEM_AT = -18, RECORD_AT = -14, ITEM_GATE_RANGE = 54, NO_LIMIT = -1, ANYWHERE = 10000 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t range = 0;
  bool based = true;
  if (planet_at != 0) {
    const struct Planet *planet = FAR_AT(struct Planet, planet_at);
    based = planet->owner != OWNER_NONE && (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0;
    player = planet->owner;
    number = planet->starbase & PLANET_STARBASE_DESIGN_MASK;
  }
  if (based) {
    const struct ShipDesign *base = FAR_AT(struct ShipDesign, NEAR_AT(uint32_ua, DS_SB_DESIGNS + player * 4)) + number;
    uint16_t n = 0;
    while (n < base->slot_count && (base->slots[n].category != SLOT_ORBITAL || base->slots[n].count == 0 || base->slots[n].item > GATE_LAST)) n++;
    if (n < base->slot_count) {
      BP_LOCAL(struct DesignSlot, ITEM_AT) = base->slots[n];
      CALL(check_item_usable, bp_near(ITEM_AT));
      range = *FAR_AT(int16_ua, BP_LOCAL(uint32_ua, RECORD_AT) + ITEM_GATE_RANGE);
      if (range == NO_LIMIT) range = ANYWHERE;
    }
  }
  FRAME_LEAVE();
  return range;
}

/* production_item_terraforms: whether an entry of a production queue is one of the terraforming items.
 * Tag: 9:0x5174 FUN_1040_5174, FAR CDECL (entry: far pointer to the dword); AX = 1 or 0. */
DECOMP(9, 0x5174, production_item_terraforms, FAR_CDECL)
uint16_t production_item_terraforms(uint32_t entry_at)
{
  enum { AUTO_MIN_TERRAFORM = 4, AUTO_MAX_TERRAFORM = 5 };
  uint32_t entry = *FAR_AT(uint32_ua, entry_at);
  uint16_t item = prod_entry_item(entry);
  return prod_entry_class(entry) == PROD_CLASS_PLANET && (item == PROD_TERRAFORM || item == AUTO_MIN_TERRAFORM || item == AUTO_MAX_TERRAFORM);
}

/* ---- Two more about planets and designs ------------------------------------------------------------------------------------------------------ */

/* abandon_planet: make a planet nobody's: no people, no production queue, no defenses, no scanner, no starbase.
 * Tag: 9:0x553a FUN_1040_553a, FAR CDECL (planet: far pointer to a record of the planet); no result.
 * What a Claim Adjuster made of the environment turns back. The queue that is freed is that of planet number `id` of the table, which is the planet
 * itself as long as the table holds every planet. */
DECOMP(9, 0x553a, abandon_planet, FAR_CDECL)
void abandon_planet(uint32_t planet_at)
{
  enum { CLAIM_ADJUSTER = 3 };
  FRAME_ENTER_REGS(0, 2);
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if ((int16_t)planet->owner >= 0 && race_number(planet->owner, RACE_ATTR_PRIMARY_TRAIT) == CLAIM_ADJUSTER)
    memcpy(planet->env_current, planet->env_original, sizeof planet->env_current);
  planet->owner = OWNER_NONE;
  planet->surface_cargo[CARGO_COLONISTS] = 0;
  if (planet->queue != 0) {
    uint32_t in_table = MK_FP(g_planet_table_segment, (uint16_t)(g_planet_table + planet->id * sizeof(struct Planet)));
    CALL(typed_array_free, ARG32(FAR_AT(struct Planet, in_table)->queue));
    FAR_AT(struct Planet, in_table)->queue = 0;
    planet->queue = 0;
  }
  planet->installations_2 = (planet->installations_2 & ~(uint32_t)(ALL_TO_RESEARCH | PLANET_DEFENSES_MASK)) | NO_SCANNER;
  planet->flags &= (uint8_t)~PLANET_FLAG_HAS_STARBASE;
  planet->starbase = 0;
  FRAME_LEAVE();
}

/* The more units there are, the more of them another percent costs. */
static uint16_t cloak_percent(int16_t units)
{
  if (units <= 100) return (uint16_t)(units / 2);
  if ((units -= 100) <= 200) return (uint16_t)(units / 8 + 50);
  if ((units -= 200) <= 312) return (uint16_t)(units / 24 + 75);
  if ((units -= 312) <= 512) return (uint16_t)(units / 64 + 88);
  return units >= 1000 ? 98 : units >= 768 ? 97 : 96;
}

/* design_cloak_percent: how well a design hides.
 * Tag: 9:0x55f4 FUN_1040_55f4, FAR CDECL (design: far pointer, player or -1, thief: out, near pointer or 0); AX = percent.
 * The units of the parts are added up. thief gets 80 for a design with a Robber Baron scanner, 70 for one
 * with a Pick Pocket scanner, else 0. */
DECOMP(9, 0x55f4, design_cloak_percent, FAR_CDECL)
uint16_t design_cloak_percent(uint32_t design_at, uint16_t player, uint16_t thief)
{
  enum { FRAME = 14, FIRST_STARBASE_HULL = 32, IMPROVED_STARBASES = 3, STARBASE_UNITS = 40, SUPER_STEALTH_UNITS = 300, SCANNER = 2, PICK_POCKET = 5, ROBBER_BARON = 14,
         PICK_POCKET_VALUE = 70, ROBBER_BARON_VALUE = 80, MOST_UNITS = 25000 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  uint16_t slots = design->slot_count, percent = 0;
  int32_t units = 0;
  if (player != NOBODY) {
    if ((int16_t)design->hull >= FIRST_STARBASE_HULL && CALL16(race_has_trait, race_of(player), IMPROVED_STARBASES) != 0) units = STARBASE_UNITS;
    if (race_number(player, RACE_ATTR_PRIMARY_TRAIT) == PRIMARY_TRAIT_SUPER_STEALTH) units += SUPER_STEALTH_UNITS;
  }
  if (thief != 0) NEAR_AT(int16_ua, thief) = 0;
  for (uint16_t n = 0; n < slots; n++) {
    uint32_t slot_at = design_at + offsetof(struct ShipDesign, slots) + n * sizeof(struct DesignSlot);
    const struct DesignSlot *slot = FAR_AT(struct DesignSlot, slot_at);
    units += CALLS(slot_cloak_units, ARG32(slot_at));
    if (thief == 0 || slot->category != SCANNER) continue;
    int16_t value = slot->item == PICK_POCKET ? PICK_POCKET_VALUE : slot->item == ROBBER_BARON ? ROBBER_BARON_VALUE : 0;
    if (NEAR_AT(int16_ua, thief) < value) NEAR_AT(int16_ua, thief) = value;
  }
  if (units > 0 && units <= MOST_UNITS) percent = cloak_percent((int16_t)units);
  FRAME_LEAVE();
  return percent;
}
