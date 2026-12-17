#pragma once
#include "cis_protocols.h"
#include "cis_eras.h"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace cis {

struct ForumMessage {
    uint32_t id = 0;
    std::string section;
    std::string author;
    std::string user_id;
    std::string subject;
    std::string body;
    DosTimestamp timestamp;
};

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
// Open-Source CompuServe Revival TCP Server (Gateway + ESC-I + B+ + Multi-CAP)
// ============================================================================
class CisServer {
public:
    CisServer();
    ~CisServer();

    bool start(const std::string& bind_host, uint16_t port);
    void stop();
    uint16_t bound_port() const { return bound_port_; }
    bool running() const { return running_.load(); }

    // Inspect server state (useful for tests & monitoring)
    size_t forum_message_count() const;
    size_t mail_count() const;
    size_t cb_line_count() const;

private:
    void seed_default_content();
    void accept_loop();
    void handle_client(intptr_t sock);
    std::vector<uint8_t> dispatch_hmi(const std::vector<uint8_t>& req, std::string& active_user, std::string& cb_handle);

    intptr_t listen_sock_ = -1;
    uint16_t bound_port_ = 0;
    std::atomic<bool> running_{false};
    std::thread accept_thread_;

    mutable std::mutex state_mu_;
    std::vector<DapMenuPage> pages_;
    std::vector<ForumMessage> forum_msgs_;
    std::vector<MailMessage> mail_msgs_;
    std::vector<CbChatLine> cb_lines_;
    std::vector<StockQuote> quotes_;
    std::vector<std::pair<std::string, std::string>> news_stories_;
};

// ============================================================================
// Portable CompuServe TCP Client (Gateway Logon + ESC-I + B+ + Multi-CAP HMI)
// ============================================================================
class CisClient {
public:
    CisClient();
    ~CisClient();

    bool connect_and_login(const std::string& host, uint16_t port,
                           const std::string& user_id, const std::string& password,
                           const std::string& esc_id = kEscIdCsi301Term);
    void disconnect();
    bool connected() const { return sock_ != -1; }

    // High-level HMI CAP transactions over B+ CRC-16-CCITT
    bool dap_get_page(const std::string& keyword, DapMenuPage& out);
    bool fap_list_messages(std::vector<ForumMessage>& out);
    bool fap_read_body(uint32_t msg_id, std::string& out_body);
    bool fap_post_message(const std::string& section, const std::string& subject, const std::string& body, uint32_t& out_id);
    bool emp_list_mail(std::vector<MailMessage>& out);
    bool emp_read_mail(uint32_t mail_id, std::string& out_body);
    bool emp_send_mail(const std::string& to, const std::string& subject, const std::string& body, uint32_t& out_id);
    bool rtc_set_nickname(const std::string& handle);
    bool rtc_send_room(uint8_t channel, const std::string& text);
    bool rtc_listen(std::vector<CbChatLine>& out);
    bool hmi_get_quotes(const std::vector<std::string>& tickers, std::vector<StockQuote>& out);
    bool hmi_get_weather(const std::string& city_code, std::string& out_report);
    bool nsp_list_stories(std::vector<std::pair<std::string, std::string>>& out);
    bool dap_download_file(const std::string& name, std::vector<uint8_t>& out_data);

    const std::string& last_banner() const { return banner_; }
    const std::string& negotiated_esc_id() const { return esc_id_; }
    uint32_t packets_sent() const { return tx_count_; }
    uint32_t packets_received() const { return rx_count_; }

private:
    bool exchange_hmi(const std::vector<uint8_t>& hmi_req, std::vector<uint8_t>& hmi_resp);

    intptr_t sock_ = -1;
    uint8_t next_seq_ = 1;
    ChecksumMode mode_ = ChecksumMode::Crc16CcittMsb;
    std::string banner_;
    std::string esc_id_;
    uint32_t tx_count_ = 0;
    uint32_t rx_count_ = 0;
};

} // namespace cis
