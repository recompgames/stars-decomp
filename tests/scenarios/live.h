/* Live-game scenarios for the diff tests: DIFF a function on machine states recorded from a real game.
 *
 * The original stars26i.exe is started from its entry point on the Win16 runtime (as in test_golden_turn.c). When it
 * first waits for input, the scenario's play function drives it: it creates a game, runs turns, opens windows. While the
 * ORIGINAL code runs, every call of a function under test is observed (harness_trace over its segment). The calls worth
 * keeping (the first ones, a few random ones, and every call that executed an instruction of the function no earlier
 * call had executed) are saved: the argument words and the whole arena at the entry of the function.
 *
 * Each saved call is then replayed: the arena is put back and DIFF compares the original with the C version from that
 * state (LIVE_FOR). Repetitions after the first change the state at random first (live_mutate: the random generator, the
 * race, planets, fleets, designs, the turn), which reaches branches the game did not take. A repetition whose ORIGINAL
 * run ends in an engine error (a state the game cannot be in) proves nothing and is skipped and counted.
 *
 * The callees run for real in both runs, so no test double is needed (docs/CONVENTIONS.md rule j2 does not apply).
 *
 * Two passes: a play is deterministic, so a child process first plays it to find which calls to keep, then this process
 * plays it again and saves those. Limits: host state of the runtime (window and GDI objects, files) is the one at the end of the
 * play, not the one at the call; a near pointer to the caller's stack is moved to a block of the local heap (LIVE_STACK), because
 * DIFF starts every run at the top of the stack.
 *
 * Header-only: every scenario binary that includes it gets its own copy. */
#ifndef STARS_TESTS_SCENARIOS_LIVE_H
#define STARS_TESTS_SCENARIOS_LIVE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

#define LIVE_EXE "original/stars26i.exe"
#define LIVE_UNUSED __attribute__((unused))
#define DS_W(off) (*(uint16_ua *)LINN(off))
#define DS_D(off) (*(uint32_ua *)LINN(off))
#define DS_B(off) (*(uint8_t *)LINN(off))

enum {
  LIVE_PAGE = 4096, LIVE_MAX_ARGS = 16, LIVE_MAX_FNS = 256, LIVE_MAX_WANT = 48, LIVE_EPOCH_PAGES = 256, LIVE_STACK_BYTES = 0xa00,
  LIVE_FIRST_CALLS = 3 /* always kept */
};

#ifdef LIVE_MUTANTS
#include "tests/scenarios/live_mutants.h"
#endif

/* ---- deterministic random numbers (xorshift32) ---- */
static uint32_t g_live_rng = 1;
LIVE_UNUSED static uint32_t rnd(void) {
  g_live_rng ^= g_live_rng << 13;
  g_live_rng ^= g_live_rng >> 17;
  g_live_rng ^= g_live_rng << 5;
  return g_live_rng;
}
LIVE_UNUSED static uint32_t rn(uint32_t n) { return rnd() % n; }

/* ---- images of the arena ---- */
typedef struct { uint8_t *lo, *rt; size_t lo_n, rt_n; } LiveBase;
typedef struct {
  uint16_t off, nargs, args[LIVE_MAX_ARGS];
  const LiveBase *base;
  uint32_t npages;
  uint32_t *page;
  uint8_t *data;
  uint32_t call;
} LiveSample;
typedef struct { uint16_t off, nargs; } LiveTarget;

static uint8_t g_live_seg;
static const LiveTarget *g_live_targets;
static unsigned g_live_ntargets;
static uint16_t g_live_fn_of[65536]; /* offset in the segment -> target index + 1 */
static uint8_t g_live_hit[65536];
static uint32_t g_live_calls[LIVE_MAX_FNS];
static uint32_t g_live_cur[LIVE_MAX_FNS];
typedef struct { uint32_t want[LIVE_MAX_FNS][LIVE_MAX_WANT]; uint16_t nwant[LIVE_MAX_FNS]; } LiveWant;
static LiveWant g_live_want;
static bool g_live_recording, g_live_on;
static LiveSample *g_live_samples;
static unsigned g_live_nsamples, g_live_cap;
static LiveBase *g_live_base;
static uint16_t g_live_stack_block;
static void (*g_live_play)(void);
static unsigned g_live_skipped;

static size_t live_extent(void) {
  size_t m = MEM_HEAP_LINEAR;
  for (unsigned s = 8; s < MEM_GDT_ENTRIES * 8u; s += 8) {
    if (!(mem_gdt()[s + 5] & 0x80)) continue;
    size_t e = (size_t)desc_base((uint16_t)s) + desc_limit((uint16_t)s) + 1u;
    if (e > m) m = e;
  }
  return (m + LIVE_PAGE - 1) & ~(size_t)(LIVE_PAGE - 1);
}
/* The used part of the runtime heap (its end is zero until it is used). */
static size_t live_rt_used(void) {
  size_t n = mem_size() - mem_rt_base();
  static const uint8_t zero[LIVE_PAGE];
  while (n > LIVE_PAGE && memcmp(mem_arena() + mem_rt_base() + n - LIVE_PAGE, zero, LIVE_PAGE) == 0) n -= LIVE_PAGE;
  return n;
}
static LiveBase *live_base_take(void) {
  LiveBase *b = calloc(1, sizeof *b);
  b->lo_n = live_extent();
  b->rt_n = live_rt_used();
  b->lo = malloc(b->lo_n);
  b->rt = malloc(b->rt_n);
  memcpy(b->lo, mem_arena(), b->lo_n);
  memcpy(b->rt, mem_arena() + mem_rt_base(), b->rt_n);
  return b;
}
static void live_add_page(LiveSample *s, size_t lin) {
  if (s->npages % 32 == 0) {
    s->page = realloc(s->page, (s->npages + 32) * sizeof *s->page);
    s->data = realloc(s->data, (size_t)(s->npages + 32) * LIVE_PAGE);
  }
  s->page[s->npages] = (uint32_t)lin;
  memcpy(s->data + (size_t)s->npages * LIVE_PAGE, mem_arena() + lin, LIVE_PAGE);
  s->npages++;
}
static void live_save(uint16_t off, uint16_t nargs, uint16_t ss, uint16_t sp, uint32_t call) {
  if (g_live_base == NULL || live_extent() > g_live_base->lo_n || live_rt_used() > g_live_base->rt_n) g_live_base = live_base_take();
  if (g_live_nsamples == g_live_cap) {
    g_live_cap = g_live_cap ? 2 * g_live_cap : 256;
    g_live_samples = realloc(g_live_samples, g_live_cap * sizeof *g_live_samples);
  }
  LiveSample *s = &g_live_samples[g_live_nsamples++];
  for (int tries = 0; tries < 2; tries++) {
    memset(s, 0, sizeof *s);
    s->base = g_live_base;
    for (size_t a = 0; a < s->base->lo_n; a += LIVE_PAGE)
      if (memcmp(mem_arena() + a, s->base->lo + a, LIVE_PAGE) != 0) live_add_page(s, a);
    for (size_t a = 0; a < s->base->rt_n; a += LIVE_PAGE)
      if (memcmp(mem_arena() + mem_rt_base() + a, s->base->rt + a, LIVE_PAGE) != 0) live_add_page(s, mem_rt_base() + a);
    if (s->npages < LIVE_EPOCH_PAGES || tries) break;
    free(s->page); /* far from the base image: start a new one here */
    free(s->data);
    g_live_base = live_base_take();
  }
  s->off = off;
  s->nargs = nargs;
  s->call = call;
  /* The caller's stack from its arguments up is copied to the block above the stack; an argument word that names an
   * address in it is moved with it. */
  uint16_t top = harness_stack_top(), live = (uint16_t)(sp + 4);
  uint16_t n = (uint16_t)(top - live);
  if (n > LIVE_STACK_BYTES) n = LIVE_STACK_BYTES;
  for (unsigned i = 0; i < nargs; i++) {
    uint16_t w;
    memcpy(&w, LIN(MK_FP(ss, (uint16_t)(sp + 4 + 2 * i))), 2);
    if (w >= live && w < (uint16_t)(live + n)) w = (uint16_t)(w - live + g_live_stack_block);
    s->args[i] = w;
  }
  /* the block's own contents are written at replay (live_restore) from the saved stack */
  s->args[LIVE_MAX_ARGS - 1] = live;
}
static void live_restore(const LiveSample *s) {
  memcpy(mem_arena(), s->base->lo, s->base->lo_n);
  memcpy(mem_arena() + mem_rt_base(), s->base->rt, s->base->rt_n);
  size_t rest = mem_size() - mem_rt_base() - s->base->rt_n;
  if (rest > 0x100000) rest = 0x100000; /* what a DIFF or a later play state may have used */
  memset(mem_arena() + mem_rt_base() + s->base->rt_n, 0, rest);
  for (uint32_t i = 0; i < s->npages; i++) memcpy(mem_arena() + s->page[i], s->data + (size_t)i * LIVE_PAGE, LIVE_PAGE);
  uint16_t live = s->args[LIVE_MAX_ARGS - 1], n = (uint16_t)(harness_stack_top() - live);
  if (n > LIVE_STACK_BYTES) n = LIVE_STACK_BYTES;
  memcpy(LINN(g_live_stack_block), LINN(live), n);
}

/* ---- observing the original ---- */
static void live_trace(uint32_t lin, void *ud) {
  (void)ud;
  uint16_t off = (uint16_t)(lin - desc_base(SEG_SEL(g_live_seg)));
  unsigned t = g_live_fn_of[off];
  if (t == 0 || !g_live_on) return;
  t--;
  if (off == g_live_targets[t].off) {
    uint32_t call = ++g_live_calls[t];
    g_live_cur[t] = call;
    if (g_live_recording) {
      for (unsigned i = 0; i < g_live_want.nwant[t]; i++)
        if (g_live_want.want[t][i] == call) {
          Regs16 r;
          harness_regs(&r);
          live_save(off, g_live_targets[t].nargs, r.ss, r.sp, call);
          break;
        }
      return;
    }
    if (call <= LIVE_FIRST_CALLS || (call < 100000 && (call * 2654435761u) >> 25 == 0)) g_live_hit[off] = 0; /* keep it as well */
  }
  if (!g_live_recording && !g_live_hit[off]) {
    g_live_hit[off] = 1;
    uint16_t n = g_live_want.nwant[t];
    if (n < LIVE_MAX_WANT && (n == 0 || g_live_want.want[t][n - 1] != g_live_cur[t])) {
      g_live_want.want[t][n] = g_live_cur[t];
      g_live_want.nwant[t] = (uint16_t)(n + 1);
    }
  }
}

static bool live_hook(void) {
  static bool ran;
  if (ran) return false;
  ran = true;
  g_live_stack_block = LocalAlloc(LMEM_FIXED | LMEM_ZEROINIT, LIVE_STACK_BYTES);
  CHECK(g_live_stack_block != 0);
  harness_trace(desc_base(SEG_SEL(g_live_seg)), desc_base(SEG_SEL(g_live_seg)) + desc_limit(SEG_SEL(g_live_seg)) + 1, live_trace, NULL);
  g_live_on = true;
  g_live_play();
  g_live_on = false;
  harness_trace(0, 0, NULL, NULL);
  harness_abort_run();
  return false;
}
static int live_run(void) {
  FILE *fp = fopen(LIVE_EXE, "rb");
  if (!fp) return -1;
  fseek(fp, 0, SEEK_END);
  long len = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  uint8_t *img = malloc((size_t)len);
  if (!img || fread(img, 1, (size_t)len, fp) != (size_t)len) return -1;
  fclose(fp);
  if (harness_load(LIVE_EXE) != 0) return -1;
  if (gdi_init() != 0 || user_init() != 0 || kernel_load(img, (size_t)len) != 0) return -1;
  free(img);
  mem_local_init(harness_stack_top(), (uint16_t)(harness_stack_top() + 8192u));
  kernel_register();
  gdi_register();
  user_register();
  commdlg_register();
  toolhelp_win87em_register();
  rt_clock_set(1995, 6, 15, 12, 0, 0);
  rt_set_mode(RT_MODE_ORIGINAL);
  harness_set_quiet(true);
  user_wait_hook = live_hook;
  harness_call(MEM_SEL_SEG(34), 0x001A, HCONV_CDECL, NULL, 0, NULL);
  user_wait_hook = NULL;
  rt_set_mode(RT_MODE_DECOMP);
  harness_log_clear();
  return g_live_stack_block != 0 ? 0 : -1;
}

/* Plays the game twice (see the top of the file) and leaves the samples of the functions `t` of segment `seg`. */
static int live_record(uint8_t seg, const LiveTarget *t, unsigned n, void (*play)(void)) {
  int fd[2];
  g_live_seg = seg;
  g_live_targets = t;
  g_live_ntargets = n;
  g_live_play = play;
  CHECK(n <= LIVE_MAX_FNS);
  for (unsigned i = 0; i < n; i++) {
    /* The extent of a function: up to the next target is enough, code between belongs to no target or to this one. */
    uint32_t end = 65536;
    for (unsigned k = 0; k < n; k++)
      if (t[k].off > t[i].off && t[k].off < end) end = t[k].off;
    for (uint32_t o = t[i].off; o < end; o++) g_live_fn_of[o] = (uint16_t)(i + 1);
  }
  fflush(NULL);
  if (pipe(fd) != 0) return -1;
  pid_t pid = fork();
  if (pid < 0) return -1;
  if (pid == 0) {
    int rc = live_run();
    close(fd[0]);
    const uint8_t *p = (const uint8_t *)&g_live_want;
    for (size_t left = sizeof g_live_want; rc == 0 && left > 0;) {
      ssize_t k = write(fd[1], p, left);
      if (k <= 0) _exit(3);
      p += k;
      left -= (size_t)k;
    }
    fflush(NULL);
    _exit(rc == 0 ? 0 : 2);
  }
  close(fd[1]);
  uint8_t *p = (uint8_t *)&g_live_want;
  size_t left = sizeof g_live_want;
  while (left > 0) {
    ssize_t k = read(fd[0], p, left);
    if (k <= 0) break;
    p += k;
    left -= (size_t)k;
  }
  close(fd[0]);
  int status = 0;
  (void)waitpid(pid, &status, 0);
  if (left != 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    fprintf(stderr, "live: the observing play did not end normally (status 0x%x)\n", status);
    return -1;
  }
  g_live_recording = true;
  return live_run();
}
LIVE_UNUSED static unsigned live_sample_count(uint16_t off) {
  unsigned c = 0;
  for (unsigned i = 0; i < g_live_nsamples; i++) c += g_live_samples[i].off == off;
  return c;
}

/* ---- the game that is played ---- */

/* Creates a game like the tutorial game creation function 15:0x47f0, but with one computer player of each kind (the top three bits of
 * Player.status_flags; 17:0x0000 dispatches on them) after a human player, and `size` as the universe size index (DS:0x74). */
LIVE_UNUSED static void live_new_game(unsigned players, unsigned size, uint32_t seed) {
  static const uint8_t kinds[] = {0, 1, 2, 3, 4, 5, 7, 0, 2, 4, 5, 1, 3, 5, 7};
  strcpy((char *)LINN(0x5764), "LIVE");
  memset(LINN(DS_GAME_HEADER), 0, sizeof(struct GameHeader));
  DS_W(0x78) = (uint16_t)players;
  DS_W(0x74) = (uint16_t)size;
  DS_W(0x7c) = 1;
  DS_B(0x80) = 0; /* not 0xe8: bit 3 is the tutorial game, whose human orders come from a resource (9:0x78a0) */
  DS_D(0x70) = 0x8cef49;
  DS_B(0x8b) = 0x80;
  DS_B(0x8c) = 0x81;
  strcpy((char *)LINN(0x90), "Live");
  for (unsigned p = 0; p < players; p++) {
    uint8_t *row = LINN((uint16_t)(DS_PLAYERS + p * sizeof(struct Player)));
    if (p == 0) {
      memcpy(row, LINN(0x0de2), sizeof(struct Player)); /* the default human race */
      continue;
    }
    unsigned kind = kinds[(p - 1) % (sizeof kinds)];
    /* 15:0x694a(level, kind) names the race template of a computer player: 0xc0 bytes at cs:0x61 + (level * 4 + kind) * 0xc0. */
    uint32_t tmpl = rt_call_orig(15, 0x694a, FAR_CDECL, 2, kind % 6, p % 4);
    memcpy(row, LIN(tmpl), sizeof(struct Player));
    row[7] |= 2;                                             /* computer player */
    row[7] = (uint8_t)((row[7] & 0x03) | (p % 4) << 2 | kind << 5); /* level, kind */
    snprintf((char *)row + 0xa0, 0x20, "Robots %u", p);
  }
  (void)rt_call_orig(8, 0x8672, FAR_CDECL, 2, (uint16_t)seed, (uint16_t)(seed >> 16));
  (void)rt_call_orig(15, 0x1334, FAR_CDECL, 1, 0);
}
LIVE_UNUSED static uint16_t live_generate_turn(void) { return (uint16_t)rt_call_orig(22, 0x0000, FAR_CDECL, 0); }
/* The turn of every computer player (17:0x0000 loads its file, plays, and writes the orders file). */
LIVE_UNUSED static void live_computer_turns(unsigned players) {
  for (unsigned p = 1; p < players; p++) (void)rt_call_orig(17, 0x0000, FAR_CDECL, 2, p, 0xffff);
}
LIVE_UNUSED static void live_play_turns(unsigned players, unsigned turns) {
  for (unsigned t = 0; t < turns; t++) {
    live_computer_turns(players);
    CHECK(live_generate_turn() != 0);
  }
}

/* ---- replay ---- */
enum {
  LM_PLAYER = 1,   /* race and technology bytes of the current player */
  LM_PLANETS = 2,  /* owner, environment, amounts of planets */
  LM_FLEETS = 4,   /* owner, ships, damage, cargo and fuel of fleets */
  LM_DESIGNS = 8,  /* flags, hull, items of the ship designs DS:0x417a */
  LM_TURN = 0x10,  /* the turn number */
  LM_ARGS = 0x20,  /* a scalar argument word (never use it for a function that takes pointers) */
  LM_LIST = 0x40,  /* the production list DS:0xcd2 */
  LM_FLAGS = 0x80, /* game and user interface flags */
  LM_INFO = 0x100, /* the computer player's tables DS:0x1600 (planet info) */
  LM_ALL = 0x1df   /* everything but the arguments */
};
static uint16_t g_live_args[LIVE_MAX_ARGS];
static unsigned g_live_rep;

LIVE_UNUSED static uint8_t *live_planet(unsigned k) { return LIN(MK_FP(DS_W(DS_PLANET_PTR + 2), (uint16_t)(DS_W(DS_PLANET_PTR) + k * sizeof(struct Planet)))); }
LIVE_UNUSED static uint32_t live_amount(void) {
  static const uint32_t some[] = {0, 1, 29, 30, 31, 99, 100, 199, 200, 1000, 2500, 5000, 10000, 100000};
  return rn(3) == 0 ? some[rn(sizeof some / sizeof some[0])] : rn(3) == 0 ? rn(100000) : rn(2000);
}
LIVE_UNUSED static uint32_t live_fleet(unsigned n) {
  return DS_D(DS_FLEET_PTRS) == 0 || n >= DS_W(DS_FLEET_COUNT) ? 0 : *(uint32_ua *)LIN(MK_FP(DS_W(DS_FLEET_PTRS + 2), (uint16_t)(DS_W(DS_FLEET_PTRS) + 4 * n)));
}
/* Fill the map object array (up to its capacity) with random minefields, packets, salvage and wormholes, most of them near a fleet. */
LIVE_UNUSED static void live_scatter_objects(void) {
  if (g_map_objects_segment_maybe == 0) return;
  uint16_t room = g_map_object_capacity;
  g_map_object_count = (uint16_t)rn((room > 40 ? 40u : room) + 1u);
  for (uint16_t i = 0; i < g_map_object_count; i++) {
    struct MapObject *o = LIN(MK_FP(g_map_objects_segment_maybe, (uint16_t)(g_map_objects + i * sizeof(struct MapObject))));
    uint32_t fleet = live_fleet(rn(DS_W(DS_FLEET_COUNT) + 1u));
    const struct Fleet *f = fleet == 0 ? NULL : (const struct Fleet *)LIN(fleet);
    uint8_t *b = (uint8_t *)o;
    for (unsigned k = 0; k < sizeof *o; k++) b[k] = (uint8_t)rnd();
    o->id_lo = (uint8_t)i;
    o->owner_kind_bits = (uint8_t)(rn(3) << 5 | rn(DS_W(0x78)) << 1);
    unsigned spread = rn(3) == 0 ? 1 : rn(2) ? 60 : 400;
    o->x = (uint16_t)((f ? f->x : 1000 + rn(400)) + rn(spread) - spread / 2);
    o->y = (uint16_t)((f ? f->y : 1000 + rn(400)) + rn(spread) - spread / 2);
    switch (map_object_kind(o->owner_kind_bits)) {
      case MAPOBJ_KIND_MINEFIELD: o->mine_count = (int32_t)rn(rn(2) ? 10000 : 200); o->mine_type = (uint8_t)rn(3); o->detonating = (uint8_t)rn(2); break;
      case MAPOBJ_KIND_PACKET:
        o->packet_target = (uint16_t)(rn(DS_W(0x7a)) | (rn(2) ? 0 : rn(16) << 10));
        for (unsigned m = 0; m < 3; m++) o->minerals[m] = (int16_t)rn(rn(2) ? 3000 : 4);
        break;
      default: break;
    }
  }
}
/* Point the second waypoint of some fleets at a random planet, fleet or point (a list with room for it gets one). */
LIVE_UNUSED static void live_aim_fleets(void) {
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) {
    uint32_t at = live_fleet(n);
    if (at == 0 || rn(3) == 0) continue;
    struct Fleet *f = LIN(at);
    if (f->waypoints == 0) continue;
    uint8_t *header = LIN(f->waypoints);
    if (f->waypoint_count < 2) {
      if (header[2] < 2) continue;
      f->waypoint_count = 2;
      header[3] = 2;
    }
    struct Waypoint *w = FLEET_WAYPOINT(f->waypoints, 1);
    uint32_t other = live_fleet(rn(DS_W(DS_FLEET_COUNT)));
    bool planet = rn(2) || other == 0;
    w->target_id = planet ? (uint16_t)rn(DS_W(0x7a)) : ((struct Fleet *)LIN(other))->id;
    w->flags = (uint16_t)((planet ? WAYPOINT_TARGET_PLANET : WAYPOINT_TARGET_FLEET) | rn(10) << 4 | rn(10));
  }
}
/* Chain the fleets of the current player (own) or of the others through Fleet.next; answers the first one (0 = none). */
LIVE_UNUSED static uint32_t live_chain_fleets(bool own) {
  uint32_t first = 0;
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) {
    uint32_t at = live_fleet(n);
    if (at == 0 || (((struct Fleet *)LIN(at))->owner == g_current_player) != own) continue;
    ((struct Fleet *)LIN(at))->next = first;
    first = at;
  }
  return first;
}
static void live_mutate(unsigned mask, unsigned nargs) {
  uint16_t me = DS_W(0x14c);
  uint32_t a = rnd() | 1, b = rnd() | 1;
  DS_D(0x151e) = a; /* the random generator 8:0x8730 */
  DS_D(0x1522) = b;
  for (unsigned k = 1 + rn(4); k-- > 0;) {
    switch (1u << rn(9)) {
      case LM_PLAYER:
        if ((mask & LM_PLAYER) && me < 16) {
          uint8_t *row = LINN((uint16_t)(DS_PLAYERS + me * sizeof(struct Player)));
          switch (rn(4)) {
            case 0: for (unsigned i = 0; i < 6; i++) row[0x1a + i] = (uint8_t)rn(27); break;
            case 1: row[0x1a + rn(6)] = (uint8_t)rn(27); break;
            case 2: row[0x10 + rn(0x42)] = (uint8_t)rn(rn(2) ? 16 : 101); break;
            default: row[7] = (uint8_t)((row[7] & 0xe3) | rn(8) << 2); break;
          }
        }
        break;
      case LM_PLANETS:
        if ((mask & LM_PLANETS) && DS_W(DS_PLANET_PTR + 2) != 0 && DS_W(DS_PLANET_COUNT) != 0)
          for (unsigned i = 1 + rn(rn(2) ? 4 : DS_W(DS_PLANET_COUNT)); i-- > 0;) {
            uint8_t *pl = live_planet(rn(DS_W(DS_PLANET_COUNT)));
            uint32_t v = live_amount();
            uint16_t owner = (uint16_t)(rn(2) ? me : rn(3) == 0 ? 0xffff : rn(DS_W(0x78)));
            switch (rn(6)) {
              case 0: /* a starbase needs an owner who has a table of starbase designs */
                if ((pl[5] & 2) == 0 || owner == 0xffff || DS_D(0x10c + 4 * owner) != 0) memcpy(pl + 2, &owner, 2);
                break;
              case 1: pl[0x09 + rn(3)] = (uint8_t)rn(121); break;
              case 2: pl[0x0c + rn(6)] = (uint8_t)rn(101); break;
              case 3: memcpy(pl + 0x1c + 4 * rn(4), &v, 4); break;
              case 4: v = rn(4096); memcpy(pl + 0x12, &v, 2); break;
              default: pl[0x14 + rn(8)] = (uint8_t)rnd(); break;
            }
          }
        break;
      case LM_FLEETS:
        if ((mask & LM_FLEETS) && DS_D(DS_FLEET_PTRS) != 0 && DS_W(DS_FLEET_COUNT) != 0)
          for (unsigned i = 1 + rn(rn(2) ? 3 : DS_W(DS_FLEET_COUNT)); i-- > 0;) {
            uint32_t fp = *(uint32_ua *)LIN(MK_FP(DS_W(DS_FLEET_PTRS + 2), (uint16_t)(DS_W(DS_FLEET_PTRS) + 4 * rn(DS_W(DS_FLEET_COUNT)))));
            if (fp == 0) continue;
            struct Fleet *f = LIN(fp);
            switch (rn(6)) {
              case 0: f->ship_count[rn(16)] = (uint16_t)rn(rn(2) ? 3 : 200); break;
              case 1: f->cargo[rn(4)] = live_amount(); break;
              case 2: f->fuel = live_amount(); break;
              case 3: f->flags ^= (uint8_t)(1u << rn(3)); break;
              case 4: f->damage[rn(16)] = (uint16_t)(rn(101) | rn(500) << 7); break;
              default: {
                const uint8_t *pl = live_planet(rn(DS_W(DS_PLANET_COUNT)));
                f->planet_id = rn(3) == 0 ? 0xffff : *(const uint16_ua *)pl;
                if (f->planet_id < DS_W(0x7a)) f->xy = DS_D((uint16_t)(DS_PLANET_XY + 4 * f->planet_id));
                break;
              }
            }
          }
        break;
      case LM_DESIGNS:
        if (mask & LM_DESIGNS) {
          struct ShipDesign *d = (struct ShipDesign *)LINN((uint16_t)(DS_DEFAULT_SHIP_DESIGNS + rn(16) * sizeof(struct ShipDesign)));
          switch (rn(4)) {
            case 0: d->flags ^= DESIGN_FLAG_FREE; break;
            case 1: d->turn_designed = (uint16_t)(DS_W(0x82) - rn(40)); break;
            case 2: d->total_remaining = live_amount(); break;
            default: d->slots[rn(16)].count = (uint8_t)rn(5); break;
          }
        }
        break;
      case LM_TURN:
        if (mask & LM_TURN) DS_W(0x82) = (uint16_t)(rn(4) == 0 ? rn(400) : rn(120));
        break;
      case LM_ARGS:
        if ((mask & LM_ARGS) && nargs) {
          uint16_t *w = &g_live_args[rn(nargs)];
          *w = rn(4) == 0 ? (uint16_t)rnd() : rn(2) ? (uint16_t)(*w + rn(5) - 2) : (uint16_t)rn(rn(2) ? 16 : 300);
        }
        break;
      case LM_LIST:
        if ((mask & LM_LIST) && DS_D(0xcd2) != 0) {
          uint8_t *list = LIN(DS_D(0xcd2));
          if (list[3]) *(uint32_ua *)(list + 4 + 4 * rn(list[3])) ^= 1u << rn(20);
        }
        break;
      case LM_FLAGS:
        if (mask & LM_FLAGS) DS_B(rn(2) ? 0x80 : 0x791) ^= (uint8_t)(1u << rn(8));
        break;
      default:
        if ((mask & LM_INFO) && DS_W(0x1602) != 0 && DS_W(0x7a) != 0)
          for (unsigned i = 1 + rn(8); i-- > 0;) *(uint8_t *)LIN(MK_FP(DS_W(0x1602), (uint16_t)(DS_W(0x1600) + rn(DS_W(0x7a)) * 16 + rn(16)))) = (uint8_t)(rn(2) ? rn(4) : rnd());
        break;
    }
  }
}

/* The next replay: sample `*i`, repetition `*rep`. Repetition 0 is the recorded state as it was. */
LIVE_UNUSED static bool live_next(uint16_t off, unsigned reps, unsigned mask, unsigned *i, unsigned *rep) {
  for (; *i < g_live_nsamples; ++*i, *rep = 0) {
    const LiveSample *s = &g_live_samples[*i];
    if (s->off != off || *rep > reps) continue;
    live_restore(s);
    memcpy(g_live_args, s->args, sizeof g_live_args);
    g_live_rep = *rep;
    if (*rep) {
      g_live_rng = (0x9e3779b9u * (*rep + 1)) ^ (0x85ebca6bu * (*i + 1)) ^ off;
      if (g_live_rng == 0) g_live_rng = 1;
      live_mutate(mask, s->nargs);
    }
    return true;
  }
  return false;
}
/* LIVE_FOR(off, reps, mask) statement: runs the statement for every recorded call of the function and `reps` changed copies of each. */
#define LIVE_FOR(off_, reps_, mask_) \
  for (unsigned live_i = 0, live_rep = 0; live_next((off_), (reps_), (mask_), &live_i, &live_rep); live_rep++)

static uint32_t live_call_original(uint16_t seg, uint16_t off, const uint16_t *a, int n) {
  uint16_t w[12] = {0};
  for (int i = 0; i < n && i < 12; i++) w[i] = a[i];
  return rt_call_orig(seg, off, FAR_CDECL, n, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]);
}
/* LIVE_SHOW=1: run the original and the C version once more from this state and print every place where the memory differs (but not
 * the stack), as selector:offset, original -> C. */
static void live_show(uint16_t seg, uint16_t off, const uint16_t *args, int nargs) {
  size_t size = mem_size();
  uint8_t *before = malloc(size), *orig = malloc(size);
  memcpy(before, mem_arena(), size);
  uint32_t r1 = live_call_original(seg, off, args, nargs);
  memcpy(orig, mem_arena(), size);
  memcpy(mem_arena(), before, size);
  uint32_t r2 = rt_call_far(MK_FP(SEG_SEL(seg), off), FAR_CDECL, args, nargs);
  fprintf(stderr, "  original returns %08x, C returns %08x\n", r1, r2);
  uint32_t stack = desc_base(MEM_SEL_DGROUP) + harness_stack_top();
  unsigned shown = 0;
  for (size_t i = 0; i < size && shown < 24; i++) {
    if (orig[i] == mem_arena()[i] || (i < stack && i + 0x1400 > stack)) continue;
    uint16_t sel = 0;
    for (unsigned d = 8; d < MEM_GDT_ENTRIES * 8u && sel == 0; d += 8)
      if ((mem_gdt()[d + 5] & 0x80) && i >= desc_base((uint16_t)d) && i - desc_base((uint16_t)d) <= desc_limit((uint16_t)d)) sel = (uint16_t)d;
    fprintf(stderr, "  %04x:%04x", sel, (unsigned)(sel ? i - desc_base(sel) : i));
    for (unsigned k = 0; k < 8 && i + k < size; k++) fprintf(stderr, " %02x", orig[i + k]);
    fprintf(stderr, " ->");
    for (unsigned k = 0; k < 8 && i + k < size; k++) fprintf(stderr, " %02x", mem_arena()[i + k]);
    fprintf(stderr, "  (before");
    for (unsigned k = 0; k < 8 && i + k < size; k++) fprintf(stderr, " %02x", before[i + k]);
    fprintf(stderr, ")\n");
    i += 7;
    shown++;
  }
  memcpy(mem_arena(), before, size);
  free(before);
  free(orig);
}

/* DIFF for a live state: a changed state (repetition above 0) whose ORIGINAL run fails is skipped. */
static void live_diff(uint16_t seg, uint16_t off, int conv, const uint16_t *args, int nargs) {
  harness_set_quiet(true);
#ifdef LIVE_MUTANTS
  if (difftest_run(seg, off, conv, args, nargs, NULL).status == DT_FAIL) _exit(1);
  return;
#endif
  if (g_live_rep) {
    fflush(stderr);
    DtResult r = difftest_run(seg, off, conv, args, nargs, NULL);
    if (r.status == DT_PASS) return;
    if (strstr(r.msg, "ORIGINAL run failed") || strstr(r.msg, "before the ORIGINAL") || strstr(r.msg, "during the ORIGINAL")) {
      g_live_skipped++;
      return;
    }
    fprintf(stderr, "live %u:%04x repetition %u:\n", seg, off, g_live_rep);
  }
  if (difftest_diff(seg, off, conv, args, nargs) != DT_PASS && getenv("LIVE_SHOW")) {
    live_show(seg, off, args, nargs);
    exit(1);
  }
}
#undef DIFF
#define DIFF(seg, off, conv, ...)                                              \
  ({                                                                           \
    const uint16_t dt_a_[] = {0, ##__VA_ARGS__};                               \
    live_diff((seg), (off), (conv), dt_a_ + 1, (int)(sizeof dt_a_ / 2) - 1);   \
  })
/* The recorded argument words, for DIFF(seg, off, conv, LA<n>). */
#define LA(i) g_live_args[i]
#define LA1 LA(0)
#define LA2 LA1, LA(1)
#define LA3 LA2, LA(2)
#define LA4 LA3, LA(3)
#define LA5 LA4, LA(4)
#define LA6 LA5, LA(5)
#define LA7 LA6, LA(6)
#define LA8 LA7, LA(7)
#define LA9 LA8, LA(8)
#define LA10 LA9, LA(9)
#define LA11 LA10, LA(10)
#define LA12 LA11, LA(11)

static const char *g_live_only;
LIVE_UNUSED static bool live_want(const char *tag) {
  const char *only = g_live_only ? g_live_only : getenv("LIVE_ONLY");
  return !only || strstr(only, tag) != NULL;
}
LIVE_UNUSED static int live_done(void) {
  for (unsigned i = 0; i < g_live_ntargets; i++) {
    unsigned c = live_sample_count(g_live_targets[i].off);
    if (c == 0) printf("  note: %u:%04x was not called by the play (its scenario builds the call itself)\n", g_live_seg, g_live_targets[i].off);
  }
  printf("live: %u recorded calls, %u changed states skipped (the original cannot run them)\n", g_live_nsamples, g_live_skipped);
  int rc = difftest_summary();
  return rc | TEST_DONE();
}

/* A whole scenario file: record the play, then run the scenarios (each guarded by live_want("<offset>")).
 * A mutation run instead runs, for every change of the source in g_live_mutants, only the scenario of its function, in a child process:
 * a DIFF that fails, or a run that stops, kills the mutant. */
LIVE_UNUSED static int live_main(uint8_t seg, const LiveTarget *targets, unsigned n, void (*play)(void), void (*scenarios)(void)) {
  if (live_record(seg, targets, n, play)) return 1;
#ifdef LIVE_MUTANTS
  for (unsigned m = 0; g_live_mutants[m].what != NULL; m++) {
    char tag[8];
    snprintf(tag, sizeof tag, "%04x", g_live_mutants[m].off);
    fflush(stdout);
    pid_t child = fork();
    if (child == 0) {
      fclose(stderr);
      alarm(60);
      g_mutant = m + 1;
      g_live_only = tag;
      scenarios();
      _exit(0);
    }
    int status = 0;
    waitpid(child, &status, 0);
    printf("mutant %s %s %s\n", tag, status == 0 ? "SURVIVED" : "killed", g_live_mutants[m].what);
  }
  return 0;
#else
  scenarios();
  return live_done();
#endif
}

#endif /* STARS_TESTS_SCENARIOS_LIVE_H */
