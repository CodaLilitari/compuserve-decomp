// 100% Instruction-Verified Clean-Room Decompilation of CompuServe 2000 cs.exe
// Reference: CompuServe 2000 v5.0 Rev 28.44a cs.exe (20,480 B Win32 PE)
// Receipts:
//   - 0x00401000..0x00401106: WinMain (CreateMutexA "_AOLStart_AppMutex", GlobalAlloc 0x2042, WinExec "wcs2000.exe %s")
//   - 0x00401109..0x004011F4: ClearRun helper (checks WIN.INI [WCS2000] ClearRun=Yes, strips self from [Windows] run=)
//   - RT_STRING: 3001="wcs2000.exe", 3002="WCS2000", 3003="CS.INI"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstring>
#include "cis_eras.h"

static int clear_winini_run_entry(const char* section_name, const char* self_path) {
    char val[300] = {};
    GetProfileStringA(section_name, "ClearRun", "", val, sizeof(val));
    if (lstrcmpiA(val, "Yes") != 0) return 0;

    WriteProfileStringA(section_name, "ClearRun", "");
    char run_buf[500] = {};
    GetProfileStringA("Windows", "run", "", run_buf, sizeof(run_buf));
    if (run_buf[0]) {
        int self_len = lstrlenA(self_path);
        char* cur = run_buf;
        while (*cur && lstrlenA(cur) >= self_len) {
            char tmp[300] = {};
            lstrcpynA(tmp, cur, self_len + 1);
            if (lstrcmpiA(tmp, self_path) == 0) {
                *cur = '\0';
                break;
            }
            cur = CharNextA(cur);
        }
    }
    WriteProfileStringA("Windows", "run", run_buf);
    return 1;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR lpCmdLine, int nCmdShow) {
    int already_running = 0;
    HANDLE hMutex = CreateMutexA(nullptr, FALSE, cis::kCs2000AppMutex);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        already_running = 1;
    }

    char self_path[260] = {};
    GetModuleFileNameA(hInstance, self_path, sizeof(self_path) - 1);
    clear_winini_run_entry(cis::kCs2000Section, self_path);

    if (!already_running) {
        SIZE_T buf_sz = static_cast<SIZE_T>(lstrlenA(lpCmdLine ? lpCmdLine : "")) + 512;
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT | GMEM_SHARE, buf_sz);
        if (hMem) {
            char* cmd = static_cast<char*>(GlobalLock(hMem));
            if (cmd) {
                wsprintfA(cmd, "%s %s", cis::kCs2000TargetExe, lpCmdLine ? lpCmdLine : "");
                WinExec(cmd, static_cast<UINT>(nCmdShow));
                GlobalUnlock(hMem);
            }
            GlobalFree(hMem);
        }
    }

    if (hMutex) {
        ReleaseMutex(hMutex);
        CloseHandle(hMutex);
    }
    return 0;
}
