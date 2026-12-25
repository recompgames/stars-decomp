/* Decompiled code segment 5 (NE segment 5, selector 0x0028).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg05.c.
 *
 * The information panel of the main window (MINEWNDPROC): what is known of the selected place, the struct NearestHit at DS:0x4b7c. It
 * shows a planet (its value, environment and minerals), a fleet or a map object (minefield, packet, wormhole or mystery trader). A click shows more of
 * the thing under the mouse: info_on_click fills the descriptor of src/info.h and show_info_popup draws it.
 * Here is also what a planet gives in minerals each year (planet_mineral_output). */
#include <string.h>

#include "runtime/ctl.h"
#include "src/crt34.h"
#include "src/info.h"
#include "src/pane.h"

enum { NOTHING = 0xffff /* no planet, fleet, map object or owner */, MINERALS = 3, AXES = 3 };
enum { SEES_ENVIRONMENT = 3, FULL_REPORT = 7 }; /* Planet.info_level and Fleet.version */
enum { DS_INFO_TITLE = 10262, DS_SELECTED_PLACE = 19324, DS_DEEP_SPACE = 1249, DS_KILOTONS = 1241 };
enum { BLACK = 0, RED = 255, GREEN = 32512, OLIVE = 32639, YELLOW = 65535, WHITE = 16777215 };

/* What lies at the selected place. */
static struct NearestHit *selected_place(void) { return &NEAR_AT(struct NearestHit, DS_SELECTED_PLACE); }
static struct MapObject *map_object(uint16_t n) {
  return FAR_REC(struct MapObject, g_map_objects_segment_maybe, g_map_objects + (uint16_t)(n * sizeof(struct MapObject)));
}
static struct Fleet *fleet_number(uint16_t n) { return FAR_AT(struct Fleet, fleet_table_entry(n)); }
/* The player in the id of a fleet. */
static uint16_t fleet_player(const struct Fleet *fleet) { return map_object_owner((uint8_t)(fleet->id >> 8)); }
static uint16_t player_bit(void) { return (uint16_t)(UINT32_C(1) << (g_current_player & 31)); }
static uint16_t primary_trait(uint16_t player) {
  return CALL16(race_attribute, DS_PLAYERS + player * sizeof(struct Player), RACE_ATTR_PRIMARY_TRAIT);
}
/* The height of the bars of a planet, of which six and some lines of text have to fit. */
static int16_t bar_height(int16_t top, int16_t bottom) { return (int16_t)((idiv16((int16_t)(bottom - 4 * g_text_line_height - top - 2), 6) + 1) & ~1); }
/* The height of the title line. */
static int16_t title_height(void) { return (int16_t)((g_text_line_height - 2) * 2); }

/* The number of the map object at a near address (signed: wrong beyond 32767 bytes). */
static uint16_t object_number(uint16_t at) { return (uint16_t)idiv16((int16_t)(at - g_map_objects), sizeof(struct MapObject)); }
static uint16_t objects_end(void) { return (uint16_t)(g_map_objects + g_map_object_count * sizeof(struct MapObject)); }

/* own_object_index_and_count: count the minefields of the current player.
 * Tag: 5:0x0474 FUN_1020_0474, FAR CDECL (id, out: near pointers to the number of that field, from 1, 0 = none, and to the count); no result. */
DECOMP(5, 0x0474, own_object_index_and_count, FAR_CDECL)
void own_object_index_and_count(uint16_t key, uint16_t out_pos, uint16_t out_cnt)
{
  uint16_t number = 0, count = 0;
  for (uint16_t at = g_map_objects, end = objects_end(); at < end; at = (uint16_t)(at + sizeof(struct MapObject))) {
    const struct MapObject *object = FAR_REC(struct MapObject, g_map_objects_segment_maybe, at);
    uint8_t bits = object->owner_kind_bits;
    if (map_object_kind(bits) != MAPOBJ_KIND_MINEFIELD || map_object_owner(bits) != g_current_player) continue;
    count++;
    if (object->id_kind == key) number = count;
  }
  NEAR_AT(uint16_ua, out_pos) = number;
  NEAR_AT(uint16_ua, out_cnt) = count;
}

/* several_things_at_place: is there more than one thing at the selected place.
 * Tag: 5:0x36a8 FUN_1020_36a8, FAR CDECL (); AX = 1 for yes. */
DECOMP(5, 0x36a8, several_things_at_place, FAR_CDECL)
uint16_t several_things_at_place(void)
{
  bool planet = g_selected_planet != NOTHING, fleet = g_selected_fleet != NOTHING, object = g_selected_map_object != NOTHING;
  if (planet + fleet + object > 1) return 1;
  uint16_t found = 0;
  if (fleet) {
    for (int16_t n = 0; n < (int16_t)g_fleet_count && fleet_table_entry((uint16_t)n) != 0; n++)
      if (fleet_number((uint16_t)n)->xy == g_selected_place_xy && ++found > 1) return 1;
  }
  if (object) {
    for (uint16_t at = g_map_objects, end = objects_end(); at < end; at = (uint16_t)(at + sizeof(struct MapObject)))
      if (FAR_REC(struct MapObject, g_map_objects_segment_maybe, at)->xy == g_selected_place_xy && ++found > 1) return 1;
  }
  return 0;
}

/* draw_cycle_button: draw the arrow at the right end of the title line that goes to the next thing at the place.
 * Tag: 5:0x344a FUN_1020_344a, FAR CDECL (dc, place: near pointer to a rectangle, on: 0 = grey); no result. */
DECOMP(5, 0x344a, draw_cycle_button, FAR_CDECL)
void draw_cycle_button(uint16_t hdc, uint16_t rect, uint16_t state)
{
  enum { FRAME = 4, WIDTH = 11, HEIGHT = 12, MASK_X = 35, MASK_Y = 57, ON_X = 24, ON_Y = 57, OFF_X = 0, OFF_Y = 45 };
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *place = &NEAR_AT(RectUA, rect);
  uint16_t memory = CreateCompatibleDC(hdc);
  uint16_t old = SelectObject(memory, g_bitmap_scanner);
  int16_t x = (int16_t)((int16_t)(place->right - place->left) / 2 + place->left - 5);
  int16_t y = (int16_t)(((int16_t)(place->bottom - place->top) >> 1) + place->top - 5);
  BitBlt(hdc, x, y, WIDTH, HEIGHT, memory, MASK_X, MASK_Y, SRCAND);
  BitBlt(hdc, x, y, WIDTH, HEIGHT, memory, state != 0 ? ON_X : OFF_X, state != 0 ? ON_Y : OFF_Y, SRCPAINT);
  SelectObject(memory, old);
  DeleteDC(memory);
  FRAME_LEAVE();
}

/* One side of the diamond: lines of two pixels from the middle to the edge, from the top down and from the bottom up. */
static void draw_diamond_side(uint16_t dc, int16_t x, int16_t step, int16_t top, int16_t bottom)
{
  for (; bottom >= top; x += step, top++, bottom--) {
    fill_box(dc, x, top, 2, 1);
    fill_box(dc, x, bottom, 2, 1);
  }
}
/* draw_diamond_marker: draw a small raised diamond.
 * Tag: 5:0x34fc FUN_1020_34fc, FAR CDECL (dc, place: near pointer to a rectangle, brush: for the inside); no result. */
DECOMP(5, 0x34fc, draw_diamond_marker, FAR_CDECL)
void draw_diamond_marker(uint16_t hdc, uint16_t rect, uint16_t brush)
{
  enum { FRAME = 18 };
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *place = &NEAR_AT(RectUA, rect);
  int16_t top = place->top, bottom = place->bottom, middle = (int16_t)((int16_t)(place->right - place->left) / 2 + place->left);
  uint16_t old = SelectObject(hdc, g_brush_btnhighlight);
  draw_diamond_side(hdc, middle - 1, -1, top + 1, bottom - 2);
  SelectObject(hdc, g_brush_btnshadow);
  fill_box(hdc, middle, top, 1, 1);
  fill_box(hdc, middle, bottom - 1, 1, 1);
  draw_diamond_side(hdc, middle, 1, top + 1, bottom - 2);
  SelectObject(hdc, brush);
  int16_t x = middle, width = 1;
  for (int16_t upper = (int16_t)(top + 4), lower = (int16_t)(bottom - 5); lower >= upper; upper++, lower--, x--, width += 2) {
    fill_box(hdc, x, upper, width, 1);
    fill_box(hdc, x, lower, width, 1);
  }
  SelectObject(hdc, old);
  FRAME_LEAVE();
}

/* The places in the panel that can be clicked. */
enum {
  ZONE_NONE = 0, ZONE_MINERAL = 1 /* three */, ZONE_SCALE = 5 /* the ruler under the minerals */, ZONE_ENVIRONMENT = 6 /* three */, ZONE_CYCLE = 9,
  ZONE_OWNER = 10, ZONE_FLEET = 11, ZONE_POPULATION = 12, ZONE_STARBASE = 13, ZONE_MINEFIELD = 14
};
static bool within(int16_t value, int16_t from, int16_t length) { return value >= from && value < (int16_t)(from + length); }

/* record_at: room for the planet in the frame. */
static uint16_t planet_zone(const RectUA *client, int16_t top, int16_t x, int16_t y, int16_t record_at)
{
  enum { STARBASE_WIDTH = 24 };
  if (g_selected_planet == NOTHING || CALL16(planet_record_io, g_selected_planet, bp_near(record_at)) == 0) return ZONE_NONE;
  const struct Planet *planet = FAR_AT(struct Planet, bp_far(record_at));
  int16_t line = (int16_t)g_text_line_height, bar = bar_height(top, client->bottom), bars = (int16_t)(top + 2 * line);
  if (y < bars) {
    if (y <= top) return ZONE_NONE;
    if (x >= (int16_t)(client->right - STARBASE_WIDTH)) return (planet->flags & PLANET_FLAG_HAS_STARBASE) != 0 ? ZONE_STARBASE : ZONE_NONE;
    bool on_name = planet->owner != g_current_player && planet->owner != NOTHING && x > idiv16((int16_t)(client->right * 3), 5) && y >= (int16_t)(bars - line);
    return on_name ? ZONE_OWNER : ZONE_POPULATION;
  }
  if (y < (int16_t)(bars + 3 * bar)) return (uint16_t)(ZONE_ENVIRONMENT + idiv16((int16_t)(y - bars), bar));
  bars = (int16_t)(bars + (line >> 1) + 3 * bar + 1);
  if (y < (int16_t)(bars + 3 * bar)) return (uint16_t)(ZONE_MINERAL + idiv16((int16_t)(y - bars), bar));
  return ZONE_SCALE;
}
static bool shows_minefield(void) { return map_object_kind(map_object(g_selected_map_object)->owner_kind_bits) == MAPOBJ_KIND_MINEFIELD; }

static uint16_t zone_at(const RectUA *client, int16_t x, int16_t y, int16_t record_at)
{
  int16_t top = (int16_t)(client->top + 2 * g_text_line_height);
  uint16_t kind = g_selection_mode;
  if (kind == NEAREST_WAYPOINTS) kind = (g_selection_allowed_mask & NEAREST_PLANETS) != 0 ? NEAREST_PLANETS : g_selection_allowed_mask & NEAREST_FLEETS;
  bool on_button = y > 4 && y < (int16_t)(top - 5) && x < (int16_t)(client->right - 4) && x > (int16_t)(client->right - top);
  if (on_button && several_things_at_place() != 0) return ZONE_CYCLE;
  bool object = kind == NEAREST_MAP_OBJECTS;
  if (kind != NEAREST_FLEETS && !(object && map_object_kind(map_object(g_selected_map_object)->owner_kind_bits) != MAPOBJ_KIND_WORMHOLE))
    return planet_zone(client, (int16_t)(top - 4), x, y, record_at);
  if (within(x, client->left + 25, 32) && within(y, top + 71, 32)) return ZONE_OWNER;
  bool on_picture = within(x, client->left + 9, 64) && within(y, top + 9, 64);
  if (object) return on_picture && shows_minefield() ? ZONE_MINEFIELD : ZONE_NONE;
  return on_picture || (x >= (int16_t)(client->left + 92) && within(y, top + 4, (int16_t)(g_text_line_height + 3))) ? ZONE_FLEET : ZONE_NONE;
}
/* hit_test_info_zone: what is under a point of the panel.
 * Tag: 5:0x2840 FUN_1020_2840, FAR CDECL (window, x, y); AX = ZONE_*. A wormhole is searched like a planet. */
DECOMP(5, 0x2840, hit_test_info_zone, FAR_CDECL)
uint16_t hit_test_info_zone(uint16_t hwnd, int16_t x, int16_t y)
{
  enum { FRAME = 68, CLIENT_AT = -10, PLANET_AT = -66 };
  FRAME_ENTER_REGS(FRAME, 2);
  GetClientRect(hwnd, bp_far(CLIENT_AT));
  uint16_t zone = zone_at(&BP_LOCAL(RectUA, CLIENT_AT), x, y, PLANET_AT);
  FRAME_LEAVE();
  return zone;
}

enum { LONGEST_VALUE = 547, LONGEST_VALUE_LENGTH = 5 /* "999mR", the room at the right of the bars */ };

/* The room for the names at the left of the bars: the short names are taken when the long ones need more than a quarter of the width. */
static int16_t names_width(uint16_t dc, int16_t width, bool *narrow)
{
  enum { TEMPERATURE = 1, SHORT_LENGTH = 4 };
  uint16_t name = g_environment_names[TEMPERATURE];
  int16_t room = (int16_t)(text_width(dc, name, (uint16_t)strlen(LINN(name))) + 6);
  *narrow = (int16_t)(room * 4) > width;
  return *narrow ? (int16_t)(text_width(dc, name, SHORT_LENGTH) + 6) : room;
}

/* invalidate_info_areas: repaint the population and the minerals of the planet, which have changed.
 * Tag: 5:0x0324 FUN_1020_0324, FAR CDECL (); no result. */
DECOMP(5, 0x0324, invalidate_info_areas, FAR_CDECL)
void invalidate_info_areas(void)
{
  enum { FRAME = 22, MINERALS_AT = -14, POPULATION_AT = -22, LONGEST_POPULATION = 548, LONGEST_LENGTH = 21 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t window = g_hwnd_info_panel;
  RectUA *minerals = &BP_LOCAL(RectUA, MINERALS_AT), *population = &BP_LOCAL(RectUA, POPULATION_AT);
  GetClientRect(window, bp_far(MINERALS_AT));
  uint16_t dc = GetDC(window);
  uint16_t old_font = SelectObject(dc, g_font_arial_8pt);
  minerals->right -= (int16_t)(text_width(dc, game_text(LONGEST_VALUE), LONGEST_VALUE_LENGTH) + 6);
  use_bold(dc);
  int16_t width = (int16_t)(text_width(dc, game_text(LONGEST_POPULATION), LONGEST_LENGTH) + 6);
  bool narrow;
  minerals->left += names_width(dc, minerals->right, &narrow);
  SelectObject(dc, old_font);
  ReleaseDC(window, dc);
  minerals->top += title_height();
  population->top = (int16_t)(minerals->top + 2);
  population->bottom = (int16_t)(population->top + g_text_line_height);
  population->right = minerals->right;
  population->left = (int16_t)(population->right - width);
  InvalidateRect(window, bp_far(POPULATION_AT), 1);
  int16_t bar = bar_height(minerals->top, minerals->bottom);
  minerals->top += (int16_t)(3 * bar + ((int16_t)(5 * g_text_line_height) >> 1) + 1);
  minerals->bottom = (int16_t)(minerals->top + 3 * bar);
  InvalidateRect(window, bp_far(MINERALS_AT), 0);
  FRAME_LEAVE();
}

/* Can the player let the selected minefield explode: his own standard field, when his race is made for it. */
static bool can_detonate(void)
{
  const struct MapObject *object = map_object(g_selected_map_object);
  uint8_t bits = object->owner_kind_bits;
  return map_object_kind(bits) == MAPOBJ_KIND_MINEFIELD && object->mine_type == MINE_STANDARD && map_object_owner(bits) == g_current_player &&
         primary_trait(map_object_owner(bits)) == PRIMARY_TRAIT_SPACE_DEMOLITION;
}
/* update_info_header: make the title of the panel, and show the check box "Detonate Mine Field Next Year" when it applies.
 * Tag: 5:0x329a FUN_1020_329a, FAR CDECL (window); no result. */
DECOMP(5, 0x329a, update_info_header, FAR_CDECL)
void update_info_header(uint16_t hwnd)
{
  enum { FRAME = 16, CLIENT_AT = -12, DS_PLANET_SUMMARY = 1260, DS_FLEET_SUMMARY = 1269, DS_OBJECT_SUMMARY = 1278, BUTTON_LEFT = 80 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t kinds = g_selection_mode == NEAREST_WAYPOINTS ? g_selection_allowed_mask : g_selection_mode;
  uint16_t title = DS_DEEP_SPACE, summary = 0;
  bool object = false;
  if ((kinds & NEAREST_PLANETS) != 0) {
    if (g_selected_planet != NOTHING) {
      title = CALL16(table_string_text, g_selected_planet);
      summary = DS_PLANET_SUMMARY;
    }
  } else if ((kinds & NEAREST_FLEETS) != 0) {
    if (g_selected_fleet != NOTHING) {
      title = CALL16(fleet_description, fleet_number(g_selected_fleet)->id);
      summary = DS_FLEET_SUMMARY;
    }
  } else if ((kinds & NEAREST_MAP_OBJECTS) != 0 && g_selected_map_object != NOTHING) {
    object = true;
    title = CALL16(map_object_description, map_object(g_selected_map_object)->id_kind);
    summary = DS_OBJECT_SUMMARY;
  }
  if (summary != 0) strcat(LINN(title), LINN(summary));
  strcpy(LINN(DS_INFO_TITLE), LINN(title));
  InvalidateRect(hwnd, 0, 1);
  bool shown = object && can_detonate();
  if (shown) SendMessage(g_hwnd_order_button, BM_SETCHECK, map_object(g_selected_map_object)->detonating != 0, 0);
  GetClientRect(hwnd, bp_far(CLIENT_AT));
  const RectUA *client = &BP_LOCAL(RectUA, CLIENT_AT);
  SetWindowPos(g_hwnd_order_button, 0, BUTTON_LEFT, (int16_t)(client->bottom - 2 * g_text_line_height), (int16_t)(client->right - BUTTON_LEFT - 8),
               (int16_t)(g_text_line_height + 4), SWP_NOZORDER | (shown ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
  FRAME_LEAVE();
}

/* What the robots of a fleet mine in a year (percent of the concentration) when it mines this planet for that player, else 0. */
static int32_t mining_rate(uint32_t fleet_at, const struct Planet *planet, uint16_t owner)
{
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  if (fleet->planet_id != planet->id || fleet->owner != owner || (fleet->flags & FLEET_FLAG_EMPTY) != 0) return 0;
  if ((FLEET_WAYPOINT(fleet->waypoints, 0)->flags & WAYPOINT_TASK_MASK) != WAYPOINT_TASK_REMOTE_MINING) return 0;
  return (int32_t)CALL(fleet_mining_rate, ARG32(fleet_at));
}
/* A mineral gets rarer as it is mined. mined: how much was taken, in units of the concentration. */
static void use_up_mineral(struct Planet *planet, uint16_t mineral, int32_t mined)
{
  enum { WHOLE_POINT = 256, KT_OF_A_POINT = 12500 };
  uint8_t *concentration = &planet->mineral_concentration_maybe[mineral], *fraction = &planet->mineral_fraction_maybe[mineral];
  while (mined > 0 && *concentration > 1) {
    int32_t left = *fraction == 0 ? WHOLE_POINT : *fraction;
    int32_t speed = *concentration > 100 ? 100 : *concentration < 5 ? 10 : *concentration < 25 ? 25 : *concentration;
    int32_t rest = mul32(left, KT_OF_A_POINT) / WHOLE_POINT / speed;
    if (rest > mined) {
      rest = mul32(rest - mined, WHOLE_POINT) / (KT_OF_A_POINT / speed);
      if (rest < 1) rest = 1;
      if (rest >= left) rest = left - 1;
      *fraction = (uint8_t)rest;
      if (rest == 0) --*concentration;
      return;
    }
    --*concentration;
    *fraction = 0;
    mined -= rest;
  }
}

/* planet_mineral_output: how much of each mineral is mined on a planet in a year.
 * Tag: 5:0x3a72 FUN_1020_3a72, FAR CDECL (planet: far pointer, out: near pointer to three dwords, rate: of the robots of a fleet, or -1 = the mines of the
 * planet, mine: not 0 = also bring it up); no result. The minerals of an Alternate Reality planet are mined by its fleets too. Without an owner or
 * colonists the mines give -1. */
DECOMP(5, 0x3a72, planet_mineral_output, FAR_CDECL)
void planet_mineral_output(uint16_t off, uint16_t seg, uint16_t out, uint32_t d, uint16_t flag)
{
  enum { FRAME = 36, FLEET_OUTPUT_AT = -24, LEAST_OF_A_HOME_WORLD = 30, NORMAL_OUTPUT = 10, UI_A_RANDOM_ROUNDING = 2, FLEET_MARK = 32 };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Planet *planet = FAR_REC(struct Planet, seg, off);
  uint32_ua *output = &NEAR_AT(uint32_ua, out);
  bool by_fleet = d != UINT32_MAX;
  bool alternate_reality = planet->owner != NOTHING && primary_trait(planet->owner) == PRIMARY_TRAIT_ALTERNATE_REALITY;
  int32_t rate = (int32_t)d, factor = NORMAL_OUTPUT;
  if (!by_fleet) {
    if (planet->owner == NOTHING || planet->surface_cargo[MINERALS] == 0) {
      for (uint16_t n = 0; n < MINERALS; n++) output[n] = UINT32_MAX;
      FRAME_LEAVE();
      return;
    }
    rate = CALLS(planet_mines_at_work, off, seg);
    if (!alternate_reality) factor = CALLS(race_attribute, DS_PLAYERS + planet->owner * sizeof(struct Player), RACE_ATTR_MINE_OUTPUT);
  }
  for (uint16_t n = 0; n < MINERALS; n++) {
    int32_t concentration = planet->mineral_concentration_maybe[n];
    if (concentration < LEAST_OF_A_HOME_WORLD && (planet->flags & PLANET_FLAG_HOME_WORLD) != 0 && (!by_fleet || alternate_reality))
      concentration = LEAST_OF_A_HOME_WORLD;
    int32_t mined = mul32(concentration, rate), amount = by_fleet ? mined : mul32(factor, mined) / NORMAL_OUTPUT;
    int32_t rest = amount % 100;
    amount /= 100;
    if (rest != 0 && (g_ui_flags_a_maybe & UI_A_RANDOM_ROUNDING) != 0 && CALLS(random_below, 100) < rest) amount++;
    output[n] = (uint32_t)amount;
    if (flag == 0) continue;
    planet->surface_cargo[n] += (uint32_t)amount;
    use_up_mineral(planet, n, mined / 100);
  }
  if (alternate_reality && !by_fleet) {
    for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
      uint32_t fleet_at = fleet_table_entry((uint16_t)n);
      if (fleet_at == 0) break;
      struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
      if ((int16_t)fleet->waypoint_count > 1) continue;
      int32_t robots = mining_rate(fleet_at, planet, planet->owner);
      if (robots <= 0) continue;
      CALL(planet_mineral_output, off, seg, bp_near(FLEET_OUTPUT_AT), ARG32(robots), flag);
      for (uint16_t k = 0; k < MINERALS; k++) output[k] += FAR_AT(uint32_ua, bp_far(FLEET_OUTPUT_AT))[k];
      if (flag != 0) fleet->flags &= (uint8_t)~FLEET_MARK;
    }
  }
  FRAME_LEAVE();
}
/* Adds what the fleets of the player mine on a planet. planet_at, output_at: the planet and room for three dwords in the frame. */
static void add_remote_mining(int16_t planet_at, int16_t output_at, uint32_ua *sum)
{
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    uint32_t fleet_at = fleet_table_entry((uint16_t)n);
    if (fleet_at == 0) break;
    int32_t robots = mining_rate(fleet_at, FAR_AT(struct Planet, bp_far(planet_at)), g_current_player);
    if (robots <= 0) continue;
    CALL(planet_mineral_output, ARG32(bp_far(planet_at)), bp_near(output_at), ARG32(robots), 0);
    for (uint16_t k = 0; k < MINERALS; k++) sum[k] += FAR_AT(uint32_ua, bp_far(output_at))[k];
  }
}

/* Selects a place that has been put together in the frame and, when the thing is the player's own, shows the thing in the panes. */
static void select_thing(int16_t place_at, bool own, uint16_t kind, uint16_t id)
{
  CALL(select_place, bp_near(place_at), 2);
  if (!own) return;
  CALL(show_selection_marks, 0, 0);
  CALL(select_object, kind, id);
  CALL(show_selection_marks, 0, 1);
}

/* The frame of popup_things_at_place: the entries of the menu, and the place that is selected. */
enum { THINGS_AT = -438, THINGS_MOST = 100, NEW_PLACE_AT = -38 };
static uint32_ua *thing_entry(uint16_t n) { return &BP_LOCAL(uint32_ua, (int16_t)(THINGS_AT + 4 * n)); }

/* Lists the planet, the fleets and the map objects at the selected place, with lines between them. checked becomes the entry of the selected one and
 * last_fleet the last fleet that was looked at. */
static uint16_t list_things(uint16_t *checked, uint32_t *last_fleet)
{
  uint16_t count = 0;
  if (g_selected_planet != NOTHING) {
    *thing_entry(0) = (uint32_t)(int32_t)(int16_t)g_selected_planet;
    *thing_entry(1) = UINT32_MAX;
    count = 2;
    if (g_selection_mode == NEAREST_PLANETS) *checked = 0;
  }
  for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
    *last_fleet = fleet_table_entry((uint16_t)n);
    if (*last_fleet == 0) break;
    const struct Fleet *fleet = FAR_AT(struct Fleet, *last_fleet);
    if (fleet->xy != g_selected_place_xy) continue;
    if (g_selection_mode == NEAREST_FLEETS && fleet_number(g_selected_fleet)->id == fleet->id) *checked = count;
    *thing_entry(count++) = (uint32_t)(int32_t)(int16_t)fleet->id | THING_IS_FLEET;
    if (count >= THINGS_MOST) break;
  }
  if (count == 2 && g_selected_planet != NOTHING) count = 1; /* no line below a single entry */
  bool line_drawn = count == 0;
  uint16_t end = objects_end();
  for (uint16_t at = g_map_objects; at < end; at = (uint16_t)(at + sizeof(struct MapObject))) {
    const struct MapObject *object = FAR_REC(struct MapObject, g_map_objects_segment_maybe, at);
    if (object->xy != g_selected_place_xy) continue;
    if (!line_drawn) *thing_entry(count++) = UINT32_MAX;
    line_drawn = true;
    if (g_selection_mode == NEAREST_MAP_OBJECTS && object_number(at) == g_selected_map_object) *checked = count;
    *thing_entry(count++) = object->id_kind | (uint32_t)THING_IS_MAP_OBJECT;
  }
  return count;
}
/* popup_things_at_place: a menu of all things at the selected place, to select one of them.
 * Tag: 5:0x3774 FUN_1020_3774, FAR CDECL (window, point: x, y); no result. */
DECOMP(5, 0x3774, popup_things_at_place, FAR_CDECL)
void popup_things_at_place(uint16_t hwnd, uint32_t pt)
{
  enum { FRAME = 442 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t fleet_at = 0; /* stays the last one of the list when the menu left no fleets */
  uint16_t checked = NOTHING, count = list_things(&checked, &fleet_at);
  int16_t choice = CALLS(popup_menu_choose, hwnd, ARG32(pt), count, bp_near(THINGS_AT), 0, checked, 1);
  if (choice >= 0) {
    struct NearestHit *place = &BP_LOCAL(struct NearestHit, NEW_PLACE_AT);
    *place = *selected_place();
    uint32_t entry = *thing_entry((uint16_t)choice);
    uint16_t id = (uint16_t)entry;
    bool own = false;
    if ((entry & THING_IS_FLEET) != 0) {
      place->first_kind = NEAREST_FLEETS;
      for (place->fleet = 0; (int16_t)place->fleet < (int16_t)g_fleet_count; place->fleet++) {
        fleet_at = fleet_table_entry(place->fleet);
        if (fleet_at == 0 || FAR_AT(struct Fleet, fleet_at)->id == id) break;
      }
      own = FAR_AT(struct Fleet, fleet_at)->owner == g_current_player;
    } else if ((entry & THING_IS_MAP_OBJECT) != 0) {
      place->first_kind = NEAREST_MAP_OBJECTS;
      uint16_t at = g_map_objects, end = objects_end();
      while (at < end && FAR_REC(struct MapObject, g_map_objects_segment_maybe, at)->id_kind != id) at = (uint16_t)(at + sizeof(struct MapObject));
      place->map_object = object_number(at);
      id = FAR_REC(struct MapObject, g_map_objects_segment_maybe, at)->id_kind;
    } else {
      place->first_kind = NEAREST_PLANETS;
      id = g_selected_planet;
      own = FAR_AT(struct Planet, CALL(planet_by_id, id))->owner == g_current_player;
    }
    select_thing(NEW_PLACE_AT, own, place->first_kind, id);
  }
  FRAME_LEAVE();
}

/* ---- info_on_click. Each function fills the descriptor for one zone; the frame of info_on_click holds what the called functions write. */
enum { CLICK_FRAME = 596 };

static void describe_mineral(uint16_t mineral)
{
  enum { PLANET_AT = -96, OUTPUT_AT = -28, FLEET_OUTPUT_AT = -40 };
  CALL(planet_record_io, g_selected_planet, bp_near(PLANET_AT));
  const struct Planet *planet = FAR_AT(struct Planet, bp_far(PLANET_AT));
  INFO_WORD(INFO_KIND) = INFO_KIND_PLANET_MINERAL;
  INFO_DWORD(INFO_ID) = mineral;
  INFO_DWORD(INFO_ARG_6) = INFO_DWORD(INFO_ARG_A) = INFO_DWORD(INFO_ARG_E) = INFO_DWORD(INFO_ARG_12) = UINT32_MAX;
  if (planet->info_level < SEES_ENVIRONMENT) return;
  INFO_DWORD(INFO_ARG_E) = planet->mineral_concentration_maybe[mineral];
  INFO_DWORD(INFO_ARG_6) = (planet->flags & PLANET_FLAG_HOME_WORLD) != 0;
  if (planet->info_level == SEES_ENVIRONMENT) return;
  INFO_DWORD(INFO_ARG_A) = planet->surface_cargo[mineral];
  CALL(planet_mineral_output, ARG32(bp_far(PLANET_AT)), bp_near(OUTPUT_AT), ARG32(UINT32_MAX), 0);
  INFO_DWORD(INFO_ARG_12) = FAR_AT(uint32_ua, bp_far(OUTPUT_AT))[mineral];
  if (planet->owner != NOTHING) return;
  uint32_ua mined[MINERALS] = {0, 0, 0};
  add_remote_mining(PLANET_AT, FLEET_OUTPUT_AT, mined);
  if ((int32_t)mined[mineral] > 0) INFO_DWORD(INFO_ARG_12) = mined[mineral];
}
/* A menu of scales for the bars of the minerals. */
static void choose_scale(uint32_t point)
{
  enum { SCALES = 9, LABELS_AT = -42, TEXTS_AT = -132, TEXT_SIZE = 10 };
  static const uint16_t scales[SCALES] = {100, 500, 1000, 2500, 5000, 7500, 10000, 20000, 30000};
  uint16_t checked = NOTHING;
  for (int16_t n = 0; n < SCALES; n++) {
    int16_t text_at = (int16_t)(TEXTS_AT + n * TEXT_SIZE);
    print_int(bp_far(text_at), g_fmt_ptr_word_maybe, scales[n]);
    BP_LOCAL(uint16_ua, LABELS_AT + 2 * n) = bp_near(text_at);
    if (scales[n] == g_info_zoom_choice) checked = (uint16_t)n;
  }
  int16_t choice = CALLS(popup_menu_choose, g_hwnd_info_panel, ARG32(point), SCALES, 0, bp_near(LABELS_AT), checked, 1);
  if (choice == -1 || scales[choice] == g_info_zoom_choice) return;
  g_info_zoom_choice = scales[choice];
  InvalidateRect(g_hwnd_info_panel, 0, 1);
  if ((g_view_flags & VIEW_MODE_MASK) == VIEW_SURFACE_MINERALS) InvalidateRect(g_hwnd_map, 0, 1);
}
static void describe_environment(uint16_t axis)
{
  enum { PLANET_AT = -78, LOWEST_AT = -12, HIGHEST_AT = -6, COST_AT = -22 };
  CALL(planet_record_io, g_selected_planet, bp_near(PLANET_AT));
  const struct Planet *planet = FAR_AT(struct Planet, bp_far(PLANET_AT));
  bool known = planet->info_level >= SEES_ENVIRONMENT;
  uint16_t value = known ? (uint16_t)(int8_t)planet->env_current[axis] : NOTHING, lowest = NOTHING, highest = NOTHING;
  INFO_WORD(INFO_KIND) = INFO_KIND_ENVIRONMENT;
  INFO_WORD(INFO_ID) = planet->id;
  INFO_WORD(INFO_ARG_4) = axis;
  INFO_WORD(INFO_ARG_6) = value;
  if (known && CALL16(terraform_limits, ARG32(bp_far(PLANET_AT)), bp_near(LOWEST_AT), bp_near(HIGHEST_AT), bp_near(COST_AT), 1) != 0) {
    lowest = BP_LOCAL(uint16_ua, LOWEST_AT + 2 * axis);
    highest = BP_LOCAL(uint16_ua, HIGHEST_AT + 2 * axis);
    if (lowest == NOTHING) lowest = value;
    if (highest == NOTHING) highest = value;
    if (lowest == highest) lowest = highest = NOTHING;
  }
  const struct Player *race = player_row(g_current_player);
  INFO_WORD(INFO_ARG_8) = lowest;
  INFO_WORD(INFO_ARG_A) = highest;
  INFO_WORD(INFO_ARG_C) = (uint16_t)race->env_center[axis];
  INFO_WORD(INFO_ARG_E) = (uint16_t)race->env_low[axis];
  INFO_WORD(INFO_ARG_10) = (uint16_t)race->env_high[axis];
}

/* The first fleet or map object at a place from number n on. Behind the last one the answer is the count or more. */
static int16_t fleet_at_place(uint32_t position, int16_t n)
{
  while (n < (int16_t)g_fleet_count && fleet_table_entry((uint16_t)n) != 0 && fleet_number((uint16_t)n)->xy != position) n++;
  return n;
}
static int16_t object_at_place(uint32_t position, int16_t n)
{
  while (n < (int16_t)g_map_object_count && map_object((uint16_t)n)->xy != position) n++;
  return n;
}
/* Moves a place to the next thing there: through the fleets, the map objects and then the planet. */
static void go_to_next_thing(struct NearestHit *place)
{
  enum { NEXT_FLEET, FIRST_FLEET, FIRST_OBJECT, NEXT_OBJECT } look_for = place->first_kind == NEAREST_MAP_OBJECTS ? NEXT_OBJECT : NEXT_FLEET;
  for (;;) {
    if (look_for == NEXT_FLEET || look_for == FIRST_FLEET) {
      bool next = look_for == NEXT_FLEET;
      int16_t n = fleet_at_place(place->position, next && place->first_kind == NEAREST_FLEETS ? (int16_t)(place->fleet + 1) : 0);
      bool found = next ? n < (int16_t)g_fleet_count : n != (int16_t)g_fleet_count || (place->kinds & NEAREST_MAP_OBJECTS) == 0;
      if (found) {
        place->fleet = (uint16_t)n;
        place->first_kind = NEAREST_FLEETS;
        return;
      }
      look_for = (place->kinds & NEAREST_MAP_OBJECTS) != 0 ? FIRST_OBJECT : FIRST_FLEET;
      if (look_for == FIRST_OBJECT || (place->kinds & NEAREST_PLANETS) == 0) continue;
    } else {
      int16_t n = object_at_place(place->position, look_for == NEXT_OBJECT ? (int16_t)(place->map_object + 1) : 0);
      if (n < (int16_t)g_map_object_count) {
        place->map_object = (uint16_t)n;
        place->first_kind = NEAREST_MAP_OBJECTS;
        return;
      }
      look_for = (place->kinds & NEAREST_FLEETS) != 0 ? FIRST_FLEET : (place->kinds & NEAREST_MAP_OBJECTS) != 0 ? FIRST_OBJECT : NEXT_FLEET;
      if ((place->kinds & NEAREST_PLANETS) == 0) continue;
    }
    place->first_kind = NEAREST_PLANETS;
    return;
  }
}
static void select_next_thing(void)
{
  enum { PLACE_AT = -26 };
  struct NearestHit *place = &BP_LOCAL(struct NearestHit, PLACE_AT);
  *place = *selected_place();
  place->waypoint = 0;
  go_to_next_thing(place);
  uint16_t id = place->planet;
  bool own = false;
  if (place->first_kind == NEAREST_FLEETS) {
    id = fleet_number(place->fleet)->id;
    own = fleet_number(place->fleet)->owner == g_current_player;
  } else if (place->first_kind == NEAREST_MAP_OBJECTS) {
    id = map_object(place->map_object)->id_kind;
  } else {
    uint32_t planet = CALL(planet_by_id, id);
    own = planet != 0 && FAR_AT(struct Planet, planet)->owner == g_current_player;
  }
  if (!own || g_selection_kind_maybe != KIND_FLEET) place->waypoint = g_selection_extra_maybe;
  select_thing(PLACE_AT, own, place->first_kind, id);
}
static void describe_owner(void)
{
  uint16_t player;
  if (g_selection_mode == NEAREST_PLANETS) player = FAR_AT(struct Planet, CALL(planet_by_id, g_selected_planet))->owner;
  else if (g_selection_mode == NEAREST_MAP_OBJECTS) player = map_object_owner(map_object(g_selected_map_object)->owner_kind_bits);
  else player = fleet_player(fleet_number(g_selected_fleet));
  INFO_WORD(INFO_ID) = player;
  INFO_WORD(INFO_KIND) = INFO_KIND_PLAYER;
}
/* Design n of a player, from the table of ship designs or of starbase designs. */
static uint32_t design_at(uint16_t table, uint16_t player, uint16_t n)
{
  uint32_t designs = NEAR_AT(uint32_ua, table + player * 4);
  return MK_FP(FP_SEG(designs), (uint16_t)(FP_OFF(designs) + n * sizeof(struct ShipDesign)));
}
static void describe_design(uint32_t design, uint16_t owner, uint16_t is_starbase)
{
  INFO_WORD(INFO_KIND) = INFO_KIND_DESIGN;
  INFO_DWORD(INFO_ID) = design;
  INFO_WORD(INFO_ARG_6) = is_starbase;
  INFO_WORD(INFO_ARG_8) = owner != g_current_player;
  INFO_WORD(INFO_ARG_A) = 0;
  INFO_WORD(INFO_ARG_C) = 1;
}
/* A menu of the designs in the fleet, when there are several. Answers false when none was chosen. */
static bool choose_design(uint32_t point)
{
  enum { DESIGNS = 16, SLOTS_AT = -50, LABELS_AT = -82, NAMES_AT = -594, NAME_SIZE = 32 };
  const struct Fleet *fleet = fleet_number(g_selected_fleet);
  uint16_ua *slots = FAR_AT(uint16_ua, bp_far(SLOTS_AT)); /* in the frame: without ships the first one is what the stack holds */
  int16_t count = 0, choice = 0;
  for (uint16_t slot = 0; slot < DESIGNS; slot++) {
    if (fleet_ships(fleet, slot) <= 0) continue;
    int16_t name_at = (int16_t)(NAMES_AT + count * NAME_SIZE);
    strcpy(LIN(bp_far(name_at)), LIN(design_at(DS_SHIP_DESIGNS, fleet->owner, slot) + offsetof(struct ShipDesign, name)));
    BP_LOCAL(uint16_ua, LABELS_AT + 2 * count) = bp_near(name_at);
    slots[count++] = slot;
  }
  if (count > 1) {
    choice = CALLS(popup_menu_choose, g_hwnd_info_panel, ARG32(point), count, 0, bp_near(LABELS_AT), NOTHING, 1);
    if (choice == -1) return false;
  }
  describe_design(design_at(DS_SHIP_DESIGNS, fleet->owner, slots[choice]), fleet->owner, 0);
  return true;
}
static void describe_fleet(void)
{
  INFO_WORD(INFO_KIND) = INFO_KIND_FLEET;
  INFO_DWORD(INFO_ID) = fleet_table_entry(g_selected_fleet);
  INFO_WORD(INFO_ARG_6) = fleet_number(g_selected_fleet)->version == FULL_REPORT;
}
static void describe_starbase(void)
{
  const struct Planet *planet = FAR_AT(struct Planet, CALL(planet_by_id, g_selected_planet));
  describe_design(design_at(DS_SB_DESIGNS, planet->owner, planet->starbase & PLANET_STARBASE_DESIGN_MASK), planet->owner, 1);
}
/* The part that lays the mines of the field. */
static void describe_mine_layer(void)
{
  enum { REQUEST_AT = -8, MINE_LAYERS = 256, DS_LAYER_OF_MINE = 1246 /* the item for each kind of mine */ };
  BP_LOCAL(uint8_t, REQUEST_AT + 2) = NEAR_AT(uint8_t, DS_LAYER_OF_MINE + map_object(g_selected_map_object)->mine_type);
  BP_LOCAL(uint16_ua, REQUEST_AT) = MINE_LAYERS;
  CALL(check_item_usable, bp_near(REQUEST_AT));
  INFO_WORD(INFO_KIND) = INFO_KIND_TECH_ITEM;
  INFO_DWORD(INFO_ID) = BP_LOCAL(uint32_ua, REQUEST_AT);
  INFO_DWORD(INFO_ARG_6) = BP_LOCAL(uint32_ua, REQUEST_AT + 4);
}
/* Answers whether the descriptor has something to show. */
static bool act_on_zone(uint16_t zone, uint32_t point, bool right_button)
{
  if (right_button && zone != ZONE_CYCLE && zone != ZONE_FLEET) return false;
  if (zone >= ZONE_MINERAL && zone < ZONE_MINERAL + MINERALS) {
    describe_mineral(zone - ZONE_MINERAL);
    return true;
  }
  if (zone >= ZONE_ENVIRONMENT && zone < ZONE_ENVIRONMENT + AXES) {
    describe_environment(zone - ZONE_ENVIRONMENT);
    return true;
  }
  switch (zone) {
  case ZONE_SCALE: choose_scale(point); return false;
  case ZONE_CYCLE:
    if (right_button) CALL(popup_things_at_place, g_hwnd_info_panel, ARG32(point));
    else select_next_thing();
    return false;
  case ZONE_OWNER: describe_owner(); return true;
  case ZONE_FLEET:
    if (right_button) return choose_design(point);
    describe_fleet();
    return true;
  case ZONE_POPULATION:
    INFO_WORD(INFO_KIND) = INFO_KIND_COLONISTS;
    INFO_WORD(INFO_ID) = g_selected_planet;
    return true;
  case ZONE_STARBASE: describe_starbase(); return true;
  case ZONE_MINEFIELD: describe_mine_layer(); return true;
  default: return false;
  }
}
/* info_on_click: a click into the panel: show more about what is there, or select the next thing at the place.
 * Tag: 5:0x2ab4 FUN_1020_2ab4, FAR CDECL (point: x, y, message, wParam: not used); no result. The right button gives menus: of the things at the place and
 * of the designs in the fleet. */
DECOMP(5, 0x2ab4, info_on_click, FAR_CDECL)
void info_on_click(uint32_t pt, uint16_t msg, uint16_t wparam)
{
  FRAME_ENTER_REGS(CLICK_FRAME, 2);
  (void)wparam;
  uint16_t zone = CALL16(hit_test_info_zone, g_hwnd_info_panel, ARG32(pt));
  if (act_on_zone(zone, pt, msg == WM_RBUTTONDOWN)) CALL(show_info_popup, g_hwnd_info_panel, ARG32(pt));
  FRAME_LEAVE();
}

/* ---- paint_info_panel. The functions work in its frame: the format string of a line, the rectangle of a gauge or of the text of the trader, and the
 * planet with what belongs to it. */
enum {
  PANEL_FRAME = 494, FORMAT_AT = -248, WAYPOINT_FORMAT_AT = -68, GAUGE_AT = -76, TRADER_TEXT_AT = -84,
  PLANET_AT = -168, MINED_AT = -108, FLEET_MINED_AT = -96, LOWEST_AT = -68, HIGHEST_AT = -62, COST_AT = -56, FIELD_NUMBER_AT = -34, FIELDS_AT = -38
};
enum { MARGIN = 6, TEXT_LEFT = 80, PICTURE_SIZE = 64, COMPACT = 8 /* g_ui_flags_c_maybe */, NO_LENGTH = 0 };
enum { WARP_FORMAT = 621, STOPPED = 622, UNKNOWN = 590, POSITION_FORMAT = 960 };

/* Text number n of the game, copied into the frame. */
static uint16_t format(uint16_t number)
{
  CALL(load_string_near, number, bp_near(FORMAT_AT));
  return bp_near(FORMAT_AT);
}
/* On a small screen the short text, else the long one, which has its number 88 before. */
static uint16_t short_or_long(uint16_t number) { return (g_ui_flags_c_maybe & COMPACT) != 0 ? number : number - 88; }
static uint16_t print_number(uint16_t format_at, uint16_t value) { return (uint16_t)print_int(ds_far(DS_TEXT_BUFFER), format_at, value); }
static uint16_t print_dword(uint16_t format_at, uint32_t value) { return (uint16_t)print_long(ds_far(DS_TEXT_BUFFER), format_at, value); }
static int16_t next_line(int16_t y) { return (int16_t)(y + g_text_line_height + 2); }
static int16_t next_paragraph(int16_t y) { return (int16_t)(y + (int16_t)(3 * g_text_line_height) / 2); }
/* Draws the text buffer and answers the place of the next line. */
static int16_t draw_buffer(uint16_t dc, int16_t x, int16_t y, uint16_t length)
{
  TextOut(dc, x, y, ds_far(DS_TEXT_BUFFER), (int16_t)length);
  return next_line(y);
}
static void draw_label(uint16_t dc, int16_t right, int16_t y, uint16_t text, uint16_t length) { CALL(draw_text_right, dc, right, y, text, length, 0); }
static void use_panel_text(uint16_t dc)
{
  SetTextColor(dc, g_color_btntext);
  SetBkColor(dc, g_color_btnface);
  use_bold(dc);
}

/* The frame around the picture; in its corner hangs a smaller one for the emblem of the owner. */
static uint16_t start_picture_frame(uint16_t dc, int16_t x, int16_t y)
{
  uint16_t old = SelectObject(dc, g_brush_btnshadow);
  fill_box(dc, x, y, 70, 2);
  fill_box(dc, x, y + 2, 2, 68);
  return old;
}
static uint16_t finish_frame_with_emblem(uint16_t dc, int16_t x, int16_t y)
{
  fill_box(dc, x + 16, y + 68, 2, 38);
  uint16_t shadow = SelectObject(dc, g_brush_btnhighlight);
  fill_box(dc, x + 2, y + 68, 15, 1);
  fill_box(dc, x + 1, y + 69, 15, 1);
  fill_box(dc, x + 52, y + 68, 18, 2);
  fill_box(dc, x + 68, y + 2, 2, 66);
  fill_box(dc, x + 69, y + 1, 1, 1);
  fill_box(dc, x + 17, y + 104, 37, 2);
  fill_box(dc, x + 16, y + 105, 1, 1);
  fill_box(dc, x + 52, y + 70, 2, 34);
  PatBlt(dc, x + 2, y + 2, 66, 66, BLACKNESS);
  PatBlt(dc, x + 18, y + 68, 34, 36, BLACKNESS);
  return shadow;
}
static void finish_frame(uint16_t dc, int16_t x, int16_t y)
{
  SelectObject(dc, g_brush_btnhighlight);
  fill_box(dc, x + 2, y + 68, 68, 1);
  fill_box(dc, x + 1, y + 69, 69, 1);
  fill_box(dc, x + 68, y + 2, 2, 66);
  fill_box(dc, x + 69, y + 1, 1, 1);
  PatBlt(dc, x + 2, y + 2, 66, 66, BLACKNESS);
}
static void draw_emblem(uint16_t dc, int16_t x, int16_t y, uint16_t player)
{
  enum { SIZE = 32, IN_A_ROW = 8, LAST_ROW = 96, EMBLEM_SHIFT = 3 };
  uint16_t emblem = player_row(player)->record_flags >> EMBLEM_SHIFT;
  CALL(draw_bitmap, dc, x + 19, y + 71, SIZE, SIZE, g_player_icon_sprites, emblem % IN_A_ROW * SIZE, LAST_ROW - emblem / IN_A_ROW * SIZE, SIZE, SIZE,
       ARG32(SRCCOPY));
}

/* The fuel and the cargo of a fleet with their gauges, when there is room for them. */
static int16_t draw_gauges(uint16_t dc, const RectUA *place, int16_t x, int16_t y, uint32_t fleet_at)
{
  enum { FUEL = 537, CARGO = 67, GAUGE_FUEL = 4, GAUGE_CARGO = 5 };
  uint16_t fuel_length = CALL16(load_string_near, FUEL, bp_near(FORMAT_AT));
  int32_t width = (int32_t)GetTextExtent(dc, bp_far(FORMAT_AT), (int16_t)fuel_length);
  uint16_t cargo_length = load_value(CARGO);
  int32_t cargo_width = (int32_t)GetTextExtent(dc, ds_far(DS_TEXT_BUFFER), (int16_t)cargo_length);
  if (cargo_width > width) width = cargo_width;
  const RectUA *gauge = &BP_LOCAL(RectUA, GAUGE_AT);
  int16_t height = (int16_t)g_text_line_height;
  SetRect(bp_far(GAUGE_AT), (int16_t)(place->left + (int16_t)width + 90), y, place->right - 4, y + height);
  if (gauge->right <= gauge->left) return y;
  TextOut(dc, x, y, bp_far(FORMAT_AT), (int16_t)fuel_length);
  y = draw_buffer(dc, x, next_line(y), cargo_length);
  CALL(draw_cargo_gauge, dc, bp_near(GAUGE_AT), ARG32(fleet_at), GAUGE_FUEL);
  CALL(offset_rect, bp_near(GAUGE_AT), 0, height + 4);
  CALL(draw_cargo_gauge, dc, bp_near(GAUGE_AT), ARG32(fleet_at), GAUGE_CARGO);
  return y;
}
/* Where an own fleet goes, what it does there, how fast it is, and how many mines it can sweep. */
static void draw_fleet_orders(uint16_t dc, int16_t x, int16_t y, uint32_t fleet_at)
{
  enum { NEXT_WAYPOINT = 620, NO_WAYPOINT = 536, TASK_FORMAT = 619, FIRST_TASK = 99, USE_STARGATE = 899, STARGATE_WARP = 11, SWEEPS = 228, TARGET_KIND_SHIFT = 8, TARGET_KINDS = 15 };
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  const struct Waypoint *waypoint = FLEET_WAYPOINT(fleet->waypoints, (int16_t)fleet->waypoint_count > 1 ? 1 : 0);
  CALL(load_string_near, short_or_long(NEXT_WAYPOINT), bp_near(WAYPOINT_FORMAT_AT));
  uint16_t target = fleet->waypoint_count == 1 ? game_text(NO_WAYPOINT)
                    : CALL16(waypoint_target_text, waypoint->flags >> TARGET_KIND_SHIFT & TARGET_KINDS, waypoint->target_id, waypoint->x, waypoint->y);
  int16_t length = print_long(bp_far(FORMAT_AT), bp_near(WAYPOINT_FORMAT_AT), ds_far(target));
  TextOut(dc, x, y, bp_far(FORMAT_AT), length);
  uint16_t task_format = format(short_or_long(TASK_FORMAT));
  uint16_t task = game_text(FIRST_TASK + (waypoint->flags & WAYPOINT_TASK_MASK));
  y = draw_buffer(dc, x, next_line(y), print_dword(task_format, ds_far(task)));
  uint16_t warp = (waypoint->flags & WAYPOINT_WARP_MASK) >> WAYPOINT_WARP_SHIFT;
  uint16_t warp_length = (int16_t)fleet->waypoint_count <= 1 ? load_value(short_or_long(STOPPED))
                         : warp == STARGATE_WARP             ? load_value(USE_STARGATE)
                                                             : print_number(format(short_or_long(WARP_FORMAT)), warp);
  y = draw_buffer(dc, x, y, warp_length);
  uint32_t sweeps = CALL(fleet_beam_rating, ARG32(fleet_at));
  if ((int32_t)sweeps > 0) draw_buffer(dc, x, y, print_dword(game_text(SWEEPS), sweeps));
}
static void draw_fleet_panel(uint16_t dc, const RectUA *place)
{
  enum { SHIP_COUNT = 538, MASS = 623, CARGO_KNOWN = 4, DESIGNS = 16, ANY_PICTURE = 0xffff };
  if (g_selected_fleet == NOTHING) return;
  int16_t x = (int16_t)(place->left + MARGIN), y = (int16_t)(place->top + MARGIN);
  start_picture_frame(dc, x, y);
  SelectObject(dc, finish_frame_with_emblem(dc, x, y));
  uint32_t fleet_at = fleet_table_entry(g_selected_fleet);
  const struct Fleet *fleet = FAR_AT(struct Fleet, fleet_at);
  CALL(draw_fleet_picture, ARG32(fleet_at), dc, x + 2, y + 2, 0, ANY_PICTURE, 0, 0, ANY_PICTURE, 0);
  SelectPalette(dc, g_palette, 0);
  RealizePalette(dc);
  draw_emblem(dc, x, y, fleet_player(fleet));
  use_panel_text(dc);
  x += TEXT_LEFT;
  int32_t ships = 0;
  for (uint16_t n = 0; n < DESIGNS; n++) ships += fleet_ships(fleet, n);
  y = draw_buffer(dc, x, y, print_dword(format(SHIP_COUNT), (uint32_t)ships));
  uint32_t mass = *(const uint32_ua *)fleet->damage; /* an enemy fleet has its mass there */
  if (fleet->version == FULL_REPORT || fleet->version == CARGO_KNOWN) {
    mass = CALL(fleet_total_mass, ARG32(fleet_at));
    y = draw_gauges(dc, place, x, y, fleet_at);
  }
  y = draw_buffer(dc, x, y, print_dword(format(short_or_long(MASS)), mass));
  if (fleet->version == FULL_REPORT) {
    draw_fleet_orders(dc, x, y, fleet_at);
  } else if ((fleet->state_flags & FLEET_HEADING_KNOWN) != 0) {
    uint16_t warp = fleet->state_flags >> FLEET_WARP_SHIFT & FLEET_WARP_BITS;
    draw_buffer(dc, x, y, warp != 0 ? print_number(format(short_or_long(WARP_FORMAT)), warp) : load_value(short_or_long(STOPPED)));
  }
}

/* A mineral packet: its warp and target, when it is not salvage, and what it carries. */
static void draw_packet_text(uint16_t dc, int16_t x, int16_t y, const struct MapObject *packet)
{
  enum { TRAVELS = 891, DESTINATION = 893, NAME_FORMAT = 892, GERMANIUM = 2, PACKET_TARGET_MASK = 1023 };
  uint8_t warp_bits = (uint8_t)(packet->packet_target >> 8);
  use_panel_text(dc);
  if ((warp_bits & MAPOBJ_PACKET_WARP_MASK) != 0) {
    y = draw_buffer(dc, x, y, print_number(format(TRAVELS), MAPOBJ_PACKET_WARP(warp_bits)));
    format(DESTINATION);
    strcat(LIN(bp_far(FORMAT_AT)), LINN(CALL16(table_string_text, packet->packet_target & PACKET_TARGET_MASK)));
    TextOut(dc, x, y, bp_far(FORMAT_AT), (int16_t)strlen(LIN(bp_far(FORMAT_AT))));
  }
  y = next_paragraph(y);
  x += text_width(dc, g_cargo_names[GERMANIUM], (uint16_t)strlen(LINN(g_cargo_names[GERMANIUM])));
  for (uint16_t n = 0; n < MINERALS; n++) {
    draw_label(dc, x, y, DS_TEXT_BUFFER, print_dword(game_text(NAME_FORMAT), ds_far(g_cargo_names[n])));
    y = draw_buffer(dc, x, y, print_number(g_fmt_ptr_word_maybe, (uint16_t)packet->minerals[n]));
  }
}
/* A wormhole: where it is, where it leads to when the player has gone through it, and how stable it is. */
static void draw_wormhole_text(uint16_t dc, int16_t x, int16_t y, uint32_t wormhole_at)
{
  enum { LOCATION = 957, DESTINATION = 958, STABILITY = 959, ROCK_SOLID = 950 };
  const struct MapObject *wormhole = FAR_AT(struct MapObject, wormhole_at);
  use_panel_text(dc);
  uint16_t length = CALL16(load_string_near, LOCATION, bp_near(FORMAT_AT));
  x += (int16_t)(text_width(dc, bp_near(FORMAT_AT), length) + 34);
  int16_t label_right = (int16_t)(x - 4);
  draw_label(dc, label_right, y, bp_near(FORMAT_AT), length);
  uint16_t position = format(POSITION_FORMAT);
  draw_buffer(dc, x, y, print_two(position, wormhole->x, wormhole->y));
  y = next_paragraph(y);
  draw_label(dc, label_right, y, DS_TEXT_BUFFER, load_value(DESTINATION));
  uint32_t other_end = (wormhole->traversed_mask & player_bit()) != 0 ? CALL(map_object_by_id, wormhole->wormhole_partner) : 0;
  if (other_end != 0) length = print_two(position, FAR_AT(struct MapObject, other_end)->x, FAR_AT(struct MapObject, other_end)->y);
  else length = load_value(UNKNOWN);
  draw_buffer(dc, x, y, length);
  y = next_paragraph(y);
  draw_label(dc, label_right, y, DS_TEXT_BUFFER, load_value(STABILITY));
  uint16_t stability = CALL16(wormhole_instability, ARG32(wormhole_at));
  draw_buffer(dc, x, y, load_value(ROCK_SOLID + stability));
}
static void draw_trader_text(uint16_t dc, const RectUA *place, int16_t x, int16_t y, const struct MapObject *trader)
{
  enum { OFFER = 961, TRAVELS = 962, WARP_BITS = 15 };
  use_panel_text(dc);
  SetRect(bp_far(TRADER_TEXT_AT), x, y, place->right - 8, place->bottom - 8);
  if ((trader->trader_met_mask & player_bit()) == 0) {
    uint16_t offer = game_text(OFFER);
    y += DrawText(dc, ds_far(offer), (int16_t)strlen(LINN(offer)), bp_far(TRADER_TEXT_AT), DT_NOPREFIX | DT_WORDBREAK) + 8;
  }
  draw_buffer(dc, x, y, print_number(game_text(TRAVELS), trader->trader_motion & WARP_BITS));
}
/* How many mines a field loses in a year: more for each planet in it, for one that explodes, and less for a race of mine layers. */
static int32_t minefield_decay(const struct MapObject *field)
{
  enum { MOST = 50, DETONATING = 25, LEAST_MINES = 10 };
  int16_t per_planet = primary_trait(map_object_owner(field->owner_kind_bits)) == PRIMARY_TRAIT_SPACE_DEMOLITION ? 1 : 4;
  int32_t percent = (int16_t)(CALLS(count_planets_within, field->x, field->y, ARG32(field->mine_count)) * per_planet + 2);
  if (percent > MOST) percent = MOST;
  if (field->detonating != 0) percent += DETONATING;
  int32_t mines = mul32(field->mine_count, percent) / 100;
  if (mines < percent) mines = percent;
  return field->mine_type != MINE_SPEED_TRAP && mines < LEAST_MINES ? LEAST_MINES : mines;
}
static void draw_minefield_text(uint16_t dc, int16_t x, int16_t y, const struct MapObject *field)
{
  enum { LOCATION = 706, TYPE = 707, RADIUS = 708, DECAY = 709, NUMBER = 1311 };
  use_panel_text(dc);
  y = draw_buffer(dc, x, y, print_two(format(LOCATION), field->x, field->y));
  y = draw_buffer(dc, x, y, print_dword(format(TYPE), ds_far(g_mine_type_names[field->mine_type])));
  uint16_t radius_format = format(RADIUS), radius = (uint16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(fp80_from_i32(field->mine_count)));
  push32((uint32_t)field->mine_count);
  uint16_t length = print_number(radius_format, radius);
  drop_words(2);
  y = draw_buffer(dc, x, y, length);
  uint32_t decay = (uint32_t)minefield_decay(field);
  y = draw_buffer(dc, x, y, print_dword(format(DECAY), decay));
  if (map_object_owner(field->owner_kind_bits) != g_current_player) return;
  own_object_index_and_count(field->id_kind, bp_near(FIELD_NUMBER_AT), bp_near(FIELDS_AT));
  draw_buffer(dc, x, y, print_two(format(NUMBER), BP_LOCAL(uint16_ua, FIELD_NUMBER_AT), BP_LOCAL(uint16_ua, FIELDS_AT)));
}
static void draw_object_panel(uint16_t dc, const RectUA *place)
{
  enum { PICTURE_PACKET = 4, PICTURE_SALVAGE = 3, PICTURE_WORMHOLE = 5, PICTURE_TRADER = 6 };
  if (g_selected_map_object == NOTHING) return;
  uint32_t object_at = MK_FP(g_map_objects_segment_maybe, (uint16_t)(g_map_objects + g_selected_map_object * sizeof(struct MapObject)));
  const struct MapObject *object = FAR_AT(struct MapObject, object_at);
  uint8_t kind = map_object_kind(object->owner_kind_bits);
  int16_t x = (int16_t)(place->left + MARGIN), y = (int16_t)(place->top + MARGIN), text_x = (int16_t)(x + TEXT_LEFT);
  uint16_t old_brush = start_picture_frame(dc, x, y);
  uint16_t picture = object->mine_type;
  if (kind == MAPOBJ_KIND_PACKET) picture = (object->packet_target >> 8 & MAPOBJ_PACKET_WARP_MASK) != 0 ? PICTURE_PACKET : PICTURE_SALVAGE;
  else if (kind != MAPOBJ_KIND_MINEFIELD) picture = kind == MAPOBJ_KIND_TRADER ? PICTURE_TRADER : PICTURE_WORMHOLE;
  SelectPalette(dc, g_palette, 0);
  RealizePalette(dc);
  if (kind != MAPOBJ_KIND_WORMHOLE && kind != MAPOBJ_KIND_TRADER) {
    finish_frame_with_emblem(dc, x, y);
    draw_emblem(dc, x, y, map_object_owner(object->owner_kind_bits));
  } else {
    finish_frame(dc, x, y);
  }
  SelectObject(dc, old_brush);
  CALL(draw_bitmap, dc, x + 2, y + 2, PICTURE_SIZE, PICTURE_SIZE, g_map_object_pictures, picture * PICTURE_SIZE, 0, PICTURE_SIZE, PICTURE_SIZE,
       ARG32(SRCCOPY));
  switch (kind) {
  case MAPOBJ_KIND_PACKET: draw_packet_text(dc, text_x, y, object); break;
  case MAPOBJ_KIND_WORMHOLE: draw_wormhole_text(dc, text_x, y, object_at); break;
  case MAPOBJ_KIND_TRADER: draw_trader_text(dc, place, text_x, y, object); break;
  case MAPOBJ_KIND_MINEFIELD: draw_minefield_text(dc, text_x, y, object); break;
  default: break;
  }
}

/* The part of the panel with the bars of a planet: the names are at the left of it, the values at the right. */
struct Bars {
  uint16_t dc;
  bool narrow;                /* short texts */
  int16_t left, right, height /* of one bar */;
  const struct Planet *planet;
};
/* The text of a planet is told apart by the room there is. */
static uint16_t fitting(const struct Bars *bars, uint16_t narrow_text, uint16_t wide_text) { return bars->narrow ? narrow_text : wide_text; }
static bool sees_environment(const struct Bars *bars) { return bars->planet->info_level >= SEES_ENVIRONMENT; }
static int16_t along(int16_t value, int16_t width) { return MulDiv(value, width, 100); }

static void draw_starbase_mark(const struct Bars *bars, int16_t right, int16_t y)
{
  enum { WIDTH = 13, HEIGHT = 16, FROM_RIGHT = 22, PICTURE_Y = 12 };
  uint16_t dc = bars->dc, memory = CreateCompatibleDC(dc), old = SelectObject(memory, g_bitmap_msg_icons);
  uint32_t text_color = SetTextColor(dc, BLACK), back_color = SetBkColor(dc, WHITE);
  BitBlt(dc, right - FROM_RIGHT, y + 2, WIDTH, HEIGHT, memory, 0, PICTURE_Y, SRCAND);
  SetTextColor(dc, YELLOW);
  SetBkColor(dc, BLACK);
  BitBlt(dc, right - FROM_RIGHT, y + 2, WIDTH, HEIGHT, memory, 0, PICTURE_Y, SRCPAINT);
  SetTextColor(dc, text_color);
  SetBkColor(dc, back_color);
  SelectObject(memory, old);
  DeleteDC(memory);
}
/* The value of the planet for the race, and in brackets what terraforming can make of it. */
static void draw_value(const struct Bars *bars, int16_t y)
{
  enum { SHORT_VALUE = 542, LONG_VALUE = 543, DS_BEST_FORMAT = 1226, GOOD = 10 };
  uint16_t dc = bars->dc, length = load_value(fitting(bars, SHORT_VALUE, LONG_VALUE));
  int16_t x = (int16_t)(bars->left + text_width(dc, DS_TEXT_BUFFER, length));
  SetTextColor(dc, g_color_btntext);
  draw_buffer(dc, bars->left, y, length);
  int16_t value = CALLS(planet_value, ARG32(bp_far(PLANET_AT)), g_current_player);
  length = print_number(g_fmt_percent, (uint16_t)value);
  SetTextColor(dc, value < 0 ? RED : GREEN);
  draw_buffer(dc, x, y, length);
  if (bars->narrow) return;
  x += text_width(dc, DS_TEXT_BUFFER, length);
  int16_t best = CALLS(planet_value_for_player, ARG32(bp_far(PLANET_AT)), g_current_player);
  if (best <= value) return;
  if (best > 0) SetTextColor(dc, best > GOOD ? GREEN : OLIVE);
  draw_buffer(dc, x, y, print_number(DS_BEST_FORMAT, (uint16_t)best));
}
/* The population, or for the planet of another player an estimate and his name. The words that draw_text_right and format_player_name take last are
 * pushed before the text is made. */
static void draw_population(const struct Bars *bars, int16_t y)
{
  enum { SHORT_POPULATION = 540, LONG_POPULATION = 541, UNINHABITED = 544, UNINHABITED_LENGTH = 11, ESTIMATE = 539, NO_ESTIMATE = 1249, PLUS_MINUS = 177,
         ESTIMATE_MASK = 4095 };
  uint16_t dc = bars->dc;
  const struct Planet *planet = bars->planet;
  SetTextColor(dc, g_color_btntext);
  if (planet->owner != NOTHING) format(fitting(bars, SHORT_POPULATION, LONG_POPULATION));
  if (planet->info_level == FULL_REPORT) {
    uint32_t people = planet->surface_cargo[MINERALS] * 100;
    uint16_t length = (uint16_t)strlen(LIN(bp_far(FORMAT_AT)));
    push16(0);
    length += CALL16(format_with_commas, bp_near(FORMAT_AT) + length, ARG32(people));
    CALL(draw_text_right, dc, bars->right, y, bp_near(FORMAT_AT), length);
    drop_words(1);
    return;
  }
  if (planet->owner == NOTHING) {
    draw_label(dc, bars->right, y, game_text(UNINHABITED), UNINHABITED_LENGTH);
    return;
  }
  if (sees_environment(bars)) {
    uint32_t hundreds = (uint32_t)(planet->population_estimate_maybe & ESTIMATE_MASK) * 4;
    copy_value(bp_far(FORMAT_AT));
    uint16_t length = (uint16_t)strlen(LINN(DS_TEXT_BUFFER)), rest_at = DS_TEXT_BUFFER + length;
    push16(0);
    if (hundreds > 0) {
      uint16_t estimate = game_text(ESTIMATE);
      push32(hundreds);
      length += (uint16_t)print_int(ds_far(rest_at), estimate, PLUS_MINUS);
      drop_words(2);
    } else {
      length += CALL16(load_string_near, NO_ESTIMATE, rest_at);
    }
    CALL(draw_text_right, dc, bars->right, y, DS_TEXT_BUFFER, length);
    drop_words(1);
  }
  SetTextColor(dc, RED);
  push32(0);
  uint16_t name = CALL16(format_player_name, planet->owner, 0, 1, 0, 0, 0);
  CALL(draw_text_right, dc, bars->right, y + g_text_line_height - 2, name);
  drop_words(2);
}
static void draw_report_age(const struct Bars *bars, int16_t y)
{
  enum { CURRENT = 440, REPORT_IS_CURRENT = 549, YEARS_OLD = 545, REPORT_IS_OLD = 546, DS_PLURAL_S = 1234, DS_OLD = 1236, OLD = 5 };
  uint16_t age = (uint16_t)(g_current_turn - bars->planet->turn), length;
  if (age == 0) {
    length = (uint16_t)_wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(game_text(fitting(bars, CURRENT, REPORT_IS_CURRENT))), MK_FP(rt_ss, rt_sp));
  } else {
    length = print_number(game_text(fitting(bars, YEARS_OLD, REPORT_IS_OLD)), age);
    if (!bars->narrow) {
      if ((int16_t)age > 1) strcat(LINN(DS_TEXT_BUFFER), LINN(DS_PLURAL_S));
      strcat(LINN(DS_TEXT_BUFFER), LINN(DS_OLD));
      length = (uint16_t)strlen(LINN(DS_TEXT_BUFFER));
    }
  }
  SetTextColor(bars->dc, (int16_t)age > OLD ? RED : BLACK);
  draw_buffer(bars->dc, bars->left, y, length);
}

/* The sunken black field with the bars; with lines between them for the environment. */
static uint16_t draw_field(const struct Bars *bars, int16_t y, int16_t height, bool lines)
{
  uint16_t dc = bars->dc, old = SelectObject(dc, g_brush_btnshadow);
  int16_t left = bars->left, width = (int16_t)(bars->right - left);
  fill_box(dc, left, y, width, 1);
  PatBlt(dc, left + 1, y + 1, width - 2, height - 1, BLACKNESS);
  fill_box(dc, left, y, 1, height);
  if (lines) {
    fill_box(dc, left + 2, y + bars->height, width - 4, 1);
    fill_box(dc, left + 2, y + 2 * bars->height, width - 4, 1);
  }
  SelectObject(dc, g_brush_btnhighlight);
  fill_box(dc, bars->right - 1, y + 1, 1, height);
  fill_box(dc, left, y + height, width, 1);
  return old;
}
/* The value of the planet on an axis as a diamond, a cross at the value it had at first, and a line as far as terraforming can move it. */
static void draw_axis_value(const struct Bars *bars, int16_t y, uint16_t axis, int16_t width, bool can_change)
{
  uint16_t dc = bars->dc;
  int16_t value = (int8_t)bars->planet->env_current[axis], left = (int16_t)(bars->left + 2);
  SelectObject(dc, g_environment_brushes[2 * axis + 1]);
  int16_t x = (int16_t)(along((int8_t)bars->planet->env_original[axis], width) + left), middle = (int16_t)(bars->height / 2 + y);
  int16_t arm = (int16_t)(bars->height / 4 - 1);
  if (arm < 2) arm = 2;
  fill_box(dc, x - arm, middle, 2 * arm + 1, 1);
  fill_box(dc, x, middle - arm, 1, 2 * arm + 1);
  int16_t top = (int16_t)(y + 3), bottom = (int16_t)(y + bars->height - 3), size = 1;
  for (x = (int16_t)(along(value, width) + left);; x--, bottom--, size += 2) {
    fill_box(dc, x, top, 1, 1);
    fill_box(dc, x + size - 1, top, 1, 1);
    if (++top > bottom) break;
    fill_box(dc, x, bottom, 1, 1);
    fill_box(dc, x + size - 1, bottom, 1, 1);
  }
  if (!can_change) return;
  int16_t lowest = BP_LOCAL(int16_ua, LOWEST_AT + 2 * axis), highest = BP_LOCAL(int16_ua, HIGHEST_AT + 2 * axis);
  if (lowest == -1 || lowest > value) lowest = value;
  if (highest == -1 || highest < value) highest = value;
  x = (int16_t)(along(lowest, width) + left);
  int16_t end = (int16_t)(along(highest, width) + left);
  fill_box(dc, x, top - 1, end - x + 1, 1);
}
/* A bar for each axis of the environment, with the range the race can live in. */
static void draw_environment(const struct Bars *bars, int16_t y)
{
  uint16_t dc = bars->dc;
  int16_t width = (int16_t)(bars->right - bars->left - 4), text_y = (int16_t)((int16_t)(bars->height - g_text_line_height) >> 1);
  SetTextColor(dc, g_color_btntext);
  SetBkMode(dc, TRANSPARENT);
  bool can_change = CALL16(terraform_limits, ARG32(bp_far(PLANET_AT)), bp_near(LOWEST_AT), bp_near(HIGHEST_AT), bp_near(COST_AT), 1) != 0;
  for (uint16_t axis = 0; axis < AXES; axis++, y += bars->height) {
    const struct Player *race = player_row(g_current_player);
    int16_t low = race->env_low[axis], high = race->env_high[axis];
    draw_label(dc, bars->left - 2, y + text_y, bars->narrow ? g_environment_short_names[axis] : g_environment_names[axis], NO_LENGTH);
    if (sees_environment(bars)) {
      uint16_t text = CALL16(environment_text, axis, (int8_t)bars->planet->env_current[axis]);
      uint16_t length = (uint16_t)strlen(LINN(text));
      use_plain(dc);
      TextOut(dc, bars->right + 2, y + text_y, ds_far(text), (int16_t)length);
    }
    use_bold(dc);
    SelectObject(dc, g_environment_brushes[2 * axis]);
    int16_t x = along(low, width), size = along((int16_t)(high - low), width);
    fill_box(dc, x + bars->left + 2, y + 2, size, bars->height - 3);
    if (sees_environment(bars)) draw_axis_value(bars, y, axis, width, can_change);
  }
}

/* The ruler of the mineral bars: as many numbers as there is room for, at round distances. */
static void draw_ruler(const struct Bars *bars, int16_t y)
{
  static const struct { int16_t below, round_to, step; } steps[] = {{500, 50, 10}, {1000, 50, 50}, {2500, 100, 100}, {7500, 250, 250}, {15000, 500, 500}, {0, 1000, 1000}};
  uint16_t dc = bars->dc;
  SelectObject(dc, g_font_arial_7pt);
  int16_t scale = (int16_t)g_info_zoom_choice, inner = (int16_t)(bars->right - bars->left - 3);
  int16_t number_width = text_width(dc, DS_TEXT_BUFFER, print_number(g_fmt_int, g_info_zoom_choice));
  int16_t least = idiv16(scale, idiv16(inner, (int16_t)((number_width >> 1) + number_width)));
  uint16_t n = 0;
  while (steps[n].below != 0 && scale >= steps[n].below) n++;
  int16_t step = (int16_t)(idiv16((int16_t)(least + steps[n].round_to - 1), steps[n].round_to) * steps[n].step);
  int16_t marks = idiv16(scale, step), text_y = (int16_t)(y + 3 * bars->height + 4);
  SetTextColor(dc, g_color_btntext);
  for (int16_t mark = 0; mark <= marks; mark++) {
    int16_t x = (int16_t)(idiv32(mul32(inner * step, mark), scale) + bars->left);
    fill_box(dc, x, y + 2, 1, 3 * bars->height - 1);
    CALL(draw_text_centred, dc, x, text_y, DS_TEXT_BUFFER, print_number(g_fmt_int, (uint16_t)(mark * step)));
  }
  draw_label(dc, bars->left - 4, text_y, DS_KILOTONS, 2);
}
/* A bar for an amount of minerals. mark: with a + behind it when it does not fit. */
static void draw_mineral_bar(const struct Bars *bars, int16_t y, int32_t amount, uint16_t brush, int16_t text_y, bool mark)
{
  enum { DS_PLUS = 1244 };
  int32_t scale = (int16_t)g_info_zoom_choice, inner = (int16_t)(bars->right - bars->left - 3);
  int16_t length = (int16_t)idiv32(mul32(amount > scale ? scale : amount, inner), scale);
  SetRect(bp_far(GAUGE_AT), bars->left + 1, y + 4, length + bars->left + 1, y + bars->height - 1);
  if (length != 0) FillRect(bars->dc, bp_far(GAUGE_AT), brush);
  if (mark && amount > scale) {
    SetTextColor(bars->dc, g_color_btntext);
    TextOut(bars->dc, bars->right, text_y, ds_far(DS_PLUS), 1);
  }
}
/* For each mineral a bar of what is on the surface, with next year's output behind it, and a diamond at the concentration. */
static void draw_minerals(const struct Bars *bars, int16_t y)
{
  enum { SHORT_LENGTH = 4, MOST_CONCENTRATION = 100, DIAMOND = 8 };
  uint16_t dc = bars->dc;
  int16_t text_y = (int16_t)(((int16_t)(bars->height - g_text_line_height) >> 1) + 2), inner = (int16_t)(bars->right - bars->left - 3);
  use_bold(dc);
  for (uint16_t n = 0; n < MINERALS; n++, y += bars->height) {
    uint16_t name = g_cargo_names[n];
    SetTextColor(dc, g_cargo_colors[n]);
    draw_label(dc, bars->left - 2, y + text_y, name, bars->narrow ? SHORT_LENGTH : (uint16_t)strlen(LINN(name)));
    uint32_t stock = bars->planet->surface_cargo[n], next_year = stock + FAR_AT(uint32_ua, bp_far(MINED_AT))[n];
    draw_mineral_bar(bars, y, (int32_t)next_year, g_bar_brushes[2 * n + 1], y + text_y, true);
    draw_mineral_bar(bars, y, (int32_t)stock, g_bar_brushes[2 * n], y + text_y, false);
    if (!sees_environment(bars)) continue;
    for (uint16_t shade = 0; shade < 2; shade++) {
      SelectObject(dc, g_bar_brushes[2 * n + shade]);
      int16_t concentration = bars->planet->mineral_concentration_maybe[n], top = (int16_t)(y + 4), bottom = (int16_t)(y + bars->height - 2), width = 1;
      if (concentration > MOST_CONCENTRATION) concentration = MOST_CONCENTRATION;
      for (int16_t x = (int16_t)(along(concentration, inner - DIAMOND) + bars->left + shade + 1);; x--, bottom--, width += 2) {
        fill_box(dc, x, top, width, 1);
        if (++top > bottom) break;
        fill_box(dc, x, bottom, width, 1);
      }
    }
  }
}
/* What is mined on the planet in a year: by its mines, or on a planet without an owner by the fleets of the player. */
static void find_output(const struct Planet *planet)
{
  uint32_ua *mined = FAR_AT(uint32_ua, bp_far(MINED_AT));
  if (planet->owner == g_current_player) {
    CALL(planet_mineral_output, ARG32(bp_far(PLANET_AT)), bp_near(MINED_AT), ARG32(UINT32_MAX), 0);
    return;
  }
  mined[0] = mined[1] = mined[2] = 0;
  if (planet->owner == NOTHING) add_remote_mining(PLANET_AT, FLEET_MINED_AT, mined);
}
/* Answers false when there is no planet or nothing is known of it. */
static bool draw_planet_panel(uint16_t dc, const RectUA *place)
{
  if (g_selected_planet == NOTHING || CALL16(planet_record_io, g_selected_planet, bp_near(PLANET_AT)) == 0) return false;
  const struct Planet *planet = FAR_AT(struct Planet, bp_far(PLANET_AT));
  struct Player *race = player_row(g_current_player);
  const struct Player saved = *race;
  /* A Claim Adjuster sees his own planets and those of his friends with the eyes of the race that lives there. */
  if (primary_trait(g_current_player) == PRIMARY_TRAIT_CLAIM_ADJUSTER && planet->owner != NOTHING &&
      (planet->owner == g_current_player || race->relations[planet->owner] == 1)) {
    const struct Player *owner = player_row(planet->owner);
    for (uint16_t axis = 0; axis < AXES; axis++) {
      race->env_center[axis] = owner->env_center[axis];
      race->env_low[axis] = owner->env_low[axis];
      race->env_high[axis] = owner->env_high[axis];
    }
  }
  struct Bars bars = {.dc = dc, .planet = planet};
  use_plain(dc);
  int16_t values_width = (int16_t)(text_width(dc, game_text(LONGEST_VALUE), LONGEST_VALUE_LENGTH) + 6), line = (int16_t)g_text_line_height;
  use_bold(dc);
  bars.left = (int16_t)(names_width(dc, place->right, &bars.narrow) + place->left);
  bars.right = (int16_t)(place->right - values_width);
  bars.height = bar_height(place->top, place->bottom);
  int16_t y = (int16_t)(place->top + 2), bars_height = (int16_t)(3 * bars.height);
  if ((planet->flags & PLANET_FLAG_HAS_STARBASE) != 0) draw_starbase_mark(&bars, place->right, y);
  if (sees_environment(&bars)) draw_value(&bars, y);
  draw_population(&bars, y);
  y += line - 2;
  draw_report_age(&bars, y);
  y += line;
  uint16_t old_brush = draw_field(&bars, y, bars_height, true);
  draw_environment(&bars, y);
  y += (int16_t)(bars_height + (line >> 1));
  draw_field(&bars, y, (int16_t)(bars_height + 2), false);
  draw_ruler(&bars, y);
  find_output(planet);
  draw_minerals(&bars, y);
  SetBkMode(dc, OPAQUE);
  SelectObject(dc, old_brush);
  *race = saved;
  return true;
}
/* The picture for a planet of which nothing is known. */
static void draw_unknown_planet(uint16_t dc, uint16_t memory, const RectUA *place)
{
  uint16_t old = SelectObject(memory, g_bitmap_info_panel_maybe);
  SetTextColor(dc, BLACK);
  int16_t x = (int16_t)(((int16_t)(place->right - place->left - PICTURE_SIZE) >> 1) + place->left);
  int16_t y = (int16_t)(((int16_t)(place->bottom - place->top - PICTURE_SIZE) >> 1) + place->top);
  BitBlt(dc, x, y, PICTURE_SIZE, PICTURE_SIZE, memory, 0, 0, SRCCOPY);
  SelectObject(memory, old);
}

/* paint_info_panel: draw what is known of the selected planet, fleet or map object.
 * Tag: 5:0x04e8 FUN_1020_04e8, FAR CDECL (dc, place: near pointer to the rectangle of the panel); no result. */
DECOMP(5, 0x04e8, paint_info_panel, FAR_CDECL)
void paint_info_panel(uint16_t hdc, uint16_t rect)
{
  FRAME_ENTER_REGS(PANEL_FRAME, 2);
  const RectUA *place = &NEAR_AT(RectUA, rect);
  uint16_t memory = CreateCompatibleDC(hdc);
  uint32_t old_back_color = SetBkColor(hdc, g_color_btnface), old_text_color = SetTextColor(hdc, YELLOW);
  int16_t old_mode = (int16_t)SetBkMode(hdc, OPAQUE);
  uint16_t kind = g_selection_mode, kinds = g_selection_allowed_mask;
  if (kind == NEAREST_WAYPOINTS)
    kind = (kinds & NEAREST_PLANETS) != 0 ? NEAREST_PLANETS : (kinds & NEAREST_FLEETS) != 0 ? NEAREST_FLEETS : kinds & NEAREST_MAP_OBJECTS;
  if (kind == NEAREST_FLEETS) draw_fleet_panel(hdc, place);
  else if (kind == NEAREST_MAP_OBJECTS) draw_object_panel(hdc, place);
  else if (kind != 0 && !draw_planet_panel(hdc, place) && g_selected_planet != NOTHING) draw_unknown_planet(hdc, memory, place);
  SetBkMode(hdc, old_mode);
  SetTextColor(hdc, old_text_color);
  SetBkColor(hdc, old_back_color);
  DeleteDC(memory);
  FRAME_LEAVE();
}

/* ---- the window. The rectangles in the frame of MINEWNDPROC: */
enum { WINDOW_FRAME = 62, WINDOW_PAINT_AT = -62, CLIENT_AT = -30, TITLE_AT = -22 };

static void create_panel(uint16_t window)
{
  enum { DETONATE = 1196, FIRST_PLACE = 100, FIRST_WIDTH = 150 };
  uint16_t text = game_text(DETONATE);
  g_hwnd_order_button = CreateWindow(ds_far(g_button_class_name_ptr), ds_far(text), WS_CHILD | BS_AUTOCHECKBOX, FIRST_PLACE, FIRST_PLACE, FIRST_WIDTH,
                                     (int16_t)g_text_line_height, window, 0, g_app_instance, 0);
  SendMessage(g_hwnd_order_button, WM_SETFONT, g_font_arial_bold_8pt, 0);
  CALL(update_info_header, window);
}
static void paint_panel_window(uint16_t window)
{
  enum { BUTTON_WIDTH = 24 };
  RectUA *client = &BP_LOCAL(RectUA, CLIENT_AT), *title = &BP_LOCAL(RectUA, TITLE_AT);
  uint16_t dc = BeginPaint(window, bp_far(WINDOW_PAINT_AT));
  GetClientRect(window, bp_far(CLIENT_AT));
  SetRect(bp_far(TITLE_AT), 4, 4, client->right - 4, title_height());
  CALL(draw_edge, dc, bp_near(TITLE_AT), 0);
  uint32_t old_text_color = SetTextColor(dc, g_color_btntext), old_back_color = SetBkColor(dc, g_color_btnface);
  uint16_t room = (uint16_t)(title->right - title->left - BUTTON_WIDTH);
  int16_t length = (int16_t)strlen(LINN(DS_INFO_TITLE));
  while (length > 0 && (uint16_t)text_width(dc, DS_INFO_TITLE, (uint16_t)length) > room) length--;
  title->right -= 8;
  CALL(draw_text_in_rect, dc, bp_near(TITLE_AT), DS_INFO_TITLE, length);
  title->right += 8;
  SetTextColor(dc, old_text_color);
  SetBkColor(dc, old_back_color);
  SetRect(bp_far(TITLE_AT), (int16_t)(title->top - title->bottom + title->right + 2), title->top + 3, title->right - 4, title->bottom - 2);
  CALL(draw_cycle_button, dc, bp_near(TITLE_AT), several_things_at_place());
  client->top += title_height();
  CALL(paint_info_panel, dc, bp_near(CLIENT_AT));
  EndPaint(window, bp_far(WINDOW_PAINT_AT));
}
/* Shows that the thing under the mouse can be clicked. Answers false when there is none. */
static bool set_panel_cursor(uint16_t window)
{
  enum { POINT_AT = -6, WINDOW_AT = -14 };
  const PointUA *point = &BP_LOCAL(PointUA, POINT_AT);
  GetCursorPos(bp_far(POINT_AT));
  ScreenToClient(window, bp_far(POINT_AT));
  GetClientRect(window, bp_far(WINDOW_AT));
  if (PtInRect(bp_far(WINDOW_AT), BP_LOCAL(uint32_ua, POINT_AT)) == 0) return false;
  uint16_t zone = CALL16(hit_test_info_zone, window, point->x, point->y);
  if (zone == ZONE_NONE) return false;
  SetCursor(zone == ZONE_CYCLE ? g_cursor_hot_spot : g_cursor_info_panel);
  return true;
}
/* The check box "Detonate Mine Field Next Year". */
static void order_detonation(void)
{
  enum { ORDER_AT = -4 }; /* the id of the field and the state of the box */
  uint16_t checked = (uint16_t)SendMessage(g_hwnd_order_button, BM_GETCHECK, 0, 0);
  BP_LOCAL(uint16_ua, ORDER_AT) = map_object(g_selected_map_object)->id_kind;
  BP_LOCAL(uint16_ua, ORDER_AT + 2) = checked;
  CALL(log_order, LOG_DETONATE, 4, bp_near(ORDER_AT));
  map_object(g_selected_map_object)->detonating = (uint8_t)checked;
}

/* MINEWNDPROC: the window procedure of the information panel.
 * Tag: 5:0x0000 FUN_1020_0000, FAR PASCAL (window, message, wParam, lParam); DX:AX = the result. */
DECOMP(5, 0x0000, MINEWNDPROC, FAR_PASCAL)
uint32_t MINEWNDPROC(uint16_t hwnd, uint16_t msg, uint16_t wparam, uint32_t lparam)
{
  FRAME_ENTER_REGS(WINDOW_FRAME, 2);
  uint32_t result = 0;
  switch (msg) {
  case WM_CREATE: create_panel(hwnd); break;
  case WM_PAINT: paint_panel_window(hwnd); break;
  case WM_ERASEBKGND:
    GetClientRect(hwnd, bp_far(CLIENT_AT));
    FillRect(wparam, bp_far(CLIENT_AT), g_brush_btnface);
    result = 1;
    break;
  case WM_CTLCOLOR:
    SetBkColor(wparam, g_color_btnface);
    result = g_brush_btnface;
    break;
  case WM_SETCURSOR: result = set_panel_cursor(hwnd) ? 1 : DefWindowProc(hwnd, msg, wparam, lparam); break;
  case WM_COMMAND:
    if (lparam == g_hwnd_order_button) order_detonation(); /* high word 0: clicked */
    break;
  case WM_LBUTTONDOWN:
  case WM_LBUTTONDBLCLK:
  case WM_RBUTTONDOWN:
    if (g_hwnd_popup_capture_maybe == 0) CALL(info_on_click, ARG32(lparam), msg, wparam);
    break;
  default: result = DefWindowProc(hwnd, msg, wparam, lparam); break;
  }
  FRAME_LEAVE();
  return result;
}
