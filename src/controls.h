// Windows 側が描く部品 (ボタン・メニュー・スクロールバー・枠・確認メッセージ) の暗色化
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>

// version.cpp が提供する配色 (COLOR_xxx で指定)
DWORD  WINAPI HookGetSysColor(int index);
HBRUSH WINAPI HookGetSysColorBrush(int index);

// ウィンドウ作成のたびに呼ぶ。初回だけ全体の準備も行う
void PrepareDarkUi();
void AttachDarkUi(HWND hwnd);

// インポートテーブル差し替え用
BOOL WINAPI HookDrawEdge(HDC dc, LPRECT rect, UINT edge, UINT flags);
BOOL WINAPI HookDrawFrameControl(HDC dc, LPRECT rect, UINT type, UINT state);
int  WINAPI HookMessageBoxA(HWND owner, LPCSTR text, LPCSTR caption, UINT type);
BOOL WINAPI HookGetOpenFileNameA(LPOPENFILENAMEA ofn);
BOOL WINAPI HookGetSaveFileNameA(LPOPENFILENAMEA ofn);
BOOL WINAPI HookPrintDlgA(LPPRINTDLGA pd);
BOOL WINAPI HookChooseFontA(LPCHOOSEFONTA cf);

// comdlg32.dll 用。フォントのダイアログを開いている間だけ暗い配色を返す
DWORD  WINAPI HookFontGetSysColor(int index);
HBRUSH WINAPI HookFontGetSysColorBrush(int index);
int    WINAPI HookFontFillRect(HDC dc, const RECT* rect, HBRUSH brush);
BOOL   WINAPI HookFontDrawEdge(HDC dc, LPRECT rect, UINT edge, UINT flags);

// icons.cpp: アイコン一覧の読み込み (ImageList_Read) の差し替え
struct IStream;
struct _IMAGELIST;
_IMAGELIST* WINAPI HookImageListRead(IStream* stream);
