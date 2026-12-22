// Real Win32 mail templates and handlers, synthetic data, no original files.
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <optional>
#include <utility>
#include "cis_session.h"
#include "service_catalog.h"

namespace {
using namespace classic;
struct Fixture {
    HINSTANCE hInst=GetModuleHandleA(nullptr);
    HWND hwndMain=nullptr;
    std::vector<cis::ForumMessage> forum_msgs;
    std::vector<cis::MailMessage> mail_msgs;
    std::vector<std::string> cabinet_folders{"Local"};
} g_app;

std::string input(HWND edit) {
    char s[256]{};
    GetWindowTextA(edit,s,sizeof s);
    return s;
}
#include "wincim_mail.inc"

const std::string directory=[] {
    char path[MAX_PATH]{};
    GetTempPathA(MAX_PATH,path);
    return std::string(path);
}();
const std::string picture=directory+"cis test plan.gif", saved=directory+"cis test saved.gif";
const std::string pictureBytes("GIF87a\0\r\n\x1a",10);

int step=0;
void check(bool ok,int line) {
    if (ok) return;
    std::fprintf(stderr,"Mail dialog check failed at step %d, line %d\n",step,line);
    std::exit(1);
}
#define CHECK(expr) check((expr),__LINE__)

const std::string body=std::string(340,'x')+"\r\nSecond line";
void CALLBACK exercise(HWND,UINT,UINT_PTR,DWORD) {
    // Windows shows a new dialog once no message waits, and this timer can be one. Its owner is disabled by then.
    static int waited=0;
    HWND h=GetActiveWindow();
    if ((!h || !IsWindowEnabled(h) || !IsWindowVisible(h)) && ++waited<100) return;
    waited=0;
    CHECK(h!=nullptr);
    auto click=[h](int id) {
        HWND b=GetDlgItem(h,id);
        CHECK(b && IsWindowEnabled(b));
        CHECK(PostMessageA(b,BM_CLICK,0,0));
    };
    switch (step++) {
    case 0:
        mail::text(h,215,"Local note");
        mail::text(h,98,body);
        CHECK(!IsWindowEnabled(GetDlgItem(h,225)));
        click(271);
        break;
    case 1:
        CHECK(IsWindowVisible(GetDlgItem(h,88)) && mail::editValue(h,88)==body);
        click(232); break;
    case 2:
        mail::text(h,211,"70000,100");
        click(208); break;
    case 3:
        CHECK(SendDlgItemMessageA(h,211,CB_GETCOUNT,0,0)==1);
        click(216); break;
    case 4:
        SendDlgItemMessageA(h,280,CB_SETCURSEL,2,0);
        SendDlgItemMessageA(h,244,CB_SETCURSEL,2,0);
        CheckDlgButton(h,241,BST_CHECKED);
        click(IDOK); break;
    case 5: click(IDOK); break;
    case 6:
        CHECK(!IsWindowEnabled(GetDlgItem(h,209)));
        click(IDOK); break;
    case 7:
        CHECK(IsDlgButtonChecked(h,271) && mail::editValue(h,88)==body);
        click(216); break;
    case 8:
        CHECK(IsDlgButtonChecked(h,241));
        CHECK(SendDlgItemMessageA(h,280,CB_GETCURSEL,0,0)==2);
        CHECK(SendDlgItemMessageA(h,244,CB_GETCURSEL,0,0)==2);
        SendDlgItemMessageA(h,244,CB_SETCURSEL,0,0);
        click(IDCANCEL); break;
    case 9: click(218); break;
    case 10: click(IDOK); break;
    case 11: click(IDOK); break;
    case 12: click(IDCANCEL); break;
    case 13: click(IDOK); break;
    case 14: click(IDOK); break;
    case 15:
        CHECK(IsWindowVisible(GetDlgItem(h,97)));
        CHECK(mail::editValue(h,97)==body && mail::editValue(h,244)=="Private");
        click(218); break;
    case 16: click(201); break;
    case 17:
        mail::text(h,10,"Copies");
        click(IDOK); break;
    case 18:
        CHECK(mail::selected(h)==1 && IsDlgButtonChecked(h,211));
        click(IDOK); break;
    case 19: click(218); break;
    case 20:
        mail::select(h,99,1);
        click(210); break;
    case 21: click(IDOK); break;
    case 22:
        CHECK(SendDlgItemMessageA(h,99,LB_GETCOUNT,0,0)==0);
        click(IDCANCEL); break;
    case 23: click(IDCANCEL); break;
    case 24: click(207); break;
    case 25:
        CHECK(IsWindowEnabled(GetDlgItem(h,208)));
        mail::text(h,208,"copies");
        click(IDOK); break;
    case 26:
        CHECK(IsDlgButtonChecked(h,252));
        mail::text(h,215,"Automatic copy");
        click(IDOK); break;
    case 27: click(252); break;
    case 28:
        CHECK(!IsDlgButtonChecked(h,252));
        click(IDOK); break;

    // A letter with a file and dates
    case 29:
        CHECK(!IsDlgButtonChecked(h,273) && !IsDlgButtonChecked(h,410));
        click(272); break;
    case 30:
        CHECK(!IsWindowEnabled(GetDlgItem(h,IDOK)) && !IsWindowEnabled(GetDlgItem(h,202)));
        mail::text(h,219,directory+"cis no such file.png");
        CHECK(mail::editValue(h,275)=="PNG");
        click(IDOK); break;
    case 31: CHECK(PostMessageA(h,WM_CLOSE,0,0)); break; // It cannot be read.
    case 32:
        mail::text(h,219,picture);
        CHECK(mail::editValue(h,275)=="GIF");
        mail::text(h,246,"How to get there");
        click(IDOK); break;
    case 33:
        CHECK(IsDlgButtonChecked(h,273));
        click(216); break;
    case 34:
        for (const char* bad:{"1","1/2","31/31/31","1/1/1979","0/0/0"}) {
            mail::text(h,231,bad);
            CHECK(!IsWindowEnabled(GetDlgItem(h,IDOK)));
        }
        mail::text(h,230,mail::showDate(cis::DosDate{2026,12,24}));
        mail::text(h,231,mail::showDate(cis::DosDate{2028,2,29}));
        click(IDOK); break;
    case 35:
        CHECK(IsDlgButtonChecked(h,410));
        click(272); break;
    case 36: // The file was read when it was attached. Only the words beside it change.
        CHECK(mail::editValue(h,219)=="cis test plan.gif" && DeleteFileA(picture.c_str()));
        mail::text(h,246,"The plan");
        click(IDOK); break;
    case 37:
        mail::text(h,215,"With a file");
        click(IDOK); break;

    // The same letter, as if it had arrived
    case 38: click(IDOK); break;
    case 39: {
        const auto shown=mail::editValue(h,87);
        CHECK(shown.find("[File: cis test plan.gif, 10 bytes")!=std::string::npos && shown.find("The plan")!=std::string::npos);
        CHECK(mail::editValue(h,231)==mail::showDate(cis::DosDate{2028,2,29}) && IsWindowVisible(GetDlgItem(h,101)));
        click(229); break;
    }
    case 40:
        CHECK(IsDlgButtonChecked(h,273) && mail::editValue(h,215)=="Fw: With a file");
        click(IDCANCEL); break;
    case 41: click(272); break;
    case 42: CHECK(PostMessageA(h,WM_CLOSE,0,0)); break; // The details
    case 43: click(IDYES); break;
    case 44: { // The system's own window for saving. Its field for the name differs between versions of Windows.
        HWND name=nullptr;
        EnumChildWindows(h,[](HWND child,LPARAM found) CALLBACK -> BOOL {
            char kind[40]{},parent[40]{};
            GetClassNameA(child,kind,sizeof kind);
            GetClassNameA(GetParent(child),parent,sizeof parent);
            if (lstrcmpiA(kind,"Edit") || !IsWindowVisible(child) ||
                (lstrcmpiA(parent,"ComboBox") && GetDlgCtrlID(child)!=0x480)) return TRUE;
            *reinterpret_cast<HWND*>(found)=child;
            return FALSE;
        },reinterpret_cast<LPARAM>(&name));
        // It appears before it is complete.
        static int building=0,typed=0;
        if (!typed) {
            if ((!name || input(name).empty()) && ++building<100) { --step; return; }
            const auto offered=input(name); // Windows leaves out known endings unless its user wants to see them.
            CHECK(offered=="cis test plan.gif" || offered=="cis test plan");
            // Like pasting it. Windows shows a text that is only set, but saves under its own name.
            SendMessageA(name,EM_SETSEL,0,-1);
            SendMessageA(name,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(saved.c_str()));
        }
        if (++typed<6) { --step; return; }
        CHECK(input(name)==saved);
        click(IDOK); break;
    }
    case 45: click(IDCANCEL); break;
    case 46: click(IDCANCEL); break;
    default: CHECK(false);
    }
}
}

int main() {
    UINT_PTR timer=SetTimer(nullptr,0,100,exercise);
    CHECK(timer!=0);
    mail::open(Write);
    CHECK(step==6 && mail::session().drafts.size()==1);
    mail::open(Outbox);
    CHECK(step==13 && mail::session().drafts.size()==1);
    CHECK(mail::session().drafts.front().sensitivity==2);
    CHECK(mail::entries(0).size()==1);
    mail::open(Cabinet);
    CHECK(step==24 && mail::entries(0).empty());
    CHECK(mail::entries(1).size()==2);
    for (auto& letter:mail::entries(1)) {
        CHECK(letter.subject=="Local note" && letter.body==body && letter.fixed);
        CHECK(letter.recipients==mail::Names{"70000,100"});
    }
    mail::open(mail::preferences);
    CHECK(mail::session().autoFolder==1);
    mail::open(Write);
    mail::open(Write);
    CHECK(step==29 && mail::entries(1).size()==3);
    CHECK(mail::entries(1).back().subject=="Automatic copy");

    CHECK(mail::safeName("C:\\DOS\\..\\A?.TXT. ")=="A_.TXT" && mail::safeName("../..")=="FILE.BIN" && mail::safeName("x:y")=="y");
    DeleteFileA(saved.c_str());
    { std::ofstream(picture,std::ios::binary)<<pictureBytes; }
    mail::open(Write);
    CHECK(step==38);
    const auto letter=mail::session().drafts.back();
    CHECK(letter.files.size()==1 && *letter.files[0].bytes==pictureBytes && letter.files[0].type==cis::mail::kGif);
    CHECK(letter.files[0].name=="cis test plan.gif" && letter.files[0].about=="The plan");
    CHECK(letter.release && letter.release->year==2026 && letter.release->day==24 && letter.expires && letter.expires->month==2);
    mail::session().incoming={letter};
    mail::open(Inbox);
    KillTimer(nullptr,timer);
    CHECK(step==47);
    std::ifstream file(saved,std::ios::binary);
    CHECK(std::string(std::istreambuf_iterator<char>(file),{})==pictureBytes);
    file.close();
    DeleteFileA(saved.c_str());
    std::puts("WinCIM draft, options, dates, files, filing, copy, move and preferences passed");
    return 0;
}
