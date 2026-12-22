#pragma once
#include "cis_protocols.h"

// The mail messages of HMI (protocol 2).
//
// Order and types of the fields are the same in two originals: the EMP functions in seg33 of
// CCT240C.DLL, and the unnamed ones at seg89:0928 to 89:1F34 of WINCIM.EXE 2.0.1. What a field
// means was read from the parts of WINCIM.EXE that fill it in or show it (seg21 to seg26).
// WinCIM does not use everything; where nothing shows the meaning, a comment says "our reading".
// docs/PROTOCOLS.md has the whole conversation.

namespace cis {
namespace mail {

constexpr uint8_t kProtocol = 0x02;

// The options of a message, one WORD (89:1EB8 and 89:1EFD), as in the EMAILOPTIONS dialog
struct Attributes {
    uint8_t importance = 1;  // bits 0 to 2: 0 low, 1 normal, 2 high
    uint8_t sensitivity = 0; // bits 3 to 5: 0 normal, 1 personal, 2 private, 3 confidential
    bool receipt = false;    // bit 6
    bool other = false;      // bit 7, unknown

    uint16_t word() const;
    static Attributes from(uint16_t word);
};

// What a content is. WinCIM's File Attachment dialog has the last five.
enum ContentType : uint8_t {
    kAsShown = 0,       // text, lines end with CR LF
    kGif = 2,
    kBinary = 3,
    kTextFile = 4,
    kReformattable = 5, // text with marks, see write_text()
    kJpeg = 6,
    kPng = 10,
};
// These travel as strings, everything else as bytes.
inline bool is_text(uint8_t type) { return type == kAsShown || type == kTextFile || type == kReformattable; }

// Between lines that end with a line feed and the form that a text has in a message. In
// reformattable text a bare line feed is only a place to wrap; "@b" in front of it makes it a
// real one, and "@@" is an at sign (WINCIM.EXE 61:0B15 and 80:1BE6).
std::string write_text(uint8_t type, const std::string& lines);
std::string read_text(uint8_t type, const std::string& bytes);

struct Party {
    std::string name;
    std::string address;
};

struct Recipient {
    Party party;
    Attributes attributes;
    uint8_t type = 0; // 0 To, 1 CC, 2 BC
};

// ---- 0x20 and 0x2A: the first question after entering the mail service ----
struct ConfigRequest {
    std::string address, password; // Our reading. WinCIM normally leaves both empty.
    uint16_t options = 0;
};

// Four values that also begin a confirmation; WinCIM does not show them.
struct Stamp {
    uint8_t first = 0, second = 0, third = 0, bits = 0;
    DosTimestamp when;
};

struct Config {
    Stamp stamp;
    std::array<uint16_t, 7> numbers{};
    uint16_t count = 0;
    uint16_t most_recipients = 0; // of one message; 0 for any number
};

// ---- 0x21 and 0x22: list the messages in the mailbox ----
struct SearchTerm {
    enum Type : uint8_t {
        kSubject = 0,
        kSender = 1,
        kImportance = 2,  // the number, as text
        kSensitivity = 3, // the number, as text
        kEverything = 5,  // an empty string; WinCIM always sends it first
        kDates = 6,       // see write_dates()
    };
    uint8_t type = kEverything;
    std::string value;
};
// "950301:950331"; either side may be missing. The year counts from 1900 with at least two digits,
// so WinCIM writes 2026 as 126 (23:039C). Reading takes two digits below 80 as 20xx, too.
std::string write_dates(const DosDate* first, const DosDate* last);
bool read_dates(const std::string& text, DosDate& first, DosDate& last);

struct SearchRequest {
    uint8_t most = 10;     // messages in one answer. WinCIM asks again until an answer is empty.
    uint16_t after = 0;    // the last number it knows
    uint8_t fields = 0x1C; // Summary::Fields that the answer shall have; WinCIM asks for these
    std::vector<SearchTerm> terms{SearchTerm{}};
};

struct Summary {
    enum Fields : uint8_t { kId = 0x01, kSent = 0x02, kSize = 0x04, kAttributes = 0x08, kPostageDue = 0x10 };
    uint16_t number = 0;
    std::string subject;
    std::string sender; // the name
    std::string id;     // our reading: like the first field of a header
    DosTimestamp sent;
    uint32_t size = 0;
    Attributes attributes;
    uint32_t postage_due = 0; // in cents
};

struct SearchReply {
    uint8_t fields = 0x1C;
    std::vector<Summary> messages;
};

// ---- 0x23 and 0x24: a message without its contents ----
struct HeaderRequest {
    uint16_t number = 0;
    uint16_t fields = 0x3F7; // what WinCIM asks for: all but the options, which the list has
};

struct Content {
    uint8_t number = 0; // to ask for it, counted from 1
    uint32_t size = 0;
    std::string description; // "Additional information" of an attachment
    std::string file_name;
    uint8_t type = kAsShown;
    uint32_t extra = 0; // WinCIM ignores it.
};

struct Header {
    enum Fields : uint16_t {
        kId = 0x001, kSent = 0x002, kSenderAddress = 0x004, kAttributes = 0x008, kTo = 0x010, kCopies = 0x020,
        kInReplyTo = 0x040, kContents = 0x080, kTotals = 0x100, kExpires = 0x200,
    };
    uint16_t fields = 0;
    std::string id; // WinCIM keeps it and names it in a reply.
    DosTimestamp sent;
    std::string sender_address;
    Attributes attributes;
    uint16_t to_total = 0, copy_total = 0; // More than the lists have? Then 0x2E brings the rest.
    std::vector<Party> to, copies;
    std::string in_reply_to;
    DosTimestamp expires; // All zero when the message does not expire
    std::vector<Content> contents;
};

// ---- 0x2E and 0x2F: more recipients of a message ----
struct RecipientsRequest {
    uint16_t number = 0;
    uint16_t first_to = 0;   // counted from 1
    uint8_t most_to = 0;
    uint16_t first_copy = 0;
    uint8_t most_copies = 0;
};

struct RecipientsReply {
    std::vector<Party> to, copies;
};

// ---- 0x27 and 0x31: the bytes of a content ----
// 0x27 brings one piece. After 0x31 the host sends pieces until the end, which is what WinCIM
// does when it copies a message into the In-Basket.
struct ReadRequest {
    uint16_t number = 0;
    uint8_t content = 0;   // from the header
    uint32_t position = 1; // of the first byte, counted from 1; 0 means the same. 24 bits
    uint16_t length = 1000; // of a piece, at most
    bool all = false;      // 0x31
};

// ---- 0x28, 0x30 and 0x2D: announce a message ----
struct SendHeader {
    std::string subject;
    std::string sender; // the name
    bool has_release = false, has_expiry = false;
    DosTimestamp release, expiry;
    std::string in_reply_to; // the id of another message
    std::vector<Recipient> recipients;
    // All recipients. The message itself has room for 16; others follow in 0x30.
    uint16_t total = 0;
    std::vector<Content> contents; // Only size, type and extra travel here.
};
constexpr size_t kRecipientsAtOnce = 16;

struct SendReply {
    uint32_t surcharge = 0; // in cents. WinCIM asks the sender whether that is all right.
    struct Problem {
        uint16_t recipient; // counted from 1
        uint8_t reason;
    };
    // WinCIM shows these recipients as incorrect and sends nothing.
    std::vector<Problem> problems;
};

// ---- 0x29: a content; the host answers SUCCESS, then the pieces follow and the end ----
struct ContentStart {
    uint8_t number = 1;
    std::string description;
    std::string file_name;
};

// ---- 0x25 and 0x26: did it work? WinCIM 2.0.1 never asks that. ----
struct Confirmation {
    Stamp stamp; // Our reading: `first` is zero when the message was accepted.
    std::string text;
};

// ---- 0x2B and 0x2C: what shall become of messages ----
struct Disposition {
    enum Action : uint8_t { kKeepUntil = 2, kDelete = 4 };
    uint8_t action = kDelete;
    uint16_t number = 0;
    DosTimestamp until; // Only for kKeepUntil
};

// Only the messages for which it failed are listed. WinCIM complains when there is one.
struct DispositionFailure {
    uint16_t number = 0;
    uint8_t reason = 0;
};

// Each function writes or reads a whole HMI message. Reading fails when a field is missing or
// something is left over.
using Bytes = std::vector<uint8_t>;
using Dispositions = std::vector<Disposition>;
using DispositionFailures = std::vector<DispositionFailure>;
Bytes encode(const ConfigRequest&, HmiText);
Bytes encode(const Config&, HmiText);
Bytes encode(const SearchRequest&, HmiText);
Bytes encode(const SearchReply&, HmiText);
Bytes encode(const HeaderRequest&, HmiText);
Bytes encode(const Header&, HmiText);
Bytes encode(const RecipientsRequest&, HmiText);
Bytes encode(const RecipientsReply&, HmiText);
Bytes encode(const ReadRequest&, HmiText);
Bytes encode(const SendHeader&, HmiText); // with the first 16 recipients
Bytes encode_recipients(const SendHeader&, size_t from, HmiText); // 0x30, the next 16
Bytes encode(const SendReply&, HmiText);
Bytes encode(const ContentStart&, HmiText);
Bytes encode(const Confirmation&, HmiText);
Bytes encode(const Dispositions&, HmiText);
Bytes encode(const DispositionFailures&, HmiText);
Bytes encode_confirmation_request();

bool decode(const Bytes&, HmiText, ConfigRequest&);
bool decode(const Bytes&, HmiText, Config&);
bool decode(const Bytes&, HmiText, SearchRequest&);
bool decode(const Bytes&, HmiText, SearchReply&);
bool decode(const Bytes&, HmiText, HeaderRequest&);
bool decode(const Bytes&, HmiText, Header&);
bool decode(const Bytes&, HmiText, RecipientsRequest&);
bool decode(const Bytes&, HmiText, RecipientsReply&);
bool decode(const Bytes&, HmiText, ReadRequest&);
bool decode(const Bytes&, HmiText, SendHeader&);
bool decode_recipients(const Bytes&, HmiText, std::vector<Recipient>&); // adds them
bool decode(const Bytes&, HmiText, SendReply&);
bool decode(const Bytes&, HmiText, ContentStart&);
bool decode(const Bytes&, HmiText, Confirmation&);
bool decode(const Bytes&, HmiText, Dispositions&);
bool decode(const Bytes&, HmiText, DispositionFailures&);

// Pieces of a content travel in DATA messages, in both directions. `request` is the 0x27, 0x29 or
// 0x31 they belong to. DATA with nothing in it is the end; an empty piece of text is something else.
Bytes encode_data(uint8_t request, uint8_t type, const std::string& piece, HmiText);
Bytes encode_end(uint8_t request);
Bytes encode_abort(uint8_t request); // Whoever receives the pieces or sends them has changed his mind.
enum class Data { Unreadable, Piece, End };
Data decode_data(const Bytes&, uint8_t request, uint8_t type, HmiText, std::string& piece);

} // namespace mail
} // namespace cis
