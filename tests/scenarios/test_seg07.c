/* Diff tests for decompiled segment 7 (src/seg07.c). Public (docs/PLAN.md decision 8).
 *
 * Segment 7 is the game's record access layer (lookups of planets and map objects, copies between
 * the planet table and the working planet, then the player, fleet and text helpers):
 *   7:0x0000  read the selected planet into a buffer when a planet is selected
 *   7:0x0092  copy a planet record into a buffer, keeping the buffer's own production queue block
 *   7:0x01a0  find a map object by its id word
 *   7:0x01e4  find a planet record of the planet table by its id
 *   7:0x0358  read a planet from, or write one back to, the planet table
 *   7:0x0526  the damage points of one design slot of a fleet
 *   7:0x0598  read a map object into a buffer, or write one back (twin of 7:0x0358)
 *   7:0x063e  select what is at a place of the map (a fleet, a planet, a packet)
 *   7:0x079e  rate a ship design from its components
 *   7:0x09ae  store that rating in every used ship design of every player
 *   7:0x0a0e  the shield points of a ship design
 *   7:0x0af8  the mass driver type fitted to the starbase of a planet
 *   7:0x0b84  the text for a player name ("the Name have") in the buffer DS:0x5866
 *   7:0x0d6a  sums of the electrical parts of a fleet and the fleets chained with it (x87)
 *   7:0x13f4, 7:0x1438  the comparators of two fleets / a position and a fleet by position
 *   7:0x147a  read the selected fleet into a buffer
 *   7:0x14a8  find a fleet record by its id
 *   7:0x153e  read a fleet from, or write one back to, the fleet table
 *   7:0x168e  copy a fleet record into a buffer keeping the buffer's waypoint list block
 *   7:0x1796  planet / fleet / map object record I/O by kind
 *   7:0x11d0  chain the fleets at the same position into rings
 *   7:0x17d2  the n-th fleet or packet at the position being gone to
 *   7:0x1902, 7:0x1a70, 7:0x1c00, 7:0x1cce  the texts of a map object, a fleet, a design and a table string
 *   7:0x1bca  the picture code of a fleet
 *   7:0x1d36  the index of a fleet pointer in the fleet table
 *   7:0x1d70  delete a fleet from the fleet table and free it
 *   7:0x1f2e, 7:0x213c, 7:0x250a  create a fleet, duplicate a fleet record, split a fleet into single ships
 *   7:0x2230  merge the fleets of a list into one fleet
 *   7:0x0262  the decay factors of the ships of one design slot of a fleet (x87, pow)
 * Part 2 (7:0x25ce to 7:0x4eca):
 *   7:0x28ea  the distance of two positions (x87, sqrt)   7:0x27e4  the main design slot of a fleet
 *   7:0x3b60  four cost words of a design               7:0x3ec2  a character code mapped to a number
 *   7:0x2ffe  a count as mantissa and exponent          7:0x3726  a weighted total over the ship slots of a fleet
 *   7:0x4d22  may a player use a design                 7:0x4dcc  find the equal design of a player
 *   7:0x4eca  the position marker (four or three PatBlt bars)
 *   7:0x3b9e  the display name of a design (numbered when the player has several of that name)
 *   7:0x3cd4  the random star field painted into a rectangle (GDI)
 *   7:0x3ef4  the registration key check (keys built with the original code)
 *   7:0x411a  does a fleet have ships of a hull class      7:0x4c90  the mass of the ships and cargo of a fleet
 * Every scenario builds its state by writing DGROUP and a few far blocks directly (the production
 * queues with the ORIGINAL 12:0x0568); DIFF then snapshots it and compares the original with the C
 * version (return value, all memory outside the callee's own frame, the ordered API call log, which
 * here holds the test doubles' calls).
 *
 * Test doubles (docs/CONVENTIONS.md rule j2) are logged thunks installed over the first 5 bytes of
 * the callee in the code segment image, so the same bytes serve the ORIGINAL run and the C version's
 * CALL_ORIG; the functions under test are never doubled. Each call is an entry of the API log (the
 * argument words as pushed), and at every call the double stores a hash of the planet table and of
 * the buffer DS:0x4c08 in the stub block, so a call made before or after a write it should follow
 * (or precede) shows as a difference. The doubles: 9:0x5db4, 32:0x5308 and 31:0x61b0 (the planet
 * edit notifications of 7:0x0358) and 9:0x6078 (the same for 7:0x0598); 10:0x26b2, 9:0x2ed8, 11:0x62f2 and 11:0x506c (7:0x063e; 7:0x294e
 * runs for real there since it is decompiled); 30:0x216e (7:0x079e).
 * 2:0x50f8 (is an item usable), 28:0x21ee, 28:0x2230 and 27:0x4af6 run for real (see test_seg02.c). Blind spot: only the call and the state at call time are checked,
 * not what the callees do. */
#include <stdbool.h>
#include <time.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "harness/difftest.h"
#include "harness/gdi_thunks.h"
#include "harness/kernel_thunks.h"
#include "harness/user_thunks.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/user.h"
#include "src/stars.h"
#include "test.h"

#define EXE "original/stars26i.exe"
#define SEL12 MEM_SEL_SEG(12)
#define SEL11 MEM_SEL_SEG(11)
#define SEL7 MEM_SEL_SEG(7)
#define SEL8 MEM_SEL_SEG(8)
#define DS_W(off) (*(uint16_t *)LINN(off))
#define DS_B(off) (*(uint8_t *)LINN(off))
#define LO(p) ((uint16_t)(p))
#define HI(p) ((uint16_t)((p) >> 16))

static uint16_t g_dc; /* a screen DC */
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

/* A zeroed, locked global block; returns its far pointer (offset 0). The handles are remembered so that
 * a test can give back what one iteration allocated (test_mark / test_release): the arena is finite and
 * the heavy tests build a new world per iteration. test_release also empties the game's heaps (12:0x01fc). */
enum { MAX_HANDLES = 8192 };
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
  for (uint16_t heap = 0; heap < 12; heap++) harness_call(MEM_SEL_SEG(12), 0x01fc, HCONV_CDECL, &heap, 1, NULL);
  harness_log_clear(); /* the API calls the setup made: DIFF copies the scenario's log at every run, so it must not grow */
}
static void fill_random(void *p, size_t n) {
  uint8_t *b = p;
  for (size_t i = 0; i < n; i++) b[i] = (uint8_t)rnd();
}

/* ---- the test doubles ---- */

#define STUB_BLKSZ 0x4000
#define STUB_LOG0 0x100
#define STUB_RET 0x10 /* (ax, dx) of id: 4 bytes each */
static uint32_t g_stub_blk;
enum { S_5DB4 = 1, S_5308, S_61B0, S_6078, S_26B2, S_2ED8, S_62F2, S_506C, S_216E, S_59D2, S_4EAA, S_796C, S_1E5E, S_6A68, S_5768, S_6C1C, S_5798, S_1586, S_4D56, S_4DE8, S_474C, S_48CC, S_41D4, S_NSTUB };
#define STUB_POKE 0x200 /* 16 bytes of id: written to the near buffer an argument names */
static const int8_t g_poke_arg[S_NSTUB] = {[S_1586] = 1}; /* 1 + the argument word index of that pointer, 0 = none */
static const uint8_t g_poke_len[S_NSTUB] = {[S_1586] = 8};
static uint32_t g_watch_table; /* far pointer to the planet table block whose bytes the doubles hash */
static uint32_t g_watch_len;
static uint32_t g_watch_obj; /* far pointer to the map object block the doubles hash */
static uint32_t g_watch_obj_len;
static uint32_t g_watch_fleet; /* far pointer to the fleet block the doubles hash */
static uint32_t g_watch_fleet_len;

static uint32_t fnv(uint32_t h, const uint8_t *p, size_t n) {
  for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}
static void stub_handler(HCall *c) {
  uint8_t *blk = LIN(g_stub_blk);
  c->ret = (uint32_t)blk[STUB_RET + 4 * c->ordinal] | ((uint32_t)blk[STUB_RET + 1 + 4 * c->ordinal] << 8) |
           ((uint32_t)blk[STUB_RET + 2 + 4 * c->ordinal] << 16) | ((uint32_t)blk[STUB_RET + 3 + 4 * c->ordinal] << 24);
  if (g_poke_arg[c->ordinal]) {
    uint16_t p = hcall_word(c, (unsigned)g_poke_arg[c->ordinal] - 1u);
    if (p != 0) memcpy(LIN(MK_FP(c->regs->ss, p)), blk + STUB_POKE + 16 * c->ordinal, g_poke_len[c->ordinal]);
  }
  uint32_t h = 2166136261u;
  if (g_watch_table) h = fnv(h, LIN(g_watch_table), g_watch_len);
  if (g_watch_obj) h = fnv(h, LIN(g_watch_obj), g_watch_obj_len);
  if (g_watch_fleet) h = fnv(h, LIN(g_watch_fleet), g_watch_fleet_len);
  h = fnv(h, LINN(0x4b8c), 0x7c);
  h = fnv(h, LINN(0x4c08), 0x38);
  h = fnv(h, LINN(0x3000), 0x38);
  uint16_t at;
  memcpy(&at, blk, 2);
  if (at + 4 > STUB_BLKSZ) at = STUB_LOG0;
  memcpy(blk + at, &h, 4);
  at = (uint16_t)(at + 4);
  memcpy(blk, &at, 2);
}
static void stub_ret(unsigned id, uint16_t ax, uint16_t dx) {
  uint8_t *blk = LIN(g_stub_blk);
  memcpy(blk + STUB_RET + 4 * id, &ax, 2);
  memcpy(blk + STUB_RET + 4 * id + 2, &dx, 2);
}
static void stub_poke(unsigned id, const uint8_t *data16) { memcpy((uint8_t *)LIN(g_stub_blk) + STUB_POKE + 16 * id, data16, 16); }
static void stub_install(uint16_t seg, uint16_t off, unsigned id, unsigned nargs) {
  char name[32];
  snprintf(name, sizeof name, "STUB_%u_%04x", seg, off);
  uint32_t th = harness_add_import("STUBS", (uint16_t)id, name, HK_VARARGS, (uint16_t)(2 * nargs), HR_RET32, stub_handler);
  CHECK(th != 0);
  uint8_t c[5] = {0xEA, (uint8_t)th, (uint8_t)(th >> 8), (uint8_t)(th >> 16), (uint8_t)(th >> 24)};
  memcpy(LIN(MK_FP(SEG_SEL(seg), off)), c, sizeof c);
}

/* ---- the state the scenarios build ---- */

/* Runs original code of segment 12 (setup, not under test): a typed array of 4-byte entries. */
static uint32_t o_typed(uint16_t capacity) {
  uint16_t w[] = {4, capacity, 0};
  return harness_call(SEL12, 0x0568, HCONV_CDECL, w, 3, NULL);
}
/* A production queue block with room for `capacity` entries, `count` of them filled. */
static uint32_t mkqueue(uint8_t capacity, uint8_t count) {
  uint32_t q = o_typed(capacity);
  CHECK(q != 0);
  uint8_t *p = LIN(q);
  p[3] = count;
  fill_random(p + 4, (size_t)4 * capacity);
  return q;
}

/* The planet table with `loaded` records out of `in_game` planets; the record k has the id
 * ids[k] (strictly ascending when loaded < in_game). */
static uint32_t g_tab;
static void planets(uint16_t in_game, uint16_t loaded, const int16_t *ids) {
  g_tab = gblock((uint32_t)loaded * 0x38 + 8);
  for (uint16_t k = 0; k < loaded; k++) {
    uint8_t *rec = (uint8_t *)LIN(g_tab) + k * 0x38;
    fill_random(rec, 0x38);
    memcpy(rec, &ids[k], 2);
    memset(rec + 0x34, 0, 4); /* no production queue; a scenario adds one */
  }
  DS_W(0x00b6) = LO(g_tab);
  DS_W(0x00b8) = HI(g_tab);
  DS_W(0x007a) = in_game;
  DS_W(0x4d96) = loaded;
  g_watch_table = g_tab;
  g_watch_len = (uint32_t)loaded * 0x38;
}
static uint8_t *rec_at(uint16_t k) { return (uint8_t *)LIN(g_tab) + k * 0x38; }
static void set_queue(uint8_t *rec, uint32_t q) { memcpy(rec + 0x34, &q, 4); }

/* ---- 7:0x01e4 planet_by_id ---- */

static void t_01e4(void) {
  static const int16_t full[6] = {0, 1, 2, 3, 4, 5};
  static const uint16_t probes[] = {0, 1, 2, 5, 6, 7, 0x7fff, 0x8000, 0xffff, 0xfffe, 0x0100};
  planets(6, 6, full); /* every planet in the table: indexed directly */
  for (unsigned i = 0; i < sizeof probes / 2; i++) DIFF(7, 0x01e4, FAR_CDECL, probes[i]);
  /* a partial table: records for the ids 1, 4, 5, 9, 12, 20, 21 of 30 planets */
  static const int16_t part[7] = {1, 4, 5, 9, 12, 20, 21};
  planets(30, 7, part);
  for (uint16_t id = 0; id <= 31; id++) DIFF(7, 0x01e4, FAR_CDECL, id);
  DIFF(7, 0x01e4, FAR_CDECL, 0xffff);
  DIFF(7, 0x01e4, FAR_CDECL, 0x8000);
  DIFF(7, 0x01e4, FAR_CDECL, 0x7fff);
  /* a single loaded record, two, and an empty table */
  static const int16_t one[1] = {3};
  planets(8, 1, one);
  for (uint16_t id = 0; id <= 9; id++) DIFF(7, 0x01e4, FAR_CDECL, id);
  static const int16_t two[2] = {0, 7};
  planets(8, 2, two);
  for (uint16_t id = 0; id <= 9; id++) DIFF(7, 0x01e4, FAR_CDECL, id);
  planets(8, 0, NULL);
  for (uint16_t id = 0; id <= 9; id++) DIFF(7, 0x01e4, FAR_CDECL, id);
  /* the count in the game is 0, and a table larger than the count in the game */
  planets(0, 6, full);
  DIFF(7, 0x01e4, FAR_CDECL, 0);
  DIFF(7, 0x01e4, FAR_CDECL, 3);
  planets(3, 6, full);
  for (uint16_t id = 0; id <= 7; id++) DIFF(7, 0x01e4, FAR_CDECL, id);
  /* random sorted partial tables */
  for (unsigned it = 0; it < 60; it++) {
    g_rng = 0x01e40001u + 0x9e3779b9u * (it + 1);
    uint16_t in_game = (uint16_t)(2 + rn(40)), loaded = (uint16_t)(1 + rn(in_game));
    int16_t ids[64];
    uint16_t id = (uint16_t)rn(3);
    for (uint16_t k = 0; k < loaded; k++) {
      ids[k] = (int16_t)id;
      id = (uint16_t)(id + 1 + rn(3));
    }
    planets(in_game, loaded, ids);
    for (unsigned j = 0; j < 12; j++) DIFF(7, 0x01e4, FAR_CDECL, (uint16_t)rn((uint32_t)in_game + 3));
  }
}

/* ---- 7:0x01a0 map_object_by_id ---- */

static void map_objects(uint16_t count, const uint16_t *ids) {
  uint32_t blk = gblock((uint32_t)count * 0x12 + 8);
  for (uint16_t k = 0; k < count; k++) {
    uint8_t *rec = (uint8_t *)LIN(blk) + k * 0x12;
    fill_random(rec, 0x12);
    memcpy(rec, &ids[k], 2);
  }
  DS_W(0x188e) = LO(blk);
  DS_W(0x1890) = HI(blk);
  DS_W(0x1892) = count;
  g_watch_obj = blk;
  g_watch_obj_len = (uint32_t)count * 0x12;
}
static void t_01a0(void) {
  static const uint16_t ids[6] = {0x0100, 0x0200, 0x0123, 0x0200, 0xffff, 0x0000};
  map_objects(6, ids);
  static const uint16_t probes[] = {0x0100, 0x0200, 0x0123, 0xffff, 0x0000, 0x0001, 0x0300, 0x8000};
  for (unsigned i = 0; i < sizeof probes / 2; i++) DIFF(7, 0x01a0, FAR_CDECL, probes[i]);
  map_objects(1, ids);
  DIFF(7, 0x01a0, FAR_CDECL, 0x0100);
  DIFF(7, 0x01a0, FAR_CDECL, 0x0200);
  DS_W(0x1892) = 0; /* no objects */
  DIFF(7, 0x01a0, FAR_CDECL, 0x0100);
  /* the end offset wraps past 0xffff: the walk does not start */
  DS_W(0x188e) = 0xff00;
  DS_W(0x1892) = 0x20;
  DIFF(7, 0x01a0, FAR_CDECL, 0x0100);
  DS_W(0x188e) = 0xfff0;
  DS_W(0x1892) = 1; /* 0xfff0 + 0x12 wraps to 0x0002: below the base */
  DIFF(7, 0x01a0, FAR_CDECL, 0x0100);
  DIFF_FUZZ(7, 0x01a0, FAR_CDECL, 1, 300, 0x5EED01A0u);
}

/* ---- 7:0x0092, 7:0x0358, 7:0x0000: planet records and their production queues ---- */

#define BUF 0x3000 /* a planet buffer in DGROUP other than the working planet */
#define WORK 0x4c08
static void ds_planet(uint16_t off, uint32_t queue) {
  fill_random(LINN(off), 0x38);
  memcpy((uint8_t *)LINN(off) + 0x34, &queue, 4);
}

/* queue shapes: -1 none, otherwise {capacity, count} */
typedef struct QShape { int8_t cap, cnt; } QShape;
static uint32_t shape_queue(QShape s) { return s.cap < 0 ? 0 : mkqueue((uint8_t)s.cap, (uint8_t)s.cnt); }
static const QShape shapes[] = {{-1, 0}, {0, 0}, {1, 0}, {1, 1}, {3, 2}, {3, 3}, {4, 1}, {6, 5}, {8, 8}, {20, 7}};
#define NSHAPES (sizeof shapes / sizeof shapes[0])

static void t_0092(void) {
  test_mark();
  static const int16_t ids[3] = {0, 1, 2};
  for (unsigned s = 0; s < NSHAPES; s++) {
    for (unsigned d = 0; d < NSHAPES; d++) {
      g_rng = 0x00920001u + 0x9e3779b9u * (s * 16 + d + 1);
      test_release();
      planets(3, 3, ids);
      uint8_t *src = rec_at(1);
      set_queue(src, shape_queue(shapes[s]));
      ds_planet(WORK, shape_queue(shapes[d]));
      uint32_t sfp = MK_FP(HI(g_tab), (uint16_t)(LO(g_tab) + 0x38));
      DIFF(7, 0x0092, FAR_CDECL, LO(sfp), HI(sfp), WORK);
      ds_planet(BUF, shape_queue(shapes[d]));
      DIFF(7, 0x0092, FAR_CDECL, LO(sfp), HI(sfp), BUF);
    }
  }
  /* the source in DGROUP, the destination elsewhere in DGROUP */
  ds_planet(BUF, mkqueue(5, 4));
  ds_planet(WORK, mkqueue(2, 1));
  DIFF(7, 0x0092, FAR_CDECL, BUF, MEM_SEL_DGROUP, WORK);
}

static void t_0358(void) {
  test_mark();
  static const int16_t ids[4] = {0, 1, 2, 3};
  static const int16_t sparse[4] = {2, 5, 6, 9};
  for (unsigned s = 0; s < NSHAPES; s++) {
    for (unsigned d = 0; d < NSHAPES; d++) {
      g_rng = 0x03580001u + 0x9e3779b9u * (s * 16 + d + 1);
      test_release();
      planets(4, 4, ids);
      set_queue(rec_at(2), shape_queue(shapes[s])); /* the table's planet 2 */
      /* read planet 2 into the working planet and into another buffer */
      ds_planet(WORK, shape_queue(shapes[d]));
      DIFF(7, 0x0358, FAR_CDECL, 2, WORK);
      ds_planet(BUF, shape_queue(shapes[d]));
      DIFF(7, 0x0358, FAR_CDECL, 2, BUF);
      /* write the buffer back as planet 2 (the id is the first word of the buffer, id argument -1) */
      ds_planet(BUF, shape_queue(shapes[d]));
      DS_W(BUF) = 2;
      DIFF(7, 0x0358, FAR_CDECL, 0xffff, BUF);
      ds_planet(WORK, shape_queue(shapes[d]));
      DS_W(WORK) = 2;
      DIFF(7, 0x0358, FAR_CDECL, 0xffff, WORK);
      /* and the same through a partial table */
      planets(12, 4, sparse);
      set_queue(rec_at(1), shape_queue(shapes[s]));
      ds_planet(BUF, shape_queue(shapes[d]));
      DS_W(BUF) = 5;
      DIFF(7, 0x0358, FAR_CDECL, 0xffff, BUF);
      DIFF(7, 0x0358, FAR_CDECL, 5, BUF);
    }
  }
  planets(4, 4, ids);
  ds_planet(BUF, 0);
  /* a planet that is not in the table, a null buffer, id -1 in the buffer, an empty table */
  DS_W(BUF) = 9;
  DIFF(7, 0x0358, FAR_CDECL, 9, BUF);
  DIFF(7, 0x0358, FAR_CDECL, 0xffff, BUF);
  DIFF(7, 0x0358, FAR_CDECL, 1, 0);
  DIFF(7, 0x0358, FAR_CDECL, 0xffff, 0);
  DS_W(BUF) = 0xffff;
  DIFF(7, 0x0358, FAR_CDECL, 0xffff, BUF);
  DIFF(7, 0x0358, FAR_CDECL, 0x8000, BUF);
  DIFF(7, 0x0358, FAR_CDECL, 0x7fff, BUF);
  DS_W(0x4d96) = 0;
  DIFF(7, 0x0358, FAR_CDECL, 1, BUF);
  DIFF(7, 0x0358, FAR_CDECL, 0xffff, BUF);
  DS_W(0x4d96) = 0xffff; /* a negative count: nothing to do */
  DIFF(7, 0x0358, FAR_CDECL, 1, BUF);
  /* the write notifies 31:0x61b0 only with bit 3 of DS:0x791 and the current player 0 */
  planets(4, 4, ids);
  for (unsigned flags = 0; flags < 16; flags += 8) {
    for (unsigned player = 0; player < 3; player++) {
      DS_B(0x0791) = (uint8_t)(flags | (rnd() & 7));
      DS_W(0x014c) = (uint16_t)player;
      ds_planet(BUF, 0);
      DS_W(BUF) = 1;
      DIFF(7, 0x0358, FAR_CDECL, 0xffff, BUF);
      DIFF(7, 0x0358, FAR_CDECL, 1, BUF);
    }
  }
}

static void t_0000(void) {
  static const int16_t ids[4] = {0, 1, 2, 3};
  planets(4, 4, ids);
  set_queue(rec_at(3), mkqueue(3, 2));
  for (unsigned mode = 0; mode < 4; mode++) {
    for (unsigned sel = 0; sel < 6; sel++) {
      DS_W(0x4b80) = (uint16_t)mode;
      DS_W(0x4b84) = (uint16_t)(sel == 5 ? 0xffff : sel);
      ds_planet(WORK, mkqueue(4, 1));
      DIFF(7, 0x0000, FAR_CDECL, WORK);
      ds_planet(BUF, 0);
      DIFF(7, 0x0000, FAR_CDECL, BUF);
    }
  }
}

/* ---- 7:0x0598 map_object_record_io ---- */

static void ds_object(uint16_t off, uint16_t id) {
  fill_random(LINN(off), 0x12);
  memcpy(LINN(off), &id, 2);
}
static void t_0598(void) {
  static const uint16_t ids[5] = {0x0100, 0x0200, 0x0123, 0x2222, 0x0007};
  map_objects(5, ids);
  for (unsigned k = 0; k < 8; k++) {
    uint16_t id = k < 5 ? ids[k] : (uint16_t)(0x4000 + k);
    ds_object(BUF, 0x7777);
    DIFF(7, 0x0598, FAR_CDECL, id, BUF); /* read */
    ds_object(BUF, id);
    DIFF(7, 0x0598, FAR_CDECL, 0xffff, BUF); /* write: the id is the first word of the buffer */
    DIFF(7, 0x0598, FAR_CDECL, id, 0);       /* null buffer */
    DIFF(7, 0x0598, FAR_CDECL, 0xffff, 0);
  }
  /* ids that look negative as a word, and the second word of the buffer being an id */
  ds_object(BUF, 0xffff);
  DIFF(7, 0x0598, FAR_CDECL, 0xffff, BUF);
  DIFF(7, 0x0598, FAR_CDECL, 0x8000, BUF);
  DIFF(7, 0x0598, FAR_CDECL, 0x7fff, BUF);
  ds_object(BUF, 0x0200);
  DIFF(7, 0x0598, FAR_CDECL, 0x8001, BUF);
  /* the working planet area as the buffer */
  ds_object(WORK, 0x2222);
  DIFF(7, 0x0598, FAR_CDECL, 0xffff, WORK);
  DIFF(7, 0x0598, FAR_CDECL, 0x2222, WORK);
  /* the 31:0x61b0 condition: bit 3 of DS:0x791 and the current player 0 */
  for (unsigned flags = 0; flags < 16; flags += 8) {
    for (unsigned player = 0; player < 3; player++) {
      DS_B(0x0791) = (uint8_t)(flags | (rnd() & 7));
      DS_W(0x014c) = (uint16_t)player;
      ds_object(BUF, 0x0123);
      DIFF(7, 0x0598, FAR_CDECL, 0xffff, BUF);
      DIFF(7, 0x0598, FAR_CDECL, 0x0123, BUF);
    }
  }
  /* no map objects, and a negative count */
  DS_W(0x1892) = 0;
  DIFF(7, 0x0598, FAR_CDECL, 0x0100, BUF);
  DIFF(7, 0x0598, FAR_CDECL, 0xffff, BUF);
  DS_W(0x1892) = 0x8000;
  DIFF(7, 0x0598, FAR_CDECL, 0x0100, BUF);
}

/* ---- 7:0x0526 fleet_slot_damage_points_maybe ---- */

static void t_0526(void) {
  uint32_t fleet = gblock(0x7c + 8);
  uint32_t designs[4];
  for (unsigned o = 0; o < 4; o++) {
    designs[o] = gblock(16 * 0x8d + 8);
    memcpy(LINN((uint16_t)(0x00be + 4 * o)), &designs[o], 4);
  }
  static const uint16_t words[] = {0, 1, 2, 9, 10, 0x7f, 0x80, 0xff, 0x100, 0x1ff, 0x3e7f, 0x7fff, 0x8000, 0xffff, 0xfffe, 0x1388, 0x00ff};
#define NWORDS (sizeof words / sizeof words[0])
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x05260001u + 0x9e3779b9u * (it + 1);
    uint8_t *f = LIN(fleet);
    fill_random(f, 0x7c);
    uint16_t owner = (uint16_t)rn(4);
    memcpy(f + 2, &owner, 2);
    for (unsigned o = 0; o < 4; o++) fill_random(LIN(designs[o]), 16 * 0x8d);
    uint16_t slot = (uint16_t)rn(16);
    if (it % 3 == 0) {
      uint16_t d = words[rn(NWORDS)], c = words[rn(NWORDS)], st = words[rn(NWORDS)];
      memcpy(f + 0x2c + 2 * slot, &d, 2);
      memcpy(f + 0x0c + 2 * slot, &c, 2);
      memcpy((uint8_t *)LIN(designs[owner]) + slot * 0x8d + 0x38, &st, 2);
    }
    DIFF(7, 0x0526, FAR_CDECL, LO(fleet), HI(fleet), slot);
  }
  /* all 16 slots of one fleet */
  for (uint16_t slot = 0; slot < 16; slot++) DIFF(7, 0x0526, FAR_CDECL, LO(fleet), HI(fleet), slot);
}

/* ---- 7:0x063e select_at_place ---- */

#define PLACE 0x3100 /* the two-word place descriptor in DGROUP */
static void t_063e(void) {
  enum { MAXF = 6, MAXO = 6 };
  uint32_t fleets = gblock(MAXF * 0x7c + 8);
  uint32_t array = gblock((MAXF + 2) * 4 + 8);
  uint32_t objs = gblock(MAXO * 0x12 + 8);
  DS_W(0x00ba) = LO(array);
  DS_W(0x00bc) = HI(array);
  DS_W(0x1890) = HI(objs);
  DS_W(0x188e) = LO(objs);
  DS_W(0x150) = 0x1234;
  g_watch_table = 0;
  g_watch_obj = 0;
  for (unsigned it = 0; it < 6000; it++) {
    g_rng = 0x063e0001u + 0x9e3779b9u * (it + 1);
    uint16_t cur = (uint16_t)rn(3);
    DS_W(0x014c) = cur;
    unsigned nf = rn(MAXF + 1), np = rn(5);
    uint16_t counts = (uint16_t)(nf + (rn(4) == 0 ? 1 + rn(2) : 0)); /* the count may exceed the fleets: a null ends the walk */
    DS_W(0x553a) = rn(16) == 0 ? (uint16_t)(0 - rn(2)) : counts;
    DS_W(0x007a) = (uint16_t)np + (rn(8) == 0 ? (uint16_t)(0 - rn(2)) : 0);
    uint32_t pos = rnd();
    memset(LIN(array), 0, (MAXF + 2) * 4);
    for (unsigned k = 0; k < nf; k++) {
      uint8_t *f = (uint8_t *)LIN(fleets) + k * 0x7c;
      fill_random(f, 0x7c);
      uint16_t id = (uint16_t)(rn(8) == 0 ? 0xffff : rn(0x300)), owner = (uint16_t)(rn(2) ? cur : rn(3));
      memcpy(f, &id, 2);
      memcpy(f + 2, &owner, 2);
      uint32_t xy = rn(2) ? pos : rnd();
      memcpy(f + 8, &xy, 4);
      uint32_t fp = MK_FP(HI(fleets), (uint16_t)(LO(fleets) + k * 0x7c));
      if (rn(12) != 0) memcpy((uint8_t *)LIN(array) + 4 * k, &fp, 4);
    }
    for (unsigned k = 0; k < np + 2; k++) {
      uint32_t xy = rn(3) == 0 ? pos : rnd();
      memcpy(LINN((uint16_t)(0x31ba + 4 * k)), &xy, 4);
    }
    for (unsigned k = 0; k < MAXO; k++) {
      uint8_t *o = (uint8_t *)LIN(objs) + k * 0x12;
      fill_random(o, 0x12);
      static const uint8_t kinds[] = {0x20, 0x20, 0x20, 0x00, 0x40, 0x60, 0xe0};
      o[1] = (uint8_t)((o[1] & 0x1f) | kinds[rn(sizeof kinds)]);
      static const uint8_t b7s[] = {0x00, 0x00, 0x03, 0x04, 0x38, 0x3c, 0xc3, 0x40};
      o[7] = rn(2) ? b7s[rn(sizeof b7s)] : (uint8_t)rnd();
      uint32_t oxy = rn(2) ? pos : rnd(); /* at the place, or anywhere */
      memcpy(o + 2, &oxy, 4);
    }
    DS_W(0x1892) = (uint16_t)(rn(8) == 0 ? 0 : 1 + rn(MAXO)); /* the number of map objects 7:0x294e looks through */
    /* the place descriptor */
    uint16_t w0, w1;
    switch (rn(5)) {
      case 0: w0 = 0xffff; w1 = (uint16_t)(0x8000 | rn(0x300)); break;
      case 1: w0 = 0xffff; w1 = (uint16_t)rn(np + 2); break;
      case 2: w0 = LO(pos); w1 = HI(pos); break;
      case 3: w0 = (uint16_t)rnd(); w1 = (uint16_t)rnd(); break;
      default: w0 = 0xffff; w1 = (uint16_t)rn(0x2000); break; /* stays inside DGROUP */
    }
    DS_W(PLACE) = w0;
    DS_W(PLACE + 2) = w1;
    DIFF(7, 0x063e, FAR_CDECL, PLACE);
  }
  /* an index just past the objects is not used: the objects block has MAXO + 1 records of room */
}

/* ---- 7:0x079e ship_design_rating_maybe, 7:0x09ae refresh_design_ratings ---- */

#define ROW(k) ((uint16_t)(0x5a64 + 0xc0 * (k))) /* the player row of player k (0xc0 bytes) */
/* The player rows -1 .. 3 filled with random bytes and the fields 2:0x50f8 reads steered (as test_seg02.c):
 * +0x4c the race value, +0x4e the trait dword, +0x52 the mask word, +0x1a..+0x1f the six tech levels. */
static void tech_world(void) {
  static const int8_t dis[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, -1, -128, 127, 10};
  for (int k = -1; k <= 3; k++) {
    uint8_t *row = LINN(ROW(k));
    fill_random(row, 0xc0);
    row[0x4c] = (uint8_t)dis[rn(sizeof dis)];
    uint32_t t = rn(3) == 0 ? 0 : rn(3) == 0 ? 0xffffffffu : rnd();
    memcpy(row + 0x4e, &t, 4);
    uint16_t m = rn(3) == 0 ? 0 : rn(3) == 0 ? 0xffff : (uint16_t)rnd();
    memcpy(row + 0x52, &m, 2);
    for (unsigned i = 0; i < 6; i++) row[0x1a + i] = (rn(3) == 0) ? (uint8_t)rn(30) : 127;
  }
  DS_W(0x14c) = (uint16_t)rn(4) - (uint16_t)(rn(5) == 0);
}
/* A design: slot_count slots of categories 0x10, 0x20, 0x40 and 0x800 (and others) with valid item indexes. */
static void random_design(uint8_t *d, bool free_flag) {
  fill_random(d, 0x8d);
  static const struct { uint16_t cat, n; } cats[] = {{0x10, 0x18}, {0x20, 0x0c}, {0x40, 0x0f}, {0x800, 0x11}, {0x100, 0x0a}, {0x8000, 0x0f}};
  d[0x7a] = (uint8_t)(rn(8) == 0 ? rn(20) : 1 + rn(16));
  for (unsigned k = 0; k < 16; k++) {
    unsigned c = rn(6) < 4 ? rn(4) : rn(6);
    uint16_t cat = cats[c].cat;
    uint8_t item = (uint8_t)rn(cats[c].n), count = (uint8_t)(rn(6) == 0 ? 0 : rn(4) == 0 ? rn(256) : 1 + rn(8));
    if (cat == 0x800 && rn(2)) item = (uint8_t)(0x0c + rn(2));
    memcpy(d + 0x3a + 4 * k, &cat, 2);
    d[0x3a + 4 * k + 2] = item;
    d[0x3a + 4 * k + 3] = count;
  }
  d[0x7c] = free_flag ? (uint8_t)(d[0x7c] | 2) : (uint8_t)(d[0x7c] & ~2);
}
static void t_079e(void) {
  uint32_t blk = gblock(0x8d + 8);
  g_watch_table = 0;
  g_watch_obj = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x079e0001u + 0x9e3779b9u * (it + 1);
    tech_world();
    random_design(LIN(blk), false);
    stub_ret(S_216E, (uint16_t)(rn(3) == 0 ? rn(12) : rnd()), 0x2222);
    DIFF(7, 0x079e, FAR_CDECL, LO(blk), HI(blk));
  }
}

static void t_09ae(void) {
  uint32_t tab[3];
  for (unsigned k = 0; k < 3; k++) tab[k] = gblock(16 * 0x8d + 8);
  g_watch_table = 0;
  g_watch_obj = 0;
  for (unsigned it = 0; it < 150; it++) {
    g_rng = 0x09ae0001u + 0x9e3779b9u * (it + 1);
    tech_world();
    unsigned np = rn(5) == 0 ? 0 : 1 + rn(3);
    DS_W(0x0078) = it % 40 == 39 ? 0xffff : (uint16_t)np;
    for (unsigned p = 0; p < 3; p++) {
      uint32_t fp = (rn(4) == 0) ? 0 : tab[p];
      memcpy(LINN((uint16_t)(0x00be + 4 * p)), &fp, 4);
      for (unsigned d = 0; d < 16; d++) random_design((uint8_t *)LIN(tab[p]) + d * 0x8d, rn(3) == 0);
    }
    stub_ret(S_216E, (uint16_t)(rn(3) == 0 ? rn(12) : rnd()), 0x2222);
    DIFF(7, 0x09ae, FAR_CDECL);
  }
}

/* ---- 7:0x0a0e design_shield_strength_maybe ---- */

static void t_0a0e(void) {
  uint32_t blk = gblock(0x8d + 8);
  g_watch_table = 0;
  g_watch_obj = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x0a0e0001u + 0x9e3779b9u * (it + 1);
    tech_world();
    uint8_t *d = LIN(blk);
    fill_random(d, 0x8d);
    d[0x7a] = (uint8_t)(rn(8) == 0 ? rn(20) : 1 + rn(16));
    for (unsigned k = 0; k < 16; k++) {
      /* categories 4 (shields; the item indexes 0 to 9 of its table) and 8 (items 6 and 9 count extra), others */
      uint16_t cat = rn(5) == 0 ? (uint16_t)rn(0x30) : rn(2) ? 4 : 8;
      uint8_t item = cat == 4 ? (uint8_t)rn(10) : cat == 8 ? (uint8_t)(rn(3) == 0 ? rn(12) : rn(2) ? 6 : 9) : (uint8_t)rnd();
      uint8_t count = (uint8_t)(rn(6) == 0 ? 0 : rn(3) == 0 ? rn(256) : 1 + rn(10));
      memcpy(d + 0x3a + 4 * k, &cat, 2);
      d[0x3a + 4 * k + 2] = item;
      d[0x3a + 4 * k + 3] = count;
    }
    DIFF(7, 0x0a0e, FAR_CDECL, LO(blk), HI(blk), (uint16_t)rn(4));
  }
}

/* ---- 7:0x0af8 starbase_driver_item_maybe ---- */

static void t_0af8(void) {
  uint32_t tab[4], planet = gblock(0x38 + 8);
  for (unsigned o = 0; o < 4; o++) {
    tab[o] = gblock(16 * 0x8d + 8);
    memcpy(LINN((uint16_t)(0x010c + 4 * o)), &tab[o], 4);
  }
  g_watch_table = 0;
  g_watch_obj = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x0af80001u + 0x9e3779b9u * (it + 1);
    uint8_t *pl = LIN(planet);
    fill_random(pl, 0x38);
    uint16_t owner = (uint16_t)rn(4);
    memcpy(pl + 2, &owner, 2);
    pl[5] = (uint8_t)(rn(5) == 0 ? (pl[5] & ~2) : (pl[5] | 2));
    for (unsigned o = 0; o < 4; o++) {
      for (unsigned dn = 0; dn < 16; dn++) {
        uint8_t *d = (uint8_t *)LIN(tab[o]) + dn * 0x8d;
        fill_random(d, 0x8d);
        d[0x7a] = (uint8_t)(rn(8) == 0 ? rn(20) : rn(17));
        for (unsigned k = 0; k < 16; k++) {
          uint16_t cat = rn(2) ? 0x200 : (uint16_t)(rn(2) ? 0x100 : rnd());
          uint8_t item = (uint8_t)(rn(3) == 0 ? rn(256) : rn(9)), count = (uint8_t)(rn(4) == 0 ? 0 : 1 + rn(5));
          memcpy(d + 0x3a + 4 * k, &cat, 2);
          d[0x3a + 4 * k + 2] = item;
          d[0x3a + 4 * k + 3] = count;
        }
      }
    }
    uint32_t arg = rn(25) == 0 ? 0 : planet;
    DIFF(7, 0x0af8, FAR_CDECL, LO(arg), HI(arg));
  }
  DIFF(7, 0x0af8, FAR_CDECL, 0, 0);
  DIFF(7, 0x0af8, FAR_CDECL, 0, HI(planet)); /* offset 0 with a segment is not null */
}

/* ---- 7:0x0b84 format_player_name ---- */

static void set_name(uint8_t *field, const char *text) {
  memset(field, 0, 32);
  memcpy(field, text, strlen(text));
}
static void random_name(uint8_t *field) {
  static const char *fixed[] = {"", "Humanoid", "Rabbitoid ", "  ", "Cyberoids  ", "Bus", "Dose", "Rose", "e", "s", "se", "x e", "ee", " e", "Antethereal",
                                "Insectoids", "A", " ", "ss", "Cheese", "Lose  s"};
  unsigned k = rn(4);
  if (k == 0) {
    set_name(field, "");
  } else if (k < 3) {
    set_name(field, fixed[rn(sizeof fixed / sizeof fixed[0])]);
  } else {
    char t[32];
    unsigned n = 1 + rn(31);
    for (unsigned i = 0; i < n; i++) t[i] = rn(6) == 0 ? ' ' : (char)('a' + rn(26));
    t[n] = 0;
    set_name(field, t);
  }
}
static void t_0b84(void) {
  g_watch_table = 0;
  g_watch_obj = 0;
  for (unsigned it = 0; it < 6000; it++) {
    g_rng = 0x0b840001u + 0x9e3779b9u * (it + 1);
    for (int k = -1; k < 7; k++) { /* row -1 is what player -1 addresses */
      uint8_t *row = LINN((uint16_t)(0x5a64 + 0xc0 * k));
      fill_random(row, 0xc0);
      random_name(row + 0x80);
      random_name(row + 0xa0);
    }
    uint8_t *scratch = LINN(0x3200);
    fill_random(scratch, 0xc0);
    random_name(scratch + 0x80);
    random_name(scratch + 0xa0);
    fill_random(LINN(0x5866), 0x40);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x180)), 0x160); /* stale stack bytes under the frame of the call */
    uint16_t player = (uint16_t)rn(16), cap = (uint16_t)rn(3), plural = (uint16_t)rn(3), art = (uint16_t)rn(3), verb = (uint16_t)rn(4);
    uint16_t row = rn(3) == 0 ? 0x3200 : rn(2) ? 0 : (uint16_t)(0x5a64 + 0xc0 * rn(6));
    if (row == 0 && player > 6) player = (uint16_t)rn(7);
    if (it % 50 == 49) player = 0xffff; /* player -1: the row -1 and "Player 0" */
    if (it % 50 == 49) row = 0;
    DIFF(7, 0x0b84, FAR_CDECL, player, cap, plural, art, verb, row);
  }
}

/* ---- 7:0x0d6a fleet_group_combat_tally_maybe (x87) ---- */

static void t_0d6a(void) {
  enum { MAXF = 5 };
  uint32_t fleets = gblock(MAXF * 0x7c + 8);
  uint32_t tab[3];
  for (unsigned o = 0; o < 3; o++) tab[o] = gblock(16 * 0x8d + 8);
  g_watch_table = 0;
  g_watch_obj = 0;
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x0d6a0001u + 0x9e3779b9u * (it + 1);
    tech_world();
    uint16_t owner = (uint16_t)rn(3);
    for (unsigned o = 0; o < 3; o++) {
      uint32_t fp = tab[o];
      memcpy(LINN((uint16_t)(0x00be + 4 * o)), &fp, 4);
      for (unsigned d = 0; d < 16; d++) {
        uint8_t *dd = (uint8_t *)LIN(tab[o]) + d * 0x8d;
        fill_random(dd, 0x8d);
        dd[0x7a] = (uint8_t)(rn(6) == 0 ? 0 : 1 + rn(5));
        for (unsigned k = 0; k < 16; k++) {
          static const uint16_t cats[] = {0x40, 0x40, 0x40, 0x10, 0x1000, 0x20, 0x800};
          uint16_t cat = cats[rn(sizeof cats / 2)];
          uint8_t item = cat == 0x40 ? (uint8_t)(rn(3) == 0 ? 9 : rn(15)) : cat == 0x10 ? (uint8_t)(rn(2) ? 0x12 : rn(0x18)) : cat == 0x1000 ? (uint8_t)(rn(2) ? 1 : rn(4)) : (uint8_t)rn(8);
          uint8_t count = (uint8_t)(rn(5) == 0 ? 0 : 1 + rn(rn(8) == 0 ? 12 : 4));
          memcpy(dd + 0x3a + 4 * k, &cat, 2);
          dd[0x3a + 4 * k + 2] = item;
          dd[0x3a + 4 * k + 3] = count;
        }
      }
    }
    /* the fleets: a chain 0 -> 1 -> ... with random breaks; the last may point back to the first */
    unsigned nf = 1 + rn(MAXF);
    uint16_t place = (uint16_t)rnd();
    for (unsigned k = 0; k < MAXF; k++) {
      uint8_t *f = (uint8_t *)LIN(fleets) + k * 0x7c;
      fill_random(f, 0x7c);
      uint16_t fo = rn(6) == 0 ? (uint16_t)((owner + 1 + rn(2)) % 3) : owner;
      memcpy(f + 2, &fo, 2);
      f[5] = (uint8_t)((f[5] & ~4) | (rn(5) == 0 ? 4 : 0));
      uint16_t pl = rn(6) == 0 ? (uint16_t)rnd() : place;
      memcpy(f + 6, &pl, 2);
      for (unsigned d = 0; d < 16; d++) {
        int16_t ships = (int16_t)(rn(4) == 0 ? 0 : rn(10) == 0 ? (int16_t)(0 - (int)rn(4)) : (int)(1 + rn(rn(10) == 0 ? 60 : 5)));
        memcpy(f + 0x0c + 2 * d, &ships, 2);
      }
      uint32_t next = 0;
      if (k + 1 < nf) next = MK_FP(HI(fleets), (uint16_t)(LO(fleets) + (k + 1) * 0x7c));
      else if (rn(3) == 0) next = fleets; /* back to the first */
      if (rn(8) == 0 && k + 1 < nf) next = MK_FP(HI(fleets), (uint16_t)(LO(fleets) + (k + 2 < nf ? k + 2 : k + 1) * 0x7c)); /* skips one */
      memcpy(f + 0x68, &next, 4);
    }
    if (it % 25 == 0) { /* no ships at all: every sum is zero and the answer is 0 */
      for (unsigned k = 0; k < MAXF; k++) memset((uint8_t *)LIN(fleets) + k * 0x7c + 0x0c, 0, 32);
    }
    uint8_t *first = LIN(fleets);
    memcpy(first + 2, &owner, 2);
    first[5] = (uint8_t)(first[5] & ~4);
    DS_W(0x3300) = (uint16_t)rnd();
    DS_W(0x3302) = (uint16_t)rnd();
    for (uint16_t a = 0x3304; a < 0x3320; a += 2) DS_W(a) = (uint16_t)rnd();
    DIFF(7, 0x0d6a, FAR_CDECL, LO(fleets), HI(fleets), 0x3304, 0x3308, 0x330c, 0x3310, 0x3314, 0x3318);
  }
}

/* ---- the fleet table: 7:0x13f4, 0x1438, 0x14a8, 0x168e, 0x153e, 0x147a, 0x1796 ---- */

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
typedef struct LShape { int8_t cap, cnt; } LShape;
static const LShape lshapes[] = {{-1, 0}, {0, 0}, {1, 0}, {1, 1}, {3, 2}, {3, 3}, {4, 1}, {6, 5}, {8, 8}, {20, 7}};
#define NLSHAPES (sizeof lshapes / sizeof lshapes[0])
static uint32_t shape_list(LShape s) { return s.cap < 0 ? 0 : mklist((uint8_t)s.cap, (uint8_t)s.cnt); }

/* The fleet table: n fleets with the ids (owner << 9) | k, the pointer array at DS:0xba/0xbc, the count
 * at DS:0x553a, and the fleet counts of the players 0 to 3 in Player.fleet_and_sb_counts. owners[k] is the
 * owner of the fleet k (ascending). */
static uint32_t g_fleets;
static uint16_t g_nfleets;
static void fleets_world(unsigned n, const uint8_t *owners) {
  g_fleets = gblock((uint32_t)n * 0x7c + 8);
  uint32_t array = gblock((uint32_t)n * 4 + 8);
  unsigned counts[16] = {0}, local[16] = {0};
  for (unsigned k = 0; k < n; k++) {
    uint8_t *f = (uint8_t *)LIN(g_fleets) + k * 0x7c;
    fill_random(f, 0x7c);
    uint16_t id = (uint16_t)((owners[k] << 9) | local[owners[k]]++), owner = owners[k];
    memcpy(f, &id, 2);
    memcpy(f + 2, &owner, 2);
    counts[owners[k]]++;
    memset(f + 0x64, 0, 4); /* no waypoint list; a scenario adds one */
    uint32_t fp = MK_FP(HI(g_fleets), (uint16_t)(LO(g_fleets) + k * 0x7c));
    memcpy((uint8_t *)LIN(array) + 4 * k, &fp, 4);
  }
  DS_W(0x00ba) = LO(array);
  DS_W(0x00bc) = HI(array);
  DS_W(0x553a) = (uint16_t)n;
  g_nfleets = (uint16_t)n;
  for (unsigned o = 0; o < 4; o++) {
    uint16_t w = (uint16_t)((rnd() & 0xf000) | counts[o]);
    memcpy(LINN((uint16_t)(0x5a68 + 0xc0 * o)), &w, 2);
  }
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = g_fleets;
  g_watch_fleet_len = (uint32_t)n * 0x7c;
}
static uint8_t *fleet_at(unsigned k) { return (uint8_t *)LIN(g_fleets) + k * 0x7c; }
static void set_list(uint8_t *fleet, uint32_t list) { memcpy(fleet + 0x64, &list, 4); }

static void t_13f4(void) {
  /* two fleets whose position dwords are compared; the pointers sit in DGROUP cells */
  uint32_t f1 = gblock(0x7c + 8), f2 = gblock(0x7c + 8);
  static const uint32_t pos[] = {0, 1, 2, 0xffff, 0x10000, 0x10001, 0x7fffffffu, 0x80000000u, 0x80000001u, 0xffffffffu, 0xfffffffeu, 0x00ff00ffu, 0xff00ff00u};
  for (unsigned i = 0; i < sizeof pos / 4; i++) {
    for (unsigned j = 0; j < sizeof pos / 4; j++) {
      memcpy((uint8_t *)LIN(f1) + 8, &pos[i], 4);
      memcpy((uint8_t *)LIN(f2) + 8, &pos[j], 4);
      memcpy(LINN(0x3400), &f1, 4);
      memcpy(LINN(0x3404), &f2, 4);
      memcpy(LINN(0x3408), &pos[i], 4); /* the key of 7:0x1438 */
      DIFF(7, 0x13f4, FAR_CDECL, 0x3400, 0x3404);
      DIFF(7, 0x1438, FAR_CDECL, 0x3408, 0x3404);
    }
  }
  for (unsigned it = 0; it < 500; it++) {
    g_rng = 0x13f40001u + 0x9e3779b9u * (it + 1);
    uint32_t a = rnd(), b = rn(3) == 0 ? a : rn(2) ? a + rn(3) - 1 : rnd();
    memcpy((uint8_t *)LIN(f1) + 8, &a, 4);
    memcpy((uint8_t *)LIN(f2) + 8, &b, 4);
    memcpy(LINN(0x3408), &a, 4);
    DIFF(7, 0x13f4, FAR_CDECL, 0x3400, 0x3404);
    DIFF(7, 0x1438, FAR_CDECL, 0x3408, 0x3404);
  }
}

static void t_14a8(void) {
  static const uint8_t own1[] = {0, 0, 0, 1, 1, 2, 3, 3, 3, 3};
  static const uint8_t own2[] = {1, 1, 1};
  static const uint8_t own3[] = {2};
  for (unsigned w = 0; w < 3; w++) {
    g_rng = 0x14a80001u + w;
    if (w == 0) fleets_world(10, own1);
    else if (w == 1) fleets_world(3, own2);
    else fleets_world(1, own3);
    for (uint16_t owner = 0; owner < 5; owner++) {
      for (uint16_t k = 0; k < 12; k++) {
        uint16_t id = (uint16_t)((owner << 9) | k);
        DIFF(7, 0x14a8, FAR_CDECL, id);
        DIFF(7, 0x14a8, FAR_CDECL, (uint16_t)(id | 0xe000)); /* bits 13 to 15 are ignored (and cleared in the argument slot) */
        DIFF(7, 0x14a8, FAR_CDECL, (uint16_t)(id | 0x1000)); /* bit 12 is part of the player index and of the key */
      }
    }
    DIFF(7, 0x14a8, FAR_CDECL, 0xffff);
    DIFF(7, 0x14a8, FAR_CDECL, 0x1fff);
    DIFF(7, 0x14a8, FAR_CDECL, 0x0000);
    DIFF(7, 0x14a8, FAR_CDECL, 0x8000);
    DS_W(0x553a) = 0;
    DIFF(7, 0x14a8, FAR_CDECL, 0x0000);
    DS_W(0x553a) = 0xffff;
    DIFF(7, 0x14a8, FAR_CDECL, 0x0000);
  }
  /* players 8 and 9 (the player index of the id has bit 12 set): fleets with ids 0x1000 + k and 0x1200 + k */
  {
    static const uint8_t own89[] = {8, 8, 9};
    fleets_world(3, own89);
    for (unsigned o = 0; o < 10; o++) {
      uint16_t w = (uint16_t)(rnd() & 0xf000) | (o == 8 ? 2 : o == 9 ? 1 : 0);
      memcpy(LINN((uint16_t)(0x5a68 + 0xc0 * o)), &w, 2);
    }
    for (uint16_t id = 0x0ff0; id < 0x1220; id += (id < 0x1010 || id >= 0x11f0) ? 1 : 0x10) {
      DIFF(7, 0x14a8, FAR_CDECL, id);
      DIFF(7, 0x14a8, FAR_CDECL, (uint16_t)(id | 0x2000));
    }
  }
  /* the fleet counts of the players lower than the id's player move the search start */
  fleets_world(10, own1);
  for (unsigned c = 0; c < 40; c++) {
    DS_W(0x5a68) = (uint16_t)(rnd() & 0xf00f);
    DS_W(0x5a68 + 0xc0) = (uint16_t)(rnd() & 0xf00f);
    DS_W(0x5a68 + 0xc0 * 2) = (uint16_t)(rnd() & 0xf00f);
    DIFF(7, 0x14a8, FAR_CDECL, (uint16_t)(rn(4) << 9 | rn(4)));
  }
}

static void t_168e(void) {
  test_mark();
  static const uint8_t own[] = {0, 1, 1};
  for (unsigned s = 0; s < NLSHAPES; s++) {
    for (unsigned d = 0; d < NLSHAPES; d++) {
      g_rng = 0x168e0001u + 0x9e3779b9u * (s * 16 + d + 1);
      test_release();
      fleets_world(3, own);
      uint8_t *src = fleet_at(1);
      set_list(src, shape_list(lshapes[s]));
      uint32_t sfp = MK_FP(HI(g_fleets), (uint16_t)(LO(g_fleets) + 0x7c));
      fill_random(LINN(0x4b8c), 0x7c);
      uint32_t dl = shape_list(lshapes[d]);
      memcpy((uint8_t *)LINN(0x4b8c) + 0x64, &dl, 4);
      DIFF(7, 0x168e, FAR_CDECL, LO(sfp), HI(sfp), 0x4b8c);
      fill_random(LINN(0x3500), 0x7c);
      dl = shape_list(lshapes[d]);
      memcpy((uint8_t *)LINN(0x3500) + 0x64, &dl, 4);
      DIFF(7, 0x168e, FAR_CDECL, LO(sfp), HI(sfp), 0x3500);
    }
  }
}

static void t_153e(void) {
  test_mark();
  static const uint8_t own[] = {0, 1, 1, 2};
  for (unsigned s = 0; s < NLSHAPES; s++) {
    for (unsigned d = 0; d < NLSHAPES; d++) {
      g_rng = 0x153e0001u + 0x9e3779b9u * (s * 16 + d + 1);
      test_release();
      fleets_world(4, own);
      uint16_t id = (uint16_t)((1 << 9) | 1); /* the second fleet of player 1 */
      set_list(fleet_at(2), shape_list(lshapes[s]));
      /* read into the current fleet record and into another buffer */
      fill_random(LINN(0x4b8c), 0x7c);
      uint32_t dl = shape_list(lshapes[d]);
      memcpy((uint8_t *)LINN(0x4b8c) + 0x64, &dl, 4);
      DIFF(7, 0x153e, FAR_CDECL, id, 0x4b8c);
      fill_random(LINN(0x3500), 0x7c);
      memcpy((uint8_t *)LINN(0x3500) + 0x64, &dl, 4);
      DIFF(7, 0x153e, FAR_CDECL, id, 0x3500);
      /* write the buffer back: the fleet needs a list block and the buffer a list (the original assumes both) */
      if (lshapes[s].cap >= 0 && lshapes[d].cap >= 0) {
        fill_random(LINN(0x3500), 0x7c);
        memcpy(LINN(0x3500), &id, 2);
        dl = shape_list(lshapes[d]);
        memcpy((uint8_t *)LINN(0x3500) + 0x64, &dl, 4);
        uint16_t wc = (uint16_t)(rn(3) == 0 ? 0 : rn(12));
        memcpy((uint8_t *)LINN(0x3500) + 0x62, &wc, 2);
        DIFF(7, 0x153e, FAR_CDECL, 0xffff, 0x3500);
        DIFF(7, 0x153e, FAR_CDECL, id, 0x3500);
        /* the same list block on both sides: nothing to copy */
        uint32_t same;
        memcpy(&same, fleet_at(2) + 0x64, 4);
        fill_random(LINN(0x3500), 0x7c);
        memcpy(LINN(0x3500), &id, 2);
        memcpy((uint8_t *)LINN(0x3500) + 0x64, &same, 4);
        DIFF(7, 0x153e, FAR_CDECL, 0xffff, 0x3500);
      }
    }
  }
  fleets_world(4, own);
  fill_random(LINN(0x3500), 0x7c);
  uint32_t nolist = 0;
  memcpy((uint8_t *)LINN(0x3500) + 0x64, &nolist, 4);
  /* a fleet that is not there, a null buffer, no fleets, a negative count, id -1 in the buffer */
  DS_W(0x3500) = 0x1fff;
  DIFF(7, 0x153e, FAR_CDECL, 0x1fff, 0x3500);
  DIFF(7, 0x153e, FAR_CDECL, 0xffff, 0x3500);
  DIFF(7, 0x153e, FAR_CDECL, 1, 0);
  DIFF(7, 0x153e, FAR_CDECL, 0xffff, 0);
  DS_W(0x553a) = 0;
  DIFF(7, 0x153e, FAR_CDECL, 1, 0x3500);
  DS_W(0x553a) = 0xffff;
  DIFF(7, 0x153e, FAR_CDECL, 1, 0x3500);
  /* the 31:0x61b0 condition: bit 3 of DS:0x791 and the current player 0 (write of a fleet with a list) */
  for (unsigned flags = 0; flags < 16; flags += 8) {
    for (unsigned player = 0; player < 3; player++) {
      fleets_world(4, own);
      set_list(fleet_at(0), mklist(3, 1));
      DS_B(0x0791) = (uint8_t)(flags | (rnd() & 7));
      DS_W(0x014c) = (uint16_t)player;
      fill_random(LINN(0x3500), 0x7c);
      DS_W(0x3500) = 0;
      uint32_t l = mklist(2, 2);
      memcpy((uint8_t *)LINN(0x3500) + 0x64, &l, 4);
      DIFF(7, 0x153e, FAR_CDECL, 0xffff, 0x3500);
      DIFF(7, 0x153e, FAR_CDECL, 0, 0x3500);
    }
  }
}

static void t_147a(void) {
  static const uint8_t own[] = {0, 1, 1, 2};
  fleets_world(4, own);
  set_list(fleet_at(2), mklist(3, 2));
  for (unsigned mode = 0; mode < 4; mode++) {
    for (unsigned sel = 0; sel < 5; sel++) {
      DS_W(0x4b80) = (uint16_t)mode;
      DS_W(0x4b86) = (uint16_t)sel; /* sel 4 is beyond the table but inside the array block's slack */
      if (sel == 4) DS_W(0x4b86) = 3;
      fill_random(LINN(0x3500), 0x7c);
      uint32_t dl = mklist(2, 1);
      memcpy((uint8_t *)LINN(0x3500) + 0x64, &dl, 4);
      DIFF(7, 0x147a, FAR_CDECL, 0x3500);
      DIFF(7, 0x147a, FAR_CDECL, 0x4b8c);
    }
  }
}

static void t_1796(void) {
  static const uint8_t own[] = {0, 1, 1, 2};
  static const int16_t ids[3] = {0, 1, 2};
  fleets_world(4, own);
  for (unsigned k = 0; k < 4; k++) set_list(fleet_at(k), mklist(3, 2)); /* a write to any fleet needs its list block */
  planets(3, 3, ids);
  static const uint16_t objids[3] = {0x0100, 0x0200, 0x0123};
  map_objects(3, objids);
  g_watch_fleet = g_fleets;
  g_watch_fleet_len = 4 * 0x7c;
  for (uint16_t kind = 0; kind < 5; kind++) {
    uint16_t idv[] = {(uint16_t)((1 << 9) | 0), 1, 0x0200, 0x0123, 7};
    for (unsigned i = 0; i < 5; i++) {
      fill_random(LINN(0x3500), 0x7c);
      uint32_t l = mklist(2, 1);
      memcpy((uint8_t *)LINN(0x3500) + 0x64, &l, 4);
      if (kind == 1) memset((uint8_t *)LINN(0x3500) + 0x34, 0, 4); /* a planet record: no production queue */
      DS_W(0x3500) = idv[i];
      DIFF(7, 0x1796, FAR_CDECL, kind, idv[i], 0x3500);
      DS_W(0x3500) = 0;
      DIFF(7, 0x1796, FAR_CDECL, kind, 0xffff, 0x3500);
    }
  }
}

/* ---- 7:0x11d0 link_fleets_at_same_place ---- */

static void t_11d0(void) {
  enum { MAXF = 150 };
  uint32_t fleets = gblock(MAXF * 0x7c + 8);
  uint32_t array = gblock(MAXF * 4 + 8);
  DS_W(0x00ba) = LO(array);
  DS_W(0x00bc) = HI(array);
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  static const struct { unsigned nmin, nspan, pool; unsigned iters; } shapes_[] = {
    {1, 12, 4, 60}, {20, 40, 8, 30}, {2, 10, 1, 10}, {64, 30, 300, 6}, {100, 50, 90, 6}, {128, 22, 40, 4}, {64, 1, 300, 3}, {128, 22, 90, 10}, {100, 50, 75, 10}, {120, 30, 66, 10},
  };
  for (unsigned sh = 0; sh < sizeof shapes_ / sizeof shapes_[0]; sh++) {
    for (unsigned it = 0; it < shapes_[sh].iters; it++) {
      g_rng = 0x11d00001u + 0x9e3779b9u * (sh * 1000 + it + 1);
      unsigned n = shapes_[sh].nmin + rn(shapes_[sh].nspan);
      if (n > MAXF) n = MAXF;
      uint32_t pool[300];
      for (unsigned k = 0; k < shapes_[sh].pool && k < 300; k++) pool[k] = rn(4) == 0 ? (uint32_t)(0x80000000u | rnd()) : rnd() & 0xffff;
      memset(LIN(array), 0, MAXF * 4);
      for (unsigned k = 0; k < n; k++) {
        uint8_t *f = (uint8_t *)LIN(fleets) + k * 0x7c;
        fill_random(f, 0x7c);
        uint32_t xy = pool[rn(shapes_[sh].pool < 300 ? shapes_[sh].pool : 300)];
        memcpy(f + 8, &xy, 4);
        f[5] = (uint8_t)((f[5] & ~4) | (rn(6) == 0 ? 4 : 0));
        uint32_t fp = MK_FP(HI(fleets), (uint16_t)(LO(fleets) + k * 0x7c));
        memcpy((uint8_t *)LIN(array) + 4 * k, &fp, 4);
      }
      DS_W(0x553a) = (uint16_t)n;
      DS_B(0x0795) = (uint8_t)rnd();
      g_watch_fleet = fleets;
      g_watch_fleet_len = n * 0x7c;
      if (getenv("SEG07_TRACE")) fprintf(stderr, "11d0 shape %u iter %u n %u\n", sh, it, n);
      if (getenv("SEG07_DEBUG")) {
        for (unsigned k = 0; k < n; k++) {
          uint8_t *f = (uint8_t *)LIN(fleets) + k * 0x7c; uint32_t xy; memcpy(&xy, f + 8, 4);
          fprintf(stderr, "  fleet %u xy %08x flags %02x\n", k, xy, f[5]);
        }
        harness_call(SEL7, 0x11d0, HCONV_CDECL, NULL, 0, NULL);
        for (unsigned k = 0; k < n; k++) {
          uint8_t *f = (uint8_t *)LIN(fleets) + k * 0x7c; uint32_t nx; memcpy(&nx, f + 0x68, 4);
          fprintf(stderr, "  fleet %u next -> %d (flags %02x)\n", k, (int)(((nx & 0xffff) - LO(fleets)) / 0x7c), f[5]);
        }
        exit(0);
      }
      DIFF(7, 0x11d0, FAR_CDECL);
    }
  }
  /* no fleets, and a negative count */
  DS_W(0x553a) = 0;
  DIFF(7, 0x11d0, FAR_CDECL);
  DS_W(0x553a) = 0xffff;
  DIFF(7, 0x11d0, FAR_CDECL);
  /* a null pointer ends the first pass (the second pass would fault on it in the original too: it is put last) */
  {
    memset(LIN(array), 0, MAXF * 4);
    for (unsigned k = 0; k < 3; k++) {
      uint8_t *f = (uint8_t *)LIN(fleets) + k * 0x7c;
      fill_random(f, 0x7c);
      f[5] &= (uint8_t)~4;
      uint32_t fp = MK_FP(HI(fleets), (uint16_t)(LO(fleets) + k * 0x7c));
      memcpy((uint8_t *)LIN(array) + 4 * k, &fp, 4);
    }
    DS_W(0x553a) = 3;
    DIFF(7, 0x11d0, FAR_CDECL);
  }
}

/* ---- 7:0x17d2 nth_object_at_goto_place_maybe ---- */

static void t_17d2(void) {
  enum { MAXF = 7, MAXO = 7 };
  uint32_t fleets = gblock(MAXF * 0x7c + 8);
  uint32_t array = gblock((MAXF + 2) * 4 + 8);
  uint32_t objs = gblock(MAXO * 0x12 + 8);
  DS_W(0x00ba) = LO(array);
  DS_W(0x00bc) = HI(array);
  DS_W(0x188e) = LO(objs);
  DS_W(0x1890) = HI(objs);
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 6000; it++) {
    g_rng = 0x17d20001u + 0x9e3779b9u * (it + 1);
    uint32_t pool[3] = {rnd(), rnd(), rnd() & 0xffff};
    memcpy(LINN(0x4b70), &pool[rn(3)], 4);
    unsigned nf = rn(MAXF + 1), no = rn(MAXO + 1);
    memset(LIN(array), 0, (MAXF + 2) * 4);
    for (unsigned k = 0; k < nf; k++) {
      uint8_t *f = (uint8_t *)LIN(fleets) + k * 0x7c;
      fill_random(f, 0x7c);
      uint16_t id = (uint16_t)(rn(10) == 0 ? 0xffff : rn(6)), pl = (uint16_t)rn(3);
      memcpy(f, &id, 2);
      memcpy(f + 6, &pl, 2);
      memcpy(f + 8, &pool[rn(3)], 4);
      uint32_t fp = MK_FP(HI(fleets), (uint16_t)(LO(fleets) + k * 0x7c));
      if (rn(15) != 0) memcpy((uint8_t *)LIN(array) + 4 * k, &fp, 4);
    }
    DS_W(0x553a) = rn(30) == 0 ? (uint16_t)(0 - rn(2)) : (uint16_t)(nf + (rn(5) == 0 ? 1 : 0));
    for (unsigned k = 0; k < no; k++) {
      uint8_t *o = (uint8_t *)LIN(objs) + k * 0x12;
      fill_random(o, 0x12);
      static const uint8_t kinds[] = {0x20, 0x20, 0x20, 0x00, 0x40, 0xe0};
      o[1] = (uint8_t)((o[1] & 0x1f) | kinds[rn(sizeof kinds)]);
      memcpy(o + 2, &pool[rn(3)], 4);
    }
    if (no == 0) { /* no objects: the first record still looks like a hit, it must not be read */
      uint8_t *o = LIN(objs);
      o[1] = 0x20;
      memcpy(o + 2, LINN(0x4b70), 4);
    }
    DS_W(0x1892) = no;
    if (it % 40 == 39) {
      DS_W(0x188e) = 0xff00; /* the end offset wraps: no walk */
      DS_W(0x1892) = 0x30;
    } else {
      DS_W(0x188e) = LO(objs);
    }
    fill_random(LINN(0x3600), 0x90);
    uint16_t out = rn(5) == 0 ? 0 : 0x3600;
    uint16_t exclude = rn(2) ? 0xffff : (uint16_t)rn(6);
    DIFF(7, 0x17d2, FAR_CDECL, (uint16_t)rn(3), (uint16_t)rn(4), out, exclude);
  }
}

/* ---- the texts: 7:0x1d36, 0x1cce, 0x1bca, 0x1c00, 0x1902, 0x1a70 ---- */

static void t_1d36(void) {
  static const uint8_t own[] = {0, 0, 1, 2, 3, 3};
  fleets_world(6, own);
  for (unsigned k = 0; k < 6; k++) {
    uint32_t fp = MK_FP(HI(g_fleets), (uint16_t)(LO(g_fleets) + k * 0x7c));
    DIFF(7, 0x1d36, FAR_CDECL, LO(fp), HI(fp));
    DIFF(7, 0x1d36, FAR_CDECL, (uint16_t)(LO(fp) + 1), HI(fp));
    DIFF(7, 0x1d36, FAR_CDECL, LO(fp), (uint16_t)(HI(fp) + 1));
  }
  DIFF(7, 0x1d36, FAR_CDECL, 0, 0);
  DS_W(0x553a) = 0;
  DIFF(7, 0x1d36, FAR_CDECL, LO(g_fleets), HI(g_fleets));
  DS_W(0x553a) = 0xffff;
  DIFF(7, 0x1d36, FAR_CDECL, LO(g_fleets), HI(g_fleets));
  DS_W(0x553a) = 2; /* the walk stops at the count */
  uint32_t fp5 = MK_FP(HI(g_fleets), (uint16_t)(LO(g_fleets) + 5 * 0x7c));
  DIFF(7, 0x1d36, FAR_CDECL, LO(fp5), HI(fp5));
}

/* string ids that exist in the game's string table (the ones the text functions use, and a few more) */
static const uint16_t valid_ids[] = {0x353, 0x354, 0x384, 0x385, 0x4d5, 0x4d6, 0x4d8, 0x4d9, 0x4da, 0x300, 0x100, 0x20};
static void t_1cce(void) {
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 400; it++) {
    g_rng = 0x1cce0001u + 0x9e3779b9u * (it + 1);
    for (unsigned k = 0; k < 40; k++) DS_W((uint16_t)(0x29e8 + 2 * k)) = valid_ids[rn(sizeof valid_ids / 2)];
    uint16_t idx = (uint16_t)rn(40);
    fill_random(LINN(0x5866), 0x40);
    DIFF(7, 0x1cce, FAR_CDECL, (uint16_t)(idx | (rn(2) ? 0x8000 : 0)));
  }
}

/* The four players' ship design tables (16 designs of 0x8d bytes each, first words and names random). */
static uint32_t g_dtab[4];
static void design_tables_world(void) {
  for (unsigned o = 0; o < 4; o++) {
    if (!g_dtab[o]) { /* allocated once and kept: not subject to test_release */
      uint16_t keep = g_mark_handles;
      (void)keep;
      g_dtab[o] = gblock(16 * 0x8d + 8);
      g_nhandles--; /* forget the handle: the block lives for the rest of the run */
    }
    memcpy(LINN((uint16_t)(0x00be + 4 * o)), &g_dtab[o], 4);
    for (unsigned d = 0; d < 16; d++) {
      uint8_t *dd = (uint8_t *)LIN(g_dtab[o]) + d * 0x8d;
      fill_random(dd, 0x8d);
      uint16_t hull = (uint16_t)(rn(4) == 0 ? 0x19 + rn(2) : rn(0x30));
      memcpy(dd, &hull, 2);
      random_name(dd + 8);
      dd[0x7c] = (uint8_t)(rn(4) == 0 ? (dd[0x7c] | 2) : (dd[0x7c] & ~2));
    }
  }
}

static void t_1bca(void) {
  uint32_t fleet = gblock(0x7c + 8);
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x1bca0001u + 0x9e3779b9u * (it + 1);
    if (it % 100 == 0) design_tables_world();
    uint8_t *f = LIN(fleet);
    fill_random(f, 0x7c);
    uint16_t owner = (uint16_t)rn(4);
    memcpy(f + 2, &owner, 2);
    for (unsigned d = 0; d < 16; d++) {
      int16_t ships = (int16_t)(rn(3) == 0 ? 0 : rn(8) == 0 ? (int)(0 - rn(3)) : (int)(1 + rn(rn(5) == 0 ? 500 : 6)));
      memcpy(f + 0x0c + 2 * d, &ships, 2);
    }
    if (it % 5 == 0) { /* exactly one, two or three kinds of ship */
      unsigned keep = 1 + (it / 5) % 3;
      for (unsigned d = 0; d < 16; d++) {
        if (d >= keep) memset(f + 0x0c + 2 * d, 0, 2);
        else if (rn(4) != 0) f[0x0c + 2 * d] = (uint8_t)(1 + rn(9)), f[0x0c + 2 * d + 1] = 0;
      }
    }
    DIFF(7, 0x1bca, FAR_CDECL, LO(fleet), HI(fleet));
  }
}

static void t_1c00(void) {
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x1c000001u + 0x9e3779b9u * (it + 1);
    if (it % 60 == 0) design_tables_world();
    DS_W(0x014c) = (uint16_t)rn(4);
    fill_random(LINN(0x5866), 0x40);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x180)), 0x160); /* stale stack bytes under the frame of the call */
    DIFF(7, 0x1c00, FAR_CDECL, (uint16_t)rnd());
  }
}

/* The 16 player rows with random names (what the owner prefix reads) */
static void player_names_world(void) {
  for (int k = 0; k < 16; k++) {
    uint8_t *row = LINN((uint16_t)(0x5a64 + 0xc0 * k));
    fill_random(row, 0xc0);
    random_name(row + 0x80);
    random_name(row + 0xa0);
  }
}

static void t_1902(void) {
  enum { MAXO = 8 };
  uint32_t objs = gblock(MAXO * 0x12 + 8);
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x19020001u + 0x9e3779b9u * (it + 1);
    player_names_world();
    DS_W(0x014c) = (uint16_t)rn(16);
    unsigned no = rn(MAXO + 1);
    uint16_t ids[MAXO];
    for (unsigned k = 0; k < no; k++) {
      uint8_t *o = (uint8_t *)LIN(objs) + k * 0x12;
      fill_random(o, 0x12);
      static const uint8_t kinds[] = {0x00, 0x00, 0x20, 0x20, 0x40, 0x60, 0x80, 0xa0, 0xc0, 0xe0};
      o[1] = (uint8_t)((o[1] & 0x1f) | kinds[rn(sizeof kinds)]);
      o[0xc] = (uint8_t)rn(3);
      static const uint8_t b7s[] = {0x00, 0x00, 0x04, 0x3c, 0x40, 0xc3};
      o[7] = rn(2) ? b7s[rn(sizeof b7s)] : (uint8_t)rnd();
      o[0] = (uint8_t)(7 * k + 1);
      ids[k] = (uint16_t)(o[0] | (o[1] << 8)); /* the id word is the first two bytes: the second holds owner and kind */
    }
    DS_W(0x188e) = LO(objs);
    DS_W(0x1890) = HI(objs);
    DS_W(0x1892) = (uint16_t)no;
    fill_random(LINN(0x5866), 0x40);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    uint16_t id = (no != 0 && rn(6) != 0) ? ids[rn(no)] : (uint16_t)rnd();
    DIFF(7, 0x1902, FAR_CDECL, id);
  }
}

static void t_1a70(void) {
  enum { MAXF = 6 };
  uint32_t names = gblock(0x100);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x1a700001u + 0x9e3779b9u * (it + 1);
    test_release();
    player_names_world();
    DS_W(0x014c) = (uint16_t)rn(5);
    design_tables_world();
    unsigned nf = rn(MAXF + 1);
    uint8_t owners[MAXF];
    uint8_t o = 0;
    for (unsigned k = 0; k < nf; k++) {
      if (rn(3) == 0 && o < 3) o++;
      owners[k] = o;
    }
    fleets_world(nf, owners);
    for (unsigned k = 0; k < nf; k++) {
      uint8_t *f = fleet_at(k);
      uint32_t name = 0;
      if (rn(3) == 0) {
        char t[16];
        unsigned n = 1 + rn(12);
        for (unsigned i = 0; i < n; i++) t[i] = (char)('a' + rn(26));
        t[n] = 0;
        memset((uint8_t *)LIN(names) + 16 * k, 0, 16);
        memcpy((uint8_t *)LIN(names) + 16 * k, t, n);
        name = MK_FP(HI(names), (uint16_t)(LO(names) + 16 * k));
      }
      memcpy(f + 0x78, &name, 4);
      unsigned kinds = rn(8) == 0 ? 0 : rn(3) == 0 ? 1 + rn(3) : 16; /* none, one to three kinds, or any */
      for (unsigned d = 0; d < 16; d++) {
        int16_t ships = (int16_t)(d >= kinds ? 0 : rn(3) == 0 ? 0 : (int)(1 + rn(6)));
        if (kinds < 16 && d < kinds) ships = (int16_t)(1 + rn(6));
        memcpy(f + 0x0c + 2 * d, &ships, 2);
      }
    }
    fill_random(LINN(0x5866), 0x40);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    uint16_t id;
    if (nf != 0 && rn(6) != 0) {
      uint16_t fid; memcpy(&fid, fleet_at(rn(nf)), 2);
      id = fid;
    } else {
      id = (uint16_t)rn(0x2400);
    }
    if (rn(4) == 0) id |= 0x8000;
    if (rn(10) == 0) id |= 0x4000; /* bit 14 is part of the key */
    DIFF(7, 0x1a70, FAR_CDECL, id);
  }
}

/* ---- 7:0x1d70 delete_fleet ---- */

static uint32_t heap_alloc_(uint16_t size, uint16_t heap) {
  uint16_t a[] = {size, heap};
  uint32_t p = harness_call(SEL12, 0x0232, HCONV_CDECL, a, 2, NULL);
  CHECK(p != 0);
  return p;
}
static void t_1d70(void) {
  test_mark();
  static const int16_t pids[3] = {0, 1, 2};
  for (unsigned it = 0; it < 1500; it++) {
    g_rng = 0x1d700001u + 0x9e3779b9u * (it + 1);
    test_release();
    unsigned n = 1 + rn(6);
    uint32_t array = gblock((uint32_t)n * 4 + 8);
    uint8_t owners[6];
    unsigned counts[4] = {0, 0, 0, 0}, local[4] = {0, 0, 0, 0};
    uint8_t o = 0;
    for (unsigned k = 0; k < n; k++) {
      if (rn(3) == 0 && o < 3) o++;
      owners[k] = o;
    }
    planets(3, 3, pids);
    for (unsigned k = 0; k < 3; k++) {
      uint16_t po = (uint16_t)rn(3); /* the planet owner the reselect test compares with the current player */
      memcpy(rec_at(k) + 2, &po, 2);
    }
    uint16_t fid[6];
    uint32_t fptr[6];
    for (unsigned k = 0; k < n; k++) {
      fptr[k] = heap_alloc_(0x7c, 5);
      uint8_t *f = LIN(fptr[k]);
      fill_random(f, 0x7c);
      fid[k] = (uint16_t)((owners[k] << 9) | local[owners[k]]++);
      uint16_t ow = owners[k];
      counts[owners[k]]++;
      memcpy(f, &fid[k], 2);
      memcpy(f + 2, &ow, 2);
      f[5] &= (uint8_t)~4;
      uint16_t pl = rn(3) == 0 ? 0xffff : (uint16_t)rn(4);
      memcpy(f + 6, &pl, 2);
      uint32_t wp = mklist(2, 1), nm = rn(2) ? heap_alloc_(16, 1) : 0;
      if (nm) memcpy(LIN(nm), "fleet", 6);
      memcpy(f + 0x64, &wp, 4);
      memcpy(f + 0x78, &nm, 4);
      memcpy((uint8_t *)LIN(array) + 4 * k, &fptr[k], 4);
    }
    for (unsigned k = 0; k < 4; k++) {
      uint16_t w = (uint16_t)((rnd() & 0xf000) | (rn(8) == 0 ? 0 : counts[k])); /* a count of 0 borrows from the low 12 bits only */
      memcpy(LINN((uint16_t)(0x5a68 + 0xc0 * k)), &w, 2);
    }
    DS_W(0x00ba) = LO(array);
    DS_W(0x00bc) = HI(array);
    DS_W(0x553a) = (uint16_t)n;
    unsigned pick = rn(n);
    uint16_t id;
    switch (rn(6)) {
      case 0: id = (uint16_t)(fid[pick] + 1); break;       /* between or after */
      case 1: id = (uint16_t)(rnd() & 0x7fff); break;
      default: id = fid[pick]; break;
    }
    uint16_t cur = rn(4) == 0 ? 0xffff : rn(2) ? fid[pick] : fid[rn(n)];
    DS_W(0x4b8c) = cur;
    DS_W(0x4b86) = (uint16_t)rn(n + 1);
    DS_W(0x4b74) = (uint16_t)rnd();
    DS_W(0x4b80) = (uint16_t)rnd();
    DS_W(0x014c) = (uint16_t)rn(3);
    DS_B(0x0790) = (uint8_t)rnd();
    DS_W(0x0158) = rn(2) ? (uint16_t)(1 + rn(9)) : 0;
    DS_B(0x0795) = (uint8_t)rnd();
    g_watch_table = g_tab;
    g_watch_len = 3 * 0x38;
    g_watch_obj = 0;
    g_watch_fleet = 0;
    fill_random(LINN(0x4b8d), 0x40);
    DS_W(0x4b8c) = cur;
    DIFF(7, 0x1d70, FAR_CDECL, id, (uint16_t)rn(3), (uint16_t)rn(5));
  }
}

/* ---- 7:0x1f2e create_fleet, 7:0x213c duplicate_fleet, 7:0x250a split_fleet ---- */

/* A fleet table in the heaps: the pointer array from heap 6, the n records (0x7c bytes) from heap 5 with a
 * waypoint list from the typed arrays each; ids (owner << 9) | k as fleets_world. */
static uint32_t g_hfleet[16];
static void heap_fleets_world(unsigned n, const uint8_t *owners, unsigned min_planet) {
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
    uint16_t pl = rn(3) == 0 ? 0xffff : (uint16_t)(min_planet + rn(3));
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
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
}

static void t_1f2e(void) {
  test_mark();
  for (unsigned it = 0; it < 700; it++) {
    g_rng = 0x1f2e0001u + 0x9e3779b9u * (it + 1);
    test_release();
    unsigned n = rn(7);
    uint8_t owners[7];
    uint8_t o = (uint8_t)rn(2);
    for (unsigned k = 0; k < n; k++) {
      if (rn(3) == 0 && o < 3) o++;
      owners[k] = o;
    }
    heap_fleets_world(n, owners, 0);
    /* gaps in the numbering of an owner: drop the number of one fleet */
    for (unsigned k = 0; k < n; k++) {
      if (rn(4) == 0) {
        uint16_t id; memcpy(&id, LIN(g_hfleet[k]), 2);
        id = (uint16_t)(id + 1 + rn(2));
        memcpy(LIN(g_hfleet[k]), &id, 2);
      }
    }
    DS_W(0x4b86) = rn(4) == 0 ? 0xffff : (uint16_t)rn(n + 2);
    DS_B(0x0795) = (uint8_t)rnd();
    fill_random(LINN(0x4b8d), 0x40);
    DIFF(7, 0x1f2e, FAR_CDECL, (uint16_t)rn(4), rn(3) == 0 ? 0xffff : (uint16_t)rn(8));
  }
}

static void t_213c(void) {
  test_mark();
  for (unsigned it = 0; it < 500; it++) {
    g_rng = 0x213c0001u + 0x9e3779b9u * (it + 1);
    test_release();
    unsigned n = rn(5);
    uint8_t owners[5];
    uint8_t o = 0;
    for (unsigned k = 0; k < n; k++) {
      if (rn(3) == 0 && o < 3) o++;
      owners[k] = o;
    }
    heap_fleets_world(n, owners, 0);
    fill_random(LINN(0x3500), 0x7c);
    uint16_t ow = (uint16_t)rn(4), pl = rn(3) == 0 ? 0xffff : (uint16_t)rn(8);
    memcpy(LINN(0x3502), &ow, 2);
    memcpy(LINN(0x3506), &pl, 2);
    uint8_t cap = (uint8_t)(1 + rn(8)), cnt = (uint8_t)rn((unsigned)cap + 1);
    uint32_t wp = mklist(cap, cnt);
    memcpy(LINN(0x3564), &wp, 4);
    DS_W(0x3562) = (uint16_t)rn(6);
    DS_W(0x4b86) = rn(4) == 0 ? 0xffff : (uint16_t)rn(n + 2);
    DS_B(0x0795) = (uint8_t)rnd();
    DIFF(7, 0x213c, FAR_CDECL, 0x3500);
  }
}

static void t_250a(void) {
  test_mark();
  for (unsigned it = 0; it < 400; it++) {
    g_rng = 0x250a0001u + 0x9e3779b9u * (it + 1);
    test_release();
    unsigned n = 1 + rn(4);
    uint8_t owners[5];
    uint8_t o = 0;
    for (unsigned k = 0; k < n; k++) {
      if (rn(3) == 0 && o < 3) o++;
      owners[k] = o;
    }
    heap_fleets_world(n, owners, 0);
    unsigned pick = rn(n);
    /* the fleet to split: its record in DGROUP, with a few ships of a few designs */
    memcpy(LINN(0x3500), LIN(g_hfleet[pick]), 0x7c);
    int ships = 0;
    for (unsigned d = 0; d < 16; d++) {
      uint16_t c = (uint16_t)(rn(3) == 0 ? 0 : rn(4) == 0 ? 2 + rn(3) : 1);
      if (rn(5) != 0 && d > 3) c = 0;
      memcpy(LINN((uint16_t)(0x350c + 2 * d)), &c, 2);
      ships += c;
    }
    (void)ships;
    uint16_t cur = rn(2) ? 0xffff : 1;
    (void)cur;
    DS_W(0x4b86) = rn(4) == 0 ? 0xffff : (uint16_t)rn(n + 2);
    DS_B(0x0795) = (uint8_t)rnd();
    DIFF(7, 0x250a, FAR_CDECL, 0x3500);
  }
}

static void t_2230(void) {
  test_mark();
  static const int16_t pids[3] = {0, 1, 2};
  for (unsigned it = 0; it < 800; it++) {
    g_rng = 0x22300001u + 0x9e3779b9u * (it + 1);
    test_release();
    planets(3, 3, pids);
    for (unsigned k = 0; k < 3; k++) {
      uint16_t po = (uint16_t)rn(3);
      memcpy(rec_at(k) + 2, &po, 2);
    }
    unsigned n = 2 + rn(5);
    uint8_t owners[7];
    for (unsigned k = 0; k < n; k++) owners[k] = (uint8_t)(rn(5) == 0 ? 1 : 0);
    for (unsigned k = 1; k < n; k++) if (owners[k] < owners[k - 1]) owners[k] = owners[k - 1]; /* sorted by owner */
    heap_fleets_world(n, owners, 0);
    for (unsigned o = 0; o < 16; o++) { /* exact fleet counts: 7:0x14a8 starts the search from them */
      unsigned c = 0;
      for (unsigned k = 0; k < n; k++) c += owners[k] == o;
      uint16_t w = (uint16_t)(rnd() & 0xf000) | (uint16_t)c;
      memcpy(LINN((uint16_t)(0x5a68 + 0xc0 * o)), &w, 2);
    }
    g_watch_table = g_tab;
    g_watch_len = 3 * 0x38;
    for (unsigned k = 0; k < n; k++) {
      uint8_t *f = LIN(g_hfleet[k]);
      for (unsigned d = 0; d < 16; d++) {
        int16_t ships = (int16_t)(rn(3) == 0 ? 0 : rn(40) == 0 ? 0x7fff : (int)(1 + rn(30)));
        uint16_t dmg = (uint16_t)(ships == 0 || rn(3) == 0 ? 0 : rn(4) == 0 ? rnd() : (rn(101) | (rn(60) << 7)));
        memcpy(f + 0x0c + 2 * d, &ships, 2);
        memcpy(f + 0x2c + 2 * d, &dmg, 2);
      }
    }
    unsigned pick = rn(n);
    memcpy(LINN(0x3500), LIN(g_hfleet[pick]), 0x7c);
    uint16_t pick_id; memcpy(&pick_id, LIN(g_hfleet[pick]), 2);
    /* the list of ids: the fleet itself, the other fleets of its owner (some twice), 0xFFFF and unknown ids */
    unsigned cnt = 0;
    uint16_t ids[16];
    ids[cnt++] = pick_id;
    for (unsigned k = 0; k < n; k++) {
      uint16_t id; memcpy(&id, LIN(g_hfleet[k]), 2);
      if (k != pick && rn(3) != 0) ids[cnt++] = id;
    }
    if (rn(3) == 0) ids[cnt++] = 0xffff;
    if (rn(3) == 0) ids[cnt++] = (uint16_t)(0x1f0 + rn(8));
    if (rn(4) == 0 && cnt > 1) ids[cnt++] = ids[1];
    for (unsigned i = cnt - 1; i > 0; i--) { unsigned j = rn(i + 1); uint16_t t = ids[i]; ids[i] = ids[j]; ids[j] = t; }
    for (unsigned i = 0; i < cnt; i++) DS_W((uint16_t)(0x3700 + 2 * i)) = ids[i];
    DS_W(0x53a0) = 0x3700;
    DS_W(0x27f2) = (uint16_t)cnt;
    {
      uint16_t any_id; memcpy(&any_id, LIN(g_hfleet[rn(n)]), 2);
      DS_W(0x4b8c) = rn(3) == 0 ? 0xffff : rn(2) ? pick_id : any_id; /* a deleted fleet may be the current one */
    }
    DS_W(0x4b86) = (uint16_t)rn(n + 1);
    DS_W(0x4b74) = (uint16_t)rnd();
    DS_W(0x014c) = (uint16_t)rn(3);
    DS_B(0x0790) = (uint8_t)rnd();
    DS_W(0x0158) = 0;
    DS_B(0x0795) = (uint8_t)rnd();
    DIFF(7, 0x2230, FAR_CDECL, 0x3500);
  }
}

/* ---- 7:0x0262 planet_defense_leaks (x87) ---- */

static void t_0262(void) {
  uint32_t fleet = gblock(0x7c + 8);
  uint32_t part = gblock(0x40);
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  static const int16_t weights[] = {0, 1, 2, 10, 100, 250, 333, 500, 900, 7, 50};
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x02620001u + 0x9e3779b9u * (it + 1);
    uint8_t *f = LIN(fleet);
    fill_random(f, 0x7c);
    uint16_t owner = rn(8) == 0 ? 0xffff : (uint16_t)rn(4);
    memcpy(f + 2, &owner, 2);
    uint16_t cnt = (uint16_t)(rn(5) == 0 ? 0 : rn(3) == 0 ? 1 + rn(4095) : 1 + rn(20));
    if (it % 40 == 3) cnt = 0x800; /* the 12-bit count of ships is 0x800: not zero */
    if (it % 40 == 7) cnt = 0x1000; /* the low 12 bits are 0 */
    cnt = (uint16_t)(cnt | (rnd() & 0xf000));
    memcpy(f + 0x18, &cnt, 2);
    fill_random(LIN(part), 0x40);
    int16_t w = rn(6) == 0 ? (int16_t)rn(900) : weights[rn(sizeof weights / 2)];
    memcpy((uint8_t *)LIN(part) + 0x34, &w, 2);
    uint8_t poke[16] = {0};
    fill_random(poke, 4);
    memcpy(poke + 4, &part, 4); /* BP-0xC: the far pointer to the part record */
    stub_poke(S_1586, poke);
    stub_ret(S_1586, rn(6) == 0 ? 0 : 1, 0x3333);
    int16_t limit = (int16_t)(rn(6) == 0 ? (int)(0 - rn(5)) : rn(4) == 0 ? (int)rn(4096) : (int)rn(30));
    stub_ret(S_4D56, (uint16_t)limit, 0x4444);
    DS_W(0x014c) = (uint16_t)rn(5);
    uint16_t out_a = 0x3a00, out_b = rn(3) == 0 ? 0 : 0x3a08;
    fill_random(LINN(0x3a00), 0x10);
    DIFF(7, 0x0262, FAR_CDECL, LO(fleet), HI(fleet), out_a, out_b);
  }
}

/* ---- part 2: 7:0x28ea ... 7:0x4eca ---- */

static void t_28ea(void) {
  static const int16_t v[] = {0, 1, -1, 2, 100, -100, 1000, -1000, 15000, -15000, 20000, -20000, 22000, -22000};
  for (unsigned a = 0; a < sizeof v / 2; a++)
    for (unsigned b = 0; b < sizeof v / 2; b++) DIFF(7, 0x28ea, FAR_CDECL, (uint16_t)v[a], (uint16_t)v[b], (uint16_t)v[b], (uint16_t)v[a]);
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x28ea0001u + 0x9e3779b9u * (it + 1);
    int base = (int)rn(30000) - 15000;
    DIFF(7, 0x28ea, FAR_CDECL, (uint16_t)(base + (int)rn(30000) - 15000), (uint16_t)(base + (int)rn(30000) - 15000),
         (uint16_t)(base + (int)rn(30000) - 15000), (uint16_t)(base + (int)rn(30000) - 15000));
  }
}

static void t_27e4(void) {
  uint32_t fleet = gblock(0x7c + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x27e40001u + 0x9e3779b9u * (it + 1);
    if (it % 100 == 0) design_tables_world();
    uint8_t *f = LIN(fleet);
    fill_random(f, 0x7c);
    uint16_t owner = (uint16_t)rn(4);
    memcpy(f + 2, &owner, 2);
    for (unsigned d = 0; d < 16; d++) {
      int16_t ships = (int16_t)(rn(3) == 0 ? 0 : rn(8) == 0 ? (int)(0 - rn(3)) : (int)(1 + rn(rn(2) ? 3 : 100)));
      memcpy(f + 0x0c + 2 * d, &ships, 2);
    }
    fill_random(LINN(0x3a00), 0x10);
    DIFF(7, 0x27e4, FAR_CDECL, LO(fleet), HI(fleet), rn(4) == 0 ? 0 : 0x3a00);
  }
}

static void t_3b60(void) {
  uint32_t d = gblock(0x8d + 8);
  for (unsigned it = 0; it < 200; it++) {
    g_rng = 0x3b600001u + it;
    fill_random(LIN(d), 0x8d);
    fill_random(LINN(0x3a00), 0x10);
    DIFF(7, 0x3b60, FAR_CDECL, (uint16_t)rnd(), LO(d), HI(d), 0x3a00);
  }
}

static void t_3ec2(void) {
  for (unsigned c = 0; c < 256; c++) {
    DIFF(7, 0x3ec2, FAR_CDECL, (uint16_t)c);
    DIFF(7, 0x3ec2, FAR_CDECL, (uint16_t)(c | 0xab00));
  }
}

static void t_2ffe(void) {
  static const uint32_t v[] = {0, 1, 0x1fff, 0x2000, 0x3fff, 0x7fff, 0x8000, 0xffff, 0x10000, 0x1ffff, 0x7fffffffu, 0x80000000u, 0xffffffffu, 0x1fffe000u, 0xe000, 0x4000, 0xc000};
  for (unsigned i = 0; i < sizeof v / 4; i++) DIFF(7, 0x2ffe, FAR_CDECL, LO(v[i]), HI(v[i]));
  DIFF_FUZZ(7, 0x2ffe, FAR_CDECL, 2, 3000, 0x5EED2FFEu);
}

static void t_3726(void) {
  uint32_t fleet = gblock(0x7c + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x37260001u + 0x9e3779b9u * (it + 1);
    if (it % 50 == 0) {
      design_tables_world();
      for (unsigned o = 0; o < 4; o++)
        for (unsigned d = 0; d < 16; d++) ((uint8_t *)LIN(g_dtab[o]))[d * 0x8d + 0x3c] = (uint8_t)rn(16); /* the item index of the hull table 2:0x50a2 */
    }
    uint8_t *f = LIN(fleet);
    fill_random(f, 0x7c);
    uint16_t owner = (uint16_t)rn(4);
    memcpy(f + 2, &owner, 2);
    for (unsigned d = 0; d < 16; d++) {
      int16_t ships = (int16_t)(rn(3) == 0 ? 0 : rn(8) == 0 ? (int)(0 - rn(3)) : (int)(1 + rn(30)));
      memcpy(f + 0x0c + 2 * d, &ships, 2);
    }
    DIFF(7, 0x3726, FAR_CDECL, LO(fleet), HI(fleet), (uint16_t)((int)rn(16) - 2), LO(rnd()), HI(rnd()));
  }
}

static void t_4d22(void) {
  uint32_t design = gblock(0x8d + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x4d220001u + 0x9e3779b9u * (it + 1);
    tech_world();
    uint8_t *d = LIN(design);
    random_design(d, false);
    uint16_t hull = (uint16_t)(rn(5) == 0 ? 0x20 + rn(8) : rn(0x24));
    memcpy(d, &hull, 2);
    d[0x7a] = (uint8_t)(rn(8) == 0 ? 0 : 1 + rn(8));
    for (unsigned k = 0; k < 16; k++) { /* items inside the tables 2:0x50f8 reads */
      d[0x3a + 4 * k + 2] = (uint8_t)(d[0x3a + 4 * k + 2] % 10);
    }
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x100)), 0xe0);
    DIFF(7, 0x4d22, FAR_CDECL, LO(design), HI(design), (uint16_t)rn(4));
  }
}

static void t_4dcc(void) {
  uint32_t design = gblock(0x8d + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x4dcc0001u + 0x9e3779b9u * (it + 1);
    if (it % 40 == 0) design_tables_world();
    unsigned o = rn(4);
    uint8_t *tab = LIN(g_dtab[o]);
    for (unsigned d = 0; d < 16; d++) { /* some designs in use, with bit 7 */
      uint8_t *dd = tab + d * 0x8d;
      dd[0x7c] = (uint8_t)((dd[0x7c] & ~2) | (rn(3) == 0 ? 2 : 0));
      dd[0x7c] = (uint8_t)(rn(5) == 0 ? (dd[0x7c] & ~0x80) : (dd[0x7c] | 0x80));
      dd[0x7a] = (uint8_t)(rn(3) == 0 ? 0 : 1 + rn(4));
    }
    uint8_t *g = LIN(design);
    unsigned src = rn(16);
    memcpy(g, tab + src * 0x8d, 0x8d); /* the same design ... */
    switch (rn(6)) {
      case 0: g[0] ^= 1; break;                     /* a different hull */
      case 1: g[0x7a] = (uint8_t)(g[0x7a] + 1); break;
      case 2: { unsigned k = rn(g[0x7a] ? g[0x7a] : 1); g[0x3a + 4 * k + 3] ^= 1; break; }   /* a different count */
      case 3: { unsigned k = rn(g[0x7a] ? g[0x7a] : 1); g[0x3a + 4 * k + 2] ^= 1; break; }   /* a different item */
      case 4: { unsigned k = rn(g[0x7a] ? g[0x7a] : 1); g[0x3a + 4 * k] ^= 1; g[0x3a + 4 * k + 3] = 1; tab[src * 0x8d + 0x3a + 4 * k + 3] = 1; break; } /* a different category on a used slot */
      default: break;
    }
    DIFF(7, 0x4dcc, FAR_CDECL, LO(design), HI(design), (uint16_t)o);
  }
}

static void t_4eca(void) {
  static const int16_t v[] = {0, 1, 2, 5, 100, -1, -5, 0x7fff, -0x8000, 400};
  for (unsigned a = 0; a < sizeof v / 2; a++)
    for (unsigned b = 0; b < sizeof v / 2; b++)
      for (unsigned large = 0; large < 3; large++) DIFF(7, 0x4eca, FAR_CDECL, g_dc, (uint16_t)v[a], (uint16_t)v[b], (uint16_t)large);
}

static void t_3b9e(void) {
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  static const char *names[] = {"Scout", "Scout", "Fighter", "Fighter", "Fighter", "Freighter", "", "Scout "};
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x3b9e0001u + 0x9e3779b9u * (it + 1);
    if (it % 20 == 0) {
      design_tables_world();
      for (unsigned o = 0; o < 4; o++)
        for (unsigned d = 0; d < 16; d++) set_name((uint8_t *)LIN(g_dtab[o]) + d * 0x8d + 8, names[rn(sizeof names / sizeof names[0])]);
    }
    DS_W(0x014c) = (uint16_t)rn(4);
    fill_random(LINN(0x3a00), 0x60);
    DIFF(7, 0x3b9e, FAR_CDECL, (uint16_t)rn(4), (uint16_t)rn(16), 0x3a00);
  }
}

static void t_3cd4(void) {
  static const int16_t sizes[][4] = {{0, 0, 0, 0}, {0, 0, 6, 6}, {0, 0, 7, 7}, {10, 20, 60, 60}, {0, 0, 120, 90}, {5, 5, 400, 300},
                                      {0, 0, 600, 400}, {-20, -10, 300, 200}, {3, 3, 3, 3}, {0, 0, 1000, 100}, {100, 0, 50, 80}, {0, 80, 90, 10}, {0, 300, 400, 0}, {0, 0, 206, 146}};
  for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
    for (unsigned k = 0; k < 4; k++) memcpy(LINN((uint16_t)(0x3a00 + 2 * k)), &sizes[i][k], 2);
    DIFF(7, 0x3cd4, FAR_CDECL, g_dc, 0x3a00);
  }
  for (unsigned it = 0; it < 60; it++) {
    g_rng = 0x3cd40001u + it;
    int16_t r[4] = {(int16_t)((int)rn(100) - 20), (int16_t)((int)rn(100) - 20), 0, 0};
    r[2] = (int16_t)(r[0] + 7 + (int)rn(500));
    r[3] = (int16_t)(r[1] + 7 + (int)rn(300));
    memcpy(LINN(0x3a00), r, 8);
    DIFF(7, 0x3cd4, FAR_CDECL, g_dc, 0x3a00);
  }
}

/* The original code is the model for building valid registration keys. */
static uint32_t o_call(uint16_t sel, uint16_t off, const uint16_t *a, int n) { return harness_call(sel, off, HCONV_CDECL, a, n, NULL); }
static uint32_t o_scramble(uint8_t c) { uint16_t a[] = {c}; return o_call(SEL7, 0x3ec2, a, 1); }
static const char key_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
static uint8_t key_for_digit(uint32_t digit) {
  for (unsigned i = 0; i < 36; i++)
    if (o_scramble((uint8_t)key_chars[i]) == digit) return (uint8_t)key_chars[i];
  return 0;
}
static void build_key(uint8_t key[8]) {
  for (unsigned i = 0; i < 8; i++) key[i] = (uint8_t)key_chars[rn(36)];
  uint32_t n = o_scramble(key[0]);
  if ((int16_t)(n >> 16) < 0 || ((int16_t)(n >> 16) == 0 && (uint16_t)n < 0x20)) n = (n & 0xffffff00u) | ((n & 0xff) ^ 0x15);
  n = n * 0x24 + o_scramble(key[1]);
  n = n * 0x24 + o_scramble(key[4]);
  n = n * 0x24 + o_scramble(key[7]);
  n = n * 0x24 + o_scramble(key[3]);
  uint16_t seed[2] = {0x000b, 0x0011};
  o_call(SEL8, 0x0000, seed, 2);
  uint16_t s2[2] = {(uint16_t)n, (uint16_t)(n >> 16)};
  o_call(SEL8, 0x86cc, s2, 2);
  int32_t shifted = (int32_t)n >> 14;
  uint32_t drawn = 0;
  for (unsigned r = 0; r < 3; r++) {
    for (int32_t skip = (int32_t)((uint8_t)shifted & 0xf); skip >= 0; skip--) { uint16_t a[] = {0x100}; o_call(SEL8, 0x8730, a, 1); }
    uint16_t a[] = {0x100};
    drawn = (drawn << 8) + (uint32_t)(int32_t)(int16_t)o_call(SEL8, 0x8730, a, 1);
    shifted >>= 4;
  }
  o_call(SEL8, 0x8654, NULL, 0);
  int32_t q1 = (int32_t)drawn / 0x24;
  key[2] = key_for_digit((uint32_t)((int32_t)drawn % 0x24));
  key[5] = key_for_digit((uint32_t)(q1 % 0x24));
  key[6] = key_for_digit((uint32_t)((q1 / 0x24) % 0x24));
}
static void t_3ef4(void) {
  test_mark();
  for (unsigned it = 0; it < 60; it++) {
    g_rng = 0x3ef40001u + 0x9e3779b9u * (it + 1);
    uint8_t key[8];
    build_key(key);
    CHECK(key[2] && key[5] && key[6]);
    for (unsigned variant = 0; variant < 6; variant++) {
      uint8_t k2[8];
      memcpy(k2, key, 8);
      switch (variant) {
        case 1: k2[2] = (uint8_t)key_chars[(strchr(key_chars, k2[2]) - key_chars + 1) % 36]; break;
        case 2: k2[5] = (uint8_t)key_chars[(strchr(key_chars, k2[5]) - key_chars + 1) % 36]; break;
        case 3: k2[6] = (uint8_t)key_chars[(strchr(key_chars, k2[6]) - key_chars + 1) % 36]; break;
        case 4: k2[0] = (uint8_t)key_chars[(strchr(key_chars, k2[0]) - key_chars + 1) % 36]; break;
        case 5: k2[7] = (uint8_t)key_chars[(strchr(key_chars, k2[7]) - key_chars + 1) % 36]; break;
        default: break;
      }
      memcpy(LINN(0x3a00), k2, 8);
      DS_W(0x3a10) = 0;
      DS_W(0x3a12) = 0;
      DIFF(7, 0x3ef4, FAR_CDECL, 0x3a00, variant % 2 ? 0 : 0x3a10);
    }
  }
  /* arbitrary characters, including ones outside the 36 symbols */
  for (unsigned it = 0; it < 400; it++) {
    g_rng = 0x3ef40002u + it;
    uint8_t key[8];
    for (unsigned i = 0; i < 8; i++) key[i] = (uint8_t)rnd();
    memcpy(LINN(0x3a00), key, 8);
    DIFF(7, 0x3ef4, FAR_CDECL, 0x3a00, 0x3a10);
  }
}

static void t_411a(void) {
  uint32_t fleet = gblock(0x7c + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 5000; it++) {
    g_rng = 0x411a0001u + 0x9e3779b9u * (it + 1);
    if (it % 100 == 0) {
      design_tables_world();
      for (unsigned o = 0; o < 4; o++)
        for (unsigned d = 0; d < 16; d++) { uint16_t hull = (uint16_t)rn(0x25); memcpy((uint8_t *)LIN(g_dtab[o]) + d * 0x8d, &hull, 2); }
    }
    uint8_t *f = LIN(fleet);
    fill_random(f, 0x7c);
    uint16_t owner = (uint16_t)rn(4);
    memcpy(f + 2, &owner, 2);
    unsigned used = rn(4) == 0 ? 16 : 1 + rn(3); /* a few slots with ships, or all 16 */
    for (unsigned d = 0; d < 16; d++) {
      uint16_t ships = (uint16_t)(d < used && rn(3) != 0 ? 1 + rn(5) : 0);
      if (used < 16 && d >= used) ships = (uint16_t)(rn(6) == 0 ? 1 : 0);
      memcpy(f + 0x0c + 2 * d, &ships, 2);
    }
    uint16_t test = (uint16_t)(it % 9);
    DIFF(7, 0x411a, FAR_CDECL, LO(fleet), HI(fleet), test, (uint16_t)rn(2));
  }
}

static void t_4c90(void) {
  uint32_t fleet = gblock(0x7c + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x4c900001u + 0x9e3779b9u * (it + 1);
    if (it % 100 == 0) design_tables_world();
    uint8_t *f = LIN(fleet);
    fill_random(f, 0x7c);
    uint16_t owner = (uint16_t)rn(4);
    memcpy(f + 2, &owner, 2);
    for (unsigned d = 0; d < 16; d++) {
      int16_t ships = (int16_t)(rn(3) == 0 ? 0 : rn(8) == 0 ? (int)(0 - rn(3)) : (int)(1 + rn(rn(5) == 0 ? 3000 : 60)));
      memcpy(f + 0x0c + 2 * d, &ships, 2);
    }
    DIFF(7, 0x4c90, FAR_CDECL, LO(fleet), HI(fleet));
  }
}


/* ---- 7:0x42c8 fix_fleet_waypoints_maybe ---- */

static uint16_t u16at(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static void t_42c8(void) {
  test_mark();
  for (unsigned it = 0; it < 1500; it++) {
    g_rng = 0x42c80001u + 0x9e3779b9u * (it + 1);
    test_release();
    if (it % 50 == 0) design_tables_world();
    uint16_t universe = (uint16_t)(300 + rn(700));
    DS_W(0x00b0) = universe;
    uint16_t seed[2] = {(uint16_t)rnd(), (uint16_t)(1 + rn(0x7ffe))};
    o_call(SEL8, 0x0000, seed, 2);
    /* the places: x and y around the clamps */
    uint16_t pool[] = {0, 999, 1000, 1001, 1005, 1500, (uint16_t)(1000 + universe), (uint16_t)(1000 + universe + 1), (uint16_t)(1000 + universe - 1), 0x7fff, 0x8000, 0xfff0};
    uint16_t px[3], py[3];
    for (unsigned k = 0; k < 3; k++) {
      px[k] = rn(3) == 0 ? pool[rn(12)] : (uint16_t)(1000 + rn(universe));
      py[k] = rn(3) == 0 ? pool[rn(12)] : (uint16_t)(1000 + rn(universe));
    }
    for (unsigned o = 0; o < 4; o++) {
      uint32_t plans = gblock(16 * 0x24 + 8);
      fill_random(LIN(plans), 16 * 0x24);
      for (unsigned b = 0; b < 16; b++) {
        uint8_t *plan = (uint8_t *)LIN(plans) + b * 0x24;
        plan[2] = (uint8_t)(rn(4) == 0 ? rnd() : (plan[2] & 0xf0) | (3 + rn(5)));
      }
      memcpy(LINN((uint16_t)(0x59fa + 4 * o)), &plans, 4);
    }
    unsigned n = 1 + rn(6);
    uint8_t owners[6];
    uint8_t o = (uint8_t)rn(2);
    for (unsigned k = 0; k < n; k++) {
      if (rn(3) == 0 && o < 3) o++;
      owners[k] = o;
    }
    fleets_world(n, owners);
    for (unsigned k = 0; k < n; k++) /* the last fleet of a player may have a number above 255: bit 8 of the id is set and the ids stay ascending */
      if ((k + 1 == n || owners[k + 1] != owners[k]) && rn(3) == 0) {
        uint16_t id = (uint16_t)(u16at(fleet_at(k)) | 0x0100);
        memcpy(fleet_at(k), &id, 2);
      }
    unsigned place_of[6];
    for (unsigned k = 0; k < n; k++) {
      uint8_t *f = fleet_at(k);
      f[5] = (uint8_t)(f[5] & ~0x84);
      if (rn(5) == 0) f[5] |= 4;
      if (rn(4) == 0) f[5] |= 0x80;
      uint16_t planet = rn(3) == 0 ? 0xffff : (uint16_t)rn(20);
      memcpy(f + 6, &planet, 2);
      place_of[k] = rn(3);
      memcpy(f + 8, &px[place_of[k]], 2);
      memcpy(f + 10, &py[place_of[k]], 2);
      for (unsigned d = 0; d < 16; d++) {
        uint16_t ships = (uint16_t)(rn(3) == 0 ? 0 : 1 + rn(4));
        memcpy(f + 0x0c + 2 * d, &ships, 2);
      }
      for (unsigned c = 0; c < 4; c++) { uint32_t cargo = rn(3) == 0 ? 0 : rn(500); memcpy(f + 0x4c + 4 * c, &cargo, 4); }
      if (k > 0 && owners[k] == owners[k - 1] && rn(2)) { /* a twin of the fleet before: the same place, ships and cargo, so the same mass */
        place_of[k] = place_of[k - 1];
        memcpy(f + 8, fleet_at(k - 1) + 8, 4);
        memcpy(f + 0x0c, fleet_at(k - 1) + 0x0c, 0x20);
        memcpy(f + 0x4c, fleet_at(k - 1) + 0x4c, 0x10);
      }
      f[0x60] = (uint8_t)rn(16); /* the battle plan index */
      uint16_t wpn = (uint16_t)(rn(6) == 0 ? 1 : rn(6));
      memcpy(f + 0x62, &wpn, 2);
      set_list(f, mklist(6, (uint8_t)wpn));
    }
    unsigned nobj = rn(5);
    uint16_t ids[4];
    for (unsigned k = 0; k < nobj; k++) ids[k] = (uint16_t)((((rn(3) == 0 ? (rnd() & 0xe0) : 0x40) | (rnd() & 0x1f)) << 8) | (0x10 + k)); /* kind and owner bits are the high byte of the id word */
    map_objects((uint16_t)nobj, ids);
    for (unsigned k = 0; k < nobj; k++) {
      uint8_t *obj = (uint8_t *)LIN(MK_FP(DS_W(0x1890), DS_W(0x188e))) + k * 0x12;
      unsigned pl = rn(3);
      uint16_t ox = rn(2) ? px[pl] : (uint16_t)rnd(), oy = rn(2) ? py[pl] : (uint16_t)rnd();
      memcpy(obj + 2, &ox, 2);
      memcpy(obj + 4, &oy, 2);
      uint16_t seen = (uint16_t)(rn(2) ? rnd() : 0xffff);
      memcpy(obj + 8, &seen, 2);
    }
    for (unsigned k = 0; k < n; k++) {
      uint8_t *f = fleet_at(k);
      uint32_t list = 0;
      memcpy(&list, f + 0x64, 4);
      for (unsigned j = 0; j < 6; j++) {
        uint8_t *wp = (uint8_t *)LIN(list) + 4 + j * 0x12;
        unsigned kind = (unsigned[]){1, 2, 2, 2, 2, 4, 8, 8, 8, 0, 3, 15}[rn(12)];
        uint16_t flags = (uint16_t)((rnd() & 0xf0ffu) | (kind << 8));
        if (rn(4) == 0) flags |= 0x2000; else flags &= (uint16_t)~0x2000;
        memcpy(wp + 6, &flags, 2);
        uint16_t tid = 0, wx = 0, wy = 0;
        if (kind == 2) {
          unsigned t = rn(n);
          tid = (uint16_t)(u16at(fleet_at(t)) | (rn(4) == 0 ? 0x4000 : 0));
          if (rn(5) == 0) tid = (uint16_t)rnd();
          if (rn(6) == 0) tid = (uint16_t)(tid ^ 0x0200);
          if (rn(6) == 0) tid |= 0x0100; /* bit 8 is part of the fleet number, not of the group compared */
          unsigned pl = rn(5) == 0 ? rn(3) : place_of[t];
          wx = px[pl]; wy = py[pl];
        } else if (kind == 8) {
          unsigned pick = rn(nobj + 1);
          tid = pick < nobj && rn(6) ? ids[pick] : (uint16_t)(0x4010 + rn(8));
          wx = (uint16_t)rnd(); wy = (uint16_t)rnd();
          if (pick < nobj && rn(2)) { const uint8_t *obj = (const uint8_t *)LIN(MK_FP(DS_W(0x1890), DS_W(0x188e))) + pick * 0x12; wx = u16at(obj + 2); wy = u16at(obj + 4); }
        } else {
          tid = (uint16_t)rnd(); wx = (uint16_t)rnd(); wy = (uint16_t)rnd();
        }
        memcpy(wp, &wx, 2);
        memcpy(wp + 2, &wy, 2);
        memcpy(wp + 4, &tid, 2);
      }
    }
    DIFF(7, 0x42c8, FAR_CDECL);
  }
}


/* ---- 7:0x25ce waypoint_target_text ---- */

static void t_25ce(void) {
  enum { MAXF = 6, MAXO = 8 };
  uint32_t objs = gblock(MAXO * 0x12 + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  static const uint32_t keys[] = {0xffffffffu, 0, 0x0000ffffu, 0xffff0000u, 0x03e803e8u, 0x80000001u, 0x12345678u, 0xfffffffeu};
  static const uint16_t kinds[] = {1, 1, 2, 2, 8, 8, 0, 3, 4, 5, 16, 0xffff, 9, 0x108};
  for (unsigned it = 0; it < 1500; it++) {
    g_rng = 0x25ce0001u + 0x9e3779b9u * (it + 1);
    test_release();
    for (unsigned k = 0; k < 40; k++) DS_W((uint16_t)(0x29e8 + 2 * k)) = valid_ids[rn(sizeof valid_ids / 2)];
    player_names_world();
    DS_W(0x014c) = (uint16_t)rn(5);
    if (it % 100 == 0) design_tables_world();
    unsigned nf = rn(MAXF + 1);
    uint8_t owners[MAXF];
    uint8_t o = 0;
    for (unsigned k = 0; k < nf; k++) {
      if (rn(3) == 0 && o < 3) o++;
      owners[k] = o;
    }
    fleets_world(nf, owners);
    for (unsigned k = 0; k < nf; k++) {
      uint8_t *f = fleet_at(k);
      memset(f + 0x78, 0, 4);
      for (unsigned d = 0; d < 16; d++) {
        uint16_t ships = (uint16_t)(rn(3) == 0 ? 0 : 1 + rn(6));
        memcpy(f + 0x0c + 2 * d, &ships, 2);
      }
    }
    unsigned no = rn(MAXO + 1);
    uint16_t ids[MAXO];
    for (unsigned k = 0; k < no; k++) {
      uint8_t *ob = (uint8_t *)LIN(objs) + k * 0x12;
      fill_random(ob, 0x12);
      static const uint8_t okinds[] = {0x00, 0x00, 0x20, 0x20, 0x40, 0x60, 0x80};
      ob[1] = (uint8_t)((ob[1] & 0x1f) | okinds[rn(sizeof okinds)]);
      ob[0xc] = (uint8_t)rn(3);
      ob[7] = rn(2) ? (uint8_t)(rn(2) ? 0 : 0x3c) : (uint8_t)rnd();
      ob[0] = (uint8_t)(7 * k + 1);
      ids[k] = (uint16_t)(ob[0] | (ob[1] << 8));
    }
    DS_W(0x188e) = LO(objs);
    DS_W(0x1890) = HI(objs);
    DS_W(0x1892) = (uint16_t)no;
    fill_random(LINN(0x5866), 0x40);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    uint16_t kind = kinds[rn(sizeof kinds / 2)], id;
    if (kind == 1) id = (uint16_t)(rn(40) | (rn(2) ? 0x8000 : 0));
    else if (kind == 2) { uint16_t fid = 0; if (nf) memcpy(&fid, fleet_at(rn(nf)), 2); id = nf && rn(5) ? fid : (uint16_t)rn(0x2400); }
    else if (kind == 8) id = no && rn(5) ? ids[rn(no)] : (uint16_t)rnd();
    else id = (uint16_t)rnd();
    if (rn(8) == 0) id = 0xffff;
    uint32_t key = keys[rn(sizeof keys / 4)];
    DIFF(7, 0x25ce, FAR_CDECL, kind, id, (uint16_t)key, (uint16_t)(key >> 16));
  }
}


/* ---- 7:0x4bde fleet_all_designs_have_part_maybe ---- */

static void t_4bde(void) {
  uint32_t fleet = gblock(0x7c + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x4bde0001u + 0x9e3779b9u * (it + 1);
    if (it % 20 == 0) {
      design_tables_world();
      for (unsigned o = 0; o < 4; o++)
        for (unsigned d = 0; d < 16; d++) {
          uint8_t *dd = (uint8_t *)LIN(g_dtab[o]) + d * 0x8d;
          unsigned n = rn(8) == 0 ? 0 : rn(10) == 0 ? 16 + rn(5) : 1 + rn(6);
          dd[0x7a] = (uint8_t)n;
          bool has = rn(3) != 0;
          unsigned where = n ? rn(n) : 0;
          for (unsigned i = 0; i < 16 && i < n; i++) {
            uint8_t *sl = dd + 0x3a + 4 * i;
            uint16_t cat = (uint16_t)(rn(2) ? 1u << rn(14) : 0), item = (uint8_t)rn(12);
            uint8_t cnt = (uint8_t)(rn(3) ? 1 + rn(5) : 0);
            if (has && i == where) { cat = 0x1000; item = 9; cnt = (uint8_t)(1 + rn(3)); }
            else if (rn(6) == 0) { cat = 0x1000; item = rn(2) ? 9 : 8; }
            memcpy(sl, &cat, 2);
            sl[2] = (uint8_t)item;
            sl[3] = cnt;
          }
        }
    }
    uint8_t *f = LIN(fleet);
    fill_random(f, 0x7c);
    uint16_t owner = (uint16_t)rn(4);
    memcpy(f + 2, &owner, 2);
    unsigned used = rn(4) == 0 ? 16 : 1 + rn(3), first = rn(3) == 0 ? 13 : 0; /* slots first .. first + used - 1 (the last slots too) */
    for (unsigned d = 0; d < 16; d++) {
      int16_t ships = (int16_t)(d >= first && d < first + used && rn(5) != 0 ? 1 + rn(5) : rn(8) == 0 ? (int)(0 - rn(3)) : 0);
      memcpy(f + 0x0c + 2 * d, &ships, 2);
    }
    DIFF(7, 0x4bde, FAR_CDECL, LO(fleet), HI(fleet));
  }
}


/* ---- 7:0x2dbe recompute_design_stats ---- */

static void t_2dbe(void) {
  uint32_t blk = gblock(0x8d + 8);
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  static const struct { uint16_t cat, n; } cats[] = {{4, 10}, {4, 10}, {8, 12}, {8, 12}, {0x1000, 11}, {0x1000, 11}, {1, 16}, {2, 16}, {0x10, 24}, {0x20, 12}, {0x40, 15},
                                                     {0x80, 8}, {0x100, 10}, {0x200, 16}, {0x800, 17}, {0x400, 5}, {0x4000, 32}, {0, 1}, {3, 1}, {0x1800, 3}};
  /* No category 0x2000 and no 0x8000 below item 14, and at most 16 slots: for those 10:0x7a92 tests an uninitialised local
   * of its own frame (its stack residue differs between the original callee 2:0x50f8 and its C twin). */
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x2dbe0001u + 0x9e3779b9u * (it + 1);
    tech_world();
    uint8_t *d = LIN(blk);
    fill_random(d, 0x8d);
    uint16_t hull = (uint16_t)(rn(5) == 0 ? 0x20 + rn(5) : rn(0x20));
    memcpy(d, &hull, 2);
    d[0x7a] = (uint8_t)(rn(8) == 0 ? rn(17) : 1 + rn(16));
    d[0x7b] = (uint8_t)(rn(3) == 0 ? 7 : rn(10));
    for (unsigned k = 0; k < 16; k++) {
      unsigned c = rn(2) ? rn(6) : rn(sizeof cats / sizeof cats[0]);
      uint16_t cat = cats[c].cat;
      uint8_t item = (uint8_t)(rn(8) == 0 ? rn(cats[c].n + 3) : rn(cats[c].n));
      if (cat == 4 && rn(2)) item = (uint8_t)(rn(2) ? 3 : 6);
      if (cat == 0x1000 && rn(2)) item = 4;
      uint8_t count = (uint8_t)(rn(6) == 0 ? 0 : rn(4) == 0 ? rn(256) : 1 + rn(8));
      memcpy(d + 0x3a + 4 * k, &cat, 2);
      d[0x3a + 4 * k + 2] = item;
      d[0x3a + 4 * k + 3] = count;
    }
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x2dbe, FAR_CDECL, LO(blk), HI(blk));
  }
}


/* ---- 7:0x32a6 fleet_ratings_slow_maybe and 7:0x31a2 fleet_ratings_maybe ---- */

/* Designs for 7:0x336a: slot_count slots of the categories it tests (2, 4, 8, 0x10, 0x800) with the items it singles out,
 * and others, all with valid item indexes. */
static void rating_design(uint8_t *d) {
  fill_random(d, 0x8d);
  static const struct { uint16_t cat, n; } cats[] = {{2, 16}, {2, 16}, {4, 10}, {8, 12}, {0x10, 24}, {0x800, 17}, {0x20, 12}, {0x40, 15}, {0x100, 10}, {1, 16}};
  d[0x7a] = (uint8_t)(rn(5) == 0 ? rn(17) : 1 + rn(16));
  for (unsigned k = 0; k < 16; k++) {
    unsigned c = rn(sizeof cats / sizeof cats[0]);
    uint16_t cat = cats[c].cat;
    uint8_t item = (uint8_t)rn(cats[c].n), count = (uint8_t)(rn(5) == 0 ? 0 : rn(4) == 0 ? rn(256) : 1 + rn(6));
    if (cat == 2 && rn(2)) item = (uint8_t)(rn(3) == 0 ? 5 : rn(2) ? 6 : 0xe);
    if (cat == 8 && rn(2)) item = 9;
    if (cat == 0x10 && rn(2)) item = 0x12;
    if (cat == 4 && rn(2)) item = 6;
    if (cat == 0x800 && rn(2)) item = 0x0f;
    memcpy(d + 0x3a + 4 * k, &cat, 2);
    d[0x3a + 4 * k + 2] = item;
    d[0x3a + 4 * k + 3] = count;
  }
}
static void ratings_world(uint32_t fleet, bool cache) {
  tech_world();
  DS_W(0x14c) = (uint16_t)rn(4);
  design_tables_world();
  for (unsigned o = 0; o < 4; o++)
    for (unsigned d = 0; d < 16; d++) {
      uint8_t *dd = (uint8_t *)LIN(g_dtab[o]) + d * 0x8d;
      rating_design(dd);
      if (cache) { /* a valid-looking cache word or a random one */
        uint32_t w = rn(4) == 0 ? rnd() : (uint32_t)(rn(0x800) | (rn(0x800) << 11) | (rn(101) << 22) | (rn(8) << 29));
        if (rn(6) == 0) w = (w & ~0x7ffu) | 0x7ff;
        if (rn(3) == 0) w &= ~(0x7ffu << 11); /* b = 0 */
        memcpy(dd + 0x87, &w, 4);
      }
    }
  uint8_t *f = LIN(fleet);
  fill_random(f, 0x7c);
  uint16_t owner = (uint16_t)rn(4);
  memcpy(f + 2, &owner, 2);
  bool none = rn(12) == 0; /* no design with ships */
  for (unsigned d = 0; d < 16; d++) {
    int16_t ships = (int16_t)(none || rn(3) == 0 ? 0 : rn(8) == 0 ? (int)(0 - rn(3)) : (int)(1 + rn(30)));
    memcpy(f + 0x0c + 2 * d, &ships, 2);
  }
}
static void t_32a6(void) {
  uint32_t fleet = gblock(0x7c + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 1500; it++) {
    g_rng = 0x32a60001u + 0x9e3779b9u * (it + 1);
    ratings_world(fleet, false);
    DS_W(0x0080) = (uint16_t)(rn(2) ? 8 : 0) | (uint16_t)rn(8);
    fill_random(LINN(0x3a00), 0x20);
    uint16_t hi = rn(5) ? 0x3a00 : 0, lo = rn(5) ? 0x3a04 : 0, mask = rn(5) ? 0x3a08 : 0;
    if (rn(2) && mask) DS_W(0x3a08) = 0;
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x32a6, FAR_CDECL, LO(fleet), HI(fleet), hi, lo, mask);
  }
}
static void t_31a2(void) {
  uint32_t fleet = gblock(0x7c + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x31a20001u + 0x9e3779b9u * (it + 1);
    bool cache = rn(4) != 0;
    ratings_world(fleet, cache);
    DS_W(0x0080) = (uint16_t)(rn(2) ? 8 : 0) | (uint16_t)rn(8);
    uint8_t flags = (uint8_t)(rnd() & ~2u);
    if (cache) flags |= 2;
    *(uint8_t *)LINN(0x0790) = flags;
    fill_random(LINN(0x3a00), 0x20);
    uint16_t hi = rn(5) ? 0x3a00 : 0, lo = rn(5) ? 0x3a04 : 0, mask = rn(5) ? 0x3a08 : 0;
    if (rn(2) && mask) DS_W(0x3a08) = 0;
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x31a2, FAR_CDECL, LO(fleet), HI(fleet), hi, lo, mask);
  }
}


/* ---- 7:0x285c distance_text ---- */

static void t_285c(void) {
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x285c0001u + 0x9e3779b9u * (it + 1);
    DS_W(0x267a) = (uint16_t)(rn(2) ? rn(30) : 14 + rn(3) - 1);
    if (rn(40) == 0) DS_W(0x267a) = (uint16_t)(0x8000 + rn(3));
    uint16_t c[4];
    unsigned span = rn(4) == 0 ? 4000 : rn(3) == 0 ? 60 : 1400;
    for (unsigned k = 0; k < 4; k++) c[k] = (uint16_t)(1000 + rn(span));
    if (rn(30) == 0) c[2] = c[0], c[3] = c[1];
    fill_random(LINN(0x5860), 0x30);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x285c, FAR_CDECL, c[0], c[1], c[2], c[3]);
  }
}


/* ---- 7:0x302e planet_scanner_range ---- */

static void t_302e(void) {
  uint32_t planet = gblock(0x38 + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x302e0001u + 0x9e3779b9u * (it + 1);
    test_release();
    tech_world();
    for (int k = -1; k <= 3; k++)
      if (rn(2)) ((uint8_t *)LINN(ROW(k)))[0x4c] = 8; /* the race value that takes the square root path */
    uint16_t cur = (uint16_t)(0x5000 + rn(100)); /* the current player is replaced while it runs: a marker */
    DS_W(0x14c) = cur;
    for (unsigned o = 0; o < 4; o++) {
      uint32_t table = gblock(10 * 0x8d + 8);
      fill_random(LIN(table), 10 * 0x8d);
      for (unsigned d = 0; d < 10; d++) { uint16_t hull = (uint16_t)(0x1f + rn(8)); memcpy((uint8_t *)LIN(table) + d * 0x8d, &hull, 2); }
      memcpy(LINN((uint16_t)(0x010c + 4 * o)), &table, 4);
    }
    uint8_t *pl = LIN(planet);
    fill_random(pl, 0x38);
    uint16_t owner = (uint16_t)rn(4);
    if (rn(12) == 0) owner = 0xffff;
    memcpy(pl + 2, &owner, 2);
    pl[5] = (uint8_t)(rn(2) ? pl[5] | 2 : pl[5] & ~2);
    if (owner == 0xffff && (pl[5] & 2)) pl[5] &= (uint8_t)~2; /* no starbase table for the owner -1 */
    pl[0x2c] = (uint8_t)((pl[0x2c] & 0xf0) | rn(10)); /* a starbase design number is 0 to 9 */
    uint32_t pop = rn(5) == 0 ? 0 : rn(4) == 0 ? rn(0x0c000000u) : rn(5000);
    memcpy(pl + 0x28, &pop, 4);
    uint32_t parts = rnd();
    if (rn(3) == 0) parts |= 0x1f000;
    else if (rn(3) == 0) parts &= ~0x1f000u;
    memcpy(pl + 0x18, &parts, 4);
    fill_random(LINN(0x3a00), 8);
    uint16_t out = rn(5) ? 0x3a00 : 0;
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x302e, FAR_CDECL, LO(planet), HI(planet), out);
  }
}


/* ---- 7:0x294e find_nearest_object ---- */

static void t_294e(void) {
  uint32_t objs = gblock(8 * 0x12 + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x294e0001u + 0x9e3779b9u * (it + 1);
    test_release();
    /* a small grid of positions so that ties and exact hits are common */
    unsigned span = rn(4) == 0 ? 40 : rn(2) ? 3 : 8;
    uint16_t base = (uint16_t)(rn(8) == 0 ? 0x7ff0 + rn(20) : 1000 + rn(30)); /* some near the signed word limit */
    uint16_t px[6], py[6];
    for (unsigned k = 0; k < 6; k++) { px[k] = (uint16_t)(base + rn(span)); py[k] = (uint16_t)(base + rn(span)); }
    unsigned np = rn(8);
    for (unsigned k = 0; k < np; k++) {
      unsigned c = rn(6);
      DS_W((uint16_t)(0x31ba + 4 * k)) = px[c];
      DS_W((uint16_t)(0x31bc + 4 * k)) = py[c];
    }
    DS_W(0x007a) = (uint16_t)np;
    DS_W(0x014c) = (uint16_t)rn(4);
    unsigned nf = rn(7);
    uint8_t owners[6];
    uint8_t o = 0;
    for (unsigned k = 0; k < nf; k++) {
      if (rn(3) == 0 && o < 3) o++;
      owners[k] = o;
    }
    fleets_world(nf, owners);
    for (unsigned k = 0; k < nf; k++) {
      unsigned c = rn(6);
      memcpy(fleet_at(k) + 8, &px[c], 2);
      memcpy(fleet_at(k) + 10, &py[c], 2);
    }
    if (nf && rn(10) == 0) { /* a null entry ends the walk */
      uint32_t zero = 0;
      uint32_t array = 0;
      memcpy(&array, LINN(0x00ba), 4);
      memcpy((uint8_t *)LIN(MK_FP(DS_W(0x00bc), DS_W(0x00ba))) + 4 * rn(nf), &zero, 4);
      (void)array;
    }
    unsigned no = rn(10) == 0 ? 17 + rn(4) : rn(5);
    uint16_t ids[24];
    for (unsigned k = 0; k < no; k++) ids[k] = (uint16_t)(0x10 + k);
    map_objects((uint16_t)no, ids);
    for (unsigned k = 0; k < no; k++) {
      unsigned c = rn(6);
      uint8_t *ob = (uint8_t *)LIN(objs) + 0; (void)ob;
      uint8_t *rec = (uint8_t *)LIN(MK_FP(DS_W(0x1890), DS_W(0x188e))) + k * 0x12;
      memcpy(rec + 2, &px[c], 2);
      memcpy(rec + 4, &py[c], 2);
    }
    if (rn(20) == 0) DS_W(0x1892) = 0;
    unsigned nw = rn(5);
    DS_W(0x4b74) = (uint16_t)(rn(5) ? 2 : rn(3));
    DS_W(0x4bee) = (uint16_t)nw;
    uint32_t list = mklist(6, (uint8_t)nw);
    DS_W(0x4bf0) = LO(list);
    DS_W(0x4bf2) = HI(list);
    for (unsigned k = 0; k < nw; k++) {
      unsigned c = rn(6);
      uint8_t *wp = (uint8_t *)LIN(list) + 4 + k * 0x12;
      memcpy(wp, &px[c], 2);
      memcpy(wp + 2, &py[c], 2);
    }
    DS_W(0x4b88) = (uint16_t)rn(nw + 1);
    uint16_t mask = (uint16_t)rn(16);
    if (rn(3) == 0) mask |= 0x20;
    if (rn(6) == 0) mask |= 0x40;
    if (rn(6) == 0) mask |= 0x80;
    uint16_t x, y;
    if (rn(2)) { unsigned c = rn(6); x = px[c]; y = py[c]; }
    else { x = (uint16_t)(base + rn(span + 4) - 2); y = (uint16_t)(base + rn(span + 4) - 2); }
    if (no > 16) /* many map objects, the last the nearest: the number of the object is above 16 */
      for (unsigned k = 0; k < no; k++) {
        uint8_t *rec = (uint8_t *)LIN(MK_FP(DS_W(0x1890), DS_W(0x188e))) + k * 0x12;
        uint16_t ox = (uint16_t)(x + 5 * (no - k)), oy = y;
        memcpy(rec + 2, &ox, 2);
        memcpy(rec + 4, &oy, 2);
      }
    if (rn(8) == 0) { /* one thing at the far limit (30000, 10000: squared 10^9) or around the near radius */
      static const int16_t far_dx[] = {30000, 10000, -30000, -10000, 30000, 10000}, far_dy[] = {10000, 30000, 10000, 30000, -10000, -30000};
      int32_t dx, dy;
      if ((mask & 0x40) && rn(2)) {
        uint16_t a20[] = {0x14};
        int32_t r = (int16_t)o_call(SEL11, 0x0ab0, a20, 1);
        dx = r + (int32_t)rn(3) - 1;
        dy = 0;
        if (rn(2)) { int32_t t = dx; dx = dy; dy = t; }
      } else {
        unsigned c = rn(6);
        dx = far_dx[c];
        dy = far_dy[c];
      }
      uint16_t qx = (uint16_t)(x + dx), qy = (uint16_t)(y + dy);
      switch (rn(3)) {
        case 0: if (nf) { unsigned k = rn(nf); memcpy(fleet_at(k) + 8, &qx, 2); memcpy(fleet_at(k) + 10, &qy, 2); } break;
        case 1: if (no) { uint8_t *rec = (uint8_t *)LIN(MK_FP(DS_W(0x1890), DS_W(0x188e))) + rn(no) * 0x12; memcpy(rec + 2, &qx, 2); memcpy(rec + 4, &qy, 2); } break;
        default: if (np) { unsigned k = rn(np); DS_W((uint16_t)(0x31ba + 4 * k)) = qx; DS_W((uint16_t)(0x31bc + 4 * k)) = qy; } break;
      }
    }
    fill_random(LINN(0x3a00), 0x20);
    uint16_t out = rn(6) ? 0x3a00 : 0;
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x294e, FAR_CDECL, x, y, mask, out);
  }
}


/* ---- 7:0x49b6 stargate_jump_check_maybe ---- */

/* The world of the stargate checks: tech rows, design tables, starbase designs with gate items, 2 to 6 planets with positions in
 * px / py (the planet records and DS:0x31ba), the turn DS:0x82; returns the player `me` the fleets belong to. */
static unsigned gate_world(uint32_t starbases[4], unsigned it, uint16_t *me_out, uint16_t px[8], uint16_t py[8]) {
    tech_world();
    DS_W(0x14c) = (uint16_t)rn(4);
    if (it % 25 == 0) design_tables_world();
    for (unsigned o = 0; o < 4; o++)
      for (unsigned d = 0; d < 16; d++) {
        if (it % 25 == 0) { /* the fleets' designs: the part 7:0x4bde looks for in most */
          uint8_t *dd = (uint8_t *)LIN(g_dtab[o]) + d * 0x8d;
          dd[0x7a] = (uint8_t)(1 + rn(4));
          uint16_t cat = 0x1000;
          for (unsigned k = 0; k < dd[0x7a]; k++) {
            if (rn(5) == 0) continue;
            memcpy(dd + 0x3a + 4 * k, &cat, 2);
            dd[0x3a + 4 * k + 2] = 9;
            dd[0x3a + 4 * k + 3] = (uint8_t)(rn(5) ? 1 : 0);
          }
          uint16_t mass = (uint16_t)(rn(4) == 0 ? rn(30000) : rn(400));
          memcpy(dd + 0x28, &mass, 2);
        }
        uint8_t *d2 = (uint8_t *)LIN(starbases[o]) + d * 0x8d; /* starbase designs: stargates are category 0x200 items 0 to 6 */
        fill_random(d2, 0x8d);
        d2[0x7a] = (uint8_t)(1 + rn(3));
        for (unsigned k = 0; k < 16; k++) {
          uint16_t cat = rn(3) ? 0x200 : 0x100;
          uint8_t item = (uint8_t)(rn(8) == 0 ? rn(9) + 7 : rn(7)), count = (uint8_t)(rn(4) == 0 ? 0 : 1 + rn(3));
          memcpy(d2 + 0x3a + 4 * k, &cat, 2);
          d2[0x3a + 4 * k + 2] = item;
          d2[0x3a + 4 * k + 3] = count;
        }
      }
    unsigned np = 2 + rn(5);
    int16_t ids[8];
    for (unsigned k = 0; k < np; k++) ids[k] = (int16_t)k;
    planets((uint16_t)np, (uint16_t)np, ids);
    g_watch_table = 0;
    uint16_t me = (uint16_t)rn(4);
    uint16_t turn = (uint16_t)(2 + rn(5));
    DS_W(0x0082) = turn;
    for (unsigned k = 0; k < np; k++) {
      px[k] = (uint16_t)(1000 + rn(rn(3) ? 40 : 1500));
      py[k] = (uint16_t)(1000 + rn(rn(3) ? 40 : 1500));
      DS_W((uint16_t)(0x31ba + 4 * k)) = px[k];
      DS_W((uint16_t)(0x31bc + 4 * k)) = py[k];
      uint8_t *pl = rec_at((uint16_t)k);
      uint16_t owner = (uint16_t)(rn(2) ? me : rn(6) == 0 ? 0xffff : rn(4));
      memcpy(pl + 2, &owner, 2);
      pl[5] = (uint8_t)(rn(4) == 0 ? (pl[5] & ~2) : (pl[5] | 2));
      pl[0x2c] = (uint8_t)((pl[0x2c] & 0xf0) | rn(16));
      uint16_t t = (uint16_t)(rn(2) ? turn : rn(8));
      memcpy(pl + 0x32, &t, 2);
    }
  *me_out = me;
  return np;
}
static void t_49b6(void) {
  uint32_t fleet = gblock(0x7c + 8);
  uint32_t starbases[4];
  for (unsigned o = 0; o < 4; o++) {
    starbases[o] = gblock(16 * 0x8d + 8);
    memcpy(LINN((uint16_t)(0x010c + 4 * o)), &starbases[o], 4);
  }
  test_mark();
  for (unsigned it = 0; it < 5000; it++) {
    g_rng = 0x49b60001u + 0x9e3779b9u * (it + 1);
    test_release();
    uint16_t me, px[8], py[8];
    unsigned np = gate_world(starbases, it, &me, px, py);
    uint8_t *f = LIN(fleet);
    fill_random(f, 0x7c);
    memcpy(f + 2, &me, 2);
    for (unsigned d = 0; d < 16; d++) {
      int16_t ships = (int16_t)(rn(3) == 0 ? 0 : rn(5) == 0 ? (int)(0 - rn(3)) : (int)(1 + rn(5)));
      if (rn(2) && d > 3) ships = 0;
      memcpy(f + 0x0c + 2 * d, &ships, 2);
    }
    for (unsigned c = 0; c < 4; c++) {
      int32_t cargo = (int32_t)(rn(3) == 0 ? 0 : rn(8) == 0 ? (int)(0 - rn(5)) : (int)rn(500));
      memcpy(f + 0x4c + 4 * c, &cargo, 4);
    }
    uint32_t pa, pb;
    {
      unsigned a = rn(np), b = rn(np);
      pa = rn(8) == 0 ? rnd() : (uint32_t)px[a] | ((uint32_t)py[a] << 16);
      pb = rn(8) == 0 ? rnd() : (uint32_t)px[b] | ((uint32_t)py[b] << 16);
    }
    if (np >= 2 && rn(5) == 0) {
      /* two planets of the fleet's owner with gates, the second exactly 5 * the first gate's range away: 7:0x0e10 answers 0 */
      unsigned a = rn(np), b = (a + 1) % np;
      {
        uint8_t *sd = (uint8_t *)LIN(starbases[me]); /* starbase design 0 of the owner: a gate in its first slot */
        uint16_t cat = 0x200;
        memcpy(sd + 0x3a, &cat, 2);
        sd[0x3a + 2] = (uint8_t)rn(7);
        sd[0x3a + 3] = 1;
        sd[0x7a] = 1;
      }
      for (unsigned k = 0; k < 2; k++) {
        uint8_t *pl = rec_at((uint16_t)(k ? b : a));
        memcpy(pl + 2, &me, 2);
        pl[5] |= 2;
        pl[0x2c] &= 0xf0; /* starbase design 0 */
      }
      for (unsigned d = 0; d < 16; d++) { /* light designs, so that no design is too heavy for the gate */
        uint16_t mass = (uint16_t)rn(40);
        memcpy((uint8_t *)LIN(g_dtab[me]) + d * 0x8d + 0x28, &mass, 2);
      }
      uint32_t pla = MK_FP(HI(g_tab), (uint16_t)(LO(g_tab) + a * 0x38));
      uint16_t arg[] = {LO(pla), HI(pla)};
      int16_t gate = (int16_t)o_call(SEL7, 0x0af8, arg, 2);
      if (gate >= 0 && gate < 7) {
        uint16_t range;
        memcpy(&range, LIN(MK_FP(SEG_SEL(2), (uint16_t)(0x000f + gate * 0x38 + 0x36))), 2);
        int32_t v = (int16_t)range;
        if (v == -1) v = 8000;
        if (v > 0 && v < 4000) {
          unsigned mode = rn(4);
          int32_t first_loss = v; /* the smallest distance at which 7:0x0e10 reports a loss above 0 */
          while ((10000 - (5 * v - first_loss) * 2500 / v) / 100 <= 0) first_loss++;
          int32_t dist = mode == 0 ? 5 * v : mode == 1 ? first_loss - 1 : mode == 2 ? first_loss : 6 * v + 3;
          if (mode == 3) { /* only one design, with a negative count: it still counts, and the gate is out of range */
            for (unsigned d = 0; d < 16; d++) { int16_t zero = 0; memcpy(f + 0x0c + 2 * d, &zero, 2); }
            int16_t neg = (int16_t)(0 - 1 - rn(3));
            memcpy(f + 0x0c + 2 * rn(4), &neg, 2);
          }
          px[b] = (uint16_t)(px[a] + dist);
          py[b] = py[a];
          DS_W((uint16_t)(0x31ba + 4 * b)) = px[b];
          DS_W((uint16_t)(0x31bc + 4 * b)) = py[b];
          pa = (uint32_t)px[a] | ((uint32_t)py[a] << 16);
          pb = (uint32_t)px[b] | ((uint32_t)py[b] << 16);
          if (rn(3) == 0) pb = (uint32_t)(uint16_t)(px[b] + (rn(2) ? 1 : -1)) | ((uint32_t)py[b] << 16);
        }
      }
    }
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x49b6, FAR_CDECL, LO(fleet), HI(fleet), (uint16_t)pa, (uint16_t)(pa >> 16), (uint16_t)pb, (uint16_t)(pb >> 16));
  }
}


/* ---- 7:0x2668 route_time_text ---- */

static void t_2668(void) {
  uint32_t fleet = gblock(0x7c + 8);
  uint32_t starbases[4];
  for (unsigned o = 0; o < 4; o++) {
    starbases[o] = gblock(16 * 0x8d + 8);
    memcpy(LINN((uint16_t)(0x010c + 4 * o)), &starbases[o], 4);
  }
  test_mark();
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x26680001u + 0x9e3779b9u * (it + 1);
    test_release();
    uint16_t me, px[8], py[8];
    unsigned np = gate_world(starbases, it, &me, px, py);
    for (unsigned k = 0; k < np && rn(2); k++) { /* planets of the player with gates: the checks of 7:0x49b6 then pass */
      uint8_t *pl = rec_at((uint16_t)k);
      memcpy(pl + 2, &me, 2);
      pl[5] |= 2;
    }
    uint8_t *f = LIN(fleet);
    fill_random(f, 0x7c);
    memcpy(f + 2, &me, 2);
    for (unsigned d = 0; d < 16; d++) {
      int16_t ships = (int16_t)(rn(3) == 0 ? 0 : 1 + rn(5));
      memcpy(f + 0x0c + 2 * d, &ships, 2);
    }
    uint32_t list = mklist(8, 6);
    memcpy(f + 0x64, &list, 4);
    unsigned legs = rn(8) == 0 ? 0 : 1 + rn(5);
    for (unsigned k = 0; k < 7; k++) {
      uint8_t *wp = (uint8_t *)LIN(list) + 4 + k * 0x12;
      unsigned c = rn(np);
      uint16_t x = rn(3) ? px[c] : (uint16_t)(1000 + rn(rn(2) ? 60 : 1500)), y = rn(3) ? py[c] : (uint16_t)(1000 + rn(rn(2) ? 60 : 1500));
      memcpy(wp, &x, 2);
      memcpy(wp + 2, &y, 2);
      unsigned nibble = rn(3) == 0 ? 11 + rn(5) : rn(11);
      if (rn(12) == 0) nibble = 0;
      wp[6] = (uint8_t)((rnd() & 0x0f) | (nibble << 4));
    }
    fill_random(LINN(0x3a00), 0x40);
    uint16_t hdc = rn(2) ? g_dc : 0, singular = (uint16_t)rn(2);
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x2668, FAR_CDECL, hdc, LO(fleet), HI(fleet), 0x3a00, (uint16_t)legs, singular);
  }
}


/* ---- 7:0x336a design_ratings_maybe ---- */

static void t_336a(void) {
  uint32_t design = gblock(0x8d + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 4000; it++) {
    g_rng = 0x336a0001u + 0x9e3779b9u * (it + 1);
    tech_world();
    for (int k = -1; k <= 3; k++)
      if (rn(2)) ((uint8_t *)LINN(ROW(k)))[0x4c] = 9; /* the race value that starts the sums from the player's byte */
    uint8_t *d = LIN(design);
    rating_design(d);
    uint16_t hull = (uint16_t)(rn(2) ? 4 + rn(3) : rn(10));
    memcpy(d, &hull, 2);
    if (rn(3) == 0) { /* the special items and the pairs that have their own weights */
      for (unsigned k = 0; k < 16; k++) {
        static const struct { uint16_t cat; uint8_t item; } sp[] = {{2, 5}, {2, 6}, {2, 0xe}, {8, 9}, {0x10, 0x12}, {4, 6}, {0x800, 0xf}, {2, 1}, {2, 2}, {2, 3}};
        unsigned c = rn(sizeof sp / sizeof sp[0]);
        if (rn(2)) { memcpy(d + 0x3a + 4 * k, &sp[c].cat, 2); d[0x3a + 4 * k + 2] = sp[c].item; }
      }
    }
    DS_W(0x0080) = (uint16_t)(rn(2) ? 8 : 0) | (uint16_t)rn(8);
    int16_t owner = (int16_t)((int)rn(5) - 1);
    fill_random(LINN(0x3a00), 0x20);
    uint16_t second = rn(5) ? 0x3a00 : 0, limit = rn(5) ? 0x3a04 : 0, flags = rn(5) ? 0x3a08 : 0;
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x336a, FAR_CDECL, LO(design), HI(design), (uint16_t)owner, second, limit, flags);
  }
}


/* ---- 7:0x3832 player_score_maybe ---- */

static void t_3832(void) {
  enum { MAXP = 8, MAXF = 6 };
  uint32_t sbtab[4];
  for (unsigned o = 0; o < 4; o++) {
    sbtab[o] = gblock(10 * 0x8d + 8);
    memcpy(LINN((uint16_t)(0x010c + 4 * o)), &sbtab[o], 4);
  }
  test_mark();
  for (unsigned it = 0; it < 3000; it++) {
    g_rng = 0x38320001u + 0x9e3779b9u * (it + 1);
    test_release();
    tech_world();
    uint16_t player = (uint16_t)rn(4);
    for (int k = 0; k <= 3; k++) {
      uint8_t *row = LINN(ROW(k));
      for (unsigned t = 0; t < 6; t++) row[0x1a + t] = (uint8_t)(rn(8) == 0 ? (int8_t)(0 - (int)rn(3)) : (int8_t)rn(14));
      row[0x54] = (uint8_t)(rn(3) == 0 ? row[0x54] | 1 : row[0x54] & ~1);
    }
    for (unsigned o = 0; o < 4; o++) {
      fill_random(LIN(sbtab[o]), 10 * 0x8d);
      for (unsigned d = 0; d < 10; d++) { uint16_t hull = (uint16_t)rn(0x25); memcpy((uint8_t *)LIN(sbtab[o]) + d * 0x8d, &hull, 2); }
    }
    if (it % 20 == 0) design_tables_world();
    for (unsigned o = 0; o < 4; o++)
      for (unsigned d = 0; d < 16; d++) random_design((uint8_t *)LIN(g_dtab[o]) + d * 0x8d, rn(5) == 0);
    unsigned np = rn(MAXP + 1);
    int16_t ids[MAXP];
    for (unsigned k = 0; k < np; k++) ids[k] = (int16_t)k;
    planets((uint16_t)np, (uint16_t)np, ids);
    g_watch_table = g_tab;
    for (unsigned k = 0; k < np; k++) {
      uint8_t *pl = rec_at((uint16_t)k);
      uint16_t owner = (uint16_t)(rn(2) ? player : rn(5));
      memcpy(pl + 2, &owner, 2);
      uint32_t pop = rn(6) == 0 ? 0 : rn(8) == 0 ? rnd() : rn(8) == 0 ? 0xffffff00u + rn(256) : rn(20000);
      memcpy(pl + 0x28, &pop, 4);
      pl[5] = (uint8_t)(rn(2) ? pl[5] | 2 : pl[5] & ~2);
      pl[0x2c] = (uint8_t)((pl[0x2c] & 0xf0) | rn(10));
    }
    unsigned nf = rn(MAXF + 1);
    uint8_t owners[MAXF];
    for (unsigned k = 0; k < nf; k++) owners[k] = (uint8_t)(rn(2) ? player : rn(4));
    fleets_world(nf, owners);
    g_watch_table = g_tab;
    for (unsigned k = 0; k < nf; k++) {
      uint8_t *f = fleet_at(k);
      memcpy(f + 2, &(uint16_t){owners[k]}, 2);
      f[5] = (uint8_t)(rn(4) == 0 ? f[5] | 4 : f[5] & ~4);
      for (unsigned d = 0; d < 16; d++) {
        int16_t ships = (int16_t)(rn(3) == 0 ? 0 : rn(10) == 0 ? (int)(0 - rn(3)) : rn(5) == 0 ? (int)rn(30000) : (int)(1 + rn(30)));
        memcpy(f + 0x0c + 2 * d, &ships, 2);
      }
    }
    if (nf && rn(12) == 0) { uint32_t zero = 0; memcpy((uint8_t *)LIN(MK_FP(DS_W(0x00bc), DS_W(0x00ba))) + 4 * rn(nf), &zero, 4); }
    stub_ret(S_4DE8, (uint16_t)(rn(4) == 0 ? rnd() : rn(2000)), 0x5555);
    stub_ret(S_216E, (uint16_t)(rn(3) == 0 ? rn(12) : rnd()), 0x2222);
    fill_random(LINN(0x3a00), 0x20);
    uint16_t out = rn(5) ? 0x3a00 : 0;
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x3832, FAR_CDECL, player, out);
  }
}


/* ---- 7:0x46fc planet_population_change ---- */

static void t_46fc(void) {
  uint32_t planet = gblock(0x38 + 8);
  test_mark();
  g_watch_table = 0;
  g_watch_obj = 0;
  g_watch_fleet = 0;
  for (unsigned it = 0; it < 8000; it++) {
    g_rng = 0x46fc0001u + 0x9e3779b9u * (it + 1);
    uint8_t *pl = LIN(planet);
    fill_random(pl, 0x38);
    uint16_t owner = (uint16_t)(rn(10) == 0 ? 0xffff : rn(4));
    memcpy(pl + 2, &owner, 2);
    memcpy(pl, &(uint16_t){(uint16_t)rn(300)}, 2);
    /* the capacity, the colonists and the rate, steered around the thresholds */
    int32_t cap = rn(12) == 0 ? 0x7fffffff - (int32_t)rn(30) : (int32_t)(1 + rn(rn(3) ? 2000 : 200000));
    int32_t pop;
    switch (rn(9)) {
      case 0: pop = 0; break;
      case 1: pop = cap; break;
      case 2: pop = (int32_t)((uint32_t)cap + rn(14) - 2); break;
      case 3: pop = (int32_t)((uint32_t)(cap / 4) + rn(5) - 2); break;
      case 4: pop = (int32_t)rn(cap > 0 ? (uint32_t)cap * 2 : 5); break;
      case 5: pop = (int32_t)rnd(); break;
      case 6: pop = (int32_t)((uint32_t)cap + rn(40) * (uint32_t)(cap / 40 + 1)); break;
      default: pop = (int32_t)rn((uint32_t)cap + 1); break;
    }
    if (cap <= 1 && pop > 0) pop = 0 + (int32_t)rn(1); /* 9:0x48cc answers at least 1 for a planet with colonists */
    memcpy(pl + 0x28, &pop, 4);
    pl[0x14] = (uint8_t)(rn(3) == 0 ? rn(256) : rn(100));
    int16_t rate = (int16_t)(rn(3) == 0 ? (int)rn(41) - 20 : rn(5) == 0 ? (int)(0 - rn(30000)) : (int)rn(2000));
    int16_t growth = (int16_t)(rn(4) == 0 ? (int)rn(300) - 100 : (int)rn(30));
    bool at_limit = rn(10) == 0;
    if (at_limit) { /* (growth / 100) * pop lands exactly on 10^7, the limit of the rounding rule; growth not a multiple of 100 */
      static const int32_t ks[] = {10, 20, 25, 40, 50, 80, 100, 125, 200, 250};
      int32_t k = ks[rn(10)];
      pop = 10000000 / k;
      cap = pop * 8;
      rate = (int16_t)(10 * k + 5);
      growth = 10;
      memcpy(pl + 0x28, &pop, 4);
      *(uint8_t *)LINN(0x0790) = 0;
    }
    stub_ret(S_474C, (uint16_t)rate, 0x7777);
    stub_ret(S_48CC, (uint16_t)cap, (uint16_t)((uint32_t)cap >> 16));
    stub_ret(S_41D4, (uint16_t)growth, 0x8888);
    if (!at_limit) *(uint8_t *)LINN(0x0790) = (uint8_t)rnd();
    for (int k = -1; k <= 3; k++) ((uint8_t *)LINN(ROW(k)))[0x54] = (uint8_t)rnd();
    fill_random(LINN((uint16_t)(harness_stack_top() - 0x200)), 0x1e0);
    DIFF(7, 0x46fc, FAR_CDECL, LO(planet), HI(planet), (uint16_t)rn(2));
  }
}

static void timed(const char *tag, void (*fn)(void)) {
  time_t t0 = time(NULL);
  fn();
  if (getenv("SEG07_TIMES")) {
    size_t m = 0x100000u;
    for (unsigned d = 8; d < 8192u * 8u; d += 8) {
      if (!(mem_gdt()[d + 5] & 0x80)) continue;
      size_t e = (size_t)desc_base((uint16_t)d) + desc_limit((uint16_t)d) + 1u;
      if (e > m) m = e;
    }
    fprintf(stderr, "time %s %lds arena_end %zu\n", tag, (long)(time(NULL) - t0), m);
  }
}

int main(void) {
  g_only = getenv("SEG07_ONLY");
  if (harness_load(EXE) != 0) {
    fprintf(stderr, "harness_load failed\n");
    return 1;
  }
  kernel_register();
  if (gdi_init() != 0 || user_init() != 0) {
    fprintf(stderr, "gdi/user init failed\n");
    return 1;
  }
  gdi_register();
  user_register();
  mem_local_init(harness_stack_top(), (uint16_t)(harness_stack_top() + 8192u)); /* the string table helpers (8:0x8df4, 8:0x8b56) use LocalAlloc */
  g_dc = gdi_create_screen_dc();
  CHECK(g_dc != 0);
  g_stub_blk = gblock(STUB_BLKSZ);
  CHECK_EQ(LO(g_stub_blk), 0);
  *(uint16_t *)LIN(g_stub_blk) = STUB_LOG0;
  /* The functions of segment 9 below are C now, but these scenarios build planets and fleets from scratch that the real ones cannot run on (a divide
   * error, a bad selector). Their doubles stay; the real calls between the two segments are compared by test_seg09.c and test_golden_turn.c. */
  stub_install(9, 0x5db4, S_5DB4, 3);
  stub_install(32, 0x5308, S_5308, 2);
  stub_install(31, 0x61b0, S_61B0, 0);
  stub_install(9, 0x6078, S_6078, 3);
  stub_install(10, 0x26b2, S_26B2, 2);
  stub_install(9, 0x2ed8, S_2ED8, 2);
  stub_install(11, 0x62f2, S_62F2, 2);
  stub_install(11, 0x506c, S_506C, 3);
  stub_install(30, 0x216e, S_216E, 8);
  stub_install(9, 0x59d2, S_59D2, 3);
  stub_install(11, 0x4eaa, S_4EAA, 2);
  stub_install(9, 0x5768, S_5768, 1);
  stub_install(9, 0x5798, S_5798, 1);
  stub_install(9, 0x1586, S_1586, 1);
  stub_install(9, 0x4d56, S_4D56, 4);
  stub_install(9, 0x4de8, S_4DE8, 3);
  stub_install(9, 0x474c, S_474C, 3);
  stub_install(9, 0x48cc, S_48CC, 2);
  stub_install(28, 0x41d4, S_41D4, 1);
  stub_install(10, 0x6c1c, S_6C1C, 2);
  stub_install(10, 0x796c, S_796C, 2);
  if (want("01e4")) timed("01e4", t_01e4);
  if (want("01a0")) timed("01a0", t_01a0);
  if (want("0092")) timed("0092", t_0092);
  if (want("0358")) timed("0358", t_0358);
  if (want("0000")) timed("0000", t_0000);
  if (want("0598")) timed("0598", t_0598);
  if (want("063e")) timed("063e", t_063e);
  if (want("079e")) timed("079e", t_079e);
  if (want("09ae")) timed("09ae", t_09ae);
  if (want("0a0e")) timed("0a0e", t_0a0e);
  if (want("0af8")) timed("0af8", t_0af8);
  if (want("0b84")) timed("0b84", t_0b84);
  if (want("0d6a")) timed("0d6a", t_0d6a);
  if (want("13f4")) timed("13f4", t_13f4);
  if (want("14a8")) timed("14a8", t_14a8);
  if (want("168e")) timed("168e", t_168e);
  if (want("153e")) timed("153e", t_153e);
  if (want("147a")) timed("147a", t_147a);
  if (want("1796")) timed("1796", t_1796);
  if (want("11d0")) timed("11d0", t_11d0);
  if (want("17d2")) timed("17d2", t_17d2);
  if (want("1d36")) timed("1d36", t_1d36);
  if (want("1cce")) timed("1cce", t_1cce);
  if (want("1d70")) timed("1d70", t_1d70);
  if (want("1f2e")) timed("1f2e", t_1f2e);
  if (want("213c")) timed("213c", t_213c);
  if (want("250a")) timed("250a", t_250a);
  if (want("2230")) timed("2230", t_2230);
  if (want("0262")) timed("0262", t_0262);
  if (want("28ea")) timed("28ea", t_28ea);
  if (want("27e4")) timed("27e4", t_27e4);
  if (want("3b60")) timed("3b60", t_3b60);
  if (want("3ec2")) timed("3ec2", t_3ec2);
  if (want("2ffe")) timed("2ffe", t_2ffe);
  if (want("3726")) timed("3726", t_3726);
  if (want("4d22")) timed("4d22", t_4d22);
  if (want("4dcc")) timed("4dcc", t_4dcc);
  if (want("4eca")) timed("4eca", t_4eca);
  if (want("3b9e")) timed("3b9e", t_3b9e);
  if (want("3cd4")) timed("3cd4", t_3cd4);
  if (want("3ef4")) timed("3ef4", t_3ef4);
  if (want("411a")) timed("411a", t_411a);
  if (want("4c90")) timed("4c90", t_4c90);
  if (want("42c8")) timed("42c8", t_42c8);
  if (want("46fc")) timed("46fc", t_46fc);
  if (want("3832")) timed("3832", t_3832);
  if (want("336a")) timed("336a", t_336a);
  if (want("2668")) timed("2668", t_2668);
  if (want("49b6")) timed("49b6", t_49b6);
  if (want("294e")) timed("294e", t_294e);
  if (want("302e")) timed("302e", t_302e);
  if (want("285c")) timed("285c", t_285c);
  if (want("32a6")) timed("32a6", t_32a6);
  if (want("31a2")) timed("31a2", t_31a2);
  if (want("2dbe")) timed("2dbe", t_2dbe);
  if (want("4bde")) timed("4bde", t_4bde);
  if (want("25ce")) timed("25ce", t_25ce);
  if (want("1bca")) timed("1bca", t_1bca);
  if (want("1c00")) timed("1c00", t_1c00);
  if (want("1902")) timed("1902", t_1902);
  if (want("1a70")) timed("1a70", t_1a70);
  if (want("0526")) timed("0526", t_0526);
  int rc = difftest_summary();
  harness_shutdown();
  return rc | TEST_DONE();
}
