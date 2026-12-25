/* Segment 34, part 3 (34:0x11ae to 34:0x1ea1, the C runtime library) DIFF against the original machine code.
 * The game is started and plays a turn, so that the start-up code has run (live.h). Functions with register arguments start from g_in; functions
 * with x87 arguments from fp80_stack.
 *
 * Test doubles, only where the real thing never comes back: FatalAppExit and FatalExit, as in test_seg34b.c, and once 34:0x0e64 (the banner of the
 * runtime errors), which would call itself for ever when a program that has no error output says it has one. */
#include "live.h"

#include <math.h>

#include "runtime/fp80.h"

static const LiveTarget targets[] = {{0x11ae, 1}, {0x1e96, 1}, {0x1de4, 1}};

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

static uint16_t some_flags(void) { return (uint16_t)(rnd() & 0x08d5); }
static void some_registers(void)
{
  g_in = (Regs16){.ax = (uint16_t)rnd(), .bx = (uint16_t)rnd(), .cx = (uint16_t)rnd(), .dx = (uint16_t)rnd(), .si = (uint16_t)rnd(),
                  .di = (uint16_t)rnd(), .bp = (uint16_t)rnd(), .flags = some_flags()};
}


static uint16_t lo(uint32_t v) { return (uint16_t)v; }
static uint16_t hi(uint32_t v) { return (uint16_t)(v >> 16); }

/* ---- numbers and text ---- */

static const char *const g_numbers[] = {"0", "12", "-7", "+42", "  \t 99x", "4294967295", "99999999999", "-2147483648", "", "abc", "--3", "+-3", "- 5", "1.5", "-1.5e3", "2e-5",
                                        "1e300", "-1e-300", ".25", "\r\n\v\f 8.125", "3.1415926535897931", "1E+20 rest", "0.1", "1e5000", "1d2"};
enum { NUMBERS = sizeof g_numbers / sizeof g_numbers[0] };

static void texts(void)
{
  for (unsigned i = 0; i < 200; i++) {
    char *text = LINN(room(0));
    if (i < NUMBERS) strcpy(text, g_numbers[i]);
    else snprintf(text, 80, i % 2 ? "%.*g;" : "%.*f ", (int)rn(12), ((double)rnd() - 2e9) * pow(10, (double)rn(30) - 20));
    if (live_want("11ae")) DIFF(34, 0x11ae, FAR_CDECL, room(0));
    if (live_want("1e96")) DIFF(34, 0x1e96, FAR_CDECL, room(0));
    if (live_want("170a")) {
      if (fabs(atof(text)) < 1e30) /* a double that no float holds is an exception */
        DIFF(34, 0x170a, FAR_CDECL, 0, room(0x81), MEM_SEL_DGROUP, room(0));
      DIFF(34, 0x170a, FAR_CDECL, 1, room(0x80), MEM_SEL_DGROUP, room(0));
    }
  }
  for (unsigned i = 0; i < 400; i++) {
    static const uint16_t bases[] = {10, 10, 16, 2, 36, 8};
    uint32_t number = rnd() >> rn(32);
    uint16_t frame = (uint16_t)(room(0x100) + 2 * rn(8));
    if (rn(3) == 0) number = 0 - number;
    if (i < 6) number = i % 3;
    if (live_want("1202")) DIFF(34, 0x1202, FAR_PASCAL, (uint16_t)(rnd() | 7), (uint16_t)rnd(), (uint16_t)rnd(), (uint16_t)rnd());
    some_registers();
    g_in.bp = frame;
    g_in.ax = lo(number);
    g_in.dx = hi(number);
    g_in.bx = (uint16_t)((rnd() & 0xff00) | rn(2));
    g_in.cx = bases[rn(6)];
    g_in.di = (uint16_t)(room(0) + rn(2));
    DS_W(frame) = (uint16_t)rnd();
    DS_W(frame + 2) = HARNESS_THUNK_RET_OFF;
    DS_W(frame + 4) = MEM_SEL_THUNK;
    if (live_want("122e")) DIFF(34, 0x122e, REGISTER);
  }
}

/* ---- floating point numbers as text ---- */

static void put_double(uint16_t at, double number) { memcpy(LINN(at), &number, sizeof number); }
static double some_magnitude(void)
{
  static const double some[] = {0, 1, -1, 0.5, 9.5, 99.9999996, 999999.9, -0.00001, 0.0001, 0.00009999999, 123456, -1234567, 1e100, -1e-101, 1.7976931348623157e308, 5e-5, 0.05, 1e10};
  return rn(2) ? some[rn(sizeof some / sizeof some[0])] : ((double)rnd() - 2147483648.0) * pow(10, (double)rn(rn(2) ? 24 : 200) - (rn(2) ? 18 : 100));
}

static void formats(void)
{
  enum { NUMBER = 0, TEXT = 0x40 };
  harness_set_fpcw(FPU_CW_DEFAULT); /* crt_fltout keeps the control word in memory */
  fp80_set_cw(FPU_CW_DEFAULT);
  for (unsigned i = 0; i < 400; i++) {
    double number = i < 2 ? 0 : some_magnitude();
    uint16_t places = (uint16_t)(rn(6) == 0 ? 0 : rn(9)), capital = (uint16_t)rn(2);
    static const char letters[] = "eEfgG";
    put_double(room(NUMBER), number);
    for (unsigned k = 0; k < 400; k++) DS_B(room(TEXT) + k) = (uint8_t)rnd();
    DS_B(0x1c5a) = 0;
#define NUMBER_AND_TEXT room(NUMBER), MEM_SEL_DGROUP, room(TEXT), MEM_SEL_DGROUP
    if (live_want("1754")) DIFF(34, 0x1754, FAR_CDECL, NUMBER_AND_TEXT, places, capital);
    if (live_want("1a8c")) DIFF(34, 0x1a8c, FAR_CDECL, NUMBER_AND_TEXT, places, capital);
    char format = letters[rn(5)];
    if (fabs(number) > 1e40) format = 'g';
    if (live_want("1b62")) DIFF(34, 0x1b62, FAR_CDECL, NUMBER_AND_TEXT, (uint16_t)format, places, capital);
    if (fabs(number) < 1e40 && live_want("190a")) DIFF(34, 0x190a, FAR_CDECL, NUMBER_AND_TEXT, places);
    /* The parts of %g: the digits are in the text already, and the number has been taken apart. */
    uint16_t halves[4];
    memcpy(halves, &number, sizeof halves);
    uint16_t decimal = CALL16(crt_fltout, halves[0], halves[1], halves[2], halves[3]);
    int16_t exponent = (int16_t)(DS_W(decimal + 2) - 1);
    DS_W(0x24f0) = decimal;
    DS_W(0x1c5c) = (uint16_t)exponent;
    snprintf(LINN(room(TEXT)), 80, "%s%.*s", number < 0 ? "-" : "", places, "12345678901234567890");
    if (live_want("18d6")) DIFF(34, 0x18d6, FAR_CDECL, NUMBER_AND_TEXT, places, capital);
    if (exponent > -20 && exponent < 20) {
      uint16_t digits = (uint16_t)(rn(3) == 0 && exponent >= 0 ? exponent : exponent + rn(5));
      if (live_want("1a5a")) DIFF(34, 0x1a5a, FAR_CDECL, NUMBER_AND_TEXT, digits);
      DS_B(0x1c5a) = 1;
      if (live_want("190a")) DIFF(34, 0x190a, FAR_CDECL, NUMBER_AND_TEXT, digits);
      DS_B(0x1c5a) = 0;
    }
    DS_B(0x1c5a) = 1;
    if (live_want("1754")) DIFF(34, 0x1754, FAR_CDECL, NUMBER_AND_TEXT, places, capital);
    DS_B(0x1c5a) = 0;
    if (live_want("16d4")) DIFF(34, 0x16d4, FAR_CDECL, room(NUMBER));
    if (live_want("1bd0")) DIFF(34, 0x1bd0, NEAR_PASCAL, MEM_SEL_DGROUP, room(TEXT), (uint16_t)rn(4));
  }
  static const char *const some[] = {"12", "7", "-15", "1e+005", "E12", "e5", "1.500", "1.000", "1.", "120", "-2.50e+010", "3.00E-004", "0.0", "", ".", ".00", "1.0001"};
  for (unsigned i = 0; i < sizeof some / sizeof some[0]; i++) {
    strcpy(LINN(room(TEXT)), some[i]);
    if (live_want("15da")) DIFF(34, 0x15da, FAR_CDECL, room(TEXT), MEM_SEL_DGROUP);
    if (live_want("1650")) DIFF(34, 0x1650, FAR_CDECL, room(TEXT), MEM_SEL_DGROUP);
  }
}

/* ---- math ---- */

enum { SQRT = 0x1aae, POW = 0x1af8, SIN = 0x1b82, COS = 0x1b9a, ATAN2 = 0x1c2a, LOG10 = 0x1b28, LOG = 0x1b40 };
/* The callers of the math functions use only the x87 result, or AX when it points to the result. */
enum { SCRATCH = DT_REG_BX | DT_REG_CX | DT_REG_DX | DT_REG_ES | DT_REG_FLAGS };

static double some_double(double most) { return ((double)rnd() - 2147483648.0) / 2147483648.0 * most; }
static double some_operand(void)
{
  static const double edges[] = {0, -0.0, 1, -1, 0.5, -0.5, 2, 3, -3, 1e10, -1e10, 134217728, 2147483648.0, -3e9, 1e19, 4294967297.0, -8191, 16384, 1e300, -1e-300};
  switch (rn(8)) {
    case 0: return INFINITY;
    case 1: return -INFINITY;
    case 2: return rn(2) ? NAN : -NAN;
    case 3: case 4: return edges[rn(sizeof edges / sizeof edges[0])];
    case 5: return (double)(int32_t)rn(40) - 20;
    default: return some_double(rn(2) ? 10 : 1e5);
  }
}
/* A power whose result does not fit a double raises the overflow flag in the FST on a real x87; the emulator's FST does not set it. */
static bool power_fits(double base, double exponent)
{
  if (!isfinite(base) || !isfinite(exponent) || base == 0) return true;
  double power = exponent * log2(fabs(base));
  return power < 1020 || power > 16390;
}

static void math(void)
{
  uint16_t top = harness_stack_top();
  uint8_t heap[16];
  memcpy(heap, LINN(top), sizeof heap);
  DS_W(0x1df0) = 3;
  for (unsigned i = 0; i < 1500; i++) {
    static const uint16_t one[] = {SQRT, SIN, COS};
    uint16_t control = i % 3 ? FPU_CW_DEFAULT : 0x037f;
    double first = some_operand(), last = some_operand();
    harness_set_fpcw(control);
    fp80_set_cw(control);
    g_fp_skip_operand_store_maybe = (uint8_t)(rn(3) == 0);
    g_crt_zero_power_is_domain_error = (uint8_t)(rn(3) != 0);
    fp80_stack[0] = fp80_from_f64(last);
    fp80_stack[1] = fp80_from_f64(first);
    fp80_stack[2] = fp80_from_i32(77);
    some_registers();
    difftest_scratch_regs = SCRATCH | DT_REG_AX;
    fp80_stack_count = 1 + rn(3);
    g_in.dx = one[rn(3)];
    if (live_want("1c34")) DIFF(34, 0x1c34, REGISTER);
    fp80_stack_count = 2 + rn(2);
    g_in.dx = rn(2) ? POW : ATAN2;
    bool fits = g_in.dx == ATAN2 || power_fits(first, last);
    if (fits && live_want("1c04")) DIFF(34, 0x1c04, REGISTER);
    /* The entries with arguments find them above the return address: at the top of the stack, where the heap begins. */
    difftest_scratch_regs = SCRATCH;
    fp80_stack_count = 1;
    put_double(top, first);
    put_double((uint16_t)(top + 8), last);
    if (fits && live_want("1c60")) DIFF(34, 0x1c60, REGISTER);
    g_in.dx = one[rn(3)];
    if (live_want("1c7a")) DIFF(34, 0x1c7a, REGISTER);
    memcpy(LINN(top), heap, sizeof heap);
    difftest_scratch_regs = 0;

    /* The steps of a power. */
    harness_set_fpcw(FPU_CW_DEFAULT);
    fp80_set_cw(FPU_CW_DEFAULT);
    some_registers();
    fp80_stack_count = 1 + rn(3);
    fp80_stack[0] = fp80_from_f64(rn(8) == 0 ? (double)(int32_t)rn(9) - 4 : some_double(rn(2) ? 3 : 16000));
    g_in.bp = (uint16_t)(harness_stack_limit() + 0x200); /* its frame, in the part of the stack that is not compared */
    harness_set_fpsw(0); /* DL is a part of the status word, which keeps a bit of the last FXAM */
    if (live_want("13cc")) DIFF(34, 0x13cc, NEAR_REGISTER);
    fp80_stack_count = 2 + rn(2);
    fp80_stack[0] = fp80_from_f64(fabs(some_double(rn(2) ? 3 : 1e9)) + 1e-9);
    fp80_stack[1] = fp80_from_f64(some_double(rn(2) ? 3 : 1e9));
    if (live_want("1379")) DIFF(34, 0x1379, NEAR_PASCAL);
  }
  g_crt_zero_power_is_domain_error = 1;
  /* The common exit, from a frame that an entry left open. */
  for (unsigned i = 0; i < 400; i++) {
    static const uint16_t records[] = {SQRT, SIN, COS, POW, ATAN2, LOG, LOG10};
    static const uint8_t errors[] = {0, 255, 1, 2, 3, 4, 5, 6};
    uint16_t frame = (uint16_t)(harness_stack_limit() + 0x200);
    some_registers();
    g_in.bp = frame;
    DS_W(frame - 2) = MEM_SEL_DGROUP;
    DS_W(frame) = (uint16_t)rnd();
    DS_W(frame + 2) = HARNESS_THUNK_RET_OFF;
    DS_W(frame + 4) = MEM_SEL_THUNK;
    put_double((uint16_t)(frame + 6), some_double(100));
    put_double((uint16_t)(frame + 14), some_double(100));
    DS_W(frame - 6) = rn(2) ? FPU_CW_DEFAULT : 0x037f;
    DS_W(frame - 16) = records[rn(7)];
    DS_B(frame - 17) = errors[rn(8)];
    g_crt_result_on_fpu = (uint8_t)rn(2);
    difftest_scratch_regs = SCRATCH | (g_crt_result_on_fpu ? DT_REG_AX : 0);
    fp80_stack_count = 2;
    fp80_stack[0] = fp80_from_f64(some_double(1e6));
    if (live_want("1c93")) DIFF(34, 0x1c93, REGISTER);
    difftest_scratch_regs = 0;
  }
  harness_set_fpcw(FPU_CW_DEFAULT);
  fp80_set_cw(FPU_CW_DEFAULT);
  fp80_stack_count = 0;
  g_fp_skip_operand_store_maybe = 0;
}

/* ---- runtime errors ---- */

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
  bool near = g_conv == NEAR_REGISTER || g_conv == NEAR_PASCAL;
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

/* The double of the banner: from here on the program has no error output, so that the message of the runtime error is not written again. */
static void banner_double(HCall *c)
{
  (void)c;
  g_crt_has_error_output = 0;
}

/* Setting a trace on code makes the emulator forget what it translated there: needed after the code changed. */
static void no_trace(uint32_t at, void *data) { (void)at; (void)data; }
static void code_changed(const uint8_t *at)
{
  uint32_t begin = (uint32_t)(at - mem_arena());
  harness_trace(begin, begin + 8, no_trace, NULL);
  harness_trace(0, 0, NULL, NULL);
}

static void errors(void)
{
  static const uint16_t known[] = {0, 2, 3, 8, 9, 18, 20, 21, 101, 103, 120, 121, 122, 252, 255, 7777, 0xffff};
  kernel_fatal_hook = fatal_message;
  harness_register("KERNEL", 137, app_exit_double);
  harness_register("KERNEL", 1, exit_double);
  for (unsigned i = 0; i < sizeof known / sizeof known[0]; i++) {
    if (live_want("1de4")) DIFF(34, 0x1de4, FAR_PASCAL, known[i]);
    if (live_want("1e1b")) DIFF(34, 0x1e1b, FAR_PASCAL, known[i]);
  }
  for (unsigned i = 129; i < 142 && live_want("1db4"); i++) {
    some_registers();
    g_in.ax = (uint16_t)((rnd() & 0xff00) | i);
    DIFF(34, 0x1db4, REGISTER);
    expect_exit();
  }
  if (live_want("1ddd")) {
    DIFF(34, 0x1ddd, NEAR_PASCAL);
    expect_exit();
  }
  if (live_want("1dd8")) DIFF(34, 0x1dd8, NEAR_PASCAL);
  if (live_want("1e86")) DIFF(34, 0x1e86, FAR_CDECL);
  if (live_want("1e1b")) {
    uint8_t *banner = LIN(MK_FP(SEG_SEL(34), 0x0e64)), was[5];
    uint32_t thunk = harness_add_import("TEST34", 1, "banner", HK_PASCAL, 0, HR_NONE, banner_double);
    memcpy(was, banner, sizeof was);
    banner[0] = 0xea;
    memcpy(banner + 1, &thunk, 4);
    code_changed(banner);
    g_crt_has_error_output = 1;
    DIFF(34, 0x1e1b, FAR_PASCAL, 7777);
    DIFF(34, 0x1e1b, FAR_PASCAL, 9);
    expect_exit();
    g_crt_has_error_output = 0;
    memcpy(banner, was, sizeof was);
    code_changed(banner);
  }
}

static void allocations(void)
{
  if (!live_want("1e58")) return;
  for (unsigned i = 0; i < 30; i++) {
    some_registers();
    g_in.ax = (uint16_t)rn(300);
    g_in.cx = 9;
    DIFF(34, 0x1e58, NEAR_REGISTER);
  }
  for (uint16_t bytes = 0x4000; bytes > 1; bytes /= 2)
    while (LocalAlloc(0x20, bytes) != 0) {}
  some_registers();
  g_in.ax = 300;
  g_in.cx = 9;
  DIFF(34, 0x1e58, NEAR_REGISTER);
  expect_exit();
}

static void scenarios(void)
{
  texts();
  formats();
  math();
  errors();
  allocations();
}

int main(void) { return live_main(34, targets, sizeof targets / sizeof targets[0], play, scenarios); }
