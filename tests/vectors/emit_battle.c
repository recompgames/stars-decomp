/* Whole battles and bombings for ports (docs/REIMPLEMENTATION.md section 7, level 2): random situations in a real game, played by the original code.
 * Public: this file holds no game bytes; what it writes is local only.
 *
 *   build/emit_battle DIR [battles|bombs|battle_tokens|square_ratings ...]        VECTOR_CASES=n changes the number of cases (600)
 *
 * A file DIR/<name>.bin holds cases, each a uint32 with its length and then little-endian data without padding:
 *   battles, bombs:  state, state after 30:0x24aa (or 7:0x11d0 and 30:0x6e2a), messages (uint32 length, records of the message buffer),
 *                    recordings (uint32 length, the BattleRecords)
 *   battle_tokens:   state, first fleet (uint16 index), sides, players that take part (uint16), then after 30:0x2cb4: count, first and last
 *                    initiative (uint16), the tokens, the generator (two int32)
 *   square_ratings:  state, count (uint16), the tokens, number of ratings (uint16), each: token, square, main_target, enemies (uint16), generator
 *                    before (two int32), rating (int32), generator after (two int32)
 * state: players, planets, fleets, map objects, game flags, next battle id, stale word (uint16), generator (two int32); for each player: struct Player,
 *   16 ship designs, 10 starbase designs (zeros when there are none), 5 battle plans; for each planet: position (uint32), struct Planet, the number
 *   of queue entries (uint16, 0xffff = no queue) and the entries (uint32); for each fleet: struct Fleet; for each map object: struct MapObject.
 * The stale word is the uninitialised local that 30:0x1ae2 reads at the first place of a turn, as the emulated stack had it. */
#include "tests/scenarios/live.h"

#include <stddef.h>

#include "src/pane.h"

enum { PLAYERS = 4, PLANS = 5, SHIP_DESIGNS = 16, BASE_DESIGNS = 10, LEFT_OUT = 0x800000, NOWHERE = 0xffff };

static void play(void)
{
  live_new_game(PLAYERS, 0, 41);
  live_play_turns(PLAYERS, 14);
}
static uint16_t lo(uint32_t at) { return (uint16_t)at; }
static uint16_t hi(uint32_t at) { return (uint16_t)(at >> 16); }
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }
static uint32_t block_of(uint32_t size) { return GlobalLock(GlobalAlloc(0x42, size)); }
static bool g_failed;
#define ORIG(seg, off, ...) call_words((seg), (off), (const uint16_t[]){0, ##__VA_ARGS__} + 1, (int)(sizeof((const uint16_t[]){0, ##__VA_ARGS__}) / 2) - 1)
static uint32_t call_words(uint16_t seg, uint16_t off, const uint16_t *words, int n)
{
  const uint32_t answer = live_call_original(seg, off, words, n);
  if (harness_last_error() != 0) g_failed = true;
  return answer;
}

/* ---- the case that is being made ---- */

static uint8_t *g_out;
static size_t g_used, g_room;
static void put(const void *data, size_t n)
{
  if (g_used + n > g_room) g_out = realloc(g_out, g_room = 2 * (g_used + n));
  if (n != 0) memcpy(g_out + g_used, data, n);
  g_used += n;
}
static void put16(uint32_t v) { uint16_t w = (uint16_t)v; put(&w, 2); }
static void put32(uint32_t v) { put(&v, 4); }
static void put_generator(void) { put32(g_random_seed_a), put32(g_random_seed_b); }

static uint32_t design_address(unsigned player, bool starbase, unsigned n)
{
  uint32_t table = DS_D((uint16_t)((starbase ? DS_SB_DESIGNS : DS_SHIP_DESIGNS) + 4 * player));
  return table == 0 ? 0 : table + n * sizeof(struct ShipDesign);
}
static struct BattlePlan *plan_of(unsigned player, unsigned n) { return (struct BattlePlan *)LIN(DS_D((uint16_t)(DS_BATTLE_PLAN_PTRS + 4 * player))) + n; }
static unsigned planets(void) { return g_planet_count; }
static struct Planet *planet_row(unsigned n) { return (struct Planet *)live_planet(n); }
static struct Fleet *fleet_row(unsigned n) { return LIN(live_fleet(n)); }
static uint16_t g_stale;

static void put_state(void)
{
  static const uint8_t nothing[BASE_DESIGNS * sizeof(struct ShipDesign)];
  put16(PLAYERS), put16(planets()), put16(g_fleet_count), put16(g_map_object_count), put16(g_game_flags), put16(g_next_battle_id), put16(g_stale);
  put_generator();
  for (uint16_t p = 0; p < PLAYERS; p++) {
    put(player_row(p), sizeof(struct Player));
    put(LIN(design_address(p, false, 0)), SHIP_DESIGNS * sizeof(struct ShipDesign));
    put(design_address(p, true, 0) ? LIN(design_address(p, true, 0)) : nothing, sizeof nothing);
    put(plan_of(p, 0), PLANS * sizeof(struct BattlePlan));
  }
  for (unsigned n = 0; n < planets(); n++) {
    const struct Planet *p = planet_row(n);
    put32(planet_position(p->id));
    put(p, sizeof *p);
    if (p->queue == 0) {
      put16(0xffff);
      continue;
    }
    const uint16_t count = FAR_AT(struct ListHeader, p->queue)->count;
    put16(count);
    for (uint16_t k = 0; k < count; k++) put32(PROD_QUEUE_ENTRY(p->queue, k));
  }
  for (unsigned n = 0; n < g_fleet_count; n++) put(fleet_row(n), sizeof(struct Fleet));
  put(LIN(MK_FP(g_map_objects_segment, g_map_objects)), g_map_object_count * sizeof(struct MapObject));
}

/* ---- random situations ---- */

static void make_design(uint32_t at, bool starbase, uint16_t owner)
{
  struct ShipDesign *d = LIN(at);
  static const struct { uint16_t category, items; } parts[] = {{4, 10}, {8, 12}, {16, 24}, {32, 12}, {64, 15}, {128, 8}, {2048, 17}, {2048, 17}, {4096, 11}, {2, 16}};
  uint16_t hull = (uint16_t)(starbase ? 32 + rn(5) : rn(6) == 0 ? 25 + rn(2) : rn(32));
  const struct HullRecord *h = LIN(ORIG(2, 0x507c, hull));
  memset(d, 0, sizeof *d);
  memcpy(d, h, offsetof(struct ShipDesign, version));
  d->hull = hull;
  bool peaceful = rn(3) == 0;
  for (unsigned s = 0; s < 16; s++) {
    unsigned kind = rn(sizeof parts / sizeof parts[0]);
    if (peaceful && (parts[kind].category & 0x30) != 0) kind = 0;
    d->slots[s] = (struct DesignSlot){parts[kind].category, (uint8_t)rn(parts[kind].items), (uint8_t)rn(5)};
    if (parts[kind].category == 2048 && d->slots[s].item == 14 && rn(5)) d->slots[s].item = 5; /* few dampeners */
    if (s == 0 && !starbase) d->slots[s] = (struct DesignSlot){1, (uint8_t)rn(16), (uint8_t)(1 + rn(4))};
  }
  d->version = rn(10) == 0 ? 3 : 7;
  g_current_player = owner;
  ORIG(7, 0x2dbe, lo(at), hi(at));
  g_current_player = NOWHERE;
}
static void some_races(void)
{
  for (uint16_t player = 0; player < PLAYERS; player++) {
    struct Player *p = player_row(player);
    const bool advanced = rn(2);
    for (unsigned f = 0; f < 6; f++) p->tech_levels[f] = (int8_t)(advanced ? rn(27) : rn(12));
    p->attrs[RACE_ATTR_PRIMARY_TRAIT] = (int8_t)(rn(4) == 0 ? PRIMARY_TRAIT_WAR_MONGER : rn(10));
    if (rn(3) == 0) p->trait_bits ^= 1u << 13;
    if (rn(3) == 0) p->trait_bits ^= 1u << 12;
  }
}
static void some_plans(void)
{
  for (unsigned player = 0; player < PLAYERS; player++) {
    g_battle_plan_counts[player] = PLANS;
    for (unsigned n = 0; n < PLANS; n++) {
      struct BattlePlan *p = plan_of(player, n);
      p->flags = (uint8_t)(rn(6) | (rn(2) ? 0x80 : 0));
      p->targets = (uint8_t)(rn(8) | rn(8) << 4);
      if (rn(3) == 0) p->targets = 0x11;
      p->attack_who = (uint8_t)rn(4 + PLAYERS);
    }
    for (unsigned other = 0; other < PLAYERS; other++) player_row((uint16_t)player)->relations[other] = (uint8_t)rn(3);
  }
}
static void some_designs(void)
{
  some_races();
  for (uint16_t player = 0; player < PLAYERS; player++) {
    for (unsigned n = 0; n < SHIP_DESIGNS; n++) make_design(design_address(player, false, n), false, player);
    for (unsigned n = 0; n < BASE_DESIGNS && design_address(player, true, 0) != 0; n++) make_design(design_address(player, true, n), true, player);
  }
}
static void some_learners(void)
{
  for (uint16_t p = 0; p < PLAYERS; p++) {
    struct Player *row = player_row(p);
    row->turn_flags = (uint16_t)(rn(8) == 0 ? 8 : 0);
    row->special_parts = (uint16_t)(rn(2) ? 0 : rnd() & 0xfff);
    row->status_flags &= (uint8_t)~2; /* people hear every message */
    memset(row->tech_progress, 0, sizeof row->tech_progress);
  }
  g_game_flags = (uint16_t)((g_game_flags & ~2) | rn(2) << 1);
}
static void some_planets(void)
{
  for (unsigned n = 0; n < planets(); n++) {
    struct Planet *p = planet_row(n);
    p->owner = rn(4) == 0 ? NOWHERE : (uint16_t)rn(PLAYERS);
    p->flags = (uint8_t)(p->flags & ~2);
    if (p->owner != NOWHERE && design_address(p->owner, true, 0) != 0 && rn(2)) p->flags |= 2;
    p->starbase = rn(BASE_DESIGNS) | (rn(2) ? 0 : 1 + rn(499)) << 4;
    p->surface_cargo[3] = p->owner == NOWHERE ? 0 : 1 + rn(rn(2) ? 60 : 12000);
    for (unsigned k = 0; k < 3; k++) p->surface_cargo[k] = rn(20000);
    uint32_t mines = rn(4) == 0 ? 0 : rn(rn(2) ? 6 : 900), factories = rn(4) == 0 ? 0 : rn(rn(2) ? 6 : 900), defenses = rn(2) ? 0 : 1 + rn(100);
    p->installations = (p->installations & 0xff) | mines << 8 | factories << 20;
    p->installations_2 = (p->installations_2 & ~0xfffu) | defenses;
    for (unsigned axis = 0; axis < 3; axis++) {
      p->env_original[axis] = (uint8_t)rn(101);
      p->env_current[axis] = rn(3) == 0 ? p->env_original[axis] : (uint8_t)rn(101);
    }
    if (p->queue != 0)
      for (uint16_t k = 0; k < FAR_AT(struct ListHeader, p->queue)->count; k++)
        PROD_QUEUE_ENTRY(p->queue, k) = (1 + rn(200)) | rn(26) << 10 | (rn(2) ? 1u : 2u) << 17 | rn(100) << 20;
  }
}
static void fill_fleet(uint32_t at, unsigned slots, unsigned most)
{
  struct Fleet *f = LIN(at);
  for (unsigned n = 0; n < 16; n++) f->ship_count[n] = (uint16_t)(rn(16) < slots ? 1 + rn(rn(2) ? 4 : most) : 0);
  f->ship_count[rn(16)] = 1;
  for (unsigned n = 0; n < 16; n++) f->damage[n] = (uint16_t)(rn(2) ? 0 : (1 + rn(100)) | (1 + rn(499)) << 7);
  f->version = 7;
  f->battle_plan = (uint8_t)rn(PLANS);
  const uint32_t each = ORIG(10, 0x292a, lo(at), hi(at), 2) / 4;
  for (unsigned k = 0; k < 4; k++) f->cargo[k] = each == 0 || rn(3) == 0 ? 0 : rn(each + 1);
  f->fuel = rn(5000);
}
/* The fleets meet at a few places; the ones that stay out are empty or alone. */
static void some_meetings(unsigned i)
{
  const bool crowd = i == 15 /* one takes minutes */, duel = i % 4 == 1;
  const unsigned places = crowd ? 1 : 1 + rn(4), first = rn(planets());
  bool in_space[4];
  for (unsigned k = 0; k < 4; k++) in_space[k] = rn(3) == 0;
  for (unsigned n = 0; n < g_fleet_count; n++) {
    struct Fleet *f = fleet_row(n);
    unsigned k = rn(places);
    f->flags &= 0xe2;
    f->next = 0;
    f->state_flags = rnd() & ~(uint32_t)LEFT_OUT;
    const bool meets = crowd || rn(duel ? 8 : 4) == 0;
    if (!meets) k = rn(planets());
    fill_fleet(live_fleet(n), crowd ? 16 : duel ? 0 : 1 + rn(4), rn(6) ? 40 : 3000);
    if (rn(meets ? 20 : 2) == 0) f->flags |= 4;
    struct Planet *p = planet_row((first + k) % planets());
    f->planet_id = meets && in_space[k] ? NOWHERE : p->id;
    f->xy = meets && in_space[k] ? 0x04330433 + 0x20002 * k : planet_position(p->id);
  }
}
/* Only two fleets of different players are left, and each has one design: the reports about duels. */
static void a_pair(void)
{
  const unsigned a = rn(g_fleet_count), one = rn(3) == 0;
  unsigned b = rn(g_fleet_count);
  for (unsigned k = 0; k < g_fleet_count && fleet_row(b)->owner == fleet_row(a)->owner; k++) b = (b + 1) % g_fleet_count;
  const struct Planet *p = planet_row(rn(planets()));
  const bool in_space = rn(3) != 0;
  for (unsigned n = 0; n < g_fleet_count; n++) {
    struct Fleet *f = fleet_row(n);
    f->flags |= 4;
    if (n != a && n != b) continue;
    f->flags &= (uint8_t)~4;
    f->planet_id = in_space ? NOWHERE : p->id;
    f->xy = in_space ? 0x04330433 : planet_position(p->id);
    memset(f->ship_count, 0, sizeof f->ship_count);
    f->ship_count[rn(16)] = (uint16_t)(one ? 1 : 1 + rn(12));
    if (rn(3)) f->cargo[0] = f->cargo[1] = f->cargo[2] = f->cargo[3] = 0;
  }
}
static void some_situation(unsigned i)
{
  if (i % 4 == 0 || g_failed) some_designs();
  g_failed = false;
  some_plans();
  some_learners();
  some_planets();
  some_meetings(i);
  if (i % 4 == 3 && i != 15) a_pair();
  g_random_seed_a = 1 + rn(2147483562);
  g_random_seed_b = 1 + rn(2147483398);
  g_current_player = NOWHERE;
  g_message_buffer_used = 0;
  g_message_count = 0;
  if (rn(4) == 0 || g_map_object_count > 200) g_map_object_count = 0;
}

/* ---- the files ---- */

static uint32_t g_recordings, g_tokens;
enum { WHOLE_BLOCK = 0xffc8, LAST_PLAYER_BELOW_ENTRY = 2 + 12 };
static bool g_stale_known;
/* 30:0x1ae2 is entered: its BP will be SP - 2. The stale word is a number of a player, but after a battle it can be the number of its tokens. With 18 or more
 * a starbase whose owner attacks everyone or a single player then writes its enemies over the locals of 30:0x24aa, and the original hangs or goes astray:
 * such a case is left out. */
static void note_stale(uint32_t at, void *ud)
{
  enum { FIRST_HARMFUL = 18, ATTACKS_BY_NUMBER = 3 };
  (void)at, (void)ud;
  Regs16 r;
  harness_regs(&r);
  uint16_ua *word = LIN(MK_FP(r.ss, (uint16_t)(r.sp - LAST_PLAYER_BELOW_ENTRY)));
  if (!g_stale_known) g_stale = *word;
  g_stale_known = true;
  const struct Fleet *f = LIN(*(uint32_ua *)LIN(MK_FP(r.ss, (uint16_t)(r.sp + 4))));
  if (*word < FIRST_HARMFUL || f->planet_id == NOWHERE) return;
  const struct Planet *p = planet_row(f->planet_id);
  if ((p->flags & 2) == 0 || (plan_of(p->owner, 0)->attack_who & 15) < ATTACKS_BY_NUMBER) return;
  *word = 0;
  g_failed = true;
}
static void put_messages(void)
{
  put32(g_message_buffer_used);
  put(LIN(g_message_buffer), g_message_buffer_used);
}
static void battles(unsigned i)
{
  some_situation(i);
  g_battles = g_battles_end = g_recordings;
  g_battles_of_turn = 0;
  g_next_battle_id = (uint16_t)(1 + rn(200));
  *FAR_AT(uint16_ua, g_recordings) = 0xffff;
  g_stale = 0;
  g_stale_known = false;
  const size_t start = g_used;
  put_state();
  const uint32_t entry = desc_base(SEG_SEL(30)) + 0x1ae2;
  harness_trace(entry, entry + 1, note_stale, NULL);
  ORIG(30, 0x24aa, 0);
  harness_trace(0, 0, NULL, NULL);
  memcpy(g_out + start + 6 * 2, &g_stale, 2);
  if (FP_SEG(g_battles_end) != FP_SEG(g_recordings) || g_message_buffer_used > 0xf000) g_failed = true; /* more than one block of recordings */
  put_state();
  put_messages();
  const uint32_t size = g_failed ? 0 : FP_OFF(g_battles_end) - FP_OFF(g_recordings);
  put32(size);
  put(LIN(g_recordings), size);
}
static void bombs(unsigned i)
{
  some_situation(i);
  for (uint16_t player = 0; player < PLAYERS; player++) {
    unsigned kind = rn(5);
    for (unsigned n = 0; n < SHIP_DESIGNS; n++) {
      struct ShipDesign *d = LIN(design_address(player, false, n));
      for (unsigned s = 1; s < d->slot_count && s < 16; s++)
        if (rn(3)) d->slots[s] = (struct DesignSlot){64, (uint8_t)(kind == 0 ? 9 : kind == 1 ? 10 + rn(5) : kind == 2 ? rn(9) : rn(15)), (uint8_t)(1 + rn(4))};
    }
  }
  for (unsigned n = 0; n < planets(); n++)
    if (rn(6)) planet_row(n)->flags &= (uint8_t)~2;
  put_state();
  ORIG(7, 0x11d0);
  ORIG(30, 0x6e2a);
  put_state();
  put_messages();
  put32(0);
}

/* A ring of fleets with tokens, made by the original; the number of tokens is the result. */
static unsigned muster(unsigned i, bool keep)
{
  some_situation(i == 15 ? 16 : i);
  ORIG(7, 0x11d0);
  unsigned n = rn(g_fleet_count), best = n, most = 0;
  for (unsigned k = 0; k < g_fleet_count; k++) { /* the largest ring */
    uint32_t first = live_fleet(k), at = first;
    unsigned size = 0;
    if (fleet_row(k)->next == 0) continue;
    do size++, at = ((struct Fleet *)LIN(at))->next;
    while (at != first);
    if (size > most) most = size, best = k;
  }
  n = best;
  uint16_t players = 0, sides = 0;
  const uint32_t first = live_fleet(n);
  uint32_t at = first;
  if (fleet_row(n)->next == 0) return 0;
  do {
    struct Fleet *f = LIN(at);
    if (rn(8)) f->flags |= 1;
    if (rn(12) == 0) f->state_flags |= LEFT_OUT;
    players |= (uint16_t)(1u << f->owner);
    at = f->next;
  } while (at != first);
  if (rn(2) && fleet_row(n)->planet_id != NOWHERE) {
    const struct Planet *p = planet_row(fleet_row(n)->planet_id);
    if (p->owner != NOWHERE) players |= (uint16_t)(1u << p->owner);
  }
  for (uint16_t p = players; p != 0; p >>= 1) sides += p & 1;
  if (keep) put_state(), put16(n), put16(sides), put16(players);
  memset(LINN(room(0)), 0, 256);
  memset(LIN(g_tokens), 0, 256 * sizeof(struct BattleToken));
  g_battle_tokens = g_tokens;
  g_battles_end = g_recordings;
  g_battle_salvage = 0;
  ORIG(30, 0x2cb4, lo(first), hi(first), (uint16_t)(sides * (sides - 1) / 2), players, room(0), room(0x100), room(0x102));
  return g_battle_token_count;
}
static void battle_tokens(unsigned i)
{
  const unsigned count = muster(i, true);
  if (count == 0) g_failed = true;
  put16(count), put16(DS_W(room(0x100))), put16(DS_W(room(0x102)));
  put(LIN(g_tokens), count * sizeof(struct BattleToken));
  put_generator();
}
static void square_ratings(unsigned i)
{
  enum { RATINGS = 25 };
  const unsigned count = muster(i, false);
  if (count < 2) {
    g_failed = true;
    return;
  }
  for (unsigned n = 0; n < count; n++) {
    struct BattleToken *t = (struct BattleToken *)LIN(g_tokens) + n;
    t->square = i % 3 == 0 ? (uint8_t)(rn(10) << 4 | rn(10)) : (uint8_t)((3 + rn(4)) << 4 | (3 + rn(4)));
    if (rn(12) == 0) t->flags &= (uint16_t)~1u;
    if (t->kind != 1) t->flags = (uint16_t)((t->flags & 0x3fff) | rn(4) << 14);
    if (rn(3) == 0) t->shields = (uint16_t)(rn(2) ? 0 : rn(60));
    if (rn(3) == 0) t->tactic_and_role = (uint8_t)((t->tactic_and_role & 0xf0) | rn(6));
  }
  put_state();
  put16(count);
  put(LIN(g_tokens), count * sizeof(struct BattleToken));
  put16(RATINGS);
  for (unsigned k = 0; k < RATINGS; k++) {
    const uint16_t n = (uint16_t)rn(count), square = (uint16_t)(rn(10) << 4 | rn(10)), main_target = (uint16_t)rn(2), enemies = (uint16_t)(rn(3) ? 15 : rn(16));
    const uint32_t at = g_tokens + n * (uint32_t)sizeof(struct BattleToken);
    put16(n), put16(square), put16(main_target), put16(enemies);
    put_generator();
    put32(ORIG(30, 0x3966, lo(at), hi(at), square, main_target, enemies));
    put_generator();
  }
}

static const struct { const char *name; void (*emit)(unsigned); unsigned part; } kinds[] = {
    {"battles", battles, 1}, {"bombs", bombs, 1}, {"battle_tokens", battle_tokens, 2}, {"square_ratings", square_ratings, 5}};

int main(int argc, char **argv)
{
  const char *text = getenv("VECTOR_CASES");
  const unsigned cases = text ? (unsigned)atoi(text) : 600;
  if (argc < 2) {
    fprintf(stderr, "usage: emit_battle DIR [name ...]\n");
    return 1;
  }
  g_live_seg = 30;
  g_live_play = play;
  if (live_run() != 0) return 1;
  g_recordings = block_of(WHOLE_BLOCK);
  g_tokens = block_of(260 * sizeof(struct BattleToken));
  for (unsigned k = 0; k < sizeof kinds / sizeof kinds[0]; k++) {
    bool wanted = argc == 2;
    for (int a = 2; a < argc; a++) wanted |= strcmp(argv[a], kinds[k].name) == 0;
    if (!wanted) continue;
    char path[512];
    snprintf(path, sizeof path, "%s/%s.bin", argv[1], kinds[k].name);
    FILE *out = fopen(path, "wb");
    if (!out) return perror(path), 1;
    g_live_rng = 0x5eed1000u + k;
    g_failed = true; /* new designs */
    unsigned written = 0, n = 0;
    for (; written < cases / kinds[k].part && n < 4 * cases; n++) {
      g_used = 0;
      kinds[k].emit(n);
      if (g_failed) continue;
      const uint32_t size = (uint32_t)g_used;
      fwrite(&size, 4, 1, out);
      fwrite(g_out, 1, g_used, out);
      written++;
    }
    if (fclose(out) != 0) return perror(path), 1;
    printf("%s: %u cases, %u left out\n", kinds[k].name, written, n - written);
    fflush(stdout);
  }
  _exit(0); /* the leak check of the sanitizer has nothing to say about the harness */
}
