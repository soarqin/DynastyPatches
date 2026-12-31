#include "runtime_patch.h"

#include <string.h>

enum { REFINE_ROWS = 9, BAG_SLOTS = 500, ARROW_X = 16, ARROW_RIGHT = 108, ARROW_Y = -11 };
enum { REFINE_LESS = -1, REFINE_MORE = 1, REFINE_NUMBER = 2 };
enum { REFINE_REPEAT_DELAY = 20, REFINE_DOUBLE_CLICK_FRAMES = 20 };

typedef struct {
    int32_t counts[BAG_SLOTS], ids[BAG_SLOTS], used;
} RefineBag;

typedef struct {
    int id, category, available;
} Material;

typedef struct {
    Material first, second;
    int product, limit;
} Recipe;

typedef struct {
    const uint8_t *prompt;
    Recipe recipe;
    int quantity, held, ticks;
    int buttons, last_click, click_frames;
    uint32_t arrows[0x364 / 4];
    void *digits;
} RefineSelector;

typedef void (__fastcall *SpriteFn)(void *);
typedef uint8_t (__fastcall *LoadSpriteFn)(void *, void *, const char *);
typedef uint8_t (__fastcall *DrawFrameFn)(void *, void *, int, int, int);
typedef uint8_t (__fastcall *ChangeStackFn)(void *, void *, int, int, int);

static RefineSelector selector;
void *g_original_refine_answer;
const uintptr_t g_refine_animation = REFINE_ANIMATION_ADDRESS;
void RefineAnswerHook(void);

static bool ReadMaterial(const RefineBag *bags, const int32_t *selection, Material *out) {
    /* sub_439290 maps tabs 0..5 to categories 5..0, with the final two blocks swapped. */
    static const int blocks[] = {0, 1, 2, 3, 5, 4};
    int tab = selection[0], row = selection[1], page = selection[3];
    if ((unsigned)tab >= ARRAYSIZE(blocks) || (unsigned)row >= REFINE_ROWS ||
        (unsigned)page > BAG_SLOTS / REFINE_ROWS) return false;
    const RefineBag *bag = &bags[blocks[tab]];
    int index = page * REFINE_ROWS + row;
    if ((unsigned)bag->used > BAG_SLOTS || index >= bag->used ||
        bag->ids[index] <= 0 || bag->counts[index] <= 0) return false;
    /* The native lookup debits the last matching ID, even if an earlier row was selected. */
    for (int i = index + 1; i < bag->used; ++i)
        if (bag->ids[i] == bag->ids[index]) return false;
    *out = (Material){bag->ids[index], 5 - tab, bag->counts[index]};
    return true;
}

static bool ReadRecipe(const uint8_t *menu, const RefineBag *bags, Recipe *recipe) {
    const int32_t *first = (const int32_t *)(menu + REFINE_FIRST_SELECTION_OFFSET);
    const int32_t *second = (const int32_t *)(menu + REFINE_SECOND_SELECTION_OFFSET);
    if (!bags || !ReadMaterial(bags, first, &recipe->first) ||
        !ReadMaterial(bags, second, &recipe->second) || recipe->first.id == recipe->second.id)
        return false;
    recipe->product = ((const int32_t *)(menu + REFINE_RESULTS_OFFSET))[second[1]];
    recipe->limit = recipe->first.available < recipe->second.available
        ? recipe->first.available : recipe->second.available;
    return recipe->product > 0;
}

static bool CanRefine(const Recipe *selected, const Recipe *current, int count, const RefineBag *output) {
    if (count < 1 || count > selected->limit || count > current->limit ||
        selected->first.id != current->first.id || selected->second.id != current->second.id ||
        selected->first.category != current->first.category ||
        selected->second.category != current->second.category || selected->product != current->product ||
        (unsigned)output->used > BAG_SLOTS) return false;
    for (int i = output->used - 1; i >= 0; --i) {
        if (output->ids[i] != current->product) continue;
        if ((current->first.category == 0 && current->first.id == current->product) ||
            (current->second.category == 0 && current->second.id == current->product)) return true;
        return output->counts[i] >= 0 && output->counts[i] <= INT32_MAX - count;
    }
    return output->used < BAG_SLOTS ||
           (current->first.category == 0 && current->first.available == count) ||
           (current->second.category == 0 && current->second.available == count);
}

static int RefineButtons(void) {
    return (GetKeyState(VK_LBUTTON) < 0 ? VK_LBUTTON : 0) |
           (GetKeyState(VK_RBUTTON) < 0 ? VK_RBUTTON : 0);
}

static void RefineInput(RefineSelector *s, int target, int buttons) {
    int previous = s->buttons;
    s->buttons = buttons;
    if (buttons && !previous) {
        s->ticks = 0;
        if (target != REFINE_NUMBER || buttons != s->last_click) s->click_frames = 0;
        if (buttons == VK_LBUTTON || (buttons == VK_RBUTTON && target == REFINE_NUMBER))
            s->held = target;
    }
    if (!s->held) return;
    if (target != s->held || (previous && buttons && buttons != previous)) {
        s->held = s->click_frames = 0;
        return;
    }
    if (!buttons) s->held = 0;
    if (target == REFINE_NUMBER) {
        if (buttons) return;
        if (s->click_frames) {
            s->quantity = previous == VK_LBUTTON ? s->recipe.limit : 1;
            s->click_frames = 0;
        } else {
            s->last_click = previous;
            s->click_frames = REFINE_DOUBLE_CLICK_FRAMES;
        }
        return;
    }
    if (buttons) {
        if (s->ticks <= REFINE_REPEAT_DELAY) ++s->ticks;
        if (s->ticks <= REFINE_REPEAT_DELAY) return;
    } else if (s->ticks > REFINE_REPEAT_DELAY) return;
    if (target == REFINE_LESS && s->quantity > 1) --s->quantity;
    if (target == REFINE_MORE && s->quantity < s->recipe.limit) ++s->quantity;
}

static void OpenSelector(const uint8_t *menu, const uint8_t *prompt, const Recipe *recipe) {
    const uint8_t *list = *(const uint8_t *const *)(menu + REFINE_SECOND_LIST_OFFSET);
    const uint8_t *number = list ? *(const uint8_t *const *)(list + REFINE_NUMBER_OFFSET) : NULL;
    selector.prompt = prompt;
    selector.quantity = 1;
    selector.recipe = *recipe;
    selector.buttons = RefineButtons();
    uint32_t *digits = number ? *(uint32_t *const *)(number + UI_CONTROL_SPRITE_OFFSET) : NULL;
    ((SpriteFn)UI_SPRITE_INIT_ADDRESS)(selector.arrows);
    if (!digits || !((const uint8_t *)digits)[8] || digits[6] < 10 ||
        !((LoadSpriteFn)UI_SPRITE_LOAD_ADDRESS)(selector.arrows, NULL, "Menus\\MEN9206.SF2") ||
        selector.arrows[6] < 4) return;
    selector.digits = digits;
    ((uint8_t *)selector.arrows)[9] = 1;
}

static void CloseSelector(void) {
    if (!selector.prompt) return;
    ((SpriteFn)UI_SPRITE_DESTROY_ADDRESS)(selector.arrows);
    memset(&selector, 0, sizeof(selector));
}

static int RefineTarget(const uint8_t *prompt) {
    POINT p;
    if (!GetCursorPos(&p)) return 0;
    int x = p.x - *(const int32_t *)(prompt + UI_OBJECT_X_OFFSET);
    int y = p.y - *(const int32_t *)(prompt + UI_OBJECT_Y_OFFSET);
    if (y < ARROW_Y || y >= ARROW_Y + 24) return 0;
    if (x >= ARROW_X - 4 && x < ARROW_X + 20) return REFINE_LESS;
    if (x >= ARROW_X + 20 && x < ARROW_RIGHT - 4) return REFINE_NUMBER;
    if (x >= ARROW_RIGHT - 4 && x < ARROW_RIGHT + 20) return REFINE_MORE;
    return 0;
}

int __cdecl HandleRefineAnswer(uint8_t *menu) {
    uint8_t *prompt = *(uint8_t **)(menu + REFINE_PROMPT_OFFSET);
    int32_t *answer = (int32_t *)(prompt + 0x590);
    int motion = *(const int32_t *)(prompt + 0x57C);
    if (*answer != 1 && (*answer >= 0 || motion)) {
        CloseSelector();
        return 0;
    }
    if (selector.prompt != prompt) CloseSelector();
    const uint8_t *state = *(const uint8_t *const *)GAME_STATE_OBJECT_ADDRESS;
    RefineBag *bags = state ? *(RefineBag *const *)(state + 0x90) : NULL;
    Recipe recipe;
    if (*answer < 0) {
        if (!selector.prompt && ReadRecipe(menu, bags, &recipe)) OpenSelector(menu, prompt, &recipe);
        if (selector.digits) RefineInput(&selector, RefineTarget(prompt), RefineButtons());
        return 0;
    }

    int count = selector.prompt ? selector.quantity : 1;
    if (!ReadRecipe(menu, bags, &recipe) ||
        !CanRefine(selector.prompt ? &selector.recipe : &recipe, &recipe, count, &bags[4])) {
        *answer = 0;
        CloseSelector();
        return 0;
    }
    CloseSelector();
    if (count == 1) return 0;

    /* Match the game's two debits and one credit. The first debit may
       compact the second stack, so both calls use item IDs, never row indices. */
    *answer = -1;
    ChangeStackFn debit = (ChangeStackFn)INVENTORY_DEBIT_ADDRESS;
    debit(bags, NULL, recipe.first.id, count, recipe.first.category);
    debit(bags, NULL, recipe.second.id, count, recipe.second.category);
    ((ChangeStackFn)INVENTORY_ADD_ADDRESS)(bags, NULL, recipe.product, count, 0);
    return 1;
}

static int RefineDigits(int n) {
    int digits = 1;
    while ((n /= 10) != 0) ++digits;
    return digits;
}

static void DrawRefineNumber(int n, int right, int y, int step) {
    do {
        ((DrawFrameFn)UI_SPRITE_DRAW_FRAME_ADDRESS)(selector.digits, NULL, n % 10, right, y);
        right -= step;
        n /= 10;
    } while (n);
}

void DrawRefineQuantity(const void *object) {
    if (object != selector.prompt || !selector.digits) return;
    const uint8_t *prompt = object;
    int x = *(const int32_t *)(prompt + UI_OBJECT_X_OFFSET);
    int y = *(const int32_t *)(prompt + UI_OBJECT_Y_OFFSET);
    CastleSpriteTarget target;
    if (!prompt[UI_OBJECT_VISIBLE_OFFSET] || !prompt[UI_OBJECT_ENABLED_OFFSET] ||
        x < 0 || x > GAME_CLIENT_WIDTH - 140 || y < 18 || y > GAME_CLIENT_HEIGHT - 111 ||
        !GetSpriteTarget(GAME_CLIENT_WIDTH, &target)) return;
    if (selector.click_frames) --selector.click_frames;
    size_t pitch = target.pitch;

    /* Extend MEN8006's blank header upward. Its buttons and native cursor
       destination stay at the original coordinates. */
    uint16_t *top = target.origin + (y - 18) * pitch + x;
    for (int i = 0; i < 18; ++i)
        memcpy(top + i * pitch, top + (i + 18) * pitch, 140 * sizeof(uint16_t));
    for (int i = 0; i < 18; ++i) {
        uint16_t *row = top + (18 + i) * pitch;
        memcpy(row, top + 42 * pitch, 140 * sizeof(uint16_t));
        memcpy(row + 8, top + (9 + i % 9) * pitch + 8, 124 * sizeof(uint16_t));
    }
    DrawFrameFn draw = (DrawFrameFn)UI_SPRITE_DRAW_FRAME_ADDRESS;
    draw(selector.arrows, NULL, selector.held == REFINE_LESS, x + ARROW_X, y + ARROW_Y);
    draw(selector.arrows, NULL, 2 + (selector.held == REFINE_MORE), x + ARROW_RIGHT, y + ARROW_Y);
    int digits = RefineDigits(selector.quantity), max_digits = RefineDigits(selector.recipe.limit);
    if (max_digits <= 2) {
        int split = 70 + 8 * (digits - max_digits);
        uint16_t ink = top[37 * pitch + 70];
        for (int i = 0; i < 16; ++i) {
            uint16_t *stroke = top + (11 + i) * pitch + split + 3 - i / 2;
            stroke[0] = stroke[1] = ink;
        }
        DrawRefineNumber(selector.quantity, x + split - 22, y - 6, 16);
        DrawRefineNumber(selector.recipe.limit, x + split + 6 + 16 * (max_digits - 1), y - 6, 16);
    } else {
        int step = digits <= 4 ? 17 : 70 / digits;
        DrawRefineNumber(selector.quantity, x + 62 + (digits - 1) * step / 2, y - 6, step);
    }
}

bool InstallBatchRefine(void) {
    static const uint8_t query[] = {0xE8, 0x13, 0x7C, 1, 0, 0x83, 0xF8, 1, 0x0F, 0x85, 0x97, 6, 0, 0};
    static const uint8_t answer[] = {0x8B, 0x81, 0x90, 5, 0, 0, 0xC7, 0x81, 0x90, 5, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t movie[] = {0xA1, 0x90, 0xF3, 0x46, 0, 0x85, 0xC0};
    static const uint8_t init[] = {0x8B, 0xC1, 0x56, 0x33, 0xC9, 0xBE, 0x10, 0, 0, 0};
    static const uint8_t load[] = {0x6A, 0xFF, 0x68, 0x7B, 0xF6, 0x45, 0};
    static const uint8_t destroy[] = {0x53, 0x56, 0x57, 0x8B, 0xF1, 0xE8, 0x96, 1, 0, 0};
    static const uint8_t draw[] = {0x56, 0x8B, 0xF1, 0x8A, 0x46, 8, 0x84, 0xC0, 0x74, 0x52};
    static const uint8_t add[] = {0x53, 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x10, 0x85, 0xFF};
    if (((const uintptr_t *)REFINE_PROMPT_VTABLE)[1] != UI_OBJECT_DRAW_FUNCTION_ADDRESS ||
        memcmp((void *)CONFIRM_RESULT_ADDRESS, answer, sizeof(answer)) ||
        memcmp((void *)REFINE_ANIMATION_ADDRESS, movie, sizeof(movie)) ||
        memcmp((void *)UI_SPRITE_INIT_ADDRESS, init, sizeof(init)) ||
        memcmp((void *)UI_SPRITE_LOAD_ADDRESS, load, sizeof(load)) ||
        memcmp((void *)UI_SPRITE_DESTROY_ADDRESS, destroy, sizeof(destroy)) ||
        memcmp((void *)UI_SPRITE_DRAW_FRAME_ADDRESS, draw, sizeof(draw)) ||
        memcmp((void *)INVENTORY_DEBIT_ADDRESS, kInventoryDebitEntry, sizeof(kInventoryDebitEntry)) ||
        memcmp((void *)INVENTORY_ADD_ADDRESS, add, sizeof(add))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    return InstallGameHook(REFINE_ANSWER_CALL, query, sizeof(query),
                           (LPVOID)(uintptr_t)RefineAnswerHook, &g_original_refine_answer);
}
