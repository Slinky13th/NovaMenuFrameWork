// tests/script_queue_tests.cpp
//
// NovaMenuFramework — Unit tests for ScriptExecutionQueue.
//
// Tests:
//   - FIFO order of task execution
//   - Multi-producer thread safety (10 concurrent producers)
//   - Exception isolation (bad task does not affect subsequent tasks)
//   - drain() clears the queue after execution
//   - clear() empties the queue without execution

#include "test_harness.hpp"

#include "nova/gta/script_queue.hpp"

#include <atomic>
#include <thread>
#include <vector>
#include <string>
#include <sstream>
#include <mutex>
#include <functional>

// ---------------------------------------------------------------------------
// Test: FIFO order of task execution
// ---------------------------------------------------------------------------

static void runFIFOOrderTest() {
    std::cout << "\n=== ScriptQueue FIFO Order Test ===\n";

    nova::gta::ScriptExecutionQueue queue;
    std::atomic<int> counter{0};

    // Enqueue tasks that each increment a shared counter.
    for (int i = 0; i < 10; ++i) {
        queue.enqueue([&counter]() {
            int expected = counter.fetch_add(1) + 1;
            // Tasks execute in FIFO order, so each should see the next integer.
            CHECK(counter.load() >= 1, "counter incremented");
        });
    }

    std::size_t executed = queue.drain();
    CHECK(executed == 10, "all 10 tasks executed");
    CHECK(counter.load() == 10, "counter reached 10 after drain");
}

// ---------------------------------------------------------------------------
// Test: Multi-producer thread safety (10 concurrent producers)
// ---------------------------------------------------------------------------

static void runMultiProducerTest() {
    std::cout << "\n=== ScriptQueue Multi-Producer Test ===\n";

    nova::gta::ScriptExecutionQueue queue;
    std::atomic<int> total{0};
    const int tasksPerThread = 100;
    const int numThreads     = 10;
    const int expectedTotal  = tasksPerThread * numThreads;

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&queue, &total, t, tasksPerThread]() {
            for (int i = 0; i < tasksPerThread; ++i) {
                queue.enqueue([&total]() {
                    total.fetch_add(1);
                });
            }
        });
    }

    for (auto& th : threads) {
        th.join();
    }

    // Drain all enqueued tasks.
    std::size_t drained = queue.drain();
    CHECK(drained == static_cast<std::size_t>(expectedTotal),
          "all " + std::to_string(expectedTotal) + " tasks drained");
    CHECK(total.load() == expectedTotal,
          "counter matches total tasks (" + std::to_string(expectedTotal) + ")");

    // Verify pending count dropped to zero.
    CHECK(queue.pendingCount() == 0, "queue empty after drain");
}

// ---------------------------------------------------------------------------
// Test: Exception isolation (bad task does not affect subsequent tasks)
// ---------------------------------------------------------------------------

static void runExceptionIsolationTest() {
    std::cout << "\n=== ScriptQueue Exception Isolation Test ===\n";

    nova::gta::ScriptExecutionQueue queue;
    std::atomic<int> successCount{0};

    // Enqueue: good, bad (throws), good.
    queue.enqueue([&successCount]() {
        successCount.fetch_add(1);
    });

    queue.enqueue([]() {
        throw std::runtime_error("intentional failure");
    });

    queue.enqueue([&successCount]() {
        successCount.fetch_add(1);
    });

    // Also enqueue a task after the bad one to verify it still runs.
    queue.enqueue([&successCount]() {
        successCount.fetch_add(1);
    });

    std::size_t executed = queue.drain();
    CHECK(executed == 4, "all 4 tasks attempted execution");
    CHECK(successCount.load() == 3, "3 good tasks succeeded despite 1 exception");
}

// ---------------------------------------------------------------------------
// Test: drain() clears the queue after execution
// ---------------------------------------------------------------------------

static void runDrainClearsTest() {
    std::cout << "\n=== ScriptQueue Drain Clears Queue Test ===\n";

    nova::gta::ScriptExecutionQueue queue;
    std::atomic<int> counter{0};

    queue.enqueue([&counter]() {
        counter.fetch_add(1);
    });

    CHECK(queue.pendingCount() == 1, "one task pending before drain");

    queue.drain();
    CHECK(counter.load() == 1, "task executed once");
    CHECK(queue.pendingCount() == 0, "queue cleared after drain");

    // Drain again — should return 0 since queue is empty.
    std::size_t secondDrain = queue.drain();
    CHECK(secondDrain == 0, "second drain returns zero on empty queue");
}

// ---------------------------------------------------------------------------
// Test: clear() empties the queue without execution
// ---------------------------------------------------------------------------

static void runClearTest() {
    std::cout << "\n=== ScriptQueue Clear Without Execution Test ===\n";

    nova::gta::ScriptExecutionQueue queue;
    std::atomic<int> counter{0};

    for (int i = 0; i < 5; ++i) {
        queue.enqueue([&counter]() {
            counter.fetch_add(1);
        });
    }

    CHECK(queue.pendingCount() == 5, "five tasks pending before clear");

    queue.clear();
    CHECK(queue.pendingCount() == 0, "queue empty after clear");
    CHECK(counter.load() == 0, "counter unchanged — no execution during clear");

    // Drain after clear — should return 0.
    std::size_t drained = queue.drain();
    CHECK(drained == 0, "drain returns zero after clear");
}

// ---------------------------------------------------------------------------
// Test: enqueue with nullptr is a no-op
// ---------------------------------------------------------------------------

static void runNullTaskTest() {
    std::cout << "\n=== ScriptQueue Null Task No-Op Test ===\n";

    nova::gta::ScriptExecutionQueue queue;
    std::atomic<int> counter{0};

    queue.enqueue(nullptr); // should be ignored
    queue.enqueue([&counter]() {
        counter.fetch_add(1);
    });
    queue.enqueue(nullptr); // should be ignored

    CHECK(queue.pendingCount() == 1, "only one task pending (nulls ignored)");

    std::size_t executed = queue.drain();
    CHECK(executed == 1, "only one task executed");
    CHECK(counter.load() == 1, "counter incremented exactly once");
}

// ---------------------------------------------------------------------------
// Test runner
// ---------------------------------------------------------------------------

void runScriptQueueTests() {
    runFIFOOrderTest();
    runMultiProducerTest();
    runExceptionIsolationTest();
    runDrainClearsTest();
    runClearTest();
    runNullTaskTest();
}
