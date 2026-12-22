#pragma once
#include "cis_protocols.h"

// How a line of text turns into an HMI session, read from CONCONNECT (seg19:161C, 19:19AE,
// 19:1B10) and HMIINITIALIZE (seg26:0180) in CCT240C.DLL. After the password the host may ask:
//
//   ESC I             who are you?      -> the identification, the sum of its characters, CR
//   ESC [ > 0 q       which protocols?  -> "#1,2,3" CR
//   ESC [ > 2 q       protocol 2?       -> "#2" CR, or "#" CR
//   ENQ               packets?          -> DLE + + DLE 0
//   ESC [ > 1 ; 1 p   start protocol 1  -> "#1,3,1,4,1,0;" sum CR, then the host sends ACK or NAK
//
// After the ACK the packet connection of cis_link.h begins.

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

} // namespace cis
