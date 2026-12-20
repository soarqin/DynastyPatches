#include "runtime_patch.h"
#include "../castle_addresses.h"

#include <intrin.h>
#include <string.h>

_Static_assert(sizeof(uintptr_t) == 4, "Castle game objects require x86");

typedef int (__fastcall *ObjectFn)(void *object);
typedef uint8_t (__fastcall *FieldSpellFn)(void *state, void *unused_edx, int32_t *command);
static ObjectFn original_confirm, original_status, original_clear_status;
static uint8_t (__fastcall *original_status_tick)(void *object);
static uint32_t displayed_effects;
static FieldSpellFn original_field_spell;
void *g_original_inn_recovery;
void *g_original_spear_result;
void InnRecoveryHook(void);
void SpearResultHook(void);

enum { ROLE_SIZE = 0x350, SPELL_SIZE = 0x230, TELEPORT_SPELL = 468 };

static int __fastcall ConfirmShopQuantity(void *object) {
    int result = original_confirm(object);
    const uint8_t *dialog = object;
    if (result != 1 || !*(const int32_t *)(dialog + 0x5D8)) return result; /* cancelled or selling */

    const uint8_t *quantity = *(const uint8_t *const *)(dialog + 0x598);
    int32_t count = *(const int32_t *)(quantity + 0x44);
    int32_t limit = *(const int32_t *)(dialog + 0x5D0);
    int32_t price = *(const int32_t *)(dialog + 0x5DC);
    const uint8_t *state = *(const uint8_t *const *)GAME_STATE_OBJECT_ADDRESS;
    const uint8_t *bag = *(const uint8_t *const *)(state + 0x90);
    int32_t money = *(const int32_t *)(bag + 0x5DD8);
    /* The native debit clamps a negative balance to zero and still delivers the goods. */
    return count > 0 && count <= limit && price >= 0 && (int64_t)price * count <= money ? result : 0;
}

static uint8_t __fastcall CastFieldSpell(void *object, void *unused_edx, int32_t *command) {
    uint8_t *state = object;
    if (command[0] != TELEPORT_SPELL || *(int32_t *)(state + 0xB0) <= TELEPORT_SPELL)
        return original_field_spell(object, unused_edx, command);

    const uint8_t *spell = *(uint8_t **)(state + 0xB4) + SPELL_SIZE * TELEPORT_SPELL;
    /* Only the event path returns before the game's normal MP deduction. */
    if (*(const int32_t *)(spell + 0x1EC) <= 0)
        return original_field_spell(object, unused_edx, command);
    int32_t caster = command[1];
    if (caster < 0 || caster >= *(int32_t *)(state + 0xA0)) return 0;
    int32_t *mp = (int32_t *)(*(uint8_t **)(state + 0xA4) + caster * ROLE_SIZE + 0x38);
    int32_t cost = *(const int32_t *)(spell + 0x38);
    if (cost < 0 || *mp < cost) return 0;
    uint8_t result = original_field_spell(object, unused_edx, command);
    if (result) *mp -= cost;
    return result;
}

static uint32_t ActiveEffects(const uint8_t *panel) {
    /* sub_41CA30 tests the signs of timers 122..148, not the remaining durations. */
    uint32_t index = *(const uint32_t *)(panel + 0x5B8);
    if (index >= 8) return 0;
    const int32_t *role = ((const int32_t *const *)BATTLE_PARTY_RECORDS_ADDRESS)[index];
    if (!role) return 0;
    uint32_t mask = 0;
    for (unsigned i = 122; i <= 148; ++i)
        if (role[i] > 0) mask |= 1u << (i - 122);
    return mask;
}

static int __fastcall DrawBattleStatus(void *object) {
    displayed_effects = ActiveEffects(object);
    /* Both sprites use ID - 1. Only the two frame lookups need the modern ID.
       Stats come from the independent party index at +0x5B8. */
    int32_t *id = (int32_t *)((uint8_t *)object + 0x588);
    if (*id != 8) return original_status(object);
    *id = 2;
    int result = original_status(object);
    *id = 8;
    return result;
}

static uint8_t __fastcall TickBattleStatus(void *object) {
    /* The native tick refreshes HP and MP only. Reuse the native icon logic on changes. */
    if (((uint8_t *)object)[0x579] && ActiveEffects(object) != displayed_effects)
        DrawBattleStatus(object);
    return original_status_tick(object);
}

static void UpdateBattleSpeed(uint8_t *actor) {
    /* Mirror the three rates in sub_41F2B0 without resetting gauge progress or modifiers. */
    int32_t speed = *(int32_t *)(actor + 0x894);
    int32_t *timer = (int32_t *)(actor + 0xCA8);
    timer[2] = 1100 + 8 * speed;
    timer[5] = timer[8] = 1100 + 4 * speed;
}

static int __fastcall ClearBattleStatus(void *object) {
    if ((uintptr_t)_ReturnAddress() == BATTLE_PARTY_INIT_CALL_ADDRESS + 5)
        UpdateBattleSpeed(object);
    return original_clear_status(object);
}

bool InstallOriginalFixes(void) {
    static const uint8_t load[] = {0x3D, 0x80, 0x1A, 0, 0};
    static const uint8_t exit_action[] = {0xC6, 0x44, 0x24, 0x17, 1};
    static const uint8_t close[] = {0x88, 0x9E, 0x79, 0x05, 0, 0};
    static const uint8_t confirm_call[] = {0xE8, 0xC9, 0x3B, 0x01, 0, 0x83, 0xF8, 1};
    static const uint8_t init_call[] = {0xE8, 0xC3, 0x0A, 0xFE, 0xFF};
    static const uint8_t recover[] = {0x8A, 0x44, 0x24, 0x13, 0x5F, 0x3A, 0xC3, 0x5D, 0x74, 0x4B};
    static const uint8_t confirm[] = {0x8B, 0x81, 0xB0, 0x05, 0, 0};
    static const uint8_t spell[] = {0x83, 0xEC, 0x5C, 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x68};
    static const uint8_t status[] = {0x83, 0xEC, 0x1C, 0x53, 0x55, 0x56, 0x57};
    static const uint8_t tick[] = {0x56, 0x8B, 0xF1, 0x8B, 0x86, 0xC0, 0x05, 0, 0};
    static const uint8_t records[] = {0x8B, 0x34, 0x85, 0x04, 0xFD, 0x89, 0};
    static const uint8_t clear[] = {0x57, 0x8D, 0xB9, 0x34, 0x0A, 0, 0};
    static const uint8_t spear[] = {0x8B, 0x8F, 0xE8, 0x01, 0, 0, 0x5F, 0x89, 0x4E, 0x44};
    static const uint8_t spear_flag[] = {0xC6, 0x46, 0x48, 0x01};
    const uint32_t role_limit = 9 * ROLE_SIZE;
    const uint8_t leave_inn = 2;

    /* Accept the existing standalone save fix as well. Check the full group before writing. */
    const uint8_t *limit = (const uint8_t *)SAVE_ROLE_LIMIT_ADDRESS;
    bool fixed = limit[0] == load[0] && !memcmp(limit + 1, &role_limit, sizeof(role_limit));
    if ((!fixed && memcmp(limit, load, sizeof(load))) ||
        memcmp((void *)INN_EXIT_ACTION_ADDRESS, exit_action, sizeof(exit_action)) ||
        memcmp((void *)INN_CLOSE_ADDRESS, close, sizeof(close)) ||
        memcmp((void *)SHOP_CONFIRM_CALL_ADDRESS, confirm_call, sizeof(confirm_call)) ||
        memcmp((void *)(BATTLE_STATUS_FUNCTION_ADDRESS + 0x1B), records, sizeof(records)) ||
        memcmp((void *)BATTLE_PARTY_INIT_CALL_ADDRESS, init_call, sizeof(init_call)) ||
        memcmp((void *)(SPEAR_RESULT_ADDRESS - sizeof(spear_flag)), spear_flag, sizeof(spear_flag))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    struct {
        uintptr_t address;
        const uint8_t *expected;
        size_t size;
        LPVOID detour;
        LPVOID *original;
    } hooks[] = {
#define FIX_HOOK(address, bytes, hook, original) \
        {address, bytes, sizeof(bytes), (LPVOID)(uintptr_t)(hook), (LPVOID *)&(original)}
        FIX_HOOK(INN_RECOVERY_ADDRESS, recover, InnRecoveryHook, g_original_inn_recovery),
        FIX_HOOK(SHOP_CONFIRM_FUNCTION_ADDRESS, confirm, ConfirmShopQuantity, original_confirm),
        FIX_HOOK(FIELD_SPELL_FUNCTION_ADDRESS, spell, CastFieldSpell, original_field_spell),
        FIX_HOOK(BATTLE_STATUS_FUNCTION_ADDRESS, status, DrawBattleStatus, original_status),
        FIX_HOOK(BATTLE_STATUS_TICK_ADDRESS, tick, TickBattleStatus, original_status_tick),
        FIX_HOOK(BATTLE_CLEAR_STATUS_ADDRESS, clear, ClearBattleStatus, original_clear_status),
        FIX_HOOK(SPEAR_RESULT_ADDRESS, spear, SpearResultHook, g_original_spear_result),
#undef FIX_HOOK
    };
    const size_t hook_count = sizeof(hooks) / sizeof(hooks[0]);
    for (size_t i = 0; i < hook_count; ++i) {
        if (memcmp((void *)hooks[i].address, hooks[i].expected, hooks[i].size)) {
            SetLastError(ERROR_REVISION_MISMATCH);
            return false;
        }
    }
    if (!fixed && !WriteCode(SAVE_ROLE_LIMIT_ADDRESS + 1, &role_limit, sizeof(role_limit))) return false;
    if (!WriteCode(INN_EXIT_ACTION_ADDRESS + 4, &leave_inn, sizeof(leave_inn))) return false;
    for (size_t i = 0; i < hook_count; ++i) {
        if (!InstallGameHook(hooks[i].address, hooks[i].expected, hooks[i].size,
                             hooks[i].detour, hooks[i].original)) return false;
    }
    return true;
}
