/* Emulated frame pointer for decompiled functions (runtime/frame.h). */
#include "runtime/frame.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint16_t rt_ss, rt_sp, rt_bp;
uint16_t rt_entry_si, rt_entry_di;

void rt_frame_enter(uint16_t nbytes) {
  rt_sp = (uint16_t)(rt_sp - 2);
  memcpy(LIN(MK_FP(rt_ss, rt_sp)), &rt_bp, 2);
  rt_bp = rt_sp;
  rt_sp = (uint16_t)(rt_sp - nbytes);
}

static void push_word(uint16_t w) {
  rt_sp = (uint16_t)(rt_sp - 2);
  memcpy(LIN(MK_FP(rt_ss, rt_sp)), &w, 2);
}

void rt_frame_enter_regs(uint16_t nlocals, unsigned nregs) {
  rt_frame_enter(nlocals);
  if (nregs >= 2) push_word(rt_entry_di); /* PUSH DI first (the original's order: 57 56) */
  if (nregs >= 1) push_word(rt_entry_si); /* then PUSH SI */
}

void rt_frame_enter_di(uint16_t nlocals) {
  rt_frame_enter(nlocals);
  push_word(rt_entry_di);
}

/* The catch points of the C functions that are running, the newest last. */
#define CATCH_POINTS_MAX 32
static struct CatchPoint {
  uint16_t buffer, ss, sp, bp, si, di;
  jmp_buf place;
} g_points[CATCH_POINTS_MAX];
static int g_point_count;

jmp_buf *rt_catch_point(uint16_t buffer) {
  struct CatchPoint *p;
  if (g_point_count == CATCH_POINTS_MAX) {
    fprintf(stderr, "frame: too many catch points\n");
    abort();
  }
  p = &g_points[g_point_count++];
  p->buffer = buffer;
  p->ss = rt_ss;
  p->sp = rt_sp;
  p->bp = rt_bp;
  p->si = rt_entry_si;
  p->di = rt_entry_di;
  return &p->place;
}

void rt_throw(uint16_t buffer) {
  for (int i = g_point_count - 1; i >= 0; i--) {
    struct CatchPoint *p = &g_points[i];
    if (p->buffer != buffer) continue;
    g_point_count = i + 1; /* the point stays set, as the game's buffer does */
    rt_ss = p->ss;
    rt_sp = p->sp;
    rt_bp = p->bp;
    rt_entry_si = p->si;
    rt_entry_di = p->di;
    longjmp(p->place, 1);
  }
}

void rt_frame_leave(void) {
  while (g_point_count > 0 && g_points[g_point_count - 1].bp == rt_bp) g_point_count--;
  rt_sp = rt_bp;
  memcpy(&rt_bp, LIN(MK_FP(rt_ss, rt_sp)), 2);
  rt_sp = (uint16_t)(rt_sp + 2);
}
