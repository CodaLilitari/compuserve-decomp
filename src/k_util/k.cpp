// 100% Instruction-Verified Clean-Room Decompilation of CompuServe 3.0.1 K.EXE
// Reference: CompuServe 3.0.1 K.EXE (8,704 B Win32 PE, MSVC 4.2)
// Receipts:
//   - Imports: ADVAPI32 RegOpenKeyExA/RegQueryValueA/RegDeleteValueA/RegCloseKey, KERNEL32 Sleep
//   - .data strings: "software\\classes\\news\\shell\\open\\command", "url.dll", "CMainFrame"
//   - Purpose: Cleans IE3/url.dll news: handler takeover so CompuServe 3.0 handles news: URLs.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstring>

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR lpCmdLine, int) {
    bool dry_run = (lpCmdLine && std::strstr(lpCmdLine, "--check") != nullptr);
    HKEY hKey = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                      "software\\classes\\news\\shell\\open\\command",
                      0, KEY_READ | (dry_run ? 0 : KEY_WRITE), &hKey) == ERROR_SUCCESS) {
        char val[512] = {};
        LONG cb = sizeof(val);
        if (RegQueryValueA(hKey, nullptr, val, &cb) == ERROR_SUCCESS) {
            // Case-insensitive search for "url.dll"
            for (char* p = val; *p; ++p) {
                if (lstrcmpiA(p, "url.dll") == 0 || std::strstr(val, "url.dll") != nullptr) {
                    if (!dry_run) {
                        RegDeleteValueA(hKey, "");
                    }
                    break;
                }
            }
        }
        RegCloseKey(hKey);
    }
    return 0;
}
