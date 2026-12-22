// The server and the client over a real connection on this computer
#include "check.h"
#include "cis_session.h"
#include "../src/net/hmi_channel.h"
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
    void sign_on(CisClient& client, const std::string& id, const std::string& password,
                 const cis::Introduction& me = cis::Introduction::toolbox()) {
        if (client.connect_and_login("127.0.0.1", server.bound_port(), id, password, me)) return;
        std::fprintf(stderr, "%s\n", client.last_error().c_str());
        CHECK(false);
    }
    cis::CisServer server;
};

MailItem letter(const std::string& to, const std::string& subject, const std::string& body) {
    MailItem m;
    m.subject = subject;
    m.recipients = {{{"", to}, {}, 0}};
    m.parts = {{cis::mail::kReformattable, "", "", cis::mail::write_text(cis::mail::kReformattable, body)}};
    return m;
}
std::string body(const MailItem& m) { return cis::mail::read_text(m.parts.at(0).type, m.parts.at(0).bytes); }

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
    // The welcome tells about mail and the visit before.
    const auto first = client.welcome();
    CHECK(first.flags == cis::Welcome::kMail && first.mail == 1 && first.service == "CIS" && first.when.date.year >= 2026);
    std::this_thread::sleep_for(std::chrono::milliseconds(2100)); // A DOS time counts in steps of two seconds.
    host.sign_on(client, "70000,1234", "demo", cis::Introduction::wincim_201());
    CHECK(!cis::earlier(first.when, client.welcome().when) && cis::earlier(client.welcome().when, cis::host_time()));
    client.disconnect();
    CHECK(!client.connected());
    std::vector<cis::mail::Summary> none;
    CHECK(!client.mail_list(none) && client.last_error() == "Not signed on.");
}

void mail(const cis::Introduction& me) {
    Host host;
    std::string error;
    auto& store = host.server.store();
    CHECK(store.set_member("70000,1001", "Ann Bell", "first-secret", error));
    CHECK(store.set_member("70000,1002", "Ben Carr", "second-secret", error));
    CHECK(store.set_member("70000,1003", "Cleo Dunn", "third-secret", error));
    CHECK(!store.set_member("80000,1", "X", "y", error) && !store.set_member("70000,5", "X", "a\nb", error));
    CisClient ann, ben, cleo;
    host.sign_on(ann, "70000,1001", "first-secret", me);
    host.sign_on(ben, "70000.1002", "second-secret", me);
    host.sign_on(cleo, "70000,1003", "third-secret");

    std::vector<cis::mail::Summary> list;
    CHECK(ben.mail_list(list) && list.empty());
    MailItem m = letter("70000,1002", "Lunch?", "Hi Ben,\nnoon at the caf\xE9?\n\nann@home");
    m.attributes.importance = 2;
    m.attributes.receipt = true;
    m.sender = {"70000,1003", "Not Cleo"}; // The server knows better.
    m.recipients.push_back({{"C.", "70000,1003"}, {}, 1});
    m.recipients.push_back({{"", "70000,1001"}, {}, 2});
    m.recipients.push_back({{"", "70000,1002"}, {}, 0}); // Twice the same mailbox
    std::string picture;
    for (int i = 0; i < 300000; ++i) picture.push_back(static_cast<char>(i * 31 + (i >> 9)));
    m.parts.push_back({cis::mail::kGif, "MAP.GIF", "How to get there", picture});
    Problems problems;
    // One bad recipient holds up the whole message, and is named by its place in the list.
    MailItem wrong = m;
    wrong.recipients.push_back({{"Nobody", "70000,7777"}, {}, 0});
    CHECK(!ann.mail_send(wrong, problems) && problems.size() == 1 && problems[0].recipient == 5);
    CHECK(host.server.mail_count() == 0 && ann.connected());
    CHECK(ann.mail_send(m, problems) && problems.empty() && host.server.mail_count() == 3);

    CHECK(ben.mail_list(list) && list.size() == 1 && list[0].subject == "Lunch?" && list[0].sender == "Ann Bell");
    CHECK(list[0].size == m.parts[0].bytes.size() + picture.size() && list[0].attributes.importance == 2);
    MailItem got;
    CHECK(ben.mail_read(list[0], got));
    CHECK(got.sender.id == "70000,1001" && got.sender.name == "Ann Bell" && got.subject == "Lunch?" && got.parts.size() == 2);
    CHECK(got.parts[0].bytes == m.parts[0].bytes && body(got) == "Hi Ben,\nnoon at the caf\xE9?\n\nann@home");
    CHECK(got.parts[1].bytes == picture && got.parts[1].file_name == "MAP.GIF" && got.parts[1].description == "How to get there");
    CHECK(got.attributes.importance == 2 && got.attributes.receipt && got.sent.date.year >= 2026 && !got.has_expiry);
    CHECK(got.recipients.size() == 3); // Without the blind copy
    CHECK(got.recipients[0].party.name == "Ben Carr" && got.recipients[2].type == 1);

    // An answer names the message that it belongs to.
    CHECK(!got.id.empty() && got.in_reply_to.empty());
    MailItem reply = letter("70000,1001", "Re: Lunch?", "Yes!");
    reply.in_reply_to = got.id;
    MailItem answer;
    CHECK(ben.mail_send(reply, problems) && ann.mail_read(2, answer) && answer.in_reply_to == got.id && answer.id != got.id);
    CHECK(answer.subject == "Re: Lunch?" && answer.sender.name == "Ben Carr");

    // Everyone sees only the own mailbox, and numbers are not used twice.
    CHECK(cleo.mail_list(list) && list.size() == 1);
    CHECK(cleo.mail_remove({1}) && !cleo.mail_remove({1}) && cleo.last_error() == "This message no longer exists.");
    CHECK(!cleo.mail_remove({1, 2, 3}) && cleo.last_error() == "3 messages could not be deleted.");
    CHECK(!cleo.mail_read(1, got) && !cleo.mail_read(0, got) && ben.mail_read(1, got));
    CHECK(ann.mail_send(letter("70000,1003", "Again", "x"), problems) && cleo.mail_list(list) && list[0].number == 2);
    CHECK(cleo.mail_remove({2}));

    // Refusals come as text, and the session goes on.
    CHECK(!ann.mail_send(letter("70000,7777", "?", "x"), problems) && problems.size() == 1);
    CHECK(!ann.mail_send(letter("INTERNET:a@b.c", "?", "x"), problems));
    MailItem empty = letter("70000,1002", "?", "x");
    empty.recipients.clear();
    CHECK(!ann.mail_send(empty, problems) && ann.last_error().find("1 to 200") != std::string::npos);
    empty = letter("70000,1002", "?", "x");
    empty.parts.clear();
    CHECK(!ann.mail_send(empty, problems));
    CHECK(ann.mail_send(letter("70000,1002", "", ""), problems) && ben.mail_list(list) && list.size() == 2);
    CHECK(ben.mail_read(2, got) && got.parts.size() == 1 && got.parts[0].bytes.empty());

    // More recipients than one message to the host or one answer from it can hold
    MailItem many = letter("70000,1002", "To all", "x");
    for (int i = 0; i < 99; ++i)
        many.recipients.push_back({{"No. " + std::to_string(i), "70000,1003"}, {}, static_cast<uint8_t>(i % 3 ? 0 : 1)});
    CHECK(ann.mail_send(many, problems) && ben.mail_read(3, got) && got.recipients.size() == 100);
    CHECK(got.recipients.back().type == 1 && got.recipients.back().party.name == "No. 96" && got.recipients[66].party.name == "No. 98");
    many.recipients[70].party.address = "70000,7777";
    CHECK(!ann.mail_send(many, problems) && problems.size() == 1 && problems[0].recipient == 71);
    while (many.recipients.size() <= 200) many.recipients.push_back(many.recipients[0]);
    CHECK(!ann.mail_send(many, problems) && ann.connected());

    // More messages than one answer can hold
    for (int i = 0; i < 600; ++i)
        CHECK(store.deliver("70000,1003", letter("70000,1003", "No. " + std::to_string(i), "x")) == cis::Store::Delivery::Done);
    CHECK(cleo.mail_list(list) && list.size() == 601 && list[0].subject == "To all" && list.back().subject == "No. 599");
    for (size_t i = 1; i < list.size(); ++i) CHECK(list[i - 1].number < list[i].number);
    std::vector<uint16_t> numbers;
    for (size_t i = 1; i < 301; ++i) numbers.push_back(list[i].number);
    CHECK(cleo.mail_remove(numbers) && cleo.mail_list(list) && list.size() == 301);
    for (int i = 301; i < 1000; ++i) store.deliver("70000,1003", letter("70000,1003", "x", "x"));
    CHECK(!ann.mail_send(letter("70000,1003", "Too much", "x"), problems) && problems.size() == 1 && problems[0].recipient == 1);
}

void searching_and_dates() {
    using cis::mail::SearchTerm;
    Host host;
    std::string error;
    auto& store = host.server.store();
    CHECK(store.set_member("70000,1001", "Ann Bell", "secret", error) && store.set_member("70000,1002", "Ben Carr", "secret", error));
    const auto put = [&](const char* subject, const cis::Member& from, cis::DosDate day, uint8_t importance) {
        MailItem m = letter("70000,1001", subject, "x");
        m.sender = from;
        m.sent.date = day;
        m.attributes.importance = importance;
        CHECK(store.deliver("70000,1001", m) == cis::Store::Delivery::Done);
    };
    put("Lunch on Friday", {"70000,1002", "Ben Carr"}, {1995, 3, 1}, 1);
    put("Budget", {"70000,1002", "Ben Carr"}, {1995, 3, 31}, 2);
    put("Friday's lunch", {"70000,1003", "Cleo Dunn"}, {2026, 1, 5}, 0);
    CisClient ann;
    host.sign_on(ann, "70000,1001", "secret");
    std::vector<cis::mail::Summary> list;
    const auto found = [&](const std::vector<SearchTerm>& terms) {
        CHECK(ann.mail_list(list, terms));
        std::string numbers;
        for (const auto& m : list) numbers += std::to_string(m.number);
        return numbers;
    };
    CHECK(found({}) == "123" && found({{SearchTerm::kSubject, "LUNCH"}}) == "13");
    CHECK(found({{SearchTerm::kSender, "carr"}}) == "12" && found({{SearchTerm::kSender, "70000,1003"}}) == "3");
    CHECK(found({{SearchTerm::kSubject, "lunch"}, {SearchTerm::kSender, "Ben"}}) == "1");
    CHECK(found({{SearchTerm::kImportance, "2"}}) == "2" && found({{SearchTerm::kSensitivity, "0"}}) == "123");
    CHECK(found({{SearchTerm::kDates, "950301:950330"}}) == "1" && found({{SearchTerm::kDates, "950302:"}}) == "23");
    CHECK(found({{SearchTerm::kDates, ":950331"}}) == "12" && found({{SearchTerm::kDates, "990101:301231"}}) == "3");

    // Before its release and after its expiration a message is not there.
    Problems problems;
    MailItem m = letter("70000,1001", "Later", "x");
    m.has_release = true;
    m.release = {{2107, 12, 31}, 0, 0, 0};
    CHECK(ann.mail_send(m, problems) && found({}) == "123" && !ann.mail_read(4, m) && !ann.mail_remove({4}));
    m = letter("70000,1001", "Soon gone", "x");
    m.has_expiry = true;
    m.expiry = {{2107, 12, 31}, 0, 0, 0};
    CHECK(ann.mail_send(m, problems) && found({}) == "1235" && ann.mail_read(5, m) && m.has_expiry && m.expiry.date.year == 2107);
    m.expiry = {{2026, 1, 1}, 0, 0, 0};
    CHECK(store.deliver("70000,1001", m) == cis::Store::Delivery::Done && found({}) == "1235");
}

void changing_ones_mind() {
    Host host;
    std::string error;
    auto& store = host.server.store();
    CHECK(store.set_member("70000,1001", "Ann Bell", "secret", error) && store.set_member("70000,1002", "Ben Carr", "secret", error));
    MailItem big = letter("70000,1001", "Big", "x");
    big.sender = {"70000,1002", "Ben Carr"};
    big.parts.push_back({cis::mail::kBinary, "BIG.BIN", "", std::string(3 << 20, '\x02')});
    CHECK(store.deliver("70000,1001", big) == cis::Store::Delivery::Done);
    CisClient ann;
    host.sign_on(ann, "70000,1001", "secret", cis::Introduction::wincim_201());
    std::vector<cis::mail::Summary> list;
    Problems problems;
    MailItem got;
    big.recipients[0].party.address = "70000,1002";
    for (int wait : {0, 1, 5, 25, 60}) {
        for (bool reading : {true, false}) {
            std::thread other([&] {
                std::this_thread::sleep_for(std::chrono::milliseconds(wait));
                ann.interrupt();
            });
            CHECK(!(reading ? ann.mail_read(1, got) : ann.mail_send(big, problems)) && ann.last_error() == "Cancelled.");
            other.join();
            // The connection is as good as new, nothing arrived, and nothing old comes in between.
            CHECK(ann.connected() && ann.mail_list(list) && list.size() == 1 && host.server.mail_count() == 1);
        }
    }
    ann.interrupt();
    ann.interrupt(false);
    CHECK(ann.mail_read(1, got) && got.parts[1].bytes.size() == 3 << 20);
    cis::DapMenuPage page;
    CHECK(ann.dap_get_page("CIS:MAIN", page) && ann.mail_list(list)); // Out of the mail service and in again
}

// The host against messages that are written out here, in the order in which WinCIM 2.0.1 sends
// them. Its strings end with a zero in this test, so that they can be read.
void like_wincim() {
    using Bytes = std::vector<uint8_t>;
    Host host;
    std::string error;
    auto& store = host.server.store();
    CHECK(store.set_member("70000,1001", "Ann", "secret", error) && store.set_member("70000,1002", "Ben", "secret", error));
    MailItem m = letter("70000,1001", "Hi", "One\nTwo");
    m.recipients[0].party.name = "Ann";
    m.sender = {"70000,1002", "Ben"};
    m.id = "ID";
    m.sent = {{1995, 12, 24}, 14, 32, 18};
    CHECK(store.deliver("70000,1001", m) == cis::Store::Delivery::Done);
    m.parts.push_back({cis::mail::kBinary, "BIG.BIN", "", std::string(200000, '\x02')});
    CHECK(store.deliver("70000,1001", m) == cis::Store::Delivery::Done);

    cis::net::Stream line;
    CHECK(line.connect("127.0.0.1", host.server.bound_port(), 2000));
    auto me = cis::Introduction::wincim_201();
    cis::TerminalStart start(me.identification, me.protocols, 1);
    const std::pair<const char*, const char*> script[] = {
        {"Host Name:", "CISAGREE\r"}, {"User ID:", "70000,1001;HMI*PC3/INT:60\r"}, {"Password:", "wrong\r"},
        {"? LOG", ""}, {"INE", "\x03"}, {"User ID", "70000,1001;HMI*PC3/INT:60\r"}, {"Password:", "secret\r"}, {"", ""}};
    size_t step = 0, seen = 0;
    Bytes in;
    const auto send = [&](const std::string& s) { CHECK(line.send(Bytes(s.begin(), s.end()), 1000)); };
    while (!start.started()) {
        Bytes more;
        CHECK(line.receive(more, 5000) && !more.empty());
        in.insert(in.end(), more.begin(), more.end());
        while (!in.empty() && !start.started()) {
            send(start.receive(in.front()));
            in.erase(in.begin());
            const size_t at = start.text().find(script[step].first, seen);
            if (!*script[step].first || at == std::string::npos) continue;
            seen = at + std::string(script[step].first).size();
            send(script[step++].second);
        }
    }
    CHECK(step == 7);
    cis::HmiChannel channel(line, cis::BPlusLink::Side::Terminal, me.packets);
    CHECK(channel.open(in, 5000));
    const auto say = [&](const Bytes& message) { CHECK(channel.send(message, 5000)); };
    const auto hear = [&](int milliseconds = 5000) {
        Bytes message;
        return channel.receive(message, milliseconds) == cis::HmiChannel::Result::Message ? message : Bytes();
    };
    const auto text = [](Bytes head, const std::string& s, Bytes tail = {}) {
        head.insert(head.end(), s.begin(), s.end());
        head.insert(head.end(), tail.begin(), tail.end());
        return head;
    };

    say({1, 0x20, 0x14, 1});
    Bytes got = hear();
    CHECK(got.size() == 15 && got[1] == 0x21 && got[2] == 1 && got[14] == 2); // Two messages are waiting.
    say(text({1, 0x24}, "CIS:MAILHMI", {0}));
    CHECK(hear() == (Bytes{1, 9, 2}));
    say({2, 0x0A, 4});
    say({2, 0x20, 0, 0, 0, 0});
    got = hear();
    CHECK(got.size() == 27 && got[1] == 0x2A && got[24] == 2 && got[25] == (0x80 | 200 % 128) && got[26] == 200 / 128);

    say({2, 0x21, 10, 0, 0, 0x1C, 1, 5, 0});
    const Bytes first = text(text({2, 0x22, 0x1C, 2, 1, 0}, "Hi"), "", {0, 'B', 'e', 'n', 0, 9, 0, 0, 0, 1, 0, 0, 0, 0, 0});
    got = hear();
    CHECK(Bytes(got.begin(), got.begin() + static_cast<long>(first.size())) == first);
    say({2, 0x21, 10, 2, 0, 0x1C, 1, 5, 0});
    CHECK(hear() == (Bytes{2, 0x22, 0x1C, 0})); // An empty answer ends the list.

    say({2, 0x23, 1, 0, 0xF7, 3});
    CHECK(hear() == text(text(text({2, 0x24, 0xF7, 3, 'I', 'D', 0, 0x09, 0x74, 0x98, 0x1F}, "70000,1002", {0, 1, 0, 0, 0, 1}), "Ann",
                              {0}), "70000,1001", {0, 0, 0, 0, 0, 0, 0, 1, 1, 9, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0}));
    say({2, 0x31, 1, 0, 1, 1, 0, 0, 0xE8, 3});
    CHECK(hear() == text({2, 4, 0x31}, "One@b\nTwo", {0}) && hear() == (Bytes{2, 4, 0x31}));
    say({2, 0x27, 1, 0, 1, 7, 0, 0, 2, 0}); // Two characters from the seventh on
    CHECK(hear() == (Bytes{2, 4, 0x27, 'T', 'w', 0}));
    say({2, 0x27, 1, 0, 1, 10, 0, 0, 0xE8, 3});
    CHECK(hear() == (Bytes{2, 4, 0x27, 0})); // Nothing is left.

    // Cancel in the middle of an attachment: everything before the answer to RESYNC is old.
    say({2, 0x31, 2, 0, 2, 1, 0, 0, 0xE8, 3});
    for (int i = 0; i < 5; ++i) CHECK(hear() == text({2, 4, 0x31}, std::string(1000, '\x02')));
    say({2, 5, 0x31});
    say({2, 0x0F});
    int old = 0;
    while ((got = hear()) != (Bytes{2, 1, 0x0F})) {
        CHECK(got.size() == 1003);
        ++old;
    }
    CHECK(old < 100 && hear(300).empty());

    // A message to two members, the way WinCIM sends it
    const Bytes to_ben = text({0}, "70000,1002", {0, 1, 0, 0}), to_ann = text({0}, "70000,1001", {0, 1, 0, 1});
    Bytes announce = text(text({2, 0x28, 8, 0}, "Re: Hi"), "", {0, 'A', 'n', 'n', 0, 2});
    for (const auto& r : {to_ben, to_ann}) announce.insert(announce.end(), r.begin(), r.end());
    announce = text(announce, "", {1, 5, 0, 0, 0, 5, 0, 0, 0, 0});
    say(announce);
    CHECK(hear() == (Bytes{2, 0x2D, 0, 0, 0, 0, 0}));
    say({2, 0x29, 1, 0, 0});
    CHECK(hear() == (Bytes{2, 1, 0x29}));
    say(text({2, 4, 0x29}, "Yes", {0}));
    say(text({2, 4, 0x29}, "!!", {0}));
    say({2, 4, 0x29});
    say({2, 0x11}); // Not WinCIM: a question to know that the host has seen all of that
    CHECK(hear() == (Bytes{2, 1, 0x11}));
    CHECK(store.list("70000,1002").size() == 1 && store.list("70000,1002")[0]->parts[0].bytes == "Yes!!");
    CHECK(store.list("70000,1001").size() == 3);

    // The mailbox was not full when the message was announced. WinCIM does not ask, so it is told.
    say(announce);
    CHECK(hear() == (Bytes{2, 0x2D, 0, 0, 0, 0, 0}));
    while (store.deliver("70000,1002", letter("70000,1002", "x", "x")) == cis::Store::Delivery::Done) {}
    say({2, 0x29, 1, 0, 0});
    CHECK(hear() == (Bytes{2, 1, 0x29}));
    say(text({2, 4, 0x29}, "Yes!!", {0}));
    say({2, 4, 0x29});
    CHECK(hear() == text({2, 0x1C, 0}, "Your message \"Re: Hi\" could not be delivered to 70000,1002.", {0}));

    say({2, 0x2B, 1, 4, 1, 0});
    CHECK(hear() == (Bytes{2, 0x2C, 0}));
    say({2, 0x2B, 2, 4, 1, 0, 2, 2, 0, 0, 0, 0x98, 0x1F}); // The first one again, and keep the second one
    CHECK(hear() == (Bytes{2, 0x2C, 1, 1, 0, 1}));
    say({1, 0x0B});
    CHECK(hear() == (Bytes{1, 1, 0x0B}));
    say({1, 3});
    Bytes nothing;
    CHECK(channel.receive(nothing, 5000) == cis::HmiChannel::Result::Closed);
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
    CHECK(client.emp_list_mail(letters) && letters.size() == 1 && client.emp_read_mail(letters[0]) && !letters[0].body.empty());
    CHECK(letters[0].from == "70000,1001 (Vespera)" && letters[0].to == "70000,1234" && letters[0].timestamp.hour == 21);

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
            m.parts.push_back({cis::mail::kBinary, "A\\B.BIN", "", std::string("\0\n\r\xFF", 4)});
            m.in_reply_to = "an\tid";
            m.has_expiry = true;
            m.expiry = {{2107, 12, 31}, 23, 59, 58};
            CHECK(ann.mail_send(m, problems));
        }
        CHECK(store.remove("70000,1002", 3));
    }
#ifndef _WIN32 // There the rights of the folder around it count.
    CHECK((fs::status(directory).permissions() & fs::perms::others_all) == fs::perms::none);
#endif
    { std::ofstream(directory / "mail" / "70000_1002" / "00009.txt") << "garbage"; }
    std::this_thread::sleep_for(std::chrono::milliseconds(2100));
    cis::DosTimestamp before = cis::host_time();
    before.second = static_cast<uint8_t>(before.second & ~1); // as it travels
    {
        Host host(directory.string());
        auto& store = host.server.store();
        CHECK(store.unreadable().size() == 1 && store.members().size() == 2 && store.members()[0].name == "AnnBell");
        CisClient ben;
        host.sign_on(ben, "70000,1002", "secret");
        std::vector<cis::mail::Summary> list;
        MailItem m;
        CHECK(ben.mail_list(list) && list.size() == 2 && ben.mail_read(2, m) && m.subject == "No. 2\\");
        CHECK(m.parts.size() == 2 && body(m) == "Line one\nPart\t0\t1\n\n2" && m.parts[1].bytes == std::string("\0\n\r\xFF", 4));
        CHECK(m.parts[1].file_name == "A\\B.BIN" && !m.id.empty() && m.in_reply_to == "anid" && m.expiry.second == 58);
        // This is Ben's first visit; Ann's is remembered.
        CHECK(!cis::earlier(ben.welcome().when, before) && cis::earlier(store.visit("70000,1001"), before));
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
    mail(cis::Introduction::toolbox());
    mail(cis::Introduction::wincim_201());
    searching_and_dates();
    changing_ones_mind();
    like_wincim();
    samples();
    endings();
    lasting_store();
    std::puts("Signing on, mail, WinCIM's own messages, samples, endings and the store on disk: all correct.");
}
