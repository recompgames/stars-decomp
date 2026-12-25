/* What the files of code segment 18 share: ai/ai_fleets.c, ai/ai_build.c. Included by these files only. */
#ifndef STARS_AI_AI_FLEETS_SHARED_H
#define STARS_AI_AI_FLEETS_SHARED_H

#include <string.h>
#include "runtime/fp80.h"
#include "src/ai.h"
#include "src/crt34.h"


/* Entry n of the fleets and of the own planets; 0 = there are no more. */
static inline uint32_t fleet_at(int16_t n) { return n < (int16_t)g_fleet_count ? fleet_table_entry((uint16_t)n) : 0; }
static inline uint32_t own_planet_at(int16_t n) { return n < (int16_t)g_object_ptr_count ? own_planet_entry((uint16_t)n) : 0; }
static inline uint32_t known_planet_at(uint16_t n) { return MK_FP(g_planet_table_segment, (uint16_t)(g_planet_table + (uint16_t)(n * sizeof(struct Planet)))); }
static inline uint16_t race_of(uint16_t player) { return (uint16_t)(DS_PLAYERS + (uint16_t)(player * sizeof(struct Player))); }
static inline uint16_t primary_trait(uint16_t player) { return CALL16(race_attribute, race_of(player), RACE_ATTR_PRIMARY_TRAIT); }
static inline uint16_t ai_kind(uint16_t player) { return player_row(player)->status_flags & PLAYER_AI_KIND_MASK; }
/* The square of a 16-bit value as a 32-bit product. */
static inline int32_t square32(int32_t v) { return mul32(v, v); }
/* The square of the distance between two places (x low word, y high word); the differences are 16-bit. */
static inline int32_t distance_squared_32(uint32_t a, uint32_t b)
{
  return add32(square32(diff16((uint16_t)a, (uint16_t)b)), square32(diff16((uint16_t)(a >> 16), (uint16_t)(b >> 16))));
}
static inline int32_t at_least_one(int32_t v) { return v < 1 ? 1 : v; }

/* Has the freight hub list an entry for this planet? Its number, or the number of hubs when it has none. */
static inline int16_t find_hub(uint16_t planet_id)
{
  const struct FreightHubList *list = freight_hubs();
  int16_t n = 0;
  while (n < list->count && list->hubs[n].planet_id != planet_id) n++;
  return n;
}

#endif /* STARS_AI_AI_FLEETS_SHARED_H */
