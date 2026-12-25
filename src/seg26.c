/* Decompiled code segment 26 (NE segment 26, selector 0x00D0).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg26.c.
 *
 * The production screens: the production queue dialog of the selected planet (two lists, the items that can be added and the planet's
 * queue, buttons to add, remove, move and clear, and a cost panel under the lists), the dialog for the four production templates
 * ("ZIP production"), and the price and the finishing time of a production item.
 * A near call inside the segment is PUSH CS; CALL near, i.e. a far call. Some calls push a word that the callee does not read (0xffff
 * behind the arguments); it is kept, because it moves the stack addresses of the callee's locals. */
#include <string.h>

#include "src/info.h"
#include "src/pane.h"

/* ---- production queues and the lists of the dialog ----------------------------------------------------------------------------------
 * The selected planet is a copy at DS:0x4c08 (cursor_planet) with its production queue. While the dialog is open g_production_list is
 * the edited copy of that queue, and g_available_items lists what can still be added, each with how many may be added. */
enum {
  NO_LIMIT = 1023,       /* the quantity of an available item that never runs out */
  MOST_OF_AN_ITEM = 1020, /* in one entry of the queue */
  QUEUE_HEAP = 0,
  PROD_AUTO_MINES = 0, PROD_AUTO_FACTORIES = 1, PROD_AUTO_DEFENSES = 2, PROD_AUTO_MIN_TERRAFORM = 4, PROD_AUTO_MAX_TERRAFORM = 5, PROD_AUTO_PACKETS = 6,
  AUTO_ITEMS = 7, PROD_GENESIS = 13, PROD_SCANNER_FIRST = 18, PROD_SCANNER_LAST = 26, PROD_BEST_SCANNER = 27,
  PROD_PERCENT_SHIFT = 20, PROD_PERCENT_MASK = 127, /* how far the first piece of an entry is paid */
  PLANETARY_PART = 32768, PART_DEFENSE = 9, PART_GENESIS = 14 /* DesignSlot.category and .item of what is built on the ground */
};
enum { COST_KINDS = 4, COST_RESOURCES = 3 }; /* prices: the three minerals and the resources */
enum { TUTORIAL = 8 };                       /* g_ui_flags_b_maybe */
enum { SETTINGS_TO_SAVE = 32 };              /* g_ui_flags_e_maybe */
enum { UNREAD = 0xffff };                    /* the word that a callee does not read */

static uint16_t entry_percent(uint32_t entry) { return (uint16_t)(entry >> PROD_PERCENT_SHIFT & PROD_PERCENT_MASK); }
static uint32_t with_quantity(uint32_t entry, uint16_t quantity) { return (entry & ~(uint32_t)PRODITEM_QTY_MASK) | (quantity & PRODITEM_QTY_MASK); }
static bool is_automatic(uint32_t entry) { return prod_entry_class(entry) == PROD_CLASS_PLANET && prod_entry_item(entry) < AUTO_ITEMS; }
static bool is_auto_alchemy(uint32_t entry) { return prod_entry_class(entry) == PROD_CLASS_PLANET && prod_entry_item(entry) == PROD_AUTO_ALCHEMY; }
static bool same_item(uint32_t a, uint32_t b) { return prod_entry_class(a) == prod_entry_class(b) && prod_entry_item(a) == prod_entry_item(b); }
static uint16_t smaller(uint16_t a, uint16_t b) { return a < b ? a : b; }

static struct ProdQueueHdr *edited_queue(void) { return FAR_AT(struct ProdQueueHdr, g_production_list); }
static uint32_ua *edited_entry(uint16_t n) { return &PROD_QUEUE_ENTRY(g_production_list, n); }
static uint16_t available_at(uint16_t n) { return (uint16_t)(g_available_items + n * sizeof(uint32_t)); }
static uint32_ua *available_item(uint16_t n) { return &NEAR_AT(uint32_ua, available_at(n)); }
static bool is_used_up(uint16_t n) { return prod_entry_quantity(*available_item(n)) == 0; }

/* The available item that an entry of the queue is one of; the number of items when there is none. */
static uint16_t find_available(uint32_t entry) {
  uint16_t n = 0;
  while ((int16_t)n < (int16_t)g_available_item_count && !same_item(entry, *available_item(n))) n++;
  return n;
}
/* The available item in a line of its list box, which leaves out the items that are used up. */
static uint16_t available_in_line(uint32_t line) {
  uint16_t n = 0;
  for (; (int16_t)n < (int16_t)g_available_item_count; n++) {
    if (!is_used_up(n) && line-- == 0) break;
  }
  return n;
}
/* Let more (or, with a negative number, less) of an item be added. */
static void change_available(uint16_t n, int16_t by) {
  uint32_ua *item = available_item(n);
  if (prod_entry_quantity(*item) != NO_LIMIT) *item = with_quantity(*item, (uint16_t)(*item + (uint16_t)by));
}

static bool has_starbase(const struct Planet *planet) { return (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0; }
static uint16_t starbase_design_number(const struct Planet *planet) { return planet->starbase & PLANET_STARBASE_DESIGN_MASK; }
static bool gives_leftovers_only(void) { return (cursor_planet()->installations_2 & PLANET_LEFTOVER_RESEARCH_ONLY) != 0; }
static void set_leftovers_only(bool on) {
  struct Planet *planet = cursor_planet();
  planet->installations_2 = (planet->installations_2 & ~(uint32_t)PLANET_LEFTOVER_RESEARCH_ONLY) | (on ? PLANET_LEFTOVER_RESEARCH_ONLY : 0);
}
static uint16_t race_of(uint16_t player) { return (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)); }
static uint16_t primary_trait(uint16_t player) { return CALL16(race_attribute, race_of(player), RACE_ATTR_PRIMARY_TRAIT); }
static bool has_trait(uint16_t player, uint16_t trait) { return CALL16(race_has_trait, race_of(player), trait) != 0; }
/* Whether the race of the current player has no use for an automatic item. */
static bool is_useless_item(uint16_t item) {
  if (item <= PROD_AUTO_DEFENSES && primary_trait(g_current_player) == PRIMARY_TRAIT_ALTERNATE_REALITY) return true;
  return (item == PROD_AUTO_MIN_TERRAFORM || item == PROD_AUTO_MAX_TERRAFORM) && primary_trait(g_current_player) == PRIMARY_TRAIT_CLAIM_ADJUSTER;
}
static void advance_tutorial(void) {
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0) CALL(next_tutorial_step);
}

/* ---- the controls of both dialogs ---- */
enum {
  ID_HELP = 118, ID_LEFTOVERS = 139 /* the check box "contribute only leftover resources to research" */, ID_AVAILABLE = 1046, ID_QUEUE = 1047, ID_ADD = 1048,
  ID_REMOVE = 1049, ID_RENAME = 1051, ID_CLEAR = 1069, ID_PREVIOUS = 1070, ID_NEXT = 1071, ID_FIRST_PRESET = 1073, ID_LAST_PRESET = 1076,
  ID_MOVE_UP = 1081, ID_MOVE_DOWN = 1082,
  ID_PRESET = 2070, /* the ZIP dialog: store the queue in the preset; the production dialog: load the preset */
  ID_RESET = 2071
};
enum { NOT_MOVED = SWP_NOMOVE | SWP_NOZORDER, HELP_ONE_TOPIC = 1, SAVE_PLACE = 0, USE_PLACE = 1 };
enum { DS_DIAMOND_PLACE = 19576 /* the rectangle of the blue diamond in the production dialog */ };

static uint32_t send(uint16_t dialog, uint16_t control, uint16_t message, uint16_t wParam) { return SendMessage(GetDlgItem(dialog, control), message, wParam, 0); }
static uint32_t selected_line(uint16_t dialog, uint16_t list) { return send(dialog, list, LB_GETCURSEL, 0); }
static void show_leftovers_box(uint16_t dialog) { send(dialog, ID_LEFTOVERS, BM_SETCHECK, gives_leftovers_only()); }
static void list_available(uint16_t dialog) { CALL(production_fill_item_list, GetDlgItem(dialog, ID_AVAILABLE), UNREAD); }
static void list_queue(uint16_t dialog) { CALL(fill_production_list, GetDlgItem(dialog, ID_QUEUE), ARG32(g_production_list), 0, 0); }

enum { LEFTOVERS_ONLY_BEFORE = 32 }; /* g_ui_flags_a_maybe */

/* production_close_queue: take the edited queue over into the planet, or throw it away.
 * Tag: 26:0x0810 FUN_10c8_0810, FAR CDECL (accepted: not 0 = OK); no result.
 * A cancelled dialog also gets the research check box back from g_ui_flags_a_maybe, where production_open_queue noted it. */
DECOMP(26, 0x0810, production_close_queue, FAR_CDECL)
void production_close_queue(int16_t accepted)
{
  enum { WRITE_BACK = 0xffff, TUTORIAL_PRODUCTION = 4 };
  FRAME_ENTER(0);
  struct Planet *planet = cursor_planet();
  if (accepted != 0) {
    CALL(typed_array_free, ARG32(planet->queue));
    if (g_production_list != 0 && edited_queue()->count == 0) {
      CALL(typed_array_free, ARG32(g_production_list));
      g_production_list = 0;
    }
    planet->queue = g_production_list;
    g_production_list = 0;
    CALL(planet_record_io, WRITE_BACK, DS_CURSOR_PLANET);
    CALL(planet_record_io, planet->id, DS_CURSOR_PLANET);
    if (g_busy_flag_maybe == 0) {
      CALL(fill_production_list, 0, 0, 0, 0, 0);
      CALL(draw_pane, 0, PART_PRODUCTION);
    }
  } else {
    set_leftovers_only((g_ui_flags_a_maybe & LEFTOVERS_ONLY_BEFORE) != 0);
    CALL(typed_array_free, ARG32(g_production_list));
  }
  g_production_list = 0;
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0 && g_current_player == 0) {
    g_tutorial_flags_high |= TUTORIAL_PRODUCTION;
    CALL(next_tutorial_step);
  }
  FRAME_LEAVE();
}

/* ---- opening the queue ---- */
static void offer(uint16_t item, uint16_t quantity, uint16_t item_class) {
  *available_item(g_available_item_count) = prod_entry(item, quantity, item_class);
  g_available_item_count++;
}
static bool design_is_usable(const struct ShipDesign *design) {
  enum { FOREIGN_HULL = 128 };
  return (design->flags & (DESIGN_FLAG_FREE | FOREIGN_HULL)) == 0;
}
/* The greatest mass that the dock of the planet's starbase builds, 0 = it has no dock. */
static uint16_t dock_capacity(const struct Planet *planet) {
  return FAR_AT(struct HullRecord, CALL(hull_by_number, own_starbase_design(starbase_design_number(planet))->hull))->hold;
}
static void offer_designs(const struct Planet *planet) {
  if (has_starbase(planet) && dock_capacity(planet) != 0) {
    for (uint16_t n = 0; n < SHIP_DESIGNS_PER_PLAYER; n++) {
      const struct ShipDesign *design = own_ship_design(n);
      if (design_is_usable(design) && dock_capacity(planet) >= design->mass) offer(n, NO_LIMIT, PROD_CLASS_SHIP);
    }
  }
  for (uint16_t n = 0; n < STARBASE_DESIGNS_PER_PLAYER; n++) {
    bool built = has_starbase(planet) && starbase_design_number(planet) == n;
    if (design_is_usable(own_starbase_design(n)) && !built) offer((uint16_t)(STARBASE_DESIGN_BASE + n), 1, PROD_CLASS_STARBASE);
  }
}
/* What the planet can build on the ground; the query of a part is in the frame at query_at. */
static void offer_planet_items(const struct Planet *planet, int16_t query_at) {
  enum { PACKETS = 4, NO_SCANNER = 126976 /* installations_2 */, CAN_BE_BUILT = 1 };
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, query_at);
  query->part.category = PLANETARY_PART;
  query->part.item = PART_GENESIS;
  if (CALL16(check_item_usable, bp_near(query_at)) == CAN_BE_BUILT) offer(PROD_GENESIS, 1, PROD_CLASS_PLANET);
  if (CALLS(planet_mass_driver_warp, ARG32(ds_far(DS_CURSOR_PLANET)), 0) > 0) {
    for (uint16_t n = 0; n < PACKETS; n++) offer((uint16_t)(PROD_PACKET_IRONIUM + n), NO_LIMIT, PROD_CLASS_PLANET);
  }
  uint16_t factories = (uint16_t)(planet->installations >> PLANET_FACTORIES_SHIFT);
  int16_t room = diff16(CALL16(planet_full_factories, ARG32(ds_far(DS_CURSOR_PLANET)), g_current_player), factories);
  if (room > 0) offer(PROD_FACTORY, smaller((uint16_t)room, MOST_OF_AN_ITEM), PROD_CLASS_PLANET);
  uint16_t mines = (uint16_t)((planet->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT);
  room = diff16(CALL16(planet_full_mines, ARG32(ds_far(DS_CURSOR_PLANET)), g_current_player), mines);
  if (room > 0) offer(PROD_MINE, smaller((uint16_t)room, MOST_OF_AN_ITEM), PROD_CLASS_PLANET);
  uint16_t defenses = (uint16_t)(planet->installations_2 & PLANET_DEFENSES_MASK);
  room = diff16(CALL16(planet_full_defenses, ARG32(ds_far(DS_CURSOR_PLANET)), g_current_player), defenses);
  if (room > 0) offer(PROD_DEFENSE, (uint16_t)room, PROD_CLASS_PLANET);
  offer(PROD_ALCHEMY, NO_LIMIT, PROD_CLASS_PLANET);
  if ((planet->installations_2 & NO_SCANNER) == NO_SCANNER && primary_trait(g_current_player) != PRIMARY_TRAIT_ALTERNATE_REALITY)
    offer(PROD_BEST_SCANNER, 1, PROD_CLASS_PLANET);
  int16_t steps = CALLS(terraform_steps_left, ARG32(ds_far(DS_CURSOR_PLANET)));
  if (steps > 0) offer(PROD_TERRAFORM, (uint16_t)steps, PROD_CLASS_PLANET);
  for (uint16_t item = 0; item < AUTO_ITEMS; item++) {
    if (!is_useless_item(item)) offer(item, NO_LIMIT, PROD_CLASS_PLANET);
  }
}
/* Take what is in the queue off what can be added. What cannot be built any more becomes an empty entry of alchemy. */
static void take_queue_off_available(void) {
  const uint32_t replaced = PRODITEM_ITEM_DWORD_MASK | PRODITEM_QTY_MASK | (uint32_t)PROD_CLASS_MASK << PROD_CLASS_DWORD_SHIFT;
  for (uint16_t k = 0; k < edited_queue()->count; k++) {
    uint32_ua *entry = edited_entry(k);
    uint16_t n = find_available(*entry);
    if ((int16_t)n < (int16_t)g_available_item_count) {
      *entry = with_quantity(*entry, smaller(prod_entry_quantity(*entry), prod_entry_quantity(*available_item(n))));
      change_available(n, (int16_t)-prod_entry_quantity(*entry));
    } else {
      *entry = (*entry & ~replaced) | prod_entry(PROD_ALCHEMY, 0, PROD_CLASS_PLANET);
    }
  }
}

/* production_open_queue: copy the queue of the selected planet for the dialog and list what can be added to it.
 * Tag: 26:0x0100 FUN_10c8_0100, FAR CDECL (items: near pointer to 256 bytes for the list, 0 = the list that is there already); no result. */
DECOMP(26, 0x0100, production_open_queue, FAR_CDECL)
void production_open_queue(uint16_t items)
{
  enum { FRAME = 20, QUERY_AT = -14, ITEMS_SIZE = 256, ROOM_FOR_FIRST = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = cursor_planet();
  g_ui_flags_a_maybe = (uint8_t)((g_ui_flags_a_maybe & ~LEFTOVERS_ONLY_BEFORE) | (gives_leftovers_only() ? LEFTOVERS_ONLY_BEFORE : 0));
  if (items == 0) items = g_available_items;
  uint32_t queue = planet->queue;
  uint16_t count = queue != 0 ? FAR_AT(struct ProdQueueHdr, queue)->count : 0;
  g_production_list = CALL(typed_array_alloc, sizeof(uint32_t), queue != 0 ? count : ROOM_FOR_FIRST, QUEUE_HEAP);
  for (uint16_t n = 0; n < count; n++) *edited_entry(n) = PROD_QUEUE_ENTRY(queue, n);
  edited_queue()->count = (uint8_t)count;
  g_available_item_count = 0;
  g_available_items = items;
  memset(LINN(items), 0, ITEMS_SIZE);
  offer_designs(planet);
  offer_planet_items(planet, QUERY_AT);
  take_queue_off_available();
  if (g_current_player == 0) advance_tutorial();
  FRAME_LEAVE();
}

/* production_dialog: let the player edit the production queue of the selected planet.
 * Tag: 26:0x0000 FUN_10c8_0000, FAR CDECL (skip_dialog: not 0 = only take the open queue over); AX = 0 when an error came up, else 1.
 * The catch point is for the errors of the file functions: they end the dialog with the message that memory is short. */
DECOMP(26, 0x0000, production_dialog, FAR_CDECL)
uint16_t production_dialog(int16_t skip_dialog)
{
  enum { FRAME = 282, CATCH_AT = -26, ITEMS_AT = -282, TEMPLATE = 93, NO_MEMORY_FOR_DIALOG = 32 };
  FRAME_ENTER_REGS(FRAME, 1);
  const uint16_t saved_catch = g_catch_buffer;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(bp_near(CATCH_AT))) {
    if (g_production_list != 0) CALL(typed_array_free, ARG32(g_production_list));
    g_production_list = 0;
    if (g_production_dialog != 0) EndDialog(g_production_dialog, 0);
    g_production_dialog = 0;
    g_production_dialog_running = 0;
    CALL(show_message, NO_MEMORY_FOR_DIALOG, MB_ICONHAND);
    g_catch_buffer = saved_catch;
    FRAME_LEAVE();
    return 0;
  }
  uint16_t accepted = 1;
  if (skip_dialog == 0) {
    CALL(production_open_queue, bp_near(ITEMS_AT));
    g_production_dialog_running = 1;
    uint32_t procedure = MakeProcInstance((uint32_t)FN_production_dialog_proc, g_app_instance);
    accepted = (uint16_t)DialogBox(g_app_instance, TEMPLATE, g_main_window, procedure);
    FreeProcInstance(procedure);
    g_production_dialog = 0;
    g_production_dialog_running = 0;
  }
  CALL(production_close_queue, accepted);
  if (accepted != 0 && g_selection_kind_maybe == KIND_PLANET) CALL(draw_pane, 0, PART_STATUS);
  g_catch_buffer = saved_catch;
  FRAME_LEAVE();
  return 1;
}

/* ---- names and lists -------------------------------------------------------------------------------------------------------------- */
enum { FIRST_ITEM_NAME = 126 }; /* the strings of the planet items */

static void copy_design_name(const struct ShipDesign *design) {
  if ((design->flags & DESIGN_FLAG_FREE) != 0) NEAR_AT(uint8_t, DS_TEXT_BUFFER) = 0;
  else strcpy(LINN(DS_TEXT_BUFFER), (const void *)design->name);
}

/* production_item_name: the name of an entry of a queue. A starbase is an upgrade or a downgrade of the one the planet has, by their hulls.
 * Tag: 26:0x2058 FUN_10c8_2058, FAR CDECL (item: far pointer to the entry); AX = the game's text buffer with the name. */
DECOMP(26, 0x2058, production_item_name, FAR_CDECL)
uint16_t production_item_name(uint32_t item_at)
{
  enum { FRAME = 10, SCANNER_NAME = 1292 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint32_t entry = *FAR_AT(uint32_ua, item_at);
  const uint16_t item = prod_entry_item(entry);
  if (prod_entry_class(entry) == PROD_CLASS_SHIP && item < STARBASE_DESIGN_BASE) {
    copy_design_name(own_ship_design(item));
  } else if (prod_entry_class(entry) == PROD_CLASS_STARBASE) {
    const struct ShipDesign *design = own_starbase_design((uint16_t)(item - STARBASE_DESIGN_BASE));
    copy_design_name(design);
    if ((design->flags & DESIGN_FLAG_FREE) == 0 && has_starbase(cursor_planet())) {
      int16_t change = diff16(design->hull, own_starbase_design(starbase_design_number(cursor_planet()))->hull);
      if (change < 0) strcat(LINN(DS_TEXT_BUFFER), (const void *)g_s__downgrade__1110_0cec);
      else if (change > 0) strcat(LINN(DS_TEXT_BUFFER), (const void *)g_s__upgrade__1110_0cf9);
    }
  } else if (item >= PROD_SCANNER_FIRST && item <= PROD_SCANNER_LAST) {
    copy_value(CALL(planetary_part_by_number, (uint16_t)(item - PROD_SCANNER_FIRST)) + offsetof(struct HullRecord, name));
  } else {
    load_value(item == PROD_BEST_SCANNER ? SCANNER_NAME : (uint16_t)(FIRST_ITEM_NAME + item));
  }
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

/* production_fill_item_list: show what can be added in a list box. The first of six characters tells the kind of the item, for the owner draw.
 * Tag: 26:0x1f42 FUN_10c8_1f42, FAR CDECL (list: window); no result. */
DECOMP(26, 0x1f42, production_fill_item_list, FAR_CDECL)
void production_fill_item_list(uint16_t list)
{
  enum { FRAME = 90, LINE_AT = -86, MARGIN = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint8_t *line = &BP_LOCAL(uint8_t, LINE_AT);
  memset(line, ' ', MARGIN);
  SendMessage(list, LB_RESETCONTENT, 0, 0);
  for (int16_t n = 0; n < (int16_t)g_available_item_count; n++) {
    if (is_used_up((uint16_t)n)) continue;
    uint16_t name = CALL16(production_item_name, ARG32(ds_far(available_at((uint16_t)n))));
    strcpy((void *)(line + MARGIN), LINN(name));
    const uint32_t item = *available_item((uint16_t)n);
    if (prod_entry_class(item) == PROD_CLASS_SHIP) {
      line[0] = prod_entry_item(item) < STARBASE_DESIGN_BASE ? '*' : '#';
    } else if (prod_entry_item(item) < AUTO_ITEMS) {
      line[0] = 'I';
      strcat((void *)(line + MARGIN), (const void *)g_s__Auto_Build__1110_0cde);
    } else {
      line[0] = ' ';
    }
    SendMessage(list, LB_ADDSTRING, 0, bp_far(LINE_AT));
  }
  FRAME_LEAVE();
}

/* production_init_lists: the title, both lists and the research check box of the production dialog.
 * Tag: 26:0x1a40 FUN_10c8_1a40, FAR CDECL (dialog); no result. The entry behind the last one that is not automatic gets selected. */
DECOMP(26, 0x1a40, production_init_lists, FAR_CDECL)
void production_init_lists(uint16_t dialog)
{
  enum { FRAME = 94, TITLE_AT = -92, QUEUE_TITLE = 813 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t name = CALL16(table_string_text, cursor_planet()->id);
  uint16_t format = game_text(QUEUE_TITLE);
  push32(ds_far(name));
  _wsprintf(bp_far(TITLE_AT), ds_far(format), MK_FP(rt_ss, rt_sp));
  drop_words(2);
  SetWindowText(dialog, bp_far(TITLE_AT));
  list_available(dialog);
  send(dialog, ID_AVAILABLE, LB_SETCURSEL, 0);
  uint16_t line = 0; /* the first one is "top of the queue" */
  for (uint16_t n = 0; n < edited_queue()->count; n++) {
    if (!is_automatic(*edited_entry(n))) line = (uint16_t)(n + 1);
  }
  list_queue(dialog);
  send(dialog, ID_QUEUE, LB_SETCURSEL, line);
  show_leftovers_box(dialog);
  FRAME_LEAVE();
}

/* ---- the time and the price of an item --------------------------------------------------------------------------------------------- */
enum {
  SIMULATION_FRAME = 108, PLANET_COPY_AT = -108, STOCK_AT = -52, MINED_AT = -36, REMAINDER_AT = -24, OUTCOME_AT = -20, THE_REMAINDER = -1
};
/* What work_on_production_entry (23:0x0756) reports. */
enum { ALL_BUILT = 0, AUTO_BUILT = 1, AUTO_HAD_NOTHING = 2, STOPPED = 5 /* from here on there is nothing left for later entries */ };

/* Count new mines or factories on the copy of the planet. */
static void add_installations(struct Planet *planet, uint32_t entry, int16_t built) {
  if (prod_entry_class(entry) != PROD_CLASS_PLANET) return;
  uint32_t before = planet->installations;
  switch (prod_entry_item(entry)) {
    case PROD_MINE:
    case PROD_AUTO_MINES: {
      uint32_t after = before + ((uint32_t)(int32_t)built << PLANET_MINES_SHIFT);
      planet->installations = (before & ~(uint32_t)PLANET_MINES_MASK) | (after & PLANET_MINES_MASK);
      break;
    }
    case PROD_FACTORY:
    case PROD_AUTO_FACTORIES:
      planet->installations = before + ((uint32_t)(int32_t)built << PLANET_FACTORIES_SHIFT);
      break;
    default:
      break;
  }
}
/* One year of the simulation: spend the stock on the queue. True when the entry `target` got its answer. */
static bool work_on_queue(struct Planet *planet, int16_t target, int16_t year, uint16_ua *first_year, uint16_ua *last_year) {
  const int16_t count = FAR_AT(struct ProdQueueHdr, planet->queue)->count;
  uint16_t with_alchemy = 0;
  for (int16_t n = THE_REMAINDER; n < count; n++) {
    uint32_t entry_at = n == THE_REMAINDER ? bp_far(REMAINDER_AT) : MK_FP(FP_SEG(planet->queue), (uint16_t)(FP_OFF(planet->queue) + sizeof(struct ProdQueueHdr) + n * sizeof(uint32_t)));
    uint32_ua *entry = FAR_AT(uint32_ua, entry_at);
    if (prod_entry_quantity(*entry) == 0) continue;
    if (is_auto_alchemy(*entry)) {
      if (n == count - 1) {
        *entry = with_quantity(*entry, MOST_OF_AN_ITEM);
      } else if (n == target) {
        *first_year = *last_year = 0xffff;
        return true;
      } else {
        with_alchemy = 1; /* for the next entry */
        continue;
      }
    }
    int16_t built = CALLS(work_on_production_entry, ARG32(bp_far(PLANET_COPY_AT)), ARG32(entry_at), n == THE_REMAINDER ? 0 : bp_near(REMAINDER_AT),
                          bp_near(STOCK_AT), with_alchemy, bp_near(OUTCOME_AT), 0);
    const int16_t outcome = BP_LOCAL(int16_ua, OUTCOME_AT);
    if (n == target) {
      if (built > 0 && *first_year == 0) *first_year = (uint16_t)year;
      if (outcome == AUTO_HAD_NOTHING) {
        if (*first_year != 0) *last_year = (uint16_t)(year - 1);
        return true;
      }
      if (outcome == ALL_BUILT || outcome == AUTO_BUILT) {
        *last_year = (uint16_t)year;
        return true;
      }
    }
    with_alchemy = 0;
    add_installations(planet, *entry, built);
    if (outcome >= STOPPED) break;
  }
  return false;
}

/* production_simulate_queue: in which years an entry of a production queue gets built, found by playing the years on a copy of the planet.
 * Tag: 26:0x29da FUN_10c8_29da, FAR CDECL (planet: far, queue: far, 0 = that of the planet, target: number of the entry, first_year and last_year:
 * near pointers to words); no result.
 * After 99 years the answer is 100. An automatic alchemy that is not the last entry gives -1 and -1: it only makes minerals for the next entry.
 * With target -2 first_year gets the resources that the queue leaves over in the first year, with -1 those and the share of research. */
DECOMP(26, 0x29da, production_simulate_queue, FAR_CDECL)
void production_simulate_queue(uint32_t planet_at, uint32_t queue, int16_t target, uint16_t first_year_at, uint16_t last_year_at)
{
  enum { FRAME = SIMULATION_FRAME, NO_PLANET_INFO = 0xffff, PERCENT = 100, NEVER = 100, WITH_RESEARCH = -1 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Planet *planet = &BP_LOCAL(struct Planet, PLANET_COPY_AT);
  int32_ua *stock = &BP_LOCAL(int32_ua, STOCK_AT);
  uint16_ua *first_year = &NEAR_AT(uint16_ua, first_year_at), *last_year = &NEAR_AT(uint16_ua, last_year_at);
  *planet = *FAR_AT(struct Planet, planet_at);
  if (queue == 0) queue = planet->queue;
  const struct ProdQueueHdr *original = FAR_AT(struct ProdQueueHdr, queue);
  planet->queue = CALL(typed_array_alloc, sizeof(uint32_t), original->capacity, QUEUE_HEAP);
  struct ProdQueueHdr *copy = FAR_AT(struct ProdQueueHdr, planet->queue);
  memcpy(copy + 1, original + 1, original->count * sizeof(uint32_t));
  copy->count = original->count;
  BP_LOCAL(uint32_ua, REMAINDER_AT) = with_quantity(BP_LOCAL(uint32_ua, REMAINDER_AT), 0);
  *last_year = 0;
  *first_year = 0;

  for (int16_t year = 1;; year++) {
    if (year == NEVER) {
      if (*first_year == 0) *first_year = NEVER;
      *last_year = NEVER;
      break;
    }
    CALL(planet_mineral_output, ARG32(bp_far(PLANET_COPY_AT)), bp_near(MINED_AT), NO_PLANET_INFO, NO_PLANET_INFO, 1);
    for (uint16_t k = 0; k < MINERAL_COUNT; k++) stock[k] = (int32_t)planet->surface_cargo[k];
    const uint16_t owner = FAR_AT(struct Planet, planet_at)->owner;
    const int32_t resources = CALLS(planet_resources_per_year, ARG32(bp_far(PLANET_COPY_AT)), owner);
    int32_t research = 0;
    if ((planet->installations_2 & PLANET_LEFTOVER_RESEARCH_ONLY) == 0) research = mul32(player_row(owner)->research_percent, resources) / PERCENT;
    stock[COST_RESOURCES] = resources - research;
    if (work_on_queue(planet, target, year, first_year, last_year)) break;
    if (target < 0) {
      *first_year = (uint16_t)stock[COST_RESOURCES];
      if (target == WITH_RESEARCH) *first_year = (uint16_t)(*first_year + research);
      break;
    }
    for (uint16_t k = 0; k < MINERAL_COUNT; k++) planet->surface_cargo[k] = (uint32_t)stock[k];
    CALL(planet_population_change, ARG32(bp_far(PLANET_COPY_AT)), 1);
  }
  if (planet->queue != 0) CALL(typed_array_free, ARG32(planet->queue));
  FRAME_LEAVE();
}

/* The locals of production_item_cost: prices as four words, and the part whose price is asked. */
enum { COST_FRAME = 86, OLD_DESIGN_COST_AT = -66, OLD_PART_COST_AT = -58, COST_AT = -50, PART_AT = -42, NEW_PART_COST_AT = -34 };
static uint16_ua *price_at(int16_t at) { return &BP_LOCAL(uint16_ua, at); }
static struct PartQuery *priced_part(void) { return &BP_LOCAL(struct PartQuery, PART_AT); }

/* Of a slot whose part is replaced by another one: a percentage of the old price is taken off, down to a lowest price. */
static uint16_t exchange_price(uint16_t old, uint16_t new, bool same_category) {
  enum { TENTHS = 10, BACK_SAME_CATEGORY = 8, BACK_OTHER = 7 };
  const uint16_t back = same_category ? BACK_SAME_CATEGORY : BACK_OTHER;
  int16_t reduced = (int16_t)(uint16_t)((int16_t)(uint16_t)(old * back) / -TENTHS + new);
  int16_t lowest = (int16_t)(uint16_t)(new * (TENTHS - back)) / TENTHS;
  return (uint16_t)(reduced > lowest ? reduced : lowest);
}
static void price_slot_part(uint16_t player, struct DesignSlot slot, int16_t price_to) {
  priced_part()->part = slot;
  CALL(check_item_usable, bp_near(PART_AT));
  CALL(part_cost, player, bp_near(PART_AT), bp_near(price_to));
}
/* A starbase that stands already is rebuilt: what it has comes off the price at COST_AT. */
static void take_off_old_starbase(uint16_t player, const struct ShipDesign *design, uint16_t old_number) {
  const uint32_t designs = NEAR_AT(uint32_ua, DS_SB_DESIGNS + player * sizeof(FARPTR));
  const uint32_t old_at = MK_FP(FP_SEG(designs), (uint16_t)(FP_OFF(designs) + old_number * sizeof(struct ShipDesign)));
  const struct ShipDesign *old = FAR_AT(struct ShipDesign, old_at);
  uint16_ua *cost = price_at(COST_AT);
  CALL(design_cost_words_maybe, player, ARG32(old_at), bp_near(OLD_DESIGN_COST_AT));
  if (design->hull != old->hull) {
    for (uint16_t k = 0; k < COST_KINDS; k++) {
      int16_t half = (int16_t)(cost[k] >> 1);
      int16_t less = (int16_t)(uint16_t)(cost[k] - (int16_t)price_at(OLD_DESIGN_COST_AT)[k] / 2);
      cost[k] = (uint16_t)(less > half ? less : half);
    }
    return;
  }
  priced_part()->part.category = 0;
  priced_part()->record = CALL(hull_by_number, old->hull);
  CALL(part_cost, player, bp_near(PART_AT), bp_near(OLD_PART_COST_AT));
  for (uint16_t k = 0; k < COST_KINDS; k++) cost[k] = (uint16_t)(cost[k] - price_at(OLD_PART_COST_AT)[k]);
  for (int16_t n = 0; n < old->slot_count; n++) {
    const struct DesignSlot before = old->slots[n], after = design->slots[n];
    if (before.count == 0 || after.count == 0) continue;
    price_slot_part(player, before, OLD_PART_COST_AT);
    price_slot_part(player, after, NEW_PART_COST_AT);
    const bool same_category = before.category == after.category, same_part = same_category && before.item == after.item;
    for (uint16_t k = 0; k < COST_KINDS; k++) {
      uint16_t old_price = (uint16_t)(before.count * price_at(OLD_PART_COST_AT)[k]), new_price = (uint16_t)(after.count * price_at(NEW_PART_COST_AT)[k]);
      int16_t more = diff16(new_price, old_price);
      uint16_t to_pay = !same_part ? exchange_price(old_price, new_price, same_category) : more > 0 ? (uint16_t)more : 0;
      cost[k] = (uint16_t)(cost[k] - smaller((uint16_t)(new_price - to_pay), cost[k]));
    }
  }
}
/* The price of a ship or starbase. False when the design is gone. */
static bool price_design(const struct Planet *planet, uint16_t number, uint16_t player, uint32_ua *out) {
  enum { CHEAPER_BY = 5 /* a fifth */, IMPROVED_STARBASES = 3 /* a lesser trait */ };
  const bool starbase = number >= STARBASE_DESIGN_BASE;
  if (starbase) number = (uint16_t)(number - STARBASE_DESIGN_BASE);
  const uint32_t designs = NEAR_AT(uint32_ua, (starbase ? DS_SB_DESIGNS : DS_SHIP_DESIGNS) + player * sizeof(FARPTR));
  const uint32_t design_at = MK_FP(FP_SEG(designs), (uint16_t)(FP_OFF(designs) + number * sizeof(struct ShipDesign)));
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  if ((design->flags & DESIGN_FLAG_FREE) != 0) {
    for (uint16_t k = 0; k < COST_KINDS; k++) out[k] = 0;
    return false;
  }
  uint16_ua *cost = price_at(COST_AT);
  CALL(design_cost_words_maybe, player, ARG32(design_at), bp_near(COST_AT));
  if (starbase) {
    if (has_starbase(planet)) take_off_old_starbase(player, design, starbase_design_number(planet));
    const bool cheaper = has_trait(player, IMPROVED_STARBASES) || primary_trait(player) == PRIMARY_TRAIT_ALTERNATE_REALITY;
    for (uint16_t k = 0; k < COST_KINDS; k++) {
      if (cheaper) cost[k] = (uint16_t)(cost[k] - cost[k] / CHEAPER_BY);
      cost[k] = (uint16_t)(cost[k] + 1) >> 1;
    }
  }
  for (uint16_t k = 0; k < COST_KINDS; k++) out[k] = cost[k];
  return true;
}
static void set_price(uint32_ua *out, int16_t each_mineral, int16_t resources) {
  for (uint16_t k = 0; k < MINERAL_COUNT; k++) out[k] = (uint32_t)(int32_t)each_mineral;
  out[COST_RESOURCES] = (uint32_t)(int32_t)resources;
}
/* The price of a part that is built on the ground; its record stays in priced_part. */
static void query_planetary_part(uint8_t number) {
  priced_part()->part.category = PLANETARY_PART;
  priced_part()->part.item = number;
  CALL(check_item_usable, bp_near(PART_AT));
}
static void price_planetary_part(uint8_t number, uint16_t player, uint32_ua *out) {
  query_planetary_part(number);
  CALL(part_cost, player, bp_near(PART_AT), bp_near(COST_AT));
  for (uint16_t k = 0; k < COST_KINDS; k++) out[k] = price_at(COST_AT)[k];
}
static void price_defense(uint16_t player, uint32_ua *out) {
  enum { INNER_STRENGTH_PAYS = 3, OF = 5 };
  query_planetary_part(PART_DEFENSE);
  const struct HullRecord *record = FAR_AT(struct HullRecord, priced_part()->record);
  for (uint16_t k = 0; k < MINERAL_COUNT; k++) out[k] = (uint32_t)(int32_t)(int16_t)record->minerals[k];
  out[COST_RESOURCES] = record->resources;
  if (primary_trait(player) != PRIMARY_TRAIT_INNER_STRENGTH) return;
  for (uint16_t k = 0; k < COST_KINDS; k++) out[k] = out[k] * INNER_STRENGTH_PAYS / OF;
}
/* The price of a thing on the ground. owner_trait is the primary trait of the owner of the planet. */
static void price_planet_item(uint16_t item, uint16_t player, uint16_t owner_trait, uint32_ua *out) {
  enum {
    TUTORIAL_FACTORY_MINERALS = 2, FACTORY_GERMANIUM = 4, MINERAL_ALCHEMY = 6 /* a lesser trait */, CHEAP_ALCHEMY = 25, ALCHEMY = 100, CHEAP_TERRAFORMING = 70,
    TERRAFORMING = 100, PACKET_RESOURCES = 10, CHEAP_PACKET_RESOURCES = 5, MIXED_PACKET = 44, CHEAP_MIXED_PACKET = 25, DEAR_MIXED_PACKET = 48, PACKET = 110,
    CHEAP_PACKET = 70, DEAR_PACKET = 120
  };
  const bool physics = owner_trait == PRIMARY_TRAIT_PACKET_PHYSICS, traveler = owner_trait == PRIMARY_TRAIT_INTERSTELLAR_TRAVELER;
  const int16_t packet_resources = physics ? CHEAP_PACKET_RESOURCES : PACKET_RESOURCES;
  switch (item) {
    case PROD_AUTO_MINES:
    case PROD_MINE:
      set_price(out, 0, CALLS(race_attribute, race_of(player), RACE_ATTR_MINE_COST));
      break;
    case PROD_AUTO_FACTORIES:
    case PROD_FACTORY: {
      const int16_t light = has_trait(player, RACE_TRAIT_LIGHT_FACTORIES), resources = CALLS(race_attribute, race_of(player), RACE_ATTR_FACTORY_COST);
      if ((g_ui_flags_b_maybe & TUTORIAL) != 0) {
        set_price(out, (int16_t)(TUTORIAL_FACTORY_MINERALS - light), resources);
      } else {
        set_price(out, 0, resources);
        out[CARGO_GERMANIUM] = (uint32_t)(FACTORY_GERMANIUM - light);
      }
      break;
    }
    case PROD_AUTO_DEFENSES:
    case PROD_DEFENSE:
      price_defense(player, out);
      break;
    case PROD_AUTO_ALCHEMY:
    case PROD_ALCHEMY:
      set_price(out, 0, has_trait(player, MINERAL_ALCHEMY) ? CHEAP_ALCHEMY : ALCHEMY);
      break;
    case PROD_AUTO_MIN_TERRAFORM:
    case PROD_AUTO_MAX_TERRAFORM:
    case PROD_TERRAFORM:
      set_price(out, 0, has_trait(player, RACE_TRAIT_TOTAL_TERRAFORMING) ? CHEAP_TERRAFORMING : TERRAFORMING);
      if (owner_trait == PRIMARY_TRAIT_CLAIM_ADJUSTER) out[COST_RESOURCES] /= 2;
      break;
    case PROD_AUTO_PACKETS:
    case PROD_PACKET_MIXED:
      set_price(out, physics ? CHEAP_MIXED_PACKET : traveler ? DEAR_MIXED_PACKET : MIXED_PACKET, packet_resources);
      break;
    case PROD_PACKET_IRONIUM + CARGO_IRONIUM:
    case PROD_PACKET_IRONIUM + CARGO_BORANIUM:
    case PROD_PACKET_IRONIUM + CARGO_GERMANIUM:
      set_price(out, 0, packet_resources);
      out[item - PROD_PACKET_IRONIUM] = physics ? CHEAP_PACKET : traveler ? DEAR_PACKET : PACKET;
      break;
    case PROD_GENESIS:
      price_planetary_part(PART_GENESIS, player, out);
      break;
    default:
      if (item >= PROD_SCANNER_FIRST && item <= PROD_BEST_SCANNER)
        price_planetary_part((uint8_t)(item == PROD_BEST_SCANNER ? 0 : item - PROD_SCANNER_FIRST), player, out);
      break;
  }
}

/* production_item_cost: what an entry of a production queue costs a player.
 * Tag: 26:0x21e4 FUN_10c8_21e4, FAR CDECL (planet: far, item: far pointer to the entry, out: near pointer to four longs, player, one_unit: 0 = the price
 * of the whole quantity); no result. The jump table at 26:0x2650 and its cases, up to 26:0x29d9, belong to it. */
DECOMP(26, 0x21e4, production_item_cost, FAR_CDECL)
void production_item_cost(uint32_t planet_at, uint32_t item_at, uint16_t out_at, int16_t player, int16_t one_unit)
{
  enum { FRAME = COST_FRAME };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  const uint32_t entry = *FAR_AT(uint32_ua, item_at);
  uint32_ua *out = &NEAR_AT(uint32_ua, out_at);
  const uint16_t owner_trait = primary_trait(planet->owner);
  bool priced = true;
  if (prod_entry_class(entry) == PROD_CLASS_SHIP) priced = price_design(planet, prod_entry_item(entry), (uint16_t)player, out);
  else price_planet_item(prod_entry_item(entry), (uint16_t)player, owner_trait, out);
  if (priced && one_unit == 0) {
    for (uint16_t k = 0; k < COST_KINDS; k++) out[k] *= prod_entry_quantity(entry);
  }
  FRAME_LEAVE();
}

/* ---- the production dialog --------------------------------------------------------------------------------------------------------- */
enum { PANEL_FRAME = 146, PANEL_TEXT_AT = -144, PANEL_COST_AT = -44, PANEL_PLACE_AT = -28, PANEL_ENTRY_AT = -20 };

/* The price of an entry under its list. The rectangle holds the left and right edge; its bottom is the line that is written, and moves down. */
static void draw_cost(uint16_t dc, RectUA *place, uint16_t unit_width) {
  enum { INDENT = 20, HEADING = 814, HEADING_LENGTH = 18, KT = 749, KT_LENGTH = 2, RESOURCES_ROW = 5, GAP = 2 };
  use_bold(dc);
  text_at(dc, place->left, place->bottom, HEADING, HEADING_LENGTH);
  place->left += INDENT;
  place->right -= INDENT;
  for (uint16_t k = 0; k < COST_KINDS; k++) {
    const uint16_t row = k == COST_RESOURCES ? RESOURCES_ROW : k;
    place->bottom = (int16_t)(place->bottom + g_text_line_height);
    use_bold(dc);
    SetTextColor(dc, g_cargo_colors[row]);
    const uint32_t label = ds_far(g_cargo_names[row]);
    TextOut(dc, place->left, place->bottom, label, (int16_t)lstrlen(label));
    use_plain(dc);
    SetTextColor(dc, g_color_windowtext);
    uint16_t length = (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), g_fmt_long, (&BP_LOCAL(uint32_ua, PANEL_COST_AT))[k]);
    CALL(draw_text_right, dc, (uint16_t)(place->right - unit_width - GAP), place->bottom, DS_TEXT_BUFFER, length, g_text_width_8_chars);
    if (k < MINERAL_COUNT) text_at(dc, (int16_t)(place->right - unit_width), place->bottom, KT, KT_LENGTH);
  }
  place->left -= INDENT;
}
/* How much of an entry of the queue is done and when the rest will be. */
static void draw_done_part(uint16_t dc, RectUA *place, uint32_t entry, uint16_t number) {
  enum { PERCENT_DONE = 815 };
  place->bottom = (int16_t)(place->bottom + (int16_t)(uint16_t)(3 * g_text_line_height) / 2);
  use_bold(dc);
  int16_t length = print_int(bp_far(PANEL_TEXT_AT), game_text(PERCENT_DONE), entry_percent(entry));
  CALL(production_item_finish_turns, ARG32(ds_far(DS_CURSOR_PLANET)), ARG32(g_production_list), number, 0, 0);
  const void *text = &BP_LOCAL(uint8_t, PANEL_TEXT_AT);
  strcpy(LIN(bp_far((int16_t)(PANEL_TEXT_AT + length))), LINN(DS_TEXT_BUFFER));
  TextOut(dc, place->left, place->bottom, bp_far(PANEL_TEXT_AT), (int16_t)strlen(text));
  use_plain(dc);
}

/* production_paint_cost_panel: under the lists, what the selected item of each costs and when the one in the queue will be ready; and the blue diamond.
 * Tag: 26:0x1b5a FUN_10c8_1b5a, FAR CDECL (dialog, dc: 0 = get one); no result. */
DECOMP(26, 0x1b5a, production_paint_cost_panel, FAR_CDECL)
void production_paint_cost_panel(uint16_t dialog, uint16_t dc)
{
  enum { FRAME = PANEL_FRAME, KT = 749, KT_LENGTH = 2, MARGIN = 4, LEFT = 6, BELOW_DIAMOND = 12, TEMPLATE_HINT = 206 };
  FRAME_ENTER_REGS(FRAME, 2);
  const bool own_dc = dc == 0;
  if (own_dc) dc = GetDC(dialog);
  RectUA *place = &BP_LOCAL(RectUA, PANEL_PLACE_AT);
  use_plain(dc);
  const uint16_t unit_width = (uint16_t)text_width(dc, game_text(KT), KT_LENGTH);
  use_bold(dc);
  SetBkColor(dc, g_color_btnface);
  for (uint16_t list = ID_AVAILABLE; list <= ID_QUEUE; list++) {
    GetWindowRect(GetDlgItem(dialog, list), bp_far(PANEL_PLACE_AT));
    ScreenToClient(dialog, bp_far(PANEL_PLACE_AT));
    ScreenToClient(dialog, bp_far(PANEL_PLACE_AT + (int16_t)offsetof(RectUA, right)));
    const uint32_t line = selected_line(dialog, list);
    if ((int32_t)line < 0 || (list == ID_QUEUE && line == 0)) continue;
    const uint16_t in_queue = (uint16_t)(line - 1);
    const uint32_t entry = list == ID_QUEUE ? *edited_entry(in_queue) : with_quantity(*available_item(available_in_line(line)), 1);
    BP_LOCAL(uint32_ua, PANEL_ENTRY_AT) = entry;
    CALL(production_item_cost, ARG32(ds_far(DS_CURSOR_PLANET)), ARG32(bp_far(PANEL_ENTRY_AT)), bp_near(PANEL_COST_AT), g_current_player, 0);
    place->bottom = (int16_t)(g_dialog_list_y + MARGIN);
    draw_cost(dc, place, unit_width);
    if (list == ID_QUEUE) draw_done_part(dc, place, entry, in_queue);
  }
  GetClientRect(dialog, bp_far(PANEL_PLACE_AT));
  const uint16_t size = g_text_line_height;
  place->top = (int16_t)(place->bottom - (int16_t)(uint16_t)(5 * size) / 2 - BELOW_DIAMOND);
  place->bottom = (int16_t)(place->top + (size | 1));
  place->left = LEFT;
  place->right = (int16_t)(LEFT + size);
  CALL(draw_diamond_marker, dc, bp_near(PANEL_PLACE_AT), g_brush_blue);
  NEAR_AT(RectUA, DS_DIAMOND_PLACE) = *place;
  use_bold(dc);
  const uint16_t length = load_value(TEMPLATE_HINT);
  TextOut(dc, (int16_t)(place->right + MARGIN), place->top, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  if (own_dc) ReleaseDC(dialog, dc);
  FRAME_LEAVE();
}

static void place_control(uint16_t dialog, uint16_t id, int16_t x, int16_t y, int16_t width, int16_t height) {
  SetWindowPos(GetDlgItem(dialog, id), 0, x, y, width, height, SWP_NOZORDER);
}
/* The display classes in the top bits of g_ui_flags_b_maybe. */
enum { DISPLAY_CLASS_MASK = 192, MEDIUM_DISPLAY = 64 };
enum { DIALOG_FRAME = 240, PRESETS_COPY_AT = -240, PAINT_AT = -80, LABELS_AT = -32, LIST_PLACE_AT = -28, CLIENT_AT = -20, SEPARATOR_AT = -8, MOUSE_AT = -4 };

/* Size the production dialog and lay its controls out: the lists left and right, six buttons between them, four buttons and the check box below. */
static void lay_out_production_dialog(uint16_t dialog) {
  static const uint16_t below[] = {ID_PREVIOUS, ID_NEXT, IDOK, IDCANCEL}, between[] = {ID_ADD, ID_REMOVE, ID_MOVE_UP, ID_MOVE_DOWN, ID_CLEAR, ID_HELP};
  enum {
    BELOW = sizeof below / sizeof below[0], BETWEEN = sizeof between / sizeof between[0], WIDE = 760, HIGH = 580, NARROW = 610, LINES = 24, GAP = 6,
    MOST_STEP = 50, LINES_HALVED = 17 /* that the panel under the lists takes, in half lines */, PANEL_MARGIN = 24, WIDER = 24, LEFT_ELEVEN = 11, OF_TWENTY = 20,
    MIDDLE_GAP = 16, BUTTON_LINES = 9, STEPS = 5, TOP = 8
  };
  if ((int16_t)player_row(g_current_player)->planet_count <= 1) {
    EnableWindow(GetDlgItem(dialog, ID_NEXT), 0);
    EnableWindow(GetDlgItem(dialog, ID_PREVIOUS), 0);
  }
  const int16_t line = (int16_t)g_text_line_height;
  const bool large = (g_ui_flags_b_maybe & DISPLAY_CLASS_MASK) >= MEDIUM_DISPLAY;
  SetWindowPos(dialog, 0, 0, 0, large ? WIDE : NARROW, large ? HIGH : (int16_t)((line + 1) * LINES), NOT_MOVED);
  GetClientRect(dialog, bp_far(CLIENT_AT));
  const RectUA client = BP_LOCAL(RectUA, CLIENT_AT);
  const int16_t list_height = (int16_t)((int16_t)(line * -LINES_HALVED) / 2 + client.bottom - PANEL_MARGIN);
  const int16_t button_height = (int16_t)(line * 3) / 2;

  int16_t x = (int16_t)((int16_t)(client.right * LEFT_ELEVEN) / OF_TWENTY + MIDDLE_GAP);
  const int16_t width = (int16_t)((int16_t)(client.right - x) / BELOW);
  int16_t y = (int16_t)(client.bottom - (button_height + GAP));
  place_control(dialog, ID_LEFTOVERS, GAP, y, (int16_t)(x - 2 * GAP), button_height);
  for (uint16_t n = 0; n < BELOW; n++, x = (int16_t)(x + width)) place_control(dialog, below[n], x, y, (int16_t)(width - GAP), button_height);

  const int16_t column = (int16_t)(width + WIDER);
  x = (int16_t)((client.right >> 1) - ((int16_t)(column - GAP) >> 1));
  int16_t step = (int16_t)((int16_t)(list_height - (int16_t)(line * BUTTON_LINES)) / STEPS + button_height - GAP / 2);
  y = TOP;
  if (step > MOST_STEP) {
    y = (int16_t)((int16_t)((step - MOST_STEP) * STEPS) / 2 + TOP);
    step = MOST_STEP;
  }
  for (uint16_t n = 0; n < BETWEEN; n++, y = (int16_t)(y + step)) place_control(dialog, between[n], x, y, (int16_t)(column - GAP), button_height);

  place_control(dialog, ID_AVAILABLE, GAP, GAP, (int16_t)(x - 2 * GAP), list_height);
  GetWindowRect(GetDlgItem(dialog, ID_AVAILABLE), bp_far(LIST_PLACE_AT)); /* a list box rounds its height down to whole lines */
  const RectUA *list = &BP_LOCAL(RectUA, LIST_PLACE_AT);
  place_control(dialog, ID_QUEUE, (int16_t)(column + x), GAP, (int16_t)(x - 2 * GAP), (int16_t)(list->bottom - list->top));
  ScreenToClient(dialog, bp_far(LIST_PLACE_AT + (int16_t)offsetof(RectUA, right)));
  g_dialog_list_y = (uint16_t)list->bottom;
}

/* ---- production templates ---- */
enum { ZIP_PRESETS = 4, ZIP_ITEMS = 12, ZIP_ITEM_MASK = 63, ZIP_QUANTITY_SHIFT = 6 }; /* ZipPreset.items: quantity and item */
static uint16_t zip_preset_at(uint16_t n) { return (uint16_t)(DS_ZIP_PRESETS + n * sizeof(struct ZipPreset)); }
static struct ZipPreset *zip_preset(uint16_t n) { return &NEAR_AT(struct ZipPreset, zip_preset_at(n)); }

/* Let the player change the production templates; a cancelled dialog changes nothing. */
static void customize_presets(uint16_t dialog) {
  enum { TEMPLATE = 89 };
  memcpy(LIN(bp_far(PRESETS_COPY_AT)), LINN(zip_preset_at(0)), ZIP_PRESETS * sizeof(struct ZipPreset));
  uint32_t procedure = MakeProcInstance((uint32_t)FN_ZIPPRODDLG, g_app_instance);
  uint16_t accepted = (uint16_t)DialogBox(g_app_instance, TEMPLATE, dialog, procedure);
  FreeProcInstance(procedure);
  if (accepted == 0) memcpy(LINN(zip_preset_at(0)), LIN(bp_far(PRESETS_COPY_AT)), ZIP_PRESETS * sizeof(struct ZipPreset));
}
/* The menu of the blue diamond: the templates in use and "customize". */
static void choose_preset(uint16_t dialog, uint32_t mouse) {
  enum { CUSTOMIZE = 1199, SEPARATOR = 255 /* a text of this character */, NO_CHECK = 0xffff };
  uint16_ua *labels = &BP_LOCAL(uint16_ua, LABELS_AT);
  uint16_t used[ZIP_PRESETS];
  int16_t count = 0;
  BP_LOCAL(uint16_ua, SEPARATOR_AT) = SEPARATOR;
  for (uint16_t n = 0; n < ZIP_PRESETS; n++) {
    if (zip_preset(n)->in_use == 0) continue;
    used[count] = n;
    labels[count++] = zip_preset_at(n);
  }
  const int16_t customize = (int16_t)(count + 1);
  labels[count] = bp_near(SEPARATOR_AT);
  labels[customize] = game_text(CUSTOMIZE);
  const int16_t chosen = CALLS(popup_menu_choose, dialog, ARG32(mouse), customize + 1, 0, bp_near(LABELS_AT), NO_CHECK, 1);
  if (chosen == customize) customize_presets(dialog);
  else if (chosen >= 0) CALL(production_dialog_command, dialog, ID_PRESET, chosen < count ? used[chosen] : ZIP_PRESETS, 0);
}

/* production_dialog_proc: the dialog procedure of the production queue dialog.
 * Tag: 26:0x08e2 FUN_10c8_08e2, FAR PASCAL (window, message, wParam, lParam); AX = not 0 when the message is done with. */
DECOMP(26, 0x08e2, production_dialog_proc, FAR_PASCAL)
uint16_t production_dialog_proc(uint16_t dialog, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum {
    FRAME = DIALOG_FRAME, NO_ITEM = 0xffff, FOCUS_OF_NOTHING = -2, LINE_INSET = 4, LINE_GAP = 2, DS_PLACE = 3290, NOT_PLACED = -1, DS_LONG_TEXT = 19590,
    TEMPLATE_HELP = 207, HELP_WIDTH = 180
  };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t result = 0;
  switch (message) {
    case WM_DRAWITEM: {
      const DRAWITEMSTRUCT16 *item = FAR_AT(DRAWITEMSTRUCT16, lParam);
      if (item->itemID == NO_ITEM) CALL(draw_item_focus, ARG32(lParam), FOCUS_OF_NOTHING);
      else if (item->itemAction == ODA_DRAWENTIRE || item->itemAction == ODA_SELECT || item->itemAction == ODA_FOCUS) CALL(draw_list_item, ARG32(lParam), LINE_INSET);
      result = 1;
      break;
    }
    case WM_MEASUREITEM:
      FAR_AT(MEASUREITEMSTRUCT16, lParam)->itemHeight = (uint16_t)(g_text_line_height + LINE_GAP);
      result = 1;
      break;
    case WM_PAINT: {
      uint16_t dc = BeginPaint(dialog, bp_far(PAINT_AT));
      GetClientRect(dialog, bp_far(CLIENT_AT));
      CALL(production_paint_cost_panel, dialog, dc, bp_near(CLIENT_AT), UNREAD);
      EndPaint(dialog, bp_far(PAINT_AT));
      result = 1;
      break;
    }
    case WM_ERASEBKGND:
      GetClientRect(dialog, bp_far(CLIENT_AT));
      FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
      result = 1;
      break;
    case WM_CTLCOLOR:
      if (GetDlgItem(dialog, ID_LEFTOVERS) == (uint16_t)lParam || (uint16_t)(lParam >> 16) == CTLCOLOR_STATIC) {
        SetBkColor(wParam, g_color_btnface);
        result = g_brush_btnface;
      }
      break;
    case WM_SETCURSOR:
      GetCursorPos(bp_far(MOUSE_AT));
      ScreenToClient(dialog, bp_far(MOUSE_AT));
      if (PtInRect(ds_far(DS_DIAMOND_PLACE), BP_LOCAL(uint32_ua, MOUSE_AT)) != 0) {
        SetCursor(g_cursor_info_panel);
        result = 1;
      }
      break;
    case WM_INITDIALOG: {
      g_production_dialog = dialog;
      lay_out_production_dialog(dialog);
      CALL(production_init_lists, dialog);
      PointUA *place = &NEAR_AT(PointUA, DS_PLACE);
      if ((g_ui_flags_b_maybe & DISPLAY_CLASS_MASK) == MEDIUM_DISPLAY && place->y == NOT_PLACED) place->y = 0;
      CALL(window_place, dialog, DS_PLACE, USE_PLACE);
      result = 1;
      break;
    }
    case WM_COMMAND:
      CALL(production_dialog_command, dialog, wParam, ARG32(lParam));
      break;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
      if (PtInRect(ds_far(DS_DIAMOND_PLACE), lParam) == 0) break;
      if (message == WM_RBUTTONDOWN) {
        choose_preset(dialog, lParam);
        break;
      }
      INFO_WORD(INFO_KIND) = INFO_KIND_TEXT;
      INFO_WORD(INFO_ID) = HELP_WIDTH;
      INFO_WORD(INFO_ARG_4) = DS_LONG_TEXT;
      CALL(load_string_near, TEMPLATE_HELP, DS_LONG_TEXT);
      CALL(show_info_popup, dialog, ARG32(lParam));
      break;
    default:
      break;
  }
  FRAME_LEAVE();
  return result;
}

/* ---- the commands of the production dialog ---- */
enum { COMMAND_FRAME = 40, PANEL_AT = -30 };

/* Have the lower part of the dialog painted again, `lines` high. */
static void invalidate_panel(uint16_t dialog, uint16_t from_x, uint16_t lines) {
  GetClientRect(dialog, bp_far(PANEL_AT));
  RectUA *panel = &BP_LOCAL(RectUA, PANEL_AT);
  panel->top = (int16_t)g_dialog_list_y;
  panel->bottom = (int16_t)(panel->top + lines * g_text_line_height);
  panel->left = (int16_t)(panel->left + from_x);
  InvalidateRect(dialog, bp_far(PANEL_AT), 1);
}
static void refresh_panel(uint16_t dialog) {
  enum { LEFT = 130, LINES = 7 };
  invalidate_panel(dialog, LEFT, LINES);
  CALL(production_paint_cost_panel, dialog, 0, bp_near(PANEL_AT), UNREAD);
}
static bool key_down(int16_t key) { return ((uint16_t)GetAsyncKeyState(key) & 0xfffe) != 0; }
/* How many a click adds or removes: 1, with Shift 10, with Ctrl 100, with both as many as possible. */
static uint16_t click_amount(void) {
  enum { SHIFT_AMOUNT = 10, CTRL_AMOUNT = 100 };
  if (key_down(VK_CONTROL)) return key_down(VK_SHIFT) ? MOST_OF_AN_ITEM : CTRL_AMOUNT;
  return key_down(VK_SHIFT) ? SHIFT_AMOUNT : 1;
}

/* Put an entry into the queue at a place that is free or after it; false when the queue is full. */
static bool insert_entry(uint32_t entry, int16_t at) {
  enum { MOST_ENTRIES = 40, ROOM_FOR_MORE = 4 };
  const int16_t count = edited_queue()->count;
  if (count >= MOST_ENTRIES) {
    MessageBeep(0);
    return false;
  }
  if (edited_queue()->capacity == count) g_production_list = CALL(typed_array_resize, ARG32(g_production_list), (uint16_t)(count + ROOM_FOR_MORE));
  if (count != at) {
    const uint16_t from = (uint16_t)(FP_OFF(g_production_list) + sizeof(struct ProdQueueHdr) + at * (int16_t)sizeof(uint32_t));
    CALL(crt_far_memmove, (uint16_t)(from + sizeof(uint32_t)), FP_SEG(g_production_list), from, FP_SEG(g_production_list), (uint16_t)((count - at) * (int16_t)sizeof(uint32_t)));
  }
  *edited_entry((uint16_t)at) = entry;
  edited_queue()->count++;
  return true;
}
/* The button "add": put some of the selected item behind the selected entry of the queue, or into that entry or the next one when it is the same item.
 * When the queue is full they are lost: they are taken off what is available before that is known. */
static void add_item(uint16_t dialog) {
  const uint32_t line = selected_line(dialog, ID_AVAILABLE);
  if ((int32_t)line < 0) return;
  const uint16_t n = available_in_line(line);
  uint32_t entry = *available_item(n);
  const uint16_t amount = click_amount();
  entry = with_quantity(entry, amount == 1 ? 1 : smaller(amount, prod_entry_quantity(entry)));
  change_available(n, (int16_t)-prod_entry_quantity(entry));

  const int16_t count = edited_queue()->count;
  const uint32_t queue_line = selected_line(dialog, ID_QUEUE);
  int16_t at = (int32_t)queue_line >= 0 ? (int16_t)(queue_line - 1) : (int16_t)(count > 0 ? count - 1 : 0);
  bool merges = at >= 0 && at < count && same_item(*edited_entry((uint16_t)at), entry);
  if (!merges && at < count) {
    at++;
    merges = at < count && same_item(*edited_entry((uint16_t)at), entry);
  }
  if (merges) {
    uint32_ua *old = edited_entry((uint16_t)at);
    uint16_t sum = smaller((uint16_t)(prod_entry_quantity(*old) + prod_entry_quantity(entry)), MOST_OF_AN_ITEM);
    *old = with_quantity(*old, is_auto_alchemy(*old) && sum > 1 ? 1 : sum);
  } else if (!insert_entry(entry, at)) {
    refresh_panel(dialog);
    return;
  }
  list_queue(dialog);
  send(dialog, ID_QUEUE, LB_SETCURSEL, (uint16_t)(at + 1));
  if (is_used_up(n)) list_available(dialog);
  refresh_panel(dialog);
}
/* The button "remove": give some of the selected entry of the queue back. */
static void remove_item(uint16_t dialog) {
  int32_t selected = (int32_t)selected_line(dialog, ID_QUEUE) - 1;
  if (selected < 0) return;
  const uint16_t count = edited_queue()->count;
  uint32_ua *entry = edited_entry((uint16_t)selected);
  const uint16_t n = find_available(*entry);
  const bool comes_back = is_used_up(n);
  uint16_t amount = click_amount();
  if (is_auto_alchemy(*entry)) amount = MOST_OF_AN_ITEM;
  amount = smaller(amount, prod_entry_quantity(*entry));
  change_available(n, (int16_t)amount);
  *entry = with_quantity(*entry, (uint16_t)(prod_entry_quantity(*entry) - amount));
  if (prod_entry_quantity(*entry) == 0) {
    if (selected + 1 >= count) {
      selected--;
    } else {
      const uint16_t at = (uint16_t)(FP_OFF(g_production_list) + sizeof(struct ProdQueueHdr) + (uint16_t)selected * sizeof(uint32_t));
      CALL(crt_far_memmove, at, FP_SEG(g_production_list), (uint16_t)(at + sizeof(uint32_t)), FP_SEG(g_production_list),
           (uint16_t)((count - (uint16_t)selected - 1) * (int16_t)sizeof(uint32_t)));
    }
    edited_queue()->count--;
  }
  list_queue(dialog);
  if (selected >= 0) send(dialog, ID_QUEUE, LB_SETCURSEL, (uint16_t)(selected + 1));
  if (comes_back) list_available(dialog);
  refresh_panel(dialog);
}
/* Replace the automatic items of the queue by those of a production template. */
static void load_preset(uint16_t dialog, uint16_t number) {
  const struct ZipPreset *preset = zip_preset(number);
  uint16_t room = (uint16_t)(preset->count + edited_queue()->count);
  if (room == 0) room = 1;
  const uint32_t fresh = CALL(typed_array_alloc, sizeof(uint32_t), room, QUEUE_HEAP);
  memset(FAR_AT(struct ProdQueueHdr, fresh) + 1, 0, room * sizeof(uint32_t));
  uint16_t count = 0;
  for (uint16_t n = 0; n < edited_queue()->count; n++) {
    if (!is_automatic(*edited_entry(n))) PROD_QUEUE_ENTRY(fresh, count++) = *edited_entry(n);
  }
  for (uint16_t n = 0; n < preset->count; n++) {
    const uint16_t item = preset->items[n] & ZIP_ITEM_MASK;
    if (!is_useless_item(item)) PROD_QUEUE_ENTRY(fresh, count++) = prod_entry(item, preset->items[n] >> ZIP_QUANTITY_SHIFT, PROD_CLASS_PLANET);
  }
  FAR_AT(struct ProdQueueHdr, fresh)->count = (uint8_t)count;
  CALL(typed_array_free, ARG32(g_production_list));
  g_production_list = fresh;
  set_leftovers_only((preset->kind & 1) != 0);
  show_leftovers_box(dialog);
}
/* Give everything in the queue back. */
static void give_queue_back(void) {
  for (uint16_t n = 0; n < edited_queue()->count; n++) {
    const uint32_t entry = *edited_entry(n);
    change_available(find_available(entry), (int16_t)prod_entry_quantity(entry));
  }
}
static void list_all_again(uint16_t dialog) {
  list_queue(dialog);
  send(dialog, ID_QUEUE, LB_SETCURSEL, 0);
  list_available(dialog);
  send(dialog, ID_AVAILABLE, LB_SETCURSEL, 0);
  refresh_panel(dialog);
}
/* Save the queue and go on with the next or the previous planet; with Shift only to planets with a dock. */
static void go_to_planet(uint16_t dialog, bool next) {
  enum { PANEL_LINES = 9 };
  CALL(production_close_queue, 1);
  if ((int16_t)GetKeyState(VK_SHIFT) < 0) {
    uint16_t id = CALL16(neighbour_with_dock, cursor_planet()->id, next);
    CALL(show_planet, 0, id);
  } else {
    CALL(show_planet, next ? 1 : -1, 0);
  }
  CALL(production_open_queue, 0);
  CALL(production_init_lists, dialog);
  invalidate_panel(dialog, 0, PANEL_LINES);
}
/* Change places with the entry above (by = -1) or below (1). */
static void move_entry(uint16_t dialog, int16_t by) {
  const int32_t line = (int32_t)selected_line(dialog, ID_QUEUE);
  if (line < 1 || line + by < 1 || line + by > edited_queue()->count) return;
  uint32_ua *entry = edited_entry((uint16_t)(line - 1)), *other = edited_entry((uint16_t)(line - 1 + by));
  const uint32_t moved = *entry;
  *entry = *other;
  *other = moved;
  list_queue(dialog);
  send(dialog, ID_QUEUE, LB_SETCURSEL, (uint16_t)(line + by));
  refresh_panel(dialog);
}

/* production_dialog_command: do what a control of the production dialog asks for.
 * Tag: 26:0x0e74 FUN_10c8_0e74, FAR CDECL (dialog, id, control: its window, or with ID_PRESET from the menu of the diamond the number of the template,
 * notification); no result. */
DECOMP(26, 0x0e74, production_dialog_command, FAR_CDECL)
void production_dialog_command(uint16_t dialog, uint16_t id, uint16_t control, uint16_t notification)
{
  enum { FRAME = COMMAND_FRAME, DS_PLACE = 3290, HELP_PRODUCTION = 1059 };
  FRAME_ENTER_REGS(FRAME, 2);
  switch (id) {
    case IDOK:
    case IDCANCEL:
      g_production_dialog = 0;
      CALL(window_place, dialog, DS_PLACE, SAVE_PLACE);
      EndDialog(dialog, id == IDOK);
      break;
    case ID_HELP:
      WinHelp(dialog, ds_far(g_help_file_name), HELP_ONE_TOPIC, HELP_PRODUCTION);
      break;
    case ID_LEFTOVERS: {
      const uint16_t list = GetDlgItem(dialog, ID_QUEUE);
      set_leftovers_only((send(dialog, ID_LEFTOVERS, BM_GETCHECK, 0) & 1) != 0);
      const uint16_t line = (uint16_t)SendMessage(list, LB_GETCURSEL, 0, 0);
      CALL(fill_production_list, list, ARG32(g_production_list), 0, 0); /* the years change */
      SendMessage(list, LB_SETCURSEL, line, 0);
      refresh_panel(dialog);
      break;
    }
    case ID_AVAILABLE:
    case ID_QUEUE:
      if (notification == LBN_SELCHANGE) refresh_panel(dialog);
      else if (notification == LBN_DBLCLK && id == ID_AVAILABLE) add_item(dialog);
      else if (notification == LBN_DBLCLK) remove_item(dialog);
      break;
    case ID_ADD:
      add_item(dialog);
      break;
    case ID_REMOVE:
      remove_item(dialog);
      break;
    case ID_CLEAR:
      give_queue_back();
      edited_queue()->count = 0;
      list_all_again(dialog);
      break;
    case ID_PRESET:
      give_queue_back();
      load_preset(dialog, control);
      list_all_again(dialog);
      break;
    case ID_PREVIOUS:
    case ID_NEXT:
      go_to_planet(dialog, id == ID_NEXT);
      break;
    case ID_MOVE_UP:
      move_entry(dialog, -1);
      break;
    case ID_MOVE_DOWN:
      move_entry(dialog, 1);
      break;
    default:
      break;
  }
  FRAME_LEAVE();
}

/* ---- the dialog of the production templates ("ZIP production") ---------------------------------------------------------------------- */

/* zip_prod_enable_buttons: "reset" and "rename" are for templates in use; the first one, the default for new planets, always stays as it is.
 * Tag: 26:0x33e4 FUN_10c8_33e4, FAR CDECL (dialog, preset: number); AX = what the last EnableWindow gave. */
DECOMP(26, 0x33e4, zip_prod_enable_buttons, FAR_CDECL)
uint16_t zip_prod_enable_buttons(uint16_t dialog, int16_t preset)
{
  FRAME_ENTER_REGS(0, 1);
  const uint16_t on = zip_preset((uint16_t)preset)->in_use != 0 && preset > 0;
  EnableWindow(GetDlgItem(dialog, ID_RESET), on);
  uint16_t result = EnableWindow(GetDlgItem(dialog, ID_RENAME), on);
  FRAME_LEAVE();
  return result;
}

/* zip_prod_fill_preset_list: list the items of a production template.
 * Tag: 26:0x3428 FUN_10c8_3428, FAR CDECL (dialog, preset: near pointer to the ZipPreset); no result. */
DECOMP(26, 0x3428, zip_prod_fill_preset_list, FAR_CDECL)
void zip_prod_fill_preset_list(uint16_t dialog, uint16_t preset_at)
{
  enum { FRAME = 72, NAME_AT = -70, FORMAT_AT = -30, RESEARCH_LINE_AT = -14, NAME_AND_QUANTITY = 1204, NO_ITEMS = 1203 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t list = GetDlgItem(dialog, ID_QUEUE);
  GetClientRect(dialog, bp_far(RESEARCH_LINE_AT));
  RectUA *research_line = &BP_LOCAL(RectUA, RESEARCH_LINE_AT);
  research_line->top = (int16_t)g_zip_production_text_y;
  research_line->bottom = (int16_t)(research_line->top + g_text_line_height);
  InvalidateRect(dialog, bp_far(RESEARCH_LINE_AT), 1);
  SendMessage(list, LB_RESETCONTENT, 0, 0);
  const struct ZipPreset *preset = &NEAR_AT(struct ZipPreset, preset_at);
  if (preset->in_use != 0 && preset->count != 0) {
    CALL(load_string_near, NAME_AND_QUANTITY, bp_near(FORMAT_AT));
    for (uint16_t n = 0; n < preset->count; n++) {
      const uint16_t item = preset->items[n] & ZIP_ITEM_MASK, quantity = preset->items[n] >> ZIP_QUANTITY_SHIFT;
      CALL(load_string_near, (uint16_t)(FIRST_ITEM_NAME + item), bp_near(NAME_AT));
      if (quantity == 1 || item == PROD_AUTO_ALCHEMY) {
        copy_value(bp_far(NAME_AT));
      } else {
        push16(quantity);
        push32(bp_far(NAME_AT));
        _wsprintf(ds_far(DS_TEXT_BUFFER), bp_far(FORMAT_AT), MK_FP(rt_ss, rt_sp));
        drop_words(3);
      }
      SendMessage(list, LB_ADDSTRING, 0, ds_far(DS_TEXT_BUFFER));
    }
  } else {
    SendMessage(list, LB_ADDSTRING, 0, ds_far(game_text(NO_ITEMS)));
  }
  FRAME_LEAVE();
}

enum { ZIP_FRAME = 64, FRAMED_AT = -58, ZIP_PAINT_AT = -42, ZIP_PLACE_AT = -8, DS_ZIP_PLACE = 3332, UNUSED_NAME = 1197, CUSTOM_NAME = 1198 };

static void show_selected_preset(uint16_t dialog) { CALL(zip_prod_fill_preset_list, dialog, zip_preset_at(g_zip_selected_preset)); }
/* Copy a text for a button: its '&' are doubled, or they would underline the next letter. */
static void copy_label(uint16_t to, uint16_t from) {
  const uint8_t *text = LINN(from);
  uint8_t *label = LINN(to);
  for (; *text != 0; text++) {
    *label++ = *text;
    if (*text == '&') *label++ = *text;
  }
  *label = 0;
}
/* A frame around the names of the templates, and whether the selected one leaves research only what is left over. */
static void paint_zip_dialog(uint16_t dialog) {
  enum { HEADING = 1200, FIRST_RESEARCH_TEXT = 1205, HEADING_INDENT = 8, SUNKEN_FILLED = -1 };
  const uint16_t dc = BeginPaint(dialog, bp_far(ZIP_PAINT_AT));
  RectUA *framed = &BP_LOCAL(RectUA, FRAMED_AT);
  const RectUA *last = &BP_LOCAL(RectUA, ZIP_PLACE_AT);
  GetClientRect(dialog, bp_far(ZIP_PLACE_AT));
  GetWindowRect(GetDlgItem(dialog, ID_FIRST_PRESET), bp_far(FRAMED_AT));
  ScreenToClient(dialog, bp_far(FRAMED_AT));
  GetWindowRect(GetDlgItem(dialog, ID_LAST_PRESET), bp_far(ZIP_PLACE_AT));
  ScreenToClient(dialog, bp_far(ZIP_PLACE_AT + (int16_t)offsetof(RectUA, right)));
  framed->right = last->right;
  framed->bottom = last->bottom;
  const int16_t line = (int16_t)g_text_line_height;
  CALL(inflate_rect, bp_near(FRAMED_AT), line, line >> 1);
  CALL(draw_edge, dc, bp_near(FRAMED_AT), SUNKEN_FILLED);
  use_bold(dc);
  SetBkColor(dc, g_color_btnface);
  uint16_t length = load_value(HEADING);
  TextOut(dc, (int16_t)(framed->left + HEADING_INDENT), (int16_t)(framed->top - (line >> 1)), ds_far(DS_TEXT_BUFFER), (int16_t)length);
  const struct ZipPreset *preset = zip_preset(g_zip_selected_preset);
  if (preset->in_use != 0) {
    length = load_value((uint16_t)(FIRST_RESEARCH_TEXT + preset->kind));
    TextOut(dc, framed->left, (int16_t)g_zip_production_text_y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  }
  EndPaint(dialog, bp_far(ZIP_PAINT_AT));
}
static void init_zip_dialog(uint16_t dialog) {
  enum { TITLE = 556, GAP = 2, MARGIN = 6 };
  const RectUA *window = &BP_LOCAL(RectUA, ZIP_PLACE_AT), *inside = &BP_LOCAL(RectUA, FRAMED_AT);
  SetWindowText(dialog, ds_far(game_text(TITLE)));
  GetWindowRect(dialog, bp_far(ZIP_PLACE_AT));
  GetClientRect(dialog, bp_far(FRAMED_AT));
  const int16_t border = (int16_t)(window->bottom - inside->bottom - window->top);
  GetWindowRect(GetDlgItem(dialog, ID_QUEUE), bp_far(FRAMED_AT));
  MapWindowPoints(0, dialog, bp_far(FRAMED_AT), 2);
  g_zip_production_text_y = (uint16_t)(inside->bottom + GAP);
  SetWindowPos(dialog, 0, 0, 0, (int16_t)(window->right - window->left), (int16_t)(border + inside->bottom + g_text_line_height + MARGIN), NOT_MOVED);
  CheckRadioButton(dialog, ID_FIRST_PRESET, ID_LAST_PRESET, ID_FIRST_PRESET);
  CALL(zip_prod_enable_buttons, dialog, 0);
  g_zip_selected_preset = 0;
  show_selected_preset(dialog);
  for (uint16_t n = 0; n < ZIP_PRESETS; n++) {
    if (zip_preset(n)->in_use == 0) print_value(UNUSED_NAME, (uint16_t)(n + 1));
    else copy_label(DS_TEXT_BUFFER, zip_preset_at(n));
    SetWindowText(GetDlgItem(dialog, (uint16_t)(ID_FIRST_PRESET + n)), ds_far(DS_TEXT_BUFFER));
  }
  CALL(window_place, dialog, DS_ZIP_PLACE, USE_PLACE);
  advance_tutorial();
}
/* Ask for the name of the selected template, false = cancelled. The first one has a name that stays. */
static bool rename_preset(uint16_t dialog, uint32_t procedure) {
  enum { DS_LABEL = 22694 };
  const uint16_t selected = g_zip_selected_preset;
  if (selected == 0) return true;
  if (DialogBox(g_app_instance, IDD_RENAME_BATTLE_PLAN, g_main_window, procedure) == 0) return false;
  if (NEAR_AT(uint8_t, DS_TEXT_BUFFER) == 0) print_value(CUSTOM_NAME, selected);
  strcpy(LINN(zip_preset_at(selected)), LINN(DS_TEXT_BUFFER));
  copy_label(DS_LABEL, DS_TEXT_BUFFER);
  SetWindowText(GetDlgItem(dialog, (uint16_t)(ID_FIRST_PRESET + selected)), ds_far(DS_LABEL));
  return true;
}
/* Keep the automatic items of the edited queue in the selected template. */
static void store_queue_in_preset(void) {
  struct ZipPreset *preset = zip_preset(g_zip_selected_preset);
  preset->in_use = 1;
  uint8_t stored = 0;
  for (uint16_t n = 0; n < edited_queue()->count && stored < ZIP_ITEMS; n++) {
    const uint32_t entry = *edited_entry(n);
    if (is_automatic(entry)) preset->items[stored++] = (uint16_t)(prod_entry_quantity(entry) << ZIP_QUANTITY_SHIFT | prod_entry_item(entry));
  }
  preset->count = stored;
  preset->kind = gives_leftovers_only();
}
/* The button "rename", and with `store` the one that also stores the queue in the template. */
static void change_preset(uint16_t dialog, bool store) {
  if (zip_preset(g_zip_selected_preset)->in_use != 0) copy_value(ds_far(zip_preset_at(g_zip_selected_preset)));
  else print_value(CUSTOM_NAME, g_zip_selected_preset);
  const uint32_t procedure = MakeProcInstance((uint32_t)FN_RENAMEZIPDLG, g_app_instance);
  if (rename_preset(dialog, procedure)) {
    if (store) {
      store_queue_in_preset();
      show_selected_preset(dialog);
    }
    CALL(zip_prod_enable_buttons, dialog, g_zip_selected_preset);
  }
  FreeProcInstance(procedure);
  SetFocus(dialog);
  g_ui_flags_e_maybe |= SETTINGS_TO_SAVE;
}
static uint16_t zip_dialog_command(uint16_t dialog, uint16_t id, uint16_t notification) {
  enum { HELP_TEMPLATES = 1106, CLOSED = 0xffff };
  if (notification == BN_CLICKED && id >= ID_FIRST_PRESET && id <= ID_LAST_PRESET) {
    g_zip_selected_preset = (uint16_t)(id - ID_FIRST_PRESET);
    CALL(zip_prod_enable_buttons, dialog, g_zip_selected_preset);
    show_selected_preset(dialog);
    return 0;
  }
  switch (id) {
    case IDOK:
    case IDCANCEL:
      CALL(window_place, dialog, DS_ZIP_PLACE, SAVE_PLACE);
      EndDialog(dialog, id == IDOK);
      g_zip_production_text_y = CLOSED;
      advance_tutorial();
      return 1;
    case ID_PRESET:
    case ID_RENAME:
      change_preset(dialog, id == ID_PRESET);
      return 0;
    case ID_RESET:
      zip_preset(g_zip_selected_preset)->in_use = 0;
      print_value(UNUSED_NAME, (uint16_t)(g_zip_selected_preset + 1));
      SetWindowText(GetDlgItem(dialog, (uint16_t)(ID_FIRST_PRESET + g_zip_selected_preset)), ds_far(DS_TEXT_BUFFER));
      show_selected_preset(dialog);
      g_ui_flags_e_maybe |= SETTINGS_TO_SAVE;
      return 0;
    case ID_HELP:
      WinHelp(dialog, ds_far(g_help_file_name), HELP_ONE_TOPIC, HELP_TEMPLATES);
      return 1;
    default:
      return 0;
  }
}

/* ZIPPRODDLG: the dialog procedure for the four production templates.
 * Tag: 26:0x2d26 ZIPPRODDLG, FAR PASCAL (window, message, wParam, lParam); AX = not 0 when the message is done with. */
DECOMP(26, 0x2d26, ZIPPRODDLG, FAR_PASCAL)
uint16_t ZIPPRODDLG(uint16_t dialog, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = ZIP_FRAME };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t result = 0;
  switch (message) {
    case WM_PAINT:
      paint_zip_dialog(dialog);
      result = 1;
      break;
    case WM_ERASEBKGND:
      GetClientRect(dialog, bp_far(ZIP_PLACE_AT));
      FillRect(wParam, bp_far(ZIP_PLACE_AT), g_brush_btnface);
      result = 1;
      break;
    case WM_CTLCOLOR:
      for (uint16_t id = ID_FIRST_PRESET; id <= ID_LAST_PRESET && result == 0; id++) {
        if (GetDlgItem(dialog, id) != (uint16_t)lParam) continue;
        SetBkColor(wParam, g_color_btnface);
        result = g_brush_btnface;
        break;
      }
      break;
    case WM_INITDIALOG:
      init_zip_dialog(dialog);
      result = 1;
      break;
    case WM_COMMAND:
      result = zip_dialog_command(dialog, wParam, (uint16_t)(lParam >> 16));
      break;
    default:
      break;
  }
  FRAME_LEAVE();
  return result;
}
