#pragma once
#include "cis_eras.h"
#include "cis_protocols.h"
#include "cis_start.h"
#include "cis_store.h"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace cis {

namespace net { class Listener; class Stream; }
class HmiChannel;

struct ForumMessage {
    uint32_t id = 0;
    std::string section;
    std::string author;
    std::string user_id;
    std::string subject;
    std::string body;
    DosTimestamp timestamp;
};

// A letter as the feature demonstration shows it; see MailItem for all of it.
struct MailMessage {
    uint32_t id = 0;
    std::string from;
    std::string to;
    std::string subject;
    std::string body;
    DosTimestamp timestamp;
};

struct CbChatLine {
    uint8_t channel = 1;
    std::string handle;
    std::string text;
};

struct StockQuote {
    std::string ticker;
    std::string company;
    std::string price;
    std::string change;
};

struct DapMenuPage {
    std::string keyword;
    std::string title;
    std::vector<std::pair<std::string, std::string>> items; // (label, target_go)
};

// ============================================================================
// A host for the terminals of this project
// ============================================================================
// Sign-on, packets and mail follow the original's layouts. Menus, forums, CB, news, quotes and
// weather hold a few samples, live in memory, and use layouts of this project's own.
class CisServer {
public:
    CisServer();
    ~CisServer();

    // Members and mail. Set it up before start().
    Store& store() { return store_; }
    // Two members with a letter each and the password "demo", for trying things out
    void add_samples();
    // Whoever does nothing for that long is signed off.
    void set_idle_time(std::chrono::milliseconds time) { idle_ms_ = time.count(); }

    // An empty host or "*" listens on all addresses. Port zero lets the system choose one.
    bool start(const std::string& bind_host, uint16_t port);
    // Says good-bye to everyone and waits until all connections are closed.
    void stop();
    uint16_t bound_port() const { return bound_port_; }
    bool running() const { return running_.load(); }

    size_t forum_message_count() const;
    size_t mail_count() const; // in all mailboxes
    size_t cb_line_count() const;

private:
    struct Visit; // one connection
    struct Connection {
        std::thread thread;
        std::atomic<bool> done{false};
    };
    static constexpr size_t kMaxConnections = 64;

    void seed_default_content();
    void accept_loop();
    void serve(net::Stream& line);
    std::vector<uint8_t> answer(Visit& visit, const std::vector<uint8_t>& request);
    std::vector<uint8_t> answer_mail(Visit& visit, const std::vector<uint8_t>& request);
    std::vector<uint8_t> deliver(Visit& visit);
    std::vector<uint8_t> answer_samples(Visit& visit, const std::vector<uint8_t>& request);

    std::unique_ptr<net::Listener> listener_;
    uint16_t bound_port_ = 0;
    std::atomic<int64_t> idle_ms_{30 * 60000};
    std::atomic<bool> running_{false}, stopping_{false};
    std::thread accept_thread_;
    std::list<Connection> connections_; // only the accepting thread touches it while running

    Store store_;
    mutable std::mutex state_mu_; // guards what follows
    std::vector<DapMenuPage> pages_;
    std::vector<ForumMessage> forum_msgs_;
    std::vector<CbChatLine> cb_lines_;
    std::vector<StockQuote> quotes_;
    std::vector<std::pair<std::string, std::string>> news_stories_;
    uint32_t next_forum_id_ = 1001;
    std::atomic<uint32_t> next_mail_id_{0};
};

// ============================================================================
// The terminal's side
// ============================================================================
// One thread uses it at a time; only cancel() and interrupt() may come from another one.
class CisClient {
public:
    CisClient();
    ~CisClient();

    // Host name, member number, password, then packets. On failure last_error() says why.
    bool connect_and_login(const std::string& host, uint16_t port,
                           const std::string& user_id, const std::string& password,
                           const Introduction& me = Introduction::toolbox());
    void disconnect();
    bool connected() const { return channel_ != nullptr; }
    // Ends whatever is running, soon. The client cannot be used again afterwards.
    void cancel() { cancelled_.store(true); }
    // The running request, or the next one, gives up with "Cancelled.", and the connection stays
    // usable. False takes that back.
    void interrupt(bool now = true) { interrupted_.store(now); }
    const std::string& last_error() const { return error_; }
    // The last attempt failed because the host did not accept the number and the password.
    bool refused() const { return refused_; }
    void set_connect_time(int milliseconds) { connect_time_ = milliseconds; }
    // Listen for that time while nothing else is going on. False when the connection has ended.
    bool idle(int milliseconds);
    // Announcements of the host since the last call
    std::vector<std::string> take_notices();
    // What the host said right after the sign-on
    const Welcome& welcome() const { return welcome_; }

    // Mail (protocol 2). The first of these requests enters the mail service, and a request to
    // another service leaves it, as WinCIM does.
    // Lists the messages for which all of the terms hold. `more` are mail::Summary::Fields beyond
    // those that WinCIM asks for.
    bool mail_list(std::vector<mail::Summary>& out, const std::vector<mail::SearchTerm>& terms = {}, uint8_t more = 0);
    // A message with everything in it. Texts are as mail::write_text() makes them. Subject and
    // name of the sender stand only in the list, so the second one looks there first.
    bool mail_read(const mail::Summary& listed, MailItem& out);
    bool mail_read(uint16_t number, MailItem& out);
    // Fails when a recipient cannot get mail. Then `problems` names those, and nothing was sent.
    bool mail_send(const MailItem& item, std::vector<mail::SendReply::Problem>& problems);
    bool mail_remove(const std::vector<uint16_t>& numbers);

    // The same with less detail, for the feature demonstration
    bool emp_list_mail(std::vector<MailMessage>& out);
    bool emp_read_mail(MailMessage& message); // one from the list; adds addresses and text

    // Samples of the other services, in this project's own layouts
    bool dap_get_page(const std::string& keyword, DapMenuPage& out);
    bool fap_list_messages(std::vector<ForumMessage>& out);
    bool fap_read_body(uint32_t msg_id, std::string& out_body);
    bool fap_post_message(const std::string& section, const std::string& subject, const std::string& body, uint32_t& out_id);
    bool rtc_set_nickname(const std::string& handle);
    bool rtc_send_room(uint8_t channel, const std::string& text);
    bool rtc_listen(std::vector<CbChatLine>& out);
    bool hmi_get_quotes(const std::vector<std::string>& tickers, std::vector<StockQuote>& out);
    bool hmi_get_weather(const std::string& city_code, std::string& out_report);
    bool nsp_list_stories(std::vector<std::pair<std::string, std::string>>& out);
    bool dap_download_file(const std::string& name, std::vector<uint8_t>& out_data);

    const std::string& last_banner() const { return banner_; }
    const std::string& negotiated_esc_id() const { return me_.identification; }
    uint32_t packets_sent() const { return tx_count_; }
    uint32_t packets_received() const { return rx_count_; }

private:
    using Bytes = std::vector<uint8_t>;
    bool fail(const std::string& reason);
    bool sign_on(const std::string& user_id, const std::string& password);
    bool send(const Bytes& message);
    // Sends and waits for the message with that PTI; SUCCESS when it is left out. Leaves or enters
    // the mail service first when the message belongs elsewhere.
    bool request(const Bytes& message, Bytes& reply, uint8_t expected = pti::SUCCESS);
    bool exchange(const Bytes& message, Bytes& reply, uint8_t expected);
    bool wait_for(uint8_t request_pti, uint8_t expected, Bytes& reply);
    bool enter_mail();
    bool lost(); // The connection is gone. Always false
    // After interrupt(): makes both sides forget the request.
    bool give_up(uint8_t request_pti);
    // Deals with what the host may send at any time. False when it is something else.
    bool take_common(const Bytes& message);

    std::unique_ptr<net::Stream> line_;
    std::unique_ptr<HmiChannel> channel_;
    std::atomic<bool> cancelled_{false}, interrupted_{false};
    Introduction me_;
    HmiText text_ = HmiText::ZeroEnded;
    uint8_t protocol_ = 1; // the one that the host serves now
    Welcome welcome_;
    int connect_time_ = 20000; // as in CCTC230.DLL, seg41:05E1
    bool refused_ = false;
    std::string banner_;
    std::string error_;
    std::vector<std::string> notices_;
    uint32_t tx_count_ = 0;
    uint32_t rx_count_ = 0;
};

} // namespace cis
