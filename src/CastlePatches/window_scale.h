#ifndef CASTLE_WINDOW_SCALE_H
#define CASTLE_WINDOW_SCALE_H

#include <windows.h>
#include <stdbool.h>
#include "castle_addresses.h"

/* [Display] Windowed retains the existing 0/1 choices. */
typedef enum {
    CASTLE_FULLSCREEN = 0,
    CASTLE_WINDOWED = 1,
    CASTLE_BORDERLESS = 2,
} CastleDisplayMode;

/* Scale2 values 2 through 6 retain their original half-unit meanings. */
enum { CASTLE_SCALE2_225 = 7 };

static inline uint32_t CastleScale4(uint32_t scale2) {
    if (scale2 == CASTLE_SCALE2_225) return 9;
    return scale2 >= 2 && scale2 <= 6 ? scale2 * 2 : 4;
}

static inline SIZE CastleOutputSize(uint32_t scale4, bool widescreen) {
    LONG height = (LONG)(GAME_CLIENT_HEIGHT * scale4 / 4);
    /* Round the 16:9 width up to a whole group of 16 pixels. */
    LONG width = widescreen ? ((height + 8) / 9) * 16 : (LONG)(GAME_CLIENT_WIDTH * scale4 / 4);
    return (SIZE){width, height};
}

#endif
