/* Exercise Launch with a synthetic process. No executable is started. */
#include "../../launcher/launcher_ui.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

enum Scenario { ORIGINAL, PATCHED, MIXED, UNKNOWN, READ_ERROR, SHORT_READ,
                WRITE_ERROR, SHORT_WRITE, RESTORE_ERROR, FLUSH_ERROR, MISSING_DLL };
static struct {
    enum Scenario scenario;
    unsigned reads, writes, restores, closes;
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

bool LauncherCreateSuspendedProcess(const wchar_t *path, PROCESS_INFORMATION *info) {
    (void)path;
    *info = (PROCESS_INFORMATION){0};
    return true;
}

void LauncherShowError(HWND owner, const wchar_t *action) {
    (void)owner;
    game.error = GetLastError();
    CHECK(wcsstr(action, game.scenario == MISSING_DLL ? L"CastleRuntime.dll" : settings[ID_MAX_GROWTH].label));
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

static BOOL ReadSite(HANDLE process, LPCVOID address, LPVOID data, SIZE_T size, SIZE_T *read) {
    (void)process;
    CHECK(game.reads < _countof(kMaxGrowthSites));
    const PatchSite *site = &kMaxGrowthSites[game.reads++];
    CHECK((uintptr_t)address == site->address && size == site->length);
    if (game.scenario == READ_ERROR) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    bool patched = game.scenario == PATCHED || (game.scenario == MIXED && game.reads == 2);
    memcpy(data, patched ? site->replacement : site->expected, size);
    if (game.scenario == UNKNOWN && game.reads == 3) memset(data, 0, size);
    *read = game.scenario == SHORT_READ ? size - 1 : size;
    return TRUE;
}

static BOOL WriteSite(HANDLE process, LPVOID address, LPCVOID data, SIZE_T size, SIZE_T *written) {
    (void)process;
    CHECK(game.reads == _countof(kMaxGrowthSites) && game.writes < game.reads);
    const PatchSite *site = &kMaxGrowthSites[game.writes++];
    CHECK((uintptr_t)address == site->address && size == site->length);
    CHECK(!memcmp(data, site->replacement, size));
    if (game.scenario == WRITE_ERROR && game.writes == 2) {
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

static void CheckLaunch(enum Scenario scenario, DWORD error, unsigned writes) {
    memset(&game, 0, sizeof(game));
    game.scenario = scenario;
    Launch(NULL, L"test");
    CHECK(game.error == error && game.closes == 2);
    CHECK(game.writes == writes && game.restores == writes);
    CHECK(game.stops == (error != 0) && game.resumes == (error == 0));
    CHECK((*game.status != 0) == (error == 0));
    CHECK((wcsstr(game.status, L"最大成长") != NULL) == (scenario == MIXED || scenario == UNKNOWN));
}

int main(void) {
    for (size_t i = 0; i < _countof(settings); ++i) settings[i].value = settings[i].default_value;
    settings[ID_NO_CD].value = settings[ID_ANYWHERE_SAVE].value = 0;
    settings[ID_MAX_GROWTH].value = 1;
    CHECK(!NeedsRuntime());
    CheckLaunch(ORIGINAL, 0, 3);
    CheckLaunch(PATCHED, 0, 0);
    CheckLaunch(MIXED, 0, 0);
    CheckLaunch(UNKNOWN, 0, 0);
    CheckLaunch(READ_ERROR, ERROR_ACCESS_DENIED, 0);
    CheckLaunch(SHORT_READ, ERROR_PARTIAL_COPY, 0);
    CheckLaunch(WRITE_ERROR, ERROR_WRITE_FAULT, 2);
    CheckLaunch(SHORT_WRITE, ERROR_PARTIAL_COPY, 1);
    CheckLaunch(RESTORE_ERROR, ERROR_ACCESS_DENIED, 1);
    CheckLaunch(FLUSH_ERROR, ERROR_GEN_FAILURE, 1);
    settings[ID_MAX_GROWTH].value = 0;
    settings[ID_DISPLAY_MODE].value = CASTLE_WINDOWED;
    CheckLaunch(MISSING_DLL, ERROR_FILE_NOT_FOUND, 0);
    return 0;
}
