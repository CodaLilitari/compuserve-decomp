#include "cis_mail.h"
#include <algorithm>
#include <cstdio>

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
    void put_recipient(const Recipient& r) {
        put_party(r.party);
        put_word(r.attributes.word());
        put_byte(r.type);
    }
    void put_stamp(const Stamp& s) {
        for (uint8_t b : {s.first, s.second, s.third, s.bits}) put_byte(b);
        put_timestamp4(s.when);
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
    bool empty() const { return in_.remaining() == 0; }
    bool complete() const { return good_ && empty(); }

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
    Recipient recipient() {
        Recipient r;
        r.party = party();
        r.attributes = Attributes::from(word());
        r.type = byte();
        return r;
    }
    Stamp stamp() {
        Stamp s;
        for (uint8_t* b : {&s.first, &s.second, &s.third, &s.bits}) *b = byte();
        s.when = time();
        return s;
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

// ---- Text ----
std::string write_text(uint8_t type, const std::string& lines) {
    if (type != kAsShown && type != kReformattable) return lines;
    const bool marks = type == kReformattable;
    std::string out;
    bool broken = false; // An empty line needs no second mark: the reader is at the start of a line.
    for (size_t i = 0; i < lines.size(); ++i) {
        const char c = lines[i];
        if (c == '\0' || (c == '\r' && i + 1 < lines.size() && lines[i + 1] == '\n')) continue;
        if (c == '\n' || c == '\r') {
            if (!marks) out += '\r';
            else if (!broken) out += "@b";
            out += '\n';
            broken = true;
            continue;
        }
        out += c;
        if (marks && c == '@') out += '@';
        broken = false;
    }
    return out;
}

std::string read_text(uint8_t type, const std::string& bytes) {
    std::string out;
    if (type != kReformattable) {
        for (size_t i = 0; i < bytes.size(); ++i)
            if (bytes[i] != '\r' || i + 1 == bytes.size() || bytes[i + 1] != '\n') out += bytes[i];
        return out;
    }
    bool wanted = false;  // "@b": the next line feed is a real one
    bool literal = false; // "@l" switches that on for all of them, and off again
    bool begun = false;   // Nothing but breaks since the last break
    for (size_t i = 0; i < bytes.size(); ++i) {
        const char c = bytes[i];
        if (c == '\n') {
            const char next = i + 1 < bytes.size() ? bytes[i + 1] : '\0';
            const bool space = next == ' ' || (next >= '\t' && next <= '\r');
            if (space || wanted || literal || begun) {
                out += '\n';
                begun = true;
                wanted = false;
            }
            else out += ' ';
        }
        else if (c == '@') {
            // Numbers separated by semicolons may stand between the mark and its letter.
            while (++i < bytes.size() && ((bytes[i] >= '0' && bytes[i] <= '9') || bytes[i] == ';')) {}
            if (i == bytes.size()) break;
            if (bytes[i] == '@') {
                out += '@';
                begun = false;
            }
            else if (bytes[i] == 'b') wanted = true;
            else if (bytes[i] == 'l') {
                literal = !literal;
                if (!begun) wanted = true;
            }
        }
        else if (static_cast<unsigned char>(c) >= 0x20 || c == '\t') {
            out += c;
            begun = false;
        }
    }
    return out;
}

// ---- Dates of a search ----
std::string write_dates(const DosDate* first, const DosDate* last) {
    const auto day = [](const DosDate* d) {
        char out[24] = "";
        if (d) std::snprintf(out, sizeof(out), "%02d%02d%02d", d->year - 1900, int{d->month}, int{d->day});
        return std::string(out);
    };
    return day(first) + ":" + day(last);
}

bool read_dates(const std::string& text, DosDate& first, DosDate& last) {
    first = {1980, 1, 1};
    last = {2107, 12, 31};
    const auto day = [](const std::string& s, DosDate& out) {
        if (s.empty()) return true;
        if (s.size() < 6 || s.size() > 7 || s.find_first_not_of("0123456789") != std::string::npos) return false;
        const int number = std::stoi(s), year = number / 10000;
        out = {static_cast<uint16_t>(year + (s.size() == 6 && year < 80 ? 2000 : 1900)),
               static_cast<uint8_t>(number / 100 % 100), static_cast<uint8_t>(number % 100)};
        return true;
    };
    const size_t colon = text.find(':');
    return colon != std::string::npos && day(text.substr(0, colon), first) && day(text.substr(colon + 1), last);
}

// ---- 0x20 ----
Bytes encode(const ConfigRequest& r, HmiText text) {
    Writer w(pti::EMP_GET_CONFIG, text);
    w.put_string(r.address);
    w.put_string(r.password);
    w.put_word(r.options);
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, ConfigRequest& out) {
    Reader r(bytes, pti::EMP_GET_CONFIG, text);
    out.address = r.string();
    out.password = r.string();
    out.options = r.word();
    return r.complete();
}

// ---- 0x2A ----
Bytes encode(const Config& c, HmiText text) {
    Writer w(pti::EMP_CONFIG_REPLY, text);
    w.put_stamp(c.stamp);
    for (uint16_t n : c.numbers) w.put_word(n);
    w.put_xcount(c.count);
    w.put_xcount(c.most_recipients);
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, Config& out) {
    Reader r(bytes, pti::EMP_CONFIG_REPLY, text);
    out.stamp = r.stamp();
    for (uint16_t& n : out.numbers) n = r.word();
    out.count = r.xcount();
    out.most_recipients = r.xcount();
    return r.complete();
}

// ---- 0x21 ----
Bytes encode(const SearchRequest& r, HmiText text) {
    Writer w(pti::EMP_SEARCH_MSG, text);
    w.put_byte(r.most);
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
    out.most = r.byte();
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
        w.put_string(m.subject);
        w.put_string(m.sender);
        if (reply.fields & Summary::kId) w.put_string(m.id);
        if (reply.fields & Summary::kSent) w.put_timestamp4(m.sent);
        if (reply.fields & Summary::kSize) w.put_long(m.size);
        if (reply.fields & Summary::kAttributes) w.put_word(m.attributes.word());
        if (reply.fields & Summary::kPostageDue) w.put_long(m.postage_due);
    });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, SearchReply& out) {
    Reader r(bytes, pti::EMP_SEARCH_REPLY, text);
    out.fields = r.byte();
    r.list(out.messages, r.byte(), [&] {
        Summary m;
        m.number = r.word();
        m.subject = r.string();
        m.sender = r.string();
        if (out.fields & Summary::kId) m.id = r.string();
        if (out.fields & Summary::kSent) m.sent = r.time();
        if (out.fields & Summary::kSize) m.size = r.long_word();
        if (out.fields & Summary::kAttributes) m.attributes = Attributes::from(r.word());
        if (out.fields & Summary::kPostageDue) m.postage_due = r.long_word();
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
    if (h.fields & Header::kId) w.put_string(h.id);
    if (h.fields & Header::kSent) w.put_timestamp4(h.sent);
    if (h.fields & Header::kSenderAddress) w.put_string(h.sender_address);
    if (h.fields & Header::kAttributes) w.put_word(h.attributes.word());
    if (h.fields & Header::kTotals) {
        if (h.fields & Header::kTo) w.put_word(h.to_total);
        if (h.fields & Header::kCopies) w.put_word(h.copy_total);
    }
    if (h.fields & Header::kTo) w.put_list(h.to, party);
    if (h.fields & Header::kCopies) w.put_list(h.copies, party);
    if (h.fields & Header::kInReplyTo) w.put_string(h.in_reply_to);
    if (h.fields & Header::kExpires) w.put_timestamp4(h.expires);
    if (h.fields & Header::kContents)
        w.put_list(h.contents, [&](const Content& c) {
            w.put_byte(c.number);
            w.put_long(c.size);
            w.put_string(c.description);
            w.put_string(c.file_name);
            w.put_byte(c.type);
            w.put_long(c.extra);
        });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, Header& out) {
    Reader r(bytes, pti::EMP_HEADER_REPLY, text);
    const auto party = [&] { return r.party(); };
    out = Header();
    out.fields = r.word();
    if (out.fields & Header::kId) out.id = r.string();
    if (out.fields & Header::kSent) out.sent = r.time();
    if (out.fields & Header::kSenderAddress) out.sender_address = r.string();
    if (out.fields & Header::kAttributes) out.attributes = Attributes::from(r.word());
    if (out.fields & Header::kTotals) {
        if (out.fields & Header::kTo) out.to_total = r.word();
        if (out.fields & Header::kCopies) out.copy_total = r.word();
    }
    if (out.fields & Header::kTo) r.list(out.to, r.byte(), party);
    if (out.fields & Header::kCopies) r.list(out.copies, r.byte(), party);
    if (out.fields & Header::kInReplyTo) out.in_reply_to = r.string();
    if (out.fields & Header::kExpires) out.expires = r.time();
    if (out.fields & Header::kContents)
        r.list(out.contents, r.byte(), [&] {
            Content c;
            c.number = r.byte();
            c.size = r.long_word();
            c.description = r.string();
            c.file_name = r.string();
            c.type = r.byte();
            c.extra = r.long_word();
            return c;
        });
    return r.complete();
}

// ---- 0x2E ----
Bytes encode(const RecipientsRequest& q, HmiText text) {
    Writer w(pti::EMP_READ_RECIPIENTS, text);
    w.put_word(q.number);
    w.put_word(q.first_to);
    w.put_byte(q.most_to);
    w.put_word(q.first_copy);
    w.put_byte(q.most_copies);
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, RecipientsRequest& out) {
    Reader r(bytes, pti::EMP_READ_RECIPIENTS, text);
    out.number = r.word();
    out.first_to = r.word();
    out.most_to = r.byte();
    out.first_copy = r.word();
    out.most_copies = r.byte();
    return r.complete();
}

// ---- 0x2F ----
Bytes encode(const RecipientsReply& reply, HmiText text) {
    Writer w(pti::EMP_RECIPIENTS_REPLY, text);
    for (const auto* list : {&reply.to, &reply.copies}) w.put_list(*list, [&](const Party& p) { w.put_party(p); });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, RecipientsReply& out) {
    Reader r(bytes, pti::EMP_RECIPIENTS_REPLY, text);
    for (auto* list : {&out.to, &out.copies}) r.list(*list, r.byte(), [&] { return r.party(); });
    return r.complete();
}

// ---- 0x27 and 0x31 ----
Bytes encode(const ReadRequest& q, HmiText text) {
    Writer w(q.all ? pti::EMP_RECEIVE_CONTENTS : pti::EMP_READ_CONTENTS, text);
    w.put_word(q.number);
    w.put_byte(q.content);
    w.put_count24(q.position);
    w.put_word(q.length);
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, ReadRequest& out) {
    out.all = bytes.size() > 1 && bytes[1] == pti::EMP_RECEIVE_CONTENTS;
    Reader r(bytes, out.all ? pti::EMP_RECEIVE_CONTENTS : pti::EMP_READ_CONTENTS, text);
    out.number = r.word();
    out.content = r.byte();
    out.position = r.count24();
    out.length = r.word();
    return r.complete();
}

// ---- 0x28 ----
namespace {
enum SendFlags : uint16_t {
    kRelease = 0x01, kExpiry = 0x02, kReply = 0x04,
    kUsual = 0x08,    // WinCIM sets it in every message. It brings no field.
    kMore = 0x10,     // more recipients than fit; a WORD with their number
    kUnknown = 0x20,  // only CCT240C.DLL has it: a STRING and a list of BYTEs in place of kReply
};
} // namespace

Bytes encode(const SendHeader& s, HmiText text) {
    Writer w(pti::EMP_SEND_HEADER, text);
    const bool more = s.recipients.size() > kRecipientsAtOnce;
    w.put_word(static_cast<uint16_t>(kUsual | (s.has_release ? kRelease : 0) | (s.has_expiry ? kExpiry : 0) |
                                     (s.in_reply_to.empty() ? 0 : kReply) | (more ? kMore : 0)));
    w.put_string(s.subject);
    w.put_string(s.sender);
    if (s.has_release) w.put_timestamp4(s.release);
    if (s.has_expiry) w.put_timestamp4(s.expiry);
    if (!s.in_reply_to.empty()) w.put_string(s.in_reply_to);
    if (more) w.put_word(static_cast<uint16_t>(std::min<size_t>(s.recipients.size(), 0xFFFF)));
    const auto last = s.recipients.begin() + static_cast<std::ptrdiff_t>(std::min(s.recipients.size(), kRecipientsAtOnce));
    w.put_list(std::vector<Recipient>(s.recipients.begin(), last), [&](const Recipient& r) { w.put_recipient(r); });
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
    out.subject = r.string();
    out.sender = r.string();
    out.has_release = flags & kRelease;
    out.has_expiry = flags & kExpiry;
    if (out.has_release) out.release = r.time();
    if (out.has_expiry) out.expiry = r.time();
    if (flags & kReply) out.in_reply_to = r.string();
    else if (flags & kUnknown) {
        r.string();
        for (int n = r.byte(); n > 0 && r.good(); --n) r.byte();
    }
    if (flags & kMore) out.total = r.word();
    r.list(out.recipients, r.byte(), [&] { return r.recipient(); });
    out.total = std::max(out.total, static_cast<uint16_t>(out.recipients.size()));
    r.list(out.contents, r.byte(), [&] {
        Content c;
        c.size = r.long_word();
        c.type = r.byte();
        c.extra = r.long_word();
        return c;
    });
    return r.complete();
}

// ---- 0x30 ----
Bytes encode_recipients(const SendHeader& s, size_t from, HmiText text) {
    Writer w(pti::EMP_SEND_RECIPIENTS, text);
    const size_t begin = std::min(from, s.recipients.size()), end = std::min(begin + kRecipientsAtOnce, s.recipients.size());
    w.put_byte(static_cast<uint8_t>(end - begin));
    for (size_t i = begin; i < end; ++i) w.put_recipient(s.recipients[i]);
    return w.bytes();
}

bool decode_recipients(const Bytes& bytes, HmiText text, std::vector<Recipient>& out) {
    Reader r(bytes, pti::EMP_SEND_RECIPIENTS, text);
    std::vector<Recipient> more;
    r.list(more, r.byte(), [&] { return r.recipient(); });
    if (r.complete()) out.insert(out.end(), more.begin(), more.end());
    return r.complete();
}

// ---- 0x2D ----
Bytes encode(const SendReply& reply, HmiText text) {
    Writer w(pti::EMP_SEND_REPLY, text);
    w.put_long(reply.surcharge);
    w.put_xcount(static_cast<uint16_t>(std::min(reply.problems.size(), kMaxList)));
    for (size_t i = 0; i < reply.problems.size() && i < kMaxList; ++i) {
        w.put_xcount(reply.problems[i].recipient);
        w.put_byte(reply.problems[i].reason);
    }
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, SendReply& out) {
    Reader r(bytes, pti::EMP_SEND_REPLY, text);
    out.surcharge = r.long_word();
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
    w.put_byte(c.number);
    w.put_string(c.description);
    w.put_string(c.file_name);
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, ContentStart& out) {
    Reader r(bytes, pti::EMP_SEND_CONTENTS, text);
    out.number = r.byte();
    out.description = r.string();
    out.file_name = r.string();
    return r.complete();
}

// ---- The contents ----
Bytes encode_data(uint8_t request, uint8_t type, const std::string& piece, HmiText text) {
    Writer w(pti::DATA, text);
    w.put_byte(request);
    if (is_text(type)) w.put_string(piece);
    else w.put_bytes(reinterpret_cast<const uint8_t*>(piece.data()), piece.size());
    return w.bytes();
}

Bytes encode_end(uint8_t request) { return {kProtocol, pti::DATA, request}; }

Bytes encode_abort(uint8_t request) { return {kProtocol, pti::ABORT_DATA, request}; }

Data decode_data(const Bytes& bytes, uint8_t request, uint8_t type, HmiText text, std::string& piece) {
    piece.clear();
    Reader r(bytes, pti::DATA, text);
    if (r.byte() != request || !r.good()) return Data::Unreadable;
    if (r.empty()) return Data::End;
    piece = is_text(type) ? r.string() : r.rest();
    return r.complete() ? Data::Piece : Data::Unreadable;
}

// ---- 0x25 and 0x26 ----
Bytes encode_confirmation_request() { return {kProtocol, pti::EMP_GET_CONFIRMATION}; }

Bytes encode(const Confirmation& c, HmiText text) {
    Writer w(pti::EMP_CONFIRMATION_REPLY, text);
    w.put_stamp(c.stamp);
    w.put_string(c.text);
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, Confirmation& out) {
    Reader r(bytes, pti::EMP_CONFIRMATION_REPLY, text);
    out.stamp = r.stamp();
    out.text = r.string();
    return r.complete();
}

// ---- 0x2B and 0x2C ----
Bytes encode(const Dispositions& list, HmiText text) {
    Writer w(pti::EMP_DISPOSITION, text);
    w.put_list(list, [&](const Disposition& d) {
        w.put_byte(d.action);
        w.put_word(d.number);
        if (d.action == Disposition::kKeepUntil) w.put_timestamp4(d.until);
    });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, Dispositions& out) {
    Reader r(bytes, pti::EMP_DISPOSITION, text);
    r.list(out, r.byte(), [&] {
        Disposition d;
        d.action = r.byte();
        d.number = r.word();
        if (d.action == Disposition::kKeepUntil) d.until = r.time();
        return d;
    });
    return r.complete();
}

Bytes encode(const DispositionFailures& list, HmiText text) {
    Writer w(pti::EMP_DISPOSITION_REPLY, text);
    w.put_list(list, [&](const DispositionFailure& d) {
        w.put_word(d.number);
        w.put_byte(d.reason);
    });
    return w.bytes();
}

bool decode(const Bytes& bytes, HmiText text, DispositionFailures& out) {
    Reader r(bytes, pti::EMP_DISPOSITION_REPLY, text);
    r.list(out, r.byte(), [&] {
        DispositionFailure d;
        d.number = r.word();
        d.reason = r.byte();
        return d;
    });
    return r.complete();
}

} // namespace mail
} // namespace cis
