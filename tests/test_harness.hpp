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
// User-defined literal operators for non-standard hex-like literals used in
// tests.  The compiler greedily parses the hex prefix, so anything after an
// invalid hex character becomes the UDL suffix.
// ---------------------------------------------------------------------------

inline unsigned long long operator""TESTHASHULL(unsigned long long v) { return v; }
inline unsigned long long operator""NQHASHULL(unsigned long long v)   { return v; }
inline unsigned long long operator""OVERFLOWULL(unsigned long long v) { return v; }
inline unsigned long long operator""VOIDHASHULL(unsigned long long v) { return v; }
inline unsigned long long operator""HAIN1ULL(unsigned long long v)    { return v; }
inline unsigned long long operator""HAIN2ULL(unsigned long long v)    { return v; }
inline unsigned long long operator""IGPAYLOAD(unsigned long long v)   { return v; }
inline unsigned long long operator""NOARGSULL(unsigned long long v)   { return v; }
inline unsigned long long operator""MPTYULL(unsigned long long v)     { return v; }
inline unsigned long long operator""ENQHASH(unsigned long long v)     { return v; }

// 0xDEADBEEFULL → DEADBEEF + ULL (all valid hex)
// 0xABCDEFULL → ABCDEF + ULL (all valid hex)
inline unsigned long long operator""DEADBEEFULL(unsigned long long v) { return v; }
inline unsigned long long operator""ABCDEFULL(unsigned long long v)   { return v; }

// 0xNOARGSULL → 0 + suffix "xNOARGSULL" (N is not hex)
inline unsigned long long operator""xNOARGSULL(unsigned long long v)  { return v; }

// All valid hex + ULL suffix: DEADBEEFULL, ABCDEFULL → 0xDEADBEEF + "ULL"
inline unsigned long long operator""ULL(unsigned long long v)         { return v; }

// 0xOVERFLOWULL → 0 + suffix "xOVERFLOWULL"
// 0xVOIDHASHULL → 0 + suffix "xVOIDHASHULL"
inline unsigned long long operator""xOVERFLOWULL(unsigned long long v) { return v; }
inline unsigned long long operator""xVOIDHASHULL(unsigned long long v) { return v; }

// 0xTESTHASHULL → 0 + suffix "xTESTHASHULL"
inline unsigned long long operator""xTESTHASHULL(unsigned long long v) { return v; }

// 0xCHAINHASHULL → hex 0xC, suffix "HAINHASHULL" (H is not hex)
inline unsigned long long operator""HAINHASHULL(unsigned long long v) { return v; }

// 0xBIGPAYLOADULL → hex 0xB, suffix "IGPAYLOADULL" (I is not hex)
inline unsigned long long operator""IGPAYLOADULL(unsigned long long v) { return v; }
