#include "cis_protocols.h"
#include <algorithm>
#include <cstring>

namespace cis {

// ============================================================================
// 1. CompuServe VIDTEX RLE Graphics (ESC G M = 128x96, ESC G H = 256x192)
// ============================================================================
std::vector<uint8_t> rle_encode(const uint8_t* mono_pixels, int width, int height) {
    std::vector<uint8_t> out;
    out.push_back(0x1B);
    out.push_back('G');
    out.push_back((width <= 128 && height <= 96) ? 'M' : 'H');

    int total = width * height;
    int idx = 0;
    bool expect_white = false; // CompuServe RLE always starts with a black run (0 = black, non-zero = white)

    while (idx < total) {
        int run = 0;
        while (idx < total && run < 95) {
            bool is_white = (mono_pixels[idx] != 0);
            if (is_white != expect_white) break;
            ++run;
            ++idx;
        }
        out.push_back(static_cast<uint8_t>(0x20 + run));
        expect_white = !expect_white;
    }
    out.push_back(0x1B);
    out.push_back('G');
    out.push_back('N');
    return out;
}

bool rle_decode(const uint8_t* data, size_t len, ImageRGBA& out) {
    if (!data || len < 3) return false;
    size_t pos = 0;
    int w = 0, h = 0;
    while (pos + 2 < len) {
        if (data[pos] == 0x1B && data[pos + 1] == 'G') {
            char mode = static_cast<char>(data[pos + 2]);
            if (mode == 'M' || mode == 'm') { w = 128; h = 96; pos += 3; break; }
            if (mode == 'H' || mode == 'h') { w = 256; h = 192; pos += 3; break; }
        }
        ++pos;
    }
    if (w == 0 || h == 0) return false;

    out.width = w;
    out.height = h;
    out.rgba.assign(static_cast<size_t>(w) * h * 4, 0);

    int total = w * h;
    int pix = 0;
    bool is_white = false; // starts with black run

    while (pos < len && pix < total) {
        uint8_t b = data[pos++];
        if (b == 0x1B) {
            if (pos + 1 < len && data[pos] == 'G' && (data[pos + 1] == 'N' || data[pos + 1] == 'n')) {
                break;
            }
            continue;
        }
        if (b < 0x20u || b > 0x7Fu) continue; // ignore CR/LF/control bytes
        int run = static_cast<int>(b - 0x20u);
        uint8_t val = is_white ? 0xFFu : 0x00u;
        for (int k = 0; k < run && pix < total; ++k, ++pix) {
            size_t o = static_cast<size_t>(pix) * 4;
            out.rgba[o + 0] = val;
            out.rgba[o + 1] = val;
            out.rgba[o + 2] = val;
            out.rgba[o + 3] = 0xFFu;
        }
        is_white = !is_white;
    }
    // Fill any remaining pixels with black opaque
    while (pix < total) {
        size_t o = static_cast<size_t>(pix) * 4;
        out.rgba[o + 3] = 0xFFu;
        ++pix;
    }
    return true;
}

// ============================================================================
// 2. CompuServe GIF87a / GIF89a Clean-Room LZW Decoder & Encoder
// ============================================================================
// A header can name 65535 by 65535 pixels in 13 bytes. No picture of these programs comes near this.
static constexpr size_t kMaxPixels = size_t{1} << 24;

bool gif_decode(const uint8_t* data, size_t len, ImageRGBA& out) {
    if (!data || len < 14) return false;
    if (std::memcmp(data, "GIF87a", 6) != 0 && std::memcmp(data, "GIF89a", 6) != 0) return false;

    uint16_t screen_w = static_cast<uint16_t>(data[6] | (data[7] << 8));
    uint16_t screen_h = static_cast<uint16_t>(data[8] | (data[9] << 8));
    uint8_t packed = data[10];
    if (screen_w == 0 || screen_h == 0 || size_t{screen_w} * screen_h > kMaxPixels) return false;

    size_t pos = 13;
    std::vector<uint8_t> gct(256 * 3, 0);
    if (packed & 0x80u) {
        size_t gct_cnt = 1u << ((packed & 0x07u) + 1u);
        if (pos + gct_cnt * 3 > len) return false;
        std::memcpy(gct.data(), data + pos, gct_cnt * 3);
        pos += gct_cnt * 3;
    }

    int trans_index = -1;
    out.width = screen_w;
    out.height = screen_h;
    out.rgba.assign(static_cast<size_t>(screen_w) * screen_h * 4, 0);

    while (pos < len) {
        uint8_t intro = data[pos++];
        if (intro == 0x3B) break; // Trailer
        if (intro == 0x21) {      // Extension block
            if (pos >= len) break;
            uint8_t label = data[pos++];
            if (label == 0xF9 && pos + 5 < len && data[pos] == 4) {
                uint8_t gce_flags = data[pos + 1];
                if (gce_flags & 1u) trans_index = data[pos + 4];
            }
            while (pos < len) {
                uint8_t bsz = data[pos++];
                if (bsz == 0) break;
                pos += bsz;
            }
            continue;
        }
        if (intro != 0x2C) continue; // Wait for Image Descriptor
        if (pos + 9 > len) return false;

        uint16_t ix = static_cast<uint16_t>(data[pos] | (data[pos + 1] << 8));
        uint16_t iy = static_cast<uint16_t>(data[pos + 2] | (data[pos + 3] << 8));
        uint16_t iw = static_cast<uint16_t>(data[pos + 4] | (data[pos + 5] << 8));
        uint16_t ih = static_cast<uint16_t>(data[pos + 6] | (data[pos + 7] << 8));
        uint8_t ipacked = data[pos + 8];
        pos += 9;

        if (size_t{iw} * ih > kMaxPixels) return false;
        // Always 256 colors, because the picture may name one that a short table does not have.
        std::vector<uint8_t> pal = gct;
        if (ipacked & 0x80u) {
            size_t lct_cnt = 1u << ((ipacked & 0x07u) + 1u);
            if (pos + lct_cnt * 3 > len) return false;
            pal.assign(256 * 3, 0);
            std::copy(data + pos, data + pos + lct_cnt * 3, pal.begin());
            pos += lct_cnt * 3;
        }

        if (pos >= len) return false;
        uint8_t min_code_size = data[pos++];
        if (min_code_size < 2 || min_code_size > 8) return false;

        // Gather LZW sub-blocks
        std::vector<uint8_t> lzw;
        while (pos < len) {
            uint8_t bsz = data[pos++];
            if (bsz == 0) break;
            if (pos + bsz > len) return false;
            lzw.insert(lzw.end(), data + pos, data + pos + bsz);
            pos += bsz;
        }

        // LZW decode
        const int clear_code = 1 << min_code_size;
        const int eoi_code = clear_code + 1;
        int code_size = min_code_size + 1;
        int next_code = eoi_code + 1;

        uint16_t prefix[4096] = {};
        uint8_t suffix[4096] = {};
        uint8_t stack[4098] = {}; // The longest chain, and one byte before and after it

        for (int c = 0; c < clear_code; ++c) {
            prefix[c] = 0xFFFF;
            suffix[c] = static_cast<uint8_t>(c);
        }

        std::vector<uint8_t> indices; // Grows with the data, not with what the header says

        size_t bit_pos = 0;
        size_t total_bits = lzw.size() * 8;
        int prev_code = -1;
        uint8_t first_char = 0;

        auto read_code = [&](int width) -> int {
            if (bit_pos + static_cast<size_t>(width) > total_bits) return -1;
            int val = 0;
            for (int b = 0; b < width; ++b) {
                size_t bp = bit_pos + b;
                if (lzw[bp >> 3] & (1u << (bp & 7))) val |= (1 << b);
            }
            bit_pos += static_cast<size_t>(width);
            return val;
        };

        while (true) {
            int code = read_code(code_size);
            if (code < 0 || code == eoi_code) break;
            if (code == clear_code) {
                code_size = min_code_size + 1;
                next_code = eoi_code + 1;
                prev_code = -1;
                continue;
            }
            int cur = code;
            int sp = 0;
            if (cur >= next_code) {
                if (prev_code < 0 || cur > next_code) break;
                stack[sp++] = first_char;
                cur = prev_code;
            }
            while (cur >= clear_code && sp < 4096) {
                stack[sp++] = suffix[cur];
                cur = prefix[cur];
            }
            first_char = suffix[cur];
            stack[sp++] = first_char;

            while (sp > 0 && indices.size() < static_cast<size_t>(iw) * ih) {
                indices.push_back(stack[--sp]);
            }

            if (prev_code >= 0 && next_code < 4096) {
                prefix[next_code] = static_cast<uint16_t>(prev_code);
                suffix[next_code] = first_char;
                ++next_code;
                if (next_code == (1 << code_size) && code_size < 12) {
                    ++code_size;
                }
            }
            prev_code = code;
        }

        // Write decoded indices into RGBA framebuffer (supporting interlace)
        bool interlaced = (ipacked & 0x40u) != 0;
        static const int pass_start[4] = { 0, 4, 2, 1 };
        static const int pass_step[4]  = { 8, 8, 4, 2 };
        size_t src_idx = 0;
        if (!interlaced) {
            for (int y = 0; y < ih; ++y) {
                for (int x = 0; x < iw; ++x) {
                    if (src_idx >= indices.size()) break;
                    uint8_t ci = indices[src_idx++];
                    int dx = ix + x, dy = iy + y;
                    if (dx < screen_w && dy < screen_h && ci != trans_index) {
                        size_t o = (static_cast<size_t>(dy) * screen_w + dx) * 4;
                        out.rgba[o + 0] = pal[ci * 3 + 0];
                        out.rgba[o + 1] = pal[ci * 3 + 1];
                        out.rgba[o + 2] = pal[ci * 3 + 2];
                        out.rgba[o + 3] = 0xFFu;
                    }
                }
            }
        } else {
            for (int pass = 0; pass < 4; ++pass) {
                for (int y = pass_start[pass]; y < ih; y += pass_step[pass]) {
                    for (int x = 0; x < iw; ++x) {
                        if (src_idx >= indices.size()) break;
                        uint8_t ci = indices[src_idx++];
                        int dx = ix + x, dy = iy + y;
                        if (dx < screen_w && dy < screen_h && ci != trans_index) {
                            size_t o = (static_cast<size_t>(dy) * screen_w + dx) * 4;
                            out.rgba[o + 0] = pal[ci * 3 + 0];
                            out.rgba[o + 1] = pal[ci * 3 + 1];
                            out.rgba[o + 2] = pal[ci * 3 + 2];
                            out.rgba[o + 3] = 0xFFu;
                        }
                    }
                }
            }
        }
        return true; // first frame decoded
    }
    return false;
}

std::vector<uint8_t> gif_encode_indexed(int width, int height, const uint8_t* indices, const uint8_t palette_rgb[256 * 3], int color_bits) {
    if (color_bits < 2) color_bits = 2;
    if (color_bits > 8) color_bits = 8;
    int table_entries = 1 << color_bits;

    std::vector<uint8_t> out;
    const char hdr[] = "GIF87a";
    out.insert(out.end(), hdr, hdr + 6);
    out.push_back(static_cast<uint8_t>(width & 0xFF));
    out.push_back(static_cast<uint8_t>((width >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(height & 0xFF));
    out.push_back(static_cast<uint8_t>((height >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(0x80u | ((color_bits - 1) << 4) | (color_bits - 1)));
    out.push_back(0); // bg
    out.push_back(0); // aspect
    out.insert(out.end(), palette_rgb, palette_rgb + table_entries * 3);

    // Image descriptor
    out.push_back(0x2C);
    out.push_back(0); out.push_back(0); // x
    out.push_back(0); out.push_back(0); // y
    out.push_back(static_cast<uint8_t>(width & 0xFF));
    out.push_back(static_cast<uint8_t>((width >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(height & 0xFF));
    out.push_back(static_cast<uint8_t>((height >> 8) & 0xFF));
    out.push_back(0); // no local CT

    // Uncompressed-style clear-code LZW stream (100% standard GIF87a compliant & patent-safe!)
    int min_code = color_bits;
    int clear_code = 1 << min_code;
    int eoi_code = clear_code + 1;
    int code_bits = min_code + 1;
    out.push_back(static_cast<uint8_t>(min_code));

    std::vector<uint8_t> bits_buf;
    uint32_t bit_acc = 0;
    int bit_cnt = 0;
    auto push_code = [&](int c) {
        bit_acc |= (static_cast<uint32_t>(c) << bit_cnt);
        bit_cnt += code_bits;
        while (bit_cnt >= 8) {
            bits_buf.push_back(static_cast<uint8_t>(bit_acc & 0xFFu));
            bit_acc >>= 8;
            bit_cnt -= 8;
        }
    };

    push_code(clear_code);
    int emitted = 0;
    int max_before_clear = (1 << min_code) - 2;
    for (int i = 0; i < width * height; ++i) {
        push_code(indices[i] & (table_entries - 1));
        if (++emitted >= max_before_clear) {
            push_code(clear_code);
            emitted = 0;
        }
    }
    push_code(eoi_code);
    if (bit_cnt > 0) bits_buf.push_back(static_cast<uint8_t>(bit_acc & 0xFFu));

    size_t pos = 0;
    while (pos < bits_buf.size()) {
        size_t chunk = std::min<size_t>(255, bits_buf.size() - pos);
        out.push_back(static_cast<uint8_t>(chunk));
        out.insert(out.end(), bits_buf.begin() + pos, bits_buf.begin() + pos + chunk);
        pos += chunk;
    }
    out.push_back(0x00); // block terminator
    out.push_back(0x3B); // GIF trailer
    return out;
}

} // namespace cis
