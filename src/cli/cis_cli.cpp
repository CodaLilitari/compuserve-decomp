// cis_cli: signs on to a host and uses its services from a command line
#include "console.h"
#include "cis_eras.h"
#include "cis_session.h"
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

namespace {

int usage(FILE* out) {
    std::fprintf(out,
        "Usage: cis_cli [--host 127.0.0.1] [--port %u] --user \"70000,1234\" [--pass PASSWORD]\n"
        "       cis_cli --demo     (a short tour with a server of its own)\n"
        "Without --pass the program asks for the password.\n", unsigned{cis::kDefaultWinCimPort});
    return out == stdout ? 0 : 2;
}

// What others wrote must not be able to steer the terminal.
std::string plain(const std::string& s, bool lines = false) {
    std::string out;
    for (char c : s) {
        const auto b = static_cast<unsigned char>(c);
        out += b >= 0x20 && b != 0x7F ? c : (lines && c == '\n') ? '\n' : ' ';
    }
    return cis::to_terminal(out);
}

void show_page(const cis::DapMenuPage& page) {
    std::printf("\n=== %s (%s) ===\n", plain(page.title).c_str(), plain(page.keyword).c_str());
    for (size_t i = 0; i < page.items.size(); ++i)
        std::printf("  %u. %-34s [%s]\n", static_cast<unsigned>(i + 1), plain(page.items[i].first).c_str(), plain(page.items[i].second).c_str());
}

void show_forum(cis::CisClient& client) {
    std::vector<cis::ForumMessage> list;
    if (client.fap_list_messages(list))
        for (const auto& m : list)
            std::printf("  #%u [%s] %s (%s): %s\n", m.id, plain(m.section).c_str(), plain(m.author).c_str(),
                        plain(m.user_id).c_str(), plain(m.subject).c_str());
}

void show_quotes(cis::CisClient& client) {
    std::vector<cis::StockQuote> list;
    if (client.hmi_get_quotes({"HRB", "CSRV", "DEC"}, list))
        for (const auto& q : list)
            std::printf("  %-5s %-36s %7s (%s)\n", plain(q.ticker).c_str(), plain(q.company).c_str(), plain(q.price).c_str(),
                        plain(q.change).c_str());
}

void show_mail(cis::CisClient& client) {
    std::vector<cis::mail::Summary> list;
    if (!client.mail_list(list, {}, cis::mail::Summary::kSent)) return;
    if (list.empty()) std::printf("  No mail.\n");
    for (const auto& m : list)
        std::printf("  %5u  %04u-%02u-%02u  %-30s %s\n", m.number, m.sent.date.year, m.sent.date.month, m.sent.date.day,
                    plain(m.sender).c_str(), plain(m.subject).c_str());
}

void read_mail(cis::CisClient& client, unsigned number) {
    cis::MailItem m;
    if (number > 0xFFFF || !client.mail_read(static_cast<uint16_t>(number), m)) return;
    std::printf("From: %s [%s]\n", plain(m.sender.name).c_str(), plain(m.sender.id).c_str());
    for (const auto& r : m.recipients)
        std::printf("%s: %s [%s]\n", r.type == 0 ? "To" : "Copy", plain(r.party.name).c_str(), plain(r.party.address).c_str());
    std::printf("Sent: %04u-%02u-%02u %02u:%02u\nSubject: %s\n", m.sent.date.year, m.sent.date.month, m.sent.date.day,
                m.sent.hour, m.sent.minute, plain(m.subject).c_str());
    for (const auto& part : m.parts) {
        if (cis::mail::is_text(part.type)) std::printf("\n%s\n", plain(cis::mail::read_text(part.type, part.bytes), true).c_str());
        else std::printf("\n(Attached: %s, %u bytes)\n", plain(part.file_name).c_str(), static_cast<unsigned>(part.bytes.size()));
    }
}

void send_mail(cis::CisClient& client, std::istringstream& rest) {
    cis::MailItem m;
    std::string to, line, body;
    rest >> to;
    std::getline(rest >> std::ws, m.subject);
    if (to.empty() || m.subject.empty()) {
        std::printf("  send 70000,1001 SUBJECT\n");
        return;
    }
    std::printf("Write the message. A line with only a period ends it.\n");
    while (std::getline(std::cin, line) && line != "." && line != ".\r") body += cis::from_terminal(line) + "\n";
    m.recipients = {{{"", to}, {}, 0}};
    m.parts = {{cis::mail::kAsShown, "", "", cis::mail::write_text(cis::mail::kAsShown, body)}};
    std::vector<cis::mail::SendReply::Problem> problems;
    if (client.mail_send(m, problems)) std::printf("  Sent.\n");
}

int tour(cis::CisClient& client) {
    std::printf("\nMail:\n");
    show_mail(client);
    std::printf("\nForum messages:\n");
    show_forum(client);
    std::printf("\nQuotes:\n");
    show_quotes(client);
    std::string weather;
    if (client.hmi_get_weather("CMH", weather)) std::printf("\nWeather: %s\n", plain(weather).c_str());
    client.disconnect();
    return client.last_error().empty() ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    std::string host = "127.0.0.1", user, password;
    long port = cis::kDefaultWinCimPort;
    bool demo = false;
    for (int i = 1; i < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--help" || option == "-h") return usage(stdout);
        if (option == "--demo") demo = true;
        else if (i + 1 == argc) return usage(stderr);
        else if (option == "--host") host = argv[++i];
        else if (option == "--port") port = std::strtol(argv[++i], nullptr, 10);
        else if (option == "--user") user = argv[++i];
        else if (option == "--pass") password = cis::from_argument(argv[++i]);
        else return usage(stderr);
    }
    cis::CisServer own_server;
    if (demo) {
        own_server.add_samples();
        if (!own_server.start("127.0.0.1", 0)) {
            std::fprintf(stderr, "The server for the tour does not start.\n");
            return 1;
        }
        host = "127.0.0.1";
        port = own_server.bound_port();
        user = "70000,1234";
        password = "demo";
    }
    if (user.empty() || port < 1 || port > 65535) return usage(stderr);
    if (password.empty()) password = cis::ask_password("Password: ");

    cis::CisClient client;
    if (!client.connect_and_login(host, static_cast<uint16_t>(port), user, password)) {
        std::fprintf(stderr, "%s\n", client.last_error().c_str());
        return 1;
    }
    std::printf("Signed on to %s, port %ld, as %s\n", host.c_str(), port, user.c_str());
    cis::DapMenuPage page;
    if (client.dap_get_page("CIS:MAIN", page)) show_page(page);
    if (demo) return tour(client);

    std::printf("\nCommands: mail | read N | send MEMBER SUBJECT | delete N | go WORD | forum | cb [TEXT]\n"
                "          quotes | weather CITY | news | quit\n");
    std::string line;
    while (client.connected()) {
        for (const auto& notice : client.take_notices()) std::printf("* %s\n", plain(notice).c_str());
        std::printf("\nCIS! ");
        std::fflush(stdout);
        if (!std::getline(std::cin, line)) break;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream words(cis::from_terminal(line));
        std::string command, rest;
        words >> command;
        unsigned number = 0;
        if (command == "quit" || command == "bye" || command == "/log") break;
        if (!client.idle(0)) break; // What has arrived while the person was typing
        const auto tried = client.last_error();
        if (command == "mail") show_mail(client);
        else if (command == "read" && words >> number) read_mail(client, number);
        else if (command == "delete" && words >> number) {
            if (number <= 0xFFFF && client.mail_remove({static_cast<uint16_t>(number)})) std::printf("  Deleted.\n");
        }
        else if (command == "send") send_mail(client, words);
        else if (command == "go") {
            words >> rest;
            if (client.dap_get_page(rest.empty() ? "CIS:MAIN" : rest, page)) show_page(page);
        }
        else if (command == "forum") show_forum(client);
        else if (command == "cb") {
            std::getline(words >> std::ws, rest);
            std::vector<cis::CbChatLine> lines;
            if ((rest.empty() || client.rtc_send_room(1, rest)) && client.rtc_listen(lines))
                for (const auto& c : lines)
                    std::printf("  [Ch%u] <%s> %s\n", c.channel, plain(c.handle).c_str(), plain(c.text).c_str());
        }
        else if (command == "quotes") show_quotes(client);
        else if (command == "weather") {
            std::string report;
            words >> rest;
            if (client.hmi_get_weather(rest.empty() ? "CMH" : rest, report)) std::printf("  %s\n", plain(report).c_str());
        }
        else if (command == "news") {
            std::vector<std::pair<std::string, std::string>> stories;
            if (client.nsp_list_stories(stories))
                for (const auto& s : stories) std::printf("  * %s\n    %s\n", plain(s.first).c_str(), plain(s.second, true).c_str());
        }
        else if (!command.empty()) std::printf("  I do not know that command.\n");
        if (client.last_error() != tried) std::printf("  %s\n", plain(client.last_error()).c_str());
    }
    for (const auto& notice : client.take_notices()) std::printf("* %s\n", plain(notice).c_str());
    const bool lost = !client.connected();
    if (lost) std::printf("%s\n", plain(client.last_error()).c_str());
    client.disconnect();
    return lost ? 1 : 0;
}
