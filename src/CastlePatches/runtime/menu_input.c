#include "runtime_patch.h"

#include <intrin.h>
#include <string.h>

static bool extended_slots;
static bool page_changed;
static bool fix_selection, left_down, left_pressed, left_released, cancel_press;
static UINT pending_key, menu_key;
static uint32_t logic_tick, skipped_tick;
static const void *skipped_prompt;
static int (__fastcall *original_prompt)(void *);
static int (__fastcall *original_confirm_result)(void *);

void QueueMenuKey(UINT key) {
    pending_key = key;
    if (!key) {
        menu_key = 0;
        left_down = GetKeyState(VK_LBUTTON) < 0;
        left_pressed = left_released = false;
        cancel_press = true;
    }
}

/* Expire unused input at the next logic update, not on render-only frames. */
void BeginMenuInput(void) {
    ++logic_tick;
    ResetButtonPoints();
    if (fix_selection) {
        bool down = GetKeyState(VK_LBUTTON) < 0;
        left_pressed = down && !left_down;
        left_released = !down && left_down;
        left_down = down;
        if (left_pressed) cancel_press = false;
    }
    page_changed = false;
    menu_key = pending_key;
    pending_key = 0;
}

static uint8_t __cdecl ButtonContainsCursor(LONG left, LONG right, LONG top, LONG bottom) {
    const POINT *p = ButtonCursor();
    return p && p->x >= left && p->x < right && p->y >= top && p->y < bottom;
}

static int FilterButtonRelease(uint32_t *keys, uint32_t previous, int click) {
    if (!fix_selection) return click;
    /* The native reader arms any button entered while held, even after leaving the pressed row. */
    if ((*keys & UI_BUTTON_LEFT_MASK) &&
        (!left_down || cancel_press || (!left_pressed && !(previous & UI_BUTTON_LEFT_MASK))))
        *keys &= ~UI_BUTTON_LEFT_MASK;
    if (!left_released || cancel_press) click &= ~UI_BUTTON_LEFT_MASK;
    return click;
}

static void CheckSaveRow(uint8_t *menu, const void *button) {
    unsigned row = *(const uint32_t *)(menu + SAVE_SELECTED_ROW_OFFSET);
    if (row < 4) {
        const uint8_t *panel = ((const uint8_t *const *)(menu + SAVE_ROW_PANELS_OFFSET))[row];
        if (panel && *(void *const *)(panel + SAVE_ROW_BUTTON_OFFSET) == button) return;
    }
    /* Use the native first-click branch, which selects the new row and restarts the timer. */
    *(int32_t *)(menu + SAVE_CLICK_TIMER_OFFSET) = SAVE_CLICK_TIMEOUT;
}

typedef struct {
    uintptr_t prev, next;
    unsigned page, count;
    uint8_t prev_guard[2], next_guard[2];
} PageButtons;

static const PageButtons lists[] = {
    {BATTLE_SKILL_PREV, BATTLE_SKILL_NEXT, BATTLE_SKILL_PAGE_OFFSET, 0x584},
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
        if (*(const int32_t *)(menu + REFINE_ANIMATION_OFFSET)) return false;
        const uint8_t *second = *(const uint8_t *const *)(menu + REFINE_SECOND_LIST_OFFSET);
        return second && (second[UI_OBJECT_VISIBLE_OFFSET] != 0) == (list->prev == CRAFT_SECOND_PREV);
    }
    if (list->prev == SHOP_BUY_PREV || list->prev == SHOP_SELL_PREV) {
        if (*(const int32_t *)(menu + SHOP_ANIMATION_OFFSET)) return false;
        if (mouse) return true;
        const POINT *cursor = ButtonCursor();
        bool sell = cursor && cursor->x >= 420;
        return sell == (list->prev == SHOP_SELL_PREV);
    }
    if (list->prev == SAVE_LIST_PREV) {
        const uint8_t *prompt = *(const uint8_t *const *)(menu + SAVE_PROMPT_OFFSET);
        return !*(const int32_t *)(menu + SAVE_TRANSITION_OFFSET) && !(prompt && prompt[UI_OBJECT_VISIBLE_OFFSET]);
    }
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
    if (!click) cancel_press = true;
    if (fix_selection && list->prev == SAVE_LIST_PREV)
        *(int32_t *)(menu + SAVE_CLICK_TIMER_OFFSET) = SAVE_CLICK_TIMEOUT;
    page_changed = true;
    menu_key = 0;
    return 2;
}

static bool TabShortcut(uint8_t *menu, void *button, uintptr_t call) {
    if (call != BATTLE_SKILL_TAB_INPUT && call != FIELD_SKILL_TAB_INPUT) return false;
    bool field = call == FIELD_SKILL_TAB_INPUT;
    const uint8_t *tabs = *(const uint8_t *const *)(menu + (field ? 0x5E4 : BATTLE_SKILL_TABS_OFFSET));
    if (!tabs || !button) return false;
    unsigned current = *(const uint32_t *)(tabs + SKILL_TAB_INDEX_OFFSET);
    if (current >= 2 || *(void *const *)(tabs + 0x57C + (1 - current) * 4) != button)
        return false;
    if (field) *(int32_t *)(menu + 0x5F4) = 0;
    return true;
}

static int ApplyMenuShortcut(uintptr_t call, void *button, uint8_t *menu, int click) {
    if (click) menu_key = 0;
    if (!menu || (click && click != 2)) return click;
    if (fix_selection && click == 2 && call == SAVE_ROW_INPUT) CheckSaveRow(menu, button);
    if (menu_key == VK_TAB && TabShortcut(menu, button, call)) {
        cancel_press = true;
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

int __fastcall ReadListButton(void *button, uint8_t *menu) {
    uintptr_t caller = (uintptr_t)_ReturnAddress();
    uint32_t *keys = (uint32_t *)((uint8_t *)button + UI_BUTTON_PREVIOUS_KEYS_OFFSET);
    uint32_t previous = *keys;
    int click = PollUiClick(caller, button);
    return ApplyMenuShortcut(caller - 5, button, menu, FilterButtonRelease(keys, previous, click));
}

static const struct {
    uintptr_t call, test;
    uint8_t load[6];
} use_prompts[] = {
    {BATTLE_ITEM_PROMPT, BATTLE_ITEM_PROMPT_TEST, {0x8B, 0x8E, 0x2C, 6, 0, 0}},
    {BATTLE_SKILL_PROMPT, BATTLE_SKILL_PROMPT_TEST, {0x8B, 0x8E, 0x84, 7, 0, 0}},
    {FIELD_ITEM_PROMPT, FIELD_ITEM_PROMPT_TEST, {0x8B, 0x8E, 0xAC, 5, 0, 0}},
    {FIELD_SKILL_PROMPT, FIELD_SKILL_PROMPT_TEST, {0x8B, 0x8E, 0xFC, 5, 0, 0}},
};

static int OpenPrompt(uint8_t *prompt, uintptr_t call) {
    for (size_t i = 0; i < ARRAYSIZE(use_prompts); ++i) {
        if (use_prompts[i].call == call) {
            /* The menu stores its selected row after this call. Its next
               update will consume the answer and run normal target selection. */
            *(int32_t *)(prompt + CONFIRM_RESULT_OFFSET) = 1;
            skipped_prompt = prompt;
            skipped_tick = logic_tick;
            return 1;
        }
    }
    return original_prompt(prompt);
}

static int __fastcall RuntimePrompt(uint8_t *prompt) {
    return OpenPrompt(prompt, (uintptr_t)_ReturnAddress() - 5);
}

static int __fastcall ConfirmResult(uint8_t *prompt) {
    int result = original_confirm_result(prompt);
    /* Discard stale skipped answers if the menu closed or the actor died first. */
    if (!prompt[UI_OBJECT_VISIBLE_OFFSET]) {
        bool fresh = prompt == skipped_prompt && logic_tick - skipped_tick == 1;
        if (fresh) skipped_prompt = NULL;
        if (!fresh) return -1;
    }
    return result;
}

static bool ButtonCall(uintptr_t call) {
    static const uint8_t check[] = {0x83, 0xF8, 2};
    return CallsFunction(call, UI_CLICK_FUNCTION_ADDRESS) && !memcmp((void *)(call + 5), check, sizeof(check));
}

static bool InstallSkipConfirm(void) {
    extern const uint8_t UseAnswerReady[8];
    static const uint8_t open[] = {0xB8, 1, 0, 0, 0, 0xC7, 0x81, 0xA8, 5, 0, 0, 5, 0, 0, 0};
    static const uint8_t visible[] = {0x8A, 0x81, 0x79, 5, 0, 0, 0x84, 0xC0};
    const CastleHook hooks[] = {
        CASTLE_HOOK(CONFIRM_OPEN_ADDRESS, open, RuntimePrompt, &original_prompt),
        CASTLE_HOOK(CONFIRM_RESULT_ADDRESS, kConfirmResultEntry, ConfirmResult, &original_confirm_result),
    };
    PatchSite tests[ARRAYSIZE(use_prompts)];
    for (size_t i = 0; i < ARRAYSIZE(use_prompts); ++i) {
        /* Use and discard share the same dialog code but load different objects. */
        size_t length = sizeof(use_prompts[i].load);
        if (!CallsFunction(use_prompts[i].call, CONFIRM_OPEN_ADDRESS) ||
            memcmp((void *)(use_prompts[i].call - length), use_prompts[i].load, length) ||
            memcmp((void *)(use_prompts[i].test - length), use_prompts[i].load, length)) {
            SetLastError(ERROR_REVISION_MISMATCH);
            return false;
        }
        tests[i] = (PatchSite){use_prompts[i].test, visible, UseAnswerReady, sizeof(visible)};
    }
    return ValidateBytePatches(tests, ARRAYSIZE(tests)) &&
           InstallGameHooks(hooks, ARRAYSIZE(hooks)) &&
           ApplyBytePatches(tests, ARRAYSIZE(tests));
}

static bool InstallButtonFixes(void) {
    static const uint8_t rect[] = {0x83, 0xEC, 8, 0x8D, 0x44, 0x24, 0, 0x53, 0x50, 0x32, 0xDB};
    static const uint8_t store[] = {0x89, 0x46, UI_BUTTON_PREVIOUS_KEYS_OFFSET};
    static const uint8_t owner[] = {0x8B, 0xF1, 0x57, 0x33, 0xDB, 0x8D, 0xBE, 0x84, 5, 0, 0};
    static const uint8_t timer[] = {0x8B, 0x86, 0xB0, 5, 0, 0, 0x83, 0xF8, SAVE_CLICK_TIMEOUT,
                                    0x8B, 0x86, 0x94, 5, 0, 0, 0x7D, 0x57};
    static const uint8_t button[] = {0x8B, 0x0F, 0x8B, 0x89, 0x84, 5, 0, 0};
    static const uint8_t number[] = {0x6A, 30, 0x6A, 45, 0x6A, 47, 0x6A, 52};
    static const uint8_t confirm[] = {0x6A, 25, 0x6A, 120, 0x6A, 73, 0x6A, 32};
    /* The number starts at y=47 and must stop before the confirm button at y=73. */
    static const uint8_t height = 73 - 47;
    const PatchSite quantity = {SHOP_QUANTITY_NUMBER_RECT + 1, number + 1, &height, 1};
    if (!CallsFunction(UI_BUTTON_RECT_CALL, UI_BUTTON_RECT_ADDRESS) ||
        memcmp((const void *)UI_CLICK_STORE_KEYS_ADDRESS, store, sizeof(store)) ||
        memcmp((const void *)SAVE_ROW_OWNER_ADDRESS, owner, sizeof(owner)) ||
        !CallsFunction(SAVE_ROW_INPUT, UI_CLICK_FUNCTION_ADDRESS) ||
        memcmp((const void *)(SAVE_ROW_INPUT - sizeof(button)), button, sizeof(button)) ||
        memcmp((const void *)SAVE_ROW_TIMER_TEST, timer, sizeof(timer)) ||
        memcmp((const void *)SHOP_QUANTITY_NUMBER_RECT, number, sizeof(number)) ||
        memcmp((const void *)SHOP_QUANTITY_CONFIRM_RECT, confirm, sizeof(confirm))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHook(UI_BUTTON_RECT_ADDRESS, rect, sizeof(rect), (LPVOID)(uintptr_t)ButtonContainsCursor, NULL) &&
           ApplyBytePatches(&quantity, 1);
}

bool InstallMenuInput(bool extended_save, bool skip_confirm, bool fix_buttons) {
    extern const uint8_t PollPageArrow[2];
    static const uint8_t save_prompt[] = {0x8B, 0x86, 0xAC, 5, 0, 0, 0x38, 0x98, 0x79, 5, 0, 0, 0x75, 0x11};
    static const uint8_t play[] = {0x56, 0x8B, 0xF1, 0x8A, 0x46, 0x08, 0x84, 0xC0, 0x74, 0x1C};
    PatchSite guards[2 * ARRAYSIZE(lists)];
    size_t count = 0;
    extended_slots = extended_save;
    fix_selection = fix_buttons;
    if (memcmp((const void *)UI_SPRITE_PLAY_ADDRESS, play, sizeof(play)) ||
        memcmp((const void *)SAVE_PROMPT_TEST, save_prompt, sizeof(save_prompt)) ||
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
    return ValidateBytePatches(guards, count) && (!fix_selection || InstallButtonFixes()) &&
           (!skip_confirm || InstallSkipConfirm()) &&
           ApplyBytePatches(guards, count);
mismatch:
    SetLastError(ERROR_REVISION_MISMATCH);
    return false;
}
