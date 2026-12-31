// tests/test_harness.hpp
//
// Shared lightweight assertion harness for the nova_tests executable.
// Standard C++17, no external libraries.
//
// Counters have external linkage so every test translation unit
// contributes to the same totals; test_main.cpp owns the definitions.

#pragma once

#include <iostream>

extern int g_checks;
extern int g_failures;

#define CHECK(cond, ...)                                                       \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_failures;                                                    \
            std::cout << "FAIL: " << __FILE__ << ":" << __LINE__ << "  "    \
                      << #cond << " ## " << #__VA_ARGS__ "\n";              \
        }                                                                    \
    } while (0)

// ---------------------------------------------------------------------------
