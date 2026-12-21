#include "widescreen_map.h"

#include <stddef.h>
#include <string.h>

_Static_assert(offsetof(CastleMapLayer, pixels) == 0x24, "map image");
_Static_assert(offsetof(CastleMapTiles, frame) == 0x58, "SF2 frame");
_Static_assert(offsetof(CastleMapTiles, screen_x) == 0x68, "SF2 clipping");
_Static_assert(offsetof(CastleTileFrame, indices) == 24, "SF2 tile indices");

enum {
    TILE_W = 64, TILE_H = 48,
    MASK_COLUMNS = (WIDESCREEN_CLIENT_WIDTH + 3 * TILE_W - 1) / TILE_W,
    MASK_ROWS = GAME_CLIENT_HEIGHT / TILE_H + 3,
    REPEAT_COLUMNS = GAME_CLIENT_WIDTH / TILE_W + 1,
    REPEAT_ROWS = GAME_CLIENT_HEIGHT / TILE_H + 1
};

static uint8_t g_mask[MASK_ROWS][MASK_COLUMNS];

static void DarkenRow(uint16_t *row, int width, bool rgb565) {
    /* Match the night sprite's quarter brightness and slight blue bias. */
    const uint16_t red_green = rgb565 ? 0xE700u : 0x7380u;
    for (int x = 0; x < width; ++x) {
        uint16_t pixel = row[x];
        row[x] = (uint16_t)(((pixel & red_green) | ((pixel & 31u) + 1u)) >> 2);
    }
}

void DarkenJiuquanMap(const CastleMapTarget *target) {
    uint16_t *row = target->pixels + target->border_y * target->pitch + target->border_x;
    for (int y = 0; y < GAME_CLIENT_HEIGHT; ++y, row += target->pitch)
        DarkenRow(row, WIDESCREEN_CLIENT_WIDTH, target->rgb565);
}

static int Wrap(int x, int period) {
    int offset = x % period;
    return offset < 0 ? offset + period : offset;
}

/* Read only the intersection with the JPEG. Opaque layers own their margins.
   A keyed layer leaves the background visible there. */
static void CopyLayer(const CastleMapLayer *layer, int x, int y, uint16_t *out,
                      int pitch, int width, int height, uint16_t key_mask) {
    int left = x < 0 ? -x : 0;
    int right = layer->width - x;
    if (right > width) right = width;
    for (int row = 0; row < height; ++row, out += pitch) {
        int sy = y + row;
        if (key_mask == 0 && (left || right < width || sy < 0 || sy >= layer->height))
            memset(out, 0, width * sizeof(*out));
        if (left >= right || sy < 0 || sy >= layer->height) continue;
        const uint16_t *src = layer->pixels + sy * layer->width + (x + left);
        if (key_mask == 0) {
            memcpy(out + left, src, (right - left) * sizeof(*out));
        } else {
            for (int dx = left; dx < right; ++dx, ++src)
                if (*src & key_mask) out[dx] = *src;
        }
    }
}

void DrawMapLayer(const CastleMapTarget *target, const CastleMapLayer *layer) {
    if (!layer || !layer->pixels || layer->width <= 0 || layer->height <= 0) return;
    uint16_t *out = target->pixels + target->border_y * target->pitch + target->border_x;
    if (!layer->scrolling) {
        uint16_t key = layer->kind == 2 || layer->kind == 10 ? 0x07FF :
                       layer->transparent > 0 ? 0xFFFF : 0;
        CopyLayer(layer, target->camera_x + layer->offset_x, target->camera_y + layer->offset_y,
                  out, target->pitch, WIDESCREEN_CLIENT_WIDTH, GAME_CLIENT_HEIGHT, key);
        return;
    }

    /* sub_4067A0 wraps at 640/480 even for the 800x600 mp2410 image.
       The repeat period and the source row stride are independent. */
    int w = layer->width < GAME_CLIENT_WIDTH ? layer->width : GAME_CLIENT_WIDTH;
    int h = layer->height < GAME_CLIENT_HEIGHT ? layer->height : GAME_CLIENT_HEIGHT;
    int start = Wrap(-layer->scroll_x, w);
    for (int y = 0; y < GAME_CLIENT_HEIGHT; ++y, out += target->pitch) {
        const uint16_t *row = layer->pixels + Wrap(y - layer->scroll_y, h) * layer->width;
        int sx = start;
        for (int x = 0; x < WIDESCREEN_CLIENT_WIDTH; sx = 0) {
            int count = w - sx;
            if (count > WIDESCREEN_CLIENT_WIDTH - x) count = WIDESCREEN_CLIENT_WIDTH - x;
            memcpy(out + x, row + sx, count * sizeof(*out));
            x += count;
        }
    }
}

void ClearMapMask(void) {
    memset(g_mask, 0, sizeof(g_mask));
}

void MarkMapMask(int left, int top, int right, int bottom) {
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right >= MASK_COLUMNS) right = MASK_COLUMNS - 1;
    if (bottom >= MASK_ROWS) bottom = MASK_ROWS - 1;
    if (right < left) return;
    for (int y = top; y <= bottom; ++y)
        memset(&g_mask[y][left], 1, right - left + 1);
}

static const uint8_t *TileData(const CastleMapTiles *tiles, int col, int row) {
    const CastleTileFrame *frame = tiles->frame;
    int index = frame->indices[row * frame->columns + col];
    if (index < 0) return NULL;
    return tiles->data + tiles->offsets[index];
}

void DrawMapMask(const CastleMapTarget *target, const CastleMapTiles *tiles,
                 const CastleMapLayer *layer, bool night, CastleMaskBlit blit) {
    if (!layer || !layer->pixels || layer->width <= 0 || layer->height <= 0 ||
        !tiles || !tiles->frame || !tiles->data || !tiles->offsets ||
        tiles->column < 0 || tiles->row < 0) return;
    uint16_t underlay[TILE_W * TILE_H];
    for (int j = 0; j < tiles->rows && tiles->row + j < tiles->frame->rows; ++j) {
        int y = tiles->screen_y + j * TILE_H;
        if (y < 0 || y > target->height - TILE_H || y / TILE_H >= MASK_ROWS) continue;
        for (int i = 0; i < tiles->columns && tiles->column + i < tiles->frame->columns; ++i) {
            int x = tiles->screen_x + i * TILE_W;
            if (x < 0 || x > target->pitch - TILE_W || x / TILE_W >= MASK_COLUMNS ||
                !g_mask[y / TILE_H][x / TILE_W]) continue;
            const uint8_t *data = TileData(tiles, tiles->column + i, tiles->row + j);
            if (!data) continue;
            CopyLayer(layer, target->camera_x + x - target->border_x,
                      target->camera_y + y - target->border_y, underlay, TILE_W, TILE_W, TILE_H, 0);
            if (night) DarkenRow(underlay, TILE_W * TILE_H, target->rgb565);
            blit(TILE_W, TILE_H, data, underlay,
                 target->pitch, target->height, target->pixels, x, y);
        }
    }
}

void DrawMapTiles(const CastleMapTarget *target, const CastleMapTiles *tiles,
                  int camera_delta, CastleTileBlit blit) {
    if (!tiles || !tiles->frame || !tiles->data || !tiles->offsets ||
        tiles->frame->columns < REPEAT_COLUMNS || tiles->frame->rows < REPEAT_ROWS)
        return;
    /* Repeat the original 11x11 SF2 cells without indexing extra columns. */
    for (int j = 0; j < REPEAT_ROWS; ++j) {
        int y = Wrap(tiles->y + j * TILE_H, REPEAT_ROWS * TILE_H);
        if (y > target->height - TILE_H) continue;
        for (int i = 0; i < REPEAT_COLUMNS; ++i) {
            const uint8_t *data = TileData(tiles, i, j);
            if (!data) continue;
            int x = Wrap(tiles->x - camera_delta + i * TILE_W, REPEAT_COLUMNS * TILE_W);
            for (; x <= target->pitch - TILE_W; x += REPEAT_COLUMNS * TILE_W)
                blit(TILE_W, TILE_H, data, target->pitch,
                     target->height, target->pixels, x, y);
        }
    }
}
