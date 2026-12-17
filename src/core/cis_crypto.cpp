#include "cis_protocols.h"
#include "cis_eras.h"
#include <array>
#include <cstdio>
#include <cstring>

namespace cis {

static void con_xor_core(uint8_t buf[kConEncryptBlockSize]) {
    // Matches CCTC230.DLL seg20:0784 and cctn240c.dll 0x4DD78 byte-for-byte:
    // walks key at DS:0x0B1A ("F}G!m{6~c[u>:o]w+"), wrapping on NUL, XORing (key[i] | 0x80).
    size_t ki = 0;
    for (size_t i = 0; i < kConEncryptBlockSize; ++i) {
        uint8_t k = static_cast<uint8_t>(kConEncryptKey[ki++]);
        if (kConEncryptKey[ki] == '\0') {
            ki = 0;
        }
        buf[i] ^= static_cast<uint8_t>(k | 0x80u);
    }
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return 0;
}

std::string con_encrypt(const std::string& plaintext) {
    uint8_t buf[kConEncryptBlockSize] = {};
    size_t n = plaintext.size() < (kConEncryptBlockSize - 1) ? plaintext.size() : (kConEncryptBlockSize - 1);
    std::memcpy(buf, plaintext.data(), n);
    buf[n] = '\0';
    con_xor_core(buf);

    std::string out;
    out.reserve(kConEncryptBlockSize * 2);
    char hex[4];
    for (size_t i = 0; i < kConEncryptBlockSize; ++i) {
        std::snprintf(hex, sizeof(hex), "%02X", buf[i]);
        out.append(hex, 2);
    }
    return out;
}

std::string con_decrypt(const std::string& hex_cipher) {
    if (hex_cipher.empty()) return {};
    uint8_t buf[kConEncryptBlockSize + 1] = {};
    for (size_t i = 0; i < kConEncryptBlockSize; ++i) {
        char hi = (i * 2 < hex_cipher.size()) ? hex_cipher[i * 2] : '0';
        char lo = (i * 2 + 1 < hex_cipher.size()) ? hex_cipher[i * 2 + 1] : '0';
        buf[i] = static_cast<uint8_t>((hex_nibble(hi) << 4) | hex_nibble(lo));
    }
    con_xor_core(buf);
    buf[kConEncryptBlockSize] = '\0';
    return std::string(reinterpret_cast<const char*>(buf));
}

uint16_t esci_checksum(const std::string& id_string) {
    // Matches CCTC230.DLL CONSENDESCIRESPONSE (seg20:048C): 16-bit sum of signed-extended ASCII bytes
    uint16_t sum = 0;
    for (unsigned char c : id_string) {
        sum = static_cast<uint16_t>(sum + static_cast<uint16_t>(static_cast<int8_t>(c)));
    }
    return sum;
}

std::string format_esci_response(const std::string& id_string) {
    char tail[16];
    std::snprintf(tail, sizeof(tail), "%u\r", static_cast<unsigned>(esci_checksum(id_string)));
    return id_string + tail;
}

} // namespace cis
