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
    const wchar_t *name;
    const PatchSite *sites;
    size_t count;
} PatchGroup;

static DWORD g_runtime_start_result;

static const uint8_t kNoCdDriveExpected[] = {0x83, 0xF8, 0x05, 0x75};
static const uint8_t kNoCdDriveReplacement[] = {0x83, 0xF8, 0x02, 0x7C};
static const uint8_t kNoCdAccessExpected[] = {0x74, 0x2E};
static const uint8_t kNoCdAccessReplacement[] = {0xEB, 0x2E};
static const PatchSite kNoCdSites[] = {
    {0x00402A3Fu, kNoCdDriveExpected, kNoCdDriveReplacement, PATCH_LENGTH(kNoCdDriveExpected)},
    {0x00402A62u, kNoCdAccessExpected, kNoCdAccessReplacement, PATCH_LENGTH(kNoCdAccessExpected)},
};

static const uint8_t kMingyuExpected[] = {0x83, 0xFE, 0x28};
static const uint8_t kMingyuReplacement[] = {0x83, 0xFE, 0x30};
static const PatchSite kMingyuSites[] = {
    {0x00423590u, kMingyuExpected, kMingyuReplacement, PATCH_LENGTH(kMingyuExpected)},
};

static const uint8_t kResistance1Expected[] = {0x89, 0x54, 0x39, 0x74};
static const uint8_t kResistance1Replacement[] = {0x89, 0x54, 0x39, 0x70};
static const uint8_t kResistance2Expected[] = {0x89, 0x54, 0x39, 0x78};
static const uint8_t kResistance2Replacement[] = {0x89, 0x54, 0x39, 0x74};
static const uint8_t kResistance3Expected[] = {0x89, 0x54, 0x39, 0x7C};
static const uint8_t kResistance3Replacement[] = {0x89, 0x54, 0x39, 0x78};
static const uint8_t kResistance4Expected[] = {0x89, 0x94, 0x39, 0x80, 0x00, 0x00, 0x00};
static const uint8_t kResistance4Replacement[] = {0x89, 0x94, 0x39, 0x7C, 0x00, 0x00, 0x00};
static const uint8_t kResistance5Expected[] = {0x89, 0x94, 0x39, 0x84, 0x00, 0x00, 0x00};
static const uint8_t kResistance5Replacement[] = {0x89, 0x94, 0x39, 0x80, 0x00, 0x00, 0x00};
static const uint8_t kResistance6Expected[] = {0x89, 0x84, 0x3A, 0x88, 0x00, 0x00, 0x00};
static const uint8_t kResistance6Replacement[] = {0x89, 0x84, 0x3A, 0x84, 0x00, 0x00, 0x00};
static const PatchSite kResistanceSites[] = {
    {0x00440E90u, kResistance1Expected, kResistance1Replacement, PATCH_LENGTH(kResistance1Expected)},
    {0x00440EB6u, kResistance2Expected, kResistance2Replacement, PATCH_LENGTH(kResistance2Expected)},
    {0x00440EDCu, kResistance3Expected, kResistance3Replacement, PATCH_LENGTH(kResistance3Expected)},
    {0x00440F02u, kResistance4Expected, kResistance4Replacement, PATCH_LENGTH(kResistance4Expected)},
    {0x00440F2Bu, kResistance5Expected, kResistance5Replacement, PATCH_LENGTH(kResistance5Expected)},
    {0x00440F54u, kResistance6Expected, kResistance6Replacement, PATCH_LENGTH(kResistance6Expected)},
};

static const uint8_t kAnywhereSaveExpected[] = {0x8B, 0x80, 0x80, 0x03, 0x00, 0x00};
static const uint8_t kAnywhereSaveReplacement[] = {0xB8, 0x01, 0x00, 0x00, 0x00, 0x90};
static const PatchSite kAnywhereSaveSites[] = {
    {0x0040A0C2u, kAnywhereSaveExpected, kAnywhereSaveReplacement, PATCH_LENGTH(kAnywhereSaveExpected)},
};

static const uint8_t kMaxLootExpected[] = {0x99, 0xB9, 0x64, 0x00, 0x00, 0x00, 0xF7, 0xF9};
static const uint8_t kMaxLootReplacement[] = {0x99, 0xBA, 0x01, 0x00, 0x00, 0x00, 0x90, 0x90};
static const PatchSite kMaxLootSites[] = {
    {0x00443A22u, kMaxLootExpected, kMaxLootReplacement, PATCH_LENGTH(kMaxLootExpected)},
};

static const uint8_t kMaxGrowth1Expected[] = {0x99, 0xB9, 0x03, 0x00, 0x00, 0x00, 0xF7, 0xF9};
static const uint8_t kMaxGrowth1Replacement[] = {0x99, 0xBA, 0x02, 0x00, 0x00, 0x00, 0x90, 0x90};
static const uint8_t kMaxGrowth2Expected[] = {0x99, 0xB9, 0x03, 0x00, 0x00, 0x00, 0x6A, 0x00, 0xF7, 0xF9};
static const uint8_t kMaxGrowth2Replacement[] = {0x99, 0xBA, 0x02, 0x00, 0x00, 0x00, 0x6A, 0x00, 0x90, 0x90};
static const uint8_t kMaxGrowth3Expected[] = {0xF7, 0xFE, 0x8B, 0xC2, 0x03, 0xC7};
static const uint8_t kMaxGrowth3Replacement[] = {0x8D, 0x44, 0x3E, 0xFF, 0x90, 0x90};
static const PatchSite kMaxGrowthSites[] = {
    {0x00443BB9u, kMaxGrowth1Expected, kMaxGrowth1Replacement, PATCH_LENGTH(kMaxGrowth1Expected)},
    {0x00443BFBu, kMaxGrowth2Expected, kMaxGrowth2Replacement, PATCH_LENGTH(kMaxGrowth2Expected)},
    {0x00443D7Du, kMaxGrowth3Expected, kMaxGrowth3Replacement, PATCH_LENGTH(kMaxGrowth3Expected)},
};

static const PatchGroup kNoCdGroup = {L"免 CD", kNoCdSites, _countof(kNoCdSites)};
static const PatchGroup kMingyuGroup = {L"修复冥杀狱阵", kMingyuSites, _countof(kMingyuSites)};
static const PatchGroup kResistanceGroup = {L"修复抗性", kResistanceSites, _countof(kResistanceSites)};
static const PatchGroup kAnywhereSaveGroup = {L"随时存档", kAnywhereSaveSites, _countof(kAnywhereSaveSites)};
static const PatchGroup kMaxGrowthGroup = {L"最大成长", kMaxGrowthSites, _countof(kMaxGrowthSites)};
static const PatchGroup kMaxLootGroup = {L"最大掉宝", kMaxLootSites, _countof(kMaxLootSites)};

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
    DWORD ignored = 0;
    bool restored = VirtualProtectEx(process,
                                     (LPVOID)(uintptr_t)address,
                                     (SIZE_T)length,
                                     old_protection,
                                     &ignored) != FALSE;
    if (written_ok) {
        FlushInstructionCache(process, (LPCVOID)(uintptr_t)address, (SIZE_T)length);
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

    LPVOID remote_data = VirtualAllocEx(process,
                                        NULL,
                                        RUNTIME_STUB_DATA_SIZE,
                                        MEM_RESERVE | MEM_COMMIT,
                                        PAGE_READWRITE);
    LPVOID remote_code = VirtualAllocEx(process,
                                        NULL,
                                        kRuntimeLoaderStubSize,
                                        MEM_RESERVE | MEM_COMMIT,
                                        PAGE_READWRITE);
    if (remote_data == NULL || remote_code == NULL ||
        (uintptr_t)remote_data > UINT32_MAX || (uintptr_t)remote_code > UINT32_MAX) {
        if (remote_data != NULL) VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
        if (remote_code != NULL) VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
        SetLastError(ERROR_NOT_SUPPORTED);
        return false;
    }

    uint32_t code_address = (uint32_t)(uintptr_t)remote_code;
    uint8_t data[RUNTIME_STUB_DATA_SIZE] = {0};
    size_t path_bytes = (wcslen(dll_path) + 1u) * sizeof(wchar_t);
    if (path_bytes > RUNTIME_STUB_KERNEL_NAME_OFFSET) {
        VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
        VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
        SetLastError(ERROR_BUFFER_OVERFLOW);
        return false;
    }
    memcpy(data + RUNTIME_STUB_PATH_OFFSET, dll_path, path_bytes);
    memcpy(data + RUNTIME_STUB_KERNEL_NAME_OFFSET, "kernel32.dll", sizeof("kernel32.dll"));
    memcpy(data + RUNTIME_STUB_LOAD_NAME_OFFSET, "LoadLibraryW", sizeof("LoadLibraryW"));
    memcpy(data + RUNTIME_STUB_START_NAME_OFFSET, "CastleRuntimeStart", sizeof("CastleRuntimeStart"));

    SIZE_T written = 0;
    if (!WriteProcessMemory(process, remote_data, data, sizeof(data), &written) || written != sizeof(data)) {
        VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
        VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
        return false;
    }

    if (!WriteProcessMemory(process, remote_code, kRuntimeLoaderStub, kRuntimeLoaderStubSize, &written) ||
        written != kRuntimeLoaderStubSize) {
        VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
        VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
        return false;
    }
    DWORD old_protection = 0;
    if (!VirtualProtectEx(process,
                          remote_code,
                          kRuntimeLoaderStubSize,
                          PAGE_EXECUTE_READ,
                          &old_protection)) {
        VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
        VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
        return false;
    }
    FlushInstructionCache(process, remote_code, kRuntimeLoaderStubSize);

    /* Pass the data block as lpParameter; the stub reads it from [ebp+8]. */
    HANDLE thread = CreateRemoteThread(process,
                                       NULL,
                                       0,
                                       (LPTHREAD_START_ROUTINE)(uintptr_t)code_address,
                                       remote_data,
                                       0,
                                       NULL);
    if (thread == NULL) {
        VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
        VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
        return false;
    }

    DWORD wait_result = WaitForSingleObject(thread, 10000);
    DWORD exit_code = 0;
    if (wait_result == WAIT_OBJECT_0) {
        if (!GetExitCodeThread(thread, &exit_code)) {
            DWORD error = GetLastError();
            CloseHandle(thread);
            /* The remote thread has terminated, so both temporary mappings
               are safe to release even when querying its exit code failed. */
            VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
            VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
            SetLastError(error);
            return false;
        }
    } else if (wait_result == WAIT_TIMEOUT) {
        /* The loader stub only waits while import slots are unresolved.  Do
           not resume the game with a half-installed runtime and do not leave
           this as a silent success: its thread is still executing, so the
           caller must terminate the suspended process instead of freeing its
           code/data mappings underneath it. */
        CloseHandle(thread);
        SetLastError(ERROR_TIMEOUT);
        return false;
    } else {
        DWORD error = GetLastError();
        CloseHandle(thread);
        SetLastError(error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE);
        return false;
    }
    CloseHandle(thread);
    g_runtime_start_result = exit_code;
    if (wait_result == WAIT_OBJECT_0 && exit_code != 1) {
        VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
        VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
        SetLastError(ERROR_DLL_INIT_FAILED);
        return false;
    }
    VirtualFreeEx(process, remote_data, 0, MEM_RELEASE);
    VirtualFreeEx(process, remote_code, 0, MEM_RELEASE);
    return true;
}

static void ApplySelectedPatches(HANDLE process) {
    static const struct {
        int option;
        const PatchGroup *group;
    } groups[] = {
        {ID_NO_CD, &kNoCdGroup}, {ID_ANYWHERE_SAVE, &kAnywhereSaveGroup},
        {ID_ORIGINAL_FIXES, &kMingyuGroup}, {ID_ORIGINAL_FIXES, &kResistanceGroup},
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

static void Launch(HWND owner) {
    static const wchar_t *const candidates[] = {
        L".\\RPG.exe",
        L".\\exe\\RPG.exe",
        L".\\Castle\\exe\\RPG.exe",
    };
    wchar_t path[MAX_PATH];
    if (!LauncherSelectGamePath(owner, candidates, _countof(candidates),
                                L"RPG.exe\0RPG.exe\0Executable files\0*.exe\0\0",
                                path, _countof(path))) {
        LauncherSetStatus(L"未选择 RPG.exe。");
        return;
    }

    if (!LauncherSaveForLaunch()) return;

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
    static const LauncherSpec launcher = {
        L"CastlePatchesWindow", L"《天地劫序传 幽城幻剑录》补丁工具", L"幽城幻剑录",
        L"CastlePatches  /  v" LAUNCHER_VERSION, pages, _countof(pages), settings, _countof(settings),
        L"CastlePatches.ini", Launch,
    };
    return LauncherRun(instance, show, &launcher);
}
