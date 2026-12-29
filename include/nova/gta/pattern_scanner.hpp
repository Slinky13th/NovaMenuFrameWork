// include/nova/gta/pattern_scanner.hpp
//
// NovaMenuFramework — IDA-style signature scanner scoped to the GTA5
// Enhanced.exe PE .text section.  Returns raw `uintptr_t` addresses and
// supports RIP-relative dereference via `rip()`.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace nova::gta {

/**
 * IDA-style pattern scanner.
 *
 * On construction the module base of "GTA5_Enhanced.exe" is resolved via
 * GetModuleHandleA and the .text section is located through the PE headers.
 * All scans are bounded to that section only.
 */
class PatternScanner {
public:
    PatternScanner();
    ~PatternScanner() = default;

    // Non-copyable, movable.
    PatternScanner(const PatternScanner&)            = delete;
    PatternScanner& operator=(const PatternScanner&) = delete;
    PatternScanner(PatternScanner&&)                 = default;
    PatternScanner& operator=(PatternScanner&&)      = default;

    /** Return true if the GTA5 module was found and .text is valid. */
    explicit operator bool() const { return base_ != 0 && size_ > 0; }

    /**
     * Scan for a byte pattern inside the .text section.
     *
     * @param pattern  Hex string, e.g. "48 89 5C 24 ? 48 89 74 24 ?"
     *                 `?` is a wildcard (match any byte).
     * @param offset   Offset from the match start to return (default 0).
     * @return         Absolute address, or 0 on failure.
     */
    uintptr_t scan(const std::string& pattern, std::int32_t offset = 0) const;

    /**
     * Scan for all occurrences of a byte pattern.
     */
    std::vector<uintptr_t> scanAll(const std::string& pattern) const;

    /**
     * Resolve a RIP-relative address.
     *
     * Given an instruction pointer `addr` (the address *after* the operand),
     * an `offset` (the signed 32-bit displacement embedded in the instruction)
     * and `instr_len` (total instruction length so that addr = rel_addr +
     * instr_len), compute:
     *
     *     *(addr + offset)   — i.e. RIP-relative dereference at runtime.
     *
     * For scanning purposes this returns the absolute target address
     * (`rel_addr + offset`) without reading memory, which is useful for
     * chaining scans (e.g. finding a function call target).
     *
     * @param addr        The address of the instruction (not after it).
     * @param offset      Signed 32-bit displacement from the end of the
     *                    instruction.
     * @param instr_len   Length of the instruction in bytes.
     * @return            Absolute target address, or 0 on failure.
     */
    static uintptr_t rip(uintptr_t addr, std::int32_t offset,
                         std::uint32_t instr_len);

private:
    bool locateTextSection();

    mutable void* base_{nullptr};
    mutable std::size_t size_{0};
};

} // namespace nova::gta
