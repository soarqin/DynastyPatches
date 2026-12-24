#include "../castle_addresses.h"
#include "widescreen_backdrop.h"
#include "widescreen_map.h"
#include "widescreen_transition.h"

#include <stddef.h>
#include <string.h>

_Static_assert(sizeof(uintptr_t) == 4, "Castle renderer requires a 32-bit runtime");

enum {
    SIDE_WIDTH = WIDESCREEN_SIDE_WIDTH,
    SIDE_PIXELS_PER_ROW = SIDE_WIDTH * 2,
    BATTLE_MARGIN = 80,
    BATTLE_WIDTH = GAME_CLIENT_WIDTH + 2 * BATTLE_MARGIN,
    SHAKE_LIMIT = 8,
    TILE_WIDTH = 64,
    TILE_HEIGHT = 48,
    LAYER_PITCH = 16 * TILE_WIDTH,
    LAYER_HEIGHT = GAME_CLIENT_HEIGHT + 2 * TILE_HEIGHT,
};

/* Drawing and input refer to different frames until the next upload. */
static struct {
    uintptr_t renderer;
    const uint16_t *pixels;
    bool rgb565, drawing, presented;
    enum { HOLD_NONE, HOLD_MAP, HOLD_FADE } hold;
} g_battle;

/* One raw map snapshot feeds the tinted side strips and the held menu frame. */
static struct {
    uintptr_t renderer;
    uintptr_t source;
    uintptr_t scene;
    bool valid;
    bool rgb565;
    uint16_t pixels[GAME_CLIENT_HEIGHT][WIDESCREEN_CLIENT_WIDTH];
    uint16_t tinted[GAME_CLIENT_HEIGHT][SIDE_PIXELS_PER_ROW];
    int prepared_color;
} g_backdrop;
static int g_backdrop_color;
static struct {
    bool valid;
    bool rgb565;
    int color;
    uint16_t pixels[65536];
    uint16_t side_pixels[65536];
} g_tint;

void InvalidateMapBackdrop(uintptr_t scene) {
    if (g_backdrop.scene == scene) g_backdrop.valid = false;
    if (!g_backdrop.valid) g_battle.hold = HOLD_NONE;
}

void ResetMapBackdrop(void) {
    g_backdrop.valid = false;
    g_backdrop_color = 0;
    memset(&g_battle, 0, sizeof(g_battle));
}

void SetBackdropTransitionColor(int color) {
    g_backdrop_color = color < 0 ? 0 : color > CASTLE_TRANSITION_COLOR ? CASTLE_TRANSITION_COLOR : color;
}

static bool GetRendererBuffer(uintptr_t renderer, int32_t min_width, bool require_format,
                              CastleMapTarget *buffer) {
    if (renderer == 0) return false;

    uintptr_t mode = *(const uintptr_t *)(renderer + RENDERER_MODE_OFFSET);
    uintptr_t source = *(const uintptr_t *)(renderer + RENDERER_PIXELS_OFFSET);
    int32_t pitch = *(const int32_t *)(renderer + RENDERER_BUFFER_WIDTH_OFFSET);
    int32_t height = *(const int32_t *)(renderer + RENDERER_BUFFER_HEIGHT_OFFSET);
    int32_t x = *(const int32_t *)(renderer + RENDERER_BORDER_X_OFFSET);
    int32_t border_y = *(const int32_t *)(renderer + RENDERER_BORDER_Y_OFFSET);
    uint32_t format = *(const uint32_t *)(renderer + RENDERER_PIXEL_FORMAT_OFFSET);
    if (mode == 0 || source == 0 || x < 0 || border_y < 0 ||
        pitch < min_width || height < GAME_CLIENT_HEIGHT ||
        x > pitch - min_width || border_y > height - GAME_CLIENT_HEIGHT ||
        *(const uint32_t *)(renderer + RENDERER_PIXEL_BYTES_OFFSET) != sizeof(uint16_t) ||
        *(const uint32_t *)(mode + 0x04u) != WIDESCREEN_CLIENT_WIDTH ||
        *(const uint32_t *)(mode + 0x08u) != GAME_CLIENT_HEIGHT ||
        (require_format && format != 15u && format != 16u)) {
        return false;
    }
    if ((size_t)pitch > SIZE_MAX / sizeof(uint16_t) / (size_t)height) return false;
    *buffer = (CastleMapTarget){
        .pixels = (uint16_t *)source, .pitch = pitch, .height = height,
        .border_x = x, .border_y = border_y, .rgb565 = format == 16u
    };
    return true;
}

static bool GetMapBuffer(uintptr_t renderer, CastleMapTarget *buffer) {
    return GetRendererBuffer(renderer, WIDESCREEN_CLIENT_WIDTH, true, buffer);
}

bool GetMapTarget(uintptr_t renderer, const int32_t *camera, CastleMapTarget *target) {
    if (!camera || !target || !GetMapBuffer(renderer, target)) return false;
    target->camera_x = camera[0];
    target->camera_y = camera[1];
    return true;
}

static uint16_t *VisibleRow(const CastleMapTarget *buffer, size_t y) {
    return buffer->pixels + (buffer->border_y + y) * buffer->pitch + buffer->border_x;
}

/* Maximum continuous dark border across both variants and all frames of
   each FLR pair (tools/audit_castle_battle_backgrounds.py). Fixed per pair
   so a change of animation frame cannot make scenery slide sideways. */
static bool BattleTrim(const char *path, bool regular, int trim[2]) {
    static const uint8_t extra[][3] = {
        {2, 19, 22}, {13, 18, 16}, {17, 16, 21}, {21, 16, 19}, {24, 20, 16},
        {28, 16, 17}, {34, 16, 19}, {35, 16, 28}, {40, 21, 17}, {42, 16, 18},
        {43, 57, 16}, {47, 18, 16}, {54, 33, 20}, {61, 24, 26}, {65, 16, 17},
    };
    static const char prefix[] = "fight\\flr\\flr";
    if (_strnicmp(path, prefix, sizeof(prefix) - 1) != 0) return false;
    const char *id = path + sizeof(prefix) - 1;
    for (int i = 0; i < 4; ++i)
        if (id[i] < '0' || id[i] > '9') return false;
    if (_strnicmp(id + 4, ".sf2", sizeof(".sf2"))) return false;
    trim[0] = trim[1] = 16;
    if (!regular) return true;
    if ((id[0] != '6' && id[0] != '7') || id[1] != '0') return false;
    int group = (id[2] - '0') * 10 + id[3] - '0';
    if (group < 1 || group > 65) return false;
    for (size_t i = 0; i < sizeof(extra) / sizeof(extra[0]); ++i) {
        if (extra[i][0] == group) {
            trim[0] = extra[i][1];
            trim[1] = extra[i][2];
            break;
        }
    }
    return true;
}

/* Sample from the seam outwards. A quadratic curve spends more of the
   stretch at the outer edge. The innermost sample always abuts the center. */
static int MarginOffset(int d, int span, int last) {
    int curve = last / 2 < span - last ? last / 2 : span - last;
    return (d * (last * span + curve * (span - d)) + span * span / 2) / (span * span);
}

/* The renderer can present between the map suspension and the first
   battle draw, or between the last opaque fan and the next map draw. */
void HoldBattleEntry(void) {
    g_battle.hold = HOLD_MAP;
}

void MarkNativeDraw(void) {
    g_battle.hold = HOLD_NONE;
    /* A non-wide draw replaces the pixels, even between logic ticks. Keep
       the presented layout for input until the next upload. */
    if (!g_battle.drawing) g_battle.pixels = NULL;
}

/* FLR0020 starts a new frame. Only the fade drawn over an existing
   battle can hold the last opaque frame until the map resumes. */
bool BlitBattleSolid(void *resource, uintptr_t destination, int mode, int a, int b, int c, UiSpriteBlitFn blit) {
    if (!blit(resource, NULL, destination, GAME_CLIENT_WIDTH, 0, mode, a, b, c) ||
        !blit(resource, NULL, destination, 0, 0, mode, a, b, c)) return false;
    if (g_battle.drawing && mode == 0) g_battle.hold = HOLD_FADE;
    return true;
}

static bool BattleTargetMatches(uintptr_t renderer) {
    return renderer && renderer == g_battle.renderer && g_battle.pixels &&
        g_battle.pixels == *(const uint16_t *const *)(renderer + RENDERER_PIXELS_OFFSET) &&
        *(const uint32_t *)(renderer + RENDERER_PIXEL_FORMAT_OFFSET) == (g_battle.rgb565 ? 16u : 15u);
}

bool DrawingBattleFrame(uintptr_t renderer) {
    return g_battle.drawing && BattleTargetMatches(renderer);
}

void PrepareBattleBackdrop(uintptr_t renderer, bool retain_pixels) {
    /* A skipped tick may present the previous pixels only on the same surface. */
    g_battle.presented = (g_battle.drawing || (retain_pixels && g_battle.presented)) &&
                         BattleTargetMatches(renderer);
    g_battle.drawing = false;
}

bool BattleFramePresented(void) {
    return g_battle.presented;
}

/* 0x429AF0 reserves the last tile column and row. Decode all 13 columns
   once, including their padding, then reuse the scratch space for zoom. */
static uint16_t g_layer[LAYER_HEIGHT][LAYER_PITCH];

static int BattleInset(int zoom) {
    return (zoom * WIDESCREEN_CLIENT_WIDTH + GAME_CLIENT_WIDTH) / (2 * GAME_CLIENT_WIDTH);
}

/* Tracking a far-side actor can move the image farther than the zoom
   inset (e.g. 219 vs 189). Stretch only the exposed margin. A scripted
   camera sweep of +/-800, on the other hand, takes the whole scene away. */
static void BattleLayerColumns(int *columns, int pan, int shake, int zoom, const int trim[2]) {
    int inset = zoom > 0 && zoom < GAME_CLIENT_WIDTH ? BattleInset(zoom) : 0;
    bool sweep = pan < -GAME_CLIENT_WIDTH / 2 || pan > GAME_CLIENT_WIDTH / 2;
    if (sweep) pan = pan * WIDESCREEN_CLIENT_WIDTH / BATTLE_WIDTH;
    for (int i = 0; i < WIDESCREEN_CLIENT_WIDTH; ++i) {
        int u = i - SIDE_WIDTH - pan;
        if ((unsigned)u < GAME_CLIENT_WIDTH) {
            columns[i] = BATTLE_MARGIN + u - shake;
            continue;
        }
        int side = u >= GAME_CLIENT_WIDTH;
        int d = side ? u - GAME_CLIENT_WIDTH : -1 - u;
        int extra = (side ? -pan : pan) - inset;
        int span = SIDE_WIDTH - 1 + (!sweep && extra > 0 ? extra : 0);
        if (d > span) {
            columns[i] = -1;
            continue;
        }
        int last = BATTLE_MARGIN - trim[side] + (side ? shake : -shake) - 1;
        int offset = MarginOffset(d, span, last);
        columns[i] = BATTLE_MARGIN - shake + (side ? GAME_CLIENT_WIDTH + offset : -1 - offset);
    }
}

static uint16_t MixBattlePixel(uint16_t src, uint16_t dst, unsigned weight, bool rgb565) {
    unsigned rb = rgb565 ? 0xF81Fu : 0x7C1Fu;
    unsigned green = rgb565 ? 0x07E0u : 0x03E0u;
    unsigned inv = 16 - weight;
    return (uint16_t)(((((src & rb) * weight + (dst & rb) * inv) >> 4) & rb) |
                      ((((src & green) * weight + (dst & green) * inv) >> 4) & green));
}

bool DrawBattleLayer(uintptr_t renderer, void *resource, uintptr_t destination,
                     int x, int y, int mode, int a, int b, int c, int zoom, UiSpriteBlitFn blit) {
    /* A failed or unsupported draw must not inherit the preceding layout. */
    g_battle.hold = HOLD_NONE;
    g_battle.drawing = false;
    g_battle.pixels = NULL;
    CastleMapTarget buffer;
    const uintptr_t *target = (const uintptr_t *)destination;
    const uint8_t *sf2 = resource;
    if (!sf2 || !target || !blit || !GetMapBuffer(renderer, &buffer) ||
        target[0] != (uintptr_t)buffer.border_x || target[1] != (uintptr_t)buffer.border_y ||
        target[2] != (uintptr_t)buffer.pitch || target[3] != (uintptr_t)buffer.height ||
        target[4] != (uintptr_t)buffer.pixels || (mode != 0 && (mode != 1 || (unsigned)a > 16))) return false;
    const uint8_t *header = *(const uint8_t *const *)(sf2 + BATTLE_SF2_HEADER_OFFSET);
    const uint32_t *layer = *(const uint32_t *const *)(sf2 + BATTLE_SF2_LAYER_OFFSET);
    static const uint16_t tiles[] = {TILE_WIDTH, TILE_HEIGHT};
    if (!header || !layer || memcmp(header + 7, tiles, sizeof(tiles))) return false;
    const char *path = (const char *)sf2 + BATTLE_SF2_PATH_OFFSET;
    static const char flash[] = "fight\\flr\\flr0020.sf2";
    if (layer[0] == 0x000A000Au && layer[1] == GAME_CLIENT_WIDTH && layer[2] == GAME_CLIENT_HEIGHT &&
        !sf2[BATTLE_SF2_BACKGROUND_OFFSET] && !_strnicmp(path, flash, sizeof(flash))) {
        if (!BlitBattleSolid(resource, destination, mode, a, b, c, blit)) return false;
    } else {
        if (layer[0] != 0x000D000Du || layer[1] != BATTLE_WIDTH || (layer[2] != 600 && layer[2] != 596) ||
            x < -1024 || x > 1024 || y < -768 || y > 768) return false;
        int trim[2];
        if (!BattleTrim(path, sf2[BATTLE_SF2_BACKGROUND_OFFSET] != 0, trim)) return false;
        uintptr_t scratch[] = {TILE_WIDTH, TILE_HEIGHT, LAYER_PITCH, LAYER_HEIGHT,
                               (uintptr_t)g_layer, target[5]};
        memset(g_layer, 0, sizeof(g_layer));
        if (y > -(int)layer[2] && y < GAME_CLIENT_HEIGHT &&
            !blit(resource, NULL, (uintptr_t)scratch, 0, y, 0, 0, 0, 0)) return false;
        int samples[WIDESCREEN_CLIENT_WIDTH];
        /* Small shakes move the seam across the source while the outermost
           samples stay fixed. A pan moves the extended image as a whole. */
        int shift = x + BATTLE_MARGIN;
        int shake = shift >= -SHAKE_LIMIT && shift <= SHAKE_LIMIT ? shift : 0;
        int pan = shift - shake;
        BattleLayerColumns(samples, pan, shake, zoom, trim);
        for (int row = 0; row < GAME_CLIENT_HEIGHT; ++row) {
            const uint16_t *src = g_layer[TILE_HEIGHT + row] + TILE_WIDTH;
            uint16_t *dst = VisibleRow(&buffer, row);
            if (!mode && !pan) {
                /* The 640 center columns are contiguous on ordinary frames. */
                memcpy(dst + SIDE_WIDTH, src + samples[SIDE_WIDTH], GAME_CLIENT_WIDTH * sizeof(*dst));
                for (int i = 0; i < SIDE_WIDTH; ++i) {
                    int right = SIDE_WIDTH + GAME_CLIENT_WIDTH + i;
                    dst[i] = src[samples[i]];
                    dst[right] = src[samples[right]];
                }
                continue;
            }
            for (int i = 0; i < WIDESCREEN_CLIENT_WIDTH; ++i) {
                uint16_t pixel = samples[i] >= 0 ? src[samples[i]] : 0;
                dst[i] = mode ? MixBattlePixel(pixel, dst[i], (unsigned)a, buffer.rgb565) : pixel;
            }
        }
    }
    g_battle.renderer = renderer;
    g_battle.pixels = buffer.pixels;
    g_battle.rgb565 = buffer.rgb565;
    g_battle.drawing = true;
    return true;
}

bool ZoomBattleWorld(uintptr_t renderer, int zoom) {
    CastleMapTarget buffer;
    if (zoom <= 0 || zoom >= GAME_CLIENT_WIDTH || !DrawingBattleFrame(renderer) ||
        !GetMapBuffer(renderer, &buffer)) return false;
    /* Match the native 3*z/8 vertical inset and scale the horizontal one
       with the view. Sample the composed world before drawing any HUD. */
    int left = BattleInset(zoom);
    int top = 3 * zoom / 8;
    int width = WIDESCREEN_CLIENT_WIDTH - 2 * left;
    int height = GAME_CLIENT_HEIGHT - 2 * top;
    if (width <= 0 || height <= 0) return false;
    int columns[WIDESCREEN_CLIENT_WIDTH];
    for (int i = 0; i < WIDESCREEN_CLIENT_WIDTH; ++i) columns[i] = i * width / WIDESCREEN_CLIENT_WIDTH;
    for (int j = 0; j < height; ++j)
        memcpy(g_layer[j], VisibleRow(&buffer, top + j) + left, width * sizeof(uint16_t));
    for (int j = 0; j < GAME_CLIENT_HEIGHT; ++j) {
        const uint16_t *src = g_layer[j * height / GAME_CLIENT_HEIGHT];
        uint16_t *dst = VisibleRow(&buffer, j);
        for (int i = 0; i < WIDESCREEN_CLIENT_WIDTH; ++i) dst[i] = src[columns[i]];
    }
    return true;
}

void CaptureMapBackdrop(uintptr_t renderer, uintptr_t scene) {
    CastleMapTarget buffer;
    g_battle.hold = HOLD_NONE;
    g_backdrop.valid = false;
    if (!scene || !GetMapBuffer(renderer, &buffer)) return;

    for (size_t line = 0; line < GAME_CLIENT_HEIGHT; ++line) {
        const uint16_t *row = VisibleRow(&buffer, line);
        memcpy(g_backdrop.pixels[line], row, sizeof(g_backdrop.pixels[line]));
    }
    g_backdrop.renderer = renderer;
    g_backdrop.source = (uintptr_t)buffer.pixels;
    g_backdrop.scene = scene;
    g_backdrop.rgb565 = buffer.rgb565;
    g_backdrop.prepared_color = -1;
    g_backdrop.valid = true;
}

static void PrepareTint(bool rgb565, int color) {
    if (g_tint.valid && g_tint.rgb565 == rgb565 && g_tint.color == color) return;
    for (uint32_t pixel = 0; pixel < 65536u; ++pixel) {
        uint32_t red = (pixel >> (rgb565 ? 11u : 10u)) & 31u;
        uint32_t green = (pixel >> 5u) & (rgb565 ? 63u : 31u);
        uint32_t blue = pixel & 31u;
        red = (red << 3u) | (red >> 2u);
        green = rgb565 ? (green << 2u) | (green >> 4u) : (green << 3u) | (green >> 2u);
        blue = (blue << 3u) | (blue >> 2u);
        /* Weighted luminance, followed by a 50% black mask. */
        uint32_t gray = ((77u * red + 150u * green + 29u * blue + 128u) >> 8u) / 2u;
        uint32_t weight = (uint32_t)color;
        uint32_t inverse = CASTLE_TRANSITION_COLOR - weight;
        red = (red * weight + gray * inverse + 7u) / CASTLE_TRANSITION_COLOR;
        green = (green * weight + gray * inverse + 7u) / CASTLE_TRANSITION_COLOR;
        blue = (blue * weight + gray * inverse + 7u) / CASTLE_TRANSITION_COLOR;
        g_tint.side_pixels[pixel] =
            (uint16_t)(((red >> 3u) << 11u) | ((green >> 2u) << 5u) | (blue >> 3u));
        g_tint.pixels[pixel] = rgb565 ? g_tint.side_pixels[pixel] :
            (uint16_t)(((red >> 3u) << 10u) | ((green >> 3u) << 5u) | (blue >> 3u));
    }
    g_tint.rgb565 = rgb565;
    g_tint.color = color;
    g_tint.valid = true;
}

static void PrepareTintedBackdrop(void) {
    if (g_backdrop.prepared_color == g_backdrop_color) return;
    PrepareTint(g_backdrop.rgb565, g_backdrop_color);
    for (size_t y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
        const uint16_t *right = g_backdrop.pixels[y] + WIDESCREEN_CLIENT_WIDTH - SIDE_WIDTH;
        for (size_t x = 0; x < SIDE_WIDTH; ++x) {
            g_backdrop.tinted[y][x] = g_tint.side_pixels[g_backdrop.pixels[y][x]];
            g_backdrop.tinted[y][SIDE_WIDTH + x] = g_tint.side_pixels[right[x]];
        }
    }
    g_backdrop.prepared_color = g_backdrop_color;
}

static bool BackdropMatchesBuffer(uintptr_t renderer, uintptr_t scene, const CastleMapTarget *buffer) {
    return g_backdrop.valid && g_backdrop.renderer == renderer && g_backdrop.scene == scene &&
        g_backdrop.source == (uintptr_t)buffer->pixels && g_backdrop.rgb565 == buffer->rgb565;
}

static bool GetTransitionBuffer(uintptr_t renderer, uintptr_t scene, CastleMapTarget *buffer) {
    return GetMapBuffer(renderer, buffer) && BackdropMatchesBuffer(renderer, scene, buffer);
}

bool HasTransitionBackdrop(uintptr_t renderer, uintptr_t scene) {
    CastleMapTarget buffer;
    return GetTransitionBuffer(renderer, scene, &buffer);
}

/* 0x44E5CA uses four run types: sequential indices, holes, individual
   indices, and a constant index. Keep the holes over the live battle. */
static bool FragmentRow(const uint8_t **cursor, size_t *remaining, uint32_t *indices) {
    int x = 0;
    while (x < GAME_CLIENT_WIDTH) {
        if (!*remaining) return false;
        uint8_t tag = *(*cursor)++;
        --*remaining;
        int count = (tag & 63) + 1;
        int type = tag >> 6;
        if (count > GAME_CLIENT_WIDTH - x) return false;
        uint32_t index = UINT32_MAX;
        for (int i = 0; i < count; ++i) {
            if (type == 2 || (type != 1 && i == 0)) {
                if (*remaining < sizeof(index)) return false;
                memcpy(&index, *cursor, sizeof(index));
                *cursor += sizeof(index);
                *remaining -= sizeof(index);
            }
            indices[x++] = index;
            if (type == 0 && index != UINT32_MAX) ++index;
        }
    }
    return true;
}

void DrawBattleFragments(uintptr_t renderer, uintptr_t scene, const uint8_t *data, size_t size,
                         const uint16_t *snapshot, uint16_t *target, int pitch, int height, int x, int y) {
    CastleMapTarget buffer;
    if (!data || !snapshot || !GetMapBuffer(renderer, &buffer) || buffer.pixels != target ||
        buffer.pitch != pitch || buffer.height != height || buffer.border_x != x || buffer.border_y != y) return;
    bool map = BackdropMatchesBuffer(renderer, scene, &buffer);
    uint32_t indices[GAME_CLIENT_WIDTH];
    for (int j = 0; j < GAME_CLIENT_HEIGHT; ++j) {
        if (!FragmentRow(&data, &size, indices)) return;
        uint16_t *dst = VisibleRow(&buffer, j);
        for (int i = 0; i < WIDESCREEN_CLIENT_WIDTH; ++i) {
            int u = i * GAME_CLIENT_WIDTH;
            uint32_t index = indices[u / WIDESCREEN_CLIENT_WIDTH];
            if (index >= GAME_CLIENT_WIDTH * GAME_CLIENT_HEIGHT) continue;
            if (map) {
                /* Rescale both the mask and its source coordinates, carrying
                   the subpixel phase so an identity frame stays pixel exact. */
                uint32_t sx = ((index % GAME_CLIENT_WIDTH) * WIDESCREEN_CLIENT_WIDTH +
                               u % WIDESCREEN_CLIENT_WIDTH) / GAME_CLIENT_WIDTH;
                dst[i] = g_backdrop.pixels[index / GAME_CLIENT_WIDTH][sx];
            } else {
                dst[i] = snapshot[index];
            }
        }
    }
}

bool ApplyMapTransition(uintptr_t renderer, int color) {
    CastleMapTarget buffer;
    if (color < 0 || color > CASTLE_TRANSITION_COLOR || !GetMapBuffer(renderer, &buffer)) return false;
    SetBackdropTransitionColor(color);
    if (color == CASTLE_TRANSITION_COLOR) return true;
    PrepareTint(buffer.rgb565, color);
    for (size_t y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
        uint16_t *row = VisibleRow(&buffer, y);
        for (size_t x = 0; x < WIDESCREEN_CLIENT_WIDTH; ++x) row[x] = g_tint.pixels[row[x]];
    }
    return true;
}

bool DrawTransitionBackdrop(uintptr_t renderer, uintptr_t scene, int color) {
    CastleMapTarget buffer;
    if (color < 0 || color > CASTLE_TRANSITION_COLOR ||
        !GetTransitionBuffer(renderer, scene, &buffer)) {
        return false;
    }
    SetBackdropTransitionColor(color);
    PrepareTint(buffer.rgb565, color);
    for (size_t y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
        uint16_t *row = VisibleRow(&buffer, y);
        for (size_t x = 0; x < GAME_CLIENT_WIDTH; ++x) {
            row[x] = g_tint.pixels[g_backdrop.pixels[y][SIDE_WIDTH + x]];
        }
    }
    return true;
}

bool ComposeFixedFrame(uintptr_t renderer, uintptr_t scene, void *destination, int32_t destination_pitch) {
    CastleMapTarget buffer;
    if (destination == NULL) return false;
    int64_t pitch_bytes = destination_pitch;
    if (pitch_bytes < 0) pitch_bytes = -pitch_bytes;
    if (pitch_bytes < WIDESCREEN_CLIENT_WIDTH * (int64_t)sizeof(uint16_t) ||
        pitch_bytes > PTRDIFF_MAX / (GAME_CLIENT_HEIGHT - 1)) return false;

    bool wide = GetMapBuffer(renderer, &buffer);
    bool use_map = wide && BackdropMatchesBuffer(renderer, scene, &buffer);
    if ((g_battle.hold == HOLD_MAP && use_map) ||
        (g_battle.hold == HOLD_FADE && wide && BattleTargetMatches(renderer))) {
        for (size_t y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
            const uint16_t *row = g_battle.hold == HOLD_MAP ? g_backdrop.pixels[y] : VisibleRow(&buffer, y);
            memcpy((uint8_t *)destination + (ptrdiff_t)y * destination_pitch, row, sizeof(g_backdrop.pixels[y]));
        }
        return true;
    }
    if (use_map) {
        PrepareTintedBackdrop();
    } else if (!wide && !GetRendererBuffer(renderer, GAME_CLIENT_WIDTH, false, &buffer)) {
        return false;
    }

    /* Upload directly from the normal CPU buffer. Never read pixels back from
       the DirectDraw destination or lock it a second time after game upload. */
    for (size_t y = 0; y < GAME_CLIENT_HEIGHT; ++y) {
        const uint16_t *source_row = VisibleRow(&buffer, y);
        uint16_t *pixels = (uint16_t *)((uint8_t *)destination + (ptrdiff_t)y * destination_pitch);
        memcpy(pixels + SIDE_WIDTH, source_row, GAME_CLIENT_WIDTH * sizeof(uint16_t));
        if (use_map) {
            const uint16_t *sides = g_backdrop.tinted[y];
            memcpy(pixels, sides, SIDE_WIDTH * sizeof(uint16_t));
            memcpy(pixels + SIDE_WIDTH + GAME_CLIENT_WIDTH, sides + SIDE_WIDTH,
                   SIDE_WIDTH * sizeof(uint16_t));
        } else {
            memset(pixels, 0, SIDE_WIDTH * sizeof(uint16_t));
            memset(pixels + SIDE_WIDTH + GAME_CLIENT_WIDTH, 0, SIDE_WIDTH * sizeof(uint16_t));
        }
    }
    return true;
}
