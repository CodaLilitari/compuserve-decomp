// Portable CompuServe HMI + B+ Interactive Terminal Client (cis_cli)
#include "cis_session.h"
#include "cis_eras.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    std::string host = "127.0.0.1";
    uint16_t port = cis::kDefaultWinCimPort;
    std::string user_id = "70000,1234";
    std::string password = "demo";
    bool demo_mode = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--host") == 0 && i + 1 < argc) host = argv[++i];
        else if (std::strcmp(argv[i], "--port") == 0 && i + 1 < argc) port = static_cast<uint16_t>(std::atoi(argv[++i]));
        else if (std::strcmp(argv[i], "--user") == 0 && i + 1 < argc) user_id = argv[++i];
        else if (std::strcmp(argv[i], "--pass") == 0 && i + 1 < argc) password = argv[++i];
        else if (std::strcmp(argv[i], "--demo") == 0) demo_mode = true;
    }

    cis::CisServer local_srv;
    if (demo_mode) {
        if (!local_srv.start("127.0.0.1", 0)) {
            std::fprintf(stderr, "Failed to start local loopback CompuServe server.\n");
            return 1;
        }
        host = "127.0.0.1";
        port = local_srv.bound_port();
    }

    cis::CisClient cli;
    if (!cli.connect_and_login(host, port, user_id, password, cis::kEscIdCsi301Term)) {
        std::fprintf(stderr, "Connection/login failed to %s:%u\n", host.c_str(), port);
        return 1;
    }

    std::printf("Connected to CompuServe Gateway %s:%u as %s (%s)\n",
                host.c_str(), port, user_id.c_str(), cli.negotiated_esc_id().c_str());

    cis::DapMenuPage page;
    if (cli.dap_get_page("CIS:MAIN", page)) {
        std::printf("\n=== %s (%s) ===\n", page.title.c_str(), page.keyword.c_str());
        for (size_t i = 0; i < page.items.size(); ++i) {
            std::printf("  %zu. %-34s [%s]\n", i + 1, page.items[i].first.c_str(), page.items[i].second.c_str());
        }
    }

    if (demo_mode) {
        std::vector<cis::ForumMessage> fmsgs;
        if (cli.fap_list_messages(fmsgs)) {
            std::printf("\n[FAP Forum Messages: %zu]\n", fmsgs.size());
            for (const auto& m : fmsgs) {
                std::printf("  #%u [%s] %s (%s): %s\n", m.id, m.section.c_str(), m.author.c_str(), m.user_id.c_str(), m.subject.c_str());
            }
        }
        std::vector<cis::StockQuote> qs;
        if (cli.hmi_get_quotes({"HRB", "CSRV", "DEC"}, qs)) {
            std::printf("\n[HMI Quotes]\n");
            for (const auto& q : qs) {
                std::printf("  %-5s %-36s %7s (%s)\n", q.ticker.c_str(), q.company.c_str(), q.price.c_str(), q.change.c_str());
            }
        }
        std::string wx;
        if (cli.hmi_get_weather("CMH", wx)) {
            std::printf("\n[HMI Weather] %s\n", wx.c_str());
        }
        cli.disconnect();
        return 0;
    }

    std::printf("\nCommands: go <kw> | forum | mail | cb <msg> | quotes | weather <city> | news | quit\n");
    std::string line;
    while (std::printf("\nCIS! "), std::fflush(stdout), std::getline(std::cin, line)) {
        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;
        if (cmd == "quit" || cmd == "bye" || cmd == "/log") break;
        if (cmd == "go") {
            std::string kw; iss >> kw;
            if (kw.empty()) kw = "CIS:MAIN";
            if (cli.dap_get_page(kw, page)) {
                std::printf("=== %s ===\n", page.title.c_str());
                for (size_t i = 0; i < page.items.size(); ++i)
                    std::printf("  %zu. %s [%s]\n", i + 1, page.items[i].first.c_str(), page.items[i].second.c_str());
            }
        } else if (cmd == "forum") {
            std::vector<cis::ForumMessage> fmsgs;
            if (cli.fap_list_messages(fmsgs)) {
                for (const auto& m : fmsgs)
                    std::printf("  #%u [%s] %s: %s\n", m.id, m.section.c_str(), m.author.c_str(), m.subject.c_str());
            }
        } else if (cmd == "mail") {
            std::vector<cis::MailMessage> mms;
            if (cli.emp_list_mail(mms)) {
                for (const auto& m : mms)
                    std::printf("  #%u From:%s Subj:%s\n", m.id, m.from.c_str(), m.subject.c_str());
            }
        } else if (cmd == "cb") {
            std::string msg;
            std::getline(iss, msg);
            if (!msg.empty() && msg[0] == ' ') msg.erase(0, 1);
            if (!msg.empty()) cli.rtc_send_room(1, msg);
            std::vector<cis::CbChatLine> cls;
            if (cli.rtc_listen(cls)) {
                for (const auto& c : cls)
                    std::printf("  [Ch%u] <%s> %s\n", c.channel, c.handle.c_str(), c.text.c_str());
            }
        } else if (cmd == "quotes") {
            std::vector<cis::StockQuote> qs;
            if (cli.hmi_get_quotes({"HRB", "CSRV", "DEC"}, qs)) {
                for (const auto& q : qs)
                    std::printf("  %-5s %s %s (%s)\n", q.ticker.c_str(), q.company.c_str(), q.price.c_str(), q.change.c_str());
            }
        } else if (cmd == "weather") {
            std::string city; iss >> city;
            if (city.empty()) city = "CMH";
            std::string wx;
            if (cli.hmi_get_weather(city, wx)) std::printf("  %s\n", wx.c_str());
        } else if (cmd == "news") {
            std::vector<std::pair<std::string, std::string>> ns;
            if (cli.nsp_list_stories(ns)) {
                for (const auto& s : ns) std::printf("  * %s\n    %s\n", s.first.c_str(), s.second.c_str());
            }
        }
    }
    cli.disconnect();
    return 0;
}
