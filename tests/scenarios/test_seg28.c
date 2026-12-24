/* Segment 28 (the custom race wizard: its pages, their drawing and mouse, the attributes and traits of a race) DIFF against the original
 * machine code. The pages are the real dialogs of the game, made with CreateDialog from its templates; the whole wizard is run with answers that a
 * script gives. No test doubles. */
#include "live.h"

#include "runtime/commdlg.h"
#include "runtime/dialog.h"
#include "runtime/vfs.h"

static const LiveTarget targets[] = {{0x0000, 3}, {0x0336, 5}, {0x0c9a, 5}, {0x11a8, 3}, {0x17a6, 2}, {0x1806, 4}, {0x1b44, 5}, {0x1d60, 3},
                                     {0x2116, 4}, {0x21ee, 2}, {0x2200, 3}, {0x2230, 2}, {0x2254, 3}, {0x228c, 5}, {0x2694, 5},
                                     {0x29a4, 5}, {0x2d30, 1}, {0x3278, 1}, {0x36cc, 1}, {0x37ac, 3}, {0x39d8, 2}, {0x3b38, 2}, {0x3b74, 1}, {0x41d4, 1}};

static void play(void) { live_new_game(3, 0, 41); }

enum { LAYOUT = 0x300, TEXT = 0x400, SCRIPT = 0x500, RACE = 0x51b4, STANDARD = 0x0de2, VIEW_ONLY = 0x5504, PAGE = 0x287c, BUTTONS = 0x4dae, FRAME_WINDOW = 0x2806 };
enum { CANCEL = 2, BACK = 1070, NEXT = 1071, FINISH = 1072, HELP = 118 };
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }
static struct Player *race(void) { return (struct Player *)LINN(RACE); }
static uint16_t lo(uint32_t v) { return (uint16_t)v; }
static uint16_t hi(uint32_t v) { return (uint16_t)(v >> 16); }

/* A race that the wizard could have made. */
static void some_race(void)
{
  static const int8_t highest[] = {25, 15, 25, 25, 25, 15, 25, 6}, lowest[] = {7, 5, 5, 5, 5, 2, 5, 0};
  struct Player *r = race();
  memcpy(r, LINN((uint16_t)(STANDARD + rn(7) * sizeof *r)), sizeof *r);
  if (rn(3) == 0) return;
  r->record_flags = (uint8_t)(rn(32) << 3);
  for (unsigned n = 0; n < 8; n++) r->attrs[n] = (int8_t)(lowest[n] + rn(highest[n] - lowest[n] + 1));
  r->attrs[14] = (int8_t)(rn(3) == 0 ? 8 : rn(10));
  r->trait_bits = rnd() & 0x80003fff;
  r->growth_rate = (int8_t)(1 + rn(20));
  for (unsigned n = 0; n < 3; n++) {
    const int low = (int)rn(81), high = low + 20 + (int)rn(81 - low);
    r->env_low[n] = (int8_t)low, r->env_high[n] = (int8_t)high, r->env_center[n] = (int8_t)((low + high) / 2);
    if (rn(5) == 0) r->env_low[n] = 0, r->env_high[n] = 100, r->env_center[n] = 50;
    if (rn(5) == 0) r->env_low[n] = r->env_high[n] = r->env_center[n] = -1;
  }
  if (rn(4) == 0) strcpy((char *)r->name, "Own Race");
}

static void attributes(void)
{
  if (live_want("21ee"))
    for (unsigned n = 0; n < 15; n++) {
      some_race();
      DIFF(28, 0x21ee, FAR_CDECL, RACE, n);
      DIFF(28, 0x21ee, FAR_CDECL, STANDARD + 0xc0 * (n % 7), n);
    }
  if (live_want("2200"))
    for (unsigned i = 0; i < 90; i++) {
      some_race();
      DIFF(28, 0x2200, FAR_CDECL, RACE, i % 15, i % 3 == 2 ? rnd() : rn(40) - 8);
    }
  if (live_want("2230"))
    for (unsigned i = 0; i < 100; i++) {
      race()->trait_bits = i < 50 ? rnd() : 1u << (i % 32);
      DIFF(28, 0x2230, FAR_CDECL, RACE, i % 50);
    }
  if (live_want("2254"))
    for (unsigned i = 0; i < 100; i++) {
      race()->trait_bits = rnd();
      DIFF(28, 0x2254, FAR_CDECL, RACE, i % 50, i / 50);
    }
}

/* ---- the pages ---- */

static uint16_t g_dialog, g_dc;
static void empty_queue(void)
{
  const uint32_t at = MK_FP(MEM_SEL_DGROUP, room(TEXT));
  for (unsigned n = 0; n < 300 && PeekMessage(at, 0, 0, 0, PM_REMOVE); n++) (void)DispatchMessage(at);
}
/* The real dialog of a page, filled in by the original code. */
static void open_page(unsigned page)
{
  static const uint16_t procedures[] = {0x0336, 0x228c, 0x2694, 0x0c9a, 0x1b44, 0x29a4}, templates[] = {0x92, 0x95, 0x96, 0x93, 0x94, 0x97};
  memcpy(race(), LINN(STANDARD), sizeof(struct Player));
  DS_W(0x4ac6) = room(LAYOUT);
  DS_W(VIEW_ONLY) = 0;
  DS_W(PAGE) = (uint16_t)page;
  g_dialog = CreateDialog(DS_W(0x54f4), templates[page - 1], DS_W(FRAME_WINDOW), MK_FP(SEG_SEL(28), procedures[page - 1]));
  CHECK(g_dialog != 0);
  ShowWindow(g_dialog, 1);
  empty_queue();
  g_dc = GetDC(g_dialog);
}
static void close_page(void)
{
  empty_queue();
  ReleaseDC(g_dialog, g_dc);
  DestroyWindow(g_dialog);
  DS_W(VIEW_ONLY) = 0;
}
#define PAGE_1(...) DIFF(28, 0x0336, FAR_PASCAL, g_dialog, __VA_ARGS__)
#define PAGE_2(...) DIFF(28, 0x228c, FAR_PASCAL, g_dialog, __VA_ARGS__)
#define PAGE_3(...) DIFF(28, 0x2694, FAR_PASCAL, g_dialog, __VA_ARGS__)
#define PAGE_4(...) DIFF(28, 0x0c9a, FAR_PASCAL, g_dialog, __VA_ARGS__)
#define PAGE_5(...) DIFF(28, 0x1b44, FAR_PASCAL, g_dialog, __VA_ARGS__)
#define PAGE_6(...) DIFF(28, 0x29a4, FAR_PASCAL, g_dialog, __VA_ARGS__)
/* What every page answers in the same way. */
#define COMMON(TO, first, last)                                                                                             \
  do {                                                                                                                      \
    static const uint16_t closing[] = {CANCEL, BACK, NEXT, FINISH, HELP, 5};                                                \
    TO(WM_ERASEBKGND, g_dc, 0, 0);                                                                                          \
    TO(WM_CLOSE, 0, 0, 0);                                                                                                  \
    TO(WM_TIMER, 0, 0, 0);                                                                                                  \
    TO(WM_GETDLGCODE, 0, 0, 0);                                                                                             \
    for (unsigned id = (first); id <= (last); id++) TO(WM_CTLCOLOR, g_dc, 3, GetDlgItem(g_dialog, (int16_t)id));             \
    TO(WM_CTLCOLOR, g_dc, 3, 0x7777);                                                                                       \
    TO(WM_CTLCOLOR, g_dc, 6, 0x7777);                                                                                       \
    for (unsigned n = 0; n < 6; n++) TO(WM_COMMAND, closing[n], 0, 0);                                                      \
  } while (0)
/* A point in a rectangle of DGROUP, y in the high word. */
static uint32_t inside(uint16_t rect)
{
  const int16_t left = (int16_t)DS_W(rect), top = (int16_t)DS_W(rect + 2), right = (int16_t)DS_W(rect + 4), bottom = (int16_t)DS_W(rect + 6);
  return (uint32_t)(uint16_t)(top + (int)rn((unsigned)(bottom > top ? bottom - top : 1))) << 16 |
         (uint16_t)(left + (int)rn((unsigned)(right > left ? right - left : 1)));
}
static uint32_t in_button(unsigned n) { return inside((uint16_t)(room(LAYOUT) + 8 * n)); }
/* The mouse stays at a place, or goes to others, before its button comes up. The clock
 * stands still, so a button acts once and does not repeat. */
static void hold_mouse(uint32_t at, unsigned moves, bool wander)
{
  empty_queue();
  for (unsigned k = 0; k < moves; k++) {
    if (wander) at = (at & 0xffff0000) | (uint16_t)rn(400);
    PostMessage(g_dialog, WM_MOUSEMOVE, 1, at);
  }
  PostMessage(g_dialog, WM_LBUTTONUP, 0, at);
}

static void names_page(void)
{
  if (!live_want("0336")) return;
  open_page(1);
  COMMON(PAGE_1, 270, 279);
  for (unsigned i = 0; i < 40; i++) {
    some_race();
    race()->password = i % 3 == 1 ? 0x1234 : 0;
    if (i % 4 == 1) race()->name[0] = 0;
    DS_W(VIEW_ONLY) = i % 5 == 4;
    DS_B(0x80) = (uint8_t)(i % 3 == 0 ? DS_B(0x80) | 8 : DS_B(0x80) & ~8);
    DS_W(0x14c) = i % 6 == 0 ? 0 : 1;
    const uint16_t list = GetDlgItem(g_dialog, 2074);
    SendMessage(list, CB_RESETCONTENT, 0, 0);
    /* the controls show the race before the comparison, so that both runs draw over the same picture of them */
    for (unsigned n = 0; n < 2; n++) (void)rt_call_orig(28, 0x0336, FAR_PASCAL, 5, g_dialog, WM_INITDIALOG, 0, 0, 0);
    if (i % 4 == 1) race()->name[0] = 0;
    PAGE_1(WM_INITDIALOG, 0, 0, 0);
    for (unsigned id = 271; id <= 278; id++) CheckDlgButton(g_dialog, (int16_t)id, 0);
    if (i % 9) CheckDlgButton(g_dialog, (int16_t)(271 + i % 8), 1);
    InvalidateRect(g_dialog, 0, 1);
    PAGE_1(WM_PAINT, 0, 0, 0);
    empty_queue();
    strcpy((char *)LINN(room(TEXT)), i % 2 ? "secret" : "");
    SetDlgItemText(g_dialog, 269, MK_FP(MEM_SEL_DGROUP, room(TEXT)));
    SendMessage(list, CB_SETCURSEL, (uint16_t)rn(5), 0);
    const uint16_t view = DS_W(VIEW_ONLY);
    PAGE_1(WM_LBUTTONDOWN, 1, 200, 200);
    for (unsigned k = 0; k < 2; k++) {
      const uint32_t at = inside(k ? 0x59f0 : 0x59e8);
      hold_mouse(at, rn(6), false);
      PAGE_1(k ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN, 1, hi(at), lo(at));
    }
    DS_W(VIEW_ONLY) = view;
    if (i % 3) {
      strcpy((char *)LINN(room(TEXT)), i % 3 == 1 ? "Insectoid" : "Nobody");
      SetDlgItemText(g_dialog, 268, MK_FP(MEM_SEL_DGROUP, room(TEXT)));
    }
    PAGE_1(WM_COMMAND, 270 + i % 10, 0, 0);
    PAGE_1(WM_COMMAND, 271 + i % 8, i % 4 == 0, 0);
    PAGE_1(WM_COMMAND, i % 4 == 0 ? CANCEL : BACK + i % 3, 0, 0);
  }
  close_page();
}
static void primary_traits_page(void)
{
  if (!live_want("228c")) return;
  open_page(2);
  COMMON(PAGE_2, 270, 281);
  for (unsigned i = 0; i < 24; i++) {
    some_race();
    race()->attrs[14] = (int8_t)(i % 10);
    DS_W(0x267a) = (uint16_t)(13 + i % 4);
    InvalidateRect(g_dialog, 0, 1);
    PAGE_2(WM_PAINT, 0, 0, 0);
    empty_queue();
    PAGE_2(WM_INITDIALOG, 0, 0, 0);
    PAGE_2(WM_COMMAND, 270 + i % 12, 0, 0);
    PAGE_2(WM_COMMAND, 271 + i % 10, 1, 0);
  }
  DS_W(0x267a) = 13;
  DS_W(VIEW_ONLY) = 1;
  (void)rt_call_orig(28, 0x228c, FAR_PASCAL, 5, g_dialog, WM_INITDIALOG, 0, 0, 0);
  PAGE_2(WM_INITDIALOG, 0, 0, 0);
  close_page();
}
static void lesser_traits_page(void)
{
  if (!live_want("2694")) return;
  open_page(3);
  COMMON(PAGE_3, 290, 305);
  for (unsigned i = 0; i < 32; i++) {
    some_race();
    DS_W(0x5a5a) = (uint16_t)(i % 14);
    DS_W(0x267a) = (uint16_t)(13 + i % 4);
    InvalidateRect(g_dialog, 0, 1);
    PAGE_3(WM_PAINT, 0, 0, 0);
    empty_queue();
    PAGE_3(WM_INITDIALOG, 0, 0, 0);
    CheckDlgButton(g_dialog, (int16_t)(290 + i % 16), (uint16_t)rn(2));
    PAGE_3(WM_COMMAND, 290 + i % 16, 0, 0);
  }
  DS_W(0x267a) = 13;
  DS_W(VIEW_ONLY) = 1;
  (void)rt_call_orig(28, 0x2694, FAR_PASCAL, 5, g_dialog, WM_INITDIALOG, 0, 0, 0);
  PAGE_3(WM_INITDIALOG, 0, 0, 0);
  close_page();
}
/* The mouse pointer over a button of the page, for WM_SETCURSOR. */
static void point_at(uint32_t at)
{
  DS_D(room(TEXT)) = at;
  ClientToScreen(g_dialog, MK_FP(MEM_SEL_DGROUP, room(TEXT)));
  rt_input_mouse((int16_t)DS_W(room(TEXT)), (int16_t)DS_W(room(TEXT) + 2), 0, 0);
  empty_queue();
}
static void environment_page(void)
{
  if (!live_want("0c9a") && !live_want("11a8") && !live_want("17a6") && !live_want("1806")) return;
  open_page(4);
  if (live_want("0c9a")) {
    COMMON(PAGE_4, 290, 294);
    for (unsigned i = 0; i < 24; i++) {
      some_race();
      DS_W(0x267a) = (uint16_t)(13 + i % 4);
      PAGE_4(WM_INITDIALOG, 0, 0, 0);
      (void)rt_call_orig(28, 0x0c9a, FAR_PASCAL, 5, g_dialog, WM_INITDIALOG, 0, 0, 0);
      InvalidateRect(g_dialog, 0, 1);
      PAGE_4(WM_PAINT, 0, 0, 0);
      empty_queue();
      CheckDlgButton(g_dialog, (int16_t)(291 + i % 3), (uint16_t)rn(2));
      PAGE_4(WM_COMMAND, 290 + i % 5, 0, 0);
      const uint32_t at = i % 6 == 5 ? 0x00010001 : in_button(i % 17);
      point_at(at);
      PAGE_4(WM_SETCURSOR, g_dialog, WM_MOUSEMOVE, 1);
      hold_mouse(at, 1, false);
      PAGE_4(i % 2 ? WM_LBUTTONDOWN : WM_LBUTTONDBLCLK, 1, hi(at), lo(at));
    }
    DS_W(0x267a) = 13;
    DS_W(VIEW_ONLY) = 1;
    (void)rt_call_orig(28, 0x0c9a, FAR_PASCAL, 5, g_dialog, WM_INITDIALOG, 0, 0, 0);
    PAGE_4(WM_INITDIALOG, 0, 0, 0);
    DS_W(VIEW_ONLY) = 0;
  }
  if (live_want("11a8"))
    for (unsigned i = 0; i < 80; i++) {
      static const uint16_t parts[] = {0xffff, 1, 2, 4, 8, 0xff01, 0xff02, 0xff04};
      some_race();
      if (i % 10 == 9) memset(race()->env_low, i % 20 == 9 ? 0 : -1, 3), memset(race()->env_high, i % 20 == 9 ? 100 : -1, 3);
      if (i % 10 == 8) race()->env_low[2] = 0, race()->env_high[2] = 98, race()->env_low[0] = race()->env_low[1] = 0, race()->env_high[0] = race()->env_high[1] = 100;
      DS_W(0x2882) = (uint16_t)(i % 7 == 0 ? 0 : 0xffff);
      DS_W(VIEW_ONLY) = i % 6 == 5;
      DIFF(28, 0x11a8, FAR_CDECL, g_dialog, i % 4 == 3 ? 0 : g_dc, parts[i % 8]);
    }
  DS_W(VIEW_ONLY) = 0;
  if (live_want("17a6"))
    for (unsigned i = 0; i < 60; i++) {
      some_race();
      const uint32_t at = i % 10 == 9 ? rnd() & 0x00ff00ff : in_button(i % 17);
      DS_W(PAGE) = i % 12 == 11 ? 5 : 4;
      DS_W(VIEW_ONLY) = i % 15 == 14;
      DIFF(28, 0x17a6, FAR_CDECL, lo(at), hi(at));
      DS_W(PAGE) = 4;
    }
  DS_W(VIEW_ONLY) = 0;
  if (live_want("1806"))
    for (unsigned i = 0; i < 170; i++) {
      some_race();
      const unsigned button = i % 17;
      uint32_t at = i % 40 == 39 ? 0x00010001 : in_button(button);
      hold_mouse(at, 1 + rn(5), button % 5 == 1 && button < 15);
      DIFF(28, 0x1806, FAR_CDECL, g_dialog, lo(at), hi(at), i / 17 % 2 ? MK_SHIFT | 1 : 1);
    }
  close_page();
}
static void production_page(void)
{
  if (!live_want("1b44") && !live_want("1d60") && !live_want("2116")) return;
  open_page(5);
  (void)rt_call_orig(28, 0x1d60, FAR_CDECL, 3, g_dialog, g_dc, 0xffff); /* the places of the buttons */
  if (live_want("1b44")) {
    COMMON(PAGE_5, 290, 292);
    for (unsigned i = 0; i < 24; i++) {
      some_race();
      EnableWindow(GetDlgItem(g_dialog, 291), 1);
      (void)rt_call_orig(28, 0x1b44, FAR_PASCAL, 5, g_dialog, WM_INITDIALOG, 0, 0, 0);
      PAGE_5(WM_INITDIALOG, 0, 0, 0);
      InvalidateRect(g_dialog, 0, 1);
      PAGE_5(WM_PAINT, 0, 0, 0);
      empty_queue();
      CheckDlgButton(g_dialog, 291, (uint16_t)rn(2));
      PAGE_5(WM_COMMAND, 291 + i % 3 / 2, 0, 0);
      const uint32_t at = i % 6 == 5 ? 0x00010001 : in_button(i % 14);
      point_at(at);
      PAGE_5(WM_SETCURSOR, g_dialog, WM_MOUSEMOVE, 1);
      hold_mouse(at, 1, false);
      PAGE_5(i % 2 ? WM_LBUTTONDOWN : WM_LBUTTONDBLCLK, 1, hi(at), lo(at));
    }
    DS_W(VIEW_ONLY) = 1;
    PAGE_5(WM_INITDIALOG, 0, 0, 0);
    DS_W(VIEW_ONLY) = 0;
  }
  if (live_want("1d60"))
    for (unsigned i = 0; i < 60; i++) {
      some_race();
      DS_W(0x267a) = (uint16_t)(13 + i % 4);
      DS_W(VIEW_ONLY) = i % 6 == 5;
      DIFF(28, 0x1d60, FAR_CDECL, g_dialog, i % 4 == 3 ? 0 : g_dc, i % 3 ? i % 8 : 0xffff);
    }
  DS_W(0x267a) = 13;
  DS_W(VIEW_ONLY) = 0;
  if (live_want("2116"))
    for (unsigned i = 0; i < 84; i++) {
      some_race();
      uint32_t at = i % 20 == 19 ? 0x00010001 : in_button(i % 14);
      hold_mouse(at, 1 + rn(5), false);
      DIFF(28, 0x2116, FAR_CDECL, g_dialog, lo(at), hi(at), i / 14 % 2 ? MK_SHIFT | 1 : 1);
    }
  close_page();
}
static void research_page(void)
{
  if (!live_want("29a4") && !live_want("36cc") && !live_want("37ac") && !live_want("3b38")) return;
  open_page(6);
  if (live_want("29a4")) {
    COMMON(PAGE_6, 270, 291);
    for (unsigned i = 0; i < 38; i++) {
      some_race();
      race()->attrs[14] = (int8_t)(i % 10);
      DS_W(0x267a) = (uint16_t)(13 + i % 4);
      InvalidateRect(g_dialog, 0, 1);
      PAGE_6(WM_PAINT, 0, 0, 0);
      empty_queue();
      /* the controls show the race before the comparison, so that both runs draw over the same picture of them */
      (void)rt_call_orig(28, 0x29a4, FAR_PASCAL, 5, g_dialog, WM_INITDIALOG, 0, 0, 0);
      PAGE_6(WM_INITDIALOG, 0, 0, 0);
      PAGE_6(WM_COMMAND, 270 + i % 20, 0, 0);
      PAGE_6(WM_COMMAND, 271 + i % 18, 1, 0);
      CheckDlgButton(g_dialog, 291, (uint16_t)rn(2));
      PAGE_6(WM_COMMAND, 291, i % 2, 0);
    }
    DS_W(0x267a) = 13;
    DS_W(VIEW_ONLY) = 1;
    (void)rt_call_orig(28, 0x29a4, FAR_PASCAL, 5, g_dialog, WM_INITDIALOG, 0, 0, 0);
    PAGE_6(WM_INITDIALOG, 0, 0, 0);
    DS_W(VIEW_ONLY) = 0;
  }
  if (live_want("36cc"))
    for (unsigned i = 0; i < 5; i++) {
      ValidateRect(g_dialog, 0);
      DIFF(28, 0x36cc, FAR_CDECL, i % 2 ? g_dialog : DS_W(FRAME_WINDOW));
    }
  if (live_want("37ac"))
    for (unsigned i = 0; i < 24; i++) {
      some_race();
      if (i % 4 == 3) race()->growth_rate = 20, race()->attrs[0] = 7; /* too few points */
      DS_W(0x267a) = (uint16_t)(13 + i % 4);
      GetClientRect(g_dialog, MK_FP(MEM_SEL_DGROUP, room(TEXT)));
      DIFF(28, 0x37ac, FAR_CDECL, g_dc, room(TEXT), i % 3 == 2 ? STANDARD + 0xc0 * (i % 7) : i % 3 ? RACE : 0);
    }
  DS_W(0x267a) = 13;
  if (live_want("3b38"))
    for (unsigned i = 0; i < 12; i++) {
      DS_W(VIEW_ONLY) = i / 6;
      DIFF(28, 0x3b38, FAR_CDECL, g_dialog, i % 6 + 1);
    }
  close_page();
}

/* ---- what a race costs, a random race ---- */

static void points(void)
{
  if (live_want("41d4"))
    for (unsigned i = 0; i < 40; i++) {
      struct Player *row = (struct Player *)LINN((uint16_t)(DS_PLAYERS + 0xc0 * (i % 3)));
      const int8_t trait = row->attrs[14], growth = row->growth_rate;
      row->attrs[14] = (int8_t)(i % 4 == 0 ? 0 : rn(10));
      row->growth_rate = (int8_t)(i < 4 ? -1 : 1 + rn(20));
      DIFF(28, 0x41d4, FAR_CDECL, i % 3);
      row->attrs[14] = trait, row->growth_rate = growth;
    }
  if (live_want("3278"))
    for (unsigned i = 0; i < 30; i++) {
      some_race();
      if (i % 5 == 1) memset(race()->env_center, -1, 9);
      if (i % 5 == 2) race()->trait_bits |= 2;
      DIFF(28, 0x3278, FAR_CDECL, i % 5 == 4 ? DS_PLAYERS : RACE);
    }
  if (live_want("2d30"))
    for (unsigned i = 0; i < 260; i++) {
      some_race();
      struct Player *r = race();
      if (i < 7) memcpy(r, LINN((uint16_t)(STANDARD + 0xc0 * i)), sizeof *r);
      if (i % 3) r->env_low[0] = r->env_low[1] = r->env_high[0] = r->env_high[1] = r->env_center[0] = r->env_center[1] = -1; /* quick to rate */
      if (i >= 20 && i < 45) r->growth_rate = (int8_t)(i - 21);
      if (i % 4 == 1) r->attrs[14] = (int8_t)(i / 4 % 10);
      if (i % 4 == 2) /* the same cost in most fields */
        for (unsigned n = 8; n < 14; n++) r->attrs[n] = (int8_t)(rn(6) ? i / 4 % 3 : 1);
      if (i % 4 == 3) r->trait_bits = 1u << (i / 4 % 32) | (i % 8 == 3 ? 0x25a0u : 0x2f00u);
      if (i % 5 == 1) r->attrs[0] = (int8_t)(7 + i / 5 % 6);
      if (i % 5 == 2) r->attrs[1] = r->attrs[3] = (int8_t)(i / 5 % 12), r->attrs[2] = 25;
      if (i % 5 == 3) r->attrs[3] = (int8_t)(16 + i / 5 % 10), r->attrs[1] = (int8_t)(5 + i / 5 % 11);
      if (i % 10 == 4) r->attrs[0] = 30; /* above the limit */
      DIFF(28, 0x2d30, FAR_CDECL, RACE);
    }
  if (live_want("3b74"))
    for (unsigned i = 0; i < 30; i++) {
      some_race();
      strcpy((char *)race()->name, i % 2 ? "Random" : "Mine");
      (void)rt_call_orig(8, 0x8672, FAR_CDECL, 2, 1000 + 37 * i, 0);
      DIFF(28, 0x3b74, FAR_CDECL, RACE);
    }
  if (live_want("3b74")) { /* 251 steps are not enough for this one */
    enum { HOPELESS = 275 };
    memcpy(race(), LINN(STANDARD), sizeof(struct Player));
    strcpy((char *)race()->name, "Mine");
    (void)rt_call_orig(8, 0x8672, FAR_CDECL, 2, HOPELESS, 0);
    DIFF(28, 0x3b74, FAR_CDECL, RACE);
  }
}

/* ---- the whole wizard ---- */

/* Every time the game waits, the next command of the script goes to the dialog that is open; after its end everything is cancelled. The place in
 * the script is kept in emulated memory, so that both runs of a DIFF read it from the start. */
static bool follow_script(void)
{
  HWND16 box;
  int count, first;
  RECT16 places[3], icon, text;
  uint16_t ids[3];
  if (user_msgbox_info(&box, &count, places, ids, &first, &icon, &text)) return PostMessage(box, WM_KEYDOWN, VK_RETURN, 0) != 0;
  const uint16_t window = commdlg_active_dialog() != 0 ? commdlg_active_dialog() : GetActiveWindow();
  uint16_t command = DS_W(room((uint16_t)(SCRIPT + 2 + 2 * DS_W(room(SCRIPT)))));
  if (command == 0) command = CANCEL;
  else DS_W(room(SCRIPT))++;
  return window != 0 && PostMessage(window, WM_COMMAND, command, 0) != 0;
}
static void wizard(void)
{
  static const uint16_t scripts[][16] = {
      {CANCEL},
      {NEXT, CANCEL},
      {NEXT, NEXT, CANCEL},
      {NEXT, NEXT, NEXT, CANCEL},
      {NEXT, NEXT, NEXT, NEXT, CANCEL},
      {NEXT, NEXT, NEXT, NEXT, NEXT, CANCEL},
      {BACK, BACK, NEXT, NEXT, BACK, NEXT, NEXT, BACK, NEXT, NEXT, BACK, NEXT, NEXT, BACK, CANCEL},
      {FINISH, IDOK, IDOK},
      {FINISH, IDOK, CANCEL, CANCEL},
      {FINISH, CANCEL, CANCEL},
      {NEXT, FINISH, IDOK, IDOK},
      {NEXT, NEXT, FINISH, IDOK, IDOK},
      {NEXT, NEXT, NEXT, FINISH, IDOK, IDOK},
      {NEXT, NEXT, NEXT, NEXT, FINISH, IDOK, IDOK},
      {NEXT, NEXT, NEXT, NEXT, NEXT, FINISH, IDOK, IDOK},
  };
  enum { SCRIPTS = sizeof scripts / sizeof scripts[0] };
  if (!live_want("0000")) return;
  user_wait_hook = follow_script;
  for (unsigned i = 0; i < 3 * SCRIPTS; i++) {
    const unsigned kind = i / SCRIPTS; /* a good race, one that costs too much, only a view */
    memcpy(race(), LINN(STANDARD), sizeof(struct Player));
    DS_B(0x1444) = 0;
    if (i % 2) strcpy((char *)LINN(0x1444), "mine.r2");
    if (kind == 1) {
      race()->growth_rate = 20;
      race()->attrs[8] = race()->attrs[9] = race()->attrs[10] = 2;
      strcpy((char *)race()->name, "Greedy"); /* an own race: page 1 keeps its numbers */
    }
    DS_W(room(SCRIPT)) = 0;
    memcpy(LINN(room(SCRIPT + 2)), scripts[i % SCRIPTS], sizeof scripts[0]);
    if (kind == 0) { /* the file exists in both runs */
      (void)rt_call_orig(28, 0x0000, FAR_CDECL, 3, DS_W(FRAME_WINDOW), 0, 0);
      memcpy(race(), LINN(STANDARD), sizeof(struct Player));
      DS_W(room(SCRIPT)) = 0;
      DS_B(0x1444) = 0;
      if (i % 2) strcpy((char *)LINN(0x1444), "mine.r2");
    }
    DIFF(28, 0x0000, FAR_CDECL, DS_W(FRAME_WINDOW), kind == 2, 0);
  }
  user_wait_hook = NULL;
}

static void save(void)
{
  static const uint16_t scripts[][4] = {{IDOK}, {CANCEL}, {IDOK, IDOK}};
  if (!live_want("39d8")) return;
  user_wait_hook = follow_script;
  for (unsigned i = 0; i < 12; i++) {
    strcpy((char *)LINN(room(TEXT)), i % 4 == 3 ? "other" : "mine.r1");
    for (unsigned run = 0; run < 2; run++) { /* the file exists in both runs of the comparison */
      some_race();
      DS_W(room(SCRIPT)) = 0;
      memcpy(LINN(room(SCRIPT + 2)), scripts[i % 3], sizeof scripts[0]);
      if (run == 0) (void)rt_call_orig(28, 0x39d8, FAR_CDECL, 2, room(TEXT), RACE);
    }
    DIFF(28, 0x39d8, FAR_CDECL, i % 5 == 4 ? 0 : room(TEXT), RACE);
  }
  /* no file handle is left, so the file cannot be made */
  uint16_t handles[256];
  unsigned count = 0;
  while (count < 256 && vfs_open("mine.r1", VFS_READ, 0, &handles[count]) == 0) count++;
  CHECK(count > 0 && count < 256);
  strcpy((char *)LINN(room(TEXT)), "fresh.r1");
  DS_W(room(SCRIPT)) = 0;
  memcpy(LINN(room(SCRIPT + 2)), scripts[2], sizeof scripts[0]);
  DIFF(28, 0x39d8, FAR_CDECL, room(TEXT), RACE);
  while (count > 0) vfs_close(handles[--count]);
  user_wait_hook = NULL;
}

static void scenarios(void)
{
  attributes();
  names_page();
  primary_traits_page();
  lesser_traits_page();
  environment_page();
  production_page();
  research_page();
  points();
  wizard();
  save();
}

int main(void) { return live_main(28, targets, sizeof targets / sizeof targets[0], play, scenarios); }
