#include "widescreen_actors.h"
#include "../castle_addresses.h"

#include <string.h>

_Static_assert(sizeof(uintptr_t) == 4, "Castle map objects require a 32-bit runtime");

/* Mirror the original camera, including its hysteresis and right clamp last.
   At a map edge there is no constant offset from the wide camera. */
void FollowScriptView(CastleScriptView *view, int32_t target, int32_t wide_x) {
    int64_t x = view->x;
    if (target < x + 256) x = (int64_t)target - 256;
    if (target > x + 384) x = (int64_t)target - 384;
    if (x < view->left) x = view->left;
    if (x + GAME_CLIENT_WIDTH > view->right) x = (int64_t)view->right - GAME_CLIENT_WIDTH;
    view->ready = view->right > view->left && x >= INT32_MIN;
    if (view->ready) view->x = (int32_t)x;
    view->wide_x = wide_x;
}

static unsigned FindActor(const CastleScriptView *view, const char *name) {
    for (unsigned i = 0; i < view->count; ++i) {
        if (!_strnicmp(view->actors[i].name, name, sizeof(view->actors[i].name))) return i;
    }
    return view->count;
}

/* EVE uses the same case-insensitive names as the map's object lookup.
   Register on execution, including spawn at the default SCI coordinates. */
void TrackScriptActor(CastleScriptView *view, const void *command) {
    /* Command 12 may take 16 ticks to fade the actor out. Keep it filtered
       until the next command, when the game has finished removing it. */
    if (view->removing) {
        view->actors[view->removing - 1] = view->actors[--view->count];
        view->removing = 0;
    }
    uint32_t op;
    memcpy(&op, command, sizeof(op));
    switch (op) {
    case 11: case 12:               /* show / remove */
    case 19: case 20: case 31:      /* position */
    case 22: case 25:               /* move */
        break;
    case 101: case 102: case 104: case 107:
        view->player = (CastleActor){0};
        return;
    default:
        return;
    }
    const char *name = (const char *)command + sizeof(op);
    if (!*name) return;
    unsigned i = FindActor(view, name);
    if (op == 12) {
        if (i < view->count) view->removing = i + 1;
        return;
    }
    if (i == view->count) {
        if (i == sizeof(view->actors) / sizeof(view->actors[0])) return;
        memcpy(view->actors[i].name, name, sizeof(view->actors[i].name));
        ++view->count;
        view->actors[i].actor = (CastleActor){0};
    } else if (op != 22 && op != 25) {
        view->actors[i].actor = (CastleActor){0};
    }
}

/* SF2 frame header: union of all units, excluding transparent tile padding.
   Treat unknown layouts as visible. Offsets in the packed file are unaligned. */
static bool FrameOutside(const uint8_t *data, const uint8_t *table, uint32_t index,
                         int64_t x, int64_t y) {
    uint16_t count;
    uint32_t start, length, offset;
    memcpy(&count, data + 20, sizeof(count));
    memcpy(&start, data + 22, sizeof(start));
    memcpy(&length, data + 26, sizeof(length));
    if (index >= count || length < 4u * count + 16u || start > UINT32_MAX - length ||
        (uintptr_t)data > UINTPTR_MAX - (start + length) || table != data + start) return false;
    memcpy(&offset, table + 4u * index, sizeof(offset));
    if (offset < start + 4u * count || offset > start + length - 16u) return false;
    int32_t bounds[4];
    memcpy(bounds, data + offset, sizeof(bounds));
    if (bounds[2] <= 0 || bounds[3] <= 0) return false;
    x += bounds[0];
    y += bounds[1];
    return x >= GAME_CLIENT_WIDTH || x + bounds[2] <= 0 ||
           y >= GAME_CLIENT_HEIGHT || y + bounds[3] <= 0;
}

bool HideScriptActor(CastleScriptView *view, const void *sprite, bool player,
                     const int32_t camera[2]) {
    const uint8_t *object = sprite;
    const uint8_t *record = *(const uint8_t *const *)(object + MAP_SPRITE_RECORD_OFFSET);
    const uint8_t *image = *(const uint8_t *const *)(object + MAP_SPRITE_IMAGE_OFFSET);
    if (!view->ready || !record || !image) return false;
    CastleActor *actor = &view->player;
    if (!player) {
        /* Scenery and composite event animations have no directional poses. */
        if (record[MAP_RECORD_DIRECTIONS_OFFSET] != 4 && record[MAP_RECORD_DIRECTIONS_OFFSET] != 8)
            return false;
        unsigned i = FindActor(view, (const char *)record);
        if (i == view->count) return false;
        actor = &view->actors[i].actor;
    }
    if (actor->sprite != sprite) *actor = (CastleActor){sprite, false};

    /* Apply only the transient shake to the original camera. */
    int64_t left = (int64_t)view->x + camera[0] - view->wide_x;
    int64_t top = camera[1];
    bool moving = *(const int32_t *)(object + MAP_SPRITE_MOVE_DONE_OFFSET) == 0;
    if (moving) {
        int64_t dx = *(const int32_t *)(object + MAP_SPRITE_DEST_X_OFFSET) - left;
        int64_t dy = *(const int32_t *)(object + MAP_SPRITE_DEST_Y_OFFSET) - top;
        /* Keep an exit continuous until the actor stops. Reveal an entrance
           when its motion begins, even before it reaches the old viewport. */
        if (actor->visible || (dx >= 0 && dx < GAME_CLIENT_WIDTH && dy >= 0 && dy < GAME_CLIENT_HEIGHT)) {
            actor->visible = true;
            return false;
        }
    }
    const uint8_t *data = *(const uint8_t *const *)(image + MAP_IMAGE_DATA_OFFSET);
    const uint8_t *table = *(const uint8_t *const *)(image + MAP_IMAGE_FRAMES_OFFSET);
    if (!data || !table || memcmp(data, "SF2", 3) != 0) return false;
    int64_t x = ((const int32_t *)image)[0] - left;
    int64_t y = ((const int32_t *)image)[1] - top;
    uint32_t frame = *(const uint32_t *)(image + MAP_IMAGE_FRAME_OFFSET);
    bool extra = *(const int32_t *)(image + MAP_IMAGE_EXTRA_OFFSET) != 0;
    bool outside = FrameOutside(data, table, frame, x, y) &&
                   (!extra || FrameOutside(data, table, 0, x, y));
    actor->visible = !outside;
    return outside;
}
