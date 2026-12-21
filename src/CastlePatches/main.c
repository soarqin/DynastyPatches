#include <windows.h>
#include "../launcher/launcher_ui.h"
#include "fix_list.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "runtime_loader_stub_blob.h"
#include "window_scale.h"

#ifndef _countof
#define _countof(array) (sizeof(array) / sizeof((array)[0]))
#endif

/* The target executable and every injected instruction block are 32-bit x86.
   Keep patch addresses and byte counts explicitly 32-bit as well: using
   pointer-sized fields here makes the launcher data model-dependent when the
   launcher itself is built for x64.  The Win32 APIs still receive SIZE_T after
   the value has been widened at the call boundary. */
#define PATCH_LENGTH(array) ((uint32_t)(sizeof(array)))

enum { BASIC, RULES, DISPLAY };
enum {
    ID_NO_CD, ID_ANYWHERE_SAVE, ID_ORIGINAL_FIXES, ID_BATTLE_SPEED_FIX,
    ID_MAX_GROWTH, ID_MAX_LOOT, ID_EXP_MULTIPLIER, ID_MONEY_MULTIPLIER, ID_DYNAMIC_ENCOUNTER_RATE,
    ID_DISPLAY_MODE, ID_SCALE, ID_CURSOR_LOCK, ID_WIDESCREEN, ID_SHADER
};

static const LauncherPage pages[] = {
    {L"基础补丁", L"启动游戏时，所选补丁会写入本次游戏进程。"},
    {L"成长与遇敌", L"动态遇敌率热键：Ctrl+F10 恢复 100%，Ctrl+F11 降低，Ctrl+F12 提高。"},
    {L"画面设置", L"窗口化全屏使用屏幕分辨率，画面等比居中，空白处补黑边。"},
};

static const wchar_t *const display_modes[] = {
    [CASTLE_FULLSCREEN] = L"独占全屏",
    [CASTLE_WINDOWED] = L"窗口",
    [CASTLE_BORDERLESS] = L"窗口化全屏",
};
static const LauncherRange display_range = {CASTLE_FULLSCREEN, CASTLE_BORDERLESS, display_modes};
static void FormatScale(uint32_t scale2, wchar_t *text, size_t capacity);
static const uint32_t scale_ini_values[] = {2, 3, 4, CASTLE_SCALE2_225, 5, 6};
static const LauncherRange scale_range = {
    .last = _countof(scale_ini_values) - 1, .ini_values = scale_ini_values, .format_label = FormatScale,
};
static const LauncherRange multiplier_range = {1, 10, NULL};

static LauncherOption settings[] = {
    [ID_NO_CD] = {BASIC, L"免 CD", L"Patches", L"NoCd", 1},
    [ID_ANYWHERE_SAVE] = {BASIC, L"随时存档", L"Patches", L"AnywhereSave", 1},
    [ID_ORIGINAL_FIXES] = {BASIC, L"修复原版游戏 Bug", L"Patches", L"OriginalFixes", .runtime_ini = true,
                           .details_label = L"修复清单", .show_details = ShowFixList},
    [ID_BATTLE_SPEED_FIX] = {BASIC, L"战斗行动速度按当前迅捷计算（降低难度）", L"Patches", L"BattleSpeedFix", .runtime_ini = true},
    [ID_MAX_GROWTH] = {RULES, L"最大成长", L"Patches", L"MaxGrowth"},
    [ID_MAX_LOOT] = {RULES, L"最大掉宝", L"Patches", L"MaxLoot"},
    [ID_EXP_MULTIPLIER] = {RULES, L"经验倍率", L"Patches", L"ExperienceMultiplier", 1, &multiplier_range, .runtime_ini = true},
    [ID_MONEY_MULTIPLIER] = {RULES, L"金钱倍率", L"Patches", L"MoneyMultiplier", 1, &multiplier_range, .runtime_ini = true},
    [ID_DYNAMIC_ENCOUNTER_RATE] = {RULES, L"动态调整遇敌率", L"Patches", L"DynamicEncounterRate", .runtime_ini = true},
    [ID_DISPLAY_MODE] = {DISPLAY, L"显示模式", L"Display", L"Windowed", CASTLE_FULLSCREEN, &display_range,
                         .runtime_ini = true},
    [ID_SCALE] = {DISPLAY, L"分辨率倍率", L"Display", L"Scale2", 0, &scale_range,
                  .depends_on = &settings[ID_DISPLAY_MODE], .runtime_ini = true, .disabled_value = CASTLE_BORDERLESS},
    [ID_CURSOR_LOCK] = {DISPLAY, L"锁定鼠标在窗口内", L"Display", L"CursorLock",
                        .depends_on = &settings[ID_DISPLAY_MODE], .runtime_ini = true},
    [ID_WIDESCREEN] = {DISPLAY, L"宽屏地图", L"Display", L"Widescreen", .runtime_ini = true},
    [ID_SHADER] = {.page = DISPLAY, .label = L"GLSL 着色器", .shader_picker = true},
};

static void FormatScale(uint32_t scale2, wchar_t *text, size_t capacity) {
    if (!LauncherOptionEnabled(&settings[ID_SCALE])) {
        wcscpy_s(text, capacity, L"跟随屏幕");
        return;
    }
    uint32_t scale4 = CastleScale4(scale2);
    SIZE size = CastleOutputSize(scale4, settings[ID_WIDESCREEN].value != 0);
    swprintf_s(text, capacity, L"%g×（%ld × %ld）", scale4 / 4.0, size.cx, size.cy);
}

typedef struct PatchSite {
    uint32_t address;
    const uint8_t *expected;
    const uint8_t *replacement;
    uint32_t length;
} PatchSite;

typedef struct PatchGroup {
    const PatchSite *sites;
    size_t count;
} PatchGroup;

static DWORD g_runtime_start_result;

static const uint8_t kNoCdDriveExpected[] = {0x83, 0xF8, 0x05, 0x75};
static const uint8_t kNoCdDriveReplacement[] = {0x83, 0xF8, 0x02, 0x7C};
static const uint8_t kNoCdAccessExpected[] = {0x74, 0x2E};
static const uint8_t kNoCdAccessReplacement[] = {0xEB, 0x2E};
static const PatchSite kNoCdSites[] = {
    {(uint32_t)NO_CD_DRIVE_ADDRESS, kNoCdDriveExpected, kNoCdDriveReplacement, PATCH_LENGTH(kNoCdDriveExpected)},
    {(uint32_t)NO_CD_ACCESS_ADDRESS, kNoCdAccessExpected, kNoCdAccessReplacement, PATCH_LENGTH(kNoCdAccessExpected)},
};

static const uint8_t kAnywhereSaveExpected[] = {0x8B, 0x80, 0x80, 0x03, 0x00, 0x00};
static const uint8_t kAnywhereSaveReplacement[] = {0xB8, 0x01, 0x00, 0x00, 0x00, 0x90};
static const PatchSite kAnywhereSaveSites[] = {
    {(uint32_t)ANYWHERE_SAVE_ADDRESS, kAnywhereSaveExpected, kAnywhereSaveReplacement, PATCH_LENGTH(kAnywhereSaveExpected)},
};

static const uint8_t kMaxLootExpected[] = {0x99, 0xB9, 0x64, 0x00, 0x00, 0x00, 0xF7, 0xF9};
static const uint8_t kMaxLootReplacement[] = {0x99, 0xBA, 0x01, 0x00, 0x00, 0x00, 0x90, 0x90};
static const PatchSite kMaxLootSites[] = {
    {(uint32_t)MAX_LOOT_ADDRESS, kMaxLootExpected, kMaxLootReplacement, PATCH_LENGTH(kMaxLootExpected)},
};

static const uint8_t kMaxGrowth1Expected[] = {0x99, 0xB9, 0x03, 0x00, 0x00, 0x00, 0xF7, 0xF9};
static const uint8_t kMaxGrowth1Replacement[] = {0x99, 0xBA, 0x02, 0x00, 0x00, 0x00, 0x90, 0x90};
static const uint8_t kMaxGrowth2Expected[] = {0x99, 0xB9, 0x03, 0x00, 0x00, 0x00, 0x6A, 0x00, 0xF7, 0xF9};
static const uint8_t kMaxGrowth2Replacement[] = {0x99, 0xBA, 0x02, 0x00, 0x00, 0x00, 0x6A, 0x00, 0x90, 0x90};
static const uint8_t kMaxGrowth3Expected[] = {0xF7, 0xFE, 0x8B, 0xC2, 0x03, 0xC7};
static const uint8_t kMaxGrowth3Replacement[] = {0x8D, 0x44, 0x3E, 0xFF, 0x90, 0x90};
static const PatchSite kMaxGrowthSites[] = {
    {(uint32_t)MAX_GROWTH_1_ADDRESS, kMaxGrowth1Expected, kMaxGrowth1Replacement, PATCH_LENGTH(kMaxGrowth1Expected)},
    {(uint32_t)MAX_GROWTH_2_ADDRESS, kMaxGrowth2Expected, kMaxGrowth2Replacement, PATCH_LENGTH(kMaxGrowth2Expected)},
    {(uint32_t)MAX_GROWTH_3_ADDRESS, kMaxGrowth3Expected, kMaxGrowth3Replacement, PATCH_LENGTH(kMaxGrowth3Expected)},
};

static const PatchGroup kNoCdGroup = {kNoCdSites, _countof(kNoCdSites)};
static const PatchGroup kAnywhereSaveGroup = {kAnywhereSaveSites, _countof(kAnywhereSaveSites)};
static const PatchGroup kMaxGrowthGroup = {kMaxGrowthSites, _countof(kMaxGrowthSites)};
static const PatchGroup kMaxLootGroup = {kMaxLootSites, _countof(kMaxLootSites)};

static bool ReadProcessExact(HANDLE process, uint32_t address, void *buffer, uint32_t length) {
    SIZE_T read = 0;
    return ReadProcessMemory(process, (LPCVOID)(uintptr_t)address, buffer, (SIZE_T)length, &read) &&
           read == (SIZE_T)length;
}

static bool WriteProtected(HANDLE process, uint32_t address, const void *data, uint32_t length) {
    DWORD old_protection = 0;
    if (!VirtualProtectEx(process,
                          (LPVOID)(uintptr_t)address,
                          (SIZE_T)length,
                          PAGE_EXECUTE_READWRITE,
                          &old_protection)) {
        return false;
    }

    SIZE_T written = 0;
    bool written_ok = WriteProcessMemory(process,
                                         (LPVOID)(uintptr_t)address,
                                         data,
                                         (SIZE_T)length,
                                         &written) &&
                      written == (SIZE_T)length;
    DWORD write_error = written_ok ? ERROR_SUCCESS : GetLastError();
    DWORD ignored = 0;
    bool restored = VirtualProtectEx(process,
                                     (LPVOID)(uintptr_t)address,
                                     (SIZE_T)length,
                                     old_protection,
                                     &ignored) != FALSE;
    if (written_ok) {
        FlushInstructionCache(process, (LPCVOID)(uintptr_t)address, (SIZE_T)length);
    } else if (write_error != ERROR_SUCCESS) {
        SetLastError(write_error);
    }
    return written_ok && restored;
}


static bool ApplyPatchGroup(HANDLE process, const PatchGroup *group) {
    uint8_t current[16];

    for (size_t index = 0; index < group->count; ++index) {
        const PatchSite *site = &group->sites[index];
        if (site->length > (uint32_t)sizeof(current) ||
            !ReadProcessExact(process, site->address, current, site->length) ||
            memcmp(current, site->expected, site->length) != 0) {
            SetLastError(ERROR_REVISION_MISMATCH);
            return false;
        }
    }

    for (size_t index = 0; index < group->count; ++index) {
        const PatchSite *site = &group->sites[index];
        if (!WriteProtected(process, site->address, site->replacement, site->length)) {
            return false;
        }
    }

    return true;
}


/* Keep these offsets in sync with the STUB_* constants in
   runtime_loader_stub.inc; the stub reads its strings from this layout. */
enum {
    RUNTIME_STUB_PATH_OFFSET = 0x00,
    RUNTIME_STUB_KERNEL_NAME_OFFSET = 0x220,
    RUNTIME_STUB_LOAD_NAME_OFFSET = 0x240,
    RUNTIME_STUB_START_NAME_OFFSET = 0x260,
    RUNTIME_STUB_DATA_SIZE = 0x300,
};

static bool InjectRuntimeDll(HANDLE process) {
    g_runtime_start_result = 0;
    wchar_t dll_path[MAX_PATH];
    if (!LauncherFilePath(L"CastleRuntime.dll", dll_path, _countof(dll_path))) {
        SetLastError(ERROR_BAD_PATHNAME);
        return false;
    }
    if (!LauncherFileExists(dll_path)) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return false;
    }

    uint8_t data[RUNTIME_STUB_DATA_SIZE] = {0};
    size_t path_bytes = (wcslen(dll_path) + 1u) * sizeof(wchar_t);
    if (path_bytes > RUNTIME_STUB_KERNEL_NAME_OFFSET) {
        SetLastError(ERROR_BUFFER_OVERFLOW);
        return false;
    }
    memcpy(data + RUNTIME_STUB_PATH_OFFSET, dll_path, path_bytes);
    memcpy(data + RUNTIME_STUB_KERNEL_NAME_OFFSET, "kernel32.dll", sizeof("kernel32.dll"));
    memcpy(data + RUNTIME_STUB_LOAD_NAME_OFFSET, "LoadLibraryW", sizeof("LoadLibraryW"));
    memcpy(data + RUNTIME_STUB_START_NAME_OFFSET, "CastleRuntimeStart", sizeof("CastleRuntimeStart"));

    LPVOID remote_data = VirtualAllocEx(process,
                                        NULL,
                                        RUNTIME_STUB_DATA_SIZE,
                                        MEM_RESERVE | MEM_COMMIT,
                                        PAGE_READWRITE);
    LPVOID remote_code = remote_data != NULL
        ? VirtualAllocEx(process,
                         NULL,
                         kRuntimeLoaderStubSize,
                         MEM_RESERVE | MEM_COMMIT,
                         PAGE_READWRITE)
        : NULL;
    if (remote_data == NULL || remote_code == NULL ||
        (uintptr_t)remote_data > UINT32_MAX || (uintptr_t)remote_code > UINT32_MAX) {
        DWORD error = (remote_data == NULL || remote_code == NULL)
            ? GetLastError()
            : ERROR_NOT_SUPPORTED;
        if (remote_data != NULL) VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
        if (remote_code != NULL) VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
        SetLastError(error != ERROR_SUCCESS ? error : ERROR_NOT_SUPPORTED);
        return false;
    }

    SIZE_T written = 0;
    DWORD old_protection = 0;
    bool prepared =
        WriteProcessMemory(process, remote_data, data, sizeof(data), &written) &&
        written == sizeof(data) &&
        WriteProcessMemory(process, remote_code, kRuntimeLoaderStub, kRuntimeLoaderStubSize, &written) &&
        written == kRuntimeLoaderStubSize &&
        VirtualProtectEx(process, remote_code, kRuntimeLoaderStubSize, PAGE_EXECUTE_READ, &old_protection);
    if (prepared) FlushInstructionCache(process, remote_code, kRuntimeLoaderStubSize);

    /* Pass the data block as lpParameter; the stub reads it from [ebp+8]. */
    HANDLE thread = prepared
        ? CreateRemoteThread(process,
                             NULL,
                             0,
                             (LPTHREAD_START_ROUTINE)(uintptr_t)remote_code,
                             remote_data,
                             0,
                             NULL)
        : NULL;
    if (thread == NULL) {
        DWORD error = GetLastError();
        VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
        VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
        SetLastError(error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE);
        return false;
    }

    DWORD wait_result = WaitForSingleObject(thread, 10000);
    DWORD exit_code = 0;
    if (wait_result != WAIT_OBJECT_0) {
        /* The loader stub only waits while import slots are unresolved.  Do
           not resume the game with a half-installed runtime and do not leave
           this as a silent success: its thread may still be executing, so the
           caller must terminate the suspended process instead of freeing its
           code/data mappings underneath it. */
        DWORD error = wait_result == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError();
        CloseHandle(thread);
        SetLastError(error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE);
        return false;
    }

    bool got_exit_code = GetExitCodeThread(thread, &exit_code) != FALSE;
    DWORD exit_error = got_exit_code ? ERROR_SUCCESS : GetLastError();
    CloseHandle(thread);
    /* The remote thread has terminated, so both temporary mappings are safe to release. */
    VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
    VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
    if (!got_exit_code) {
        SetLastError(exit_error != ERROR_SUCCESS ? exit_error : ERROR_GEN_FAILURE);
        return false;
    }
    g_runtime_start_result = exit_code;
    if (exit_code != 1) {
        SetLastError(ERROR_DLL_INIT_FAILED);
        return false;
    }
    return true;
}

static void ApplySelectedPatches(HANDLE process) {
    static const struct {
        int option;
        const PatchGroup *group;
    } groups[] = {
        {ID_NO_CD, &kNoCdGroup}, {ID_ANYWHERE_SAVE, &kAnywhereSaveGroup},
        {ID_MAX_GROWTH, &kMaxGrowthGroup}, {ID_MAX_LOOT, &kMaxLootGroup},
    };
    for (size_t index = 0; index < _countof(groups); ++index) {
        /* These patches are intentionally best-effort.  A disk image may
           already contain one of them from an earlier offline patcher; the
           runtime process can still start with the remaining selections. */
        if (settings[groups[index].option].value) (void)ApplyPatchGroup(process, groups[index].group);
    }
}

static bool NeedsRuntime(void) {
    for (size_t i = 0; i < _countof(settings); ++i) {
        const LauncherOption *option = &settings[i];
        if ((option->runtime_ini || option->shader_picker) && option->value != option->default_value &&
            LauncherOptionEnabled(option)) return true;
    }
    /* FullscreenVSync is an INI-only setting and can be the only active patch. */
    const wchar_t *ini = LauncherConfigPath();
    return *ini && GetPrivateProfileIntW(L"Display", L"FullscreenVSync", 0, ini) != 0;
}

static void Launch(HWND owner, const wchar_t *path) {
    PROCESS_INFORMATION process_info;
    if (!LauncherCreateSuspendedProcess(path, &process_info)) {
        LauncherShowError(owner, L"创建已挂起的游戏进程");
        return;
    }

    ApplySelectedPatches(process_info.hProcess);

    if (NeedsRuntime() && !InjectRuntimeDll(process_info.hProcess)) {
        DWORD error = GetLastError();
        TerminateProcess(process_info.hProcess, 1);
        CloseHandle(process_info.hThread);
        CloseHandle(process_info.hProcess);
        SetLastError(error);
        wchar_t action[128];
        _snwprintf_s(action,
                     _countof(action),
                     _TRUNCATE,
                     L"注入目标进程运行时模块（运行时状态 %lu）",
                     (unsigned long)g_runtime_start_result);
        LauncherShowError(owner, action);
        return;
    }

    /* All one-time writes and the runtime module are now resident in the
       target process.  After this call the launcher does not monitor, resize,
       clip, or otherwise communicate with the game. */
    if (ResumeThread(process_info.hThread) == (DWORD)-1) {
        DWORD error = GetLastError();
        TerminateProcess(process_info.hProcess, 1);
        CloseHandle(process_info.hThread);
        CloseHandle(process_info.hProcess);
        SetLastError(error);
        LauncherShowError(owner, L"恢复游戏进程");
        return;
    }

    wchar_t status[160];
    _snwprintf_s(status,
                 _countof(status),
                 _TRUNCATE,
                 L"已向 PID %lu 写入所选补丁并启动游戏。原始 RPG.exe 未被修改。",
                 (unsigned long)process_info.dwProcessId);
    LauncherSetStatus(status);
    CloseHandle(process_info.hThread);
    CloseHandle(process_info.hProcess);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR command_line, int show) {
    (void)previous;
    (void)command_line;
    static const wchar_t *const candidates[] = {
        L".\\RPG.exe", L".\\exe\\RPG.exe", L".\\Castle\\exe\\RPG.exe", NULL,
    };
    static const LauncherSpec launcher = {
        L"CastlePatchesWindow", L"《天地劫序传 幽城幻剑录》补丁工具", L"幽城幻剑录",
        L"CastlePatches  /  v" LAUNCHER_VERSION, pages, _countof(pages), settings, _countof(settings),
        L"CastlePatches.ini", candidates, L"RPG.exe\0RPG.exe\0可执行文件\0*.exe\0\0", Launch,
    };
    return LauncherRun(instance, show, &launcher);
}
