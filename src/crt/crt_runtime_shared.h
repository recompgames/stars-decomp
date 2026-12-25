/* What the files of code segment 34 share: crt/crt_runtime.c, crt/crt_float.c. Included by these files only. */
#ifndef STARS_CRT_CRT_RUNTIME_SHARED_H
#define STARS_CRT_CRT_RUNTIME_SHARED_H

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

/* The flags after "a - b" on 8 or 16 bits (SUB and CMP); sign is the top bit of the width. */
static inline uint16_t crt_flags_of_subtraction(uint16_t a, uint16_t b, uint16_t sign)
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

/* The three exits below are the shared ends of the file functions: those jump here with the carry flag and AX of their DOS call and with their own
 * frame still open. An exit closes that frame (the caller's DS below BP, its BP plus 1 at BP) and returns for them. */
static inline void crt_close_frame(Regs16 *r)
{
  enum { WORD_SIGN = 32768, FRAME_AND_RETURN = 6 };
  uint16_t frame = r->bp, pushed_bp = *FAR_REC(uint16_ua, r->ss, frame);
  r->ds = *FAR_REC(uint16_ua, r->ss, frame - 2);
  r->bp = (uint16_t)(pushed_bp - 1);
  r->sp = (uint16_t)(frame + FRAME_AND_RETURN);
  r->flags = (uint16_t)((crt_flags_of_subtraction(pushed_bp, 1, WORD_SIGN) & ~FLAG_CARRY) | (frame < 2 ? FLAG_CARRY : 0));
}

/* End the program with the message of a runtime error in a system box. The text of the box begins after the error number and is cut at the end of
 * its first line, in the message itself. */
static inline void crt_end_with_error(uint16_t error)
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
/* Functions of INT 21h. */
enum CrtDosFunction {
  DOS_SET_VECTOR = 37, DOS_GET_DATE = 42, DOS_GET_VERSION = 48, DOS_GET_VECTOR = 53, DOS_MAKE_DIRECTORY = 57,
  DOS_REMOVE_DIRECTORY = 58, DOS_CHANGE_DIRECTORY = 59, DOS_WRITE = 64, DOS_DELETE_FILE = 65, DOS_SEEK = 66, DOS_FILE_ATTRIBUTES = 67, DOS_END_PROGRAM = 76,
  DOS_RENAME = 86
};

static inline KDosRegs dos_call(uint8_t function, uint8_t subfunction, uint16_t bx, uint16_t cx, uint16_t dx)
{
  KDosRegs regs = {.ax = (uint16_t)(function << 8 | subfunction), .bx = bx, .cx = cx, .dx = dx, .ds = MEM_SEL_DGROUP, .es = MEM_SEL_DGROUP};
  DOS3Call(&regs);
  return regs;
}

/* Near addresses of library data. */
enum { CRT_LETTER_KINDS_AT = 6485, CRT_MATH_RESULT_AT = 6396, CRT_EXPONENT_TEXT_AT = 7263, CRT_ATOF_RESULT_AT = 22078, CRT_RUNTIME_MESSAGES_AT = 8428 };

/* Runtime error 20, if the program says that it has an error output: a Windows program has none. */
static inline void crt_need_no_error_output(void)
{
  enum { RUNTIME_UNEXPECTED_CALL = 20 };
  if (g_crt_has_error_output != 0) crt_end_with_error(RUNTIME_UNEXPECTED_CALL);
}

/* Write a counted text to the error output, if there is one (34:0x1f7c). Returns the count of bytes written. */
static inline uint16_t crt_write_error_text(uint16_t text)
{
  enum { ERROR_OUTPUT = 2 };
  if (g_crt_has_error_output == 0) return 0;
  if (g_crt_file_count != ERROR_OUTPUT) {
    crt_need_no_error_output();
    return 0;
  }
  return dos_call(DOS_WRITE, ERROR_OUTPUT, ERROR_OUTPUT, NEAR_AT(uint8_t, text), (uint16_t)(text + 1)).ax;
}

#endif /* STARS_CRT_CRT_RUNTIME_SHARED_H */
