#include "runtime_patch.h"
#include "../castle_addresses.h"

#include <intrin.h>
#include <string.h>

/* The menu owns [610h, 778h). Party IDs are independent of party slots:
   the mod also has playable IDs 9 and 11, and both versions have two Binglis. */
enum {
    SKILL_ACTOR = 0x57C, SKILL_PAGE = 0x580, SKILL_ROW = 0x588, SKILL_COUNT = 0x58C,
    SKILL_IDS = 0x610, SKILL_TABS = 0x780, SKILL_FILTER = 0x78E,
    TAB_SPRITE = 0x564, TAB_INDEX = 0x584,
    SKILL_CAPACITY = (0x778 - SKILL_IDS) / 4, SKILL_ACTORS = 11
};

typedef struct {
    uint32_t tab;
    int32_t recent[2][SKILL_CAPACITY];
} SkillHistory;

/* One game process, across battles and save loads. Never serialized. */
static SkillHistory histories[SKILL_ACTORS];
static int (__fastcall *original_skill_build)(void *);
static uint8_t (__fastcall *original_skill_result)(void *, void *, int32_t *);
void *g_original_skill_list;
void BattleSkillListHook(void);

static unsigned SkillActor(const uint8_t *menu) {
    unsigned id = *(const uint32_t *)(menu + SKILL_ACTOR);
    return id <= SKILL_ACTORS ? id : 0;
}

static void SelectSkillTab(uint8_t *menu, uintptr_t caller) {
    unsigned actor = SkillActor(menu);
    uint8_t *tabs = *(uint8_t **)(menu + SKILL_TABS);
    if (!actor || !tabs) return;
    SkillHistory *history = &histories[actor - 1];
    uint32_t *tab = (uint32_t *)(tabs + TAB_INDEX);
    if (caller == BATTLE_SKILL_OPEN_CALL_ADDRESS + 5) {
        /* The first build probes the tab. Let the native second pass switch
           away from an empty tab without losing the user's preference. */
        *(int32_t *)(menu + SKILL_PAGE) = 0;
        *(int32_t *)(menu + SKILL_ROW) = 0;
        if (*tab == history->tab) return;
        *tab = history->tab;
        typedef void (__fastcall *FrameFn)(void *, void *, int);
        void *sprite = *(void **)(tabs + TAB_SPRITE);
        if (sprite) ((FrameFn)BATTLE_SKILL_TAB_FRAME_ADDRESS)(sprite, NULL, history->tab);
    } else if (caller == BATTLE_SKILL_TAB_CALL_ADDRESS + 5 && *tab < 2) {
        history->tab = *tab;
    }
}

static int __fastcall BuildSkillMenu(void *menu) {
    SelectSkillTab(menu, (uintptr_t)_ReturnAddress());
    return original_skill_build(menu);
}

void __cdecl OrderBattleSkills(uint8_t *menu) {
    unsigned actor = SkillActor(menu);
    unsigned tab = menu[SKILL_FILTER];
    unsigned count = *(const uint32_t *)(menu + SKILL_COUNT);
    if (!actor || tab >= 2 || count < 2 || count > SKILL_CAPACITY) return;
    const int32_t *recent = histories[actor - 1].recent[tab];
    int32_t *ids = (int32_t *)(menu + SKILL_IDS);
    /* Only move entries already present in this build. Newly learned skills
       keep their native order and an older save cannot acquire missing IDs. */
    unsigned front = 0;
    for (unsigned i = 0; i < SKILL_CAPACITY && recent[i] && front < count; ++i) {
        unsigned j = front;
        while (j < count && ids[j] != recent[i]) ++j;
        if (j == count) continue;
        int32_t id = ids[j];
        memmove(ids + front + 1, ids + front, (j - front) * sizeof(*ids));
        ids[front++] = id;
    }
}

static bool TemporarySkill(int32_t id) {
    const int32_t *const *info = *(const int32_t *const *const *)MISC_INFO_ADDRESS;
    if (!info || !info[1]) return false;
    const int32_t *summons = info[1] + 0x138 / 4;
    for (int i = 0; i < 10; ++i)
        if (id == summons[i]) return true;
    return false;
}

static uint8_t __fastcall ReadSkillResult(void *object, void *edx, int32_t *command) {
    uint8_t ready = original_skill_result(object, edx, command);
    /* A cancelled menu can also return ready, with stale actor and skill IDs. */
    if (!ready || !*(const uint8_t *)command || command[23] != 2) return ready;
    const uint8_t *menu = object;
    unsigned actor = SkillActor(menu);
    unsigned tab = menu[SKILL_FILTER];
    unsigned count = *(const uint32_t *)(menu + SKILL_COUNT);
    int32_t id = command[24];
    if (!actor || (unsigned)command[1] != actor || tab >= 2 || count > SKILL_CAPACITY ||
        id <= 0 || id == 490 || TemporarySkill(id)) return ready;
    const int32_t *ids = (const int32_t *)(menu + SKILL_IDS);
    unsigned row = 0;
    while (row < count && ids[row] != id) ++row;
    if (row == count) return ready;

    /* Only a tab click changes the preference. This list may have been
       selected automatically because the preferred tab was empty. */
    int32_t *recent = histories[actor - 1].recent[tab];
    if (recent[0] == id) return ready;
    unsigned pos = 0;
    while (pos + 1 < SKILL_CAPACITY && recent[pos] && recent[pos] != id) ++pos;
    memmove(recent + 1, recent, pos * sizeof(*recent));
    recent[0] = id;
    return ready;
}

/* The mod's only caller next resolves random spells. Leave that call intact,
   but suppress the separate in-place rotation of the actor's learned list. */
static void __cdecl SkipModSkillReorder(void) {}

bool InstallBattleSkills(bool mod300) {
    static const uint8_t build[] = {0x83, 0xEC, 0x18, 0x53, 0x83, 0xC8, 0xFF, 0x55, 0x56};
    static const uint8_t open[] = {0xE8, 0x11, 0xF9, 0xFF, 0xFF, 0x39, 0x9E, 0x8C, 5, 0, 0};
    static const uint8_t tab[] = {0xE8, 0xA7, 3, 0, 0, 0x83, 0xC5, 4, 0x47};
    static const uint8_t frame[] = {0x56, 0x8B, 0xF1, 0x8A, 0x46, 8, 0x84, 0xC0, 0x74, 0x20};
    static const uint8_t list[] = {0x8B, 0x86, 0x8C, 5, 0, 0, 0x8B, 0xC8, 0x81, 0xE1, 7, 0, 0, 0x80};
    static const uint8_t selection[] = {
        0x8B, 0x86, 0x80, 5, 0, 0, 0x8B, 0x8E, 0x88, 5, 0, 0, 0x8D, 0x14, 0xC1,
        0x8B, 0x0D, 0x48, 0x1C, 0x8E, 0, 0x8B, 0xAC, 0x96, 0x10, 6, 0, 0,
    };
    static const uint8_t result[] = {0x8A, 0x81, 0x9C, 5, 0, 0, 0x84, 0xC0, 0x75, 5, 0x32, 0xC0, 0xC2, 4, 0};
    static const uint8_t mod_call[] = {0xE8, 0x71, 0x80, 0, 0, 0xE8, 0xBD, 0x3F, 0x56, 0};
    static const uint8_t mod_reorder[] = {
        0x57, 0x8B, 0x15, 0xB4, 1, 0x8A, 0, 0x8B, 0x4A, 4, 0x33, 0xD2, 0x3B, 0xAC, 0x91, 0x38, 1, 0, 0,
        0x74, 0x23, 0x42, 0x83, 0xFA, 0x0A, 0x7C, 0xF1, 0x8D, 0xBB, 0xF4, 8, 0, 0, 0x33, 0xD2, 0x8B, 0xC5,
        0x8B, 0xC8, 0x8B, 0x44, 0x97, 4, 0x3B, 0xC5, 0x89, 0x4C, 0x97, 4, 0x74, 5, 0x42, 0x3B, 0x17, 0x7C,
        0xED, 0x5F, 0xC3,
    };
    const CastleHook hooks[] = {
        CASTLE_HOOK(BATTLE_SKILL_BUILD_ADDRESS, build, BuildSkillMenu, &original_skill_build),
        CASTLE_HOOK(BATTLE_SKILL_LIST_ADDRESS, list, BattleSkillListHook, &g_original_skill_list),
        CASTLE_HOOK(mod300 ? MOD300_SKILL_RESULT_ADDRESS : BATTLE_SKILL_RESULT_ADDRESS,
                    result, ReadSkillResult, &original_skill_result),
        CASTLE_HOOK(MOD300_SKILL_REORDER_ADDRESS, mod_reorder, SkipModSkillReorder, NULL),
    };
    size_t count = ARRAYSIZE(hooks) - (mod300 ? 0 : 1);
    if (memcmp((void *)BATTLE_SKILL_OPEN_CALL_ADDRESS, open, sizeof(open)) ||
        memcmp((void *)BATTLE_SKILL_TAB_CALL_ADDRESS, tab, sizeof(tab)) ||
        memcmp((void *)BATTLE_SKILL_TAB_FRAME_ADDRESS, frame, sizeof(frame)) ||
        memcmp((void *)BATTLE_SKILL_SELECTION_ADDRESS, selection, sizeof(selection)) ||
        (mod300 && memcmp((void *)MOD300_SKILL_REORDER_CALL_ADDRESS, mod_call, sizeof(mod_call)))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHooks(hooks, count);
}
