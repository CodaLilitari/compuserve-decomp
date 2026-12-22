#include "cis_link.h"
#include <algorithm>

namespace cis {

namespace {

constexpr int64_t kAnswerTime = 30000; // seg15:0EED sets 300 tenths of a second
constexpr int kMaxTries = 5;           // seg30:0197

uint8_t next(uint8_t number) { return static_cast<uint8_t>((number + 1) % 10); }

// 40h to 5Fh stand for 00h to 1Fh, 60h to 7Fh for 80h to 9Fh (seg15:037C)
uint8_t unquote(uint8_t b) {
    if (b >= 0x60) b = static_cast<uint8_t>(b + 0x80);
    return b & 0x9F;
}

} // namespace

std::vector<uint8_t> BPlusSettings::packet() const {
    std::vector<uint8_t> out{kPacketSettings, window_send, window_receive, buffer, check, quote_level,
                             static_cast<uint8_t>(transport)};
    out.insert(out.end(), quoted.begin(), quoted.end());
    out.insert(out.end(), {download_recovery, upload_recovery, static_cast<uint8_t>(file_information)});
    return out;
}

bool BPlusSettings::parse(const std::vector<uint8_t>& packet, BPlusSettings& out) {
    if (packet.empty() || packet[0] != kPacketSettings) return false;
    auto at = [&](size_t i) { return i < packet.size() ? packet[i] : uint8_t{0}; };
    out.window_send = at(1);
    out.window_receive = at(2);
    out.buffer = at(3);
    out.check = at(4);
    out.quote_level = at(5);
    out.transport = at(6) != 0;
    for (size_t i = 0; i < out.quoted.size(); ++i) out.quoted[i] = at(7 + i);
    out.download_recovery = at(15);
    out.upload_recovery = at(16);
    out.file_information = at(17) != 0;
    return true;
}

BPlusLink::BPlusLink(Side side, const BPlusSettings& own) : side_(side), own_(own), agreed_(own) {
    agreed_.check = 0; // Until both have answered, packets carry the plain checksum.
    agreed_.window_send = 1;
}

ChecksumMode BPlusLink::mode() const { return static_cast<ChecksumMode>(agreed_.check); }

void BPlusLink::put(std::initializer_list<uint8_t> bytes) { output_.insert(output_.end(), bytes); }

std::vector<uint8_t> BPlusLink::take_output() {
    std::vector<uint8_t> out;
    out.swap(output_);
    return out;
}

void BPlusLink::fail(const std::string& reason) {
    if (failed()) return;
    state_ = State::Failed;
    error_ = reason;
}

void BPlusLink::start(int64_t now) {
    if (side_ != Side::Host || state_ != State::Waiting) return;
    state_ = State::Asked;
    put({kBPlusENQ});
    deadline_ = now + kAnswerTime;
}

void BPlusLink::check_time(int64_t now) {
    if (failed() || now < deadline_ || (outstanding_.empty() && state_ != State::Asked)) return;
    enquire(now);
}

void BPlusLink::enquire(int64_t now) {
    if (++tries_ > kMaxTries) {
        fail("The other side no longer answers.");
        return;
    }
    if (state_ == State::Asked) put({kBPlusENQ});
    else {
        put({kBPlusENQ, kBPlusENQ});
        if (mode() == ChecksumMode::Crc16CcittRefl) put({kBPlusRS});
        enquired_ = true;
    }
    deadline_ = now + kAnswerTime;
}

void BPlusLink::receive(const uint8_t* data, size_t size, int64_t now) {
    for (size_t i = 0; i < size && !failed(); ++i) take(data[i], now);
}

void BPlusLink::take(uint8_t b, int64_t now) {
    switch (reading_) {
    case Reading::Idle: // Anything else, such as the separator behind a packet, means nothing here.
        if (b == kBPlusDLE) reading_ = Reading::AfterDle;
        else if (b == kBPlusENQ) answer_enquiry();
        // One damaged packet makes the other side refuse all that follow it. One question is enough.
        else if (b == kBPlusNAK && !outstanding_.empty() && !enquired_) enquire(now);
        break;
    case Reading::AfterDle:
        reading_ = Reading::Idle;
        if (b == 'B') reading_ = Reading::Number;
        else if (b == '+') reading_ = Reading::AfterPlus;
        else if (b == ';') deadline_ = now + kAnswerTime; // Wait a little longer
        else if (b >= '0' && b <= '9') acknowledged(static_cast<uint8_t>(b - '0'), now);
        else if (b == kBPlusENQ) answer_enquiry();
        break;
    case Reading::AfterPlus:
        reading_ = Reading::Idle;
        offers_bplus_ = offers_bplus_ || b == '+';
        break;
    case Reading::Number:
        reading_ = b >= '0' && b <= '9' ? Reading::Data : Reading::Idle;
        incoming_ = {static_cast<uint8_t>(b - '0'), {}};
        break;
    case Reading::Data:
        if (b == kBPlusETX) {
            reading_ = Reading::Check;
            check_.clear();
        }
        else if (b == kBPlusDLE) reading_ = Reading::Quoted;
        else if (b == kBPlusENQ) answer_enquiry();
        else take_data(b);
        break;
    case Reading::Quoted:
        reading_ = Reading::Data;
        take_data(unquote(b));
        break;
    case Reading::Check:
        if (b == kBPlusDLE) reading_ = Reading::QuotedCheck;
        else take_check(b, now);
        break;
    case Reading::QuotedCheck:
        take_check(unquote(b), now);
        break;
    }
}

void BPlusLink::take_data(uint8_t b) {
    // The type and as many bytes as were agreed; the settings themselves always fit.
    const size_t room = std::max<size_t>(size_t{agreed_.buffer} * 128, 32) + 1;
    if (incoming_.data.size() >= room) {
        reading_ = Reading::Idle;
        refuse("A packet was longer than agreed.");
        return;
    }
    incoming_.data.push_back(b);
}

void BPlusLink::take_check(uint8_t b, int64_t now) {
    check_.push_back(b);
    reading_ = Reading::Check;
    if (check_.size() < (mode() == ChecksumMode::ClassicB8Bit ? 1u : 2u)) return;
    reading_ = Reading::Idle;

    std::vector<uint8_t> covered{static_cast<uint8_t>('0' + incoming_.number)};
    covered.insert(covered.end(), incoming_.data.begin(), incoming_.data.end());
    covered.push_back(kBPlusETX);
    bool good = false;
    switch (mode()) {
    case ChecksumMode::ClassicB8Bit:
        good = check_[0] == bplus_checksum8(covered.data(), covered.size());
        break;
    case ChecksumMode::Crc16CcittMsb:
        good = (check_[0] << 8 | check_[1]) == bplus_crc16_msb(covered.data(), covered.size());
        break;
    case ChecksumMode::Crc16CcittRefl:
        good = (check_[1] << 8 | check_[0]) == (bplus_crc16_refl(covered.data(), covered.size()) ^ 0xFFFF);
        break;
    }
    if (good && !incoming_.data.empty()) take_packet(now);
    else refuse("Packets keep arriving damaged.");
}

void BPlusLink::refuse(const char* reason) {
    if (refusing_) return; // The question that follows the first refusal has not come yet.
    refusing_ = true;
    if (++refused_ > kMaxTries) {
        fail(reason);
        return;
    }
    put({kBPlusNAK});
    if (mode() == ChecksumMode::Crc16CcittRefl) put({kBPlusRS});
}

void BPlusLink::acknowledge() {
    const auto answer = bplus_make_ack(last_received_, mode());
    output_.insert(output_.end(), answer.begin(), answer.end());
}

void BPlusLink::answer_enquiry() {
    refusing_ = false;
    if (side_ == Side::Terminal && !ready()) put({kBPlusDLE, '+', '+'});
    acknowledge();
}

void BPlusLink::take_packet(int64_t now) {
    const uint8_t type = incoming_.data[0];
    if (type != kPacketFailure && incoming_.number != next(last_received_)) {
        // The answer to a packet got lost, so it came again.
        if (incoming_.number == last_received_) acknowledge();
        else refuse("Packets arrive out of order.");
        return;
    }
    last_received_ = incoming_.number;
    refused_ = 0;
    refusing_ = false;
    acknowledge();

    if (type == kPacketFailure) {
        // The letter behind the type is a class; the rest is text.
        std::string text;
        for (size_t i = 2; i < incoming_.data.size() && text.size() < 200; ++i)
            if (incoming_.data[i] >= 0x20) text.push_back(static_cast<char>(incoming_.data[i]));
        fail(text.empty() ? "The other side gave up." : text);
        return;
    }
    if (type == kPacketSettings) {
        take_settings(now);
        return;
    }
    if (!ready() || (type != kPacketLast && type != kPacketMore)) {
        fail("An unexpected packet arrived.");
        return;
    }
    if (message_.size() + incoming_.data.size() - 1 > kMaxHmiMessage) {
        fail("A message was too long.");
        return;
    }
    message_.insert(message_.end(), incoming_.data.begin() + 1, incoming_.data.end());
    if (type == kPacketLast) {
        messages_.push_back(std::move(message_));
        message_.clear();
    }
}

void BPlusLink::agree(const BPlusSettings& other) {
    agreed_.window_send = std::max<uint8_t>(1, std::min({own_.window_send, other.window_receive, uint8_t{5}}));
    agreed_.window_receive = own_.window_receive;
    agreed_.buffer = std::min(own_.buffer, other.buffer ? other.buffer : uint8_t{4});
    agreed_.transport = own_.transport && other.transport;
}

void BPlusLink::take_settings(int64_t now) {
    BPlusSettings other;
    BPlusSettings::parse(incoming_.data, other);
    if (!other.transport) {
        fail("The other side cannot carry messages in packets.");
        return;
    }
    if (side_ == Side::Terminal && state_ == State::Waiting) {
        agree(other);
        state_ = State::Offered;
        // Until the "+" packets are through, both directions share one row of numbers.
        last_sent_ = last_received_;
        transmit(own_.packet(), now);
        last_received_ = last_sent_;
        next_check_ = std::min({own_.check, other.check, uint8_t{2}}); // begins with the answer
    }
    else if (side_ == Side::Host && state_ == State::Offered) {
        agree(other);
        outstanding_.clear();
        last_sent_ = last_received_;
        agreed_.check = std::min({own_.check, other.check, uint8_t{2}});
        begin(now);
    }
    else fail("The other side changed its settings in the middle.");
}

void BPlusLink::begin(int64_t now) {
    state_ = State::Ready;
    last_acknowledged_ = last_sent_;
    enquired_ = false;
    tries_ = 0;
    fill_window(now);
}

void BPlusLink::acknowledged(uint8_t number, int64_t now) {
    if (state_ == State::Asked) {
        if (!offers_bplus_) {
            fail("The terminal has no B+ protocol.");
            return;
        }
        state_ = State::Offered;
        tries_ = 0;
        last_sent_ = number;
        transmit(own_.packet(), now);
        last_received_ = last_sent_;
        return;
    }
    if (enquired_ && number == last_acknowledged_) {
        enquired_ = false;
        for (const auto& packet : outstanding_) put_packet(packet);
        deadline_ = now + kAnswerTime;
        return;
    }
    const auto found = std::find_if(outstanding_.begin(), outstanding_.end(),
                                    [&](const Packet& p) { return p.number == number; });
    if (found == outstanding_.end()) return;
    outstanding_.erase(outstanding_.begin(), found + 1); // Older ones have arrived as well.
    last_acknowledged_ = number;
    tries_ = 0;
    deadline_ = now + kAnswerTime;
    if (side_ == Side::Terminal && state_ == State::Offered) {
        agreed_.check = next_check_;
        begin(now);
        return;
    }
    fill_window(now);
}

void BPlusLink::put_packet(const Packet& packet) {
    const auto wire = bplus_encode_frame({packet.number, packet.data, mode()});
    output_.insert(output_.end(), wire.begin(), wire.end());
}

void BPlusLink::transmit(std::vector<uint8_t> data, int64_t now) {
    last_sent_ = next(last_sent_);
    outstanding_.push_back({last_sent_, std::move(data)});
    put_packet(outstanding_.back());
    if (outstanding_.size() == 1) deadline_ = now + kAnswerTime;
}

void BPlusLink::fill_window(int64_t now) {
    while (ready() && !queue_.empty() && outstanding_.size() < agreed_.window_send) {
        transmit(std::move(queue_.front()), now);
        queue_.pop_front();
    }
}

bool BPlusLink::send(const std::vector<uint8_t>& message, int64_t now) {
    if (!ready() || message.empty() || message.size() > kMaxHmiMessage) return false;
    const size_t room = size_t{agreed_.buffer} * 128;
    for (size_t at = 0; at < message.size(); at += room) {
        const size_t size = std::min(room, message.size() - at);
        std::vector<uint8_t> data{at + size < message.size() ? kPacketMore : kPacketLast};
        data.insert(data.end(), message.begin() + static_cast<std::ptrdiff_t>(at),
                    message.begin() + static_cast<std::ptrdiff_t>(at + size));
        queue_.push_back(std::move(data));
    }
    fill_window(now);
    return true;
}

bool BPlusLink::next_message(std::vector<uint8_t>& message) {
    if (messages_.empty()) return false;
    message = std::move(messages_.front());
    messages_.pop_front();
    return true;
}

} // namespace cis
