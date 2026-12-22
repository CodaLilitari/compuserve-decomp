#pragma once
#include <cstdio>
#include <iostream>
#include <string>
#ifndef _WIN32
#include <termios.h>
#include <unistd.h>
#endif

namespace cis {

// Reads one line from standard input and does not show it when a person types it.
inline std::string ask_password(const std::string& prompt) {
    std::string line;
#ifndef _WIN32
    termios before{};
    const bool person = isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &before) == 0;
    if (person) {
        std::fprintf(stderr, "%s", prompt.c_str());
        termios silent = before;
        silent.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &silent);
    }
    std::getline(std::cin, line);
    if (person) {
        tcsetattr(STDIN_FILENO, TCSANOW, &before);
        std::fprintf(stderr, "\n");
    }
#else
    std::fprintf(stderr, "%s", prompt.c_str());
    std::getline(std::cin, line);
#endif
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return line;
}

} // namespace cis
