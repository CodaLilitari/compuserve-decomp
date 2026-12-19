// Included inside multi_era_ui.cpp's anonymous namespace for its loopback session.
namespace desktop {
using namespace classic;
constexpr bool terminal = CIS_TARGET_ERA == 1985;
constexpr bool cim = CIS_TARGET_ERA == 1995;
constexpr bool csi = CIS_TARGET_ERA == 1996;
constexpr bool twoK = CIS_TARGET_ERA == 1999;
constexpr int barHeight = terminal ? 0 : cim ? 42 : csi ? 32 : 68;
constexpr int field = 400, items = 401, detail = 402, accept = 403, address = 404,
              desktopLabel = 405, artwork = 406, banner = 407, tabs = 408, sidebar = 500;
constexpr const char* panelClass = "CIS.Service";
HWND workspace = nullptr, tips = nullptr;
HFONT displayFont = nullptr, terminalFont = nullptr;
cis::ImageRGBA tiles[12], header;
bool hasArt = false;
constexpr int browserButton=409, arrangeIcons=410, fixedFont=411, unavailable=412;
bool fixedWidth=false;
constexpr int ribbonIds[]={Help,Places,Find,Home,Go,Stocks,Forecast,Inbox,Outbox,Cabinet,browserButton,Addresses,Quit};
HICON ribbonIcons[std::size(ribbonIds)]{};
HICON extraIcons[16]{};
HICON newsIcons[8]{};
#if CIS_TARGET_ERA == 1995
#include "wincim_options.h"
#endif
HICON localIcon=nullptr;
int termPage = Home;
std::string entry, termMessage;

constexpr int sideIds[]={MainMenu,Go,Find,Inbox,Cabinet,Help};
std::vector<BYTE> localResources;

// Only read the supported build. No library load, installer invocation or cache.
bool verifiedBytes(const wchar_t* path, const BYTE (&expected)[32], std::vector<BYTE>& data) {
    const DWORD size=static_cast<DWORD>(data.size());
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD got = 0;
    LARGE_INTEGER bytes{};
    bool ok = GetFileType(file)==FILE_TYPE_DISK && GetFileSizeEx(file,&bytes) &&
              bytes.QuadPart == size && ReadFile(file,data.data(),size,&got,nullptr) && got==size;
    CloseHandle(file);
    if (!ok) return false;
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0) return false;
    BYTE hash[32]{};
    BCRYPT_HASH_HANDLE h = nullptr;
    ok = BCryptCreateHash(algorithm,&h,nullptr,0,nullptr,0,0)>=0 &&
         BCryptHashData(h,data.data(),size,0)>=0 && BCryptFinishHash(h,hash,sizeof hash,0)>=0;
    if (h) BCryptDestroyHash(h);
    BCryptCloseAlgorithmProvider(algorithm,0);
    return ok && std::memcmp(hash,expected,sizeof hash)==0;
}

// Each digest selects a single exact build. Offsets and dimensions below are
// valid only in that verified data buffer. No executable image is mapped.
constexpr BYTE iconDigest[] = {0x4a,0x26,0x45,0x25,0x02,0x7b,0x7b,0x83,
        0x51,0xd5,0xf7,0x64,0xf6,0x2b,0x1d,0xde,0xc6,0xb0,0x9c,0x7c,0xba,0xa1,0xeb,0xef,
        0xd7,0xcd,0x8a,0x65,0x28,0xe7,0x6e,0xa2};
constexpr BYTE exploreDigest[] = {0x78,0x02,0x50,0xb9,0x8d,0x08,0xb9,0x26,
        0xfd,0x22,0x9b,0x3f,0x3a,0xac,0x54,0xab,0x73,0xbd,0xc5,0xc6,0x19,0x0c,0xc4,0x68,
        0x06,0x05,0x39,0xab,0x74,0x98,0x5f,0xa3};
constexpr BYTE csiDigest[] = {0x67,0xf3,0x5b,0xe1,0x7b,0x5e,0x8f,0xb9,0xad,0xd9,0x49,0x7f,0x20,0xa9,0xdf,0x90,0xde,0xa6,0x2d,0x50,0x13,0x42,0x3e,0x54,0x34,0x59,0x04,0x01,0x96,0xa9,0x74,0x2a};
constexpr BYTE twoKDigest[] = {0xcf,0xe3,0x75,0x01,0x2a,0x21,0x03,0xde,0x52,0x44,0x48,0xa7,0xde,0x75,0xd1,0x8b,0x77,0x48,0x60,0xe6,0xee,0xa4,0xf9,0xda,0x48,0xb9,0x1e,0x25,0x56,0x85,0x06,0x77};

bool importRibbon(const wchar_t* path) {
    std::vector<BYTE> data(1272992);
    if (!verifiedBytes(path,iconDigest,data)) return false;
    // RT_ICON DIB offsets for the pinned Win16 NE file. See docs/REVERSE_ENGINEERING.md.
    constexpr unsigned offsets[]={0x1261a0,0x1237a0,0x123aa0,0x123da0,0x1240a0,
        0x1243a0,0x1246a0,0x1249a0,0x124ca0,0x124fa0,0x1252a0,0x1366a0,0x1270a0};
    static_assert(std::size(offsets)==std::size(ribbonIds));
    auto icon=[&](unsigned pos) {
        return CreateIconFromResourceEx(data.data()+pos,768,TRUE,0x00030000,32,32,LR_DEFAULTCOLOR);
    };
    localIcon=icon(0x1210a0);
    for(size_t i=0;i<std::size(offsets);++i) ribbonIcons[i]=icon(offsets[i]);
    // Toolbox 65-70, Select Folder 51 and News Headline 98.
    constexpr unsigned newsOffsets[]={0x12d0a0,0x12d3a0,0x12d6a0,0x12d9a0,0x12dca0,0x12dfa0,0x12a6a0,0x1333a0};
    for (size_t i=0;i<std::size(newsOffsets);++i) newsIcons[i]=icon(newsOffsets[i]);
    return localIcon && std::all_of(std::begin(newsIcons),std::end(newsIcons),[](HICON h){return h!=nullptr;})
        && std::all_of(std::begin(ribbonIcons),std::end(ribbonIcons),[](HICON h){return h!=nullptr;});
}

// Optional 2.0.1 icon library. Pin the complete NE file before reading any DIB.
constexpr BYTE libraryDigest[]={0x11,0xa6,0x12,0xa4,0x03,0x4f,0x65,0x84,
    0xe8,0x57,0x26,0x57,0x5e,0xdf,0x0d,0x83,0x32,0x1b,0x1a,0x2e,0x6a,0x84,0x8c,0x1f,
    0x63,0x06,0xff,0x2c,0x82,0xe5,0x5a,0x35};
bool importLibrary(const wchar_t* path,HICON (&icons)[16]) {
    std::vector<BYTE> data(15904);
    if (!verifiedBytes(path,libraryDigest,data)) return false;
    HICON decoded[16]{};
    for (size_t i=0;i<std::size(decoded);++i) {
        decoded[i]=CreateIconFromResourceEx(data.data()+0xf20+i*752,752,TRUE,0x30000,32,32,LR_DEFAULTCOLOR);
        if (!decoded[i]) {
            for (auto icon:decoded) if (icon) DestroyIcon(icon);
            return false;
        }
    }
    for (size_t i=0;i<std::size(decoded);++i) {
        if (icons[i]) DestroyIcon(icons[i]);
        icons[i]=decoded[i];
    }
    return true;
}

bool importExplore(const wchar_t* path) {
    std::vector<BYTE> data(44079);
    if (!verifiedBytes(path,exploreDigest,data)) return false;

    cis::ImageRGBA top, sheet;
    if (!cis::gif_decode(data.data()+255,9606,top) || top.width!=1868 || top.height!=180 ||
        !cis::gif_decode(data.data()+9861,34097,sheet) || sheet.width!=424 || sheet.height!=276)
        return false;
    auto extract = [](cis::ImageRGBA& dst, const cis::ImageRGBA& src, int x, int y, int w, int hgt) {
        dst.width=w; dst.height=hgt; dst.rgba.resize(w*hgt*4);
        for (int j=0;j<hgt;++j)
            std::memcpy(&dst.rgba[j*w*4],&src.rgba[((y+j)*src.width+x)*4],w*4);
    };
    extract(header,top,0,0,467,45);
    for (int i=0;i<12;++i) extract(tiles[i],sheet,(i%4)*106,(i/4)*69,106,69);
    return true;
}


bool validateFile(const std::wstring& file, DWORD bytes, const BYTE (&hash)[32]) {
    std::vector<BYTE> data(bytes);
    return verifiedBytes(file.c_str(),hash,data);
}

art_setup::Paths configure(HWND owner) {
    using art_setup::choose;
    if (cim) return choose(owner,L"WinCIM-2.0.1",L"WinCIM 2.0.1",
        L"Choose any files you have. Disk 2 provides Explore pictures. The application and optional library provide ribbon icons.",
        {{L"EXPLORE.LIB  (disk 2)",L"*.lib",[](const std::wstring& p){return validateFile(p,44079,exploreDigest);}},
         {L"WINCIM.EXE  (original installation)",L"*.exe",[](const std::wstring& p){return validateFile(p,1272992,iconDigest);}},
         {L"CIMICONS.DLL  (extra ribbon icons)",L"*.dll",[](const std::wstring& p){return validateFile(p,15904,libraryDigest);}}},owner!=nullptr);
    if (csi) return choose(owner,L"CompuServe-3.0.1",L"CompuServe 3.0.1",
        L"Choose WINCIMR.DLL from CompuServe 3.0.1 to use the Home Desktop buttons and splash screen.",
        {{L"WINCIMR.DLL",L"*.dll",[](const std::wstring& p){return validateFile(p,3469824,csiDigest);}}},owner!=nullptr);
    if (twoK) return choose(owner,L"CompuServe-2000-5.0",L"CompuServe 2000 5.0",
        L"Choose resource.dll from your CompuServe 2000 5.0 installation for the splash screen and icon.",
        {{L"resource.dll",L"*.dll",[](const std::wstring& p){return validateFile(p,479232,twoKDigest);}}},owner!=nullptr);
    return {};
}

std::wstring sourcePath(const wchar_t* key) {
    wchar_t file[32768]{};
    DWORD n=GetEnvironmentVariableW(key,file,32768);
    return n && n<32768 ? file:L"";
}

bool loadArtwork(bool interactive=false) {
    if (terminal) return true;
    art_setup::Paths sources;
    if (cim) sources={sourcePath(L"WINCIM_EXPLORE_LIB"),sourcePath(L"WINCIM_ICON_SOURCE"),sourcePath(L"WINCIM_ICON_LIBRARY")};
    else sources={sourcePath(csi?L"CS3_RESOURCE_FILE":L"CS2000_RESOURCE_FILE")};
    if (interactive && std::all_of(sources.begin(),sources.end(),[](auto& x){return x.empty();}))
        sources=configure(nullptr);
    if (cim) {
        hasArt=!sources[0].empty() && importExplore(sources[0].c_str());
        bool ribbon=sources[1].empty() || importRibbon(sources[1].c_str());
        bool library=sources[2].empty() || importLibrary(sources[2].c_str(),extraIcons);
        return (sources[0].empty() || hasArt) && ribbon && library;
    }
    if (sources[0].empty()) return true;
    localResources.resize(csi?3469824:479232);
    if (!verifiedBytes(sources[0].c_str(),csi?csiDigest:twoKDigest,localResources)) {
        localResources.clear();
        return false;
    }
    if (twoK) localIcon=CreateIconFromResourceEx(localResources.data()+101416,2216,TRUE,0x00030000,32,32,LR_DEFAULTCOLOR);
    hasArt=true;
    return !twoK || localIcon;
}

// All selected RT_BITMAPs here are uncompressed, eight-bit DIBs with 256 palette entries.
void displayResource(HDC dc,size_t offset,int x,int y,int w,int h,int sx=0) {
    if (localResources.empty()) return;
    const auto* dib=reinterpret_cast<const BITMAPINFO*>(localResources.data()+offset);
    StretchDIBits(dc,x,y,w,h,sx,0,w,h,localResources.data()+offset+1064,dib,DIB_RGB_COLORS,SRCCOPY);
}

LRESULT CALLBACK splashProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_TIMER || msg==WM_LBUTTONDOWN || msg==WM_KEYDOWN) {
        DestroyWindow(hwnd); return 0;
    }
    if (msg==WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(hwnd,&ps);
        displayResource(dc,csi?2941636:195464,0,0,csi?420:414,csi?243:214);
        EndPaint(hwnd,&ps);
        return 0;
    }
    return DefWindowProcA(hwnd,msg,w,l);
}
void splash(HWND owner) {
    if (!hasArt || !(csi||twoK)) return;
    WNDCLASSA wc{}; wc.hInstance=g_app.hInst; wc.lpfnWndProc=splashProc;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW); wc.lpszClassName="CIS.LocalSplash";
    RegisterClassA(&wc);
    RECT r{}; GetWindowRect(owner,&r);
    int w=csi?420:414, h=csi?243:214;
    HWND win=CreateWindowExA(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,"",WS_POPUP,
        (r.left+r.right-w)/2,(r.top+r.bottom-h)/2,w,h,owner,nullptr,g_app.hInst,nullptr);
    if (win) {
        ShowWindow(win,SW_SHOWNOACTIVATE);
        if (!SetTimer(win,1,1700,nullptr)) DestroyWindow(win);
    }
}

void releaseIcons() {
    for (auto& icon:newsIcons) {
        if (icon) DestroyIcon(icon);
        icon=nullptr;
    }
    for (auto& icon:extraIcons) {
        if (icon) DestroyIcon(icon);
        icon=nullptr;
    }
    for (auto& icon:ribbonIcons) {
        if (icon) DestroyIcon(icon);
        icon=nullptr;
    }
    if (localIcon) DestroyIcon(localIcon);
    localIcon=nullptr;
}

struct Row {
    std::string name, body;
    int link = 0;
};
using Rows = std::vector<Row>;

Rows contents(int id) {
    Rows rows;
    auto link = [&](int cmd) { rows.push_back({label(cmd),"",cmd}); };
    switch(id) {
    case Places: case Find: case Go:
        for (auto& f : kDefaultFavorites)
            rows.push_back({f.title, f.keyword, resolve(f.keyword)});
        if (id==Find) for (auto& s : sections) link(s.id);
        break;
    case MainMenu:
        for (auto& v : g_app.current_page.items) rows.push_back({v.first,v.second,resolve(v.second)});
        break;
    case News: case Category:
        for (auto& v : g_app.news_stories) rows.push_back({v.first,v.second});
        if (id==Category) rows.push_back({"Weather",g_app.weather_text});
        break;
    case Forums:
        for (auto& f : g_app.forum_msgs)
            rows.push_back({f.subject,"From: "+f.author+"   "+f.user_id+"\r\nSection: "+f.section+"\r\n\r\n"+f.body});
        break;
    case Inbox:
        for (auto& m : g_app.mail_msgs)
            rows.push_back({m.subject,"From: "+m.from+"\r\nTo: "+m.to+"\r\n\r\n"+m.body});
        break;
    case Addresses:
        for (auto& m : g_app.mail_msgs) rows.push_back({m.from,m.from});
        break;
    case Outbox: rows.push_back({"No outgoing mail","The Out-Basket is empty."}); break;
    case Stocks:
        for (auto& s : g_app.quotes)
            rows.push_back({s.ticker+"    "+s.price+"    "+s.change,s.company+"\r\n\r\n"+s.price+"   "+s.change});
        break;
    case Forecast: rows.push_back({"Columbus, OH",g_app.weather_text}); break;
    case Chat: {
        std::string transcript;
        for (auto& line : g_app.cb_lines) transcript += "<"+line.handle+"> "+line.text+"\r\n";
        rows.push_back({"Band A    Channel 1",transcript}); break;
    }
    case Cabinet:
        for (auto& folder : g_app.cabinet_folders) {
            int target = normalize(folder)=="INBOX"? Inbox : normalize(folder)=="FORUMS"? Forums : 0;
            rows.push_back({folder,target?"Double-click to open.":"Local filing cabinet folder.",target});
        }
        break;
    case Tasks: rows.push_back({"No pending items","The To-Do List is empty."}); break;
    case Help:
        rows.push_back({"Using CompuServe","Select a service or press Ctrl+G and enter a keyword such as MAIL, WEATHER, QUOTES or FORUMS.\r\n\r\nUse Enter to open a selection. Press Esc to close the active service.\r\n\r\nThis recreation uses only the local demonstration service."});
        link(Places); link(Accounts); break;
    case Accounts:
        rows.push_back({"Local session",g_app.online ? "Connected to the local demonstration service.\r\n\r\nMember ID: 70000,1234" :
            "The local service could not be started."}); break;
    case Computing: link(Forums); link(Graphic); link(Help); break;
    case Finance: link(Stocks); break;
    case Media: link(News); link(Graphic); break;
    case Leisure: case Entertainment: link(Chat); link(Graphic); break;
    case Travel: link(Forecast); break;
    case Education: case Professional: link(Forums); link(News); break;
    case Channels: case Home: for (auto& s : sections) link(s.id); break;
    case Internet: case Sports: case Shopping:
        rows.push_back({label(id),"This service is unavailable in the local edition."}); link(MainMenu); break;
    }
    if (rows.empty()) rows.push_back({"No items","No items are available from the local service."});
    return rows;
}

HWND control(HWND parent, int id, const char* cls, const char* text, DWORD style,
             int x, int y, int w, int h, DWORD ex=0) {
    HWND child=CreateWindowExA(ex,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),g_app.hInst,nullptr);
    SendMessageA(child,WM_SETFONT,reinterpret_cast<WPARAM>(g_app.hFontUi),TRUE);
    return child;
}

HWND button(HWND parent,int id,const char* name,int x,int y,int w,int h,bool owner=true) {
    HWND b = control(parent,id,"BUTTON",name,WS_TABSTOP|(owner?BS_OWNERDRAW:BS_PUSHBUTTON),x,y,w,h);
    if (tips && !twoK && (id<Category || (cim && id>=430 && id<440))) {
        TOOLINFOA ti{}; ti.cbSize=sizeof(ti); ti.hwnd=parent;
        ti.uFlags=TTF_SUBCLASS|TTF_IDISHWND; ti.uId=reinterpret_cast<UINT_PTR>(b);
        ti.lpszText=const_cast<char*>(name);
        SendMessageA(tips,TTM_ADDTOOLA,0,reinterpret_cast<LPARAM>(&ti));
    }
    return b;
}

void illustrate(const DRAWITEMSTRUCT& d) {
    HDC dc=d.hDC;
    int save=SaveDC(dc);
    RECT r=d.rcItem;
    int id=d.CtlID;
    bool down=(d.itemState & ODS_SELECTED)!=0;
    char name[96]={};
    GetWindowTextA(d.hwndItem,name,sizeof name);
    FillRect(dc,&r,GetSysColorBrush(COLOR_BTNFACE));
    DrawEdge(dc,&r,down?EDGE_SUNKEN:EDGE_RAISED,BF_RECT|BF_ADJUST);
    if (down) OffsetRect(&r,1,1);
    int w=r.right-r.left,h=r.bottom-r.top;
    if (id==banner) {
        if (hasArt) draw_rgba_image(dc,header,r.left,r.top,w,h);
        else {
            wash(dc,r,RGB(76,149,255),white);
            caption(dc,{3,2,78,r.bottom},"click here",g_app.hFontBold,ink);
            emblem(dc,Computing,77,5,48,h-5);
            caption(dc,{126,0,r.right-96,r.bottom},"Explore CompuServe",displayFont,ink);
            caption(dc,{r.right-99,6,r.right,38},"Member Services\nTools & Events",g_app.hFontSmall,navy,DT_CENTER);
        }
    } else if (id>=Category && id<=Shopping) {
        if (hasArt) draw_rgba_image(dc,tiles[id-Category],r.left,r.top,w,h);
        else {
            wash(dc,{r.left,r.top,r.right,r.bottom-16},RGB(67,146,252),white);
            fill_rect_color(dc,r.left,r.bottom-16,r.right,r.bottom,white);
            emblem(dc,id,(r.right-58)/2,4,58,h-19);
            caption(dc,{0,r.bottom-17,r.right+2,r.bottom},name,g_app.hFontSmall,0);
        }
    } else if (csi && hasArt && id>=sidebar) {
        for (size_t i=0;i<std::size(sideIds);++i) if (id==sidebar+sideIds[i])
            displayResource(dc,1990568+i*14676,0,0,126,54,down?126:0);
    } else if (id>=sidebar) {
        fill_grad_h(dc,r.left,r.top,r.right,r.bottom,RGB(47,58,122),RGB(18,15,101));
        emblem(dc,id-sidebar,5,9,39,34);
        caption(dc,{40,4,r.right-5,r.bottom-7},name,g_app.hFontUi,white,DT_RIGHT|DT_BOTTOM|DT_SINGLELINE);
    } else if (twoK) {
        wash(dc,r,id==Inbox || id==Write ? RGB(47,107,175):RGB(77,98,124),RGB(13,37,75));
        caption(dc,r,name,g_app.hFontBold,(d.itemState&ODS_DISABLED)?silver:(id==MainMenu||id==Inbox)?gold:white);
    } else {
        if (csi) wash(dc,r,RGB(62,68,114),RGB(9,9,38));
        HICON icon=nullptr;
#if CIS_TARGET_ERA == 1995
        icon=prefs::extra(id);
        id=prefs::image(id);
#endif
        if(cim) for(size_t i=0;i<std::size(ribbonIds);++i) if(ribbonIds[i]==id) icon=ribbonIcons[i];
        if (icon) DrawIconEx(dc,r.left+(w-32)/2,r.top+(h-32)/2,icon,32,32,0,nullptr,DI_NORMAL);
        else emblem(dc,id==browserButton?Internet:id==Home?Go:cim && id==Go?Start:id,
                    r.left+2,r.top+2,w-4,h-4);
    }
    if (d.itemState & ODS_FOCUS) { InflateRect(&r,-1,-1); DrawFocusRect(dc,&r); }
    RestoreDC(dc,save);
}

void status(const std::string& s) {
    if (g_app.hwndStatus)
        SendMessageA(g_app.hwndStatus,SB_SETTEXTA,0,reinterpret_cast<LPARAM>(s.c_str()));
}

struct View {
    int id;
    Rows rows;
    std::vector<size_t> visible;
};

void navigate(int id);
void closePanel(HWND panel) {
    if (csi) navigate(Home);
    else SendMessageA(workspace,WM_MDIDESTROY,reinterpret_cast<WPARAM>(panel),0);
}

std::string input(HWND edit) {
    char data[256]={};
    GetWindowTextA(edit,data,sizeof data);
    return data;
}

#if CIS_TARGET_ERA == 1995
#include "wincim_services.inc"
namespace news { bool filed(HWND,int,int&); }
#include "wincim_mail.inc"
#include "wincim_preferences.inc"
#include "wincim_terminal.inc"
#include "wincim_news.inc"
#endif

void selectRow(HWND panel, View& v, bool open) {
    int idx=static_cast<int>(SendDlgItemMessageA(panel,items,LB_GETCURSEL,0,0));
    if (idx<0 || static_cast<size_t>(idx)>=v.visible.size()) return;
    const Row& row=v.rows[v.visible[idx]];
    if (open && row.link) { navigate(row.link); return; }
    SetDlgItemTextA(panel,detail,row.body.c_str());
    if (v.id==Go) SetDlgItemTextA(panel,field,row.body.c_str());
}

void populate(HWND panel, View& v) {
    std::string query = v.id==Find ? normalize(input(GetDlgItem(panel,field))) : "";
    HWND list=GetDlgItem(panel,items);
    SendMessageA(list,LB_RESETCONTENT,0,0);
    v.visible.clear();
    for (size_t i=0;i<v.rows.size();++i) {
        const auto& row=v.rows[i];
        if (!query.empty() && normalize(row.name+" "+row.body).find(query)==std::string::npos) continue;
        v.visible.push_back(i);
        SendMessageA(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(row.name.c_str()));
    }
    SendMessageA(list,LB_SETCURSEL,0,0);
    if (v.id!=Go) selectRow(panel,v,false);
    if (v.visible.empty()) SetDlgItemTextA(panel,detail,"No matches.");
}

void reposition(HWND parent,int id,int x,int y,int w,int h) {
    if (HWND child=GetDlgItem(parent,id)) MoveWindow(child,x,y,std::max(1,w),std::max(1,h),TRUE);
}

void arrangePanel(HWND panel, View& v) {
#if CIS_TARGET_ERA == 1995
    if (prefs::viewing(panel)) { prefs::arrange(panel); return; }
#endif
    RECT r{}; GetClientRect(panel,&r);
    int w=r.right,h=r.bottom;
    if (v.id==Home && cim) {
        int left=(w-471)/2, top=(h-289)/2;
        reposition(panel,banner,left,top,471,49);
        for(int i=0;i<12;++i)
            reposition(panel,sections[i].id,left+(i%4)*120,top+60+(i/4)*78,111,73);
        return;
    }
    if (v.id==Graphic || v.id==Settings) return;
    int y=9;
    if (GetDlgItem(panel,tabs)) { reposition(panel,tabs,1,0,w-2,h); y=32; }
    if (GetDlgItem(panel,field)) {
        reposition(panel,field,10,y,w-106,24);
        reposition(panel,accept,w-88,y-1,78,26); y+=32;
    }
    if (twoK && v.id==Home) {
        reposition(panel,items,10,63,185,h-73);
        reposition(panel,detail,205,63,w-215,h-73); return;
    }
    if (csi && v.id==Cabinet) {
        reposition(panel,items,10,y,183,h-y-10);
        reposition(panel,detail,199,y,w-209,h-y-10); return;
    }
    int lh=(v.id==Go || v.id==Places || v.id==Find || v.id==MainMenu || v.id==Channels)
             ? h-y-10 : std::max(48,(h-y-16)*42/100);
    reposition(panel,items,10,y,w-20,lh);
    reposition(panel,detail,10,y+lh+6,w-20,h-y-lh-16);
}

// Read-only local profile. No modem operations or entry of account secrets.
void sessionSettings(HWND panel) {
    int nextId=700;
    auto title=[&](const char* s,int x,int y,int width) {
        control(panel,nextId++,"STATIC",s,SS_RIGHT|SS_CENTERIMAGE,x,y,width,22);
    };
    auto choice=[&](const char* s,int x,int y,int width) {
        HWND combo=control(panel,nextId++,"COMBOBOX","",CBS_DROPDOWNLIST|WS_TABSTOP,x,y,width,90);
        SendMessageA(combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
        SendMessageA(combo,CB_SETCURSEL,0,0);
    };
    auto stub=[&](const char* s,int x,int y,int width) {
        EnableWindow(button(panel,nextId++,s,x,y,width,24,false),FALSE);
    };
    control(panel,nextId++,"BUTTON","Session",BS_GROUPBOX,8,4,426,54);
    title("Current:",13,23,66); choice("CIS Connection",85,23,181);
    stub("New",281,21,65); stub("Delete",355,21,66);
    title("Alternate:",10,65,69); choice("[None]",85,65,181);
    const char* labels[]={"Name:","User ID:","Password:","Phone:"};
    const char* values[]={"Local preview","70000,1234","",""};
    for (int i=0;i<4;++i) {
        title(labels[i],8,96+30*i,71);
        control(panel,nextId++,"EDIT",values[i],ES_READONLY|(i>=2?WS_DISABLED:0),85,96+30*i,145,22,WS_EX_CLIENTEDGE);
    }
    title("Connector:",236,96,76); choice("Local",317,96,115);
    title("Baud Rate:",236,126,76); choice("2400",317,126,115);
    title("Network:",236,156,76); choice("CompuServe",317,156,115);
    int x=239;
    for(auto mode:{"Tone","Pulse","Direct"}) {
        HWND b=control(panel,nextId++,"BUTTON",mode,BS_RADIOBUTTON|WS_DISABLED,x,185,59,22);
        if(x==365) SendMessageA(b,BM_SETCHECK,BST_CHECKED,0);
        x+=63;
    }
    button(panel,IDOK,"OK",449,12,80,24,false);
    stub("More...",449,41,80); stub("Modem...",449,70,80); stub("LAN...",449,99,80);
    button(panel,IDCANCEL,"Cancel",449,128,80,24,false);
    button(panel,Help,"Help",449,157,80,24,false);
    title("Retries:",426,186,58);
    control(panel,nextId++,"EDIT","0",ES_READONLY,489,186,40,22,WS_EX_CLIENTEDGE);
}

void createPanel(HWND panel,View& v) {
#if CIS_TARGET_ERA == 1995
    if (v.id==prefs::ascii) { prefs::start(panel); return; }
#endif
    if (v.id==Home && cim) {
        button(panel,banner,"Explore CompuServe",0,0,1,1);
        for (auto& s : sections) button(panel,s.id,s.name,0,0,1,1);
    } else if (v.id==Settings) {
        sessionSettings(panel);
    } else if (v.id!=Graphic) {
        if (csi && (v.id==Cabinet || v.id==Tasks)) {
            HWND tab=control(panel,tabs,WC_TABCONTROLA,"",WS_TABSTOP|WS_CLIPSIBLINGS,0,0,1,1);
            TCITEMA ti{}; ti.mask=TCIF_TEXT;
            for (int id : {Cabinet,Tasks}) {
                ti.pszText=const_cast<char*>(label(id));
                SendMessageA(tab,TCM_INSERTITEMA,id==Tasks,reinterpret_cast<LPARAM>(&ti));
            }
            TabCtrl_SetCurSel(tab,v.id==Tasks);
        }
        if (v.id==Find || v.id==Go) {
            HWND f=control(panel,field,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL,0,0,1,1,WS_EX_CLIENTEDGE);
            SendMessageA(f,EM_SETLIMITTEXT,200,0);
            button(panel,accept,v.id==Find?"&Open":"OK",0,0,1,1,false);
        }
        HWND list=control(panel,items,"LISTBOX","",WS_TABSTOP|WS_VSCROLL|LBS_NOINTEGRALHEIGHT|
            LBS_NOTIFY|LBS_HASSTRINGS,0,0,1,1,WS_EX_CLIENTEDGE);
        SendMessageA(list,WM_SETFONT,reinterpret_cast<WPARAM>(twoK && v.id==Home?g_app.hFontBold:g_app.hFontUi),0);
        if (v.id!=Go && v.id!=Places && v.id!=Find && v.id!=MainMenu && v.id!=Channels)
            control(panel,detail,"EDIT","",WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_READONLY,0,0,1,1,WS_EX_CLIENTEDGE);
        if (cim && fixedWidth && GetDlgItem(panel,detail))
            SendDlgItemMessageA(panel,detail,WM_SETFONT,reinterpret_cast<WPARAM>(g_app.hFontMonoS),TRUE);
#if CIS_TARGET_ERA == 1995
        prefs::setFont(list,prefs::listFixed);
        prefs::setFont(GetDlgItem(panel,detail),fixedWidth?prefs::editFixed:prefs::edit);
#endif
        v.rows=contents(v.id);
        if (twoK && v.id==Home) {
            for(auto& row:v.rows) {
                row.body=row.name+"\r\n\r\n";
                for(auto& child:contents(row.link)) row.body+=child.name+"\r\n";
                row.body+="\r\nDouble-click a channel to open it.";
            }
        }
        if (v.id==Cabinet && csi) {
            for (auto& row:v.rows) if (row.link) {
                row.body=""; for(auto& child:contents(row.link)) row.body+=child.name+"\r\n";
            }
        }
        populate(panel,v);
        if (csi && v.id==Cabinet) {
            for (size_t i=0;i<v.rows.size();++i) if (v.rows[i].link==Inbox) {
                SendMessageA(list,LB_SETCURSEL,i,0);
                selectRow(panel,v,false);
                break;
            }
        }
    }
    arrangePanel(panel,v);
}

void goText(HWND edit) {
    int cmd=resolve(input(edit));
    if (!cmd || cmd==Quit) {
        status("Unknown service. Try MAIL, FORUMS, WEATHER or MAIN.");
        SendMessageA(edit,EM_SETSEL,0,-1); SetFocus(edit); return;
    }
    navigate(cmd);
}

LRESULT CALLBACK panelProc(HWND panel,UINT msg,WPARAM w,LPARAM l) {
    auto* v=reinterpret_cast<View*>(GetWindowLongPtrA(panel,GWLP_USERDATA));
    switch(msg) {
    case WM_CREATE: {
        auto* cs=reinterpret_cast<CREATESTRUCTA*>(l);
        int id=csi ? static_cast<int>(reinterpret_cast<INT_PTR>(cs->lpCreateParams))
                   : static_cast<int>(reinterpret_cast<MDICREATESTRUCTA*>(cs->lpCreateParams)->lParam);
        v=new View{id,{},{}};
        SetWindowLongPtrA(panel,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(v));
        createPanel(panel,*v);
        return 0;
    }
    case WM_NCDESTROY:
#if CIS_TARGET_ERA == 1995
        if (prefs::viewing(panel)) {
            prefs::terminalWindow=nullptr;
            PostMessageA(g_app.hwndMain,prefs::refreshMenu,0,0);
        }
#endif
        SetWindowLongPtrA(panel,GWLP_USERDATA,0); delete v; break;
#if CIS_TARGET_ERA == 1995
    case WM_MDIACTIVATE:
        PostMessageA(g_app.hwndMain,prefs::refreshMenu,0,0);
        break;
#endif
    case WM_GETMINMAXINFO:
        if (v && !csi) {
#if CIS_TARGET_ERA == 1995
            if (v->id==prefs::ascii) {
                reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize=POINT{550,230};
                return 0;
            }
#endif
            reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize =
                (v->id==Home && cim)?POINT{506,350}:POINT{350,230};
            return 0;
        }
        break;
    case WM_DRAWITEM: illustrate(*reinterpret_cast<DRAWITEMSTRUCT*>(l)); return TRUE;
    case WM_SIZE: if (v && w!=SIZE_MINIMIZED) arrangePanel(panel,*v); break;
    case WM_NOTIFY:
        if (reinterpret_cast<NMHDR*>(l)->code==TCN_SELCHANGE && LOWORD(w)==tabs) {
            PostMessageA(g_app.hwndMain,WM_COMMAND,TabCtrl_GetCurSel(GetDlgItem(panel,tabs))?Tasks:Cabinet,0);
            return 0;
        }
        break;
    case WM_COMMAND:
        if (!v) break;
#if CIS_TARGET_ERA == 1995
        if (prefs::viewing(panel)) {
            int cmd=LOWORD(w);
            if (cmd==prefs::mode && HIWORD(w)==STN_DBLCLK) prefs::showBuffer(!prefs::screen.buffer);
            if (cmd>=prefs::firstKey && cmd<prefs::firstKey+10 && HIWORD(w)==BN_CLICKED)
                prefs::typeKey(cmd-prefs::firstKey);
            return 0;
        }
#endif
        if (LOWORD(w)==IDOK || LOWORD(w)==IDCANCEL) {
            closePanel(panel);
        } else if (LOWORD(w)==field) {
            if (v->id==Find && HIWORD(w)==EN_CHANGE) populate(panel,*v);
        } else if (LOWORD(w)==items) {
            if (HIWORD(w)==LBN_SELCHANGE || HIWORD(w)==LBN_DBLCLK)
                selectRow(panel,*v,HIWORD(w)==LBN_DBLCLK);
        } else if (LOWORD(w)==accept) {
            if (v->id==Go) goText(GetDlgItem(panel,field));
            else selectRow(panel,*v,true);
        } else if (HIWORD(w)==BN_CLICKED) navigate(LOWORD(w)==banner?int(Help):int(LOWORD(w)));
        return 0;
    case WM_PAINT:
        if (v && (v->id==Graphic || (twoK && v->id==Home))) {
            RECT r{}; GetClientRect(panel,&r);
            PAINTSTRUCT ps; HDC dc=BeginPaint(panel,&ps);
            if (v->id==Graphic) {
                fill_rect_color(dc,0,0,r.right,r.bottom,0);
                draw_rgba_image(dc,g_app.decoded_rle,(r.right-256)/2,(r.bottom-192)/2,256,192,true);
            } else {
                wash(dc,{0,0,r.right,55},RGB(40,93,184),navy);
                caption(dc,{8,0,200,53},"CompuServe",displayFont,white);
                fill_rect_color(dc,203,19,359,51,gold);
                caption(dc,{203,19,359,51},"Main Menu",g_app.hFontTitle,ink);
            }
            EndPaint(panel,&ps); return 0;
        }
        break;
    }
    return csi ? DefWindowProcA(panel,msg,w,l) : DefMDIChildProcA(panel,msg,w,l);
}

HWND active() {
    return csi ? GetWindow(workspace,GW_CHILD) :
        reinterpret_cast<HWND>(SendMessageA(workspace,WM_MDIGETACTIVE,0,0));
}

void navigate(int id) {
    if (id==Quit) { PostMessageA(g_app.hwndMain,WM_CLOSE,0,0); return; }
    if (terminal) { termPage=id; InvalidateRect(g_app.hwndMain,nullptr,FALSE); return; }
#if CIS_TARGET_ERA == 1995
    if (id==ExecutiveNews) { news::enter();return; }
    if (id==News) { news::showHeadline();return; }
    if (id==news::preferences) { mail::dialog(g_app.hwndMain,"ENSPREFS",news::preferencesProc,news::options);return; }
    if (news::active()) {
        if (id==news::folderCommand) {news::showFolders();return;}
        if (id==news::retrieve) {news::marked(g_app.hwndMain);return;}
        if (id==news::toolsCommand) {ShowWindow(news::tools,SW_SHOW);BringWindowToTop(news::tools);return;}
        if (id==prefs::leave) {news::leave();return;}
    }
    if (id==prefs::general || id==prefs::customize || id==prefs::termSettings || id==prefs::setKeys) {
        prefs::open(id); return;
    }
    if (id==prefs::terminalQuery) {
        if (mail::dialog(g_app.hwndMain,"TERMINAL_QUERY",prefs::terminalProc,prefs::current)!=IDOK) return;
        id=prefs::ascii;
    }
    if (id==prefs::leave) {
        if (prefs::terminalWindow) closePanel(prefs::terminalWindow);
        return;
    }
    if (id==prefs::viewBuffer || id==prefs::viewTerminal) { prefs::showBuffer(id==prefs::viewBuffer); return; }
    if (id==prefs::clearBuffer) {
        if (prefs::terminalWindow) mail::text(prefs::terminalWindow,prefs::capture,"");
        return;
    }
    if (id==Go || id==Find || id==Places) { services::open(id); return; }
    if (id==Write || id==Inbox || id==Outbox || id==Cabinet || id==mail::preferences) {
        mail::open(id); return;
    }
    if (news::active() && !news::leave()) return;
#endif
    if (csi && id==Home) id=Cabinet;
    if (id==Start) id=Home;
    if (!id) { status("This service is unavailable."); return; }
    const char* name=twoK && id==Home ? "CompuServe" : label(id);
#if CIS_TARGET_ERA == 1995
    if (id==prefs::ascii) name="Terminal Emulation";
#endif
    status(name);
    HWND target=nullptr;
    for(HWND p=GetWindow(workspace,GW_CHILD);p;p=GetWindow(p,GW_HWNDNEXT)) {
        char cls[64]={}; GetClassNameA(p,cls,sizeof cls);
        if (std::strcmp(cls,panelClass)) continue;
        auto* view=reinterpret_cast<View*>(GetWindowLongPtrA(p,GWLP_USERDATA));
        if (view && view->id==id) { target=p; break; }
    }
    RECT r{}; GetClientRect(workspace,&r);
    if (csi) {
        if (!target) {
            if (auto old=active()) DestroyWindow(old);
            target=CreateWindowExA(WS_EX_CONTROLPARENT,panelClass,name,WS_CHILD|WS_VISIBLE|WS_CLIPCHILDREN,
                0,0,r.right,r.bottom,workspace,nullptr,g_app.hInst,reinterpret_cast<void*>(static_cast<INT_PTR>(id)));
        }
        SetDlgItemTextA(g_app.hwndMain,address,name);
    } else {
        if (!target) {
            int w=id==Home ? (cim?506:650) : id==Go?395:id==Settings?550:485;
            int h=id==Home ? (cim?350:366) : id==Go?235:id==Settings?254:314;
#if CIS_TARGET_ERA == 1995
            if (id==prefs::ascii) { w=658; h=350; }
#endif
            DWORD style=WS_VISIBLE|WS_CLIPCHILDREN|WS_SYSMENU|WS_CAPTION|WS_MAXIMIZEBOX|WS_MINIMIZEBOX|WS_THICKFRAME;
            if (id==Settings) style &= ~(WS_THICKFRAME|WS_MAXIMIZEBOX|WS_MINIMIZEBOX);
            target=CreateMDIWindowA(panelClass,name,style,
                id==Home && cim?0:std::max(0L,(r.right-w)/2),
                id==Home && cim?0:std::max(0L,(r.bottom-h)/2),w,h,workspace,g_app.hInst,id);
        } else {
            if (IsIconic(target)) ShowWindow(target,SW_RESTORE);
            SendMessageA(workspace,WM_MDIACTIVATE,reinterpret_cast<WPARAM>(target),0);
        }
    }
    if(!target) { status("Could not open the selected service."); return; }
#if CIS_TARGET_ERA == 1995
    if (prefs::viewing(target)) { prefs::showBuffer(false); return; }
#endif
    HWND edit=GetDlgItem(target,field);
    if (edit) { SetFocus(edit); SendMessageA(edit,EM_SETSEL,0,-1); }
    else if (auto list=GetDlgItem(target,items)) SetFocus(list);
    else SetFocus(target);
}

void action(int cmd) {
    switch (cmd) {
    case browserButton: navigate(Internet); break;
    case Copy: case SelectAll: {
        HWND edit=GetFocus(); char cls[16]={};
        GetClassNameA(edit,cls,sizeof cls);
        if (!lstrcmpiA(cls,"Edit")) SendMessageA(edit,cmd==Copy?WM_COPY:EM_SETSEL,0,-1);
        break;
    }
    case arrangeIcons: SendMessageA(workspace,WM_MDIICONARRANGE,0,0); break;
    case fixedFont:
        fixedWidth=!fixedWidth;
        CheckMenuItem(GetMenu(g_app.hwndMain),fixedFont,MF_BYCOMMAND|(fixedWidth?MF_CHECKED:MF_UNCHECKED));
#if CIS_TARGET_ERA == 1995
        prefs::applyFonts();
#else
        for (HWND p=GetWindow(workspace,GW_CHILD);p;p=GetWindow(p,GW_HWNDNEXT))
            if (GetDlgItem(p,detail))
                SendDlgItemMessageA(p,detail,WM_SETFONT,
                    reinterpret_cast<WPARAM>(fixedWidth?g_app.hFontMonoS:g_app.hFontUi),TRUE);
#endif
        break;
    case Cascade: SendMessageA(workspace,WM_MDICASCADE,0,0); break;
    case Tile: SendMessageA(workspace,WM_MDITILE,0,0); break;
    case CloseAll:
#if CIS_TARGET_ERA == 1995
        if (news::active() && !news::leave()) break;
        if (news::headline) DestroyWindow(news::headline);
#endif
        while(HWND panel=active()) closePanel(panel);
        break;
    case About:
        MessageBoxA(g_app.hwndMain,
            "CompuServe for Windows\r\nIndependent recreation with a local demonstration service.\r\n"
            "Use Ctrl+G to go to a service by name.",
            cim?"About WinCIM":"About CompuServe",MB_OK|MB_ICONINFORMATION);
        break;
    case artwork: configure(g_app.hwndMain); break;
    default: navigate(cmd);
    }
}

HMENU menus(HMENU& windows,bool asciiMode=false) {
    HMENU bar=CreateMenu();
    using Item=std::pair<int,const char*>;
    auto group=[&](const char* name,std::initializer_list<Item> list) {
        HMENU menu=CreatePopupMenu();
        for(auto& [cmd,title]:list) {
            UINT flags=cmd ? MF_STRING : MF_SEPARATOR;
            if ((cmd==Write && !cim) || cmd==Print || cmd==unavailable) flags|=MF_GRAYED;
            AppendMenuA(menu,flags,cmd,title);
        }
        AppendMenuA(bar,MF_POPUP,reinterpret_cast<UINT_PTR>(menu),name);
        return menu;
    };
    if (cim) {
        // WINCIM.EXE MAINMENU. Inactive commands keep their historical positions.
        constexpr int off=unavailable;
        HMENU file=group("&File",{{off,"&New"},{off,"&Open..."},{off,"&Save"},{off,"Save &As..."},{0,nullptr},
            {Print,"&Print\tCtrl+P"},{off,"Print Setup..."},{0,nullptr},{off,"&Connect..."},
            {off,"&Disconnect\tCtrl+D"},{0,nullptr},{off,"&Run\tCtrl+R"},{0,nullptr},{Quit,"E&xit\tAlt+F4"}});
        group("&Edit",{{off,"&Undo\tCtrl+Z"},{0,nullptr},{off,"Cu&t\tCtrl+X"},{Copy,"&Copy\tCtrl+C"},
            {off,"&Paste\tCtrl+V"},{off,"Clear\tDel"},{SelectAll,"Select &All"},{0,nullptr},
            {off,"C&opy To..."},{off,"Paste &From..."},{0,nullptr},{fixedFont,"Fi&xed Font\tCtrl+T"}});
        group("&Services",{{Places,"Favorite &Places..."},{Find,"&Find..."},{0,nullptr},
            {Home,"E&xplore..."},{Go,"&Go...\tCtrl+G"},{0,nullptr},{off,"&Internet Browser"},{0,nullptr},
            {off,"What's &New..."},{off,"&Special Events..."},{News,"News &Headline..."},{0,nullptr},
            {ExecutiveNews,"&Executive News ($)\tCtrl+E"},{Stocks,"&Quotes..."},{off,"Po&rtfolio..."},
            {Forecast,"&Weather..."},{0,nullptr},{Chat,"&CB Simulator"}});
#if CIS_TARGET_ERA == 1995
        HMENU special=nullptr;
        if (news::active()) {
            ModifyMenuA(file,8,MF_BYPOSITION|MF_STRING,prefs::leave,"&Leave\tCtrl+L");
            group("S&tories",{{news::folderCommand,"&Select Folder..."},{news::retrieve,"&Retrieve Marked Stories..."},
                {0,nullptr},{off,"&Create Folder..."},{off,"&Update Folder..."},{off,"&Delete Folder"},
                {0,nullptr},{off,"&Notices"}});
            special=group("S&pecial",{{Accounts,"&Connection Info..."},{news::toolsCommand,"&Toolbox..."},{0,nullptr},
                {Inbox,"&In-Basket..."},{Outbox,"&Out-Basket..."},{Cabinet,"&Filing Cabinet...\tCtrl+F"},
                {Addresses,"Address &Book...\tCtrl+A"}});
        } else if (asciiMode) {
            ModifyMenuA(file,8,MF_BYPOSITION|MF_STRING,prefs::leave,"&Leave\tCtrl+L");
            special=group("S&pecial",{{prefs::viewBuffer,"&View Buffer"},{prefs::viewTerminal,"View &Terminal"},
                {off,"Record to &Printer"},{off,"Record in &File..."},{0,nullptr},
                {prefs::setKeys,"Set Function &Keys..."},{prefs::clearBuffer,"&Clear Buffer"},
                {Accounts,"&Connection Info..."},{0,nullptr},{Inbox,"&In-Basket..."},{Outbox,"&Out-Basket..."},
                {Cabinet,"&Filing Cabinet...\tCtrl+F"},{Addresses,"Address &Book...\tCtrl+A"}});
        } else {
        group("&Mail",{{off,"&Get New Mail"},{off,"Search &New Mail..."},{Write,"&Create/Send Mail..."},
            {off,"Send/&Receive All Mail..."},{off,"&Send File..."},{0,nullptr},{Inbox,"&In-Basket..."},
            {Outbox,"&Out-Basket..."},{Cabinet,"&Filing Cabinet...\tCtrl+F"},{Addresses,"&Address Book...\tCtrl+A"},
            {0,nullptr},{off,"Create Forum &Message..."},{0,nullptr},{off,"Member &Directory..."}});
        special=group("S&pecial",{{Settings,"&Session Settings..."},{Accounts,"&Connection Info..."},
            {off,"&Auto Pilot..."},{prefs::terminalQuery,"&Terminal Emulation..."},{off,"&Rebuild Cabinet Indexes"},
            {off,"&Forum Database..."},{0,nullptr},{off,"&InfoPlex..."},{off,"Session &Logging"},{off,"&Debug Mode"}});
        }
        HMENU preferences=CreatePopupMenu();
        AppendMenuA(preferences,MF_STRING,prefs::general,"&General...");
        AppendMenuA(preferences,MF_STRING,mail::preferences,"&Mail...");
        AppendMenuA(preferences,MF_STRING|MF_GRAYED,off,"&Forums...");
        AppendMenuA(preferences,MF_STRING,news::preferences,"&News...");
        AppendMenuA(preferences,MF_STRING|MF_GRAYED,off,"&CB Simulator...");
        AppendMenuA(preferences,MF_STRING,prefs::termSettings,"&Terminal Emulation...");
        AppendMenuA(preferences,MF_STRING,prefs::customize,"&Ribbon...");
        InsertMenuA(special,news::active()?1:asciiMode?8:2,MF_POPUP|MF_BYPOSITION,reinterpret_cast<UINT_PTR>(preferences),"&Preferences");
#endif
        windows=group("&Window",{{Cascade,"&Cascade\tShift+F5"},{Tile,"&Tile\tShift+F4"},
            {arrangeIcons,"Arrange &Icons"},{CloseAll,"Close &All"}});
        group("&Help",{{Help,"&Contents"},{off,"&Search for Help on..."},{off,"&How to Use Help"},
            {0,nullptr},{off,"CompuServe &Directory"},{About,"&About CIM..."},{0,nullptr},{artwork,"Art&work..."}});
        return bar;
    }
    group("&File",{{Accounts,"Connection &Info..."},{Print,"&Print..."},{0,nullptr},{Quit,"E&xit\tAlt+F4"}});
    group("&Edit",{{Copy,"&Copy\tCtrl+C"},{SelectAll,"Select &All"}});
    if (csi) group("&Access",{{Go,"&Go...\tCtrl+G"},{Places,"Favorite &Places..."},{Find,"&Find..."}});
    group("&Services",{{Places,"Favorite &Places..."},{Find,"&Find..."},{Home,"&Home Desktop"},
        {Go,"&Go...\tCtrl+G"},{0,nullptr},{News,"News &Headlines..."},{Stocks,"&Quotes..."},{Forecast,"&Weather..."},
        {Chat,"&CB Simulator"},{Forums,"F&orums..."},{Graphic,"&Graphics..."}});
    group("&Mail",{{Write,"&Create/Send Mail..."},{Inbox,"&In-Basket..."},{Outbox,"&Out-Basket..."},
        {Cabinet,"&Filing Cabinet...\tCtrl+F"},{Addresses,"&Address Book...\tCtrl+A"}});
    if (csi) group("&Window",{{Cabinet,"&Filing Cabinet"},{Tasks,"&To-Do List"},{Forums,"Forum &Desktop"},
        {Chat,"&Chat Desktop"},{News,"&News Desktop"}});
    else windows=group("&Window",{{Cascade,"&Cascade\tShift+F5"},{Tile,"&Tile\tShift+F4"},{CloseAll,"Close &All"}});
    group("&Help",{{Help,"&Contents\tF1"},{artwork,"Art&work..."},{About,"&About CompuServe..."}});
    return bar;
}

void buildFrame(HWND hwnd,HMENU windows) {
    g_app.hwndMain=hwnd;
    if (terminal) return;
    tips=CreateWindowExA(WS_EX_TOPMOST,TOOLTIPS_CLASSA,nullptr,WS_POPUP|TTS_ALWAYSTIP,
                         0,0,0,0,hwnd,nullptr,g_app.hInst,nullptr);
    if (cim) {
        int x=119;
        int slot=0;
        for (int id : ribbonIds) {
            if (id==Help) { button(hwnd,Help,"Help",2,1,39,39); continue; }
            if (id==Addresses) x+=10;
            int controlId=(id==Addresses || id==Quit)?id:430+slot++;
            button(hwnd,controlId,id==browserButton?"Internet Browser":label(id),x,1,39,39);
            x+=40;
        }
    } else if (csi) {
        control(hwnd,desktopLabel,"STATIC","View",SS_CENTER|SS_CENTERIMAGE,0,3,44,23);
        control(hwnd,address,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL,44,4,235,23,WS_EX_CLIENTEDGE);
        button(hwnd,accept,"Go",282,4,50,23,false);
        int x=340;
        for (int id : {MainMenu,Inbox,Places,Forums,Chat,News,Stocks,Forecast,Help}) {
            button(hwnd,id,label(id),x,2,30,28); x+=31;
        }
        int y=barHeight+26;
        for (int id : sideIds) {
            const char* title=id==Inbox?"Mail Center":id==Cabinet?"My Information":id==Help?"Learn About":label(id);
            button(hwnd,sidebar+id,title,1,y,126,54); y+=54;
        }
    } else {
        int x=1;
        for(int id : {Inbox,Write,Places,Cabinet,Chat,MainMenu,Channels}) {
            int width=(id==Places?130:88);
            const char* name=id==Inbox?"Mail Center":id==Write?"Write Mail":label(id);
            auto b=button(hwnd,id,name,x,1,width,35);
            if (id==Write) EnableWindow(b,FALSE);
            x+=width;
        }
        button(hwnd,Home,"Home",4,39,69,25);
        control(hwnd,address,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL,79,40,355,23,WS_EX_CLIENTEDGE);
        button(hwnd,accept,"Go",437,39,45,25);
        EnableWindow(button(hwnd,Print,"Print",487,39,73,25),FALSE);
        button(hwnd,Find,"Search",564,39,85,25);
    }
    if (csi) workspace=control(hwnd,0,"STATIC","",WS_CLIPCHILDREN,0,0,1,1,WS_EX_CONTROLPARENT);
    else {
        CLIENTCREATESTRUCT cc{windows,2000};
        workspace=CreateWindowExA(WS_EX_CLIENTEDGE,"MDICLIENT","",
            WS_CHILD|WS_VISIBLE|WS_CLIPCHILDREN|WS_CLIPSIBLINGS|WS_VSCROLL|WS_HSCROLL|MDIS_ALLCHILDSTYLES,
            0,0,1,1,hwnd,nullptr,g_app.hInst,&cc);
    }
    attach_status_bar(hwnd,"Ready",g_app.online?"Local connection":"Offline",g_app.online?"70000,1234":"");
}

void resizeFrame(HWND hwnd) {
    if (!workspace) return;
    RECT r{}; GetClientRect(hwnd,&r);
    SendMessageA(g_app.hwndStatus,WM_SIZE,0,0);
    int parts[]={r.right-240,r.right-100,-1};
    SendMessageA(g_app.hwndStatus,SB_SETPARTS,3,reinterpret_cast<LPARAM>(parts));
    RECT sr{}; GetWindowRect(g_app.hwndStatus,&sr);
    int x=csi?128:0, h=r.bottom-barHeight-(sr.bottom-sr.top);
    MoveWindow(workspace,x,barHeight,r.right-x,h,TRUE);
#if CIS_TARGET_ERA == 1995
    news::fit();
#endif
    if (csi && active()) MoveWindow(active(),0,0,r.right-x,h,TRUE);
}

void submitLine() {
    std::string s=normalize(entry);
    entry.clear(); termMessage.clear();
    int id=resolve(s);
    auto options=contents(termPage==Home?MainMenu:termPage);
    if (s.size()==1 && s[0]>='1' && s[0]<='9' && size_t(s[0]-'1')<options.size())
        id=options[s[0]-'1'].link;
    if (s=="RLE") id=Graphic;
    if (s=="OFF") id=Quit;
    if (id) navigate(id);
    else termMessage="? Type TOP, GO, or a menu number.";
    InvalidateRect(g_app.hwndMain,nullptr,FALSE);
}

void paintTerminal(HDC dc,RECT r) {
    fill_rect_color(dc,0,0,r.right,r.bottom,0);
    SelectObject(dc,terminalFont);
    SetTextColor(dc,RGB(101,255,119)); SetBkMode(dc,TRANSPARENT);
    TEXTMETRICA tm{}; GetTextMetricsA(dc,&tm);
    int y=16, step=tm.tmHeight+1;
    auto print=[&](const std::string& line){
        TextOutA(dc,18,y,line.c_str(),static_cast<int>(line.size())); y+=step;
    };
    print(termPage==Home?"CompuServe                       TOP":std::string("CompuServe    ")+label(termPage));
    y+=step;
    if (termPage==Graphic) {
        int scale=r.bottom>=y+384+step*4+5 && r.right>540?2:1;
        draw_rgba_image(dc,g_app.decoded_rle,(r.right-256*scale)/2,y,256*scale,192*scale,true);
    } else {
        int i=1;
        for (auto& row:contents(termPage==Home?MainMenu:termPage)) {
            if (y+step*5>r.bottom) break;
            print((row.link?" "+std::to_string(i++)+"  ":" ")+row.name.substr(0,35));
            if (!row.link && !row.body.empty()) {
                std::string body=row.body;
                for(auto& c:body) if(c=='\r'||c=='\n') c=' ';
                for(size_t j=0;j<body.size() && y+step*5<r.bottom;j+=37) print("  "+body.substr(j,37));
            }
        }
    }
    y=r.bottom-step*4;
    print(termMessage.empty()?" TOP    GO MAIL    RLE    BYE":termMessage);
    y+=step/2; print("!"+entry+"_");
}

LRESULT CALLBACK frameProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    switch(msg) {
#if CIS_TARGET_ERA == 1995
    case prefs::refreshMenu: {
        if (!workspace || !IsWindow(workspace)) return 0;
        bool asciiMode=!news::active() && prefs::viewing(active());
        HMENU current=GetMenu(hwnd);
        if (asciiMode!=(GetMenuState(current,prefs::viewBuffer,MF_BYCOMMAND)!=UINT(-1)) ||
            news::active()!=(GetMenuState(current,news::folderCommand,MF_BYCOMMAND)!=UINT(-1))) {
            HMENU windows=nullptr, bar=menus(windows,asciiMode);
            auto old=reinterpret_cast<HMENU>(SendMessageA(workspace,WM_MDISETMENU,
                reinterpret_cast<WPARAM>(bar),reinterpret_cast<LPARAM>(windows)));
            if (old && old!=GetMenu(hwnd)) DestroyMenu(old);
            current=GetMenu(hwnd);
            CheckMenuItem(current,fixedFont,MF_BYCOMMAND|(fixedWidth?MF_CHECKED:MF_UNCHECKED));
            DrawMenuBar(hwnd);
        }
        if (news::active()) news::markState();
        if (asciiMode) {
            EnableMenuItem(current,prefs::viewBuffer,MF_BYCOMMAND|(prefs::screen.buffer?MF_GRAYED:MF_ENABLED));
            EnableMenuItem(current,prefs::viewTerminal,MF_BYCOMMAND|(prefs::screen.buffer?MF_ENABLED:MF_GRAYED));
        }
        return 0;
    }
    case WM_CLOSE:
        if (prefs::current.has(prefs::prompt) && !mail::session().drafts.empty() &&
            MessageBoxA(hwnd,"There are messages in the Out-Basket. Closing this local session discards them. "
                        "Do you still want to exit?","Unsent Messages",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)
            return 0;
        break;
#endif
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize=terminal?POINT{520,414}:POINT{700,508};
        return 0;
    case WM_SIZE: if (w!=SIZE_MINIMIZED) resizeFrame(hwnd); return 0;
    case WM_DRAWITEM: illustrate(*reinterpret_cast<DRAWITEMSTRUCT*>(l)); return TRUE;
    case WM_CHAR:
        if (terminal) {
            if (w==VK_RETURN) submitLine();
            else if (w==VK_BACK && !entry.empty()) entry.pop_back();
            else if (w>=32 && w<=126 && entry.size()<36) entry+=static_cast<char>(w);
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        break;
    case cis::kWmCimGo: {
        char target[256]={};
        if (GlobalGetAtomNameA(static_cast<ATOM>(w),target,sizeof target)) {
            GlobalDeleteAtom(static_cast<ATOM>(w));
            int cmd=resolve(target);
            if (cmd && cmd!=Quit) navigate(cmd); else status("Unknown service.");
        }
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(w)<2000) {
#if CIS_TARGET_ERA == 1995
            if (prefs::slot(LOWORD(w))>=0) { action(prefs::command(LOWORD(w))); return 0; }
#endif
            if (LOWORD(w)==address) return 0;
            if (LOWORD(w)==accept) goText(GetDlgItem(hwnd,address));
            else action(LOWORD(w)>=sidebar?LOWORD(w)-sidebar:LOWORD(w));
            return 0;
        }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc=BeginPaint(hwnd,&ps);
        RECT r{}; GetClientRect(hwnd,&r);
        if (terminal) paintTerminal(dc,r);
        else if (csi) {
            fill_rect_color(dc,0,barHeight,128,r.bottom,navy);
            if (hasArt) displayResource(dc,1735772,2,barHeight+2,99,22);
            else caption(dc,{2,barHeight,127,barHeight+26},"Home Desktop",g_app.hFontSub,white);
            fill_grad_h(dc,336,0,r.right,barHeight,ink,RGB(71,79,102));
        } else if (twoK) fill_rect_color(dc,0,0,r.right,barHeight,ink);
        EndPaint(hwnd,&ps); return 0;
    }
    case WM_DESTROY:
        g_app.client.disconnect(); g_app.server.stop(); PostQuitMessage(0); return 0;
    }
    return (terminal || csi || !workspace) ? DefWindowProcA(hwnd,msg,w,l) :
        DefFrameProcA(hwnd,workspace,msg,w,l);
}

bool shortcut(MSG& m) {
#if CIS_TARGET_ERA == 1995
    if (news::handle(m)) return true;
    if (!news::active() && (m.message==WM_KEYDOWN || m.message==WM_SYSKEYDOWN) && prefs::handleKey(m,active())) return true;
    if (news::active() && m.message==WM_KEYDOWN && m.wParam==VK_ESCAPE) {news::leave();return true;}
#endif
    if (m.message!=WM_KEYDOWN || terminal) return false;
    HWND focus=GetFocus(), panel=active();
    int key=static_cast<int>(m.wParam);
    if (key==VK_F1) { navigate(Help); return true; }
    if (key==VK_ESCAPE && panel) { closePanel(panel); return true; }
    if (GetKeyState(VK_CONTROL)<0) {
        if (cim && key=='T') { action(fixedFont); return true; }
        if (key=='G') { navigate(Go); return true; }
        if (key=='F') { navigate(Cabinet); return true; }
        if (key=='A') {
            char cls[16]{}; GetClassNameA(focus,cls,sizeof cls);
            if (!lstrcmpiA(cls,"Edit")) action(SelectAll); else navigate(Addresses);
            return true;
        }
    }
    if (!csi && GetKeyState(VK_SHIFT)<0 && (key==VK_F4 || key==VK_F5)) {
        action(key==VK_F4?Tile:Cascade); return true;
    }
    if (key==VK_TAB) {
        HWND container=panel && IsChild(panel,focus) ? panel:g_app.hwndMain;
        HWND dest=GetNextDlgTabItem(container,focus==container?nullptr:focus,GetKeyState(VK_SHIFT)<0);
        if (dest) SetFocus(dest);
        return true;
    }
    if (key!=VK_RETURN) return false;
    if (focus==GetDlgItem(g_app.hwndMain,address)) { goText(focus); return true; }
    if (panel && (focus==GetDlgItem(panel,field) || focus==GetDlgItem(panel,items))) {
        SendMessageA(panel,WM_COMMAND,focus==GetDlgItem(panel,items)?MAKEWPARAM(items,LBN_DBLCLK):accept,0);
        return true;
    }
    char cls[16]{}; GetClassNameA(focus,cls,sizeof cls);
    if (!lstrcmpiA(cls,"Button")) { SendMessageA(focus,BM_CLICK,0,0); return true; }
    return false;
}

int run(const std::string& args,int show) {
    const char* cls=cim?cis::kWinCimMainClass:terminal?"CIS_VIDTEX_41":csi?"CSI_301_MAIN":"WCS2000_MAIN";
    const char* title=cim?"CompuServe Information Manager":terminal?"VIDTEX 4.1":csi?"CompuServe":"CompuServe 2000";
    displayFont=CreateFontA(cim?-22:-27,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,0,0,"Times New Roman");
    terminalFont=CreateFontA(-21,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,0,FIXED_PITCH,"Courier New");
    WNDCLASSA wc{}; wc.lpfnWndProc=frameProc; wc.hInstance=g_app.hInst;
    wc.hIcon=g_app.hAppIcon; wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.hbrBackground=GetSysColorBrush(COLOR_BTNFACE); wc.lpszClassName=cls;
    wc.style=CS_HREDRAW|CS_VREDRAW;
    if (!RegisterClassA(&wc)) return 1;
    wc.lpfnWndProc=panelProc; wc.lpszClassName=panelClass;
    if (!RegisterClassA(&wc)) return 1;
    HMENU windows=nullptr;
    HMENU bar=terminal?nullptr:menus(windows);
    int width=terminal?568:cim?728:800, height=terminal?568:cim?524:572;
    HWND hwnd=CreateWindowExA(0,cls,title,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        std::max(0,(GetSystemMetrics(SM_CXSCREEN)-width)/2),std::max(0,(GetSystemMetrics(SM_CYSCREEN)-height)/2),
        width,height,nullptr,bar,g_app.hInst,nullptr);
    if(!hwnd) return 1;
    buildFrame(hwnd,windows);
    if (!terminal && !workspace) { DestroyWindow(hwnd); return 1; }
#if CIS_TARGET_ERA == 1995
    prefs::load();
    prefs::applyFonts();
    prefs::applyRibbon();
    if (prefs::current.has(prefs::maximize) && show!=SW_HIDE) show=SW_SHOWMAXIMIZED;
#endif
    resizeFrame(hwnd);
    bool rejected=false;
    if (args.find("--built-in")==std::string::npos)
        rejected=!loadArtwork(args.empty() || args=="--signon" || args=="--forums");
    if (localIcon) {
        SendMessageA(hwnd,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(localIcon));
        SendMessageA(hwnd,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(localIcon));
    }
    ShowWindow(hwnd,show);
#if CIS_TARGET_ERA == 1995
    if (prefs::current.has(prefs::explore)) navigate(Home);
    if ((args.empty() || args=="--built-in") && prefs::current.has(prefs::favorite)) navigate(Places);
#else
    navigate(Home);
#endif
    if (args.find("--forums")!=std::string::npos) navigate(Forums);
    if (args.find("--signon")!=std::string::npos) navigate(cim?Settings:Accounts);
    if (!args.empty() && args.front()=='+') {
        int dest=resolve(args.substr(1));
        if (dest && dest!=Quit) navigate(dest);
    }
    if (rejected) status("Unrecognized artwork. Using built-in replacements.");
    else if (hasArt || localIcon) status("Using local artwork for this session.");
    UpdateWindow(hwnd);
    if (args.empty() && show!=SW_HIDE) splash(hwnd);
    MSG m{};
    while (GetMessageA(&m,nullptr,0,0)>0) {
        if (shortcut(m)) continue;
        if (workspace && !csi && TranslateMDISysAccel(workspace,&m)) continue;
        TranslateMessage(&m); DispatchMessageA(&m);
    }
    releaseIcons();
#if CIS_TARGET_ERA == 1995
    prefs::freeFonts();
#endif
    DeleteObject(displayFont); DeleteObject(terminalFont);
    return 0;
}
} // namespace desktop
int run_classic(const std::string& args,int show) { return desktop::run(args,show); }
