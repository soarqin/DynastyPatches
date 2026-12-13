#include "display_mode.h"
#include "../window_scale.h"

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

static HRESULT TryDisplaySize(LPDIRECTDRAW4 draw, SIZE size, bool shader) {
    /* Prefer a 32-bit display for WGL. The game's offscreen surface stays
       RGB565 in either mode, including on the DirectDraw fallback path. */
    HRESULT result = IDirectDraw4_SetDisplayMode(draw, size.cx, size.cy, shader ? 32 : 16, 0, 0);
    if (FAILED(result))
        result = IDirectDraw4_SetDisplayMode(draw, size.cx, size.cy, shader ? 16 : 32, 0, 0);
    return result;
}

HRESULT CastleSetFullscreenMode(CastleFullscreen *mode, LPDIRECTDRAW4 draw,
                                uint32_t scale4, bool widescreen, bool shader) {
    SIZE requested = CastleOutputSize(scale4, widescreen);
    SIZE screen = requested;
    DDSURFACEDESC2 desktop = {.dwSize = sizeof(desktop)};
    HRESULT previous = IDirectDraw4_GetDisplayMode(draw, &desktop);
    HRESULT result = TryDisplaySize(draw, requested, shader);
    if (FAILED(result) && SUCCEEDED(previous) && desktop.dwWidth && desktop.dwHeight &&
        (desktop.dwWidth != (DWORD)requested.cx || desktop.dwHeight != (DWORD)requested.cy)) {
        screen = (SIZE){(LONG)desktop.dwWidth, (LONG)desktop.dwHeight};
        result = TryDisplaySize(draw, screen, shader);
    }
    if (FAILED(result) && (screen.cx != GAME_CLIENT_WIDTH || screen.cy != GAME_CLIENT_HEIGHT) &&
        (requested.cx != GAME_CLIENT_WIDTH || requested.cy != GAME_CLIENT_HEIGHT)) {
        screen = (SIZE){GAME_CLIENT_WIDTH, GAME_CLIENT_HEIGHT};
        result = TryDisplaySize(draw, screen, shader);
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

HRESULT CastleBlitFrame(LPDIRECTDRAWSURFACE4 target, LPDIRECTDRAWSURFACE4 frame,
                        RECT source, RECT dest, RECT bounds) {
    if (!target || !frame || IsRectEmpty(&dest)) return DDERR_INVALIDOBJECT;
    if (!EqualRect(&dest, &bounds)) {
        /* FitViewport leaves either horizontal or vertical bars. In windowed
           mode the target is the desktop primary, so stay inside the client. */
        RECT bars[] = {bounds, bounds};
        if (dest.left != bounds.left || dest.right != bounds.right) {
            bars[0].right = dest.left;
            bars[1].left = dest.right;
        } else {
            bars[0].bottom = dest.top;
            bars[1].top = dest.bottom;
        }
        DDBLTFX black = {.dwSize = sizeof(black), .dwFillColor = 0};
        for (size_t i = 0; i < ARRAYSIZE(bars); ++i) {
            if (IsRectEmpty(&bars[i])) continue;
            HRESULT result = IDirectDrawSurface4_Blt(target, &bars[i], NULL, NULL,
                                                     DDBLT_COLORFILL | DDBLT_WAIT, &black);
            if (FAILED(result)) return result;
        }
    }
    return IDirectDrawSurface4_Blt(target, &dest, frame, &source, DDBLT_WAIT, NULL);
}
