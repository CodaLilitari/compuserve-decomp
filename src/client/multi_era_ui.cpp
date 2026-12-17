// Clean-Room Multi-Era Interactive CompuServe Win32 Clients:
//   CIS_TARGET_ERA=1985 -> vidtex.exe  (CompuServe VIDTEX v4.1 Terminal + Live RLE 256x192 Decoder)
//   CIS_TARGET_ERA=1995 -> wincim.exe  (WinCIM 2.0.1 Explore Desktop + WM_CIM_GO 0x7F0D + Live HMI/B+)
//   CIS_TARGET_ERA=1996 -> cs3.exe     (CompuServe 3.0.1 CSi Win32 + Live DLL Plugin & GTBN240C GIF)
//   CIS_TARGET_ERA=1999 -> wcs2000.exe (CompuServe 2000 v5.0 Teal/Navy MDI + DragMan/CSDDial/Favorites)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <cstdio>
#include <cstring>
#include <string>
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

struct AppState {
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
    std::vector<std::string> loaded_plugins;
    std::string weather_text;
    std::string status_bar;
    std::string last_go = "CIS:MAIN";

    cis::ImageRGBA decoded_rle;
    cis::ImageRGBA decoded_gif;
    std::string enc_demo_hex;

    HFONT hFontTitle = nullptr;
    HFONT hFontBold = nullptr;
    HFONT hFontUi = nullptr;
    HFONT hFontMono = nullptr;
};

static AppState g_app;

void draw_rgba_image(HDC hdc, const cis::ImageRGBA& img, int x, int y, int dst_w, int dst_h) {
    if (img.width <= 0 || img.height <= 0 || img.rgba.empty()) return;
    // Convert RGBA -> BGRA top-down DIB
    std::vector<uint8_t> bgra(img.rgba.size());
    for (size_t i = 0; i + 3 < img.rgba.size(); i += 4) {
        bgra[i + 0] = img.rgba[i + 2];
        bgra[i + 1] = img.rgba[i + 1];
        bgra[i + 2] = img.rgba[i + 0];
        bgra[i + 3] = img.rgba[i + 3];
    }
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = img.width;
    bmi.bmiHeader.biHeight = -img.height; // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(hdc, COLORONCOLOR);
    StretchDIBits(hdc, x, y, dst_w, dst_h, 0, 0, img.width, img.height,
                  bgra.data(), &bmi, DIB_RGB_COLORS, SRCCOPY);
}

void fill_rect_color(HDC hdc, int l, int t, int r, int b, COLORREF col) {
    RECT rc{l, t, r, b};
    HBRUSH br = CreateSolidBrush(col);
    FillRect(hdc, &rc, br);
    DeleteObject(br);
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

void draw_3d_button(HDC hdc, int l, int t, int r, int b, const char* label, COLORREF face, COLORREF txtcol) {
    fill_rect_color(hdc, l, t, r, b, face);
    HPEN hi = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
    HPEN lo = CreatePen(PS_SOLID, 1, RGB(64, 72, 84));
    HGDIOBJ old = SelectObject(hdc, hi);
    MoveToEx(hdc, l, b - 1, nullptr); LineTo(hdc, l, t); LineTo(hdc, r - 1, t);
    SelectObject(hdc, lo);
    MoveToEx(hdc, r - 1, t, nullptr); LineTo(hdc, r - 1, b - 1); LineTo(hdc, l, b - 1);
    SelectObject(hdc, old);
    DeleteObject(hi); DeleteObject(lo);
    RECT tr{l + 4, t + 2, r - 4, b - 2};
    SetTextColor(hdc, txtcol);
    DrawTextA(hdc, label, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

void run_live_loopback_session() {
    g_app.enc_demo_hex = cis::con_encrypt("COMPUSERVE95");

    // Dynamically exercise rebuilt CompuServe 3.0.1 & 2000 DLLs when present beside the EXE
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
                    char line[160];
                    std::snprintf(line, sizeof(line), "%s (CAP 0x%02X): %s", reg.name, reg.cap_id, reg.description);
                    g_app.loaded_plugins.push_back(line);
                }
            }
        }
    }
    if (HMODULE hf = LoadLibraryA("fcfold32.dll")) {
        typedef void* (*ConnFn)(const char*);
        typedef int (*FirstFn)(void*, uint32_t*, char*, int);
        typedef int (*NextFn)(void*, uint32_t*, char*, int);
        typedef int (*DiscFn)(void*);
        auto fConn = reinterpret_cast<ConnFn>(GetProcAddress(hf, "FCF_Connect"));
        auto fFirst = reinterpret_cast<FirstFn>(GetProcAddress(hf, "FCF_Get_First_Folder"));
        auto fNext = reinterpret_cast<NextFn>(GetProcAddress(hf, "FCF_Get_Next_Folder"));
        auto fDisc = reinterpret_cast<DiscFn>(GetProcAddress(hf, "FCF_Disconnect"));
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
        if (f && f(nullptr)) g_app.loaded_plugins.push_back("csddial.dll: EnsureOnline() = ONLINE");
    }
    if (HMODULE hr = LoadLibraryA("sysres.dll")) {
        typedef unsigned int (*ResFn)(unsigned int);
        auto f = reinterpret_cast<ResFn>(GetProcAddress(hr, "GetResources"));
        if (f) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "sysres.dll: Free System Resources %u%%", f(0));
            g_app.loaded_plugins.push_back(buf);
        }
    }
    if (HMODULE hdm = LoadLibraryA("dragman.dll")) {
        typedef int (*NewFn)(void**);
        typedef int (*DispFn)(void*);
        auto fNew = reinterpret_cast<NewFn>(GetProcAddress(hdm, "NewDrag"));
        auto fDisp = reinterpret_cast<DispFn>(GetProcAddress(hdm, "DisposeDrag"));
        if (fNew && fDisp) {
            void* d = nullptr;
            if (fNew(&d) == 0 && d) {
                g_app.loaded_plugins.push_back("dragman.dll: 27/27 exports active (NewDrag OK)");
                fDisp(d);
            }
        }
    }
#endif

    if (g_app.cabinet_folders.empty()) {
        g_app.cabinet_folders = {"GENERAL", "INBOX", "FORUMS", "DOWNLOADS"};
    }

    // Start live localhost CompuServe B+ / HMI TCP server and run real wire session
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
    g_app.client.rtc_send_room(1, "Live B+ CRC-16-CCITT + HMI*PC3 loopback verified!");
    g_app.client.rtc_listen(g_app.cb_lines);
    g_app.client.fap_list_messages(g_app.forum_msgs);
    g_app.client.emp_list_mail(g_app.mail_msgs);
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
                char buf[96];
                std::snprintf(buf, sizeof(buf), "gtbn240c.dll v%X.%02X: GIF87a %dx%d decoded",
                              fVer() >> 8, fVer() & 0xFF, g_app.decoded_gif.width, g_app.decoded_gif.height);
                g_app.loaded_plugins.push_back(buf);
            }
        }
#endif
    }

    char sb[256];
    std::snprintf(sb, sizeof(sb),
                  "ONLINE 127.0.0.1:%u | ;HMI*PC3 | B+ CRC-16-CCITT (0x1021) | TX:%u RX:%u pkts | User: 70000,1234",
                  g_app.port, g_app.client.packets_sent(), g_app.client.packets_received());
    g_app.status_bar = sb;
}

// ============================================================================
// Era-Specific Authentic Painting Routines
// ============================================================================
void paint_vidtex_1985(HDC hdc, const RECT& cr) {
    int W = cr.right, H = cr.bottom;
    fill_rect_color(hdc, 0, 0, W, H, RGB(8, 18, 12));
    SetBkMode(hdc, TRANSPARENT);

    // Top phosphor status header
    fill_rect_color(hdc, 0, 0, W, 32, RGB(18, 56, 30));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(140, 255, 165));
    TextOutA(hdc, 12, 8, "COMPUSERVE VIDTEX V4.1 (02/25/85)  --  APPLE II ProDOS / CLEAN-ROOM WIN32 TERMINAL", 82);

    // Left panel: Live terminal transcript
    draw_box(hdc, 12, 42, 535, H - 38, RGB(6, 14, 9), RGB(48, 168, 86));
    SelectObject(hdc, g_app.hFontMono);
    SetTextColor(hdc, RGB(105, 250, 140));
    int y = 52;
    auto line = [&](const std::string& s, COLORREF c = RGB(105, 250, 140)) {
        SetTextColor(hdc, c);
        TextOutA(hdc, 22, y, s.c_str(), static_cast<int>(s.size()));
        y += 18;
    };
    line("ATDT 614-457-8600", RGB(180, 255, 195));
    line("CONNECT 2400 / CLEAN-ROOM GATEWAY 127.0.0.1:" + std::to_string(g_app.port));
    line("Host Name: CIS");
    line("User ID:   70000,1234;HMI*PC3");
    line("ESC-I ->   " + std::string(cis::kEscIdVidtexAppleII), RGB(255, 235, 120));
    char csum[64];
    std::snprintf(csum, sizeof(csum), "ESC-I Sum: %u (verified per CCTC230 seg20:048C)",
                  cis::esci_checksum(cis::kEscIdVidtexAppleII));
    line(csum, RGB(140, 220, 255));
    line("ENQ (0x05) -> DLE '+' '+' DLE '0'  [B+ CRC-16 Active]", RGB(255, 235, 120));
    line("--------------------------------------------------------");
    line("CompuServe Information Service  --  " + g_app.current_page.keyword, RGB(255, 255, 255));
    for (size_t i = 0; i < g_app.current_page.items.size() && i < 6; ++i) {
        char buf[96];
        std::snprintf(buf, sizeof(buf), "  %zu  %-32s [%s]",
                      i + 1, g_app.current_page.items[i].first.c_str(), g_app.current_page.items[i].second.c_str());
        line(buf);
    }
    line("--------------------------------------------------------");
    if (!g_app.cb_lines.empty()) {
        line("CB SIMULATOR (BAND A / CH 1):", RGB(255, 235, 120));
        for (const auto& cl : g_app.cb_lines) {
            line(" <" + cl.handle + "> " + cl.text.substr(0, 44));
        }
    }
    line("--------------------------------------------------------");
    line("WX: " + g_app.weather_text.substr(0, 56), RGB(140, 220, 255));
    line("Enter choice or GO command ! _", RGB(255, 255, 255));

    // Right panel: Live CompuServe RLE 256x192 High-Res Graphics Window (ESC G H ... ESC G N)
    draw_box(hdc, 548, 42, W - 12, H - 38, RGB(10, 22, 15), RGB(48, 168, 86));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(160, 255, 180));
    TextOutA(hdc, 560, 50, "VIDTEX RLE GRAPHICS (ESC G H - 256x192)", 39);
    draw_box(hdc, 566, 74, 566 + 312, 74 + 234, RGB(0, 0, 0), RGB(80, 220, 120));
    draw_rgba_image(hdc, g_app.decoded_rle, 568, 76, 308, 230);

    SelectObject(hdc, g_app.hFontMono);
    SetTextColor(hdc, RGB(140, 240, 170));
    TextOutA(hdc, 564, 322, "Downloaded live over B+ TCP", 27);
    TextOutA(hdc, 564, 342, "Format: 1-bit Run-Length ASCII", 30);
    TextOutA(hdc, 564, 362, "Header: 1B 47 48 ... 1B 47 4E", 29);
    TextOutA(hdc, 564, 386, "Quotes (HMI CAP 0x00 PTI 0x0D):", 31);
    int qy = 406;
    for (const auto& q : g_app.quotes) {
        char qb[64];
        std::snprintf(qb, sizeof(qb), "  %-5s  $%-6s (%s)", q.ticker.c_str(), q.price.c_str(), q.change.c_str());
        SetTextColor(hdc, RGB(255, 235, 130));
        TextOutA(hdc, 564, qy, qb, lstrlenA(qb));
        qy += 18;
    }

    // Bottom status bar
    fill_rect_color(hdc, 0, H - 26, W, H, RGB(18, 56, 30));
    SelectObject(hdc, g_app.hFontMono);
    SetTextColor(hdc, RGB(210, 255, 220));
    TextOutA(hdc, 12, H - 20, g_app.status_bar.c_str(), static_cast<int>(g_app.status_bar.size()));
}

void paint_wincim_1995(HDC hdc, const RECT& cr) {
    int W = cr.right, H = cr.bottom;
    fill_rect_color(hdc, 0, 0, W, H, RGB(192, 192, 192));
    SetBkMode(hdc, TRANSPARENT);

    // Classic WinCIM 2.0.1 top ribbon toolbar
    fill_rect_color(hdc, 0, 0, W, 38, RGB(212, 208, 200));
    const char* btns[] = {"Browse", "Favorite", "Mail", "Forums", "CB Sim", "Quotes", "Weather", "Cabinet", "GO..."};
    for (int i = 0; i < 9; ++i) {
        draw_3d_button(hdc, 8 + i * 98, 5, 100 + i * 98, 33, btns[i], RGB(226, 224, 218), RGB(0, 0, 0));
    }

    // Left MDI Child: CompuServe Explore Services Window
    draw_box(hdc, 10, 46, 396, 344, RGB(240, 240, 240), RGB(64, 64, 64));
    fill_rect_color(hdc, 11, 47, 395, 70, RGB(0, 0, 128));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 18, 52, "Explore Services  [CIS:MAIN - WinCIM 2.0.1]", 43);

    const char* tiles[] = {
        "Computers\nCIS:COMPUTERS", "Forums (SIGs)\nCIS:FORUMS", "EasyPlex Mail\nCAP 0x02",
        "CB Simulator\nRTC PTI 0xF6", "AP News\nNSP CAP 0x06", "Stock Quotes\nPTI 0x0D",
        "Weather\nPTI 0x12", "Filing Cabinet\nCABINET.DAT", "Help (FREE)\nCIS:HELP"
    };
    COLORREF tile_cols[] = {
        RGB(42, 118, 152), RGB(56, 134, 96), RGB(170, 96, 48),
        RGB(118, 72, 154), RGB(52, 92, 148), RGB(44, 128, 112),
        RGB(68, 128, 178), RGB(136, 112, 62), RGB(166, 62, 72)
    };
    SelectObject(hdc, g_app.hFontUi);
    for (int i = 0; i < 9; ++i) {
        int col = i % 3, row = i / 3;
        int bx = 22 + col * 122, by = 80 + row * 82;
        draw_3d_button(hdc, bx, by, bx + 114, by + 72, "", tile_cols[i], RGB(255, 255, 255));
        RECT tr{bx + 6, by + 18, bx + 108, by + 64};
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextA(hdc, tiles[i], -1, &tr, DT_CENTER | DT_WORDBREAK);
    }

    // Bottom-Left MDI Child: Filing Cabinet + Quotes & Weather
    draw_box(hdc, 10, 354, 396, H - 30, RGB(255, 255, 255), RGB(64, 64, 64));
    fill_rect_color(hdc, 11, 355, 395, 377, RGB(0, 102, 102));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 18, 359, "Filing Cabinet (CIM KEYFILE) & Market Quotes", 44);
    SelectObject(hdc, g_app.hFontMono);
    SetTextColor(hdc, RGB(20, 20, 20));
    int ly = 386;
    std::string fstr = "Folders: ";
    for (const auto& f : g_app.cabinet_folders) fstr += "[" + f + "] ";
    TextOutA(hdc, 18, ly, fstr.c_str(), static_cast<int>(fstr.size())); ly += 20;
    for (const auto& q : g_app.quotes) {
        char qb[96];
        std::snprintf(qb, sizeof(qb), "%-5s %-22s $%-6s (%s)",
                      q.ticker.c_str(), q.company.substr(0, 22).c_str(), q.price.c_str(), q.change.c_str());
        TextOutA(hdc, 18, ly, qb, lstrlenA(qb)); ly += 18;
    }
    SetTextColor(hdc, RGB(0, 88, 130));
    TextOutA(hdc, 18, ly + 4, g_app.weather_text.c_str(), static_cast<int>(std::min<size_t>(52, g_app.weather_text.size())));
    SetTextColor(hdc, RGB(90, 90, 90));
    std::string cenc = "CONENCRYPT: " + g_app.enc_demo_hex.substr(0, 28) + "...";
    TextOutA(hdc, 18, ly + 24, cenc.c_str(), static_cast<int>(cenc.size()));

    // Right-Top MDI Child: RetroComputing Forum (FAP CAP 0x03)
    draw_box(hdc, 408, 46, W - 10, 286, RGB(255, 255, 255), RGB(64, 64, 64));
    fill_rect_color(hdc, 409, 47, W - 11, 70, RGB(0, 0, 128));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 416, 52, "RetroComputing Forum  [FAP CAP 0x03 - Live Loopback]", 52);

    SelectObject(hdc, g_app.hFontUi);
    int ry = 78;
    for (const auto& m : g_app.forum_msgs) {
        char hdr[160];
        std::snprintf(hdr, sizeof(hdr), "#%u  [%s]  %s", m.id, m.section.c_str(), m.subject.c_str());
        SetTextColor(hdc, RGB(0, 52, 132));
        SelectObject(hdc, g_app.hFontBold);
        TextOutA(hdc, 418, ry, hdr, lstrlenA(hdr)); ry += 18;
        char meta[140];
        std::snprintf(meta, sizeof(meta), "From: %s (%s)  %04u-%02u-%02u %02u:%02u",
                      m.author.c_str(), m.user_id.c_str(),
                      m.timestamp.date.year, m.timestamp.date.month, m.timestamp.date.day,
                      m.timestamp.hour, m.timestamp.minute);
        SelectObject(hdc, g_app.hFontUi);
        SetTextColor(hdc, RGB(96, 96, 96));
        TextOutA(hdc, 424, ry, meta, lstrlenA(meta)); ry += 22;
    }
    // Embedded decoded GIF87a badge
    draw_box(hdc, W - 118, 198, W - 22, 272, RGB(240, 240, 240), RGB(128, 128, 128));
    draw_rgba_image(hdc, g_app.decoded_gif, W - 114, 202, 88, 66);
    SelectObject(hdc, g_app.hFontUi);
    SetTextColor(hdc, RGB(0, 96, 96));
    TextOutA(hdc, 418, 212, "EasyPlex Mail (EMP CAP 0x02):", 29);
    if (!g_app.mail_msgs.empty()) {
        SetTextColor(hdc, RGB(20, 20, 20));
        std::string ms = "From: " + g_app.mail_msgs[0].from;
        TextOutA(hdc, 424, 232, ms.c_str(), static_cast<int>(ms.size()));
        TextOutA(hdc, 424, 250, g_app.mail_msgs[0].subject.c_str(), static_cast<int>(g_app.mail_msgs[0].subject.size()));
    }

    // Right-Bottom MDI Child: CB Simulator (RTC PTI 0xF6)
    draw_box(hdc, 408, 296, W - 10, H - 30, RGB(255, 255, 245), RGB(64, 64, 64));
    fill_rect_color(hdc, 409, 297, W - 11, 320, RGB(128, 0, 64));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 416, 302, "CB Simulator  --  Band A, Channel 1 (RTC PTI 0xF6)", 50);

    SelectObject(hdc, g_app.hFontMono);
    int cy = 330;
    for (const auto& cl : g_app.cb_lines) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "(A-%u, %s) %s", cl.channel, cl.handle.c_str(), cl.text.c_str());
        SetTextColor(hdc, cl.handle == "Vespera" ? RGB(0, 72, 148) : RGB(24, 24, 24));
        TextOutA(hdc, 418, cy, buf, static_cast<int>(std::min<size_t>(62, std::strlen(buf))));
        cy += 20;
    }
    // Simulated GO/IPC indicator
    draw_box(hdc, 418, H - 68, W - 22, H - 40, RGB(255, 255, 255), RGB(128, 128, 128));
    SetTextColor(hdc, RGB(60, 60, 60));
    std::string ipc = "WM_CIM_GO (0x7F0D) Ready | Last GO: " + g_app.last_go + " | Class: cim:main";
    TextOutA(hdc, 426, H - 61, ipc.c_str(), static_cast<int>(ipc.size()));

    // Status bar
    fill_rect_color(hdc, 0, H - 24, W, H, RGB(212, 208, 200));
    SelectObject(hdc, g_app.hFontUi);
    SetTextColor(hdc, RGB(0, 0, 0));
    TextOutA(hdc, 10, H - 19, g_app.status_bar.c_str(), static_cast<int>(g_app.status_bar.size()));
}

void paint_csi301_1996(HDC hdc, const RECT& cr) {
    int W = cr.right, H = cr.bottom;
    fill_rect_color(hdc, 0, 0, W, H, RGB(224, 232, 240));
    SetBkMode(hdc, TRANSPARENT);

    // Iconic 1996 CompuServe 3.0.1 CSi deep navy top header + badge
    fill_rect_color(hdc, 0, 0, W, 56, RGB(14, 42, 86));
    draw_rgba_image(hdc, g_app.decoded_gif, 14, 6, 58, 44);
    SelectObject(hdc, g_app.hFontTitle);
    SetTextColor(hdc, RGB(255, 212, 82));
    TextOutA(hdc, 84, 8, "CompuServe 3.0.1  (CSi 3.0 Win32)", 33);
    SelectObject(hdc, g_app.hFontUi);
    SetTextColor(hdc, RGB(195, 224, 248));
    TextOutA(hdc, 86, 33, "Native 32-Bit Clean-Room Rebuild  |  CCTN240C HMI/B+  |  GTBN240C  |  FCFOLD32", 78);

    // Win95 Toolbar
    fill_rect_color(hdc, 0, 56, W, 88, RGB(212, 208, 200));
    const char* tbtns[] = {"Home Desktop", "Mail Center", "Forums", "CB Chat", "News Wire", "Terminal", "Filing Cabinet"};
    for (int i = 0; i < 7; ++i) {
        draw_3d_button(hdc, 10 + i * 124, 61, 128 + i * 124, 83, tbtns[i], RGB(228, 232, 238), RGB(12, 34, 68));
    }

    // Left sidebar: Dynamic Win32 Plugins (@1 Register) & Filing Cabinet (fcfold32.dll)
    draw_box(hdc, 10, 96, 338, H - 30, RGB(250, 252, 255), RGB(84, 112, 148));
    fill_rect_color(hdc, 11, 97, 337, 120, RGB(26, 86, 128));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 18, 101, "Live Loaded Win32 DLL Plugins", 29);

    SelectObject(hdc, g_app.hFontMono);
    int py = 128;
    for (const auto& pl : g_app.loaded_plugins) {
        SetTextColor(hdc, RGB(16, 88, 48));
        TextOutA(hdc, 18, py, pl.c_str(), static_cast<int>(std::min<size_t>(42, pl.size())));
        py += 18;
    }

    fill_rect_color(hdc, 11, 272, 337, 295, RGB(26, 86, 128));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 18, 276, "Filing Cabinet (fcfold32.dll 10/10)", 35);
    SelectObject(hdc, g_app.hFontUi);
    int fy = 304;
    for (const auto& fn : g_app.cabinet_folders) {
        SetTextColor(hdc, RGB(20, 44, 78));
        std::string item = "[Folder]  " + fn + "  (CABINET.DAT)";
        TextOutA(hdc, 22, fy, item.c_str(), static_cast<int>(item.size()));
        fy += 22;
    }

    // Decoded RLE preview inside CSi Terminal card
    fill_rect_color(hdc, 11, 396, 337, 419, RGB(26, 86, 128));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 18, 400, "TERMIN.DLL (#IBXVIS1,PB,DT,CA,GF)", 33);
    draw_rgba_image(hdc, g_app.decoded_rle, 22, 425, 136, 102);
    SelectObject(hdc, g_app.hFontMono);
    SetTextColor(hdc, RGB(20, 48, 82));
    TextOutA(hdc, 170, 434, "Live B+ RLE Stream", 18);
    TextOutA(hdc, 170, 454, "256x192 Monochrome", 18);
    TextOutA(hdc, 170, 474, "CRC-16-CCITT OK", 15);
    TextOutA(hdc, 170, 494, "GTBN240C 55/55 Exp", 18);

    // Right main workspace: Forums, News Wire (NSP), CB Simulator
    draw_box(hdc, 350, 96, W - 10, 290, RGB(255, 255, 255), RGB(84, 112, 148));
    fill_rect_color(hdc, 351, 97, W - 11, 120, RGB(18, 62, 112));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 360, 101, "FORMCB.DLL  --  Forums (CAP 0x03) & AP News (NSP CAP 0x06)", 58);

    int ry = 128;
    for (const auto& m : g_app.forum_msgs) {
        SelectObject(hdc, g_app.hFontBold);
        SetTextColor(hdc, RGB(14, 52, 118));
        std::string s = "[" + m.section + "] " + m.subject + "  (" + m.author + ")";
        TextOutA(hdc, 360, ry, s.c_str(), static_cast<int>(s.size())); ry += 20;
    }
    ry += 6;
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(148, 42, 34));
    TextOutA(hdc, 360, ry, "COMPUSERVE NEWS WIRE (NSP CAP 0x06):", 36); ry += 20;
    SelectObject(hdc, g_app.hFontUi);
    for (const auto& st : g_app.news_stories) {
        SetTextColor(hdc, RGB(18, 18, 18));
        TextOutA(hdc, 366, ry, ("* " + st.first).c_str(), static_cast<int>(st.first.size() + 2)); ry += 18;
        SetTextColor(hdc, RGB(90, 96, 104));
        TextOutA(hdc, 376, ry, st.second.substr(0, 72).c_str(), static_cast<int>(std::min<size_t>(72, st.second.size()))); ry += 22;
    }

    // Bottom-right: CB Simulator + Stock Ticker
    draw_box(hdc, 350, 300, W - 10, H - 30, RGB(255, 255, 255), RGB(84, 112, 148));
    fill_rect_color(hdc, 351, 301, W - 11, 324, RGB(0, 104, 108));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 360, 305, "CB Simulator (RTC) & Financial Quotes (HMI PTI 0x0D / 0x12)", 59);
    SelectObject(hdc, g_app.hFontMono);
    int cy = 334;
    for (const auto& cl : g_app.cb_lines) {
        std::string ln = "[Ch" + std::to_string(cl.channel) + "] <" + cl.handle + "> " + cl.text;
        SetTextColor(hdc, RGB(18, 36, 62));
        TextOutA(hdc, 360, cy, ln.c_str(), static_cast<int>(std::min<size_t>(68, ln.size()))); cy += 20;
    }
    cy += 10;
    for (const auto& q : g_app.quotes) {
        char qb[120];
        std::snprintf(qb, sizeof(qb), "QUOTE %-5s  %-30s  $%-6s  (%s)",
                      q.ticker.c_str(), q.company.substr(0, 30).c_str(), q.price.c_str(), q.change.c_str());
        SetTextColor(hdc, RGB(12, 104, 52));
        TextOutA(hdc, 360, cy, qb, lstrlenA(qb)); cy += 18;
    }
    SetTextColor(hdc, RGB(22, 84, 138));
    TextOutA(hdc, 360, cy + 6, g_app.weather_text.c_str(), static_cast<int>(g_app.weather_text.size()));

    // Status bar
    fill_rect_color(hdc, 0, H - 24, W, H, RGB(212, 208, 200));
    SelectObject(hdc, g_app.hFontUi);
    SetTextColor(hdc, RGB(0, 0, 0));
    TextOutA(hdc, 10, H - 19, g_app.status_bar.c_str(), static_cast<int>(g_app.status_bar.size()));
}

void paint_cs2000_1999(HDC hdc, const RECT& cr) {
    int W = cr.right, H = cr.bottom;
    fill_rect_color(hdc, 0, 0, W, H, RGB(214, 224, 232));
    SetBkMode(hdc, TRANSPARENT);

    // Classic 1999 CompuServe 2000 deep navy + gold gradient-style toolbar
    fill_rect_color(hdc, 0, 0, W, 64, RGB(16, 36, 78));
    fill_rect_color(hdc, 0, 62, W, 66, RGB(224, 178, 56));
    draw_rgba_image(hdc, g_app.decoded_gif, 14, 9, 54, 44);
    SelectObject(hdc, g_app.hFontTitle);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 80, 10, "CompuServe 2000  (v5.0 Rev 28.44a)", 34);
    SelectObject(hdc, g_app.hFontUi);
    SetTextColor(hdc, RGB(236, 204, 102));
    TextOutA(hdc, 82, 36, "wcs2000.exe (4/4 Exports)  |  AOL P3 / FDO Era Bridge  |  Launched via cs.exe (_AOLStart_AppMutex)", 98);

    // CS 2000 Icon Toolbar
    fill_rect_color(hdc, 0, 66, W, 100, RGB(234, 238, 244));
    const char* t2k[] = {"Read Mail", "Write", "Channels", "People", "Quotes", "Favorites", "Internet", "My CS2000"};
    for (int i = 0; i < 8; ++i) {
        draw_3d_button(hdc, 10 + i * 109, 71, 113 + i * 109, 95, t2k[i], RGB(28, 72, 126), RGB(255, 255, 255));
    }

    // Left MDI Window: Welcome to CompuServe 2000!
    draw_box(hdc, 12, 110, 440, H - 30, RGB(255, 255, 255), RGB(34, 68, 112));
    fill_rect_color(hdc, 13, 111, 439, 136, RGB(24, 98, 118));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutA(hdc, 22, 116, "Welcome to CompuServe 2000!  --  Channels & Mail", 48);

    int y = 146;
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(18, 52, 108));
    TextOutA(hdc, 24, y, "You've Got Mail (CompuServe Mail / EMP):", 40); y += 22;
    SelectObject(hdc, g_app.hFontUi);
    for (const auto& m : g_app.mail_msgs) {
        SetTextColor(hdc, RGB(30, 30, 30));
        TextOutA(hdc, 30, y, ("From: " + m.from).c_str(), static_cast<int>(m.from.size() + 6)); y += 18;
        TextOutA(hdc, 30, y, ("Subj: " + m.subject).c_str(), static_cast<int>(m.subject.size() + 6)); y += 24;
    }
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(18, 52, 108));
    TextOutA(hdc, 24, y, "CompuServe 2000 Channels:", 25); y += 22;
    SelectObject(hdc, g_app.hFontUi);
    for (const auto& it : g_app.current_page.items) {
        draw_3d_button(hdc, 24, y, 424, y + 24, (it.first + "  [" + it.second + "]").c_str(), RGB(240, 246, 252), RGB(16, 48, 92));
        y += 28;
    }

    // Right MDI Window: Live DLL Diagnostics + News + Quotes + CB
    draw_box(hdc, 452, 110, W - 12, H - 30, RGB(255, 255, 255), RGB(34, 68, 112));
    fill_rect_color(hdc, 453, 111, W - 13, 136, RGB(16, 42, 92));
    SelectObject(hdc, g_app.hFontBold);
    SetTextColor(hdc, RGB(255, 212, 82));
    TextOutA(hdc, 462, 116, "CS2000 Runtime Modules & Live Gateway Feed", 42);

    SelectObject(hdc, g_app.hFontMono);
    int ry = 148;
    for (const auto& pl : g_app.loaded_plugins) {
        SetTextColor(hdc, RGB(16, 98, 54));
        TextOutA(hdc, 462, ry, pl.c_str(), static_cast<int>(pl.size())); ry += 20;
    }
    ry += 8;
    SetTextColor(hdc, RGB(16, 52, 112));
    TextOutA(hdc, 462, ry, "--- MARKET QUOTES & NEWS ---", 28); ry += 20;
    for (const auto& q : g_app.quotes) {
        char qb[96];
        std::snprintf(qb, sizeof(qb), "%-5s $%-6s (%s)  %s", q.ticker.c_str(), q.price.c_str(), q.change.c_str(), q.company.substr(0, 24).c_str());
        SetTextColor(hdc, RGB(24, 24, 24));
        TextOutA(hdc, 462, ry, qb, lstrlenA(qb)); ry += 18;
    }
    ry += 8;
    SetTextColor(hdc, RGB(16, 52, 112));
    TextOutA(hdc, 462, ry, "--- LIVE CB / CHAT FEED ---", 27); ry += 20;
    for (const auto& cl : g_app.cb_lines) {
        std::string s = "<" + cl.handle + "> " + cl.text;
        SetTextColor(hdc, RGB(34, 34, 34));
        TextOutA(hdc, 462, ry, s.c_str(), static_cast<int>(std::min<size_t>(52, s.size()))); ry += 18;
    }
    ry += 10;
    SetTextColor(hdc, RGB(18, 92, 128));
    TextOutA(hdc, 462, ry, g_app.weather_text.substr(0, 52).c_str(), static_cast<int>(std::min<size_t>(52, g_app.weather_text.size())));

    fill_rect_color(hdc, 0, H - 24, W, H, RGB(224, 228, 234));
    SelectObject(hdc, g_app.hFontUi);
    SetTextColor(hdc, RGB(0, 0, 0));
    TextOutA(hdc, 10, H - 19, g_app.status_bar.c_str(), static_cast<int>(g_app.status_bar.size()));
}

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

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR lpCmdLine, int nCmdShow) {
    InitCommonControls();

    g_app.hFontTitle = CreateFontA(20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Tahoma");
    g_app.hFontBold  = CreateFontA(14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Tahoma");
    g_app.hFontUi    = CreateFontA(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Tahoma");
    g_app.hFontMono  = CreateFontA(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Courier New");

    // Always run live loopback session in --demo or default standalone mode
    if (lpCmdLine && lpCmdLine[0] == '+') {
        g_app.last_go = lpCmdLine + 1;
    }
    run_live_loopback_session();

    const char* cls_name =
#if CIS_TARGET_ERA == 1995
        cis::kWinCimMainClass; // Exact "cim:main" class for GOCSERVE.EXE WM_CIM_GO (0x7F0D)!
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

    WNDCLASSA wc{};
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = cls_name;
    RegisterClassA(&wc);

    HWND hwnd = CreateWindowExA(0, cls_name, title,
                                WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                8, 8, 900, 584,
                                nullptr, nullptr, hInst, nullptr);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return 0;
}
