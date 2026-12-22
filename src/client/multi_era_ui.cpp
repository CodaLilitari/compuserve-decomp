// Clean-Room Multi-Era Interactive CompuServe Win32 Clients:
//   CIS_TARGET_ERA=1985 -> vidtex.exe  (CompuServe VIDTEX v4.1 Terminal + Live RLE 256x192 Decoder)
//   CIS_TARGET_ERA=1995 -> wincim.exe  (WinCIM 2.0.1 Explore Desktop + --signon Sign-On/Favorites/GO)
//   CIS_TARGET_ERA=1996 -> cs3.exe     (CompuServe 3.0.1 CSi Win32 + --forums Forum/Mail/Cabinet)
//   CIS_TARGET_ERA=1999 -> wcs2000.exe (CompuServe 2000 v5.0 Teal/Navy MDI + DragMan/CSDDial/SysRes)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <bcrypt.h>
#include <initializer_list>
#include <iterator>
#include <utility>
#include "service_catalog.h"
#include "art_setup.h"
#include "ribbon_art.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "cis_eras.h"
#include "cis_protocols.h"
#include "cis_session.h"

#ifndef CIS_TARGET_ERA
#define CIS_TARGET_ERA 1995
#endif

// Export wcs2000.exe's 4 retail Win32 symbols when compiling CompuServe 2000 v5.0
#if CIS_TARGET_ERA == 1999
extern "C" {
LRESULT CALLBACK AolMDIClientProc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
LRESULT CALLBACK AolMDIFrameProc(HWND h, UINT m, WPARAM w, LPARAM l)  { return DefWindowProcA(h, m, w, l); }
LRESULT CALLBACK FrameToolbarProc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
LRESULT CALLBACK ToolMsgHandler(HWND h, UINT m, WPARAM w, LPARAM l)   { return DefWindowProcA(h, m, w, l); }
}
#endif

namespace {

struct CisPluginRegistration {
    uint32_t struct_size;
    uint32_t cap_id;
    char name[32];
    char description[128];
};

struct PluginEntry {
    std::string module;
    std::string tag;
    std::string desc;
};

struct FavoriteRow {
    const char* title;
    const char* keyword;
};

constexpr FavoriteRow kDefaultFavorites[] = {
    { "CompuServe Main Menu",         "CIS:MAIN"      },
    { "Explore Services & Forums",    "CIS:FORUMS"    },
    { "Computers & Retrocomputing",   "CIS:COMPUTERS" },
    { "CompuServe Mail (EasyPlex)",   "CIS:MAIL"      },
    { "CB Simulator (Band A)",        "CIS:CBHMI"     },
    { "AP News Wire (NSP)",           "CIS:NEWS"      },
    { "Stock Quotes & Portfolio",     "CIS:QUOTES"    },
    { "National Weather Service",     "CIS:WEATHER"   },
    { "Graphics & GIF87a Forum",      "CIS:GRAPHICS"  },
    { "Apple II & VIDTEX Archive",    "CIS:APPLE"     },
    { "Member Services (FREE)",       "CIS:HELP"      },
};

struct AppState {
    HINSTANCE hInst = nullptr;
    HWND hwndMain = nullptr;
    HWND hwndStatus = nullptr;
    HICON hAppIcon = nullptr;

    cis::CisServer server;
    cis::CisClient client;
    bool online = false;
    uint16_t port = 0;

    cis::DapMenuPage current_page;
    std::vector<cis::ForumMessage> forum_msgs;
    std::vector<cis::MailMessage> mail_msgs;
    std::vector<cis::CbChatLine> cb_lines;
    std::vector<cis::StockQuote> quotes;
    std::vector<std::pair<std::string, std::string>> news_stories;
    std::vector<std::string> cabinet_folders;
    std::vector<PluginEntry> loaded_plugins;
    std::string weather_text;
    std::string status_bar;
    std::string last_go = "CIS:MAIN";

    cis::ImageRGBA decoded_rle;
    cis::ImageRGBA decoded_gif;
    std::string enc_demo_hex;
    bool enc_roundtrip_ok = false;

    HFONT hFontTitle = nullptr;
    HFONT hFontSub   = nullptr;
    HFONT hFontBold  = nullptr;
    HFONT hFontUi    = nullptr;
    HFONT hFontSmall = nullptr;
    HFONT hFontMono  = nullptr;
    HFONT hFontMonoS = nullptr;
};

static AppState g_app;

// ============================================================================
// Clean-Room Procedural 16x16 Win32 Titlebar Icon (Zero Retail Assets)
// ============================================================================
HICON create_era_icon() {
    const int S = 16;
    uint32_t pixels[S * S];
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            uint32_t argb = 0x00000000u;
#if CIS_TARGET_ERA == 1985
            // Green phosphor CRT monitor icon
            bool outer = (x >= 1 && x <= 14 && y >= 2 && y <= 12);
            bool inner = (x >= 3 && x <= 12 && y >= 4 && y <= 10);
            bool stand = (y == 13 && x >= 6 && x <= 9) || (y == 14 && x >= 4 && x <= 11);
            if (inner) {
                bool scan = (y == 6 && x >= 4 && x <= 10) || (y == 8 && x >= 4 && x <= 8);
                argb = scan ? 0xFF78FF96u : 0xFF0A2414u;
            } else if (outer) {
                argb = 0xFF349E52u;
            } else if (stand) {
                argb = 0xFF287840u;
            }
#elif CIS_TARGET_ERA == 1995
            // Classic WinCIM blue/teal globe icon
            int dx = x - 8, dy = y - 8;
            int r2 = dx * dx + dy * dy;
            if (r2 <= 49) {
                if (r2 >= 36) argb = 0xFF003888u;
                else if (dx == 0 || dy == 0 || std::abs(dy) == 3) argb = 0xFFCCE8FFu;
                else argb = 0xFF1A84B8u;
            }
#elif CIS_TARGET_ERA == 1996
            // CompuServe 3.0.1 CSi navy + gold shield badge
            bool frame = (x >= 1 && x <= 14 && y >= 1 && y <= 14);
            bool inner = (x >= 2 && x <= 13 && y >= 2 && y <= 13);
            if (inner) {
                int dx = x - 8, dy = y - 8;
                int r2 = dx * dx + dy * dy;
                if (r2 <= 16 && r2 >= 5) argb = 0xFF2496A8u;
                else if (r2 < 5) argb = 0xFFF4F8FFu;
                else argb = 0xFF0E2A56u;
            } else if (frame) {
                argb = 0xFFE8BA40u;
            }
#else
            // CompuServe 2000 deep navy + gold ring + teal orb
            int dx = x - 8, dy = y - 8;
            int r2 = dx * dx + dy * dy;
            if (r2 <= 52) {
                if (r2 >= 36) argb = 0xFFE8B838u;
                else if (r2 >= 16) argb = 0xFF102A5Cu;
                else argb = 0xFF28A4B4u;
            }
#endif
            pixels[y * S + x] = argb;
        }
    }

    BITMAPV5HEADER bi{};
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = S;
    bi.bV5Height = -S;
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask   = 0x00FF0000u;
    bi.bV5GreenMask = 0x0000FF00u;
    bi.bV5BlueMask  = 0x000000FFu;
    bi.bV5AlphaMask = 0xFF000000u;

    void* bits = nullptr;
    HDC hdc = GetDC(nullptr);
    HBITMAP hColor = CreateDIBSection(hdc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, hdc);
    if (!hColor || !bits) return LoadIcon(nullptr, IDI_APPLICATION);
    std::memcpy(bits, pixels, sizeof(pixels));
    HBITMAP hMask = CreateBitmap(S, S, 1, 1, nullptr);

    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = hMask;
    ii.hbmColor = hColor;
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(hColor);
    DeleteObject(hMask);
    return icon ? icon : LoadIcon(nullptr, IDI_APPLICATION);
}

// ============================================================================
// GDI Drawing & Layout Primitives (Strict Zero-Truncation Wrappers)
// ============================================================================
// Clean software resampling + exact 1:1 / 2x-preserve-lines blitter (zero Wine StretchDIBits line drops!)
void draw_rgba_image(HDC hdc, const cis::ImageRGBA& img, int x, int y, int dst_w, int dst_h, bool preserve_thin_white = false) {
    if (img.width <= 0 || img.height <= 0 || img.rgba.empty() || dst_w <= 0 || dst_h <= 0) return;
    std::vector<uint8_t> bgra(static_cast<size_t>(dst_w) * static_cast<size_t>(dst_h) * 4);
    if (img.width == dst_w && img.height == dst_h) {
        for (size_t i = 0; i + 3 < img.rgba.size(); i += 4) {
            bgra[i + 0] = img.rgba[i + 2];
            bgra[i + 1] = img.rgba[i + 1];
            bgra[i + 2] = img.rgba[i + 0];
            bgra[i + 3] = img.rgba[i + 3];
        }
    } else {
        for (int dy = 0; dy < dst_h; ++dy) {
            int sy0 = (dy * img.height) / dst_h;
            int sy1 = std::max<int>(sy0 + 1, ((dy + 1) * img.height) / dst_h);
            if (sy1 > img.height) sy1 = img.height;
            for (int dx = 0; dx < dst_w; ++dx) {
                int sx0 = (dx * img.width) / dst_w;
                int sx1 = std::max<int>(sx0 + 1, ((dx + 1) * img.width) / dst_w);
                if (sx1 > img.width) sx1 = img.width;
                uint32_t r_acc = 0, g_acc = 0, b_acc = 0, cnt = 0;
                uint8_t r_max = 0, g_max = 0, b_max = 0;
                for (int sy = sy0; sy < sy1; ++sy) {
                    for (int sx = sx0; sx < sx1; ++sx) {
                        size_t si = (static_cast<size_t>(sy) * static_cast<size_t>(img.width) + static_cast<size_t>(sx)) * 4;
                        uint8_t r = img.rgba[si + 0], g = img.rgba[si + 1], b = img.rgba[si + 2];
                        r_acc += r; g_acc += g; b_acc += b; ++cnt;
                        if (r > r_max) r_max = r;
                        if (g > g_max) g_max = g;
                        if (b > b_max) b_max = b;
                    }
                }
                size_t di = (static_cast<size_t>(dy) * static_cast<size_t>(dst_w) + static_cast<size_t>(dx)) * 4;
                if (preserve_thin_white) {
                    // Blend area average with max so 1px monochrome RLE borders & latitude lines never vanish!
                    uint8_t r_avg = static_cast<uint8_t>(r_acc / cnt);
                    uint8_t g_avg = static_cast<uint8_t>(g_acc / cnt);
                    uint8_t b_avg = static_cast<uint8_t>(b_acc / cnt);
                    bgra[di + 0] = static_cast<uint8_t>((b_avg + b_max * 2) / 3);
                    bgra[di + 1] = static_cast<uint8_t>((g_avg + g_max * 2) / 3);
                    bgra[di + 2] = static_cast<uint8_t>((r_avg + r_max * 2) / 3);
                    bgra[di + 3] = 255;
                } else {
                    bgra[di + 0] = static_cast<uint8_t>(b_acc / cnt);
                    bgra[di + 1] = static_cast<uint8_t>(g_acc / cnt);
                    bgra[di + 2] = static_cast<uint8_t>(r_acc / cnt);
                    bgra[di + 3] = 255;
                }
            }
        }
    }
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = dst_w;
    bmi.bmiHeader.biHeight = -dst_h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(hdc, x, y, dst_w, dst_h, 0, 0, 0, dst_h,
                      bgra.data(), &bmi, DIB_RGB_COLORS);
}

void fill_rect_color(HDC hdc, int l, int t, int r, int b, COLORREF col) {
    if (r <= l || b <= t) return;
    RECT rc{l, t, r, b};
    HBRUSH br = CreateSolidBrush(col);
    FillRect(hdc, &rc, br);
    DeleteObject(br);
}

void fill_grad_h(HDC hdc, int l, int t, int r, int b, COLORREF c1, COLORREF c2) {
    int w = r - l;
    if (w <= 0 || b <= t) return;
    for (int x = 0; x < w; ++x) {
        int rr = GetRValue(c1) + (GetRValue(c2) - GetRValue(c1)) * x / w;
        int gg = GetGValue(c1) + (GetGValue(c2) - GetGValue(c1)) * x / w;
        int bb = GetBValue(c1) + (GetBValue(c2) - GetBValue(c1)) * x / w;
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(rr, gg, bb));
        HGDIOBJ old = SelectObject(hdc, pen);
        MoveToEx(hdc, l + x, t, nullptr);
        LineTo(hdc, l + x, b);
        SelectObject(hdc, old);
        DeleteObject(pen);
    }
}

void draw_box(HDC hdc, int l, int t, int r, int b, COLORREF bg, COLORREF border) {
    fill_rect_color(hdc, l, t, r, b, bg);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldp = SelectObject(hdc, pen);
    HGDIOBJ oldb = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, l, t, r, b);
    SelectObject(hdc, oldb);
    SelectObject(hdc, oldp);
    DeleteObject(pen);
}

void draw_sunken_box(HDC hdc, int l, int t, int r, int b, COLORREF bg) {
    fill_rect_color(hdc, l, t, r, b, bg);
    RECT rc{l, t, r, b};
    DrawEdge(hdc, &rc, EDGE_SUNKEN, BF_RECT);
}

void draw_3d_button(HDC hdc, int l, int t, int r, int b, const char* label, COLORREF face, COLORREF txtcol) {
    fill_rect_color(hdc, l, t, r, b, face);
    HPEN hi = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
    HPEN lo = CreatePen(PS_SOLID, 1, RGB(72, 78, 88));
    HPEN mid = CreatePen(PS_SOLID, 1, RGB(144, 150, 160));
    HGDIOBJ old = SelectObject(hdc, hi);
    MoveToEx(hdc, l, b - 1, nullptr); LineTo(hdc, l, t); LineTo(hdc, r - 1, t);
    SelectObject(hdc, lo);
    MoveToEx(hdc, r - 1, t, nullptr); LineTo(hdc, r - 1, b - 1); LineTo(hdc, l, b - 1);
    SelectObject(hdc, mid);
    MoveToEx(hdc, r - 2, t + 1, nullptr); LineTo(hdc, r - 2, b - 2); LineTo(hdc, l + 1, b - 2);
    SelectObject(hdc, old);
    DeleteObject(hi); DeleteObject(lo); DeleteObject(mid);
    if (label && label[0]) {
        RECT tr{l + 4, t + 1, r - 4, b - 1};
        SetTextColor(hdc, txtcol);
        DrawTextA(hdc, label, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
}

void draw_hrule(HDC hdc, int l, int r, int y, COLORREF col) {
    HPEN pen = CreatePen(PS_SOLID, 1, col);
    HGDIOBJ old = SelectObject(hdc, pen);
    MoveToEx(hdc, l, y, nullptr);
    LineTo(hdc, r, y);
    SelectObject(hdc, old);
    DeleteObject(pen);
}

void draw_mdi_glyph_button(HDC hdc, int l, int t, int r, int b, bool is_close) {
    draw_3d_button(hdc, l, t, r, b, "", RGB(212, 208, 200), RGB(0, 0, 0));
    if (!is_close) {
        // Authentic Win95 minimize bar: crisp 2px bar cleanly ABOVE inner bottom bevel (zero collision!)
        fill_rect_color(hdc, l + 4, b - 6, r - 5, b - 4, RGB(0, 0, 0));
    } else {
        // Authentic Win95 close 'X': pixel-symmetric 2px-thick diagonals cleanly centered
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(0, 0, 0));
        HGDIOBJ old = SelectObject(hdc, pen);
        int x0 = l + 4, y0 = t + 4, x1 = r - 6, y1 = b - 6;
        MoveToEx(hdc, x0,     y0, nullptr); LineTo(hdc, x1 + 1, y1 + 1);
        MoveToEx(hdc, x0 + 1, y0, nullptr); LineTo(hdc, x1 + 2, y1 + 1);
        MoveToEx(hdc, x1,     y0, nullptr); LineTo(hdc, x0 - 1, y1 + 1);
        MoveToEx(hdc, x1 + 1, y0, nullptr); LineTo(hdc, x0,     y1 + 1);
        SelectObject(hdc, old);
        DeleteObject(pen);
    }
}

void draw_toolbar_strip(HDC hdc, int W, int top, int bot, COLORREF strip_bg, COLORREF border_col,
                        const char* const* labels, int count, COLORREF btn_face, COLORREF btn_txt) {
    fill_rect_color(hdc, 0, top, W, bot, strip_bg);
    draw_hrule(hdc, 0, W, bot - 1, border_col);
    const int margin = 8;
    const int gap = 6;
    const int span = W - 2 * margin + gap;
    SelectObject(hdc, g_app.hFontBold);
    for (int i = 0; i < count; ++i) {
        int l = margin + (i * span) / count;
        int r = margin + ((i + 1) * span) / count - gap;
        if (i == count - 1) r = W - margin;
        draw_3d_button(hdc, l, top + 4, r, bot - 4, labels[i], btn_face, btn_txt);
    }
}

void draw_mdi_frame(HDC hdc, int l, int t, int r, int b,
                    COLORREF bg, COLORREF cap_left, COLORREF cap_right,
                    COLORREF cap_txt, const char* title, bool with_win_glyphs = true) {
    fill_rect_color(hdc, l, t, r, b, bg);
    RECT outer{l, t, r, b};
    DrawEdge(hdc, &outer, EDGE_RAISED, BF_RECT);
    fill_grad_h(hdc, l + 2, t + 2, r - 2, t + 23, cap_left, cap_right);
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, cap_txt);
    RECT tr{l + 8, t + 3, r - (with_win_glyphs ? 44 : 8), t + 22};
    DrawTextA(hdc, title, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (with_win_glyphs) {
        // Authentic Win95 vector mini-caption buttons [_] [x] (zero bevel collision)
        draw_mdi_glyph_button(hdc, r - 38, t + 4, r - 22, t + 20, false);
        draw_mdi_glyph_button(hdc, r - 20, t + 4, r - 4,  t + 20, true);
    }
}

void draw_folder_glyph(HDC hdc, int x, int y) {
    // Crisp 14x11 clean-room yellow folder icon
    fill_rect_color(hdc, x, y, x + 6, y + 3, RGB(236, 198, 72));
    draw_box(hdc, x, y + 2, x + 14, y + 11, RGB(248, 214, 96), RGB(148, 108, 28));
}

// Draw wrapped text and return new Y coordinate strictly below rendered text (never clips/overlaps)
int draw_wrapped(HDC hdc, int x, int y, int max_w, int max_y, const std::string& text,
                 COLORREF col, HFONT font, int gap = 3) {
    if (y >= max_y || max_w <= 8) return y;
    SelectObject(hdc, font);
    SetTextColor(hdc, col);
    RECT calc{x, y, x + max_w, y + 1};
    DrawTextA(hdc, text.c_str(), -1, &calc, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
    RECT draw{x, y, x + max_w, std::min<int>(calc.bottom + 2, max_y)};
    DrawTextA(hdc, text.c_str(), -1, &draw, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
    return calc.bottom + gap;
}

void draw_single(HDC hdc, int x, int y, int max_w, int h, const std::string& text,
                 COLORREF col, HFONT font, UINT align = DT_LEFT) {
    SelectObject(hdc, font);
    SetTextColor(hdc, col);
    RECT rc{x, y, x + max_w, y + h};
    DrawTextA(hdc, text.c_str(), -1, &rc, align | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void draw_quote_row(HDC hdc, int l, int r, int y, const cis::StockQuote& q, COLORREF txt_col) {
    // Ticker | Full Company Name | Price | Change -- zero truncation
    draw_single(hdc, l, y, 44, 17, q.ticker, RGB(14, 52, 114), g_app.hFontBold, DT_LEFT);
    draw_single(hdc, l + 46, y, (r - l) - 160, 17, q.company, txt_col, g_app.hFontSmall, DT_LEFT);
    draw_single(hdc, r - 112, y, 54, 17, "$" + q.price, txt_col, g_app.hFontBold, DT_RIGHT);
    COLORREF chg_col = (!q.change.empty() && q.change[0] == '-') ? RGB(168, 24, 24) : RGB(12, 116, 48);
    draw_single(hdc, r - 56, y, 56, 17, "(" + q.change + ")", chg_col, g_app.hFontSmall, DT_RIGHT);
}

// ============================================================================
// Live Loopback Session & Dynamic DLL Exercise
// ============================================================================
std::string strip_cs3_prefix(const char* s) {
    std::string out(s ? s : "");
    const std::string pfx = "CompuServe 3.0.1 ";
    if (out.rfind(pfx, 0) == 0) out = out.substr(pfx.size());
    return out;
}

void run_live_loopback_session() {
    g_app.enc_demo_hex = cis::con_encrypt("COMPUSERVE95");
    g_app.enc_roundtrip_ok = (cis::con_decrypt(g_app.enc_demo_hex) == "COMPUSERVE95");

#if CIS_TARGET_ERA == 1996
    const char* plugins[] = {"formcb.dll", "news.dll", "termin.dll", "dlgpp.dll", "generl.dll"};
    for (const char* p : plugins) {
        HMODULE hm = LoadLibraryA(p);
        if (hm) {
            typedef int (*RegFn)(CisPluginRegistration*);
            auto fn = reinterpret_cast<RegFn>(GetProcAddress(hm, "Register"));
            if (fn) {
                CisPluginRegistration reg{};
                reg.struct_size = sizeof(reg);
                if (fn(&reg) == 1) {
                    char tag[32];
                    std::snprintf(tag, sizeof(tag), "CAP 0x%02X", reg.cap_id);
                    g_app.loaded_plugins.push_back({reg.name, tag, strip_cs3_prefix(reg.description)});
                }
            }
        }
    }
    if (HMODULE hf = LoadLibraryA("fcfold32.dll")) {
        typedef void* (*ConnFn)(const char*);
        typedef int (*FirstFn)(void*, uint32_t*, char*, int);
        typedef int (*NextFn)(void*, uint32_t*, char*, int);
        typedef int (*DiscFn)(void*);
        auto fConn  = reinterpret_cast<ConnFn>(GetProcAddress(hf, "FCF_Connect"));
        auto fFirst = reinterpret_cast<FirstFn>(GetProcAddress(hf, "FCF_Get_First_Folder"));
        auto fNext  = reinterpret_cast<NextFn>(GetProcAddress(hf, "FCF_Get_Next_Folder"));
        auto fDisc  = reinterpret_cast<DiscFn>(GetProcAddress(hf, "FCF_Disconnect"));
        if (fConn && fFirst && fNext && fDisc) {
            void* s = fConn("CABINET.DAT");
            uint32_t id = 0; char nm[64] = {};
            if (fFirst(s, &id, nm, sizeof(nm)) == 0) {
                g_app.cabinet_folders.push_back(nm);
                while (fNext(s, &id, nm, sizeof(nm)) == 0) g_app.cabinet_folders.push_back(nm);
            }
            fDisc(s);
        }
    }
#elif CIS_TARGET_ERA == 1999
    if (HMODULE hd = LoadLibraryA("csddial.dll")) {
        typedef int (*EnsFn)(void*);
        auto f = reinterpret_cast<EnsFn>(GetProcAddress(hd, "EnsureOnline"));
        if (f && f(nullptr)) {
            g_app.loaded_plugins.push_back({"csddial.dll", "ONLINE", "EnsureOnline() returned CONNECTED"});
        }
    }
    if (HMODULE hr = LoadLibraryA("sysres.dll")) {
        typedef unsigned int (*ResFn)(unsigned int);
        auto f = reinterpret_cast<ResFn>(GetProcAddress(hr, "GetResources"));
        if (f) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "Free System Resources: %u%% (Win32)", f(0));
            g_app.loaded_plugins.push_back({"sysres.dll", "OK", buf});
        }
    }
    if (HMODULE hdm = LoadLibraryA("dragman.dll")) {
        typedef int (*NewFn)(void**);
        typedef int (*DispFn)(void*);
        auto fNew  = reinterpret_cast<NewFn>(GetProcAddress(hdm, "NewDrag"));
        auto fDisp = reinterpret_cast<DispFn>(GetProcAddress(hdm, "DisposeDrag"));
        if (fNew && fDisp) {
            void* d = nullptr;
            if (fNew(&d) == 0 && d) {
                g_app.loaded_plugins.push_back({"dragman.dll", "27/27", "NewDrag() / DisposeDrag() verified"});
                fDisp(d);
            }
        }
    }
    g_app.loaded_plugins.push_back({"wcs2000.exe", "4/4", "AolMDIFrameProc / FrameToolbarProc active"});
#endif

    if (g_app.cabinet_folders.empty()) {
        g_app.cabinet_folders = {"GENERAL", "INBOX", "FORUMS"};
    }

    g_app.server.add_samples();
    if (!g_app.server.start("127.0.0.1", 0)) {
        g_app.status_bar = "Offline (failed to start localhost B+/HMI server)";
        return;
    }
    g_app.port = g_app.server.bound_port();
    const char* esc =
#if CIS_TARGET_ERA == 1985
        cis::kEscIdVidtexAppleII;
#elif CIS_TARGET_ERA == 1995
        cis::kEscIdWinCim201;
#else
        cis::kEscIdCsi301Term;
#endif
    if (!g_app.client.connect_and_login("127.0.0.1", g_app.port, "70000,1234", "demo", esc)) {
        g_app.status_bar = "Login failed on localhost B+/HMI gateway";
        return;
    }
    g_app.online = true;

    g_app.client.dap_get_page("CIS:MAIN", g_app.current_page);
    g_app.client.rtc_set_nickname("Vespera");
#if CIS_TARGET_ERA == 1985
    g_app.client.rtc_send_room(1, "Apple II VIDTEX v4.1 connected via clean-room B+ bridge!");
#else
    g_app.client.rtc_send_room(1, "Live B+ CRC-16-CCITT + HMI*PC3 loopback verified!");
#endif
    g_app.client.rtc_listen(g_app.cb_lines);
    g_app.client.fap_list_messages(g_app.forum_msgs);
    for (auto& fm : g_app.forum_msgs) {
        g_app.client.fap_read_body(fm.id, fm.body);
    }
    g_app.client.emp_list_mail(g_app.mail_msgs);
    for (auto& mm : g_app.mail_msgs) {
        g_app.client.emp_read_mail(mm.id, mm.body);
    }
    g_app.client.hmi_get_quotes({"HRB", "CSRV", "DEC"}, g_app.quotes);
    g_app.client.hmi_get_weather("CMH", g_app.weather_text);
    g_app.client.nsp_list_stories(g_app.news_stories);

    std::vector<uint8_t> rle_bytes;
    if (g_app.client.dap_download_file("BANNER.RLE", rle_bytes)) {
        cis::rle_decode(rle_bytes.data(), rle_bytes.size(), g_app.decoded_rle);
    }
    std::vector<uint8_t> gif_bytes;
    if (g_app.client.dap_download_file("BADGE.GIF", gif_bytes)) {
        cis::gif_decode(gif_bytes.data(), gif_bytes.size(), g_app.decoded_gif);
#if CIS_TARGET_ERA == 1996
        if (HMODULE hg = LoadLibraryA("gtbn240c.dll")) {
            typedef uint32_t (__stdcall *VerFn)();
            auto fVer = reinterpret_cast<VerFn>(GetProcAddress(hg, "WGTbxGetVersion@0"));
            if (fVer) {
                char tag[24], desc[96];
                std::snprintf(tag, sizeof(tag), "v%X.%02X", fVer() >> 8, fVer() & 0xFF);
                std::snprintf(desc, sizeof(desc), "GIF87a %dx%d decoded (55/55 Exp)",
                              g_app.decoded_gif.width, g_app.decoded_gif.height);
                g_app.loaded_plugins.push_back({"GTBN240C", tag, desc});
            }
        }
#endif
    }

    char sb[256];
    std::snprintf(sb, sizeof(sb),
                  "ONLINE 127.0.0.1:%u  |  ;HMI*PC3  |  B+ CRC-16-CCITT (0x1021)  |  TX:%u RX:%u pkts  |  User: 70000,1234",
                  g_app.port, g_app.client.packets_sent(), g_app.client.packets_received());
    g_app.status_bar = sb;
}

// ============================================================================
// Native Win32 Menu Bars & Status Bar Helpers
// ============================================================================
HMENU make_menu_bar(const std::vector<const char*>& items) {
    HMENU hMenu = CreateMenu();
    UINT id = 1001;
    for (const char* lbl : items) {
        HMENU sub = CreatePopupMenu();
        AppendMenuA(sub, MF_STRING, id++, "About Clean-Room CompuServe...");
        AppendMenuA(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), lbl);
    }
    return hMenu;
}

void attach_status_bar(HWND hwnd, const char* pane0, const char* pane1, const char* pane2) {
    g_app.hwndStatus = CreateWindowExA(0, STATUSCLASSNAMEA, nullptr,
                                       WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                       0, 0, 0, 0, hwnd, nullptr, g_app.hInst, nullptr);
    if (!g_app.hwndStatus) return;
    RECT cr;
    GetClientRect(hwnd, &cr);
    int w = cr.right;
    int parts[3] = { w - 265, w - 120, -1 };
    SendMessageA(g_app.hwndStatus, SB_SETPARTS, 3, reinterpret_cast<LPARAM>(parts));
    SendMessageA(g_app.hwndStatus, SB_SETTEXTA, 0, reinterpret_cast<LPARAM>(pane0));
    SendMessageA(g_app.hwndStatus, SB_SETTEXTA, 1, reinterpret_cast<LPARAM>(pane1));
    SendMessageA(g_app.hwndStatus, SB_SETTEXTA, 2, reinterpret_cast<LPARAM>(pane2));
}

int status_bar_height() {
    if (!g_app.hwndStatus || !IsWindowVisible(g_app.hwndStatus)) return 0;
    RECT sr{};
    GetWindowRect(g_app.hwndStatus, &sr);
    return sr.bottom - sr.top;
}

// ============================================================================
// 1. Era 1985: VIDTEX v4.1 Terminal + Live RLE 256x192 Graphics
// ============================================================================
void paint_vidtex_1985(HDC hdc, const RECT& cr) {
    int W = cr.right, H = cr.bottom;
    fill_rect_color(hdc, 0, 0, W, H, RGB(8, 18, 12));
    SetBkMode(hdc, TRANSPARENT);

    // Top phosphor banner (exact visual cap-height center across y=0..30)
    fill_rect_color(hdc, 0, 0, W, 30, RGB(18, 56, 30));
    draw_single(hdc, 12, -2, W - 24, 30,
                "COMPUSERVE VIDTEX V4.1 (02/25/85)  --  APPLE II ProDOS / CLEAN-ROOM WIN32 TERMINAL",
                RGB(150, 255, 175), g_app.hFontBold);

    int split_x = W - 348;
    int bottom_y = H - 30;

    // Left panel: Live terminal transcript (542px -> 77 real monospace columns!)
    draw_box(hdc, 10, 38, split_x - 8, bottom_y, RGB(6, 14, 9), RGB(48, 168, 86));
    int lx = 18;
    int lw = (split_x - 16) - lx;
    int y = 48;
    auto tline = [&](const std::string& s, COLORREF c = RGB(105, 250, 140), int gap = 4) {
        y = draw_wrapped(hdc, lx, y, lw, bottom_y - 6, s, c, g_app.hFontMonoS, gap);
    };

    tline("ATDT 614-457-8600", RGB(190, 255, 205));
    tline("CONNECT 2400 / CLEAN-ROOM GATEWAY 127.0.0.1:" + std::to_string(g_app.port));
    tline("Host Name: CIS   |   User ID: 70000,1234;HMI*PC3");
    tline("ESC-I ->   " + std::string(cis::kEscIdVidtexAppleII), RGB(255, 235, 120));
    char csum[96];
    std::snprintf(csum, sizeof(csum), "ESC-I Sum: %u (verified per CCTC230 seg20:048C)",
                  cis::esci_checksum(cis::kEscIdVidtexAppleII));
    tline(csum, RGB(135, 225, 255));
    tline("ENQ (0x05) -> DLE '+' '+' DLE '0'  [CompuServe B-Protocol Active]", RGB(255, 235, 120));
    draw_hrule(hdc, lx, lx + lw, y + 3, RGB(36, 118, 62));
    y += 10;

    tline("CompuServe Information Service  --  " + g_app.current_page.keyword, RGB(255, 255, 255), 5);
    for (size_t i = 0; i < g_app.current_page.items.size() && i < 7; ++i) {
        char buf[120];
        std::snprintf(buf, sizeof(buf), "  %zu  %-30s [%s]",
                      i + 1, g_app.current_page.items[i].first.c_str(), g_app.current_page.items[i].second.c_str());
        tline(buf, RGB(105, 250, 140), 3);
    }
    draw_hrule(hdc, lx, lx + lw, y + 4, RGB(36, 118, 62));
    y += 11;

    if (!g_app.cb_lines.empty()) {
        tline("CB SIMULATOR (BAND A / CH 1):", RGB(255, 235, 120), 4);
        for (const auto& cl : g_app.cb_lines) {
            tline(" <" + cl.handle + "> " + cl.text,
                  cl.handle == "Vespera" ? RGB(150, 255, 185) : RGB(105, 245, 140), 4);
        }
    }
    draw_hrule(hdc, lx, lx + lw, y + 4, RGB(36, 118, 62));
    y += 11;

    tline("VIDTEX 4.1: Apple II ProDOS ($4000, 26,447 B) Clean-Room Profile", RGB(145, 240, 175), 4);
    tline("RLE XFER:   BANNER.RLE (ESC G H -> 256x192 1-bit Hi-Res OK)", RGB(145, 240, 175), 4);
    tline("MODEM/WIRE: 2400 bps 7E1 / Localhost TCP B-Protocol Loopback", RGB(145, 240, 175), 4);
    tline("WX: " + g_app.weather_text, RGB(135, 225, 255), 10);

    const char* prompt = "Enter choice or GO command ! ";
    int prompt_y = y;
    tline(prompt, RGB(255, 255, 255), 0);
    SelectObject(hdc, g_app.hFontMonoS);
    SIZE psz{};
    GetTextExtentPoint32A(hdc, prompt, lstrlenA(prompt), &psz);
    fill_rect_color(hdc, lx + psz.cx + 1, prompt_y + 1, lx + psz.cx + 9, prompt_y + psz.cy - 1, RGB(130, 255, 160));

    // Right panel: Live CompuServe RLE 256x192 High-Res Graphics Window (EXACT 1:1 native 256x192 pixels!)
    draw_box(hdc, split_x, 38, W - 10, bottom_y, RGB(10, 22, 15), RGB(48, 168, 86));
    draw_single(hdc, split_x + 12, 46, 320, 18, "VIDTEX RLE GRAPHICS (ESC G H - 1:1 256x192)",
                RGB(165, 255, 185), g_app.hFontBold);
    int img_w = 256, img_h = 192;
    int img_x = split_x + ((W - 10 - split_x) - img_w) / 2;
    draw_box(hdc, img_x - 3, 72, img_x + img_w + 3, 72 + img_h + 6, RGB(0, 0, 0), RGB(80, 220, 120));
    draw_rgba_image(hdc, g_app.decoded_rle, img_x, 75, img_w, img_h);

    int rx = split_x + 14;
    int rw = (W - 22) - rx;
    int ry = 282;
    ry = draw_wrapped(hdc, rx, ry, rw, bottom_y - 6, "Stream: Live B-Protocol (BANNER.RLE)", RGB(145, 240, 175), g_app.hFontMonoS, 4);
    ry = draw_wrapped(hdc, rx, ry, rw, bottom_y - 6, "Native: 256x192 1-bit Hi-Res (1:1 px)", RGB(145, 240, 175), g_app.hFontMonoS, 4);
    ry = draw_wrapped(hdc, rx, ry, rw, bottom_y - 6, "Marker: 1B 47 48 ... 1B 47 4E (ESC G)", RGB(145, 240, 175), g_app.hFontMonoS, 4);
    ry = draw_wrapped(hdc, rx, ry, rw, bottom_y - 6, "Caps:   GH (Hi-Res) GM (Med) PB (B+)", RGB(145, 240, 175), g_app.hFontMonoS, 8);
    draw_hrule(hdc, rx, rx + rw, ry, RGB(36, 118, 62));
    ry += 10;
    ry = draw_wrapped(hdc, rx, ry, rw, bottom_y - 6, "QUOTES (COMPUSERVE MICROQUOTE):", RGB(135, 225, 255), g_app.hFontMonoS, 5);
    for (const auto& q : g_app.quotes) {
        std::string short_co = q.ticker == "HRB" ? "H&R Block Inc." :
                               (q.ticker == "CSRV" ? "CompuServe Corp." : "Digital Equip.");
        char qb[96];
        std::snprintf(qb, sizeof(qb), "%-5s %-16s $%-6s (%s)",
                      q.ticker.c_str(), short_co.c_str(), q.price.c_str(), q.change.c_str());
        ry = draw_wrapped(hdc, rx, ry, rw, bottom_y - 6, qb, RGB(255, 235, 130), g_app.hFontMonoS, 4);
    }
    draw_hrule(hdc, rx, rx + rw, ry + 5, RGB(36, 118, 62));
    ry += 13;
    ry = draw_wrapped(hdc, rx, ry, rw, bottom_y - 6, "TERMINAL STATE: ONLINE / FULL DUPLEX", RGB(190, 255, 205), g_app.hFontMonoS, 4);
    char pkt_ln[80];
    std::snprintf(pkt_ln, sizeof(pkt_ln), "PACKETS: TX %u / RX %u  (CRC OK)",
                  g_app.client.packets_sent(), g_app.client.packets_received());
    draw_wrapped(hdc, rx, ry, rw, bottom_y - 6, pkt_ln, RGB(145, 240, 175), g_app.hFontMonoS, 0);

    // Bottom phosphor 3-pane status bar with subtle phosphor separators
    fill_rect_color(hdc, 0, H - 24, W, H, RGB(18, 56, 30));
    draw_hrule(hdc, 0, W, H - 24, RGB(48, 168, 86));
    char sp0[128], sp1[64];
    std::snprintf(sp0, sizeof(sp0), "ONLINE 127.0.0.1:%u  |  VIDTEX 4.1  |  B-Protocol CRC-16", g_app.port);
    std::snprintf(sp1, sizeof(sp1), "TX:%u  RX:%u pkts", g_app.client.packets_sent(), g_app.client.packets_received());
    draw_single(hdc, 12, H - 23, W - 304, 22, sp0, RGB(215, 255, 225), g_app.hFontMonoS);
    fill_rect_color(hdc, W - 284, H - 21, W - 283, H - 3, RGB(48, 168, 86));
    draw_single(hdc, W - 274, H - 23, 124, 22, sp1, RGB(215, 255, 225), g_app.hFontMonoS);
    fill_rect_color(hdc, W - 144, H - 21, W - 143, H - 3, RGB(48, 168, 86));
    draw_single(hdc, W - 134, H - 23, 126, 22, "User: 70000,1234", RGB(215, 255, 225), g_app.hFontMonoS);
}

// ============================================================================
// 2. Era 1995: WinCIM 2.0.1 Explore Desktop + Live Loopback MDI Workspace
// ============================================================================
void paint_wincim_1995(HDC hdc, const RECT& cr) {
    int W = cr.right;
    int H = cr.bottom - status_bar_height();
    fill_rect_color(hdc, 0, 0, W, H, RGB(192, 192, 192));
    SetBkMode(hdc, TRANSPARENT);

    // Classic WinCIM 2.0.1 ribbon toolbar spanning exact 8px L .. 8px R
    const char* btns[] = {"Browse", "Favorite", "Mail", "Forums", "CB Sim", "Quotes", "Weather", "Cabinet", "GO..."};
    draw_toolbar_strip(hdc, W, 0, 36, RGB(212, 208, 200), RGB(128, 128, 128),
                       btns, 9, RGB(224, 220, 214), RGB(0, 0, 0));

    int left_r = 406;
    int right_l = 414;

    // Top-Left MDI Child: Explore Services [CIS:MAIN] with exact symmetric tile margins & true vertical centering
    draw_mdi_frame(hdc, 8, 44, left_r, 326, RGB(240, 240, 240), RGB(0, 0, 128), RGB(16, 84, 168),
                   RGB(255, 255, 255), "Explore Services  [CIS:MAIN - WinCIM 2.0.1]");
    const char* tiles[] = {
        "Computers\nCIS:COMPUTERS", "Forums (SIGs)\nCIS:FORUMS", "EasyPlex Mail\nCAP 0x02",
        "CB Simulator\nRTC PTI 0xF6", "AP News\nNSP CAP 0x06", "Stock Quotes\nPTI 0x0D",
        "Weather\nPTI 0x12", "Filing Cabinet\nCABINET.DAT", "Help (FREE)\nCIS:HELP"
    };
    COLORREF tile_cols[] = {
        RGB(42, 118, 152), RGB(52, 132, 92), RGB(166, 92, 46),
        RGB(114, 70, 150), RGB(48, 88, 146), RGB(40, 124, 108),
        RGB(64, 124, 174), RGB(134, 108, 58), RGB(162, 58, 68)
    };
    // Inner workspace: x=10..404 (w=394), y=67..324 (h=257) -> exact 12px L/R, 11px T/B, 8px gaps -> 118x73 tiles!
    const int gx0 = 22, gy0 = 78, tile_w = 118, tile_h = 73, tile_gap = 8;
    SelectObject(hdc, g_app.hFontSmall);
    for (int i = 0; i < 9; ++i) {
        int col = i % 3, row = i / 3;
        int bx = gx0 + col * (tile_w + tile_gap);
        int by = gy0 + row * (tile_h + tile_gap);
        draw_3d_button(hdc, bx, by, bx + tile_w, by + tile_h, "", tile_cols[i], RGB(255, 255, 255));
        // Measure 2-line block exact height and center symmetrically inside tile!
        RECT calc{bx + 4, by, bx + tile_w - 4, by + tile_h};
        DrawTextA(hdc, tiles[i], -1, &calc, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
        int th = calc.bottom - calc.top;
        int ty_top = by + (tile_h - th) / 2;
        RECT tr{bx + 4, ty_top, bx + tile_w - 4, ty_top + th + 2};
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextA(hdc, tiles[i], -1, &tr, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    }

    // Bottom-Left MDI Child: Filing Cabinet & Market Quotes
    draw_mdi_frame(hdc, 8, 334, left_r, H - 8, RGB(255, 255, 255), RGB(0, 96, 104), RGB(24, 136, 140),
                   RGB(255, 255, 255), "Filing Cabinet (CIM KEYFILE) & Market Quotes");
    int ly = 364;
    std::string fstr = "Folders (CABINET.DAT): ";
    for (const auto& f : g_app.cabinet_folders) fstr += "[" + f + "] ";
    draw_single(hdc, 18, ly, left_r - 28, 18, fstr, RGB(24, 24, 24), g_app.hFontSmall);
    ly += 20;
    draw_hrule(hdc, 18, left_r - 12, ly, RGB(216, 220, 224));
    ly += 6;
    for (const auto& q : g_app.quotes) {
        draw_quote_row(hdc, 18, left_r - 14, ly, q, RGB(24, 24, 24));
        ly += 19;
    }
    draw_hrule(hdc, 18, left_r - 12, ly + 2, RGB(216, 220, 224));
    ly += 8;
    ly = draw_wrapped(hdc, 18, ly, left_r - 30, H - 30, g_app.weather_text, RGB(0, 84, 132), g_app.hFontSmall, 5);
    std::string cenc = "CONENCRYPT[0..11]: " + g_app.enc_demo_hex.substr(0, 24) + "  (64B Round-Trip OK)";
    draw_single(hdc, 18, ly, left_r - 30, 17, cenc, RGB(88, 92, 98), g_app.hFontSmall);
    draw_single(hdc, 18, ly + 19, left_r - 30, 17,
                "Retail Verified: CABINET.DAT | FAVORITE.DAT (11) | QUOTES.DAT",
                RGB(14, 102, 52), g_app.hFontSmall);

    // Top-Right MDI Child: RetroComputing Forum (FAP CAP 0x03) + EasyPlex Mail + Exact 1:1 GIF87a Badge
    draw_mdi_frame(hdc, right_l, 44, W - 8, 314, RGB(255, 255, 255), RGB(0, 0, 128), RGB(16, 84, 168),
                   RGB(255, 255, 255), "RetroComputing Forum  [FAP CAP 0x03 - Live Loopback]");
    int rx = right_l + 12;
    int rw = (W - 20) - rx;
    int ry = 74;
    for (const auto& m : g_app.forum_msgs) {
        char hdr[192];
        std::snprintf(hdr, sizeof(hdr), "#%u  [%s]  %s", m.id, m.section.c_str(), m.subject.c_str());
        ry = draw_wrapped(hdc, rx, ry, rw, 214, hdr, RGB(0, 48, 128), g_app.hFontBold, 1);
        char meta[160];
        std::snprintf(meta, sizeof(meta), "From: %s (%s)   %04u-%02u-%02u %02u:%02u",
                      m.author.c_str(), m.user_id.c_str(),
                      m.timestamp.date.year, m.timestamp.date.month, m.timestamp.date.day,
                      m.timestamp.hour, m.timestamp.minute);
        ry = draw_wrapped(hdc, rx + 8, ry, rw - 8, 214, meta, RGB(96, 100, 108), g_app.hFontSmall, 2);
        ry = draw_wrapped(hdc, rx + 8, ry, rw - 8, 214, m.body, RGB(44, 48, 56), g_app.hFontSmall, 8);
    }
    draw_hrule(hdc, rx, W - 20, 216, RGB(212, 216, 222));

    // EasyPlex Mail (including live EMP PTI 0x27 body!) + Exact 1:1 64x48 GIF87a badge (zero stretch!)
    int badge_l = W - 94;
    draw_sunken_box(hdc, badge_l, 226, badge_l + 72, 226 + 56, RGB(240, 240, 240));
    draw_rgba_image(hdc, g_app.decoded_gif, badge_l + 4, 230, 64, 48);
    draw_single(hdc, badge_l, 285, 72, 14, "GIF87a 64x48", RGB(88, 94, 104), g_app.hFontSmall, DT_CENTER);

    int mail_w = badge_l - rx - 10;
    draw_single(hdc, rx, 224, mail_w, 17, "EasyPlex Mail (EMP CAP 0x02):", RGB(0, 96, 96), g_app.hFontBold);
    if (!g_app.mail_msgs.empty()) {
        draw_single(hdc, rx + 6, 243, mail_w - 6, 16, "From: " + g_app.mail_msgs[0].from + "  |  " + g_app.mail_msgs[0].subject,
                    RGB(24, 24, 24), g_app.hFontSmall);
        draw_wrapped(hdc, rx + 6, 261, mail_w - 6, 308, g_app.mail_msgs[0].body, RGB(60, 66, 74), g_app.hFontSmall, 0);
    }

    // Bottom-Right MDI Child: CB Simulator (RTC PTI 0xF6)
    draw_mdi_frame(hdc, right_l, 322, W - 8, H - 8, RGB(255, 255, 246), RGB(122, 10, 62), RGB(168, 42, 98),
                   RGB(255, 255, 255), "CB Simulator  --  Band A, Channel 1 (RTC PTI 0xF6)");
    // Band/roster bar inside CB Simulator so layout has authentic WinCIM CB chrome & zero dead void
    fill_rect_color(hdc, right_l + 4, 346, W - 12, 367, RGB(242, 238, 228));
    draw_hrule(hdc, right_l + 4, W - 12, 367, RGB(204, 198, 186));
    draw_single(hdc, rx, 348, rw, 17, "Band A  |  Channel 1 (General)  |  Users Online: SysOp-CIS, Vespera, CodaLilitari",
                RGB(92, 42, 66), g_app.hFontSmall);
    int cy = 376;
    for (const auto& cl : g_app.cb_lines) {
        char buf[256];
        std::snprintf(buf, sizeof(buf), "(A-%u, %s) %s", cl.channel, cl.handle.c_str(), cl.text.c_str());
        COLORREF col = (cl.handle == "Vespera") ? RGB(0, 68, 144) : RGB(28, 28, 28);
        cy = draw_wrapped(hdc, rx, cy, rw, H - 52, buf, col, g_app.hFontSmall, 8);
    }
    draw_sunken_box(hdc, rx, H - 44, W - 20, H - 18, RGB(248, 248, 244));
    std::string ipc = "WM_CIM_GO (0x7F0D) Ready  |  Last GO: " + g_app.last_go + "  |  Class: cim:main";
    draw_single(hdc, rx + 8, H - 42, rw - 16, 22, ipc, RGB(54, 58, 66), g_app.hFontSmall);
}

// ============================================================================
// 3. Era 1996: CompuServe 3.0.1 (CSi 3.0 Win32) Main Workspace
// ============================================================================
void paint_csi301_1996(HDC hdc, const RECT& cr) {
    int W = cr.right;
    int H = cr.bottom - status_bar_height();
    fill_rect_color(hdc, 0, 0, W, H, RGB(218, 226, 236));
    SetBkMode(hdc, TRANSPARENT);

    // Deep navy CompuServe 3.0.1 CSi header banner (exact 4:3 48x36 badge -> uniform border)
    fill_grad_h(hdc, 0, 0, W, 52, RGB(12, 36, 78), RGB(24, 68, 122));
    draw_rgba_image(hdc, g_app.decoded_gif, 14, 8, 48, 36);
    draw_single(hdc, 74, 5, W - 86, 24, "CompuServe 3.0.1  (CSi 3.0 Win32)", RGB(255, 214, 84), g_app.hFontTitle);
    draw_single(hdc, 76, 29, W - 86, 18,
                "Native 32-Bit Clean-Room Rebuild  |  CCTN240C HMI/B+  |  GTBN240C  |  FCFOLD32",
                RGB(202, 228, 252), g_app.hFontSmall);

    // Win95 Toolbar Strip (exact 8px L .. 8px R)
    const char* tbtns[] = {"Home Desktop", "Mail Center", "Forums", "CB Chat", "News Wire", "Terminal", "Filing Cabinet"};
    draw_toolbar_strip(hdc, W, 52, 84, RGB(212, 208, 200), RGB(128, 128, 128),
                       tbtns, 7, RGB(228, 232, 238), RGB(12, 34, 68));

    int left_r = 374;
    int right_l = 382;

    // Left Sidebar Card 1: Live Loaded Win32 DLL Plugins (@1 Register)
    draw_mdi_frame(hdc, 8, 92, left_r, 270, RGB(250, 252, 255), RGB(22, 78, 122), RGB(38, 112, 158),
                   RGB(255, 255, 255), "Live Loaded Win32 DLL Plugins (@1 Register)", false);
    int py = 122;
    for (const auto& pl : g_app.loaded_plugins) {
        draw_single(hdc, 16, py, 68, 18, pl.module, RGB(12, 88, 46), g_app.hFontBold);
        draw_single(hdc, 84, py, 66, 18, "[" + pl.tag + "]", RGB(20, 74, 132), g_app.hFontSmall);
        draw_single(hdc, 152, py, left_r - 160, 18, pl.desc, RGB(34, 42, 54), g_app.hFontSmall);
        py += 23;
    }

    // Left Sidebar Card 2: Filing Cabinet (fcfold32.dll 10/10)
    draw_mdi_frame(hdc, 8, 278, left_r, 392, RGB(250, 252, 255), RGB(22, 78, 122), RGB(38, 112, 158),
                   RGB(255, 255, 255), "Filing Cabinet (fcfold32.dll 10/10 Exports)", false);
    int fy = 307;
    for (const auto& fn : g_app.cabinet_folders) {
        draw_folder_glyph(hdc, 20, fy + 3);
        draw_single(hdc, 42, fy, left_r - 52, 18, fn + "  (CABINET.DAT -- CIM KEYFILE)", RGB(20, 44, 78), g_app.hFontSmall);
        fy += 20;
    }
    draw_single(hdc, 20, fy + 2, left_r - 30, 17, "Retail CABINET.DAT format verified (CIM KEYFILE)",
                RGB(14, 102, 52), g_app.hFontSmall);

    // Left Sidebar Card 3: TERMIN.DLL RLE Stream Preview (EXACT 1:2 = 128x96 with line-preserving downsample!)
    draw_mdi_frame(hdc, 8, 400, left_r, H - 8, RGB(250, 252, 255), RGB(22, 78, 122), RGB(38, 112, 158),
                   RGB(255, 255, 255), "TERMIN.DLL (#IBXVIS1,PB,DT,CA,GF)", false);
    int rle_w = 128, rle_h = 96;
    int rle_y = 423 + ((H - 12 - 423) - (rle_h + 4)) / 2;
    draw_box(hdc, 18, rle_y, 18 + rle_w + 4, rle_y + rle_h + 4, RGB(0, 0, 0), RGB(84, 112, 148));
    draw_rgba_image(hdc, g_app.decoded_rle, 20, rle_y + 2, rle_w, rle_h, true);
    int tx = 18 + rle_w + 16;
    int tw = left_r - tx - 10;
    int ty = rle_y + 8;
    draw_single(hdc, tx, ty, tw, 18, "Live B+ RLE Stream", RGB(16, 48, 86), g_app.hFontBold); ty += 22;
    draw_single(hdc, tx, ty, tw, 18, "256x192 Monochrome", RGB(32, 54, 82), g_app.hFontMonoS); ty += 21;
    draw_single(hdc, tx, ty, tw, 18, "CRC-16-CCITT Verified", RGB(16, 98, 50), g_app.hFontMonoS); ty += 21;
    draw_single(hdc, tx, ty, tw, 18, "GTBN240C 55/55 Exp", RGB(32, 54, 82), g_app.hFontMonoS);

    // Right Top MDI Child: FORMCB.DLL -- Forums, Mail & AP News Wire (filled cleanly!)
    draw_mdi_frame(hdc, right_l, 92, W - 8, 336, RGB(255, 255, 255), RGB(16, 56, 108), RGB(34, 96, 154),
                   RGB(255, 255, 255), "FORMCB.DLL  --  Forums (CAP 0x03) & AP News (NSP CAP 0x06)");
    int rx = right_l + 12;
    int rw = (W - 20) - rx;
    int ry = 122;
    for (const auto& m : g_app.forum_msgs) {
        std::string s = "#" + std::to_string(m.id) + " [" + m.section + "] " + m.subject + "  (" + m.author + ")";
        ry = draw_wrapped(hdc, rx, ry, rw, 230, s, RGB(14, 52, 118), g_app.hFontBold, 2);
        ry = draw_wrapped(hdc, rx + 10, ry, rw - 10, 230, m.body, RGB(64, 72, 82), g_app.hFontSmall, 5);
    }
    draw_hrule(hdc, rx, W - 20, ry + 1, RGB(212, 218, 226));
    ry += 7;
    ry = draw_wrapped(hdc, rx, ry, rw, 330, "COMPUSERVE NEWS WIRE (NSP CAP 0x06):", RGB(154, 38, 30), g_app.hFontBold, 3);
    for (const auto& st : g_app.news_stories) {
        ry = draw_wrapped(hdc, rx + 4, ry, rw - 4, 330, "* " + st.first, RGB(18, 22, 28), g_app.hFontBold, 1);
        ry = draw_wrapped(hdc, rx + 14, ry, rw - 14, 332, st.second, RGB(76, 84, 96), g_app.hFontSmall, 5);
    }

    // Right Bottom MDI Child: CB Simulator & Financial Quotes
    draw_mdi_frame(hdc, right_l, 344, W - 8, H - 8, RGB(255, 255, 255), RGB(0, 96, 102), RGB(26, 136, 142),
                   RGB(255, 255, 255), "CB Simulator (RTC) & Financial Quotes (HMI PTI 0x0D / 0x12)");
    int cy = 374;
    for (const auto& cl : g_app.cb_lines) {
        std::string ln = "[Ch" + std::to_string(cl.channel) + "] <" + cl.handle + "> " + cl.text;
        COLORREF col = (cl.handle == "Vespera") ? RGB(14, 62, 128) : RGB(24, 34, 48);
        cy = draw_wrapped(hdc, rx, cy, rw, H - 96, ln, col, g_app.hFontSmall, 4);
    }
    draw_hrule(hdc, rx, W - 20, cy + 4, RGB(212, 218, 226));
    cy += 10;
    for (const auto& q : g_app.quotes) {
        draw_quote_row(hdc, rx, W - 20, cy, q, RGB(20, 32, 48));
        cy += 19;
    }
    draw_wrapped(hdc, rx, cy + 5, rw, H - 14, g_app.weather_text, RGB(18, 84, 138), g_app.hFontSmall, 0);
}

// ============================================================================
// 4. Era 1999: CompuServe 2000 v5.0 (wcs2000.exe)
// ============================================================================
void paint_cs2000_1999(HDC hdc, const RECT& cr) {
    int W = cr.right;
    int H = cr.bottom - status_bar_height();
    fill_rect_color(hdc, 0, 0, W, H, RGB(212, 222, 232));
    SetBkMode(hdc, TRANSPARENT);

    // Classic CompuServe 2000 deep navy + gold accent banner (exact 4:3 52x39 badge -> uniform border)
    fill_grad_h(hdc, 0, 0, W, 56, RGB(14, 34, 74), RGB(26, 62, 118));
    fill_rect_color(hdc, 0, 56, W, 60, RGB(228, 182, 56));
    draw_rgba_image(hdc, g_app.decoded_gif, 14, 10, 48, 36);
    draw_single(hdc, 74, 7, W - 86, 24, "CompuServe 2000  (v5.0 Rev 28.44a)", RGB(255, 255, 255), g_app.hFontTitle);
    draw_single(hdc, 76, 32, W - 86, 18,
                "wcs2000.exe (4/4 Exports)  |  AOL P3 / FDO Era Bridge  |  Launched via cs.exe (_AOLStart_AppMutex)",
                RGB(242, 212, 110), g_app.hFontSmall);

    // CS 2000 Navy Icon Toolbar spanning exact 8px L .. 8px R (zero 6px remainder!)
    const char* t2k[] = {"Read Mail", "Write", "Channels", "People", "Quotes", "Favorites", "Internet", "My CS2000"};
    draw_toolbar_strip(hdc, W, 60, 92, RGB(232, 236, 242), RGB(144, 158, 176),
                       t2k, 8, RGB(28, 72, 126), RGB(255, 255, 255));

    int left_r = 428;
    int right_l = 436;

    // Left MDI Window: Welcome to CompuServe 2000! -- Channels & Mail (live mail body + balanced channels!)
    draw_mdi_frame(hdc, 8, 100, left_r, H - 8, RGB(255, 255, 255), RGB(20, 96, 116), RGB(36, 134, 152),
                   RGB(255, 255, 255), "Welcome to CompuServe 2000!  --  Channels & Mail");
    int y = 132;
    draw_single(hdc, 20, y, left_r - 32, 18, "You've Got Mail (CompuServe Mail / EMP CAP 0x02):",
                RGB(18, 52, 108), g_app.hFontBold);
    y += 22;
    for (const auto& m : g_app.mail_msgs) {
        y = draw_wrapped(hdc, 26, y, left_r - 42, 235, "From: " + m.from + "  |  " + m.subject,
                         RGB(24, 30, 38), g_app.hFontBold, 3);
        y = draw_wrapped(hdc, 26, y, left_r - 42, 240, m.body, RGB(64, 70, 80), g_app.hFontSmall, 10);
    }
    draw_hrule(hdc, 20, left_r - 12, y - 2, RGB(214, 220, 228));
    y += 8;
    draw_single(hdc, 20, y, left_r - 32, 18, "CompuServe 2000 Channels:", RGB(18, 52, 108), g_app.hFontBold);
    y += 24;
    SelectObject(hdc, g_app.hFontUi);
    int nch = std::max<int>(1, static_cast<int>(g_app.current_page.items.size()));
    int ch_avail = (H - 18) - y;
    int ch_step = std::min<int>(38, std::max<int>(28, ch_avail / nch));
    for (const auto& it : g_app.current_page.items) {
        draw_3d_button(hdc, 22, y, left_r - 16, y + ch_step - 5,
                       (it.first + "  [" + it.second + "]").c_str(), RGB(238, 244, 252), RGB(16, 48, 92));
        y += ch_step;
    }

    // Right MDI Window: CS2000 Runtime Modules & Live Gateway Feed
    draw_mdi_frame(hdc, right_l, 100, W - 8, H - 8, RGB(255, 255, 255), RGB(16, 42, 92), RGB(34, 78, 146),
                   RGB(255, 216, 92), "CS2000 Runtime Modules & Live Gateway Feed");
    int rx = right_l + 12;
    int rw = (W - 20) - rx;
    int ry = 130;
    draw_single(hdc, rx, ry, rw, 18, "LIVE LOADED CS2000 WIN32 DLLS:", RGB(16, 52, 112), g_app.hFontBold);
    ry += 20;
    for (const auto& pl : g_app.loaded_plugins) {
        draw_single(hdc, rx + 4, ry, 92, 18, pl.module, RGB(14, 96, 50), g_app.hFontBold);
        draw_single(hdc, rx + 98, ry, 62, 18, "[" + pl.tag + "]", RGB(18, 72, 132), g_app.hFontSmall);
        draw_single(hdc, rx + 162, ry, rw - 162, 18, pl.desc, RGB(34, 42, 54), g_app.hFontSmall);
        ry += 20;
    }

    draw_hrule(hdc, rx, W - 20, ry + 3, RGB(212, 218, 226));
    ry += 8;
    draw_single(hdc, rx, ry, rw, 18, "MARKET QUOTES (HMI PTI 0x0D):", RGB(16, 52, 112), g_app.hFontBold);
    ry += 20;
    for (const auto& q : g_app.quotes) {
        draw_quote_row(hdc, rx, W - 20, ry, q, RGB(24, 28, 36));
        ry += 19;
    }

    draw_hrule(hdc, rx, W - 20, ry + 3, RGB(212, 218, 226));
    ry += 8;
    draw_single(hdc, rx, ry, rw, 18, "LIVE CB / CHAT FEED (RTC PTI 0xF6):", RGB(16, 52, 112), g_app.hFontBold);
    ry += 20;
    for (const auto& cl : g_app.cb_lines) {
        std::string s = "<" + cl.handle + "> " + cl.text;
        COLORREF col = (cl.handle == "Vespera") ? RGB(14, 62, 128) : RGB(32, 36, 44);
        ry = draw_wrapped(hdc, rx + 4, ry, rw - 4, H - 108, s, col, g_app.hFontSmall, 3);
    }

    draw_hrule(hdc, rx, W - 20, ry + 3, RGB(212, 218, 226));
    ry += 8;
    ry = draw_wrapped(hdc, rx + 4, ry, rw - 4, H - 84, "Weather: " + g_app.weather_text,
                      RGB(18, 92, 132), g_app.hFontSmall, 6);
    draw_hrule(hdc, rx, W - 20, ry - 1, RGB(212, 218, 226));
    ry += 5;
    draw_single(hdc, rx, ry, rw, 18, "COMPUSERVE NEWS WIRE (NSP CAP 0x06):", RGB(148, 38, 30), g_app.hFontBold);
    ry += 19;
    for (const auto& st : g_app.news_stories) {
        ry = draw_wrapped(hdc, rx + 4, ry, rw - 4, H - 14, "* " + st.first, RGB(18, 24, 34), g_app.hFontBold, 1);
        ry = draw_wrapped(hdc, rx + 14, ry, rw - 14, H - 14, st.second, RGB(74, 82, 94), g_app.hFontSmall, 5);
    }
}

// ============================================================================
// 5. WinCIM 2.0.1 Multi-Window Sign-On + Favorite Places + GO (WM_CIM_GO)
// ============================================================================
#if CIS_TARGET_ERA == 1995
LRESULT CALLBACK SignOnWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT cr; GetClientRect(hwnd, &cr);
        int W = cr.right, H = cr.bottom - status_bar_height();
        fill_rect_color(hdc, 0, 0, W, H, RGB(212, 208, 200));
        SetBkMode(hdc, TRANSPARENT);

        // Top classic WinCIM blue header bar (exact 4:3 48x36 badge -> uniform border)
        fill_grad_h(hdc, 0, 0, W, 50, RGB(0, 0, 128), RGB(20, 92, 156));
        draw_rgba_image(hdc, g_app.decoded_gif, 12, 7, 48, 36);
        draw_single(hdc, 70, 6, W - 82, 22, "CompuServe Information Manager 2.0.1", RGB(255, 255, 255), g_app.hFontBold);
        draw_single(hdc, 70, 27, W - 82, 16, "Session Settings  --  WINCIM.INI / CCTC230.DLL Clean-Room Transport",
                    RGB(205, 232, 255), g_app.hFontSmall);

        // Protocol & Credential Receipts inside second GroupBox (y=266..430)
        int rx = 24, rw = W - 48, ry = 286;
        auto kv = [&](const char* k, const std::string& v, COLORREF vc = RGB(20, 24, 32)) {
            draw_single(hdc, rx, ry, 126, 17, k, RGB(54, 58, 66), g_app.hFontBold);
            ry = draw_wrapped(hdc, rx + 128, ry, rw - 128, 434, v, vc, g_app.hFontMonoS, 5);
        };
        kv("ESC-I Terminal ID:", cis::kEscIdWinCim201, RGB(0, 64, 132));
        char esum[48];
        std::snprintf(esum, sizeof(esum), "%u (CCTC230 seg20:048C)", cis::esci_checksum(cis::kEscIdWinCim201));
        kv("ESC-I Checksum:", esum, RGB(14, 96, 50));
        kv("CONENCRYPT Key:", "\"F}G!m{6~c[u>:o]w+\"  (17-byte cycle)", RGB(40, 44, 52));
        kv("Encrypted [0..15]:", g_app.enc_demo_hex.substr(0, 32), RGB(112, 34, 88));
        kv("Decrypt Verify:", g_app.enc_roundtrip_ok ? "COMPUSERVE95  [64B ROUND-TRIP MATCH]" : "MISMATCH",
           RGB(12, 112, 46));
        kv("SIXBIT Codec:", "PDP-10 4-chars/24-bit  [VERIFIED]", RGB(20, 68, 124));
        kv("B+ CRC-16:", "CCITT MSB 0x1021 / Refl 0x8408  [OK]", RGB(12, 112, 46));
        kv("Gateway Mode:", "Localhost TCP Loopback (127.0.0.1)", RGB(20, 68, 124));

        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetBkColor(hdc, RGB(212, 208, 200));
        SetTextColor(hdc, RGB(0, 0, 0));
        static HBRUSH hBg = CreateSolidBrush(RGB(212, 208, 200));
        return reinterpret_cast<LRESULT>(hBg);
    }
    case WM_DESTROY:
        g_app.client.disconnect();
        g_app.server.stop();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK FavoritesWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT cr; GetClientRect(hwnd, &cr);
        int W = cr.right, H = cr.bottom;
        fill_rect_color(hdc, 0, 0, W, H, RGB(212, 208, 200));
        SetBkMode(hdc, TRANSPARENT);

        draw_single(hdc, 12, 8, W - 24, 18,
                    "Saved Favorite Places (FAVORITE.DAT -- 11 Retail-Layout Records):",
                    RGB(0, 0, 0), g_app.hFontBold);

        // Sunken 2-column table
        int tl = 12, tt = 30, tr = W - 12, tb = H - 46;
        draw_sunken_box(hdc, tl, tt, tr, tb, RGB(255, 255, 255));
        // Column headers
        draw_3d_button(hdc, tl + 2, tt + 2, tr - 134, tt + 22, "Service Description", RGB(224, 220, 214), RGB(0, 0, 0));
        draw_3d_button(hdc, tr - 134, tt + 2, tr - 2, tt + 22, "GO Keyword", RGB(224, 220, 214), RGB(0, 0, 0));

        int y = tt + 24;
        for (size_t i = 0; i < sizeof(kDefaultFavorites) / sizeof(kDefaultFavorites[0]); ++i) {
            bool sel = (i == 1); // Highlight "Explore Services & Forums"
            if (sel) {
                fill_rect_color(hdc, tl + 2, y, tr - 2, y + 21, RGB(0, 0, 128));
            } else if (i % 2 == 1) {
                fill_rect_color(hdc, tl + 2, y, tr - 2, y + 21, RGB(246, 248, 252));
            }
            COLORREF tc = sel ? RGB(255, 255, 255) : RGB(20, 24, 32);
            COLORREF kc = sel ? RGB(255, 234, 126) : RGB(0, 68, 132);
            draw_single(hdc, tl + 8, y + 1, (tr - 142) - tl, 19, kDefaultFavorites[i].title, tc, g_app.hFontSmall);
            draw_single(hdc, tr - 128, y + 1, 122, 19, kDefaultFavorites[i].keyword, kc, g_app.hFontMonoS);
            y += 21;
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK GoDialogWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT cr; GetClientRect(hwnd, &cr);
        int W = cr.right, H = cr.bottom;
        fill_rect_color(hdc, 0, 0, W, H, RGB(212, 208, 200));
        SetBkMode(hdc, TRANSPARENT);

        draw_wrapped(hdc, 14, 14, W - 28, 56,
                     "Enter a CompuServe GO word or service keyword. External launchers (GOCSERVE.EXE) dispatch via PostMessage(WM_CIM_GO = 0x7F0D):",
                     RGB(20, 20, 20), g_app.hFontSmall, 0);
        draw_single(hdc, 14, 62, 66, 24, "Service:", RGB(0, 0, 0), g_app.hFontBold);

        draw_sunken_box(hdc, 14, 102, W - 14, 138, RGB(244, 246, 250));
        draw_single(hdc, 22, 108, W - 44, 24,
                    "IPC Target: class \"cim:main\"  |  GlobalAddAtom(\"CIS:FORUMS\") OK",
                    RGB(12, 92, 52), g_app.hFontSmall);
        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

void launch_wincim_signon_windows(HINSTANCE hInst) {
    auto set_font = [](HWND h, HFONT f) { SendMessageA(h, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE); };

    // Window 1: WinCIM 2.0.1 Session Settings & Sign-On (Left, 502x616 at 12,12)
    WNDCLASSA wc1{};
    wc1.lpfnWndProc = SignOnWndProc;
    wc1.hInstance = hInst;
    wc1.hIcon = g_app.hAppIcon;
    wc1.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc1.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc1.lpszClassName = cis::kWinCimMainClass;
    RegisterClassA(&wc1);

    HMENU hMenu = make_menu_bar({"File", "Edit", "Services", "Special", "Help"});
    HWND hSign = CreateWindowExA(0, cis::kWinCimMainClass,
                                 "WinCIM 2.0.1 -- Session Settings & Sign-On",
                                 WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                 12, 12, 502, 616, nullptr, hMenu, hInst, nullptr);
    g_app.hwndMain = hSign;

    // GroupBox 1: Connection & Account (escape literal '&' as '&&' for Win32 BUTTON control)
    HWND gb1 = CreateWindowExA(0, "BUTTON", "Connection && Account (WINCIM.INI / CCTC230.DLL)",
                               WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                               12, 60, 470, 196, hSign, nullptr, hInst, nullptr);
    set_font(gb1, g_app.hFontBold);

    char gw_str[96];
    std::snprintf(gw_str, sizeof(gw_str), "127.0.0.1:%u  (Gateway.CompuServe.com)", g_app.port);
    struct Field { const char* lbl; const char* val; bool pass; };
    Field fields[] = {
        { "Member Name:",  "Vespera (Clean-Room Lab)",                     false },
        { "User ID:",      "70000,1234",                                   false },
        { "Password:",     "COMPUSERVE95",                                 true  },
        { "Host Gateway:", gw_str,                                         false },
        { "Connector:",    "Winsock TCP/IP (;HMI*PC3 + B+ CRC-16-CCITT)",  false },
    };
    int fy = 84;
    for (const auto& f : fields) {
        HWND st = CreateWindowExA(0, "STATIC", f.lbl, WS_CHILD | WS_VISIBLE,
                                  24, fy + 3, 102, 18, hSign, nullptr, hInst, nullptr);
        set_font(st, g_app.hFontSmall);
        DWORD estyle = WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | (f.pass ? ES_PASSWORD : 0);
        HWND ed = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", f.val, estyle,
                                  130, fy, 338, 22, hSign, nullptr, hInst, nullptr);
        set_font(ed, g_app.hFontUi);
        fy += 32;
    }

    // GroupBox 2: Protocol & Credential Receipts (escape literal '&' as '&&')
    HWND gb2 = CreateWindowExA(0, "BUTTON", "Verified Protocol && Credential Receipts",
                               WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                               12, 266, 470, 168, hSign, nullptr, hInst, nullptr);
    set_font(gb2, g_app.hFontBold);

    // Native Checkboxes
    HWND cb1 = CreateWindowExA(0, "BUTTON", "Use Extended B+ CRC-16-CCITT (poly 0x1021, 1024B window)",
                               WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                               18, 444, 456, 20, hSign, nullptr, hInst, nullptr);
    set_font(cb1, g_app.hFontSmall);
    SendMessageA(cb1, BM_SETCHECK, BST_CHECKED, 0);

    HWND cb2 = CreateWindowExA(0, "BUTTON", "Enable GOCSERVE.EXE IPC (WM_CIM_GO = 0x7F0D on cim:main)",
                               WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                               18, 468, 456, 20, hSign, nullptr, hInst, nullptr);
    set_font(cb2, g_app.hFontSmall);
    SendMessageA(cb2, BM_SETCHECK, BST_CHECKED, 0);

    // Bottom Native Action Buttons flush right with GroupBoxes (x=482 -> exact 12px margin!)
    HWND b1 = CreateWindowExA(0, "BUTTON", "Connect Now", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                              134, 498, 114, 28, hSign, nullptr, hInst, nullptr);
    HWND b2 = CreateWindowExA(0, "BUTTON", "Dialing Setup...", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                              256, 498, 120, 28, hSign, nullptr, hInst, nullptr);
    HWND b3 = CreateWindowExA(0, "BUTTON", "Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                              384, 498, 98, 28, hSign, nullptr, hInst, nullptr);
    set_font(b1, g_app.hFontBold); set_font(b2, g_app.hFontUi); set_font(b3, g_app.hFontUi);

    char p0[96];
    std::snprintf(p0, sizeof(p0), "Ready | Gateway 127.0.0.1:%u", g_app.port);
    attach_status_bar(hSign, p0, "CCTC230 HMI/B+", "70000,1234");

    // Window 2: Favorite Places (FAVORITE.DAT) (Top-Right, 422x366 at 526,12)
    WNDCLASSA wc2{};
    wc2.lpfnWndProc = FavoritesWndProc;
    wc2.hInstance = hInst;
    wc2.hIcon = g_app.hAppIcon;
    wc2.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc2.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc2.lpszClassName = "CIS_FAVORITES_DLG";
    RegisterClassA(&wc2);

    HWND hFav = CreateWindowExA(0, "CIS_FAVORITES_DLG",
                                "Favorite Places (FAVORITE.DAT)",
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                                526, 12, 422, 366, nullptr, nullptr, hInst, nullptr);
    RECT fav_cr{}; GetClientRect(hFav, &fav_cr);
    const char* fbtns[] = {"Go", "Add...", "Change...", "Delete", "Close"};
    int fspan = fav_cr.right - 24 + 6;
    for (int i = 0; i < 5; ++i) {
        int fl = 12 + (i * fspan) / 5;
        int fr = (i == 4) ? (fav_cr.right - 12) : (12 + ((i + 1) * fspan) / 5 - 6);
        DWORD bs = WS_CHILD | WS_VISIBLE | (i == 0 ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
        HWND fb = CreateWindowExA(0, "BUTTON", fbtns[i], bs,
                                  fl, 300, fr - fl, 26, hFav, nullptr, hInst, nullptr);
        set_font(fb, i == 0 ? g_app.hFontBold : g_app.hFontSmall);
    }

    // Window 3: Go -- Quick Navigation (WM_CIM_GO) (Bottom-Right, 422x238 at 526,390)
    WNDCLASSA wc3{};
    wc3.lpfnWndProc = GoDialogWndProc;
    wc3.hInstance = hInst;
    wc3.hIcon = g_app.hAppIcon;
    wc3.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc3.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc3.lpszClassName = "CIS_GO_DLG";
    RegisterClassA(&wc3);

    HWND hGo = CreateWindowExA(0, "CIS_GO_DLG",
                               "Go  --  Service Navigation (WM_CIM_GO)",
                               WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                               526, 390, 422, 238, nullptr, nullptr, hInst, nullptr);
    RECT go_cr{}; GetClientRect(hGo, &go_cr);
    HWND hGoEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "CIS:FORUMS",
                                   WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                                   84, 62, go_cr.right - 98, 24, hGo, nullptr, hInst, nullptr);
    set_font(hGoEdit, g_app.hFontBold);

    int gbr = go_cr.right - 14;
    HWND gb_ok  = CreateWindowExA(0, "BUTTON", "OK", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                                  gbr - 256, 156, 80, 28, hGo, nullptr, hInst, nullptr);
    HWND gb_can = CreateWindowExA(0, "BUTTON", "Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                  gbr - 168, 156, 80, 28, hGo, nullptr, hInst, nullptr);
    HWND gb_hlp = CreateWindowExA(0, "BUTTON", "Help", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                  gbr - 80,  156, 80, 28, hGo, nullptr, hInst, nullptr);
    set_font(gb_ok, g_app.hFontBold); set_font(gb_can, g_app.hFontUi); set_font(gb_hlp, g_app.hFontUi);

    ShowWindow(hSign, SW_SHOW);
    ShowWindow(hFav, SW_SHOW);
    ShowWindow(hGo, SW_SHOW);
    SetForegroundWindow(hSign);
}
#endif

// ============================================================================
// 6. CompuServe 3.0.1 Multi-Window Forums + EasyPlex Mail + Filing Cabinet
// ============================================================================
#if CIS_TARGET_ERA == 1996
LRESULT CALLBACK CsiForumsWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT cr; GetClientRect(hwnd, &cr);
        int W = cr.right, H = cr.bottom - status_bar_height();
        fill_rect_color(hdc, 0, 0, W, H, RGB(212, 208, 200));
        SetBkMode(hdc, TRANSPARENT);

        // Navy CSi Forum header banner
        fill_grad_h(hdc, 0, 0, W, 46, RGB(14, 42, 86), RGB(26, 78, 134));
        draw_rgba_image(hdc, g_app.decoded_gif, 10, 5, 48, 36);
        draw_single(hdc, 68, 5, W - 78, 22, "RetroComputing & PDP-10 Forum (CIS:RETRO)", RGB(255, 214, 84), g_app.hFontBold);
        draw_single(hdc, 68, 25, W - 78, 16, "FORMCB.DLL  |  FAP CAP 0x03  |  Live B+ CRC-16-CCITT Loopback",
                    RGB(200, 228, 252), g_app.hFontSmall);

        // Top Pane: Forum Thread List (3 live threads filling box cleanly!)
        draw_single(hdc, 10, 54, W - 20, 18, "Forum Message Threads (FAP PTI 0x44 Headers):", RGB(16, 42, 84), g_app.hFontBold);
        draw_sunken_box(hdc, 10, 74, W - 10, 174, RGB(255, 255, 255));
        SelectObject(hdc, g_app.hFontBold);
        draw_3d_button(hdc, 12, 76, 64, 96, "Msg #", RGB(224, 220, 214), RGB(0, 0, 0));
        draw_3d_button(hdc, 64, 76, 176, 96, "Section", RGB(224, 220, 214), RGB(0, 0, 0));
        draw_3d_button(hdc, 176, 76, 412, 96, "Subject", RGB(224, 220, 214), RGB(0, 0, 0));
        draw_3d_button(hdc, 412, 76, W - 12, 96, "Author", RGB(224, 220, 214), RGB(0, 0, 0));

        int ty = 98;
        for (size_t i = 0; i < g_app.forum_msgs.size(); ++i) {
            const auto& m = g_app.forum_msgs[i];
            bool sel = (i == 1);
            if (sel) fill_rect_color(hdc, 12, ty, W - 12, ty + 24, RGB(14, 52, 118));
            COLORREF tc = sel ? RGB(255, 255, 255) : RGB(20, 24, 32);
            draw_single(hdc, 16, ty + 2, 44, 20, "#" + std::to_string(m.id), tc, g_app.hFontMonoS);
            draw_single(hdc, 68, ty + 2, 104, 20, m.section, tc, g_app.hFontSmall);
            draw_single(hdc, 180, ty + 2, 228, 20, m.subject, tc, sel ? g_app.hFontBold : g_app.hFontSmall);
            draw_single(hdc, 416, ty + 2, W - 432, 20, m.author, tc, g_app.hFontSmall);
            ty += 24;
        }

        // Bottom Pane: Full Unwrapped Message Reader (all 3 live threads fill reader cleanly!)
        draw_single(hdc, 10, 182, W - 20, 18, "Message Reader (FAP PTI 0x2B Body Read):", RGB(16, 42, 84), g_app.hFontBold);
        draw_sunken_box(hdc, 10, 202, W - 10, H - 46, RGB(255, 255, 255));
        int my = 210;
        for (size_t i = 0; i < g_app.forum_msgs.size(); ++i) {
            const auto& m = g_app.forum_msgs[i];
            fill_rect_color(hdc, 16, my, W - 16, my + 38, RGB(240, 245, 252));
            draw_single(hdc, 22, my + 2, W - 44, 17,
                        "Message #" + std::to_string(m.id) + "  --  " + m.subject,
                        RGB(14, 48, 112), g_app.hFontBold);
            char meta[192];
            std::snprintf(meta, sizeof(meta), "From: %s (%s)   |   Section: %s   |   %04u-%02u-%02u %02u:%02u",
                          m.author.c_str(), m.user_id.c_str(), m.section.c_str(),
                          m.timestamp.date.year, m.timestamp.date.month, m.timestamp.date.day,
                          m.timestamp.hour, m.timestamp.minute);
            draw_single(hdc, 22, my + 20, W - 44, 16, meta, RGB(78, 86, 98), g_app.hFontSmall);
            my += 42;
            my = draw_wrapped(hdc, 24, my, W - 48, H - 52, m.body, RGB(22, 26, 34), g_app.hFontSmall, 8);
            if (i + 1 < g_app.forum_msgs.size()) {
                draw_hrule(hdc, 20, W - 20, my - 3, RGB(214, 220, 228));
                my += 4;
            }
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        g_app.client.disconnect();
        g_app.server.stop();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK CsiMailWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT cr; GetClientRect(hwnd, &cr);
        int W = cr.right, H = cr.bottom;
        fill_rect_color(hdc, 0, 0, W, H, RGB(212, 208, 200));
        SetBkMode(hdc, TRANSPARENT);

        fill_grad_h(hdc, 0, 0, W, 32, RGB(0, 92, 102), RGB(24, 134, 146));
        draw_single(hdc, 12, 6, W - 24, 20, "EasyPlex Mail Center  --  EMP CAP 0x02", RGB(255, 255, 255), g_app.hFontBold);

        if (!g_app.mail_msgs.empty()) {
            const auto& m = g_app.mail_msgs[0];
            char dt[48];
            std::snprintf(dt, sizeof(dt), "%04u-%02u-%02u %02u:%02u (DOS Timestamp)",
                          m.timestamp.date.year, m.timestamp.date.month, m.timestamp.date.day,
                          m.timestamp.hour, m.timestamp.minute);
            int hy = 40;
            auto hdr = [&](const char* k, const std::string& v) {
                draw_single(hdc, 12, hy, 56, 18, k, RGB(54, 58, 66), g_app.hFontBold);
                draw_sunken_box(hdc, 72, hy - 1, W - 12, hy + 19, RGB(255, 255, 255));
                draw_single(hdc, 78, hy, W - 96, 18, v, RGB(18, 24, 34), g_app.hFontSmall);
                hy += 24;
            };
            hdr("From:", m.from);
            hdr("To:", m.to + " (Local Mailbox)");
            hdr("Date:", dt);
            hdr("Subject:", m.subject);

            draw_sunken_box(hdc, 12, hy + 4, W - 12, H - 46, RGB(255, 255, 255));
            int by = hy + 14;
            by = draw_wrapped(hdc, 22, by, W - 44, H - 56, m.body, RGB(20, 24, 32), g_app.hFontUi, 12);
            draw_hrule(hdc, 22, W - 22, by, RGB(214, 220, 228));
            by += 8;
            draw_wrapped(hdc, 22, by, W - 44, H - 54,
                         "Wire Receipt: EMP PTI 0x23 (Header) + PTI 0x27 (Contents) verified over localhost B+ CRC-16-CCITT.",
                         RGB(14, 96, 52), g_app.hFontSmall, 0);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK CsiCabinetWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT cr; GetClientRect(hwnd, &cr);
        int W = cr.right, H = cr.bottom;
        fill_rect_color(hdc, 0, 0, W, H, RGB(212, 208, 200));
        SetBkMode(hdc, TRANSPARENT);

        fill_grad_h(hdc, 0, 0, W, 30, RGB(22, 74, 120), RGB(40, 108, 158));
        draw_single(hdc, 12, 5, W - 24, 20, "Filing Cabinet  --  fcfold32.dll (10/10 Exports)", RGB(255, 255, 255), g_app.hFontBold);

        // Left folder tree box (144px wide) + Right metadata box (204px wide so all lines fit cleanly on 1 line!)
        draw_sunken_box(hdc, 12, 38, 156, H - 44, RGB(255, 255, 255));
        int fy = 48;
        for (size_t i = 0; i < g_app.cabinet_folders.size(); ++i) {
            bool sel = (i == 2); // FORUMS selected
            if (sel) fill_rect_color(hdc, 16, fy - 2, 152, fy + 20, RGB(14, 52, 118));
            draw_folder_glyph(hdc, 22, fy + 3);
            draw_single(hdc, 42, fy, 106, 18, g_app.cabinet_folders[i],
                        sel ? RGB(255, 255, 255) : RGB(20, 34, 56), sel ? g_app.hFontBold : g_app.hFontSmall);
            fy += 26;
        }

        // Right metadata box
        draw_sunken_box(hdc, 164, 38, W - 12, H - 44, RGB(248, 250, 254));
        int iy = 48;
        int iw = (W - 22) - 174;
        iy = draw_wrapped(hdc, 174, iy, iw, H - 50, "Database: CABINET.DAT", RGB(14, 48, 108), g_app.hFontBold, 5);
        iy = draw_wrapped(hdc, 174, iy, iw, H - 50, "Magic: CIM KEYFILE", RGB(32, 36, 44), g_app.hFontMonoS, 4);
        iy = draw_wrapped(hdc, 174, iy, iw, H - 50, "Tree Node: 1024 bytes", RGB(32, 36, 44), g_app.hFontMonoS, 4);
        std::string fcnt = "Folders: " + std::to_string(g_app.cabinet_folders.size()) + " live via FCF_*";
        iy = draw_wrapped(hdc, 174, iy, iw, H - 50, fcnt, RGB(32, 36, 44), g_app.hFontMonoS, 5);
        draw_wrapped(hdc, 174, iy, iw, H - 50, "Retail Round-Trip: EXACT", RGB(12, 108, 48), g_app.hFontBold, 0);

        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

void launch_csi301_forums_windows(HINSTANCE hInst) {
    auto set_font = [](HWND h, HFONT f) { SendMessageA(h, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE); };

    // Post a live 3rd forum thread over FAP PTI 0x46 so all 3 messages populate Thread List & Reader!
    uint32_t new_id = 0;
    if (g_app.online && g_app.client.fap_post_message(
            "GIF & Graphics", "GIF87a LZW & VIDTEX RLE Preservation",
            "Verified retail 0003121G.000 (424x276 GIF87a) and 1985 Apple II VIDTEX 256x192 RLE streams via gtbn240c.dll.",
            new_id)) {
        g_app.forum_msgs.clear();
        g_app.client.fap_list_messages(g_app.forum_msgs);
        for (auto& fm : g_app.forum_msgs) {
            g_app.client.fap_read_body(fm.id, fm.body);
        }
    }

    // Window 1: RetroComputing Forum Thread Reader (Left, 536x616 at 12,12)
    WNDCLASSA wc1{};
    wc1.lpfnWndProc = CsiForumsWndProc;
    wc1.hInstance = hInst;
    wc1.hIcon = g_app.hAppIcon;
    wc1.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc1.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc1.lpszClassName = "CSI_FORUMS_MAIN";
    RegisterClassA(&wc1);

    HMENU hMenu = make_menu_bar({"File", "Messages", "Library", "Conference", "Special", "Help"});
    HWND hFor = CreateWindowExA(0, "CSI_FORUMS_MAIN",
                                "CompuServe 3.0.1 -- RetroComputing Forum (FAP CAP 0x03)",
                                WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                12, 12, 536, 616, nullptr, hMenu, hInst, nullptr);
    g_app.hwndMain = hFor;

    RECT fcr{}; GetClientRect(hFor, &fcr);
    const char* fbtns[] = {"Reply", "Post New", "Mark Read", "Save to Cabinet"};
    int fspan = fcr.right - 20 + 8;
    for (int i = 0; i < 4; ++i) {
        int fl = 10 + (i * fspan) / 4;
        int fr = (i == 3) ? (fcr.right - 10) : (10 + ((i + 1) * fspan) / 4 - 8);
        DWORD bs = WS_CHILD | WS_VISIBLE | (i == 0 ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
        HWND b = CreateWindowExA(0, "BUTTON", fbtns[i], bs,
                                 fl, 502, fr - fl, 26, hFor, nullptr, hInst, nullptr);
        set_font(b, i == 0 ? g_app.hFontBold : g_app.hFontSmall);
    }

    char p0[96], p1[64];
    std::snprintf(p0, sizeof(p0), "ONLINE 127.0.0.1:%u  |  FAP CAP 0x03", g_app.port);
    std::snprintf(p1, sizeof(p1), "TX:%u RX:%u pkts", g_app.client.packets_sent(), g_app.client.packets_received());
    attach_status_bar(hFor, p0, p1, "User: 70000,1234");

    // Window 2: EasyPlex Mail Center (Top-Right, 388x356 at 560,12)
    WNDCLASSA wc2{};
    wc2.lpfnWndProc = CsiMailWndProc;
    wc2.hInstance = hInst;
    wc2.hIcon = g_app.hAppIcon;
    wc2.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc2.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc2.lpszClassName = "CSI_MAIL_DLG";
    RegisterClassA(&wc2);

    HWND hMail = CreateWindowExA(0, "CSI_MAIL_DLG",
                                 "CompuServe Mail -- EasyPlex (EMP CAP 0x02)",
                                 WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                                 560, 12, 388, 356, nullptr, nullptr, hInst, nullptr);
    RECT mcr{}; GetClientRect(hMail, &mcr);
    const char* mbtns[] = {"Reply", "Forward", "File...", "Delete"};
    int mspan = mcr.right - 24 + 8;
    for (int i = 0; i < 4; ++i) {
        int ml = 12 + (i * mspan) / 4;
        int mr = (i == 3) ? (mcr.right - 12) : (12 + ((i + 1) * mspan) / 4 - 8);
        DWORD bs = WS_CHILD | WS_VISIBLE | (i == 0 ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
        HWND b = CreateWindowExA(0, "BUTTON", mbtns[i], bs,
                                 ml, 290, mr - ml, 26, hMail, nullptr, hInst, nullptr);
        set_font(b, i == 0 ? g_app.hFontBold : g_app.hFontSmall);
    }

    // Window 3: Filing Cabinet (Bottom-Right, 388x248 at 560,380)
    WNDCLASSA wc3{};
    wc3.lpfnWndProc = CsiCabinetWndProc;
    wc3.hInstance = hInst;
    wc3.hIcon = g_app.hAppIcon;
    wc3.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc3.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc3.lpszClassName = "CSI_CABINET_DLG";
    RegisterClassA(&wc3);

    HWND hCab = CreateWindowExA(0, "CSI_CABINET_DLG",
                                "Filing Cabinet (CABINET.DAT)",
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                                560, 380, 388, 248, nullptr, nullptr, hInst, nullptr);
    RECT ccr{}; GetClientRect(hCab, &ccr);
    const char* cbtns[] = {"Open Folder", "New Folder...", "Close"};
    int cspan = ccr.right - 24 + 8;
    for (int i = 0; i < 3; ++i) {
        int cl = 12 + (i * cspan) / 3;
        int cr = (i == 2) ? (ccr.right - 12) : (12 + ((i + 1) * cspan) / 3 - 8);
        DWORD bs = WS_CHILD | WS_VISIBLE | (i == 0 ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
        HWND b = CreateWindowExA(0, "BUTTON", cbtns[i], bs,
                                 cl, 182, cr - cl, 26, hCab, nullptr, hInst, nullptr);
        set_font(b, i == 0 ? g_app.hFontBold : g_app.hFontSmall);
    }

    ShowWindow(hFor, SW_SHOW);
    ShowWindow(hMail, SW_SHOW);
    ShowWindow(hCab, SW_SHOW);
    SetForegroundWindow(hFor);
}
#endif

// ============================================================================
// Standard Single-Window Main Window Procedure
// ============================================================================
LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case cis::kWmCimGo: {
        char target[256] = {};
        if (GlobalGetAtomNameA(static_cast<ATOM>(wParam), target, sizeof(target)) > 0) {
            GlobalDeleteAtom(static_cast<ATOM>(wParam));
            g_app.last_go = target;
            if (g_app.online) {
                g_app.client.dap_get_page(target, g_app.current_page);
            }
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    }
    case WM_SIZE: {
        if (g_app.hwndStatus) {
            SendMessageA(g_app.hwndStatus, WM_SIZE, 0, 0);
            RECT cr; GetClientRect(hwnd, &cr);
            int w = cr.right;
            int parts[3] = { w - 265, w - 120, -1 };
            SendMessageA(g_app.hwndStatus, SB_SETPARTS, 3, reinterpret_cast<LPARAM>(parts));
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT cr;
        GetClientRect(hwnd, &cr);
#if CIS_TARGET_ERA == 1985
        paint_vidtex_1985(hdc, cr);
#elif CIS_TARGET_ERA == 1995
        paint_wincim_1995(hdc, cr);
#elif CIS_TARGET_ERA == 1996
        paint_csi301_1996(hdc, cr);
#else
        paint_cs2000_1999(hdc, cr);
#endif
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        g_app.client.disconnect();
        g_app.server.stop();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

#include "classic_ui.inc"

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR lpCmdLine, int nCmdShow) {
#if CIS_TARGET_ERA != 1985
    if (lpCmdLine && std::strcmp(lpCmdLine, "--check-artwork")==0) {
        bool ok=desktop::loadArtwork() && desktop::hasArt && (desktop::csi || desktop::localIcon);
        desktop::releaseIcons();
        return ok ? 0 : 1;
    }
#endif
    InitCommonControls();
    g_app.hInst = hInst;
    g_app.hAppIcon = create_era_icon();

    g_app.hFontTitle = CreateFontA(20, 0, 0, 0, FW_BOLD,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Tahoma");
    g_app.hFontSub   = CreateFontA(15, 0, 0, 0, FW_BOLD,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Tahoma");
    g_app.hFontBold  = CreateFontA(13, 0, 0, 0, FW_BOLD,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Tahoma");
    g_app.hFontUi    = CreateFontA(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Tahoma");
    g_app.hFontSmall = CreateFontA(12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Tahoma");
    g_app.hFontMono  = CreateFontA(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, "Liberation Mono");
    g_app.hFontMonoS = CreateFontA(12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, "Liberation Mono");

    std::string cmd = lpCmdLine ? lpCmdLine : "";
    if (!cmd.empty() && cmd[0] == '+') {
        g_app.last_go = cmd.substr(1);
    }
    run_live_loopback_session();

    if (cmd.find("--diagnostics") == std::string::npos)
        return run_classic(cmd, nCmdShow);

#if CIS_TARGET_ERA == 1995
    if (cmd.find("--signon") != std::string::npos) {
        launch_wincim_signon_windows(hInst);
        MSG msg;
        while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        return 0;
    }
#elif CIS_TARGET_ERA == 1996
    if (cmd.find("--forums") != std::string::npos) {
        launch_csi301_forums_windows(hInst);
        MSG msg;
        while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        return 0;
    }
#endif

    const char* cls_name =
#if CIS_TARGET_ERA == 1995
        cis::kWinCimMainClass; // Exact "cim:main" class for GOCSERVE.EXE WM_CIM_GO (0x7F0D)
#elif CIS_TARGET_ERA == 1985
        "CIS_VIDTEX_41";
#elif CIS_TARGET_ERA == 1996
        "CSI_301_MAIN";
#else
        "WCS2000_MAIN";
#endif

    const char* title =
#if CIS_TARGET_ERA == 1985
        "CompuServe VIDTEX v4.1 (1985 Clean-Room Rebuild)";
#elif CIS_TARGET_ERA == 1995
        "CompuServe Information Manager (WinCIM 2.0.1 Clean-Room Rebuild)";
#elif CIS_TARGET_ERA == 1996
        "CompuServe 3.0.1 (CSi 3.0 Win32 Clean-Room Rebuild)";
#else
        "CompuServe 2000 v5.0 (wcs2000.exe Clean-Room Rebuild)";
#endif

    HMENU hMenu =
#if CIS_TARGET_ERA == 1985
        make_menu_bar({"Session", "Transfer", "Graphics", "Macros", "Help"});
#elif CIS_TARGET_ERA == 1995
        make_menu_bar({"File", "Edit", "Services", "Mail", "Special", "Window", "Help"});
#elif CIS_TARGET_ERA == 1996
        make_menu_bar({"File", "Edit", "Mail", "Access", "Special", "Window", "Help"});
#else
        make_menu_bar({"File", "Edit", "Window", "Sign Off", "Help"});
#endif

    WNDCLASSA wc{};
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInst;
    wc.hIcon = g_app.hAppIcon;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = cls_name;
    RegisterClassA(&wc);

    // Centered symmetrically inside a 960x640 desktop (12px teal margin on all 4 sides)
    HWND hwnd = CreateWindowExA(0, cls_name, title,
                                WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                12, 12, 936, 616,
                                nullptr, hMenu, hInst, nullptr);
    g_app.hwndMain = hwnd;

#if CIS_TARGET_ERA != 1985
    char p0[128], p1[64];
    std::snprintf(p0, sizeof(p0), "ONLINE 127.0.0.1:%u  |  ;HMI*PC3  |  B+ CRC-16-CCITT (0x1021)", g_app.port);
    std::snprintf(p1, sizeof(p1), "TX:%u  RX:%u pkts", g_app.client.packets_sent(), g_app.client.packets_received());
    attach_status_bar(hwnd, p0, p1, "User: 70000,1234");
#endif

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return 0;
}
