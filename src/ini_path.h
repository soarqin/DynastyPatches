#ifndef DYNASTY_INI_PATH_H
#define DYNASTY_INI_PATH_H

#include <windows.h>
#include <stdbool.h>

/* Read both plain profile values and percent-encoded UTF-8 paths. */
bool ReadIniPath(const wchar_t *ini, const wchar_t *section, const wchar_t *key, wchar_t path[MAX_PATH]);
bool WriteEncodedIniPath(const wchar_t *ini, const wchar_t *section, const wchar_t *key, const wchar_t *path);

#endif
