#include "cis_store.h"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <random>
#include <sstream>
#include <tuple>

namespace cis {

namespace fs = std::filesystem;

namespace {

constexpr unsigned kRounds = 60000;
constexpr const char* kMembersTitle = "CompuServe revival server, members 1";
constexpr const char* kItemTitle = "CompuServe revival server, message 1";

std::string hex(const std::string& bytes) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for (unsigned char c : bytes) {
        out.push_back(digits[c >> 4]);
        out.push_back(digits[c & 15]);
    }
    return out;
}

std::string from_hex(const std::string& text) {
    auto value = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    std::string out;
    if (text.size() % 2) return out;
    for (size_t i = 0; i < text.size(); i += 2) {
        const int a = value(text[i]), b = value(text[i + 1]);
        if (a < 0 || b < 0) return {};
        out.push_back(static_cast<char>(a << 4 | b));
    }
    return out;
}

// Values stand on one line each, so the few characters that would break a line are written out.
std::string escape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else out += c;
    }
    return out;
}

std::string unescape(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 == s.size()) out += s[i];
        else switch (s[++i]) {
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            default: out += s[i];
        }
    }
    return out;
}

std::vector<std::string> split(const std::string& line, char at) {
    std::vector<std::string> out(1);
    for (char c : line) {
        if (c == at) out.emplace_back();
        else out.back() += c;
    }
    return out;
}

bool read_number(const std::string& text, uint32_t most, uint32_t& out) {
    if (text.empty() || text.size() > 10) return false;
    uint64_t v = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + static_cast<uint64_t>(c - '0');
    }
    out = static_cast<uint32_t>(v);
    return v <= most;
}

// One line without control characters, not longer than `most`
std::string clean(const std::string& s, size_t most) {
    std::string out;
    for (char c : s)
        if (static_cast<unsigned char>(c) >= 0x20 && c != 0x7F && out.size() < most) out += c;
    return out;
}

bool write_file(const fs::path& path, const std::string& bytes) {
    fs::path part = path;
    part += ".new";
    {
        std::ofstream f(part, std::ios::binary | std::ios::trunc);
        f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        f.flush();
        if (!f) return false;
    }
    std::error_code problem;
    fs::rename(part, path, problem); // A crash leaves either the old file or the new one.
    return !problem;
}

bool read_file(const fs::path& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream all;
    all << f.rdbuf();
    out = all.str();
    return true;
}

std::string write_time(const DosTimestamp& t) {
    char out[40];
    std::snprintf(out, sizeof(out), "%04d-%02d-%02d %02d:%02d:%02d", t.date.year, t.date.month, t.date.day, t.hour,
                  t.minute, t.second);
    return out;
}

bool read_time(const std::string& text, DosTimestamp& out) {
    unsigned v[6];
    if (std::sscanf(text.c_str(), "%4u-%2u-%2u %2u:%2u:%2u", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
    out = {{static_cast<uint16_t>(v[0]), static_cast<uint8_t>(v[1]), static_cast<uint8_t>(v[2])},
           static_cast<uint8_t>(v[3]), static_cast<uint8_t>(v[4]), static_cast<uint8_t>(v[5])};
    return true;
}

bool visible(const MailItem& m, const DosTimestamp& now) {
    return !(m.has_release && earlier(now, m.release)) && !(m.has_expiry && !earlier(now, m.expiry));
}

std::string store_item(const MailItem& m) {
    std::ostringstream out;
    out << kItemTitle << "\nFrom\t" << m.sender.id << '\t' << escape(m.sender.name) << "\nSubject\t"
        << escape(m.subject) << "\nSent\t" << write_time(m.sent) << "\nAttributes\t" << m.attributes.word() << '\n';
    if (!m.id.empty()) out << "Id\t" << escape(m.id) << '\n';
    if (!m.in_reply_to.empty()) out << "Reply\t" << escape(m.in_reply_to) << '\n';
    if (m.has_release) out << "Release\t" << write_time(m.release) << '\n';
    if (m.has_expiry) out << "Expires\t" << write_time(m.expiry) << '\n';
    for (const auto& r : m.recipients)
        out << "To\t" << int{r.type} << '\t' << r.attributes.word() << '\t' << escape(r.party.address) << '\t'
            << escape(r.party.name) << '\n';
    for (const auto& p : m.parts)
        out << "Part\t" << int{p.type} << '\t' << p.bytes.size() << '\t' << escape(p.file_name) << '\t'
            << escape(p.description) << '\n';
    out << '\n';
    for (const auto& p : m.parts) out << p.bytes;
    return out.str();
}

bool load_item(const std::string& bytes, MailItem& m) {
    size_t at = 0;
    std::vector<uint32_t> sizes;
    bool sender = false, sent = false;
    for (int line_number = 0;; ++line_number) {
        const size_t end = bytes.find('\n', at);
        if (end == std::string::npos) return false;
        const std::string line = bytes.substr(at, end - at);
        at = end + 1;
        if (line_number == 0) {
            if (line != kItemTitle) return false;
            continue;
        }
        if (line.empty()) break;
        const auto f = split(line, '\t');
        uint32_t a = 0, b = 0;
        if (f[0] == "From" && f.size() == 3) {
            sender = normalize_member_id(f[1], m.sender.id);
            m.sender.name = unescape(f[2]);
        }
        else if (f[0] == "Subject" && f.size() == 2) m.subject = unescape(f[1]);
        else if (f[0] == "Attributes" && f.size() == 2) {
            if (!read_number(f[1], 0xFFFF, a)) return false;
            m.attributes = mail::Attributes::from(static_cast<uint16_t>(a));
        }
        else if (f[0] == "Sent" && f.size() == 2) {
            if (!(sent = read_time(f[1], m.sent))) return false;
        }
        else if (f[0] == "Id" && f.size() == 2) m.id = unescape(f[1]);
        else if (f[0] == "Reply" && f.size() == 2) m.in_reply_to = unescape(f[1]);
        else if (f[0] == "Release" && f.size() == 2) {
            if (!(m.has_release = read_time(f[1], m.release))) return false;
        }
        else if (f[0] == "Expires" && f.size() == 2) {
            if (!(m.has_expiry = read_time(f[1], m.expiry))) return false;
        }
        else if (f[0] == "To" && f.size() == 5) {
            if (!read_number(f[1], 0xFF, a) || !read_number(f[2], 0xFFFF, b)) return false;
            m.recipients.push_back({{unescape(f[4]), unescape(f[3])}, mail::Attributes::from(static_cast<uint16_t>(b)),
                                    static_cast<uint8_t>(a)});
        }
        else if (f[0] == "Part" && f.size() == 5) {
            if (!read_number(f[1], 0xFF, a) || !read_number(f[2], Store::kMaxItemSize, b)) return false;
            m.parts.push_back({static_cast<uint8_t>(a), unescape(f[3]), unescape(f[4]), {}});
            sizes.push_back(b);
        }
        else return false;
    }
    for (size_t i = 0; i < sizes.size(); ++i) {
        if (sizes[i] > bytes.size() - at) return false;
        m.parts[i].bytes = bytes.substr(at, sizes[i]);
        at += sizes[i];
    }
    return sender && sent && at == bytes.size();
}

} // namespace

bool normalize_member_id(const std::string& text, std::string& out) {
    const size_t from = text.find_first_not_of(' ');
    if (from == std::string::npos) return false;
    std::string id = text.substr(from, text.find_last_not_of(' ') + 1 - from);
    const size_t comma = id.find_first_of(",.");
    if (comma < 5 || comma > 6 || id.size() < comma + 2 || id.size() > comma + 5) return false;
    id[comma] = ',';
    for (size_t i = 0; i < id.size(); ++i)
        if (i != comma && (id[i] < '0' || id[i] > '7')) return false;
    if (id[0] == '0') return false;
    out = id;
    return true;
}

DosTimestamp host_time() {
    const std::time_t t = std::time(nullptr);
    std::tm parts{};
#ifdef _WIN32
    localtime_s(&parts, &t);
#else
    localtime_r(&t, &parts);
#endif
    return {{static_cast<uint16_t>(parts.tm_year + 1900), static_cast<uint8_t>(parts.tm_mon + 1),
             static_cast<uint8_t>(parts.tm_mday)},
            static_cast<uint8_t>(parts.tm_hour), static_cast<uint8_t>(parts.tm_min),
            static_cast<uint8_t>(std::min(parts.tm_sec, 59))};
}

bool earlier(const DosTimestamp& a, const DosTimestamp& b) {
    const auto order = [](const DosTimestamp& t) {
        return std::make_tuple(t.date.year, t.date.month, t.date.day, t.hour, t.minute, t.second);
    };
    return order(a) < order(b);
}

uint32_t MailItem::size() const {
    size_t sum = 0;
    for (const auto& p : parts) sum += p.bytes.size();
    return static_cast<uint32_t>(sum);
}

fs::path Store::mailbox_path(const std::string& id) const {
    std::string name = id;
    std::replace(name.begin(), name.end(), ',', '_');
    return directory_ / "mail" / name;
}

bool Store::open(const std::string& directory, std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.clear();
    unreadable_.clear();
    directory_ = fs::u8path(directory);
    if (directory.empty()) return true;

    std::error_code problem;
    const bool fresh = !fs::exists(directory_, problem);
    fs::create_directories(directory_ / "mail", problem);
    // Hashes and letters are nobody else's business. Windows has no such bits and ignores them.
    if (!problem && fresh) fs::permissions(directory_, fs::perms::owner_all, problem);
    if (problem) {
        error = "The directory cannot be used: " + problem.message();
        return false;
    }
    std::string text;
    if (!read_file(directory_ / "members.txt", text)) return true; // A new directory

    std::istringstream lines(text);
    std::string line;
    if (!std::getline(lines, line) || line != kMembersTitle) {
        error = "members.txt was not written by this server.";
        return false;
    }
    while (std::getline(lines, line)) {
        const auto f = split(line, '\t');
        Entry e;
        uint32_t rounds = 0;
        if (f.size() != 5 || !normalize_member_id(f[0], e.member.id) || !read_number(f[1], 10000000, rounds) || !rounds ||
            (e.salt = from_hex(f[2])).empty() || (e.hash = from_hex(f[3])).size() != 32) {
            error = "members.txt has a line that cannot be read: " + clean(line, 40);
            return false;
        }
        e.rounds = rounds;
        e.member.name = unescape(f[4]);
        load_mailbox(e);
        entries_[e.member.id] = std::move(e);
    }
    return true;
}

void Store::load_mailbox(Entry& e) {
    std::error_code problem;
    uint32_t number = 0;
    for (const auto& file : fs::directory_iterator(mailbox_path(e.member.id), problem)) {
        const std::string name = file.path().filename().string();
        if (name.size() != 9 || name.substr(5) != ".txt" || !read_number(name.substr(0, 5), 0xFFFF, number)) continue;
        std::string bytes;
        auto item = std::make_shared<MailItem>();
        if (!read_file(file.path(), bytes) || !load_item(bytes, *item)) {
            unreadable_.push_back(file.path().string());
            continue;
        }
        item->number = static_cast<uint16_t>(number);
        e.bytes += item->size();
        e.mail.push_back(std::move(item));
    }
    std::sort(e.mail.begin(), e.mail.end(), [](const MailPtr& a, const MailPtr& b) { return a->number < b->number; });
    std::string last;
    if (read_file(mailbox_path(e.member.id) / "last", last) && read_number(last, 0xFFFF, number))
        e.last_number = static_cast<uint16_t>(number);
    if (!e.mail.empty()) e.last_number = std::max(e.last_number, e.mail.back()->number);
    if (read_file(mailbox_path(e.member.id) / "visit", last)) e.known_visit = read_time(last, e.last_visit);
}

bool Store::save_members(std::string& error) const {
    if (directory_.empty()) return true;
    std::ostringstream out;
    out << kMembersTitle << '\n';
    for (const auto& [id, e] : entries_)
        out << id << '\t' << e.rounds << '\t' << hex(e.salt) << '\t' << hex(e.hash) << '\t' << escape(e.member.name) << '\n';
    if (write_file(directory_ / "members.txt", out.str())) return true;
    error = "members.txt cannot be written.";
    return false;
}

bool Store::set_member(const std::string& id, const std::string& name, const std::string& password, std::string& error) {
    Entry fresh;
    if (!normalize_member_id(id, fresh.member.id)) {
        error = "A member number looks like 70000,1234 and has only the digits 0 to 7.";
        return false;
    }
    fresh.member.name = clean(name, 60);
    if (password.empty() || password.size() > 100 || clean(password, 100) != password) {
        error = "The password must have 1 to 100 characters, none of them control characters.";
        return false;
    }
    std::random_device dice;
    for (int i = 0; i < 16; ++i) fresh.salt.push_back(static_cast<char>(dice()));
    fresh.rounds = kRounds;
    fresh.hash = derive_password_hash(password, fresh.salt, fresh.rounds);

    std::lock_guard<std::mutex> lock(mutex_);
    Entry& e = entries_[fresh.member.id];
    e.member = fresh.member;
    e.salt = fresh.salt;
    e.hash = fresh.hash;
    e.rounds = fresh.rounds;
    return save_members(error);
}

bool Store::remove_member(const std::string& id, std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string key;
    if (!normalize_member_id(id, key) || !entries_.erase(key)) {
        error = "There is no such member.";
        return false;
    }
    if (!directory_.empty()) {
        std::error_code problem;
        fs::remove_all(mailbox_path(key), problem);
    }
    return save_members(error);
}

bool Store::find_member(const std::string& id, Member& out) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string key;
    if (!normalize_member_id(id, key)) return false;
    const auto found = entries_.find(key);
    if (found == entries_.end()) return false;
    out = found->second.member;
    return true;
}

std::vector<Member> Store::members() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Member> out;
    for (const auto& entry : entries_) out.push_back(entry.second.member);
    return out;
}

bool Store::sign_on(const std::string& id, const std::string& password, Member& out) const {
    std::string key, salt = "nobody", hash;
    unsigned rounds = kRounds;
    if (normalize_member_id(id, key)) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto found = entries_.find(key);
        if (found != entries_.end()) {
            out = found->second.member;
            salt = found->second.salt;
            hash = found->second.hash;
            rounds = found->second.rounds;
        }
    }
    const std::string given = derive_password_hash(password.substr(0, 100), salt, rounds);
    unsigned different = hash.size() == given.size() ? 0 : 1;
    for (size_t i = 0; i < hash.size() && i < given.size(); ++i) different |= static_cast<unsigned char>(hash[i] ^ given[i]);
    return different == 0;
}

DosTimestamp Store::visit(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    const DosTimestamp now = host_time();
    const auto found = entries_.find(id);
    if (found == entries_.end()) return now;
    Entry& e = found->second;
    const DosTimestamp before = e.known_visit ? e.last_visit : now;
    e.known_visit = true;
    e.last_visit = now;
    if (!directory_.empty()) {
        std::error_code problem;
        fs::create_directories(mailbox_path(id), problem);
        write_file(mailbox_path(id) / "visit", write_time(now)); // Nothing depends on it.
    }
    return before;
}

bool Store::has_room(const Entry& e, size_t size) {
    return size <= kMaxItemSize && e.mail.size() < kMaxItems && e.bytes + size <= kMaxMailbox;
}

Store::Delivery Store::check(const std::string& to, size_t size) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string key;
    if (!normalize_member_id(to, key)) return Delivery::Unknown;
    const auto found = entries_.find(key);
    if (found == entries_.end()) return Delivery::Unknown;
    return has_room(found->second, size) ? Delivery::Done : Delivery::Full;
}

Store::Delivery Store::deliver(const std::string& to, MailItem item) {
    item.sender.name = clean(item.sender.name, 60);
    item.subject = clean(item.subject, 200);
    item.id = clean(item.id, 100);
    item.in_reply_to = clean(item.in_reply_to, 100);
    const uint32_t size = item.size();

    std::lock_guard<std::mutex> lock(mutex_);
    std::string key;
    if (!normalize_member_id(to, key)) return Delivery::Unknown;
    const auto found = entries_.find(key);
    if (found == entries_.end()) return Delivery::Unknown;
    Entry& e = found->second;
    const DosTimestamp now = host_time();
    for (size_t i = e.mail.size(); i-- > 0;)
        if (e.mail[i]->has_expiry && !earlier(now, e.mail[i]->expiry)) erase(e, i);
    if (!has_room(e, size)) return Delivery::Full;
    if (e.last_number == 0xFFFF) {
        // All numbers were used once. Go on behind the newest message when it makes room.
        e.last_number = e.mail.empty() ? uint16_t{0} : e.mail.back()->number;
        if (e.last_number == 0xFFFF) return Delivery::Full;
    }
    item.number = ++e.last_number;

    if (!directory_.empty()) {
        const fs::path box = mailbox_path(key);
        char name[16];
        std::snprintf(name, sizeof(name), "%05u.txt", unsigned{item.number});
        std::error_code problem;
        fs::create_directories(box, problem);
        if (problem || !write_file(box / name, store_item(item)) ||
            !write_file(box / "last", std::to_string(item.number))) return Delivery::Failed;
    }
    e.bytes += size;
    e.mail.push_back(std::make_shared<const MailItem>(std::move(item)));
    return Delivery::Done;
}

std::vector<MailPtr> Store::list(const std::string& id, uint16_t after) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<MailPtr> out;
    const DosTimestamp now = host_time();
    const auto found = entries_.find(id);
    if (found != entries_.end())
        for (const auto& m : found->second.mail)
            if (m->number > after && visible(*m, now)) out.push_back(m);
    return out;
}

MailPtr Store::read(const std::string& id, uint16_t number) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto found = entries_.find(id);
    if (found != entries_.end())
        for (const auto& m : found->second.mail)
            if (m->number == number && visible(*m, host_time())) return m;
    return nullptr;
}

bool Store::erase(Entry& e, size_t index) {
    const MailPtr m = e.mail[index];
    if (!directory_.empty()) {
        char name[16];
        std::snprintf(name, sizeof(name), "%05u.txt", unsigned{m->number});
        std::error_code problem;
        fs::remove(mailbox_path(e.member.id) / name, problem);
        if (problem) return false;
    }
    e.bytes -= m->size();
    e.mail.erase(e.mail.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

bool Store::remove(const std::string& id, uint16_t number) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto found = entries_.find(id);
    if (found == entries_.end()) return false;
    const auto& mail = found->second.mail;
    for (size_t i = 0; i < mail.size(); ++i)
        if (mail[i]->number == number && visible(*mail[i], host_time())) return erase(found->second, i);
    return false;
}

} // namespace cis
