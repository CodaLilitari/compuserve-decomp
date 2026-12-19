// WinCIM 2.0.1 desktop settings, held separately from the original INI files.
// This header is included inside the desktop namespace.
namespace prefs {
constexpr int general=414, customize=415, termSettings=416, terminalQuery=417,
              ascii=418, setKeys=419, viewBuffer=420, viewTerminal=421, clearBuffer=422,
              leave=423, firstButton=430, firstKey=450;
constexpr int slotCount=10;
constexpr const char* path="Software\\CodaLilitari\\ClassicClients\\WinCIM-2.0.1";

struct Action { int command; const char* name; };
constexpr Action actions[]={
    {Places,"Favorite Places"},{Find,"Find"},{Home,"Explore Services"},{Go,"Go"},
    {Stocks,"Quotes"},{Forecast,"Weather"},{Inbox,"In-Basket"},{Outbox,"Out-Basket"},
    {Cabinet,"Filing Cabinet"},{browserButton,"Internet Browser"},{Chat,"CB Simulator"},
    {News,"News Headline"},{Write,"Create Mail"},{Forums,"Forums"},{terminalQuery,"Terminal Emulation"}
};
enum Flag : DWORD { explore=1, favorite=2, prompt=4, maximize=8, hints=16, strip=32 };
enum Sort : DWORD { accesses=405, alphabetic=406, last=407, unsorted=408 };
enum Font { dialogs, listFixed, edit, editFixed, printer, printerFixed, console, fontCount };
struct Ribbon {
    // Zero-based indices into actions and the ten standard + sixteen optional images.
    int action[slotCount]{}, icon[slotCount]{};
    Ribbon() {
        for (int i=0;i<slotCount;++i) action[i]=icon[i]=i;
    }
    int conflict(int slot,int candidate) const {
        for (int i=0;i<slotCount;++i) if (slot!=i && action[i]==candidate) return i;
        return -1;
    }
    bool valid() const {
        for (int i=0;i<slotCount;++i)
            if (action[i]<0 || action[i]>=int(std::size(actions)) || conflict(i,action[i])>=0 ||
                icon[i]<0 || icon[i]>=slotCount+16) return false;
        return true;
    }
};

struct Data {
    DWORD schema=1, flags=explore|hints|prompt|strip, sort=unsorted, lines=200;
    Ribbon ribbon;
    LOGFONTA fonts[fontCount]{};
    bool has(Flag f) const { return (flags&f)!=0; }
    void set(Flag f,bool enabled) { flags=enabled?flags|f:flags&~f; }
    bool valid() const {
        if (schema!=1 || sort<accesses || sort>unsorted || !lines || lines>999 || !ribbon.valid()) return false;
        for (const auto& f:fonts)
            if (f.lfFaceName[LF_FACESIZE-1] || f.lfHeight>128 || f.lfHeight< -128) return false;
        return true;
    }
};
struct Keys { std::string label[10], definition[10]; };
Data current;
Keys keys; // Text expansions never go to disk or a service.
HFONT handles[fontCount]{};

void load() {
    Data candidate;
    DWORD size=sizeof candidate;
    if (RegGetValueA(HKEY_CURRENT_USER,path,"Desktop v1",RRF_RT_REG_BINARY,nullptr,&candidate,&size)==ERROR_SUCCESS &&
        size==sizeof candidate && candidate.valid()) current=candidate;
}
void save(HWND owner) {
    if (RegSetKeyValueA(HKEY_CURRENT_USER,path,"Desktop v1",REG_BINARY,&current,sizeof current)!=ERROR_SUCCESS)
        MessageBoxA(owner,"These changes will last for this session only.","WinCIM",MB_OK|MB_ICONWARNING);
}
void setFont(HWND w,Font role,HFONT fallback=nullptr) {
    HFONT font=handles[role]?handles[role]:fallback;
    if (w && font) SendMessageA(w,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
}
void styleDialog(HWND h) {
    for (HWND w=GetWindow(h,GW_CHILD);w;w=GetWindow(w,GW_HWNDNEXT)) {
        char cls[20]{};
        GetClassNameA(w,cls,sizeof cls);
        setFont(w,!lstrcmpiA(cls,"Edit")?edit:dialogs);
    }
}
void freeFonts() {
    for (auto& f:handles) { if (f) DeleteObject(f); f=nullptr; }
}
int slot(int id) { return id>=firstButton && id<firstButton+slotCount?id-firstButton:-1; }
int command(int id) {
    int i=slot(id);
    return i<0?id:actions[current.ribbon.action[i]].command;
}
int image(int id) {
    int i=slot(id);
    if (i<0) return id;
    int icon=current.ribbon.icon[i];
    if (icon>=slotCount) return extraIcons[icon-slotCount]?id:ribbonIds[i+1];
    return ribbonIds[icon+1];
}
HICON extra(int id) {
    int i=slot(id);
    if (i<0) return nullptr;
    int icon=current.ribbon.icon[i];
    return icon<slotCount?nullptr:extraIcons[icon-slotCount];
}
} // namespace prefs
