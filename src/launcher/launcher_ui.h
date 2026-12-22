#ifndef LAUNCHER_UI_H
#define LAUNCHER_UI_H

#include <windows.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const wchar_t *name;
    const wchar_t *hint;
} LauncherPage;

typedef struct {
    uint32_t first, last;
    const wchar_t *const *labels; /* NULL for numeric multipliers. */
    const uint32_t *ini_values; /* Optional INI values in display order. */
    void (*format_label)(uint32_t ini_value, wchar_t *text, size_t capacity);
} LauncherRange;

static inline uint32_t LauncherIniValue(const LauncherRange *range, uint32_t value) {
    return range && range->ini_values ? range->ini_values[value - range->first] : value;
}

typedef struct LauncherOption {
    int page;
    const wchar_t *label;
    const wchar_t *section;
    const wchar_t *key;
    uint32_t default_value;
    const LauncherRange *range; /* NULL for a checkbox. */
    const struct LauncherOption *depends_on;
    bool clear_when_disabled;
    uint32_t value; /* UI value in the range, translated on load and save if mapped. */
    bool shader_picker;
    bool runtime_ini; /* The runtime reads this option from disk at startup. */
    uint32_t disabled_value; /* Value of depends_on that disables this option. */
    const wchar_t *details_label;
    void (*show_details)(HWND owner); /* Optional button beside a checkbox. */
} LauncherOption;

static inline bool LauncherOptionEnabled(const LauncherOption *option) {
    return !option->depends_on || option->depends_on->value != option->disabled_value;
}

typedef struct {
    const wchar_t *window_class;
    const wchar_t *title;
    const wchar_t *game;
    const wchar_t *version_label;
    const LauncherPage *pages;
    int page_count;
    LauncherOption *options;
    int option_count;
    const wchar_t *config_name;
    const wchar_t *const *game_candidates; /* NULL-terminated, in discovery order. */
    const wchar_t *game_filter;
    void (*launch)(HWND owner, const wchar_t *path);
} LauncherSpec;

int LauncherRun(HINSTANCE instance, int show, const LauncherSpec *spec);
void LauncherSetStatus(const wchar_t *message);
const wchar_t *LauncherConfigPath(void);
bool LauncherFileExists(const wchar_t *path);
bool LauncherFilePath(const wchar_t *name, wchar_t *path, size_t capacity);
bool LauncherCreateSuspendedProcess(const wchar_t *path, PROCESS_INFORMATION *info);
void LauncherShowError(HWND owner, const wchar_t *action);

#endif
