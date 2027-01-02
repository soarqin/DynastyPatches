#include "runtime_patch.h"

#include <intrin.h>
#include <string.h>

_Static_assert(sizeof(uintptr_t) == 4, "Castle game objects require x86");

typedef int (__fastcall *ObjectFn)(void *object);
typedef uint8_t (__fastcall *RemoveItemFn)(void *, void *, int);
typedef uint8_t (__fastcall *FindStackFn)(void *, void *, int, int *, int *, int);
typedef uint8_t (__fastcall *DebitStackFn)(void *, void *, int, int, int);
typedef int (__fastcall *HealAmountFn)(void *, void *, void *, const int32_t *, const int32_t *, int);
static RemoveItemFn original_remove_item;
static HealAmountFn original_heal_amount;
static bool mod_status, fix_status_icons;
typedef int (__stdcall *CollectTargetsFn)(int primary, int side, int area, int capacity, int32_t *targets);
static uint8_t (__fastcall *original_action_check)(void *actor);
static uint8_t (__fastcall *original_read_command)(void *menu, void *edx, int32_t *command);
typedef uint8_t (__fastcall *SelectActorFn)(void *, void *, int);
static SelectActorFn original_select_portrait;
typedef uint8_t (__fastcall *FieldSpellFn)(void *state, void *unused_edx, int32_t *command);
static ObjectFn original_confirm, original_status, original_clear_status;
static ObjectFn original_actor_tick;
typedef uint8_t (__fastcall *RefreshEffectsFn)(void *actor, void *unused_edx, int hide);
static uint8_t (__fastcall *original_status_tick)(void *object);
static uint32_t displayed_effects;
static FieldSpellFn original_field_spell;
static void (__fastcall *original_sf2_init)(uint8_t *resource, void *edx, uint8_t *block);
static int (__cdecl *original_set_name)(const char *name);
static uint8_t (__fastcall *original_save_file)(void *state, void *edx, const char *name);
static int (__cdecl *original_restore_map)(void);
void *g_original_inn_recovery;
void *g_original_spear_result;
void *g_original_item_result;
void *g_original_item_search;
void *g_original_spell_roll;
void *g_original_damage_text;
void *g_original_resistance_confirm;
void *g_original_summon_cast;
void *g_original_luanshen_gauge;
void LuanshenGaugeHook(void);
void ResistanceConfirmHook(void);
void SummonCastHook(void);
void BattleSpellRollHook(void);
void BattleDamageTextHook(void);
void BattleItemResultHook(void);
void BattleItemSearchHook(void);
void InnRecoveryHook(void);
void SpearResultHook(void);

enum { ROLE_SIZE = 0x350, SPELL_SIZE = 0x230, TELEPORT_SPELL = 468 };

/* sub_409400 passes SCI + 1 and only reloads the MSG title if SCI + 717 names an event file. */
enum { MAP_SCI_SIZE = 0x473, MAP_SCI_EVENT = 717 };
static bool IsUnnamedLayer(const char *name) {
    if (name[MAP_SCI_EVENT - 1]) return false;
    bool generated = !memcmp(name, "\xB7\x73\xB9\xCF", 4); /* Big5 新圖 */
    const char *digits = generated ? name + 4 : name;
    size_t n = 0;
    while (n < 3 && digits[n] >= '0' && digits[n] <= '9') ++n;
    if (!n || digits[n]) return false;
    if (generated) return n == 3;

    /* Numeric labels also occur on maps without a title source. */
    const int32_t *layers = MapLayers();
    if (!layers || layers[0] < 2 || layers[0] > UINT8_MAX || (unsigned)layers[1] >= (unsigned)layers[0])
        return false;
    const char *records = *(const char *const *)(layers + 3);
    if (!records || name != records + layers[1] * MAP_SCI_SIZE + 1) return false;
    for (int i = 0; i < layers[0]; ++i)
        if (records[i * MAP_SCI_SIZE + MAP_SCI_EVENT]) return true;
    return false;
}

static int __cdecl SetMapName(const char *name) {
    if (name && (uintptr_t)_ReturnAddress() == MAP_LAYER_NAME_CALL_ADDRESS + 5 && IsUnnamedLayer(name))
        return 0;
    return original_set_name(name);
}

/* The native 10200-byte map block stores the path and player at 0..65 and
   script variables from 200. Use only the final eight zero bytes of the gap.
   Never repurpose variable 998: it dispatches a script after loading. */
typedef struct {
    char magic[6];
    uint8_t count, index;
} SavedLayer;
static const char layer_magic[6] = {'C', 'P', 'L', 'A', 'Y', 1};
_Static_assert(MAP_LAYER_TAG_OFFSET + sizeof(SavedLayer) == 200, "Keep script variables intact");

static uint8_t __fastcall SaveMapLayer(void *object, void *edx, const char *name) {
    uint8_t *state = object;
    uint8_t *block = *(uint8_t **)(state + 0x140);
    static const SavedLayer empty = {0};
    SavedLayer tag;
    if (!block || *(int32_t *)(state + 0x13C) != MAP_BLOCK_SIZE ||
        !ReadMapLayer(&tag.count, &tag.index) ||
        memcmp(block + MAP_LAYER_TAG_OFFSET, &empty, sizeof(empty)))
        return original_save_file(object, edx, name);

    memcpy(tag.magic, layer_magic, sizeof(layer_magic));
    memcpy(block + MAP_LAYER_TAG_OFFSET, &tag, sizeof(tag));
    uint8_t result = original_save_file(object, edx, name);
    memset(block + MAP_LAYER_TAG_OFFSET, 0, sizeof(tag));
    return result;
}

static int __cdecl RestoreMapLayer(void) {
    uint8_t *block = *(uint8_t **)MAP_SAVE_BUFFER_ADDRESS;
    if (!block) return original_restore_map();
    SavedLayer tag;
    memcpy(&tag, block + MAP_LAYER_TAG_OFFSET, sizeof(tag));
    if (memcmp(tag.magic, layer_magic, sizeof(layer_magic))) return original_restore_map();

    memset(block + MAP_LAYER_TAG_OFFSET, 0, sizeof(tag));
    int result = original_restore_map();
    ApplyMapLayer(tag.count, tag.index);
    return result;
}

static int __fastcall ConfirmShopQuantity(void *object) {
    int result = original_confirm(object);
    const uint8_t *dialog = object;
    if (result != 1 || !*(const int32_t *)(dialog + 0x5D8)) return result; /* cancelled or selling */

    const uint8_t *quantity = *(const uint8_t *const *)(dialog + 0x598);
    const uint8_t *state = *(const uint8_t *const *)GAME_STATE_OBJECT_ADDRESS;
    const uint8_t *bag = state ? *(const uint8_t *const *)(state + 0x90) : NULL;
    if (!quantity || !bag) return 0;
    int32_t count = *(const int32_t *)(quantity + 0x44);
    int32_t limit = *(const int32_t *)(dialog + 0x5D0);
    int32_t price = *(const int32_t *)(dialog + 0x5DC);
    int32_t money = *(const int32_t *)(bag + 0x5DD8);
    /* The native debit clamps a negative balance to zero and still delivers the goods. */
    return count > 0 && count <= limit && price >= 0 && (int64_t)price * count <= money ? result : 0;
}

static uint8_t __fastcall CastFieldSpell(void *object, void *unused_edx, int32_t *command) {
    uint8_t *state = object;
    if (!state || !command || command[0] != TELEPORT_SPELL || *(int32_t *)(state + 0xB0) <= TELEPORT_SPELL)
        return original_field_spell(object, unused_edx, command);

    const uint8_t *spells = *(const uint8_t *const *)(state + 0xB4);
    uint8_t *roles = *(uint8_t **)(state + 0xA4);
    if (!spells || !roles) return 0;
    const uint8_t *spell = spells + SPELL_SIZE * TELEPORT_SPELL;
    /* Only the event path returns before the game's normal MP deduction. */
    if (*(const int32_t *)(spell + 0x1EC) <= 0)
        return original_field_spell(object, unused_edx, command);
    int32_t caster = command[1];
    if (caster < 0 || caster >= *(int32_t *)(state + 0xA0)) return 0;
    int32_t *mp = (int32_t *)(roles + caster * ROLE_SIZE + 0x38);
    int32_t cost = *(const int32_t *)(spell + 0x38);
    if (cost < 0 || *mp < cost) return 0;
    uint8_t result = original_field_spell(object, unused_edx, command);
    if (result) *mp -= cost;
    return result;
}

static uint32_t RoleEffects(const int32_t *role) {
    /* sub_41CA30 tests the signs of timers 122..148, not the remaining durations. */
    uint32_t mask = 0;
    for (unsigned i = 122; i <= 148; ++i)
        if (role[i] > 0) mask |= 1u << (i - 122);
    return mask;
}

static const int32_t *StatusRole(const uint8_t *panel) {
    uint32_t index = *(const uint32_t *)(panel + 0x5B8);
    if (index >= 8) return NULL;
    return ((const int32_t *const *)BATTLE_PARTY_RECORDS_ADDRESS)[index];
}

static void UpdateBattleStats(const uint8_t *panel, const int32_t *role) {
    /* Reuse the game's own equipment and status formulas. Hit and dodge are
       separate combat values, not the chance of hitting any particular foe. */
    typedef int32_t (__stdcall *StatFn)(const int32_t *);
    const uint8_t *group = *(const uint8_t *const *)(panel + 0x5C4);
    if (!role || !group) return;
    uint8_t *const *controls = (uint8_t *const *)(group + 0x588);
    const uintptr_t stats[] = {
        mod_status ? MOD300_ATTACK_ADDRESS : BATTLE_ATTACK_ADDRESS,
        mod_status ? MOD300_DEFENSE_ADDRESS : BATTLE_DEFENSE_ADDRESS,
        BATTLE_HIT_ADDRESS,
        mod_status ? MOD300_DODGE_ADDRESS : BATTLE_DODGE_ADDRESS,
    };
    for (size_t i = 0; i < ARRAYSIZE(stats); ++i) {
        if (controls[i]) *(int32_t *)(controls[i] + 0x44) = ((StatFn)stats[i])(role);
    }
}

static int __fastcall TickBattleActor(void *object) {
    /* The native tick refreshes sprites in phase 1001. After the first action
       the actor waits in 1005 instead. Leave mid-animation hiding to the game. */
    const uint8_t *actor = object;
    if (*(const int32_t *)(actor + BATTLE_ACTOR_PHASE_OFFSET) != 1005 || actor[0x70F])
        return original_actor_tick(object);

    const int32_t *role = (const int32_t *)(actor + BATTLE_ACTOR_ROLE_OFFSET);
    uint32_t before = RoleEffects(role);
    int result = original_actor_tick(object);
    /* Poison can kill the actor and clear every effect inside the tick. */
    if (before && role[12] > 0 && !actor[0x70F] && before != RoleEffects(role)) {
        uintptr_t refresh = mod_status ? MOD300_EFFECT_REFRESH_ADDRESS : BATTLE_EFFECT_REFRESH_ADDRESS;
        ((RefreshEffectsFn)refresh)(object, NULL, 0);
    }
    return result;
}

static int __fastcall DrawBattleStatus(void *object) {
    const int32_t *role = StatusRole(object);
    displayed_effects = role ? RoleEffects(role) : 0;
    /* Both sprites use ID - 1. Only the two frame lookups need the modern ID.
       Stats come from the independent party index at +0x5B8. */
    int32_t *id = (int32_t *)((uint8_t *)object + 0x588);
    bool remap = fix_status_icons && !mod_status && *id == 8;
    if (remap) *id = 2;
    int result = original_status(object);
    if (remap) *id = 8;
    /* Both mod builds already fill the four controls on a full redraw. */
    if (!mod_status) UpdateBattleStats(object, role);
    return result;
}

static uint8_t __fastcall TickBattleStatus(void *object) {
    /* Vanilla slot 11 also refreshes with the optional icon fixes off. */
    if (((uint8_t *)object)[UI_OBJECT_VISIBLE_OFFSET]) {
        const int32_t *role = StatusRole(object);
        uint32_t effects = role ? RoleEffects(role) : 0;
        if (role && effects != displayed_effects) {
            const uint32_t substitute = 1u << (BATTLE_SUBSTITUTE_TIMER - 122);
            if (fix_status_icons || (!mod_status && ((effects ^ displayed_effects) & substitute)))
                DrawBattleStatus(object);
            else {
                displayed_effects = effects;
                UpdateBattleStats(object, role);
            }
        }
    }
    return original_status_tick(object);
}

bool InstallBattleStatus(bool mod300, bool original_fixes) {
    static const uint8_t status[] = {0x83, 0xEC, 0x1C, 0x53, 0x55, 0x56, 0x57};
    static const uint8_t tick[] = {0x56, 0x8B, 0xF1, 0x8B, 0x86, 0xC0, 0x05, 0, 0};
    static const uint8_t records[] = {0x8B, 0x34, 0x85, 0x04, 0xFD, 0x89, 0};
    static const uint8_t attack[] = {0x56, 0x8B, 0x74, 0x24, 8, 0x56, 0xE8, 0x75, 0xFF, 0xFF, 0xFF, 0x8B, 0x8E, 0xF4, 1, 0, 0};
    static const uint8_t defense[] = {0x56, 0x8B, 0x74, 0x24, 8, 0x56, 0xE8, 0x75, 0xFF, 0xFF, 0xFF, 0x8B, 0x8E, 0x24, 2, 0, 0};
    static const uint8_t accuracy[] = {0x8B, 0x15, 0xC8, 1, 0x8B, 0, 0x56, 0x8B, 0x74, 0x24, 8, 0x33, 0xC9};
    static const uint8_t mod_attack[] = {0x56, 0x8B, 0x74, 0x24, 8, 0x56, 0xE8, 0xB7, 0xFF, 0xFF, 0xFF, 0x8B, 0x8E, 0xF4, 1, 0, 0};
    static const uint8_t mod_defense[] = {0x56, 0x8B, 0x74, 0x24, 8, 0x56, 0xE8, 0xB2, 0xFF, 0xFF, 0xFF, 0x8B, 0x8E, 0x24, 2, 0, 0};
    static const uint8_t mod_accuracy[] = {0x8B, 0x15, 0xC8, 1, 0x8B, 0, 0x56, 0x8B, 0x74, 0x24, 8, 0x57, 0x55};
    static const uint8_t slot11[] = {
        0x8B, 0x86, 0x1C, 2, 0, 0, 0x85, 0xC0, 0x7E, 0x13, 0x8B, 0x87, 0xC0, 5, 0, 0,
        0x6A, 21, 0x8B, 0x88, 0xC0, 5, 0, 0, 0x8B, 0x49, 0x1C,
    };
    static const uint32_t substitute_offset = BATTLE_SUBSTITUTE_TIMER * sizeof(int32_t);
    static const uint8_t substitute_frame = BATTLE_SUBSTITUTE_FRAME;
    /* Vanilla slot 11: change only the timer displacement and frame operand. */
    const PatchSite substitute[] = {
        {BATTLE_STATUS_SLOT11_ADDRESS + 2, slot11 + 2, (const uint8_t *)&substitute_offset, sizeof(substitute_offset), false},
        {BATTLE_STATUS_SLOT11_ADDRESS + 17, slot11 + 17, &substitute_frame, sizeof(substitute_frame), false},
    };
    const CastleHook hooks[] = {
        CASTLE_HOOK(BATTLE_STATUS_FUNCTION_ADDRESS, status, DrawBattleStatus, &original_status),
        CASTLE_HOOK(BATTLE_STATUS_TICK_ADDRESS, tick, TickBattleStatus, &original_status_tick),
    };
    if ((!mod300 && memcmp((const void *)BATTLE_STATUS_SLOT11_ADDRESS, slot11, sizeof(slot11))) ||
        memcmp((void *)(BATTLE_STATUS_FUNCTION_ADDRESS + 0x1B), records, sizeof(records)) ||
        memcmp((void *)(mod300 ? MOD300_ATTACK_ADDRESS : BATTLE_ATTACK_ADDRESS),
               mod300 ? mod_attack : attack, sizeof(attack)) ||
        memcmp((void *)(mod300 ? MOD300_DEFENSE_ADDRESS : BATTLE_DEFENSE_ADDRESS),
               mod300 ? mod_defense : defense, sizeof(defense)) ||
        memcmp((void *)BATTLE_HIT_ADDRESS, mod300 ? mod_accuracy : accuracy, sizeof(accuracy)) ||
        memcmp((void *)(mod300 ? MOD300_DODGE_ADDRESS : BATTLE_DODGE_ADDRESS),
               mod300 ? mod_accuracy : accuracy, sizeof(accuracy))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    mod_status = mod300;
    fix_status_icons = original_fixes;
    return InstallGameHooks(hooks, ARRAYSIZE(hooks)) &&
           (mod300 || ApplyBytePatches(substitute, ARRAYSIZE(substitute)));
}

static uint8_t __fastcall SelectBattlePortrait(uint8_t *bar, void *edx, int id) {
    uint8_t result = original_select_portrait(bar, edx, id);
    /* Resetting Y alone leaves up to two frames of the old selection animation. */
    if (id == -1) *(int32_t *)(bar + BATTLE_PORTRAIT_INDEX_OFFSET) = -1;
    return result;
}

static bool ValidPortraitIndex(void) {
    static const uint8_t read[] = {0x8B, 0x81, 0xAC, 5, 0, 0, 0x85, 0xC0, 0x7C, 0x1E};
    return !memcmp((void *)BATTLE_PORTRAIT_INDEX_READ_ADDRESS, read, sizeof(read));
}

static void CloseBattleInput(uint8_t *menu) {
    uint8_t *panel = *(uint8_t **)(menu + BATTLE_COMMAND_MENU_OFFSET);
    uint8_t *bar = *(uint8_t **)(menu + BATTLE_PORTRAITS_OFFSET);
    if (menu[BATTLE_SUBMENU_ACTIVE_OFFSET]) {
        int index = *(int32_t *)(menu + BATTLE_SUBMENU_INDEX_OFFSET);
        if (index == 0) {
            /* A paused attack may otherwise restore its target cursor for the next actor. */
            *(int32_t *)(menu + BATTLE_TARGET_RESUME_OFFSET) = -1;
        } else if (index == 1 || index == 2) {
            unsigned list_offset = index == 1 ? BATTLE_ITEMS_MENU_OFFSET : BATTLE_SKILLS_MENU_OFFSET;
            unsigned prompt_offset = index == 1 ? BATTLE_ITEM_PROMPT_OFFSET : BATTLE_SKILL_PROMPT_OFFSET;
            uint8_t *list = *(uint8_t **)(menu + list_offset);
            uint8_t *prompt = *(uint8_t **)(list + prompt_offset);
            if (prompt[UI_OBJECT_VISIBLE_OFFSET]) ((ObjectFn)BATTLE_PROMPT_CLOSE_ADDRESS)(prompt);
        }
    }
    ((SelectActorFn)BATTLE_MENU_SELECT_ADDRESS)(menu, NULL, -1);
    ((ObjectFn)BATTLE_MENU_CLOSE_ADDRESS)(menu);
    menu[BATTLE_MENU_READY_OFFSET] = 0;
    /* The native close skips a panel still sliding in. OriginalFixes may be off. */
    int32_t *animation = (int32_t *)(panel + BATTLE_COMMAND_ANIMATION_OFFSET);
    if (*animation == 1) {
        *animation = 0;
        panel[UI_OBJECT_VISIBLE_OFFSET] = 0;
    }
    *(int32_t *)(bar + BATTLE_PORTRAIT_INDEX_OFFSET) = -1;
}

/* sub_424170 / sub_4241B0 share a circular buffer. Keep the read cursor
   and the relative order of everyone else, even when the queue wraps. */
static void RemoveReadySlot(int32_t *queue, int slot) {
    int capacity = queue[0], head = queue[6], count = queue[7];
    int32_t *slots = *(int32_t **)(queue + 1);
    if (!slots || capacity != 50 || head < 0 || head >= capacity || count <= 0 || count > capacity) return;
    int kept = 0;
    for (int i = 0; i < count; ++i) {
        int current = slots[(head + i) % capacity];
        if (current != slot) slots[(head + kept++) % capacity] = current;
    }
    queue[5] = (head + kept) % capacity;
    queue[7] = kept;
}

void __cdecl CancelLuanshenReady(const uint8_t *caster, int32_t *timer, int progress) {
    const int32_t *spell = *(const int32_t *const *)(caster + 0x848);
    /* The mod shares this setter call with other spells. */
    if (!spell || spell[0] != 455 || progress >= timer[1]) return;
    uint8_t *actor = (uint8_t *)timer - BATTLE_GAUGE_OFFSET;
    int slot = *(int32_t *)actor;
    int32_t *phase = (int32_t *)(actor + BATTLE_GAUGE_PHASE_OFFSET);
    if ((unsigned)slot >= BATTLE_ACTOR_COUNT || ((uint8_t *const *)BATTLE_ACTOR_TABLE_ADDRESS)[slot] != actor ||
        *(int32_t *)(actor + BATTLE_ACTOR_ROLE_OFFSET + 4) != 1 || *phase != 2002) return;

    uint8_t *battle = actor - BATTLE_ACTORS_OFFSET - slot * BATTLE_ACTOR_SIZE;
    RemoveReadySlot((int32_t *)(battle + BATTLE_READY_QUEUE_OFFSET), slot);
    RemoveReadySlot((int32_t *)(battle + BATTLE_INPUT_QUEUE_OFFSET), slot);
    battle[BATTLE_AI_PENDING_OFFSET + slot] = 0;
    *phase = 2001;
    int32_t *saved = (int32_t *)(battle + BATTLE_SAVED_SLOT_OFFSET);
    if (battle[BATTLE_SAVED_INPUT_OFFSET] && *saved == slot) *saved = -1;
    int32_t *input = (int32_t *)(battle + BATTLE_INPUT_SLOT_OFFSET);
    if (*input == slot) {
        *input = -1;
        battle[BATTLE_INPUT_ACTIVE_OFFSET] = 0;
        CloseBattleInput(*(uint8_t **)BATTLE_MENU_ADDRESS);
    }
}

bool InstallLuanshenCancelReady(bool mod300) {
    static const uint8_t gauge[] = {0xE8, 0x7A, 0x21, 0, 0, 0x8B, 0x44, 0x24, 0x1C};
    static const uint8_t mod_gauge[] = {0xE8, 0xF1, 0x21, 0, 0, 0x8B, 0x87, 0xC8, 0, 0, 0};
    static const uint8_t select[] = {0x56, 0x8B, 0xF1, 0x57, 0x8B, 0x7C, 0x24, 0x0C, 0x39, 0xBE, 0x9C, 5, 0, 0};
    static const uint8_t close[] = {0x56, 0x8B, 0xF1, 0x8B, 0x8E, 0xE8, 5, 0, 0, 0x8A, 0x81, 0x79, 5, 0, 0};
    static const uint8_t prompt[] = {0xC7, 0x81, 0x7C, 5, 0, 0, 2, 0, 0, 0};
    if (memcmp((void *)BATTLE_MENU_SELECT_ADDRESS, select, sizeof(select)) ||
        memcmp((void *)BATTLE_MENU_CLOSE_ADDRESS, close, sizeof(close)) ||
        memcmp((void *)BATTLE_PROMPT_CLOSE_ADDRESS, prompt, sizeof(prompt)) ||
        !ValidPortraitIndex()) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHook(mod300 ? MOD300_LUANSHEN_CALL_ADDRESS : BATTLE_LUANSHEN_CALL_ADDRESS,
                           mod300 ? mod_gauge : gauge, mod300 ? sizeof(mod_gauge) : sizeof(gauge),
                           (LPVOID)(uintptr_t)LuanshenGaugeHook, &g_original_luanshen_gauge);
}

static void UpdateBattleSpeed(uint8_t *actor) {
    /* Mirror the three rates in sub_41F2B0 without resetting gauge progress or modifiers. */
    int32_t speed = *(int32_t *)(actor + 0x894);
    int32_t *timer = (int32_t *)(actor + BATTLE_GAUGE_OFFSET);
    timer[2] = 1100 + 8 * speed;
    timer[5] = timer[8] = 1100 + 4 * speed;
}

static int __fastcall ClearBattleStatus(void *object) {
    if ((uintptr_t)_ReturnAddress() == BATTLE_PARTY_INIT_CALL_ADDRESS + 5)
        UpdateBattleSpeed(object);
    return original_clear_status(object);
}

bool InstallBattleSpeedFix(void) {
    static const uint8_t init_call[] = {0xE8, 0xC3, 0x0A, 0xFE, 0xFF};
    static const uint8_t clear[] = {0x57, 0x8D, 0xB9, 0x34, 0x0A, 0, 0};
    if (memcmp((void *)BATTLE_PARTY_INIT_CALL_ADDRESS, init_call, sizeof(init_call))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHook(BATTLE_CLEAR_STATUS_ADDRESS, clear, sizeof(clear),
                           (LPVOID)(uintptr_t)ClearBattleStatus, (LPVOID *)&original_clear_status);
}

/* Original 0x4393C0 clears AL even after removing an item. The event already
   loops over the requested count, so stop at the first nonempty stack. */
static uint8_t DebitEventItem(void *bag, int id, FindStackFn find, DebitStackFn debit) {
    static const int categories[] = {5, 4, 3, 2, 0, 1};
    for (size_t i = 0; i < ARRAYSIZE(categories); ++i) {
        int slot, count;
        if (find(bag, NULL, id, &slot, &count, categories[i]) && count > 0) {
            debit(bag, NULL, id, 1, categories[i]);
            return 1;
        }
    }
    return 0;
}

static uint8_t __fastcall RemoveItem(void *bag, void *edx, int id) {
    if ((uintptr_t)_ReturnAddress() != EVENT_ITEM_DEBIT_CALL_ADDRESS + 5)
        return original_remove_item(bag, edx, id);
    return DebitEventItem(bag, id, (FindStackFn)INVENTORY_FIND_ADDRESS, (DebitStackFn)INVENTORY_DEBIT_ADDRESS);
}

/* Only settle the equipped stone's own spell. The native routine increments
   proficiency (capped at 100), removes the temporary skills and clears +720,
   so the later recovery/death path cannot credit it twice. */
static bool IsCastSummon(int group, int spell, const int32_t *misc) {
    if (!misc || group < 1 || group > 5 || spell <= 0) return false;
    const int32_t *pair = misc + 0x130 / 4 + 2 * group;
    return spell == pair[0] || spell == pair[1];
}

void __cdecl FinishCastSummon(uint8_t *actor) {
    int group = *(int32_t *)(actor + 0x720);
    const int32_t *spell = *(const int32_t **)(actor + 0x848);
    const int32_t **info = *(const int32_t ***)MISC_INFO_ADDRESS;
    if (spell && info && IsCastSummon(group, spell[0], info[1]))
        ((void (__fastcall *)(void *))SUMMON_FINISH_ADDRESS)(actor);
}

bool InstallSummonProficiency(void) {
    static const uint8_t cast[] = {0xC6, 5, 0xDC, 0x96, 0x46, 0, 1, 0x6A, 0, 0x6A, 0};
    static const uint8_t finish[] = {0x51, 0x56, 0x8B, 0xF1, 0x33, 0xC0, 0x8B, 0x8E, 0x20, 7, 0, 0,
                                     0x88, 0x44, 0x24, 7, 0x3B, 0xC8, 0x0F, 0x84, 0xC4, 0, 0, 0};
    static const uint8_t reset[] = {0xC7, 0x86, 0x20, 7, 0, 0, 0, 0, 0, 0};
    if (memcmp((void *)SUMMON_FINISH_ADDRESS, finish, sizeof(finish)) ||
        memcmp((void *)SUMMON_RESET_ADDRESS, reset, sizeof(reset))) return false;
    return InstallGameHook(SUMMON_CAST_ADDRESS, cast, sizeof(cast),
                           (LPVOID)(uintptr_t)SummonCastHook, &g_original_summon_cast);
}

static int __fastcall HealAmount(void *object, void *edx, void *caster, const int32_t *target,
                                 const int32_t *skill, int hp) {
    if (skill[0] != 382) return original_heal_amount(object, edx, caster, target, skill, hp);
    /* Use the installed skill table. Only bypass healing suppression and
       reversal, retaining the original game's percentage and flat bonus. */
    int maximum = target[(hp ? 0x2C : 0x34) / 4];
    int64_t amount = (int64_t)maximum * skill[0x40 / 4] / 100 + skill[0x4C / 4];
    if (amount <= 0) return 0;
    return amount > INT32_MAX ? -INT32_MAX : -(int)amount;
}

bool InstallSummonHeal(void) {
    static const uint8_t heal[] = {0x8A, 0x44, 0x24, 0x10, 0x53, 0x56, 0x57, 0x84, 0xC0, 0x74, 0x11};
    return InstallGameHook(HEAL_AMOUNT_ADDRESS, heal, sizeof(heal),
                           (LPVOID)(uintptr_t)HealAmount, (LPVOID *)&original_heal_amount);
}

static uint8_t __fastcall ReadBattleCommand(void *menu, void *edx, int32_t *command) {
    uint8_t ready = original_read_command(menu, edx, command);
    if (!ready || command[0] != 7) return ready;

    /* sub_423A00 copies 57 dwords. The native reader leaves the last one
       uninitialized, but sub_420310 uses it as the inventory category. */
    static const int32_t categories[] = {5, 4, 2, 0};
    const uint8_t *items = *(const uint8_t *const *)((uint8_t *)menu + 0x5E4);
    command[56] = -1;
    if (items && *(const int32_t *)(items + 0x5F0) == command[53]) {
        uint32_t tab = *(const uint32_t *)(items + 0x5F8);
        if (tab < sizeof(categories) / sizeof(categories[0])) command[56] = categories[tab];
    }
    return ready;
}

static void RefreshEnemyTargets(uint8_t *actor) {
    /* The dispatcher sends actions 1..3 to the attack path and 7 to the item path. */
    int action = *(int32_t *)(actor + 0xCF0);
    if (action < 1 || action > 3 || *(int32_t *)(actor + 0x850) != 0) return;

    const int32_t *skill = *(const int32_t *const *)(actor + 0x848);
    int primary = *(int32_t *)(actor + 0x7A0);
    if (!skill || primary < 0 || primary >= 16) return;
    int type = skill[6], side = skill[8], area = skill[9];
    if ((type != 1 && type != 2 && type != 4) || side != 0 || area < 1 || area > 3) return;

    /* Reuse the original row/column/party lookup without rolling another primary target.
       A zero count lets the native action check handle an empty area as usual. */
    CollectTargetsFn collect = (CollectTargetsFn)BATTLE_COLLECT_TARGETS_ADDRESS;
    *(int32_t *)(actor + 0xC8) = collect(primary, side, area, 16, (int32_t *)(actor + 0x88));
}

static uint8_t __fastcall CheckBattleAction(void *actor) {
    /* The original check may replace the skill if all its old targets have died. */
    RefreshEnemyTargets(actor);
    return original_action_check(actor);
}

static void CenterSkillHighlight(uint8_t *data, size_t size) {
    static const uint16_t original_x[] = {0, 0, 1, 2, 2, 1};
    static const uint16_t centered_x[] = {0, 1, 2, 2, 1, 0};
    uint16_t *positions[ARRAYSIZE(original_x)];
    if (!data || size < 50 || memcmp(data, "SF2", 3) || data[11] ||
        *(const uint16_t *)(data + 20) != 6 || *(const uint16_t *)(data + 30) != 6) return;
    for (unsigned i = 0; i < ARRAYSIZE(positions); ++i) {
        const uint8_t *frame = Sf2Entry(data, size, 22, i, 100, NULL);
        const uint8_t *layer = Sf2Entry(data, size, 32, i, 16, NULL);
        if (!frame || !layer || *(const uint16_t *)(frame + 84) != 1 ||
            *(const uint16_t *)(frame + 94) != i || *(const uint16_t *)(frame + 96) != original_x[i] ||
            *(const uint16_t *)(frame + 98) || *(const uint32_t *)(layer + 12) ||
            *(const uint32_t *)(layer + 4) != 226u - 2u * centered_x[i] ||
            *(const uint32_t *)(layer + 8) != 24) return;
        positions[i] = (uint16_t *)(data + (frame - data) + 96);
    }
    for (unsigned i = 0; i < ARRAYSIZE(positions); ++i) *positions[i] = centered_x[i];
}

static void __fastcall InitSf2(uint8_t *resource, void *edx, uint8_t *block) {
    size_t size = *(const uint32_t *)(resource + BATTLE_SF2_SIZE_OFFSET);
    const char *path = (const char *)resource + BATTLE_SF2_PATH_OFFSET;
    bool highlight = (!_stricmp(path, "Menus\\MEN5002.SF2") || !_stricmp(path, "Fight\\ITF\\ITF500.SF2")) &&
                     block && size >= 50;
    /* Decompression replaces the cached block but leaves the resource's packed size unchanged. */
    if (highlight && size >= 17092 && block[11] == 111) size = *(const uint32_t *)(block + 17084);
    original_sf2_init(resource, edx, block);
    if (highlight && resource[BATTLE_SF2_LOADED_OFFSET])
        CenterSkillHighlight(*(uint8_t **)(resource + BATTLE_SF2_HEADER_OFFSET), size);
}

bool InstallOriginalFixes(bool mod300) {
    static const uint8_t portrait[] = {0x51, 0x8B, 0x91, 0xB8, 5, 0, 0, 0x56, 0x8B, 0x74, 0x24, 0x0C};
    static const uint8_t sf2_init[] = {0x51, 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x10, 0x56, 0x85, 0xED};
    static const uint8_t load_expected[] = {0x3D, 0x80, 0x1A, 0x00, 0x00};
    static const uint8_t load_replacement[] = {0x3D, 0xD0, 0x1D, 0x00, 0x00};
    static const uint8_t exit_action_expected[] = {0xC6, 0x44, 0x24, 0x17, 1};
    static const uint8_t exit_action_replacement[] = {0xC6, 0x44, 0x24, 0x17, 2};
    static const uint8_t selection[] = {0x89, 0xBE, 0xF0, 0x05, 0, 0};
    static const uint8_t lookup[] = {0xE8, 0x8C, 0x10, 0x02, 0};
    static const uint8_t item_result[] = {0x8B, 0xF0, 0x8B, 0x54, 0x24, 0x10};
    static const uint8_t read_command[] = {0x8A, 0x81, 0xA4, 0x05, 0, 0, 0x84, 0xC0};
    static const uint8_t copy_command[] = {0x8D, 0xBB, 0xFC, 0x0C, 0, 0, 0xB9, 0x39, 0, 0, 0,
                                           0x8B, 0xF5, 0x33, 0xC0, 0xF3, 0xA5};
    static const uint8_t item_search[] = {0xE8, 0x1C, 0x6A, 0x01, 0, 0x8B, 0x86, 0xC8, 0, 0, 0};
    static const uint8_t item_debit[] = {0x8B, 0x86, 0xDC, 0x0D, 0, 0, 0x8B, 0x8E, 0xD0, 0x0D, 0, 0,
                                         0x8B, 0x15, 0x48, 0x1C, 0x8E, 0, 0x50, 0x6A, 1, 0x51,
                                         0x8B, 0x8A, 0x90, 0, 0, 0, 0xE8, 0x4F, 0x90, 1, 0};
    static const uint8_t set_name[] = {0x56, 0x57, 0x8B, 0x3D, 0xBC, 0xF3, 0x46, 0};
    static const uint8_t layer_name[] = {0xE8, 0x51, 0x8D, 0xFF, 0xFF};
    static const uint8_t restore_map[] = {0x6A, 0xFF, 0x68, 0x7B, 0xFF, 0x45, 0};
    static const uint8_t close[] = {0x88, 0x9E, 0x79, 0x05, 0, 0};
    static const uint8_t confirm_call[] = {0xE8, 0xC9, 0x3B, 0x01, 0, 0x83, 0xF8, 1};
    static const uint8_t recover[] = {0x8A, 0x44, 0x24, 0x13, 0x5F, 0x3A, 0xC3, 0x5D, 0x74, 0x4B};
    static const uint8_t confirm[] = {0x8B, 0x81, 0xB0, 0x05, 0, 0};
    static const uint8_t spell[] = {0x83, 0xEC, 0x5C, 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x68};
    static const uint8_t actor_tick[] = {0x56, 0x8B, 0xF1, 0x57, 0x6A, 0x09, 0x8B, 0x86, 0xA4, 0x0B, 0, 0};
    static const uint8_t refresh[] = {0xA0, 0xFC, 0xFD, 0x89, 0, 0x83, 0xEC, 0x18, 0x84, 0xC0};
    static const uint8_t action_check[] = {0x83, 0xEC, 0x08, 0x53, 0x55, 0x57, 0x8B, 0xF9};
    static const uint8_t collect[] = {0x51, 0x8B, 0x44, 0x24, 0x08, 0x53, 0x55, 0x56, 0x85, 0xC0};
    static const uint8_t spell_roll[] = {0x8B, 0x47, 0x44, 0x85, 0xC0, 0x75, 0x1B, 0x84, 0xC9, 0x74, 0x17};
    static const uint8_t damage_text[] = {0x8B, 0x0D, 0x14, 0x24, 0x8E, 0, 0xE8, 0xE3, 0x57, 2, 0};
    static const uint8_t spear[] = {0x8B, 0x8F, 0xE8, 0x01, 0, 0, 0x5F, 0x89, 0x4E, 0x44};
    static const uint8_t spear_flag[] = {0xC6, 0x46, 0x48, 0x01};
    static const uint8_t cache[] = {0x8D, 0x86, 0xA0, 5, 0, 0, 0x2B, 0xD6, 0xC7, 0x44, 0x24, 0x10, 8, 0, 0, 0};
    static const uint8_t commit[] = {0x8B, 0xCE, 0xE8, 0xD0, 0, 0, 0};
    static const uint8_t role_write[] = {0x89, 0x94, 0x39, 0x88, 0, 0, 0};
    static const uint8_t event_debit[] = {0xE8, 0xDD, 0xAC, 2, 0, 0x8B, 0x4E, 8};
    static const uint8_t remove_item[] = {0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C, 0x6A, 5, 0x6A, 1, 0x8B, 0xF1, 0x57};
    static const uint8_t find_stack[] = {0x8B, 0x44, 0x24, 0x10, 0x53, 0x56, 0x8B, 0xF1, 0x50, 0x32, 0xDB};

    static const PatchSite byte_patches[] = {
        PATCH_SITE(SAVE_ROLE_LIMIT_ADDRESS, load_expected, load_replacement),
        {INN_EXIT_ACTION_ADDRESS, exit_action_expected, exit_action_replacement, sizeof(exit_action_expected), false},
    };
    const CastleHook shared[] = {
        CASTLE_HOOK(BATTLE_PORTRAIT_SELECT_ADDRESS, portrait, SelectBattlePortrait, &original_select_portrait),
        CASTLE_HOOK(SF2_INIT_ADDRESS, sf2_init, InitSf2, &original_sf2_init),
        CASTLE_HOOK(MAP_SET_NAME_ADDRESS, set_name, SetMapName, &original_set_name),
        CASTLE_HOOK(MAP_SAVE_FILE_ADDRESS, kMapSaveFileEntry, SaveMapLayer, &original_save_file),
        CASTLE_HOOK(MAP_RESTORE_ADDRESS, restore_map, RestoreMapLayer, &original_restore_map),
        CASTLE_HOOK(FIELD_SPELL_FUNCTION_ADDRESS, spell, CastFieldSpell, &original_field_spell),
        CASTLE_HOOK(BATTLE_ACTOR_TICK_ADDRESS, actor_tick, TickBattleActor, &original_actor_tick),
        CASTLE_HOOK(BATTLE_ITEM_RESULT_ADDRESS, item_result, BattleItemResultHook, &g_original_item_result),
        CASTLE_HOOK(BATTLE_COMMAND_READ_ADDRESS, read_command, ReadBattleCommand, &original_read_command),
        CASTLE_HOOK(BATTLE_ITEM_SEARCH_CALL_ADDRESS, item_search, BattleItemSearchHook, &g_original_item_search),
    };
    /* The mod owns its save layout, shop, inn, targeting, damage calculation
       and the two menu/inventory paths below. Never overlay the vanilla hooks. */
    const CastleHook vanilla[] = {
        CASTLE_HOOK(RESISTANCE_CONFIRM_ADDRESS, commit, ResistanceConfirmHook, &g_original_resistance_confirm),
        CASTLE_HOOK(INVENTORY_DEBIT_ONE_ADDRESS, remove_item, RemoveItem, &original_remove_item),
        CASTLE_HOOK(INN_RECOVERY_ADDRESS, recover, InnRecoveryHook, &g_original_inn_recovery),
        CASTLE_HOOK(SHOP_CONFIRM_FUNCTION_ADDRESS, confirm, ConfirmShopQuantity, &original_confirm),
        CASTLE_HOOK(BATTLE_ACTION_CHECK_ADDRESS, action_check, CheckBattleAction, &original_action_check),
        CASTLE_HOOK(BATTLE_SPELL_ROLL_ADDRESS, spell_roll, BattleSpellRollHook, &g_original_spell_roll),
        CASTLE_HOOK(BATTLE_DAMAGE_TEXT_ADDRESS, damage_text, BattleDamageTextHook, &g_original_damage_text),
        CASTLE_HOOK(SPEAR_RESULT_ADDRESS, spear, SpearResultHook, &g_original_spear_result),
    };

    /* Validate and prepare the full group before changing game code. */
    uintptr_t refresh_address = mod300 ? MOD300_EFFECT_REFRESH_ADDRESS : BATTLE_EFFECT_REFRESH_ADDRESS;
    if (!ValidPortraitIndex() ||
        memcmp((void *)BATTLE_ITEM_SELECTION_ADDRESS, selection, sizeof(selection)) ||
        memcmp((void *)BATTLE_ITEM_LOOKUP_ADDRESS, lookup, sizeof(lookup)) ||
        memcmp((void *)BATTLE_COMMAND_COPY_ADDRESS, copy_command, sizeof(copy_command)) ||
        memcmp((void *)BATTLE_ITEM_DEBIT_ADDRESS, item_debit, sizeof(item_debit)) ||
        memcmp((void *)MAP_LAYER_NAME_CALL_ADDRESS, layer_name, sizeof(layer_name)) ||
        memcmp((void *)refresh_address, refresh, sizeof(refresh))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    if (mod300) return InstallGameHooks(shared, ARRAYSIZE(shared));

    if (!ValidateBytePatches(kOfflineFixSites, ARRAYSIZE(kOfflineFixSites)) ||
        !ValidateBytePatches(byte_patches, ARRAYSIZE(byte_patches)) ||
        memcmp((void *)RESISTANCE_CACHE_ADDRESS, cache, sizeof(cache)) ||
        memcmp((void *)(RESISTANCE_CONFIRM_ADDRESS - sizeof(role_write)), role_write, sizeof(role_write)) ||
        memcmp((void *)EVENT_ITEM_DEBIT_CALL_ADDRESS, event_debit, sizeof(event_debit)) ||
        memcmp((void *)INVENTORY_FIND_ADDRESS, find_stack, sizeof(find_stack)) ||
        memcmp((void *)INVENTORY_DEBIT_ADDRESS, kInventoryDebitEntry, sizeof(kInventoryDebitEntry)) ||
        memcmp((void *)INN_CLOSE_ADDRESS, close, sizeof(close)) ||
        memcmp((void *)SHOP_CONFIRM_CALL_ADDRESS, confirm_call, sizeof(confirm_call)) ||
        memcmp((void *)BATTLE_COLLECT_TARGETS_ADDRESS, collect, sizeof(collect)) ||
        memcmp((void *)(SPEAR_RESULT_ADDRESS - sizeof(spear_flag)), spear_flag, sizeof(spear_flag))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHooks(shared, ARRAYSIZE(shared)) &&
           InstallGameHooks(vanilla, ARRAYSIZE(vanilla)) &&
           ApplyBytePatches(kOfflineFixSites, ARRAYSIZE(kOfflineFixSites)) &&
           ApplyBytePatches(byte_patches, ARRAYSIZE(byte_patches));
}
