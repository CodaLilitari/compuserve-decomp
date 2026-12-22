// cis_server: a host for the terminals of this project
#include "cis_eras.h"
#include "cis_session.h"
#include "../cli/console.h"
#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

static std::atomic<bool> g_stop{false};
static void on_signal(int) { g_stop.store(true); }

static int usage(FILE* out) {
    std::fprintf(out,
        "Usage: cis_server [--data DIRECTORY] [--host 127.0.0.1] [--port %u] [--idle MINUTES]\n"
        "       cis_server --data DIRECTORY --members\n"
        "       cis_server --data DIRECTORY --add-member \"70000,1234\" \"NAME\"   (asks for the password)\n"
        "       cis_server --data DIRECTORY --remove-member \"70000,1234\"\n"
        "\n"
        "Members and their mail live in DIRECTORY. Without it the server has two sample members,\n"
        "70000,1234 and 70000,1001, both with the password \"demo\", and keeps nothing.\n"
        "\n"
        "The protocol is from 1995: passwords and mail travel unencrypted. Use --host with another\n"
        "address only in a network that you trust.\n", unsigned{cis::kDefaultWinCimPort});
    return out == stdout ? 0 : 2;
}

int main(int argc, char** argv) {
    std::string host = "127.0.0.1", data, add, name, remove;
    long port = cis::kDefaultWinCimPort, idle = 30;
    bool members = false;
    for (int i = 1; i < argc; ++i) {
        const std::string option = argv[i];
        const auto value = [&](std::string& out) { return i + 1 < argc && (out = argv[++i], true); };
        const auto number = [&](long& out, long most) {
            std::string text;
            char* end = nullptr;
            if (!value(text)) return false;
            out = std::strtol(text.c_str(), &end, 10);
            return !text.empty() && !*end && out >= 0 && out <= most;
        };
        if (option == "--help" || option == "-h") return usage(stdout);
        const bool good = option == "--host" || option == "-b" ? value(host)
                        : option == "--port" || option == "-p" ? number(port, 65535)
                        : option == "--idle" ? number(idle, 1440)
                        : option == "--data" ? value(data)
                        : option == "--add-member" ? value(add) && value(name)
                        : option == "--remove-member" ? value(remove)
                        : option == "--members" ? (members = true) : false;
        if (!good) return usage(stderr);
    }

    cis::CisServer server;
    std::string error;
    if (data.empty()) {
        if (members || !add.empty() || !remove.empty()) return usage(stderr);
        server.add_samples();
    }
    else if (!server.store().open(cis::file_name(data), error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    for (const auto& file : server.store().unreadable()) std::fprintf(stderr, "Left alone, because it is damaged: %s\n", file.c_str());

    if (!add.empty() || !remove.empty() || members) {
        bool good = true;
        if (!add.empty()) good = server.store().set_member(add, cis::from_argument(name), cis::ask_password("Password for " + add + ": "), error);
        else if (!remove.empty()) good = server.store().remove_member(remove, error);
        if (!good) std::fprintf(stderr, "%s\n", error.c_str());
        if (members)
            for (const auto& m : server.store().members()) {
                const auto count = static_cast<unsigned>(server.store().list(m.id).size());
                std::printf("%-12s %s (%u message%s)\n", m.id.c_str(), cis::to_terminal(m.name).c_str(), count, count == 1 ? "" : "s");
            }
        else if (good) std::printf("Done. A server that is running now must be restarted to notice.\n");
        return good ? 0 : 1;
    }

    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);
    server.set_idle_time(std::chrono::minutes(std::max(idle, 1L)));
    if (!server.start(host, static_cast<uint16_t>(port))) {
        std::fprintf(stderr, "Cannot listen on %s, port %ld.\n", host.c_str(), port);
        return 1;
    }
    std::printf("Listening on %s, port %u. %u members%s.\n", host.c_str(), server.bound_port(),
                static_cast<unsigned>(server.store().members().size()), data.empty() ? ", samples that are not kept" : "");
    if (server.store().members().empty()) std::printf("Nobody can sign on yet. Use --add-member.\n");
    std::fflush(stdout);
    while (!g_stop) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    server.stop();
    return 0;
}
