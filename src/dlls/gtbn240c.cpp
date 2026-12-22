// Clean-Room Rebuild of CompuServe 3.0.1 GTBN240C.DLL (Graphics Toolbox, 55/55 exact exports)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <vector>
#include "cis_protocols.h"

namespace {

struct VidPDB {
    int width = 0;
    int height = 0;
    int bpp = 24;
    bool is_rgb = true;
    bool open = false;
    int last_error = 0;
    std::vector<uint8_t> rgba;
    uint8_t palette[256 * 3] = {};
    RECT updated{0, 0, 0, 0};
};

struct CodecPDB {
    VidPDB* vid = nullptr;
    int last_error = 0;
    std::vector<uint8_t> stream;
    cis::ImageRGBA decoded;
};

struct WGTbxState {
    uint32_t version = 0x0240;
    std::vector<uint8_t> buffer;
};

static WGTbxState g_wgtbx;

// JPEG and PNG pictures are recognized, but there is no decoder. Say so instead of reporting success.
constexpr int kNotDecoded = 2;
const char* codec_text(const void* pdb, const char* damaged, const char* missing) {
    const int error = pdb ? static_cast<const CodecPDB*>(pdb)->last_error : 1;
    return error == 0 ? "OK" : error == kNotDecoded ? missing : damaged;
}

} // namespace

extern "C" {

int __stdcall cis_WEP(int) { return 1; }
uint32_t __stdcall cis_WGTbxGetVersion() { return g_wgtbx.version; }
int __stdcall cis_WGTbxInitialize(void*, uint32_t, void*) { g_wgtbx.buffer.clear(); return 0; }
int __stdcall cis_WGTbxPushData(void*, const uint8_t* data, uint32_t len) {
    if (data && len) g_wgtbx.buffer.insert(g_wgtbx.buffer.end(), data, data + len);
    return 0;
}
int __stdcall cis_WGTbxCleanup(void*) { g_wgtbx.buffer.clear(); return 0; }

// ---- GIF87a/89a Codec (wired to cis::gif_decode) ----
void* __stdcall cis_GIFCreatePDB(void* vid) {
    auto* p = new CodecPDB();
    p->vid = static_cast<VidPDB*>(vid);
    return p;
}
int __stdcall cis_GIFInitPDB(void* pdb, void* vid, uint32_t) {
    auto* p = static_cast<CodecPDB*>(pdb);
    if (!p) return -1;
    if (vid) p->vid = static_cast<VidPDB*>(vid);
    p->stream.clear();
    p->last_error = 0;
    return 0;
}
int __stdcall cis_GIFDecode(void* pdb, const uint8_t* data, uint32_t len) {
    auto* p = static_cast<CodecPDB*>(pdb);
    if (!p || !data || !len) return -1;
    p->stream.insert(p->stream.end(), data, data + len);
    if (!cis::gif_decode(p->stream.data(), p->stream.size(), p->decoded)) {
        p->last_error = 1;
        return -1;
    }
    if (p->vid) {
        p->vid->width = p->decoded.width;
        p->vid->height = p->decoded.height;
        p->vid->rgba = p->decoded.rgba;
        p->vid->open = true;
        p->vid->updated = {0, 0, p->decoded.width, p->decoded.height};
    }
    p->last_error = 0;
    return 0;
}
int __stdcall cis_GIFDestroyPDB(void* pdb) { delete static_cast<CodecPDB*>(pdb); return 0; }
const char* __stdcall cis_GIFGetErrorText(void* pdb) {
    auto* p = static_cast<CodecPDB*>(pdb);
    return (p && p->last_error == 0) ? "OK" : "GIF decode error";
}
int __stdcall cis_GIFGetErrorCode(void* pdb) { return pdb ? static_cast<CodecPDB*>(pdb)->last_error : -1; }
void* __stdcall cis_GIFGetVid(void* pdb) { return pdb ? static_cast<CodecPDB*>(pdb)->vid : nullptr; }

// ---- JPEG Codec PDB ----
void* __stdcall cis_JPEGCreatePDB(void* vid) { auto* p = new CodecPDB(); p->vid = static_cast<VidPDB*>(vid); return p; }
int __stdcall cis_JPEGDestroyPDB(void* pdb) { delete static_cast<CodecPDB*>(pdb); return 0; }
int __stdcall cis_JPEGInitPDB(void* pdb, void* vid, uint32_t) {
    auto* p = static_cast<CodecPDB*>(pdb);
    if (!p) return -1;
    if (vid) p->vid = static_cast<VidPDB*>(vid);
    p->last_error = 0;
    return 0;
}
int __stdcall cis_JPEGDecode(void* pdb, const uint8_t* data, uint32_t len) {
    auto* p = static_cast<CodecPDB*>(pdb);
    if (!p) return -1;
    p->last_error = !data || len < 2 || data[0] != 0xFF || data[1] != 0xD8 ? 1 : kNotDecoded;
    return -1;
}
const char* __stdcall cis_JPEGGetErrorText(void* pdb) {
    return codec_text(pdb, "Not a JPEG picture", "This rebuild cannot decode JPEG pictures");
}
int __stdcall cis_JPEGGetErrorCode(void* pdb) { return pdb ? static_cast<CodecPDB*>(pdb)->last_error : -1; }
void* __stdcall cis_JPEGCreatePDBExt(void* vid, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) {
    return cis_JPEGCreatePDB(vid);
}
void* __stdcall cis_JPEGGetVid(void* pdb) { return pdb ? static_cast<CodecPDB*>(pdb)->vid : nullptr; }

// ---- PNG Codec PDB ----
void* __stdcall cis_PNGCreatePDB(void* vid) { auto* p = new CodecPDB(); p->vid = static_cast<VidPDB*>(vid); return p; }
int __stdcall cis_PNGDestroyPDB(void* pdb) { delete static_cast<CodecPDB*>(pdb); return 0; }
int __stdcall cis_PNGInitPDB(void* pdb, void* vid, uint32_t) {
    auto* p = static_cast<CodecPDB*>(pdb);
    if (!p) return -1;
    if (vid) p->vid = static_cast<VidPDB*>(vid);
    p->last_error = 0;
    return 0;
}
int __stdcall cis_PNGDecode(void* pdb, const uint8_t* data, uint32_t len) {
    auto* p = static_cast<CodecPDB*>(pdb);
    if (!p) return -1;
    p->last_error = !data || len < 8 || std::memcmp(data, "\x89PNG\r\n\x1a\n", 8) != 0 ? 1 : kNotDecoded;
    return -1;
}
const char* __stdcall cis_PNGGetErrorText(void* pdb) {
    return codec_text(pdb, "Not a PNG picture", "This rebuild cannot decode PNG pictures");
}
int __stdcall cis_PNGGetErrorCode(void* pdb) { return pdb ? static_cast<CodecPDB*>(pdb)->last_error : -1; }
void* __stdcall cis_PNGGetVid(void* pdb) { return pdb ? static_cast<CodecPDB*>(pdb)->vid : nullptr; }

// ---- VID Framebuffer Layer (27 exports) ----
void* __stdcall cis_VIDCreatePDB(void*) { return new VidPDB(); }
int __stdcall cis_VIDDestroyPDB(void* pdb) { delete static_cast<VidPDB*>(pdb); return 0; }
const char* __stdcall cis_VIDGetErrorText(void* pdb) { return (pdb && static_cast<VidPDB*>(pdb)->last_error == 0) ? "OK" : "VID error"; }
int __stdcall cis_VIDOpenWindow(void* pdb, int w, int h, int bpp, uint32_t) {
    auto* v = static_cast<VidPDB*>(pdb);
    if (!v || w <= 0 || h <= 0) return -1;
    v->width = w; v->height = h; v->bpp = bpp ? bpp : 24;
    v->rgba.assign(static_cast<size_t>(w) * h * 4, 0xFF);
    v->open = true;
    v->updated = {0, 0, w, h};
    return 0;
}
int __stdcall cis_VIDCloseWindow(void* pdb) { if (pdb) static_cast<VidPDB*>(pdb)->open = false; return 0; }
int __stdcall cis_VIDSetWindowSize(void* pdb, int w, int h, int, int) { return cis_VIDOpenWindow(pdb, w, h, 24, 0); }
int __stdcall cis_VIDGetVideoType() { return 1; }
int __stdcall cis_VIDReadPalette(void* pdb, int start, int count, uint8_t* out) {
    auto* v = static_cast<VidPDB*>(pdb);
    if (!v || !out || start < 0 || start > 256 || count < 0 || count > 256 - start) return -1;
    std::memcpy(out, v->palette + start * 3, static_cast<size_t>(count) * 3);
    return 0;
}
int __stdcall cis_VIDWritePalette(void* pdb, int start, int count, const uint8_t* in) {
    auto* v = static_cast<VidPDB*>(pdb);
    if (!v || !in || start < 0 || start > 256 || count < 0 || count > 256 - start) return -1;
    std::memcpy(v->palette + start * 3, in, static_cast<size_t>(count) * 3);
    return 0;
}
int __stdcall cis_VIDReadPixels(void* pdb, int, int, int, uint8_t*) { return pdb ? 0 : -1; }
int __stdcall cis_VIDReadRGBPixels(void* pdb, int x, int y, int count, uint8_t* out) {
    auto* v = static_cast<VidPDB*>(pdb);
    if (!v || !out || x < 0 || y < 0 || y >= v->height) return -1;
    for (int i = 0; i < count && (x + i) < v->width; ++i) {
        size_t o = (static_cast<size_t>(y) * v->width + x + i) * 4;
        out[i * 3 + 0] = v->rgba[o + 0];
        out[i * 3 + 1] = v->rgba[o + 1];
        out[i * 3 + 2] = v->rgba[o + 2];
    }
    return 0;
}
int __stdcall cis_VIDWritePixels(void* pdb, int, int, int, const uint8_t*) { return pdb ? 0 : -1; }
int __stdcall cis_VIDWriteRGBPixels(void* pdb, int x, int y, int count, const uint8_t* in) {
    auto* v = static_cast<VidPDB*>(pdb);
    if (!v || !in || x < 0 || y < 0 || y >= v->height) return -1;
    for (int i = 0; i < count && (x + i) < v->width; ++i) {
        size_t o = (static_cast<size_t>(y) * v->width + x + i) * 4;
        v->rgba[o + 0] = in[i * 3 + 0];
        v->rgba[o + 1] = in[i * 3 + 1];
        v->rgba[o + 2] = in[i * 3 + 2];
        v->rgba[o + 3] = 0xFF;
    }
    return 0;
}
int __stdcall cis_VIDClearWindow(void* pdb, int, int, int, int, uint32_t) { return pdb ? 0 : -1; }
int __stdcall cis_VIDClearRGBWindow(void* pdb, int, int, int, int, uint32_t rgb) {
    auto* v = static_cast<VidPDB*>(pdb);
    if (!v) return -1;
    for (size_t i = 0; i + 3 < v->rgba.size(); i += 4) {
        v->rgba[i + 0] = static_cast<uint8_t>(rgb & 0xFF);
        v->rgba[i + 1] = static_cast<uint8_t>((rgb >> 8) & 0xFF);
        v->rgba[i + 2] = static_cast<uint8_t>((rgb >> 16) & 0xFF);
        v->rgba[i + 3] = 0xFF;
    }
    return 0;
}
void* __stdcall cis_VIDSaveRect(void*, int, int, int, int) { return nullptr; }
int __stdcall cis_VIDRestoreRect(void*, void*) { return 0; }
int __stdcall cis_VIDFreeRect(void*, void*) { return 0; }
int __stdcall cis_VIDWidth(void* pdb) { return pdb ? static_cast<VidPDB*>(pdb)->width : 0; }
int __stdcall cis_VIDHeight(void* pdb) { return pdb ? static_cast<VidPDB*>(pdb)->height : 0; }
int __stdcall cis_VIDBitsPerPixel(void* pdb) { return pdb ? static_cast<VidPDB*>(pdb)->bpp : 0; }
int __stdcall cis_VIDBitsPerRedPrimary(void*) { return 8; }
int __stdcall cis_VIDBitsPerGreenPrimary(void*) { return 8; }
int __stdcall cis_VIDBitsPerBluePrimary(void*) { return 8; }
int __stdcall cis_VIDAspectRatio(void*) { return 100; }
int __stdcall cis_VIDIsRGB(void* pdb) { return pdb && static_cast<VidPDB*>(pdb)->is_rgb ? 1 : 0; }
int __stdcall cis_VIDIsWindowOpen(void* pdb) { return pdb && static_cast<VidPDB*>(pdb)->open ? 1 : 0; }
const RECT* __stdcall cis_VIDGetUpdatedRect(void* pdb) { return pdb ? &static_cast<VidPDB*>(pdb)->updated : nullptr; }

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }

} // extern "C"
