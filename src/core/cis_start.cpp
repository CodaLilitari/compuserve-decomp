#include "cis_start.h"
#include <algorithm>

namespace cis {

namespace {

// Decimal numbers with one separator between them, nothing else. Values up to 65535.
bool read_numbers(const std::string& text, char separator, std::vector<unsigned>& out) {
    out.clear();
    if (text.empty()) return true;
    out.push_back(0);
    bool digits = false;
    for (char c : text) {
        if (c == separator) {
            if (!digits || out.size() >= 256) return false;
            out.push_back(0);
            digits = false;
        }
        else if (c >= '0' && c <= '9') {
            out.back() = out.back() * 10 + static_cast<unsigned>(c - '0');
            if (out.back() > 0xFFFF) return false;
            digits = true;
        }
        else return false;
    }
    return digits;
}

} // namespace

HmiText ProtocolStart::text() const {
    if (strings & 1) return HmiText::ZeroEnded;
    return strings & 2 ? HmiText::SixbitLatin1 : HmiText::Sixbit;
}

std::string format_protocol_start(const ProtocolStart& s) {
    std::string line = "#";
    for (unsigned value : {s.protocol, s.version, s.transport, s.level, s.strings, s.characters})
        line += (line.size() > 1 ? "," : "") + std::to_string(value);
    line += ";";
    return line + std::to_string(esci_checksum(line)) + "\r";
}

bool parse_protocol_start(const std::string& line, ProtocolStart& out) {
    const size_t semicolon = line.find(';');
    if (line.empty() || line[0] != '#' || semicolon == std::string::npos) return false;
    std::vector<unsigned> values, sum;
    if (!read_numbers(line.substr(1, semicolon - 1), ',', values) || values.size() != 6) return false;
    if (!read_numbers(line.substr(semicolon + 1), ',', sum) || sum.size() != 1) return false;
    if (sum[0] != esci_checksum(line.substr(0, semicolon + 1))) return false;
    if (std::any_of(values.begin(), values.end(), [](unsigned v) { return v > 0xFF; })) return false;
    uint8_t* const fields[] = {&out.protocol, &out.version, &out.transport, &out.level, &out.strings, &out.characters};
    for (size_t i = 0; i < values.size(); ++i) *fields[i] = static_cast<uint8_t>(values[i]);
    return true;
}

std::string format_protocol_list(const std::vector<Capability>& known, unsigned wanted) {
    std::string line = "#";
    for (const auto& c : known)
        if (!wanted || c.id == wanted) line += (line.size() > 1 ? "," : "") + std::to_string(c.id);
    return line + "\r";
}

bool parse_protocol_list(const std::string& line, std::vector<uint8_t>& out) {
    std::vector<unsigned> values;
    if (line.empty() || line[0] != '#' || !read_numbers(line.substr(1), ',', values)) return false;
    out.clear();
    for (unsigned v : values)
        if (v <= 0xFF) out.push_back(static_cast<uint8_t>(v));
    return true;
}

bool parse_identification(const std::string& line, std::string& out) {
    // The sum follows without a separator, and the identification may itself end with a digit.
    for (size_t digits = 1; digits <= 5 && digits < line.size(); ++digits) {
        const std::string name = line.substr(0, line.size() - digits);
        std::vector<unsigned> sum;
        if (!read_numbers(line.substr(name.size()), ',', sum)) return false;
        if (sum[0] == esci_checksum(name) && line[name.size()] != '0') {
            out = name;
            return true;
        }
    }
    return false;
}

TerminalStart::TerminalStart(std::string identification, std::vector<Capability> known, uint8_t strings)
    : identification_(std::move(identification)), known_(std::move(known)), strings_(strings) {}

std::string TerminalStart::receive(uint8_t character) {
    const char c = static_cast<char>(character & 0x7F);
    switch (reading_) {
    case Reading::Text:
        if (c == '\x1b') reading_ = Reading::Escape;
        else if (c == static_cast<char>(kBPlusENQ)) return "\x10++\x10" "0";
        else if ((c >= ' ' && c < '\x7f') || c == '\n') {
            text_.push_back(c);
            if (text_.size() > 4000) text_.erase(0, 2000);
        }
        return {};
    case Reading::Escape:
        reading_ = c == '[' ? Reading::Bracket : Reading::Text;
        return c == 'I' ? format_esci_response(identification_) : std::string();
    case Reading::Bracket:
        reading_ = c == '>' ? Reading::Numbers : Reading::Text;
        numbers_.assign(1, 0);
        return {};
    case Reading::Numbers:
        if (c >= '0' && c <= '9') {
            numbers_.back() = std::min(numbers_.back() * 10 + static_cast<unsigned>(c - '0'), 0xFFFFu);
            return {};
        }
        if (c == ';' && numbers_.size() < 255) {
            numbers_.push_back(0);
            return {};
        }
        return finish(c);
    case Reading::Answer:
        if (c == '\x06') reading_ = Reading::Started;
        else if (c == static_cast<char>(kBPlusNAK)) reading_ = Reading::Text;
        else if (c == '\x1b') reading_ = Reading::Escape;
        return {};
    case Reading::Started:
    case Reading::Refused:
        break;
    }
    return {};
}

std::string TerminalStart::finish(char letter) {
    reading_ = Reading::Text;
    if (letter == 'q' && numbers_.size() == 1) return format_protocol_list(known_, numbers_[0]);
    if (letter != 'p' || numbers_.size() > 2) return {};
    const unsigned wanted = numbers_[0];
    const auto found = std::find_if(known_.begin(), known_.end(), [&](const Capability& k) { return k.id == wanted; });
    if (numbers_.size() != 2 || numbers_[1] != wanted || found == known_.end()) {
        reading_ = Reading::Refused;
        return {};
    }
    protocol_.protocol = found->id;
    protocol_.version = found->version;
    protocol_.strings = strings_;
    reading_ = Reading::Answer;
    return format_protocol_start(protocol_);
}

} // namespace cis
