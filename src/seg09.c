/* Decompiled code segment 9 (NE segment 9, selector 0x0048): the pane of the selected planet and its tiles (minerals, status, starbase,
 * production, fleets in orbit), the numbers behind them, the list boxes the game draws itself and the log of the player's orders. */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/ctl.h"
#include "runtime/fp80.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/mem.h"
#include "runtime/user.h"
#include "src/crt34.h"
#include "src/info.h"
#include "src/pane.h"

enum { NOBODY = 0xffff, WHOLE_TEXT = 0, SWP_MOVE_AND_SIZE = SWP_NOZORDER | SWP_NOACTIVATE };
/* Bits of Planet.installations_2, and the name in an item record (2:0x50f8 gives a far pointer to one). */
enum { ALL_TO_RESEARCH = 1 << 23, NO_SCANNER = 0x1f000, ITEM_NAME = 8 };

/* ---- A tile ------------------------------------------------------------------------------------------------------------------------------- */

/* draw_tile_frame: draw the edge, the title and the open/close button of a tile.
 * Tag: 9:0x0a18 FUN_1040_0a18, FAR CDECL (dc, tile, place: out, near pointer to a rectangle, title: near pointer); AX = 1 when the tile is open.
 * place becomes the room below the title. */
DECOMP(9, 0x0a18, draw_tile_frame, FAR_CDECL)
uint16_t draw_tile_frame(uint16_t dc, uint16_t tile_at, uint16_t place_at, uint16_t title)
{
  enum { FRAME = 10, BOX_AT = -10, COLUMN_STEP = 198, LEFT = 4, WIDTH = 190, BUTTON_WIDTH = 17, ALL_OF_IT = 0xffff };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  RectUA *place = &NEAR_AT(RectUA, place_at), *box = &BP_LOCAL(RectUA, BOX_AT);
  bool open = (tile->flags & TILE_OPEN) != 0, captions = (tile->flags & TILE_VALUES_ONLY) == 0;
  place->left = (int16_t)((tile->flags & TILE_COLUMN) * COLUMN_STEP + LEFT);
  place->right = (int16_t)(place->left + WIDTH);
  place->top = (int16_t)tile->top;
  place->bottom = (int16_t)(place->top + (open ? tile->height : g_text_line_height + 3));
  if (captions || (tile->flags & TILE_NAMES_THING) != 0) {
    if (captions) CALL(draw_edge, dc, place_at, 0);
    *box = *place;
    CALL(inflate_rect, bp_near(BOX_AT), 0xffff, 0xffff);
    int16_t title_bottom = (int16_t)(box->top + g_text_line_height + 2);
    box->bottom = title_bottom;
    use_bold(dc);
    SetTextColor(dc, g_color_btntext);
    SetBkColor(dc, g_color_btnface);
    if (captions) CALL(draw_edge, dc, bp_near(BOX_AT), 0);
    CALL(draw_text_in_rect, dc, bp_near(BOX_AT), title, ALL_OF_IT);
    SetRect(bp_far(BOX_AT), (int16_t)(place->right - BUTTON_WIDTH), (int16_t)(place->top + 1), place->right, (int16_t)(title_bottom + 1));
    CALL(draw_button, dc, bp_near(BOX_AT), BUTTON_BAR | BUTTON_NO_SHAFT | BUTTON_NO_FRAME | (open ? BUTTON_UP : BUTTON_DOWN), 0, 0);
    SelectObject(dc, g_brush_btnshadow);
    fill_box(dc, (int16_t)(place->right - BUTTON_WIDTH - 1), (int16_t)(place->top + 1), 1, (int16_t)(box->bottom - place->top - 1));
  }
  place->top = (int16_t)(place->top + g_text_line_height + 4);
  FRAME_LEAVE();
  return open;
}

/* draw_picture_tile: the tile with the name and the picture of the selected planet or fleet and the buttons Previous, Next and Rename.
 * Tag: 9:0x2280 FUN_1040_2280, FAR CDECL (dc, tile, thing); no result. Rename is for fleets only. */
DECOMP(9, 0x2280, draw_picture_tile, FAR_CDECL)
void draw_picture_tile(uint16_t dc, uint16_t tile_at, uint16_t thing)
{
  enum {
    FRAME = 24, PLACE_AT = -20, MARGIN = 12, PICTURES = 28, FIRST_PICTURE = 8, IN_A_ROW = 7, PICTURE = 64, EDGE = 70, BUTTONS_LEFT = 95, COMPACT = 8,
    NOTHING = 0xffff
  };
  FRAME_ENTER_REGS(FRAME, 2);
  struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
  int16_t id = NEAR_AT(int16_ua, thing), picture = 0;
  uint16_t title;
  if (g_selection_kind_maybe == KIND_PLANET) {
    title = CALL16(table_string_text, id);
    picture = (int16_t)((int16_t)(id + FIRST_PICTURE) % PICTURES);
  } else {
    title = CALL16(fleet_description, id);
  }
  if ((tile->flags & TILE_HIDE) != 0) {
    for (uint16_t n = PANE_PREVIOUS; n <= PANE_RENAME; n++) show_button(n, SW_HIDE);
    tile->flags &= (uint16_t)~TILE_HIDE;
  }
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(PLACE_AT), title) == 0) {
    for (uint16_t n = PANE_PREVIOUS; n <= PANE_RENAME; n++) show_button(n, SW_HIDE);
    FRAME_LEAVE();
    return;
  }
  int16_t x = (int16_t)(place->left + MARGIN), right = (int16_t)(place->right - MARGIN);
  int16_t y = (int16_t)(place->top + ((g_ui_flags_c_maybe & COMPACT) != 0 ? 2 : 6));
  if (g_selection_kind_maybe == KIND_FLEET) {
    CALL(draw_fleet_picture, DS_CURRENT_FLEET, MEM_SEL_DGROUP, dc, x, y, 1, NOTHING, 0, 0, NOTHING, 0);
  } else {
    /* an edge of two pixels, dark at the left and top, and a black line inside it */
    uint16_t old = SelectObject(dc, g_brush_btnshadow);
    fill_box(dc, x, y, EDGE, 2);
    fill_box(dc, x, (int16_t)(y + 2), 2, EDGE - 2);
    SelectObject(dc, g_brush_btnhighlight);
    fill_box(dc, (int16_t)(x + 2), (int16_t)(y + EDGE - 2), EDGE - 2, 2);
    fill_box(dc, (int16_t)(x + EDGE - 2), (int16_t)(y + 2), 2, EDGE - 4);
    fill_box(dc, (int16_t)(x + 1), (int16_t)(y + EDGE - 1), 1, 1);
    fill_box(dc, (int16_t)(x + EDGE - 1), (int16_t)(y + 1), 1, 1);
    PatBlt(dc, (int16_t)(x + 2), (int16_t)(y + 2), EDGE - 4, 1, BLACKNESS);
    PatBlt(dc, (int16_t)(x + 2), (int16_t)(y + 3), 1, EDGE - 5, BLACKNESS);
    PatBlt(dc, (int16_t)(x + 3), (int16_t)(y + EDGE - 3), EDGE - 5, 1, BLACKNESS);
    PatBlt(dc, (int16_t)(x + EDGE - 3), (int16_t)(y + 3), 1, EDGE - 6, BLACKNESS);
    SelectObject(dc, old);
    SelectPalette(dc, g_palette, 0);
    RealizePalette(dc);
    CALL(draw_bitmap, dc, x + 3, y + 3, PICTURE, PICTURE, g_res_handle_70, picture % IN_A_ROW * PICTURE, picture / IN_A_ROW * PICTURE, PICTURE, PICTURE,
         ARG32(SRCCOPY));
  }
  if ((tile->flags & TILE_VALUES_ONLY) == 0) {
    int16_t height = (int16_t)((int16_t)(3 * g_text_line_height) >> 1), button_x = (int16_t)(x + BUTTONS_LEFT), width = (int16_t)(right - button_x);
    bool compact = (g_ui_flags_c_maybe & COMPACT) != 0;
    y = (int16_t)(y - (compact ? 2 : 4));
    if (compact) height = (int16_t)(height - 2);
    uint16_t last = g_selection_kind_maybe == KIND_FLEET ? PANE_RENAME : PANE_NEXT;
    for (uint16_t n = PANE_PREVIOUS; n <= last; n++) {
      SetWindowPos(g_pane_buttons[n], 0, button_x, y, width, height, SWP_MOVE_AND_SIZE);
      show_button(n, SW_SHOW);
      y = (int16_t)(y + height + ((g_ui_flags_c_maybe & COMPACT) != 0 ? 2 : 3));
    }
  }
  FRAME_LEAVE();
}

/* Take every control of the pane away, and the places the mouse can hit. */
static void hide_all_controls(void)
{
  for (uint16_t n = 0; n < PANE_BUTTONS; n++) show_button(n, SW_HIDE);
  for (uint16_t n = 0; n < 3; n++) ShowWindow(g_order_combos[n], SW_HIDE);
  ShowWindow(g_hwnd_text_control_a_maybe, SW_HIDE);
  ShowWindow(g_fleets_combo, SW_HIDE);
  ShowWindow(g_battle_plan_combo, SW_HIDE);
  ShowWindow(g_waypoint_list, SW_HIDE);
  ShowWindow(g_fleet_composition_list, SW_HIDE);
  ShowWindow(g_production_list_box, SW_HIDE);
  ShowWindow(g_repeat_orders_box, SW_HIDE);
  for (uint16_t n = 0; n < PANE_SPOTS; n++) remove_spot(n);
}

/* draw_pane: draw some tiles of the pane of the selected planet or fleet; with nothing selected, take all its controls away.
 * Tag: 9:0x07e0 FUN_1040_07e0, FAR CDECL (dc: 0 to use an own one, parts: PART_* bits); no result.
 * A player who is out of the game reads Deceased across the empty pane. */
DECOMP(9, 0x07e0, draw_pane, FAR_CDECL)
void draw_pane(uint16_t dc, uint16_t parts)
{
  enum { FRAME = 32, CLIENT_AT = -8, NOTHING = 0xffff, DECEASED = 783, DECEASED_LENGTH = 8, PLAYER_OUT = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_selected_object_id_maybe == NOTHING) {
    hide_all_controls();
    if ((NEAR_AT(struct Player, DS_PLAYERS + g_current_player * sizeof(struct Player)).turn_flags & PLAYER_OUT) != 0 && dc != 0) {
      GetClientRect(g_hwnd_top_left_panel_maybe, bp_far(CLIENT_AT));
      SetBkColor(dc, g_color_btnface);
      SetTextColor(dc, g_color_btntext);
      uint16_t text = game_text(DECEASED);
      CALL(draw_text_diagonal, dc, bp_near(CLIENT_AT), text, DECEASED_LENGTH);
    }
    FRAME_LEAVE();
    return;
  }
  bool fleet = g_selection_kind_maybe == KIND_FLEET, own_dc = dc == 0;
  uint16_t tiles = fleet ? DS_FLEET_TILES : DS_PLANET_TILES, count = fleet ? FLEET_TILES : PLANET_TILES;
  uint16_t thing = fleet ? DS_CURRENT_FLEET : DS_CURSOR_PLANET;
  if (own_dc) dc = GetDC(g_hwnd_top_left_panel_maybe);
  uint16_t old_font = SelectObject(dc, g_font_arial_8pt);
  uint32_t old_background = SetBkColor(dc, g_color_btnface), old_color = SetTextColor(dc, g_color_btntext);
  uint16_t asked = (uint16_t)(((parts & PART_REPAINT) != 0) << TILE_REPAINT_BIT | ((parts & PART_VALUES_ONLY) != 0) << TILE_VALUES_ONLY_BIT);
  for (uint16_t n = 0; n < count; n++) {
    uint16_t tile_at = (uint16_t)(tiles + n * sizeof(struct PaneTile));
    struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
    if ((tile->parts & parts) == 0) continue;
    tile->flags = (uint16_t)((tile->flags & ~(TILE_REPAINT | TILE_VALUES_ONLY)) | asked);
    CALL_AT(tile->draw, dc, tile_at, (tile->flags & TILE_OTHERS) != 0 ? 0 : thing);
  }
  SetTextColor(dc, old_color);
  SetBkColor(dc, old_background);
  SelectObject(dc, old_font);
  if (own_dc) ReleaseDC(g_hwnd_top_left_panel_maybe, dc);
  FRAME_LEAVE();
}

/* set_pane_title: put the name of the selected planet or fleet into the title bar of the pane.
 * Tag: 9:0x2a0e FUN_1040_2a0e, FAR CDECL (window); no result. */
DECOMP(9, 0x2a0e, set_pane_title, FAR_CDECL)
void set_pane_title(uint16_t window)
{
  enum { FRAME = 30, TITLE_AT = -30, PLANET_VIEW = 809, PLANET = 810 };
  FRAME_ENTER_REGS(FRAME, 1);
  uint16_t title;
  if (g_selection_kind_maybe == KIND_PLANET) {
    uint16_t name = CALL16(table_string_text, cursor_planet()->id);
    CALL(load_string_near, PLANET, bp_near(TITLE_AT));
    lstrcat(bp_far(TITLE_AT), ds_far(name));
    title = bp_near(TITLE_AT);
  } else if (g_selection_kind_maybe == KIND_FLEET) {
    title = CALL16(fleet_description, g_current_fleet_id);
  } else {
    title = game_text(PLANET_VIEW);
  }
  SetWindowText(window, ds_far(title));
  FRAME_LEAVE();
}

/* ---- The tiles of a planet ----------------------------------------------------------------------------------------------------------------- */

/* draw_minerals_tile: Minerals On Hand, with the mines and the factories.
 * Tag: 9:0x0b9e FUN_1040_0b9e, FAR CDECL (dc, tile, planet: near pointer, 0 for the selected one); no result. */
DECOMP(9, 0x0b9e, draw_minerals_tile, FAR_CDECL)
void draw_minerals_tile(uint16_t dc, uint16_t tile_at, uint16_t planet_at)
{
  enum {
    FRAME = 24, PLACE_AT = -24, MARGIN = 4, TITLE = 784, MINES = 785, MINES_LENGTH = 5, FACTORIES = 786, FACTORIES_LENGTH = 9, KILOTONS = 875,
    MINES_AT_WORK = 735, NO_FACTORIES = 1243
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
  if ((tile->flags & TILE_HIDE) != 0)
    for (uint16_t spot = SPOT_MINERALS; spot <= SPOT_SCANNER; spot++) remove_spot(spot);
  uint16_t title = game_text(TITLE);
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(PLACE_AT), title) != 0) {
    if (planet_at == 0) planet_at = DS_CURSOR_PLANET;
    const struct Planet *planet = &NEAR_AT(struct Planet, planet_at);
    bool captions = (tile->flags & TILE_VALUES_ONLY) == 0;
    int16_t width = (int16_t)g_text_width_8_chars, line = (int16_t)g_text_line_height;
    int16_t x = (int16_t)(place->left + MARGIN), y = place->top, right = (int16_t)(place->right - MARGIN);
    SetRect(ds_far(spot_at(SPOT_MINERALS)), x, y, right, (int16_t)(y + 3 * line));
    for (uint16_t n = 0; n < 3; n++) {
      if (captions) {
        use_bold(dc);
        SetTextColor(dc, g_cargo_colors[n]);
        uint32_t name = ds_far(g_cargo_names[n]);
        TextOut(dc, x, y, name, (int16_t)lstrlen(name));
      }
      use_plain(dc);
      SetTextColor(dc, g_color_btntext);
      uint16_t length = print_long_value(KILOTONS, planet->surface_cargo[n]);
      CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
      y = (int16_t)(y + line);
    }
    draw_line(dc, place->left, y, (int16_t)(place->right - place->left));
    y++;
    SetRect(ds_far(spot_at(SPOT_MINES)), x, y, right, (int16_t)(y + 2 * line));
    width = (int16_t)(2 * width);

    if (captions) {
      use_bold(dc);
      text_at(dc, x, y, MINES, MINES_LENGTH);
      use_plain(dc);
    }
    uint16_t length;
    if (is_alternate_reality(g_current_player)) {
      uint16_t mines = CALL16(planet_mines_at_work, planet_at, MEM_SEL_DGROUP);
      length = print_value(MINES_AT_WORK, mines);
    } else {
      uint16_t most = CALL16(planet_max_mines, planet_at, MEM_SEL_DGROUP, g_current_player, 0);
      length = print_two(game_text(OF_TEXT), (planet->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT, most);
    }
    CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
    y = (int16_t)(y + line);

    if (captions) {
      use_bold(dc);
      text_at(dc, x, y, FACTORIES, FACTORIES_LENGTH);
      use_plain(dc);
    }
    if (is_alternate_reality(g_current_player)) {
      length = load_value(NO_FACTORIES);
    } else {
      uint16_t most = CALL16(planet_max_factories, planet_at, MEM_SEL_DGROUP, g_current_player, 0);
      length = print_two(game_text(OF_TEXT), (uint16_t)(planet->installations >> PLANET_FACTORIES_SHIFT), most);
    }
    CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  }
  FRAME_LEAVE();
}

/* best_planet_defense: find the best defense the current player can build.
 * Tag: 9:0x1586 FUN_1040_1586, FAR CDECL (out: near pointer to the 8 bytes of an item reference); AX = 1 when there is one, else 0 (and the
 * reference is that of the first defense). */
DECOMP(9, 0x1586, best_planet_defense, FAR_CDECL)
uint16_t best_planet_defense(uint16_t out)
{
  enum { FRAME = 12, ITEM_AT = -12, NUMBER_AT = -10, PLANET_ITEMS = 32768, FIRST_DEFENSE = 9, DEFENSES = 5, USABLE = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  BP_LOCAL(uint16_ua, ITEM_AT) = PLANET_ITEMS;
  uint8_t *number = &BP_LOCAL(uint8_t, NUMBER_AT);
  *number = FIRST_DEFENSE;
  int16_t usable = 0;
  while (CALL16(check_item_usable, bp_near(ITEM_AT)) == USABLE) {
    ++*number;
    if (++usable == DEFENSES) break;
  }
  *number = (uint8_t)(FIRST_DEFENSE + (usable > 0 ? usable - 1 : 0));
  CALL(check_item_usable, bp_near(ITEM_AT));
  memcpy(LINN(out), &BP_LOCAL(uint8_t, ITEM_AT), 8);
  FRAME_LEAVE();
  return usable > 0;
}

/* Copy the name of the thing with the number `number` (from 1) of the planet list into the text buffer; none for 0. The length, 0 for "measure it". */
static uint16_t value_planet_name(uint16_t number)
{
  if (number == 0) return load_value(NONE_TEXT);
  uint16_t name = CALL16(planet_name, (&g_planet_name_numbers)[(int16_t)number - 1]);
  copy_value(ds_far(name));
  return WHOLE_TEXT;
}

/* draw_status_tile: Status: population, resources, scanner and defenses of the selected planet.
 * Tag: 9:0x0ee0 FUN_1040_0ee0, FAR CDECL (dc, tile, a word it does not read); no result; x87 for the defense coverage. */
DECOMP(9, 0x0ee0, draw_status_tile, FAR_CDECL)
void draw_status_tile(uint16_t dc, uint16_t tile_at)
{
  enum {
    FRAME = 36, PLACE_AT = -26, DEFENSE_AT = -34, LEAKS_AT = -18, INNER_RANGE_AT = -14, MARGIN = 4, PEOPLE_PER_COLONIST = 100,
    TITLE = 888, RESOURCES = 787, RESOURCES_MEASURED = 15, RESOURCES_LENGTH = 14, POPULATION = 788, POPULATION_LENGTH = 10,
    SCANNER_TYPE = 789, SCANNER_TYPE_LENGTH = 12, SCANNER_RANGE = 790, SCANNER_RANGE_LENGTH = 13, TWO_RANGES = 791, LIGHT_YEARS = 792, LY = 793,
    DEFENSES = 794, DEFENSES_LENGTH = 8, DEFENSE_TYPE = 795, DEFENSE_TYPE_LENGTH = 12, COVERAGE = 796, COVERAGE_LENGTH = 12,
    NOT_APPLICABLE = 1243, ORGANIC = 1246
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
  uint16_t title = game_text(TITLE);
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(PLACE_AT), title) == 0) {
    FRAME_LEAVE();
    return;
  }
  const struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  const struct Planet *planet = cursor_planet();
  const bool captions = (tile->flags & TILE_VALUES_ONLY) == 0;
  const int16_t line = (int16_t)g_text_line_height;
  int16_t x = (int16_t)(place->left + MARGIN), right = (int16_t)(place->right - MARGIN), y = place->top;
  use_bold(dc);
  int16_t width = (int16_t)(right - text_width(dc, game_text(RESOURCES), RESOURCES_MEASURED) - x);

  if (captions) text_at(dc, x, y, POPULATION, POPULATION_LENGTH);
  use_plain(dc);
  SetRect(ds_far(spot_at(SPOT_POPULATION)), x, y, right, (int16_t)(y + line));
  push16((uint16_t)width);
  uint16_t length = CALL16(format_with_commas, DS_TEXT_BUFFER, ARG32(planet->surface_cargo[3] * PEOPLE_PER_COLONIST));
  drop_words(1);
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  y = (int16_t)(y + line);

  if (captions) {
    use_bold(dc);
    text_at(dc, x, y, RESOURCES, RESOURCES_LENGTH);
    use_plain(dc);
  }
  SetRect(ds_far(spot_at(SPOT_RESOURCES)), x, y, right, (int16_t)(y + line));
  int16_t resources = CALLS(planet_resources_per_year, DS_CURSOR_PLANET, MEM_SEL_DGROUP, g_current_player), kept = resources;
  if ((planet->installations_2 & ALL_TO_RESEARCH) == 0)
    kept = (int16_t)(kept - MulDiv(resources, NEAR_AT(struct Player, DS_PLAYERS + g_current_player * sizeof(struct Player)).research_percent, 100));
  length = print_two(game_text(OF_TEXT), (uint16_t)kept, (uint16_t)resources);
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  y = (int16_t)(y + line);
  draw_line(dc, place->left, y, (int16_t)(place->right - place->left));
  y++;

  if (captions) {
    use_bold(dc);
    text_at(dc, x, y, SCANNER_TYPE, SCANNER_TYPE_LENGTH);
    use_plain(dc);
  }
  SetRect(ds_far(spot_at(SPOT_SCANNER)), x, y, right, (int16_t)(y + 2 * line));
  int16_t range = 0;
  bool scanner = true;
  if (is_alternate_reality(g_current_player)) {
    load_value(ORGANIC);
  } else if ((planet->installations_2 & NO_SCANNER) == NO_SCANNER) {
    load_value(NONE_TEXT);
    scanner = false;
  } else {
    CALL(best_planet_scanner, bp_near(DEFENSE_AT));
    copy_value(BP_LOCAL(uint32_ua, DEFENSE_AT + 4) + ITEM_NAME);
  }
  if (scanner) range = CALLS(planet_scanner_range, DS_CURSOR_PLANET, MEM_SEL_DGROUP, bp_near(INNER_RANGE_AT));
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, WHOLE_TEXT, width);
  y = (int16_t)(y + line);

  if (captions) {
    use_bold(dc);
    text_at(dc, x, y, SCANNER_RANGE, SCANNER_RANGE_LENGTH);
    use_plain(dc);
  }
  if (range > 0) {
    int16_t inner_range = BP_LOCAL(int16_ua, INNER_RANGE_AT);
    if (inner_range > 0) length = print_two(game_text(TWO_RANGES), (uint16_t)inner_range, (uint16_t)range);
    else length = print_value(range < 100 ? LIGHT_YEARS : LY, (uint16_t)range);
  } else {
    load_value(NONE_TEXT);
    length = WHOLE_TEXT;
  }
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  y = (int16_t)(y + line);
  draw_line(dc, place->left, y, (int16_t)(place->right - place->left));
  y++;

  if (captions) {
    use_bold(dc);
    text_at(dc, x, y, DEFENSES, DEFENSES_LENGTH);
  }
  use_plain(dc);
  SetRect(ds_far(spot_at(SPOT_DEFENSES)), x, y, right, (int16_t)(y + 3 * line));
  if (is_alternate_reality(g_current_player)) {
    length = load_value(NOT_APPLICABLE);
  } else {
    uint16_t most = CALL16(planet_max_defenses, DS_CURSOR_PLANET, MEM_SEL_DGROUP, g_current_player, 0);
    length = print_two(game_text(OF_TEXT), (uint16_t)(planet->installations_2 & PLANET_DEFENSES_MASK), most);
  }
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  y = (int16_t)(y + line);

  if (captions) {
    use_bold(dc);
    text_at(dc, x, y, DEFENSE_TYPE, DEFENSE_TYPE_LENGTH);
    use_plain(dc);
  }
  bool defended = (planet->installations_2 & PLANET_DEFENSES_MASK) != 0;
  if (defended) {
    CALL(best_planet_defense, bp_near(DEFENSE_AT));
    copy_value(BP_LOCAL(uint32_ua, DEFENSE_AT + 4) + ITEM_NAME);
  } else {
    load_value(is_alternate_reality(g_current_player) ? NOT_APPLICABLE : NONE_TEXT);
  }
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, WHOLE_TEXT, width);
  y = (int16_t)(y + line);

  if (captions) {
    use_bold(dc);
    text_at(dc, x, y, COVERAGE, COVERAGE_LENGTH);
    use_plain(dc);
  }
  if (defended) {
    CALL(planet_defense_leaks, DS_CURSOR_PLANET, MEM_SEL_DGROUP, bp_near(LEAKS_AT), 0);
    FloatUA *leaks = &BP_LOCAL(FloatUA, LEAKS_AT);
    float covered = fp80_to_f32(fp80_sub(fp80_from_i32(1), fp80_from_f32(*leaks)));
    int16_t percent = (int16_t)fp80_to_i32_ftol(fp80_mul(fp80_from_f32(100.0f), fp80_from_f32(covered)));
    Fp80 rest = fp80_add(fp80_mul(fp80_from_i16(percent), fp80_from_f64(-0.01)), fp80_from_f32(covered));
    int16_t hundredths = (int16_t)fp80_to_i32_ftol(fp80_mul(rest, fp80_from_f64(10000.0)));
    length = print_two(g_fmt_ptr_decimal_pair_maybe, (uint16_t)percent, (uint16_t)hundredths);
  } else {
    length = load_value(is_alternate_reality(g_current_player) ? NOT_APPLICABLE : NONE_TEXT);
  }
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  FRAME_LEAVE();
}

/* draw_warp_bar: draw the speed of a mass driver, or of a fleet that travels through one, as a bar with the text Warp n.
 * Tag: 9:0x1c74 FUN_1040_1c74, FAR CDECL (dc, place: near pointer to a rectangle, best: the safe speed, negative for one more, warp); no result.
 * The bar is purple up to the safe speed, yellow for the next two and red above. */
DECOMP(9, 0x1c74, draw_warp_bar, FAR_CDECL)
void draw_warp_bar(uint16_t dc, uint16_t place, int16_t best, int16_t warp)
{
  enum { FRAME = 16, AMOUNT_AT = -16, BRUSH_AT = -12, SLOWEST = 5, BELOW_THE_BAR = 4, YELLOW_ABOVE = 3, WARP = 856, SEE_THROUGH = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t one_more = best < 0;
  use_bold(dc);
  if (warp < SLOWEST) warp = SLOWEST;
  if (best < 0) best = (int16_t)-best;
  int32_t total = (int16_t)(best - 1);
  int16_t limit = (int16_t)(one_more + best);
  uint16_t brush = limit >= warp ? g_brush_purple : (int16_t)(limit + YELLOW_ABOVE) > warp ? g_brush_yellow : g_brush_red;
  BP_LOCAL(uint16_ua, BRUSH_AT) = brush;
  BP_LOCAL(int32_ua, AMOUNT_AT) = (int16_t)(warp - BELOW_THE_BAR);
  uint32_t shown = CALL(draw_stacked_bar, dc, place, 1, bp_near(AMOUNT_AT), bp_near(BRUSH_AT), ARG32(total));
  int16_t old_mode = SetBkMode(dc, SEE_THROUGH);
  uint16_t length = print_long_value(WARP, shown + BELOW_THE_BAR);
  GetTextExtent(dc, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  CALL(draw_text_in_rect, dc, place, DS_TEXT_BUFFER, length);
  SetBkMode(dc, old_mode);
  FRAME_LEAVE();
}

/* draw_starbase_tile: the starbase of the selected planet: dock, armor, shields, damage and its mass driver.
 * Tag: 9:0x15fe FUN_1040_15fe, FAR CDECL (dc, tile, a word it does not read); no result. */
DECOMP(9, 0x15fe, draw_starbase_tile, FAR_CDECL)
void draw_starbase_tile(uint16_t dc, uint16_t tile_at)
{
  enum {
    FRAME = 32, PLACE_AT = -32, TWO_DRIVERS_AT = -24, MARGIN = 4, DARK_RED = 127, UNLIMITED = 0xffff, TWENTIETHS = 5, HULL_DOCK = 52,
    NO_STARBASE = 818, DOCK = 819, DOCK_LENGTH = 13, ARMOR = 820, ARMOR_LENGTH = 5, SHIELDS = 821, SHIELDS_LENGTH = 7, DAMAGE = 822, DAMAGE_LENGTH = 6,
    POINTS = 823, DRIVER = 824, DRIVER_LENGTH = 11, WARP = 621, DESTINATION = 1124, SET_DESTINATION = 889, NO_LIMIT = 732, NAME_MASK = 1023,
    WARP_SHIFT = 10, WARP_MASK = 15, SLOWEST_WARP = 4, SET_DESTINATION_DOWN = 1
  };
  FRAME_ENTER_REGS(FRAME, 2);
  struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  const struct Planet *planet = cursor_planet();
  const bool starbase = (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0;
  if ((tile->flags & TILE_HIDE) != 0) {
    for (uint16_t spot = SPOT_SET_DESTINATION; spot <= SPOT_DRIVER; spot++) remove_spot(spot);
    tile->flags &= (uint16_t)~TILE_HIDE;
  }
  uint32_t design_at = 0;
  uint16_t title = DS_TEXT_BUFFER;
  if (starbase) {
    uint32_t designs = NEAR_AT(uint32_ua, DS_SB_DESIGNS + g_current_player * sizeof(uint32_t));
    design_at = designs + (planet->starbase & PLANET_STARBASE_DESIGN_MASK) * sizeof(struct ShipDesign);
    copy_value(design_at + offsetof(struct ShipDesign, name));
  } else {
    title = game_text(NO_STARBASE);
  }
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(PLACE_AT), title) == 0) {
    FRAME_LEAVE();
    return;
  }
  const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
  const int16_t line = (int16_t)g_text_line_height;
  int16_t x = (int16_t)(place->left + MARGIN), y = place->top, right = (int16_t)(place->right - MARGIN);
  SetRect(bp_far(PLACE_AT), (int16_t)(x - 2), y, (int16_t)(right + 2), (int16_t)(place->bottom - 2));
  FillRect(dc, bp_far(PLACE_AT), g_brush_btnface);
  if (!starbase) {
    SetRect(ds_far(spot_at(SPOT_STARBASE)), SPOT_GONE_TOP, SPOT_GONE_TOP, SPOT_GONE_BOTTOM, SPOT_GONE_BOTTOM);
    *pane_spot(SPOT_DRIVER_WARP) = *pane_spot(SPOT_STARBASE);
    *pane_spot(SPOT_DRIVER) = *pane_spot(SPOT_STARBASE);
    FRAME_LEAVE();
    return;
  }
  SetRect(ds_far(spot_at(SPOT_STARBASE)), x, y, right, (int16_t)(y + 4 * line));
  use_bold(dc);
  int16_t width = (int16_t)(right - text_width(dc, game_text(DOCK), DOCK_LENGTH) - x);
  text_at(dc, x, y, DOCK, DOCK_LENGTH);
  use_plain(dc);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  uint16_t dock = *FAR_AT(uint16_ua, CALL(kind4000_400_record, design->hull) + HULL_DOCK), length;
  if (dock == 0) length = load_value(NONE_TEXT);
  else if (dock == UNLIMITED) length = load_value(NO_LIMIT);
  else length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_ptr_word_maybe, dock);
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  y = (int16_t)(y + line);

  use_bold(dc);
  text_at(dc, x, y, ARMOR, ARMOR_LENGTH);
  length = design->strength == 0 ? load_value(NONE_TEXT) : print_long_value(POINTS, design->strength);
  use_plain(dc);
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  y = (int16_t)(y + line);

  use_bold(dc);
  text_at(dc, x, y, SHIELDS, SHIELDS_LENGTH);
  uint32_t shields = CALL(design_shield_strength_maybe, ARG32(design_at), g_current_player);
  length = shields == 0 ? load_value(NONE_TEXT) : print_long_value(POINTS, shields);
  use_plain(dc);
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  y = (int16_t)(y + line);

  use_bold(dc);
  text_at(dc, x, y, DAMAGE, DAMAGE_LENGTH);
  use_plain(dc);
  uint16_t damage = (uint16_t)((uint16_t)planet->starbase >> 4); /* in 1/500 of the armor */
  uint32_t old_color = 0;
  if (damage != 0) {
    if (damage < TWENTIETHS) damage = TWENTIETHS;
    length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_percent, damage / TWENTIETHS);
    old_color = SetTextColor(dc, DARK_RED);
  } else {
    length = load_value(NONE_TEXT);
  }
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  y = (int16_t)(y + line);
  if (damage != 0) SetTextColor(dc, old_color);
  draw_line(dc, place->left, y, (int16_t)(place->right - place->left));
  y++;

  use_bold(dc);
  SetRect(ds_far(spot_at(SPOT_DRIVER)), x, y, right, (int16_t)(y + line));
  text_at(dc, x, y, DRIVER, DRIVER_LENGTH);
  int16_t warp = CALLS(planet_mass_driver_warp, DS_CURSOR_PLANET, MEM_SEL_DGROUP, bp_near(TWO_DRIVERS_AT));
  const bool two_drivers = BP_LOCAL(uint16_ua, TWO_DRIVERS_AT) != 0;
  if (warp > 0) {
    length = print_value(WARP, (uint16_t)warp);
    if (two_drivers) NEAR_AT(uint8_t, DS_TEXT_BUFFER + length++) = '+';
  } else {
    length = (uint16_t)_wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(game_text(NONE_TEXT)), MK_FP(rt_ss, rt_sp));
  }
  use_plain(dc);
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  y = (int16_t)(y + line);

  use_bold(dc);
  length = load_value(DESTINATION);
  TextOut(dc, x, y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  length = value_planet_name(g_cursor_what_word & NAME_MASK);
  use_plain(dc);
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, width);
  y = (int16_t)(y + line);

  int16_t button_width = (int16_t)((int16_t)(right - x) / 3);
  SetRect(ds_far(spot_at(SPOT_SET_DESTINATION)), x, y, (int16_t)(x + button_width), (int16_t)(y + line + 6));
  uint16_t text = game_text(SET_DESTINATION);
  CALL(draw_button, dc, spot_at(SPOT_SET_DESTINATION), warp == 0 ? BUTTON_NO_ARROW | BUTTON_DISABLED : BUTTON_NO_ARROW,
       g_ui_flags_d_maybe & SET_DESTINATION_DOWN, text);
  if (warp > 0) {
    SetRect(ds_far(spot_at(SPOT_DRIVER_WARP)), (int16_t)(x + button_width + MARGIN), (int16_t)(y + 3), right, (int16_t)(y + line + 3));
    CALL(draw_warp_bar, dc, spot_at(SPOT_DRIVER_WARP), two_drivers ? -warp : warp, (g_cursor_what_word >> WARP_SHIFT & WARP_MASK) + SLOWEST_WARP);
  } else {
    SetRect(ds_far(spot_at(SPOT_DRIVER_WARP)), SPOT_GONE_TOP, SPOT_GONE_TOP, SPOT_GONE_BOTTOM, SPOT_GONE_BOTTOM);
    *pane_spot(SPOT_DRIVER) = *pane_spot(SPOT_DRIVER_WARP);
  }
  FRAME_LEAVE();
}

/* production_item_finish_turns: say when an item of the production queue will be ready.
 * Tag: 9:0x2112 FUN_1040_2112, FAR CDECL (planet: far pointer, queue: far pointer, 0 for that of the planet, item: its index, first, last: near
 * pointers to the years the first and the last of it are ready in, or 0); AX = near pointer to the text buffer with the text. */
DECOMP(9, 0x2112, production_item_finish_turns, FAR_CDECL)
uint16_t production_item_finish_turns(uint32_t planet, uint32_t queue, int16_t item, uint16_t first_out, uint16_t last_out)
{
  enum {
    FRAME = 10, FIRST_AT = -4, LAST_AT = -6, TOO_LONG = 100, UNKNOWN = 590, FROM_YEAR = 798, BETWEEN_YEARS = 799, YEARS = 800, NEVER = 801, SKIPPED = 802,
    AS_NEEDED = 803, DS_PLURAL_S = 2166, AUTO_BUILD_ITEMS = 7
  };
  FRAME_ENTER_REGS(FRAME, 2);
  if (queue == 0) queue = FAR_AT(struct Planet, planet)->queue;
  CALL(production_simulate_queue, ARG32(planet), ARG32(queue), item, bp_near(FIRST_AT), bp_near(LAST_AT));
  int16_t first = BP_LOCAL(int16_ua, FIRST_AT), last = BP_LOCAL(int16_ua, LAST_AT);
  if (first == TOO_LONG) {
    uint16_t text = NEVER;
    if (queue != 0 && (int16_t)FAR_AT(struct ProdQueueHdr, queue)->count > item) {
      const struct ProdItem *entry = FAR_REC(struct ProdItem, FP_SEG(queue), FP_OFF(queue) + sizeof(struct ProdQueueHdr) + item * (int32_t)sizeof(struct ProdItem));
      if (prod_item_class(entry) == PROD_CLASS_PLANET && prod_item_index(entry) < AUTO_BUILD_ITEMS) text = UNKNOWN;
    }
    load_value(text);
  } else if (last == TOO_LONG) {
    print_value(FROM_YEAR, (uint16_t)first);
  } else if (last != first) {
    print_two(game_text(BETWEEN_YEARS), (uint16_t)first, (uint16_t)last);
  } else if (first == 0) {
    load_value(SKIPPED);
  } else if (first == -1) {
    load_value(AS_NEEDED);
  } else {
    print_value(YEARS, (uint16_t)first);
    if (first != 1) strcat(LINN(DS_TEXT_BUFFER), LINN(DS_PLURAL_S));
  }
  if (first_out != 0) NEAR_AT(uint16_ua, first_out) = BP_LOCAL(uint16_ua, FIRST_AT);
  if (last_out != 0) NEAR_AT(uint16_ua, last_out) = BP_LOCAL(uint16_ua, LAST_AT);
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

static void hide_production_controls(void)
{
  ShowWindow(g_production_list_box, SW_HIDE);
  show_button(PANE_CHANGE, SW_HIDE);
  show_button(PANE_CLEAR, SW_HIDE);
}

/* draw_production_tile: Production: the list of what the planet builds, when the selected item is ready, and where new ships are sent.
 * Tag: 9:0x1d64 FUN_1040_1d64, FAR CDECL (dc, tile, planet: near pointer); no result. */
DECOMP(9, 0x1d64, draw_production_tile, FAR_CDECL)
void draw_production_tile(uint16_t dc, uint16_t tile_at, uint16_t planet_at)
{
  enum {
    FRAME = 72, PLACE_AT = -22, CLIENT_AT = -30, TEXT_AT = -70, MARGIN = 4, COMPACT = 8, TITLE = 797, COMPLETION = 530, ROUTE_TO = 1242, ROUTE = 890,
    GAP = 8, ROUTE_DOWN_BIT = 5
  };
  FRAME_ENTER_REGS(FRAME, 2);
  struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  const struct Planet *planet = &NEAR_AT(struct Planet, planet_at);
  if ((tile->flags & TILE_HIDE) != 0) {
    hide_production_controls();
    remove_spot(SPOT_ROUTE);
    tile->flags &= (uint16_t)~TILE_HIDE;
  }
  uint16_t title = game_text(TITLE);
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(PLACE_AT), title) == 0) {
    hide_production_controls();
    FRAME_LEAVE();
    return;
  }
  const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT), *client = &BP_LOCAL(RectUA, CLIENT_AT);
  const int16_t line = (int16_t)g_text_line_height;
  int16_t x = (int16_t)(place->left + MARGIN), right = (int16_t)(place->right - MARGIN), y = (int16_t)(place->top + MARGIN);
  int16_t width = (int16_t)(right - x);
  GetClientRect(g_production_list_box, bp_far(CLIENT_AT));
  g_production_list_height = (uint16_t)(((g_ui_flags_c_maybe & COMPACT) != 0 ? 3 : 5) * (line + 2));
  int16_t too_high = (int16_t)(g_production_list_height - client->bottom + client->top);
  uint16_t how = SWP_MOVE_AND_SIZE;
  if (width == (int16_t)g_production_list_width && too_high >= 0 && line > too_high) how |= SWP_NOSIZE;
  else g_production_list_width = (uint16_t)width;
  SetWindowPos(g_production_list_box, 0, x, y, width, (int16_t)g_production_list_height, how);
  ShowWindow(g_production_list_box, SW_SHOW);
  GetClientRect(g_production_list_box, bp_far(CLIENT_AT));
  g_production_list_height = (uint16_t)(client->bottom - client->top);
  y = (int16_t)(y + g_production_list_height + MARGIN);

  int16_t selected = (int16_t)SendMessage(g_production_list_box, LB_GETCURSEL, 0, 0);
  if (selected < 0) selected = 0;
  uint16_t length = 0;
  if (planet->queue != 0 && FAR_AT(struct ProdQueueHdr, planet->queue)->count != 0) {
    CALL(production_item_finish_turns, planet_at, MEM_SEL_DGROUP, 0, 0, selected, 0, 0);
    length = (uint16_t)strlen(LINN(DS_TEXT_BUFFER));
  } else {
    NEAR_AT(uint8_t, DS_TEXT_BUFFER) = 0;
  }
  int16_t room = width;
  if (length != 0) {
    use_bold(dc);
    int16_t caption = (int16_t)CALL16(load_string_near, COMPLETION, bp_near(TEXT_AT));
    TextOut(dc, x, y, bp_far(TEXT_AT), caption);
    room = (int16_t)(right - (int16_t)GetTextExtent(dc, bp_far(TEXT_AT), caption) - x);
    use_plain(dc);
  }
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, room);
  y = (int16_t)(y + line);

  use_bold(dc);
  int16_t caption = (int16_t)CALL16(load_string_near, ROUTE_TO, bp_near(TEXT_AT));
  TextOut(dc, x, y, bp_far(TEXT_AT), caption);
  room = (int16_t)(right - (int16_t)GetTextExtent(dc, bp_far(TEXT_AT), caption) - x);
  length = value_planet_name(cursor_planet()->route_target & PLANET_ROUTE_TARGET_MASK);
  use_plain(dc);
  CALL(draw_text_right, dc, right, y, DS_TEXT_BUFFER, length, room);
  y = (int16_t)(y + line);

  int16_t button_width = (int16_t)((int16_t)(width - 2 * GAP) / 3), button_x = x;
  for (uint16_t n = PANE_CHANGE; n <= PANE_CLEAR; n++) {
    SetWindowPos(g_pane_buttons[n], 0, button_x, y, button_width, (int16_t)((line >> 1) + line), SWP_MOVE_AND_SIZE);
    show_button(n, SW_SHOW);
    button_x = (int16_t)(button_x + button_width + GAP);
  }
  uint32_t queue = cursor_planet()->queue;
  EnableWindow(g_pane_buttons[PANE_CLEAR], queue != 0 && FAR_AT(struct ProdQueueHdr, queue)->count != 0);
  SetRect(ds_far(spot_at(SPOT_ROUTE)), button_x, y, (int16_t)(button_x + button_width), (int16_t)((line >> 1) + y + line));
  uint16_t text = game_text(ROUTE);
  CALL(draw_button, dc, spot_at(SPOT_ROUTE), BUTTON_NO_ARROW, g_ui_flags_d_maybe >> ROUTE_DOWN_BIT & 1, text);
  FRAME_LEAVE();
}

static void hide_fleets_controls(void)
{
  for (uint16_t n = PANE_CARGO; n <= PANE_MERGE; n++) show_button(n, SW_HIDE);
  ShowWindow(g_fleets_combo, SW_HIDE);
}

/* draw_fleets_tile: Fleets in Orbit of the selected planet, or Other Fleets Here for a fleet: the list, and fuel and cargo of the one chosen in it.
 * Tag: 9:0x2586 FUN_1040_2586, FAR CDECL (dc, tile, fleet: near pointer to the selected one, 0 for a planet); no result. */
DECOMP(9, 0x2586, draw_fleets_tile, FAR_CDECL)
void draw_fleets_tile(uint16_t dc, uint16_t tile_at, uint16_t fleet_at)
{
  enum {
    FRAME = 168, PLACE_AT = -38, GAUGE_AT = -30, FOUND_AT = -166, MARGIN = 4, COMPACT = 8, IN_ORBIT = 807, OTHERS_HERE = 808, CARGO = 728, CARGO_LENGTH = 6,
    FUEL = 729, FUEL_LENGTH = 5, KIND_OF_FUEL = 4, KIND_OF_CARGO = 5, NOT_SELECTED = -1, FULLY_KNOWN = 7, LIST_LINES = 5, GAP = 8, NO_GAUGES_SHOWN = 1
  };
  FRAME_ENTER_REGS(FRAME, 2);
  struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  if ((tile->flags & TILE_HIDE) != 0) {
    hide_fleets_controls();
    tile->flags &= (uint16_t)~TILE_HIDE;
    remove_spot(SPOT_OTHER_FUEL);
    remove_spot(SPOT_OTHER_CARGO);
  }
  uint16_t title = game_text(fleet_at == 0 ? IN_ORBIT : OTHERS_HERE);
  if (CALL16(draw_tile_frame, dc, tile_at, bp_near(PLACE_AT), title) == 0) {
    hide_fleets_controls();
    FRAME_LEAVE();
    return;
  }
  const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
  const int16_t line = (int16_t)g_text_line_height, step = (int16_t)(line + 4);
  int16_t x = (int16_t)(place->left + MARGIN), right = (int16_t)(place->right - MARGIN), y = (int16_t)(place->top + 2), width = (int16_t)(right - x);
  uint16_t how = SWP_MOVE_AND_SIZE;
  if (width == (int16_t)g_fleets_combo_width) how |= SWP_NOSIZE;
  else g_fleets_combo_width = (uint16_t)width;
  SetWindowPos(g_fleets_combo, 0, x, y, width, (int16_t)(LIST_LINES * g_combo_height), how);
  ShowWindow(g_fleets_combo, SW_SHOW);
  y = (int16_t)(y + g_combo_height + 3);

  int32_t selected = (int32_t)SendMessage(g_fleets_combo, CB_GETCURSEL, 0, 0);
  EnableWindow(g_pane_buttons[PANE_CARGO], selected != NOT_SELECTED);
  const struct Fleet *own = fleet_at == 0 ? NULL : &NEAR_AT(struct Fleet, fleet_at);
  uint16_t own_id = own ? own->id : NOBODY;
  uint16_t planet_id = own_id != NOBODY ? own->planet_id : cursor_planet()->id;
  bool found = selected != NOT_SELECTED && CALL16(nth_object_at_goto_place_maybe, planet_id, selected, bp_near(FOUND_AT), own_id) != 0;
  /* what nth_object_at_goto_place_maybe leaves: the id, the kind and a copy of the fleet, or of the packet */
  const uint16_t kind = BP_LOCAL(uint16_ua, FOUND_AT + 2);
  const struct Fleet *other = &BP_LOCAL(struct Fleet, FOUND_AT + 4);
  const uint32_t other_at = bp_far(FOUND_AT + 4);
  bool packet = found && kind == KIND_PACKET;
  EnableWindow(g_pane_buttons[PANE_GOTO_FLEET], found && !packet && other->owner == g_current_player);
  remove_spot(SPOT_OTHER_FUEL);
  remove_spot(SPOT_OTHER_CARGO);
  bool unknown = !packet && other->version != FULLY_KNOWN;

  if ((g_ui_flags_c_maybe & COMPACT) == 0) {
    RectUA *gauge = &BP_LOCAL(RectUA, GAUGE_AT);
    bool gauges = found && !unknown;
    int16_t caption = 0;
    if (gauges) {
      use_bold(dc);
      caption = text_width(dc, game_text(CARGO), CARGO_LENGTH);
    }
    if (gauges && !packet) {
      text_at(dc, x, y, FUEL, FUEL_LENGTH);
      SetRect(bp_far(GAUGE_AT), (int16_t)(caption + x), y, right, (int16_t)(y + line));
      if (own_id != NOBODY) *pane_spot(SPOT_OTHER_FUEL) = *gauge;
      CALL(draw_cargo_gauge, dc, bp_near(GAUGE_AT), ARG32(other_at), KIND_OF_FUEL);
    } else if ((tile->flags & TILE_VALUES_ONLY) != 0 || (g_ui_flags_a_maybe & NO_GAUGES_SHOWN) != unknown) {
      SetRect(bp_far(GAUGE_AT), x, y, right, (int16_t)(2 * step + y));
      FillRect(dc, bp_far(GAUGE_AT), g_brush_btnface);
    }
    g_ui_flags_a_maybe = (uint8_t)((g_ui_flags_a_maybe & ~NO_GAUGES_SHOWN) | unknown);
    if (!packet) y = (int16_t)(y + step);
    if (gauges) {
      text_at(dc, x, y, CARGO, CARGO_LENGTH);
      SetRect(bp_far(GAUGE_AT), (int16_t)(caption + x), y, right, (int16_t)(y + line));
      *pane_spot(SPOT_OTHER_CARGO) = *gauge;
      if (packet) {
        CALL(draw_packet_gauge, dc, bp_near(GAUGE_AT), ARG32(other_at), KIND_OF_CARGO);
        OffsetRect(bp_far(GAUGE_AT), 0, step);
        FillRect(dc, bp_far(GAUGE_AT), g_brush_btnface);
        y = (int16_t)(y + step);
      } else {
        CALL(draw_cargo_gauge, dc, bp_near(GAUGE_AT), ARG32(other_at), KIND_OF_CARGO);
      }
    }
    y = (int16_t)(y + step);
  }

  /* Goto, Merge and Cargo from left to right */
  int16_t button_width = (int16_t)((int16_t)(width - 2 * GAP) / 3), button_x = x;
  for (uint16_t n = PANE_CARGO; n <= PANE_MERGE; n++) {
    SetWindowPos(g_pane_buttons[(n + 1) % 3], 0, button_x, y, button_width, (int16_t)((line >> 1) + line), SWP_MOVE_AND_SIZE);
    if (n != PANE_MERGE || own != NULL) show_button(n, SW_SHOW);
    button_x = (int16_t)(button_x + button_width + GAP);
  }
  EnableWindow(g_pane_buttons[PANE_MERGE], (own_id == NOBODY || !unknown) && !packet);
  FRAME_LEAVE();
}

/* ---- The window of the pane ---------------------------------------------------------------------------------------------------------------- */

/* A control of the pane, made at a place that the tiles change when they draw themselves. */
static uint16_t make_control(uint16_t pane, uint16_t class_name, uint32_t text, uint32_t style, int16_t width, int16_t height, uint16_t font)
{
  enum { ANYWHERE = 100 };
  uint16_t control = CreateWindow(ds_far(class_name), text, style, ANYWHERE, ANYWHERE, width, height, pane, 0, g_app_instance, 0);
  SendMessage(control, WM_SETFONT, font, 0);
  return control;
}

static void create_pane_controls(uint16_t pane)
{
  enum {
    COMBO = WS_CHILD | WS_VSCROLL | CBS_DROPDOWNLIST, SORTED_OWNER_DRAWN = CBS_OWNERDRAWFIXED | CBS_HASSTRINGS,
    LIST = WS_CHILD | WS_BORDER | WS_VSCROLL, LIST_OF_LINES = LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS, 
    EDIT = WS_CHILD | WS_BORDER | ES_RIGHT, WIDE = 200, LOW = 80, HIGH = 160, EDIT_HEIGHT = 50, EDIT_LETTERS = 4,
    DS_ORDERS_NAME = 2108, DS_BATTLE_NAME = 2114, DS_SHIPS_NAME = 2123, DS_SHIP_LIST_NAME = 2130, DS_COMPOSITION_NAME = 2137, DS_PRODUCTION_NAME = 2149,
    FIRST_TASK = 99, TASKS = 10, FIRST_BUTTON_TEXT = 411, REPEAT_ORDERS = 782, BUTTON_WIDTH = 100, CHECK_BOX_WIDTH = 150, WINDOW_PROC = -4,
    CLIENT_AT = -20
  };
  for (uint16_t n = 0; n < 3; n++)
    g_order_combos[n] =
        make_control(pane, g_class_name_combobox, ds_far(DS_ORDERS_NAME), n == 1 ? COMBO | SORTED_OWNER_DRAWN : COMBO, WIDE, n == 2 ? HIGH : LOW, g_font_arial_bold_8pt);
  for (uint16_t n = 0; n < TASKS; n++) {
    uint16_t task = game_text(FIRST_TASK + n);
    SendMessage(g_order_combos[0], CB_ADDSTRING, 0, ds_far(task));
  }

  g_hwnd_text_control_a_maybe = CreateWindow(ds_far(g_class_name_edit), 0, EDIT, 100, 100, WIDE, EDIT_HEIGHT, pane, 0, g_app_instance, 0);
  SendMessage(g_hwnd_text_control_a_maybe, EM_LIMITTEXT, EDIT_LETTERS, 0);
  SendMessage(g_hwnd_text_control_a_maybe, WM_SETFONT, g_font_arial_bold_8pt, 0);
  g_edit_window_proc = GetWindowLong(g_hwnd_text_control_a_maybe, WINDOW_PROC);
  SetWindowLong(g_hwnd_text_control_a_maybe, WINDOW_PROC, g_fake_edit_proc_instance);

  g_battle_plan_combo = make_control(pane, g_class_name_combobox, ds_far(DS_BATTLE_NAME), COMBO, WIDE, LOW, g_font_arial_bold_8pt);
  g_fleets_combo = make_control(pane, g_class_name_combobox, ds_far(DS_SHIPS_NAME), COMBO | SORTED_OWNER_DRAWN, WIDE, LOW, g_font_arial_bold_8pt);
  GetClientRect(g_fleets_combo, bp_far(CLIENT_AT));
  g_combo_height = (uint16_t)BP_LOCAL(RectUA, CLIENT_AT).bottom;
  g_waypoint_list = make_control(pane, g_class_name_listbox, ds_far(DS_SHIP_LIST_NAME), LIST | LBS_NOTIFY | LBS_DISABLENOSCROLL, WIDE, LOW, g_font_arial_bold_8pt);
  g_fleet_composition_list = make_control(pane, g_class_name_listbox, ds_far(DS_COMPOSITION_NAME), LIST | LIST_OF_LINES, WIDE, LOW, g_font_arial_8pt);
  g_production_list_box = make_control(pane, g_class_name_listbox, ds_far(DS_PRODUCTION_NAME), LIST | LIST_OF_LINES, WIDE, LOW, g_font_arial_8pt);

  for (uint16_t n = 0; n < PANE_BUTTONS; n++) {
    uint16_t text = game_text(FIRST_BUTTON_TEXT + n);
    g_pane_buttons[n] =
        make_control(pane, g_button_class_name_ptr, ds_far(text), WS_CHILD, BUTTON_WIDTH, (int16_t)(2 * g_text_line_height), g_font_arial_bold_8pt);
  }
  uint16_t text = game_text(REPEAT_ORDERS);
  g_repeat_orders_box = make_control(pane, g_button_class_name_ptr, ds_far(text), WS_CHILD | BS_AUTOCHECKBOX, CHECK_BOX_WIDTH, (int16_t)g_text_line_height,
                                     g_font_arial_bold_8pt);
}

/* F in the pane: show the first planet of the player, or the first fleet when that planet is shown already. */
static void show_first_own_thing(void)
{
  const struct Planet *planet = FAR_AT(struct Planet, NEAR_AT(uint32_ua, DS_PLANET_PTR));
  for (int16_t n = 0; n < (int16_t)g_planet_count; n++) {
    if (planet[n].owner != g_current_player) continue;
    if (g_selection_kind_maybe == KIND_PLANET && planet[n].id == g_selected_object_id_maybe) break;
    CALL(show_planet, 0, planet[n].id);
    return;
  }
  const uint32_ua *fleets = FAR_AT(uint32_ua, NEAR_AT(uint32_ua, DS_FLEET_PTRS));
  for (int16_t n = 0; n < (int16_t)g_fleet_count && fleets[n] != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, fleets[n]);
    if (fleet->owner != g_current_player) continue;
    if (g_selection_kind_maybe != KIND_FLEET || fleet->id != g_selected_object_id_maybe) CALL(show_fleet, 0, fleet->id);
    return;
  }
}

/* A button or list of the pane of a planet was used. False when the message goes on to DefWindowProc. */
static bool planet_pane_command(uint16_t control, uint16_t what)
{
  enum { FOUND_AT = -180, SELECTION_CHANGED = 1, NOT_SELECTED = -1, REALLY_CLEAR = 481, YES_OR_NO = 8228, ANSWER_YES = 6, DESIGNER_WIDTH = 610, DESIGNER_HEIGHT = 470,
         TUTORIAL = 8, TUTORIAL_PRODUCTION = 4 };
  if (control == g_fleets_combo) {
    if (what == SELECTION_CHANGED) CALL(draw_pane, 0, PART_REPAINT | PART_FLEETS);
    return false;
  }
  bool pressed = what == 0;
  if (pressed && (control == g_pane_buttons[PANE_PREVIOUS] || control == g_pane_buttons[PANE_NEXT])) {
    uint16_t next = control == g_pane_buttons[PANE_NEXT];
    if (GetKeyState(VK_SHIFT) < 0) {
      uint16_t planet = CALL16(neighbour_with_dock, cursor_planet()->id, next);
      CALL(show_planet, 0, planet);
    } else {
      CALL(show_planet, next ? 1 : -1, 0);
    }
  } else if (pressed && (control == g_pane_buttons[PANE_CARGO] || control == g_pane_buttons[PANE_GOTO_FLEET])) {
    bool cargo = control == g_pane_buttons[PANE_CARGO];
    int32_t selected = (int32_t)SendMessage(g_fleets_combo, CB_GETCURSEL, 0, 0);
    bool found = selected != NOT_SELECTED && CALL16(nth_object_at_goto_place_maybe, cursor_planet()->id, selected, bp_near(FOUND_AT), NOBODY) != 0;
    if (cargo && !found) return true;
    uint32_t thing = BP_LOCAL(uint32_ua, FOUND_AT);
    if (cargo) CALL(open_cargo_dialog, cursor_planet()->id, 1, ARG32(thing), 0);
    else if (found && thing >> 16 == KIND_FLEET) CALL(show_fleet, 0, thing);
  } else if (pressed && control == g_pane_buttons[PANE_MERGE]) {
    CALL(open_ship_designer, DESIGNER_WIDTH, DESIGNER_HEIGHT);
  } else if (pressed && control == g_pane_buttons[PANE_CHANGE]) {
    CALL(production_dialog, 0);
  } else if (pressed && control == g_pane_buttons[PANE_CLEAR]) {
    if (CALL16(show_message, REALLY_CLEAR, YES_OR_NO) != ANSWER_YES) return true;
    CALL(production_dialog, 1);
  } else {
    if (control == g_production_list_box && what == SELECTION_CHANGED) {
      CALL(draw_pane, 0, PART_PRODUCTION);
      if ((g_ui_flags_b_maybe & TUTORIAL) != 0) {
        g_frame_flags_b_maybe |= TUTORIAL_PRODUCTION;
        CALL(next_tutorial_step);
      }
    }
    return false;
  }
  SetFocus(g_main_window);
  return true;
}

/* The cursor for the place of the mouse in the pane, or 0. */
static uint16_t pane_cursor(uint16_t window)
{
  enum { MOUSE_AT = -4, CLIENT_AT = -12 };
  GetCursorPos(bp_far(MOUSE_AT));
  ScreenToClient(window, bp_far(MOUSE_AT));
  GetClientRect(window, bp_far(CLIENT_AT));
  uint32_t mouse = BP_LOCAL(uint32_ua, MOUSE_AT);
  if (PtInRect(bp_far(CLIENT_AT), mouse) == 0) return 0;
  uint16_t cursor = CALL16(fleet_pane_mouse, ARG32(mouse), 0, 1, 0);
  return cursor != 0 ? cursor : CALL16(planet_pane_mouse, ARG32(mouse), 0, 1, 0);
}

/* PLANETWNDPROC: the window procedure of the pane of the selected planet or fleet.
 * Tag: 9:0x0000 PLANETWNDPROC, FAR PASCAL (window, message, wParam, lParam). */
DECOMP(9, 0x0000, PLANETWNDPROC, FAR_PASCAL)
uint32_t PLANETWNDPROC(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 180, PAINT_AT = -52, CLIENT_AT = -20, SMALLEST = 99, FOCUS_OF_NOTHING = -2, LINE_INSET = -4, NO_ITEM = 0xffff, MDI_ACTIVATE = 546 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t answer = 0;
  uint16_t control = (uint16_t)lParam;
  switch (message) {
    case WM_CREATE:
      CALL(set_pane_title, window);
      create_pane_controls(window);
      break;
    case WM_PAINT: {
      push16(PART_ALL); /* lies on the stack already while BeginPaint has the window erased */
      uint16_t dc = BeginPaint(window, bp_far(PAINT_AT));
      drop_words(1);
      CALL(draw_pane, dc, PART_ALL);
      EndPaint(window, bp_far(PAINT_AT));
      break;
    }
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(CLIENT_AT));
      FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (control != g_repeat_orders_box) goto unhandled;
      SetBkColor(wParam, g_color_btnface);
      SetTextColor(wParam, g_color_btntext);
      answer = g_brush_btnface;
      break;
    case WM_SETCURSOR: {
      uint16_t cursor = pane_cursor(window);
      if (cursor == 0) goto unhandled;
      SetCursor(cursor);
      answer = 1;
      break;
    }
    case WM_GETMINMAXINFO: {
      PointUA *smallest = FAR_AT(PointUA, lParam) + 3; /* ptMinTrackSize */
      smallest->x = (int16_t)(2 * (g_frame_width + SMALLEST));
      smallest->y = (int16_t)(2 * (g_frame_height + SMALLEST) + g_caption_height);
      goto unhandled;
    }
    case WM_DRAWITEM: {
      const DRAWITEMSTRUCT16 *item = FAR_AT(DRAWITEMSTRUCT16, lParam);
      if (item->itemID == NO_ITEM) CALL(draw_item_focus, ARG32(lParam), FOCUS_OF_NOTHING);
      else if (item->itemAction == ODA_DRAWENTIRE || item->itemAction == ODA_SELECT || item->itemAction == ODA_FOCUS) CALL(draw_list_item, ARG32(lParam), LINE_INSET);
      answer = 1;
      break;
    }
    case WM_MEASUREITEM:
      *FAR_AT(uint16_ua, lParam + 8) = (uint16_t)(g_text_line_height + 2); /* itemHeight */
      answer = 1;
      break;
    case WM_CHAR:
      if (wParam == 'f' || wParam == 'F') show_first_own_thing();
      break;
    case WM_COMMAND:
      if (g_selection_kind_maybe == KIND_FLEET) CALL(fleet_pane_command, window, wParam, ARG32(lParam));
      else if (!planet_pane_command(control, (uint16_t)(lParam >> 16))) goto unhandled;
      break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
      SetFocus(g_main_window);
      CALL(planet_pane_click, ARG32(lParam), wParam, message == WM_RBUTTONDOWN);
      break;
    case MDI_ACTIVATE:
      g_hwnd_zoomable_window_maybe = wParam != 0 ? window : 0;
      break;
    default:
    unhandled:
      answer = DefWindowProc(window, message, wParam, lParam);
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- What a planet can do for its people --------------------------------------------------------------------------------------------------- */

static uint16_t race_of(uint16_t player) { return (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)); }
static int16_t race_number(uint16_t player, uint16_t attribute) { return CALLS(race_attribute, race_of(player), attribute); }

/* planet_value: how good a planet is for the race of a player.
 * Tag: 9:0x474c FUN_1040_474c, FAR CDECL (planet: far pointer, player); AX = percent: 100 = ideal, below 0 = nobody can live there.
 * An axis at its ideal value or one the race does not feel counts fully; the squares of the three axes are added up, and an axis in the outer half
 * of the range takes some more off. Outside the range every point costs a percent, 15 at most for each axis. */
DECOMP(9, 0x474c, planet_value, FAR_CDECL)
int16_t planet_value(uint32_t planet_at, uint16_t player)
{
  enum { FRAME = 26, FULL = 100, ONE = 10000, WORST = 15, AXES = 3, DS_A_THIRD = 8024, DS_ROUND = 8032 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  const struct Player *race = player_row(player);
  int32_t squares = 0, outside = 0, factor = ONE;
  for (uint16_t axis = 0; axis < AXES; axis++) {
    int16_t now = (int8_t)planet->env_current[axis], ideal = race->env_center[axis], low = race->env_low[axis], high = race->env_high[axis];
    if (high < 0) { /* the race does not feel it */
      squares += ONE;
    } else if (low <= now && now <= high) {
      int16_t away = abs16(diff16((uint16_t)now, (uint16_t)ideal)), reach = (int16_t)(ideal > now ? ideal - low : high - ideal);
      int16_t good = (int16_t)(FULL - idiv16((int16_t)(away * FULL), reach));
      squares += good * good;
      int16_t outer = (int16_t)(2 * away - reach);
      if (outer > 0) factor = idiv32(mul32((int16_t)(2 * reach - outer), factor), (int16_t)(2 * reach));
    } else {
      int16_t beyond = (int16_t)(low > now ? low - now : now - high);
      outside += beyond > WORST ? WORST : beyond;
    }
  }
  int16_t value = (int16_t)-outside;
  if (outside == 0) {
    Fp80 root = crt_sqrt_34_0d68(fp80_mul(fp80_from_i32(squares), fp80_from_f64(NEAR_AT(double, DS_A_THIRD))));
    int32_t mean = fp80_to_i32_ftol(fp80_add(root, fp80_from_f64(NEAR_AT(double, DS_ROUND))));
    value = (int16_t)idiv32(mul32(mean, factor), ONE);
  }
  FRAME_LEAVE();
  return value;
}

/* terraform_limits: how far the current player can terraform a planet.
 * Tag: 9:0x5220 FUN_1040_5220, FAR CDECL (planet: far pointer, lowest, highest, cost: out, near pointers to three words each, better: 1 = toward the
 * ideal values of the race, 0 = away from them); AX = 1 when anything can be changed. A limit is 0xffff where nothing can be done.
 * The host has no race: the owner of the planet counts. */
DECOMP(9, 0x5220, terraform_limits, FAR_CDECL)
uint16_t terraform_limits(uint32_t planet_at, uint16_t lowest_at, uint16_t highest_at, uint16_t cost_at, uint16_t better)
{
  enum {
    FRAME = 34, ITEM_AT = -26, NUMBER_AT = -24, RECORD_AT = -22, TERRAFORMING = 8192, TOTAL_ITEMS = 8, AXIS_ITEMS = 4, AXES = 3, USABLE = 1, ITEM_RANGE = 52,
    ITEM_COST = 42, NOTHING = 0xffff, SMALLEST = 1, LARGEST = 99
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  uint16_t real_player = g_current_player;
  if (real_player == NO_PLAYER) g_current_player = planet->owner;
  uint16_ua *lowest = LINN(lowest_at), *highest = LINN(highest_at), *cost = LINN(cost_at);
  int16_t range[AXES] = {0, 0, 0};
  bool possible = false;

  /* the best total terraforming, then what is better for a single axis */
  BP_LOCAL(uint16_ua, ITEM_AT) = TERRAFORMING;
  for (int16_t axis = -1; axis < AXES; axis++) {
    int32_t first = axis < 0 ? 0 : TOTAL_ITEMS + axis * AXIS_ITEMS, number = axis < 0 ? TOTAL_ITEMS : AXIS_ITEMS;
    while (--number >= 0) {
      BP_LOCAL(uint8_t, NUMBER_AT) = (uint8_t)(first + number);
      if (CALL16(check_item_usable, bp_near(ITEM_AT)) == USABLE) break;
    }
    if (number < 0) continue;
    uint32_t item = BP_LOCAL(uint32_ua, RECORD_AT);
    int16_t reach = *FAR_AT(int16_ua, item + ITEM_RANGE);
    for (int16_t n = 0; n < AXES; n++) {
      if (axis >= 0 && (n != axis || reach <= range[n])) continue;
      range[n] = reach;
      cost[n] = *FAR_AT(uint16_ua, item + ITEM_COST);
      possible = true;
    }
  }

  if (possible) {
    const struct Player *race = player_row(g_current_player);
    for (uint16_t axis = 0; axis < AXES; axis++) {
      int16_t low = -1, high = -1, now = (int8_t)planet->env_current[axis], original = (int8_t)planet->env_original[axis], ideal = race->env_center[axis];
      if (range[axis] != 0 && race->env_low[axis] != -1) {
        low = (int16_t)(original - range[axis]);
        high = (int16_t)(original + range[axis]);
        low = now <= low ? -1 : low < SMALLEST ? SMALLEST : low;
        high = now >= high ? -1 : high > LARGEST ? LARGEST : high;
        if (better != 0) {
          if (ideal <= now) high = -1;
          if (ideal >= now) low = -1;
          if (low != -1 && low < ideal) low = ideal;
          if (high != -1 && high > ideal) high = ideal;
        } else {
          int16_t away = abs16((int16_t)(now - ideal));
          int16_t away_low = low != -1 ? abs16((int16_t)(low - ideal)) : 0, away_high = high != -1 ? abs16((int16_t)(high - ideal)) : 0;
          if ((away >= away_low && away >= away_high) || away_high > away_low) low = -1;
          if ((away >= away_low && away >= away_high) || away_high <= away_low) high = -1;
        }
      }
      lowest[axis] = (uint16_t)low;
      highest[axis] = (uint16_t)high;
    }
    possible = false;
    for (uint16_t axis = 0; axis < AXES; axis++) possible |= highest[axis] != NOTHING || lowest[axis] != NOTHING;
  }
  g_current_player = real_player;
  FRAME_LEAVE();
  return possible;
}

/* planet_value_for_player: the value of a planet after the best terraforming the current player can do.
 * Tag: 9:0x462a FUN_1040_462a, FAR CDECL (planet: far pointer, player); AX = percent like 9:0x474c. The planet is changed while it is valued. */
DECOMP(9, 0x462a, planet_value_for_player, FAR_CDECL)
int16_t planet_value_for_player(uint32_t planet_at, uint16_t player)
{
  enum { FRAME = 34, COST_AT = -28, LOWEST_AT = -16, HIGHEST_AT = -10, AXES = 3, BETTER = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t value;
  if (CALL16(terraform_limits, ARG32(planet_at), bp_near(LOWEST_AT), bp_near(HIGHEST_AT), bp_near(COST_AT), BETTER) == 0) {
    value = CALLS(planet_value, ARG32(planet_at), player);
  } else {
    struct Planet *planet = FAR_AT(struct Planet, planet_at);
    const struct Player *race = player_row(player);
    const int16_ua *lowest = &BP_LOCAL(int16_ua, LOWEST_AT), *highest = &BP_LOCAL(int16_ua, HIGHEST_AT);
    uint8_t before[AXES];
    memcpy(before, planet->env_current, AXES);
    for (uint16_t axis = 0; axis < AXES; axis++) {
      int16_t now = (int8_t)planet->env_current[axis], ideal = race->env_center[axis], wanted = -1;
      if (race->env_low[axis] == -1 || ideal == now) continue;
      if (ideal > now && highest[axis] > now) wanted = ideal < highest[axis] ? ideal : highest[axis];
      if (ideal < now && lowest[axis] != -1 && lowest[axis] < now) wanted = ideal > lowest[axis] ? ideal : lowest[axis];
      if (wanted != -1) planet->env_current[axis] = (uint8_t)wanted;
    }
    value = CALLS(planet_value, ARG32(planet_at), g_current_player);
    memcpy(planet->env_current, before, AXES);
  }
  FRAME_LEAVE();
  return value;
}

/* terraform_steps_left: by how many points the current player can still improve a planet, all axes together.
 * Tag: 9:0x51bc FUN_1040_51bc, FAR CDECL (planet: far pointer); AX = the number of points. */
DECOMP(9, 0x51bc, terraform_steps_left, FAR_CDECL)
int16_t terraform_steps_left(uint32_t planet_at)
{
  enum { FRAME = 18, COST_AT = -18, LOWEST_AT = -12, HIGHEST_AT = -6, AXES = 3, BETTER = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t steps = 0;
  if (CALL16(terraform_limits, ARG32(planet_at), bp_near(LOWEST_AT), bp_near(HIGHEST_AT), bp_near(COST_AT), BETTER) != 0) {
    const struct Planet *planet = FAR_AT(struct Planet, planet_at);
    const int16_ua *lowest = &BP_LOCAL(int16_ua, LOWEST_AT), *highest = &BP_LOCAL(int16_ua, HIGHEST_AT);
    for (uint16_t axis = 0; axis < AXES; axis++) {
      int16_t now = (int8_t)planet->env_current[axis];
      if (lowest[axis] != -1) steps = (int16_t)(steps + now - lowest[axis]);
      if (highest[axis] != -1) steps = (int16_t)(steps + highest[axis] - now);
    }
  }
  FRAME_LEAVE();
  return steps;
}

/* best_terraform_axis: the axis of a planet where a point of terraforming changes its value most for its owner.
 * Tag: 9:0x3d50 FUN_1040_3d50, FAR CDECL (planet: far pointer, better: 1 = improve it, 0 = spoil it); AX = the number of the axis from 1, negative
 * when it has to go down, 0 when nothing can be done. The owner plays the current player and the planet is changed while this is worked out. */
DECOMP(9, 0x3d50, best_terraform_axis, FAR_CDECL)
int16_t best_terraform_axis(uint32_t planet_at, uint16_t better)
{
  enum { FRAME = 40, LOWEST_AT = -22, HIGHEST_AT = -40, COST_AT = -34, AXES = 3, HUNDRED = 100 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  uint16_t real_player = g_current_player, owner = planet->owner;
  int16_t answer = 0;
  if (owner != OWNER_NONE) {
    g_current_player = owner;
    if (CALL16(terraform_limits, ARG32(planet_at), bp_near(LOWEST_AT), bp_near(HIGHEST_AT), bp_near(COST_AT), better) != 0) {
      const int16_ua *lowest = &BP_LOCAL(int16_ua, LOWEST_AT), *highest = &BP_LOCAL(int16_ua, HIGHEST_AT);
      int16_t value = CALLS(planet_value, ARG32(planet_at), owner), effect[AXES], best = 0;
      for (uint16_t axis = 0; axis < AXES; axis++) {
        int16_t limit = lowest[axis] != -1 ? lowest[axis] : highest[axis], now = (int8_t)planet->env_current[axis];
        effect[axis] = 0;
        if (limit == -1) continue;
        planet->env_current[axis] = (uint8_t)limit;
        int16_t change = abs16((int16_t)(CALLS(planet_value, ARG32(planet_at), owner) - value));
        effect[axis] = (int16_t)(idiv16((int16_t)(change * HUNDRED), abs16((int16_t)(now - limit))) + 1);
        planet->env_current[axis] = (uint8_t)now;
      }
      for (int16_t axis = 1; axis < AXES; axis++)
        if (effect[best] < effect[axis]) best = axis;
      answer = (int16_t)(lowest[best] != -1 ? -1 - best : best + 1);
    }
    g_current_player = real_player;
  }
  FRAME_LEAVE();
  return answer;
}

/* planet_capacity: how many colonists a planet can hold for a player, in hundreds of people.
 * Tag: 9:0x48cc FUN_1040_48cc, FAR CDECL (planet id, player); DX:AX = the number. A race of alternate reality lives in its starbase, so the hull
 * counts; for the others the value of the planet does, half for hyper expansion, a fifth more for a jack of all trades. */
DECOMP(9, 0x48cc, planet_capacity, FAR_CDECL)
int32_t planet_capacity(uint16_t id, uint16_t player)
{
  enum {
    FRAME = 66, PLANET_AT = -64, HYPER_EXPANSION = 0, JACK_OF_ALL_TRADES = 9, ONLY_BASIC_REMOTE_MINING = 9, DS_PEOPLE_IN_HULL = 2196, FIRST_BASE_HULL = 32,
    SMALLEST_VALUE = 5, LOWEST = 500, HUNDRED = 100
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = &BP_LOCAL(struct Planet, PLANET_AT);
  CALL(planet_record_io, id, bp_near(PLANET_AT));
  int32_t people;
  if (is_alternate_reality(player)) {
    if (planet->owner != player || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) {
      FRAME_LEAVE();
      return 0;
    }
    uint32_t designs = NEAR_AT(uint32_ua, DS_SB_DESIGNS + player * 4);
    const struct ShipDesign *base = FAR_AT(struct ShipDesign, designs) + (planet->starbase & PLANET_STARBASE_DESIGN_MASK);
    people = NEAR_AT(int32_ua, DS_PEOPLE_IN_HULL + (base->hull - FIRST_BASE_HULL) * 4);
  } else {
    int16_t value = CALLS(planet_value, ARG32(bp_far(PLANET_AT)), player);
    people = value < SMALLEST_VALUE ? LOWEST : value * HUNDRED;
    if (race_number(player, RACE_ATTR_PRIMARY_TRAIT) == HYPER_EXPANSION) people -= people / 2;
    else if (race_number(player, RACE_ATTR_PRIMARY_TRAIT) == JACK_OF_ALL_TRADES) people += people / 5;
  }
  if (CALL16(race_has_trait, race_of(player), ONLY_BASIC_REMOTE_MINING) != 0) people = add32(people, people / 10);
  FRAME_LEAVE();
  return people;
}

/* planet_capacity_percent: how full a planet is for the current player.
 * Tag: 9:0x45aa FUN_1040_45aa, FAR CDECL (planet: far pointer); AX = percent, rounded, 999 at most. */
DECOMP(9, 0x45aa, planet_capacity_percent, FAR_CDECL)
uint16_t planet_capacity_percent(uint32_t planet_at)
{
  enum { FRAME = 12, HUNDRED = 100, MOST = 999 };
  FRAME_ENTER_REGS(FRAME, 1);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  int32_t capacity = (int32_t)CALL(planet_capacity, planet->id, g_current_player), percent = 0;
  if (capacity > 0) percent = idiv32(add32(capacity / 2, mul32((int32_t)planet->surface_cargo[CARGO_COLONISTS], HUNDRED)), capacity);
  FRAME_LEAVE();
  return (uint16_t)(percent > MOST ? MOST : percent);
}

/* The mines or factories a full planet can use: `each` for every hundred units of its capacity, ten at least. A race of alternate reality has none. */
static int16_t works_of_full_planet(uint32_t planet_at, uint16_t player, uint16_t attribute)
{
  enum { HUNDRED = 100, FEWEST = 10 };
  int32_t capacity = (int32_t)CALL(planet_capacity, FAR_AT(struct Planet, planet_at)->id, player);
  int32_t works = idiv32(mul32(race_number(player, attribute), capacity), HUNDRED);
  return is_alternate_reality(player) ? 0 : works < FEWEST ? FEWEST : (int16_t)works;
}
/* The colonists of a planet, now or after a year of growth. */
static int32_t colonists(uint32_t planet_at, bool next_year)
{
  int32_t people = (int32_t)FAR_AT(struct Planet, planet_at)->surface_cargo[CARGO_COLONISTS];
  return next_year ? add32(people, (int32_t)CALL(planet_population_change, ARG32(planet_at), 0)) : people;
}
/* The mines or factories the colonists can run, `most` at most and one at least. */
static int16_t works_people_run(uint32_t planet_at, uint16_t player, bool next_year, int16_t most, uint16_t attribute)
{
  enum { HUNDRED = 100 };
  int16_t each = race_number(player, attribute);
  int32_t works = idiv32(mul32(each, colonists(planet_at, next_year)), HUNDRED);
  if (works > most) works = most;
  return is_alternate_reality(player) ? 0 : (int16_t)works <= 0 ? 1 : (int16_t)works;
}
enum { RACE_COLONISTS_PER_RESOURCE = 0, RACE_FACTORY_OUTPUT = 1, RACE_FACTORIES = 3, RACE_MINES = 6 }; /* more numbers for race_attribute */

/* planet_full_mines: the mines a planet can use when it is full of people.
 * Tag: 9:0x49ea FUN_1040_49ea, FAR CDECL (planet: far pointer, player); AX = the number. */
DECOMP(9, 0x49ea, planet_full_mines, FAR_CDECL)
int16_t planet_full_mines(uint32_t planet_at, uint16_t player)
{
  enum { FRAME = 10 };
  FRAME_ENTER_REGS(FRAME, 1);
  int16_t mines = works_of_full_planet(planet_at, player, RACE_MINES);
  FRAME_LEAVE();
  return mines;
}

/* planet_max_mines: the mines the colonists of a planet can run.
 * Tag: 9:0x4a62 FUN_1040_4a62, FAR CDECL (planet: far pointer, player, next_year: 1 = after a year of growth); AX = the number. */
DECOMP(9, 0x4a62, planet_max_mines, FAR_CDECL)
int16_t planet_max_mines(uint32_t planet_at, uint16_t player, uint16_t next_year)
{
  enum { FRAME = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t most = CALLS(planet_full_mines, ARG32(planet_at), player), mines = works_people_run(planet_at, player, next_year != 0, most, RACE_MINES);
  FRAME_LEAVE();
  return mines;
}

/* planet_mines_at_work: the mines of a planet that work now.
 * Tag: 9:0x4b0c FUN_1040_4b0c, FAR CDECL (planet: far pointer); AX = the number. With alternate reality it is the square root of the colonists. */
DECOMP(9, 0x4b0c, planet_mines_at_work, FAR_CDECL)
int16_t planet_mines_at_work(uint32_t planet_at)
{
  enum { FRAME = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  int16_t mines = 0;
  if (planet->owner != OWNER_NONE) {
    if (is_alternate_reality(planet->owner)) {
      mines = (int16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(fp80_from_i32((int32_t)planet->surface_cargo[CARGO_COLONISTS])));
    } else {
      mines = (int16_t)((planet->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT);
      int16_t most = CALLS(planet_max_mines, ARG32(planet_at), planet->owner, 0);
      if (most < mines) mines = most;
    }
  }
  FRAME_LEAVE();
  return mines;
}

/* planet_factories_at_work: the factories of a planet that work now.
 * Tag: 9:0x4b8e FUN_1040_4b8e, FAR CDECL (planet: far pointer); AX = the number. */
DECOMP(9, 0x4b8e, planet_factories_at_work, FAR_CDECL)
int16_t planet_factories_at_work(uint32_t planet_at)
{
  enum { FRAME = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  int16_t factories = 0;
  if (planet->owner != OWNER_NONE && !is_alternate_reality(planet->owner)) {
    factories = (int16_t)(planet->installations >> PLANET_FACTORIES_SHIFT);
    int16_t most = CALLS(planet_max_factories, ARG32(planet_at), planet->owner, 0);
    if (most < factories) factories = most;
  }
  FRAME_LEAVE();
  return factories;
}

/* planet_full_factories: the factories a planet can use when it is full of people.
 * Tag: 9:0x4bec FUN_1040_4bec, FAR CDECL (planet: far pointer, player); AX = the number. */
DECOMP(9, 0x4bec, planet_full_factories, FAR_CDECL)
int16_t planet_full_factories(uint32_t planet_at, uint16_t player)
{
  enum { FRAME = 10 };
  FRAME_ENTER_REGS(FRAME, 1);
  int16_t factories = works_of_full_planet(planet_at, player, RACE_FACTORIES);
  FRAME_LEAVE();
  return factories;
}

/* planet_max_factories: the factories the colonists of a planet can run.
 * Tag: 9:0x4c64 FUN_1040_4c64, FAR CDECL (planet: far pointer, player, next_year: 1 = after a year of growth); AX = the number. */
DECOMP(9, 0x4c64, planet_max_factories, FAR_CDECL)
int16_t planet_max_factories(uint32_t planet_at, uint16_t player, uint16_t next_year)
{
  enum { FRAME = 6 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t most = CALLS(planet_full_factories, ARG32(planet_at), player);
  int16_t factories = works_people_run(planet_at, player, next_year != 0, most, RACE_FACTORIES);
  FRAME_LEAVE();
  return factories;
}

/* planet_full_defenses: the defenses a planet can use when it is full of people.
 * Tag: 9:0x4d0e FUN_1040_4d0e, FAR CDECL (planet: far pointer, player); AX = four for each percent of its value, 10 to 100. */
DECOMP(9, 0x4d0e, planet_full_defenses, FAR_CDECL)
int16_t planet_full_defenses(uint32_t planet_at, uint16_t player)
{
  enum { PUSHES = 2, FEWEST = 10, MOST = 100 };
  FRAME_ENTER_REGS(0, PUSHES);
  int16_t defenses = (int16_t)(CALLS(planet_value, ARG32(planet_at), player) * 4);
  defenses = defenses < FEWEST ? FEWEST : defenses > MOST ? MOST : defenses;
  if (is_alternate_reality(player)) defenses = 0;
  FRAME_LEAVE();
  return defenses;
}

/* planet_max_defenses: the defenses the colonists of a planet can man.
 * Tag: 9:0x4d56 FUN_1040_4d56, FAR CDECL (planet: far pointer, player, next_year: 1 = after a year of growth); AX = one for every 2500 people. */
DECOMP(9, 0x4d56, planet_max_defenses, FAR_CDECL)
int16_t planet_max_defenses(uint32_t planet_at, uint16_t player, uint16_t next_year)
{
  enum { FRAME = 8, CREW = 25, MOST = 1000 };
  FRAME_ENTER_REGS(FRAME, 1);
  int16_t most = CALLS(planet_full_defenses, ARG32(planet_at), player);
  int32_t manned = add32(colonists(planet_at, next_year != 0), CREW - 1) / CREW;
  int16_t defenses = (int16_t)(manned > MOST ? MOST : manned);
  if (defenses > most) defenses = most;
  if (is_alternate_reality(player)) defenses = 0;
  FRAME_LEAVE();
  return defenses;
}

/* planet_resources_per_year: the resources a planet makes in a year for a player.
 * Tag: 9:0x4de8 FUN_1040_4de8, FAR CDECL (planet: far pointer, player); AX = the number, 1 at least where people live.
 * People above the capacity work half, and those above twice the capacity not at all. With alternate reality the energy technology counts instead
 * of factories. */
DECOMP(9, 0x4de8, planet_resources_per_year, FAR_CDECL)
int16_t planet_resources_per_year(uint32_t planet_at, uint16_t player)
{
  enum { FRAME = 16, WORST_VALUE = 25, DS_A_TENTH = 8040, DS_ROUND = 8048, FACTORIES_COUNTED = 10 };
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if (planet->surface_cargo[CARGO_COLONISTS] == 0) return 0;
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t each = race_number(player, RACE_COLONISTS_PER_RESOURCE), resources;
  int32_t people = (int32_t)planet->surface_cargo[CARGO_COLONISTS], capacity = (int32_t)CALL(planet_capacity, planet->id, player);
  if (capacity < people) {
    people = add32(sub32(people, capacity) / 2, capacity);
    if (people > mul32(2, capacity)) people = mul32(2, capacity);
  }
  if (is_alternate_reality(player)) {
    int16_t energy = player_row(player)->tech_levels[0], value = CALLS(planet_value, ARG32(planet_at), player);
    if (energy < 1) energy = 1;
    if (value < WORST_VALUE) value = WORST_VALUE;
    Fp80 made = crt_sqrt_34_0d68(fp80_mul(fp80_div(fp80_from_i32(people), fp80_from_i16(each)), fp80_from_i16(energy)));
    made = fp80_mul(fp80_mul(made, fp80_from_i16(value)), fp80_from_f64(NEAR_AT(double, DS_A_TENTH)));
    resources = (int16_t)fp80_to_i32_ftol(fp80_add(made, fp80_from_f64(NEAR_AT(double, DS_ROUND))));
  } else {
    resources = (int16_t)idiv32(people, each);
    int16_t factories = CALLS(planet_max_factories, ARG32(planet_at), player, 0), built = (int16_t)(planet->installations >> PLANET_FACTORIES_SHIFT);
    if (built < factories) factories = built;
    resources = (int16_t)(resources + (race_number(player, RACE_FACTORY_OUTPUT) * factories + FACTORIES_COUNTED - 1) / FACTORIES_COUNTED);
  }
  FRAME_LEAVE();
  return resources == 0 ? 1 : resources;
}

/* ---- What a starbase can do ----------------------------------------------------------------------------------------------------------------- */

enum { SLOT_ORBITAL = 512, GATE_LAST = 6, DRIVER_FIRST = 7, DRIVER_LAST = 15, DRIVER_WARP_OF_ITEM = 2 }; /* stargates and mass drivers */

/* planet_mass_driver_warp: how fast the mass drivers of a planet throw.
 * Tag: 9:0x4f76 FUN_1040_4f76, FAR CDECL (planet: far pointer, two: out, near pointer or 0); AX = the warp, 0 without a driver.
 * two = 1 when there are two of the best ones: they work together. The starbase of another player has to be known in full. */
DECOMP(9, 0x4f76, planet_mass_driver_warp, FAR_CDECL)
int16_t planet_mass_driver_warp(uint32_t planet_at, uint16_t two_at)
{
  enum { KNOWN_IN_FULL = 7 };
  const struct Planet *planet = FAR_AT(struct Planet, planet_at);
  int16_t best = 0;
  uint16_t two = 0;
  if (two_at != 0) NEAR_AT(uint16_ua, two_at) = 0;
  if (planet->owner == OWNER_NONE || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) return 0;
  uint32_t designs = NEAR_AT(uint32_ua, DS_SB_DESIGNS + planet->owner * 4);
  const struct ShipDesign *base = FAR_AT(struct ShipDesign, designs) + (planet->starbase & PLANET_STARBASE_DESIGN_MASK);
  if (planet->owner != g_current_player && g_current_player != NO_PLAYER && base->version != KNOWN_IN_FULL) return 0;
  for (uint16_t n = 0; n < base->slot_count; n++) {
    const struct DesignSlot *slot = &base->slots[n];
    if (slot->category != SLOT_ORBITAL || slot->count == 0 || slot->item < DRIVER_FIRST || slot->item > DRIVER_LAST) continue;
    int16_t warp = (int16_t)(slot->item - DRIVER_WARP_OF_ITEM);
    if (warp >= best) two = warp == best;
    if (warp > best) best = warp;
  }
  if (two_at != 0) NEAR_AT(uint16_ua, two_at) = two;
  return best;
}

/* stargate_range: how far the first stargate of a starbase reaches.
 * Tag: 9:0x5078 FUN_1040_5078, FAR CDECL (planet: far pointer, or 0 to ask about a design, player, design number); AX = light years, 10000 for a gate
 * without a limit, 0 without a gate. */
DECOMP(9, 0x5078, stargate_range, FAR_CDECL)
int16_t stargate_range(uint32_t planet_at, uint16_t player, uint16_t number)
{
  enum { FRAME = 22, ITEM_AT = -18, RECORD_AT = -14, ITEM_GATE_RANGE = 54, NO_LIMIT = -1, ANYWHERE = 10000 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t range = 0;
  bool based = true;
  if (planet_at != 0) {
    const struct Planet *planet = FAR_AT(struct Planet, planet_at);
    based = planet->owner != OWNER_NONE && (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0;
    player = planet->owner;
    number = planet->starbase & PLANET_STARBASE_DESIGN_MASK;
  }
  if (based) {
    const struct ShipDesign *base = FAR_AT(struct ShipDesign, NEAR_AT(uint32_ua, DS_SB_DESIGNS + player * 4)) + number;
    uint16_t n = 0;
    while (n < base->slot_count && (base->slots[n].category != SLOT_ORBITAL || base->slots[n].count == 0 || base->slots[n].item > GATE_LAST)) n++;
    if (n < base->slot_count) {
      BP_LOCAL(struct DesignSlot, ITEM_AT) = base->slots[n];
      CALL(check_item_usable, bp_near(ITEM_AT));
      range = *FAR_AT(int16_ua, BP_LOCAL(uint32_ua, RECORD_AT) + ITEM_GATE_RANGE);
      if (range == NO_LIMIT) range = ANYWHERE;
    }
  }
  FRAME_LEAVE();
  return range;
}

/* neighbour_with_dock: the next or the previous planet of the current player with a starbase that can build ships.
 * Tag: 9:0x3082 FUN_1040_3082, FAR CDECL (planet id, next: 1 = the next one, 0 = the previous one); AX = its id, 0xffff without one.
 * After the last planet comes the first one. */
DECOMP(9, 0x3082, neighbour_with_dock, FAR_CDECL)
int16_t neighbour_with_dock(int16_t id, uint16_t next)
{
  enum { FRAME = 16, HULL_DOCK = 52, NOTHING = -1 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t first = NOTHING, last = NOTHING, before = NOTHING, after = NOTHING;
  const struct Planet *planet = FAR_REC(struct Planet, g_planet_table_segment_maybe, g_planet_table);
  for (int16_t n = 0; n < (int16_t)g_planet_count; n++, planet++) {
    if (planet->owner != g_current_player || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) continue;
    const struct ShipDesign *base = own_starbase_design(planet->starbase & PLANET_STARBASE_DESIGN_MASK);
    if (*FAR_AT(uint16_ua, CALL(kind4000_400_record, base->hull) + HULL_DOCK) == 0) continue;
    int16_t here = (int16_t)planet->id;
    if (here > id && after == NOTHING) after = here;
    if (here < id) before = here;
    if (first == NOTHING) first = here;
    last = here;
  }
  FRAME_LEAVE();
  if (next != 0) return after != NOTHING ? after : first;
  return before != NOTHING ? before : last;
}

/* ---- The selected thing ------------------------------------------------------------------------------------------------------------------ */

enum { NO_FLEET = 0xffff, DS_FLEETS_TEXT = DS_TEXT_BUFFER };

/* The text in the text buffer becomes a line of the list of fleets in orbit, with an x in front when the thing belongs to somebody else. */
static void add_to_fleets_combo(uint16_t owner)
{
  enum { LONGEST = 50 };
  uint8_t *text = LINN(DS_FLEETS_TEXT);
  memmove(text + 1, text, LONGEST);
  *text = owner == g_current_player ? ' ' : 'x';
  SendMessage(g_fleets_combo, CB_ADDSTRING, 0, ds_far(DS_FLEETS_TEXT));
}

/* fill_fleets_combo: list the fleets and the mineral packets at the selected place.
 * Tag: 9:0x2d54 FUN_1040_2d54, FAR CDECL (fleet: the id of the selected fleet, which is left out, or 0xffff when a planet is selected); no result. */
DECOMP(9, 0x2d54, fill_fleets_combo, FAR_CDECL)
void fill_fleets_combo(uint16_t selected)
{
  enum { FRAME = 12 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct Fleet *current = &NEAR_AT(struct Fleet, DS_CURRENT_FLEET);
  SendMessage(g_fleets_combo, CB_RESETCONTENT, 0, 0);
  uint32_t place = g_selection_kind_maybe == KIND_PLANET ? planet_position(g_selected_object_id_maybe) : current->xy;
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t entry = fleet_table_entry((uint16_t)n);
    if (entry == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, entry);
    if (selected == NO_FLEET ? fleet->planet_id != g_selected_object_id_maybe : fleet->id == selected || fleet->xy != current->xy) continue;
    CALL(fleet_description, fleet->id);
    add_to_fleets_combo(fleet->owner);
  }
  const struct MapObject *object = FAR_REC(struct MapObject, g_map_objects_segment_maybe, g_map_objects);
  for (int16_t n = 0; n < (int16_t)g_map_object_count; n++, object++) {
    if (map_object_kind(object->owner_kind_bits) != MAPOBJ_KIND_PACKET || object->xy != place) continue;
    CALL(map_object_description, object->id_kind);
    add_to_fleets_combo(map_object_owner(object->owner_kind_bits));
  }
  SendMessage(g_fleets_combo, CB_SETCURSEL, 0, 0);
  FRAME_LEAVE();
}

/* select_object: make a planet or a fleet the selected thing: its record, that of what is at the same place, and everything the pane shows.
 * Tag: 9:0x2a74 FUN_1040_2a74, FAR CDECL (kind: KIND_PLANET or a fleet, id); no result. While the game works through turns (DS:0x15fe) only the
 * records are filled. */
DECOMP(9, 0x2a74, select_object, FAR_CDECL)
void select_object(uint16_t kind, uint16_t id)
{
  enum { FRAME = 12, NOTHING = 0xffff, PLANET_REPORT = 0, FLEET_REPORT = 1, HAS_PLANET = 1, HAS_FLEET = 2, PRESSED_BUTTONS = 33, ADDING_WAYPOINTS = 16, TUTORIAL = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Planet *planet = cursor_planet();
  struct Fleet *current = &NEAR_AT(struct Fleet, DS_CURRENT_FLEET);
  uint16_t left_out = NO_FLEET;
  bool same_kind = g_selection_kind_maybe == kind;
  if (g_busy_flag_maybe != 0 && same_kind && g_selected_object_id_maybe == id) goto done;
  CALL(report_changed, g_selection_kind_maybe == KIND_PLANET ? PLANET_REPORT : FLEET_REPORT, 0);
  if (kind == KIND_PLANET) {
    CALL(report_changed, PLANET_REPORT, 0);
    if (CALL16(planet_record_io, id, DS_CURSOR_PLANET) == 0) goto done;
    g_goto_place_xy_maybe = planet_position(id);
    g_selection_extra_maybe = NOTHING;
    g_selected_waypoint_index_maybe = NOTHING;
    int16_t n = 0;
    uint32_t fleet = 0;
    for (; n < (int16_t)g_fleet_count; n++) {
      fleet = fleet_table_entry((uint16_t)n);
      if (fleet == 0 || (FAR_AT(struct Fleet, fleet)->planet_id == id && FAR_AT(struct Fleet, fleet)->owner == g_current_player)) break;
    }
    if (n != (int16_t)g_fleet_count) {
      CALL(fleet_copy_with_waypoints, ARG32(fleet), DS_CURRENT_FLEET);
      g_selection_kinds = HAS_PLANET | HAS_FLEET;
    } else {
      current->id = NOTHING;
      g_selection_kinds = HAS_PLANET;
    }
    if (g_busy_flag_maybe == 0) {
      CALL(fill_production_list, 0, 0, 0, 0, 0);
      SendMessage(g_production_list_box, LB_SETCURSEL, 0, 0);
    }
  } else {
    CALL(report_changed, FLEET_REPORT, 0);
    if (CALL16(fleet_record_io, id, DS_CURRENT_FLEET) == 0) goto done;
    g_goto_place_xy_maybe = current->xy;
    if (current->planet_id == PLANET_NONE || (current->planet_id != planet->id && CALL16(planet_record_io, current->planet_id, DS_CURSOR_PLANET) == 0))
      planet->id = PLANET_NONE;
    g_selection_kinds = HAS_FLEET | (planet->id != PLANET_NONE ? HAS_PLANET : 0);
    g_selected_waypoint_index_maybe = 0;
    if (g_busy_flag_maybe == 0) {
      CALL(fill_waypoint_list);
      CALL(fill_fleet_composition_list);
      CALL(fill_battle_plan_combo, g_waypoint_mode_maybe + 1);
      left_out = id;
      const struct Waypoint *here = FAR_AT(struct Waypoint, current->waypoints + sizeof(struct WaypointListHdr));
      SendMessage(g_order_combos[0], CB_SETCURSEL, here->flags & WAYPOINT_TASK_MASK, 0);
    }
  }
  g_selection_kind_maybe = kind;
  g_selected_object_id_maybe = id;
  g_ui_flags_d_maybe &= (uint8_t)~PRESSED_BUTTONS;
  if (g_busy_flag_maybe != 0) goto done;
  if (!same_kind) hide_all_controls();
  CALL(fill_fleets_combo, left_out);
  if (same_kind) {
    CALL(draw_pane, 0, PART_ALL | PART_VALUES_ONLY);
  } else {
    InvalidateRect(g_hwnd_top_left_panel_maybe, 0, 1);
    if ((g_view_flags & ADDING_WAYPOINTS) != 0 && g_selection_kind_maybe == KIND_PLANET) {
      g_view_flags &= (uint16_t)~ADDING_WAYPOINTS;
      InvalidateRect(g_hwnd_toolbar_maybe, 0, 1);
    }
  }
  CALL(set_pane_title, g_hwnd_top_left_panel_maybe);
  if ((g_ui_flags_b_maybe & TUTORIAL) != 0) CALL(next_tutorial_step);
done:
  FRAME_LEAVE();
}

/* show_planet: go to a planet on the map, and select it when it is one of the player.
 * Tag: 9:0x2ed8 FUN_1040_2ed8, FAR CDECL (step: 0 = the given planet, 1 or -1 = the next or the previous one of the player, in the order of the
 * planet report, planet id); no result. */
DECOMP(9, 0x2ed8, show_planet, FAR_CDECL)
void show_planet(int16_t step, uint16_t id)
{
  enum { FRAME = 26, PLACE_AT = -24, KNOWN_IN_FULL = 7, HIDE = 0, SHOW = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  if ((int16_t)g_planet_count > 0 && id != PLANET_NONE) {
    struct Planet *planets = FAR_REC(struct Planet, g_planet_table_segment_maybe, g_planet_table);
    if (step != 0) id = cursor_planet()->id;
    if (g_planet_report_sorted == 0) CALL(report_changed, 0, 1);
    int16_t n = 0;
    while (n < (int16_t)g_planet_count && planets[n].id != id) n++;
    bool known = n != (int16_t)g_planet_count && planets[n].info_level == KNOWN_IN_FULL;
    if (known) {
      if (step != 0) {
        const uint16_ua *order = FAR_AT(uint16_ua, g_planet_report_order);
        int16_t count = (int16_t)player_row(g_current_player)->planet_count, at = 0;
        while (at < count && planets[order[at]].id != id) at++;
        at = (int16_t)(at + step);
        if (at >= count) at = 0;
        else if (at < 0) at = (int16_t)(count - 1);
        n = (int16_t)order[at];
      }
      id = planets[n].id;
      if (planets[n].owner != g_current_player) goto done;
    }
    struct NearestHit *place = &BP_LOCAL(struct NearestHit, PLACE_AT);
    place->position = planet_position(id);
    place->first_kind = NEAREST_PLANETS | NEAREST_EXACT;
    CALL(select_place, bp_near(PLACE_AT), 0);
    if (known) {
      CALL(show_selection_marks, 0, HIDE);
      CALL(select_object, KIND_PLANET, id);
      CALL(show_selection_marks, 0, SHOW);
    }
    CALL(scroll_map_to, ARG32(planet_position(id)), 1);
    CALL(draw_map_status_line, 0, 0, 0, 0);
    InvalidateRect(g_hwnd_info_panel, 0, 1);
    CALL(update_info_header, g_hwnd_info_panel);
  }
done:
  FRAME_LEAVE();
}

/* ---- The mouse in the pane ----------------------------------------------------------------------------------------------------------------- */

enum { COLUMN_STEP = 198, COLUMN_LEFT = 4, COLUMN_WIDTH = 191, TILE_GAP = 4, TITLE_ROOM = 3 };

static struct PaneTile *pane_tiles(uint16_t kind) { return &NEAR_AT(struct PaneTile, kind == KIND_FLEET ? DS_FLEET_TILES : DS_PLANET_TILES); }
/* The height of a tile as it is now, open or closed. */
static int16_t tile_height(const struct PaneTile *tile)
{
  return (int16_t)((tile->flags & TILE_OPEN) != 0 ? tile->height : g_text_line_height + TITLE_ROOM);
}

/* restack_tiles: give the tiles of a column their places again.
 * Tag: 9:0x3be8 FUN_1040_3be8, FAR CDECL (column, first: the number of the first tile that may have moved, 0xffff = the first one of the column,
 * repaint: 1 = draw them); no result. */
DECOMP(9, 0x3be8, restack_tiles, FAR_CDECL)
void restack_tiles(uint16_t column, int16_t first, uint16_t repaint)
{
  enum { FRAME = 22, ROOM_AT = -22, FROM_COLUMN = -1 };
  FRAME_ENTER_REGS(FRAME, 1);
  struct PaneTile *tiles = pane_tiles(g_selection_kind_maybe);
  int16_t count = g_selection_kind_maybe == KIND_FLEET ? FLEET_TILES : PLANET_TILES, top = TILE_GAP;
  uint16_t dc = 0, parts = 0;
  if (first == FROM_COLUMN) {
    first = 0;
    while (first < count && (tiles[first].flags & TILE_COLUMN) != column) first++;
    if (first == count) goto done;
  } else {
    for (int16_t n = 0; n < first; n++)
      if ((tiles[n].flags & TILE_COLUMN) == column) top = (int16_t)(top + tile_height(&tiles[n]) + TILE_GAP);
  }
  if (repaint != 0) {
    RectUA *room = &BP_LOCAL(RectUA, ROOM_AT);
    GetClientRect(g_hwnd_top_left_panel_maybe, bp_far(ROOM_AT));
    room->top = top;
    room->left = (int16_t)(column * COLUMN_STEP + COLUMN_LEFT);
    room->right = (int16_t)(room->left + COLUMN_WIDTH);
    dc = GetDC(g_hwnd_top_left_panel_maybe);
    FillRect(dc, bp_far(ROOM_AT), g_brush_btnface);
  }
  for (int16_t n = first; n < count && (tiles[n].flags & TILE_COLUMN) == column; n++) {
    tiles[n].top = (uint16_t)top;
    tiles[n].flags |= TILE_HIDE;
    parts |= tiles[n].parts;
    top = (int16_t)(top + tile_height(&tiles[n]) + TILE_GAP);
  }
  if (repaint != 0) {
    CALL(draw_pane, dc, parts);
    ReleaseDC(g_hwnd_top_left_panel_maybe, dc);
  }
done:
  FRAME_LEAVE();
}

/* set_compact_pane: change the heights of all tiles between the normal and the compact look.
 * Tag: 9:0x3aa8 FUN_1040_3aa8, FAR CDECL (compact: 1 or 0); no result; nothing is drawn. */
DECOMP(9, 0x3aa8, set_compact_pane, FAR_CDECL)
void set_compact_pane(uint16_t compact)
{
  enum { FRAME = 4, COMPACT = 8, COMPACT_BIT = 3, COLUMNS = 4, FROM_COLUMN = 0xffff };
  FRAME_ENTER_REGS(FRAME, 2);
  if ((g_ui_flags_c_maybe & COMPACT) >> COMPACT_BIT != compact) {
    g_ui_flags_c_maybe = (uint8_t)((g_ui_flags_c_maybe & ~COMPACT) | ((compact << COMPACT_BIT) & COMPACT));
    int16_t line = (int16_t)g_text_line_height, sign = compact == 0 ? 1 : -1;
    struct PaneTile *tile = pane_tiles(KIND_PLANET);
    for (uint16_t n = 0; n < PLANET_TILES; n++, tile++) {
      int32_t change = tile->parts == PART_PRODUCTION ? 2 * (line + 2) : tile->parts == PART_FLEETS ? 2 * (line + 4) : tile->parts == PART_PICTURE ? 10 : 0;
      tile->height = (uint16_t)(tile->height + sign * change);
    }
    tile = pane_tiles(KIND_FLEET);
    for (uint16_t n = 0; n < FLEET_TILES; n++, tile++) {
      int32_t change = 0;
      switch (tile->parts) {
        case PART_CARGO: change = 4 * line + 2; break;
        case PART_COMPOSITION: change = 3 * line + 8; break;
        case PART_WAYPOINTS: change = line + 9; break;
        case PART_FLEETS: change = 2 * (line + 4); break;
        case PART_PICTURE: change = 10; break;
        case PART_TASK: change = 2; break;
        case PART_LOCATION: change = 6; break;
      }
      tile->height = (uint16_t)(tile->height + sign * change);
    }
    uint16_t kind = g_selection_kind_maybe;
    for (g_selection_kind_maybe = KIND_PLANET; g_selection_kind_maybe <= KIND_FLEET; g_selection_kind_maybe++)
      for (uint16_t column = 0; column < COLUMNS; column++) CALL(restack_tiles, column, FROM_COLUMN, 0);
    g_selection_kind_maybe = kind;
  }
  FRAME_LEAVE();
}

/* The place in the pile where a tile belongs whose middle is at `middle`: before the first tile of its column that is lower. */
static int16_t tile_index_at(const struct PaneTile *tiles, int16_t count, uint16_t column, int16_t middle)
{
  int16_t n = 0;
  while (n < count && (tiles[n].flags & TILE_COLUMN) < column) n++;
  while (n < count && (tiles[n].flags & TILE_COLUMN) == column && (int16_t)(tile_height(&tiles[n]) >> 1) + (int16_t)tiles[n].top <= middle) n++;
  return n;
}

static void put_in_column(struct PaneTile *tile, uint16_t column) { tile->flags = (uint16_t)((tile->flags & ~TILE_COLUMN) | (column & TILE_COLUMN)); }

/* Take tile `from` out of the pile and put it before tile `to`, in a column, and draw what has moved. */
static void move_tile(struct PaneTile *tiles, int16_t from, int16_t to, uint16_t column)
{
  uint16_t old_column = tiles[from].flags & TILE_COLUMN;
  if (to == from || to == from + 1) {
    if (old_column == column) return;
    put_in_column(&tiles[from], column);
    CALL(restack_tiles, column, from, 1);
    CALL(restack_tiles, old_column, column < old_column ? from + 1 : from, 1);
    return;
  }
  struct PaneTile moved = tiles[from];
  if (from > to) {
    memmove(&tiles[to + 1], &tiles[to], (size_t)(from - to) * sizeof moved);
    from++;
  } else {
    memmove(&tiles[from], &tiles[from + 1], (size_t)(to - from - 1) * sizeof moved);
    to--;
  }
  tiles[to] = moved;
  put_in_column(&tiles[to], column);
  if (old_column == column) {
    CALL(restack_tiles, column, from <= to ? from : to, 1);
  } else {
    CALL(restack_tiles, column, to, 1);
    CALL(restack_tiles, old_column, from, 1);
  }
}

/* planet_pane_click: a mouse button went down in the pane of the selected planet or fleet.
 * Tag: 9:0x316c FUN_1040_316c, FAR CDECL (x, y, keys, right: 1 = the right button); no result.
 * The button in the title of a tile opens or closes it, the rest of the title moves the tile while the mouse is held down; below the title the
 * click belongs to what the tile shows. */
DECOMP(9, 0x316c, planet_pane_click, FAR_CDECL)
void planet_pane_click(uint16_t x, int16_t y, uint16_t keys, uint16_t right)
{
  enum {
    FRAME = 68, BUTTON_AT = -62, SPOT_AT = -38, TITLE_AT = -30, MOUSE_AT = -22, START_AT = -18, INSET = 4, INSET_END = 194, BUTTON_WIDTH = 17, LAST_COLUMN = 1,
    PART_OF_NO_TILE = 16
  };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_selection_kind_maybe != KIND_PLANET && g_selection_kind_maybe != KIND_FLEET) goto done;
  uint16_t pane = g_hwnd_top_left_panel_maybe, column = x / COLUMN_STEP, inside = x % COLUMN_STEP;
  struct PaneTile *tiles = pane_tiles(g_selection_kind_maybe);
  int16_t count = g_selection_kind_maybe == KIND_FLEET ? FLEET_TILES : PLANET_TILES, n = 0;
  if (inside < INSET || inside >= INSET_END) goto done;
  for (; n < count; n++) {
    uint16_t its_column = tiles[n].flags & TILE_COLUMN;
    if (its_column > column) goto done;
    if (its_column == column && (int16_t)tiles[n].top <= y && (int16_t)(tiles[n].top + tile_height(&tiles[n])) > y) break;
  }
  if (n == count) goto done;
  struct PaneTile *tile = &tiles[n];
  PointUA *start = &BP_LOCAL(PointUA, START_AT), *mouse = &BP_LOCAL(PointUA, MOUSE_AT);
  RectUA *title = &BP_LOCAL(RectUA, TITLE_AT), *spot = &BP_LOCAL(RectUA, SPOT_AT);
  *start = (PointUA){(int16_t)x, y};
  title->top = (int16_t)tile->top;
  title->bottom = (int16_t)(title->top + g_text_line_height + TILE_GAP);
  title->left = (int16_t)(column * COLUMN_STEP + COLUMN_LEFT);
  title->right = (int16_t)(title->left + COLUMN_WIDTH);
  if (PtInRect(bp_far(TITLE_AT), BP_LOCAL(uint32_ua, START_AT)) == 0 || right != 0) {
    uint16_t part = tile->parts;
    bool fleet = g_selection_kind_maybe == KIND_FLEET;
    if (part == PART_FLEETS || (fleet && (part == PART_WAYPOINTS || part == PART_TASK || part == PART_CARGO || part == PART_OF_NO_TILE)))
      CALL(fleet_pane_mouse, x, y, keys, 0, right);
    else if (!fleet && (part == PART_MINERALS || part == PART_STARBASE || part == PART_PRODUCTION || part == PART_STATUS))
      CALL(planet_pane_mouse, x, y, keys, 0, right);
    goto done;
  }

  *spot = *title;
  spot->top++;
  spot->left = (int16_t)(title->right - BUTTON_WIDTH);
  if (PtInRect(bp_far(SPOT_AT), BP_LOCAL(uint32_ua, START_AT)) != 0) {
    CALL(offset_rect, bp_near(SPOT_AT), 0xffff, 0);
    uint16_t face = BUTTON_BAR | BUTTON_NO_SHAFT | BUTTON_NO_FRAME | ((tile->flags & TILE_OPEN) != 0 ? BUTTON_UP : BUTTON_DOWN);
    CALL(init_button, bp_near(BUTTON_AT), pane, 0, bp_near(SPOT_AT), face, 0, 0, 0, 0);
    while (CALL16(track_button, bp_near(BUTTON_AT)) != 0) {}
    if ((BP_LOCAL(struct PushButton, BUTTON_AT).state & PUSH_DOWN) != 0) {
      tile->flags ^= TILE_OPEN;
      CALL(restack_tiles, tile->flags & TILE_COLUMN, n, 1);
    }
    goto done;
  }

  /* the outline of the tile follows the mouse */
  if ((tile->flags & TILE_OPEN) != 0) title->bottom = (int16_t)(tile->height + title->top + 1);
  uint16_t dc = GetDC(pane);
  CALL(invert_frame, dc, bp_near(TITLE_AT));
  SetCapture(pane);
  *mouse = *start;
  while (CALL16(left_button_down, bp_near(MOUSE_AT)) != 0) {
    if (mouse->x == start->x && mouse->y == start->y) continue;
    CALL(invert_frame, dc, bp_near(TITLE_AT));
    CALL(offset_rect, bp_near(TITLE_AT), mouse->x - start->x, mouse->y - start->y);
    *start = *mouse;
    CALL(invert_frame, dc, bp_near(TITLE_AT));
  }
  CALL(invert_frame, dc, bp_near(TITLE_AT));
  ReleaseCapture();
  ReleaseDC(pane, dc);
  int16_t middle_x = (int16_t)(((int16_t)(title->right - title->left) >> 1) + title->left), new_column = (int16_t)(middle_x / COLUMN_STEP);
  int16_t middle_y = (int16_t)(((int16_t)(title->bottom - title->top) >> 1) + title->top);
  if (new_column > LAST_COLUMN) new_column = LAST_COLUMN;
  if (new_column < 0) new_column = 0;
  move_tile(tiles, n, tile_index_at(tiles, count, (uint16_t)new_column, middle_y), (uint16_t)new_column);
done:
  FRAME_LEAVE();
}

/* A button that is drawn over a spot stays down or comes up again: true when it is down after the mouse button is released. */
static bool press_spot(int16_t button_at, uint16_t spot, uint16_t number, bool is_down)
{
  enum { REPEAT_AFTER = 80 };
  uint16_t text = game_text(number);
  CALL(init_button, bp_near(button_at), g_hwnd_top_left_panel_maybe, 0, spot_at(spot), BUTTON_NO_ARROW, REPEAT_AFTER, is_down, 1, text);
  while (CALL16(track_button, bp_near(button_at)) != 0) {}
  return (BP_LOCAL(struct PushButton, button_at).state & PUSH_DOWN) != 0;
}

/* planet_pane_mouse: the mouse is over the tiles of the selected planet: what a click shows, or the cursor for the place.
 * Tag: 9:0x3644 FUN_1040_3644, FAR CDECL (x, y, keys, asking: 1 = give the cursor only, right: 1 = the right button); AX = a cursor, or 0.
 * Most numbers open a pop-up with the details; Set Dest and Route stay pressed until the planet is clicked on the map. */
DECOMP(9, 0x3644, planet_pane_mouse, FAR_CDECL)
uint16_t planet_pane_mouse(uint16_t x, int16_t y, uint16_t keys, uint16_t asking, uint16_t right)
{
  enum {
    FRAME = 36, BUTTON_AT = -36, MINED_AT = -12, SET_DEST = 889, ROUTE = 890, SETTING_DEST = 1, ROUTING = 32, NO_SCANNERS = 1247, DS_LONG_TEXT = 19590,
    LINE_WIDTH = 180, STARTED_HOMEWORLD = 4, ORBITAL_ITEMS = 512, HUNDRED = 100, NOTHING = 0xffff
  };
  FRAME_ENTER_REGS(FRAME, 1);
  uint16_t cursor = 0, me = g_current_player;
  if (g_selection_kind_maybe != KIND_PLANET || right != 0) goto done;
  const struct Planet *planet = cursor_planet();
  uint32_t point = MK_FP(y, x);
  uint16_t spot = 0;
  static const uint8_t spots[] = {SPOT_MINERALS, SPOT_MINES, SPOT_RESOURCES, SPOT_POPULATION, SPOT_DEFENSES, SPOT_SCANNER, SPOT_SET_DESTINATION,
                                  SPOT_STARBASE, SPOT_DRIVER, SPOT_DRIVER_WARP, SPOT_ROUTE};
  for (uint16_t n = 0; n < sizeof spots && spot == 0; n++)
    if (PtInRect(ds_far(spot_at(spots[n])), point) != 0) spot = spots[n];

  if (spot == SPOT_DRIVER_WARP) {
    CALL(fleet_pane_mouse, x, y, keys, 0, right);
    goto done;
  }
  int16_t warp = 0;
  switch (spot) { /* places without anything to show */
    case 0: goto done;
    case SPOT_DEFENSES:
      if ((planet->installations_2 & PLANET_DEFENSES_MASK) == 0) goto done;
      break;
    case SPOT_SCANNER:
      if ((planet->installations_2 & NO_SCANNER) == NO_SCANNER && !is_alternate_reality(me)) goto done;
      break;
    case SPOT_SET_DESTINATION:
    case SPOT_DRIVER:
      warp = CALLS(planet_mass_driver_warp, DS_CURSOR_PLANET, MEM_SEL_DGROUP, 0);
      if (warp == 0) goto done;
      break;
  }
  if (asking != 0) {
    cursor = spot == SPOT_SET_DESTINATION || spot == SPOT_ROUTE ? g_cursor_hot_spot : g_cursor_info_panel;
    goto done;
  }

  int16_t second_line = (int16_t)(pane_spot(SPOT_MINES)->top + g_text_line_height);
  switch (spot) {
    case SPOT_MINERALS: {
      int16_t mineral = idiv16((int16_t)(y - pane_spot(SPOT_MINERALS)->top), (int16_t)g_text_line_height);
      INFO_WORD(INFO_KIND) = INFO_KIND_PLANET_MINERAL;
      INFO_DWORD(INFO_ID) = (uint32_t)(int32_t)mineral;
      INFO_DWORD(INFO_ARG_A) = planet->surface_cargo[mineral];
      INFO_DWORD(INFO_ARG_E) = planet->mineral_concentration_maybe[mineral];
      CALL(planet_mineral_output, DS_CURSOR_PLANET, MEM_SEL_DGROUP, bp_near(MINED_AT), NOTHING, NOTHING, 0);
      INFO_DWORD(INFO_ARG_12) = (&BP_LOCAL(uint32_ua, MINED_AT))[mineral];
      INFO_DWORD(INFO_ARG_6) = (planet->flags & STARTED_HOMEWORLD) != 0;
      break;
    }
    case SPOT_MINES: {
      bool factories = second_line <= y;
      INFO_WORD(INFO_KIND) = INFO_KIND_MINE_FACTORY;
      INFO_WORD(INFO_ID) = planet->id;
      INFO_WORD(INFO_ARG_A) = factories;
      if (factories) {
        INFO_WORD(INFO_ARG_4) = CALL16(planet_full_factories, DS_CURSOR_PLANET, MEM_SEL_DGROUP, me);
        INFO_WORD(INFO_ARG_6) = (uint16_t)(planet->installations >> PLANET_FACTORIES_SHIFT);
        INFO_WORD(INFO_ARG_8) = CALL16(planet_max_factories, DS_CURSOR_PLANET, MEM_SEL_DGROUP, me, 0);
      } else {
        INFO_WORD(INFO_ARG_4) = CALL16(planet_full_mines, DS_CURSOR_PLANET, MEM_SEL_DGROUP, me);
        INFO_WORD(INFO_ARG_6) = (uint16_t)((planet->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT);
        INFO_WORD(INFO_ARG_8) = CALL16(planet_max_mines, DS_CURSOR_PLANET, MEM_SEL_DGROUP, me, 0);
      }
      break;
    }
    case SPOT_RESOURCES: {
      INFO_WORD(INFO_KIND) = INFO_KIND_RESOURCES;
      INFO_WORD(INFO_ID) = planet->id;
      int16_t resources = CALLS(planet_resources_per_year, DS_CURSOR_PLANET, MEM_SEL_DGROUP, me), kept = resources;
      if ((planet->installations_2 & ALL_TO_RESEARCH) == 0) kept = (int16_t)(kept - MulDiv(resources, player_row(me)->research_percent, HUNDRED));
      INFO_WORD(INFO_ARG_4) = (uint16_t)resources;
      INFO_WORD(INFO_ARG_6) = (uint16_t)kept;
      break;
    }
    case SPOT_POPULATION:
      INFO_WORD(INFO_KIND) = INFO_KIND_COLONISTS;
      INFO_WORD(INFO_ID) = planet->id;
      break;
    case SPOT_DEFENSES:
      CALL(best_planet_defense, DS_INFO + INFO_ID);
      INFO_WORD(INFO_KIND) = INFO_KIND_TECH_ITEM;
      break;
    case SPOT_SCANNER:
      if (is_alternate_reality(me)) {
        INFO_WORD(INFO_KIND) = INFO_KIND_TEXT;
        INFO_WORD(INFO_ID) = LINE_WIDTH;
        INFO_WORD(INFO_ARG_4) = DS_LONG_TEXT;
        CALL(load_string_near, NO_SCANNERS, DS_LONG_TEXT);
      } else {
        CALL(best_planet_scanner, DS_INFO + INFO_ID);
        INFO_WORD(INFO_KIND) = INFO_KIND_TECH_ITEM;
      }
      break;
    case SPOT_STARBASE:
      INFO_WORD(INFO_KIND) = INFO_KIND_DESIGN;
      INFO_DWORD(INFO_ID) = NEAR_AT(uint32_ua, DS_SB_DESIGNS + me * 4) + (planet->starbase & PLANET_STARBASE_DESIGN_MASK) * sizeof(struct ShipDesign);
      INFO_DWORD(INFO_ARG_6) = 1;
      INFO_DWORD(INFO_ARG_A) = 0;
      break;
    case SPOT_DRIVER:
      INFO_WORD(INFO_ID) = ORBITAL_ITEMS;
      NEAR_AT(uint8_t, DS_INFO + INFO_ARG_4) = (uint8_t)(warp + DRIVER_WARP_OF_ITEM);
      CALL(check_item_usable, DS_INFO + INFO_ID);
      INFO_WORD(INFO_KIND) = INFO_KIND_TECH_ITEM;
      break;
    case SPOT_SET_DESTINATION:
      if (press_spot(BUTTON_AT, spot, SET_DEST, (g_ui_flags_d_maybe & SETTING_DEST) != 0)) g_ui_flags_d_maybe ^= SETTING_DEST;
      goto done;
    case SPOT_ROUTE:
      if (press_spot(BUTTON_AT, spot, ROUTE, (g_ui_flags_d_maybe & ROUTING) != 0)) g_ui_flags_d_maybe ^= ROUTING;
      goto done;
  }
  CALL(show_info_popup, g_hwnd_top_left_panel_maybe, ARG32(point));
done:
  FRAME_LEAVE();
  return cursor;
}

/* ---- The lists the game draws itself ------------------------------------------------------------------------------------------------------- */

/* gravity_text: write a gravity as text: 0.12g to 8.00g.
 * Tag: 9:0x3ebe FUN_1040_3ebe, FAR CDECL (value 0 to 100, 50 is 1.00g); AX = the text buffer. */
DECOMP(9, 0x3ebe, gravity_text, FAR_CDECL)
uint16_t gravity_text(int16_t value)
{
  enum { MIDDLE = 50, SLOW_PART = 25, HUNDREDTHS = 100, INVERSE = 10000, DS_FORMAT = 2179 /* %d.%02dg */ };
  FRAME_ENTER_REGS(0, 1);
  int16_t away = abs16((int16_t)(value - MIDDLE)), gravity = (int16_t)(away <= SLOW_PART ? (away + SLOW_PART) * 4 : away * 24 - 400);
  if (value < MIDDLE) gravity = idiv16(INVERSE, gravity);
  print_two(DS_FORMAT, (uint16_t)(gravity / HUNDREDTHS), (uint16_t)(gravity % HUNDREDTHS));
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

/* environment_text: write a value of a planet's environment as text.
 * Tag: 9:0x3e72 FUN_1040_3e72, FAR CDECL (axis: 0 = gravity, 1 = temperature, 2 = radiation, value 0 to 100); AX = the text buffer. */
DECOMP(9, 0x3e72, environment_text, FAR_CDECL)
uint16_t environment_text(uint16_t axis, int16_t value)
{
  enum { TEMPERATURE = 1, RADIATION = 2, MIDDLE = 50, DEGREES = 4, DEGREE_SIGN = 186, DS_CELSIUS = 2168 /* %d%cC */, DS_MILLIREM = 2174 /* %dmR */ };
  FRAME_ENTER(0);
  if (axis == TEMPERATURE) print_two(DS_CELSIUS, (uint16_t)((value - MIDDLE) * DEGREES), DEGREE_SIGN);
  else if (axis == RADIATION) print_int(ds_far(DS_TEXT_BUFFER), DS_MILLIREM, (uint16_t)value);
  else CALL(gravity_text, value);
  FRAME_LEAVE();
  return DS_TEXT_BUFFER;
}

/* production_item_terraforms: whether an entry of a production queue is one of the terraforming items.
 * Tag: 9:0x5174 FUN_1040_5174, FAR CDECL (entry: far pointer to the dword); AX = 1 or 0. */
DECOMP(9, 0x5174, production_item_terraforms, FAR_CDECL)
uint16_t production_item_terraforms(uint32_t entry_at)
{
  enum { AUTO_MIN_TERRAFORM = 4, AUTO_MAX_TERRAFORM = 5 };
  uint32_t entry = *FAR_AT(uint32_ua, entry_at);
  uint16_t item = prod_entry_item(entry);
  return prod_entry_class(entry) == PROD_CLASS_PLANET && (item == PROD_TERRAFORM || item == AUTO_MIN_TERRAFORM || item == AUTO_MAX_TERRAFORM);
}

/* A line of the production list: a mark for its colour, a character with two flags, the number in five columns and the name. draw_list_line reads it. */
enum { LINE_MARK = 0, LINE_FLAGS = 1, LINE_COUNT = 2, LINE_LAST_DIGIT = 5, LINE_NAME = 6, LINE_PERCENT = 1, LINE_AUTOMATIC = 2 };

/* fill_production_list: list what a planet is going to build.
 * Tag: 9:0x431c FUN_1040_431c, FAR CDECL (list: a list box or 0 for the one of the pane, queue: far pointer or 0 for the queue of the planet, planet:
 * far pointer or 0); no result. The mark of a line tells when the item is ready: * next year, # begun next year, a space within a hundred years,
 * ! later, & never. With a planet nothing goes into a list: the text buffer gets the line of the first item that is going to be built. */
DECOMP(9, 0x431c, fill_production_list, FAR_CDECL)
void fill_production_list(uint16_t list, uint32_t queue_at, uint32_t planet_at)
{
  enum {
    FRAME = 114, LINE_AT = -110, LAST_AT = -14, FIRST_AT = -12, QUEUE_EMPTY = 811, TOP_OF_QUEUE = 812, DS_FORMAT = 2188 /* %c%5d%s */, NEVER = -1, YEARS = 100,
    FIRST_REAL_ITEM = 7
  };
  FRAME_ENTER_REGS(FRAME, 2);
  bool first_only = planet_at != 0;
  if (!first_only) {
    planet_at = ds_far(DS_CURSOR_PLANET);
    if (list == 0) list = g_production_list_box;
    SendMessage(list, LB_RESETCONTENT, 0, 0);
  }
  if (queue_at == 0) queue_at = FAR_AT(struct Planet, planet_at)->queue;
  const struct ProdQueueHdr *queue = queue_at != 0 ? FAR_AT(struct ProdQueueHdr, queue_at) : NULL;
  bool empty = queue == NULL || queue->count == 0;
  if (empty || g_production_dialog != 0) {
    uint16_t text = game_text(empty ? QUEUE_EMPTY : TOP_OF_QUEUE);
    if (!first_only) SendMessage(list, LB_ADDSTRING, 0, ds_far(text));
    else if (text != DS_TEXT_BUFFER) copy_value(ds_far(text));
  }
  if (queue == NULL) goto done;

  for (int16_t n = 0; n < queue->count; n++) {
    uint32_t entry_at = queue_at + sizeof *queue + (uint32_t)n * sizeof(struct ProdItem), entry = *FAR_AT(uint32_ua, entry_at);
    uint16_t name = CALL16(production_item_name, ARG32(entry_at));
    CALL(production_simulate_queue, ARG32(planet_at), ARG32(queue_at), n, bp_near(FIRST_AT), bp_near(LAST_AT));
    int16_t first = BP_LOCAL(int16_ua, FIRST_AT), last = BP_LOCAL(int16_ua, LAST_AT);
    bool planet_item = prod_entry_class(entry) == PROD_CLASS_PLANET, automatic = planet_item && prod_entry_item(entry) < FIRST_REAL_ITEM;
    uint16_t mark;
    if ((first == 0 && last == 0) || (first == NEVER && last == NEVER)) {
      if (first_only) continue;
      mark = '&';
    } else if ((first > 1 && first < YEARS) || (first == YEARS && automatic)) {
      mark = ' ';
    } else if (first == 1 && last == 1) {
      mark = '*';
    } else {
      mark = first < YEARS ? '#' : '!';
    }
    push32(ds_far(name));
    push16(prod_entry_quantity(entry));
    push16(mark);
    _wsprintf(bp_far(LINE_AT), ds_far(DS_FORMAT), MK_FP(rt_ss, rt_sp));
    drop_words(4);
    uint8_t *line = &BP_LOCAL(uint8_t, LINE_AT);
    if (automatic) {
      line[LINE_FLAGS] = (uint8_t)(line[LINE_FLAGS] + LINE_AUTOMATIC);
      if (prod_entry_item(entry) == PROD_AUTO_ALCHEMY) line[LINE_LAST_DIGIT] = '*';
    }
    if (production_item_terraforms(entry_at)) line[LINE_FLAGS] = (uint8_t)(line[LINE_FLAGS] + LINE_PERCENT);
    if (first_only) {
      copy_value(bp_far(LINE_AT));
      goto done;
    }
    SendMessage(list, LB_ADDSTRING, 0, bp_far(LINE_AT));
  }
  if (first_only) load_value(QUEUE_EMPTY);
done:
  FRAME_LEAVE();
}

/* draw_list_line: draw a line of a list box: a name at the left, in the colour of its mark, and its number at the right.
 * Tag: 9:0x3fd8 FUN_1040_3fd8, FAR CDECL (dc, place: near pointer to a rectangle, text: near pointer, inset: 1 = leave a margin, selected,
 * numbered: 0 = the text has a mark only, 1 = the layout of the production list, 2 = the same on the colour of buttons); no result.
 * The mark P is followed by a percentage: that part of the line is red. */
DECOMP(9, 0x3fd8, draw_list_line, FAR_CDECL)
void draw_list_line(uint16_t dc, uint16_t place_at, uint16_t text_at_ds, uint16_t inset, uint16_t selected, uint16_t numbered)
{
  enum {
    FRAME = 64, NUMBER_AT = -64, BAR_AT = -44, ROOM_AT = -28, BAR_FACE = 2, HUNDRED = 100, AS_NEEDED = 803, UP_TO = 1289, WHITE = 16777215, BLACK = 0,
    DARK_BLUE = 8323072, GRAY = 8355711, DARK_GREEN = 32512, RED = 0xff
  };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint8_t *text = LINN(text_at_ds);
  RectUA *room = &BP_LOCAL(RectUA, ROOM_AT);
  *room = NEAR_AT(RectUA, place_at);
  uint8_t mark = text[LINE_MARK];
  uint16_t percent_byte = mark == 'P'; /* everything after it is one byte later */
  bool italic = mark == 'I';
  uint16_t brush = g_brush_window;
  uint32_t color = g_color_window;
  switch (mark) {
    case '#':
      if (selected != 0) brush = g_brush_dark_blue; else color = DARK_BLUE;
      break;
    case '&':
      if (selected != 0) brush = g_brush_gray; else color = GRAY;
      break;
    case '*':
      if (selected != 0) brush = g_brush_dark_green; else color = DARK_GREEN;
      break;
    case ' ':
    case 'I':
    case 'P':
      if (selected != 0) brush = GetStockObject(g_color_window == 0 ? WHITE_BRUSH : BLACK_BRUSH);
      else color = g_color_window == 0 ? WHITE : BLACK;
      break;
    default:
      if (selected != 0) brush = g_brush_red; else color = RED;
  }
  if (numbered == BAR_FACE) brush = g_brush_btnface;
  FillRect(dc, bp_far(ROOM_AT), brush);
  if (percent_byte != 0) {
    RectUA *bar = &BP_LOCAL(RectUA, BAR_AT);
    *bar = *room;
    bar->right = (int16_t)((int16_t)((room->right - room->left) * (int8_t)text[1]) / HUNDRED + bar->left);
    FillRect(dc, bp_far(BAR_AT), g_brush_red);
  }
  if (inset != 0) InflateRect(bp_far(ROOM_AT), -2, -1);

  uint16_t name = numbered == 0 ? 1 : LINE_NAME + percent_byte;
  if (numbered != 0 && percent_byte == 0 && (text[LINE_FLAGS] & LINE_AUTOMATIC) != 0) italic = true;
  uint32_t old_color = SetTextColor(dc, color);
  int16_t old_mode = SetBkMode(dc, TRANSPARENT);
  uint16_t old_font = italic ? SelectObject(dc, g_font_arial_italic_8pt) : 0;
  int16_t length = (int16_t)(strlen((void *)text + name) + 1), width;
  uint16_t name_at = (uint16_t)(text_at_ds + name);
  do width = text_width(dc, name_at, (uint16_t)--length);
  while ((int16_t)(room->right - room->left) < width);
  TextOut(dc, room->left, room->top, ds_far(name_at), length);
  if (italic) SelectObject(dc, old_font);

  if (name >= LINE_NAME) {
    uint8_t *number = &BP_LOCAL(uint8_t, NUMBER_AT);
    int16_t digits_at = 0;
    bool automatic = (text[name - LINE_NAME + LINE_FLAGS] & LINE_AUTOMATIC) != 0;
    if (automatic && text[name - 1] == '*') {
      digits_at = CALLS(load_string_near, AS_NEEDED, bp_near(NUMBER_AT));
    } else {
      if (automatic) CALL(load_string_near, UP_TO, bp_near(NUMBER_AT));
      else number[0] = 0;
      digits_at = (int16_t)strlen((void *)number);
      uint16_t blanks = LINE_COUNT;
      while (text[percent_byte + blanks] == ' ' && ++blanks < LINE_NAME) {}
      strncpy((void *)number + digits_at, (void *)text + percent_byte + blanks, LINE_NAME - blanks);
      digits_at = (int16_t)(digits_at + LINE_NAME - (int16_t)blanks);
      if ((text[percent_byte + LINE_FLAGS] & LINE_PERCENT) != 0) number[digits_at++] = '%';
    }
    CALL(draw_text_right, dc, room->right, room->top, bp_near(NUMBER_AT), digits_at, 0);
  }
  SetTextColor(dc, old_color);
  SetBkMode(dc, old_mode);
  FRAME_LEAVE();
}

/* draw_item_focus: draw the frame around the line of a list box that has the focus.
 * Tag: 9:0x3f16 FUN_1040_3f16, FAR CDECL (item: far pointer to the DRAWITEMSTRUCT, a word it does not read); no result. */
DECOMP(9, 0x3f16, draw_item_focus, FAR_CDECL)
void draw_item_focus(uint32_t item_at)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  enum { PLACE = 14 /* rcItem */ };
  const DRAWITEMSTRUCT16 *item = FAR_AT(DRAWITEMSTRUCT16, item_at);
  if ((item->itemState & ODS_FOCUS) != 0) FrameRect(item->hDC, item_at + PLACE, g_brush_divider_drag);
}

/* draw_list_item: draw a line of one of the game's list boxes or combo boxes.
 * Tag: 9:0x3f3c FUN_1040_3f3c, FAR CDECL (item: far pointer to the DRAWITEMSTRUCT, inset: not 0 = leave a margin; above 0 = the control is a list
 * box with numbers); no result. */
DECOMP(9, 0x3f3c, draw_list_item, FAR_CDECL)
void draw_list_item(uint32_t item_at, int16_t inset)
{
  enum { FRAME = 10, PLACE_AT = -10 };
  FRAME_ENTER_REGS(FRAME, 2);
  const DRAWITEMSTRUCT16 *item = FAR_AT(DRAWITEMSTRUCT16, item_at);
  uint16_t selected = item->itemState & ODS_SELECTED;
  BP_LOCAL(RectUA, PLACE_AT) = item->rcItem;
  uint16_t numbered = item->hwndItem == g_fleet_composition_list || item->hwndItem == g_production_list_box || inset > 0;
  if (inset > 0) inset = (int16_t)-inset;
  SendMessage(item->hwndItem, numbered ? LB_GETTEXT : CB_GETLBTEXT, item->itemID, ds_far(DS_TEXT_BUFFER));
  CALL(draw_list_line, item->hDC, bp_near(PLACE_AT), DS_TEXT_BUFFER, inset, selected, numbered);
  CALL(draw_item_focus, ARG32(item_at), inset + 2);
  FRAME_LEAVE();
}

/* ---- The log of the player's orders ---------------------------------------------------------------------------------------------------------- */

/* Every order the player gives becomes a record of g_order_log: a header word (BLOCK_MAKE(kind, length), LOG_* kinds) and its data. The log is the
 * body of the orders file. Carrying it out again brings a turn that was just loaded to the state in which the player left it, and it is how the host
 * learns what the players want. */
enum {
  MAKING_TURNS = 2,             /* g_ui_flags_a_maybe: the host works out the next turn */
  TUTORIAL_RUNS = 8,            /* g_ui_flags_b_maybe */
  TUTORIAL_SAW_ORDER = 4,       /* g_frame_flags_a_maybe */
  ORDERS_SAVED = 1,             /* g_command_line_flags_maybe */
  FLEET_REGROUPED = 1 << 21,    /* Fleet.state_flags: a split or a merge made this fleet what it is */
  DS_BLOCK_DATA = 0x4db2,       /* g_block_data */
  DS_BLOCK_HEADER = 0x2910,     /* g_block_header_word */
  DS_WAITING_CARGO = 0x2744, DS_WAITING_SHIPS = 0x276e,
  HEADER_SIZE = 2, NO_ORDER = 0xffff, CARGO_KINDS = 5, FLEET_NAME_HEAP = 1
};

#pragma pack(push, 1)
/* What changed on board of a thing: OBJECT_* kind; amounts of CARGO_* kinds. */
struct CargoChange { uint16_t id, kind; int32_t amount[CARGO_KINDS]; };
struct ShipsChange { uint16_t id, kind; int16_t count[FLEET_DESIGN_SLOTS]; };
/* The data of the orders. kinds: the OBJECT_* kind of `from` in the low half, that of `to` in the high half. which: one bit per amount that follows. */
struct CargoOrder { uint16_t from, to; uint8_t kinds, which, amounts[CARGO_KINDS * sizeof(int32_t)]; };
struct ShipsOrder { uint16_t from, to; uint8_t kinds; uint16_t which; int16_t counts[FLEET_DESIGN_SLOTS]; };
struct WaypointOrder { uint16_t fleet, number; struct Waypoint waypoint; };
struct ValueOrder { uint16_t id, value; };
struct SettingsOrder { uint16_t planet; uint32_t settings; };
struct TaskOrder { uint16_t fleet, waypoint, task; };
struct NameOrder { uint16_t id, kind; uint8_t packed_length, text[33]; };
/* The block in front of the log in an orders file. */
struct OrdersInfo { uint16_t log_length; uint32_t key; uint8_t computer[11]; };
/* A message the player wrote to others (g_own_comment_list). A length below 0 is that of a packed text. */
struct Comment { uint32_t next; uint16_t from, to, about; int16_t length; };
/* Colonists that a fleet dropped on a planet of somebody else (g_landings), and cargo given to a thing of another player (g_foreign_transfers). */
struct Landing { uint16_t fleet, owner, planet, planet_is_owned; int32_t colonists; };
struct ForeignTransfer { uint16_t from, to; uint8_t kinds; int32_t amount[CARGO_KINDS]; };
#pragma pack(pop)
_Static_assert(sizeof(struct CargoChange) == 24 && sizeof(struct ShipsChange) == 36 && sizeof(struct WaypointOrder) == 22, "9:0x59d2");
_Static_assert(sizeof(struct OrdersInfo) == 17 && sizeof(struct Landing) == 12 && sizeof(struct ForeignTransfer) == 25, "9:0x78a0, 9:0x651e");

static bool making_turns(void) { return (g_ui_flags_a_maybe & MAKING_TURNS) != 0; }

static void tutorial_saw_order(void)
{
  if ((g_ui_flags_b_maybe & TUTORIAL_RUNS) == 0 || g_current_player != 0) return;
  g_frame_flags_a_maybe |= TUTORIAL_SAW_ORDER;
  CALL(next_tutorial_step);
}

/* set_game_changed: remember whether there are orders that no file holds yet.
 * Tag: 9:0x641c FUN_1040_641c, FAR CDECL (changed); no result. The message pane shows the difference. */
DECOMP(9, 0x641c, set_game_changed, FAR_CDECL)
void set_game_changed(uint16_t changed)
{
  FRAME_ENTER(0);
  if (g_unsaved_changes != changed) {
    g_unsaved_changes = changed;
    if (g_busy_flag_maybe == 0) CALL(update_message_controls, g_hwnd_message_window);
  }
  FRAME_LEAVE();
}

/* log_order: append an order to the log.
 * Tag: 9:0x6372 FUN_1040_6372, FAR CDECL (kind: LOG_*, length, data: near pointer); no result.
 * Nothing is logged while the log itself is carried out. A full log is only reported: the order is still written behind it. */
DECOMP(9, 0x6372, log_order, FAR_CDECL)
void log_order(uint16_t kind, uint16_t length, uint16_t data)
{
  enum { FRAME = 6, LOG_SIZE = 32000, LOG_IS_FULL = 16 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_order_log_closed == 0) {
    if ((int16_t)(length + g_order_log_length + HEADER_SIZE) > LOG_SIZE) CALL(show_message, LOG_IS_FULL, MB_ICONHAND);
    CALL(set_game_changed, 1);
    g_last_order_at = g_order_log_length;
    uint32_t record = g_order_log + g_last_order_at;
    *FAR_AT(uint16_ua, record) = BLOCK_MAKE(kind, length);
    if ((int16_t)length > 0) memcpy(LIN(record + HEADER_SIZE), LINN(data), length);
    g_order_log_length = (uint16_t)(g_order_log_length + length + HEADER_SIZE);
    if (kind != 0) g_last_order_header = BLOCK_MAKE(kind, length);
  }
  FRAME_LEAVE();
}

/* read_last_order: the newest order of the log.
 * Tag: 9:0x643e FUN_1040_643e, FAR CDECL (header: out, near pointer, data: out, near pointer); AX = 0 when there is none. */
DECOMP(9, 0x643e, read_last_order, FAR_CDECL)
uint16_t read_last_order(uint16_t header, uint16_t data)
{
  if (g_last_order_at == NO_ORDER) return 0;
  uint32_t record = g_order_log + g_last_order_at;
  uint16_t word = *FAR_AT(uint16_ua, record);
  NEAR_AT(uint16_ua, header) = word;
  memcpy(LINN(data), LIN(record + HEADER_SIZE), BLOCK_SIZE(word));
  return 1;
}

/* Is the newest order of this kind? Its data is then at g_block_data. header_at: a word in the frame. */
static bool last_order_is(uint16_t kind, int16_t header_at)
{
  return CALL16(read_last_order, bp_near(header_at), DS_BLOCK_DATA) != 0 && BLOCK_TYPE(BP_LOCAL(uint16_ua, header_at)) == kind;
}
/* The order that follows says the same again with a newer value. */
static void replace_last_order(void) { g_order_log_length = g_last_order_at; }

/* take_back_last_order: remove the newest order from the log.
 * Tag: 9:0x635e FUN_1040_635e, FAR CDECL (); no result. The one caller (10:0x319a) passes the kind, which is not read. */
DECOMP(9, 0x635e, take_back_last_order, FAR_CDECL)
void take_back_last_order(void)
{
  uint16_t length = BLOCK_SIZE(g_last_order_header);
  g_order_log_length = (uint16_t)(g_order_log_length - (length + HEADER_SIZE));
  g_last_order_header = length;
}

/* log_transfer: log that cargo went from one thing to another.
 * Tag: 9:0x6136 FUN_1040_6136, FAR CDECL (from, to: near pointers to a CargoChange); no result.
 * The amounts are the changes of `from`; the greatest decides whether bytes, words or longs are written. A bug of the game is
 * kept: its record has room for four longs, and the upper half of a fifth one is written over the kind of the order. */
DECOMP(9, 0x6136, log_transfer, FAR_CDECL)
void log_transfer(uint16_t from_at, uint16_t to_at)
{
  enum { FRAME = 32, ORDER_AT = -32, FOUR_LONGS = 16, HIGH_WORD = 16 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct CargoChange *from = &NEAR_AT(struct CargoChange, from_at), *to = &NEAR_AT(struct CargoChange, to_at);
  int32_t greatest = 0;
  uint8_t which = 0;
  for (uint16_t cargo = 0; cargo < CARGO_KINDS; cargo++) {
    int32_t amount = from->amount[cargo];
    if (amount != 0) which |= (uint8_t)(1 << cargo);
    if (amount < 0) amount = sub32(0, amount);
    if (amount > greatest) greatest = amount;
  }
  if (which != 0) {
    struct CargoOrder *order = &BP_LOCAL(struct CargoOrder, ORDER_AT);
    uint16_t kind = greatest <= INT8_MAX ? LOG_CARGO_BYTES : greatest <= INT16_MAX ? LOG_CARGO_WORDS : LOG_CARGO_LONGS;
    uint16_t size = kind == LOG_CARGO_BYTES ? sizeof(int8_t) : kind == LOG_CARGO_WORDS ? sizeof(int16_t) : sizeof(int32_t), used = 0;
    order->from = from->id;
    order->to = to->id;
    order->kinds = (uint8_t)((from->kind & 15) | to->kind << 4);
    order->which = which;
    for (uint16_t cargo = 0; cargo < CARGO_KINDS; cargo++) {
      if (from->amount[cargo] == 0) continue;
      memcpy(order->amounts + used, &from->amount[cargo], size);
      used = (uint16_t)(used + size);
    }
    if (kind == LOG_CARGO_LONGS && used > FOUR_LONGS) kind = (uint16_t)((uint32_t)from->amount[CARGO_KINDS - 1] >> HIGH_WORD);
    CALL(log_order, kind, offsetof(struct CargoOrder, amounts) + used, bp_near(ORDER_AT));
  }
  FRAME_LEAVE();
}

/* log_ship_move: log that ships went from one fleet to another.
 * Tag: 9:0x62ac FUN_1040_62ac, FAR CDECL (from, to: near pointers to a ShipsChange); no result. The counts are the changes of `from`. */
DECOMP(9, 0x62ac, log_ship_move, FAR_CDECL)
void log_ship_move(uint16_t from_at, uint16_t to_at)
{
  enum { FRAME = 54, ORDER_AT = -54 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct ShipsChange *from = &NEAR_AT(struct ShipsChange, from_at), *to = &NEAR_AT(struct ShipsChange, to_at);
  struct ShipsOrder *order = &BP_LOCAL(struct ShipsOrder, ORDER_AT);
  uint16_t which = 0, moved = 0;
  for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++)
    if (from->count[slot] != 0) which |= (uint16_t)(1 << slot);
  if (which != 0) {
    order->from = from->id;
    order->to = to->id;
    order->kinds = (uint8_t)((from->kind & 15) | to->kind << 4);
    order->which = which;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++)
      if (from->count[slot] != 0) order->counts[moved++] = from->count[slot];
    CALL(log_order, LOG_MOVE_SHIPS, offsetof(struct ShipsOrder, counts) + moved * sizeof(int16_t), bp_near(ORDER_AT));
  }
  FRAME_LEAVE();
}

/* A transfer changes two things, and each reports its own half. The first half waits; the second makes the order. */
static void half_of_transfer(uint16_t change_at)
{
  if (g_cargo_change_waits != 0) {
    CALL(log_transfer, DS_WAITING_CARGO, change_at);
    g_cargo_change_waits = 0;
  } else {
    NEAR_AT(struct CargoChange, DS_WAITING_CARGO) = NEAR_AT(struct CargoChange, change_at);
    g_cargo_change_waits = 1;
  }
}
static void half_of_ship_move(uint16_t change_at)
{
  if (g_ships_change_waits != 0) {
    CALL(log_ship_move, DS_WAITING_SHIPS, change_at);
    g_ships_change_waits = 0;
  } else {
    NEAR_AT(struct ShipsChange, DS_WAITING_SHIPS) = NEAR_AT(struct ShipsChange, change_at);
    g_ships_change_waits = 1;
  }
}

static int32_t fleet_cargo(const struct Fleet *fleet, uint16_t cargo) { return (int32_t)(cargo == CARGO_FUEL ? fleet->fuel : fleet->cargo[cargo]); }

/* The parts of log_fleet_changes; they work in its frame. */
enum { FLEET_RECORD_AT = -36, FLEET_VALUE_AT = -14, FLEET_HEADER_AT = -10 };

static void log_fleet_value(uint16_t kind, uint16_t fleet, uint16_t value)
{
  BP_LOCAL(struct ValueOrder, FLEET_VALUE_AT) = (struct ValueOrder){fleet, value};
  CALL(log_order, kind, sizeof(struct ValueOrder), bp_near(FLEET_VALUE_AT));
}

static void log_waypoints(const struct Fleet *before, const struct Fleet *after)
{
  enum { TWO_WAYPOINTS = 0x8000 };
  int16_t had = (int16_t)before->waypoint_count, has = (int16_t)after->waypoint_count, added = (int16_t)(has - had), first = 0;
  while (first < had && first < has &&
         memcmp(FLEET_WAYPOINT(before->waypoints, first), FLEET_WAYPOINT(after->waypoints, first), sizeof(struct Waypoint)) == 0) first++;
  if (first == had && added == 0) return;
  if (added < 0) {
    log_fleet_value(LOG_DELETE_WAYPOINT, after->id, (uint16_t)(first | (added == -2 ? TWO_WAYPOINTS : 0)));
    return;
  }
  if (added == 0 && last_order_is(LOG_CHANGE_WAYPOINT, FLEET_HEADER_AT)) {
    const struct WaypointOrder *last = &NEAR_AT(struct WaypointOrder, DS_BLOCK_DATA);
    if (last->fleet == after->id && last->number == (uint16_t)first) replace_last_order();
  }
  struct WaypointOrder *order = &BP_LOCAL(struct WaypointOrder, FLEET_RECORD_AT);
  order->fleet = after->id;
  order->number = (uint16_t)first;
  order->waypoint = *FLEET_WAYPOINT(after->waypoints, first);
  uint16_t length = sizeof *order;
  while (length != 0 && ((const uint8_t *)order)[length - 1] == 0) length--; /* zeros at the end are left out */
  CALL(log_order, added > 0 ? LOG_ADD_WAYPOINT : LOG_CHANGE_WAYPOINT, length, bp_near(FLEET_RECORD_AT));
}

/* log_fleet_changes: log what is different in the new record of a fleet.
 * Tag: 9:0x59d2 FUN_1040_59d2, FAR CDECL (before: far pointer to the fleet, after: near pointer to its new record); no result.
 * Ships and cargo that moved are half of an exchange with another thing, and then nothing else is looked at. */
DECOMP(9, 0x59d2, log_fleet_changes, FAR_CDECL)
void log_fleet_changes(uint32_t before_at, uint16_t after_at)
{
  enum { FRAME = 52, SHIPS_AT = -48, REPEATS_ORDERS = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (!making_turns()) {
    const struct Fleet *before = FAR_AT(struct Fleet, before_at), *after = &NEAR_AT(struct Fleet, after_at);
    struct ShipsChange *ships = &BP_LOCAL(struct ShipsChange, SHIPS_AT);
    struct CargoChange *cargo = &BP_LOCAL(struct CargoChange, FLEET_RECORD_AT);
    bool moved = false;
    ships->id = before->id;
    ships->kind = OBJECT_FLEET;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
      ships->count[slot] = (int16_t)(after->ship_count[slot] - before->ship_count[slot]);
      moved |= ships->count[slot] != 0;
    }
    if (moved) {
      half_of_ship_move(bp_near(SHIPS_AT));
      FRAME_LEAVE();
      return;
    }
    cargo->id = before->id;
    cargo->kind = OBJECT_FLEET;
    for (uint16_t kind = 0; kind < CARGO_KINDS; kind++) {
      cargo->amount[kind] = sub32(fleet_cargo(after, kind), fleet_cargo(before, kind));
      moved |= cargo->amount[kind] != 0;
    }
    if (moved) {
      half_of_transfer(bp_near(FLEET_RECORD_AT));
      FRAME_LEAVE();
      return;
    }
    if (before->battle_plan != after->battle_plan) log_fleet_value(LOG_FLEET_PLAN, after->id, after->battle_plan);
    if (((before->flags ^ after->flags) & REPEATS_ORDERS) != 0) log_fleet_value(LOG_REPEAT_ORDERS, after->id, (after->flags & REPEATS_ORDERS) != 0);
    log_waypoints(before, after);
  }
  FRAME_LEAVE();
}

/* The parts of log_planet_changes; they work in its frame. */
enum { PLANET_CHANGE_AT = -38, PLANET_HEADER_AT = -14 };

static void log_production(const struct Planet *before, const struct Planet *after)
{
  if (after->queue == 0) {
    if (before->queue != 0) CALL(log_order, LOG_PRODUCTION, sizeof before->id, bp_near(PLANET_CHANGE_AT)); /* only the planet's id: an empty queue */
    return;
  }
  uint16_t count = FAR_AT(struct ProdQueueHdr, after->queue)->count, length = (uint16_t)(count * sizeof(struct ProdItem));
  if (before->queue != 0 && FAR_AT(struct ProdQueueHdr, before->queue)->count == count &&
      memcmp(LIN(before->queue + sizeof(struct ProdQueueHdr)), LIN(after->queue + sizeof(struct ProdQueueHdr)), length) == 0) return;
  if (last_order_is(LOG_PRODUCTION, PLANET_HEADER_AT) && NEAR_AT(uint16_t, DS_BLOCK_DATA) == before->id) replace_last_order();
  NEAR_AT(uint16_t, DS_BLOCK_DATA) = before->id;
  CALL(far_memmove, ARG32(ds_far(DS_BLOCK_DATA + sizeof before->id)), ARG32(after->queue + sizeof(struct ProdQueueHdr)), length);
  CALL(log_order, LOG_PRODUCTION, length + sizeof before->id, DS_BLOCK_DATA);
}

/* The settings of a planet in one long: bit 0 = everything goes to research, bits 1-10 the target and bits 11-14 the warp of its mass driver,
 * bits 15-24 the planet to which it routes new fleets. Planet.starbase holds the two of the mass driver in bits 16-29. */
enum { DRIVER_SHIFT = 16, DRIVER_MASK = 0x3fff, SETTINGS_DRIVER_SHIFT = 1, SETTINGS_ROUTE_SHIFT = 15 };

static uint32_t planet_settings(const struct Planet *planet)
{
  return (uint32_t)((planet->installations_2 & ALL_TO_RESEARCH) != 0) | (planet->starbase >> DRIVER_SHIFT & DRIVER_MASK) << SETTINGS_DRIVER_SHIFT |
         (uint32_t)(planet->route_target & PLANET_ROUTE_TARGET_MASK) << SETTINGS_ROUTE_SHIFT;
}

/* log_planet_changes: log what is different in the new record of a planet.
 * Tag: 9:0x5db4 FUN_1040_5db4, FAR CDECL (before: far pointer to the planet, after: near pointer to its new record); no result.
 * Without a planet the cargo that left the other thing went into space, and that completes the transfer. */
DECOMP(9, 0x5db4, log_planet_changes, FAR_CDECL)
void log_planet_changes(uint32_t before_at, uint16_t after_at)
{
  enum { FRAME = 44 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (!making_turns()) {
    struct CargoChange *change = &BP_LOCAL(struct CargoChange, PLANET_CHANGE_AT);
    if (before_at == 0) {
      if (g_cargo_change_waits != 0) {
        change->id = NOBODY;
        change->kind = OBJECT_SPACE;
        for (uint16_t cargo = 0; cargo < CARGO_KINDS; cargo++)
          change->amount[cargo] = sub32(0, NEAR_AT(struct CargoChange, DS_WAITING_CARGO).amount[cargo]);
        half_of_transfer(bp_near(PLANET_CHANGE_AT));
      }
    } else {
      const struct Planet *before = FAR_AT(struct Planet, before_at), *after = &NEAR_AT(struct Planet, after_at);
      bool moved = false;
      change->id = before->id;
      change->kind = OBJECT_PLANET;
      for (uint16_t cargo = 0; cargo < CARGO_FUEL; cargo++) {
        change->amount[cargo] = sub32((int32_t)after->surface_cargo[cargo], (int32_t)before->surface_cargo[cargo]);
        moved |= change->amount[cargo] != 0;
      }
      change->amount[CARGO_FUEL] = 0;
      if (moved) half_of_transfer(bp_near(PLANET_CHANGE_AT));
      log_production(before, after);
      if (planet_settings(before) != planet_settings(after)) {
        NEAR_AT(struct SettingsOrder, DS_BLOCK_DATA) = (struct SettingsOrder){after->id, planet_settings(after)};
        CALL(log_order, LOG_PLANET_SETTINGS, sizeof(struct SettingsOrder), DS_BLOCK_DATA);
      }
    }
  }
  FRAME_LEAVE();
}

/* log_map_object_changes: log the minerals that moved to or from a packet or salvage.
 * Tag: 9:0x6078 FUN_1040_6078, FAR CDECL (before: far pointer to the map object, after: near pointer to its new record); no result. */
DECOMP(9, 0x6078, log_map_object_changes, FAR_CDECL)
void log_map_object_changes(uint32_t before_at, uint16_t after_at)
{
  enum { FRAME = 36, CHANGE_AT = -36 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (!making_turns()) {
    const struct MapObject *before = FAR_AT(struct MapObject, before_at), *after = &NEAR_AT(struct MapObject, after_at);
    struct CargoChange *change = &BP_LOCAL(struct CargoChange, CHANGE_AT);
    bool moved = false;
    memset(change, 0, sizeof *change);
    change->id = after->id_kind;
    change->kind = OBJECT_MAP_OBJECT;
    for (uint16_t mineral = 0; mineral < MINERAL_COUNT; mineral++) {
      change->amount[mineral] = (int16_t)(after->minerals[mineral] - before->minerals[mineral]);
      moved |= change->amount[mineral] != 0;
    }
    if (moved) half_of_transfer(bp_near(CHANGE_AT));
  }
  FRAME_LEAVE();
}

/* log_split_fleet: log that a fleet was split into single ships.
 * Tag: 9:0x5768 FUN_1040_5768, FAR CDECL (fleet: id); no result. The host only marks the fleet. */
DECOMP(9, 0x5768, log_split_fleet, FAR_CDECL)
void log_split_fleet(uint16_t fleet)
{
  enum { ARGUMENT_AT = 6 };
  FRAME_ENTER(0);
  if (making_turns()) FAR_AT(struct Fleet, CALL(fleet_by_id, fleet))->state_flags |= FLEET_REGROUPED;
  else CALL(log_order, LOG_SPLIT_FLEET, sizeof fleet, bp_near(ARGUMENT_AT));
  FRAME_LEAVE();
}

/* log_merge_fleets: log which fleets joined a fleet.
 * Tag: 9:0x5798 FUN_1040_5798, FAR CDECL (fleet: id of the fleet that remains); no result.
 * The others are the list at DS:0x53a0 that the merge itself worked from; -1 ends it early. */
DECOMP(9, 0x5798, log_merge_fleets, FAR_CDECL)
void log_merge_fleets(uint16_t fleet)
{
  enum { FRAME = 1028, FLEETS_AT = -1028 };
  FRAME_ENTER_REGS(FRAME, 1);
  if (!making_turns()) {
    uint16_ua *fleets = &BP_LOCAL(uint16_ua, FLEETS_AT);
    const uint16_ua *merged = &NEAR_AT(uint16_ua, g_merge_fleet_indices);
    uint16_t count = 0;
    fleets[count++] = fleet;
    for (int16_t n = 0; n < (int16_t)g_merge_fleet_count; n++)
      if (merged[n] != NOBODY && merged[n] != fleet) fleets[count++] = merged[n];
    CALL(log_order, LOG_MERGE_FLEETS, count * sizeof fleet, bp_near(FLEETS_AT));
  }
  FRAME_LEAVE();
}

/* log_design_change: log a new or a deleted ship or starbase design.
 * Tag: 9:0x57f6 FUN_1040_57f6, FAR CDECL (design: far pointer); no result.
 * The first word: bit 0 = a new design (its record follows), bits 4-7 the player, bits 8-12 the number of the design; bits 13-15 are whatever was
 * on the stack. */
DECOMP(9, 0x57f6, log_design_change, FAR_CDECL)
void log_design_change(uint32_t design_at)
{
  enum { FRAME = 146, ORDER_AT = -146, DESIGN_AT = -144, END_AT = -2, LEFT_OVER = 57344, NUMBER_SHIFT = 2, NUMBER_MASK = 31, NEWEST_VERSION = 7 };
  FRAME_ENTER_REGS(FRAME, 1);
  if (!making_turns()) {
    struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
    uint16_ua *order = &BP_LOCAL(uint16_ua, ORDER_AT);
    *order = (uint16_t)((*order & LEFT_OVER) | (design->flags >> NUMBER_SHIFT & NUMBER_MASK) << 8 | (g_current_player & 15) << 4);
    uint16_t length = sizeof *order;
    if ((design->flags & DESIGN_FLAG_FREE) == 0) {
      *order |= 1;
      design->version = NEWEST_VERSION;
      BP_LOCAL(uint16_t, END_AT) = bp_near(DESIGN_AT);
      CALL(write_design, ARG32(design_at), bp_near(END_AT));
      length = (uint16_t)(BP_LOCAL(uint16_t, END_AT) - bp_near(ORDER_AT));
    }
    CALL(log_order, LOG_DESIGN, length, bp_near(ORDER_AT));
    tutorial_saw_order();
  }
  FRAME_LEAVE();
}

/* log_relations: log what the player thinks of the others (friend, neutral, enemy).
 * Tag: 9:0x5d32 FUN_1040_5d32, FAR CDECL (); no result. */
DECOMP(9, 0x5d32, log_relations, FAR_CDECL)
void log_relations(void)
{
  enum { FRAME = 2, HEADER_AT = -2 };
  FRAME_ENTER(FRAME);
  if (last_order_is(LOG_RELATIONS, HEADER_AT)) replace_last_order();
  CALL(log_order, LOG_RELATIONS, g_player_count, race_of(g_current_player) + offsetof(struct Player, relations));
  tutorial_saw_order();
  FRAME_LEAVE();
}

/* log_battle_plan: log a new, changed or deleted battle plan.
 * Tag: 9:0x5d8a FUN_1040_5d8a, FAR CDECL (plan: near pointer to a BattlePlan); no result. */
DECOMP(9, 0x5d8a, log_battle_plan, FAR_CDECL)
void log_battle_plan(uint16_t plan)
{
  enum { TO_THE_LOG = 1 };
  FRAME_ENTER(0);
  CALL(write_battle_plan, ARG32(ds_far(plan)), TO_THE_LOG);
  tutorial_saw_order();
  FRAME_LEAVE();
}

/* A copy on heap 1 of a text; the fleet keeps it as its name. */
static void set_fleet_name(uint32_t fleet_at, uint32_t text)
{
  uint16_t size = (uint16_t)(strlen(LIN(text)) + 1);
  uint32_t name = CALL(heap_alloc, size, FLEET_NAME_HEAP);
  FAR_AT(struct Fleet, fleet_at)->name = name;
  memcpy(LIN(name), LIN(text), size);
}

/* rename_fleet: give a fleet a name, or take its name away, and log it.
 * Tag: 9:0x589c FUN_1040_589c, FAR CDECL (kind: OBJECT_FLEET, fleet: id, name: near pointer or 0); no result. */
DECOMP(9, 0x589c, rename_fleet, FAR_CDECL)
void rename_fleet(uint16_t kind, uint16_t id, uint16_t name)
{
  enum { FRAME = 44, ORDER_AT = -44, PACKED_AT = -39, LENGTH_AT = -6 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t fleet_at = CALL(fleet_by_id, id);
  if (fleet_at != 0) {
    struct NameOrder *order = &BP_LOCAL(struct NameOrder, ORDER_AT);
    uint16_t length = 1;
    if (FAR_AT(struct Fleet, fleet_at)->name != 0) CALL(heap_free, ARG32(FAR_AT(struct Fleet, fleet_at)->name), FLEET_NAME_HEAP);
    order->packed_length = 0;
    if (name != 0 && NEAR_AT(uint8_t, name) != 0) {
      BP_LOCAL(uint16_t, LENGTH_AT) = (uint16_t)strlen(LINN(name));
      set_fleet_name(fleet_at, ds_far(name));
      if (CALL16(pack_text, ARG32(ds_far(name)), ARG32(bp_far(PACKED_AT)), bp_near(LENGTH_AT)) != 0) {
        length = BP_LOCAL(uint16_t, LENGTH_AT);
        order->packed_length = (uint8_t)length;
      } else {
        length = (uint16_t)(BP_LOCAL(uint16_t, LENGTH_AT) + 1);
        strcpy((void *)order->text, LINN(name));
      }
    } else {
      order->text[0] = 0;
      FAR_AT(struct Fleet, fleet_at)->name = 0;
    }
    order->id = id;
    order->kind = kind;
    CALL(log_order, LOG_FLEET_NAME, length + offsetof(struct NameOrder, text), bp_near(ORDER_AT));
    if ((g_ui_flags_b_maybe & TUTORIAL_RUNS) != 0) CALL(next_tutorial_step);
  }
  FRAME_LEAVE();
}

/* ---- Carrying out the orders ----------------------------------------------------------------------------------------------------------------- */

/* The functions below work in the frame of carry_out_order, which holds a record of each of the two things an order is about: a Fleet, a Planet or a
 * MapObject. The first two begin with the id and the owner. They answer whether the order could be carried out. */
enum { FIRST_AT = -332, SECOND_AT = -204, MERGED_FLEETS_AT = -1360, SAVE_RECORD = 0xffff };
enum { FULL_WAYPOINT_ORDER = sizeof(struct WaypointOrder), WAYPOINT_ORDER_HEAD = offsetof(struct WaypointOrder, waypoint), WAYPOINT_FLAG_2000 = 0x2000 };

static struct Fleet *first_thing(void) { return &BP_LOCAL(struct Fleet, FIRST_AT); }
static struct Fleet *second_thing(void) { return &BP_LOCAL(struct Fleet, SECOND_AT); }
static bool read_thing(uint16_t kind, uint16_t id, int16_t at) { return CALL16(object_record_io, kind, id, bp_near(at)) != 0; }

/* The player reads that a transfer did not go as ordered. The cargo of a fleet and of a planet with the same id differ in the top bit. */
static void report_shortage(const struct CargoOrder *order, uint16_t cargo, int32_t wanted, int32_t got)
{
  enum { NOT_ALL_MOVED = 221, IS_FLEET = 0x8000 };
  uint16_t thing = (uint16_t)(first_thing()->id | ((order->kinds & 15) == OBJECT_FLEET ? IS_FLEET : 0));
  CALL(add_message, first_thing()->owner, NOT_ALL_MOVED, thing, thing, (uint16_t)(wanted - got), cargo, (uint16_t)wanted, 0, 0, 0);
}

/* Colonists that a fleet puts on a planet of another player land there as an army when the turn is made. A negative number goes back on board. */
static void change_landing(int32_t back_on_board)
{
  struct Landing *landings = FAR_AT(struct Landing, g_landings);
  const struct Fleet *fleet = first_thing(), *planet = second_thing();
  int16_t n = 0;
  if (back_on_board > 0) {
    for (; n < (int16_t)g_landing_count && back_on_board > 0; n++) {
      if (landings[n].planet != planet->id || landings[n].owner != fleet->owner) continue;
      int32_t part = landings[n].colonists < back_on_board ? landings[n].colonists : back_on_board;
      back_on_board = sub32(back_on_board, part);
      landings[n].colonists = sub32(landings[n].colonists, part);
    }
    return;
  }
  while (n < (int16_t)g_landing_count && (landings[n].fleet != fleet->id || landings[n].planet != planet->id)) n++;
  if (n == (int16_t)g_landing_count) {
    landings[n].fleet = fleet->id;
    landings[n].owner = fleet->owner;
    landings[n].planet = planet->id;
    landings[n].colonists = 0;
    landings[n].planet_is_owned = (uint16_t)((landings[n].planet_is_owned & ~1) | (planet->owner != OWNER_NONE));
    g_landing_count++;
  }
  landings[n].colonists = sub32(landings[n].colonists, back_on_board);
}

/* Cargo taken from a thing of another player first comes out of what this player's fleets gave to it before. Returns what is still to be taken.
 * (The original can also add a gift to the list here, but only in a round that never takes from the second thing, so that code cannot run.) */
static int32_t take_back_gifts(const struct CargoOrder *order, uint16_t cargo, int32_t wanted)
{
  enum { OWNER_BITS = 0xfe00 /* of a fleet's id */ };
  struct ForeignTransfer *gift = FAR_AT(struct ForeignTransfer, g_foreign_transfers);
  for (uint16_t n = 0; n < g_foreign_transfer_count && wanted > 0; n++, gift++) {
    if (gift->kinds >> 4 != order->kinds >> 4 || gift->to != order->to || (gift->kinds & 15) != OBJECT_FLEET || ((gift->from ^ order->from) & OWNER_BITS) != 0)
      continue;
    int32_t part = gift->amount[cargo] < wanted ? gift->amount[cargo] : wanted;
    wanted = sub32(wanted, part);
    gift->amount[cargo] = sub32(gift->amount[cargo], part);
  }
  return wanted;
}

/* Change the cargo of the first thing by the ordered amount; what really moved is what the second thing gets. */
static void change_first_cargo(const struct CargoOrder *order, uint16_t cargo, int32_t *amount)
{
  int32_t got = (int32_t)CALL(change_cargo, order->kinds & 15, order->from, cargo, ARG32(*amount), bp_near(FIRST_AT));
  if (got == *amount) return;
  report_shortage(order, cargo, *amount, got);
  *amount = got;
}

/* The same for the second thing, whose cargo changes the other way. */
static void change_second_cargo(const struct CargoOrder *order, uint16_t cargo, int32_t *amount)
{
  enum { PACKET_GAVE_LESS = 219, PACKET_GAVE_NOTHING = 220, IS_FLEET = 0x8000 };
  uint16_t kind = order->kinds >> 4, owner = first_thing()->owner;
  int32_t wanted = *amount;
  if (kind == OBJECT_SPACE) return;
  if (making_turns() && owner != second_thing()->owner) {
    if (cargo == CARGO_COLONISTS && kind == OBJECT_PLANET && (order->kinds & 15) == OBJECT_FLEET) {
      change_landing(wanted);
      return;
    }
    if (kind != OBJECT_MAP_OBJECT && wanted > 0) {
      wanted = take_back_gifts(order, cargo, wanted);
      if (wanted <= 0) return;
    }
  }
  int32_t change = sub32(0, wanted), got = (int32_t)CALL(change_cargo, kind, order->to, cargo, ARG32(change), bp_near(SECOND_AT));
  if (got == change) return;
  *amount = sub32(0, got);
  if (kind == OBJECT_MAP_OBJECT) {
    uint16_t id = first_thing()->id;
    CALL(add_message, owner, got != 0 ? PACKET_GAVE_LESS : PACKET_GAVE_NOTHING, id | IS_FLEET, id, cargo, (uint16_t)-got, cargo, 0, 0, 0);
  } else {
    report_shortage(order, cargo, change, got);
  }
}

static int32_t ordered_amount(const struct CargoOrder *order, uint16_t kind, uint16_t n)
{
  if (kind == LOG_CARGO_BYTES) return (int8_t)order->amounts[n];
  if (kind == LOG_CARGO_WORDS) return ((const int16_ua *)order->amounts)[n];
  return ((const int32_ua *)order->amounts)[n];
}

static bool carry_cargo(uint16_t order_kind, const struct CargoOrder *order)
{
  enum { OWNER_SHIFT = 9, OWNER_MASK = 15 /* of a fleet's id */, ROUNDS = 2 };
  uint16_t from_kind = order->kinds & 15, to_kind = order->kinds >> 4, amounts = 0;
  int32_t change[CARGO_KINDS]; /* of the first thing */
  if (!read_thing(from_kind, order->from, FIRST_AT)) return false;
  second_thing()->id = NOBODY;
  /* A fleet of somebody else that is gone by now is no error. */
  if (to_kind != OBJECT_SPACE && !read_thing(to_kind, order->to, SECOND_AT))
    return to_kind == OBJECT_FLEET && (order->to >> OWNER_SHIFT & OWNER_MASK) != g_current_player;
  for (uint16_t cargo = 0; cargo < CARGO_KINDS; cargo++) change[cargo] = (order->which >> cargo & 1) != 0 ? ordered_amount(order, order_kind, amounts++) : 0;
  /* In the first round the cargo is taken from the thing that loses it, in the second it is given to the other. */
  for (uint16_t round = 0; round < ROUNDS; round++)
    for (uint16_t cargo = 0; cargo < CARGO_KINDS; cargo++) {
      if (change[cargo] == 0) continue;
      if ((change[cargo] < 0) == (round == 0)) change_first_cargo(order, cargo, &change[cargo]);
      else change_second_cargo(order, cargo, &change[cargo]);
    }
  if (from_kind == OBJECT_FLEET) CALL(fleet_record_io, SAVE_RECORD, bp_near(FIRST_AT));
  else CALL(planet_record_io, SAVE_RECORD, bp_near(FIRST_AT));
  if (to_kind == OBJECT_FLEET) CALL(fleet_record_io, SAVE_RECORD, bp_near(SECOND_AT));
  else if (to_kind == OBJECT_PLANET || to_kind == OBJECT_SPACE) CALL(planet_record_io, SAVE_RECORD, bp_near(SECOND_AT));
  else if (to_kind == OBJECT_MAP_OBJECT) CALL(map_object_record_io, SAVE_RECORD, bp_near(SECOND_AT));
  return true;
}

static uint32_t waypoint_far(const struct Fleet *fleet, int16_t n)
{
  return MK_FP(FP_SEG(fleet->waypoints), (uint16_t)(FP_OFF(fleet->waypoints) + sizeof(struct WaypointListHdr) + n * (int16_t)sizeof(struct Waypoint)));
}
static struct WaypointListHdr *waypoint_list(const struct Fleet *fleet) { return FAR_AT(struct WaypointListHdr, fleet->waypoints); }

static bool delete_waypoint(const struct ValueOrder *order)
{
  enum { TWO_WAYPOINTS = 0x8000, NUMBER_MASK = 0x7fff };
  uint32_t fleet_at = CALL(fleet_by_id, order->id);
  if (fleet_at == 0) return false;
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  int16_t count = (int16_t)fleet->waypoint_count, number = (int16_t)(order->value & NUMBER_MASK), more = (order->value & TWO_WAYPOINTS) != 0;
  if (count <= 0 || number >= count || (more != 0 && count <= number + 1)) return false;
  CALL(far_memmove, ARG32(waypoint_far(fleet, number)), ARG32(waypoint_far(fleet, (int16_t)(number + more + 1))),
       (count - more - number - 1) * sizeof(struct Waypoint));
  fleet->waypoint_count = (uint16_t)(fleet->waypoint_count - (more + 1));
  waypoint_list(fleet)->count = (uint8_t)(waypoint_list(fleet)->count - (more + 1));
  return true;
}

/* The order holds the waypoint without the zeros at its end. */
static void set_waypoint(const struct Fleet *fleet, int16_t number, uint32_t order_at, uint16_t length)
{
  uint32_t waypoint = waypoint_far(fleet, number);
  if (length < FULL_WAYPOINT_ORDER) memset(LIN(waypoint), 0, sizeof(struct Waypoint));
  CALL(far_memmove, ARG32(waypoint), ARG32(order_at + WAYPOINT_ORDER_HEAD), length - WAYPOINT_ORDER_HEAD);
  FAR_AT(struct Waypoint, waypoint)->flags &= (uint16_t)~WAYPOINT_FLAG_2000;
}

static bool add_waypoint(uint32_t order_at, uint16_t length)
{
  enum { ROOM_FOR_MORE = 3 };
  const struct WaypointOrder *order = FAR_AT(struct WaypointOrder, order_at);
  uint32_t fleet_at = CALL(fleet_by_id, order->fleet);
  if (fleet_at == 0) return false;
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  int16_t number = (int16_t)order->number;
  if (number < 0 || (int16_t)fleet->waypoint_count < number) return false;
  uint16_t capacity = waypoint_list(fleet)->capacity;
  if (capacity == fleet->waypoint_count) fleet->waypoints = CALL(typed_array_resize, ARG32(fleet->waypoints), capacity + ROOM_FOR_MORE);
  CALL(far_memmove, ARG32(waypoint_far(fleet, (int16_t)(number + 1))), ARG32(waypoint_far(fleet, number)),
       (fleet->waypoint_count - number) * sizeof(struct Waypoint));
  set_waypoint(fleet, number, order_at, length);
  fleet->waypoint_count++;
  waypoint_list(fleet)->count++;
  return true;
}

static bool change_waypoint(uint32_t order_at, uint16_t length)
{
  const struct WaypointOrder *order = FAR_AT(struct WaypointOrder, order_at);
  uint32_t fleet_at = CALL(fleet_by_id, order->fleet);
  if (fleet_at == 0) return false;
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  int16_t count = (int16_t)fleet->waypoint_count, number = (int16_t)order->number;
  if (count < 0 || count <= number) return false;
  set_waypoint(fleet, number, order_at, length);
  return true;
}

static bool repeat_orders(const struct ValueOrder *order)
{
  enum { REPEATS_ORDERS = 2 };
  uint32_t fleet_at = CALL(fleet_by_id, order->id);
  if (fleet_at == 0) return false;
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  fleet->flags = (uint8_t)((fleet->flags & ~REPEATS_ORDERS) | ((order->value & 1) != 0 ? REPEATS_ORDERS : 0));
  return true;
}

static bool set_waypoint_task(const struct TaskOrder *order)
{
  uint32_t fleet_at = CALL(fleet_by_id, order->fleet);
  if (fleet_at == 0) return false;
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  if ((int16_t)order->waypoint >= (int16_t)fleet->waypoint_count || (int16_t)order->task > WAYPOINT_TASK_TRANSFER) return false;
  struct Waypoint *waypoint = FAR_AT(struct Waypoint, waypoint_far(fleet, (int16_t)order->waypoint));
  waypoint->flags = (uint16_t)((waypoint->flags & ~WAYPOINT_TASK_MASK) | (order->task & WAYPOINT_TASK_MASK));
  return true;
}

/* A change of a number of ships is cut so that the number stays between 0 and 32765; only from 32766 on it counts as too many. */
enum { MOST_SHIPS = 32765, TOO_MANY_SHIPS = MOST_SHIPS + 1 };

static int32_t first_ships_change(int16_t ships, int32_t change)
{
  if (add32(ships, change) < 0) return (int16_t)-(uint16_t)ships;
  return (int16_t)(uint16_t)(TOO_MANY_SHIPS - ships) > change ? change : (int16_t)(uint16_t)(MOST_SHIPS - ships);
}
static int32_t second_ships_change(int16_t ships, int32_t change)
{
  if (sub32(ships, change) < 0) return ships;
  return (int16_t)(uint16_t)(TOO_MANY_SHIPS - ships) > sub32(0, change) ? change : (int16_t)(uint16_t)(ships - MOST_SHIPS);
}

static bool move_ships(const struct ShipsOrder *order)
{
  enum { ROUNDS = 2 };
  if (!read_thing(OBJECT_FLEET, order->from, FIRST_AT) || !read_thing(OBJECT_FLEET, order->to, SECOND_AT)) return false;
  if (first_thing()->owner != second_thing()->owner) return false;
  /* The fleet that loses ships goes first. */
  for (uint16_t round = 0; round < ROUNDS; round++) {
    const int16_ua *counts = order->counts;
    for (uint16_t slot = 0; slot < FLEET_DESIGN_SLOTS; slot++) {
      if ((order->which >> slot & 1) == 0) continue;
      uint16_ua *first = &first_thing()->ship_count[slot], *second = &second_thing()->ship_count[slot];
      int32_t change = *counts++;
      if ((change < 0) == (round == 0)) {
        change = first_ships_change((int16_t)*first, change);
        *first = (uint16_t)(*first + (uint16_t)change);
      }
      if ((change < 0) == (round != 0)) {
        change = second_ships_change((int16_t)*second, change);
        *second = (uint16_t)(*second - (uint16_t)change);
      }
    }
  }
  CALL(split_fleet_buffers_maybe, bp_near(FIRST_AT), bp_near(SECOND_AT));
  for (int16_t at = FIRST_AT; at <= SECOND_AT; at += SECOND_AT - FIRST_AT) {
    const struct Fleet *fleet = &BP_LOCAL(struct Fleet, at);
    CALL(fleet_record_io, SAVE_RECORD, bp_near(at));
    uint32_t saved = CALL(fleet_by_id, fleet->id);
    if (saved != 0) FAR_AT(struct Fleet, saved)->state_flags |= FLEET_REGROUPED;
    uint16_t slot = 0;
    while (slot < FLEET_DESIGN_SLOTS && fleet->ship_count[slot] == 0) slot++;
    if (slot == FLEET_DESIGN_SLOTS) CALL(delete_fleet, fleet->id, 0, 0);
  }
  return true;
}

static uint32_t fleet_in_table(int16_t n) { return *FAR_AT(uint32_ua, g_fleet_table + (uint32_t)n * sizeof(uint32_t)); }
static void add_to_merge(struct Fleet *fleet)
{
  BP_LOCAL(uint16_ua, MERGED_FLEETS_AT + 2 * (int16_t)g_merge_fleet_count) = fleet->id;
  g_merge_fleet_count++;
  fleet->state_flags |= FLEET_REGROUPED;
}

/* fleets: the ids of the order; only one means all fleets of the player at that place. */
static bool join_fleets(const uint16_ua *fleets, uint16_t length)
{
  uint32_t at = 0;
  if (!read_thing(OBJECT_FLEET, fleets[0], FIRST_AT)) return false;
  g_merge_fleet_indices = bp_near(MERGED_FLEETS_AT);
  g_merge_fleet_count = 0;
  if (length == sizeof fleets[0]) {
    for (int16_t n = 0; n < (int16_t)g_fleet_count && (at = fleet_in_table(n)) != 0; n++) {
      struct Fleet *fleet = FAR_AT(struct Fleet, at);
      if (fleet->owner == g_current_player && (fleet->flags & FLEET_FLAG_EMPTY) == 0 && fleet->xy == first_thing()->xy) add_to_merge(fleet);
    }
  } else {
    for (uint16_t k = 0; k < length / sizeof fleets[0]; k++) {
      int16_t n = 0;
      while (n < (int16_t)g_fleet_count && (at = fleet_in_table(n)) != 0 && FAR_AT(struct Fleet, at)->id != fleets[k]) n++;
      if (n < (int16_t)g_fleet_count && at != 0) add_to_merge(FAR_AT(struct Fleet, at));
    }
  }
  return CALL16(merge_fleets, bp_near(FIRST_AT)) != 0;
}

/* The first word of the order is explained at log_design_change. A design of which ships exist cannot be replaced. */
static bool change_design(uint32_t order_at)
{
  enum { DELETE = 0, STORE = 1, OWNER_SHIFT = 4, NUMBER_MASK = 31, NUMBER_END = STARBASE_DESIGN_BASE + STARBASE_DESIGNS_PER_PLAYER, ONE_STARBASE = 1 << PLAYER_SB_COUNT_SHIFT };
  const uint8_t *order = FAR_AT(uint8_t, order_at);
  uint16_t what = order[0] & 15, owner = order[0] >> OWNER_SHIFT, number = order[1] & NUMBER_MASK;
  if (owner >= (int16_t)g_player_count || owner != g_current_player || number >= NUMBER_END) return false;
  bool starbase = number >= STARBASE_DESIGN_BASE;
  uint32_t table = NEAR_AT(uint32_ua, (starbase ? DS_SB_DESIGNS : DS_SHIP_DESIGNS) + owner * sizeof(uint32_t));
  uint16_t place = (uint16_t)((starbase ? number - STARBASE_DESIGN_BASE : number) * sizeof(struct ShipDesign));
  struct ShipDesign *design = FAR_AT(struct ShipDesign, table + place);
  struct Player *player = player_row(owner);
  bool is_free = (design->flags & DESIGN_FLAG_FREE) != 0;
  if (!is_free && design->total_remaining != 0 && what != DELETE) return false;
  if (what == DELETE && !is_free) {
    CALL(remove_design_from_fleets, number, g_current_player);
    design->flags |= DESIGN_FLAG_FREE;
    if (starbase) player->fleet_and_sb_counts = (uint16_t)(player->fleet_and_sb_counts - ONE_STARBASE);
    else player->design_count--;
  } else if (what == STORE) {
    if (is_free && starbase) player->fleet_and_sb_counts = (uint16_t)(player->fleet_and_sb_counts + ONE_STARBASE);
    else if (is_free) player->design_count++;
    CALL(read_design, ARG32(order_at + sizeof(uint16_t)), ARG32(table));
  }
  return true;
}

/* What is already done of an item stays with it as long as the item is in the queue; an item that was not there starts at nothing. */
static void keep_progress(uint32_t queue, uint32_ua *items, uint16_t count)
{
  enum { DONE = 0x7f << 20, SAME_ITEM = PROD_ITEM_MASK << PROD_ITEM_SHIFT | PROD_CLASS_MASK << PROD_CLASS_DWORD_SHIFT };
  uint16_t had = FAR_AT(struct ProdQueueHdr, queue)->count;
  for (uint16_t n = 0; n < count; n++) {
    if ((items[n] & DONE) == 0) continue;
    uint16_t old = 0;
    while (old < had && ((PROD_QUEUE_ENTRY(queue, old) & DONE) == 0 || ((PROD_QUEUE_ENTRY(queue, old) ^ items[n]) & SAME_ITEM) != 0)) old++;
    if (old < had) PROD_QUEUE_ENTRY(queue, old) &= ~(uint32_t)DONE;
    else items[n] &= ~(uint32_t)DONE;
  }
}

static bool change_production(uint32_t order_at, uint16_t length)
{
  enum { QUEUE_HEAP = 0, ROOM_FOR_MORE = 2 };
  uint16_t id = *FAR_AT(uint16_ua, order_at), n = 0;
  uint32_t planets = MK_FP(g_planet_table_segment_maybe, g_planet_table);
  while (n < g_planet_count && FAR_AT(struct Planet, planets)[n].id != id) n++;
  if (n == g_planet_count) return false;
  struct Planet *planet = &FAR_AT(struct Planet, planets)[n];
  if (planet->owner != g_current_player) return false;
  int16_t count = (int16_t)((uint16_t)(length - sizeof id) / sizeof(struct ProdItem));
  if (count <= 0) {
    if (planet->queue != 0) {
      CALL(heap_free, ARG32(planet->queue), QUEUE_HEAP);
      planet->queue = 0;
    }
    return true;
  }
  if (planet->queue == 0) planet->queue = CALL(typed_array_alloc, sizeof(struct ProdItem), count + ROOM_FOR_MORE, QUEUE_HEAP);
  else if (FAR_AT(struct ProdQueueHdr, planet->queue)->capacity < count)
    planet->queue = CALL(typed_array_resize, ARG32(planet->queue), count + ROOM_FOR_MORE);
  keep_progress(planet->queue, FAR_AT(uint32_ua, order_at + sizeof id), (uint16_t)count);
  CALL(far_memmove, ARG32(planet->queue + sizeof(struct ProdQueueHdr)), ARG32(order_at + sizeof id), count * sizeof(struct ProdItem));
  FAR_AT(struct ProdQueueHdr, planet->queue)->count = (uint8_t)count;
  return true;
}

/* The first byte of a battle plan: the player and, in the high half, the number of the plan. */
static bool change_battle_plan(uint32_t order_at)
{
  enum { NUMBER_SHIFT = 4, LAST_TACTIC = 6, LAST_TARGET = 8 };
  const struct BattlePlan *order = FAR_AT(struct BattlePlan, order_at);
  uint16_t number = order->fld_00 >> NUMBER_SHIFT;
  bool deleted = (order->flags & BATTLE_PLAN_FLAG_DEFAULT_NAME) != 0;
  if ((order->fld_00 & 15) != g_current_player || g_battle_plan_counts[g_current_player] < number) return deleted;
  if (deleted) {
    CALL(delete_battle_plan, number, 0);
    return true;
  }
  if ((order->flags & 15) > LAST_TACTIC || (order->fld_02 & 15) > LAST_TARGET || order->fld_02 >> 4 > LAST_TARGET) return false;
  if (g_battle_plan_counts[g_current_player] == number) g_battle_plan_counts[g_current_player]++;
  CALL(read_battle_plan, ARG32(order_at), ARG32(NEAR_AT(uint32_ua, DS_BATTLE_PLAN_PTRS + g_current_player * sizeof(uint32_t)) + number * sizeof(struct BattlePlan)), number);
  return true;
}

/* The next field may be 6 (the same field again) or 7 (the cheapest one). */
static bool change_research(const uint8_t *order)
{
  enum { ALL = 100, LAST_NEXT_FIELD = TECH_FIELD_COUNT + 1 };
  struct Player *player = player_row(g_current_player);
  int8_t percent = (int8_t)order[0];
  if (percent < 0 || percent > ALL) return false;
  player->research_percent = percent;
  if ((order[1] & RESEARCH_NOW_MASK) >= TECH_FIELD_COUNT || order[1] >> RESEARCH_NEXT_SHIFT > LAST_NEXT_FIELD) return false;
  player->research_fields = order[1];
  return true;
}

static bool change_planet_settings(const struct SettingsOrder *order)
{
  uint32_t planet_at = CALL(planet_by_id, order->planet), settings = order->settings;
  if (planet_at == 0) return false;
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if (planet->owner != g_current_player) return false;
  planet->installations_2 = (planet->installations_2 & ~(uint32_t)ALL_TO_RESEARCH) | ((settings & 1) != 0 ? ALL_TO_RESEARCH : 0);
  planet->starbase = (planet->starbase & ~((uint32_t)DRIVER_MASK << DRIVER_SHIFT)) | (settings >> SETTINGS_DRIVER_SHIFT & DRIVER_MASK) << DRIVER_SHIFT;
  planet->route_target = (uint16_t)((planet->route_target & ~PLANET_ROUTE_TARGET_MASK) | (settings >> SETTINGS_ROUTE_SHIFT & PLANET_ROUTE_TARGET_MASK));
  return true;
}

static bool change_fleet_plan(const struct ValueOrder *order)
{
  uint32_t fleet_at = CALL(fleet_by_id, order->id);
  if (fleet_at == 0) return false;
  FAR_AT(struct Fleet, fleet_at)->battle_plan = (uint8_t)order->value;
  return true;
}

static bool change_minefield(const struct ValueOrder *order)
{
  uint32_t field_at = CALL(map_object_by_id, order->id);
  if (field_at == 0) return false;
  struct MapObject *field = FAR_AT(struct MapObject, field_at);
  if ((field->owner_kind_bits & MAPOBJ_KIND_MASK) != 0) return false; /* no minefield */
  field->detonating = (uint8_t)order->value;
  return true;
}

static bool change_fleet_name(uint32_t order_at)
{
  enum { NAME_AT = -80, MOST_AT = -2, NAME_SIZE = 32 };
  const struct NameOrder *order = FAR_AT(struct NameOrder, order_at);
  uint32_t text = order_at + offsetof(struct NameOrder, text), fleet_at = CALL(fleet_by_id, order->id);
  if (fleet_at == 0) return false;
  BP_LOCAL(uint16_t, MOST_AT) = NAME_SIZE;
  struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  if (fleet->name != 0) CALL(heap_free, ARG32(fleet->name), FLEET_NAME_HEAP);
  if (order->packed_length != 0 && CALL16(unpack_text, ARG32(text), order->packed_length, ARG32(bp_far(NAME_AT)), bp_near(MOST_AT)) != 0)
    set_fleet_name(fleet_at, bp_far(NAME_AT));
  else if (order->text[0] == 0) fleet->name = 0;
  else set_fleet_name(fleet_at, text);
  return true;
}

/* carry_out_order: do what an order of the log says.
 * Tag: 9:0x651e FUN_1040_651e, FAR CDECL (kind: LOG_*, length, order: far pointer to the data); AX = 0 when it cannot be done.
 * The host uses it for the orders of every player, the player's own program for the orders given before the game was closed. Kinds it does not know
 * are passed over. */
DECOMP(9, 0x651e, carry_out_order, FAR_CDECL)
uint16_t carry_out_order(uint16_t kind, uint16_t length, uint32_t order)
{
  enum { FRAME = 1380 };
  bool done = true;
  FRAME_ENTER_REGS(FRAME, 2);
  struct Player *player = player_row(g_current_player);
  switch (kind) {
    case LOG_CARGO_BYTES:
    case LOG_CARGO_WORDS:
    case LOG_CARGO_LONGS: done = carry_cargo(kind, FAR_AT(struct CargoOrder, order)); break;
    case LOG_DELETE_WAYPOINT: done = delete_waypoint(FAR_AT(struct ValueOrder, order)); break;
    case LOG_ADD_WAYPOINT: done = add_waypoint(order, length); break;
    case LOG_CHANGE_WAYPOINT: done = change_waypoint(order, length); break;
    case LOG_REPEAT_ORDERS: done = repeat_orders(FAR_AT(struct ValueOrder, order)); break;
    case LOG_WAYPOINT_TASK: done = set_waypoint_task(FAR_AT(struct TaskOrder, order)); break;
    case LOG_MOVE_SHIPS: done = move_ships(FAR_AT(struct ShipsOrder, order)); break;
    case LOG_SPLIT_FLEET: done = read_thing(OBJECT_FLEET, *FAR_AT(uint16_ua, order), FIRST_AT) && CALL(duplicate_fleet, bp_near(FIRST_AT)) != 0; break;
    case LOG_MERGE_FLEETS: done = join_fleets(FAR_AT(uint16_ua, order), length); break;
    case LOG_DESIGN: done = change_design(order); break;
    case LOG_PRODUCTION: done = change_production(order, length); break;
    case LOG_BATTLE_PLAN: done = change_battle_plan(order); break;
    case LOG_RESEARCH: done = change_research(FAR_AT(uint8_t, order)); break;
    case LOG_PLANET_SETTINGS: done = change_planet_settings(FAR_AT(struct SettingsOrder, order)); break;
    case LOG_PASSWORD:
      if (making_turns()) player->password = *FAR_AT(uint32_ua, order);
      break;
    case LOG_RELATIONS: memcpy(LINN(race_of(g_current_player) + offsetof(struct Player, relations)), LIN(order), g_player_count); break;
    case LOG_FLEET_PLAN: done = change_fleet_plan(FAR_AT(struct ValueOrder, order)); break;
    case LOG_DETONATE: done = change_minefield(FAR_AT(struct ValueOrder, order)); break;
    case LOG_FLEET_NAME: done = change_fleet_name(order); break;
    case LOG_ZIP_PRODUCTION:
      if (!making_turns()) break;
      done = length <= sizeof player->zip_production;
      if (done) memcpy(player->zip_production, LIN(order), length);
      break;
    default: break;
  }
  FRAME_LEAVE();
  return done;
}

static uint16_t order_at(uint16_t at) { return *FAR_AT(uint16_ua, g_order_log + at); }

/* replay_orders: carry out the whole log again.
 * Tag: 9:0x649a FUN_1040_649a, FAR CDECL (); AX = 1 when every order could be carried out. */
DECOMP(9, 0x649a, replay_orders, FAR_CDECL)
uint16_t replay_orders(void)
{
  enum { FRAME = 8, ORDERS_CHANGED = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t done = 1, closed = g_order_log_closed;
  if (g_order_log_length != 0) {
    g_order_log_closed = 1;
    for (int16_t at = 0; (int16_t)g_order_log_length > at; at = (int16_t)(at + BLOCK_SIZE(order_at((uint16_t)at)) + HEADER_SIZE)) {
      uint16_t header = order_at((uint16_t)at);
      done &= CALL16(carry_out_order, BLOCK_TYPE(header), BLOCK_SIZE(header), ARG32(g_order_log + (uint16_t)at + HEADER_SIZE));
    }
    g_order_log_closed = closed;
    g_command_line_flags_maybe &= (uint8_t)~ORDERS_CHANGED;
  }
  FRAME_LEAVE();
  return done;
}

/* for_each_order: call a function for every order of the log until it answers 0.
 * Tag: 9:0x8432 FUN_1040_8432, FAR CDECL (function: far pointer to a CDECL function (order: far pointer, kind, length, id, amounts), id, amounts: far
 * pointer, both only handed on); no result. */
DECOMP(9, 0x8432, for_each_order, FAR_CDECL)
void for_each_order(uint32_t function, uint16_t id, uint32_t amounts)
{
  enum { FRAME = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t at = 0;
  while ((int16_t)g_order_log_length > at) {
    uint16_t header = order_at((uint16_t)at);
    uint16_t more = (uint16_t)CALL_AT(function, ARG32(g_order_log + (uint16_t)at + HEADER_SIZE), BLOCK_TYPE(header), BLOCK_SIZE(header), id, ARG32(amounts));
    if (more == 0) break;
    at = (int16_t)(at + BLOCK_SIZE(order_at((uint16_t)at)) + HEADER_SIZE);
  }
  FRAME_LEAVE();
}

/* ---- The files of a player --------------------------------------------------------------------------------------------------------------------- */

/* A file error throws to the catch point at g_catch_buffer. The functions below set their own and put the old one back. The turns of the tutorial are
 * resources: files one after the other, behind a byte with their number. read_file takes its data from g_file_in_memory while that is not 0. */
enum { SHOWN_AS_ERROR = MB_ICONHAND, CREATE_FILE = 4114, NO_FILE = 0xffff, BAD_FILE = 3,
       DS_GAME_FILE_NAME = 0x5764, DS_OWN_COMMENTS = 0x0ac0, DS_MESSAGE_FILTER = 0x5508, DS_NOTES = 0x1604 /* g_planet_flag_table */ };

static struct FileHeader *file_header(void) { return &NEAR_AT(struct FileHeader, DS_BLOCK_DATA); }

static void release_file_in_memory(uint16_t resource)
{
  GlobalUnlock(resource);
  FreeResource(resource);
}
static uint16_t next_block_header(void) { return *FAR_AT(uint16_ua, g_file_in_memory); }
static void skip_files(uint16_t count)
{
  for (; count != 0; count--)
    do g_file_in_memory += BLOCK_SIZE(next_block_header()) + HEADER_SIZE;
    while (BLOCK_TYPE(next_block_header()) != BLK_FILE_HEADER);
}

/* The key and the computer that wrote the orders: the host finds out that way whether two players use the same copy of the game. */
static void note_orders_key(void)
{
  if (!making_turns() || g_player_key_table == 0) return;
  struct OrdersKey *key = orders_key(g_current_player);
  memset(key, 0, sizeof *key);
  if (BLOCK_SIZE(g_block_header_word) != sizeof(struct OrdersInfo)) return;
  const struct OrdersInfo *info = &NEAR_AT(struct OrdersInfo, DS_BLOCK_DATA);
  key->key = info->key;
  memcpy(key->proof, info->computer, sizeof key->proof);
}

static void read_log(int16_t length)
{
  for (int16_t at = 0; at < length; at = (int16_t)(at + BLOCK_SIZE(g_block_header_word) + HEADER_SIZE)) {
    CALL(read_block);
    CALL(far_memmove, ARG32(g_order_log + (uint16_t)at), ARG32(ds_far(DS_BLOCK_HEADER)), HEADER_SIZE);
    CALL(far_memmove, ARG32(g_order_log + (uint16_t)at + HEADER_SIZE), ARG32(ds_far(DS_BLOCK_DATA)), BLOCK_SIZE(g_block_header_word));
  }
}

/* The player's own messages follow the log; they go to the end of the list. */
static void read_comments(void)
{
  enum { COMMENT_HEAP = 8 };
  uint32_t last = ds_far(DS_OWN_COMMENTS);
  while (*FAR_AT(uint32_ua, last) != 0) last = *FAR_AT(uint32_ua, last);
  while (BLOCK_TYPE(g_block_header_word) == BLK_MESSAGE_OUT) {
    uint32_t comment = CALL(heap_alloc, BLOCK_SIZE(g_block_header_word), COMMENT_HEAP);
    *FAR_AT(uint32_ua, last) = comment;
    memcpy(LIN(comment), LINN(DS_BLOCK_DATA), BLOCK_SIZE(g_block_header_word));
    FAR_AT(struct Comment, comment)->next = 0;
    g_own_comment_count++;
    last = comment;
    CALL(read_block);
  }
}

/* load_orders: read an orders file into the log and the list of the player's messages.
 * Tag: 9:0x78a0 FUN_1040_78a0, FAR CDECL (name: near pointer to the file's name); AX = 0 when it could not be read.
 * Orders for another game or an earlier turn are not read, and that is no error. */
DECOMP(9, 0x78a0, load_orders, FAR_CDECL)
uint16_t load_orders(uint16_t name)
{
  enum { FRAME = 30, CATCH_AT = -30, RESOURCE_AT = -10, OPEN_READ = 16416, TUTORIAL_GAME = 8, TUTORIAL_ORDERS = 10001, TUTORIAL_FILE = 10000,
         ORDERS_FROM_THE_FUTURE = 30, FILE_SUBMITTED = 4096, SUBMITTED = 4, PLAYER_SUBMITTED = 2 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t *resource = &BP_LOCAL(uint16_t, RESOURCE_AT), catcher = g_catch_buffer, answer = 1;
  g_order_log_length = 0;
  g_last_order_at = NO_ORDER;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CALL16(catch_errors, g_catch_buffer) != 0) {
    g_catch_buffer = catcher;
    answer = g_file_in_memory == 0 && g_batch_file_handle_maybe == NO_FILE;
    if (g_file_in_memory != 0) release_file_in_memory(*resource);
    else if (g_batch_file_handle_maybe != NO_FILE) CALL(close_read_file);
    FRAME_LEAVE();
    return answer;
  }
  bool in_file = true;
  if ((g_game_flags & TUTORIAL_GAME) != 0 && g_current_player == 0 && making_turns()) {
    *resource = LoadResource(g_app_instance, FindResource(g_app_instance, TUTORIAL_ORDERS, TUTORIAL_FILE));
    if (*resource != 0) g_file_in_memory = LockResource(*resource);
    if (*resource == 0 || g_file_in_memory == 0) {
      g_catch_buffer = catcher;
      FRAME_LEAVE();
      return 0;
    }
    if (*FAR_AT(uint8_t, g_file_in_memory) <= g_current_turn) {
      g_file_in_memory = 0;
      release_file_in_memory(*resource);
    } else {
      g_file_in_memory++;
      skip_files(g_current_turn);
      in_file = false;
    }
  }
  if (in_file) CALL(open_file_to_read, name, OPEN_READ);
  CALL(read_block);
  if (g_game_id == file_header()->game_id && g_current_turn < file_header()->turn) CALL(report_file_error, ORDERS_FROM_THE_FUTURE);
  if (g_game_id == file_header()->game_id && g_current_turn == file_header()->turn) {
    uint16_t submitted = (file_header()->flags & FILE_SUBMITTED) != 0;
    g_file_version = file_header()->version;
    g_ui_flags_c_maybe = (uint8_t)((g_ui_flags_c_maybe & ~SUBMITTED) | (submitted ? SUBMITTED : 0));
    if (making_turns()) {
      struct Player *player = player_row(g_current_player);
      player->turn_flags = (uint16_t)((player->turn_flags & ~PLAYER_SUBMITTED) | (submitted ? PLAYER_SUBMITTED : 0));
    }
    CALL(read_block);
    int16_t length = NEAR_AT(int16_t, DS_BLOCK_DATA);
    note_orders_key();
    read_log(length);
    CALL(read_block);
    read_comments();
    answer = BLOCK_TYPE(g_block_header_word) == BLK_END;
    if (answer != 0) g_order_log_length = (uint16_t)length;
    if (g_file_in_memory != 0) {
      release_file_in_memory(*resource);
      g_file_in_memory = 0;
    } else {
      CALL(close_read_file);
    }
    g_catch_buffer = catcher;
    CALL(set_game_changed, 0);
  } else {
    if (g_file_in_memory != 0) {
      g_file_in_memory = 0;
      release_file_in_memory(*resource);
    } else {
      CALL(close_read_file);
    }
    g_catch_buffer = catcher;
  }
  FRAME_LEAVE();
  return answer;
}

/* check_orders_file: read the orders file of a player through to see whether it is whole.
 * Tag: 9:0x7c26 FUN_1040_7c26, FAR CDECL (player, error: out, near pointer); AX = 0 when it is not, and then error gets the reason. No reason is given
 * when there is no file. A file that cannot be opened leaves the catch point of this function set. */
DECOMP(9, 0x7c26, check_orders_file, FAR_CDECL)
uint16_t check_orders_file(uint16_t player, uint16_t error)
{
  enum { FRAME = 26, CATCH_AT = -26, ORDERS_FILE = 1, OPEN_READ = 32, NOT_FOUND = 4 };
  FRAME_ENTER(FRAME);
  uint16_t catcher = g_catch_buffer, whole = 1;
  g_order_log_length = 0;
  g_last_order_at = NO_ORDER;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CALL16(catch_errors, g_catch_buffer) != 0) {
    g_catch_buffer = catcher;
    if (g_batch_file_handle_maybe != NO_FILE) {
      CALL(close_read_file);
      NEAR_AT(uint16_ua, error) = BAD_FILE;
      whole = 0;
    }
    FRAME_LEAVE();
    return whole;
  }
  g_file_error_code_maybe = 0;
  if (CALL16(open_player_file, ORDERS_FILE, player, OPEN_READ) == 0) {
    if (g_file_error_code_maybe != NOT_FOUND) NEAR_AT(uint16_ua, error) = g_file_error_code_maybe;
    FRAME_LEAVE();
    return 0;
  }
  CALL(read_block);
  int16_t length = NEAR_AT(int16_t, DS_BLOCK_DATA);
  for (int16_t at = 0; at < length; at = (int16_t)(at + BLOCK_SIZE(g_block_header_word) + HEADER_SIZE)) CALL(read_block);
  do CALL(read_block);
  while (BLOCK_TYPE(g_block_header_word) == BLK_MESSAGE_OUT);
  if (BLOCK_TYPE(g_block_header_word) == BLK_END) {
    g_order_log_length = (uint16_t)length;
  } else {
    NEAR_AT(uint16_ua, error) = BAD_FILE;
    whole = 0;
  }
  CALL(close_read_file);
  g_catch_buffer = catcher;
  FRAME_LEAVE();
  return whole;
}

/* save_orders: write the log and the player's messages to the orders file.
 * Tag: 9:0x7d1e FUN_1040_7d1e, FAR CDECL (name: near pointer to the game's file name, player); AX = 0 when that failed.
 * A default production queue that is new since the turn was loaded is logged first. */
DECOMP(9, 0x7d1e, save_orders, FAR_CDECL)
uint16_t save_orders(uint16_t name, uint16_t player)
{
  enum { FRAME = 48, CATCH_AT = -46, INFO_AT = -28, ORDERS_FILE = 1, CANNOT_WRITE_ORDERS = 17, DS_ZIP_DEFAULT = DS_ZIP_PRESETS + offsetof(struct ZipPreset, kind) };
  FRAME_ENTER_REGS(FRAME, 2);
  if (player == g_current_player && (player_row(player)->status_flags & PLAYER_STATUS_COMPUTER) == 0) {
    uint16_t length = (uint16_t)((NEAR_AT(struct ZipPreset, DS_ZIP_PRESETS).count + 1) * sizeof(uint16_t));
    if (memcmp(player_row(player)->zip_production, LINN(DS_ZIP_DEFAULT), length) != 0) CALL(log_order, LOG_ZIP_PRODUCTION, length, DS_ZIP_DEFAULT);
  }
  memmove(LINN(DS_GAME_FILE_NAME), LINN(name), strlen(LINN(name)) + 1);
  if (CALL16(create_player_file, ORDERS_FILE, player, 0) == 0) {
    CALL(show_message, CANNOT_WRITE_ORDERS, SHOWN_AS_ERROR);
    FRAME_LEAVE();
    return 0;
  }
  uint16_t catcher = g_catch_buffer;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CALL16(catch_errors, g_catch_buffer) != 0) {
    g_catch_buffer = catcher;
    CALL(close_read_file);
    FRAME_LEAVE();
    return 0;
  }
  struct OrdersInfo *info = &BP_LOCAL(struct OrdersInfo, INFO_AT);
  info->log_length = g_order_log_length;
  info->key = g_global_settings_value_maybe;
  memcpy(info->computer, g_computer_id, sizeof info->computer);
  CALL(write_block, BLK_ORDERS_INFO, sizeof *info, ARG32(bp_far(INFO_AT)));
  for (int16_t at = 0; (int16_t)g_order_log_length > at; at = (int16_t)(at + BLOCK_SIZE(order_at((uint16_t)at)) + HEADER_SIZE)) {
    uint16_t header = order_at((uint16_t)at);
    CALL(write_block, BLOCK_TYPE(header), BLOCK_SIZE(header), ARG32(g_order_log + (uint16_t)at + HEADER_SIZE));
  }
  uint32_t comment = g_own_comment_list;
  for (uint16_t left = g_own_comment_count; left != 0; left--) {
    CALL(write_block, BLK_MESSAGE_OUT, abs16(FAR_AT(struct Comment, comment)->length) + sizeof(struct Comment), ARG32(comment));
    comment = FAR_AT(struct Comment, comment)->next;
  }
  CALL(write_block, BLK_END, 0, ARG32(0));
  CALL(close_read_file);
  g_catch_buffer = catcher;
  CALL(set_game_changed, 0);
  g_command_line_flags_maybe |= ORDERS_SAVED;
  FRAME_LEAVE();
  return 1;
}

/* write_tutorial_file: write a turn of the tutorial to disk.
 * Tag: 9:0x7eea FUN_1040_7eea, FAR CDECL (number: the turn, from 32 on a host file); AX = 1, 0 = it failed, 2 = there is no such turn.
 * Turns below 32 become the turn file of player 1 (.m1). Of the files from 32 on only number 37 gets the name of a host file (.hst). */
DECOMP(9, 0x7eea, write_tutorial_file, FAR_CDECL)
uint16_t write_tutorial_file(uint16_t number)
{
  enum { FRAME = 56, NAME_AT = -56, CATCH_AT = -26, RESOURCE_AT = -8, NO_SUCH_TURN = 2, SECOND_SET = 32, HOST_FILE = 37, TUTORIAL_NAME = 482,
         FIRST_FILES = 10003, FIRST_TYPE = 10002, SECOND_FILES = 10005, SECOND_TYPE = 10004, DS_DOT_HST = 2422, DS_DOT_M1 = 2427 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t *resource = &BP_LOCAL(uint16_t, RESOURCE_AT), catcher = g_catch_buffer, answer = 0;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CALL16(catch_errors, g_catch_buffer) != 0) {
    g_catch_buffer = catcher;
    if (g_file_in_memory != 0) release_file_in_memory(*resource);
    else if (g_batch_file_handle_maybe == NO_FILE) answer = 1;
    else CALL(close_read_file);
    FRAME_LEAVE();
    return answer;
  }
  bool second = (int16_t)number >= SECOND_SET;
  uint16_t skipped = second ? (uint16_t)(number - SECOND_SET) : number;
  *resource = LoadResource(g_app_instance, second ? FindResource(g_app_instance, SECOND_FILES, SECOND_TYPE) : FindResource(g_app_instance, FIRST_FILES, FIRST_TYPE));
  if (*resource != 0) g_file_in_memory = LockResource(*resource);
  if (*resource != 0 && g_file_in_memory != 0) {
    if (*FAR_AT(uint8_t, g_file_in_memory) <= (int16_t)skipped) {
      answer = NO_SUCH_TURN;
    } else {
      g_file_in_memory++;
      skip_files(skipped);
      uint16_t length = CALL16(load_string_near, TUTORIAL_NAME, bp_near(NAME_AT));
      strcpy(LINN(bp_near(NAME_AT) + length), LINN(number == HOST_FILE ? DS_DOT_HST : DS_DOT_M1));
      CALL(open_file_to_read, bp_near(NAME_AT), CREATE_FILE);
      do {
        uint16_t size = (uint16_t)(BLOCK_SIZE(next_block_header()) + HEADER_SIZE);
        CALL(write_file, ARG32(g_file_in_memory), size);
        g_file_in_memory += size;
      } while (BLOCK_TYPE(next_block_header()) != BLK_FILE_HEADER);
      CALL(close_read_file);
      answer = 1;
    }
    g_file_in_memory = 0;
    release_file_in_memory(*resource);
  }
  g_catch_buffer = catcher;
  FRAME_LEAVE();
  return answer;
}

/* The designs of the others that this player has seen. */
static void write_seen_designs(uint16_t player, uint16_t tables, uint16_t designs)
{
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++) {
    if ((player_row(other)->status_flags & PLAYER_STATUS_BIT_0) == 0 || other == player) continue;
    uint32_t design = NEAR_AT(uint32_ua, tables + other * sizeof(uint32_t));
    for (uint16_t n = 0; n < designs; n++, design += sizeof(struct ShipDesign))
      if ((FAR_AT(struct ShipDesign, design)->flags & DESIGN_FLAG_FREE) == 0) CALL(write_design, ARG32(design), 0);
  }
}

static void write_scores(void)
{
  enum { YEARS_KEPT = 100 };
  uint16_t oldest = g_current_turn <= YEARS_KEPT ? 0 : (uint16_t)(g_current_turn - YEARS_KEPT);
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    if (g_score_history[player] == 0) continue;
    for (int16_t n = 0; n < (int16_t)g_score_history_counts[player]; n++) {
      uint32_t score = g_score_history[player] + (uint32_t)n * sizeof(struct ScoreRecord);
      if (FAR_AT(struct ScoreRecord, score)->rank >= oldest) CALL(write_block, BLK_SCORE, sizeof(struct ScoreRecord), ARG32(score));
    }
  }
}

/* What the computer player remembers (its first word is the size of it all), in blocks of the greatest size. */
static void write_notes(void)
{
  uint32_t notes = NEAR_AT(uint32_ua, DS_NOTES);
  if (notes == 0 || *FAR_AT(uint16_ua, notes) <= sizeof(uint16_t)) return;
  uint16_t left = *FAR_AT(uint16_ua, notes);
  while ((int16_t)left > BLOCK_SIZE_MASK) {
    CALL(write_block, BLK_NOTES, BLOCK_SIZE_MASK, ARG32(notes));
    notes += BLOCK_SIZE_MASK;
    left = (uint16_t)(left - BLOCK_SIZE_MASK);
  }
  CALL(write_block, BLK_NOTES, left, ARG32(notes));
}

/* write_history_file: write all that a player knows about the universe from earlier turns to the player's history file.
 * Tag: 9:0x80da FUN_1040_80da, FAR CDECL (player); AX = 0 when that failed. */
DECOMP(9, 0x80da, write_history_file, FAR_CDECL)
uint16_t write_history_file(uint16_t player)
{
  enum { FRAME = 46, CATCH_AT = -42, COUNTS_AT = -22, HISTORY_FILE = 4, CANNOT_WRITE_HISTORY = 18, WELL_KNOWN = 3, ALWAYS = 1 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (CALL16(create_player_file, HISTORY_FILE, player, 0) == 0) {
    CALL(show_message, CANNOT_WRITE_HISTORY, SHOWN_AS_ERROR);
    FRAME_LEAVE();
    return 0;
  }
  uint16_t catcher = g_catch_buffer;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CALL16(catch_errors, g_catch_buffer) != 0) {
    g_catch_buffer = catcher;
    CALL(close_read_file);
    FRAME_LEAVE();
    return 0;
  }
  struct ValueOrder *counts = &BP_LOCAL(struct ValueOrder, COUNTS_AT); /* planets, fleets */
  *counts = (struct ValueOrder){g_planet_count, player_row(player)->fleet_and_sb_counts & PLAYER_FLEET_COUNT_MASK};
  CALL(write_block, BLK_HISTORY, sizeof *counts, ARG32(bp_far(COUNTS_AT)));
  uint32_t planet = MK_FP(g_planet_table_segment_maybe, g_planet_table);
  for (int16_t n = 0; n < (int16_t)g_planet_count; n++, planet += sizeof(struct Planet))
    CALL(write_planet, ARG32(planet), FAR_AT(struct Planet, planet)->info_level >= WELL_KNOWN ? BLK_PLANET : BLK_PLANET_OLD, ALWAYS);
  CALL(write_block, BLK_MESSAGE_FILTER, g_message_filter_size, ARG32(ds_far(DS_MESSAGE_FILTER)));
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++)
    if (other != player && (player_row(other)->record_flags & PLAYER_RECORD_LONG_MASK) != 0) CALL(write_player, race_of(other), 0);
  write_seen_designs(player, DS_SHIP_DESIGNS, SHIP_DESIGNS_PER_PLAYER);
  write_seen_designs(player, DS_SB_DESIGNS, STARBASE_DESIGNS_PER_PLAYER);
  write_scores();
  write_notes();
  CALL(write_block, BLK_END, 0, ARG32(0));
  CALL(close_read_file);
  g_catch_buffer = catcher;
  FRAME_LEAVE();
  return 1;
}

/* ---- Two more about planets and designs ------------------------------------------------------------------------------------------------------ */

/* abandon_planet: make a planet nobody's: no people, no production queue, no defenses, no scanner, no starbase.
 * Tag: 9:0x553a FUN_1040_553a, FAR CDECL (planet: far pointer to a record of the planet); no result.
 * What a Claim Adjuster made of the environment turns back. The queue that is freed is that of planet number `id` of the table, which is the planet
 * itself as long as the table holds every planet. */
DECOMP(9, 0x553a, abandon_planet, FAR_CDECL)
void abandon_planet(uint32_t planet_at)
{
  enum { CLAIM_ADJUSTER = 3 };
  FRAME_ENTER_REGS(0, 2);
  struct Planet *planet = FAR_AT(struct Planet, planet_at);
  if ((int16_t)planet->owner >= 0 && race_number(planet->owner, RACE_ATTR_PRIMARY_TRAIT) == CLAIM_ADJUSTER)
    memcpy(planet->env_current, planet->env_original, sizeof planet->env_current);
  planet->owner = OWNER_NONE;
  planet->surface_cargo[CARGO_COLONISTS] = 0;
  if (planet->queue != 0) {
    uint32_t in_table = MK_FP(g_planet_table_segment_maybe, (uint16_t)(g_planet_table + planet->id * sizeof(struct Planet)));
    CALL(typed_array_free, ARG32(FAR_AT(struct Planet, in_table)->queue));
    FAR_AT(struct Planet, in_table)->queue = 0;
    planet->queue = 0;
  }
  planet->installations_2 = (planet->installations_2 & ~(uint32_t)(ALL_TO_RESEARCH | PLANET_DEFENSES_MASK)) | NO_SCANNER;
  planet->flags &= (uint8_t)~PLANET_FLAG_HAS_STARBASE;
  planet->starbase = 0;
  FRAME_LEAVE();
}

/* The more units there are, the more of them another percent costs. */
static uint16_t cloak_percent(int16_t units)
{
  if (units <= 100) return (uint16_t)(units / 2);
  if ((units -= 100) <= 200) return (uint16_t)(units / 8 + 50);
  if ((units -= 200) <= 312) return (uint16_t)(units / 24 + 75);
  if ((units -= 312) <= 512) return (uint16_t)(units / 64 + 88);
  return units >= 1000 ? 98 : units >= 768 ? 97 : 96;
}

/* design_cloak_percent: how well a design hides.
 * Tag: 9:0x55f4 FUN_1040_55f4, FAR CDECL (design: far pointer, player or -1, thief: out, near pointer or 0); AX = percent.
 * The units of the parts are added up. thief gets 80 for a design with a Robber Baron scanner, 70 for one
 * with a Pick Pocket scanner, else 0. */
DECOMP(9, 0x55f4, design_cloak_percent, FAR_CDECL)
uint16_t design_cloak_percent(uint32_t design_at, uint16_t player, uint16_t thief)
{
  enum { FRAME = 14, FIRST_STARBASE_HULL = 32, IMPROVED_STARBASES = 3, STARBASE_UNITS = 40, SUPER_STEALTH_UNITS = 300, SCANNER = 2, PICK_POCKET = 5, ROBBER_BARON = 14,
         PICK_POCKET_VALUE = 70, ROBBER_BARON_VALUE = 80, MOST_UNITS = 25000 };
  FRAME_ENTER_REGS(FRAME, 2);
  const struct ShipDesign *design = FAR_AT(struct ShipDesign, design_at);
  uint16_t slots = design->slot_count, percent = 0;
  int32_t units = 0;
  if (player != NOBODY) {
    if ((int16_t)design->hull >= FIRST_STARBASE_HULL && CALL16(race_has_trait, race_of(player), IMPROVED_STARBASES) != 0) units = STARBASE_UNITS;
    if (race_number(player, RACE_ATTR_PRIMARY_TRAIT) == PRIMARY_TRAIT_SUPER_STEALTH) units += SUPER_STEALTH_UNITS;
  }
  if (thief != 0) NEAR_AT(int16_ua, thief) = 0;
  for (uint16_t n = 0; n < slots; n++) {
    uint32_t slot_at = design_at + offsetof(struct ShipDesign, slots) + n * sizeof(struct DesignSlot);
    const struct DesignSlot *slot = FAR_AT(struct DesignSlot, slot_at);
    units += CALLS(slot_cloak_units, ARG32(slot_at));
    if (thief == 0 || slot->category != SCANNER) continue;
    int16_t value = slot->item == PICK_POCKET ? PICK_POCKET_VALUE : slot->item == ROBBER_BARON ? ROBBER_BARON_VALUE : 0;
    if (NEAR_AT(int16_ua, thief) < value) NEAR_AT(int16_ua, thief) = value;
  }
  if (units > 0 && units <= MOST_UNITS) percent = cloak_percent((int16_t)units);
  FRAME_LEAVE();
  return percent;
}
