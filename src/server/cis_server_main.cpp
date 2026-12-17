// Open-Source Standalone CompuServe B+ / HMI Revival Server (cis_server)
#include "cis_session.h"
#include "cis_eras.h"
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <thread>

static std::atomic<bool> g_stop{false};
static void on_sigint(int) { g_stop.store(true); }

int main(int argc, char** argv) {
    std::string bind_host = "127.0.0.1";
    uint16_t port = cis::kDefaultWinCimPort;

    for (int i = 1; i < argc; ++i) {
        if ((std::strcmp(argv[i], "--host") == 0 || std::strcmp(argv[i], "-b") == 0) && i + 1 < argc) {
            bind_host = argv[++i];
        } else if ((std::strcmp(argv[i], "--port") == 0 || std::strcmp(argv[i], "-p") == 0) && i + 1 < argc) {
            port = static_cast<uint16_t>(std::atoi(argv[++i]));
        } else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            std::printf("Usage: cis_server [--host 127.0.0.1] [--port 4144]\n");
            return 0;
        }
    }

    std::signal(SIGINT, on_sigint);
    std::signal(SIGTERM, on_sigint);

    cis::CisServer srv;
    if (!srv.start(bind_host, port)) {
        std::fprintf(stderr, "Failed to bind CompuServe HMI/B+ server on %s:%u\n", bind_host.c_str(), port);
        return 1;
    }

    std::printf("CompuServe Clean-Room HMI/B+ Server listening on %s:%u\n", bind_host.c_str(), srv.bound_port());
    std::printf("Supported CAPs: Core(0x00), DAP(0x01), EMP(0x02), FAP(0x03)+RTC, NSP(0x06), B+ CRC-16-CCITT\n");
    std::fflush(stdout);

    while (!g_stop.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    srv.stop();
    return 0;
}
