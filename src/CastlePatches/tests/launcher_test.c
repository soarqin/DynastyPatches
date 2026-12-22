/* Exercise Launch with a synthetic process. No executable is started. */
#include "../../launcher/launcher_ui.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

enum Scenario { NORMAL, MIXED, UNKNOWN, UNKNOWN_FIX, READ_ERROR, SHORT_READ,
                WRITE_ERROR, SHORT_WRITE, RESTORE_ERROR, FLUSH_ERROR, MISSING_DLL };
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
    if (game.scenario != FLUSH_ERROR) return TRUE;
    SetLastError(ERROR_GEN_FAILURE);
    return FALSE;
}

#define ReadProcessMemory ReadSite
#define WriteProcessMemory WriteSite
#define VirtualProtectEx ProtectSite
#define FlushInstructionCache(...) FlushSite()
#define ResumeThread(...) ((DWORD)++game.resumes)
#define TerminateProcess(...) (++game.stops)
#define CloseHandle(...) (++game.closes)
#include "../main.c"

enum {
    GROWTH = 1u << ID_MAX_GROWTH,
    TWO_IN_ONE = (1u << ID_NO_CD) | (1u << ID_ORIGINAL_FIXES),
    THREE_IN_ONE = TWO_IN_ONE | (1u << ID_ANYWHERE_SAVE),
    FIVE_IN_ONE = THREE_IN_ONE | GROWTH | (1u << ID_MAX_LOOT),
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
    if (mismatched_rules) {
        CHECK(wcsstr(action, L"识别游戏版本"));
        return;
    }
    CHECK(wcsstr(action, game.scenario == MISSING_DLL ? L"CastleRuntime.dll" : settings[ID_MAX_GROWTH].label));
    if (game.scenario != MISSING_DLL)
        CHECK(wcsstr(action, settings[ID_MAX_GROWTH].value ? L"应用" : L"还原"));
}

void LauncherSetStatus(const wchar_t *message) {
    wcscpy_s(game.status, _countof(game.status), message);
}

const wchar_t *LauncherConfigPath(void) { return L""; }
bool LauncherFileExists(const wchar_t *path) {
    CHECK(game.scenario == MISSING_DLL && !wcscmp(path, L"CastleRuntime.dll"));
    return false;
}
bool LauncherFilePath(const wchar_t *name, wchar_t *path, size_t capacity) {
    return wcscpy_s(path, capacity, name) == 0;
}
void ShowFixList(HWND owner) { (void)owner; abort(); }
int LauncherRun(HINSTANCE instance, int show, const LauncherSpec *spec) {
    (void)instance; (void)show; (void)spec; abort();
}

static const PatchGroup *FindGroup(LPCVOID address, SIZE_T size, const unsigned *index) {
    const PatchGroup *groups = version ? kModPatchGroups : kPatchGroups;
    size_t count = version ? _countof(kModPatchGroups) : _countof(kPatchGroups);
    for (size_t i = 0; i < count; ++i) {
        const PatchGroup *group = &groups[i];
        unsigned next = index[group->option];
        if (next >= group->count || group->sites[next].address != (uintptr_t)address) continue;
        CHECK(group->sites[next].length == size);
        return group;
    }
    abort();
}

static BOOL ReadSite(HANDLE process, LPCVOID address, LPVOID data, SIZE_T size, SIZE_T *read) {
    (void)process;
    *read = size;
    if ((uintptr_t)address == MOD300_SECTION_ADDRESS) {
        IMAGE_SECTION_HEADER section = {0};
        CHECK(size == sizeof(section));
        if (version) {
            memcpy(section.Name, "$300", 4);
            section.Misc.VirtualSize = section.SizeOfRawData = 0x31000;
            section.VirtualAddress = 0x585000;
            section.PointerToRawData = 0x71000;
            section.Characteristics = 0xE0000020;
        }
        memcpy(data, &section, size);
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
    const PatchGroup *group = FindGroup(address, size, reads);
    int option = group->option;
    unsigned index = reads[option]++;
    const PatchSite *site = &group->sites[index];
    enum Scenario fault = option == ID_MAX_GROWTH ? game.scenario : NORMAL;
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
    *read = fault == SHORT_READ ? size - 1 : size;
    return TRUE;
}

static BOOL WriteSite(HANDLE process, LPVOID address, LPCVOID data, SIZE_T size, SIZE_T *written) {
    (void)process;
    const PatchGroup *group = FindGroup(address, size, writes);
    int option = group->option;
    CHECK(reads[option] == group->count);
    const PatchSite *site = &group->sites[writes[option]++];
    bool enabled = settings[option].value != 0;
    CHECK(enabled != ((game.installed & (1u << option)) != 0));
    CHECK(!memcmp(data, enabled ? site->replacement : site->expected, size));
    if (game.scenario == WRITE_ERROR && writes[option] == 2) {
        SetLastError(ERROR_WRITE_FAULT);
        return FALSE;
    }
    *written = game.scenario == SHORT_WRITE ? size - 1 : size;
    return TRUE;
}

static BOOL ProtectSite(HANDLE process, LPVOID address, SIZE_T size, DWORD mode, DWORD *old) {
    (void)process; (void)address; (void)size;
    *old = PAGE_EXECUTE_READ;
    if (mode == PAGE_EXECUTE_READ) {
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
    CHECK(game.error == error && game.closes == 2);
    unsigned total = 0;
    for (size_t i = 0; i < _countof(writes); ++i) total += writes[i];
    CHECK(total == expected_writes && game.restores == expected_writes);
    CHECK(game.stops == (error != 0) && game.resumes == (error == 0));
    CHECK((*game.status != 0) == (error == 0));
    CHECK((wcsstr(game.status, L"最大成长") != NULL) == (scenario == MIXED || scenario == UNKNOWN));
    CHECK((wcsstr(game.status, settings[ID_ORIGINAL_FIXES].label) != NULL) == (scenario == UNKNOWN_FIX));
}

static void CheckGrowth(bool enabled) {
    unsigned installed = enabled ? 0 : GROWTH;
    settings[ID_MAX_GROWTH].value = enabled;
    CHECK(!NeedsRuntime(false));
    CheckLaunch(installed, NORMAL, 0, 3);
    CheckLaunch(installed ^ GROWTH, NORMAL, 0, 0);
    CheckLaunch(installed, MIXED, 0, 0);
    CheckLaunch(installed, UNKNOWN, 0, 0);
    CheckLaunch(installed, READ_ERROR, ERROR_ACCESS_DENIED, 0);
    CheckLaunch(installed, SHORT_READ, ERROR_PARTIAL_COPY, 0);
    CheckLaunch(installed, WRITE_ERROR, ERROR_WRITE_FAULT, 2);
    CheckLaunch(installed, SHORT_WRITE, ERROR_PARTIAL_COPY, 1);
    CheckLaunch(installed, RESTORE_ERROR, ERROR_ACCESS_DENIED, 1);
    CheckLaunch(installed, FLUSH_ERROR, ERROR_GEN_FAILURE, 1);
}

int main(void) {
    for (size_t i = 0; i < _countof(settings); ++i) settings[i].value = settings[i].default_value;
    /* Fresh installs and Reset must load the runtime without any balance opt-ins. */
    CHECK(settings[ID_ORIGINAL_FIXES].value == 1);
    CHECK(!settings[ID_BATTLE_SPEED_FIX].value && !settings[ID_SUMMON_PROFICIENCY].value &&
          !settings[ID_SUMMON_HEAL].value);
    CHECK(NeedsRuntime(false) && NeedsRuntime(true));
    CheckLaunch(0, MISSING_DLL, ERROR_FILE_NOT_FOUND, 3);
    CheckLaunch(TWO_IN_ONE, MISSING_DLL, ERROR_FILE_NOT_FOUND, 1);
    CHECK(!reads[ID_ORIGINAL_FIXES]);
    /* An explicit opt-out still restores both offline fixes on the classic builds. */
    settings[ID_ORIGINAL_FIXES].value = 0;
    CHECK(!NeedsRuntime(false) && !NeedsRuntime(true));
    CheckLaunch(0, NORMAL, 0, 3);
    CheckLaunch(TWO_IN_ONE, NORMAL, 0, 8);
    CheckLaunch(THREE_IN_ONE, NORMAL, 0, 7);
    CheckLaunch(FIVE_IN_ONE, NORMAL, 0, 11);
    settings[ID_NO_CD].value = settings[ID_ANYWHERE_SAVE].value = 0;
    CheckLaunch(0, NORMAL, 0, 0);
    CheckLaunch(TWO_IN_ONE, NORMAL, 0, 9);
    CheckLaunch(THREE_IN_ONE, NORMAL, 0, 10);
    CheckLaunch(FIVE_IN_ONE, NORMAL, 0, 14);
    /* A mismatch at the last resistance site must leave both offline fixes untouched. */
    CheckLaunch(FIVE_IN_ONE, UNKNOWN_FIX, 0, 7);
    CHECK(writes[ID_ORIGINAL_FIXES] == 0);
    CheckGrowth(true);
    CheckGrowth(false);
    settings[ID_ORIGINAL_FIXES].value = 1;
    CheckLaunch(TWO_IN_ONE, MISSING_DLL, ERROR_FILE_NOT_FOUND, 2);
    CHECK(reads[ID_ORIGINAL_FIXES] == 0);
    settings[ID_ORIGINAL_FIXES].value = 0;
    settings[ID_DISPLAY_MODE].value = CASTLE_WINDOWED;
    CheckLaunch(TWO_IN_ONE, MISSING_DLL, ERROR_FILE_NOT_FOUND, 9);
    settings[ID_DISPLAY_MODE].value = CASTLE_FULLSCREEN;
    const unsigned mod = (1u << ID_ANYWHERE_SAVE) | (1u << ID_ORIGINAL_FIXES);
    for (version = CASTLE_300; version <= CASTLE_300_2; ++version) {
        CheckLaunch(mod, NORMAL, 0, 1);
        CHECK(!reads[ID_ORIGINAL_FIXES] && !reads[ID_MAX_GROWTH] && writes[ID_ANYWHERE_SAVE] == 1);
        CHECK(wcsstr(game.status, version == CASTLE_300 ? L"普通版" : L"高难度版"));
        settings[ID_BATTLE_SPEED_FIX].value = settings[ID_SUMMON_PROFICIENCY].value = settings[ID_SUMMON_HEAL].value = 1;
        settings[ID_NO_CD].value = settings[ID_ANYWHERE_SAVE].value = 1;
        CheckLaunch(mod, NORMAL, 0, 1);
        CHECK(writes[ID_NO_CD] == 1 && !writes[ID_ANYWHERE_SAVE]);
        settings[ID_MAX_GROWTH].value = 1;
        CheckLaunch(mod, MISSING_DLL, ERROR_FILE_NOT_FOUND, 1);
        settings[ID_MAX_GROWTH].value = 0;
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
