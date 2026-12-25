/* Golden games: the original makes a game from a definition file and then many turns, and every year is saved with the state of the random generator.
 * Public: this file and tests/golden_defs/ hold no game bytes; what they produce goes to tests/golden/ (git-ignored).
 *
 *   build/tests/tests_scenarios_test_golden_games                 (make test) three years of two games in build/golden_check/, also with the C
 *   build/tests/tests_scenarios_test_golden_games GAME ...        the original plays; writes tests/golden/GAME/
 *   build/tests/tests_scenarios_test_golden_games --replay GAME   the C makes each turn from the saved files and state of the year before: every file must be
 *                                                                 the same as the saved one. Prints what happened in the game, too
 *   build/tests/tests_scenarios_test_golden_games --decomp GAME   the C plays the whole game, computer players too. Their orders files can differ: some of
 *                                                                 their waypoints hold what was on the stack. Their C reads words at odd addresses:
 *                                                                 build without -fsanitize=alignment for this
 *
 * tests/golden_defs/games.txt lists the games: name, years, 1 = the computer players play before each turn, 2 = people play: their orders files are
 * tests/golden/GAME/orders/year_N/GOLD.X1 ..., and the game starts from the host file orders/GOLD.HST instead of the one that was made. A port writes
 * both (stars-recomp-go, docs/GOLDEN_GAMES.md) from year_0; until they are there only year_0 is made. GAME.def is the definition file that the
 * original reads (docs/reimplementation/new-game.md section 11). It can neither make the first player a computer player nor name the kinds 4 and 5, so
 * GAME.players may change players when create_game starts, before anything has been made: "player kind level own|table"; own = the race of the race file,
 * table = the race the program has for that kind and level.
 * Race files: Tn.R1 is the standard race 0 (Humanoid) with primary trait n, and with less growth when its points would be negative. The original
 * writes them, as its race wizard does.
 *
 * tests/golden/GAME/
 *   year_N/     all files of the game after N turns, with the orders files (.X1 ...) that the computer players made in that year; the race files are in year_0
 *   state.tsv   year, draws, a, b: before the turn from year N to N + 1 (after the computer players); then the same three before the computer players.
 *               The last year has no turn: its state is the one after the last turn. draws counts from the seed.
 *   stages.tsv  year, phase, stage, draws, a, b: the state after each stage that drew numbers. phase create, ai (stage = the player), turn (stage = the
 *               function that generate_turn calls). A stage that is not listed drew nothing.
 *   draws.tsv   year, phase, draw, limit, result, stage, caller: the single draws. Of a run of draws with the same limit and caller only the first 40
 *               are listed (the hits of a salvo of torpedoes can be thousands); the number of the next draw shows how long it was. */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "harness/commdlg_thunks.h"
#include "harness/difftest.h"
#include "harness/gdi_thunks.h"
#include "harness/harness.h"
#include "harness/kernel_thunks.h"
#include "harness/toolhelp_win87em_thunks.h"
#include "harness/user_thunks.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/user.h"
#include "runtime/vfs.h"
#include "src/stars.h"
#include "test.h"

#define EXE "original/stars26i.exe"
#define DEFS "tests/golden_defs"
#define FOLDER "C:\\STARS"
#define BASE "GOLD" /* every definition names this file */
enum { RANDOM_SEG = 8, RANDOM_OFF = 0x8730, CREATE_SEG = 15, CREATE_OFF = 0x1334, DEFINITION_OFF = 0x39d4, TURN_SEG = 22, TURN_END = 0x0e92, MOST_OF_A_RUN = 40 };

static const char *g_game, *g_out;
static int g_years, g_computers;
static bool g_decomp, g_replay, g_done;
static unsigned g_differences;

/* ---- files ---- */

static uint8_t *read_disk(const char *path, size_t *length) {
  FILE *fp = fopen(path, "rb");
  if (!fp) return NULL;
  fseek(fp, 0, SEEK_END);
  *length = (size_t)ftell(fp);
  rewind(fp);
  uint8_t *data = calloc(1, *length + 1);
  if (fread(data, 1, *length, fp) != *length) abort();
  fclose(fp);
  return data;
}
/* The original's run writes a file, the run of the C compares it. */
static void save(const char *path, const void *data, size_t length) {
  if (g_decomp) {
    size_t have = 0;
    uint8_t *old = read_disk(path, &have);
    size_t at = 0;
    while (old && at < have && at < length && old[at] == ((const uint8_t *)data)[at]) at++;
    if ((!old || have != length || at < length) && g_differences++ < 10)
      fprintf(stderr, "golden games: %s differs at %zu (sizes %zu and %zu)\n", path, at, old ? have : 0, length);
    free(old);
    return;
  }
  FILE *fp = fopen(path, "wb");
  if (!fp || fwrite(data, 1, length, fp) != length || fclose(fp) != 0) {
    perror(path);
    exit(3);
  }
}
static void make_folder(const char *path) {
  if (!g_decomp && mkdir(path, 0777) != 0 && errno != EEXIST) {
    perror(path);
    exit(3);
  }
}
static void save_file(const char *name, int is_dir, uint32_t size, void *folder) {
  char from[64], to[512];
  const uint8_t *data;
  size_t length;
  const size_t n = strlen(name);
  const bool of_game = strncmp(name, BASE ".", sizeof BASE) == 0, race = n > 3 && strcmp(name + n - 3, ".R1") == 0;
  if (is_dir || (!of_game && !race)) return;
  if (g_replay && strncmp(name, BASE ".H", sizeof BASE + 1) == 0 && name[sizeof BASE + 1] != 'S') return; /* the computer players write their history files */
  snprintf(from, sizeof from, FOLDER "\\%s", name);
  if (vfs_get(from, &data, &length) != 0 || length != size) return;
  snprintf(to, sizeof to, "%s/%s", (const char *)folder, name);
  save(to, data, length);
}
static void save_year(int year) {
  char folder[256];
  snprintf(folder, sizeof folder, "%s/%s/year_%d", g_out, g_game, year);
  make_folder(folder);
  vfs_list(FOLDER, save_file, folder);

}
/* A table that is written at the end. */
struct Table { char *text; size_t length, room; };
static struct Table g_state, g_stages, g_draws;
#define ADD(table, ...) do { \
    if ((table)->room - (table)->length < 512 && !((table)->text = realloc((table)->text, (table)->room = 2 * (table)->room + 4096))) abort(); \
    (table)->length += (size_t)snprintf((table)->text + (table)->length, (table)->room - (table)->length, __VA_ARGS__); \
  } while (0)
static void save_table(const struct Table *table, const char *name) {
  char path[256];
  snprintf(path, sizeof path, "%s/%s/%s.tsv", g_out, g_game, name);
  save(path, table->text, table->length);
}

/* ---- the random generator is watched ---- */

static int g_year;
static const char *g_phase = "create";
static uint32_t g_drawn;                  /* since the seed */
static uint32_t g_expected_a, g_expected_b; /* the state after the last draw */
static char g_stage[80];                  /* of the last draw */
static uint32_t g_stage_place;
static bool g_overridden;

/* The function that holds an address of the program. */
static const char *function_at(uint16_t seg, uint16_t off) {
  static char unknown[16];
  const DtEntry *best = NULL;
  for (unsigned i = 0; i < dt_registry_count; i++) {
    const DtEntry *e = &dt_registry[i];
    if (e->seg == seg && e->off <= off && (!best || e->off > best->off)) best = e;
  }
  if (best) return best->name;
  snprintf(unknown, sizeof unknown, "%u:%04x", seg, off);
  return unknown;
}
static uint16_t stack_word(uint16_t ss, uint16_t at) { return *(const uint16_ua *)LIN(MK_FP(ss, at)); }
/* The function that the far or near call before a return address calls. */
static const char *called_before(uint16_t seg, uint16_t off) {
  const uint8_t *code = LIN(MK_FP(SEG_SEL(seg), (uint16_t)(off - 5)));
  if (code[0] == 0x9a) return function_at((uint16_t)((code[3] | code[4] << 8) >> 3), (uint16_t)(code[1] | code[2] << 8));
  if (code[2] == 0xe8) return function_at(seg, (uint16_t)(off + (code[3] | code[4] << 8)));
  return "generate_turn";
}
/* The stage of the turn: the outermost call out of generate_turn, found along the frames of the stack. */
static uint32_t find_stage(const Regs16 *r, char *stage, size_t room) {
  uint32_t place = 0;
  uint16_t seg = stack_word(r->ss, (uint16_t)(r->sp + 2)) >> 3, off = stack_word(r->ss, r->sp), bp = r->bp;
  for (int depth = 0; depth < 40; depth++) {
    if (seg == TURN_SEG && off < TURN_END) place = off;
    const uint16_t next = stack_word(r->ss, bp & 0xfffe);
    off = stack_word(r->ss, (uint16_t)((bp & 0xfffe) + 2));
    seg = stack_word(r->ss, (uint16_t)((bp & 0xfffe) + 4)) >> 3;
    if ((next & 0xfffe) <= (bp & 0xfffe)) break;
    bp = next;
  }
  snprintf(stage, room, "%s", place != 0 ? called_before(TURN_SEG, (uint16_t)place) : "generate_turn");
  return place;
}
static void end_stage(void) {
  if (g_stage[0] == 0) return;
  ADD(&g_stages, "%d\t%s\t%s\t%u\t%u\t%u\n", g_year, g_phase, g_stage, g_drawn, g_expected_a, g_expected_b);
  g_stage[0] = 0;
}
static uint32_t next_value(uint32_t v, uint32_t multiplier, uint32_t modulus) { return (uint32_t)((uint64_t)v * multiplier % modulus); }

static void change_players(void);
/* Called at the entry of random_below. */
static void on_draw(const Regs16 *r) {
  if (g_done) return; /* the program ends */
  char stage[80];
  uint32_t place = 0;
  const uint16_t seg = stack_word(r->ss, (uint16_t)(r->sp + 2)) >> 3, off = stack_word(r->ss, r->sp);
  const int16_t limit = (int16_t)stack_word(r->ss, (uint16_t)(r->sp + 4));
  if (g_random_seed_a != g_expected_a || g_random_seed_b != g_expected_b) { /* the generator was seeded */
    if (g_phase[0] != 'c') {
      fprintf(stderr, "golden games: %s: the generator was seeded in year %d\n", g_game, g_year);
      exit(3);
    }
    g_drawn = 0;
    g_stage[0] = 0;
    ADD(&g_stages, "%d\t%s\tseed_random\t0\t%u\t%u\n", g_year, g_phase, g_random_seed_a, g_random_seed_b);
  }
  if (g_phase[0] == 't' && !g_decomp) place = find_stage(r, stage, sizeof stage);
  else if (g_phase[0] == 'a') snprintf(stage, sizeof stage, "%u", g_current_player);
  else snprintf(stage, sizeof stage, "%s", function_at(seg, off));
  if (strcmp(stage, g_stage) != 0 || place != g_stage_place) end_stage();
  strcpy(g_stage, stage);
  g_stage_place = place;
  g_expected_a = next_value(g_random_seed_a, 40014, 2147483563);
  g_expected_b = next_value(g_random_seed_b, 40692, 2147483399);
  g_drawn++;
  static uint32_t run, run_place;
  static int16_t run_limit;
  const uint32_t from = (uint32_t)seg << 16 | off;
  run = from == run_place && limit == run_limit ? run + 1 : 1;
  run_place = from;
  run_limit = limit;
  if (!g_decomp && run <= MOST_OF_A_RUN) {
    int64_t number = (int64_t)g_expected_a - g_expected_b;
    if (number < 1) number += 2147483562;
    ADD(&g_draws, "%d\t%s\t%u\t%d\t%d\t%s\t%s\n", g_year, g_phase, g_drawn, limit, limit > 0 ? (int)(number % limit) : 0, stage, function_at(seg, off));
  }
}
/* The original draws the first number of create_game before it looks at the players. */
static void on_random_below(uint32_t lin, void *ud) {
  (void)lin, (void)ud;
  Regs16 r;
  harness_regs(&r);
  const uint16_t seg = stack_word(r.ss, (uint16_t)(r.sp + 2)) >> 3, off = stack_word(r.ss, r.sp);
  if (!g_overridden && seg == CREATE_SEG && off >= CREATE_OFF && off < DEFINITION_OFF) change_players();
  on_draw(&r);
}
/* The same for the run of the C, in which create_game itself is watched. */
uint16_t random_below(int16_t limit);
static uint32_t c_random_below(uint16_t ss, uint16_t sp, Regs16 *regs) {
  (void)regs;
  const Regs16 r = {.ss = ss, .sp = sp, .bp = sp};
  on_draw(&r);
  return random_below((int16_t)DT_ARG16(ss, sp, 4));
}
uint16_t create_game(uint16_t only_files);
static uint32_t c_create_game(uint16_t ss, uint16_t sp, Regs16 *regs) {
  (void)regs;
  change_players();
  return create_game(DT_ARG16(ss, sp, 4));
}

/* What happens in a game, by the numbers of the messages that the turns send in a replay. Messages to computer players are counted too, though the
 * turn files do not hold them. */
static const struct { const char *name; uint16_t ranges[5][2]; } events[] = {
    {"battles", {{126, 126}, {141, 142}, {145, 168}, {275, 278}, {324, 324}}}, {"wreckage", {{239, 241}, {314, 315}}},
    {"bombs", {{96, 115}, {143, 144}, {302, 302}, {358, 381}}}, {"landings", {{1, 13}}}, {"mines hit", {{197, 204}, {351, 351}, {354, 354}}},
    {"mines detonated", {{352, 353}, {355, 356}}}, {"mines swept", {{190, 190}, {194, 194}, {244, 244}}}, {"packets flung", {{211, 212}}},
    {"packets arrived", {{213, 218}, {305, 308}, {326, 326}}}, {"stargates", {{222, 238}, {327, 327}, {350, 350}}},
    {"trader", {{192, 192}, {264, 271}, {280, 280}, {304, 304}, {335, 336}}}, {"comets", {{131, 138}}}};
static unsigned g_messages[512];
uint16_t add_message(uint16_t player, uint16_t id, uint16_t subject, uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3, uint16_t v4, uint16_t v5, uint16_t v6);
static uint32_t c_add_message(uint16_t ss, uint16_t sp, Regs16 *regs) {
  (void)regs;
  uint16_t a[10];
  for (unsigned i = 0; i < 10; i++) a[i] = DT_ARG16(ss, sp, 4 + 2 * i);
  g_messages[a[1] & 511]++;
  return add_message(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]);
}
static void print_events(void) {
  printf("| %s |", g_game);
  for (unsigned i = 0; i < sizeof events / sizeof events[0]; i++) {
    unsigned count = 0;
    for (unsigned k = 0; k < 5; k++)
      for (uint16_t id = events[i].ranges[k][0]; id != 0 && id <= events[i].ranges[k][1]; id++) count += g_messages[id];
    printf(" %u %s |", count, events[i].name);
  }
  printf("\n");
}

/* ---- the game ---- */

static struct { int player, kind, level; bool own_race; struct Player race; } g_changes[16];
static int g_change_count;

static void change_players(void) {
  g_overridden = true;
  for (int i = 0; i < g_change_count; i++) {
    struct Player *row = player_row((uint16_t)g_changes[i].player);
    row->status_flags = (uint8_t)((row->status_flags & ~(PLAYER_AI_KIND_MASK | PLAYER_AI_LEVEL_MASK)) | PLAYER_STATUS_COMPUTER | g_changes[i].kind << 5 | g_changes[i].level << 2);
    if (g_changes[i].own_race) continue;
    const size_t from = offsetof(struct Player, env_center), to = offsetof(struct Player, special_parts);
    memcpy((uint8_t *)row + from, (const uint8_t *)&g_changes[i].race + from, to - from);
  }
}
#define ORIG(seg, off, ...) rt_call_words((seg), (off), (const uint16_t[]){0, ##__VA_ARGS__} + 1, (int)(sizeof((const uint16_t[]){0, ##__VA_ARGS__}) / 2) - 1)
static uint16_t rt_call_words(uint16_t seg, uint16_t off, const uint16_t *words, int n) { return (uint16_t)rt_call_far(MK_FP(SEG_SEL(seg), off), FAR_CDECL, words, n); }

static void read_changes(void) {
  char path[256], race[16];
  snprintf(path, sizeof path, DEFS "/%s.players", g_game);
  FILE *fp = fopen(path, "r");
  if (!fp) return;
  int player, kind, level;
  while (fscanf(fp, "%d %d %d %15s", &player, &kind, &level, race) == 4) {
    g_changes[g_change_count].player = player;
    g_changes[g_change_count].kind = kind;
    g_changes[g_change_count].level = level;
    g_changes[g_change_count].own_race = strcmp(race, "own") == 0;
    if (g_changes[g_change_count].own_race) { /* the kind 7 has no races in the table */
      g_change_count++;
      continue;
    }
    const uint16_t words[] = {(uint16_t)kind, (uint16_t)level};
    const uint32_t table = rt_call_far(MK_FP(SEG_SEL(15), 0x694a), FAR_CDECL, words, 2);
    memcpy(&g_changes[g_change_count++].race, LIN(table), sizeof(struct Player));
  }
  fclose(fp);
}
/* What save_race_file does after its dialog. */
static void write_race_files(void) {
  enum { RACES = 10, RACE_FILE = 5, NOBODY = 0xffff };
  struct Player *race = (struct Player *)LINN(DS_CHOSEN_RACE);
  for (int trait = 0; trait < RACES; trait++) {
    memcpy(race, LINN(DS_STANDARD_RACES), sizeof *race);
    race->attrs[RACE_ATTR_PRIMARY_TRAIT] = (int8_t)trait;
    while ((int16_t)ORIG(28, 0x2d30, DS_CHOSEN_RACE) < 0) race->growth_rate--;
    snprintf((char *)LINN(DS_TEXT_BUFFER), 16, "T%d.R1", trait);
    if (ORIG(14, 0x538c, RACE_FILE, NOBODY, DS_TEXT_BUFFER) == 0) exit(3);
    ORIG(14, 0x32a0, DS_CHOSEN_RACE, 0);
    ORIG(14, 0x579a, BLK_END, 0, 0, 0);
    ORIG(14, 0x31c2);
  }
}
/* A line of the saved state.tsv: draws, a, b before the turn, and the same before the computer players. */
static void read_state(int year, unsigned state[6]) {
  char path[256], line[256];
  int found = -1;
  snprintf(path, sizeof path, "%s/%s/state.tsv", g_out, g_game);
  FILE *fp = fopen(path, "r");
  while (fp && found != year && fgets(line, sizeof line, fp))
    if (sscanf(line, "%d %u %u %u %u %u %u", &found, &state[0], &state[1], &state[2], &state[3], &state[4], &state[5]) != 7) found = -1;
  if (found != year) {
    fprintf(stderr, "golden games: no year %d in %s\n", year, path);
    exit(3);
  }
  fclose(fp);
}
/* Puts the saved files of a year in place, and the state of the generator before its turn. */
static void go_to_year(int year) {
  char path[256], name[32];
  unsigned state[6] = {0};
  for (int player = 0; player <= 16; player++)
    for (const char *kind = player == 0 ? "S" : "MXH"; *kind != 0; kind++) {
      if (player == 0) snprintf(name, sizeof name, BASE ".HST");
      else snprintf(name, sizeof name, BASE ".%c%d", *kind, player);
      snprintf(path, sizeof path, "%s/%s/year_%d/%s", g_out, g_game, year, name);
      size_t length;
      uint8_t *data = read_disk(path, &length);
      snprintf(path, sizeof path, FOLDER "\\%s", name);
      vfs_unlink(path);
      if (data && vfs_put(path, data, length) != 0) exit(3);
      free(data);
    }
  read_state(year, state);
  g_drawn = state[0];
  g_random_seed_a = g_expected_a = state[1];
  g_random_seed_b = g_expected_b = state[2];
}
/* Puts a file of the orders folder in place; false when it is not there. */
static bool give_file(const char *folder, const char *name) {
  char path[256], guest[64];
  size_t length;
  snprintf(path, sizeof path, "%s/%s/orders/%s%s", g_out, g_game, folder, name);
  uint8_t *data = read_disk(path, &length);
  if (!data) return false;
  snprintf(guest, sizeof guest, FOLDER "\\%s", name);
  vfs_unlink(guest);
  if (vfs_put(guest, data, length) != 0) exit(3);
  free(data);
  return true;
}
static void give_orders(int year) {
  char folder[32], name[32];
  snprintf(folder, sizeof folder, "year_%d/", year);
  for (int player = 1; player <= g_player_count; player++) {
    snprintf(name, sizeof name, BASE ".X%d", player);
    (void)give_file(folder, name);
  }
}
static void begin_phase(const char *phase) {
  end_stage();
  g_phase = phase;
}
static void play(void) {
  char path[256];
  size_t length;
  snprintf(path, sizeof path, DEFS "/%s.def", g_game);
  uint8_t *definition = read_disk(path, &length);
  if (!definition || vfs_put(FOLDER "\\GAME.DEF", definition, length) != 0) exit(3);
  free(definition);
  read_changes();
  write_race_files();
  strcpy((char *)LINN(DS_RACE_FILE_NAME), "GAME.DEF");
  g_expected_a = 0;
  const uint16_t made = ORIG(CREATE_SEG, DEFINITION_OFF, DS_RACE_FILE_NAME);
  if (made == 0 || g_expected_a == 0) {
    fprintf(stderr, "golden games: %s was not created\n", g_game);
    exit(3);
  }
  begin_phase("ai");
  ADD(&g_state, "year\tdraws\ta\tb\tdraws_before_ai\ta_before_ai\tb_before_ai\n");
  if (g_computers == 2 && !give_file("", BASE ".HST")) {
    fprintf(stderr, "golden games: %s has no orders yet, only year 0 is made\n", g_game);
    g_years = 0;
  }
  for (g_year = 0;; g_year++) {
    const uint32_t draws = g_drawn, a = g_random_seed_a, b = g_random_seed_b;
    if (g_computers == 1 && g_year < g_years && !g_replay) ORIG(4, 0x39f8);
    if (g_computers == 2 && g_year < g_years) give_orders(g_year);
    save_year(g_year);
    if (g_replay) {
      unsigned state[6] = {0};
      read_state(g_year, state);
      if ((state[3] != draws || state[4] != a || state[5] != b) && g_differences++ < 10) fprintf(stderr, "golden games: %s: year %d has another state\n", g_game, g_year);
      go_to_year(g_year);
    }
    ADD(&g_state, "%d\t%u\t%u\t%u\t%u\t%u\t%u\n", g_year, g_drawn, g_random_seed_a, g_random_seed_b, draws, a, b);
    if (g_year == g_years) break;
    begin_phase("turn");
    if (ORIG(TURN_SEG, 0) == 0 || g_current_turn != g_year + 1) {
      fprintf(stderr, "golden games: %s: no turn after year %d\n", g_game, g_year);
      exit(3);
    }
    for (uint16_t p = 0; p < g_player_count; p++)
      if ((player_row(p)->turn_flags & (PLAYER_TURN_KEY_PROBLEM | PLAYER_TURN_SHAREWARE)) != 0) {
        fprintf(stderr, "golden games: %s: player %u is treated as one without a key\n", g_game, p);
        exit(3);
      }
    begin_phase("ai");
  }
  if (!g_replay) save_table(&g_state, "state");
  if (!g_decomp) save_table(&g_stages, "stages");
  if (!g_decomp) save_table(&g_draws, "draws");
  g_done = true;
}
static bool hook(void) {
  static bool ran;
  if (ran) return false;
  ran = true;
  const uint32_t entry = desc_base(SEG_SEL(RANDOM_SEG)) + RANDOM_OFF;
  if (!g_decomp) harness_trace(entry, entry + 1, on_random_below, NULL);
  play();
  harness_trace(0, 0, NULL, NULL);
  harness_abort_run();
  return false;
}

/* One game in this process: the runtime cannot be started twice. */
static int run_here(void) {
  size_t length;
  uint8_t *image = read_disk(EXE, &length);
  if (!image || harness_load(EXE) != 0 || gdi_init() != 0 || user_init() != 0 || kernel_load(image, length) != 0) return 1;
  free(image);
  mem_local_init(harness_stack_top(), (uint16_t)(harness_stack_top() + 8192u));
  kernel_register();
  gdi_register();
  user_register();
  commdlg_register();
  toolhelp_win87em_register();
  rt_clock_set(1995, 6, 15, 12, 0, 0);
  harness_set_strict(true);
  rt_set_mode(g_decomp ? RT_MODE_DECOMP : RT_MODE_ORIGINAL);
  if (g_decomp) {
    difftest_register(&(DtEntry){RANDOM_SEG, RANDOM_OFF, "random_below", FAR_CDECL, c_random_below, 1});
    difftest_register(&(DtEntry){CREATE_SEG, CREATE_OFF, "create_game", FAR_CDECL, c_create_game, 1});
    if (g_replay) difftest_register(&(DtEntry){6, 0x7344, "add_message", FAR_CDECL, c_add_message, 1});
    if (difftest_divert_decomp() < 100) return 1;
  }
  user_wait_hook = hook;
  harness_call(MEM_SEL_SEG(34), 0x001A, HCONV_CDECL, NULL, 0, NULL);
  if (g_differences != 0) fprintf(stderr, "golden games: %s: %u files differ\n", g_game, g_differences);
  if (g_done) printf("%s: %d years, %u draws%s\n", g_game, g_years, g_drawn, g_decomp ? g_differences ? ", NOT the same in C" : g_replay ? ", every turn the same in C" : ", the same in C" : "");
  if (g_done && g_replay) print_events();
  return g_done && g_differences == 0 ? 0 : 2;
}
/* years: 0 = as in the list. */
static int run(const char *game, const char *out, int years, bool decomp, bool replay) {
  char line[128], name[64], path[256];
  fflush(NULL);
  const pid_t pid = fork();
  if (pid == 0) {
    FILE *list = fopen(DEFS "/games.txt", "r");
    while (list && fgets(line, sizeof line, list))
      if (line[0] != '#' && sscanf(line, "%63s %d %d", name, &g_years, &g_computers) == 3 && strcmp(name, game) == 0) break;
    if (!list || feof(list)) {
      fprintf(stderr, "golden games: %s is not in " DEFS "/games.txt\n", game);
      _exit(3);
    }
    if (years != 0) g_years = years;
    g_game = game;
    g_out = out;
    g_decomp = decomp;
    g_replay = replay;
    make_folder(out);
    snprintf(path, sizeof path, "%s/%s", out, game);
    make_folder(path);
    const int code = run_here();
    fflush(NULL);
    _exit(code);
  }
  int status = 0;
  if (pid < 0 || waitpid(pid, &status, 0) < 0 || !WIFEXITED(status)) return -1;
  return WEXITSTATUS(status);
}

int main(int argc, char **argv) {
  const bool replay = argc > 1 && strcmp(argv[1], "--replay") == 0, decomp = replay || (argc > 1 && strcmp(argv[1], "--decomp") == 0);
  if (argc == 1) {
    CHECK_EQ(run("empty", "build/golden_check", 3, false, false), 0);
    CHECK_EQ(run("empty", "build/golden_check", 3, true, false), 0);
    CHECK_EQ(run("crowded", "build/golden_check", 3, false, false), 0);
    CHECK_EQ(run("crowded", "build/golden_check", 3, true, true), 0);
    return TEST_DONE();
  }
  int bad = 0;
  for (int i = decomp ? 2 : 1; i < argc; i++) bad |= run(argv[i], "tests/golden", 0, decomp, replay);
  return bad;
}
