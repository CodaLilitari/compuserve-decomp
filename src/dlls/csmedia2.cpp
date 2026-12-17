// Clean-Room Rebuild of CompuServe 3.0.1 CSMEDIA2.DLL (20/20 exact exports)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {
struct CsMediaPDB {
    int status = 0;
    int last_err = 0;
    uint32_t sample_rate = 11025;
    uint16_t channels = 1;
    uint16_t bits = 8;
    std::vector<uint8_t> data;
};
} // namespace

extern "C" {

int CsMediaAbort(void* pdb) { if (pdb) static_cast<CsMediaPDB*>(pdb)->status = 0; return 0; }
int CsMediaAddCallback(void*, void*, void*) { return 0; }
int CsMediaControl(void* pdb, int cmd) { if (pdb) static_cast<CsMediaPDB*>(pdb)->status = cmd; return 0; }
int CsMediaConvertFile(void*, const char*, const char*) { return 0; }
void* CsMediaCreatePDB() { return new CsMediaPDB(); }
int CsMediaDestroyPDB(void* pdb) { delete static_cast<CsMediaPDB*>(pdb); return 0; }
const char* CsMediaGetErrorText(void* pdb) { return (pdb && static_cast<CsMediaPDB*>(pdb)->last_err == 0) ? "OK" : "Media error"; }
int CsMediaGetSetParam(void*, int, void*, int) { return 0; }
int CsMediaGetSndFmtCount() { return 2; }
int CsMediaGetSndFmtDesc(int idx, char* out, int max_len) {
    if (!out || max_len <= 0) return -1;
    lstrcpynA(out, idx == 0 ? "PCM 11kHz 8-bit Mono" : "Xing Low-Bitrate Audio", max_len);
    return 0;
}
int CsMediaGetSndFmtInfo(void* pdb, uint32_t* rate, uint16_t* ch, uint16_t* bits) {
    auto* p = static_cast<CsMediaPDB*>(pdb);
    if (!p) return -1;
    if (rate) *rate = p->sample_rate;
    if (ch) *ch = p->channels;
    if (bits) *bits = p->bits;
    return 0;
}
int CsMediaGetStatus(void* pdb) { return pdb ? static_cast<CsMediaPDB*>(pdb)->status : -1; }
uint32_t CsMediaGetVersion() { return 0x0200; }
int CsMediaIdentify(const uint8_t* data, uint32_t len) {
    if (!data || len < 4) return 0;
    if (std::memcmp(data, "RIFF", 4) == 0) return 1;
    if (std::memcmp(data, "MThd", 4) == 0) return 2;
    return 0;
}
int CsMediaLoad(void* pdb, const char*) { return pdb ? 0 : -1; }
int CsMediaOpen(void* pdb, const char*) { return pdb ? 0 : -1; }
int CsMediaPull(void* pdb, uint8_t* dst, uint32_t max_len) {
    auto* p = static_cast<CsMediaPDB*>(pdb);
    if (!p || !dst) return 0;
    uint32_t n = static_cast<uint32_t>(p->data.size()) < max_len ? static_cast<uint32_t>(p->data.size()) : max_len;
    if (n) std::memcpy(dst, p->data.data(), n);
    return static_cast<int>(n);
}
int CsMediaPush(void* pdb, const uint8_t* src, uint32_t len) {
    auto* p = static_cast<CsMediaPDB*>(pdb);
    if (!p || !src) return -1;
    p->data.insert(p->data.end(), src, src + len);
    return static_cast<int>(len);
}
int CsMediaRender(void* pdb) { return pdb ? 0 : -1; }
int CsMediaSetSndFmtInfo(void* pdb, uint32_t rate, uint16_t ch, uint16_t bits) {
    auto* p = static_cast<CsMediaPDB*>(pdb);
    if (!p) return -1;
    p->sample_rate = rate; p->channels = ch; p->bits = bits;
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }

} // extern "C"
