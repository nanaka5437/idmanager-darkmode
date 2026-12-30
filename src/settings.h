// darkmode.ini (この DLL と同じフォルダ) の設定
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// 暗い配色を使うなら true。self はこの DLL のハンドル。DllMain から呼べる
bool UseDarkMode(HINSTANCE self);
