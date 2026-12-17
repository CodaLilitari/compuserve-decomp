// Clean-Room Rebuild of CompuServe 2000 v5.0 csddial.dll (2/2 exact exports)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace { static int g_client_status = 1; }

extern "C" {
int EnsureOnline(void*) { return g_client_status ? 1 : 0; }
int SetClientStatus(int status) { int prev = g_client_status; g_client_status = status; return prev; }
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
}
