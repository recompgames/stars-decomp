/* Segment 31 (the tutorial) DIFF against the original machine code. The original starts the tutorial itself (31:0x5f14), so its game, window and orders are
 * there (see live.h). The years up to 36 are not played: the scenarios give the player the fleets, queues, designs, messages and open dialogs that
 * the steps ask for, some of them right and some wrong (FACTS lists what each step looks at). No test doubles. */
#include "live.h"

#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "src/pane.h"

static const LiveTarget targets[] = {{0x0000, 5}, {0x5c1e, 5}, {0x5cc2, 1}, {0x5cf4, 1}, {0x5f14, 1}, {0x61b0, 0}, {0x62ea, 1}, {0x6346, 0}, {0x6436, 0}, {0x64f8, 0},
                                     {0x6524, 2}, {0x663a, 0}, {0x9a84, 4}, {0x9baa, 1}, {0x9c58, 1}, {0x9ca8, 2}, {0x9d08, 2}, {0x9d8a, 2}, {0x9e1a, 2}, {0x9eee, 3},
                                     {0x9fae, 3}, {0x9fe0, 6}, {0xa10c, 2}, {0xa150, 4}, {0xa1cc, 3}, {0xa264, 6}, {0xa2ea, 6}, {0xa404, 6}, {0xa51e, 1}, {0xa548, 6},
                                     {0xa630, 3}, {0xa6e8, 2}, {0xa748, 1}, {0xab72, 0}};

static bool answer(void);
static void plain_plan_names(void);
static void play(void)
{
  user_wait_hook = answer;
  plain_plan_names();
  (void)rt_call_orig(31, 0x5f14, FAR_CDECL, 1, 1);
}

enum { FLEETS = 15, WAYPOINTS = 8, PLANETS = 24, ENTRIES = 8, ENEMY = 512, SELECTOR = 0xf8, WINDOW = 0x5400, STEP_SIZE = 8, ALL = 9999, ANY = 0xffff };
enum { CLOSE = 2, HELP = 118, PANIC = 2503, REPLAY = 2505, PLAY_IT = 2506, COMBO = 2074, DATA = 0x5448 /* the sets of cargo orders */ };

/* Room in DGROUP, in the block of live.h. */
enum { ANSWER = 0x400, PRESSED = 0x402, REPORT = 0x410, MERGE = 0x440, PART = 0x450, TEXT = 0x460, RECORD = 0x700 };
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }

/* The user: the message boxes get their first or second button, a dialog the command at PRESSED. */
static bool answer(void)
{
  HWND16 box;
  int buttons, first;
  RECT16 places[3], icon, text;
  uint16_t ids[3];
  if (user_msgbox_info(&box, &buttons, places, ids, &first, &icon, &text)) {
    bool want_first = buttons == 1 || DS_W(room(ANSWER)) != 0;
    if ((first == 0) != want_first) PostMessage(box, WM_KEYDOWN, VK_TAB, 0);
    return PostMessage(box, WM_KEYDOWN, VK_RETURN, 0) != 0;
  }
  uint16_t window = GetActiveWindow();
  return window != 0 && window != DS_W(WINDOW) && PostMessage(window, WM_COMMAND, DS_W(room(PRESSED)), 0) != 0;
}
static void empty_queue(void)
{
  uint32_t at = MK_FP(MEM_SEL_DGROUP, room(RECORD));
  for (unsigned n = 0; n < 400 && PeekMessage(at, 0, 0, 0, PM_REMOVE); n++) {}
}

/* ---- what the steps look at ---- */

/* The checks, with their arguments in the order of the functions of the segment. */
enum Check { WAYPOINT, COLONIZER, CARGO, TRANSPORT, COMMAND, SUMMARY, MESSAGES, RESEARCH, QUEUE, PRESET, VIEW, DESIGNER, ORDER_SET, ROUTE };
struct Fact { uint8_t turn; uint16_t step; uint8_t check; int16_t a[6]; };
static const struct Fact facts[] = {
  {0, 0, MESSAGES, {9999, -1, 0}}, {0, 8, COMMAND, {2, 0}}, {0, 8, WAYPOINT, {0, 1, 1, 12, 0, -1}}, {0, 16, COMMAND, {2, 1}},
  {0, 16, WAYPOINT, {1, 1, 1, 16, 0, -1}}, {0, 24, COMMAND, {2, 4}}, {0, 24, COMMAND, {2, 3}}, {0, 24, COMMAND, {2, 2}},
  {0, 24, WAYPOINT, {4, 1, 1, 15, 0, -1}}, {0, 32, COMMAND, {2, 4}}, {0, 32, COMMAND, {2, 5}}, {0, 32, RESEARCH, {1, 6, 15}},
  {1, 40, QUEUE, {13, 0, 1, 7, 20, 0}}, {2, 48, WAYPOINT, {1, 1, 1, 21, 0, -1}}, {2, 48, COMMAND, {2, 0}}, {2, 48, WAYPOINT, {0, 1, 1, 9, 0, -1}},
  {2, 48, WAYPOINT, {0, 2, 1, 3, 0, -1}}, {2, 48, WAYPOINT, {0, 3, 1, 8, 0, -1}}, {2, 48, WAYPOINT, {0, 4, 1, 5, 0, -1}},
  {2, 48, WAYPOINT, {0, 5, 1, 2, 0, -1}}, {2, 48, COMMAND, {2, 1}}, {2, 56, WAYPOINT, {4, 1, 1, 14, 0, -1}}, {2, 56, WAYPOINT, {1, 1, 1, 21, 0, -1}},
  {2, 56, WAYPOINT, {1, 2, 1, 19, 0, -1}}, {2, 56, WAYPOINT, {1, 3, 1, 20, 0, -1}}, {2, 56, WAYPOINT, {1, 4, 1, 7, 0, -1}}, {2, 56, MESSAGES, {2, -1, 0}},
  {2, 56, COMMAND, {2, 4}}, {2, 64, WAYPOINT, {5, 1, 1, 12, 3, -1}}, {2, 64, WAYPOINT, {4, 1, 1, 14, 0, -1}}, {2, 64, WAYPOINT, {4, 2, 1, 17, 0, -1}},
  {2, 64, WAYPOINT, {4, 3, 1, 18, 0, -1}}, {2, 64, WAYPOINT, {4, 4, 1, 23, 0, -1}}, {2, 64, WAYPOINT, {4, 5, 1, 22, 0, -1}}, {2, 64, MESSAGES, {4, -1, 0}},
  {2, 64, SUMMARY, {1, 12}}, {2, 72, COLONIZER, {2, 16, -1}}, {2, 72, WAYPOINT, {5, 1, 1, 12, 3, -1}}, {2, 72, WAYPOINT, {5, 1, 1, 12, 0, -1}},
  {2, 72, COMMAND, {2, 5}}, {2, 80, COLONIZER, {2, 16, -1}}, {2, 80, SUMMARY, {1, 16}}, {2, 80, SUMMARY, {1, 15}}, {2, 80, MESSAGES, {9999, -1, 0}},
  {2, 88, CARGO, {2, 0, 0, 0, 25}}, {2, 88, COMMAND, {2, 2}}, {2, 88, COLONIZER, {2, 16, -1}}, {2, 88, WAYPOINT, {2, 1, 1, 16, 0, -1}},
  {3, 96, MESSAGES, {-1, 54, 1}}, {3, 96, QUEUE, {13, 0, 1, 1, 30, 0}}, {3, 96, MESSAGES, {1, -1, 0}}, {3, 96, COMMAND, {1, 13}},
  {3, 104, QUEUE, {16, 0, 1, 7, 3, 1}}, {3, 104, QUEUE, {16, 1, 1, 8, 3, 1}}, {3, 104, CARGO, {3, 0, 0, 0, 210}}, {3, 104, COMMAND, {2, 3}},
  {3, 104, MESSAGES, {3, -1, 0}}, {3, 104, COMMAND, {1, 16}}, {3, 112, TRANSPORT, {3, 1, 16, -1, 512}}, {3, 112, WAYPOINT, {3, 1, 1, 16, 1, -1}},
  {3, 112, WAYPOINT, {3, 1, 1, 16, -1, -1}}, {3, 112, COMMAND, {2, 0}}, {3, 112, SUMMARY, {1, 9}}, {3, 120, SUMMARY, {1, 9}}, {4, 128, COMMAND, {2, 4}},
  {4, 128, SUMMARY, {1, 14}}, {4, 128, SUMMARY, {2, 4}}, {4, 128, COMMAND, {1, 13}}, {4, 128, SUMMARY, {1, 21}}, {4, 136, QUEUE, {13, 1, 2, 2, 1, 0}},
  {5, 144, CARGO, {2, 0, 0, 0, 25}}, {5, 144, WAYPOINT, {2, 1, 1, 14, -1, -1}}, {5, 144, VIEW, {3, -1}}, {5, 144, COMMAND, {2, 2}},
  {5, 152, COLONIZER, {2, 14, -1}}, {5, 152, WAYPOINT, {3, 1, 1, 13, -1, -1}}, {5, 152, VIEW, {0, -1}}, {5, 152, COMMAND, {2, 3}},
  {5, 152, MESSAGES, {9999, -1, 0}}, {5, 152, COMMAND, {1, 16}}, {6, 160, TRANSPORT, {3, 1, 12, -1, 502}}, {6, 160, WAYPOINT, {3, 1, 1, 12, 1, -1}},
  {6, 160, WAYPOINT, {3, 1, 1, 12, -1, -1}}, {6, 160, COMMAND, {2, 3}}, {6, 160, WAYPOINT, {3, 2, 1, 13, -1, -1}},
  {6, 168, TRANSPORT, {3, 2, 13, -1, 512}}, {6, 168, QUEUE, {13, 1, 2, 2, 1, 0}}, {6, 168, COMMAND, {1, 13}}, {7, 176, CARGO, {6, 0, 0, 0, 25}},
  {7, 176, COLONIZER, {6, 18, -1}}, {7, 176, VIEW, {3, -1}}, {7, 176, QUEUE, {13, 1, 2, 2, 3, 0}}, {7, 176, VIEW, {0, -1}},
  {7, 184, MESSAGES, {-1, 56, 1}}, {7, 184, MESSAGES, {3, -1, 0}}, {7, 184, QUEUE, {16, 0, 1, 1, 10, 1}}, {7, 184, QUEUE, {16, 1, 1, 0, 10, 1}},
  {7, 184, COMMAND, {1, 16}}, {7, 184, MESSAGES, {4, -1, 0}}, {7, 192, SUMMARY, {2, 512}}, {7, 192, QUEUE, {13, 2, 2, 0, 2, 0}},
  {8, 200, COLONIZER, {10, 8, -1}}, {8, 200, CARGO, {7, 0, 0, 0, 50}}, {8, 200, WAYPOINT, {7, 1, 1, 8, 2, -1}}, {8, 200, COMMAND, {2, 7}},
  {8, 208, COLONIZER, {7, 17, -1}}, {8, 208, COLONIZER, {7, 8, -1}}, {8, 208, WAYPOINT, {8, 1, 1, 9, -1, -1}}, {8, 208, COMMAND, {2, 8}},
  {8, 216, MESSAGES, {-1, 45, 1}}, {8, 216, RESEARCH, {1, 6, 30}}, {8, 216, MESSAGES, {9999, -1, 0}}, {8, 216, SUMMARY, {1, 5}},
  {8, 224, RESEARCH, {1, 6, 30}}, {9, 232, RESEARCH, {1, 3, 30}}, {9, 232, MESSAGES, {-1, 125, 1}}, {9, 240, COLONIZER, {9, 2, -1}},
  {9, 240, COMMAND, {2, 9}}, {9, 240, CARGO, {9, 0, 0, 0, 25}}, {9, 240, SUMMARY, {1, 2}}, {9, 240, WAYPOINT, {0, 1, 1, 4, -1, -1}},
  {9, 240, WAYPOINT, {0, 1, 1, 2, -1, -1}}, {10, 248, MESSAGES, {-1, 89, 1}}, {10, 248, QUEUE, {14, 0, 1, 1, 3, 1}}, {10, 248, QUEUE, {14, 1, 1, 0, 3, 1}},
  {10, 248, PRESET, {0}}, {10, 248, COMMAND, {1, 14}}, {10, 256, PRESET, {0}}, {10, 256, QUEUE, {13, 1, 2, 2, 1, 0}},
  {10, 256, QUEUE, {13, 2, 2, 3, 1, 0}}, {10, 256, COMMAND, {1, 13}}, {10, 256, SUMMARY, {1, 23}}, {11, 264, WAYPOINT, {0, 1, 1, 10, -1, -1}},
  {11, 264, COMMAND, {2, 0}}, {11, 264, WAYPOINT, {1, 1, 1, 13, 5, -1}}, {11, 264, COMMAND, {2, 1}}, {11, 264, WAYPOINT, {4, 1, 1, 13, -1, -1}},
  {11, 264, WAYPOINT, {8, 1, 2, 512, -1, -1}}, {11, 272, COLONIZER, {2, 4, -1}}, {11, 272, COMMAND, {2, 2}}, {11, 272, CARGO, {11, 0, 0, 0, 210}},
  {11, 272, COMMAND, {2, 11}}, {11, 272, WAYPOINT, {11, 1, 1, 5, -1, -1}}, {11, 272, WAYPOINT, {11, 1, 1, 5, 1, -1}},
  {11, 272, TRANSPORT, {11, 1, 5, -1, 492}}, {11, 280, QUEUE, {13, 0, 1, 8, 70, 0}}, {11, 280, RESEARCH, {3, 5, 30}}, {11, 280, COMMAND, {2, 8}},
  {11, 280, MESSAGES, {11, -1, 0}}, {11, 280, MESSAGES, {13, -1, 0}}, {11, 288, MESSAGES, {9999, -1, 0}}, {12, 296, SUMMARY, {2, 3}},
  {12, 296, SUMMARY, {8, -1}}, {12, 296, MESSAGES, {1, -1, 0}}, {12, 296, COMMAND, {2, 8}}, {12, 304, MESSAGES, {5, -1, 0}},
  {12, 304, MESSAGES, {6, -1, 0}}, {12, 304, COMMAND, {1, 18}}, {12, 312, QUEUE, {13, 1, 2, 3, 2, 0}}, {12, 312, QUEUE, {8, 0, 1, 12, 2, 1}},
  {12, 312, COMMAND, {1, 8}}, {13, 320, TRANSPORT, {0, 1, 8, -1, 492}}, {13, 320, CARGO, {0, 0, 0, 0, 210}}, {13, 320, MESSAGES, {3, -1, 0}},
  {13, 320, RESEARCH, {5, 2, 30}}, {13, 328, DESIGNER, {4, -1}}, {13, 328, DESIGNER, {1, 7}}, {13, 328, DESIGNER, {1, -1}}, {13, 328, DESIGNER, {4, 8}},
  {13, 336, DESIGNER, {4, -1}}, {13, 336, QUEUE, {13, 1, 2, 6, 1, 0}}, {13, 336, QUEUE, {13, 0, 1, 8, 100, 0}}, {13, 344, MESSAGES, {9999, -1, 0}},
  {13, 344, WAYPOINT, {8, 1, 1, 13, -1, -1}}, {14, 352, QUEUE, {2, 0, 1, 4, 2, 1}}, {14, 352, PRESET, {1}}, {14, 352, COMMAND, {1, 2}},
  {14, 352, COMMAND, {1, 17}}, {15, 360, WAYPOINT, {8, 1, 1, 11, -1, -1}}, {15, 360, CARGO, {6, 0, 0, 0, 210}}, {15, 360, TRANSPORT, {6, 1, 5, -1, 492}},
  {15, 368, WAYPOINT, {11, 1, 1, 13, -1, -1}}, {16, 376, WAYPOINT, {4, 1, 1, 5, -1, -1}}, {16, 376, COMMAND, {2, 7}},
  {16, 376, WAYPOINT, {7, 1, 1, 12, -1, -1}}, {16, 376, WAYPOINT, {7, 1, 2, 5, 4, -1}}, {16, 376, QUEUE, {13, 0, 1, 1, 60, 0}},
  {16, 376, QUEUE, {13, 1, 1, 0, 60, 0}}, {16, 376, RESEARCH, {2, 3, 30}}, {17, 384, WAYPOINT, {0, 1, 1, 13, -1, -1}}, {17, 384, MESSAGES, {9999, -1, 0}},
  {18, 392, QUEUE, {13, 0, 2, 3, 1, 0}}, {18, 392, MESSAGES, {5, -1, 0}}, {18, 392, COMMAND, {1, 16}}, {19, 400, CARGO, {11, 0, 0, 0, 210}},
  {19, 400, TRANSPORT, {11, 1, 5, -1, 492}}, {19, 400, TRANSPORT, {11, 2, 13, -1, 482}}, {19, 400, CARGO, {1, 0, 0, 0, 210}}, {19, 400, COMMAND, {2, 1}},
  {19, 408, TRANSPORT, {1, 1, 2, -1, 492}}, {19, 408, TRANSPORT, {1, 2, 13, -1, 482}}, {19, 408, QUEUE, {16, 2, 1, 5, 1, 1}},
  {19, 408, WAYPOINT, {6, 1, 1, 13, -1, -1}}, {20, 416, WAYPOINT, {8, 1, 1, 6, -1, -1}}, {20, 416, RESEARCH, {3, 1, 30}},
  {20, 416, QUEUE, {13, 1, 2, 17, 1, 0}}, {20, 416, DESIGNER, {4, -1}}, {21, 424, CARGO, {0, 0, 0, 0, 210}}, {21, 424, TRANSPORT, {0, 1, 5, -1, 492}},
  {21, 424, ORDER_SET, {0, 492, 515}}, {21, 424, TRANSPORT, {0, 2, 13, -1, 482}}, {21, 432, MESSAGES, {9999, -1, 0}}, {22, 440, COMMAND, {2, 3}},
  {22, 448, QUEUE, {13, 1, 2, 3, 1, 0}}, {22, 448, RESEARCH, {1, 2, 30}}, {22, 448, MESSAGES, {9999, -1, 0}}, {22, 448, QUEUE, {13, 2, 2, 7, 1, 0}},
  {22, 448, DESIGNER, {4, -1}}, {22, 456, WAYPOINT, {4, 1, 2, 516, -1, -1}}, {22, 456, COMMAND, {2, 4}}, {22, 456, SUMMARY, {2, 516}},
  {23, 464, CARGO, {6, 0, 0, 0, 210}}, {23, 464, MESSAGES, {1, -1, 0}}, {23, 464, COMMAND, {2, 4}}, {23, 464, MESSAGES, {2, -1, 0}},
  {23, 464, COMMAND, {2, 6}}, {23, 472, CARGO, {6, 0, 0, 0, 210}}, {23, 472, WAYPOINT, {6, 1, 1, 17, -1, -1}}, {23, 472, WAYPOINT, {6, 1, 1, 17, 1, -1}},
  {23, 472, TRANSPORT, {6, 1, 17, -1, 492}}, {23, 472, MESSAGES, {3, -1, 0}}, {23, 472, COMMAND, {2, 3}}, {23, 472, COMMAND, {2, 2}},
  {23, 480, WAYPOINT, {7, 0, 1, 13, 6, -1}}, {23, 480, QUEUE, {13, 0, 2, 6, 1, 0}}, {23, 480, MESSAGES, {14, -1, 0}}, {23, 480, COMMAND, {2, 4}},
  {23, 480, COMMAND, {2, 8}}, {23, 480, MESSAGES, {9999, -1, 0}}, {23, 480, WAYPOINT, {4, 0, 2, -1, -1, -1}}, {23, 480, WAYPOINT, {8, 1, 1, 1, -1, -1}}, {23, 480, WAYPOINT, {8, 1, 1, 6, -1, -1}},
  {23, 480, WAYPOINT, {8, 2, 1, 0, -1, -1}}, {24, 488, WAYPOINT, {4, 1, 1, 5, -1, -1}}, {24, 488, WAYPOINT, {2, 1, 2, 5, 4, -1}},
  {24, 488, WAYPOINT, {2, 1, 1, 12, -1, -1}}, {24, 488, MESSAGES, {9999, -1, 0}}, {25, 496, MESSAGES, {3, -1, 0}}, {25, 496, VIEW, {3, -1}},
  {25, 496, DESIGNER, {4, -1}}, {25, 496, DESIGNER, {0, 2}}, {25, 504, QUEUE, {13, 0, 2, 2, 3, 0}}, {25, 504, MESSAGES, {4, -1, 0}},
  {25, 504, QUEUE, {17, 2, 1, 5, 2, 1}}, {25, 504, MESSAGES, {6, -1, 0}}, {25, 504, RESEARCH, {2, 3, 30}}, {25, 504, MESSAGES, {9999, -1, 0}},
  {25, 504, COMMAND, {1, 17}}, {26, 512, MESSAGES, {4, -1, 0}}, {26, 512, COLONIZER, {9, 0, -1}}, {26, 512, COMMAND, {2, 9}},
  {26, 512, COLONIZER, {9, 1, -1}}, {26, 512, COLONIZER, {10, 23, -1}}, {26, 512, COLONIZER, {10, 0, -1}}, {26, 512, MESSAGES, {9999, -1, 0}},
  {26, 520, QUEUE, {13, 1, 2, 3, 3, 0}}, {26, 520, WAYPOINT, {4, 1, 2, 517, -1, -1}}, {26, 520, COLONIZER, {4, 5, -1}}, {26, 520, SUMMARY, {2, 517}},
  {26, 520, SUMMARY, {2, 4}}, {26, 520, COMMAND, {2, 4}}, {27, 528, WAYPOINT, {4, 0, 2, 517, -1, -1}}, {27, 528, COMMAND, {2, 4}},
  {27, 528, MESSAGES, {1, -1, 0}}, {27, 528, CARGO, {12, 0, 0, 0, 630}}, {27, 528, COMMAND, {2, 12}}, {27, 528, COMMAND, {2, 8}},
  {27, 536, COMMAND, {2, 11}}, {27, 536, MESSAGES, {8, -1, 0}}, {27, 536, MESSAGES, {9999, -1, 0}}, {27, 544, QUEUE, {13, 0, 2, 8, 10, 0}},
  {27, 544, DESIGNER, {4, -1}}, {28, 552, WAYPOINT, {4, 1, 1, 5, -1, -1}}, {28, 552, COMMAND, {2, 4}}, {28, 552, MESSAGES, {6, -1, 0}},
  {28, 552, WAYPOINT, {12, 1, 1, 10, -1, -1}}, {28, 552, COMMAND, {2, 12}}, {28, 552, MESSAGES, {9999, -1, 0}}, {29, 560, WAYPOINT, {3, 1, 1, 13, -1, 5}},
  {29, 560, COMMAND, {2, 3}}, {29, 560, MESSAGES, {6, -1, 0}}, {29, 560, WAYPOINT, {13, 1, 1, 10, -1, -1}}, {29, 560, ROUTE, {13, 10}},
  {29, 568, MESSAGES, {17, -1, 0}}, {29, 568, RESEARCH, {3, 0, 30}}, {29, 568, MESSAGES, {9999, -1, 0}}, {29, 568, WAYPOINT, {6, 0, 1, 17, 5, -1}},
  {29, 568, COMMAND, {2, 6}}, {29, 576, DESIGNER, {4, -1}}, {29, 576, QUEUE, {13, 0, 2, 9, 10, 0}}, {30, 584, MESSAGES, {5, -1, 0}},
  {30, 584, MESSAGES, {9999, -1, 0}}, {30, 584, COMMAND, {2, 14}}, {31, 592, MESSAGES, {6, -1, 0}}, {31, 592, COMMAND, {1, 5}},
  {31, 592, QUEUE, {5, 0, 1, 8, 100, 1}}, {31, 592, MESSAGES, {9999, -1, 0}}, {32, 600, MESSAGES, {2, -1, 0}}, {32, 600, MESSAGES, {18, -1, 0}},
  {32, 600, COMMAND, {2, 12}}, {33, 608, MESSAGES, {10, -1, 0}}, {33, 608, QUEUE, {13, 0, 2, 9, 10, 0}}, {33, 608, MESSAGES, {9999, -1, 0}},
  {33, 608, COMMAND, {1, 13}}, {34, 616, MESSAGES, {9999, -1, 0}}, {35, 624, MESSAGES, {9999, -1, 0}}, {36, 632, MESSAGES, {9999, -1, 0}},
};
enum { FACTS = sizeof facts / sizeof facts[0] };

static uint32_t g_fleets, g_lists, g_queues, g_design, g_names;
static struct Fleet *fleet(unsigned n) { return (struct Fleet *)LIN(g_fleets) + n; }
static struct Waypoint *waypoint(unsigned n, unsigned k) { return (struct Waypoint *)((uint8_t *)LIN(fleet(n)->waypoints) + sizeof(struct WaypointListHdr)) + k; }
static struct Planet *planet(unsigned id) { return LIN(rt_call_orig(7, 0x01e4, FAR_CDECL, 1, id)); }
static uint32_ua *entry(unsigned id, unsigned k) { return (uint32_ua *)((struct ProdQueueHdr *)LIN(planet(id)->queue) + 1) + k; }
static struct ProdQueueHdr *queue(unsigned id) { return LIN(planet(id)->queue); }
static struct ShipDesign *design(void) { return LIN(g_design); }

static uint16_t g_parent, g_combo;
static uint32_t block(uint32_t size)
{
  uint32_t at = GlobalLock(GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size));
  CHECK(at != 0);
  return at;
}
static uint32_t ds_text(const char *text)
{
  strcpy((char *)LINN(room(TEXT)), text);
  return MK_FP(MEM_SEL_DGROUP, room(TEXT));
}
/* All fleets and queues that the 36 years need, and a window with a combo box that takes the place of the ship designer. */
static void make_world(void)
{
  g_fleets = block(FLEETS * sizeof(struct Fleet) + FLEETS * 4);
  g_lists = block(FLEETS * (4 + WAYPOINTS * sizeof(struct Waypoint)));
  g_queues = block(PLANETS * (4 + ENTRIES * 4));
  g_design = block(sizeof(struct ShipDesign));
  g_names = block(64);
  strcpy(LIN(g_names), "Teamster");
  uint32_t table = g_fleets + FLEETS * sizeof(struct Fleet);
  for (unsigned n = 0; n < FLEETS; n++) {
    struct Fleet *f = fleet(n);
    f->id = (uint16_t)n;
    f->version = 7;
    f->waypoints = g_lists + n * (4 + WAYPOINTS * sizeof(struct Waypoint));
    ((struct WaypointListHdr *)LIN(f->waypoints))->capacity = WAYPOINTS;
    ((uint32_ua *)LIN(table))[n] = g_fleets + n * sizeof(struct Fleet);
  }
  DS_D(0xba) = table;
  g_fleet_count = FLEETS;
  /* the player starts with one planet in sight: now they have seen all of them */
  uint32_t planets = block(PLANETS * sizeof(struct Planet));
  CHECK(g_planet_count_in_game == PLANETS && g_planet_count == 1);
  for (unsigned id = 0; id < PLANETS; id++) memcpy((struct Planet *)LIN(planets) + id, live_planet(0), sizeof(struct Planet)), ((struct Planet *)LIN(planets))[id].id = (uint16_t)id;
  DS_D(DS_PLANET_PTR) = planets;
  g_planet_count = PLANETS;
  for (unsigned id = 0; id < PLANETS; id++) {
    planet(id)->queue = g_queues + id * (4 + ENTRIES * 4);
    queue(id)->capacity = ENTRIES;
  }
  uint32_t nothing = MK_FP(MEM_SEL_DGROUP, room(RECORD));
  *(uint8_t *)LIN(nothing) = 0;
  g_parent = CreateWindow(ds_text("STATIC"), nothing, WS_POPUP, 0, 0, 200, 200, 0, 0, DS_W(0x54f4), 0);
  g_combo = CreateWindow(ds_text("COMBOBOX"), nothing, WS_CHILD | CBS_DROPDOWNLIST, 0, 0, 100, 100, g_parent, COMBO, DS_W(0x54f4), 0);
  CHECK(g_parent != 0 && g_combo != 0);
  for (unsigned n = 0; n < 10; n++) SendMessage(g_combo, CB_ADDSTRING, 0, ds_text("Hull"));
  /* the main window stays hidden: the panes cannot paint what the scenarios make up */
  uint16_t frame = g_hwnd_map;
  while (GetParent(frame) != 0) frame = GetParent(frame);
  ShowWindow(frame, SW_HIDE);
  empty_queue();
}

static struct Waypoint some_waypoint(void)
{
  struct Waypoint w = {.target_id = (uint16_t)rn(PLANETS), .flags = (uint16_t)((rn(8) ? 1 : 2) << 8 | rn(11) << 4 | (rn(2) ? rn(10) : 0))};
  if (rn(8) == 0) w.target_id = (uint16_t)(ENEMY + rn(6));
  for (unsigned k = 0; k < 5; k++) w.cargo_orders[k] = (uint16_t)(rn(3) ? 0 : rn(10) << 12 | (rn(2) ? 0 : rn(4096)));
  return w;
}
static uint32_t some_entry(void) { return rn(64) << 20 | prod_entry((uint16_t)rn(18), (uint16_t)(1 + rn(120)), (uint16_t)(1 + rn(2))); }
static void make_name(uint16_t number)
{
  strcpy((char *)design()->name, LINN((uint16_t)rt_call_orig(8, 0x8df4, FAR_CDECL, 1, number)));
}
/* The designs of the tutorial, as the player makes them: the year, the slots, the picture and the string number of the name. */
static void some_design(unsigned turn)
{
  static const struct { uint8_t turn; struct DesignSlot slots[7]; uint16_t picture, name; } designs[] = {
    {13, {{1, 3, 1}, {2, 1, 1}, {128, 2, 1}, {128, 2, 1}}, 0, 0}, {20, {{512, 0, 1}}, 137, 1219}, {22, {{1, 4, 1}, {0, 0, 0}, {256, 1, 3}}, 0, 513},
    {25, {{1, 4, 1}, {4096, 0, 1}}, 0, 0}, {27, {{1, 10, 1}, {16, 3, 1}, {16, 3, 1}, {16, 3, 1}, {8, 2, 2}, {4096, 5, 1}, {2048, 5, 1}}, 25, 0},
    {29, {{1, 10, 2}, {64, 1, 4}, {64, 1, 4}, {4096, 5, 1}}, 0, 0}};
  unsigned n = rn(6);
  for (unsigned k = 0; k < 6; k++)
    if (designs[k].turn == turn) n = k;
  memset(design(), 0, sizeof(struct ShipDesign));
  memcpy(design()->slots, designs[n].slots, sizeof designs[n].slots);
  design()->picture = designs[n].picture;
  if (designs[n].name != 0) make_name(designs[n].name);
  if (rn(3) == 0) return;
  struct DesignSlot *slot = &design()->slots[rn(7)];
  switch (rn(6)) {
    case 0: memset(slot, 0, sizeof *slot); break;
    case 1: slot->count = (uint8_t)rn(5); break;
    case 2: slot->item = (uint8_t)rn(12); break;
    case 3: slot->category = (uint16_t)(1u << rn(13)); break;
    case 4: design()->picture = (uint16_t)rn(140); break;
    default: strcpy((char *)design()->name, "Something");
  }
}

/* Nothing special: every fleet goes somewhere, every planet builds something. */
static void some_state(unsigned turn, unsigned step)
{
  static const uint16_t kinds[] = {0, 1, 2, 4, 8};
  g_current_turn = (uint16_t)turn;
  g_tutorial_step = (uint16_t)step;
  g_tutorial_paragraph = (uint16_t)(step + rn(8));
  g_tutorial_help = (uint16_t)rn(5000);
  g_tutorial_last_warning = (uint16_t)(rn(3) ? ANY : 487 + rn(6));
  g_tutorial_flags = (uint8_t)(rn(4) ? 1 : rn(8) << 5 | 1);
  g_tutorial_flags_high = (uint8_t)((rn(4) ? 0 : rn(8) << 3) | (rn(3) ? 0 : 4) | (rn(12) ? 0 : 2) | rn(2));
  g_ui_flags_a_maybe = (uint8_t)(g_ui_flags_a_maybe & ~2);
  if (rn(40) == 0) g_ui_flags_a_maybe |= 2;
  for (unsigned n = 0; n < FLEETS; n++) {
    struct Fleet *f = fleet(n);
    f->id = (uint16_t)n;
    static const uint8_t counts[] = {1, 1, 2, 2, 3, 5, 6, 0};
    f->waypoint_count = counts[rn(8)];
    ((struct WaypointListHdr *)LIN(f->waypoints))->count = (uint8_t)f->waypoint_count;
    for (unsigned k = 0; k < WAYPOINTS; k++) *waypoint(n, k) = some_waypoint();
    memset(f->cargo, 0, sizeof f->cargo);
    if (rn(3) == 0) f->cargo[rn(4)] = rn(300);
    f->fuel = rn(3) ? rn(500) : 383;
    f->planet_id = (uint16_t)(rn(3) == 0 ? ANY : rn(2) ? 13 : rn(PLANETS));
    memset(f->ship_count, 0, sizeof f->ship_count);
    f->ship_count[rn(16)] = 1;
    f->flags = (uint8_t)rn(8);
    f->name = rn(2) ? g_names : 0;
  }
  for (unsigned id = 0; id < PLANETS; id++) {
    queue(id)->count = (uint8_t)rn(6);
    for (unsigned k = 0; k < ENTRIES; k++) *entry(id, k) = some_entry();
    planet(id)->installations_2 = (planet(id)->installations_2 & ~0x800000u) | (rn(2) ? 0x800000u : 0);
    planet(id)->route_target = (uint16_t)(rn(4) ? 0 : 1 + rn(PLANETS));
  }
  g_message_count = 0;
  g_comment_chain_count = 20;
  g_message_current_index = (uint16_t)rn(20);
  for (unsigned k = 0; k < 16; k++) g_message_filter[k] = (uint8_t)(rn(2) ? 0 : rn(256));
  g_selection_kind_maybe = (uint16_t)(1 + rn(2));
  if (rn(4) == 0 && g_selection_kind_maybe != 1) fleet(FLEETS - 1)->id = FLEETS + 50;
  g_cursor_planet_maybe = (uint16_t)(rn(3) ? rn(PLANETS) : 13);
  g_current_fleet_id = (uint16_t)rn(FLEETS);
  g_cursor_target_maybe = (uint16_t)rn(PLANETS);
  g_message_goto_kind = kinds[rn(5)];
  g_message_goto_subject = (uint16_t)rn(PLANETS);
  g_selection_mode = kinds[rn(5)];
  g_selected_planet = (uint16_t)rn(PLANETS);
  g_selected_fleet = (uint16_t)(rn(6) ? rn(FLEETS) : ANY);
  g_selected_map_object = 0;
  g_selected_waypoint_index_maybe = 1;
  DS_D(0x4bf0) = fleet(g_current_fleet_id)->waypoints;
  g_transfer_mode = (uint16_t)(rn(3) == 0 ? ANY : rn(3));
  g_production_list = rn(2) ? g_design : 0;
  g_hwnd_modeless_dialog = (uint16_t)(rn(2) ? 0 : g_parent);
  g_battle_tokens = rn(2) ? g_design : 0;
  g_research_percent_edited = (uint16_t)(rn(2) ? ANY : rn(100));
  g_zip_production_name_x = (uint16_t)(rn(2) ? ANY : rn(100));
  g_hwnd_zip_order_dialog_maybe = (uint16_t)(rn(2) ? 0 : g_parent);
  g_merge_fleet_indices = (uint16_t)(rn(2) ? 0 : room(MERGE));
  g_report_fields_ptr_maybe = (uint16_t)(rn(4) ? room(REPORT) : 0);
  static const uint16_t columns[] = {4, 11, 2, 1};
  DS_W(room(REPORT + 10)) = columns[rn(4)];
  DS_W(room(REPORT + 12)) = rn(3) == 0;
  DS_W(room(REPORT + 46)) = (uint16_t)(rn(3) ? 3 : rn(4));
  struct Player *player = player_row(0);
  player->design_count = (uint8_t)(6 + rn(5));
  player->fleet_and_sb_counts = (uint16_t)((rn(4) ? 9 + rn(3) : FLEETS) | rn(3) << 12);
  player->research_percent = (int8_t)(rn(4) ? 30 : 15);
  player->research_fields = (uint8_t)(rn(6) | rn(7) << 4);
  g_view_flags = (uint16_t)(rn(3) ? 0x4e0 | rn(6) : rn(2048));
  g_designer_window = (uint16_t)(rn(2) ? 0 : g_parent);
  g_designer_view = (uint16_t)(rn(2) ? 4 : rn(5));
  g_designing_starbases = (uint16_t)rn(2);
  g_design_shown = g_design;
  own_ship_design(2)->slots[0].item = (uint8_t)(rn(2) ? 4 : 3);
  own_ship_design(9)->flags = (uint8_t)(rn(2) ? 2 : 0);
  some_design(turn);
  SendMessage(g_combo, CB_SETCURSEL, (uint16_t)rn(10), 0);
  g_order_combos[1] = g_combo;
  g_zip_preset0_in_use = (uint8_t)rn(2);
  DS_W(room(ANSWER)) = (uint16_t)rn(2);
}

static void satisfy_waypoint(unsigned n, unsigned k, uint16_t kind, int target, int task, int warp)
{
  struct Waypoint *w = waypoint(n, k);
  if (fleet(n)->waypoint_count < k) fleet(n)->waypoint_count = (uint16_t)k;
  if (target != -1) w->target_id = (uint16_t)target;
  w->flags = (uint16_t)(kind << 8 | (warp == -1 ? rn(11) : (unsigned)warp) << 4 | (task == -1 ? 0 : (unsigned)task));
}
/* The player has done this. */
static void satisfy(const struct Fact *fact)
{
  const int16_t *a = fact->a;
  switch ((enum Check)fact->check) {
    case WAYPOINT: satisfy_waypoint((unsigned)a[0], (unsigned)a[1], (uint16_t)a[2], a[3], a[4], a[5]); break;
    case COLONIZER:
      satisfy_waypoint((unsigned)a[0], 1, 1, a[1], 2, a[2]);
      memset(fleet((unsigned)a[0])->cargo, 0, 16);
      fleet((unsigned)a[0])->cargo[3] = 25;
      break;
    case CARGO:
      for (unsigned k = 0; k < 4; k++) fleet((unsigned)a[0])->cargo[k] = (uint32_t)a[1 + k];
      break;
    case TRANSPORT:
      satisfy_waypoint((unsigned)a[0], (unsigned)a[1], 1, a[2], 1, a[3]);
      memcpy(waypoint((unsigned)a[0], (unsigned)a[1])->cargo_orders, LIN(MK_FP(SELECTOR, a[4])), 10);
      if (rn(12) == 0) waypoint((unsigned)a[0], (unsigned)a[1])->cargo_orders[rn(5)] ^= (uint16_t)(1u << rn(16));
      break;
    case COMMAND:
      g_selection_kind_maybe = (uint16_t)a[0];
      if (a[0] == 1) g_cursor_planet_maybe = (uint16_t)a[1], fleet(FLEETS - 1)->id = FLEETS - 1;
      else g_current_fleet_id = (uint16_t)a[1], DS_D(0x4bf0) = fleet((unsigned)a[1])->waypoints;
      break;
    case SUMMARY:
      g_selection_mode = (uint16_t)a[0];
      if (a[0] == 1) g_selected_planet = (uint16_t)a[1];
      if (a[0] == 2) {
        g_selected_fleet = (uint16_t)rn(FLEETS);
        if (a[1] < FLEETS) g_selected_fleet = (uint16_t)a[1];
        else ((uint32_ua *)LIN(g_fleet_table))[FLEETS - 1] = g_fleets + (FLEETS - 1) * sizeof(struct Fleet), g_selected_fleet = FLEETS - 1, fleet(FLEETS - 1)->id = (uint16_t)a[1];
      }
      break;
    case MESSAGES:
      if (a[0] == ALL) g_message_current_index = (uint16_t)(g_comment_chain_count - 1);
      else if (a[0] != -1 && (int16_t)g_message_current_index < a[0]) g_message_current_index = (uint16_t)a[0];
      if (a[2] != 0) g_message_filter[a[1] >> 3] |= (uint8_t)(1 << (a[1] & 7));
      break;
    case RESEARCH:
      player_row(0)->research_fields = (uint8_t)(a[0] | a[1] << 4);
      player_row(0)->research_percent = (int8_t)a[2];
      break;
    case QUEUE: {
      unsigned id = (unsigned)a[0], at = (unsigned)a[1];
      *entry(id, at) = prod_entry((uint16_t)a[3], (uint16_t)a[4], (uint16_t)a[2]);
      if (queue(id)->count <= at) queue(id)->count = (uint8_t)(at + 1 + rn(3));
      if (rn(2)) queue(id)->count = (uint8_t)(3 + rn(3));
      planet(id)->installations_2 = (planet(id)->installations_2 & ~0x800000u) | (a[5] == 1 ? 0x800000u : 0);
      break;
    }
    case PRESET:
      memcpy(LINN(0x2584), LIN(MK_FP(SELECTOR, 430 + 26 * a[0])), 26);
      g_zip_preset0_in_use = 1;
      break;
    case VIEW: g_view_flags = (uint16_t)(0x4e0 | a[0]); break;
    case DESIGNER:
      g_designer_window = g_parent;
      if (a[0] != -1) g_designer_view = (uint16_t)a[0];
      if (a[1] != -1) SendMessage(g_combo, CB_SETCURSEL, (uint16_t)a[1], 0);
      break;
    case ORDER_SET:
      memcpy(LINN(DATA), LIN(MK_FP(SELECTOR, a[1])), 10);
      strcpy(LINN(DATA + 10), LINN((uint16_t)rt_call_orig(8, 0x8df4, FAR_CDECL, 1, (uint16_t)a[2])));
      DS_B(DATA + 23) = 1;
      if (rn(4) == 0) DS_B(DATA + 10 + rn(4)) = 'x';
      if (rn(6) == 0) DS_W(DATA + 2 * rn(5)) = (uint16_t)rn(65536);
      break;
    case ROUTE: planet((unsigned)a[0])->route_target = (uint16_t)(a[1] + 1); break;
  }
}
/* The state of a step: the first things it asks for are mostly done, the others now and then. */
static void state_of_step(unsigned turn, unsigned step)
{
  unsigned first = 0;
  while (first < FACTS && facts[first].step != step) first++;
  unsigned count = 0;
  while (first + count < FACTS && facts[first + count].step == step) count++;
  some_state(turn, step);
  unsigned done = rn(count + 2);
  bool careful = rn(3) == 0;
  for (unsigned n = 0; n < count; n++)
    if (n < done ? careful || rn(6) != 0 : rn(5) == 0) satisfy(&facts[first + n]);
  /* the original reads the fleet at the selected planet without a look whether it is there */
  if (g_selection_kind_maybe == 1) fleet(FLEETS - 1)->id = FLEETS - 1;
  else if (turn == 27 && rn(2)) fleet(12)->id = 13; /* merged with another one */
}
/* A step of its year, or now and then of another one. */
static unsigned g_turn, g_step;
static void any_step(void)
{
  const struct Fact *fact = &facts[rn(FACTS)];
  g_turn = fact->turn;
  g_step = fact->step;
}

static void whole_steps(void)
{
  if (live_want("663a")) {
    difftest_set_extent(31, 0x663a, 0x9a84 - 0x663a, "check_tutorial_step");
    static const uint16_t beginning[] = {0, 40, 48, 96, 128, 144, 160, 176, 200, 232, 248, 264, 296, 320, 352, 360, 376, 384, 392, 400, 416, 424, 440, 464, 488, 496,
                                         512, 528, 552, 560, 584, 592, 600, 608, 616, 624, 632, 640};
    for (unsigned turn = 0; turn < 37; turn++)
      for (unsigned step = beginning[turn]; step < beginning[turn + 1]; step += STEP_SIZE)
        for (unsigned i = 0; i < 100; i++) {
          state_of_step(turn, step);
          DIFF(31, 0x663a, FAR_CDECL);
        }
    for (unsigned i = 0; i < 80; i++) {
      any_step();
      state_of_step(i % 3 == 0 ? 37 + rn(5) : i % 3 == 1 ? rn(37) : g_turn, i % 3 == 2 ? g_step + 1 + rn(7) : g_step);
      DIFF(31, 0x663a, FAR_CDECL);
    }
  }
  if (live_want("61b0"))
    for (unsigned i = 0; i < 700; i++) {
      any_step();
      state_of_step(g_turn, g_step);
      if (i % 25 == 0) g_current_turn = 36, g_tutorial_step = 632, g_message_current_index = 19;
      if (i % 25 == 1) g_current_turn = 40;
      if (i % 25 == 2) g_current_turn = 5, g_tutorial_step = 632;
      if (i % 50 == 0) g_tutorial_last_warning = 516;
      g_ui_flags_b_maybe |= 8;
      DIFF(31, 0x61b0, FAR_CDECL);
    }
}

/* ---- the checks one by one ---- */

static void one_check(enum Check check, unsigned n)
{
  if (check == WAYPOINT) DIFF(31, 0x9fe0, FAR_CDECL, facts[n].a[0], facts[n].a[1], facts[n].a[2], facts[n].a[3], rn(3) ? facts[n].a[4] : (int)rn(4), rn(3) ? facts[n].a[5] : (int)rn(11));
  if (check == COLONIZER) DIFF(31, 0xa1cc, FAR_CDECL, facts[n].a[0], facts[n].a[1], facts[n].a[2]);
  if (check == CARGO) {
    struct Fleet *f = fleet((unsigned)facts[n].a[0]);
    unsigned kind = rn(9);
    if (kind < 4) f->cargo[kind] += 1 + rn(65536 * 2);
    bool other = rn(4) == 0;
    uint32_t at = rn(20) == 0 ? 0 : ((uint32_ua *)LIN(g_fleet_table))[facts[n].a[0]];
    DIFF(31, 0xa548, FAR_CDECL, (uint16_t)at, (uint16_t)(at >> 16), other ? f->cargo[0] : 0, other ? f->cargo[1] : 0, other ? f->cargo[2] : 0, facts[n].a[4]);
  }
  if (check == TRANSPORT) DIFF(31, 0xa2ea, FAR_CDECL, facts[n].a[0], facts[n].a[1], facts[n].a[2] | (rn(8) ? 0 : 0x8000), facts[n].a[3], facts[n].a[4], SELECTOR);
  if (check == COMMAND) DIFF(31, 0x9e1a, FAR_CDECL, rn(20) ? facts[n].a[0] : 4, facts[n].a[1]);
  if (check == SUMMARY) DIFF(31, 0x9d8a, FAR_CDECL, rn(12) ? facts[n].a[0] : (int)rn(10), facts[n].a[1]);
  if (check == MESSAGES) DIFF(31, 0x9eee, FAR_CDECL, facts[n].a[0], facts[n].a[1], facts[n].a[2]);
  if (check == RESEARCH) DIFF(31, 0x9fae, FAR_CDECL, facts[n].a[0], facts[n].a[1], facts[n].a[2]);
  if (check == QUEUE) DIFF(31, 0xa404, FAR_CDECL, facts[n].a[0], facts[n].a[1], facts[n].a[2], facts[n].a[3], facts[n].a[4], rn(4) ? facts[n].a[5] : -1);
  if (check == PRESET) DIFF(31, 0x9baa, FAR_CDECL, facts[n].a[0]);
  if (check == VIEW) DIFF(31, 0x9ca8, FAR_CDECL, facts[n].a[0], rn(2) ? -1 : (int)rn(9));
  if (check == DESIGNER) DIFF(31, 0xa6e8, FAR_CDECL, facts[n].a[0], facts[n].a[1]);
  if (check == ORDER_SET) DIFF(31, 0x9a84, FAR_CDECL, facts[n].a[0], facts[n].a[1], SELECTOR, facts[n].a[2]);
  if (check == ROUTE) DIFF(31, 0xa10c, FAR_CDECL, rn(5) ? facts[n].a[0] : 99, facts[n].a[1]);
}
static void checks(void)
{
  static const uint16_t offs[] = {0x9fe0, 0xa1cc, 0xa548, 0xa2ea, 0x9e1a, 0x9d8a, 0x9eee, 0x9fae, 0xa404, 0x9baa, 0x9ca8, 0xa6e8, 0x9a84, 0xa10c};
  for (unsigned check = 0; check < sizeof offs / sizeof offs[0]; check++) {
    char tag[8];
    snprintf(tag, sizeof tag, "%04x", offs[check]);
    if (!live_want(tag)) continue;
    for (unsigned i = 0; i < 400; i++) {
      unsigned n;
      do n = rn(FACTS);
      while (facts[n].check != check);
      some_state(rn(3) ? facts[n].turn : rn(37), facts[n].step);
      if (rn(5) == 0) g_tutorial_flags_high |= 2;
      if (rn(4)) satisfy(&facts[n]);
      if (rn(3) == 0) {
        static const uint8_t used[] = {WAYPOINT, COLONIZER, CARGO, TRANSPORT, QUEUE};
        unsigned k = rn(FACTS);
        for (unsigned u = 0; u < sizeof used; u++)
          if (facts[k].check == used[u]) k = rn(FACTS);
        if (facts[k].check == COMMAND) satisfy(&facts[k]);
      }
      one_check((enum Check)check, n);
    }
  }
  if (live_want("9ca8"))
    for (unsigned i = 0; i < 200; i++) {
      some_state(3, 96);
      uint16_t view = (uint16_t)(i % 5 == 0 ? ANY : i % 5 == 1 ? g_view_flags : i % 5 == 2 ? g_view_flags & rn(2048) : i % 5 == 3 ? g_view_flags & 15 : rn(2048));
      DIFF(31, 0x9ca8, FAR_CDECL, view, i % 3 ? (i % 2 ? g_zoom_preset : ANY) : rn(9));
    }
  if (live_want("9d8a"))
    for (unsigned i = 0; i < 40; i++) {
      some_state(3, 96);
      g_ui_flags_a_maybe &= (uint8_t)~2;
      g_tutorial_flags_high &= (uint8_t)~2;
      g_selection_mode = 8; /* a map object */
      g_selected_map_object = (uint16_t)rn(3);
      DS_D(0x188e) = g_queues;
      DIFF(31, 0x9d8a, FAR_CDECL, 8, i % 4 == 0 ? ANY : i % 4 == 1 ? rn(3) : *(uint16_ua *)LIN(g_queues + g_selected_map_object * 18));
    }
  if (live_want("9e1a"))
    for (unsigned i = 0; i < 200; i++) {
      some_state(3, 96);
      g_ui_flags_a_maybe &= (uint8_t)~2;
      g_tutorial_flags_high &= (uint8_t)~2;
      unsigned n = rn(FLEETS - 1);
      fleet(n)->id = (uint16_t)n;
      fleet(FLEETS - 1)->id = FLEETS - 1;
      switch (i % 5) {
        case 0: g_message_goto_kind = 2, g_message_goto_subject = (uint16_t)n; break;
        case 1: g_selection_kind_maybe = 1, fleet(n)->planet_id = g_cursor_planet_maybe; break;
        case 2: g_selection_kind_maybe = 2, g_cursor_target_maybe = 5; break;
        case 3: g_message_goto_kind = 1, g_message_goto_subject = 5; break;
        default: break;
      }
      DIFF(31, 0x9e1a, FAR_CDECL, i % 5 == 2 || i % 5 == 3 ? 1 : 2, i % 5 == 2 || i % 5 == 3 ? 5 : n);
    }
}
/* The checks that no step uses, and the ones with near pointers. */
static void other_checks(void)
{
  for (unsigned i = 0; i < 300; i++) {
    some_state(rn(37), 8 * rn(80));
    unsigned n = rn(FLEETS), k = rn(4);
    struct Waypoint *w = waypoint(n, k);
    uint16_t target = (uint16_t)(rn(5) ? w->target_id : rn(PLANETS));
    if ((w->flags & 0xf00) == 0x200) target |= 0x8000;
    if (live_want("9d08")) DIFF(31, 0x9d08, FAR_CDECL, rn(9) ? n : 99, i % 4 == 0 && fleet(n)->name == 0 ? ANY : i % 2 ? 513 : 1219);
    if (live_want("a150")) {
      if (rn(4)) w->flags = (uint16_t)((w->flags & ~15) | 6);
      w->patrol_warp = (uint16_t)rn(3);
      DIFF(31, 0xa150, FAR_CDECL, rn(9) ? n : 99, k, target, rn(3));
    }
    if (live_want("a264")) {
      if (rn(4)) w->flags = (uint16_t)((w->flags & ~15) | 7);
      w->patrol_range = (uint16_t)rn(3);
      DIFF(31, 0xa264, FAR_CDECL, rn(9) ? n : 99, k, target, rn(2) ? ANY : (w->flags >> 4 & 15), rn(3), rn(3) ? rn(3) : ANY);
    }
    if (live_want("a51e")) {
      g_battle_plan_counts[0] = (uint8_t)rn(5);
      DIFF(31, 0xa51e, FAR_CDECL, (uint16_t)((int)rn(8) - 2));
    }
    if (live_want("a630")) {
      if (rn(8)) g_designer_window = g_parent, g_designer_view = 4;
      unsigned slot = rn(7);
      struct DesignSlot *part = LINN(room(PART));
      *part = design()->slots[slot];
      if (rn(4) == 0) part->count = (uint8_t)rn(5);
      if (rn(6) == 0) part->item ^= 1;
      if (rn(6) == 0) part->category = (uint16_t)(1u << rn(13));
      DIFF(31, 0xa630, FAR_CDECL, slot, room(PART), rn(5));
    }
  }
  if (live_want("a748")) {
    difftest_set_extent(31, 0xa748, 0xab72 - 0xa748, "tutorial_allows");
    static const struct { uint8_t turn; uint16_t step; } designing[] = {{13, 328}, {13, 336}, {20, 416}, {22, 448}, {25, 496}, {27, 544}, {29, 576}};
    for (unsigned i = 0; i < 2600; i++) {
      unsigned n = i % 7;
      some_state(rn(9) ? designing[n].turn : rn(37), rn(9) ? designing[n].step : 8 * rn(80));
      if (rn(9)) g_designer_window = g_parent, g_designer_view = 4;
      unsigned action = i / 7 % 6;
      if (action == 1 || action == 2) {
        static const uint8_t hulls[] = {7, 7, 0, 3, 2, 4, 8};
        g_designer_view = (uint16_t)(rn(5) ? n != 2 && n != 4 : rn(5));
        if (rn(4)) SendMessage(g_combo, CB_SETCURSEL, hulls[n], 0);
      }
      DIFF(31, 0xa748, FAR_CDECL, action);
      if (rn(2)) DIFF(31, 0xa748, FAR_CDECL, 3);
    }
  }
  if (live_want("ab72"))
    for (unsigned i = 0; i < 160; i++) {
      some_state(i % 9 == 0 ? rn(37) : i % 2 ? 23 : 27, 472);
      g_merge_fleet_indices = room(MERGE);
      bool late = rn(5) == 0 ? rn(2) : g_current_turn == 27;
      for (unsigned k = 0; k < 4; k++) DS_W(room((uint16_t)(MERGE + 2 * k))) = (uint16_t)((k < 2) != late ? rn(FLEETS) : ANY);
      if (rn(3) == 0) DS_W(room((uint16_t)(MERGE + 2 * rn(4)))) = (uint16_t)(rn(2) ? ANY : 3);
      DIFF(31, 0xab72, FAR_CDECL);
    }
  if (live_want("9c58"))
    for (unsigned i = 0; i < 80; i++) {
      some_state(3, 96);
      DS_W(0x53f0) = (uint16_t)((DS_W(0x53f0) & ~0x1c0) | rn(8) << 6);
      DIFF(31, 0x9c58, FAR_CDECL, rn(4) && g_tutorial_last_warning != ANY ? g_tutorial_last_warning : 487 + rn(9));
    }
}

/* ---- the windows ---- */

static void DIALOG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  DIFF(31, 0x0000, FAR_PASCAL, window, message, wParam, (uint16_t)(lParam >> 16), (uint16_t)lParam);
}
static void PANIC_BOX(uint16_t message, uint16_t wParam, uint32_t lParam)
{
  DIFF(31, 0x5c1e, FAR_PASCAL, g_parent, message, wParam, (uint16_t)(lParam >> 16), (uint16_t)lParam);
}
static void windows(void)
{
  uint16_t window = DS_W(WINDOW), dc = GetDC(window);
  CHECK(window != 0);
  if (live_want("5cc2"))
    for (unsigned i = 0; i < 12; i++) {
      DS_W(WINDOW) = i % 4 == 3 ? 0 : window;
      DIFF(31, 0x5cc2, FAR_CDECL, i % 3);
      DS_W(WINDOW) = window;
    }
  ShowWindow(window, SW_SHOW);
  if (live_want("6524")) {
    for (unsigned n = 0; n < 640; n++) DIFF(31, 0x6524, FAR_CDECL, room(TEXT), n);
    DS_W(0x164c) = 17;
    ds_text("Read already");
    DIFF(31, 0x6524, FAR_CDECL, room(TEXT), 17);
    DS_W(0x164c) = ANY;
  }
  if (live_want("5cf4"))
    for (unsigned i = 0; i < 160; i++) {
      some_state(0, 8 * (i / 2));
      InvalidateRect(window, 0, 1);
      DIFF(31, 0x5cf4, FAR_CDECL, window);
    }
  if (live_want("0000")) {
    some_state(0, 16);
    DIALOG(window, WM_INITDIALOG, 0, 0);
    DIALOG(window, WM_ERASEBKGND, dc, 0);
    DIALOG(window, WM_CHAR, 'n', 1);
    DIALOG(window, WM_COMMAND, HELP, 0);
    DIALOG(window, WM_COMMAND, 7, 0);
    DIALOG(window, 5, 0, 0);
    DIALOG(window, WM_TIMER, 0, 0);
    DIALOG(window, 0x200, 0, 0);
    InvalidateRect(window, 0, 1);
    DIALOG(window, WM_PAINT, 0, 0);
    for (unsigned i = 0; i < 2; i++) {
      DS_B(0x53f1) = (uint8_t)(i * 0x40);
      DIALOG(window, WM_COMMAND, CLOSE, 0);
    }
    static const uint16_t choices[] = {REPLAY, PLAY_IT, CLOSE};
    for (unsigned i = 0; i < 6; i++) {
      DS_W(room(PRESSED)) = choices[i % 3];
      DS_B(0x53f1) = (uint8_t)(i < 3 ? 0 : 0x52);
      DIALOG(window, WM_COMMAND, PANIC, 0);
      empty_queue();
    }
  }
  if (live_want("5c1e")) {
    static const uint16_t ids[] = {CLOSE, HELP, REPLAY, PLAY_IT, 1};
    PANIC_BOX(WM_ERASEBKGND, dc, 0);
    PANIC_BOX(WM_CTLCOLOR, dc, 6u << 16 | 5);
    PANIC_BOX(WM_CTLCOLOR, dc, 3u << 16 | 5);
    PANIC_BOX(WM_INITDIALOG, 0, 0);
    PANIC_BOX(WM_PAINT, 0, 0);
    for (unsigned i = 0; i < 5; i++) PANIC_BOX(WM_COMMAND, ids[i], 0);
  }
  ReleaseDC(window, dc);
}

/* A packed name in a file is read back with bytes that calls left on the stack behind it (14:0x271a), and those differ under the harness (docs/CONVENTIONS.md
 * rule d). So the default plans of a new game get names here that are too long for a packed name, as in test_seg15.c. */
static void plain_plan_names(void)
{
  enum { DEFAULT_PLANS_AT = 4705, PLANS = 5, NO_NAME = 0x40 };
  for (unsigned n = 0; n < PLANS; n++) {
    struct BattlePlan *plan = LIN(MK_FP(MEM_SEL_SEG(15), DEFAULT_PLANS_AT + n * sizeof *plan));
    plan->flags &= (uint8_t)~NO_NAME;
    strcpy((char *)plan->name, "@@@@@@@@@@@@@@@@@@@@@@@@");
  }
}
/* The settings before and after. */
static void some_settings(void)
{
  some_state(rn(37), 8 * rn(80));
  g_ui_flags_d_maybe = (uint8_t)rn(256);
  g_tutorial_flags_high = (uint8_t)rn(256);
  DS_W(0x168e) = (uint16_t)rn(3);
  DS_W(0x1690) = (uint16_t)rn(2);
  DS_W(0x53fc) = (uint16_t)rn(3);
  DS_W(0x53fe) = (uint16_t)rn(2048);
  DS_W(0x53fa) = (uint16_t)rn(9);
  DS_B(0x2623) = (uint8_t)rn(2);
  for (unsigned k = 0; k < 26; k++) DS_B(0x2584 + k) = (uint8_t)rn(256), DS_B(0x2624 + k) = (uint8_t)rn(256), DS_B(0x5402 + k) = (uint8_t)rn(256);
}
/* The world as it was made: every group of scenarios starts from it. */
static void put_back(const LiveBase *kept)
{
  memcpy(mem_arena(), kept->lo, kept->lo_n);
  memcpy(mem_arena() + mem_rt_base(), kept->rt, kept->rt_n);
  memset(mem_arena() + mem_rt_base() + kept->rt_n, 0, 0x100000); /* what a DIFF may have used since */
}
static void beginning_and_end(const LiveBase *kept)
{
  uint16_t window = DS_W(WINDOW);
  uint32_t game = g_game_id, procedure = g_proc_instance_extra_maybe;
  uint8_t flags = g_game_flags, ui = g_ui_flags_b_maybe;
  for (unsigned i = 0; i < 40; i++) {
    put_back(kept);
    if (live_want("6346")) {
      some_settings();
      g_game_flags = (uint8_t)(i % 4 ? flags | 8 : flags & ~8);
      g_game_id = i % 5 ? game : 0;
      DIFF(31, 0x6346, FAR_CDECL);
      put_back(kept);
    }
    if (live_want("6436")) {
      some_settings();
      DIFF(31, 0x6436, FAR_CDECL);
    }
    if (live_want("64f8") && i < 12) {
      some_settings();
      g_current_turn = (uint16_t)(i % 3 == 0 ? 30 : 7);
      DS_W(room(ANSWER)) = i % 2;
      g_ui_flags_b_maybe |= 8;
      DS_W(WINDOW) = 0;
      DIFF(31, 0x64f8, FAR_CDECL);
    }
    put_back(kept);
    if (live_want("62ea") && i < 16) {
      some_settings();
      g_ui_flags_b_maybe = (uint8_t)(i % 5 == 0 ? ui & ~8 : ui | 8);
      DS_W(WINDOW) = i >= 13 ? window : 0;
      DIFF(31, 0x62ea, FAR_CDECL, i % 2);
    }
    put_back(kept);
    if (live_want("5f14") && i < 30) {
      any_step();
      state_of_step(g_turn, g_step);
      if (i % 5 == 0) g_current_turn = 40;
      if (i % 5 == 1) g_message_current_index = 0, g_current_turn = 0;
      g_tutorial_flags_high = 0;
      g_ui_flags_b_maybe = (uint8_t)(i % 6 == 0 ? ui | 8 : ui & ~8);
      g_game_flags = flags | 8;
      DS_W(WINDOW) = window;
      g_proc_instance_extra_maybe = i % 4 == 2 ? 0 : procedure;
      g_start_window_busy_maybe = i % 12 != 5; /* closing it shows the main window, so only with a new game */
      g_start_window = g_start_window_busy_maybe ? 0 : g_combo;
      if (i % 3 == 2) g_game_id = 0;
      DS_W(room(ANSWER)) = i % 2;
      DIFF(31, 0x5f14, FAR_CDECL, i % 3 == 2 ? i / 3 % 2 : 0);
      empty_queue();
    }
    put_back(kept);
  }
  if (live_want("0000")) {
    some_settings();
    DS_W(WINDOW) = window;
    g_ui_flags_b_maybe |= 8;
    DIALOG(window, WM_DESTROY, 0, 0);
  }
  put_back(kept);
}

static void scenarios(void)
{
  user_wait_hook = answer;
  DS_W(0x14c) = 0;
  make_world();
  ShowWindow(DS_W(WINDOW), SW_HIDE);
  empty_queue();
  const LiveBase *world = live_base_take();
  windows();
  put_back(world);
  whole_steps();
  put_back(world);
  checks();
  put_back(world);
  other_checks();
  put_back(world);
  beginning_and_end(world);
  user_wait_hook = NULL;
}

int main(void) { return live_main(31, targets, sizeof targets / sizeof targets[0], play, scenarios); }
