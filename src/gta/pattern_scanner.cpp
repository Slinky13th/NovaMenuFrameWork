// src/gta/pattern_scanner.cpp
//
// NovaMenuFramework — IDA-style signature scanner scoped to the GTA5
// Enhanced.exe PE .text section.

#include "nova/gta/pattern_scanner.hpp"

#ifdef _WIN32
#include <windows.h>
#include <imagehlp.h>
#include <cstring>

namespace nova::gta {

PatternScanner::PatternScanner() {
    base_ = GetModuleHandleA("GTA5_Enhanced.exe");
    if (base_) {
        locateTextSection();
    }
}

bool PatternScanner::locateTextSection() {
    if (!base_) return false;

    auto* dosHeader = reinterpret_cast<PIMAGE_DOS_HEADER>(base_);
    if (dosHeader->e_magic != IMAGE_DOS_SIGNATURE) return false;

    PIMAGE_NT_HEADERS ntHeaders = reinterpret_cast<PIMAGE_NT_HEADERS>(
        reinterpret_cast<uintptr_t>(base_) + dosHeader->e_lfanew);
    if (ntHeaders->Signature != IMAGE_NT_SIGNATURE) return false;

    // Iterate sections looking for .text
    auto* optionalHeader = &ntHeaders->OptionalHeader;
    auto* sectionHeader = IMAGE_FIRST_SECTION(ntHeaders);

    for (uint16_t i = 0; i < ntHeaders->FileHeader.NumberOfSections; ++i) {
        char sectionName[IMAGE_SIZEOF_SHORT_NAME + 1]{};
        std::memcpy(sectionName, sectionHeader[i].Name, IMAGE_SIZEOF_SHORT_NAME);

        if (std::strcmp(sectionName, ".text") == 0) {
            // RVA to virtual address
            auto* sectionStart = reinterpret_cast<uint8_t*>(
                reinterpret_cast<uintptr_t>(base_) + sectionHeader[i].VirtualAddress);
            size_ = sectionHeader[i].Misc.VirtualSize;

            if (sectionStart && size_ > 0) {
                return true;
            }
        }
    }

    return false;
}

uintptr_t PatternScanner::scan(const std::string& pattern,
                                std::int32_t offset) const {
    if (!base_ || size_ == 0) return 0;

    // Parse the pattern into bytes and wildcards
    std::vector<uint8_t> patternBytes;
    std::vector<bool> wildcard;

    // Simple token-based parser: split on spaces, parse hex or ?
    auto parseToken = [](const std::string& token) -> std::pair<bool, uint8_t> {
        if (token == "?") return {true, 0};

        uint8_t byteVal = 0;
        // Try parsing as hex
        if (token.size() == 2) {
            char buf[3] = {token[0], token[1], '\0'};
            char* end;
            long val = std::strtol(buf, &end, 16);
            if (*end == '\0') return {false, static_cast<uint8_t>(val)};
        } else if (token.size() == 3 && token[2] == '?') {
            // XX? wildcard (middle byte)
            char buf[3] = {token[0], token[1], '\0'};
            char* end;
            long val = std::strtol(buf, &end, 16);
            if (*end == '\0') return {false, static_cast<uint8_t>(val)};
        }

        // Try with leading 0x
        if (token.size() >= 3 && token[0] == '0' && (token[1] == 'x' || token[1] == 'X')) {
            char* end;
            long val = std::strtol(token.c_str() + 2, &end, 16);
            if (*end == '\0') return {false, static_cast<uint8_t>(val)};
        }

        // Single hex digit
        char buf[2] = {token[0], '\0'};
        char* end;
        long val = std::strtol(buf, &end, 16);
        if (*end == '\0') return {false, static_cast<uint8_t>(val)};

        return {false, 0};
    };

    // Split pattern by spaces
    std::string token;
    for (char c : pattern) {
        if (c == ' ' || c == '\t' || c == '\n') {
            if (!token.empty()) {
                auto [isWild, val] = parseToken(token);
                wildcard.push_back(isWild);
                patternBytes.push_back(val);
                token.clear();
            }
        } else {
            token += c;
        }
    }
    // Last token
    if (!token.empty()) {
        auto [isWild, val] = parseToken(token);
        wildcard.push_back(isWild);
        patternBytes.push_back(val);
    }

    if (patternBytes.empty()) return 0;
    if (patternBytes.size() > size_) return 0;

    const uint8_t* textStart = reinterpret_cast<uint8_t*>(base_);
    const std::size_t patLen = patternBytes.size();
    const std::size_t maxPos = size_ - patLen;

    // Scan with wildcard matching (naive but correct)
    for (std::size_t pos = 0; pos <= maxPos; ++pos) {
        bool match = true;
        for (std::size_t j = 0; j < patLen; ++j) {
            if (!wildcard[j] && patternBytes[j] != textStart[pos + j]) {
                match = false;
                break;
            }
        }
        if (match) {
            uintptr_t absAddr = reinterpret_cast<uintptr_t>(textStart + pos);
            if (offset > 0) {
                absAddr += offset;
            }
            return absAddr;
        }
    }

    return 0;
}

std::vector<uintptr_t> PatternScanner::scanAll(const std::string& pattern) const {
    if (!base_ || size_ == 0) return {};

    std::vector<uint8_t> patBytes;
    std::vector<bool> wildcards;

    auto parseToken = [](const std::string& tok) -> std::pair<bool, uint8_t> {
        if (tok == "?") return {true, 0};
        uint8_t byteVal = 0;
        if (tok.size() == 2) {
            char buf[3] = {tok[0], tok[1], '\0'};
            char* end;
            long val = std::strtol(buf, &end, 16);
            if (*end == '\0') return {false, static_cast<uint8_t>(val)};
        } else if (tok.size() == 3 && tok[2] == '?') {
            char buf[3] = {tok[0], tok[1], '\0'};
            char* end;
            long val = std::strtol(buf, &end, 16);
            if (*end == '\0') return {false, static_cast<uint8_t>(val)};
        }
        if (tok.size() >= 3 && tok[0] == '0' && (tok[1] == 'x' || tok[1] == 'X')) {
            char* end;
            long val = std::strtol(tok.c_str() + 2, &end, 16);
            if (*end == '\0') return {false, static_cast<uint8_t>(val)};
        }
        char buf[2] = {tok[0], '\0'};
        char* end;
        long val = std::strtol(buf, &end, 16);
        if (*end == '\0') return {false, static_cast<uint8_t>(val)};
        return {false, 0};
    };

    std::string token;
    for (char c : pattern) {
        if (c == ' ' || c == '\t' || c == '\n') {
            if (!token.empty()) {
                auto [isWild, val] = parseToken(token);
                wildcards.push_back(isWild);
                patBytes.push_back(val);
                token.clear();
            }
        } else {
            token += c;
        }
    }
    if (!token.empty()) {
        auto [isWild, val] = parseToken(token);
        wildcards.push_back(isWild);
        patBytes.push_back(val);
    }

    if (patBytes.empty() || patBytes.size() > size_) return {};

    std::vector<uintptr_t> results;
    const uint8_t* textStart = reinterpret_cast<uint8_t*>(base_);
    const std::size_t patLen = patBytes.size();
    const std::size_t maxPos = size_ - patLen;

    for (std::size_t pos = 0; pos <= maxPos; ++pos) {
        bool match = true;
        for (std::size_t j = 0; j < patLen && match; ++j) {
            if (!wildcards[j] && patBytes[j] != textStart[pos + j]) {
                match = false;
            }
        }
        if (match) {
            results.push_back(reinterpret_cast<uintptr_t>(textStart + pos));
        }
    }

    return results;
}

uintptr_t PatternScanner::rip(uintptr_t addr, std::int32_t offset,
                               std::uint32_t instr_len) {
    // RIP = addr + instr_len
    // target = RIP + offset (signed)
    return addr + static_cast<uintptr_t>(instr_len) +
           static_cast<uintptr_t>(static_cast<int64_t>(offset));
}

} // namespace nova::gta
#endif // _WIN32
