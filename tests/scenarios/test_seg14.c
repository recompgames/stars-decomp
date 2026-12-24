/* Segment 14 (reading and writing the game files) DIFF against the original machine code. The game is started and plays some turns, so that its files are there
 * (see live.h). For 14:0x0508 the files are taken apart into their blocks with the original's own reader, changed, and written again with its writer. No test
 * doubles, but for the catch point (let_files_throw). */
#include "live.h"

#include <time.h>

#include "runtime/dialog.h"
#include "src/ui.h"

static const LiveTarget targets[] = {
    {0x0000, 4}, {0x0370, 2}, {0x0508, 2}, {0x1f0c, 5}, {0x235e, 2}, {0x271a, 5}, {0x27d4, 0}, {0x2898, 5}, {0x2908, 0},
    {0x2992, 0}, {0x2bb4, 2}, {0x2c60, 1}, {0x2c7c, 2}, {0x2caa, 3}, {0x2f40, 1}, {0x2f88, 3}, {0x305a, 0}, {0x30d8, 1}, {0x3100, 2},
    {0x31c2, 0}, {0x31da, 3}, {0x3244, 2}, {0x32a0, 2}, {0x342a, 3}, {0x35b0, 3}, {0x441e, 1}, {0x444e, 1}, {0x4926, 4}, {0x4c86, 2},
    {0x4fa2, 2}, {0x5028, 3}, {0x50d6, 3}, {0x51cc, 4}, {0x52bc, 2}, {0x538c, 3},
    {0x53f8, 3}, {0x54ea, 4}, {0x579a, 4}, {0x5836, 3}, {0x5872, 1}, {0x58e4, 1}, {0x5d44, 1}, {0x6340, 1}, {0x6bc0, 1}, {0x71a4, 1},
};

static void play(void)
{
  live_new_game(3, 0, 41);
  live_play_turns(3, 12);
}

enum { BLOCK = 0x4db2, HEADER = 0x2910, HANDLE = 0x09e2, NOBODYS = 0xffff, ROW = 0xc0, PLAYERS = 0x5a64 };
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }
static uint16_t lo(uint32_t at) { return (uint16_t)at; }
static uint16_t hi(uint32_t at) { return (uint16_t)(at >> 16); }
static uint32_t block_of(uint32_t size) { return GlobalLock(GlobalAlloc(0x42, size)); }

/* ---- files as lists of blocks ---- */

typedef struct { uint16_t type, size; bool raw; uint8_t data[1024]; } Block;
typedef struct { unsigned count; Block *block; } Blocks;
enum { MOST_BLOCKS = 4000 };

static void read_blocks(const char *name, Blocks *b)
{
  if (b->block == NULL) b->block = calloc(MOST_BLOCKS, sizeof *b->block);
  b->count = 0;
  const uint8_t *data;
  size_t size, at = 0;
  CHECK(vfs_get(name, &data, &size) == 0);
  strcpy((char *)LINN(room(0)), name);
  (void)rt_call_orig(14, 0x3100, FAR_CDECL, 2, room(0), 0x20);
  while (at < size && b->count < MOST_BLOCKS) {
    Block *k = &b->block[b->count++];
    (void)rt_call_orig(14, 0x305a, FAR_CDECL, 0);
    *k = (Block){.type = BLOCK_TYPE(DS_W(HEADER)), .size = BLOCK_SIZE(DS_W(HEADER))};
    memcpy(k->data, LINN(BLOCK), k->size);
    at += 2u + k->size;
    if (k->type != BLK_GAME_HEADER) continue;
    k = &b->block[b->count++]; /* the planets of the universe file follow without a header */
    *k = (Block){.size = (uint16_t)(4 * *(uint16_ua *)(k[-1].data + 0xa)), .raw = true};
    (void)rt_call_orig(14, 0x31da, FAR_CDECL, 3, BLOCK, MEM_SEL_DGROUP, k->size);
    memcpy(k->data, LINN(BLOCK), k->size);
    at += k->size;
  }
  (void)rt_call_orig(14, 0x31c2, FAR_CDECL, 0);
}
static void write_blocks(const char *name, const Blocks *b)
{
  strcpy((char *)LINN(room(0)), name);
  (void)rt_call_orig(14, 0x3100, FAR_CDECL, 2, room(0), 0x1012);
  for (unsigned n = 0; n < b->count; n++) {
    const Block *k = &b->block[n];
    memcpy(LINN(BLOCK), k->data, k->size);
    if (k->raw) (void)rt_call_orig(14, 0x5836, FAR_CDECL, 3, BLOCK, MEM_SEL_DGROUP, k->size);
    else (void)rt_call_orig(14, 0x579a, FAR_CDECL, 4, k->type, k->size, BLOCK, MEM_SEL_DGROUP);
  }
  (void)rt_call_orig(14, 0x31c2, FAR_CDECL, 0);
}
static void copy_blocks(Blocks *to, const Blocks *from)
{
  if (to->block == NULL) to->block = calloc(MOST_BLOCKS, sizeof *to->block);
  to->count = from->count;
  memcpy(to->block, from->block, from->count * sizeof *from->block);
}
/* 14:0x271a copies 32 bytes of a packed name's buffer, more than the text: bytes that calls left on the stack, return addresses among them, and those differ
 * under the harness (docs/CONVENTIONS.md rule d). So the plans in the files of 14:0x0508 get plain names; the packed ones are tested on 14:0x271a itself. */
static void plain_plan_names(Blocks *b)
{
  for (unsigned n = 0; n < b->count; n++) {
    Block *k = &b->block[n];
    if (k->type != BLK_BATTLE_PLAN || k->data[4] == 0) continue;
    k->data[4] = 0;
    k->size = (uint16_t)(5 + 1 + snprintf((char *)k->data + 5, 32, "Plan %u", n));
  }
}
static void plain_files(void)
{
  static Blocks b;
  static const char *const names[] = {"LIVE.hst", "LIVE.m1", "LIVE.m2", "LIVE.m3"};
  for (unsigned n = 0; n < 4; n++) {
    const uint8_t *data;
    size_t size;
    if (vfs_get(names[n], &data, &size) != 0) continue;
    read_blocks(names[n], &b);
    plain_plan_names(&b);
    write_blocks(names[n], &b);
  }
}
static uint16_t g_answer;
static bool answer_dialog(void)
{
  HWND16 box;
  int buttons, first;
  RECT16 places[3], icon, text;
  uint16_t ids[3];
  if (user_msgbox_info(&box, &buttons, places, ids, &first, &icon, &text)) return PostMessage(box, WM_KEYDOWN, VK_RETURN, 0) != 0;
  uint16_t window = GetActiveWindow();
  return window != 0 && PostMessage(window, WM_COMMAND, g_answer, 0) != 0;
}
static uint8_t *row(unsigned player) { return LINN(PLAYERS + player * ROW); }
static void close_game(void)
{
  DS_W(0x7e) = 0; /* nothing to save */
  (void)rt_call_orig(14, 0x2992, FAR_CDECL, 0);
}
static void load(const char *extension)
{
  strcpy((char *)LINN(room(100)), "LIVE");
  strcpy((char *)LINN(room(200)), extension);
  close_game();
  (void)rt_call_orig(14, 0x0508, FAR_CDECL, 2, room(100), room(200));
}

/* An orders file for every player: when it is missing, 9:0x78a0 in C cannot catch the error that the original's code throws. */
static void write_orders(void)
{
  uint16_t player = DS_W(0x14c);
  DS_W(0x14c) = NOBODYS;
  for (uint16_t p = 0; p < 3; p++) (void)rt_call_orig(9, 0x7d1e, FAR_CDECL, 2, 0x5764, p);
  DS_W(0x14c) = player;
}

/* ---- one record at a time ---- */

/* A plain name as the files have it: a 0 and the text. Answers its size. */
static uint16_t some_name(uint8_t *at)
{
  static const char *const names[] = {"Long Range Scout", "x", "", "Armed Probe 77", "Santa Maria"};
  const char *name = names[rn(5)];
  *at = 0;
  strcpy((char *)at + 1, name);
  return (uint16_t)(strlen(name) + 2);
}

static void designs(void)
{
  uint32_t table = block_of(16 * sizeof(struct ShipDesign)), record = block_of(512);
  for (unsigned i = 0; i < 900; i++) {
    uint8_t *r = LIN(record);
    memset(r, 0, 512);
    uint16_t hull = (uint16_t)rn(37);
    unsigned slots = rn(17);
    r[0] = (uint8_t)(rn(4) ? 7 : rn(9));
    r[1] = (uint8_t)(rnd() & 0xfd);
    if (hull >= 32) r[1] = (uint8_t)((r[1] & ~0x7c) | (16 + rn(10)) << 2);
    else r[1] &= 0xbf;
    r[2] = (uint8_t)hull;
    r[3] = (uint8_t)(rn(3) ? rn(150) : rn(256));
    *(uint16_ua *)(r + 4) = (uint16_t)rnd();
    uint8_t *text = r + 6;
    if (r[0] == 7) {
      r[6] = (uint8_t)slots;
      for (unsigned n = 7; n < 17; n++) r[n] = (uint8_t)rnd();
      uint32_t hull_at = rt_call_orig(2, 0x507c, FAR_CDECL, 1, hull);
      const struct ShipDesign *h = LIN(hull_at);
      for (unsigned n = 0; n < slots; n++) {
        struct DesignSlot *s = (struct DesignSlot *)(r + 17 + 4 * n);
        uint16_t fits = h->slots[n].category;
        do s->category = (uint16_t)(1u << rn(13));
        while (fits != 0 && (fits & s->category) == 0 && rn(20) != 0);
        s->item = (uint8_t)rn(10);
        s->count = (uint8_t)(rn(4) == 0 ? 0 : rn(3) ? 1 : rn(20));
      }
      text = r + 17 + 4 * slots;
    }
    if (rn(2)) {
      uint8_t *from = LIN(DS_D(0xbe)); /* a packed name, from a record that the original writes */
      struct ShipDesign copy;
      memcpy(&copy, from, sizeof copy);
      uint32_t work = record + 300;
      memcpy(LIN(work), &copy, sizeof copy);
      DS_W(room(0x2f0)) = room(0x300);
      (void)rt_call_orig(14, 0x342a, FAR_CDECL, 3, lo(work), hi(work), room(0x2f0));
      const uint8_t *w = LINN(room(0x300));
      memcpy(text, w + 17 + 4 * w[6], 33);
    } else {
      some_name(text);
    }
    struct ShipDesign *d = LIN(table);
    for (unsigned n = 0; n < 16; n++) {
      d[n].flags = (uint8_t)((rn(3) ? 0 : 2) | (rn(2) ? 0x80 : 0));
      d[n].version = (uint8_t)(rn(2) ? 7 : rn(9));
      d[n].hull = rn(2) ? hull : (uint16_t)rn(32);
      d[n].picture = r[3];
      d[n].slot_count = (uint8_t)rn(10);
      memset(d[n].slots, 0, sizeof d[n].slots);
    }
    DS_W(0x14c) = rn(3) ? NOBODYS : 0;
    DIFF(14, 0x0000, FAR_CDECL, lo(record), hi(record), lo(table), hi(table));
  }
  DS_W(0x14c) = 0;
}

static void players(void)
{
  LIVE_FOR(0x0370, 3, LM_ALL) {
    uint8_t *r = LINN(LA(1));
    if (g_live_rep == 1) DS_W(0x772) = 0x26c0;
    if (g_live_rep == 2) {
      static const char plain[] = "\0Rabbitoid\0\0Rabbitoids";
      memcpy(r + ((r[6] & 7) == 7 ? 0x71 + r[0x70] : 8), plain, sizeof plain);
    }
    if (g_live_rep == 3) r[6] &= 0xf8, r[8] = 0, strcpy((char *)r + 9, "robotoid"), DS_W(0x772) = 0x26c0;
    DIFF(14, 0x0370, FAR_CDECL, LA2);
  }
}

static void some_planet_block(uint16_t id, uint16_t owner)
{
  uint8_t *b = LINN(BLOCK), *at = b + 4;
  unsigned level = rn(4) == 0 ? rn(4) : rn(8);
  uint16_t contents = (uint16_t)((rnd() & 0xff80) | level);
  *(uint16_ua *)b = (uint16_t)((id & 0x7ff) | owner << 11);
  for (unsigned n = 0; n < 1020; n++) at[n] = (uint8_t)rnd();
  if (level >= 3) {
    unsigned codes = 0, many = 0;
    for (unsigned n = 0; n < 3; n++) if (rn(2)) codes |= 1u << (2 * n), many++;
    if (rn(30) == 0) codes |= 2;
    *at = (uint8_t)codes;
    at += 1 + many + 3;
    for (unsigned n = 0; n < 6; n++) *at++ = (uint8_t)(rn(60) == 0 ? 101 + rn(100) : rn(101));
  }
  *(uint16_ua *)(b + 2) = contents;
  DS_W(HEADER) = BLOCK_MAKE(rn(2) ? BLK_PLANET : BLK_PLANET_13, 60);
}
static void planets(void)
{
  uint32_t at = block_of(sizeof(struct Planet));
  for (unsigned i = 0; i < 1500; i++) {
    struct Planet *p = LIN(at);
    if (rn(3) == 0) for (unsigned n = 0; n < sizeof *p; n++) ((uint8_t *)p)[n] = (uint8_t)rnd();
    else memcpy(p, live_planet(0), sizeof *p);
    p->info_level = (uint8_t)rn(9);
    if (rn(2)) p->turn = DS_W(0x82);
    row(0)[0x4c] = (uint8_t)(rn(4) == 0 ? 3 : rn(10));
    row(0)[0x19] = (uint8_t)rn(21);
    for (unsigned n = 0; n < 3; n++) { /* a race to which the planet may be good or bad */
      uint8_t low = (uint8_t)rn(60);
      row(0)[0x13 + n] = low, row(0)[0x16 + n] = (uint8_t)(low + 10 + rn(30)), row(0)[0x10 + n] = (uint8_t)(low + 5);
      if (rn(3) == 0) row(0)[0x10 + n] = row(0)[0x13 + n] = row(0)[0x16 + n] = 0xff;
    }
    for (unsigned n = 0; n < 6; n++) row(0)[0x1a + n] = (uint8_t)rn(27);
    some_planet_block(rn(DS_W(0x7a)), rn(2) ? 31 : rn(3));
    if (DS_W(BLOCK) >> 11 == 31 && rn(3)) DS_W(BLOCK + 2) &= (uint16_t)~0x200;
    DS_W(0xab0) = 0, DS_W(0xab4) = 0; /* no messages yet */
    DIFF(14, 0x1f0c, FAR_CDECL, rn(8) ? 0 : NOBODYS, lo(at), hi(at), rn(4) == 0, rn(2));
  }
}

static Block *add_block(Blocks *b, uint16_t type, uint16_t size, const void *data)
{
  if (b->block == NULL) b->block = calloc(MOST_BLOCKS, sizeof *b->block);
  CHECK(b->count < MOST_BLOCKS && size < 1024);
  Block *k = &b->block[b->count++];
  *k = (Block){.type = type, .size = size};
  if (data != NULL) memcpy(k->data, data, size);
  return k;
}

static void fleets(void)
{
  static Blocks base, b;
  read_blocks("LIVE.hst", &base);
  uint32_t fleet = block_of(sizeof(struct Fleet));
  for (unsigned i = 0; i < 300; i++) {
    b.count = 0;
    add_block(&b, base.block[0].type, base.block[0].size, base.block[0].data);
    uint8_t d[256];
    memset(d, 0, sizeof d);
    unsigned version = rn(5) == 0 ? 3 + rn(4) : 7, damaged = rn(2), waypoints = rn(5), kind = rn(12);
    bool bytes = rn(2);
    uint16_t place = (uint16_t)(rn(3) == 0 ? NOBODYS : rn(DS_W(0x7a)));
    if (kind == 4) place = (uint16_t)(DS_W(0x7a) + rn(3));
    *(uint16_ua *)d = (uint16_t)rn(100);
    d[4] = (uint8_t)version, d[5] = (uint8_t)((rnd() & 0xf3) | (bytes ? 8 : 0));
    *(uint16_ua *)(d + 6) = place;
    *(uint32_ua *)(d + 8) = place < DS_W(0x7a) ? DS_D(DS_PLANET_XY + 4 * place) : rnd() % 400 | rnd() % 400 << 16;
    if (kind == 5) d[8] ^= 1;
    if (kind == 6) d[10] ^= 1;
    uint8_t *at = d + 14;
    uint16_t mask = (uint16_t)(rn(6) == 0 ? 0 : rnd() & rnd());
    *(uint16_ua *)(d + 12) = mask;
    bool empty = rn(5) == 0;
    for (unsigned n = 0; n < 16; n++) {
      if ((mask >> n & 1) == 0) continue;
      *at++ = (uint8_t)(empty ? 0 : rn(3));
      if (!bytes) *at++ = (uint8_t)(empty ? 0 : rn(2));
    }
    if (version >= 4) {
      uint16_ua *codes = (uint16_ua *)at;
      *codes = (uint16_t)(rnd() & 0x3ff);
      at += 2;
      for (unsigned n = 0; n < 5; n++) for (unsigned k = (1u << (*codes >> 2 * n & 3)) >> 1; k > 0; k--) *at++ = (uint8_t)rnd();
    }
    if (version < 7) {
      for (unsigned n = 0; n < 8; n++) *at++ = (uint8_t)rnd();
      waypoints = 0;
    } else {
      mask = (uint16_t)(damaged ? rnd() & rnd() : 0);
      *(uint16_ua *)at = mask, at += 2;
      for (; mask != 0; mask &= (uint16_t)(mask - 1)) *(uint16_ua *)at = (uint16_t)rnd(), at += 2;
      *at++ = (uint8_t)rn(16);
      *at++ = (uint8_t)waypoints;
    }
    add_block(&b, kind == 1 ? BLK_FLEET_OLD : BLK_FLEET, (uint16_t)(at - d), d);
    for (unsigned n = 0; n < waypoints; n++) {
      for (unsigned k = 0; k < 18; k++) d[k] = (uint8_t)rnd();
      add_block(&b, kind == 2 && n == waypoints - 1 ? 5 : rn(2) ? BLK_WAYPOINT_19 : BLK_WAYPOINT_20, (uint16_t)(rn(2) ? 8 : 18), d);
    }
    if (version >= 7 && rn(2)) {
      if (rn(2)) { /* packed as a name of the original's own */
        const struct ShipDesign *own = (const struct ShipDesign *)LINN(DS_DEFAULT_SHIP_DESIGNS);
        uint8_t *w = LINN(room(0x380));
        memcpy(w, own, sizeof *own);
        DS_W(room(0x2f0)) = room(0x300);
        (void)rt_call_orig(14, 0x342a, FAR_CDECL, 3, room(0x380), MEM_SEL_DGROUP, room(0x2f0));
        w = LINN(room(0x300));
        w += 17 + 4 * w[6];
        add_block(&b, BLK_FLEET_NAME, (uint16_t)(w[0] ? w[0] + 1 : strlen((char *)w + 1) + 2), w);
      } else {
        add_block(&b, BLK_FLEET_NAME, 8, "\0Raider");
      }
    }
    add_block(&b, BLK_END, 2, "\0");
    add_block(&b, BLK_END, 2, "\0");
    write_blocks("ONE.FLT", &b);
    strcpy((char *)LINN(room(0)), "ONE.FLT");
    (void)rt_call_orig(14, 0x3100, FAR_CDECL, 2, room(0), 0x20);
    (void)rt_call_orig(14, 0x305a, FAR_CDECL, 0);
    (void)rt_call_orig(14, 0x305a, FAR_CDECL, 0);
    uint16_t turn = DS_W(0x82);
    if (rn(2)) DS_W(0x82) = 0;
    DIFF(14, 0x235e, FAR_CDECL, lo(fleet), hi(fleet));
    (void)rt_call_orig(14, 0x31c2, FAR_CDECL, 0);
    DS_W(0x82) = turn;
  }
}

static void battle_plans(void)
{
  uint32_t record = block_of(80), plan = block_of(sizeof(struct BattlePlan));
  for (unsigned i = 0; i < 20; i++) {
    uint8_t *r = LIN(record);
    for (unsigned n = 0; n < 5; n++) r[n] = (uint8_t)rnd();
    some_name(r + 4);
    DIFF(14, 0x271a, FAR_CDECL, lo(record), hi(record), lo(plan), hi(plan), rn(16));
  }
}

static uint16_t some_battle(uint8_t *at, bool old)
{
  unsigned tokens = rn(5), steps = rn(6);
  uint8_t *start = at;
  for (unsigned n = 0; n < 14 + 29 * tokens; n++) at[n] = (uint8_t)rnd();
  *(uint16_ua *)at = (uint16_t)rn(200);
  at[3] = (uint8_t)tokens;
  at += 14 + 29 * tokens;
  for (unsigned n = 0; n < steps; n++) {
    unsigned hits = rn(4);
    for (unsigned k = 0; k < 6 + 8 * hits; k++) at[k] = (uint8_t)rnd();
    if (old) at[3] = (uint8_t)hits;
    else *(uint16_ua *)(at + 2) = (uint16_t)hits;
    at += 6 + 8 * hits;
  }
  *(uint16_ua *)(start + 6) = (uint16_t)(at - start);
  return (uint16_t)(at - start);
}
static void old_battles(void)
{
  uint32_t heap = DS_D(0xda0), segments[3];
  for (unsigned n = 0; n < 3; n++) segments[n] = block_of(4000);
  DS_D(0xda0) = 0;
  DIFF(14, 0x27d4, FAR_CDECL);
  for (unsigned i = 0; i < 60; i++) {
    unsigned many = 1 + rn(3);
    for (unsigned n = 0; n < many; n++) {
      struct HeapSeg *s = LIN(segments[n]);
      memset(s, 0, 4000);
      s->next = n + 1 < many ? segments[n + 1] : 0;
      s->tail_off = rn(6) == 0 ? 0x10 : 0x400;
      uint8_t *at = (uint8_t *)s + 0x12;
      for (unsigned k = rn(5); k > 0; k--) at += some_battle(at, true);
      if (rn(5)) *(uint16_ua *)at = 0xffff;
    }
    DS_D(0xda0) = segments[0];
    DIFF(14, 0x27d4, FAR_CDECL);
  }
  DS_D(0xda0) = heap;
}

static void save_dialog(void)
{
  static const uint16_t buttons[] = {1065, 1066, 1067, 118, 1, 2, 1068};
  uint16_t window = DS_W(0x2806);
  if (live_want("2898")) {
    for (unsigned n = 0; n < 7; n++) DIFF(14, 0x2898, FAR_PASCAL, window, WM_COMMAND, buttons[n], 0, 0);
    DIFF(14, 0x2898, FAR_PASCAL, window, WM_INITDIALOG, 0, 0, 0);
    DIFF(14, 0x2898, FAR_PASCAL, window, WM_PAINT, 0, 0, 0);
  }
  if (live_want("2908")) {
    for (unsigned n = 0; n < 6; n++) {
      g_answer = buttons[n % 3];
      if (n == 4) g_answer = 1067;
      DS_B(0x80) = (uint8_t)((DS_B(0x80) & ~4) | (n >= 3 ? 4 : 0));
      DS_B(0x790) ^= (uint8_t)(n % 2 ? 0x10 : 0);
      DIFF(14, 0x2908, FAR_CDECL);
    }
    DS_B(0x80) &= (uint8_t)~4;
    g_answer = IDOK;
  }
}

/* ---- the whole game ---- */

static uint16_t g_throws, g_no_throw;
static void no_trace(uint32_t at, void *ud) { (void)at, (void)ud; }
/* Puts `mov ax, [flag]; or ax, ax; jz over; retf` before a function of segment 34. */
static void put_switch(uint16_t function, unsigned size, uint16_t flag)
{
  uint8_t code[64] = {0xa1, 0, 0, 0x09, 0xc0, 0x74, 0x01, 0xcb}, *at = LIN(MK_FP(SEG_SEL(34), function));
  memcpy(code + 1, &flag, 2);
  memcpy(code + 8, at, size);
  const uint8_t back[] = {0xea, (uint8_t)(function + size), (uint8_t)((function + size) >> 8), (uint8_t)SEG_SEL(34), (uint8_t)(SEG_SEL(34) >> 8)};
  memcpy(code + 8 + size, back, sizeof back); /* on behind the bytes that moved, when they do not return */
  uint16_t selector = harness_alloc_code(code, 8 + size + sizeof back);
  uint8_t jump[] = {0xea, 0, 0, (uint8_t)selector, (uint8_t)(selector >> 8)};
  memcpy(at, jump, sizeof jump);
  harness_trace(desc_base(selector), desc_base(selector) + 8 + size, no_trace, NULL); /* drops what is translated of an earlier block there */
  harness_trace(0, 0, NULL, NULL);
}
/* 34:0x0800 answers DS:g_throws when that is not 0, as if a file function had thrown an error; otherwise it does its work (as in test_seg09.c).
 * 34:0x0825 returns when DS:g_no_throw is not 0: a function that throws goes on behind the call, which shows that it threw, and with what arguments. */
static void forget_code(void) /* drops the code of the two that is already translated */
{
  uint32_t base = desc_base(SEG_SEL(34));
  harness_trace(base + 0x800, base + 0x850, no_trace, NULL);
  harness_trace(0, 0, NULL, NULL);
}
static void let_files_throw(void)
{
  if (*(uint8_t *)LIN(MK_FP(SEG_SEL(34), 0x0800)) == 0xea) return; /* LIVE_FOR takes the switches out when it puts the memory back */
  g_throws = room(0x440), g_no_throw = room(0x442);
  put_switch(0x0800, 37, g_throws);
  put_switch(0x0825, 5, g_no_throw);
  forget_code();
}

static Block *insert_block(Blocks *b, unsigned at, uint16_t type, uint16_t size, const void *data)
{
  CHECK(b->count < MOST_BLOCKS && at <= b->count);
  memmove(&b->block[at + 1], &b->block[at], (b->count - at) * sizeof *b->block);
  b->count++;
  b->block[at] = (Block){.type = type, .size = size};
  if (data != NULL) memcpy(b->block[at].data, data, size);
  return &b->block[at];
}
static void delete_block(Blocks *b, unsigned at)
{
  b->count--;
  memmove(&b->block[at], &b->block[at + 1], (b->count - at) * sizeof *b->block);
}
/* The first block of a type from `from` on, or the end of the list. */
static unsigned find_block(const Blocks *b, unsigned from, uint16_t type)
{
  while (from < b->count && b->block[from].type != type) from++;
  return from;
}
/* The place behind the designs of the starbases and the scores, where map objects go: before the plans. */
static unsigned object_place(const Blocks *b)
{
  unsigned end = find_block(b, 0, BLK_END), at = find_block(b, 0, BLK_BATTLE_PLAN);
  at = at < end ? at : end;
  unsigned objects = find_block(b, 0, BLK_MAP_OBJECT);
  return objects < at ? objects : at;
}

static void add_battles(Blocks *b, unsigned many, bool large)
{
  static uint8_t record[4096];
  bool old = (*(uint16_ua *)(b->block[0].data + 8) & 0xfe0) < 0xa00;
  for (unsigned n = 0; n < many; n++) {
    unsigned size = some_battle(record, old);
    if (large) { /* one of nearly a block, with nothing but hits in its only step */
      memset(record, 0, 14);
      size = 14 + 6 + 8 * 120;
      *(uint16_ua *)(record + 6) = (uint16_t)size;
      *(uint16_ua *)(record + 14) = 1, *(uint16_ua *)(record + 16) = (uint16_t)(old ? 120 << 8 : 120), *(uint16_ua *)(record + 18) = 0;
    }
    unsigned first = size > 100 && rn(2) ? 60 : size;
    if (first > 1000) first = 1000;
    insert_block(b, 1, BLK_BATTLE, (uint16_t)first, record);
    if (first < size) insert_block(b, 2, BLK_BATTLE_MORE, (uint16_t)(size - first), record + first);
  }
}
static void add_objects(Blocks *b, unsigned many)
{
  while (find_block(b, 0, BLK_MAP_OBJECT) < find_block(b, 0, BLK_END)) delete_block(b, find_block(b, 0, BLK_MAP_OBJECT));
  unsigned at = object_place(b);
  uint16_t count = (uint16_t)many;
  insert_block(b, at++, BLK_MAP_OBJECT, 2, &count);
  for (unsigned n = 0; n < many; n++) {
    struct MapObject o;
    for (unsigned k = 0; k < sizeof o; k++) ((uint8_t *)&o)[k] = (uint8_t)rnd();
    unsigned kind = rn(4) ? 1 : 0;
    o.id_kind = (uint16_t)(n | kind << 13);
    o.packet_target = (uint16_t)((rn(6) ? DS_W(DS_CURSOR_PLANET) % 32u : rn(24)) | rn(10) << 10);
    if (rn(2)) { /* to a planet of the file */
      unsigned planet = find_block(b, 0, BLK_PLANET_13);
      if (planet < b->count) o.packet_target = (uint16_t)((*(uint16_ua *)b->block[planet].data & 0x3ff) | rn(12) << 10);
    }
    insert_block(b, at++, BLK_MAP_OBJECT, sizeof o, &o);
  }
}
static void add_scores(Blocks *b, unsigned many)
{
  for (unsigned n = 0; n < many; n++) {
    struct ScoreRecord s;
    for (unsigned k = 0; k < sizeof s; k++) ((uint8_t *)&s)[k] = (uint8_t)rnd();
    s.id_flags = (uint16_t)(rn(3) | 0x20 | (rn(10) ? 0x8000 : 0));
    s.rank = (uint16_t)rn(250);
    unsigned at = find_block(b, 0, BLK_SCORE), place = b->block[1].type == BLK_HISTORY ? find_block(b, 0, BLK_END) : object_place(b);
    insert_block(b, at < place ? at : place, BLK_SCORE, sizeof s, &s);
  }
}
/* More planets that are nobody's, in their places by id; the player's row counts them. */
static void add_planets(Blocks *b, const Blocks *host, unsigned chance)
{
  unsigned player = find_block(b, 0, BLK_PLAYER);
  for (unsigned n = 0; n < host->count; n++) {
    const Block *k = &host->block[n];
    if (k->type != BLK_PLANET_13 || k->size > 11 || rn(chance) != 0) continue;
    int16_t id = (int16_t)(*(const uint16_ua *)k->data & 0x7ff);
    unsigned at = find_block(b, 0, BLK_PLANET_13);
    if (at == b->count) return;
    while (b->block[at].type == BLK_PROD_QUEUE || (b->block[at].type == BLK_PLANET_13 && (*(uint16_ua *)b->block[at].data & 0x7ff) < id)) at++;
    if (b->block[at].type == BLK_PLANET_13 && (*(uint16_ua *)b->block[at].data & 0x7ff) == id) continue;
    insert_block(b, at, BLK_PLANET_13, k->size, k->data);
    (*(uint16_ua *)(b->block[player].data + 2))++;
  }
}
static void add_queue(Blocks *b, bool easy)
{
  unsigned at = 0;
  uint32_t items[12];
  while ((at = find_block(b, at, BLK_PLANET_13)) < b->count) {
    at++;
    if (*(uint16_ua *)b->block[at - 1].data >> 11 == 31 || rn(5) == 0) continue;
    if (b->block[at].type == BLK_PROD_QUEUE) delete_block(b, at);
    unsigned many = 1 + rn(easy ? 2 : 10);
    for (unsigned n = 0; n < many; n++) items[n] = prod_entry((uint16_t)(rn(3) ? 7 + rn(3) : rn(7)), (uint16_t)(easy ? 1 : 1 + rn(400)), PROD_CLASS_PLANET);
    insert_block(b, at, BLK_PROD_QUEUE, (uint16_t)(4 * many), items);
  }
}
/* What the history file knows of the others: their rows and some of their designs. */
static void add_others(Blocks *b, const Blocks *host, uint16_t player)
{
  unsigned at = find_block(b, 0, BLK_MESSAGE_FILTER) + 1;
  static Blocks starbases;
  starbases.count = 0;
  unsigned rows = at;
  for (unsigned n = find_block(host, 0, BLK_PLAYER); host->block[n].type == BLK_PLAYER; n++) {
    const Block *r = &host->block[n];
    unsigned ships = r->data[1], bases = r->data[5] >> 4;
    if (r->data[0] != player && rn(4)) {
      unsigned take = rn(ships + 1), take_bases = rn(bases + 1);
      Block *k = insert_block(b, rows++, BLK_PLAYER, r->size, r->data);
      k->data[1] = (uint8_t)take;
      k->data[5] = (uint8_t)(take_bases << 4 | (k->data[5] & 15));
      at++;
      unsigned d = find_block(host, 0, BLK_DESIGN);
      for (unsigned i = 0; i < take; i++) insert_block(b, at++, BLK_DESIGN, host->block[d + i].size, host->block[d + i].data);
      for (d = find_block(host, find_block(host, 0, BLK_FLEET), BLK_DESIGN); take_bases > 0; take_bases--) add_block(&starbases, BLK_DESIGN, host->block[d].size, host->block[d].data);
    }
  }
  for (unsigned i = 0; i < starbases.count; i++) insert_block(b, at++, BLK_DESIGN, starbases.block[i].size, starbases.block[i].data);
}
static void add_notes(Blocks *b, unsigned many)
{
  for (; many > 0; many--) insert_block(b, find_block(b, 0, BLK_END), BLK_NOTES, (uint16_t)(1 + rn(1000)), NULL);
}
static void spoil(Blocks *b)
{
  unsigned at = 1 + rn(b->count - 1);
  switch (rn(4)) {
    case 0: delete_block(b, at); break;
    case 1: b->block[at].type = 5; break;
    case 2: insert_block(b, at, 5, 4, "???"); break;
    default: if (b->block[at].size > 9 && b->block[at].type == BLK_PLANET_13) b->block[at].data[8] = 200; else b->block[at].type = 5; break;
  }
  for (unsigned n = 0; n < 80; n++) add_block(b, BLK_END, 0, NULL); /* so that nothing reads past the end of the file */
}

static void whole_game(void)
{
  static Blocks universe, host, turn, history, u;
  static const char *const extensions[] = {"m1", "M2", "hst", "HST", "m2", "m1"};
  read_blocks("LIVE.xy", &universe);
  read_blocks("LIVE.hst", &host);
  plain_plan_names(&host);
  write_orders();
  static Blocks orders;
  read_blocks("LIVE.x1", &orders);
  let_files_throw();
  uint16_t start_window = DS_W(0x312);
  for (unsigned i = 0; i < 260; i++) {
    const char *extension = extensions[i % 6];
    unsigned player = extension[1] == '1' ? 0 : 1, what = i / 6;
    bool is_host = extension[1] == 's' || extension[1] == 'S';
    char turn_name[16], history_name[16];
    snprintf(turn_name, sizeof turn_name, is_host ? "LIVE.hst" : "LIVE.m%u", player + 1);
    snprintf(history_name, sizeof history_name, "LIVE.h%u", player + 1);
    static bool have[2];
    static Blocks turns[2], histories[2];
    if (!have[player]) {
      snprintf(turn_name, sizeof turn_name, "LIVE.m%u", player + 1);
      read_blocks(turn_name, &turns[player]);
      plain_plan_names(&turns[player]);
      read_blocks(history_name, &histories[player]);
      have[player] = true;
      snprintf(turn_name, sizeof turn_name, is_host ? "LIVE.hst" : "LIVE.m%u", player + 1);
    }
    copy_blocks(&turn, is_host ? &host : &turns[player]);
    copy_blocks(&history, &histories[player]);
    copy_blocks(&u, &universe);
    g_live_rep = 0;
    for (unsigned n = 0; n < turn.count; n++) /* no password: the dialog would ask for it again and again */
      if (!is_host && turn.block[n].type == BLK_PLAYER && turn.block[n].data[0] == player) memset(turn.block[n].data + 12, 0, 4);
    /* a computer player can also be played by a person */
    if (!is_host && rn(3))
      for (unsigned n = 0; n < turn.count; n++) if (turn.block[n].type == BLK_PLAYER && turn.block[n].data[0] == player) turn.block[n].data[7] &= (uint8_t)~2;
    if (rn(4) == 0) *(uint16_ua *)(turn.block[0].data + 8) = (uint16_t)(rn(2) ? 0x26c0 : 0x29c0);
    if (rn(3)) add_battles(&turn, 1 + rn(4), false);
    if (what % 10 == 3) add_battles(&turn, 70, true);
    if (rn(2)) add_objects(&turn, rn(3) ? 1 + rn(24) : 0);
    if (rn(2)) add_scores(&turn, 1 + rn(4));
    if (!is_host && rn(2)) add_planets(&turn, &host, 1 + rn(3));
    if (rn(3)) add_queue(&turn, rn(2));
    if (rn(4) == 0) insert_block(&turn, find_block(&turn, 0, BLK_BATTLE_PLAN), BLK_IGNORED_22, 3, "abc");
    if (rn(4) == 0) /* players who are out of the game */
      for (unsigned n = 0; n < turn.count; n++) if (turn.block[n].type == BLK_PLAYER && rn(2) && turn.block[n].size > 0x71) turn.block[n].data[0x54] ^= 1;
    if (rn(6) == 0) add_block(&turn, 5, 2, "zz");
    if (!is_host && rn(3) == 0) /* the planets that the history knows are not those of the turn */
      for (unsigned n = 2; n < history.count && history.block[n].type == BLK_PLANET; n++) if (rn(2)) history.block[n].data[0] ^= (uint8_t)rn(8);
    if (rn(2)) *(uint16_ua *)(history.block[1].data + 2) = 0; /* no room for more planets */
    if (rn(20) == 0) *(uint16_ua *)(history.block[1].data + 2) = 2000;
    if (!is_host && rn(2)) add_scores(&history, rn(3) ? 5 : 900);
    if (!is_host && rn(2)) add_others(&history, &host, (uint16_t)player);
    if (!is_host && rn(3) == 0) add_notes(&history, 1 + rn(6));
    if (!is_host && rn(3) == 0) {
      uint16_t count = (uint16_t)rn(5);
      insert_block(&history, find_block(&history, 0, BLK_END), BLK_MAP_OBJECT, 2, &count);
      for (; count > 0; count--) insert_block(&history, find_block(&history, 0, BLK_END), BLK_MAP_OBJECT, 18, "123456789012345678");
    }
    switch (what % 14) {
      case 1: g_live_rep = 1; spoil(&turn); break;
      case 2: g_live_rep = 1; if (!is_host) spoil(&history); else spoil(&turn); break;
      case 4: { /* the universe */
        unsigned kind = i % 6;
        if (kind == 0) u.block[1].type = 5;
        if (kind == 1) u.block[2].data[5] |= 0x3f;
        if (kind == 2) for (unsigned n = 0; n < 10; n++) *(uint32_ua *)(u.block[2].data + 4 * n) |= 0x3ff;
        if (kind == 3) u.block[2].data[7] = 0xff;
        if (kind == 4) u.block[3].type = 5;
        if (kind == 5) DS_W(0x312) = 0;
        break;
      }
      case 5: g_live_rep = 1; if (history.count > 4) history.block[find_block(&history, 0, BLK_MESSAGE_FILTER)].size = 1000; break;
      case 6: g_live_rep = 1; spoil(&turn); spoil(&turn); break;
      case 7: { /* a password that is not given */
        if (is_host) {
          unsigned at = find_block(&turn, 0, BLK_PLANET_13);
          insert_block(&turn, at, BLK_PASSWORD, 4, "abcd");
        } else {
          for (unsigned n = 0; n < turn.count; n++) if (turn.block[n].type == BLK_PLAYER && turn.block[n].data[0] == player) memcpy(turn.block[n].data + 12, "abcd", 4);
        }
        g_answer = IDCANCEL;
        break;
      }
      default: break;
    }
    write_blocks("LIVE.xy", &u);
    write_blocks(turn_name, &turn);
    if (!is_host) write_blocks(history_name, &history);
    orders.block[orders.count - 1].type = what % 14 == 8 ? 5 : BLK_END;
    write_blocks("LIVE.x1", &orders);
    close_game();
    DS_D(0x320) = 0;
    if (what % 14 == 9) DS_W(0x1892) = 3; /* a count of map objects that no table goes with */
    if (what % 14 == 10) DS_B(0x792) ^= 2;
    if (what % 14 == 11) DS_B(0x790) |= 2; /* the host makes turns */
    if (what % 14 == 12) DS_W(g_throws) = 1, DS_W(0x312) = i % 2 ? 0 : start_window;
    strcpy((char *)LINN(room(100)), i % 4 == 3 ? "C:\\STARS\\LIVE" : "LIVE");
    strcpy((char *)LINN(room(200)), what % 14 == 13 && i % 3 == 0 ? "m9" : extension);
    uint32_t recent = DS_D(0x5f6);
    if (i % 9 == 8) DS_D(0x5f6) = 0;
    DIFF(14, 0x0508, FAR_CDECL, room(100), room(200));
    DS_D(0x5f6) = recent;
    DS_W(g_throws) = 0;
    DS_W(0x312) = start_window;
    DS_B(0x790) &= (uint8_t)~2;
    DS_B(0x792) &= (uint8_t)~2;
    g_answer = IDOK;
  }
  g_live_rep = 0;
}

/* ---- files and their headers ---- */

static void open_file(const char *name, uint16_t mode)
{
  strcpy((char *)LINN(room(0)), name);
  (void)rt_call_orig(14, 0x3100, FAR_CDECL, 2, room(0), mode);
}
static void close_file(void) { (void)rt_call_orig(14, 0x31c2, FAR_CDECL, 0); }
/* A file to write to. */
static void open_out(void) { open_file("OUT.TMP", 0x1012); }
static void base_name(void) { strcpy((char *)LINN(0x5764), "LIVE"); }

static void small_ones(void)
{
  static const uint8_t kinds[] = {18, 15, 22, 2, 4, 6, 9, 12, 13, 5, 0, 1, 35, 63};
  static const uint32_t rests[] = {0, 99, 100, 1500000, 1500001, 1679615, 0x16ffff, 0xffff, 0x10000};
  if (live_want("2bb4"))
    for (unsigned k = 0; k < sizeof kinds; k++)
      for (unsigned r = 0; r < 9; r++) {
        uint32_t number = kinds[k] * 1679616u + rests[r];
        DIFF(14, 0x2bb4, FAR_CDECL, lo(number), hi(number));
      }
  if (live_want("30d8"))
    for (unsigned n = 0; n < 40; n++) DIFF(14, 0x30d8, FAR_CDECL, n < 35 ? n : n == 35 ? 0xffff : n == 36 ? 0x8000 : n == 37 ? 0x7fff : 0x8003);
  if (live_want("2c60"))
    for (unsigned n = 0; n < 4; n++) {
      DS_W(0x76e) = n % 2;
      DIFF(14, 0x2c60, FAR_CDECL, n < 2 ? 4 : 0x1c);
      DS_W(0x76e) = 0;
    }
  if (live_want("52bc")) {
    static const char *const names[] = {"LIVE", "LIVE.HST", "C:\\A.B\\LIVE", "C:\\A.B\\LIVE.M1", "\\X.", "A.B.C"};
    for (unsigned n = 0; n < 36; n++) {
      strcpy((char *)LINN(0x5764), names[n % 6]);
      DIFF(14, 0x52bc, FAR_CDECL, n / 6, n % 5 == 4 ? NOBODYS : n % 16);
    }
    base_name();
  }
  if (live_want("2c7c")) {
    for (unsigned n = 0; n < 6; n++) {
      if (n % 3 == 1) CHECK(vfs_setattr("LIVE.m1", 1) == 0);
      DS_B(0x792) ^= (uint8_t)(n / 3 * 0x20);
      DIFF(14, 0x2c7c, FAR_CDECL, 3, n % 3 == 2 ? 11 : 0);
      if (n % 3 == 1) CHECK(vfs_setattr("LIVE.m1", 0) == 0);
    }
  }
}

/* Less than four seconds before the tick count starts at 0 again: four seconds later is less, so 14:0x3100 does not wait. The clock stands still, so a wait
 * would never end. */
static void ticks_near_the_end(void)
{
  rt_clock_set(1995, 6, 15, 12, 0, 0);
  time_t then = 803217600 /* that date */ + (time_t)((0u - GetTickCount()) / 1000);
  struct tm t;
  gmtime_r(&then, &t);
  rt_clock_set(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
  CHECK(GetTickCount() > 0u - 4000u);
}
static void raw_files(void)
{
  if (live_want("3100")) {
    DS_W(g_no_throw) = 1;
    CHECK(vfs_put("LOCKED.TMP", "x", 1) == 0 && vfs_setattr("LOCKED.TMP", 1) == 0);
    for (unsigned n = 0; n < 12; n++) {
      static const char *const names[] = {"LIVE.m1", "NONE.TMP", "LOCKED.TMP"};
      strcpy((char *)LINN(room(0)), names[n % 3]);
      DS_B(0x791) = (uint8_t)((DS_B(0x791) & ~2) | (n >= 6 ? 2 : 0));
      if (n >= 6) ticks_near_the_end();
      DIFF(14, 0x3100, FAR_CDECL, room(0), (uint16_t)((n % 3 == 2 ? 0x12 : 0x20) | (n / 3 % 2 ? 0x4000 : 0)));
      if (DS_W(HANDLE) != NOBODYS) close_file();
    }
    rt_clock_set(1995, 6, 15, 12, 0, 0);
    DS_B(0x791) &= (uint8_t)~2;
    DS_W(g_no_throw) = 0;
  }
  if (live_want("31c2")) {
    open_file("LIVE.m1", 0x20);
    DIFF(14, 0x31c2, FAR_CDECL);
    DS_W(HANDLE) = NOBODYS;
    DIFF(14, 0x31c2, FAR_CDECL);
  }
  if (live_want("31da")) {
    uint32_t file = block_of(300);
    for (unsigned n = 0; n < 300; n++) ((uint8_t *)LIN(file))[n] = (uint8_t)rnd();
    CHECK(vfs_put("SHORT.TMP", "0123456789", 10) == 0);
    DS_W(g_no_throw) = 1;
    for (unsigned n = 0; n < 10; n++) {
      static const uint16_t sizes[] = {0, 1, 10, 7, 11};
      open_file("SHORT.TMP", 0x20);
      DS_D(0x968) = n >= 5 ? file : 0;
      DIFF(14, 0x31da, FAR_CDECL, room(0x100), MEM_SEL_DGROUP, sizes[n % 5]);
      DS_D(0x968) = 0;
      close_file();
    }
    DS_W(g_no_throw) = 0;
  }
  if (live_want("305a")) {
    open_file("LIVE.m1", 0x20);
    for (unsigned n = 0; n < 60; n++) {
      DIFF(14, 0x305a, FAR_CDECL); /* puts the file back as it was */
      (void)rt_call_orig(14, 0x305a, FAR_CDECL, 0);
      if (BLOCK_TYPE(DS_W(HEADER)) == BLK_END) break;
    }
    close_file();
    static Blocks b;
    b.count = 0;
    read_blocks("LIVE.m1", &b);
    b.count = 1;
    *(uint16_ua *)(b.block[0].data + 12) = 0xfff2, b.block[0].data[15] |= 0x10;
    add_block(&b, BLK_MESSAGE, 0, NULL);
    add_block(&b, BLK_MESSAGE, 5, "hello");
    add_block(&b, BLK_END, 0, NULL);
    write_blocks("ODD.TMP", &b);
    open_file("ODD.TMP", 0x20);
    for (unsigned n = 0; n < 4; n++) {
      DIFF(14, 0x305a, FAR_CDECL);
      (void)rt_call_orig(14, 0x305a, FAR_CDECL, 0);
    }
    close_file();
  }
  if (live_want("538c")) {
    static const char *const other = "OTHER.XY";
    for (unsigned n = 0; n < 9; n++) {
      base_name();
      strcpy((char *)LINN(room(0)), other);
      DS_W(g_throws) = n == 8;
      DS_B(0x792) ^= 1;
      DIFF(14, 0x538c, FAR_CDECL, n % 6 == 3 ? 1 : n % 6, n % 6 == 2 ? NOBODYS : 2 + n % 3, n % 6 == 5 ? room(0) : 0);
      DS_W(g_throws) = 0;
      if (DS_W(HANDLE) != NOBODYS) close_file();
    }
  }
}

/* The header of a game file, changed, for the functions that look at it. */
static void headers(void)
{
  static Blocks file[5], b;
  static const char *const names[] = {"LIVE.xy", "LIVE.x1", "LIVE.hst", "LIVE.m1", "LIVE.h1"};
  write_orders();
  for (unsigned k = 0; k < 5; k++) read_blocks(names[k], &file[k]);
  uint32_t game = DS_D(0x70);
  uint16_t turn = DS_W(0x82);
  uint8_t flags = DS_B(0x790), game_flags = DS_B(0x80), high = DS_B(0x81);
  for (unsigned i = 0; i < 900; i++) {
    unsigned kind = i % 5;
    bool one_player = kind == 1 || kind == 3 || kind == 4;
    copy_blocks(&b, &file[kind]);
    if (kind == 0) b.count = 1;
    uint8_t *h = b.block[0].data;
    if (rn(4) == 0) *(uint16_ua *)(h + 14) = (uint16_t)rnd();
    if (rn(4) == 0) h[15] |= 4;
    switch (rn(14)) {
      case 0: *(uint16_ua *)(h + 8) = (uint16_t)rnd(); break;
      case 1: *(uint16_ua *)(h + 8) = (uint16_t)(0x2000 | (rn(2) ? 0x600 : 0xa40) | rn(32)); break;
      case 2: *(uint16_ua *)(h + 8) = (uint16_t)(rn(2) ? 0x1a00 : 0x3a00); break;
      case 3: *(uint16_ua *)(h + 8) = (uint16_t)(rn(2) ? 0x2620 : 0x2a60); break;
      case 4: h[4] ^= 1; break;
      case 5: h[12] ^= 1; break;
      case 6: *(uint16_ua *)(h + 10) = (uint16_t)rn(30); break;
      case 7: b.block[0].type = 5; break;
      case 8: *(uint16_ua *)(h + 10) = 0; break;
      default: break;
    }
    if (rn(6) == 0) b.block[b.count - 1].size = 4;
    if (rn(12) == 0) add_block(&b, 5, rn(2) ? 2 : 3, "abc");
    write_blocks(names[kind], &b);
    base_name();
    if (rn(20) == 0) DS_W(0x5764) = 'Z'; /* no such file */
    if (rn(12) == 0) DS_D(0x70) = 0;
    if (rn(3) == 0) DS_W(0x82) = rn(3) ? 0 : (uint16_t)rn(20);
    DS_B(0x790) = (uint8_t)((flags & ~0x0e) | (rnd() & 0x0e));
    DS_B(0x80) = (uint8_t)(rn(3) ? game_flags : game_flags | 8);
    DS_B(0x792) = (uint8_t)rnd();
    DS_W(0x76e) = rn(3) == 0;
    g_answer = rn(2) ? IDYES : IDNO;
    uint16_t player = one_player ? 0 : NOBODYS;
    DS_W(g_throws) = rn(15) == 0;
    DS_W(HANDLE) = NOBODYS;
    if (live_want("2caa"))
      DIFF(14, 0x2caa, FAR_CDECL, (uint16_t)(kind | (rn(3) ? 0 : 0x2000) | (rn(3) ? 0 : 0x1000)), player, 0x20);
    if (DS_W(HANDLE) != NOBODYS) close_file();
    if (live_want("2f40") && kind == 3) DIFF(14, 0x2f40, FAR_CDECL, 0);
    if (live_want("2f88") && (kind == 2 || kind == 3)) {
      DS_D(0x70) = game;
      DS_W(0x82) = turn;
      bool whole = find_block(&b, 0, BLK_PLAYER) < b.count;
      static const uint16_t marks[] = {1, 2, 4, 3, 8};
      uint16_t mark = marks[rn(whole ? 5 : 4)];
      DIFF(14, 0x2f88, FAR_CDECL, kind, player, mark);
    }
    if (DS_W(HANDLE) != NOBODYS) close_file();
    DS_W(g_throws) = 0;
    DS_D(0x70) = game;
    DS_W(0x82) = turn;
    DS_W(0x76e) = 0;
    DS_B(0x81) = high;
  }
  for (unsigned k = 0; k < 5; k++) write_blocks(names[k], &file[k]);
  DS_B(0x790) = flags, DS_B(0x80) = game_flags, DS_B(0x792) = 0;
  g_answer = IDOK;
}

/* ---- writing one record at a time ---- */

/* Names: those that can be packed, a plain one (its characters take more room packed than plain), and none. */
static void any_name(uint8_t *at)
{
  static const char *const names[] = {"Long Range Scout", "", "Santa Maria", "\x01\x02\x03\x04\x05\x06\x07\x0e\x0f\x10\x11\x12\x13\x14\x15\x16\x17\x18\x19\x1a\x1b\x1c\x1d\x1e\x1f\x7f\x80\x81\x82\x83\x84", "Q"};
  strcpy((char *)at, names[rn(5)]);
}
static uint32_t amount(void)
{
  static const uint32_t edges[] = {0, 1, 255, 256, 65535, 65536, 0x7fffffff, 0x80000000, 0xffffffff};
  return rn(3) ? edges[rn(9)] : rnd() >> rn(32);
}

static void record_writers(void)
{
  uint32_t at = block_of(1024), name = block_of(64), list = block_of(400);
  open_out();
  if (live_want("4fa2")) {
    DIFF(14, 0x4fa2, FAR_CDECL, 0, 0);
    for (unsigned n = 0; n < 20; n++) {
      any_name(LIN(name));
      DIFF(14, 0x4fa2, FAR_CDECL, lo(name), hi(name));
    }
  }
  if (live_want("50d6"))
    for (unsigned n = 0; n < 40; n++) {
      struct BattlePlan *plan = LIN(at);
      for (unsigned k = 0; k < 4; k++) ((uint8_t *)plan)[k] = (uint8_t)rnd();
      any_name(plan->name);
      DIFF(14, 0x50d6, FAR_CDECL, lo(at), hi(at), rn(2));
    }
  if (live_want("342a"))
    for (unsigned n = 0; n < 60; n++) {
      struct ShipDesign *d = LIN(at);
      for (unsigned k = 0; k < sizeof *d; k++) ((uint8_t *)d)[k] = (uint8_t)rnd();
      d->hull = (uint16_t)rn(37);
      d->version = (uint8_t)(rn(3) ? 7 : rn(7));
      d->slot_count = (uint8_t)rn(17);
      any_name(d->name);
      DS_W(room(0x2f0)) = room(0x300);
      DIFF(14, 0x342a, FAR_CDECL, lo(at), hi(at), rn(3) ? 0 : room(0x2f0));
    }
  if (live_want("32a0"))
    for (unsigned n = 0; n < 80; n++) {
      struct Player *p = LINN(room(0x100));
      memcpy(p, row(n % 3), sizeof *p);
      p->record_flags = (uint8_t)(rn(2) ? p->record_flags | 7 : p->record_flags & ~(1 + rn(7)));
      p->turn_flags = (uint16_t)rn(4);
      for (unsigned k = 0; k < 16; k++) p->relations[k] = (uint8_t)(rn(3) == 0 && n % 8 != 0 ? rn(3) : 0);
      if (n % 8 == 1) p->relations[15] = 1;
      any_name(p->name);
      any_name(p->plural_name);
      DIFF(14, 0x32a0, FAR_CDECL, room(0x100), rn(3) ? 0 : room(0x200));
    }
  if (live_want("4926"))
    for (unsigned n = 0; n < 900; n++) {
      struct Planet *p = LIN(at);
      for (unsigned k = 0; k < sizeof *p; k++) ((uint8_t *)p)[k] = (uint8_t)(rn(3) ? rnd() : 0);
      p->id = (uint16_t)rn(1000);
      p->owner = (uint16_t)(rn(2) ? NOBODYS : rn(16));
      p->info_level = (uint8_t)rn(9);
      if (rn(2)) memcpy(p->env_original, p->env_current, 3);
      for (unsigned k = 0; k < 4; k++) p->surface_cargo[k] = n % 5 == 0 ? 0 : amount();
      if (rn(2)) p->route_target &= 0xfc00;
      if (rn(2)) { /* no mines and the like, or one kind of them */
        p->installations = rn(4) ? 0 : 1u << rn(32);
        p->installations_2 = 0x1f000 | (rn(4) ? 0 : 1u << rn(32));
        if (rn(6) == 0) p->installations_2 ^= 1u << (12 + rn(5));
      }
      DIFF(14, 0x4926, FAR_CDECL, lo(at), hi(at), 13 + rn(3), rn(2));
    }
  if (live_want("4c86") || live_want("3244"))
    for (unsigned n = 0; n < 600; n++) {
      struct Fleet *f = LIN(at);
      for (unsigned k = 0; k < sizeof *f; k++) ((uint8_t *)f)[k] = (uint8_t)rnd();
      f->owner = (uint16_t)rn(3);
      f->id = (uint16_t)(rn(500) | f->owner << 9);
      f->version = (uint8_t)(rn(2) ? 7 : rn(8));
      bool small = rn(2);
      for (unsigned k = 0; k < 16; k++) {
        f->ship_count[k] = (uint16_t)(DS_D(DS_SHIP_DESIGNS + 4 * f->owner) == 0 ? 0 : rn(3) ? 0 : small ? rn(256) : rn(8) ? rn(1000) : 0xffff);
        f->damage[k] = (uint16_t)(rn(3) ? 0 : rnd());
      }
      for (unsigned k = 0; k < 4; k++) f->cargo[k] = amount();
      f->fuel = amount();
      f->waypoint_count = (uint16_t)rn(9);
      for (unsigned k = 0; k < 200; k++) ((uint8_t *)LIN(list))[k] = (uint8_t)rnd();
      for (unsigned k = 0; k < f->waypoint_count; k++) if (rn(2)) FLEET_WAYPOINT(list, k)->flags &= 0xfff0;
      f->waypoints = list;
      any_name(LIN(name));
      f->name = rn(2) ? name : 0;
      if (live_want("4c86")) DIFF(14, 0x4c86, FAR_CDECL, lo(at), hi(at));
      if (live_want("3244") && n < 100) DIFF(14, 0x3244, FAR_CDECL, lo(at), hi(at));
    }
  close_file();
}

/* ---- what a player sees ---- */

static void seen_things(void)
{
  for (unsigned i = 0; i < 300; i++) {
    for (unsigned p = 0; p < 3; p++) {
      row(p)[7] = (uint8_t)((row(p)[7] & ~1) | rn(2));
      for (unsigned d = 0; d < 26; d++) {
        uint32_t table = DS_D((d < 16 ? DS_SHIP_DESIGNS : DS_SB_DESIGNS) + 4 * p);
        if (table == 0) continue;
        struct ShipDesign *design = (struct ShipDesign *)LIN(table) + (d < 16 ? d : d - 16);
        design->flags = (uint8_t)((design->flags & ~1) | rn(2));
        design->version = (uint8_t)rn(8);
      }
    }
    if (rn(20) == 0) *(uint16_ua *)(row(rn(3)) + 4) |= 0xfff;
    struct Fleet *f = LIN(live_fleet(rn(DS_W(DS_FLEET_COUNT))));
    f->flags = (uint8_t)((f->flags & ~1) | (rn(3) == 0));
    f->version = (uint8_t)rn(8);
    uint32_t fleet = *(uint32_ua *)((uint8_t *)LIN(DS_D(DS_FLEET_PTRS)) + 4 * (i % DS_W(DS_FLEET_COUNT)));
    if (live_want("5028")) DIFF(14, 0x5028, FAR_CDECL, lo(fleet), hi(fleet), 1 + rn(7));
    unsigned n = rn(DS_W(DS_PLANET_COUNT));
    struct Planet *p = (struct Planet *)live_planet(n);
    p->flags = (uint8_t)((p->flags & ~3) | rn(4));
    p->info_level = (uint8_t)rn(8);
    p->owner = (uint16_t)(rn(4) == 0 ? NOBODYS : rn(3));
    if (p->owner != NOBODYS && DS_D(DS_SB_DESIGNS + 4 * p->owner) == 0) p->flags &= (uint8_t)~2;
    p->starbase = rn(10) | rn(200) << 4;
    uint32_t planet = DS_D(DS_PLANET_PTR) + n * (uint32_t)sizeof *p;
    if (live_want("51cc")) DIFF(14, 0x51cc, FAR_CDECL, lo(planet), hi(planet), rn(3), 1 + rn(7));
  }
}

/* A recording for 14:0x444e, with fleets and starbases that there are. Answers its size. */
static uint16_t some_recording(uint8_t *at, unsigned tokens, unsigned steps, unsigned most_hits)
{
  uint8_t *start = at;
  memset(at, 0, 14);
  *(uint16_ua *)at = (uint16_t)rn(200);
  at[3] = (uint8_t)tokens;
  *(uint16_ua *)(at + 4) = (uint16_t)rn(8);
  *(uint16_ua *)(at + 8) = rn(2) ? NOBODYS : ((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id;
  at += 14;
  for (unsigned n = 0; n < tokens; n++, at += sizeof(struct BattleToken)) {
    struct BattleToken *t = (struct BattleToken *)at;
    for (unsigned k = 0; k < sizeof *t; k++) at[k] = (uint8_t)rnd();
    const struct Fleet *f = LIN(live_fleet(rn(DS_W(DS_FLEET_COUNT))));
    t->object_id = f->id, t->owner = (uint8_t)f->owner, t->kind = 0, t->design_slot = (uint8_t)rn(16);
    if (rn(4) != 0) continue;
    t->owner = (uint8_t)rn(3);
    t->object_id = ((struct Planet *)live_planet(rn(DS_W(DS_PLANET_COUNT))))->id;
    t->kind = 1, t->design_slot = (uint8_t)(16 + rn(10));
  }
  for (unsigned n = 0; n < steps; n++) {
    unsigned hits = rn(most_hits + 1);
    for (unsigned k = 0; k < 6 + 8 * hits; k++) at[k] = (uint8_t)rnd();
    *(uint16_ua *)(at + 2) = (uint16_t)hits;
    at += 6 + 8 * hits;
  }
  *(uint16_ua *)(start + 6) = (uint16_t)(at - start);
  return (uint16_t)(at - start);
}
static void battles(void)
{
  enum { ROOM = 40000 };
  uint32_t heap = DS_D(0xda0), first = DS_D(0xdbc), end = DS_D(0xdc0), segments[2] = {block_of(ROOM), block_of(ROOM)};
  open_out();
  DIFF(14, 0x444e, FAR_CDECL, NOBODYS);
  DS_D(0xdbc) = DS_D(0xdc0) = 0;
  DIFF(14, 0x444e, FAR_CDECL, 0);
  DS_D(0xdc0) = 1;
  DS_D(0xda0) = 0;
  DIFF(14, 0x444e, FAR_CDECL, 0);
  for (unsigned i = 0; i < 120; i++) {
    for (unsigned n = 0; n < 2; n++) {
      struct HeapSeg *s = LIN(segments[n]);
      memset(s, 0, ROOM);
      s->next = n == 0 ? segments[1] : 0;
      s->tail_off = rn(8) == 0 ? 0x10 : 0x400;
      uint8_t *at = (uint8_t *)s + 0x12;
      for (unsigned k = rn(4); k > 0; k--) {
        unsigned what = rn(5);
        at += what == 0 ? some_recording(at, rn(5), rn(6), 3) : what == 1 ? some_recording(at, 30 + rn(8), rn(12), 5)
              : what == 2 ? some_recording(at, 36 + rn(100), 60 + rn(80), 4) : what == 3 ? some_recording(at, 2, 6, 400) : some_recording(at, 70, 1, 0);
      }
      *(uint16_ua *)at = 0xffff;
    }
    DS_D(0xda0) = segments[0];
    for (unsigned p = 0; p < 3; p++) {
      row(p)[7] = (uint8_t)((row(p)[7] & ~1) | rn(2));
      *(uint16_ua *)(row(p) + 4) &= 0xf000; /* so far no fleet is counted; 7:0x14a8 looks behind as many as are counted for the players before */
    }
    for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) {
      struct Fleet *f = LIN(live_fleet(n));
      f->flags = (uint8_t)((f->flags & ~5) | rn(2) | (rn(6) ? 0 : 4));
    }
    DIFF(14, 0x444e, FAR_CDECL, rn(3));
  }
  close_file();
  DS_D(0xda0) = heap, DS_D(0xdbc) = first, DS_D(0xdc0) = end;
}

/* ---- whole files ---- */

static struct Fleet *any_fleet(void) { return LIN(live_fleet(rn(DS_W(DS_FLEET_COUNT)))); }
static void some_objects(void)
{
  uint32_t table = block_of(24 * sizeof(struct MapObject));
  struct MapObject *o = LIN(table);
  uint16_t count = (uint16_t)rn(24);
  for (unsigned n = 0; n < count; n++) {
    for (unsigned k = 0; k < sizeof *o; k++) ((uint8_t *)&o[n])[k] = (uint8_t)rnd();
    unsigned kind = n / 6;
    const struct Fleet *near = any_fleet();
    o[n].id_kind = (uint16_t)(n | rn(kind == 3 ? 1 : 3) << 9 | kind << 13);
    o[n].x = near->x, o[n].y = near->y;
    if (rn(2)) o[n].x = (uint16_t)(3000 + rn(400)), o[n].y = (uint16_t)(3000 + rn(400)); /* out of sight, as in a large universe */
    if (kind == 0) o[n].mine_count = (int32_t)rn(3000), o[n].mine_type = (uint8_t)rn(3), o[n].detonating = 0;
    if (kind == 1) o[n].packet_target = (uint16_t)(rn(20) | rn(10) << 10 | (rn(2) << 15));
    if (kind == 2) o[n].wormhole_partner = (uint16_t)((12 + rn(count > 12 ? count - 12 : 1)) | 2 << 13);
    if (kind >= 2) o[n].id_kind = (uint16_t)(n | kind << 13);
  }
  DS_D(DS_MAP_OBJECTS) = table;
  DS_W(0x1892) = count, DS_W(0x1894) = 24;
}
static void some_orders(void)
{
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) {
    struct Fleet *f = LIN(live_fleet(n));
    if (f->waypoints == 0 || rn(3) == 0) continue;
    if (((struct WaypointListHdr *)LIN(f->waypoints))->capacity < 5) f->waypoints = rt_call_orig(12, 0x0568, FAR_CDECL, 3, sizeof(struct Waypoint), 3 + rn(5), 0);
    struct WaypointListHdr *h = LIN(f->waypoints);
    unsigned room_for = h->capacity, many = 1 + rn(room_for < 6 ? room_for : 6);
    f->waypoint_count = (uint16_t)many, h->count = (uint8_t)many;
    f->flags = (uint8_t)((f->flags & 0x79) | rn(2) << 1 | (rn(5) ? 0 : 0x80));
    f->battle_plan = 0;
    if (rn(12) == 0) memset(f->ship_count, 0, sizeof f->ship_count);
    if (rn(3) == 0) f->planet_id = NOBODYS, f->x = (uint16_t)(f->x + rn(9)), f->y = (uint16_t)(f->y + rn(9));
    for (unsigned k = 0; k < many; k++) {
      struct Waypoint *w = FLEET_WAYPOINT(f->waypoints, k);
      unsigned kind = 1u << rn(4);
      memset(w, 0, sizeof *w);
      const struct Fleet *to = any_fleet();
      w->x = to->x, w->y = to->y;
      if (k == 0) w->x = f->x, w->y = f->y;
      w->target_id = kind == 1 ? to->planet_id : kind == 2 ? (rn(5) ? to->id : 400) : kind == 8 && DS_W(0x1892) != 0 ? ((struct MapObject *)LIN(DS_D(DS_MAP_OBJECTS)))[rn(DS_W(0x1892))].id_kind : 0x7ff;
      if (kind == 1 && to->planet_id == NOBODYS) kind = 4;
      w->flags = (uint16_t)(kind << 8 | rn(10) << 4 | (rn(3) ? 0 : 0x2000));
      if (k < 2 && rn(2)) {
        w->flags |= WAYPOINT_TASK_PATROL;
        w->patrol_warp = (uint16_t)(rn(2) ? 0 : 5 + rn(5)), w->patrol_range = (uint16_t)rn(11);
      } else if (rn(6) == 0) {
        w->flags |= WAYPOINT_TASK_TRANSPORT;
      }
    }
  }
}
static void game_files(void)
{
  uint32_t scores = block_of(16 * sizeof(struct ScoreRecord));
  for (unsigned i = 0; i < 200; i++) {
    if (i % 10 == 0) load("hst");
    base_name();
    plain_files();
    DS_W(0xab0) = 0, DS_W(0xab4) = 0;
    some_objects();
    some_orders();
    /* fleets of others close to those that are on patrol */
    for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) {
      struct Fleet *f = LIN(live_fleet(n));
      if (rn(4)) continue;
      const struct Fleet *to = any_fleet();
      f->planet_id = NOBODYS, f->x = (uint16_t)(to->x + rn(60)), f->y = (uint16_t)(to->y + rn(60));
    }
    for (unsigned p = 0; p < 3; p++) {
      struct BattlePlan *plan = LIN(DS_D(DS_BATTLE_PLAN_PTRS + 4 * p));
      plan->targets = (uint8_t)((plan->targets & 0xf0) | (rn(3) ? 0 : rn(8)));
      plan->attack_who = (uint8_t)((plan->attack_who & 0xe0) | (rn(3) ? 3 : rn(8)));
      row(p)[0x54] = (uint8_t)((row(p)[0x54] & ~1) | (rn(6) == 0));
      if (rn(5) == 0) row(p)[0x4c] = 3;
    }
    static uint32_t queue;
    if (i % 10 == 0) queue = block_of(4 + 12 * sizeof(struct ProdItem)); /* with random entries, which are only copied */
    for (unsigned k = 4; k < 4 + 12 * sizeof(struct ProdItem); k++) ((uint8_t *)LIN(queue))[k] = (uint8_t)rnd();
    ((uint8_t *)LIN(queue))[2] = 12, ((uint8_t *)LIN(queue))[3] = (uint8_t)rn(13);
    for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) if (((struct Planet *)live_planet(n))->owner != NOBODYS) ((struct Planet *)live_planet(n))->queue = rn(3) ? queue : 0;
    for (unsigned k = 0; k < 16 * sizeof(struct ScoreRecord); k++) ((uint8_t *)LIN(scores))[k] = (uint8_t)rnd();
    DS_D(DS_SCORES) = rn(4) ? scores : 0;
    DS_B(0x80) = (uint8_t)((DS_B(0x80) & ~0x40) | (rn(2) ? 0x40 : 0));
    DS_B(0x792) = (uint8_t)((DS_B(0x792) & ~1) | (rn(5) == 0));
    DS_B(0x790) = (uint8_t)((DS_B(0x790) & ~2) | (rn(8) ? 2 : 0));
    DS_B(0x791) = (uint8_t)((DS_B(0x791) & ~8) | (rn(5) ? 0 : 8));
    DS_D(0x31c) = rn(3) ? 0 : 0x12345678;
    uint16_t turn = DS_W(0x82);
    if (rn(2)) DS_W(0x82) = (uint16_t)(turn + 25);
    uint16_t player = (uint16_t)(rn(6) == 0 ? NOBODYS : rn(3));
    if (live_want("441e") && player != NOBODYS) {
      DIFF(14, 0x441e, FAR_CDECL, player);
      if (DS_W(HANDLE) != NOBODYS) close_file();
    }
    if (live_want("35b0")) {
      strcpy((char *)LINN(room(100)), "LIVE");
      DS_W(g_throws) = i % 12 == 11;
      DIFF(14, 0x35b0, FAR_CDECL, room(100), player, player != NOBODYS && rn(3) == 0);
      DS_W(g_throws) = 0;
    }
    DS_W(0x82) = turn;
    DS_D(0x31c) = 0;
  }
  DS_B(0x790) &= (uint8_t)~2;
  DS_B(0x791) &= (uint8_t)~8;
}

static void closing(void)
{
  for (unsigned i = 0; i < 12; i++) {
    load(i % 4 == 3 ? "hst" : "m1");
    static const uint16_t windows[] = {0x14e, 0x177e, 0xbbe};
    for (unsigned k = 0; k < 3; k++) {
      if (((i >> k) & 1) == 0) continue;
      strcpy((char *)LINN(room(0)), "static");
      DS_W(windows[k]) = CreateWindow(MK_FP(MEM_SEL_DGROUP, room(0)), 0, WS_POPUP, 0, 0, 10, 10, DS_W(0x2806), 0, 0, 0);
    }
    if (i % 3 == 0) DS_W(0x7e) = 1;
    if (i % 4 == 1) DS_B(0x791) |= 1;
    if (i % 5 == 2) DS_W(0x4b74) = 0;
    if (i % 5 == 3) DS_D(0xda0) = 0;
    if (i % 2) g_selection_kind_maybe = 1 << i % 3, g_selected_object_id_maybe = (uint16_t)(i % 5);
    uint32_t battle_heap = g_battle_heap;
    if (i % 3 == 1 && battle_heap == 0) g_battle_heap = block_of(64);
    g_answer = 1067;
    DIFF(14, 0x2992, FAR_CDECL);
    g_battle_heap = battle_heap;
    for (unsigned k = 0; k < 3; k++) DS_W(windows[k]) = 0;
    DS_B(0x791) &= (uint8_t)~1;
  }
  g_answer = IDOK;
}

/* ---- blocks, marks and headers of files that are written ---- */

static void written_blocks(void)
{
  open_out();
  for (unsigned n = 0; n < 1024; n++) DS_B(room(0x1000) + n) = (uint8_t)rnd();
  if (live_want("5836")) {
    DS_W(g_no_throw) = 1;
    static const uint16_t sizes[] = {0, 1, 300, 1023};
    for (unsigned n = 0; n < 4; n++) DIFF(14, 0x5836, FAR_CDECL, room(0x1000), MEM_SEL_DGROUP, sizes[n]);
    uint16_t handle = DS_W(HANDLE);
    DS_W(HANDLE) = 77; /* no open file */
    DIFF(14, 0x5836, FAR_CDECL, room(0x1000), MEM_SEL_DGROUP, 10);
    DIFF(14, 0x5836, FAR_CDECL, room(0x1000), MEM_SEL_DGROUP, 0);
    DS_W(HANDLE) = handle;
    DS_W(g_no_throw) = 0;
  }
  if (live_want("579a"))
    for (unsigned n = 0; n < 60; n++) {
      static const uint16_t types[] = {BLK_END, BLK_FILE_HEADER, BLK_PLAYER, BLK_SCORE, 63};
      uint16_t type = types[n % 5], size = (uint16_t)(type == BLK_FILE_HEADER ? 16 : n < 5 ? 0 : rn(1024));
      if (type == BLK_FILE_HEADER) for (unsigned k = 0; k < 16; k++) DS_B(room(0x1000) + k) = (uint8_t)rnd();
      DIFF(14, 0x579a, FAR_CDECL, type, size, room(0x1000), MEM_SEL_DGROUP);
    }
  if (live_want("53f8")) {
    uint8_t a = DS_B(0x790), c = DS_B(0x792), high = DS_B(0x81);
    for (unsigned n = 0; n < 60; n++) {
      DS_B(0x790) = (uint8_t)rnd(), DS_B(0x792) = (uint8_t)rnd(), DS_B(0x81) = (uint8_t)rnd();
      DIFF(14, 0x53f8, FAR_CDECL, n % 4 == 3 ? NOBODYS : rn(16), rn(5), rn(2));
    }
    DS_B(0x790) = a, DS_B(0x792) = c, DS_B(0x81) = high;
  }
  close_file();
}
static void file_marks(void)
{
  static Blocks file[4], b;
  static const char *const names[] = {"LIVE.hst", "LIVE.m1", "LIVE.m2", "LIVE.m3"};
  base_name();
  for (unsigned k = 0; k < 4; k++) read_blocks(names[k], &file[k]);
  uint32_t game = DS_D(0x70);
  for (unsigned i = 0; i < 500; i++) {
    unsigned k = rn(4);
    copy_blocks(&b, &file[k]);
    uint8_t *h = b.block[0].data;
    *(uint16_ua *)(h + 14) = (uint16_t)rnd();
    switch (rn(16)) {
      case 0: *(uint16_ua *)(h + 8) = (uint16_t)rnd(); break;
      case 1: *(uint16_ua *)(h + 8) = (uint16_t)(0x2000 | (rn(2) ? 0x600 : 0xa40) | rn(32)); break;
      case 2: *(uint16_ua *)(h + 8) = (uint16_t)(rn(2) ? 0x1a00 : 0x3a00); break;
      case 3: *(uint16_ua *)(h + 8) = (uint16_t)(rn(2) ? 0x2620 : 0x2a60); break;
      case 4: h[4] ^= 1; break;
      case 5: b.block[0].type = 5; break;
      default: break;
    }
    for (unsigned n = 1; n < b.count; n++)
      if (b.block[n].type == BLK_PLAYER) b.block[n].data[7] = (uint8_t)(rn(3) ? b.block[n].data[7] | 0xe0 | rn(2) << 1 : rnd());
    write_blocks(names[k], &b);
    base_name();
    if (rn(20) == 0) DS_W(0x5764) = 'Z'; /* no such file */
    if (rn(12) == 0) DS_D(0x70) = 0;
    DS_W(0x76e) = rn(3) == 0;
    uint16_t player = k == 0 ? (uint16_t)rn(3) : (uint16_t)(k - 1);
    if (k != 0 && rn(12) == 0) player = (uint16_t)rn(16); /* whose record may not be in the file */
    static const uint16_t marks[] = {1, 2, 4, 8, 8, 3};
    DS_W(HANDLE) = NOBODYS;
    DIFF(14, 0x54ea, FAR_CDECL, (uint16_t)((k == 0 ? 2 : 3) | (rn(3) ? 0 : 0x2000)), player, marks[rn(6)], rn(12) ? rn(2) : 2);
    if (DS_W(HANDLE) != NOBODYS) close_file();
    DS_D(0x70) = game;
    DS_W(0x76e) = 0;
  }
  for (unsigned k = 0; k < 4; k++) write_blocks(names[k], &file[k]);
}

/* ---- what goes into a player's file ---- */

static uint32_t g_planet_xy_save[1000];
/* The universe pulled together, so that much is just in or just out of reach. */
static void close_together(unsigned width)
{
  for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) {
    uint16_t id = ((struct Planet *)live_planet(n))->id;
    DS_D(DS_PLANET_XY + 4 * id) = (1000 + rn(width)) | (uint32_t)(1000 + rn(width)) << 16;
  }
}
static void any_sight(unsigned i)
{
  static const uint8_t traits[] = {5, 6, 7, 2, 0, 1, 8};
  unsigned width = i % 4 == 0 ? 40 : 100 + rn(500), planets = DS_W(DS_PLANET_COUNT);
  for (unsigned p = 0; p < 3; p++) {
    row(p)[0x4c] = traits[(i + p) % 7];
    row(p)[0x54] = (uint8_t)((row(p)[0x54] & ~1) | (rn(6) == 0));
    row(p)[7] = (uint8_t)((row(p)[7] & ~1) | rn(2));
    for (unsigned k = 0; k < 6; k++) row(p)[0x1a + k] = (uint8_t)rn(27); /* for the scanner of the planets */
    for (unsigned d = 0; d < 26; d++) {
      uint32_t table = DS_D((d < 16 ? DS_SHIP_DESIGNS : DS_SB_DESIGNS) + 4 * p);
      if (table == 0) continue;
      struct ShipDesign *design = (struct ShipDesign *)LIN(table) + (d < 16 ? d : d - 16);
      design->flags = (uint8_t)((design->flags & ~1) | rn(2));
      design->seen_by_players = (uint16_t)(rnd() & rnd());
      if (d < 16) continue;
      design->rating = rn(4) == 0 ? 10000 : rn(10001);
      if (d >= 18) continue; /* the planets below have the first two */
      design->flags = (uint8_t)((design->flags & ~2) | (rn(8) ? 0 : 2));
      design->hull = (uint16_t)(32 + rn(5));
      design->slot_count = 12;
      design->slots[0] = (struct DesignSlot){.category = 0x200, .item = (uint8_t)rn(7), .count = (uint8_t)(rn(4) != 0)}; /* a stargate */
    }
  }
  close_together(width);
  for (unsigned n = 0; n < planets; n++) {
    struct Planet *p = (struct Planet *)live_planet(n);
    p->owner = (uint16_t)(rn(3) == 0 ? NOBODYS : rn(3));
    p->flags = (uint8_t)((p->flags & ~3) | rn(4) | (rn(2) << 1));
    p->info_level = (uint8_t)rn(8);
    p->starbase = (p->starbase & ~15u) | rn(2);
    if (p->owner == NOBODYS || DS_D(DS_SB_DESIGNS + 4 * p->owner) == 0) p->flags &= (uint8_t)~2;
    if (p->owner == NOBODYS) continue;
    p->surface_cargo[3] = 1 + rn(3000);
    if (rn(3) == 0) p->installations_2 |= 0x1f000;
  }
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) {
    struct Fleet *f = LIN(live_fleet(n));
    f->flags = (uint8_t)((f->flags & ~0x35) | rn(2) | (rn(8) ? 0 : 4) | (rn(3) ? 0 : 0x10) | (rn(2) ? 0x20 : 0));
    f->version = (uint8_t)rn(8);
    unsigned place = rn(5);
    const struct Planet *at = (struct Planet *)live_planet(rn(planets));
    const struct Fleet *other = LIN(live_fleet(rn(DS_W(DS_FLEET_COUNT))));
    f->planet_id = NOBODYS;
    f->xy = (1000 + rn(width)) | (uint32_t)(1000 + rn(width)) << 16;
    if (place <= 1) f->planet_id = at->id, f->xy = DS_D(DS_PLANET_XY + 4 * at->id);
    if (place == 2) f->planet_id = other->planet_id, f->xy = other->xy;
    if (f->waypoints != 0 && rn(2)) FLEET_WAYPOINT(f->waypoints, 0)->flags = (uint16_t)((FLEET_WAYPOINT(f->waypoints, 0)->flags & 0xfff0) | 3);
    if (rn(3) == 0) f->ship_count[rn(16)] = (uint16_t)rn(4);
    for (unsigned k = 0; k < 16; k++) /* only ships of designs that there are */
      if (((struct ShipDesign *)LIN(DS_D(DS_SHIP_DESIGNS + 4 * f->owner)))[k].flags & 2) f->ship_count[k] = 0;
  }
  some_objects();
  for (unsigned n = 0; n < DS_W(0x1892); n++) {
    struct MapObject *o = (struct MapObject *)LIN(DS_D(DS_MAP_OBJECTS)) + n;
    o->xy = (1000 + rn(width)) | (uint32_t)(1000 + rn(width)) << 16;
    if (rn(2)) o->seen_by_mask &= 0xfff8;
    if (n / 6 == 0) o->mine_count = (int32_t)rn(rn(2) ? 400 : 20000);
    if (rn(2)) o->known_to_mask &= 0xfff8;
    if (n / 6 == 1 && rn(6)) o->packet_target &= 0x7fff;
    if (n / 6 == 2) o->wormhole_state &= (uint16_t)(rn(6) ? 0xdfff : 0xffff), o->seen_mask &= (uint16_t)(rn(2) ? 0xfff8 : 0xffff);
    if (n / 6 == 3 && rn(6)) o->trader_motion &= 0xffef;
  }
}
/* Fleets with all kinds of scanners and cloaks: the ratings of their designs, which 7:0x31a2 takes from the designs while 0x790 has bit 1. */
static void any_scanners(void)
{
  for (unsigned p = 0; p < 3; p++)
    for (unsigned d = 0; d < 16; d++) {
      struct ShipDesign *design = (struct ShipDesign *)LIN(DS_D(DS_SHIP_DESIGNS + 4 * p)) + d;
      unsigned range = rn(4) == 0 ? 0x7ff : rn(400), inner = rn(2) ? 0 : rn(300), left = rn(2) ? 100 : 50 + rn(50);
      design->rating = range | inner << 11 | left << 22 | (rn(2) ? 0u : rn(4)) << 29;
    }
}
static void sights(void)
{
  memcpy(g_planet_xy_save, LINN(DS_PLANET_XY), sizeof g_planet_xy_save);
  uint8_t flags = DS_B(0x790);
  for (unsigned i = 0; i < 210; i++) {
    any_sight(i);
    any_scanners();
    DS_B(0x790) = (uint8_t)((flags & ~2) | (i % 5 ? 2 : 0));
    uint16_t player = (uint16_t)(i % 3);
    if (live_want("58e4")) DIFF(14, 0x58e4, FAR_CDECL, i % 8 == 7 ? NOBODYS : player);
    if (live_want("5d44")) DIFF(14, 0x5d44, FAR_CDECL, player);
    if (live_want("6340")) DIFF(14, 0x6340, FAR_CDECL, player);
    if (live_want("6bc0")) DIFF(14, 0x6bc0, FAR_CDECL, player);
    if (live_want("71a4")) DIFF(14, 0x71a4, FAR_CDECL, player);
    if (live_want("5872")) DIFF(14, 0x5872, FAR_CDECL, i % 8 == 7 ? NOBODYS : player);
  }
  DS_B(0x790) = flags;
  memcpy(LINN(DS_PLANET_XY), g_planet_xy_save, sizeof g_planet_xy_save);
}

/* The calls that the game made: the files it had open are closed by now, so there is another one to write to. */
static void calls_of_the_game(void)
{
  if (live_want("3244")) LIVE_FOR(0x3244, 0, LM_ALL) { open_out(); DIFF(14, 0x3244, FAR_CDECL, LA2); close_file(); }
  if (live_want("32a0")) LIVE_FOR(0x32a0, 1, LM_ALL) { open_out(); DIFF(14, 0x32a0, FAR_CDECL, LA2); close_file(); }
  if (live_want("342a")) LIVE_FOR(0x342a, 1, LM_ALL) { open_out(); DIFF(14, 0x342a, FAR_CDECL, LA3); close_file(); }
  if (live_want("444e")) LIVE_FOR(0x444e, 0, LM_ALL) { open_out(); DIFF(14, 0x444e, FAR_CDECL, LA1); close_file(); }
  if (live_want("4926")) LIVE_FOR(0x4926, 1, LM_ALL) { open_out(); DIFF(14, 0x4926, FAR_CDECL, LA4); close_file(); }
  if (live_want("4c86")) LIVE_FOR(0x4c86, 1, LM_ALL) { open_out(); DIFF(14, 0x4c86, FAR_CDECL, LA2); close_file(); }
  if (live_want("5028")) LIVE_FOR(0x5028, 1, LM_ALL) DIFF(14, 0x5028, FAR_CDECL, LA3);
  if (live_want("50d6")) LIVE_FOR(0x50d6, 0, LM_ALL) { open_out(); DIFF(14, 0x50d6, FAR_CDECL, LA3); close_file(); }
  if (live_want("51cc")) LIVE_FOR(0x51cc, 1, LM_ALL) DIFF(14, 0x51cc, FAR_CDECL, LA4);
  if (live_want("5872")) LIVE_FOR(0x5872, 1, LM_ALL) DIFF(14, 0x5872, FAR_CDECL, LA1);
  if (live_want("58e4")) LIVE_FOR(0x58e4, 1, LM_ALL) DIFF(14, 0x58e4, FAR_CDECL, LA1);
  if (live_want("5d44")) LIVE_FOR(0x5d44, 1, LM_ALL) DIFF(14, 0x5d44, FAR_CDECL, LA1);
  if (live_want("6340")) LIVE_FOR(0x6340, 1, LM_ALL) DIFF(14, 0x6340, FAR_CDECL, LA1);
  if (live_want("6bc0")) LIVE_FOR(0x6bc0, 1, LM_ALL) DIFF(14, 0x6bc0, FAR_CDECL, LA1);
  if (live_want("71a4")) LIVE_FOR(0x71a4, 1, LM_ALL) DIFF(14, 0x71a4, FAR_CDECL, LA1);
  if (live_want("35b0")) LIVE_FOR(0x35b0, 0, LM_ALL) { forget_code(); DIFF(14, 0x35b0, FAR_CDECL, LA3); } /* the switches are gone */
}

static void scenarios(void)
{
  g_answer = IDOK;
  user_wait_hook = answer_dialog;
  if (live_want("0508"))
    LIVE_FOR(0x0508, 0, LM_ALL) {
      forget_code(); /* the switches of the call before are gone */
      write_orders();
      plain_files();
      let_files_throw();
      DS_W(g_throws) = 0;
      DIFF(14, 0x0508, FAR_CDECL, LA2);
    }
  forget_code(); /* the switches are gone */
  g_live_rep = 0;
  load("m1");
  CHECK(DS_W(0x14c) == 0 && DS_W(DS_FLEET_COUNT) != 0);
  (void)rt_call_orig(9, 0x80da, FAR_CDECL, 1, 0);
  if (live_want("0000")) designs();
  if (live_want("1f0c")) planets();
  if (live_want("235e")) fleets();
  if (live_want("271a")) battle_plans();
  if (live_want("27d4")) old_battles();
  if (live_want("2898") || live_want("2908")) save_dialog();
  let_files_throw();
  small_ones();
  raw_files();
  if (live_want("2caa") || live_want("2f40") || live_want("2f88")) headers();
  written_blocks();
  if (live_want("54ea")) file_marks();
  record_writers();
  if (live_want("35b0") || live_want("441e")) game_files();
  if (live_want("444e") || live_want("5028") || live_want("51cc")) {
    load("hst");
    if (live_want("444e")) battles();
    seen_things();
  }
  if (live_want("5872") || live_want("58e4") || live_want("5d44") || live_want("6340") || live_want("6bc0") || live_want("71a4")) {
    load("hst");
    sights();
  }
  if (live_want("2992")) closing();
  load("m1");
  if (live_want("0508")) whole_game();
  g_live_rep = 0;
  if (live_want("0000")) LIVE_FOR(0x0000, 3, LM_ALL) DIFF(14, 0x0000, FAR_CDECL, LA4);
  if (live_want("0370")) players();
  if (live_want("1f0c")) LIVE_FOR(0x1f0c, 6, LM_ALL) DIFF(14, 0x1f0c, FAR_CDECL, LA5);
  if (live_want("235e")) LIVE_FOR(0x235e, 0, LM_ALL) DIFF(14, 0x235e, FAR_CDECL, LA2);
  if (live_want("271a")) LIVE_FOR(0x271a, 1, LM_ALL) DIFF(14, 0x271a, FAR_CDECL, LA5);
  calls_of_the_game();
}

int main(void) { return live_main(14, targets, sizeof targets / sizeof targets[0], play, scenarios); }
