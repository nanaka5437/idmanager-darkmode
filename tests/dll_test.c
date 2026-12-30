// 隣にある version.dll の検査。ID Manager 本体がなくても動く。
//
// DLL は読み込まれたときに 1 回だけ設定を読むので、設定の組み合わせごとに
// 自分自身を起動し直し、暗い配色になるべきときだけ差し替わるかを確かめる。
// version.dll は遅延読み込み (/DELAYLOAD) にして、設定を整えてから読み込む。

#include <windows.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "version.lib")

typedef struct {
    const char* name;
    const char* ini;    // darkmode.ini の中身。NULL ならファイルなし
    int lightApps;      // Windows の設定 AppsUseLightTheme。-1 なら値なし
    int dark;           // 暗くなるべきか
} Case;

#define MODE(value) "[DarkMode]\r\nMode=" value "\r\n"

static const Case kCases[] = {
    { "no darkmode.ini, Windows is dark",  NULL,         0, 1 },
    { "no darkmode.ini, Windows is light", NULL,         1, 0 },
    { "Mode=dark",                      MODE("dark"),    1, 1 },
    { "Mode=light",                     MODE("light"),   0, 0 },
    { "Mode=LIGHT",                     MODE("LIGHT"),   0, 0 },
    { "Mode=system, Windows is dark",   MODE("system"),  0, 1 },
    { "Mode=system, Windows is light",  MODE("system"),  1, 0 },
    { "Mode=system, Windows has no value", MODE("system"), -1, 0 },
    { "Mode=unknown, Windows is dark",  MODE("unknown"), 0, 1 },
    { "Mode=unknown, Windows is light", MODE("unknown"), 1, 0 },
    { "UTF-8 BOM before a comment", "\xEF\xBB\xBF; comment\r\n" MODE("light"), 0, 0 },
};

static int g_checks, g_failures;

static void Check(const char* name, int ok, unsigned value)
{
    ++g_checks;
    if (ok) return;
    ++g_failures;
    printf("     FAIL %s (0x%06X)\n", name, value);
}

// 本物の version.dll へ転送できているか
static void TestForwarding(HMODULE proxy)
{
    static const char* const names[] = {
        "GetFileVersionInfoA",       "GetFileVersionInfoByHandle", "GetFileVersionInfoExA",
        "GetFileVersionInfoExW",     "GetFileVersionInfoSizeA",    "GetFileVersionInfoSizeExA",
        "GetFileVersionInfoSizeExW", "GetFileVersionInfoSizeW",    "GetFileVersionInfoW",
        "VerFindFileA",              "VerFindFileW",               "VerInstallFileA",
        "VerInstallFileW",           "VerLanguageNameA",           "VerLanguageNameW",
        "VerQueryValueA",            "VerQueryValueW",
    };
    int found = 0;
    for (int i = 0; i < ARRAYSIZE(names); ++i) found += GetProcAddress(proxy, names[i]) != NULL;
    Check("all exports present", found == ARRAYSIZE(names), found);

    DWORD handle;
    DWORD size = GetFileVersionInfoSizeA("kernel32.dll", &handle);
    Check("GetFileVersionInfoSizeA", size > 0, size);
    size = GetFileVersionInfoSizeW(L"kernel32.dll", &handle);
    Check("GetFileVersionInfoSizeW", size > 0, size);

    void* block = calloc(1, size + 1);
    VS_FIXEDFILEINFO* info = NULL;
    UINT length = 0;
    if (block) {
        Check("GetFileVersionInfoA", GetFileVersionInfoA("kernel32.dll", 0, size, block), size);
        BOOL ok = VerQueryValueA(block, "\\", (void**)&info, &length);
        Check("VerQueryValueA", ok && info && info->dwSignature == VS_FFI_SIGNATURE, length);
        free(block);
    }
    char language[128];
    Check("VerLanguageNameA", VerLanguageNameA(0x0411, language, ARRAYSIZE(language)) > 0, 0x0411);
}

// 画面の色は設定どおりか。印刷にはいつも元の色が使われるか
static void TestColors(int dark)
{
    typedef DWORD (WINAPI* GetSysColorFn)(int);
    GetSysColorFn original = (GetSysColorFn)GetProcAddress(GetModuleHandleA("user32.dll"), "GetSysColor");
    if (!original) { Check("GetSysColor", 0, 0); return; }

    COLORREF window = dark ? RGB(0x1E, 0x1E, 0x1E) : original(COLOR_WINDOW);
    COLORREF menu   = dark ? RGB(0x2B, 0x2B, 0x2B) : original(COLOR_MENU);
    COLORREF blue   = dark ? RGB(0x6C, 0xB4, 0xFF) : RGB(0, 0, 255);
    Check("window color", GetSysColor(COLOR_WINDOW) == window, GetSysColor(COLOR_WINDOW));
    Check("menu color", GetSysColor(COLOR_MENU) == menu, GetSysColor(COLOR_MENU));

    HDC screen = CreateCompatibleDC(NULL);
    SetTextColor(screen, RGB(0, 0, 255));
    Check("blue text", GetTextColor(screen) == blue, GetTextColor(screen));
    DeleteDC(screen);

    // 情報の取得だけで、印刷はしない。このプリンターがない PC では省く
    HDC printer = CreateICA("WINSPOOL", "Microsoft Print to PDF", NULL, NULL);
    if (!printer) return;
    SetTextColor(printer, GetSysColor(COLOR_WINDOWTEXT));
    Check("printed text", GetTextColor(printer) == original(COLOR_WINDOWTEXT), GetTextColor(printer));
    SetTextColor(printer, RGB(0, 0, 255));
    Check("printed blue", GetTextColor(printer) == RGB(0, 0, 255), GetTextColor(printer));
    DeleteDC(printer);
}

// ファイル選択・印刷・フォントは暗いときだけ差し替わるか。使えない値を渡し、画面を出さずに失敗させる
static void TestDialogs(int dark)
{
    HMODULE comdlg = GetModuleHandleA("comdlg32.dll");
    Check("open dialog", ((FARPROC)GetOpenFileNameA != GetProcAddress(comdlg, "GetOpenFileNameA")) == dark, dark);
    Check("save dialog", ((FARPROC)GetSaveFileNameA != GetProcAddress(comdlg, "GetSaveFileNameA")) == dark, dark);
    Check("print dialog", ((FARPROC)PrintDlgA != GetProcAddress(comdlg, "PrintDlgA")) == dark, dark);
    Check("font dialog", ((FARPROC)ChooseFontA != GetProcAddress(comdlg, "ChooseFontA")) == dark, dark);

    char file[MAX_PATH] = "a<b";
    OPENFILENAMEA ofn = { sizeof(ofn) };
    ofn.lpstrFile = file;
    ofn.nMaxFile  = ARRAYSIZE(file);
    ofn.Flags     = OFN_EXPLORER | OFN_ENABLEHOOK;
    BOOL ok = GetOpenFileNameA(&ofn);
    Check("open dialog result", !ok && CommDlgExtendedError() == FNERR_INVALIDFILENAME, CommDlgExtendedError());
    Check("open dialog flags", (ofn.Flags & OFN_ENABLEHOOK) != 0, ofn.Flags);

    PRINTDLGA pd = { 0 };   // lStructSize が 0 なので失敗する
    ok = PrintDlgA(&pd);
    Check("print dialog result", !ok && CommDlgExtendedError() == CDERR_STRUCTSIZE, CommDlgExtendedError());

    CHOOSEFONTA cf = { 0 };
    ok = ChooseFontA(&cf);
    Check("font dialog result", !ok && CommDlgExtendedError() == CDERR_STRUCTSIZE, CommDlgExtendedError());
}

// このプロセスから見える HKEY_CURRENT_USER を一時ファイルに差し替える。
// 実際の Windows の設定は読みも書きもしない。
static HKEY FakeWindowsTheme(const char* file, int lightApps)
{
    static const char path[] = "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    static const char name[] = "AppsUseLightTheme";
    HKEY root, key;
    DWORD value = (DWORD)lightApps;
    if (RegLoadAppKeyA(file, &root, KEY_ALL_ACCESS, 0, 0) != ERROR_SUCCESS) return NULL;
    if (RegCreateKeyExA(root, path, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, NULL) != ERROR_SUCCESS) return NULL;
    if (lightApps < 0) RegDeleteValueA(key, name);
    else               RegSetValueExA(key, name, 0, REG_DWORD, (const BYTE*)&value, sizeof(value));
    RegCloseKey(key);
    return RegOverridePredefKey(HKEY_CURRENT_USER, root) == ERROR_SUCCESS ? root : NULL;
}

static int RunCase(const char* folder, int index)
{
    const Case* c = &kCases[index];
    char path[MAX_PATH];
    sprintf_s(path, ARRAYSIZE(path), "%stheme%d.hiv", folder, index);
    HKEY theme = FakeWindowsTheme(path, c->lightApps);
    Check("prepare the Windows setting", theme != NULL, GetLastError());

    sprintf_s(path, ARRAYSIZE(path), "%sversion.dll", folder);
    HMODULE proxy = LoadLibraryA(path);
    Check("load version.dll", proxy != NULL, GetLastError());
    RegOverridePredefKey(HKEY_CURRENT_USER, NULL);
    if (theme) RegCloseKey(theme);
    if (proxy) {
        TestForwarding(proxy);
        TestColors(c->dark);
        TestDialogs(c->dark);
    }
    printf("%s %s -> %s (%d checks)\n", g_failures ? "FAIL" : "OK  ", c->name, c->dark ? "dark" : "light", g_checks);
    return g_failures != 0;
}

static int WriteIni(const char* folder, const char* text)
{
    char path[MAX_PATH];
    FILE* file;
    sprintf_s(path, ARRAYSIZE(path), "%sdarkmode.ini", folder);
    if (!text) return DeleteFileA(path) || GetLastError() == ERROR_FILE_NOT_FOUND;
    if (fopen_s(&file, path, "wb")) return 0;
    fputs(text, file);
    return fclose(file) == 0;
}

int main(int argc, char** argv)
{
    char exe[MAX_PATH], folder[MAX_PATH], number[16];
    GetModuleFileNameA(NULL, exe, ARRAYSIZE(exe));
    strcpy_s(folder, ARRAYSIZE(folder), exe);
    char* slash = strrchr(folder, '\\');
    if (!slash) return 1;
    slash[1] = '\0';
    if (argc > 1) return RunCase(folder, atoi(argv[1]));

    int failed = 0;
    for (int i = 0; i < ARRAYSIZE(kCases); ++i) {
        sprintf_s(number, ARRAYSIZE(number), "%d", i);
        if (WriteIni(folder, kCases[i].ini) && _spawnl(_P_WAIT, exe, "dll_test", number, NULL) == 0) continue;
        ++failed;
        printf("FAIL case %d: %s\n", i, kCases[i].name);
    }
    printf("failures=%d\n", failed);
    return failed != 0;
}
