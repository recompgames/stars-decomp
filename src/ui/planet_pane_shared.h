/* What the files of code segment 9 share: ui/planet_pane.c, files/order_log.c, game/planet_economy.c. Included by these files only. */
#ifndef STARS_UI_PLANET_PANE_SHARED_H
#define STARS_UI_PLANET_PANE_SHARED_H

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

/* Functions that another file of the segment calls directly. */
uint16_t production_item_terraforms(uint32_t entry_at);


enum { NOBODY = 0xffff, WHOLE_TEXT = 0, SWP_MOVE_AND_SIZE = SWP_NOZORDER | SWP_NOACTIVATE };
/* Bits of Planet.installations_2, and the name in an item record (2:0x50f8 gives a far pointer to one). */
enum { ALL_TO_RESEARCH = 1 << 23, NO_SCANNER = 0x1f000, ITEM_NAME = 8 };

static inline uint16_t race_of(uint16_t player) { return (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)); }
/* The colonists of a planet, now or after a year of growth. */
static inline int32_t colonists(uint32_t planet_at, bool next_year)
{
  int32_t people = (int32_t)FAR_AT(struct Planet, planet_at)->surface_cargo[CARGO_COLONISTS];
  return next_year ? add32(people, (int32_t)CALL(planet_population_change, ARG32(planet_at), 0)) : people;
}

enum { SLOT_ORBITAL = 512, GATE_LAST = 6, DRIVER_FIRST = 7, DRIVER_LAST = 15, DRIVER_WARP_OF_ITEM = 2 }; /* stargates and mass drivers */

#endif /* STARS_UI_PLANET_PANE_SHARED_H */
