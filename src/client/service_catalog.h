#pragma once

#include <algorithm>
#include <cctype>
#include <string>

namespace classic {
enum Command {
    Home = 101, Places, Find, Go, Accounts, News, Forecast, Stocks, Inbox, Outbox,
    Cabinet, Addresses, Forums, Chat, Graphic, Help, About, Quit, Copy, SelectAll,
    Cascade, Tile, CloseAll, Start, Tasks, MainMenu, Channels, Print, Write, Settings, ExecutiveNews,
    Category = 201, Media, Computing, Internet, Education, Sports, Professional,
    Finance, Leisure, Entertainment, Travel, Shopping
};

struct Link {
    int id;
    const char* name;
    const char* keyword;
};

// Reading order in the WinCIM 2.0.1 Explore Services artwork.
inline constexpr Link sections[] = {
    {Category, "News & Weather", "NEWS"}, {Media, "Media", "MEDIA"},
    {Computing, "Computing Support", "COMPUTERS"}, {Internet, "Internet", "INTERNET"},
    {Education, "Reference & Education", "REFERENCE"}, {Sports, "Sports", "SPORTS"},
    {Professional, "Professional", "PROFESSIONAL"}, {Finance, "Finance", "FINANCE"},
    {Leisure, "Home & Leisure", "HOME"}, {Entertainment, "Entertainment", "ENTERTAINMENT"},
    {Travel, "Travel", "TRAVEL"}, {Shopping, "Shopping", "SHOPPING"}
};

inline constexpr Link destinations[] = {
    {Home, "Explore Services", "MAIN"}, {Places, "Favorite Places", "PLACES"},
    {Find, "Find", "FIND"}, {Go, "Go", "GO"}, {Accounts, "Connection Info", "SESSION"},
#if CIS_TARGET_ERA == 1995
    {ExecutiveNews, "Executive News", "ENS"},
#endif
    {News, "News Headlines", "HEADLINES"}, {Forecast, "Weather", "WEATHER"},
    {Stocks, "Quotes", "QUOTES"}, {Inbox, "In-Basket", "MAIL"}, {Outbox, "Out-Basket", "OUTBOX"},
    {Cabinet, "Filing Cabinet", "CABINET"}, {Addresses, "Address Book", "ADDRESS"},
    {Forums, "Forums", "FORUMS"}, {Chat, "CB Simulator", "CBHMI"},
    {Graphic, "Graphics", "GRAPHICS"}, {Help, "Member Services", "HELP"},
    {Quit, "Exit", "BYE"}, {Tasks, "To-Do List", "TODO"}, {MainMenu, "Main Menu", "MENU"},
    {Channels, "Channels", "CHANNELS"}
};

inline std::string normalize(std::string s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    s = s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

inline int resolve(std::string s) {
    s = normalize(s);
    if (s.compare(0, 3, "GO ") == 0) s = normalize(s.substr(3));
    if (s.compare(0, 4, "CIS:") == 0) s = normalize(s.substr(4));
    if (s.empty()) return 0;
    if (s == "CB") return Chat;
    if (s == "APPLE") return Graphic;
    if (s == "IBM" || s == "WINCIM" || s == "RETRO") return Forums;
    if (s == "TOP" || s == "EXPLORE") return Home;
    if (s == "INBOX") return Inbox;
    for (auto& item : destinations) if (s == item.keyword || s == normalize(item.name)) return item.id;
    for (auto& item : sections) if (s == item.keyword || s == normalize(item.name)) return item.id;
    return 0;
}

inline const char* label(int id) {
    if (id==Settings) return "Setup Session Settings";
    for (auto& item : destinations) if (id == item.id) return item.name;
    for (auto& item : sections) if (id == item.id) return item.name;
    return "CompuServe";
}
} // namespace classic
