#ifndef GLSL_SHADER_H
#define GLSL_SHADER_H

#include <windows.h>
#include <ddraw.h>
#include <stdbool.h>

bool ShaderLoadConfig(HINSTANCE instance, const wchar_t *ini_name);
bool ShaderPresentSurface(HWND window, LPDIRECTDRAWSURFACE4 surface,
                          const RECT *source, const RECT *destination, bool vsync);
bool ShaderPresentDib(HWND window, const void *bits, const BITMAPINFOHEADER *info);
void ShaderHide(void);

#endif
