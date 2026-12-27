// tests/event_bus_tests.cpp
//
// Unit tests for the event bus in nova/core/events.hpp.
// Lightweight assertion harness, standard C++17, no external libraries.
//
// Each test uses its own fresh EventBus instance so tests are fully isolated.

#include "test_harness.hpp"

#include "nova/core/events.hpp"

#include <string>

namespace {

// 1. Register and invoke the update callback.
void test_update_register_and_fire() {
    nova::EventBus bus;
    int calls = 0;
    bus.onUpdate([&calls]() { ++calls; });

    CHECK(calls == 0);            // not fired yet
    bus.fireUpdate();
    CHECK(calls == 1);
    bus.fireUpdate();
    bus.fireUpdate();
    CHECK(calls == 3);            // fires every time
}

// 2. Register and invoke the draw callback.
void test_draw_register_and_fire() {
    nova::EventBus bus;
    bool drew = false;
    bus.onDraw([&drew]() { drew = true; });

    CHECK(drew == false);
    bus.fireDraw();
    CHECK(drew == true);
}

// 3. Register and invoke the keyDown callback.
void test_keydown_register_and_fire() {
    nova::EventBus bus;
    int presses = 0;
    nova::KeyCode capturedKey{nova::KeyCode::Unknown};
    nova::InputSource capturedSrc{nova::InputSource::Unknown};
    bus.onKeyDown([&presses, &capturedKey, &capturedSrc](nova::KeyEvent ev) {
        ++presses;
        capturedKey = ev.key;
        capturedSrc = ev.source;
    });

    CHECK(presses == 0);
    bus.fireKeyDown(nova::KeyEvent{nova::KeyCode::Enter, nova::InputSource::Keyboard});
    CHECK(presses == 1);
    CHECK(capturedKey == nova::KeyCode::Enter);
    CHECK(capturedSrc == nova::InputSource::Keyboard);
    bus.fireKeyDown(nova::KeyEvent{nova::KeyCode::Escape, nova::InputSource::Gamepad});
    CHECK(presses == 2);
    CHECK(capturedKey == nova::KeyCode::Escape);
    CHECK(capturedSrc == nova::InputSource::Gamepad);
}

// 4. Register and invoke the keyRepeat callback.
void test_keyrepeat_register_and_fire() {
    nova::EventBus bus;
    int repeats = 0;
    nova::KeyCode capturedKey{nova::KeyCode::Unknown};
    bus.onKeyRepeat([&repeats, &capturedKey](nova::KeyEvent ev) {
        ++repeats;
        capturedKey = ev.key;
    });

    CHECK(repeats == 0);
    bus.fireKeyRepeat(nova::KeyEvent{nova::KeyCode::Up, nova::InputSource::Keyboard});
    CHECK(repeats == 1);
    CHECK(capturedKey == nova::KeyCode::Up);
    bus.fireKeyRepeat(nova::KeyEvent{nova::KeyCode::Down, nova::InputSource::Gamepad});
    CHECK(repeats == 2);
    CHECK(capturedKey == nova::KeyCode::Down);
}

// 5. Callbacks capture context: the closure's state is exactly what
//    the bus delivers (callbacks are zero-argument, so any
//    "arguments" flow in through the capture).
void test_callback_captures_observed() {
    nova::EventBus bus;
    int value = 41;
    int seen = -1;
    bus.onUpdate([&]() { seen = value; });

    value = 100;                  // closure observes the updated capture
    bus.fireUpdate();
    CHECK(seen == 100);

    std::string label = "first";
    std::string captured;
    bus.onDraw([&label, &captured]() { captured = label; });
    label = "second";
    bus.fireDraw();
    CHECK(captured == "second");
}

// 6. Firing with no callback registered is a safe no-op (no crash, no side effects).
void test_fire_without_callbacks_is_safe() {
    nova::EventBus bus;
    int side = 0;
    bus.fireUpdate();
    bus.fireDraw();
    bus.fireKeyDown(nova::KeyEvent{});
    bus.fireKeyRepeat(nova::KeyEvent{});
    CHECK(side == 0);             // reached here: no crash, no side effects

    // Still fine after registering one callback but firing other slots.
    bus.onUpdate([&side]() { ++side; });
    bus.fireDraw();              // draw slot empty: safe
    bus.fireKeyDown(nova::KeyEvent{});   // keydown slot empty: safe
    bus.fireKeyRepeat(nova::KeyEvent{}); // keyrepeat slot empty: safe
    CHECK(side == 0);
    bus.fireUpdate();
    CHECK(side == 1);
}

// 7. Re-registering a slot replaces the previous callback (single slot, last wins).
void test_callback_replacement() {
    nova::EventBus bus;
    int a = 0;
    int b = 0;

    bus.onUpdate([&a]() { ++a; });
    bus.fireUpdate();
    CHECK(a == 1);

    // Replace the update callback: old one must no longer fire.
    bus.onUpdate([&b]() { ++b; });
    bus.fireUpdate();
    bus.fireUpdate();
    CHECK(b == 2);
    CHECK(a == 1);                // old callback no longer invoked

    // Replacement works for every slot independently.
    int c = 0;
    int d = 0;
    bus.onDraw([&c]() { ++c; });
    bus.onKeyDown([&d](nova::KeyEvent) { ++d; });
    bus.onKeyRepeat([&c](nova::KeyEvent) { ++c; });   // replace keyrepeat slot (was empty)
    bus.onDraw([&d]() { ++d; });        // replace draw slot

    bus.fireDraw();
    bus.fireKeyDown(nova::KeyEvent{});
    bus.fireKeyRepeat(nova::KeyEvent{});
    CHECK(d == 2);                // draw (replaced) + keydown
    CHECK(c == 1);                // keyrepeat only
}

} // namespace

void runEventBusTests() {
    test_update_register_and_fire();
    test_draw_register_and_fire();
    test_keydown_register_and_fire();
    test_keyrepeat_register_and_fire();
    test_callback_captures_observed();
    test_fire_without_callbacks_is_safe();
    test_callback_replacement();
}
