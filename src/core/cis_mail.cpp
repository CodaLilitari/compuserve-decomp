#include "cis_mail.h"
#include <algorithm>

namespace cis {
namespace mail {

namespace {

constexpr size_t kMaxList = 255; // A list begins with one BYTE.

struct Writer : HmiPacketWriter {
    Writer(uint8_t pti_code, HmiText text) : HmiPacketWriter(kProtocol, pti_code, text) {}
    void put_party(const Party& p) {
        put_string(p.name);
        put_string(p.address);
    }
    template <class T, class F> void put_list(const std::vector<T>& list, F write) {
        const size_t n = std::min(list.size(), kMaxList);
        put_byte(static_cast<uint8_t>(n));
        for (size_t i = 0; i < n; ++i) write(list[i]);
    }
};

// Remembers the first failure, so a layout can be written down line by line.
class Reader {
public:
    Reader(const Bytes& bytes, uint8_t pti_code, HmiText text)
        : in_(bytes.data(), bytes.size(), text),
          good_(in_.valid() && in_.cap_id() == kProtocol && in_.pti() == pti_code) {}
    bool good() const { return good_; }
    bool complete() const { return good_ && in_.remaining() == 0; }

    uint8_t byte() { uint8_t v = 0; check(in_.get_byte(v)); return v; }
    uint16_t word() { uint16_t v = 0; check(in_.get_word(v)); return v; }
    uint16_t xcount() { uint16_t v = 0; check(in_.get_xcount(v)); return v; }
    uint32_t count24() { uint32_t v = 0; check(in_.get_count24(v)); return v; }
    uint32_t long_word() { uint32_t v = 0; check(in_.get_long(v)); return v; }
    DosTimestamp time() { DosTimestamp v; check(in_.get_timestamp4(v)); return v; }
    std::string string() { std::string v; check(in_.get_string(v)); return v; }
    std::string rest() {
        Bytes v;
        check(in_.get_bytes(v, in_.remaining()));
        return std::string(v.begin(), v.end());
    }
    Party party() {
        Party p;
        p.name = string();
        p.address = string();
        return p;
    }
    template <class T, class F> void list(std::vector<T>& out, size_t count, F read) {
        out.clear();
        for (size_t i = 0; i < count && good_; ++i) out.push_back(read());
    }
private:
    void check(bool ok) { good_ = good_ && ok; }
    HmiPacketReader in_;
    bool good_;
};

} // namespace

uint16_t Attributes::word() const {
    return static_cast<uint16_t>((importance & 7) | (sensitivity & 7) << 3 | (receipt ? 0x40 : 0) | (other ? 0x80 : 0));
}

Attributes Attributes::from(uint16_t word) {
    Attributes a;
    a.importance = word & 7;
    a.sensitivity = (word >> 3) & 7;
    a.receipt = (word & 0x40) != 0;
    a.other = (word & 0x80) != 0;
    return a;
}

// ---- 0x21 ----
Bytes encode(const SearchRequest& r, HmiText text) {
    Writer w(pti::EMP_SEARCH_MSG, text);
    w.put_byte(r.kind);
    w.put_word(r.after);
    w.put_byte(r.fields);
    w.put_list(r.terms, [&](const SearchTerm& t) {
        w.put_byte(t.type);
        w.put_string(t.value);
    });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, SearchRequest& out) {
    Reader r(bytes, pti::EMP_SEARCH_MSG, text);
    out.kind = r.byte();
    out.after = r.word();
    out.fields = r.byte();
    r.list(out.terms, r.byte(), [&] {
        SearchTerm t;
        t.type = r.byte();
        t.value = r.string();
        return t;
    });
    return r.complete();
}

// ---- 0x22 ----
Bytes encode(const SearchReply& reply, HmiText text) {
    Writer w(pti::EMP_SEARCH_REPLY, text);
    w.put_byte(reply.fields);
    w.put_list(reply.messages, [&](const Summary& m) {
        w.put_word(m.number);
        w.put_party(m.sender);
        if (reply.fields & 0x01) w.put_string(m.subject);
        if (reply.fields & 0x02) w.put_timestamp4(m.sent);
        if (reply.fields & 0x04) w.put_long(m.size);
        if (reply.fields & 0x08) w.put_word(m.attributes.word());
        if (reply.fields & 0x10) w.put_long(m.charge);
    });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, SearchReply& out) {
    Reader r(bytes, pti::EMP_SEARCH_REPLY, text);
    out.fields = r.byte();
    r.list(out.messages, r.byte(), [&] {
        Summary m;
        m.number = r.word();
        m.sender = r.party();
        if (out.fields & 0x01) m.subject = r.string();
        if (out.fields & 0x02) m.sent = r.time();
        if (out.fields & 0x04) m.size = r.long_word();
        if (out.fields & 0x08) m.attributes = Attributes::from(r.word());
        if (out.fields & 0x10) m.charge = r.long_word();
        return m;
    });
    return r.complete();
}

// ---- 0x23 ----
Bytes encode(const HeaderRequest& r, HmiText text) {
    Writer w(pti::EMP_GET_MSG_HEADER, text);
    w.put_word(r.number);
    w.put_word(r.fields);
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, HeaderRequest& out) {
    Reader r(bytes, pti::EMP_GET_MSG_HEADER, text);
    out.number = r.word();
    out.fields = r.word();
    return r.complete();
}

// ---- 0x24 ----
Bytes encode(const Header& h, HmiText text) {
    Writer w(pti::EMP_HEADER_REPLY, text);
    const auto party = [&](const Party& p) { w.put_party(p); };
    w.put_word(h.fields);
    if (h.fields & Header::kSubject) w.put_string(h.subject);
    if (h.fields & Header::kSent) w.put_timestamp4(h.sent);
    if (h.fields & Header::kSender) w.put_string(h.sender);
    if (h.fields & Header::kAttributes) w.put_word(h.attributes.word());
    if (h.fields & Header::kTotals) {
        if (h.fields & Header::kTo) w.put_word(h.to_total);
        if (h.fields & Header::kCopies) w.put_word(h.copy_total);
    }
    if (h.fields & Header::kTo) w.put_list(h.to, party);
    if (h.fields & Header::kCopies) w.put_list(h.copies, party);
    if (h.fields & Header::kReplyTo) w.put_string(h.reply_to);
    if (h.fields & Header::kReceived) w.put_timestamp4(h.received);
    if (h.fields & Header::kContents)
        w.put_list(h.contents, [&](const Content& c) {
            w.put_byte(c.type);
            w.put_long(c.size);
            w.put_string(c.name);
            w.put_string(c.description);
            w.put_byte(c.format);
            w.put_long(c.extra);
        });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, Header& out) {
    Reader r(bytes, pti::EMP_HEADER_REPLY, text);
    const auto party = [&] { return r.party(); };
    out = Header();
    out.fields = r.word();
    if (out.fields & Header::kSubject) out.subject = r.string();
    if (out.fields & Header::kSent) out.sent = r.time();
    if (out.fields & Header::kSender) out.sender = r.string();
    if (out.fields & Header::kAttributes) out.attributes = Attributes::from(r.word());
    if (out.fields & Header::kTotals) {
        if (out.fields & Header::kTo) out.to_total = r.word();
        if (out.fields & Header::kCopies) out.copy_total = r.word();
    }
    if (out.fields & Header::kTo) r.list(out.to, r.byte(), party);
    if (out.fields & Header::kCopies) r.list(out.copies, r.byte(), party);
    if (out.fields & Header::kReplyTo) out.reply_to = r.string();
    if (out.fields & Header::kReceived) out.received = r.time();
    if (out.fields & Header::kContents)
        r.list(out.contents, r.byte(), [&] {
            Content c;
            c.type = r.byte();
            c.size = r.long_word();
            c.name = r.string();
            c.description = r.string();
            c.format = r.byte();
            c.extra = r.long_word();
            return c;
        });
    return r.complete();
}

// ---- 0x27 ----
Bytes encode(const ReadRequest& r, HmiText text) {
    Writer w(pti::EMP_READ_CONTENTS, text);
    w.put_word(r.number);
    w.put_byte(r.content);
    w.put_count24(r.offset);
    w.put_word(r.length);
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, ReadRequest& out) {
    Reader r(bytes, pti::EMP_READ_CONTENTS, text);
    out.number = r.word();
    out.content = r.byte();
    out.offset = r.count24();
    out.length = r.word();
    return r.complete();
}

// ---- 0x28 ----
namespace { enum SendFlags : uint16_t { kRelease = 0x01, kExpiry = 0x02, kFourth = 0x04, kLater = 0x10, kSixth = 0x20 }; }

Bytes encode(const SendHeader& s, HmiText text) {
    Writer w(pti::EMP_SEND_HEADER, text);
    w.put_word(static_cast<uint16_t>((s.has_release ? kRelease : 0) | (s.has_expiry ? kExpiry : 0)));
    w.put_string(s.sender);
    w.put_string(s.subject);
    if (s.has_release) w.put_timestamp4(s.release);
    if (s.has_expiry) w.put_timestamp4(s.expiry);
    w.put_list(s.recipients, [&](const Recipient& r) {
        w.put_party(r.party);
        w.put_word(r.attributes.word());
        w.put_byte(r.type);
    });
    w.put_list(s.contents, [&](const Content& c) {
        w.put_long(c.size);
        w.put_byte(c.type);
        w.put_long(c.extra);
    });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, SendHeader& out) {
    Reader r(bytes, pti::EMP_SEND_HEADER, text);
    out = SendHeader();
    const uint16_t flags = r.word();
    out.sender = r.string();
    out.subject = r.string();
    out.has_release = flags & kRelease;
    out.has_expiry = flags & kExpiry;
    if (out.has_release) out.release = r.time();
    if (out.has_expiry) out.expiry = r.time();
    // Three fields that the original can send and whose meaning is unknown
    if (flags & kFourth) r.string();
    else if (flags & kSixth) {
        r.string();
        for (int n = r.byte(); n > 0 && r.good(); --n) r.byte();
    }
    if (flags & kLater) r.word();
    r.list(out.recipients, r.byte(), [&] {
        Recipient to;
        to.party = r.party();
        to.attributes = Attributes::from(r.word());
        to.type = r.byte();
        return to;
    });
    r.list(out.contents, r.byte(), [&] {
        Content c;
        c.size = r.long_word();
        c.type = r.byte();
        c.extra = r.long_word();
        return c;
    });
    return r.complete();
}

// ---- 0x2D ----
Bytes encode(const SendReply& reply, HmiText text) {
    Writer w(pti::EMP_SEND_REPLY, text);
    w.put_long(reply.id);
    w.put_xcount(static_cast<uint16_t>(std::min(reply.problems.size(), kMaxList)));
    for (size_t i = 0; i < reply.problems.size() && i < kMaxList; ++i) {
        w.put_xcount(reply.problems[i].recipient);
        w.put_byte(reply.problems[i].reason);
    }
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, SendReply& out) {
    Reader r(bytes, pti::EMP_SEND_REPLY, text);
    out.id = r.long_word();
    r.list(out.problems, r.xcount(), [&] {
        SendReply::Problem p{};
        p.recipient = r.xcount();
        p.reason = r.byte();
        return p;
    });
    return r.complete();
}

// ---- 0x29 ----
Bytes encode(const ContentStart& c, HmiText text) {
    Writer w(pti::EMP_SEND_CONTENTS, text);
    w.put_byte(c.content);
    w.put_string(c.name);
    w.put_string(c.description);
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, ContentStart& out) {
    Reader r(bytes, pti::EMP_SEND_CONTENTS, text);
    out.content = r.byte();
    out.name = r.string();
    out.description = r.string();
    return r.complete();
}

Bytes encode_data(uint8_t request, uint8_t content_type, const std::string& piece, HmiText text) {
    Writer w(pti::DATA, text);
    w.put_byte(request);
    if (is_text(content_type)) w.put_string(piece);
    else w.put_bytes(reinterpret_cast<const uint8_t*>(piece.data()), piece.size());
    return w.bytes();
}

bool decode_data(const Bytes& bytes, uint8_t request, uint8_t content_type, HmiText text, std::string& piece) {
    Reader r(bytes, pti::DATA, text);
    if (r.byte() != request) return false;
    piece = is_text(content_type) ? r.string() : r.rest();
    return r.complete();
}

Bytes encode_end_of_data(uint8_t request, HmiText text) {
    Writer w(pti::END_OF_DATA, text);
    w.put_byte(request);
    return w.bytes();
}

// ---- 0x25 and 0x26 ----
Bytes encode_confirmation_request(HmiText text) { return Writer(pti::EMP_GET_CONFIRMATION, text).bytes(); }

Bytes encode(const Confirmation& c, HmiText text) {
    Writer w(pti::EMP_CONFIRMATION_REPLY, text);
    for (uint8_t b : {c.result, c.first, c.second, c.bits}) w.put_byte(b);
    w.put_timestamp4(c.when);
    w.put_string(c.text);
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, Confirmation& out) {
    Reader r(bytes, pti::EMP_CONFIRMATION_REPLY, text);
    for (uint8_t* b : {&out.result, &out.first, &out.second, &out.bits}) *b = r.byte();
    out.when = r.time();
    out.text = r.string();
    return r.complete();
}

// ---- 0x2B and 0x2C ----
Bytes encode(const std::vector<Disposition>& list, HmiText text) {
    Writer w(pti::EMP_DISPOSITION, text);
    w.put_list(list, [&](const Disposition& d) {
        w.put_byte(d.action);
        w.put_word(d.number);
        if (d.action == 2) w.put_timestamp4(d.until);
    });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, std::vector<Disposition>& out) {
    Reader r(bytes, pti::EMP_DISPOSITION, text);
    r.list(out, r.byte(), [&] {
        Disposition d;
        d.action = r.byte();
        d.number = r.word();
        if (d.action == 2) d.until = r.time();
        return d;
    });
    return r.complete();
}

Bytes encode(const std::vector<DispositionResult>& list, HmiText text) {
    Writer w(pti::EMP_DISPOSITION_REPLY, text);
    w.put_list(list, [&](const DispositionResult& d) {
        w.put_word(d.number);
        w.put_byte(d.result);
    });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, std::vector<DispositionResult>& out) {
    Reader r(bytes, pti::EMP_DISPOSITION_REPLY, text);
    r.list(out, r.byte(), [&] {
        DispositionResult d;
        d.number = r.word();
        d.result = r.byte();
        return d;
    });
    return r.complete();
}

} // namespace mail
} // namespace cis
