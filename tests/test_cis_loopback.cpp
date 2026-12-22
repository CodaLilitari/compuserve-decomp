// The server and the client over a real connection on this computer
#include "check.h"
#include "cis_session.h"
#include "../src/net/stream.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using cis::CisClient;
using cis::MailItem;
using Problems = std::vector<cis::mail::SendReply::Problem>;

namespace {

struct Host {
    Host() { CHECK(start()); }
    explicit Host(const std::string& directory) {
        std::string error;
        CHECK(server.store().open(directory, error));
        CHECK(start());
    }
    bool start() { return server.start("127.0.0.1", 0); }
    void sign_on(CisClient& client, const std::string& id, const std::string& password) {
        if (client.connect_and_login("127.0.0.1", server.bound_port(), id, password)) return;
        std::fprintf(stderr, "%s\n", client.last_error().c_str());
        CHECK(false);
    }
    cis::CisServer server;
};

MailItem letter(const std::string& to, const std::string& subject, const std::string& body) {
    MailItem m;
    m.subject = subject;
    m.recipients = {{{"", to}, {}, 0}};
    m.parts = {{0, "", "", body}};
    return m;
}

void passwords() {
    // Published values: FIPS 180-4 and the PBKDF2-HMAC-SHA-256 examples that go with RFC 6070
    auto hex = [](const std::string& s) {
        std::string out;
        char two[3];
        for (unsigned char c : s) { std::snprintf(two, sizeof(two), "%02x", c); out += two; }
        return out;
    };
    CHECK(hex(cis::sha256("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(hex(cis::sha256(std::string(1000, 'a'))) == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");
    CHECK(hex(cis::derive_password_hash("password", "salt", 1)) == "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b");
    CHECK(hex(cis::derive_password_hash("password", "salt", 4096)) == "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");

    std::string id;
    CHECK(cis::normalize_member_id(" 70000,1234 ", id) && id == "70000,1234");
    CHECK(cis::normalize_member_id("100024.3", id) && id == "100024,3");
    for (const char* bad : {"", ",", "70000", "70000,", "70008,1", "7000,1", "1000000,1", "70000,12345", "70000,1,2", "00000,1", "70000,1/.."})
        CHECK(!cis::normalize_member_id(bad, id));
}

void signing_on() {
    Host host;
    host.server.add_samples();
    CisClient client;
    CHECK(!client.connect_and_login("127.0.0.1", host.server.bound_port(), "70000,1234", "wrong"));
    CHECK(client.last_error() == "The member number or the password is wrong." && !client.connected() && client.refused());
    CHECK(!client.connect_and_login("127.0.0.1", host.server.bound_port(), "70000,7777", "demo"));
    CHECK(!client.connect_and_login("127.0.0.1", host.server.bound_port(), "70000,1234", ""));
    CHECK(!client.connect_and_login("127.0.0.1", 1, "70000,1234", "demo") && client.last_error().find("port 1") != std::string::npos);
    CHECK(!client.refused());
    host.sign_on(client, "70000,1234", "demo");
    CHECK(client.connected() && client.last_error().empty());
    CHECK(client.last_banner().find("Host Name:") != std::string::npos);
    client.disconnect();
    CHECK(!client.connected());
    std::vector<cis::mail::Summary> none;
    CHECK(!client.mail_list(none) && client.last_error() == "Not signed on.");
}

void mail() {
    Host host;
    std::string error;
    auto& store = host.server.store();
    CHECK(store.set_member("70000,1001", "Ann Bell", "first-secret", error));
    CHECK(store.set_member("70000,1002", "Ben Carr", "second-secret", error));
    CHECK(store.set_member("70000,1003", "Cleo Dunn", "third-secret", error));
    CHECK(!store.set_member("80000,1", "X", "y", error) && !store.set_member("70000,5", "X", "a\nb", error));
    CisClient ann, ben, cleo;
    host.sign_on(ann, "70000,1001", "first-secret");
    host.sign_on(ben, "70000.1002", "second-secret");
    host.sign_on(cleo, "70000,1003", "third-secret");

    std::vector<cis::mail::Summary> list;
    CHECK(ben.mail_list(list) && list.empty());
    MailItem m = letter("70000,1002", "Lunch?", "Hi Ben,\nnoon at the caf\xE9?\n\nAnn");
    m.attributes.importance = 2;
    m.attributes.receipt = true;
    m.sender = {"70000,1003", "Not Cleo"}; // The server knows better.
    m.recipients.push_back({{"C.", "70000,1003"}, {}, 1});
    m.recipients.push_back({{"", "70000,1001"}, {}, 2});
    m.recipients.push_back({{"Nobody", "70000,7777"}, {}, 0});
    m.recipients.push_back({{"", "70000,1002"}, {}, 0}); // Twice the same mailbox
    std::string picture;
    for (int i = 0; i < 300000; ++i) picture.push_back(static_cast<char>(i * 31 + (i >> 9)));
    m.parts.push_back({1, "MAP.GIF", "How to get there", picture});
    Problems problems;
    CHECK(ann.mail_send(m, problems) && problems.size() == 1 && problems[0].recipient == 3);
    CHECK(host.server.mail_count() == 3);

    CHECK(ben.mail_list(list) && list.size() == 1 && list[0].subject == "Lunch?" && list[0].sender.name == "Ann Bell");
    CHECK(list[0].sender.address == "70000,1001" && list[0].size == m.parts[0].bytes.size() + picture.size());
    MailItem got;
    CHECK(ben.mail_read(list[0].number, got));
    CHECK(got.sender.id == "70000,1001" && got.parts.size() == 2 && got.parts[0].bytes == m.parts[0].bytes);
    CHECK(got.parts[1].bytes == picture && got.parts[1].name == "MAP.GIF" && got.parts[1].description == "How to get there");
    CHECK(got.attributes.importance == 2 && got.attributes.receipt && got.sent.date.year >= 2026);
    CHECK(got.recipients.size() == 3); // Without the blind copy and the unknown one
    CHECK(got.recipients[0].party.name == "Ben Carr" && got.recipients[2].type == 1);

    // Everyone sees only the own mailbox, and numbers are not used twice.
    CHECK(cleo.mail_list(list) && list.size() == 1);
    CHECK(cleo.mail_remove(1) && !cleo.mail_remove(1) && cleo.last_error() == "This message no longer exists.");
    CHECK(!cleo.mail_read(1, got) && ben.mail_read(1, got));
    CHECK(ann.mail_send(letter("70000,1003", "Again", "x"), problems) && cleo.mail_list(list) && list[0].number == 2);

    // Refusals come as text, and the session goes on.
    CHECK(!ann.mail_send(letter("70000,7777", "?", "x"), problems) && problems.size() == 1);
    CHECK(!ann.mail_send(letter("INTERNET:a@b.c", "?", "x"), problems));
    MailItem empty = letter("70000,1002", "?", "x");
    empty.recipients.clear();
    CHECK(!ann.mail_send(empty, problems) && ann.last_error().find("1 to 50") != std::string::npos);
    empty = letter("70000,1002", "?", "x");
    empty.parts.clear();
    CHECK(!ann.mail_send(empty, problems));
    CHECK(ann.mail_send(letter("70000,1002", "", ""), problems) && ben.mail_list(list) && list.size() == 2);
    CHECK(ben.mail_read(2, got) && got.parts.size() == 1 && got.parts[0].bytes.empty());

    // More messages than one list can hold
    for (int i = 0; i < 600; ++i)
        CHECK(store.deliver("70000,1003", letter("70000,1003", "No. " + std::to_string(i), "x")) == cis::Store::Delivery::Done);
    CHECK(cleo.mail_list(list) && list.size() == 601 && list.back().subject == "No. 599");
    for (size_t i = 1; i < list.size(); ++i) CHECK(list[i - 1].number < list[i].number);
    for (int i = 600; i < 999; ++i) store.deliver("70000,1003", letter("70000,1003", "x", "x"));
    CHECK(!ann.mail_send(letter("70000,1003", "Too much", "x"), problems));
    CHECK(ann.last_error().find("70000,1003") != std::string::npos);
}

void samples() {
    Host host;
    host.server.add_samples();
    CisClient client;
    host.sign_on(client, "70000,1234", "demo");
    cis::DapMenuPage page;
    CHECK(client.dap_get_page("CIS:MAIN", page) && page.keyword == "CIS:MAIN" && page.items.size() >= 5);
    CHECK(client.dap_get_page("cis:forums", page) && page.keyword == "CIS:FORUMS");

    std::vector<cis::ForumMessage> forum;
    std::string body;
    uint32_t id = 0;
    CHECK(client.fap_list_messages(forum) && forum.size() == 2 && client.fap_read_body(forum[0].id, body) && !body.empty());
    CHECK(client.fap_post_message("WinCIM", "Loopback Test Post", "Verified over B+!", id) && id == 1003);
    CHECK(client.fap_read_body(id, body) && body == "Verified over B+!");
    CHECK(!client.fap_read_body(9999, body) && client.last_error() == "This message no longer exists.");
    for (int i = 0; i < 600; ++i) CHECK(client.fap_post_message("Many", std::string(90, 's'), "x", id));
    CHECK(client.fap_list_messages(forum) && forum.size() == 500 && forum.back().id == id && !client.fap_read_body(1001, body));

    std::vector<cis::MailMessage> letters;
    CHECK(client.emp_list_mail(letters) && letters.size() == 1 && client.emp_read_mail(letters[0].id, body) && !body.empty());

    std::vector<cis::CbChatLine> lines;
    CHECK(client.rtc_set_nickname("Vespera") && client.rtc_send_room(1, "Testing"));
    CHECK(client.rtc_listen(lines) && lines.back().handle == "Vespera" && lines.back().text == "Testing");
    for (int i = 0; i < 300; ++i) CHECK(client.rtc_send_room(2, "."));
    CHECK(client.rtc_listen(lines) && lines.size() == 200);

    std::vector<cis::StockQuote> quotes;
    std::string weather;
    std::vector<std::pair<std::string, std::string>> stories;
    CHECK(client.hmi_get_quotes({"HRB", "dec"}, quotes) && quotes.size() == 2);
    CHECK(client.hmi_get_weather("CMH", weather) && weather.find("sample") != std::string::npos);
    CHECK(client.nsp_list_stories(stories) && stories.size() == 2);
    std::vector<uint8_t> raw;
    cis::ImageRGBA picture;
    CHECK(client.dap_download_file("BANNER.RLE", raw) && cis::rle_decode(raw.data(), raw.size(), picture) && picture.width == 256);
    CHECK(client.dap_download_file("BADGE.GIF", raw) && cis::gif_decode(raw.data(), raw.size(), picture) && picture.height == 48);
}

void endings() {
    using Clock = std::chrono::steady_clock;
    CisClient client;
    {
        Host host;
        host.server.add_samples();
        host.sign_on(client, "70000,1234", "demo");
        CHECK(client.idle(300));
        // The server says good-bye. Two more visitors who say nothing must not hold it up.
        cis::net::Stream silent, half;
        CHECK(silent.connect("127.0.0.1", host.server.bound_port(), 2000));
        CHECK(half.connect("127.0.0.1", host.server.bound_port(), 2000) && half.send({'C', 'I'}, 100));
        const auto from = Clock::now();
        std::thread listener([&] { while (client.idle(1000)) {} });
        host.server.stop();
        listener.join();
        CHECK(Clock::now() - from < std::chrono::seconds(6));
        const auto notices = client.take_notices();
        CHECK(notices.size() == 1 && notices[0] == "The service is closing down.");
        CHECK(!client.connected());
        // The same server can begin again.
        CHECK(host.start());
        host.server.set_idle_time(std::chrono::milliseconds(500));
        host.sign_on(client, "70000,1234", "demo");
        cis::DapMenuPage page;
        CHECK(!client.idle(5000) && client.take_notices().at(0).find("nothing happened") != std::string::npos);
        CHECK(!client.dap_get_page("CIS:MAIN", page));
    }

    // Cancelling from another thread ends a sign-on at a host that never answers.
    cis::net::Listener mute;
    CHECK(mute.open("127.0.0.1", 0));
    CisClient waiting;
    const auto from = Clock::now();
    std::thread other([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        waiting.cancel();
    });
    CHECK(!waiting.connect_and_login("127.0.0.1", mute.port(), "70000,1234", "demo") && waiting.last_error() == "Cancelled.");
    other.join();
    CHECK(Clock::now() - from < std::chrono::seconds(3));

    // Nobody can fill the memory with an endless line, and nobody gets in without a password.
    Host host;
    cis::net::Stream rude;
    std::vector<uint8_t> said;
    CHECK(rude.connect("127.0.0.1", host.server.bound_port(), 2000));
    rude.send(std::vector<uint8_t>(5000, 'A'), 1000);
    while (rude.receive(said, 2000) && said.size() < 5000) {}
    CHECK(!rude.is_open() && said.size() < 200);
}

void lasting_store() {
    const fs::path directory = fs::temp_directory_path() / "cis-test-store";
    fs::remove_all(directory);
    std::string error;
    Problems problems;
    {
        Host host(directory.string());
        auto& store = host.server.store();
        CHECK(store.set_member("70000,1001", "Ann\tBell", "secret", error)); // The tab is dropped.
        CHECK(store.set_member("70000,1002", "Ben", "secret", error));
        CisClient ann;
        host.sign_on(ann, "70000,1001", "secret");
        for (int i = 1; i <= 3; ++i) {
            MailItem m = letter("70000,1002", "No. " + std::to_string(i) + "\\\t", "Line one\nPart\t0\t1\n\n" + std::to_string(i));
            m.parts.push_back({1, "A\\B.BIN", "", std::string("\0\n\r\xFF", 4)});
            CHECK(ann.mail_send(m, problems));
        }
        CHECK(store.remove("70000,1002", 3));
    }
    CHECK((fs::status(directory).permissions() & fs::perms::others_all) == fs::perms::none);
    { std::ofstream(directory / "mail" / "70000_1002" / "00009.txt") << "garbage"; }
    {
        Host host(directory.string());
        auto& store = host.server.store();
        CHECK(store.unreadable().size() == 1 && store.members().size() == 2 && store.members()[0].name == "AnnBell");
        CisClient ben;
        host.sign_on(ben, "70000,1002", "secret");
        std::vector<cis::mail::Summary> list;
        MailItem m;
        CHECK(ben.mail_list(list) && list.size() == 2 && ben.mail_read(2, m) && m.subject == "No. 2\\");
        CHECK(m.parts.size() == 2 && m.parts[0].bytes == "Line one\nPart\t0\t1\n\n2" && m.parts[1].bytes == std::string("\0\n\r\xFF", 4));
        CHECK(m.parts[1].name == "A\\B.BIN");
        // Number 3 was used before, even though that message is gone.
        CHECK(ben.mail_send(letter("70000,1002", "To myself", "x"), problems) && ben.mail_list(list) && list.back().number == 4);
        CHECK(store.set_member("70000,1002", "Ben", "changed", error));
        CHECK(store.remove_member("70000,1001", error) && !store.remove_member("70000,1001", error));
    }
    cis::Store store;
    cis::Member member;
    CHECK(store.open(directory.string(), error) && store.members().size() == 1);
    CHECK(!store.sign_on("70000,1002", "secret", member) && store.sign_on("70000,1002", "changed", member));
    { std::ofstream(directory / "members.txt") << "something else"; }
    CHECK(!store.open(directory.string(), error) && !error.empty());
    fs::remove_all(directory);
}

} // namespace

int main() {
    passwords();
    signing_on();
    mail();
    samples();
    endings();
    lasting_store();
    std::puts("Signing on, mail, samples, endings and the store on disk: all correct.");
}
