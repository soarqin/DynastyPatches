#ifndef CASTLE_RUNTIME_PATCH_H
#define CASTLE_RUNTIME_PATCH_H

#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include "../patch_sites.h"

typedef struct {
    uintptr_t address;
    const uint8_t *expected;
    size_t size;
    LPVOID detour;
    LPVOID *original;
} CastleHook;

#define CASTLE_HOOK(address, bytes, detour, original) \
    {(address), (bytes), sizeof(bytes), (LPVOID)(uintptr_t)(detour), (LPVOID *)(original)}

bool WriteCode(uintptr_t address, const void *data, size_t length);
bool ValidateBytePatches(const PatchSite *patches, size_t count);
bool ApplyBytePatches(const PatchSite *patches, size_t count);
static inline int32_t *MapLayers(void) {
    uint8_t *scene = *(uint8_t **)CURRENT_MAP_SCENE_ADDRESS;
    return scene ? *(int32_t **)(scene + 0x280) : NULL;
}

typedef struct {
    uint16_t *origin;
    size_t pitch;
    bool rgb565;
} CastleSpriteTarget;

static inline bool GetSpriteTarget(int width, CastleSpriteTarget *out) {
    const uintptr_t *target = (const uintptr_t *)BATTLE_SPRITE_TARGET_ADDRESS;
    size_t pitch = target[2], rows = target[3];
    if (!out || width <= 0 || !target[4] || pitch < (size_t)width || rows < GAME_CLIENT_HEIGHT ||
        target[0] > pitch - (size_t)width || target[1] > rows - GAME_CLIENT_HEIGHT ||
        pitch > SIZE_MAX / sizeof(uint16_t) / rows || (target[5] != 15 && target[5] != 16))
        return false;
    out->origin = (uint16_t *)target[4] + target[1] * pitch + target[0];
    out->pitch = pitch;
    out->rgb565 = target[5] == 16;
    return true;
}

bool InstallGameHook(uintptr_t address, const uint8_t *expected, size_t expected_length,
                     LPVOID detour, LPVOID *original);
/* Validate and create disabled hooks. CastleRuntimeStart enables them together. */
bool InstallGameHooks(const CastleHook *hooks, size_t count);
bool InstallBattleStatus(bool mod300, bool original_fixes);
bool InitBattleIcons(bool mod300);
void DrawBattleIcons(const uint8_t *panel, bool wide);
bool InstallBattleSkills(bool mod300);
bool InstallBatchRefine(void);
void DrawRefineQuantity(const void *object);
bool InstallExtendedSave(bool autosave);
bool InstallOriginalFixes(bool mod300);
bool InstallBattleSpeedFix(void);
bool InstallSummonProficiency(void);
bool InstallSummonHeal(void);

#endif
