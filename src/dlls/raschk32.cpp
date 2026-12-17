// Clean-Room Rebuild of CompuServe 3.0.1 RASCHK32.DLL (2/2 exact exports)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

extern "C" {
int SIOWinsock16InUse() { return 0; }
int raschk_ThunkData32() { return 1; }
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
}
