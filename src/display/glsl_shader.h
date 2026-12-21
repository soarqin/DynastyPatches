#ifndef GLSL_SHADER_H
#define GLSL_SHADER_H

#include <windows.h>
#include <ddraw.h>
#include <stdbool.h>
#include "frame_columns.h"

bool ShaderLoadConfig(HINSTANCE instance, const wchar_t *ini_name);
/* With bgra, render offscreen and return a bottom-up 32-bit DIB of the
   destination size, valid until the next frame or shader window teardown. */
bool ShaderPresentSurface(HWND window, LPDIRECTDRAWSURFACE4 surface,
                          const RECT *source, const RECT *destination, const FrameColumns *columns,
                          bool vsync, const void **bgra);
bool ShaderPresentDib(HWND window, const void *bits, const BITMAPINFOHEADER *info);
void ShaderHide(void);

#endif
