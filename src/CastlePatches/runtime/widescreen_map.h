#ifndef CASTLE_WIDESCREEN_MAP_H
#define CASTLE_WIDESCREEN_MAP_H

#include "../castle_addresses.h"
#include <stdbool.h>

typedef struct {
    uint16_t *pixels;
    int pitch, height, border_x, border_y;
    int camera_x, camera_y;
    bool rgb565;
} CastleMapTarget;

typedef int16_t (__cdecl *CastleMaskBlit)(int, int, const uint8_t *, const uint16_t *,
                                         int, int, uint16_t *, int, int);
typedef int16_t (__cdecl *CastleTileBlit)(int, int, const uint8_t *, int, int, uint16_t *, int, int);

bool GetMapTarget(uintptr_t renderer, const int32_t *camera, CastleMapTarget *target);
void DrawMapLayer(const CastleMapTarget *target, const CastleMapLayer *layer);
void DarkenJiuquanMap(const CastleMapTarget *target);
void ClearMapMask(void);
void MarkMapMask(int left, int top, int right, int bottom);
void DrawMapMask(const CastleMapTarget *target, const CastleMapTiles *tiles,
                 const CastleMapLayer *layer, bool night, CastleMaskBlit blit);
void DrawMapTiles(const CastleMapTarget *target, const CastleMapTiles *tiles,
                  int camera_delta, CastleTileBlit blit);

#endif
