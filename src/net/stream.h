#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace cis {
namespace net {

// A TCP connection. Every wait ends when its time is up. The cancel flag closes the connection.
class Stream {
public:
    Stream() = default;
    explicit Stream(intptr_t accepted);
    ~Stream() { close(); }
    Stream(const Stream&) = delete;
    Stream& operator=(const Stream&) = delete;

    void set_cancel(const std::atomic<bool>* flag) { cancel_ = flag; }
    // Tries all addresses of the host, IPv6 and IPv4, within the time given.
    bool connect(const std::string& host, uint16_t port, int milliseconds);
    bool send(const std::vector<uint8_t>& bytes, int milliseconds);
    // Waits up to the given time and appends what has arrived. False when the connection is gone.
    bool receive(std::vector<uint8_t>& out, int milliseconds);
    bool is_open() const { return sock_ >= 0; }
    void close();

private:
    bool cancelled() const { return cancel_ && cancel_->load(); }
    intptr_t sock_ = -1;
    const std::atomic<bool>* cancel_ = nullptr;
};

class Listener {
public:
    ~Listener() { close(); }
    bool open(const std::string& host, uint16_t port);
    uint16_t port() const { return port_; }
    // Null when nobody came in that time.
    std::unique_ptr<Stream> accept(int milliseconds);
    void close();

private:
    intptr_t sock_ = -1;
    uint16_t port_ = 0;
};

} // namespace net
} // namespace cis
