#include "display_mode.h"
#include "../window_scale.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static wchar_t g_log_path[MAX_PATH];

/* Time one short sample of ordinary frames per run, excluding movie playback.
   Don't log every frame: file I/O would perturb the timings being measured. */
void CastleTimeFrame(CastleFrameStage stage) {
    static LARGE_INTEGER times[FRAME_FLIP + 1];
    static int64_t total[FRAME_FLIP + 1];
    static int frames;
    static CastleFrameStage next;
    if (!*g_log_path || frames >= 60) return;
    if (stage == FRAME_START) next = FRAME_START;
    if (stage != next) return;
    QueryPerformanceCounter(&times[stage]);
    if (stage != FRAME_FLIP) {
        next = stage + 1;
        return;
    }
    next = FRAME_START;
    for (int i = 1; i <= FRAME_FLIP; ++i)
        total[i] += times[i].QuadPart - times[i - 1].QuadPart;
    if (++frames != 60) return;
    LARGE_INTEGER frequency;
    FILE *file;
    if (!QueryPerformanceFrequency(&frequency) || _wfopen_s(&file, g_log_path, L"a") != 0) return;
    static const char *const labels[] = {"shader", "scale", "getDC", "copy", "releaseDC", "flip"};
    fprintf(file, "pid=%lu %d frames mean_ms", GetCurrentProcessId(), frames);
    for (int i = 1; i <= FRAME_FLIP; ++i)
        fprintf(file, " %s=%.3f", labels[i - 1], total[i] * 1000.0 / frequency.QuadPart / frames);
    fputc('\n', file);
    fclose(file);
}

void CastleEnableDisplayLog(HINSTANCE instance) {
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(instance, path, ARRAYSIZE(path));
    if (!length || length >= ARRAYSIZE(path)) return;
    wchar_t *name = wcsrchr(path, L'\\');
    if (!name) return;
    name[1] = L'\0';
    if (_snwprintf_s(g_log_path, ARRAYSIZE(g_log_path), _TRUNCATE,
                     L"%lsCastlePatches.display.log", path) < 0) g_log_path[0] = L'\0';
}

static FILE *OpenDisplayEvent(void) {
    FILE *file;
    if (_wfopen_s(&file, g_log_path, L"a") != 0) return NULL;
    SYSTEMTIME time;
    GetLocalTime(&time);
    fprintf(file, "%02u:%02u:%02u.%03u pid=%lu ", time.wHour, time.wMinute,
            time.wSecond, time.wMilliseconds, GetCurrentProcessId());
    return file;
}

void CastleLogDisplayEvent(UINT message, WPARAM w_param, LPARAM l_param) {
    if (!*g_log_path) return;
    if (message == WM_ERASEBKGND) {
        /* Coalesce bursts of invalidations without logging every frame. */
        static DWORD last;
        static bool logged;
        DWORD now = GetTickCount();
        if (logged && now - last < 1000) return;
        logged = true;
        last = now;
    }
    FILE *file = OpenDisplayEvent();
    if (!file) return;
    if (message == WM_ERASEBKGND)
        fputs("WM_ERASEBKGND suppressed\n", file);
    else if (message == WM_ACTIVATEAPP)
        fprintf(file, "WM_ACTIVATEAPP active=%d\n", w_param != 0);
    else if (message == WM_DISPLAYCHANGE)
        fprintf(file, "WM_DISPLAYCHANGE %ux%u %u bpp\n", LOWORD(l_param), HIWORD(l_param), (unsigned)w_param);
    fclose(file);
}

/* Log each result category only once, even for persistent driver errors. */
static void LogBlit(bool windowed, bool gdi, bool shader, RECT source, RECT dest, RECT bounds, HRESULT result) {
    static bool reported[2][3][2];
    bool *seen = &reported[source.right == WIDESCREEN_CLIENT_WIDTH][shader ? 2 : gdi][FAILED(result)];
    if (!*g_log_path || *seen) return;
    *seen = true;
    FILE *file = OpenDisplayEvent();
    if (!file) return;
    fprintf(file, "%s %s %ldx%ld -> %ldx%ld at %ld,%ld on %ldx%ld hr=0x%08lX\n",
            windowed ? "window" : "exclusive", shader ? "GLSL+GDI" : gdi ? "GDI" : "DirectDraw",
            source.right, source.bottom, dest.right - dest.left, dest.bottom - dest.top,
            dest.left, dest.top, bounds.right, bounds.bottom, (DWORD)result);
    fclose(file);
}

RECT CastleFitViewport(SIZE screen, bool widescreen) {
    int x = widescreen ? 16 : 4;
    int y = widescreen ? 9 : 3;
    LONG width = screen.cx, height = screen.cy;
    if ((int64_t)width * y >= (int64_t)height * x)
        width = (LONG)((int64_t)height * x / y);
    else
        height = (LONG)((int64_t)width * y / x);
    LONG left = (screen.cx - width) / 2;
    LONG top = (screen.cy - height) / 2;
    return (RECT){left, top, left + width, top + height};
}

static HRESULT TryDisplaySize(LPDIRECTDRAW4 draw, SIZE size, bool prefer_32bit) {
    /* WGL and GDI prefer a 32-bit display. The game always uploads RGB565. */
    HRESULT result = IDirectDraw4_SetDisplayMode(draw, size.cx, size.cy, prefer_32bit ? 32 : 16, 0, 0);
    if (FAILED(result))
        result = IDirectDraw4_SetDisplayMode(draw, size.cx, size.cy, prefer_32bit ? 16 : 32, 0, 0);
    return result;
}

HRESULT CastleSetFullscreenMode(CastleFullscreen *mode, LPDIRECTDRAW4 draw,
                                uint32_t scale4, bool widescreen, bool prefer_32bit) {
    SIZE requested = CastleOutputSize(scale4, widescreen);
    SIZE screen = requested;
    DDSURFACEDESC2 desktop = {.dwSize = sizeof(desktop)};
    HRESULT previous = IDirectDraw4_GetDisplayMode(draw, &desktop);
    HRESULT result = TryDisplaySize(draw, requested, prefer_32bit);
    if (FAILED(result) && SUCCEEDED(previous) && desktop.dwWidth && desktop.dwHeight &&
        (desktop.dwWidth != (DWORD)requested.cx || desktop.dwHeight != (DWORD)requested.cy)) {
        screen = (SIZE){(LONG)desktop.dwWidth, (LONG)desktop.dwHeight};
        result = TryDisplaySize(draw, screen, prefer_32bit);
    }
    if (FAILED(result) && (screen.cx != GAME_CLIENT_WIDTH || screen.cy != GAME_CLIENT_HEIGHT) &&
        (requested.cx != GAME_CLIENT_WIDTH || requested.cy != GAME_CLIENT_HEIGHT)) {
        screen = (SIZE){GAME_CLIENT_WIDTH, GAME_CLIENT_HEIGHT};
        result = TryDisplaySize(draw, screen, prefer_32bit);
    }
    if (FAILED(result)) return result;

    DDSURFACEDESC2 actual = {.dwSize = sizeof(actual)};
    if (SUCCEEDED(IDirectDraw4_GetDisplayMode(draw, &actual)) && actual.dwWidth && actual.dwHeight)
        screen = (SIZE){(LONG)actual.dwWidth, (LONG)actual.dwHeight};
    mode->screen = screen;
    mode->viewport = screen.cx == requested.cx && screen.cy == requested.cy
        ? (RECT){0, 0, screen.cx, screen.cy} : CastleFitViewport(screen, widescreen);
    return DD_OK;
}

/* The game presents on one thread. Copy only the active rows (Bink uses the
   left 640 pixels of a wide surface) and unlock before calling any GDI API. */
static uint16_t g_dib[WIDESCREEN_CLIENT_WIDTH * GAME_CLIENT_HEIGHT];
static uint32_t *g_scaled;
static size_t g_scaled_capacity;

void CastleReleaseScaleBuffer(void) {
    free(g_scaled);
    g_scaled = NULL;
    g_scaled_capacity = 0;
}

/* GDI stretching a 16-bit BI_BITFIELDS image into a 32-bit flip surface can
   take longer than an entire frame. Produce the same bottom-up, viewport-size
   BGRA layout as glReadPixels so GDI only has to copy it. */
static HRESULT ScaleFrame(const FrameColumns *columns, LONG height) {
    LONG source_width = columns->source[3], width = columns->output[3];
    static uint32_t bgra[65536];
    static bool colors_ready;
    if (width <= 0 || height <= 0 ||
        (size_t)width > PTRDIFF_MAX / sizeof(uint32_t) / ((size_t)height + 1))
        return DDERR_INVALIDRECT;

    /* Reserve one extra row for the horizontal source indices. */
    size_t count = (size_t)width * ((size_t)height + 1);
    if (count > g_scaled_capacity) {
        uint32_t *pixels = realloc(g_scaled, count * sizeof(*pixels));
        if (!pixels) return E_OUTOFMEMORY;
        g_scaled = pixels;
        g_scaled_capacity = count;
    }
    if (!colors_ready) {
        for (unsigned p = 0; p < ARRAYSIZE(bgra); ++p) {
            unsigned r = p >> 11, g = (p >> 5) & 63, b = p & 31;
            r = (r << 3) | (r >> 2);
            g = (g << 2) | (g >> 4);
            b = (b << 3) | (b >> 2);
            bgra[p] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
        colors_ready = true;
    }
    /* Match the mouse coordinate transform, including non-integer scales. */
    uint32_t *indices = g_scaled + (size_t)width * height;
    for (int i = 0; i < 3; ++i) {
        LONG input = columns->source[i + 1] - columns->source[i];
        LONG output = columns->output[i + 1] - columns->output[i];
        for (LONG x = 0; x < output; ++x)
            indices[columns->output[i] + x] = (uint32_t)(columns->source[i] + (int64_t)x * input / output);
    }
    LONG previous = -1;
    for (LONG y = 0; y < height; ++y) {
        LONG row = (LONG)((int64_t)y * GAME_CLIENT_HEIGHT / height);
        uint32_t *dst = g_scaled + (size_t)(height - 1 - y) * width;
        if (row == previous) {
            memcpy(dst, dst + width, (size_t)width * sizeof(*dst));
        } else {
            const uint16_t *src = g_dib + row * source_width;
            for (LONG x = 0; x < width; ++x) dst[x] = bgra[src[indices[x]]];
            previous = row;
        }
    }
    return DD_OK;
}

static HRESULT ReadFrame(LPDIRECTDRAWSURFACE4 frame, RECT source) {
    if (source.left || source.top || source.bottom != GAME_CLIENT_HEIGHT ||
        (source.right != GAME_CLIENT_WIDTH && source.right != WIDESCREEN_CLIENT_WIDTH))
        return DDERR_INVALIDRECT;

    DDSURFACEDESC2 desc = {.dwSize = sizeof(desc)};
    HRESULT result = IDirectDrawSurface4_Lock(frame, NULL, &desc, DDLOCK_READONLY | DDLOCK_WAIT, NULL);
    if (FAILED(result)) return result;
    const DDPIXELFORMAT *format = &desc.ddpfPixelFormat;
    LONG pitch = desc.lPitch;
    LONG bytes = source.right * (LONG)sizeof(uint16_t);
    if (!(format->dwFlags & DDPF_RGB) || format->dwRGBBitCount != 16 ||
        format->dwRBitMask != 0xF800 || format->dwGBitMask != 0x07E0 || format->dwBBitMask != 0x001F) {
        result = DDERR_INVALIDPIXELFORMAT;
    } else if (!desc.lpSurface || desc.dwWidth < (DWORD)source.right || desc.dwHeight < GAME_CLIENT_HEIGHT ||
               (pitch > -bytes && pitch < bytes) || pitch > PTRDIFF_MAX / GAME_CLIENT_HEIGHT ||
               pitch < PTRDIFF_MIN / GAME_CLIENT_HEIGHT) {
        result = DDERR_INVALIDPARAMS;
    } else {
        for (LONG y = 0; y < source.bottom; ++y)
            memcpy(g_dib + y * source.right, (const BYTE *)desc.lpSurface + y * pitch, (size_t)bytes);
    }
    HRESULT unlock = IDirectDrawSurface4_Unlock(frame, NULL);
    return FAILED(unlock) ? unlock : result;
}

static HRESULT BlitGdi(HWND window, LPDIRECTDRAWSURFACE4 target, LPDIRECTDRAWSURFACE4 frame,
                       RECT source, RECT dest, const RECT bars[2], const FrameColumns *columns,
                       const void *shader_bgra) {
    LONG width = dest.right - dest.left, height = dest.bottom - dest.top;
    HRESULT result = DD_OK;
    if (!shader_bgra) {
        result = ReadFrame(frame, source);
        if (FAILED(result)) return result;
        result = ScaleFrame(columns, height);
        if (FAILED(result)) return result;
    }
    CastleTimeFrame(FRAME_SCALE);

    /* Borderless must draw into the window for desktop capture. Exclusive
       must draw into the flip chain, never directly onto the desktop. */
    HDC dc = NULL;
    if (window) {
        dc = GetDC(window);
        if (!dc) return E_FAIL;
    } else {
        result = IDirectDrawSurface4_GetDC(target, &dc);
        if (FAILED(result)) return result;
    }
    CastleTimeFrame(FRAME_GET_DC);
    for (int i = 0; i < 2; ++i) {
        RECT r = bars[i];
        if (!IsRectEmpty(&r) && !PatBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, BLACKNESS))
            result = E_FAIL;
    }
    const BITMAPINFO info = {.bmiHeader = {
        .biSize = sizeof(BITMAPINFOHEADER), .biWidth = width, .biHeight = height,
        .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB
    }};
    if (StretchDIBits(dc, dest.left, dest.top, width, height,
                      0, 0, width, height, shader_bgra ? shader_bgra : g_scaled,
                      &info, DIB_RGB_COLORS, SRCCOPY) <= 0)
        result = E_FAIL;
    CastleTimeFrame(FRAME_COPY);
    if (window) {
        ReleaseDC(window, dc);
    } else {
        HRESULT release = IDirectDrawSurface4_ReleaseDC(target, dc);
        if (FAILED(release)) return release;
    }
    CastleTimeFrame(FRAME_RELEASE_DC);
    return result;
}

static HRESULT BlitDirectDraw(HWND window, LPDIRECTDRAWSURFACE4 target, LPDIRECTDRAWSURFACE4 frame,
                              RECT source, RECT dest, const RECT bars[2], const FrameColumns *columns) {
    POINT origin = {0};
    if (window && !ClientToScreen(window, &origin)) return E_FAIL;
    DDBLTFX black = {.dwSize = sizeof(black), .dwFillColor = 0};
    for (int i = 0; i < 2; ++i) {
        RECT r = bars[i];
        if (IsRectEmpty(&r)) continue;
        OffsetRect(&r, origin.x, origin.y);
        HRESULT result = IDirectDrawSurface4_Blt(target, &r, NULL, NULL,
                                                 DDBLT_COLORFILL | DDBLT_WAIT, &black);
        if (FAILED(result)) return result;
    }
    OffsetRect(&dest, origin.x, origin.y);
    for (int i = 0; i < 3; ++i) {
        if (columns->output[i] == columns->output[i + 1]) continue;
        RECT src = {source.left + columns->source[i], source.top,
                    source.left + columns->source[i + 1], source.bottom};
        RECT dst = {dest.left + columns->output[i], dest.top,
                    dest.left + columns->output[i + 1], dest.bottom};
        HRESULT result = IDirectDrawSurface4_Blt(target, &dst, frame, &src, DDBLT_WAIT, NULL);
        if (FAILED(result)) return result;
    }
    return DD_OK;
}

HRESULT CastleBlitFrame(HWND window, LPDIRECTDRAWSURFACE4 target, LPDIRECTDRAWSURFACE4 frame,
                        RECT source, RECT dest, RECT bounds, const FrameColumns *columns,
                        bool prefer_gdi, const void *shader_bgra) {
    if (!target || !frame || IsRectEmpty(&dest)) return DDERR_INVALIDOBJECT;
    LONG input = source.right - source.left, output = dest.right - dest.left;
    if (columns && !FrameColumnsFit(columns, input, output)) return DDERR_INVALIDRECT;
    FrameColumns full = {{0, 0, input, input}, {0, 0, output, output}};
    if (!columns) columns = &full;
    /* FitViewport leaves either horizontal or vertical bars. */
    RECT bars[] = {bounds, bounds};
    if (dest.left != bounds.left || dest.right != bounds.right) {
        bars[0].right = dest.left;
        bars[1].left = dest.right;
    } else {
        bars[0].bottom = dest.top;
        bars[1].top = dest.bottom;
    }
    /* Retry the same frame once. A lost or busy surface needs recovery,
       and switching the drawing API cannot restore exclusive access. */
    HRESULT result;
    const bool methods[] = {prefer_gdi, !prefer_gdi};
    for (size_t i = 0; i < ARRAYSIZE(methods); ++i) {
        bool gdi = methods[i];
        result = gdi ? BlitGdi(window, target, frame, source, dest, bars, columns, shader_bgra)
                     : BlitDirectDraw(window, target, frame, source, dest, bars, columns);
        LogBlit(window != NULL, gdi, gdi && shader_bgra, source, dest, bounds, result);
        if (SUCCEEDED(result) || result == DDERR_SURFACELOST || result == DDERR_SURFACEBUSY ||
            result == DDERR_WASSTILLDRAWING || result == DDERR_LOCKEDSURFACES ||
            result == DDERR_WRONGMODE || result == DDERR_NOEXCLUSIVEMODE) break;
    }
    return result;
}
