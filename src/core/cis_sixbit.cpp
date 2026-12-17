#include "cis_protocols.h"

namespace cis {

// CompuServe HMI SIXBIT codec verified against CCTC230.DLL seg28:0000 (HMISIXBITTOASCII)
// and seg28:031E / seg28:06F8 (HMIASCIITOSIXBIT / SIXBIT_EMIT).
// Four 6-bit symbols (ascii - 0x20, range 0..63) pack LSB-first into 24-bit words (3 bytes).
// Escape codes inside the 6-bit stream:
//   '\\' (0x5C): toggle uppercase-lock state
//   '^'  (0x5E): single-character uppercase shift
//   '#'  (0x23): extended escape (followed by literal/control symbol)
//   '$'  (0x24): space character (0x20)
//   '%'  (0x25): newline (0x0A)

static void emit_sixbit_symbol(std::vector<uint8_t>& out, uint32_t& accum, int& bits, uint8_t ascii_sym) {
    uint8_t s = ascii_sym;
    if (s > 0x5F) s -= 0x20;
    uint8_t code = static_cast<uint8_t>((s >= 0x20) ? (s - 0x20) : 0) & 0x3Fu;
    accum |= (static_cast<uint32_t>(code) << bits);
    bits += 6;
    if (bits == 24) {
        out.push_back(static_cast<uint8_t>(accum & 0xFF));
        out.push_back(static_cast<uint8_t>((accum >> 8) & 0xFF));
        out.push_back(static_cast<uint8_t>((accum >> 16) & 0xFF));
        accum = 0;
        bits = 0;
    }
}

std::vector<uint8_t> sixbit_encode(const std::string& ascii) {
    std::vector<uint8_t> out;
    uint32_t accum = 0;
    int bits = 0;
    bool upper_lock = false;

    for (unsigned char c : ascii) {
        c &= 0x7Fu;
        if (c == '\n') {
            emit_sixbit_symbol(out, accum, bits, '%');
        } else if (c == ' ') {
            emit_sixbit_symbol(out, accum, bits, '$');
        } else if (c == '\\' || c == '#' || c == '^' || c == '$' || c == '%') {
            emit_sixbit_symbol(out, accum, bits, '#');
            emit_sixbit_symbol(out, accum, bits, c);
        } else if (c >= 'A' && c <= 'Z') {
            if (!upper_lock) {
                emit_sixbit_symbol(out, accum, bits, '^');
            }
            emit_sixbit_symbol(out, accum, bits, c);
        } else if (c >= 'a' && c <= 'z') {
            if (upper_lock) {
                emit_sixbit_symbol(out, accum, bits, '\\');
                upper_lock = false;
            }
            emit_sixbit_symbol(out, accum, bits, static_cast<uint8_t>(c - 0x20));
        } else if (c >= 0x20 && c <= 0x5F) {
            emit_sixbit_symbol(out, accum, bits, c);
        } else if (c >= 0x60 && c <= 0x7E) {
            // Symbols '`', '{', '|', '}', '~' escaped via '#' + (c - 0x40) -> 0x20..0x3E (disjoint from \ # ^ $ %)
            emit_sixbit_symbol(out, accum, bits, '#');
            emit_sixbit_symbol(out, accum, bits, static_cast<uint8_t>(c - 0x40));
        }
    }

    // Pad with NUL-sentinel (0x00 == code 0 in trailing partial 24-bit word)
    if (bits > 0) {
        out.push_back(static_cast<uint8_t>(accum & 0xFF));
        if (bits > 8) out.push_back(static_cast<uint8_t>((accum >> 8) & 0xFF));
        if (bits > 16) out.push_back(static_cast<uint8_t>((accum >> 16) & 0xFF));
    }
    return out;
}

std::string sixbit_decode(const uint8_t* data, size_t len) {
    std::string out;
    bool upper_lock = false;
    int escape_mode = 0; // 1 = '\\', 2 = '#', 3 = '^'

    size_t i = 0;
    while (i < len) {
        uint32_t word = data[i];
        int avail = 1;
        if (i + 1 < len) { word |= (static_cast<uint32_t>(data[i + 1]) << 8); avail = 2; }
        if (i + 2 < len) { word |= (static_cast<uint32_t>(data[i + 2]) << 16); avail = 3; }
        i += avail;

        int syms = (avail == 3) ? 4 : (avail == 2 ? 2 : 1);
        for (int s = 0; s < syms; ++s) {
            uint8_t code = static_cast<uint8_t>((word >> (s * 6)) & 0x3Fu);
            if (code == 0 && escape_mode == 0) {
                continue;
            }
            uint8_t ch = static_cast<uint8_t>(code + 0x20);
            if (escape_mode == 2) {
                escape_mode = 0;
                if (ch == '\\' || ch == '#' || ch == '^' || ch == '$' || ch == '%') {
                    out.push_back(static_cast<char>(ch));
                } else {
                    out.push_back(static_cast<char>(ch + 0x40));
                }
                continue;
            }
            if (escape_mode == 3) {
                // '^' single-char uppercase shift
                escape_mode = 0;
                out.push_back(static_cast<char>(ch));
                continue;
            }
            if (ch == '\\') {
                upper_lock = !upper_lock;
            } else if (ch == '#') {
                escape_mode = 2;
            } else if (ch == '^') {
                escape_mode = 3;
            } else if (ch == '$') {
                out.push_back(' ');
            } else if (ch == '%') {
                out.push_back('\n');
            } else if (ch >= 'A' && ch <= 'Z') {
                out.push_back(static_cast<char>(upper_lock ? ch : (ch + 0x20)));
            } else {
                out.push_back(static_cast<char>(ch));
            }
        }
    }
    return out;
}

} // namespace cis
