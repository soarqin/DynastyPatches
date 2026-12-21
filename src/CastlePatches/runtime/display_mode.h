#ifndef CASTLE_DISPLAY_MODE_H
#define CASTLE_DISPLAY_MODE_H

#include <windows.h>
#include <ddraw.h>
#include <stdbool.h>
#include <stdint.h>
#include "../../display/frame_columns.h"

typedef struct CastleFullscreen {
    SIZE screen;
    RECT viewport;
} CastleFullscreen;

typedef enum {
    FRAME_START, FRAME_SHADER, FRAME_SCALE, FRAME_GET_DC, FRAME_COPY, FRAME_RELEASE_DC, FRAME_FLIP
} CastleFrameStage;

void CastleEnableDisplayLog(HINSTANCE instance);
void CastleLogDisplayEvent(UINT message, WPARAM w_param, LPARAM l_param);
void CastleTimeFrame(CastleFrameStage stage);
void CastleReleaseScaleBuffer(void);
RECT CastleFitViewport(SIZE screen, bool widescreen);
HRESULT CastleSetFullscreenMode(CastleFullscreen *mode, LPDIRECTDRAW4 draw,
                                uint32_t scale4, bool widescreen, bool prefer_32bit);
/* NULL window selects the exclusive back buffer. Rectangles are client-relative. */
HRESULT CastleBlitFrame(HWND window, LPDIRECTDRAWSURFACE4 target, LPDIRECTDRAWSURFACE4 frame,
                        RECT source, RECT dest, RECT bounds, const FrameColumns *columns,
                        bool prefer_gdi, const void *shader_bgra);

#endif
