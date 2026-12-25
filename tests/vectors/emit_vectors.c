/* Test vectors for ports (docs/REIMPLEMENTATION.md section 7, level 2). Calls functions of the original program with random inputs and writes
 * the inputs and results to build/vectors/<function>.tsv. Public: this file holds no game bytes; the vectors are local only.
 *
 *   build/emit_vectors DIR [function ...]        VECTOR_CASES=n changes the number of cases (5000)
 *
 * A file: "# function: columns", then one case per line: inputs, "=", results, separated by tabs, all decimal. A case that the original answers with
 * a divide error or an x87 exception (the harness then prints "unexpected INT 0x0") cannot come up in a game: it is left out and another one is
 * drawn. The inputs come from a generator of this program with a fixed seed for each function, so two runs write the same files. */
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "harness/difftest.h"
#include "harness/gdi_thunks.h"
#include "harness/kernel_thunks.h"
#include "src/stars.h"

#define EXE "original/stars26i.exe"
#define ORIG(seg, off, ...) call_words((seg), (off), (const uint16_t[]){0, ##__VA_ARGS__} + 1, (int)(sizeof((const uint16_t[]){0, ##__VA_ARGS__}) / 2) - 1)
#define LOHI(p) (uint16_t)(p), (uint16_t)((uint32_t)(p) >> 16)
static bool g_failed; /* a call of this case ended with an error */
static uint32_t call_words(uint16_t seg, uint16_t off, const uint16_t *words, int n) {
  const uint32_t answer = harness_call(MEM_SEL_SEG(seg), off, HCONV_CDECL, words, n, NULL);
  if (harness_last_error() != 0) g_failed = true;
  return answer;
}

static uint32_t g_rng;
static uint32_t rnd(void) {
  g_rng ^= g_rng << 13;
  g_rng ^= g_rng >> 17;
  g_rng ^= g_rng << 5;
  return g_rng;
}
/* from low to high, both included */
static int32_t between(int32_t low, int32_t high) { return (int32_t)(low + (int64_t)(rnd() % (uint64_t)((int64_t)high - low + 1))); }
static bool chance(int32_t percent) { return between(1, 100) <= percent; }

/* The line that is being made. */
static char g_line[4096];
static size_t g_length;
static void put(int64_t v) { g_length += (size_t)snprintf(g_line + g_length, sizeof g_line - g_length, "%s%" PRId64, g_length ? "\t" : "", v); }
static void results(void) { g_length += (size_t)snprintf(g_line + g_length, sizeof g_line - g_length, "%s=", g_length ? "\t" : ""); }
static void put_all(const int8_t *v, unsigned n) { for (unsigned i = 0; i < n; i++) put(v[i]); }

/* ---- what the functions work on: player 1, planet 0, one design ---- */

enum { OWNER = 1, NOBODY = 0xffff, PLANET_AT = 0x51b4 /* DS: the race that was chosen last */, OUT_AT = DS_TEXT_BUFFER };
#define PLANET ((struct Planet *)LINN(PLANET_AT))
#define FAR_PLANET MK_FP(MEM_SEL_DGROUP, PLANET_AT)
#define FAR_DESIGN MK_FP(MEM_SEL_DGROUP, DS_DEFAULT_SHIP_DESIGNS)
#define DS_WORD(at) (*(uint16_ua *)LINN(at))
static struct Player *race(void) { return player_row(OWNER); }
static uint16_t race_at(void) { return (uint16_t)(DS_PLAYERS + OWNER * sizeof(struct Player)); }

/* 27 columns. Three of four races are inside the limits of the race wizard. */
#define RACE_COLUMNS "center[3] low[3] high[3] growth attrs[16] traits"
static void put_race(void) {
  put_all(race()->env_center, 3);
  put_all(race()->env_low, 3);
  put_all(race()->env_high, 3);
  put(race()->growth_rate);
  put_all(race()->attrs, 16);
  put(race()->trait_bits);
}
static void draw_race(void) {
  static const int8_t least[8] = {7, 5, 5, 5, 5, 2, 5, 0}, most[8] = {25, 15, 25, 25, 25, 15, 25, 4};
  struct Player *r = race();
  const bool legal = chance(75);
  memset(r, 0, sizeof *r);
  for (int i = 0; i < 3; i++) {
    if (chance(12)) {
      r->env_center[i] = r->env_low[i] = r->env_high[i] = -1;
    } else if (legal) {
      const int half = between(10, 50), center = between(half, 100 - half);
      r->env_center[i] = (int8_t)center;
      r->env_low[i] = (int8_t)(center - half);
      r->env_high[i] = (int8_t)(center + half);
    } else {
      r->env_low[i] = (int8_t)between(0, 99);
      r->env_high[i] = (int8_t)between(r->env_low[i] + 1, 100);
      r->env_center[i] = (int8_t)between(r->env_low[i], r->env_high[i] - 1); /* the highest value as the ideal one divides by 0 */
    }
  }
  r->growth_rate = (int8_t)(legal ? between(1, 20) : between(0, 30));
  for (int i = 0; i < 8; i++) r->attrs[i] = (int8_t)(legal ? between(least[i], most[i]) : between(1, 40));
  r->attrs[7] = (int8_t)between(0, 4);
  for (int i = 8; i < 14; i++) r->attrs[i] = (int8_t)between(0, 2);
  r->attrs[14] = (int8_t)between(0, 9);
  r->trait_bits = (rnd() & rnd() & 0x3fff) | (chance(20) ? 1u << 29 : 0) | (chance(20) ? 1u << 31 : 0);
}
#define TECH_COLUMNS "tech[6]"
static void draw_tech(void) {
  const int32_t most = between(0, 26);
  for (int i = 0; i < 6; i++) put(race()->tech_levels[i] = (int8_t)between(0, most));
}

/* 16 columns. The rest is the hundredths of the last hundred of colonists. */
#define PLANET_COLUMNS "env[3] concentration[3] fraction[3] colonists rest mines factories defenses home_world starbase_hull(-1=none)"
static void draw_planet(void) {
  struct Planet *p = PLANET;
  memset(p, 0, sizeof *p);
  p->owner = OWNER;
  for (int i = 0; i < 3; i++) {
    /* near the ideal value often, or most planets would be hostile */
    int32_t v = race()->env_center[i] >= 0 && chance(60) ? race()->env_center[i] + between(-20, 20) : between(0, 100);
    p->env_current[i] = p->env_original[i] = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    p->mineral_concentration[i] = (uint8_t)(chance(20) ? between(1, 6) : between(1, 130));
    p->mineral_fraction[i] = (uint8_t)(chance(20) ? 0 : between(0, 255));
  }
  const int32_t sizes[] = {30, 600, 12000, 40000};
  p->surface_cargo[3] = (uint32_t)(chance(5) ? 0 : between(1, sizes[between(0, 3)]));
  const uint32_t rest = (uint32_t)between(0, 99), mines = (uint32_t)between(0, chance(50) ? 100 : 1500), factories = (uint32_t)between(0, chance(50) ? 100 : 1500);
  p->installations = rest | mines << 8 | factories << 20;
  p->installations_2 = (uint32_t)between(0, 100);
  const bool home = chance(20), base = chance(60);
  p->flags = (uint8_t)((home ? PLANET_FLAG_HOME_WORLD : 0) | (base ? PLANET_FLAG_HAS_STARBASE : 0));
  struct ShipDesign *design = (struct ShipDesign *)LINN(DS_DEFAULT_SHIP_DESIGNS);
  design->hull = (uint16_t)between(32, 36);
  DS_WORD(DS_SB_DESIGNS + OWNER * 4) = (uint16_t)FAR_DESIGN;
  DS_WORD(DS_SB_DESIGNS + OWNER * 4 + 2) = FP_SEG(FAR_DESIGN);
  g_planet_table = PLANET_AT;
  g_planet_table_segment = MEM_SEL_DGROUP;
  g_planet_count = g_planet_count_in_game = 1;
  for (int i = 0; i < 3; i++) put(p->env_current[i]);
  for (int i = 0; i < 3; i++) put(p->mineral_concentration[i]);
  for (int i = 0; i < 3; i++) put(p->mineral_fraction[i]);
  put(p->surface_cargo[3]);
  put(rest);
  put(mines);
  put(factories);
  put(p->installations_2);
  put(home);
  put(base ? design->hull : -1);
}

/* A hull with parts that fit its slots; half of the designs are for a race that may not be able to build them, which these functions do not ask. */
#define DESIGN_COLUMNS "hull slot_count then for each slot: category item count"
static uint8_t part_kinds(uint16_t category) {
  static const uint8_t kinds[] = {16, 16, 10, 12, 24, 12, 15, 8, 10, 16, 5, 17, 11, 20, 32, 15};
  for (unsigned bit = 0; bit < 16; bit++)
    if (category == 1u << bit) return kinds[bit];
  return 0;
}
static void draw_design(void) {
  struct ShipDesign *d = (struct ShipDesign *)LINN(DS_DEFAULT_SHIP_DESIGNS);
  memset(d, 0, sizeof *d);
  d->hull = (uint16_t)between(0, 36);
  const struct HullRecord *hull = LIN(ORIG(2, 0x507c, d->hull));
  d->version = 7;
  d->slot_count = hull->slot_count;
  put(d->hull);
  put(d->slot_count);
  for (unsigned n = 0; n < d->slot_count; n++) {
    const struct DesignSlot room = hull->slots[n];
    struct DesignSlot slot = {0};
    if (chance(80)) {
      do slot.category = (uint16_t)(1u << between(0, 15));
      while ((room.category & slot.category) == 0);
      slot.item = (uint8_t)between(0, part_kinds(slot.category) - 1);
      slot.count = (uint8_t)between(1, room.count);
    }
    d->slots[n] = slot;
    put(slot.category);
    put(slot.item);
    put(slot.count);
  }
}

/* ---- the functions ---- */

static const int32_t edges[] = {0, 1, -1, 32767, -32768};
enum { EDGES = 5 };

static void random_below(unsigned n) {
  const uint32_t a = n % 7 == 0 ? 1 : n % 11 == 0 ? 2147483562 : (uint32_t)between(1, 2147483562), b = n % 7 == 1 ? 1 : n % 11 == 1 ? 2147483398 : (uint32_t)between(1, 2147483398);
  const int32_t limit = n < EDGES ? edges[n] : chance(70) ? between(1, 3000) : between(-32768, 32767);
  g_random_seed_a = a;
  g_random_seed_b = b;
  put(a);
  put(b);
  put(limit);
  const uint16_t answer = (uint16_t)ORIG(8, 0x8730, (uint16_t)limit);
  results();
  put(answer);
  put(g_random_seed_a);
  put(g_random_seed_b);
}
static int16_t place(unsigned n, unsigned nth) {
  static const unsigned powers[] = {1, 5, 25, 125};
  return (int16_t)(n < 625 ? edges[n / powers[nth] % EDGES] : n % 4 ? between(1000, 3000) : between(-32768, 32767));
}
static void distance_squared(unsigned n) {
  int16_t v[4];
  for (unsigned i = 0; i < 4; i++) put(v[i] = place(n, i));
  const int32_t answer = (int32_t)ORIG(8, 0xbc50, (uint16_t)v[0], (uint16_t)v[1], (uint16_t)v[2], (uint16_t)v[3]);
  results();
  put(answer);
}
static void route_in_circle(unsigned n) {
  int16_t v[6];
  int32_t radius_squared, length;
  for (unsigned i = 0; i < 4; i++) v[i] = place(n, i);
  if (n >= 625 && n % 4 != 0) { /* as in a game: a route of a few hundred light years and a circle not far from it */
    const int32_t reach = chance(50) ? 90 : 1000, radius = between(1, 400);
    for (unsigned i = 0; i < 2; i++) {
      v[2 + i] = (int16_t)(v[i] + (chance(8) ? 0 : between(-reach, reach)));
      v[4 + i] = (int16_t)(v[i] + (v[2 + i] - v[i]) * between(-20, 120) / 100 + between(-radius, radius));
    }
    radius_squared = chance(80) ? radius * radius : between(0, 160000);
    length = between(0, 1500);
  } else {
    v[4] = (int16_t)edges[n % EDGES];
    v[5] = (int16_t)between(-32768, 32767);
    radius_squared = between(-10, 2147483646);
    length = edges[n / EDGES % EDGES];
  }
  for (unsigned i = 0; i < 6; i++) put(v[i]);
  put(radius_squared);
  put(length);
  DS_WORD(OUT_AT) = DS_WORD(OUT_AT + 2) = 0;
  const uint16_t answer = (uint16_t)ORIG(8, 0xae30, (uint16_t)v[0], (uint16_t)v[1], (uint16_t)v[2], (uint16_t)v[3], (uint16_t)v[4], (uint16_t)v[5], LOHI(radius_squared),
                                         (uint16_t)length, OUT_AT, OUT_AT + 2);
  results();
  put(answer);
  put((int16_t)DS_WORD(OUT_AT));
  put((int16_t)DS_WORD(OUT_AT + 2));
}
static void password_hash(unsigned n) {
  const unsigned length = n < 40 ? n / 2 : (unsigned)between(1, 31);
  uint8_t *text = LINN(OUT_AT);
  for (unsigned i = 0; i < length; i++) put(text[i] = (uint8_t)(n % 3 ? between(32, 126) : between(1, 255)));
  text[length] = 0;
  const int32_t answer = (int32_t)ORIG(8, 0xb28a, OUT_AT);
  results();
  put(answer);
}
/* First the races of the program: the standard ones, then those of the computer players. */
static void any_race(unsigned n) {
  enum { STANDARD = 6, OF_COMPUTERS = 24 };
  if (n < STANDARD) memcpy(race(), LINN(DS_STANDARD_RACES + n * sizeof(struct Player)), sizeof(struct Player));
  else if (n < STANDARD + OF_COMPUTERS) memcpy(race(), LIN(ORIG(15, 0x694a, (uint16_t)((n - STANDARD) / 4), (uint16_t)((n - STANDARD) % 4))), sizeof(struct Player));
  else draw_race();
  put_race();
}
static void rate_environment(unsigned n) {
  any_race(n);
  const int32_t answer = (int32_t)ORIG(28, 0x3278, race_at());
  results();
  put(answer);
}
static void race_points(unsigned n) {
  any_race(n);
  const int32_t answer = (int32_t)ORIG(28, 0x2d30, race_at());
  results();
  put(answer);
}
static void draw_colony(void) {
  draw_race();
  draw_planet();
  put_race();
}
static void planet_value(unsigned n) {
  (void)n;
  draw_colony();
  const int16_t answer = (int16_t)ORIG(9, 0x474c, LOHI(FAR_PLANET), OWNER);
  results();
  put(answer);
}
static void planet_capacity(unsigned n) {
  (void)n;
  draw_colony();
  const int32_t answer = (int32_t)ORIG(9, 0x48cc, 0, OWNER);
  results();
  put(answer);
}
static void planet_works(unsigned n) {
  (void)n;
  draw_colony();
  put(race()->tech_levels[0] = (int8_t)between(0, 26));
  results();
  put((int16_t)ORIG(9, 0x49ea, LOHI(FAR_PLANET), OWNER));
  put((int16_t)ORIG(9, 0x4a62, LOHI(FAR_PLANET), OWNER, 0));
  put((int16_t)ORIG(9, 0x4a62, LOHI(FAR_PLANET), OWNER, 1));
  put((int16_t)ORIG(9, 0x4b0c, LOHI(FAR_PLANET)));
  put((int16_t)ORIG(9, 0x4bec, LOHI(FAR_PLANET), OWNER));
  put((int16_t)ORIG(9, 0x4c64, LOHI(FAR_PLANET), OWNER, 0));
  put((int16_t)ORIG(9, 0x4c64, LOHI(FAR_PLANET), OWNER, 1));
  put((int16_t)ORIG(9, 0x4b8e, LOHI(FAR_PLANET)));
  put((int16_t)ORIG(9, 0x4d0e, LOHI(FAR_PLANET), OWNER));
  put((int16_t)ORIG(9, 0x4d56, LOHI(FAR_PLANET), OWNER, 0));
  put((int16_t)ORIG(9, 0x4d56, LOHI(FAR_PLANET), OWNER, 1));
  put((int16_t)ORIG(9, 0x4de8, LOHI(FAR_PLANET), OWNER));
}
static void planet_population_change(unsigned n) {
  (void)n;
  draw_colony();
  const int32_t answer = (int32_t)ORIG(7, 0x46fc, LOHI(FAR_PLANET), 1);
  results();
  put(answer);
  put(PLANET->surface_cargo[3]);
  put(PLANET->installations & 0xff);
}
static void planet_mineral_output(unsigned n) {
  draw_colony();
  const int32_t robots = n % 3 ? -1 : between(0, 3000);
  const bool making_turn = n % 10 != 0;
  put(robots);
  put(making_turn);
  put(g_random_seed_a = (uint32_t)between(1, 2147483562));
  put(g_random_seed_b = (uint32_t)between(1, 2147483398));
  if (making_turn) g_program_flags_a |= FLAG_A_MAKING_TURNS;
  g_fleet_count = 0;
  ORIG(5, 0x3a72, LOHI(FAR_PLANET), OUT_AT, LOHI(robots), 1);
  g_program_flags_a &= (uint8_t)~FLAG_A_MAKING_TURNS;
  results();
  for (int i = 0; i < 3; i++) put(((int32_ua *)LINN(OUT_AT))[i]);
  for (int i = 0; i < 3; i++) put(PLANET->mineral_concentration[i]);
  for (int i = 0; i < 3; i++) put(PLANET->mineral_fraction[i]);
  put(g_random_seed_a);
  put(g_random_seed_b);
}
static void research_level_cost(unsigned n) {
  draw_race();
  const int32_t field = between(0, 5), level = (int32_t)(n % 26);
  const bool slow = chance(30);
  put(field);
  put(level);
  draw_tech();
  put(race()->attrs[8 + field]);
  put(slow);
  g_game_flags = slow ? GAME_SLOW_TECH : 0;
  const uint32_t answer = ORIG(27, 0x1546, (uint16_t)field, (uint16_t)level, OWNER);
  g_game_flags = 0;
  results();
  put((int32_t)answer);
}
static void draw_builder(void) {
  draw_race();
  put(race()->attrs[14]);
  put(race()->trait_bits);
  draw_tech();
  g_current_player = OWNER;
}
static void recompute_design_stats(unsigned n) {
  (void)n;
  draw_builder();
  draw_design();
  ORIG(7, 0x2dbe, LOHI(FAR_DESIGN));
  const struct ShipDesign *d = (const struct ShipDesign *)LINN(DS_DEFAULT_SHIP_DESIGNS);
  results();
  put(d->mass);
  put(d->resources);
  for (int i = 0; i < 3; i++) put(d->minerals[i]);
  put(d->strength);
}
static void design_jam_percent(unsigned n) {
  (void)n;
  draw_builder();
  draw_design();
  results();
  put((int16_t)ORIG(25, 0x2d7c, LOHI(FAR_DESIGN)));
}
static void design_values(unsigned n) {
  (void)n;
  draw_builder();
  draw_design();
  ORIG(7, 0x2dbe, LOHI(FAR_DESIGN));
  results();
  put(ORIG(7, 0x0a0e, LOHI(FAR_DESIGN), OWNER));
  put((int32_t)ORIG(7, 0x079e, LOHI(FAR_DESIGN)));
  put((int16_t)ORIG(7, 0x336a, LOHI(FAR_DESIGN), OWNER, OUT_AT, OUT_AT + 2, OUT_AT + 4));
  for (int i = 0; i < 3; i++) put((int16_t)DS_WORD(OUT_AT + 2 * i));
  put((uint16_t)ORIG(9, 0x55f4, LOHI(FAR_DESIGN), OWNER, OUT_AT));
  put((int16_t)DS_WORD(OUT_AT));
}
static void put_query(uint16_t category, uint8_t item) {
  struct PartQuery *query = (struct PartQuery *)LINN(OUT_AT);
  memset(query, 0, sizeof *query);
  query->part.category = category;
  query->part.item = item;
  put(category);
  put(item);
}
static void check_item_usable(unsigned n) {
  draw_builder();
  put((race()->research_fields = (uint8_t)between(0, 5)));
  put(race()->special_parts = (uint16_t)(rnd() & rnd() & 0xfff));
  const uint16_t category = (uint16_t)(1u << n % 16);
  put_query(category, (uint8_t)between(0, part_kinds(category)));
  const int16_t answer = (int16_t)ORIG(2, 0x50f8, OUT_AT);
  results();
  put(answer);
}
static void part_cost(unsigned n) {
  enum { TERRAFORMING_BIT = 13, PLANETARY_BIT = 15, CHEAPER_PLANETARY = 14 };
  draw_builder();
  unsigned bit = n % 16;
  if (bit == TERRAFORMING_BIT) bit = 0; /* what these cost with bleeding edge depends on a local that is not set */
  const uint16_t category = (uint16_t)(1u << bit);
  put_query(category, (uint8_t)(bit == PLANETARY_BIT ? CHEAPER_PLANETARY : between(0, part_kinds(category) - 1)));
  ORIG(2, 0x50f8, OUT_AT); /* finds the record */
  ORIG(10, 0x7a92, OWNER, OUT_AT, OUT_AT + 16);
  results();
  for (int i = 0; i < 4; i++) put(DS_WORD(OUT_AT + 16 + 2 * i));
  put((g_program_flags_d & FLAG_D_DOUBLED_PRICE) != 0);
}

/* A fleet of player 1 with the first designs of his table; the slot with the engines is number 0. */
enum { FLEET_AT = OUT_AT + 128, FLEET_DESIGNS = 3, ANY_DISTANCE = -1 };
#define FLEET ((struct Fleet *)LINN(FLEET_AT))
#define FLEET_COLUMNS "efficient cargo fuel then for each of 3 designs: ships hull engine engine_count cargo_pods mass"
static struct ShipDesign *fleet_design(int n) { return (struct ShipDesign *)LINN(DS_DEFAULT_SHIP_DESIGNS) + n; }
static void draw_fleet(void) {
  memset(FLEET, 0, sizeof *FLEET);
  FLEET->owner = OWNER;
  FLEET->version = 7;
  DS_WORD(DS_SHIP_DESIGNS + OWNER * 4) = (uint16_t)FAR_DESIGN;
  DS_WORD(DS_SHIP_DESIGNS + OWNER * 4 + 2) = FP_SEG(FAR_DESIGN);
  race()->trait_bits = chance(30);
  put(race()->trait_bits);
  put(FLEET->cargo[between(0, 3)] = (uint32_t)(chance(30) ? 0 : between(0, chance(50) ? 500 : 200000)));
  put(FLEET->fuel = (uint32_t)between(0, chance(70) ? 5000 : 60000));
  for (int n = 0; n < FLEET_DESIGNS; n++) {
    struct ShipDesign *d = fleet_design(n);
    memset(d, 0, sizeof *d);
    d->hull = (uint16_t)between(0, 31);
    d->slot_count = 2;
    d->version = 7;
    d->slots[0].category = 1;
    d->slots[0].item = (uint8_t)between(0, 15);
    d->slots[0].count = (uint8_t)(((const struct HullRecord *)LIN(ORIG(2, 0x507c, d->hull)))->slots[0].count - chance(5));
    d->slots[1].category = 4096;
    d->slots[1].item = 2;
    d->slots[1].count = (uint8_t)between(0, 3);
    d->mass = (uint16_t)(chance(80) ? between(8, 600) : between(600, 30000));
    FLEET->ship_count[n] = (uint16_t)(chance(30) ? 0 : between(1, chance(80) ? 10 : 3000));
    put(FLEET->ship_count[n]);
    put(d->hull);
    put(d->slots[0].item);
    put(d->slots[0].count);
    put(d->slots[1].count);
    put(d->mass);
  }
}
static void fleet_range_figures(unsigned n) {
  (void)n;
  draw_fleet();
  const int32_t warp = between(0, 10), distance = chance(80) ? between(0, 1200) : between(0, 32767);
  put(warp);
  put(distance);
  results();
  put((int32_t)ORIG(10, 0x6312, FLEET_AT, MEM_SEL_DGROUP, 0, (uint16_t)warp, LOHI(distance), 0));
  put((int32_t)ORIG(10, 0x6312, FLEET_AT, MEM_SEL_DGROUP, 0, (uint16_t)warp, LOHI(ANY_DISTANCE), 1));
  put((g_program_flags_a & FLAG_A_RADIATING_ENGINES) != 0);
}
/* The original has no function of its own for this; a fleet of one design without cargo shows it. */
static void fuel_burned(unsigned n) {
  enum { FUEL_USE = 54 };
  (void)n;
  draw_fleet();
  g_length = 0;
  g_line[0] = 0;
  race()->trait_bits = 0;
  memset(FLEET->cargo, 0, sizeof FLEET->cargo);
  memset(FLEET->ship_count, 0, sizeof FLEET->ship_count);
  struct ShipDesign *d = fleet_design(0);
  d->slots[0].count = ((const struct HullRecord *)LIN(ORIG(2, 0x507c, d->hull)))->slots[0].count;
  d->slots[1].count = 0;
  const int32_t ships = FLEET->ship_count[0] = (uint16_t)between(1, chance(60) ? 5 : 2000), warp = between(4, 10);
  const int32_t distance = chance(70) ? between(0, 1200) : between(0, 10000);
  if (chance(50)) d->mass = (uint16_t)between(1, 220);
  put(((const uint16_ua *)LIN(ORIG(2, 0x50a2, d->slots[0].item) + FUEL_USE))[warp]);
  put(distance);
  put(mul32(ships, d->mass));
  results();
  put((int32_t)ORIG(10, 0x6312, FLEET_AT, MEM_SEL_DGROUP, 0, (uint16_t)warp, LOHI(distance), 0));
}

#define BUILDER_COLUMNS "primary_trait traits " TECH_COLUMNS
static const struct { const char *name; void (*emit)(unsigned n); const char *columns; } functions[] = {
    {"random_below", random_below, "a b limit = result new_a new_b"},
    {"distance_squared", distance_squared, "x1 y1 x2 y2 = square"},
    {"route_in_circle", route_in_circle, "x1 y1 x2 y2 x y radius_squared length = answer from to (from and to are 0 when they are not set)"},
    {"password_hash", password_hash, "the bytes of the text (0 to 31 columns, 1 to 255) = hash"},
    {"rate_environment", rate_environment, RACE_COLUMNS " = rating"},
    {"race_points", race_points, RACE_COLUMNS " = points"},
    {"planet_value", planet_value, PLANET_COLUMNS " " RACE_COLUMNS " = percent"},
    {"planet_capacity", planet_capacity, PLANET_COLUMNS " " RACE_COLUMNS " = capacity"},
    {"planet_works", planet_works, PLANET_COLUMNS " " RACE_COLUMNS " energy_tech = full_mines max_mines max_mines_next_year mines_at_work full_factories max_factories "
     "max_factories_next_year factories_at_work full_defenses max_defenses max_defenses_next_year resources_per_year"},
    {"planet_population_change", planet_population_change, PLANET_COLUMNS " " RACE_COLUMNS " = change new_colonists new_rest"},
    {"planet_mineral_output", planet_mineral_output, PLANET_COLUMNS " " RACE_COLUMNS " robots(-1=the mines) making_turn a b = output[3] new_concentration[3] new_fraction[3] new_a new_b"
     " (without colonists the mines give -1; the minerals are also used up)"},
    {"research_level_cost", research_level_cost, "field level " TECH_COLUMNS " research_cost_attribute slow_tech = cost"},
    {"recompute_design_stats", recompute_design_stats, BUILDER_COLUMNS " " DESIGN_COLUMNS " = mass resources minerals[3] armor"},
    {"design_jam_percent", design_jam_percent, BUILDER_COLUMNS " " DESIGN_COLUMNS " = percent"},
    {"design_values", design_values, BUILDER_COLUMNS " " DESIGN_COLUMNS " = design_shield_strength design_battle_rating scanner_range(-1=none) penetrating_range cloak_left steals "
     "design_cloak_percent steals_percent"},
    {"check_item_usable", check_item_usable, BUILDER_COLUMNS " research_field special_parts category item = answer(-1=not for this race)"},
    {"part_cost", part_cost, BUILDER_COLUMNS " category item = minerals[3] resources doubled"},
    {"fleet_range", fleet_range_figures, FLEET_COLUMNS " warp distance = fuel range radiating"},
    {"fuel_burned", fuel_burned, "use distance mass = (tenths + 9) / 10"},
};

static bool wanted(const char *name, int argc, char **argv) {
  if (argc <= 2) return true;
  for (int i = 2; i < argc; i++)
    if (strcmp(argv[i], name) == 0) return true;
  return false;
}

int main(int argc, char **argv) {
  const char *text = getenv("VECTOR_CASES");
  const unsigned cases = text ? (unsigned)atoi(text) : 5000;
  if (argc < 2 || harness_load(EXE) != 0) {
    fprintf(stderr, "usage: emit_vectors DIR [function ...], with the original in " EXE "\n");
    return 1;
  }
  kernel_register();
  gdi_register();
  harness_set_quiet(true);
  harness_set_fp_trap_check(true);
  for (unsigned f = 0; f < sizeof functions / sizeof functions[0]; f++) {
    if (!wanted(functions[f].name, argc, argv)) continue;
    char path[512], temporary[520];
    snprintf(path, sizeof path, "%s/%s.tsv", argv[1], functions[f].name);
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    FILE *out = fopen(temporary, "wb");
    if (!out) {
      perror(temporary);
      return 1;
    }
    fprintf(out, "# %s: %s\n", functions[f].name, functions[f].columns);
    g_rng = 0x5eed0000u + f;
    unsigned written = 0, n = 0;
    for (; written < cases && n < 4 * cases; n++) {
      g_length = 0;
      g_line[0] = 0;
      g_failed = false;
      functions[f].emit(n);
      if (g_failed) continue;
      fprintf(out, "%s\n", g_line);
      written++;
    }
    if (fclose(out) != 0 || rename(temporary, path) != 0 || written < cases) {
      fprintf(stderr, "%s: only %u cases\n", path, written);
      return 1;
    }
    printf("%s: %u cases, %u left out\n", functions[f].name, written, n - written);
    fflush(stdout);
  }
  harness_shutdown();
  return 0;
}
