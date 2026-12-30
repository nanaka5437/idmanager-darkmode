// darkmode.ini の [DarkMode] Mode を読む
//
//   dark   : 常に暗くする
//   light  : 何も差し替えず、元の表示のままにする
//   system : Windows の「アプリ モード」に合わせる
//            (ファイルがないときや、値が正しくないときも同じ)

#include "settings.h"
#include <wchar.h>

#pragma comment(lib, "advapi32.lib")

static const wchar_t kFileName[] = L"darkmode.ini";

// 値がないときは Windows の初期設定と同じく明るい扱いにする
static bool WindowsUsesDarkApps()
{
    DWORD light = 1, size = sizeof(light);
    LSTATUS status = RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    return status == ERROR_SUCCESS && light == 0;
}

static bool GetIniPath(HINSTANCE self, wchar_t (&path)[MAX_PATH])
{
    DWORD length = GetModuleFileNameW(self, path, ARRAYSIZE(path));
    if (!length || length >= ARRAYSIZE(path)) return false;

    wchar_t* slash = wcsrchr(path, L'\\');
    wchar_t* name  = slash ? slash + 1 : path;
    if (name + ARRAYSIZE(kFileName) > path + ARRAYSIZE(path)) return false;
    lstrcpyW(name, kFileName);
    return true;
}

bool UseDarkMode(HINSTANCE self)
{
    wchar_t path[MAX_PATH], mode[16] = L"";
    if (GetIniPath(self, path))
        GetPrivateProfileStringW(L"DarkMode", L"Mode", L"", mode, ARRAYSIZE(mode), path);

    if (lstrcmpiW(mode, L"dark") == 0)  return true;
    if (lstrcmpiW(mode, L"light") == 0) return false;
    return WindowsUsesDarkApps();
}
