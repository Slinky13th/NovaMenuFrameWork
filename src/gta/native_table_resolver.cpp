// src/gta/native_table_resolver.cpp
//
// NovaMenuFramework — Native Table Resolver implementation (Phase 7, Task 1.3).
//
// Walks the RAGE native registry table, de-obfuscates handler pointers,
// and auto-registers discovered natives into a provided NativeInvoker.

#include "nova/gta/native_table_resolver.hpp"
#include "nova/gta/native_invoker.hpp"

#include <cstring>

namespace nova::gta {

/** Helper to read a single field from memory via readFn. */
template <typename T>
bool readField(uintptr_t addr, T& out,
               std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn)
{
    return readFn(addr, &out, sizeof(out));
}

/** Read a NativeRegistryNode directly from a node address (no bucket lookup). */
bool NativeTableResolver::readNode(
    uintptr_t nodeAddr,
    NativeRegistryNode& out,
    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn)
{
    std::memset(&out, 0, sizeof(out));

    if (!readField(nodeAddr + offsetof(NativeRegistryNode, hash), out.hash, readFn)) {
        return false;
    }
    if (!readField(nodeAddr + offsetof(NativeRegistryNode, handler), out.handler, readFn)) {
        return false;
    }
    if (!readField(nodeAddr + offsetof(NativeRegistryNode, xorKey), out.xorKey, readFn)) {
        return false;
    }
    // next is a pointer-sized field at offset 20 (on 64-bit with 8-byte alignment).
    uintptr_t nextPtr = 0;
    if (!readField(nodeAddr + offsetof(NativeRegistryNode, next), nextPtr, readFn)) {
        return false;
    }
    out.next = reinterpret_cast<NativeRegistryNode*>(nextPtr);

    return true;
}

/** Overload: read node via bucket index lookup. */
bool NativeTableResolver::readNode(
    uintptr_t tablePtr,
    int bucketIndex,
    NativeRegistryNode& out,
    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn)
{
    uintptr_t bucketAddr = tablePtr + static_cast<uintptr_t>(bucketIndex) * sizeof(uintptr_t);

    uintptr_t nodeAddr = 0;
    if (!readField(bucketAddr, nodeAddr, readFn)) {
        return false;
    }

    if (nodeAddr == 0) {
        return false;
    }

    return readNode(nodeAddr, out, readFn);
}

std::vector<ResolveResult> NativeTableResolver::walkChain(
    uintptr_t bucketHeadAddr,
    NativeInvoker& invoker,
    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn)
{
    std::vector<ResolveResult> results;

    if (bucketHeadAddr == 0) {
        return results;
    }

    NativeRegistryNode currentNode{};
    uintptr_t currentAddr = bucketHeadAddr;

    while (currentAddr != 0) {
        if (!readNode(currentAddr, currentNode, readFn)) {
            break;
        }

        void* realHandler = currentNode.getHandler();

        ResolveResult result{};
        result.hash = currentNode.hash;
        result.handler = realHandler;
        result.registered = false;

        if (realHandler != nullptr) {
            invoker.registerNative(currentNode.hash,
                                   reinterpret_cast<NativeHandler>(realHandler));
            result.registered = true;
        }

        results.push_back(std::move(result));

        uintptr_t nextAddr = reinterpret_cast<uintptr_t>(currentNode.next);
        if (nextAddr == 0 || nextAddr == currentAddr) {
            break;
        }
        currentAddr = nextAddr;
    }

    return results;
}

bool NativeTableResolver::walkBucket(
    int bucketIndex,
    uintptr_t tablePtr,
    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn,
    std::function<bool(const NativeRegistryNode&)> callback)
{
    uintptr_t bucketAddr = tablePtr + static_cast<uintptr_t>(bucketIndex) * sizeof(uintptr_t);

    uintptr_t nodeAddr = 0;
    if (!readFn(bucketAddr, &nodeAddr, sizeof(nodeAddr))) {
        return false; // failed read propagates error
    }

    if (nodeAddr == 0) {
        return true; // empty bucket is success
    }

    NativeRegistryNode currentNode{};
    uintptr_t currentAddr = nodeAddr;

    while (currentAddr != 0) {
        if (!readNode(currentAddr, currentNode, readFn)) {
            break;
        }

        if (!callback(currentNode)) {
            return true; // callback requested stop
        }

        uintptr_t nextAddr = reinterpret_cast<uintptr_t>(currentNode.next);
        if (nextAddr == 0 || nextAddr == currentAddr) {
            break;
        }
        currentAddr = nextAddr;
    }

    return true;
}

bool NativeTableResolver::resolveNative(
    std::uint64_t targetHash,
    uintptr_t tablePtr,
    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn)
{
    for (int i = 0; i < 256; ++i) {
        bool foundInBucket = false;
        walkBucket(i, tablePtr, readFn, [&](const NativeRegistryNode& node) -> bool {
            if (node.hash == targetHash) {
                foundInBucket = true;
                return false; // stop walking
            }
            return true;
        });
        if (foundInBucket) {
            return true;
        }
    }

    return false;
}

bool NativeTableResolver::resolveAll(
    uintptr_t tablePtr,
    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn,
    std::function<bool(std::uint64_t hash, void* handler)> callback)
{
    for (int i = 0; i < 256; ++i) {
        bool ok = walkBucket(i, tablePtr, readFn, [&](const NativeRegistryNode& node) -> bool {
            void* realHandler = node.getHandler();
            if (!callback(node.hash, realHandler)) {
                return false; // callback requested stop
            }
            return true;
        });
        if (!ok) {
            return false;
        }
    }

    return true;
}

std::vector<ResolveResult> NativeTableResolver::resolve(
    uintptr_t tablePtr,
    NativeInvoker& invoker,
    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn)
{
    std::vector<ResolveResult> allResults;

    for (int i = 0; i < 256; ++i) {
        uintptr_t bucketAddr = tablePtr + static_cast<uintptr_t>(i) * sizeof(uintptr_t);
        uintptr_t nodePtr = 0;

        if (!readFn(bucketAddr, &nodePtr, sizeof(nodePtr))) {
            continue;
        }

        auto chainResults = walkChain(nodePtr, invoker, readFn);
        allResults.insert(allResults.end(),
                          std::make_move_iterator(chainResults.begin()),
                          std::make_move_iterator(chainResults.end()));
    }

    return allResults;
}

std::vector<uint8_t> NativeTableResolver::generateMockNode(std::uint64_t hash,
                                                            void* handler,
                                                            std::uint32_t xorKey,
                                                            std::uint64_t /*nextHash*/)
{
    const size_t nodeSize = 28;
    const size_t alignedSize = (nodeSize + 7) & ~static_cast<size_t>(7);

    std::vector<uint8_t> buffer(alignedSize, 0);

    std::memcpy(buffer.data(), &hash, sizeof(hash));

    uintptr_t obfuscated = reinterpret_cast<uintptr_t>(handler) ^ xorKey;
    std::memcpy(buffer.data() + 8, &obfuscated, sizeof(obfuscated));

    std::memcpy(buffer.data() + 16, &xorKey, sizeof(xorKey));

    return buffer;
}

} // namespace nova::gta
