// The line between a terminal and its host: packed text, the packet connection, the start of a
// session and the mail messages. The expected bytes come from reading WINCIM.EXE 2.0.1, CCT240C.DLL
// and CCTC230.DLL.
#include "check.h"
#include "cis_eras.h"
#include "cis_link.h"
#include "cis_mail.h"
#include "cis_start.h"

#include <algorithm>
#include <functional>
#include <random>

using cis::BPlusLink;
using cis::HmiText;
using Bytes = std::vector<uint8_t>;

namespace {

std::string unpack(const Bytes& packed) {
    std::string text;
    size_t used = 0;
    CHECK(cis::sixbit_decode(packed.data(), packed.size(), text, used));
    CHECK(used == packed.size());
    return text;
}

// Symbols, written as the characters that stand for them, packed four to three bytes
Bytes symbols(const std::string& s) {
    Bytes out;
    uint32_t bits = 0;
    int count = 0;
    for (char c : s + " ") {
        bits |= static_cast<uint32_t>(c - 0x20) << count;
        count += 6;
        if (count == 24) {
            for (int i = 0; i < 3; ++i) out.push_back(static_cast<uint8_t>(bits >> (8 * i)));
            bits = 0;
            count = 0;
        }
    }
    for (int i = 0; i < count / 6; ++i) out.push_back(static_cast<uint8_t>(bits >> (8 * i)));
    return out;
}

void packed_text() {
    // Lower case needs no mark, one capital gets "^", several are switched on with "\" and off again.
    CHECK(cis::sixbit_encode("mail") == symbols("MAIL"));
    CHECK(cis::sixbit_encode("Mail") == symbols("^MAIL"));
    CHECK(cis::sixbit_encode("GO Mail") == symbols("\\GO$M\\AIL"));
    CHECK(cis::sixbit_encode("GO") == symbols("\\GO\\"));
    CHECK(cis::sixbit_encode("a\nb") == symbols("A%B"));
    CHECK(cis::sixbit_encode("50% #1 $2") == symbols("50^.$^,1$^-2"));
    CHECK(cis::sixbit_encode("\\^`{|}~") == symbols("^<^>^@^[^\\^]^^"));
    CHECK(cis::sixbit_encode("\r\t") == symbols("#M#I"));
    CHECK(cis::sixbit_encode("\xE9t\xE9", true) == symbols("#)T#)"));
    CHECK(cis::sixbit_encode("\xC9\x80\xFF", true) == symbols("\\)#@@#J"));

    // An empty string is one zero byte; the end takes as many bytes as it needs and no more.
    CHECK(cis::sixbit_encode("") == Bytes{0});
    CHECK(cis::sixbit_encode("a").size() == 2);
    CHECK(cis::sixbit_encode("ab").size() == 3);
    CHECK(cis::sixbit_encode("abc").size() == 3);
    CHECK(cis::sixbit_encode("abcd").size() == 4);

    std::string all;
    for (int c = 1; c < 256; ++c) all.push_back(static_cast<char>(c));
    CHECK(unpack(cis::sixbit_encode(all, true)) == all);
    CHECK(unpack(cis::sixbit_encode(all.substr(0, 127))) == all.substr(0, 127));
    // Without Latin-1 the eighth bit is lost, as in the original.
    CHECK(unpack(cis::sixbit_encode("\xC1")) == "A");

    std::mt19937 dice(1995);
    for (int round = 0; round < 3000; ++round) {
        std::string text;
        for (auto n = dice() % 40; n > 0; --n) text.push_back(static_cast<char>(dice() % 3 ? "aBC dE\n%^"[dice() % 9] : 1 + dice() % 255));
        const Bytes packed = cis::sixbit_encode(text, true);
        CHECK(unpack(packed) == text);
        // Two strings in a row stay apart, and a missing end is noticed.
        Bytes two = packed;
        two.insert(two.end(), packed.begin(), packed.end());
        std::string first;
        size_t used = 0;
        CHECK(cis::sixbit_decode(two.data(), two.size(), first, used) && first == text && used == packed.size());
        CHECK(!cis::sixbit_decode(packed.data(), packed.size() - 1, first, used));
    }
}

void strings() {
    cis::HmiPacketWriter zero(2, 0x21), sixbit(2, 0x21, HmiText::Sixbit);
    zero.put_string("Re: CIM");
    zero.put_string(std::string("cut\0here", 8));
    CHECK(zero.bytes() == (Bytes{2, 0x21, 'R', 'e', ':', ' ', 'C', 'I', 'M', 0, 'c', 'u', 't', 0}));
    sixbit.put_string("ab");
    sixbit.put_byte(7);
    CHECK(sixbit.bytes() == (Bytes{2, 0x21, 0xA1, 0x08, 0x00, 7}));

    cis::HmiPacketReader r(zero.bytes().data(), zero.bytes().size());
    std::string s;
    CHECK(r.get_string(s) && s == "Re: CIM" && r.get_string(s) && s == "cut" && !r.get_string(s));
    cis::HmiPacketReader cut(zero.bytes().data(), zero.bytes().size() - 1);
    CHECK(cut.get_string(s) && !cut.get_string(s));
    cis::HmiPacketReader six(sixbit.bytes().data(), sixbit.bytes().size(), HmiText::Sixbit);
    uint8_t b = 0;
    CHECK(six.get_string(s) && s == "ab" && six.get_byte(b) && b == 7);
    cis::HmiPacketReader none(nullptr, 0);
    CHECK(!none.valid() && !none.get_string(s) && !none.get_byte(b));
}

// Two ends joined by a line that a test can spoil
struct Line {
    explicit Line(const cis::BPlusSettings& host_settings = {}, const cis::BPlusSettings& terminal_settings = {})
        : host(BPlusLink::Side::Host, host_settings), terminal(BPlusLink::Side::Terminal, terminal_settings) {}

    // Carries everything back and forth until both are silent.
    void run() {
        for (int quiet = 0; quiet < 2;) {
            Bytes down = host.take_output(), up = terminal.take_output();
            quiet = down.empty() && up.empty() ? quiet + 1 : 0;
            if (spoil) { spoil(down, true); spoil(up, false); }
            carry(terminal, down);
            carry(host, up);
        }
    }
    void carry(BPlusLink& to, const Bytes& bytes) {
        for (size_t at = 0; at < bytes.size(); at += piece) to.receive(bytes.data() + at, std::min(piece, bytes.size() - at), now);
    }
    void begin() {
        host.start(now);
        run();
        CHECK(host.ready() && terminal.ready() && host.settled() && terminal.settled());
    }

    BPlusLink host, terminal;
    std::function<void(Bytes&, bool down)> spoil;
    size_t piece = 4096;
    int64_t now = 1000;
};

Bytes message(size_t size, unsigned seed) {
    Bytes out(size);
    for (size_t i = 0; i < size; ++i) out[i] = static_cast<uint8_t>(i * 7 + seed + (i >> 8));
    return out;
}

void first_bytes() {
    BPlusLink terminal(BPlusLink::Side::Terminal);
    const uint8_t enq = 0x05;
    terminal.receive(&enq, 1, 0);
    CHECK(terminal.take_output() == (Bytes{0x10, '+', '+', 0x10, '0'}));

    // The "+" packet that BPPLUSRESPOND builds
    const Bytes settings = cis::BPlusSettings().packet();
    CHECK(settings == (Bytes{'+', 4, 4, 8, 2, 1, 1, 0x14, 0, 0xD4, 2, 0, 0, 0, 0, 2, 0, 1}));
    cis::BPlusSettings back;
    CHECK(cis::BPlusSettings::parse(settings, back) && back.packet() == settings);
    CHECK(cis::BPlusSettings::parse({'+', 1, 1}, back) && back.buffer == 0 && !back.transport);
    // The one of WINCIM.EXE (97:0560)
    CHECK(cis::Introduction::wincim_201().packets.packet() ==
          (Bytes{'+', 2, 2, 8, 1, 1, 1, 0x14, 0, 0xD4, 0, 0, 0, 0, 0, 2, 0, 1}));

    // Packets begin with the plain checksum and the number 1; the answer has the number 2.
    const Bytes from_host = cis::bplus_encode_frame({1, settings, cis::ChecksumMode::ClassicB8Bit});
    terminal.receive(from_host.data(), from_host.size(), 0);
    Bytes expected{0x10, '1'};
    const Bytes answer = cis::bplus_encode_frame({2, settings, cis::ChecksumMode::ClassicB8Bit});
    expected.insert(expected.end(), answer.begin(), answer.end());
    CHECK(terminal.take_output() == expected && !terminal.ready());
    const uint8_t ack[] = {0x10, '2'};
    terminal.receive(ack, 2, 0);
    CHECK(terminal.ready() && terminal.agreed().check == 2);

    // Both directions go on with 3, now with the CRC and the separator behind it.
    CHECK(terminal.send({1, 0x20}, 0));
    CHECK(terminal.take_output() == cis::bplus_encode_frame({3, {'L', 1, 0x20}, cis::ChecksumMode::Crc16CcittRefl}));
    const Bytes data = cis::bplus_encode_frame({3, {'L', 1, 1, 0x20}, cis::ChecksumMode::Crc16CcittRefl});
    CHECK(data.back() == cis::kBPlusRS);
    terminal.receive(data.data(), data.size(), 0);
    CHECK(terminal.take_output() == (Bytes{0x10, '3', 0x1E}));
    Bytes got;
    CHECK(terminal.next_message(got) && got == (Bytes{1, 1, 0x20}) && !terminal.next_message(got));

    // CRC-16/X-25 of "123456789" is a published value: 906E.
    const std::string nine = "123456789";
    CHECK((cis::bplus_crc16_refl(reinterpret_cast<const uint8_t*>(nine.data()), 9) ^ 0xFFFF) == 0x906E);
}

void messages() {
    for (uint8_t check : {0, 1, 2})
        for (uint8_t window : {1, 4, 5}) {
            cis::BPlusSettings host, terminal;
            host.check = check;
            host.window_send = host.window_receive = window;
            terminal.buffer = 4;
            Line line(host, terminal);
            line.piece = check * 5 + 1;
            line.begin();
            CHECK(line.host.agreed().buffer == 4 && line.terminal.agreed().check == check);
            for (size_t size : {size_t{1}, size_t{512}, size_t{513}, size_t{20000}}) {
                CHECK(line.host.send(message(size, 1), line.now) && line.terminal.send(message(size, 2), line.now));
                line.run();
                Bytes got;
                CHECK(line.terminal.next_message(got) && got == message(size, 1));
                CHECK(line.host.next_message(got) && got == message(size, 2));
                CHECK(line.host.settled() && line.terminal.settled());
            }
        }

    Line line;
    CHECK(!line.host.send({1, 2}, 0)); // Not ready
    line.begin();
    CHECK(!line.host.send({}, 0) && !line.host.send(Bytes(cis::kMaxHmiMessage + 1), 0));
    CHECK(line.host.send(message(cis::kMaxHmiMessage, 3), 0));
    line.run();
    Bytes got;
    CHECK(line.terminal.next_message(got) && got.size() == cis::kMaxHmiMessage);
}

void damaged_line() {
    std::mt19937 dice(7);
    for (int round = 0; round < 300; ++round) {
        Line line;
        line.begin();
        int left = 3; // The original gives up after five tries.
        line.spoil = [&](Bytes& bytes, bool) {
            if (bytes.empty() || left == 0 || dice() % 3) return;
            --left;
            // Answers have no check of their own, in the original either: only packets are changed.
            const uint8_t begin[] = {0x10, 'B'};
            const auto packet = std::search(bytes.begin(), bytes.end(), begin, begin + 2);
            const auto from = static_cast<size_t>(packet - bytes.begin()) + 2;
            const auto end = std::find(packet, bytes.end(), 0x1E);
            const auto length = static_cast<size_t>(end - bytes.begin()) - (packet == bytes.end() ? 0 : from);
            switch (dice() % 3) {
            case 0: if (packet != bytes.end()) bytes[from + dice() % length] ^= static_cast<uint8_t>(1 << dice() % 8); break;
            case 1: bytes.erase(bytes.begin() + static_cast<long>(dice() % bytes.size())); break;
            case 2: bytes.clear(); break;
            }
        };
        CHECK(line.host.send(message(9000, 5), line.now) && line.terminal.send(message(3000, 6), line.now));
        // Whatever got lost, the clock brings it back.
        for (int minutes = 0; minutes < 12 && !(line.host.settled() && line.terminal.settled()); ++minutes) {
            line.run();
            line.now += 31000;
            line.host.check_time(line.now);
            line.terminal.check_time(line.now);
        }
        CHECK(!line.host.failed() && !line.terminal.failed());
        Bytes got;
        CHECK(line.terminal.next_message(got) && got == message(9000, 5) && !line.terminal.next_message(got));
        CHECK(line.host.next_message(got) && got == message(3000, 6) && !line.host.next_message(got));
    }
}

void broken_partners() {
    // Nobody answers: ask five times, then give up.
    BPlusLink host(BPlusLink::Side::Host);
    host.start(0);
    int64_t now = 0;
    size_t asked = host.take_output().size();
    for (int i = 0; i < 10; ++i) {
        host.check_time(now += 30000);
        asked += host.take_output().size();
    }
    CHECK(asked == 6 && host.failed() && !host.error().empty());

    // A terminal with the old B protocol answers without "++".
    BPlusLink plain(BPlusLink::Side::Host);
    plain.start(0);
    const uint8_t old_answer[] = {0x10, '0'};
    plain.receive(old_answer, 2, 0);
    CHECK(plain.failed());

    // Packets without end
    Line line;
    line.begin();
    Bytes endless{0x05, 0x10, 'B', '3'};
    endless.resize(5000, 'x');
    for (int i = 0; i < 8 && !line.host.failed(); ++i) line.host.receive(endless.data(), endless.size(), 0);
    CHECK(line.host.failed());

    // A failure packet carries text for the user, whatever its number.
    Line second;
    second.begin();
    const Bytes gone = cis::bplus_encode_frame({8, {'F', 'E', 'G', 'o', 'n', 'e', 7}, cis::ChecksumMode::Crc16CcittRefl});
    second.terminal.receive(gone.data(), gone.size(), 0);
    CHECK(second.terminal.failed() && second.terminal.error() == "Gone");

    // Noise never does more than end the connection.
    std::mt19937 dice(3);
    for (int round = 0; round < 2000; ++round) {
        Line noisy;
        if (round % 2) noisy.begin();
        Bytes noise(dice() % 200);
        for (auto& b : noise) b = static_cast<uint8_t>(dice() % 2 ? "\x10\x05\x03\x15" "B013+;L"[dice() % 11] : dice());
        noisy.host.receive(noise.data(), noise.size(), 0);
        noisy.terminal.receive(noise.data(), noise.size(), 0);
        noisy.terminal.check_time(40000);
    }
}

void session_start() {
    cis::ProtocolStart start;
    start.version = 3;
    const std::string line = cis::format_protocol_start(start);
    // '#' + '1' + ... + ';' = 35 + 49+44+51+44+49+44+52+44+49+44+48 + 59
    CHECK(line == "#1,3,1,4,1,0;612\r");
    cis::ProtocolStart back;
    const std::string body = line.substr(0, line.size() - 1);
    CHECK(cis::parse_protocol_start(body, back) && back.version == 3 && back.text() == HmiText::ZeroEnded);
    for (const char* bad : {"", "#", "#1,3,1,4,1,0;613", "#1,3,1,4,1;520", "#1,3,1,4,1,0", "1,3,1,4,1,0;577", "#1,,1,4,1,0;561"})
        CHECK(!cis::parse_protocol_start(bad, back));
    back.strings = 0;
    CHECK(back.text() == HmiText::Sixbit);
    back.strings = 2;
    CHECK(back.text() == HmiText::SixbitLatin1);

    std::string id;
    for (const char* name : {cis::kEscIdWinCim201, cis::kEscIdCsi301Term, "#Name ends with 12"}) {
        const std::string answer = cis::format_esci_response(name);
        CHECK(cis::parse_identification(answer.substr(0, answer.size() - 1), id) && id == name);
    }
    CHECK(!cis::parse_identification("#WinCIM:2.0.1:W1", id) && !cis::parse_identification("", id));

    std::vector<uint8_t> list;
    CHECK(cis::parse_protocol_list("#1,2,10", list) && list == (std::vector<uint8_t>{1, 2, 10}));
    CHECK(cis::parse_protocol_list("#", list) && list.empty() && !cis::parse_protocol_list("#1,", list));

    // The terminal's half, one character at a time
    cis::TerminalStart terminal("#A", {{1, 3}, {2, 4}});
    auto feed = [&](const std::string& s) {
        std::string answer;
        for (char c : s) answer += terminal.receive(static_cast<uint8_t>(c));
        return answer;
    };
    CHECK(feed("Welcome\r\n\x1bI") == "#A100\r");
    CHECK(terminal.text() == "Welcome\n");
    CHECK(feed("\x1b[>0q") == "#1,2\r" && feed("\x1b[>2q") == "#2\r" && feed("\x1b[>9q") == "#\r");
    CHECK(feed("\x05") == "\x10++\x10" "0");
    CHECK(feed("\x1b[2J\x1b[>1;2q").empty());
    CHECK(feed("\x1b[>2;2p").substr(0, 6) == "#2,4,1" && !terminal.started());
    CHECK(feed("\x15").empty() && !terminal.started()); // The host did not understand and asks again.
    CHECK(!feed("\x1b[>2;2p").empty() && feed("\x06").empty() && terminal.started());
    CHECK(terminal.protocol().protocol == 2 && terminal.protocol().version == 4);

    cis::TerminalStart other("#X", {{1, 3}});
    for (char c : std::string("\x1b[>7;7p")) CHECK(other.receive(static_cast<uint8_t>(c)).empty());
    CHECK(other.refused() && !other.started());

    // WinCIM 2.0.1 from the first question to the first message
    const auto wincim = cis::Introduction::wincim_201();
    cis::TerminalStart real(wincim.identification, wincim.protocols, wincim.strings);
    std::string said;
    for (char c : std::string("\x1bI\x1b[>0q\x1b[>1;1p\x06")) said += real.receive(static_cast<uint8_t>(c));
    CHECK(said == cis::format_esci_response(cis::kEscIdWinCim201) + "#1,2,3,6,8,10,11\r#1,3,1,4,2,0;613\r");
    CHECK(real.started() && real.protocol().text() == HmiText::SixbitLatin1);
    CHECK(wincim.switches == ";HMI*PC3/INT:60" && wincim.host_name == "CISAGREE");

    const auto text = HmiText::ZeroEnded;
    CHECK(cis::encode_hello(text) == (Bytes{1, 0x20, 0x14, 1}));
    CHECK(cis::encode_go("CIS:MAILHMI", text) == (Bytes{1, 0x24, 'C', 'I', 'S', ':', 'M', 'A', 'I', 'L', 'H', 'M', 'I', 0}));
    CHECK(cis::encode_invoke(2) == (Bytes{1, 9, 2}) && cis::encode_invoke_response({2, 4}) == (Bytes{2, 0x0A, 4}));
    uint8_t protocol = 0;
    CHECK(cis::decode_invoke({1, 9, 2}, protocol) && protocol == 2);
    CHECK(!cis::decode_invoke({1, 9}, protocol) && !cis::decode_invoke({1, 9, 1}, protocol) && !cis::decode_invoke({1, 1, 2}, protocol));
    cis::Welcome welcome;
    welcome.flags = cis::Welcome::kMail;
    welcome.when = {{1995, 11, 26}, 14, 32, 18};
    welcome.port = "T01";
    welcome.service = "CIS";
    welcome.mail = 3;
    // DOS time, then DOS date (93:079B)
    CHECK(cis::encode(welcome, text) == (Bytes{1, 0x21, 1, 0, 0x09, 0x74, 0x7A, 0x1F, 'T', '0', '1', 0, 'C', 'I', 'S', 0, 0, 3}));
    for (uint16_t flags : {1, 0x41})
        for (HmiText as : {text, HmiText::SixbitLatin1}) {
            welcome.flags = flags;
            welcome.extra = "one";
            const Bytes bytes = cis::encode(welcome, as);
            cis::Welcome got;
            CHECK(cis::decode(bytes, as, got) && got.mail == 3 && got.service == "CIS" && got.when.second == 18);
            CHECK(got.extra == (flags & 0x40 ? "one" : ""));
            CHECK(!cis::decode(Bytes(bytes.begin(), bytes.end() - 1), as, got));
        }
}

template <class T> T back(const Bytes& bytes, HmiText text) {
    T out{};
    CHECK(cis::mail::decode(bytes, text, out));
    // Neither a missing byte nor an extra one is accepted.
    T other{};
    CHECK(!cis::mail::decode(Bytes(bytes.begin(), bytes.end() - 1), text, other));
    Bytes longer = bytes;
    longer.push_back(1);
    CHECK(!cis::mail::decode(longer, text, other));
    return out;
}

// What WinCIM 2.0.1 sends, written out by hand from its functions at 89:0928 to 89:1F34 and the
// places that call them
void wincim_mail() {
    using namespace cis::mail;
    const auto text = HmiText::ZeroEnded;
    CHECK(encode(ConfigRequest(), text) == (Bytes{2, 0x20, 0, 0, 0, 0}));
    CHECK(encode(SearchRequest(), text) == (Bytes{2, 0x21, 10, 0, 0, 0x1C, 1, 5, 0}));
    SearchRequest more;
    more.after = 0x0102;
    more.terms.push_back({SearchTerm::kDates, "950301:"});
    CHECK(encode(more, text) == (Bytes{2, 0x21, 10, 2, 1, 0x1C, 2, 5, 0, 6, '9', '5', '0', '3', '0', '1', ':', 0}));
    CHECK(encode(HeaderRequest{7}, text) == (Bytes{2, 0x23, 7, 0, 0xF7, 3}));
    RecipientsRequest others;
    others.number = 7;
    others.first_to = 33;
    others.most_to = 32;
    CHECK(encode(others, text) == (Bytes{2, 0x2E, 7, 0, 33, 0, 32, 0, 0, 0}));
    ReadRequest read;
    read.number = 7;
    read.content = 1;
    CHECK(encode(read, text) == (Bytes{2, 0x27, 7, 0, 1, 1, 0, 0, 0xE8, 3}));
    read.all = true;
    read.position = 0x010203;
    CHECK(encode(read, text) == (Bytes{2, 0x31, 7, 0, 1, 3, 2, 1, 0xE8, 3}));
    CHECK(encode_abort(0x31) == (Bytes{2, 5, 0x31}));

    SendHeader send;
    send.subject = "Hi";
    send.sender = "Ann";
    send.recipients = {{{"Ben", "70000,1002"}, {}, 0}};
    Content body;
    body.size = 4;
    body.type = kReformattable;
    send.contents = {body};
    const Bytes to{'B', 'e', 'n', 0, '7', '0', '0', '0', '0', ',', '1', '0', '0', '2', 0, 1, 0, 0};
    const auto joined = [](std::initializer_list<Bytes> parts) {
        Bytes all;
        for (const auto& p : parts) all.insert(all.end(), p.begin(), p.end());
        return all;
    };
    const Bytes names{'H', 'i', 0, 'A', 'n', 'n', 0}, contents{1, 4, 0, 0, 0, 5, 0, 0, 0, 0};
    CHECK(encode(send, text) == joined({{2, 0x28, 8, 0}, names, {1}, to, contents}));
    send.has_expiry = true;
    send.expiry = {{1995, 12, 24}, 0, 0, 0};
    send.in_reply_to = "X";
    CHECK(encode(send, text) == joined({{2, 0x28, 14, 0}, names, {0, 0, 0x98, 0x1F, 'X', 0, 1}, to, contents}));
    // Sixteen recipients travel in the message, the others behind it.
    send.has_expiry = false;
    send.in_reply_to.clear();
    send.recipients.assign(18, send.recipients[0]);
    Bytes first = joined({{2, 0x28, 0x18, 0}, names, {18, 0, 16}});
    for (int i = 0; i < 16; ++i) first = joined({first, to});
    CHECK(encode(send, text) == joined({first, contents}));
    CHECK(encode_recipients(send, 16, text) == joined({{2, 0x30, 2}, to, to}));

    CHECK(encode(ContentStart(), text) == (Bytes{2, 0x29, 1, 0, 0}));
    CHECK(encode_data(0x29, kReformattable, "Hi", text) == (Bytes{2, 4, 0x29, 'H', 'i', 0}));
    CHECK(encode_data(0x29, kBinary, std::string("H\0i", 3), text) == (Bytes{2, 4, 0x29, 'H', 0, 'i'}));
    CHECK(encode_end(0x29) == (Bytes{2, 4, 0x29}) && encode_abort(0x29) == (Bytes{2, 5, 0x29}));
    CHECK(encode(Dispositions{{Disposition::kDelete, 9, {}}}, text) == (Bytes{2, 0x2B, 1, 4, 9, 0}));
    CHECK(encode(Dispositions{{Disposition::kKeepUntil, 9, {{1995, 12, 24}, 0, 0, 0}}}, text) ==
          (Bytes{2, 0x2B, 1, 2, 9, 0, 0, 0, 0x98, 0x1F}));
    CHECK(encode_confirmation_request() == (Bytes{2, 0x25})); // Only the libraries have this one.
}

void mail_messages() {
    using namespace cis::mail;
    const cis::DosTimestamp when{{1996, 11, 26}, 14, 32, 18};
    CHECK(Attributes::from(0xD1).importance == 1 && Attributes::from(0xD1).sensitivity == 2);
    CHECK(Attributes::from(0xD1).receipt && Attributes::from(0xD1).word() == 0xD1 && Attributes().word() == 1);

    for (HmiText text : {HmiText::ZeroEnded, HmiText::Sixbit, HmiText::SixbitLatin1}) {
        CHECK(back<ConfigRequest>(encode(ConfigRequest{"a", "b", 7}, text), text).options == 7);
        Config config;
        config.stamp.when = when;
        config.numbers = {{1, 2, 3, 4, 5, 6, 7}};
        config.most_recipients = 300;
        CHECK(back<Config>(encode(config, text), text).numbers[6] == 7 && back<Config>(encode(config, text), text).most_recipients == 300);
        SearchRequest search;
        search.terms.push_back({SearchTerm::kSubject, "cim"});
        CHECK(back<SearchRequest>(encode(search, text), text).terms[1].value == "cim");
        CHECK(back<HeaderRequest>(encode(HeaderRequest{7, 0x3FF}, text), text).fields == 0x3FF);
        for (bool all : {false, true}) {
            const auto got = back<ReadRequest>(encode(ReadRequest{7, 2, 0x010203, 500, all}, text), text);
            CHECK(got.position == 0x010203 && got.length == 500 && got.all == all);
        }

        SearchReply list;
        for (uint8_t fields = 0; fields < 0x20; ++fields) {
            list.fields = fields;
            list.messages.assign(3, {7, "Lunch?", "Ann Bell", "ID7", when, 1234, Attributes::from(0x41), 15});
            const auto got = back<SearchReply>(encode(list, text), text);
            CHECK(got.messages.size() == 3 && got.messages[2].sender == "Ann Bell" && got.messages[2].subject == "Lunch?");
            CHECK(got.messages[1].id == (fields & 1 ? "ID7" : "") && got.messages[1].size == (fields & 4 ? 1234u : 0u));
            CHECK(got.messages[1].postage_due == (fields & 16 ? 15u : 0u));
        }
        Header header;
        header.id = "ID7";
        header.sent = header.expires = when;
        header.sender_address = "70000,1001";
        header.attributes.receipt = true;
        header.to_total = 1;
        header.copy_total = 2;
        header.to = {{"Me", "70000,1234"}};
        header.copies = {{"A", "1,2"}, {"B", "3,4"}};
        header.in_reply_to = "ID3";
        header.contents = {{1, 1234, "", "", kReformattable, 0}, {2, 99, "The plan", "PLAN.GIF", kGif, 7}};
        for (uint16_t fields = 0; fields < 0x400; ++fields) {
            header.fields = fields;
            const auto got = back<Header>(encode(header, text), text);
            CHECK(got.fields == fields && got.contents.size() == (fields & Header::kContents ? 2u : 0u));
            CHECK(got.copies.size() == (fields & Header::kCopies ? 2u : 0u));
            CHECK(got.copy_total == ((fields & 0x120) == 0x120 ? 2 : 0));
            CHECK(got.in_reply_to == (fields & Header::kInReplyTo ? "ID3" : ""));
            CHECK(!(fields & Header::kContents) || got.contents[1].file_name == "PLAN.GIF");
        }
        CHECK(back<RecipientsRequest>(encode(RecipientsRequest{7, 33, 32, 4, 5}, text), text).first_copy == 4);
        CHECK(back<RecipientsReply>(encode(RecipientsReply{{}, {{"A", "1,2"}}}, text), text).copies[0].address == "1,2");

        SendHeader send;
        send.sender = "Me";
        send.subject = "Re: Lunch?";
        send.has_expiry = true;
        send.expiry = when;
        send.recipients = {{{"Ann Bell", "70000,1001"}, Attributes::from(0x08), 0}, {{"", "1,2"}, {}, 1}};
        send.contents = {header.contents[0]};
        const auto sent = back<SendHeader>(encode(send, text), text);
        CHECK(sent.has_expiry && !sent.has_release && sent.expiry.minute == 32 && sent.recipients[1].type == 1);
        CHECK(sent.recipients[0].attributes.sensitivity == 1 && sent.contents[0].size == 1234 && sent.total == 2);
        send.recipients.resize(40);
        const auto many = back<SendHeader>(encode(send, text), text);
        CHECK(many.total == 40 && many.recipients.size() == 16);
        std::vector<Recipient> rest;
        CHECK(decode_recipients(encode_recipients(send, 32, text), text, rest) && rest.size() == 8);
        CHECK(!decode_recipients({2, 0x30, 1}, text, rest) && rest.size() == 8);

        const auto answered = back<SendReply>(encode(SendReply{77, {{1, 4}, {200, 5}}}, text), text);
        CHECK(answered.surcharge == 77 && answered.problems[1].recipient == 200 && answered.problems[1].reason == 5);
        Confirmation sure;
        sure.stamp = {1, 2, 3, 4, when};
        sure.text = "77";
        CHECK(back<Confirmation>(encode(sure, text), text).text == "77");
        CHECK(back<ContentStart>(encode(ContentStart{1, "x", "A.TXT"}, text), text).file_name == "A.TXT");
        CHECK(back<Dispositions>(encode(Dispositions{{4, 3, {}}, {2, 4, when}}, text), text)[1].until.hour == 14);
        CHECK(back<DispositionFailures>(encode(DispositionFailures{{3, 1}}, text), text)[0].reason == 1);

        std::string piece;
        for (uint8_t type : {kAsShown, kGif, kTextFile, kReformattable}) {
            CHECK(decode_data(encode_data(0x31, type, "a\nb", text), 0x31, type, text, piece) == Data::Piece && piece == "a\nb");
            CHECK(decode_data(encode_end(0x31), 0x31, type, text, piece) == Data::End && piece.empty());
            CHECK(decode_data(encode_data(0x31, type, "a", text), 0x29, type, text, piece) == Data::Unreadable);
        }
        // After 0x27, a text that has nothing more to give is an empty string.
        CHECK(decode_data(encode_data(0x27, kAsShown, "", text), 0x27, kAsShown, text, piece) == Data::Piece && piece.empty());
    }

    // The fields that only CCT240C.DLL can send are read over.
    cis::HmiPacketWriter w(2, 0x28);
    w.put_word(0x30);
    for (const char* s : {"Subject", "Me", "extra"}) w.put_string(s);
    for (int b : {2, 8, 9}) w.put_byte(static_cast<uint8_t>(b));
    w.put_word(5);
    w.put_byte(0);
    w.put_byte(0);
    CHECK(back<SendHeader>(w.bytes(), HmiText::ZeroEnded).subject == "Subject");
}

void mail_text() {
    using namespace cis::mail;
    const std::string lines = "Hi Ben,\n\nmail me @home.\n\n\nAnn\n";
    CHECK(write_text(kAsShown, lines) == "Hi Ben,\r\n\r\nmail me @home.\r\n\r\n\r\nAnn\r\n");
    CHECK(write_text(kReformattable, lines) == "Hi Ben,@b\n\nmail me @@home.@b\n\n\nAnn@b\n");
    CHECK(write_text(kBinary, "a\nb") == "a\nb");
    for (uint8_t type : {kAsShown, kReformattable, kTextFile})
        for (const std::string& s : {lines, std::string(), std::string("\n"), std::string("a\n b"), std::string("@"), std::string("\n\nx@@y@b\n")}) {
            CHECK(read_text(type, write_text(type, s)) == s);
            CHECK(read_text(type, write_text(type, write_text(kAsShown, s))) == s); // CR LF comes to the same.
        }
    // Without a mark a line feed is a place to wrap, unless white space or an empty line follows.
    CHECK(read_text(kReformattable, "one\ntwo@b\nthree\n  four\n\nfive") == "one two\nthree\n  four\n\nfive");
    CHECK(read_text(kReformattable, "@l\na\nb@l\nc") == "\na\nb\nc");
    CHECK(read_text(kReformattable, "x@12;3by@") == "xy");
}

void hostile_files() {
    // A picture with a table of four colors that uses color 255 used to read past the table.
    uint8_t palette[768] = {};
    std::vector<uint8_t> pixels(16, 1);
    Bytes gif = cis::gif_encode_indexed(4, 4, pixels.data(), palette, 2);
    cis::ImageRGBA image;
    CHECK(cis::gif_decode(gif.data(), gif.size(), image) && image.rgba.size() == 64);
    Bytes local(gif.begin(), gif.begin() + 6);
    for (int b : {4, 0, 4, 0, 0, 0, 0}) local.push_back(static_cast<uint8_t>(b)); // No common table
    for (int b : {0x2C, 0, 0, 0, 0, 4, 0, 4, 0, 0x81}) local.push_back(static_cast<uint8_t>(b)); // Four own colors
    local.resize(local.size() + 12, 9);
    for (int b : {8, 6, 0x00, 0xFF, 0xFD, 0xFB, 0x03, 0x04, 0, 0x3B}) local.push_back(static_cast<uint8_t>(b));
    CHECK(cis::gif_decode(local.data(), local.size(), image) && image.width == 4);
    // Thirteen bytes that ask for 17 gigabytes
    Bytes huge(gif.begin(), gif.end());
    for (int i = 6; i < 10; ++i) huge[static_cast<size_t>(i)] = 0xFF;
    CHECK(!cis::gif_decode(huge.data(), huge.size(), image));

    // A deleted folder and the bytes nobody understands survive.
    cis::CabinetFile cabinet;
    cabinet.folders = {{"GENERAL", "GENERAL", {{1, 2, 3, 4, 5, 6, 7, 8}}}, {"", "OLD", {}}, {"RETRO", "RETRO", {}}};
    const Bytes stored = cis::cabinet_serialize(cabinet);
    cis::CabinetFile again;
    CHECK(cis::cabinet_parse(stored.data(), stored.size(), again) && again.folders.size() == 3);
    CHECK(again.folders[0].reserved[7] == 8 && cis::cabinet_serialize(again) == stored);
}

} // namespace

int main() {
    packed_text();
    strings();
    first_bytes();
    messages();
    damaged_line();
    broken_partners();
    session_start();
    wincim_mail();
    mail_messages();
    mail_text();
    hostile_files();
    std::puts("Packed text, packets, session start and mail messages: all correct.");
}
