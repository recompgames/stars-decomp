/* What the files of code segment 15 share: game/new_game.c, ui/new_game_dialogs.c. Included by these files only. */
#ifndef STARS_GAME_NEW_GAME_SHARED_H
#define STARS_GAME_NEW_GAME_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/commdlg.h"
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/kernel.h"
#include "runtime/mem.h"
#include "runtime/menu.h"
#include "src/pane.h"

/* Functions that another file of the segment calls directly. */
uint32_t computer_race(uint16_t kind, uint16_t level);


/* Places in DGROUP. */
enum {
  DS_GAME_TITLE = 144, DS_FILE_NAME_FORMAT = 2532 /* "%s.xy" */, DS_CAPTION_RACE = 2542, DS_CAPTION_VICTORY = 2549, DS_NEW_GAME_PLACE = 2684,
  DS_RACE_NAMES = 5086, DS_CLOSING_BUTTONS = 5134, DS_PLANET_NAME_NUMBERS = 10728,
  DS_DECEASED = 2688, DS_FORMAT_FILE_NAME = 2700 /* " %s" */, DS_DIGIT = 2704 /* "9" */, DS_PERCENT = 2706, DS_PLURAL_ENDING = 2708,
  DS_CAPTION_GAME_NAME = 2710, DS_COMPUTER_LEVELS = 2674, DS_COMPUTER_KINDS = 2626, DS_LAST_DIRECTORY = 530
};
/* The settings of a game in the order of the definition file and of the advanced dialog. */
enum { SETTINGS = 6 };
static const uint8_t setting_flags[SETTINGS] = {GAME_MAXIMUM_MINERALS, GAME_SLOW_TECH, GAME_FAST_START, GAME_NO_RANDOM_EVENTS, GAME_COMPUTERS_ALLIED, GAME_PUBLIC_SCORES};
enum { UNIVERSE_ORIGIN = 1000 /* the least x and y */, RANDOM_NAMES = 24, SURFACE_KINDS = 3, ENVIRONMENT_AXES = 3, RADIATION = 2 };

static inline int16_t random_number(int16_t limit) { return CALLS(random_below, (uint16_t)limit); }
static inline uint16_t row_at(uint16_t player) { return (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)); }

/* How far a coordinate is outside of the limits. */
static inline int16_t outside(int16_t value, int16_t low, int16_t high)
{
  return value < low ? (int16_t)(low - value) : value > high ? (int16_t)(value - high) : 0;
}
static inline void copy_text(uint16_t to, uint32_t from) { strcpy(LINN(to), LIN(from)); }
static inline void copy_race(uint16_t player, uint32_t from) { memcpy(player_row(player), LIN(from), sizeof(struct Player)); }
static inline uint16_t race_name(uint16_t n) { return NEAR_AT(uint16_ua, DS_RACE_NAMES + 2 * n); }
static inline void append_text(uint16_t to, uint16_t from) { strcat(LINN(to), LINN(from)); }
static inline uint16_t plural_at(uint16_t race) { return (uint16_t)(race + offsetof(struct Player, plural_name)); }
static inline uint16_t name_at(uint16_t player) { return (uint16_t)(row_at(player) + offsetof(struct Player, name)); }

/* A person's race that spends too many points becomes the first standard race; a player without a name gets a random one. */
static inline void check_races(void)
{
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    struct Player *row = player_row(player);
    if ((row->status_flags & PLAYER_STATUS_COMPUTER) == 0 && CALLS(race_points, row_at(player)) < 0) copy_race(player, ds_far(DS_STANDARD_RACES));
    if (row->name[0] == 0) copy_text(name_at(player), ds_far(race_name((uint16_t)random_number(RANDOM_NAMES))));
  }
}
/* The first of `count` players with this name, `count` when there is none. */
static inline uint16_t player_with_name(uint16_t name, uint16_t count)
{
  uint16_t player = 0;
  while ((int16_t)player < (int16_t)count && strcmp(LINN(name_at(player)), LINN(name)) != 0) player++;
  return player;
}
/* The second player with a name gets the next one that nobody has; the wizard also sets the plural of it. */
static inline void make_names_different(bool with_plural)
{
  for (uint16_t player = 1; (int16_t)player < (int16_t)g_player_count; player++) {
    if (player_with_name(name_at(player), player) == player) continue;
    int16_t name = random_number(RANDOM_NAMES);
    while (player_with_name(race_name((uint16_t)name), g_player_count) != g_player_count)
      if (++name >= RANDOM_NAMES) name = 0;
    copy_text(name_at(player), ds_far(race_name((uint16_t)name)));
    if (!with_plural) continue;
    copy_text(plural_at(row_at(player)), ds_far(race_name((uint16_t)name)));
    append_text(plural_at(row_at(player)), DS_PLURAL_ENDING);
  }
}

enum { EMBLEMS = 32, NO_EMBLEM = -1, EMBLEM_SHIFT = 3, EMBLEM_MASK = 248 };
static inline bool emblem_is_taken(const int16_t *emblems, uint16_t player)
{
  for (uint16_t other = 0; (int16_t)other < (int16_t)g_player_count; other++)
    if (other != player && emblems[other] == emblems[player]) return true;
  return false;
}
/* No two players keep the same emblem: one of them, at random, gets another. The wizard gives every computer player a new one. */
static inline void make_emblems_different(bool renew_computers)
{
  int16_t emblems[MAX_PLAYERS];
  const int16_t players = (int16_t)g_player_count;
  for (uint16_t player = 0; player < players; player++) {
    const bool renew = renew_computers && (player_row(player)->status_flags & PLAYER_STATUS_COMPUTER) != 0;
    emblems[player] = renew ? NO_EMBLEM : (int16_t)(player_row(player)->record_flags >> EMBLEM_SHIFT);
  }
  for (uint16_t player = 1; player < players; player++) {
    uint16_t other = 0;
    if (emblems[player] == NO_EMBLEM) continue;
    while (other < player && emblems[other] != emblems[player]) other++;
    if (other < player) emblems[random_number(2) != 0 ? player : other] = NO_EMBLEM;
  }
  for (uint16_t player = 0; player < players; player++) {
    if (emblems[player] != NO_EMBLEM) continue;
    emblems[player] = random_number(EMBLEMS);
    while (emblem_is_taken(emblems, player))
      if (++emblems[player] >= EMBLEMS) emblems[player] = 0;
  }
  for (uint16_t player = 0; player < players; player++) {
    uint8_t *flags = &player_row(player)->record_flags;
    *flags = (uint8_t)((*flags & ~EMBLEM_MASK) | emblems[player] << EMBLEM_SHIFT);
  }
}

/* A place of g_new_game_players: what plays there, and which one of its kind. For a computer player the number is its race and its level. */
enum { PLAYED_BY_NOBODY, PLAYED_BY_STANDARD_RACE, PLAYED_BY_OWN_RACE, PLAYED_BY_COMPUTER, PLAYED_BY_MASK = 3 };
enum { CHOICE_SHIFT = 2, CHOICE_NUMBER_MASK = 15, CHOICE_COMPUTER_MASK = 7, CHOICE_LEVEL_SHIFT = 5, CHOICE_STEP = 4, NO_CHOICE = -1 };
enum { RANDOM_RACE = 6 /* of the standard races and of the computer's */, EXPANSION_PLAYER = 7, RANDOM_LEVEL = 4, COMPUTER_KINDS = 7, COMPUTER_LEVELS = 5 };

enum { EASY, STANDARD, HARDER, EXPERT };

#endif /* STARS_GAME_NEW_GAME_SHARED_H */
