#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "stream.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace cis {
namespace net {

namespace {

using Clock = std::chrono::steady_clock;
constexpr int kSlice = 100; // Longest single wait before looking at the cancel flag again

int remaining_ms(Clock::time_point deadline) {
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
    return left > 0 ? static_cast<int>(left) : 0;
}

#ifdef _WIN32
using Native = SOCKET;
using Length = int;
bool ready_to_use() {
    static const bool done = [] { WSADATA w; return WSAStartup(MAKEWORD(2, 2), &w) == 0; }();
    return done;
}
void close_native(intptr_t s) { closesocket(static_cast<Native>(s)); }
int send_native(intptr_t s, const uint8_t* p, size_t n) {
    return ::send(static_cast<Native>(s), reinterpret_cast<const char*>(p), static_cast<int>(n), 0);
}
int recv_native(intptr_t s, uint8_t* p, size_t n) {
    return ::recv(static_cast<Native>(s), reinterpret_cast<char*>(p), static_cast<int>(n), 0);
}
bool would_block() {
    const int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
}
void prepare_native(intptr_t s) {
    u_long on = 1;
    ioctlsocket(static_cast<Native>(s), FIONBIO, &on);
}
#else
using Native = int;
using Length = socklen_t;
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
bool ready_to_use() { return true; }
void close_native(intptr_t s) { ::close(static_cast<Native>(s)); }
// Writing to a connection the other side closed must fail, not end the program with a signal.
int send_native(intptr_t s, const uint8_t* p, size_t n) {
    return static_cast<int>(::send(static_cast<Native>(s), p, n, MSG_NOSIGNAL));
}
int recv_native(intptr_t s, uint8_t* p, size_t n) { return static_cast<int>(::recv(static_cast<Native>(s), p, n, 0)); }
bool would_block() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR; }
void prepare_native(intptr_t s) {
    const int fd = static_cast<Native>(s);
    ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    ::fcntl(fd, F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
    const int on = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
}
#endif

void set_option(intptr_t s, int level, int name) {
    const int on = 1;
    ::setsockopt(static_cast<Native>(s), level, name, reinterpret_cast<const char*>(&on), sizeof(on));
}

int problem_native(intptr_t s) {
    int problem = 0;
    Length size = sizeof(problem);
    ::getsockopt(static_cast<Native>(s), SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&problem), &size);
    return problem;
}

// Above zero when the socket is ready or has failed, zero when the time is up, below zero on an error.
int wait_native(intptr_t s, bool writing, int milliseconds) {
#ifdef _WIN32
    fd_set wanted, failed;
    FD_ZERO(&wanted);
    FD_ZERO(&failed);
    FD_SET(static_cast<Native>(s), &wanted);
    FD_SET(static_cast<Native>(s), &failed);
    timeval tv{milliseconds / 1000, (milliseconds % 1000) * 1000};
    return ::select(0, writing ? nullptr : &wanted, writing ? &wanted : nullptr, &failed, &tv);
#else
    pollfd p{static_cast<Native>(s), static_cast<short>(writing ? POLLOUT : POLLIN), 0};
    const int n = ::poll(&p, 1, milliseconds);
    return n < 0 && errno == EINTR ? 0 : n;
#endif
}

// The addresses of a host; for listening when `host` is empty or "*"
struct Addresses {
    Addresses(const std::string& host, uint16_t port, bool listening) {
        addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_flags = listening ? AI_PASSIVE : 0;
        const bool any = host.empty() || host == "*";
        if (::getaddrinfo(any ? nullptr : host.c_str(), std::to_string(port).c_str(), &hints, &first) != 0) first = nullptr;
    }
    ~Addresses() { if (first) ::freeaddrinfo(first); }
    addrinfo* first = nullptr;
};

} // namespace

Stream::Stream(intptr_t accepted) : sock_(accepted) {
    prepare_native(sock_);
    set_option(sock_, IPPROTO_TCP, TCP_NODELAY);
}

void Stream::close() {
    if (sock_ >= 0) close_native(sock_);
    sock_ = -1;
}

bool Stream::connect(const std::string& host, uint16_t port, int milliseconds) {
    close();
    if (!ready_to_use() || host.empty()) return false;
    const Addresses found(host, port, false);
    int count = 0;
    for (const auto* a = found.first; a; a = a->ai_next) ++count;
    for (const auto* a = found.first; a && !cancelled(); a = a->ai_next) {
        const auto fd = static_cast<intptr_t>(::socket(a->ai_family, a->ai_socktype, a->ai_protocol));
        if (fd < 0) continue;
        prepare_native(fd);
        bool open = ::connect(static_cast<Native>(fd), a->ai_addr, static_cast<Length>(a->ai_addrlen)) == 0;
        if (!open && would_block()) {
            // One dead address must not use up the time of the others.
            const auto until = Clock::now() + std::chrono::milliseconds(milliseconds / count);
            int ready = 0;
            while (!ready && remaining_ms(until) && !cancelled())
                ready = wait_native(fd, true, std::min(kSlice, remaining_ms(until)));
            open = ready > 0 && problem_native(fd) == 0;
        }
        if (open && !cancelled()) {
            sock_ = fd;
            set_option(sock_, IPPROTO_TCP, TCP_NODELAY);
            return true;
        }
        close_native(fd);
    }
    return false;
}

bool Stream::send(const std::vector<uint8_t>& bytes, int milliseconds) {
    if (!is_open()) return false;
    const auto deadline = Clock::now() + std::chrono::milliseconds(milliseconds);
    for (size_t sent = 0; sent < bytes.size();) {
        const int n = send_native(sock_, bytes.data() + sent, bytes.size() - sent);
        if (n > 0) {
            sent += static_cast<size_t>(n);
            continue;
        }
        if (n == 0 || !would_block() || !remaining_ms(deadline) || cancelled()) {
            close(); // Half a packet cannot be taken back.
            return false;
        }
        wait_native(sock_, true, kSlice);
    }
    return true;
}

bool Stream::receive(std::vector<uint8_t>& out, int milliseconds) {
    if (!is_open()) return false;
    const auto deadline = Clock::now() + std::chrono::milliseconds(milliseconds);
    int ready = 0;
    do {
        if (cancelled()) {
            close();
            return false;
        }
        ready = wait_native(sock_, false, std::min(kSlice, remaining_ms(deadline)));
    } while (!ready && remaining_ms(deadline));
    if (!ready) return true;

    uint8_t part[4096];
    const int n = ready > 0 ? recv_native(sock_, part, sizeof(part)) : -1;
    if (n > 0) out.insert(out.end(), part, part + n);
    else if (n == 0 || ready < 0 || !would_block()) {
        close();
        return false;
    }
    return true;
}

bool Listener::open(const std::string& host, uint16_t port) {
    close();
    if (!ready_to_use()) return false;
    const Addresses found(host, port, true);
    for (const auto* a = found.first; a; a = a->ai_next) {
        const auto fd = static_cast<intptr_t>(::socket(a->ai_family, a->ai_socktype, a->ai_protocol));
        if (fd < 0) continue;
        prepare_native(fd);
#ifdef _WIN32
        set_option(fd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE); // SO_REUSEADDR would let others take the port.
#else
        set_option(fd, SOL_SOCKET, SO_REUSEADDR);
#endif
        sockaddr_storage actual{};
        Length size = sizeof(actual);
        if (::bind(static_cast<Native>(fd), a->ai_addr, static_cast<Length>(a->ai_addrlen)) == 0 &&
            ::listen(static_cast<Native>(fd), 16) == 0 &&
            ::getsockname(static_cast<Native>(fd), reinterpret_cast<sockaddr*>(&actual), &size) == 0) {
            sock_ = fd;
            port_ = ntohs(actual.ss_family == AF_INET6 ? reinterpret_cast<sockaddr_in6*>(&actual)->sin6_port
                                                       : reinterpret_cast<sockaddr_in*>(&actual)->sin_port);
            return true;
        }
        close_native(fd);
    }
    return false;
}

std::unique_ptr<Stream> Listener::accept(int milliseconds) {
    if (sock_ < 0) return nullptr;
    if (wait_native(sock_, false, milliseconds) <= 0) return nullptr;
    const auto fd = static_cast<intptr_t>(::accept(static_cast<Native>(sock_), nullptr, nullptr));
    if (fd >= 0) return std::make_unique<Stream>(fd);
    // Out of handles, for instance: the caller comes again at once, so do not spin.
    if (!would_block()) std::this_thread::sleep_for(std::chrono::milliseconds(kSlice));
    return nullptr;
}

void Listener::close() {
    if (sock_ >= 0) close_native(sock_);
    sock_ = -1;
}

} // namespace net
} // namespace cis
