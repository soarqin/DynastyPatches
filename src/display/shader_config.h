#ifndef SHADER_CONFIG_H
#define SHADER_CONFIG_H

#include <windows.h>
#include <stdbool.h>

bool ReadShaderPath(const wchar_t *ini, wchar_t path[MAX_PATH]);
bool WriteShaderPath(const wchar_t *ini, const wchar_t *path);

#endif
