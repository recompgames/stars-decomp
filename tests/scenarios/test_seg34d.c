/* Segment 34, part 4 (34:0x1ee2 to 34:0x3836, the end of the C runtime library) DIFF against the original machine code.
 * The game is started and plays a turn, so that the start-up code has run (live.h). Functions with register arguments start from g_in; functions
 * with x87 arguments from fp80_stack.
 *
 * Test doubles, only where the real thing never comes back: FatalAppExit and FatalExit, as in test_seg34b.c, and once 34:0x0e64 (the banner of the
 * runtime errors), as in test_seg34c.c. */
#include "live.h"

#include <math.h>

#include "runtime/fp80.h"

static const LiveTarget targets[] = {{0x26bc, 4}, {0x2c8a, 4}, {0x2cea, 1}};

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


static uint16_t hi(uint32_t v) { return (uint16_t)(v >> 16); }
#define NEAR_TEXT(at) MEM_SEL_DGROUP, (at)


/* What the callers of these functions do not look at. */
enum { SCRATCH = DT_REG_AX | DT_REG_BX | DT_REG_CX | DT_REG_ES | DT_REG_FLAGS, SCRATCH_DX = SCRATCH | DT_REG_DX };
enum { ANGLE = 0x1dc6, SUM = 0x1dd0, SQUARE = 0x1dda, TWO_OVER_PI = 0x1cc4, LAST_OF_SINE = 0x1d14, LAST_OF_COSINE = 0x1d64 };

static void put_double(uint16_t at, double number) { memcpy(LINN(at), &number, sizeof number); }
static double some_double(double most) { return ((double)rnd() - 2147483648.0) / 2147483648.0 * most; }
static double wide_double(void) { return some_double(1) * pow(10, (double)rn(rn(2) ? 12 : 600) - (rn(2) ? 6 : 300)); }

/* ---- 80-bit numbers in memory ---- */

static void put_extended(uint16_t at, uint16_t exponent)
{
  for (unsigned i = 0; i < 4; i++) DS_W(at + 2 * i) = (uint16_t)(rn(4) == 0 ? (rn(2) ? 0 : 0xffff) : rnd());
  DS_B(at + 7) |= 0x80;
  DS_W(at + 8) = exponent;
}
static uint16_t some_exponent(unsigned range) { return (uint16_t)((rn(2) ? 0x8000 : 0) | (0x3fff - range / 2 + rn(range))); }

static void numbers(void)
{
  uint16_t a = room(0), b = room(0x10), top = harness_stack_top();
  uint8_t heap[16];
  memcpy(heap, LINN(top), sizeof heap);
  for (unsigned i = 0; i < 1000; i++) {
    unsigned range = rn(3) == 0 ? 3 : rn(2) ? 20 : 150;
    put_extended(a, some_exponent(range));
    put_extended(b, some_exponent(range));
    if (rn(20) == 0) DS_W((rn(2) ? a : b) + 8) = 0;
    if (rn(20) == 0) DS_W(a + 8) = DS_W(b + 8) = (uint16_t)(1 + rn(4));
    if (rn(12) == 0) memcpy(LINN(a), LINN(b), 10); /* and the difference of equal or nearly equal numbers */
    if (rn(12) == 0) memcpy(LINN(a + 2), LINN(b + 2), 6);
    if (rn(12) == 0) memcpy(LINN(a + 4), LINN(b + 4), 4);
    if (rn(12) == 0) DS_W(a + 8) = DS_W(b + 8) ^ 0x8000;
    if (rn(30) == 0) DS_W(a + 8) = (uint16_t)(1 + rn(60)), DS_W(b + 8) = (uint16_t)(0x8000 | DS_W(a + 8));
    some_registers();
    g_in.si = a;
    g_in.di = b;
    difftest_scratch_regs = SCRATCH;
    if (live_want("2a00")) DIFF(34, 0x2a00, NEAR_REGISTER);
    g_in.dx = b;
    if (rn(10) == 0) DS_W(b + 8) = (uint16_t)rnd();
    DS_W(top) = room(0x20); /* its argument stands above the return address: at the top of the stack, where the heap begins */
    if (live_want("2b87")) DIFF(34, 0x2b87, NEAR_REGISTER);
    memcpy(LINN(top), heap, sizeof heap);
    difftest_scratch_regs = SCRATCH_DX;
    if (live_want("2471")) DIFF(34, 0x2471, NEAR_REGISTER);
    for (unsigned k = 0; k < 8; k++) DS_W(0x1dbe + 2 * k) = (uint16_t)(k > 4 + rn(4) ? 0 : rnd());
    DS_W(0x1dbe) |= 1;
    difftest_scratch_regs = DT_REG_FLAGS;
    if (live_want("2608")) DIFF(34, 0x2608, NEAR_REGISTER);
    some_registers();
    difftest_scratch_regs = SCRATCH_DX;
    put_extended(SQUARE, (uint16_t)(0x3fff - rn(12)));
    DS_W(0x1dee) = 7;
    g_in.di = rn(2) ? LAST_OF_SINE : LAST_OF_COSINE;
    if (live_want("225c")) DIFF(34, 0x225c, NEAR_REGISTER);
    some_registers();
    difftest_scratch_regs = DT_REG_FLAGS;
    if (live_want("382c")) DIFF(34, 0x382c, NEAR_REGISTER);
    difftest_scratch_regs = 0;
  }
}

/* ---- sine and cosine without a 387, and the steps of the math functions ---- */

enum { SQRT = 0x1aae, POW = 0x1af8, SIN = 0x1b82, COS = 0x1b9a, ATAN2 = 0x1c2a };

static void math(void)
{
  uint16_t top = harness_stack_top(), frame = (uint16_t)(harness_stack_limit() + 0x200); /* the frame of an entry, where nothing is compared */
  uint8_t heap[16];
  memcpy(heap, LINN(top), sizeof heap);
  harness_set_fpcw(FPU_CW_DEFAULT);
  fp80_set_cw(FPU_CW_DEFAULT);
  for (unsigned i = 0; i < 800; i++) {
    double angle = some_double(rn(4) == 0 ? 1e11 : rn(3) == 0 ? 1e8 : rn(2) ? 100 : 1);
    if (rn(20) == 0) angle = (int)rn(50) * 0.78539816339744831;
    if (angle == 0) angle = 1;
    Fp80 extended = fp80_from_f64(fabs(angle));
    memcpy(LINN(ANGLE), &extended, 10);
    DS_W(0x1de8) = (uint16_t)rn(2);
    DS_W(0x1dea) = (uint16_t)rnd();
    some_registers();
    g_in.bp = frame;
    difftest_scratch_regs = SCRATCH_DX;
    fp80_stack_count = 1;
    fp80_stack[0] = fp80_from_i32(5);
    /* With an angle that is too large it returns for its caller, which has pushed DI and SI. */
    DS_W(top) = (uint16_t)rnd();
    DS_W(top + 2) = (uint16_t)rnd();
    DS_W(top + 4) = harness_near_return_offset(SEG_SEL(34));
    if (live_want("2355")) DIFF(34, 0x2355, NEAR_REGISTER);
    memcpy(LINN(top), heap, sizeof heap);

    static const uint16_t one[] = {SQRT, SIN, COS}, two[] = {POW, ATAN2};
    g_crt_fpu_type = (uint16_t)(1 + rn(3));
    some_registers();
    g_in.bp = frame;
    g_in.dx = one[rn(3)];
    fp80_stack_count = 1 + rn(2);
    fp80_stack[0] = fp80_from_f64(rn(12) == 0 ? (rn(2) ? 0.0 : INFINITY) : angle);
    fp80_stack[1] = fp80_from_i32(-8);
    uint16_t record = g_in.dx;
    if (live_want("2068")) DIFF(34, 0x2068, NEAR_REGISTER);
    g_in.dx = record;
    g_fp_skip_operand_store_maybe = (uint8_t)rn(2);
    if (live_want("1c34")) DIFF(34, 0x1c34, REGISTER); /* here an error is seen too */
    g_in.dx = two[rn(2)];
    fp80_stack_count = 2;
    fp80_stack[0] = fp80_from_f64(rn(10) == 0 ? 0 : some_double(20));
    fp80_stack[1] = fp80_from_f64(rn(10) == 0 ? 0 : some_double(100));
    if (live_want("20aa")) DIFF(34, 0x20aa, NEAR_REGISTER);
    difftest_scratch_regs = 0;
    /* the powers of ten of printf */
    some_registers();
    difftest_scratch_regs = SCRATCH;
    g_in.di = (uint16_t)(rn(2) ? rn(640) - 320 : rn(60) - 30);
    fp80_stack_count = 1 + rn(2);
    fp80_stack[0] = fp80_from_f64(some_double(1000));
    if (live_want("2f5e")) DIFF(34, 0x2f5e, NEAR_REGISTER);
    difftest_scratch_regs = 0;
  }
  g_crt_fpu_type = 3;
  g_fp_skip_operand_store_maybe = 0;
  fp80_stack_count = 0;
}

static void initializers(void)
{
  if (live_want("270c")) DIFF(34, 0x270c, FAR_CDECL, 0x1c66);
  g_fp_skip_operand_store_maybe = 0;
  if (live_want("271f")) DIFF(34, 0x271f, FAR_CDECL);
  uint16_t segment = g_crt_fp_math_segment;
  for (unsigned i = 0; i < 2 && live_want("2636"); i++) {
    harness_set_fpcw(FPU_CW_DEFAULT);
    fp80_set_cw(FPU_CW_DEFAULT);
    g_crt_fpu_type = 7;
    g_crt_fp_math_segment = i == 0 ? segment : 0;
    DIFF(34, 0x2636, FAR_CDECL);
  }
  g_crt_fp_math_segment = segment;
  g_crt_fpu_type = 3;
}

/* ---- numbers to text ---- */

static double some_number(void)
{
  static const double some[] = {0, -0.0, 1, -1, 0.1, 0.5, 9.5, 99.9999996, 999999.9, 0.0001, 0.00009999999, 123456, -1234567, 1e100, -1e-101, 1.7976931348623157e308,
                                2.2250738585072014e-308, 0.99999999999999989, 1e15, 1e16, 1e17, 123456789012345678.0, 9.9999999999999995e22, 1e23};
  uint64_t bits;
  double number;
  switch (rn(6)) {
    case 0: return some[rn(sizeof some / sizeof some[0])];
    case 1: return pow(10, (double)rn(40) - 20) * (rn(2) ? 1 : 1 - 1e-16);
    case 2:
      bits = (uint64_t)rnd() << 32 | rnd();
      if ((bits >> 52 & 0x7ff) == 0) bits |= 1ull << 60;
      memcpy(&number, &bits, 8);
      return number;
    default: return wide_double();
  }
}
/* Infinity and the kinds of "not a number", which must not pass through the x87 of the test. */
static void put_special(uint16_t at)
{
  static const uint16_t top[] = {0x7ff0, 0xfff0, 0xfff8, 0x7ff8, 0x7ff4, 0x7ff1, 0xffff, 0x7ff7};
  DS_D(at) = 0;
  DS_W(at + 4) = 0;
  DS_W(at + 6) = top[rn(8)];
  if (rn(3) == 0) DS_W(at + 2 * rn(3)) = (uint16_t)(1 + rn(0xffff));
}

static void digits(void)
{
  enum { NUMBER = 0, TEXT = 0x40, DECIMAL = 0x80, DIGITS = 0x90 };
  for (unsigned i = 0; i < 800; i++) {
    if (rn(12) == 0) put_special(room(NUMBER));
    else put_double(room(NUMBER), some_number());
    harness_set_fpsw(0); /* the status word stays in memory; what earlier code left in it is not the function's */
    if (live_want("26bc")) DIFF(34, 0x26bc, FAR_CDECL, DS_W(room(0)), DS_W(room(2)), DS_W(room(4)), DS_W(room(6)));
    some_registers();
    g_in.si = room(NUMBER);
    difftest_scratch_regs = DT_REG_CX | DT_REG_ES | DT_REG_FLAGS;
    harness_set_fpsw(0);
    if (live_want("28b5")) DIFF(34, 0x28b5, NEAR_REGISTER);
    difftest_scratch_regs = 0;

    unsigned length = 1 + rn(17), nines = rn(length + 1);
    for (unsigned k = 0; k < length; k++) DS_B(room(DIGITS) + k) = (uint8_t)(k < nines && rn(3) ? '9' : '0' + rn(10));
    DS_B(room(DIGITS) + length) = 0;
    if (DS_B(room(DIGITS)) == '0') DS_B(room(DIGITS)) = '5';
    DS_W(room(DECIMAL)) = ' ';
    DS_W(room(DECIMAL) + 2) = (uint16_t)(rn(20) - 10);
    DS_W(room(DECIMAL) + 6) = room(DIGITS);
    for (unsigned k = 0; k < 0x40; k++) DS_B(room(TEXT) + k) = (uint8_t)rnd();
    uint16_t count = (uint16_t)(rn(12) == 0 ? 0 - rn(3) : rn(22));
    if (live_want("1ee2")) DIFF(34, 0x1ee2, FAR_CDECL, room(TEXT), MEM_SEL_DGROUP, count, room(DECIMAL));
  }
}

/* ---- text to numbers ---- */

static const char *const g_numbers[] = {
    "0", "12", "-7", "+42", "  \t 99x", "4294967295", "", " ", "abc", "--3", "+-3", "- 5", "1.5", "-1.5e3", "2e-5", "1e300", "-1e-300", ".25", "\r\n 8.125",
    "3.1415926535897931", "1E+20 rest", "0.1", "1e5000", "1d2", "1D-2", "-.5e", "5.", "5.e2", ".", "-.", ".e5", "0.0", "0.", "00012", "0.000125", "0.000x", "0e7", "-0", "1e", "1e+", "1e-x",
    "1234567890123456789012345678901234567890", "1234567890123456789012345678901234567890.5e-3", "1.23456789012345678901234567890", "123456789012345678901234", "1234567890123456789012345",
    "1234567890123456789012344", "9999999999999999999999999", "0.12345678901234567890123456789", "1234567890123456789012340", "1200000000000000000000000", "1e99999", "1e-99999", "-1e5300", "1e-5300", "1e1639", "1e16390",
    "1e163801", "-1e4933", "1e4940", "1e-4960", "1e-4990", "1e5199", "1e-5199", "100000000000000000000000000000000000000000e-20", "9223372036854775807.5", "9223372036854775808.5", "18446744073709551615.5", "18446744073709551615.25",
    "18446744073709551616", "100", "1000000000000000000000000000000", "0.3e1;"};
enum { NUMBERS = sizeof g_numbers / sizeof g_numbers[0] };

static void parse(void)
{
  enum { TEXT = 0, NUMBER = 0x80, END = 0x90 };
  for (unsigned i = 0; i < 800; i++) {
    char *text = LINN(room(TEXT));
    if (i < 2 * NUMBERS) strcpy(text, g_numbers[i / 2]);
    else if (i % 5 == 0) snprintf(text, 100, "%u.%u%ue%d", (unsigned)rnd(), (unsigned)rnd(), (unsigned)rnd(), (int)rn(9800) - 4900);
    else snprintf(text, 100, i % 2 ? "%.*g;" : "%.*e ", (int)rn(30), wide_double());
    uint16_t without_fpu = (uint16_t)(i % 2);
#define NUMBER_END_TEXT NEAR_TEXT(room(NUMBER)), NEAR_TEXT(room(END)), NEAR_TEXT(room(TEXT))
    if (live_want("3004")) DIFF(34, 0x3004, NEAR_PASCAL, NUMBER_END_TEXT, without_fpu);
    if (live_want("284c")) DIFF(34, 0x284c, FAR_CDECL, room(TEXT));
    /* A number that no double holds raises a flag in the FST on a real x87; the emulator's FST does not set it. */
    double size = fabs(strtod(text, NULL));
    char letter = text[strcspn(text, "dDx")];
    bool is_zero = strcspn(text, "123456789") >= strcspn(text, "eE");
    if (letter == 0 && (size > 1e308 || (size < 1e-307 && !is_zero))) continue;
    if (live_want("2f9c")) DIFF(34, 0x2f9c, NEAR_PASCAL, NUMBER_END_TEXT, without_fpu);
    if (live_want("2c8a")) DIFF(34, 0x2c8a, FAR_CDECL, room(TEXT), (uint16_t)strlen(text), 0, 0);
  }
  /* What goes wrong before the double is made. */
  static const char *const wrong[] = {"1e99999", "-1e99999", "1e-99999", "x"};
  for (unsigned i = 0; i < 4; i++) {
    strcpy(LINN(room(TEXT)), wrong[i]);
    if (live_want("2f9c")) DIFF(34, 0x2f9c, NEAR_PASCAL, NUMBER_END_TEXT, 0);
    if (live_want("2c8a")) DIFF(34, 0x2c8a, FAR_CDECL, room(TEXT), 9, 0, 0);
  }
}

static void put_long_number(uint16_t at, uint16_t exponent)
{
  DS_W(at) = (uint16_t)(rn(4) == 0 ? 0x8000 : rnd());
  put_extended((uint16_t)(at + 2), exponent);
}
static void long_numbers(void)
{
  uint16_t a = room(0), b = room(0x10), digits_at = room(0x20);
  for (unsigned i = 0; i < 1200; i++) {
    unsigned kind = rn(8);
    put_long_number(a, some_exponent(kind == 0 ? 0x7ffe : 40));
    put_long_number(b, some_exponent(kind == 0 ? 0x7ffe : 40));
    if (kind == 1) DS_W(a + 10) = (uint16_t)(0x2000 + rn(80)), DS_W(b + 10) = (uint16_t)(0x1fa0 + rn(80)); /* results that are nearly 0 */
    if (kind == 2) DS_W((rn(2) ? a : b) + 10) = (uint16_t)(rn(2) ? 0x7fff : 0xffff);
    if (kind == 3) DS_W((rn(2) ? a : b) + 10) = 0;
    if (kind == 4) memset(LINN(rn(2) ? a : b), 0, 12);
    if (kind == 5) DS_W(a + 10) = (uint16_t)(0x6000 + rn(4)), DS_W(b + 10) = (uint16_t)(0x5ffc + rn(4));
    if (kind == 6) DS_W(a + 10) = 0, DS_W(b + 10) = (uint16_t)(0x3fb0 + rn(0x100)), DS_B(a + 9) = (uint8_t)rnd();
    if (kind == 7) DS_D(b) = DS_D(b + 4) = 0, DS_W(b + 8) = 0x8000; /* 1: the digits stay */
    if (kind == 7 && rn(2)) memset(LINN(a + 2), 0xff, 8);
    if (live_want("35f9")) DIFF(34, 0x35f9, NEAR_PASCAL, NEAR_TEXT(a), NEAR_TEXT(b));
    put_long_number(a, (uint16_t)(0x3fff + rn(80)));
    uint16_t power = (uint16_t)(rn(3) == 0 ? rn(9600) - 4800 : rn(2) ? rn(1000) - 500 : rn(30) - 15);
    if (live_want("3524")) DIFF(34, 0x3524, NEAR_PASCAL, NEAR_TEXT(a), power, (uint16_t)rn(2));
    unsigned count = 1 + rn(24);
    for (unsigned k = 0; k < count; k++) DS_B(digits_at + k) = (uint8_t)rn(rn(9) ? 10 : 11);
    if (DS_B(digits_at) == 0) DS_B(digits_at) = 1;
    if (live_want("377e")) DIFF(34, 0x377e, NEAR_PASCAL, NEAR_TEXT(digits_at), (uint16_t)count, b);
  }
}

/* ---- far text and memory, the near heap ---- */

static void memory(void)
{
  for (unsigned i = 0; i < 300; i++) {
    uint16_t from = (uint16_t)(room(0) + rn(3)), length = (uint16_t)rn(60);
    for (unsigned k = 0; k < 200; k++) DS_B(room(0) + k) = (uint8_t)(1 + rn(255));
    DS_B(from + length) = 0;
    if (live_want("1fca")) DIFF(34, 0x1fca, FAR_CDECL, from, MEM_SEL_DGROUP);
    if (live_want("1fe4")) DIFF(34, 0x1fe4, FAR_CDECL, (uint16_t)(room(0x80) + rn(3)), MEM_SEL_DGROUP, from, MEM_SEL_DGROUP);
    if (live_want("1fe4") && length != 0) DIFF(34, 0x1fe4, FAR_CDECL, from, MEM_SEL_DGROUP, (uint16_t)(from + 1), MEM_SEL_DGROUP);
    if (live_want("2020")) DIFF(34, 0x2020, FAR_CDECL, (uint16_t)(room(0) + rn(9)), MEM_SEL_DGROUP, (uint16_t)rnd(), (uint16_t)rn(80));
  }
  /* A block of more than 64 KB, over the end of its first selector. */
  uint16_t large = GlobalAlloc(0x42, 0x18000);
  uint32_t at = GlobalLock(large);
  for (unsigned i = 0; i < 60 && live_want("2020"); i++) {
    uint16_t offset = (uint16_t)(rn(8) == 0 ? 0 : 0 - rn(40));
    DIFF(34, 0x2020, FAR_CDECL, offset, hi(at), (uint16_t)rnd(), (uint16_t)rn(i % 2 ? 90 : 0x7000));
  }
  GlobalUnlock(large);
  GlobalFree(large);
}

/* ---- error output ---- */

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

static void error_output(void)
{
  if (!live_want("1f7c")) return;
  uint16_t files = g_crt_file_count;
  kernel_fatal_hook = fatal_message;
  harness_register("KERNEL", 137, app_exit_double);
  harness_register("KERNEL", 1, exit_double);
  strcpy(LINN(room(0)), "\4sqrt");
  difftest_scratch_regs = SCRATCH_DX;
  some_registers();
  g_in.bx = room(0);
  DIFF(34, 0x1f7c, REGISTER);
  g_crt_has_error_output = 1;
  g_crt_file_count = 2;
  DIFF(34, 0x1f7c, REGISTER);
  g_crt_file_count = files;
  uint8_t *banner = LIN(MK_FP(SEG_SEL(34), 0x0e64)), was[5];
  uint32_t thunk = harness_add_import("TEST34", 1, "banner", HK_PASCAL, 0, HR_NONE, banner_double);
  memcpy(was, banner, sizeof was);
  banner[0] = 0xea;
  memcpy(banner + 1, &thunk, 4);
  code_changed(banner);
  DIFF(34, 0x1f7c, REGISTER);
  expect_exit();
  memcpy(banner, was, sizeof was);
  code_changed(banner);
  g_crt_has_error_output = 0;
  difftest_scratch_regs = 0;
}

/* The handler for a full near heap is 34:0x270c here, which returns 0: it could do nothing. */
static void allocations(void)
{
  if (!live_want("2cea")) return;
  for (unsigned i = 0; i < 40; i++) DIFF(34, 0x2cea, FAR_CDECL, (uint16_t)(i == 0 ? 0 : rn(300)));
  for (uint16_t bytes = 0x4000; bytes > 1; bytes /= 2)
    while (LocalAlloc(0x20, bytes) != 0) {}
  DIFF(34, 0x2cea, FAR_CDECL, 300);
  g_crt_near_heap_handler = MK_FP(SEG_SEL(34), 0x270c);
  DIFF(34, 0x2cea, FAR_CDECL, 300);
  g_crt_near_heap_handler = 0;
}

static void scenarios(void)
{
  numbers();
  math();
  initializers();
  digits();
  parse();
  long_numbers();
  memory();
  error_output();
  allocations();
}

int main(void) { return live_main(34, targets, sizeof targets / sizeof targets[0], play, scenarios); }
