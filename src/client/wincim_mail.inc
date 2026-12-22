// WinCIM 2.0.1 mail. Baskets and folders live in this process only and are not
// written to disk. Sending goes through sendNow, which wincim_session.inc sets.
namespace mail {
constexpr int preferences=413, sentNow=225;
using Names=std::vector<std::string>;
// What travels with a letter besides its text
struct File {
    std::string name, about;
    uint8_t type=cis::mail::kBinary;
    std::shared_ptr<const std::string> bytes; // Read when the file is attached
};
struct Letter {
    std::string subject, body, from, date;
    Names recipients;
    int importance=1, sensitivity=0;
    bool receipt=false, fixed=false, story=false;
    std::optional<cis::DosDate> release, expires;
    std::vector<File> files;
    bool sample=false;     // Built in, not anybody's mail
    uint16_t number=0;     // At the host
    std::string id, reply; // The host's name for this letter, and for the one that it answers
};
using Letters=std::vector<Letter>;
// True when the host has taken the letter. Null in the offline preview and in tests.
bool (*sendNow)(HWND owner,const Letter& letter)=nullptr;
bool stopped=false; // Somebody pressed Cancel while it was sending.
// Sends from the front until something goes wrong. Returns how many are gone.
size_t sendAll(HWND owner,Letters& letters) {
    size_t sent=0;
    for (stopped=false; !letters.empty() && !stopped && sendNow(owner,letters.front()); ++sent) letters.erase(letters.begin());
    return sent;
}

std::string dateText(const cis::DosTimestamp& t) {
    static constexpr const char* months[]={"???","Jan","Feb","Mar","Apr","May","Jun",
                                          "Jul","Aug","Sep","Oct","Nov","Dec"};
    const unsigned month=t.date.month;
    char date[40]{};
    std::snprintf(date,sizeof date,"%02d-%s-%02d  %02d:%02d%s",
        t.date.day,months[month<=12?month:0],t.date.year%100,
        t.hour%12?t.hour%12:12,t.minute,t.hour<12?"AM":"PM");
    return date;
}
struct Folder { std::string name; Letters letters; };
struct Mailbox {
    Letters incoming, drafts;
    std::vector<Folder> folders;
    int autoFolder=-1;
    Mailbox() {
        for (auto& m:g_app.mail_msgs) {
            incoming.push_back({m.subject,m.body,m.from,dateText(m.timestamp),{m.to}});
            incoming.back().sample=true;
        }
        for (const auto& name:g_app.cabinet_folders) {
            Folder f{name,{}};
            if (normalize(name)=="INBOX") f.letters=incoming;
            if (normalize(name)=="FORUMS")
                for (const auto& post:g_app.forum_msgs) {
                    f.letters.push_back({post.subject,post.body,post.author,"",{"Forum"}});
                    f.letters.back().sample=true;
                }
            folders.push_back(std::move(f));
        }
    }
};
Mailbox& session() {
    static Mailbox data;
    return data;
}

template<class T> T& state(HWND h,UINT msg,LPARAM lp) {
    if (msg==WM_INITDIALOG) SetWindowLongPtrA(h,DWLP_USER,lp);
#if CIS_TARGET_ERA == 1995
    if (msg==WM_INITDIALOG) prefs::styleDialog(h);
#endif
    return *reinterpret_cast<T*>(GetWindowLongPtrA(h,DWLP_USER));
}
template<class T> INT_PTR dialog(HWND h,const char* name,DLGPROC proc,T& data) {
    auto result=DialogBoxParamA(g_app.hInst,name,h,proc,reinterpret_cast<LPARAM>(&data));
    if (result==-1) MessageBoxA(h,"This window could not be opened.",name,MB_ICONERROR);
    return result;
}
void text(HWND h,int id,const std::string& value) {
    SetDlgItemTextA(h,id,value.c_str());
}
void enable(HWND h,int id,bool on) {
    EnableWindow(GetDlgItem(h,id),on);
}
void add(HWND h,int id,const std::string& name,bool combo=false) {
    SendDlgItemMessageA(h,id,combo?CB_ADDSTRING:LB_ADDSTRING,0,reinterpret_cast<LPARAM>(name.c_str()));
}
int selected(HWND h,int id=99) {
    return static_cast<int>(SendDlgItemMessageA(h,id,LB_GETCURSEL,0,0));
}
void select(HWND h,int id,int index) {
    SendDlgItemMessageA(h,id,LB_SETCURSEL,index,0);
}
bool confirm(HWND h,const char* question) {
    return MessageBoxA(h,question,"CompuServe Mail",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES;
}
void info(HWND h,const std::string& note) {
    MessageBoxA(h,note.c_str(),"CompuServe Mail",MB_OK|MB_ICONINFORMATION);
}
void addressSummary(HWND h,const Names& names) {
    SendDlgItemMessageA(h,211,CB_RESETCONTENT,0,0);
    for (auto& name:names) add(h,211,name,true);
    SendDlgItemMessageA(h,211,CB_SETCURSEL,0,0);
    text(h,217,std::to_string(names.size())+(names.size()==1?" recipient":" recipients"));
}

// Release and expiration dates are typed in the order that Windows is set to.
struct DateOrder { int year, month, day; };
DateOrder dateOrder() {
    char order[4]{};
    GetLocaleInfoA(LOCALE_USER_DEFAULT,LOCALE_IDATE,order,sizeof order);
    if (order[0]=='1') return {2,1,0};
    if (order[0]=='2') return {0,1,2};
    return {2,0,1};
}
std::string showDate(const std::optional<cis::DosDate>& date) {
    if (!date) return {};
    const auto at=dateOrder();
    int part[3]{};
    part[at.year]=date->year;
    part[at.month]=date->month;
    part[at.day]=date->day;
    char between[5]{}, out[40]{};
    GetLocaleInfoA(LOCALE_USER_DEFAULT,LOCALE_SDATE,between,sizeof between);
    std::snprintf(out,sizeof out,"%d%s%d%s%d",part[0],between,part[1],between,part[2]);
    return out;
}
// Nothing is a good answer too. As in the original, two digits of a year mean 1970 to 2069, but the
// dates in a message begin with 1980.
bool readDate(const std::string& typed,std::optional<cis::DosDate>& out) {
    out.reset();
    std::vector<int> parts;
    bool inside=false;
    for (char c:typed) {
        const bool digit=c>='0' && c<='9';
        if (digit && !inside) parts.push_back(0);
        if (digit) parts.back()=std::min(parts.back()*10+c-'0',9999);
        inside=digit;
    }
    if (parts.empty()) return typed.find_first_not_of(' ')==std::string::npos;
    if (parts.size()!=3) return false;
    const auto at=dateOrder();
    SYSTEMTIME t{};
    t.wYear=static_cast<WORD>(parts[at.year]+(parts[at.year]<70?2000:parts[at.year]<100?1900:0));
    t.wMonth=static_cast<WORD>(parts[at.month]);
    t.wDay=static_cast<WORD>(parts[at.day]);
    FILETIME real{};
    if (t.wYear<1980 || t.wYear>2107 || !SystemTimeToFileTime(&t,&real)) return false;
    out=cis::DosDate{t.wYear,static_cast<uint8_t>(t.wMonth),static_cast<uint8_t>(t.wDay)};
    return true;
}

constexpr const char* importance[]={"Low","Normal","High"};
constexpr const char* sensitivity[]={"Normal","Personal","Private","Confidential"};
INT_PTR CALLBACK optionsProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& letter=state<Letter>(h,msg,lp);
    std::optional<cis::DosDate> release, expires;
    if (msg==WM_INITDIALOG) {
        text(h,230,showDate(letter.release));
        text(h,231,showDate(letter.expires));
        for (auto* item:importance) add(h,280,item,true);
        for (auto* item:sensitivity) add(h,244,item,true);
        SendDlgItemMessageA(h,280,CB_SETCURSEL,letter.importance,0);
        SendDlgItemMessageA(h,244,CB_SETCURSEL,letter.sensitivity,0);
        CheckDlgButton(h,241,letter.receipt?BST_CHECKED:BST_UNCHECKED);
        return TRUE;
    }
    const bool dates=readDate(input(GetDlgItem(h,230)),release) & readDate(input(GetDlgItem(h,231)),expires);
    switch (LOWORD(wp)) {
    case 3:
        info(h,"The labels travel with the message and are shown to its readers. The host keeps the message back until "
               "the release date and removes it on the expiration date. The host of this project does not send receipts.");
        break;
    case 230: case 231:
        if (HIWORD(wp)==EN_CHANGE) enable(h,IDOK,dates);
        break;
    case IDOK:
        if (!dates) break;
        letter.release=release;
        letter.expires=expires;
        letter.importance=static_cast<int>(SendDlgItemMessageA(h,280,CB_GETCURSEL,0,0));
        letter.sensitivity=static_cast<int>(SendDlgItemMessageA(h,244,CB_GETCURSEL,0,0));
        letter.receipt=IsDlgButtonChecked(h,241)==BST_CHECKED;
        EndDialog(h,IDOK); break;
    case IDCANCEL: EndDialog(h,IDCANCEL); break;
    default: return FALSE;
    }
    return TRUE;
}

// Everybody who wrote one of the letters in the In-Basket
Names knownAddresses() {
    Names out;
    for (auto& letter:session().incoming)
        if (std::find(out.begin(),out.end(),letter.from)==out.end()) out.push_back(letter.from);
    return out;
}
void showRecipients(HWND h,const Names& rows) {
    SendDlgItemMessageA(h,99,LB_RESETCONTENT,0,0);
    for (auto& row:rows) add(h,99,row);
    select(h,99,int(rows.size())-1);
    text(h,217,"Recipients: "+std::to_string(rows.size()));
    enable(h,202,!rows.empty());
}
INT_PTR CALLBACK addressesProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& rows=state<Names>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        CheckRadioButton(h,212,214,212);
        for (int id:{210,211}) SendDlgItemMessageA(h,id,EM_SETLIMITTEXT,80,0);
        for (const char* type:{"CompuServe","Internet"}) add(h,277,type,true);
        SendDlgItemMessageA(h,277,CB_SETCURSEL,0,0);
        for (auto& address:knownAddresses()) add(h,245,address);
        select(h,245,0);
        showRecipients(h,rows);
        SetFocus(GetDlgItem(h,211));
        return FALSE;
    }
    int cmd=LOWORD(wp);
    if (cmd==245 && HIWORD(wp)==LBN_DBLCLK) cmd=204;
    if (cmd==IDOK) cmd=208;
    switch (cmd) {
    case 3: info(h,"Enter a User ID such as 70000,1234, or copy an address of somebody who wrote to you."); break;
    case 204: case 205: case 208: {
        std::string value;
        if (cmd==204) {
            int i=selected(h,245);
            const auto known=knownAddresses();
            if (i<0 || i>=int(known.size())) return TRUE;
            value=known[i];
        } else {
            value=input(GetDlgItem(h,211));
            auto name=input(GetDlgItem(h,210));
            if (normalize(value).empty()) {
                if (cmd==208 && name.empty()) EndDialog(h,IDOK);
                else SetFocus(GetDlgItem(h,211));
                return TRUE;
            }
            if (SendDlgItemMessageA(h,277,CB_GETCURSEL,0,0)==1) value="INTERNET:"+value;
            if (!name.empty()) value+=" ("+name+")";
        }
        if (IsDlgButtonChecked(h,213)) value="CC: "+value;
        if (IsDlgButtonChecked(h,214)) value="BC: "+value;
        if (std::find(rows.begin(),rows.end(),value)==rows.end()) rows.push_back(value);
        text(h,210,""); text(h,211,"");
        showRecipients(h,rows);
        if (cmd==208) EndDialog(h,IDOK);
        break;
    }
    case 202: {
        int i=selected(h);
        if (i>=0 && i<int(rows.size())) rows.erase(rows.begin()+i);
        showRecipients(h,rows);
        break;
    }
    case IDCANCEL: EndDialog(h,IDCANCEL); break;
    default: return FALSE;
    }
    return TRUE;
}

struct FolderEdit { int index; std::string name; };
INT_PTR CALLBACK nameProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& f=state<FolderEdit>(h,msg,lp);
    int fieldId=f.index<0?10:205;
    if (msg==WM_INITDIALOG) {
        SendDlgItemMessageA(h,fieldId,EM_SETLIMITTEXT,32,0);
        text(h,fieldId,f.name);
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 3: info(h,"Choose a unique name. Folders and messages last until this preview closes."); break;
    case IDOK: {
        auto name=input(GetDlgItem(h,fieldId));
        auto& folders=session().folders;
        bool taken=normalize(name).empty();
        for (int i=0;i<int(folders.size());++i)
            if (i!=f.index && normalize(folders[i].name)==normalize(name)) taken=true;
        if (taken) { info(h,"Enter a new, nonempty folder name."); SetFocus(GetDlgItem(h,fieldId)); break; }
        f.name=name;
        EndDialog(h,IDOK); break;
    }
    case IDCANCEL: EndDialog(h,IDCANCEL); break;
    default: return FALSE;
    }
    return TRUE;
}

// Always re-fetch by index after nested dialogs, which can create a folder.
void openBasket(HWND owner,int folder);
struct CabinetState {
    const Letter* source=nullptr;
    int origin=-1;
    bool allowMove=false;
    int minWidth=0, minHeight=0;
};
void refreshFolders(HWND h,int index) {
    auto& folders=session().folders;
    SendDlgItemMessageA(h,99,LB_RESETCONTENT,0,0);
    for (auto& f:folders) add(h,99,f.name);
    select(h,99,std::min(index,int(folders.size())-1));
    for (int id:{IDOK,202,203}) if (GetDlgItem(h,id)) enable(h,id,!folders.empty());
}
INT_PTR CALLBACK cabinetProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && !GetWindowLongPtrA(h,DWLP_USER)) return FALSE;
    auto& context=state<CabinetState>(h,msg,lp);
    auto& folders=session().folders;
    if (msg==WM_INITDIALOG) {
        RECT r{}; GetWindowRect(h,&r);
        context.minWidth=r.right-r.left;
        context.minHeight=r.bottom-r.top;
        if (context.allowMove) CheckRadioButton(h,210,211,211);
        refreshFolders(h,0);
        return TRUE;
    }
    if (msg==WM_GETMINMAXINFO && !context.source) {
        reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={context.minWidth,context.minHeight};
        return TRUE;
    }
    if (msg==WM_SIZE && !context.source && wp!=SIZE_MINIMIZED) {
        RECT r{6,6,40,14};
        MapDialogRect(h,&r);
        int right=LOWORD(lp)-r.right-r.left;
        MoveWindow(GetDlgItem(h,99),r.left,r.top,std::max(1L,right-2*r.left),
                   std::max(1L,HIWORD(lp)-2*r.top),TRUE);
        for (int id:{IDOK,201,202,203,102,IDCANCEL}) {
            RECT item{}; GetWindowRect(GetDlgItem(h,id),&item);
            MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&item),2);
            MoveWindow(GetDlgItem(h,id),right,item.top,r.right,r.bottom,TRUE);
        }
        return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    int index=selected(h);
    int cmd=LOWORD(wp);
    if (cmd==99 && HIWORD(wp)==LBN_DBLCLK) cmd=IDOK;
    bool valid=index>=0 && index<int(folders.size());
    switch (cmd) {
    case 3: info(h,"Choose a local folder or create one. The cabinet lasts for this session."); return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    case IDOK:
        if (!valid) return TRUE;
        if (!context.source) {
            openBasket(h,index);
            refreshFolders(h,index);
        } else {
            bool move=context.allowMove && IsDlgButtonChecked(h,210);
            if (move && context.origin==index) {
                info(h,"Choose a different folder for Move."); return TRUE;
            }
            folders[index].letters.push_back(*context.source);
            EndDialog(h,move?210:IDOK);
        }
        return TRUE;
    case 201: case 202: {
        if (cmd==202 && !valid) return TRUE;
        FolderEdit edit=cmd==202?FolderEdit{index,folders[index].name}:FolderEdit{-1,{}};
        if (dialog(h,cmd==202?"CHANGEFOLDER":"NEWFOLDER",nameProc,edit)!=IDOK) return TRUE;
        if (cmd==202) folders[index].name=edit.name;
        else { index=int(folders.size()); folders.push_back({edit.name,{}}); }
        break;
    }
    case 203:
        if (!valid) return TRUE;
        if (!folders[index].letters.empty()) { info(h,"Only empty folders can be removed."); return TRUE; }
        if (!confirm(h,"Remove this empty folder from the local cabinet?")) return TRUE;
        if (session().autoFolder==index) session().autoFolder=-1;
        else if (session().autoFolder>index) --session().autoFolder;
        folders.erase(folders.begin()+index); break;
    default: return FALSE;
    }
    refreshFolders(h,index);
    return TRUE;
}


std::string editValue(HWND h,int id) {
    HWND edit=GetDlgItem(h,id);
    std::string value(GetWindowTextLengthA(edit)+1,'\0');
    value.resize(GetWindowTextA(edit,value.data(),int(value.size())));
    return value;
}
std::string editLines(const std::string& body) {
    std::string result;
    for (char ch:body) {
        if (ch=='\n' && (result.empty() || result.back()!='\r')) result+='\r';
        result+=ch;
    }
    return result;
}

INT_PTR CALLBACK preferencesProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& box=state<Mailbox>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        SendDlgItemMessageA(h,208,EM_SETLIMITTEXT,32,0);
        if (!box.folders.empty()) text(h,208,box.folders[std::max(0,box.autoFolder)].name);
        CheckDlgButton(h,207,box.autoFolder>=0?BST_CHECKED:BST_UNCHECKED);
        enable(h,208,box.autoFolder>=0);
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 207: enable(h,208,IsDlgButtonChecked(h,207)==BST_CHECKED); break;
    case IDOK: {
        int target=-1;
        if (IsDlgButtonChecked(h,207)) {
            auto name=normalize(input(GetDlgItem(h,208)));
            for (int i=0;i<int(box.folders.size());++i)
                if (normalize(box.folders[i].name)==name) target=i;
            if (target<0) {
                info(h,"Choose the name of an existing folder. Use Ctrl+F in the main window to create one.");
                SetFocus(GetDlgItem(h,208));
                return TRUE;
            }
        }
        box.autoFolder=target;
        EndDialog(h,IDOK); break;
    }
    case 3:
        info(h,"Auto-file copies a draft to this folder each time you choose Out-Basket. "
               "You can clear Auto-file in Create Mail. The same happens to letters you send at once. "
               "This preference lasts until you close the preview.");
        break;
    case IDCANCEL: EndDialog(h,IDCANCEL); break;
    default: return FALSE;
    }
    return TRUE;
}

constexpr struct { uint8_t type; const char* name; const char* ending; } fileTypes[]={
    {cis::mail::kBinary,"Binary",nullptr},{cis::mail::kTextFile,"Text",".TXT"},{cis::mail::kGif,"GIF",".GIF"},
    {cis::mail::kJpeg,"JPEG",".JPG"},{cis::mail::kPng,"PNG",".PNG"}};
std::string fileSize(const File& f) { return std::to_string(f.bytes->size())+(f.bytes->size()==1?" byte":" bytes"); }

bool pickFile(HWND h,char (&path)[MAX_PATH],bool save) {
    OPENFILENAMEA ask{};
    ask.lStructSize=sizeof ask;
    ask.hwndOwner=h;
    ask.lpstrFilter="All files\0*.*\0";
    ask.lpstrFile=path;
    ask.nMaxFile=MAX_PATH;
    ask.lpstrTitle=save?"Save the file of this message":"Attach a file";
    ask.Flags=OFN_EXPLORER|OFN_HIDEREADONLY|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    return (save?GetSaveFileNameA(&ask):GetOpenFileNameA(&ask))!=FALSE;
}
// The name comes from somebody else. It is a suggestion, and never leads to another directory.
std::string safeName(const std::string& name) {
    std::string out;
    for (char c:name.substr(name.find_last_of("\\/:")+1))
        out+=static_cast<unsigned char>(c)<0x20 || std::string("<>\"|?*").find(c)!=std::string::npos?'_':c;
    out=out.substr(0,100);
    while (!out.empty() && (out.back()=='.' || out.back()==' ')) out.pop_back();
    return out.empty()?"FILE.BIN":out;
}
void saveFile(HWND h,const File& file) {
    char path[MAX_PATH]{};
    std::snprintf(path,sizeof path,"%s",safeName(file.name).c_str());
    if (!pickFile(h,path,true)) return;
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out.write(file.bytes->data(),static_cast<std::streamsize>(file.bytes->size()));
    out.close();
    if (!out) info(h,"The file could not be saved.");
}

// Null, after a message, when that does not work
std::shared_ptr<const std::string> readFile(HWND h,const std::string& path) {
    constexpr auto most=static_cast<std::streamoff>(cis::Store::kMaxItemSize);
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    const std::streamoff size=in?std::streamoff(in.tellg()):-1;
    std::string bytes(size>0 && size<=most?static_cast<size_t>(size):0,'\0');
    in.seekg(0);
    if (size<=most && size>=0 && in.read(bytes.data(),static_cast<std::streamsize>(bytes.size())))
        return std::make_shared<const std::string>(std::move(bytes));
    info(h,size>most?"A message can hold up to 4 MB.":"This file cannot be read.");
    return nullptr;
}

INT_PTR CALLBACK attachProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& file=state<File>(h,msg,lp);
    auto chooseType=[h](uint8_t type) {
        for (int i=0;i<int(std::size(fileTypes));++i)
            if (fileTypes[i].type==type) SendDlgItemMessageA(h,275,CB_SETCURSEL,i,0);
    };
    if (msg==WM_INITDIALOG) {
        for (const auto& t:fileTypes) add(h,275,t.name,true);
        SendDlgItemMessageA(h,219,EM_SETLIMITTEXT,MAX_PATH-1,0);
        SendDlgItemMessageA(h,246,EM_SETLIMITTEXT,200,0);
        text(h,219,file.name);
        text(h,246,file.about);
        chooseType(file.type);
        for (int id:{int(IDOK),202}) enable(h,id,file.bytes!=nullptr);
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 218: {
        char path[MAX_PATH]{};
        if (pickFile(h,path,false)) text(h,219,path);
        break;
    }
    case 219: {
        if (HIWORD(wp)!=EN_CHANGE) break;
        const auto typed=normalize(editValue(h,219));
        enable(h,IDOK,!typed.empty());
        for (const auto& t:fileTypes)
            if (t.ending && typed.size()>4 && typed.compare(typed.size()-4,4,t.ending)==0) chooseType(t.type);
        break;
    }
    case IDOK: {
        const auto path=editValue(h,219);
        if (!file.bytes || path!=file.name) {
            auto bytes=readFile(h,path);
            if (!bytes) { SetFocus(GetDlgItem(h,219)); break; }
            file.bytes=std::move(bytes);
            file.name=safeName(path);
        }
        file.about=editValue(h,246);
        file.type=fileTypes[std::max<LRESULT>(0,SendDlgItemMessageA(h,275,CB_GETCURSEL,0,0))].type;
        EndDialog(h,IDOK);
        break;
    }
    case 202: case IDCANCEL: EndDialog(h,LOWORD(wp)); break;
    default: return FALSE;
    }
    return TRUE;
}

struct Compose {
    Letter letter;
    bool dirty=false, ready=false;
    int bodyId() const { return letter.fixed?88:98; }
};
void showBody(HWND h,const Compose& c) {
    CheckRadioButton(h,270,271,c.letter.fixed?271:270);
    ShowWindow(GetDlgItem(h,c.letter.fixed?98:88),SW_HIDE);
    text(h,c.bodyId(),c.letter.body);
    ShowWindow(GetDlgItem(h,c.bodyId()),SW_SHOWNA);
}
void readEdits(HWND h,Compose& c) {
    c.letter.subject=editValue(h,215);
    c.letter.body=editValue(h,c.bodyId());
}
// The two boxes without a name: something is attached, and some option is set.
void showMarks(HWND h,const Letter& l) {
    const bool options=l.importance!=1 || l.sensitivity || l.receipt || l.release || l.expires;
    CheckDlgButton(h,273,l.files.empty()?BST_UNCHECKED:BST_CHECKED);
    CheckDlgButton(h,410,options?BST_CHECKED:BST_UNCHECKED);
}
void autoFile(HWND h,const Letter& letter) {
    if (session().autoFolder>=0 && IsDlgButtonChecked(h,252))
        session().folders[session().autoFolder].letters.push_back(letter);
}
INT_PTR CALLBACK composeProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND && msg!=WM_CLOSE) return FALSE;
    auto& c=state<Compose>(h,msg,lp);
    auto& letter=c.letter;
    if (msg==WM_INITDIALOG) {
        if (!sendNow) SetWindowTextA(h,"Create Mail - local draft");
        enable(h,sentNow,sendNow!=nullptr);
        enable(h,252,session().autoFolder>=0);
        CheckDlgButton(h,252,session().autoFolder>=0?BST_CHECKED:BST_UNCHECKED);
        addressSummary(h,letter.recipients);
        SendDlgItemMessageA(h,215,EM_SETLIMITTEXT,160,0);
        for (int id:{98,88}) SendDlgItemMessageA(h,id,EM_SETLIMITTEXT,30000,0);
        text(h,215,letter.subject);
        letter.body=editLines(letter.body);
        showBody(h,c);
        showMarks(h,letter);
#if CIS_TARGET_ERA == 1995
        prefs::setFont(GetDlgItem(h,88),prefs::editFixed);
#endif
        c.ready=true;
        SetFocus(GetDlgItem(h,letter.subject.empty()?215:c.bodyId()));
        return FALSE;
    }
    if (!c.ready) return FALSE;
    int cmd=msg==WM_CLOSE?IDCANCEL:LOWORD(wp);
    switch (cmd) {
    case 215: case 88: case 98:
        if (HIWORD(wp)==EN_CHANGE) c.dirty=true;
        break;
    case 270: case 271: {
        if (letter.fixed==(cmd==271)) break;
        DWORD start=0,end=0;
        SendDlgItemMessageA(h,c.bodyId(),EM_GETSEL,reinterpret_cast<WPARAM>(&start),reinterpret_cast<LPARAM>(&end));
        readEdits(h,c);
        letter.fixed=cmd==271;
        c.dirty=true;
        showBody(h,c);
        SendDlgItemMessageA(h,c.bodyId(),EM_SETSEL,start,end);
        SendDlgItemMessageA(h,c.bodyId(),EM_SCROLLCARET,0,0);
        break;
    }
    case 232: {
        Names names=letter.recipients;
        if (dialog(h,"RECIPIENTLIST",addressesProc,names)==IDOK && names!=letter.recipients) {
            letter.recipients=std::move(names);
            addressSummary(h,letter.recipients);
            c.dirty=true;
        }
        break;
    }
    case 216:
        if (dialog(h,"EMAILOPTIONS",optionsProc,letter)==IDOK) c.dirty=true;
        showMarks(h,letter);
        break;
    case 272: { // One file, as in the original
        File file=letter.files.empty()?File{}:letter.files.front();
        const auto result=dialog(h,"ATTACHFILEMSG",attachProc,file);
        if (result==IDCANCEL) break;
        letter.files.clear();
        if (result==IDOK) letter.files.push_back(std::move(file));
        c.dirty=true;
        showMarks(h,letter);
        break;
    }
    case 218: {
        readEdits(h,c);
        CabinetState filing{&letter};
        dialog(h,"FCSELECT",cabinetProc,filing);
        break;
    }
    case IDOK:
        readEdits(h,c);
        autoFile(h,letter);
        EndDialog(h,IDOK); break;
    case sentNow:
        readEdits(h,c);
        if (letter.recipients.empty()) {
            info(h,"Choose somebody under Address first.");
            SetFocus(GetDlgItem(h,232));
        } else if (sendNow && sendNow(h,letter)) { // Otherwise the window stays, so nothing is lost.
            autoFile(h,letter);
            EndDialog(h,sentNow);
        }
        break;
    case IDCANCEL:
        if (!c.dirty || confirm(h,"Discard the changes to this local draft?")) EndDialog(h,IDCANCEL);
        break;
    default: return FALSE;
    }
    return TRUE;
}
void compose(HWND owner,Letter letter,int draftIndex=-1) {
    Compose edit{std::move(letter)};
    edit.letter.from="Local user";
    const auto result=dialog(owner,"CREATEMAIL",composeProc,edit);
    auto& drafts=session().drafts;
    if (result==sentNow && draftIndex>=0) drafts.erase(drafts.begin()+draftIndex);
    if (result!=IDOK) return;
    if (draftIndex<0) drafts.push_back(std::move(edit.letter));
    else drafts[draftIndex]=std::move(edit.letter);
}

struct Read { Letter letter; int folder; };
INT_PTR CALLBACK readProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& view=state<Read>(h,msg,lp);
    const auto& letter=view.letter;
    if (msg==WM_INITDIALOG) {
        SetWindowTextA(h,("Read Mail - "+letter.subject).c_str());
        addressSummary(h,letter.recipients);
        text(h,210,letter.from);
        text(h,226,letter.date);
        if (letter.fixed) {
            ShowWindow(GetDlgItem(h,87),SW_HIDE);
            ShowWindow(GetDlgItem(h,97),SW_SHOWNA);
        }
        std::string body=letter.body;
        for (const auto& f:letter.files) {
            body+="\n\n[File: "+f.name+", "+fileSize(f)+". More... saves it.]";
            if (!f.about.empty()) body+="\n"+f.about;
        }
        text(h,letter.fixed?97:87,editLines(body));
#if CIS_TARGET_ERA == 1995
        if (letter.fixed) prefs::setFont(GetDlgItem(h,97),prefs::editFixed);
#endif
        text(h,280,importance[letter.importance]);
        text(h,244,sensitivity[letter.sensitivity]);
        CheckDlgButton(h,241,letter.receipt?BST_CHECKED:BST_UNCHECKED);
        text(h,231,showDate(letter.expires));
        if (!letter.expires) ShowWindow(GetDlgItem(h,101),SW_HIDE);
        if (view.folder>=0) text(h,IDOK,"F&older");
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 232: case 272: {
        std::string details="Subject: "+letter.subject+"\nFrom: "+letter.from;
        for (auto& recipient:letter.recipients) details+="\n"+recipient;
        info(h,details);
        if (LOWORD(wp)==272) for (const auto& f:letter.files)
            if (confirm(h,("Save the file "+f.name+" ("+fileSize(f)+") on this computer?").c_str())) saveFile(h,f);
        break;
    }
    case 233: info(h,letter.from); break;
    case 218: {
        CabinetState filing{&letter,view.folder,true};
        if (dialog(h,"FCSTORE",cabinetProc,filing)==210) EndDialog(h,210);
        break;
    }
    case 228: case 229: {
        Letter draft;
        bool reply=LOWORD(wp)==228;
        draft.subject=(reply?"Re: ":"Fw: ")+letter.subject;
        if (reply) {
            draft.recipients.push_back(letter.from);
            draft.importance=letter.importance;
            draft.sensitivity=letter.sensitivity;
            draft.reply=letter.id;
        } else {
            draft.body="From: "+letter.from+"\r\n\r\n"+letter.body;
            draft.files=letter.files;
            draft.files.resize(std::min<size_t>(draft.files.size(),1));
        }
        compose(h,std::move(draft));
        break;
    }
    case 202:
        if (confirm(h,"Delete this message from the local list?")) EndDialog(h,202);
        break;
    case IDOK: case IDCANCEL: EndDialog(h,LOWORD(wp)); break;
    default: return FALSE;
    }
    return TRUE;
}
constexpr int incoming=-1, outgoing=-2;
Letters& entries(int folder) {
    if (folder==incoming) return session().incoming;
    if (folder==outgoing) return session().drafts;
    return session().folders[folder].letters;
}
void refreshBasket(HWND h,int folder,int index) {
    const auto& data=entries(folder);
    SendDlgItemMessageA(h,99,LB_RESETCONTENT,0,0);
    for (const auto& letter:data) {
        std::string party=letter.from;
        if (folder==outgoing) party=letter.recipients.empty()?"(unaddressed)":letter.recipients.front();
        auto subject=letter.subject.empty()?"(No subject)":letter.subject;
        add(h,99,party.substr(0,24)+"\t"+subject);
    }
    select(h,99,std::min(index,int(data.size())-1));
    for (int id:{IDOK,203}) enable(h,id,!data.empty());
    if (folder==outgoing) for (int id:{208,209}) enable(h,id,sendNow && !data.empty());
}
INT_PTR CALLBACK basketProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    int folder=state<int>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        int stop=109;
#if CIS_TARGET_ERA == 1995
        prefs::setFont(GetDlgItem(h,99),prefs::listFixed);
#endif
        SendDlgItemMessageA(h,99,LB_SETTABSTOPS,1,reinterpret_cast<LPARAM>(&stop));
        if (folder>=0) SetWindowTextA(h,("Filing Cabinet - "+session().folders[folder].name).c_str());
        if (folder==outgoing && !sendNow) SetWindowTextA(h,"Out-Basket - local drafts");
        refreshBasket(h,folder,0);
        return TRUE;
    }
    int cmd=LOWORD(wp);
    if (cmd==99 && HIWORD(wp)==LBN_DBLCLK) cmd=IDOK;
    if (cmd==IDCANCEL) { EndDialog(h,IDCANCEL); return TRUE; }
    const bool sending=folder==outgoing && sendNow && (cmd==208 || cmd==209);
    if (cmd!=IDOK && cmd!=203 && !sending) return FALSE;
    int index=selected(h);
    if (index<0 || index>=int(entries(folder).size())) return TRUE;
    if (sending) {
        auto& drafts=session().drafts;
        if (cmd==208) sendAll(h,drafts);
        else if (sendNow(h,drafts[index])) drafts.erase(drafts.begin()+index);
        refreshBasket(h,folder,index);
        return TRUE;
    }
    bool remove=false;
    if (cmd==203) remove=confirm(h,"Delete this item from the local list?");
    else if (folder==outgoing) compose(h,entries(folder)[index],index);
#if CIS_TARGET_ERA == 1995
    else if (entries(folder)[index].story) remove=news::filed(h,folder,index);
#endif
    else {
        Read view{entries(folder)[index],folder};
        auto result=dialog(h,"READMAIL",readProc,view);
        remove=result==202 || result==210;
    }
    auto& data=entries(folder);
    if (remove) data.erase(data.begin()+index);
    refreshBasket(h,folder,index);
    return TRUE;
}
void openBasket(HWND owner,int folder) {
    dialog(owner,folder==outgoing?"OUTBASKET":"INBASKET",basketProc,folder);
}
void open(int id) {
    HWND owner=g_app.hwndMain;
    if (id==preferences) dialog(owner,"MAILPREFS",preferencesProc,session());
    else if (id==Write) compose(owner,{});
    else if (id==Cabinet) {
        CabinetState cabinet;
        dialog(owner,"FILECABINET",cabinetProc,cabinet);
    } else openBasket(owner,id==Inbox?incoming:outgoing);
}
} // namespace mail
