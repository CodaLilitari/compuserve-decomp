#include "cis_protocols.h"
#include "cis_eras.h"
#include <algorithm>
#include <cstring>

namespace cis {

// ============================================================================
// 1. CABINET.DAT / AKEYS.DAT ("CIM KEYFILE\x1a")
// Verified byte-for-byte against retail WinCIM 2.0.1 FCABINET.LIB:
//   0x00..0x0B: "CIM KEYFILE\x1a" (12 bytes)
//   0x0C..0x0F: uint32_le flags (0)
//   0x10..0x13: int32_le free_head (-1 = 0xFFFFFFFF)
//   0x14+     : fixed 30-byte records: char name[11], char dir_name[11], uint8_t reserved[8]
// ============================================================================
static uint32_t rd_u32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
static void wr_u32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
}

bool cabinet_parse(const uint8_t* data, size_t len, CabinetFile& out) {
    if (!data || len < kCabinetHeaderSize) return false;
    if (std::memcmp(data, kCabinetMagic, kCabinetMagicLen) != 0) return false;
    out.flags = rd_u32(data + 12);
    out.free_head = static_cast<int32_t>(rd_u32(data + 16));
    out.folders.clear();
    size_t pos = kCabinetHeaderSize;
    while (pos + kCabinetFolderRecordSize <= len) {
        CabinetFolder f;
        char nbuf[12] = {}, dbuf[12] = {};
        std::memcpy(nbuf, data + pos, 11);
        std::memcpy(dbuf, data + pos + 11, 11);
        f.name = nbuf;
        f.dir_name = dbuf;
        std::memcpy(f.reserved.data(), data + pos + 22, f.reserved.size());
        out.folders.push_back(std::move(f)); // Deleted records stay, so the others keep their places.
        pos += kCabinetFolderRecordSize;
    }
    return true;
}

std::vector<uint8_t> cabinet_serialize(const CabinetFile& cab) {
    std::vector<uint8_t> out;
    out.reserve(kCabinetHeaderSize + cab.folders.size() * kCabinetFolderRecordSize);
    out.insert(out.end(), kCabinetMagic, kCabinetMagic + kCabinetMagicLen);
    wr_u32(out, cab.flags);
    wr_u32(out, static_cast<uint32_t>(cab.free_head));
    for (const auto& f : cab.folders) {
        uint8_t rec[kCabinetFolderRecordSize] = {};
        std::memcpy(rec, f.name.data(), std::min<size_t>(10, f.name.size()));
        std::memcpy(rec + 11, f.dir_name.data(), std::min<size_t>(10, f.dir_name.size()));
        std::memcpy(rec + 22, f.reserved.data(), f.reserved.size());
        out.insert(out.end(), rec, rec + kCabinetFolderRecordSize);
    }
    return out;
}

// ============================================================================
// 2. FAVORITE.DAT (Verified byte-for-byte against retail WinCIM 2.0.1, 442 B)
//   0x00: uint8_t version (0x02)
//   0x01: uint16_le count
//   Per entry: uint8_t flags, uint8_t title_len, char title[], uint16_le icon_id, uint8_t svc_len, char svc[]
// ============================================================================
bool favorites_parse(const uint8_t* data, size_t len, std::vector<FavoriteEntry>& out) {
    if (!data || len < 3 || data[0] != 2) return false;
    uint16_t count = static_cast<uint16_t>(data[1] | (static_cast<uint16_t>(data[2]) << 8));
    size_t pos = 3;
    out.clear();
    out.reserve(count);
    for (uint16_t i = 0; i < count; ++i) {
        if (pos + 2 > len) return false;
        FavoriteEntry e;
        e.flags = data[pos++];
        uint8_t tlen = data[pos++];
        if (pos + tlen + 3 > len) return false;
        e.title.assign(reinterpret_cast<const char*>(data + pos), tlen);
        pos += tlen;
        e.icon_id = static_cast<uint16_t>(data[pos] | (static_cast<uint16_t>(data[pos + 1]) << 8));
        pos += 2;
        uint8_t slen = data[pos++];
        if (pos + slen > len) return false;
        e.service.assign(reinterpret_cast<const char*>(data + pos), slen);
        pos += slen;
        out.push_back(std::move(e));
    }
    return true;
}

std::vector<uint8_t> favorites_serialize(const std::vector<FavoriteEntry>& entries) {
    std::vector<uint8_t> out;
    out.push_back(2);
    uint16_t cnt = static_cast<uint16_t>(entries.size());
    out.push_back(static_cast<uint8_t>(cnt & 0xFFu));
    out.push_back(static_cast<uint8_t>((cnt >> 8) & 0xFFu));
    for (const auto& e : entries) {
        out.push_back(e.flags);
        uint8_t tlen = static_cast<uint8_t>(std::min<size_t>(255, e.title.size()));
        out.push_back(tlen);
        out.insert(out.end(), e.title.begin(), e.title.begin() + tlen);
        out.push_back(static_cast<uint8_t>(e.icon_id & 0xFFu));
        out.push_back(static_cast<uint8_t>((e.icon_id >> 8) & 0xFFu));
        uint8_t slen = static_cast<uint8_t>(std::min<size_t>(255, e.service.size()));
        out.push_back(slen);
        out.insert(out.end(), e.service.begin(), e.service.begin() + slen);
    }
    return out;
}

// ============================================================================
// 3. QUOTES.DAT (Verified byte-for-byte against retail WinCIM 2.0.1, 6 B)
//   0x00: uint8_t version (0x01)
//   0x01: uint8_t count
//   Per entry: uint8_t len, char ticker[]
// ============================================================================
bool quotes_parse(const uint8_t* data, size_t len, std::vector<std::string>& out) {
    if (!data || len < 2 || data[0] != 1) return false;
    uint8_t cnt = data[1];
    size_t pos = 2;
    out.clear();
    for (uint8_t i = 0; i < cnt; ++i) {
        if (pos >= len) return false;
        uint8_t slen = data[pos++];
        if (pos + slen > len) return false;
        out.emplace_back(reinterpret_cast<const char*>(data + pos), slen);
        pos += slen;
    }
    return true;
}

std::vector<uint8_t> quotes_serialize(const std::vector<std::string>& tickers) {
    std::vector<uint8_t> out;
    out.push_back(1);
    uint8_t cnt = static_cast<uint8_t>(std::min<size_t>(255, tickers.size()));
    out.push_back(cnt);
    for (uint8_t i = 0; i < cnt; ++i) {
        uint8_t slen = static_cast<uint8_t>(std::min<size_t>(255, tickers[i].size()));
        out.push_back(slen);
        out.insert(out.end(), tickers[i].begin(), tickers[i].begin() + slen);
    }
    return out;
}

} // namespace cis
