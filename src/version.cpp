// ID Manager 8.1 のダークモード化 (version.dll プロキシ, x86)
//
// やること:
//   1. システム色 (GetSysColor / GetSysColorBrush) を暗い配色に差し替える (このファイル)
//   2. Windows 側が描く部品とタイトルバーを暗くする (controls.cpp)
//   3. 背景に沈む文字アイコンを明るくする (icons.cpp)
// 明るい表示にする設定 (settings.cpp) のときは、どれも行わず転送だけをする。
//
// 差し替えは IDM.exe と comctl32.dll、comdlg32.dll のインポートテーブルだけに限定する。
// 本物の version.dll と darkmode.ini、Windows の配色設定を読む以外、
// ファイル・レジストリ・ネットワークは使わない。書き込みはしない。

#include "controls.h"
#include "settings.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#ifndef _M_IX86
#error IDM.exe は 32bit なので x86 でビルドすること
#endif

// ---------------------------------------------------------------- 配色

struct ColorOverride { int index; COLORREF color; };

static const ColorOverride kColors[] = {
    { COLOR_MENU,          RGB(0x2B, 0x2B, 0x2B) },
    { COLOR_MENUBAR,       RGB(0x2B, 0x2B, 0x2B) },
    { COLOR_MENUTEXT,      RGB(0xE6, 0xE6, 0xE6) },
    { COLOR_WINDOW,        RGB(0x1E, 0x1E, 0x1E) },  // 入力欄・ツリーの背景
    { COLOR_WINDOWTEXT,    RGB(0xE6, 0xE6, 0xE6) },
    { COLOR_BTNFACE,       RGB(0x2B, 0x2B, 0x2B) },  // 画面の背景
    { COLOR_BTNTEXT,       RGB(0xE6, 0xE6, 0xE6) },
    { COLOR_BTNSHADOW,     RGB(0x72, 0x72, 0x72) },  // 立体枠・無効なラベルの文字
    { COLOR_BTNHIGHLIGHT,  RGB(0x3C, 0x3C, 0x3C) },
    { COLOR_3DDKSHADOW,    RGB(0x14, 0x14, 0x14) },
    { COLOR_3DLIGHT,       RGB(0x38, 0x38, 0x38) },
    { COLOR_GRAYTEXT,      RGB(0x8C, 0x8C, 0x8C) },
    { COLOR_HIGHLIGHT,     RGB(0x26, 0x5C, 0x99) },
    { COLOR_HIGHLIGHTTEXT, RGB(0xFF, 0xFF, 0xFF) },
    { COLOR_APPWORKSPACE,  RGB(0x1E, 0x1E, 0x1E) },
    { COLOR_INFOBK,        RGB(0x33, 0x33, 0x33) },  // ツールチップ
    { COLOR_INFOTEXT,      RGB(0xE6, 0xE6, 0xE6) },
};

static const int kColorCount = 31;
static bool     g_has[kColorCount];
static COLORREF g_color[kColorCount];
static HBRUSH   g_brush[kColorCount];

static decltype(&GetSysColor)      g_origGetSysColor      = GetSysColor;
static decltype(&GetSysColorBrush) g_origGetSysColorBrush = GetSysColorBrush;
static decltype(&CreateWindowExA)  g_origCreateWindowExA  = CreateWindowExA;

static bool Overridden(int i) { return i >= 0 && i < kColorCount && g_has[i]; }

DWORD WINAPI HookGetSysColor(int index)
{
    return Overridden(index) ? g_color[index] : g_origGetSysColor(index);
}

HBRUSH WINAPI HookGetSysColorBrush(int index)
{
    return Overridden(index) ? g_brush[index] : g_origGetSysColorBrush(index);
}

// ---------------------------------------------------------------- 文字色の補正

static decltype(&SetTextColor) g_origSetTextColor = SetTextColor;

static COLORREF WINAPI HookSetTextColor(HDC dc, COLORREF color)
{
    if (GetDeviceCaps(dc, TECHNOLOGY) == DT_RASPRINTER) {
        // 印刷は白い紙なので、差し替えた明るい文字色を元のシステム色に戻す
        for (const ColorOverride& c : kColors)
            if (c.color == color) { color = g_origGetSysColor(c.index); break; }
    } else {
        // 画面定義に固定で書かれた色のうち、暗い背景で読めないもの
        if (color == RGB(0x00, 0x00, 0xFF))      color = RGB(0x6C, 0xB4, 0xFF);  // clBlue
        else if (color == RGB(0x80, 0x00, 0x00)) color = RGB(0xFF, 0x8A, 0x80);  // clMaroon
    }
    return g_origSetTextColor(dc, color);
}

// ---------------------------------------------------------------- ウィンドウ作成

static HWND WINAPI HookCreateWindowExA(DWORD exStyle, LPCSTR cls, LPCSTR name, DWORD style,
                                       int x, int y, int w, int h, HWND parent, HMENU menu,
                                       HINSTANCE inst, LPVOID param)
{
    PrepareDarkUi();
    HWND hwnd = g_origCreateWindowExA(exStyle, cls, name, style, x, y, w, h,
                                      parent, menu, inst, param);
    if (hwnd) {
        DWORD err = GetLastError();
        AttachDarkUi(hwnd);
        SetLastError(err);
    }
    return hwnd;
}

// ---------------------------------------------------------------- インポートテーブルの差し替え

static bool PatchImport(HMODULE module, const char* dll, const char* func, void* replacement)
{
    if (!module) return false;
    BYTE* base = reinterpret_cast<BYTE*>(module);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(
        base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir =
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return false;

    auto desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress);
    for (; desc->Name; ++desc) {
        if (lstrcmpiA(reinterpret_cast<char*>(base + desc->Name), dll) != 0) continue;
        if (!desc->OriginalFirstThunk) continue;
        auto names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + desc->OriginalFirstThunk);
        auto addrs = reinterpret_cast<IMAGE_THUNK_DATA*>(base + desc->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++addrs) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto entry = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (lstrcmpA(reinterpret_cast<char*>(entry->Name), func) != 0) continue;
            DWORD old;
            if (!VirtualProtect(&addrs->u1.Function, sizeof(void*), PAGE_READWRITE, &old))
                return false;
            addrs->u1.Function = reinterpret_cast<ULONG_PTR>(replacement);
            VirtualProtect(&addrs->u1.Function, sizeof(void*), old, &old);
            return true;
        }
    }
    return false;
}

static void InstallHooks()
{
    for (const ColorOverride& c : kColors) {
        HBRUSH brush = CreateSolidBrush(c.color);
        if (!brush) continue;
        g_color[c.index] = c.color;
        g_brush[c.index] = brush;
        g_has[c.index]   = true;
    }

    HMODULE exe    = GetModuleHandleW(nullptr);
    HMODULE comctl = GetModuleHandleW(L"comctl32.dll");
    HMODULE comdlg = GetModuleHandleW(L"comdlg32.dll");
    PatchImport(exe,    "user32.dll", "GetSysColor",      reinterpret_cast<void*>(HookGetSysColor));
    PatchImport(exe,    "user32.dll", "CreateWindowExA",  reinterpret_cast<void*>(HookCreateWindowExA));
    PatchImport(exe,    "gdi32.dll",  "SetTextColor",     reinterpret_cast<void*>(HookSetTextColor));
    PatchImport(exe,    "user32.dll", "DrawEdge",         reinterpret_cast<void*>(HookDrawEdge));
    PatchImport(exe,    "user32.dll", "DrawFrameControl", reinterpret_cast<void*>(HookDrawFrameControl));
    PatchImport(exe,    "user32.dll", "MessageBoxA",      reinterpret_cast<void*>(HookMessageBoxA));
    PatchImport(exe,    "comdlg32.dll", "GetOpenFileNameA", reinterpret_cast<void*>(HookGetOpenFileNameA));
    PatchImport(exe,    "comdlg32.dll", "GetSaveFileNameA", reinterpret_cast<void*>(HookGetSaveFileNameA));
    PatchImport(exe,    "comdlg32.dll", "PrintDlgA",      reinterpret_cast<void*>(HookPrintDlgA));
    PatchImport(exe,    "comdlg32.dll", "ChooseFontA",    reinterpret_cast<void*>(HookChooseFontA));
    PatchImport(exe,    "comctl32.dll", "ImageList_Read", reinterpret_cast<void*>(HookImageListRead));
    PatchImport(comctl, "user32.dll", "DrawEdge",        reinterpret_cast<void*>(HookDrawEdge));
    PatchImport(comctl, "user32.dll", "DrawFrameControl", reinterpret_cast<void*>(HookDrawFrameControl));
    PatchImport(comctl, "user32.dll", "GetSysColor",      reinterpret_cast<void*>(HookGetSysColor));
    PatchImport(comctl, "user32.dll", "GetSysColorBrush", reinterpret_cast<void*>(HookGetSysColorBrush));
    PatchImport(comdlg, "user32.dll", "GetSysColor",      reinterpret_cast<void*>(HookFontGetSysColor));
    PatchImport(comdlg, "user32.dll", "GetSysColorBrush", reinterpret_cast<void*>(HookFontGetSysColorBrush));
    PatchImport(comdlg, "user32.dll", "FillRect",         reinterpret_cast<void*>(HookFontFillRect));
    PatchImport(comdlg, "user32.dll", "DrawEdge",         reinterpret_cast<void*>(HookFontDrawEdge));
}

// ---------------------------------------------------------------- 本物の version.dll への転送

#define VERSION_EXPORTS(X)            \
    X(0,  GetFileVersionInfoA)        \
    X(1,  GetFileVersionInfoByHandle) \
    X(2,  GetFileVersionInfoExA)      \
    X(3,  GetFileVersionInfoExW)      \
    X(4,  GetFileVersionInfoSizeA)    \
    X(5,  GetFileVersionInfoSizeExA)  \
    X(6,  GetFileVersionInfoSizeExW)  \
    X(7,  GetFileVersionInfoSizeW)    \
    X(8,  GetFileVersionInfoW)        \
    X(9,  VerFindFileA)               \
    X(10, VerFindFileW)               \
    X(11, VerInstallFileA)            \
    X(12, VerInstallFileW)            \
    X(13, VerLanguageNameA)           \
    X(14, VerLanguageNameW)           \
    X(15, VerQueryValueA)             \
    X(16, VerQueryValueW)

#define X_NAME(i, n) #n,
static const char* const kExportNames[] = { VERSION_EXPORTS(X_NAME) };
static FARPROC g_real[ARRAYSIZE(kExportNames)];

// DllMain 内での LoadLibrary を避けるため、最初に呼ばれたときに解決する
static void __cdecl ResolveExport(int i)
{
    wchar_t path[MAX_PATH];
    UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (n && n + 13 < MAX_PATH) {
        lstrcatW(path, L"\\version.dll");
        if (HMODULE real = LoadLibraryW(path))
            g_real[i] = GetProcAddress(real, kExportNames[i]);
    }
    if (!g_real[i])
        FatalAppExitW(0, L"システムの version.dll を読み込めませんでした。");
}

#define X_STUB(i, n)                                  \
    extern "C" __declspec(naked) void Stub_##n()      \
    {                                                 \
        __asm { cmp dword ptr [g_real + i * 4], 0 }   \
        __asm { jne ready }                           \
        __asm { push i }                              \
        __asm { call ResolveExport }                  \
        __asm { add esp, 4 }                          \
        __asm { ready: }                              \
        __asm { jmp dword ptr [g_real + i * 4] }      \
    }
VERSION_EXPORTS(X_STUB)

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        if (UseDarkMode(inst)) InstallHooks();
    }
    return TRUE;
}
