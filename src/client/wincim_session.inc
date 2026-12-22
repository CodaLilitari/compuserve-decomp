// Signing on to a host, and mail over that connection. The windows are WINCIM.EXE's COMMBOX,
// WINSOCKDLG, PASSWORDBOX, CONNECTBOX, CONNECTIONDLG, GETMAIL, SEARCHMAIL, MAILTRANSMIT and
// SENDRCVALL.
namespace live {
constexpr UINT_PTR watchTimer=4201;

// Strings in the registry. The structs below know their names.
template<class T> void load(T& group) {
    group.each([](const char* key,std::string& value) {
        char data[1000]{};
        DWORD size=sizeof data;
        if (RegGetValueA(HKEY_CURRENT_USER,prefs::path,key,RRF_RT_REG_SZ,nullptr,data,&size)==ERROR_SUCCESS) value=data;
    });
}
template<class T> void store(T& group) {
    group.each([](const char* key,std::string& value) {
        RegSetKeyValueA(HKEY_CURRENT_USER,prefs::path,key,REG_SZ,value.c_str(),static_cast<DWORD>(value.size()+1));
    });
}

struct Profile {
    std::string name, user, host, address, seconds="20";
    std::string password; // In memory only, until the program ends

    std::string target() const { return address.empty()?host:address; }
    bool complete() const { return !user.empty() && !target().empty(); }
    template<class F> void each(F f) {
        f("Session Name",name); f("User ID",user); f("Host Name",host);
        f("Host Address",address); f("Connect Timeout",seconds);
    }
} profile;

// What the Connection window shows, like [Access_Info] in WINCIM.INI
struct Access {
    std::string port, session, minutes="0", since, alert;
    ULONGLONG began=0; // of this connection

    template<class F> void each(F f) {
        f("Host-Port-ID",port); f("Last-Session-Name",session); f("Accumulated-Time",minutes);
        f("Since",since); f("Last-Host-Async-Alert",alert);
    }
    int online() const { return began?static_cast<int>((GetTickCount64()-began+59999)/60000):0; } // Begun minutes
    int total() const { return std::max(0,std::atoi(minutes.c_str())+online()); }
} access;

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
    store(profile);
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
    markMenu();
}
// The connection has ended, one way or the other.
void hangUp() {
    access.minutes=std::to_string(std::atoi(access.minutes.c_str())+access.online());
    access.began=0;
    store(access);
    client.reset();
    showState();
}
void disconnect() {
    if (!client || busy) return;
    HCURSOR before=SetCursor(LoadCursor(nullptr,IDC_WAIT));
    client->disconnect();
    hangUp();
    SetCursor(before);
    status("Disconnected.");
}
// After something went wrong: tells why, and notices when the connection is gone.
void failed(HWND owner,const std::string& why) {
    const bool lost=client && !client->connected();
    if (lost) hangUp();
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
        good=fresh->connect_and_login(host,port,profile.user,profile.password,cis::Introduction::wincim_201());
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
    access.port=client->welcome().port;
    access.session=profile.name;
    access.began=GetTickCount64();
    if (access.since.empty()) access.since=mail::dateText(cis::host_time());
    store(access);
    SetTimer(g_app.hwndMain,watchTimer,500,nullptr);
    showState();
    status("Connected.");
    return true;
}

INT_PTR CALLBACK connectionProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& reset=mail::state<bool>(h,msg,lp);
    auto time=[h](int minutes,const std::string& since) {
        char shown[20];
        std::snprintf(shown,sizeof shown,"%02d:%02d",minutes/60,minutes%60);
        mail::text(h,109,shown);
        mail::text(h,111,since);
    };
    auto known=[](const std::string& value) { return value.empty()?std::string("<Unknown>"):value; };
    if (msg==WM_INITDIALOG) {
        mail::text(h,103,"Last Access: "+(client?mail::dateText(client->welcome().when):std::string("<Not Connected>")));
        if (client && (client->welcome().flags & cis::Welcome::kExecutive)) mail::text(h,104,"* Executive Option *");
        if (!client) mail::text(h,105,"Last Connection");
        mail::text(h,106,known(access.port));
        mail::text(h,107,known("")); // There is none on this kind of line.
        mail::text(h,108,known(access.session));
        mail::text(h,112,access.alert.empty()?"<None>":"");
        mail::text(h,113,access.alert);
        time(access.total(),access.since);
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 3:
        note(h,"Last Access is the time of your visit before this one, as the host tells it. "
               "Reset begins a new count of the connect time when you choose OK.");
        return TRUE;
    case 110: reset=true; time(0,""); return TRUE;
    case IDOK:
        if (reset) {
            access.minutes=std::to_string(-access.online());
            access.since=mail::dateText(cis::host_time());
            store(access);
        }
        EndDialog(h,IDOK);
        return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    }
    return FALSE;
}
void showConnection(HWND owner) {
    bool reset=false;
    mail::dialog(owner,"CONNECTIONDLG",connectionProc,reset);
}

// Every half second: what does the host have to say?
void watch() {
    if (client && !busy) {
        const bool open=client->idle(0);
        for (const auto& n:client->take_notices()) {
            pendingNotice+=(pendingNotice.empty()?"":"\r\n")+n;
            access.alert=n;
        }
        if (!open) {
            if (pendingNotice.empty()) pendingNotice=client->last_error();
            pendingNotice+="\r\n\r\nYou are no longer connected.";
            hangUp();
        }
    }
    if (pendingNotice.empty() || !IsWindowEnabled(g_app.hwndMain)) return;
    const auto text=std::move(pendingNotice);
    pendingNotice.clear();
    MessageBoxA(g_app.hwndMain,text.c_str(),"Alert",MB_OK|MB_ICONINFORMATION);
}

// A request to the host behind the small window with a Cancel button. After Cancel the host forgets
// the request, and the connection stays.
bool ask(HWND owner,std::vector<std::string> lines,const std::function<bool(Work&)>& request) {
    if (!connect(owner)) return false;
    bool good=false;
    Work work;
    work.fields={234,215,210};
    work.lines=std::move(lines);
    work.job=[&](Work& w) { good=request(w); };
    work.cancel=[] { client->interrupt(); };
    client->interrupt(false);
    perform(owner,"MAILTRANSMIT",work);
    mail::stopped=work.cancelled;
    if (!good && work.cancelled && client->connected()) status("Cancelled.");
    else if (!good) failed(owner,client->last_error());
    return good;
}

// ---- Letters on their way between the baskets and the host ----
cis::MailItem outgoing(const mail::Letter& letter) {
    cis::MailItem item;
    item.sender={profile.user,profile.name};
    item.subject=letter.subject;
    item.attributes.importance=static_cast<uint8_t>(letter.importance);
    item.attributes.sensitivity=static_cast<uint8_t>(letter.sensitivity);
    item.attributes.receipt=letter.receipt;
    item.in_reply_to=letter.reply;
    if ((item.has_release=letter.release.has_value())) item.release={*letter.release,0,0,0};
    if ((item.has_expiry=letter.expires.has_value())) item.expiry={*letter.expires,0,0,0};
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
    const uint8_t type=letter.fixed?cis::mail::kAsShown:cis::mail::kReformattable;
    item.parts={{type,"","",cis::mail::write_text(type,letter.body)}};
    for (const auto& f:letter.files) item.parts.push_back({f.type,f.name,f.about,*f.bytes});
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
    letter.fixed=!item.parts.empty() && item.parts[0].type==cis::mail::kAsShown;
    letter.number=item.number;
    letter.id=item.id;
    letter.reply=item.in_reply_to;
    if (item.has_expiry) letter.expires=item.expiry.date;
    for (const auto& part:item.parts) {
        const bool shown=part.type==cis::mail::kAsShown || part.type==cis::mail::kReformattable;
        if (shown) letter.body+=cis::mail::read_text(part.type,part.bytes);
        else letter.files.push_back({mail::safeName(part.file_name),part.description,part.type,
                                     std::make_shared<const std::string>(part.bytes)});
    }
    return letter;
}

bool send(HWND owner,const mail::Letter& letter) {
    std::vector<cis::mail::SendReply::Problem> problems;
    const bool good=ask(owner,{"Sending message",letter.subject,letter.recipients.empty()?"":letter.recipients.front()},
                        [&](Work&) { return client->mail_send(outgoing(letter),problems) || !problems.empty(); });
    if (!good) return false;
    if (problems.empty()) { status("Message sent."); return true; }
    // As in the original, one bad recipient holds up the whole message, so that it can be corrected.
    std::string list;
    for (const auto& p:problems)
        if (p.recipient && p.recipient<=letter.recipients.size()) list+="\r\n"+letter.recipients[p.recipient-1];
    note(owner,"The host cannot deliver to these recipients, so nothing was sent:\r\n"+list,MB_ICONWARNING);
    return false;
}

struct Waiting { cis::mail::Summary info; bool erase=false; };
using Queue=std::vector<Waiting>;

bool listMail(HWND owner,Queue& rows,const std::vector<cis::mail::SearchTerm>& terms={}) {
    std::vector<cis::mail::Summary> list;
    if (!ask(owner,{"Looking for new mail"},[&](Work&) { return client->mail_list(list,terms); })) return false;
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
    const bool good=ask(owner,{},[&](Work& w) {
        for (const auto& m:wanted) {
            w.say({"Retrieving message "+std::to_string(letters.size()+1)+" of "+std::to_string(wanted.size()),m.subject,m.sender});
            cis::MailItem item;
            if (!client->mail_read(m,item)) return false;
            letters.push_back(incoming(item));
        }
        return true;
    });
    for (auto& l:letters) mail::session().incoming.push_back(std::move(l));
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
            r.info.sender.substr(0,24)+"\t"+std::to_string(r.info.size));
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
        if (client && !numbers.empty() && mail::confirm(h,question.c_str()))
            ask(h,{"Deleting messages"},[&](Work&) { return client->mail_remove(numbers); });
        EndDialog(h,IDCANCEL);
        return TRUE;
    }
    default: return FALSE;
    }
    if (!client) EndDialog(h,IDCANCEL);
    else refreshQueue(h,rows,index);
    return TRUE;
}
// The fields keep what was typed until the program ends, as in the original.
struct Search {
    std::string from, subject, first, last;
    int importance=0, sensitivity=0; // In the lists of the window, which begin with "All"

    std::vector<cis::mail::SearchTerm> terms() const { // In the order of the original
        using Term=cis::mail::SearchTerm;
        std::vector<Term> out;
        std::optional<cis::DosDate> begin, end;
        mail::readDate(first,begin);
        mail::readDate(last,end);
        if (begin || end) out.push_back({Term::kDates,cis::mail::write_dates(begin?&*begin:nullptr,end?&*end:nullptr)});
        if (!subject.empty()) out.push_back({Term::kSubject,subject});
        if (!from.empty()) out.push_back({Term::kSender,from});
        if (sensitivity>0) out.push_back({Term::kSensitivity,std::to_string(sensitivity-1)});
        if (importance>0) out.push_back({Term::kImportance,std::to_string(importance-1)});
        return out;
    }
};
INT_PTR CALLBACK searchProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& s=mail::state<Search>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        for (int id:{98,215}) SendDlgItemMessageA(h,id,EM_SETLIMITTEXT,39,0);
        for (int id:{280,244}) mail::add(h,id,"All",true);
        for (auto* item:mail::importance) mail::add(h,280,item,true);
        for (auto* item:mail::sensitivity) mail::add(h,244,item,true);
        SendDlgItemMessageA(h,280,CB_SETCURSEL,s.importance,0);
        SendDlgItemMessageA(h,244,CB_SETCURSEL,s.sensitivity,0);
        mail::text(h,98,s.from);
        mail::text(h,215,s.subject);
        mail::text(h,226,s.first);
        mail::text(h,239,s.last);
        return TRUE;
    }
    std::optional<cis::DosDate> date;
    const auto first=mail::editValue(h,226), last=mail::editValue(h,239);
    const bool dates=mail::readDate(first,date) && mail::readDate(last,date);
    switch (LOWORD(wp)) {
    case 3:
        note(h,"Shows the messages in your mailbox at the host for which everything holds that you fill in. "
               "From finds a part of the name or the User ID.");
        return TRUE;
    case 226: case 239:
        if (HIWORD(wp)==EN_CHANGE) mail::enable(h,IDOK,dates);
        return TRUE;
    case IDOK:
        if (!dates) return TRUE;
        s={mail::editValue(h,98),mail::editValue(h,215),first,last,
           static_cast<int>(SendDlgItemMessageA(h,280,CB_GETCURSEL,0,0)),
           static_cast<int>(SendDlgItemMessageA(h,244,CB_GETCURSEL,0,0))};
        EndDialog(h,IDOK);
        return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    }
    return FALSE;
}
void search(HWND owner) {
    static Search last;
    Queue rows;
    if (mail::dialog(owner,"SEARCHMAIL",searchProc,last)!=IDOK || !listMail(owner,rows,last.terms())) return;
    if (rows.empty()) mail::info(owner,"No message in your mailbox fits.");
    else mail::dialog(owner,"GETMAIL",getMailProc,rows);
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
    const size_t sent=mail::sendAll(owner,drafts);
    size_t got=0;
    Queue rows;
    if (!drafts.empty() || mail::stopped || !listMail(owner,rows) || !fetchNew(owner,rows,got)) return;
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
    case searchMail: search(owner); return true;
    case sendReceive: exchangeAll(owner); return true;
    case Accounts: showConnection(owner); return true;
    }
    return false;
}
void start() {
    load(profile);
    load(access);
    mail::sendNow=send;
    markMenu();
}
} // namespace live
