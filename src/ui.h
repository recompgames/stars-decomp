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
typedef POINT16 __attribute__((aligned(1))) PointUA;
typedef float __attribute__((aligned(1))) FloatUA;

static inline uint32_t ds_far(uint16_t near_at) { return MK_FP(MEM_SEL_DGROUP, near_at); }
/* The near and the far address of the frame local at BP + at. */
static inline uint16_t bp_near(int16_t at) { return (uint16_t)(rt_bp + at); }
static inline uint32_t bp_far(int16_t at) { return MK_FP(rt_ss, bp_near(at)); }

static inline void push16(uint16_t v) {
  rt_sp = (uint16_t)(rt_sp - 2);
  memcpy(LIN(MK_FP(rt_ss, rt_sp)), &v, sizeof v);
}
/* A rectangle filled with the brush that is selected into the device context. */
static inline void fill_box(uint16_t dc, int16_t x, int16_t y, int16_t width, int16_t height) { PatBlt(dc, x, y, width, height, PATCOPY); }

/* A button that is drawn by the game itself and repeats while it is held down (init_button, track_button, 8:0x9aea and 8:0x9b74). */
struct PushButton {
  uint16_ua window, dc;
  RectUA place;
  uint16_ua repeat_after; /* milliseconds */
  uint16_ua face;         /* BUTTON_* bits of draw_button */
  uint16_ua text;         /* near pointer, or 0 */
  uint32_ua next_time;    /* of the next repetition */
  uint16_ua state;        /* PUSH_* bits */
};
_Static_assert(sizeof(struct PushButton) == 24, "24 bytes at 8:0x9aea");
enum {
  PUSH_NOT_STARTED = 1, PUSH_DOWN = 2, PUSH_INVERTED = 4 /* drawn up when it is down */, PUSH_OWN_DC = 8, PUSH_STAYS = 16 /* keeps its look at the end */
};
/* For set_progress (8:0xb90e), instead of a number: one or four more. */
enum { PROGRESS_STEP = -927, PROGRESS_STEP_4 = -926 };
enum { BUTTON_UP = 0, BUTTON_DOWN = 1, BUTTON_LEFT = 2, BUTTON_RIGHT = 3, BUTTON_DIRECTION = 3,
       BUTTON_DISABLED = 4, BUTTON_NO_ARROW = 8, BUTTON_BAR = 16 /* a line at the tip of the arrow */, BUTTON_NO_SHAFT = 32, BUTTON_NO_FRAME = 64, BUTTON_FLAT = 128 };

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
/* The start of the LOGFONT that CreateFontIndirect takes. */
struct FontRequest {
  int16_ua height, width, escapement, orientation, weight;
  uint8_t styles[8];
  uint8_t face[32];
};
_Static_assert(sizeof(struct FontRequest) == LOGFONT16_SIZE, "a LOGFONT");
enum { DS_FACE_NAME = 1770 /* the font of the game */ };
/* The width in pixels of a text in DGROUP. */
static inline int16_t text_width(uint16_t hdc, uint16_t text, uint16_t length) { return (int16_t)GetTextExtent(hdc, ds_far(text), (int16_t)length); }

#endif /* STARS_SRC_UI_H */
