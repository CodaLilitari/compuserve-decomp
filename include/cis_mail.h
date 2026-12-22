#pragma once
#include "cis_protocols.h"

// The mail messages of HMI (protocol 2), read from the EMP functions in seg33 of CCT240C.DLL.
//
// The order and the types of all fields are the original's. The library does not say what a
// field means; where only its place and type are known, the comment says "our reading". WinCIM
// 2.0.1 carries its own copy of this code inside WINCIM.EXE, without names.

namespace cis {
namespace mail {

constexpr uint8_t kProtocol = 0x02;

// The WORD that seg33:1406 reads and seg33:1458 writes. Our reading: the options of the
// original's Send dialog, in the order in which the dialog shows them.
struct Attributes {
    uint8_t importance = 0;  // bits 0 to 2
    uint8_t sensitivity = 0; // bits 3 to 5
    bool receipt = false;    // bit 6
    bool other = false;      // bit 7

    uint16_t word() const;
    static Attributes from(uint16_t word);
};

struct Party {
    std::string name;
    std::string address;
};

struct Recipient {
    Party party;
    Attributes attributes;
    uint8_t type = 0; // Our reading: 0 To, 1 CC, 2 BCC
};

// ---- 0x21 and 0x22: list the messages in the mailbox ----
struct SearchTerm {
    uint8_t type = 0;
    std::string value;
};

struct SearchRequest {
    uint8_t kind = 0;       // Our reading: 0 for all messages
    uint16_t after = 0;     // Our reading: continue behind this number, because a list holds 255
    uint8_t fields = 0x0F;  // Which of the optional fields the answer shall have
    std::vector<SearchTerm> terms;
};

struct Summary {
    uint16_t number = 0;
    Party sender;             // Our reading
    std::string subject;      // 01h, our reading
    DosTimestamp sent;        // 02h
    uint32_t size = 0;        // 04h, our reading
    Attributes attributes;    // 08h
    uint32_t charge = 0;      // 10h, our reading
};

struct SearchReply {
    uint8_t fields = 0x0F;
    std::vector<Summary> messages;
};

// ---- 0x23 and 0x24: one message without its contents ----
struct HeaderRequest {
    uint16_t number = 0;
    uint16_t fields = 0;
};

struct Content {
    uint8_t type = 0; // 0, 4 and 5 travel as strings, everything else as bytes
    uint32_t size = 0;
    std::string name;
    std::string description;
    uint8_t format = 0;
    uint32_t extra = 0;
};
inline bool is_text(uint8_t content_type) { return content_type == 0 || content_type == 4 || content_type == 5; }

struct Header {
    enum Fields : uint16_t {
        kSubject = 0x001, kSent = 0x002, kSender = 0x004, kAttributes = 0x008, kTo = 0x010, kCopies = 0x020,
        kReplyTo = 0x040, kContents = 0x080, kTotals = 0x100, kReceived = 0x200,
    };
    uint16_t fields = 0;
    std::string subject;      // Our reading, like the names of the following fields
    DosTimestamp sent;
    std::string sender;
    Attributes attributes;
    uint16_t to_total = 0, copy_total = 0;
    std::vector<Party> to, copies;
    std::string reply_to;
    DosTimestamp received;
    std::vector<Content> contents;
};

// ---- 0x27: read a piece of one content; answered with DATA ----
struct ReadRequest {
    uint16_t number = 0;
    uint8_t content = 0;
    uint32_t offset = 0;  // 24 bits
    uint16_t length = 0;
};

// ---- 0x28 and 0x2D: begin to send a message ----
struct SendHeader {
    std::string sender;   // Our reading: the two strings that are always there
    std::string subject;
    bool has_release = false, has_expiry = false; // Flags 01h and 02h, our reading
    DosTimestamp release, expiry;
    std::vector<Recipient> recipients;
    std::vector<Content> contents; // Only size, type and extra travel here.
};

struct SendReply {
    uint32_t id = 0;
    struct Problem { uint16_t recipient; uint8_t reason; };
    std::vector<Problem> problems;
};

// ---- 0x29: the contents themselves: this, then DATA packets, then END_OF_DATA ----
struct ContentStart {
    uint8_t content = 0;
    std::string name;
    std::string description;
};

// ---- 0x25 and 0x26: did it work? ----
struct Confirmation {
    uint8_t result = 0; // Our reading: 0 when the message was accepted
    uint8_t first = 0, second = 0, bits = 0;
    DosTimestamp when;
    std::string text;
};

// ---- 0x2B and 0x2C: what shall become of messages ----
struct Disposition {
    uint8_t action = 1; // Our reading: 1 deletes. 2 carries a date.
    uint16_t number = 0;
    DosTimestamp until;
};
constexpr uint8_t kDelete = 1;

struct DispositionResult {
    uint16_t number = 0;
    uint8_t result = 0;
};

// Each function writes or reads a whole HMI message. Reading fails when a field is missing or
// something is left over.
std::vector<uint8_t> encode(const SearchRequest&, HmiText);
std::vector<uint8_t> encode(const SearchReply&, HmiText);
std::vector<uint8_t> encode(const HeaderRequest&, HmiText);
std::vector<uint8_t> encode(const Header&, HmiText);
std::vector<uint8_t> encode(const ReadRequest&, HmiText);
std::vector<uint8_t> encode(const SendHeader&, HmiText);
std::vector<uint8_t> encode(const SendReply&, HmiText);
std::vector<uint8_t> encode(const ContentStart&, HmiText);
std::vector<uint8_t> encode(const Confirmation&, HmiText);
std::vector<uint8_t> encode(const std::vector<Disposition>&, HmiText);
std::vector<uint8_t> encode(const std::vector<DispositionResult>&, HmiText);
std::vector<uint8_t> encode_confirmation_request(HmiText);
// A piece of a content, in the answer to 0x27 or on the way to the host behind 0x29
std::vector<uint8_t> encode_data(uint8_t request, uint8_t content_type, const std::string& piece, HmiText);
std::vector<uint8_t> encode_end_of_data(uint8_t request, HmiText);

using Bytes = std::vector<uint8_t>;
bool decode(const Bytes&, HmiText, SearchRequest&);
bool decode(const Bytes&, HmiText, SearchReply&);
bool decode(const Bytes&, HmiText, HeaderRequest&);
bool decode(const Bytes&, HmiText, Header&);
bool decode(const Bytes&, HmiText, ReadRequest&);
bool decode(const Bytes&, HmiText, SendHeader&);
bool decode(const Bytes&, HmiText, SendReply&);
bool decode(const Bytes&, HmiText, ContentStart&);
bool decode(const Bytes&, HmiText, Confirmation&);
bool decode(const Bytes&, HmiText, std::vector<Disposition>&);
bool decode(const Bytes&, HmiText, std::vector<DispositionResult>&);
bool decode_data(const Bytes&, uint8_t request, uint8_t content_type, HmiText, std::string& piece);

} // namespace mail
} // namespace cis
