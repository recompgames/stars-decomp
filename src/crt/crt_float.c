/* Decompiled code segment 34, part of it: math functions, float formatting and parsing. The rest of the segment: crt/crt_runtime.c.
 * Oracle: the original machine code, diffed by tests/scenarios/crt/test_crt_runtime.c. */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "harness/harness.h"
#include "runtime/fp80.h"
#include "runtime/kernel.h"
#include "runtime/kernel_file.h"
#include "runtime/mem.h"
#include "src/crt34.h"
#include "src/stars.h"
#include "src/ui.h"
#include "src/crt/crt_runtime_shared.h"

/* ---- The entries the compiler calls -------------------------------------------------------------------------------------------------------------- */

/* The compiler calls the _CI entries for sqrt, pow and so on: the operands are on the x87 stack and the result takes their place. Each entry only
 * loads the address of the function's record in DGROUP and jumps to the common code at 34:0x1c04 (two operands) or 34:0x1c34 (one). src/crt34.h has
 * the C for these, with its limits (an operand outside the domain stops the run); the segments of the game call that directly. */

/* crt_sqrt: the square root of a double on the stack (the C function sqrt). Nothing in the game calls it.
 * Tag: 34:0x0d62 RANGE_34_0d62, FAR CDECL (low half, high half of the double); AX = near pointer to the result. */
DECOMP(34, 0x0d62, crt_sqrt, FAR_CDECL)
uint16_t crt_sqrt(uint32_t low, uint32_t high)
{
  enum { RESULT_AT = 6396 /* DS:0x18fc */ };
  uint32_t halves[] = {low, high};
  double operand;
  uint8_t skip_store = g_fp_keep_no_operands;
  memcpy(&operand, halves, sizeof operand);
  g_fp_keep_no_operands = 1; /* this entry never keeps the operand */
  (void)crt_sqrt_34_0d68(fp80_from_f64(operand));
  g_fp_keep_no_operands = skip_store;
  g_crt_result_on_fpu = 0;
  return RESULT_AT;
}

/* crt_CIsqrt: the square root of ST(0).
 * Tag: 34:0x0d68 FUN_1108_0d68, far, argument and result on the x87 stack. */
DECOMP(34, 0x0d68, crt_CIsqrt, FAR_CDECL)
void crt_CIsqrt(void) { fp80_stack[0] = crt_sqrt_34_0d68(fp80_stack[0]); }

/* Replace the two operands on the x87 stack by the result. */
static void crt_two_become(Fp80 result)
{
  fp80_stack[0] = result;
  fp80_stack_count--;
}

/* crt_CIpow: ST(1) to the power ST(0).
 * Tag: 34:0x0d84 FUN_1108_0d84, far, arguments and result on the x87 stack. */
DECOMP(34, 0x0d84, crt_CIpow, FAR_CDECL)
void crt_CIpow(void) { crt_two_become(crt_pow_34_0d84(fp80_stack[1], fp80_stack[0])); }

/* crt_CIsin: the sine of ST(0).
 * Tag: 34:0x0daa FUN_1108_0daa, far, argument and result on the x87 stack. */
DECOMP(34, 0x0daa, crt_CIsin, FAR_CDECL)
void crt_CIsin(void) { fp80_stack[0] = crt_sin_34_0daa(fp80_stack[0]); }

/* crt_CIcos: the cosine of ST(0).
 * Tag: 34:0x0db0 FUN_1108_0db0, far, argument and result on the x87 stack. */
DECOMP(34, 0x0db0, crt_CIcos, FAR_CDECL)
void crt_CIcos(void) { fp80_stack[0] = crt_cos_34_0db0(fp80_stack[0]); }

/* crt_CIatan2: the angle of the point (ST(0), ST(1)).
 * Tag: 34:0x0de0 FUN_1108_0de0, far, arguments and result on the x87 stack. */
DECOMP(34, 0x0de0, crt_CIatan2, FAR_CDECL)
void crt_CIatan2(void) { crt_two_become(crt_atan2_34_0de0(fp80_stack[1], fp80_stack[0])); }

/* crt_ftol: take ST(0) off the x87 stack as a 32-bit integer, rounded towards 0: the C cast from double to long.
 * Tag: 34:0x0de6 FUN_1108_0de6, far, argument on the x87 stack; DX:AX = result (the low half of a 64-bit store). */
DECOMP(34, 0x0de6, crt_ftol, FAR_CDECL)
int32_t crt_ftol(void)
{
  Fp80 number = fp80_stack[0];
  fp80_stack_count--;
  memmove(fp80_stack, fp80_stack + 1, fp80_stack_count * sizeof fp80_stack[0]);
  return fp80_to_i32_ftol(number);
}

/* crt_cfltcvt_init: give printf and scanf the functions that convert floating point numbers (five far pointers). The table of start-up functions
 * at DS:0x1e88 names it.
 * Tag: 34:0x0e24 RANGE_34_0e24, FAR CDECL (). */
DECOMP(34, 0x0e24, crt_cfltcvt_init, FAR_CDECL)
void crt_cfltcvt_init(void)
{
  enum { FIVE_FAR_POINTERS = 20 };
  memcpy(g_crt_float_format_table, g_crt_float_format_functions, FIVE_FAR_POINTERS);
}

/* Bits of the table of letters. Its index is a signed letter, as in the original. */
enum { LETTER_CAPITAL = 1, LETTER_DIGIT = 4, LETTER_SPACE = 8, TO_SMALL_LETTER = 'a' - 'A' };
static bool crt_letter_is(uint8_t letter, uint8_t kind) { return (NEAR_AT(uint8_t, CRT_LETTER_KINDS_AT + (int8_t)letter) & kind) != 0; }

/* ---- The math functions --------------------------------------------------------------------------------------------------------------------- */

/* Types of a math error (math.h). */
enum { CRT_NO_ERROR = 0, CRT_DOMAIN = 1, CRT_SINGULARITY = 2, CRT_OVERFLOW = 3, CRT_TOTAL_LOSS = 5, CRT_PARTIAL_LOSS = 6 };

/* What a math function does with a number depends on its class; a denormal number counts as 0. */
enum CrtNumberClass { CRT_NORMAL, CRT_ZERO, CRT_NAN, CRT_INFINITE, CRT_CLASSES };

/* The record of a math function in the data segment. */
typedef struct CrtMathRecord {
  uint8_t name_length;
  uint8_t name[6];
  uint8_t error_action[6]; /* for error types 1 to 6: CRT_KEEP_RESULT and so on */
  uint8_t operand_count;
  uint16_t function_number;
  uint16_t operation[CRT_CLASSES]; /* near code pointers, one for each class (for two operands: 16, by both classes) */
} PACKED CrtMathRecord;
STATIC_SIZE(struct CrtMathRecord, 24);

/* The records of the functions that the game uses. */
enum { CRT_SQRT_RECORD = 6830, CRT_POW_RECORD = 6904, CRT_SIN_RECORD = 7042, CRT_COS_RECORD = 7066, CRT_ATAN2_RECORD = 7210 };
/* The result of a function after an error. */
enum { CRT_KEEP_RESULT = 0, CRT_RESULT_ZERO = 2, CRT_RESULT_HUGE = 4, CRT_RESULT_MINUS_HUGE = 6 };

/* The frame that the four entries share with the operations and with the common exit. */
typedef struct CrtMathFrame {
  uint8_t error; /* at BP - 17 */
  uint16_t record;
  uint8_t unused[4];
  uint16_t status_word, control_word, callers_control_word;
  uint8_t unused_too[2];
  uint16_t callers_ds, callers_bp;
  uint32_t return_address;
  uint8_t operands[2][8]; /* the two entries with arguments: doubles, at BP + 6 */
} PACKED CrtMathFrame;
STATIC_SIZE(struct CrtMathFrame, 39);
static struct CrtMathFrame *crt_math_frame(uint16_t bp)
{
  enum { BELOW_BP = 17 };
  return FAR_REC(struct CrtMathFrame, rt_ss, bp - BELOW_BP);
}

/* What an operation leaves: the result, the type of the error, and whether an operand stays below the result. */
struct CrtMathResult {
  Fp80 value;
  uint8_t error;
  bool operand_stays;
};

static void crt_fpu_push(Fp80 number)
{
  memmove(fp80_stack + 1, fp80_stack, fp80_stack_count++ * sizeof fp80_stack[0]);
  fp80_stack[0] = number;
}
static Fp80 crt_fpu_pop(void)
{
  Fp80 number = fp80_stack[0];
  memmove(fp80_stack, fp80_stack + 1, --fp80_stack_count * sizeof fp80_stack[0]);
  return number;
}

static Fp80 crt_load_double(const uint8_t *at)
{
  double number;
  memcpy(&number, at, sizeof number);
  return fp80_from_f64(number);
}
static void crt_store_double(uint8_t *at, Fp80 value)
{
  double number = fp80_to_f64(value);
  memcpy(at, &number, sizeof number);
}

/* An 80-bit number in memory: 64 bits of digits, then the sign and the exponent. */
enum { FP80_BYTES = 10, FP80_EXPONENT_AT = 8, FP80_EXPONENT_MASK = 32767, FP80_SIGN = 32768, FP80_EXPONENT_OF_1 = 16383 };
static Fp80 crt_load_extended(const uint8_t *at)
{
  Fp80 number = fp80_from_i32(0);
  memcpy(&number, at, FP80_BYTES);
  return number;
}
static uint16_t crt_exponent_of(Fp80 number) { return pow_se(number) & FP80_EXPONENT_MASK; }
static bool crt_is_negative(Fp80 number) { return (pow_se(number) & FP80_SIGN) != 0; }
static Fp80 crt_with_exponent(Fp80 number, uint16_t sign_and_exponent)
{
  memcpy((uint8_t *)&number + FP80_EXPONENT_AT, &sign_and_exponent, sizeof sign_and_exponent);
  return number;
}
static Fp80 crt_amount(Fp80 number) { return crt_with_exponent(number, crt_exponent_of(number)); }
static Fp80 crt_negated(Fp80 number) { return crt_with_exponent(number, pow_se(number) ^ FP80_SIGN); }

static enum CrtNumberClass crt_class_of(Fp80 number)
{
  uint32_t digits[2];
  memcpy(digits, &number, sizeof digits);
  if (crt_exponent_of(number) == 0) return CRT_ZERO;
  if (crt_exponent_of(number) != FP80_EXPONENT_MASK) return CRT_NORMAL;
  return digits[0] == 0 && digits[1] << 1 == 0 ? CRT_INFINITE : CRT_NAN;
}

static struct CrtMathResult crt_result(Fp80 value) { return (struct CrtMathResult){.value = value}; }
static struct CrtMathResult crt_result_with_error(Fp80 value, uint8_t error) { return (struct CrtMathResult){.value = value, .error = error}; }
static struct CrtMathResult crt_no_result(uint8_t error) { return crt_result_with_error(crt_load_extended(g_crt_indefinite), error); }
static struct CrtMathResult crt_infinite_result(uint8_t error) { return crt_result_with_error(crt_load_extended(g_crt_infinity), error); }

/* The caller's control word says whether plus and minus infinity are two numbers (affine) or one (projective, the state after a reset). */
static bool crt_infinity_has_sign(void)
{
  enum { AFFINE = 4096 };
  return (crt_math_frame(rt_bp)->callers_control_word & AFFINE) != 0;
}

/* The square root (34:0x1282 and 34:0x128a). */
static struct CrtMathResult crt_square_root(Fp80 number)
{
  switch (crt_class_of(number)) {
    case CRT_ZERO: return crt_result(fp80_from_i32(0));
    case CRT_NAN: return crt_result_with_error(number, CRT_DOMAIN);
    case CRT_INFINITE:
      if (!crt_infinity_has_sign() || crt_is_negative(number)) return crt_no_result(CRT_DOMAIN);
      return crt_result_with_error(number, CRT_OVERFLOW);
    default: return crt_is_negative(number) ? crt_no_result(CRT_DOMAIN) : crt_result(fp80_sqrt(number));
  }
}

/* The sine (34:0x1426) or the cosine (34:0x1416). From 2^27 on the angle has lost digits, from 2^31 on it has none that count (34:0x14e9).
 * A coprocessor older than the 387 has no instruction for them: then a series gives both. */
static struct CrtMathResult crt_sum_sine_series(Fp80 angle, bool cosine);
static struct CrtMathResult crt_sine_or_cosine(Fp80 angle, bool cosine)
{
  enum { FPU_387 = 3, PARTIAL_LOSS_FROM = FP80_EXPONENT_OF_1 + 27, TOTAL_LOSS_FROM = FP80_EXPONENT_OF_1 + 31 };
  switch (crt_class_of(angle)) {
    case CRT_ZERO: return crt_result(cosine ? fp80_from_i32(1) : angle);
    case CRT_NAN: return crt_result_with_error(angle, CRT_DOMAIN);
    case CRT_INFINITE: return crt_no_result(CRT_TOTAL_LOSS);
    default: break;
  }
  if (g_crt_fpu_type < FPU_387) return crt_sum_sine_series(angle, cosine);
  uint16_t exponent = crt_exponent_of(angle);
  if (exponent >= TOTAL_LOSS_FROM) return crt_no_result(CRT_TOTAL_LOSS);
  double number = fp80_to_f64(angle);
  return crt_result_with_error(fp80_from_f64(cosine ? cos(number) : sin(number)), exponent >= PARTIAL_LOSS_FROM ? CRT_PARTIAL_LOSS : CRT_NO_ERROR);
}

/* The two parts of a power of 2: 2^t = 2^whole * 2^fraction. */
struct CrtPowerParts {
  Fp80 whole;
  Fp80 power_less_1; /* 2^|fraction| - 1 */
  bool fraction_negative, too_large;
};
static struct CrtPowerParts crt_split_power(Fp80 t)
{
  struct CrtPowerParts parts = {.whole = t, .power_less_1 = t};
  if (!extF80_lt(crt_amount(t), crt_load_extended(g_crt_power_limit))) {
    parts.too_large = true;
    return parts;
  }
  parts.whole = extF80_roundToInt(t, softfloat_roundingMode, false);
  Fp80 fraction = fp80_sub(t, parts.whole);
  parts.fraction_negative = extF80_lt(fraction, fp80_from_i32(0));
  parts.power_less_1 = fp80_f2xm1(crt_amount(fraction));
  return parts;
}

/* number * 2^whole (FSCALE), in two steps because half of the largest power fits an exponent. */
static Fp80 crt_scale(Fp80 number, int32_t whole)
{
  int32_t half = whole / 2;
  Fp80 one = fp80_from_i32(1);
  number = fp80_mul(number, crt_with_exponent(one, (uint16_t)(FP80_EXPONENT_OF_1 + half)));
  return fp80_mul(number, crt_with_exponent(one, (uint16_t)(FP80_EXPONENT_OF_1 + whole - half)));
}

/* A positive base to a power (34:0x129f). */
static struct CrtMathResult crt_positive_power(Fp80 base, Fp80 exponent)
{
  Fp80 t = fp80_fyl2x(base, exponent), one = fp80_from_i32(1);
  struct CrtPowerParts parts = crt_split_power(t);
  if (parts.too_large) return crt_is_negative(t) ? crt_result(fp80_from_i32(0)) : crt_infinite_result(CRT_OVERFLOW);
  Fp80 power = fp80_add(parts.power_less_1, one);
  if (parts.fraction_negative) power = fp80_div(one, power);
  return crt_result(crt_scale(power, fp80_to_i32(parts.whole)));
}

/* Whether the exponent of a power is a whole number below 2^64 (34:0x12d3); *odd then says whether it is odd. The number stays at DS:0x1aee. */
static bool crt_exponent_is_whole(Fp80 exponent, bool *odd)
{
  enum { DIGIT_BITS = 64 };
  memcpy(g_crt_power_exponent, &exponent, FP80_BYTES);
  uint16_t power = (uint16_t)(crt_exponent_of(exponent) - FP80_EXPONENT_OF_1);
  if (power >= DIGIT_BITS) return false; /* below 1 it wraps */
  uint16_t unit_at = (uint16_t)(DIGIT_BITS - 1 - power), byte = unit_at / 8;
  uint8_t unit = (uint8_t)(1 << unit_at % 8), fraction = g_crt_power_exponent[byte] & (uint8_t)(unit - 1);
  *odd = (g_crt_power_exponent[byte] & unit) != 0;
  while (byte > 0) fraction |= g_crt_power_exponent[--byte];
  return fraction == 0;
}

/* A power (34:0x1298 to 34:0x13b9). */
static struct CrtMathResult crt_power(Fp80 base, Fp80 exponent)
{
  enum CrtNumberClass base_class = crt_class_of(base), exponent_class = crt_class_of(exponent);
  Fp80 zero = fp80_from_i32(0), one = fp80_from_i32(1);
  if (base_class == CRT_NAN && exponent_class == CRT_NAN) return crt_result_with_error(fp80_add(base, exponent), CRT_DOMAIN);
  if (base_class == CRT_NAN) return crt_result_with_error(base, CRT_DOMAIN);
  if (exponent_class == CRT_NAN) return crt_result_with_error(exponent, CRT_DOMAIN);
  if (exponent_class == CRT_ZERO) {
    if (base_class == CRT_INFINITE || (base_class == CRT_ZERO && g_crt_zero_power_is_domain_error == 1)) return crt_no_result(CRT_DOMAIN);
    return crt_result(one);
  }
  if (base_class == CRT_ZERO) {
    if (exponent_class == CRT_INFINITE && !crt_infinity_has_sign()) return crt_no_result(CRT_DOMAIN);
    if (!crt_is_negative(exponent)) return crt_result(zero);
    return g_crt_zero_power_is_domain_error == 1 ? crt_no_result(CRT_DOMAIN) : crt_infinite_result(CRT_SINGULARITY);
  }
  if (base_class == CRT_INFINITE || exponent_class == CRT_INFINITE) {
    if (crt_is_negative(base) || !crt_infinity_has_sign()) return crt_no_result(CRT_DOMAIN);
    return crt_is_negative(exponent) ? crt_result(zero) : crt_infinite_result(CRT_OVERFLOW);
  }
  if (!crt_is_negative(base)) return crt_positive_power(base, exponent);
  bool odd;
  if (!crt_exponent_is_whole(exponent, &odd)) return crt_no_result(CRT_DOMAIN);
  struct CrtMathResult power = crt_positive_power(crt_amount(base), exponent);
  /* The sign is lost when the power is too large or too small: the original leaves before it. */
  bool in_range = power.error == CRT_NO_ERROR && !extF80_eq(power.value, zero);
  if (odd && in_range) power.value = crt_negated(power.value);
  return power;
}

/* The angle of the point (x, y) (34:0x152f to 34:0x15d9). */
static struct CrtMathResult crt_angle(Fp80 y, Fp80 x)
{
  enum CrtNumberClass y_class = crt_class_of(y), x_class = crt_class_of(x);
  Fp80 half_pi = crt_load_extended(g_crt_half_pi), pi = crt_with_exponent(half_pi, FP80_EXPONENT_OF_1 + 1);
  if (y_class == CRT_NAN && x_class == CRT_NAN) return crt_result_with_error(fp80_add(y, x), CRT_DOMAIN);
  if (y_class == CRT_NAN) return crt_result_with_error(y, CRT_DOMAIN);
  if (x_class == CRT_NAN) return crt_result_with_error(x, CRT_DOMAIN);
  if (y_class == CRT_INFINITE) {
    if (x_class == CRT_INFINITE || !crt_infinity_has_sign()) return crt_no_result(CRT_DOMAIN);
    /* The library's own mistake: it takes the sign from x instead of y, and y stays on the x87 stack below the result. */
    return (struct CrtMathResult){.value = crt_is_negative(x) ? crt_negated(half_pi) : half_pi, .operand_stays = true};
  }
  if (x_class == CRT_INFINITE || (y_class == CRT_ZERO && x_class == CRT_NORMAL)) return crt_result(crt_is_negative(x) ? pi : fp80_from_i32(0));
  if (x_class == CRT_ZERO) {
    if (y_class == CRT_ZERO) return crt_no_result(CRT_DOMAIN);
    return crt_result(crt_is_negative(y) ? crt_negated(half_pi) : half_pi);
  }
  Fp80 angle;
  double across = fabs(fp80_to_f64(x)), up = fabs(fp80_to_f64(y));
  if (extF80_lt(crt_amount(x), crt_amount(y))) angle = fp80_sub(half_pi, fp80_from_f64(atan2(across, up)));
  else angle = fp80_from_f64(atan2(up, across));
  if (crt_is_negative(x)) angle = fp80_sub(pi, angle);
  return crt_result(crt_is_negative(y) ? crt_negated(angle) : angle);
}

/* Do the work of a record. Only the functions that the game uses are here; the records of exp, log, log10, tan, cotan, asin, acos and atan have
 * no caller. */
static struct CrtMathResult crt_operate(uint16_t record, Fp80 first, Fp80 last)
{
  switch (record) {
    case CRT_SQRT_RECORD: return crt_square_root(last);
    case CRT_SIN_RECORD: return crt_sine_or_cosine(last, false);
    case CRT_COS_RECORD: return crt_sine_or_cosine(last, true);
    case CRT_POW_RECORD: return crt_power(first, last);
    case CRT_ATAN2_RECORD: return crt_angle(first, last);
    default: break;
  }
  fprintf(stderr, "segment 34: math record DS:0x%04x has no caller in the game and is not modelled\n", record);
  abort();
}

/* The result that a function has after an error. */
static Fp80 crt_result_after_error(uint8_t action, Fp80 result)
{
  Fp80 huge = crt_load_double(g_crt_huge);
  switch (action) {
    case CRT_RESULT_ZERO: return fp80_from_i32(0);
    case CRT_RESULT_HUGE: return extF80_lt(result, fp80_from_i32(0)) ? crt_negated(huge) : huge;
    case CRT_RESULT_MINUS_HUGE: return crt_negated(huge);
    default: return result;
  }
}

/* Fill the matherr record, call matherr, and set errno unless that dealt with the error. */
static void crt_report_math_error(uint16_t bp, uint8_t type)
{
  enum { EDOM_NUMBER = 33, ERANGE_NUMBER = 34, ERROR_RECORD_AT = 7270, COLON_AT = 7318 };
  uint16_t record_at = crt_math_frame(bp)->record;
  const struct CrtMathRecord *record = &NEAR_AT(struct CrtMathRecord, record_at);
  g_crt_math_error_type = type;
  g_crt_math_error_function = (uint16_t)(record_at + offsetof(struct CrtMathRecord, name));
  g_crt_math_error_is_log_of_zero = type == CRT_SINGULARITY && memcmp(record->name, "log", 3) == 0;
  if (g_crt_result_on_fpu == 0) {
    memcpy(g_fp_operand_a, crt_math_frame(bp)->operands[0], sizeof(double));
    if (record->operand_count != 1) memcpy(g_fp_operand_b, crt_math_frame(bp)->operands[1], sizeof(double));
  }
  crt_store_double(g_crt_math_error_result, crt_result_after_error(record->error_action[type - 1], crt_fpu_pop()));
  if (CALL16(crt_matherr, ERROR_RECORD_AT) == 0) {
    g_crt_errno = g_crt_math_error_is_log_of_zero || g_crt_math_error_type >= CRT_OVERFLOW ? ERANGE_NUMBER : EDOM_NUMBER;
    uint16_t message = g_crt_math_error_messages[type];
    if (message != 0) {
      (void)crt_write_error_text(g_crt_math_error_function - 1); /* the counted name */
      (void)crt_write_error_text(COLON_AT);
      rt_call_far(FN_crt_write_runtime_message, FAR_PASCAL, &message, 1);
    }
  }
  crt_fpu_push(crt_load_double(g_crt_math_error_result));
  crt_store_double(g_fp_result, fp80_stack[0]);
}

/* The common exit of the four entries: deal with an error and store the result. Without g_crt_result_on_fpu the result leaves the x87 stack. */
static void crt_finish_math(uint16_t bp)
{
  uint8_t error = crt_math_frame(bp)->error;
  bool failed = (int8_t)error > CRT_NO_ERROR;
  if (!failed || error == CRT_PARTIAL_LOSS) {
    fp80_clear_exceptions();
    crt_store_double(g_fp_result, fp80_stack[0]);
    if (fp80_exceptions() & FP80_EXC_OE) {
      error = CRT_OVERFLOW;
      failed = true;
    }
  }
  if (failed) crt_report_math_error(bp, error);
  if (g_crt_result_on_fpu == 0) crt_store_double(g_fp_result, crt_fpu_pop());
  fp80_set_cw(crt_math_frame(bp)->callers_control_word);
}

/* Run the function of a record on the top of the x87 stack, in the frame of an entry (34:0x2068 and 34:0x20aa). */
static void crt_run_operation(uint16_t record, bool two_operands)
{
  /* All exceptions but the first three masked, digits of 64 bits, rounding to the nearest number, affine infinity. */
  enum { MASK_MORE = 56, FULL_PRECISION = 4864 };
  uint16_t control_word = fp80_get_cw();
  crt_math_frame(rt_bp)->record = record;
  crt_math_frame(rt_bp)->callers_control_word = control_word;
  fp80_set_cw((uint16_t)((control_word & 0xff) | MASK_MORE | FULL_PRECISION));
  Fp80 last = crt_fpu_pop(), first = two_operands ? crt_fpu_pop() : last;
  struct CrtMathResult result = crt_operate(record, first, last);
  if (result.operand_stays) crt_fpu_push(first);
  crt_fpu_push(result.value);
  crt_math_frame(rt_bp)->error = result.error;
}
static void crt_run_math(uint16_t record, bool two_operands, bool on_fpu)
{
  crt_run_operation(record, two_operands);
  g_crt_result_on_fpu = on_fpu;
  crt_finish_math(rt_bp);
}

enum { CRT_MATH_LOCALS = 20 };

/* crt_cintrindisp2: run a math function of two operands on ST(1) and ST(0); the result replaces them. The operands are kept for matherr.
 * Tag: 34:0x1c04 FUN_1108_1c04, jumped to by the entries (register argument DX = record); no result but ST(0). */
DECOMP(34, 0x1c04, crt_cintrindisp2, REGISTER)
void crt_cintrindisp2(Regs16 *r)
{
  FRAME_ENTER(CRT_MATH_LOCALS);
  if (g_fp_keep_no_operands == 0) {
    crt_store_double(g_fp_operand_a, fp80_stack[1]);
    crt_store_double(g_fp_operand_b, fp80_stack[0]);
  }
  crt_run_math(r->dx, true, true);
  FRAME_LEAVE();
}

/* crt_cintrindisp1: the same for a function of one operand, ST(0).
 * Tag: 34:0x1c34 FUN_1108_1c34, jumped to by the entries (register argument DX = record); no result but ST(0). */
DECOMP(34, 0x1c34, crt_cintrindisp1, REGISTER)
void crt_cintrindisp1(Regs16 *r)
{
  FRAME_ENTER(CRT_MATH_LOCALS);
  if (g_fp_keep_no_operands == 0) crt_store_double(g_fp_operand_a, fp80_stack[0]);
  crt_run_math(r->dx, false, true);
  FRAME_LEAVE();
}

/* crt_ctrandisp2: run a math function of two operands on the doubles that the caller of the entry pushed.
 * Tag: 34:0x1c60 FUN_1108_1c60, jumped to by the entries (register argument DX = record; two doubles above the return address);
 * AX = near pointer to the result. */
DECOMP(34, 0x1c60, crt_ctrandisp2, REGISTER)
void crt_ctrandisp2(Regs16 *r)
{
  FRAME_ENTER(CRT_MATH_LOCALS);
  crt_fpu_push(crt_load_double(crt_math_frame(rt_bp)->operands[0]));
  crt_fpu_push(crt_load_double(crt_math_frame(rt_bp)->operands[1]));
  crt_run_math(r->dx, true, false);
  r->ax = CRT_MATH_RESULT_AT;
  FRAME_LEAVE();
}

/* crt_ctrandisp1: the same for a function of one operand.
 * Tag: 34:0x1c7a FUN_1108_1c7a, jumped to by the entries (register argument DX = record; a double above the return address);
 * AX = near pointer to the result. */
DECOMP(34, 0x1c7a, crt_ctrandisp1, REGISTER)
void crt_ctrandisp1(Regs16 *r)
{
  FRAME_ENTER(CRT_MATH_LOCALS);
  crt_fpu_push(crt_load_double(crt_math_frame(rt_bp)->operands[0]));
  crt_run_math(r->dx, false, false);
  r->ax = CRT_MATH_RESULT_AT;
  FRAME_LEAVE();
}

/* crt_math_exit: the common exit as the entries jump to it, with their frame still open: finish, close the frame and return for them.
 * Tag: 34:0x1c93 FUN_1108_1c93, jumped to (register argument BP = the frame of the entry; result in ST(0)). */
DECOMP(34, 0x1c93, crt_math_exit, REGISTER)
void crt_math_exit(Regs16 *r)
{
  FRAME_ENTER(0);
  crt_finish_math(r->bp);
  if (g_crt_result_on_fpu == 0) r->ax = CRT_MATH_RESULT_AT;
  FRAME_LEAVE();
  crt_close_frame(r);
}

/* crt_yl2x: ST(1) times the binary logarithm of ST(0), the first step of a power; the result replaces both.
 * Tag: 34:0x1379 FUN_1108_1379, near, arguments and result on the x87 stack. */
DECOMP(34, 0x1379, crt_yl2x, NEAR_PASCAL)
void crt_yl2x(void)
{
  Fp80 number = crt_fpu_pop(), factor = crt_fpu_pop();
  crt_fpu_push(fp80_fyl2x(number, factor));
}

/* crt_two_to_x_parts: the second step of a power: split ST(0) into a whole number, then ST(1), and a fraction f; ST(0) = 2^|f| - 1.
 * Tag: 34:0x13cc FUN_1108_13cc, near, BP = the frame of the entry (it gets the sign of f there, in the status word); DL = the x87 status after the
 * whole number was compared with 0. When ST(0) is 2^14 or more the original does not return here but, with infinity or 0, from the operation that
 * called it; the C of the operation (crt_positive_power) does that, and this entry is never called so. */
DECOMP(34, 0x13cc, crt_two_to_x_parts, NEAR_REGISTER)
void crt_two_to_x_parts(Regs16 *r)
{
  enum { FPU_REGISTERS = 8, STATUS_TOP_SHIFT = 3, STATUS_LESS = 1, STATUS_EQUAL = 64 };
  struct CrtPowerParts parts = crt_split_power(crt_fpu_pop());
  if (parts.too_large) {
    fprintf(stderr, "34:0x13cc: a power beyond 2^14 leaves through its caller and is not modelled here\n");
    abort();
  }
  crt_fpu_push(parts.whole);
  crt_fpu_push(parts.power_less_1);
  Fp80 zero = fp80_from_i32(0);
  uint16_t status = (uint16_t)((FPU_REGISTERS - fp80_stack_count) << STATUS_TOP_SHIFT);
  if (extF80_lt(parts.whole, zero)) status |= STATUS_LESS;
  if (extF80_eq(parts.whole, zero)) status |= STATUS_EQUAL;
  r->dx = (uint16_t)((r->dx & ~0xff) | status);
  r->flags = FLAG_ZERO | FLAG_PARITY;
}

/* ---- Floating point numbers as text --------------------------------------------------------------------------------------------------------- */

/* A number that crt_fltout took apart: 0.DIGITS times 10 to the power point_at. */
typedef struct CrtDecimal {
  uint16_t sign; /* '-' or a space */
  int16_t point_at;
  uint16_t flags;
  uint16_t digits; /* near text */
} PACKED CrtDecimal;
STATIC_SIZE(struct CrtDecimal, 8);

static uint8_t *crt_letter(uint32_t text) { return FAR_AT(uint8_t, text); }
/* A far pointer moved within its segment. */
static uint32_t crt_text_at(uint32_t text, int16_t distance) { return MK_FP(FP_SEG(text), FP_OFF(text) + distance); }
static struct CrtDecimal crt_decimal(uint16_t at) { return NEAR_AT(struct CrtDecimal, at); }
static bool crt_decimal_is_negative(uint16_t at) { return crt_decimal(at).sign == '-'; }

/* Take the double at a far pointer apart. */
static uint16_t crt_take_apart(uint32_t number)
{
  uint16_t words[4];
  memcpy(words, LIN(number), sizeof words);
  return CALL16(crt_fltout, words[0], words[1], words[2], words[3]);
}

/* crt_forcdecpt: put a decimal point after the first digits of a number's text (the # flag of printf). For a text with an exponent it goes after
 * the first letter.
 * Tag: 34:0x15da FUN_1108_15da, FAR CDECL (far text). */
DECOMP(34, 0x15da, crt_forcdecpt, FAR_CDECL)
void crt_forcdecpt(uint32_t text)
{
  uint8_t first = *crt_letter(text);
  if (crt_letter_is(first, LETTER_CAPITAL)) first += TO_SMALL_LETTER;
  if (first != 'e') {
    do text = crt_text_at(text, 1);
    while (crt_letter_is(*crt_letter(text), LETTER_DIGIT));
  }
  uint8_t moved = '.', written;
  do {
    uint8_t next = *crt_letter(text);
    written = *crt_letter(text) = moved;
    moved = next;
    text = crt_text_at(text, 1);
  } while (written != 0);
}

/* crt_cropzeros: take the zeros off the end of a number's fraction, and the decimal point if nothing is left of it (%g of printf).
 * Tag: 34:0x1650 FUN_1108_1650, FAR CDECL (far text). */
DECOMP(34, 0x1650, crt_cropzeros, FAR_CDECL)
void crt_cropzeros(uint32_t text)
{
  while (*crt_letter(text) != 0 && *crt_letter(text) != '.') text = crt_text_at(text, 1);
  if (*crt_letter(text) == 0) return;
  do text = crt_text_at(text, 1);
  while (*crt_letter(text) != 0 && *crt_letter(text) != 'e' && *crt_letter(text) != 'E');
  uint32_t rest = text;
  do text = crt_text_at(text, -1);
  while (*crt_letter(text) == '0');
  if (*crt_letter(text) == '.') text = crt_text_at(text, -1);
  uint8_t letter;
  do {
    letter = *crt_letter(rest);
    rest = crt_text_at(rest, 1);
    text = crt_text_at(text, 1);
    *crt_letter(text) = letter;
  } while (letter != 0);
}

/* crt_positive: whether a double is 0 or more.
 * Tag: 34:0x16d4 FUN_1108_16d4, FAR CDECL (near pointer to the double); AX = 1 or 0. */
DECOMP(34, 0x16d4, crt_positive, FAR_CDECL)
uint16_t crt_positive(uint16_t number)
{
  return extF80_le(crt_load_double(g_crt_zero), crt_load_double(&NEAR_AT(uint8_t, number)));
}

/* crt_fassign: store the number of a text as a double or as a float (scanf).
 * Tag: 34:0x170a FUN_1108_170a, FAR CDECL (as a double, far target, near text). */
DECOMP(34, 0x170a, crt_fassign, FAR_CDECL)
void crt_fassign(uint16_t as_double, uint32_t target, uint16_t text)
{
  FRAME_ENTER_REGS(2, 2);
  uint16_t number = CALL16(crt_atof, text);
  if (as_double) {
    memcpy(LIN(target), &NEAR_AT(uint8_t, number), sizeof(double));
  } else {
    float value = fp80_to_f32(crt_load_double(&NEAR_AT(uint8_t, number)));
    memcpy(LIN(target), &value, sizeof value);
  }
  FRAME_LEAVE();
}

/* Move a text up in memory, to make room for letters before it. */
static void crt_make_room(uint32_t text, uint16_t distance)
{
  if (distance == 0) return;
  uint16_t bytes = (uint16_t)(CALL16(crt_fstrlen, ARG32(text)) + 1);
  CALL(crt_far_memmove, ARG32(crt_text_at(text, (int16_t)distance)), ARG32(text), bytes);
}

/* crt_shift: crt_make_room as the conversions below call it.
 * Tag: 34:0x1bd0 FUN_1108_1bd0, NEAR PASCAL (far text, distance). */
DECOMP(34, 0x1bd0, crt_shift, NEAR_PASCAL)
void crt_shift(uint32_t text, uint16_t distance)
{
  FRAME_ENTER(0);
  crt_make_room(text, distance);
  FRAME_LEAVE();
}

/* Add the exponent to the text e+000. */
static void crt_add_exponent(uint32_t sign_at, int16_t exponent)
{
  if (exponent < 0) {
    exponent = (int16_t)-exponent;
    *crt_letter(sign_at) = '-';
  }
  *crt_letter(crt_text_at(sign_at, 1)) += (uint8_t)(exponent / 100);
  *crt_letter(crt_text_at(sign_at, 2)) += (uint8_t)(exponent % 100 / 10);
  *crt_letter(crt_text_at(sign_at, 3)) += (uint8_t)(exponent % 10);
}

/* crt_cftoe: write a double as d.ddde+ddd (%e of printf). As a part of %g the digits are in the text already.
 * Tag: 34:0x1754 FUN_1108_1754, FAR CDECL (far double, far text, digits after the point, capital E); DX:AX = text. */
DECOMP(34, 0x1754, crt_cftoe, FAR_CDECL)
uint32_t crt_cftoe(uint32_t number, uint32_t text, int16_t places, uint16_t capital)
{
  FRAME_ENTER_REGS(10, 2);
  uint16_t decimal;
  bool part_of_g = g_crt_g_format_running != 0;
  if (part_of_g) {
    decimal = g_crt_g_format_number;
    crt_make_room(crt_text_at(text, crt_decimal_is_negative(decimal)), places > 0);
  } else {
    decimal = crt_take_apart(number);
    uint32_t digits = crt_text_at(text, (int16_t)(crt_decimal_is_negative(decimal) + (places > 0)));
    CALL(crt_fptostr, ARG32(digits), (uint16_t)(places + 1), decimal);
  }
  uint32_t at = text;
  if (crt_decimal_is_negative(decimal)) {
    *crt_letter(at) = '-';
    at = crt_text_at(at, 1);
  }
  if (places > 0) {
    *crt_letter(at) = *crt_letter(crt_text_at(at, 1));
    at = crt_text_at(at, 1);
    *crt_letter(at) = '.';
  }
  at = crt_text_at(at, (int16_t)(places + !part_of_g));
  at = CALL(crt_fstrcpy, ARG32(at), ARG32(MK_FP(MEM_SEL_DGROUP, CRT_EXPONENT_TEXT_AT)));
  if (capital) *crt_letter(at) = 'E';
  if (NEAR_AT(uint8_t, crt_decimal(decimal).digits) != '0') crt_add_exponent(crt_text_at(at, 1), (int16_t)(crt_decimal(decimal).point_at - 1));
  FRAME_LEAVE();
  return text;
}

/* crt_cftoe_g: crt_cftoe as a part of %g.
 * Tag: 34:0x18d6 FUN_1108_18d6, FAR CDECL (far double, far text, digits after the point, capital E); DX:AX = text. */
DECOMP(34, 0x18d6, crt_cftoe_g, FAR_CDECL)
uint32_t crt_cftoe_g(uint32_t number, uint32_t text, int16_t places, uint16_t capital)
{
  FRAME_ENTER(6);
  g_crt_g_format_running = 1;
  uint32_t result = CALL(crt_cftoe, ARG32(number), ARG32(text), places, capital);
  g_crt_g_format_running = 0;
  FRAME_LEAVE();
  return result;
}

/* Write the point of a number, and the zeros between it and the first digit. */
static void crt_put_point(uint32_t at, int16_t point_at, int16_t places, bool part_of_g)
{
  crt_make_room(at, 1);
  *crt_letter(at) = '.';
  if (point_at >= 0) return;
  int16_t zeros = (int16_t)-point_at;
  if (!part_of_g && zeros > places) zeros = places;
  at = crt_text_at(at, 1);
  crt_make_room(at, (uint16_t)zeros);
  CALL(crt_fmemset, ARG32(at), '0', zeros);
}

/* crt_cftof: write a double as ddd.ddd (%f of printf). As a part of %g the digits are in the text already.
 * Tag: 34:0x190a FUN_1108_190a, FAR CDECL (far double, far text, digits after the point); DX:AX = text. */
DECOMP(34, 0x190a, crt_cftof, FAR_CDECL)
uint32_t crt_cftof(uint32_t number, uint32_t text, int16_t places)
{
  FRAME_ENTER_REGS(14, 1);
  uint16_t decimal;
  bool part_of_g = g_crt_g_format_running != 0;
  if (part_of_g) {
    decimal = g_crt_g_format_number;
    if (places == g_crt_g_format_exponent) {
      uint32_t end = crt_text_at(text, (int16_t)(crt_decimal_is_negative(decimal) + places));
      *crt_letter(end) = '0';
      *crt_letter(crt_text_at(end, 1)) = 0;
    }
  } else {
    decimal = crt_take_apart(number);
    uint16_t digits = (uint16_t)(crt_decimal(decimal).point_at + places);
    CALL(crt_fptostr, ARG32(crt_text_at(text, crt_decimal_is_negative(decimal))), digits, decimal);
  }
  uint32_t at = text;
  if (crt_decimal_is_negative(decimal)) {
    *crt_letter(at) = '-';
    at = crt_text_at(at, 1);
  }
  int16_t point_at = crt_decimal(decimal).point_at;
  if (point_at <= 0) {
    crt_make_room(at, 1);
    *crt_letter(at) = '0';
    at = crt_text_at(at, 1);
  } else {
    at = crt_text_at(at, point_at);
  }
  if (places > 0) crt_put_point(at, point_at, places, part_of_g);
  FRAME_LEAVE();
  return text;
}

/* crt_cftof_g: crt_cftof as a part of %g.
 * Tag: 34:0x1a5a FUN_1108_1a5a, FAR CDECL (far double, far text, digits after the point); DX:AX = text. */
DECOMP(34, 0x1a5a, crt_cftof_g, FAR_CDECL)
uint32_t crt_cftof_g(uint32_t number, uint32_t text, int16_t places)
{
  FRAME_ENTER(6);
  g_crt_g_format_running = 1;
  uint32_t result = CALL(crt_cftof, ARG32(number), ARG32(text), places);
  g_crt_g_format_running = 0;
  FRAME_LEAVE();
  return result;
}

/* crt_cftog: write a double in the shorter one of the two forms (%g of printf).
 * Tag: 34:0x1a8c FUN_1108_1a8c, FAR CDECL (far double, far text, digits, capital E); DX:AX = text. */
DECOMP(34, 0x1a8c, crt_cftog, FAR_CDECL)
uint32_t crt_cftog(uint32_t number, uint32_t text, int16_t digits, uint16_t capital)
{
  enum { SMALLEST_EXPONENT = -4 };
  FRAME_ENTER(12);
  uint16_t decimal = crt_take_apart(number);
  g_crt_g_format_number = decimal;
  g_crt_g_format_exponent = (int16_t)(crt_decimal(decimal).point_at - 1);
  uint32_t first_digit = crt_text_at(text, crt_decimal_is_negative(decimal)), result;
  CALL(crt_fptostr, ARG32(first_digit), digits, decimal);
  int16_t exponent = (int16_t)(crt_decimal(g_crt_g_format_number).point_at - 1);
  g_crt_g_format_rounded_up = exponent > g_crt_g_format_exponent;
  g_crt_g_format_exponent = exponent;
  if (exponent < SMALLEST_EXPONENT || exponent >= digits) {
    result = CALL(crt_cftoe_g, ARG32(number), ARG32(text), digits, capital);
  } else {
    if (g_crt_g_format_rounded_up) { /* the rounding made one more digit before the point, so one after it goes */
      uint32_t end = first_digit;
      while (*crt_letter(end) != 0) end = crt_text_at(end, 1);
      *crt_letter(crt_text_at(end, -1)) = 0;
    }
    result = CALL(crt_cftof_g, ARG32(number), ARG32(text), digits);
  }
  FRAME_LEAVE();
  return result;
}

/* crt_cfltcvt: write a double for printf; the first one of the five functions that crt_cfltcvt_init gives it.
 * Tag: 34:0x1b62 FUN_1108_1b62, FAR CDECL (far double, far text, format letter, precision, capital E); DX:AX = text. */
DECOMP(34, 0x1b62, crt_cfltcvt, FAR_CDECL)
uint32_t crt_cfltcvt(uint32_t number, uint32_t text, uint16_t format, int16_t precision, uint16_t capital)
{
  FRAME_ENTER(2);
  uint32_t result;
  if (format == 'e' || format == 'E') result = CALL(crt_cftoe, ARG32(number), ARG32(text), precision, capital);
  else if (format == 'f') result = CALL(crt_cftof, ARG32(number), ARG32(text), precision);
  else result = CALL(crt_cftog, ARG32(number), ARG32(text), precision, capital);
  FRAME_LEAVE();
  return result;
}

/* crt_atof: the floating point number that a text begins with, after white space.
 * Tag: 34:0x1e96 FUN_1108_1e96, FAR CDECL (near text); AX = near pointer to the double. The original's code goes on to 34:0x1ee1. */
DECOMP(34, 0x1e96, crt_atof, FAR_CDECL)
uint16_t crt_atof(uint16_t text)
{
  /* crt_fltin gives a record; the double stands 8 bytes into it. */
  enum { NUMBER_IN_RECORD = 8 };
  FRAME_ENTER_REGS(2, 2);
  while (crt_letter_is(NEAR_AT(uint8_t, text), LETTER_SPACE)) text++;
  uint16_t length = CALL16(crt_float_text_length, text, 0, 0);
  uint16_t record = CALL16(crt_fltin, text, length, 0, 0);
  memcpy(g_crt_atof_result, &NEAR_AT(uint8_t, record + NUMBER_IN_RECORD), sizeof(double));
  FRAME_LEAVE();
  return CRT_ATOF_RESULT_AT;
}

/* ---- Numbers of several words -------------------------------------------------------------------------------------------------------------------- */

/* Whole numbers of several 16-bit words, lowest word first. */

/* Twice the number plus carry; the result is the bit that falls out. */
static uint16_t crt_words_double(uint16_t *words, uint16_t count, uint16_t carry)
{
  enum { TOP_BIT = 15 };
  for (uint16_t i = 0; i < count; i++) {
    uint16_t out = words[i] >> TOP_BIT;
    words[i] = (uint16_t)(words[i] << 1 | carry);
    carry = out;
  }
  return carry;
}
/* Half the number, with carry as the new top bit; the result is the bit that falls out. */
static uint16_t crt_words_halve(uint16_t *words, uint16_t count, uint16_t carry)
{
  enum { TOP_BIT = 15 };
  while (count-- > 0) {
    uint16_t out = words[count] & 1;
    words[count] = (uint16_t)(words[count] >> 1 | carry << TOP_BIT);
    carry = out;
  }
  return carry;
}
/* number = number * factor + more; the result is what does not fit. */
static uint16_t crt_words_scale(uint16_t *number, uint16_t count, uint16_t factor, uint16_t more)
{
  enum { WORD_BITS = 16 };
  for (uint16_t i = 0; i < count; i++) {
    uint32_t part = (uint32_t)number[i] * factor + more;
    number[i] = (uint16_t)part;
    more = (uint16_t)(part >> WORD_BITS);
  }
  return more;
}
/* sum = sum + number; the result is the carry. */
static uint16_t crt_words_add(uint16_t *sum, const uint16_t *number, uint16_t count)
{
  enum { WORD_BITS = 16 };
  uint32_t carry = 0;
  for (uint16_t i = 0; i < count; i++) {
    carry += (uint32_t)sum[i] + number[i];
    sum[i] = (uint16_t)carry;
    carry >>= WORD_BITS;
  }
  return (uint16_t)carry;
}
/* Add 1; the result says whether the number became 0. */
static bool crt_words_increment(uint16_t *words, uint16_t count)
{
  for (uint16_t i = 0; i < count; i++)
    if (++words[i] != 0) return false;
  return true;
}
static void crt_words_negate(uint16_t *words, uint16_t count)
{
  for (uint16_t i = 0; i < count; i++) words[i] = (uint16_t)~words[i];
  (void)crt_words_increment(words, count);
}
static bool crt_words_are_zero(const uint16_t *words, uint16_t count)
{
  uint16_t bits = 0;
  for (uint16_t i = 0; i < count; i++) bits |= words[i];
  return bits == 0;
}
/* The product (2 * count words) of two numbers of count words, without the partial products below the word first: the library leaves them out where
 * they hardly count. */
static void crt_words_multiply(uint16_t *product, const uint16_t *a, const uint16_t *b, uint16_t count, uint16_t first)
{
  enum { WORD_BITS = 16 };
  for (uint16_t i = 0; i < 2 * count; i++) product[i] = 0;
  for (uint16_t i = 0; i < count; i++) {
    uint32_t carry = 0;
    for (uint16_t j = i < first ? first - i : 0; j < count; j++) {
      carry += (uint32_t)a[i] * b[j] + product[i + j];
      product[i + j] = (uint16_t)carry;
      carry >>= WORD_BITS;
    }
    product[i + count] = (uint16_t)carry;
  }
}

/* An 80-bit number as words: the digits, then the sign and the exponent. */
enum { CRT_DIGIT_WORDS = 4, CRT_TOP_BIT = 32768, CRT_EXPONENT_OF_HALF = FP80_EXPONENT_OF_1 - 1 };
struct CrtNumber {
  uint16_t digits[CRT_DIGIT_WORDS];
  uint16_t exponent;
};
STATIC_SIZE(struct CrtNumber, 10);
static struct CrtNumber crt_number_at(uint16_t at)
{
  struct CrtNumber number;
  memcpy(&number, LINN(at), sizeof number);
  return number;
}
static void crt_put_number(uint16_t at, struct CrtNumber number) { memcpy(LINN(at), &number, sizeof number); }

/* ---- Sine and cosine without a 387 ---------------------------------------------------------------------------------------------------------- */

/* The near variables of the series, and the last terms of its two tables. The angle is the upper half of the long product and the word behind it. */
enum { CRT_ANGLE_EXPONENT = 2 * CRT_DIGIT_WORDS, CRT_ANGLE_AT = 7622, CRT_SUM_AT = 7632, CRT_SQUARE_AT = 7642, CRT_TWO_OVER_PI_AT = 7364, CRT_LAST_OF_SINE = 7444, CRT_LAST_OF_COSINE = 7524 };

/* The sum of two 80-bit numbers. The smaller one is rounded before it is added. A difference that begins with one byte of zeros comes out wrong, often
 * as 0. */
static struct CrtNumber crt_number_sum(struct CrtNumber a, struct CrtNumber b)
{
  enum { DIGIT_BITS = 64, BYTE_BITS = 8, TOP_BYTE = 65280 };
  const struct CrtNumber zero = {.exponent = 0};
  if (a.exponent == 0) return b;
  if (b.exponent == 0) return a;
  bool b_is_larger = (a.exponent & FP80_EXPONENT_MASK) < (b.exponent & FP80_EXPONENT_MASK);
  struct CrtNumber large = b_is_larger ? b : a, small = b_is_larger ? a : b;
  uint16_t exponent = large.exponent & FP80_EXPONENT_MASK, sign = large.exponent & FP80_SIGN, distance = exponent - (small.exponent & FP80_EXPONENT_MASK);
  if (distance > DIGIT_BITS) return large;
  uint16_t last_out = 0;
  for (uint16_t i = 0; i < distance; i++) last_out = crt_words_halve(small.digits, CRT_DIGIT_WORDS, 0);
  if (last_out != 0) (void)crt_words_increment(small.digits, CRT_DIGIT_WORDS);

  if (((a.exponent ^ b.exponent) & FP80_SIGN) == 0) {
    if (crt_words_add(small.digits, large.digits, CRT_DIGIT_WORDS) != 0) {
      if (crt_words_halve(small.digits, CRT_DIGIT_WORDS, 1) != 0) (void)crt_words_increment(small.digits, CRT_DIGIT_WORDS);
      exponent++;
    }
  } else {
    crt_words_negate(small.digits, CRT_DIGIT_WORDS);
    bool small_was_zero = crt_words_are_zero(small.digits, CRT_DIGIT_WORDS);
    if (crt_words_add(small.digits, large.digits, CRT_DIGIT_WORDS) == 0 && !small_was_zero) { /* with equal exponents the "small" one can be larger */
      crt_words_negate(small.digits, CRT_DIGIT_WORDS);
      sign ^= FP80_SIGN;
    }
    if (crt_words_are_zero(small.digits, CRT_DIGIT_WORDS)) return zero;
    if ((small.digits[CRT_DIGIT_WORDS - 1] & TOP_BYTE) == 0) {
      do { /* the library's mistake: "while not 0" instead of "while 0", so digits are lost */
        if (exponent <= BYTE_BITS) return zero;
        exponent -= BYTE_BITS;
        for (uint16_t i = 0; i < BYTE_BITS; i++) (void)crt_words_double(small.digits, CRT_DIGIT_WORDS, 0);
      } while ((small.digits[CRT_DIGIT_WORDS - 1] & TOP_BYTE) != 0);
    }
    while ((small.digits[CRT_DIGIT_WORDS - 1] & CRT_TOP_BIT) == 0) {
      if (exponent <= 1) return zero;
      exponent--;
      (void)crt_words_double(small.digits, CRT_DIGIT_WORDS, 0);
    }
  }
  small.exponent = exponent | sign;
  return small;
}

/* The product of two 80-bit numbers. */
static struct CrtNumber crt_number_product(struct CrtNumber a, struct CrtNumber b)
{
  enum { GUARD = CRT_DIGIT_WORDS - 1 /* the word below the digits */ };
  struct CrtNumber result = {.exponent = 0};
  uint16_t product[2 * CRT_DIGIT_WORDS];
  uint16_t exponent = (uint16_t)((a.exponent & FP80_EXPONENT_MASK) + (b.exponent & FP80_EXPONENT_MASK) - CRT_EXPONENT_OF_HALF);
  if (a.exponent == 0 || b.exponent == 0 || (exponent & CRT_TOP_BIT) != 0) return result;
  exponent |= (a.exponent ^ b.exponent) & FP80_SIGN;
  crt_words_multiply(product, a.digits, b.digits, CRT_DIGIT_WORDS, GUARD);
  if ((product[2 * CRT_DIGIT_WORDS - 1] & CRT_TOP_BIT) == 0) {
    exponent--;
    (void)crt_words_double(product + GUARD, CRT_DIGIT_WORDS + 1, 0);
  }
  if ((product[GUARD] & CRT_TOP_BIT) != 0 && crt_words_increment(product + CRT_DIGIT_WORDS, CRT_DIGIT_WORDS)) {
    exponent++;
    product[2 * CRT_DIGIT_WORDS - 1] = CRT_TOP_BIT;
  }
  memcpy(result.digits, product + CRT_DIGIT_WORDS, sizeof result.digits);
  result.exponent = exponent;
  return result;
}

/* crt_add_numbers: add the 80-bit number at DI to the one at SI.
 * Tag: 34:0x2a00 caseD_41, near, register arguments SI, DI = near pointers; DX, SI and DI are kept. */
DECOMP(34, 0x2a00, crt_add_numbers, NEAR_REGISTER)
void crt_add_numbers(Regs16 *r) { crt_put_number(r->si, crt_number_sum(crt_number_at(r->si), crt_number_at(r->di))); }

/* crt_multiply_numbers: multiply two 80-bit numbers.
 * Tag: 34:0x2b87 FUN_1108_2b87, near, register arguments SI, DX = near pointers, and on the stack a near pointer to the product, which it removes;
 * DX, SI and DI are kept. */
DECOMP(34, 0x2b87, crt_multiply_numbers, NEAR_REGISTER)
void crt_multiply_numbers(Regs16 *r)
{
  uint16_t product_at = FAR_REC(uint16_ua, r->ss, r->sp)[1]; /* above the return address */
  crt_put_number(product_at, crt_number_product(crt_number_at(r->si), crt_number_at(r->dx)));
  r->sp = (uint16_t)(r->sp + 2 * sizeof(uint16_t));
}

/* The sum of a series in the square of the angle, by Horner's rule; last_term is the near pointer to its last factor, and g_crt_series_terms_left the
 * number of factors before that. */
static void crt_sum_series(uint16_t last_term)
{
  uint16_t terms = g_crt_series_terms_left;
  struct CrtNumber square = crt_number_at(CRT_SQUARE_AT), sum = crt_number_product(crt_number_at(last_term), square);
  for (uint16_t term = 1; term <= terms; term++) {
    if (term > 1) sum = crt_number_product(sum, square);
    sum = crt_number_sum(sum, crt_number_at((uint16_t)(last_term - term * sizeof sum)));
  }
  g_crt_series_terms_left = 0;
  crt_put_number(CRT_SUM_AT, sum);
}

/* crt_polynomial: the sum of a series in the square of the angle; it goes to DS:0x1dd0.
 * Tag: 34:0x225c FUN_1108_225c, near, register argument DI = near pointer to the last factor, DS:0x1dee = the number of others; SI = the sum, DI = the first factor, DX = the square. */
DECOMP(34, 0x225c, crt_polynomial, NEAR_REGISTER)
void crt_polynomial(Regs16 *r)
{
  uint16_t table_bytes = (uint16_t)(g_crt_series_terms_left * sizeof(struct CrtNumber));
  crt_sum_series(r->di);
  r->si = CRT_SUM_AT;
  r->dx = CRT_SQUARE_AT;
  r->di = (uint16_t)(r->di - table_bytes);
}

/* The full product of the digits of two positive 80-bit numbers; its exponent becomes that of the angle. */
static void crt_multiply_fully(uint16_t first_at, uint16_t second_at)
{
  struct CrtNumber first = crt_number_at(first_at), second = crt_number_at(second_at);
  uint16_t exponent = (uint16_t)(first.exponent + second.exponent - CRT_EXPONENT_OF_HALF);
  crt_words_multiply(g_crt_long_product, first.digits, second.digits, CRT_DIGIT_WORDS, 0);
  if ((g_crt_long_product[2 * CRT_DIGIT_WORDS - 1] & CRT_TOP_BIT) == 0) {
    exponent--;
    (void)crt_words_double(g_crt_long_product, 2 * CRT_DIGIT_WORDS, 0);
  }
  g_crt_long_product[CRT_ANGLE_EXPONENT] = exponent;
}
/* crt_long_multiply: the full product of the digits of two positive 80-bit numbers, to DS:0x1dbe; its exponent goes to that of the angle.
 * Tag: 34:0x2471 FUN_1108_2471, near, register arguments SI, DI = near pointers, both kept. */
DECOMP(34, 0x2471, crt_long_multiply, NEAR_REGISTER)
void crt_long_multiply(Regs16 *r) { crt_multiply_fully(r->si, r->di); }

/* Shift the long product left, at least once, until its top bit is set. Returns the number of shifts. */
static uint16_t crt_shift_product_up(void)
{
  uint16_t shifts = 0;
  do {
    shifts++;
    (void)crt_words_double(g_crt_long_product, 2 * CRT_DIGIT_WORDS, 0);
  } while ((g_crt_long_product[2 * CRT_DIGIT_WORDS - 1] & CRT_TOP_BIT) == 0);
  g_crt_long_product[CRT_ANGLE_EXPONENT] -= shifts;
  return shifts;
}

/* crt_normalize_product: shift the long product left, at least once, until its top bit is set.
 * Tag: 34:0x2608 FUN_1108_2608, near, register argument CX, which it counts down for each shift. */
DECOMP(34, 0x2608, crt_normalize_product, NEAR_REGISTER)
void crt_normalize_product(Regs16 *r) { r->cx -= crt_shift_product_up(); }

/* Write an angle as a number of right angles and a rest between -1/2 and 1/2, and leave the amount of the rest, doubled, at DS:0x1dc6. The type of the
 * error goes to *error. False when no digit of the angle counts: then the result is "indefinite".
 * The library's own mistake: it adds 1 with INC, which leaves no carry for the next word, here twice. */
static bool crt_split_angle(uint8_t *error)
{
  enum { PARTIAL_LOSS_FROM = 28, TOTAL_LOSS_FROM = 32, TURN_BACK = 2 };
  crt_multiply_fully(CRT_ANGLE_AT, CRT_TWO_OVER_PI_AT);
  g_crt_quadrant = 0;
  int16_t whole_bits = (int16_t)(g_crt_long_product[CRT_ANGLE_EXPONENT] - CRT_EXPONENT_OF_HALF);
  if (whole_bits > 0) {
    if (whole_bits >= PARTIAL_LOSS_FROM) *error = CRT_PARTIAL_LOSS;
    if (whole_bits >= TOTAL_LOSS_FROM) {
      *error = CRT_TOTAL_LOSS;
      crt_store_double(g_fp_result, crt_load_extended(g_crt_indefinite));
      return false;
    }
    for (; whole_bits > 0; whole_bits--) g_crt_quadrant = (uint16_t)(g_crt_quadrant << 1 | crt_words_double(g_crt_long_product, 2 * CRT_DIGIT_WORDS, 0));
    g_crt_quadrants_below = g_crt_quadrant;
    g_crt_long_product[CRT_ANGLE_EXPONENT] = CRT_EXPONENT_OF_HALF;
    if ((g_crt_long_product[2 * CRT_DIGIT_WORDS - 1] & CRT_TOP_BIT) == 0) whole_bits = (int16_t)-crt_shift_product_up();
  }
  g_crt_quadrant += g_crt_first_quadrant;
  if (g_crt_quadrant & TURN_BACK) g_crt_series_sign = (uint16_t)~g_crt_series_sign;
  if (whole_bits == 0) { /* the rest is 1/2 or more: count from the next right angle */
    for (uint16_t i = 0; i < 2 * CRT_DIGIT_WORDS; i++) g_crt_long_product[i] = (uint16_t)~g_crt_long_product[i];
    g_crt_long_product[0]++;
    (void)crt_shift_product_up();
    g_crt_quadrant++;
  }
  g_crt_long_product[CRT_ANGLE_EXPONENT]++;
  if (g_crt_long_product[CRT_DIGIT_WORDS - 1] & CRT_TOP_BIT) g_crt_long_product[CRT_DIGIT_WORDS]++;
  return true;
}

/* crt_reduce_angle: the reduction of an angle for the series.
 * Tag: 34:0x2355 FUN_1108_2355, near, BP = the frame of the entry of the math function (it gets the type of an error); changes SI and DI. When no digit
 * of the angle counts it returns for its caller, which has pushed DI and SI, with "indefinite" in ST(0) and AX = near pointer to the result. */
DECOMP(34, 0x2355, crt_reduce_angle, NEAR_REGISTER)
void crt_reduce_angle(Regs16 *r)
{
  r->si = CRT_ANGLE_AT;
  r->di = CRT_TWO_OVER_PI_AT;
  if (crt_split_angle(&crt_math_frame(r->bp)->error)) return;
  const uint16_ua *stack = FAR_REC(uint16_ua, r->ss, r->sp + sizeof(uint16_t)); /* above its own return address */
  crt_fpu_push(crt_load_extended(g_crt_indefinite));
  r->ax = CRT_MATH_RESULT_AT;
  r->si = stack[0];
  r->di = stack[1];
}

/* The sine or cosine of an angle by a series, rounded to a double (34:0x2168). */
static struct CrtMathResult crt_sum_sine_series(Fp80 angle, bool cosine)
{
  enum { HALF_OF_LAST_BIT = 1024, EXPONENT_CHANGE = 15360 /* 80-bit less double */, EXPONENT_SHIFT = 4, DIGIT_SHIFT = 5, REST_SHIFT = 11, SERIES_TERMS = 7 };
  struct CrtNumber sum;
  uint8_t error = CRT_NO_ERROR;
  memcpy(g_crt_long_product + CRT_DIGIT_WORDS, &angle, FP80_BYTES);
  g_crt_first_quadrant = cosine;
  g_crt_series_sign = cosine ? 0 : g_crt_long_product[CRT_ANGLE_EXPONENT];
  g_crt_long_product[CRT_ANGLE_EXPONENT] &= FP80_EXPONENT_MASK;
  if (!crt_split_angle(&error)) return crt_no_result(error);

  struct CrtNumber rest = crt_number_at(CRT_ANGLE_AT);
  crt_put_number(CRT_SQUARE_AT, crt_number_product(rest, rest));
  bool with_cosine = (g_crt_quadrant & 1) != 0;
  g_crt_series_terms_left = SERIES_TERMS;
  crt_sum_series(with_cosine ? CRT_LAST_OF_COSINE : CRT_LAST_OF_SINE);
  sum = crt_number_at(CRT_SUM_AT);
  if (!with_cosine) sum = crt_number_product(sum, rest);

  static const uint16_t half[CRT_DIGIT_WORDS] = {HALF_OF_LAST_BIT};
  if (crt_words_add(sum.digits, half, CRT_DIGIT_WORDS) != 0) {
    sum.digits[CRT_DIGIT_WORDS - 1] = CRT_TOP_BIT;
    sum.exponent++;
  }
  crt_put_number(CRT_SUM_AT, sum);
  uint16_t words[CRT_DIGIT_WORDS]; /* of the double */
  for (uint16_t i = 0; i + 1 < CRT_DIGIT_WORDS; i++) words[i] = (uint16_t)(sum.digits[i + 1] << DIGIT_SHIFT | sum.digits[i] >> REST_SHIFT);
  uint16_t digits_on_top = (sum.digits[CRT_DIGIT_WORDS - 1] & (CRT_TOP_BIT - 1)) >> REST_SHIFT;
  words[CRT_DIGIT_WORDS - 1] = (uint16_t)((sum.exponent - EXPONENT_CHANGE) << EXPONENT_SHIFT | digits_on_top) ^ (g_crt_series_sign & CRT_TOP_BIT);
  memcpy(g_fp_result, words, sizeof words);
  return crt_result_with_error(crt_load_double(g_fp_result), error);
}

/* ---- Steps of the math functions ------------------------------------------------------------------------------------------------------------ */

/* crt_trandisp1: run the operation of a record for the class of ST(0), with full precision.
 * Tag: 34:0x2068 FUN_1108_2068, near, register arguments DX = record, BP = the frame of the entry, which gets the record, the control word and the
 * type of an error; the result is in ST(0). */
DECOMP(34, 0x2068, crt_trandisp1, NEAR_REGISTER)
void crt_trandisp1(Regs16 *r) { crt_run_operation(r->dx, false); }

/* crt_trandisp2: the same for the classes of the two operands ST(1) and ST(0).
 * Tag: 34:0x20aa FUN_1108_20aa, near, register arguments DX = record, BP = the frame of the entry; the result is in ST(0). */
DECOMP(34, 0x20aa, crt_trandisp2, NEAR_REGISTER)
void crt_trandisp2(Regs16 *r) { crt_run_operation(r->dx, true); }

/* crt_matherr: what the program wants to do about a math error; this is the library's own, which leaves it to the library.
 * Tag: 34:0x270c FUN_1108_270c, FAR CDECL (near record of the error); AX = 0, not dealt with. */
DECOMP(34, 0x270c, crt_matherr, FAR_CDECL)
uint16_t crt_matherr(uint16_t error)
{
  (void)error;
  return 0;
}

/* crt_find_fpu_type: an initializer: find the type of the coprocessor from what it does with infinities and remember it. The original tells an 8087
 * (1), a 287 (2) and a 387 or later (3) apart. The x87 of this program is a 387: for it plus and minus infinity are different numbers.
 * Tag: 34:0x2636 FUN_1108_2636, FAR CDECL (); AX is not a result, it keeps the status word of the compare. */
DECOMP(34, 0x2636, crt_find_fpu_type, FAR_CDECL)
uint16_t crt_find_fpu_type(void)
{
  enum { FP_IS_THERE = 11, FPU_387 = 3, STATUS_LESS_AFTER_DIVISION_BY_ZERO = 260 };
  if (g_crt_fp_math_segment == 0) return MEM_SEL_DGROUP;
  KDosRegs fp = {.bx = FP_IS_THERE};
  fpMath(&fp);
  if (fp.ax == 0) return 0;
  fp80_stack_count = 0;
  fp80_clear_exceptions();
  g_crt_fpu_type = FPU_387;
  return STATUS_LESS_AFTER_DIVISION_BY_ZERO;
}

/* crt_keep_no_operands: an initializer: the math functions need not store their operands for matherr, since the program has no matherr of its own.
 * Tag: 34:0x271f RANGE_34_271f, FAR CDECL (); it changes no register. */
DECOMP(34, 0x271f, crt_keep_no_operands, FAR_CDECL)
void crt_keep_no_operands(void) { g_fp_keep_no_operands = 1; }

/* crt_float_text_length: the length of a near text. The library passes it on with two more words that nothing reads.
 * Tag: 34:0x284c FUN_1108_284c, FAR CDECL (near text); AX = length. */
DECOMP(34, 0x284c, crt_float_text_length, FAR_CDECL)
uint16_t crt_float_text_length(uint16_t text) { return (uint16_t)strlen(LINN(text)); }

/* ---- Floating point numbers to digits ------------------------------------------------------------------------------------------------------- */

/* The tables of powers of ten in the code segment: 10^1 to 10^7, 10^8 to 10^56, 10^64 and so on, one octal digit of the power after the other. */
struct CrtPowersOfTen {
  uint16_t positive, negative; /* offsets of the two tables */
  uint16_t entry_bytes;        /* the last 10 bytes of an entry are an 80-bit number */
};
enum { CRT_OCTAL = 8 };
static const uint8_t *crt_code(uint16_t at) { return FAR_REC(uint8_t, SEG_SEL(34), at); }
static uint16_t crt_first_power(struct CrtPowersOfTen table, int16_t power) { return power < 0 ? table.negative : table.positive; }
static uint16_t crt_amount_of(int16_t number) { return (uint16_t)(number < 0 ? -number : number); }

/* number * 10^power on the x87. */
static Fp80 crt_times_power_of_ten(Fp80 number, int16_t power, struct CrtPowersOfTen table)
{
  uint16_t entries = crt_first_power(table, power);
  for (uint16_t left = crt_amount_of(power); left != 0; left /= CRT_OCTAL) {
    uint16_t digit = left % CRT_OCTAL;
    if (digit != 0) number = fp80_mul(number, crt_load_extended(crt_code((uint16_t)(entries + digit * table.entry_bytes - FP80_BYTES))));
    entries = (uint16_t)(entries + (CRT_OCTAL - 1) * table.entry_bytes);
  }
  return number;
}
static const struct CrtPowersOfTen g_crt_powers_for_output = {.positive = 11746, .negative = 11936, .entry_bytes = FP80_BYTES};

/* crt_scale_ten: multiply ST(0) by a power of ten.
 * Tag: 34:0x2f5e FUN_1108_2f5e, near, register argument DI = the power; it ends as 0. */
DECOMP(34, 0x2f5e, crt_scale_ten, NEAR_REGISTER)
void crt_scale_ten(Regs16 *r)
{
  crt_fpu_push(crt_times_power_of_ten(crt_fpu_pop(), (int16_t)r->di, g_crt_powers_for_output));
  r->di = 0;
}

/* What crt_find_digits finds. The digits are a counted text; the number is 0.DIGITS times 10 to the power point_at. */
struct CrtDigits {
  bool finite;
  uint8_t sign;
  int16_t point_at;
  uint16_t text;
  bool worked_out; /* neither 0 nor a special text */
  uint16_t rest;   /* a word of what is left behind the digits */
};
enum { CRT_DIGITS_TEXT_AT = 7726, CRT_DIGITS = 16 };

/* The largest power of ten below a positive number, or the one below that: a linear estimate from its exponent and its first 8 digits. */
static int16_t crt_estimate_power(Fp80 number)
{
  /* log10(2) in units of 2^-16, and 2^-24 for the smaller parts */
  enum { PER_EXPONENT = 19728, PER_256_EXPONENTS = 77, PER_FIRST_DIGIT = 154, OF_EXPONENT_0 = 323162868, FIRST_BYTE = 7, BYTE_BITS = 8, WORD_BITS = 16 };
  uint16_t exponent = crt_exponent_of(number);
  uint32_t estimate = (uint32_t)exponent * PER_EXPONENT + (uint32_t)(exponent >> BYTE_BITS) * PER_256_EXPONENTS;
  estimate += (uint32_t)((const uint8_t *)&number)[FIRST_BYTE] * PER_FIRST_DIGIT - OF_EXPONENT_0;
  return (int16_t)(estimate >> WORD_BITS);
}

/* Bring a positive number between 1/10 and 1 with a power of ten, which is the result. The number stays in the work area, with 80 bits. */
static int16_t crt_bring_below_one(void)
{
  enum { ALMOST_ONE = 10343, ONE_TENTH = 10353 /* code offsets */, FPU_REGISTERS = 8, TOP_SHIFT = 11, STATUS_LESS = 256, STATUS_EQUAL = 16384 };
  g_crt_digits_old_control = fp80_get_cw();
  g_crt_digits_control = (uint16_t)((g_crt_digits_control & ~0xff) | (g_crt_digits_old_control & 0xff));
  fp80_set_cw(g_crt_digits_control);
  Fp80 number = crt_load_double(g_crt_digits_number), limit = crt_load_extended(crt_code(ALMOST_ONE));
  memcpy(g_crt_digits_number, &number, FP80_BYTES);
  int16_t power = crt_estimate_power(number);
  number = crt_times_power_of_ten(number, (int16_t)-power, g_crt_powers_for_output);
  uint16_t compared = extF80_lt(limit, number) ? STATUS_LESS : extF80_eq(limit, number) ? STATUS_EQUAL : 0;
  g_crt_digits_status = (uint16_t)((FPU_REGISTERS - 1 - fp80_stack_count) % FPU_REGISTERS << TOP_SHIFT | compared);
  if (compared != 0) {
    power++;
    number = fp80_mul(number, crt_load_extended(crt_code(ONE_TENTH)));
  }
  memcpy(g_crt_digits_number, &number, FP80_BYTES);
  fp80_set_cw(g_crt_digits_old_control);
  return power;
}

/* Write the 16 digits of the number between 1/10 and 1 in the work area, without the zeros at the end. Returns a word of the rest. */
static uint16_t crt_write_digits(void)
{
  enum { FRACTION_WORDS = CRT_DIGIT_WORDS + 1, HALF_OF_LAST_DIGIT = 922, TEN = 10, REST = 2, HIGH_BYTE = 65280 };
  struct CrtNumber number;
  memcpy(&number, g_crt_digits_number, sizeof number);
  uint16_t fraction[FRACTION_WORDS] = {0}; /* only the high byte of the lowest word counts */
  memcpy(fraction + 1, number.digits, sizeof number.digits);
  for (uint16_t i = number.exponent; i < CRT_EXPONENT_OF_HALF; i++) (void)crt_words_halve(fraction, FRACTION_WORDS, 0);
  fraction[0] &= HIGH_BYTE;
  static const uint16_t half[CRT_DIGIT_WORDS] = {HALF_OF_LAST_DIGIT};
  (void)crt_words_add(fraction + 1, half, CRT_DIGIT_WORDS);
  uint8_t count = CRT_DIGITS;
  for (uint16_t i = 1; i <= CRT_DIGITS; i++) g_crt_digits_text[i] = (uint8_t)('0' + crt_words_scale(fraction, FRACTION_WORDS, TEN, 0));
  while (g_crt_digits_text[count] == '0') count--;
  g_crt_digits_text[0] = count;
  return fraction[REST];
}

/* Find the digits of a double. */
static struct CrtDigits crt_find_digits(uint16_t number)
{
  enum { TOP_WORD = 3, DOUBLE_SIGN = 32768, DOUBLE_EXPONENT = 32752, DEFAULT_NAN = 65528, FIRST_DIGIT_BITS = 15, QUIET = 8 };
  enum { SIGNALLING_NAN_TEXT = 7743, QUIET_NAN_TEXT = 7750, INFINITY_TEXT = 7757, INDEFINITE_TEXT = 7763 };
  uint16_t words[CRT_DIGIT_WORDS];
  memcpy(words, LINN(number), sizeof words);
  uint16_t top = words[TOP_WORD];
  bool low_words_zero = crt_words_are_zero(words, TOP_WORD);
  words[TOP_WORD] = top & (DOUBLE_SIGN - 1);
  memcpy(g_crt_digits_number, words, sizeof words);
  struct CrtDigits digits = {.finite = true, .sign = top & DOUBLE_SIGN ? '-' : ' ', .text = CRT_DIGITS_TEXT_AT};
  if (crt_words_are_zero(words, CRT_DIGIT_WORDS)) {
    digits.sign = ' ';
    g_crt_digits_text[0] = 1;
    g_crt_digits_text[1] = '0';
    return digits;
  }
  if ((top & DOUBLE_EXPONENT) == DOUBLE_EXPONENT) {
    digits.finite = false;
    digits.point_at = 1;
    if (low_words_zero && top == DEFAULT_NAN) digits.text = INDEFINITE_TEXT;
    else if (low_words_zero && (top & FIRST_DIGIT_BITS) == 0) digits.text = INFINITY_TEXT;
    else digits.text = top & QUIET ? QUIET_NAN_TEXT : SIGNALLING_NAN_TEXT;
    return digits;
  }
  digits.point_at = crt_bring_below_one();
  digits.rest = crt_write_digits();
  digits.worked_out = true;
  return digits;
}

/* crt_I10_output: find the sign, the power of ten and up to 16 digits of a double.
 * Tag: 34:0x28b5 FUN_1108_28b5, near, register argument SI = near pointer to the double; AX = 1, or 0 when it is infinite or not a number, BL = the sign,
 * DX = the power, SI = near pointer to the counted digits; BP and DI are changed. */
DECOMP(34, 0x28b5, crt_I10_output, NEAR_REGISTER)
void crt_I10_output(Regs16 *r)
{
  enum { BEHIND_NUMBER = 7722 };
  struct CrtDigits digits = crt_find_digits(r->si);
  r->ax = digits.finite;
  r->bx = (uint16_t)((r->bx & ~0xff) | digits.sign);
  r->dx = (uint16_t)digits.point_at;
  r->si = digits.text;
  r->di = BEHIND_NUMBER;
  if (!digits.worked_out) return;
  r->di = (uint16_t)(digits.text + g_crt_digits_text[0] - 1);
  r->bp = digits.rest;
}

/* crt_fltout: take a double apart into its sign, its digits and the place of the decimal point.
 * Tag: 34:0x26bc FUN_1108_26bc, FAR CDECL (double, as four words); AX = near pointer to a struct CrtDecimal. */
DECOMP(34, 0x26bc, crt_fltout, FAR_CDECL)
uint16_t crt_fltout(uint16_t lowest, uint16_t low, uint16_t high, uint16_t highest)
{
  enum { DECIMAL_AT = 7666, NUMBER_AT = 7674, DIGITS_AT = 7682 };
  const uint16_t number[CRT_DIGIT_WORDS] = {lowest, low, high, highest};
  memcpy(g_crt_float_number, number, sizeof number);
  struct CrtDigits digits = crt_find_digits(NUMBER_AT);
  uint8_t count = NEAR_AT(uint8_t, digits.text);
  memcpy(g_crt_float_digits, &NEAR_AT(uint8_t, digits.text + 1), count);
  g_crt_float_digits[count] = 0;
  NEAR_AT(struct CrtDecimal, DECIMAL_AT) =
      (struct CrtDecimal){.sign = digits.sign, .point_at = digits.point_at, .flags = digits.finite, .digits = DIGITS_AT};
  return DECIMAL_AT;
}

/* crt_fptostr: write the first digits of a number that was taken apart, rounded, and zeros when it has fewer. When rounding gives one digit more,
 * the decimal point moves.
 * Tag: 34:0x1ee2 FUN_1108_1ee2, FAR CDECL (far text: out, number of digits, near struct CrtDecimal). */
DECOMP(34, 0x1ee2, crt_fptostr, FAR_CDECL)
void crt_fptostr(uint32_t text, int16_t count, uint16_t decimal)
{
  uint16_t digits = crt_decimal(decimal).digits;
  int16_t end = 1; /* one place is kept free for a digit that rounding brings */
  *crt_letter(text) = '0';
  for (int16_t left = count; left > 0; left--) *crt_letter(crt_text_at(text, end++)) = NEAR_AT(uint8_t, digits) != 0 ? NEAR_AT(uint8_t, digits++) : '0';
  *crt_letter(crt_text_at(text, end)) = 0;
  if (count >= 0 && (int8_t)NEAR_AT(uint8_t, digits) >= '5') {
    while (*crt_letter(crt_text_at(text, --end)) == '9') *crt_letter(crt_text_at(text, end)) = '0';
    ++*crt_letter(crt_text_at(text, end));
  }
  if (*crt_letter(text) == '1') NEAR_AT(struct CrtDecimal, decimal).point_at++;
  else (void)CALL(crt_fstrcpy, ARG32(text), ARG32(crt_text_at(text, 1)));
}

/* ---- Text to floating point numbers --------------------------------------------------------------------------------------------------------- */

/* An 80-bit number with one word of digits more, for the steps of the conversion. */
enum { CRT_LONG_WORDS = 5 };
struct CrtLongNumber {
  uint16_t digits[CRT_LONG_WORDS];
  uint16_t exponent;
};
STATIC_SIZE(struct CrtLongNumber, 12);
static struct CrtLongNumber crt_load_long_number(const void *at)
{
  struct CrtLongNumber number;
  memcpy(&number, at, sizeof number);
  return number;
}

/* crt_shl_12: double a whole number of 80 bits.
 * Tag: 34:0x382c FUN_1108_382c, near, the number is in DI:AX:BX:CX:DX, which are arguments and result. */
DECOMP(34, 0x382c, crt_shl_12, NEAR_REGISTER)
void crt_shl_12(Regs16 *r)
{
  uint16_t number[CRT_LONG_WORDS] = {r->dx, r->cx, r->bx, r->ax, r->di};
  (void)crt_words_double(number, CRT_LONG_WORDS, 0);
  r->dx = number[0];
  r->cx = number[1];
  r->bx = number[2];
  r->ax = number[3];
  r->di = number[4];
}

/* The number that decimal digits (values, not letters) make; it must not be 0. */
static struct CrtLongNumber crt_number_of_digits(const uint8_t *digits, uint16_t count)
{
  enum { TEN = 10, EXPONENT_OF_WHOLE = FP80_EXPONENT_OF_1 + 79 };
  struct CrtLongNumber number = {.exponent = EXPONENT_OF_WHOLE};
  for (uint16_t i = 0; i < count; i++) (void)crt_words_scale(number.digits, CRT_LONG_WORDS, TEN, digits[i]);
  while ((number.digits[CRT_LONG_WORDS - 1] & CRT_TOP_BIT) == 0) {
    (void)crt_words_double(number.digits, CRT_LONG_WORDS, 0);
    number.exponent--;
  }
  return number;
}

/* crt_mtold12: the number that decimal digits make.
 * Tag: 34:0x377e FUN_1108_377e, NEAR PASCAL (far digits, count, near struct CrtLongNumber: out); DX:AX = far pointer to the number. */
DECOMP(34, 0x377e, crt_mtold12, NEAR_PASCAL)
uint32_t crt_mtold12(uint32_t digits, uint16_t count, uint16_t number_at)
{
  struct CrtLongNumber number = crt_number_of_digits(FAR_AT(uint8_t, digits), count);
  memcpy(FAR_REC(uint8_t, rt_ss, number_at), &number, sizeof number);
  return MK_FP(rt_ss, number_at);
}

/* The product of two long numbers, rounded to the nearest one, or to the even one of two. Very small products lose digits, then become 0. */
static struct CrtLongNumber crt_long_number_product(struct CrtLongNumber a, struct CrtLongNumber b)
{
  enum { GUARD = CRT_LONG_WORDS - 1, TOP = 2 * CRT_LONG_WORDS - 1, LARGEST_SUM = 49149, SMALLEST_SUM = 16320 };
  uint16_t sign = (a.exponent ^ b.exponent) & FP80_SIGN;
  struct CrtLongNumber result = {.exponent = sign | FP80_EXPONENT_MASK};
  a.exponent &= FP80_EXPONENT_MASK;
  b.exponent &= FP80_EXPONENT_MASK;
  uint16_t sum = a.exponent + b.exponent;
  if (a.exponent == FP80_EXPONENT_MASK || b.exponent == FP80_EXPONENT_MASK || sum > LARGEST_SUM) return result;
  bool a_is_zero = a.exponent == 0 && crt_words_are_zero(a.digits, CRT_LONG_WORDS), b_is_zero = b.exponent == 0 && crt_words_are_zero(b.digits, CRT_LONG_WORDS);
  if (sum < SMALLEST_SUM || a_is_zero || b_is_zero) return (struct CrtLongNumber){.exponent = 0};
  /* An exponent of 0 means the same power of 2 as 1. */
  int16_t exponent = (int16_t)(sum + (a.exponent == 0) + (b.exponent == 0) - CRT_EXPONENT_OF_HALF);

  uint16_t product[2 * CRT_LONG_WORDS], bits_lost = 0;
  crt_words_multiply(product, a.digits, b.digits, CRT_LONG_WORDS, GUARD);
  while (exponent > 0 && (product[TOP] & CRT_TOP_BIT) == 0) {
    (void)crt_words_double(product + GUARD, CRT_LONG_WORDS + 1, 0);
    exponent--;
  }
  if (exponent <= 0) {
    for (int16_t i = exponent; i <= 0; i++) bits_lost |= crt_words_halve(product + GUARD, CRT_LONG_WORDS + 1, 0);
    exponent = 0;
  }
  if (bits_lost != 0) product[GUARD] |= 1;
  bool round_up = product[GUARD] > CRT_TOP_BIT || (product[GUARD] == CRT_TOP_BIT && (product[GUARD + 1] & 1) != 0);
  if (round_up && crt_words_increment(product + CRT_LONG_WORDS, CRT_LONG_WORDS)) {
    product[TOP] = CRT_TOP_BIT;
    exponent++;
  }
  if ((uint16_t)exponent >= FP80_EXPONENT_MASK) return result;
  memcpy(result.digits, product + CRT_LONG_WORDS, sizeof result.digits);
  result.exponent = (uint16_t)exponent | sign;
  return result;
}

/* crt_ld12mul: multiply a long number by another.
 * Tag: 34:0x35f9 FUN_1108_35f9, NEAR PASCAL (far number: in and out, far factor). */
DECOMP(34, 0x35f9, crt_ld12mul, NEAR_PASCAL)
void crt_ld12mul(uint32_t number, uint32_t factor)
{
  struct CrtLongNumber product = crt_long_number_product(crt_load_long_number(LIN(number)), crt_load_long_number(LIN(factor)));
  memcpy(LIN(number), &product, sizeof product);
}

/* number * 10^power, on the x87 with 64 digits, or without it with 80. */
static struct CrtLongNumber crt_long_times_power_of_ten(struct CrtLongNumber number, int16_t power, bool without_fpu)
{
  static const struct CrtPowersOfTen table = {.positive = 12908, .negative = 13256, .entry_bytes = sizeof(struct CrtLongNumber)};
  enum { MASK_MORE = 56 };
  if (power == 0) return number;
  if (!without_fpu) {
    uint16_t control_word = fp80_get_cw();
    fp80_set_cw(control_word | MASK_MORE);
    Fp80 product = crt_times_power_of_ten(crt_load_extended((const uint8_t *)(number.digits + 1)), power, table);
    fp80_clear_exceptions();
    fp80_set_cw(control_word);
    number.digits[0] = 0;
    memcpy(number.digits + 1, &product, FP80_BYTES);
    return number;
  }
  uint16_t entries = crt_first_power(table, power);
  for (uint16_t left = crt_amount_of(power); left != 0; left /= CRT_OCTAL) {
    uint16_t digit = left % CRT_OCTAL;
    if (digit != 0) {
      struct CrtLongNumber factor = crt_load_long_number(crt_code((uint16_t)(entries + (digit - 1) * table.entry_bytes)));
      if (factor.digits[0] >= CRT_TOP_BIT) factor.digits[1]--; /* the table has the upper 64 digits rounded, for the x87 */
      number = crt_long_number_product(number, factor);
    }
    entries = (uint16_t)(entries + (CRT_OCTAL - 1) * table.entry_bytes);
  }
  return number;
}

/* crt_multtenpow12: multiply a long number by a power of ten.
 * Tag: 34:0x3524 FUN_1108_3524, NEAR PASCAL (far number: in and out, power, whether to do without the x87: always 0 in this program). */
DECOMP(34, 0x3524, crt_multtenpow12, NEAR_PASCAL)
void crt_multtenpow12(uint32_t number, int16_t power, uint16_t without_fpu)
{
  struct CrtLongNumber product = crt_long_times_power_of_ten(crt_load_long_number(LIN(number)), power, without_fpu != 0);
  memcpy(LIN(number), &product, sizeof product);
}

/* What is wrong with the text of a number. */
enum CrtTextFault { CRT_TEXT_TOO_SMALL = 1, CRT_TEXT_TOO_LARGE = 2, CRT_TEXT_NO_NUMBER = 4 };
/* The parts of the text of a number: 0 or more digits as values, times 10 to a power. */
enum { CRT_KEPT_DIGITS = 25 };
struct CrtNumberText {
  uint32_t end; /* the first letter that does not belong to the number */
  uint16_t sign;
  uint16_t count;
  int16_t power;
  uint8_t digits[CRT_KEPT_DIGITS];
};

static bool crt_is_digit(uint32_t at) { return *crt_letter(at) >= '0' && *crt_letter(at) <= '9'; }

/* The exponent of a number, from behind its letter E or D. Without digits there it is no exponent and *end stays. */
static int16_t crt_read_exponent(uint32_t at, uint32_t *end)
{
  enum { TEN = 10, LARGE = 1638, TOO_LARGE = 16383 };
  bool negative = *crt_letter(at) == '-';
  int16_t exponent = 0;
  if (negative || *crt_letter(at) == '+') at++;
  if (!crt_is_digit(at)) return 0;
  for (; crt_is_digit(at); at++) exponent = exponent > LARGE ? TOO_LARGE : (int16_t)(exponent * TEN + *crt_letter(at) - '0');
  *end = at;
  return (int16_t)(negative ? -exponent : exponent);
}

/* Read a number: white space, a sign, digits with a decimal point, an exponent. False when the text does not begin with one. */
static bool crt_read_number(uint32_t text, struct CrtNumberText *number)
{
  uint32_t at = text;
  *number = (struct CrtNumberText){.end = text};
  while (*crt_letter(at) == ' ' || *crt_letter(at) == '\t' || *crt_letter(at) == '\n' || *crt_letter(at) == '\r') at++;
  if (*crt_letter(at) == '-') number->sign = FP80_SIGN;
  if (*crt_letter(at) == '-' || *crt_letter(at) == '+') at++;
  if (!crt_is_digit(at) && !(*crt_letter(at) == '.' && crt_is_digit(at + 1))) return false;

  while (*crt_letter(at) == '0') at++;
  for (; crt_is_digit(at); at++) {
    if (number->count < CRT_KEPT_DIGITS) number->digits[number->count++] = (uint8_t)(*crt_letter(at) - '0');
    else number->power++;
  }
  if (*crt_letter(at) == '.') {
    at++;
    if (number->count == 0)
      for (; *crt_letter(at) == '0'; at++) number->power--;
    for (; crt_is_digit(at); at++) {
      if (number->count == CRT_KEPT_DIGITS) continue;
      number->digits[number->count++] = (uint8_t)(*crt_letter(at) - '0');
      number->power--;
    }
  }
  number->end = at;
  uint8_t letter = *crt_letter(at) | TO_SMALL_LETTER;
  if (letter == 'e' || letter == 'd') number->power = (int16_t)(number->power + crt_read_exponent(at + 1, &number->end));
  return true;
}

/* Round 25 digits to 24, or drop the zeros at the end. */
static void crt_shorten_digits(struct CrtNumberText *number)
{
  enum { HALF = 5 };
  bool full = number->count == CRT_KEPT_DIGITS;
  if (!full && number->power == 0) return;
  if (full) {
    number->count--;
    number->power++;
    if (number->digits[number->count] >= HALF) {
      number->digits[number->count - 1]++; /* 10 is no problem */
      return;
    }
  }
  while (number->digits[number->count - 1] == 0) {
    number->count--;
    number->power++;
  }
}

/* Read a number as an 80-bit one. Returns a sum of CrtTextFault. */
static uint16_t crt_read_extended(uint32_t text, struct CrtNumber *result, uint32_t *end, bool without_fpu)
{
  enum { TOO_LARGE_POWER = 5200 };
  struct CrtNumberText number;
  *result = (struct CrtNumber){.exponent = 0};
  bool is_number = crt_read_number(text, &number);
  *end = number.end;
  if (!is_number) return CRT_TEXT_NO_NUMBER;
  if (number.count == 0) return 0; /* there is no -0 */
  crt_shorten_digits(&number);
  const struct CrtNumber infinite = {.digits = {0, 0, 0, CRT_TOP_BIT}, .exponent = number.sign | FP80_EXPONENT_MASK};
  if (number.power <= -TOO_LARGE_POWER) return CRT_TEXT_TOO_SMALL;
  if (number.power >= TOO_LARGE_POWER) {
    *result = infinite;
    return CRT_TEXT_TOO_LARGE;
  }
  struct CrtLongNumber value = crt_long_times_power_of_ten(crt_number_of_digits(number.digits, number.count), number.power, without_fpu);
  bool round_up = value.digits[0] > CRT_TOP_BIT || (value.digits[0] == CRT_TOP_BIT && (value.digits[1] & 1) != 0);
  if (round_up && crt_words_increment(value.digits + 1, CRT_DIGIT_WORDS)) {
    value.digits[CRT_LONG_WORDS - 1] = CRT_TOP_BIT;
    value.exponent++;
  }
  if (value.exponent >= FP80_EXPONENT_MASK) {
    *result = infinite;
    return CRT_TEXT_TOO_LARGE;
  }
  if (value.exponent == 0 && crt_words_are_zero(value.digits + 1, CRT_DIGIT_WORDS)) return CRT_TEXT_TOO_SMALL;
  memcpy(result->digits, value.digits + 1, sizeof result->digits);
  result->exponent = value.exponent | number.sign;
  return 0;
}

/* crt_strgtold12: the 80-bit number that a text begins with.
 * Tag: 34:0x3004 FUN_1108_3004, NEAR PASCAL (far number: out, far pointer to the end: out, far text, whether to do without the x87); AX = a sum of
 * CrtTextFault. */
DECOMP(34, 0x3004, crt_strgtold12, NEAR_PASCAL)
uint16_t crt_strgtold12(uint32_t number, uint32_t end, uint32_t text, uint16_t without_fpu)
{
  struct CrtNumber result;
  uint32_t behind;
  uint16_t faults = crt_read_extended(text, &result, &behind, without_fpu != 0);
  memcpy(LIN(number), &result, sizeof result);
  *FAR_AT(uint32_ua, end) = behind;
  return faults;
}

/* Read a number as a double. */
static uint16_t crt_read_double(uint32_t text, uint8_t *number, uint32_t *end, bool without_fpu)
{
  enum { MASK_RANGE = 24 /* overflow and underflow */ };
  struct CrtNumber extended;
  uint16_t faults = crt_read_extended(text, &extended, end, without_fpu), control_word = fp80_get_cw();
  fp80_clear_exceptions();
  fp80_set_cw(control_word | MASK_RANGE);
  crt_store_double(number, crt_load_extended((const uint8_t *)&extended));
  uint16_t raised = fp80_exceptions();
  fp80_clear_exceptions();
  fp80_set_cw(control_word);
  if (faults != 0) return faults;
  if (raised & FP80_EXC_OE) return CRT_TEXT_TOO_LARGE;
  return raised & FP80_EXC_UE ? CRT_TEXT_TOO_SMALL : 0;
}

/* crt_atodbl: the double that a text begins with.
 * Tag: 34:0x2f9c FUN_1108_2f9c, NEAR PASCAL (far double: out, far pointer to the end: out, far text, whether to do without the x87); AX = a sum of
 * CrtTextFault. */
DECOMP(34, 0x2f9c, crt_atodbl, NEAR_PASCAL)
uint16_t crt_atodbl(uint32_t number, uint32_t end, uint32_t text, uint16_t without_fpu)
{
  uint32_t behind;
  uint16_t faults = crt_read_double(text, FAR_AT(uint8_t, number), &behind, without_fpu != 0);
  *FAR_AT(uint32_ua, end) = behind;
  return faults;
}

/* crt_fltin: the double that a near text begins with, as a record: what was wrong, the letters used, and at 8 the double.
 * Tag: 34:0x2c8a FUN_1108_2c8a, FAR CDECL (near text; the length and two words more that the callers push are not read); AX = near record. */
DECOMP(34, 0x2c8a, crt_fltin, FAR_CDECL)
uint16_t crt_fltin(uint16_t text)
{
  enum { RECORD_AT = 9458, NO_NUMBER = 512, TOO_LARGE = 1, TOO_SMALL = 256 };
  uint32_t end;
  uint16_t faults = crt_read_double(MK_FP(MEM_SEL_DGROUP, text), g_crt_float_text_number, &end, false), flags = 0;
  if (faults & CRT_TEXT_NO_NUMBER) flags |= NO_NUMBER;
  if (faults & CRT_TEXT_TOO_LARGE) flags |= TOO_LARGE;
  if (faults & CRT_TEXT_TOO_SMALL) flags |= TOO_SMALL;
  g_crt_float_text_used = (uint16_t)(FP_OFF(end) - text);
  g_crt_float_text_flags = flags;
  return RECORD_AT;
}
