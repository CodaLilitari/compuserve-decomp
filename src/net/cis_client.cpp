#include "cis_session.h"
#include "cis_start.h"
#include "hmi_channel.h"
#include "stream.h"
#include <algorithm>

namespace cis {

namespace {

constexpr int kConnectTime = 20000; // as in CCTC230.DLL, seg41:05E1
constexpr int kAnswerTime = 40000;  // longer than a repeated packet takes
constexpr uint16_t kPiece = 8000;   // of a content, for each request

// The versions that HMICAPVERSION (seg26:1654) of CCT240C.DLL names for these protocols
const std::vector<Capability> kProtocols = {{1, 3}, {2, 4}, {3, 2}, {6, 1}};

// On one line, without the empty space around it
std::string flattened(const std::string& text) {
    std::string out;
    for (char c : text) {
        if (c != '\n' && c != ' ') out += c;
        else if (!out.empty() && out.back() != ' ') out += ' ';
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

} // namespace

CisClient::CisClient() = default;
CisClient::~CisClient() { disconnect(); }

bool CisClient::fail(const std::string& reason) {
    error_ = cancelled_ ? "Cancelled." : reason;
    return false;
}

bool CisClient::connect_and_login(const std::string& host, uint16_t port, const std::string& user_id,
                                  const std::string& password, const std::string& esc_id) {
    disconnect();
    error_.clear();
    banner_.clear();
    notices_.clear();
    esc_id_ = esc_id;
    tx_count_ = rx_count_ = 0;
    if (user_id.empty() || password.empty()) return fail("A member number and a password are needed.");

    line_ = std::make_unique<net::Stream>();
    line_->set_cancel(&cancelled_);
    if (!line_->connect(host, port, kConnectTime)) {
        line_.reset();
        return fail("No connection to " + host + ", port " + std::to_string(port) + ".");
    }
    if (sign_on(user_id, password)) return true;
    channel_.reset();
    line_.reset();
    return false;
}

bool CisClient::sign_on(const std::string& user_id, const std::string& password) {
    // The host asks with the words that CONCONNECT looks for. After the password it either
    // asks for the number again or begins to talk to the program.
    TerminalStart start(esc_id_, kProtocols);
    const std::pair<const char*, std::string> answers[] = {
        {"Host Name:", "CIS"}, {"User ID:", user_id + kHmiLogonSwitch}, {"Password:", password}};
    size_t step = 0, seen = 0;
    Bytes in;
    const int64_t until = clock_ms() + 60000;
    while (!start.started()) {
        in.clear();
        if (clock_ms() > until) return fail("The host does not answer as CompuServe did.");
        if (!line_->receive(in, 500)) {
            const std::string said = flattened(start.text().substr(std::min(seen, start.text().size())));
            return fail(said.empty() ? "The host closed the connection." : said);
        }
        size_t at = 0;
        while (at < in.size() && !start.started()) {
            const std::string answer = start.receive(in[at++]);
            if (!answer.empty() && !line_->send(Bytes(answer.begin(), answer.end()), kAnswerTime))
                return fail("The connection was lost.");
            if (start.refused()) return fail("The host wants a protocol that this program does not have.");
            if (start.text().size() < seen) seen = 0; // The oldest text was dropped.

            const size_t repeated = start.text().find("User ID:", seen);
            if (step == 3 && repeated != std::string::npos) {
                const std::string said = flattened(start.text().substr(seen, repeated - seen));
                return fail(said.empty() ? "The host did not accept the member number and the password." : said);
            }
            if (step == 3 || start.text().find(answers[step].first, seen) == std::string::npos) continue;
            seen = start.text().size();
            if (step == 0) banner_ = start.text();
            const std::string line = answers[step++].second + "\r";
            if (!line_->send(Bytes(line.begin(), line.end()), kAnswerTime)) return fail("The connection was lost.");
        }
        in.erase(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(at));
    }
    text_ = start.protocol().text();
    channel_ = std::make_unique<HmiChannel>(*line_, BPlusLink::Side::Terminal);
    if (channel_->open(in, kAnswerTime)) return true;
    return fail(channel_->problem().empty() ? "The host did not begin with packets." : channel_->problem());
}

void CisClient::disconnect() {
    if (channel_ && !cancelled_) {
        // HMITERMINATE. There is no answer to it.
        if (channel_->send(HmiPacketWriter(1, pti::TERMINATE, text_).bytes(), 1000)) channel_->settle(1000);
    }
    channel_.reset();
    line_.reset();
}

bool CisClient::take_common(const Bytes& message) {
    HmiPacketReader r(message.data(), message.size(), text_);
    const auto answer = [&](uint8_t pti_code, uint8_t value) {
        HmiPacketWriter w(r.cap_id(), pti_code, text_);
        w.put_byte(value);
        send(w.bytes());
    };
    uint8_t value = 0;
    std::string text;
    switch (r.pti()) {
    case pti::CAP_VERSION: { // Which version of that protocol?
        r.get_byte(value);
        const auto known = std::find_if(kProtocols.begin(), kProtocols.end(), [&](const Capability& c) { return c.id == value; });
        if (known != kProtocols.end()) answer(pti::CAP_VERSION, known->version);
        else {
            HmiPacketWriter w(r.cap_id(), pti::FAILURE, text_);
            w.put_byte(pti::CAP_VERSION);
            w.put_byte(0);
            send(w.bytes());
        }
        return true;
    }
    case pti::NOTICE:
        if (r.get_byte(value) && r.get_string(text)) notices_.push_back(text);
        return true;
    case pti::SHUTDOWN: // The connection ends in a moment. The original agrees with SUCCESS.
        answer(pti::SUCCESS, pti::SHUTDOWN);
        return true;
    }
    return false;
}

std::vector<std::string> CisClient::take_notices() {
    std::vector<std::string> out;
    out.swap(notices_);
    return out;
}

bool CisClient::send(const Bytes& message) {
    if (!channel_) return fail("Not signed on.");
    if (channel_->send(message, kAnswerTime)) {
        ++tx_count_;
        return true;
    }
    const std::string why = channel_->problem();
    channel_.reset();
    line_.reset();
    return fail(why.empty() ? "The connection was lost." : why);
}

bool CisClient::wait_for(uint8_t request_pti, uint8_t expected, Bytes& reply) {
    if (!channel_) return fail("Not signed on.");
    const int64_t until = clock_ms() + kAnswerTime;
    while (clock_ms() < until) {
        const auto result = channel_->receive(reply, 500);
        if (result == HmiChannel::Result::Closed) {
            const std::string why = !notices_.empty() ? notices_.back() : channel_->problem();
            channel_.reset();
            line_.reset();
            return fail(why.empty() ? "The connection was lost." : why);
        }
        if (result == HmiChannel::Result::Nothing || reply.size() < 2) continue;
        ++rx_count_;
        HmiPacketReader r(reply.data(), reply.size(), text_);
        uint8_t about = 0, reason = 0;
        if (r.pti() == pti::FAILURE && r.get_byte(about) && about == request_pti) {
            std::string why;
            if (!r.get_byte(reason) || !r.get_string(why) || why.empty()) why = "The host refused the request.";
            return fail(why);
        }
        // Below 0x20 an answer names its request; from there on it speaks for itself.
        if (r.pti() == expected && (expected >= 0x20 || (r.get_byte(about) && about == request_pti))) return true;
        take_common(reply); // Anything else belongs to a request that was given up.
        if (!channel_) return false;
    }
    return fail("The host does not answer.");
}

bool CisClient::request(const Bytes& message, Bytes& reply, uint8_t expected) {
    return send(message) && wait_for(message[1], expected, reply);
}

bool CisClient::idle(int milliseconds) {
    if (!channel_) return false;
    const int64_t until = clock_ms() + milliseconds;
    do {
        Bytes message;
        const auto result = channel_->receive(message, static_cast<int>(std::max<int64_t>(0, until - clock_ms())));
        if (result == HmiChannel::Result::Message && message.size() >= 2) {
            ++rx_count_;
            take_common(message);
        }
        if (result == HmiChannel::Result::Closed) {
            const std::string why = channel_->problem();
            channel_.reset();
            line_.reset();
            return fail(why.empty() ? "The connection was lost." : why);
        }
    } while (channel_ && clock_ms() < until);
    return channel_ != nullptr;
}

// ---- Mail ----
bool CisClient::mail_list(std::vector<mail::Summary>& out) {
    out.clear();
    mail::SearchRequest wanted;
    while (true) {
        Bytes reply;
        mail::SearchReply part;
        if (!request(mail::encode(wanted, text_), reply, pti::EMP_SEARCH_REPLY)) return false;
        if (!mail::decode(reply, text_, part)) return fail("The list of messages cannot be read.");
        for (const auto& m : part.messages) {
            if (m.number <= wanted.after) return fail("The list of messages is out of order.");
            wanted.after = m.number;
        }
        out.insert(out.end(), part.messages.begin(), part.messages.end());
        if (part.messages.size() < 255) return true;
    }
}

bool CisClient::mail_read(uint16_t number, MailItem& out) {
    Bytes reply;
    mail::Header h;
    if (!request(mail::encode(mail::HeaderRequest{number, 0x3FF}, text_), reply, pti::EMP_HEADER_REPLY)) return false;
    if (!mail::decode(reply, text_, h)) return fail("The message cannot be read.");
    out = MailItem();
    out.number = number;
    out.sender = {h.reply_to, h.sender};
    out.subject = h.subject;
    out.sent = h.sent;
    out.attributes = h.attributes;
    for (const auto& p : h.to) out.recipients.push_back({p, {}, 0});
    for (const auto& p : h.copies) out.recipients.push_back({p, {}, 1});

    uint64_t total = 0;
    for (const auto& c : h.contents) total += c.size;
    if (total > Store::kMaxItemSize) return fail("The message is larger than 4 MB.");
    for (size_t i = 0; i < h.contents.size(); ++i) {
        const auto& c = h.contents[i];
        MailPart part{c.type, c.name, c.description, {}};
        while (part.bytes.size() < c.size) {
            const mail::ReadRequest wanted{number, static_cast<uint8_t>(i), static_cast<uint32_t>(part.bytes.size()), kPiece};
            std::string piece;
            if (!request(mail::encode(wanted, text_), reply, pti::DATA)) return false;
            if (!mail::decode_data(reply, pti::EMP_READ_CONTENTS, c.type, text_, piece) || piece.empty() ||
                piece.size() > c.size - part.bytes.size())
                return fail("The message cannot be read.");
            part.bytes += piece;
        }
        out.parts.push_back(std::move(part));
    }
    return true;
}

bool CisClient::mail_send(const MailItem& item, std::vector<mail::SendReply::Problem>& problems) {
    problems.clear();
    mail::SendHeader header;
    header.sender = item.sender.name;
    header.subject = item.subject;
    header.recipients = item.recipients;
    for (auto& r : header.recipients) r.attributes = item.attributes;
    std::vector<std::string> bytes;
    for (const auto& part : item.parts) {
        // A string ends at a zero, so text cannot contain one.
        std::string b = part.bytes;
        if (mail::is_text(part.type)) b.erase(std::remove(b.begin(), b.end(), '\0'), b.end());
        header.contents.push_back({part.type, static_cast<uint32_t>(b.size()), "", "", 0, 0});
        bytes.push_back(std::move(b));
    }
    Bytes reply;
    mail::SendReply accepted;
    if (!request(mail::encode(header, text_), reply, pti::EMP_SEND_REPLY)) return false;
    if (!mail::decode(reply, text_, accepted)) return fail("The host's answer cannot be read.");
    problems = accepted.problems;
    if (problems.size() >= item.recipients.size()) return fail("None of the recipients can get mail here.");

    for (size_t i = 0; i < item.parts.size(); ++i) {
        const auto& part = item.parts[i];
        if (!request(mail::encode(mail::ContentStart{static_cast<uint8_t>(i), part.name, part.description}, text_), reply))
            return false;
        for (size_t at = 0; at < bytes[i].size(); at += kPiece)
            if (!send(mail::encode_data(pti::EMP_SEND_CONTENTS, part.type, bytes[i].substr(at, kPiece), text_))) return false;
        if (!send(mail::encode_end_of_data(pti::EMP_SEND_CONTENTS, text_))) return false;
    }
    mail::Confirmation sure;
    if (!request(mail::encode_confirmation_request(text_), reply, pti::EMP_CONFIRMATION_REPLY)) return false;
    if (!mail::decode(reply, text_, sure)) return fail("The host's answer cannot be read.");
    if (sure.result != 0) return fail(sure.text.empty() ? "The host could not deliver the message." : sure.text);
    return true;
}

bool CisClient::mail_remove(uint16_t number) {
    Bytes reply;
    std::vector<mail::DispositionResult> results;
    if (!request(mail::encode(std::vector<mail::Disposition>{{mail::kDelete, number, {}}}, text_), reply,
                 pti::EMP_DISPOSITION_REPLY)) return false;
    if (!mail::decode(reply, text_, results) || results.size() != 1) return fail("The host's answer cannot be read.");
    return results[0].result == 0 || fail("This message no longer exists.");
}

bool CisClient::emp_list_mail(std::vector<MailMessage>& out) {
    std::vector<mail::Summary> list;
    out.clear();
    if (!mail_list(list)) return false;
    for (const auto& m : list) {
        MailMessage simple;
        simple.id = m.number;
        simple.from = m.sender.address + (m.sender.name.empty() ? "" : " (" + m.sender.name + ")");
        simple.subject = m.subject;
        simple.timestamp = m.sent;
        out.push_back(std::move(simple));
    }
    return true;
}

bool CisClient::emp_read_mail(uint32_t mail_id, std::string& out_body) {
    MailItem item;
    if (mail_id > 0xFFFF || !mail_read(static_cast<uint16_t>(mail_id), item)) return false;
    out_body.clear();
    for (const auto& part : item.parts)
        if (mail::is_text(part.type)) out_body += part.bytes;
    return true;
}

// ---- The samples, in this project's own layouts ----
namespace {

// The strings of one entry in a list
bool strings(HmiPacketReader& r, std::initializer_list<std::string*> fields) {
    return std::all_of(fields.begin(), fields.end(), [&](std::string* s) { return r.get_string(*s); });
}

} // namespace

bool CisClient::dap_get_page(const std::string& keyword, DapMenuPage& out) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::DAP), pti::DAP_GET_PAGE, text_);
    w.put_string(keyword);
    Bytes reply;
    if (!request(w.bytes(), reply)) return false;
    HmiPacketReader r(reply.data(), reply.size(), text_);
    uint8_t about = 0;
    uint16_t count = 0;
    if (!r.get_byte(about) || !strings(r, {&out.keyword, &out.title}) || !r.get_xcount(count)) return fail("The page cannot be read.");
    out.items.assign(0, {});
    for (; count > 0; --count) {
        std::pair<std::string, std::string> item;
        if (!strings(r, {&item.first, &item.second})) return fail("The page cannot be read.");
        out.items.push_back(std::move(item));
    }
    return true;
}

bool CisClient::fap_list_messages(std::vector<ForumMessage>& out) {
    Bytes reply;
    if (!request(HmiPacketWriter(static_cast<uint8_t>(CapId::FAP), pti::FAP_READ_MSG_HEADERS, text_).bytes(), reply)) return false;
    HmiPacketReader r(reply.data(), reply.size(), text_);
    uint8_t about = 0;
    uint16_t count = 0;
    if (!r.get_byte(about) || !r.get_xcount(count)) return fail("The list cannot be read.");
    out.clear();
    for (; count > 0; --count) {
        ForumMessage m;
        if (!r.get_long(m.id) || !strings(r, {&m.section, &m.author, &m.user_id, &m.subject}) || !r.get_timestamp4(m.timestamp))
            return fail("The list cannot be read.");
        out.push_back(std::move(m));
    }
    return true;
}

bool CisClient::fap_read_body(uint32_t msg_id, std::string& out_body) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::FAP), pti::FAP_MSG_BODY_READ, text_);
    w.put_long(msg_id);
    Bytes reply;
    if (!request(w.bytes(), reply)) return false;
    HmiPacketReader r(reply.data(), reply.size(), text_);
    uint8_t about = 0;
    return (r.get_byte(about) && r.get_string(out_body)) || fail("The message cannot be read.");
}

bool CisClient::fap_post_message(const std::string& section, const std::string& subject, const std::string& body, uint32_t& out_id) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::FAP), pti::FAP_POST_MSG, text_);
    for (const auto* s : {&section, &subject, &body}) w.put_string(*s);
    Bytes reply;
    if (!request(w.bytes(), reply)) return false;
    HmiPacketReader r(reply.data(), reply.size(), text_);
    uint8_t about = 0;
    return (r.get_byte(about) && r.get_long(out_id)) || fail("The host's answer cannot be read.");
}

bool CisClient::rtc_set_nickname(const std::string& handle) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::FAP), pti::RTC_SET_NICKNAME, text_);
    w.put_string(handle);
    Bytes reply;
    return request(w.bytes(), reply);
}

bool CisClient::rtc_send_room(uint8_t channel, const std::string& text) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::FAP), pti::RTC_SEND_TO_ROOM, text_);
    w.put_byte(channel);
    w.put_string(text);
    Bytes reply;
    return request(w.bytes(), reply);
}

bool CisClient::rtc_listen(std::vector<CbChatLine>& out) {
    Bytes reply;
    if (!request(HmiPacketWriter(static_cast<uint8_t>(CapId::FAP), pti::RTC_LISTEN, text_).bytes(), reply)) return false;
    HmiPacketReader r(reply.data(), reply.size(), text_);
    uint8_t about = 0;
    uint16_t count = 0;
    if (!r.get_byte(about) || !r.get_xcount(count)) return fail("The lines cannot be read.");
    out.clear();
    for (; count > 0; --count) {
        CbChatLine line;
        if (!r.get_byte(line.channel) || !strings(r, {&line.handle, &line.text})) return fail("The lines cannot be read.");
        out.push_back(std::move(line));
    }
    return true;
}

bool CisClient::hmi_get_quotes(const std::vector<std::string>& tickers, std::vector<StockQuote>& out) {
    if (tickers.size() > 255) return fail("At most 255 quotes at once.");
    HmiPacketWriter w(static_cast<uint8_t>(CapId::Core), pti::GET_QUOTES, text_);
    w.put_byte(static_cast<uint8_t>(tickers.size()));
    for (const auto& t : tickers) w.put_string(t);
    Bytes reply;
    if (!request(w.bytes(), reply)) return false;
    HmiPacketReader r(reply.data(), reply.size(), text_);
    uint8_t about = 0;
    uint16_t count = 0;
    if (!r.get_byte(about) || !r.get_xcount(count)) return fail("The quotes cannot be read.");
    out.clear();
    for (; count > 0; --count) {
        StockQuote q;
        if (!strings(r, {&q.ticker, &q.company, &q.price, &q.change})) return fail("The quotes cannot be read.");
        out.push_back(std::move(q));
    }
    return true;
}

bool CisClient::hmi_get_weather(const std::string& city_code, std::string& out_report) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::Core), pti::GET_WEATHER, text_);
    w.put_string(city_code);
    Bytes reply;
    if (!request(w.bytes(), reply)) return false;
    HmiPacketReader r(reply.data(), reply.size(), text_);
    uint8_t about = 0;
    return (r.get_byte(about) && r.get_string(out_report)) || fail("The report cannot be read.");
}

bool CisClient::nsp_list_stories(std::vector<std::pair<std::string, std::string>>& out) {
    Bytes reply;
    if (!request(HmiPacketWriter(static_cast<uint8_t>(CapId::NSP), pti::NSP_FOLDER_OVERVIEW, text_).bytes(), reply)) return false;
    HmiPacketReader r(reply.data(), reply.size(), text_);
    uint8_t about = 0;
    uint16_t count = 0;
    if (!r.get_byte(about) || !r.get_xcount(count)) return fail("The stories cannot be read.");
    out.clear();
    for (; count > 0; --count) {
        std::pair<std::string, std::string> story;
        if (!strings(r, {&story.first, &story.second})) return fail("The stories cannot be read.");
        out.push_back(std::move(story));
    }
    return true;
}

bool CisClient::dap_download_file(const std::string& name, std::vector<uint8_t>& out_data) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::DAP), pti::DAP_RECEIVE_FILE_OFF, text_);
    w.put_string(name);
    Bytes reply;
    if (!request(w.bytes(), reply, pti::DATA)) return false;
    HmiPacketReader r(reply.data(), reply.size(), text_);
    uint8_t about = 0;
    uint32_t size = 0;
    return (r.get_byte(about) && r.get_count24(size) && r.get_bytes(out_data, size)) || fail("The file cannot be read.");
}

} // namespace cis
