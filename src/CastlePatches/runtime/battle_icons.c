#include "runtime_patch.h"

#include <string.h>

enum { ICON_SIZE = 25, STATUS_SLOTS = 14 };
static bool icons_mod300;

bool InitBattleIcons(bool mod300) {
    static const uint8_t index[] = {0x8B, 0x86, 0xBC, 5, 0, 0};
    static const uint8_t target[] = {0x8B, 0x86, 0x7C, 5, 0, 0, 0x85, 0xC0};
    if (((const uintptr_t *)BATTLE_PARTY_PANEL_VTABLE)[1] != UI_OBJECT_DRAW_FUNCTION_ADDRESS ||
        memcmp((const void *)BATTLE_PARTY_PANEL_INDEX_ADDRESS, index, sizeof(index)) ||
        memcmp((const void *)BATTLE_INSPECT_ROLE_ADDRESS, target, sizeof(target))) {
        SetLastError(ERROR_REVISION_MISMATCH);
        return false;
    }
    icons_mod300 = mod300;
    return true;
}

static int ActiveBattleIcons(const int32_t *role, uint8_t frames[STATUS_SLOTS]) {
    if (!role || role[12] <= 0) return 0;
    /* Same slot order and precedence as sub_41CA30, including the MOD's extra frames. */
    const uint8_t slots[STATUS_SLOTS] = {
        role[122] > 0 ? 1 : role[143] > 0 ? 12 : 0,
        role[127] > 0 ? 2 : role[146] > 0 ? 3 : 0,
        role[125] > 0 ? 7 : role[144] > 0 ? 6 : 0,
        role[126] > 0 ? 17 : role[145] > 0 ? 4 : 0,
        role[128] > 0 ? 14 : role[147] > 0 ? 13 : 0,
        role[129] > 0 ? 10 : role[148] > 0 ? 11 : 0,
        role[123] > 0 ? 5 : 0,
        role[124] > 0 ? 18 : icons_mod300 && role[135] > 0 ? 21 : 0,
        role[137] > 0 ? 8 : role[132] > 0 ? 19 : 0,
        role[133] > 0 ? 20 : 0,
        icons_mod300 ? (role[141] > 0 ? 15 : 0) : (role[135] > 0 ? 21 : 0),
        role[136] > 0 ? 9 : icons_mod300 && role[139] > 0 ? 24 : 0,
        role[138] > 0 ? 16 : 0,
        icons_mod300 && role[130] > 0 ? 23 : role[131] > 0 ? 22 : 0,
    };
    int count = 0;
    for (int i = 0; i < STATUS_SLOTS; ++i)
        if (slots[i]) frames[count++] = slots[i];
    return count;
}

static const uint8_t *IconResource(const uint8_t *status) {
    if (!status || *(const uintptr_t *)status != BATTLE_STATUS_VTABLE) return NULL;
    const uint8_t *left = *(const uint8_t *const *)(status + BATTLE_STATUS_LEFT_OFFSET);
    if (!left || *(const uintptr_t *)left != BATTLE_STATUS_LEFT_VTABLE) return NULL;
    const uint8_t *control = *(const uint8_t *const *)(left + BATTLE_STATUS_FIRST_ICON_OFFSET);
    if (!control) return NULL;
    const uint8_t *sprite = *(const uint8_t *const *)(control + 0x1C);
    if (!sprite || !sprite[8]) return NULL;
    return *(const uint8_t *const *)(sprite + BATTLE_SPRITE_RESOURCE_OFFSET);
}

static const uint8_t *IconEntry(const uint8_t *data, size_t size, unsigned table, unsigned index,
                                size_t required) {
    if (index >= *(const uint16_t *)(data + table - 2)) return NULL;
    uint32_t offset = *(const uint32_t *)(data + table);
    if (offset > size || index >= (size - offset) / 4) return NULL;
    offset = *(const uint32_t *)(data + offset + index * 4);
    return offset <= size && required <= size - offset ? data + offset : NULL;
}

/* Read the already color-converted ITF0052 tile without changing the live sprite's frame. */
static bool ReadBattleIcon(const uint8_t *data, size_t size, unsigned frame,
                           uint16_t pixels[ICON_SIZE][ICON_SIZE]) {
    const uint8_t *part = IconEntry(data, size, 22, frame, 96);
    if (!part || *(const uint16_t *)(part + 84) != 1) return false;
    const uint8_t *layer = IconEntry(data, size, 32, *(const uint16_t *)(part + 94), 26);
    if (!layer || *(const uint16_t *)layer != 1 || *(const uint16_t *)(layer + 2) != 1 ||
        *(const uint32_t *)(layer + 4) != ICON_SIZE || *(const uint32_t *)(layer + 8) != ICON_SIZE ||
        *(const uint32_t *)(layer + 12) != 0) return false;
    const uint8_t *run = IconEntry(data, size, 42, *(const uint16_t *)(layer + 24), 1);
    if (!run) return false;
    const uint8_t *end = data + size;
    for (int y = 0; y < ICON_SIZE; ++y) {
        for (int x = 0; x < 64;) {
            if (run == end) return false;
            unsigned tag = *run++;
            int count = (tag & 63) + 1;
            if (count > 64 - x) return false;
            bool literal = !(tag & 64);
            size_t bytes = literal ? 2u * count : (tag & 128) ? 2u : 0u;
            if (bytes > (size_t)(end - run)) return false;
            for (int i = 0; i < count && x + i < ICON_SIZE; ++i)
                pixels[y][x + i] = bytes ? *(const uint16_t *)(run + (literal ? 2 * i : 0)) : 0;
            run += bytes;
            x += count;
        }
    }
    return true;
}

static bool BattleListVisible(const uint8_t *menu, const uint8_t *status) {
    const uint8_t *skills = *(const uint8_t *const *)(menu + BATTLE_SKILLS_MENU_OFFSET);
    const uint8_t *items = *(const uint8_t *const *)(menu + BATTLE_ITEMS_MENU_OFFSET);
    return (items && items[UI_OBJECT_VISIBLE_OFFSET]) || (skills && skills[UI_OBJECT_VISIBLE_OFFSET]) ||
           (status && status[UI_OBJECT_VISIBLE_OFFSET]);
}

static uint16_t AverageIconColor(uint16_t a, uint16_t b, unsigned mask) {
    return (uint16_t)((a & b) + (((a ^ b) & mask) >> 1));
}

static void DrawIconCell(uint16_t *dst, size_t pitch, uint16_t icon[ICON_SIZE][ICON_SIZE],
                         int step, bool rgb565) {
    /* Sample each quarter-cell center to retain thin strokes in the smaller icons. */
    int low[ICON_SIZE], high[ICON_SIZE];
    int side = step - 1;
    for (int i = 0; i < side; ++i) {
        low[i] = (4 * i + 1) * ICON_SIZE / (4 * side);
        high[i] = (4 * i + 3) * ICON_SIZE / (4 * side);
    }
    unsigned mask = rgb565 ? 0xF7DEu : 0x7BDEu;
    memset(dst, 0, (step + 1) * sizeof(*dst));
    memset(dst + step * pitch, 0, (step + 1) * sizeof(*dst));
    for (int y = 0; y < side; ++y) {
        dst += pitch;
        dst[0] = dst[step] = 0;
        if (side == ICON_SIZE) {
            memcpy(dst + 1, icon[y], sizeof(icon[y]));
            continue;
        }
        const uint16_t *a = icon[low[y]], *b = icon[high[y]];
        for (int x = 0; x < side; ++x) {
            uint16_t top = AverageIconColor(a[low[x]], a[high[x]], mask);
            uint16_t bottom = AverageIconColor(b[low[x]], b[high[x]], mask);
            dst[x + 1] = AverageIconColor(top, bottom, mask);
        }
    }
}

void DrawBattleIcons(const uint8_t *panel, bool wide) {
    if (!panel[UI_OBJECT_ENABLED_OFFSET] || !panel[UI_OBJECT_VISIBLE_OFFSET]) return;
    const uint8_t *menu = *(const uint8_t *const *)BATTLE_MENU_ADDRESS;
    if (!menu || *(const uintptr_t *)menu != BATTLE_DIAL_VTABLE) return;
    bool party = *(const uintptr_t *)panel == BATTLE_PARTY_PANEL_VTABLE;
    const int32_t *role;
    if (party) {
        uint32_t index = *(const uint32_t *)(panel + BATTLE_PARTY_PANEL_INDEX_OFFSET);
        if (index >= 8) return;
        role = ((const int32_t *const *)BATTLE_PARTY_RECORDS_ADDRESS)[index];
    } else {
        role = *(const int32_t *const *)(panel + BATTLE_INSPECT_ROLE_OFFSET);
    }
    uint8_t frames[STATUS_SLOTS];
    int count = ActiveBattleIcons(role, frames);
    if (!count) return;
    const uint8_t *status = *(const uint8_t *const *)(menu + BATTLE_STATUS_MENU_OFFSET);
    const uint8_t *resource = IconResource(status);
    if (!resource || !resource[BATTLE_SF2_LOADED_OFFSET]) return;
    const uint8_t *data = *(const uint8_t *const *)(resource + BATTLE_SF2_HEADER_OFFSET);
    size_t size = *(const uint32_t *)(resource + BATTLE_SF2_SIZE_OFFSET);
    if (!data || size < 46 || size > 1024 * 1024 || memcmp(data, "SF2", 3) ||
        *(const uint16_t *)(data + 7) != 64 || *(const uint16_t *)(data + 9) != 48 || data[11]) return;

    int x = *(const int32_t *)(panel + UI_OBJECT_X_OFFSET);
    int y = *(const int32_t *)(panel + UI_OBJECT_Y_OFFSET);
    int width = wide ? WIDESCREEN_CLIENT_WIDTH : GAME_CLIENT_WIDTH;
    if (x < 0 || x >= width || y < 0 || y >= GAME_CLIENT_HEIGHT) return;
    int columns, step;
    if (party) {
        /* HP/MP start at x+41, the action gauge at y+66. Share one border between cells. */
        columns = count <= 6 ? 2 : 3;
        step = count == 1 ? 26 : count <= 6 ? 20 : count <= 12 ? 13 : 12;
        y += 61 - ((count + columns - 1) / columns) * step;
    } else {
        /* The status menu ends at y=452. The dial starts at x=527 in 4:3. */
        x += 253;
        if (BattleListVisible(menu, status)) {
            columns = STATUS_SLOTS;
            step = count <= 11 ? 23 : 266 / count;
            y += 99;
        } else {
            columns = 5;
            step = count <= 10 ? 26 : 22;
            y += 6;
        }
    }
    const uintptr_t *target = (const uintptr_t *)BATTLE_SPRITE_TARGET_ADDRESS;
    size_t pitch = target[2], rows = target[3];
    if (!target[4] || pitch < (size_t)width || rows < GAME_CLIENT_HEIGHT ||
        target[0] > pitch - width || target[1] > rows - GAME_CLIENT_HEIGHT ||
        pitch > SIZE_MAX / sizeof(uint16_t) / rows || (target[5] != 15 && target[5] != 16)) return;
    uint16_t *origin = (uint16_t *)target[4] + target[1] * pitch + target[0];
    uint16_t icon[ICON_SIZE][ICON_SIZE];
    for (int i = 0; i < count; ++i) {
        int left = x + (i % columns) * step, top = y + (i / columns) * step;
        if (left + step >= width || top + step >= GAME_CLIENT_HEIGHT ||
            !ReadBattleIcon(data, size, frames[i], icon)) continue;
        DrawIconCell(origin + top * pitch + left, pitch, icon, step, target[5] == 16);
    }
}
