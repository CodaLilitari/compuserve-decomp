#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

namespace cis {

// ============================================================================
// 1. Credential Obfuscation & ESC-I Checksum (CCTC230.DLL seg20)
// ============================================================================
std::string con_encrypt(const std::string& plaintext);
std::string con_decrypt(const std::string& hex_cipher);
uint16_t esci_checksum(const std::string& id_string);
std::string format_esci_response(const std::string& id_string);

// ============================================================================
// 2. HMI SIXBIT packed text (seg28 of CCTC230.DLL and CCT240C.DLL)
// ============================================================================
// One string, up to its first NUL, followed by a zero symbol. The result says itself where it
// ends. Without `latin1` only seven bits of a character survive, as in the original.
std::vector<uint8_t> sixbit_encode(const std::string& text, bool latin1 = false);
// Reads one string and tells how many bytes it took. False when the end is missing.
bool sixbit_decode(const uint8_t* data, size_t len, std::string& text, size_t& used);

// ============================================================================
// 3. CompuServe B / Quick-B / B+ Transport Layer (CCTC230.DLL seg14/15/46)
// ============================================================================
constexpr uint8_t kBPlusETX = 0x03;
constexpr uint8_t kBPlusENQ = 0x05;
constexpr uint8_t kBPlusDLE = 0x10;
constexpr uint8_t kBPlusXON = 0x11;
constexpr uint8_t kBPlusXOFF = 0x13;
constexpr uint8_t kBPlusNAK = 0x15;
constexpr uint8_t kBPlusRS  = 0x1E; // Follows every packet and every answer in mode 2

enum class ChecksumMode : uint8_t {
    ClassicB8Bit   = 0, // seg15:0084, seed 0x0000
    Crc16CcittMsb  = 1, // seg15:0106, seed 0xFFFF, poly 0x1021 (seg46:0044)
    Crc16CcittRefl = 2, // seg15:0184, seed 0xFFFF, poly 0x8408 (seg46:0244)
};

uint8_t  bplus_checksum8(const uint8_t* data, size_t len, uint8_t seed = 0x00);
uint16_t bplus_crc16_msb(const uint8_t* data, size_t len, uint16_t seed = 0xFFFF);
uint16_t bplus_crc16_refl(const uint8_t* data, size_t len, uint16_t seed = 0xFFFF);

struct BPlusFrame {
    uint8_t seq = 0;               // 0..9 ('0'..'9' on wire)
    std::vector<uint8_t> payload;  // unquoted payload bytes
    ChecksumMode mode = ChecksumMode::Crc16CcittMsb;
};

std::vector<uint8_t> bplus_make_enq_response(uint8_t seq = 0, bool extended = true);
std::vector<uint8_t> bplus_make_ack(uint8_t seq, ChecksumMode mode = ChecksumMode::Crc16CcittMsb);
std::vector<uint8_t> bplus_encode_frame(const BPlusFrame& frame);
bool bplus_decode_frame(const uint8_t* wire, size_t len, BPlusFrame& out, size_t* consumed = nullptr, ChecksumMode mode = ChecksumMode::Crc16CcittMsb);

// ============================================================================
// 4. Host-Micro Interface (HMI) Binary Protocol (CCTC230/CCT240C)
// ============================================================================
enum class CapId : uint8_t {
    Core = 0x00,
    DAP  = 0x01, // Display / Directory Application Protocol
    EMP  = 0x02, // Electronic Mail Protocol (EasyPlex)
    FAP  = 0x03, // Forum Application Protocol
    NSP  = 0x06, // News Service Protocol
    DPP  = 0x0A, // Dialog Page Protocol
};

namespace pti {
    // Common HMI PTIs (CCTC230.DLL seg26)
    constexpr uint8_t SUCCESS          = 0x01;
    constexpr uint8_t FAILURE          = 0x02;
    constexpr uint8_t TERMINATE        = 0x03;
    constexpr uint8_t DATA             = 0x04; // BYTE request, then a piece; nothing behind it is the end
    constexpr uint8_t ABORT_DATA       = 0x05; // BYTE request: stop sending, or forget what was sent
    constexpr uint8_t SHUTDOWN         = 0x06; // The host is about to end the session
    constexpr uint8_t TERMINATE_ABORT  = 0x07;
    constexpr uint8_t CAP_VERSION      = 0x08; // BYTE cap; answered with 0x08 and BYTE version
    constexpr uint8_t INVOKE           = 0x09; // The host goes on in another protocol, see cis_start.h
    constexpr uint8_t INVOKE_RESPONSE  = 0x0A;
    constexpr uint8_t RESUME_PROTOCOL  = 0x0B; // Back to the protocol in the first byte; answered with SUCCESS
    constexpr uint8_t GET_QUOTES       = 0x0D;
    constexpr uint8_t RESYNC           = 0x0F; // Drop what is under way; everything before its SUCCESS is old
    constexpr uint8_t TEST             = 0x11;
    constexpr uint8_t GET_WEATHER      = 0x12;
    constexpr uint8_t GET_TICKERS      = 0x18;
    constexpr uint8_t MD_SEARCH        = 0x1A;
    constexpr uint8_t NOTICE           = 0x1C; // From the host: BYTE kind, STRING for the user
    constexpr uint8_t PROMPT_RESPONSE  = 0x1E;

    // DAP (CAP 0x01)
    constexpr uint8_t DAP_GET_CONFIG       = 0x20;
    constexpr uint8_t DAP_CONFIG_REPLY     = 0x21;
    constexpr uint8_t DAP_GET_PAGE         = 0x24;
    constexpr uint8_t DAP_GET_PAGE_REL     = 0x25;
    constexpr uint8_t DAP_GET_PAGE_COND    = 0x26;
    constexpr uint8_t DAP_ARTICLE_READ     = 0x2A;
    constexpr uint8_t DAP_TOPIC_FIND       = 0x2C;
    constexpr uint8_t DAP_RECEIVE_FILE_OFF = 0x2F;
    constexpr uint8_t DAP_GET_EXPAND_MENU  = 0x34;

    // EMP (CAP 0x02). Requests, and below 0x20 the common answers; see cis_mail.h.
    constexpr uint8_t EMP_GET_CONFIG         = 0x20;
    constexpr uint8_t EMP_SEARCH_MSG         = 0x21;
    constexpr uint8_t EMP_SEARCH_REPLY       = 0x22;
    constexpr uint8_t EMP_GET_MSG_HEADER     = 0x23;
    constexpr uint8_t EMP_HEADER_REPLY       = 0x24;
    constexpr uint8_t EMP_GET_CONFIRMATION   = 0x25;
    constexpr uint8_t EMP_CONFIRMATION_REPLY = 0x26;
    constexpr uint8_t EMP_READ_CONTENTS      = 0x27;
    constexpr uint8_t EMP_SEND_HEADER        = 0x28;
    constexpr uint8_t EMP_SEND_CONTENTS      = 0x29;
    constexpr uint8_t EMP_CONFIG_REPLY       = 0x2A;
    constexpr uint8_t EMP_DISPOSITION        = 0x2B;
    constexpr uint8_t EMP_DISPOSITION_REPLY  = 0x2C;
    constexpr uint8_t EMP_SEND_REPLY         = 0x2D;
    constexpr uint8_t EMP_READ_RECIPIENTS    = 0x2E;
    constexpr uint8_t EMP_RECIPIENTS_REPLY   = 0x2F;
    constexpr uint8_t EMP_SEND_RECIPIENTS    = 0x30;
    constexpr uint8_t EMP_RECEIVE_CONTENTS   = 0x31;

    // FAP (CAP 0x03)
    constexpr uint8_t FAP_READ_CONFIG      = 0x20;
    constexpr uint8_t FAP_GET_BULLETIN     = 0x24;
    constexpr uint8_t FAP_MSG_BODY_READ    = 0x2B;
    constexpr uint8_t FAP_READ_REPLIES     = 0x2C;
    constexpr uint8_t FAP_READ_MSG_HEADERS = 0x44;
    constexpr uint8_t FAP_POST_MSG         = 0x46;
    constexpr uint8_t FAP_FIND_FILE        = 0x87;

    // NSP (CAP 0x06)
    constexpr uint8_t NSP_GET_CONFIG       = 0x20;
    constexpr uint8_t NSP_GET_WIRE_INFO    = 0x23;
    constexpr uint8_t NSP_FOLDER_OVERVIEW  = 0x25;
    constexpr uint8_t NSP_READ_STORY_HDR   = 0x2A;
    constexpr uint8_t NSP_READ_STORY       = 0x2D;

    // DPP (CAP 0x0A)
    constexpr uint8_t DPP_INTERACT_RESP    = 0x26;
    constexpr uint8_t DPP_EXPAND_LIST_OFF  = 0x28;
    constexpr uint8_t DPP_SEND_EDIT        = 0x2A;

    // RTC (CB Simulator / Forum Conferencing, parent CAP)
    constexpr uint8_t RTC_GET_CONFIG       = 0xE6;
    constexpr uint8_t RTC_SET_NICKNAME     = 0xE8;
    constexpr uint8_t RTC_LEAVE_GROUP      = 0xEA;
    constexpr uint8_t RTC_JOIN_GROUP       = 0xEB;
    constexpr uint8_t RTC_SEND_TO_ROOM     = 0xF6;
    constexpr uint8_t RTC_SEND_TO_GROUP    = 0xF7;
    constexpr uint8_t RTC_SEND_TO_USER     = 0xF8;
    constexpr uint8_t RTC_ENABLE_EVENTS    = 0xF9;
    constexpr uint8_t RTC_LISTEN           = 0xFB;
} // namespace pti

struct DosDate {
    uint16_t year = 1995; // 1980..2107
    uint8_t month = 1;    // 1..12
    uint8_t day = 1;      // 1..31
};

struct DosTimestamp {
    DosDate date;
    uint8_t hour = 0;     // 0..23
    uint8_t minute = 0;   // 0..59
    uint8_t second = 0;   // 0..59 (2-second resolution)
};

// How strings travel. The terminal says which one it wants when the protocol starts.
enum class HmiText : uint8_t {
    ZeroEnded,    // the bytes, then a zero
    Sixbit,       // packed, seven-bit characters
    SixbitLatin1, // packed, eight-bit characters
};

class HmiPacketWriter {
public:
    HmiPacketWriter(uint8_t cap_id, uint8_t pti_code, HmiText text = HmiText::ZeroEnded);
    void put_byte(uint8_t v);
    void put_word(uint16_t v);
    void put_long(uint32_t v);
    void put_xcount(uint16_t v);
    void put_count24(uint32_t v);
    void put_date(const DosDate& d);
    void put_timestamp4(const DosTimestamp& ts);
    void put_string(const std::string& s); // Up to the first NUL
    void put_bytes(const uint8_t* data, size_t len);
    const std::vector<uint8_t>& bytes() const { return buf_; }
private:
    std::vector<uint8_t> buf_;
    HmiText text_;
};

class HmiPacketReader {
public:
    HmiPacketReader(const uint8_t* data, size_t len, HmiText text = HmiText::ZeroEnded);
    bool valid() const { return valid_; }
    uint8_t cap_id() const { return cap_id_; }
    uint8_t pti() const { return pti_; }
    size_t remaining() const { return pos_ <= len_ ? (len_ - pos_) : 0; }
    bool get_byte(uint8_t& out);
    bool get_word(uint16_t& out);
    bool get_long(uint32_t& out);
    bool get_xcount(uint16_t& out);
    bool get_count24(uint32_t& out);
    bool get_date(DosDate& out);
    bool get_timestamp4(DosTimestamp& out);
    bool get_string(std::string& out);
    bool get_bytes(std::vector<uint8_t>& out, size_t count);
private:
    const uint8_t* data_ = nullptr;
    size_t len_ = 0;
    size_t pos_ = 0;
    uint8_t cap_id_ = 0;
    uint8_t pti_ = 0;
    bool valid_ = false;
    HmiText text_;
};

// ============================================================================
// 5. CompuServe Graphics Codecs: RLE (VIDTEX) & GIF87a/89a
// ============================================================================
struct ImageRGBA {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba; // width * height * 4
};

// CompuServe RLE (ESC G M = 128x96, ESC G H = 256x192, ESC G N = end)
std::vector<uint8_t> rle_encode(const uint8_t* mono_pixels, int width, int height);
bool rle_decode(const uint8_t* data, size_t len, ImageRGBA& out);

// CompuServe GIF87a / GIF89a LZW decoder & minimal encoder
bool gif_decode(const uint8_t* data, size_t len, ImageRGBA& out);
std::vector<uint8_t> gif_encode_indexed(int width, int height, const uint8_t* indices, const uint8_t palette_rgb[256 * 3], int color_bits = 4);

// ============================================================================
// 6. Local WinCIM Binary Formats (CABINET.DAT, FAVORITE.DAT, QUOTES.DAT)
// ============================================================================
struct CabinetFolder {
    std::string name;     // up to 10 chars + NUL; empty in a deleted record
    std::string dir_name; // up to 10 chars + NUL
    std::array<uint8_t, 8> reserved{};
};

struct CabinetFile {
    uint32_t flags = 0;
    int32_t free_head = -1;
    std::vector<CabinetFolder> folders;
};

bool cabinet_parse(const uint8_t* data, size_t len, CabinetFile& out);
std::vector<uint8_t> cabinet_serialize(const CabinetFile& cab);

struct FavoriteEntry {
    uint8_t flags = 0;
    std::string title;
    uint16_t icon_id = 0;
    std::string service; // e.g. "CIS:HELP"
};

bool favorites_parse(const uint8_t* data, size_t len, std::vector<FavoriteEntry>& out);
std::vector<uint8_t> favorites_serialize(const std::vector<FavoriteEntry>& entries);

bool quotes_parse(const uint8_t* data, size_t len, std::vector<std::string>& out);
std::vector<uint8_t> quotes_serialize(const std::vector<std::string>& tickers);

} // namespace cis
