// tests/native_call_builder_tests.cpp
//
// NovaMenuFramework — Unit tests for NativeCallBuilder (fluent builder API).

#include "test_harness.hpp"
#include "nova/gta/native_ring_buffer.hpp"
#include "nova/gta/native_call_builder.hpp"

#include <cstring>
#include <functional>

// Stub invoker: a function pointer matching the InvokeFn signature used by invoke().
struct StubInvoker {
    std::uint64_t lastHash = 0;
    int32_t lastArgCount = 0;
    char lastBuffer[512] = {};
};

static void stubInvokeFn(void* ret, std::uint64_t hash, const char* buffer, int32_t argCount) {
    // Record the call.
    auto* invoker = static_cast<StubInvoker*>(ret);
    invoker->lastHash = hash;
    invoker->lastArgCount = argCount;
    if (argCount > 0 && argCount <= 512) {
        std::memcpy(invoker->lastBuffer, buffer, static_cast<std::size_t>(argCount));
    }
}

static void testBuilderConstruction() {
    StubInvoker invoker;
    nova::gta::NativeCallBuilder builder(&invoker, 0xTESTHASHULL);
    CHECK(true); // Just construction.
}

static void testArgChaining() {
    StubInvoker invoker;
    nova::gta::NativeCallBuilder builder(&invoker, 0xCHAINHASHULL);

    auto& ret = builder.arg(42).arg(3.14f);
    CHECK(&ret == &builder); // fluent chaining returns self

    builder.invoke<void>();

    CHECK(invoker.lastHash == 0xCHAINHASHULL);
    CHECK(invoker.lastArgCount >= 2);

    int32_t readInt;
    float readFloat;
    std::memcpy(&readInt, invoker.lastBuffer, sizeof(readInt));
    std::memcpy(&readFloat, invoker.lastBuffer + sizeof(readInt), sizeof(readFloat));
    CHECK(readInt == 42);
    CHECK(std::abs(readFloat - 3.14f) < 0.01f);
}

static void testBuilderEnqueueToRing() {
    nova::gta::NativeRingBuffer<64> rb;
    StubInvoker invoker;

    nova::gta::NativeCallBuilder builder(&invoker, 0xENQHASHULL);
    builder.arg(123).enqueue(rb);

    CHECK(rb.size() == 1);

    nova::gta::NativeCallSlot slot;
    bool got = rb.dequeue(&slot);
    CHECK(got);
    CHECK(slot.hash == 0xENQHASHULL);
    CHECK(slot.argumentCount >= sizeof(int32_t));

    int32_t val;
    std::memcpy(&val, slot.arguments, sizeof(val));
    CHECK(val == 123);

    // Invoker should NOT have been called.
    CHECK(invoker.lastHash == 0);
}

static void testBuilderOverflowBuffer() {
    StubInvoker invoker;
    nova::gta::NativeCallBuilder builder(&invoker, 0xOVERFLOWULL);

    for (int i = 0; i < 64; ++i) {
        builder.arg(static_cast<int32_t>(i));
    }
    // Next arg would overflow the 512-byte buffer.
    builder.arg(static_cast<int32_t>(999));

    builder.invoke<void>();

    CHECK(invoker.lastHash == 0xOVERFLOWULL);
    CHECK(invoker.lastArgCount <= 64); // 64 args fit, 65th doesn't

    int32_t lastVal;
    std::memcpy(&lastVal, invoker.lastBuffer + (invoker.lastArgCount - 1) * sizeof(int32_t), sizeof(lastVal));
    CHECK(lastVal == static_cast<int32_t>(63)); // last valid arg is 63
}

static void testBuilderVoidInvoke() {
    StubInvoker invoker;
    nova::gta::NativeCallBuilder builder(&invoker, 0xVOIDHASHULL);
    builder.arg(777);

    builder.invoke<void>();

    CHECK(invoker.lastHash == 0xVOIDHASHULL);
}

static void testBuilderMultipleChains() {
    StubInvoker invoker;

    // First chain.
    nova::gta::NativeCallBuilder b1(&invoker, 0xCHAIN1ULL);
    b1.arg(1).arg(2).invoke<void>();
    CHECK(invoker.lastHash == 0xCHAIN1ULL);

    // Second chain on same invoker — should overwrite.
    nova::gta::NativeCallBuilder b2(&invoker, 0xCHAIN2ULL);
    b2.arg(3).arg(4).invoke<void>();
    CHECK(invoker.lastHash == 0xCHAIN2ULL);

    int32_t v1, v2;
    std::memcpy(&v1, invoker.lastBuffer, sizeof(v1));
    std::memcpy(&v2, invoker.lastBuffer + sizeof(v1), sizeof(v2));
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
