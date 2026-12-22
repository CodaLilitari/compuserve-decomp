#include "cis_session.h"
#include "hmi_channel.h"
#include "stream.h"
#include <algorithm>

namespace cis {

namespace {

constexpr int kAnswerTime = 40000; // longer than a repeated packet takes
// As in WinCIM: the pieces of a content on their way out (26:14CD) and in (24:1287)
constexpr size_t kPieceOut = 508;
constexpr uint8_t kRecipientsPerAnswer = 32;

// The words that the logon scripts look for behind "? LOG". The original shows texts of its own
// for them, and so does this program.
struct LogonProblem { const char* code; const char* meaning; };
constexpr LogonProblem kLogonProblems[] = {
    {"INE", "The member number or the password is wrong."},
    {"ISX", "This is not how a member number is written."},
    {"INS", "This is not how a member number is written."},
    {"SIL", "The service is not available now. Please try again later."},
    {"SIU", "The service is not available now. Please try again later."},
    {"SNA", "The service is not available now. Please try again later."},
    {"STU", "The service is not available for this member number."},
    {"UTL", "Too many people use this member number now."},
};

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

bool CisClient::lost() {
    std::string why = channel_ ? channel_->problem() : "";
    if (why.empty() && !notices_.empty()) why = notices_.back();
    channel_.reset();
    line_.reset();
    return fail(why.empty() ? "The connection was lost." : why);
}

bool CisClient::connect_and_login(const std::string& host, uint16_t port, const std::string& user_id,
                                  const std::string& password, const Introduction& me) {
    disconnect();
    error_.clear();
    banner_.clear();
    notices_.clear();
    me_ = me;
    protocol_ = 1;
    welcome_ = Welcome();
    tx_count_ = rx_count_ = 0;
    refused_ = false;
    interrupted_ = false;
    if (user_id.empty() || password.empty()) return fail("A member number and a password are needed.");

    line_ = std::make_unique<net::Stream>();
    line_->set_cancel(&cancelled_);
    if (!line_->connect(host, port, connect_time_)) {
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
    TerminalStart start(me_.identification, me_.protocols, me_.strings);
    const std::pair<const char*, std::string> answers[] = {
        {"Host Name:", me_.host_name}, {"User ID:", user_id + me_.switches}, {"Password:", password}};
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
                std::string said = flattened(start.text().substr(seen, repeated - seen));
                const size_t log = said.find("?LOG") != std::string::npos ? said.find("?LOG") : said.find("? LOG");
                for (const auto& problem : kLogonProblems)
                    if (log != std::string::npos && said.find(problem.code, log) != std::string::npos) {
                        said = problem.meaning;
                        break;
                    }
                refused_ = true;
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
    protocol_ = start.protocol().protocol;
    channel_ = std::make_unique<HmiChannel>(*line_, BPlusLink::Side::Terminal, me_.packets);
    if (!channel_->open(in, kAnswerTime))
        return fail(channel_->problem().empty() ? "The host did not begin with packets." : channel_->problem());
    if (protocol_ != 1) return true; // A host with nothing but mail
    Bytes reply;
    if (!exchange(encode_hello(text_), reply, pti::DAP_CONFIG_REPLY)) return false;
    return decode(reply, text_, welcome_) || fail("The host's welcome cannot be read.");
}

void CisClient::disconnect() {
    if (channel_ && !cancelled_) {
        // There is no answer to HMITERMINATE, and no time to wait for the other one.
        const Bytes leave{1, pti::RESUME_PROTOCOL};
        if ((protocol_ == 1 || channel_->send(leave, 1000)) &&
            channel_->send(HmiPacketWriter(1, pti::TERMINATE, text_).bytes(), 1000)) channel_->settle(1000);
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
        const auto known = std::find_if(me_.protocols.begin(), me_.protocols.end(), [&](const Capability& c) { return c.id == value; });
        if (known != me_.protocols.end()) answer(pti::CAP_VERSION, known->version);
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
    if (!channel_->send(message, kAnswerTime)) return lost();
    ++tx_count_;
    return true;
}

bool CisClient::wait_for(uint8_t request_pti, uint8_t expected, Bytes& reply) {
    if (!channel_) return fail("Not signed on.");
    const int64_t until = clock_ms() + kAnswerTime;
    while (clock_ms() < until) {
        // A message whose end has gone out is sent; only the host's word for it is missing.
        const bool final = request_pti == pti::RESYNC || request_pti == pti::EMP_GET_CONFIRMATION;
        if (interrupted_ && !final) return give_up(request_pti);
        const auto result = channel_->receive(reply, 100);
        if (result == HmiChannel::Result::Closed) return lost();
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
        if (r.pti() == expected && (expected >= 0x20 || expected == pti::INVOKE || (r.get_byte(about) && about == request_pti)))
            return true;
        take_common(reply); // Anything else belongs to a request that was given up.
        if (!channel_) return false;
    }
    return fail("The host does not answer.");
}

bool CisClient::give_up(uint8_t request_pti) {
    // As WinCIM does after Cancel. What the host has sent before the answer to RESYNC is old.
    Bytes reply;
    const bool pieces = request_pti == pti::EMP_RECEIVE_CONTENTS || request_pti == pti::EMP_SEND_CONTENTS;
    if (pieces && !send(mail::encode_abort(request_pti))) return false;
    if (!send({protocol_, pti::RESYNC}) || !wait_for(pti::RESYNC, pti::SUCCESS, reply)) return false;
    interrupted_ = false;
    return fail("Cancelled.");
}

bool CisClient::exchange(const Bytes& message, Bytes& reply, uint8_t expected) {
    return send(message) && wait_for(message[1], expected, reply);
}

bool CisClient::request(const Bytes& message, Bytes& reply, uint8_t expected) {
    if (message[0] == mail::kProtocol) {
        if (!enter_mail()) return false;
    }
    else if (protocol_ != 1) {
        if (!exchange({1, pti::RESUME_PROTOCOL}, reply, pti::SUCCESS)) return false;
        protocol_ = 1;
    }
    return exchange(message, reply, expected);
}

bool CisClient::enter_mail() {
    if (protocol_ == mail::kProtocol) return true;
    const auto known = std::find_if(me_.protocols.begin(), me_.protocols.end(), [](const Capability& c) { return c.id == mail::kProtocol; });
    if (known == me_.protocols.end()) return fail("This program does not know the mail protocol.");
    Bytes reply;
    uint8_t protocol = 0;
    const std::string page = (welcome_.service.empty() ? "CIS" : welcome_.service) + ":" + kMailService;
    if (!exchange(encode_go(page, text_), reply, pti::INVOKE)) return false;
    if (!decode_invoke(reply, protocol) || protocol != mail::kProtocol) return fail("The host does not begin with mail.");
    if (!send(encode_invoke_response(*known))) return false;
    protocol_ = protocol;
    mail::Config config;
    if (!exchange(mail::encode(mail::ConfigRequest(), text_), reply, pti::EMP_CONFIG_REPLY)) return false;
    return mail::decode(reply, text_, config) || fail("The host's answer cannot be read.");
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
        if (result == HmiChannel::Result::Closed) return lost();
    } while (channel_ && clock_ms() < until);
    return channel_ != nullptr;
}

// ---- Mail ----
bool CisClient::mail_list(std::vector<mail::Summary>& out, const std::vector<mail::SearchTerm>& terms, uint8_t more) {
    out.clear();
    mail::SearchRequest wanted;
    wanted.fields |= more;
    wanted.terms.insert(wanted.terms.end(), terms.begin(), terms.end());
    while (true) {
        Bytes reply;
        mail::SearchReply part;
        if (!request(mail::encode(wanted, text_), reply, pti::EMP_SEARCH_REPLY)) return false;
        if (!mail::decode(reply, text_, part)) return fail("The list of messages cannot be read.");
        if (part.messages.empty()) return true;
        for (const auto& m : part.messages) {
            if (m.number <= wanted.after) return fail("The list of messages is out of order.");
            wanted.after = m.number;
        }
        out.insert(out.end(), part.messages.begin(), part.messages.end());
    }
}

bool CisClient::mail_read(uint16_t number, MailItem& out) {
    mail::SearchRequest wanted;
    wanted.most = 1;
    wanted.after = static_cast<uint16_t>(number - 1);
    Bytes reply;
    mail::SearchReply found;
    if (!number) return fail("This message no longer exists.");
    if (!request(mail::encode(wanted, text_), reply, pti::EMP_SEARCH_REPLY)) return false;
    if (!mail::decode(reply, text_, found)) return fail("The list of messages cannot be read.");
    if (found.messages.empty() || found.messages[0].number != number) return fail("This message no longer exists.");
    return mail_read(found.messages[0], out);
}

bool CisClient::mail_read(const mail::Summary& listed, MailItem& out) {
    const uint16_t number = listed.number;
    Bytes reply;
    mail::Header h;
    if (!request(mail::encode(mail::HeaderRequest{number, 0x3FF}, text_), reply, pti::EMP_HEADER_REPLY)) return false;
    if (!mail::decode(reply, text_, h)) return fail("The message cannot be read.");
    // First the other recipients, then the other copies, as WinCIM does
    for (bool copies : {false, true}) {
        auto& list = copies ? h.copies : h.to;
        while (list.size() < (copies ? h.copy_total : h.to_total)) {
            mail::RecipientsRequest wanted;
            wanted.number = number;
            (copies ? wanted.first_copy : wanted.first_to) = static_cast<uint16_t>(list.size() + 1);
            (copies ? wanted.most_copies : wanted.most_to) = kRecipientsPerAnswer;
            mail::RecipientsReply more;
            if (!request(mail::encode(wanted, text_), reply, pti::EMP_RECIPIENTS_REPLY)) return false;
            if (!mail::decode(reply, text_, more)) return fail("The message cannot be read.");
            const auto& added = copies ? more.copies : more.to;
            if (added.empty()) break;
            list.insert(list.end(), added.begin(), added.end());
        }
    }
    out = MailItem();
    out.number = number;
    out.id = h.id;
    out.in_reply_to = h.in_reply_to;
    out.sender = {h.sender_address, listed.sender};
    out.subject = listed.subject;
    out.sent = h.sent;
    out.has_expiry = h.expires.date.month != 0;
    if (out.has_expiry) out.expiry = h.expires;
    out.attributes = h.attributes;
    for (const auto& p : h.to) out.recipients.push_back({p, {}, 0});
    for (const auto& p : h.copies) out.recipients.push_back({p, {}, 1});

    size_t total = 0;
    for (const auto& c : h.contents) {
        MailPart part{c.type, c.file_name, c.description, {}};
        mail::ReadRequest wanted;
        wanted.number = number;
        wanted.content = c.number;
        wanted.all = true;
        if (!send(mail::encode(wanted, text_))) return false;
        for (auto state = mail::Data::Piece; state != mail::Data::End;) {
            std::string piece;
            if (!wait_for(pti::EMP_RECEIVE_CONTENTS, pti::DATA, reply)) return false;
            state = mail::decode_data(reply, pti::EMP_RECEIVE_CONTENTS, c.type, text_, piece);
            total += piece.size();
            if (state == mail::Data::Unreadable || total > Store::kMaxItemSize) {
                give_up(pti::EMP_RECEIVE_CONTENTS);
                return fail(total > Store::kMaxItemSize ? "The message is larger than 4 MB." : "The message cannot be read.");
            }
            part.bytes += piece;
        }
        out.parts.push_back(std::move(part));
    }
    return true;
}

bool CisClient::mail_send(const MailItem& item, std::vector<mail::SendReply::Problem>& problems) {
    problems.clear();
    mail::SendHeader header;
    header.subject = item.subject;
    header.sender = item.sender.name;
    header.has_release = item.has_release;
    header.has_expiry = item.has_expiry;
    header.release = item.release;
    header.expiry = item.expiry;
    header.in_reply_to = item.in_reply_to;
    header.recipients = item.recipients;
    for (auto& r : header.recipients) r.attributes = item.attributes;
    std::vector<std::string> bytes;
    for (const auto& part : item.parts) {
        // A string ends at a zero, so text cannot contain one.
        std::string b = part.bytes;
        if (mail::is_text(part.type)) b.erase(std::remove(b.begin(), b.end(), '\0'), b.end());
        mail::Content c;
        c.type = part.type;
        c.size = static_cast<uint32_t>(b.size());
        header.contents.push_back(c);
        bytes.push_back(std::move(b));
    }
    Bytes reply;
    mail::SendReply answer;
    if (!enter_mail() || !send(mail::encode(header, text_))) return false;
    for (size_t i = mail::kRecipientsAtOnce; i < header.recipients.size(); i += mail::kRecipientsAtOnce)
        if (!send(mail::encode_recipients(header, i, text_))) return false;
    if (!wait_for(pti::EMP_SEND_HEADER, pti::EMP_SEND_REPLY, reply)) return false;
    if (!mail::decode(reply, text_, answer)) return fail("The host's answer cannot be read.");
    problems = answer.problems;
    if (!problems.empty()) return fail("The host cannot deliver to every recipient, so nothing was sent.");
    if (answer.surcharge) {
        // WinCIM asks the user here. No host with prices is left, so this program only declines.
        give_up(pti::EMP_SEND_CONTENTS);
        return fail("The host charges extra for this message, which this program does not accept.");
    }

    for (size_t i = 0; i < item.parts.size(); ++i) {
        const auto& part = item.parts[i];
        const mail::ContentStart start{static_cast<uint8_t>(i + 1), part.description, part.file_name};
        if (!exchange(mail::encode(start, text_), reply, pti::SUCCESS)) return false;
        for (size_t at = 0; at < bytes[i].size(); at += kPieceOut) {
            if (interrupted_) return give_up(pti::EMP_SEND_CONTENTS);
            if (!send(mail::encode_data(pti::EMP_SEND_CONTENTS, part.type, bytes[i].substr(at, kPieceOut), text_))) return false;
        }
        if (interrupted_) return give_up(pti::EMP_SEND_CONTENTS);
        if (!send(mail::encode_end(pti::EMP_SEND_CONTENTS))) return false;
    }
    // WinCIM takes the message as sent now. The library has a question for it, so ask.
    mail::Confirmation sure;
    if (!exchange(mail::encode_confirmation_request(), reply, pti::EMP_CONFIRMATION_REPLY)) return false;
    if (!mail::decode(reply, text_, sure)) return fail("The host's answer cannot be read.");
    if (!sure.stamp.first) return true;
    if (!notices_.empty() && notices_.back() == sure.text) notices_.pop_back();
    return fail(sure.text.empty() ? "The host could not deliver the message." : sure.text);
}

bool CisClient::mail_remove(const std::vector<uint16_t>& numbers) {
    size_t failed = 0;
    for (size_t at = 0; at < numbers.size(); at += 255) {
        mail::Dispositions wanted;
        for (size_t i = at; i < numbers.size() && i < at + 255; ++i) wanted.push_back({mail::Disposition::kDelete, numbers[i], {}});
        Bytes reply;
        mail::DispositionFailures failures;
        if (!request(mail::encode(wanted, text_), reply, pti::EMP_DISPOSITION_REPLY)) return false;
        if (!mail::decode(reply, text_, failures)) return fail("The host's answer cannot be read.");
        failed += failures.size();
    }
    if (!failed) return true;
    return fail(numbers.size() == 1 ? "This message no longer exists." : std::to_string(failed) + " messages could not be deleted.");
}

bool CisClient::emp_list_mail(std::vector<MailMessage>& out) {
    std::vector<mail::Summary> list;
    out.clear();
    if (!mail_list(list, {}, mail::Summary::kSent)) return false;
    for (const auto& m : list) {
        MailMessage simple;
        simple.id = m.number;
        simple.from = m.sender;
        simple.subject = m.subject;
        simple.timestamp = m.sent;
        out.push_back(std::move(simple));
    }
    return true;
}

bool CisClient::emp_read_mail(MailMessage& message) {
    MailItem item;
    if (message.id > 0xFFFF || !mail_read(static_cast<uint16_t>(message.id), item)) return false;
    message.from = item.sender.id + (item.sender.name.empty() ? "" : " (" + item.sender.name + ")");
    message.to = item.recipients.empty() ? "" : item.recipients[0].party.address;
    message.body.clear();
    for (const auto& part : item.parts)
        if (mail::is_text(part.type)) message.body += mail::read_text(part.type, part.bytes);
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
