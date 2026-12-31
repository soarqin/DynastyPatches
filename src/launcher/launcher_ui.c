#include "launcher_ui.h"
#include "launcher_resources.h"
#include "../ini_path.h"

#include <commctrl.h>
#include <commdlg.h>
#include <stdio.h>
#include <wchar.h>

enum {
    TITLE = 10, GAME, VERSION, PAGE_TITLE, HINT, STATUS, KEYS, SELECT_GAME,
    NAV = 100, ROW = 200, LESS = 300, MORE = 400, ACTION = 500
};
enum { START, SAVE, RESET, EXIT_APP, ACTION_COUNT };
enum { MARGIN = 20, NAV_WIDTH = 150, DIVIDER_X = 185, CONTENT_X = 202, ROW_TOP = 125 };
enum { DETAILS_WIDTH = 104, SWITCH_WIDTH = 96 };
enum { KEYS_MIN_HEIGHT = 528, FOOTER_HEIGHT = 137, COMPACT_FOOTER_HEIGHT = 103 };
static const wchar_t *const actions[] = {L"启动游戏", L"仅保存", L"恢复默认", L"退出"};

static const COLORREF canvas = RGB(24, 31, 37), panel = RGB(35, 44, 51),
    rule = RGB(74, 88, 92), highlight = RGB(49, 66, 70), ink = RGB(236, 231, 211),
    muted = RGB(174, 187, 180), gold = RGB(238, 195, 118), mint = RGB(128, 199, 169),
    disabled = RGB(140, 151, 148);

static struct {
    const LauncherSpec *spec;
    HWND window, path_tip;
    wchar_t ini[MAX_PATH];
    wchar_t game_path[MAX_PATH];
    wchar_t shader_path[MAX_PATH];
    int page, dpi;
    HFONT body, small, heading, title;
} ui;

static HWND Child(int id) {
    return GetDlgItem(ui.window, id);
}

static int Px(int logical) {
    return MulDiv(logical, ui.dpi, 96);
}

static uint32_t SavedValue(const LauncherOption *option) {
    const LauncherRange *range = option->range;
    uint32_t value = LauncherIniValue(range, option->default_value);
    if (ui.ini[0])
        value = GetPrivateProfileIntW(option->section, option->key, (INT)value, ui.ini);
    if (!range) return value != 0;
    if (range->ini_values) {
        for (uint32_t i = range->first; i <= range->last; ++i)
            if (LauncherIniValue(range, i) == value) return i;
        return option->default_value;
    }
    if (value >= range->first && value <= range->last) return value;
    /* Legacy multiplier edits clamp; an unknown choice falls back to its default. */
    if (range->labels) return option->default_value;
    return (int32_t)value < (int32_t)range->first ? range->first : range->last;
}

static void LoadOptions(void) {
    for (int i = 0; i < ui.spec->option_count; ++i) {
        LauncherOption *option = &ui.spec->options[i];
        if (!option->shader_picker) option->value = SavedValue(option);
    }
}

void LauncherSetStatus(const wchar_t *message) {
    SetWindowTextW(Child(STATUS), message);
}

static bool SaveOptions(void) {
    for (int i = 0; i < ui.spec->option_count; ++i) {
        const LauncherOption *option = &ui.spec->options[i];
        bool saved = false;
        if (ui.ini[0]) {
            if (option->shader_picker) {
                saved = WriteEncodedIniPath(ui.ini, L"Display", L"Shader", ui.shader_path);
            } else {
                wchar_t number[16];
                swprintf_s(number, ARRAYSIZE(number), L"%u", LauncherIniValue(option->range, option->value));
                saved = WritePrivateProfileStringW(option->section, option->key, number, ui.ini) != FALSE;
            }
        }
        if (!saved) {
            LauncherSetStatus(L"无法保存设置，请检查启动器所在目录的写入权限。");
            return false;
        }
    }
    LauncherSetStatus(L"设置已保存。");
    return true;
}

static bool SaveForLaunch(void) {
    if (SaveOptions()) return true;

    /* A read-only directory is fine if the DLL will see the selected values. */
    for (int i = 0; i < ui.spec->option_count; ++i) {
        const LauncherOption *option = &ui.spec->options[i];
        if (option->runtime_ini && LauncherOptionEnabled(option) && option->value != SavedValue(option)) return false;
    }
    wchar_t saved_shader[MAX_PATH];
    ReadIniPath(ui.ini, L"Display", L"Shader", saved_shader);
    return wcscmp(ui.shader_path, saved_shader) == 0;
}

static bool ResolveGamePath(const wchar_t *name, wchar_t path[MAX_PATH]) {
    DWORD length = GetFullPathNameW(name, MAX_PATH, path, NULL);
    return length > 0 && length < MAX_PATH && LauncherFileExists(path);
}

static void FindGamePath(void) {
    wchar_t saved[MAX_PATH];
    if (ReadIniPath(ui.ini, L"Game", L"Path", saved) && ResolveGamePath(saved, ui.game_path)) return;
    for (const wchar_t *const *name = ui.spec->game_candidates; *name; ++name)
        if (ResolveGamePath(*name, ui.game_path)) return;
    ui.game_path[0] = L'\0';
}

static const wchar_t *GamePathAction(void) {
    return *ui.game_path ? L"重新选择…" : L"选择游戏…";
}

static void UpdateGamePathLabel(void) {
    wchar_t label[MAX_PATH + 32];
    swprintf_s(label, ARRAYSIZE(label), L"游戏路径　%ls　%ls",
               *ui.game_path ? ui.game_path : L"未选择", GamePathAction());
    SetWindowTextW(Child(SELECT_GAME), label);
    InvalidateRect(Child(SELECT_GAME), NULL, FALSE);

    /* The full path remains available when DT_PATH_ELLIPSIS shortens the row. */
    if (!ui.path_tip) return;
    TOOLINFOW tool = {sizeof(tool)};
    tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    tool.hwnd = ui.window;
    tool.uId = (UINT_PTR)Child(SELECT_GAME);
    tool.lpszText = ui.game_path;
    UINT message = SendMessageW(ui.path_tip, TTM_GETTOOLCOUNT, 0, 0) ? TTM_UPDATETIPTEXTW : TTM_ADDTOOLW;
    SendMessageW(ui.path_tip, message, 0, (LPARAM)&tool);
}

static bool SaveGamePath(const wchar_t *path) {
    if (!*ui.ini) return false;
    /* Keep ordinary [Game] Path values readable by earlier launchers. */
    BOOL lossy = FALSE;
    if (GetACP() == CP_UTF8 ||
        (WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, path, -1, NULL, 0, NULL, &lossy) && !lossy))
        return WritePrivateProfileStringW(L"Game", L"Path", path, ui.ini) != FALSE;
    return WriteEncodedIniPath(ui.ini, L"Game", L"Path", path);
}

static bool ChooseGamePath(void) {
    /* The file picker may change its buffer even on cancellation. */
    wchar_t selected[MAX_PATH] = L"";
    if (LauncherFileExists(ui.game_path)) wcscpy_s(selected, ARRAYSIZE(selected), ui.game_path);
    OPENFILENAMEW dialog = {sizeof(dialog)};
    dialog.hwndOwner = ui.window;
    dialog.lpstrTitle = L"选择游戏启动程序";
    dialog.lpstrFilter = ui.spec->game_filter;
    dialog.lpstrFile = selected;
    dialog.nMaxFile = ARRAYSIZE(selected);
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&dialog)) {
        if (CommDlgExtendedError()) LauncherSetStatus(L"无法打开游戏文件选择窗口。");
        return false;
    }
    wchar_t path[MAX_PATH];
    if (!ResolveGamePath(selected, path)) {
        LauncherSetStatus(L"找不到所选游戏程序，请重新选择。");
        return false;
    }
    wcscpy_s(ui.game_path, ARRAYSIZE(ui.game_path), path);
    UpdateGamePathLabel();
    if (SaveGamePath(path))
        LauncherSetStatus(L"游戏路径已保存。");
    else
        LauncherSetStatus(L"无法保存游戏路径，本次仍可使用所选程序。");
    return true;
}

static void LaunchGame(void) {
    if (!LauncherFileExists(ui.game_path)) {
        FindGamePath();
        UpdateGamePathLabel();
        if (!*ui.game_path && !ChooseGamePath()) return;
    }
    if (SaveForLaunch()) ui.spec->launch(ui.window, ui.game_path);
}

enum { VALUE_CAPACITY = 32 };

static const wchar_t *ValueText(const LauncherRange *range, uint32_t value, wchar_t text[VALUE_CAPACITY]) {
    if (range->labels) return range->labels[value - range->first];
    if (range->format_label) range->format_label(LauncherIniValue(range, value), text, VALUE_CAPACITY);
    else swprintf_s(text, VALUE_CAPACITY, L"%u 倍", value);
    return text;
}

static const wchar_t *ShaderName(const wchar_t *path) {
    if (!*path) return L"选择文件…";
    const wchar_t *back = wcsrchr(path, L'\\'), *forward = wcsrchr(path, L'/');
    const wchar_t *slash = back && forward ? (back > forward ? back : forward) : (back ? back : forward);
    return slash ? slash + 1 : path;
}

static void RefreshOptions(void) {
    for (int i = 0; i < ui.spec->option_count; ++i) {
        LauncherOption *option = &ui.spec->options[i];
        bool enabled = LauncherOptionEnabled(option);
        if (!enabled && option->clear_when_disabled) option->value = option->default_value;
        HWND row = Child(ROW + i);
        EnableWindow(row, enabled);
        if (option->shader_picker) {
            option->value = *ui.shader_path != L'\0';
            wchar_t name[MAX_PATH + 32];
            swprintf_s(name, ARRAYSIZE(name), L"%ls　%ls", option->label, ShaderName(ui.shader_path));
            SetWindowTextW(row, name);
            EnableWindow(Child(MORE + i), enabled && option->value);
        } else if (option->range) {
            wchar_t name[128], number[VALUE_CAPACITY];
            swprintf_s(name, ARRAYSIZE(name), L"%ls　%ls", option->label,
                       ValueText(option->range, option->value, number));
            SetWindowTextW(row, name);
            EnableWindow(Child(LESS + i), enabled && option->value > option->range->first);
            EnableWindow(Child(MORE + i), enabled && option->value < option->range->last);
        } else {
            SendMessageW(row, BM_SETCHECK, option->value ? BST_CHECKED : BST_UNCHECKED, 0);
        }
        InvalidateRect(row, NULL, FALSE);
    }
}

static void SetValue(int index, uint32_t value) {
    LauncherOption *option = &ui.spec->options[index];
    if (!LauncherOptionEnabled(option) || option->value == value) return;
    option->value = value;
    RefreshOptions();
    LauncherSetStatus(L"设置已更改，尚未保存。");
}

static void StepValue(int index, int step) {
    const LauncherOption *option = &ui.spec->options[index];
    if (option->shader_picker) return;
    const LauncherRange *range = option->range;
    if (!range) SetValue(index, step > 0);
    else if (step < 0 && option->value > range->first) SetValue(index, option->value - 1);
    else if (step > 0 && option->value < range->last) SetValue(index, option->value + 1);
}

static void ChooseValue(int index) {
    const LauncherOption *option = &ui.spec->options[index];
    const LauncherRange *range = option->range;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    for (uint32_t value = range->first; value <= range->last; ++value) {
        wchar_t number[VALUE_CAPACITY];
        AppendMenuW(menu, MF_STRING, value - range->first + 1, ValueText(range, value, number));
    }
    CheckMenuRadioItem(menu, 1, range->last - range->first + 1,
                       option->value - range->first + 1, MF_BYCOMMAND);
    RECT rect;
    GetWindowRect(Child(ROW + index), &rect);
    int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTALIGN,
                                rect.right, rect.bottom, 0, ui.window, NULL);
    DestroyMenu(menu);
    if (choice) SetValue(index, range->first + (uint32_t)choice - 1);
}

static void SetShader(const wchar_t *path) {
    if (wcscmp(ui.shader_path, path) == 0) return;
    wcscpy_s(ui.shader_path, ARRAYSIZE(ui.shader_path), path);
    RefreshOptions();
    LauncherSetStatus(L"设置已更改，尚未保存。");
}

static void ChooseShader(void) {
    wchar_t path[MAX_PATH];
    wcscpy_s(path, ARRAYSIZE(path), ui.shader_path);
    OPENFILENAMEW dialog = {sizeof(dialog)};
    dialog.hwndOwner = ui.window;
    dialog.lpstrTitle = L"选择 GLSL 着色器";
    dialog.lpstrFilter = L"GLSL 着色器 (*.glsl)\0*.glsl\0\0";
    dialog.lpstrFile = path;
    dialog.nMaxFile = ARRAYSIZE(path);
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&dialog)) {
        if (CommDlgExtendedError()) LauncherSetStatus(L"无法打开着色器文件选择窗口。");
        return;
    }
    SetShader(path);
}

static bool Add(int id, const wchar_t *class_name, const wchar_t *text, DWORD style) {
    return CreateWindowExW(0, class_name, text, WS_CHILD | WS_VISIBLE | style,
                           0, 0, 0, 0, ui.window, (HMENU)(INT_PTR)id,
                           GetModuleHandleW(NULL), NULL) != NULL;
}

static bool CreateControls(void) {
    if (!Add(TITLE, L"STATIC", L"启动设置", SS_CENTERIMAGE) ||
        !Add(GAME, L"STATIC", ui.spec->game, SS_CENTERIMAGE) ||
        !Add(VERSION, L"STATIC", ui.spec->version_label, SS_RIGHT | SS_CENTERIMAGE) ||
        !Add(PAGE_TITLE, L"STATIC", L"", SS_CENTERIMAGE) ||
        !Add(HINT, L"STATIC", L"", SS_LEFT | SS_NOPREFIX) ||
        !Add(STATUS, L"STATIC", L"等待启动。", SS_LEFT | SS_NOPREFIX) ||
        !Add(KEYS, L"STATIC", L"Tab 切换控件     ↑ ↓ 选择     ← → 调整     Enter 确定     PgUp / PgDn 翻页", SS_CENTERIMAGE))
        return false;
    for (int i = 0; i < ui.spec->page_count; ++i)
        if (!Add(NAV + i, L"BUTTON", ui.spec->pages[i].name, BS_PUSHBUTTON | WS_TABSTOP))
            return false;
    for (int i = 0; i < ui.spec->option_count; ++i) {
        const LauncherOption *option = &ui.spec->options[i];
        DWORD type = option->range || option->shader_picker ? BS_PUSHBUTTON : BS_AUTOCHECKBOX;
        if (option->show_details) {
            /* Keep the details button above the full-width checkbox in the sibling Z order. */
            if (!Add(MORE + i, L"BUTTON", option->details_label, BS_PUSHBUTTON | WS_TABSTOP)) return false;
            type |= WS_CLIPSIBLINGS;
        }
        if (!Add(ROW + i, L"BUTTON", option->label, type | WS_TABSTOP)) return false;
        if (option->shader_picker) {
            if (!Add(MORE + i, L"BUTTON", L"清除着色器", BS_PUSHBUTTON | WS_TABSTOP)) return false;
        } else if (option->range) {
            wchar_t name[96];
            swprintf_s(name, ARRAYSIZE(name), L"上一个%ls", option->label);
            if (!Add(LESS + i, L"BUTTON", name, BS_PUSHBUTTON)) return false;
            swprintf_s(name, ARRAYSIZE(name), L"下一个%ls", option->label);
            if (!Add(MORE + i, L"BUTTON", name, BS_PUSHBUTTON)) return false;
        }
    }
    if (!Add(SELECT_GAME, L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP)) return false;
    ui.path_tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
                                  WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                                  0, 0, 0, 0, ui.window, NULL, GetModuleHandleW(NULL), NULL);
    UpdateGamePathLabel();
    for (int i = 0; i < ACTION_COUNT; ++i)
        if (!Add(ACTION + i, L"BUTTON", actions[i], BS_PUSHBUTTON | WS_TABSTOP)) return false;
    return true;
}

static HFONT MakeFont(int size, int weight) {
    return CreateFontW(-Px(size), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH, L"Microsoft YaHei UI");
}

static void FreeFonts(void) {
    DeleteObject(ui.body);
    DeleteObject(ui.small);
    DeleteObject(ui.heading);
    DeleteObject(ui.title);
}

static void SetFonts(void) {
    ui.body = MakeFont(16, FW_NORMAL);
    ui.small = MakeFont(14, FW_NORMAL);
    ui.heading = MakeFont(17, FW_SEMIBOLD);
    ui.title = MakeFont(30, FW_SEMIBOLD);
    for (HWND child = GetWindow(ui.window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        int id = GetDlgCtrlID(child);
        HFONT font = ui.body;
        if (id == TITLE) font = ui.title;
        else if (id == PAGE_TITLE) font = ui.heading;
        else if (id == KEYS || id == VERSION || id == HINT || id == STATUS) font = ui.small;
        SendMessageW(child, WM_SETFONT, (WPARAM)font, FALSE);
    }
}

static void Place(int id, int x, int y, int w, int h) {
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE;
    /* Wrapped text must reflow without retaining lines drawn at the old width. */
    if (id == HINT || id == STATUS) flags |= SWP_NOCOPYBITS;
    SetWindowPos(Child(id), NULL, Px(x), Px(y), Px(x + w) - Px(x), Px(y + h) - Px(y), flags);
}

static void Layout(void) {
    RECT client;
    GetClientRect(ui.window, &client);
    int width = MulDiv(client.right, 96, ui.dpi);
    int height = MulDiv(client.bottom, 96, ui.dpi);
    bool show_keys = height >= KEYS_MIN_HEIGHT;
    int right = width - MARGIN, footer = height - (show_keys ? FOOTER_HEIGHT : COMPACT_FOOTER_HEIGHT);
    int rows = 0;
    for (int i = 0; i < ui.spec->option_count; ++i)
        if (ui.spec->options[i].page == ui.page) ++rows;
    /* Keep dense pages readable at the minimum window height. */
    bool side_hint = rows > 8;
    int row_step = (footer - (side_hint ? 40 : 84) - ROW_TOP) / (rows > 6 ? rows : 6);
    if (row_step > 40) row_step = 40;
    int row_height = row_step - (row_step < 26 ? 2 : 4);
    Place(TITLE, MARGIN, 14, 145, 42);
    Place(GAME, 174, 20, right - 174 - 200, 36);
    Place(VERSION, right - 200, 20, 200, 36);
    for (int i = 0; i < ui.spec->page_count; ++i)
        Place(NAV + i, MARGIN, 88 + i * 43, NAV_WIDTH, 36);
    Place(PAGE_TITLE, CONTENT_X + 4, 85, right - CONTENT_X - 4, 32);
    int y = ROW_TOP;
    for (int i = 0; i < ui.spec->option_count; ++i) {
        const LauncherOption *option = &ui.spec->options[i];
        bool visible = option->page == ui.page;
        int end = right - (option->range ? 72 : option->shader_picker ? 64 : 0);
        if (visible) {
            Place(ROW + i, CONTENT_X, y, end - CONTENT_X, row_height);
            if (option->show_details) {
                Place(MORE + i, right - SWITCH_WIDTH - DETAILS_WIDTH, y, DETAILS_WIDTH, row_height);
            } else if (option->shader_picker) {
                Place(MORE + i, end + 1, y, 63, row_height);
            } else if (option->range) {
                Place(LESS + i, end + 1, y, 35, row_height);
                Place(MORE + i, end + 37, y, 35, row_height);
            }
            y += row_step;
        }
        ShowWindow(Child(ROW + i), visible ? SW_SHOWNA : SW_HIDE);
        if (option->range) ShowWindow(Child(LESS + i), visible ? SW_SHOWNA : SW_HIDE);
        if (option->range || option->shader_picker || option->show_details) {
            ShowWindow(Child(MORE + i), visible ? SW_SHOWNA : SW_HIDE);
        }
    }
    if (side_hint) {
        int top = 104 + ui.spec->page_count * 43;
        Place(HINT, MARGIN + 14, top, NAV_WIDTH - 14, footer - top);
    } else {
        Place(HINT, CONTENT_X + 4, y + 7, right - CONTENT_X - 4, 37);
    }
    Place(STATUS, CONTENT_X + 4, footer - 37, right - CONTENT_X - 4, 36);
    Place(SELECT_GAME, MARGIN, footer + 9, right - MARGIN, 36);
    if (ui.path_tip) SendMessageW(ui.path_tip, TTM_SETMAXTIPWIDTH, 0, Px(right - MARGIN));
    Place(KEYS, MARGIN + 2, footer + 48, right - MARGIN - 2, 30);
    ShowWindow(Child(KEYS), show_keys ? SW_SHOWNA : SW_HIDE);
    for (int i = 0; i < ACTION_COUNT; ++i) {
        int span = right - MARGIN + 8;
        int x = MARGIN + i * span / ACTION_COUNT;
        int end = MARGIN + (i + 1) * span / ACTION_COUNT - 8;
        Place(ACTION + i, x, height - 51, end - x, 36);
    }
    InvalidateRect(ui.window, NULL, FALSE);
}

static void OpenPage(int page) {
    ui.page = page;
    SetWindowTextW(Child(PAGE_TITLE), ui.spec->pages[page].name);
    SetWindowTextW(Child(HINT), ui.spec->pages[page].hint);
    Layout();
    for (int i = 0; i < ui.spec->page_count; ++i) InvalidateRect(Child(NAV + i), NULL, FALSE);
}

static void Fill(HDC dc, RECT rect, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, (HBRUSH)GetStockObject(DC_BRUSH));
}

static void Text(HDC dc, RECT rect, COLORREF color, UINT align, const wchar_t *text) {
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &rect, align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static void DrawButton(const NMCUSTOMDRAW *draw) {
    HDC dc = draw->hdc;
    HWND button = draw->hdr.hwndFrom;
    int id = GetDlgCtrlID(button);
    RECT box;
    GetClientRect(button, &box);
    bool focus = GetFocus() == button;
    bool hot = (draw->uItemState & (CDIS_HOT | CDIS_SELECTED)) != 0;
    bool enabled = IsWindowEnabled(button) != FALSE;
    bool active_page = id == NAV + ui.page;
    COLORREF bg = panel, fg = ink;
    if (id >= NAV && id < ROW) { bg = canvas; fg = muted; }
    if (active_page || (enabled && (hot || focus))) { bg = highlight; fg = ink; }
    if (id == ACTION + START) { bg = mint; fg = canvas; }
    if (!enabled) fg = disabled;
    int saved = SaveDC(dc);
    Fill(dc, box, bg);
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, box.bottom < Px(22) ? ui.small : ui.body);
    RECT label = box;
    label.left += Px(14);
    label.right -= Px(12);
    if (id == SELECT_GAME) {
        RECT action = {box.right - Px(110), 0, box.right, box.bottom};
        Text(dc, action, gold, DT_CENTER, GamePathAction());
        Fill(dc, (RECT){action.left, 0, action.left + Px(1), box.bottom}, canvas);
        label.right = action.left - Px(12);
        Text(dc, label, muted, DT_LEFT, L"游戏路径");
        label.left += Px(82);
        SelectObject(dc, ui.small);
        SetTextColor(dc, *ui.game_path ? ink : muted);
        DrawTextW(dc, *ui.game_path ? ui.game_path : L"未选择游戏程序", -1, &label,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS | DT_NOPREFIX);
    } else if (id >= ACTION) {
        Text(dc, label, fg, DT_LEFT, actions[id - ACTION]);
    } else if (id >= LESS) {
        const wchar_t *text = L"−";
        if (id >= MORE) {
            const LauncherOption *option = &ui.spec->options[id - MORE];
            text = option->show_details ? option->details_label : option->shader_picker ? L"清除" : L"+";
            if (option->show_details) {
                Fill(dc, (RECT){0, 0, Px(1), box.bottom}, canvas);
                Fill(dc, (RECT){box.right - Px(1), 0, box.right, box.bottom}, canvas);
            }
        }
        Text(dc, box, enabled ? gold : disabled, DT_CENTER, text);
    } else if (id >= ROW) {
        const LauncherOption *option = &ui.spec->options[id - ROW];
        RECT value = label;
        wchar_t number[VALUE_CAPACITY];
        const wchar_t *text;
        if (option->shader_picker) {
            text = ShaderName(ui.shader_path);
        } else if (option->range) {
            text = ValueText(option->range, option->value, number);
        } else {
            text = option->value ? L"开启" : L"关闭";
            int x = label.right - Px(28), y = (box.bottom - Px(14)) / 2;
            COLORREF track = enabled && option->value ? mint : rule;
            Fill(dc, (RECT){x, y, label.right, y + Px(14)}, track);
            x += Px(option->value ? 17 : 3);
            Fill(dc, (RECT){x, y + Px(3), x + Px(8), y + Px(11)}, option->value && enabled ? canvas : muted);
            value.right -= Px(38);
        }
        SIZE size;
        GetTextExtentPoint32W(dc, text, lstrlenW(text), &size);
        if (option->shader_picker && size.cx > (value.right - value.left) / 2)
            size.cx = (value.right - value.left) / 2;
        value.left = value.right - size.cx;
        label.right = option->show_details ? box.right - Px(SWITCH_WIDTH + DETAILS_WIDTH + 8) : value.left - Px(8);
        Text(dc, value, !enabled ? disabled : option->value && !option->range ? mint : muted, DT_RIGHT, text);
        Text(dc, label, focus ? gold : fg, DT_LEFT, option->label);
    } else {
        Text(dc, label, fg, DT_LEFT, ui.spec->pages[id - NAV].name);
    }
    if (focus || active_page) {
        RECT stripe = box;
        if (id >= ACTION) stripe.top = stripe.bottom - Px(3);
        else stripe.right = Px(3);
        Fill(dc, stripe, focus ? gold : mint);
    }
    RestoreDC(dc, saved);
}

static void ButtonClicked(int id) {
    if (id == SELECT_GAME) {
        ChooseGamePath();
    } else if (id >= ACTION && id < ACTION + ACTION_COUNT) {
        switch (id - ACTION) {
        case START: LaunchGame(); break;
        case SAVE: SaveOptions(); break;
        case RESET:
            for (int i = 0; i < ui.spec->option_count; ++i)
                ui.spec->options[i].value = ui.spec->options[i].default_value;
            ui.shader_path[0] = L'\0';
            RefreshOptions();
            LauncherSetStatus(L"已恢复默认设置，选择「仅保存」或「启动游戏」后写入配置。");
            break;
        case EXIT_APP: DestroyWindow(ui.window); break;
        }
    } else if ((id >= LESS && id < LESS + ui.spec->option_count) ||
               (id >= MORE && id < MORE + ui.spec->option_count)) {
        int index = id >= MORE ? id - MORE : id - LESS;
        LauncherOption *option = &ui.spec->options[index];
        if (option->show_details) {
            option->show_details(ui.window);
            return;
        }
        SetFocus(Child(ROW + index));
        if (option->shader_picker) SetShader(L"");
        else StepValue(index, id >= MORE ? 1 : -1);
    } else if (id >= ROW && id < ROW + ui.spec->option_count) {
        int i = id - ROW;
        LauncherOption *option = &ui.spec->options[i];
        if (option->shader_picker) ChooseShader();
        else if (option->range) ChooseValue(i);
        else SetValue(i, SendMessageW(Child(id), BM_GETCHECK, 0, 0) == BST_CHECKED);
    } else if (id >= NAV && id < NAV + ui.spec->page_count) {
        OpenPage(id - NAV);
    }
}

static bool HandleKey(const MSG *msg) {
    if (msg->message != WM_KEYDOWN) return false;
    int key = (int)msg->wParam, id = GetDlgCtrlID(msg->hwnd);
    int step = key == VK_PRIOR || key == VK_UP || key == VK_LEFT ? -1 : 1;
    bool nav = id >= NAV && id < NAV + ui.spec->page_count;
    if (key == VK_PRIOR || key == VK_NEXT || (nav && (key == VK_UP || key == VK_DOWN))) {
        int count = ui.spec->page_count;
        int page = (ui.page + count + step) % count;
        SetFocus(Child(NAV + page));
        OpenPage(page);
    } else if (id >= ROW && id < ROW + ui.spec->option_count && (key == VK_LEFT || key == VK_RIGHT)) {
        StepValue(id - ROW, step);
    } else if (id >= ROW && id < ROW + ui.spec->option_count && (key == VK_UP || key == VK_DOWN)) {
        int count = ui.spec->option_count, i = id - ROW;
        for (int tries = 0; tries < count; ++tries) {
            i = (i + count + step) % count;
            if (ui.spec->options[i].page == ui.page && LauncherOptionEnabled(&ui.spec->options[i])) {
                SetFocus(Child(ROW + i));
                break;
            }
        }
    } else if (id >= ACTION && (key == VK_LEFT || key == VK_RIGHT)) {
        SetFocus(Child(ACTION + (id - ACTION + ACTION_COUNT + step) % ACTION_COUNT));
    } else if (key == VK_RETURN && (id >= NAV || id == SELECT_GAME)) {
        if (!(msg->lParam & (1L << 30))) SendMessageW(msg->hwnd, BM_CLICK, 0, 0);
    } else if (key == VK_ESCAPE) {
        DestroyWindow(ui.window);
    } else return false;
    return true;
}

static void SetWindowIcons(HWND window) {
    HINSTANCE instance = GetModuleHandleW(NULL);
    LPCWSTR name = MAKEINTRESOURCEW(IDI_LAUNCHER);
    HICON small = LoadImageW(instance, name, IMAGE_ICON, Px(16), Px(16), LR_SHARED);
    HICON large = LoadImageW(instance, name, IMAGE_ICON, Px(32), Px(32), LR_SHARED);
    SendMessageW(window, WM_SETICON, ICON_SMALL, (LPARAM)small);
    SendMessageW(window, WM_SETICON, ICON_BIG, (LPARAM)large);
}

static LRESULT CALLBACK WindowProc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        ui.window = window;
        SetWindowIcons(window);
        if (!CreateControls()) return -1;
        SetFonts();
        RefreshOptions();
        OpenPage(0);
        return 0;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED && Child(ACTION + START)) Layout();
        return 0;
    case WM_GETMINMAXINFO: {
        RECT rect = {0, 0, Px(640), Px(480)};
        AdjustWindowRectEx(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0);
        ((MINMAXINFO *)lp)->ptMinTrackSize = (POINT){rect.right - rect.left, rect.bottom - rect.top};
        return 0;
    }
    case WM_DPICHANGED: {
        ui.dpi = HIWORD(wp);
        SetWindowIcons(window);
        FreeFonts();
        SetFonts();
        const RECT *r = (const RECT *)lp;
        SetWindowPos(window, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        Layout();
        RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(window, &ps);
        RECT r;
        GetClientRect(window, &r);
        Fill(dc, r, canvas);
        int height = MulDiv(r.bottom, 96, ui.dpi);
        int foot = Px(height - (height >= KEYS_MIN_HEIGHT ? FOOTER_HEIGHT : COMPACT_FOOTER_HEIGHT));
        Fill(dc, (RECT){Px(MARGIN), Px(70), r.right - Px(MARGIN), Px(70) + 1}, rule);
        Fill(dc, (RECT){Px(MARGIN), foot, r.right - Px(MARGIN), foot + 1}, rule);
        Fill(dc, (RECT){Px(DIVIDER_X), Px(88), Px(DIVIDER_X) + 1, foot - Px(5)}, panel);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        int id = GetDlgCtrlID((HWND)lp);
        COLORREF fg = muted;
        if (id == TITLE || id == GAME) fg = ink;
        else if (id == PAGE_TITLE || id == STATUS) fg = gold;
        else if (id == HINT) fg = mint;
        SetTextColor(dc, fg);
        SetBkColor(dc, canvas);
        SetDCBrushColor(dc, canvas);
        return (LRESULT)GetStockObject(DC_BRUSH);
    }
    case WM_NOTIFY: {
        const NMCUSTOMDRAW *draw = (const NMCUSTOMDRAW *)lp;
        /* The tooltip also sends NM_CUSTOMDRAW, without a launcher button ID. */
        if (draw->hdr.hwndFrom == ui.path_tip) break;
        if (draw->hdr.code == NM_CUSTOMDRAW && draw->dwDrawStage == CDDS_PREPAINT) {
            DrawButton(draw);
            return CDRF_SKIPDEFAULT;
        }
        break;
    }
    case WM_COMMAND:
        if (lp && HIWORD(wp) == BN_CLICKED && IsWindowEnabled((HWND)lp)) ButtonClicked(LOWORD(wp));
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, msg, wp, lp);
}

bool LauncherFileExists(const wchar_t *path) {
    DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool LauncherFilePath(const wchar_t *name, wchar_t *path, size_t capacity) {
    DWORD length = GetModuleFileNameW(NULL, path, (DWORD)capacity);
    if (length == 0 || length >= capacity) return false;
    wchar_t *slash = wcsrchr(path, L'\\');
    if (slash == NULL) return false;
    slash[1] = L'\0';
    return wcscat_s(path, capacity, name) == 0;
}

bool LauncherCreateSuspendedProcess(const wchar_t *path, PROCESS_INFORMATION *info) {
    wchar_t directory[MAX_PATH];
    if (wcsncpy_s(directory, ARRAYSIZE(directory), path, _TRUNCATE) != 0) {
        SetLastError(ERROR_BAD_PATHNAME);
        return false;
    }
    wchar_t *slash = wcsrchr(directory, L'\\');
    if (slash == NULL) {
        SetLastError(ERROR_BAD_PATHNAME);
        return false;
    }
    *slash = L'\0';
    STARTUPINFOW startup = {sizeof(startup)};
    ZeroMemory(info, sizeof(*info));
    return CreateProcessW(path, NULL, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, directory,
                          &startup, info) != FALSE;
}

void LauncherShowError(HWND owner, const wchar_t *action) {
    DWORD error = GetLastError();
    wchar_t system_message[512] = L"";
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   NULL, error, 0, system_message, ARRAYSIZE(system_message), NULL);
    wchar_t message[768];
    _snwprintf_s(message, ARRAYSIZE(message), _TRUNCATE,
                 L"%ls失败（错误 %lu）：%ls", action, (unsigned long)error, system_message);
    MessageBoxW(owner, message, ui.spec ? ui.spec->title : L"补丁工具", MB_OK | MB_ICONERROR);
}

int LauncherRun(HINSTANCE instance, int show, const LauncherSpec *spec) {
    ui.spec = spec;
    if (!spec->config_name || !LauncherFilePath(spec->config_name, ui.ini, ARRAYSIZE(ui.ini)))
        ui.ini[0] = L'\0';
    FindGamePath();
    ReadIniPath(ui.ini, L"Display", L"Shader", ui.shader_path);
    LoadOptions();
    INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_STANDARD_CLASSES};
    if (!InitCommonControlsEx(&controls)) return 1;
    WNDCLASSW klass = {0};
    klass.hInstance = instance;
    klass.hCursor = LoadCursorW(NULL, IDC_ARROW);
    klass.lpszClassName = spec->window_class;
    klass.lpfnWndProc = WindowProc;
    if (!RegisterClassW(&klass)) return 1;

    HDC dc = GetDC(NULL);
    ui.dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(NULL, dc);
    if (ui.dpi <= 0) ui.dpi = 96;
    RECT work, rect = {0, 0, Px(800), Px(586)};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&rect, style, FALSE, 0);
    int width = rect.right - rect.left, height = rect.bottom - rect.top;
    if (width > work.right - work.left) width = work.right - work.left;
    if (height > work.bottom - work.top) height = work.bottom - work.top;
    HWND window = CreateWindowExW(0, spec->window_class, spec->title, style,
                                  work.left + (work.right - work.left - width) / 2,
                                  work.top + (work.bottom - work.top - height) / 2,
                                  width, height, NULL, NULL, instance, NULL);
    if (!window) { FreeFonts(); return 1; }
    ShowWindow(window, show);
    SetFocus(Child(NAV));
    UpdateWindow(window);
    MSG message;
    BOOL result;
    while ((result = GetMessageW(&message, NULL, 0, 0)) > 0) {
        if (HandleKey(&message) || IsDialogMessageW(window, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    FreeFonts();
    return result < 0 ? 1 : (int)message.wParam;
}
