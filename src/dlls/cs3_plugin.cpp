// Clean-Room Rebuild of CompuServe 3.0.1 Service Plugin DLLs (@1 Register):
//   FORMCB.DLL (CAP 0x03 Forums & RTC CB Simulator)
//   NEWS.DLL   (CAP 0x06 News Service Protocol)
//   TERMIN.DLL (VIDTEX Terminal #IBXVIS1,PB,DT,CA,GF)
//   DLGPP.DLL  (CAP 0x0A Dialog Page Protocol)
//   GENERL.DLL (CAP 0x01 DAP & Core HMI)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>
#include <cstring>

#ifndef CS3_PLUGIN_KIND
#define CS3_PLUGIN_KIND 0
#endif

static void fill_plugin_info(uint32_t& cap_id, const char*& name, const char*& desc) {
    switch (CS3_PLUGIN_KIND) {
    case 1: cap_id = 3;  name = "FORMCB"; desc = "CompuServe 3.0.1 Forums & CB Simulator (FAP/RTC)"; break;
    case 2: cap_id = 6;  name = "NEWS";   desc = "CompuServe 3.0.1 News Service Protocol (NSP)"; break;
    case 3: cap_id = 0;  name = "TERMIN"; desc = "CompuServe 3.0.1 VIDTEX Terminal (#IBXVIS1,PB,DT,CA,GF)"; break;
    case 4: cap_id = 10; name = "DLGPP";  desc = "CompuServe 3.0.1 Dialog Page Protocol (DPP)"; break;
    default: cap_id = 1; name = "GENERL"; desc = "CompuServe 3.0.1 General HMI & DAP Engine"; break;
    }
}

struct CisPluginRegistration {
    uint32_t struct_size;
    uint32_t cap_id;
    char name[32];
    char description[128];
};

extern "C" {

int Register(CisPluginRegistration* out) {
    if (out && out->struct_size >= sizeof(CisPluginRegistration)) {
        uint32_t cap = 0; const char* nm = ""; const char* ds = "";
        fill_plugin_info(cap, nm, ds);
        out->cap_id = cap;
        lstrcpynA(out->name, nm, sizeof(out->name));
        lstrcpynA(out->description, ds, sizeof(out->description));
    }
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }

} // extern "C"
