// Unit tests for CompuServe clean-room core protocols & local formats
#include "cis_eras.h"
#include "cis_protocols.h"
#include "check.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

static std::vector<uint8_t> read_optional_file(const char* path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

int main() {
    // 1. CONENCRYPT / CONDECRYPT (CCTC230.DLL seg20:0692 & cctn240c.dll 0x4DD78)
    {
        std::string plain = "COMPUSERVE95";
        std::string enc = cis::con_encrypt(plain);
        CHECK(enc.size() == 48);
        // Verify first byte manually: 'C'(0x43) ^ ('F'(0x46) | 0x80) = 0x43 ^ 0xC6 = 0x85 -> "85"
        CHECK(enc.substr(0, 2) == "85");
        CHECK(cis::con_decrypt(enc) == plain);
        CHECK(cis::con_decrypt(cis::con_encrypt("")) == "");
        CHECK(cis::con_decrypt(cis::con_encrypt("70000,1234/SECRET!")) == "70000,1234/SECRET!");
        std::printf("[PASS] CONENCRYPT/CONDECRYPT (key \"%s\", 48-hex round-trip)\n", cis::kConEncryptKey);
    }

    // 2. ESC-I Checksum (CCTC230.DLL seg20:048C)
    {
        uint16_t sum = cis::esci_checksum(cis::kEscIdVidtexAppleII);
        std::string resp = cis::format_esci_response(cis::kEscIdVidtexAppleII);
        CHECK(resp.back() == '\r');
        CHECK(resp.find(std::to_string(sum)) != std::string::npos);
        CHECK(cis::esci_checksum("ABC") == ('A' + 'B' + 'C'));
        std::printf("[PASS] ESC-I checksum (%s -> sum=%u)\n", cis::kEscIdVidtexAppleII, sum);
    }

    // 3. SIXBIT Packed Text Codec (CCTC230.DLL seg28)
    {
        std::string sample = "Hello CompuServe!\nGO FORUMS #100 $50 \\ ^ % ~{ok}";
        auto packed = cis::sixbit_encode(sample);
        std::string back;
        size_t used = 0;
        CHECK(cis::sixbit_decode(packed.data(), packed.size(), back, used));
        CHECK(back == sample && used == packed.size());
        std::printf("[PASS] HMI SIXBIT 24-bit 4-char codec (%zu -> %zu bytes round-trip)\n", sample.size(), packed.size());
    }

    // 4. CompuServe B / B+ Checksum, CRC-16-CCITT (MSB & Refl), DLE Quoting & Framing
    {
        // Test all 256 byte values inside a single B+ payload across all 3 integrity modes!
        std::vector<uint8_t> all256(256);
        for (int i = 0; i < 256; ++i) all256[i] = static_cast<uint8_t>(i);

        for (auto mode : { cis::ChecksumMode::ClassicB8Bit, cis::ChecksumMode::Crc16CcittMsb, cis::ChecksumMode::Crc16CcittRefl }) {
            cis::BPlusFrame tx{7, all256, mode};
            auto wire = cis::bplus_encode_frame(tx);
            CHECK(wire[0] == cis::kBPlusDLE && wire[1] == 'B' && wire[2] == '7');
            cis::BPlusFrame rx;
            size_t consumed = 0;
            CHECK(cis::bplus_decode_frame(wire.data(), wire.size(), rx, &consumed, mode));
            CHECK(consumed == wire.size());
            CHECK(rx.seq == 7);
            CHECK(rx.payload == all256);

            // Flip a byte and verify integrity check catches corruption
            wire[5] ^= 0x01;
            CHECK(!cis::bplus_decode_frame(wire.data(), wire.size(), rx, nullptr, mode));
        }

        auto enq_r = cis::bplus_make_enq_response(0, true);
        CHECK(enq_r == std::vector<uint8_t>({0x10, '+', '+', 0x10, '0'}));
        std::printf("[PASS] CompuServe B/B+ framing + DLE quoting + all 3 checksum/CRC modes (256-byte binary sweep)\n");
    }

    // 5. HMI Wire Primitives (XCOUNT, COUNT24, DATE, TIMESTAMP4, CAP/PTI)
    {
        cis::HmiPacketWriter w(static_cast<uint8_t>(cis::CapId::FAP), cis::pti::FAP_READ_MSG_HEADERS);
        w.put_byte(0x42);
        w.put_word(0xBEEF);
        w.put_long(0x12345678u);
        w.put_xcount(0x55);    // 1-byte varint
        w.put_xcount(0x1234);  // 2-byte varint
        w.put_count24(0xABCDEFu);
        cis::DosTimestamp ts{{1996, 11, 26}, 14, 32, 18};
        w.put_timestamp4(ts);
        w.put_string("CIS:FORUMS");

        cis::HmiPacketReader r(w.bytes().data(), w.bytes().size());
        CHECK(r.valid() && r.cap_id() == 0x03 && r.pti() == 0x44);
        uint8_t b = 0; uint16_t wd = 0, x1 = 0, x2 = 0; uint32_t lg = 0, c24 = 0;
        cis::DosTimestamp rts{}; std::string s;
        CHECK(r.get_byte(b) && b == 0x42);
        CHECK(r.get_word(wd) && wd == 0xBEEF);
        CHECK(r.get_long(lg) && lg == 0x12345678u);
        CHECK(r.get_xcount(x1) && x1 == 0x55);
        CHECK(r.get_xcount(x2) && x2 == 0x1234);
        CHECK(r.get_count24(c24) && c24 == 0xABCDEFu);
        CHECK(r.get_timestamp4(rts) && rts.date.year == 1996 && rts.date.month == 11 && rts.date.day == 26 &&
               rts.hour == 14 && rts.minute == 32 && rts.second == 18);
        CHECK(r.get_string(s) && s == "CIS:FORUMS");
        CHECK(r.remaining() == 0);
        std::printf("[PASS] HMI wire primitives (CAP/PTI, XCOUNT, COUNT24, DOS TIMESTAMP4, strings)\n");
    }

    // 6. CompuServe RLE (128x96 & 256x192) + GIF87a LZW Round-Trip
    {
        std::vector<uint8_t> mono(256 * 192, 0);
        for (int y = 0; y < 192; ++y)
            for (int x = 0; x < 256; ++x)
                mono[y * 256 + x] = ((x / 8 + y / 8) % 2) ? 1 : 0;
        auto rle = cis::rle_encode(mono.data(), 256, 192);
        CHECK(rle.size() > 6 && rle[0] == 0x1B && rle[1] == 'G' && rle[2] == 'H');
        cis::ImageRGBA img;
        CHECK(cis::rle_decode(rle.data(), rle.size(), img));
        CHECK(img.width == 256 && img.height == 192);
        for (int i = 0; i < 256 * 192; ++i) {
            CHECK((img.rgba[i * 4] != 0) == (mono[i] != 0));
        }

        uint8_t pal[256 * 3] = {};
        pal[0] = 10; pal[1] = 20; pal[2] = 30;
        pal[3] = 240; pal[4] = 180; pal[5] = 40;
        std::vector<uint8_t> idx(32 * 24, 0);
        for (int i = 0; i < 32 * 24; ++i) idx[i] = static_cast<uint8_t>(i & 1);
        auto gif = cis::gif_encode_indexed(32, 24, idx.data(), pal, 2);
        cis::ImageRGBA gimg;
        CHECK(cis::gif_decode(gif.data(), gif.size(), gimg));
        CHECK(gimg.width == 32 && gimg.height == 24);
        CHECK(gimg.rgba[0] == 10 && gimg.rgba[4] == 240);
        std::printf("[PASS] CompuServe RLE (256x192) & GIF87a LZW encode/decode round-trip\n");
    }

    // 7. WinCIM CABINET.DAT, FAVORITE.DAT, QUOTES.DAT Formats
    {
        cis::CabinetFile cab;
        cab.folders = { {"GENERAL", "GENERAL"}, {"RETRO", "RETRO"} };
        auto cbytes = cis::cabinet_serialize(cab);
        CHECK(cbytes.size() == 20 + 60);
        cis::CabinetFile cab2;
        CHECK(cis::cabinet_parse(cbytes.data(), cbytes.size(), cab2));
        CHECK(cab2.folders.size() == 2 && cab2.folders[0].name == "GENERAL" && cab2.folders[1].name == "RETRO");

        std::vector<cis::FavoriteEntry> favs = {
            {0, "Member Services & Support (FREE)", 1, "CIS:HELP"},
            {0, "CompuServe Forums (SIGS)", 0, "CIS:FORUMS"},
        };
        auto fbytes = cis::favorites_serialize(favs);
        std::vector<cis::FavoriteEntry> favs2;
        CHECK(cis::favorites_parse(fbytes.data(), fbytes.size(), favs2));
        CHECK(favs2.size() == 2 && favs2[0].service == "CIS:HELP" && favs2[1].title == "CompuServe Forums (SIGS)");

        auto qbytes = cis::quotes_serialize({"hrb", "csrv"});
        std::vector<std::string> q2;
        CHECK(cis::quotes_parse(qbytes.data(), qbytes.size(), q2));
        CHECK(q2.size() == 2 && q2[0] == "hrb" && q2[1] == "csrv");
        std::printf("[PASS] WinCIM CABINET.DAT, FAVORITE.DAT, QUOTES.DAT serialization round-trips\n");
    }

    // 8. Optional Retail File Verification (when local reference/extracted is present)
    {
        auto rcab = read_optional_file("../reference/extracted/unpacked/wincim-2.0.1/CABINET.DAT");
        if (!rcab.empty()) {
            cis::CabinetFile cf;
            CHECK(cis::cabinet_parse(rcab.data(), rcab.size(), cf));
            CHECK(cis::cabinet_serialize(cf) == rcab);
            std::printf("[PASS] Retail WinCIM 2.0.1 CABINET.DAT (%zu B) exact byte-for-byte round-trip!\n", rcab.size());
        }
        auto rfav = read_optional_file("../reference/extracted/unpacked/wincim-2.0.1/FAVORITE.DAT");
        if (!rfav.empty()) {
            std::vector<cis::FavoriteEntry> fe;
            CHECK(cis::favorites_parse(rfav.data(), rfav.size(), fe));
            CHECK(fe.size() == 11);
            CHECK(cis::favorites_serialize(fe) == rfav);
            std::printf("[PASS] Retail WinCIM 2.0.1 FAVORITE.DAT (%zu B, 11 entries) exact byte-for-byte round-trip!\n", rfav.size());
        }
        auto rquo = read_optional_file("../reference/extracted/unpacked/wincim-2.0.1/QUOTES.DAT");
        if (!rquo.empty()) {
            std::vector<std::string> qt;
            CHECK(cis::quotes_parse(rquo.data(), rquo.size(), qt));
            CHECK(qt.size() == 1 && qt[0] == "hrb");
            CHECK(cis::quotes_serialize(qt) == rquo);
            std::printf("[PASS] Retail WinCIM 2.0.1 QUOTES.DAT (%zu B, 'hrb') exact byte-for-byte round-trip!\n", rquo.size());
        }
        auto rgif = read_optional_file("../reference/extracted/unpacked/wincim-2.0.1/0003121G.000");
        if (!rgif.empty()) {
            cis::ImageRGBA gimg;
            CHECK(cis::gif_decode(rgif.data(), rgif.size(), gimg));
            CHECK(gimg.width == 424 && gimg.height == 276);
            std::printf("[PASS] Retail WinCIM 2.0.1 GIF87a 0003121G.000 decoded (%dx%d RGBA)!\n", gimg.width, gimg.height);
        }
    }

    std::printf("ALL COMPUSERVE CORE UNIT TESTS PASSED.\n");
    return 0;
}
