// Clean-Room Rebuild of CompuServe 3.0.1 FCFOLD32.DLL (Filing Cabinet Folders, 10/10 exact exports)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "cis_protocols.h"

namespace {
struct FolderEntry {
    uint32_t id = 0;
    std::string name;
};
struct FcfSession {
    std::vector<FolderEntry> folders;
    size_t cursor = 0;
    uint32_t next_id = 1;
};
} // namespace

extern "C" {

void* FCF_Connect(const char*) {
    auto* s = new FcfSession();
    s->folders.push_back({s->next_id++, "GENERAL"});
    s->folders.push_back({s->next_id++, "INBOX"});
    s->folders.push_back({s->next_id++, "FORUMS"});
    return s;
}

int FCF_Disconnect(void* handle) {
    delete static_cast<FcfSession*>(handle);
    return 0;
}

int FCF_Add_Folder(void* handle, const char* name, uint32_t* out_id) {
    auto* s = static_cast<FcfSession*>(handle);
    if (!s || !name) return -1;
    uint32_t id = s->next_id++;
    s->folders.push_back({id, name});
    if (out_id) *out_id = id;
    return 0;
}

int FCF_Add_Folder_Id(void* handle, uint32_t id, const char* name) {
    auto* s = static_cast<FcfSession*>(handle);
    if (!s || !name) return -1;
    s->folders.push_back({id, name});
    if (id >= s->next_id) s->next_id = id + 1;
    return 0;
}

int FCF_Delete_Folder(void* handle, uint32_t id) {
    auto* s = static_cast<FcfSession*>(handle);
    if (!s) return -1;
    for (auto it = s->folders.begin(); it != s->folders.end(); ++it) {
        if (it->id == id) { s->folders.erase(it); return 0; }
    }
    return -1;
}

int FCF_Find_Id(void* handle, uint32_t id, char* out_name, int max_len) {
    auto* s = static_cast<FcfSession*>(handle);
    if (!s) return -1;
    for (const auto& f : s->folders) {
        if (f.id == id) {
            if (out_name && max_len > 0) lstrcpynA(out_name, f.name.c_str(), max_len);
            return 0;
        }
    }
    return -1;
}

int FCF_Find_Name(void* handle, const char* name, uint32_t* out_id) {
    auto* s = static_cast<FcfSession*>(handle);
    if (!s || !name) return -1;
    for (const auto& f : s->folders) {
        if (lstrcmpiA(f.name.c_str(), name) == 0) {
            if (out_id) *out_id = f.id;
            return 0;
        }
    }
    return -1;
}

int FCF_Get_First_Folder(void* handle, uint32_t* out_id, char* out_name, int max_len) {
    auto* s = static_cast<FcfSession*>(handle);
    if (!s || s->folders.empty()) return -1;
    s->cursor = 0;
    if (out_id) *out_id = s->folders[0].id;
    if (out_name && max_len > 0) lstrcpynA(out_name, s->folders[0].name.c_str(), max_len);
    s->cursor = 1;
    return 0;
}

int FCF_Get_Next_Folder(void* handle, uint32_t* out_id, char* out_name, int max_len) {
    auto* s = static_cast<FcfSession*>(handle);
    if (!s || s->cursor >= s->folders.size()) return -1;
    const auto& f = s->folders[s->cursor++];
    if (out_id) *out_id = f.id;
    if (out_name && max_len > 0) lstrcpynA(out_name, f.name.c_str(), max_len);
    return 0;
}

int FCF_Rename_Folder(void* handle, uint32_t id, const char* new_name) {
    auto* s = static_cast<FcfSession*>(handle);
    if (!s || !new_name) return -1;
    for (auto& f : s->folders) {
        if (f.id == id) { f.name = new_name; return 0; }
    }
    return -1;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }

} // extern "C"
