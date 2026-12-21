#ifndef DYNASTY_FRAME_COLUMNS_H
#define DYNASTY_FRAME_COLUMNS_H

#include <windows.h>
#include <stdbool.h>

/* Horizontal edges of three adjacent strips, relative to each rectangle.
   The last edge is the full width. NULL uses one uniform stretch. */
typedef struct {
    LONG source[4];
    LONG output[4];
} FrameColumns;

/* The software scaler uses these edges as buffer indices. Zero-width
   output strips are possible when the viewport is very small. */
static inline bool FrameColumnsFit(const FrameColumns *columns, LONG input, LONG output) {
    const LONG *src = columns->source, *dst = columns->output;
    return src[0] == 0 && src[1] > 0 && src[1] < src[2] && src[2] < input && src[3] == input &&
           dst[0] == 0 && dst[1] >= 0 && dst[1] < dst[2] && dst[2] <= output && dst[3] == output;
}

#endif
