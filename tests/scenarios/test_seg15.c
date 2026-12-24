/* Segment 15 (a new game: universe, home worlds, starting fleets, definition file, tutorial, dialogs) DIFF against the original machine code.
 * The game is created by the original code of this segment, so its calls are recorded there (see live.h); the settings, the races and the
 * definition files of the other games are made here. No test doubles, but 34:0x0800 can answer as if a file function had thrown an error. */
#include "live.h"

#include "runtime/commdlg.h"
#include "runtime/dialog.h"
#include "runtime/kernel_file.h"

static const LiveTarget targets[] = {{0x0000, 4}, {0x1334, 1}, {0x38fe, 4}, {0x39d4, 1}, {0x47f0, 0}, {0x4928, 5}, {0x4efe, 5}, {0x55a6, 5}};

static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }
static struct Player *row(unsigned player) { return (struct Player *)LINN((uint16_t)(DS_PLAYERS + player * sizeof(struct Player))); }

static uint16_t g_answer; /* the button that ends the next modal dialog */
static bool answer_dialog(void)
{
  HWND16 box;
  int buttons, first;
  RECT16 places[3], icon, text;
  uint16_t ids[3];
  if (user_msgbox_info(&box, &buttons, places, ids, &first, &icon, &text)) return PostMessage(box, WM_KEYDOWN, VK_RETURN, 0) != 0;
  uint16_t window = GetActiveWindow();
  if (commdlg_active_dialog() != 0) return PostMessage(commdlg_active_dialog(), WM_COMMAND, IDOK, 0) != 0; /* where to write a race file */
  return window != 0 && PostMessage(window, WM_COMMAND, g_answer, 0) != 0;
}

/* Writes two race files: one that spends too many points and has no name, and the default race. The save dialogs also make the runtime create its
 * state for them, which must exist before a DIFF. */
static void write_race_files(void)
{
  static const char *const names[] = {"race.r1", "plain.r1"};
  struct Player *race = (struct Player *)LINN(0x51b4);
  bool (*before)(void) = user_wait_hook;
  g_answer = IDOK;
  user_wait_hook = answer_dialog;
  for (unsigned k = 0; k < 2; k++) {
    memcpy(race, LINN(0x0de2), sizeof *race);
    if (k == 0) {
      race->name[0] = 0;
      race->growth_rate = 20;
      race->attrs[8] = race->attrs[9] = race->attrs[10] = 2;
    }
    strcpy((char *)LINN(room(0)), names[k]);
    CHECK(rt_call_orig(28, 0x39d8, FAR_CDECL, 2, room(0), 0x51b4) != 0);
  }
  user_wait_hook = before;
  /* plain.r1 with another kind of file in its header (byte 14 behind the 2 bytes of the block) */
  enum { KIND_AT = 16, CREATE = 4114 };
  const uint32_t bytes = MK_FP(MEM_SEL_DGROUP, room(0x100)), info = MK_FP(MEM_SEL_DGROUP, room(0x40));
  uint16_t file = OpenFile(MK_FP(MEM_SEL_DGROUP, room(0)), info, 0), size = _lread(file, bytes, 0x400);
  _lclose(file);
  CHECK(size > KIND_AT && size < 0x400);
  DS_B(room(0x100) + KIND_AT) = 4;
  strcpy((char *)LINN(room(0)), "other.r1");
  file = OpenFile(MK_FP(MEM_SEL_DGROUP, room(0)), info, CREATE);
  CHECK_EQ(_lwrite(file, bytes, size), size);
  _lclose(file);
}
static void play(void)
{
  write_race_files();
  live_new_game(6, 0, 77);
}

/* 34:0x0800 answers DS:g_throws when that is not 0, as if a file function had thrown an error; otherwise it does its work. */
static uint16_t g_throws;
static void no_trace(uint32_t at, void *ud) { (void)at, (void)ud; }
static void let_files_throw(void)
{
  uint8_t code[64] = {0xa1, 0, 0, 0x09, 0xc0, 0x74, 0x01, 0xcb}, *at = LIN(MK_FP(SEG_SEL(34), 0x0800));
  g_throws = room(0x7f0);
  memcpy(code + 1, &g_throws, 2);
  memcpy(code + 8, at, 37);
  uint16_t selector = harness_alloc_code(code, 8 + 37);
  uint8_t jump[] = {0xea, 0, 0, (uint8_t)selector, (uint8_t)(selector >> 8)};
  memcpy(at, jump, sizeof jump);
  uint32_t base = desc_base(SEG_SEL(34));
  harness_trace(base + 0x800, base + 0x825, no_trace, NULL); /* drops the code that is already translated */
  harness_trace(0, 0, NULL, NULL);
}

/* 4:0x02ca makes the window DS:0x154 as high as an uninitialised word of its frame says, where a return address of 15:0x1334 is left. Return
 * addresses are not mirrored (docs/CONVENTIONS.md rule d), so the window is there before the game is made. */
static void make_map_frame(void)
{
  if (DS_W(0x154) == 0) DS_W(0x154) = CreateWindow(MK_FP(MEM_SEL_DGROUP, 0x1ac), 0, WS_CHILD | WS_VISIBLE, -500, -500, 10, 10, DS_W(0x2806), 0, DS_W(0x54f4), 0);
  CHECK(DS_W(0x154) != 0);
}

/* ---- create_game ---- */

/* Another race: any primary trait and lesser traits, any environment, any use of the leftover points. */
static void some_race(unsigned player, unsigned trait)
{
  struct Player *p = row(player);
  p->attrs[14] = (int8_t)trait;
  for (unsigned i = 0; i < 7; i++) p->attrs[7 - i / 6] = (int8_t)rn(5);
  p->attrs[7] = (int8_t)rn(6);
  for (unsigned i = 8; i < 14; i++) p->attrs[i] = (int8_t)rn(3);
  p->trait_bits = rn(4) == 0 ? 0 : (rnd() & 0x20003fff) | (rn(4) == 0 ? 1u << 30 : 0);
  for (unsigned axis = 0; axis < 3; axis++) {
    if (rn(4) == 0) {
      p->env_center[axis] = p->env_low[axis] = p->env_high[axis] = -1;
    } else {
      p->env_low[axis] = (int8_t)rn(70);
      p->env_high[axis] = (int8_t)(p->env_low[axis] + 20 + rn(11));
      p->env_center[axis] = (int8_t)((p->env_low[axis] + p->env_high[axis]) / 2);
    }
  }
  p->growth_rate = (int8_t)(1 + rn(20));
}
/* A packed name in a file is read back with bytes that calls left on the stack behind it (14:0x271a), return addresses among them, and those
 * differ under the harness (docs/CONVENTIONS.md rule d). So the default plans get names here that are too long for a packed name (31 bytes). */
static void plain_plan_names(void)
{
  enum { DEFAULT_PLANS_AT = 4705, PLANS = 5 };
  for (unsigned n = 0; n < PLANS; n++) {
    struct BattlePlan *plan = LIN(MK_FP(SEG_SEL(15), DEFAULT_PLANS_AT + n * sizeof *plan));
    plan->flags &= (uint8_t)~0x40; /* this bit leaves the name out of the file */
    strcpy((char *)plan->name, "@@@@@@@@@@@@@@@@@@@@@@@@");
  }
}
static void games(void)
{
  if (!live_want("1334")) return;
  let_files_throw();
  LIVE_FOR(0x1334, 48, 0) {
    unsigned n = live_rep;
    plain_plan_names();
    DS_W(g_throws) = n == 5;
    if (n > 0) {
      unsigned players = n < 12 ? n : n < 40 ? 2 + rn(7) : 16;
      DS_W(0x74) = (uint16_t)(n % 30 == 29 ? 4 : n % 15 == 14 ? 2 + rn(2) : n % 2);
      DS_W(0x76) = (uint16_t)rn(4);
      DS_W(0x7c) = (uint16_t)rn(4);
      DS_B(0x80) = (uint8_t)(rnd() & rnd());
      DS_B(0x81) = (uint8_t)rn(2);
      DS_B(0x791) = (uint8_t)((DS_B(0x791) & ~8) | rn(2) << 3);
      DS_W(0x78) = (uint16_t)players;
      for (unsigned p = 0; p < players; p++) {
        if (p >= 6) memcpy(row(p), row(1 + p % 5), sizeof(struct Player));
        some_race(p, (n + p) % 10);
        row(p)->status_flags = (uint8_t)(p == 0 && n % 3 != 0 ? 0 : 2 | rn(8) << 2 | rn(8) << 5);
      }
    }
    make_map_frame();
    g_answer = IDCANCEL;
    user_wait_hook = answer_dialog;
    DIFF(15, 0x1334, FAR_CDECL, n % 2);
    user_wait_hook = NULL;
    DS_W(g_throws) = 0;
  }
}
/* The files cannot be written or read again. */
static void broken_games(void)
{
  if (!live_want("1334")) return;
  user_wait_hook = answer_dialog;
  LIVE_FOR(0x1334, 2, 0) {
    plain_plan_names();
    strcpy((char *)LINN(0x5764), "NOWHERE\\X");
    DIFF(15, 0x1334, FAR_CDECL, live_rep % 2);
  }
  user_wait_hook = NULL;
}
static void small_ones(void)
{
  if (live_want("0000")) {
    LIVE_FOR(0x0000, 6, 0) {
      if (live_rep) DS_B(0x80) ^= 4;
      DIFF(15, 0x0000, FAR_CDECL, LA4);
    }
    for (unsigned i = 0; i < 20; i++) {
      DS_B(0x80) = (uint8_t)rnd();
      DIFF(15, 0x0000, FAR_CDECL, room(0x100), MEM_SEL_DGROUP, i % 5, i % 16);
    }
  }
  if (live_want("38fe")) LIVE_FOR(0x38fe, 4, LM_FLEETS | LM_PLANETS) DIFF(15, 0x38fe, FAR_CDECL, LA4);
}

/* ---- definition files ---- */

static void put_file(const char *name, const char *text)
{
  strcpy((char *)LINN(room(0)), name);
  uint16_t file = OpenFile(MK_FP(MEM_SEL_DGROUP, room(0)), MK_FP(MEM_SEL_DGROUP, room(0x40)), 4114);
  CHECK(file != 0xffff);
  for (size_t left = strlen(text); left > 0;) {
    size_t part = left > 0x300 ? 0x300 : left;
    memcpy(LINN(room(0x100)), text, part);
    CHECK_EQ(_lwrite(file, MK_FP(MEM_SEL_DGROUP, room(0x100)), (uint16_t)part), part);
    text += part;
    left -= part;
  }
  _lclose(file);
}
static char g_text[20000];
static void add(const char *line) { strcat(strcat(g_text, line), "\r\n"); }
/* A file that is missing makes 14:0x3100 throw an error through the frame of the C version, which the harness cannot do (g_throws stands in for
 * it), so the bad race file is one that is there, of another kind. The definition number n: the first ones are good, then each has one bad line, then come random numbers. */
static void write_definition(unsigned n)
{
  static const char *const universes[] = {"1 1 2 77", "0 3 0", "1 1", "0", "0 2 1 5"}, *const bad_universes[] = {"5 1 1", "x", "0 4 1", "-1 0", "0 0 70000", "1 1 4"};
  static const char *const flags[] = {"0 0 1 0 0 1 0", "1 1 1 1 1 1 1", "0 0 0 1", "1 0", "0", "0 1 0 0 1", "1 0 1"}, *const bad_flags[] = {"2", "x", "0 0 -1", "0 65536"};
  static const char *const bad_counts[] = {"0", "17", "x", "-1", "65537"};
  static const char *const bad_players[] = {"#5 1", "#1", "#1 7", "#-1 1", "#1 -1", "other.r1", "#x"};
  static const char *const victories[8][2] = {{"1 60", "0 60"}, {"1 22 4", "0"}, {"1 11000", "0"}, {"1 100", "0"}, {"1 100", "0"}, {"1 100", "0"}, {"1 100", "0"}, {"1 50", "0"}};
  static const char *const bad_victories[8][8] = {
      {"2", "x", "1", "1 19", "1 101", "-1", "65537", "1 19"}, {"1 22", "1 7 4", "1 27 4", "1 22 1", "1 22 7", "2", "x", "-1"},
      {"1", "1 999", "1 20001", "2", "x", "-1", "1 70000", "1 -5"}, {"1", "1 19", "1 301", "2", "x", "-1", "1 70000", "1 -5"},
      {"1", "1 9", "1 501", "2", "x", "-1", "1 70000", "1 -5"}, {"1", "1 9", "1 301", "2", "x", "-1", "1 70000", "1 -5"},
      {"1", "1 29", "1 901", "2", "x", "-1", "1 70000", "1 -5"}, {"1", "1 29", "1 501", "8", "x", "-1", "1 70000", "1 -5"}};
  static const char *const names[] = {"game", "game.xy", "g", "g.x", "GAME.XY", "a.xy"};
  const unsigned bad = n >= 12 && n < 100 ? n - 12 : 1000, players = n < 12 ? 1 + n % 5 : n >= 100 && n % 6 == 0 ? 16 : 2 + rn(3);
  char line[64];
  g_text[0] = 0;
  add(bad == 0 ? "" : bad == 1 ? "A title that is longer than what is allowed" : "A new game");
  if (bad == 2) return;
  add(bad >= 3 && bad < 9 ? bad_universes[bad - 3] : universes[n % 5]);
  if (bad == 9) return;
  add(bad >= 10 && bad < 14 ? bad_flags[bad - 10] : flags[n % 7]);
  if (bad == 14) return;
  snprintf(line, sizeof line, "%u", players);
  add(bad >= 15 && bad < 20 ? bad_counts[bad - 15] : line);
  if (bad == 20) return;
  for (unsigned p = 0; p < players; p++) {
    if (p == 1 && bad == 21) return;
    snprintf(line, sizeof line, p == 0 || rn(4) == 0 ? rn(2) ? "race.r1" : "plain.r1" : "#%u %u", rn(5), rn(7));
    add(p == 1 && bad >= 22 && bad < 29 ? bad_players[bad - 22] : p == 0 && bad == 29 ? "other.r1" : line);
  }
  for (unsigned v = 0; v < 8; v++) {
    if (bad == 30 + v) return;
    const unsigned wrong = bad - 38 - v;
    add(bad >= 38 + v && wrong % 8 == 0 && wrong < 64 && n < 100 ? bad_victories[v][rn(8)] : n >= 100 && rn(12) == 0 ? bad_victories[v][rn(8)] : victories[v][n >= 100 ? rn(2) : n % 2]);
  }
  add(names[n % 6]);
  if (n % 2) add("more");
}
static void definitions(void)
{
  if (!live_want("39d4")) return;
  let_files_throw();
  LIVE_FOR(0x1334, 0, 0) {
    g_answer = IDOK;
    user_wait_hook = answer_dialog;
    for (unsigned n = 0; n < 170; n++) {
      g_live_rng = 0x1234567 + 977 * n;
      write_definition(n);
      put_file("new.def", g_text);
      strcpy((char *)LINN(room(0)), "new.def");
      DS_W(g_throws) = n == 51;
      DS_D(0x151e) = rnd() >> 1 | 1, DS_D(0x1522) = rnd() >> 1 | 1;
      DIFF(15, 0x39d4, FAR_CDECL, room(0));
    }
    memset(g_text, 'x', 16000);
    g_text[16000] = 0;
    put_file("new.def", g_text);
    strcpy((char *)LINN(room(0)), "new.def");
    DS_W(g_throws) = 0;
    DIFF(15, 0x39d4, FAR_CDECL, room(0));
    user_wait_hook = NULL;
  }
}
static void tutorial(void)
{
  if (!live_want("47f0")) return;
  LIVE_FOR(0x1334, 0, 0) {
    plain_plan_names();
    make_map_frame();
    DIFF(15, 0x47f0, FAR_CDECL);
  }
}

/* ---- the dialogs ---- */

static uint16_t child(uint16_t dialog, const char *class_name, uint32_t style, int x, int y, int width, int height, uint16_t id)
{
  strcpy((char *)LINN(room(0x700)), class_name);
  uint16_t control = CreateWindow(MK_FP(MEM_SEL_DGROUP, room(0x700)), 0, WS_CHILD | style, (int16_t)x, (int16_t)y, (int16_t)width, (int16_t)height, dialog, id, 0x1234, 0);
  CHECK(control != 0);
  return control;
}
static uint16_t g_dialog, g_edit, g_list, g_dc;
static void make_dialog(bool simple)
{
  strcpy((char *)LINN(room(0x700)), "STATIC");
  g_dialog = CreateWindow(MK_FP(MEM_SEL_DGROUP, room(0x700)), 0, WS_CHILD, 0, 0, 400, 400, DS_W(0x2806), 7, 0x1234, 0);
  CHECK(g_dialog != 0);
  for (unsigned id = 1000; id <= 1021; id++) (void)child(g_dialog, "BUTTON", id < 1013 ? BS_AUTORADIOBUTTON : BS_AUTOCHECKBOX, 20 + (int)id % 3, 20 + 16 * ((int)id - 1000), 90, 14, (uint16_t)id);
  if (simple) {
    for (unsigned id = 200; id <= 203; id++) (void)child(g_dialog, "BUTTON", BS_AUTORADIOBUTTON, 150, 20 + 16 * ((int)id - 200), 90, 14, (uint16_t)id);
    (void)child(g_dialog, "BUTTON", 0, 150, 300, 60, 20, 211);
    g_list = child(g_dialog, "COMBOBOX", CBS_DROPDOWNLIST, 150, 120, 120, 100, 2074);
  } else {
    (void)child(g_dialog, "BUTTON", BS_AUTOCHECKBOX, 150, 20, 90, 14, 1050);
    g_edit = child(g_dialog, "EDIT", 0, 150, 60, 120, 20, 1030);
  }
}
static void check_some(unsigned first, unsigned last)
{
  for (unsigned id = first; id <= last; id++) CheckDlgButton(g_dialog, (int16_t)id, 0);
  if (rn(6)) CheckDlgButton(g_dialog, (int16_t)(first + rn(last - first + 1)), 1);
}
static void colors_and_paint(bool simple)
{
#define TO_DIALOG(message, wParam, high, low)                                          \
  do {                                                                                 \
    if (simple) DIFF(15, 0x4928, FAR_PASCAL, g_dialog, message, wParam, high, low);    \
    else DIFF(15, 0x4efe, FAR_PASCAL, g_dialog, message, wParam, high, low);           \
  } while (0)
  for (unsigned i = 0; i < 4; i++) {
    DS_W(0x267a) = (uint16_t)(13 + i);
    TO_DIALOG(WM_PAINT, 0, 0, 0);
    InvalidateRect(g_dialog, 0, 1);
  }
  DS_W(0x267a) = 13;
  TO_DIALOG(WM_ERASEBKGND, g_dc, 0, 0);
  TO_DIALOG(WM_CLOSE, 0, 0, 0);
  for (unsigned id = 199; id < 205 && simple; id++) TO_DIALOG(WM_CTLCOLOR, g_dc, 3, GetDlgItem(g_dialog, (int16_t)id));
  for (unsigned id = 999; id < 1052; id++) TO_DIALOG(WM_CTLCOLOR, g_dc, 3, id == 999 || GetDlgItem(g_dialog, (int16_t)id) == 0 ? 0x7777 : GetDlgItem(g_dialog, (int16_t)id));
  TO_DIALOG(WM_CTLCOLOR, g_dc, 6, 0x7777);
}
static void simple_dialog(void)
{
  static const uint16_t commands[] = {1072, IDCANCEL, 211, 212, 118, 5};
  if (!live_want("4928")) return;
  make_dialog(true);
  const bool simple = true;
  colors_and_paint(simple);
  TO_DIALOG(WM_INITDIALOG, 0, 0, 0);
  (void)rt_call_orig(15, 0x4928, FAR_PASCAL, 5, g_dialog, WM_INITDIALOG, 0, 0, 0);
  for (unsigned i = 0; i < 36; i++) {
    check_some(200, 203);
    check_some(1000, 1004);
    SendMessage(g_list, CB_SETCURSEL, (uint16_t)rn(7), 0);
    TO_DIALOG(WM_COMMAND, commands[i % 6], 0, 0);
  }
  /* the race wizard, left with every button, with and without an own race in the list */
  static uint16_t buttons[] = {2, 0x42e, 0x42f, 0x430};
  DS_W(0x290e) = room(0x500);
  memcpy(LINN(room(0x500)), LINN(0x0de2), sizeof(struct Player));
  user_wait_hook = answer_dialog;
  for (unsigned i = 0; i < 16; i++) {
    if (i == 8) SendMessage(g_list, CB_ADDSTRING, 0, MK_FP(MEM_SEL_DGROUP, 0x5234));
    SendMessage(g_list, CB_SETCURSEL, (uint16_t)(i >= 8 && i % 2 ? 7 : i % 7), 0);
    g_answer = buttons[i % 2 ? 3 : 0];
    TO_DIALOG(WM_COMMAND, 210, 0, 0);
  }
  user_wait_hook = NULL;
}
static void advanced_dialog(void)
{
  static const uint16_t commands[] = {2, 0x42e, 0x42f, 0x430, 0x76, 5};
  if (!live_want("4efe")) return;
  make_dialog(false);
  const bool simple = false;
  colors_and_paint(simple);
  for (unsigned i = 0; i < 40; i++) {
    DS_W(0x74) = (uint16_t)rn(5), DS_W(0x76) = (uint16_t)rn(4), DS_W(0x7c) = (uint16_t)rn(4);
    DS_B(0x80) = (uint8_t)rnd(), DS_B(0x81) = (uint8_t)rnd();
    DS_W(0x5504) = i % 4 == 3;
    TO_DIALOG(WM_INITDIALOG, 0, 0, 0);
    DS_W(0x5504) = 0;
    check_some(1000, 1004);
    check_some(1005, 1008);
    check_some(1009, 1012);
    for (unsigned id = 1016; id <= 1021; id++) CheckDlgButton(g_dialog, (int16_t)id, (uint16_t)rn(2));
    CheckDlgButton(g_dialog, 1050, (uint16_t)rn(2));
    strcpy((char *)LINN(room(0x600)), i % 3 ? "A title" : "");
    SetWindowText(g_edit, MK_FP(MEM_SEL_DGROUP, room(0x600)));
    TO_DIALOG(WM_COMMAND, commands[i % 6], 0, 0);
  }
}

static void scenarios(void)
{
  g_dc = GetDC(DS_W(0x2806));
  CHECK(g_dc != 0);
  simple_dialog();
  advanced_dialog();
  small_ones();
  games();
  broken_games();
  definitions();
  tutorial();
}

int main(void) { return live_main(15, targets, sizeof targets / sizeof targets[0], play, scenarios); }
