#ifndef CASTLE_WIDESCREEN_BACKDROP_H
#define CASTLE_WIDESCREEN_BACKDROP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint8_t (__fastcall *UiSpriteBlitFn)(void *, void *, uintptr_t, int32_t, int32_t,
                                             int32_t, int32_t, int32_t, int32_t);

void PrepareBattleBackdrop(uintptr_t renderer, bool retain_pixels);
void HoldBattleEntry(void);
void ClearBattleHold(void);
bool DrawingBattleFrame(uintptr_t renderer);
bool BattleFramePresented(void);
bool BlitBattleSolid(void *resource, uintptr_t destination, int mode, int a, int b, int c, UiSpriteBlitFn blit);
bool DrawBattleLayer(uintptr_t renderer, void *resource, uintptr_t destination,
                     int x, int y, int mode, int a, int b, int c, int zoom, UiSpriteBlitFn blit);
bool ZoomBattleWorld(uintptr_t renderer, int zoom);
void DrawBattleFragments(uintptr_t renderer, uintptr_t scene, const uint8_t *data, size_t size,
                         const uint16_t *snapshot, uint16_t *target, int pitch, int height, int x, int y);
void CaptureMapBackdrop(uintptr_t renderer, uintptr_t scene);
void InvalidateMapBackdrop(uintptr_t scene);
void ResetMapBackdrop(void);
void SetBackdropTransitionColor(int color);
bool HasTransitionBackdrop(uintptr_t renderer, uintptr_t scene);
bool ApplyMapTransition(uintptr_t renderer, int color);
bool DrawTransitionBackdrop(uintptr_t renderer, uintptr_t scene, int color);
/* Write into the surface already locked by the game during frame upload. */
bool ComposeFixedFrame(uintptr_t renderer, uintptr_t scene, void *destination, int32_t destination_pitch);

#endif
