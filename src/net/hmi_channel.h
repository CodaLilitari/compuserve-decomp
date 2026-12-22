#pragma once
#include "cis_link.h"
#include "stream.h"

namespace cis {

// HMI messages over a connection: a BPlusLink with a socket and a clock
class HmiChannel {
public:
    using Bytes = std::vector<uint8_t>;
    enum class Result { Message, Nothing, Closed };

    HmiChannel(net::Stream& line, BPlusLink::Side side) : line_(line), link_(side), side_(side) {}

    // Agree on the packets. `first` holds what has arrived behind the line that started the protocol.
    bool open(const Bytes& first, int milliseconds);
    // Large amounts leave little by little, so this may read as well.
    bool send(const Bytes& message, int milliseconds);
    // Closed when the connection has ended and nothing is left to read.
    Result receive(Bytes& message, int milliseconds);
    // Wait until the other side has everything.
    bool settle(int milliseconds);
    const std::string& problem() const { return link_.error(); }

private:
    // One step: read for a while, answer, look at the clock. False when the connection is gone.
    bool step(int milliseconds);
    bool flush();

    net::Stream& line_;
    BPlusLink link_;
    const BPlusLink::Side side_;
};

int64_t clock_ms();

} // namespace cis
