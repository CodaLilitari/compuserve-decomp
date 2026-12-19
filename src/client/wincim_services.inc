// WinCIM 2.0.1 Services dialogs. Loaded only by the 1995 client.
// The local preview searches the service catalog, never a network directory.
namespace services {
struct Place {
    std::string name, keyword;
    unsigned accesses=0;
};
using PlacesList=std::vector<Place>;
constexpr char profile[]="Software\\CodaLilitari\\ClassicClients\\WinCIM-2.0.1";
constexpr size_t maxPlaces=256;

bool usable(const std::string& key) {
    const int dest=resolve(key);
    return dest && dest!=Quit && dest!=Go && dest!=Places && dest!=Find;
}

PlacesList load() {
    PlacesList initial;
    for (const auto& f:kDefaultFavorites) initial.push_back({f.title,f.keyword});
    // One tab-separated row per entry. Reject an incomplete value as a unit.
    char data[65536]{};
    DWORD bytes=sizeof data;
    if (RegGetValueA(HKEY_CURRENT_USER,profile,"Favorite Places",RRF_RT_REG_SZ,
                     nullptr,data,&bytes)!=ERROR_SUCCESS || !bytes) return initial;
    std::string raw(data);
    PlacesList saved;
    for (size_t i=0;i<raw.size();) {
        size_t a=raw.find('\t',i), b=raw.find('\t',a+1), end=raw.find('\n',i);
        if (saved.size()>=maxPlaces || !(i<a && a<b && b<end && end<raw.size()) ||
            a-i>80 || b-a>81 || end-b>6 || end==b+1) return initial;
        Place entry{raw.substr(i,a-i),raw.substr(a+1,b-a-1)};
        if (!usable(entry.keyword)) return initial;
        for (size_t p=b+1;p<end;++p) {
            if (raw[p]<'0' || raw[p]>'9') return initial;
            entry.accesses=entry.accesses*10+(raw[p]-'0');
        }
        saved.push_back(entry);
        i=end+1;
    }
    return saved;
}

PlacesList& favorites() {
    static PlacesList saved=load();
    return saved;
}
// Keep the existing Favorite Places value in insertion order and compatible
// with earlier builds. The second value only tracks recent service keywords.
std::vector<std::string>& recent() {
    static std::vector<std::string> keys=[] {
        std::vector<std::string> result;
        char data[24000]{};
        DWORD bytes=sizeof data;
        if (RegGetValueA(HKEY_CURRENT_USER,profile,"Recent Places",RRF_RT_REG_SZ,
                         nullptr,data,&bytes)!=ERROR_SUCCESS) return result;
        std::string raw(data);
        for (size_t i=0;i<raw.size() && result.size()<maxPlaces;) {
            size_t end=raw.find('\n',i);
            if (end==std::string::npos) break;
            result.push_back(raw.substr(i,end-i));
            i=end+1;
        }
        return result;
    }();
    return keys;
}
void visit(HWND h,const std::string& keyword) {
    auto& keys=recent();
    keys.erase(std::remove(keys.begin(),keys.end(),keyword),keys.end());
    keys.insert(keys.begin(),keyword);
    if (keys.size()>maxPlaces) keys.resize(maxPlaces);
    std::string data;
    for (auto& key:keys) data+=key+'\n';
    if (RegSetKeyValueA(HKEY_CURRENT_USER,profile,"Recent Places",REG_SZ,data.c_str(),
                        static_cast<DWORD>(data.size()+1))!=ERROR_SUCCESS)
        MessageBoxA(h,"Recent order will last for this session only.","Favorite Places",MB_OK|MB_ICONWARNING);
}
void save(HWND owner) {
    std::string data;
    for (auto& f:favorites())
        data+=f.name+'\t'+f.keyword+'\t'+std::to_string(f.accesses)+'\n';
    if (RegSetKeyValueA(HKEY_CURRENT_USER,profile,"Favorite Places",REG_SZ,data.c_str(),
                        static_cast<DWORD>(data.size()+1))!=ERROR_SUCCESS)
        MessageBoxA(owner,"Changes to Favorite Places will last for this session only.",
                    "Favorite Places",MB_OK|MB_ICONWARNING);
}

void help(HWND h) {
    MessageBoxA(h,"Enter a service name such as MAIL, WEATHER or MAIN.\r\n"
        "Use Find to search local services by topic. Choose Add to save a favorite.\r\n"
        "Select a favorite and choose Go to open it.","CompuServe Services",MB_OK|MB_ICONINFORMATION);
}

struct Prompt { int cmd; std::string query; };

INT_PTR CALLBACK promptProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        SetWindowLongPtrA(h,DWLP_USER,lp);
        prefs::styleDialog(h);
        SetDlgItemTextA(h,10,reinterpret_cast<Prompt*>(lp)->query.c_str());
        SendDlgItemMessageA(h,10,EM_SETLIMITTEXT,80,0);
        return TRUE;
    }
    auto* p=reinterpret_cast<Prompt*>(GetWindowLongPtrA(h,DWLP_USER));
    if (!p) return FALSE;
    if (msg==WM_DRAWITEM && wp==80) {
        auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        bool find=p->cmd==Find;
        HICON icon=ribbonIcons[find?2:4];
        RECT r=d.rcItem;
        FillRect(d.hDC,&r,GetSysColorBrush(COLOR_BTNFACE));
        if (icon) DrawIconEx(d.hDC,0,0,icon,r.right,r.bottom,0,nullptr,DI_NORMAL);
        else emblem(d.hDC,find?Find:Start,0,0,r.right,r.bottom);
        return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    switch (LOWORD(wp)) {
    case 3: help(h); return TRUE;
    case IDOK: case 391:
        p->query=input(GetDlgItem(h,10));
        if (LOWORD(wp)==IDOK && normalize(p->query).empty()) {
            SetFocus(GetDlgItem(h,10));
            return TRUE;
        }
        EndDialog(h,LOWORD(wp)); return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    }
    return FALSE;
}

INT_PTR CALLBACK editProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        SetWindowLongPtrA(h,DWLP_USER,lp);
        prefs::styleDialog(h);
        auto& f=*reinterpret_cast<Place*>(lp);
        for (int id:{305,306}) SendDlgItemMessageA(h,id,EM_SETLIMITTEXT,80,0);
        SetDlgItemTextA(h,305,f.name.c_str());
        SetDlgItemTextA(h,306,f.keyword.c_str());
        SetDlgItemInt(h,104,f.accesses,FALSE);
        return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    switch (LOWORD(wp)) {
    case 3: help(h); return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    case IDOK: {
        auto& edited=*reinterpret_cast<Place*>(GetWindowLongPtrA(h,DWLP_USER));
        auto title=input(GetDlgItem(h,305)), key=normalize(input(GetDlgItem(h,306)));
        const bool badTitle=normalize(title).empty() || title.find_first_of("\r\n\t")!=std::string::npos;
        if (badTitle || key.find_first_of("\r\n\t")!=std::string::npos || !usable(key)) {
            MessageBoxA(h,badTitle?"Type a description.":"Enter a local service, such as MAIL or WEATHER.",
                        "Favorite Places",MB_OK|MB_ICONINFORMATION);
            SetFocus(GetDlgItem(h,badTitle?305:306));
            return TRUE;
        }
        if (resolve(key)!=resolve(edited.keyword)) edited.accesses=0;
        edited.name=title;
        edited.keyword=key;
        EndDialog(h,IDOK);
        return TRUE;
    }
    }
    return FALSE;
}

struct Directory {
    bool searching;
    std::string topic;
    PlacesList matches;
    int focused=97;
};

int selected(HWND h,int id) {
    auto row=SendDlgItemMessageA(h,id,LB_GETCURSEL,0,0);
    return row==LB_ERR?-1:static_cast<int>(SendDlgItemMessageA(h,id,LB_GETITEMDATA,row,0));
}
void list(HWND h,int id,const PlacesList& rows,int index) {
    SendDlgItemMessageA(h,id,LB_RESETCONTENT,0,0);
    std::vector<int> order;
    for (int i=0;i<int(rows.size());++i) order.push_back(i);
    if (&rows==&favorites() && prefs::current.sort!=prefs::unsorted) {
        auto& keys=recent();
        std::stable_sort(order.begin(),order.end(),[&](int a,int b) {
            if (prefs::current.sort==prefs::accesses) return rows[a].accesses>rows[b].accesses;
            if (prefs::current.sort==prefs::alphabetic)
                return lstrcmpiA(rows[a].name.c_str(),rows[b].name.c_str())<0;
            return std::find(keys.begin(),keys.end(),rows[a].keyword) <
                   std::find(keys.begin(),keys.end(),rows[b].keyword);
        });
    }
    int selection=0;
    for (int original:order) {
        auto item=SendDlgItemMessageA(h,id,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(rows[original].name.c_str()));
        if (item<0) continue;
        SendDlgItemMessageA(h,id,LB_SETITEMDATA,item,original);
        if (original==index) selection=static_cast<int>(item);
    }
    if (!rows.empty()) SendDlgItemMessageA(h,id,LB_SETCURSEL,selection,0);
}
void update(HWND h,Directory& d) {
    const int fav=d.searching?307:97;
    EnableWindow(GetDlgItem(h,IDOK),selected(h,d.focused)>=0);
    EnableWindow(GetDlgItem(h,304),selected(h,fav)>=0);
    if (!d.searching) EnableWindow(GetDlgItem(h,302),selected(h,fav)>=0);
    bool canAdd=favorites().size()<maxPlaces;
    if (d.searching) {
        const int i=selected(h,97);
        if (i<0) canAdd=false;
        else for (auto& f:favorites())
            if (resolve(f.keyword)==resolve(d.matches[i].keyword)) canAdd=false;
    }
    EnableWindow(GetDlgItem(h,303),canAdd);
}

INT_PTR CALLBACK directoryProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_INITDIALOG) {
        SetWindowLongPtrA(h,DWLP_USER,lp);
        prefs::styleDialog(h);
        auto& d=*reinterpret_cast<Directory*>(lp);
        if (d.searching) {
            SetDlgItemTextA(h,306,d.topic.c_str());
            list(h,97,d.matches,0);
            if (d.matches.empty()) SetDlgItemTextA(h,306,"No local matches");
        }
        list(h,d.searching?307:97,favorites(),-1);
        update(h,d);
        return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    auto& d=*reinterpret_cast<Directory*>(GetWindowLongPtrA(h,DWLP_USER));
    int id=LOWORD(wp), fav=d.searching?307:97;
    auto& saved=favorites();
    if (id==97 || id==307) {
        if (HIWORD(wp)==LBN_SETFOCUS || HIWORD(wp)==LBN_SELCHANGE || HIWORD(wp)==LBN_DBLCLK)
            d.focused=id;
        update(h,d);
        if (HIWORD(wp)!=LBN_DBLCLK) return TRUE;
        id=IDOK;
    }
    int index=selected(h,fav);
    switch (id) {
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    case 3: help(h); return TRUE;
    case IDOK: {
        auto& rows=d.focused==fav?saved:d.matches;
        int i=selected(h,d.focused);
        if (i<0 || i>=int(rows.size())) return TRUE;
        if (d.focused==fav) {
            if (rows[i].accesses<99999) ++rows[i].accesses;
            visit(h,rows[i].keyword);
            save(h);
        }
        EndDialog(h,resolve(rows[i].keyword));
        return TRUE;
    }
    case 304:
        if (index<0 || index>=int(saved.size())) return TRUE;
        if (MessageBoxA(h,"Remove the selected entry from Favorite Places?","Favorite Places",
                        MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES) return TRUE;
        saved.erase(saved.begin()+index);
        break;
    case 302: case 303: {
        const bool change=id==302;
        if (change && (index<0 || index>=int(saved.size()))) return TRUE;
        if (!change && saved.size()>=maxPlaces) return TRUE;
        Place edited=change?saved[index]:Place{};
        if (d.searching) {
            int i=selected(h,97);
            if (i<0 || i>=int(d.matches.size())) return TRUE;
            edited=d.matches[i];
        } else if (DialogBoxParamA(g_app.hInst,change?"OPENFAVORITE":"ADDFAVORITE",h,
                                    editProc,reinterpret_cast<LPARAM>(&edited))!=IDOK) return TRUE;
        if (change) saved[index]=edited;
        else { index=int(saved.size()); saved.push_back(edited); }
        break;
    }
    default: return FALSE;
    }
    save(h);
    list(h,fav,saved,std::max(0,index));
    SetFocus(GetDlgItem(h,fav));
    update(h,d);
    return TRUE;
}

void open(int command) {
    Prompt p{command,{}};
    bool failure=false;
    if (command!=Places) {
        for (;;) {
            auto answer=DialogBoxParamA(g_app.hInst,p.cmd==Find?"FINDBOX":failure?"HMIERROR":"GOTOBOX",
                g_app.hwndMain,promptProc,reinterpret_cast<LPARAM>(&p));
            if (answer==391) { p.cmd=Find; continue; }
            if (answer!=IDOK) return;
            if (p.cmd==Find) break;
            if (normalize(p.query)=="ASCII") { navigate(prefs::ascii); return; }
            if (normalize(p.query)=="HMI") { navigate(prefs::leave); navigate(Home); return; }
            int dest=resolve(p.query);
            if (dest && dest!=Quit && dest!=Go) {
                if (dest==Places) { p.cmd=Places; break; }
                if (dest==Find) { p.cmd=Find; p.query.clear(); continue; }
                navigate(dest); return;
            }
            failure=true;
        }
    }
    Directory d{p.cmd==Find,p.query,{}};
    if (d.searching) {
        const auto topic=normalize(p.query);
        auto consider=[&](const Link& link) {
            if (!usable(link.keyword)) return;
            std::string terms=std::string(link.name)+" "+link.keyword;
            for (auto& f:kDefaultFavorites) if (resolve(f.keyword)==link.id)
                terms+=" "+std::string(f.title);
            if (normalize(terms).find(topic)!=std::string::npos || resolve(topic)==link.id)
                d.matches.push_back({link.name,link.keyword});
        };
        for (const auto& link:destinations) consider(link);
        for (const auto& link:sections) consider(link);
    }
    auto dest=DialogBoxParamA(g_app.hInst,d.searching?"FINDRESULTS":"FAVORITEPLACES",
        g_app.hwndMain,directoryProc,reinterpret_cast<LPARAM>(&d));
    if (dest>=Home && dest<=Shopping) navigate(static_cast<int>(dest));
}
} // namespace services
