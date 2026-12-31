// tests/native_call_builder_tests.cpp
//
// NovaMenuFramework — Unit tests for NativeCallBuilder (fluent builder API).

#include "test_harness.hpp"
#include "nova/gta/native_ring_buffer.hpp"
#include "nova/gta/native_call_builder.hpp"

#include <algorithm>
#include <cstring>
#include <functional>

// Shared stub state: always populated regardless of return type.
static struct {
    std::uint64_t hash       = 0;
    int32_t     argCount     = 0;
    char        buffer[512]  = {};
} g_stubLastCall{};

// Reset stub state before each test that inspects it.
static void resetStub() {
    g_stubLastCall.hash       = 0;
    g_stubLastCall.argCount   = 0;
    std::memset(g_stubLastCall.buffer, 0, sizeof(g_stubLastCall.buffer));
}

// Stub invoker: a function pointer matching the InvokeFn signature used by invoke().
struct StubInvoker {
    std::uint64_t lastHash = 0;
    int32_t lastArgCount = 0;
    char lastBuffer[512] = {};
};

static void stubInvokeFn(void* ret, std::uint64_t hash, const char* buffer, int32_t argCount) {
    // Always record into the shared stub state.
    g_stubLastCall.hash       = hash;
    g_stubLastCall.argCount   = argCount;
    if (argCount > 0) {
        const std::size_t bytes = std::min<std::size_t>(static_cast<std::size_t>(argCount) * sizeof(int32_t), sizeof(g_stubLastCall.buffer));
        std::memcpy(g_stubLastCall.buffer, buffer, bytes);
    }

    // Also write to the test-provided context when ret is non-null.
    if (ret) {
        auto* invoker = static_cast<StubInvoker*>(ret);
        invoker->lastHash       = hash;
        invoker->lastArgCount   = argCount;
        if (argCount > 0) {
            const std::size_t bytes = std::min<std::size_t>(static_cast<std::size_t>(argCount) * sizeof(int32_t), sizeof(invoker->lastBuffer));
            std::memcpy(invoker->lastBuffer, buffer, bytes);
        }
    }
}

static void testBuilderConstruction() {
    resetStub();
    StubInvoker invoker;
    nova::gta::NativeCallBuilder builder(stubInvokeFn, 0x7E570001ULL);
    CHECK(true); // Just construction.
}

static void testArgChaining() {
    resetStub();
    StubInvoker invoker;
    nova::gta::NativeCallBuilder builder(stubInvokeFn, 0x7E570002ULL);

    auto& ret = builder.arg(42).arg(3.14f);
    CHECK(&ret == &builder); // fluent chaining returns self

    builder.invoke<void>();

    CHECK(g_stubLastCall.hash == 0x7E570002ULL);
    CHECK(g_stubLastCall.argCount >= 2);

    int32_t readInt;
    float readFloat;
    std::memcpy(&readInt, g_stubLastCall.buffer, sizeof(readInt));
    std::memcpy(&readFloat, g_stubLastCall.buffer + sizeof(readInt), sizeof(readFloat));
    CHECK(readInt == 42);
    CHECK(std::abs(readFloat - 3.14f) < 0.01f);
}

static void testBuilderEnqueueToRing() {
    resetStub();
    nova::gta::NativeRingBuffer<64> rb;
    StubInvoker invoker;

    nova::gta::NativeCallBuilder builder(stubInvokeFn, 0x7E570003ULL);
    builder.arg(123).enqueue(rb);

    CHECK(rb.size() == 1);

    nova::gta::NativeCallSlot slot;
    bool got = rb.dequeue(&slot);
    CHECK(got);
    CHECK(slot.hash == 0x7E570003ULL);
    CHECK(slot.argumentCount >= sizeof(int32_t));

    int32_t val;
    std::memcpy(&val, slot.arguments, sizeof(val));
    CHECK(val == 123);

    // Invoker should NOT have been called.
    CHECK(g_stubLastCall.hash == 0);
}

static void testBuilderOverflowBuffer() {
    resetStub();
    StubInvoker invoker;
    nova::gta::NativeCallBuilder builder(stubInvokeFn, 0x7E570004ULL);

    for (int i = 0; i < 64; ++i) {
        builder.arg(static_cast<int32_t>(i));
    }
    // Next arg would overflow the 512-byte buffer.
    builder.arg(static_cast<int32_t>(999));

    builder.invoke<void>();

    CHECK(g_stubLastCall.hash == 0x7E570004ULL);
    CHECK(g_stubLastCall.argCount <= 64); // 64 args fit, 65th doesn't

    int32_t lastVal;
    std::memcpy(&lastVal, g_stubLastCall.buffer + (g_stubLastCall.argCount - 1) * sizeof(int32_t), sizeof(lastVal));
    CHECK(lastVal == static_cast<int32_t>(63)); // last valid arg is 63
}

static void testBuilderVoidInvoke() {
    resetStub();
    StubInvoker invoker;
    nova::gta::NativeCallBuilder builder(stubInvokeFn, 0x7E570005ULL);
    builder.arg(777);

    builder.invoke<void>();

    CHECK(g_stubLastCall.hash == 0x7E570005ULL);
}

static void testBuilderMultipleChains() {
    resetStub();
    StubInvoker invoker;

    // First chain.
    nova::gta::NativeCallBuilder b1(stubInvokeFn, 0x7E570006ULL);
    b1.arg(1).arg(2).invoke<void>();
    CHECK(g_stubLastCall.hash == 0x7E570006ULL);

    // Second chain on same invoker — should overwrite.
    nova::gta::NativeCallBuilder b2(stubInvokeFn, 0x7E570009ULL);
    b2.arg(3).arg(4).invoke<void>();
    CHECK(g_stubLastCall.hash == 0x7E570009ULL);

    int32_t v1, v2;
    std::memcpy(&v1, g_stubLastCall.buffer, sizeof(v1));
    std::memcpy(&v2, g_stubLastCall.buffer + sizeof(v1), sizeof(v2));
    CHECK(v1 == 3);
    CHECK(v2 == 4);
}

void runNativeCallBuilderTests() {
    testBuilderConstruction();
    testArgChaining();
    testBuilderEnqueueToRing();
    testBuilderOverflowBuffer();
    testBuilderVoidInvoke();
    testBuilderMultipleChains();
}
