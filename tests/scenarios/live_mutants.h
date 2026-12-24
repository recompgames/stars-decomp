/* The table a mutation run (LIVE_MUTANTS, see live.h) links in with a changed copy of a segment's source: which function each
 * change belongs to. g_mutant is the number of the change that is switched on, 0 = none. */
#ifndef STARS_TESTS_SCENARIOS_LIVE_MUTANTS_H
#define STARS_TESTS_SCENARIOS_LIVE_MUTANTS_H
#include <stdint.h>
typedef struct { uint16_t off; const char *what; } LiveMutant;
extern uint32_t g_mutant;
extern const LiveMutant g_live_mutants[];
#endif
