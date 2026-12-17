// Clean-Room Rebuild of CompuServe 2000 v5.0 iwengx32.dll (2/2 exact exports)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

extern "C" {
int IwEngInit(void*) { return 1; }
BOOL __stdcall cis_iweng_DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID p) { return cis_iweng_DllMain(h, r, p); }
}
