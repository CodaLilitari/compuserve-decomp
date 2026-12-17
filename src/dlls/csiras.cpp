// Clean-Room Rebuild of CompuServe 3.0.1 CSIRAS.DLL (9/9 exact exports @2..@10)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstring>
#include <map>
#include <string>

namespace {
static std::map<std::string, std::string> g_entries = {
    { "CompuServe", "Gateway.CompuServe.com:4144" },
    { "CompuServe Localhost", "127.0.0.1:4144" },
};
static bool g_ras_inited = false;
} // namespace

extern "C" {

int InitRASFunctions() { g_ras_inited = true; return 1; }
int ValidateEntryName(const char* name) { return (name && name[0] && lstrlenA(name) < 256) ? 0 : 1; }
int RenameEntry(const char* old_name, const char* new_name) {
    if (!old_name || !new_name) return -1;
    auto it = g_entries.find(old_name);
    if (it == g_entries.end()) return -1;
    g_entries[new_name] = it->second;
    g_entries.erase(it);
    return 0;
}
int DeleteEntry(const char* name) { return (name && g_entries.erase(name) > 0) ? 0 : -1; }
int GetEntryProperties(const char* name, char* out_buf, int max_len) {
    if (!name) return -1;
    auto it = g_entries.find(name);
    if (it == g_entries.end()) return -1;
    if (out_buf && max_len > 0) lstrcpynA(out_buf, it->second.c_str(), max_len);
    return 0;
}
int SetEntryProperties(const char* name, const char* props) {
    if (!name || !props) return -1;
    g_entries[name] = props;
    return 0;
}
int GetCountryInfo(int country_id, char* out_name, int max_len) {
    if (out_name && max_len > 0) lstrcpynA(out_name, country_id == 1 ? "United States" : "International", max_len);
    return 0;
}
int EnumDevices(char* out_buf, int max_len) {
    if (out_buf && max_len > 0) lstrcpynA(out_buf, "CompuServe Winsock TCP/IP Gateway", max_len);
    return 1;
}
int SetEntry(const char* name, const char* target) { return SetEntryProperties(name, target ? target : ""); }

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }

} // extern "C"
