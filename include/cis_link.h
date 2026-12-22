#pragma once
#include "cis_protocols.h"
#include <array>
#include <deque>

// The packet connection below HMI, read from CCTC230.DLL and CCT240C.DLL: BPPLUSRESPOND
// (seg14:0000), the packet reader (seg15:0204 to 15:13FE), BPSENDDATA (seg17:01FE) and
// HMITRANSPORTINIT (seg30:0000). docs/PROTOCOLS.md describes it.

namespace cis {

// First byte of a packet
constexpr uint8_t kPacketLast     = 'L'; // the end of a message, or a whole one
constexpr uint8_t kPacketMore     = 'M'; // a message goes on in the next packet
constexpr uint8_t kPacketSettings = '+';
constexpr uint8_t kPacketFailure  = 'F';

constexpr size_t kMaxHmiMessage = size_t{1} << 20;

// The "+" packet. Each side tells what it can do; the smaller value counts.
struct BPlusSettings {
    uint8_t window_send = 4;    // packets that may be on their way without an answer
    uint8_t window_receive = 4;
    uint8_t buffer = 8;         // data bytes in a packet, in units of 128
    uint8_t check = 2;          // a ChecksumMode
    uint8_t quote_level = 1;
    bool transport = true;      // packets carry messages in both directions; HMI needs it
    // One bit for each control character that must be quoted: ETX, ENQ, DLE, XON, XOFF, NAK, RS
    std::array<uint8_t, 8> quoted{{0x14, 0x00, 0xD4, 0x02, 0x00, 0x00, 0x00, 0x00}};
    uint8_t download_recovery = 2;
    uint8_t upload_recovery = 0;
    bool file_information = true;

    std::vector<uint8_t> packet() const;
    // Values missing at the end count as zero, as in the original.
    static bool parse(const std::vector<uint8_t>& packet, BPlusSettings& out);
};

// One end of the connection. It knows nothing about sockets or clocks: bytes and the time in
// milliseconds go in, bytes and whole messages come out.
class BPlusLink {
public:
    enum class Side { Host, Terminal };
    explicit BPlusLink(Side side, const BPlusSettings& own = {});

    // Host: ask the terminal for packets. The terminal waits for that.
    void start(int64_t now);
    void receive(const uint8_t* data, size_t size, int64_t now);
    // Call this now and then: it asks again when an answer is overdue.
    void check_time(int64_t now);

    // Hand over a whole message. False when the connection is not ready or the message too long.
    bool send(const std::vector<uint8_t>& message, int64_t now);
    bool next_message(std::vector<uint8_t>& message);
    // What has to go to the other side now
    std::vector<uint8_t> take_output();

    bool ready() const { return state_ == State::Ready; }
    bool failed() const { return state_ == State::Failed; }
    const std::string& error() const { return error_; }
    // Everything handed over has been acknowledged
    bool settled() const { return ready() && queue_.empty() && outstanding_.empty(); }
    // Packets that wait for room in the window
    size_t waiting() const { return queue_.size(); }
    const BPlusSettings& agreed() const { return agreed_; }

private:
    enum class State { Waiting, Asked, Offered, Ready, Failed };
    enum class Reading { Idle, AfterDle, AfterPlus, Number, Data, Quoted, Check, QuotedCheck };
    struct Packet { uint8_t number; std::vector<uint8_t> data; };

    void take(uint8_t byte, int64_t now);
    void take_data(uint8_t byte);
    void take_check(uint8_t byte, int64_t now);
    void take_packet(int64_t now);
    void take_settings(int64_t now);
    void acknowledged(uint8_t number, int64_t now);
    void answer_enquiry();
    void acknowledge();
    void refuse(const char* reason);
    void enquire(int64_t now);
    void transmit(std::vector<uint8_t> data, int64_t now);
    void put_packet(const Packet& packet);
    void put(std::initializer_list<uint8_t> bytes);
    void fill_window(int64_t now);
    void agree(const BPlusSettings& other);
    void begin(int64_t now);
    void fail(const std::string& reason);
    ChecksumMode mode() const;

    const Side side_;
    const BPlusSettings own_;
    BPlusSettings agreed_;
    State state_ = State::Waiting;
    Reading reading_ = Reading::Idle;
    bool offers_bplus_ = false; // the terminal has sent DLE + +
    uint8_t next_check_ = 0;
    std::string error_;

    uint8_t last_sent_ = 0, last_received_ = 0, last_acknowledged_ = 0;
    std::deque<Packet> outstanding_;        // sent, no answer yet
    std::deque<std::vector<uint8_t>> queue_; // waiting for room in the window
    bool enquired_ = false;                 // ENQ ENQ is out: the same number again means "send again"
    int64_t deadline_ = 0;
    int tries_ = 0, refused_ = 0;
    bool refusing_ = false;                 // NAK is out; whatever follows a gap is dropped quietly

    Packet incoming_{0, {}};
    std::vector<uint8_t> check_;
    std::vector<uint8_t> message_;
    std::deque<std::vector<uint8_t>> messages_;
    std::vector<uint8_t> output_;
};

} // namespace cis
