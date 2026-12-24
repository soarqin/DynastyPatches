#ifndef CASTLE_PATCH_SITES_H
#define CASTLE_PATCH_SITES_H

#include "castle_addresses.h"
#include <stdbool.h>

/* Addresses and lengths describe the x86 game even in a 64-bit launcher. */
typedef struct PatchSite {
    uint32_t address;
    const uint8_t *expected;
    const uint8_t *replacement;
    uint32_t length;
    bool accept_patched;
    const uint8_t *minimum; /* Optional third state for growth. */
} PatchSite;

#define PATCH_SITE(address, original, patched) \
    {(uint32_t)(address), (original), (patched), (uint32_t)sizeof(original), true}

/* The runtime installs these with OriginalFixes. The launcher restores
   the stock bytes on bundled builds when OriginalFixes is disabled. */
static const uint8_t mingyu_expected[] = {0x83, 0xFE, 0x28};
static const uint8_t mingyu_replacement[] = {0x83, 0xFE, 0x30};
static const uint8_t resistance1_expected[] = {0x89, 0x54, 0x39, 0x74};
static const uint8_t resistance1_replacement[] = {0x89, 0x54, 0x39, 0x70};
static const uint8_t resistance2_expected[] = {0x89, 0x54, 0x39, 0x78};
static const uint8_t resistance2_replacement[] = {0x89, 0x54, 0x39, 0x74};
static const uint8_t resistance3_expected[] = {0x89, 0x54, 0x39, 0x7C};
static const uint8_t resistance3_replacement[] = {0x89, 0x54, 0x39, 0x78};
static const uint8_t resistance4_expected[] = {0x89, 0x94, 0x39, 0x80, 0x00, 0x00, 0x00};
static const uint8_t resistance4_replacement[] = {0x89, 0x94, 0x39, 0x7C, 0x00, 0x00, 0x00};
static const uint8_t resistance5_expected[] = {0x89, 0x94, 0x39, 0x84, 0x00, 0x00, 0x00};
static const uint8_t resistance5_replacement[] = {0x89, 0x94, 0x39, 0x80, 0x00, 0x00, 0x00};
static const uint8_t resistance6_expected[] = {0x89, 0x84, 0x3A, 0x88, 0x00, 0x00, 0x00};
static const uint8_t resistance6_replacement[] = {0x89, 0x84, 0x3A, 0x84, 0x00, 0x00, 0x00};

static const PatchSite kOfflineFixSites[] = {
    PATCH_SITE(MINGYU_FIX_ADDRESS, mingyu_expected, mingyu_replacement),
    PATCH_SITE(RESISTANCE_FIX_1_ADDRESS, resistance1_expected, resistance1_replacement),
    PATCH_SITE(RESISTANCE_FIX_2_ADDRESS, resistance2_expected, resistance2_replacement),
    PATCH_SITE(RESISTANCE_FIX_3_ADDRESS, resistance3_expected, resistance3_replacement),
    PATCH_SITE(RESISTANCE_FIX_4_ADDRESS, resistance4_expected, resistance4_replacement),
    PATCH_SITE(RESISTANCE_FIX_5_ADDRESS, resistance5_expected, resistance5_replacement),
    PATCH_SITE(RESISTANCE_FIX_6_ADDRESS, resistance6_expected, resistance6_replacement),
};

#endif
