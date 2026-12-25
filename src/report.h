/* The report windows (segment 32): the lists of the own planets, the own fleets, the fleets of others and the battles. */
#ifndef STARS_SRC_REPORT_H
#define STARS_SRC_REPORT_H

#include "src/stars.h"

#pragma pack(push, 1)
/* What a report shows and how: four of them in DGROUP, one for each REPORT_*. */
struct Report {
  uint32_t shown_columns;  /* +0x00: bit n = column n is not hidden */
  uint16_t kind;           /* +0x04: REPORT_* */
  int16_t column_count;    /* +0x06 */
  int16_t first_column;    /* +0x08: the first one to the right of column 0, which always stays: the horizontal scroll position */
  uint16_t sort_column;    /* +0x0A */
  uint16_t ascending;      /* +0x0C */
  int16_t first_row;       /* +0x0E: the vertical scroll position */
  int16_t x, y, width, height; /* +0x10: the place of the window, for window_place (8:0x97a2) */
  uint16_t sorted;         /* +0x18: 0 = the order of the rows is out of date */
  uint8_t half_widths[16]; /* +0x1A: of the columns, in pixels */
  int16_t row_count;       /* +0x2A */
  int16_t rows_shown;      /* +0x2C: how many fit into the window */
  uint16_t sort_cargo;     /* +0x2E: a column with minerals or cargo is sorted by this CARGO_* kind, or by the sum (3 for planets, 4 for fleets) */
  uint16_t vertical_bar, horizontal_bar; /* +0x30: the scroll bars */
  int16_t most_scrolled;   /* +0x34: the end of the horizontal scroll bar */
};
#pragma pack(pop)
STATIC_SIZE(struct Report, 54);
STATIC_OFFSET(struct Report, sorted, 24);
STATIC_OFFSET(struct Report, row_count, 42);
enum { REPORT_PLANETS, REPORT_FLEETS, REPORT_OTHER_FLEETS, REPORT_BATTLES };
enum { DS_PLANET_REPORT = 5710, DS_FLEET_REPORT = 5764, DS_OTHER_FLEET_REPORT = 5818, DS_BATTLE_REPORT = 5872 };

/* The columns of the reports. */
enum {
  PLANET_NAME, PLANET_STARBASE, PLANET_POPULATION, PLANET_CAPACITY, PLANET_VALUE, PLANET_PRODUCTION, PLANET_MINES, PLANET_FACTORIES, PLANET_DEFENSES,
  PLANET_MINERALS, PLANET_MINING_RATE, PLANET_CONCENTRATION, PLANET_RESOURCES, PLANET_DRIVER, PLANET_ROUTE, PLANET_COLUMNS
};
enum {
  FLEET_NAME, FLEET_ID, FLEET_LOCATION, FLEET_DESTINATION, FLEET_ETA, FLEET_TASK, FLEET_FUEL, FLEET_CARGO, FLEET_COMPOSITION, FLEET_CLOAK, FLEET_PLAN,
  FLEET_MASS, FLEET_COLUMNS
};
/* FLEET_NAME, FLEET_ID and FLEET_LOCATION, and then: */
enum { OTHER_WARP = 3, OTHER_MASS, OTHER_COMPOSITION, OTHER_SHIPS, OTHER_UNARMED, OTHER_SCOUTS, OTHER_WARSHIPS, OTHER_BOMBERS, OTHER_UTILITY };
enum {
  BATTLE_LOCATION, BATTLE_STARBASE, BATTLE_SIDES, BATTLE_UNITS, BATTLE_OURS, BATTLE_THEIRS, BATTLE_UNARMED, BATTLE_SCOUTS, BATTLE_WARSHIPS,
  BATTLE_BOMBERS, BATTLE_UTILITY, BATTLE_OUR_DEAD, BATTLE_THEIR_DEAD, BATTLE_OURS_LEFT, BATTLE_THEIRS_LEFT, BATTLE_COLUMNS
};

#endif /* STARS_SRC_REPORT_H */
