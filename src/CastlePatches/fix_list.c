#include "fix_list.h"
#include "../launcher/launcher_ui.h"
#include <wchar.h>

/* A section heading has no description. Keep the full text in the list box
   so assistive technology can read both columns. */
static const wchar_t *const fixes[] = {
    L"战斗与绝学",
    L"战后绝学\t战斗结束后，「冥杀狱阵」不再留在我方角色的绝学列表中。",
    L"战斗道具\t只消耗所选道具，不再误扣相邻物品或其他分类中的同名道具。",
    L"范围绝学\t敌方聚气期间复活的队员，若仍在攻击范围内，也参与命中判定。",
    L"长枪攻击\t攻击后排时先计算前排掩护减伤，再按剩余气血限制伤害。",
    L"雷引之术\t命中但未破防时显示「0」，真正闪避时才显示「避」。",

    L"角色与状态",
    L"虚影残留\t「无方变幻」或时幻沙到期时，「诸态」图标和半透明虚影同步消失。",
    L"诸态面板\t查看千年前的冰璃时，显示冰璃本人的姓名和头像。",
    L"角色抗性\t退出菜单后，雷、光、暗等六项抗性不再错位写入其他属性。",
    L"移形化法\t施法成功后扣除 10 点法力，法力不足时无法施放。",

    L"存读档与交易",
    L"多层地图\t磐沙堡楼梯存档的地名不再变成「新圖004」，读档时恢复原楼层。",
    L"角色读档\t读档时恢复千年前冰璃的等级、装备和已学绝学。",
    L"客栈读档\t从客栈读档时保留存档中的气血和法力，不再自动回满。",
    L"商店购买\t确认购买时复核总价和数量，余额不足或数量超限时无法成交。",
};

static const COLORREF background = RGB(24, 31, 37), row = RGB(35, 44, 51),
    text = RGB(236, 231, 211), heading = RGB(238, 195, 118), accent = RGB(128, 199, 169);

static void DrawFix(const DRAWITEMSTRUCT *item) {
    if (item->itemID >= ARRAYSIZE(fixes)) return;
    const wchar_t *title = fixes[item->itemID];
    const wchar_t *description = wcschr(title, L'\t');
    HDC dc = item->hDC;
    int saved = SaveDC(dc);
    RECT line = item->rcItem;
    int padding = (line.bottom - line.top) / 3;
    SetDCBrushColor(dc, description ? row : background);
    FillRect(dc, &line, (HBRUSH)GetStockObject(DC_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    line.left += padding;
    line.right -= padding;
    UINT flags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;
    SetTextColor(dc, description ? accent : heading);
    DrawTextW(dc, title, description ? (int)(description - title) : -1, &line, flags);
    if (description) {
        line.left += 9 * padding;
        SetTextColor(dc, text);
        DrawTextW(dc, description + 1, -1, &line, flags);
    }
    RestoreDC(dc, saved);
}

/* Keep the footer reachable on a short work area. The list scrolls at the
   original font and line height when it cannot fit all rows at once. */
static void FitFixList(HWND dialog, HWND list) {
    RECT window, rect;
    GetWindowRect(dialog, &window);
    GetClientRect(list, &rect);
    SendMessageW(list, LB_SETITEMHEIGHT, 0, rect.bottom / (int)ARRAYSIZE(fixes));
    MONITORINFO monitor = {sizeof(monitor)};
    if (!GetMonitorInfoW(MonitorFromWindow(dialog, MONITOR_DEFAULTTONEAREST), &monitor)) return;
    int height = monitor.rcWork.bottom - monitor.rcWork.top;
    int excess = window.bottom - window.top - height;
    if (excess <= 0) return;

    SetWindowPos(dialog, NULL, window.left, monitor.rcWork.top, window.right - window.left, height,
                 SWP_NOACTIVATE | SWP_NOZORDER);
    SetWindowPos(list, NULL, 0, 0, rect.right, rect.bottom - excess, SWP_NOMOVE | SWP_NOZORDER);
    const int footer[] = {IDC_FIX_NOTE, IDOK};
    for (size_t i = 0; i < ARRAYSIZE(footer); ++i) {
        HWND control = GetDlgItem(dialog, footer[i]);
        GetWindowRect(control, &rect);
        MapWindowPoints(NULL, dialog, (POINT *)&rect, 2);
        SetWindowPos(control, NULL, rect.left, rect.top - excess, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    }
}

static INT_PTR CALLBACK FixListProc(HWND dialog, UINT message, WPARAM wp, LPARAM lp) {
    switch (message) {
    case WM_INITDIALOG: {
        HWND list = GetDlgItem(dialog, IDC_FIX_ITEMS);
        FitFixList(dialog, list);
        for (size_t i = 0; i < ARRAYSIZE(fixes); ++i)
            SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)fixes[i]);
        return TRUE;
    }
    case WM_DRAWITEM:
        if (wp != IDC_FIX_ITEMS) return FALSE;
        DrawFix((const DRAWITEMSTRUCT *)lp);
        return TRUE;
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp, accent);
        SetBkColor((HDC)wp, background);
        SetDCBrushColor((HDC)wp, background);
        return (INT_PTR)GetStockObject(DC_BRUSH);
    case WM_COMMAND:
        if (LOWORD(wp) != IDOK && LOWORD(wp) != IDCANCEL) return FALSE;
        EndDialog(dialog, LOWORD(wp));
        return TRUE;
    }
    return FALSE;
}

void ShowFixList(HWND owner) {
    if (DialogBoxW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDD_FIX_LIST), owner, FixListProc) == -1)
        LauncherShowError(owner, L"打开修复清单");
}
