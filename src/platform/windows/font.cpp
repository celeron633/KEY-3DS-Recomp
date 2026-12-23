#include "platform/font.h"
#include "common/log.h"
#include <algorithm>
#include <windows.h>

void platform::rasterize_font(uint16_t first, std::span<Glyph> glyphs) {
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER),24,-24,1,32,BI_RGB};
    void *bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    HFONT font = CreateFontW(-19,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    if (!dc || !bitmap || !font) fatal("Cannot initialize shared font");
    auto old_bmp = SelectObject(dc,bitmap), old_font = SelectObject(dc,font);
    SetTextAlign(dc,TA_BASELINE);
    SetTextColor(dc,RGB(255,255,255));
    SetBkColor(dc,0);
    RECT rect{0,0,24,24};
    for (size_t i = 0; i < glyphs.size(); ++i) {
        wchar_t ch = wchar_t(first+i);
        SIZE extent{};
        if (!GetTextExtentPoint32W(dc,&ch,1,&extent) ||
            !ExtTextOutW(dc,0,19,ETO_OPAQUE|ETO_CLIPPED,&rect,&ch,1,nullptr))
            fatal("Cannot rasterize shared font U+%04x",unsigned(ch));
        GdiFlush();
        glyphs[i].advance = uint8_t(std::clamp<LONG>(extent.cx, 1, 24));
        for (size_t j = 0; j < glyphs[i].alpha.size(); ++j)
            glyphs[i].alpha[j] = uint8_t((static_cast<uint32_t *>(bits)[j] >> 4) & 15);
    }
    SelectObject(dc,old_font); SelectObject(dc,old_bmp);
    DeleteObject(font); DeleteObject(bitmap); DeleteDC(dc);
}
