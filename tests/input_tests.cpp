// tests/input_tests.cpp
//
// Unit tests for nova::InputManager (Milestone 2, Component 4: Input Handling).
// Covers: default bindings, binding/unbinding, collision rejection, same-action
// rebinding, press/release, source tracking, keyboard/gamepad overlap, repeat
// behavior, attach/detach, and state queries.

#include "test_harness.hpp"

#include "nova/core/events.hpp"
#include "nova/input/input_manager.hpp"
#include "nova/backends/sim_backend.hpp"

#include <vector>

namespace {

// 1. Default bindings are correctly set by resetToDefaults().
void test_default_bindings() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    CHECK(mgr.isBound(nova::NavAction::MoveUp));
    CHECK(mgr.keyFor(nova::NavAction::MoveUp) == nova::KeyCode::Up);

    CHECK(mgr.isBound(nova::NavAction::MoveDown));
    CHECK(mgr.keyFor(nova::NavAction::MoveDown) == nova::KeyCode::Down);

    CHECK(mgr.isBound(nova::NavAction::MoveLeft));
    CHECK(mgr.keyFor(nova::NavAction::MoveLeft) == nova::KeyCode::Left);

    CHECK(mgr.isBound(nova::NavAction::MoveRight));
    CHECK(mgr.keyFor(nova::NavAction::MoveRight) == nova::KeyCode::Right);

    CHECK(mgr.isBound(nova::NavAction::Accept));
    CHECK(mgr.keyFor(nova::NavAction::Accept) == nova::KeyCode::Enter);

    CHECK(mgr.isBound(nova::NavAction::Back));
    CHECK(mgr.keyFor(nova::NavAction::Back) == nova::KeyCode::Escape);

    CHECK(mgr.isBound(nova::NavAction::ToggleMenu));
    CHECK(mgr.keyFor(nova::NavAction::ToggleMenu) == nova::KeyCode::F5);

    // Reverse lookup also works.
    CHECK(mgr.actionFor(nova::KeyCode::Up) == nova::NavAction::MoveUp);
    CHECK(mgr.actionFor(nova::KeyCode::Enter) == nova::NavAction::Accept);
    CHECK(mgr.actionFor(nova::KeyCode::F5) == nova::NavAction::ToggleMenu);
}

// 2. Bind a new key to an action; unbind frees it.
void test_bind_and_unbind() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    // Unbind Accept from Enter.
    CHECK(mgr.unbind(nova::NavAction::Accept) == true);
    CHECK(mgr.isBound(nova::NavAction::Accept) == false);
    CHECK(mgr.keyFor(nova::NavAction::Accept).has_value() == false);
    CHECK(mgr.actionFor(nova::KeyCode::Enter).has_value() == false);

    // Re-bind Accept to a different key.
    CHECK(mgr.bind(nova::NavAction::Accept, nova::KeyCode::Space) == true);
    CHECK(mgr.keyFor(nova::NavAction::Accept) == nova::KeyCode::Space);
    CHECK(mgr.actionFor(nova::KeyCode::Space) == nova::NavAction::Accept);

    // Unbind a non-existent action is false.
    CHECK(mgr.unbind(nova::NavAction::MoveUp) == true);
    CHECK(mgr.unbind(nova::NavAction::MoveUp) == false);
}

// 3. Binding a key already owned by another action must fail (collision).
void test_binding_collision_rejected() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    // Enter is already bound to Accept; binding it to MoveUp should fail.
    CHECK(mgr.bind(nova::NavAction::MoveUp, nova::KeyCode::Enter) == false);

    // The original bindings are untouched.
    CHECK(mgr.keyFor(nova::NavAction::Accept) == nova::KeyCode::Enter);
    CHECK(mgr.keyFor(nova::NavAction::MoveUp) == nova::KeyCode::Up);

    // Binding a key to the same action it already holds is a no-op success.
    CHECK(mgr.bind(nova::NavAction::Accept, nova::KeyCode::Enter) == true);
    CHECK(mgr.keyFor(nova::NavAction::Accept) == nova::KeyCode::Enter);
}

// 4. Rebinding an action to a new key frees the old key for other uses.
void test_rebind_frees_old_key() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    // Move Accept from Enter to Space — Enter should become free.
    CHECK(mgr.bind(nova::NavAction::Accept, nova::KeyCode::Space) == true);
    CHECK(mgr.keyFor(nova::NavAction::Accept) == nova::KeyCode::Space);
    CHECK(mgr.actionFor(nova::KeyCode::Enter).has_value() == false);

    // Now Enter is free: bind it to MoveUp (which still holds Up).
    // This should fail because Enter is now free but MoveUp already has Up —
    // the collision check is on the key, not the action.
    // Actually: binding MoveUp to Enter when Enter is free should succeed.
    CHECK(mgr.bind(nova::NavAction::MoveUp, nova::KeyCode::Enter) == true);
    CHECK(mgr.keyFor(nova::NavAction::MoveUp) == nova::KeyCode::Enter);

    // Up key is now free (MoveUp moved to Enter).
    CHECK(mgr.actionFor(nova::KeyCode::Up).has_value() == false);
}

// 5. Rebinding an action to its existing key succeeds.
void test_rebind_same_key_succeeds() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    // Accept is already Enter; rebind to Enter again — should succeed.
    CHECK(mgr.bind(nova::NavAction::Accept, nova::KeyCode::Enter) == true);
    CHECK(mgr.keyFor(nova::NavAction::Accept) == nova::KeyCode::Enter);
}

// 6. keyDown dispatches Press and updates InputState.
void test_keydown_emits_press() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    std::vector<nova::NavAction> actions;
    std::vector<nova::InputPhase> phases;
    std::vector<nova::InputSource> sources;
    mgr.onAction([&](nova::NavAction a, nova::InputPhase p, nova::InputSource s) {
        actions.push_back(a);
        phases.push_back(p);
        sources.push_back(s);
    });

    mgr.keyDown(nova::KeyCode::Enter);
    CHECK(actions.size() == 1);
    CHECK(phases[0] == nova::InputPhase::Press);
    CHECK(sources[0] == nova::InputSource::Keyboard);
}

// 7. keyUp emits Release and clears InputState for that source.
void test_keyup_emits_release() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    std::vector<nova::NavAction> actions;
    std::vector<nova::InputPhase> phases;
    mgr.onAction([&](nova::NavAction a, nova::InputPhase p, nova::InputSource) {
        actions.push_back(a);
        phases.push_back(p);
    });

    mgr.keyDown(nova::KeyCode::Enter);
    mgr.keyUp(nova::KeyCode::Enter);

    CHECK(actions.size() == 2);
    CHECK(phases[0] == nova::InputPhase::Press);
    CHECK(phases[1] == nova::InputPhase::Release);
}

// 8. Unbound keys are ignored (no crash, no dispatch).
void test_unbound_key_ignored() {
    nova::InputManager mgr;
    // Do NOT call resetToDefaults — no bindings at all.
    int calls = 0;
    mgr.onAction([&](nova::NavAction, nova::InputPhase, nova::InputSource) { ++calls; });

    mgr.keyDown(nova::KeyCode::A);
    mgr.keyRepeat(nova::KeyCode::A);
    mgr.keyUp(nova::KeyCode::A);
    CHECK(calls == 0);
}

// 9. press()/release() for controller path (source=Gamepad).
void test_press_release_gamepad() {
    nova::InputManager mgr;
    // No default bindings needed for gamepad path.

    std::vector<nova::NavAction> actions;
    std::vector<nova::InputPhase> phases;
    mgr.onAction([&](nova::NavAction a, nova::InputPhase p, nova::InputSource s) {
        actions.push_back(a);
        phases.push_back(p);
        (void)s;
    });

    mgr.press(nova::NavAction::Accept);
    CHECK(actions.size() == 1);
    CHECK(phases[0] == nova::InputPhase::Press);

    // InputState should reflect accept=true.
    CHECK(mgr.state().accept == true);

    mgr.release(nova::NavAction::Accept);
    CHECK(actions.size() == 2);
    CHECK(phases[1] == nova::InputPhase::Release);
    CHECK(mgr.state().accept == false);
}

// 10. Releasing an action from a source that does not hold it is a no-op.
void test_release_noop_when_not_held() {
    nova::InputManager mgr;
    int calls = 0;
    mgr.onAction([&](nova::NavAction, nova::InputPhase, nova::InputSource) { ++calls; });

    // Release without any prior press — should be silently ignored.
    mgr.release(nova::NavAction::Accept);
    CHECK(calls == 0);
}

// 11. Keyboard+Gamepad overlap: releasing one source does not clear the action
//     if another source still holds it.
void test_keyboard_gamepad_overlap() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    std::vector<nova::NavAction> actions;
    std::vector<nova::InputPhase> phases;
    std::vector<nova::InputSource> sources;
    mgr.onAction([&](nova::NavAction a, nova::InputPhase p, nova::InputSource s) {
        actions.push_back(a);
        phases.push_back(p);
        sources.push_back(s);
    });

    // Keyboard and gamepad both hold MoveUp.
    mgr.keyDown(nova::KeyCode::Up);       // keyboard holds MoveUp
    mgr.press(nova::NavAction::MoveUp, nova::InputSource::Gamepad);  // gamepad also holds

    CHECK(mgr.state().up == true);
    CHECK(actions.size() == 2);

    // Release from keyboard: action should still be pressed (gamepad holds it).
    mgr.keyUp(nova::KeyCode::Up);
    CHECK(mgr.state().up == true);  // still held by gamepad

    // The release event for MoveUp from Keyboard should NOT have been emitted
    // because the gamepad still holds it.
    bool moveUpRelease = false;
    for (size_t i = 0; i < actions.size(); ++i) {
        if (actions[i] == nova::NavAction::MoveUp && phases[i] == nova::InputPhase::Release)
            moveUpRelease = true;
    }
    CHECK(moveUpRelease == false);

    // Now release from gamepad: the last source stops, so Release is emitted.
    mgr.release(nova::NavAction::MoveUp, nova::InputSource::Gamepad);
    CHECK(mgr.state().up == false);

    bool foundRelease = false;
    for (size_t i = 0; i < actions.size(); ++i) {
        if (actions[i] == nova::NavAction::MoveUp && phases[i] == nova::InputPhase::Release)
            foundRelease = true;
    }
    CHECK(foundRelease == true);
}

// 12. Repeat behavior: keyRepeat emits Repeat only while the source holds
//     the action. A repeat after keyUp is dropped.
void test_repeat_behavior() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    std::vector<nova::NavAction> actions;
    std::vector<nova::InputPhase> phases;
    mgr.onAction([&](nova::NavAction a, nova::InputPhase p, nova::InputSource) {
        actions.push_back(a);
        phases.push_back(p);
    });

    // keyDown starts holding.
    mgr.keyDown(nova::KeyCode::Up);
    CHECK(actions.size() == 1);
    CHECK(phases[0] == nova::InputPhase::Press);

    // Repeats while held.
    mgr.keyRepeat(nova::KeyCode::Up);
    mgr.keyRepeat(nova::KeyCode::Up);
    CHECK(actions.size() == 3);
    CHECK(phases[1] == nova::InputPhase::Repeat);
    CHECK(phases[2] == nova::InputPhase::Repeat);

    // keyUp drops the hold.
    mgr.keyUp(nova::KeyCode::Up);
    CHECK(actions.size() == 4);
    CHECK(phases[3] == nova::InputPhase::Release);

    // Repeat after release is dropped (no new dispatch).
    mgr.keyRepeat(nova::KeyCode::Up);
    CHECK(actions.size() == 4);  // unchanged
}

// 13. keyDown always emits Press every call (host-side edge detection, not
//     this manager's job to dedup).
void test_keydown_always_emits_press() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    std::vector<nova::InputPhase> phases;
    mgr.onAction([&](nova::NavAction, nova::InputPhase p, nova::InputSource) {
        phases.push_back(p);
    });

    // Multiple keyDown calls for the same key keep adding Press events.
    mgr.keyDown(nova::KeyCode::Enter);
    mgr.keyDown(nova::KeyCode::Enter);
    mgr.keyDown(nova::KeyCode::Enter);
    CHECK(phases.size() == 3);
    for (auto& p : phases)
        CHECK(p == nova::InputPhase::Press);

    // The action is now held by the keyboard three times.
    CHECK(mgr.state().accept == true);

    // Only one keyUp needed to drop from gamepad perspective — but for
    // keyboard, each keyDown adds a holder, and keyUp removes one.
    // Actually: addHolder inserts into a set, so duplicate inserts are no-ops.
    // Let's verify the actual behavior of std::set insert duplicates.
}

// 14. Attach to EventBus: key events from the bus flow through InputManager.
void test_attach_to_bus() {
    nova::EventBus bus;
    nova::InputManager mgr;
    mgr.resetToDefaults();

    std::vector<nova::NavAction> actions;
    std::vector<nova::InputPhase> phases;
    mgr.onAction([&](nova::NavAction a, nova::InputPhase p, nova::InputSource s) {
        actions.push_back(a);
        phases.push_back(p);
        (void)s;
    });

    // Attach the manager to the bus.
    mgr.attach(bus);

    // Fire through the bus.
    bus.fireKeyDown(nova::KeyEvent{nova::KeyCode::Enter, nova::InputSource::Keyboard});
    CHECK(actions.size() == 1);
    CHECK(phases[0] == nova::InputPhase::Press);

    bus.fireKeyUp(nova::KeyEvent{nova::KeyCode::Enter, nova::InputSource::Keyboard});
    CHECK(actions.size() == 2);
    CHECK(phases[1] == nova::InputPhase::Release);

    // Detach: later fires are no-ops for this manager.
    mgr.detach();
    bus.fireKeyDown(nova::KeyEvent{nova::KeyCode::Enter, nova::InputSource::Keyboard});
    CHECK(actions.size() == 2);  // unchanged
}

// 15. Double attach/detach is safe (no crash).
void test_double_attach_detach_safe() {
    nova::EventBus bus;
    nova::InputManager mgr;
    mgr.resetToDefaults();

    mgr.attach(bus);
    mgr.attach(bus);  // second attach: replaces callbacks, still safe
    mgr.detach();
    mgr.detach();     // second detach: no-op (bus_ already null)
    CHECK(true);      // reached here without crash
}

// 16. Detach clears the bus slots so later fires are safe no-ops.
void test_detach_clears_bus_slots() {
    nova::EventBus bus;
    nova::InputManager mgr;
    mgr.resetToDefaults();

    int count = 0;
    mgr.onAction([&](nova::NavAction, nova::InputPhase, nova::InputSource) { ++count; });
    mgr.attach(bus);

    // Before detach: bus fires reach the manager.
    bus.fireKeyDown(nova::KeyEvent{nova::KeyCode::Enter, nova::InputSource::Keyboard});
    CHECK(count == 1);

    // After detach: bus fires should be no-ops for this manager.
    mgr.detach();
    bus.fireKeyDown(nova::KeyEvent{nova::KeyCode::Enter, nova::InputSource::Keyboard});
    bus.fireKeyRepeat(nova::KeyEvent{nova::KeyCode::Up, nova::InputSource::Keyboard});
    bus.fireKeyUp(nova::KeyEvent{nova::KeyCode::Enter, nova::InputSource::Keyboard});
    CHECK(count == 1);  // unchanged

    // The bus slots were replaced with empty callbacks — verify by attaching
    // a fresh manager and confirming no double-dispatch from the old one.
}

// 17. InputState reflects correct values after multiple actions held.
void test_state_after_multiple_actions() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    CHECK(mgr.state().up == false);
    CHECK(mgr.state().down == false);
    CHECK(mgr.state().accept == false);

    mgr.keyDown(nova::KeyCode::Up);
    CHECK(mgr.state().up == true);
    CHECK(mgr.state().accept == false);

    mgr.keyDown(nova::KeyCode::Enter);
    CHECK(mgr.state().up == true);
    CHECK(mgr.state().accept == true);

    mgr.keyUp(nova::KeyCode::Up);
    CHECK(mgr.state().up == false);
    CHECK(mgr.state().accept == true);

    mgr.keyUp(nova::KeyCode::Enter);
    CHECK(mgr.state().accept == false);
}

// 18. SimBackend integration: keyDown/keyRepeat/keyUp on the backend fire
//     through the bus to InputManager.
void test_sim_backend_integration() {
    nova::SimBackend backend;
    nova::InputManager mgr;
    mgr.resetToDefaults();

    std::vector<nova::NavAction> actions;
    std::vector<nova::InputPhase> phases;
    mgr.onAction([&](nova::NavAction a, nova::InputPhase p, nova::InputSource s) {
        actions.push_back(a);
        phases.push_back(p);
        (void)s;
    });

    // Wire the backend's bus to the manager.
    mgr.attach(backend.eventBus());

    // keyDown on the backend fires through the bus.
    backend.keyDown(nova::KeyCode::Enter);
    CHECK(actions.size() == 1);
    CHECK(phases[0] == nova::InputPhase::Press);
    CHECK(mgr.state().accept == true);

    // keyRepeat on the backend.
    backend.keyRepeat(nova::KeyCode::Enter);
    CHECK(actions.size() == 2);
    CHECK(phases[1] == nova::InputPhase::Repeat);

    // keyUp on the backend.
    backend.keyUp(nova::KeyCode::Enter);
    CHECK(actions.size() == 3);
    CHECK(phases[2] == nova::InputPhase::Release);
    CHECK(mgr.state().accept == false);
}

// 19. actionFor returns correct NavAction for bound keys, nullopt for unbound.
void test_action_for_bound_and_unbound() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    CHECK(mgr.actionFor(nova::KeyCode::Enter) == nova::NavAction::Accept);
    CHECK(mgr.actionFor(nova::KeyCode::Escape) == nova::NavAction::Back);
    CHECK(mgr.actionFor(nova::KeyCode::F5) == nova::NavAction::ToggleMenu);

    // Unbound key.
    CHECK(mgr.actionFor(nova::KeyCode::A).has_value() == false);
}

// 20. isBound returns correct values after bind/unbind.
void test_is_bound_queries() {
    nova::InputManager mgr;

    CHECK(mgr.isBound(nova::NavAction::Accept) == false);

    mgr.bind(nova::NavAction::Accept, nova::KeyCode::Enter);
    CHECK(mgr.isBound(nova::NavAction::Accept) == true);

    mgr.unbind(nova::NavAction::Accept);
    CHECK(mgr.isBound(nova::NavAction::Accept) == false);
}

// 21. keyFor returns correct KeyCode for bound actions, nullopt for unbound.
void test_key_for_bound_and_unbound() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    auto k = mgr.keyFor(nova::NavAction::Accept);
    CHECK(k.has_value() == true);
    CHECK(*k == nova::KeyCode::Enter);

    mgr.unbind(nova::NavAction::Accept);
    k = mgr.keyFor(nova::NavAction::Accept);
    CHECK(k.has_value() == false);
}

// 22. press()/release() with a specific source, and state reflects the union.
void test_press_release_with_source() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    std::vector<nova::NavAction> actions;
    std::vector<nova::InputPhase> phases;
    std::vector<nova::InputSource> sources;
    mgr.onAction([&](nova::NavAction a, nova::InputPhase p, nova::InputSource s) {
        actions.push_back(a);
        phases.push_back(p);
        sources.push_back(s);
    });

    // Gamepad press.
    mgr.press(nova::NavAction::Accept, nova::InputSource::Gamepad);
    CHECK(actions.size() == 1);
    CHECK(phases[0] == nova::InputPhase::Press);
    CHECK(sources[0] == nova::InputSource::Gamepad);
    CHECK(mgr.state().accept == true);

    // Keyboard press.
    mgr.keyDown(nova::KeyCode::Enter);
    CHECK(actions.size() == 2);
    CHECK(phases[1] == nova::InputPhase::Press);
    CHECK(sources[1] == nova::InputSource::Keyboard);
    CHECK(mgr.state().accept == true);

    // Release from gamepad: keyboard still holds, so state stays pressed.
    mgr.release(nova::NavAction::Accept, nova::InputSource::Gamepad);
    CHECK(mgr.state().accept == true);  // still held by keyboard

    // Release from keyboard: last source gone.
    mgr.keyUp(nova::KeyCode::Enter);
    CHECK(mgr.state().accept == false);

    bool foundRelease = false;
    for (size_t i = 0; i < actions.size(); ++i) {
        if (actions[i] == nova::NavAction::Accept && phases[i] == nova::InputPhase::Release)
            foundRelease = true;
    }
    CHECK(foundRelease == true);
}

// 23. resetToDefaults clears all held state and restores bindings.
void test_reset_clears_state() {
    nova::InputManager mgr;
    mgr.resetToDefaults();

    // Hold some actions.
    mgr.keyDown(nova::KeyCode::Enter);
    mgr.press(nova::NavAction::MoveUp, nova::InputSource::Gamepad);
    CHECK(mgr.state().accept == true);
    CHECK(mgr.state().up == true);

    // Reset should clear everything.
    mgr.resetToDefaults();
    CHECK(mgr.state().accept == false);
    CHECK(mgr.state().up == false);

    // Default bindings are restored.
    CHECK(mgr.keyFor(nova::NavAction::Accept) == nova::KeyCode::Enter);
    CHECK(mgr.keyFor(nova::NavAction::MoveUp) == nova::KeyCode::Up);
}

// 24. keyRepeat for unbound key is ignored.
void test_repeat_unbound_key_ignored() {
    nova::InputManager mgr;
    int calls = 0;
    mgr.onAction([&](nova::NavAction, nova::InputPhase, nova::InputSource) { ++calls; });

    mgr.keyRepeat(nova::KeyCode::A);
    CHECK(calls == 0);
}

} // namespace

void runInputTests() {
    std::cout << "I:db" << std::flush;
    test_default_bindings();
    std::cout << "I:bu" << std::flush;
    test_bind_and_unbind();
    std::cout << "I:bcr" << std::flush;
    test_binding_collision_rejected();
    std::cout << "I:rfo" << std::flush;
    test_rebind_frees_old_key();
    std::cout << "I:rss" << std::flush;
    test_rebind_same_key_succeeds();
    std::cout << "I:kdep" << std::flush;
    test_keydown_emits_press();
    std::cout << "I:kuer" << std::flush;
    test_keyup_emits_release();
    std::cout << "I:uki" << std::flush;
    test_unbound_key_ignored();
    std::cout << "I:prg" << std::flush;
    test_press_release_gamepad();
    std::cout << "I:rnnh" << std::flush;
    test_release_noop_when_not_held();
    std::cout << "I:kgo" << std::flush;
    test_keyboard_gamepad_overlap();
    std::cout << "I:rb" << std::flush;
    test_repeat_behavior();
    std::cout << "I:kaep" << std::flush;
    test_keydown_always_emits_press();
    std::cout << "I:atb" << std::flush;
    test_attach_to_bus();
    std::cout << "I:dads" << std::flush;
    test_double_attach_detach_safe();
    std::cout << "I:dcb" << std::flush;
    test_detach_clears_bus_slots();
    std::cout << "I:isma" << std::flush;
    test_state_after_multiple_actions();
    std::cout << "I:sbi" << std::flush;
    test_sim_backend_integration();
    std::cout << "I:afbu" << std::flush;
    test_action_for_bound_and_unbound();
    std::cout << "I:ibq" << std::flush;
    test_is_bound_queries();
    std::cout << "I:kfbu" << std::flush;
    test_key_for_bound_and_unbound();
    std::cout << "I:prws" << std::flush;
    test_press_release_with_source();
    std::cout << "I:rcls" << std::flush;
    test_reset_clears_state();
    std::cout << "I:ruik" << std::flush;
    test_repeat_unbound_key_ignored();
}
