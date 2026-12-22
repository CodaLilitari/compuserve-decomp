#pragma once
#include <cstdio>
#include <cstdlib>

// assert() disappears from optimized builds, together with the call inside it. This does not.
#define CHECK(what)                                                                          \
    do {                                                                                     \
        if (!(what)) {                                                                       \
            std::fprintf(stderr, "%s:%d: this does not hold: %s\n", __FILE__, __LINE__, #what); \
            std::exit(1);                                                                    \
        }                                                                                    \
    } while (0)
