/* Segment 8 (random numbers, the file cipher, packed strings, numbers as text, text and rectangles) DIFF against the original machine code.
 * The game is started and plays two turns, so that its window, fonts, brushes and files are there (see live.h); no test doubles. */
#include "live.h"

#include "runtime/dialog.h"

static const LiveTarget targets[] = {
    {0x0000, 4}, {0x8654, 0}, {0x8672, 2}, {0x86cc, 2}, {0x8730, 1}, {0x882e, 5}, {0x8970, 2}, {0x8994, 4}, {0x89aa, 6}, {0x8a1e, 0},
    {0x8ae6, 2}, {0x8b46, 2}, {0x8b56, 1}, {0x8c92, 2}, {0x8d94, 2}, {0x8dc0, 2}, {0x8df4, 1}, {0x8ef0, 2}, {0x8f18, 3}, {0x8f42, 3},
    {0x8ff4, 3}, {0x9072, 5}, {0x90b0, 6}, {0x90fe, 10}, {0x9286, 2}, {0x92a4, 2}, {0x92f4, 2}, {0x9318, 4}, {0x9398, 6}, {0x9482, 4},
    {0x96e6, 3}, {0x9700, 3}, {0x971a, 3}, {0x97a2, 3}, {0x9874, 7},
    {0x9958, 3}, {0x9aea, 9}, {0x9b74, 1}, {0x9cbe, 5}, {0xa2c6, 1}, {0xa30c, 1}, {0xa352, 2}, {0xa42e, 3}, {0xa4ae, 2}, {0xa542, 1},
    {0xa57e, 5}, {0xa666, 6}, {0xa77e, 1}, {0xa842, 1}, {0xa8b0, 2}, {0xa910, 1}, {0xa9d2, 0}, {0xaa22, 2}, {0xaa4e, 12}, {0xaad8, 5},
    {0xad28, 1}, {0xadc4, 5}, {0xae30, 11}, {0xb168, 2}, {0xb1ec, 0}, {0xb28a, 1}, {0xb2ea, 5}, {0xb49e, 5}, {0xb6b6, 0}, {0xb8cc, 0},
    {0xb8f6, 0}, {0xb90e, 1}, {0xb96a, 5}, {0xba82, 3}, {0xbc50, 4}, {0xbc98, 1}, {0xbd02, 4}, {0xbdc8, 3},
};

static uint16_t g_window, g_dc;
static void play(void)
{
  live_new_game(3, 0, 77);
  live_play_turns(3, 2);
}

/* Room in DGROUP for the arguments, in the block of live.h. */
enum { TEXT = 0, POINTS = 0x200, WORDS = 0x300, RECT = 0x400 };
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }
static uint16_t put_text(const char *text)
{
  strcpy((char *)LINN(room(TEXT)), text);
  return room(TEXT);
}
static uint16_t put_rect(int left, int top, int right, int bottom)
{
  *(RECT16 *)LINN(room(RECT)) = (RECT16){(int16_t)left, (int16_t)top, (int16_t)right, (int16_t)bottom};
  return room(RECT);
}
/* Words of random length with spaces between them, some of them doubled. */
static uint16_t put_words(unsigned count)
{
  char text[0x1f0];
  unsigned n = 0;
  if (rn(4) == 0) text[n++] = ' ';
  for (unsigned w = 0; w < count && n < 0x1c0; w++) {
    for (unsigned k = 1 + rn(rn(6) == 0 ? 25 : 8); k > 0; k--) text[n++] = (char)('a' + rn(26));
    for (unsigned k = rn(5) == 0 ? 2 + rn(3) : w + 1 < count || rn(4) == 0; k > 0; k--) text[n++] = ' ';
  }
  text[n] = 0;
  return put_text(text);
}

static void random_and_cipher(void)
{
  static const uint32_t seeds[] = {0, 1, 53667, 53668, 53669, 52774, 0x7fffffaa, 0x7fffff06, 0x7fffffff, 0x80000000, 0xffffffff, 12345};
  for (unsigned i = 0; i < 60; i++) {
    uint32_t a = i < 12 ? seeds[i] : rnd(), b = i < 12 ? seeds[11 - i] : rnd();
    DS_D(0x151e) = a, DS_D(0x1522) = b, DS_D(0x24e8) = a, DS_D(0x24ec) = b;
    if (live_want("8730")) DIFF(8, 0x8730, FAR_CDECL, i % 4 == 0 ? (uint16_t)rnd() : rn(1000));
    if (live_want("8a1e")) DIFF(8, 0x8a1e, FAR_CDECL);
    DS_W(0x1526) = (uint16_t)rn(4);
    if (live_want("0000")) DIFF(8, 0x0000, FAR_CDECL, (uint16_t)a, (uint16_t)(a >> 16), (uint16_t)b, (uint16_t)(b >> 16));
    DS_W(0x1526) = (uint16_t)(1 + rn(3));
    for (unsigned k = 0; k < 8; k++) DS_D((uint16_t)(0x541c + 4 * k)) = rnd();
    if (live_want("8654")) DIFF(8, 0x8654, FAR_CDECL);
    uint32_t same = i < 20 ? rn(64) * 65 : i < 40 ? (rn(128) * 129) ^ (0x5c << 7 | 0x35) : a;
    if (live_want("8672")) DIFF(8, 0x8672, FAR_CDECL, (uint16_t)same, (uint16_t)(same >> 16));
    if (live_want("86cc")) DIFF(8, 0x86cc, FAR_CDECL, (uint16_t)same, (uint16_t)(same >> 16));
    if (live_want("8970")) DIFF(8, 0x8970, FAR_CDECL, room(POINTS), room(POINTS + 8));
    if (live_want("8994")) DIFF(8, 0x8994, FAR_CDECL, (uint16_t)a, (uint16_t)(a >> 16), (uint16_t)b, (uint16_t)(b >> 16));
    if (live_want("89aa")) DIFF(8, 0x89aa, FAR_CDECL, (uint16_t)rnd(), (uint16_t)rnd(), (uint16_t)rnd(), rn(400), rn(17), i % 9 == 0 ? 0xffc0 : rn(2));
    put_words(30);
    if (live_want("8ae6")) DIFF(8, 0x8ae6, FAR_CDECL, room(TEXT), i < 10 ? i : rn(400));
    DS_D(room(WORDS)) = i % 5 == 0 ? 0x7fff8000 : rnd();
    if (live_want("8b46")) DIFF(8, 0x8b46, FAR_CDECL, room(WORDS), room(WORDS + 2));
  }
}

/* Answers the message box on the screen. */
static bool press_enter(void)
{
  HWND16 box;
  int buttons, first;
  RECT16 places[3], icon, text;
  uint16_t ids[3];
  if (!user_msgbox_info(&box, &buttons, places, ids, &first, &icon, &text)) return false;
  return PostMessage(box, WM_KEYDOWN, VK_RETURN, 0) != 0;
}

static void strings(void)
{
  if (live_want("8b56")) {
    for (unsigned n = 0; n < 1003; n += n < 70 ? 1 : 7) DIFF(8, 0x8b56, FAR_CDECL, n);
    DIFF(8, 0x8b56, FAR_CDECL, 999);
    DS_B(0x1528) = 5;
    DIFF(8, 0x8b56, FAR_CDECL, 5);
    DS_B(0x1528) = 0xff;
  }
  if (live_want("8df4")) {
    for (unsigned n = 0; n < 1300; n += n < 70 ? 1 : 9) DIFF(8, 0x8df4, FAR_CDECL, n);
    DS_B(0x1530) = 5;
    DIFF(8, 0x8df4, FAR_CDECL, 5);
    DS_B(0x1530) = 0xff;
  }
  if (live_want("8dc0"))
    for (unsigned n = 0; n < 1300; n += 41) DIFF(8, 0x8dc0, FAR_CDECL, n, room(TEXT));
  if (live_want("8d94")) {
    user_wait_hook = press_enter;
    for (unsigned n = 0; n < 6; n++) DIFF(8, 0x8d94, FAR_CDECL, 40 + 13 * n, n);
    user_wait_hook = NULL;
  }
}

static void numbers(void)
{
  static const int32_t some[] = {0, 1, -1, 9, 10, 99, 100, 999, 1000, 9999, 10000, 10499, 10500, 99999, 100000, 998500, 999499, 999500, 999999, 1000000,
                                 1499999, 1500000, 999499999, 999500000, 2147483647, -5, -12, -123, -1234, -12345, -123456, -1234567, INT32_MIN};
  for (unsigned i = 0; i < 80; i++) {
    uint32_t v = i < sizeof some / sizeof some[0] ? (uint32_t)some[i] : rnd() >> rn(32);
    DS_D(room(WORDS)) = rn(2);
    if (live_want("8ef0")) DIFF(8, 0x8ef0, FAR_CDECL, (uint16_t)v, i % 3 == 0 ? 0 : room(WORDS));
    if (live_want("8f18")) DIFF(8, 0x8f18, FAR_CDECL, (uint16_t)v, (uint16_t)(v >> 16), room(WORDS));
    if (live_want("8f42")) DIFF(8, 0x8f42, FAR_CDECL, (uint16_t)v, (uint16_t)(v >> 16), room(WORDS));
    if (live_want("8ff4")) DIFF(8, 0x8ff4, FAR_CDECL, room(TEXT), (uint16_t)v, (uint16_t)(v >> 16));
  }
}

static void texts(void)
{
  for (unsigned i = 0; i < 120; i++) {
    uint16_t text = i % 10 == 0 ? put_text(i % 20 == 0 ? "" : "   ") : put_words(1 + rn(20)), length = (uint16_t)strlen((const char *)LINN(text));
    uint16_t some = rn(2) || length == 0 ? 0 : (uint16_t)rn(length + 1u);
    DS_W(room(WORDS)) = (uint16_t)(20 + rn(60));
    DS_W(room(WORDS + 2)) = (uint16_t)(10 + rn(60));
    DS_W(room(WORDS + 4)) = (uint16_t)rn(200);
    if (live_want("9072")) DIFF(8, 0x9072, FAR_CDECL, g_dc, 100 + rn(50), 20, text, some);
    if (live_want("90b0")) DIFF(8, 0x90b0, FAR_CDECL, g_dc, room(WORDS), 20, text, some, rn(2));
    if (live_want("9318")) DIFF(8, 0x9318, FAR_CDECL, g_dc, put_rect(rn(20), rn(20), 100 + rn(300), 40 + rn(50)), text, rn(4) == 0 ? 0xffff : some);
    if (live_want("9398")) DIFF(8, 0x9398, FAR_CDECL, g_dc, 200 + rn(100), 30, text, rn(5) == 0 ? 0xffff : some, rn(5) == 0 ? 0 : rn(5) == 0 ? 0xfff6 : rn(200));
    if (live_want("90fe"))
      DIFF(8, 0x90fe, FAR_CDECL, g_dc, room(WORDS), room(WORDS + 2), text, some, rn(3) ? 20 : 30, rn(6) == 0 ? 5 : 40 + rn(300), rn(3) ? room(WORDS + 4) : 0, rn(3) == 0, rn(4) != 0);
    if (live_want("9286")) {
      DS_W(room(WORDS)) = (uint16_t)(text + rn(length + 2u));
      DIFF(8, 0x9286, FAR_CDECL, room(WORDS), text + length);
    }
    DS_W(room(WORDS)) = (uint16_t)(text + rn(length + 1u));
    if (live_want("92f4")) DIFF(8, 0x92f4, FAR_CDECL, text, room(WORDS));
    if (live_want("92a4")) DIFF(8, 0x92a4, FAR_CDECL, text, room(WORDS));
  }
}

static void rectangles(void)
{
  for (unsigned i = 0; i < 40; i++) {
    uint16_t r = put_rect((int)rn(100) - 20, (int)rn(100) - 20, 50 + (int)rn(200), 40 + (int)rn(200));
    if (live_want("96e6")) DIFF(8, 0x96e6, FAR_CDECL, r, (uint16_t)rnd(), rn(10));
    if (live_want("9700")) DIFF(8, 0x9700, FAR_CDECL, r, (uint16_t)rnd(), rn(10));
    for (unsigned k = 0; k < 40; k++) DS_W(room((uint16_t)(POINTS + 2 * k))) = (uint16_t)(rn(3) ? rn(600) - 100 : rnd());
    if (live_want("971a")) DIFF(8, 0x971a, FAR_CDECL, r, room(POINTS), i < 4 ? i : rn(20));
    for (unsigned k = 0; k < 8; k++) DS_D(room((uint16_t)(POINTS + 4 * k))) = rn(3) ? rn(300) : 0, DS_W(room((uint16_t)(WORDS + 2 * k))) = DS_W(0x10);
    if (live_want("9874")) DIFF(8, 0x9874, FAR_CDECL, g_dc, r, rn(6), room(POINTS), room(WORDS), i % 8 == 0 ? 0 : 500 + rn(1000), 0);
    DS_W(room(WORDS)) = (uint16_t)(rn(3) == 0 ? 0xffff : rn(3000) - 1000);
    DS_W(room(WORDS + 2)) = (uint16_t)(rn(3) == 0 ? 0xffff : rn(3000) - 1000);
    if (i % 5 == 0) DS_D(room(WORDS)) = 0xffffffff;
    if (live_want("97a2")) DIFF(8, 0x97a2, FAR_CDECL, g_window, room(WORDS), i % 6 != 0);
  }
}

static void diagonal_text(void)
{
  static const int16_t sides[][2] = {{9, 50}, {50, 9}, {10, 10}, {12, 200}, {200, 12}, {60, 60}, {100, 40}, {300, 200}, {600, 30}, {30, 300}, {640, 480}, {150, 150}};
  if (!live_want("9482")) return;
  uint16_t dc = CreateCompatibleDC(g_dc);
  for (unsigned i = 0; i < 50; i++) {
    bool known = i < sizeof sides / sizeof sides[0];
    uint16_t text = i % 4 == 0 ? put_text("Stars!") : put_words(1 + rn(3)), length = (uint16_t)strlen((const char *)LINN(text));
    int left = (int)rn(40) - 10, top = (int)rn(40) - 10, wide = known ? sides[i][0] : 8 + (int)rn(500), high = known ? sides[i][1] : 8 + (int)rn(400);
    DS_B(0x1e1e) = i % 3 != 0;
    DIFF(8, 0x9482, FAR_CDECL, dc, put_rect(left, top, left + wide, top + high), text, i % 2 == 0 ? 0 : 1 + rn(length));
  }
}

static void files_and_dialogs(void)
{
  if (live_want("8c92")) {
    strcpy((char *)LINN(room(POINTS)), "COPY.TST");
    static const char *const names[] = {"LIVE.HST", "LIVE.M1", "LIVE.XY"};
    for (unsigned i = 0; i < 3; i++) DIFF(8, 0x8c92, FAR_CDECL, put_text(names[i]), room(POINTS));
    strcpy((char *)LINN(room(POINTS)), "NODIR\\COPY.TST");
    DIFF(8, 0x8c92, FAR_CDECL, put_text(names[0]), room(POINTS));
  }
}

static uint32_t far_text(uint16_t at, const char *text)
{
  strcpy((char *)LINN(room(at)), text);
  return MK_FP(MEM_SEL_DGROUP, room(at));
}
static void seed_dialog(void)
{
  if (!live_want("882e")) return;
  uint16_t edit_id = 0x10c, instance = 0x1234;
  uint16_t dialog = CreateWindow(far_text(POINTS, "STATIC"), 0, WS_CHILD, 0, 0, 200, 100, g_window, 7, instance, 0);
  uint16_t edit = CreateWindow(far_text(POINTS, "EDIT"), 0, WS_CHILD, 0, 0, 100, 20, dialog, edit_id, instance, 0);
  CHECK(dialog != 0 && edit != 0);
  static const uint16_t messages[] = {WM_ERASEBKGND, WM_CTLCOLOR, WM_INITDIALOG, WM_COMMAND, WM_CLOSE};
  static const char *const typed[] = {"", "0", "7", "1234567", "99999999999", "12x4", "x", "-5"};
  for (unsigned i = 0; i < 5; i++)
    for (unsigned high = 0; high < 8; high++) DIFF(8, 0x882e, FAR_PASCAL, dialog, messages[i], i < 2 ? g_dc : high, edit, high);
  for (unsigned i = 0; i < 8; i++) {
    SetWindowText(edit, far_text(TEXT, typed[i]));
    DIFF(8, 0x882e, FAR_PASCAL, dialog, WM_COMMAND, IDOK, 0, 0);
  }
}

/* ---- part 2: buttons, brushes, packed text, bitmaps, passwords, the progress window ---- */

static uint16_t lo(uint32_t v) { return (uint16_t)v; }
static uint16_t hi(uint32_t v) { return (uint16_t)(v >> 16); }

static void buttons(void)
{
  for (unsigned i = 0; i < 60; i++) {
    int side = i < 20 ? 6 + (int)i : 10 + (int)rn(40);
    uint16_t r = put_rect((int)rn(50), (int)rn(50), 60 + side, 60 + side), text = i % 3 == 0 ? put_text("Button") : 0;
    if (live_want("9958")) DIFF(8, 0x9958, FAR_CDECL, g_dc, r, rn(5) - 2);
    if (live_want("a352")) DIFF(8, 0xa352, FAR_CDECL, g_dc, r);
    if (live_want("9cbe")) {
      DIFF(8, 0x9cbe, FAR_CDECL, g_dc, r, i % 32, i / 32 % 2, text);
      DIFF(8, 0x9cbe, FAR_CDECL, g_dc, r, rn(256), rn(2), text);
    }
    if (live_want("9aea")) DIFF(8, 0x9aea, FAR_CDECL, room(WORDS), g_window, rn(3) ? g_dc : 0, r, rn(256), rnd(), rn(4), rn(4), text);
  }
}
/* The messages of a mouse: moves inside and outside of the button, other messages, then the release. */
static void queue_mouse(unsigned moves, uint16_t release)
{
  uint32_t at = MK_FP(MEM_SEL_DGROUP, room(POINTS));
  for (unsigned n = 0; n < 100 && PeekMessage(at, 0, 0, 0, PM_REMOVE); n++) (void)DispatchMessage(at); /* the paint messages have to be answered */
  for (unsigned i = 0; i < moves; i++) {
    PostMessage(g_window, WM_USER + 1, 0, 0);
    PostMessage(g_window, WM_MOUSEMOVE, 0, rn(2) ? 0x00200020 : 0x01000100);
  }
  if (release != 0) PostMessage(g_window, release, 0, 0x00210021);
}
static void mouse(void)
{
  for (unsigned i = 0; i < 40; i++) {
    uint16_t release = i % 2 ? WM_LBUTTONUP : WM_RBUTTONUP;
    queue_mouse(rn(3), rn(3) ? release : 0);
    if (live_want("a2c6")) DIFF(8, 0xa2c6, FAR_CDECL, room(WORDS));
    if (live_want("a30c")) DIFF(8, 0xa30c, FAR_CDECL, room(WORDS));
    if (!live_want("9b74")) continue;
    uint16_t button = room(WORDS), r = put_rect(0x10, 0x10, 0x40, 0x30);
    (void)rt_call_orig(8, 0x9aea, FAR_CDECL, 9, button, g_window, g_dc, r, rn(4), 100 + rn(900), rn(2), rn(2), rn(2) ? put_text("Go") : 0);
    if (i % 4 == 0) {
      DIFF(8, 0x9b74, FAR_CDECL, button);
      continue;
    }
    DS_W(button + 0x16) = (uint16_t)((DS_W(button + 0x16) & ~3u) | (rn(2) << 1));
    DS_D(button + 0x12) = i % 4 == 1 ? 0 : 0x7fffffff;
    queue_mouse(rn(6), WM_LBUTTONUP);
    DIFF(8, 0x9b74, FAR_CDECL, button);
  }
}

static void packed_text(void)
{
  for (unsigned c = 0; c < 256; c++)
    if (live_want("a77e")) DIFF(8, 0xa77e, FAR_CDECL, c);
  for (unsigned c = 0; c < 0x1000; c += c < 256 ? 1 : 37)
    if (live_want("a842")) DIFF(8, 0xa842, FAR_CDECL, c);
  for (unsigned i = 0; i < 80; i++) {
    char *text = (char *)LINN(put_words(1 + rn(12)));
    for (unsigned k = 0; text[k] != 0; k++)
      if (rn(4) == 0) text[k] = (char)(rn(3) ? 0x20 + rn(0x60) : 1 + rn(255));
    if (i == 0) *text = 0;
    uint16_t size = room(WORDS), out = room(POINTS);
    DS_W(size) = rn(5) == 0 ? (uint16_t)rn(20) : 0x100;
    if (live_want("a57e")) DIFF(8, 0xa57e, FAR_CDECL, room(TEXT), MEM_SEL_DGROUP, out, MEM_SEL_DGROUP, size);
    DS_W(size) = 0x100;
    (void)rt_call_orig(8, 0xa57e, FAR_CDECL, 5, room(TEXT), MEM_SEL_DGROUP, out, MEM_SEL_DGROUP, size);
    uint16_t bytes = DS_W(size);
    DS_W(size) = rn(5) == 0 ? (uint16_t)rn(20) : 0x1ff;
    if (live_want("a666")) DIFF(8, 0xa666, FAR_CDECL, out, MEM_SEL_DGROUP, i % 7 == 0 ? rn(bytes + 1u) : bytes, room(TEXT), MEM_SEL_DGROUP, size);
  }
  if (live_want("a57e")) { /* longer than the buffer of 1024 bytes */
    uint32_t big = GlobalLock(GlobalAlloc(GPTR, 40000));
    for (unsigned n = 600; n < 1500; n += 82) {
      memset(LIN(big), n % 3 == 0 ? 'A' : 1, n);
      ((char *)LIN(big))[n] = 0;
      DS_W(room(WORDS)) = 0x7fff;
      DIFF(8, 0xa57e, FAR_CDECL, lo(big), hi(big), 0x8000, hi(big), room(WORDS));
    }
  }
}

static void brushes_and_fonts(void)
{
  for (unsigned i = 0; i < 80; i++) {
    uint32_t color = 0x010203u * rn(i < 60 ? 45 : 6);
    if (i % 3 != 2) (void)rt_call_orig(8, 0xa4ae, FAR_CDECL, 2, lo(color), hi(color));
    if (live_want("a4ae")) DIFF(8, 0xa4ae, FAR_CDECL, lo(color), hi(color));
    uint16_t brush = *(uint16_ua *)LINN(0x54a8 + 2 * rn(32));
    if (live_want("a542") && brush != 0) DIFF(8, 0xa542, FAR_CDECL, brush);
    if (i % 5 == 4 && brush != 0) (void)rt_call_orig(8, 0xa542, FAR_CDECL, 1, brush);
  }
  if (live_want("a542")) DIFF(8, 0xa542, FAR_CDECL, CreateSolidBrush(0x123456));
  memset(LINN(0x2792), 1, 32); /* a full table */
  DS_W(0x1556) = 32;
  if (live_want("a4ae")) DIFF(8, 0xa4ae, FAR_CDECL, 0x9999, 0x99);
  for (unsigned i = 0; i < 12; i++) {
    if (live_want("bdc8")) DIFF(8, 0xbdc8, FAR_CDECL, g_dc, 5 + 2 * i, i % 3 == 0 ? 0 : room(WORDS));
    if (live_want("a42e")) DIFF(8, 0xa42e, FAR_CDECL, put_words(1 + i), MEM_SEL_DGROUP, i == 0 ? 0 : 20 * i);
  }
}

static void bitmaps(void)
{
  uint16_t header = room(POINTS);
  for (unsigned i = 0; i < 40; i++) {
    static const uint16_t depths[] = {1, 4, 8, 24, 2, 0, 9, 256};
    memset(LINN(header), 0, 40);
    DS_D(header) = i % 2 ? 12 : 40;
    DS_W(header + (i % 2 ? 0xa : 0xe)) = depths[i / 2 % 8];
    if (i >= 32) DS_D(header + 0x20) = rnd() % 300;
    if (live_want("a8b0")) DIFF(8, 0xa8b0, FAR_CDECL, header, MEM_SEL_DGROUP);
    if (live_want("aa22")) DIFF(8, 0xaa22, FAR_CDECL, header, MEM_SEL_DGROUP);
  }
  if (live_want("a9d2")) DIFF(8, 0xa9d2, FAR_CDECL);
  uint16_t loaded = 0;
  for (uint16_t id = 0x80; id < 0x90; id++) {
    uint16_t h = (uint16_t)rt_call_orig(8, 0xad28, FAR_CDECL, 1, id);
    if (h != 0) loaded = h;
    if (live_want("ad28")) DIFF(8, 0xad28, FAR_CDECL, id);
    if (live_want("a910") && h != 0) DIFF(8, 0xa910, FAR_CDECL, h);
  }
  CHECK(loaded != 0);
  if (live_want("a910")) DIFF(8, 0xa910, FAR_CDECL, 0);
  if (live_want("aa4e")) {
    DIFF(8, 0xaa4e, FAR_CDECL, g_dc, 5, 6, 40, 30, loaded, 0, 0, 20, 20, 0x0020, 0x00cc);
    DIFF(8, 0xaa4e, FAR_CDECL, g_dc, 5, 6, 40, 30, 0, 0, 0, 20, 20, 0x0021, 0x00f0);
    DIFF(8, 0xaa4e, FAR_CDECL, g_dc, 5, 6, 40, 30, 0xfff0, 0, 0, 20, 20, 0x0021, 0x00f0);
  }
  if (live_want("aad8")) {
    uint16_t bitmap = CreateCompatibleBitmap(g_dc, 33, 21);
    DIFF(8, 0xaad8, FAR_CDECL, 0, 0, 0, 0, 0);
    DIFF(8, 0xaad8, FAR_CDECL, bitmap, 0, 0, 0, 0);
    DIFF(8, 0xaad8, FAR_CDECL, bitmap, 0, 0, 8, 0);
    DIFF(8, 0xaad8, FAR_CDECL, bitmap, 0, 0, 4, GetStockObject(DEFAULT_PALETTE));
    DIFF(8, 0xaad8, FAR_CDECL, bitmap, 1, 0, 8, 0);
  }
  if (live_want("adc4")) {
    uint32_t block = GlobalLock(GlobalAlloc(GPTR, 150000));
    static const uint32_t sizes[] = {0, 1, 29999, 30000, 30001, 70000, 140000, 0x7fffffff};
    for (unsigned i = 0; i < 8; i++) {
      uint16_t file = OpenFile(far_text(POINTS, "BIG.BIN"), MK_FP(MEM_SEL_DGROUP, room(TEXT)), 0x1000);
      _lwrite(file, block, 60000), _lwrite(file, block, 60000), _lwrite(file, block, 30000);
      _lclose(file);
      file = OpenFile(far_text(POINTS, "BIG.BIN"), MK_FP(MEM_SEL_DGROUP, room(TEXT)), 0);
      DIFF(8, 0xadc4, FAR_CDECL, file, lo(block), hi(block), lo(sizes[i]), hi(sizes[i]));
      _lclose(file);
    }
  }
}

static void geometry(void)
{
  for (unsigned i = 0; i < 400; i++) {
    int span = i % 4 == 0 ? 3000 : 300;
    int x1 = 1000 + (int)rn((unsigned)span), y1 = 1000 + (int)rn((unsigned)span), x2 = i % 9 == 0 ? x1 : 1000 + (int)rn((unsigned)span), y2 = 1000 + (int)rn((unsigned)span);
    int x = 1000 + (int)rn((unsigned)span), y = 1000 + (int)rn((unsigned)span);
    if (i % 3 == 0) x = (x1 + x2) / 2 + (int)rn(9), y = (y1 + y2) / 2 + (int)rn(9);
    if (x1 == x2 && y1 == y2) y2++;
    uint32_t radius = (1 + rn(200)) * (1 + rn(200));
    if (live_want("ae30")) DIFF(8, 0xae30, FAR_CDECL, x1, y1, x2, y2, x, y, lo(radius), hi(radius), 1 + rn((unsigned)span), room(WORDS), room(WORDS + 2));
    if (live_want("bc50")) DIFF(8, 0xbc50, FAR_CDECL, x1, y1, i % 5 ? x2 : (uint16_t)rnd(), i % 5 ? y2 : (uint16_t)rnd());
  }
  if (live_want("b168"))
    for (int n = -2; n < 60; n++) DIFF(8, 0xb168, FAR_CDECL, n, room(TEXT));
  static const char *const lines[] = {"", " ", "12 34", "  7  8 9", "1 2 3 4 5 6", "12x", "99999999999", "5 ", "x", "  a line\r\nnext", "one\ntwo", "one\rtwo", "\n"};
  for (unsigned i = 0; i < sizeof lines / sizeof lines[0]; i++) {
    uint32_t text = far_text(TEXT, lines[i]);
    for (int most = -1; most < 5; most++)
      if (live_want("bd02")) DIFF(8, 0xbd02, FAR_CDECL, lo(text), hi(text), room(WORDS), most);
    DS_D(room(WORDS)) = text;
    if (live_want("bc98")) DIFF(8, 0xbc98, FAR_CDECL, room(WORDS));
  }
}

static uint16_t g_answer; /* the button that ends the next modal dialog */
static bool end_dialog(void)
{
  uint16_t window = GetActiveWindow();
  return window != 0 && PostMessage(window, WM_COMMAND, g_answer, 0) != 0;
}
/* Overwrites a function with one that copies words from `from` in DGROUP to its near pointer argument at [BP+arg] and returns the word behind
 * them: PUSH BP; MOV BP,SP; MOV BX,[BP+arg]; (MOV AX,[from+2n]; MOV [BX+at],AX) ...; MOV AX,[from+2*count]; POP BP; RETF. It has to be done before
 * the function runs for the first time (the emulator keeps translated code). */
static void stub_copying(uint16_t segment, uint16_t offset, uint8_t arg, uint16_t from, const uint8_t *at, unsigned count)
{
  uint8_t *code = LIN(MK_FP(SEG_SEL(segment), offset));
  static const uint8_t start[] = {0x55, 0x8b, 0xec, 0x8b, 0x5e};
  memcpy(code, start, sizeof start);
  code += sizeof start;
  *code++ = arg;
  for (unsigned n = 0; n <= count; n++) {
    *code++ = 0xa1;
    memcpy(code, &(uint16_t){(uint16_t)(from + 2 * n)}, 2);
    code += 2;
    if (n < count) *code++ = 0x89, *code++ = 0x47, *code++ = at[n];
  }
  *code++ = 0x5d;
  *code = 0xcb;
}
static void passwords(void)
{
  static const char *const typed[] = {"", "a", "ab", "abc", "secret", "Another Password", "\xe4\xf6", "-"};
  uint16_t dialog = CreateWindow(far_text(POINTS, "STATIC"), 0, WS_CHILD, 0, 0, 200, 100, g_window, 7, 0x1234, 0);
  uint16_t first = CreateWindow(far_text(POINTS, "EDIT"), 0, WS_CHILD, 0, 0, 100, 20, dialog, 0x10c, 0x1234, 0);
  uint16_t second = CreateWindow(far_text(POINTS, "EDIT"), 0, WS_CHILD, 0, 0, 100, 20, dialog, 0x10d, 0x1234, 0);
  uint16_t prompt = CreateWindow(far_text(POINTS, "STATIC"), 0, WS_CHILD, 0, 0, 100, 20, dialog, 0x7e2, 0x1234, 0);
  CHECK(dialog != 0 && first != 0 && second != 0 && prompt != 0);
  *(uint8_t *)LIN(MK_FP(SEG_SEL(29), 0x251e)) = 0xcb; /* the wait returns at once: the clock of the runtime stands still */
  stub_copying(34, 0x0800, 6, room(RECT), NULL, 0); /* the catch point of 14:0x35b0 answers now and then that writing failed */
  user_wait_hook = press_enter;
  static const uint16_t messages[] = {WM_ERASEBKGND, WM_CTLCOLOR, WM_INITDIALOG, WM_CLOSE, WM_COMMAND, WM_COMMAND, WM_COMMAND, WM_COMMAND};
  static const uint16_t commands[] = {0, 0, 0, 0, IDOK, IDCANCEL, 0x76, 5};
  for (unsigned i = 0; i < 64; i++) {
    const char *text = typed[i % 8];
    if (live_want("b28a")) DIFF(8, 0xb28a, FAR_CDECL, put_text(text));
    SetWindowText(first, far_text(TEXT, text));
    if (i % 3 != 0) text = typed[rn(8)];
    SetWindowText(second, far_text(TEXT, text));
    DS_D(0x31c) = i % 5 == 0 ? rnd() : rt_call_orig(8, 0xb28a, FAR_CDECL, 1, put_text(typed[i % 8]));
    DS_D(0x320) = 0;
    DS_W(0x15b8) = (uint16_t)(i < 20 ? i : 90 + i - 20);
    DS_B(0x795) = (uint8_t)(i % 7 == 0 ? 2 : 0);
    uint16_t message = messages[i % 8 < 4 && i < 32 ? i % 4 : 4 + i / 8 % 4], command = message == WM_COMMAND ? commands[4 + i / 8 % 4] : g_dc;
    if (i >= 32) message = WM_COMMAND, command = IDOK;
    if (live_want("b2ea")) DIFF(8, 0xb2ea, FAR_PASCAL, dialog, message, command, i % 16 < 8 ? 6 : 5, 0);
    DS_W(0x14c) = i / 8 % 2 == 0 ? 0xffff : 0;
    DS_W(room(RECT)) = i % 2;
    if (live_want("b49e")) DIFF(8, 0xb49e, FAR_PASCAL, dialog, message, command, i % 16 < 8 ? 6 : 5, 0);
  }
  user_wait_hook = end_dialog;
  if (live_want("b1ec"))
    for (unsigned i = 0; i < 14; i++) {
      DS_D(0x31c) = i == 0 ? 0 : 0x195;
      DS_D(0x320) = i == 1 ? 0x195 : 7;
      DS_W(0x15fe) = i == 2;
      strcpy((char *)LINN(0x27c2), i == 3 ? "ab" : i == 4 ? "zz" : "");
      DS_D(0x31c) = i == 3 ? rt_call_orig(8, 0xb28a, FAR_CDECL, 1, 0x27c2) : DS_D(0x31c);
      DS_W(0x312) = i % 2 ? g_window : 0;
      g_answer = IDCANCEL;
      DIFF(8, 0xb1ec, FAR_CDECL);
    }
  DS_W(0x312) = 0;
  DS_W(0x15fe) = 0;
  user_wait_hook = NULL;
}

/* Stand-ins for what the runtime has none of: a hard disk D:, volume labels, and other sizes of disks. */
static uint16_t g_drive_types[4];
static uint16_t drive_type(uint16_t drive) { return g_drive_types[drive % 4]; }
static void drive_type_handler(HCall *c) { c->ret = drive_type(hcall_word(c, 0)); }
static void computer(void)
{
  if (!live_want("b6b6")) return;
  static const uint8_t label_at[] = {0x16, 0x18, 0x1e, 0x20, 0x22, 0x24, 0x26}, space_at[] = {0, 2, 4, 6}; /* time, date, name; see find_t, diskfree_t */
  uint16_ua *label = (uint16_ua *)LINN(room(WORDS)), *space = (uint16_ua *)LINN(room(POINTS));
  stub_copying(34, 0x0958, 10, room(WORDS), label_at, 7);
  stub_copying(34, 0x09d2, 8, room(POINTS), space_at, 4);
  harness_register("KERNEL", 136, drive_type_handler);
  byname_drivetype_hook = drive_type;
  for (unsigned i = 0; i < 40; i++) {
    g_drive_types[2] = i % 7 == 6 ? 2 : 3;
    g_drive_types[3] = i % 5 == 4 ? 4 : 3;
    label[0] = (uint16_t)rnd(), label[1] = (uint16_t)rnd();
    for (unsigned n = 2; n < 6; n++) label[n] = (uint16_t)((0x20 + rn(0x60)) | (0x20 + rn(0x60)) << 8);
    if (i % 3 == 0) label[2 + rn(4)] = (uint16_t)(rn(2) ? 0 : 0x41);
    label[6] = 0;
    label[7] = i % 11 == 10; /* no label */
    space[0] = (uint16_t)(rn(3) ? rn(9000) : rnd()), space[1] = 7, space[2] = (uint16_t)(1u << rn(7)), space[3] = 512;
    space[4] = i % 13 == 12; /* no disk */
    DIFF(8, 0xb6b6, FAR_CDECL);
  }
}

static void progress(void)
{
  DS_W(0x15ba) = 0;
  if (live_want("b8f6")) DIFF(8, 0xb8f6, FAR_CDECL);
  if (live_want("b90e")) DIFF(8, 0xb90e, FAR_CDECL, 5);
  if (live_want("ba82")) DIFF(8, 0xba82, FAR_CDECL, 0, 1, 0);
  if (live_want("b8cc")) DIFF(8, 0xb8cc, FAR_CDECL);
  (void)rt_call_orig(8, 0xb8cc, FAR_CDECL, 0);
  uint16_t window = DS_W(0x15ba);
  CHECK(window != 0);
  for (unsigned i = 0; i < 40; i++) {
    static const uint16_t values[] = {0, 1, 500, 1000, 1001, 0xfc62, 0xfc61, 0xffff, 2000, 999};
    static const uint16_t messages[] = {WM_PAINT, WM_ERASEBKGND, WM_CTLCOLOR, WM_INITDIALOG, WM_CLOSE};
    DS_B(0x793) = (uint8_t)(i / 10 % 2 ? 4 : 0);
    DS_W(0x539c) = (uint16_t)(i % 7 == 0 ? 0 : rn(1000));
    if (live_want("b90e")) DIFF(8, 0xb90e, FAR_CDECL, values[i % 10]);
    if (live_want("ba82")) DIFF(8, 0xba82, FAR_CDECL, i % 3 ? g_dc : 0, i / 2 % 2, i % 5 == 0 ? 12 * i : 0);
    if (live_want("b8cc") && i == 0) DIFF(8, 0xb8cc, FAR_CDECL);
    if (live_want("b96a") && i < 20) DIFF(8, 0xb96a, FAR_PASCAL, window, messages[i % 5], g_dc, 0, 0);
  }
  if (live_want("b8f6")) DIFF(8, 0xb8f6, FAR_CDECL);
}

static void scenarios(void)
{
  g_window = DS_W(0x2806);
  g_dc = GetDC(g_window);
  CHECK(g_dc != 0);
  random_and_cipher();
  strings();
  numbers();
  texts();
  rectangles();
  diagonal_text();
  seed_dialog();
  files_and_dialogs();
  buttons();
  mouse();
  packed_text();
  brushes_and_fonts();
  bitmaps();
  geometry();
  progress();
  passwords();
  computer();
}

int main(void) { return live_main(8, targets, sizeof targets / sizeof targets[0], play, scenarios); }
