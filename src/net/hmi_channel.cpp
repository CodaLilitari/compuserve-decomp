#include "hmi_channel.h"
#include <algorithm>
#include <chrono>

namespace cis {

namespace {
constexpr int kSendTime = 30000;
int left(int64_t until) { return static_cast<int>(std::clamp<int64_t>(until - clock_ms(), 0, 1000)); }
}

int64_t clock_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

bool HmiChannel::flush() {
    const Bytes out = link_.take_output();
    return out.empty() || line_.send(out, kSendTime);
}

bool HmiChannel::step(int milliseconds) {
    Bytes in;
    const bool open = line_.receive(in, milliseconds);
    link_.receive(in.data(), in.size(), clock_ms());
    link_.check_time(clock_ms());
    return flush() && open && !link_.failed();
}

bool HmiChannel::open(const Bytes& first, int milliseconds) {
    const int64_t until = clock_ms() + milliseconds;
    link_.start(clock_ms());
    link_.receive(first.data(), first.size(), clock_ms());
    if (!flush()) return false;
    while (!link_.ready() && left(until))
        if (!step(left(until))) return false;
    return link_.ready();
}

bool HmiChannel::send(const Bytes& message, int milliseconds) {
    if (!link_.send(message, clock_ms()) || !flush()) return false;
    const int64_t until = clock_ms() + milliseconds;
    while (link_.waiting() > 8)
        if (!left(until) || !step(left(until))) return false;
    return true;
}

HmiChannel::Result HmiChannel::receive(Bytes& message, int milliseconds) {
    const int64_t until = clock_ms() + milliseconds;
    while (true) {
        if (link_.next_message(message)) return Result::Message;
        if (link_.failed() || !line_.is_open()) return Result::Closed;
        const int wait = left(until);
        step(wait);
        if (!wait && !link_.failed() && line_.is_open()) return link_.next_message(message) ? Result::Message : Result::Nothing;
    }
}

bool HmiChannel::settle(int milliseconds) {
    const int64_t until = clock_ms() + milliseconds;
    while (!link_.settled())
        if (!left(until) || !step(left(until))) return link_.settled();
    return true;
}

} // namespace cis
