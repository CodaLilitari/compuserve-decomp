#include "cis_protocols.h"
#include <algorithm>

namespace cis {

// Verified directly against CCTC230.DLL seg27:
//   HMIINITPACKET    seg27:00CA -> buf[0]=cap_id, buf[1]=pti
//   HMIPUTXCOUNT     seg27:01B0 -> 1B (<0x80) or 2B LE 7-bit varint
//   HMIPUTCOUNT24    seg27:01F8 -> 3B LE unsigned
//   HMIPUTTIMESTAMP4 seg27:0326 -> DOS time word then DOS date word
//   HMIPUTDATE       seg27:0386 -> DOS date word ((y-1980)<<9 | m<<5 | d)
//   HMIPUTSTRING     seg27:0240 -> the bytes and a zero, or SIXBIT when the session has no
//                                  eight-bit strings. There is no length in front.

HmiPacketWriter::HmiPacketWriter(uint8_t cap_id, uint8_t pti_code, HmiText text) : text_(text) {
    buf_.reserve(64);
    buf_.push_back(cap_id);
    buf_.push_back(pti_code);
}

void HmiPacketWriter::put_byte(uint8_t v) {
    buf_.push_back(v);
}

void HmiPacketWriter::put_word(uint16_t v) {
    buf_.push_back(static_cast<uint8_t>(v & 0xFFu));
    buf_.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
}

void HmiPacketWriter::put_long(uint32_t v) {
    buf_.push_back(static_cast<uint8_t>(v & 0xFFu));
    buf_.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    buf_.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    buf_.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
}

void HmiPacketWriter::put_xcount(uint16_t v) {
    if (v < 0x80u) {
        put_byte(static_cast<uint8_t>(v));
    } else {
        put_byte(static_cast<uint8_t>((v & 0x7Fu) | 0x80u));
        put_byte(static_cast<uint8_t>((v >> 7) & 0xFFu));
    }
}

void HmiPacketWriter::put_count24(uint32_t v) {
    put_byte(static_cast<uint8_t>(v & 0xFFu));
    put_byte(static_cast<uint8_t>((v >> 8) & 0xFFu));
    put_byte(static_cast<uint8_t>((v >> 16) & 0xFFu));
}

void HmiPacketWriter::put_date(const DosDate& d) {
    uint16_t yr = (d.year >= 1980) ? static_cast<uint16_t>(d.year - 1980) : 0;
    uint16_t w = static_cast<uint16_t>(((yr & 0x7Fu) << 9) | ((d.month & 0x0Fu) << 5) | (d.day & 0x1Fu));
    put_word(w);
}

void HmiPacketWriter::put_timestamp4(const DosTimestamp& ts) {
    uint16_t tw = static_cast<uint16_t>(((ts.hour & 0x1Fu) << 11) | ((ts.minute & 0x3Fu) << 5) | ((ts.second / 2) & 0x1Fu));
    put_word(tw);
    put_date(ts.date);
}

void HmiPacketWriter::put_string(const std::string& s) {
    if (text_ != HmiText::ZeroEnded) {
        const auto packed = sixbit_encode(s, text_ == HmiText::SixbitLatin1);
        buf_.insert(buf_.end(), packed.begin(), packed.end());
        return;
    }
    const auto end = std::find(s.begin(), s.end(), '\0');
    buf_.insert(buf_.end(), s.begin(), end);
    buf_.push_back(0);
}

void HmiPacketWriter::put_bytes(const uint8_t* data, size_t len) {
    if (data && len) buf_.insert(buf_.end(), data, data + len);
}

HmiPacketReader::HmiPacketReader(const uint8_t* data, size_t len, HmiText text)
    : data_(data), len_(len), text_(text) {
    if (data && len >= 2) {
        cap_id_ = data[0];
        pti_ = data[1];
        pos_ = 2;
        valid_ = true;
    }
}

bool HmiPacketReader::get_byte(uint8_t& out) {
    if (pos_ + 1 > len_) return false;
    out = data_[pos_++];
    return true;
}

bool HmiPacketReader::get_word(uint16_t& out) {
    if (pos_ + 2 > len_) return false;
    out = static_cast<uint16_t>(data_[pos_] | (static_cast<uint16_t>(data_[pos_ + 1]) << 8));
    pos_ += 2;
    return true;
}

bool HmiPacketReader::get_long(uint32_t& out) {
    if (pos_ + 4 > len_) return false;
    out = static_cast<uint32_t>(data_[pos_])
        | (static_cast<uint32_t>(data_[pos_ + 1]) << 8)
        | (static_cast<uint32_t>(data_[pos_ + 2]) << 16)
        | (static_cast<uint32_t>(data_[pos_ + 3]) << 24);
    pos_ += 4;
    return true;
}

bool HmiPacketReader::get_xcount(uint16_t& out) {
    uint8_t b0 = 0;
    if (!get_byte(b0)) return false;
    if (!(b0 & 0x80u)) {
        out = b0;
        return true;
    }
    uint8_t b1 = 0;
    if (!get_byte(b1)) return false;
    out = static_cast<uint16_t>((b0 & 0x7Fu) | (static_cast<uint16_t>(b1) << 7));
    return true;
}

bool HmiPacketReader::get_count24(uint32_t& out) {
    uint8_t b0 = 0, b1 = 0, b2 = 0;
    if (!get_byte(b0) || !get_byte(b1) || !get_byte(b2)) return false;
    out = static_cast<uint32_t>(b0) | (static_cast<uint32_t>(b1) << 8) | (static_cast<uint32_t>(b2) << 16);
    return true;
}

bool HmiPacketReader::get_date(DosDate& out) {
    uint16_t w = 0;
    if (!get_word(w)) return false;
    out.year = static_cast<uint16_t>(1980 + ((w >> 9) & 0x7Fu));
    out.month = static_cast<uint8_t>((w >> 5) & 0x0Fu);
    out.day = static_cast<uint8_t>(w & 0x1Fu);
    return true;
}

bool HmiPacketReader::get_timestamp4(DosTimestamp& out) {
    uint16_t tw = 0;
    if (!get_word(tw)) return false;
    out.hour = static_cast<uint8_t>((tw >> 11) & 0x1Fu);
    out.minute = static_cast<uint8_t>((tw >> 5) & 0x3Fu);
    out.second = static_cast<uint8_t>((tw & 0x1Fu) * 2);
    return get_date(out.date);
}

bool HmiPacketReader::get_string(std::string& out) {
    if (!valid_) return false;
    if (text_ != HmiText::ZeroEnded) {
        size_t used = 0;
        if (!sixbit_decode(data_ + pos_, len_ - pos_, out, used)) return false;
        pos_ += used;
        return true;
    }
    const uint8_t* from = data_ + pos_;
    const uint8_t* end = std::find(from, data_ + len_, uint8_t{0});
    if (end == data_ + len_) return false;
    out.assign(from, end);
    pos_ += out.size() + 1;
    return true;
}

bool HmiPacketReader::get_bytes(std::vector<uint8_t>& out, size_t count) {
    if (count > len_ - pos_) return false;
    out.assign(data_ + pos_, data_ + pos_ + count);
    pos_ += count;
    return true;
}

} // namespace cis
