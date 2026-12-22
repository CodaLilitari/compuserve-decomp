// Feeds arbitrary bytes to everything that reads what a host, a terminal or a file supplies.
// clang++ -std=c++17 -g -O1 -fsanitize=fuzzer,address,undefined -Iinclude tests/fuzz_cis.cpp src/core/*.cpp
#include "cis_link.h"
#include "cis_mail.h"
#include "cis_start.h"

#include <cstdlib>
#include <string>

using Bytes = std::vector<uint8_t>;
using namespace cis;

static void must(bool holds) { if (!holds) std::abort(); }

// What can be read must come out the same when it is written and read again.
template <class T> static void mail_round_trip(const Bytes& bytes, HmiText text) {
    T first{}, second{};
    if (!mail::decode(bytes, text, first)) return;
    const Bytes written = mail::encode(first, text);
    must(mail::decode(written, text, second));
    must(mail::encode(second, text) == written);
}

static void links(const uint8_t* data, size_t size) {
    // One end is ready for data, the other one is not.
    for (bool ready : {false, true})
        for (auto side : {BPlusLink::Side::Host, BPlusLink::Side::Terminal}) {
            BPlusLink link(side), partner(side == BPlusLink::Side::Host ? BPlusLink::Side::Terminal : BPlusLink::Side::Host);
            link.start(0);
            partner.start(0);
            for (int i = 0; ready && i < 6; ++i) {
                const Bytes a = link.take_output(), b = partner.take_output();
                partner.receive(a.data(), a.size(), 0);
                link.receive(b.data(), b.size(), 0);
            }
            must(link.ready() == ready);
            link.send(Bytes(3000, 7), 0);
            link.receive(data, size, 0);
            link.check_time(31000);
            Bytes message;
            while (link.next_message(message)) must(message.size() <= size);
            must(link.take_output().size() < 60000 + 8 * size);
        }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 1) return 0;
    const uint8_t kind = data[0];
    ++data;
    --size;
    const Bytes bytes(data, data + size);
    const std::string text(bytes.begin(), bytes.end());
    switch (kind % 6) {
    case 0: {
        std::string s, again;
        size_t used = 0, used_again = 0;
        if (sixbit_decode(data, size, s, used)) {
            must(used <= size);
            const Bytes packed = sixbit_encode(s.substr(0, s.find('\0')), true);
            must(sixbit_decode(packed.data(), packed.size(), again, used_again) && used_again == packed.size());
            must(again == s.substr(0, s.find('\0')));
        }
        break;
    }
    case 1:
        for (auto mode : {HmiText::ZeroEnded, HmiText::Sixbit, HmiText::SixbitLatin1}) {
            mail_round_trip<mail::ConfigRequest>(bytes, mode);
            mail_round_trip<mail::Config>(bytes, mode);
            mail_round_trip<mail::SearchRequest>(bytes, mode);
            mail_round_trip<mail::SearchReply>(bytes, mode);
            mail_round_trip<mail::HeaderRequest>(bytes, mode);
            mail_round_trip<mail::Header>(bytes, mode);
            mail_round_trip<mail::RecipientsRequest>(bytes, mode);
            mail_round_trip<mail::RecipientsReply>(bytes, mode);
            mail_round_trip<mail::ReadRequest>(bytes, mode);
            mail_round_trip<mail::SendReply>(bytes, mode);
            mail_round_trip<mail::ContentStart>(bytes, mode);
            mail_round_trip<mail::Confirmation>(bytes, mode);
            mail_round_trip<mail::Dispositions>(bytes, mode);
            mail_round_trip<mail::DispositionFailures>(bytes, mode);
            // Whoever announces more recipients than follow keeps only those that are there.
            mail::SendHeader header, again;
            if (mail::decode(bytes, mode, header)) must(mail::decode(mail::encode(header, mode), mode, again));
            std::vector<mail::Recipient> recipients;
            must(mail::decode_recipients(bytes, mode, recipients) || recipients.empty());
            Welcome welcome, welcome_again;
            if (decode(bytes, mode, welcome)) must(decode(encode(welcome, mode), mode, welcome_again));
            std::string piece;
            for (uint8_t type : {mail::kAsShown, mail::kBinary}) mail::decode_data(bytes, pti::EMP_READ_CONTENTS, type, mode, piece);
        }
        for (uint8_t type : {mail::kAsShown, mail::kReformattable, mail::kTextFile}) {
            // Text that was read once stays the same.
            const std::string lines = mail::read_text(type, text);
            must(lines.size() <= size);
            must(type != mail::kReformattable || mail::read_text(type, mail::write_text(type, lines)) == lines);
        }
        break;
    case 2:
        links(data, size);
        break;
    case 3: {
        TerminalStart start("#A", {{1, 3}, {2, 4}});
        for (uint8_t c : bytes) must(start.receive(c).size() < 100);
        must(start.text().size() <= 4000);
        ProtocolStart line, again;
        if (parse_protocol_start(text, line)) {
            const std::string written = format_protocol_start(line);
            must(parse_protocol_start(written.substr(0, written.size() - 1), again) && format_protocol_start(again) == written);
        }
        std::vector<uint8_t> list;
        std::string id;
        parse_protocol_list(text, list);
        parse_identification(text, id);
        uint8_t protocol = 0;
        must(!decode_invoke(bytes, protocol) || protocol > 1);
        break;
    }
    case 4: {
        ImageRGBA image;
        if (gif_decode(data, size, image)) must(image.rgba.size() == size_t(image.width) * image.height * 4);
        if (rle_decode(data, size, image)) must(image.rgba.size() == size_t(image.width) * image.height * 4);
        break;
    }
    case 5: {
        CabinetFile cabinet, cabinet_again;
        if (cabinet_parse(data, size, cabinet)) {
            const Bytes written = cabinet_serialize(cabinet);
            must(cabinet_parse(written.data(), written.size(), cabinet_again) && cabinet_serialize(cabinet_again) == written);
        }
        std::vector<FavoriteEntry> favorites;
        if (favorites_parse(data, size, favorites)) {
            const Bytes written = favorites_serialize(favorites);
            must(written.size() <= size && std::equal(written.begin(), written.end(), data));
        }
        std::vector<std::string> quotes;
        if (quotes_parse(data, size, quotes)) {
            const Bytes written = quotes_serialize(quotes);
            must(written.size() <= size && std::equal(written.begin(), written.end(), data));
        }
        for (auto mode : {ChecksumMode::ClassicB8Bit, ChecksumMode::Crc16CcittMsb, ChecksumMode::Crc16CcittRefl}) {
            BPlusFrame frame;
            size_t consumed = 0;
            if (bplus_decode_frame(data, size, frame, &consumed, mode)) must(consumed <= size);
        }
        con_decrypt(text);
        break;
    }
    }
    return 0;
}
