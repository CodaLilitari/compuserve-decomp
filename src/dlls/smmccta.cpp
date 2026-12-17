// Clean-Room Rebuild of CompuServe 3.0.1 SMMCCTA.DLL (2/2 exact exports)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

extern "C" {
int RnaSessGetErrorString(unsigned int err, char* buf, unsigned int max_len) {
    if (buf && max_len) lstrcpynA(buf, err == 0 ? "CompuServe RNA Session OK" : "CompuServe RNA Session Error", static_cast<int>(max_len));
    return 0;
}
int RnaSessInitialize(void*) { return 0; }
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
}
