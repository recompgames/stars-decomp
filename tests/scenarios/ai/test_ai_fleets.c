/* Diff tests for decompiled segment 18 (segment 18), the part 0x5584 to 0x60b2. Public (docs/PLAN.md decision 8).
 *
 * Segment 18 is the helper layer of the computer players (see segment 18 for the list). Every scenario builds
 * its state by writing DGROUP and a few far blocks directly; DIFF then snapshots it and compares the original
 * with the C version (return value, all memory outside the callee's own frame, the ordered API call log).
 * 8:0x8730 (the random generator, whose state is the two dwords DS:0x151e / DS:0x1522) and 8:0xbc50 (the
 * squared distance) run as the original code in both runs. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "harness/difftest.h"
#include "harness/gdi_thunks.h"
#include "harness/kernel_thunks.h"
#include "harness/user_thunks.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/mem.h"
#include "runtime/user.h"
#include "src/stars.h"
#include "test.h"

#define EXE "original/stars26i.exe"
#define UNUSED __attribute__((unused))
#define SEL8 MEM_SEL_SEG(8)
#define DS_W(off) (*(uint16_t *)LINN(off))
#define DS_B(off) (*(uint8_t *)LINN(off))
#define LO(p) ((uint16_t)(p))
#define HI(p) ((uint16_t)((p) >> 16))

static const char *g_only;
static bool want(const char *tag) { return !g_only || strstr(g_only, tag) != NULL; }

/* A deterministic generator for the scenarios (xorshift32). */
static uint32_t g_rng = 1;
static uint32_t rnd(void) {
  g_rng ^= g_rng << 13;
  g_rng ^= g_rng >> 17;
  g_rng ^= g_rng << 5;
  return g_rng;
}
static uint32_t rn(uint32_t n) { return rnd() % n; }

/* A zeroed, locked global block; returns its far pointer (offset 0). The handles are remembered so that a test
 * can give back what one iteration allocated (test_mark / test_release). */
enum { MAX_HANDLES = 4096 };
static uint16_t g_handles[MAX_HANDLES];
static unsigned g_nhandles, g_mark_handles;
static uint32_t gblock(uint32_t size) {
  uint16_t h = GlobalAlloc(0x42, size); /* GMEM_MOVEABLE | GMEM_ZEROINIT */
  CHECK(h != 0);
  CHECK(g_nhandles < MAX_HANDLES);
  g_handles[g_nhandles++] = h;
  uint32_t p = GlobalLock(h);
  CHECK(p != 0);
  return p;
}
static void test_mark(void) { g_mark_handles = g_nhandles; }
static void test_release(void) {
  while (g_nhandles > g_mark_handles) {
    uint16_t h = g_handles[--g_nhandles];
    (void)GlobalUnlock(h);
    (void)GlobalFree(h);
  }
  harness_log_clear(); /* DIFF copies the scenario's own API log at every run: it must not grow */
}
static void fill_random(void *p, size_t n) {
  uint8_t *b = p;
  for (size_t i = 0; i < n; i++) b[i] = (uint8_t)rnd();
}
/* The state of the game's random generator 8:0x8730: two non-zero dwords, as the scenarios of test_ai_kind_4.c do. */
static void seed_generator(void) {
  uint32_t s1 = rnd() | 1, s2 = rnd() | 1;
  memcpy(LINN(0x151e), &s1, 4);
  memcpy(LINN(0x1522), &s2, 4);
}


/* ---- the test doubles (docs/CONVENTIONS.md rule j2) ----
 * A double is a logged thunk: the first 5 bytes of the callee in the code segment image are replaced by a far jump to
 * an import (stub_handler), so the same bytes serve the ORIGINAL run and the C version's CALL_ORIG. Each call is an
 * entry of the API log (the argument words as pushed) and the handler stores a hash of DGROUP (everything below the
 * stack limit), of the watched far blocks and of the bytes a pointer argument names, so a call made before or after
 * a write it should follow (or precede) shows as a difference. The answer (ax, dx) and the bytes written to an
 * output buffer come from a queue the scenario fills (stub_push), else from the default answer. */
#define STUB_BLKSZ 0x6000
#define STUB_DEF 0x10      /* default return (ax, dx) of id: 4 bytes each */
#define STUB_QLEN 0x200    /* queue length of id (word) */
#define STUB_QIDX 0x280    /* queue index of id (word) */
#define STUB_Q 0x400       /* queue of id: STUB_QMAX entries of STUB_QENT bytes (ax, dx, 16 poke bytes) */
#define STUB_QENT 20
#define STUB_QMAX 32
#define STUB_LOG0 0x3800
static uint32_t g_stub_blk;

typedef struct StubCfg {
  const char *name;
  uint16_t seg, off;
  uint8_t nargs;  /* argument words */
  int8_t farw;    /* argument word index of a far pointer to farn bytes that are hashed, -1 none */
  uint16_t farn;
  int8_t ssw;     /* argument word index of a near pointer (SS) to ssn bytes that are hashed, -1 none */
  uint16_t ssn;
  int8_t pokew;   /* argument word index of a near pointer (SS) the queued poke bytes (up to 16) are written to, -1 none */
  uint8_t poken;
} StubCfg;

/* S_2AA4 and the ids after it are the callees of 18:0x59ba: they are installed by planner_stubs_install() only when that scenario runs
 * (the last one), since three of them are decompiled functions of this file whose own scenarios need their real code. */
enum { S_0630, S_2A74, S_6C1C, S_3BB4, S_2664, S_2732, S_21E4, S_2AA4, S_50EE, S_3558, S_3600, S_4CF4, S_52B6, S_419A, S_0F1A,
       S_26_0100, S_26_0810, S_573E, S_58B0, S_5584, S_7_2DBE, S_9_57F6, S_NSTUB };
enum { S_BASE_COUNT = S_2AA4, S_PLANNER_END = S_7_2DBE };
static const StubCfg g_stubs[S_NSTUB] = {
    [S_0630] = {"18:0630", 18, 0x0630, 2, -1, 0, 0, 0x8d, -1, 0},
    [S_2A74] = {"9:2a74", 9, 0x2a74, 2, -1, 0, -1, 0, -1, 0},
    [S_6C1C] = {"10:6c1c", 10, 0x6c1c, 2, -1, 0, 1, 0x7c, -1, 0},
    [S_3BB4] = {"18:3bb4", 18, 0x3bb4, 3, 0, 0x80, -1, 0, -1, 0},
    [S_2664] = {"18:2664", 18, 0x2664, 4, 0, 0x80, 2, 18, -1, 0},
    [S_2732] = {"18:2732", 18, 0x2732, 4, -1, 0, -1, 0, -1, 0},
    [S_21E4] = {"26:21e4", 26, 0x21e4, 7, 0, 0x38, -1, 0, 4, 16},
    [S_2AA4] = {"18:2aa4", 18, 0x2aa4, 0, -1, 0, -1, 0, -1, 0},
    [S_50EE] = {"18:50ee", 18, 0x50ee, 2, -1, 0, -1, 0, -1, 0},
    [S_3558] = {"18:3558", 18, 0x3558, 3, 0, 0x38, -1, 0, 2, 16},
    [S_3600] = {"18:3600", 18, 0x3600, 3, 0, 0x38, -1, 0, 2, 16},
    [S_4CF4] = {"18:4cf4", 18, 0x4cf4, 3, 0, 0x38, -1, 0, -1, 0},
    [S_52B6] = {"18:52b6", 18, 0x52b6, 3, 0, 0x38, -1, 0, -1, 0},
    [S_419A] = {"18:419a", 18, 0x419a, 1, -1, 0, -1, 0, -1, 0},
    [S_0F1A] = {"18:0f1a", 18, 0x0f1a, 0, -1, 0, -1, 0, -1, 0},
    [S_26_0100] = {"26:0100", 26, 0x0100, 1, -1, 0, -1, 0, -1, 0},
    [S_26_0810] = {"26:0810", 26, 0x0810, 1, -1, 0, -1, 0, -1, 0},
    [S_573E] = {"18:573e", 18, 0x573e, 4, 0, 0x38, -1, 0, -1, 0},
    [S_58B0] = {"18:58b0", 18, 0x58b0, 4, 0, 0x38, -1, 0, -1, 0},
    [S_5584] = {"18:5584", 18, 0x5584, 4, 0, 0x38, -1, 0, -1, 0},
    [S_7_2DBE] = {"7:2dbe", 7, 0x2dbe, 2, 0, 0x8d, -1, 0, -1, 0},
    [S_9_57F6] = {"9:57f6", 9, 0x57f6, 2, 0, 0x8d, -1, 0, -1, 0},
};

#define NWATCH 12
static struct { uint32_t fp; uint32_t len; } g_watch[NWATCH];
static unsigned g_nwatch;
UNUSED static void watch_clear(void) { g_nwatch = 0; }
UNUSED static void watch_add(uint32_t fp, uint32_t len) {
  CHECK(g_nwatch < NWATCH);
  g_watch[g_nwatch].fp = fp;
  g_watch[g_nwatch].len = len;
  g_nwatch++;
}
static uint64_t hmix(uint64_t h, const void *p, size_t n) {
  const uint8_t *b = p;
  size_t i = 0;
  for (; i + 8 <= n; i += 8) {
    uint64_t w;
    memcpy(&w, b + i, 8);
    h = (h ^ w) * 0x9E3779B97F4A7C15ull;
    h ^= h >> 29;
  }
  for (; i < n; i++) h = (h ^ b[i]) * 0x100000001B3ull;
  return h;
}
static void stub_handler(HCall *c) {
  const StubCfg *cfg = &g_stubs[c->ordinal];
  uint8_t *blk = LIN(g_stub_blk);
  uint16_t qlen, qidx;
  memcpy(&qlen, blk + STUB_QLEN + 2 * c->ordinal, 2);
  memcpy(&qidx, blk + STUB_QIDX + 2 * c->ordinal, 2);
  uint64_t h = 1469598103934665603ull;
  h = hmix(h, LINN(0), harness_stack_limit());
  for (unsigned i = 0; i < g_nwatch; i++) h = hmix(h, LIN(g_watch[i].fp), g_watch[i].len);
  if (cfg->farw >= 0) {
    uint32_t fp = (uint32_t)hcall_word(c, (unsigned)cfg->farw) | ((uint32_t)hcall_word(c, (unsigned)cfg->farw + 1) << 16);
    if (fp != 0) h = hmix(h, LIN(fp), cfg->farn);
  }
  if (cfg->ssw >= 0 && cfg->ssn) {
    uint16_t p = hcall_word(c, (unsigned)cfg->ssw);
    h = hmix(h, LIN(MK_FP(c->regs->ss, p)), cfg->ssn);
  }
  uint16_t at;
  memcpy(&at, blk, 2);
  if (at + 4 > STUB_BLKSZ || at < STUB_LOG0) at = STUB_LOG0;
  uint32_t h32 = (uint32_t)(h ^ (h >> 32));
  memcpy(blk + at, &h32, 4);
  at = (uint16_t)(at + 4);
  memcpy(blk, &at, 2);
  if (qidx < qlen) {
    const uint8_t *e = blk + STUB_Q + (size_t)c->ordinal * STUB_QMAX * STUB_QENT + (size_t)qidx * STUB_QENT;
    c->ret = (uint32_t)e[0] | ((uint32_t)e[1] << 8) | ((uint32_t)e[2] << 16) | ((uint32_t)e[3] << 24);
    if (cfg->pokew >= 0 && cfg->poken) {
      uint16_t p = hcall_word(c, (unsigned)cfg->pokew);
      if (p != 0) memcpy(LIN(MK_FP(c->regs->ss, p)), e + 4, cfg->poken);
    }
    qidx++;
    memcpy(blk + STUB_QIDX + 2 * c->ordinal, &qidx, 2);
  } else {
    memcpy(&c->ret, blk + STUB_DEF + 4 * c->ordinal, 4);
  }
}
UNUSED static void stub_def(unsigned id, uint16_t ax, uint16_t dx) {
  uint32_t v = ((uint32_t)dx << 16) | ax;
  memcpy((uint8_t *)LIN(g_stub_blk) + STUB_DEF + 4 * id, &v, 4);
}
static void stubs_clear_all(void) {
  uint8_t *blk = LIN(g_stub_blk);
  for (unsigned id = 0; id < S_NSTUB; id++) {
    memset(blk + STUB_QLEN + 2 * id, 0, 2);
    memset(blk + STUB_QIDX + 2 * id, 0, 2);
    stub_def(id, 0, 0);
  }
  uint16_t at = STUB_LOG0;
  memcpy(blk, &at, 2);
}
/* Queues one return (dx:ax) and the bytes written to the output buffer (poke, up to 16, may be NULL). */
UNUSED static void stub_push(unsigned id, uint16_t ax, uint16_t dx, const void *poke) {
  uint8_t *blk = LIN(g_stub_blk);
  uint16_t n;
  memcpy(&n, blk + STUB_QLEN + 2 * id, 2);
  CHECK(n < STUB_QMAX);
  uint8_t *e = blk + STUB_Q + (size_t)id * STUB_QMAX * STUB_QENT + (size_t)n * STUB_QENT;
  memcpy(e, &ax, 2);
  memcpy(e + 2, &dx, 2);
  memset(e + 4, 0, 16);
  if (poke) memcpy(e + 4, poke, 16);
  n++;
  memcpy(blk + STUB_QLEN + 2 * id, &n, 2);
}
static bool g_stub_on[S_NSTUB];
static void stubs_install(unsigned first, unsigned end) {
  for (unsigned i = first; i < end; i++) {
    const StubCfg *cfg = &g_stubs[i];
    if (g_stub_on[i]) continue;
    g_stub_on[i] = true;
    uint32_t th = harness_add_import("STUBS", (uint16_t)i, cfg->name, HK_VARARGS, (uint16_t)(2 * cfg->nargs), HR_RET32, stub_handler);
    CHECK(th != 0);
    uint8_t c[5] = {0xEA, (uint8_t)th, (uint8_t)(th >> 8), (uint8_t)(th >> 16), (uint8_t)(th >> 24)};
    memcpy(LIN(MK_FP(SEG_SEL(cfg->seg), cfg->off)), c, sizeof c);
  }
}
static void stubs_init(void) {
  g_stub_blk = gblock(STUB_BLKSZ);
  CHECK_EQ(LO(g_stub_blk), 0);
  /* S_0630, S_2664 and S_2732 are decompiled functions of this file: their own scenarios need the real code, so the scenarios that
   * double them switch the stub on with double_on() (which also registers the adapter), after all the own scenarios have run. */
  stubs_install(S_2A74, S_2664);
  stubs_install(S_21E4, S_BASE_COUNT);
  stubs_clear_all();
}

/* Rule j2 justification for double_on(): 18:0x0630, 18:0x2664 and 18:0x2732 are decompiled (this file tests them), but the scenarios of
 * the other functions of this file keep them as test doubles: those scenarios script their answers to reach the branches of the
 * function under test and check the call (arguments, order, DGROUP at call time), not what the callees compute. The C version of the
 * functions under test reaches them through rt_call_far, which would run the C function, so an adapter makes rt_call_far run the
 * stubbed code (as double_21_1e2a in tests/scenarios/ai/test_ai_kinds_2_3_7.c). The stub and the adapter replace the real code from the
 * first double_on() on, so the own scenarios of these functions run before. */
#define STUB_ADAPTER(name, seg, off, nargs, ...)                                                          \
  static uint32_t name(uint16_t ss, uint16_t sp, Regs16 *r) {                                             \
    (void)r;                                                                                              \
    return rt_call_orig(seg, off, FAR_CDECL, nargs, __VA_ARGS__);                                         \
  }
STUB_ADAPTER(double_18_0630, 18, 0x0630, 2, DT_ARG16(ss, sp, 4), DT_ARG16(ss, sp, 6))
STUB_ADAPTER(double_18_2664, 18, 0x2664, 4, DT_ARG16(ss, sp, 4), DT_ARG16(ss, sp, 6), DT_ARG16(ss, sp, 8), DT_ARG16(ss, sp, 10))
STUB_ADAPTER(double_18_2732, 18, 0x2732, 4, DT_ARG16(ss, sp, 4), DT_ARG16(ss, sp, 6), DT_ARG16(ss, sp, 8), DT_ARG16(ss, sp, 10))
static void double_on(unsigned id) {
  static const DtEntry adapters[S_NSTUB] = {
      [S_0630] = {18, 0x0630, "double_18_0630", FAR_CDECL, double_18_0630, 1},
      [S_2664] = {18, 0x2664, "double_18_2664", FAR_CDECL, double_18_2664, 1},
      [S_2732] = {18, 0x2732, "double_18_2732", FAR_CDECL, double_18_2732, 1},
  };
  if (g_stub_on[id]) return;
  stubs_install(id, id + 1);
  difftest_register(&adapters[id]);
}

/* ---- 18:0x60b2 list_own_planets_shuffled ---- */

static void t_60b2(void) {
  enum { MAXP = 24 };
  uint32_t planets = gblock(MAXP * 0x38 + 8), list = gblock(MAXP * 4 + 16);
  test_mark();
  for (unsigned it = 0; it < 1500; it++) {
    g_rng = 0x60b20001u + 0x9e3779b9u * (it + 1);
    test_release();
    unsigned np = rn(10) == 0 ? 0 : rn(MAXP + 1);
    uint16_t me = (uint16_t)rn(5);
    DS_W(0x014c) = me;
    DS_W(0x00b6) = LO(planets);
    DS_W(0x00b8) = HI(planets);
    DS_W(0x4d96) = (uint16_t)np;
    for (unsigned k = 0; k < np; k++) {
      uint8_t *pl = (uint8_t *)LIN(planets) + k * 0x38;
      fill_random(pl, 0x38);
      uint16_t owner = (uint16_t)(rn(3) == 0 ? me : rn(6) == 0 ? 0xffff : rn(5));
      memcpy(pl + 2, &owner, 2);
    }
    DS_W(0x1608) = LO(list);
    DS_W(0x160a) = HI(list);
    DS_W(0x4b62) = (uint16_t)rnd();
    fill_random(LIN(list), MAXP * 4 + 8);
    DS_B(0x0791) = (uint8_t)(rn(4) == 0 ? rnd() | 8 : rnd() & ~8u);
    seed_generator();
    DIFF(18, 0x60b2, FAR_CDECL);
  }
}

/* ---- 18:0x5fe6 free_planet_in_reach ---- */

/* An integer pair (dx, dy) with dx * dx + dy * dy == target, or (-1, -1). */
static void square_pair(int32_t target, int32_t *dx, int32_t *dy) {
  for (int32_t x = 0; x * x <= target; x++) {
    int32_t rest = target - x * x, y = 0;
    while (y * y < rest) y++;
    if (y * y == rest) { *dx = x; *dy = y; return; }
  }
  *dx = *dy = -1;
}

static void t_5fe6(void) {
  enum { MAXP = 20 };
  uint32_t word = gblock(0x40), info = gblock(MAXP * 16 + 16);
  test_mark();
  static const int32_t limits[] = {62500, 62501, 62499, 90000, 90001, 89999, 121476, 121477, 121475, 10000000, 10000001};
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x5fe60001u + 0x9e3779b9u * (it + 1);
    test_release();
    unsigned np = 1 + rn(MAXP);
    DS_W(0x007a) = (uint16_t)np;
    DS_W(0x1600) = LO(info);
    DS_W(0x1602) = HI(info);
    fill_random(LIN(info), MAXP * 16 + 8);
    for (unsigned k = 0; k < np; k++) ((uint8_t *)LIN(info))[k * 16 + 0xd] = (uint8_t)(rn(3) == 0 ? 0 : rn(2));
    DS_W(0x0082) = (uint16_t)(rn(5) == 0 ? 0x3b + rn(3) : rn(200));
    for (unsigned k = 0; k < np; k++) {
      uint16_t x = (uint16_t)(1000 + rn(400)), y = (uint16_t)(1000 + rn(400));
      DS_W((uint16_t)(0x31ba + 4 * k)) = x;
      DS_W((uint16_t)(0x31bc + 4 * k)) = y;
    }
    unsigned me = rn(np);
    *(uint16_t *)LIN(word) = (uint16_t)me;
    if (rn(2)) { /* the nearest free planet exactly at a limit of the rules: put one at distance sqrt(limit) from planet me */
      int32_t dx, dy;
      square_pair(limits[rn(sizeof limits / sizeof limits[0])], &dx, &dy);
      if (dx >= 0) {
        unsigned other = rn(np);
        DS_W((uint16_t)(0x31ba + 4 * other)) = (uint16_t)(DS_W((uint16_t)(0x31ba + 4 * me)) + (uint16_t)dx);
        DS_W((uint16_t)(0x31bc + 4 * other)) = (uint16_t)(DS_W((uint16_t)(0x31bc + 4 * me)) + (uint16_t)dy);
        for (unsigned k = 0; k < np; k++)
          if (k != other) ((uint8_t *)LIN(info))[k * 16 + 0xd] = (uint8_t)(rn(4) ? 1 : 0);
        ((uint8_t *)LIN(info))[other * 16 + 0xd] = 0;
        if (other != me) ((uint8_t *)LIN(info))[me * 16 + 0xd] = 1;
      }
    }
    seed_generator();
    DIFF(18, 0x5fe6, FAR_CDECL, LO(word), HI(word));
  }
}

/* ---- 18:0x5e0e square_minefield_counts ---- */

static void t_5e0e(void) {
  enum { MAXO = 8 };
  uint32_t objs = gblock(MAXO * 0x12 + 16);
  test_mark();
  for (unsigned it = 0; it < 2000; it++) {
    g_rng = 0x5e0e0001u + 0x9e3779b9u * (it + 1);
    test_release();
    unsigned no = rn(8) == 0 ? 0 : rn(MAXO + 1);
    DS_W(0x188e) = LO(objs);
    DS_W(0x1890) = HI(objs);
    DS_W(0x1892) = (uint16_t)no;
    for (unsigned k = 0; k < no; k++) {
      uint8_t *ob = (uint8_t *)LIN(objs) + k * 0x12;
      fill_random(ob, 0x12);
      static const uint8_t kinds[] = {0x00, 0x00, 0x00, 0x20, 0x40, 0x60, 0x80, 0xe0};
      ob[1] = (uint8_t)((ob[1] & 0x1f) | kinds[rn(sizeof kinds)]);
      uint32_t v = rn(5) == 0 ? rn(20) : rn(4) == 0 ? rn(0x7fffffffu) : rn(3) == 0 ? (uint32_t)rn(1000) * rn(1000) : rn(200000);
      if (rn(6) == 0) { uint32_t r = rn(2000); v = r * r + rn(2); } /* just at and below a perfect square */
      if (rn(8) == 0) { uint32_t r = rn(1000) + 1; v = r * r - 1; }
      memcpy(ob + 6, &v, 4);
    }
    DIFF(18, 0x5e0e, FAR_CDECL);
  }
}


/* ---- 18:0x5d3c count_ships_and_retire_designs ---- */

static void t_5d3c(void) {
  double_on(S_0630);
  test_mark();
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x5d3c0001u + 0x9e3779b9u * (it + 1);
    test_release();
    stubs_clear_all();
    uint16_t turn = (uint16_t)(rn(8) == 0 ? rn(4) : 5 + rn(200));
    DS_W(0x0082) = turn;
    for (unsigned d = 0; d < 16; d++) {
      uint8_t *dd = LINN((uint16_t)(0x417a + d * 0x8d));
      fill_random(dd, 0x8d);
      dd[0x7c] = (uint8_t)(rn(4) == 0 ? dd[0x7c] | 2 : dd[0x7c] & ~2);
      uint16_t stamp = (uint16_t)(rn(5) == 0 ? turn - rn(3) : rn(5) == 0 ? turn + 1 + rn(3) : rn(220));
      if (rn(4) == 0) stamp = (uint16_t)(turn - 3);
      memcpy(dd + 0x7d, &stamp, 2);
      uint32_t progress = rn(3) == 0 ? 0 : rn(5) == 0 ? rn(0x30000) : rn(8000);
      memcpy(dd + 0x83, &progress, 4);
    }
    int16_t first = (int16_t)rn(16), last = (int16_t)rn(16);
    if (rn(3) != 0 && last < first) { int16_t t = first; first = last; last = t; }
    fill_random(LINN(0x3a00), 0x40);
    uint16_t age = (uint16_t)(rn(6) == 0 ? rn(300) : rn(30));
    stub_def(S_0630, (uint16_t)rnd(), 0);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(18, 0x5d3c, FAR_CDECL, (uint16_t)first, (uint16_t)last, age, 0x3a00, 0x3a10);
  }
}

/* ---- fleets in the game's heaps (as test_objects.c builds them for 7:0x213c) ---- */

#define SEL12 MEM_SEL_SEG(12)
/* A waypoint list block (typed array of 0x12-byte entries): capacity, count entries filled. */
static uint32_t mklist(uint8_t capacity, uint8_t count) {
  uint16_t w[] = {0x12, capacity, 0};
  uint32_t q = harness_call(SEL12, 0x0568, HCONV_CDECL, w, 3, NULL);
  CHECK(q != 0);
  uint8_t *p = LIN(q);
  p[3] = count;
  fill_random(p + 4, (size_t)0x12 * capacity);
  return q;
}
static uint32_t heap_alloc_(uint16_t size, uint16_t heap) {
  uint16_t a[] = {size, heap};
  uint32_t p = harness_call(SEL12, 0x0232, HCONV_CDECL, a, 2, NULL);
  CHECK(p != 0);
  return p;
}
/* A fleet table in the heaps: the pointer array from heap 6, the n records (0x7c bytes) from heap 5 with a waypoint list
 * from the typed arrays each; ids (owner << 9) | k. */
static uint32_t g_hfleet[16];
static void heap_fleets_world(unsigned n, const uint8_t *owners) {
  uint32_t array = n ? heap_alloc_((uint16_t)(n * 4), 6) : 0;
  unsigned counts[16] = {0}, local[16] = {0};
  for (unsigned k = 0; k < n; k++) {
    g_hfleet[k] = heap_alloc_(0x7c, 5);
    uint8_t *f = LIN(g_hfleet[k]);
    fill_random(f, 0x7c);
    uint16_t id = (uint16_t)((owners[k] << 9) | local[owners[k]]++), ow = owners[k];
    counts[owners[k]]++;
    memcpy(f, &id, 2);
    memcpy(f + 2, &ow, 2);
    f[5] &= (uint8_t)~4;
    uint16_t pl = rn(3) == 0 ? 0xffff : (uint16_t)rn(3);
    memcpy(f + 6, &pl, 2);
    uint32_t wp = mklist(3, 1), nm = 0;
    memcpy(f + 0x64, &wp, 4);
    memcpy(f + 0x78, &nm, 4);
    memcpy((uint8_t *)LIN(array) + 4 * k, &g_hfleet[k], 4);
  }
  DS_W(0x00ba) = LO(array);
  DS_W(0x00bc) = HI(array);
  DS_W(0x553a) = (uint16_t)n;
  for (unsigned o = 0; o < 16; o++) {
    uint16_t w = (uint16_t)((rnd() & 0xf000) | (rn(10) == 0 ? 0xfff : counts[o]));
    memcpy(LINN((uint16_t)(0x5a68 + 0xc0 * o)), &w, 2);
  }
  for (unsigned k = 0; k < 8; k++) { /* the planet positions DS:0x31ba */
    uint32_t xy = rnd();
    memcpy(LINN((uint16_t)(0x31ba + 4 * k)), &xy, 4);
  }
}

/* ---- 18:0x5bae split_fleets_by_design ---- */

static void t_5bae(void) {
  test_mark();
  for (unsigned it = 0; it < 1200; it++) {
    g_rng = 0x5bae0001u + 0x9e3779b9u * (it + 1);
    test_release();
    stubs_clear_all();
    unsigned n = 1 + rn(5);
    uint8_t owners[5];
    uint8_t o = 0;
    for (unsigned k = 0; k < n; k++) {
      if (rn(3) == 0 && o < 3) o++;
      owners[k] = o;
    }
    heap_fleets_world(n, owners);
    uint16_t me = owners[rn(n)];
    DS_W(0x014c) = me;
    if (rn(6) == 0) { uint16_t w = (uint16_t)(0x1f3 + rn(3)); memcpy(LINN((uint16_t)(0x5a68 + 0xc0 * me)), &w, 2); } /* around the limit of 500 fleets */
    uint8_t chosen[16];
    for (unsigned d = 0; d < 16; d++) chosen[d] = (uint8_t)(rn(6) == 0 ? 1 + rn(200) : 0);
    if (rn(12) == 0) memset(chosen, 0, 16);
    memcpy(LINN(0x3a30), chosen, 16);
    int mixed_at = -1;
    for (unsigned k = 0; k < n; k++) {
      uint8_t *f = LIN(g_hfleet[k]);
      f[5] = (uint8_t)(rn(6) == 0 ? f[5] | 4 : f[5] & ~4);
      for (unsigned d = 0; d < 16; d++) {
        int16_t ships = (int16_t)(rn(3) == 0 ? 0 : rn(10) == 0 ? (int)(0 - rn(3)) : (int)(1 + rn(5)));
        if (rn(2) && d > 5) ships = 0;
        memcpy(f + 0x0c + 2 * d, &ships, 2);
      }
      /* at most one fleet of the player is mixed: the double of 9:0x2a74 loads nothing, so the buffer DS:0x4b8c is the one
       * mixed fleet and the search ends after its split (else the same fleet would be split again and again) */
      uint16_t owner;
      memcpy(&owner, f + 2, 2);
      if (owner != me || (f[5] & 4)) continue;
      bool has_chosen = false, has_other = false;
      for (unsigned d = 0; d < 16; d++) {
        int16_t ships;
        memcpy(&ships, f + 0x0c + 2 * d, 2);
        if (ships > 0) { if (chosen[d]) has_chosen = true; else has_other = true; }
      }
      if (has_chosen && has_other) {
        if (mixed_at >= 0) { /* a second mixed fleet: its chosen designs go */
          for (unsigned d = 0; d < 16; d++) if (chosen[d]) memset(f + 0x0c + 2 * d, 0, 2);
        } else {
          mixed_at = (int)k;
        }
      }
    }
    unsigned pick = mixed_at >= 0 ? (unsigned)mixed_at : rn(n);
    memcpy(LINN(0x4b8c), LIN(g_hfleet[pick]), 0x7c); /* the selected fleet the double of 9:0x2a74 would have loaded */
    DS_W(0x4b86) = rn(4) == 0 ? 0xffff : (uint16_t)rn(n + 2);
    DS_B(0x0795) = (uint8_t)rnd();
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    if (getenv("SEG18_TRACE")) { fprintf(stdout, "5bae it=%u n=%u fleets=%x %x %x\n", it, n, g_hfleet[0], n > 1 ? g_hfleet[1] : 0, n > 2 ? g_hfleet[2] : 0); fprintf(stdout, "  lin f0=%zx fN=%zx\n", (size_t)((uint8_t *)LIN(g_hfleet[0]) - mem_arena()), (size_t)((uint8_t *)LIN(g_hfleet[n - 1]) - mem_arena())); { const uint8_t *q = mem_arena() + 0x388a1e4; fprintf(stdout, "  pre %02x %02x %02x %02x | %02x\n", q[0], q[1], q[2], q[3], mem_arena()[0x388a1e0]); } fflush(stdout); }
    DIFF(18, 0x5bae, FAR_CDECL, 0x3a30);
  }
}

/* ---- 18:0x5e82 follow_nearest_fleet ---- */

static void t_5e82(void) {
  double_on(S_2664);
  enum { MAXF = 8 };
  uint32_t fleets = gblock(MAXF * 0x7c + 8), array = gblock((MAXF + 2) * 4 + 8), outside = gblock(0x7c + 8);
  test_mark();
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x5e820001u + 0x9e3779b9u * (it + 1);
    test_release();
    stubs_clear_all();
    unsigned n = rn(MAXF + 1);
    uint16_t me = (uint16_t)rn(3);
    DS_W(0x014c) = me;
    DS_W(0x00ba) = LO(array);
    DS_W(0x00bc) = HI(array);
    DS_W(0x553a) = (uint16_t)(rn(10) == 0 ? n + 1 + rn(2) : n);
    memset(LIN(array), 0, (MAXF + 2) * 4);
    for (unsigned k = 0; k < n; k++) {
      uint8_t *f = (uint8_t *)LIN(fleets) + k * 0x7c;
      fill_random(f, 0x7c);
      uint16_t owner = (uint16_t)(rn(3) == 0 ? rn(3) : me), id = (uint16_t)(k + 1);
      memcpy(f, &id, 2);
      memcpy(f + 2, &owner, 2);
      uint16_t x = (uint16_t)(1000 + rn(30)), y = (uint16_t)(1000 + rn(30));
      memcpy(f + 8, &x, 2);
      memcpy(f + 10, &y, 2);
      for (unsigned d = 0; d < 16; d++) {
        uint16_t c = (uint16_t)(rn(4) == 0 ? 1 + rn(9) : 0);
        memcpy(f + 0x0c + 2 * d, &c, 2);
      }
      uint32_t fp = MK_FP(HI(fleets), (uint16_t)(LO(fleets) + k * 0x7c));
      if (rn(15) != 0) memcpy((uint8_t *)LIN(array) + 4 * k, &fp, 4);
    }
    uint32_t param;
    if (n && rn(3)) param = MK_FP(HI(fleets), (uint16_t)(LO(fleets) + rn(n) * 0x7c));
    else { param = outside; fill_random(LIN(outside), 0x7c); }
    {
      uint16_t x = (uint16_t)(1000 + rn(30)), y = (uint16_t)(1000 + rn(30));
      memcpy((uint8_t *)LIN(param) + 8, &x, 2);
      memcpy((uint8_t *)LIN(param) + 10, &y, 2);
    }
    int16_t lowest = (int16_t)rn(16), highest = (int16_t)rn(16);
    if (rn(4) != 0 && highest < lowest) { int16_t t = lowest; lowest = highest; highest = t; }
    int32_t near_limit = (int32_t)rn(rn(2) ? 8 : 40), far_limit = near_limit + (int32_t)rn(rn(2) ? 8 : 40);
    if (rn(12) == 0) { near_limit = (int32_t)rnd(); far_limit = (int32_t)rnd(); }
    if (n && rn(3) == 0) { /* one fleet exactly at the limit distances of the rules */
      unsigned k = rn(n);
      uint8_t *f = (uint8_t *)LIN(fleets) + k * 0x7c;
      uint16_t px, py;
      memcpy(&px, (uint8_t *)LIN(param) + 8, 2);
      memcpy(&py, (uint8_t *)LIN(param) + 10, 2);
      int32_t d = rn(2) ? near_limit : far_limit;
      d += (int32_t)rn(3) - 1;
      uint16_t x = (uint16_t)(px + d), y = py;
      memcpy(f + 8, &x, 2);
      memcpy(f + 10, &y, 2);
    }
    seed_generator();
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(18, 0x5e82, FAR_CDECL, LO(param), HI(param), (uint16_t)lowest, (uint16_t)highest, (uint16_t)near_limit, (uint16_t)((uint32_t)near_limit >> 16), (uint16_t)far_limit,
         (uint16_t)((uint32_t)far_limit >> 16));
  }
}

/* ---- production lists: 18:0x58b0, 18:0x573e, 18:0x5584 ---- */

/* A ProdItem: quantity (10 bits), item index (7 bits: w0 >> 10 and bit 0 of w1), kind bits 1 to 3 of w1. */
static uint32_t item_dword(unsigned quantity, unsigned item, unsigned kind, unsigned extra) {
  uint16_t w0 = (uint16_t)((quantity & 0x3ff) | ((item & 0x3f) << 10)), w1 = (uint16_t)(((item >> 6) & 1) | (kind << 1) | (extra << 4));
  return (uint32_t)w0 | ((uint32_t)w1 << 16);
}

static void t_58b0(void) {
  double_on(S_2732);
  enum { MAXI = 12 };
  uint32_t planet = gblock(0x38 + 8), list = gblock(4 * MAXI + 16);
  test_mark();
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x58b00001u + 0x9e3779b9u * (it + 1);
    test_release();
    stubs_clear_all();
    uint8_t *pl = LIN(planet);
    fill_random(pl, 0x38);
    int32_t colonists = rn(8) == 0 ? (int32_t)(0x63f + rn(3)) : rn(6) == 0 ? (int32_t)rnd() : (int32_t)(0x640 + rn(rn(2) ? 200000 : 40000));
    memcpy(pl + 0x28, &colonists, 4);
    uint32_t wanted = (uint32_t)(colonists / 0x50);
    uint16_t defence = (uint16_t)(rn(3) == 0 ? (wanted + rn(3) - 1) : rn(0x1000));
    if (rn(5) == 0) defence |= 0xf000 & (uint16_t)rnd(); /* the high nibble is ignored */
    memcpy(pl + 0x18, &defence, 2);
    unsigned nl = rn(8) == 0 ? 0 : rn(MAXI + 1);
    DS_W(0x0cd2) = LO(list);
    DS_W(0x0cd4) = HI(list);
    uint8_t *lb = LIN(list);
    memset(lb, 0, 4 * MAXI + 8);
    lb[3] = (uint8_t)nl;
    for (unsigned k = 0; k < nl; k++) {
      uint32_t d = rn(5) == 0 ? item_dword(rn(5), 9, 1, 0) : rn(4) == 0 ? item_dword(rn(5), 9 + 64, 1, 0) : rn(4) == 0 ? item_dword(rn(5), rn(12), 1, 0) : rnd();
      memcpy(lb + 4 + 4 * k, &d, 4);
    }
    unsigned ne = rn(6) == 0 ? 0 : rn(MAXI + 1);
    DS_W(0x5a62) = 0x3b00;
    DS_W(0x6686) = (uint16_t)ne;
    for (unsigned k = 0; k < ne + 2; k++) {
      uint32_t d = rn(2) ? item_dword(rn(3) == 0 ? 0 : rn(rn(2) ? 4 : 1200), 9, 1, 0) : rn(5) == 0 ? item_dword(rn(5), 9 + 64, 1, 0) : rnd();
      memcpy(LINN((uint16_t)(0x3b00 + 4 * k)), &d, 4);
    }
    stub_def(S_2732, (uint16_t)rnd(), 0);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(18, 0x58b0, FAR_CDECL, LO(planet), HI(planet));
  }
}

static void t_573e(void) {
  double_on(S_2732);
  enum { MAXI = 12 };
  uint32_t planet = gblock(0x38 + 8), list = gblock(4 * MAXI + 16);
  test_mark();
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x573e0001u + 0x9e3779b9u * (it + 1);
    test_release();
    stubs_clear_all();
    fill_random(LIN(planet), 0x38);
    DS_W(0x014c) = (uint16_t)rn(4);
    unsigned nl = rn(8) == 0 ? 0 : rn(MAXI + 1);
    DS_W(0x0cd2) = LO(list);
    DS_W(0x0cd4) = HI(list);
    uint8_t *lb = LIN(list);
    memset(lb, 0, 4 * MAXI + 8);
    lb[3] = (uint8_t)nl;
    static const unsigned stock[] = {0x12, 0x13, 0x1a, 0x1b, 0x1f}; /* items from 0x4800 to 0x6800: 18 .. 26 */
    for (unsigned k = 0; k < nl; k++) {
      uint32_t d = rn(6) == 0 ? item_dword(rn(5), stock[rn(5)], 1, 0) : rn(4) == 0 ? item_dword(rn(5), rn(40), 1, 0) : rnd();
      if (rn(6) == 0) d = (d & ~0x1fc00u) | (rn(2) ? 0x4800u : 0x6800u) | (rn(2) ? 0x400u : 0);
      memcpy(lb + 4 + 4 * k, &d, 4);
    }
    unsigned ne = rn(6) == 0 ? 0 : rn(MAXI + 1);
    DS_W(0x5a62) = 0x3b00;
    DS_W(0x6686) = (uint16_t)ne;
    for (unsigned k = 0; k < ne + 2; k++) {
      uint32_t d = rn(2) ? item_dword(rn(500), 18 + rn(9), 1, 0) : rn(5) == 0 ? item_dword(rn(5), rn(80), 1, 0) : rnd();
      if (rn(5) == 0) d = (d & ~0x1fc00u) | (rn(2) ? 0x4800u : 0x6800u) | (rn(3) == 0 ? 0x400u : 0) | (rn(3) == 0 ? 0x10000u : 0);
      memcpy(LINN((uint16_t)(0x3b00 + 4 * k)), &d, 4);
    }
    int32_t avail[4], spent[4], cost[4];
    for (unsigned k = 0; k < 4; k++) {
      cost[k] = rn(4) == 0 ? 0 : rn(8) == 0 ? -(int32_t)rn(100) : (int32_t)rn(rn(2) ? 60 : 3000);
      spent[k] = (int32_t)rn(2000);
      avail[k] = spent[k] + (cost[k] > 0 ? cost[k] : 0) + (int32_t)rn(3) - 1; /* around the limit */
      if (rn(4) == 0) avail[k] = (int32_t)rn(5000);
      if (rn(15) == 0) { spent[k] = 0x7fffffff - (int32_t)rn(10); }
    }
    memcpy(LINN(0x3a00), avail, 16);
    memcpy(LINN(0x3a20), spent, 16);
    uint8_t poke[16];
    memcpy(poke, cost, 16);
    stub_push(S_21E4, (uint16_t)rnd(), 0, poke);
    stub_def(S_2732, (uint16_t)rnd(), 0);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(18, 0x573e, FAR_CDECL, LO(planet), HI(planet), 0x3a00, 0x3a20);
  }
}

/* Rule j2 justification: 26:0x21e4 (the cost of a production item) is decompiled (segment 26, diffed in tests/scenarios/ui/test_production_dialog.c), but
 * here it stays a test double: the real function reads the planet copy, the production queue and the player tables, which these
 * scenarios do not build. The C version of the functions under test reaches it through rt_call_far, which would run the C function,
 * so an adapter makes rt_call_far run the stubbed code instead (as double_21_1e2a in tests/scenarios/ai/test_ai_kinds_2_3_7.c). Blind spot:
 * only the call (arguments, the 0x38 bytes of the planet, all of DGROUP at call time) is checked, not what it computes. */
static uint32_t double_26_21e4(uint16_t ss, uint16_t sp, Regs16 *r) {
  (void)r;
  return rt_call_orig(26, 0x21e4, FAR_CDECL, 7, DT_ARG16(ss, sp, 4), DT_ARG16(ss, sp, 6), DT_ARG16(ss, sp, 8), DT_ARG16(ss, sp, 10), DT_ARG16(ss, sp, 12),
                      DT_ARG16(ss, sp, 14), DT_ARG16(ss, sp, 16));
}

static void t_5584(void) {
  double_on(S_2732);
  enum { MAXI = 12 };
  uint32_t planet = gblock(0x38 + 8), list = gblock(4 * MAXI + 16);
  test_mark();
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x55840001u + 0x9e3779b9u * (it + 1);
    test_release();
    stubs_clear_all();
    uint8_t *pl = LIN(planet);
    fill_random(pl, 0x38);
    uint16_t me = (uint16_t)rn(4);
    DS_W(0x014c) = me;
    uint8_t *row = LINN((uint16_t)(0x5a64 + 0xc0 * me));
    fill_random(row, 0xc0);
    if (rn(8) == 0) row[7] = (uint8_t)((row[7] & 0x1f) | 0x80);
    else row[7] &= (uint8_t)~0xe0u * (rn(2) ? 1 : 0) | 0x1f;
    int32_t colonists = rn(6) == 0 ? (int32_t)(0xc7 + rn(3)) : rn(8) == 0 ? (int32_t)rnd() : (int32_t)(rn(5000));
    memcpy(pl + 0x28, &colonists, 4);
    for (unsigned a = 0; a < 3; a++) {
      pl[0x0c + a] = (uint8_t)(rn(3) == 0 ? row[0x10 + a] : rn(4) == 0 ? row[0x10 + a] + 1 : rnd());
      if (rn(5) == 0) pl[0x0c + a] = (uint8_t)(row[0x10 + a] + 100 + rn(50)); /* distances across the sign */
    }
    if (rn(6) == 0) for (unsigned a = 0; a < 3; a++) pl[0x0c + a] = row[0x10 + a]; /* the same environment */
    unsigned nl = rn(8) == 0 ? 0 : rn(MAXI + 1);
    DS_W(0x0cd2) = LO(list);
    DS_W(0x0cd4) = HI(list);
    uint8_t *lb = LIN(list);
    memset(lb, 0, 4 * MAXI + 8);
    lb[3] = (uint8_t)nl;
    for (unsigned k = 0; k < nl; k++) {
      uint32_t d = rn(6) == 0 ? item_dword(rn(5), 12, 1, 0) : rn(4) == 0 ? item_dword(rn(5), rn(30), 1, 0) : rnd();
      if (rn(8) == 0) d = (d & ~0x1fc00u) | 0x3000u | (rn(2) ? 0x10000u : 0);
      memcpy(lb + 4 + 4 * k, &d, 4);
    }
    unsigned ne = rn(6) == 0 ? 0 : rn(MAXI + 1);
    DS_W(0x5a62) = 0x3b00;
    DS_W(0x6686) = (uint16_t)ne;
    for (unsigned k = 0; k < ne + 2; k++) {
      uint32_t d = rn(2) ? item_dword(rn(3) == 0 ? 0 : rn(rn(2) ? 4 : 1200), 12, 1, 0) : rn(5) == 0 ? item_dword(rn(5), 12 + 64, 1, 0) : rnd();
      memcpy(LINN((uint16_t)(0x3b00 + 4 * k)), &d, 4);
    }
    int32_t cost[4], spent[4];
    for (unsigned k = 0; k < 4; k++) {
      cost[k] = rn(4) == 0 ? 0 : rn(8) == 0 ? -(int32_t)rn(100) : (int32_t)rn(3000);
      spent[k] = (int32_t)rnd();
    }
    memcpy(LINN(0x3a20), spent, 16);
    uint8_t poke[16];
    memcpy(poke, cost, 16);
    stub_push(S_21E4, (uint16_t)rnd(), 0, poke);
    stub_def(S_2732, (uint16_t)rnd(), 0);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(18, 0x5584, FAR_CDECL, LO(planet), HI(planet), 0x3a00, 0x3a20);
  }
}

/* ---- 18:0x0366 best_part_for_slot ----
 * 2:0x50f8 (check_item_usable) runs for real in the original and in the C version; its callees 28:0x21ee, 28:0x2230 and 27:0x4af6 read the
 * current player's row, which the scenario fills at random (and sometimes no current player). */
static void t_0366(void) {
  enum { OUT_AT = 0x3a40 };
  test_mark();
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x03660001u + 0x9e3779b9u * (it + 1);
    test_release();
    uint16_t me = rn(6) == 0 ? 0xffff : (uint16_t)rn(4);
    DS_W(0x014c) = me;
    if (me != 0xffff) fill_random(LINN((uint16_t)(0x5a64 + 0xc0 * me)), 0xc0);
    unsigned top = rn(4) == 0 ? 3 : 8;
    for (unsigned k = 0; k < 16; k++) DS_B((uint16_t)(0x160c + k)) = (uint8_t)(rn(5) == 0 ? 0 : rn(top) + (rn(8) == 0 ? rn(20) : 0));
    int16_t slot = (int16_t)(rn(8) == 0 ? -1 - rn(2) : rn(10));
    fill_random(LINN(OUT_AT), 8);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(18, 0x0366, FAR_CDECL, (uint16_t)slot, OUT_AT);
  }
}

/* ---- 18:0x041e name_new_design ----
 * 8:0x8730 (the random generator), 8:0x8dc0 and 8:0x8df4 (the packed string table) and _wsprintf run for real in both versions. The name
 * ids and ranges are the ones 18:0x0000 uses, so the generated names are short. Other designs get names made with 8:0x8dc0 from the
 * same ids, so that the new name collides (and, with the whole range taken, all 20 tries fail). */
static void design_name_for(uint16_t id, uint8_t *dst) {
  (void)rt_call_orig(8, 0x8dc0, FAR_CDECL, 2, id, 0x3b80);
  memcpy(dst, LINN(0x3b80), 32);
  dst[31] = 0;
}
static void t_041e(void) {
  enum { DESIGN_AT = 0x3a00, DSZ = 0x8d };
  static const uint16_t bases[] = {0x3cd, 0x3c3, 0x3dd, 0x3f9, 0x3e9, 0x401, 0x3f1, 0x409, 0x411};
  static const uint16_t ranges[] = {0x10, 10, 12, 8};
  uint32_t sb = gblock(10 * DSZ + 8);
  test_mark();
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x041e0001u + 0x9e3779b9u * (it + 1);
    test_release();
    seed_generator();
    uint16_t me = (uint16_t)rn(4);
    DS_W(0x014c) = me;
    uint32_t sbp = sb;
    memcpy(LINN((uint16_t)(0x010c + 4 * me)), &sbp, 4);
    uint16_t base = bases[rn(sizeof bases / sizeof bases[0])], range = ranges[rn(sizeof ranges / sizeof ranges[0])];
    uint16_t start = (uint16_t)rn(5) == 0 ? (uint16_t)rnd() : (uint16_t)rn(40);
    uint8_t *mine = LINN(DESIGN_AT);
    fill_random(mine, DSZ);
    bool starbase = rn(2) == 0;
    mine[0x7c] = (uint8_t)((rnd() & ~0x7cu) | (starbase ? 0x40 + 4 * rn(0x10) : 4 * rn(0x10)));
    uint16_t hull = (uint16_t)rn(3);
    memcpy(mine, &hull, 2);
    unsigned n = starbase ? 10 : 16;
    unsigned fill = rn(5) == 0 ? n : rn(n + 1);
    uint8_t *tables[2] = {LINN(0x417a), LIN(sb)};
    uint8_t *tab = tables[starbase ? 1 : 0];
    uint8_t *other_tab = tables[starbase ? 0 : 1];
    fill_random(tab, n * DSZ);
    fill_random(other_tab, (starbase ? 16 : 10) * DSZ);
    for (unsigned k = 0; k < n; k++) {
      uint8_t *e = tab + k * DSZ;
      uint16_t h = (uint16_t)(rn(3) == 0 ? hull + 1 : hull);
      memcpy(e, &h, 2);
      e[0x7c] = (uint8_t)(rn(4) == 0 ? e[0x7c] | 2 : e[0x7c] & ~2u);
      uint16_t idx = (uint16_t)(start + rn(4));
      bool counts = (e[0x7c] & 2) == 0 && h == hull;
      if (!counts && rn(2)) idx = (uint16_t)rnd();
      memcpy(e + 0x32, &idx, 2);
      if (k < fill) design_name_for((uint16_t)(base + (rn(6) == 0 ? rn(range) : k % range)), e + 8);
      else { e[8 + rn(8)] = 0; }
    }
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(18, 0x041e, FAR_CDECL, DESIGN_AT, base, range, start);
  }
}

/* ---- 18:0x0630 commit_design_to_slot ----
 * 7:0x2dbe (recompute_design_stats, decompiled in segment 7 and diffed in test_objects.c) and 9:0x57f6 (not decompiled) are test doubles
 * (rule j2): the first stays a double here because the scenario does not build the tables it reads, so an adapter makes rt_call_far run the stub
 * (as double_21_1e2a in tests/scenarios/ai/test_ai_kinds_2_3_7.c). Blind spot: what they compute; the call, its arguments, the 0x8d bytes of the copy and
 * the order against the writes are checked. */
STUB_ADAPTER(double_7_2dbe, 7, 0x2dbe, 2, DT_ARG16(ss, sp, 4), DT_ARG16(ss, sp, 6))
static void design_stubs_install(void) {
  static const DtEntry e = {7, 0x2dbe, "double_7_2dbe", FAR_CDECL, double_7_2dbe, 1};
  if (g_stub_on[S_7_2DBE]) return;
  stubs_install(S_7_2DBE, S_NSTUB);
  difftest_register(&e);
}
static void t_0630(void) {
  enum { SRC_AT = 0x3a00, DSZ = 0x8d };
  uint32_t ships = gblock(16 * DSZ + 8), bases = gblock(10 * DSZ + 8);
  test_mark();
  design_stubs_install();
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x06300001u + 0x9e3779b9u * (it + 1);
    test_release();
    stubs_clear_all();
    uint16_t me = (uint16_t)rn(4);
    DS_W(0x014c) = me;
    fill_random(LINN((uint16_t)(0x5a64 + 0xc0 * me)), 0xc0);
    memcpy(LINN((uint16_t)(0x00be + 4 * me)), &ships, 4);
    memcpy(LINN((uint16_t)(0x010c + 4 * me)), &bases, 4);
    fill_random(LIN(ships), 16 * DSZ);
    fill_random(LIN(bases), 10 * DSZ);
    fill_random(LINN(SRC_AT), DSZ);
    DS_W(0x0082) = (uint16_t)rnd();
    int16_t slot = (int16_t)(rn(3) == 0 ? 16 + rn(10) : rn(16));
    uint8_t *old = slot < 16 ? (uint8_t *)LIN(ships) + (unsigned)slot * DSZ : (uint8_t *)LIN(bases) + (unsigned)(slot - 16) * DSZ;
    unsigned how = rn(4);
    old[0x7c] = (uint8_t)(how == 0 ? old[0x7c] | 2 : how == 1 ? old[0x7c] & ~2u : old[0x7c]);
    DS_B(SRC_AT + 0x7c) = (uint8_t)(rn(2) ? DS_B(SRC_AT + 0x7c) | 2 : DS_B(SRC_AT + 0x7c) & ~2u);
    if (rn(8) == 0) DS_B(0x5a64 + 0xc0 * me + 5) = (uint8_t)(rn(2) ? 0xff : 0x0f); /* the top nibble of the starbase design word, at its limits */
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(18, 0x0630, FAR_CDECL, SRC_AT, (uint16_t)slot);
  }
}

/* ---- 18:0x59ba plan_planet_production ---- */

/* Rule j2 justification: 26:0x0100, 26:0x0810, 18:0x573e, 18:0x58b0 and 18:0x5584 are decompiled (segment 26 and segment 18, diffed in
 * test_production_dialog.c and above), but here they stay test doubles: this scenario scripts their answers to reach every branch of the planner,
 * and the planner under test is checked for the call (arguments, order, DGROUP at call time), not for what the callees compute. The C
 * version reaches them through rt_call_far, which would run the C functions, so an adapter makes rt_call_far run the stubbed code
 * (as double_21_1e2a in tests/scenarios/ai/test_ai_kinds_2_3_7.c). */
STUB_ADAPTER(double_26_0100, 26, 0x0100, 1, DT_ARG16(ss, sp, 4))
STUB_ADAPTER(double_26_0810, 26, 0x0810, 1, DT_ARG16(ss, sp, 4))
STUB_ADAPTER(double_18_573e, 18, 0x573e, 4, DT_ARG16(ss, sp, 4), DT_ARG16(ss, sp, 6), DT_ARG16(ss, sp, 8), DT_ARG16(ss, sp, 10))
STUB_ADAPTER(double_18_58b0, 18, 0x58b0, 4, DT_ARG16(ss, sp, 4), DT_ARG16(ss, sp, 6), DT_ARG16(ss, sp, 8), DT_ARG16(ss, sp, 10))
STUB_ADAPTER(double_18_5584, 18, 0x5584, 4, DT_ARG16(ss, sp, 4), DT_ARG16(ss, sp, 6), DT_ARG16(ss, sp, 8), DT_ARG16(ss, sp, 10))

static void planner_stubs_install(void) {
  static const DtEntry adapters[] = {
      {26, 0x0100, "double_26_0100", FAR_CDECL, double_26_0100, 1}, {26, 0x0810, "double_26_0810", FAR_CDECL, double_26_0810, 1},
      {18, 0x573e, "double_18_573e", FAR_CDECL, double_18_573e, 1}, {18, 0x58b0, "double_18_58b0", FAR_CDECL, double_18_58b0, 1},
      {18, 0x5584, "double_18_5584", FAR_CDECL, double_18_5584, 1},
  };
  stubs_install(S_BASE_COUNT, S_PLANNER_END);
  for (unsigned i = 0; i < sizeof adapters / sizeof adapters[0]; i++) difftest_register(&adapters[i]);
}

static void t_59ba(void) {
  enum { MAXP = 6, MAXI = 48, AVAIL_AT = 0x3a00, SPENT_AT = 0x3a20 };
  static const uint8_t kinds[] = {0x00, 0x00, 0x80, 0x80, 0xa0, 0xa0, 0x20, 0x40, 0x60, 0xc0, 0xe0};
  uint32_t planets = gblock(MAXP * 0x38 + 8), list = gblock((MAXP + 2) * 4 + 8), info = gblock(MAXI * 16 + 16);
  test_mark();
  planner_stubs_install();
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x59ba0001u + 0x9e3779b9u * (it + 1);
    test_release();
    stubs_clear_all();
    uint16_t me = (uint16_t)rn(4);
    DS_W(0x014c) = me;
    uint8_t *row = LINN((uint16_t)(0x5a64 + 0xc0 * me));
    fill_random(row, 0xc0);
    row[7] = (uint8_t)((row[7] & 0x1f) | kinds[rn(sizeof kinds)]);
    DS_W(0x1600) = LO(info);
    DS_W(0x1602) = HI(info);
    uint8_t *ib = LIN(info);
    for (unsigned k = 0; k < MAXI * 16 + 8; k++) ib[k] = (uint8_t)(rn(2) ? 0 : rnd());
    unsigned np = rn(8) == 0 ? 0 : 1 + rn(MAXP);
    DS_W(0x1608) = LO(list);
    DS_W(0x160a) = HI(list);
    uint8_t *lb = LIN(list);
    memset(lb, 0, (MAXP + 2) * 4 + 8);
    for (unsigned k = 0; k < np; k++) {
      uint8_t *pl = (uint8_t *)LIN(planets) + k * 0x38;
      fill_random(pl, 0x38);
      uint16_t id = (uint16_t)rn(MAXI);
      memcpy(pl, &id, 2);
      int32_t colonists;
      switch (rn(6)) {
        case 0: colonists = (int32_t)(0x26 + rn(3)); break;
        case 1: colonists = (int32_t)(0x3b + rn(3)); break;
        case 2: colonists = -(int32_t)rn(100); break;
        default: colonists = (int32_t)rn(200); break;
      }
      memcpy(pl + 0x28, &colonists, 4);
      uint32_t ptr = planets + k * 0x38;
      memcpy(lb + 4 * k, &ptr, 4);
    }
    /* A null pointer inside the list ends the walk; the count may reach beyond the planets or be 0 or negative. */
    unsigned count = np;
    switch (rn(6)) {
      case 0: count = np + 1 + rn(2); break;
      case 1: count = 0; break;
      case 2: count = 0x8000u + rn(3); break;
      case 3: if (np > 1) memset(lb + 4 * rn(np), 0, 4); break;
      default: break;
    }
    DS_W(0x4b62) = (uint16_t)count;
    DS_B(0x0080) = (uint8_t)(rn(3) == 0 ? rnd() | 8 : rnd() & ~8u);
    uint16_t size_index = (uint16_t)rn(6);
    DS_W(0x0074) = size_index;
    uint16_t limit = (uint16_t)((size_index + 2) * 10);
    DS_W(0x0082) = (uint16_t)(rn(3) == 0 ? limit : rn(3) == 0 ? limit - 1 : rn(3) == 0 ? limit + 1 : rnd());
    for (unsigned k = 0; k < MAXP; k++) {
      int32_t avail[4], spent[4];
      for (unsigned a = 0; a < 4; a++) {
        avail[a] = (int32_t)(rnd() >> 1);
        if (rn(8) == 0) avail[a] = (int32_t)rnd();
        switch (rn(5)) {
          case 0: spent[a] = avail[a]; break;
          case 1: spent[a] = (int32_t)((uint32_t)avail[a] + 1u); break;
          case 2: spent[a] = (int32_t)((uint32_t)avail[a] - 1u); break;
          case 3: spent[a] = (int32_t)rnd(); break;
          default: spent[a] = (int32_t)((uint32_t)avail[a] - rn(100)); break;
        }
      }
      stub_push(S_3558, (uint16_t)rnd(), 0, avail);
      stub_push(S_3600, (uint16_t)rnd(), 0, spent);
      stub_push(S_52B6, (uint16_t)(rn(4) == 0), 0, NULL);
      stub_push(S_4CF4, (uint16_t)(rn(4) == 0 ? rnd() | 1 : 0), 0, NULL);
      stub_push(S_573E, (uint16_t)(rn(4) == 0), 0, NULL);
      stub_push(S_58B0, (uint16_t)(rn(4) == 0), 0, NULL);
      stub_push(S_5584, (uint16_t)(rn(3) == 0), 0, NULL);
    }
    stub_def(S_2AA4, (uint16_t)rnd(), (uint16_t)rnd());
    stub_def(S_50EE, (uint16_t)rnd(), (uint16_t)rnd());
    stub_def(S_2A74, (uint16_t)rnd(), 0);
    stub_def(S_26_0100, (uint16_t)rnd(), 0);
    stub_def(S_26_0810, (uint16_t)rnd(), 0);
    stub_def(S_419A, (uint16_t)rnd(), 0);
    stub_def(S_0F1A, (uint16_t)rnd(), 0);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(18, 0x59ba, FAR_CDECL, (uint16_t)rnd(), (uint16_t)rnd(), (uint16_t)rnd(), AVAIL_AT, SPENT_AT);
  }
}

int main(void) {
  g_only = getenv("SEG18_ONLY");
  if (harness_load(EXE) != 0) {
    fprintf(stderr, "harness_load failed\n");
    return 1;
  }
  kernel_register();
  user_register(); /* _wsprintf */
  stubs_init();
  {
    static const DtEntry e = {26, 0x21e4, "double_26_21e4", FAR_CDECL, double_26_21e4, 1};
    difftest_register(&e);
  }
  /* the own scenarios of the doubled functions run before the scenarios that switch the doubles on */
  if (want("0366")) t_0366();
  if (want("041e")) t_041e();
  if (want("0630")) t_0630();
  if (want("60b2")) t_60b2();
  if (want("5fe6")) t_5fe6();
  if (want("5e0e")) t_5e0e();
  if (want("5d3c")) t_5d3c();
  if (want("5bae")) t_5bae();
  if (want("5e82")) t_5e82();
  if (want("58b0")) t_58b0();
  if (want("573e")) t_573e();
  if (want("5584")) t_5584();

  if (want("59ba")) t_59ba(); /* last: it patches the callee code of the earlier scenarios */
  int rc = difftest_summary();
  harness_shutdown();
  return rc | TEST_DONE();
}
