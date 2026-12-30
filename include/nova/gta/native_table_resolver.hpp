// include/nova/gta/native_table_resolver.hpp
//
// NovaMenuFramework — Native Table Resolver (Phase 7, Task 1.3).
//
// Resolves the RAGE native registry table at runtime by walking its
// bucket-chain structure (256 buckets, hash % 256, 7-entry nodes per
// chain) and auto-registering discovered handlers into a provided
// NativeInvoker instance.

#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace nova::gta {

class NativeInvoker;

/**
 * Opaque node found in the RAGE native registry table bucket chains.
 *
 * Layout mirrors the RAGE scrNativeRegistration structure:
 *   - hash: 64-bit native hash
 *   - handler: XOR-obfuscated function pointer to the native's implementation
 *   - xorKey: XOR key used to obfuscate the handler
 *   - next: pointer to the next node in the same bucket chain
 */
struct NativeRegistryNode {
    std::uint64_t hash;
    void* handler;
    std::uint32_t xorKey;
    NativeRegistryNode* next;

    /** De-obfuscate the handler pointer. */
    void* getHandler() const {
        return reinterpret_cast<void*>(
            reinterpret_cast<uintptr_t>(handler) ^ xorKey);
    }
};

/**
 * RAGE native registry table — 256 buckets indexed by hash % 256.
 * Each bucket points to a chain of NativeRegistryNode entries.
 */
struct NativeRegistryTable {
    NativeRegistryNode* buckets[256];
};

/**
 * Result of resolving a single native registration node.
 */
struct ResolveResult {
    std::uint64_t hash;
    void* handler;
    bool registered;
};

class NativeTableResolver {
public:
    NativeTableResolver() = default;
    ~NativeTableResolver() = default;

    // Non-copyable.
    NativeTableResolver(const NativeTableResolver&)            = delete;
    NativeTableResolver& operator=(const NativeTableResolver&) = delete;
    NativeTableResolver(NativeTableResolver&&)                 = default;
    NativeTableResolver& operator=(NativeTableResolver&&)      = default;

    /**
     * Walk the native registry table and auto-register all discovered
     * natives into `invoker`.  Uses a provided memory-read function to
     * safely read node fields from the game process.
     *
     * @param tablePtr   Pointer to the NativeRegistryTable in memory.
     * @param invoker    The NativeInvoker to register resolved natives into.
     * @param readFn     Callback that reads a block of memory; returns true on success.
     * @return           Vector of ResolveResult for every node visited.
     */
    std::vector<ResolveResult> resolve(
        uintptr_t tablePtr,
        NativeInvoker& invoker,
        std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn);

    /**
     * Generate a mock NativeRegistryNode in memory for Linux unit tests.
     * The caller owns the returned vector's lifetime.
     *
     * @param hash         Native hash to embed.
     * @param handler      Handler function pointer.
     * @param xorKey       XOR obfuscation key.
     * @param nextHash     Hash of the next node (0 for end of chain).
     * @return             Vector containing a single mock node, followed by padding and optional next node.
     */
    static std::vector<uint8_t> generateMockNode(std::uint64_t hash,
                                                   void* handler,
                                                   std::uint32_t xorKey,
                                                   std::uint64_t nextHash);

    /**
     * Walk a single bucket chain and invoke callback for each node found.
     */
    bool walkBucket(int bucketIndex,
                    uintptr_t tablePtr,
                    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn,
                    std::function<bool(const NativeRegistryNode&)> callback);

    /**
     * Resolve a single native by hash from the table.
     */
    bool resolveNative(std::uint64_t targetHash,
                       uintptr_t tablePtr,
                       std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn);

    /**
     * Batch resolve all natives in the table (no invoker registration).
     */
    bool resolveAll(uintptr_t tablePtr,
                    std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn,
                    std::function<bool(std::uint64_t hash, void* handler)> callback);

private:
    /** Read a single NativeRegistryNode from memory via readFn (node address variant). */
    bool readNode(uintptr_t nodeAddr,
                  NativeRegistryNode& out,
                  std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn);

    /** Read a single NativeRegistryNode from memory via readFn (bucket index variant). */
    bool readNode(uintptr_t tablePtr, int bucketIndex,
                  NativeRegistryNode& out,
                  std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn);

    /** Walk a single bucket chain starting at `bucketHead`. */
    std::vector<ResolveResult> walkChain(uintptr_t bucketHeadAddr,
                                          NativeInvoker& invoker,
                                          std::function<bool(uintptr_t dst, const void* src, std::size_t count)> readFn);
};

} // namespace nova::gta
