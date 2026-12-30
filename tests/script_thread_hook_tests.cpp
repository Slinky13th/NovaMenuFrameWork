// tests/script_thread_hook_tests.cpp
//
// NovaMenuFramework — Unit tests for ScriptThreadHook (simulateTick).

#include "test_harness.hpp"
#include "nova/gta/script_thread_hook.hpp"

#include <atomic>
#include <functional>
#include <cstdint>
#include <cstddef>

static void testHookInitialization() {
    nova::gta::ScriptThreadHook hook;
    CHECK(hook.isInstalled() == false);
    CHECK(hook.getTickCount() == 0);
}

static void testHookInstallUninstall() {
    nova::gta::ScriptThreadHook hook;
    CHECK(hook.isInstalled() == false);

    bool installed = hook.install("");
    CHECK(installed == true);
    CHECK(hook.isInstalled() == true);

    hook.uninstall();
    CHECK(hook.isInstalled() == false);
}

static void testSimulateTickInvokesCallback() {
    nova::gta::ScriptThreadHook hook;
    std::atomic<std::uint64_t> receivedTickCount{0};

    hook.setTickCallback([&receivedTickCount](std::uint64_t tick) {
        receivedTickCount.store(tick);
    });

    hook.install("");
    std::size_t count = hook.simulateTick();
    CHECK(count == 1);
    CHECK(receivedTickCount.load() == 1);
    CHECK(hook.getTickCount() == 1);
}

static void testSimulateTickMultipleCalls() {
    nova::gta::ScriptThreadHook hook;
    std::atomic<std::size_t> callCount{0};

    hook.setTickCallback([&callCount](std::uint64_t) {
        callCount++;
    });

    hook.install("");
    for (int i = 0; i < 10; ++i) {
        hook.simulateTick();
    }

    CHECK(callCount.load() == 10);
    CHECK(hook.getTickCount() == 10);
}

static void testSimulateTickNoCallbackRegistered() {
    nova::gta::ScriptThreadHook hook;

    std::size_t count = hook.simulateTick();
    CHECK(count == 0);
    CHECK(hook.getTickCount() == 0);
}

static void testSimulateTickUninstalled() {
    nova::gta::ScriptThreadHook hook;
    std::atomic<std::uint64_t> receivedTickCount{0};

    hook.setTickCallback([&receivedTickCount](std::uint64_t tick) {
        receivedTickCount.store(tick);
    });

    hook.uninstall();

    std::size_t count = hook.simulateTick();
    CHECK(count == 0);
    CHECK(receivedTickCount.load() == 0);
    CHECK(hook.getTickCount() == 0);
}

static void testSimulateTickCallbackReceivesCorrectCount() {
    nova::gta::ScriptThreadHook hook;
    std::uint64_t lastReceived = 0;

    hook.setTickCallback([&lastReceived](std::uint64_t tick) {
        lastReceived = tick;
    });

    hook.install("");
    for (int i = 1; i <= 5; ++i) {
        hook.simulateTick();
        CHECK(lastReceived == static_cast<std::uint64_t>(i));
    }
}

static void testSimulateTickReturnsZeroWhenNotInstalled() {
    nova::gta::ScriptThreadHook hook;
    std::atomic<int> callbackInvoked{0};

    hook.setTickCallback([&callbackInvoked](std::uint64_t) {
        callbackInvoked++;
    });

    CHECK(hook.simulateTick() == 0);
    CHECK(callbackInvoked.load() == 0);
}

static void testInstallAfterUninstall() {
    nova::gta::ScriptThreadHook hook;
    std::atomic<std::uint64_t> receivedTickCount{0};

    hook.setTickCallback([&receivedTickCount](std::uint64_t tick) {
        receivedTickCount.store(tick);
    });

    hook.install("");
    CHECK(hook.simulateTick() == 1);
    CHECK(receivedTickCount.load() == 1);

    hook.uninstall();
    CHECK(hook.simulateTick() == 0);

    hook.install("");
    CHECK(hook.simulateTick() == 1);
    // Tick count should continue incrementing (not reset).
    CHECK(hook.getTickCount() == 2);
}

static void testSimulateTickWithLambdaCapturingThis() {
    nova::gta::ScriptThreadHook hook;
    int customState = 42;

    hook.setTickCallback([&customState](std::uint64_t) {
        customState += 10;
    });

    hook.install("");
    hook.simulateTick();
    CHECK(customState == 52);
}

void runScriptThreadHookTests() {
    testHookInitialization();
    testHookInstallUninstall();
    testSimulateTickInvokesCallback();
    testSimulateTickMultipleCalls();
    testSimulateTickNoCallbackRegistered();
    testSimulateTickUninstalled();
    testSimulateTickCallbackReceivesCorrectCount();
    testSimulateTickReturnsZeroWhenNotInstalled();
    testInstallAfterUninstall();
    testSimulateTickWithLambdaCapturingThis();
}
