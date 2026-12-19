// Real Win32 mail templates and handlers, synthetic data, no original files.
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdlib>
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

int step=0;
void check(bool ok,int line) {
    if (ok) return;
    std::fprintf(stderr,"Mail dialog check failed at step %d, line %d\n",step,line);
    std::exit(1);
}
#define CHECK(expr) check((expr),__LINE__)

const std::string body=std::string(340,'x')+"\r\nSecond line";
void CALLBACK exercise(HWND,UINT,UINT_PTR,DWORD) {
    HWND h=GetActiveWindow();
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
    KillTimer(nullptr,timer);
    CHECK(step==29 && mail::entries(1).size()==3);
    CHECK(mail::entries(1).back().subject=="Automatic copy");
    std::puts("WinCIM draft, options, filing, copy, move and preferences passed");
    return 0;
}
