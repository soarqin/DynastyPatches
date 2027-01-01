#include "runtime_patch.h"

#include <intrin.h>
#include <string.h>

enum { IDLE_POSE = 103 };
typedef uint8_t (__fastcall *SetPoseFn)(void *, void *, int, int, int);
static uint8_t (__fastcall *register_archive)(void *, void *, const char *, const char *);
static char *(__fastcall *sprite_path)(void *, void *, const char *, int);
static int (__fastcall *update_actor)(void *);
static bool weak_archive_loaded;

static uint8_t __fastcall RegisterBattleArchive(void *manager, void *edx, const char *path, const char *key) {
    uint8_t result = register_archive(manager, edx, path, key);
    if (!weak_archive_loaded && key && !strcmp(key, "stn"))
        weak_archive_loaded = register_archive(manager, NULL, "..\\MultiMedia\\Fight\\WekDir.DAT", "wek") != 0;
    return result;
}

static const char *IdlePoseName(const uint8_t *actor) {
    const int32_t *role = (const int32_t *)(actor + BATTLE_ACTOR_ROLE_OFFSET);
    if (!weak_archive_loaded || role[0] < 1 || role[0] > 8 || role[12] <= 0 || role[11] <= 0) return NULL;
    const char *weak = (const char *)actor + BATTLE_ACTOR_WEAK_NAME_OFFSET;
    if (role[12] <= role[11] / 8 && !_strnicmp(weak, "WEK", 3)) return weak;
    const char *stand = (const char *)actor + BATTLE_ACTOR_STAND_NAME_OFFSET;
    return !_strnicmp(stand, "STN", 3) ? stand : NULL;
}

static char *__fastcall BattleSpritePath(void *actor, void *edx, const char *name, int type) {
    /* Death also requests STN. Only redirect the idle animation's call. */
    if ((uintptr_t)_ReturnAddress() == BATTLE_IDLE_PATH_CALL_ADDRESS + 5) {
        const char *idle = IdlePoseName(actor);
        if (idle) name = idle;
    }
    return sprite_path(actor, edx, name, type);
}

static int __fastcall UpdateBattlePose(uint8_t *actor) {
    int result = update_actor(actor);
    if (*(const int32_t *)(actor + BATTLE_ACTOR_POSE_OFFSET) == IDLE_POSE) {
        const char *idle = IdlePoseName(actor);
        const char *path = (const char *)actor + BATTLE_ACTOR_PATH_OFFSET;
        if (idle && !_strnicmp(path, "FIGHT\\", 6) && _strnicmp(path + 6, idle, 3))
            ((SetPoseFn)BATTLE_ACTOR_POSE_ADDRESS)(actor, NULL, IDLE_POSE, 0, 0);
    }
    return result;
}

bool InstallBattleWeakPose(void) {
    static const uint8_t archive[] = {0x6A, 0xFF, 0x68, 0xA6, 0xFE, 0x45, 0, 0x64, 0xA1, 0, 0, 0, 0};
    static const uint8_t path[] = {0x83, 0xEC, 0x18, 0x53, 0x55, 0x56, 0x8B, 0x74, 0x24, 0x28};
    static const uint8_t update[] = {0x56, 0x8B, 0xF1, 0x8B, 0x86, 0x44, 8, 0, 0, 0x85, 0xC0};
    static const uint8_t pose[] = {0x53, 0x56, 0x8B, 0xF1, 0x32, 0xDB, 0x8B, 0x86, 0x4C, 8, 0, 0};
    static const uint8_t idle[] = {0x8D, 0x86, 0xD4, 0x0A, 0, 0, 0x6A, 0, 0x50, 0x8B, 0xCE};
    const CastleHook hooks[] = {
        CASTLE_HOOK(BATTLE_ARCHIVE_REGISTER_ADDRESS, archive, RegisterBattleArchive, &register_archive),
        CASTLE_HOOK(BATTLE_SPRITE_PATH_ADDRESS, path, BattleSpritePath, &sprite_path),
        CASTLE_HOOK(BATTLE_ACTOR_UPDATE_ADDRESS, update, UpdateBattlePose, &update_actor),
    };
    if (memcmp((const void *)BATTLE_ACTOR_POSE_ADDRESS, pose, sizeof(pose)) ||
        memcmp((const void *)(BATTLE_IDLE_PATH_CALL_ADDRESS - sizeof(idle)), idle, sizeof(idle)) ||
        !CallsFunction(BATTLE_IDLE_PATH_CALL_ADDRESS, BATTLE_SPRITE_PATH_ADDRESS)) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHooks(hooks, ARRAYSIZE(hooks));
}
