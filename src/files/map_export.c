/* Decompiled code segment 32, part of it: map, planet and fleet text files, map printing. The rest of the segment: ui/reports.c, ui/scores.c.
 * Oracle: the original machine code, diffed by tests/scenarios/ui/test_reports.c. */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/fp80.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/menu.h"
#include "runtime/user.h"
#include "src/info.h"
#include "src/pane.h"
#include "src/report.h"
#include "src/ui/reports_shared.h"

/* ---- the text files ------------------------------------------------------------------------------------------------------------------------------ */

/* The texts of a kind of file: near pointers for the formats and the titles of the message at the end, numbers of texts of the game for the rest. */
struct TextFile { uint16_t name_format, detailed_name_format, captions, written_text, done_title, failed_title; };
static const struct TextFile universe_file = {.name_format = 6143, .written_text = 1223, .done_title = 6177, .failed_title = 6184};
static const struct TextFile planet_file = {6198, 6191, 1229, 1225, 6233, 6240};
static const struct TextFile fleet_file = {6254, 6247, 1232, 1227, 6263, 6270};
enum { NEW_TEXT_FILE = 4114 /* OF_CREATE and OF_READWRITE, the others may read it */, NEW_LINE_LENGTH = 2 };
enum { DS_NEW_LINE = 6140, DS_UNIVERSE_CAPTIONS = 6150, DS_UNIVERSE_LINE = 6163, DS_DEFENSE_FORMAT = 6205, DS_GUESS_FORMAT = 6221 };
enum { DS_PERCENT = 6226, DS_NO_GATE = 6228, DS_POINT = 6261 };

/* The bit of g_report_flags that asks for more columns, and for the number of the player in the name of the file. */
static bool with_details(void) { return (g_report_flags & REPORT_DETAILED_FILES) != 0; }
static bool game_is_shown(void) { return g_game_id != 0 && g_current_player != NO_PLAYER; }
static void write_text(uint32_t text, uint16_t length) { CALL(write_file, ARG32(text), length); }
static void end_line(void) { write_text(ds_far(DS_NEW_LINE), NEW_LINE_LENGTH); }

/* The line buffer in the frame of a function: a tab, and behind it the text of one column. */
static uint8_t *column_text(int16_t line_at) { return LINN(bp_near((int16_t)(line_at + 1))); }
static void write_line(int16_t line_at) { write_text(bp_far(line_at), text_length(bp_near(line_at))); }
static void write_far_column(int16_t line_at, uint32_t text)
{
  strcpy((void *)column_text(line_at), LIN(text));
  write_line(line_at);
}
static void write_column(int16_t line_at, uint16_t text) { write_far_column(line_at, ds_far(text)); }
static void write_number(int16_t line_at, uint16_t number) { write_column(line_at, CALL16(format_int, number, 0)); }
static void write_long(int16_t line_at, uint32_t number) { write_column(line_at, CALL16(format_long, ARG32(number), 0)); }
static void write_empty_column(int16_t line_at)
{
  *column_text(line_at) = 0;
  write_line(line_at);
}

/* The name of a file: that of the game with another ending. */
static void name_text_file(const struct TextFile *kind, int16_t name_at)
{
  bool detailed = with_details();
  if (detailed) push16((uint16_t)(g_current_player + 1));
  push32(ds_far(DS_GAME_FILE_NAME));
  _wsprintf(bp_far(name_at), ds_far(detailed ? kind->detailed_name_format : kind->name_format), MK_FP(rt_ss, rt_sp));
  drop_words(detailed ? 3 : 2);
}
/* The first line, from two or three texts in which a star stands for a tab. */
static void write_captions(const struct TextFile *kind, int16_t line_at)
{
  uint16_t parts = with_details() ? 3 : 2;
  for (uint16_t part = 0; part < parts; part++) {
    uint16_t length = CALL16(load_string_near, kind->captions + part, bp_near(line_at));
    for (uint8_t *letter = LINN(bp_near(line_at)); *letter != 0; letter++) {
      if (*letter == '*') *letter = '\t';
    }
    write_text(bp_far(line_at), length);
  }
  end_line();
}
/* What comes after an error of a file function. */
static void give_up_file(bool opened, uint16_t quiet, uint16_t catcher)
{
  if (opened) CALL(close_read_file);
  g_computer_turns_running = quiet;
  g_catch_buffer = catcher;
}
/* Tell the player whether the file `name` is written. */
static void tell_about_file(const struct TextFile *kind, bool written, uint32_t name)
{
  uint16_t text = game_text(written ? kind->written_text : kind->written_text + 1);
  push32(name);
  _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(text), MK_FP(rt_ss, rt_sp));
  drop_words(2);
  MessageBox(GetFocus(), ds_far(DS_TEXT_BUFFER), ds_far(written ? kind->done_title : kind->failed_title), written ? MB_ICONASTERISK : MB_ICONHAND);
}

static void write_universe_line(int16_t n)
{
  uint16_t name = CALL16(planet_name, (&g_planet_name_numbers)[n]);
  push32(ds_far(name));
  push32(NEAR_AT(uint32_ua, (uint16_t)(DS_PLANET_XY + n * (int16_t)sizeof(uint32_t))));
  push16((uint16_t)(n + 1));
  int16_t length = _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(DS_UNIVERSE_LINE), MK_FP(rt_ss, rt_sp));
  drop_words(5);
  write_text(ds_far(DS_TEXT_BUFFER), (uint16_t)length);
}

/* write_map_file: write the number, the place and the name of every planet to the file <game>.map.
 * Tag: 32:0x5954 FUN_10f8_5954, FAR CDECL (); no result.
 * Without a game it still says that it failed, and puts a word of its frame that it never set into g_catch_buffer. */
DECOMP(32, 0x5954, write_map_file, FAR_CDECL)
void write_map_file(void)
{
  enum { FRAME = 34, CATCH_AT = -34, CATCHER_AT = -12, CAPTIONS_LENGTH = 11 };
  FRAME_ENTER_DI(FRAME);
  uint16_t quiet = g_computer_turns_running;
  volatile bool opened = false;
  bool written = false;
  if (game_is_shown()) {
    BP_LOCAL(uint16_t, CATCHER_AT) = g_catch_buffer;
    g_catch_buffer = bp_near(CATCH_AT);
    if (CATCH_ERRORS(g_catch_buffer)) {
      give_up_file(opened, quiet, BP_LOCAL(uint16_t, CATCHER_AT));
    } else {
      g_computer_turns_running = 1; /* no messages from the file functions */
      push32(ds_far(DS_GAME_FILE_NAME));
      _wsprintf(ds_far(DS_TEXT_BUFFER), ds_far(universe_file.name_format), MK_FP(rt_ss, rt_sp));
      drop_words(2);
      CALL(open_file_to_read, DS_TEXT_BUFFER, NEW_TEXT_FILE);
      opened = true;
      write_text(ds_far(DS_UNIVERSE_CAPTIONS), CAPTIONS_LENGTH);
      for (int16_t n = 0; n < (int16_t)g_planet_count_in_game; n++) write_universe_line(n);
      CALL(close_read_file);
      written = true;
    }
  }
  tell_about_file(&universe_file, written, ds_far(DS_GAME_FILE_NAME));
  g_computer_turns_running = quiet;
  g_catch_buffer = BP_LOCAL(uint16_t, CATCHER_AT);
  FRAME_LEAVE();
}

/* The frame of write_planet_file. */
enum { PLANETS_FRAME = 578, PLANET_LINE_AT = -576, PLANET_FILE_AT = -320, PLANETS_CATCH_AT = -58, MINED_AT = -40, PLANETS_CATCHER_AT = -22, GATE_AT = -20,
       INNER_RANGE_AT = -12, LEAKS_AT = -4 };
/* How much is known about a planet (struct Planet.info_level): from these on its concentrations and people, and its minerals; ALL_KNOWN = everything. */
enum { PEOPLE_KNOWN = 3, MINERALS_KNOWN = 4 };

static void write_people(uint32_t at)
{
  enum { PEOPLE = 100 /* of a colonist unit */, ESTIMATE_UNIT = 400, ESTIMATE_MASK = 4095 };
  const struct Planet *it = planet(at);
  if (it->info_level == ALL_KNOWN) {
    write_long(PLANET_LINE_AT, it->surface_cargo[CARGO_COLONISTS] * PEOPLE);
  } else if (it->owner != OWNER_NONE && it->info_level >= PEOPLE_KNOWN) {
    write_long(PLANET_LINE_AT, (uint32_t)(it->population_estimate & ESTIMATE_MASK) * ESTIMATE_UNIT);
  } else {
    write_empty_column(PLANET_LINE_AT);
  }
}
static void write_owner(uint32_t at)
{
  const struct Planet *it = planet(at);
  if (it->owner == OWNER_NONE) write_empty_column(PLANET_LINE_AT);
  else write_column(PLANET_LINE_AT, CALL16(format_player_name, it->owner, 1, 0, 0, 0, 0));
  if (it->owner != OWNER_NONE && has_starbase(at)) write_far_column(PLANET_LINE_AT, design_name(starbase_design_at(it, it->owner)));
  else write_empty_column(PLANET_LINE_AT);
}
static void write_report_age(uint32_t at)
{
  enum { DECIMAL = 10 };
  CALL(crt_itoa, (uint16_t)(g_current_turn - planet(at)->turn), bp_near(PLANET_LINE_AT + 1), DECIMAL);
  write_line(PLANET_LINE_AT);
}
static void write_value(uint32_t at)
{
  if (planet(at)->info_level < PEOPLE_KNOWN) {
    write_empty_column(PLANET_LINE_AT);
    return;
  }
  uint16_t value = CALL16(planet_value, ARG32(at), g_current_player);
  print_int(bp_far(PLANET_LINE_AT + 1), g_fmt_percent, value);
  write_line(PLANET_LINE_AT);
}
static void write_production(uint32_t at)
{
  if (planet(at)->info_level != ALL_KNOWN) {
    write_empty_column(PLANET_LINE_AT);
    return;
  }
  CALL(fill_production_list, 0, 0, 0, ARG32(at));
  write_column(PLANET_LINE_AT, DS_TEXT_BUFFER);
}
/* The mines, the factories and the coverage of the defenses. Of a planet of another player only the detailed file has a guess at the last. */
static void write_installations(uint32_t at)
{
  enum { GUESS_SHIFT = 12, GUESS_STEP = 6, GUESS_BASE = 3, EMPTY_COLUMNS = 2 };
  const struct Planet *it = planet(at);
  if (it->info_level == ALL_KNOWN) {
    float coverage = defense_coverage(at, LEAKS_AT);
    int16_t percent = whole_percent(coverage);
    push16(percent_hundredths(coverage, percent));
    push16((uint16_t)percent);
    push32(factories(it));
    push32(mines(it));
    _wsprintf(bp_far(PLANET_LINE_AT + 1), ds_far(DS_DEFENSE_FORMAT), MK_FP(rt_ss, rt_sp));
    drop_words(6);
  } else {
    strcpy((void *)column_text(PLANET_LINE_AT), "\t\t");
    uint16_t guess = it->population_estimate >> GUESS_SHIFT;
    if (with_details() && guess != 0) print_int(bp_far(PLANET_LINE_AT + 1 + EMPTY_COLUMNS), DS_GUESS_FORMAT, (uint16_t)(guess * GUESS_STEP + GUESS_BASE));
  }
  write_line(PLANET_LINE_AT);
}
static void write_minerals(uint32_t at)
{
  const struct Planet *it = planet(at);
  for (uint16_t kind = 0; kind < CARGO_COLONISTS; kind++) {
    if (it->info_level >= MINERALS_KNOWN) write_long(PLANET_LINE_AT, it->surface_cargo[kind]);
    else write_empty_column(PLANET_LINE_AT);
  }
  for (uint16_t kind = 0; kind < CARGO_COLONISTS; kind++) {
    if (it->info_level >= MINERALS_KNOWN) {
      CALL(planet_mineral_output, ARG32(at), bp_near(MINED_AT), UINT16_MAX, UINT16_MAX, 0);
      write_long(PLANET_LINE_AT, (&BP_LOCAL(uint32_ua, MINED_AT))[kind]);
    } else {
      write_empty_column(PLANET_LINE_AT);
    }
  }
  for (uint16_t kind = 0; kind < CARGO_COLONISTS; kind++) {
    if (it->info_level >= PEOPLE_KNOWN) write_number(PLANET_LINE_AT, it->mineral_concentration[kind]);
    else write_empty_column(PLANET_LINE_AT);
  }
}
static void write_resources(uint32_t at)
{
  if (planet(at)->info_level == ALL_KNOWN) write_number(PLANET_LINE_AT, CALL16(planet_resources_per_year, ARG32(at), g_current_player));
  else write_empty_column(PLANET_LINE_AT);
}
/* The environment, now and before any terraforming, and the value it can get. */
static void write_environment(uint32_t at)
{
  enum { AXES = 3, COLUMNS = 7 };
  const struct Planet *it = planet(at);
  if (it->info_level < PEOPLE_KNOWN) {
    for (uint16_t n = 0; n < COLUMNS; n++) write_empty_column(PLANET_LINE_AT);
    return;
  }
  for (uint16_t axis = 0; axis < AXES; axis++) write_column(PLANET_LINE_AT, CALL16(environment_text, axis, (int8_t)it->env_current[axis]));
  for (uint16_t axis = 0; axis < AXES; axis++) write_column(PLANET_LINE_AT, CALL16(environment_text, axis, (int8_t)it->env_original[axis]));
  uint16_t value = CALL16(planet_value_for_player, ARG32(at), g_current_player);
  strcpy((void *)column_text(PLANET_LINE_AT), LINN(CALL16(format_int, value, 0)));
  strcat((void *)column_text(PLANET_LINE_AT), LINN(DS_PERCENT));
  write_line(PLANET_LINE_AT);
}
static void write_target(uint16_t word)
{
  uint16_t target = word & PLANET_ROUTE_TARGET_MASK;
  if (target == 0) write_empty_column(PLANET_LINE_AT);
  else write_column(PLANET_LINE_AT, CALL16(planet_name_text, target - 1));
}
/* The range and the greatest mass of the stargate of a starbase. In the record of a gate they stand where a hull has its fuel and its hold. */
static void write_stargate(uint32_t at)
{
  enum { GATES = 512 };
  int16_t gate = has_starbase(at) ? CALLS(planet_stargate, ARG32(at)) : -1;
  if (gate == -1) {
    write_text(ds_far(DS_NO_GATE), text_length(DS_NO_GATE));
    return;
  }
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, GATE_AT);
  query->part.category = GATES;
  query->part.item = (uint8_t)gate;
  CALL(check_item_usable, bp_near(GATE_AT));
  const struct HullRecord *record = FAR_AT(struct HullRecord, query->record);
  write_number(PLANET_LINE_AT, record->fuel);
  write_number(PLANET_LINE_AT, record->hold);
}
static void write_starbase_columns(uint32_t at)
{
  enum { WARP_MASK = 15, WARP_SHIFT = 10, SLOWEST_PACKET = 4, DAMAGE_SHIFT = 4 };
  const struct Planet *it = planet(at);
  write_number(PLANET_LINE_AT, CALL16(planet_capacity_percent, ARG32(at)));
  write_number(PLANET_LINE_AT, CALL16(planet_scanner_range, ARG32(at), bp_near(INNER_RANGE_AT)));
  write_number(PLANET_LINE_AT, BP_LOCAL(uint16_t, INNER_RANGE_AT));
  uint16_t driver = it->driver_target;
  write_target(driver);
  write_number(PLANET_LINE_AT, (driver & PLANET_ROUTE_TARGET_MASK) == 0 ? 0 : (uint16_t)((driver >> WARP_SHIFT & WARP_MASK) + SLOWEST_PACKET));
  write_target(it->route_target);
  write_stargate(at);
  write_number(PLANET_LINE_AT, has_starbase(at) ? it->starbase_low >> DAMAGE_SHIFT : 0);
}
static void write_planet_line(uint32_t at)
{
  strcpy(LINN(bp_near(PLANET_LINE_AT)), LINN(CALL16(planet_name, (&g_planet_name_numbers)[(int16_t)planet(at)->id])));
  write_line(PLANET_LINE_AT);
  BP_LOCAL(uint8_t, PLANET_LINE_AT) = '\t';
  write_owner(at);
  write_report_age(at);
  write_people(at);
  write_value(at);
  write_production(at);
  write_installations(at);
  write_minerals(at);
  write_resources(at);
  if (with_details()) {
    write_environment(at);
    if (planet(at)->info_level == ALL_KNOWN) write_starbase_columns(at);
  }
  end_line();
}

/* write_planet_file: write what the player knows about the planets to a text file with tabs between the columns: <game>.pla, or with more columns
 * <game>.p<player>.
 * Tag: 32:0x5ada FUN_10f8_5ada, FAR CDECL (); no result.
 * Without a game it still says that it failed, with a name from its frame that it never set, and puts such a word into g_catch_buffer. */
DECOMP(32, 0x5ada, write_planet_file, FAR_CDECL)
void write_planet_file(void)
{
  FRAME_ENTER_REGS(PLANETS_FRAME, 2);
  uint16_t quiet = g_computer_turns_running;
  volatile bool opened = false;
  bool written = false;
  if (game_is_shown()) {
    BP_LOCAL(uint16_t, PLANETS_CATCHER_AT) = g_catch_buffer;
    g_catch_buffer = bp_near(PLANETS_CATCH_AT);
    if (CATCH_ERRORS(g_catch_buffer)) {
      give_up_file(opened, quiet, BP_LOCAL(uint16_t, PLANETS_CATCHER_AT));
    } else {
      g_computer_turns_running = 1; /* no messages from the file functions */
      name_text_file(&planet_file, PLANET_FILE_AT);
      CALL(open_file_to_read, bp_near(PLANET_FILE_AT), NEW_TEXT_FILE);
      opened = true;
      write_captions(&planet_file, PLANET_LINE_AT);
      uint32_t first = planet_entry(0);
      uint16_t end = (uint16_t)(FP_OFF(first) + g_planet_count * sizeof(struct Planet));
      for (uint32_t at = first; FP_OFF(at) < end; at = further(at, sizeof(struct Planet))) write_planet_line(at);
      CALL(close_read_file);
      written = true;
    }
  }
  tell_about_file(&planet_file, written, bp_far(PLANET_FILE_AT));
  g_computer_turns_running = quiet;
  g_catch_buffer = BP_LOCAL(uint16_t, PLANETS_CATCHER_AT);
  FRAME_LEAVE();
}

/* The frame of write_fleet_file. */
enum { FLEETS_FRAME = 560, FLEET_LINE_AT = -556, FLEET_FILE_AT = -300, FLEETS_CATCH_AT = -44, FLEETS_CATCHER_AT = -20, EXTRA_VALUE_AT = -14 };

/* Where the fleet goes; of a fleet of another player the detailed file has the direction that a scanner saw. */
static void write_destination(uint32_t which)
{
  if (fleet(which)->version == ALL_KNOWN) {
    write_column(FLEET_LINE_AT, CALL16(fleet_destination_text, ARG32(which), 0));
  } else if (with_details() && fleet(which)->version < ALL_KNOWN && seen_warp(which) >= 0) {
    uint16_t direction = (uint16_t)fleet(which)->state_flags;
    strcpy((void *)column_text(FLEET_LINE_AT), LINN(CALL16(format_int, direction & UINT8_MAX, 0)));
    strcat((void *)column_text(FLEET_LINE_AT), LINN(DS_POINT));
    strcat((void *)column_text(FLEET_LINE_AT), LINN(CALL16(format_int, direction >> 8, 0)));
    write_line(FLEET_LINE_AT);
  } else {
    write_empty_column(FLEET_LINE_AT);
  }
}
static void write_battle_plan(uint32_t which)
{
  uint16_t owner = fleet(which)->id >> FLEET_OWNER_SHIFT & FLEET_OWNER_MASK;
  uint32_t plans = NEAR_AT(uint32_ua, DS_BATTLE_PLAN_PTRS + owner * sizeof(FARPTR));
  if (plans == 0) write_empty_column(FLEET_LINE_AT);
  else write_far_column(FLEET_LINE_AT, further(plans, (uint16_t)(fleet(which)->battle_plan * sizeof(struct BattlePlan) + offsetof(struct BattlePlan, name))));
}
static void write_travel(uint32_t which)
{
  bool travels = (int16_t)fleet(which)->waypoint_count > 1;
  strcpy((void *)column_text(FLEET_LINE_AT), travels ? LINN(CALL16(fleet_eta_text, 0, ARG32(which), 0)) : "0");
  write_line(FLEET_LINE_AT);
  int16_t warp = travels ? (int16_t)warp_of(waypoint(which, 1)) : fleet(which)->version < ALL_KNOWN ? seen_warp(which) : 0;
  write_number(FLEET_LINE_AT, warp < 0 ? 0 : (uint16_t)warp);
}
static void write_abilities(uint32_t which)
{
  write_long(FLEET_LINE_AT, CALL(fleet_total_mass, ARG32(which)));
  write_number(FLEET_LINE_AT, CALL16(fleet_cloak_percent, ARG32(which)));
  int16_t range = CALLS(fleet_scanner_ranges_slow, ARG32(which), bp_near(EXTRA_VALUE_AT), 0, 0);
  write_number(FLEET_LINE_AT, range == -1 ? 0 : (uint16_t)range);
  write_number(FLEET_LINE_AT, BP_LOCAL(uint16_t, EXTRA_VALUE_AT));
  if (fleet(which)->version == ALL_KNOWN) write_column(FLEET_LINE_AT, CALL16(fleet_task_text, ARG32(which), bp_near(EXTRA_VALUE_AT)));
  else write_empty_column(FLEET_LINE_AT);
  write_long(FLEET_LINE_AT, CALL(fleet_mining_rate, ARG32(which)));
  write_long(FLEET_LINE_AT, CALL(fleet_beam_rating, ARG32(which)));
  write_long(FLEET_LINE_AT, CALL(fleet_mine_laying_rate, ARG32(which), UINT16_MAX, UINT16_MAX));
  write_long(FLEET_LINE_AT, CALL(fleet_orbital_adjusters, ARG32(which)));
}
static void write_fleet_line(uint32_t which)
{
  /* With no current player the name of the owner is always a part of the text. */
  uint16_t player = g_current_player;
  g_current_player = NO_PLAYER;
  uint16_t name = CALL16(fleet_description, fleet(which)->id);
  g_current_player = player;
  write_text(ds_far(name), text_length(name));
  BP_LOCAL(uint8_t, FLEET_LINE_AT) = '\t';
  write_number(FLEET_LINE_AT, fleet(which)->x);
  write_number(FLEET_LINE_AT, fleet(which)->y);
  if (fleet(which)->planet_id == PLANET_NONE) write_empty_column(FLEET_LINE_AT);
  else write_column(FLEET_LINE_AT, CALL16(planet_name_text, fleet(which)->planet_id));
  write_destination(which);
  write_battle_plan(which);
  write_long(FLEET_LINE_AT, ship_count(which));
  for (uint16_t kind = 0; kind <= CARGO_COLONISTS; kind++) write_long(FLEET_LINE_AT, fleet(which)->cargo[kind]);
  write_long(FLEET_LINE_AT, fleet(which)->fuel);
  if (with_details()) {
    write_number(FLEET_LINE_AT, (uint16_t)(fleet(which)->owner + 1));
    write_travel(which);
    write_abilities(which);
    write_long(FLEET_LINE_AT, (uint32_t)ships_of_kind(which, UNARMED_HULL));
    for (int16_t kind = SCOUT_HULL; kind <= BOMBER_HULL; kind++) write_long(FLEET_LINE_AT, (uint32_t)ships_of_kind(which, kind));
  }
  end_line();
}

/* write_fleet_file: write what the player knows about the fleets to a text file with tabs between the columns: <game>.fle, or with more columns
 * <game>.f<player>.
 * Tag: 32:0x67a8 FUN_10f8_67a8, FAR CDECL (); no result.
 * Without a game it still says that it failed, with a name from its frame that it never set, and puts such a word into g_catch_buffer. The last five
 * columns of the detailed file, the ships of each kind, have no caption. */
DECOMP(32, 0x67a8, write_fleet_file, FAR_CDECL)
void write_fleet_file(void)
{
  FRAME_ENTER_REGS(FLEETS_FRAME, 2);
  uint16_t quiet = g_computer_turns_running;
  volatile bool opened = false;
  bool written = false;
  if (game_is_shown()) {
    BP_LOCAL(uint16_t, FLEETS_CATCHER_AT) = g_catch_buffer;
    g_catch_buffer = bp_near(FLEETS_CATCH_AT);
    if (CATCH_ERRORS(g_catch_buffer)) {
      give_up_file(opened, quiet, BP_LOCAL(uint16_t, FLEETS_CATCHER_AT));
    } else {
      g_computer_turns_running = 1; /* no messages from the file functions */
      name_text_file(&fleet_file, FLEET_FILE_AT);
      CALL(open_file_to_read, bp_near(FLEET_FILE_AT), NEW_TEXT_FILE);
      opened = true;
      write_captions(&fleet_file, FLEET_LINE_AT);
      for (int16_t n = 0; n < (int16_t)g_fleet_count; n++) {
        uint32_t which = *FAR_AT(uint32_ua, further(g_fleet_table, (uint16_t)(n * (int16_t)sizeof(FARPTR))));
        if (which == 0) break;
        write_fleet_line(which);
      }
      CALL(close_read_file);
      written = true;
    }
  }
  tell_about_file(&fleet_file, written, bp_far(FLEET_FILE_AT));
  g_computer_turns_running = quiet;
  g_catch_buffer = BP_LOCAL(uint16_t, FLEETS_CATCHER_AT);
  FRAME_LEAVE();
}

/* ---- the dialog before the map is printed ------------------------------------------------------------------------------------------------------- */

enum { MAP_FRAME = 10, MAP_BOX_AT = -10, MAP_DIRECTIONS = 2, ID_FIRST_PAGES = 268, DS_PRINT_MAP_PLACE = 6278, DIGIT_ROOM = 10 };
static uint8_t *typed(void) { return LINN(DS_TEXT_BUFFER); }

static void show_page_counts(uint16_t window)
{
  for (uint16_t n = 0; n < MAP_DIRECTIONS; n++) {
    uint16_t field = GetDlgItem(window, ID_FIRST_PAGES + n);
    SendMessage(field, EM_LIMITTEXT, 1, 0);
    SendMessage(field, WM_SETFONT, g_font_arial_bold_8pt, 0);
    typed()[0] = (uint8_t)(g_map_pages[n] + '0');
    typed()[1] = 0;
    SetWindowText(field, ds_far(DS_TEXT_BUFFER));
  }
}
/* Take a letter that is no digit from 1 to 9 away again. */
static void check_typed_letter(uint16_t field)
{
  GetWindowText(field, ds_far(DS_TEXT_BUFFER), DIGIT_ROOM);
  int8_t letter = (int8_t)typed()[0];
  if (letter == 0 || (letter > '0' && letter <= '9')) return;
  MessageBeep(0);
  SetWindowText(field, ds_far(DS_TEXT_BUFFER + 1));
}
static void take_page_counts(uint16_t window)
{
  enum { BAD_NUMBER_TEXT = 1304 };
  for (uint16_t n = 0; n < MAP_DIRECTIONS; n++) {
    uint16_t field = GetDlgItem(window, ID_FIRST_PAGES + n);
    GetWindowText(field, ds_far(DS_TEXT_BUFFER), DIGIT_ROOM);
    int8_t digit = (int8_t)typed()[0];
    if (digit == 0 || typed()[1] != 0 || digit <= '0' || digit > '9') {
      CALL(show_message, BAD_NUMBER_TEXT, MB_ICONHAND);
      SetFocus(field);
      return;
    }
    g_map_pages[n] = (uint16_t)(digit - '0');
  }
}
static uint16_t print_map_command(uint16_t window, uint16_t id, uint32_t lParam)
{
  enum { PRINT_MAP_TOPIC = 3132 };
  switch (id) {
    case IDOK: case ID_CLOSE:
      if (id == IDOK) take_page_counts(window);
      CALL(window_place, window, DS_PRINT_MAP_PLACE, 0);
      EndDialog(window, id == IDOK);
      return 1;
    case ID_HELP: WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, PRINT_MAP_TOPIC); return 1;
    case ID_FIRST_PAGES: case ID_FIRST_PAGES + 1:
      if (lParam >> 16 == EN_UPDATE) check_typed_letter((uint16_t)lParam);
      return 0;
    default: return 0;
  }
}

/* PRINTMAPDLG: the dialog that asks on how many pages the map is printed, in both directions (g_map_pages).
 * Tag: 32:0x7382 PRINTMAPDLG, FAR PASCAL (window, message, wParam, lParam); AX = the answer.
 * After the message about a bad number it closes with OK all the same, and the map is printed with the old number. */
DECOMP(32, 0x7382, PRINTMAPDLG, FAR_PASCAL)
uint16_t PRINTMAPDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  FRAME_ENTER_REGS(MAP_FRAME, 2);
  uint16_t answer = 1;
  switch (message) {
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(MAP_BOX_AT));
      FillRect(wParam, bp_far(MAP_BOX_AT), g_brush_btnface);
      break;
    case WM_CTLCOLOR:
      answer = 0;
      if (lParam >> 16 != CTLCOLOR_STATIC) break;
      SetBkColor(wParam, g_color_btnface);
      answer = g_brush_btnface;
      break;
    case WM_INITDIALOG:
      show_page_counts(window);
      CALL(window_place, window, DS_PRINT_MAP_PLACE, 1);
      break;
    case WM_COMMAND: answer = print_map_command(window, wParam, lParam); break;
    default: answer = 0;
  }
  FRAME_LEAVE();
  return answer;
}
