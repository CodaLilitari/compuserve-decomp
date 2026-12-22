// Drives the real wincim.exe against a server of its own: sign on, read, answer, send, delete, lose the
// connection. Run it with tools/check_desktop.sh, which supplies a private Wine profile, because it changes
// the settings that WinCIM keeps in the registry.
#include "cis_session.h"
#include <windows.h>
#include <commctrl.h>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace {

int failures = 0;
bool pictures = false; // Print "shot NAME" and wait for a line, so that a script can take a picture.

#define CHECK(condition)                                              \
    do {                                                              \
        if (!(condition)) {                                           \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);  \
            ++failures;                                               \
        }                                                             \
    } while (0)
// For steps that the rest of the check depends on
#define NEED(condition)                                               \
    do {                                                              \
        if (!(condition)) {                                           \
            std::printf("STOP line %d: %s\n", __LINE__, #condition);  \
            ++failures;                                               \
            return;                                                   \
        }                                                             \
    } while (0)

// Numbers from src/client: menu commands, then controls
constexpr int Inbox = 109, Outbox = 110, Write = 129, Settings = 130, Accounts = 105;
constexpr int Connect = 424, Disconnect = 425, GetMail = 426, SendReceive = 427;
constexpr int List = 99, Address = 232, Subject = 215, Body = 98, SendNow = 225;
constexpr const char* key = "Software\\CodaLilitari\\ClassicClients\\WinCIM-2.0.1";

bool await(const std::function<bool()>& ready, int ms = 8000) {
    for (auto began = GetTickCount(); GetTickCount() - began < static_cast<DWORD>(ms); Sleep(20))
        if (ready()) return true;
    return ready();
}

std::string text(HWND window) {
    std::string s(20000, '\0');
    s.resize(static_cast<size_t>(SendMessageA(window, WM_GETTEXT, s.size(), reinterpret_cast<LPARAM>(s.data()))));
    return s;
}
std::string text(HWND window, int id) { return text(GetDlgItem(window, id)); }
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
void enter(HWND window, int id, const std::string& s) {
    SendDlgItemMessageA(window, id, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(s.c_str()));
}
// As a person would: only what is visible and active can be clicked.
bool click(HWND window, int id) {
    HWND b = GetDlgItem(window, id);
    if (!b || !IsWindowEnabled(b) || !IsWindowVisible(b) || !IsWindowEnabled(window)) return false;
    return PostMessageA(window, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), reinterpret_cast<LPARAM>(b)) != 0;
}
int rows(HWND window, int id = List) { return static_cast<int>(SendDlgItemMessageA(window, id, LB_GETCOUNT, 0, 0)); }
// Whether a row holds exactly this text. Reading rows out of another program with LB_GETTEXT damages
// the memory of that program under Wine 9, whatever program it is, so the list itself does the comparing.
bool row(HWND window, int index, const std::string& expected, int id = List) {
    return SendDlgItemMessageA(window, id, LB_FINDSTRINGEXACT, static_cast<WPARAM>(index - 1),
                               reinterpret_cast<LPARAM>(expected.c_str())) == index;
}
void choose(HWND window, int index) {
    SendDlgItemMessageA(window, List, LB_SETCURSEL, index, 0);
    SendMessageA(window, WM_COMMAND, MAKEWPARAM(List, LBN_SELCHANGE), reinterpret_cast<LPARAM>(GetDlgItem(window, List)));
}

// Real key strokes, for whatever window has the focus
void press(WORD key, WORD with = 0) {
    INPUT in[4]{};
    int n = 0;
    auto add = [&](WORD k, bool up) {
        in[n].type = INPUT_KEYBOARD;
        in[n].ki.wVk = k;
        in[n++].ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
    };
    if (with) add(with, false);
    add(key, false);
    add(key, true);
    if (with) add(with, true);
    SendInput(static_cast<UINT>(n), in, sizeof(INPUT));
    Sleep(60);
}
void type(const std::string& s) {
    for (char c : s) {
        const SHORT k = VkKeyScanA(c);
        press(LOBYTE(k), HIBYTE(k) & 1 ? VK_SHIFT : 0);
    }
}

struct Desk {
    PROCESS_INFORMATION process{};
    HWND frame = nullptr;
    ~Desk() {
        if (!process.hProcess) return;
        TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    bool start() {
        STARTUPINFOA info{};
        info.cb = sizeof(info);
        std::string command = "wincim.exe --built-in";
        if (!CreateProcessA(".\\wincim.exe", command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &info, &process))
            return false;
        return await([&] { return (frame = find("cim:main")) != nullptr; }, 30000);
    }
    HWND find(const char* cls, const std::string& title = "") const {
        for (HWND w = nullptr; (w = FindWindowExA(nullptr, w, cls, nullptr));) {
            DWORD owner = 0;
            GetWindowThreadProcessId(w, &owner);
            // Of several dialogs, only the newest one is active.
            if (owner == process.dwProcessId && IsWindowVisible(w) && (title.empty() || (IsWindowEnabled(w) && has(text(w), title)))) return w;
        }
        return nullptr;
    }
    HWND dialog(const std::string& title, int ms = 15000) const {
        HWND w = nullptr;
        if (!await([&] { return (w = find("#32770", title)) != nullptr; }, ms)) {
            std::printf("  no \"%s\", but:", title.c_str());
            for (HWND d = nullptr; (d = FindWindowExA(nullptr, d, "#32770", nullptr));)
                if (IsWindowVisible(d)) std::printf(" \"%s\" (%s)", text(d).c_str(), text(d, 0xFFFF).c_str());
            std::printf("\n");
            alive();
        }
        return w;
    }
    bool alive() const {
        DWORD code = 0;
        GetExitCodeProcess(process.hProcess, &code);
        if (code != STILL_ACTIVE) std::printf("  wincim.exe has ended with code %lx\n", code);
        return code == STILL_ACTIVE;
    }
    // Closes a message box after checking what it says.
    bool notice(const std::string& part, int answer = IDOK) const {
        HWND w = nullptr;
        const bool right = await([&] {
            for (HWND d = nullptr; (d = FindWindowExA(nullptr, d, "#32770", nullptr));) {
                DWORD owner = 0;
                GetWindowThreadProcessId(d, &owner);
                if (owner != process.dwProcessId || !IsWindowVisible(d) || !GetDlgItem(d, 0xFFFF)) continue;
                if (has(text(d, 0xFFFF), part)) { w = d; return true; }
            }
            return false;
        }, 15000);
        if (!right) std::printf("  no message with \"%s\"\n", part.c_str());
        if (w) SendMessageA(w, WM_COMMAND, answer, 0);
        return right && await([&] { return !IsWindow(w); });
    }
    void menu(int command) const { PostMessageA(frame, WM_COMMAND, static_cast<WPARAM>(command), 0); }
    // Exactly one of Connect and Disconnect is active. Wine does not show menus to other programs.
    bool offers(int command) const {
        const UINT state = GetMenuState(GetMenu(frame), static_cast<UINT>(command), MF_BYCOMMAND);
        const UINT other = GetMenuState(GetMenu(frame), static_cast<UINT>(Connect + Disconnect - command), MF_BYCOMMAND);
        return state == UINT(-1) || (!(state & MF_GRAYED) && (other & MF_GRAYED));
    }
    std::string pane(int index) const { // of the status bar
        HWND bar = FindWindowExA(frame, nullptr, STATUSCLASSNAMEA, nullptr);
        const auto size = SendMessageA(bar, SB_GETTEXTLENGTHA, static_cast<WPARAM>(index), 0) & 0xFFFF;
        DWORD done = 0;
        const DWORD owner = process.dwProcessId;
        HANDLE there = OpenProcess(PROCESS_VM_OPERATION | PROCESS_VM_READ, FALSE, owner);
        void* memory = VirtualAllocEx(there, nullptr, 1024, MEM_COMMIT, PAGE_READWRITE);
        char s[1024]{};
        SendMessageA(bar, SB_GETTEXTA, static_cast<WPARAM>(index), reinterpret_cast<LPARAM>(memory));
        ReadProcessMemory(there, memory, s, static_cast<SIZE_T>(std::min<LRESULT>(size, 1000)), &done);
        VirtualFreeEx(there, memory, 0, MEM_RELEASE);
        CloseHandle(there);
        return s;
    }
};

void shot(const char* name) {
    if (!pictures) return;
    Sleep(300);
    std::printf("shot %s\n", name);
    std::fflush(stdout);
    Sleep(1500);
}

cis::MailItem letter(const std::string& to, const std::string& subject, const std::string& body) {
    cis::MailItem m;
    m.subject = subject;
    m.recipients = {{{"", to}, {}, 0}};
    m.parts = {{0, "", "", body}};
    return m;
}

void check() {
    using Problems = std::vector<cis::mail::SendReply::Problem>;
    cis::CisServer server;
    std::string error;
    NEED(server.store().set_member("70000,1001", "Ann Bell", "ann-secret", error));
    NEED(server.store().set_member("70000,1002", "Ben Carr", "ben-secret", error));
    NEED(server.start("127.0.0.1", 0));
    const std::string host = "127.0.0.1:" + std::to_string(server.bound_port());

    // Ben uses the library, Ann the desktop.
    cis::CisClient ben;
    Problems problems;
    NEED(ben.connect_and_login("127.0.0.1", server.bound_port(), "70000,1002", "ben-secret"));
    cis::MailItem first = letter("70000,1001", "Lunch at noon?", "Hi Ann,\n\nthe caf\xE9 on High Street?\n\nBen");
    first.attributes.importance = 2;
    first.attributes.sensitivity = 1;
    first.parts.push_back({1, "MAP.GIF", "How to get there", std::string(3000, '\x01')});
    CHECK(ben.mail_send(first, problems));
    CHECK(ben.mail_send(letter("70000,1001", "Old news", "Please delete me."), problems));
    CHECK(ben.mail_send(letter("70000,1001", "A table", "a  b\nc  d"), problems));

    Desk desk;
    NEED(desk.start());
    std::puts("offline: samples, and nothing to disconnect");
    CHECK(desk.offers(Connect));
    desk.menu(Inbox);
    HWND basket = desk.dialog("In-Basket");
    NEED(basket);
    CHECK(rows(basket) == 1 && row(basket, 0, "70000,1001 (Vespera)\tWelcome to CompuServe Mail (EasyPlex)"));
    CHECK(click(basket, IDCANCEL));

    std::puts("first sign-on: settings, a wrong password, then the right one");
    desk.menu(GetMail);
    CHECK(desk.notice("Enter your User ID first"));
    HWND settings = desk.dialog("Setup Session Settings");
    NEED(settings);
    enter(settings, 216, "Ann Bell");
    enter(settings, 201, "80000,1");
    CHECK(click(settings, IDOK) && desk.notice("only the digits 0 to 7"));
    enter(settings, 201, " 70000.1001");
    CHECK(click(settings, 414));
    HWND winsock = desk.dialog("WinSock Settings");
    NEED(winsock);
    enter(winsock, 410, "127.0.0.1:99999");
    CHECK(click(winsock, IDOK) && desk.notice("port behind a colon"));
    enter(winsock, 410, host);
    shot("desktop-winsock");
    CHECK(click(winsock, IDOK) && await([&] { return !IsWindow(winsock); }));
    shot("desktop-settings");
    CHECK(click(settings, IDOK));
    HWND password = desk.dialog("Connection");
    NEED(password && GetDlgItem(password, 101));
    enter(password, 101, "nonsense");
    CHECK(click(password, IDOK));
    CHECK(desk.notice("The member number or the password is wrong."));
    CHECK(desk.offers(Connect));

    desk.menu(GetMail);
    password = desk.dialog("Connection");
    NEED(password && GetDlgItem(password, 101));
    SetForegroundWindow(password);
    type("ann-secret"); // The field has the focus from the start.
    CHECK(await([&] { return text(password, 101) == "ann-secret"; }));
    shot("desktop-password");
    press(VK_RETURN);
    HWND queue = desk.dialog("Get New Mail");
    NEED(queue);
    CHECK(desk.pane(1) == "Connected" && desk.pane(2) == "70000,1001");
    CHECK(desk.offers(Disconnect));
    CHECK(rows(queue) == 3 && row(queue, 0, "Lunch at noon?\tBen Carr\t3038"));
    CHECK(text(queue, 261) == "Lunch at noon?" && !click(queue, 203));
    shot("desktop-get-mail");

    std::puts("read a letter and answer it");
    CHECK(click(queue, IDOK));
    HWND read = desk.dialog("Read Mail - Lunch at noon?");
    NEED(read);
    CHECK(text(read, 210) == "70000,1002 (Ben Carr)" && text(read, 280) == "High" && text(read, 244) == "Personal");
    CHECK(has(text(read, 87), "Hi Ann,\r\n\r\nthe caf\xE9 on High Street?\r\n\r\nBen") && has(text(read, 87), "[Attached: MAP.GIF, 3000 bytes"));
    shot("desktop-read-live");
    CHECK(click(read, 228));
    HWND compose = desk.dialog("Create Mail");
    NEED(compose);
    CHECK(text(compose, Subject) == "Re: Lunch at noon?");
    enter(compose, Body, "Yes!\r\nSee you there.");
    shot("desktop-send-now");
    CHECK(click(compose, SendNow) && await([&] { return !IsWindow(compose); }, 15000));
    std::vector<cis::mail::Summary> list;
    cis::MailItem got;
    CHECK(ben.mail_list(list) && list.size() == 1 && ben.mail_read(list[0].number, got));
    CHECK(got.subject == "Re: Lunch at noon?" && got.sender.id == "70000,1001" && got.sender.name == "Ann Bell");
    CHECK(!got.parts.empty() && got.parts[0].bytes == "Yes!\nSee you there.");
    CHECK(click(read, IDOK) && await([&] { return !IsWindow(read); }));

    std::puts("delete one message at the host and copy the rest");
    choose(queue, 1);
    CHECK(row(queue, 1, "Old news\tBen Carr\t17"));
    CHECK(click(queue, 202) && await([&] { return row(queue, 1, "(Deleted) Old news\tBen Carr\t17"); }));
    CHECK(click(queue, 203) && await([&] { return row(queue, 1, "Old news\tBen Carr\t17"); }));
    CHECK(click(queue, 202) && await([&] { return row(queue, 1, "(Deleted) Old news\tBen Carr\t17"); }));
    CHECK(click(queue, 201) && desk.notice("1 message is now in your In-Basket."));
    CHECK(click(queue, IDCANCEL) && desk.notice("Delete 1 message from your mailbox", IDYES));
    CHECK(await([&] { return !IsWindow(queue); }) && server.store().list("70000,1001").size() == 2);
    desk.menu(Inbox);
    basket = desk.dialog("In-Basket");
    NEED(basket);
    CHECK(rows(basket) == 2 && row(basket, 0, "70000,1002 (Ben Carr)\tLunch at noon?") && row(basket, 1, "70000,1002 (Ben Carr)\tA table"));
    shot("desktop-in-basket-live");
    CHECK(click(basket, IDCANCEL) && await([&] { return !IsWindow(basket); }));
    if (pictures) {
        SetForegroundWindow(desk.frame);
        PostMessageA(desk.frame, WM_SYSCOMMAND, SC_KEYMENU, 'f');
        shot("menu-file");
        PostMessageA(desk.frame, WM_CANCELMODE, 0, 0);
        PostMessageA(desk.frame, WM_KEYDOWN, VK_ESCAPE, 0);
        PostMessageA(desk.frame, WM_KEYDOWN, VK_ESCAPE, 0);
        desk.menu(Accounts);
        shot("connection-info");
    }

    std::puts("the Out-Basket, with a recipient nobody knows");
    desk.menu(Write);
    compose = desk.dialog("Create Mail");
    NEED(compose);
    CHECK(click(compose, SendNow) && desk.notice("Choose somebody under Address first."));
    enter(compose, Subject, "For both of you");
    CHECK(click(compose, 271)); // Send as shown
    CHECK(await([&] { return IsWindowVisible(GetDlgItem(compose, 88)) != FALSE; }));
    enter(compose, 88, "x   y\r\n  z");
    CHECK(click(compose, Address));
    HWND people = desk.dialog("Recipient List");
    NEED(people);
    CHECK(rows(people, 245) == 1 && row(people, 0, "70000,1002 (Ben Carr)", 245));
    CHECK(click(people, 204) && await([&] { return rows(people) == 1; }));
    enter(people, 211, "70000,7777");
    SendDlgItemMessageA(people, 213, BM_CLICK, 0, 0); // CC
    CHECK(click(people, 205) && await([&] { return rows(people) == 2; }));
    CHECK(row(people, 1, "CC: 70000,7777"));
    CHECK(click(people, 208) && await([&] { return !IsWindow(people); }));
    CHECK(click(compose, IDOK) && await([&] { return !IsWindow(compose); }));
    desk.menu(Outbox);
    basket = desk.dialog("Out-Basket");
    NEED(basket);
    CHECK(rows(basket) == 1 && row(basket, 0, "70000,1002 (Ben Carr)\tFor both of you"));
    CHECK(click(basket, 208) && desk.notice("CC: 70000,7777"));
    CHECK(await([&] { return rows(basket) == 0; }) && !click(basket, 208) && click(basket, IDCANCEL));
    CHECK(ben.mail_list(list) && list.size() == 2 && ben.mail_read(list[1].number, got));
    CHECK(got.parts[0].type == 4 && got.parts[0].bytes == "x   y\n  z" && got.recipients.size() == 1);

    std::puts("send and receive everything, then disconnect");
    CHECK(ben.mail_send(letter("70000,1001", "One more", "x"), problems));
    desk.menu(SendReceive);
    HWND all = desk.dialog("Send and Receive All Mail");
    NEED(all);
    SendDlgItemMessageA(all, 105, BM_SETCHECK, BST_CHECKED, 0);
    CHECK(click(all, IDOK) && desk.notice("0 messages sent, 1 received."));
    CHECK(desk.pane(1) == "Offline" && desk.offers(Connect));

    std::puts("keys: Ctrl+D disconnects, Esc closes a window");
    desk.menu(Connect); // The password is still known.
    CHECK(await([&] { return desk.pane(1) == "Connected"; }, 15000));
    SetForegroundWindow(desk.frame);
    press('D', VK_CONTROL);
    CHECK(await([&] { return desk.pane(1) == "Offline"; }));
    desk.menu(GetMail);
    queue = desk.dialog("Get New Mail");
    NEED(queue);
    SetForegroundWindow(queue);
    press(VK_ESCAPE);
    CHECK(await([&] { return !IsWindow(queue); }));

    std::puts("the host closes down while Ann reads");
    desk.menu(Inbox);
    basket = desk.dialog("In-Basket");
    NEED(basket);
    server.stop();
    CHECK(await([&] { return desk.pane(1) == "Offline"; }, 15000));
    CHECK(!desk.find("#32770", "Alert")); // Not on top of another window
    CHECK(rows(basket) == 3 && click(basket, IDCANCEL));
    CHECK(desk.notice("The service is closing down."));
    desk.menu(GetMail);
    CHECK(desk.notice("No connection to 127.0.0.1"));

    std::puts("settings survive, the password does not");
    CHECK(PostMessageA(desk.frame, WM_CLOSE, 0, 0) && WaitForSingleObject(desk.process.hProcess, 10000) == WAIT_OBJECT_0);
    char stored[4000]{};
    HKEY opened = nullptr;
    CHECK(RegOpenKeyExA(HKEY_CURRENT_USER, key, 0, KEY_READ, &opened) == ERROR_SUCCESS);
    bool leaked = false;
    std::string user;
    for (DWORD i = 0;; ++i) {
        char name[200]{};
        DWORD name_size = sizeof(name), size = sizeof(stored) - 1;
        if (RegEnumValueA(opened, i, name, &name_size, nullptr, nullptr, reinterpret_cast<BYTE*>(stored), &size) != ERROR_SUCCESS) break;
        const std::string value(stored, size);
        leaked = leaked || has(value, "ann-secret") || has(value, "nonsense");
        if (std::string(name) == "User ID") user = value.c_str();
    }
    RegCloseKey(opened);
    CHECK(!leaked && user == "70000,1001");
}

} // namespace

int main(int argc, char** argv) {
    if (!std::getenv("CIS_PRIVATE_PROFILE")) {
        std::puts("This check changes WinCIM's settings. Start it with tools/check_desktop.sh.");
        return 2;
    }
    pictures = argc > 1 && std::string(argv[1]) == "--pictures";
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    RegDeleteKeyA(HKEY_CURRENT_USER, key);
    check();
    std::printf(failures ? "%d checks failed.\n" : "WinCIM and its host understand each other.\n", failures);
    return failures ? 1 : 0;
}
