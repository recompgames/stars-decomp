/* What the files of code segment 30 share: turn/battle.c, ui/player_dialogs.c. Included by these files only. */
#ifndef STARS_TURN_BATTLE_SHARED_H
#define STARS_TURN_BATTLE_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/fp80.h"
#include "runtime/gdi.h"
#include "runtime/kernel.h"
#include "runtime/user.h"
#include "src/info.h"
#include "src/pane.h"


/* BattlePlan: its tactic and flags, its two kinds of targets, and whom it attacks. Numbers from ATTACK_ONE on are a single player. */
enum {
  PLAN_TACTIC_MASK = 15, PLAN_DUMP_CARGO = 128, PLAN_PRIMARY_MASK = 15, PLAN_SECONDARY_SHIFT = 4, PLAN_WHO_MASK = 31, PLAN_NUMBER_SHIFT = 4, PLAN_OWNER_MASK = 15,
  ATTACK_NOBODY = 0, ATTACK_ENEMIES = 1, ATTACK_ENEMIES_AND_NEUTRALS = 2, ATTACK_EVERYONE = 3, ATTACK_ONE = 4
};

static inline uint32_t further(uint32_t at, uint16_t bytes) { return MK_FP(FP_SEG(at), (uint16_t)(FP_OFF(at) + bytes)); }
/* The low or the high half of a byte gets another value. */
static inline uint8_t with_low(uint8_t byte, uint16_t low) { return (uint8_t)((byte & 240) | (low & 15)); }
static inline uint8_t with_high(uint8_t byte, uint16_t high) { return (uint8_t)((byte & 15) | high << 4); }

static inline uint32_t table_of(uint16_t table, uint16_t player) { return NEAR_AT(uint32_ua, (uint16_t)(table + player * sizeof(FARPTR))); }
static inline struct BattlePlan *plan_of(uint16_t player, uint16_t number)
{
  return FAR_AT(struct BattlePlan, further(table_of(DS_BATTLE_PLAN_PTRS, player), (uint16_t)(number * sizeof(struct BattlePlan))));
}

#endif /* STARS_TURN_BATTLE_SHARED_H */
