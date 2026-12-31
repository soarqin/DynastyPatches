#include "runtime_patch.h"

#include <intrin.h>
#include <string.h>

static bool extended_slots;
static bool page_changed;
static UINT pending_key, menu_key;
static int (__fastcall *original_prompt)(void *);

void QueueMenuKey(UINT key) {
    pending_key = key;
    if (!key) menu_key = 0;
}

/* Expire unused input at the next logic update, not on render-only frames. */
void BeginMenuInput(void) {
    page_changed = false;
    menu_key = pending_key;
    pending_key = 0;
}

typedef struct {
    uintptr_t prev, next;
    unsigned page, count;
    uint8_t prev_guard[2], next_guard[2];
} PageButtons;

static const PageButtons lists[] = {
    {BATTLE_SKILL_PREV, BATTLE_SKILL_NEXT, 0x580, 0x584},
    {BATTLE_ITEM_PREV, BATTLE_ITEM_NEXT, 0x604, 0x600},
    {FIELD_SKILL_PREV, FIELD_SKILL_NEXT, 0x5EC, 0x5F0},
    {FIELD_ITEM_PREV, FIELD_ITEM_NEXT, 0x5A0, 0x59C, {0x7E, 0x3F}, {0x7D, 0x3A}},
    {EQUIPMENT_PREV, EQUIPMENT_NEXT, 0x590, 0x594, {0x7E, 0x43}, {0x7D, 0x43}},
    {SHOP_SELL_PREV, SHOP_SELL_NEXT, 0x5C4, 0x5C0, {0x7E, 0x41}, {0x7D, 0x3F}},
    {SHOP_BUY_PREV, SHOP_BUY_NEXT, 0x5D4, 0x5D0, {0x7E, 0x44}, {0x7D, 0x3F}},
    {CRAFT_FIRST_PREV, CRAFT_FIRST_NEXT, 0x5AC, 0x5A8, {0x7E, 0x43}, {0x7D, 0x43}},
    {CRAFT_SECOND_PREV, CRAFT_SECOND_NEXT, 0x5C0, 0x5BC, {0x7E, 0x43}, {0x7D, 0x3E}},
    {SAVE_LIST_PREV, SAVE_LIST_NEXT, 0x598, 0},
};

static int SavePageCount(void) {
    if (extended_slots) return 25;
    const uint8_t *const *misc = *(const uint8_t *const *const *)MISC_INFO_ADDRESS;
    int count = 0;
    if (misc && misc[1]) memcpy(&count, misc[1] + 0x3C2, sizeof(count));
    return count;
}

static bool ActiveList(const PageButtons *list, const uint8_t *menu, bool mouse) {
    if (list->prev == CRAFT_FIRST_PREV || list->prev == CRAFT_SECOND_PREV) {
        const uint8_t *second = *(const uint8_t *const *)(menu + REFINE_SECOND_LIST_OFFSET);
        return second && (second[UI_OBJECT_VISIBLE_OFFSET] != 0) == (list->prev == CRAFT_SECOND_PREV);
    }
    if (list->prev == SHOP_BUY_PREV || list->prev == SHOP_SELL_PREV) {
        if (*(const int32_t *)(menu + SHOP_ANIMATION_OFFSET)) return false;
        if (mouse) return true;
        POINT cursor;
        bool sell = GetCursorPos(&cursor) && cursor.x >= 420;
        return sell == (list->prev == SHOP_SELL_PREV);
    }
    if (list->prev == SAVE_LIST_PREV && *(const int32_t *)(menu + 0x580)) return false;
    return true;
}

static int PageInput(const PageButtons *list, uint8_t *menu, uint8_t *button, bool back, int click) {
    int step = list->count ? 1 : 4;
    int count = list->count ? *(int32_t *)(menu + list->count) : SavePageCount();
    int32_t *offset = (int32_t *)(menu + list->page);
    int page = *offset / step;
    if (count < 2 || count > INT32_MAX / step || *offset < 0 || *offset % step || page >= count)
        return 0;
    bool wrap = back ? page == 0 : page == count - 1;
    if (wrap && button) {
        uint8_t *sprite = *(uint8_t **)(button + UI_BUTTON_SPRITE_OFFSET);
        if (sprite && *(int32_t *)(sprite + UI_SPRITE_PLAY_MODE_OFFSET) == 3) PlayUiSprite(sprite);
    }
    UINT key = back ? 'Z' : 'X';
    if (page_changed || (!click && menu_key != key) || !ActiveList(list, menu, click == 2))
        return 0;

    /* The caller immediately subtracts/adds one step before rebuilding the list. */
    if (wrap) *offset = back ? count * step : -step;
    page_changed = true;
    menu_key = 0;
    return 2;
}

static bool TabShortcut(uint8_t *menu, void *button, uintptr_t call) {
    if (call != BATTLE_SKILL_TAB_INPUT && call != FIELD_SKILL_TAB_INPUT) return false;
    bool field = call == FIELD_SKILL_TAB_INPUT;
    const uint8_t *tabs = *(const uint8_t *const *)(menu + (field ? 0x5E4 : 0x780));
    if (!tabs || !button) return false;
    unsigned current = *(const uint32_t *)(tabs + 0x584);
    if (current >= 2 || *(void *const *)(tabs + 0x57C + (1 - current) * 4) != button)
        return false;
    if (field) *(int32_t *)(menu + 0x5F4) = 0;
    return true;
}

int ApplyMenuShortcut(uintptr_t call, void *button, uint8_t *menu, int click) {
    if (click) menu_key = 0;
    if (!menu || (click && click != 2)) return click;
    if (menu_key == VK_TAB && TabShortcut(menu, button, call)) {
        menu_key = 0;
        return 2;
    }
    for (size_t i = 0; i < ARRAYSIZE(lists); ++i) {
        const PageButtons *list = &lists[i];
        if (call == list->prev || call == list->next)
            return PageInput(list, menu, button, call == list->prev, click);
    }
    return click;
}

static const uintptr_t use_prompts[] = {
    BATTLE_ITEM_PROMPT, BATTLE_SKILL_PROMPT, FIELD_ITEM_PROMPT, FIELD_SKILL_PROMPT,
};

static int OpenPrompt(uint8_t *prompt, uintptr_t call) {
    for (size_t i = 0; i < ARRAYSIZE(use_prompts); ++i) {
        if (use_prompts[i] == call) {
            /* The menu stores its selected row after this call. Its next
               update will consume the answer and run normal target selection. */
            *(int32_t *)(prompt + 0x590) = 1;
            return 1;
        }
    }
    return original_prompt(prompt);
}

static int __fastcall RuntimePrompt(uint8_t *prompt) {
    return OpenPrompt(prompt, (uintptr_t)_ReturnAddress() - 5);
}

static bool ButtonCall(uintptr_t call) {
    static const uint8_t check[] = {0x83, 0xF8, 2};
    return CallsFunction(call, UI_CLICK_FUNCTION_ADDRESS) && !memcmp((void *)(call + 5), check, sizeof(check));
}

static bool InstallSkipConfirm(void) {
    extern const uint8_t UseAnswerReady[8];
    static const uint8_t open[] = {0xB8, 1, 0, 0, 0, 0xC7, 0x81, 0xA8, 5, 0, 0, 5, 0, 0, 0};
    static const uint8_t visible[] = {0x8A, 0x81, 0x79, 5, 0, 0, 0x84, 0xC0};
    static const PatchSite tests[] = {
        {BATTLE_ITEM_PROMPT_TEST, visible, UseAnswerReady, sizeof(visible)},
        {BATTLE_SKILL_PROMPT_TEST, visible, UseAnswerReady, sizeof(visible)},
        {FIELD_ITEM_PROMPT_TEST, visible, UseAnswerReady, sizeof(visible)},
        {FIELD_SKILL_PROMPT_TEST, visible, UseAnswerReady, sizeof(visible)},
    };
    if (memcmp((void *)CONFIRM_RESULT_ADDRESS, kConfirmResultEntry, sizeof(kConfirmResultEntry))) goto mismatch;
    for (size_t i = 0; i < ARRAYSIZE(use_prompts); ++i)
        if (!CallsFunction(use_prompts[i], CONFIRM_OPEN_ADDRESS)) goto mismatch;
    return ValidateBytePatches(tests, ARRAYSIZE(tests)) &&
           InstallGameHook(CONFIRM_OPEN_ADDRESS, open, sizeof(open),
                           (LPVOID)(uintptr_t)RuntimePrompt, (LPVOID *)&original_prompt) &&
           ApplyBytePatches(tests, ARRAYSIZE(tests));
mismatch:
    SetLastError(ERROR_REVISION_MISMATCH);
    return false;
}

bool InstallMenuInput(bool extended_save, bool skip_confirm) {
    extern const uint8_t PollPageArrow[2];
    static const uint8_t play[] = {0x56, 0x8B, 0xF1, 0x8A, 0x46, 0x08, 0x84, 0xC0, 0x74, 0x1C};
    PatchSite guards[2 * ARRAYSIZE(lists)];
    size_t count = 0;
    extended_slots = extended_save;
    if (memcmp((const void *)UI_SPRITE_PLAY_ADDRESS, play, sizeof(play)) ||
        !ButtonCall(BATTLE_SKILL_TAB_INPUT) || !ButtonCall(FIELD_SKILL_TAB_INPUT)) goto mismatch;
    for (size_t i = 0; i < ARRAYSIZE(lists); ++i) {
        const PageButtons *list = &lists[i];
        if (!ButtonCall(list->prev) || !ButtonCall(list->next)) goto mismatch;
        if (!list->prev_guard[0]) continue;
        /* Six lists skip the click reader at the edges, before it can wrap. */
        guards[count++] = (PatchSite){list->prev - PAGE_BUTTON_GUARD_DISTANCE, list->prev_guard,
                                      PollPageArrow, sizeof(PollPageArrow)};
        guards[count++] = (PatchSite){list->next - PAGE_BUTTON_GUARD_DISTANCE, list->next_guard,
                                      PollPageArrow, sizeof(PollPageArrow)};
    }
    return ValidateBytePatches(guards, count) && (!skip_confirm || InstallSkipConfirm()) &&
           ApplyBytePatches(guards, count);
mismatch:
    SetLastError(ERROR_REVISION_MISMATCH);
    return false;
}
