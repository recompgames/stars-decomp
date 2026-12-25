/* Decompiled code segment 8, part of it: text, edges, buttons, brushes, bitmaps, progress window. The rest of the segment: base/services.c.
 * Oracle: the original machine code, diffed by tests/scenarios/base/test_services.c. */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/kernel.h"
#include "runtime/kernel_file.h"
#include "runtime/mem.h"
#include "src/crt34.h"
#include "src/ui.h"
#include "src/base/services_shared.h"

/* ---- text in a window ---- */

/* draw_text_centred: draw a text with its middle at x.
 * Tag: 8:0x9072 FUN_1038_9072, FAR CDECL (dc, x, y, text: near pointer, length or 0 for all of it); no result. */
DECOMP(8, 0x9072, draw_text_centred, FAR_CDECL)
void draw_text_centred(uint16_t dc, int16_t x, int16_t y, uint16_t text, uint16_t length)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  if (length == 0) length = lstrlen(ds_far(text));
  int16_t left = (int16_t)(x - (text_width(dc, text, length) >> 1));
  TextOut(dc, left, y, ds_far(text), (int16_t)length);
}

/* draw_text_and_advance: draw a text and move x behind it.
 * Tag: 8:0x90b0 FUN_1038_90b0, FAR CDECL (dc, x: near pointer, y, text: near pointer, length or 0 for all of it, draw: 0 only measures); AX = its width. */
DECOMP(8, 0x90b0, draw_text_and_advance, FAR_CDECL)
int16_t draw_text_and_advance(uint16_t dc, uint16_t x, int16_t y, uint16_t text, uint16_t length, uint16_t draw)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  if (length == 0) length = lstrlen(ds_far(text));
  int16_t width = text_width(dc, text, length);
  if (draw != 0) TextOut(dc, NEAR_AT(int16_ua, x), y, ds_far(text), (int16_t)length);
  NEAR_AT(int16_ua, x) += width;
  return width;
}

/* draw_text_wrapped: draw a text from the pen position on, with line breaks between words.
 * Tag: 8:0x90fe FUN_1038_90fe, FAR CDECL (dc, x, y: near pointers to the pen, text: near pointer, length or 0 for all of it, left and width of the
 * column, widest: near pointer to the largest x so far or 0, new line: start on the next one, draw: 0 only measures); no result.
 * A word that is wider than the column is drawn in one piece. */
DECOMP(8, 0x90fe, draw_text_wrapped, FAR_CDECL)
void draw_text_wrapped(uint16_t dc, uint16_t x, uint16_t y, uint16_t text, uint16_t length, int16_t left, int16_t width, uint16_t widest, uint16_t new_line,
                       uint16_t draw)
{
  enum { FRAME = 12, LINE_END_AT = -12 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_ua *pen_x = &NEAR_AT(int16_ua, x), *pen_y = &NEAR_AT(int16_ua, y);
  int16_t room = (int16_t)(width - *pen_x + left);
  if (length == 0) length = (uint16_t)strlen(LINN(text));
  if (new_line != 0) {
    *pen_y += g_text_line_height;
    *pen_x = left;
  }
  uint16_ua *line_end = &BP_LOCAL(uint16_ua, LINE_END_AT);
  uint16_t end = (uint16_t)(text + length);
  for (;;) {
    *line_end = end;
    drop_last_spaces(text, bp_near(LINE_END_AT));
    int16_t used = text_width(dc, text, (uint16_t)(*line_end - text));
    bool shortened = false;
    while (used > room && *line_end > text && used > 0) {
      shortened = true;
      drop_last_word(text, bp_near(LINE_END_AT));
      used = text_width(dc, text, (uint16_t)(*line_end - text));
    }
    if (!shortened) { /* all of it fits: with the spaces at its end after all */
      skip_spaces(bp_near(LINE_END_AT), end);
      used = text_width(dc, text, (uint16_t)(*line_end - text));
    }
    bool nothing_fits = *line_end == text;
    if (nothing_fits && *pen_x == left) {
      nothing_fits = false;
      *line_end = end;
      used = text_width(dc, text, length);
    }
    if (!nothing_fits) {
      if (draw != 0) TextOut(dc, *pen_x, *pen_y, ds_far(text), (int16_t)(*line_end - text));
      *pen_x += used;
      if (widest != 0 && NEAR_AT(int16_ua, widest) < *pen_x) NEAR_AT(int16_ua, widest) = *pen_x;
      if (*line_end == end) break;
    }
    skip_spaces(bp_near(LINE_END_AT), end);
    text = *line_end;
    length = (uint16_t)(end - text);
    *pen_y += g_text_line_height;
    *pen_x = left;
    room = width;
  }
  FRAME_LEAVE();
}

/* draw_text_in_rect: draw a text in the middle of a rectangle.
 * Tag: 8:0x9318 FUN_1038_9318, FAR CDECL (dc, rectangle and text: near pointers, length, 0 for all of it, -1 to paint the rectangle in the button
 * colour first); no result. */
DECOMP(8, 0x9318, draw_text_in_rect, FAR_CDECL)
void draw_text_in_rect(uint16_t dc, uint16_t rect, uint16_t text, uint16_t length)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  if (length == 0xffff) {
    FillRect(dc, ds_far(rect), g_brush_btnface);
    length = 0;
  }
  if (length == 0) length = lstrlen(ds_far(text));
  uint32_t size = GetTextExtent(dc, ds_far(text), (int16_t)length);
  const RectUA *r = &NEAR_AT(RectUA, rect);
  int16_t spare_x = (int16_t)(r->right - r->left - (int16_t)size), spare_y = (int16_t)(r->bottom - r->top - (int16_t)(size >> 16));
  TextOut(dc, (int16_t)(r->left + spare_x / 2), (int16_t)(r->top + spare_y / 2), ds_far(text), (int16_t)length);
}

/* draw_text_right: draw a text that ends at x and clear the rest of its column.
 * Tag: 8:0x9398 FUN_1038_9398, FAR CDECL (dc, right, y, text: near pointer, length, 0 for all of it, -1 for the text DS:0x1531, width of the
 * column or 0); no result. A text that is wider than the column is cut off on the left. */
DECOMP(8, 0x9398, draw_text_right, FAR_CDECL)
void draw_text_right(uint16_t dc, int16_t right, int16_t y, uint16_t text, uint16_t length, int16_t width)
{
  enum { FRAME = 10, COLUMN_AT = -10, DS_NOTHING_TEXT = 5425, NOTHING_LENGTH = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (length == 0xffff) {
    text = DS_NOTHING_TEXT;
    length = NOTHING_LENGTH;
  } else if (length == 0) {
    length = lstrlen(ds_far(text));
  }
  int16_t used = text_width(dc, text, length), left = (int16_t)(right - used), column = (int16_t)(right - width);
  int16_t bottom = (int16_t)(y + g_text_line_height);
  if (width > 0 && used > width) {
    SetRect(bp_far(COLUMN_AT), column, y, right, bottom);
    ExtTextOut(dc, left, y, ETO_OPAQUE | ETO_CLIPPED, bp_far(COLUMN_AT), ds_far(text), length, 0);
  } else {
    if (used < width) {
      SetRect(bp_far(COLUMN_AT), column, y, left, bottom);
      FillRect(dc, bp_far(COLUMN_AT), g_brush_btnface);
    }
    TextOut(dc, left, y, ds_far(text), (int16_t)length);
  }
  FRAME_LEAVE();
}

static uint16_t at_least(int16_t amount, int16_t least) { return (uint16_t)(amount < least ? least : amount); }

/* draw_text_diagonal: draw a text from the lower left to the upper right corner of a rectangle, in the largest font that fits.
 * Tag: 8:0x9482 FUN_1038_9482, FAR CDECL (dc, rectangle and text: near pointers, length or 0 for all of it); no result.
 * Nothing is drawn into a rectangle below 10 by 10, or when only a font of less than 5 units would fit. Each try makes a font, measures the text
 * turned by the angle, and takes a smaller font when it does not fit. */
DECOMP(8, 0x9482, draw_text_diagonal, FAR_CDECL)
void draw_text_diagonal(uint16_t dc, uint16_t rect, uint16_t text, uint16_t length)
{
  /* lint: leaf-frame-ok the early return calls nothing; the frame is made before the first call */
  enum {
    FRAME = 58, LEAST_SIDE = 10, LEAST_FONT = 5, BOLD = 900,
    LINE_PERCENT = 111, PERCENT = 100, MARGIN = 8, NO_CHANGE = -1000
  };
  if (length == 0) length = (uint16_t)strlen(LINN(text));
  const RectUA *r = &NEAR_AT(RectUA, rect);
  int16_t width = diff16(r->right, r->left), height = diff16(r->bottom, r->top);
  if (width < LEAST_SIDE || height < LEAST_SIDE) return;
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t request = LocalAlloc(LMEM_ZEROINIT, LOGFONT16_SIZE);
  struct FontRequest *font = &NEAR_AT(struct FontRequest, request);
  font->weight = BOLD;
  strcpy((void *)font->face, LINN(DS_FACE_NAME));
  font->height = (int16_t)-(height < width ? width : height);
  while (font->height <= -LEAST_FONT) {
    int16_t line = MulDiv(LINE_PERCENT, (int16_t)-font->height, PERCENT);
    if (line > height) {
      font->height += at_least((int16_t)((line - height) / 2), 2);
      continue;
    }
    Fp80 angle = crt_atan2_34_0de0(fp80_from_i16((int16_t)(height - line)), fp80_from_i16(width));
    Fp80 turn = fp80_from_f64(fp80_to_f64(angle));
    font->escapement = (int16_t)fp80_to_i32_ftol(fp80_add(fp80_mul(angle, fp80_from_f64(572.9577950560105)), fp80_from_f64(0.5)));
    uint16_t handle = CreateFontIndirect(ds_far(request)), old_font = SelectObject(dc, handle);
    uint32_t size = GetTextExtent(dc, ds_far(text), (int16_t)length);
    int16_t text_wide = (int16_t)size, text_high = (int16_t)(size >> 16);
    Fp80 cosine = crt_cos_34_0db0(turn), sine = crt_sin_34_0daa(turn);
    Fp80 rounded_cosine = fp80_from_f64(fp80_to_f64(cosine)), rounded_sine = fp80_from_f64(fp80_to_f64(sine));
    int16_t high = (int16_t)fp80_to_i32_ftol(fp80_add(fp80_imul_i16(cosine, text_high), fp80_imul_i16(sine, text_wide)));
    int16_t wide = (int16_t)fp80_to_i32_ftol(fp80_add(fp80_imul_i16(rounded_sine, text_high), fp80_imul_i16(rounded_cosine, text_wide)));
    int16_t need_wide = (int16_t)(wide + MARGIN), need_high = (int16_t)(high + MARGIN);
    bool fits = need_wide <= width && need_high <= height;
    if (fits) {
      int16_t below = (int16_t)fp80_to_i32_ftol(fp80_imul_i16(rounded_cosine, text_high));
      int16_t x = (int16_t)((width - wide) / 2 + r->left), y = (int16_t)((high - height) / 2 - below + r->bottom);
      TextOut(dc, x, y, ds_far(text), (int16_t)length);
    }
    SelectObject(dc, old_font);
    DeleteObject(handle);
    if (fits) break;
    int16_t for_width = NO_CHANGE, for_height = NO_CHANGE;
    if (need_wide > width) for_width = MulDiv(MulDiv(font->height, width, need_wide), PERCENT, LINE_PERCENT);
    if (need_high > height) for_height = MulDiv(MulDiv(font->height, height, need_high), PERCENT, LINE_PERCENT);
    font->height += at_least((int16_t)((for_height < for_width ? for_width : for_height) - font->height), 2) + 1;
  }
  LocalFree(request);
  FRAME_LEAVE();
}

/* ---- rectangles ---- */

/* inflate_rect: make a rectangle larger on all sides.
 * Tag: 8:0x96e6 FUN_1038_96e6, FAR CDECL (rectangle: near pointer, x, y); no result. */
DECOMP(8, 0x96e6, inflate_rect, FAR_CDECL)
void inflate_rect(uint16_t rect, int16_t x, int16_t y)
{
  RectUA *r = &NEAR_AT(RectUA, rect);
  r->left -= x;
  r->right += x;
  r->top -= y;
  r->bottom += y;
}

/* offset_rect: move a rectangle.
 * Tag: 8:0x9700 FUN_1038_9700, FAR CDECL (rectangle: near pointer, x, y); no result. */
DECOMP(8, 0x9700, offset_rect, FAR_CDECL)
void offset_rect(uint16_t rect, int16_t x, int16_t y)
{
  RectUA *r = &NEAR_AT(RectUA, rect);
  r->left += x;
  r->right += x;
  r->top += y;
  r->bottom += y;
}

/* rect_around_points: the smallest rectangle around some points, with one pixel more on each side.
 * Tag: 8:0x971a FUN_1038_971a, FAR CDECL (rectangle: near pointer, points: near pointer to pairs of words, count); no result. */
DECOMP(8, 0x971a, rect_around_points, FAR_CDECL)
void rect_around_points(uint16_t rect, uint16_t points, int16_t count)
{
  const int16_ua *point = &NEAR_AT(int16_ua, points);
  int16_t left = point[0], right = left, top = point[1], bottom = top;
  for (int16_t n = 1; n < count; n++) {
    int16_t x = point[2 * n], y = point[2 * n + 1];
    if (x < left) left = x;
    if (x > right) right = x;
    if (y < top) top = y;
    if (y > bottom) bottom = y;
  }
  NEAR_AT(RectUA, rect) = (RectUA){(int16_t)(left - 1), (int16_t)(top - 1), (int16_t)(right + 1), (int16_t)(bottom + 1)};
}

/* draw_stacked_bar: draw a bar in a frame that is divided in proportion to some amounts.
 * Tag: 8:0x9874 FUN_1038_9874, FAR CDECL (dc, rectangle: near pointer, count, amounts: near pointer to dwords, brushes: near pointer to words, total:
 * the amount for the whole bar, dword); DX:AX = the sum of the amounts. What is left over gets the button colour. */
DECOMP(8, 0x9874, draw_stacked_bar, FAR_CDECL)
uint32_t draw_stacked_bar(uint16_t dc, uint16_t rect, int16_t count, uint16_t amounts, uint16_t brushes, int32_t total)
{
  enum { FRAME = 20, PIECE_AT = -20 };
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *bar = &NEAR_AT(RectUA, rect);
  RectUA *piece = &BP_LOCAL(RectUA, PIECE_AT);
  *piece = *bar;
  FrameRect(dc, bp_far(PIECE_AT), g_brush_windowtext);
  inflate_rect(bp_near(PIECE_AT), -1, -1);
  int32_t sum = 0;
  if (total > 0) {
    int32_t span = (int16_t)(piece->right - piece->left);
    for (int16_t n = 0; n < count; n++) {
      sum = add32(sum, (&NEAR_AT(int32_ua, amounts))[n]);
      piece->right = (int16_t)(idiv32(mul32(span, sum), total) + bar->left + 1);
      if (piece->right > piece->left) FillRect(dc, bp_far(PIECE_AT), (&NEAR_AT(uint16_ua, brushes))[n]);
      piece->left = piece->right;
    }
  }
  piece->right = bar->right - 1;
  if (piece->right > piece->left) FillRect(dc, bp_far(PIECE_AT), g_brush_btnface);
  FRAME_LEAVE();
  return (uint32_t)sum;
}

/* ---- buttons, edges and the mouse ---- */

/* draw_edge: draw the edge of a panel, and its inside.
 * Tag: 8:0x9958 FUN_1038_9958, FAR CDECL (dc, rectangle: near pointer, style); no result.
 * Style 0 is a raised edge, 1 also fills the inside in the button colour; -2 and -1 are the same with a sunken edge around them. */
DECOMP(8, 0x9958, draw_edge, FAR_CDECL)
void draw_edge(uint16_t dc, uint16_t rect, int16_t style)
{
  enum { FRAME = 14, EDGE_AT = -14, SUNKEN_FILLED = -1, SUNKEN = -2, RAISED = 0 };
  FRAME_ENTER_REGS(FRAME, 2);
  RectUA *r = &BP_LOCAL(RectUA, EDGE_AT);
  *r = NEAR_AT(RectUA, rect);
  int16_t width = diff16(r->right, r->left), height = diff16(r->bottom, r->top);
  uint16_t old_brush = SelectObject(dc, g_brush_btnhighlight);
  if (style == SUNKEN_FILLED || style == SUNKEN) {
    fill_box(dc, r->left, r->bottom, width + 1, 1);
    fill_box(dc, r->right, r->top, 1, height);
    SelectObject(dc, g_brush_btnshadow);
    fill_box(dc, r->left, r->top, width, 1);
    fill_box(dc, r->left, r->top, 1, height);
    inflate_rect(bp_near(EDGE_AT), -1, -1);
    SelectObject(dc, g_brush_btnhighlight);
    width -= 2;
    height -= 2;
  }
  fill_box(dc, r->left, r->top, width, 1);
  fill_box(dc, r->left, r->top, 1, height);
  SelectObject(dc, g_brush_btnshadow);
  fill_box(dc, r->left, r->bottom, width + 1, 1);
  fill_box(dc, r->right, r->top, 1, height);
  if (style != RAISED && style != SUNKEN) {
    SelectObject(dc, g_brush_btnface);
    fill_box(dc, r->left + 1, r->top + 1, width - 1, height - 1);
  }
  SelectObject(dc, old_brush);
  FRAME_LEAVE();
}

/* Draw one side of an arrow head: lines that get shorter by a pixel at both ends, from its broad side to its tip. */
static void draw_arrow_head(uint16_t dc, const POINT16 *from, const POINT16 *to, const POINT16 *bar, uint16_t direction)
{
  bool sideways = direction == BUTTON_LEFT || direction == BUTTON_RIGHT;
  int16_t step = direction == BUTTON_UP || direction == BUTTON_LEFT ? -1 : 1;
  if (sideways) {
    int16_t x = from->x, y = to->y, length = (int16_t)(from->y - y + 1);
    if (bar != NULL) fill_box(dc, bar->x, y, 1, length);
    for (; length > 0; length -= 2, y++, x += step) fill_box(dc, x, y, 1, length);
  } else {
    int16_t x = from->x, y = from->y, length = (int16_t)(to->x - x + 1);
    if (bar != NULL) fill_box(dc, x, bar->y, length, 1);
    for (; length > 0; length -= 2, x++, y += step) fill_box(dc, x, y, length, 1);
  }
}
static int16_t smaller(int16_t a, int16_t b) { return a < b ? a : b; }
static int16_t larger(int16_t a, int16_t b) { return a > b ? a : b; }

/* draw_button: draw a button with an arrow or a text, or both.
 * Tag: 8:0x9cbe FUN_1038_9cbe, FAR CDECL (dc, rectangle: near pointer, face: BUTTON_* bits, down, text: near pointer or 0); no result.
 * The arrow is a list of points for a button of 11 units (DS:0x1536 with a shaft, DS:0x154a without): the tip and the two ends of the head, the
 * two corners of the shaft; a negative x is the mirror image of an earlier point. A disabled arrow is drawn twice, white and one pixel up and
 * to the left in the shadow colour. */
DECOMP(8, 0x9cbe, draw_button, FAR_CDECL)
void draw_button(uint16_t dc, uint16_t rect, uint16_t face, uint16_t down, uint16_t text)
{
  enum { FRAME = 58, INSIDE_AT = -34, DS_ARROW = 5430, DS_HEAD_ONLY = 5450, UNITS = 11, THICK_EDGE_FROM = 14 };
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *place = &NEAR_AT(RectUA, rect);
  RectUA *r = &BP_LOCAL(RectUA, INSIDE_AT);
  bool disabled = (face & BUTTON_DISABLED) != 0;
  *r = *place;
  uint16_t old_brush = SelectObject(dc, g_brush_windowframe);
  if ((face & BUTTON_NO_FRAME) == 0) {
    FrameRect(dc, bp_far(INSIDE_AT), g_brush_windowframe);
    inflate_rect(bp_near(INSIDE_AT), -1, -1);
  }
  int16_t width = (int16_t)(r->right - r->left - 1), height = (int16_t)(r->bottom - r->top - 1);
  int32_t size = (int16_t)(place->right - place->left) - 5;
  SelectObject(dc, down ? g_brush_btnshadow : g_brush_btnhighlight);
  fill_box(dc, r->left, r->top, width, 1);
  fill_box(dc, r->left, r->top, 1, height);
  SelectObject(dc, down ? g_brush_btnface : g_brush_btnshadow);
  fill_box(dc, r->left, r->bottom - 1, width + 1, 1);
  fill_box(dc, r->right - 1, r->top, 1, height);
  if (width >= THICK_EDGE_FROM && height >= THICK_EDGE_FROM && (face & (BUTTON_NO_FRAME | BUTTON_FLAT)) == 0) {
    fill_box(dc, r->left + 1, r->bottom - 2, width - 1, 1);
    fill_box(dc, r->right - 2, r->top + 1, 1, height - 2);
    SetRect(bp_far(INSIDE_AT), r->left + 1, r->top + 1, r->right - 2, r->bottom - 2);
  } else {
    inflate_rect(bp_near(INSIDE_AT), -1, -1);
  }
  SelectObject(dc, g_brush_btnface);
  FillRect(dc, bp_far(INSIDE_AT), g_brush_btnface);
  if ((face & BUTTON_NO_ARROW) == 0) {
    bool bar = (face & BUTTON_BAR) != 0, shaft = (face & BUTTON_NO_SHAFT) == 0;
    uint16_t direction = face & BUTTON_DIRECTION;
    int16_t count = shaft ? 5 : 3, arrow_width = shaft ? 6 : 8, arrow_height = shaft ? 6 : 4;
    POINT16 points[6];
    memcpy(points, &NEAR_AT(uint8_t, shaft ? DS_ARROW : DS_HEAD_ONLY), (size_t)count * sizeof points[0]);
    if (bar) {
      for (int16_t n = 0; n < count; n++) points[n].y++;
      arrow_height += 2;
      points[count++] = (POINT16){0, 0};
    }
    for (int16_t n = 0; n < count; n++) {
      POINT16 *p = &points[n];
      p->x = p->x >= 0 ? (int16_t)(p->x * size / UNITS) : (int16_t)(2 * points[0].x - points[-p->x].x);
      p->y = (int16_t)(p->y * size / UNITS);
    }
    arrow_width = (int16_t)(arrow_width * size / UNITS);
    arrow_height = (int16_t)(arrow_height * size / UNITS);
    int16_t left = (int16_t)(((int16_t)(place->right - arrow_width - place->left) >> 1) + down);
    int16_t top = (int16_t)(((int16_t)(place->bottom - arrow_height - place->top) >> 1) + down);
    bool sideways = direction == BUTTON_LEFT || direction == BUTTON_RIGHT;
    if (sideways) {
      int16_t swap = left;
      left = top;
      top = swap;
    }
    for (int16_t n = 0; n < count; n++) {
      POINT16 p = points[n];
      if (direction == BUTTON_DOWN) p.y = (int16_t)(arrow_height - p.y);
      if (sideways) p = (POINT16){p.y, (int16_t)(arrow_width - p.x)};
      if (direction == BUTTON_RIGHT) p.x = (int16_t)(arrow_height - p.x);
      points[n] = (POINT16){(int16_t)(p.x + place->left + left), (int16_t)(p.y + place->top + top)};
    }
    uint16_t brush = disabled ? g_brush_btnhighlight : g_brush_btntext;
    for (;;) {
      SelectObject(dc, brush);
      draw_arrow_head(dc, &points[1], &points[2], bar ? &points[count - 1] : NULL, direction);
      if (shaft) {
        const POINT16 *a = &points[3], *b = &points[4];
        SetRect(bp_far(INSIDE_AT), smaller(a->x, b->x), smaller(a->y, b->y), larger(a->x, b->x) + 1, larger(a->y, b->y) + 1);
        FillRect(dc, bp_far(INSIDE_AT), brush);
      }
      if (!disabled) break;
      for (int16_t n = 0; n < count; n++) {
        points[n].x--;
        points[n].y--;
      }
      disabled = false;
      brush = g_brush_btnshadow;
    }
  }
  SelectObject(dc, old_brush);
  if (text != 0) {
    uint16_t old_font = SelectObject(dc, g_font_arial_bold_8pt), old_mode = SetBkMode(dc, TRANSPARENT);
    uint32_t old_color = SetTextColor(dc, disabled ? g_color_btnhighlight : g_color_btntext);
    *r = *place;
    if (down) offset_rect(bp_near(INSIDE_AT), 1, 1);
    draw_text_in_rect(dc, bp_near(INSIDE_AT), text, 0);
    if (disabled) {
      offset_rect(bp_near(INSIDE_AT), -1, -1);
      SetTextColor(dc, g_color_btnshadow);
      draw_text_in_rect(dc, bp_near(INSIDE_AT), text, 0);
    }
    SetTextColor(dc, old_color);
    SetBkMode(dc, old_mode);
    SelectObject(dc, old_font);
  }
  FRAME_LEAVE();
}

/* init_button: set up a button before track_button.
 * Tag: 8:0x9aea FUN_1038_9aea, FAR CDECL (button: near pointer to a PushButton, window, dc or 0 for one of its own, rectangle: near pointer, face,
 * repeat after, inverted, stays, text: near pointer or 0); no result. The other bits of the state word are not cleared. */
DECOMP(8, 0x9aea, init_button, FAR_CDECL)
void init_button(uint16_t button, uint16_t window, uint16_t dc, uint16_t rect, uint16_t face, uint16_t repeat_after, uint16_t inverted, uint16_t stays,
                 uint16_t text)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  struct PushButton *b = &NEAR_AT(struct PushButton, button);
  uint16_t state = b->state & (uint16_t)~(PUSH_OWN_DC | PUSH_INVERTED | PUSH_STAYS);
  b->window = window;
  b->state = dc == 0 ? b->state | PUSH_OWN_DC : b->state & ~PUSH_OWN_DC;
  b->dc = dc != 0 ? dc : GetDC(window);
  b->place = NEAR_AT(RectUA, rect);
  b->face = face;
  b->repeat_after = repeat_after;
  b->state = state | PUSH_NOT_STARTED | PUSH_DOWN | (dc == 0 ? PUSH_OWN_DC : 0) | (inverted % 2 != 0 ? PUSH_INVERTED : 0) | (stays % 2 != 0 ? PUSH_STAYS : 0);
  b->text = text;
}

/* Take mouse messages from the queue until one is a move or a release of the button; store its place. 1 = the button is still down. */
static uint16_t next_mouse_place(uint16_t place, uint16_t release)
{
  enum { FRAME = 18, MESSAGE_AT = -18 };
  FRAME_ENTER(FRAME);
  const MSG16 *message = (const MSG16 *)&BP_LOCAL(uint8_t, MESSAGE_AT);
  uint16_t down = 1;
  while (PeekMessage(bp_far(MESSAGE_AT), 0, 0, 0, PM_REMOVE) != 0) {
    if (message->message != WM_MOUSEMOVE && message->message != release) continue;
    NEAR_AT(uint32_ua, place) = message->lParam;
    down = message->message != release;
    break;
  }
  FRAME_LEAVE();
  return down;
}

/* left_button_down: follow the mouse while its left button is down.
 * Tag: 8:0xa2c6 FUN_1038_a2c6, FAR CDECL (place: near pointer that gets x and y of the next mouse message); AX = 0 when the button came up. */
DECOMP(8, 0xa2c6, left_button_down, FAR_CDECL)
uint16_t left_button_down(uint16_t place) { return next_mouse_place(place, WM_LBUTTONUP); }

/* right_button_down: the same for the right button.
 * Tag: 8:0xa30c FUN_1038_a30c, FAR CDECL (place: near pointer); AX = 0 when the button came up. */
DECOMP(8, 0xa30c, right_button_down, FAR_CDECL)
uint16_t right_button_down(uint16_t place) { return next_mouse_place(place, WM_RBUTTONUP); }

static void draw_push_button(uint16_t button)
{
  const struct PushButton *b = &NEAR_AT(struct PushButton, button);
  uint16_t down = ((b->state & PUSH_DOWN) != 0) != ((b->state & PUSH_INVERTED) != 0);
  CALL(draw_button, b->dc, (uint16_t)(button + offsetof(struct PushButton, place)), b->face, down, b->text);
}

/* track_button: run a button while the mouse button is down; called again and again by its owner.
 * Tag: 8:0x9b74 FUN_1038_9b74, FAR CDECL (button: near pointer to a PushButton); AX = 1 each time the button acts (at once, after three times the
 * repeat time, then after each repeat time, only while the mouse is over it), 0 when the mouse button came up. */
DECOMP(8, 0x9b74, track_button, FAR_CDECL)
uint16_t track_button(uint16_t button)
{
  enum { FRAME = 8, MOUSE_AT = -8, FIRST_WAIT = 3 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct PushButton *b = &NEAR_AT(struct PushButton, button);
  uint16_t acts = 1;
  if ((b->state & PUSH_NOT_STARTED) != 0) {
    SetCapture(b->window);
    draw_push_button(button);
    b->next_time = GetCurrentTime() + (uint32_t)(int16_t)(b->repeat_after * FIRST_WAIT);
    b->state &= ~PUSH_NOT_STARTED;
  } else {
    BP_LOCAL(uint32_ua, MOUSE_AT) = (uint32_t)(uint16_t)b->place.top << 16 | (uint16_t)b->place.left;
    for (;;) {
      if (CALL16(left_button_down, bp_near(MOUSE_AT)) == 0) {
        acts = 0;
        break;
      }
      bool inside = PtInRect(ds_far((uint16_t)(button + offsetof(struct PushButton, place))), BP_LOCAL(uint32_ua, MOUSE_AT)) != 0;
      if (inside != ((b->state & PUSH_DOWN) != 0)) {
        b->state ^= PUSH_DOWN;
        draw_push_button(button);
      }
      uint32_t now = GetCurrentTime();
      if ((int32_t)b->next_time > (int32_t)now || (b->state & PUSH_DOWN) == 0) continue;
      b->next_time = now + (uint32_t)(int16_t)b->repeat_after;
      break;
    }
  }
  if (!acts) {
    if ((b->state & PUSH_DOWN) != 0 && (b->state & PUSH_STAYS) == 0) {
      b->state &= ~PUSH_DOWN;
      draw_push_button(button);
      b->state |= PUSH_DOWN;
    }
    ReleaseCapture();
    if ((b->state & PUSH_OWN_DC) != 0) ReleaseDC(b->window, b->dc);
  }
  FRAME_LEAVE();
  return acts;
}

/* invert_frame: turn over a frame of two pixels along the inside of a rectangle; doing it twice takes it away again.
 * Tag: 8:0xa352 FUN_1038_a352, FAR CDECL (dc, rectangle: near pointer); no result. Used while a divider or a window is dragged. */
DECOMP(8, 0xa352, invert_frame, FAR_CDECL)
void invert_frame(uint16_t dc, uint16_t rect)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  enum { THICK = 2 };
  const RectUA *r = &NEAR_AT(RectUA, rect);
  uint32_t old_back = SetBkColor(dc, g_color_btnface), old_text = SetTextColor(dc, g_color_windowtext);
  uint16_t old_brush = SelectObject(dc, g_brush_divider_drag);
  int16_t width = diff16(r->right, r->left), side = (int16_t)(r->bottom - r->top - 2 * THICK);
  PatBlt(dc, r->left, r->top, width, THICK, PATINVERT);
  PatBlt(dc, r->left, r->bottom - THICK, width, THICK, PATINVERT);
  PatBlt(dc, r->left, r->top + THICK, THICK, side, PATINVERT);
  PatBlt(dc, r->right - THICK, r->top + THICK, THICK, side, PATINVERT);
  SelectObject(dc, old_brush);
  SetTextColor(dc, old_text);
  SetBkColor(dc, old_back);
}

/* cut_text_to_width: cut characters off a text until it is no wider than a number of pixels in the small font.
 * Tag: 8:0xa42e FUN_1038_a42e, FAR CDECL (text: far pointer, width); AX = 1 when nothing was cut off. */
DECOMP(8, 0xa42e, cut_text_to_width, FAR_CDECL)
uint16_t cut_text_to_width(uint32_t text, uint16_t width)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  uint16_t dc = GetDC(g_main_window), fits = 1;
  int16_t length = (int16_t)strlen(LIN(text));
  uint16_t old_font = SelectObject(dc, g_font_arial_8pt);
  while (length > 0 && (uint16_t)GetTextExtent(dc, text, length) > width) {
    fits = 0;
    *FAR_AT(uint8_t, text + --length) = 0;
  }
  SelectObject(dc, old_font);
  ReleaseDC(g_main_window, dc);
  return fits;
}

/* ---- brushes, one for each colour, shared by their users ---- */

enum { MAX_COLOR_BRUSHES = 32 };

/* get_color_brush: a brush of a colour; give it back with release_color_brush.
 * Tag: 8:0xa4ae FUN_1038_a4ae, FAR CDECL (color: dword); AX = the brush, 0 when none could be made. */
DECOMP(8, 0xa4ae, get_color_brush, FAR_CDECL)
uint16_t get_color_brush(uint32_t color)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  int16_t entry = -1;
  for (int16_t n = 0; n < g_color_brush_count; n++) {
    if (g_color_brush_uses[n] == 0) {
      entry = n;
    } else if (g_color_brush_colors[n] == color) {
      g_color_brush_uses[n]++;
      return g_color_brushes[n];
    }
  }
  uint16_t brush = CreateSolidBrush(color);
  if (brush == 0) return 0;
  if (entry < 0) {
    if (g_color_brush_count >= MAX_COLOR_BRUSHES) return brush;
    entry = g_color_brush_count++;
  }
  g_color_brush_uses[entry] = 1;
  g_color_brushes[entry] = brush;
  g_color_brush_colors[entry] = color;
  return brush;
}

/* release_color_brush: give back a brush of get_color_brush; the last user deletes it.
 * Tag: 8:0xa542 FUN_1038_a542, FAR CDECL (brush); no result. */
DECOMP(8, 0xa542, release_color_brush, FAR_CDECL)
void release_color_brush(uint16_t brush)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  for (int16_t n = 0; n < g_color_brush_count; n++) {
    if (g_color_brush_uses[n] == 0 || g_color_brushes[n] != brush) continue;
    if (--g_color_brush_uses[n] != 0) return;
    break;
  }
  DeleteObject(brush);
}

/* ---- bitmaps ---- */

/* The header of a device independent bitmap; the old one of OS/2 is 12 bytes. */
struct BitmapHeader {
  uint32_ua size;
  int32_ua width, height;
  uint16_ua planes, bits_per_pixel;
  uint32_ua compression, image_bytes;
  int32_ua x_per_meter, y_per_meter;
  uint32_ua colors_used, colors_important;
};
struct OldBitmapHeader { uint32_ua size; int16_ua width, height; uint16_ua planes, bits_per_pixel; };
_Static_assert(sizeof(struct BitmapHeader) == 40 && sizeof(struct OldBitmapHeader) == 12, "BITMAPINFOHEADER and BITMAPCOREHEADER");
enum { MAX_COLORS = 256, PALETTE_VERSION = 0x300 };
/* A color of a palette for CreatePalette; in a bitmap red and blue are the other way round. */
struct PaletteColor { uint8_t red, green, blue, flags; };

/* bitmap_colors: how many colors the table of a bitmap has.
 * Tag: 8:0xa8b0 FUN_1038_a8b0, FAR CDECL (bitmap: far pointer to its header); AX = the count, 0 for a depth without a table. */
DECOMP(8, 0xa8b0, bitmap_colors, FAR_CDECL)
uint16_t bitmap_colors(uint32_t bitmap)
{
  const struct BitmapHeader *header = LIN(bitmap);
  uint16_t depth;
  if (header->size == sizeof(struct OldBitmapHeader)) {
    depth = ((const struct OldBitmapHeader *)header)->bits_per_pixel;
  } else {
    if (header->colors_used != 0) return (uint16_t)header->colors_used;
    depth = header->bits_per_pixel;
  }
  return depth == 1 ? 2 : depth == 4 ? 16 : depth == 8 ? MAX_COLORS : 0;
}

/* bitmap_color_bytes: the size of the color table of a bitmap.
 * Tag: 8:0xaa22 FUN_1038_aa22, FAR CDECL (bitmap: far pointer to its header); AX = the bytes. */
DECOMP(8, 0xaa22, bitmap_color_bytes, FAR_CDECL)
uint16_t bitmap_color_bytes(uint32_t bitmap)
{
  /* lint: leaf-frame-ok it calls only leaves in C, which see no stack */
  uint16_t bytes = *(const uint32_ua *)LIN(bitmap) == sizeof(struct OldBitmapHeader) ? 3 : 4;
  return (uint16_t)(bitmap_colors(bitmap) * bytes);
}
/* The far address of the pixels of a bitmap in one block. */
static uint32_t bitmap_pixels(uint32_t bitmap)
{
  return MK_FP(FP_SEG(bitmap), (uint16_t)(FP_OFF(bitmap) + *(const uint16_ua *)LIN(bitmap) + bitmap_color_bytes(bitmap)));
}

/* bitmap_palette: a palette with the colors of a bitmap resource.
 * Tag: 8:0xa910 FUN_1038_a910, FAR CDECL (resource); AX = the palette, 0 when there is none or it has more than 256 colors. */
DECOMP(8, 0xa910, bitmap_palette, FAR_CDECL)
uint16_t bitmap_palette(uint16_t resource)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  uint32_t bitmap = LockResource(resource);
  if (bitmap == 0) return 0;
  int16_t count = (int16_t)bitmap_colors(bitmap);
  uint16_t palette = 0;
  if (count <= MAX_COLORS) {
    uint16_t request = LocalAlloc(LMEM_ZEROINIT, (uint16_t)((count + 2) * 4));
    NEAR_AT(uint16_ua, request) = PALETTE_VERSION;
    NEAR_AT(int16_ua, (uint16_t)(request + 2)) = count;
    struct PaletteColor *colors = &NEAR_AT(struct PaletteColor, (uint16_t)(request + 4));
    memcpy(colors, LIN(bitmap + sizeof(struct BitmapHeader)), (size_t)count * sizeof *colors);
    for (int16_t n = 0; n < count; n++) colors[n] = (struct PaletteColor){colors[n].blue, colors[n].green, colors[n].red, colors[n].flags};
    palette = CreatePalette(ds_far(request));
    LocalFree(request);
  }
  GlobalUnlock(resource);
  return palette;
}

/* black_palette: a palette of 256 black entries that can be animated.
 * Tag: 8:0xa9d2 FUN_1038_a9d2, FAR CDECL (no arguments); AX = the palette. */
DECOMP(8, 0xa9d2, black_palette, FAR_CDECL)
uint16_t black_palette(void)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  enum { RESERVED = 1 };
  uint16_t request = LocalAlloc(LMEM_ZEROINIT, (MAX_COLORS + 2) * 4);
  NEAR_AT(uint16_ua, request) = PALETTE_VERSION;
  NEAR_AT(uint16_ua, (uint16_t)(request + 2)) = MAX_COLORS;
  struct PaletteColor *colors = &NEAR_AT(struct PaletteColor, (uint16_t)(request + 4));
  for (uint16_t n = 0; n < MAX_COLORS; n++) colors[n] = (struct PaletteColor){0, 0, 0, RESERVED};
  uint16_t palette = CreatePalette(ds_far(request));
  LocalFree(request);
  return palette;
}

/* draw_bitmap: draw a part of a bitmap, stretched.
 * Tag: 8:0xaa4e FUN_1038_aa4e, FAR CDECL (dc, x, y, width, height, bitmap: handle or 0, x, y, width and height in the bitmap, operation: dword);
 * AX = 0 when the bitmap is gone. Without a bitmap the place is filled with the selected brush. */
DECOMP(8, 0xaa4e, draw_bitmap, FAR_CDECL)
uint16_t draw_bitmap(uint16_t dc, int16_t x, int16_t y, int16_t width, int16_t height, uint16_t bitmap, int16_t from_x, int16_t from_y, int16_t from_width,
                     int16_t from_height, uint32_t operation)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  if (bitmap == 0) return PatBlt(dc, x, y, width, height, operation);
  uint32_t header = GlobalLock(bitmap);
  if (header == 0) return 0;
  StretchDIBits(dc, x, y, width, height, from_x, from_y, from_width, from_height, bitmap_pixels(header), header, 0, operation);
  GlobalUnlock(bitmap);
  return 1;
}

/* bitmap_from_screen: a device independent copy of a bitmap.
 * Tag: 8:0xaad8 FUN_1038_aad8, FAR CDECL (bitmap, compression: dword, depth or 0 for that of the bitmap, palette or 0 for the default one);
 * AX = a global memory handle with header, colors and pixels, or 0. When GetDIBits fails at the end its memory is not freed. */
DECOMP(8, 0xaad8, bitmap_from_screen, FAR_CDECL)
uint16_t bitmap_from_screen(uint16_t bitmap, uint32_t compression, uint16_t depth, uint16_t palette)
{
  /* lint: leaf-frame-ok the early return calls nothing; the frame is made before the first call */
  enum { FRAME = 64, HEADER_AT = -64, SHAPE_AT = -24, SHAPE_BYTES = 14, SHAPE_PLANES = 8, SHAPE_DEPTH = 9, ROUND = 31 };
  if (bitmap == 0) return 0;
  FRAME_ENTER_REGS(FRAME, 2);
  if (palette == 0) palette = GetStockObject(DEFAULT_PALETTE);
  GetObject(bitmap, SHAPE_BYTES, bp_far(SHAPE_AT));
  const uint8_t *shape = &BP_LOCAL(uint8_t, SHAPE_AT);
  int16_t width = *(const int16_ua *)(shape + 2), height = *(const int16_ua *)(shape + 4);
  if (depth == 0) depth = (uint16_t)(shape[SHAPE_PLANES] * shape[SHAPE_DEPTH]);
  struct BitmapHeader *header = &BP_LOCAL(struct BitmapHeader, HEADER_AT);
  *header = (struct BitmapHeader){.size = sizeof *header, .width = width, .height = height, .planes = 1, .bits_per_pixel = depth, .compression = compression};
  uint32_t bytes = bitmap_color_bytes(bp_far(HEADER_AT)) + header->size;
  uint16_t dc = GetDC(0), result = 0;
  palette = SelectPalette(dc, palette, 0);
  RealizePalette(dc);
  uint16_t memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
  if (memory != 0) {
    uint32_t block = GlobalLock(memory);
    memcpy(LIN(block), header, sizeof *header);
    GetDIBits(dc, bitmap, 0, (uint16_t)header->height, 0, block, 0); /* only fills in the header */
    memcpy(header, LIN(block), sizeof *header);
    GlobalUnlock(memory);
    if (header->image_bytes == 0) {
      header->image_bytes = ((uint32_t)width * depth + ROUND) / 32 * 4 * (uint32_t)height;
      if (compression != 0) header->image_bytes = header->image_bytes * 3 / 2;
    }
    bytes = bitmap_color_bytes(bp_far(HEADER_AT)) + header->image_bytes + header->size;
    uint16_t larger_memory = GlobalReAlloc(memory, bytes, 0);
    if (larger_memory == 0) {
      GlobalFree(memory);
    } else {
      block = GlobalLock(larger_memory);
      if (GetDIBits(dc, bitmap, 0, (uint16_t)header->height, bitmap_pixels(block), block, 0) != 0) {
        memcpy(header, LIN(block), sizeof *header);
        result = larger_memory;
      }
      GlobalUnlock(larger_memory);
    }
  }
  SelectPalette(dc, palette, 0);
  ReleaseDC(0, dc);
  FRAME_LEAVE();
  return result;
}

/* load_bitmap: read a bitmap resource of the program into memory of its own.
 * Tag: 8:0xad28 FUN_1038_ad28, FAR CDECL (resource id); AX = the memory handle, still locked, or 0. */
DECOMP(8, 0xad28, load_bitmap, FAR_CDECL)
uint16_t load_bitmap(uint16_t id)
{
  enum { BITMAP_RESOURCE = 2, NO_FILE = 0xffff };
  FRAME_ENTER_REGS(10, 2);
  uint16_t loaded = 0, resource = FindResource(g_app_instance, id, BITMAP_RESOURCE);
  uint16_t memory = resource != 0 ? AllocResource(g_app_instance, resource, 0) : 0;
  if (memory != 0) {
    uint16_t file = AccessResource(g_app_instance, resource);
    if (file != NO_FILE) {
      uint32_t bitmap = LockResource(memory);
      if (bitmap != 0 && read_far_block(file, bitmap, SizeofResource(g_app_instance, resource)) != 0) loaded = memory;
      _lclose(file);
    }
    if (loaded == 0) FreeResource(memory);
  }
  FRAME_LEAVE();
  return loaded;
}

/* make_font: a font of a size in points for a device.
 * Tag: 8:0xbdc8 FUN_1038_bdc8, FAR CDECL (dc, points, line height: near pointer that gets it, or 0); AX = the font, 0 when it could not be made. */
DECOMP(8, 0xbdc8, make_font, FAR_CDECL)
uint16_t make_font(uint16_t dc, int16_t points, uint16_t line_height)
{
  enum { FRAME = 36, METRICS_AT = -36, EXTERNAL_LEADING = 8, POINTS_PER_INCH = 72 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t request = LocalAlloc(LMEM_ZEROINIT, LOGFONT16_SIZE);
  struct FontRequest *font = &NEAR_AT(struct FontRequest, request);
  font->height = (int16_t)-MulDiv(points, GetDeviceCaps(dc, LOGPIXELSY), POINTS_PER_INCH);
  strcpy((void *)font->face, LINN(DS_FACE_NAME));
  uint16_t handle = CreateFontIndirect(ds_far(request));
  if (line_height != 0 && handle != 0) {
    uint16_t old_font = SelectObject(dc, handle);
    GetTextMetrics(dc, bp_far(METRICS_AT));
    NEAR_AT(int16_ua, line_height) = (int16_t)(BP_LOCAL(int16_ua, METRICS_AT) + BP_LOCAL(int16_ua, METRICS_AT + EXTERNAL_LEADING));
    SelectObject(dc, old_font);
  }
  LocalFree(request);
  FRAME_LEAVE();
  return handle;
}

/* ---- the progress window of a turn generation ---- */

enum { PROGRESS_DONE = 1000 };

/* draw_progress: draw the bar of the progress window.
 * Tag: 8:0xba82 FUN_1038_ba82, FAR CDECL (dc or 0 for one of its own, edge: draw it too, number: shown instead of the progress, without the bar, when
 * above 0); no result. A number is shown at all only with the option bit 4 of DS:0x793. */
DECOMP(8, 0xba82, draw_progress, FAR_CDECL)
void draw_progress(uint16_t dc, uint16_t edge, int16_t number)
{
  /* lint: leaf-frame-ok the early return calls nothing; the frame is made before the first call */
  enum { FRAME = 24, BAR_AT = -16, NUMBER_AT = -24, NUMBER_WIDTH = 80, BORDER = 8 };
  if (g_progress_window == 0) return;
  FRAME_ENTER_REGS(FRAME, 2);
  RectUA *bar = &BP_LOCAL(RectUA, BAR_AT);
  bool own_dc = dc == 0, only_number = number > 0;
  if (own_dc) dc = GetDC(g_progress_window);
  GetClientRect(g_progress_window, bp_far(BAR_AT));
  bar->top = bar->bottom >> 1;
  InflateRect(bp_far(BAR_AT), -BORDER, -BORDER);
  int16_t width = diff16(bar->right, bar->left), height = diff16(bar->bottom, bar->top);
  if (edge) {
    SelectObject(dc, g_brush_btnshadow);
    fill_box(dc, bar->left - 1, bar->top - 1, width + 2, 1);
    fill_box(dc, bar->left - 1, bar->top - 1, 1, height + 2);
    SelectObject(dc, g_brush_btnhighlight);
    fill_box(dc, bar->left, bar->bottom, width + 1, 1);
    fill_box(dc, bar->right, bar->top, 1, height);
  }
  InflateRect(bp_far(BAR_AT), -2, -2);
  width -= 4;
  height -= 4;
  if ((g_program_flags_d & FLAG_D_SHOW_PROGRESS) != 0) {
    SetBkColor(dc, g_color_btnface);
    SelectObject(dc, g_font_arial_7pt);
    if (number <= 0) number = (int16_t)g_progress;
    uint16_t length = (uint16_t)print_int(bp_far(NUMBER_AT), g_fmt_int, (uint16_t)number);
    CALL(draw_text_right, dc, (uint16_t)(bar->right - 2), 1, bp_near(NUMBER_AT), length, NUMBER_WIDTH);
  }
  if (!only_number) {
    SelectObject(dc, g_brush_dark_blue);
    for (int16_t left = MulDiv(width, (int16_t)g_progress, PROGRESS_DONE); left > 0; left -= height) {
      fill_box(dc, bar->left, bar->top, height > left ? left : height - 1, height);
      bar->left += height;
    }
  }
  if (own_dc) ReleaseDC(g_progress_window, dc);
  FRAME_LEAVE();
}

/* set_progress: move the bar of the progress window.
 * Tag: 8:0xb90e FUN_1038_b90e, FAR CDECL (progress in thousandths, PROGRESS_STEP for one more or PROGRESS_STEP_4 for four more); no result. A value
 * above 1000 is only shown as a number. */
DECOMP(8, 0xb90e, set_progress, FAR_CDECL)
void set_progress(int16_t progress)
{
  if (g_progress_window == 0) return;
  int16_t number = 0;
  FRAME_ENTER_REGS(0, 1);
  if (progress == PROGRESS_STEP_4) {
    progress = (int16_t)(g_progress + 4);
  } else if (progress == PROGRESS_STEP) {
    progress = (int16_t)(g_progress + 1);
  } else if (progress < 0) {
    progress = 0;
  } else if (progress > PROGRESS_DONE) {
    number = progress;
    progress = (int16_t)g_progress;
  }
  if (number == 0 || (g_program_flags_d & FLAG_D_SHOW_PROGRESS) != 0) {
    g_progress = (uint16_t)progress;
    CALL(draw_progress, 0, 0, (uint16_t)number);
  }
  FRAME_LEAVE();
}

/* open_progress_window: show the progress window, or set its bar back to the start.
 * Tag: 8:0xb8cc FUN_1038_b8cc, FAR CDECL (no arguments); no result. */
DECOMP(8, 0xb8cc, open_progress_window, FAR_CDECL)
void open_progress_window(void)
{
  /* lint: leaf-frame-ok the original has no BP frame */
  enum { PROGRESS_DIALOG = 393 };
  if (g_progress_window != 0) CALL(set_progress, 0);
  else CreateDialog(g_app_instance, PROGRESS_DIALOG, g_main_window, g_progress_dialog_proc);
}

/* close_progress_window: take the progress window away.
 * Tag: 8:0xb8f6 FUN_1038_b8f6, FAR CDECL (no arguments); no result. */
DECOMP(8, 0xb8f6, close_progress_window, FAR_CDECL)
void close_progress_window(void)
{
  /* lint: leaf-frame-ok the original has no BP frame */
  if (g_progress_window == 0) return;
  DestroyWindow(g_progress_window);
  g_progress_window = 0;
}

/* PROGRESSGAUGEDLG: the window that shows how far a turn generation is.
 * Tag: 8:0xb96a PROGRESSGAUGEDLG, FAR PASCAL (window, message, wParam, lParam), a dialog procedure. */
DECOMP(8, 0xb96a, PROGRESSGAUGEDLG, FAR_PASCAL)
uint16_t PROGRESSGAUGEDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum {
    FRAME = 44, PLACE_AT = -12, PAINT_AT = -44, SCREEN_WIDTH = 0, SCREEN_HEIGHT = 1, TEXT_GENERATING_YEAR = 1166, YEAR_FIELD = 1071, FIRST_YEAR = 2401,
    SWP_KEEP_SIZE_AND_ORDER = 5
  };
  FRAME_ENTER_REGS(FRAME, 2);
  (void)lParam;
  uint16_t answer = 1;
  RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
  if (message == WM_PAINT) {
    push32(1); /* the last two arguments of draw_progress lie on the stack already while BeginPaint has the window erased */
    uint16_t dc = BeginPaint(window, bp_far(PAINT_AT));
    drop_words(2);
    CALL(draw_progress, dc, 1, 0);
    EndPaint(window, bp_far(PAINT_AT));
  } else if (message == WM_ERASEBKGND) {
    GetClientRect(window, bp_far(PLACE_AT));
    FillRect(wParam, bp_far(PLACE_AT), g_brush_btnface);
  } else if (message == WM_CTLCOLOR) {
    SetBkColor(wParam, g_color_btnface);
    answer = g_brush_btnface;
  } else if (message == WM_INITDIALOG) {
    g_progress_window = window;
    g_progress = 0;
    int16_t width = GetSystemMetrics(SCREEN_WIDTH), height = GetSystemMetrics(SCREEN_HEIGHT);
    uint16_t format = string_by_number(TEXT_GENERATING_YEAR);
    print_int(ds_far(DS_TEXT_BUFFER), format, (uint16_t)(g_current_turn + FIRST_YEAR));
    SetWindowText(GetDlgItem(window, YEAR_FIELD), ds_far(DS_TEXT_BUFFER));
    GetWindowRect(window, bp_far(PLACE_AT));
    place->left = (int16_t)(width - place->right + place->left) >> 1;
    place->top = (int16_t)(height - place->bottom + place->top) >> 1;
    SetWindowPos(window, 0, place->left, place->top, 0, 0, SWP_KEEP_SIZE_AND_ORDER);
  } else {
    answer = 0;
  }
  FRAME_LEAVE();
  return answer;
}
