/* Decompiled code segment 29 (NE segment 29, selector 0x00E8): the battle viewer. Its dialog (VCRDLG) plays the recording of a battle step by step on
 * a board of 10 by 10 squares, with the texts about the step and the selected stack to the right of it; and the counts that the battle report needs. */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/toolhelp.h"
#include "runtime/user.h"
#include "src/info.h"
#include "src/pane.h"

/* The controls of the dialog. */
enum { ID_DONE = 1, ID_CANCEL = 2, ID_HELP = 118, ID_FIRST = 161, ID_BACK = 162, ID_PLAY = 163, ID_FORWARD = 164, ID_LAST = 165 };
/* Bits of g_ui_flags_b_maybe. */
enum { TUTORIAL = 8, PLAYING = 32, DISPLAY_CLASS_MASK = 192, LARGE_DISPLAY = 128 };
/* The board: SQUARES by SQUARES squares of g_battle_cell pixels with a gap between them, from BOARD_EDGE on. */
enum { SQUARES = 10, SQUARE_GAP = 3, BOARD_EDGE = 8, FIRST_SQUARE = 10, SMALL_CELL = 32, LARGE_CELL = 64, SMALL_BOARD = 353, LARGE_BOARD = 673 };
enum { COLUMN_MASK = 15, ROW_SHIFT = 4, NO_SQUARE = 255 };
enum { NO_PHASE = -1, NO_STACK = -1, SLOWEST_ANIMATED = 4 /* the fastest playback speed, at which torpedoes do not fly */ };
enum { FIRST_STARBASE_DESIGN = 16, BATTLE_HEAP = 6, FIRST_RECORD = 18 /* of a heap segment */, NO_RECORD = 65535, PERCENT = 100 };
/* A damage word: how many percent of the ships are hit, and how badly, in units of a 500th of the armour. */
enum { DAMAGE_LEVEL_STEPS = -10, DAMAGE_LEVEL_PARTS = 50 };
enum { TIMER_ID = 2668, DARK_RED = 127, DARK_BLUE = 8323072 };
/* DGROUP data without a type of its own. */
enum {
  DS_WINDOW_PLACE = 5574, DS_ATTACKS = 5580, DS_AND = 5591, DS_COMMA = 5596, DS_NOTHING = 5598, DS_POINT = 5600, DS_PLURAL_POINT = 5602,
  DS_LOST_SHIPS = 5605, DS_QUESTION_MARK = 5612, DS_SHIPS_LINE = 5614, DS_LOST_LINE = 5623, DS_SPEED_TEXTS = 3230, SPEED_TEXT_SIZE = 3,
  DS_BACK_ARROW = 23016, DS_NEXT_ARROW = 23024
};
/* Texts of the game. */
enum {
  NO_TARGET_TEXT = 396, DISENGAGE_TEXT = 404, NO_TACTIC_TEXT = 410, SHIPS_TEXT = 853, DESTROYING_TEXT = 1168, SHIELD_DAMAGE_TEXT = 1169,
  ARMOR_DAMAGE_TEXT = 1170, SELECTION_TEXT = 1171, SHIELDS_TEXT = 1172, NO_SHIELDS_TEXT = 1173, DAMAGE_TEXT = 1174, STARBASE_DAMAGE_TEXT = 1175,
  NO_DAMAGE_TEXT = 1176, ARMOR_TEXT = 1177, MOVEMENT_TEXT = 1178, AT_TEXT = 1187, DEAD_TEXT = 1192, SOME_DEFLECTED_TEXT = 1215, JAMMING_TEXT = 1216,
  PHASE_TEXT = 1251, SPEED_TEXT = 1252, TACTIC_TEXT = 1269, TACTIC_MOVES_TEXT = 1270, PRIMARY_TEXT = 1271, SECONDARY_TEXT = 1272, INITIATIVE_TEXT = 1274,
  ALL_DEFLECTED_TEXT = 1293, DID_NOTHING_TEXT = 1294
};

#pragma pack(push, 1)
struct TimerInfo { uint32_t size, since_start, this_vm; };
#pragma pack(pop)

/* ---- the recording --------------------------------------------------------------------------------------------------------------------------- */

static const struct BattleRecord *shown_battle(void) { return FAR_AT(struct BattleRecord, g_battle_shown); }
static int16_t stack_count(void) { return shown_battle()->token_count; }
static uint32_t stack_at(uint16_t n) { return MK_FP(FP_SEG(g_battle_tokens), FP_OFF(g_battle_tokens) + n * sizeof(struct BattleToken)); }
static struct BattleToken *stack(uint16_t n) { return FAR_AT(struct BattleToken, stack_at(n)); }
static struct BattleToken *selected_stack(void) { return stack((uint16_t)g_selected_token); }
static int32_ua *stack_armor(uint16_t n) { return FAR_REC(int32_ua, FP_SEG(g_stack_armors), (uint16_t)(FP_OFF(g_stack_armors) + n * sizeof(int32_t))); }
static const struct BattleStep *step(void) { return FAR_AT(struct BattleStep, g_battle_step); }
static int16_t hit_count(void) { return (int16_t)step()->hit_count; }
static uint32_t hit_at(int16_t n)
{
  return MK_FP(FP_SEG(g_battle_step), FP_OFF(g_battle_step) + sizeof(struct BattleStep) + (uint16_t)n * sizeof(struct BattleHit));
}
static const struct BattleHit *hit(int16_t n) { return FAR_AT(struct BattleHit, hit_at(n)); }
static uint8_t square_at(int16_t column, int16_t row) { return (uint8_t)(row << ROW_SHIFT | (column & COLUMN_MASK)); }
static uint32_t further(uint32_t at, uint16_t bytes) { return MK_FP(FP_SEG(at), FP_OFF(at) + bytes); }

static int32_t shield_damage(const struct BattleHit *what)
{
  enum { MANTISSA_MASK = 8191, EXPONENT_SHIFT = 13 };
  return (int32_t)((uint32_t)(what->shield_damage & MANTISSA_MASK) << 2 * (what->shield_damage >> EXPONENT_SHIFT));
}
/* The design of a stack; the record says itself whether it is a starbase. */
static uint32_t stack_design(const struct BattleToken *which)
{
  bool starbase = which->kind == BATTLE_TOKEN_STARBASE;
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)((starbase ? DS_SB_DESIGNS : DS_SHIP_DESIGNS) + which->owner * sizeof(FARPTR)));
  int16_t slot = (int16_t)(which->design_slot - (starbase ? FIRST_STARBASE_DESIGN : 0));
  return further(designs, (uint16_t)(slot * (int16_t)sizeof(struct ShipDesign)));
}
static uint16_t design_strength(uint16_t which)
{
  uint32_t design = CALL(token_design, ARG32(stack_at(which)));
  return FAR_AT(struct ShipDesign, design)->strength;
}
/* Of `ships` the part that a damage word names, at least one. */
static int16_t damaged_ships(int32_t ships, uint16_t damage)
{
  int16_t damaged = (int16_t)idiv32(mul32(ships, damage & FLEET_DAMAGE_PCT_MASK), PERCENT);
  return damaged > 0 ? damaged : 1;
}
static int32_t armor_left(int32_t ships, uint16_t strength, uint16_t damage)
{
  int32_t armor = mul32(ships, strength);
  if (damage == 0) return armor;
  int32_t lost = idiv32((int32_t)((uint32_t)(damage >> FLEET_DAMAGE_SHIFT) * strength), DAMAGE_LEVEL_STEPS);
  return add32(armor, idiv32(mul32(lost, damaged_ships(ships, damage)), DAMAGE_LEVEL_PARTS));
}

/* The battle recordings one after the other, segment by segment of their heap: 0 = there are no more. */
static uint32_t first_battle_of(uint32_t segment) { return further(segment, FIRST_RECORD); }
static uint32_t next_segment(uint32_t segment) { return FAR_AT(struct HeapSeg, segment)->next; }
struct BattleWalk { uint32_t segment, battle; };
static bool find_battle(struct BattleWalk *walk)
{
  while (FAR_AT(struct BattleRecord, walk->battle)->id == NO_RECORD) {
    walk->segment = next_segment(walk->segment);
    if (walk->segment == 0 || FAR_AT(struct HeapSeg, walk->segment)->tail_off <= sizeof(struct HeapSeg)) return false;
    walk->battle = first_battle_of(walk->segment);
  }
  return FAR_AT(struct BattleRecord, walk->battle)->size != 0;
}
static void skip_battle(struct BattleWalk *walk) { walk->battle = further(walk->battle, FAR_AT(struct BattleRecord, walk->battle)->size); }

/* Make the battle with this id the one of the viewer. */
static bool choose_battle(uint16_t id)
{
  uint32_t segment = g_battle_heap;
  g_battle_shown = first_battle_of(segment);
  while (shown_battle()->id != id) {
    if (shown_battle()->id == NO_RECORD) {
      segment = next_segment(segment);
      if (segment == 0) return false;
      g_battle_shown = first_battle_of(segment);
    } else {
      g_battle_shown = further(g_battle_shown, shown_battle()->size);
    }
  }
  g_battle_end = further(g_battle_shown, shown_battle()->size);
  return true;
}

/* open_battle_viewer: show the recording of a battle in the viewer.
 * Tag: 29:0x0000 FUN_10e0_0000, FAR CDECL (id of the battle); no result.
 * The steps are played once to the end to learn how many phases and rounds there are. The catch point of the caller is only put back after an error;
 * otherwise g_catch_buffer still names the frame of this function when it returns. */
DECOMP(29, 0x0000, open_battle_viewer, FAR_CDECL)
void open_battle_viewer(uint16_t id)
{
  enum { FRAME = 28, CATCH_AT = -28, VCRDLG_AT = 2126, TEMPLATE = 160, NO_MEMORY_TEXT = 26, PAST_THE_END = 30000 };
  FRAME_ENTER_REGS(FRAME, 2);
  volatile uint32_t dialog = 0;
  uint16_t catcher = g_catch_buffer;
  g_battle_phase = NO_PHASE;
  g_ui_flags_b_maybe &= (uint8_t)~PLAYING;
  bool large = (g_ui_flags_b_maybe & DISPLAY_CLASS_MASK) >= LARGE_DISPLAY;
  g_battle_board = large ? LARGE_BOARD : SMALL_BOARD;
  g_battle_cell = large ? LARGE_CELL : SMALL_CELL;
  if (!choose_battle(id)) {
    FRAME_LEAVE();
    return;
  }
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(g_catch_buffer)) {
    g_catch_buffer = catcher;
    CALL(show_message, NO_MEMORY_TEXT, MB_ICONHAND);
  } else {
    g_battle_tokens = CALL(heap_alloc, (uint16_t)(stack_count() * (int16_t)sizeof(struct BattleToken)), BATTLE_HEAP);
    g_stack_armors = CALL(heap_alloc, (uint16_t)(stack_count() * (int16_t)sizeof(int32_t)), BATTLE_HEAP);
    g_battle_last_phase = (int16_t)(CALL16(play_battle_to, PAST_THE_END) - 1);
    g_battle_last_round = g_battle_round;
    CALL(play_battle_to, (uint16_t)NO_PHASE);
    if ((g_ui_flags_b_maybe & TUTORIAL) != 0) CALL(next_tutorial_step);
    dialog = MakeProcInstance(MK_FP(SEG_SEL(29), VCRDLG_AT), g_app_instance);
    DialogBox(g_app_instance, TEMPLATE, g_main_window, dialog);
  }
  if (dialog != 0) FreeProcInstance(dialog);
  if (g_battle_tokens != 0) CALL(heap_free, ARG32(g_battle_tokens), BATTLE_HEAP);
  if (g_stack_armors != 0) CALL(heap_free, ARG32(g_stack_armors), BATTLE_HEAP);
  g_battle_tokens = 0;
  g_stack_armors = 0;
  FRAME_LEAVE();
}

/* count_battles: how many battles there are recordings of.
 * Tag: 29:0x01c2 FUN_10e0_01c2, FAR CDECL (); AX = the number. */
DECOMP(29, 0x01c2, count_battles, FAR_CDECL)
uint16_t count_battles(void)
{
  uint16_t count = 0;
  if (g_battle_heap == 0) return 0;
  for (struct BattleWalk walk = {g_battle_heap, first_battle_of(g_battle_heap)}; find_battle(&walk); skip_battle(&walk)) count++;
  return count;
}

/* nth_battle: the recording of battle number n, from 0.
 * Tag: 29:0x0230 FUN_10e0_0230, FAR CDECL (n); DX:AX = far pointer to the BattleRecord, 0 = there is none. */
DECOMP(29, 0x0230, nth_battle, FAR_CDECL)
uint32_t nth_battle(int16_t n)
{
  if (g_battle_heap == 0) return 0;
  for (struct BattleWalk walk = {g_battle_heap, first_battle_of(g_battle_heap)}; find_battle(&walk); skip_battle(&walk)) {
    if (n <= 0) return walk.battle;
    n--;
  }
  return 0;
}

/* What count_battle_ships counts. */
enum {
  COUNT_OWN = 1, COUNT_OTHERS = 2, COUNT_STARBASES = 4, COUNT_UNARMED = 8, COUNT_ESCORTS = 16, COUNT_WARSHIPS = 32, COUNT_BOMBERS = 64, COUNT_UTILITY = 128,
  COUNT_ALL_KINDS = 248
};
/* The COUNT_ bit for the kind of a hull. */
static uint16_t kind_of_hull(uint16_t hull)
{
  enum { KIND_MASK = 15360, KIND_SHIFT = 10, ESCORT = 2 /* scout to destroyer */, WARSHIP = 3 /* from the cruiser on */, UTILITY = 4, BOMBER = 5 };
  uint32_t record = CALL(kind4000_400_record, hull);
  switch ((FAR_AT(struct HullRecord, record)->traits & KIND_MASK) >> KIND_SHIFT) {
    case ESCORT: return COUNT_ESCORTS;
    case WARSHIP: return COUNT_WARSHIPS;
    case UTILITY: return COUNT_UTILITY;
    case BOMBER: return COUNT_BOMBERS;
    default: return COUNT_UNARMED;
  }
}
static bool is_counted(const struct BattleToken *token, uint16_t what)
{
  bool starbase = token->design_slot >= FIRST_STARBASE_DESIGN;
  if ((what & (token->owner == g_current_player ? COUNT_OWN : COUNT_OTHERS)) == 0) return false;
  if ((what & COUNT_STARBASES) == 0 && starbase) return false;
  if ((what & COUNT_ALL_KINDS) == COUNT_ALL_KINDS || starbase) return true;
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SHIP_DESIGNS + token->owner * sizeof(FARPTR)));
  uint32_t design = further(designs, (uint16_t)(token->design_slot * sizeof(struct ShipDesign)));
  return (what & kind_of_hull(FAR_AT(struct ShipDesign, design)->hull)) != 0;
}

/* count_battle_ships: how many ships took part in a battle.
 * Tag: 29:0x02aa FUN_10e0_02aa, FAR CDECL (battle: far pointer, what: COUNT_* bits); DX:AX = the number. */
DECOMP(29, 0x02aa, count_battle_ships, FAR_CDECL)
uint32_t count_battle_ships(uint32_t battle, uint16_t what)
{
  enum { FRAME = 20 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t ships = 0;
  int16_t stacks = FAR_AT(struct BattleRecord, battle)->token_count;
  for (int16_t n = 0; n < stacks; n++) {
    uint32_t at = further(battle, (uint16_t)(sizeof(struct BattleRecord) + (uint16_t)n * sizeof(struct BattleToken)));
    if (is_counted(FAR_AT(struct BattleToken, at), what)) ships += FAR_AT(struct BattleToken, at)->ship_count;
  }
  FRAME_LEAVE();
  return ships;
}

/* count_ships_lost: how many ships the current player, or all the others, lost in a battle.
 * Tag: 29:0x03b8 FUN_10e0_03b8, FAR CDECL (battle: far pointer, own); DX:AX = the number. */
DECOMP(29, 0x03b8, count_ships_lost, FAR_CDECL)
uint32_t count_ships_lost(uint32_t battle, uint16_t own)
{
  const struct BattleRecord *record = FAR_AT(struct BattleRecord, battle);
  uint32_t lost = 0;
  uint16_t at = (uint16_t)(FP_OFF(battle) + sizeof *record + record->token_count * sizeof(struct BattleToken));
  uint16_t end = (uint16_t)(FP_OFF(battle) + record->size);
  while (at < end) {
    int16_t hits = (int16_t)FAR_REC(struct BattleStep, FP_SEG(battle), at)->hit_count;
    for (int16_t n = 0; n < hits; n++) {
      uint32_t place = MK_FP(FP_SEG(battle), at + sizeof(struct BattleStep) + (uint16_t)n * sizeof(struct BattleHit));
      const struct BattleHit *this_hit = FAR_AT(struct BattleHit, place);
      if (this_hit->killed == 0) continue;
      uint32_t victim = further(battle, (uint16_t)(sizeof *record + this_hit->stack * sizeof(struct BattleToken)));
      if ((FAR_AT(struct BattleToken, victim)->owner == g_current_player) == (own != 0)) lost += this_hit->killed;
    }
    at = (uint16_t)(at + sizeof(struct BattleStep) + (uint16_t)hits * sizeof(struct BattleHit));
  }
  return lost;
}

/* armor_of_stack: the armour that all ships of a stack have left together.
 * Tag: 29:0x046a FUN_10e0_046a, FAR CDECL (number of the stack, damage: far pointer to a damage word, or 0 for an undamaged stack); DX:AX = it. */
DECOMP(29, 0x046a, armor_of_stack, FAR_CDECL)
int32_t armor_of_stack(uint16_t which, uint32_t damage_at)
{
  enum { FRAME = 14 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t damage = damage_at != 0 ? *FAR_AT(uint16_ua, damage_at) : 0;
  uint16_t strength = design_strength(which);
  int32_t armor = armor_left(stack(which)->ship_count, strength, damage);
  FRAME_LEAVE();
  return armor;
}

/* ---- playing the steps ------------------------------------------------------------------------------------------------------------------------ */

static void select_stack_of_step(void)
{
  g_battle_square = stack(step()->stack)->square;
  g_selected_token = step()->stack;
}
/* The stacks as they were before the battle. */
static void rewind_battle(void)
{
  for (int16_t n = 0; n < stack_count(); n++) {
    uint32_t token = further(g_battle_shown, (uint16_t)(sizeof(struct BattleRecord) + (uint16_t)n * sizeof(struct BattleToken)));
    *stack((uint16_t)n) = *FAR_AT(struct BattleToken, token);
    uint32_t damage = further(stack_at((uint16_t)n), offsetof(struct BattleToken, damage));
    int32_t armor = (int32_t)CALL(armor_of_stack, (uint16_t)n, ARG32(damage));
    *stack_armor((uint16_t)n) = armor;
  }
  g_battle_phase = NO_PHASE;
  g_battle_round = 0;
  g_selected_token = 0;
  g_battle_square = stack(0)->square;
  g_battle_step = further(g_battle_shown, (uint16_t)(sizeof(struct BattleRecord) + (uint16_t)stack_count() * sizeof(struct BattleToken)));
}
static void apply_hit(int16_t n)
{
  uint16_t which = hit(n)->stack;
  stack(which)->ship_count = (uint16_t)(stack(which)->ship_count - hit(n)->killed);
  stack(which)->damage = hit(n)->damage;
  uint32_t damage = further(hit_at(n), offsetof(struct BattleHit, damage));
  int32_t armor = (int32_t)CALL(armor_of_stack, which, ARG32(damage));
  *stack_armor(which) = armor;
  struct BattleToken *victim = stack(which);
  if (victim->shields == 0 || hit(n)->shield_damage == 0) return;
  int32_t taken = shield_damage(hit(n));
  if (taken >= (int32_t)((uint32_t)victim->shields * victim->ship_count)) victim->shields = 0;
  else victim->shields = (uint16_t)(victim->shields - idiv32(taken, victim->ship_count));
}
static void begin_round(void)
{
  for (int16_t n = 0; n < stack_count(); n++) {
    if ((stack((uint16_t)n)->flags & BATTLE_TOKEN_REGENERATES) != 0) CALL(restore_token_shields, ARG32(stack_at((uint16_t)n)));
    stack((uint16_t)n)->flags &= (uint16_t)~BATTLE_TOKEN_ROUND_BIT;
  }
}
/* What the shown step did happens, and the next one is shown. */
static void finish_step(void)
{
  enum { ROUND_MASK = 15 };
  for (int16_t n = 0; n < hit_count(); n++) apply_hit(n);
  g_battle_step = further(g_battle_step, (uint16_t)(sizeof(struct BattleStep) + step()->hit_count * sizeof(struct BattleHit)));
  uint16_t round = step()->round_and_moves & ROUND_MASK;
  if (round <= g_battle_round) return;
  g_battle_round = round;
  begin_round();
}
/* The stack of the step goes to its new square. */
static void move_stack(void)
{
  enum { MOVES_LEFT_MASK = 240, TACTIC_MASK = 15, STARTS_TO_DISENGAGE = 4 };
  struct BattleToken *mover = stack(step()->stack);
  mover->square = step()->square;
  select_stack_of_step();
  mover->flags = (uint16_t)((mover->flags & ~BATTLE_TOKEN_MOVES_MASK) | (step()->round_and_moves & MOVES_LEFT_MASK) << 1);
  if ((mover->flags & BATTLE_TOKEN_MOVES_MASK) == STARTS_TO_DISENGAGE << BATTLE_TOKEN_MOVES_SHIFT) mover->tactic_and_role &= (uint8_t)~TACTIC_MASK;
}
static bool more_steps(void) { return FP_OFF(g_battle_end) > FP_OFF(g_battle_step); }

/* play_battle_to: bring the stacks to the state of a phase of the battle.
 * Tag: 29:0x053e FUN_10e0_053e, FAR CDECL (phase: -1 = before the first step); AX = the phase, which is the number of steps when that is less.
 * To go back it starts again from the beginning. The state of a phase is after the move of its step and before its shots. */
DECOMP(29, 0x053e, play_battle_to, FAR_CDECL)
int16_t play_battle_to(int16_t phase)
{
  enum { FRAME = 16 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_battle_phase == phase && phase != NO_PHASE) {
    FRAME_LEAVE();
    return phase;
  }
  if (g_battle_phase > phase || g_battle_phase == NO_PHASE) rewind_battle();
  while (phase > g_battle_phase && more_steps()) {
    if (g_battle_phase >= 0) finish_step();
    if (more_steps()) move_stack();
    g_battle_phase = (int16_t)(g_battle_phase + 1);
  }
  CALL(enable_battle_buttons);
  FRAME_LEAVE();
  return g_battle_phase;
}

/* ---- the dialog ------------------------------------------------------------------------------------------------------------------------------- */

/* Two locals of VCRDLG. They are read before they are set: the result that EndDialog gets, and, when the timer plays the next step, the button and its
 * number of steps. What they hold then is what an earlier message left at this place of the stack, so everything that VCRDLG puts there is written. */
enum { STEPS_AT = -6, BUTTON_AT = -4 };
static int16_t *last_steps(void) { return &BP_LOCAL(int16_t, STEPS_AT); }
static int16_t *last_button(void) { return &BP_LOCAL(int16_t, BUTTON_AT); }

static void draw_view(uint16_t dc, int16_t first) { CALL(draw_battle, dc, (uint16_t)first, (uint16_t)-1); }
enum { DRAW_ALL = -1, DRAW_ALL_AGAIN = -2 /* and clear the texts first */ };

static void set_playing(bool playing)
{
  g_ui_flags_b_maybe = (uint8_t)((g_ui_flags_b_maybe & ~PLAYING) | (playing ? PLAYING : 0));
}
/* The faster the playback the shorter the time from one step to the next. */
static void start_timer(uint16_t window, int16_t slowest)
{
  enum { FASTER = 120 };
  set_playing(SetTimer(window, TIMER_ID, (uint16_t)(slowest - g_battle_playback_speed * FASTER), 0) != 0);
}

/* The dialog gets the size of the board with the texts beside it and the buttons below it, and the buttons go there. */
static void place_controls(uint16_t window, int16_t window_at, int16_t box_at)
{
  enum { TEXT_WIDTH = 250, BELOW_BOARD = 24, BUTTON_TOP = 16, BUTTONS = 7, STEP_BUTTONS = 5, SPACING = 8, SEVEN = 7, NO_MOVE_NO_ORDER = 6, NO_SIZE_NO_ORDER = 5 };
  RectUA *box = &BP_LOCAL(RectUA, box_at), *whole = &BP_LOCAL(RectUA, window_at);
  GetWindowRect(window, bp_far(window_at));
  GetClientRect(window, bp_far(box_at));
  *last_button() = 0;
  int16_t height = (int16_t)(whole->bottom - whole->top - box->bottom);
  GetWindowRect(GetDlgItem(window, ID_FIRST), bp_far(box_at));
  height = (int16_t)(height - box->top + box->bottom + g_battle_board + BELOW_BOARD);
  SetWindowPos(window, 0, 0, 0, (int16_t)(g_battle_board + TEXT_WIDTH), height, NO_MOVE_NO_ORDER);
  for (int16_t n = 0; n < BUTTONS; n++) {
    int16_t id = (int16_t)(n < STEP_BUTTONS ? ID_FIRST + n : n == STEP_BUTTONS ? ID_DONE : ID_HELP);
    GetWindowRect(GetDlgItem(window, id), bp_far(box_at));
    MapWindowPoints(0, window, bp_far(box_at), 2);
    int16_t right = 0;
    if (g_battle_cell >= LARGE_CELL) {
      int16_t width = (int16_t)(box->right - box->left);
      right = (int16_t)((width + SPACING) * n - (int16_t)(width * SEVEN) / 2 + g_battle_board / 2 - box->left - BUTTON_TOP);
    }
    OffsetRect(bp_far(box_at), right, (int16_t)(g_battle_board - box->top + BUTTON_TOP));
    SetWindowPos(GetDlgItem(window, id), 0, box->left, box->top, 0, 0, NO_SIZE_NO_ORDER);
  }
}

/* The cursor for things that can be clicked is shown over the board. */
static bool set_board_cursor(uint16_t window, int16_t point_at)
{
  enum { CURSOR_EDGE = 38 };
  const PointUA *mouse = &BP_LOCAL(PointUA, point_at);
  GetCursorPos(bp_far(point_at));
  ScreenToClient(window, bp_far(point_at));
  int16_t end = (int16_t)(g_battle_cell * SQUARES + CURSOR_EDGE);
  if (mouse->x <= BOARD_EDGE || end <= mouse->x || mouse->y < BOARD_EDGE || end <= mouse->y) return false;
  SetCursor(g_cursor_hot_spot);
  return true;
}

static void stop_playing(uint16_t window)
{
  KillTimer(window, TIMER_ID);
  set_playing(false);
}
static int16_t steps_of_key(void)
{
  enum { MANY = 100, SOME = 10 };
  if (GetAsyncKeyState(VK_CONTROL) < 0) return MANY;
  return GetAsyncKeyState(VK_SHIFT) < 0 ? SOME : 1;
}
static int16_t phase_ahead(int16_t steps)
{
  int16_t phase = (int16_t)(g_battle_phase + steps);
  if (phase > g_battle_last_phase) phase = g_battle_last_phase;
  g_battle_animated = g_battle_playback_speed < SLOWEST_ANIMATED;
  return phase;
}
static void go_to_phase(int16_t phase)
{
  CALL(play_battle_to, (uint16_t)phase);
  draw_view(0, DRAW_ALL_AGAIN);
}
/* A button below the board. */
static void press_step_button(uint16_t window, uint16_t id)
{
  enum { FIRST_WAIT = 570 };
  int16_t steps = steps_of_key(), phase = NO_PHASE;
  g_battle_animated = 0;
  *last_button() = (int16_t)(id - ID_FIRST);
  *last_steps() = steps;
  switch (id) {
    case ID_BACK:
      phase = (int16_t)(g_battle_phase - steps);
      if (phase < NO_PHASE) phase = NO_PHASE;
      break;
    case ID_PLAY:
      start_timer(window, FIRST_WAIT);
      phase = phase_ahead(1);
      break;
    case ID_FORWARD: phase = phase_ahead(steps); break;
    case ID_LAST: phase = g_battle_last_phase; break;
    default: break;
  }
  go_to_phase(phase);
}
static bool viewer_command(uint16_t window, uint16_t id)
{
  enum { HELP_TOPIC = 1, HELP_BATTLES = 1082, TUTORIAL_MAY_GO_ON = 4 };
  if (id >= ID_FIRST && id <= ID_LAST) {
    if ((g_ui_flags_b_maybe & PLAYING) != 0) {
      stop_playing(window);
      if (id == ID_PLAY) return false;
    }
    press_step_button(window, id);
    return false;
  }
  if (id == ID_HELP) {
    WinHelp(window, ds_far(g_help_file_name), HELP_TOPIC, HELP_BATTLES);
    return true;
  }
  if (id != ID_DONE && id != ID_CANCEL) return false;
  if ((g_ui_flags_b_maybe & PLAYING) != 0) stop_playing(window);
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0) g_tutorial_flags_high |= TUTORIAL_MAY_GO_ON;
  CALL(window_place, window, DS_WINDOW_PLACE, 0);
  EndDialog(window, *last_button());
  return true;
}
/* The next step while it plays; at the end it stops. */
static void play_on(uint16_t window)
{
  enum { FORWARD_BUTTON = ID_FORWARD - ID_FIRST };
  if ((g_ui_flags_b_maybe & PLAYING) == 0) return;
  if (g_battle_phase == g_battle_last_phase) stop_playing(window);
  else go_to_phase(phase_ahead(*last_button() == FORWARD_BUTTON ? *last_steps() : 1));
}

static void show_design_popup(uint16_t window, int16_t x, int16_t y)
{
  const struct BattleToken *which = selected_stack();
  INFO_WORD(INFO_KIND) = INFO_KIND_DESIGN;
  INFO_DWORD(INFO_ID) = stack_design(which);
  INFO_WORD(INFO_ARG_6) = 1;
  INFO_WORD(INFO_ARG_A) = 1;
  INFO_WORD(INFO_ARG_8) = which->owner != g_current_player;
  CALL(show_info_popup, window, (uint16_t)x, (uint16_t)y);
}
/* A click on a square selects the first stack on it, and another click the next one. */
static void select_next_stack(uint8_t square)
{
  if (square != g_battle_square || g_selected_token == NO_STACK) {
    g_battle_square = square;
    g_selected_token = (int16_t)(stack_count() - 1);
  }
  int16_t n = g_selected_token;
  do {
    n++;
    if (n == stack_count()) n = 0;
    if (stack((uint16_t)n)->square == square && stack((uint16_t)n)->ship_count != 0) {
      g_selected_token = n;
      return;
    }
  } while (n != g_selected_token);
  g_selected_token = NO_STACK;
}
/* The left button selects a stack, the right one shows a menu of them. A click on the texts of the selected stack shows its design. */
static void click_board(uint16_t window, uint16_t message, int16_t x, int16_t y)
{
  enum { DESCRIPTION_ROW = 2 };
  int16_t cell = (int16_t)(g_battle_cell + SQUARE_GAP);
  int16_t row = idiv16((int16_t)(y - BOARD_EDGE), cell), column = idiv16((int16_t)(x - BOARD_EDGE), cell);
  if (column >= SQUARES && row >= DESCRIPTION_ROW && row < SQUARES && g_selected_token >= 0) {
    show_design_popup(window, x, y);
    return;
  }
  if (column < 0 || row < 0 || column >= SQUARES || row >= SQUARES) return;
  uint8_t square = square_at(column, row);
  if (message == WM_RBUTTONDOWN) {
    int16_t chosen = CALLS(choose_stack_from_menu, window, (uint16_t)x, (uint16_t)y, square);
    if (chosen < 0) return;
    g_battle_square = square;
    g_selected_token = chosen;
  } else {
    select_next_stack(square);
  }
  draw_view(0, DRAW_ALL_AGAIN);
}

static uint16_t print_words(uint32_t out, uint16_t format, const uint16_t *words, size_t count)
{
  for (size_t n = count; n > 0; n--) push16(words[n - 1]);
  uint16_t length = (uint16_t)_wsprintf(out, ds_far(format), MK_FP(rt_ss, rt_sp));
  drop_words((uint16_t)count);
  return length;
}
/* _wsprintf with a near format and argument words. */
#define PRINT(out, format, ...) \
  print_words((out), (format), (const uint16_t[]){__VA_ARGS__}, sizeof((const uint16_t[]){__VA_ARGS__}) / sizeof(uint16_t))
#define PRINT_TEXT(format, ...) PRINT(ds_far(DS_TEXT_BUFFER), format, __VA_ARGS__)

/* The arrows behind the playback speed: they repeat while the mouse button is down. */
static void change_speed(uint16_t window, int16_t button_at, bool faster)
{
  enum { REPEAT = 80, NEXT_WAIT = 470, FASTEST = 4 };
  int16_t speed = g_battle_playback_speed;
  if (speed > FASTEST) speed = FASTEST;
  if (speed < 0) speed = 0;
  uint16_t face = (faster ? BUTTON_RIGHT : BUTTON_LEFT) | BUTTON_NO_SHAFT;
  *last_button() = (int16_t)face;
  *last_steps() = speed;
  uint16_t dc = GetDC(window);
  SetBkMode(dc, OPAQUE);
  uint32_t old_color = SetBkColor(dc, g_color_btnface);
  use_bold(dc);
  CALL(init_button, bp_near(button_at), window, 0, faster ? DS_NEXT_ARROW : DS_BACK_ARROW, face, REPEAT, 0, 0, 0);
  while (CALL16(track_button, bp_near(button_at)) != 0) {
    if (faster ? speed >= FASTEST : speed <= 0) continue;
    speed = (int16_t)(speed + (faster ? 1 : -1));
    uint16_t length = print_value(SPEED_TEXT, (uint16_t)(speed + 1));
    *last_button() = (int16_t)length;
    TextOut(dc, g_playback_text_x, g_playback_text_y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  }
  g_battle_playback_speed = speed;
  use_plain(dc);
  SetBkColor(dc, old_color);
  ReleaseDC(window, dc);
  if ((g_ui_flags_b_maybe & PLAYING) == 0) return;
  KillTimer(window, TIMER_ID);
  start_timer(window, NEXT_WAIT);
}
static bool viewer_click(uint16_t window, uint16_t message, uint32_t point, int16_t button_at)
{
  if (PtInRect(ds_far(DS_BACK_ARROW), point) == 0 && PtInRect(ds_far(DS_NEXT_ARROW), point) == 0) {
    click_board(window, message, (int16_t)point, (int16_t)(point >> 16));
    return false;
  }
  change_speed(window, button_at, PtInRect(ds_far(DS_BACK_ARROW), point) == 0);
  return true;
}

/* VCRDLG: the dialog procedure of the battle viewer.
 * Tag: 29:0x084e VCRDLG, FAR PASCAL (window, message, wParam, lParam); AX = 1 when the message was handled.
 * The result of the dialog, which nobody uses, and the size of a step that the timer plays depend on what the stack holds: see last_button. */
DECOMP(29, 0x084e, VCRDLG, FAR_PASCAL)
uint16_t VCRDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 72, WINDOW_BOX_AT = -14, BOX_AT = -26, PUSH_BUTTON_AT = -50, PAINT_AT = -58 };
  FRAME_ENTER_REGS(FRAME, 2);
  bool handled = false;
  uint16_t dc;
  switch (message) {
    case WM_DESTROY: g_battle_window = 0; break;
    case WM_PAINT:
      push32((uint32_t)DRAW_ALL); /* the last two arguments of draw_battle are on the stack already while the background is erased */
      dc = BeginPaint(window, bp_far(PAINT_AT));
      drop_words(2);
      draw_view(dc, DRAW_ALL);
      EndPaint(window, bp_far(PAINT_AT));
      handled = true;
      break;
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(BOX_AT));
      FillRect(wParam, bp_far(BOX_AT), g_brush_btnface);
      handled = true;
      break;
    case WM_SETCURSOR: handled = set_board_cursor(window, BUTTON_AT); break;
    case WM_INITDIALOG:
      g_battle_window = window;
      place_controls(window, WINDOW_BOX_AT, BOX_AT);
      CALL(enable_battle_buttons);
      CALL(window_place, window, DS_WINDOW_PLACE, 1);
      g_battle_animated = 1;
      handled = true;
      break;
    case WM_COMMAND: handled = viewer_command(window, wParam); break;
    case WM_TIMER: play_on(window); break;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN: handled = viewer_click(window, message, lParam, PUSH_BUTTON_AT); break;
    default: break;
  }
  FRAME_LEAVE();
  return handled;
}

/* stack_after_step: what a stack has left after the hits of the shown step.
 * Tag: 29:0x0f74 FUN_10e0_0f74, FAR CDECL (number of the stack, near pointers, each may be 0: armour left (long), damage word, damage to the shields
 * (long), ships left); no result.
 * A stack that the step does not hit keeps its damage, but the high part of it is not shown above 499. */
DECOMP(29, 0x0f74, stack_after_step, FAR_CDECL)
void stack_after_step(uint16_t which, uint16_t armor_out, uint16_t damage_out, uint16_t shields_out, uint16_t ships_out)
{
  enum { FRAME = 28, NOT_HIT = 65535, LEVEL_MASK = 65408, MOST_LEVEL = 63872 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t shields = 0;
  uint16_t damage = NOT_HIT, killed = 0;
  int32_t armor = *stack_armor(which);
  for (int16_t n = 0; n < hit_count(); n++) {
    if (hit(n)->stack != which) continue;
    killed = (uint16_t)(killed + hit(n)->killed);
    shields += (uint32_t)shield_damage(hit(n));
    damage = hit(n)->damage;
  }
  if (damage != NOT_HIT) {
    uint16_t strength = design_strength(which);
    armor = armor_left(diff16(stack(which)->ship_count, killed), strength, damage);
  } else {
    damage = stack(which)->damage;
    if ((damage & LEVEL_MASK) > MOST_LEVEL) damage = (uint16_t)((damage & FLEET_DAMAGE_PCT_MASK) | MOST_LEVEL);
  }
  int16_t ships = diff16(stack(which)->ship_count, killed);
  if (ships < 1) {
    ships = 0;
    armor = 0;
    shields = (uint32_t)stack(which)->shields * stack(which)->ship_count;
  }
  if (damage_out != 0) NEAR_AT(uint16_ua, damage_out) = damage;
  if (ships_out != 0) NEAR_AT(uint16_ua, ships_out) = (uint16_t)ships;
  if (armor_out != 0) NEAR_AT(int32_ua, armor_out) = armor;
  if (shields_out != 0) NEAR_AT(uint32_ua, shields_out) = shields;
  FRAME_LEAVE();
}

/* ---- drawing ---------------------------------------------------------------------------------------------------------------------------------- */

/* The place of the next line of text. */
struct Pen { uint16_t dc; int16_t x, y; };
static void new_line(struct Pen *pen) { pen->y = (int16_t)(pen->y + g_text_line_height); }
static void put_text(const struct Pen *pen, uint16_t length) { TextOut(pen->dc, pen->x, pen->y, ds_far(DS_TEXT_BUFFER), (int16_t)length); }
static void put_line(struct Pen *pen, uint16_t length)
{
  put_text(pen, length);
  new_line(pen);
}
static uint16_t copy_text(uint32_t from)
{
  copy_value(from);
  return (uint16_t)strlen(LINN(DS_TEXT_BUFFER));
}
static uint32_t name_of_design(const struct BattleToken *which) { return further(stack_design(which), offsetof(struct ShipDesign, name)); }
/* The name of the player with a capital letter and an article, or in the middle of a sentence. */
static uint16_t player_name(uint8_t player, bool at_start) { return CALL16(format_player_name, player, at_start, 1, 1, 0, 0); }
static void put_player(struct Pen *pen, uint8_t player)
{
  uint16_t name = player_name(player, true);
  TextOut(pen->dc, pen->x, pen->y, ds_far(DS_TEXT_BUFFER), (int16_t)strlen(LINN(name)));
  new_line(pen);
}
/* The design of a stack, and how many ships when there are more than one. */
static uint16_t print_ships(const struct BattleToken *which, bool counted)
{
  uint32_t name = name_of_design(which);
  uint16_t ships = which->ship_count;
  if (!counted) return copy_text(name);
  return PRINT_TEXT(game_text(SHIPS_TEXT), ARG32(name), ships);
}
static void put_ships(struct Pen *pen, uint16_t which)
{
  put_line(pen, print_ships(stack(which), (int16_t)stack(which)->ship_count > 1));
  SetTextColor(pen->dc, g_color_btntext);
}
static uint16_t print_square(uint16_t text, uint8_t square) { return print_two(game_text(text), square & COLUMN_MASK, square >> ROW_SHIFT); }

/* The sunken frame of the board and the lines between its squares. */
static void draw_board_frame(uint16_t dc)
{
  enum { INNER = 6, OUTER = 7, INSIDE = 9, GRID = 4 };
  int16_t board = g_battle_board;
  fill_box(dc, BOARD_EDGE, BOARD_EDGE, board, 2);
  fill_box(dc, BOARD_EDGE, BOARD_EDGE, 2, board);
  SelectObject(dc, g_brush_btnhighlight);
  fill_box(dc, INSIDE, (int16_t)(board + INNER), (int16_t)(board - 1), 1);
  fill_box(dc, BOARD_EDGE, (int16_t)(board + OUTER), board, 1);
  fill_box(dc, (int16_t)(board + INNER), INSIDE, 1, (int16_t)(board - SQUARE_GAP));
  fill_box(dc, (int16_t)(board + OUTER), BOARD_EDGE, 1, (int16_t)(board - 2));
  SelectObject(dc, g_brush_btnshadow);
  for (int16_t n = 1; n < SQUARES; n++) {
    int16_t at = (int16_t)((g_battle_cell + SQUARE_GAP) * n + INSIDE);
    fill_box(dc, at, FIRST_SQUARE, 1, (int16_t)(board - GRID));
    fill_box(dc, FIRST_SQUARE, at, (int16_t)(board - GRID), 1);
  }
}

/* The phase and round, and the playback speed with its two arrows. */
static void draw_head(struct Pen *pen)
{
  enum { SPEED_GAP = 12, ARROW_SIZE = 14, FIRST_PHASE_SHOWN = 2 };
  uint16_t length = PRINT_TEXT(game_text(PHASE_TEXT), (uint16_t)(g_battle_phase + FIRST_PHASE_SHOWN), (uint16_t)(g_battle_last_phase + FIRST_PHASE_SHOWN),
                               (uint16_t)(g_battle_round + 1), (uint16_t)(g_battle_last_round + 1));
  put_text(pen, length);
  pen->y = (int16_t)(g_text_line_height + SPEED_GAP);
  length = print_value(SPEED_TEXT, (uint16_t)(g_battle_playback_speed + 1));
  int16_t left = (int16_t)(pen->x + text_width(pen->dc, DS_TEXT_BUFFER, length));
  put_text(pen, length);
  g_playback_text_x = pen->x;
  g_playback_text_y = pen->y;
  SetRect(ds_far(DS_BACK_ARROW), left, pen->y, (int16_t)(left + ARROW_SIZE), (int16_t)(pen->y + ARROW_SIZE));
  NEAR_AT(RectUA, DS_NEXT_ARROW) = NEAR_AT(RectUA, DS_BACK_ARROW);
  OffsetRect(ds_far(DS_NEXT_ARROW), ARROW_SIZE, 0);
  CALL(draw_button, pen->dc, DS_BACK_ARROW, BUTTON_LEFT | BUTTON_NO_SHAFT, 0, 0);
  CALL(draw_button, pen->dc, DS_NEXT_ARROW, BUTTON_RIGHT | BUTTON_NO_SHAFT, 0, 0);
}

/* What all hits of the shown step did together. */
struct StepResult { int32_t armor, shields; int16_t killed; uint16_t deflected; };
/* Where stack_after_step puts its answers in the frame of draw_battle. */
struct AnswersAt { int16_t armor, damage, shields, ships; };
static struct StepResult add_up_hits(const struct AnswersAt *at)
{
  enum { MOST_STACKS = 256, DEFLECTED = BATTLE_HIT_ALL_DEFLECTED | BATTLE_HIT_SOME_DEFLECTED };
  struct StepResult all = {0};
  bool seen[MOST_STACKS] = {false};
  for (int16_t n = (int16_t)(hit_count() - 1); n >= 0; n--) {
    uint8_t victim = hit(n)->stack;
    if (victim == step()->target && all.deflected == 0) all.deflected = hit(n)->effects & DEFLECTED;
    all.killed = (int16_t)(all.killed + (int16_t)hit(n)->killed);
    if (seen[victim]) continue;
    seen[victim] = true;
    CALL(stack_after_step, victim, bp_near(at->armor), 0, bp_near(at->shields), bp_near(at->ships));
    all.armor = add32(all.armor, sub32(*stack_armor(victim), BP_LOCAL(int32_t, at->armor)));
    all.shields = add32(all.shields, BP_LOCAL(int32_t, at->shields));
  }
  return all;
}
static bool all_deflected(const struct StepResult *all) { return (all->deflected & BATTLE_HIT_ALL_DEFLECTED) != 0; }
static void put_ships_destroyed(struct Pen *pen, int16_t killed)
{
  uint16_t length = print_value(DESTROYING_TEXT, (uint16_t)killed);
  strcpy(LINN(DS_TEXT_BUFFER + length), LINN(killed == 1 ? DS_POINT : DS_PLURAL_POINT));
  put_line(pen, (uint16_t)(length + (killed == 1 ? 1 : 2)));
}
/* "attacks <player> <ships> at (x, y), doing ... damage to shields and ... damage to armor, destroying ... ships." */
static struct StepResult draw_attack(struct Pen *pen, const struct AnswersAt *at, int16_t sentence_at)
{
  push32(MK_FP((uint16_t)pen->x, pen->y)); /* the arguments of TextOut are on the stack already; _wsprintf gets a buffer below them */
  push32(pen->dc);
  push16(bp_near(sentence_at));
  uint16_t name = player_name(stack(step()->target)->owner, false);
  drop_words(2 + 2 + 1);
  uint16_t length = PRINT(bp_far(sentence_at), DS_ATTACKS, ARG32(ds_far(name)));
  TextOut(pen->dc, pen->x, pen->y, bp_far(sentence_at), (int16_t)length);
  new_line(pen);
  if (hit(0)->damage != 0) SetTextColor(pen->dc, DARK_RED);
  put_ships(pen, step()->target);
  uint8_t square = stack(step()->target)->square;
  struct StepResult all = add_up_hits(at);
  put_line(pen, print_square(AT_TEXT, square));
  if (all.shields != 0) {
    uint16_t joined = all.armor > 0 ? DS_AND : all.killed > 0 ? DS_COMMA : DS_NOTHING;
    put_line(pen, PRINT_TEXT(game_text(SHIELD_DAMAGE_TEXT), ARG32(all.shields), ARG32(ds_far(joined))));
  }
  if (all.armor != 0) put_line(pen, PRINT_TEXT(game_text(ARMOR_DAMAGE_TEXT), ARG32(all.armor), all.killed > 0 ? ',' : '.'));
  if (all_deflected(&all) && all.shields == 0 && all.armor == 0) {
    uint16_t text = game_text(DID_NOTHING_TEXT);
    TextOut(pen->dc, pen->x, pen->y, ds_far(text), (int16_t)strlen(LINN(text)));
    new_line(pen);
  }
  if (all.killed > 0) put_ships_destroyed(pen, all.killed);
  return all;
}
/* Who acts in the step and what comes of it. */
static void draw_step_text(struct Pen *pen, const struct AnswersAt *at, int16_t sentence_at)
{
  enum { STEP_GAP = 4 };
  pen->y = (int16_t)(pen->y + g_text_line_height + STEP_GAP);
  put_player(pen, stack(step()->stack)->owner);
  if (step()->stack == (uint16_t)g_selected_token) SetTextColor(pen->dc, DARK_BLUE);
  put_ships(pen, step()->stack);
  if (hit_count() <= 0) return;
  struct StepResult all = draw_attack(pen, at, sentence_at);
  if (all.deflected == 0) return;
  SetTextColor(pen->dc, DARK_RED);
  put_text(pen, load_value(all_deflected(&all) && all.armor == 0 ? ALL_DEFLECTED_TEXT : SOME_DEFLECTED_TEXT));
  SetTextColor(pen->dc, g_color_btntext);
}

/* The damage of the selected stack, or that it has none. */
static uint16_t print_damage(uint16_t dc, int16_t ships, uint16_t damage)
{
  enum { LEVELS_PER_PERCENT = 5 };
  if (damage == 0) return load_value(NO_DAMAGE_TEXT);
  int16_t damaged = damaged_ships(ships, damage);
  uint16_t percent = (uint16_t)(damage / LEVELS_PER_PERCENT >> FLEET_DAMAGE_SHIFT);
  if (percent == 0) percent = 1;
  SetTextColor(dc, DARK_RED);
  if (selected_stack()->kind == BATTLE_TOKEN_STARBASE) return print_value(STARBASE_DAMAGE_TEXT, percent);
  return PRINT_TEXT(game_text(DAMAGE_TEXT), ARG32((int32_t)damaged), percent);
}
static uint16_t print_with_label(int16_t label_at, uint16_t label, uint16_t text)
{
  CALL(load_string_near, label, bp_near(label_at));
  uint32_t what = ds_far(game_text(text));
  push32(what);
  uint16_t length = (uint16_t)_wsprintf(ds_far(DS_TEXT_BUFFER), bp_far(label_at), MK_FP(rt_ss, rt_sp));
  drop_words(2);
  return length;
}
static uint16_t print_disengaging(int16_t label_at)
{
  CALL(load_string_near, TACTIC_MOVES_TEXT, bp_near(label_at));
  push16((selected_stack()->flags & BATTLE_TOKEN_MOVES_MASK) >> BATTLE_TOKEN_MOVES_SHIFT);
  push32(ds_far(game_text(DISENGAGE_TEXT)));
  uint16_t length = (uint16_t)_wsprintf(ds_far(DS_TEXT_BUFFER), bp_far(label_at), MK_FP(rt_ss, rt_sp));
  drop_words(1 + 2);
  return length;
}
/* The tactic, which a starbase does not have, and the targets. */
static void draw_orders(struct Pen *pen, int16_t label_at)
{
  enum { LOW_NIBBLE = 15 };
  if (selected_stack()->kind != BATTLE_TOKEN_STARBASE) {
    uint16_t tactic = (uint16_t)(DISENGAGE_TEXT + (selected_stack()->tactic_and_role & LOW_NIBBLE));
    put_line(pen, tactic == DISENGAGE_TEXT ? print_disengaging(label_at) : print_with_label(label_at, TACTIC_TEXT, tactic));
    if (tactic == NO_TACTIC_TEXT) return;
  }
  put_line(pen, print_with_label(label_at, PRIMARY_TEXT, (uint16_t)(NO_TARGET_TEXT + (selected_stack()->targets & LOW_NIBBLE))));
  put_line(pen, print_with_label(label_at, SECONDARY_TEXT, (uint16_t)(NO_TARGET_TEXT + (selected_stack()->targets >> ROW_SHIFT))));
}
/* The values of the selected stack while it lives, in two columns. */
static void draw_stack_values(struct Pen *pen, int16_t second_column, const struct AnswersAt *at, int16_t label_at)
{
  enum { NO_INITIATIVE = 255, SPEED_MASK = 15 };
  struct Pen right = {pen->dc, second_column, pen->y};
  const struct BattleToken *which = selected_stack();
  uint16_t speed = which->kind == BATTLE_TOKEN_STARBASE ? 0 : (uint16_t)((which->speed & SPEED_MASK) + 1);
  uint16_t ships = BP_LOCAL(uint16_t, at->ships);
  put_text(pen, print_value(INITIATIVE_TEXT, which->first_initiative == NO_INITIATIVE ? 0 : which->first_initiative));
  put_text(&right, PRINT_TEXT(game_text(MOVEMENT_TEXT), ARG32(ds_far((uint16_t)(DS_SPEED_TEXTS + speed * SPEED_TEXT_SIZE)))));
  new_line(pen);
  new_line(&right);
  put_text(pen, print_long_value(ARMOR_TEXT, BP_LOCAL(uint32_t, at->armor)));
  put_text(&right, print_damage(pen->dc, (int16_t)ships, BP_LOCAL(uint16_t, at->damage)));
  SetTextColor(pen->dc, g_color_btntext);
  new_line(pen);
  int32_t shields = sub32((uint16_t)(selected_stack()->shields * ships), BP_LOCAL(int32_t, at->shields));
  put_line(pen, shields > 0 ? print_long_value(SHIELDS_TEXT, (uint32_t)shields) : load_value(NO_SHIELDS_TEXT));
  if (selected_stack()->jamming != 0) put_line(pen, print_value(JAMMING_TEXT, selected_stack()->jamming));
  draw_orders(pen, label_at);
}
/* The selected stack, as it is after the shots of the step, and a button with a question mark below it. */
static void draw_selected_stack(struct Pen *pen, const struct AnswersAt *at, int16_t box_at, int16_t label_at)
{
  enum { RIGHT_EDGE = 14, LINES_OF_VALUES = 5, BUTTON_GAP = 4, BUTTON_BOTTOM = 8 };
  put_player(pen, selected_stack()->owner);
  uint16_t before = selected_stack()->ship_count;
  CALL(stack_after_step, (uint16_t)g_selected_token, bp_near(at->armor), bp_near(at->damage), bp_near(at->shields), bp_near(at->ships));
  int16_t left = BP_LOCAL(int16_t, at->ships), lost = diff16(before, (uint16_t)left);
  uint16_t length = print_ships(selected_stack(), (int16_t)before > 1 || lost != 0);
  if (lost != 0) length = (uint16_t)(length + print_int(ds_far((uint16_t)(DS_TEXT_BUFFER + length)), DS_LOST_SHIPS, (uint16_t)lost));
  SetTextColor(pen->dc, DARK_BLUE);
  put_line(pen, length);
  int16_t half_width = (int16_t)((int16_t)(BP_LOCAL(RectUA, box_at).right - g_battle_board - RIGHT_EDGE) / 2);
  SetTextColor(pen->dc, g_color_btntext);
  if (left > 0) {
    draw_stack_values(pen, (int16_t)(half_width + pen->x), at, label_at);
  } else {
    put_text(pen, load_value(DEAD_TEXT));
    pen->y = (int16_t)(pen->y + g_text_line_height * LINES_OF_VALUES);
  }
  SetRect(bp_far(box_at), pen->x, (int16_t)(pen->y + BUTTON_GAP), (int16_t)(pen->x + g_text_line_height + BUTTON_GAP),
          (int16_t)(pen->y + g_text_line_height + BUTTON_BOTTOM));
  CALL(draw_button, pen->dc, bp_near(box_at), BUTTON_NO_ARROW, 0, DS_QUESTION_MARK);
}
/* The frame of the board and all texts beside it. */
static void draw_texts(uint16_t dc, int16_t box_at, int16_t label_at, const struct AnswersAt *hits_at, const struct AnswersAt *stack_answers_at)
{
  enum { TEXT_LEFT = 14, SELECTION_TOP = 200 };
  struct Pen pen = {dc, (int16_t)(g_battle_board + TEXT_LEFT), BOARD_EDGE};
  draw_board_frame(dc);
  use_bold(dc);
  draw_head(&pen);
  if (g_battle_phase >= 0) draw_step_text(&pen, hits_at, label_at);
  if (g_battle_square == NO_SQUARE) return;
  pen.y = SELECTION_TOP;
  put_line(&pen, print_square(SELECTION_TEXT, g_battle_square));
  if (g_selected_token >= 0) draw_selected_stack(&pen, stack_answers_at, box_at, label_at);
}

/* The upper left corner of a square of the board. */
static int16_t square_edge(int16_t n) { return (int16_t)((g_battle_cell + SQUARE_GAP) * n + FIRST_SQUARE); }
static void outline_square(uint16_t dc, int16_t x, int16_t y)
{
  int16_t inside = (int16_t)(g_battle_cell + 2), far_edge = (int16_t)(g_battle_cell + 1);
  PatBlt(dc, x, y, inside, 1, BLACKNESS);
  PatBlt(dc, x, y, 1, inside, BLACKNESS);
  PatBlt(dc, (int16_t)(x + far_edge), y, 1, inside, BLACKNESS);
  PatBlt(dc, x, (int16_t)(y + far_edge), inside, 1, BLACKNESS);
}
static void mark_square(uint16_t dc, int16_t x, int16_t y)
{
  int16_t length = (int16_t)(g_battle_cell + 1);
  uint16_t old = SelectObject(dc, g_brush_dark_blue);
  fill_box(dc, x, y, length, 2);
  fill_box(dc, x, y, 2, length);
  fill_box(dc, x, (int16_t)(y + g_battle_cell), length, 2);
  fill_box(dc, (int16_t)(x + g_battle_cell), y, 2, length);
  SelectObject(dc, old);
}
/* The stacks on a square, drawn as one fleet; its picture is that of the selected stack or else of the first one. */
struct SquareStacks { int16_t picture, stacks, emblem; int32_t ships; };
static struct SquareStacks look_at_square(uint8_t square)
{
  enum { NO_PICTURE = -1, EMBLEM_SHIFT = 3 };
  struct SquareStacks all = {.picture = NO_PICTURE};
  for (int16_t n = 0; n < stack_count(); n++) {
    const struct BattleToken *which = stack((uint16_t)n);
    if (which->square != square || which->ship_count == 0) continue;
    all.stacks++;
    all.ships = add32(all.ships, which->ship_count);
    if (all.picture != NO_PICTURE && g_selected_token != n) continue;
    all.picture = (int16_t)FAR_AT(struct ShipDesign, stack_design(which))->picture;
    all.emblem = player_row(which->owner)->record_flags >> EMBLEM_SHIFT;
  }
  return all;
}
static bool is_marked(uint8_t square)
{
  if (square == g_battle_square && g_selected_token == NO_STACK) return true;
  return g_selected_token >= 0 && selected_stack()->square == square && selected_stack()->ship_count != 0;
}
static void draw_square(uint16_t dc, int16_t number)
{
  int16_t column = (int16_t)(number % SQUARES), row = (int16_t)(number / SQUARES), x = square_edge(column), y = square_edge(row);
  uint8_t square = square_at(column, row);
  outline_square(dc, x, y);
  struct SquareStacks all = look_at_square(square);
  int16_t ships = (int16_t)(all.ships < INT16_MAX ? all.ships : INT16_MAX);
  if (all.stacks > 0) {
    outline_square(dc, x, y);
    CALL(draw_fleet_picture, 0, 0, dc, (uint16_t)(x + 1), (uint16_t)(y + 1), 0, (uint16_t)all.picture, (uint16_t)all.stacks, g_battle_cell < LARGE_CELL,
         (uint16_t)all.emblem, (uint16_t)ships);
  } else {
    PatBlt(dc, x, y, (int16_t)(g_battle_cell + 2), (int16_t)(g_battle_cell + 2), BLACKNESS);
  }
  if (is_marked(square)) mark_square(dc, x, y);
}

/* draw_battle: draw the battle viewer, or some squares of the board.
 * Tag: 29:0x1164 FUN_10e0_1164, FAR CDECL (dc: 0 = one of its own, first, last square: -1 for first = everything, -2 = clear the texts before);
 * no result. The shots of the step are drawn over the board. */
DECOMP(29, 0x1164, draw_battle, FAR_CDECL)
void draw_battle(uint16_t dc, int16_t first, int16_t last)
{
  enum { FRAME = 416, SENTENCE_AT = -144, BOX_AT = -48, CLEAR_FROM = 10, CLEAR_BELOW = 8, LAST_SQUARE = 99 };
  static const struct AnswersAt hits_at = {.armor = -34, .shields = -26, .ships = -22}, selected_at = {.armor = -26, .damage = -22, .shields = -30, .ships = -14};
  FRAME_ENTER_REGS(FRAME, 2);
  bool own_dc = dc == 0;
  if (own_dc) dc = GetDC(g_battle_window);
  uint16_t old_brush = SelectObject(dc, g_brush_btnface);
  int16_t old_mode = (int16_t)SetBkMode(dc, TRANSPARENT);
  GetClientRect(g_battle_window, bp_far(BOX_AT));
  if (first == DRAW_ALL_AGAIN) {
    int16_t left = (int16_t)(g_battle_board + CLEAR_FROM);
    fill_box(dc, left, 0, (int16_t)(BP_LOCAL(RectUA, BOX_AT).right - left), (int16_t)(g_battle_board + CLEAR_BELOW));
    first = DRAW_ALL;
  }
  SelectObject(dc, g_brush_btnshadow);
  if (first == DRAW_ALL) {
    draw_texts(dc, BOX_AT, SENTENCE_AT, &hits_at, &selected_at);
    first = 0;
    last = LAST_SQUARE;
  }
  for (int16_t n = first; n <= last; n++) draw_square(dc, n);
  if (hit_count() > 0) CALL(draw_shots, dc);
  SetBkMode(dc, old_mode);
  SelectObject(dc, old_brush);
  if (own_dc) ReleaseDC(g_battle_window, dc);
  FRAME_LEAVE();
}

/* ---- shots ------------------------------------------------------------------------------------------------------------------------------------ */

/* The clock in milliseconds. */
static uint32_t clock_now(int16_t timer_at)
{
  TimerCount(bp_far(timer_at));
  return BP_LOCAL(struct TimerInfo, timer_at).since_start;
}
static uint32_t start_clock(int16_t timer_at)
{
  BP_LOCAL(struct TimerInfo, timer_at).size = sizeof(struct TimerInfo);
  return clock_now(timer_at);
}

/* wait_milliseconds: do nothing for some time.
 * Tag: 29:0x251e FUN_10e0_251e, FAR CDECL (milliseconds); no result. */
DECOMP(29, 0x251e, wait_milliseconds, FAR_CDECL)
void wait_milliseconds(int16_t milliseconds)
{
  enum { FRAME = 20, TIMER_AT = -20 };
  FRAME_ENTER_REGS(FRAME, 1);
  uint32_t start = start_clock(TIMER_AT), now;
  do now = clock_now(TIMER_AT);
  while (now >= start && start + (uint32_t)(int32_t)milliseconds > now);
  FRAME_LEAVE();
}

enum { ICON_HALF = 16, ICON_SIZE = 32 };
struct Place { int16_t x, y; };
/* The middle of a stack on the board, and the points around it at a third of a square, where its shots start. */
static int16_t square_middle(int16_t n) { return (int16_t)(g_battle_cell / 2 + (g_battle_cell + SQUARE_GAP) * n + FIRST_SQUARE + 1); }
static int16_t column_of(const struct BattleToken *which) { return which->square & COLUMN_MASK; }
static int16_t row_of(const struct BattleToken *which) { return which->square >> ROW_SHIFT; }
static struct Place middle_of(const struct BattleToken *which) { return (struct Place){square_middle(column_of(which)), square_middle(row_of(which))}; }
static void draw_icon_at(uint16_t dc, struct Place at, uint16_t icon) { DrawIcon(dc, (int16_t)(at.x - ICON_HALF), (int16_t)(at.y - ICON_HALF), icon); }

/* The way from the target to the attacker in squares; a way is straight when it leans by less than half a square for each. */
struct Way { int16_t columns, rows; };
static bool leans_little(int16_t along, int16_t across) { return across == 0 || (abs16(across) == 1 && abs16(along) > 2); }
/* Two beams start on both sides of the attacker, a torpedo in front of it. */
struct Muzzles { struct Place beam[2], torpedo; };
static struct Muzzles muzzles_of(struct Place attacker, struct Way way)
{
  int16_t third = (int16_t)(g_battle_cell / SQUARE_GAP);
  struct Place up = {attacker.x, (int16_t)(attacker.y - third)}, down = {attacker.x, (int16_t)(attacker.y + third)};
  struct Place left = {(int16_t)(attacker.x - third), attacker.y}, right = {(int16_t)(attacker.x + third), attacker.y};
  struct Place toward_x = way.columns > 0 ? left : right, toward_y = way.rows > 0 ? up : down;
  if (leans_little(way.rows, way.columns)) return (struct Muzzles){{right, left}, toward_y};
  if (leans_little(way.columns, way.rows)) return (struct Muzzles){{up, down}, toward_x};
  return (struct Muzzles){{toward_y, toward_x}, {toward_x.x, toward_y.y}};
}
static void draw_beams(uint16_t dc, const struct Muzzles *from, struct Place target, bool blue)
{
  SelectObject(dc, blue ? g_pen_blue : g_pen_red);
  for (int16_t n = 0; n < 2; n++) {
    MoveTo(dc, from->beam[n].x, from->beam[n].y);
    LineTo(dc, target.x, target.y);
  }
  draw_icon_at(dc, target, g_icon_damaged);
}

/* Wait until it is time for the next picture of a torpedo. */
static uint32_t wait_for_picture(int16_t timer_at, uint32_t last)
{
  enum { SLOWEST_PICTURE = 35, FASTER = 10 };
  uint32_t now;
  do now = clock_now(timer_at);
  while (now >= last && last - (uint32_t)(int32_t)(int16_t)(g_battle_playback_speed * FASTER) + SLOWEST_PICTURE > now);
  return now;
}
static int16_t part_of_way(int16_t from, int16_t to, int16_t n, int16_t pictures)
{
  return (int16_t)(from - idiv32(mul32(diff16((uint16_t)from, (uint16_t)to), n), pictures));
}
/* A torpedo flies to its target; the board under it is kept in a bitmap. False when there is no memory for that. */
static bool fly_torpedo(uint16_t dc, struct Place from, struct Place target, struct Way way, int16_t timer_at)
{
  enum { PICTURES_PER_SQUARE = 8, PICTURE_MASK = 3 };
  uint16_t memory = CreateCompatibleDC(dc);
  if (memory == 0) return false;
  uint16_t under = CreateCompatibleBitmap(dc, ICON_SIZE, ICON_SIZE);
  if (under == 0) {
    DeleteDC(memory);
    return false;
  }
  uint16_t old = SelectObject(memory, under);
  int16_t columns = abs16(way.columns), rows = abs16(way.rows);
  int16_t pictures = (int16_t)((rows >= columns ? rows : columns) * PICTURES_PER_SQUARE);
  uint32_t last = start_clock(timer_at);
  struct Place at = from;
  for (int16_t n = 0; n < pictures; n++) {
    int16_t x = (int16_t)(at.x - ICON_HALF), y = (int16_t)(at.y - ICON_HALF);
    BitBlt(memory, 0, 0, ICON_SIZE, ICON_SIZE, dc, x, y, SRCCOPY);
    DrawIcon(dc, x, y, g_icons_torpedo[n & PICTURE_MASK]);
    last = wait_for_picture(timer_at, last);
    BitBlt(dc, x, y, ICON_SIZE, ICON_SIZE, memory, 0, 0, SRCCOPY);
    at = (struct Place){part_of_way(from.x, target.x, n, pictures), part_of_way(from.y, target.y, n, pictures)};
  }
  SelectObject(memory, old);
  DeleteObject(under);
  DeleteDC(memory);
  return true;
}
/* The shots at one target. */
static void draw_shots_at(uint16_t dc, const struct BattleToken *target, uint16_t effects, int16_t timer_at)
{
  const struct BattleToken *attacker = stack(step()->stack);
  struct Way way = {(int16_t)(column_of(attacker) - column_of(target)), (int16_t)(row_of(attacker) - row_of(target))};
  if (way.columns == 0 && way.rows == 0) return;
  struct Place aim = middle_of(target);
  struct Muzzles from = muzzles_of(middle_of(attacker), way);
  if ((effects & (BATTLE_HIT_BEAM | BATTLE_HIT_BLUE_BEAM)) != 0) draw_beams(dc, &from, aim, (effects & BATTLE_HIT_BLUE_BEAM) != 0);
  if ((effects & BATTLE_HIT_TORPEDO) == 0) return;
  if (g_battle_animated != 0 && !fly_torpedo(dc, from.torpedo, aim, way, timer_at)) return;
  if ((effects & BATTLE_HIT_ALL_DEFLECTED) == 0) draw_icon_at(dc, aim, g_icon_torpedo_hit);
}

/* draw_shots: draw the beams and torpedoes of the shown step, and then a mark on each stack that was hit.
 * Tag: 29:0x256a FUN_10e0_256a, FAR CDECL (dc); no result.
 * Hits on the same stack that follow each other are one shot. */
DECOMP(29, 0x256a, draw_shots, FAR_CDECL)
void draw_shots(uint16_t dc)
{
  enum { FRAME = 142, TIMER_AT = -106 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_battle_phase < 0) {
    FRAME_LEAVE();
    return;
  }
  for (int16_t n = 0; n == 0 || n < hit_count();) {
    uint8_t target = hit(n)->stack;
    uint16_t effects = hit(n)->effects;
    for (n++; n < hit_count() && hit(n)->stack == target; n++) effects |= hit(n)->effects;
    draw_shots_at(dc, stack(target), effects, TIMER_AT);
  }
  for (int16_t n = 0; n < hit_count(); n++) draw_icon_at(dc, middle_of(stack(hit(n)->stack)), hit(n)->killed != 0 ? g_icon_ships_lost : g_icon_damaged);
  g_battle_animated = 0;
  FRAME_LEAVE();
}

/* ---- the menu of a square --------------------------------------------------------------------------------------------------------------------- */

/* The ships a stack loses in the shown step. */
static int16_t ships_lost_in_step(uint16_t which)
{
  uint16_t lost = 0;
  for (int16_t n = 0; n < hit_count(); n++)
    if (hit(n)->stack == which) lost = (uint16_t)(lost + hit(n)->killed);
  return (int16_t)lost;
}
/* "<player> <design> * <ships> (-<lost>)" in the text buffer; the answer is its length. */
static uint16_t describe_stack(uint16_t which, bool with_losses)
{
  CALL(format_player_name, stack(which)->owner, 0, 0, 0, 0, 0);
  uint16_t length = (uint16_t)strlen(LINN(DS_TEXT_BUFFER));
  uint32_t name = name_of_design(stack(which));
  length = (uint16_t)(length + PRINT(ds_far((uint16_t)(DS_TEXT_BUFFER + length)), DS_SHIPS_LINE, ARG32(name), stack(which)->ship_count));
  if (!with_losses || hit_count() <= 0 || g_battle_phase < 0) return length;
  int16_t lost = ships_lost_in_step(which);
  if (lost > 0) length = (uint16_t)(length + print_int(ds_far((uint16_t)(DS_TEXT_BUFFER + length)), DS_LOST_LINE, (uint16_t)lost));
  return length;
}

/* choose_stack_from_menu: a pop-up menu of the stacks on a square of the board.
 * Tag: 29:0x2c46 FUN_10e0_2c46, FAR CDECL (window, x, y, square); AX = the number of the chosen stack, -1 = none.
 * The menu ends before the line that does not fit into the 1535 bytes for the texts, and after 40 lines. */
DECOMP(29, 0x2c46, choose_stack_from_menu, FAR_CDECL)
int16_t choose_stack_from_menu(uint16_t window, uint16_t x, uint16_t y, uint8_t square)
{
  enum { FRAME = 1728, TEXTS_AT = -1722, TEXTS_END_AT = -187, LABELS_AT = -106, MOST_LINES = 40 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t text = bp_near(TEXTS_AT), stacks[MOST_LINES];
  int16_t lines = 0, selected = -1;
  bool is_target = stack(step()->target)->square == square;
  for (int16_t n = 0; n < stack_count(); n++) {
    if (stack((uint16_t)n)->square != square || stack((uint16_t)n)->ship_count == 0) continue;
    uint16_t next = (uint16_t)(text + describe_stack((uint16_t)n, is_target) + 1);
    if (next >= bp_near(TEXTS_END_AT) || lines >= MOST_LINES) break;
    BP_LOCAL(uint16_t, LABELS_AT + 2 * lines) = text;
    stacks[lines] = (uint16_t)n;
    strcpy(LINN(text), LINN(DS_TEXT_BUFFER));
    text = next;
    if (n == g_selected_token) selected = lines;
    lines++;
  }
  int16_t chosen = -1;
  if (lines != 0) chosen = CALLS(popup_menu_choose, window, x, y, (uint16_t)lines, 0, bp_near(LABELS_AT), (uint16_t)selected, 1);
  int16_t answer = chosen == -1 ? NO_STACK : (int16_t)stacks[chosen];
  FRAME_LEAVE();
  return answer;
}

/* enable_battle_buttons: the buttons to go back work when there is a step before the shown one, the others when there is one after it.
 * Tag: 29:0x2e96 FUN_10e0_2e96, FAR CDECL (); no result.
 * At an end of the battle the focus goes to a button that still works. The original pushes only SI, which takes as much of the stack as this frame. */
DECOMP(29, 0x2e96, enable_battle_buttons, FAR_CDECL)
void enable_battle_buttons(void)
{
  FRAME_ENTER(0);
  for (int16_t id = ID_FIRST; id < ID_PLAY; id++) EnableWindow(GetDlgItem(g_battle_window, id), g_battle_phase > NO_PHASE);
  for (int16_t id = ID_PLAY; id <= ID_LAST; id++) EnableWindow(GetDlgItem(g_battle_window, id), g_battle_last_phase > g_battle_phase);
  if (g_battle_phase == NO_PHASE) SetFocus(GetDlgItem(g_battle_window, ID_PLAY));
  else if (g_battle_last_phase == g_battle_phase) SetFocus(GetDlgItem(g_battle_window, ID_DONE));
  FRAME_LEAVE();
}
