#include "ini_path.h"

#include <shlwapi.h>
#include <wchar.h>

static const wchar_t prefix[] = L"utf8:";
enum { PREFIX_LENGTH = ARRAYSIZE(prefix) - 1, ENCODED_CAPACITY = PREFIX_LENGTH + 9 * MAX_PATH };

bool ReadIniPath(const wchar_t *ini, const wchar_t *section, const wchar_t *key, wchar_t path[MAX_PATH]) {
    wchar_t value[ENCODED_CAPACITY];
    path[0] = L'\0';
    if (!ini || !*ini) return false;
    DWORD length = GetPrivateProfileStringW(section, key, L"", value, ARRAYSIZE(value), ini);
    if (length == 0 || length >= ARRAYSIZE(value) - 1) return false;

    if (wcsncmp(value, prefix, PREFIX_LENGTH) == 0) {
        DWORD size = MAX_PATH;
        if (FAILED(UrlUnescapeW(value + PREFIX_LENGTH, path, &size, URL_UNESCAPE_AS_UTF8))) {
            path[0] = L'\0';
            return false;
        }
    } else if (length < MAX_PATH) {
        wcscpy_s(path, MAX_PATH, value);
    }
    return *path != L'\0';
}

bool WriteEncodedIniPath(const wchar_t *ini, const wchar_t *section, const wchar_t *key, const wchar_t *path) {
    if (!ini || !*ini) return false;
    if (!*path) return WritePrivateProfileStringW(section, key, NULL, ini) != FALSE;

    /* Win32 may store profile strings in the active code page. */
    wchar_t value[ENCODED_CAPACITY] = L"utf8:";
    DWORD size = ARRAYSIZE(value) - PREFIX_LENGTH;
    return SUCCEEDED(UrlEscapeW(path, value + PREFIX_LENGTH, &size,
                               URL_ESCAPE_SEGMENT_ONLY | URL_ESCAPE_PERCENT | URL_ESCAPE_AS_UTF8)) &&
           WritePrivateProfileStringW(section, key, value, ini) != FALSE;
}
