/* Decompiled code segment 30, part of it: relations and battle plans. The rest of the segment: turn/battle.c.
 * Oracle: the original machine code, diffed by tests/scenarios/turn/test_battle.c. */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/fp80.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/user.h"
#include "src/info.h"
#include "src/pane.h"
#include "src/turn/battle_shared.h"

/* ---- The dialogs ------------------------------------------------------------------------------------------------------------------------------- */

enum { ID_OK = 1, ID_CANCEL = 2, ID_PLAN_NAME = 268 };
enum { ID_PLAYERS = 2003, ID_FIRST_RELATION = 2004, ID_LAST_RELATION = 2006 };
enum {
  ID_RENAME = 1051, ID_NEW = 1052, ID_DUMP_CARGO = 1053, ID_PLANS = 1054, ID_PRIMARY = 1055, ID_SECONDARY = 1056, ID_TACTIC = 1057, ID_WHO = 1058, ID_DELETE = 2071
};
enum { DS_RELATIONS_PLACE = 3538, DS_PLANS_PLACE = 3542, DS_EDITED_PLAN = 21432, SAVE_PLACE = 0, USE_PLACE = 1 };
enum { HELP_ON_PLANS = 1081, HELP_ON_RELATIONS = 1083 };

static struct BattlePlan *edited_plan(void) { return &NEAR_AT(struct BattlePlan, DS_EDITED_PLAN); }
static uint16_t edited_name(void) { return (uint16_t)(DS_EDITED_PLAN + offsetof(struct BattlePlan, name)); }
static uint32_t tell_control(uint16_t window, uint16_t id, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  return SendMessage(GetDlgItem(window, (int16_t)id), message, wParam, lParam);
}
static void add_text(uint16_t window, uint16_t id, uint16_t message, uint16_t number)
{
  uint16_t control = GetDlgItem(window, (int16_t)id);
  SendMessage(control, message, 0, ds_far(game_text(number)));
}
/* The other players, in the words of format_player_name. The original has the first three arguments of SendMessage on the stack when it asks for the name,
 * which is seen in the address of the buffer that format_player_name gives to _wsprintf. */
static void list_other_players(uint16_t window, uint16_t id, uint16_t message, uint16_t name_form)
{
  for (int16_t player = 0; player < (int16_t)g_player_count; player++) {
    if (g_current_player == player) continue;
    uint16_t list = GetDlgItem(window, (int16_t)id);
    push16(list);
    push16(message);
    push16(0);
    uint16_t name = CALL16(format_player_name, player, 0, name_form, 0, 0, 0);
    drop_words(3);
    SendMessage(list, message, 0, ds_far(name));
  }
}
static void show_help(uint16_t window, uint16_t topic)
{
  WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, topic);
}
/* WM_ERASEBKGND: `client_at` is a rectangle in the frame. */
static void erase_dialog(uint16_t window, uint16_t dc, int16_t client_at)
{
  GetClientRect(window, bp_far(client_at));
  FillRect(dc, bp_far(client_at), g_brush_btnface);
}
/* WM_CTLCOLOR */
static uint16_t use_dialog_color(uint16_t dc)
{
  SetBkColor(dc, g_color_btnface);
  return g_brush_btnface;
}

/* ---- Relations ---- */

enum { RELATIONS_FRAME = 48, RELATIONS_PAINT_AT = -48, RELATIONS_LAST_AT = -16, RELATIONS_LAST_CORNER_AT = -12, RELATIONS_GROUP_AT = -8 };

/* The player on a line of the list, which leaves out the current one. */
static uint16_t listed_player(uint16_t window)
{
  int16_t line = (int16_t)tell_control(window, ID_PLAYERS, LB_GETCURSEL, 0, 0);
  return (uint16_t)((int16_t)g_current_player <= line ? line + 1 : line);
}
static uint8_t *relation_to(uint16_t player) { return &player_row(g_current_player)->relations[player]; }
static void show_relation(uint16_t window, uint16_t player)
{
  CheckRadioButton(window, ID_FIRST_RELATION, ID_LAST_RELATION, (int16_t)(ID_FIRST_RELATION + (int8_t)*relation_to(player)));
}
static void init_relations(uint16_t window)
{
  CALL(window_place, window, DS_RELATIONS_PLACE, USE_PLACE);
  show_relation(window, g_current_player == 0 ? 1 : 0);
  list_other_players(window, ID_PLAYERS, LB_ADDSTRING, 0);
  tell_control(window, ID_PLAYERS, LB_SETCURSEL, 0, 0);
  g_dialog_changed = 0;
}
/* A frame with a title around the radio buttons. */
static void paint_relations(uint16_t window)
{
  enum { TITLE = 887, TITLE_LENGTH = 8, INDENT = 8, RAISED = -1 };
  RectUA *group = &BP_LOCAL(RectUA, RELATIONS_GROUP_AT);
  const PointUA *corner = &BP_LOCAL(PointUA, RELATIONS_LAST_CORNER_AT);
  uint16_t dc = BeginPaint(window, bp_far(RELATIONS_PAINT_AT));
  GetWindowRect(GetDlgItem(window, ID_FIRST_RELATION + 1), bp_far(RELATIONS_GROUP_AT));
  ScreenToClient(window, bp_far(RELATIONS_GROUP_AT));
  GetWindowRect(GetDlgItem(window, ID_LAST_RELATION), bp_far(RELATIONS_LAST_AT));
  ScreenToClient(window, bp_far(RELATIONS_LAST_CORNER_AT));
  group->right = corner->x;
  group->bottom = corner->y;
  CALL(inflate_rect, bp_near(RELATIONS_GROUP_AT), g_text_line_height, (int16_t)g_text_line_height >> 1);
  CALL(draw_edge, dc, bp_near(RELATIONS_GROUP_AT), RAISED);
  SetBkColor(dc, g_color_btnface);
  use_bold(dc);
  text_at(dc, (int16_t)(group->left + INDENT), (int16_t)(group->top - ((int16_t)g_text_line_height >> 1)), TITLE, TITLE_LENGTH);
  use_plain(dc);
  EndPaint(window, bp_far(RELATIONS_PAINT_AT));
}
static uint16_t relations_command(uint16_t window, uint16_t id)
{
  enum { AS_RESULT = 3 };
  if (id == ID_CANCEL) {
    CALL(window_place, window, DS_RELATIONS_PLACE, SAVE_PLACE);
    EndDialog(window, (int16_t)(listed_player(window) + AS_RESULT));
    return 1;
  }
  if (id >= ID_FIRST_RELATION && id <= ID_LAST_RELATION) {
    *relation_to(listed_player(window)) = (uint8_t)(id - ID_FIRST_RELATION);
    g_dialog_changed = 1;
  } else if (id == ID_PLAYERS) {
    show_relation(window, listed_player(window));
  } else if (id == ID_HELP) {
    show_help(window, HELP_ON_RELATIONS);
    return 1;
  }
  return 0;
}

/* RELATIONSDLG: the dialog in which the player chooses whom to regard as a friend, a neutral or an enemy.
 * Tag: 30:0x0000 RELATIONSDLG, FAR PASCAL (window, message, wParam, lParam); AX = done, or the brush of a control.
 * It changes the table of the player at once and logs it when the window goes away. After WM_INITDIALOG the original runs on into
 * WM_ERASEBKGND, where wParam is a window and not a device context. */
DECOMP(30, 0x0000, RELATIONSDLG, FAR_PASCAL)
uint16_t RELATIONSDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  FRAME_ENTER_REGS(RELATIONS_FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_DESTROY:
      if (g_dialog_changed != 0) {
        CALL(log_relations);
        InvalidateRect(g_hwnd_map, 0, 1);
      }
      break;
    case WM_PAINT:
      paint_relations(window);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (GetDlgItem(window, ID_PLAYERS) != (uint16_t)lParam) answer = use_dialog_color(wParam);
      break;
    case WM_INITDIALOG:
    case WM_ERASEBKGND:
      if (message == WM_INITDIALOG) init_relations(window);
      erase_dialog(window, wParam, RELATIONS_LAST_AT);
      answer = 1;
      break;
    case WM_COMMAND: answer = relations_command(window, wParam); break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- The name of a battle plan ---- */

/* NEWPLANNAMEDLG: ask for the name of a battle plan; "OK" puts it into the plan that is being edited.
 * Tag: 30:0x038e NEWPLANNAMEDLG, FAR PASCAL (window, message, wParam, lParam); AX = done, or the brush of a control. */
DECOMP(30, 0x038e, NEWPLANNAMEDLG, FAR_PASCAL)
uint16_t NEWPLANNAMEDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 8, CLIENT_AT = -8, ASIDE = 70, NAME_LENGTH = 31 };
  FRAME_ENTER_REGS(FRAME, 1);
  uint16_t answer = 1;
  switch (message) {
    case WM_ERASEBKGND: erase_dialog(window, wParam, CLIENT_AT); break;
    case WM_CTLCOLOR: answer = lParam >> 16 == CTLCOLOR_STATIC ? use_dialog_color(wParam) : 0; break;
    case WM_INITDIALOG:
      SetWindowPos(window, 0, (int16_t)(g_battle_plans_x + ASIDE), (int16_t)(g_battle_plans_y + ASIDE), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
      SendDlgItemMessage(window, ID_PLAN_NAME, EM_LIMITTEXT, NAME_LENGTH, 0);
      SetDlgItemText(window, ID_PLAN_NAME, ds_far(edited_name()));
      break;
    case WM_COMMAND:
      if (wParam == ID_OK || wParam == ID_CANCEL) {
        if (wParam == ID_OK) {
          GetDlgItemText(window, ID_PLAN_NAME, ds_far(edited_name()), NAME_LENGTH + 1);
          g_dialog_changed = 1;
        }
        EndDialog(window, wParam == ID_OK);
      } else if (wParam == ID_HELP) {
        show_help(window, HELP_ON_PLANS);
      } else {
        answer = 0;
      }
      break;
    default: answer = 0; break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- Battle plans ---- */


/* The plan that is edited goes back into the table of the player. */
static void store_plan(void) { *plan_of(g_current_player, g_battle_plan_shown) = *edited_plan(); }
static void store_and_log_plan(void)
{
  store_plan();
  CALL(log_battle_plan, DS_EDITED_PLAN);
}
static void store_changed_plan(void)
{
  if (g_dialog_changed == 0) return;
  store_and_log_plan();
  g_dialog_changed = 0;
}
static void load_plan(void) { *edited_plan() = *plan_of(g_current_player, g_battle_plan_shown); }

static void select_line(uint16_t window, uint16_t id, uint16_t line) { tell_control(window, id, CB_SETCURSEL, line, 0); }
static uint16_t selected_line(uint16_t window, uint16_t id) { return (uint16_t)tell_control(window, id, CB_GETCURSEL, 0, 0); }
static void list_plans(uint16_t window)
{
  for (uint16_t n = 0; n < g_battle_plan_counts[g_current_player]; n++) {
    uint16_t list = GetDlgItem(window, ID_PLANS);
    uint32_t plan = further(table_of(DS_BATTLE_PLAN_PTRS, g_current_player), (uint16_t)(n * sizeof(struct BattlePlan)));
    SendMessage(list, CB_ADDSTRING, 0, further(plan, offsetof(struct BattlePlan, name)));
  }
}
static void list_plans_again(uint16_t window)
{
  tell_control(window, ID_PLANS, CB_RESETCONTENT, 0, 0);
  list_plans(window);
}
static void list_texts(uint16_t window, uint16_t id, uint16_t first, uint16_t last)
{
  for (uint16_t number = first; number <= last; number++) add_text(window, id, CB_ADDSTRING, number);
}
/* The first plan keeps its name and cannot be deleted. */
static void enable_for_plan(uint16_t window, uint16_t id) { EnableWindow(GetDlgItem(window, (int16_t)id), (int16_t)g_battle_plan_shown > 0); }

static void show_tactic(uint16_t window) { select_line(window, ID_TACTIC, edited_plan()->flags & PLAN_TACTIC_MASK); }
static void show_primary_target(uint16_t window) { select_line(window, ID_PRIMARY, edited_plan()->targets & PLAN_PRIMARY_MASK); }
static void show_secondary_target(uint16_t window) { select_line(window, ID_SECONDARY, edited_plan()->targets >> PLAN_SECONDARY_SHIFT); }
static void show_dump_cargo(uint16_t window) { tell_control(window, ID_DUMP_CARGO, BM_SETCHECK, (edited_plan()->flags & PLAN_DUMP_CARGO) != 0, 0); }
/* The list of whom to attack leaves out the current player. */
static void show_who(uint16_t window)
{
  uint16_t who = edited_plan()->attack_who & PLAN_WHO_MASK;
  if ((int16_t)who >= (int16_t)(g_current_player + ATTACK_ONE)) who--;
  select_line(window, ID_WHO, who);
}
static uint8_t chosen_who(uint16_t window)
{
  uint16_t who = selected_line(window, ID_WHO);
  if ((g_game_flags & GAME_ONE_PERSON) != 0) who = ATTACK_EVERYONE;
  else if ((int16_t)(g_current_player + ATTACK_ONE) <= (int16_t)who) who++;
  return (uint8_t)who;
}

static void init_who(uint16_t window)
{
  enum { NOBODY = 120, EVERYONE = 123 };
  if ((g_game_flags & GAME_ONE_PERSON) != 0) {
    add_text(window, ID_WHO, CB_ADDSTRING, EVERYONE);
    select_line(window, ID_WHO, 0);
    EnableWindow(GetDlgItem(window, ID_WHO), 0);
    return;
  }
  list_texts(window, ID_WHO, NOBODY, EVERYONE);
  list_other_players(window, ID_WHO, CB_ADDSTRING, 1);
  show_who(window);
}
static void init_plans(uint16_t window)
{
  enum { FIRST_TACTIC = 404, LAST_TACTIC = 409, FIRST_TARGET = 396, LAST_TARGET = 403 };
  CALL(window_place, window, DS_PLANS_PLACE, USE_PLACE);
  g_battle_plan_shown = g_selection_kind == KIND_FLEET ? NEAR_AT(struct Fleet, DS_CURRENT_FLEET).battle_plan : 0;
  load_plan();
  list_plans(window);
  select_line(window, ID_PLANS, g_battle_plan_shown);
  enable_for_plan(window, ID_RENAME);
  enable_for_plan(window, ID_DELETE);
  list_texts(window, ID_TACTIC, FIRST_TACTIC, LAST_TACTIC);
  show_tactic(window);
  list_texts(window, ID_PRIMARY, FIRST_TARGET, LAST_TARGET);
  show_primary_target(window);
  init_who(window);
  list_texts(window, ID_SECONDARY, FIRST_TARGET, LAST_TARGET);
  show_secondary_target(window);
  show_dump_cargo(window);
  g_dialog_changed = 0;
  if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) CALL(next_tutorial_step);
}

/* Another plan was chosen in the list. */
static void change_plan(uint16_t window)
{
  uint16_t line = selected_line(window, ID_PLANS);
  if (line == g_battle_plan_shown) return;
  store_changed_plan();
  g_battle_plan_shown = line;
  load_plan();
  show_primary_target(window);
  show_secondary_target(window);
  show_dump_cargo(window);
  enable_for_plan(window, ID_RENAME);
  enable_for_plan(window, ID_DELETE);
  show_tactic(window);
  show_who(window);
}
static void set_plan_number(void) { edited_plan()->owner_and_number = with_high(edited_plan()->owner_and_number, g_battle_plan_shown); }
static void delete_plan(uint16_t window)
{
  enum { ASK = 1 };
  store_changed_plan();
  edited_plan()->flags |= BATTLE_PLAN_FLAG_DELETED;
  store_plan();
  set_plan_number();
  if (CALL16(delete_battle_plan, g_battle_plan_shown, ASK) == 0) {
    edited_plan()->flags &= (uint8_t)~BATTLE_PLAN_FLAG_DELETED;
    store_plan();
    return;
  }
  CALL(log_battle_plan, DS_EDITED_PLAN);
  select_line(window, ID_PLANS, (uint16_t)(g_battle_plan_shown - 1));
  list_plans_again(window);
  select_line(window, ID_PLANS, (uint16_t)(g_battle_plan_shown - 1));
  change_plan(window);
}

/* The name of a copy: "Name (2)", "Name (3)" and so on, but after 9 comes 0. A name without room stays as it is. */
static void number_name(void)
{
  enum { LONGEST = 27, IS_DIGIT = 4, DS_COPY_MARK = 3548 /* " (2)" */, MARK_SIZE = 5 };
  uint16_t end = (uint16_t)(edited_name() + strlen(LINN(edited_name())));
  if (end - edited_name() > LONGEST) return;
  uint8_t *digit = &NEAR_AT(uint8_t, end - 2);
  bool is_copy = NEAR_AT(uint8_t, end - 1) == ')' && (NEAR_AT(uint8_t, (uint16_t)(DS_CHARACTER_CLASSES + (int8_t)*digit)) & IS_DIGIT) != 0 &&
                 NEAR_AT(uint8_t, end - 3) == '(';
  if (is_copy) *digit = *digit == '9' ? '0' : (uint8_t)(*digit + 1);
  else memcpy(LINN(end), LINN(DS_COPY_MARK), MARK_SIZE);
}
/* A new plan is a copy of the one that is shown. */
static void add_plan(uint16_t window)
{
  store_changed_plan();
  g_battle_plan_shown = g_battle_plan_counts[g_current_player]++;
  number_name();
  set_plan_number();
  store_plan();
  show_tactic(window);
  list_plans_again(window);
  select_line(window, ID_PLANS, g_battle_plan_shown);
  show_primary_target(window);
  show_secondary_target(window);
  show_dump_cargo(window);
  show_who(window);
  g_dialog_changed = 1;
  EnableWindow(GetDlgItem(window, ID_RENAME), 1);
}
static void rename_plan(uint16_t window)
{
  enum { NAME_TEMPLATE = 2019, NEWPLANNAMEDLG_AT = 910 };
  CALL(window_place, window, DS_PLANS_PLACE, SAVE_PLACE);
  uint32_t procedure = MakeProcInstance(MK_FP(SEG_SEL(30), NEWPLANNAMEDLG_AT), g_app_instance);
  int16_t renamed = DialogBox(g_app_instance, NAME_TEMPLATE, g_main_window, procedure);
  FreeProcInstance(procedure);
  SetFocus(window);
  if (renamed != 0) {
    store_plan();
    list_plans_again(window);
    select_line(window, ID_PLANS, g_battle_plan_shown);
  }
  enable_for_plan(window, ID_RENAME);
  enable_for_plan(window, ID_DELETE);
}
static void close_plans(uint16_t window)
{
  enum { NO_PLAN = 0xffff };
  if (g_dialog_changed != 0) store_and_log_plan();
  CALL(window_place, window, DS_PLANS_PLACE, SAVE_PLACE);
  EndDialog(window, (int16_t)g_battle_plan_shown);
  if (g_selection_kind == KIND_FLEET) CALL(fill_battle_plan_combo, NEAR_AT(struct Fleet, DS_CURRENT_FLEET).battle_plan + 1);
  g_battle_plan_shown = NO_PLAN;
}

static uint16_t plans_command(uint16_t window, uint16_t id)
{
  enum { MOST_PLANS = 15 };
  struct BattlePlan *plan = edited_plan();
  switch (id) {
    case ID_OK:
    case ID_CANCEL: close_plans(window); return 1;
    case ID_HELP: show_help(window, HELP_ON_PLANS); return 1;
    case ID_DELETE: delete_plan(window); return 0;
    case ID_PLANS: change_plan(window); return 0;
    case ID_NEW:
      if (g_battle_plan_counts[g_current_player] == MOST_PLANS) return 0;
      add_plan(window);
      rename_plan(window);
      return 0;
    case ID_RENAME: rename_plan(window); return 0;
    case ID_DUMP_CARGO: {
      bool dump = (SendDlgItemMessage(window, ID_DUMP_CARGO, BM_GETCHECK, 0, 0) & 1) != 0;
      plan->flags = (uint8_t)((plan->flags & ~PLAN_DUMP_CARGO) | (dump ? PLAN_DUMP_CARGO : 0));
      break;
    }
    case ID_PRIMARY: plan->targets = with_low(plan->targets, selected_line(window, id)); break;
    case ID_SECONDARY: plan->targets = with_high(plan->targets, selected_line(window, id)); break;
    case ID_WHO: plan->attack_who = (uint8_t)((plan->attack_who & ~PLAN_WHO_MASK) | (chosen_who(window) & PLAN_WHO_MASK)); break;
    case ID_TACTIC: plan->flags = with_low(plan->flags, selected_line(window, id)); break;
    default: return 0;
  }
  g_dialog_changed = 1;
  return 0;
}

/* BATTLEPLANSDLG: the dialog in which the player makes, changes and deletes battle plans.
 * Tag: 30:0x049a BATTLEPLANSDLG, FAR PASCAL (window, message, wParam, lParam); AX = done, or the brush of a control.
 * WM_CTLCOLOR looks for the control among the lists, but then gives every control the color of the dialog; its test for static texts is never reached. */
DECOMP(30, 0x049a, BATTLEPLANSDLG, FAR_PASCAL)
uint16_t BATTLEPLANSDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 16, CLIENT_AT = -12 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_ERASEBKGND:
      erase_dialog(window, wParam, CLIENT_AT);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      for (uint16_t id = ID_DUMP_CARGO; id <= ID_WHO; id++)
        if (GetDlgItem(window, (int16_t)id) == (uint16_t)lParam) break;
      answer = use_dialog_color(wParam);
      break;
    case WM_INITDIALOG:
      init_plans(window);
      answer = 1;
      break;
    case WM_COMMAND: answer = plans_command(window, wParam); break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* The fleets with a battle plan that goes away get the one before it; the plans behind it move up. With `only_look` nothing is changed. */
struct PlanUse { bool used, later_used; };
static struct PlanUse take_plan_from_fleets(uint16_t number, bool only_look)
{
  struct PlanUse use = {false, false};
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((int16_t)fleet->owner < (int16_t)g_current_player) continue;
    if ((int16_t)fleet->owner > (int16_t)g_current_player) break;
    if (fleet->battle_plan < number) continue;
    if (!only_look) {
      fleet->battle_plan--;
    } else if (fleet->battle_plan == number) {
      use.used = true;
      break;
    } else {
      use.later_used = true;
    }
  }
  return use;
}

/* delete_battle_plan: delete a battle plan of the current player.
 * Tag: 30:0x0fe8 FUN_10e8_0fe8, FAR CDECL (number, ask); AX = 0 when the player was asked, because a fleet uses the plan, and did not want to. */
DECOMP(30, 0x0fe8, delete_battle_plan, FAR_CDECL)
uint16_t delete_battle_plan(uint16_t number, uint16_t ask)
{
  enum { FRAME = 6, PLAN_IN_USE = 842, QUESTION = MB_OKCANCEL | MB_ICONEXCLAMATION };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 1;
  struct PlanUse use = take_plan_from_fleets(number, ask != 0);
  if (use.used && CALL16(show_message, PLAN_IN_USE, QUESTION) == IDCANCEL) {
    answer = 0;
  } else {
    if (use.used || use.later_used) take_plan_from_fleets(number, false);
    uint8_t left = --g_battle_plan_counts[g_current_player];
    for (int16_t n = (int16_t)number; n < left; n++) {
      struct BattlePlan *plan = plan_of(g_current_player, (uint16_t)n);
      *plan = *plan_of(g_current_player, (uint16_t)(n + 1));
      plan->owner_and_number = with_high(plan->owner_and_number, (uint16_t)n);
    }
  }
  FRAME_LEAVE();
  return answer;
}
