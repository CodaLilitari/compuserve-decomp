// Terminal Emulation uses only local service fixtures. No modem, host commands,
// file capture or real account. The text fields belong to this MDI child only.
namespace prefs {
constexpr UINT refreshMenu=WM_APP+90;
constexpr int output=460, commandLine=461, mode=462, capture=463;
HWND terminalWindow=nullptr;
struct Screen {
    bool buffer=false;
    int page=MainMenu;
    std::vector<int> links;
} screen;
bool viewing(HWND panel) { return panel && panel==terminalWindow; }

void arrange(HWND panel) {
    RECT area{}; GetClientRect(panel,&area);
    int w=area.right,h=area.bottom;
    for (int id:{output,capture}) MoveWindow(GetDlgItem(panel,id),0,0,w,h-(screen.buffer?45:69),TRUE);
    MoveWindow(GetDlgItem(panel,commandLine),0,h-68,w,23,TRUE);
    for (int i=0;i<10;++i)
        MoveWindow(GetDlgItem(panel,firstKey+i),w*i/10,h-44,w*(i+1)/10-w*i/10,24,TRUE);
    MoveWindow(GetDlgItem(panel,mode),0,h-19,w,19,TRUE);
}
void showBuffer(bool on) {
    auto h=terminalWindow;
    if (!h) return;
    screen.buffer=on;
    ShowWindow(GetDlgItem(h,output),on?SW_HIDE:SW_SHOWNA);
    ShowWindow(GetDlgItem(h,capture),on?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(h,commandLine),on?SW_HIDE:SW_SHOWNA);
    for (int i=0;i<10;++i) EnableWindow(GetDlgItem(h,firstKey+i),!on && !keys.definition[i].empty());
    mail::text(h,mode,on?"View Mode: Capture Buffer":"View Mode: Terminal");
    arrange(h);
    SetFocus(GetDlgItem(h,on?capture:commandLine));
    PostMessageA(g_app.hwndMain,refreshMenu,0,0);
}
void trimLines(HWND editBox,int limit) {
    int count=static_cast<int>(SendMessageA(editBox,EM_GETLINECOUNT,0,0));
    if (count<=limit) return;
    auto cutoff=SendMessageA(editBox,EM_LINEINDEX,count-limit,0);
    if (cutoff<=0) return;
    SendMessageA(editBox,EM_SETSEL,0,cutoff);
    SendMessageA(editBox,EM_REPLACESEL,FALSE,reinterpret_cast<LPARAM>(""));
}
void updateTerminal() {
    HWND h=terminalWindow;
    if (!h) return;
    for (int id:{output,capture,commandLine}) setFont(GetDlgItem(h,id),console,g_app.hFontMonoS);
    trimLines(GetDlgItem(h,capture),current.lines);
    for (int i=0;i<10;++i) {
        auto title=keys.label[i];
        if (title.empty()) title="Alt+"+std::to_string((i+1)%10);
        mail::text(h,firstKey+i,title);
        EnableWindow(GetDlgItem(h,firstKey+i),!screen.buffer && !keys.definition[i].empty());
    }
}
void append(const std::string& line) {
    std::string value=line;
    if (current.has(strip)) for (char& c:value) c=static_cast<char>(c&0x7f);
    for (int id:{output,capture}) {
        HWND box=GetDlgItem(terminalWindow,id);
        int length=GetWindowTextLengthA(box);
        auto suffix=(length?"\r\n":"")+mail::editLines(value);
        SendMessageA(box,EM_SETSEL,length,length);
        SendMessageA(box,EM_REPLACESEL,FALSE,reinterpret_cast<LPARAM>(suffix.c_str()));
        trimLines(box,id==output?100:current.lines);
        SendMessageA(box,EM_SETSEL,-1,-1);
        SendMessageA(box,EM_SCROLLCARET,0,0);
    }
}
void page(int dest) {
    screen.page=dest;
    screen.links.clear();
    append(dest==MainMenu?"CompuServe                         TOP":label(dest));
    for (auto& row:contents(dest)) {
        if (row.link) {
            screen.links.push_back(row.link);
            append(" "+std::to_string(screen.links.size())+"  "+row.name);
        } else {
            append(" "+row.name);
            if (!row.body.empty()) append(row.body);
        }
    }
    append("!");
}
void submit() {
    if (!terminalWindow || screen.buffer) return;
    auto query=input(GetDlgItem(terminalWindow,commandLine));
    mail::text(terminalWindow,commandLine,"");
    append(query);
    auto key=normalize(query);
    if (key=="GO HMI" || key=="HMI" || key=="BYE" || key=="OFF") {
        closePanel(terminalWindow);
        if (key=="HMI" || key=="GO HMI") navigate(Home);
        return;
    }
    int dest=resolve(key);
    if (key=="ASCII" || key=="GO ASCII" || dest==Home) dest=MainMenu;
    if (!key.empty() && key.size()<=3 && key.find_first_not_of("0123456789")==std::string::npos) {
        size_t number=0;
        for (char c:key) number=number*10+size_t(c-'0');
        if (number && number<=screen.links.size()) dest=screen.links[number-1];
    }
    if (!dest || dest==Quit) append("? Type TOP, GO WEATHER, a menu number or GO HMI.");
    else page(dest);
}
void typeKey(int index) {
    if (!terminalWindow || screen.buffer) return;
    HWND line=GetDlgItem(terminalWindow,commandLine);
    std::string text=keys.definition[index];
    bool enter=text.size()>=2 && text.compare(text.size()-2,2,"^M")==0;
    if (enter) text.resize(text.size()-2);
    SendMessageA(line,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(text.c_str()));
    SetFocus(line);
    if (enter) submit();
}
void start(HWND h) {
    terminalWindow=h;
    screen=Screen{};
    for (int id:{output,capture}) {
        HWND editBox=control(h,id,"EDIT","",WS_TABSTOP|WS_VSCROLL|WS_HSCROLL|ES_MULTILINE|
            ES_AUTOVSCROLL|ES_AUTOHSCROLL|(id==output?ES_READONLY:ES_WANTRETURN),0,0,1,1,WS_EX_CLIENTEDGE);
        SendMessageA(editBox,EM_SETLIMITTEXT,1024*1024,0);
    }
    HWND line=control(h,commandLine,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL,0,0,1,1,WS_EX_CLIENTEDGE);
    SendMessageA(line,EM_SETLIMITTEXT,200,0);
    for (int i=0;i<10;++i) button(h,firstKey+i,"",0,0,1,1,false);
    control(h,mode,"STATIC","",SS_NOTIFY|SS_CENTERIMAGE|SS_SUNKEN,0,0,1,1);
    showBuffer(false);
    updateTerminal();
    page(MainMenu);
}
bool handleKey(MSG& m,HWND active) {
    if (!viewing(active)) return false;
    int key=static_cast<int>(m.wParam);
    if (m.message==WM_SYSKEYDOWN && (m.lParam&(1L<<29)) && key>='0' && key<='9') {
        if (!(m.lParam&(1L<<30))) typeKey((key-'0'+9)%10);
        return true;
    }
    if (m.message!=WM_KEYDOWN) return false;
    if (key==VK_RETURN && GetFocus()==GetDlgItem(active,commandLine)) {
        submit();
        return true;
    }
    if (GetKeyState(VK_CONTROL)<0 && key=='L') { closePanel(active); return true; }
    return false;
}
} // namespace prefs
