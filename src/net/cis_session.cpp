#include "cis_session.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
using socklen_t = int;
static void close_sock(intptr_t s) { if (s != -1) closesocket(static_cast<SOCKET>(s)); }
static void ensure_sockets_init() {
    static bool done = false;
    if (!done) { WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); done = true; }
}
#else
#  include <arpa/inet.h>
#  include <netdb.h>
#  include <netinet/in.h>
#  include <sys/socket.h>
#  include <sys/time.h>
#  include <unistd.h>
static void close_sock(intptr_t s) { if (s != -1) close(static_cast<int>(s)); }
static void ensure_sockets_init() {}
#endif

namespace cis {

namespace {

void set_sock_timeout(intptr_t s, int ms) {
#ifdef _WIN32
    DWORD tv = static_cast<DWORD>(ms);
    setsockopt(static_cast<SOCKET>(s), SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
    setsockopt(static_cast<SOCKET>(s), SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
#else
    struct timeval tv;
    tv.tv_sec = ms / 1000;
    tv.tv_usec = (ms % 1000) * 1000;
    setsockopt(static_cast<int>(s), SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(static_cast<int>(s), SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

bool send_all(intptr_t s, const uint8_t* buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = static_cast<int>(send(
#ifdef _WIN32
            static_cast<SOCKET>(s),
            reinterpret_cast<const char*>(buf + sent), static_cast<int>(len - sent), 0));
#else
            static_cast<int>(s),
            reinterpret_cast<const char*>(buf + sent), static_cast<int>(len - sent), MSG_NOSIGNAL));
#endif
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

bool send_str(intptr_t s, const std::string& str) {
    return send_all(s, reinterpret_cast<const uint8_t*>(str.data()), str.size());
}

bool recv_byte(intptr_t s, uint8_t& out) {
    int n = static_cast<int>(recv(
#ifdef _WIN32
        static_cast<SOCKET>(s),
#else
        static_cast<int>(s),
#endif
        reinterpret_cast<char*>(&out), 1, 0));
    return n == 1;
}

bool recv_until(intptr_t s, const std::string& marker, std::string& acc, size_t max_bytes = 4096) {
    acc.clear();
    while (acc.size() < max_bytes) {
        uint8_t b = 0;
        if (!recv_byte(s, b)) return false;
        acc.push_back(static_cast<char>(b));
        if (acc.size() >= marker.size() &&
            acc.compare(acc.size() - marker.size(), marker.size(), marker) == 0) {
            return true;
        }
    }
    return false;
}

bool recv_bplus_frame(intptr_t s, BPlusFrame& out, ChecksumMode mode) {
    std::vector<uint8_t> buf;
    buf.reserve(512);
    // Read bytes until we can decode a complete B+ frame (max 8192 bytes)
    while (buf.size() < 8192) {
        uint8_t b = 0;
        if (!recv_byte(s, b)) return false;
        buf.push_back(b);
        size_t consumed = 0;
        if (buf.size() >= 6 && bplus_decode_frame(buf.data(), buf.size(), out, &consumed, mode)) {
            return true;
        }
    }
    return false;
}

bool recv_bplus_ack(intptr_t s, uint8_t expected_seq) {
    uint8_t b0 = 0, b1 = 0;
    if (!recv_byte(s, b0) || !recv_byte(s, b1)) return false;
    return b0 == kBPlusDLE && b1 == static_cast<uint8_t>('0' + (expected_seq % 10));
}

std::string to_upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// Generate a small 256x192 CompuServe RLE test banner (clean-room geometric emblem)
std::vector<uint8_t> make_demo_rle_banner() {
    const int W = 256, H = 192;
    std::vector<uint8_t> mono(W * H, 0);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            bool border = (x < 4 || x >= W - 4 || y < 4 || y >= H - 4 ||
                           (x >= 10 && x < W - 10 && (y == 10 || y == H - 11)) ||
                           (y >= 10 && y < H - 10 && (x == 10 || x == W - 11)));
            int dx = x - W / 2;
            int dy = y - H / 2;
            int r2 = dx * dx + dy * dy;
            bool globe = (r2 >= 36 * 36 && r2 <= 44 * 44) ||
                         (r2 < 36 * 36 && ((std::abs(dy) < 2) || (std::abs(dx) < 2) ||
                                           (std::abs(dy) == 18 && std::abs(dx) < 31)));
            bool horizon = (y == 32 || y == H - 33) && (x >= 24 && x < W - 24);
            mono[y * W + x] = (border || globe || horizon) ? 1 : 0;
        }
    }
    return rle_encode(mono.data(), W, H);
}

// Generate a small 64x48 CompuServe GIF87a emblem
std::vector<uint8_t> make_demo_gif_badge() {
    const int W = 64, H = 48;
    uint8_t pal[256 * 3] = {};
    // 0: deep navy, 1: teal, 2: gold, 3: cream white
    pal[0] = 12;  pal[1] = 36;  pal[2] = 74;
    pal[3] = 24;  pal[4] = 132; pal[5] = 148;
    pal[6] = 232; pal[7] = 186; pal[8] = 64;
    pal[9] = 244; pal[10] = 248; pal[11] = 255;
    std::vector<uint8_t> idx(W * H, 0);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            if (x < 2 || x >= W - 2 || y < 2 || y >= H - 2) idx[y * W + x] = 2;
            else if ((x - 32) * (x - 32) + (y - 24) * (y - 24) < 16 * 16) idx[y * W + x] = 1;
            if ((x - 32) * (x - 32) + (y - 24) * (y - 24) < 8 * 8) idx[y * W + x] = 3;
        }
    }
    return gif_encode_indexed(W, H, idx.data(), pal, 2);
}

} // namespace

// ============================================================================
// CisServer Implementation
// ============================================================================
CisServer::CisServer() {
    seed_default_content();
}

CisServer::~CisServer() {
    stop();
}

void CisServer::seed_default_content() {
    pages_ = {
        { "CIS:MAIN", "CompuServe Information Service - Main Menu", {
            { "Explore Services & Forums", "CIS:FORUMS" },
            { "Computers & Retrocomputing",  "CIS:COMPUTERS" },
            { "CompuServe Mail (EasyPlex)","CIS:MAIL" },
            { "CB Simulator (Band A)",     "CIS:CBHMI" },
            { "AP News & Weather",         "CIS:NEWS" },
            { "Financial & Stock Quotes",  "CIS:QUOTES" },
            { "Member Services (FREE)",    "CIS:HELP" },
        }},
        { "CIS:FORUMS", "CompuServe Forums (SIGs)", {
            { "RetroComputing & PDP-10 Forum", "CIS:RETRO" },
            { "WinCIM / CSi Support Forum",    "CIS:WINCIM" },
            { "Graphics & GIF/RLE Forum",      "CIS:GRAPHICS" },
            { "Return to Main Menu",           "CIS:MAIN" },
        }},
        { "CIS:COMPUTERS", "Computers & Software Directory", {
            { "IBM / DOS / Windows Forums",    "CIS:IBM" },
            { "Apple II & VIDTEX Archive",     "CIS:APPLE" },
            { "File Finder Database",          "CIS:FILEFINDERS" },
        }},
        { "CIS:HELP", "Member Services & Support (FREE)", {
            { "Gateway Status: Online (HMI*PC3 + B+ CRC-16)", "CIS:MAIN" },
            { "Protocol Info: CAP 1/2/3/6/10 + RTC",          "CIS:FORUMS" },
        }},
    };

    DosTimestamp ts1{{1995, 3, 15}, 21, 30, 0};
    DosTimestamp ts2{{1995, 3, 16}, 14, 10, 0};
    forum_msgs_ = {
        { 1001, "RetroComputing", "Vespera", "70000,1001", "Welcome to CompuServe Revival HMI/B+",
          "Connected over clean-room B+ CRC-16-CCITT (poly 0x1021) + Host-Micro Interface CAP 0x03 (FAP).", ts1 },
        { 1002, "PDP-10 / TOPS-10", "Coda Lilitari", "70000,1002", "SIXBIT & SC-40 Notes",
          "WinCIM CCTC230.DLL still packs SIXBIT 4-chars/24-bit on the wire -- direct heritage from DEC PDP-10 TOPS-10!", ts2 },
    };

    mail_msgs_ = {
        { 501, "70000,1001 (Vespera)", "70000,1234", "Welcome to CompuServe Mail (EasyPlex)",
          "Your clean-room CompuServe mailbox is active via EMP (CAP 0x02). Try GO FORUMS or CB Simulator!", ts1 },
    };

    cb_lines_ = {
        { 1, "SysOp-CIS", "Welcome to CB Simulator Band A, Ch 1 (General Chat)." },
        { 1, "Vespera",   "Tuning in on CB Band A, Ch 1 -- carrier locked and clear!" },
    };

    quotes_ = {
        { "HRB",  "H&R Block, Inc. (CompuServe Parent)", "41.75", "+0.62" },
        { "CSRV", "CompuServe Corporation",              "29.50", "+1.25" },
        { "DEC",  "Digital Equipment Corp. (PDP-10)",    "52.12", "+0.88" },
    };

    news_stories_ = {
        { "CompuServe Expands Classic HMI/B+ & Native Win32 Access",
          "Columbus, OH - CompuServe Information Service bridges classic B+ terminals, 32-bit CSi plugins, and modern Win32 desktops." },
        { "GIF87a & VIDTEX RLE Graphics Standards Preserved",
          "Clean-room decoders verify retail CompuServe 256x192 RLE streams and Steve Wilhite's GIF87a LZW banners." },
    };
}

bool CisServer::start(const std::string& bind_host, uint16_t port) {
    ensure_sockets_init();
    stop();

    intptr_t fd = static_cast<intptr_t>(socket(AF_INET, SOCK_STREAM, 0));
    if (fd < 0) return false;

    int opt = 1;
    setsockopt(static_cast<int>(fd), SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (bind_host.empty() || bind_host == "0.0.0.0") {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        inet_pton(AF_INET, bind_host.c_str(), &addr.sin_addr);
    }

    if (bind(static_cast<int>(fd), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        close_sock(fd);
        return false;
    }
    if (listen(static_cast<int>(fd), 16) != 0) {
        close_sock(fd);
        return false;
    }

    sockaddr_in actual{};
    socklen_t alen = sizeof(actual);
    if (getsockname(static_cast<int>(fd), reinterpret_cast<sockaddr*>(&actual), &alen) == 0) {
        bound_port_ = ntohs(actual.sin_port);
    } else {
        bound_port_ = port;
    }

    listen_sock_ = fd;
    running_.store(true);
    accept_thread_ = std::thread(&CisServer::accept_loop, this);
    return true;
}

void CisServer::stop() {
    bool was_running = running_.exchange(false);
    if (listen_sock_ != -1) {
#ifdef _WIN32
        shutdown(static_cast<SOCKET>(listen_sock_), SD_BOTH);
#else
        shutdown(static_cast<int>(listen_sock_), SHUT_RDWR);
#endif
        close_sock(listen_sock_);
        listen_sock_ = -1;
    }
    if (was_running && accept_thread_.joinable()) {
        accept_thread_.join();
    }
}

size_t CisServer::forum_message_count() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return forum_msgs_.size();
}
size_t CisServer::mail_count() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return mail_msgs_.size();
}
size_t CisServer::cb_line_count() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return cb_lines_.size();
}

void CisServer::accept_loop() {
    while (running_.load()) {
        sockaddr_in cli{};
        socklen_t clen = sizeof(cli);
        intptr_t cfd = static_cast<intptr_t>(accept(
#ifdef _WIN32
            static_cast<SOCKET>(listen_sock_),
#else
            static_cast<int>(listen_sock_),
#endif
            reinterpret_cast<sockaddr*>(&cli), &clen));
        if (cfd < 0) {
            if (!running_.load()) break;
            continue;
        }
        std::thread([this, cfd]() {
            handle_client(cfd);
            close_sock(cfd);
        }).detach();
    }
}

void CisServer::handle_client(intptr_t sock) {
    set_sock_timeout(sock, 5000);

    // 1. Authentic CompuServe Gateway Logon sequence (CCTC230.DLL DS:0x0A28..0x0AA0)
    if (!send_str(sock, "CompuServe Information Service (Clean-Room HMI/B+ Gateway)\r\nHost Name: ")) return;
    std::string line;
    if (!recv_until(sock, "\r", line)) return;

    if (!send_str(sock, "User ID: ")) return;
    if (!recv_until(sock, "\r", line)) return;
    std::string active_user = line;
    auto semi = active_user.find(';');
    if (semi != std::string::npos) active_user = active_user.substr(0, semi);
    while (!active_user.empty() && (active_user.back() == '\r' || active_user.back() == '\n')) active_user.pop_back();
    if (active_user.empty()) active_user = "70000,1234";

    if (!send_str(sock, "Password: ")) return;
    if (!recv_until(sock, "\r", line)) return;

    // 2. ESC-I Terminal ID Probe
    if (!send_str(sock, "\x1bI")) return;
    if (!recv_until(sock, "\r", line)) return;

    // 3. B+ Handshake: ENQ (0x05) -> expect DLE '+' '+' DLE '0'
    uint8_t enq = kBPlusENQ;
    if (!send_all(sock, &enq, 1)) return;
    uint8_t hs[5] = {};
    for (int i = 0; i < 5; ++i) {
        if (!recv_byte(sock, hs[i])) return;
    }
    if (hs[0] != kBPlusDLE || hs[1] != '+' || hs[2] != '+' || hs[3] != kBPlusDLE) return;

    std::string cb_handle = "Member-" + active_user;
    uint8_t srv_seq = 1;
    ChecksumMode mode = ChecksumMode::Crc16CcittMsb;

    // 4. B+ Framed HMI Request / Response Loop
    while (running_.load()) {
        BPlusFrame req_frame;
        if (!recv_bplus_frame(sock, req_frame, mode)) break;

        // ACK client's B+ frame
        auto ack = bplus_make_ack(req_frame.seq);
        if (!send_all(sock, ack.data(), ack.size())) break;

        // Check for HMI TERMINATE
        if (req_frame.payload.size() >= 2 &&
            (req_frame.payload[1] == pti::TERMINATE || req_frame.payload[1] == pti::TERMINATE_ABORT)) {
            HmiPacketWriter ok(req_frame.payload[0], pti::SUCCESS);
            ok.put_byte(req_frame.payload[1]);
            BPlusFrame resp{srv_seq, ok.bytes(), mode};
            auto wire = bplus_encode_frame(resp);
            send_all(sock, wire.data(), wire.size());
            break;
        }

        auto resp_hmi = dispatch_hmi(req_frame.payload, active_user, cb_handle);
        BPlusFrame resp_frame{srv_seq, std::move(resp_hmi), mode};
        auto wire = bplus_encode_frame(resp_frame);
        if (!send_all(sock, wire.data(), wire.size())) break;
        if (!recv_bplus_ack(sock, srv_seq)) break;
        srv_seq = static_cast<uint8_t>((srv_seq + 1) % 10);
    }
}

std::vector<uint8_t> CisServer::dispatch_hmi(const std::vector<uint8_t>& req, std::string& active_user, std::string& cb_handle) {
    HmiPacketReader r(req.data(), req.size());
    if (!r.valid()) {
        HmiPacketWriter f(0, pti::FAILURE);
        f.put_byte(0); f.put_byte(1); f.put_string("Malformed HMI packet");
        return f.bytes();
    }

    uint8_t cap = r.cap_id();
    uint8_t p = r.pti();
    std::lock_guard<std::mutex> lk(state_mu_);

    // ---- Core HMI (Quotes / Weather / Test) ----
    if (p == pti::TEST) {
        HmiPacketWriter w(cap, pti::SUCCESS);
        w.put_byte(p);
        w.put_string("HMI*PC3 OK");
        return w.bytes();
    }
    if (p == pti::GET_QUOTES) {
        uint8_t cnt = 0;
        r.get_byte(cnt);
        std::vector<std::string> want;
        for (uint8_t i = 0; i < cnt; ++i) {
            std::string tk;
            if (r.get_string(tk)) want.push_back(to_upper(tk));
        }
        HmiPacketWriter w(cap, pti::SUCCESS);
        w.put_byte(p);
        std::vector<StockQuote> matched;
        for (const auto& q : quotes_) {
            if (want.empty() || std::find(want.begin(), want.end(), q.ticker) != want.end()) {
                matched.push_back(q);
            }
        }
        w.put_xcount(static_cast<uint16_t>(matched.size()));
        for (const auto& q : matched) {
            w.put_string(q.ticker);
            w.put_string(q.company);
            w.put_string(q.price);
            w.put_string(q.change);
        }
        return w.bytes();
    }
    if (p == pti::GET_WEATHER) {
        std::string city;
        r.get_string(city);
        city = to_upper(city);
        HmiPacketWriter w(cap, pti::SUCCESS);
        w.put_byte(p);
        if (city == "CMH" || city == "COLUMBUS") {
            w.put_string("Columbus, OH (CompuServe HQ): 64F Partly Cloudy, Wind W 8 mph");
        } else if (city == "SFO") {
            w.put_string("San Francisco, CA: 61F Coastal Fog Clearing, Wind NW 12 mph");
        } else {
            w.put_string(city + ": 68F Clear Skies, Barometer 30.12 inHg");
        }
        return w.bytes();
    }

    // ---- DAP (CAP 0x01: Menu Pages & File Download) ----
    if (cap == static_cast<uint8_t>(CapId::DAP)) {
        if (p == pti::DAP_GET_PAGE) {
            std::string kw;
            r.get_string(kw);
            kw = to_upper(kw);
            const DapMenuPage* found = &pages_[0];
            for (const auto& pg : pages_) {
                if (pg.keyword == kw) { found = &pg; break; }
            }
            HmiPacketWriter w(cap, pti::SUCCESS);
            w.put_byte(p);
            w.put_string(found->keyword);
            w.put_string(found->title);
            w.put_xcount(static_cast<uint16_t>(found->items.size()));
            for (const auto& it : found->items) {
                w.put_string(it.first);
                w.put_string(it.second);
            }
            return w.bytes();
        }
        if (p == pti::DAP_RECEIVE_FILE_OFF) {
            std::string fname;
            r.get_string(fname);
            fname = to_upper(fname);
            std::vector<uint8_t> payload = (fname.find("GIF") != std::string::npos)
                ? make_demo_gif_badge() : make_demo_rle_banner();
            HmiPacketWriter w(cap, pti::DATA);
            w.put_byte(p);
            w.put_count24(static_cast<uint32_t>(payload.size()));
            w.put_bytes(payload.data(), payload.size());
            return w.bytes();
        }
    }

    // ---- EMP (CAP 0x02: EasyPlex Electronic Mail) ----
    if (cap == static_cast<uint8_t>(CapId::EMP)) {
        if (p == pti::EMP_SEARCH_MSG) {
            HmiPacketWriter w(cap, pti::SUCCESS);
            w.put_byte(p);
            w.put_xcount(static_cast<uint16_t>(mail_msgs_.size()));
            for (const auto& m : mail_msgs_) {
                w.put_long(m.id);
                w.put_string(m.from);
                w.put_string(m.to);
                w.put_string(m.subject);
                w.put_timestamp4(m.timestamp);
            }
            return w.bytes();
        }
        if (p == pti::EMP_READ_CONTENTS) {
            uint32_t id = 0;
            r.get_long(id);
            for (const auto& m : mail_msgs_) {
                if (m.id == id) {
                    HmiPacketWriter w(cap, pti::SUCCESS);
                    w.put_byte(p);
                    w.put_string(m.body);
                    return w.bytes();
                }
            }
        }
        if (p == pti::EMP_SEND_MSG) {
            MailMessage m;
            m.id = static_cast<uint32_t>(501 + mail_msgs_.size());
            m.from = active_user;
            r.get_string(m.to);
            r.get_string(m.subject);
            r.get_string(m.body);
            m.timestamp = {{1996, 11, 26}, 15, 0, 0};
            mail_msgs_.push_back(m);
            HmiPacketWriter w(cap, pti::SUCCESS);
            w.put_byte(p);
            w.put_long(m.id);
            return w.bytes();
        }
    }

    // ---- FAP + RTC (CAP 0x03: Forums & CB Simulator) ----
    if (cap == static_cast<uint8_t>(CapId::FAP)) {
        if (p == pti::FAP_READ_MSG_HEADERS) {
            HmiPacketWriter w(cap, pti::SUCCESS);
            w.put_byte(p);
            w.put_xcount(static_cast<uint16_t>(forum_msgs_.size()));
            for (const auto& m : forum_msgs_) {
                w.put_long(m.id);
                w.put_string(m.section);
                w.put_string(m.author);
                w.put_string(m.user_id);
                w.put_string(m.subject);
                w.put_timestamp4(m.timestamp);
            }
            return w.bytes();
        }
        if (p == pti::FAP_MSG_BODY_READ) {
            uint32_t id = 0;
            r.get_long(id);
            for (const auto& m : forum_msgs_) {
                if (m.id == id) {
                    HmiPacketWriter w(cap, pti::SUCCESS);
                    w.put_byte(p);
                    w.put_string(m.body);
                    return w.bytes();
                }
            }
        }
        if (p == pti::FAP_POST_MSG) {
            ForumMessage m;
            m.id = static_cast<uint32_t>(1001 + forum_msgs_.size());
            m.author = cb_handle;
            m.user_id = active_user;
            r.get_string(m.section);
            r.get_string(m.subject);
            r.get_string(m.body);
            m.timestamp = {{1996, 11, 26}, 16, 45, 0};
            forum_msgs_.push_back(m);
            HmiPacketWriter w(cap, pti::SUCCESS);
            w.put_byte(p);
            w.put_long(m.id);
            return w.bytes();
        }
        if (p == pti::RTC_SET_NICKNAME) {
            r.get_string(cb_handle);
            HmiPacketWriter w(cap, pti::SUCCESS);
            w.put_byte(p);
            w.put_string(cb_handle);
            return w.bytes();
        }
        if (p == pti::RTC_SEND_TO_ROOM) {
            uint8_t ch = 1;
            std::string txt;
            r.get_byte(ch);
            r.get_string(txt);
            cb_lines_.push_back({ch, cb_handle, txt});
            HmiPacketWriter w(cap, pti::SUCCESS);
            w.put_byte(p);
            w.put_xcount(static_cast<uint16_t>(cb_lines_.size()));
            return w.bytes();
        }
        if (p == pti::RTC_LISTEN) {
            HmiPacketWriter w(cap, pti::SUCCESS);
            w.put_byte(p);
            w.put_xcount(static_cast<uint16_t>(cb_lines_.size()));
            for (const auto& cl : cb_lines_) {
                w.put_byte(cl.channel);
                w.put_string(cl.handle);
                w.put_string(cl.text);
            }
            return w.bytes();
        }
    }

    // ---- NSP (CAP 0x06: News Service Protocol) ----
    if (cap == static_cast<uint8_t>(CapId::NSP)) {
        if (p == pti::NSP_FOLDER_OVERVIEW) {
            HmiPacketWriter w(cap, pti::SUCCESS);
            w.put_byte(p);
            w.put_xcount(static_cast<uint16_t>(news_stories_.size()));
            for (const auto& st : news_stories_) {
                w.put_string(st.first);
                w.put_string(st.second);
            }
            return w.bytes();
        }
    }

    HmiPacketWriter fail(cap, pti::FAILURE);
    fail.put_byte(p);
    fail.put_byte(0xFF);
    fail.put_string("Unsupported CAP/PTI");
    return fail.bytes();
}

// ============================================================================
// CisClient Implementation
// ============================================================================
CisClient::CisClient() = default;
CisClient::~CisClient() { disconnect(); }

bool CisClient::connect_and_login(const std::string& host, uint16_t port,
                                  const std::string& user_id, const std::string& password,
                                  const std::string& esc_id) {
    ensure_sockets_init();
    disconnect();

    intptr_t fd = static_cast<intptr_t>(socket(AF_INET, SOCK_STREAM, 0));
    if (fd < 0) return false;
    set_sock_timeout(fd, 5000);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        addrinfo hints{}, *res = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || !res) {
            close_sock(fd);
            return false;
        }
        addr.sin_addr = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr;
        freeaddrinfo(res);
    }

    if (connect(static_cast<int>(fd), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        close_sock(fd);
        return false;
    }

    std::string prompt;
    if (!recv_until(fd, "Host Name: ", prompt)) { close_sock(fd); return false; }
    banner_ = prompt;
    if (!send_str(fd, "CIS\r")) { close_sock(fd); return false; }

    if (!recv_until(fd, "User ID: ", prompt)) { close_sock(fd); return false; }
    if (!send_str(fd, user_id + kHmiLogonSwitch + "\r")) { close_sock(fd); return false; }

    if (!recv_until(fd, "Password: ", prompt)) { close_sock(fd); return false; }
    if (!send_str(fd, password + "\r")) { close_sock(fd); return false; }

    // Respond to ESC-I terminal probe with exact CCTC230 checksum format
    if (!recv_until(fd, "\x1bI", prompt)) { close_sock(fd); return false; }
    esc_id_ = esc_id;
    if (!send_str(fd, format_esci_response(esc_id))) { close_sock(fd); return false; }

    // Wait for ENQ (0x05) and reply DLE '+' '+' DLE '0'
    uint8_t enq = 0;
    if (!recv_byte(fd, enq) || enq != kBPlusENQ) { close_sock(fd); return false; }
    auto enq_resp = bplus_make_enq_response(0, true);
    if (!send_all(fd, enq_resp.data(), enq_resp.size())) { close_sock(fd); return false; }

    sock_ = fd;
    next_seq_ = 1;
    tx_count_ = 0;
    rx_count_ = 0;
    return true;
}

void CisClient::disconnect() {
    if (sock_ != -1) {
        HmiPacketWriter term(0, pti::TERMINATE);
        BPlusFrame f{next_seq_, term.bytes(), mode_};
        auto wire = bplus_encode_frame(f);
        send_all(sock_, wire.data(), wire.size());
        close_sock(sock_);
        sock_ = -1;
    }
}

bool CisClient::exchange_hmi(const std::vector<uint8_t>& hmi_req, std::vector<uint8_t>& hmi_resp) {
    if (sock_ == -1) return false;
    BPlusFrame req{next_seq_, hmi_req, mode_};
    auto wire = bplus_encode_frame(req);
    if (!send_all(sock_, wire.data(), wire.size())) return false;
    if (!recv_bplus_ack(sock_, next_seq_)) return false;
    next_seq_ = static_cast<uint8_t>((next_seq_ + 1) % 10);
    ++tx_count_;

    BPlusFrame resp;
    if (!recv_bplus_frame(sock_, resp, mode_)) return false;
    auto ack = bplus_make_ack(resp.seq);
    if (!send_all(sock_, ack.data(), ack.size())) return false;
    ++rx_count_;
    hmi_resp = std::move(resp.payload);
    return true;
}

bool CisClient::dap_get_page(const std::string& keyword, DapMenuPage& out) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::DAP), pti::DAP_GET_PAGE);
    w.put_string(keyword);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0;
    uint16_t cnt = 0;
    if (!r.valid() || r.pti() != pti::SUCCESS || !r.get_byte(req_pti)) return false;
    if (!r.get_string(out.keyword) || !r.get_string(out.title) || !r.get_xcount(cnt)) return false;
    out.items.clear();
    for (uint16_t i = 0; i < cnt; ++i) {
        std::string lbl, go;
        if (!r.get_string(lbl) || !r.get_string(go)) return false;
        out.items.emplace_back(std::move(lbl), std::move(go));
    }
    return true;
}

bool CisClient::fap_list_messages(std::vector<ForumMessage>& out) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::FAP), pti::FAP_READ_MSG_HEADERS);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0; uint16_t cnt = 0;
    if (!r.valid() || r.pti() != pti::SUCCESS || !r.get_byte(req_pti) || !r.get_xcount(cnt)) return false;
    out.clear();
    for (uint16_t i = 0; i < cnt; ++i) {
        ForumMessage m;
        if (!r.get_long(m.id) || !r.get_string(m.section) || !r.get_string(m.author) ||
            !r.get_string(m.user_id) || !r.get_string(m.subject) || !r.get_timestamp4(m.timestamp)) return false;
        out.push_back(std::move(m));
    }
    return true;
}

bool CisClient::fap_read_body(uint32_t msg_id, std::string& out_body) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::FAP), pti::FAP_MSG_BODY_READ);
    w.put_long(msg_id);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0;
    return r.valid() && r.pti() == pti::SUCCESS && r.get_byte(req_pti) && r.get_string(out_body);
}

bool CisClient::fap_post_message(const std::string& section, const std::string& subject, const std::string& body, uint32_t& out_id) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::FAP), pti::FAP_POST_MSG);
    w.put_string(section);
    w.put_string(subject);
    w.put_string(body);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0;
    return r.valid() && r.pti() == pti::SUCCESS && r.get_byte(req_pti) && r.get_long(out_id);
}

bool CisClient::emp_list_mail(std::vector<MailMessage>& out) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::EMP), pti::EMP_SEARCH_MSG);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0; uint16_t cnt = 0;
    if (!r.valid() || r.pti() != pti::SUCCESS || !r.get_byte(req_pti) || !r.get_xcount(cnt)) return false;
    out.clear();
    for (uint16_t i = 0; i < cnt; ++i) {
        MailMessage m;
        if (!r.get_long(m.id) || !r.get_string(m.from) || !r.get_string(m.to) ||
            !r.get_string(m.subject) || !r.get_timestamp4(m.timestamp)) return false;
        out.push_back(std::move(m));
    }
    return true;
}

bool CisClient::emp_read_mail(uint32_t mail_id, std::string& out_body) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::EMP), pti::EMP_READ_CONTENTS);
    w.put_long(mail_id);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0;
    return r.valid() && r.pti() == pti::SUCCESS && r.get_byte(req_pti) && r.get_string(out_body);
}

bool CisClient::emp_send_mail(const std::string& to, const std::string& subject, const std::string& body, uint32_t& out_id) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::EMP), pti::EMP_SEND_MSG);
    w.put_string(to);
    w.put_string(subject);
    w.put_string(body);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0;
    return r.valid() && r.pti() == pti::SUCCESS && r.get_byte(req_pti) && r.get_long(out_id);
}

bool CisClient::rtc_set_nickname(const std::string& handle) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::FAP), pti::RTC_SET_NICKNAME);
    w.put_string(handle);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    return r.valid() && r.pti() == pti::SUCCESS;
}

bool CisClient::rtc_send_room(uint8_t channel, const std::string& text) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::FAP), pti::RTC_SEND_TO_ROOM);
    w.put_byte(channel);
    w.put_string(text);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    return r.valid() && r.pti() == pti::SUCCESS;
}

bool CisClient::rtc_listen(std::vector<CbChatLine>& out) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::FAP), pti::RTC_LISTEN);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0; uint16_t cnt = 0;
    if (!r.valid() || r.pti() != pti::SUCCESS || !r.get_byte(req_pti) || !r.get_xcount(cnt)) return false;
    out.clear();
    for (uint16_t i = 0; i < cnt; ++i) {
        CbChatLine cl;
        if (!r.get_byte(cl.channel) || !r.get_string(cl.handle) || !r.get_string(cl.text)) return false;
        out.push_back(std::move(cl));
    }
    return true;
}

bool CisClient::hmi_get_quotes(const std::vector<std::string>& tickers, std::vector<StockQuote>& out) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::Core), pti::GET_QUOTES);
    w.put_byte(static_cast<uint8_t>(tickers.size()));
    for (const auto& t : tickers) w.put_string(t);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0; uint16_t cnt = 0;
    if (!r.valid() || r.pti() != pti::SUCCESS || !r.get_byte(req_pti) || !r.get_xcount(cnt)) return false;
    out.clear();
    for (uint16_t i = 0; i < cnt; ++i) {
        StockQuote q;
        if (!r.get_string(q.ticker) || !r.get_string(q.company) || !r.get_string(q.price) || !r.get_string(q.change)) return false;
        out.push_back(std::move(q));
    }
    return true;
}

bool CisClient::hmi_get_weather(const std::string& city_code, std::string& out_report) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::Core), pti::GET_WEATHER);
    w.put_string(city_code);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0;
    return r.valid() && r.pti() == pti::SUCCESS && r.get_byte(req_pti) && r.get_string(out_report);
}

bool CisClient::nsp_list_stories(std::vector<std::pair<std::string, std::string>>& out) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::NSP), pti::NSP_FOLDER_OVERVIEW);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0; uint16_t cnt = 0;
    if (!r.valid() || r.pti() != pti::SUCCESS || !r.get_byte(req_pti) || !r.get_xcount(cnt)) return false;
    out.clear();
    for (uint16_t i = 0; i < cnt; ++i) {
        std::string h, b;
        if (!r.get_string(h) || !r.get_string(b)) return false;
        out.emplace_back(std::move(h), std::move(b));
    }
    return true;
}

bool CisClient::dap_download_file(const std::string& name, std::vector<uint8_t>& out_data) {
    HmiPacketWriter w(static_cast<uint8_t>(CapId::DAP), pti::DAP_RECEIVE_FILE_OFF);
    w.put_string(name);
    std::vector<uint8_t> resp;
    if (!exchange_hmi(w.bytes(), resp)) return false;
    HmiPacketReader r(resp.data(), resp.size());
    uint8_t req_pti = 0; uint32_t sz = 0;
    if (!r.valid() || r.pti() != pti::DATA || !r.get_byte(req_pti) || !r.get_count24(sz)) return false;
    return r.get_bytes(out_data, sz);
}

} // namespace cis
