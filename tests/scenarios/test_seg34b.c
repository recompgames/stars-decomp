/* Segment 34, part 2 (34:0x0958 to 34:0x11ad, the C runtime library) DIFF against the original machine code.
 * The game is started and plays a turn, so that the start-up code has run and real calls of the file and copy functions are recorded (live.h).
 * Functions with register arguments start from g_in; functions with x87 arguments from fp80_stack.
 *
 * Test doubles, both only where the real thing never comes back:
 *  - FatalAppExit and FatalExit. The original ends the program there. The double of FatalExit gives the entry registers back and returns to the
 *    caller of the function under test; the C version returns from its FatalExit. The calls, the text and all memory are compared.
 *  - WinMain (3:0x0000) for the start-up function that calls it: a thunk that logs the five arguments (WinMain has its own DIFF in test_seg03.c). */
#include "live.h"

#include <math.h>

#include "runtime/fp80.h"

static const LiveTarget targets[] = {{0x0958, 3}, {0x09d2, 2}, {0x0c52, 4}, {0x0c98, 5}};

static void play(void)
{
  live_new_game(2, 0, 34);
  live_play_turns(2, 1);
}

static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }

/* DIFF of a function with register arguments starts from g_in. */
static Regs16 g_in;
static int g_conv;
static void crt_diff(uint16_t off, int conv, const uint16_t *args, int nargs)
{
  g_conv = conv;
  if (conv != REGISTER && conv != NEAR_REGISTER) {
    live_diff(34, off, conv, args, nargs);
    return;
  }
#ifdef LIVE_MUTANTS
  if (difftest_run(34, off, conv, NULL, 0, &g_in).status == DT_FAIL) _exit(1);
#else
  (void)difftest_diff_regs(34, off, conv, &g_in);
#endif
}
#undef DIFF
#define DIFF(seg, off, conv, ...)                                        \
  ({                                                                     \
    const uint16_t dt_a_[] = {0, ##__VA_ARGS__};                         \
    crt_diff((off), (conv), dt_a_ + 1, (int)(sizeof dt_a_ / 2) - 1);     \
  })

static uint16_t lo(uint32_t v) { return (uint16_t)v; }
static uint16_t hi(uint32_t v) { return (uint16_t)(v >> 16); }
static uint16_t some_flags(void) { return (uint16_t)(rnd() & 0x08d5); }
static void some_registers(void)
{
  g_in = (Regs16){.ax = (uint16_t)rnd(), .bx = (uint16_t)rnd(), .cx = (uint16_t)rnd(), .dx = (uint16_t)rnd(), .si = (uint16_t)rnd(),
                  .di = (uint16_t)rnd(), .bp = (uint16_t)rnd(), .flags = some_flags()};
}

/* ---- DOS errors, files ---- */

static void dos_errors(void)
{
  for (unsigned code = 0; code < 256; code++) {
    some_registers();
    g_in.ax = (uint16_t)(code | (rn(4) ? 0 : rnd() & 0xff00));
    if (live_want("1173")) DIFF(34, 0x1173, NEAR_REGISTER);
    if (live_want("116d")) DIFF(34, 0x116d, REGISTER);
  }
  /* The exits: a frame of the caller in DGROUP, with DS and BP + 1 in it and the return address above. */
  for (unsigned i = 0; i < 200; i++) {
    uint16_t frame = (uint16_t)(room(0x100) + 2 * rn(8));
    some_registers();
    g_in.bp = frame;
    g_in.ax = (uint16_t)(rn(2) ? rn(40) : rnd());
    if (i % 2) g_in.flags |= 1; else g_in.flags &= 0xfffe;
    DS_W(frame - 2) = MEM_SEL_DGROUP;
    DS_W(frame) = (uint16_t)(rn(8) ? rnd() : rn(3));
    DS_W(frame + 2) = HARNESS_THUNK_RET_OFF;
    DS_W(frame + 4) = MEM_SEL_THUNK;
    if (live_want("113c")) DIFF(34, 0x113c, REGISTER);
    if (live_want("1149")) DIFF(34, 0x1149, REGISTER);
    if (live_want("115b")) DIFF(34, 0x115b, REGISTER);
  }
}

static void files(void)
{
  static const char *const paths[] = {"*.*", "C:\\*.*", "C:\\STARS\\*.EXE", "*.HST", "NONE.XYZ", "Z:\\NO\\*.*", "", "C:\\STARS", "C:\\NO\\WHERE\\X", "?????.*"};
  static const uint16_t kinds[] = {0, 8, 16, 63};
  vfs_put("C:\\STARS\\ONE.HST", "one", 3);
  if (live_want("0958")) {
    LIVE_FOR(0x0958, 0, 0) DIFF(34, 0x0958, FAR_CDECL, LA3);
    for (unsigned i = 0; i < 40; i++) {
      strcpy(LINN(room(0)), paths[i % 10]);
      for (unsigned n = 0; n < 43; n++) DS_B(room(0x80) + n) = (uint8_t)rnd();
      DIFF(34, 0x0958, FAR_CDECL, room(0), kinds[i / 10], room(0x80));
    }
  }
  if (live_want("09d2")) {
    LIVE_FOR(0x09d2, 0, 0) DIFF(34, 0x09d2, FAR_CDECL, LA2);
    for (unsigned drive = 0; drive < 8; drive++) DIFF(34, 0x09d2, FAR_CDECL, (uint16_t)(drive | (rnd() & 0xff00)), room(0));
  }
}

/* ---- arithmetic ---- */

static uint32_t some_number(void)
{
  static const uint32_t edges[] = {0, 1, 2, 0x7fff, 0x8000, 0xffff, 0x10000, 0x10001, 0x7fffffff, 0x80000000, 0x80000001, 0xffff0000, 0xffff0001, 0xfffffffe, 0xffffffff};
  return rn(3) == 0 ? edges[rn(sizeof edges / sizeof edges[0])] : rn(4) == 0 ? 0 - (rnd() >> rn(32)) : rnd() >> rn(32);
}
static void arithmetic(void)
{
  for (unsigned i = 0; i < 700; i++) {
    uint32_t right = some_number(), left = some_number();
    if (rn(3) == 0) left = right * rn(70000) - rn(2); /* near a multiple: the estimate of the quotient is one too high */
    if (live_want("0ab6")) DIFF(34, 0x0ab6, FAR_PASCAL, hi(right), lo(right), hi(left), lo(left));
    if (right == 0) continue; /* a divide error */
    if (live_want("0a1c")) DIFF(34, 0x0a1c, FAR_PASCAL, hi(right), lo(right), hi(left), lo(left));
    if (live_want("0ae8")) DIFF(34, 0x0ae8, FAR_PASCAL, hi(right), lo(right), hi(left), lo(left));
    if (live_want("0b88")) DIFF(34, 0x0b88, FAR_PASCAL, hi(right), lo(right), hi(left), lo(left));
    if (live_want("0be8")) DIFF(34, 0x0be8, FAR_PASCAL, hi(right), lo(right), hi(left), lo(left));
  }
}

/* ---- text and memory ---- */

static void texts(void)
{
  static const char letters[] = "aAbBzZ@[`{\x80\xc1\xe1 ";
  if (!live_want("0c52")) return;
  LIVE_FOR(0x0c52, 0, 0) DIFF(34, 0x0c52, FAR_CDECL, LA4);
  for (unsigned i = 0; i < 300; i++) {
    uint8_t *a = LINN(room(0)), *b = LINN(room(0x40));
    unsigned n = rn(8);
    for (unsigned k = 0; k < n; k++) {
      a[k] = b[k] = (uint8_t)letters[rn(sizeof letters - 1)];
      if (((a[k] | 32) >= 'a') && ((a[k] | 32) <= 'z') && rn(2)) b[k] ^= 32;
      if (rn(12) == 0) b[k] = (uint8_t)letters[rn(sizeof letters - 1)];
    }
    a[n] = b[n] = 0;
    if (rn(4) == 0) b[rn(n + 1)] = 0;
    DIFF(34, 0x0c52, FAR_CDECL, room(0), MEM_SEL_DGROUP, room(0x40), MEM_SEL_DGROUP);
  }
}

static void copies(void)
{
  enum { BLOCK = 200000 };
  if (!live_want("0c98")) return;
  LIVE_FOR(0x0c98, 0, 0) DIFF(34, 0x0c98, FAR_CDECL, LA5);
  uint32_t block = GlobalLock(GlobalAlloc(0x42, BLOCK));
  CHECK(block != 0);
  if (block == 0) return;
  for (uint32_t i = 0; i < BLOCK; i++) *(uint8_t *)LIN(HUGE_ADD(block, i)) = (uint8_t)rnd();
  for (unsigned i = 0; i < 300; i++) {
    uint32_t length = rn(5) == 0 ? rn(4) : rn(20) == 0 ? 0xffff - rn(3) : rn(3000);
    uint32_t border = 65536u * (1 + rn(2)), from = border - rn(rn(2) ? 8 : 3000) + rn(rn(2) ? 8 : 100), to;
    if (rn(2)) from = border - length + rn(3) - 1; /* ends at the border */
    to = rn(4) == 0 ? rn(BLOCK - 65536) : from + rn(rn(2) ? 6 : 6000) - rn(rn(2) ? 6 : 6000);
    if (rn(4) == 0) to = from + length + rn(3) - 1; /* the target begins at the last byte of the source, or just after it */
    if (to >= BLOCK) to = 0;
    if (from + length > BLOCK) from = BLOCK - length;
    if (to + length > BLOCK) to = BLOCK - length;
    DIFF(34, 0x0c98, FAR_CDECL, ARG32(HUGE_ADD(block, to)), ARG32(HUGE_ADD(block, from)), (uint16_t)length);
  }
}

/* ---- math ---- */

static void operands(unsigned n, double st0, double st1)
{
  fp80_stack[0] = fp80_from_f64(st0);
  fp80_stack[1] = fp80_from_f64(st1);
  fp80_stack_count = n;
  g_fp_skip_operand_store_maybe = (uint8_t)(rn(3) == 0);
}
static double some_double(double most) { return ((double)rnd() - 2147483648.0) / 2147483648.0 * most; }

static void math(void)
{
  DS_W(0x1df0) = 3;
  harness_set_fpcw(FPU_CW_DEFAULT);
  fp80_set_cw(FPU_CW_DEFAULT);
  for (unsigned i = 0; i < 200; i++) {
    double a = i == 0 ? 0 : i < 20 ? i * i : fabs(some_double(rn(2) ? 10 : 1e12));
    uint32_t halves[2];
    memcpy(halves, &a, sizeof halves);
    g_fp_skip_operand_store_maybe = (uint8_t)(rn(3) == 0);
    if (live_want("0d62")) DIFF(34, 0x0d62, FAR_CDECL, ARG32(halves[0]), ARG32(halves[1]));
    operands(1 + rn(2), a, 7);
    if (live_want("0d68")) DIFF(34, 0x0d68, FAR_CDECL);
    operands(2, i % 10 == 0 ? 0 : i % 10 == 1 ? 3 : some_double(20), fabs(some_double(rn(2) ? 3 : 1000)) + 0.001);
    if (live_want("0d84")) DIFF(34, 0x0d84, FAR_CDECL);
    operands(1, i == 0 ? 0 : some_double(rn(2) ? 7 : 1e6), 0);
    if (live_want("0daa")) DIFF(34, 0x0daa, FAR_CDECL);
    if (live_want("0db0")) DIFF(34, 0x0db0, FAR_CDECL);
    double x = some_double(rn(2) ? 1 : 1000), y = some_double(rn(2) ? 1 : 1000);
    if (i % 8 == 0) x = 0;
    else if (i % 8 == 1) y = 0;
    operands(2, x, y);
    if (live_want("0de0")) DIFF(34, 0x0de0, FAR_CDECL);
    static const double casts[] = {0, -0.0, 0.5, -0.5, 1.5, -1.5, 0.999999999, 2147483647.5, -2147483648.5, 4294967301.0, 1e18, 1e19, -1e30, 32767.99};
    operands(1 + rn(3), i < 14 ? casts[i] : some_double(rn(2) ? 100 : 1e10), 5);
    fp80_stack[2] = fp80_from_i32(9);
    if (live_want("0de6")) DIFF(34, 0x0de6, FAR_CDECL);
  }
  fp80_stack_count = 0;
  g_fp_skip_operand_store_maybe = 0;
  for (unsigned i = 0; i < 10; i++) g_crt_float_format_table[i] = (uint16_t)rnd();
  if (live_want("0e24")) DIFF(34, 0x0e24, FAR_CDECL);
}

/* ---- the end of the program ---- */

static unsigned g_exits_original, g_exits_c;
static void fatal_message(const char *text) { if (strcmp(text, "FatalExit code 0x00FF") == 0) g_exits_c++; }
static void entry_registers_back(Regs16 *r)
{
  r->ax = g_in.ax; r->bx = g_in.bx; r->cx = g_in.cx; r->dx = g_in.dx; r->si = g_in.si; r->di = g_in.di; r->bp = g_in.bp;
  r->es = 0;
  r->flags = g_in.flags;
}
static void app_exit_double(HCall *c) { c->ret = 0; }
static void exit_double(HCall *c)
{
  bool near = g_conv == NEAR_REGISTER;
  uint16_t *back = LIN(MK_FP(c->regs->ss, c->regs->sp));
  if (hcall_word(c, 0) == 0xff) g_exits_original++;
  back[0] = near ? harness_near_return_offset(SEG_SEL(34)) : HARNESS_THUNK_RET_OFF;
  back[1] = near ? SEG_SEL(34) : MEM_SEL_THUNK;
  entry_registers_back(c->regs);
}
static void expect_exit(void)
{
  CHECK_EQ(g_exits_original, 1);
  CHECK_EQ(g_exits_c, 1);
  g_exits_original = g_exits_c = 0;
  kernel_fatal_pending = 0;
}
static void overflow_double(HCall *c) { entry_registers_back(c->regs); }

static void exits(void)
{
  static const uint16_t errors[] = {0, 2, 3, 8, 9, 18, 20, 21, 101, 103, 120, 252, 255, 7777};
  kernel_fatal_hook = fatal_message;
  harness_register("KERNEL", 137, app_exit_double);
  harness_register("KERNEL", 1, exit_double);
  if (live_want("0e64")) DIFF(34, 0x0e64, FAR_CDECL);
  for (unsigned i = 0; live_want("10f9") && i < sizeof errors / sizeof errors[0]; i++) {
    some_registers();
    g_in.ax = errors[i];
    DIFF(34, 0x10f9, REGISTER);
    expect_exit();
  }
  if (live_want("10f4")) {
    DIFF(34, 0x10f4, FAR_CDECL);
    expect_exit();
  }
  if (live_want("0e88")) {
    DIFF(34, 0x0e88, FAR_CDECL);
    expect_exit();
  }
}

static void stack(void)
{
  uint16_t top = harness_stack_top(), limit = (uint16_t)(harness_stack_limit() + 64);
  uint16_t was_lowest = DS_W(0xa), was_used = DS_W(0xc), was_floor = DS_W(0x18d6);
  uint32_t was_handler = DS_D(0x1a6e);
  DS_W(0xa) = limit;
  for (unsigned i = 0; i < 120; i++) {
    some_registers();
    g_in.ax = (uint16_t)rn(rn(2) ? 20 : (uint32_t)(top - limit - 16));
    DS_W(0xc) = (uint16_t)(rn(2) ? top - rn(3000) : rnd());
    if (live_want("0eae")) DIFF(34, 0x0eae, REGISTER);
    if (live_want("0e8e")) DIFF(34, 0x0e8e, NEAR_REGISTER);
    DS_W(0x18d6) = (uint16_t)(i == 0 ? top : i == 1 ? 0xffff : rn(top));
    if (live_want("119a")) DIFF(34, 0x119a, FAR_CDECL);
  }
  /* No room: more than SP itself, and below the lowest address allowed. */
  for (unsigned i = 0; i < 4; i++) {
    some_registers();
    g_in.ax = (uint16_t)(i % 2 ? 0xfff0 : top - limit + 8);
    if (i < 2 && live_want("0eae")) {
      DIFF(34, 0x0eae, REGISTER);
      expect_exit();
    }
    if (i >= 2 && live_want("0e8e")) {
      DIFF(34, 0x0e8e, NEAR_REGISTER);
      expect_exit();
    }
  }
  /* A handler of the program: code that pushes the return address of the harness and goes on in a thunk, which logs the call. */
  uint32_t thunk = harness_add_import("TEST34", 1, "overflow", HK_PASCAL, 0, HR_NONE, overflow_double);
  uint8_t code[] = {0x68, (uint8_t)MEM_SEL_THUNK, (uint8_t)(MEM_SEL_THUNK >> 8), 0x68, (uint8_t)HARNESS_THUNK_RET_OFF, (uint8_t)(HARNESS_THUNK_RET_OFF >> 8),
                    0xea, (uint8_t)thunk, (uint8_t)(thunk >> 8), (uint8_t)(thunk >> 16), (uint8_t)(thunk >> 24)};
  DS_D(0x1a6e) = MK_FP(harness_alloc_code(code, sizeof code), 0);
  if (live_want("0eae")) DIFF(34, 0x0eae, REGISTER);
  DS_D(0x1a6e) = was_handler;
  DS_W(0xa) = was_lowest;
  DS_W(0xc) = was_used;
  DS_W(0x18d6) = was_floor;
}

/* ---- start-up ---- */

static void winmain_double(HCall *c) { c->ret = 0x1234; }
static void start(void)
{
  if (!live_want("0e38")) return;
  uint8_t *entry = LIN(MK_FP(SEG_SEL(3), 0)), was[5];
  uint32_t thunk = harness_add_import("TEST34", 2, "WinMain", HK_PASCAL, 10, HR_RET16, winmain_double);
  memcpy(was, entry, sizeof was);
  entry[0] = 0xea;
  memcpy(entry + 1, &thunk, 4);
  DIFF(34, 0x0e38, FAR_CDECL, 1, 2, 3);
  for (uint16_t at = 0x18d8; at <= 0x18e0; at += 2) DS_W(at) = (uint16_t)rnd();
  DIFF(34, 0x0e38, FAR_CDECL, 1, 2, 3);
  memcpy(entry, was, sizeof was);
}

/* DIFF does not compare the stack, where argv and its texts stay: compare that block too. */
static void compare_argument_block(void)
{
  size_t size = mem_size();
  uint8_t *before = malloc(size), block[2][1024];
  uint16_t at[2];
  memcpy(before, mem_arena(), size);
  for (unsigned c = 0; c < 2; c++) {
    if (c) (void)rt_call_far(MK_FP(SEG_SEL(34), 0x0ee2), FAR_CDECL, NULL, 0);
    else (void)rt_call_orig(34, 0x0ee2, FAR_CDECL, 0);
    at[c] = DS_W(0x1948);
    uint16_t bytes = (uint16_t)(harness_stack_top() - at[c]);
    CHECK(bytes >= 6 && bytes < sizeof block[c]);
    memset(block[c], 0, sizeof block[c]);
    if (bytes < sizeof block[c]) {
      /* the word at the end may be padding that nobody writes */
      uint16_t last = DS_W(at[c] + 2 * (DS_W(0x1946) - 1)), used = (uint16_t)(2 * (DS_W(0x1946) + 1));
      if (DS_W(0x1946) > 1) used = (uint16_t)(last + strlen(LINN(last)) + 1 - at[c]);
      CHECK(used <= bytes);
      memcpy(block[c], LINN(at[c]), used);
    }
    memcpy(mem_arena(), before, size);
  }
  CHECK_EQ(at[0], at[1]);
  CHECK(memcmp(block[0], block[1], sizeof block[0]) == 0);
  free(before);
}

static void arguments(void)
{
  static const char *const tails[] = {"", " ", "game", " game.hst  -a\t-b ", "\"two words\" x", "a\\b \\\\c d\\\\", "\\\"q\\\" z", "\"a\\\"b\" c", "\"a\\\\\" b",
                                      "\"open to the end", "x\"y z\"w", "\"\"", "\"\" a \"\"", "\"\\x\\\\y\"", "\\\\\\\"three", "\"\\\\\\\"three", "a\\", "\"a\\"};
  uint8_t *tail = LIN(MK_FP(DS_W(0x190c), 0x81));
  if (!live_want("0ee2")) return;
  for (unsigned i = 0; i < 160; i++) {
    unsigned n = sizeof tails / sizeof tails[0];
    char text[40] = "";
    if (i < 2 * n) strcpy(text, tails[i / 2]);
    else for (unsigned k = 0; k < rn(30) + 1; k++) text[k] = "ab \t\"\"\\\\\\"[rn(9)], text[k + 1] = 0;
    strcpy((char *)tail, text);
    tail[strlen(text)] = i % 2 ? '\r' : 0;
    DIFF(34, 0x0ee2, FAR_CDECL);
    compare_argument_block();
  }
}

static void environment(void)
{
  static const char some[][60] = {"\0", "A=1\0", "PATH=C:\\;C:\\DOS\0X=\0LAST=yes\0", "_C_FILE_INFO=AB\0B=2\0", "A=1\0_C_FILE_INFO=\0B=2\0", "_C_FILE_INF=1\0_D=2\0", "ODD=12\0"};
  uint8_t *env = LIN(GetDOSEnvironment()), was[60];
  if (!live_want("1064")) return;
  DIFF(34, 0x1064, FAR_CDECL);
  CHECK(desc_limit(FP_SEG(GetDOSEnvironment())) >= sizeof was - 1);
  memcpy(was, env, sizeof was);
  for (unsigned i = 0; i < sizeof some / sizeof some[0]; i++) {
    memcpy(env, some[i], sizeof was);
    DIFF(34, 0x1064, FAR_CDECL);
  }
  memcpy(env, was, sizeof was);
}

/* With a full near heap the start-up functions end the program. */
static void no_room(void)
{
  for (uint16_t bytes = 0x4000; bytes > 1; bytes /= 2)
    while (LocalAlloc(0x20, bytes) != 0) {}
  if (live_want("0ee2")) {
    DIFF(34, 0x0ee2, FAR_CDECL);
    expect_exit();
  }
  if (live_want("1064")) {
    DIFF(34, 0x1064, FAR_CDECL);
    expect_exit();
  }
}

static void scenarios(void)
{
  dos_errors();
  files();
  arithmetic();
  texts();
  copies();
  math();
  exits();
  stack();
  start();
  arguments();
  environment();
  no_room();
}

int main(void) { return live_main(34, targets, sizeof targets / sizeof targets[0], play, scenarios); }
