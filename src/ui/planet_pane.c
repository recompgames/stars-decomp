/* Decompiled code segment 9 (NE segment 9, selector 0x0048): the pane of the selected planet and its tiles (minerals, status, starbase,
 * production, fleets in orbit) and the list
 * boxes the game draws itself.
 * The rest of the segment: files/order_log.c (log of the player's orders, replay, order and history files), game/planet_economy.c (planet value, capacity, mines, factories, defenses). */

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
#include "src/ui/planet_pane_shared.h"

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
    FRAME = 24, PLACE_AT = -20, MARGIN = 12, PICTURES = 28, FIRST_PICTURE = 8, IN_A_ROW = 7, PICTURE = 64, EDGE = 70, BUTTONS_LEFT = 95,
    NOTHING = 0xffff
  };
  FRAME_ENTER_REGS(FRAME, 2);
  struct PaneTile *tile = &NEAR_AT(struct PaneTile, tile_at);
  const RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
  int16_t id = NEAR_AT(int16_ua, thing), picture = 0;
  uint16_t title;
  if (g_selection_kind == KIND_PLANET) {
    title = CALL16(planet_name_text, id);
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
  int16_t y = (int16_t)(place->top + ((g_program_flags_c & FLAG_C_COMPACT_PANE) != 0 ? 2 : 6));
  if (g_selection_kind == KIND_FLEET) {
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
    bool compact = (g_program_flags_c & FLAG_C_COMPACT_PANE) != 0;
    y = (int16_t)(y - (compact ? 2 : 4));
    if (compact) height = (int16_t)(height - 2);
    uint16_t last = g_selection_kind == KIND_FLEET ? PANE_RENAME : PANE_NEXT;
    for (uint16_t n = PANE_PREVIOUS; n <= last; n++) {
      SetWindowPos(g_pane_buttons[n], 0, button_x, y, width, height, SWP_MOVE_AND_SIZE);
      show_button(n, SW_SHOW);
      y = (int16_t)(y + height + ((g_program_flags_c & FLAG_C_COMPACT_PANE) != 0 ? 2 : 3));
    }
  }
  FRAME_LEAVE();
}

/* Take every control of the pane away, and the places the mouse can hit. */
static void hide_all_controls(void)
{
  for (uint16_t n = 0; n < PANE_BUTTONS; n++) show_button(n, SW_HIDE);
  for (uint16_t n = 0; n < 3; n++) ShowWindow(g_order_combos[n], SW_HIDE);
  ShowWindow(g_hwnd_amount_edit, SW_HIDE);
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
  enum { FRAME = 32, CLIENT_AT = -8, NOTHING = 0xffff, DECEASED = 783, DECEASED_LENGTH = 8 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (g_selected_object_id == NOTHING) {
    hide_all_controls();
    if ((NEAR_AT(struct Player, DS_PLAYERS + g_current_player * sizeof(struct Player)).turn_flags & PLAYER_TURN_OUT) != 0 && dc != 0) {
      GetClientRect(g_hwnd_command_pane, bp_far(CLIENT_AT));
      SetBkColor(dc, g_color_btnface);
      SetTextColor(dc, g_color_btntext);
      uint16_t text = game_text(DECEASED);
      CALL(draw_text_diagonal, dc, bp_near(CLIENT_AT), text, DECEASED_LENGTH);
    }
    FRAME_LEAVE();
    return;
  }
  bool fleet = g_selection_kind == KIND_FLEET, own_dc = dc == 0;
  uint16_t tiles = fleet ? DS_FLEET_TILES : DS_PLANET_TILES, count = fleet ? FLEET_TILES : PLANET_TILES;
  uint16_t thing = fleet ? DS_CURRENT_FLEET : DS_CURSOR_PLANET;
  if (own_dc) dc = GetDC(g_hwnd_command_pane);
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
  if (own_dc) ReleaseDC(g_hwnd_command_pane, dc);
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
  if (g_selection_kind == KIND_PLANET) {
    uint16_t name = CALL16(planet_name_text, cursor_planet()->id);
    CALL(load_string_near, PLANET, bp_near(TITLE_AT));
    lstrcat(bp_far(TITLE_AT), ds_far(name));
    title = bp_near(TITLE_AT);
  } else if (g_selection_kind == KIND_FLEET) {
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
    length = print_two(g_fmt_decimal_percent, (uint16_t)percent, (uint16_t)hundredths);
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
    WARP_SHIFT = 10, WARP_MASK = 15, SLOWEST_WARP = 4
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
  uint16_t dock = *FAR_AT(uint16_ua, CALL(hull_by_number, design->hull) + HULL_DOCK), length;
  if (dock == 0) length = load_value(NONE_TEXT);
  else if (dock == UNLIMITED) length = load_value(NO_LIMIT);
  else length = (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), g_fmt_kt, dock);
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
  uint32_t shields = CALL(design_shield_strength, ARG32(design_at), g_current_player);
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
       g_program_flags_d & FLAG_D_DRIVER_BUTTON, text);
  if (warp > 0) {
    SetRect(ds_far(spot_at(SPOT_DRIVER_WARP)), (int16_t)(x + button_width + MARGIN), (int16_t)(y + 3), right, (int16_t)(y + line + 3));
    CALL(draw_warp_bar, dc, spot_at(SPOT_DRIVER_WARP), two_drivers ? -warp : warp, (g_cursor_what_word >> WARP_SHIFT & WARP_MASK) + SLOWEST_WARP);
  } else {
    SetRect(ds_far(spot_at(SPOT_DRIVER_WARP)), SPOT_GONE_TOP, SPOT_GONE_TOP, SPOT_GONE_BOTTOM, SPOT_GONE_BOTTOM);
    *pane_spot(SPOT_DRIVER) = *pane_spot(SPOT_DRIVER_WARP);
  }
  FRAME_LEAVE();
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
    FRAME = 72, PLACE_AT = -22, CLIENT_AT = -30, TEXT_AT = -70, MARGIN = 4, TITLE = 797, COMPLETION = 530, ROUTE_TO = 1242, ROUTE = 890,
    GAP = 8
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
  g_production_list_height = (uint16_t)(((g_program_flags_c & FLAG_C_COMPACT_PANE) != 0 ? 3 : 5) * (line + 2));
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
  if (planet->queue != 0 && FAR_AT(struct ListHeader, planet->queue)->count != 0) {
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
  EnableWindow(g_pane_buttons[PANE_CLEAR], queue != 0 && FAR_AT(struct ListHeader, queue)->count != 0);
  SetRect(ds_far(spot_at(SPOT_ROUTE)), button_x, y, (int16_t)(button_x + button_width), (int16_t)((line >> 1) + y + line));
  uint16_t text = game_text(ROUTE);
  CALL(draw_button, dc, spot_at(SPOT_ROUTE), BUTTON_NO_ARROW, (g_program_flags_d & FLAG_D_ROUTE_BUTTON) != 0, text);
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
    FRAME = 168, PLACE_AT = -38, GAUGE_AT = -30, FOUND_AT = -166, MARGIN = 4, IN_ORBIT = 807, OTHERS_HERE = 808, CARGO = 728, CARGO_LENGTH = 6,
    FUEL = 729, FUEL_LENGTH = 5, KIND_OF_FUEL = 4, KIND_OF_CARGO = 5, NOT_SELECTED = -1, FULLY_KNOWN = 7, LIST_LINES = 5, GAP = 8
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
  bool found = selected != NOT_SELECTED && CALL16(nth_object_at_place, planet_id, selected, bp_near(FOUND_AT), own_id) != 0;
  /* what nth_object_at_place leaves: the id, the kind and a copy of the fleet, or of the packet */
  const uint16_t kind = BP_LOCAL(uint16_ua, FOUND_AT + 2);
  const struct Fleet *other = &BP_LOCAL(struct Fleet, FOUND_AT + 4);
  const uint32_t other_at = bp_far(FOUND_AT + 4);
  bool packet = found && kind == KIND_PACKET;
  EnableWindow(g_pane_buttons[PANE_GOTO_FLEET], found && !packet && other->owner == g_current_player);
  remove_spot(SPOT_OTHER_FUEL);
  remove_spot(SPOT_OTHER_CARGO);
  bool unknown = !packet && other->version != FULLY_KNOWN;

  if ((g_program_flags_c & FLAG_C_COMPACT_PANE) == 0) {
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
    } else if ((tile->flags & TILE_VALUES_ONLY) != 0 || (g_program_flags_a & FLAG_A_GAUGES_HIDDEN) != unknown) {
      SetRect(bp_far(GAUGE_AT), x, y, right, (int16_t)(2 * step + y));
      FillRect(dc, bp_far(GAUGE_AT), g_brush_btnface);
    }
    g_program_flags_a = (uint8_t)((g_program_flags_a & ~FLAG_A_GAUGES_HIDDEN) | unknown);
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

  g_hwnd_amount_edit = CreateWindow(ds_far(g_class_name_edit), 0, EDIT, 100, 100, WIDE, EDIT_HEIGHT, pane, 0, g_app_instance, 0);
  SendMessage(g_hwnd_amount_edit, EM_LIMITTEXT, EDIT_LETTERS, 0);
  SendMessage(g_hwnd_amount_edit, WM_SETFONT, g_font_arial_bold_8pt, 0);
  g_edit_window_proc = GetWindowLong(g_hwnd_amount_edit, WINDOW_PROC);
  SetWindowLong(g_hwnd_amount_edit, WINDOW_PROC, g_fake_edit_proc_instance);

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
    if (g_selection_kind == KIND_PLANET && planet[n].id == g_selected_object_id) break;
    CALL(show_planet, 0, planet[n].id);
    return;
  }
  const uint32_ua *fleets = FAR_AT(uint32_ua, NEAR_AT(uint32_ua, DS_FLEET_PTRS));
  for (int16_t n = 0; n < (int16_t)g_fleet_count && fleets[n] != 0; n++) {
    const struct Fleet *fleet = FAR_AT(struct Fleet, fleets[n]);
    if (fleet->owner != g_current_player) continue;
    if (g_selection_kind != KIND_FLEET || fleet->id != g_selected_object_id) CALL(show_fleet, 0, fleet->id);
    return;
  }
}

/* A button or list of the pane of a planet was used. False when the message goes on to DefWindowProc. */
static bool planet_pane_command(uint16_t control, uint16_t what)
{
  enum { FOUND_AT = -180, SELECTION_CHANGED = 1, NOT_SELECTED = -1, REALLY_CLEAR = 481, YES_OR_NO = 8228, ANSWER_YES = 6, DESIGNER_WIDTH = 610, DESIGNER_HEIGHT = 470
         };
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
    bool found = selected != NOT_SELECTED && CALL16(nth_object_at_place, cursor_planet()->id, selected, bp_near(FOUND_AT), NOBODY) != 0;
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
      if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) {
        g_tutorial_flags_high |= TUTORIAL_HIGH_SEEN;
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
      if (g_selection_kind == KIND_FLEET) CALL(fleet_pane_command, window, wParam, ARG32(lParam));
      else if (!planet_pane_command(control, (uint16_t)(lParam >> 16))) goto unhandled;
      break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
      SetFocus(g_main_window);
      CALL(planet_pane_click, ARG32(lParam), wParam, message == WM_RBUTTONDOWN);
      break;
    case MDI_ACTIVATE:
      g_hwnd_active_mdi_child = wParam != 0 ? window : 0;
      break;
    default:
    unhandled:
      answer = DefWindowProc(window, message, wParam, lParam);
  }
  FRAME_LEAVE();
  return answer;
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
  const struct Planet *planet = FAR_REC(struct Planet, g_planet_table_segment, g_planet_table);
  for (int16_t n = 0; n < (int16_t)g_planet_count; n++, planet++) {
    if (planet->owner != g_current_player || (planet->flags & PLANET_FLAG_HAS_STARBASE) == 0) continue;
    const struct ShipDesign *base = own_starbase_design(planet->starbase & PLANET_STARBASE_DESIGN_MASK);
    if (*FAR_AT(uint16_ua, CALL(hull_by_number, base->hull) + HULL_DOCK) == 0) continue;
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
  uint32_t place = g_selection_kind == KIND_PLANET ? planet_position(g_selected_object_id) : current->xy;
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t entry = fleet_table_entry((uint16_t)n);
    if (entry == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, entry);
    if (selected == NO_FLEET ? fleet->planet_id != g_selected_object_id : fleet->id == selected || fleet->xy != current->xy) continue;
    CALL(fleet_description, fleet->id);
    add_to_fleets_combo(fleet->owner);
  }
  const struct MapObject *object = FAR_REC(struct MapObject, g_map_objects_segment, g_map_objects);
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
  enum { FRAME = 12, NOTHING = 0xffff, PLANET_REPORT = 0, FLEET_REPORT = 1, HAS_PLANET = 1, HAS_FLEET = 2, ADDING_WAYPOINTS = 16 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Planet *planet = cursor_planet();
  struct Fleet *current = &NEAR_AT(struct Fleet, DS_CURRENT_FLEET);
  uint16_t left_out = NO_FLEET;
  bool same_kind = g_selection_kind == kind;
  if (g_computer_player_runs != 0 && same_kind && g_selected_object_id == id) goto done;
  CALL(report_changed, g_selection_kind == KIND_PLANET ? PLANET_REPORT : FLEET_REPORT, 0);
  if (kind == KIND_PLANET) {
    CALL(report_changed, PLANET_REPORT, 0);
    if (CALL16(planet_record_io, id, DS_CURSOR_PLANET) == 0) goto done;
    g_selected_object_xy = planet_position(id);
    g_selected_place_waypoint = NOTHING;
    g_selected_waypoint_index = NOTHING;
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
    if (g_computer_player_runs == 0) {
      CALL(fill_production_list, 0, 0, 0, 0, 0);
      SendMessage(g_production_list_box, LB_SETCURSEL, 0, 0);
    }
  } else {
    CALL(report_changed, FLEET_REPORT, 0);
    if (CALL16(fleet_record_io, id, DS_CURRENT_FLEET) == 0) goto done;
    g_selected_object_xy = current->xy;
    if (current->planet_id == PLANET_NONE || (current->planet_id != planet->id && CALL16(planet_record_io, current->planet_id, DS_CURSOR_PLANET) == 0))
      planet->id = PLANET_NONE;
    g_selection_kinds = HAS_FLEET | (planet->id != PLANET_NONE ? HAS_PLANET : 0);
    g_selected_waypoint_index = 0;
    if (g_computer_player_runs == 0) {
      CALL(fill_waypoint_list);
      CALL(fill_fleet_composition_list);
      CALL(fill_battle_plan_combo, g_current_fleet_battle_plan + 1);
      left_out = id;
      const struct Waypoint *here = FAR_AT(struct Waypoint, current->waypoints + sizeof(struct ListHeader));
      SendMessage(g_order_combos[0], CB_SETCURSEL, here->flags & WAYPOINT_TASK_MASK, 0);
    }
  }
  g_selection_kind = kind;
  g_selected_object_id = id;
  g_program_flags_d &= (uint8_t)~(FLAG_D_DRIVER_BUTTON | FLAG_D_ROUTE_BUTTON);
  if (g_computer_player_runs != 0) goto done;
  if (!same_kind) hide_all_controls();
  CALL(fill_fleets_combo, left_out);
  if (same_kind) {
    CALL(draw_pane, 0, PART_ALL | PART_VALUES_ONLY);
  } else {
    InvalidateRect(g_hwnd_command_pane, 0, 1);
    if ((g_view_flags & ADDING_WAYPOINTS) != 0 && g_selection_kind == KIND_PLANET) {
      g_view_flags &= (uint16_t)~ADDING_WAYPOINTS;
      InvalidateRect(g_hwnd_toolbar, 0, 1);
    }
  }
  CALL(set_pane_title, g_hwnd_command_pane);
  if ((g_program_flags_b & FLAG_B_TUTORIAL) != 0) CALL(next_tutorial_step);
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
    struct Planet *planets = FAR_REC(struct Planet, g_planet_table_segment, g_planet_table);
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
  struct PaneTile *tiles = pane_tiles(g_selection_kind);
  int16_t count = g_selection_kind == KIND_FLEET ? FLEET_TILES : PLANET_TILES, top = TILE_GAP;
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
    GetClientRect(g_hwnd_command_pane, bp_far(ROOM_AT));
    room->top = top;
    room->left = (int16_t)(column * COLUMN_STEP + COLUMN_LEFT);
    room->right = (int16_t)(room->left + COLUMN_WIDTH);
    dc = GetDC(g_hwnd_command_pane);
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
    ReleaseDC(g_hwnd_command_pane, dc);
  }
done:
  FRAME_LEAVE();
}

/* set_compact_pane: change the heights of all tiles between the normal and the compact look.
 * Tag: 9:0x3aa8 FUN_1040_3aa8, FAR CDECL (compact: 1 or 0); no result; nothing is drawn. */
DECOMP(9, 0x3aa8, set_compact_pane, FAR_CDECL)
void set_compact_pane(uint16_t compact)
{
  enum { FRAME = 4, COLUMNS = 4, FROM_COLUMN = 0xffff };
  FRAME_ENTER_REGS(FRAME, 2);
  if ((g_program_flags_c & FLAG_C_COMPACT_PANE) >> FLAG_C_COMPACT_PANE_SHIFT != compact) {
    g_program_flags_c = (uint8_t)((g_program_flags_c & ~FLAG_C_COMPACT_PANE) | ((compact << FLAG_C_COMPACT_PANE_SHIFT) & FLAG_C_COMPACT_PANE));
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
    uint16_t kind = g_selection_kind;
    for (g_selection_kind = KIND_PLANET; g_selection_kind <= KIND_FLEET; g_selection_kind++)
      for (uint16_t column = 0; column < COLUMNS; column++) CALL(restack_tiles, column, FROM_COLUMN, 0);
    g_selection_kind = kind;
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
  if (g_selection_kind != KIND_PLANET && g_selection_kind != KIND_FLEET) goto done;
  uint16_t pane = g_hwnd_command_pane, column = x / COLUMN_STEP, inside = x % COLUMN_STEP;
  struct PaneTile *tiles = pane_tiles(g_selection_kind);
  int16_t count = g_selection_kind == KIND_FLEET ? FLEET_TILES : PLANET_TILES, n = 0;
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
    bool fleet = g_selection_kind == KIND_FLEET;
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
  CALL(init_button, bp_near(button_at), g_hwnd_command_pane, 0, spot_at(spot), BUTTON_NO_ARROW, REPEAT_AFTER, is_down, 1, text);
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
    FRAME = 36, BUTTON_AT = -36, MINED_AT = -12, SET_DEST = 889, ROUTE = 890, NO_SCANNERS = 1247,
    LINE_WIDTH = 180, STARTED_HOMEWORLD = 4, ORBITAL_ITEMS = 512, HUNDRED = 100, NOTHING = 0xffff
  };
  FRAME_ENTER_REGS(FRAME, 1);
  uint16_t cursor = 0, me = g_current_player;
  if (g_selection_kind != KIND_PLANET || right != 0) goto done;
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
      INFO_DWORD(INFO_MINERAL) = (uint32_t)(int32_t)mineral;
      INFO_DWORD(INFO_ON_SURFACE) = planet->surface_cargo[mineral];
      INFO_DWORD(INFO_CONCENTRATION) = planet->mineral_concentration[mineral];
      CALL(planet_mineral_output, DS_CURSOR_PLANET, MEM_SEL_DGROUP, bp_near(MINED_AT), NOTHING, NOTHING, 0);
      INFO_DWORD(INFO_MINED) = (&BP_LOCAL(uint32_ua, MINED_AT))[mineral];
      INFO_DWORD(INFO_IS_HOME_WORLD) = (planet->flags & STARTED_HOMEWORLD) != 0;
      break;
    }
    case SPOT_MINES: {
      bool factories = second_line <= y;
      INFO_WORD(INFO_KIND) = INFO_KIND_MINE_FACTORY;
      INFO_WORD(INFO_PLANET) = planet->id;
      INFO_WORD(INFO_ARE_FACTORIES) = factories;
      if (factories) {
        INFO_WORD(INFO_FULL_COUNT) = CALL16(planet_full_factories, DS_CURSOR_PLANET, MEM_SEL_DGROUP, me);
        INFO_WORD(INFO_BUILT) = (uint16_t)(planet->installations >> PLANET_FACTORIES_SHIFT);
        INFO_WORD(INFO_OPERABLE) = CALL16(planet_max_factories, DS_CURSOR_PLANET, MEM_SEL_DGROUP, me, 0);
      } else {
        INFO_WORD(INFO_FULL_COUNT) = CALL16(planet_full_mines, DS_CURSOR_PLANET, MEM_SEL_DGROUP, me);
        INFO_WORD(INFO_BUILT) = (uint16_t)((planet->installations & PLANET_MINES_MASK) >> PLANET_MINES_SHIFT);
        INFO_WORD(INFO_OPERABLE) = CALL16(planet_max_mines, DS_CURSOR_PLANET, MEM_SEL_DGROUP, me, 0);
      }
      break;
    }
    case SPOT_RESOURCES: {
      INFO_WORD(INFO_KIND) = INFO_KIND_RESOURCES;
      INFO_WORD(INFO_PLANET) = planet->id;
      int16_t resources = CALLS(planet_resources_per_year, DS_CURSOR_PLANET, MEM_SEL_DGROUP, me), kept = resources;
      if ((planet->installations_2 & ALL_TO_RESEARCH) == 0) kept = (int16_t)(kept - MulDiv(resources, player_row(me)->research_percent, HUNDRED));
      INFO_WORD(INFO_RESOURCES) = (uint16_t)resources;
      INFO_WORD(INFO_KEPT) = (uint16_t)kept;
      break;
    }
    case SPOT_POPULATION:
      INFO_WORD(INFO_KIND) = INFO_KIND_COLONISTS;
      INFO_WORD(INFO_PLANET) = planet->id;
      break;
    case SPOT_DEFENSES:
      CALL(best_planet_defense, DS_INFO + INFO_ITEM);
      INFO_WORD(INFO_KIND) = INFO_KIND_TECH_ITEM;
      break;
    case SPOT_SCANNER:
      if (is_alternate_reality(me)) {
        INFO_WORD(INFO_KIND) = INFO_KIND_TEXT;
        INFO_WORD(INFO_TEXT_WIDTH) = LINE_WIDTH;
        INFO_WORD(INFO_TEXT) = DS_LONG_TEXT;
        CALL(load_string_near, NO_SCANNERS, DS_LONG_TEXT);
      } else {
        CALL(best_planet_scanner, DS_INFO + INFO_ITEM);
        INFO_WORD(INFO_KIND) = INFO_KIND_TECH_ITEM;
      }
      break;
    case SPOT_STARBASE:
      INFO_WORD(INFO_KIND) = INFO_KIND_DESIGN;
      INFO_DWORD(INFO_DESIGN) = NEAR_AT(uint32_ua, DS_SB_DESIGNS + me * 4) + (planet->starbase & PLANET_STARBASE_DESIGN_MASK) * sizeof(struct ShipDesign);
      INFO_DWORD(INFO_SHOWS_DAMAGE) = 1;
      INFO_DWORD(INFO_IS_TOKEN) = 0;
      break;
    case SPOT_DRIVER:
      NEAR_AT(struct PartQuery, DS_INFO + INFO_ITEM).part.category = ORBITAL_ITEMS;
      NEAR_AT(struct PartQuery, DS_INFO + INFO_ITEM).part.item = (uint8_t)(warp + DRIVER_WARP_OF_ITEM);
      CALL(check_item_usable, DS_INFO + INFO_ITEM);
      INFO_WORD(INFO_KIND) = INFO_KIND_TECH_ITEM;
      break;
    case SPOT_SET_DESTINATION:
      if (press_spot(BUTTON_AT, spot, SET_DEST, (g_program_flags_d & FLAG_D_DRIVER_BUTTON) != 0)) g_program_flags_d ^= FLAG_D_DRIVER_BUTTON;
      goto done;
    case SPOT_ROUTE:
      if (press_spot(BUTTON_AT, spot, ROUTE, (g_program_flags_d & FLAG_D_ROUTE_BUTTON) != 0)) g_program_flags_d ^= FLAG_D_ROUTE_BUTTON;
      goto done;
  }
  CALL(show_info_popup, g_hwnd_command_pane, ARG32(point));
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
  const struct ListHeader *queue = queue_at != 0 ? FAR_AT(struct ListHeader, queue_at) : NULL;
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
  uint16_t old_font = italic ? SelectObject(dc, g_font_arial_bold_italic_8pt) : 0;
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
