// Clean-Room Rebuild of CompuServe 2000 v5.0 sysres.dll (1/1 exact export)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

extern "C" {
unsigned int GetResources(unsigned int) { return 85; }
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
}
