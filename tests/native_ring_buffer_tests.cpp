// tests/native_ring_buffer_tests.cpp
//
// NovaMenuFramework — Unit tests for NativeRingBuffer (lock-free SPSC).

#include "test_harness.hpp"
#include "nova/gta/native_ring_buffer.hpp"

#include <cstring>
#include <thread>
#include <vector>

static void testBasicEnqueueDequeue() {
    nova::gta::NativeRingBuffer<16> rb;
    CHECK(rb.empty());
    CHECK(!rb.full());
    CHECK(rb.size() == 0);

    std::uint64_t hash = 0x12345678ULL;
    bool ok = rb.enqueue(hash, nullptr, 0, -1);
    CHECK(ok == true);
    CHECK(rb.empty() == false);
    CHECK(rb.size() == 1);

    nova::gta::NativeCallSlot slot;
    bool got = rb.dequeue(&slot);
    CHECK(got == true);
    CHECK(slot.hash == hash);
    CHECK(slot.argumentCount == 0);
    CHECK(slot.returnValueOffset == -1);
    CHECK(rb.empty());
}

static void testEnqueueWithArgs() {
    nova::gta::NativeRingBuffer<64> rb;
    int32_t val = 42;

    bool ok = rb.enqueue(0xDEADBEEFULL, &val, sizeof(val));
    CHECK(ok);
    CHECK(rb.size() == 1);

    nova::gta::NativeCallSlot slot;
    bool got = rb.dequeue(&slot);
    CHECK(got);
    CHECK(slot.hash == 0xDEADBEEFULL);
    CHECK(slot.argumentCount == sizeof(val));

    int32_t outVal;
    std::memcpy(&outVal, slot.arguments, sizeof(outVal));
    CHECK(outVal == 42);
}

static void testTypedEnqueue() {
    nova::gta::NativeRingBuffer<64> rb;

    bool ok = rb.enqueue(0xABCDEFULL, 100, 200.5);
    CHECK(ok);
    CHECK(rb.size() == 1);

    nova::gta::NativeCallSlot slot;
    bool got = rb.dequeue(&slot);
    CHECK(got);
    CHECK(slot.hash == 0xABCDEFULL);
    CHECK(slot.argumentCount >= sizeof(int32_t) + sizeof(double));

    int32_t intVal;
    double dblVal;
    std::memcpy(&intVal, slot.arguments, sizeof(intVal));
    std::memcpy(&dblVal, slot.arguments + sizeof(intVal), sizeof(dblVal));
    CHECK(intVal == 100);
    CHECK(std::abs(dblVal - 200.5) < 0.001);
}

static void testNoArgsEnqueue() {
    nova::gta::NativeRingBuffer<64> rb;

    const uint8_t dummy = 0;
    bool ok = rb.enqueue(0x7E570007ULL, &dummy, static_cast<std::int32_t>(1), static_cast<std::int32_t>(3));
    CHECK(ok);
    CHECK(rb.size() == 1);

    // Enqueue with no args using zero-args overload.
    bool ok2 = rb.enqueue(0x7E570008ULL);
    CHECK(ok2);
    CHECK(rb.size() == 2);

    nova::gta::NativeCallSlot slot;
    rb.dequeue(&slot);
    CHECK(slot.hash == 0x7E570007ULL);
    rb.dequeue(&slot);
    CHECK(slot.hash == 0x7E570008ULL);
    CHECK(slot.argumentCount == 0);
}

static void testRingBufferFull() {
    nova::gta::NativeRingBuffer<4> rb; // capacity 4, usable = 3

    bool ok1 = rb.enqueue(0x1ULL, nullptr, 0, -1);
    CHECK(ok1);
    bool ok2 = rb.enqueue(0x2ULL, nullptr, 0, -1);
    CHECK(ok2);
    bool ok3 = rb.enqueue(0x3ULL, nullptr, 0, -1);
    CHECK(ok3);

    // Fourth enqueue should fail (only 3 slots usable).
    bool ok4 = rb.enqueue(0x4ULL, nullptr, 0, -1);
    CHECK(ok4 == false);
    CHECK(rb.full());
    CHECK(rb.size() == 3);
}

static void testWrapAround() {
    nova::gta::NativeRingBuffer<8> rb;

    // Fill and drain half.
    for (int i = 0; i < 4; ++i) {
        rb.enqueue(static_cast<std::uint64_t>(i), nullptr, 0, -1);
    }
    nova::gta::NativeCallSlot slot;
    for (int i = 0; i < 4; ++i) {
        rb.dequeue(&slot);
        CHECK(slot.hash == static_cast<std::uint64_t>(i));
    }
    CHECK(rb.empty());

    // Wrap around: enqueue past the original tail position.
    for (int i = 0; i < 4; ++i) {
        bool ok = rb.enqueue(static_cast<std::uint64_t>(100 + i), nullptr, 0, -1);
        CHECK(ok);
    }
    // Fill remaining usable slots (7 total usable with capacity 8, already have 4).
    for (int i = 0; i < 3; ++i) {
        bool ok = rb.enqueue(static_cast<std::uint64_t>(200 + i), nullptr, 0, -1);
        CHECK(ok);
    }
    // Now the buffer should be full.
    bool overflow = rb.enqueue(999ULL, nullptr, 0, -1);
    CHECK(overflow == false);

    // Drain all (4 initial + 3 fill = 7 total).
    for (int i = 0; i < 4; ++i) {
        rb.dequeue(&slot);
        CHECK(slot.hash == static_cast<std::uint64_t>(100 + i));
    }
    for (int i = 0; i < 3; ++i) {
        rb.dequeue(&slot);
        CHECK(slot.hash == static_cast<std::uint64_t>(200 + i));
    }
    CHECK(rb.empty());
}

static void testLargePayload() {
    nova::gta::NativeRingBuffer<32> rb;
    alignas(8) char payload[500];
    std::memset(payload, 0xAA, sizeof(payload));

    bool ok = rb.enqueue(0x7E57000AULL, payload, sizeof(payload), 0);
    CHECK(ok);
    CHECK(rb.size() == 1);

    nova::gta::NativeCallSlot slot{};
    bool got = rb.dequeue(&slot);
    CHECK(got);
    CHECK(slot.hash == 0x7E57000AULL);
    CHECK(slot.argumentCount == sizeof(payload));
    for (int i = 0; i < sizeof(payload); ++i) {
        CHECK(static_cast<unsigned char>(slot.arguments[i]) == 0xAA);
    }
}

static void testConcurrentProducerConsumer() {
    nova::gta::NativeRingBuffer<256> rb;
    std::atomic<int> produced{0};
    std::atomic<int> consumed{0};
    const int total = 1000;

    auto producer = [&]() {
        for (int i = 0; i < total; ++i) {
            int val = i;
            while (!rb.enqueue(static_cast<std::uint64_t>(val), static_cast<const void*>(&val), static_cast<std::int32_t>(sizeof(val)))) {
                std::this_thread::yield();
            }
            produced++;
        }
    };

    auto consumer = [&]() {
        nova::gta::NativeCallSlot slot;
        for (int i = 0; i < total; ++i) {
            while (!rb.dequeue(&slot)) {
                std::this_thread::yield();
            }
            int expected;
            std::memcpy(&expected, slot.arguments, sizeof(expected));
            CHECK(expected == consumed);
            consumed++;
        }
    };

    std::thread pt(producer);
    std::thread ct(consumer);
    pt.join();
    ct.join();

    auto consumer2 = [&]() {
        nova::gta::NativeCallSlot slot;
        for (int i = 0; i < total; ++i) {
            while (!rb.dequeue(&slot)) {
                std::this_thread::yield();
            }
            int expected;
            std::memcpy(&expected, slot.arguments, sizeof(expected));
            CHECK(expected >= 0 && expected < total);
            consumed++;
        }
    };

    std::thread pt2(producer);
    std::thread ct2(consumer2);
    pt2.join();
    ct2.join();

    CHECK(produced.load() == total * 2);
    CHECK(consumed.load() == total * 2);
    CHECK(rb.empty());
}

void runNativeRingBufferTests() {
    testBasicEnqueueDequeue();
    testEnqueueWithArgs();
    testTypedEnqueue();
    testNoArgsEnqueue();
    testRingBufferFull();
    testWrapAround();
    testLargePayload();
    testConcurrentProducerConsumer();
}
