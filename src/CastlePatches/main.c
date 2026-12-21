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
    int option;
    const PatchSite *sites;
    size_t count;
} PatchGroup;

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

static const PatchGroup kPatchGroups[] = {
    {ID_NO_CD, kNoCdSites, _countof(kNoCdSites)},
    {ID_ANYWHERE_SAVE, kAnywhereSaveSites, _countof(kAnywhereSaveSites)},
    {ID_MAX_GROWTH, kMaxGrowthSites, _countof(kMaxGrowthSites)},
    {ID_MAX_LOOT, kMaxLootSites, _countof(kMaxLootSites)},
};

static bool WriteProtected(HANDLE process, const PatchSite *site) {
    void *address = (void *)(uintptr_t)site->address;
    DWORD old_protection, ignored;
    if (!VirtualProtectEx(process, address, site->length, PAGE_EXECUTE_READWRITE, &old_protection))
        return false;

    SIZE_T written;
    BOOL ok = WriteProcessMemory(process, address, site->replacement, site->length, &written);
    DWORD error = ok ? ERROR_PARTIAL_COPY : GetLastError();
    BOOL restored = VirtualProtectEx(process, address, site->length, old_protection, &ignored);
    if (!ok || written != site->length) {
        SetLastError(error ? error : ERROR_WRITE_FAULT);
        return false;
    }
    return restored && FlushInstructionCache(process, address, site->length);
}

typedef enum { PATCH_OK, PATCH_SKIPPED, PATCH_FAILED } PatchResult;

static PatchResult ApplyPatchGroup(HANDLE process, const PatchGroup *group) {
    /* Older offline patchers may already have applied the entire group.
       Leave mixed or unknown versions untouched, but never ignore an I/O error. */
    bool original = true, patched = true;
    for (size_t i = 0; i < group->count; ++i) {
        const PatchSite *site = &group->sites[i];
        uint8_t current[16];
        SIZE_T read;
        if (site->length > sizeof(current)) {
            SetLastError(ERROR_INVALID_DATA);
            return PATCH_FAILED;
        }
        if (!ReadProcessMemory(process, (const void *)(uintptr_t)site->address, current, site->length, &read))
            return PATCH_FAILED;
        if (read != site->length) {
            SetLastError(ERROR_PARTIAL_COPY);
            return PATCH_FAILED;
        }
        original = original && memcmp(current, site->expected, site->length) == 0;
        patched = patched && memcmp(current, site->replacement, site->length) == 0;
        if (!original && !patched) return PATCH_SKIPPED;
    }
    if (patched) return PATCH_OK;
    for (size_t i = 0; i < group->count; ++i)
        if (!WriteProtected(process, &group->sites[i])) return PATCH_FAILED;
    return PATCH_OK;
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

static bool InjectRuntimeDll(HANDLE process, DWORD *start_result) {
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
    *start_result = exit_code;
    if (exit_code != 1) {
        SetLastError(ERROR_DLL_INIT_FAILED);
        return false;
    }
    return true;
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

    wchar_t action[128], skipped[128] = L"", status[192];
    DWORD error, runtime_result = 0;
    for (size_t i = 0; i < _countof(kPatchGroups); ++i) {
        const PatchGroup *group = &kPatchGroups[i];
        const LauncherOption *option = &settings[group->option];
        if (!option->value) continue;
        PatchResult result = ApplyPatchGroup(process_info.hProcess, group);
        if (result == PATCH_FAILED) {
            error = GetLastError();
            swprintf_s(action, _countof(action), L"应用「%ls」补丁", option->label);
            goto failed;
        }
        if (result == PATCH_SKIPPED) {
            if (*skipped) wcscat_s(skipped, _countof(skipped), L"、");
            wcscat_s(skipped, _countof(skipped), option->label);
        }
    }

    if (NeedsRuntime() && !InjectRuntimeDll(process_info.hProcess, &runtime_result)) {
        error = GetLastError();
        swprintf_s(action, _countof(action), L"加载 CastleRuntime.dll（运行时状态 %lu）", runtime_result);
        goto failed;
    }

    if (ResumeThread(process_info.hThread) == (DWORD)-1) {
        error = GetLastError();
        wcscpy_s(action, _countof(action), L"恢复游戏进程");
        goto failed;
    }
    CloseHandle(process_info.hThread);
    CloseHandle(process_info.hProcess);
    if (*skipped)
        swprintf_s(status, _countof(status), L"游戏已启动。版本不匹配，已跳过「%ls」。", skipped);
    else
        swprintf_s(status, _countof(status), L"游戏已启动（PID %lu）。原始 RPG.exe 未被修改。", process_info.dwProcessId);
    LauncherSetStatus(status);
    return;

failed:
    /* Never resume a suspended game after a partial write. */
    TerminateProcess(process_info.hProcess, 1);
    CloseHandle(process_info.hThread);
    CloseHandle(process_info.hProcess);
    SetLastError(error);
    LauncherShowError(owner, action);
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
