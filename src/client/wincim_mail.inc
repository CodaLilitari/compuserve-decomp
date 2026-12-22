// WinCIM 2.0.1 mail. Baskets and folders live in this process only and are not
// written to disk. Sending goes through sendNow, which wincim_session.inc sets.
namespace mail {
constexpr int preferences=413, sentNow=225;
using Names=std::vector<std::string>;
struct Letter {
    std::string subject, body, from, date;
    Names recipients;
    int importance=1, sensitivity=0;
    bool receipt=false, fixed=false, story=false;
    bool sample=false;   // Built in, not anybody's mail
    uint16_t number=0;   // At the host
};
using Letters=std::vector<Letter>;
// True when the host has taken the letter. Null in the offline preview and in tests.
bool (*sendNow)(HWND owner,const Letter& letter)=nullptr;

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

constexpr const char* importance[]={"Low","Normal","High"};
constexpr const char* sensitivity[]={"Normal","Personal","Private","Confidential"};
INT_PTR CALLBACK optionsProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& letter=state<Letter>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        for (auto* item:importance) add(h,280,item,true);
        for (auto* item:sensitivity) add(h,244,item,true);
        SendDlgItemMessageA(h,280,CB_SETCURSEL,letter.importance,0);
        SendDlgItemMessageA(h,244,CB_SETCURSEL,letter.sensitivity,0);
        CheckDlgButton(h,241,letter.receipt?BST_CHECKED:BST_UNCHECKED);
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 3: info(h,"These labels travel with the message and are shown to its readers. The host of this project does not send receipts."); break;
    case IDOK:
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
        break;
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
        text(h,letter.fixed?97:87,editLines(letter.body));
#if CIS_TARGET_ERA == 1995
        if (letter.fixed) prefs::setFont(GetDlgItem(h,97),prefs::editFixed);
#endif
        text(h,280,importance[letter.importance]);
        text(h,244,sensitivity[letter.sensitivity]);
        CheckDlgButton(h,241,letter.receipt?BST_CHECKED:BST_UNCHECKED);
        if (view.folder>=0) text(h,IDOK,"F&older");
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 232: case 272: {
        std::string details="Subject: "+letter.subject+"\nFrom: "+letter.from;
        for (auto& recipient:letter.recipients) details+="\n"+recipient;
        info(h,details);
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
        if (reply) draft.recipients.push_back(letter.from);
        else draft.body="From: "+letter.from+"\r\n\r\n"+letter.body;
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
        if (cmd==209) { if (sendNow(h,drafts[index])) drafts.erase(drafts.begin()+index); }
        else while (!drafts.empty() && sendNow(h,drafts.front())) drafts.erase(drafts.begin());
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
