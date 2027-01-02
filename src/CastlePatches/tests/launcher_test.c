/* Exercise Launch with a synthetic process. No executable is started. */
#include "../../launcher/launcher_ui.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

enum Scenario { NORMAL, WRONG_MACHINE, UNKNOWN_SECTION, MIXED, UNKNOWN, UNKNOWN_FIX, UNKNOWN_LOOT_COMPARISON,
                UNKNOWN_SKILL_BRANCH, UNKNOWN_SKILL_CHECK, UNKNOWN_MP_REFILL, UNKNOWN_REVIVE, READ_ERROR, SHORT_READ,
                WRITE_ERROR, SHORT_WRITE, RESTORE_ERROR, FLUSH_ERROR, LOADER_FLUSH_ERROR, MISSING_DLL, INIT_ERROR };
static struct {
    enum Scenario scenario;
    unsigned installed, restores, closes;
    int resumes, stops;
    DWORD error;
    wchar_t status[192];
} game;

static BOOL ReadSite(HANDLE, LPCVOID, LPVOID, SIZE_T, SIZE_T *);
static BOOL WriteSite(HANDLE, LPVOID, LPCVOID, SIZE_T, SIZE_T *);
static BOOL ProtectSite(HANDLE, LPVOID, SIZE_T, DWORD, DWORD *);
static BOOL FlushSite(void) {
    if (game.scenario != FLUSH_ERROR && game.scenario != LOADER_FLUSH_ERROR) return TRUE;
    SetLastError(ERROR_GEN_FAILURE);
    return FALSE;
}

#define ReadProcessMemory ReadSite
#define WriteProcessMemory WriteSite
#define VirtualProtectEx ProtectSite
#define FlushInstructionCache(...) FlushSite()
/* Model the loader's two 32-bit allocations and its thread without running the stub. */
#define TEST_DATA ((LPVOID)(uintptr_t)0x10000)
#define TEST_CODE ((LPVOID)(uintptr_t)0x20000)
#define VirtualAllocEx(process, address, size, type, access) ((size) == RUNTIME_STUB_DATA_SIZE ? TEST_DATA : TEST_CODE)
#define VirtualFreeEx(...) ((void)0)
#define CreateRemoteThread(...) ((HANDLE)(uintptr_t)1)
#define WaitForSingleObject(...) WAIT_OBJECT_0
#define GetExitCodeThread(thread, result) (*(result) = game.scenario == INIT_ERROR ? 240 : 1, TRUE)
#define ResumeThread(...) ((DWORD)++game.resumes)
#define TerminateProcess(...) (++game.stops)
#define CloseHandle(...) (++game.closes)
#include "../main.c"

enum {
    GROWTH = 1u << ID_GROWTH,
    LOOT = 1u << ID_LOOT,
    TWO_IN_ONE = (1u << ID_NO_CD) | (1u << ID_ORIGINAL_FIXES),
    THREE_IN_ONE = TWO_IN_ONE | (1u << ID_ANYWHERE_SAVE),
    FIVE_IN_ONE = THREE_IN_ONE | GROWTH | LOOT,
};
static unsigned reads[_countof(settings)], writes[_countof(settings)];
static CastleVersion version;
static bool mismatched_rules;

bool LauncherCreateSuspendedProcess(const wchar_t *path, PROCESS_INFORMATION *info) {
    (void)path;
    *info = (PROCESS_INFORMATION){0};
    return true;
}

void LauncherShowError(HWND owner, const wchar_t *action) {
    (void)owner;
    game.error = GetLastError();
    if (mismatched_rules || game.scenario == WRONG_MACHINE || game.scenario == UNKNOWN_SECTION) {
        CHECK(wcsstr(action, L"识别游戏版本"));
        return;
    }
    if (game.scenario == MISSING_DLL || game.scenario == INIT_ERROR || game.scenario == LOADER_FLUSH_ERROR) {
        CHECK(wcsstr(action, L"CastleRuntime.dll"));
        if (game.scenario == INIT_ERROR) CHECK(wcsstr(action, L"240"));
    } else {
        CHECK(wcsstr(action, settings[ID_GROWTH].label));
        CHECK(wcsstr(action, settings[ID_GROWTH].value != CHOICE_DEFAULT ? L"应用" : L"还原"));
    }
}

void LauncherSetStatus(const wchar_t *message) {
    wcscpy_s(game.status, _countof(game.status), message);
}

bool LauncherFileExists(const wchar_t *path) {
    CHECK(!wcscmp(path, L"CastleRuntime.dll"));
    return game.scenario != MISSING_DLL;
}
bool LauncherFilePath(const wchar_t *name, wchar_t *path, size_t capacity) {
    return wcscpy_s(path, capacity, name) == 0;
}
void ShowFixList(HWND owner) { (void)owner; abort(); }
int LauncherRun(HINSTANCE instance, int show, const LauncherSpec *spec) {
    (void)instance; (void)show; (void)spec; abort();
}

static const PatchSite *FindSite(LPCVOID address, SIZE_T size, unsigned *index, int *option) {
    for (size_t i = 0; i < _countof(kPatchGroups); ++i) {
        const PatchGroup *group = &kPatchGroups[i];
        PatchSites patches = version ? group->mod : group->standard;
        *option = group->option;
        unsigned next = index[*option];
        if (next >= patches.count || patches.sites[next].address != (uintptr_t)address) continue;
        CHECK(patches.sites[next].length == size);
        if (index == writes) CHECK(reads[*option] == patches.count);
        ++index[*option];
        return &patches.sites[next];
    }
    abort();
}

static BOOL ReadSite(HANDLE process, LPCVOID address, LPVOID data, SIZE_T size, SIZE_T *read) {
    (void)process;
    *read = size;
    if ((uintptr_t)address == 0x4438DD) {
        const uint8_t fallback[] = {0x3B, 0x44, 0x0E, 8, 0x7C, 0x2E};
        CHECK(size == 72 && size == sizeof(kSkillPrerequisites) + sizeof(fallback));
        memcpy(data, kSkillPrerequisites, sizeof(kSkillPrerequisites));
        memcpy((uint8_t *)data + sizeof(kSkillPrerequisites), fallback, sizeof(fallback));
        if (game.scenario == UNKNOWN_SKILL_BRANCH) ((uint8_t *)data)[70] ^= 1;
        if (game.scenario == UNKNOWN_SKILL_CHECK) ((uint8_t *)data)[9] ^= 1;
        address = (LPCVOID)SKILL_LEVEL_FALLBACK_ADDRESS;
        data = (uint8_t *)data + sizeof(kSkillPrerequisites);
        size = sizeof(kSkillLevelExpected);
    } else if ((uintptr_t)address == LOOT_ROLL_ADDRESS) {
        CHECK(size == sizeof(kLootExpected) + sizeof(kLootComparison));
        uint8_t *comparison = (uint8_t *)data + sizeof(kLootExpected);
        memcpy(comparison, kLootComparison, sizeof(kLootComparison));
        if (game.scenario == UNKNOWN_LOOT_COMPARISON) comparison[3] ^= 1;
        size = sizeof(kLootExpected);
    }
    if ((uintptr_t)address == CASTLE_NT_HEADERS_ADDRESS) {
        CastleHeaders image = {0};
        CHECK(size == sizeof(image) && (uintptr_t)address + offsetof(CastleHeaders, sections[4]) == 0x4002A8);
        image.nt.Signature = IMAGE_NT_SIGNATURE;
        image.nt.FileHeader.Machine = game.scenario == WRONG_MACHINE ? IMAGE_FILE_MACHINE_AMD64 : IMAGE_FILE_MACHINE_I386;
        image.nt.FileHeader.NumberOfSections = version ? 5 : 4;
        image.nt.FileHeader.SizeOfOptionalHeader = sizeof(IMAGE_OPTIONAL_HEADER32);
        image.nt.OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR32_MAGIC;
        image.nt.OptionalHeader.ImageBase = 0x400000;
        image.nt.OptionalHeader.SizeOfImage = version ? 0x5B6000 : 0x585000;
        IMAGE_SECTION_HEADER *section = &image.sections[4];
        if (version) {
            memcpy(section->Name, "$300", 4);
            section->Misc.VirtualSize = section->SizeOfRawData = 0x31000;
            section->VirtualAddress = 0x585000;
            section->PointerToRawData = 0x71000;
            section->Characteristics = 0xE0000020;
        }
        if (game.scenario == UNKNOWN_SECTION) {
            memcpy(section->Name, "$301", 4);
            section->VirtualAddress = 0x586000;
        }
        memcpy(data, &image, size);
        return TRUE;
    }
    if ((uintptr_t)address == MOD300_LOAD_STATS_ADDRESS) {
        CHECK(size == 5 && version);
        memcpy(data, version == CASTLE_300 ? "\xE8\xA7\xC1\x54\0" : "\x90\x90\x90\x90\x90", size);
        return TRUE;
    }
    if ((uintptr_t)address == MOD300_MONEY_RANGE_ADDRESS) {
        CHECK(size == 6 && version);
        bool regular = (version == CASTLE_300) != mismatched_rules;
        memcpy(data, regular ? "\x8B\x8E\xA9\xE3\0\0" : "\xE8\x82\x46\x54\0\x90", size);
        return TRUE;
    }
    int option;
    const PatchSite *site = FindSite(address, size, reads, &option);
    unsigned index = reads[option] - 1;
    enum Scenario fault = option == ID_GROWTH ? game.scenario : NORMAL;
    if (fault == READ_ERROR) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    bool patched = (game.installed & (1u << option)) != 0;
    if (fault == MIXED && index == 1) patched = !patched;
    memcpy(data, patched ? site->replacement : site->expected, size);
    if (fault == UNKNOWN && index == 2) memset(data, 0, size);
    if (game.scenario == UNKNOWN_FIX && site->address == RESISTANCE_FIX_6_ADDRESS)
        memset(data, 0, size);
    if ((game.scenario == UNKNOWN_MP_REFILL && option == ID_NO_LEVEL_REFILL && index == 1) ||
        (game.scenario == UNKNOWN_REVIVE && option == ID_NO_BATTLE_REVIVE))
        memset(data, 0, size);
    if (fault == SHORT_READ) --*read;
    return TRUE;
}

static BOOL WriteSite(HANDLE process, LPVOID address, LPCVOID data, SIZE_T size, SIZE_T *written) {
    (void)process;
    if (address == TEST_DATA || address == TEST_CODE) {
        CHECK(size == (address == TEST_DATA ? RUNTIME_STUB_DATA_SIZE : kRuntimeLoaderStubSize));
        *written = size;
        return TRUE;
    }
    int option;
    const PatchSite *site = FindSite(address, size, writes, &option);
    const uint8_t *expected = settings[option].value ? site->replacement : site->expected;
    if (option == ID_GROWTH) {
        const uint8_t *choices[] = {site->minimum, site->expected, site->replacement};
        expected = choices[settings[option].value];
    } else if (option == ID_LOOT) {
        expected = settings[option].value == CHOICE_HIGH ? site->replacement : site->expected;
    }
    CHECK(expected != ((game.installed & (1u << option)) ? site->replacement : site->expected));
    CHECK(expected && !memcmp(data, expected, size));
    if (option == ID_NO_LEVEL_SKILLS || option == ID_NO_LEVEL_REFILL || option == ID_NO_BATTLE_REVIVE) {
        CHECK(settings[option].value);
        for (SIZE_T i = 0; i < size; ++i) CHECK(((const uint8_t *)data)[i] == 0x90);
    }
    if (game.scenario == WRITE_ERROR && writes[option] == 2) {
        SetLastError(ERROR_WRITE_FAULT);
        return FALSE;
    }
    *written = game.scenario == SHORT_WRITE ? size - 1 : size;
    return TRUE;
}

static BOOL ProtectSite(HANDLE process, LPVOID address, SIZE_T size, DWORD mode, DWORD *old) {
    (void)process; (void)size;
    *old = PAGE_EXECUTE_READ;
    if (mode == PAGE_EXECUTE_READ && address != TEST_CODE) {
        ++game.restores;
        SetLastError(ERROR_ACCESS_DENIED);
        if (game.scenario == RESTORE_ERROR) return FALSE;
    }
    return TRUE;
}

static void CheckLaunch(unsigned installed, enum Scenario scenario, DWORD error, unsigned expected_writes) {
    memset(&game, 0, sizeof(game));
    memset(reads, 0, sizeof(reads));
    memset(writes, 0, sizeof(writes));
    game.installed = installed;
    game.scenario = scenario;
    Launch(NULL, L"test");
    bool loader_ran = error == 0 || scenario == INIT_ERROR;
    CHECK(game.error == error && game.closes == (loader_ran ? 3u : 2u));
    unsigned total = 0;
    for (size_t i = 0; i < _countof(writes); ++i) total += writes[i];
    CHECK(total == expected_writes && game.restores == expected_writes);
    CHECK(game.stops == (error != 0) && game.resumes == (error == 0));
    CHECK((*game.status != 0) == (error == 0));
    CHECK((wcsstr(game.status, settings[ID_GROWTH].label) != NULL) == (scenario == MIXED || scenario == UNKNOWN));
    CHECK((wcsstr(game.status, settings[ID_LOOT].label) != NULL) == (scenario == UNKNOWN_LOOT_COMPARISON));
    CHECK((wcsstr(game.status, settings[ID_ORIGINAL_FIXES].label) != NULL) == (scenario == UNKNOWN_FIX));
}

static void CheckGrowth(unsigned choice) {
    unsigned installed = choice == CHOICE_HIGH ? 0 : GROWTH;
    settings[ID_GROWTH].value = choice;
    CheckLaunch(installed, NORMAL, 0, 3);
    CheckLaunch(installed ^ GROWTH, NORMAL, 0, choice == CHOICE_LOW ? 3 : 0);
    CheckLaunch(installed, MIXED, 0, 0);
    CheckLaunch(installed, UNKNOWN, 0, 0);
    CheckLaunch(installed, READ_ERROR, ERROR_ACCESS_DENIED, 0);
    CheckLaunch(installed, SHORT_READ, ERROR_PARTIAL_COPY, 0);
    CheckLaunch(installed, WRITE_ERROR, ERROR_WRITE_FAULT, 2);
    CheckLaunch(installed, SHORT_WRITE, ERROR_PARTIAL_COPY, 1);
    CheckLaunch(installed, RESTORE_ERROR, ERROR_ACCESS_DENIED, 1);
    CheckLaunch(installed, FLUSH_ERROR, ERROR_GEN_FAILURE, 1);
}

static void CheckRollOptions(void) {
    const uint32_t stored[] = {2, 0, 1};
    for (int id = ID_GROWTH; id <= ID_LOOT; ++id) {
        const LauncherOption *option = &settings[id];
        CHECK(option->value == CHOICE_DEFAULT && option->range->last == CHOICE_HIGH);
        for (unsigned i = 0; i < _countof(stored); ++i)
            CHECK(LauncherIniValue(option->range, i) == stored[i]);
    }
    CHECK(settings[ID_LOOT].runtime_ini);
}

static void CheckSettlementOptions(void) {
    CHECK(!wcscmp(settings[ID_NO_LEVEL_SKILLS].label, L"不按最高等级习得绝学"));
    const int ids[] = {ID_NO_LEVEL_SKILLS, ID_NO_LEVEL_REFILL, ID_NO_BATTLE_REVIVE};
    const wchar_t *keys[] = {L"NoLevelSkills", L"NoLevelRefill", L"NoBattleRevive"};
    for (unsigned i = 0; i < _countof(ids); ++i) {
        const LauncherOption *option = &settings[ids[i]];
        CHECK(option->page == RULES && !option->range && !option->value);
        CHECK(!wcscmp(option->section, L"Patches") && !wcscmp(option->key, keys[i]));
    }
    const unsigned sites[] = {1, 2, 1};
    for (unsigned mask = 0; mask < (1u << _countof(ids)); ++mask) {
        unsigned total = 0;
        for (unsigned i = 0; i < _countof(ids); ++i) {
            settings[ids[i]].value = (mask >> i) & 1;
            if (settings[ids[i]].value) total += sites[i];
        }
        CheckLaunch(0, NORMAL, 0, total);
        for (unsigned i = 0; i < _countof(ids); ++i) {
            unsigned expected = settings[ids[i]].value ? sites[i] : 0;
            CHECK(reads[ids[i]] == expected && writes[ids[i]] == expected);
        }
    }
    /* With all three on, a mismatch must skip exactly its own group. */
    CheckLaunch(0, UNKNOWN_SKILL_BRANCH, 0, 3);
    CHECK(!writes[ID_NO_LEVEL_SKILLS] && wcsstr(game.status, settings[ID_NO_LEVEL_SKILLS].label));
    CheckLaunch(0, UNKNOWN_SKILL_CHECK, 0, 3);
    CHECK(!writes[ID_NO_LEVEL_SKILLS] && wcsstr(game.status, settings[ID_NO_LEVEL_SKILLS].label));
    CheckLaunch(0, UNKNOWN_MP_REFILL, 0, 2);
    CHECK(!writes[ID_NO_LEVEL_REFILL] && wcsstr(game.status, settings[ID_NO_LEVEL_REFILL].label));
    CheckLaunch(0, UNKNOWN_REVIVE, 0, 3);
    CHECK(!writes[ID_NO_BATTLE_REVIVE] && wcsstr(game.status, settings[ID_NO_BATTLE_REVIVE].label));
    for (unsigned i = 0; i < _countof(ids); ++i) settings[ids[i]].value = 0;
}

int main(void) {
    for (size_t i = 0; i < _countof(settings); ++i) settings[i].value = settings[i].default_value;
    /* Fresh installs and Reset must load the runtime without any balance opt-ins. */
    CHECK(settings[ID_ORIGINAL_FIXES].value == 1);
    const LauncherOption *memory = &settings[ID_COMMAND_MEMORY], *skip = &settings[ID_SKIP_USE_CONFIRM];
    CHECK(memory->page == CONTROLS && memory->value == 1 && memory->runtime_ini && !memory->depends_on);
    CHECK(!wcscmp(memory->key, L"BattleCommandMemory") && !wcscmp(memory->section, L"Patches"));
    CHECK(skip->page == CONTROLS && !skip->value && skip->runtime_ini && !skip->depends_on);
    CHECK(!wcscmp(skip->key, L"SkipUseConfirm") && !wcscmp(skip->section, L"Patches"));
    const LauncherOption *refine = &settings[ID_BATCH_REFINE];
    CHECK(refine->page == CONTROLS && !refine->value && refine->runtime_ini && !refine->depends_on);
    CHECK(!wcscmp(refine->section, L"Patches") && !wcscmp(refine->key, L"BatchRefine"));
    const LauncherOption *icons = &settings[ID_BATTLE_STATUS_ICONS];
    CHECK(icons->page == DISPLAY && !icons->value && icons->runtime_ini && !icons->depends_on);
    CHECK(!wcscmp(icons->section, L"Patches") && !wcscmp(icons->key, L"BattleStatusIcons"));
    const LauncherOption *weak = &settings[ID_BATTLE_WEAK_POSE];
    CHECK(weak->page == DISPLAY && !weak->value && weak->runtime_ini && !weak->depends_on);
    CHECK(!wcscmp(weak->section, L"Patches") && !wcscmp(weak->key, L"BattleWeakPose"));
    const LauncherOption *save = &settings[ID_EXTENDED_SAVE];
    CHECK(save->page == BASIC && !save->value && save->runtime_ini && !save->depends_on);
    CHECK(!wcscmp(save->section, L"Patches") && !wcscmp(save->key, L"ExtendedSave"));
    CHECK(save->range && save->range->first == 0 && save->range->last == 2 && save->range->labels);
    CheckRollOptions();
    CheckLaunch(0, WRONG_MACHINE, ERROR_REVISION_MISMATCH, 0);
    CheckLaunch(0, UNKNOWN_SECTION, ERROR_REVISION_MISMATCH, 0);
    const LauncherOption *speed = &settings[ID_GAME_SPEED];
    CHECK(speed->page == RULES && !speed->range && !speed->value && speed->runtime_ini);
    CHECK(!wcscmp(speed->section, L"Patches") && !wcscmp(speed->key, L"DynamicGameSpeed"));
    const LauncherOption *realtime = &settings[ID_FULL_REALTIME_BATTLE];
    CHECK(realtime->page == RULES && !realtime->range && !realtime->value && realtime->runtime_ini);
    CHECK(!wcscmp(realtime->section, L"Patches") && !wcscmp(realtime->key, L"FullRealtimeBattle"));
    CHECK(!settings[ID_BATTLE_SPEED_FIX].value && !settings[ID_SUMMON_PROFICIENCY].value &&
          !settings[ID_SUMMON_HEAL].value);
    const LauncherOption *luanshen = &settings[ID_LUANSHEN_CANCEL_READY];
    CHECK(luanshen->page == BASIC && !luanshen->value && luanshen->runtime_ini && !luanshen->depends_on);
    CHECK(!wcscmp(luanshen->section, L"Patches") && !wcscmp(luanshen->key, L"LuanshenCancelReady"));
    CheckLaunch(0, MISSING_DLL, ERROR_FILE_NOT_FOUND, 3);
    CheckLaunch(TWO_IN_ONE, MISSING_DLL, ERROR_FILE_NOT_FOUND, 1);
    CHECK(!reads[ID_ORIGINAL_FIXES]);
    /* An explicit opt-out still restores both offline fixes on the classic builds. */
    settings[ID_ORIGINAL_FIXES].value = 0;
    CheckLaunch(0, NORMAL, 0, 3);
    CheckLaunch(TWO_IN_ONE, NORMAL, 0, 8);
    CheckLaunch(THREE_IN_ONE, NORMAL, 0, 7);
    CheckLaunch(FIVE_IN_ONE, NORMAL, 0, 11);
    settings[ID_NO_CD].value = settings[ID_ANYWHERE_SAVE].value = 0;
    CheckSettlementOptions();
    /* Diagonal movement still requires the DLL with every option off. */
    CheckLaunch(0, MISSING_DLL, ERROR_FILE_NOT_FOUND, 0);
    CheckLaunch(0, LOADER_FLUSH_ERROR, ERROR_GEN_FAILURE, 0);
    CheckLaunch(0, INIT_ERROR, ERROR_DLL_INIT_FAILED, 0);
    CheckLaunch(0, NORMAL, 0, 0);
    CheckLaunch(TWO_IN_ONE, NORMAL, 0, 9);
    CheckLaunch(THREE_IN_ONE, NORMAL, 0, 10);
    CheckLaunch(FIVE_IN_ONE, NORMAL, 0, 14);
    /* A mismatch at the last resistance site must leave both offline fixes untouched. */
    CheckLaunch(FIVE_IN_ONE, UNKNOWN_FIX, 0, 7);
    CHECK(writes[ID_ORIGINAL_FIXES] == 0);
    CheckGrowth(CHOICE_HIGH);
    CheckGrowth(CHOICE_LOW);
    settings[ID_LOOT].value = CHOICE_LOW;
    CheckLaunch(0, MISSING_DLL, ERROR_FILE_NOT_FOUND, 3);
    CHECK(writes[ID_LOOT] == 0);
    CheckLaunch(FIVE_IN_ONE, MISSING_DLL, ERROR_FILE_NOT_FOUND, 14);
    CHECK(writes[ID_LOOT] == 1);
    settings[ID_LOOT].value = CHOICE_HIGH;
    CheckLaunch(0, UNKNOWN_LOOT_COMPARISON, 0, 3);
    CHECK(writes[ID_LOOT] == 0);
    CheckLaunch(LOOT, NORMAL, 0, 3);
    settings[ID_LOOT].value = CHOICE_DEFAULT;
    CheckGrowth(CHOICE_DEFAULT);
    settings[ID_ORIGINAL_FIXES].value = 1;
    CheckLaunch(TWO_IN_ONE, MISSING_DLL, ERROR_FILE_NOT_FOUND, 2);
    CHECK(reads[ID_ORIGINAL_FIXES] == 0);
    settings[ID_ORIGINAL_FIXES].value = 0;
    settings[ID_DISPLAY_MODE].value = CASTLE_WINDOWED;
    CheckLaunch(TWO_IN_ONE, MISSING_DLL, ERROR_FILE_NOT_FOUND, 9);
    settings[ID_DISPLAY_MODE].value = CASTLE_FULLSCREEN;
    const unsigned mod = (1u << ID_ANYWHERE_SAVE) | (1u << ID_ORIGINAL_FIXES);
    for (version = CASTLE_300; version <= CASTLE_300_2; ++version) {
        CheckLaunch(0, UNKNOWN_SECTION, ERROR_REVISION_MISMATCH, 0);
        CheckSettlementOptions();
        CheckLaunch(mod, NORMAL, 0, 1);
        CHECK(!reads[ID_ORIGINAL_FIXES] && !reads[ID_GROWTH] && writes[ID_ANYWHERE_SAVE] == 1);
        CHECK(wcsstr(game.status, version == CASTLE_300 ? L"普通版" : L"高难度版"));
        settings[ID_BATTLE_SPEED_FIX].value = settings[ID_SUMMON_PROFICIENCY].value = settings[ID_SUMMON_HEAL].value = 1;
        settings[ID_NO_CD].value = settings[ID_ANYWHERE_SAVE].value = 1;
        CheckLaunch(mod, NORMAL, 0, 1);
        CHECK(writes[ID_NO_CD] == 1 && !writes[ID_ANYWHERE_SAVE]);
        settings[ID_LOOT].value = CHOICE_LOW;
        CheckLaunch(mod, MISSING_DLL, ERROR_FILE_NOT_FOUND, 1);
        CHECK(writes[ID_LOOT] == 0);
        settings[ID_GROWTH].value = CHOICE_LOW;
        CheckLaunch(mod, MISSING_DLL, ERROR_FILE_NOT_FOUND, 1);
        settings[ID_LOOT].value = CHOICE_DEFAULT;
        settings[ID_GROWTH].value = CHOICE_HIGH;
        CheckLaunch(mod, MISSING_DLL, ERROR_FILE_NOT_FOUND, 1);
        settings[ID_GROWTH].value = CHOICE_DEFAULT;
        settings[ID_ORIGINAL_FIXES].value = 1;
        CheckLaunch(mod, MISSING_DLL, ERROR_FILE_NOT_FOUND, 1);
        CHECK(!reads[ID_ORIGINAL_FIXES]);
        settings[ID_ORIGINAL_FIXES].value = settings[ID_NO_CD].value = settings[ID_ANYWHERE_SAVE].value = 0;
        mismatched_rules = true;
        CheckLaunch(mod, NORMAL, ERROR_REVISION_MISMATCH, 0);
        mismatched_rules = false;
    }
    return 0;
}
