// 背景に直接文字が描かれたアイコンの、文字だけを明るくする
//
// IDM.exe は 16x16 のアイコン 55 個を 1 つの画像一覧 (ImageList) として読み込む。
// 読み込み直後に対象の画素だけを置き換えるので、ツールバーにもメニューにも効く。

#include "controls.h"
#include <commctrl.h>

static const int kIconCount = 55;
static const int kIconSize  = 16;

static const COLORREF kBlack = RGB(0x00, 0x00, 0x00), kLight = RGB(0xE6, 0xE6, 0xE6);
static const COLORREF kNavy  = RGB(0x00, 0x40, 0x80), kSky   = RGB(0x6C, 0xB4, 0xFF);

// area の中にある from 色の画素だけを to 色にする
struct TextPatch { int icon; RECT area; COLORREF from, to; };
static const TextPatch kPatches[] = {
    {  1, { 0,  2, 16,  6 }, kBlack, kLight },  // ACC
    {  2, { 0,  1, 16,  6 }, kBlack, kLight },  // PASS
    { 23, { 0,  1, 16,  6 }, kBlack, kLight },  // ITEM1
    { 24, { 0,  1, 16,  6 }, kBlack, kLight },  // ITEM2
    { 35, { 2,  2,  7, 14 }, kBlack, kLight },  // A/Z (並べ替え)
    { 50, { 0, 10, 16, 15 }, kNavy,  kSky   },  // FTP
};

// comctl32 に静的リンクすると読み込み順が変わり、配色の差し替え前に comctl32 が
// 色を覚えてしまう。そのため実行時に取得する。
struct ImageListApi {
    decltype(&ImageList_Read)          read;
    decltype(&ImageList_GetImageCount) count;
    decltype(&ImageList_GetIconSize)   size;
    decltype(&ImageList_Draw)          draw;
    decltype(&ImageList_Replace)       replace;
};

static const ImageListApi& Api()
{
    static const ImageListApi api = [] {
        HMODULE m = GetModuleHandleW(L"comctl32.dll");
        ImageListApi a;
        a.read    = reinterpret_cast<decltype(a.read)>(GetProcAddress(m, "ImageList_Read"));
        a.count   = reinterpret_cast<decltype(a.count)>(GetProcAddress(m, "ImageList_GetImageCount"));
        a.size    = reinterpret_cast<decltype(a.size)>(GetProcAddress(m, "ImageList_GetIconSize"));
        a.draw    = reinterpret_cast<decltype(a.draw)>(GetProcAddress(m, "ImageList_Draw"));
        a.replace = reinterpret_cast<decltype(a.replace)>(GetProcAddress(m, "ImageList_Replace"));
        return a;
    }();
    return api;
}

static void PatchIcon(HIMAGELIST list, const TextPatch& p)
{
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize     = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth    = kIconSize;
    bi.bmiHeader.biHeight   = kIconSize;
    bi.bmiHeader.biPlanes   = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP image = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP mask  = CreateBitmap(kIconSize, kIconSize, 1, 1, nullptr);
    HDC imageDc = CreateCompatibleDC(nullptr), maskDc = CreateCompatibleDC(nullptr);

    if (image && mask && imageDc && maskDc) {
        HGDIOBJ oldImage = SelectObject(imageDc, image), oldMask = SelectObject(maskDc, mask);
        // ILD_MASK の描画結果は当てにならないので、白と黒の背景に描き比べて透明部分を求める。
        // 最後に黒の背景で描いた絵を残す (透明部分は黒でなければならない)
        COLORREF onWhite[kIconSize][kIconSize];
        PatBlt(imageDc, 0, 0, kIconSize, kIconSize, WHITENESS);
        bool drawn = Api().draw(list, p.icon, imageDc, 0, 0, ILD_TRANSPARENT) != FALSE;
        for (int y = 0; y < kIconSize; ++y)
            for (int x = 0; x < kIconSize; ++x) onWhite[y][x] = GetPixel(imageDc, x, y);
        PatBlt(imageDc, 0, 0, kIconSize, kIconSize, BLACKNESS);
        drawn = Api().draw(list, p.icon, imageDc, 0, 0, ILD_TRANSPARENT) && drawn;

        bool changed = false;
        for (int y = 0; drawn && y < kIconSize; ++y)
            for (int x = 0; x < kIconSize; ++x) {
                COLORREF color = GetPixel(imageDc, x, y);
                bool opaque = color == onWhite[y][x];
                SetPixelV(maskDc, x, y, opaque ? RGB(0, 0, 0) : RGB(255, 255, 255));
                POINT pt = { x, y };
                if (!opaque || color != p.from || !PtInRect(&p.area, pt)) continue;
                SetPixelV(imageDc, x, y, p.to);
                changed = true;
            }
        SelectObject(imageDc, oldImage);
        SelectObject(maskDc, oldMask);
        if (changed) Api().replace(list, p.icon, image, mask);
    }
    if (imageDc) DeleteDC(imageDc);
    if (maskDc)  DeleteDC(maskDc);
    if (image)   DeleteObject(image);
    if (mask)    DeleteObject(mask);
}

HIMAGELIST WINAPI HookImageListRead(IStream* stream)
{
    const ImageListApi& api = Api();
    HIMAGELIST list = api.read(stream);
    int w = 0, h = 0;
    if (list && api.count && api.size && api.draw && api.replace &&
        api.count(list) == kIconCount && api.size(list, &w, &h) && w == kIconSize && h == kIconSize) {
        for (const TextPatch& p : kPatches) PatchIcon(list, p);
    }
    return list;
}
