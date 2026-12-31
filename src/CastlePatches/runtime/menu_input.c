#include "runtime_patch.h"

#include <intrin.h>
#include <string.h>

static bool extended_slots;
static UINT pending_key, menu_key;
static int (__fastcall *original_prompt)(void *);

void QueueMenuKey(UINT key) {
    pending_key = key;
    if (!key) menu_key = 0;
}

/* Expire unused input at the next logic update, not on render-only frames. */
void BeginMenuInput(void) {
    menu_key = pending_key;
    pending_key = 0;
}

typedef struct {
    uintptr_t prev, next;
    unsigned page, count;
} PageButtons;

static const PageButtons lists[] = {
    {BATTLE_SKILL_PREV, BATTLE_SKILL_NEXT, 0x580, 0x584},
    {BATTLE_ITEM_PREV, BATTLE_ITEM_NEXT, 0x604, 0x600},
    {FIELD_SKILL_PREV, FIELD_SKILL_NEXT, 0x5EC, 0x5F0},
    {FIELD_ITEM_PREV, FIELD_ITEM_NEXT, 0x5A0, 0x59C},
    {EQUIPMENT_PREV, EQUIPMENT_NEXT, 0x590, 0x594},
    {SHOP_SELL_PREV, SHOP_SELL_NEXT, 0x5C4, 0x5C0},
    {SHOP_BUY_PREV, SHOP_BUY_NEXT, 0x5D4, 0x5D0},
    {CRAFT_FIRST_PREV, CRAFT_FIRST_NEXT, 0x5AC, 0x5A8},
    {CRAFT_SECOND_PREV, CRAFT_SECOND_NEXT, 0x5C0, 0x5BC},
    {SAVE_LIST_PREV, SAVE_LIST_NEXT, 0x598, 0},
};

static int SavePageCount(void) {
    if (extended_slots) return 25;
    const uint8_t *const *misc = *(const uint8_t *const *const *)MISC_INFO_ADDRESS;
    int count = 0;
    if (misc && misc[1]) memcpy(&count, misc[1] + 0x3C2, sizeof(count));
    return count;
}

static bool ActiveList(const PageButtons *list, const uint8_t *menu) {
    if (list->prev == CRAFT_FIRST_PREV || list->prev == CRAFT_SECOND_PREV) {
        const uint8_t *second = *(const uint8_t *const *)(menu + REFINE_SECOND_LIST_OFFSET);
        return second && (second[UI_OBJECT_VISIBLE_OFFSET] != 0) == (list->prev == CRAFT_SECOND_PREV);
    }
    if (list->prev == SHOP_BUY_PREV || list->prev == SHOP_SELL_PREV) {
        if (*(const int32_t *)(menu + SHOP_ANIMATION_OFFSET)) return false;
        POINT cursor;
        bool sell = GetCursorPos(&cursor) && cursor.x >= 420;
        return sell == (list->prev == SHOP_SELL_PREV);
    }
    if (list->prev == SAVE_LIST_PREV && *(const int32_t *)(menu + 0x580)) return false;
    return true;
}

static bool PageKey(const PageButtons *list, uint8_t *menu, uintptr_t call) {
    if (!ActiveList(list, menu)) return false;
    int step = list->count ? 1 : 4;
    int count = list->count ? *(int32_t *)(menu + list->count) : SavePageCount();
    int32_t *offset = (int32_t *)(menu + list->page);
    int page = *offset / step;
    if (count < 2 || count > INT32_MAX / step || *offset < 0 || *offset % step || page >= count)
        return false;

    /* Some lists never poll a disabled arrow. To wrap, use the enabled
       opposite arrow from the adjacent page. The native handler then resets
       the selection, refreshes the description and rebuilds the actual list. */
    bool back = menu_key == 'Z';
    bool wrap = back ? page == 0 : page == count - 1;
    if (call != ((back != wrap) ? list->prev : list->next)) return false;
    if (wrap) *offset = (back ? count - 2 : 1) * step;
    return true;
}

static bool ListShortcut(uint8_t *menu, void *button, uintptr_t call) {
    if (!menu) return false;
    if (menu_key == VK_TAB) {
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
    if (menu_key == 'Z' || menu_key == 'X') {
        for (size_t i = 0; i < ARRAYSIZE(lists); ++i) {
            const PageButtons *list = &lists[i];
            if (call == list->prev || call == list->next) return PageKey(list, menu, call);
        }
    }
    return false;
}

int ApplyMenuShortcut(uintptr_t call, void *button, uint8_t *menu, int click) {
    if (click) menu_key = 0;
    if (!menu_key || !ListShortcut(menu, button, call)) return click;
    menu_key = 0;
    return 2;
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
    extended_slots = extended_save;
    if (!ButtonCall(BATTLE_SKILL_TAB_INPUT) || !ButtonCall(FIELD_SKILL_TAB_INPUT)) goto mismatch;
    for (size_t i = 0; i < ARRAYSIZE(lists); ++i)
        if (!ButtonCall(lists[i].prev) || !ButtonCall(lists[i].next)) goto mismatch;
    return !skip_confirm || InstallSkipConfirm();
mismatch:
    SetLastError(ERROR_REVISION_MISMATCH);
    return false;
}
