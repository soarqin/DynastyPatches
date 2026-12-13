#ifndef CASTLE_DISPLAY_MODE_H
#define CASTLE_DISPLAY_MODE_H

#include <windows.h>
#include <ddraw.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct CastleFullscreen {
    SIZE screen;
    RECT viewport;
} CastleFullscreen;

RECT CastleFitViewport(SIZE screen, bool widescreen);
HRESULT CastleSetFullscreenMode(CastleFullscreen *mode, LPDIRECTDRAW4 draw,
                                uint32_t scale4, bool widescreen, bool shader);
HRESULT CastleBlitFrame(LPDIRECTDRAWSURFACE4 target, LPDIRECTDRAWSURFACE4 frame,
                        RECT source, RECT dest, RECT bounds);

#endif
