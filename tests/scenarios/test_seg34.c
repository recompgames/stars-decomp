/* Diff tests of segment 34, part 1: the start, the exit, the file functions, _setjmp and longjmp and the text functions of the C runtime.
 *
 * The program is loaded but not started. The state of DOS (files, positions, the interrupt vector) is in the emulated memory too, so DIFF puts it
 * back between its two runs and compares it.
 *
 * Changes of the original code, both runs meet them where they apply:
 *  - DOS function 0x4C (end of the program) returns to its caller in the ORIGINAL run, so that the run comes to an end that can be compared.
 *    The status and the order of the calls are in the API log.
 *  - Only in the test of 34:0x001a: 34:0x0e38 (calls WinMain) stores its three arguments and returns a status, and 34:0x10f9 (runtime error
 *    message), where the original goes on if the exit returns, goes back to the harness. 34:0x0ee2 (makes the argument list) keeps its
 *    return address in the data segment, which is another one in C; its double leaves 64 bytes on the stack as an argument list. The C version
 *    then runs once more with the real 34:0x0ee2.
 *  - Not tested: a Windows that refuses the task (InitTask and InitApp of the runtime never do). */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "harness/difftest.h"
#include "harness/gdi_thunks.h"
#include "harness/harness.h"
#include "harness/kernel_thunks.h"
#include "harness/toolhelp_win87em_thunks.h"
#include "harness/user_thunks.h"
#include "runtime/kernel.h"
#include "runtime/kernel_file.h"
#include "runtime/user.h"
#include "runtime/vfs.h"
#include "src/stars.h"
#include "test.h"
#ifdef LIVE_MUTANTS
#include <sys/wait.h>
#include <unistd.h>
#include "tests/scenarios/live_mutants.h"
#endif

#define EXE "original/stars26i.exe"
#define DS_W(off) (*(uint16_ua *)LINN((uint16_t)(off)))
#define DS_D(off) (*(uint32_ua *)LINN((uint16_t)(off)))
#define DS_B(off) (*(uint8_t *)LINN((uint16_t)(off)))
#define HI(v) (uint16_t)((uint32_t)(v) >> 16)
#define LO(v) (uint16_t)(v)

static uint32_t g_rng = 0x34340001u;
static uint32_t rnd(void) {
  g_rng ^= g_rng << 13;
  g_rng ^= g_rng >> 17;
  g_rng ^= g_rng << 5;
  return g_rng;
}
static uint16_t rn(uint32_t n) { return (uint16_t)(rnd() % n); }

static uint16_t g_room;                                /* near scratch memory: 4 KB */
enum { ROOM = 4096 };
static uint16_t put(uint16_t at, const char *text) {
  strcpy(LINN(at), text);
  return at;
}
static void noise(void) {
  uint8_t *p = LINN(g_room);
  for (unsigned i = 0; i < ROOM; i++) p[i] = (uint8_t)rnd();
}

/* The DOS calls of the ORIGINAL run: as harness/kernel_thunks.c does them, but the end of the program returns. */
#undef DOS3Call /* not the logged one: the thunk has logged the call */
static void dos_without_end(HCall *c) {
  Regs16 *g = c->regs;
  KDosRegs r = {g->ax, g->bx, g->cx, g->dx, g->si, g->di, g->ds, g->es, g->flags};
  enum { END_PROGRAM = 0x4C };
  c->ret = 0;
  if (g->ax >> 8 == END_PROGRAM) return;
  DOS3Call(&r);
  g->ax = r.ax; g->bx = r.bx; g->cx = r.cx; g->dx = r.dx; g->es = r.es;
  g->flags = (uint16_t)((g->flags & ~1u) | (r.flags & 1u));
}

/* ---- start and exit ---- */

void crt_restore_vectors(void);

static uint16_t g_calls; /* DGROUP word that counts the calls of the test functions */
static uint32_t initializer(uint16_t number) {
  uint8_t code[] = {0xA1, 0, 0, 0xD1, 0xC0, 0x05, 0, 0, 0xA3, 0, 0, 0xBA, 0, 0, 0xCB}; /* calls = rol(calls) + number; DX = number */
  memcpy(code + 1, &g_calls, 2);
  memcpy(code + 6, &number, 2);
  memcpy(code + 9, &g_calls, 2);
  memcpy(code + 12, &number, 2);
  return MK_FP(harness_alloc_code(code, sizeof code), 0);
}

static void t_026a(void) {
  uint32_t function[3] = {initializer(0x1357), initializer(0x2468), initializer(0x0099)};
  DIFF(34, 0x026a, NEAR_REGISTER, 0x1111, 2, 3, 0x4444, g_room, g_room); /* an empty table */
  for (unsigned i = 0; i < 40; i++) {
    uint16_t n = (uint16_t)(1 + rn(5));
    for (uint16_t k = 0; k < n; k++) DS_D(g_room + 4 * k) = rn(3) ? function[rn(3)] : 0;
    DIFF(34, 0x026a, NEAR_REGISTER, (uint16_t)rnd(), 2, 3, (uint16_t)rnd(), g_room, (uint16_t)(g_room + 4 * n));
  }
}

static void t_00c4(void) {
  static const char *const environment[] = {
      "", "PATH=C:\\DOS", "_C_FILE_INFO=ABCDEFPP", "PATH=C:\\DOS\0_C_FILE_INFO=BCAAMBA", "_C_FILE_INFO=\0X=1", "_C_FILE\0_C_FILE_INFO=ACAC",
      "_C_FILE_INFO=AB1C", "_C_FILE_INFO=zzAA", "_C_FILE_INF\0\0_C_FILE_INFO=AC"};
  uint16_t block = GlobalAlloc(GPTR, 40000), psp = kernel_psp_selector();
  uint8_t *text = LIN(MK_FP(block, 0));
  uint16_ua *environment_of_psp = LIN(MK_FP(psp, 0x2c));
  uint16_t own = *environment_of_psp;
  g_crt_psp = psp;
  DIFF(34, 0x00c4, FAR_CDECL);
  *environment_of_psp = block;
  for (unsigned i = 0; i < sizeof environment / sizeof environment[0]; i++) {
    memset(text, 0, 200);
    memcpy(text, environment[i], i == 3 ? 32 : i == 4 ? 17 : i == 5 ? 25 : i == 8 ? 28 : strlen(environment[i]));
    DIFF(34, 0x00c4, FAR_CDECL);
  }
  /* a string of 32767 characters or more ends the search */
  for (uint16_t length = 32765; length < 32774; length++) {
    memset(text, 'x', length);
    memcpy(text + length, "\0_C_FILE_INFO=ACAD\0", 20);
    DIFF(34, 0x00c4, FAR_CDECL);
  }
  *environment_of_psp = 0;
  DIFF(34, 0x00c4, FAR_CDECL);
  uint16_t math = g_crt_fp_math_segment;
  g_crt_fp_math_segment = 0;
  DIFF(34, 0x00c4, FAR_CDECL);
  DIFF(34, 0x0241, NEAR_CDECL);
  g_crt_fp_math_segment = math;
  *environment_of_psp = own;
}

static void t_exit(void) {
  g_crt_divide_vector = MK_FP(SEG_SEL(34), 0x4567);
  DIFF(34, 0x0241, NEAR_CDECL);
  crt_restore_vectors();
  CHECK_EQ(vfs_get_vector(0), g_crt_divide_vector);
  g_crt_exit_returns = 7;
  DIFF(34, 0x01a3, FAR_CDECL, 0);
  DIFF(34, 0x01a3, FAR_CDECL, 0x1203);
  DIFF(34, 0x01b1, FAR_CDECL, 0xff);
  DIFF(34, 0x01b1, FAR_CDECL, 0);
  DIFF(34, 0x01c0, FAR_CDECL);
  DIFF(34, 0x01d1, FAR_CDECL);
  CHECK_EQ(kernel_exit_pending, 1);
  CHECK_EQ(kernel_exit_code, 0);
  kernel_exit_pending = 0;
}

/* Code put over a function for one test. */
typedef struct { uint16_t off, length; uint8_t code[24], old[24]; } Patch;
static void no_trace(uint32_t at, void *data) { (void)at; (void)data; }
static void patch(Patch *p, bool on) {
  uint8_t *at = LIN(MK_FP(SEG_SEL(34), p->off));
  if (on) memcpy(p->old, at, p->length);
  memcpy(at, on ? p->code : p->old, p->length);
  /* setting a trace makes the emulator forget the translation of the old code */
  uint32_t linear = desc_base(SEG_SEL(34)) + p->off;
  harness_trace(linear, linear + p->length, no_trace, NULL);
  harness_trace(0, 0, NULL, NULL);
}

static void t_001a(void) {
  Patch winmain = {0x0e38, 24, {0x8B, 0xEC, 0x8B, 0x46, 4, 0xA3, 0, 0, 0x8B, 0x46, 6, 0xA3, 0, 0, 0x8B, 0x46, 8, 0xA3, 0, 0, 0xB8, 0x34, 0x12, 0xCB}, {0}};
  Patch error = {0x10f9, 4, {0xBC, 0, 0, 0xCB}, {0}}; /* SP = the return address of the start code */
  Patch arguments = {0x0ee2, 18, {0x58, 0x5A, 0x83, 0xEC, 64, 0x89, 0x26, 0x48, 0x19, 0xC7, 0x06, 0x46, 0x19, 3, 0, 0x52, 0x50, 0xCB}, {0}};
  uint16_t end = (uint16_t)(harness_stack_top() - 4);
  memcpy(error.code + 1, &end, 2);
  for (uint16_t i = 0; i < 3; i++) {
    uint16_t to = (uint16_t)(g_room + 2 * i);
    memcpy(winmain.code + 6 + 6 * i, &to, 2);
  }
  patch(&winmain, true);
  patch(&error, true);
  patch(&arguments, true);
  DIFF(34, 0x001a, FAR_CDECL);
  CHECK_EQ(kernel_exit_code, 0x34);
  patch(&arguments, false);
  kernel_exit_code = 0;
  CALL(crt_start);
  CHECK_EQ(kernel_exit_code, 0x34);
  CHECK_EQ(DS_W(g_room), 1);
  CHECK_EQ(DS_W(g_room + 2), g_crt_arguments);
  CHECK_EQ(DS_W(g_room + 4), g_crt_environment);
  CHECK(strstr(LINN(DS_W(g_crt_arguments)), ".EXE") != NULL);
  CHECK_EQ(DS_W(g_crt_arguments + 2), 0);
  patch(&winmain, false);
  patch(&error, false);
  kernel_exit_pending = 0;
}

/* ---- files ---- */

static uint16_t g_file;
static void open_file(void) {
  static uint8_t data[1000];
  for (unsigned i = 0; i < sizeof data; i++) data[i] = (uint8_t)i;
  CHECK_EQ(vfs_put("C:\\SEEK.DAT", data, sizeof data), 0);
  CHECK_EQ(vfs_open("C:\\SEEK.DAT", VFS_READ, 0, &g_file), 0);
}
static void move_file(int32_t to) {
  uint32_t at;
  CHECK_EQ(vfs_seek(g_file, to, 0, &at), 0);
}
static void t_seek(void) {
  static const int32_t offsets[] = {0, 1, -1, 500, -500, 999, 1000, -1000, -1001, 1001, -70000, 70000};
  open_file();
  memset(LINN(0x191e), 0xff, 40);
  for (unsigned i = 0; i < 400; i++) {
    int32_t offset = rn(2) ? offsets[rn(12)] : (int32_t)rn(3000) - 1500;
    g_crt_check_seek = rn(4) != 0;
    g_crt_has_error_output = rn(2);
    g_crt_file_count = rn(3) ? 20 : 0;
    move_file(rn(1200));
    uint16_t file = rn(6) ? g_file : (uint16_t)(rn(2) ? rn(4) : 30);
    DIFF(34, 0x027e, FAR_CDECL, file, LO(offset), HI(offset), rn(20) ? rn(3) : (uint16_t)(0x100 + rn(5)));
    DIFF(34, 0x039a, FAR_CDECL, file);
  }
  for (unsigned i = 0; i < 100; i++) {
    static const uint16_t files[] = {0xffff, 0x8000, 0, 1, 3, 19, 20, 21, 39, 40, 0x7fff};
    g_crt_has_error_output = rn(2);
    g_crt_file_count = 20;
    g_crt_quickwin_file_count = rn(2) ? 40 : 3;
    move_file(i % 3 == 0 ? 1000 : i % 3 == 1 ? 0 : rn(1200));
    DIFF(34, 0x03b6, FAR_CDECL, i < 40 ? g_file : files[rn(11)]);
  }
  g_crt_has_error_output = g_crt_check_seek = 0;
}

static void t_names(void) {
  uint16_t file = put(g_room, "C:\\ONE.TXT"), other = put((uint16_t)(g_room + 100), "C:\\TWO.TXT"), none = put((uint16_t)(g_room + 200), "C:\\NO.TXT");
  uint16_t directory = put((uint16_t)(g_room + 300), "C:\\DIR"), inside = put((uint16_t)(g_room + 400), "C:\\NODIR\\X.TXT");
  uint16_t wild = put((uint16_t)(g_room + 500), "C:\\D*R"), question = put((uint16_t)(g_room + 600), "C:\\D?R"), root = put((uint16_t)(g_room + 700), "C:\\");
  uint8_t attribute;
  CHECK_EQ(vfs_put("C:\\ONE.TXT", "one", 3), 0);
  for (uint16_t mode = 0; mode < 8; mode++) {
    CHECK_EQ(vfs_setattr("C:\\ONE.TXT", mode & 4 ? VFS_ATTR_RO : 0), 0);
    DIFF(34, 0x084e, FAR_CDECL, file, mode);
    DIFF(34, 0x084e, FAR_CDECL, none, mode);
    DIFF(34, 0x084e, FAR_CDECL, inside, mode);
  }
  CHECK_EQ(vfs_setattr("C:\\ONE.TXT", 0), 0);

  DIFF(34, 0x08f6, FAR_CDECL, none, other);
  DIFF(34, 0x08f6, FAR_CDECL, file, inside);
  DIFF(34, 0x08f6, FAR_CDECL, file, other);
  CHECK_EQ(CALL16(crt_rename, file, other), 0);
  CHECK_EQ(vfs_getattr("C:\\TWO.TXT", &attribute), 0);
  CHECK(vfs_getattr("C:\\ONE.TXT", &attribute) != 0);
  DIFF(34, 0x0922, FAR_CDECL, file);
  DIFF(34, 0x0922, FAR_CDECL, inside);
  DIFF(34, 0x0922, FAR_CDECL, other);
  CHECK_EQ(CALL16(crt_remove, other), 0);
  CHECK(vfs_getattr("C:\\TWO.TXT", &attribute) != 0);

  DIFF(34, 0x0892, FAR_CDECL, directory);
  DIFF(34, 0x08b6, FAR_CDECL, directory);
  DIFF(34, 0x0884, FAR_CDECL, directory);
  CHECK_EQ(CALL16(crt_mkdir, directory), 0);
  CHECK_EQ(vfs_getattr("C:\\DIR", &attribute), 0);
  DIFF(34, 0x0884, FAR_CDECL, directory);
  DIFF(34, 0x0884, FAR_CDECL, inside);
  DIFF(34, 0x0892, FAR_CDECL, directory);
  CHECK_EQ(CALL16(crt_chdir, directory), 0);
  DIFF(34, 0x08b6, FAR_CDECL, directory); /* the current directory */
  DIFF(34, 0x08b6, FAR_CDECL, wild);
  DIFF(34, 0x08b6, FAR_CDECL, question);
  DIFF(34, 0x0892, FAR_CDECL, root);
  CHECK_EQ(CALL16(crt_chdir, root), 0);
  DIFF(34, 0x08b6, FAR_CDECL, directory);
  CHECK_EQ(CALL16(crt_rmdir, directory), 0);
  CHECK(vfs_getattr("C:\\DIR", &attribute) != 0);
}

static void t_0946(void) {
  uint16_t pattern = put(g_room, "C:\\F*.TST"), found = (uint16_t)(g_room + 100);
  CHECK_EQ(vfs_put("C:\\F1.TST", "1", 1), 0);
  CHECK_EQ(vfs_put("C:\\F2.TST", "22", 2), 0);
  CHECK_EQ(vfs_put("C:\\F3.TST", "333", 3), 0);
  vfs_set_dta(MK_FP(MEM_SEL_DGROUP, g_room + 1000));
  CHECK_EQ((uint16_t)CALL(crt_dos_findfirst, pattern, 0, found), 0);
  for (unsigned i = 0; i < 3; i++) {
    DIFF(34, 0x0946, FAR_CDECL, found);
    CHECK_EQ((uint16_t)CALL(crt_dos_findnext, found) == 0, i < 2);
  }
  CHECK_EQ(vfs_get_dta(), MK_FP(MEM_SEL_DGROUP, g_room + 1000));
}

/* ---- numbers and the date ---- */

static void t_numbers(void) {
  static const char *const texts[] = {"", "0", "12", " \t-345x", "+7", "99999", "-2000000000", "abc", "- 5", "4294967297"};
  static const int years[] = {1980, 1995, 1999, 2000, 2004, 2037};
  for (unsigned i = 0; i < sizeof texts / sizeof texts[0]; i++) DIFF(34, 0x037a, FAR_CDECL, put(g_room, texts[i]));
  for (unsigned i = 0; i < 300; i++) {
    static const uint16_t values[] = {0, 1, 9, 10, 0x7fff, 0x8000, 0xffff, 100};
    static const uint16_t bases[] = {10, 10, 16, 2, 36, 8, 11};
    DIFF(34, 0x037e, FAR_CDECL, i < 56 ? values[i % 8] : (uint16_t)rnd(), (uint16_t)(g_room + rn(2)), i < 56 ? bases[i / 8] : (uint16_t)(2 + rn(35)));
  }
  for (unsigned i = 0; i < 6; i++) {
    rt_clock_set(years[i], 1 + (int)(5 * i) % 12, 1 + (int)(7 * i) % 28, 12, 0, 0);
    DIFF(34, 0x0450, FAR_CDECL, (uint16_t)(g_room + i));
  }
}

/* ---- text ---- */

static uint16_t random_text(uint16_t at, uint16_t longest) {
  static const char letters[] = "aAbBzZ@[`{ \x80\xc1\xff";
  uint16_t n = rn(longest + 1u);
  for (uint16_t i = 0; i < n; i++) DS_B(at + i) = (uint8_t)letters[rn(sizeof letters - 1)];
  DS_B(at + n) = 0;
  return at;
}
/* A copy with the size of some letters changed, sometimes with another end. */
static uint16_t like_text(uint16_t at, uint16_t from) {
  strcpy(LINN(at), LINN(from));
  uint16_t n = (uint16_t)strlen(LINN(at));
  for (uint16_t i = 0; i < n; i++)
    if (rn(2) && ((DS_B(at + i) | 0x20) == 'a' || (DS_B(at + i) | 0x20) == 'z')) DS_B(at + i) ^= 0x20;
  if (rn(2)) random_text((uint16_t)(at + rn(n + 1u)), 3);
  return at;
}

static void t_text(void) {
  static const uint8_t wanted[] = {'a', 'Z', 0, '@', 0xff, 'q'};
  for (unsigned i = 0; i < 400; i++) {
    noise();
    uint16_t a = random_text((uint16_t)(g_room + rn(2)), i % 4 ? 12 : 0), b = (uint16_t)(g_room + 200 + rn(2));
    if (rn(3)) like_text(b, a);
    else random_text(b, 12);
    uint16_t character = (uint16_t)((rnd() & 0xff00) | wanted[rn(6)]);
    DIFF(34, 0x0352, FAR_CDECL, (uint16_t)(g_room + 400), a, rn(16));
    DIFF(34, 0x04b4, FAR_CDECL, a, character);
    DIFF(34, 0x0578, FAR_CDECL, a, character);
    DIFF(34, 0x04de, FAR_CDECL, a, b);
    DIFF(34, 0x0520, FAR_CDECL, a, b, rn(14));
    DIFF(34, 0x05a0, FAR_CDECL, a);
    uint16_t to = (uint16_t)(g_room + 100 + rn(40)), from = (uint16_t)(g_room + 100 + rn(40));
    DIFF(34, 0x05be, FAR_CDECL, to, from, rn(60));
  }
}

/* ---- search and sort ---- */

/* A FAR CDECL function that compares the first signed words of two records and mixes both pointers, in their order, into the word g_calls: a call
 * too many, too few or in another order shows in the memory. */
static uint32_t comparator(void) {
  uint8_t code[] = {0x55, 0x8B, 0xEC, 0x8B, 0x16, 0, 0, 0xD1, 0xC2, 0x03, 0x56, 6, 0xD1, 0xC2, 0x33, 0x56, 8, 0x89, 0x16, 0, 0,
                    0x8B, 0x5E, 6, 0x8B, 0x07, 0x8B, 0x5E, 8, 0x2B, 0x07, 0x5D, 0xCB};
  memcpy(code + 5, &g_calls, 2);
  memcpy(code + 19, &g_calls, 2);
  return MK_FP(harness_alloc_code(code, sizeof code), 0);
}

static void t_sort(void) {
  uint32_t compare = comparator();
  uint16_t table = (uint16_t)(g_room + 16);
  g_crt_stack_end = harness_stack_limit();
  for (unsigned i = 0; i < 300; i++) {
    noise();
    uint16_t size = (uint16_t)(2 + rn(7)), count = i < 6 ? (uint16_t)i : rn(i % 10 == 0 ? 300 : 24), values = (uint16_t)(1 + rn(i % 3 ? 100 : 6));
    for (uint16_t k = 0; k < count; k++) DS_W(table + k * size) = i % 7 == 0 ? k : i % 7 == 1 ? (uint16_t)(count - k) : rn(values);
    DIFF(34, 0x069e, FAR_CDECL, table, count, size, LO(compare), HI(compare));
    CALL(crt_qsort, table, count, size, ARG32(compare));
    for (uint16_t k = 1; k < count; k++) CHECK((int16_t)DS_W(table + (k - 1) * size) <= (int16_t)DS_W(table + k * size));
    for (unsigned k = 0; k < 4; k++) {
      DS_W(g_room) = (uint16_t)(rn(values + 2u) - 1);
      DIFF(34, 0x0606, FAR_CDECL, g_room, table, count, size, LO(compare), HI(compare));
    }
    DIFF(34, 0x07e2, NEAR_REGISTER, (uint16_t)(1 + rn(9)), (uint16_t)rnd(), 1, 2, table, (uint16_t)(rn(4) ? table + 20 : table));
  }
  DIFF(34, 0x069e, FAR_CDECL, table, 5, 0, LO(compare), HI(compare));
}

/* ---- errors ---- */

/* A C function that catches: how often it got to its error path. */
static unsigned catch_error(uint16_t buffer, bool thrown_by_original, uint16_t result) {
  volatile unsigned caught = 0;
  FRAME_ENTER(20);
  uint16_t sp = rt_sp;
  if (CATCH_ERRORS(buffer)) {
    caught++;
    CHECK_EQ(rt_sp, sp);
  } else {
    if (thrown_by_original) (void)CALL_ORIG(34, 0x0825, FAR_CDECL, 2, buffer, result);
    else CALL(crt_longjmp, buffer, result);
    CHECK(false);
  }
  FRAME_LEAVE();
  return caught;
}

static void t_throw(void) {
  uint16_t buffer = (uint16_t)(g_room + 1), thrown_to;
  noise();
  DIFF(34, 0x0800, FAR_CDECL, buffer);
  /* a place at the return address of the throw itself: the original comes back there with the result */
  uint16_t sp = (uint16_t)(harness_stack_top() - 8);
  const uint16_t place[] = {1, 0, 0, sp, HARNESS_THUNK_RET_OFF, MEM_SEL_THUNK};
  memcpy(LINN(buffer), place, sizeof place);
  DIFF(34, 0x0825, FAR_CDECL, buffer, 0);
  DIFF(34, 0x0825, FAR_CDECL, buffer, 5);
  DIFF(34, 0x0825, FAR_CDECL, buffer, 0xffff);
  CHECK(harness_take_throw(&thrown_to));
  CHECK_EQ(thrown_to, buffer);

  rt_ss = MEM_SEL_DGROUP;
  rt_sp = harness_stack_top();
  CHECK_EQ(catch_error(buffer, false, 0xffff), 1);
  CHECK_EQ(catch_error(buffer, true, 0xffff), 1);
  CHECK_EQ(rt_sp, harness_stack_top());
  rt_sp = 0;
}

static int boot(void) {
  FILE *fp = fopen(EXE, "rb");
  long length;
  uint8_t *image;
  if (!fp) return -1;
  fseek(fp, 0, SEEK_END);
  length = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  image = malloc((size_t)length);
  if (!image || fread(image, 1, (size_t)length, fp) != (size_t)length) return -1;
  fclose(fp);
  if (harness_load(EXE) != 0 || user_init() != 0 || kernel_load(image, (size_t)length) != 0) return -1;
  free(image);
  mem_local_init(harness_stack_top(), (uint16_t)(harness_stack_top() + 8192u));
  kernel_register();
  gdi_register();
  user_register();
  toolhelp_win87em_register();
  harness_register("KERNEL", 102, dos_without_end);
  rt_clock_set(1995, 6, 15, 12, 0, 0);
  rt_set_mode(RT_MODE_DECOMP);
  g_calls = LocalAlloc(GMEM_ZEROINIT, 2);
  g_room = LocalAlloc(GMEM_ZEROINIT, ROOM);
  return g_room != 0 ? 0 : -1;
}

int main(void) {
  static const struct { const char *name; void (*run)(void); } tests[] = {
      {"026a", t_026a}, {"00c4", t_00c4}, {"exit", t_exit}, {"001a", t_001a}, {"seek", t_seek}, {"names", t_names},
      {"0946", t_0946}, {"numbers", t_numbers}, {"text", t_text}, {"sort", t_sort}, {"throw", t_throw}};
  const char *only = getenv("LIVE_ONLY");
  if (boot() != 0) {
    fprintf(stderr, "cannot start\n");
    return 1;
  }
#ifdef LIVE_MUTANTS
  for (unsigned m = 0; g_live_mutants[m].what != NULL; m++) {
    fflush(stdout);
    pid_t child = fork();
    if (child == 0) {
      fclose(stderr);
      fclose(stdout);
      alarm(60);
      g_mutant = m + 1;
      for (unsigned i = 0; i < sizeof tests / sizeof tests[0]; i++) tests[i].run();
      _exit(difftest_summary() != 0);
    }
    int status = 0;
    waitpid(child, &status, 0);
    printf("mutant %04x %s %s\n", g_live_mutants[m].off, status == 0 ? "SURVIVED" : "killed", g_live_mutants[m].what);
  }
  return 0;
#endif
  for (unsigned i = 0; i < sizeof tests / sizeof tests[0]; i++)
    if (!only || strstr(only, tests[i].name)) tests[i].run();
  int rc = difftest_summary();
  harness_shutdown();
  return rc | TEST_DONE();
}
