#include "cis_store.h"
#include <array>

namespace cis {

namespace {

// SHA-256 as in FIPS 180-4
class Sha256 {
public:
    void add(const uint8_t* data, size_t size) {
        total_ += size;
        for (size_t i = 0; i < size; ++i) {
            block_[used_++] = data[i];
            if (used_ == block_.size()) mix();
        }
    }
    void add(const std::string& s) { add(reinterpret_cast<const uint8_t*>(s.data()), s.size()); }
    std::string finish() {
        const uint64_t bits = total_ * 8;
        const uint8_t mark = 0x80, zero = 0;
        add(&mark, 1);
        while (used_ != 56) add(&zero, 1);
        for (int i = 7; i >= 0; --i) {
            const uint8_t b = static_cast<uint8_t>(bits >> (8 * i));
            add(&b, 1);
        }
        std::string out;
        for (uint32_t h : state_)
            for (int i = 3; i >= 0; --i) out.push_back(static_cast<char>(h >> (8 * i)));
        return out;
    }

private:
    static uint32_t turn(uint32_t x, int n) { return x >> n | x << (32 - n); }
    void mix() {
        static constexpr uint32_t k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t w[64];
        for (size_t i = 0; i < 16; ++i)
            w[i] = uint32_t{block_[4 * i]} << 24 | uint32_t{block_[4 * i + 1]} << 16 |
                   uint32_t{block_[4 * i + 2]} << 8 | block_[4 * i + 3];
        for (size_t i = 16; i < 64; ++i) {
            const uint32_t a = turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3;
            const uint32_t b = turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10;
            w[i] = w[i - 16] + a + w[i - 7] + b;
        }
        auto s = state_;
        for (size_t i = 0; i < 64; ++i) {
            const uint32_t t1 = s[7] + (turn(s[4], 6) ^ turn(s[4], 11) ^ turn(s[4], 25)) +
                                ((s[4] & s[5]) ^ (~s[4] & s[6])) + k[i] + w[i];
            const uint32_t t2 = (turn(s[0], 2) ^ turn(s[0], 13) ^ turn(s[0], 22)) +
                                ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            s = {t1 + t2, s[0], s[1], s[2], s[3] + t1, s[4], s[5], s[6]};
        }
        for (size_t i = 0; i < 8; ++i) state_[i] += s[i];
        used_ = 0;
    }

    std::array<uint32_t, 8> state_{{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c,
                                    0x1f83d9ab, 0x5be0cd19}};
    std::array<uint8_t, 64> block_{};
    size_t used_ = 0;
    uint64_t total_ = 0;
};

// HMAC with the two key blocks already mixed in, so a round costs two blocks instead of four
class Hmac {
public:
    explicit Hmac(std::string key) {
        if (key.size() > 64) key = sha256(key);
        key.resize(64, '\0');
        std::string outer = key;
        for (char& c : key) c = static_cast<char>(c ^ 0x36);
        for (char& c : outer) c = static_cast<char>(c ^ 0x5c);
        inner_.add(key);
        outer_.add(outer);
    }
    std::string of(const std::string& message) const {
        Sha256 inner = inner_, outer = outer_;
        inner.add(message);
        outer.add(inner.finish());
        return outer.finish();
    }
private:
    Sha256 inner_, outer_;
};

} // namespace

std::string sha256(const std::string& bytes) {
    Sha256 h;
    h.add(bytes);
    return h.finish();
}

std::string derive_password_hash(const std::string& password, const std::string& salt, unsigned rounds) {
    const Hmac hmac(password);
    std::string u = hmac.of(salt + std::string("\0\0\0\1", 4)), out = u;
    for (unsigned i = 1; i < rounds; ++i) {
        u = hmac.of(u);
        for (size_t k = 0; k < out.size(); ++k) out[k] = static_cast<char>(out[k] ^ u[k]);
    }
    return out;
}

} // namespace cis
