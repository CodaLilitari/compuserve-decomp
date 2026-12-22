#include "cis_protocols.h"

namespace cis {

// Exact 256-entry CRC-16-CCITT (poly 0x1021, MSB-first) matching CCTC230.DLL seg46:0044
static uint16_t crc16_msb_entry(uint8_t idx) {
    uint16_t c = static_cast<uint16_t>(idx) << 8;
    for (int b = 0; b < 8; ++b) {
        c = (c & 0x8000u) ? static_cast<uint16_t>((c << 1) ^ 0x1021u) : static_cast<uint16_t>(c << 1);
    }
    return c;
}

// Exact 256-entry reflected CRC-16-CCITT (poly 0x8408, LSB-first) matching CCTC230.DLL seg46:0244
static uint16_t crc16_refl_entry(uint8_t idx) {
    uint16_t c = idx;
    for (int b = 0; b < 8; ++b) {
        c = (c & 1u) ? static_cast<uint16_t>((c >> 1) ^ 0x8408u) : static_cast<uint16_t>(c >> 1);
    }
    return c;
}

uint8_t bplus_checksum8(const uint8_t* data, size_t len, uint8_t seed) {
    // Matches CCTC230.DLL seg15:0084 bit-for-bit:
    //   chk = (chk << 1); if (chk > 0xFF) chk = (chk & 0xFF) + 1;
    //   chk += byte;      if (chk > 0xFF) chk = (chk & 0xFF) + 1;
    uint16_t chk = seed;
    for (size_t i = 0; i < len; ++i) {
        chk <<= 1;
        if (chk > 0xFFu) chk = (chk & 0xFFu) + 1u;
        chk += data[i];
        if (chk > 0xFFu) chk = (chk & 0xFFu) + 1u;
    }
    return static_cast<uint8_t>(chk & 0xFFu);
}

uint16_t bplus_crc16_msb(const uint8_t* data, size_t len, uint16_t seed) {
    // Matches CCTC230.DLL seg15:0106 bit-for-bit
    uint16_t crc = seed;
    for (size_t i = 0; i < len; ++i) {
        uint8_t idx = static_cast<uint8_t>((crc >> 8) ^ data[i]);
        crc = static_cast<uint16_t>((crc << 8) ^ crc16_msb_entry(idx));
    }
    return crc;
}

uint16_t bplus_crc16_refl(const uint8_t* data, size_t len, uint16_t seed) {
    // Matches CCTC230.DLL seg15:0184 bit-for-bit
    uint16_t crc = seed;
    for (size_t i = 0; i < len; ++i) {
        uint8_t idx = static_cast<uint8_t>((crc ^ data[i]) & 0xFFu);
        crc = static_cast<uint16_t>((crc >> 8) ^ crc16_refl_entry(idx));
    }
    return crc;
}

static bool needs_dle_quote(uint8_t b) {
    // Standard CompuServe B+ default quoting mask: control chars 0x00..0x1F and high-bit mirrors 0x80..0x9F
    // Critically includes ETX(0x03), ENQ(0x05), DLE(0x10), XON(0x11), XOFF(0x13), NAK(0x15).
    return (b < 0x20u) || (b >= 0x80u && b < 0xA0u);
}

// CompuServe B+ spec quotes 0x00..0x1F as DLE + (b + 0x40) [0x40..0x5F]
// and 0x80..0x9F as DLE + ((b & 0x1F) + 0x60) [0x60..0x7F], cleanly disjoint.
static void emit_bplus_byte(std::vector<uint8_t>& out, uint8_t b) {
    if (b < 0x20u) {
        out.push_back(kBPlusDLE);
        out.push_back(static_cast<uint8_t>(b + 0x40u));
    } else if (b >= 0x80u && b < 0xA0u) {
        out.push_back(kBPlusDLE);
        out.push_back(static_cast<uint8_t>((b & 0x1Fu) + 0x60u));
    } else {
        out.push_back(b);
    }
}

static bool decode_dle_escaped(uint8_t esc, uint8_t& out) {
    if (esc >= 0x40u && esc < 0x60u) {
        out = static_cast<uint8_t>(esc - 0x40u);
        return true;
    }
    if (esc >= 0x60u && esc < 0x80u) {
        out = static_cast<uint8_t>((esc - 0x60u) | 0x80u);
        return true;
    }
    return false;
}

std::vector<uint8_t> bplus_make_enq_response(uint8_t seq, bool extended) {
    // Verified in CCTC230.DLL BPSEENENQ (seg15:0AF6):
    //   if extended: DLE '+' '+'
    //   always:      DLE ('0' + (seq % 10))
    std::vector<uint8_t> out;
    if (extended) {
        out.push_back(kBPlusDLE);
        out.push_back('+');
        out.push_back('+');
    }
    out.push_back(kBPlusDLE);
    out.push_back(static_cast<uint8_t>('0' + (seq % 10)));
    return out;
}

std::vector<uint8_t> bplus_make_ack(uint8_t seq, ChecksumMode mode) {
    std::vector<uint8_t> out{ kBPlusDLE, static_cast<uint8_t>('0' + (seq % 10)) };
    if (mode == ChecksumMode::Crc16CcittRefl) out.push_back(kBPlusRS);
    return out;
}

std::vector<uint8_t> bplus_encode_frame(const BPlusFrame& frame) {
    uint8_t seq_ch = static_cast<uint8_t>('0' + (frame.seq % 10));

    // Checksum/CRC covers: seq_ch, unquoted payload bytes, and trailing ETX
    std::vector<uint8_t> check_input;
    check_input.reserve(frame.payload.size() + 2);
    check_input.push_back(seq_ch);
    check_input.insert(check_input.end(), frame.payload.begin(), frame.payload.end());
    check_input.push_back(kBPlusETX);

    std::vector<uint8_t> wire;
    wire.reserve(frame.payload.size() * 2 + 12);
    wire.push_back(kBPlusDLE);
    wire.push_back('B');
    wire.push_back(seq_ch);
    for (uint8_t b : frame.payload) {
        if (needs_dle_quote(b)) emit_bplus_byte(wire, b);
        else wire.push_back(b);
    }
    wire.push_back(kBPlusETX);

    if (frame.mode == ChecksumMode::ClassicB8Bit) {
        uint8_t chk = bplus_checksum8(check_input.data(), check_input.size(), 0x00);
        emit_bplus_byte(wire, chk);
    } else if (frame.mode == ChecksumMode::Crc16CcittMsb) {
        uint16_t crc = bplus_crc16_msb(check_input.data(), check_input.size(), 0xFFFF);
        emit_bplus_byte(wire, static_cast<uint8_t>(crc >> 8));
        emit_bplus_byte(wire, static_cast<uint8_t>(crc & 0xFF));
    } else {
        uint16_t crc = bplus_crc16_refl(check_input.data(), check_input.size(), 0xFFFF);
        // seg15:01C6 sends the complement, low byte first, and a record separator behind it
        crc = static_cast<uint16_t>(~crc);
        emit_bplus_byte(wire, static_cast<uint8_t>(crc & 0xFF));
        emit_bplus_byte(wire, static_cast<uint8_t>(crc >> 8));
        wire.push_back(kBPlusRS);
    }
    return wire;
}

static bool read_wire_byte(const uint8_t* wire, size_t len, size_t& pos, uint8_t& out) {
    if (pos >= len) return false;
    uint8_t b = wire[pos++];
    if (b == kBPlusDLE) {
        if (pos >= len) return false;
        return decode_dle_escaped(wire[pos++], out);
    }
    out = b;
    return true;
}

bool bplus_decode_frame(const uint8_t* wire, size_t len, BPlusFrame& out, size_t* consumed, ChecksumMode mode) {
    if (!wire || len < 5) return false;
    size_t pos = 0;
    // Scan for DLE 'B'
    while (pos + 2 < len) {
        if (wire[pos] == kBPlusDLE && wire[pos + 1] == 'B') break;
        ++pos;
    }
    if (pos + 3 >= len || wire[pos] != kBPlusDLE || wire[pos + 1] != 'B') return false;
    pos += 2;

    uint8_t seq_ch = wire[pos++];
    if (seq_ch < '0' || seq_ch > '9') return false;

    std::vector<uint8_t> payload;
    bool got_etx = false;
    while (pos < len) {
        uint8_t b = wire[pos++];
        if (b == kBPlusETX) {
            got_etx = true;
            break;
        }
        if (b == kBPlusDLE) {
            if (pos >= len) return false;
            uint8_t unq = 0;
            if (!decode_dle_escaped(wire[pos++], unq)) return false;
            payload.push_back(unq);
        } else {
            payload.push_back(b);
        }
    }
    if (!got_etx) return false;

    std::vector<uint8_t> check_input;
    check_input.reserve(payload.size() + 2);
    check_input.push_back(seq_ch);
    check_input.insert(check_input.end(), payload.begin(), payload.end());
    check_input.push_back(kBPlusETX);

    if (mode == ChecksumMode::ClassicB8Bit) {
        uint8_t rx = 0;
        if (!read_wire_byte(wire, len, pos, rx)) return false;
        if (rx != bplus_checksum8(check_input.data(), check_input.size(), 0x00)) return false;
    } else if (mode == ChecksumMode::Crc16CcittMsb) {
        uint8_t hi = 0, lo = 0;
        if (!read_wire_byte(wire, len, pos, hi) || !read_wire_byte(wire, len, pos, lo)) return false;
        uint16_t rx = static_cast<uint16_t>((static_cast<uint16_t>(hi) << 8) | lo);
        if (rx != bplus_crc16_msb(check_input.data(), check_input.size(), 0xFFFF)) return false;
    } else {
        uint8_t lo = 0, hi = 0;
        if (!read_wire_byte(wire, len, pos, lo) || !read_wire_byte(wire, len, pos, hi)) return false;
        uint16_t rx = static_cast<uint16_t>((static_cast<uint16_t>(hi) << 8) | lo);
        if (rx != static_cast<uint16_t>(~bplus_crc16_refl(check_input.data(), check_input.size(), 0xFFFF))) return false;
        if (pos < len && wire[pos] == kBPlusRS) ++pos;
    }

    out.seq = static_cast<uint8_t>(seq_ch - '0');
    out.payload = std::move(payload);
    out.mode = mode;
    if (consumed) *consumed = pos;
    return true;
}

} // namespace cis
