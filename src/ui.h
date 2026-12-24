/* Small helpers for the functions that draw or talk to windows: far pointers to DGROUP and to frame locals, rectangles, and
 * the argument words of _wsprintf, which it reads from the emulated stack. */
#ifndef STARS_SRC_UI_H
#define STARS_SRC_UI_H

#include "runtime/gdi.h"
#include "runtime/text.h"
#include "runtime/user.h"
#include "src/stars.h"

/* A rectangle at any address. */
typedef RECT16 __attribute__((aligned(1))) RectUA;

static inline uint32_t ds_far(uint16_t near_at) { return MK_FP(MEM_SEL_DGROUP, near_at); }
/* The near and the far address of the frame local at BP + at. */
static inline uint16_t bp_near(int16_t at) { return (uint16_t)(rt_bp + at); }
static inline uint32_t bp_far(int16_t at) { return MK_FP(rt_ss, bp_near(at)); }

static inline void push16(uint16_t v) {
  rt_sp = (uint16_t)(rt_sp - 2);
  memcpy(LIN(MK_FP(rt_ss, rt_sp)), &v, sizeof v);
}
/* _wsprintf with one int or one long argument; the near format string is given. AX = the length. */
static inline int16_t print_int(uint32_t out, uint16_t format, uint16_t value) {
  push16(value);
  int16_t length = _wsprintf(out, ds_far(format), MK_FP(rt_ss, rt_sp));
  drop_words(1);
  return length;
}
static inline int16_t print_long(uint32_t out, uint16_t format, uint32_t value) {
  push32(value);
  int16_t length = _wsprintf(out, ds_far(format), MK_FP(rt_ss, rt_sp));
  drop_words(2);
  return length;
}
/* The width in pixels of a text in DGROUP. */
static inline int16_t text_width(uint16_t hdc, uint16_t text, uint16_t length) { return (int16_t)GetTextExtent(hdc, ds_far(text), (int16_t)length); }

#endif /* STARS_SRC_UI_H */
