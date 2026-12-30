// include/nova/gta/native_hash_verifier.hpp
//
// NovaMenuFramework — Native Hash Verifier (Phase 7, Task 1.4).
//
// Validates handler registrations by cross-referencing the NativeInvoker's
// internal table against the native registry table. Reports which natives
// have valid handlers and which are missing or mismatched.

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nova::gta {

class NativeInvoker;
struct NativeRegistryTable;

/**
 * Result of validating a single native handler.
 */
struct ValidationStatus {
    std::uint64_t hash;
    enum class State {
        Valid,          // Handler registered and matches table entry
        Missing,        // Handler not found in NativeInvoker
        Mismatched,     // Handler registered but differs from table entry
        Unregistered    // Table has node but handler is null (no-op native)
    } state;
    void* expectedHandler;  // From the registry table
    void* actualHandler;    // From NativeInvoker lookup
};

/**
 * Summary of a full validation pass.
 */
struct ValidationSummary {
    std::uint64_t totalNatives;
    std::uint64_t validCount;
    std::uint64_t missingCount;
    std::uint64_t mismatchedCount;
    std::uint64_t unregisteredCount;

    /** Percentage of valid natives (0.0 - 100.0). */
    double validityPercentage() const {
        if (totalNatives == 0) return 100.0;
        return (static_cast<double>(validCount) / static_cast<double>(totalNatives)) * 100.0;
    }
};

class NativeHashVerifier {
public:
    NativeHashVerifier() = default;
    ~NativeHashVerifier() = default;

    // Non-copyable.
    NativeHashVerifier(const NativeHashVerifier&)            = delete;
    NativeHashVerifier& operator=(const NativeHashVerifier&) = delete;
    NativeHashVerifier(NativeHashVerifier&&)                 = default;
    NativeHashVerifier& operator=(NativeHashVerifier&&)      = default;

    /**
     * Validate all natives registered in the NativeInvoker against
     * the registry table.  Uses a memory-read function to fetch
     * handler pointers from the game process.
     *
     * @param tablePtr   Pointer to the NativeRegistryTable.
     * @param invoker    The NativeInvoker to validate against.
     * @param readFn     Callback that reads a block of memory.
     * @return           Vector of ValidationStatus for every registered native.
     */
    std::vector<ValidationStatus> validate(
        uintptr_t tablePtr,
        const NativeInvoker& invoker,
        std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn);

    /**
     * Compute a summary from validation results.
     */
    static ValidationSummary computeSummary(const std::vector<ValidationStatus>& statuses);

private:
    /** Walk a single bucket chain and collect validation statuses. */
    void walkChain(uintptr_t bucketHeadAddr,
                   const NativeInvoker& invoker,
                   std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn,
                   std::vector<ValidationStatus>& out);

    /** Read a single field from memory via readFn. */
    template <typename T>
    bool readField(uintptr_t addr, T& out,
                   std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn) {
        return readFn(addr, &out, sizeof(out));
    }
};

} // namespace nova::gta
