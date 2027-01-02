#include "fix_list.h"
#include "../launcher/launcher_ui.h"
#include <wchar.h>

/* A section heading has no description. Keep the full text in the list box
   so assistive technology can read both columns. */
static const wchar_t *const fixes[] = {
    L"战斗与绝学",
    L"战斗头像\t执行防御等立即生效的指令后，头像会正常回弹。",
    L"绝学列表\t地图和战斗中，选中条两端的图案同步向内、向外移动。",
    L"战后绝学\t战后清除临时绝学时，不再漏掉「冥杀狱阵」。",
    L"战斗道具\t只从所选分类扣除一份道具，不再误扣前一格物品或其他分类的同名道具。",
    L"范围攻击\t敌方释放范围绝学或咒法时，重新检查范围内的存活队员，包括复活的队员。",
    L"长枪普攻\t攻击后排时先计算前排掩护减伤，再按目标剩余气血限制伤害。",
    L"雷引之术\t命中但未破防时显示「0」，未命中时仍显示「避」。",

    L"角色与状态",
    L"状态刷新\t限时状态生效或失效时刷新「诸态」图标，角色待命时也会清除到期的战场特效。",
    L"诸态面板\t查看千年前的冰璃时，显示冰璃本人的姓名和头像。",
    L"角色抗性\t退出菜单后，雷、光、暗等六项抗性不再错位写入其他属性。",
    L"五内加点\t确认加点时按实际数值保存八项抗性，避免预览时的正负号影响结果。",
    L"移形化法\t在地图上施法成功后按咒法表扣除法力，法力不足时无法施放。",

    L"存读档与交易",
    L"列表选择\t点击两行交界处只命中下行。连续点击不同存档时，只切换选择。",
    L"剧情交物\t按剧情要求的数量扣除物品，不再从多个分类重复扣除同名物品。",
    L"多层地图\t反复打开菜单后存档仍保留正确地名，读取新存档时恢复保存的楼层。",
    L"角色读档\t读档时完整恢复千年前冰璃的角色记录，不再漏读。",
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
    RECT window, list_rect, rect;
    GetWindowRect(dialog, &window);
    GetClientRect(list, &rect);
    int item_height = rect.bottom / (int)ARRAYSIZE(fixes);
    if (item_height > 0) SendMessageW(list, LB_SETITEMHEIGHT, 0, item_height);
    MONITORINFO monitor = {sizeof(monitor)};
    if (!GetMonitorInfoW(MonitorFromWindow(dialog, MONITOR_DEFAULTTONEAREST), &monitor)) return;
    int height = monitor.rcWork.bottom - monitor.rcWork.top;
    int excess = window.bottom - window.top - height;
    if (excess <= 0) return;

    GetWindowRect(list, &list_rect);
    int list_height = list_rect.bottom - list_rect.top - excess;
    if (item_height > 0 && list_height < item_height) list_height = item_height;
    SetWindowPos(dialog, NULL, window.left, monitor.rcWork.top, window.right - window.left, height,
                 SWP_NOACTIVATE | SWP_NOZORDER);
    SetWindowPos(list, NULL, 0, 0, list_rect.right - list_rect.left, list_height,
                 SWP_NOMOVE | SWP_NOZORDER);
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
