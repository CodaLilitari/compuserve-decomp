#include "cis_session.h"
#include "cis_start.h"
#include "hmi_channel.h"
#include "stream.h"
#include <algorithm>
#include <cctype>
#include <random>

namespace cis {

namespace {

using Bytes = std::vector<uint8_t>;

constexpr int kSendTime = 30000;
constexpr int kLoginTime = 60000;  // for each line that a person may have to type
constexpr int kLoginTries = 3;
constexpr size_t kMaxRecipients = 200;
constexpr size_t kMaxListed = 32; // recipients in a header; the terminal asks for more with 0x2E
constexpr size_t kMaxParts = 20;
constexpr uint16_t kMaxPiece = 8000; // of a content
constexpr size_t kMaxForumMessages = 500;
constexpr size_t kMaxChatLines = 200;

// Reasons in a FAILURE. The original shows the text behind them.
constexpr uint8_t kReasonUnknown = 1;     // no such message, page and so on
constexpr uint8_t kReasonBad = 2;         // the request makes no sense
constexpr uint8_t kReasonUnsupported = 3; // the server cannot do that

std::string to_upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

std::string shortened(const std::string& s, size_t most) { return s.size() > most ? s.substr(0, most) : s; }

// Whether the text holds what was searched for, in capitals or not
bool contains(const std::string& text, const std::string& wanted) {
    return to_upper(text).find(to_upper(wanted)) != std::string::npos;
}

// A small emblem as CompuServe RLE, 256 by 192
Bytes sample_rle() {
    const int W = 256, H = 192;
    Bytes mono(W * H, 0);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const bool border = x < 4 || x >= W - 4 || y < 4 || y >= H - 4 ||
                                (x >= 10 && x < W - 10 && (y == 10 || y == H - 11)) ||
                                (y >= 10 && y < H - 10 && (x == 10 || x == W - 11));
            const int dx = x - W / 2, dy = y - H / 2, r2 = dx * dx + dy * dy;
            const bool globe = (r2 >= 36 * 36 && r2 <= 44 * 44) ||
                               (r2 < 36 * 36 && (std::abs(dy) < 2 || std::abs(dx) < 2 ||
                                                 (std::abs(dy) == 18 && std::abs(dx) < 31)));
            const bool horizon = (y == 32 || y == H - 33) && x >= 24 && x < W - 24;
            mono[static_cast<size_t>(y * W + x)] = border || globe || horizon;
        }
    }
    return rle_encode(mono.data(), W, H);
}

// The same idea as a GIF, 64 by 48
Bytes sample_gif() {
    const int W = 64, H = 48;
    const uint8_t palette[256 * 3] = {12, 36, 74, 24, 132, 148, 232, 186, 64, 244, 248, 255};
    Bytes pixels(W * H, 0);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const int r2 = (x - 32) * (x - 32) + (y - 24) * (y - 24);
            uint8_t& p = pixels[static_cast<size_t>(y * W + x)];
            if (x < 2 || x >= W - 2 || y < 2 || y >= H - 2) p = 2;
            else if (r2 < 8 * 8) p = 3;
            else if (r2 < 16 * 16) p = 1;
        }
    }
    return gif_encode_indexed(W, H, pixels.data(), palette, 2);
}

HmiPacketWriter success(uint8_t cap, uint8_t request, HmiText text) {
    HmiPacketWriter w(cap, pti::SUCCESS, text);
    w.put_byte(request);
    return w;
}

Bytes failure(uint8_t cap, uint8_t request, uint8_t reason, const std::string& why, HmiText text) {
    HmiPacketWriter w(cap, pti::FAILURE, text);
    w.put_byte(request);
    w.put_byte(reason);
    w.put_string(why);
    return w.bytes();
}

Bytes notice(uint8_t cap, const std::string& s, HmiText text) {
    HmiPacketWriter w(cap, pti::NOTICE, text);
    w.put_byte(0);
    w.put_string(s);
    return w.bytes();
}

// The part of a connection that is still lines of text
class TextLine {
public:
    TextLine(net::Stream& line, const std::atomic<bool>& running) : line_(line), running_(running) {}

    bool write(const std::string& s) { return line_.send(Bytes(s.begin(), s.end()), kSendTime); }
    // Up to the next CR, without it and without other control characters. Backspace works.
    bool read(std::string& out, int milliseconds, size_t most = 200) {
        out.clear();
        const int64_t until = clock_ms() + milliseconds;
        while (running_ && clock_ms() < until) {
            while (at_ < buffer_.size()) {
                const char c = static_cast<char>(buffer_[at_++]);
                if (c == '\r') return true;
                if (c == '\b' && !out.empty()) out.pop_back();
                else if (static_cast<unsigned char>(c) >= 0x20) out.push_back(c);
                if (out.size() > most) return false;
            }
            buffer_.clear();
            at_ = 0;
            if (!line_.receive(buffer_, 200)) return false;
        }
        return false;
    }
    Bytes rest() { return Bytes(buffer_.begin() + static_cast<std::ptrdiff_t>(at_), buffer_.end()); }

private:
    net::Stream& line_;
    const std::atomic<bool>& running_;
    Bytes buffer_;
    size_t at_ = 0;
};

} // namespace

struct CisServer::Visit {
    Member member;
    std::string handle; // in the CB simulator
    HmiText text = HmiText::ZeroEnded;
    DosTimestamp last_time; // the visit before this one

    // A message on its way in
    bool sending = false;
    MailItem item;
    uint32_t size = 0;               // as announced
    size_t recipients = 0;           // as announced; those behind the 16th come one by one
    std::vector<bool> complete;      // the contents
    int part = -1;                   // the one that is arriving
    mail::Confirmation confirmation; // what became of the last one

    // A content on its way out, after 0x31
    MailPtr reading;
    size_t read_part = 0, read_at = 0, read_length = 0;

    Visit() { finish(Store::Delivery::Failed, "No message was sent."); }
    void finish(Store::Delivery result, const std::string& why) {
        sending = false;
        item = MailItem();
        confirmation = mail::Confirmation();
        confirmation.stamp.first = static_cast<uint8_t>(result);
        confirmation.stamp.when = host_time();
        confirmation.text = why;
    }
    // The same when all recipients were accepted. WinCIM never asks how it went, so it is told.
    Bytes lost(Store::Delivery result, const std::string& why) {
        finish(result, why);
        return notice(mail::kProtocol, why, text);
    }
    Bytes next_piece() {
        const MailPart& p = reading->parts[read_part];
        const std::string piece = p.bytes.substr(read_at, read_length);
        read_at += piece.size();
        if (!piece.empty()) return mail::encode_data(pti::EMP_RECEIVE_CONTENTS, p.type, piece, text);
        reading.reset();
        return mail::encode_end(pti::EMP_RECEIVE_CONTENTS);
    }
};

CisServer::CisServer() {
    seed_default_content();
}

CisServer::~CisServer() { stop(); }

void CisServer::seed_default_content() {
    pages_ = {
        { "CIS:MAIN", "CompuServe Information Service - Main Menu", {
            { "Explore Services & Forums", "CIS:FORUMS" },
            { "Computers & Retrocomputing",  "CIS:COMPUTERS" },
            { "CompuServe Mail (EasyPlex)","CIS:MAIL" },
            { "CB Simulator (Band A)",     "CIS:CBHMI" },
            { "Sample News & Weather",     "CIS:NEWS" },
            { "Sample Stock Quotes",       "CIS:QUOTES" },
            { "Member Services (FREE)",    "CIS:HELP" },
        }},
        { "CIS:FORUMS", "CompuServe Forums (SIGs)", {
            { "RetroComputing & PDP-10 Forum", "CIS:RETRO" },
            { "WinCIM / CSi Support Forum",    "CIS:WINCIM" },
            { "Graphics & GIF/RLE Forum",      "CIS:GRAPHICS" },
            { "Return to Main Menu",           "CIS:MAIN" },
        }},
        { "CIS:COMPUTERS", "Computers & Software Directory", {
            { "IBM / DOS / Windows Forums",    "CIS:IBM" },
            { "Apple II & VIDTEX Archive",     "CIS:APPLE" },
            { "File Finder Database",          "CIS:FILEFINDERS" },
        }},
        { "CIS:HELP", "Member Services & Support (FREE)", {
            { "Gateway Status: Online (HMI*PC3 + B+ CRC-16)", "CIS:MAIN" },
            { "Protocol Info: CAP 1/2/3/6/10 + RTC",          "CIS:FORUMS" },
        }},
    };

    const DosTimestamp first{{1995, 3, 15}, 21, 30, 0}, second{{1995, 3, 16}, 14, 10, 0};
    forum_msgs_ = {
        { next_forum_id_++, "RetroComputing", "Vespera", "70000,1001", "Welcome to CompuServe Revival HMI/B+",
          "Connected over clean-room B+ packets and Host-Micro Interface CAP 0x03 (FAP).", first },
        { next_forum_id_++, "PDP-10 / TOPS-10", "Coda Lilitari", "70000,1002", "SIXBIT & SC-40 Notes",
          "WinCIM CCTC230.DLL still packs SIXBIT 4-chars/24-bit on the wire -- direct heritage from DEC PDP-10 TOPS-10!", second },
    };
    cb_lines_ = {
        { 1, "SysOp-CIS", "Welcome to CB Simulator Band A, Ch 1 (General Chat)." },
        { 1, "Vespera",   "Tuning in on CB Band A, Ch 1 -- carrier locked and clear!" },
    };
    // Invented numbers and stories, there to show how these services look
    quotes_ = {
        { "HRB",  "H&R Block, Inc. (sample)",         "41.75", "+0.62" },
        { "CSRV", "CompuServe Corporation (sample)",  "29.50", "+1.25" },
        { "DEC",  "Digital Equipment Corp. (sample)", "52.12", "+0.88" },
    };
    news_stories_ = {
        { "Sample story: Classic HMI/B+ and native Win32 access",
          "This server speaks to B+ terminals and to the Win32 desktops of this project." },
        { "Sample story: GIF87a & VIDTEX RLE graphics",
          "The decoders of this project read CompuServe 256x192 RLE streams and GIF87a pictures." },
    };
}

void CisServer::add_samples() {
    std::string error;
    store_.set_member("70000,1234", "Sample Member", "demo", error);
    store_.set_member("70000,1001", "Vespera", "demo", error);
    MailItem letter;
    letter.sender = {"70000,1001", "Vespera"};
    letter.subject = "Welcome to CompuServe Mail (EasyPlex)";
    letter.sent = {{1995, 3, 15}, 21, 30, 0};
    letter.recipients = {{{"Sample Member", "70000,1234"}, {}, 0}};
    letter.id = "WELCOME";
    letter.parts = {{mail::kReformattable, "", "",
                     mail::write_text(mail::kReformattable, "Your clean-room CompuServe mailbox is active via EMP (CAP 0x02).\n"
                                                            "Try GO FORUMS or CB Simulator!")}};
    store_.deliver("70000,1234", letter);
}

bool CisServer::start(const std::string& bind_host, uint16_t port) {
    stop();
    auto listener = std::make_unique<net::Listener>();
    if (!listener->open(bind_host, port)) return false;
    bound_port_ = listener->port();
    listener_ = std::move(listener);
    stopping_.store(false);
    running_.store(true);
    accept_thread_ = std::thread(&CisServer::accept_loop, this);
    return true;
}

void CisServer::stop() {
    running_.store(false);
    if (accept_thread_.joinable()) accept_thread_.join();
    listener_.reset();
}

size_t CisServer::forum_message_count() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return forum_msgs_.size();
}
size_t CisServer::mail_count() const {
    size_t sum = 0;
    for (const auto& m : store_.members()) sum += store_.list(m.id).size();
    return sum;
}
size_t CisServer::cb_line_count() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return cb_lines_.size();
}

void CisServer::accept_loop() {
    auto clear_finished = [this] {
        connections_.remove_if([](Connection& c) {
            if (c.done) c.thread.join();
            return c.done.load();
        });
    };
    while (running_) {
        clear_finished();
        auto line = listener_->accept(200);
        if (!line) continue;
        line->set_cancel(&stopping_);
        if (connections_.size() >= kMaxConnections) {
            const std::string busy = "\r\nAll lines are busy. Please try again later.\r\n";
            line->send(Bytes(busy.begin(), busy.end()), 200);
            continue;
        }
        connections_.emplace_back();
        Connection& c = connections_.back();
        c.thread = std::thread([this, &c, stream = std::shared_ptr<net::Stream>(std::move(line))] {
            serve(*stream);
            stream->close();
            c.done.store(true);
        });
    }
    // Everyone gets a moment to hear the good-bye; whoever does not listen is cut off.
    const int64_t until = clock_ms() + 3000;
    while (!connections_.empty()) {
        clear_finished();
        if (clock_ms() > until) stopping_.store(true);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
}

void CisServer::serve(net::Stream& stream) {
    TextLine line(stream, running_);
    Visit visit;
    std::string text;

    // The prompts are the ones the original's logon looks for (CCT240C.DLL, 58:0F0D to 58:0F21).
    if (!line.write("CompuServe Information Service (clean-room revival server)\r\n\r\nHost Name: ")) return;
    if (!line.read(text, kLoginTime)) return;
    for (int tries = 0;; ++tries) {
        if (tries == kLoginTries) {
            line.write("\r\nToo many tries. Good-bye.\r\n");
            return;
        }
        std::string id, password;
        if (!line.write(tries ? "\r\nUser ID: " : "\r\n\r\nUser ID: ") || !line.read(id, kLoginTime)) return;
        if (!line.write("\r\nPassword: ") || !line.read(password, kLoginTime)) return;
        // Terminals add switches such as ";HMI*PC3" to the number.
        if (store_.sign_on(id.substr(0, id.find(';')), password, visit.member)) break;
        // WinCIM's logon script looks for "? LOG" and "INE".
        if (!line.write("\r\n? LOGINE The member number or the password is wrong.\r\n")) return;
    }
    visit.handle = visit.member.name.empty() ? visit.member.id : visit.member.name;
    visit.last_time = store_.visit(visit.member.id);

    // Who is there, and which protocols does it have? (cis_start.h)
    std::string identification;
    std::vector<uint8_t> protocols;
    if (!line.write("\r\n\x1bI") || !line.read(text, 20000) || !parse_identification(text, identification)) {
        line.write("\r\nThis service needs a terminal with HMI, such as WinCIM.\r\n");
        return;
    }
    if (!line.write("\x1b[>0q") || !line.read(text, 20000, 1000) || !parse_protocol_list(text, protocols)) return;
    const auto known = [&](uint8_t id) { return std::find(protocols.begin(), protocols.end(), id) != protocols.end(); };
    const uint8_t first = known(1) ? 1 : 2;
    if (!known(first)) {
        line.write("\r\nThis terminal has neither the menu nor the mail protocol.\r\n");
        return;
    }
    ProtocolStart start;
    for (int tries = 0;; ++tries) {
        const std::string number = std::to_string(first);
        if (tries == kLoginTries || !line.write("\x1b[>" + number + ";" + number + "p") || !line.read(text, 20000)) return;
        if (parse_protocol_start(text, start) && start.protocol == first && start.transport == 1) break;
        if (!line.write("\x15")) return;
    }
    if (!line.write("\x06")) return;
    visit.text = start.text();

    HmiChannel channel(stream, BPlusLink::Side::Host);
    if (!channel.open(line.rest(), 20000)) return;

    int64_t idle_until = clock_ms() + idle_ms_;
    std::string good_bye = "The service is closing down.";
    while (running_) {
        // While the pieces of a letter go out, the terminal can still change its mind.
        if (visit.reading) {
            if (!channel.send(visit.next_piece(), kSendTime)) return;
            idle_until = clock_ms() + idle_ms_;
        }
        Bytes message;
        const auto result = channel.receive(message, visit.reading ? 0 : 200);
        if (result == HmiChannel::Result::Closed) return;
        if (result == HmiChannel::Result::Nothing) {
            if (clock_ms() < idle_until) continue;
            good_bye = "You were signed off because nothing happened for a while.";
            break;
        }
        idle_until = clock_ms() + idle_ms_;
        if (message.size() < 2) return;
        if (message[1] == pti::TERMINATE || message[1] == pti::TERMINATE_ABORT) return;
        const Bytes reply = answer(visit, message);
        if (!reply.empty() && !channel.send(reply, kSendTime)) return;
    }
    const Bytes shutdown{first, pti::SHUTDOWN, 0}; // Bit 7 would let the terminal object.
    if (channel.send(notice(first, good_bye, visit.text), 1000) && channel.send(shutdown, 1000)) channel.settle(1500);
}

Bytes CisServer::answer(Visit& visit, const Bytes& request) {
    const uint8_t cap = request[0], p = request[1];
    const HmiText text = visit.text;
    HmiPacketReader r(request.data(), request.size(), text);
    switch (p) {
    case pti::SUCCESS: // Answers to the host
    case pti::FAILURE:
    case pti::CAP_VERSION:
    case pti::INVOKE_RESPONSE:
        return {};
    case pti::RESYNC: // Whatever was under way is given up.
        visit.reading.reset();
        if (visit.sending) visit.finish(Store::Delivery::Failed, "The message was cancelled.");
        return success(cap, p, text).bytes();
    case pti::RESUME_PROTOCOL:
    case pti::TEST:
        return success(cap, p, text).bytes();
    }
    if (cap == mail::kProtocol) return answer_mail(visit, request);
    if (cap == static_cast<uint8_t>(CapId::DAP) && p == pti::DAP_GET_CONFIG) {
        Welcome welcome;
        welcome.mail = static_cast<uint16_t>(store_.list(visit.member.id).size());
        welcome.flags = welcome.mail ? Welcome::kMail : 0;
        welcome.when = visit.last_time;
        welcome.service = "CIS";
        return encode(welcome, text);
    }
    std::string page;
    if (cap == static_cast<uint8_t>(CapId::DAP) && p == pti::DAP_GET_PAGE && r.get_string(page) &&
        to_upper(page.substr(page.find(':') + 1)) == kMailService)
        return encode_invoke(mail::kProtocol);
    return answer_samples(visit, request);
}

// ---- Mail (protocol 2), in the layouts of cis_mail.h ----
namespace {

bool matches(const MailItem& m, const mail::SearchTerm& t) {
    using mail::SearchTerm;
    switch (t.type) {
    case SearchTerm::kSubject: return contains(m.subject, t.value);
    case SearchTerm::kSender: return contains(m.sender.name, t.value) || contains(m.sender.id, t.value);
    case SearchTerm::kImportance: return t.value == std::to_string(m.attributes.importance);
    case SearchTerm::kSensitivity: return t.value == std::to_string(m.attributes.sensitivity);
    case SearchTerm::kDates: {
        DosTimestamp first, last;
        if (!mail::read_dates(t.value, first.date, last.date)) return false;
        last.hour = 23;
        last.minute = last.second = 59;
        return !earlier(m.sent, first) && !earlier(last, m.sent);
    }
    default: return true;
    }
}

} // namespace

Bytes CisServer::answer_mail(Visit& visit, const Bytes& request) {
    using namespace mail;
    const uint8_t p = request[1];
    const HmiText text = visit.text;
    const auto refuse = [&](uint8_t reason, const char* why) { return failure(kProtocol, p, reason, why, text); };
    const auto unreadable = [&] { return refuse(kReasonBad, "The request cannot be read."); };
    const auto gone = [&] { return refuse(kReasonUnknown, "This message no longer exists."); };

    // When the last recipient is known: can everybody get it? If not, nothing is sent, because
    // WinCIM then lets the user correct the list.
    const auto accept = [&]() -> Bytes {
        SendReply reply;
        for (size_t i = 0; i < visit.item.recipients.size(); ++i) {
            Party& to = visit.item.recipients[i].party;
            Member found;
            auto state = Store::Delivery::Unknown;
            if (store_.find_member(to.address, found)) {
                state = store_.check(found.id, visit.size);
                to.address = found.id;
                to.name = shortened(to.name.empty() ? found.name : to.name, 60);
            }
            if (state != Store::Delivery::Done) reply.problems.push_back({static_cast<uint16_t>(i + 1), static_cast<uint8_t>(state)});
        }
        if (!reply.problems.empty()) visit.finish(Store::Delivery::Unknown, "Some recipients cannot get this message.");
        return encode(reply, text);
    };

    switch (p) {
    case pti::EMP_GET_CONFIG: {
        ConfigRequest wanted;
        if (!decode(request, text, wanted)) return unreadable();
        Config config;
        config.stamp.when = host_time();
        config.count = static_cast<uint16_t>(store_.list(visit.member.id).size());
        config.most_recipients = kMaxRecipients;
        return encode(config, text);
    }
    case pti::EMP_SEARCH_MSG: {
        SearchRequest wanted;
        if (!decode(request, text, wanted)) return unreadable();
        SearchReply reply;
        reply.fields = wanted.fields & 0x1F;
        for (const auto& m : store_.list(visit.member.id, wanted.after)) {
            if (reply.messages.size() == wanted.most) break;
            if (!std::all_of(wanted.terms.begin(), wanted.terms.end(), [&](const SearchTerm& t) { return matches(*m, t); })) continue;
            Summary s;
            s.number = m->number;
            s.subject = m->subject;
            s.sender = m->sender.name.empty() ? m->sender.id : m->sender.name;
            s.id = m->id;
            s.sent = m->sent;
            s.size = m->size();
            s.attributes = m->attributes;
            reply.messages.push_back(std::move(s));
        }
        return encode(reply, text);
    }
    case pti::EMP_GET_MSG_HEADER: {
        HeaderRequest wanted;
        if (!decode(request, text, wanted)) return unreadable();
        const MailPtr m = store_.read(visit.member.id, wanted.number);
        if (!m) return gone();
        Header h;
        h.fields = wanted.fields & 0x3FF;
        h.id = m->id;
        h.sent = m->sent;
        h.sender_address = m->sender.id;
        h.attributes = m->attributes;
        h.in_reply_to = m->in_reply_to;
        if (m->has_expiry) h.expires = m->expiry;
        else h.expires = {{1980, 0, 0}, 0, 0, 0}; // all bits zero
        for (const auto& r : m->recipients) {
            if (r.type == 2) continue; // Blind copies are nobody's business.
            auto& list = r.type == 0 ? h.to : h.copies;
            ++(r.type == 0 ? h.to_total : h.copy_total);
            if (list.size() < kMaxListed) list.push_back(r.party);
        }
        for (size_t i = 0; i < m->parts.size(); ++i) {
            const MailPart& part = m->parts[i];
            h.contents.push_back({static_cast<uint8_t>(i + 1), static_cast<uint32_t>(part.bytes.size()), part.description,
                                  part.file_name, part.type, 0});
        }
        return encode(h, text);
    }
    case pti::EMP_READ_RECIPIENTS: {
        RecipientsRequest wanted;
        if (!decode(request, text, wanted)) return unreadable();
        const MailPtr m = store_.read(visit.member.id, wanted.number);
        if (!m) return gone();
        RecipientsReply reply;
        size_t to = 0, copies = 0;
        for (const auto& r : m->recipients) {
            if (r.type == 2) continue;
            const bool copy = r.type != 0;
            const size_t place = ++(copy ? copies : to);
            auto& list = copy ? reply.copies : reply.to;
            if (place >= (copy ? wanted.first_copy : wanted.first_to) && list.size() < (copy ? wanted.most_copies : wanted.most_to))
                list.push_back(r.party);
        }
        return encode(reply, text);
    }
    case pti::EMP_READ_CONTENTS:
    case pti::EMP_RECEIVE_CONTENTS: {
        ReadRequest wanted;
        if (!decode(request, text, wanted)) return unreadable();
        const MailPtr m = store_.read(visit.member.id, wanted.number);
        const size_t at = wanted.position ? wanted.position - 1 : 0;
        if (!m || !wanted.content || wanted.content > m->parts.size()) return gone();
        const MailPart& part = m->parts[wanted.content - 1u];
        if (at > part.bytes.size() || !wanted.length) return refuse(kReasonBad, "There is nothing at that place.");
        if (!wanted.all) return encode_data(p, part.type, part.bytes.substr(at, std::min(wanted.length, kMaxPiece)), text);
        visit.reading = m;
        visit.read_part = wanted.content - 1u;
        visit.read_at = at;
        visit.read_length = std::min(wanted.length, kMaxPiece);
        return {}; // serve() sends the pieces.
    }
    case pti::EMP_SEND_HEADER: {
        SendHeader header;
        if (!decode(request, text, header)) return unreadable();
        visit.finish(Store::Delivery::Failed, "The message arrived incomplete.");
        if (header.recipients.empty() || header.total > kMaxRecipients)
            return refuse(kReasonBad, "A message needs 1 to 200 recipients.");
        uint64_t size = 0;
        for (const auto& c : header.contents) size += c.size;
        if (header.contents.empty() || header.contents.size() > kMaxParts || size > Store::kMaxItemSize)
            return refuse(kReasonBad, "The message is empty or larger than 4 MB.");

        visit.item.sender = visit.member; // Not what the terminal says
        visit.item.subject = shortened(header.subject, 200);
        visit.item.in_reply_to = header.in_reply_to;
        visit.item.has_release = header.has_release;
        visit.item.has_expiry = header.has_expiry;
        visit.item.release = header.release;
        visit.item.expiry = header.expiry;
        visit.item.attributes = header.recipients[0].attributes;
        visit.item.recipients = header.recipients;
        for (const auto& c : header.contents) visit.item.parts.push_back({c.type, "", "", ""});
        visit.size = static_cast<uint32_t>(size);
        visit.recipients = header.total;
        visit.complete.assign(header.contents.size(), false);
        visit.part = -1;
        visit.sending = true;
        return visit.item.recipients.size() < visit.recipients ? Bytes() : accept();
    }
    case pti::EMP_SEND_RECIPIENTS: {
        auto& list = visit.item.recipients;
        if (!visit.sending || list.size() >= visit.recipients) return refuse(kReasonBad, "No recipients are missing.");
        const size_t before = list.size();
        if (!decode_recipients(request, text, list) || list.size() == before) return unreadable();
        if (list.size() > visit.recipients) return refuse(kReasonBad, "These are more recipients than announced.");
        return list.size() < visit.recipients ? Bytes() : accept();
    }
    case pti::EMP_SEND_CONTENTS: {
        ContentStart content;
        if (!decode(request, text, content)) return unreadable();
        const size_t index = content.number - 1u; // Zero becomes a huge number.
        if (!visit.sending || visit.item.recipients.size() < visit.recipients || visit.part >= 0 ||
            index >= visit.complete.size() || visit.complete[index])
            return refuse(kReasonBad, "No message is being sent.");
        visit.part = static_cast<int>(index);
        visit.item.parts[index].file_name = shortened(content.file_name, 100);
        visit.item.parts[index].description = shortened(content.description, 200);
        return success(kProtocol, p, text).bytes();
    }
    case pti::ABORT_DATA:
        if (request.size() > 2 && request[2] == pti::EMP_RECEIVE_CONTENTS) visit.reading.reset();
        else if (visit.sending) visit.finish(Store::Delivery::Failed, "The message was cancelled.");
        return {};
    case pti::DATA: { // Has no answer, not even the end, unless something goes wrong.
        if (!visit.sending || visit.part < 0) return {};
        const auto part = static_cast<size_t>(visit.part);
        MailPart& target = visit.item.parts[part];
        std::string piece;
        switch (decode_data(request, pti::EMP_SEND_CONTENTS, target.type, text, piece)) {
        case Data::Unreadable:
            return visit.lost(Store::Delivery::Failed, "Your message could not be read and was not delivered.");
        case Data::Piece:
            if (visit.item.size() + piece.size() > Store::kMaxItemSize)
                return visit.lost(Store::Delivery::Full, "Your message is larger than 4 MB and was not delivered.");
            target.bytes += piece;
            return {};
        case Data::End:
            break;
        }
        visit.complete[part] = true;
        visit.part = -1;
        if (std::find(visit.complete.begin(), visit.complete.end(), false) != visit.complete.end()) return {};
        return deliver(visit);
    }
    case pti::EMP_GET_CONFIRMATION: {
        if (visit.sending) visit.finish(Store::Delivery::Failed, "The message arrived incomplete.");
        const Bytes reply = encode(visit.confirmation, text);
        visit.finish(Store::Delivery::Failed, "No message was sent.");
        return reply;
    }
    case pti::EMP_DISPOSITION: {
        Dispositions wanted;
        if (!decode(request, text, wanted)) return unreadable();
        DispositionFailures failures;
        for (const auto& d : wanted) {
            // This server keeps every message until somebody deletes it, so there is nothing to
            // do for kKeepUntil.
            const bool known = d.action == Disposition::kDelete || d.action == Disposition::kKeepUntil;
            const bool done = d.action == Disposition::kDelete ? store_.remove(visit.member.id, d.number)
                                                               : store_.read(visit.member.id, d.number) != nullptr;
            if (!known || !done) failures.push_back({d.number, known ? kReasonUnknown : kReasonUnsupported});
        }
        return encode(failures, text);
    }
    }
    return refuse(kReasonUnsupported, "This server does not know that request.");
}

// Everything is here. Each mailbox gets the message once.
Bytes CisServer::deliver(Visit& visit) {
    static const uint32_t run = std::random_device()(); // so that ids differ after a restart
    visit.item.sent = host_time();
    char id[80];
    std::snprintf(id, sizeof(id), "%02u%02u%02u%02u%02u%02u.%s.%08X-%u", visit.item.sent.date.year % 100u,
                  unsigned{visit.item.sent.date.month}, unsigned{visit.item.sent.date.day}, unsigned{visit.item.sent.hour},
                  unsigned{visit.item.sent.minute}, unsigned{visit.item.sent.second}, visit.member.id.c_str(), run, ++next_mail_id_);
    visit.item.id = id;
    std::vector<std::string> done;
    std::string missing;
    auto worst = Store::Delivery::Done;
    for (const auto& r : visit.item.recipients) {
        if (std::find(done.begin(), done.end(), r.party.address) != done.end()) continue;
        done.push_back(r.party.address);
        const auto result = store_.deliver(r.party.address, visit.item);
        if (result == Store::Delivery::Done) continue;
        worst = std::max(worst, result);
        missing += (missing.empty() ? "" : "; ") + r.party.address;
    }
    if (!missing.empty())
        return visit.lost(worst, "Your message \"" + visit.item.subject + "\" could not be delivered to " + missing + ".");
    visit.finish(worst, "");
    return {};
}

// ---- Menus, forums, CB, news, quotes and weather: samples in this project's own layouts ----
Bytes CisServer::answer_samples(Visit& visit, const Bytes& request) {
    HmiPacketReader r(request.data(), request.size(), visit.text);
    const uint8_t cap = r.cap_id(), p = r.pti();
    std::lock_guard<std::mutex> lk(state_mu_);
    HmiPacketWriter w = success(cap, p, visit.text);
    const auto refuse = [&](uint8_t reason, const char* why) { return failure(cap, p, reason, why, visit.text); };

    if (p == pti::GET_QUOTES) {
        uint8_t count = 0;
        r.get_byte(count);
        std::vector<std::string> wanted;
        for (std::string ticker; count > 0 && r.get_string(ticker); --count) wanted.push_back(to_upper(ticker));
        std::vector<StockQuote> matched;
        for (const auto& q : quotes_)
            if (wanted.empty() || std::find(wanted.begin(), wanted.end(), q.ticker) != wanted.end()) matched.push_back(q);
        w.put_xcount(static_cast<uint16_t>(matched.size()));
        for (const auto& q : matched)
            for (const auto* s : {&q.ticker, &q.company, &q.price, &q.change}) w.put_string(*s);
        return w.bytes();
    }
    if (p == pti::GET_WEATHER) {
        std::string city;
        r.get_string(city);
        city = shortened(to_upper(city), 40);
        if (city == "CMH" || city == "COLUMBUS") w.put_string("Columbus, OH (sample): 64F Partly Cloudy, Wind W 8 mph");
        else if (city == "SFO") w.put_string("San Francisco, CA (sample): 61F Coastal Fog Clearing, Wind NW 12 mph");
        else w.put_string(city + " (sample): 68F Clear Skies, Barometer 30.12 inHg");
        return w.bytes();
    }
    if (cap == static_cast<uint8_t>(CapId::DAP) && p == pti::DAP_GET_PAGE) {
        std::string word;
        r.get_string(word);
        word = to_upper(word);
        const auto page = std::find_if(pages_.begin(), pages_.end(), [&](const DapMenuPage& d) { return d.keyword == word; });
        const DapMenuPage& found = page == pages_.end() ? pages_[0] : *page;
        w.put_string(found.keyword);
        w.put_string(found.title);
        w.put_xcount(static_cast<uint16_t>(found.items.size()));
        for (const auto& item : found.items) {
            w.put_string(item.first);
            w.put_string(item.second);
        }
        return w.bytes();
    }
    if (cap == static_cast<uint8_t>(CapId::DAP) && p == pti::DAP_RECEIVE_FILE_OFF) {
        std::string name;
        r.get_string(name);
        const Bytes file = to_upper(name).find("GIF") != std::string::npos ? sample_gif() : sample_rle();
        HmiPacketWriter data(cap, pti::DATA, visit.text);
        data.put_byte(p);
        data.put_count24(static_cast<uint32_t>(file.size()));
        data.put_bytes(file.data(), file.size());
        return data.bytes();
    }
    if (cap == static_cast<uint8_t>(CapId::FAP)) switch (p) {
    case pti::FAP_READ_MSG_HEADERS:
        w.put_xcount(static_cast<uint16_t>(forum_msgs_.size()));
        for (const auto& m : forum_msgs_) {
            w.put_long(m.id);
            for (const auto* s : {&m.section, &m.author, &m.user_id, &m.subject}) w.put_string(*s);
            w.put_timestamp4(m.timestamp);
        }
        return w.bytes();
    case pti::FAP_MSG_BODY_READ: {
        uint32_t id = 0;
        r.get_long(id);
        for (const auto& m : forum_msgs_) {
            if (m.id != id) continue;
            w.put_string(m.body);
            return w.bytes();
        }
        return refuse(kReasonUnknown, "This message no longer exists.");
    }
    case pti::FAP_POST_MSG: {
        ForumMessage m;
        if (!r.get_string(m.section) || !r.get_string(m.subject) || !r.get_string(m.body))
            return refuse(kReasonBad, "The request cannot be read.");
        m.section = shortened(m.section, 60);
        m.subject = shortened(m.subject, 100);
        if (m.body.size() > 32000) return refuse(kReasonBad, "The message is too long.");
        m.id = next_forum_id_++;
        m.author = visit.handle;
        m.user_id = visit.member.id;
        m.timestamp = host_time();
        forum_msgs_.push_back(m);
        if (forum_msgs_.size() > kMaxForumMessages) forum_msgs_.erase(forum_msgs_.begin());
        w.put_long(m.id);
        return w.bytes();
    }
    case pti::RTC_SET_NICKNAME: {
        std::string handle;
        if (!r.get_string(handle) || handle.empty()) return refuse(kReasonBad, "A handle needs at least one letter.");
        visit.handle = shortened(handle, 40);
        w.put_string(visit.handle);
        return w.bytes();
    }
    case pti::RTC_SEND_TO_ROOM: {
        CbChatLine line;
        if (!r.get_byte(line.channel) || !r.get_string(line.text)) return refuse(kReasonBad, "The request cannot be read.");
        line.handle = visit.handle;
        line.text = shortened(line.text, 500);
        cb_lines_.push_back(std::move(line));
        if (cb_lines_.size() > kMaxChatLines) cb_lines_.erase(cb_lines_.begin());
        w.put_xcount(static_cast<uint16_t>(cb_lines_.size()));
        return w.bytes();
    }
    case pti::RTC_LISTEN:
        w.put_xcount(static_cast<uint16_t>(cb_lines_.size()));
        for (const auto& line : cb_lines_) {
            w.put_byte(line.channel);
            w.put_string(line.handle);
            w.put_string(line.text);
        }
        return w.bytes();
    }
    if (cap == static_cast<uint8_t>(CapId::NSP) && p == pti::NSP_FOLDER_OVERVIEW) {
        w.put_xcount(static_cast<uint16_t>(news_stories_.size()));
        for (const auto& story : news_stories_) {
            w.put_string(story.first);
            w.put_string(story.second);
        }
        return w.bytes();
    }
    return refuse(kReasonUnsupported, "This server does not know that request.");
}

} // namespace cis
