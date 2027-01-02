#include <windows.h>
#include "../launcher/launcher_ui.h"
#include "fix_list.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "runtime_loader_stub_blob.h"
#include "castle_version.h"
#include "patch_sites.h"
#include "roll_mode.h"
#include "window_scale.h"

#ifndef _countof
#define _countof(array) (sizeof(array) / sizeof((array)[0]))
#endif

enum { BASIC, RULES, CONTROLS, DISPLAY };
enum {
    ID_NO_CD, ID_ANYWHERE_SAVE, ID_EXTENDED_SAVE, ID_ORIGINAL_FIXES, ID_BATTLE_SPEED_FIX,
    ID_SUMMON_PROFICIENCY, ID_SUMMON_HEAL, ID_LUANSHEN_CANCEL_READY,
    ID_GROWTH, ID_LOOT, ID_EXP_MULTIPLIER, ID_MONEY_MULTIPLIER, ID_DYNAMIC_ENCOUNTER_RATE, ID_GAME_SPEED,
    ID_FULL_REALTIME_BATTLE, ID_NO_LEVEL_SKILLS, ID_NO_LEVEL_REFILL, ID_NO_BATTLE_REVIVE,
    ID_COMMAND_MEMORY, ID_SKIP_USE_CONFIRM, ID_BATCH_REFINE,
    ID_DISPLAY_MODE, ID_SCALE, ID_CURSOR_LOCK, ID_WIDESCREEN, ID_BATTLE_STATUS_ICONS, ID_BATTLE_WEAK_POSE, ID_SHADER
};

static const LauncherPage pages[] = {
    {L"基础补丁", L"补丁只影响本次游戏。「300 块」MOD 自带的修复始终保留。\r\n开启自动存档后，剧情战斗前会直接覆盖第 100 个存档位。"},
    {L"功能性补丁", L"动态遇敌率热键\r\nCtrl+F10 恢复 100%\r\nCtrl+F11 降低\r\nCtrl+F12 提高"},
    {L"操作设置", L"绝学列表按 Tab 切换咒法和绝技。\r\n点击上下箭头或按 Z、X 循环翻页。"},
    {L"画面设置", L"窗口化全屏使用屏幕分辨率，画面等比居中，空白处补黑边。"},
};

static const wchar_t *const display_modes[] = {
    [CASTLE_FULLSCREEN] = L"独占全屏",
    [CASTLE_WINDOWED] = L"窗口",
    [CASTLE_BORDERLESS] = L"窗口化全屏",
};
static const LauncherRange display_range = {CASTLE_FULLSCREEN, CASTLE_BORDERLESS, display_modes};
static const wchar_t *const save_modes[] = {L"关闭", L"100 个存档位", L"100 个存档位＋剧情战斗自动存档"};
static const LauncherRange save_range = {0, _countof(save_modes) - 1, save_modes};
static void FormatScale(uint32_t scale2, wchar_t *text, size_t capacity);
static const uint32_t scale_ini_values[] = {2, 3, 4, CASTLE_SCALE2_225, 5, 6};
static const LauncherRange scale_range = {
    .last = _countof(scale_ini_values) - 1, .ini_values = scale_ini_values, .format_label = FormatScale,
};
static const LauncherRange multiplier_range = {1, 10, NULL};
enum { CHOICE_LOW, CHOICE_DEFAULT, CHOICE_HIGH };
static const uint32_t roll_ini_values[] = {ROLL_MINIMUM, ROLL_DEFAULT, ROLL_MAXIMUM};
static const wchar_t *const growth_labels[] = {L"最小成长", L"默认", L"最大成长"};
static const wchar_t *const loot_labels[] = {L"无掉宝（保留必掉和剧情材料）", L"默认", L"最大掉宝"};
static const LauncherRange growth_range = {CHOICE_LOW, CHOICE_HIGH, growth_labels, roll_ini_values};
static const LauncherRange loot_range = {CHOICE_LOW, CHOICE_HIGH, loot_labels, roll_ini_values};

static LauncherOption settings[] = {
    [ID_NO_CD] = {BASIC, L"免 CD", L"Patches", L"NoCd", 1},
    [ID_ANYWHERE_SAVE] = {BASIC, L"随时存档", L"Patches", L"AnywhereSave", 1},
    [ID_EXTENDED_SAVE] = {BASIC, L"扩展存档功能", L"Patches", L"ExtendedSave", 0, &save_range, .runtime_ini = true},
    [ID_ORIGINAL_FIXES] = {BASIC, L"修复原版游戏 Bug", L"Patches", L"OriginalFixes", 1, .runtime_ini = true,
                           .details_label = L"修复清单", .show_details = ShowFixList},
    [ID_BATTLE_SPEED_FIX] = {BASIC, L"战斗行动速度按当前迅捷计算（降低难度）", L"Patches", L"BattleSpeedFix", .runtime_ini = true},
    [ID_SUMMON_PROFICIENCY] = {BASIC, L"施放召唤术时即增加熟练度（降低难度）", L"Patches", L"SummonProficiency", .runtime_ini = true},
    [ID_SUMMON_HEAL] = {BASIC, L"天护灵烨无视鬼唳天幕和逆阙（降低难度）", L"Patches", L"SummonHeal", .runtime_ini = true},
    [ID_LUANSHEN_CANCEL_READY] = {BASIC, L"修复「乱神大法」后绿条未满仍可行动",
                                  L"Patches", L"LuanshenCancelReady", .runtime_ini = true},
    [ID_GROWTH] = {RULES, L"角色成长", L"Patches", L"MaxGrowth", CHOICE_DEFAULT, &growth_range, .runtime_ini = true},
    [ID_LOOT] = {RULES, L"战后掉宝", L"Patches", L"MaxLoot", CHOICE_DEFAULT, &loot_range, .runtime_ini = true},
    [ID_EXP_MULTIPLIER] = {RULES, L"经验倍率", L"Patches", L"ExperienceMultiplier", 1, &multiplier_range, .runtime_ini = true},
    [ID_MONEY_MULTIPLIER] = {RULES, L"金钱倍率", L"Patches", L"MoneyMultiplier", 1, &multiplier_range, .runtime_ini = true},
    [ID_DYNAMIC_ENCOUNTER_RATE] = {RULES, L"动态调整遇敌率", L"Patches", L"DynamicEncounterRate", .runtime_ini = true},
    [ID_GAME_SPEED] = {RULES, L"动态调整游戏速度（Ctrl+F9，每档 0.25×）", L"Patches", L"DynamicGameSpeed", .runtime_ini = true},
    [ID_FULL_REALTIME_BATTLE] = {RULES, L"全即时战斗（打开子菜单时战斗继续）", L"Patches", L"FullRealtimeBattle", .runtime_ini = true},
    [ID_NO_LEVEL_SKILLS] = {RULES, L"不按最高等级习得绝学", L"Patches", L"NoLevelSkills"},
    [ID_NO_LEVEL_REFILL] = {RULES, L"升级后不回复命和气", L"Patches", L"NoLevelRefill"},
    [ID_NO_BATTLE_REVIVE] = {RULES, L"战后不复活死亡队员", L"Patches", L"NoBattleRevive"},
    [ID_COMMAND_MEMORY] = {CONTROLS, L"战斗指令记忆优化（分角色记忆和置顶）", L"Patches", L"BattleCommandMemory", 1, .runtime_ini = true},
    [ID_SKIP_USE_CONFIRM] = {CONTROLS, L"使用绝学和用器不需要确认", L"Patches", L"SkipUseConfirm", .runtime_ini = true},
    [ID_BATCH_REFINE] = {CONTROLS, L"批量炼化", L"Patches", L"BatchRefine", 0, .runtime_ini = true},
    [ID_DISPLAY_MODE] = {DISPLAY, L"显示模式", L"Display", L"Windowed", CASTLE_FULLSCREEN, &display_range,
                         .runtime_ini = true},
    [ID_SCALE] = {DISPLAY, L"分辨率倍率", L"Display", L"Scale2", 0, &scale_range,
                  .depends_on = &settings[ID_DISPLAY_MODE], .runtime_ini = true, .disabled_value = CASTLE_BORDERLESS},
    [ID_CURSOR_LOCK] = {DISPLAY, L"锁定鼠标在窗口内", L"Display", L"CursorLock",
                        .depends_on = &settings[ID_DISPLAY_MODE], .runtime_ini = true},
    [ID_WIDESCREEN] = {DISPLAY, L"宽屏地图", L"Display", L"Widescreen", .runtime_ini = true},
    [ID_BATTLE_STATUS_ICONS] = {DISPLAY, L"常驻显示战斗状态图标（我方和已查看的敌方）",
                                L"Patches", L"BattleStatusIcons", 0, .runtime_ini = true},
    [ID_BATTLE_WEAK_POSE] = {DISPLAY, L"战斗中显示虚弱姿态（仅原版，气血 ≤ 1/8）",
                             L"Patches", L"BattleWeakPose", 0, .runtime_ini = true},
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

typedef struct {
    const PatchSite *sites;
    size_t count;
} PatchSites;

typedef struct {
    int option;
    PatchSites standard, mod;
    enum { SWITCH_PATCH, ENABLE_ONLY, RESTORE_ONLY } policy;
} PatchGroup;

static const uint8_t kNoCdDriveExpected[] = {0x83, 0xF8, 0x05, 0x75};
static const uint8_t kNoCdDriveReplacement[] = {0x83, 0xF8, 0x02, 0x7C};
static const uint8_t kNoCdAccessExpected[] = {0x74, 0x2E};
static const uint8_t kNoCdAccessReplacement[] = {0xEB, 0x2E};
static const PatchSite kNoCdSites[] = {
    PATCH_SITE(NO_CD_DRIVE_ADDRESS, kNoCdDriveExpected, kNoCdDriveReplacement),
    PATCH_SITE(NO_CD_ACCESS_ADDRESS, kNoCdAccessExpected, kNoCdAccessReplacement),
};

static const uint8_t kAnywhereSaveExpected[] = {0x8B, 0x80, 0x80, 0x03, 0x00, 0x00};
static const uint8_t kAnywhereSaveReplacement[] = {0xB8, 0x01, 0x00, 0x00, 0x00, 0x90};
static const PatchSite kAnywhereSaveSites[] = {
    PATCH_SITE(ANYWHERE_SAVE_ADDRESS, kAnywhereSaveExpected, kAnywhereSaveReplacement),
};

/* Static replacements are assembled in roll_patches.asm. */
extern const uint8_t MaxLoot[], MaxHpGrowth[], MinHpGrowth[];
extern const uint8_t MaxMpGrowth[], MinMpGrowth[], MaxStatGrowth[], MinStatGrowth[];
static const PatchSite kLootSites[] = {
    PATCH_SITE(LOOT_ROLL_ADDRESS, kLootExpected, MaxLoot),
};

static const uint8_t kHpExpected[] = {0x99, 0xB9, 0x03, 0x00, 0x00, 0x00, 0xF7, 0xF9};
static const uint8_t kMpExpected[] = {0x99, 0xB9, 0x03, 0x00, 0x00, 0x00, 0x6A, 0x00, 0xF7, 0xF9};
static const uint8_t kStatExpected[] = {0xF7, 0xFE, 0x8B, 0xC2, 0x03, 0xC7};
static const PatchSite kGrowthSites[] = {
    {HP_ROLL_ADDRESS, kHpExpected, MaxHpGrowth, sizeof(kHpExpected), true, MinHpGrowth},
    {MP_ROLL_ADDRESS, kMpExpected, MaxMpGrowth, sizeof(kMpExpected), true, MinMpGrowth},
    {STAT_ROLL_ADDRESS, kStatExpected, MaxStatGrowth, sizeof(kStatExpected), true, MinStatGrowth},
};

extern const uint8_t SkipSkillLevelCheck[], SkipLevelRefill[], SkipBattleRevive[];
/* The replacement preserves flags. Verify every comparison and incoming
   branch, including the minimum level and the first four attributes. */
static const uint8_t kSkillPrerequisites[] = {
    0x8B, 0x47, 0x20, 0x8B, 0x54, 0x0E, 0x04, 0x3B, 0xC2, 0x7C, 0x37,
    0x8B, 0x57, 0x54, 0x8B, 0x5C, 0x0E, 0x0C, 0x3B, 0xD3, 0x7C, 0x2C,
    0x8B, 0x57, 0x58, 0x8B, 0x5C, 0x0E, 0x10, 0x3B, 0xD3, 0x7C, 0x21,
    0x8B, 0x57, 0x5C, 0x8B, 0x5C, 0x0E, 0x14, 0x3B, 0xD3, 0x7C, 0x16,
    0x8B, 0x57, 0x60, 0x8B, 0x5C, 0x0E, 0x18, 0x3B, 0xD3, 0x7C, 0x0B,
    0x8B, 0x57, 0x64, 0x8B, 0x5C, 0x0E, 0x1C, 0x3B, 0xD3, 0x7D, 0x06,
};
static const uint8_t kSkillLevelExpected[] = {0x3B, 0x44, 0x0E, 0x08};
static const uint8_t kHpRefillExpected[] = {0x89, 0x46, 0x30};
static const uint8_t kModHpRefillExpected[] = {0x89, 0x4E, 0x30};
static const uint8_t kMpRefillExpected[] = {0x89, 0x46, 0x38};
static const uint8_t kBattleReviveExpected[] = {0xC7, 0x45, 0x00, 0x01, 0x00, 0x00, 0x00};
static const PatchSite kSkillLevelSites[] = {
    PATCH_SITE(SKILL_LEVEL_FALLBACK_ADDRESS, kSkillLevelExpected, SkipSkillLevelCheck),
};
static const PatchSite kLevelRefillSites[] = {
    PATCH_SITE(LEVEL_HP_REFILL_ADDRESS, kHpRefillExpected, SkipLevelRefill),
    PATCH_SITE(LEVEL_MP_REFILL_ADDRESS, kMpRefillExpected, SkipLevelRefill),
};
static const PatchSite kModLevelRefillSites[] = {
    PATCH_SITE(MOD300_LEVEL_HP_REFILL_ADDRESS, kModHpRefillExpected, SkipLevelRefill),
    PATCH_SITE(MOD300_LEVEL_MP_REFILL_ADDRESS, kMpRefillExpected, SkipLevelRefill),
};
static const PatchSite kBattleReviveSites[] = {
    PATCH_SITE(BATTLE_REVIVE_ADDRESS, kBattleReviveExpected, SkipBattleRevive),
};
static const PatchSite kModBattleReviveSites[] = {
    PATCH_SITE(MOD300_BATTLE_REVIVE_ADDRESS, kBattleReviveExpected, SkipBattleRevive),
};

/* The mod allows saving on zero, but reserves negative values for unsafe maps.
   Change only the boundary test, never replace the mod's whole predicate. */
static const uint8_t kModSaveRestricted[] = {
    0x8B, 0x80, 0x80, 3, 0, 0, 0x85, 0xC0, 0xB8, 0, 0, 0, 0, 0x7E, 1, 0x40, 0xC3,
};
static const uint8_t kModSaveAnywhere[] = {
    0x8B, 0x80, 0x80, 3, 0, 0, 0x85, 0xC0, 0xB8, 0, 0, 0, 0, 0x7C, 1, 0x40, 0xC3,
};
static const PatchSite kModSaveSites[] = {
    PATCH_SITE(ANYWHERE_SAVE_ADDRESS, kModSaveRestricted, kModSaveAnywhere),
};

/* Empty entries are owned by the mod or the runtime. Only bundled patches
   need restoring. The runtime enables OriginalFixes as a single group. */
#define SITES(table) {table, _countof(table)}
static const PatchGroup kPatchGroups[] = {
    /* The mod already skips the directory check but still requires a CD drive. */
    {ID_NO_CD, SITES(kNoCdSites), {kNoCdSites, 1}, SWITCH_PATCH},
    {ID_ANYWHERE_SAVE, SITES(kAnywhereSaveSites), SITES(kModSaveSites), SWITCH_PATCH},
    {ID_ORIGINAL_FIXES, SITES(kOfflineFixSites), {0}, RESTORE_ONLY},
    {ID_GROWTH, SITES(kGrowthSites), {0}, SWITCH_PATCH},
    {ID_LOOT, SITES(kLootSites), SITES(kLootSites), SWITCH_PATCH},
    {ID_NO_LEVEL_SKILLS, SITES(kSkillLevelSites), SITES(kSkillLevelSites), ENABLE_ONLY},
    {ID_NO_LEVEL_REFILL, SITES(kLevelRefillSites), SITES(kModLevelRefillSites), ENABLE_ONLY},
    {ID_NO_BATTLE_REVIVE, SITES(kBattleReviveSites), SITES(kModBattleReviveSites), ENABLE_ONLY},
};
#undef SITES

static bool WriteProtected(HANDLE process, const PatchSite *site, const uint8_t *bytes) {
    void *address = (void *)(uintptr_t)site->address;
    DWORD old_protection, ignored;
    if (!VirtualProtectEx(process, address, site->length, PAGE_EXECUTE_READWRITE, &old_protection))
        return false;

    SIZE_T written;
    BOOL ok = WriteProcessMemory(process, address, bytes, site->length, &written);
    DWORD error = ok ? ERROR_PARTIAL_COPY : GetLastError();
    BOOL restored = VirtualProtectEx(process, address, site->length, old_protection, &ignored);
    if (!ok || written != site->length) {
        SetLastError(error ? error : ERROR_WRITE_FAULT);
        return false;
    }
    return restored && FlushInstructionCache(process, address, site->length);
}

typedef enum { PATCH_OK, PATCH_SKIPPED, PATCH_FAILED } PatchResult;

/* Read each site once, including any branches that use its result. */
static PatchResult ReadPatchSite(HANDLE process, const PatchSite *site, uint8_t *current) {
    if (site->address == SKILL_LEVEL_FALLBACK_ADDRESS) {
        struct {
            uint8_t checks[sizeof(kSkillPrerequisites)], fallback[sizeof(kSkillLevelExpected)], skip[2];
        } code;
        if (!ReadCastleBytes(process, SKILL_LEVEL_FALLBACK_ADDRESS - sizeof(code.checks), &code, sizeof(code)))
            return PATCH_FAILED;
        if (memcmp(code.checks, kSkillPrerequisites, sizeof(code.checks)) ||
            code.skip[0] != 0x7C || code.skip[1] != 0x2E) return PATCH_SKIPPED;
        memcpy(current, code.fallback, sizeof(code.fallback));
    } else if (site->address == LOOT_ROLL_ADDRESS) {
        struct {
            uint8_t roll[sizeof(kLootExpected)], comparison[sizeof(kLootComparison)];
        } code;
        if (!ReadCastleBytes(process, site->address, &code, sizeof(code))) return PATCH_FAILED;
        if (memcmp(code.comparison, kLootComparison, sizeof(code.comparison))) return PATCH_SKIPPED;
        memcpy(current, code.roll, sizeof(code.roll));
    } else if (!ReadCastleBytes(process, site->address, current, site->length)) {
        return PATCH_FAILED;
    }
    return PATCH_OK;
}

static PatchResult ApplyPatchGroup(HANDLE process, const PatchGroup *group, bool mod300, uint32_t value) {
    PatchSites patches = mod300 ? group->mod : group->standard;
    if (!patches.count || (group->policy == ENABLE_ONLY && !value) ||
        (group->policy == RESTORE_ONLY && value)) return PATCH_OK;
    /* Undo five-in-one MaxLoot so exempt items still get the original roll. */
    if (group->option == ID_LOOT && value == ROLL_MINIMUM) value = ROLL_DEFAULT;
    /* Require every site in a group to match the same known state. */
    bool original = true, patched = true, minimum = true;
    for (size_t i = 0; i < patches.count; ++i) {
        const PatchSite *site = &patches.sites[i];
        uint8_t current[32];
        if (site->length > sizeof(current) || value > ROLL_MINIMUM || (value == ROLL_MINIMUM && !site->minimum)) {
            SetLastError(ERROR_INVALID_DATA);
            return PATCH_FAILED;
        }
        PatchResult result = ReadPatchSite(process, site, current);
        if (result != PATCH_OK) return result;
        original = original && memcmp(current, site->expected, site->length) == 0;
        patched = patched && site->accept_patched && memcmp(current, site->replacement, site->length) == 0;
        minimum = minimum && site->minimum && memcmp(current, site->minimum, site->length) == 0;
        if (!original && !patched && !minimum) return PATCH_SKIPPED;
    }
    if ((value == 0 && original) || (value == 1 && patched) || (value == ROLL_MINIMUM && minimum))
        return PATCH_OK;
    for (size_t i = 0; i < patches.count; ++i) {
        const PatchSite *site = &patches.sites[i];
        const uint8_t *target = value ? site->replacement : site->expected;
        if (value == ROLL_MINIMUM) target = site->minimum;
        if (!WriteProtected(process, site, target)) return PATCH_FAILED;
    }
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
        VirtualProtectEx(process, remote_code, kRuntimeLoaderStubSize, PAGE_EXECUTE_READ, &old_protection) &&
        FlushInstructionCache(process, remote_code, kRuntimeLoaderStubSize);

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

static void Launch(HWND owner, const wchar_t *path) {
    PROCESS_INFORMATION process_info;
    if (!LauncherCreateSuspendedProcess(path, &process_info)) {
        LauncherShowError(owner, L"创建已挂起的游戏进程");
        return;
    }

    wchar_t action[128], skipped[128] = L"", status[192];
    DWORD error, runtime_result = 0;
    CastleVersion version;
    if (!DetectCastleVersion(process_info.hProcess, &version)) {
        error = GetLastError();
        wcscpy_s(action, _countof(action), L"识别游戏版本");
        goto failed;
    }
    bool mod300 = version != CASTLE_STANDARD;
    for (size_t i = 0; i < _countof(kPatchGroups); ++i) {
        const PatchGroup *group = &kPatchGroups[i];
        const LauncherOption *option = &settings[group->option];
        uint32_t value = LauncherIniValue(option->range, option->value);
        PatchResult result = ApplyPatchGroup(process_info.hProcess, group, mod300, value);
        if (result == PATCH_FAILED) {
            error = GetLastError();
            swprintf_s(action, _countof(action), L"%ls「%ls」补丁", value ? L"应用" : L"还原", option->label);
            goto failed;
        }
        if (result == PATCH_SKIPPED) {
            if (*skipped) wcscat_s(skipped, _countof(skipped), L"、");
            wcscat_s(skipped, _countof(skipped), option->label);
        }
    }

    if (!InjectRuntimeDll(process_info.hProcess, &runtime_result)) {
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
    else if (mod300)
        swprintf_s(status, _countof(status), L"已启动「300 块」MOD（%ls），保留 MOD 自带的修复。",
                   version == CASTLE_300 ? L"普通版" : L"高难度版");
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
        L".\\RPG.exe", L".\\RPG2.exe", L".\\exe\\RPG.exe", L".\\exe\\RPG2.exe", L".\\Castle\\exe\\RPG.exe", NULL,
    };
    static const LauncherSpec launcher = {
        L"CastlePatchesWindow", L"《天地劫序传 幽城幻剑录》补丁工具", L"幽城幻剑录",
        L"CastlePatches  /  v" LAUNCHER_VERSION, pages, _countof(pages), settings, _countof(settings),
        L"CastlePatches.ini", candidates, L"幽城幻剑录\0RPG.exe;RPG2.exe\0可执行文件\0*.exe\0\0", Launch,
    };
    return LauncherRun(instance, show, &launcher);
}
