// Clean-Room Rebuild of CompuServe 2000 v5.0 dragman.dll (27/27 exact exports)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

namespace {
struct Flavor {
    uint32_t type = 0;
    uint32_t flags = 0;
    std::vector<uint8_t> data;
};
struct DragItem {
    uint32_t ref = 0;
    RECT bounds{0, 0, 0, 0};
    std::vector<Flavor> flavors;
};
struct DragSession {
    uint32_t attrs = 0;
    POINT mouse{0, 0};
    POINT origin{0, 0};
    int16_t modifiers = 0;
    std::vector<DragItem> items;
};
static std::map<HWND, void*> g_track_handlers;
static std::map<HWND, void*> g_recv_handlers;
} // namespace

extern "C" {

int NewDrag(void** out_drag) {
    if (!out_drag) return -1;
    *out_drag = new DragSession();
    return 0;
}
int DisposeDrag(void* drag) { delete static_cast<DragSession*>(drag); return 0; }

int AddDragItemFlavor(void* drag, uint32_t item_ref, uint32_t flavor_type, const void* data, uint32_t sz, uint32_t flags) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d) return -1;
    DragItem* item = nullptr;
    for (auto& it : d->items) if (it.ref == item_ref) { item = &it; break; }
    if (!item) { d->items.push_back({item_ref, {0,0,0,0}, {}}); item = &d->items.back(); }
    Flavor fl{flavor_type, flags, {}};
    if (data && sz) fl.data.assign(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + sz);
    item->flavors.push_back(std::move(fl));
    return 0;
}

int CountDragItems(void* drag, uint16_t* out_count) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d || !out_count) return -1;
    *out_count = static_cast<uint16_t>(d->items.size());
    return 0;
}

int CountDragItemFlavors(void* drag, uint32_t item_ref, uint16_t* out_count) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d || !out_count) return -1;
    for (const auto& it : d->items) {
        if (it.ref == item_ref) { *out_count = static_cast<uint16_t>(it.flavors.size()); return 0; }
    }
    *out_count = 0;
    return -1;
}

int GetDragAttributes(void* drag, uint32_t* out_attrs) {
    if (!drag || !out_attrs) return -1;
    *out_attrs = static_cast<DragSession*>(drag)->attrs;
    return 0;
}
int GetDragInfo(void* drag, void* out_info) { return (drag && out_info) ? 0 : -1; }
int GetDragItemBounds(void* drag, uint32_t item_ref, RECT* out_rc) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d || !out_rc) return -1;
    for (const auto& it : d->items) if (it.ref == item_ref) { *out_rc = it.bounds; return 0; }
    return -1;
}
int GetDragItemReferenceNumber(void* drag, uint16_t index, uint32_t* out_ref) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d || !out_ref || index == 0 || index > d->items.size()) return -1;
    *out_ref = d->items[index - 1].ref;
    return 0;
}
int GetDragModifiers(void* drag, int16_t* cur, int16_t* down, int16_t* up) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d) return -1;
    if (cur) *cur = d->modifiers;
    if (down) *down = d->modifiers;
    if (up) *up = 0;
    return 0;
}
int GetDragMouse(void* drag, POINT* mouse, POINT* pinned) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d) return -1;
    if (mouse) *mouse = d->mouse;
    if (pinned) *pinned = d->mouse;
    return 0;
}
int GetDragOrigin(void* drag, POINT* origin) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d || !origin) return -1;
    *origin = d->origin;
    return 0;
}
int GetFlavorData(void* drag, uint32_t item_ref, uint32_t flavor_type, void* dst, uint32_t* io_sz, uint32_t off) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d || !io_sz) return -1;
    for (const auto& it : d->items) {
        if (it.ref != item_ref) continue;
        for (const auto& fl : it.flavors) {
            if (fl.type == flavor_type) {
                if (off >= fl.data.size()) { *io_sz = 0; return 0; }
                uint32_t avail = static_cast<uint32_t>(fl.data.size() - off);
                uint32_t n = avail < *io_sz ? avail : *io_sz;
                if (dst && n) std::memcpy(dst, fl.data.data() + off, n);
                *io_sz = n;
                return 0;
            }
        }
    }
    return -1;
}
int GetFlavorDataSize(void* drag, uint32_t item_ref, uint32_t flavor_type, uint32_t* out_sz) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d || !out_sz) return -1;
    for (const auto& it : d->items) {
        if (it.ref != item_ref) continue;
        for (const auto& fl : it.flavors) if (fl.type == flavor_type) { *out_sz = static_cast<uint32_t>(fl.data.size()); return 0; }
    }
    return -1;
}
int GetFlavorFlags(void* drag, uint32_t item_ref, uint32_t flavor_type, uint32_t* out_flags) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d || !out_flags) return -1;
    for (const auto& it : d->items) {
        if (it.ref != item_ref) continue;
        for (const auto& fl : it.flavors) if (fl.type == flavor_type) { *out_flags = fl.flags; return 0; }
    }
    return -1;
}
int GetFlavorType(void* drag, uint32_t item_ref, uint16_t index, uint32_t* out_type) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d || !out_type) return -1;
    for (const auto& it : d->items) {
        if (it.ref == item_ref && index > 0 && index <= it.flavors.size()) { *out_type = it.flavors[index - 1].type; return 0; }
    }
    return -1;
}
int InstallReceiveHandler(void* fn, HWND hwnd, void*) { g_recv_handlers[hwnd] = fn; return 0; }
int InstallTrackingHandler(void* fn, HWND hwnd, void*) { g_track_handlers[hwnd] = fn; return 0; }
int RemoveReceiveHandler(void*, HWND hwnd) { g_recv_handlers.erase(hwnd); return 0; }
int RemoveTrackingHandler(void*, HWND hwnd) { g_track_handlers.erase(hwnd); return 0; }
int SetDragDrawingProc(void*, void*, void*) { return 0; }
int SetDragInputProc(void*, void*, void*) { return 0; }
int SetDragItemBounds(void* drag, uint32_t item_ref, const RECT* rc) {
    auto* d = static_cast<DragSession*>(drag);
    if (!d || !rc) return -1;
    for (auto& it : d->items) if (it.ref == item_ref) { it.bounds = *rc; return 0; }
    return -1;
}
int SetDragItemFlavorData(void* drag, uint32_t item_ref, uint32_t flavor_type, const void* data, uint32_t sz, uint32_t) {
    return AddDragItemFlavor(drag, item_ref, flavor_type, data, sz, 0);
}
int SetDragMouse(void* drag, POINT pt) { if (drag) static_cast<DragSession*>(drag)->mouse = pt; return 0; }
int SetDragSendProc(void*, void*, void*) { return 0; }
int TrackDrag(void* drag, void*, void*) { return drag ? 0 : -1; }

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }

} // extern "C"
