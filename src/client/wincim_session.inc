// Signing on to a host, and mail over that connection. The windows are WINCIM.EXE's COMMBOX,
// WINSOCKDLG, PASSWORDBOX, CONNECTBOX, GETMAIL, MAILTRANSMIT and SENDRCVALL.
namespace live {
constexpr UINT_PTR watchTimer=4201;

struct Profile {
    std::string name, user, host, address, seconds="20";
    std::string password; // In memory only, until the program ends

    std::string target() const { return address.empty()?host:address; }
    bool complete() const { return !user.empty() && !target().empty(); }
    template<class F> void each(F f) {
        f("Session Name",name); f("User ID",user); f("Host Name",host);
        f("Host Address",address); f("Connect Timeout",seconds);
    }
    void load() {
        each([](const char* key,std::string& value) {
            char data[256]{};
            DWORD size=sizeof data;
            if (RegGetValueA(HKEY_CURRENT_USER,prefs::path,key,RRF_RT_REG_SZ,nullptr,data,&size)==ERROR_SUCCESS) value=data;
        });
    }
    void save() {
        each([](const char* key,std::string& value) {
            RegSetKeyValueA(HKEY_CURRENT_USER,prefs::path,key,REG_SZ,value.c_str(),static_cast<DWORD>(value.size()+1));
        });
    }
} profile;

std::unique_ptr<cis::CisClient> client;
std::string account;       // User ID and host of the last connection
std::string pendingNotice; // Told as soon as no dialog is open
bool busy=false;           // A worker thread is using the client.

void note(HWND h,const std::string& s,UINT icon=MB_ICONINFORMATION) {
    MessageBoxA(h,s.c_str(),"Connection",MB_OK|icon);
}
void pane(int index,const std::string& s) {
    SendMessageA(g_app.hwndStatus,SB_SETTEXTA,index,reinterpret_cast<LPARAM>(s.c_str()));
}
void markMenu() {
    HMENU menu=GetMenu(g_app.hwndMain);
    EnableMenuItem(menu,connectCommand,MF_BYCOMMAND|(client?MF_GRAYED:MF_ENABLED));
    EnableMenuItem(menu,disconnectCommand,MF_BYCOMMAND|(client?MF_ENABLED:MF_GRAYED));
}

// "name", "name:port" or "[address]:port"
bool parseHost(const std::string& text,std::string& host,uint16_t& port) {
    host=text;
    port=cis::kDefaultWinCimPort;
    size_t colon=text.rfind(':');
    const size_t bracket=text.rfind(']');
    if (text[0]=='[' && bracket!=std::string::npos) {
        host=text.substr(1,bracket-1);
        colon=text.find(':',bracket);
        if (colon==std::string::npos) return bracket+1==text.size();
    } else if (colon==std::string::npos || text.find(':')!=colon) return true; // No port, or an IPv6 address
    else host=text.substr(0,colon);
    const auto digits=text.substr(colon+1);
    if (host.empty() || digits.empty() || digits.size()>5 || digits.find_first_not_of("0123456789")!=std::string::npos) return false;
    const int value=std::atoi(digits.c_str());
    port=static_cast<uint16_t>(value);
    return value>0 && value<=65535;
}

INT_PTR CALLBACK winsockProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& copy=mail::state<Profile>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        for (int id:{410,411}) SendDlgItemMessageA(h,id,EM_SETLIMITTEXT,200,0);
        SendDlgItemMessageA(h,412,EM_SETLIMITTEXT,3,0);
        mail::text(h,410,copy.host);
        mail::text(h,411,copy.address);
        mail::text(h,412,copy.seconds);
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 3:
        note(h,"Host Name is the computer that runs cis_server or another compatible host, for example "
               "\"mycomputer\" or \"mycomputer:4144\". CompuServe's own hosts no longer exist.");
        return TRUE;
    case IDOK: {
        auto trimmed=[h](int id) {
            auto s=mail::editValue(h,id);
            const auto first=s.find_first_not_of(' ');
            return first==std::string::npos?std::string():s.substr(first,s.find_last_not_of(' ')+1-first);
        };
        const auto host=trimmed(410), address=trimmed(411);
        std::string name;
        uint16_t port=0;
        for (int id:{410,411}) {
            const auto& s=id==410?host:address;
            if (!s.empty() && (s.find(' ')!=std::string::npos || !parseHost(s,name,port))) {
                note(h,"Enter a name or an address, with a port behind a colon if it is not 4144.",MB_ICONWARNING);
                SetFocus(GetDlgItem(h,id));
                return TRUE;
            }
        }
        const UINT seconds=GetDlgItemInt(h,412,nullptr,FALSE);
        if (seconds<1 || seconds>120) {
            note(h,"The timeout must be from 1 to 120 seconds.",MB_ICONWARNING);
            SetFocus(GetDlgItem(h,412));
            return TRUE;
        }
        copy.host=host;
        copy.address=address;
        copy.seconds=std::to_string(seconds);
        EndDialog(h,IDOK);
        return TRUE;
    }
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    }
    return FALSE;
}

INT_PTR CALLBACK settingsProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& copy=mail::state<Profile>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        constexpr struct { int id; const char* value; } fixed[]={
            {214,"CIS Connection"},{213,"[None]"},{207,"WinSock"},{208,"Internet"}};
        for (auto item:fixed) {
            mail::add(h,item.id,item.value,true);
            SendDlgItemMessageA(h,item.id,CB_SETCURSEL,0,0);
        }
        CheckDlgButton(h,413,BST_CHECKED);
        for (int id:{216,201,202}) SendDlgItemMessageA(h,id,EM_SETLIMITTEXT,id==201?11:60,0);
        mail::text(h,216,copy.name);
        mail::text(h,201,copy.user);
        mail::text(h,202,copy.password);
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 3:
        note(h,"Enter the User ID and the password that the operator of the host gave you, and the host under "
               "Configure. The password stays in memory until you close WinCIM. It is never saved.\r\n\r\n"
               "As in 1995, passwords and mail travel unencrypted. Use a password that you use nowhere else.");
        return TRUE;
    case 414:
        mail::dialog(h,"WINSOCKDLG",winsockProc,copy);
        return TRUE;
    case IDOK: {
        std::string user=mail::editValue(h,201);
        if (!normalize(user).empty() && !cis::normalize_member_id(user,user)) {
            note(h,"A User ID looks like 70000,1234 and has only the digits 0 to 7.",MB_ICONWARNING);
            SetFocus(GetDlgItem(h,201));
            return TRUE;
        }
        copy.user=normalize(user);
        copy.name=mail::editValue(h,216);
        copy.password=mail::editValue(h,202);
        EndDialog(h,IDOK);
        return TRUE;
    }
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    }
    return FALSE;
}
bool editSettings(HWND owner) {
    Profile copy=profile;
    if (mail::dialog(owner,"COMMBOX",settingsProc,copy)!=IDOK) return false;
    profile=copy;
    profile.save();
    return true;
}

INT_PTR CALLBACK passwordProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& password=mail::state<std::string>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        SendDlgItemMessageA(h,101,EM_SETLIMITTEXT,60,0);
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 3: note(h,"This is the password for the User ID in Session Settings. It is not saved."); return TRUE;
    case IDOK:
        password=mail::editValue(h,101);
        if (password.empty()) SetFocus(GetDlgItem(h,101));
        else EndDialog(h,IDOK);
        return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    }
    return FALSE;
}

// Something that takes a while: it runs in a thread of its own behind a small window.
struct Work {
    std::vector<int> fields;               // where the lines go
    std::function<void(Work&)> job;
    std::function<void()> cancel;
    std::vector<std::string> lines;
    std::mutex lock;
    std::thread thread;
    std::atomic<bool> done{false};
    bool cancelled=false;

    void say(std::vector<std::string> text) {
        std::lock_guard<std::mutex> guard(lock);
        lines=std::move(text);
    }
};
INT_PTR CALLBACK workProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND && msg!=WM_TIMER) return FALSE;
    auto& work=mail::state<Work>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        work.thread=std::thread([&work] { work.job(work); work.done=true; });
        SetTimer(h,1,40,nullptr);
        PostMessageA(h,WM_TIMER,1,0);
        return TRUE;
    }
    if (msg==WM_COMMAND) {
        if (LOWORD(wp)!=IDCANCEL || work.cancelled) return FALSE;
        work.cancelled=true;
        mail::enable(h,IDCANCEL,false);
        work.cancel();
        return TRUE;
    }
    std::vector<std::string> lines;
    {
        std::lock_guard<std::mutex> guard(work.lock);
        lines=work.lines;
    }
    for (size_t i=0;i<work.fields.size();++i) {
        const auto line=i<lines.size()?lines[i]:std::string();
        if (mail::editValue(h,work.fields[i])!=line) mail::text(h,work.fields[i],line);
    }
    if (work.done) {
        KillTimer(h,1);
        EndDialog(h,IDOK);
    }
    return TRUE;
}
void perform(HWND owner,const char* window,Work& work) {
    busy=true;
    mail::dialog(owner,window,workProc,work);
    if (work.thread.joinable()) work.thread.join();
    busy=false;
}

void showState() {
    pane(1,client?"Connected":"Offline");
    pane(2,client?profile.user:"");
    if (client) {
        SYSTEMTIME t{};
        GetLocalTime(&t);
        char since[80];
        std::snprintf(since,sizeof since,"\r\nSince: %04u-%02u-%02u %02u:%02u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute);
        connectionText="Connected to "+profile.target()+"\r\n\r\nUser ID: "+profile.user+since;
    } else connectionText="Not connected.";
    markMenu();
}
void disconnect() {
    if (!client || busy) return;
    HCURSOR before=SetCursor(LoadCursor(nullptr,IDC_WAIT));
    client->disconnect();
    client.reset();
    SetCursor(before);
    showState();
    status("Disconnected.");
}
// After something went wrong: tells why, and notices when the connection is gone.
void failed(HWND owner,const std::string& why) {
    const bool lost=client && !client->connected();
    if (lost) {
        client.reset();
        showState();
    }
    note(owner,(why.empty()?"That did not work.":why)+(lost?"\r\n\r\nYou are no longer connected.":""),MB_ICONWARNING);
}

bool connect(HWND owner) {
    if (client) return true;
    if (!profile.complete()) {
        note(owner,"Enter your User ID first, and the host under Configure.");
        if (!editSettings(owner) || !profile.complete()) return false;
    }
    if (profile.password.empty() &&
        mail::dialog(owner,"PASSWORDBOX",passwordProc,profile.password)!=IDOK) return false;

    std::string host;
    uint16_t port=0;
    parseHost(profile.target(),host,port);
    auto fresh=std::make_unique<cis::CisClient>();
    fresh->set_connect_time(std::atoi(profile.seconds.c_str())*1000);
    bool good=false;
    Work work;
    work.fields={102};
    work.lines={"Connecting to "+profile.target()};
    work.job=[&](Work&) {
        good=fresh->connect_and_login(host,port,profile.user,profile.password,cis::kEscIdWinCim201);
    };
    work.cancel=[&] { fresh->cancel(); };
    perform(owner,"CONNECTBOX",work);
    if (!good) {
        if (fresh->refused()) profile.password.clear(); // So the next attempt asks for it
        if (!work.cancelled) failed(owner,fresh->last_error());
        return false;
    }
    client=std::move(fresh);
    auto& box=mail::session();
    // From here on the In-Basket is the member's own, without the samples of the preview.
    auto sample=[](const mail::Letter& l) { return l.sample; };
    box.incoming.erase(std::remove_if(box.incoming.begin(),box.incoming.end(),sample),box.incoming.end());
    for (auto& f:box.folders) f.letters.erase(std::remove_if(f.letters.begin(),f.letters.end(),sample),f.letters.end());
    const auto now=profile.user+" "+profile.target();
    if (now!=account) for (auto& l:box.incoming) l.number=0; // Numbers of another mailbox mean nothing here.
    account=now;
    SetTimer(g_app.hwndMain,watchTimer,500,nullptr);
    showState();
    status("Connected.");
    return true;
}

// Every half second: what does the host have to say?
void watch() {
    if (client && !busy) {
        const bool open=client->idle(0);
        for (const auto& n:client->take_notices()) pendingNotice+=(pendingNotice.empty()?"":"\r\n")+n;
        if (!open) {
            if (pendingNotice.empty()) pendingNotice=client->last_error();
            pendingNotice+="\r\n\r\nYou are no longer connected.";
            client.reset();
            showState();
        }
    }
    if (pendingNotice.empty() || !IsWindowEnabled(g_app.hwndMain)) return;
    const auto text=std::move(pendingNotice);
    pendingNotice.clear();
    MessageBoxA(g_app.hwndMain,text.c_str(),"Alert",MB_OK|MB_ICONINFORMATION);
}

// ---- Letters on their way between the baskets and the host ----
cis::MailItem outgoing(const mail::Letter& letter) {
    cis::MailItem item;
    item.sender={profile.user,profile.name};
    item.subject=letter.subject;
    item.attributes.importance=static_cast<uint8_t>(letter.importance);
    item.attributes.sensitivity=static_cast<uint8_t>(letter.sensitivity);
    item.attributes.receipt=letter.receipt;
    for (std::string to:letter.recipients) {
        cis::mail::Recipient r;
        if (to.compare(0,4,"CC: ")==0) r.type=1;
        if (to.compare(0,4,"BC: ")==0) r.type=2;
        if (r.type) to.erase(0,4);
        const size_t name=to.find(" (");
        if (name!=std::string::npos && to.back()==')') {
            r.party.name=to.substr(name+2,to.size()-name-3);
            to.erase(name);
        }
        r.party.address=to;
        item.recipients.push_back(std::move(r));
    }
    std::string body;
    for (char c:letter.body) if (c!='\r') body+=c;
    item.parts={{static_cast<uint8_t>(letter.fixed?4:0),"","",body}};
    return item;
}
mail::Letter incoming(const cis::MailItem& item) {
    mail::Letter letter;
    auto shown=[](const std::string& name,const std::string& address) { return address+(name.empty()?"":" ("+name+")"); };
    letter.subject=item.subject;
    letter.from=shown(item.sender.name,item.sender.id);
    letter.date=mail::dateText(item.sent);
    for (const auto& r:item.recipients) letter.recipients.push_back((r.type?"CC: ":"")+shown(r.party.name,r.party.address));
    letter.importance=std::min<int>(item.attributes.importance,2);
    letter.sensitivity=std::min<int>(item.attributes.sensitivity,3);
    letter.receipt=item.attributes.receipt;
    letter.fixed=!item.parts.empty() && item.parts[0].type==4;
    letter.number=item.number;
    std::string attached;
    for (const auto& part:item.parts) {
        if (cis::mail::is_text(part.type)) letter.body+=part.bytes;
        else attached+="\n[Attached: "+part.name+", "+std::to_string(part.bytes.size())+" bytes. It stays at the host.]";
    }
    letter.body+=attached;
    return letter;
}

bool send(HWND owner,const mail::Letter& letter) {
    if (!connect(owner)) return false;
    const auto item=outgoing(letter);
    std::vector<cis::mail::SendReply::Problem> problems;
    bool good=false;
    Work work;
    work.fields={234,215,210};
    work.lines={"Sending message",letter.subject,letter.recipients.empty()?"":letter.recipients.front()};
    work.job=[&](Work&) { good=client->mail_send(item,problems); };
    work.cancel=[] { client->cancel(); };
    perform(owner,"MAILTRANSMIT",work);
    std::string unknown;
    for (const auto& p:problems)
        if (p.recipient<letter.recipients.size()) unknown+="\r\n"+letter.recipients[p.recipient];
    if (!good) {
        failed(owner,client->last_error()+(unknown.empty()?"":"\r\n"+unknown));
        return false;
    }
    if (!unknown.empty()) note(owner,"The message was sent, but these recipients are not known at the host:\r\n"+unknown,MB_ICONWARNING);
    status("Message sent.");
    return true;
}

struct Waiting { cis::mail::Summary info; bool erase=false; };
using Queue=std::vector<Waiting>;

bool listMail(HWND owner,Queue& rows) {
    if (!connect(owner)) return false;
    std::vector<cis::mail::Summary> list;
    bool good=false;
    Work work;
    work.fields={234,215,210};
    work.lines={"Looking for new mail"};
    work.job=[&](Work&) { good=client->mail_list(list); };
    work.cancel=[] { client->cancel(); };
    perform(owner,"MAILTRANSMIT",work);
    if (!good) { failed(owner,client->last_error()); return false; }
    rows.clear();
    for (auto& m:list) rows.push_back({std::move(m)});
    return true;
}
mail::Letter* local(uint16_t number) {
    for (auto& l:mail::session().incoming) if (l.number==number) return &l;
    return nullptr;
}
// Copies messages into the In-Basket. They stay at the host as well.
bool fetch(HWND owner,const std::vector<cis::mail::Summary>& wanted) {
    std::vector<mail::Letter> letters;
    bool good=true;
    Work work;
    work.fields={234,215,210};
    work.job=[&](Work& w) {
        for (size_t i=0;i<wanted.size() && good;++i) {
            w.say({"Retrieving message "+std::to_string(i+1)+" of "+std::to_string(wanted.size()),
                   wanted[i].subject,wanted[i].sender.name});
            cis::MailItem item;
            good=client->mail_read(wanted[i].number,item);
            if (good) letters.push_back(incoming(item));
        }
    };
    work.cancel=[] { client->cancel(); };
    perform(owner,"MAILTRANSMIT",work);
    for (auto& l:letters) mail::session().incoming.push_back(std::move(l));
    if (!good) failed(owner,client->last_error());
    return good;
}
bool fetchNew(HWND owner,const Queue& rows,size_t& count) {
    std::vector<cis::mail::Summary> wanted;
    for (const auto& r:rows) if (!r.erase && !local(r.info.number)) wanted.push_back(r.info);
    count=wanted.size();
    return wanted.empty() || fetch(owner,wanted);
}

void refreshQueue(HWND h,const Queue& rows,int index) {
    SendDlgItemMessageA(h,99,LB_RESETCONTENT,0,0);
    for (const auto& r:rows) {
        auto subject=r.info.subject.empty()?"(No subject)":r.info.subject;
        for (char& c:subject) if (c=='\t') c=' ';
        mail::add(h,99,(r.erase?"(Deleted) ":"")+subject.substr(0,r.erase?30:40)+"\t"+
            (r.info.sender.name.empty()?r.info.sender.address:r.info.sender.name).substr(0,24)+"\t"+std::to_string(r.info.size));
    }
    index=std::min(index,int(rows.size())-1);
    mail::select(h,99,index);
    mail::text(h,261,index<0?"There is no mail for you.":rows[index].info.subject);
    for (int id:{int(IDOK),201}) mail::enable(h,id,index>=0);
    mail::enable(h,202,index>=0 && !rows[index].erase);
    mail::enable(h,203,index>=0 && rows[index].erase);
}
INT_PTR CALLBACK getMailProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& rows=mail::state<Queue>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        const int stops[]={152,244};
        prefs::setFont(GetDlgItem(h,99),prefs::listFixed);
        SendDlgItemMessageA(h,99,LB_SETTABSTOPS,2,reinterpret_cast<LPARAM>(stops));
        refreshQueue(h,rows,0);
        return TRUE;
    }
    int cmd=LOWORD(wp), index=mail::selected(h);
    if (cmd==99 && HIWORD(wp)==LBN_SELCHANGE) { refreshQueue(h,rows,index); return TRUE; }
    if (cmd==99 && HIWORD(wp)==LBN_DBLCLK) cmd=IDOK;
    const bool valid=index>=0 && index<int(rows.size());
    switch (cmd) {
    case IDOK: {
        if (!valid) return TRUE;
        const uint16_t number=rows[index].info.number;
        if (!local(number) && !fetch(h,{rows[index].info})) break;
        mail::Read view{*local(number),mail::incoming};
        const auto result=mail::dialog(h,"READMAIL",mail::readProc,view);
        auto& data=mail::session().incoming;
        const auto copy=std::find_if(data.begin(),data.end(),[&](const mail::Letter& l) { return l.number==number; });
        if ((result==202 || result==210) && copy!=data.end()) data.erase(copy);
        if (result==202) rows[index].erase=true;
        break;
    }
    case 201: {
        size_t count=0;
        if (fetchNew(h,rows,count))
            mail::info(h,count?std::to_string(count)+(count==1?" message is":" messages are")+" now in your In-Basket."
                              :"Your In-Basket already has all of these messages.");
        break;
    }
    case 202: case 203:
        if (valid) rows[index].erase=cmd==202;
        break;
    case IDCANCEL: {
        // As in the original, messages go away when the window closes.
        std::vector<uint16_t> numbers;
        for (const auto& r:rows) if (r.erase) numbers.push_back(r.info.number);
        const auto question="Delete "+std::to_string(numbers.size())+(numbers.size()==1?" message":" messages")+
                            " from your mailbox at the host? Copies in your baskets stay until you close WinCIM.";
        if (client && !numbers.empty() && mail::confirm(h,question.c_str())) {
            bool good=true;
            Work work;
            work.fields={234,215,210};
            work.lines={"Deleting messages"};
            work.job=[&](Work&) { for (auto n:numbers) good=client->mail_remove(n) && good; };
            work.cancel=[] { client->cancel(); };
            perform(h,"MAILTRANSMIT",work);
            if (!good) failed(h,client->last_error());
        }
        EndDialog(h,IDCANCEL);
        return TRUE;
    }
    default: return FALSE;
    }
    if (!client) EndDialog(h,IDCANCEL);
    else refreshQueue(h,rows,index);
    return TRUE;
}
INT_PTR CALLBACK sendReceiveProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& leave=mail::state<bool>(h,msg,lp);
    if (msg==WM_INITDIALOG) { CheckDlgButton(h,105,leave?BST_CHECKED:BST_UNCHECKED); return TRUE; }
    switch (LOWORD(wp)) {
    case 3:
        note(h,"Everything in the Out-Basket is sent, and new mail is copied into the In-Basket. "
               "The messages stay at the host until you delete them under Get New Mail.");
        return TRUE;
    case IDOK: leave=IsDlgButtonChecked(h,105)==BST_CHECKED; EndDialog(h,IDOK); return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    }
    return FALSE;
}
void exchangeAll(HWND owner) {
    static bool leave=false;
    if (mail::dialog(owner,"SENDRCVALL",sendReceiveProc,leave)!=IDOK || !connect(owner)) return;
    auto& drafts=mail::session().drafts;
    size_t sent=0, got=0;
    while (!drafts.empty() && send(owner,drafts.front())) { drafts.erase(drafts.begin()); ++sent; }
    Queue rows;
    if (!drafts.empty() || !listMail(owner,rows) || !fetchNew(owner,rows,got)) return;
    if (leave) disconnect();
    mail::info(owner,std::to_string(sent)+(sent==1?" message":" messages")+" sent, "+std::to_string(got)+" received.");
}

// True when the command belongs here.
bool open(int id) {
    HWND owner=g_app.hwndMain;
    switch (id) {
    case Settings: editSettings(owner); return true;
    case connectCommand: connect(owner); return true;
    case disconnectCommand: disconnect(); return true;
    case getMail: {
        Queue rows;
        if (listMail(owner,rows)) mail::dialog(owner,"GETMAIL",getMailProc,rows);
        return true;
    }
    case sendReceive: exchangeAll(owner); return true;
    }
    return false;
}
void start() {
    profile.load();
    mail::sendNow=send;
    markMenu();
}
} // namespace live
