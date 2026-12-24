/* Decompiled code segment 30 (NE segment 30, selector 0x00F0), the dialogs for the relations with other players and for battle plans,
 * and the battle code: who fights whom, what each stack of ships (a BattleToken) can do, how it moves and fires, what its losses are, how a whole battle
 * goes, what the players hear and learn afterwards, and the bombing of planets. */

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

/* How players regard each other (Player.relations). */
enum { RELATION_NEUTRAL = 0, RELATION_FRIEND = 1, RELATION_ENEMY = 2 };

/* BattlePlan: its tactic and flags, its two kinds of targets, and whom it attacks. Numbers from ATTACK_ONE on are a single player. */
enum {
  PLAN_TACTIC_MASK = 15, PLAN_DUMP_CARGO = 128, PLAN_PRIMARY_MASK = 15, PLAN_SECONDARY_SHIFT = 4, PLAN_WHO_MASK = 31, PLAN_NUMBER_SHIFT = 4, PLAN_OWNER_MASK = 15,
  ATTACK_NOBODY = 0, ATTACK_ENEMIES = 1, ATTACK_ENEMIES_AND_NEUTRALS = 2, ATTACK_EVERYONE = 3, ATTACK_ONE = 4
};

/* The categories of parts, one bit each, as in DesignSlot.category, and the parts that matter in a battle. */
enum {
  CATEGORY_ENGINE = 1, CATEGORY_SCANNER = 2, CATEGORY_SHIELD = 4, CATEGORY_ARMOR = 8, CATEGORY_BEAM = 16, CATEGORY_TORPEDO = 32, CATEGORY_WEAPON = 48,
  CATEGORY_BOMB = 64, CATEGORY_MINING_ROBOT = 128, CATEGORY_ELECTRICAL = 2048, CATEGORY_MECHANICAL = 4096,
  LANGSTON_SHELL = 6, MEGA_POLY_SHELL = 9, MULTI_CONTAINED_MUNITION = 18, ALIEN_MINER = 6, ORBITAL_CONSTRUCTION = 1, MANEUVERING_JET = 7, OVERTHRUSTER = 8,
  BEAM_DEFLECTOR = 10, MULTI_FUNCTION_POD = 4, FIRST_COMPUTER = 5, LAST_COMPUTER = 7, FIRST_JAMMER = 8, LAST_JAMMER = 11, FIRST_CAPACITOR = 12, LAST_CAPACITOR = 13,
  ENERGY_DAMPENER = 14, TACHYON_DETECTOR = 15
};

/* BattleToken.kind, .tactic_and_role and .flags. */
enum { TOKEN_ROLE_SHIFT = 4, TOKEN_TACTIC_MASK = 15, TOKEN_LOW_NIBBLE = 15, TOKEN_HIGH_SHIFT = 4 };
enum { ROLE_ARMED = 3, ROLE_BOMBER = 4, ROLE_UNARMED = 5, ROLE_FUEL_TRANSPORT = 6, ROLE_FREIGHTER = 7 };
enum { TOKEN_ESCAPE_IN_7 = 224 };

enum { PERCENT = 100, NO_WEAPON = -1, MOST_INITIATIVE = 63, HOLDS_CARGO = 2, MINERALS_AND_COLONISTS = 4, FULL_DESIGN = 7 /* ShipDesign.version */ };

enum { BEAM_ONLY_SHIELDS = 1 /* it does nothing to a hull */, BEAM_HITS_ALL = 2 /* every enemy in range */ };

#pragma pack(push, 1)
/* The record in code segment 2 of an engine, and of any other part. */
struct BattlePartRecord {
  uint8_t common[52];
  union {
    struct {
      uint16_t value /* of a weapon: its range */, power, initiative;
      union { uint16_t accuracy /* of a torpedo, in percent */, beam_kind /* BEAM_ */; };
    };
    struct { uint16_t engine_kind; int16_t fuel_use[12]; };
  };
};
#pragma pack(pop)
_Static_assert(offsetof(struct BattlePartRecord, fuel_use) == 54, "2:0x50a2");

static uint32_t further(uint32_t at, uint16_t bytes) { return MK_FP(FP_SEG(at), (uint16_t)(FP_OFF(at) + bytes)); }
static uint16_t player_bit(uint16_t player) { return (uint16_t)(1u << (player & 31)); }
/* The low or the high half of a byte gets another value. */
static uint8_t with_low(uint8_t byte, uint16_t low) { return (uint8_t)((byte & 240) | (low & 15)); }
static uint8_t with_high(uint8_t byte, uint16_t high) { return (uint8_t)((byte & 15) | high << 4); }

static uint32_t table_of(uint16_t table, uint16_t player) { return NEAR_AT(uint32_ua, (uint16_t)(table + player * sizeof(FARPTR))); }
static struct BattlePlan *plan_of(uint16_t player, uint16_t number)
{
  return FAR_AT(struct BattlePlan, further(table_of(DS_BATTLE_PLAN_PTRS, player), (uint16_t)(number * sizeof(struct BattlePlan))));
}
static uint32_t ship_design_of(uint16_t player, uint16_t slot) { return further(table_of(DS_SHIP_DESIGNS, player), (uint16_t)(slot * sizeof(struct ShipDesign))); }
/* The number of a fleet has its owner in it. */
static uint16_t owner_in_id(const struct Fleet *fleet)
{
  enum { OWNER_SHIFT = 9, OWNER_MASK = 15 };
  return (fleet->id >> OWNER_SHIFT) & OWNER_MASK;
}
static uint16_t roll(uint16_t limit) { return CALL16(random_below, limit); }

/* ---- The dialogs ------------------------------------------------------------------------------------------------------------------------------- */

enum { ID_OK = 1, ID_CANCEL = 2, ID_HELP = 118, ID_PLAN_NAME = 268 };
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
  enum { HELP_ONE_TOPIC = 1 };
  WinHelp(window, ds_far(g_help_file_name), HELP_ONE_TOPIC, topic);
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

enum { FOR_ONE_PERSON = 4 /* g_game_flags: then everybody is attacked */ };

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
  if ((g_game_flags & FOR_ONE_PERSON) != 0) who = ATTACK_EVERYONE;
  else if ((int16_t)(g_current_player + ATTACK_ONE) <= (int16_t)who) who++;
  return (uint8_t)who;
}

static void init_who(uint16_t window)
{
  enum { NOBODY = 120, EVERYONE = 123 };
  if ((g_game_flags & FOR_ONE_PERSON) != 0) {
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
  enum { FIRST_TACTIC = 404, LAST_TACTIC = 409, FIRST_TARGET = 396, LAST_TARGET = 403, TUTORIAL = 8 };
  CALL(window_place, window, DS_PLANS_PLACE, USE_PLACE);
  g_battle_plan_shown = g_selection_kind_maybe == KIND_FLEET ? NEAR_AT(struct Fleet, DS_CURRENT_FLEET).battle_plan : 0;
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
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0) CALL(next_tutorial_step);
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
  enum { LONGEST = 27, DS_CHARACTER_CLASSES = 6485, IS_DIGIT = 4, DS_COPY_MARK = 3548 /* " (2)" */, MARK_SIZE = 5 };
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
  if (g_selection_kind_maybe == KIND_FLEET) CALL(fill_battle_plan_combo, NEAR_AT(struct Fleet, DS_CURRENT_FLEET).battle_plan + 1);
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

/* ---- Players with a bad key -------------------------------------------------------------------------------------------------------------------- */

enum { ABOUT_THE_THING = 0xfffb /* a message about the first thing it names */, PLAYER_BAD_ORDERS = 4 /* Player.turn_flags */ };

/* A part of an amount in percent. */
static int32_t percent_of(int32_t amount, int32_t percent) { return idiv32(mul32(amount, percent), PERCENT); }

/* A fleet goes away, or loses a part of its minerals. */
static void punish_fleet(struct Fleet *fleet)
{
  enum { ONE_IN = 12, LEAST = 10, SPREAD = 11, FLEET_GONE = 260, MINERALS_GONE = 261 };
  if (roll(ONE_IN) == 0) {
    fleet->flags |= FLEET_FLAG_EMPTY;
    CALL(add_message_two_values, fleet->owner, FLEET_GONE, ABOUT_THE_THING, fleet->id, 0);
    return;
  }
  uint16_t percent = 0;
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) {
    if ((int32_t)fleet->cargo[kind] <= 0) continue;
    if (percent == 0) percent = (uint16_t)(roll(SPREAD) + LEAST);
    int32_t lost = percent_of((int32_t)fleet->cargo[kind], percent);
    fleet->cargo[kind] -= (uint32_t)(lost == 0 ? 1 : lost);
  }
  if (percent != 0) CALL(add_message_two_values, fleet->owner, MINERALS_GONE, ABOUT_THE_THING, fleet->id, percent);
}
/* A planet loses mines, or something of a mineral. */
static void punish_planet(struct Planet *planet)
{
  enum { ONE_IN_MINES = 8, MINES_SPREAD = 31, ONE_IN = 15, SPREAD = 41, LEAST = 5, MINES_GONE = 262, MINERALS_GONE = 263, MOST = 30000 };
  int32_t mines = (int32_t)((planet->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT);
  if (mines != 0 && roll(ONE_IN_MINES) == 0) {
    int32_t lost = percent_of(mines, roll(MINES_SPREAD) + LEAST);
    if (lost <= 0) lost = 1;
    uint32_t left = (uint32_t)(mines - lost) << PLANET_MINES_SHIFT;
    planet->installations = (planet->installations & ~(uint32_t)PLANET_MINES_MASK) | (left & PLANET_MINES_MASK);
    CALL(add_message_two_values, planet->owner, MINES_GONE, ABOUT_THE_THING, planet->id, (uint16_t)lost);
    return;
  }
  if (roll(ONE_IN) != 0) return;
  uint16_t kind = roll(MINERAL_COUNT);
  int32_t lost = percent_of((int32_t)planet->surface_cargo[kind], roll(SPREAD) + LEAST);
  if (lost <= 0) return;
  if (lost > MOST) lost = MOST;
  planet->surface_cargo[kind] -= (uint32_t)lost;
  CALL(add_message, planet->owner, MINERALS_GONE, ABOUT_THE_THING, planet->id, (uint16_t)lost, (uint16_t)(kind + 1), 0, 0, 0, 0);
}

/* punish_bad_keys: from the tenth turn on, the players whose orders came with a bad key lose fleets, mines and minerals.
 * Tag: 30:0x1104 FUN_10e8_1104, FAR CDECL (no arguments); no result. */
DECOMP(30, 0x1104, punish_bad_keys, FAR_CDECL)
void punish_bad_keys(void)
{
  enum { FRAME = 46, FIRST_TURN = 10 };
  bool bad[MAX_PLAYERS] = {false}, any = false;
  FRAME_ENTER_REGS(FRAME, 2);
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    bad[player] = (player_row(player)->turn_flags & PLAYER_BAD_ORDERS) != 0;
    any = any || bad[player];
  }
  if (any && g_current_turn >= FIRST_TURN) {
    for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
      uint32_t at = fleet_table_entry((uint16_t)n);
      if (at == 0) break;
      struct Fleet *fleet = FAR_AT(struct Fleet, at);
      if ((fleet->flags & FLEET_FLAG_EMPTY) == 0 && bad[fleet->owner]) punish_fleet(fleet);
    }
    uint16_t end = (uint16_t)(g_planet_table + g_planet_count * sizeof(struct Planet));
    for (uint16_t at = g_planet_table; at < end; at = (uint16_t)(at + sizeof(struct Planet))) {
      struct Planet *planet = FAR_REC(struct Planet, g_planet_table_segment_maybe, at);
      if (planet->owner != OWNER_NONE && bad[planet->owner]) punish_planet(planet);
    }
  }
  FRAME_LEAVE();
}

/* ---- What a design is ---------------------------------------------------------------------------------------------------------------------------- */

/* fleet_has_bombs: whether one of the designs in a fleet has bombs.
 * Tag: 30:0x142c FUN_10e8_142c, FAR CDECL (fleet: far pointer); AX = 0 or 1. */
DECOMP(30, 0x142c, fleet_has_bombs, FAR_CDECL)
uint16_t fleet_has_bombs(uint32_t fleet_at)
{
  enum { FRAME = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint16_t answer = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS && answer == 0; slot++)
    if (fleet->ship_count[slot] != 0) answer = CALL16(design_has_bombs, ARG32(ship_design_of(owner_in_id(fleet), slot))) != 0;
  FRAME_LEAVE();
  return answer;
}

/* design_has_bombs: whether a design has bombs or another part that kills colonists, which makes it a target of the kind "bombers".
 * Tag: 30:0x14a0 FUN_10e8_14a0, FAR CDECL (design: far pointer); AX = 0 or 1. */
DECOMP(30, 0x14a0, design_has_bombs, FAR_CDECL)
uint16_t design_has_bombs(uint32_t design_at)
{
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  for (uint16_t n = 0; n < design->slot_count; n++) {
    const struct DesignSlot *slot = &design->slots[n];
    if (slot->count == 0) continue;
    if (slot->category == CATEGORY_BOMB) return 1;
    if (slot->category == CATEGORY_BEAM && slot->item == MULTI_CONTAINED_MUNITION) return 1;
    if (slot->category == CATEGORY_MECHANICAL && slot->item == ORBITAL_CONSTRUCTION) return 1;
  }
  return 0;
}

/* can_fleet_fight: whether one of the designs in a fleet has weapons; a design that is not fully known does not count.
 * Tag: 30:0x150c FUN_10e8_150c, FAR CDECL (fleet: far pointer); AX = 0 or 1. */
DECOMP(30, 0x150c, can_fleet_fight, FAR_CDECL)
uint16_t can_fleet_fight(uint32_t fleet_at)
{
  enum { FRAME = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint16_t answer = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS && answer == 0; slot++) {
    uint32_t design = ship_design_of(owner_in_id(fleet), slot);
    if (fleet->ship_count[slot] == 0 || CALL16(design_has_weapons, ARG32(design)) == 0) continue;
    answer = FAR_AT(struct ShipDesign, design)->version == FULL_DESIGN;
  }
  FRAME_LEAVE();
  return answer;
}

/* design_has_weapons: whether a design has beam weapons or torpedoes.
 * Tag: 30:0x158a FUN_10e8_158a, FAR CDECL (design: far pointer); AX = 0 or 1. */
DECOMP(30, 0x158a, design_has_weapons, FAR_CDECL)
uint16_t design_has_weapons(uint32_t design_at)
{
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  for (uint16_t n = 0; n < design->slot_count; n++)
    if ((design->slots[n].category & CATEGORY_WEAPON) != 0 && design->slots[n].count != 0) return 1;
  return 0;
}

/* is_fuel_transport: whether the hull of a design is one of the two fuel transports.
 * Tag: 30:0x15d2 FUN_10e8_15d2, FAR CDECL (design: far pointer); AX = 0 or 1. */
DECOMP(30, 0x15d2, is_fuel_transport, FAR_CDECL)
uint16_t is_fuel_transport(uint32_t design_at)
{
  enum { FUEL_TRANSPORT = 25, SUPER_FUEL_TRANSPORT = 26 };
  uint16_t hull = FAR_AT(struct ShipDesign, design_at)->hull;
  return hull == FUEL_TRANSPORT || hull == SUPER_FUEL_TRANSPORT;
}

/* set_token_behavior: what a stack of ships is to its enemies (armed, a bomber, a freighter...), and what the battle plan of its fleet tells it to do.
 * Tag: 30:0x15f0 FUN_10e8_15f0, FAR CDECL (token, fleet: far pointers, design slot); no result.
 * Ships without weapons always get the tactic 0, disengage; a stack that disengages leaves the board after 7 moves. */
DECOMP(30, 0x15f0, set_token_behavior, FAR_CDECL)
void set_token_behavior(uint32_t token_at, uint32_t fleet_at, uint16_t slot)
{
  enum { FRAME = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct BattleToken *token = FAR_AT(struct BattleToken, token_at);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint32_t design = ship_design_of(owner_in_id(fleet), slot);
  uint16_t role = ROLE_UNARMED;
  if (CALL16(design_has_weapons, ARG32(design)) != 0) role = ROLE_ARMED;
  else if (CALL16(design_has_bombs, ARG32(design)) != 0) role = ROLE_BOMBER;
  else if (CALL16(is_fuel_transport, ARG32(design)) != 0) role = ROLE_FUEL_TRANSPORT;
  else if (CALL16(design_capacity, ARG32(design), HOLDS_CARGO) != 0) role = ROLE_FREIGHTER;
  const struct BattlePlan *plan = plan_of(owner_in_id(fleet), fleet->battle_plan);
  uint16_t tactic = role == ROLE_ARMED ? plan->flags & PLAN_TACTIC_MASK : 0;
  token->targets = plan->targets;
  token->tactic_and_role = (uint8_t)(role << TOKEN_ROLE_SHIFT | tactic);
  if (tactic == 0) token->flags = (uint16_t)((token->flags & ~BATTLE_TOKEN_MOVES_MASK) | TOKEN_ESCAPE_IN_7);
  FRAME_LEAVE();
}

/* ---- Salvage ------------------------------------------------------------------------------------------------------------------------------------- */

enum { SALVAGE_WARP_MASK = 15360, SALVAGE_NO_TARGET = 1023, SALVAGE_NEW = 16384, SALVAGE_SIZE_MASK = 16383, A_PACKET = 1 };

/* dump_fleet_cargo: a fleet whose battle plan says so throws its minerals away before the battle: onto the planet below it, or as salvage.
 * Tag: 30:0x173e FUN_10e8_173e, FAR CDECL (fleet: far pointer); AX = whether it did. */
DECOMP(30, 0x173e, dump_fleet_cargo, FAR_CDECL)
uint16_t dump_fleet_cargo(uint32_t fleet_at)
{
  enum { FRAME = 18, POSITION_AT = -18, DS_BATTLE_SALVAGE = 23102 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  bool has_minerals = fleet->cargo[CARGO_IRONIUM] != 0 || fleet->cargo[CARGO_BORANIUM] != 0 || fleet->cargo[CARGO_GERMANIUM] != 0;
  bool dumps = has_minerals && (plan_of(owner_in_id(fleet), fleet->battle_plan)->flags & PLAN_DUMP_CARGO) != 0;
  if (dumps) {
    if (fleet->planet_id != FLEET_IN_DEEP_SPACE) {
      struct Planet *planet = FAR_AT(struct Planet, CALL(planet_by_id, fleet->planet_id));
      for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) planet->surface_cargo[kind] += fleet->cargo[kind];
    } else {
      BP_LOCAL(uint32_t, POSITION_AT) = fleet->xy;
      CALL(add_salvage, DS_BATTLE_SALVAGE, ARG32(further(fleet_at, offsetof(struct Fleet, cargo))), owner_in_id(fleet), bp_near(POSITION_AT));
    }
    for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) fleet->cargo[kind] = 0;
  }
  FRAME_LEAVE();
  return dumps;
}

static bool planet_is_at(uint32_t position)
{
  for (int16_t id = 0; id < (int16_t)g_planet_count_in_game; id++)
    if (planet_position((uint16_t)id) == position) return true;
  return false;
}
/* A new, empty heap of salvage, as a far pointer; 0 when there is no room for it. */
static uint32_t new_salvage(uint16_t owner, uint32_t position)
{
  uint32_t at = CALL(create_map_object, owner, A_PACKET);
  if (at == 0) return 0;
  struct MapObject *salvage = FAR_AT(struct MapObject, at);
  salvage->xy = position;
  salvage->packet_target = (uint16_t)((salvage->packet_target & ~SALVAGE_WARP_MASK) | SALVAGE_NO_TARGET);
  return at;
}
/* The sum of three amounts; when nothing is there, a little of each is made up. */
static int32_t total_or_a_little(int32_ua *minerals)
{
  enum { A_LITTLE = 10 };
  int32_t total = 0;
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) total = add32(total, minerals[kind]);
  while (total == 0)
    for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) {
      minerals[kind] = roll(A_LITTLE);
      total += minerals[kind];
    }
  return total;
}
/* What is on a heap goes back to the amounts; the result is how much that is. */
static int32_t take_heap(struct MapObject *heap, int32_ua *minerals)
{
  int32_t taken = 0;
  for (uint16_t kind = 0; kind < MINERAL_COUNT; kind++) {
    minerals[kind] = add32(minerals[kind], heap->minerals[kind]);
    taken += heap->minerals[kind];
    heap->minerals[kind] = 0;
  }
  heap->packet_size &= (uint16_t)~SALVAGE_SIZE_MASK;
  return taken;
}
/* Puts the amounts on the heap and, whenever one is full, on a new one. The result is the last heap, 0 when there was no room for a new one. */
static uint32_t fill_heaps(uint32_t heap_at, int32_ua *minerals, int32_t total, uint16_t owner, uint32_t position)
{
  enum { FULL = 3000, UNIT = 10 };
  for (uint16_t kind = 0; total > 0; kind = (uint16_t)((kind + 1) % MINERAL_COUNT)) {
    struct MapObject *heap = FAR_AT(struct MapObject, heap_at);
    uint16_t units = heap->packet_size & SALVAGE_SIZE_MASK, size;
    int32_t put = minerals[kind];
    bool too_much = add32(units * UNIT, put) > FULL * UNIT;
    if (too_much) {
      put = (FULL - units) * UNIT;
      size = FULL;
    } else {
      size = (uint16_t)(units + idiv32(add32(put, UNIT - 1), UNIT));
    }
    heap->packet_size = (uint16_t)((heap->packet_size & ~SALVAGE_SIZE_MASK) | (size & SALVAGE_SIZE_MASK));
    heap->minerals[kind] = (int16_t)(heap->minerals[kind] + put);
    minerals[kind] = sub32(minerals[kind], put);
    total = sub32(total, put);
    if (too_much) heap_at = new_salvage(owner, position);
    if (heap_at == 0) return 0;
  }
  return heap_at;
}

/* add_salvage: minerals are left in space: on the heap of salvage of this battle, or on a new one; one heap holds 30000 kT.
 * Tag: 30:0x183a FUN_10e8_183a, FAR CDECL (heap: near pointer to a far one, 0 = none yet; minerals: far pointer to three amounts, owner, position: near
 * pointer); no result. The amounts are used up.
 * Nothing happens at the place of a planet. When all amounts are 0, less than 10 kT of each are left there. When there is no room for another heap, the
 * caller keeps the first one and the rest is lost. */
DECOMP(30, 0x183a, add_salvage, FAR_CDECL)
void add_salvage(uint16_t heap_at, uint32_t minerals_at, uint16_t owner, uint16_t position_at)
{
  enum { FRAME = 28 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t heap = NEAR_AT(uint32_ua, heap_at), position = NEAR_AT(uint32_ua, position_at);
  if (!planet_is_at(position)) {
    int32_ua *minerals = FAR_AT(int32_ua, minerals_at);
    int32_t total = total_or_a_little(minerals);
    if (heap != 0) total = add32(total, take_heap(FAR_AT(struct MapObject, heap), minerals));
    else heap = new_salvage(owner, position);
    if (heap != 0) {
      FAR_AT(struct MapObject, heap)->packet_target |= SALVAGE_NEW;
      heap = fill_heaps(heap, minerals, total, owner, position);
    }
    if (heap != 0) NEAR_AT(uint32_ua, heap_at) = heap;
  }
  FRAME_LEAVE();
}

/* ---- Who fights whom ------------------------------------------------------------------------------------------------------------------------------ */

/* Fleet.flags and Fleet.state_flags in a battle. */
enum {
  FLEET_FIGHTS = 1, FLEET_CHECKED_FOR_BATTLE = 8, FLEET_LEFT_OUT = 16 /* it had no room, or it was at the battle place before */, FLEET_STATE_LEFT_OUT = 8388608
};
enum { MOST_TOKENS = 255 };

/* What choose_battle_sides knows while it works. */
struct Sides {
  uint32_t first;          /* the first fleet of the ring of fleets at this place */
  uint16_t enemies_at;     /* near pointer: for each player a bit for every player that will be attacked */
  uint16_t present;        /* a bit for each player with a fleet or a starbase here; later only for those that take part */
  uint16_t fighting;       /* a bit for each player that attacks, is attacked, or helps a friend */
  uint16_t starbase_owner; /* or OWNER_NONE */
};
/* The local of the original that holds the player it looks at. It is read once before it is set (see choose_battle_sides), so it has its place in the frame. */
enum { SIDES_FRAME = 108, LAST_PLAYER_AT = -12 };
static void set_last_player(uint16_t player) { BP_LOCAL(uint16_t, LAST_PLAYER_AT) = player; }

static uint16_ua *enemies_of(const struct Sides *sides, uint16_t player) { return &NEAR_AT(uint16_ua, (uint16_t)(sides->enemies_at + player * sizeof(uint16_t))); }
static uint32_t next_fleet(uint32_t fleet_at) { return FAR_AT(struct Fleet, fleet_at)->next; }
/* The tokens that a fleet becomes: one for each design. */
static uint16_t count_tokens(const struct Fleet *fleet)
{
  uint16_t count = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) count += fleet->ship_count[slot] != 0;
  return count;
}

/* The players that `player` attacks because of how they are regarded. */
static uint16_t enemies_by_relation(uint16_t player, uint16_t who)
{
  uint16_t enemies = 0;
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++) {
    uint8_t relation = player_row(player)->relations[other];
    if (other == player) continue;
    if (relation == RELATION_ENEMY || (relation == RELATION_NEUTRAL && who == ATTACK_ENEMIES_AND_NEUTRALS)) enemies |= player_bit(other);
  }
  return enemies;
}
/* A plan of `player` attacks `who`. The enemies that do not depend on relations are written for the player `noted_for`. */
static void add_enemies(const struct Sides *sides, uint16_t player, uint16_t who, uint16_t noted_for)
{
  if (who == ATTACK_ENEMIES || who == ATTACK_ENEMIES_AND_NEUTRALS) *enemies_of(sides, player) |= enemies_by_relation(player, who);
  else if (who == ATTACK_EVERYONE) *enemies_of(sides, noted_for) = (uint16_t)~player_bit(player);
  else *enemies_of(sides, noted_for) |= player_bit((uint16_t)(who - ATTACK_ONE));
}

/* The planet below the fleets: its starbase fights by the first battle plan of its owner; without one the owner looks on. */
static void look_at_planet(struct Sides *sides, uint16_t planet_id, uint16_t onlookers_at)
{
  const struct Planet *planet = FAR_AT(struct Planet, CALL(planet_by_id, planet_id));
  uint16_t owner = planet->owner;
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) {
    if (owner != OWNER_NONE) NEAR_AT(uint16_ua, onlookers_at) |= player_bit(owner);
    return;
  }
  sides->starbase_owner = owner;
  sides->present = player_bit(owner);
  uint16_t who = plan_of(owner, 0)->attack_who & PLAN_WHO_MASK;
  uint16_t design = (uint16_t)((planet->starbase_low & PLANET_STARBASE_DESIGN_MASK) * sizeof(struct ShipDesign));
  if (CALL16(design_has_weapons, ARG32(further(table_of(DS_SB_DESIGNS, owner), design))) == 0 || who == ATTACK_NOBODY) return;
  add_enemies(sides, owner, who, BP_LOCAL(uint16_t, LAST_PLAYER_AT));
}
/* One of the fleets; the result is whether it wants to attack somebody. */
static bool look_at_fleet(struct Sides *sides, uint32_t fleet_at)
{
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) return false;
  uint16_t owner = fleet->owner;
  sides->present |= player_bit(owner);
  const struct BattlePlan *plan = plan_of(owner_in_id(fleet), fleet->battle_plan);
  bool attacks = (plan->targets & PLAN_PRIMARY_MASK) != 0 && (plan->attack_who & PLAN_WHO_MASK) != ATTACK_NOBODY && CALL16(can_fleet_fight, ARG32(fleet_at)) != 0;
  if (attacks) {
    uint16_t who = plan->attack_who & PLAN_WHO_MASK;
    if (who == ATTACK_ENEMIES || who == ATTACK_ENEMIES_AND_NEUTRALS) set_last_player(owner);
    add_enemies(sides, owner, who, owner);
  }
  fleet->flags |= FLEET_CHECKED_FOR_BATTLE | FLEET_FIGHTS;
  return attacks;
}

/* Who is attacked by one of the players here fights, and so does who attacks one that fights; an attack makes both enemies. */
static void find_fighting_players(struct Sides *sides)
{
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) sides->fighting |= sides->present & *enemies_of(sides, player);
  if (sides->fighting == 0) return;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    uint16_ua *enemies = enemies_of(sides, player);
    if ((*enemies & sides->fighting) != 0) sides->fighting |= player_bit(player);
    if ((sides->fighting & player_bit(player)) == 0) continue;
    set_last_player(0);
    for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++)
      if ((*enemies_of(sides, other) & player_bit(player)) != 0) *enemies |= player_bit(other);
  }
}
/* The enemies of the friends of `player` that fight, or none when one of these friends is an enemy of another one. */
static uint16_t enemies_of_friends(const struct Sides *sides, uint16_t player)
{
  uint16_t enemies = 0;
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++) {
    if (other == player || player_row(player)->relations[other] != RELATION_FRIEND || (sides->fighting & player_bit(other)) == 0) continue;
    if ((enemies & player_bit(other)) != 0) return 0;
    enemies |= *enemies_of(sides, other);
  }
  return enemies;
}
/* Who has a fleet here but no reason to fight helps his friends or stays out. That is repeated until nobody is left who has not decided. */
static void find_helpers(struct Sides *sides)
{
  bool changed;
  do {
    changed = false;
    uint32_t at = sides->first;
    do {
      uint16_t player = FAR_AT(struct Fleet, at)->owner, bit = player_bit(player);
      if ((sides->present & bit) != 0 && (sides->fighting & bit) == 0) {
        *enemies_of(sides, player) = enemies_of_friends(sides, player);
        set_last_player(player);
        if (*enemies_of(sides, player) != 0) sides->fighting |= bit;
        else sides->present &= (uint16_t)~bit;
        changed = true;
      }
      at = next_fleet(at);
    } while (at != sides->first);
  } while (changed);
}

/* The fleets of the players that stay out do not fight. The result is the number of tokens in the battle. */
static uint16_t dismiss_onlookers(const struct Sides *sides, uint16_t onlookers_at)
{
  uint16_t tokens = sides->starbase_owner != OWNER_NONE && (sides->present & player_bit(sides->starbase_owner)) != 0;
  uint32_t at = sides->first;
  do {
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    set_last_player(fleet->owner);
    if ((sides->present & player_bit(fleet->owner)) != 0) {
      tokens = (uint16_t)(tokens + count_tokens(fleet));
    } else {
      NEAR_AT(uint16_ua, onlookers_at) |= player_bit(fleet->owner);
      fleet->flags &= (uint8_t)~FLEET_FIGHTS;
    }
    at = fleet->next;
  } while (at != sides->first);
  return tokens;
}
/* There are more tokens than a battle can have: each player gets the same share of them, and then the fleets without room get what is left. */
static void limit_tokens(const struct Sides *sides, uint16_t side_count)
{
  uint8_t used[MAX_PLAYERS] = {0};
  uint16_t share = (uint16_t)idiv16(MOST_TOKENS, (int16_t)side_count);
  uint16_t total = sides->starbase_owner != OWNER_NONE && (sides->present & player_bit(sides->starbase_owner)) != 0;
  uint32_t at = sides->first;
  do {
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((fleet->flags & FLEET_FIGHTS) != 0) {
      uint16_t tokens = count_tokens(fleet);
      set_last_player(fleet->owner);
      if (used[fleet->owner] + tokens > share) {
        fleet->flags = (uint8_t)((fleet->flags & ~FLEET_FIGHTS) | FLEET_LEFT_OUT);
        fleet->state_flags |= FLEET_STATE_LEFT_OUT;
      } else {
        used[fleet->owner] = (uint8_t)(used[fleet->owner] + tokens);
        total = (uint16_t)(total + tokens);
      }
    }
    at = fleet->next;
  } while (at != sides->first);
  if (total >= MOST_TOKENS) return;
  do {
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((fleet->state_flags & FLEET_STATE_LEFT_OUT) != 0) {
      uint16_t tokens = count_tokens(fleet);
      set_last_player(fleet->owner);
      if (total + tokens <= MOST_TOKENS) {
        fleet->flags = (uint8_t)((fleet->flags & ~FLEET_LEFT_OUT) | FLEET_FIGHTS);
        fleet->state_flags &= ~(uint32_t)FLEET_STATE_LEFT_OUT;
        total = (uint16_t)(total + tokens);
      }
    }
    at = fleet->next;
  } while (at != sides->first);
}
static uint16_t count_players(uint16_t players)
{
  uint16_t count = 0;
  for (; players != 0; players >>= 1) count += players & 1;
  return count;
}

/* choose_battle_sides: find out whether the fleets at one place fight, and who against whom.
 * Tag: 30:0x1ae2 FUN_10e8_1ae2, FAR CDECL (fleet: far pointer to the first fleet of a ring; near pointers to the enemies of each of the 16 players, to the
 * players that take part and to those that look on); AX = the number of players that fight, 0 = no battle.
 * Bug of the original, kept: when the first plan of the owner of a starbase attacks everyone or a single player, these enemies are noted for the
 * player whose number is in a local that is not set yet, which is mostly what the search at the place before has left there.
 * The original also adds up the ships of each player that have a hull for war, and never uses the sums; that is left out. */
DECOMP(30, 0x1ae2, choose_battle_sides, FAR_CDECL)
uint16_t choose_battle_sides(uint32_t fleet_at, uint16_t enemies_at, uint16_t players_at, uint16_t onlookers_at)
{
  FRAME_ENTER_REGS(SIDES_FRAME, 2);
  struct Sides sides = {.first = fleet_at, .enemies_at = enemies_at, .starbase_owner = OWNER_NONE};
  uint16_t side_count = 0, planet = FAR_AT(struct Fleet, fleet_at)->planet_id;
  bool attack = false;
  g_battle_left_out_players = 0;
  NEAR_AT(uint16_ua, onlookers_at) = 0;
  memset(LINN(enemies_at), 0, MAX_PLAYERS * sizeof(uint16_t));
  if (planet != FLEET_IN_DEEP_SPACE) look_at_planet(&sides, planet, onlookers_at);
  uint32_t at = fleet_at;
  do {
    if (look_at_fleet(&sides, at)) attack = true;
    at = next_fleet(at);
  } while (at != fleet_at);
  if (attack) find_fighting_players(&sides);
  if (sides.fighting != 0) {
    find_helpers(&sides);
    uint16_t tokens = dismiss_onlookers(&sides, onlookers_at);
    side_count = count_players(sides.fighting);
    if (tokens > MOST_TOKENS) limit_tokens(&sides, side_count);
    NEAR_AT(uint16_ua, players_at) = sides.present;
  }
  FRAME_LEAVE();
  return side_count;
}

/* ---- What a token can do -------------------------------------------------------------------------------------------------------------------------- */

/* A part of a design goes into the query at `query_at` in the frame; the result is its record. */
static const struct BattlePartRecord *part_record(int16_t query_at)
{
  CALL(check_item_usable, bp_near(query_at));
  return FAR_AT(struct BattlePartRecord, BP_LOCAL(struct PartQuery, query_at).record);
}

/* The parts of a design that make it faster in a battle. */
struct Movers { uint16_t engine, engine_count; int16_t bonus; };
static struct Movers find_movers(const struct ShipDesign *design)
{
  enum { ENIGMA_PULSAR = 8 };
  struct Movers movers = {0xffff, 0, 0};
  int16_t halves = 0;
  for (uint16_t n = 0; n < design->slot_count; n++) {
    const struct DesignSlot *slot = &design->slots[n];
    if (slot->count == 0) continue;
    if (slot->category == CATEGORY_ENGINE) {
      movers.engine = slot->item;
      movers.engine_count = slot->count;
      if (slot->item == ENIGMA_PULSAR) halves = (int16_t)(halves + slot->count);
    } else if (slot->category == CATEGORY_MINING_ROBOT && slot->item == ALIEN_MINER) {
      halves = (int16_t)(halves + slot->count);
    } else if ((slot->category == CATEGORY_ELECTRICAL && slot->item == MULTI_FUNCTION_POD) || (slot->category == CATEGORY_MECHANICAL && slot->item == MANEUVERING_JET)) {
      movers.bonus = (int16_t)(movers.bonus + slot->count);
    } else if (slot->category == CATEGORY_MECHANICAL && slot->item == OVERTHRUSTER) {
      movers.bonus = (int16_t)(movers.bonus + 2 * slot->count);
    }
  }
  movers.bonus = (int16_t)(movers.bonus + (halves + 1) / 2);
  return movers;
}
/* The fastest warp at which an engine does not need more than 120 percent of the fuel; some engines are made for warp 10. */
static int16_t battle_warp(uint16_t engine)
{
  enum { FASTEST = 10, INTERSPACE_10 = 7, ENIGMA_PULSAR = 8, TRANS_STAR_10 = 9, MIZER_SCOOP = 14, GALAXY_SCOOP = 15, MOST_FUEL = 120 };
  const struct BattlePartRecord *record = FAR_AT(struct BattlePartRecord, CALL(kind1_record, engine));
  if (engine == INTERSPACE_10 || engine == ENIGMA_PULSAR || engine == TRANS_STAR_10 || engine == MIZER_SCOOP || engine == GALAXY_SCOOP) return FASTEST;
  int16_t warp = FASTEST - 1;
  while (warp > 0 && record->fuel_use[warp] > MOST_FUEL) warp--;
  return warp;
}
/* The share of the cargo of a fleet that a ship of a design carries, in kT. */
static uint16_t cargo_of_ship(uint32_t fleet_at, uint16_t capacity)
{
  int32_t total = (int32_t)CALL(fleet_capacity, ARG32(fleet_at), HOLDS_CARGO);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint32_t cargo = 0;
  for (uint16_t kind = 0; kind < MINERALS_AND_COLONISTS; kind++) cargo += fleet->cargo[kind];
  return (uint16_t)idiv32(mul32((int32_t)cargo, capacity), total);
}

/* battle_speed: the speed of a design in a battle, from 0 to 8, in quarters of a square above a half.
 * Tag: 30:0x216e FUN_10e8_216e, FAR CDECL (fleet: far pointer or 0, design slot, token: far pointer or 0, whether the fleet has thrown its cargo away,
 * design: far pointer, 0 = the design in the slot of the owner of the fleet); AX = the speed.
 * With a fleet its cargo, its race and the token count: the token gets the mass of the ship and a random number that decides between equals. A ship with
 * a hold is one step slower when the fleet has thrown its cargo away. */
DECOMP(30, 0x216e, battle_speed, FAR_CDECL)
uint16_t battle_speed(uint32_t fleet_at, uint16_t slot, uint32_t token_at, uint16_t dumped, uint32_t design_at)
{
  enum { FRAME = 16, SLOWEST_WARP = 4, WAR_MONGER_BONUS = 2, LUCK = 15, MASS_STEP = 70, FASTEST = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (design_at == 0) design_at = ship_design_of(FAR_AT(struct Fleet, fleet_at)->owner, slot);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  struct Movers movers = find_movers(design);
  int16_t speed = 0;
  if (movers.engine_count != 0) {
    uint16_t mass = design->mass;
    speed = (int16_t)(battle_warp(movers.engine) + movers.bonus - SLOWEST_WARP);
    if (fleet_at != 0) {
      uint16_t owner = FAR_AT(struct Fleet, fleet_at)->owner;
      if (CALL16(race_attribute, DS_PLAYERS + owner * sizeof(struct Player), RACE_ATTR_PRIMARY_TRAIT) == PRIMARY_TRAIT_WAR_MONGER) speed += WAR_MONGER_BONUS;
      uint16_t capacity = CALL16(design_capacity, ARG32(design_at), HOLDS_CARGO);
      if (capacity != 0) {
        mass = (uint16_t)(mass + cargo_of_ship(fleet_at, capacity));
        if (dumped != 0) speed--;
      }
      struct BattleToken *token = FAR_AT(struct BattleToken, token_at);
      token->flags = (uint16_t)((token->flags & ~BATTLE_TOKEN_LUCK_MASK) | roll(LUCK) << BATTLE_TOKEN_LUCK_SHIFT);
    }
    if (token_at != 0) FAR_AT(struct BattleToken, token_at)->mass = mass;
    speed = (int16_t)(speed - idiv16(mass / MASS_STEP, design->slots[0].count));
    if (speed > FASTEST) speed = FASTEST;
    if (speed < 0) speed = 0;
  }
  FRAME_LEAVE();
  return (uint16_t)speed;
}

/* token_design: the design of the ships or the starbase of a token.
 * Tag: 30:0x23c2 FUN_10e8_23c2, FAR CDECL (token: far pointer); DX:AX = far pointer to the design. */
DECOMP(30, 0x23c2, token_design, FAR_CDECL)
uint32_t token_design(uint32_t token_at)
{
  const struct BattleToken *token = FAR_AT(struct BattleToken, token_at);
  if (token->design_slot < STARBASE_DESIGN_BASE) return ship_design_of(token->owner, token->design_slot);
  return further(table_of(DS_SB_DESIGNS, token->owner), (uint16_t)((token->design_slot - STARBASE_DESIGN_BASE) * sizeof(struct ShipDesign)));
}

/* is_token_ahead: whether a token goes before another one when they are sorted by the battle rating of the design, and then by the speed. No code calls it.
 * Tag: 30:0x2408 FUN_10e8_2408, FAR CDECL (token, other token: far pointers); AX = 0 or 1.
 * A design with a lower rating is ahead only when the ratings differ in the thousands (of 4096). */
DECOMP(30, 0x2408, is_token_ahead, FAR_CDECL)
uint16_t is_token_ahead(uint32_t token_at, uint32_t other_at)
{
  enum { THOUSANDS = 2147479552, ALMOST_EQUAL = 2147483392 };
  enum { FRAME = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t rating = FAR_AT(struct ShipDesign, CALL(token_design, ARG32(token_at)))->rating;
  uint32_t other_rating = FAR_AT(struct ShipDesign, CALL(token_design, ARG32(other_at)))->rating;
  uint16_t speed = FAR_AT(struct BattleToken, token_at)->speed & TOKEN_LOW_NIBBLE, other_speed = FAR_AT(struct BattleToken, other_at)->speed & TOKEN_LOW_NIBBLE;
  bool ahead = false;
  if ((int32_t)other_rating <= (int32_t)rating)
    ahead = (other_rating & THOUSANDS) < (rating & THOUSANDS) || (((other_rating ^ rating) & ALMOST_EQUAL) == 0 && other_speed <= speed);
  FRAME_LEAVE();
  return ahead;
}

/* fight_all_battles: look at every place with more than one fleet, or with a fleet and a planet, and fight the battles there; then the fleets attack
 * the planets without a starbase.
 * Tag: 30:0x24aa FUN_10e8_24aa, FAR CDECL (a word that nothing uses); no result. */
DECOMP(30, 0x24aa, fight_all_battles, FAR_CDECL)
void fight_all_battles(uint16_t unused)
{
  enum { FRAME = 42, ENEMIES_AT = -42, PLAYERS_AT = -10, ONLOOKERS_AT = -8, TABLES_HEAP = 6, BATTLES_HEAP = 11, TOKENS_SIZE = 7424, SPARE_SIZE = 512,
         END_OF_SEGMENT = 0xffff };
  FRAME_ENTER_REGS(FRAME, 2);
  CALL(link_fleets_at_same_place, unused);
  g_battle_tokens = CALL(heap_alloc, TOKENS_SIZE, TABLES_HEAP);
  g_battle_spare_block = CALL(heap_alloc, SPARE_SIZE, TABLES_HEAP);
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t at = fleet_table_entry((uint16_t)n);
    if (at == 0) break;
    struct Fleet *fleet = FAR_AT(struct Fleet, at);
    fleet->flags &= (uint8_t)~FLEET_LEFT_OUT;
    if ((fleet->flags & (FLEET_CHECKED_FOR_BATTLE | FLEET_FLAG_EMPTY)) != 0 || fleet->next == 0) continue;
    uint16_t sides = CALL16(choose_battle_sides, ARG32(at), bp_near(ENEMIES_AT), bp_near(PLAYERS_AT), bp_near(ONLOOKERS_AT));
    if (sides != 0) CALL(fight_battle, ARG32(at), sides, bp_near(ENEMIES_AT), BP_LOCAL(uint16_t, PLAYERS_AT), BP_LOCAL(uint16_t, ONLOOKERS_AT));
  }
  CALL(heap_free, ARG32(g_battle_spare_block), TABLES_HEAP);
  CALL(heap_free, ARG32(g_battle_tokens), TABLES_HEAP);
  g_battle_spare_block = 0;
  g_battle_tokens = 0;
  if (g_battles_of_turn != 0) {
    *FAR_AT(uint16_ua, g_battles_of_turn) = END_OF_SEGMENT;
    CALL(heap_free, ARG32(g_battles_of_turn), BATTLES_HEAP);
    g_battles_of_turn = 0;
  }
  if (g_battles_end != 0) *FAR_AT(uint16_ua, g_battles_end) = END_OF_SEGMENT;
  CALL(bomb_planets);
  FRAME_LEAVE();
}

/* restore_token_shields: the shields of a token that are not down get a tenth of their strength back.
 * Tag: 30:0x25ce FUN_10e8_25ce, FAR CDECL (token: far pointer); no result. */
DECOMP(30, 0x25ce, restore_token_shields, FAR_CDECL)
void restore_token_shields(uint32_t token_at)
{
  enum { FRAME = 8, PART = 10 };
  FRAME_ENTER_REGS(FRAME, 1);
  struct BattleToken *token = FAR_AT(struct BattleToken, token_at);
  uint32_t design = CALL(token_design, ARG32(token_at));
  int32_t full = (int32_t)CALL(design_shield_strength_maybe, ARG32(design), token->owner);
  if (token->shields != 0) {
    int32_t shields = add32(idiv32(full, PART), token->shields);
    token->shields = (uint16_t)(shields > full ? full : shields);
  }
  FRAME_LEAVE();
}

/* What `count` parts add to an accuracy in percent: each takes away a part of what is missing. */
static int16_t better_accuracy(int16_t accuracy, int16_t percent, uint16_t count)
{
  for (; count > 0; count--) accuracy = (int16_t)(accuracy + idiv16((int16_t)((PERCENT - accuracy) * percent), PERCENT));
  return accuracy;
}

/* design_initiative: the initiative of a design, from its hull and its battle computers, and how much they better the aim of its torpedoes.
 * Tag: 30:0x2636 FUN_10e8_2636, FAR CDECL (design: far pointer, accuracy: near pointer or 0); AX = the initiative, at most 63. */
DECOMP(30, 0x2636, design_initiative, FAR_CDECL)
uint16_t design_initiative(uint32_t design_at, uint16_t accuracy_at)
{
  enum { FRAME = 24, QUERY_AT = -24, HULL_INITIATIVE_MASK = 63, MUNITION_ACCURACY = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  int16_t initiative = FAR_AT(struct HullRecord, CALL(kind4000_400_record, design->hull))->traits & HULL_INITIATIVE_MASK;
  int16_t accuracy = 0;
  for (uint16_t n = 0; n < design->slot_count; n++) {
    struct DesignSlot slot = design->slots[n];
    BP_LOCAL(struct PartQuery, QUERY_AT).part = slot;
    if (slot.count == 0) continue;
    if ((slot.category & CATEGORY_ELECTRICAL) != 0) {
      if (slot.item < FIRST_COMPUTER || slot.item > LAST_COMPUTER) continue;
      uint16_t percent = part_record(QUERY_AT)->value;
      initiative = (int16_t)(initiative + (slot.item - FIRST_COMPUTER + 1) * slot.count);
      accuracy = better_accuracy(accuracy, (int16_t)percent, slot.count);
    } else if ((slot.category & CATEGORY_BEAM) != 0 && slot.item == MULTI_CONTAINED_MUNITION) {
      accuracy = better_accuracy(accuracy, MUNITION_ACCURACY, slot.count);
    }
  }
  if (accuracy_at != 0) NEAR_AT(int16_ua, accuracy_at) = accuracy;
  if (initiative > MOST_INITIATIVE) initiative = MOST_INITIATIVE;
  FRAME_LEAVE();
  return (uint16_t)initiative;
}

/* set_token_initiative: put the initiative of a token and the accuracy of its battle computers into it.
 * Tag: 30:0x2770 FUN_10e8_2770, FAR CDECL (token: far pointer); no result. */
DECOMP(30, 0x2770, set_token_initiative, FAR_CDECL)
void set_token_initiative(uint32_t token_at)
{
  enum { FRAME = 10, ACCURACY_AT = -6 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct BattleToken *token = FAR_AT(struct BattleToken, token_at);
  uint32_t design = CALL(token_design, ARG32(token_at));
  g_current_player = token->owner;
  token->initiative = (uint8_t)CALL16(design_initiative, ARG32(design), bp_near(ACCURACY_AT));
  g_current_player = NO_PLAYER;
  token->computer_accuracy = (uint8_t)BP_LOCAL(uint16_t, ACCURACY_AT);
  FRAME_LEAVE();
}

/* What set_token_weapons collects from the parts of a design. */
struct Armament {
  int32_t torpedoes_passed; /* of 10000 enemy torpedoes, after the jammers */
  int32_t beam_power;       /* in tenths of a percent */
  int32_t damage_taken;     /* the part of a beam that the deflectors let through, in tenths of a percent */
  int16_t shortest_range, longest_range, first_initiative, last_initiative; /* of the weapons, NO_WEAPON = there are none */
};
enum { ALL_TORPEDOES = 10000, WHOLE_BEAM = 1000, WEAPONS_FRAME = 64, WEAPON_QUERY_AT = -52 };

/* The same for the owner of a token. */
static const struct BattlePartRecord *part_record_of(const struct BattleToken *token, int16_t query_at)
{
  g_current_player = token->owner;
  const struct BattlePartRecord *record = part_record(query_at);
  g_current_player = NO_PLAYER;
  return record;
}
/* An amount after `count` parts that each leave `percent` of it. */
static int32_t repeated_percent(int32_t amount, int32_t percent, uint8_t count)
{
  for (; count > 0; count--) amount = idiv32(mul32(amount, percent), PERCENT);
  return amount;
}
/* The torpedoes in percent that get past one part. */
static int16_t passed_by_part(const struct BattleToken *token, struct DesignSlot slot)
{
  enum { PAST_SHELL = 95, PAST_ARMOR = 80, PAST_MINER = 70, PAST_POD = 90 };
  if (slot.category == CATEGORY_SHIELD && slot.item == LANGSTON_SHELL) return PAST_SHELL;
  if (slot.category == CATEGORY_ARMOR && slot.item == MEGA_POLY_SHELL) return PAST_ARMOR;
  if (slot.category == CATEGORY_MINING_ROBOT && slot.item == ALIEN_MINER) return PAST_MINER;
  if (slot.category != CATEGORY_ELECTRICAL) return PERCENT;
  if (slot.item == MULTI_FUNCTION_POD) return PAST_POD;
  if (slot.item >= FIRST_JAMMER && slot.item <= LAST_JAMMER) return (int16_t)(PERCENT - part_record_of(token, WEAPON_QUERY_AT)->value);
  return PERCENT;
}
/* A slot with weapons: their initiative is marked in the table of all tokens, and a starbase shoots one square farther. */
static void add_weapon(struct Armament *arms, struct BattleToken *token, bool torpedoes, uint16_t initiatives_at)
{
  const struct BattlePartRecord *weapon = part_record_of(token, WEAPON_QUERY_AT);
  int16_t initiative = (int16_t)(weapon->initiative + token->initiative), range = (int16_t)weapon->value;
  if (initiative > MOST_INITIATIVE) initiative = MOST_INITIATIVE;
  if (torpedoes) token->flags |= BATTLE_TOKEN_HAS_TORPEDOES;
  if (range == NO_WEAPON) return;
  if (token->kind == BATTLE_TOKEN_STARBASE) range++;
  if (arms->shortest_range < 0 || arms->shortest_range > range) arms->shortest_range = range;
  if (arms->longest_range < range) arms->longest_range = range;
  NEAR_AT(uint8_t, (uint16_t)(initiatives_at + initiative)) = 1;
  if (arms->first_initiative == NO_WEAPON || arms->first_initiative > initiative) arms->first_initiative = initiative;
  if (arms->last_initiative < initiative) arms->last_initiative = initiative;
}
/* A slot with something else that matters in a battle. */
static void add_device(struct Armament *arms, struct BattleToken *token, struct DesignSlot slot, uint16_t dampener_at)
{
  if (slot.category == CATEGORY_MECHANICAL && slot.item == BEAM_DEFLECTOR)
    arms->damage_taken = repeated_percent(arms->damage_taken, PERCENT - (int16_t)part_record_of(token, WEAPON_QUERY_AT)->value, slot.count);
  if (slot.category != CATEGORY_ELECTRICAL) return;
  if (slot.item == FIRST_CAPACITOR || slot.item == LAST_CAPACITOR)
    arms->beam_power = repeated_percent(arms->beam_power, PERCENT + (int16_t)part_record_of(token, WEAPON_QUERY_AT)->value, slot.count);
  else if (slot.item == ENERGY_DAMPENER) NEAR_AT(uint16_ua, dampener_at) = 1;
  else if (slot.item == TACHYON_DETECTOR) token->flags |= BATTLE_TOKEN_HAS_TACHYON;
}
/* The percent of the torpedoes that miss; the jammers of a starbase lose a quarter of it. */
static uint8_t jamming_of(int32_t torpedoes_passed, bool starbase)
{
  enum { MOST = 95, ROUND = 50, QUARTER_SHIFT = 2 };
  uint8_t jamming = 0;
  if (torpedoes_passed != ALL_TORPEDOES) jamming = (uint8_t)(PERCENT + idiv32(-ROUND - torpedoes_passed, PERCENT));
  if (jamming > MOST) jamming = MOST;
  return starbase ? (uint8_t)(jamming - (jamming >> QUARTER_SHIFT)) : jamming;
}

/* set_token_weapons: put into a token what the parts of its design do in a battle: weapons, jammers, capacitors, deflectors and shields.
 * Tag: 30:0x27c4 FUN_10e8_27c4, FAR CDECL (token: far pointer, dampener: near pointer to a word that becomes 1 when there is an energy dampener,
 * initiatives: near pointer to a byte for each initiative that becomes 1 when a weapon has it); no result.
 * The byte for the power of the beams is not written when there are no capacitors. */
DECOMP(30, 0x27c4, set_token_weapons, FAR_CDECL)
void set_token_weapons(uint32_t token_at, uint16_t dampener_at, uint16_t initiatives_at)
{
  enum { MOST_BEAM_POWER = 2550, TENTHS = 10, MOST_SHIELDS = 0xffff,
         MATTERS = CATEGORY_SCANNER | CATEGORY_SHIELD | CATEGORY_ARMOR | CATEGORY_WEAPON | CATEGORY_MINING_ROBOT | CATEGORY_ELECTRICAL | CATEGORY_MECHANICAL };
  struct Armament arms = {ALL_TORPEDOES, WHOLE_BEAM, WHOLE_BEAM, NO_WEAPON, NO_WEAPON, NO_WEAPON, NO_WEAPON};
  FRAME_ENTER_REGS(WEAPONS_FRAME, 2);
  struct BattleToken *token = FAR_AT(struct BattleToken, token_at);
  uint32_t design_at = CALL(token_design, ARG32(token_at));
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  uint32_t shields = CALL(design_shield_strength_maybe, ARG32(design_at), token->owner);
  for (uint16_t n = 0; n < design->slot_count; n++) {
    struct DesignSlot slot = design->slots[n];
    if ((slot.category & MATTERS) == 0 || slot.count == 0) continue;
    BP_LOCAL(struct PartQuery, WEAPON_QUERY_AT).part = slot;
    if ((slot.category & CATEGORY_WEAPON) != 0) add_weapon(&arms, token, slot.category == CATEGORY_TORPEDO, initiatives_at);
    else add_device(&arms, token, slot, dampener_at);
    int16_t passed = passed_by_part(token, slot);
    if (passed < PERCENT) arms.torpedoes_passed = repeated_percent(arms.torpedoes_passed, passed, slot.count);
  }
  token->jamming = jamming_of(arms.torpedoes_passed, token->kind == BATTLE_TOKEN_STARBASE);
  if (arms.beam_power != WHOLE_BEAM) token->beam_power = (uint8_t)idiv32(arms.beam_power > MOST_BEAM_POWER ? MOST_BEAM_POWER : arms.beam_power, TENTHS);
  token->beam_damage_taken = (uint8_t)idiv32(arms.damage_taken, TENTHS);
  token->weapon_ranges = (uint8_t)((uint16_t)arms.shortest_range << TOKEN_HIGH_SHIFT | (arms.longest_range & TOKEN_LOW_NIBBLE));
  token->first_initiative = (uint8_t)arms.first_initiative;
  token->last_initiative = (uint8_t)arms.last_initiative;
  token->shields = shields >> 16 != 0 ? MOST_SHIELDS : (uint16_t)shields;
  FRAME_LEAVE();
}

/* shuffle_tokens: put the tokens of the battle in a random order.
 * Tag: 30:0x2c14 FUN_10e8_2c14, FAR CDECL (no arguments); no result. */
DECOMP(30, 0x2c14, shuffle_tokens, FAR_CDECL)
void shuffle_tokens(void)
{
  enum { FRAME = 36 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    int16_t other = (int16_t)(roll((uint16_t)(g_battle_token_count - n)) + n);
    if (other == n) continue;
    struct BattleToken *here = FAR_AT(struct BattleToken, further(g_battle_tokens, (uint16_t)(n * (int16_t)sizeof *here)));
    struct BattleToken *there = FAR_AT(struct BattleToken, further(g_battle_tokens, (uint16_t)(other * (int16_t)sizeof *there)));
    struct BattleToken moved = *there;
    *there = *here;
    *here = moved;
  }
  FRAME_LEAVE();
}

/* ---- The board ------------------------------------------------------------------------------------------------------------------------------------- */

enum { BOARD_LAST = 9 /* the board has 10 rows and columns */, NO_SQUARE = 255 };
/* BattleToken.damage: the percent of the ships that are damaged, and above it how much, in 500ths of the strength of a ship. */
enum { DAMAGE_PERCENT_MASK = FLEET_DAMAGE_PCT_MASK, DAMAGE_SHIFT = FLEET_DAMAGE_SHIFT, WHOLE_SHIP = 500 };
/* BattlePlan.tactic, as a token has it. */
enum { TACTIC_DISENGAGE = 0, TACTIC_DISENGAGE_IF_CHALLENGED = 1, TACTIC_LEAST_DAMAGE_TO_SELF = 2, TACTIC_NET_DAMAGE = 3, TACTIC_DAMAGE_RATIO = 4, TACTIC_MOST_DAMAGE = 5 };
enum { STRONG_BEAM = 200 /* drawn in blue */, FALLOFF = 10 /* a beam loses a tenth of its power on its way to the end of its range */ };

static struct BattleToken *token_of(uint32_t token_at) { return FAR_AT(struct BattleToken, token_at); }
static uint32_t token_number(int16_t n) { return further(g_battle_tokens, (uint16_t)(n * (int16_t)sizeof(struct BattleToken))); }
static uint16_t race_of(uint16_t player) { return (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)); }
static uint16_t square_x(uint8_t square) { return square & 15; }
static uint16_t square_y(uint8_t square) { return square >> 4; }
static uint8_t square_of(int16_t x, int16_t y) { return (uint8_t)(y << 4 | (x & 15)); }
static int16_t distance_of(uint8_t square, uint8_t other) { return CALLS(square_distance, square, other); }
static uint16_t tactic_of(const struct BattleToken *token) { return token->tactic_and_role & TOKEN_TACTIC_MASK; }
static uint16_t main_targets(const struct BattleToken *token) { return token->targets & PLAN_PRIMARY_MASK; }
static uint16_t other_targets(const struct BattleToken *token) { return token->targets >> PLAN_SECONDARY_SHIFT; }
static uint16_t longest_range(const struct BattleToken *token) { return token->weapon_ranges & TOKEN_LOW_NIBBLE; }
static uint16_t steps_left(const struct BattleToken *token) { return token->flags >> BATTLE_TOKEN_STEPS_SHIFT; }
/* A token of one of the players in `enemies` that is still in the battle. */
static bool is_enemy(const struct BattleToken *token, const struct BattleToken *other, uint16_t enemies)
{
  return (other->flags & BATTLE_TOKEN_ALIVE) != 0 && other->owner != token->owner && (enemies & player_bit(other->owner)) != 0;
}
static int32_t for_all_ships(const struct BattleToken *token, int32_t amount) { return mul32(token->ship_count, amount); }
/* What the damaged ships of a token lack of their strength, as a negative number. */
static int32_t lacking_strength(const struct BattleToken *token, int32_t strength)
{
  enum { TENTH = 10 };
  int32_t lacking = idiv32(mul32(token->damage >> DAMAGE_SHIFT, strength), -TENTH);
  lacking = idiv32(mul32(lacking, token->damage & DAMAGE_PERCENT_MASK), TENTH);
  return idiv32(for_all_ships(token, lacking), WHOLE_SHIP);
}

/* ---- The tokens of a battle ------------------------------------------------------------------------------------------------------------------------ */

/* What create_battle_tokens knows of the battle. */
struct Muster {
  uint8_t place[MAX_PLAYERS]; /* of the players that take part: the how-manieth it is */
  uint16_t first_square;      /* offset of the squares on which so many players begin, in the code segment */
  uint16_t initiatives_at;
};
enum { MUSTER_FRAME = 56, DAMPENER_AT = -20, START_SQUARES = 774 /* 30:0x0306: a byte for one player, then two for two, ... */ };

static uint8_t start_square(const struct Muster *muster, uint16_t player)
{
  return *FAR_AT(const uint8_t, MK_FP(SEG_SEL(30), (uint16_t)(START_SQUARES + muster->first_square + muster->place[player])));
}
/* The starbase shoots at everything, starbases first, and stays where it is. The original looks at the initiative of the hull to see whether it has weapons,
 * which is never 0xff: a starbase always counts as armed. */
static void add_starbase(const struct Muster *muster, uint32_t token_at, struct Planet *planet)
{
  enum { NO_INITIATIVE = 255, BASE_TARGETS = 17, BASE_MASS = 0xffff, DAMAGE_IN_PLANET_SHIFT = 3, ALL_DAMAGED = 100, FOUGHT = 16384 };
  struct BattleToken *token = token_of(token_at);
  token->kind = BATTLE_TOKEN_STARBASE;
  planet->driver_target |= FOUGHT;
  token->square = start_square(muster, planet->owner);
  token->object_id = planet->id;
  token->owner = (uint8_t)planet->owner;
  token->ship_count = 1;
  token->design_slot = (uint8_t)((planet->starbase_low & PLANET_STARBASE_DESIGN_MASK) + STARBASE_DESIGN_BASE);
  CALL(set_token_initiative, ARG32(token_at));
  CALL(set_token_weapons, ARG32(token_at), bp_near(DAMPENER_AT), muster->initiatives_at);
  token->tactic_and_role = (uint8_t)((token->initiative == NO_INITIATIVE ? ROLE_UNARMED : ROLE_ARMED) << TOKEN_ROLE_SHIFT | TACTIC_MOST_DAMAGE);
  token->targets = BASE_TARGETS;
  uint16_t damage = (uint16_t)(planet->starbase_low << DAMAGE_IN_PLANET_SHIFT);
  token->damage = (uint16_t)((damage & ~DAMAGE_PERCENT_MASK) | (token->damage & DAMAGE_PERCENT_MASK));
  if (token->damage >> DAMAGE_SHIFT != 0) token->damage = (uint16_t)((token->damage & ~DAMAGE_PERCENT_MASK) | ALL_DAMAGED);
  token->speed = with_low(token->speed, 0);
  token->mass = BASE_MASS;
}
static bool brings_starbase(const struct Planet *planet, uint16_t players)
{
  return planet->owner != OWNER_NONE && (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 && (players & player_bit(planet->owner)) != 0;
}
static void add_ships(const struct Muster *muster, uint32_t token_at, uint32_t fleet_at, uint16_t slot, uint16_t dumped)
{
  enum { SHIPS = 2 };
  struct BattleToken *token = token_of(token_at);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  token->kind = SHIPS;
  token->square = start_square(muster, fleet->owner);
  token->object_id = fleet->id;
  token->owner = (uint8_t)owner_in_id(fleet);
  token->design_slot = (uint8_t)slot;
  token->ship_count = fleet->ship_count[slot];
  token->damage = fleet->damage[slot];
  CALL(set_token_initiative, ARG32(token_at));
  CALL(set_token_weapons, ARG32(token_at), bp_near(DAMPENER_AT), muster->initiatives_at);
  CALL(set_token_behavior, ARG32(token_at), ARG32(fleet_at), slot);
  token->speed = with_low(token->speed, CALL16(battle_speed, ARG32(fleet_at), slot, ARG32(token_at), dumped, 0, 0));
}
/* The fleets of the ring that fight get a token for each of their designs; the result is how many tokens there are then. */
static int16_t add_fleets(const struct Muster *muster, uint32_t first_fleet, int16_t count)
{
  enum { FOUGHT = 64 };
  uint32_t fleet_at = first_fleet;
  do {
    struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) {
    } else if ((fleet->state_flags & FLEET_STATE_LEFT_OUT) != 0) {
      g_battle_left_out_players |= player_bit(fleet->owner);
    } else if ((fleet->flags & FLEET_FIGHTS) != 0) {
      fleet->flags |= FOUGHT;
      uint16_t dumped = CALL16(dump_fleet_cargo, ARG32(fleet_at));
      for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
        if (fleet->ship_count[slot] == 0) continue;
        add_ships(muster, token_number(count++), fleet_at, slot, dumped);
        if (count > MOST_TOKENS) return count;
      }
    }
    fleet_at = fleet->next;
  } while (fleet_at != first_fleet);
  return count;
}
/* The last touches: who has no weapons has no targets, the shields of some races grow, and an energy dampener slows down all ships. */
static void finish_token(struct BattleToken *token)
{
  enum { DAMPENED = 4 };
  token->flags |= BATTLE_TOKEN_ALIVE | BATTLE_TOKEN_ROUND_BIT;
  if (token->first_initiative == (uint8_t)NO_WEAPON) token->targets = with_low(token->targets, 0);
  if (token->shields != 0 && CALL16(race_has_trait, race_of(token->owner), RACE_TRAIT_REGENERATING_SHIELDS) != 0) token->flags |= BATTLE_TOKEN_REGENERATES;
  else token->flags &= (uint16_t)~BATTLE_TOKEN_REGENERATES;
  if (BP_LOCAL(uint16_t, DAMPENER_AT) != 0 && token->kind != BATTLE_TOKEN_STARBASE) {
    uint16_t speed = token->speed & TOKEN_LOW_NIBBLE;
    token->speed = with_low(token->speed, speed > DAMPENED ? speed - DAMPENED : 0);
  }
}

/* create_battle_tokens: make the tokens of the starbase and the fleets that fight at one place, put them in a random order and write them into the recording.
 * Tag: 30:0x2cb4 FUN_10e8_2cb4, FAR CDECL (fleet: far pointer to the first one of the ring, where the squares for so many players begin in their table, players
 * that take part, near pointers: a byte for each initiative that becomes 1 when a weapon has it, the lowest and the highest such initiative); no result.
 * The original also notes which players have torpedoes, and never uses it; that is left out. */
DECOMP(30, 0x2cb4, create_battle_tokens, FAR_CDECL)
void create_battle_tokens(uint32_t fleet_at, uint16_t first_square, uint16_t players, uint16_t initiatives_at, uint16_t first_at, uint16_t last_at)
{
  FRAME_ENTER_REGS(MUSTER_FRAME, 2);
  struct Muster muster = {.first_square = first_square, .initiatives_at = initiatives_at};
  memset(muster.place, OWNER_NONE & 0xff, sizeof muster.place);
  BP_LOCAL(uint16_t, DAMPENER_AT) = 0;
  uint8_t place = 0;
  for (int16_t player = 0; player < (int16_t)g_player_count; player++)
    if ((players & player_bit((uint16_t)player)) != 0) muster.place[player] = place++;
  int16_t count = 0, first = NO_WEAPON, last = NO_WEAPON;
  uint16_t planet_id = FAR_AT(struct Fleet, fleet_at)->planet_id;
  if (planet_id != FLEET_IN_DEEP_SPACE) {
    struct Planet *planet = FAR_AT(struct Planet, CALL(planet_by_id, planet_id));
    if (brings_starbase(planet, players)) add_starbase(&muster, token_number(count++), planet);
  }
  count = add_fleets(&muster, fleet_at, count);
  g_battle_token_count = (uint16_t)count;
  CALL(shuffle_tokens);
  for (int16_t n = 0; n < count; n++) {
    struct BattleToken *token = token_of(token_number(n));
    finish_token(token);
    *token_of(g_battles_end) = *token;
    g_battles_end = further(g_battles_end, sizeof *token);
    if (token->first_initiative != (uint8_t)NO_WEAPON && (first == NO_WEAPON || token->first_initiative < first)) first = token->first_initiative;
    if (token->last_initiative != (uint8_t)NO_WEAPON && (last == NO_WEAPON || token->last_initiative > last)) last = token->last_initiative;
  }
  NEAR_AT(uint16_ua, first_at) = (uint8_t)first;
  NEAR_AT(uint16_ua, last_at) = (uint8_t)last;
  FRAME_LEAVE();
}

/* square_distance: how many steps it is from one square of the board to another one; a step can be diagonal.
 * Tag: 30:0x3122 FUN_10e8_3122, FAR CDECL (two squares, x in the low nibble and y in the high one); AX = the steps. */
DECOMP(30, 0x3122, square_distance, FAR_CDECL)
int16_t square_distance(uint16_t square, uint16_t other)
{
  int16_t across = abs16(diff16(square_x((uint8_t)square), square_x((uint8_t)other)));
  int16_t down = abs16(diff16(square_y((uint8_t)square), square_y((uint8_t)other)));
  return down > across ? down : across;
}

/* ---- What a shot does ------------------------------------------------------------------------------------------------------------------------------ */

enum { ESTIMATE_FRAME = 46, ESTIMATE_QUERY_AT = -42 };
static int32_t shields_of_all(const struct BattleToken *token) { return for_all_ships(token, token->shields); }

/* Of the beams of one ship. Bug of the original, kept: the shields that beams against shields can take down are those of one enemy ship times the ships that
 * shoot, not the ships of the enemy. */
static int32_t beam_estimate(const struct BattleToken *token, const struct BattleToken *target, const struct BattlePartRecord *weapon, uint8_t count,
                             int16_t distance, int16_t range)
{
  int32_t damage = mul32(count, (int16_t)weapon->power);
  if (token->beam_power != 0) damage = percent_of(damage, token->beam_power);
  if (distance > 0 && range > 0) damage = add32(damage, idiv32(idiv32(mul32(damage, distance), -FALLOFF), range));
  if (target->beam_damage_taken < PERCENT) damage = percent_of(damage, target->beam_damage_taken);
  int32_t shields = for_all_ships(token, target->shields);
  return (weapon->beam_kind & BEAM_ONLY_SHIELDS) != 0 && shields < damage ? shields : damage;
}
/* Of the torpedoes of all ships; one that misses still does an eighth of its damage to the shields. */
static int32_t torpedo_estimate(const struct BattleToken *token, uint32_t target_at, const struct BattlePartRecord *weapon, uint8_t count)
{
  enum { SALVOS = 200, MISSES = 1600 };
  int32_t shots = mul32(for_all_ships(token, count), SALVOS);
  int32_t hits = (int32_t)CALL(torpedo_hits, ARG32(shots), ARG32(target_at), weapon->accuracy, token->computer_accuracy);
  int32_t damage = idiv32(mul32(hits, (int16_t)weapon->power), SALVOS);
  if (token_of(target_at)->shields != 0) damage = add32(damage, idiv32(mul32(sub32(shots, hits), (int16_t)weapon->power), MISSES));
  return damage;
}
/* The damage that a token can take. */
static int32_t health_of(uint32_t token_at)
{
  const struct BattleToken *token = token_of(token_at);
  int32_t strength = FAR_AT(struct ShipDesign, CALL(token_design, ARG32(token_at)))->strength;
  int32_t health = for_all_ships(token, add32(strength, token->shields));
  if (token->damage != 0 && health > 0) {
    health = add32(health, lacking_strength(token, strength));
    if (health <= 0) health = 1;
  }
  return health;
}

/* estimate_damage: what all weapons of a token that reach another one would do to it, without chance.
 * Tag: 30:0x315a FUN_10e8_315a, FAR CDECL (token: far pointer, square it shoots from, square it shoots at, target: far pointer, any distance); DX:AX = damage.
 * With `any distance` the weapons that do not reach the target count for a part, and the damage can be more than the target can take. */
DECOMP(30, 0x315a, estimate_damage, FAR_CDECL)
int32_t estimate_damage(uint32_t token_at, uint16_t square, uint16_t target_square, uint32_t target_at, uint16_t any_distance)
{
  FRAME_ENTER_REGS(ESTIMATE_FRAME, 2);
  const struct BattleToken *token = token_of(token_at), *target = token_of(target_at);
  int16_t distance = distance_of((uint8_t)square, (uint8_t)target_square);
  if (any_distance == 0 && longest_range(token) < distance) {
    FRAME_LEAVE();
    return 0;
  }
  int32_t total = 0;
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, CALL(token_design, ARG32(token_at)));
  for (uint16_t n = 0; n < design->slot_count; n++) {
    struct DesignSlot slot = design->slots[n];
    if ((slot.category & CATEGORY_WEAPON) == 0 || slot.count == 0) continue;
    BP_LOCAL(struct PartQuery, ESTIMATE_QUERY_AT).part = slot;
    const struct BattlePartRecord *weapon = part_record_of(token, ESTIMATE_QUERY_AT);
    int16_t range = (int16_t)(weapon->value + (token->kind == BATTLE_TOKEN_STARBASE));
    if (range < distance && any_distance == 0) continue;
    int32_t damage;
    if (slot.category == CATEGORY_BEAM) damage = beam_estimate(token, target, weapon, slot.count, distance, range);
    else if (slot.category == CATEGORY_TORPEDO) damage = torpedo_estimate(token, target_at, weapon, slot.count);
    else continue;
    if (range < distance) {
      damage = idiv32(damage, sub32(distance + FALLOFF, range));
      if (damage < slot.count) damage = slot.count;
    }
    total = add32(total, slot.category == CATEGORY_BEAM ? for_all_ships(token, damage) : damage);
  }
  int32_t health = health_of(target_at);
  if (health < total && any_distance == 0) total = health;
  FRAME_LEAVE();
  return total;
}

/* ---- Moving ---------------------------------------------------------------------------------------------------------------------------------------- */

/* Whether a token is one of a kind of targets of a battle plan. */
static bool is_target(const struct BattleToken *token, uint16_t kind, uint16_t last_unarmed_role)
{
  enum { ANYTHING = 1, STARBASES = 2, BOMBERS_AND_FREIGHTERS = 4, UNARMED = 5, LAST_KIND = 7 };
  uint16_t role = token->tactic_and_role >> TOKEN_ROLE_SHIFT;
  if (kind == 0 || kind > LAST_KIND) return false;
  if (kind == ANYTHING) return true;
  if (kind == STARBASES) return token->kind == BATTLE_TOKEN_STARBASE;
  if (kind == BOMBERS_AND_FREIGHTERS) return role == ROLE_BOMBER || role == ROLE_FREIGHTER;
  if (kind == UNARMED) return role >= ROLE_UNARMED && role <= last_unarmed_role;
  return role == kind;
}

/* has_main_target: whether an enemy of the kind that a token attacks first is still in the battle.
 * Tag: 30:0x37f0 FUN_10e8_37f0, FAR CDECL (token: far pointer, players it attacks); AX = 0 or 1. */
DECOMP(30, 0x37f0, has_main_target, FAR_CDECL)
uint16_t has_main_target(uint32_t token_at, uint16_t enemies)
{
  const struct BattleToken *token = token_of(token_at);
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    const struct BattleToken *other = token_of(token_number(n));
    if (is_enemy(token, other, enemies) && is_target(other, main_targets(token), TOKEN_LOW_NIBBLE)) return 1;
  }
  return 0;
}

/* is_token_of_kind: whether a token is one of a kind of targets of a battle plan.
 * Tag: 30:0x38ea FUN_10e8_38ea, FAR CDECL (token: far pointer, kind as in BattlePlan.targets); AX = 0 or 1. */
DECOMP(30, 0x38ea, is_token_of_kind, FAR_CDECL)
uint16_t is_token_of_kind(uint32_t token_at, uint16_t kind) { return is_target(token_of(token_at), kind, ROLE_FREIGHTER); }

/* The longest range of the beams that do more than take shields down; -1 = there are none. Torpedoes do not count. */
static int16_t range_against_hulls(uint32_t token_at)
{
  enum { QUERY_AT = -28 };
  const struct BattleToken *token = token_of(token_at);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, CALL(token_design, ARG32(token_at)));
  int16_t longest = NO_WEAPON;
  for (uint16_t n = 0; n < design->slot_count; n++) {
    struct DesignSlot slot = design->slots[n];
    if (slot.category != CATEGORY_BEAM || slot.count == 0) continue;
    BP_LOCAL(struct PartQuery, QUERY_AT).part = slot;
    const struct BattlePartRecord *weapon = part_record_of(token, QUERY_AT);
    if ((weapon->beam_kind & BEAM_ONLY_SHIELDS) == 0 && (int16_t)weapon->value > longest) longest = (int16_t)weapon->value;
  }
  return longest;
}

/* find_target_square: look for an enemy to go to. When one is near enough to be shot at after the steps that are left, there is no need to go to a certain one.
 * Tag: 30:0x356e FUN_10e8_356e, FAR CDECL (token: far pointer, players it attacks, near pointer to a byte: the square of the nearest enemy that it can damage,
 * 0xff = there is none, or one can be reached now); AX = how many squares around it the token looks at.
 * Range 3 is that of the beams against shields only: they do not help against a target without shields. */
DECOMP(30, 0x356e, find_target_square, FAR_CDECL)
uint16_t find_target_square(uint32_t token_at, uint16_t enemies, uint16_t square_at)
{
  enum { FRAME = 34, SHIELD_BEAM_RANGE = 3, BEYOND_BOARD = 10 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct BattleToken *token = token_of(token_at);
  uint16_t steps = steps_left(token), range = longest_range(token), shortest = token->weapon_ranges >> TOKEN_HIGH_SHIFT;
  uint16_t reach = (uint16_t)(range + steps);
  uint16_t kind = CALL16(has_main_target, ARG32(token_at), enemies) != 0 ? main_targets(token) : other_targets(token);
  uint8_t nearest = BEYOND_BOARD;
  NEAR_AT(uint8_t, square_at) = NO_SQUARE;
  uint16_t hull_range = range == SHIELD_BEAM_RANGE ? (uint16_t)range_against_hulls(token_at) : range;
  if (shortest < range && (tactic_of(token) == TACTIC_MOST_DAMAGE || tactic_of(token) == TACTIC_NET_DAMAGE)) reach = (uint16_t)(shortest + steps);
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    uint32_t other_at = token_number(n);
    const struct BattleToken *other = token_of(other_at);
    if (!is_enemy(token, other, enemies) || CALL16(is_token_of_kind, ARG32(other_at), kind) == 0) continue;
    uint8_t distance = (uint8_t)distance_of(token->square, other->square);
    if (steps_left(other) >= steps) distance++;
    if (distance <= (int16_t)reach && (other->shields != 0 || range == hull_range || (uint16_t)(steps + hull_range) >= distance)) {
      NEAR_AT(uint8_t, square_at) = NO_SQUARE;
      FRAME_LEAVE();
      return steps;
    }
    if (nearest <= distance || (int32_t)CALL(estimate_damage, ARG32(token_at), 0, 0, ARG32(other_at), 0) <= 0) continue;
    nearest = distance;
    NEAR_AT(uint8_t, square_at) = other->square;
  }
  FRAME_LEAVE();
  return 1;
}

/* rate_exchange: how bad an exchange of shots is for a token with a certain tactic; less is better.
 * Tag: 30:0x3bdc FUN_10e8_3bdc, FAR CDECL (damage it does, damage it takes, tactic); DX:AX = the rating. */
DECOMP(30, 0x3bdc, rate_exchange, FAR_CDECL)
int32_t rate_exchange(int32_t done, int32_t taken, uint16_t tactic)
{
  switch (tactic) {
    case TACTIC_DISENGAGE:
    case TACTIC_LEAST_DAMAGE_TO_SELF:
      return taken;
    case TACTIC_DISENGAGE_IF_CHALLENGED:
    case TACTIC_MOST_DAMAGE:
      return sub32(0, done);
    case TACTIC_NET_DAMAGE:
    case TACTIC_DAMAGE_RATIO: {
      if (done == 0) return taken;
      int32_t ratio = idiv32(mul32(sub32(0, done), PERCENT), add32(taken, 1));
      return ratio < 0 ? ratio : -1;
    }
    default:
      return 0;
  }
}

/* The distances to a square that an enemy can have after it has moved, too. */
struct Span { int16_t nearest, farthest; };
static int16_t on_board(int16_t n) { return n < 0 ? 0 : n > BOARD_LAST ? BOARD_LAST : n; }
static struct Span distances_to(const struct BattleToken *enemy, uint8_t square, uint16_t steps)
{
  int16_t distance = distance_of(enemy->square, square);
  struct Span span = {distance, distance};
  if (steps_left(enemy) < steps) return span;
  span.nearest = distance > 0 ? (int16_t)(distance - 1) : 0;
  for (int16_t across = -1; across <= 1; across += 2) {
    int16_t x = on_board((int16_t)(square_x(enemy->square) + across));
    for (int16_t down = -1; down <= 1; down += 2) {
      int16_t corner = distance_of(square, square_of(x, on_board((int16_t)(square_y(enemy->square) + down))));
      if (corner > span.farthest) span.farthest = corner;
    }
  }
  return span;
}

enum { WORST = 30000000 /* no rating is as bad as this */ };
/* rate_square: how bad it is for a token to be on a square, when each enemy chooses the distance that its own tactic likes best; less is better.
 * Tag: 30:0x3966 FUN_10e8_3966, FAR CDECL (token: far pointer, square, whether it still has main targets, players it attacks); DX:AX = the rating.
 * An exchange that no enemy would choose (a rating above 30 millions) leaves the numbers of the enemy before in the original; they start at 0 here. */
DECOMP(30, 0x3966, rate_square, FAR_CDECL)
int32_t rate_square(uint32_t token_at, uint16_t square, uint16_t main_target, uint16_t enemies)
{
  enum { FRAME = 56, DISTANCE_AS_SQUARE_SHIFT = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct BattleToken *token = token_of(token_at);
  int32_t most_done = 0, all_taken = 0, chosen_done = 0, chosen_taken = 0;
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    uint32_t enemy_at = token_number(n);
    const struct BattleToken *enemy = token_of(enemy_at);
    if (!is_enemy(token, enemy, enemies)) continue;
    struct Span span = distances_to(enemy, (uint8_t)square, steps_left(token));
    uint16_t is_target_kind = CALL16(is_token_of_kind, ARG32(enemy_at), main_target != 0 ? main_targets(token) : other_targets(token));
    int32_t best = WORST;
    for (int16_t distance = span.nearest; distance <= span.farthest; distance++) {
      uint8_t there = (uint8_t)(distance << DISTANCE_AS_SQUARE_SHIFT);
      int32_t done = is_target_kind != 0 ? (int32_t)CALL(estimate_damage, ARG32(token_at), 0, there, ARG32(enemy_at), 0) : 0;
      int32_t taken = (int32_t)CALL(estimate_damage, ARG32(enemy_at), 0, there, ARG32(token_at), tactic_of(token) == TACTIC_DISENGAGE);
      int32_t rating = (int32_t)CALL(rate_exchange, ARG32(taken), ARG32(done), tactic_of(enemy));
      if (rating > best) continue;
      best = rating;
      chosen_done = done;
      chosen_taken = taken;
    }
    if (chosen_done > most_done) most_done = chosen_done;
    all_taken = add32(all_taken, chosen_taken);
  }
  int32_t rating = (int32_t)CALL(rate_exchange, ARG32(most_done), ARG32(all_taken), tactic_of(token));
  FRAME_LEAVE();
  return rating;
}

/* Where a token is, and the ratings of the squares around it: x - 1 (three values of y), x, x + 1. */
enum { AROUND = 3, SQUARES_AROUND = 9, MIDDLE = 4 };
struct Position {
  int16_t x, y;
  int32_t ratings[SQUARES_AROUND];
};
/* A token that disengages keeps away from its friends, and rather moves than stays. */
static int32_t rating_for_flight(const struct BattleToken *token, uint8_t square, int32_t rating)
{
  enum { FRIEND_THERE = 2 };
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    const struct BattleToken *other = token_of(token_number(n));
    if (other->square == square && other->owner == token->owner) rating = add32(rating, FRIEND_THERE);
  }
  return token->square == square ? sub32(rating, 1) : rating;
}
/* The best square within `radius`, the nearest one of equals, and chance decides between equals at the same distance. */
static uint8_t best_square(uint32_t token_at, struct Position *position, uint16_t radius, uint16_t enemies, uint16_t main_target, int32_t *best)
{
  const struct BattleToken *token = token_of(token_at);
  int16_t reach = (int16_t)radius, best_distance = 0, equals = 0;
  uint8_t chosen = token->square;
  for (int16_t x = on_board((int16_t)(position->x - reach)); x <= on_board((int16_t)(position->x + reach)); x++) {
    for (int16_t y = on_board((int16_t)(position->y - reach)); y <= on_board((int16_t)(position->y + reach)); y++) {
      uint8_t square = square_of(x, y);
      int32_t rating = (int32_t)CALL(rate_square, ARG32(token_at), square, main_target, enemies);
      if (tactic_of(token) == TACTIC_DISENGAGE) rating = rating_for_flight(token, square, rating);
      int16_t distance = distance_of(token->square, square);
      if (distance <= 1) position->ratings[(x - position->x) * AROUND + y - position->y + MIDDLE] = rating;
      if (rating > *best || (rating == *best && distance > best_distance)) continue;
      if (rating == *best && distance == best_distance) {
        equals++;
        if (roll((uint16_t)equals) != 0) continue;
      } else {
        equals = 1;
        *best = rating;
        best_distance = distance;
      }
      chosen = square;
    }
  }
  return chosen;
}
/* The best of three squares beside each other, as -1, 0 or 1; chance decides between equals. */
static int16_t best_of_three(const int32_t *ratings, uint16_t apart)
{
  enum { NONE_YET = 300000000 };
  int32_t best = NONE_YET;
  uint16_t equals = 0;
  for (uint16_t n = 0; n < AROUND; n++) {
    int32_t rating = ratings[n * apart];
    if (rating < best) equals = 0;
    if (rating <= best) equals++, best = rating;
  }
  int16_t skip = (int16_t)roll(equals), n = 0;
  while (n < AROUND && (ratings[n * apart] != best || skip-- != 0)) n++;
  return (int16_t)(n - 1);
}
/* The first step to a square that is more than one step away. */
static void step_towards(struct Position *position, uint8_t square)
{
  int16_t across = diff16(square_x(square), (uint16_t)position->x), down = diff16(square_y(square), (uint16_t)position->y);
  int16_t x = across > 0 ? 1 : -1, y = down > 0 ? 1 : -1; /* the diagonal step */
  const int32_t *ratings = position->ratings;
  if (across == 0) {
    x = best_of_three(&ratings[y + 1], AROUND);
  } else if (down == 0) {
    y = best_of_three(&ratings[(x + 1) * AROUND], 1);
  } else if (abs16(across) != abs16(down)) {
    /* The diagonal step, or the straight one along the longer way when that is better. */
    bool flat = abs16(down) < abs16(across);
    int32_t diagonal = ratings[(x + 1) * AROUND + y + 1], straight = flat ? ratings[(x + 1) * AROUND + 1] : ratings[AROUND + y + 1];
    if (straight < diagonal || (straight == diagonal && roll(2) != 0)) {
      if (flat) y = 0;
      else x = 0;
    }
  }
  position->x = (int16_t)(position->x + x);
  position->y = (int16_t)(position->y + y);
}

/* move_token: one step of a token, to the best square around it or towards the nearest enemy.
 * Tag: 30:0x3c7a FUN_10e8_3c7a, FAR CDECL (token: far pointer, step of the round, 0 = it stays, players it attacks); no result. */
DECOMP(30, 0x3c7a, move_token, FAR_CDECL)
void move_token(uint32_t token_at, uint16_t step, uint16_t enemies)
{
  enum { FRAME = 90, FOUND_AT = -10 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct BattleToken *token = token_of(token_at);
  if (token->kind != BATTLE_TOKEN_STARBASE && step != 0) {
    struct Position position = {.x = (int16_t)square_x(token->square), .y = (int16_t)square_y(token->square)};
    int32_t best = WORST;
    for (uint16_t n = 0; n < SQUARES_AROUND; n++) position.ratings[n] = WORST;
    uint16_t main_target = CALL16(has_main_target, ARG32(token_at), enemies);
    uint16_t radius = CALL16(find_target_square, ARG32(token_at), enemies, bp_near(FOUND_AT));
    uint8_t square = best_square(token_at, &position, radius, enemies, main_target, &best);
    uint8_t found = BP_LOCAL(uint8_t, FOUND_AT);
    if (found != NO_SQUARE) square = found;
    if (distance_of(token->square, square) > 1) {
      step_towards(&position, square);
      square = square_of(position.x, position.y);
    }
    if (best != WORST && square_x(square) <= BOARD_LAST && square_y(square) <= BOARD_LAST) token->square = square;
  }
  token->flags |= BATTLE_TOKEN_ROUND_BIT;
  FRAME_LEAVE();
}

/* ---- Firing ---------------------------------------------------------------------------------------------------------------------------------------- */

/* torpedo_hits: how many of some torpedoes hit. Up to 200 of them have their own luck, more hit as the odds say.
 * Tag: 30:0x41b4 FUN_10e8_41b4, FAR CDECL (torpedoes, target: far pointer, accuracy in percent, percent by which the computers better it); DX:AX = the hits.
 * Computers and jammers cancel each other out. */
DECOMP(30, 0x41b4, torpedo_hits, FAR_CDECL)
int32_t torpedo_hits(int32_t torpedoes, uint32_t target_at, uint16_t accuracy, uint16_t computer)
{
  enum { FRAME = 14, MOST_ROLLS = 200 };
  FRAME_ENTER_REGS(FRAME, 2);
  int32_t hits = 0;
  if (torpedoes != 0 && accuracy != 0) {
    int32_t jamming = token_of(target_at)->jamming, chance = (int16_t)accuracy;
    int16_t better = (int16_t)computer;
    if (jamming != 0 && better != 0) {
      int32_t rest = jamming - better;
      jamming = rest < 0 ? 0 : rest;
      better = (int16_t)(rest < 0 ? -rest : 0);
    }
    if (better != 0) chance = add32(percent_of(chance - PERCENT, (int16_t)(PERCENT - better)), PERCENT);
    else if (jamming != 0) chance = percent_of(chance, PERCENT - jamming);
    if (chance < 1) chance = 1;
    if (chance >= PERCENT) {
      hits = torpedoes;
    } else if (torpedoes > MOST_ROLLS) {
      hits = percent_of(torpedoes, chance);
    } else {
      for (int32_t n = 0; n < torpedoes; n++) hits += (int16_t)roll(PERCENT) < chance;
    }
  }
  FRAME_LEAVE();
  return hits;
}

/* The weapons of one slot of a token while they fire. */
struct Battery {
  uint32_t token_at, step_at;
  const struct BattlePartRecord *weapon;
  struct DesignSlot slot;
  int16_t range;
  uint16_t enemies;
  int32_t beams;     /* the damage that they can still do */
  int32_t torpedoes; /* that are left */
  uint16_t hit_count;
};
enum { BATTERY_FRAME = 130, BATTERY_QUERY_AT = -98, SPLASH_AT = -78, TORPEDOES_AT = -74, HULL_DAMAGE_AT = -70, BEAM_DAMAGE_AT = -66 };
enum { FIRST_CAPITAL_MISSILE = 8, LAST_CAPITAL_MISSILE = 11 /* they do double damage to a target without shields */ };

static bool are_capital_missiles(const struct Battery *battery) { return battery->slot.item >= FIRST_CAPITAL_MISSILE && battery->slot.item <= LAST_CAPITAL_MISSILE; }
static uint16_t beam_effects(const struct Battery *battery) { return (int16_t)battery->weapon->power < STRONG_BEAM ? BATTLE_HIT_BEAM : BATTLE_HIT_BLUE_BEAM; }
/* A hit; the first target of the step is the one that the viewer shows. */
static void count_hit(struct Battery *battery, int16_t number)
{
  if (battery->hit_count++ == 0) FAR_AT(struct BattleStep, battery->step_at)->target = (uint8_t)number;
}
static void fire_beams_at(struct Battery *battery, int16_t number)
{
  if (CALL16(hit_token, ARG32(token_number(number)), number, bp_near(BEAM_DAMAGE_AT), 0, 0, beam_effects(battery),
             battery->weapon->beam_kind & BEAM_ONLY_SHIELDS, 0) != 0)
    count_hit(battery, number);
}
static bool is_in_range(const struct Battery *battery, const struct BattleToken *other)
{
  const struct BattleToken *token = token_of(battery->token_at);
  return is_enemy(token, other, battery->enemies) && distance_of(other->square, token->square) <= battery->range;
}
static int32_t beam_strength(const struct Battery *battery)
{
  return mul32(for_all_ships(token_of(battery->token_at), (int16_t)battery->weapon->power), battery->slot.count);
}
static int32_t with_capacitors(const struct BattleToken *token, int32_t damage) { return token->beam_power != 0 ? percent_of(damage, token->beam_power) : damage; }
static int32_t past_deflectors(const struct BattleToken *target, int32_t damage)
{
  return target->beam_damage_taken < PERCENT ? percent_of(damage, target->beam_damage_taken) : damage;
}
/* Some beams hit every enemy in range with their full power. */
static void fire_at_all(struct Battery *battery)
{
  const struct BattleToken *token = token_of(battery->token_at);
  int32_t damage = with_capacitors(token, beam_strength(battery));
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    uint32_t other_at = token_number(n);
    if (!is_in_range(battery, token_of(other_at))) continue;
    if (CALL16(is_token_of_kind, ARG32(other_at), main_targets(token)) == 0 && CALL16(is_token_of_kind, ARG32(other_at), other_targets(token)) == 0) continue;
    BP_LOCAL(int32_ua, BEAM_DAMAGE_AT) = past_deflectors(token_of(other_at), damage);
    fire_beams_at(battery, n);
  }
}

/* How many torpedoes, in hundredths, it takes to destroy a target, as the original reckons it; 0 = they cannot. */
static int32_t torpedo_effort(const struct Battery *battery, const struct BattleToken *target, int32_t shields, int32_t hull)
{
  enum { HALF = 2, EIGHTH = 8, WITHOUT_SHIELDS = 200 };
  int16_t computer = token_of(battery->token_at)->computer_accuracy, jamming = target->jamming;
  int32_t accuracy = (int16_t)battery->weapon->accuracy;
  if (jamming <= computer) accuracy = add32(accuracy, percent_of(computer - jamming, PERCENT - accuracy));
  else accuracy = add32(accuracy, idiv32(mul32(jamming - computer, accuracy), -PERCENT));
  if (accuracy <= 0) return 0;
  int32_t against_shields = add32(idiv32(accuracy, HALF), idiv32(PERCENT - accuracy, EIGHTH));
  int32_t for_shields = idiv32(mul32(shields, PERCENT), against_shields);
  int32_t hull_left = add32(idiv32(mul32(for_shields, accuracy), -WITHOUT_SHIELDS), hull);
  int32_t effort = add32(idiv32(mul32(hull_left, PERCENT), mul32(are_capital_missiles(battery) ? 2 : 1, accuracy)), for_shields);
  int32_t through_shields = idiv32(mul32(hull, WITHOUT_SHIELDS), accuracy);
  return effort > through_shields ? through_shields : effort;
}
static int32_t at_least_one(int32_t n) { return n > 0 ? n : 1; }
/* How good a target is: what it has cost for each point of damage that it takes to destroy it; 0 = the weapon does nothing to it.
 * The original has another number for ships that cost 100000 or more, but it reckons the cost with 16 bits. */
static int32_t attraction_of(const struct Battery *battery, uint32_t target_at)
{
  const struct BattleToken *target = token_of(target_at);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, CALL(token_design, ARG32(target_at)));
  int32_t cost = (uint16_t)((uint32_t)(design->resources + design->minerals[1]) * target->ship_count) * PERCENT;
  int32_t shields = shields_of_all(target), hull = for_all_ships(target, design->strength);
  if (target->damage != 0) hull = add32(hull, lacking_strength(target, design->strength));
  hull = at_least_one(hull);
  if (battery->slot.category == CATEGORY_TORPEDO) {
    int32_t effort = torpedo_effort(battery, target, shields, hull);
    return effort <= 0 ? 0 : at_least_one(idiv32(cost, effort));
  }
  cost = past_deflectors(target, cost);
  if ((battery->weapon->beam_kind & BEAM_ONLY_SHIELDS) == 0) return at_least_one(idiv32(mul32(cost, PERCENT), add32(add32(hull, shields), 1)));
  return shields <= 0 ? 0 : idiv32(add32(mul32(cost, PERCENT), shields) - 1, shields);
}
/* The number of the best target of a kind; NO_TARGET = there is none in range. */
enum { NO_TARGET = -1 };
static int16_t best_target(const struct Battery *battery, uint16_t kind)
{
  int32_t best = 0;
  int16_t chosen = NO_TARGET;
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    uint32_t other_at = token_number(n);
    if (!is_in_range(battery, token_of(other_at)) || CALL16(is_token_of_kind, ARG32(other_at), kind) == 0) continue;
    int32_t attraction = attraction_of(battery, other_at);
    if (attraction <= best) continue;
    best = attraction;
    chosen = n;
  }
  return chosen;
}

/* The part of the beams that was not needed for one target can be used for the next one. */
static int32_t beams_left(int32_t beams, int32_t left, int32_t fired)
{
  enum { NEEDS_FLOAT = 65536 };
  if (left <= 0 || fired <= 0) return 0;
  int32_t rest = beams >= NEEDS_FLOAT || left >= NEEDS_FLOAT ? fp80_to_i32_ftol(fp80_imul_i32(fp80_idiv_i32(fp80_from_i32(beams), fired), left))
                                                              : idiv32(mul32(beams, left), fired);
  return beams - 1 <= rest ? beams - 1 : rest;
}
static void fire_beams(struct Battery *battery, int16_t number, int16_t distance)
{
  const struct BattleToken *target = token_of(token_number(number));
  int16_t range = (int16_t)battery->weapon->value;
  int32_t damage = past_deflectors(target, with_capacitors(token_of(battery->token_at), battery->beams));
  if (distance > 0 && range > 0) damage = percent_of(damage, sub32(PERCENT, idiv32(mul32(distance, FALLOFF), range)));
  BP_LOCAL(int32_ua, BEAM_DAMAGE_AT) = damage;
  fire_beams_at(battery, number);
  battery->beams = beams_left(battery->beams, BP_LOCAL(int32_ua, BEAM_DAMAGE_AT), damage);
}

/* Torpedoes that are fired at one target: half the damage of a hit goes to the shields first, and a miss does an eighth of its damage to them. */
struct Volley { int32_t hits, misses; };
enum { HIT_SHARE = 2, MISS_SHARE = 8 };
/* When they are more than it takes, only so many are fired that the target is destroyed. */
static struct Volley enough_torpedoes(int32_t torpedoes, int32_t hits, int32_t power, int32_t shields, int32_t hull, int16_t ships)
{
  struct Volley volley;
  int16_t fired = ships;
  int32_t damage;
  do {
    volley.hits = idiv32(sub32(add32(mul32(hits, fired), torpedoes), 1), torpedoes);
    volley.misses = sub32(fired, volley.hits);
    int32_t shields_left = sub32(shields, idiv32(mul32(volley.misses, power), MISS_SHARE));
    if (shields_left < 0) shields_left = 0;
    damage = idiv32(mul32(volley.hits, power), HIT_SHARE);
    shields_left = sub32(shields_left, damage);
    if (shields_left < 0) damage = sub32(damage, shields_left);
    fired++;
  } while (damage < hull && fired <= torpedoes);
  return volley;
}
static void fire_torpedoes(struct Battery *battery, int16_t number)
{
  uint32_t target_at = token_number(number);
  const struct BattleToken *target = token_of(target_at);
  int32_t hits = (int32_t)CALL(torpedo_hits, ARG32(battery->torpedoes), ARG32(target_at), battery->weapon->accuracy, token_of(battery->token_at)->computer_accuracy);
  uint16_t strength = FAR_AT(struct ShipDesign, CALL(token_design, ARG32(target_at)))->strength;
  int32_t shields = shields_of_all(target), hull = for_all_ships(target, strength), power = (int16_t)battery->weapon->power;
  if (target->damage != 0) hull = add32(hull, lacking_strength(target, strength));
  if (are_capital_missiles(battery) && shields <= 0) power *= 2;
  struct Volley volley = {hits, sub32(battery->torpedoes, hits)};
  int16_t ships = (int16_t)target->ship_count;
  if (ships < battery->torpedoes && mul32(hits, power) > hull) volley = enough_torpedoes(battery->torpedoes, hits, power, shields, hull, ships);

  int32_t splash = idiv32(mul32(volley.misses, power), MISS_SHARE), damage = idiv32(mul32(volley.hits, power), HIT_SHARE);
  BP_LOCAL(int32_ua, SPLASH_AT) = splash;
  if (splash > 0 && CALL16(hit_token, ARG32(target_at), number, bp_near(SPLASH_AT), 0, 0, BATTLE_HIT_TORPEDO | BATTLE_HIT_SOME_DEFLECTED, 1, 0) != 0)
    count_hit(battery, number);
  int32_t fired = add32(volley.misses, volley.hits);
  BP_LOCAL(int32_ua, HULL_DAMAGE_AT) = damage;
  BP_LOCAL(int32_ua, TORPEDOES_AT) = fired;
  CALL(hit_token, ARG32(target_at), number, bp_near(HULL_DAMAGE_AT), ARG32(damage), BATTLE_HIT_TORPEDO, 0, bp_near(TORPEDOES_AT));
  count_hit(battery, number);
  battery->torpedoes = sub32(battery->torpedoes, fired);
}
/* The weapons fire at one target after the other until nothing is left, at the main targets of the token first. */
static void fire_at_best(struct Battery *battery)
{
  const struct BattleToken *token = token_of(battery->token_at);
  bool beams = battery->slot.category == CATEGORY_BEAM;
  battery->beams = beams ? beam_strength(battery) : 0;
  battery->torpedoes = beams ? 0 : for_all_ships(token, battery->slot.count);
  do {
    int16_t number = best_target(battery, main_targets(token));
    if (number == NO_TARGET) number = best_target(battery, other_targets(token));
    if (number == NO_TARGET) return;
    int16_t distance = distance_of(token->square, token_of(token_number(number))->square);
    if (beams) fire_beams(battery, number, distance);
    else fire_torpedoes(battery, number);
  } while (battery->beams > 0 || battery->torpedoes > 0);
}

/* fire_weapons: fire all weapons of a token that have a certain initiative, and record it.
 * Tag: 30:0x4310 FUN_10e8_4310, FAR CDECL (number of the token, initiative, step: far pointer to its BattleStep, players it attacks); AX = 1 when it hit something. */
DECOMP(30, 0x4310, fire_weapons, FAR_CDECL)
uint16_t fire_weapons(uint16_t number, uint16_t initiative, uint32_t step_at, uint16_t enemies)
{
  FRAME_ENTER_REGS(BATTERY_FRAME, 2);
  struct Battery battery = {.token_at = token_number((int16_t)number), .step_at = step_at, .enemies = enemies};
  const struct BattleToken *token = token_of(battery.token_at);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, CALL(token_design, ARG32(battery.token_at)));
  for (uint16_t n = 0; n < design->slot_count; n++) {
    battery.slot = design->slots[n];
    if ((battery.slot.category & CATEGORY_WEAPON) == 0 || battery.slot.count == 0) continue;
    BP_LOCAL(struct PartQuery, BATTERY_QUERY_AT).part = battery.slot;
    battery.weapon = part_record_of(token, BATTERY_QUERY_AT);
    int16_t weapon_initiative = (int16_t)(token->initiative + battery.weapon->initiative);
    if ((weapon_initiative > MOST_INITIATIVE ? MOST_INITIATIVE : weapon_initiative) != (int16_t)initiative) continue;
    battery.range = (int16_t)(battery.weapon->value + (token->kind == BATTLE_TOKEN_STARBASE));
    if (battery.slot.category == CATEGORY_BEAM && (battery.weapon->beam_kind & BEAM_HITS_ALL) != 0) fire_at_all(&battery);
    else fire_at_best(&battery);
  }
  FAR_AT(struct BattleStep, step_at)->hit_count = battery.hit_count;
  FRAME_LEAVE();
  return battery.hit_count != 0;
}

/* ---- Losses ---------------------------------------------------------------------------------------------------------------------------------------- */

enum { SALVAGE_FRAME = 182, REPRICED_DESIGN_AT = -182, NOT_FULL_PRICE = 8 /* g_ui_flags_e_maybe while ships are scrapped or destroyed */ };
/* The design of some lost ships. For a race with bleeding edge technology its cost is reckoned anew, in a copy. */
static const struct ShipDesign *design_for_salvage(uint16_t owner, uint16_t slot, bool reprice)
{
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, ship_design_of(owner, slot));
  if (!reprice) return design;
  BP_LOCAL(struct ShipDesign, REPRICED_DESIGN_AT) = *design;
  CALL(recompute_design_stats, ARG32(bp_far(REPRICED_DESIGN_AT)));
  return &BP_LOCAL(struct ShipDesign, REPRICED_DESIGN_AT);
}

/* salvage_lost_ships: a third of the minerals of destroyed ships, and their cargo, falls on the planet below or becomes salvage.
 * Tag: 30:0x5050 FUN_10e8_5050, FAR CDECL (fleet: near pointer to the lost ships, near pointer to the far pointer of the salvage of the battle); no result.
 * A planet gets half of it, with a starbase four fifths; in space a quarter is lost. */
DECOMP(30, 0x5050, salvage_lost_ships, FAR_CDECL)
void salvage_lost_ships(uint16_t fleet_at, uint16_t salvage_at)
{
  enum { MINERALS_AT = -40, MINERALS = 3, PART_OF_COST = 3, TENTHS = 10, WITH_STARBASE = 8, WITHOUT_STARBASE = 5, LOST_SHIFT = 2 };
  FRAME_ENTER_REGS(SALVAGE_FRAME, 2);
  const struct Fleet *fleet = &NEAR_AT(struct Fleet, fleet_at);
  bool reprice = CALL16(race_has_trait, race_of(fleet->owner), RACE_TRAIT_BLEEDING_EDGE) != 0;
  g_ui_flags_e_maybe |= NOT_FULL_PRICE;
  g_current_player = fleet->owner;
  uint32_t planet_at = fleet->planet_id == FLEET_IN_DEEP_SPACE ? 0 : CALL(planet_by_id, fleet->planet_id);
  int32_ua *minerals = &BP_LOCAL(int32_ua, MINERALS_AT);
  for (uint16_t kind = 0; kind < MINERALS; kind++) {
    minerals[kind] = 0;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
      int16_t ships = (int16_t)fleet->ship_count[slot];
      if (ships <= 0) continue;
      const struct ShipDesign *design = design_for_salvage(fleet->owner, slot, reprice);
      minerals[kind] = add32(minerals[kind], idiv32(mul32(ships, design->minerals[kind]), PART_OF_COST));
    }
    minerals[kind] = add32(minerals[kind], (int32_t)fleet->cargo[kind]);
    if (planet_at != 0) {
      struct Planet *planet = FAR_AT(struct Planet, planet_at);
      int32_t tenths = (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 ? WITH_STARBASE : WITHOUT_STARBASE;
      planet->surface_cargo[kind] += (uint32_t)idiv32(mul32(tenths, minerals[kind]), TENTHS);
    }
  }
  if (planet_at == 0) {
    int32_t total = 0;
    for (uint16_t kind = 0; kind < MINERALS; kind++) {
      minerals[kind] = sub32(minerals[kind], minerals[kind] >> LOST_SHIFT);
      total = add32(total, minerals[kind]);
    }
    if (total != 0) CALL(add_salvage, salvage_at, ARG32(bp_far(MINERALS_AT)), fleet->owner, (uint16_t)(fleet_at + offsetof(struct Fleet, xy)));
  }
  g_ui_flags_e_maybe &= (uint8_t)~NOT_FULL_PRICE;
  g_current_player = NO_PLAYER;
  FRAME_LEAVE();
}

/* lose_ships: take ships of a token out of their fleet, with their share of the cargo, which becomes salvage when they were destroyed.
 * Tag: 30:0x4f0c FUN_10e8_4f0c, FAR CDECL (token: far pointer, ships, design slot, fleet: far pointer, whether they are destroyed); no result. */
DECOMP(30, 0x4f0c, lose_ships, FAR_CDECL)
void lose_ships(uint32_t token_at, uint16_t count, uint16_t slot, uint32_t fleet_at, uint16_t destroyed)
{
  enum { FRAME = 250, REST_AT = -126, LOST_AT = -250, MINERALS_SIZE = 12, DS_SALVAGE = 23102 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (count != 0) {
    struct BattleToken *token = token_of(token_at);
    if (destroyed != 0) {
      uint16_t owner = token->owner;
      uint32_t design = CALL(token_design, ARG32(token_at));
      CALL(tally_design_parts, ARG32(design), owner);
    }
    struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at), *rest = &BP_LOCAL(struct Fleet, REST_AT), *lost = &BP_LOCAL(struct Fleet, LOST_AT);
    *rest = *fleet;
    memset(lost, 0, sizeof *lost);
    lost->ship_count[slot] = count;
    rest->ship_count[slot] = token->ship_count = (uint16_t)(fleet->ship_count[slot] - count);
    if (token->ship_count == 0) {
      token->flags &= (uint16_t)~BATTLE_TOKEN_ALIVE;
      if (count_tokens(rest) == 0) {
        fleet->flags |= FLEET_FLAG_EMPTY;
        if (destroyed != 0) memcpy(lost->cargo, rest->cargo, MINERALS_SIZE);
      }
    }
    bool gone = (fleet->flags & FLEET_FLAG_EMPTY) != 0;
    if (!gone) {
      lost->owner = rest->owner;
      lost->flags |= FLEET_FLAG_EMPTY;
      lost->version = FULL_DESIGN;
      CALL(split_fleet_buffers_maybe, bp_near(REST_AT), bp_near(LOST_AT));
    }
    if (destroyed != 0) {
      lost->owner = rest->owner;
      lost->xy = rest->xy;
      lost->planet_id = rest->planet_id;
      CALL(salvage_lost_ships, bp_near(LOST_AT), DS_SALVAGE);
    }
    if (!gone) *fleet = *rest;
  }
  FRAME_LEAVE();
}

/* The shields of all ships of a token take the damage first; the result is what they let through. */
static int32_t hit_shields(struct BattleToken *token, struct BattleHit *hit, int32_t damage)
{
  int32_t shields = shields_of_all(token);
  int32_t absorbed = shields > damage ? damage : shields;
  hit->shield_damage = CALL16(pack_count_with_exponent, ARG32(absorbed));
  token->shields = shields > damage ? (uint16_t)idiv32(sub32(shields, damage), token->ship_count) : 0;
  return sub32(damage, absorbed);
}
static uint16_t with_percent(uint16_t damage, uint16_t percent) { return (uint16_t)((damage & ~DAMAGE_PERCENT_MASK) | (percent & DAMAGE_PERCENT_MASK)); }
/* Damage in 500ths of the strength of a ship, as points. */
static int32_t damage_points(uint16_t damage, int32_t strength) { return idiv32(mul32(damage >> DAMAGE_SHIFT, strength), WHOLE_SHIP); }

/* A starbase is destroyed, and with it what the planet was going to build there, or its damage is noted in the planet. */
static void hit_starbase(struct BattleToken *token, struct BattleHit *hit, int32_t damage, int32_t strength)
{
  enum { DAMAGE_IN_PLANET_SHIFT = 4, TO_TOKEN_SHIFT = 3 };
  uint32_t planet_at = CALL(planet_by_id, token->object_id);
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if (token->damage >> DAMAGE_SHIFT != 0) damage = add32(damage, damage_points(token->damage, strength));
  if (strength <= damage) {
    hit->damage = with_percent(WHOLE_SHIP << DAMAGE_SHIFT, hit->damage);
    hit->killed = 1;
    token->flags &= (uint16_t)~BATTLE_TOKEN_ALIVE;
    token->ship_count = 0;
    g_battle_starbase_destroyed = 1;
    if (CALL16(race_attribute, race_of(planet->owner), RACE_ATTR_PRIMARY_TRAIT) != PRIMARY_TRAIT_ALTERNATE_REALITY) {
      planet->flags &= (uint8_t)~PLANET_FLAG_HAS_STARBASE;
      CALL(drop_queued_ships, ARG32(planet_at));
      CALL(drop_queued_packets, ARG32(planet_at));
    }
  } else {
    uint16_t part = (uint16_t)idiv32(mul32(damage, WHOLE_SHIP), strength), before = planet->starbase_low >> DAMAGE_IN_PLANET_SHIFT;
    if (part == before) part++;
    planet->starbase_low = (uint16_t)(part << DAMAGE_IN_PLANET_SHIFT | (planet->starbase_low & PLANET_STARBASE_DESIGN_MASK));
    hit->damage = with_percent((uint16_t)(planet->starbase_low << TO_TOKEN_SHIFT), hit->damage);
    g_battle_starbase_damaged = 1;
  }
  if (hit->damage >> DAMAGE_SHIFT != 0) {
    hit->damage = with_percent(hit->damage, PERCENT);
    token->damage = hit->damage;
  }
}

/* Damage that goes through the ships of a token, one after the other. */
struct Blow {
  int32_t damage;    /* that is left */
  int32_t torpedoes; /* that are left; each of them destroys one ship at most */
  uint16_t losses_at; /* near pointer to the number of lost ships of the design */
};
static int16_t destroy_ships(struct Blow *blow, int16_t ships, int32_t strength)
{
  enum { MOST_LOSSES = 8191 };
  while (strength <= blow->damage && ships != 0 && blow->torpedoes != 0) {
    uint16_t *losses = &NEAR_AT(uint16_t, blow->losses_at);
    blow->damage = sub32(blow->damage, strength);
    ships--;
    blow->torpedoes--;
    if ((*losses & MOST_LOSSES) < MOST_LOSSES) (*losses)++;
  }
  return ships;
}
/* Some ships are destroyed, the ones that were damaged before first; the rest of the damage is spread over all others. */
static void hit_ships(uint32_t token_at, struct BattleHit *hit, struct Blow *blow, int32_t strength)
{
  enum { WAS_HIT = 32768, MOST_DAMAGE = 499 };
  struct BattleToken *token = token_of(token_at);
  uint16_t slot = token->design_slot, before = token->damage;
  if (tactic_of(token) == TACTIC_DISENGAGE_IF_CHALLENGED) {
    token->tactic_and_role = (uint8_t)(token->tactic_and_role & ~TOKEN_TACTIC_MASK);
    token->flags = (uint16_t)((token->flags & ~BATTLE_TOKEN_MOVES_MASK) | TOKEN_ESCAPE_IN_7);
  }
  uint32_t fleet_at = CALL(fleet_by_id, token->object_id);
  int16_t ships = (int16_t)token->ship_count, damaged = 0;
  int32_t old_points = 0;
  if (before >> DAMAGE_SHIFT != 0) {
    damaged = (int16_t)percent_of(ships, before & DAMAGE_PERCENT_MASK);
    if (damaged == 0) damaged = 1;
    old_points = damage_points(before, strength);
    if (old_points == 0) old_points = 1;
  }
  blow->losses_at = (uint16_t)(g_battle_losses_at + (token->owner * FLEET_DESIGN_SLOTS + slot) * sizeof(uint16_t));
  NEAR_AT(uint16_t, blow->losses_at) |= WAS_HIT;
  if (damaged != 0) {
    int16_t whole = (int16_t)(ships - damaged);
    damaged = destroy_ships(blow, damaged, sub32(strength, old_points));
    ships = (int16_t)(damaged + whole);
  }
  ships = destroy_ships(blow, ships, strength);
  if (blow->torpedoes <= 0) blow->damage = 0;

  uint16_t percent = 0;
  int16_t part = 0;
  if (blow->damage != 0 && ships != 0) {
    if (damaged != 0) blow->damage = add32(blow->damage, sub32(add32(mul32(damaged, old_points), ships), 1));
    int32_t each = idiv32(blow->damage, ships);
    if (each == 0) each = 1;
    part = (int16_t)idiv32(sub32(add32(mul32(each, WHOLE_SHIP), strength), 1), strength);
    if (part == 0) part = 1;
    percent = PERCENT;
  } else if (damaged != 0) {
    percent = (uint16_t)idiv32(sub32(add32(mul32(PERCENT, damaged), ships), 1), ships);
    part = (int16_t)(token->damage >> DAMAGE_SHIFT);
  }
  hit->killed = (uint16_t)(token->ship_count - ships);
  if (hit->killed != 0) CALL(lose_ships, ARG32(token_at), hit->killed, slot, ARG32(fleet_at), 1);
  if (ships != 0) {
    if (part > MOST_DAMAGE) part = MOST_DAMAGE;
    token->damage = with_percent((uint16_t)((uint16_t)part << DAMAGE_SHIFT), percent);
    FAR_AT(struct Fleet, fleet_at)->damage[slot] = token->damage;
    blow->damage = 0;
  }
  hit->damage = token->damage;
}

/* hit_token: damage a token, its shields first, and record what happens.
 * Tag: 30:0x5234 FUN_10e8_5234, FAR CDECL (token: far pointer, its number, near pointer to the damage, more damage that goes past the shields, BATTLE_HIT_
 * effects, whether only shields are hit, near pointer to the number of torpedoes or 0); AX = 0 when a beam against shields finds none.
 * The damage and the torpedoes become what is left of them. */
DECOMP(30, 0x5234, hit_token, FAR_CDECL)
uint16_t hit_token(uint32_t token_at, uint16_t number, uint16_t damage_at, int32_t hull_damage, uint16_t effects, uint16_t only_shields, uint16_t torpedoes_at)
{
  enum { FRAME = 36, NO_LIMIT = 2147483647 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct BattleToken *token = token_of(token_at);
  struct BattleHit *hit = FAR_AT(struct BattleHit, g_battles_end);
  struct Blow blow = {.damage = NEAR_AT(int32_ua, damage_at)};
  *hit = (struct BattleHit){.stack = (uint8_t)number, .effects = (uint8_t)effects};
  if (token->shields != 0) {
    blow.damage = hit_shields(token, hit, blow.damage);
  } else if (only_shields != 0) {
    FRAME_LEAVE();
    return 0;
  }
  if ((blow.damage == 0 || only_shields != 0) && hull_damage == 0) {
    hit->damage = token->damage;
    if ((hit->effects & BATTLE_HIT_TORPEDO) != 0) hit->effects |= BATTLE_HIT_ALL_DEFLECTED | BATTLE_HIT_SOME_DEFLECTED;
  } else {
    blow.torpedoes = torpedoes_at != 0 ? NEAR_AT(int32_ua, torpedoes_at) : NO_LIMIT;
    blow.damage = add32(blow.damage, hull_damage);
    int32_t strength = FAR_AT(struct ShipDesign, CALL(token_design, ARG32(token_at)))->strength;
    if (token->kind == BATTLE_TOKEN_STARBASE) {
      hit_starbase(token, hit, blow.damage, strength);
      blow.damage = 0;
    } else {
      hit_ships(token_at, hit, &blow, strength);
      blow.damage = blow.damage > hull_damage ? sub32(blow.damage, hull_damage) : 0;
      if (torpedoes_at != 0) NEAR_AT(int32_ua, torpedoes_at) = blow.torpedoes;
    }
  }
  NEAR_AT(int32_ua, damage_at) = blow.damage;
  g_battles_end = further(g_battles_end, sizeof *hit);
  FRAME_LEAVE();
  return 1;
}

/* ---- A whole battle --------------------------------------------------------------------------------------------------------------------------------- */

/* steps_in_round: how many squares a token moves in a round. Its battle speed counts quarters of a square; the odd quarters are spread over the rounds.
 * Tag: 30:0x5872 FUN_10e8_5872, FAR CDECL (battle speed, round from 0 on); AX = the steps. */
DECOMP(30, 0x5872, steps_in_round, FAR_CDECL)
uint16_t steps_in_round(uint16_t speed, uint16_t round)
{
  enum { QUARTERS = 3, WHOLE_SHIFT = 2 };
  uint16_t steps = (uint16_t)(speed + 2) >> WHOLE_SHIFT, turn = round & QUARTERS;
  switch (speed & QUARTERS) {
    case 0: return (uint16_t)(steps + ((round & 1) == 0));
    case 1: return (uint16_t)(steps + (turn != 2));
    case QUARTERS: return (uint16_t)(steps + (turn == 0));
    default: return steps;
  }
}

/* The lost ships of each design of each player (a word: how many, and LOSS_ bits) and the initiatives of the weapons are in the frame of fight_battle, because
 * the functions that fire get near pointers to them. */
enum { LOSS_COUNT_MASK = 8191, LOSS_REMAINS = 16384 /* some ships of the design are left */, LOSS_WAS_HIT = 32768 };
enum {
  BATTLE_FRAME = 622, LOSSES_AT = -616, LOSS_ENTRIES = 256, INITIATIVES_AT = -104, INITIATIVES = 64, FIRST_INITIATIVE_AT = -26, LAST_INITIATIVE_AT = -24,
  BATTLE_CATCH_AT = -20, SAVED_CATCH_AT = -2, LAST_TOKEN_AT = -10
};
/* The number of the last token that was looked at has its place in the frame too: choose_battle_sides, which runs next at the same place of the stack, reads what is
 * left of it as the number of a player (see LAST_PLAYER_AT). */
static void set_last_token(int16_t n) { BP_LOCAL(int16_t, LAST_TOKEN_AT) = n; }
enum { SPECIAL_PARTS = 13 /* bits of Player.special_parts */ };
enum { STARBASE_FOUGHT = 16384 /* Planet.driver_target */, RECORDINGS_SIZE = 65480, END_OF_RECORDINGS = 65535 };

/* What fight_battle knows of the battle. */
struct Fight {
  uint16_t enemies_at; /* near pointer: for each player a bit for every player that will be attacked */
  uint16_t round;
};

static uint32_t next_in_ring(uint32_t first, uint32_t fleet_at)
{
  uint32_t next = next_fleet(fleet_at);
  return next == first ? 0 : next;
}
static uint16_t attacked_by(const struct Fight *fight, uint16_t player) { return NEAR_AT(uint16_ua, (uint16_t)(fight->enemies_at + player * sizeof(uint16_t))); }
static bool is_alive(const struct BattleToken *token) { return (token->flags & BATTLE_TOKEN_ALIVE) != 0; }
static bool at_most_one(uint16_t players) { return (players & (uint16_t)(players - 1)) == 0; }

static uint16_t players_alive(void)
{
  uint16_t players = 0;
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    const struct BattleToken *token = token_of(token_number(n));
    if (is_alive(token)) players |= player_bit(token->owner);
  }
  return players;
}

/* The ships of the fleets, and the designs they are of. */
static uint16_t count_ships(uint32_t first, uint16_t *designs)
{
  uint16_t ships = 0;
  uint16_ua *losses = &BP_LOCAL(uint16_ua, LOSSES_AT);
  for (uint32_t at = first; at != 0; at = next_in_ring(first, at)) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
      if ((int16_t)fleet->ship_count[slot] <= 0) continue;
      ships = (uint16_t)(ships + fleet->ship_count[slot]);
      losses[fleet->owner * FLEET_DESIGN_SLOTS + slot] = 1;
    }
  }
  *designs = 0;
  for (uint16_t n = 0; n < LOSS_ENTRIES; n++) {
    *designs = (uint16_t)(*designs + (losses[n] != 0));
    losses[n] = 0;
  }
  return ships;
}

/* A round begins: shields that regenerate grow, and each token gets its steps. The result is the players that are left; with one there is no round. */
static uint16_t begin_round(uint16_t round)
{
  uint16_t players = 0;
  set_last_token((int16_t)g_battle_token_count);
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    struct BattleToken *token = token_of(token_number(n));
    if (!is_alive(token)) continue;
    players |= player_bit(token->owner);
    token->speed &= TOKEN_LOW_NIBBLE;
    if (round == 0 || token->shields == 0) continue;
    if (CALL16(race_has_trait, race_of(token->owner), RACE_TRAIT_REGENERATING_SHIELDS) != 0) CALL(restore_token_shields, ARG32(token_number(n)));
  }
  if (at_most_one(players)) return players;
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    struct BattleToken *token = token_of(token_number(n));
    if (!is_alive(token)) continue;
    uint16_t steps = token->kind == BATTLE_TOKEN_STARBASE ? 0 : CALL16(steps_in_round, token->speed & TOKEN_LOW_NIBBLE, round);
    token->flags = (uint16_t)((token->flags & ((1 << BATTLE_TOKEN_STEPS_SHIFT) - 1)) | steps << BATTLE_TOKEN_STEPS_SHIFT);
  }
  return players;
}

/* A new step in the recording. Its square is not set. */
static struct BattleStep *add_step(int16_t n, uint16_t round)
{
  struct BattleStep *step = FAR_AT(struct BattleStep, g_battles_end);
  g_battles_end = further(g_battles_end, sizeof *step);
  step->stack = step->target = (uint8_t)n;
  step->hit_count = 0;
  step->round_and_moves = with_high((uint8_t)(round & TOKEN_LOW_NIBBLE), token_of(token_number(n))->flags >> BATTLE_TOKEN_MOVES_SHIFT & TOKEN_LOW_NIBBLE);
  return step;
}
static void drop_step(void) { g_battles_end = further(g_battles_end, (uint16_t)-(int16_t)sizeof(struct BattleStep)); }

/* One step of a token. A token that disengages leaves the battle when it has made enough moves. */
static void take_step(const struct Fight *fight, int16_t n, uint16_t steps)
{
  uint32_t token_at = token_number(n);
  struct BattleToken *token = token_of(token_at);
  struct BattleStep *step = add_step(n, fight->round);
  uint16_t old_square = token->square;
  if (tactic_of(token) == 0) {
    old_square = NO_SQUARE;
    if ((token->flags & BATTLE_TOKEN_MOVES_MASK) == 0) {
      step->square = NO_SQUARE;
      token->flags &= (uint16_t)~BATTLE_TOKEN_ALIVE;
      return;
    }
    token->flags = (uint16_t)(token->flags - (1 << BATTLE_TOKEN_MOVES_SHIFT));
  }
  CALL(move_token, ARG32(token_at), steps, attacked_by(fight, token->owner));
  token->flags = (uint16_t)(token->flags - (1 << BATTLE_TOKEN_STEPS_SHIFT));
  bool same_square = token->square == old_square && token->first_initiative != (uint8_t)NO_WEAPON;
  if (token->kind == BATTLE_TOKEN_STARBASE || same_square) drop_step();
  else step->square = token->square;
}

/* The mass that decides who moves first: its luck in this round makes it up to 14 percent more or less. */
static uint16_t lucky_mass(const struct BattleToken *token)
{
  enum { MEAN_LUCK = 7 };
  int32_t luck = ((token->flags & BATTLE_TOKEN_LUCK_MASK) >> BATTLE_TOKEN_LUCK_SHIFT) - MEAN_LUCK;
  return (uint16_t)(token->mass + idiv32(token->mass * luck * 2, PERCENT));
}
/* The tokens move in three passes, the heaviest first. In the first pass only those with three steps move, in the last one all that have any. */
static void move_tokens(const struct Fight *fight)
{
  enum { MOST_STEPS = 3, STARBASE_MASS = 65535, MORE_THAN_ANY = 30000 };
  for (uint16_t steps = MOST_STEPS; steps > 0; steps--) {
    uint16_t mass = MORE_THAN_ANY;
    do {
      uint16_t next_mass = 0;
      for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
        const struct BattleToken *token = token_of(token_number(n));
        if (!is_alive(token) || token->mass == STARBASE_MASS) continue;
        uint16_t this_mass = lucky_mass(token);
        if (this_mass > next_mass && this_mass < mass && CALL16(steps_in_round, token->speed & TOKEN_LOW_NIBBLE, fight->round) != 0) next_mass = this_mass;
        if (this_mass == mass && steps_left(token) >= steps) take_step(fight, n, steps);
      }
      mass = next_mass;
    } while (mass != 0);
  }
}

/* After the moves every token gets new luck. The result is the players that are left and still have somebody to attack. */
static uint16_t players_with_enemies(const struct Fight *fight)
{
  enum { LUCK = 15 };
  for (int16_t n = 0; n < (int16_t)g_battle_token_count; n++) {
    struct BattleToken *token = token_of(token_number(n));
    if (!is_alive(token)) continue;
    uint16_t luck = roll(LUCK);
    token->flags = (uint16_t)((token->flags & ~BATTLE_TOKEN_LUCK_MASK) | luck << BATTLE_TOKEN_LUCK_SHIFT);
  }
  uint16_t players = players_alive();
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++)
    if ((players & player_bit(player)) != 0 && (attacked_by(fight, player) & players) == 0) players &= (uint16_t)~player_bit(player);
  return players;
}

/* All weapons fire, those with the highest initiative first. The result is the players that are left. */
static uint16_t fire_all(const struct Fight *fight, uint16_t players)
{
  int16_t first = BP_LOCAL(int16_t, FIRST_INITIATIVE_AT);
  for (int16_t initiative = BP_LOCAL(int16_t, LAST_INITIATIVE_AT); initiative >= first; initiative--) {
    if (BP_LOCAL(uint8_t, INITIATIVES_AT + initiative) == 0) continue;
    int16_t n = (int16_t)(g_battle_token_count - 1);
    for (; n >= 0; n--) {
      struct BattleToken *token = token_of(token_number(n));
      if (token->first_initiative > initiative || token->last_initiative < initiative) continue;
      players = players_alive();
      if (at_most_one(players)) break;
      if (!is_alive(token)) continue;
      uint32_t step_at = g_battles_end;
      add_step(n, fight->round)->square = token->square;
      if (CALL16(fire_weapons, n, initiative, ARG32(step_at), attacked_by(fight, token->owner)) == 0) drop_step();
      else token->flags &= (uint16_t)~BATTLE_TOKEN_ROUND_BIT;
    }
    set_last_token(n);
  }
  return players;
}

/* Sixteen rounds, or fewer when nobody is left to fight. */
static void fight_rounds(struct Fight *fight)
{
  enum { ROUNDS = 16 };
  for (fight->round = 0; fight->round < ROUNDS; fight->round++) {
    if (at_most_one(begin_round(fight->round))) return;
    move_tokens(fight);
    uint16_t players = players_with_enemies(fight);
    if (at_most_one(players) || at_most_one(fire_all(fight, players))) return;
  }
}

/* The recording was made in a block of its own. It goes behind the others; when it has no room there, that block becomes the one for the next recordings. */
static void keep_recording(uint32_t recording_at, uint32_t others_end)
{
  uint16_t size = FAR_AT(struct BattleRecord, recording_at)->size;
  if (size > (uint32_t)RECORDINGS_SIZE - FP_OFF(others_end)) {
    *FAR_AT(uint16_ua, others_end) = END_OF_RECORDINGS;
    g_battles_of_turn = 0;
    return;
  }
  CALL(crt_far_memmove, ARG32(others_end), ARG32(recording_at), size);
  g_battles_end = further(others_end, size);
}

/* fight_battle: fight a whole battle at one place, record it, and tell the players about it.
 * Tag: 30:0x58c0 FUN_10e8_58c0, FAR CDECL (fleet: far pointer to the first one of the ring, players that take part, near pointer to the players that each
 * one attacks, a bit for each player that takes part, a bit for each onlooker); AX = 1, or 0xffff when there is no memory for the recordings.
 * When it makes the blocks for the recordings, the catch point stays in its frame afterwards. */
DECOMP(30, 0x58c0, fight_battle, FAR_CDECL)
uint16_t fight_battle(uint32_t fleet_at, uint16_t sides, uint16_t enemies_at, uint16_t players, uint16_t onlookers)
{
  enum { BLOCKS = 2, BATTLES_HEAP = 11, FAILED = 65535 };
  FRAME_ENTER_REGS(BATTLE_FRAME, 2);
  for (uint16_t block = 0; block < BLOCKS; block++) {
    if ((block == 0 ? g_battles : g_battles_of_turn) != 0) continue;
    BP_LOCAL(uint16_t, SAVED_CATCH_AT) = g_catch_buffer;
    g_catch_buffer = bp_near(BATTLE_CATCH_AT);
    if (CATCH_ERRORS(g_catch_buffer)) {
      g_catch_buffer = BP_LOCAL(uint16_t, SAVED_CATCH_AT);
      FRAME_LEAVE();
      return FAILED;
    }
    uint32_t made = CALL(heap_alloc, RECORDINGS_SIZE, BATTLES_HEAP);
    if (block == 0) g_battles = g_battles_end = made;
    else g_battles_of_turn = made;
  }

  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint32_t others_end = g_battles_end, recording_at = g_battles_of_turn;
  struct BattleRecord *recording = FAR_AT(struct BattleRecord, recording_at);
  g_battles_end = further(recording_at, sizeof *recording);
  g_battle_losses_at = bp_near(LOSSES_AT);
  memset(&BP_LOCAL(uint8_t, LOSSES_AT), 0, LOSS_ENTRIES * sizeof(uint16_t));
  memset(&BP_LOCAL(uint8_t, INITIATIVES_AT), 0, INITIATIVES);
  memset(token_of(g_battle_tokens), 0, (MOST_TOKENS + 1) * sizeof(struct BattleToken));
  memset(g_loot_part_chances, 0, SPECIAL_PARTS);
  memset(g_loot_tech_levels, 0, TECH_FIELD_COUNT);
  g_battle_salvage = 0;
  g_battle_token_count = 0;
  g_battle_starbase_destroyed = g_battle_starbase_damaged = 0;

  uint16_t designs, ships = count_ships(fleet_at, &designs);
  if (fleet->planet_id != FLEET_IN_DEEP_SPACE) {
    struct Planet *planet = FAR_AT(struct Planet, CALL(planet_by_id, fleet->planet_id));
    if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 && (players & player_bit(planet->owner)) != 0) {
      designs++;
      ships++;
      planet->driver_target |= STARBASE_FOUGHT;
    }
  }
  CALL(create_battle_tokens, ARG32(fleet_at), (uint16_t)((int16_t)((sides - 1) * sides) / 2), players, bp_near(INITIATIVES_AT), bp_near(FIRST_INITIATIVE_AT),
       bp_near(LAST_INITIATIVE_AT));
  recording->side_count = (uint8_t)sides;
  recording->token_count = (uint8_t)g_battle_token_count;
  recording->planet_id = fleet->planet_id;
  recording->xy = fleet->xy;
  recording->id = g_next_battle_id++;

  struct Fight fight = {.enemies_at = enemies_at};
  fight_rounds(&fight);
  recording->size = (uint16_t)(FP_OFF(g_battles_end) - FP_OFF(recording_at));
  CALL(report_battle, ARG32(fleet_at), sides, recording->id, bp_near(LOSSES_AT), players, ships, designs, onlookers);
  recording->players = players;
  keep_recording(recording_at, others_end);
  FRAME_LEAVE();
  return 1;
}

/* ---- After a battle --------------------------------------------------------------------------------------------------------------------------------- */

/* The messages about battles. \n is the place, \z a design and \l another race. */
enum {
  MSG_BATTLE = 126, MSG_ALTERNATE_LOST_MANY = 141, MSG_ALTERNATE_LOST = 142, MSG_ALTERNATE_DESTROYED = 324,
  MSG_ONE_AGAINST_ONE = 145, MSG_DESIGN_AGAINST_DESIGN = 150 /* each is the first of five, see report_duel */,
  MSG_WON = 155, MSG_LOST = 156, MSG_WON_WITH_LOSSES = 157, MSG_LOST_WITH_KILLS = 158, MSG_BOTH_REMAIN = 159,
  MSG_BEAT_ONE = 160, MSG_ONE_LOST = 161, MSG_BEAT_ONE_WITH_LOSSES = 162, MSG_ONE_LOST_WITH_KILLS = 163,
  MSG_MANY_WON = 164, MSG_MANY_WON_WITH_LOSSES = 165, MSG_MANY_LOST = 166, MSG_MANY_LOST_WITH_KILLS = 167, MSG_MANY_REMAIN = 168,
  MSG_ONE_BEAT_ALL = 275, MSG_LOST_TO_ONE = 276, MSG_ONE_REMAINS = 277, MSG_REMAIN_AGAINST_ONE = 278,
  MSG_WRECKAGE = 239, MSG_WRECKAGE_IN_ORBIT = 240, MSG_WRECKAGE_BY_FLEET = 241, MSG_COLONY_SAW_BATTLE = 249, MSG_FLEET_SAW_BATTLE = 250, MSG_LEFT_OUT = 384
};
enum { ABOUT_THE_BATTLE = 16384 /* with the number of its recording */, ABOUT_THE_FLEET = 32768 /* with its number */, NO_MESSAGE = 65535 };

/* The first field in some tries in which the wreck is ahead of the player, or -1. */
static int16_t better_field(const struct Player *player)
{
  for (uint16_t tries = 0; tries < TECH_FIELD_COUNT; tries++) {
    uint16_t field = roll(TECH_FIELD_COUNT);
    if (player->tech_levels[field] < g_loot_tech_levels[field]) return (int16_t)field;
  }
  return -1;
}
/* The first special part in some tries that the player lacks and finds, or -1. */
static int16_t part_in_wreck(const struct Player *player)
{
  for (uint16_t tries = 0; tries < SPECIAL_PARTS; tries++) {
    uint16_t part = roll(SPECIAL_PARTS);
    uint8_t chance = g_loot_part_chances[part];
    if (chance != 0 && (player->special_parts & 1 << part) == 0 && roll(PERCENT) < chance) return (int16_t)part;
  }
  return -1;
}

/* learn_from_wreckage: with some luck a player learns from destroyed or scrapped ships: a special part, or a part of a level in a field in which they are ahead.
 * Tag: 30:0x6112 FUN_10e8_6112, FAR CDECL (player, x and y of the place, message about the research or 0xffff for none, near pointer to a word or 0); AX = 0 for
 * nothing, field + 1, or -1 - part. Without a message the word gets the part as a message names it, or -2 for a field. Only once in a turn for each player.
 * The original gives a planetary device (part 10) a message about scrapped ships, because it adds the same number to all three messages of the Mystery Trader. */
DECOMP(30, 0x6112, learn_from_wreckage, FAR_CDECL)
int16_t learn_from_wreckage(uint16_t player, uint16_t x, uint16_t y, uint16_t message, uint16_t out_at)
{
  enum { FRAME = 12, PART_NAME_AT = -8, TURN_FLAGS_MASK = 7, HAS_LEARNED = 8, FROM_WRECKAGE = 47, RESEARCH = 65534, SLOW_RESEARCH = 2 /* g_game_flags */ };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Player *row = player_row(player);
  int16_t part = -1, field = -1, result = 0;
  if ((row->turn_flags & ~TURN_FLAGS_MASK) == 0 && roll(PERCENT) >= PERCENT / 2) {
    part = part_in_wreck(row);
    if (part < 0) field = better_field(row);
  }
  if (part >= 0) {
    uint16_t trader_message = CALL16(learn_special_part, 1 << part, player, bp_near(PART_NAME_AT));
    uint16_t name = BP_LOCAL(uint16_t, PART_NAME_AT);
    if (message != NO_MESSAGE) CALL(add_message_two_values, player, trader_message + FROM_WRECKAGE, name, x, y);
    else if (out_at != 0) NEAR_AT(uint16_ua, out_at) = name;
    result = (int16_t)(-1 - part);
  } else if (field >= 0) {
    int32_t cost = (int32_t)CALL(research_level_cost, field, row->tech_levels[field] + 1, player);
    bool slow = (g_game_flags & SLOW_RESEARCH) != 0;
    if (slow) cost >>= 1;
    row->tech_progress[field] += (uint32_t)cost;
    if (message != NO_MESSAGE) {
      if (slow) cost = add32(cost, cost);
      CALL(add_message, player, message, RESEARCH, x, y, field, ARG32(cost), 0, 0);
    } else if (out_at != 0) {
      NEAR_AT(uint16_ua, out_at) = RESEARCH;
    }
    result = (int16_t)(field + 1);
  }
  if (result != 0) row->turn_flags = (uint16_t)((row->turn_flags & TURN_FLAGS_MASK) | HAS_LEARNED);
  FRAME_LEAVE();
  return result;
}

/* What report_battle knows. */
struct Report {
  uint32_t first;           /* the first fleet of the ring of fleets at this place */
  uint16_t sides, ships, designs, id;
  uint16_t losses_at;       /* near pointer to the table of the lost ships */
  uint16_t x, y;            /* of the place, or 0xffff and the number of the planet */
  uint32_t planet_at;       /* or 0 */
  uint16_t starbase_owner;  /* or OWNER_NONE */
  uint16_t starbase_design;
  uint32_t colonists;       /* that died with the starbase of an Alternate Reality race */
  uint16_t player;          /* who gets the messages */
  uint16_t mine_at;         /* near pointer to the losses of the last design of the player, or 0: a starbase has no losses in the table */
  uint16_t theirs_at;       /* the same for the others */
  uint16_t opponent;        /* a player, as a message names a race */
};
static uint16_t loss_at(uint16_t at) { return NEAR_AT(uint16_ua, at); }
static void tell(const struct Report *report, uint16_t message, uint16_t a, uint16_t b, uint16_t c, uint16_t d, uint16_t e)
{
  CALL(add_message, report->player, message, report->id | ABOUT_THE_BATTLE, report->x, report->y, a, b, c, d, e);
}
static void learn(const struct Report *report, uint16_t message) { CALL(learn_from_wreckage, report->player, report->x, report->y, message, 0); }
/* Wreckage near a planet is for its owner. */
static bool may_take_wreckage(const struct Report *report)
{
  if (report->planet_at == 0) return true;
  uint16_t owner = FAR_AT(struct Planet, report->planet_at)->owner;
  return owner == OWNER_NONE || owner == report->player;
}

/* A design as a message names it: its slot, or 16 and more for a starbase, and its owner. */
enum { DESIGN_OWNER_SHIFT = 5, STARBASE_DESIGNS = 16 };
static uint16_t starbase_name(const struct Report *report)
{
  return (uint16_t)(report->starbase_owner << DESIGN_OWNER_SHIFT | (report->starbase_design + STARBASE_DESIGNS));
}
static uint16_t design_name(const struct Report *report, uint16_t at)
{
  enum { SLOT_MASK = 15, OWNER_MASK = 240 };
  if (at == 0) return starbase_name(report);
  uint16_t number = (uint16_t)((int16_t)(at - report->losses_at) >> 1);
  return (uint16_t)((number & OWNER_MASK) << 1 | (number & SLOT_MASK));
}

/* The entries in the table of the player and of the others. */
static void find_designs(struct Report *report)
{
  for (uint16_t n = 0; n < LOSS_ENTRIES; n++) {
    uint16_t at = (uint16_t)(report->losses_at + n * sizeof(uint16_t));
    if (loss_at(at) == 0) continue;
    if (n / FLEET_DESIGN_SLOTS == report->player) report->mine_at = at;
    else report->theirs_at = at;
  }
}

/* What happened to the ships of a design, or to the starbase (0). */
static bool was_destroyed(uint16_t at, bool one_ship)
{
  enum { ANY_LOST = 16383 };
  if (at == 0) return g_battle_starbase_destroyed != 0;
  return one_ship ? (loss_at(at) & ANY_LOST) != 0 : (loss_at(at) & LOSS_REMAINS) == 0;
}
static bool was_damaged(uint16_t at) { return at == 0 ? g_battle_starbase_damaged != 0 : (loss_at(at) & LOSS_WAS_HIT) != 0; }

/* The ships of a design that a fleet still has, at the place in the table. */
static uint16_t ships_left(const struct Report *report, uint32_t fleet_at, uint16_t at)
{
  uint16_t row = (uint16_t)(FAR_AT(struct Fleet, fleet_at)->owner * FLEET_DESIGN_SLOTS * sizeof(uint16_t));
  uint16_t column = (uint16_t)(((at - report->losses_at) & ~1) - row);
  return *FAR_AT(uint16_ua, further(fleet_at, (uint16_t)(offsetof(struct Fleet, ship_count) + column)));
}

/* The message to a player when both sides had one ship, or one design. */
static void report_duel(struct Report *report, bool one_ship)
{
  enum { WON = 0, LOST = 1, WON_DAMAGED = 2, LOST_BUT_HIT = 3, UNDECIDED = 4 };
  report->mine_at = report->theirs_at = 0;
  find_designs(report);
  uint16_t mine = report->mine_at, theirs = report->theirs_at;
  bool lost = was_destroyed(mine, one_ship);
  uint16_t outcome = UNDECIDED;
  if (lost) outcome = was_damaged(theirs) ? LOST_BUT_HIT : LOST;
  else if (was_destroyed(theirs, one_ship)) outcome = was_damaged(mine) ? WON_DAMAGED : WON;
  if (one_ship) {
    tell(report, MSG_ONE_AGAINST_ONE + outcome, design_name(report, mine), design_name(report, theirs), 0, 0, 0);
  } else {
    uint16_t my_ships = mine == 0 ? 1 : loss_at(mine) & LOSS_COUNT_MASK, their_ships = theirs == 0 ? 1 : loss_at(theirs) & LOSS_COUNT_MASK;
    for (uint32_t at = report->first; at != 0; at = next_in_ring(report->first, at)) {
      const struct Fleet *fleet = FAR_AT(struct Fleet, at);
      if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
      if (fleet->owner == report->player && mine != 0) my_ships = (uint16_t)(my_ships + ships_left(report, at, mine));
      else if (theirs != 0) their_ships = (uint16_t)(their_ships + ships_left(report, at, theirs));
    }
    tell(report, MSG_DESIGN_AGAINST_DESIGN + outcome, design_name(report, mine), my_ships, design_name(report, theirs), their_ships, 0);
  }
  if (!lost && may_take_wreckage(report)) learn(report, MSG_WRECKAGE);
}

/* The ships and starbases of the player and of all others, before the battle, and those they lost. */
struct Score { uint16_t mine, my_lost, theirs, their_lost; };
static struct Score count_losses(struct Report *report)
{
  enum { A_RACE = 48 /* marks the number of a player in a message */ };
  struct Score score = {0};
  find_designs(report);
  for (uint16_t n = 0; n < LOSS_ENTRIES; n++) {
    uint16_t loss = loss_at((uint16_t)(report->losses_at + n * sizeof(uint16_t))), owner = n / FLEET_DESIGN_SLOTS;
    if (owner == report->player) {
      score.my_lost = (uint16_t)(score.my_lost + (loss & LOSS_COUNT_MASK));
    } else if (loss != 0) {
      score.their_lost = (uint16_t)(score.their_lost + (loss & LOSS_COUNT_MASK));
      report->opponent = owner;
    }
  }
  report->opponent |= A_RACE;
  score.mine = score.my_lost;
  score.theirs = score.their_lost;
  for (uint32_t at = report->first; at != 0; at = next_in_ring(report->first, at)) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    uint16_t *side = fleet->owner == report->player ? &score.mine : &score.theirs;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) *side = (uint16_t)(*side + fleet->ship_count[slot]);
  }
  if (report->starbase_owner == OWNER_NONE) return score;
  bool mine = report->starbase_owner == report->player;
  if (mine) score.mine++;
  else score.theirs++;
  if (g_battle_starbase_destroyed != 0) {
    if (mine) score.my_lost++;
    else score.their_lost++;
  }
  if (!mine) report->opponent = report->starbase_owner | A_RACE;
  return score;
}

/* The message to a player about a battle of two sides. */
static void report_two_sides(struct Report *report, const struct Score *score)
{
  enum { PLAYER_MASK = 15 };
  uint16_t them = report->opponent;
  bool starbase_mine = report->starbase_owner == report->player, starbase_theirs = report->starbase_owner == (them & PLAYER_MASK);
  uint16_t my_design = score->mine == 1 ? design_name(report, starbase_mine ? 0 : report->mine_at) : 0;
  uint16_t their_design = score->theirs == 1 ? design_name(report, starbase_theirs ? 0 : report->theirs_at) : 0;
  if (score->theirs == score->their_lost) {
    if (score->their_lost == 1) {
      if (score->my_lost == 0) tell(report, MSG_BEAT_ONE, them, score->mine, their_design, 0, 0);
      else tell(report, MSG_BEAT_ONE_WITH_LOSSES, them, score->mine, their_design, score->my_lost, 0);
    } else if (score->my_lost != 0) {
      tell(report, MSG_WON_WITH_LOSSES, them, score->mine, score->my_lost, 0, 0);
    } else if (score->mine == 1) {
      tell(report, MSG_ONE_BEAT_ALL, them, my_design, score->their_lost, 0, 0);
    } else {
      tell(report, MSG_WON, them, score->mine, 0, 0, 0);
    }
  } else if (score->my_lost == score->mine) {
    if (score->my_lost == 1) {
      if (score->their_lost == 0) tell(report, MSG_ONE_LOST, them, my_design, score->theirs, 0, 0);
      else tell(report, MSG_ONE_LOST_WITH_KILLS, them, my_design, score->theirs, score->their_lost, 0);
    } else if (score->their_lost != 0) {
      tell(report, MSG_LOST_WITH_KILLS, them, score->theirs, score->their_lost, 0, 0);
    } else if (score->theirs == 1) {
      tell(report, MSG_LOST_TO_ONE, them, score->my_lost, their_design, 0, 0);
    } else {
      tell(report, MSG_LOST, them, score->theirs, 0, 0, 0);
    }
  } else if (score->mine == 1) {
    tell(report, MSG_ONE_REMAINS, them, my_design, score->theirs, score->their_lost, 0);
  } else if (score->theirs == 1) {
    tell(report, MSG_REMAIN_AGAINST_ONE, them, score->mine, their_design, score->my_lost, 0);
  } else {
    tell(report, MSG_BOTH_REMAIN, them, score->mine, score->theirs, score->my_lost, score->their_lost);
  }
  if (score->my_lost != score->mine && may_take_wreckage(report)) learn(report, MSG_WRECKAGE);
}

/* The message to a player about a battle of more than two sides. Here also a player who lost everything can find something in the wreckage. */
static void report_many_sides(const struct Report *report, const struct Score *score)
{
  uint16_t sides = report->sides;
  bool all_lost = score->my_lost == score->mine, all_killed = score->their_lost == score->theirs;
  if (score->my_lost == 0 && all_killed) tell(report, MSG_MANY_WON, sides, score->mine, 0, 0, 0);
  else if (score->my_lost != 0 && score->their_lost == 0 && all_lost) tell(report, MSG_MANY_LOST, sides, score->mine, score->theirs, 0, 0);
  else if (score->my_lost == 0 || score->their_lost == 0) tell(report, MSG_MANY_REMAIN, sides, score->my_lost, score->mine, score->their_lost, score->theirs);
  else if (all_killed) tell(report, MSG_MANY_WON_WITH_LOSSES, sides, score->my_lost, score->mine, 0, 0);
  else if (all_lost) tell(report, MSG_MANY_LOST_WITH_KILLS, sides, score->mine, score->theirs, score->their_lost, 0);
  else CALL(add_message_two_values, report->player, MSG_BATTLE, report->id | ABOUT_THE_BATTLE, report->x, report->y);
  if (may_take_wreckage(report)) learn(report, MSG_WRECKAGE);
}

/* The first fleet of a player that has some of the bits of Fleet.state_flags (0: any fleet), or 0. */
static uint32_t find_fleet(const struct Report *report, uint32_t state)
{
  for (uint32_t at = report->first; at != 0; at = next_in_ring(report->first, at)) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if (fleet->owner == report->player && (state == 0 || (fleet->state_flags & state) != 0)) return at;
  }
  return 0;
}
/* A player who did not fight, but has the planet or a fleet there.
 * The original looks for the number of the player in the bits of the onlookers, not for the bit of the player: some onlookers hear nothing. */
static void report_to_onlooker(const struct Report *report, uint16_t onlookers)
{
  const struct Planet *planet = report->planet_at == 0 ? NULL : FAR_AT(struct Planet, report->planet_at);
  if (planet != NULL && planet->owner == report->player) {
    CALL(add_message_two_values, report->player, MSG_COLONY_SAW_BATTLE, planet->id, planet->id, 0);
    learn(report, MSG_WRECKAGE_BY_FLEET);
    return;
  }
  uint32_t fleet_at = (onlookers & report->player) != 0 ? find_fleet(report, 0) : 0;
  if (fleet_at == 0) return;
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  CALL(add_message, report->player, MSG_FLEET_SAW_BATTLE, fleet->id | ABOUT_THE_FLEET, fleet->id, fleet->x, fleet->y, 0, 0, 0, 0);
  learn(report, MSG_WRECKAGE_IN_ORBIT);
}
/* A player with a fleet that had no room in the battle. */
static void report_left_out(const struct Report *report)
{
  uint32_t fleet_at = (g_battle_left_out_players & player_bit(report->player)) != 0 ? find_fleet(report, FLEET_STATE_LEFT_OUT) : 0;
  if (fleet_at != 0) CALL(add_message_two_values, report->player, MSG_LEFT_OUT, FAR_AT(struct Fleet, fleet_at)->id | ABOUT_THE_FLEET, report->x, report->y);
}

/* The colony of an Alternate Reality race is in its starbase and dies with it. */
static bool is_alternate(uint16_t player) { return CALL16(race_attribute, race_of(player), RACE_ATTR_PRIMARY_TRAIT) == PRIMARY_TRAIT_ALTERNATE_REALITY; }
static void report_lost_colony(const struct Report *report)
{
  enum { MANY = 1000 };
  uint16_t message = MSG_ALTERNATE_DESTROYED;
  if (report->starbase_owner == report->player) message = (int32_t)report->colonists > MANY ? MSG_ALTERNATE_LOST_MANY : MSG_ALTERNATE_LOST;
  tell(report, message, starbase_name(report), (uint16_t)report->colonists, (uint16_t)(report->colonists >> 16), 0, 0);
}
static void look_at_battle_planet(struct Report *report, uint16_t planet_id)
{
  report->planet_at = CALL(planet_by_id, planet_id);
  struct Planet *planet = FAR_AT(struct Planet, report->planet_at);
  report->opponent = planet->owner;
  if (planet->owner == OWNER_NONE) return;
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 || g_battle_starbase_destroyed != 0) {
    report->starbase_owner = planet->owner;
    report->starbase_design = planet->starbase_low & PLANET_STARBASE_DESIGN_MASK;
  }
  if (g_battle_starbase_destroyed != 0 && is_alternate(planet->owner)) {
    report->colonists = planet->surface_cargo[CARGO_COLONISTS];
    CALL(abandon_planet, ARG32(report->planet_at));
  }
}

/* report_battle: tell all players at the place how a battle ended, and let them search the wreckage.
 * Tag: 30:0x62bc FUN_10e8_62bc, FAR CDECL (fleet: far pointer to the first one of the ring, players that took part, number of the recording, near pointer to the
 * lost ships of each design, a bit for each player that took part, ships and designs that took part, a bit for each onlooker); no result. */
DECOMP(30, 0x62bc, report_battle, FAR_CDECL)
void report_battle(uint32_t fleet_at, uint16_t sides, uint16_t id, uint16_t losses_at, uint16_t players, uint16_t ships, uint16_t designs, uint16_t onlookers)
{
  enum { FRAME = 60 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *first = FAR_AT(struct Fleet, fleet_at);
  struct Report report = {.first = fleet_at, .sides = sides, .ships = ships, .designs = designs, .id = id, .losses_at = losses_at, .x = first->x, .y = first->y,
                          .starbase_owner = OWNER_NONE};
  if (first->planet_id != FLEET_IN_DEEP_SPACE) {
    report.x = FLEET_IN_DEEP_SPACE;
    report.y = first->planet_id;
    look_at_battle_planet(&report, first->planet_id);
  }
  for (uint32_t at = fleet_at; at != 0; at = next_in_ring(fleet_at, at)) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, at);
    if ((fleet->flags & FLEET_FLAG_EMPTY) != 0) continue;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++)
      if ((int16_t)fleet->ship_count[slot] > 0) NEAR_AT(uint16_ua, (uint16_t)(losses_at + (fleet->owner * FLEET_DESIGN_SLOTS + slot) * sizeof(uint16_t))) |= LOSS_REMAINS;
  }
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    report.player = player;
    if ((players & player_bit(player)) == 0) {
      report_to_onlooker(&report, onlookers);
      report_left_out(&report);
    } else if (g_battle_starbase_destroyed != 0 && is_alternate(report.starbase_owner)) {
      report_lost_colony(&report);
    } else if (sides == 2 && (ships == 2 || designs == 2)) {
      report_duel(&report, ships == 2);
    } else {
      struct Score score = count_losses(&report);
      if (sides == 2) {
        report_two_sides(&report, &score);
      } else {
        report_many_sides(&report, &score);
        report_left_out(&report);
      }
    }
  }
  FRAME_LEAVE();
}

/* ---- Bombs ------------------------------------------------------------------------------------------------------------------------------------------ */

/* plan_attacks_player: whether the battle plan of a fleet says that it attacks a certain player.
 * Tag: 30:0x6db6 FUN_10e8_6db6, FAR CDECL (fleet: far pointer, the other player); AX = 1 or 0. */
DECOMP(30, 0x6db6, plan_attacks_player, FAR_CDECL)
uint16_t plan_attacks_player(uint32_t fleet_at, uint16_t other)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  uint16_t who = plan_of(fleet->owner, fleet->battle_plan)->attack_who & PLAN_WHO_MASK;
  uint8_t relation = player_row(fleet->owner)->relations[other];
  switch (who) {
    case ATTACK_NOBODY: return 0;
    case ATTACK_ENEMIES: return relation == RELATION_ENEMY;
    case ATTACK_ENEMIES_AND_NEUTRALS: return relation != RELATION_FRIEND;
    case ATTACK_EVERYONE: return 1;
    default: return (uint16_t)(who - other) == ATTACK_ONE;
  }
}

/* The messages about bombs to the player who bombs and to the one who is bombed, for one fleet and for more. BOMBED_ is added to the KILLED ones. */
enum {
  MSG_BOMBS_KILLED = 96, MSG_FLEETS_KILLED = 358, MSG_KILLED_BY_BOMBS = 106, MSG_KILLED_BY_FLEETS = 368,
  MSG_BOMBS_KILLED_ALL = 143, MSG_FLEETS_KILLED_ALL = 380, MSG_ALL_KILLED_BY_BOMBS = 144, MSG_ALL_KILLED_BY_FLEETS = 381,
  MSG_RETRO_BOMBED = 302, MSG_FLEETS_RETRO_BOMBED = 378, MSG_RETRO_BOMBED_BY_FLEETS = 379,
  BOMBED_INSTALLATIONS = 1, BOMBED_PEOPLE_TOO = 2, BOMBS_WERE_STOPPED = 5
};
enum { DS_HALF = 8196, DS_ONE = 8204, DS_TEN_THOUSAND = 8212 /* a float */ };

/* The fleets of one player bomb a planet. */
struct Raid {
  const struct Fleet *fleet;
  struct Planet *planet;
  float leaks, smart_leaks;                         /* the part of the bombs that the defenses let through */
  bool many;                                        /* more than one fleet */
  int32_t normal, smart;                            /* the colonists that the bombs kill, in thousandths */
  int32_t least;                                    /* but at least so many, in hundreds */
  int32_t installations;                            /* that the bombs destroy */
  int32_t people, defenses, factories, mines;       /* what is lost */
};

/* A double of the data segment. */
static Fp80 double_at(uint16_t at)
{
  double value;
  memcpy(&value, LINN(at), sizeof value);
  return fp80_from_f64(value);
}
static Fp80 stopped_part(const struct Raid *raid) { return fp80_sub(fp80_from_i32(1), fp80_from_f32(raid->leaks)); }
static Fp80 half(void) { return double_at(DS_HALF); }
static int32_t what_leaks(int32_t bombs, float leaks)
{
  return bombs <= 0 ? bombs : fp80_to_i32_ftol(fp80_add(fp80_mul(fp80_from_i32(bombs), fp80_from_f32(leaks)), half()));
}
/* The defenses stop some of the bombs. Those against installations meet half of the defenses. */
static void pass_defenses(struct Raid *raid)
{
  raid->normal = what_leaks(raid->normal, raid->leaks);
  raid->least = what_leaks(raid->least, raid->leaks);
  raid->smart = what_leaks(raid->smart, raid->smart_leaks);
  if (raid->installations <= 0) return;
  Fp80 part = fp80_sub(double_at(DS_ONE), fp80_mul(stopped_part(raid), half()));
  raid->installations = fp80_to_i32_ftol(fp80_add(fp80_imul_i32(part, raid->installations), half()));
}

/* The installations of one kind that are hit: their share of all of them, where a fraction is a chance of one more. */
static int32_t share_of_bombs(int32_t count, int32_t bombs, int32_t total)
{
  int32_t product = mul32(count, bombs), lost = idiv32(product, total), rest = sub32(product, mul32(lost, total));
  if (rest > 0 && (int16_t)roll((uint16_t)total) < rest) lost++;
  return lost > count ? count : lost;
}
static void bomb_installations(struct Raid *raid)
{
  int32_t mines = (int32_t)((raid->planet->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT);
  int32_t factories = (int32_t)(raid->planet->installations >> PLANET_FACTORIES_SHIFT), defenses = (int32_t)(raid->planet->installations_2 & PLANET_DEFENSES_MASK);
  int32_t total = mines + factories + defenses;
  if (raid->installations <= 0 || total <= 0) return;
  raid->factories = share_of_bombs(factories, raid->installations, total);
  raid->defenses = share_of_bombs(defenses, raid->installations, total);
  raid->mines = sub32(sub32(raid->installations, raid->defenses), raid->factories);
  if (raid->mines > mines) raid->mines = mines;
}
/* Smart bombs leave somebody alive; the others then kill a part of the rest. */
static void bomb_people(struct Raid *raid)
{
  enum { THOUSAND = 1000 };
  int32_t colonists = (int32_t)raid->planet->surface_cargo[CARGO_COLONISTS];
  if ((raid->normal <= 0 && raid->least <= 0 && raid->smart <= 0) || colonists <= 0) return;
  int32_t by_smart = idiv32(mul32(colonists, raid->smart), THOUSAND);
  if (by_smart >= colonists) by_smart = colonists - 1;
  int32_t product = mul32(sub32(colonists, by_smart), raid->normal), people = idiv32(product, THOUSAND), rest = sub32(product, mul32(people, THOUSAND));
  if (rest > 0 && (int16_t)roll(THOUSAND) <= rest) people = add32(people, 1);
  people = add32(people, by_smart);
  if (raid->normal > 0 && people <= 0) people = 1;
  if (people < raid->least) people = raid->least;
  raid->people = people > colonists ? colonists : people;
}
static void take_losses(const struct Raid *raid)
{
  struct Planet *planet = raid->planet;
  if (raid->people > 0) planet->surface_cargo[CARGO_COLONISTS] -= (uint32_t)raid->people;
  if (raid->factories > 0) planet->installations -= (uint32_t)raid->factories << PLANET_FACTORIES_SHIFT;
  if (raid->mines > 0) {
    uint32_t left = planet->installations - ((uint32_t)raid->mines << PLANET_MINES_SHIFT);
    planet->installations = (planet->installations & ~(uint32_t)PLANET_MINES_MASK) | (left & PLANET_MINES_MASK);
  }
  if (raid->defenses > 0) {
    uint32_t left = planet->installations_2 - (uint32_t)raid->defenses;
    planet->installations_2 = (planet->installations_2 & ~(uint32_t)PLANET_DEFENSES_MASK) | (left & PLANET_DEFENSES_MASK);
  }
}

/* Both players hear about it. */
static void tell_both(const struct Raid *raid, uint16_t message, uint16_t message_to_victim, uint16_t a, uint16_t b, uint16_t c)
{
  const struct Fleet *fleet = raid->fleet;
  const struct Planet *planet = raid->planet;
  CALL(add_message, fleet->owner, message, fleet->id | ABOUT_THE_FLEET, fleet->id, planet->id, a, b, c, 0, 0);
  CALL(add_message, planet->owner, message_to_victim, planet->id, fleet->id, planet->id, a, b, c, 0, 0);
}
/* Retro bombs bring the environment back towards what it was before it was terraformed. */
static void undo_terraforming(const struct Raid *raid, int32_t bombs)
{
  enum { AXES = 3, MOST = 500 };
  if (bombs <= 0) return;
  bombs = sub32(bombs, fp80_to_i32_ftol(fp80_mul(fp80_imul_i32(stopped_part(raid), bombs), half())));
  if (bombs > MOST) bombs = MOST;
  int16_t undone = 0;
  for (uint16_t axis = 0; axis < AXES; axis++) {
    uint8_t *now = &raid->planet->env_current[axis];
    int16_t change = (int16_t)((int8_t)*now - (int8_t)raid->planet->env_original[axis]);
    int16_t back = (int16_t)(abs16(change) < bombs ? abs16(change) : bombs);
    *now = (uint8_t)(change > 0 ? *now - back : *now + back);
    undone = (int16_t)(undone + back);
  }
  if (undone <= 0) return;
  tell_both(raid, raid->many ? MSG_FLEETS_RETRO_BOMBED : MSG_RETRO_BOMBED, raid->many ? MSG_RETRO_BOMBED_BY_FLEETS : MSG_RETRO_BOMBED, (uint16_t)undone, 0, 0);
}
static void report_raid(const struct Raid *raid)
{
  int32_t destroyed = add32(add32(raid->defenses, raid->factories), raid->mines);
  uint16_t people = (uint16_t)raid->people, message = raid->many ? MSG_FLEETS_KILLED : MSG_BOMBS_KILLED;
  uint16_t to_victim = raid->many ? MSG_KILLED_BY_FLEETS : MSG_KILLED_BY_BOMBS, outcome = 0, stopped = 0;
  if (destroyed <= 0 && raid->people <= 0) return;
  if ((int32_t)raid->planet->surface_cargo[CARGO_COLONISTS] <= 0) {
    message = raid->many ? MSG_FLEETS_KILLED_ALL : MSG_BOMBS_KILLED_ALL;
    to_victim = raid->many ? MSG_ALL_KILLED_BY_FLEETS : MSG_ALL_KILLED_BY_BOMBS;
  } else if (destroyed > 0) {
    outcome = destroyed > 1 ? BOMBED_INSTALLATIONS + 1 : BOMBED_INSTALLATIONS;
    if (raid->people > 0) outcome += BOMBED_PEOPLE_TOO;
    if (raid->leaks != 1) {
      stopped = (uint16_t)fp80_to_i32_ftol(fp80_mul(stopped_part(raid), fp80_from_f32(NEAR_AT(float, DS_TEN_THOUSAND))));
      outcome += BOMBS_WERE_STOPPED;
    }
    if (raid->people <= 0) {
      tell_both(raid, message + outcome, to_victim + outcome, (uint16_t)destroyed, stopped, 0);
      return;
    }
  }
  tell_both(raid, message + outcome, to_victim + outcome, people, destroyed > 0 ? (uint16_t)destroyed : 0, stopped);
}

enum { BOMBS_FRAME = 114, NORMAL_AT = -54, LEAST_AT = -62, SMART_AT = -58, INSTALLATIONS_AT = -42, RETRO_AT = -50, MANY_AT = -34, LEAKS_AT = -46, SMART_LEAKS_AT = -66 };
static void bomb_planet(uint32_t fleet_at, uint32_t planet_at)
{
  CALL(planet_defense_leaks, ARG32(planet_at), bp_near(LEAKS_AT), bp_near(SMART_LEAKS_AT));
  struct Raid raid = {
      .fleet = FAR_AT(struct Fleet, fleet_at), .planet = FAR_AT(struct Planet, planet_at), .leaks = BP_LOCAL(float, LEAKS_AT),
      .smart_leaks = BP_LOCAL(float, SMART_LEAKS_AT), .many = BP_LOCAL(uint16_t, MANY_AT) != 0, .normal = BP_LOCAL(int32_t, NORMAL_AT),
      .smart = BP_LOCAL(int32_t, SMART_AT), .least = BP_LOCAL(int32_t, LEAST_AT), .installations = BP_LOCAL(int32_t, INSTALLATIONS_AT)};
  if (raid.leaks < 1) pass_defenses(&raid);
  bomb_installations(&raid);
  bomb_people(&raid);
  take_losses(&raid);
  undo_terraforming(&raid, BP_LOCAL(int32_t, RETRO_AT));
  report_raid(&raid);
  if (raid.planet->surface_cargo[CARGO_COLONISTS] == 0) CALL(abandon_planet, ARG32(planet_at));
}

/* bomb_planets: all fleets with bombs drop them on the planets below them, when their battle plans attack the owner and no starbase is there. The bombs kill
 * colonists, destroy installations and undo terraforming; a planet without colonists is nobody's.
 * Tag: 30:0x6e2a FUN_10e8_6e2a, FAR CDECL (); no result; x87.
 * 7:0x0d6a adds up the bombs of all fleets of the player at the planet and marks them (Fleet.flags, FLEET_LEFT_OUT), so that they do not bomb again. */
DECOMP(30, 0x6e2a, bomb_planets, FAR_CDECL)
void bomb_planets(void)
{
  FRAME_ENTER_REGS(BOMBS_FRAME, 2);
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)n);
    if (fleet_at == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
    if ((fleet->flags & (FLEET_FLAG_EMPTY | FLEET_LEFT_OUT)) != 0 || fleet->planet_id == FLEET_IN_DEEP_SPACE) continue;
    uint32_t planet_at = MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + fleet->planet_id * sizeof(struct Planet)));
    const struct Planet *planet = FAR_AT(struct Planet, planet_at);
    if (planet->owner == fleet->owner || planet->owner == OWNER_NONE) continue;
    if (CALL16(plan_attacks_player, ARG32(fleet_at), planet->owner) == 0 || (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0) continue;
    if (CALL16(fleet_group_combat_tally_maybe, ARG32(fleet_at), bp_near(NORMAL_AT), bp_near(LEAST_AT), bp_near(SMART_AT), bp_near(INSTALLATIONS_AT),
               bp_near(RETRO_AT), bp_near(MANY_AT)) != 0)
      bomb_planet(fleet_at, planet_at);
  }
  FRAME_LEAVE();
}
