// src/gta/native_hash_verifier.cpp
//
// NovaMenuFramework — Native Hash Verifier implementation (Phase 7, Task 1.4).
//
// Validates handler registrations by walking the RAGE native registry table
// and cross-referencing each hash against the NativeInvoker's internal map.

#include "nova/gta/native_hash_verifier.hpp"
#include "nova/gta/native_invoker.hpp"
#include "nova/gta/native_table_resolver.hpp"

namespace nova::gta {

void NativeHashVerifier::walkChain(
    uintptr_t bucketHeadAddr,
    const NativeInvoker& invoker,
    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn,
    std::vector<ValidationStatus>& out)
{
    if (bucketHeadAddr == 0) {
        return;
    }

    NativeRegistryNode currentNode{};
    uintptr_t currentAddr = bucketHeadAddr;

    while (currentAddr != 0) {
        // Read hash.
        uint64_t hash = 0;
        if (!readField(currentAddr, hash, readFn)) {
            break;
        }

        // Read handler pointer.
        void* handlerPtr = nullptr;
        if (!readField(currentAddr + offsetof(NativeRegistryNode, handler), handlerPtr, readFn)) {
            break;
        }

        // Read xorKey.
        uint32_t xorKey = 0;
        if (!readField(currentAddr + offsetof(NativeRegistryNode, xorKey), xorKey, readFn)) {
            break;
        }

        // Read next pointer.
        uintptr_t nextAddr = 0;
        if (!readField(currentAddr + offsetof(NativeRegistryNode, next), nextAddr, readFn)) {
            break;
        }

        void* realHandler = reinterpret_cast<void*>(
            reinterpret_cast<uintptr_t>(handlerPtr) ^ xorKey);

        ValidationStatus status{};
        status.hash = hash;
        status.expectedHandler = realHandler;
        status.actualHandler = nullptr;
        status.state = ValidationStatus::State::Missing;

        // Look up in invoker.
        auto it = invoker.handlers_.find(hash);
        if (it != invoker.handlers_.end()) {
            status.actualHandler = reinterpret_cast<void*>(it->second);

            if (realHandler == nullptr) {
                status.state = ValidationStatus::State::Unregistered;
            } else if (realHandler == it->second) {
                status.state = ValidationStatus::State::Valid;
            } else {
                status.state = ValidationStatus::State::Mismatched;
            }
        } else {
            // Not registered in invoker at all.
            if (realHandler != nullptr) {
                status.state = ValidationStatus::State::Missing;
            } else {
                status.state = ValidationStatus::State::Unregistered;
            }
        }

        out.push_back(std::move(status));

        // Follow chain.
        if (nextAddr == 0 || nextAddr == currentAddr) {
            break;
        }
        currentAddr = nextAddr;
    }
}

std::vector<ValidationStatus> NativeHashVerifier::validate(
    uintptr_t tablePtr,
    const NativeInvoker& invoker,
    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn)
{
    std::vector<ValidationStatus> results;

    for (int i = 0; i < 256; ++i) {
        uintptr_t bucketAddr = tablePtr + static_cast<uintptr_t>(i) * sizeof(uintptr_t);
        uintptr_t nodePtr = 0;

        if (!readField(bucketAddr, nodePtr, readFn)) {
            continue;
        }

        walkChain(nodePtr, invoker, readFn, results);
    }

    return results;
}

ValidationSummary NativeHashVerifier::computeSummary(
    const std::vector<ValidationStatus>& statuses)
{
    ValidationSummary summary{};
    summary.totalNatives = 0;
    summary.validCount = 0;
    summary.missingCount = 0;
    summary.mismatchedCount = 0;
    summary.unregisteredCount = 0;

    for (const auto& status : statuses) {
        summary.totalNatives++;
        switch (status.state) {
            case ValidationStatus::State::Valid:
                summary.validCount++;
                break;
            case ValidationStatus::State::Missing:
                summary.missingCount++;
                break;
            case ValidationStatus::State::Mismatched:
                summary.mismatchedCount++;
                break;
            case ValidationStatus::State::Unregistered:
                summary.unregisteredCount++;
                break;
        }
    }

    return summary;
}

} // namespace nova::gta
