#pragma once
#include "cis_link.h"
#include "cis_protocols.h"

// How a line of text turns into an HMI session, read from CONCONNECT (seg19:161C, 19:19AE,
// 19:1B10) and HMIINITIALIZE (seg26:0180) in CCT240C.DLL. WINCIM.EXE 2.0.1 has the same in 12:16D5
// and 87:07EF. After the password the host may ask:
//
//   ESC I             who are you?      -> the identification, the sum of its characters, CR
//   ESC [ > 0 q       which protocols?  -> "#1,2,3" CR
//   ESC [ > 2 q       protocol 2?       -> "#2" CR, or "#" CR
//   ENQ               packets?          -> DLE + + DLE 0
//   ESC [ > 1 ; 1 p   start protocol 1  -> "#1,3,1,4,1,0;" sum CR, then the host sends ACK or NAK
//
// After the ACK the packet connection of cis_link.h begins, and WinCIM says hello; see below.

namespace cis {

struct Capability {
    uint8_t id = 0;
    uint8_t version = 0;
};

struct ProtocolStart {
    uint8_t protocol = 1;
    uint8_t version = 0;
    uint8_t transport = 1;  // B+
    uint8_t level = 4;      // always 4 in the original
    uint8_t strings = 1;    // bit 0: strings end with a zero; bit 1: SIXBIT may hold Latin-1
    uint8_t characters = 0; // HMISETCHTVERSION

    HmiText text() const;
};

// What a program tells the host about itself
struct Introduction {
    std::string identification;        // without its sum
    std::vector<Capability> protocols; // in the order in which it lists them
    uint8_t strings = 1;               // see ProtocolStart
    BPlusSettings packets;
    std::string host_name;             // the answer to "Host Name:"
    std::string switches;              // behind the member number

    // WINCIM.EXE 2.0.1 over the Internet: 12:1C70, the tables at DS:0F03 and DS:7934, the defaults
    // of its settings (41:050D), and its script CSERVE.SCR
    static Introduction wincim_201();
    // CCT240C.DLL with its own settings: HMICAPVERSION (seg26:1654), BPINITPDB
    static Introduction toolbox();
};

// All of these lines end with CR; the readers want them without it.
std::string format_protocol_start(const ProtocolStart& start);
bool parse_protocol_start(const std::string& line, ProtocolStart& out);
// `wanted` zero lists everything.
std::string format_protocol_list(const std::vector<Capability>& known, unsigned wanted);
bool parse_protocol_list(const std::string& line, std::vector<uint8_t>& out);
// The identification without its sum. False when the sum is wrong.
bool parse_identification(const std::string& line, std::string& out);

// The terminal's side, one character at a time.
class TerminalStart {
public:
    TerminalStart(std::string identification, std::vector<Capability> known, uint8_t strings = 1);

    // Returns what to send back.
    std::string receive(uint8_t character);
    // The host has accepted the protocol; what follows belongs to the packet connection.
    bool started() const { return reading_ == Reading::Started; }
    // The host asked for a protocol this terminal does not have.
    bool refused() const { return reading_ == Reading::Refused; }
    const ProtocolStart& protocol() const { return protocol_; }
    // What the host wrote in between, for a person to read
    const std::string& text() const { return text_; }

private:
    enum class Reading { Text, Escape, Bracket, Numbers, Answer, Started, Refused };
    std::string finish(char letter);

    const std::string identification_;
    const std::vector<Capability> known_;
    const uint8_t strings_;
    Reading reading_ = Reading::Text;
    std::vector<unsigned> numbers_;
    ProtocolStart protocol_;
    std::string text_;
};

// ---- The first messages of WinCIM, on protocol 1 ----
//
//   01 20 WORD               hello     (88:09BA)  -> 01 21, see Welcome
//   01 24 "CIS:MAILHMI"      GO mail   (88:0D06)  -> 01 09 02, "go on in protocol 2"
//   02 0A 04                 it does, in version 4 (87:0D93), and begins with 02 20; see cis_mail.h
//   01 0B                    back to protocol 1 (87:0DD8) -> 01 01 0B
//   pp 0F                    after an abort (87:0E95): whatever comes before SUCCESS 0F is old

struct Welcome {
    enum Flags : uint16_t {
        kMail = 0x01,      // `mail` messages are waiting
        kNews = 0x02,      // there is something under "What's New"
        kAlert = 0x04,
        kExecutive = 0x08, // the member has the executive option
        kExtra = 0x40,     // two more strings at the end
    };
    uint16_t flags = 0;
    DosTimestamp when;   // Shown as the last access
    std::string port;    // "Host-Port-ID", at most 14 characters are kept
    std::string service; // "CIS": goes in front of a page name that has no service of its own
    std::string unused;  // WinCIM reads it and does nothing with it.
    uint16_t mail = 0;
    std::string extra, extra_second; // with kExtra
};
constexpr uint16_t kHelloOptions = 0x0114;
constexpr const char* kMailService = "MAILHMI";

std::vector<uint8_t> encode_hello(HmiText text);
std::vector<uint8_t> encode(const Welcome& welcome, HmiText text);
bool decode(const std::vector<uint8_t>& message, HmiText text, Welcome& out);
std::vector<uint8_t> encode_go(const std::string& page, HmiText text);
std::vector<uint8_t> encode_invoke(uint8_t protocol); // protocols above 1 have nothing more to say
bool decode_invoke(const std::vector<uint8_t>& message, uint8_t& protocol);
std::vector<uint8_t> encode_invoke_response(const Capability& capability);

} // namespace cis
