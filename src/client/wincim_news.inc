// WinCIM 2.0.1 Executive News. Only the built-in offline service supplies text.
// Dates, wire codes, ticker tags and folder membership are demonstration data.
namespace news {
using mail::add;
using mail::dialog;
using mail::enable;
using mail::select;
using mail::selected;
using mail::state;
using mail::text;
constexpr int preferences=476, folderCommand=471, retrieve=472, toolsCommand=477;
constexpr UINT toggle=WM_APP+74;
constexpr int personal=0, current=1, ticker=2;
constexpr const char* names[]={"COMPUTING","Current News","News by Company Ticker"};
constexpr const char* wires[]={"AP US & World","AP Sports","AP Financial","Reuters World Report",
    "Reuters Sports Report","Reuters Euro Community","Reuters Financial Report","OTC NewsAlert",
    "The Washington Post","UPI US & World"};
constexpr int wireCount=int(std::size(wires));
struct Settings {
    bool folders=true, toolbox=true, remove=false, minimized=false;
};
Settings options;
struct Item {
    int folder,wire;
    std::string symbol,date,time,title,body;
    bool marked=false,removed=false;
    std::string destination() const { return folder==ticker?symbol:names[folder]; }
    mail::Letter copy() const {
        mail::Letter result{title,body,"News Story",date+"   "+time,{}};
        result.story=true;
        return result;
    }
};
std::vector<Item> pool;
using Index=std::vector<int>;
HWND surface=nullptr, folders=nullptr, tools=nullptr, headline=nullptr;
bool active() { return surface!=nullptr; }
int folder=personal;
size_t headlineIndex=0;

void seed() {
    if (!pool.empty()) return;
    for (int f:{personal,current,ticker}) {
        int n=0;
        for (auto& source:g_app.news_stories) {
            bool second=n++%2!=0;
            pool.push_back({f,second?3:0,second?"GIF":"CIS",second?"09/02/95":"09/03/95",
                second?"9:01 AM":"10:34 AM",source.first,source.second});
        }
    }
}
Index itemsIn(int f) {
    Index result;
    for (int i=0;i<int(pool.size());++i)
        if (!pool[i].removed && (f<0?pool[i].marked:pool[i].folder==f)) result.push_back(i);
    return result;
}
void markState() {
    bool any=!itemsIn(-1).empty();
    if (tools) enable(tools,retrieve,any);
    EnableMenuItem(GetMenu(g_app.hwndMain),retrieve,MF_BYCOMMAND|(any?MF_ENABLED:MF_GRAYED));
}
void note(HWND h,const char* s) { MessageBoxA(h,s,"Executive News",MB_OK|MB_ICONINFORMATION); }
bool ask(HWND h,const char* s) {
    return MessageBoxA(h,s,"Executive News",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
}
int dateNumber(const std::string& date) {
    int m=0,d=0,y=0;
    char extra=0;
    if (std::sscanf(date.c_str(),"%2d/%2d/%2d%c",&m,&d,&y,&extra)!=3 ||
        m<1 || m>12 || y<0 || d<1) return -1;
    static constexpr int days[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    if (d>days[m]+int(m==2 && y%4==0 && y!=0)) return -1;
    return y*10000+m*100+d;
}
void retrieveAll() {
    auto& cabinet=mail::session().folders;
    for (int n:itemsIn(-1)) {
        auto& item=pool[n];
        auto name=item.destination();
        auto match=std::find_if(cabinet.begin(),cabinet.end(),[&](const auto& f){
            return normalize(f.name)==normalize(name);
        });
        if (match==cabinet.end()) {
            cabinet.push_back({name,{}});
            match=cabinet.end()-1;
        }
        match->letters.push_back(item.copy());
        item.marked=false;
        if (options.remove && item.folder==personal) item.removed=true;
    }
}
INT_PTR CALLBACK preferencesProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& value=state<Settings>(h,msg,l);
    struct Field { int id; bool Settings::*flag; };
    constexpr Field fields[]={{227,&Settings::folders},{225,&Settings::toolbox},
                              {204,&Settings::remove},{230,&Settings::minimized}};
    if (msg==WM_INITDIALOG) {
        for (auto f:fields) CheckDlgButton(h,f.id,value.*f.flag?BST_CHECKED:BST_UNCHECKED);
    } else if (LOWORD(w)==3) {
        note(h,"Show the folder selector or toolbox on entering Executive News. Delete Retrieved Stories "
               "removes copies from the personal news folder after Get All. Public stories stay available. "
               "Settings last until this preview closes.");
    } else if (LOWORD(w)==IDOK) {
        for (auto f:fields) value.*f.flag=IsDlgButtonChecked(h,f.id)==BST_CHECKED;
        EndDialog(h,IDOK);
    } else if (LOWORD(w)==IDCANCEL) EndDialog(h,IDCANCEL);
    else return FALSE;
    return TRUE;
}

// Keep the measured dialog geometry as the minimum and distribute extra
// space to the list or text area. The button row follows the lower edge.
struct Layout {
    int width=0,height=0;
    RECT client{};
    struct Child { HWND h; RECT rect; int id; };
    std::vector<Child> children;
    void init(HWND h) {
        RECT r{}; GetWindowRect(h,&r); width=r.right-r.left; height=r.bottom-r.top;
        GetClientRect(h,&client);
        for (auto child=GetWindow(h,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)) {
            GetWindowRect(child,&r);
            MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);
            children.push_back({child,r,GetDlgCtrlID(child)});
        }
    }
    bool adjust(HWND h,UINT msg,WPARAM w,LPARAM l,int stretch) {
        if (!width) return false;
        if (msg==WM_GETMINMAXINFO) {
            reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize=POINT{width,height};
            return true;
        }
        if (msg!=WM_SIZE || w==SIZE_MINIMIZED) return false;
        RECT r{}; GetClientRect(h,&r);
        int dx=r.right-client.right,dy=r.bottom-client.bottom;
        for (auto& c:children) {
            int x=c.rect.left,y=c.rect.top,cx=c.rect.right-x,cy=c.rect.bottom-y;
            if (stretch==82 && (c.id==82 || c.id==83 || c.id==501 || c.id==502)) {
                cx+=dx;
                if (c.id==83 || c.id==502) y+=dy/2;
                if (c.id==82) cy+=dy/2;
                if (c.id==83) cy+=dy-dy/2;
            } else if (c.id==stretch) { cx+=dx;cy+=dy; }
            else if (stretch==98) { if (c.id!=399) x+=dx; }
            else if (c.id==103 || c.id==345) x+=dx;
            else if (c.id!=295) { x+=dx/2;y+=dy; }
            MoveWindow(c.h,x,y,cx,cy,TRUE);
        }
        return true;
    }
};

struct Query {
    int source=personal,field=391;
    bool wire[wireCount]{};
    std::string term;
    int from=0,to=999999;
    bool match(const Item& i) const {
        if (i.removed || i.folder!=source) return false;
        if (source==ticker) return normalize(i.symbol)==term;
        if (!wire[i.wire]) return false;
        if (source==current) return true;
        int date=dateNumber(i.date);
        if (date<from || date>to) return false;
        auto value=field==390?i.symbol:field==391?i.title:field==392?i.body.substr(0,i.body.find('\n')):i.body;
        return normalize(value).find(term)!=std::string::npos;
    }
};

// In the original list the checkbox is a hit target separate from selection.
LRESULT CALLBACK listProc(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if (msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK) {
        DWORD hit=static_cast<DWORD>(SendMessageA(h,LB_ITEMFROMPOINT,0,l));
        if (LOWORD(l)<17 && !HIWORD(hit)) {
            if (msg==WM_LBUTTONDOWN) {
                SetFocus(h); SendMessageA(h,LB_SETCURSEL,LOWORD(hit),0);
                SendMessageA(GetParent(h),toggle,LOWORD(hit),0);
            }
            return 0;
        }
    }
    if (msg==WM_KEYDOWN && w==VK_SPACE) {
        if (!(l&(1L<<30))) SendMessageA(GetParent(h),toggle,SendMessageA(h,LB_GETCURSEL,0,0),0);
        return 0;
    }
    if (msg==WM_CHAR && w==VK_SPACE) return 0;
    if (msg==WM_NCDESTROY) RemoveWindowSubclass(h,listProc,1);
    return DefSubclassProc(h,msg,w,l);
}
void checklist(HWND h) {
    HWND list=GetDlgItem(h,81);
    HDC dc=GetDC(list);
    auto old=SelectObject(dc,reinterpret_cast<HFONT>(SendMessageA(list,WM_GETFONT,0,0)));
    TEXTMETRICA tm{}; GetTextMetricsA(dc,&tm);
    SelectObject(dc,old);ReleaseDC(list,dc);
    SendMessageA(list,LB_SETITEMHEIGHT,0,std::max(15L,tm.tmHeight+1));
    SetWindowSubclass(list,listProc,1,0);
}
void draw(const DRAWITEMSTRUCT& d,bool checked,const std::string& label) {
    auto dc=d.hDC;
    int save=SaveDC(dc);
    RECT r=d.rcItem;
    bool sel=(d.itemState&ODS_SELECTED)!=0;
    FillRect(dc,&r,GetSysColorBrush(sel?COLOR_HIGHLIGHT:COLOR_WINDOW));
    SetTextColor(dc,GetSysColor(sel?COLOR_HIGHLIGHTTEXT:COLOR_WINDOWTEXT));
    SetBkMode(dc,TRANSPARENT);
    RECT check={r.left+1,r.top+1,r.left+14,r.top+14};
    DrawFrameControl(dc,&check,DFC_BUTTON,DFCS_BUTTONCHECK|(checked?DFCS_CHECKED:0));
    r.left+=17;
    DrawTextA(dc,label.c_str(),-1,&r,DT_NOPREFIX|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
    if (d.itemState&ODS_FOCUS) DrawFocusRect(dc,&d.rcItem);
    RestoreDC(dc,save);
}
INT_PTR CALLBACK searchProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_MEASUREITEM) {reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=16;return TRUE;}
    if (msg!=WM_INITDIALOG && !GetWindowLongPtrA(h,DWLP_USER)) return FALSE;
    auto& q=state<Query>(h,msg,l);
    if (msg==WM_INITDIALOG) {
        SetWindowTextA(h,(std::string("Search for Stories in ")+names[q.source]).c_str());
        checklist(h);
        for (auto name:wires) add(h,81,name);
        select(h,81,0);
        for (int id:{175,400,81}) enable(h,id,q.source!=ticker);
        for (int id:{390,391,392,393,285,395,502,503}) enable(h,id,q.source==personal);
        enable(h,305,q.source!=current);
        if (q.source!=current) CheckRadioButton(h,390,393,q.source==ticker?390:q.field);
        if (q.source==ticker) { SetFocus(GetDlgItem(h,305)); return FALSE; }
        return TRUE;
    }
    if (msg==WM_DRAWITEM) {
        auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        if (d.itemID<wireCount) draw(d,q.wire[d.itemID],wires[d.itemID]);
        return TRUE;
    }
    if (msg==toggle) {
        if (w<wireCount) q.wire[w]=!q.wire[w];
        InvalidateRect(GetDlgItem(h,81),nullptr,FALSE);
        return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    switch (LOWORD(w)) {
    case IDCANCEL: EndDialog(h,IDCANCEL); break;
    case 3: note(h,"Current News searches selected wires. For ticker search try CIS or GIF. "
                   "Personal search matches one phrase. Enter optional dates as MM/DD/YY."); break;
    case 175: case 400:
        for (auto& f:q.wire) f=LOWORD(w)==175;
        InvalidateRect(GetDlgItem(h,81),nullptr,FALSE);
        break;
    case IDOK: {
        for (int id=390;id<=393;++id) if (IsDlgButtonChecked(h,id)) q.field=id;
        q.term=normalize(input(GetDlgItem(h,305)));
        auto a=input(GetDlgItem(h,285)),b=input(GetDlgItem(h,395));
        q.from=a.empty()?0:dateNumber(a);q.to=b.empty()?999999:dateNumber(b);
        if (q.from<0 || q.to<q.from) {note(h,"Check the date range (MM/DD/YY).");break;}
        if (std::none_of(pool.begin(),pool.end(),[&](auto& story){return q.match(story);})) {
            note(h,"No stories found.");break;
        }
        EndDialog(h,IDOK);break;
    }
    default:return FALSE;
    }
    return TRUE;
}

struct Collection {
    Index rows;
    int pos=0;
    bool markedList=false,search=false;
    Layout size;
    void prune() {
        rows.erase(std::remove_if(rows.begin(),rows.end(),[&](int i){
            return pool[i].removed || (markedList && !pool[i].marked);
        }),rows.end());
        pos=std::max(0,std::min(pos,int(rows.size())-1));
    }
    Item& story() const { return pool[rows[pos]]; }
};
struct Reader {
    Collection& list;
    bool preview;
    Layout size;
};
void showStory(HWND h,Reader& view) {
    auto& list=view.list;
    auto& story=list.story();
    SetWindowTextA(h,story.title.c_str());
    text(h,295,story.date+"    "+story.time);
    bool more=list.pos+1<int(list.rows.size());
    if (!more && GetFocus()==GetDlgItem(h,IDOK))
        SendMessageA(h,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(GetDlgItem(h,IDCANCEL)),TRUE);
    enable(h,IDOK,more);
    enable(h,240,list.markedList || story.folder==personal);
    if (!list.markedList) text(h,330,story.marked?"Un&mark":"&Mark");
    if (view.preview) {
        text(h,372,std::to_string(story.body.size()));
        text(h,280,story.destination());
        text(h,80,story.body.substr(0,story.body.find('\n')));
    } else {
        text(h,345,"100%");
        text(h,80,mail::editLines(story.body));
    }
}
bool discard(HWND h,Item& story) {
    if (story.folder!=personal || !ask(h,story.marked?"This story is marked. Delete it from the personal folder?":
                                                    "Delete this story from the personal folder?")) return false;
    story.removed=true;story.marked=false;
    return true;
}
INT_PTR CALLBACK storyProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if (msg!=WM_INITDIALOG && !GetWindowLongPtrA(h,DWLP_USER)) return FALSE;
    auto& view=state<Reader>(h,msg,l);
    auto& list=view.list;
    if (msg==WM_INITDIALOG) {
        if (!view.preview) view.size.init(h);
        showStory(h,view);
        return TRUE;
    }
    if (view.size.adjust(h,msg,w,l,80)) return TRUE;
    if (msg!=WM_COMMAND || list.rows.empty()) return FALSE;
    auto& story=list.story();
    switch (LOWORD(w)) {
    case IDOK: if (list.pos+1<int(list.rows.size())) { ++list.pos; showStory(h,view); } break;
    case IDCANCEL: case 288: EndDialog(h,LOWORD(w)); break;
    case 330: story.marked=!story.marked; showStory(h,view); break;
    case 260: {
        auto copy=story.copy();
        mail::CabinetState filing{&copy};
        dialog(h,"FCSELECT",mail::cabinetProc,filing);
        break;
    }
    case 240:
        if (list.markedList) story.marked=false;
        else if (!discard(h,story)) break;
        EndDialog(h,IDOK);break;
    case 3: note(h,"Next previews another headline. Mark stories for the local Filing Cabinet.");break;
    default:return FALSE;
    }
    return TRUE;
}

// Reading a cabinet copy uses FCSTORYBOX even after the news desktop closes.
struct Saved {
    int source,index;
    Layout size;
    int next() const {
        auto& all=mail::entries(source);
        for (int i=index+1;i<int(all.size());++i) if (all[i].story) return i;
        return -1;
    }
    void show(HWND h) {
        const auto& copy=mail::entries(source)[index];
        SetWindowTextA(h,copy.subject.c_str());
        text(h,295,copy.date);text(h,80,mail::editLines(copy.body));
        if (next()<0 && GetFocus()==GetDlgItem(h,IDOK))
            SendMessageA(h,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(GetDlgItem(h,IDCANCEL)),TRUE);
        enable(h,IDOK,next()>=0);
    }
};
INT_PTR CALLBACK savedProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if (msg!=WM_INITDIALOG && !GetWindowLongPtrA(h,DWLP_USER)) return FALSE;
    auto& v=state<Saved>(h,msg,l);
    if (msg==WM_INITDIALOG) {v.size.init(h);v.show(h);return TRUE;}
    if (v.size.adjust(h,msg,w,l,80)) return TRUE;
    if (msg!=WM_COMMAND) return FALSE;
    switch (LOWORD(w)) {
    case IDOK: if (v.next()>=0) { v.index=v.next();v.show(h); } break;
    case IDCANCEL: EndDialog(h,IDCANCEL);break;
    case 260: {
        auto copy=mail::entries(v.source)[v.index];
        mail::CabinetState filing{&copy,v.source,true};
        if (dialog(h,"FCSTORE",mail::cabinetProc,filing)==210) EndDialog(h,240);
        break;
    }
    case 240: if (ask(h,"Delete this news story from the Filing Cabinet?")) EndDialog(h,240);break;
    default:return FALSE;
    }
    return TRUE;
}
bool filed(HWND owner,int source,int& index) {
    Saved v{source,index,{}};
    auto result=dialog(owner,"FCSTORYBOX",savedProc,v);
    index=v.index;
    return result==240;
}

std::string rowLabel(const Item& item) {
    return std::string(item.wire==0?"AP     ":"RTR   ")+item.date.substr(0,5)+"    "+item.time+"     "+item.title;
}
void listRows(HWND h,Collection& list) {
    if (!list.markedList) {
        std::string title=list.search?"Search of ":"Browse of ";
        title+=names[folder];title+=":  "+std::to_string(list.rows.size())+" Stories";
        SetWindowTextA(h,title.c_str());
    }
    SendDlgItemMessageA(h,81,LB_RESETCONTENT,0,0);
    for (int n:list.rows) add(h,81,list.markedList?pool[n].destination()+"\t"+pool[n].title:rowLabel(pool[n]));
    select(h,81,list.pos);
    enable(h,240,list.markedList || folder==personal);
    if (!list.markedList) text(h,330,list.story().marked?"Un&mark":"&Mark");
    SetFocus(GetDlgItem(h,81));
}
INT_PTR CALLBACK listDlg(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_MEASUREITEM) {reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=16;return TRUE;}
    if (msg!=WM_INITDIALOG && !GetWindowLongPtrA(h,DWLP_USER)) return FALSE;
    auto& list=state<Collection>(h,msg,l);
    if (msg==WM_INITDIALOG) {
        if (!list.markedList) { list.size.init(h);checklist(h); }
        else {
            int stop=70;
            SendDlgItemMessageA(h,81,LB_SETTABSTOPS,1,reinterpret_cast<LPARAM>(&stop));
        }
        listRows(h,list);
        return FALSE;
    }
    if (list.size.adjust(h,msg,w,l,81)) return TRUE;
    if (msg==WM_DRAWITEM) {
        auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        if (d.itemID<list.rows.size()) {
            auto& item=pool[list.rows[d.itemID]];
            draw(d,item.marked,rowLabel(item));
        }
        return TRUE;
    }
    if (msg!=WM_COMMAND && msg!=toggle) return FALSE;
    int cmd=msg==toggle?330:LOWORD(w);
    if (cmd==IDCANCEL) { EndDialog(h,IDCANCEL);return TRUE; }
    if (cmd==3) {note(h,"Get All copies marked stories into their matching Filing Cabinet folders.");return TRUE;}
    int pos=selected(h,81);
    if (pos<0 || pos>=int(list.rows.size())) return FALSE;
    list.pos=pos;
    if (cmd==81 && HIWORD(w)==LBN_DBLCLK) cmd=list.markedList?350:IDOK;
    if (cmd==81 && HIWORD(w)==LBN_SELCHANGE && !list.markedList) {
        text(h,330,list.story().marked?"Un&mark":"&Mark");
        return TRUE;
    }
    if (cmd==IDOK && list.markedList) {
        retrieveAll();EndDialog(h,IDOK);return TRUE;
    }
    if (cmd==330) list.story().marked=!list.story().marked;
    else if (cmd==240) {
        if (list.markedList) list.story().marked=false;
        else discard(h,list.story());
    } else if (cmd==IDOK || cmd==350) {
        Reader view{list,cmd==350,{}};
        if (!view.preview || dialog(h,list.markedList?"MARKEDPREVIEW":"PREVIEWBOX",storyProc,view)==288) {
            view.preview=false;
            dialog(h,"STORYBOX",storyProc,view);
        }
    } else return FALSE;
    list.prune();
    if (list.rows.empty()) EndDialog(h,IDCANCEL);
    else listRows(h,list);
    return TRUE;
}

INT_PTR CALLBACK clearProc(HWND h,UINT msg,WPARAM w,LPARAM) {
    if (msg==WM_INITDIALOG) {
        SetWindowTextA(h,"Clear folder COMPUTING");
        CheckRadioButton(h,236,237,236);
        text(h,235,"09/03/95");
        return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    switch (LOWORD(w)) {
    case IDCANCEL: EndDialog(h,IDCANCEL);break;
    case 3: note(h,"This removes local example stories only. Enter the cutoff as MM/DD/YY.");break;
    case 236: case 237: enable(h,235,LOWORD(w)==236);break;
    case IDOK: {
        int limit=IsDlgButtonChecked(h,237)?999999:dateNumber(input(GetDlgItem(h,235)));
        if (limit<0) {note(h,"Enter a date as MM/DD/YY.");break;}
        auto rows=itemsIn(personal);
        if (!ask(h,"Clear the selected stories, including their marks, from the personal folder?")) break;
        for (auto n:rows) if (dateNumber(pool[n].date)<limit) {
            pool[n].removed=true;pool[n].marked=false;
        }
        EndDialog(h,IDOK);break;
    }
    default:return FALSE;
    }
    return TRUE;
}

void folderActions(HWND h) {
    bool any=!itemsIn(folder).empty();
    enable(h,IDOK,folder==personal && any);
    enable(h,180,folder==personal && any);
    enable(h,370,any);
    SendMessageA(h,DM_SETDEFID,folder==personal?IDOK:370,0);
}
void refresh() {
    markState();
    if (!folders) return;
    for (int id:{82,83}) SendDlgItemMessageA(folders,id,LB_RESETCONTENT,0,0);
    for (int f:{personal,current,ticker}) {
        std::string count=f==ticker?"":std::to_string(itemsIn(f).size());
        add(folders,f==personal?82:83,std::string(names[f])+"\t"+count);
    }
    select(folders,82,folder==personal?0:-1);
    select(folders,83,folder-1);
    folderActions(folders);
}
void marked(HWND owner) {
    Collection list;
    list.markedList=true;
    list.rows=itemsIn(-1);
    if (!list.rows.empty() && dialog(owner,"MARKEDSTORIES",listDlg,list)==IDOK)
        status("Stories filed. Press Ctrl+F to open the Filing Cabinet.");
    refresh();
}
void browse(HWND h,bool search) {
    Collection list;
    list.search=search;
    if (search) {
        Query q;
        q.source=folder;
        for (auto& bit:q.wire) bit=true;
        if (dialog(h,"SEARCHFOLDER",searchProc,q)!=IDOK) return;
        for (int n:itemsIn(folder)) if (q.match(pool[n])) list.rows.push_back(n);
    } else if (folder==personal) list.rows=itemsIn(folder);
    if (!list.rows.empty()) dialog(h,"STORYLIST",listDlg,list);
    refresh();
}

Layout folderSize,headlineSize;
INT_PTR CALLBACK folderProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_INITDIALOG) {
        folderSize={};folderSize.init(h);
        int tab=135;
        for (int id:{82,83}) SendDlgItemMessageA(h,id,LB_SETTABSTOPS,1,reinterpret_cast<LPARAM>(&tab));
        if (newsIcons[6]) SendMessageA(h,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(newsIcons[6]));
        return TRUE;
    }
    if (folderSize.adjust(h,msg,w,l,82)) return TRUE;
    if (msg==WM_NCDESTROY) { folderSize={};folders=nullptr; }
    if (msg==WM_CLOSE) { ShowWindow(h,SW_HIDE); return TRUE; }
    if (msg!=WM_COMMAND) return FALSE;
    int cmd=LOWORD(w);
    if (cmd==82 || cmd==83) {
        if (HIWORD(w)!=LBN_SELCHANGE && HIWORD(w)!=LBN_DBLCLK) return FALSE;
        int pos=selected(h,cmd);
        if (pos<0) return TRUE;
        folder=cmd==82?personal:pos+1;
        select(h,cmd==82?83:82,-1);
        folderActions(h);
        if (HIWORD(w)!=LBN_DBLCLK) return TRUE;
        cmd=folder==personal?IDOK:370;
    }
    switch (cmd) {
    case IDOK: case 370: browse(h,cmd==370);break;
    case 180:
        if (folder==personal) {dialog(h,"CLEARFOLDER",clearProc,folder);refresh();}
        break;
    case IDCANCEL: ShowWindow(h,SW_HIDE);break;
    default: return FALSE;
    }
    return TRUE;
}
void showFolders() {
    if (!folders) return;
    refresh();
    ShowWindow(folders,SW_SHOW);BringWindowToTop(folders);
    SetFocus(GetDlgItem(folders,folder==personal?82:83));
}

void drawIconItem(const DRAWITEMSTRUCT& d,int idx) {
    RECT r=d.rcItem;
    bool tool=idx<6;
    int offset=(d.itemState&ODS_SELECTED)?1:0;
    FillRect(d.hDC,&r,GetSysColorBrush(COLOR_BTNFACE));
    if (tool) DrawEdge(d.hDC,&r,offset?EDGE_SUNKEN:EDGE_RAISED,BF_RECT);
    int size=std::min(32L,std::min(r.right-r.left,r.bottom-r.top)-(tool?6:0));
    int x=(r.right+r.left-size)/2+offset,y=(r.bottom+r.top-size)/2+offset;
    if (newsIcons[idx]) DrawIconEx(d.hDC,x,y,newsIcons[idx],size,size,0,nullptr,DI_NORMAL);
    else {
        constexpr int fallback[]={News,Cabinet,Tasks,Write,Find,Quit,Places,News};
        emblem(d.hDC,fallback[idx],x,y,size,size);
    }
    if (d.itemState&ODS_DISABLED) {
        RECT shade{x,y,x+size,y+size};
        for (int row=shade.top;row<shade.bottom;++row)
            for (int col=shade.left+(row&1);col<shade.right;col+=2)
                SetPixelV(d.hDC,col,row,GetSysColor(COLOR_BTNFACE));
    }
    if (d.itemState&ODS_FOCUS) { InflateRect(&r,-3,-3);DrawFocusRect(d.hDC,&r); }
}
INT_PTR CALLBACK toolsProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
        ShowWindow(h,SW_HIDE); return TRUE;
    }
    if (msg==WM_DRAWITEM && w>=470 && w<=475) {
        drawIconItem(*reinterpret_cast<DRAWITEMSTRUCT*>(l),int(w)-470);return TRUE;
    }
    if (msg==WM_COMMAND && LOWORD(w)==folderCommand) {showFolders();return TRUE;}
    if (msg==WM_COMMAND && LOWORD(w)==retrieve) {marked(h);return TRUE;}
    if (msg==WM_NCDESTROY) tools=nullptr;
    return FALSE;
}
INT_PTR CALLBACK headlineProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_INITDIALOG) {
        headlineSize={};headlineSize.init(h);
        if (newsIcons[7]) SendMessageA(h,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(newsIcons[7]));
        headlineIndex=0;
        if (!g_app.news_stories.empty()) text(h,98,g_app.news_stories[0].first);
        enable(h,IDOK,g_app.news_stories.size()>1);
        return TRUE;
    }
    if (msg==WM_NCDESTROY) { headline=nullptr;headlineSize={}; }
    if (msg==WM_DRAWITEM && w==399) {
        drawIconItem(*reinterpret_cast<DRAWITEMSTRUCT*>(l),7);return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
        DestroyWindow(h);SetFocus(active()?surface:workspace);return TRUE;
    }
    if (msg==WM_COMMAND && LOWORD(w)==IDOK && !g_app.news_stories.empty()) {
        headlineIndex=(headlineIndex+1)%g_app.news_stories.size();
        text(h,98,g_app.news_stories[headlineIndex].first);
        return TRUE;
    }
    return headlineSize.adjust(h,msg,w,l,98);
}
void showHeadline() {
    bool first=!headline;
    if (first) {
        headline=CreateDialogA(g_app.hInst,"HEADLINENEWS",g_app.hwndMain,headlineProc);
        if (!headline) {note(g_app.hwndMain,"Could not open News Headline.");return;}
        RECT r{};GetClientRect(g_app.hwndMain,&r);
        SetWindowPos(headline,HWND_TOP,20,r.bottom-headlineSize.height-30,0,0,SWP_NOSIZE);
    }
    if (first && options.minimized) ShowWindow(headline,SW_SHOWMINNOACTIVE);
    else { ShowWindow(headline,SW_RESTORE);BringWindowToTop(headline);SetFocus(GetDlgItem(headline,IDOK)); }
}

void fit() {
    if (!active()) return;
    RECT r{};GetWindowRect(workspace,&r);
    MapWindowPoints(nullptr,g_app.hwndMain,reinterpret_cast<POINT*>(&r),2);
    MoveWindow(surface,r.left,r.top,r.right-r.left,r.bottom-r.top,TRUE);
}
void enter() {
    if (active()) { showFolders();return; }
    if (headline) DestroyWindow(headline);
    seed();folder=personal;
    auto main=g_app.hwndMain;
    surface=CreateWindowExA(WS_EX_CLIENTEDGE,"STATIC","",WS_CHILD|WS_CLIPCHILDREN|WS_CLIPSIBLINGS|SS_GRAYRECT,
                            0,0,0,0,main,nullptr,g_app.hInst,nullptr);
    if (!surface) return;
    fit();
    folders=CreateDialogA(g_app.hInst,"SELECTFOLDER",surface,folderProc);
    tools=CreateDialogA(g_app.hInst,"ENSTOOLS",surface,toolsProc);
    if (!folders || !tools) {
        DestroyWindow(surface);surface=nullptr;
        note(main,"The news desktop could not be opened.");return;
    }
    ShowWindow(workspace,SW_HIDE);
    ShowWindow(surface,SW_SHOW);
    BringWindowToTop(surface);
    SendMessageA(main,prefs::refreshMenu,0,0);
    SetWindowPos(tools,nullptr,8,8,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    if (options.toolbox) ShowWindow(tools,SW_SHOW);
    refresh();
    if (options.folders) showFolders(); else SetFocus(main);
    status("Executive News - local examples only");
}
bool leave() {
    if (!active()) return true;
    if (!itemsIn(-1).empty() && !ask(g_app.hwndMain,"Leaving the news desktop will unmark stories. Leave now?"))
        return false;
    for (auto& i:pool) i.marked=false;
    DestroyWindow(surface);surface=nullptr;
    ShowWindow(workspace,SW_SHOW);
    SendMessageA(g_app.hwndMain,prefs::refreshMenu,0,0);
    SetFocus(workspace);
    status("Local connection");
    return true;
}
bool handle(MSG& m) {
    if (m.message==WM_KEYDOWN && GetKeyState(VK_CONTROL)<0) {
        if (m.wParam=='E') {enter();return true;}
        if (m.wParam=='L' && active()) {leave();return true;}
        return false;
    }
    if (m.message==WM_SYSKEYDOWN && (m.wParam=='T' || m.wParam=='P' || m.wParam=='F' ||
        m.wParam=='S' || m.wParam=='W' || m.wParam=='H')) return false;
    for (auto h:{headline,folders,tools}) {
        if (!h || !IsWindowVisible(h) || !(m.hwnd==h || IsChild(h,m.hwnd))) continue;
        if (m.message==WM_KEYDOWN && m.wParam==VK_ESCAPE) {SendMessageA(h,WM_CLOSE,0,0);return true;}
        if (IsDialogMessageA(h,&m)) return true;
    }
    return false;
}
} // namespace news
