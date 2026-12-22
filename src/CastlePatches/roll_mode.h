#ifndef CASTLE_ROLL_MODE_H
#define CASTLE_ROLL_MODE_H

#include <stdint.h>

/* Keep the original MaxGrowth and MaxLoot INI values for existing installs. */
typedef enum { ROLL_DEFAULT = 0, ROLL_MAXIMUM = 1, ROLL_MINIMUM = 2 } RollMode;

/* The launcher restores this roll before the runtime filters individual items.
   cmp edx, [esi+10h] / jg next_slot must still follow the division. */
static const uint8_t kLootExpected[] = {0x99, 0xB9, 0x64, 0x00, 0x00, 0x00, 0xF7, 0xF9};
static const uint8_t kLootComparison[] = {0x3B, 0x56, 0x10, 0x7F, 0x6F};

#endif
