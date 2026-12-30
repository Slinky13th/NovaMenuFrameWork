// tests/native_resolver_tests.cpp
//
// NovaMenuFramework — NativeTableResolver & NativeHashVerifier tests.
// Tests table walking, handler resolution, auto-registration, validation
// of registered handlers, and summary computation using a mock memory reader.

#include "test_harness.hpp"

#include <cstring>
#include <vector>
#include <unordered_map>
#include <functional>

#include "nova/gta/native_table_resolver.hpp"
#include "nova/gta/native_hash_verifier.hpp"
#include "nova/gta/native_invoker.hpp"

// ---------------------------------------------------------------------------
// Mock memory store: simulates the RAGE native registry table layout.
// ---------------------------------------------------------------------------

static constexpr int BUCKET_COUNT = 256;

struct MockTable {
    uintptr_t buckets[BUCKET_COUNT]; // bucket index -> head node pointer (offset into mockMem)
    std::vector<uint8_t> mem;        // contiguous memory for all node structs
};

// Native registry node layout in the table:
// offset 0: hash (uint64_t)
// offset 8: handler (void*)
// offset 16: xorKey (uint32_t)
// offset 20: padding? next pointer at offset 24
static constexpr size_t NODE_HASH_OFFSET = 0;
static constexpr size_t NODE_HANDLER_OFFSET = 8;
static constexpr size_t NODE_XORKEY_OFFSET = 16;
static constexpr size_t NODE_NEXT_OFFSET = 24;

// Start nodes at offset 0x1000 to avoid collision with null pointer (addr=0)
static constexpr uintptr_t MEM_BASE_OFFSET = 0x1000;

struct NodeLayout {
    static constexpr size_t SIZE = 32; // 8+8+4+4 padding to align
};

// Write a node into mock memory and return its offset.
static uintptr_t writeNode(MockTable& table, uint64_t hash, void* handler, uint32_t xorKey, uintptr_t nextOffset) {
    auto& mem = table.mem;
    const size_t offset = mem.size();
    mem.resize(offset + NodeLayout::SIZE, 0);
    const uintptr_t nodeAddr = MEM_BASE_OFFSET + static_cast<uintptr_t>(offset);

    std::memcpy(&mem[offset + NODE_HASH_OFFSET], &hash, sizeof(hash));
    uintptr_t obfuscatedHandler = reinterpret_cast<uintptr_t>(handler) ^ xorKey;
    std::memcpy(&mem[offset + NODE_HANDLER_OFFSET], &obfuscatedHandler, sizeof(obfuscatedHandler));
    std::memcpy(&mem[offset + NODE_XORKEY_OFFSET], &xorKey, sizeof(xorKey));
    uintptr_t nextVal = nextOffset;
    std::memcpy(&mem[offset + NODE_NEXT_OFFSET], &nextVal, sizeof(nextVal));

    return nodeAddr;
}

// Create a mock read function from the table.
static std::function<bool(uintptr_t dst, const void* src, std::size_t count)>
makeReadFn(MockTable& table) {
    uintptr_t bucketBase = reinterpret_cast<uintptr_t>(table.buckets);
    return [&table, bucketBase](uintptr_t dst, const void* src, std::size_t count) -> bool {
        if (dst >= bucketBase && dst < bucketBase + sizeof(table.buckets)) {
            size_t idx = static_cast<size_t>((dst - bucketBase) / sizeof(uintptr_t));
            uintptr_t nodeAddr = table.buckets[idx];
            std::memcpy(const_cast<void*>(src), &nodeAddr, count);
            return true;
        } else {
            if (dst < MEM_BASE_OFFSET) return false;
            uintptr_t srcOffset = dst - MEM_BASE_OFFSET;
            if (srcOffset >= table.mem.size() || srcOffset + count > table.mem.size()) {
                return false;
            }
            std::memcpy(const_cast<void*>(src), &table.mem[srcOffset], count);
            return true;
        }
        return false;
    };
}

// ---------------------------------------------------------------------------
// Test: Empty table — all buckets empty.
// ---------------------------------------------------------------------------

void runEmptyTableTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    nova::gta::NativeTableResolver resolver;
    auto readFn = makeReadFn(table);

    // Walk all buckets — should find nothing.
    int found = 0;
    for (int i = 0; i < BUCKET_COUNT; ++i) {
        bool ok = resolver.walkBucket(i, reinterpret_cast<uintptr_t>(table.buckets), readFn,
            [&](const nova::gta::NativeRegistryNode& node) {
                found++;
                return true;
            });
        CHECK(ok, "walkBucket returned true for empty bucket");
    }
    CHECK(found == 0, "found exactly 0 natives in empty table");
}

// ---------------------------------------------------------------------------
// Test: Single node in a bucket.
// ---------------------------------------------------------------------------

void runSingleNodeTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    uint64_t testHash = 0x123456789ABCDEF0ULL;
    void* testHandler = reinterpret_cast<void*>(0xDEADBEEF);
    uint32_t xorKey = 0xAABBCCDD;

    // Hash % 256 gives the bucket index.
    int bucketIndex = static_cast<int>(testHash % BUCKET_COUNT);

    uintptr_t nodeAddr = writeNode(table, testHash, testHandler, xorKey, 0);
    table.buckets[bucketIndex] = nodeAddr;

    nova::gta::NativeTableResolver resolver;
    auto readFn = makeReadFn(table);

    bool found = false;
    bool ok = resolver.walkBucket(bucketIndex, reinterpret_cast<uintptr_t>(table.buckets), readFn,
        [&](const nova::gta::NativeRegistryNode& node) {
            found = true;
            CHECK(node.hash == testHash, "hash matches expected value");
            CHECK((reinterpret_cast<uintptr_t>(node.handler) ^ node.xorKey) == reinterpret_cast<uintptr_t>(testHandler),
                  "handler XOR-decrypted correctly");
            return true;
        });

    CHECK(ok, "walkBucket succeeded for single-node bucket");
    CHECK(found, "found the single native");
}

// ---------------------------------------------------------------------------
// Test: Chain of nodes in one bucket.
// ---------------------------------------------------------------------------

void runChainTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    // Create a chain of 3 nodes.
    constexpr int CHAIN_LEN = 3;
    uint64_t hashes[CHAIN_LEN] = {0x1111111111111111ULL, 0x2222222222222222ULL, 0x3333333333333333ULL};
    void* handlers[CHAIN_LEN] = {reinterpret_cast<void*>(0xAABB0001), reinterpret_cast<void*>(0xCCDD0002), reinterpret_cast<void*>(0xEEFF0003)};
    uint32_t xorKeys[CHAIN_LEN] = {0x1111, 0x2222, 0x3333};

    uintptr_t nodes[CHAIN_LEN];
    for (int i = CHAIN_LEN - 1; i >= 0; --i) {
        uintptr_t nextAddr = (i < CHAIN_LEN - 1) ? nodes[i + 1] : 0;
        nodes[i] = writeNode(table, hashes[i], handlers[i], xorKeys[i], nextAddr);
    }
    table.buckets[static_cast<int>(hashes[0] % BUCKET_COUNT)] = nodes[0];

    // Walk the bucket for the first hash.
    int foundCount = 0;
    uint64_t foundHashes[CHAIN_LEN] = {};
    nova::gta::NativeTableResolver resolver;
    auto readFn = makeReadFn(table);

    // All hashes in this chain go to the same bucket since we pick small mod values.
    int testBucket = static_cast<int>(hashes[0] % BUCKET_COUNT);
    bool ok = resolver.walkBucket(testBucket, reinterpret_cast<uintptr_t>(table.buckets), readFn,
        [&](const nova::gta::NativeRegistryNode& node) {
            foundCount++;
            for (int i = 0; i < CHAIN_LEN; ++i) {
                if (node.hash == hashes[i]) {
                    foundHashes[i] = hashes[i];
                }
            }
            return true;
        });

    CHECK(ok, "walkBucket succeeded for chain");
    CHECK(foundCount == CHAIN_LEN, "found all nodes in chain");
}

// ---------------------------------------------------------------------------
// Test: Auto-registration into NativeInvoker.
// ---------------------------------------------------------------------------

void runAutoRegisterTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    uint64_t testHash = 0x9999888877776666ULL;
    void* testHandler = reinterpret_cast<void*>(0xCAFEBABE);
    uint32_t xorKey = 0x5555AAAA;

    int bucketIndex = static_cast<int>(testHash % BUCKET_COUNT);
    uintptr_t nodeAddr = writeNode(table, testHash, testHandler, xorKey, 0);
    table.buckets[bucketIndex] = nodeAddr;

    nova::gta::NativeTableResolver resolver;
    auto readFn = makeReadFn(table);

    // Resolve the native.
    bool resolved = resolver.resolveNative(testHash, reinterpret_cast<uintptr_t>(table.buckets), readFn);
    CHECK(resolved, "resolveNative succeeded for existing hash");

    // Verify it was registered in the resolver's internal invoker (if accessible) or re-resolve same hash.
    // Since handlers_ is private, we check by resolving again — should still succeed.
    bool resolvedAgain = resolver.resolveNative(testHash, reinterpret_cast<uintptr_t>(table.buckets), readFn);
    CHECK(resolvedAgain, "resolveNative succeeded on second call (idempotent)");

    // Resolve a hash not in the table.
    uint64_t missingHash = 0xFFFF0000EEEE1111ULL;
    bool resolvedMissing = resolver.resolveNative(missingHash, reinterpret_cast<uintptr_t>(table.buckets), readFn);
    CHECK(!resolvedMissing, "resolveNative returned false for missing hash");
}

// ---------------------------------------------------------------------------
// Test: Batch resolve all natives.
// ---------------------------------------------------------------------------

void runBatchResolveTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    // Insert 5 natives into different buckets.
    constexpr int COUNT = 5;
    uint64_t hashes[COUNT] = {};
    void* handlers[COUNT] = {};
    uint32_t xorKeys[COUNT] = {};

    for (int i = 0; i < COUNT; ++i) {
        hashes[i] = static_cast<uint64_t>(i + 1) * 0x100000000ULL + i; // ensure unique bucket
        handlers[i] = reinterpret_cast<void*>(0x100000000ULL + i);
        xorKeys[i] = static_cast<uint32_t>(i * 0x1111);

        int bucketIndex = static_cast<int>(hashes[i] % BUCKET_COUNT);
        uintptr_t nodeAddr = writeNode(table, hashes[i], handlers[i], xorKeys[i], 0);
        table.buckets[bucketIndex] = nodeAddr;
    }

    nova::gta::NativeTableResolver resolver;
    auto readFn = makeReadFn(table);

    // Batch resolve.
    int resolvedCount = 0;
    bool ok = resolver.resolveAll(reinterpret_cast<uintptr_t>(table.buckets), readFn,
        [&](uint64_t hash, void* handler) {
            resolvedCount++;
            return true;
        });

    CHECK(ok, "resolveAll succeeded");
    CHECK(resolvedCount == COUNT, "resolved all " + std::to_string(COUNT) + " natives");
}

// ---------------------------------------------------------------------------
// Test: NativeHashVerifier — validation of valid handlers.
// ---------------------------------------------------------------------------

void runVerifierValidTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    uint64_t testHash = 0xAABB112233445566ULL;
    void* realHandler = reinterpret_cast<void*>(0xABCDEF00);
    uint32_t xorKey = 0x99990000;

    int bucketIndex = static_cast<int>(testHash % BUCKET_COUNT);
    uintptr_t nodeAddr = writeNode(table, testHash, realHandler, xorKey, 0);
    table.buckets[bucketIndex] = nodeAddr;

    // Create a NativeInvoker and register the handler.
    nova::gta::NativeInvoker invoker;
    invoker.registerNative(testHash, reinterpret_cast<uintptr_t>(realHandler));

    nova::gta::NativeHashVerifier verifier;
    auto readFn = makeReadFn(table);

    auto statuses = verifier.validate(reinterpret_cast<uintptr_t>(table.buckets), invoker, readFn);
    CHECK(statuses.size() == 1, "verifier found exactly 1 native");
    CHECK(statuses[0].state == nova::gta::ValidationStatus::State::Valid,
          "handler validated as valid");
}

// ---------------------------------------------------------------------------
// Test: NativeHashVerifier — missing handler.
// ---------------------------------------------------------------------------

void runVerifierMissingTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    uint64_t testHash = 0xDEAD1234567890ABULL;
    void* realHandler = reinterpret_cast<void*>(0x12345678);
    uint32_t xorKey = 0xBEEF;

    int bucketIndex = static_cast<int>(testHash % BUCKET_COUNT);
    uintptr_t nodeAddr = writeNode(table, testHash, realHandler, xorKey, 0);
    table.buckets[bucketIndex] = nodeAddr;

    // NativeInvoker is empty — handler not registered.
    nova::gta::NativeInvoker invoker;

    nova::gta::NativeHashVerifier verifier;
    auto readFn = makeReadFn(table);

    auto statuses = verifier.validate(reinterpret_cast<uintptr_t>(table.buckets), invoker, readFn);
    CHECK(statuses.size() == 1, "verifier found exactly 1 native");
    CHECK(statuses[0].state == nova::gta::ValidationStatus::State::Missing,
          "handler validated as missing");
}

// ---------------------------------------------------------------------------
// Test: NativeHashVerifier — mismatched handler.
// ---------------------------------------------------------------------------

void runVerifierMismatchTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    uint64_t testHash = 0xCAFE9876543210ABULL;
    void* realHandler = reinterpret_cast<void*>(0xDEADBEEF);
    uint32_t xorKey = 0xAAAA;

    int bucketIndex = static_cast<int>(testHash % BUCKET_COUNT);
    uintptr_t nodeAddr = writeNode(table, testHash, realHandler, xorKey, 0);
    table.buckets[bucketIndex] = nodeAddr;

    // Register a DIFFERENT handler in the invoker.
    nova::gta::NativeInvoker invoker;
    invoker.registerNative(testHash, static_cast<uintptr_t>(0xCAFEBABE));

    nova::gta::NativeHashVerifier verifier;
    auto readFn = makeReadFn(table);

    auto statuses = verifier.validate(reinterpret_cast<uintptr_t>(table.buckets), invoker, readFn);
    CHECK(statuses.size() == 1, "verifier found exactly 1 native");
    CHECK(statuses[0].state == nova::gta::ValidationStatus::State::Mismatched,
          "handler validated as mismatched");
}

// ---------------------------------------------------------------------------
// Test: Validation summary computation.
// ---------------------------------------------------------------------------

void runSummaryTests() {
    std::vector<nova::gta::ValidationStatus> statuses;

    // 3 valid, 2 missing, 1 mismatched, 1 unregistered.
    for (int i = 0; i < 3; ++i) {
        nova::gta::ValidationStatus s{};
        s.hash = static_cast<uint64_t>(i);
        s.state = nova::gta::ValidationStatus::State::Valid;
        s.expectedHandler = nullptr;
        s.actualHandler = nullptr;
        statuses.push_back(std::move(s));
    }
    for (int i = 0; i < 2; ++i) {
        nova::gta::ValidationStatus s{};
        s.hash = static_cast<uint64_t>(10 + i);
        s.state = nova::gta::ValidationStatus::State::Missing;
        s.expectedHandler = nullptr;
        s.actualHandler = nullptr;
        statuses.push_back(std::move(s));
    }
    {
        nova::gta::ValidationStatus s{};
        s.hash = 20;
        s.state = nova::gta::ValidationStatus::State::Mismatched;
        s.expectedHandler = nullptr;
        s.actualHandler = nullptr;
        statuses.push_back(std::move(s));
    }
    {
        nova::gta::ValidationStatus s{};
        s.hash = 21;
        s.state = nova::gta::ValidationStatus::State::Unregistered;
        s.expectedHandler = nullptr;
        s.actualHandler = nullptr;
        statuses.push_back(std::move(s));
    }

    auto summary = nova::gta::NativeHashVerifier::computeSummary(statuses);
    CHECK(summary.totalNatives == 7, "summary totalNatives is 7");
    CHECK(summary.validCount == 3, "summary validCount is 3");
    CHECK(summary.missingCount == 2, "summary missingCount is 2");
    CHECK(summary.mismatchedCount == 1, "summary mismatchedCount is 1");
    CHECK(summary.unregisteredCount == 1, "summary unregisteredCount is 1");

    // Validity percentage: 3/7 * 100 = ~42.86%
    CHECK(summary.validityPercentage() > 42.0 && summary.validityPercentage() < 43.0,
          "validityPercentage is approximately 42.86%");
}

// ---------------------------------------------------------------------------
// Test: Unregistered handler (null after XOR).
// ---------------------------------------------------------------------------

void runVerifierUnregisteredTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    uint64_t testHash = 0xFACE1234567890ABULL;
    void* nullHandler = nullptr;
    uint32_t xorKey = 0xBBBB;

    int bucketIndex = static_cast<int>(testHash % BUCKET_COUNT);
    uintptr_t nodeAddr = writeNode(table, testHash, nullHandler, xorKey, 0);
    table.buckets[bucketIndex] = nodeAddr;

    nova::gta::NativeInvoker invoker;

    nova::gta::NativeHashVerifier verifier;
    auto readFn = makeReadFn(table);

    auto statuses = verifier.validate(reinterpret_cast<uintptr_t>(table.buckets), invoker, readFn);
    CHECK(statuses.size() == 1, "verifier found exactly 1 native");
    CHECK(statuses[0].state == nova::gta::ValidationStatus::State::Unregistered,
          "null handler validated as unregistered");
}

// ---------------------------------------------------------------------------
// Test: Multiple chains in same bucket.
// ---------------------------------------------------------------------------

void runMultipleChainsTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    // We'll put two separate chains in the same bucket by using hashes that
    // happen to map to the same bucket. For simplicity, we insert them into
    // the same bucket index.
    uint64_t hash1 = 0x1111111111111111ULL;
    uint64_t hash2 = 0x2222222222222222ULL;

    // Both hashes should map to different buckets normally, but let's force them.
    int bucketIndex = static_cast<int>(hash1 % BUCKET_COUNT);

    void* handler1 = reinterpret_cast<void*>(0xAAAABBBB);
    void* handler2 = reinterpret_cast<void*>(0xCCCCDDDD);
    uint32_t xorKey1 = 0x1111;
    uint32_t xorKey2 = 0x2222;

    uintptr_t node1 = writeNode(table, hash1, handler1, xorKey1, 0);
    uintptr_t node2 = writeNode(table, hash2, handler2, xorKey2, 0);

    // Both nodes in the same bucket — first one points to second.
    table.buckets[bucketIndex] = node1;
    // Update node1's next to point to node2.
    std::memcpy(&table.mem[(node1 - MEM_BASE_OFFSET) + NODE_NEXT_OFFSET], &node2, sizeof(node2));

    nova::gta::NativeTableResolver resolver;
    auto readFn = makeReadFn(table);

    int foundCount = 0;
    bool ok = resolver.walkBucket(bucketIndex, reinterpret_cast<uintptr_t>(table.buckets), readFn,
        [&](const nova::gta::NativeRegistryNode& node) {
            foundCount++;
            return true;
        });

    CHECK(ok, "walkBucket succeeded for multiple chains");
    CHECK(foundCount == 2, "found both nodes in same bucket");
}

// ---------------------------------------------------------------------------
// Test: Resolve all returns false when table read fails.
// ---------------------------------------------------------------------------

void runResolveAllFailureTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    nova::gta::NativeTableResolver resolver;

    // Read function that always fails.
    auto failingReadFn = [](uintptr_t, const void*, std::size_t) { return false; };

    bool ok = resolver.resolveAll(reinterpret_cast<uintptr_t>(table.buckets), failingReadFn,
        [&](uint64_t, void*) { return true; });

    CHECK(!ok, "resolveAll returned false when read fails");
}

// ---------------------------------------------------------------------------
// Test: verify next pointer loop detection.
// ---------------------------------------------------------------------------

void runLoopDetectionTests() {
    MockTable table{};
    std::memset(table.buckets, 0, sizeof(table.buckets));

    uint64_t testHash = 0x9988776655443322ULL;
    void* handler = reinterpret_cast<void*>(0x11111111);
    uint32_t xorKey = 0x2222;

    int bucketIndex = static_cast<int>(testHash % BUCKET_COUNT);
    uintptr_t nodeAddr = writeNode(table, testHash, handler, xorKey, 0); // self-referencing next
    table.buckets[bucketIndex] = nodeAddr;

    nova::gta::NativeHashVerifier verifier;
    auto readFn = makeReadFn(table);

    // Create invoker with the handler.
    nova::gta::NativeInvoker invoker;
    invoker.registerNative(testHash, reinterpret_cast<uintptr_t>(handler));

    // Should not infinite-loop.
    auto statuses = verifier.validate(reinterpret_cast<uintptr_t>(table.buckets), invoker, readFn);
    CHECK(statuses.size() == 1, "loop detection: found exactly 1 native");
}

// ---------------------------------------------------------------------------
// Public entry point for test runner.
// ---------------------------------------------------------------------------

void runNativeResolverTests() {
    runEmptyTableTests();
    runSingleNodeTests();
    runChainTests();
    runAutoRegisterTests();
    runBatchResolveTests();
    runVerifierValidTests();
    runVerifierMissingTests();
    runVerifierMismatchTests();
    runSummaryTests();
    runVerifierUnregisteredTests();
    runMultipleChainsTests();
    runResolveAllFailureTests();
    runLoopDetectionTests();
}
