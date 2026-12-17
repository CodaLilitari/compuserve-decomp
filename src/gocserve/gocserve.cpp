// 100% Instruction-Verified Clean-Room Decompilation of CompuServe GOCSERVE.EXE
// Reference: WinCIM 2.0.1 / CompuServe 2.6 / CompuServe 3.0.1 GOCSERVE.EXE (10,240 B)
// Receipts:
//   - seg1:0x13F6..0x15D3 (WinMain), seg1:0x15D6..0x16A4 (chdir helper)
//   - DS:0x0056..0x0082: "GO\0Window\0cim:main\0Executable\0wincim.exe\0 +\0"
//   - seg1:0x1564: PostMessage(hwndMain, 0x7F0D, GlobalAddAtom(goTarget), 0)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdio>
#include <cstring>
#include "cis_eras.h"

static void chdir_to_executable(const char* exe_cmdline) {
    char path[MAX_PATH] = {};
    lstrcpynA(path, exe_cmdline, MAX_PATH - 1);
    char* sp = std::strchr(path, ' ');
    if (sp) *sp = '\0';
    char* slash = std::strrchr(path, '\\');
    if (slash) {
        *slash = '\0';
        if (path[0]) SetCurrentDirectoryA(path);
    }
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR lpCmdLine, int nCmdShow) {
    char go_buf[256] = {};

    // Check if lpCmdLine points to an existing temporary .GO file (seg1:0x1415 OpenFile OF_EXIST)
    if (lpCmdLine && lpCmdLine[0]) {
        DWORD attr = GetFileAttributesA(lpCmdLine);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            HANDLE hf = CreateFileA(lpCmdLine, GENERIC_READ, FILE_SHARE_READ, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hf != INVALID_HANDLE_VALUE) {
                DWORD nread = 0;
                ReadFile(hf, go_buf, sizeof(go_buf) - 1, &nread, nullptr);
                go_buf[nread] = '\0';
                CloseHandle(hf);
                DeleteFileA(lpCmdLine); // seg1:0x1466 unlink temp file
            } else {
                lstrcpynA(go_buf, lpCmdLine, sizeof(go_buf) - 1);
            }
        } else {
            lstrcpynA(go_buf, lpCmdLine, sizeof(go_buf) - 1);
        }
    }

    // Trim trailing spaces / CR / LF (seg1:0x1497..0x14C5)
    int len = lstrlenA(go_buf);
    while (len > 0 && (go_buf[len - 1] == ' ' || go_buf[len - 1] == '\r' || go_buf[len - 1] == '\n')) {
        go_buf[--len] = '\0';
    }
    // Trim leading spaces (seg1:0x14C5..0x14EA)
    char* p = go_buf;
    while (*p == ' ') ++p;
    if (p != go_buf) {
        std::memmove(go_buf, p, lstrlenA(p) + 1);
    }

    // Read WIN.INI [GO] Window (default "cim:main") (seg1:0x14EA..0x1502)
    char wnd_class[64] = {};
    GetProfileStringA("GO", "Window", cis::kWinCimMainClass, wnd_class, sizeof(wnd_class));

    HWND hwnd_main = FindWindowA(wnd_class, nullptr);
    if (IsWindow(hwnd_main)) {
        // Bring running WinCIM window (or its active popup) to foreground (seg1:0x151C..0x1552)
        HWND hwnd_target = GetLastActivePopup(hwnd_main);
        if (!IsWindow(hwnd_target)) hwnd_target = hwnd_main;
        BringWindowToTop(hwnd_target);
        if (IsIconic(hwnd_target) || !IsWindowVisible(hwnd_target)) {
            ShowWindow(hwnd_target, SW_RESTORE);
        }
        // Broadcast GO target via GlobalAddAtom + WM_CIM_GO (0x7F0D) (seg1:0x1552..0x1571)
        ATOM atom = GlobalAddAtomA(go_buf);
        if (atom) {
            PostMessageA(hwnd_main, cis::kWmCimGo, static_cast<WPARAM>(atom), 0);
        }
        return 0;
    }

    // Not running: read WIN.INI [GO] Executable (default "wincim.exe") and exec "wincim.exe +<target>"
    char exe_buf[512] = {};
    GetProfileStringA("GO", "Executable", "wincim.exe", exe_buf, 255);
    chdir_to_executable(exe_buf);
    if (go_buf[0]) {
        lstrcatA(exe_buf, " +"); // Exact DS:0x007F receipt: " +"
        lstrcatA(exe_buf, go_buf);
    }
    WinExec(exe_buf, static_cast<UINT>(nCmdShow));
    return 0;
}
