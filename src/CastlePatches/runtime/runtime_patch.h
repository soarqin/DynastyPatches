#ifndef CASTLE_RUNTIME_PATCH_H
#define CASTLE_RUNTIME_PATCH_H

#include <windows.h>
#include <stdbool.h>
#include <stdint.h>

bool WriteCode(uintptr_t address, const void *data, size_t length);
bool InstallGameHook(uintptr_t address, const uint8_t *expected, size_t expected_length,
                     LPVOID detour, LPVOID *original);
bool InstallOriginalFixes(void);
bool InstallBattleSpeedFix(void);

#endif
