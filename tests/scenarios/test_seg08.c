/* Segment 8 (random numbers, the file cipher, packed strings, numbers as text, text and rectangles) DIFF against the original machine code.
 * The game is started and plays two turns, so that its window, fonts, brushes and files are there (see live.h); no test doubles. */
#include "live.h"

#include "runtime/dialog.h"

static const LiveTarget targets[] = {
    {0x0000, 4}, {0x8654, 0}, {0x8672, 2}, {0x86cc, 2}, {0x8730, 1}, {0x882e, 5}, {0x8970, 2}, {0x8994, 4}, {0x89aa, 6}, {0x8a1e, 0},
    {0x8ae6, 2}, {0x8b46, 2}, {0x8b56, 1}, {0x8c92, 2}, {0x8d94, 2}, {0x8dc0, 2}, {0x8df4, 1}, {0x8ef0, 2}, {0x8f18, 3}, {0x8f42, 3},
    {0x8ff4, 3}, {0x9072, 5}, {0x90b0, 6}, {0x90fe, 10}, {0x9286, 2}, {0x92a4, 2}, {0x92f4, 2}, {0x9318, 4}, {0x9398, 6}, {0x9482, 4},
    {0x96e6, 3}, {0x9700, 3}, {0x971a, 3}, {0x97a2, 3}, {0x9874, 7},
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
}

int main(void) { return live_main(8, targets, sizeof targets / sizeof targets[0], play, scenarios); }
