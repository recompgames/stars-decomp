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
#include "src/ui.h"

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
  DOS_REMOVE_DIRECTORY = 58, DOS_CHANGE_DIRECTORY = 59, DOS_WRITE = 64, DOS_DELETE_FILE = 65, DOS_SEEK = 66, DOS_FILE_ATTRIBUTES = 67, DOS_END_PROGRAM = 76,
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
  g_crt_command_line = MK_FP(task.es, task.bx);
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
  if (file >= g_crt_file_count && g_crt_has_error_output != 0 && file <= LAST_STANDARD_FILE) {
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
  int16_t limit = (int16_t)(g_crt_has_error_output != 0 ? g_crt_quickwin_file_count : g_crt_file_count);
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

static uint16_t crt_write_number(uint16_t text, uint32_t number, uint16_t base);
/* crt_itoa: _itoa, write a number as text. Only a decimal number has a sign.
 * Tag: 34:0x037e FUN_1108_037e, FAR CDECL (value, text: out, near pointer, radix); AX = text. */
DECOMP(34, 0x037e, crt_itoa, FAR_CDECL)
uint16_t crt_itoa(int16_t value, uint16_t text, uint16_t radix)
{
  enum { DECIMAL = 10 };
  bool negative = radix == DECIMAL && value < 0;
  if (negative) NEAR_AT(uint8_t, text) = '-';
  crt_write_number((uint16_t)(text + negative), (uint16_t)(negative ? -value : value), radix);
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
  enum { FRAME = 14 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t low = table, high = (uint16_t)(table + (uint16_t)(count - 1) * size);
  uint16_t found = 0;
  while (found == 0 && low <= high && count > 1) {
    uint16_t half = count / 2, before = (uint16_t)(count % 2 != 0 ? half : half - 1); /* records below the middle one */
    uint16_t middle = (uint16_t)(low + before * size);
    int16_t order = compare_records(compare, key, middle);
    if (order == 0) {
      found = middle;
    } else if (order < 0) {
      high = (uint16_t)(middle - size);
      count = before;
    } else {
      low = (uint16_t)(middle + size);
      count = half;
    }
  }
  if (found == 0 && low <= high && count == 1 && compare_records(compare, key, low) == 0) found = low;
  FRAME_LEAVE();
  return found;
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
  enum { MOST_PARTS = 17, FRAME = 2 /* DS */, DIVIDING_WORDS = 3 };
  struct CrtSortPart parts[MOST_PARTS];
  FRAME_ENTER_REGS(FRAME, 2);
  if (size == 0 || count < 2 || is_sorted(table, count, size, compare)) {
    FRAME_LEAVE();
    return;
  }
  uint16_t halvings = 0;
  for (uint16_t left = (uint16_t)(count - 1); left != 0; left >>= 1) halvings++;
  if (rt_sp <= g_crt_stack_end || (uint16_t)(rt_sp - g_crt_stack_end) < halvings * sizeof parts[0]) crt_end_with_error(RUNTIME_STACK_OVERFLOW);
  /* The words pushed here are not read: the original keeps the parts there, and the functions that compare see their addresses. */
  push16(rt_bp);
  uint16_t waiting = 0;
  parts[waiting++] = (struct CrtSortPart){table, (uint16_t)(table + (uint16_t)(count - 1) * size)};
  push32(0);
  while (waiting != 0) {
    struct CrtSortPart part = parts[--waiting], lower, upper;
    if (part.first >= part.last) {
      drop_words(2);
      continue;
    }
    for (int16_t n = 0; n < DIVIDING_WORDS; n++) push16(0);
    divide_part(part, size, compare, &lower, &upper);
    drop_words(DIVIDING_WORDS);
    /* the smaller part goes first, so that few parts wait */
    bool upper_is_smaller = (uint16_t)(upper.last - upper.first + lower.first) < lower.last;
    parts[waiting++] = upper_is_smaller ? lower : upper;
    parts[waiting++] = upper_is_smaller ? upper : lower;
    push32(0);
  }
  FRAME_LEAVE();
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

/* ==== 34:0x11ae to 34:0x1ea1 ============================================================================================================== */

/* ---- Numbers and text ----------------------------------------------------------------------------------------------------------------------- */

/* Near addresses of library data. */
enum { CRT_LETTER_KINDS_AT = 6485, CRT_MATH_RESULT_AT = 6396, CRT_EXPONENT_TEXT_AT = 7263, CRT_ATOF_RESULT_AT = 22078, CRT_RUNTIME_MESSAGES_AT = 8428 };

/* Bits of the table of letters. Its index is a signed letter, as in the original. */
enum { LETTER_CAPITAL = 1, LETTER_DIGIT = 4, LETTER_SPACE = 8, TO_SMALL_LETTER = 'a' - 'A' };
static bool crt_letter_is(uint8_t letter, uint8_t kind) { return (NEAR_AT(uint8_t, CRT_LETTER_KINDS_AT + (int8_t)letter) & kind) != 0; }

/* crt_atol: the number that a text begins with, after spaces and tabs and one sign. It wraps at 32 bits.
 * Tag: 34:0x11ae FUN_1108_11ae, FAR CDECL (near text); DX:AX = number. */
DECOMP(34, 0x11ae, crt_atol, FAR_CDECL)
int32_t crt_atol(uint16_t text)
{
  enum { DECIMAL = 10 };
  uint32_t number = 0;
  uint8_t letter;
  do letter = NEAR_AT(uint8_t, text++);
  while (letter == ' ' || letter == '\t');
  bool negative = letter == '-';
  if (letter == '-' || letter == '+') letter = NEAR_AT(uint8_t, text++);
  for (; letter >= '0' && letter <= '9'; letter = NEAR_AT(uint8_t, text++)) number = number * DECIMAL + (uint32_t)(letter - '0');
  return (int32_t)(negative ? 0 - number : number);
}

/* crt_aFahdiff: the distance in bytes between two huge pointers.
 * Tag: 34:0x1202 FUN_1108_1202, FAR PASCAL (subtracted pointer, pointer); DX:AX = distance. */
DECOMP(34, 0x1202, crt_aFahdiff, FAR_PASCAL)
int32_t crt_aFahdiff(uint32_t start, uint32_t end)
{
  /* The selectors of a huge block are 8 apart for each 64 KB. */
  enum { SELECTOR_SHIFT = 3 };
  uint32_t start_at = MK_FP(FP_SEG(start) >> SELECTOR_SHIFT, FP_OFF(start)), end_at = MK_FP(FP_SEG(end) >> SELECTOR_SHIFT, FP_OFF(end));
  return (int32_t)(end_at - start_at);
}

/* Write a number as text in a base from 2 to 36, with small letters. The result is its length. */
static uint16_t crt_write_number(uint16_t text, uint32_t number, uint16_t base)
{
  uint16_t length = 0;
  do {
    uint8_t digit = (uint8_t)(number % base);
    NEAR_AT(uint8_t, text + length++) = (uint8_t)(digit > 9 ? 'a' + digit - 10 : '0' + digit);
    number /= base;
  } while (number != 0);
  NEAR_AT(uint8_t, text + length) = 0;
  for (uint16_t left = 0, right = (uint16_t)(length - 1); left < right; left++, right--) {
    uint8_t letter = NEAR_AT(uint8_t, text + left);
    NEAR_AT(uint8_t, text + left) = NEAR_AT(uint8_t, text + right);
    NEAR_AT(uint8_t, text + right) = letter;
  }
  return length;
}

/* crt_xtoa: the shared end of itoa and its relatives, which jump here with their frame still open and SI and DI pushed: write the number and
 * return for them.
 * Tag: 34:0x122e FUN_1108_122e, jumped to (register arguments: DX:AX = number, BL = 1 if it is signed, CX = base, DI = text); AX = text. */
DECOMP(34, 0x122e, crt_xtoa, REGISTER)
void crt_xtoa(Regs16 *r)
{
  enum { DECIMAL = 10, WORD_SIGN = 32768, FRAME_AND_RETURN = 6 };
  uint32_t number = MK_FP(r->dx, r->ax);
  uint16_t digits = r->di;
  if ((r->bx & 0xff) != 0 && r->cx == DECIMAL && (int32_t)number < 0) {
    NEAR_AT(uint8_t, digits++) = '-';
    number = 0 - number;
  }
  uint16_t length = crt_write_number(digits, number, r->cx);

  /* The registers as the loop that turns the digits round leaves them. */
  uint16_t turned = (uint16_t)((length + 1) / 2);
  if (length > 1 && length % 2 != 0) turned--;
  r->flags = crt_flags_of_subtraction((uint16_t)(digits + turned + 1), (uint16_t)(digits + length - turned), WORD_SIGN);
  r->ax = r->di;
  r->bx = r->dx = 0;
  r->es = r->ds;
  r->di = *FAR_REC(uint16_ua, r->ss, r->sp);
  r->si = *FAR_REC(uint16_ua, r->ss, r->sp + 2);
  r->sp = (uint16_t)(r->bp + FRAME_AND_RETURN);
  r->bp = *FAR_REC(uint16_ua, r->ss, r->bp);
}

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

/* Runtime error 20, if the program says that it has an error output: a Windows program has none. */
static void crt_need_no_error_output(void)
{
  enum { RUNTIME_UNEXPECTED_CALL = 20 };
  if (g_crt_has_error_output != 0) crt_end_with_error(RUNTIME_UNEXPECTED_CALL);
}

/* Write a counted text to the error output, if there is one (34:0x1f7c). Returns the count of bytes written. */
static uint16_t crt_write_error_text(uint16_t text)
{
  enum { ERROR_OUTPUT = 2 };
  if (g_crt_has_error_output == 0) return 0;
  if (g_crt_file_count != ERROR_OUTPUT) {
    crt_need_no_error_output();
    return 0;
  }
  return dos_call(DOS_WRITE, ERROR_OUTPUT, ERROR_OUTPUT, NEAR_AT(uint8_t, text), (uint16_t)(text + 1)).ax;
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
  if (g_fp_skip_operand_store_maybe == 0) {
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
  if (g_fp_skip_operand_store_maybe == 0) crt_store_double(g_fp_operand_a, fp80_stack[0]);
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
    if (g_crt_g_format_rounded_up) {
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

/* ---- Runtime errors ------------------------------------------------------------------------------------------------------------------------- */

/* crt_fpsignal: the handler of an x87 exception, which the start-up code of the floating point library gets: end the program with a message of the
 * M6100 series.
 * Tag: 34:0x1db4 FUN_1108_1db4, far, register argument AL = the exception's number (from 129); it does not return. */
DECOMP(34, 0x1db4, crt_fpsignal, REGISTER)
void crt_fpsignal(Regs16 *r)
{
  enum { FIRST_NUMBER = 129, FIRST_MESSAGE = 101 };
  crt_end_with_error((uint16_t)((r->ax & 0xff) - FIRST_NUMBER + FIRST_MESSAGE));
}

/* crt_do_nothing: an empty step of the start-up and of the end of the program.
 * Tag: 34:0x1dd8 FUN_1108_1dd8, NEAR (). */
DECOMP(34, 0x1dd8, crt_do_nothing, NEAR_PASCAL)
void crt_do_nothing(void) {}

/* crt_unexpected_call: stands for the output to a file handle, which a Windows program does not have: runtime error 20.
 * Tag: 34:0x1ddd FUN_1108_1ddd, NEAR (); it does not return. */
DECOMP(34, 0x1ddd, crt_unexpected_call, NEAR_PASCAL)
void crt_unexpected_call(void)
{
  enum { RUNTIME_UNEXPECTED_CALL = 20 };
  crt_end_with_error(RUNTIME_UNEXPECTED_CALL);
}

/* crt_find_runtime_message: the text of a runtime error (__NMSG_TEXT).
 * Tag: 34:0x1de4 FUN_1108_1de4, FAR PASCAL (number); AX = near text, or 0. */
DECOMP(34, 0x1de4, crt_find_runtime_message, FAR_PASCAL)
uint16_t crt_find_runtime_message(uint16_t number)
{
  enum { END_OF_MESSAGES = 65535 };
  uint16_t entry = CRT_RUNTIME_MESSAGES_AT;
  for (;;) {
    uint16_t entry_number = NEAR_AT(uint16_ua, entry), text = (uint16_t)(entry + sizeof(uint16_t));
    if (entry_number == number) return text;
    if (entry_number == END_OF_MESSAGES) return 0;
    entry = (uint16_t)(text + strlen(LINN(text)) + 1);
  }
}

/* crt_write_runtime_message: write the text of a runtime error to the error output (__NMSG_WRITE). A Windows program has no such output.
 * Tag: 34:0x1e1b FUN_1108_1e1b, FAR PASCAL (number). */
DECOMP(34, 0x1e1b, crt_write_runtime_message, FAR_PASCAL)
void crt_write_runtime_message(uint16_t number)
{
  FRAME_ENTER_REGS(2, 1);
  if (g_crt_has_error_output != 0 && rt_call_far(FN_crt_find_runtime_message, FAR_PASCAL, &number, 1) != 0) crt_need_no_error_output();
  FRAME_LEAVE();
}

/* crt_myalloc: memory of the near heap for the start-up code; without it the program ends with a runtime error.
 * Tag: 34:0x1e58 FUN_1108_1e58, near, register arguments AX = bytes, CX = number of the error; DX:AX = block. */
DECOMP(34, 0x1e58, crt_myalloc, NEAR_REGISTER)
void crt_myalloc(Regs16 *r)
{
  enum { WORD_SIGN = 32768 };
  FRAME_ENTER(6);
  uint16_t block = crt_allocate_or_exit(r->ax, r->cx);
  FRAME_LEAVE();
  if (block == 0) return;
  r->ax = block;
  r->dx = r->ds;
  r->flags = crt_flags_of_subtraction(block, 0, WORD_SIGN) & ~FLAG_ADJUST;
}

/* crt_getdgroup: the data segment of the program, for library code that runs with an unknown DS. The original reads it from the first
 * instruction of 34:0x2726 (MOV AX, DGROUP), or takes SS when no such instruction is there.
 * Tag: 34:0x1e86 FUN_1108_1e86, FAR CDECL (); AX = selector. */
DECOMP(34, 0x1e86, crt_getdgroup, FAR_CDECL)
uint16_t crt_getdgroup(void) { return MEM_SEL_DGROUP; }

/* ==== 34:0x1ee2 to 34:0x3836 ============================================================================================================== */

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

/* crt_write_error_name: write a counted text to the error output, when the program has one (g_crt_has_error_output). The number of files must then be
 * 2, or runtime error 20 follows; in this program it is 20.
 * Tag: 34:0x1f7c FUN_1108_1f7c, far, register argument BX = near pointer to the count and the text. */
DECOMP(34, 0x1f7c, crt_write_error_name, REGISTER)
void crt_write_error_name(Regs16 *r) { (void)crt_write_error_text(r->bx); }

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
void crt_keep_no_operands(void) { g_fp_skip_operand_store_maybe = 1; }

/* ---- Far text and memory -------------------------------------------------------------------------------------------------------------------- */

/* crt_fstrlen: the length of a far text.
 * Tag: 34:0x1fca FUN_1108_1fca, FAR CDECL (far text); AX = length. */
DECOMP(34, 0x1fca, crt_fstrlen, FAR_CDECL)
uint16_t crt_fstrlen(uint32_t text) { return (uint16_t)strlen(LIN(text)); }

/* crt_fstrcpy: copy a far text. The copy may begin before the text and overlap it.
 * Tag: 34:0x1fe4 FUN_1108_1fe4, FAR CDECL (copy: out, text); DX:AX = copy. */
DECOMP(34, 0x1fe4, crt_fstrcpy, FAR_CDECL)
uint32_t crt_fstrcpy(uint32_t copy, uint32_t text)
{
  memmove(LIN(copy), LIN(text), strlen(LIN(text)) + 1);
  return copy;
}

/* crt_fmemset: fill far memory with a byte; it may run on into the next selector.
 * Tag: 34:0x2020 FUN_1108_2020, FAR CDECL (memory: out, value, count); DX:AX = memory. */
DECOMP(34, 0x2020, crt_fmemset, FAR_CDECL)
uint32_t crt_fmemset(uint32_t memory, uint16_t value, uint16_t count)
{
  uint16_t to_segment_end = (uint16_t)-FP_OFF(memory), here = to_segment_end != 0 && to_segment_end < count ? to_segment_end : count;
  if (count != 0) memset(LIN(memory), value & 0xff, here);
  if (count > here) memset(LIN(HUGE_ADD(memory, here)), value & 0xff, (uint16_t)(count - here));
  return memory;
}

/* crt_float_text_length: the length of a near text. The library passes it on with two more words that nothing reads.
 * Tag: 34:0x284c FUN_1108_284c, FAR CDECL (near text); AX = length. */
DECOMP(34, 0x284c, crt_float_text_length, FAR_CDECL)
uint16_t crt_float_text_length(uint16_t text) { return (uint16_t)strlen(LINN(text)); }

/* ---- The near heap -------------------------------------------------------------------------------------------------------------------------- */

/* crt_near_malloc: _nmalloc, memory of the local heap; the data segment is locked meanwhile. When there is none, the handler that the program may have set
 * can make room, and it is tried again.
 * Tag: 34:0x2cea FUN_1108_2cea, FAR CDECL (bytes); AX = near pointer, or 0. */
DECOMP(34, 0x2cea, crt_near_malloc, FAR_CDECL)
uint16_t crt_near_malloc(uint16_t bytes)
{
  enum { DATA_SEGMENT = 65535 };
  uint16_t block;
  if (bytes == 0) bytes = 1;
  FRAME_ENTER(4);
  do {
    LockSegment(DATA_SEGMENT);
    block = LocalAlloc(LMEM_NODISCARD, bytes);
    UnlockSegment(DATA_SEGMENT);
  } while (block == 0 && g_crt_near_heap_handler != 0 && (uint16_t)CALL_AT(g_crt_near_heap_handler, bytes) != 0);
  FRAME_LEAVE();
  return block;
}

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
