/* Decompiled code segment 34 (NE segment 34, selector 0x0110): the C runtime library of the compiler, not game logic. Names are those of the library with
 * the prefix crt_. First come the DOS errors, directory and disk functions, 32-bit arithmetic, the entries of the math functions, the set-up of argv and
 * environ, the error exits and the stack check; then the start and the end of the program (crt_start, crt_exit), the DOS file functions, _setjmp and
 * longjmp, and the string and memory functions of the near data segment.
 *
 * Every DOS call of the original tests a word of its own code segment (34:0x0010, the Windows flags, filled in by the loader): in protected mode it
 * calls KERNEL.DOS3Call, otherwise it runs INT 21h. This Windows is always in protected mode, so only the first way is here. */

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

/* Bits of the processor's flags. */
enum { FLAG_CARRY = 1, FLAG_PARITY = 4, FLAG_ADJUST = 16, FLAG_ZERO = 64, FLAG_SIGN = 128, FLAG_OVERFLOW = 2048 };
/* Runtime error numbers (the R6000 series) that end the program, and the C error number for a bad argument. */
enum { RUNTIME_STACK_OVERFLOW = 0, RUNTIME_NO_FLOATING_POINT = 2, RUNTIME_DIVIDE_BY_ZERO = 3, RUNTIME_NO_ARGUMENT_SPACE = 8, RUNTIME_NO_ENVIRONMENT_SPACE = 9 };
enum { CRT_EINVAL = 22, CRT_FAILED = 0xffff };

/* The flags after "a - b" on 8 or 16 bits (SUB and CMP); sign is the top bit of the width. */
static uint16_t crt_flags_of_subtraction(uint16_t a, uint16_t b, uint16_t sign)
{
  uint16_t difference = (uint16_t)((a - b) & (2 * sign - 1)), flags = 0;
  if (a < b) flags |= FLAG_CARRY;
  if (__builtin_popcount(difference & 0xff) % 2 == 0) flags |= FLAG_PARITY;
  if ((a ^ b ^ difference) & FLAG_ADJUST) flags |= FLAG_ADJUST;
  if (difference == 0) flags |= FLAG_ZERO;
  if (difference & sign) flags |= FLAG_SIGN;
  if ((a ^ b) & (a ^ difference) & sign) flags |= FLAG_OVERFLOW;
  return flags;
}

/* ---- DOS error codes ------------------------------------------------------------------------------------------------------------------------ */

/* crt_dosmaperr: remember the DOS error code in AL and set errno to the C error number for it. A value in AH is the C error number itself.
 * Tag: 34:0x1173 FUN_1108_1173, near, register argument AX; AX = errno; BX is left at the table when that was used. */
DECOMP(34, 0x1173, crt_dosmaperr, NEAR_REGISTER)
void crt_dosmaperr(Regs16 *r)
{
  enum { TABLE_AT = 6774 /* DS:0x1a76 */, LAST_IN_TABLE = 19, SHARING_VIOLATION = 32, AFTER_LOCK_VIOLATION = 34, ACCESS_DENIED = 5, BYTE_SIGN = 128 };
  uint8_t dos_error = (uint8_t)r->ax, error = (uint8_t)(r->ax >> 8);
  g_crt_dos_error = dos_error;
  if (error != 0) {
    r->flags = crt_flags_of_subtraction(error, 0, BYTE_SIGN);
  } else {
    uint8_t row = dos_error, compared_with = LAST_IN_TABLE;
    if (dos_error >= AFTER_LOCK_VIOLATION) {
      compared_with = AFTER_LOCK_VIOLATION;
      row = LAST_IN_TABLE;
    } else if (dos_error >= SHARING_VIOLATION) {
      compared_with = SHARING_VIOLATION;
      row = ACCESS_DENIED;
    } else if (dos_error > LAST_IN_TABLE) {
      row = LAST_IN_TABLE;
    }
    r->flags = crt_flags_of_subtraction(dos_error, compared_with, BYTE_SIGN);
    r->bx = TABLE_AT;
    error = g_crt_errno_of_dos_error[row];
  }
  r->ax = (uint16_t)(int8_t)error;
  g_crt_errno = r->ax;
}

/* crt_dosmaperr_far: crt_dosmaperr for a DOS error code in AL, whatever AH holds. Nothing in the game calls it.
 * Tag: 34:0x116d RANGE_34_116d, far, register argument AL; AX = errno. */
DECOMP(34, 0x116d, crt_dosmaperr_far, REGISTER)
void crt_dosmaperr_far(Regs16 *r)
{
  /* lint: leaf-frame-ok the callee is C with register arguments */
  r->ax &= 0xff;
  crt_dosmaperr(r);
}

/* Set errno for a DOS error code. */
static void crt_set_dos_error(uint16_t dos_error)
{
  Regs16 r = {.ax = dos_error};
  crt_dosmaperr(&r);
}

/* The three exits below are the shared ends of the file functions: those jump here with the carry flag and AX of their DOS call and with their own
 * frame still open. An exit closes that frame (the caller's DS below BP, its BP plus 1 at BP) and returns for them. */
static void crt_close_frame(Regs16 *r)
{
  enum { WORD_SIGN = 32768, FRAME_AND_RETURN = 6 };
  uint16_t frame = r->bp, pushed_bp = *FAR_REC(uint16_ua, r->ss, frame);
  r->ds = *FAR_REC(uint16_ua, r->ss, frame - 2);
  r->bp = (uint16_t)(pushed_bp - 1);
  r->sp = (uint16_t)(frame + FRAME_AND_RETURN);
  r->flags = (uint16_t)((crt_flags_of_subtraction(pushed_bp, 1, WORD_SIGN) & ~FLAG_CARRY) | (frame < 2 ? FLAG_CARRY : 0));
}

/* crt_dosret0: the exit of a file function that returns 0, or -1 with errno set.
 * Tag: 34:0x113c FUN_1108_113c, jumped to (register arguments: the carry flag, AX, BP); AX = result (DX too when it is -1). */
DECOMP(34, 0x113c, crt_dosret0, REGISTER)
void crt_dosret0(Regs16 *r)
{
  /* lint: leaf-frame-ok the callee is C with register arguments */
  if (r->flags & FLAG_CARRY) {
    crt_dosmaperr(r);
    r->ax = r->dx = CRT_FAILED;
  } else {
    r->ax = 0;
  }
  crt_close_frame(r);
}

/* crt_dosretax: the exit of a file function that returns what DOS gave in AX (and DX), or -1 with errno set.
 * Tag: 34:0x115b FUN_1108_115b, jumped to (register arguments: the carry flag, AX, BP); DX:AX = result. */
DECOMP(34, 0x115b, crt_dosretax, REGISTER)
void crt_dosretax(Regs16 *r)
{
  /* lint: leaf-frame-ok the callee is C with register arguments */
  if (r->flags & FLAG_CARRY) {
    crt_dosmaperr(r);
    r->ax = r->dx = CRT_FAILED;
  }
  crt_close_frame(r);
}

/* crt_dosreturn: the exit of a function of the _dos_ family: 0, or the DOS error code, with errno set.
 * Tag: 34:0x1149 FUN_1108_1149, jumped to (register arguments: the carry flag, AX, BP); AX = result. */
DECOMP(34, 0x1149, crt_dosreturn, REGISTER)
void crt_dosreturn(Regs16 *r)
{
  /* lint: leaf-frame-ok the callee is C with register arguments */
  uint16_t dos_error = 0;
  if (r->flags & FLAG_CARRY) {
    dos_error = r->ax & 0xff;
    crt_dosmaperr(r);
  }
  r->ax = dos_error;
  crt_close_frame(r);
}

/* ---- Files and disks ------------------------------------------------------------------------------------------------------------------------- */

/* The DOS functions of this file, in AH. */
enum { DOS_SET_TRANSFER_AREA = 26, DOS_GET_TRANSFER_AREA = 47, DOS_GET_DISK_SPACE = 54, DOS_FIND_FIRST = 78, DOS_FIND_NEXT = 79 };

/* One step of a directory search, with the caller's buffer as the disk transfer area of DOS for as long as it takes; also the body of
 * 34:0x0946 (find next: no path, no attributes). The result is 0 or the DOS error code. */
static uint16_t crt_dos_find(uint8_t function, uint16_t path, uint16_t attributes, uint16_t found)
{
  KDosRegs search = {.ds = MEM_SEL_DGROUP}, area = {.ax = DOS_GET_TRANSFER_AREA << 8, .ds = MEM_SEL_DGROUP};
  DOS3Call(&area);
  KDosRegs restore = {.ax = DOS_SET_TRANSFER_AREA << 8, .dx = area.bx, .ds = area.es};
  area.ax = DOS_SET_TRANSFER_AREA << 8;
  area.dx = found;
  DOS3Call(&area);
  search.ax = (uint16_t)(function << 8 | function);
  search.dx = function == DOS_FIND_FIRST ? path : found;
  search.cx = attributes;
  DOS3Call(&search);
  DOS3Call(&restore);
  if ((search.flags & FLAG_CARRY) == 0) return 0;
  crt_set_dos_error(search.ax);
  return search.ax & 0xff;
}

/* crt_dos_findfirst: the first directory entry that fits a path with wildcards (_dos_findfirst).
 * Tag: 34:0x0958 FUN_1108_0958, FAR CDECL (path: near, attributes, found: near pointer to 43 bytes); AX = 0 or the DOS error code. */
DECOMP(34, 0x0958, crt_dos_findfirst, FAR_CDECL)
uint16_t crt_dos_findfirst(uint16_t path, uint16_t attributes, uint16_t found)
{
  return crt_dos_find(DOS_FIND_FIRST, path, attributes, found);
}

#pragma pack(push, 1)
struct CrtDiskFree {
  uint16_ua clusters, free_clusters, sectors_in_cluster, bytes_in_sector;
};
#pragma pack(pop)
STATIC_SIZE(struct CrtDiskFree, 8);

/* crt_dos_getdiskfree: the size of a disk and the room on it (_dos_getdiskfree). An unknown drive sets errno but not the DOS error code.
 * Tag: 34:0x09d2 FUN_1108_09d2, FAR CDECL (drive: 0 the current one, 1 = A, space: near, out); AX = 0, or -1. */
DECOMP(34, 0x09d2, crt_dos_getdiskfree, FAR_CDECL)
uint16_t crt_dos_getdiskfree(uint16_t drive, uint16_t space)
{
  /* lint: leaf-frame-ok the call has register arguments only */
  KDosRegs r = {.ax = DOS_GET_DISK_SPACE << 8, .dx = drive & 0xff, .ds = MEM_SEL_DGROUP};
  DOS3Call(&r);
  if (r.ax == CRT_FAILED) {
    g_crt_errno = CRT_EINVAL;
    return CRT_FAILED;
  }
  struct CrtDiskFree *disk = &NEAR_AT(struct CrtDiskFree, space);
  disk->sectors_in_cluster = r.ax;
  disk->free_clusters = r.bx;
  disk->bytes_in_sector = r.cx;
  disk->clusters = r.dx;
  return 0;
}

/* ---- 32-bit arithmetic ---------------------------------------------------------------------------------------------------------------------- */

/* The compiler calls these for the operators on 32-bit numbers; the C of the other segments has the operators themselves. The callee takes the
 * arguments off the stack and the left operand is the one pushed last. A zero divisor is a divide error, as in the original. */

static uint32_t crt_unsigned_quotient(uint32_t number, uint32_t divisor)
{
  if (divisor == 0) (void)idiv32((int32_t)number, 0); /* reports the divide error and stops */
  return number / divisor;
}
static uint32_t crt_magnitude(int32_t number) { return number < 0 ? 0 - (uint32_t)number : (uint32_t)number; }

/* crt_aFldiv: number / divisor, signed, rounded towards 0. The most negative number divided by -1 stays as it is.
 * Tag: 34:0x0a1c FUN_1108_0a1c, FAR PASCAL (divisor, number); DX:AX = quotient. */
DECOMP(34, 0x0a1c, crt_aFldiv, FAR_PASCAL)
int32_t crt_aFldiv(int32_t divisor, int32_t number)
{
  uint32_t quotient = crt_unsigned_quotient(crt_magnitude(number), crt_magnitude(divisor));
  return (int32_t)((number < 0) != (divisor < 0) ? 0 - quotient : quotient);
}

/* crt_aFlmul: the low 32 bits of a product, signed or not.
 * Tag: 34:0x0ab6 FUN_1108_0ab6, FAR PASCAL (factor, number); DX:AX = product. */
DECOMP(34, 0x0ab6, crt_aFlmul, FAR_PASCAL)
int32_t crt_aFlmul(int32_t factor, int32_t number) { return mul32(number, factor); }

/* crt_aFlrem: the rest of number / divisor, with the sign of the number.
 * Tag: 34:0x0ae8 FUN_1108_0ae8, FAR PASCAL (divisor, number); DX:AX = rest. */
DECOMP(34, 0x0ae8, crt_aFlrem, FAR_PASCAL)
int32_t crt_aFlrem(int32_t divisor, int32_t number)
{
  uint32_t amount = crt_magnitude(number), step = crt_magnitude(divisor);
  uint32_t rest = amount - crt_unsigned_quotient(amount, step) * step;
  return (int32_t)(number < 0 ? 0 - rest : rest);
}

/* crt_aFuldiv: number / divisor, unsigned.
 * Tag: 34:0x0b88 FUN_1108_0b88, FAR PASCAL (divisor, number); DX:AX = quotient. */
DECOMP(34, 0x0b88, crt_aFuldiv, FAR_PASCAL)
uint32_t crt_aFuldiv(uint32_t divisor, uint32_t number) { return crt_unsigned_quotient(number, divisor); }

/* crt_aFulrem: the rest of number / divisor, unsigned.
 * Tag: 34:0x0be8 FUN_1108_0be8, FAR PASCAL (divisor, number); DX:AX = rest. */
DECOMP(34, 0x0be8, crt_aFulrem, FAR_PASCAL)
uint32_t crt_aFulrem(uint32_t divisor, uint32_t number) { return number - crt_unsigned_quotient(number, divisor) * divisor; }

/* ---- Text and memory ------------------------------------------------------------------------------------------------------------------------- */

static uint8_t crt_lower_case(uint8_t letter) { return letter >= 'A' && letter <= 'Z' ? (uint8_t)(letter + 'a' - 'A') : letter; }

/* crt_far_stricmp: compare two texts without regard to the case of A to Z (_fstricmp).
 * Tag: 34:0x0c52 FUN_1108_0c52, FAR CDECL (first, second: far pointers); AX = -1, 0 or 1. The offsets wrap within their segments. */
DECOMP(34, 0x0c52, crt_far_stricmp, FAR_CDECL)
int16_t crt_far_stricmp(uint32_t first, uint32_t second)
{
  for (uint16_t at = 0;; at++) {
    uint8_t a = crt_lower_case(*FAR_REC(uint8_t, FP_SEG(first), FP_OFF(first) + at));
    uint8_t b = crt_lower_case(*FAR_REC(uint8_t, FP_SEG(second), FP_OFF(second) + at));
    if (a != b) return a < b ? -1 : 1;
    if (a == 0) return 0;
  }
}

/* The place of a far pointer in its huge block: the selectors of a block are MEM_AHINCR apart and each covers 64 KB. */
static uint32_t crt_huge_place(uint32_t pointer) { return (uint32_t)(FP_SEG(pointer) / MEM_AHINCR) << 16 | FP_OFF(pointer); }

/* crt_far_memmove: copy bytes between far pointers; the two places may overlap and may cross 64 KB (_fmemmove).
 * Tag: 34:0x0c98 FUN_1108_0c98, FAR CDECL (target, source: far pointers, length); DX:AX = target.
 * It copies from the end only when the target begins inside the source (34:0x1202 measures the distance). */
DECOMP(34, 0x0c98, crt_far_memmove, FAR_CDECL)
uint32_t crt_far_memmove(uint32_t target, uint32_t source, uint16_t length)
{
  int32_t ahead = (int32_t)(crt_huge_place(target) - crt_huge_place(source));
  bool from_the_end = ahead >= 0 && ahead < length;
  for (uint16_t done = 0; done < length; done++) {
    uint16_t at = from_the_end ? (uint16_t)(length - 1 - done) : done;
    *FAR_AT(uint8_t, HUGE_ADD(target, at)) = *FAR_AT(uint8_t, HUGE_ADD(source, at));
  }
  return target;
}

/* ---- Math functions -------------------------------------------------------------------------------------------------------------------------- */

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
  uint8_t skip_store = g_fp_skip_operand_store_maybe;
  memcpy(&operand, halves, sizeof operand);
  g_fp_skip_operand_store_maybe = 1; /* this entry never keeps the operand */
  (void)crt_sqrt_34_0d68(fp80_from_f64(operand));
  g_fp_skip_operand_store_maybe = skip_store;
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

/* ---- Error exits ---------------------------------------------------------------------------------------------------------------------------- */

/* crt_FF_MSGBANNER: write the line "run-time error" to the error output, if the program has one (a Windows program has none).
 * Tag: 34:0x0e64 FUN_1108_0e64, FAR CDECL (). */
DECOMP(34, 0x0e64, crt_FF_MSGBANNER, FAR_CDECL)
void crt_FF_MSGBANNER(void)
{
  enum { EMPTY_LINE = 252, BANNER = 255 };
  const uint16_t empty_line = EMPTY_LINE, banner = BANNER;
  FRAME_ENTER(2);
  rt_call_far(FN_crt_write_runtime_message, FAR_PASCAL, &empty_line, 1);
  rt_call_far(FN_crt_write_runtime_message, FAR_PASCAL, &banner, 1);
  FRAME_LEAVE();
}

/* End the program with the message of a runtime error in a system box. The text of the box begins after the error number and is cut at the end of
 * its first line, in the message itself. */
static void crt_end_with_error(uint16_t error)
{
  enum { AFTER_NUMBER = 9 /* "R6000", line end, "- " */, AFTER_MATH_NUMBER = 15 /* "M6101: MATH", line end, "- " */, LONGEST_LINE = 34 };
  CALL(crt_FF_MSGBANNER);
  rt_call_far(FN_crt_write_runtime_message, FAR_PASCAL, &error, 1);
  uint16_t text = (uint16_t)rt_call_far(FN_crt_find_runtime_message, FAR_PASCAL, &error, 1);
  if (text != 0) {
    text = (uint16_t)(text + (NEAR_AT(uint8_t, text) == 'M' ? AFTER_MATH_NUMBER : AFTER_NUMBER));
    uint16_t length = 0;
    while (length < LONGEST_LINE - 1 && NEAR_AT(uint8_t, text + length) != '\r') length++;
    NEAR_AT(uint8_t, text + length) = 0;
  }
  FatalAppExit(0, MK_FP(MEM_SEL_DGROUP, text));
  FatalExit(0xff);
}

/* crt_amsg_exit: end the program with the message of runtime error AX.
 * Tag: 34:0x10f9 FUN_1108_10f9, jumped to, register argument AX; it does not return. */
DECOMP(34, 0x10f9, crt_amsg_exit, REGISTER)
void crt_amsg_exit(Regs16 *r) { crt_end_with_error(r->ax); }

/* crt_divide_error: the handler of interrupt 0, which the start-up code installs: "integer divide by 0".
 * Tag: 34:0x10f4 RANGE_34_10f4, entered by the interrupt, runs on into 34:0x10f9; it does not return. */
DECOMP(34, 0x10f4, crt_divide_error, FAR_CDECL)
void crt_divide_error(void) { crt_end_with_error(RUNTIME_DIVIDE_BY_ZERO); }

/* crt_fptrap: stands in the tables of the floating point functions that a program does not use: "floating-point support not loaded".
 * Tag: 34:0x0e88 FUN_1108_0e88, FAR CDECL (); it does not return. */
DECOMP(34, 0x0e88, crt_fptrap, FAR_CDECL)
void crt_fptrap(void) { crt_end_with_error(RUNTIME_NO_FLOATING_POINT); }

/* ---- The stack ------------------------------------------------------------------------------------------------------------------------------ */

/* Lower SP by AX bytes, made even, and keep the lowest value ever given. False when the stack has no room for that. */
static bool crt_take_stack(Regs16 *r)
{
  enum { WORD_SIGN = 32768 };
  uint16_t bytes = (uint16_t)(r->ax + 1) & (uint16_t)~1, lowered = (uint16_t)(r->sp - bytes);
  if (bytes >= r->sp || g_stack_lowest_allowed > lowered) return false;
  r->flags = crt_flags_of_subtraction(g_stack_lowest_used, lowered, WORD_SIGN);
  if (g_stack_lowest_used > lowered) g_stack_lowest_used = lowered;
  r->ax = r->sp = lowered;
  return true;
}

/* crt_aNchkstk: make room for AX bytes of locals on the stack, or end the program with "stack overflow". Nothing in the game calls it.
 * Tag: 34:0x0e8e RANGE_34_0e8e, near, register argument AX; SP is lowered, AX = SP, BX = the return address. */
DECOMP(34, 0x0e8e, crt_aNchkstk, NEAR_REGISTER)
void crt_aNchkstk(Regs16 *r)
{
  uint16_t back = *FAR_REC(uint16_ua, r->ss, r->sp);
  r->sp = (uint16_t)(r->sp + sizeof back);
  if (!crt_take_stack(r)) {
    crt_end_with_error(RUNTIME_STACK_OVERFLOW);
    return;
  }
  r->bx = back;
}

/* crt_aFchkstk: the same for a far call; here the program can have a handler of its own for the overflow (the game sets none).
 * Tag: 34:0x0eae FUN_1108_0eae, far, register argument AX; SP is lowered, AX = SP, DX:BX = the return address. */
DECOMP(34, 0x0eae, crt_aFchkstk, REGISTER)
void crt_aFchkstk(Regs16 *r)
{
  /* lint: leaf-frame-ok the original has no frame and jumps to the handler */
  uint32_t back = *FAR_REC(uint32_ua, r->ss, r->sp);
  r->sp = (uint16_t)(r->sp + sizeof back);
  if (!crt_take_stack(r)) {
    if (FP_OFF(g_crt_stack_overflow_handler) != 0xffff) rt_call_far(g_crt_stack_overflow_handler, FAR_CDECL, NULL, 0);
    else crt_end_with_error(RUNTIME_STACK_OVERFLOW);
    return;
  }
  r->bx = FP_OFF(back);
  r->dx = FP_SEG(back);
}

/* crt_stackavail: how many bytes of the stack are still free.
 * Tag: 34:0x119a FUN_1108_119a, FAR CDECL (); AX = bytes, counted from SP after the return. */
DECOMP(34, 0x119a, crt_stackavail, FAR_CDECL)
uint16_t crt_stackavail(void)
{
  enum { RETURN_ADDRESS = 4 };
  uint16_t stack = (uint16_t)(rt_sp + RETURN_ADDRESS);
  return g_crt_stack_end >= stack ? 0 : (uint16_t)(stack - g_crt_stack_end);
}

/* ---- Start-up ------------------------------------------------------------------------------------------------------------------------------- */

/* Memory of the near heap for the start-up code, or the end of the program with a runtime error (34:0x1e58). Under the tests, where FatalExit comes
 * back, the result is then 0 and the caller stops too. */
static uint16_t crt_allocate_or_exit(uint16_t bytes, uint16_t error)
{
  enum { START_UP_STEP = 4096 };
  uint16_t step = g_crt_heap_step;
  g_crt_heap_step = START_UP_STEP;
  uint16_t block = CALL16(crt_near_malloc, bytes);
  g_crt_heap_step = step;
  if (block == 0) crt_end_with_error(error);
  return block;
}

/* crt_main: start the game's WinMain with what Windows gave the program. The start-up code passes argc, argv and environ, which are not used.
 * Tag: 34:0x0e38 FUN_1108_0e38, FAR CDECL (); AX = the exit code. */
DECOMP(34, 0x0e38, crt_main, FAR_CDECL)
uint16_t crt_main(void)
{
  uint32_t command_line = g_crt_command_line;
  const uint16_t words[] = {g_crt_instance, g_crt_previous_instance, FP_SEG(command_line), FP_OFF(command_line), g_crt_show_command};
  FRAME_ENTER(2);
  uint16_t exit_code = (uint16_t)rt_call_far(FN_WinMain, FAR_PASCAL, words, sizeof words / sizeof words[0]);
  FRAME_LEAVE();
  return exit_code;
}

/* The command line as crt_setargv takes it apart: once to count, once to store. */
struct CrtArguments {
  bool storing;
  uint16_t slot;     /* where the next pointer goes */
  uint16_t text;     /* where the next letter goes */
  uint16_t read_at;  /* offset of the next letter of the command line */
  uint16_t count;    /* arguments found */
  uint16_t letters;  /* letters of all arguments with their terminators */
};

static uint8_t crt_next_letter(struct CrtArguments *a) { return *FAR_REC(uint8_t, g_crt_psp, a->read_at++); }
static bool crt_is_line_end(uint8_t letter) { return letter == '\r' || letter == 0; }
static bool crt_is_blank(uint8_t letter) { return letter == ' ' || letter == '\t'; }

static void crt_put_letters(struct CrtArguments *a, uint8_t letter, uint16_t times)
{
  a->letters = (uint16_t)(a->letters + times);
  for (; a->storing && times != 0; times--) *FAR_REC(uint8_t, rt_ss, a->text++) = letter;
}

/* Backslashes, the first of them read already: two before a quotation mark stand for one, and an odd one left over makes the mark a letter.
 * True when a mark follows that opens or closes a quotation. */
static bool crt_backslashes(struct CrtArguments *a)
{
  uint16_t run = 0;
  uint8_t letter;
  do {
    run++;
    letter = crt_next_letter(a);
  } while (letter == '\\');
  if (letter != '"') {
    crt_put_letters(a, '\\', run);
    a->read_at--;
    return false;
  }
  crt_put_letters(a, '\\', run / 2);
  if (run % 2 == 0) return true;
  crt_put_letters(a, '"', 1);
  return false;
}

/* One argument: up to a blank outside a quotation, or the end of the line. The letter that ends it is left to be read again. */
static void crt_one_argument(struct CrtArguments *a)
{
  bool quoted = false;
  for (;;) {
    uint8_t letter = crt_next_letter(a);
    if (crt_is_line_end(letter) || (!quoted && crt_is_blank(letter))) break;
    if (letter == '"') quoted = !quoted;
    else if (letter == '\\') quoted ^= crt_backslashes(a);
    else crt_put_letters(a, letter, 1);
  }
  a->read_at--;
  crt_put_letters(a, 0, 1);
}

static void crt_take_command_line(struct CrtArguments *a)
{
  for (;;) {
    uint8_t letter = crt_next_letter(a);
    if (crt_is_blank(letter)) continue;
    if (crt_is_line_end(letter)) return;
    a->read_at--;
    a->count++;
    if (a->storing) *FAR_REC(uint16_ua, rt_ss, a->slot) = a->text;
    a->slot = (uint16_t)(a->slot + sizeof(uint16_t));
    crt_one_argument(a);
  }
}

/* crt_setargv: make argc and argv from the command tail of the program segment; argv[0] is the path of the program.
 * Tag: 34:0x0ee2 FUN_1108_0ee2, FAR CDECL (). The pointers and the texts stay on the stack: the original takes its return address off, lowers SP by
 * the size of the block and jumps back. The C writes the block to the same place, but a C caller gets its SP back. */
DECOMP(34, 0x0ee2, crt_setargv, FAR_CDECL)
void crt_setargv(void)
{
  /* lint: leaf-frame-ok the original has no frame */
  enum { PATH_BYTES = 260, COMMAND_TAIL = 129, POINTER = 2 };
  uint16_t stack = (uint16_t)(rt_sp + sizeof(uint32_t));
  g_crt_argument_return = *FAR_REC(uint32_ua, rt_ss, rt_sp);
  uint16_t buffer = crt_allocate_or_exit(PATH_BYTES, RUNTIME_NO_ARGUMENT_SPACE);
  if (buffer == 0) return;
  uint32_t path = MK_FP(MEM_SEL_DGROUP, buffer);
  g_crt_program_path = path;
  uint16_t length = GetModuleFileName(g_crt_instance, path, PATH_BYTES);
  *FAR_AT(uint8_t, path + length) = 0;

  struct CrtArguments counted = {.read_at = COMMAND_TAIL};
  crt_take_command_line(&counted);
  uint16_t count = (uint16_t)(counted.count + 1), pointers = (uint16_t)((count + 1) * POINTER);
  uint16_t bytes = (uint16_t)(counted.letters + 2 + pointers + 1) & (uint16_t)~1;
  uint16_t block = (uint16_t)(stack - bytes);
  g_crt_argument_count = count;
  g_crt_arguments = block;

  *FAR_REC(uint16_ua, rt_ss, block) = FP_OFF(path);
  struct CrtArguments stored = {.storing = true, .slot = (uint16_t)(block + POINTER), .text = (uint16_t)(block + pointers), .read_at = COMMAND_TAIL};
  crt_take_command_line(&stored);
  *FAR_REC(uint16_ua, rt_ss, stored.slot) = 0;
}

/* The length of an environment text with its terminator. */
static uint16_t crt_text_bytes(uint32_t text) { return (uint16_t)(strlen(LIN(text)) + 1); }

/* crt_setenvp: copy the DOS environment to the near heap and make environ, the list of its texts. The text "_C_FILE_INFO=", with which a C program
 * hands its open files to a child, is copied but not listed.
 * Tag: 34:0x1064 FUN_1108_1064, FAR CDECL (). An environment that does not begin at offset 0 counts as none. */
DECOMP(34, 0x1064, crt_setenvp, FAR_CDECL)
void crt_setenvp(void)
{
  /* lint: leaf-frame-ok no stack address leaves the function */
  enum { FILE_INFO_COMPARED = 12 };
  uint32_t environment = GetDOSEnvironment();
  uint16_t count = 0, bytes = 0;
  if (environment != 0 && FP_OFF(environment) == 0 && *FAR_AT(uint8_t, environment) != 0) {
    do {
      bytes = (uint16_t)(bytes + crt_text_bytes(environment + bytes));
      count++;
    } while (*FAR_AT(uint8_t, environment + bytes) != 0);
    bytes++;
  }
  uint16_t copy = crt_allocate_or_exit((uint16_t)(bytes + 1) & (uint16_t)~1, RUNTIME_NO_ENVIRONMENT_SPACE);
  if (copy == 0) return;
  uint16_t slot = crt_allocate_or_exit((uint16_t)((count + 1) * sizeof(uint16_t)), RUNTIME_NO_ENVIRONMENT_SPACE);
  if (slot == 0) return;
  g_crt_environment = slot;
  uint32_t text = environment;
  for (; count != 0; count--) {
    uint16_t length = crt_text_bytes(text);
    if (memcmp(FAR_AT(uint8_t, text), g_crt_file_info_name, FILE_INFO_COMPARED) != 0) {
      NEAR_AT(uint16_ua, slot) = copy;
      slot = (uint16_t)(slot + sizeof(uint16_t));
    }
    memcpy(LINN(copy), FAR_AT(uint8_t, text), length);
    copy = (uint16_t)(copy + length);
    text += length;
  }
  NEAR_AT(uint16_ua, slot) = 0;
}

/* ==== 34:0x0000 to 34:0x0957 ============================================================================================================== */

enum { CRT_CARRY = 1, CRT_ERRNO_BAD_FILE = 9 };
enum CrtSeekOrigin { CRT_FROM_START, CRT_FROM_HERE, CRT_FROM_END };
/* Functions of INT 21h. */
enum CrtDosFunction {
  DOS_SET_VECTOR = 37, DOS_GET_DATE = 42, DOS_GET_VERSION = 48, DOS_GET_VECTOR = 53, DOS_MAKE_DIRECTORY = 57,
  DOS_REMOVE_DIRECTORY = 58, DOS_CHANGE_DIRECTORY = 59, DOS_DELETE_FILE = 65, DOS_SEEK = 66, DOS_FILE_ATTRIBUTES = 67, DOS_END_PROGRAM = 76,
  DOS_RENAME = 86
};
/* Operations of WIN87EM.__fpMath. */
enum CrtFpOperation { FP_INSTALL = 0, FP_REMOVE = 2, FP_SET_ERROR_HANDLER = 3 };

/* The buffer of _setjmp. */
#pragma pack(push, 1)
struct CrtJumpBuffer {
  uint16_t bp, di, si, sp;
  uint32_t return_address;
};
#pragma pack(pop)
STATIC_SIZE(struct CrtJumpBuffer, 12);

/* ---- DOS calls and their errors ------------------------------------------------------------------------------------------------------- */

static KDosRegs dos_call(uint8_t function, uint8_t subfunction, uint16_t bx, uint16_t cx, uint16_t dx)
{
  KDosRegs regs = {.ax = (uint16_t)(function << 8 | subfunction), .bx = bx, .cx = cx, .dx = dx, .ds = MEM_SEL_DGROUP, .es = MEM_SEL_DGROUP};
  DOS3Call(&regs);
  return regs;
}
static bool dos_failed(const KDosRegs *regs) { return (regs->flags & CRT_CARRY) != 0; }

/* The end of most file functions: 0, or -1 with errno set. (34:0x113c) */
static uint16_t crt_zero_or_failed(const KDosRegs *regs)
{
  if (!dos_failed(regs)) return 0;
  crt_set_dos_error(regs->ax);
  return CRT_FAILED;
}

/* ---- Start and end of the program ----------------------------------------------------------------------------------------------------- */

/* Call the far functions of a table, the last one first; empty entries are skipped. result is DX:AX, before and after. */
static uint32_t crt_run_initializers(uint16_t first, uint16_t end, uint32_t result)
{
  for (uint16_t at = end; at > first;) {
    at = (uint16_t)(at - sizeof(FARPTR));
    FARPTR function = NEAR_AT(uint32_ua, at);
    result = function == 0 ? MK_FP(result >> 16, 0) : CALL_AT(function);
  }
  return result;
}

/* crt_call_initializers: call the functions of a table of far pointers, the last one first; empty entries are skipped.
 * Tag: 34:0x026a FUN_1108_026a, near, SI = first entry, DI = end of the table; changes AX, DX, DI and what the functions change. */
DECOMP(34, 0x026a, crt_call_initializers, NEAR_REGISTER)
void crt_call_initializers(Regs16 *regs)
{
  enum { ZERO_AND_PARITY = 68 };
  uint32_t result = crt_run_initializers(regs->si, regs->di, MK_FP(regs->dx, regs->ax));
  regs->ax = (uint16_t)result;
  regs->dx = (uint16_t)(result >> 16);
  regs->di = regs->si;
  regs->flags = ZERO_AND_PARITY; /* of the last compare, SI with DI */
}

/* Find the text _C_FILE_INFO= in the environment. Returns the offset behind it, 0 when it is not there.
 * As in the original, a string that ends where it stops being equal hides the string behind it. */
static uint16_t find_file_info(uint16_t environment)
{
  enum { NAME_LENGTH = 13, LONGEST_STRING = 32767 };
  uint16_t at = 0;
  while (*FAR_REC(uint8_t, environment, at) != 0) {
    uint16_t same = 0;
    while (same < NAME_LENGTH && *FAR_REC(uint8_t, environment, at++) == g_crt_file_info_name[same]) same++;
    if (same == NAME_LENGTH) return at;
    uint16_t left = LONGEST_STRING;
    while (left != 0 && *FAR_REC(uint8_t, environment, at++) != 0) left--;
    if (left == 0) return 0;
  }
  return 0;
}
/* Take over the flags of the files that the parent process left open: two letters from A on for each byte. */
static void read_file_info(uint16_t environment)
{
  uint16_t at = find_file_info(environment);
  if (at == 0) return;
  for (uint16_t file = 0;; file++) {
    uint8_t high = *FAR_REC(uint8_t, environment, at++);
    if (high < 'A') return;
    uint8_t low = *FAR_REC(uint8_t, environment, at++);
    if (low < 'A') return;
    g_crt_file_flags[file] = (uint8_t)((high - 'A') << 4 | (uint8_t)(low - 'A'));
  }
}

/* crt_cinit: prepare the library: catch divide errors, start the floating point emulator, read the file flags a parent process passed on, and call
 * the initializers.
 * Tag: 34:0x00c4 FUN_1108_00c4, FAR CDECL (). */
DECOMP(34, 0x00c4, crt_cinit, FAR_CDECL)
void crt_cinit(void)
{
  /* lint: leaf-frame-ok no local has its address taken */
  enum { ENVIRONMENT_IN_PSP = 44, DIVIDE_ERROR_HANDLER = 4340, INITIALIZERS = 7816, INITIALIZERS_END = 7828 };
  KDosRegs old = dos_call(DOS_GET_VECTOR, 0, 0, 0, 0);
  g_crt_divide_vector = MK_FP(old.es, old.bx);
  KDosRegs set = {.ax = DOS_SET_VECTOR << 8, .dx = DIVIDE_ERROR_HANDLER, .ds = SEG_SEL(34)};
  DOS3Call(&set);
  uint16_t environment = *FAR_AT(uint16_ua, MK_FP(g_crt_psp, ENVIRONMENT_IN_PSP));
  if (g_crt_fp_math_segment != 0) {
    KDosRegs fp = {.ax = (uint16_t)g_crt_fp_install_argument, .bx = FP_INSTALL, .dx = (uint16_t)(g_crt_fp_install_argument >> 16),
                   .si = environment, .es = g_crt_psp, .ds = MEM_SEL_DGROUP};
    fpMath(&fp);
    if (dos_failed(&fp)) crt_end_with_error(RUNTIME_NO_FLOATING_POINT);
    fp.ax = (uint16_t)g_crt_fp_error_handler;
    fp.dx = (uint16_t)(g_crt_fp_error_handler >> 16);
    fp.bx = FP_SET_ERROR_HANDLER;
    fpMath(&fp);
  }
  if (environment != 0) read_file_info(environment);
  (void)crt_run_initializers(INITIALIZERS, INITIALIZERS_END, 0); /* the tables before and behind this one are empty */
}

/* crt_restore_vectors: stop the floating point emulator and put the divide error vector back.
 * Tag: 34:0x0241 FUN_1108_0241, near (). */
DECOMP(34, 0x0241, crt_restore_vectors, NEAR_CDECL)
void crt_restore_vectors(void)
{
  /* lint: leaf-frame-ok no local has its address taken */
  if (g_crt_fp_math_segment != 0) {
    KDosRegs fp = {.bx = FP_REMOVE};
    fpMath(&fp);
  }
  KDosRegs set = {.ax = DOS_SET_VECTOR << 8, .dx = FP_OFF(g_crt_divide_vector), .ds = FP_SEG(g_crt_divide_vector)};
  DOS3Call(&set);
}

/* The common end of the four exit functions (34:0x01e0). The two tables of functions that exit and _cexit call first are empty in this program, so
 * there is no difference between exit and _exit, or between _cexit and _c_exit. */
static void crt_clean_up(bool returns)
{
  g_crt_exit_returns = returns;
  crt_restore_vectors();
}

/* crt_exit: end the program with a status.
 * Tag: 34:0x01a3 FUN_1108_01a3, FAR CDECL (status); does not return. */
DECOMP(34, 0x01a3, crt_exit, FAR_CDECL)
void crt_exit(uint16_t status)
{
  crt_clean_up(false);
  (void)dos_call(DOS_END_PROGRAM, (uint8_t)status, 0, 0, 0);
}
/* crt_exit_at_once: _exit, end the program with a status without the functions of atexit.
 * Tag: 34:0x01b1 FUN_1108_01b1, FAR CDECL (status); does not return. */
DECOMP(34, 0x01b1, crt_exit_at_once, FAR_CDECL)
void crt_exit_at_once(uint16_t status)
{
  crt_clean_up(false);
  (void)dos_call(DOS_END_PROGRAM, (uint8_t)status, 0, 0, 0);
}
/* crt_cexit: _cexit, clean up as exit does and return to the caller.
 * Tag: 34:0x01c0 FUN_1108_01c0, FAR CDECL (). */
DECOMP(34, 0x01c0, crt_cexit, FAR_CDECL)
void crt_cexit(void) { crt_clean_up(true); }
/* crt_c_exit: _c_exit, clean up as _exit does and return to the caller.
 * Tag: 34:0x01d1 FUN_1108_01d1, FAR CDECL (). */
DECOMP(34, 0x01d1, crt_c_exit, FAR_CDECL)
void crt_c_exit(void) { crt_clean_up(true); }

/* crt_start: the entry point of the program: register the task with Windows, prepare the library, run WinMain and end with its result.
 * Tag: 34:0x001a entry, no arguments (InitTask gives the registers); does not return. When Windows refuses, the status is 255. */
DECOMP(34, 0x001a, crt_start, FAR_CDECL)
void crt_start(void)
{
  enum { STACK_RESERVE = 256, REFUSED = 255 };
  FRAME_ENTER(0);
  KInitTaskRegs task;
  InitTask(&task);
  if (task.ax != 0) g_crt_psp = task.es;
  if (task.ax == 0 || task.cx > UINT16_MAX - STACK_RESERVE) {
    CALL(crt_exit_at_once, REFUSED);
    FRAME_LEAVE();
    return;
  }
  g_crt_stack_end = (uint16_t)(task.cx + STACK_RESERVE);
  g_crt_previous_instance = task.si;
  g_crt_instance = task.di;
  g_crt_command_line = task.bx;
  g_crt_command_line_segment = task.es;
  g_crt_show_command = task.dx;
  uint16_t windows = (uint16_t)GetVersion();
  g_crt_windows_version = (uint16_t)(windows << 8 | windows >> 8);
  uint16_t dos = dos_call(DOS_GET_VERSION, (uint8_t)g_crt_windows_version, 0, 0, 0).ax;
  g_crt_dos_version_raw = dos;
  g_crt_dos_version = (uint16_t)(dos << 8 | dos >> 8);
  (void)WaitEvent(0);
  if (InitApp(g_crt_instance) == 0) {
    CALL(crt_exit_at_once, REFUSED);
    FRAME_LEAVE();
    return;
  }
  CALL(crt_cinit);
  CALL(crt_setargv);
  rt_sp = g_crt_arguments; /* it leaves the argument list on the stack, below the frame of its caller */
  CALL(crt_setenvp);
  uint16_t status = CALL16(crt_main, g_crt_argument_count, g_crt_arguments, g_crt_environment);
  CALL(crt_exit, status);
  FRAME_LEAVE();
}

/* ---- Files ---------------------------------------------------------------------------------------------------------------------------- */

/* A seek may not lead to a place before the start of the file. True when the place that origin and offset give is there; a seek
 * from the end moves the file to its end and, when it is refused, back. */
static bool seek_is_possible(uint16_t file, int32_t offset, uint16_t origin, KDosRegs *result)
{
  if (origin == CRT_FROM_START) return false;
  KDosRegs here = dos_call(DOS_SEEK, CRT_FROM_HERE, file, 0, 0);
  if (dos_failed(&here)) {
    *result = here;
    return false;
  }
  KDosRegs base = here;
  bool from_end = (origin & CRT_FROM_END) != 0;
  if (from_end) base = dos_call(DOS_SEEK, CRT_FROM_END, file, 0, 0);
  if (add32((int32_t)MK_FP(base.dx, base.ax), offset) >= 0) return true;
  if (from_end) (void)dos_call(DOS_SEEK, CRT_FROM_START, file, here.dx, here.ax);
  return false;
}

/* crt_lseek: move the position of a file.
 * Tag: 34:0x027e FUN_1108_027e, FAR CDECL (file, offset: 32 bits, origin: 0 start, 1 here, 2 end); DX:AX = the new position, -1 when it fails. */
DECOMP(34, 0x027e, crt_lseek, FAR_CDECL)
int32_t crt_lseek(uint16_t file, int32_t offset, uint16_t origin)
{
  enum { LAST_STANDARD_FILE = 2, BAD_FILE = CRT_ERRNO_BAD_FILE << 8, BAD_ARGUMENT = 22 << 8, AT_END_OF_FILE = 2 };
  KDosRegs result = {.ax = BAD_ARGUMENT, .flags = CRT_CARRY};
  if (file >= g_crt_file_count && g_crt_quickwin != 0 && file <= LAST_STANDARD_FILE) {
    result.ax = BAD_FILE;
  } else if (g_crt_check_seek == 0 || offset >= 0 || seek_is_possible(file, offset, origin, &result)) {
    result = dos_call(DOS_SEEK, (uint8_t)origin, file, (uint16_t)((uint32_t)offset >> 16), (uint16_t)offset);
    if (!dos_failed(&result)) {
      g_crt_file_flags[file] &= (uint8_t)~AT_END_OF_FILE;
      return (int32_t)MK_FP(result.dx, result.ax);
    }
  }
  crt_set_dos_error(result.ax);
  return -1;
}

/* crt_tell: the position of a file.
 * Tag: 34:0x039a FUN_1108_039a, FAR CDECL (file); DX:AX = the position, -1 when it fails. */
DECOMP(34, 0x039a, crt_tell, FAR_CDECL)
int32_t crt_tell(uint16_t file) { return (int32_t)CALL(crt_lseek, file, ARG32(0), CRT_FROM_HERE); }

/* crt_filelength: the length of a file; its position stays.
 * Tag: 34:0x03b6 FUN_1108_03b6, FAR CDECL (file); DX:AX = the length, -1 when it fails. */
DECOMP(34, 0x03b6, crt_filelength, FAR_CDECL)
int32_t crt_filelength(int16_t file)
{
  int16_t limit = (int16_t)(g_crt_quickwin != 0 ? g_crt_quickwin_file_count : g_crt_file_count);
  if (file < 0 || limit <= file) {
    g_crt_errno = CRT_ERRNO_BAD_FILE;
    return -1;
  }
  int32_t here = (int32_t)CALL(crt_lseek, (uint16_t)file, ARG32(0), CRT_FROM_HERE);
  if (here == -1) return -1;
  int32_t length = (int32_t)CALL(crt_lseek, (uint16_t)file, ARG32(0), CRT_FROM_END);
  if (length != here) CALL(crt_lseek, (uint16_t)file, ARG32(here), CRT_FROM_START);
  return length;
}

/* crt_access: test whether a file is there and, when bit 1 of the mode is set, whether it may be written.
 * Tag: 34:0x084e FUN_1108_084e, FAR CDECL (path: near pointer, mode); AX = 0, or -1 when it is not. */
DECOMP(34, 0x084e, crt_access, FAR_CDECL)
uint16_t crt_access(uint16_t path, uint16_t mode)
{
  enum { FOR_WRITING = 2, READ_ONLY = 1, ERRNO_NO_ACCESS = 13 << 8 };
  KDosRegs regs = dos_call(DOS_FILE_ATTRIBUTES, 0, 0, 0, path);
  if (!dos_failed(&regs) && (mode & FOR_WRITING) != 0 && (regs.cx & READ_ONLY) != 0) {
    regs.ax = ERRNO_NO_ACCESS;
    regs.flags |= CRT_CARRY;
  }
  return crt_zero_or_failed(&regs);
}

static uint16_t dos_call_with_path(uint8_t function, uint16_t path)
{
  KDosRegs regs = dos_call(function, 0, 0, 0, path);
  return crt_zero_or_failed(&regs);
}
/* crt_mkdir: make a directory.
 * Tag: 34:0x0884 FUN_1108_0884, FAR CDECL (path: near pointer); AX = 0, or -1 when it fails. */
DECOMP(34, 0x0884, crt_mkdir, FAR_CDECL)
uint16_t crt_mkdir(uint16_t path) { return dos_call_with_path(DOS_MAKE_DIRECTORY, path); }
/* crt_chdir: change the current directory.
 * Tag: 34:0x0892 FUN_1108_0892, FAR CDECL (path: near pointer); AX = 0, or -1 when it fails. */
DECOMP(34, 0x0892, crt_chdir, FAR_CDECL)
uint16_t crt_chdir(uint16_t path) { return dos_call_with_path(DOS_CHANGE_DIRECTORY, path); }
/* crt_remove: delete a file.
 * Tag: 34:0x0922 FUN_1108_0922, FAR CDECL (path: near pointer); AX = 0, or -1 when it fails. */
DECOMP(34, 0x0922, crt_remove, FAR_CDECL)
uint16_t crt_remove(uint16_t path) { return dos_call_with_path(DOS_DELETE_FILE, path); }

/* crt_rmdir: remove a directory.
 * Tag: 34:0x08b6 FUN_1108_08b6, FAR CDECL (path: near pointer); AX = 0, or -1 when it fails.
 * The DOS error for the current directory becomes "path not found" when the path has a wildcard. */
DECOMP(34, 0x08b6, crt_rmdir, FAR_CDECL)
uint16_t crt_rmdir(uint16_t path)
{
  enum { PATH_NOT_FOUND = 3, CURRENT_DIRECTORY = 16 };
  KDosRegs regs = dos_call(DOS_REMOVE_DIRECTORY, 0, 0, 0, path);
  if (dos_failed(&regs) && regs.ax == CURRENT_DIRECTORY && strpbrk(LINN(path), "?*") != NULL) regs.ax = PATH_NOT_FOUND;
  return crt_zero_or_failed(&regs);
}

/* crt_rename: rename a file.
 * Tag: 34:0x08f6 FUN_1108_08f6, FAR CDECL (old_path, new_path: near pointers); AX = 0, or -1 when it fails. */
DECOMP(34, 0x08f6, crt_rename, FAR_CDECL)
uint16_t crt_rename(uint16_t old_path, uint16_t new_path)
{
  /* lint: leaf-frame-ok no local has its address taken */
  KDosRegs regs = {.ax = DOS_RENAME << 8, .dx = old_path, .di = new_path, .ds = MEM_SEL_DGROUP, .es = MEM_SEL_DGROUP};
  DOS3Call(&regs);
  return crt_zero_or_failed(&regs);
}

/* crt_dos_findnext: _dos_findnext, find the next file of a search.
 * Tag: 34:0x0946 FUN_1108_0946, FAR CDECL (found: near pointer to the record of the search); AX = 0, or the DOS error. */
DECOMP(34, 0x0946, crt_dos_findnext, FAR_CDECL)
uint16_t crt_dos_findnext(uint16_t found) { return crt_dos_find(DOS_FIND_NEXT, found, 0, found); }

/* ---- Numbers and the date ------------------------------------------------------------------------------------------------------------- */

/* crt_atoi: the number at the start of a text (atoi and atol are one function).
 * Tag: 34:0x037a thunk_FUN_1108_11ae, FAR CDECL (text: near pointer); DX:AX = the number. */
DECOMP(34, 0x037a, crt_atoi, FAR_CDECL)
uint32_t crt_atoi(uint16_t text) { return CALL(crt_atol, text); }

/* Write a number in a number system of 2 to 36 digits, with small letters. (34:0x122e, the common part of _itoa and _ltoa) */
static void crt_write_number(uint32_t value, uint16_t text, uint16_t radix)
{
  enum { DECIMAL = 10, LETTERS_FROM = 'a' - 10 };
  uint16_t at = text;
  if (radix == DECIMAL && (int32_t)value < 0) {
    NEAR_AT(uint8_t, at++) = '-';
    value = 0u - value;
  }
  uint16_t first = at;
  do {
    uint8_t digit = (uint8_t)(value % radix);
    NEAR_AT(uint8_t, at++) = (uint8_t)(digit < DECIMAL ? '0' + digit : LETTERS_FROM + digit);
    value /= radix;
  } while (value != 0);
  NEAR_AT(uint8_t, at) = 0;
  /* the digits came out last one first */
  for (uint16_t last = (uint16_t)(at - 1); first < last; first++, last--) {
    uint8_t digit = NEAR_AT(uint8_t, first);
    NEAR_AT(uint8_t, first) = NEAR_AT(uint8_t, last);
    NEAR_AT(uint8_t, last) = digit;
  }
}
/* crt_itoa: _itoa, write a number as text. Only a decimal number has a sign.
 * Tag: 34:0x037e FUN_1108_037e, FAR CDECL (value, text: out, near pointer, radix); AX = text. */
DECOMP(34, 0x037e, crt_itoa, FAR_CDECL)
uint16_t crt_itoa(int16_t value, uint16_t text, uint16_t radix)
{
  enum { DECIMAL = 10 };
  crt_write_number(radix == DECIMAL ? (uint32_t)(int32_t)value : (uint16_t)value, text, radix);
  return text;
}

static void write_two_digits(uint16_t at, uint8_t value)
{
  enum { TEN = 10 };
  NEAR_AT(uint8_t, at) = (uint8_t)('0' + value / TEN);
  NEAR_AT(uint8_t, at + 1) = (uint8_t)('0' + value % TEN);
}
/* crt_strdate: _strdate, write the date of today as mm/dd/yy.
 * Tag: 34:0x0450 FUN_1108_0450, FAR CDECL (text: out, near pointer to 9 bytes); AX = text. */
DECOMP(34, 0x0450, crt_strdate, FAR_CDECL)
uint16_t crt_strdate(uint16_t text)
{
  enum { CENTURY = 2000, YEARS = 100, FIRST_SLASH = 2, DAY = 3, SECOND_SLASH = 5, YEAR = 6, END = 8 };
  KDosRegs today = dos_call(DOS_GET_DATE, 0, 0, 0, 0);
  uint16_t year = (uint16_t)(today.cx - CENTURY + (today.cx < CENTURY ? YEARS : 0));
  NEAR_AT(uint8_t, text + END) = 0;
  NEAR_AT(uint8_t, text + FIRST_SLASH) = '/';
  NEAR_AT(uint8_t, text + SECOND_SLASH) = '/';
  write_two_digits(text, (uint8_t)(today.dx >> 8));
  write_two_digits((uint16_t)(text + DAY), (uint8_t)today.dx);
  write_two_digits((uint16_t)(text + YEAR), (uint8_t)year);
  return text;
}

/* ---- Text and memory of the data segment ------------------------------------------------------------------------------------------------ */

/* crt_strncpy: copy at most count characters and fill the rest with zeros. A text of count characters or more gets no end.
 * Tag: 34:0x0352 FUN_1108_0352, FAR CDECL (to, from: near pointers, count); AX = to. */
DECOMP(34, 0x0352, crt_strncpy, FAR_CDECL)
uint16_t crt_strncpy(uint16_t to, uint16_t from, uint16_t count)
{
  uint16_t copied = 0;
  for (; copied < count && NEAR_AT(uint8_t, from + copied) != 0; copied++) NEAR_AT(uint8_t, to + copied) = NEAR_AT(uint8_t, from + copied);
  for (; copied < count; copied++) NEAR_AT(uint8_t, to + copied) = 0;
  return to;
}

/* crt_strchr: the first place of a character in a text; the zero at the end counts too.
 * Tag: 34:0x04b4 FUN_1108_04b4, FAR CDECL (text: near pointer, character); AX = near pointer, 0 when it is not there. */
DECOMP(34, 0x04b4, crt_strchr, FAR_CDECL)
uint16_t crt_strchr(uint16_t text, uint16_t character)
{
  for (uint16_t at = text;; at++) {
    uint8_t here = NEAR_AT(uint8_t, at);
    if (here == (uint8_t)character) return at;
    if (here == 0) return 0;
  }
}
/* crt_strrchr: the last place of a character in a text; the zero at the end counts too.
 * Tag: 34:0x0578 FUN_1108_0578, FAR CDECL (text: near pointer, character); AX = near pointer, 0 when it is not there. */
DECOMP(34, 0x0578, crt_strrchr, FAR_CDECL)
uint16_t crt_strrchr(uint16_t text, uint16_t character)
{
  uint16_t last = 0;
  for (uint16_t at = text;; at++) {
    uint8_t here = NEAR_AT(uint8_t, at);
    if (here == (uint8_t)character) last = at;
    if (here == 0) return last;
  }
}

static uint8_t small_letter(uint8_t character) { return character >= 'A' && character <= 'Z' ? (uint8_t)(character - 'A' + 'a') : character; }

/* crt_stricmp: _stricmp, compare two texts; capital and small letters are equal.
 * Tag: 34:0x04de FUN_1108_04de, FAR CDECL (first, second: near pointers); AX = -1, 0 or 1. */
DECOMP(34, 0x04de, crt_stricmp, FAR_CDECL)
int16_t crt_stricmp(uint16_t first, uint16_t second)
{
  for (;; first++, second++) {
    uint8_t a = small_letter(NEAR_AT(uint8_t, first)), b = small_letter(NEAR_AT(uint8_t, second));
    if (a != b) return a < b ? -1 : 1;
    if (a == 0) return 0;
  }
}
/* crt_strnicmp: _strnicmp, compare at most count characters of two texts; capital and small letters are equal.
 * Tag: 34:0x0520 FUN_1108_0520, FAR CDECL (first, second: near pointers, count); AX = -1, 0 or 1. */
DECOMP(34, 0x0520, crt_strnicmp, FAR_CDECL)
int16_t crt_strnicmp(uint16_t first, uint16_t second, uint16_t count)
{
  for (; count != 0; first++, second++, count--) {
    uint8_t a = small_letter(NEAR_AT(uint8_t, first)), b = small_letter(NEAR_AT(uint8_t, second));
    if (a != b) return a < b ? -1 : 1;
    if (a == 0) return 0;
  }
  return 0;
}

/* crt_strlwr: _strlwr, make the capital letters of a text small.
 * Tag: 34:0x05a0 FUN_1108_05a0, FAR CDECL (text: near pointer); AX = text. */
DECOMP(34, 0x05a0, crt_strlwr, FAR_CDECL)
uint16_t crt_strlwr(uint16_t text)
{
  for (uint16_t at = text; NEAR_AT(uint8_t, at) != 0; at++) NEAR_AT(uint8_t, at) = small_letter(NEAR_AT(uint8_t, at));
  return text;
}

/* crt_memmove: copy bytes; the two places may overlap.
 * Tag: 34:0x05be FUN_1108_05be, FAR CDECL (to, from: near pointers, count); AX = to. */
DECOMP(34, 0x05be, crt_memmove, FAR_CDECL)
uint16_t crt_memmove(uint16_t to, uint16_t from, uint16_t count)
{
  if (count != 0) memmove(LINN(to), LINN(from), count);
  return to;
}

/* ---- Search and sort -------------------------------------------------------------------------------------------------------------------- */

/* The caller's function that compares two records: below 0, 0 or above 0. */
static int16_t compare_records(FARPTR compare, uint16_t first, uint16_t second) { return (int16_t)CALL_AT(compare, first, second); }

/* crt_bsearch: find a record in a sorted table.
 * Tag: 34:0x0606 FUN_1108_0606, FAR CDECL (key, table: near pointers, count, size: bytes of a record, compare: far pointer to a FAR CDECL function of
 * the key and a record); AX = near pointer to the record, 0 when there is none. */
DECOMP(34, 0x0606, crt_bsearch, FAR_CDECL)
uint16_t crt_bsearch(uint16_t key, uint16_t table, uint16_t count, uint16_t size, uint32_t compare)
{
  uint16_t low = table, high = (uint16_t)(table + (uint16_t)(count - 1) * size);
  while (low <= high && count > 1) {
    uint16_t half = count / 2, before = (uint16_t)(count % 2 != 0 ? half : half - 1); /* records below the middle one */
    uint16_t middle = (uint16_t)(low + before * size);
    int16_t order = compare_records(compare, key, middle);
    if (order == 0) return middle;
    if (order < 0) {
      high = (uint16_t)(middle - size);
      count = before;
    } else {
      low = (uint16_t)(middle + size);
      count = half;
    }
  }
  return low <= high && count == 1 && compare_records(compare, key, low) == 0 ? low : 0;
}

static void swap_bytes(uint16_t first, uint16_t second, uint16_t size)
{
  for (uint16_t i = 0; i < size; i++) {
    uint8_t byte = NEAR_AT(uint8_t, first + i);
    NEAR_AT(uint8_t, first + i) = NEAR_AT(uint8_t, second + i);
    NEAR_AT(uint8_t, second + i) = byte;
  }
}
/* crt_swap_records: exchange two records.
 * Tag: 34:0x07e2 FUN_1108_07e2, near, AX = size (not 0), SI and DI = the records; changes AX and BX. */
DECOMP(34, 0x07e2, crt_swap_records, NEAR_REGISTER)
void crt_swap_records(Regs16 *regs)
{
  enum { ZERO_AND_PARITY = 68 };
  uint16_t size = regs->ax;
  swap_bytes(regs->si, regs->di, size);
  /* what is left in the registers: the bytes moved last, and the flags of the count that reached 0 */
  regs->ax = size == 1 ? NEAR_AT(uint8_t, regs->si) : NEAR_AT(uint16_ua, regs->si);
  regs->bx = 0;
  regs->flags = ZERO_AND_PARITY;
}

/* A part of the table that is still to be sorted: its first and last record. */
struct CrtSortPart {
  uint16_t first, last;
};

static bool is_sorted(uint16_t table, uint16_t count, uint16_t size, uint32_t compare)
{
  for (uint16_t record = table; --count != 0; record = (uint16_t)(record + size))
    if (compare_records(compare, (uint16_t)(record + size), record) < 0) return false;
  return true;
}
/* Divide a part around its first record (the pivot): *lower gets the records below it, *upper those above. Records equal to the pivot at the inner
 * ends belong to neither. */
static void divide_part(struct CrtSortPart part, uint16_t size, FARPTR compare, struct CrtSortPart *lower, struct CrtSortPart *upper)
{
  uint16_t pivot = part.first, up = part.first, down = (uint16_t)(part.last + size);
  *lower = *upper = part;
  lower->last = part.first;
  upper->first = part.last;
  for (;;) {
    for (up = (uint16_t)(up + size); up != part.last; up = (uint16_t)(up + size)) {
      int16_t order = compare_records(compare, up, pivot);
      if (order > 0) break;
      if (order < 0) lower->last = up;
    }
    for (;;) {
      down = (uint16_t)(down - size);
      int16_t order = compare_records(compare, pivot, down);
      if (order > 0 || (order == 0 && down == pivot)) break;
      if (order < 0) upper->first = down;
    }
    if (down <= up) break;
    swap_bytes(up, down, size);
    upper->first = down;
    lower->last = up;
  }
  swap_bytes(pivot, down, size);
}

/* crt_qsort: sort a table of records. Nothing moves when it is sorted already.
 * Tag: 34:0x069e FUN_1108_069e, FAR CDECL (table: near pointer, count, size: bytes of a record, compare: far pointer to a FAR CDECL function of two
 * records). The original keeps the parts to sort on the stack and ends the program when there is no room for one part per halving. */
DECOMP(34, 0x069e, crt_qsort, FAR_CDECL)
void crt_qsort(uint16_t table, uint16_t count, uint16_t size, uint32_t compare)
{
  enum { MOST_PARTS = 17, PUSHED = 8 }; /* PUSHED: BP, DS, SI and DI, below the return address */
  struct CrtSortPart parts[MOST_PARTS];
  if (size == 0 || count < 2 || is_sorted(table, count, size, compare)) return;
  uint16_t halvings = 0;
  for (uint16_t left = (uint16_t)(count - 1); left != 0; left >>= 1) halvings++;
  uint16_t stack = (uint16_t)(rt_sp - PUSHED);
  if (stack <= g_crt_stack_end || (uint16_t)(stack - g_crt_stack_end) < halvings * sizeof parts[0]) crt_end_with_error(RUNTIME_STACK_OVERFLOW);
  uint16_t waiting = 1;
  parts[0] = (struct CrtSortPart){table, (uint16_t)(table + (uint16_t)(count - 1) * size)};
  while (waiting != 0) {
    struct CrtSortPart part = parts[--waiting], lower, upper;
    if (part.first >= part.last) continue;
    divide_part(part, size, compare, &lower, &upper);
    /* the smaller part goes first, so that few parts wait */
    bool upper_is_smaller = (uint16_t)(upper.last - upper.first + lower.first) < lower.last;
    parts[waiting++] = upper_is_smaller ? lower : upper;
    parts[waiting++] = upper_is_smaller ? upper : lower;
  }
}

/* ---- Errors ------------------------------------------------------------------------------------------------------------------------------ */

/* crt_setjmp: _setjmp, keep the place of the caller in a buffer for crt_longjmp. The game calls it through CATCH_ERRORS (runtime/frame.h).
 * Tag: 34:0x0800 FUN_1108_0800, FAR CDECL (buffer: near pointer to a CrtJumpBuffer); AX = 0. The BP kept is one too high (the mark of a far frame). */
DECOMP(34, 0x0800, crt_setjmp, FAR_CDECL)
uint16_t crt_setjmp(uint16_t buffer)
{
  struct CrtJumpBuffer *place = &NEAR_AT(struct CrtJumpBuffer, buffer);
  place->bp = (uint16_t)(rt_bp + 1);
  place->di = rt_entry_di;
  place->si = rt_entry_si;
  place->sp = rt_sp;
  place->return_address = *FAR_AT(uint32_ua, MK_FP(rt_ss, rt_sp));
  return 0;
}

/* crt_longjmp: go back to the place that crt_setjmp kept; that call then returns once more, with a result that is not 0.
 * Tag: 34:0x0825 FUN_1108_0825, FAR CDECL (buffer: near pointer to a CrtJumpBuffer, result); AX = the result, 1 for 0, where crt_setjmp returned.
 * In C, rt_throw goes to the CATCH_ERRORS of the buffer. It comes back only when no C function has set the buffer. */
DECOMP(34, 0x0825, crt_longjmp, FAR_CDECL)
uint16_t crt_longjmp(uint16_t buffer, uint16_t result)
{
  rt_throw(buffer);
  return result == 0 ? 1 : result;
}
