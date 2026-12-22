#include "cis_protocols.h"

namespace cis {

// Read from seg28 of CCTC230.DLL and CCT240C.DLL (HMISIXBITTOASCII, HMIASCIITOSIXBIT and the
// 256-byte table of character classes that both libraries share).
//
// A symbol is a character from ' ' to '_' stored as six bits (character - 0x20). Four symbols
// fill three bytes, the first one in the lowest bits. Symbol zero ends the string, and the bytes
// after the one that holds it are not sent. Letters are lower case unless something says
// otherwise:
//   $      a space                      %      a line feed
//   ^x     one capital letter, or a character that has no symbol of its own
//   \x     from this letter on the other case, or a Latin-1 character
//   #x     a control character, or a Latin-1 character
//   #@x    a character from 0x80 to 0xA0

namespace {

class SymbolWriter {
public:
    void put(uint8_t symbol) {
        if (symbol > 0x5F) symbol = static_cast<uint8_t>(symbol - 0x20);
        bits_ |= static_cast<uint32_t>(symbol - 0x20) << count_;
        count_ += 6;
        if (count_ == 24) flush();
    }
    std::vector<uint8_t> finish() {
        put(' ');
        flush();
        return std::move(out_);
    }
private:
    void flush() {
        // As many bytes as there are symbols, but never more than three
        for (int i = 0; i < count_ / 6 && i < 3; ++i) out_.push_back(static_cast<uint8_t>(bits_ >> (8 * i)));
        bits_ = 0;
        count_ = 0;
    }
    std::vector<uint8_t> out_;
    uint32_t bits_ = 0;
    int count_ = 0;
};

bool capital(uint8_t c) { return c >= 'A' && c <= 'Z'; }

} // namespace

std::vector<uint8_t> sixbit_encode(const std::string& text, bool latin1) {
    SymbolWriter out;
    bool capitals = false; // Letters are capitals until told otherwise
    uint8_t held = 0;      // One capital letter: the next character decides how it is written

    for (size_t i = 0; i <= text.size(); ++i) {
        uint8_t c = i < text.size() ? static_cast<uint8_t>(text[i]) : 0;
        if (!latin1) c &= 0x7F;

        if (held) {
            // Two capitals in a row switch the case; a single one is marked on its own.
            capitals = capital(c);
            out.put(capitals ? '\\' : '^');
            out.put(held);
            held = 0;
        }
        if (!c) break;

        auto pair = [&](char mark, int symbol) {
            out.put(static_cast<uint8_t>(mark));
            out.put(static_cast<uint8_t>(symbol));
        };
        if (capital(c)) {
            if (capitals) out.put(c);
            else held = c;
        } else if (c >= 'a' && c <= 'z') {
            if (capitals) out.put('\\');
            capitals = false;
            out.put(c);
        }
        else if (c == '\n') out.put('%');
        else if (c == ' ') out.put('$');
        else if (c < 0x20) pair('#', c + 0x40);
        else if (c >= '#' && c <= '%') pair('^', c + 9);
        else if (c == '\\' || c == '^') pair('^', c - 0x20);
        else if (c == '`' || (c >= '{' && c <= '~')) pair('^', c - 0x20);
        else if (c < 0x7F) out.put(c);
        else if (c == 0x7F) pair('#', '?');
        else if (c < 0xA0) { out.put('#'); pair('@', c - 0x40); }
        else if (c == 0xA0) { out.put('#'); pair('@', '?'); }
        else if (c <= 0xAB) pair('^', c - 0x80);
        else if (c == 0xAC) pair('\\', '[');
        else if (c == 0xAD) pair('^', '=');
        else if (c == 0xAE) pair('\\', '\\');
        else if (c <= 0xBB) pair('^', c - 0x80);
        else if (c <= 0xBE) pair('\\', c - 0x5F);
        else if (c == 0xBF) pair('^', '?');
        else if (c == 0xC0) pair('\\', '@');
        else if (c <= 0xDF) pair('\\', c - 0xA0);
        else if (c == 0xE0) pair('^', '_');
        else if (c <= 0xFE) pair('#', c - 0xC0);
        else pair('#', 'J');
    }
    if (capitals) out.put('\\');
    return out.finish();
}

bool sixbit_decode(const uint8_t* data, size_t len, std::string& text, size_t& used) {
    enum class Mark { None, Backslash, Number, Caret, NumberAt };
    Mark mark = Mark::None;
    bool capitals = false;
    text.clear();

    for (size_t at = 0; at < len; at += 3) {
        uint32_t bits = data[at];
        for (int i = 0; i < 4; ++i) {
            // The first symbol lies in one byte, the others reach into the next one.
            const size_t needed = at + (i < 3 ? static_cast<size_t>(i) : 2) + 1;
            if (needed > len) return false;
            if (i == 1 || i == 2) bits |= static_cast<uint32_t>(data[needed - 1]) << (8 * i);
            const uint8_t s = static_cast<uint8_t>(((bits >> (6 * i)) & 0x3F) + 0x20);
            if (s == ' ') {
                used = needed;
                return true;
            }
            auto add = [&](int c) { text.push_back(static_cast<char>(static_cast<uint8_t>(c))); };
            const Mark before = mark;
            mark = Mark::None;
            switch (before) {
            case Mark::None:
                if (s == '\\') mark = Mark::Backslash;
                else if (s == '#') mark = Mark::Number;
                else if (s == '^') mark = Mark::Caret;
                else if (s == '$') add(' ');
                else if (s == '%') add('\n');
                else add(capital(s) && !capitals ? s + 0x20 : s);
                break;
            case Mark::Backslash:
                if (s <= '?') add(s - 0x60);
                else if (s == '@') add(0xC0);
                else if (capital(s)) {
                    capitals = !capitals;
                    add(capitals ? s : s + 0x20);
                }
                else if (s == '[') add(0xAC);
                else if (s == '\\') add(0xAE);
                else add(s + 0x5F);
                break;
            case Mark::Number:
                if (s == '@') mark = Mark::NumberAt;
                else if (s == '?') add(0x7F);
                else if (s == 'J') add(0xFF);
                else add(s - 0x40);
                break;
            case Mark::Caret:
                if (s <= '+') add(s + 0x80);
                else if (s <= '.') add(s - 9);
                else if (s <= ';') add(s + 0x80);
                else if (s == '<') add('\\');
                else if (s == '=') add(0xAD);
                else if (s == '>') add('^');
                else if (s == '?') add(0xBF);
                else if (s == '@') add('`');
                else if (capital(s)) add(s);
                else if (s <= '^') add(s + 0x20);
                else add(0xE0);
                break;
            case Mark::NumberAt:
                if (s == '?') add(0xA0);
                else if (s >= '@') add(s + 0x40);
                break;
            }
        }
    }
    return false;
}

} // namespace cis
