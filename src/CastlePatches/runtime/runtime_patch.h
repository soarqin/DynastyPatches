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

static const uint8_t kMapSaveFileEntry[] = {0x6A, 0xFF, 0x64, 0xA1, 0, 0, 0, 0, 0x68, 0xB9, 0xF3, 0x45, 0};
static const uint8_t kInventoryDebitEntry[] = {0x51, 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x18, 0x8B, 0xF1, 0x57};
static const uint8_t kConfirmResultEntry[] = {
    0x8B, 0x81, 0x90, 5, 0, 0, 0xC7, 0x81, 0x90, 5, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF
};

bool CallsFunction(uintptr_t call, uintptr_t function);
bool ValidateBytePatches(const PatchSite *patches, size_t count);
bool ApplyBytePatches(const PatchSite *patches, size_t count);

static inline void PlayUiSprite(void *sprite) {
    typedef uint8_t (__fastcall *PlayFn)(void *, void *, int);
    ((PlayFn)UI_SPRITE_PLAY_ADDRESS)(sprite, NULL, 0);
}

enum { BATTLE_SUBSTITUTE_TIMER = 141, BATTLE_SUBSTITUTE_FRAME = 15 };
enum { MAP_LAYER_TAG_OFFSET = 192, MAP_BLOCK_SIZE = 10200 };

static inline int32_t *MapLayers(void) {
    uint8_t *scene = *(uint8_t **)CURRENT_MAP_SCENE_ADDRESS;
    return scene ? *(int32_t **)(scene + 0x280) : NULL;
}

static inline bool ReadMapLayer(uint8_t *count, uint8_t *index) {
    const int32_t *layers = MapLayers();
    if (!layers || layers[0] < 2 || layers[0] > UINT8_MAX || (unsigned)layers[1] >= (unsigned)layers[0])
        return false;
    *count = (uint8_t)layers[0];
    *index = (uint8_t)layers[1];
    return true;
}

static inline void ApplyMapLayer(uint8_t count, uint8_t index) {
    int32_t *layers = MapLayers();
    if (layers && count == layers[0] && index < count) layers[1] = index;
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

static inline const uint8_t *Sf2Entry(const uint8_t *data, size_t size, unsigned table, unsigned index,
                                       size_t required, const uint8_t **end) {
    unsigned count = *(const uint16_t *)(data + table - 2);
    uint32_t base = *(const uint32_t *)(data + table);
    uint32_t length = *(const uint32_t *)(data + table + 4);
    if (index >= count || base < 50 || base > size || length > size - base || count * 4 > length) return NULL;
    const uint32_t *entries = (const uint32_t *)(data + base);
    uint32_t offset = entries[index], limit = base + length;
    /* Multiple frames can share a record. Stop at the next distinct offset. */
    for (unsigned i = index + 1; i < count; ++i) {
        if (entries[i] == offset) continue;
        if (entries[i] > limit) return NULL;
        limit = entries[i];
        break;
    }
    if (offset < base + count * 4 || offset > limit || required > limit - offset) return NULL;
    if (end) *end = data + limit;
    return data + offset;
}

bool InstallGameHook(uintptr_t address, const uint8_t *expected, size_t expected_length,
                     LPVOID detour, LPVOID *original);
/* Validate and create disabled hooks. CastleRuntimeStart enables them together. */
bool InstallGameHooks(const CastleHook *hooks, size_t count);
bool InstallBattleStatus(bool mod300, bool original_fixes);
bool InitBattleIcons(bool mod300);
bool InstallBattleWeakPose(void);
void DrawBattleIcons(const uint8_t *panel, bool wide);
bool InstallBattleSkills(bool mod300);
bool InstallBatchRefine(void);
void DrawRefineQuantity(const void *object);
bool InstallMenuInput(bool extended_save, bool skip_confirm, bool fix_buttons);
void ResetButtonPoints(void);
int FilterButtonRelease(uint32_t *keys, uint32_t previous, int click);
uint8_t __cdecl ButtonContainsCursor(LONG left, LONG right, LONG top, LONG bottom);
void QueueMenuKey(UINT key);
void BeginMenuInput(void);
int ApplyMenuShortcut(uintptr_t call, void *button, uint8_t *menu, int click);
bool InstallExtendedSave(bool autosave);
bool InstallOriginalFixes(bool mod300);
bool InstallBattleSpeedFix(void);
bool InstallSummonProficiency(void);
bool InstallSummonHeal(void);

#endif
