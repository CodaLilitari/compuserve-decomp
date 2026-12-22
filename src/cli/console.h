#pragma once
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <string>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

// What the two command line programs need from the terminal. Text on the wire is Windows-1252, as
// WinCIM shows it. A Windows console has a code page of its own, other terminals speak UTF-8.

namespace cis {

#ifdef _WIN32

inline std::string recode(const std::string& s, unsigned from, unsigned to) {
    if (s.empty()) return s;
    const int size = static_cast<int>(s.size());
    std::wstring wide(s.size(), L'\0');
    wide.resize(static_cast<size_t>(MultiByteToWideChar(from, 0, s.data(), size, wide.data(), size)));
    std::string out(4 * wide.size(), '\0');
    out.resize(static_cast<size_t>(WideCharToMultiByte(to, 0, wide.data(), static_cast<int>(wide.size()), out.data(),
                                                       static_cast<int>(out.size()), nullptr, nullptr)));
    return out;
}
inline bool is_console(DWORD which) {
    DWORD mode = 0;
    return GetConsoleMode(GetStdHandle(which), &mode) != 0;
}
inline std::string from_terminal(const std::string& s) {
    return recode(s, is_console(STD_INPUT_HANDLE) ? GetConsoleCP() : CP_ACP, 1252);
}
inline std::string to_terminal(const std::string& s) {
    return recode(s, 1252, is_console(STD_OUTPUT_HANDLE) ? GetConsoleOutputCP() : CP_ACP);
}
inline std::string from_argument(const std::string& s) { return recode(s, CP_ACP, 1252); }
inline std::string file_name(const std::string& argument) { return recode(argument, CP_ACP, CP_UTF8); } // As Store wants it

#else

// The characters that 80h to 9Fh stand for. Zero: none
constexpr uint16_t kWindows1252[32] = {0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
                                       0x2039, 0x0152, 0, 0x017D, 0, 0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013,
                                       0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178};

inline std::string from_terminal(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const auto first = static_cast<unsigned char>(s[i++]);
        const int more = first < 0xC0 ? 0 : first < 0xE0 ? 1 : first < 0xF0 ? 2 : 3;
        if (first >= 0x80 && more == 0) return s; // Not UTF-8 at all
        uint32_t c = more == 0 ? first : first & (0x3Fu >> more);
        for (int k = 0; k < more; ++k) {
            if (i == s.size() || (static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) return s;
            c = c << 6 | (static_cast<unsigned char>(s[i++]) & 0x3Fu);
        }
        char found = c < 0x80 || (c >= 0xA0 && c < 0x100) ? static_cast<char>(c) : '?';
        for (int k = 0; k < 32; ++k)
            if (c >= 0x100 && kWindows1252[k] == c) found = static_cast<char>(0x80 + k);
        out += found;
    }
    return out;
}

inline std::string to_terminal(const std::string& s) {
    std::string out;
    for (char byte : s) {
        uint32_t c = static_cast<unsigned char>(byte);
        if (c >= 0x80 && c < 0xA0) c = kWindows1252[c - 0x80] ? kWindows1252[c - 0x80] : '?';
        if (c < 0x80) out += static_cast<char>(c);
        else if (c < 0x800) {
            out += static_cast<char>(0xC0 | c >> 6);
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
        else {
            out += static_cast<char>(0xE0 | c >> 12);
            out += static_cast<char>(0x80 | (c >> 6 & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}
inline std::string from_argument(const std::string& s) { return from_terminal(s); }
inline std::string file_name(const std::string& argument) { return argument; }

#endif

// Reads one line from standard input and does not show it when a person types it.
inline std::string ask_password(const std::string& prompt) {
    std::string line;
#ifdef _WIN32
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD before = 0;
    const bool person = GetConsoleMode(input, &before) != 0;
    if (person) {
        std::fprintf(stderr, "%s", prompt.c_str());
        SetConsoleMode(input, before & ~static_cast<DWORD>(ENABLE_ECHO_INPUT));
    }
#else
    termios before{};
    const bool person = isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &before) == 0;
    if (person) {
        std::fprintf(stderr, "%s", prompt.c_str());
        termios silent = before;
        silent.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &silent);
    }
#endif
    std::getline(std::cin, line);
    if (person) {
#ifdef _WIN32
        SetConsoleMode(input, before);
#else
        tcsetattr(STDIN_FILENO, TCSANOW, &before);
#endif
        std::fprintf(stderr, "\n");
    }
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return from_terminal(line);
}

} // namespace cis
