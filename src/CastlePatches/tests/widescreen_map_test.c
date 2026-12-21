#include "../runtime/widescreen_map.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

enum { PITCH = 992, HEIGHT = 576, X = 64, Y = 48 };
static uint16_t video[HEIGHT][PITCH], image[800 * 600];
static CastleMapTarget target = {&video[0][0], PITCH, HEIGHT, X, Y, 0, 0, true};

static void TestScrolling(int width, int height, int dx, int dy) {
    CastleMapLayer layer = {
        .scrolling = 1, .scroll_x = dx, .scroll_y = dy,
        .pixels = image, .width = width, .height = height
    };
    memset(video, 0xAA, sizeof(video));
    DrawMapLayer(&target, &layer);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < PITCH; ++x) {
            uint16_t expected = 0xAAAA;
            if (x >= X && y >= Y && x < X + 864 && y < Y + 480)
                expected = image[((y - Y + 480 - dy % 480) % 480) * width + (x - X + 640 - dx % 640) % 640];
            CHECK(video[y][x] == expected);
        }
    }
}

static void TestClipping(void) {
    CastleMapLayer layer = {.pixels = image, .width = 640, .height = 480};
    target.camera_x = -112;
    target.camera_y = -1;
    memset(video, 0xAA, sizeof(video));
    DrawMapLayer(&target, &layer);
    CHECK(video[Y][X + 112] == 0 && video[Y + 1][X + 111] == 0);
    CHECK(video[Y + 1][X + 112] == image[0] && video[Y + 1][X + 751] == image[639]);
    CHECK(video[Y + 1][X + 752] == 0 && video[Y + 1][X + 864] == 0xAAAA);
    target.camera_x = 639;
    target.camera_y = 479;
    DrawMapLayer(&target, &layer);
    CHECK(video[Y][X] == image[640 * 480 - 1] && !video[Y][X + 1] && !video[Y + 1][X]);
    target.camera_x = target.camera_y = 0;
    image[0] = 0;
    image[1] = 0xF800;
    image[2] = 0x001F;
    layer.transparent = 1;
    memset(video, 0xAA, sizeof(video));
    DrawMapLayer(&target, &layer);
    CHECK(video[Y][X] == 0xAAAA && video[Y][X + 1] == 0xF800 && video[Y][X + 640] == 0xAAAA);
    layer.kind = 10;
    video[Y][X + 1] = 123;
    DrawMapLayer(&target, &layer);
    CHECK(video[Y][X + 1] == 123 && video[Y][X + 2] == 0x001F);
    layer.offset_x = 640;
    DrawMapLayer(&target, &layer);
    CHECK(video[Y][X + 1] == 123);

    /* Fully offscreen layers must not wrap back into the visible area. */
    layer.offset_x = target.camera_x = INT32_MIN;
    video[Y][X + 2] = 321;
    DrawMapLayer(&target, &layer);
    CHECK(video[Y][X + 2] == 321);
    layer.kind = layer.transparent = 0;
    DrawMapLayer(&target, &layer);
    CHECK(video[Y][X + 1] == 0 && video[Y][X + 2] == 0);
    target.camera_x = 0;
    layer.offset_x = 0;
    layer.width = INT32_MAX;
    DrawMapLayer(&target, &layer);
    CHECK(video[Y][X + 1] == 0);
}

static int mask_calls;
static uint16_t mask_pixel;

static int16_t __cdecl Mask(int w, int h, const uint8_t *data, const uint16_t *src,
                             int pitch, int height, uint16_t *pixels, int x, int y) {
    CHECK(w == X && h == Y && pitch == PITCH && height == HEIGHT && pixels == target.pixels);
    CHECK(x == 896 && y == Y && *data == 13);
    CHECK(src[0] == mask_pixel && src[31] == mask_pixel && src[32] == 0);
    ++mask_calls;
    return 0;
}

static int16_t __cdecl Tile(int w, int h, const uint8_t *data, int pitch, int height,
                             uint16_t *pixels, int x, int y) {
    CHECK(w == X && h == Y && pitch == PITCH && height == HEIGHT && pixels == target.pixels);
    CHECK(x >= 0 && x + w <= pitch && y >= 0 && y + h <= height);
    for (int j = y; j < y + h; ++j)
        for (int i = x; i < x + w; ++i) {
            CHECK(video[j][i] == 0);
            video[j][i] = (uint16_t)(*data + 1);
        }
    return 0;
}

static void TestTiles(void) {
    uint8_t data[121];
    uint32_t offsets[121];
    CastleTileFrame *frame = calloc(1, sizeof(*frame) + 121 * sizeof(int16_t));
    CHECK(frame != NULL);
    for (int i = 0; i < 121; ++i) {
        data[i] = (uint8_t)i;
        offsets[i] = i;
        frame->indices[i] = (int16_t)i;
    }
    frame->columns = 15;
    frame->rows = 2;
    CastleMapTiles tiles = {.frame = frame, .offsets = offsets, .data = data,
                            .screen_x = X, .screen_y = Y, .columns = 15, .rows = 2};
    CastleMapLayer layer = {.pixels = image, .width = 864, .height = 480};
    memset(image, 0xFF, sizeof(image));
    ClearMapMask();
    MarkMapMask(14, 1, 18, 1);
    mask_pixel = 0x39C8;
    DrawMapMask(&target, &tiles, &layer, true, Mask);
    CHECK(mask_calls == 1);
    ClearMapMask();
    DrawMapMask(&target, &tiles, &layer, false, Mask);
    CHECK(mask_calls == 1);
    mask_pixel = 0xFFFF;
    MarkMapMask(14, 1, 14, 1);
    DrawMapMask(&target, &tiles, &layer, false, Mask);
    CHECK(mask_calls == 2);

    frame->columns = frame->rows = 11;
    tiles.y = 527;
    memset(video, 0, sizeof(video));
    DrawMapTiles(&target, &tiles, 1, Tile);
    for (int y = Y; y < Y + 480; ++y)
        for (int x = X; x < X + 864; ++x)
            CHECK(video[y][x] == 1 + ((x + 1) / X) % 11 + 11 * (((y + 1) / Y) % 11));

    /* Null or zero-sized inputs must return without calling the blitters. */
    int calls_before = mask_calls;
    CastleMapLayer empty_layer = {.pixels = image, .width = 0, .height = 480};
    CastleMapTiles incomplete_tiles = {.frame = frame, .data = NULL, .offsets = offsets};
    DrawMapMask(&target, NULL, &layer, false, Mask);
    DrawMapMask(&target, &incomplete_tiles, &layer, false, Mask);
    DrawMapMask(&target, &tiles, &empty_layer, false, Mask);
    DrawMapTiles(&target, NULL, 0, Tile);
    DrawMapTiles(&target, &incomplete_tiles, 0, Tile);
    CHECK(mask_calls == calls_before);
    free(frame);
}

int main(void) {
    for (size_t i = 0; i < sizeof(image) / sizeof(*image); ++i)
        image[i] = (uint16_t)(i * 73 + 13);
    TestScrolling(640, 480, 2, 2);
    TestScrolling(640, 480, 640, 480);
    TestScrolling(800, 600, 0, 2);
    TestScrolling(640, 480, INT32_MIN, INT32_MIN);
    TestClipping();
    TestTiles();
    return 0;
}
