#pragma once
#include "cis_mail.h"
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>

namespace cis {

// One member of the service. The number is written "70000,1234", in octal digits as on the
// TOPS-10 machines behind CompuServe.
struct Member {
    std::string id;
    std::string name;
};
// Accepts surrounding spaces, and a dot in place of the comma as in Internet addresses.
bool normalize_member_id(const std::string& text, std::string& out);

struct MailPart {
    uint8_t type = 0; // see mail::Content
    std::string name;
    std::string description;
    std::string bytes; // Text lines end with a line feed.
};

struct MailItem {
    uint16_t number = 0; // counts up in each mailbox
    Member sender;
    std::string subject;
    DosTimestamp sent;
    mail::Attributes attributes;
    std::vector<mail::Recipient> recipients;
    std::vector<MailPart> parts;

    uint32_t size() const;
};
using MailPtr = std::shared_ptr<const MailItem>;

// Members and their mail, in memory or in a directory. Can be used from several threads.
class Store {
public:
    static constexpr size_t kMaxItemSize = size_t{4} << 20; // one message with everything attached
    static constexpr size_t kMaxItems = 1000;               // in one mailbox
    static constexpr size_t kMaxMailbox = size_t{32} << 20;

    // Keeps everything in this directory from now on, and reads what is there. Without a call,
    // or with an empty name, nothing is written to disk.
    bool open(const std::string& directory, std::string& error);
    // Files that open() found damaged and left alone
    const std::vector<std::string>& unreadable() const { return unreadable_; }

    // Adds a member or changes name and password.
    bool set_member(const std::string& id, const std::string& name, const std::string& password, std::string& error);
    bool remove_member(const std::string& id, std::string& error); // and the mailbox
    bool find_member(const std::string& id, Member& out) const;
    std::vector<Member> members() const;
    // Takes equally long for unknown members.
    bool sign_on(const std::string& id, const std::string& password, Member& out) const;

    enum class Delivery : uint8_t { Done = 0, Unknown = 1, Full = 2, Failed = 3 };
    Delivery deliver(const std::string& to, MailItem item);
    // Everything behind the number `after`, oldest first
    std::vector<MailPtr> list(const std::string& id, uint16_t after = 0) const;
    MailPtr read(const std::string& id, uint16_t number) const; // null when there is none
    bool remove(const std::string& id, uint16_t number);

private:
    struct Entry {
        Member member;
        std::string salt, hash;
        unsigned rounds = 0;
        uint16_t last_number = 0;
        std::vector<MailPtr> mail;
        size_t bytes = 0;
    };
    bool save_members(std::string& error) const;
    void load_mailbox(Entry& entry);
    std::filesystem::path mailbox_path(const std::string& id) const;

    mutable std::mutex mutex_;
    std::filesystem::path directory_;
    std::vector<std::string> unreadable_;
    std::map<std::string, Entry> entries_;
};

// PBKDF2 with HMAC-SHA-256, one block; also used by the tests with published values.
std::string derive_password_hash(const std::string& password, const std::string& salt, unsigned rounds);
std::string sha256(const std::string& bytes);

} // namespace cis
