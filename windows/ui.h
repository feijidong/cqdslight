#pragma once
#include "engine.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <gdiplus.h>
#include <dwmapi.h>
#include <windowsx.h>
#include <atomic>
#include <thread>
using Paths = std::vector<fs::path>;
namespace gd = Gdiplus;
struct Settings {
    bool png = false;
    Adjustment adj;
    int location = 1;
    wstring name = L"cqdslight";
    fs::path other;
    bool valid() const {
        if (location == 2)
            return !other.empty();
        if (location != 1)
            return true;
        if (name.empty() || name.back() == L'.' || name.back() == L' ' ||
            name.find_first_of(L"<>:\"/\\|?*") != wstring::npos)
            return false;
        wstring base = name.substr(0, name.find(L'.'));
        for (auto &c : base)
            c = towupper(c);
        return base != L"NUL" && base != L"CON" && base != L"PRN" && base != L"AUX" &&
               !(base.size() == 4 && (base.starts_with(L"COM") || base.starts_with(L"LPT")) &&
                 iswdigit(base[3]));
    }
};
inline Paths pick(HWND window, bool folder, bool multi, const wchar_t *title) {
    Paths result;
    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
        return result;
    DWORD options = 0;
    dlg->GetOptions(&options);
    dlg->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | (multi ? FOS_ALLOWMULTISELECT : 0) |
                    (folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
    dlg->SetTitle(title);
    if (!folder) {
        COMDLG_FILTERSPEC filter = {L"照片", L"*.jpg;*.jpeg;*.png;*.heic;*.heif;*.tif;*.tiff;*.webp"};
        dlg->SetFileTypes(1, &filter);
    }
    IShellItemArray *files = nullptr;
    if (SUCCEEDED(dlg->Show(window)) && SUCCEEDED(dlg->GetResults(&files))) {
        DWORD count = 0;
        files->GetCount(&count);
        for (DWORD i = 0; i < count; i++) {
            IShellItem *item = nullptr;
            if (SUCCEEDED(files->GetItemAt(i, &item))) {
                PWSTR text = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &text))) {
                    result.emplace_back(text);
                    CoTaskMemFree(text);
                }
                item->Release();
            }
        }
        files->Release();
    }
    dlg->Release();
    return result;
}
constexpr unsigned bg = 0x14171b, panel = 0x1d2125, text = 0xeff3f4, muted = 0xadb5be, accent = 0x66e6c9,
                   ink = 0x092824, edge = 0x353c42, field = 0x2b3035, warn = 0xffb985;
inline gd::Color rgb(unsigned n) {
    return gd::Color(0xff000000 | n);
}
struct Canvas {
    gd::Graphics g;
    gd::FontFamily font{L"Microsoft YaHei UI"}, fallback{L"Microsoft YaHei"}, latin{L"Segoe UI"};
    Canvas(gd::Bitmap *bmp, float scale) : g(bmp) {
        g.ScaleTransform(scale, scale);
        g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
        g.SetInterpolationMode(gd::InterpolationModeHighQualityBicubic);
    }
    void box(int x, int y, int w, int h, unsigned color, int r = 0, bool border = false) {
        gd::SolidBrush brush(rgb(color));
        if (r == 0) {
            g.FillRectangle(&brush, x, y, w, h);
            return;
        }
        gd::GraphicsPath p;
        int d = r * 2;
        p.AddArc(x, y, d, d, 180, 90);
        p.AddArc(x + w - d, y, d, d, 270, 90);
        p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        p.AddArc(x, y + h - d, d, d, 90, 90);
        p.CloseFigure();
        if (border) {
            gd::Pen pen(rgb(color), 1.2f);
            g.DrawPath(&pen, &p);
        } else
            g.FillPath(&brush, &p);
    }
    void label(wstring s, int x, int y, int w, int h, int size = 14, unsigned color = text, bool bold = false,
               int align = 0) {
        gd::SolidBrush brush(rgb(color));
        auto family = font.IsAvailable()       ? &font
                      : fallback.IsAvailable() ? &fallback
                      : latin.IsAvailable()    ? &latin
                                               : gd::FontFamily::GenericSansSerif();
        gd::Font f(family, (float)size, bold ? gd::FontStyleBold : gd::FontStyleRegular, gd::UnitPixel);
        gd::StringFormat fmt;
        fmt.SetAlignment((gd::StringAlignment)align);
        fmt.SetLineAlignment(gd::StringAlignmentCenter);
        fmt.SetFormatFlags(gd::StringFormatFlagsNoWrap);
        fmt.SetTrimming(gd::StringTrimmingEllipsisCharacter);
        g.DrawString(s.c_str(), -1, &f, gd::RectF((float)x, (float)y, (float)w, (float)h), &fmt, &brush);
    }
};
inline void photo(gd::Graphics &g, Output &data, int x, int y, int w, int h) {
    if (!data.w)
        return;
    gd::Bitmap b(data.w, data.h, data.w * 4, PixelFormat32bppARGB, data.bgra.data());
    gd::ImageAttributes attr;
    attr.SetWrapMode(gd::WrapModeTileFlipXY);
    g.DrawImage(&b, gd::Rect(x, y, w, h), 0, 0, data.w, data.h, gd::UnitPixel, &attr);
}
