#include "controls.h"
#include <dwmapi.h>
#include <uxtheme.h>

#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "comdlg32.lib")

// ---------------------------------------------------------------- 部品の色

static const COLORREF kFace        = RGB(0x3A, 0x3A, 0x3A);  // ボタンの面
static const COLORREF kFacePressed = RGB(0x24, 0x24, 0x24);
static const COLORREF kBorder      = RGB(0x6A, 0x6A, 0x6A);  // ボタン・入力欄の枠
static const COLORREF kAccent      = RGB(0x5A, 0x9B, 0xD8);  // 既定ボタンの枠
static const COLORREF kText        = RGB(0xE6, 0xE6, 0xE6);
static const COLORREF kTextOff     = RGB(0x7C, 0x7C, 0x7C);
static const COLORREF kMenuHot     = RGB(0x45, 0x45, 0x45);
static const COLORREF kEdgeLight   = RGB(0x5C, 0x5C, 0x5C);  // 立体枠の明るい側
static const COLORREF kEdgeDark    = RGB(0x3C, 0x3C, 0x3C);

static void Fill(HDC dc, const RECT& r, COLORREF color)
{
    COLORREF old = SetBkColor(dc, color);
    ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &r, nullptr, 0, nullptr);
    SetBkColor(dc, old);
}

static void Frame(HDC dc, const RECT& r, COLORREF tl, COLORREF br, UINT sides = BF_RECT)
{
    if (sides & BF_TOP)    Fill(dc, { r.left, r.top, r.right, r.top + 1 }, tl);
    if (sides & BF_LEFT)   Fill(dc, { r.left, r.top, r.left + 1, r.bottom }, tl);
    if (sides & BF_BOTTOM) Fill(dc, { r.left, r.bottom - 1, r.right, r.bottom }, br);
    if (sides & BF_RIGHT)  Fill(dc, { r.right - 1, r.top, r.right, r.bottom }, br);
}

static void Shrink(RECT& r, UINT sides)
{
    if (sides & BF_LEFT)   ++r.left;
    if (sides & BF_TOP)    ++r.top;
    if (sides & BF_RIGHT)  --r.right;
    if (sides & BF_BOTTOM) --r.bottom;
}

static void PaintArrow(HDC dc, const RECT& r, UINT direction, COLORREF color)
{
    int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    int n = min(r.right - r.left, r.bottom - r.top) / 4;
    n = max(2, min(n, 4));
    for (int i = 0; i < n; ++i) {
        int half = n - 1 - i;  // 根元ほど太い
        int d = i - n / 2;
        switch (direction) {
        case DFCS_SCROLLUP:    Fill(dc, { cx - half, cy - d, cx + half + 1, cy - d + 1 }, color); break;
        case DFCS_SCROLLLEFT:  Fill(dc, { cx - d, cy - half, cx - d + 1, cy + half + 1 }, color); break;
        case DFCS_SCROLLRIGHT: Fill(dc, { cx + d, cy - half, cx + d + 1, cy + half + 1 }, color); break;
        default:               Fill(dc, { cx - half, cy + d, cx + half + 1, cy + d + 1 }, color); break;
        }
    }
}

static void PaintPushFace(HDC dc, const RECT& r, bool pressed, COLORREF border)
{
    Fill(dc, r, pressed ? kFacePressed : kFace);
    Frame(dc, r, border, border);
}

// 四角または丸の印。checked: 0=なし 1=あり 2=中間
static void PaintMark(HDC dc, const RECT& r, bool radio, int checked, bool pressed, bool enabled)
{
    COLORREF ink  = enabled ? kText : kTextOff;
    COLORREF back = pressed ? kFace : HookGetSysColor(COLOR_WINDOW);
    HPEN     pen  = CreatePen(PS_SOLID, 1, enabled ? RGB(0x9A, 0x9A, 0x9A) : kBorder);
    HBRUSH   br   = CreateSolidBrush(back);
    HGDIOBJ  op = SelectObject(dc, pen), ob = SelectObject(dc, br);
    if (radio) Ellipse(dc, r.left, r.top, r.right, r.bottom);
    else       Rectangle(dc, r.left, r.top, r.right, r.bottom);

    int w = r.right - r.left;
    if (checked && (radio || checked == 2)) {
        int in = max(3, w * 4 / 13);
        HBRUSH dot = CreateSolidBrush(ink);
        SelectObject(dc, dot);
        SelectObject(dc, GetStockObject(NULL_PEN));
        if (radio) Ellipse(dc, r.left + in, r.top + in, r.right - in + 1, r.bottom - in + 1);
        else       Rectangle(dc, r.left + in, r.top + in, r.right - in + 1, r.bottom - in + 1);
        SelectObject(dc, br);
        DeleteObject(dot);
    } else if (checked) {
        // 13px 四方を基準にしたチェック (3px 幅の縦線をずらして描く)
        static const int top[7] = { 5, 6, 7, 6, 5, 4, 3 };
        int ox = r.left + (w - 7) / 2, oy = r.top + (r.bottom - r.top - 13) / 2;
        for (int i = 0; i < 7; ++i)
            Fill(dc, { ox + i, oy + top[i], ox + i + 1, oy + top[i] + 3 }, ink);
    }
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
    DeleteObject(br);
}

// ---------------------------------------------------------------- 描画関数の差し替え

static bool IsPrinter(HDC dc) { return GetDeviceCaps(dc, TECHNOLOGY) == DT_RASPRINTER; }
static bool InStandardDialog(HDC dc);

BOOL WINAPI HookDrawEdge(HDC dc, LPRECT rect, UINT edge, UINT flags)
{
    if (!rect || (flags & (BF_DIAGONAL | BF_MONO)) || IsPrinter(dc) || InStandardDialog(dc))
        return DrawEdge(dc, rect, edge, flags);

    RECT r = *rect;
    const UINT rings[2][2] = { { BDR_RAISEDOUTER, BDR_SUNKENOUTER },
                               { BDR_RAISEDINNER, BDR_SUNKENINNER } };
    for (const auto& ring : rings) {
        if (!(edge & (ring[0] | ring[1]))) continue;
        bool raised = (edge & ring[0]) != 0;
        COLORREF tl = raised ? kEdgeLight : kEdgeDark, br = raised ? kEdgeDark : kEdgeLight;
        if (flags & BF_FLAT) tl = br = kEdgeLight;
        Frame(dc, r, tl, br, flags);
        Shrink(r, flags);
    }
    if (flags & BF_MIDDLE) Fill(dc, r, HookGetSysColor(COLOR_BTNFACE));
    if (flags & BF_ADJUST) *rect = r;
    return TRUE;
}

BOOL WINAPI HookDrawFrameControl(HDC dc, LPRECT rect, UINT type, UINT state)
{
    if (!rect || IsPrinter(dc) || InStandardDialog(dc)) return DrawFrameControl(dc, rect, type, state);
    bool enabled = !(state & DFCS_INACTIVE), pressed = (state & DFCS_PUSHED) != 0;

    if (type == DFC_SCROLL && (state & 0xFF) <= DFCS_SCROLLCOMBOBOX) {
        PaintPushFace(dc, *rect, pressed, kBorder);
        PaintArrow(dc, *rect, state & 0xFF, enabled ? kText : kTextOff);
        return TRUE;
    }
    if (type == DFC_BUTTON) {
        UINT kind = state & 0x1F;
        if (kind == DFCS_BUTTONPUSH) {
            PaintPushFace(dc, *rect, pressed || (state & DFCS_CHECKED), kBorder);
            if (state & DFCS_ADJUSTRECT) InflateRect(rect, -2, -2);
            return TRUE;
        }
        if (kind == DFCS_BUTTONCHECK || kind == DFCS_BUTTONRADIO || kind == DFCS_BUTTON3STATE) {
            int n = min(rect->right - rect->left, rect->bottom - rect->top);
            RECT box = { 0, 0, n, n };
            OffsetRect(&box, (rect->left + rect->right - n) / 2, (rect->top + rect->bottom - n) / 2);
            int checked = !(state & DFCS_CHECKED) ? 0 : kind == DFCS_BUTTON3STATE ? 2 : 1;
            PaintMark(dc, box, kind == DFCS_BUTTONRADIO, checked, pressed, enabled);
            return TRUE;
        }
    }
    return DrawFrameControl(dc, rect, type, state);
}

// ---------------------------------------------------------------- サブクラス化

// SetWindowSubclass は Unicode 用で、ANSI で作られた VCL のウィンドウに使うと
// 変換用の USER ハンドルが部品ごとに作られて残り続ける。そのため作成時の文字方式に
// 合わせて自前で差し替える。元の手続きはウィンドウプロパティに保存する。
static const wchar_t kPrevProc[] = L"IdmDarkPrevProc";

static void Attach(HWND hwnd, WNDPROC proc)
{
    if (GetPropW(hwnd, kPrevProc)) return;
    LONG prev = IsWindowUnicode(hwnd) ? GetWindowLongW(hwnd, GWL_WNDPROC) : GetWindowLongA(hwnd, GWL_WNDPROC);
    if (!prev || !SetPropW(hwnd, kPrevProc, reinterpret_cast<HANDLE>(prev))) return;
    if (IsWindowUnicode(hwnd)) SetWindowLongW(hwnd, GWL_WNDPROC, reinterpret_cast<LONG>(proc));
    else                       SetWindowLongA(hwnd, GWL_WNDPROC, reinterpret_cast<LONG>(proc));
}

static LRESULT CallOriginal(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    auto prev = reinterpret_cast<WNDPROC>(GetPropW(hwnd, kPrevProc));
    if (!prev) return IsWindowUnicode(hwnd) ? DefWindowProcW(hwnd, msg, wp, lp) : DefWindowProcA(hwnd, msg, wp, lp);
    return IsWindowUnicode(hwnd) ? CallWindowProcW(prev, hwnd, msg, wp, lp) : CallWindowProcA(prev, hwnd, msg, wp, lp);
}

// WM_NCDESTROY (そのウィンドウの最後のメッセージ) で呼ぶ
static LRESULT Detach(HWND hwnd, WPARAM wp, LPARAM lp)
{
    LRESULT r = CallOriginal(hwnd, WM_NCDESTROY, wp, lp);
    RemovePropW(hwnd, kPrevProc);
    return r;
}

static bool ClassIs(HWND hwnd, const wchar_t* const* names, int count)
{
    wchar_t cls[64];
    if (!GetClassNameW(hwnd, cls, ARRAYSIZE(cls))) return false;
    for (int i = 0; i < count; ++i)
        if (lstrcmpiW(cls, names[i]) == 0) return true;
    return false;
}

// プリンターの設定画面などの標準ダイアログは明るいままにする。
// 確認メッセージ・印刷・フォントも同じクラスだが、こちらは自分で差し替え済みなので区別できる
static bool InStandardDialog(HDC dc)
{
    static const wchar_t* const kDialog[] = { L"#32770" };
    HWND hwnd = WindowFromDC(dc);
    HWND root = hwnd ? GetAncestor(hwnd, GA_ROOT) : nullptr;
    return root && ClassIs(root, kDialog, 1) && !GetPropW(root, kPrevProc);
}

static void RepaintNow(HWND hwnd)
{
    RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_NOERASE | RDW_UPDATENOW);
}

// ---------------------------------------------------------------- ボタン類

// Alt キーを押すまではアクセスキーの下線を出さない
static UINT PrefixFlags(HWND hwnd)
{
    return (SendMessageW(hwnd, WM_QUERYUISTATE, 0, 0) & UISF_HIDEACCEL) ? DT_HIDEPREFIX : 0;
}

// 見出し付きの枠。中にある部品を消さないよう、内側は塗らない
static void PaintGroupBox(HWND hwnd, HDC dc)
{
    RECT frame, label = {};
    GetClientRect(hwnd, &frame);
    wchar_t text[128];
    int len = GetWindowTextW(hwnd, text, ARRAYSIZE(text));
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(hwnd, WM_GETFONT, 0, 0));
    HGDIOBJ oldFont = SelectObject(dc, font ? font : GetStockObject(DEFAULT_GUI_FONT));
    DrawTextW(dc, len ? text : L" ", -1, &label, DT_CALCRECT | DT_SINGLELINE);
    OffsetRect(&label, 9, 0);

    frame.top += label.bottom / 2;
    Frame(dc, frame, kEdgeLight, kEdgeLight);
    if (len) {
        Fill(dc, { label.left - 2, label.top, label.right + 2, label.bottom }, HookGetSysColor(COLOR_BTNFACE));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, IsWindowEnabled(hwnd) ? kText : kTextOff);
        DrawTextW(dc, text, len, &label, DT_SINGLELINE | PrefixFlags(hwnd));
    }
    SelectObject(dc, oldFont);
}

static void PaintButton(HWND hwnd, HDC target)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    if (IsRectEmpty(&rc)) return;
    if ((GetWindowLongW(hwnd, GWL_STYLE) & BS_TYPEMASK) == BS_GROUPBOX) {
        PaintGroupBox(hwnd, target);
        return;
    }

    HDC     dc  = CreateCompatibleDC(target);
    HBITMAP bmp = CreateCompatibleBitmap(target, rc.right, rc.bottom);
    HGDIOBJ oldBmp = SelectObject(dc, bmp);

    LONG  style   = GetWindowLongW(hwnd, GWL_STYLE);
    UINT  kind    = style & BS_TYPEMASK;
    bool  enabled = IsWindowEnabled(hwnd) != FALSE;
    UINT  state   = static_cast<UINT>(SendMessageW(hwnd, BM_GETSTATE, 0, 0));
    UINT  ui      = static_cast<UINT>(SendMessageW(hwnd, WM_QUERYUISTATE, 0, 0));
    bool  pressed = (state & BST_PUSHED) != 0;
    bool  focused = GetFocus() == hwnd;
    HFONT font    = reinterpret_cast<HFONT>(SendMessageW(hwnd, WM_GETFONT, 0, 0));
    HGDIOBJ oldFont = SelectObject(dc, font ? font : GetStockObject(DEFAULT_GUI_FONT));

    wchar_t text[256];
    int  len   = GetWindowTextW(hwnd, text, ARRAYSIZE(text));
    UINT hide  = (ui & UISF_HIDEACCEL) ? DT_HIDEPREFIX : 0;
    bool multi = (style & BS_MULTILINE) != 0;
    RECT label = rc, focus;

    if (kind == BS_PUSHBUTTON || kind == BS_DEFPUSHBUTTON) {
        PaintPushFace(dc, rc, pressed, enabled && (kind == BS_DEFPUSHBUTTON || focused) ? kAccent : kBorder);
        if (pressed) OffsetRect(&label, 1, 1);
        focus = rc;
        InflateRect(&focus, -3, -3);
        hide |= DT_CENTER;
    } else {
        // 背景色は親 (VCL) に問い合わせる
        HBRUSH back = reinterpret_cast<HBRUSH>(SendMessageW(GetParent(hwnd), WM_CTLCOLORSTATIC,
            reinterpret_cast<WPARAM>(dc), reinterpret_cast<LPARAM>(hwnd)));
        FillRect(dc, &rc, back ? back : HookGetSysColorBrush(COLOR_BTNFACE));

        const int size = 13, gap = 4;
        bool right = (style & BS_LEFTTEXT) != 0;
        RECT box = { 0, 0, size, size };
        OffsetRect(&box, right ? rc.right - size : 0, (rc.bottom - size) / 2);
        int checked = (state & BST_INDETERMINATE) ? 2 : (state & BST_CHECKED) ? 1 : 0;
        bool radio = kind == BS_RADIOBUTTON || kind == BS_AUTORADIOBUTTON;
        PaintMark(dc, box, radio, checked, pressed, enabled);
        if (right) label.right -= size + gap; else label.left += size + gap;

        RECT m = label;
        DrawTextW(dc, text, len, &m, DT_CALCRECT | hide | (multi ? DT_WORDBREAK : DT_SINGLELINE));
        int th = m.bottom - m.top;
        focus = { label.left - 1, (rc.bottom - th) / 2 - 1,
                  min(rc.right, label.left + (m.right - m.left) + 1), (rc.bottom + th) / 2 + 1 };
    }

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, enabled ? kText : kTextOff);
    if (multi) {
        RECT m = label;
        DrawTextW(dc, text, len, &m, DT_CALCRECT | DT_WORDBREAK | hide);
        label.top += max(0, ((label.bottom - label.top) - (m.bottom - m.top)) / 2);
        DrawTextW(dc, text, len, &label, DT_WORDBREAK | hide);
    } else {
        DrawTextW(dc, text, len, &label, DT_SINGLELINE | DT_VCENTER | hide);
    }
    if (focused && len && !(ui & UISF_HIDEFOCUS)) {
        SetTextColor(dc, RGB(255, 255, 255));
        SetBkColor(dc, 0);
        DrawFocusRect(dc, &focus);
    }

    BitBlt(target, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, oldFont);
    SelectObject(dc, oldBmp);
    DeleteObject(bmp);
    DeleteDC(dc);
}

static LRESULT CALLBACK ButtonProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = wp ? reinterpret_cast<HDC>(wp) : BeginPaint(hwnd, &ps);
        PaintButton(hwnd, dc);
        if (!wp) EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_PRINTCLIENT:
        PaintButton(hwnd, reinterpret_cast<HDC>(wp));
        return 0;
    // 標準のボタンはこれらの中で WM_PAINT を経由せず直接描くので、直後に描き直す
    case BM_SETSTATE: case BM_SETCHECK: case BM_SETSTYLE:
    case WM_SETTEXT:  case WM_ENABLE:   case WM_UPDATEUISTATE:
    case WM_SETFOCUS: case WM_KILLFOCUS: {
        LRESULT r = CallOriginal(hwnd, msg, wp, lp);
        if (IsWindow(hwnd)) RepaintNow(hwnd);
        return r;
    }
    case WM_NCDESTROY:
        return Detach(hwnd, wp, lp);
    }
    return CallOriginal(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------- 入力欄・一覧の枠

static void PaintBorder(HWND hwnd)
{
    HDC dc = GetWindowDC(hwnd);
    if (!dc) return;
    RECT r;
    GetWindowRect(hwnd, &r);
    OffsetRect(&r, -r.left, -r.top);
    Frame(dc, r, kBorder, kBorder);
    if (GetWindowLongW(hwnd, GWL_EXSTYLE) & WS_EX_CLIENTEDGE) {
        InflateRect(&r, -1, -1);
        COLORREF inner = HookGetSysColor(COLOR_WINDOW);
        Frame(dc, r, inner, inner);
    }
    ReleaseDC(hwnd, dc);
}

static LRESULT CALLBACK BorderProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCDESTROY) return Detach(hwnd, wp, lp);
    LRESULT r = CallOriginal(hwnd, msg, wp, lp);
    if (msg == WM_NCPAINT) PaintBorder(hwnd);
    return r;
}

// ---------------------------------------------------------------- コンボボックス

static void PaintComboChrome(HWND hwnd)
{
    COMBOBOXINFO info = { sizeof(info) };
    if (!GetComboBoxInfo(hwnd, &info)) return;
    HDC dc = GetDC(hwnd);
    if (!dc) return;
    RECT r;
    GetClientRect(hwnd, &r);
    // 一覧を開いたままの形では、下に続く一覧を除いた入力欄だけを囲む
    if ((GetWindowLongW(hwnd, GWL_STYLE) & CBS_DROPDOWNLIST) == CBS_SIMPLE)
        r.bottom = info.rcItem.bottom + info.rcItem.top;
    Frame(dc, r, kBorder, kBorder);
    InflateRect(&r, -1, -1);
    COLORREF inner = HookGetSysColor(COLOR_WINDOW);
    Frame(dc, r, inner, inner);
    if (!IsRectEmpty(&info.rcButton)) {
        PaintPushFace(dc, info.rcButton, (info.stateButton & STATE_SYSTEM_PRESSED) != 0, kBorder);
        PaintArrow(dc, info.rcButton, DFCS_SCROLLDOWN, IsWindowEnabled(hwnd) ? kText : kTextOff);
    }
    ReleaseDC(hwnd, dc);
}

static LRESULT CALLBACK ComboProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCDESTROY) return Detach(hwnd, wp, lp);
    LRESULT r = CallOriginal(hwnd, msg, wp, lp);
    switch (msg) {
    case WM_PAINT: case WM_ENABLE: case WM_SETFOCUS: case WM_KILLFOCUS: case WM_COMMAND:
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_LBUTTONUP: case WM_CAPTURECHANGED:
    case CB_SHOWDROPDOWN: case CB_SETCURSEL:
        if (IsWindow(hwnd) && IsWindowVisible(hwnd)) PaintComboChrome(hwnd);
        break;
    case WM_MOUSEMOVE:
        if (wp & MK_LBUTTON) PaintComboChrome(hwnd);
        break;
    }
    return r;
}

// ---------------------------------------------------------------- メニューバー

// テーマ有効時に user32 がメニューバーの描画で送る非公開メッセージ
static const UINT WM_UAHDRAWMENU     = 0x0091;
static const UINT WM_UAHDRAWMENUITEM = 0x0092;

struct UahMenu         { HMENU menu; HDC dc; DWORD flags; };
struct UahMenuItem     { int position; DWORD metrics[8]; DWORD popupMetrics[5]; };
struct UahDrawMenuItem { DRAWITEMSTRUCT dis; UahMenu um; UahMenuItem item; };

// WM_DRAWITEM の itemID から位置を探す。サブメニューの場合は番号かハンドルのどちらかが入る
static int FindMenuItem(HMENU menu, UINT itemId, bool* hasSubMenu)
{
    for (int i = 0, n = GetMenuItemCount(menu); i < n; ++i) {
        MENUITEMINFOW mi = { sizeof(mi) };
        mi.fMask = MIIM_ID | MIIM_SUBMENU;
        if (!GetMenuItemInfoW(menu, i, TRUE, &mi)) continue;
        if (itemId != mi.wID && itemId != static_cast<UINT>(reinterpret_cast<UINT_PTR>(mi.hSubMenu)))
            continue;
        if (hasSubMenu) *hasSubMenu = mi.hSubMenu != nullptr;
        return i;
    }
    return -1;
}

// アプリが描いたあと、Windows がサブメニューの印を黒で描き足す。
// 先に明るい印を描き、その項目を描画範囲から外して上書きを防ぐ。
static void PaintSubMenuArrow(const DRAWITEMSTRUCT* d)
{
    bool sub = false;
    if (FindMenuItem(reinterpret_cast<HMENU>(d->hwndItem), d->itemID, &sub) < 0 || !sub) return;
    RECT r = d->rcItem;
    r.left = r.right - 18;
    PaintArrow(d->hDC, r, DFCS_SCROLLRIGHT,
               (d->itemState & (ODS_GRAYED | ODS_DISABLED)) ? kTextOff : kText);
    ExcludeClipRect(d->hDC, d->rcItem.left, d->rcItem.top, d->rcItem.right, d->rcItem.bottom);
}

static void PaintPopupFrame(HWND hwnd, HDC dc)
{
    RECT r;
    GetWindowRect(hwnd, &r);
    OffsetRect(&r, -r.left, -r.top);
    Frame(dc, r, kEdgeLight, kEdgeLight);
}

static void PaintMenuBarItem(HDC dc, RECT r, HMENU menu, int position, UINT state)
{
    wchar_t text[128];
    int len = GetMenuStringW(menu, position, text, ARRAYSIZE(text), MF_BYPOSITION);
    bool hot = (state & (ODS_HOTLIGHT | ODS_SELECTED)) != 0;
    Fill(dc, r, hot ? kMenuHot : HookGetSysColor(COLOR_MENU));
    int mode = SetBkMode(dc, TRANSPARENT);
    COLORREF old = SetTextColor(dc, (state & (ODS_GRAYED | ODS_DISABLED)) ? kTextOff : kText);
    DrawTextW(dc, text, len, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE |
              ((state & ODS_NOACCEL) ? DT_HIDEPREFIX : 0));
    SetTextColor(dc, old);
    SetBkMode(dc, mode);
}

// メニューバーの下に残る 1px の明るい線を消す
static void PaintMenuBarBottomLine(HWND hwnd)
{
    if (!GetMenu(hwnd) || IsIconic(hwnd)) return;
    RECT client, window;
    GetClientRect(hwnd, &client);
    MapWindowPoints(hwnd, nullptr, reinterpret_cast<POINT*>(&client), 2);
    GetWindowRect(hwnd, &window);
    OffsetRect(&client, -window.left, -window.top);
    HDC dc = GetWindowDC(hwnd);
    if (!dc) return;
    Fill(dc, { client.left, client.top - 1, client.right, client.top }, HookGetSysColor(COLOR_MENU));
    ReleaseDC(hwnd, dc);
}

static LRESULT CALLBACK FormProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_UAHDRAWMENU: {
        auto um = reinterpret_cast<const UahMenu*>(lp);
        MENUBARINFO bar = { sizeof(bar) };
        RECT window;
        if (!um || !GetMenuBarInfo(hwnd, OBJID_MENU, 0, &bar) || !GetWindowRect(hwnd, &window)) break;
        RECT r = bar.rcBar;
        OffsetRect(&r, -window.left, -window.top);
        Fill(um->dc, r, HookGetSysColor(COLOR_MENU));
        return TRUE;
    }
    case WM_UAHDRAWMENUITEM: {
        auto d = reinterpret_cast<const UahDrawMenuItem*>(lp);
        if (!d) break;
        PaintMenuBarItem(d->um.dc, d->dis.rcItem, d->um.menu, d->item.position, d->dis.itemState);
        return TRUE;
    }
    case WM_DRAWITEM: {
        // バー上の項目の一部はアプリが描く設定なので、見た目を揃える
        auto d = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
        HMENU bar = GetMenu(hwnd);
        if (!d || d->CtlType != ODT_MENU || !bar || reinterpret_cast<HMENU>(d->hwndItem) != bar) break;
        int position = FindMenuItem(bar, d->itemID, nullptr);
        if (position < 0) break;
        PaintMenuBarItem(d->hDC, d->rcItem, bar, position, d->itemState);
        return TRUE;
    }
    case WM_NCPAINT:
    case WM_NCACTIVATE: {
        LRESULT r = CallOriginal(hwnd, msg, wp, lp);
        PaintMenuBarBottomLine(hwnd);
        return r;
    }
    case WM_NCDESTROY:
        return Detach(hwnd, wp, lp);
    }
    return CallOriginal(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------- 確認メッセージ・印刷・フォント

// 次に開くダイアログに割り当てる手続き。Windows が作るダイアログは AfterMessage で捕まえる
static thread_local WNDPROC t_nextDialog = nullptr;

static LRESULT DialogColors(WPARAM dc, int background)
{
    SetTextColor(reinterpret_cast<HDC>(dc), kText);
    SetBkColor(reinterpret_cast<HDC>(dc), HookGetSysColor(background));
    return reinterpret_cast<LRESULT>(HookGetSysColorBrush(background));
}

static LRESULT CALLBACK DialogProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CTLCOLORDLG: case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN:
        return DialogColors(wp, COLOR_BTNFACE);
    case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX:
        return DialogColors(wp, COLOR_WINDOW);
    case WM_NCDESTROY:
        return Detach(hwnd, wp, lp);
    }
    return CallOriginal(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK MessageBoxProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ERASEBKGND: {
        RECT r;
        GetClientRect(hwnd, &r);
        Fill(reinterpret_cast<HDC>(wp), r, HookGetSysColor(COLOR_BTNFACE));
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        Fill(dc, ps.rcPaint, HookGetSysColor(COLOR_BTNFACE));
        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DialogProc(hwnd, msg, wp, lp);
}

// 無効なラベルは Windows が明るい縁取りを付けて読みにくいので、自分で描く
static LRESULT CALLBACK LabelProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        if (IsWindowEnabled(hwnd)) break;
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        Fill(dc, rc, HookGetSysColor(COLOR_BTNFACE));
        wchar_t text[256];
        int  len   = GetWindowTextW(hwnd, text, ARRAYSIZE(text));
        LONG style = GetWindowLongW(hwnd, GWL_STYLE), type = style & SS_TYPEMASK;
        UINT align = type == SS_CENTER ? DT_CENTER : type == SS_RIGHT ? DT_RIGHT : DT_LEFT;
        HFONT font = reinterpret_cast<HFONT>(SendMessageW(hwnd, WM_GETFONT, 0, 0));
        HGDIOBJ oldFont = SelectObject(dc, font ? font : GetStockObject(DEFAULT_GUI_FONT));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, kTextOff);
        DrawTextW(dc, text, len, &rc, align | (type == SS_LEFTNOWORDWRAP ? 0 : DT_WORDBREAK) |
                  ((style & SS_NOPREFIX) ? DT_NOPREFIX : PrefixFlags(hwnd)));
        SelectObject(dc, oldFont);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ENABLE: case WM_UPDATEUISTATE: {
        LRESULT r = CallOriginal(hwnd, msg, wp, lp);
        InvalidateRect(hwnd, nullptr, TRUE);
        return r;
    }
    case WM_NCDESTROY:
        return Detach(hwnd, wp, lp);
    }
    return CallOriginal(hwnd, msg, wp, lp);
}

int WINAPI HookMessageBoxA(HWND owner, LPCSTR text, LPCSTR caption, UINT type)
{
    PrepareDarkUi();
    WNDPROC before = t_nextDialog;
    t_nextDialog = MessageBoxProc;
    int r = MessageBoxA(owner, text, caption, type);
    t_nextDialog = before;
    return r;
}

// 印刷はフックを外しても旧式のダイアログのままなので、部品ごとに暗くする
BOOL WINAPI HookPrintDlgA(LPPRINTDLGA pd)
{
    PrepareDarkUi();
    WNDPROC before = t_nextDialog;
    t_nextDialog = DialogProc;
    BOOL r = PrintDlgA(pd);
    t_nextDialog = before;
    return r;
}

// フォントの一覧と見本は comdlg32.dll が描くので、部品の差し替えに加えて配色も差し替える。
// ファイル選択などに影響しないよう、フォントのダイアログを開いている間だけ有効にする
static thread_local bool t_inFontDialog = false;

BOOL WINAPI HookChooseFontA(LPCHOOSEFONTA cf)
{
    PrepareDarkUi();
    WNDPROC before = t_nextDialog;
    t_nextDialog = DialogProc;
    t_inFontDialog = true;
    BOOL r = ChooseFontA(cf);
    t_inFontDialog = false;
    t_nextDialog = before;
    return r;
}

DWORD WINAPI HookFontGetSysColor(int index)
{
    return t_inFontDialog ? HookGetSysColor(index) : GetSysColor(index);
}

HBRUSH WINAPI HookFontGetSysColorBrush(int index)
{
    return t_inFontDialog ? HookGetSysColorBrush(index) : GetSysColorBrush(index);
}

// ブラシの代わりに「システム色の番号 + 1」が渡されることがある
int WINAPI HookFontFillRect(HDC dc, const RECT* rect, HBRUSH brush)
{
    ULONG_PTR value = reinterpret_cast<ULONG_PTR>(brush);
    if (t_inFontDialog && value >= 1 && value <= COLOR_MENUBAR + 1)
        brush = HookGetSysColorBrush(static_cast<int>(value) - 1);
    return FillRect(dc, rect, brush);
}

BOOL WINAPI HookFontDrawEdge(HDC dc, LPRECT rect, UINT edge, UINT flags)
{
    return t_inFontDialog ? HookDrawEdge(dc, rect, edge, flags) : DrawEdge(dc, rect, edge, flags);
}

// ---------------------------------------------------------------- ファイル選択

// VCL は必ずフック付きで呼ぶので、Windows は暗い表示に対応していない旧式のダイアログを出す。
// フックを外すと新しいダイアログに替わり、PrepareDarkUi の設定に従って Windows が暗く描く。
// IDM.exe はフックが必要な機能 (ダイアログのイベントや独自の部品) を使っていない。
static BOOL ShowFileDialog(decltype(&GetOpenFileNameA) show, LPOPENFILENAMEA ofn)
{
    if (!ofn || !(ofn->Flags & OFN_ENABLEHOOK)) return show(ofn);
    PrepareDarkUi();
    ofn->Flags &= ~OFN_ENABLEHOOK;
    BOOL r = show(ofn);
    ofn->Flags |= OFN_ENABLEHOOK;
    return r;
}

BOOL WINAPI HookGetOpenFileNameA(LPOPENFILENAMEA ofn) { return ShowFileDialog(GetOpenFileNameA, ofn); }
BOOL WINAPI HookGetSaveFileNameA(LPOPENFILENAMEA ofn) { return ShowFileDialog(GetSaveFileNameA, ofn); }

// ---------------------------------------------------------------- 準備と割り当て

static void DarkTitleBar(HWND hwnd)
{
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
}

// uxtheme の非公開関数 (序数のみ)。Windows 10 1903 以降
typedef BOOL (WINAPI* AllowDarkModeForWindowFn)(HWND, BOOL);
typedef int  (WINAPI* SetPreferredAppModeFn)(int);
typedef void (WINAPI* FlushMenuThemesFn)();
static AllowDarkModeForWindowFn pAllowDarkModeForWindow;

static void DarkScrollBars(HWND hwnd)
{
    if (pAllowDarkModeForWindow) pAllowDarkModeForWindow(hwnd, TRUE);
    SetWindowTheme(hwnd, L"DarkMode_Explorer", nullptr);
}

static void AttachButton(HWND hwnd)
{
    UINT kind = GetWindowLongW(hwnd, GWL_STYLE) & BS_TYPEMASK;
    if (kind <= BS_AUTO3STATE || kind == BS_AUTORADIOBUTTON || kind == BS_GROUPBOX)
        Attach(hwnd, ButtonProc);
}

static LRESULT CALLBACK BeforeMessage(int code, WPARAM wParam, LPARAM lParam)
{
    if (code == HC_ACTION) {
        auto m = reinterpret_cast<const CWPSTRUCT*>(lParam);
        if (m->message == WM_INITMENUPOPUP) {
            MENUINFO mi = { sizeof(mi) };
            mi.fMask   = MIM_BACKGROUND;
            mi.hbrBack = HookGetSysColorBrush(COLOR_MENU);
            SetMenuInfo(reinterpret_cast<HMENU>(m->wParam), &mi);
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

static void AttachCombo(HWND hwnd)
{
    COMBOBOXINFO info = { sizeof(info) };
    if (GetComboBoxInfo(hwnd, &info) && info.hwndList) DarkScrollBars(info.hwndList);
    Attach(hwnd, ComboProc);
}

static BOOL CALLBACK AttachDialogChild(HWND hwnd, LPARAM)
{
    static const wchar_t* const kButton[] = { L"Button" };
    static const wchar_t* const kCombo[]  = { L"ComboBox" };
    static const wchar_t* const kField[]  = { L"Edit", L"ComboLBox" };
    static const wchar_t* const kLabel[]  = { L"Static" };
    if (ClassIs(hwnd, kButton, 1))     AttachButton(hwnd);
    else if (ClassIs(hwnd, kCombo, 1)) AttachCombo(hwnd);
    else if (ClassIs(hwnd, kField, 2)) {
        // コンボボックスの中の入力欄には枠がない
        if (GetWindowLongW(hwnd, GWL_EXSTYLE) & WS_EX_CLIENTEDGE) Attach(hwnd, BorderProc);
    }
    else if (ClassIs(hwnd, kLabel, 1)) {
        LONG type = GetWindowLongW(hwnd, GWL_STYLE) & SS_TYPEMASK;
        if (type <= SS_RIGHT || type == SS_LEFTNOWORDWRAP) Attach(hwnd, LabelProc);
    }
    return TRUE;
}

// IDM.exe 以外 (user32) が作るウィンドウはここで捕まえる
static LRESULT CALLBACK AfterMessage(int code, WPARAM wParam, LPARAM lParam)
{
    if (code == HC_ACTION) {
        auto m = reinterpret_cast<const CWPRETSTRUCT*>(lParam);
        if (m->message == WM_DRAWITEM) {
            auto d = reinterpret_cast<const DRAWITEMSTRUCT*>(m->lParam);
            if (d && d->CtlType == ODT_MENU && reinterpret_cast<HMENU>(d->hwndItem) != GetMenu(m->hwnd))
                PaintSubMenuArrow(d);
        } else if (m->message == WM_NCPAINT || m->message == WM_PRINT) {
            static const wchar_t* const kPopup[] = { L"#32768" };
            if (ClassIs(m->hwnd, kPopup, 1)) {
                HDC dc = m->message == WM_PRINT ? reinterpret_cast<HDC>(m->wParam) : GetWindowDC(m->hwnd);
                if (dc) PaintPopupFrame(m->hwnd, dc);
                if (dc && m->message == WM_NCPAINT) ReleaseDC(m->hwnd, dc);
            }
        } else if (m->message == WM_INITDIALOG && t_nextDialog) {
            DarkTitleBar(m->hwnd);
            Attach(m->hwnd, t_nextDialog);
            t_nextDialog = nullptr;
            EnumChildWindows(m->hwnd, AttachDialogChild, 0);
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

void PrepareDarkUi()
{
    static thread_local bool t_hooked = false;
    static bool ready = false;
    if (!ready) {
        ready = true;
        HMODULE ux = GetModuleHandleW(L"uxtheme.dll");
        pAllowDarkModeForWindow = reinterpret_cast<AllowDarkModeForWindowFn>(GetProcAddress(ux, MAKEINTRESOURCEA(133)));
        auto setMode = reinterpret_cast<SetPreferredAppModeFn>(GetProcAddress(ux, MAKEINTRESOURCEA(135)));
        auto flush   = reinterpret_cast<FlushMenuThemesFn>(GetProcAddress(ux, MAKEINTRESOURCEA(136)));
        if (setMode) setMode(2 /* ForceDark */);
        if (flush) flush();
    }
    if (!t_hooked) {
        t_hooked = true;
        DWORD thread = GetCurrentThreadId();
        SetWindowsHookExW(WH_CALLWNDPROC, BeforeMessage, nullptr, thread);
        SetWindowsHookExW(WH_CALLWNDPROCRET, AfterMessage, nullptr, thread);
    }
}

void AttachDarkUi(HWND hwnd)
{
    static const wchar_t* const kButtons[] = { L"TButton", L"TCheckBox", L"TRadioButton" };
    static const wchar_t* const kCombos[]  = { L"TComboBox" };
    static const wchar_t* const kScroll[]  = { L"TMemo", L"TListBox", L"TCheckListBox", L"TTreeView" };

    LONG style = GetWindowLongW(hwnd, GWL_STYLE), ex = GetWindowLongW(hwnd, GWL_EXSTYLE);

    if (!(style & WS_CHILD)) {
        DarkTitleBar(hwnd);
        if (pAllowDarkModeForWindow) pAllowDarkModeForWindow(hwnd, TRUE);
        Attach(hwnd, FormProc);
        return;
    }
    if (ClassIs(hwnd, kButtons, ARRAYSIZE(kButtons))) { AttachButton(hwnd); return; }
    if (ClassIs(hwnd, kCombos, ARRAYSIZE(kCombos))) { AttachCombo(hwnd); return; }
    if (ClassIs(hwnd, kScroll, ARRAYSIZE(kScroll))) DarkScrollBars(hwnd);
    if ((ex & WS_EX_CLIENTEDGE) || (style & WS_BORDER))
        Attach(hwnd, BorderProc);
}
