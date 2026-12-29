// include/nova/input/input_manager.hpp
//
// NovaMenuFramework — Milestone 2, Component 4: Input Handling.
//
// InputManager: centralized input handling.
//
// Responsibilities:
//   - Keyboard abstraction: backends translate raw host keys into the
//     framework's KeyCode; InputManager never sees host keys.
//   - Action binding: map physical keys to NavAction (menu navigation).
//     Binding collisions are REJECTED, never silently rebinding.
//   - Press / release / repeat dispatch to an application-level
//     onAction sink (InputPhase: Press/Release/Repeat).
//   - Input state tracking, per InputSource: an action stays "pressed"
//     in the public InputState while ANY source holds it; releasing from
//     one source does not clear the action if another source still holds
//     it.
//   - Controller support: press()/release() are the direct source-level
//     path, used by the future controller backend and by tests to model
//     a gamepad (and keyboard+gamepad holding the same action).
//
// EventBus integration: attach(EventBus&) makes this InputManager the
// bus's key subscriber (the bus is single-slot per event), and detach()
// clears the bus key slots so later fires are safe no-ops.
//
// Scope (single-player / Story Mode only): no game window, no raw
// input polling, no online features.
#pragma once

#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "nova/core/events.hpp"
#include "nova/core/types.hpp"

namespace nova {

// Dispatch phase of an action event.
enum class InputPhase { Press, Release, Repeat };

// Centralized input handling for the menu framework. See the header
// comment for responsibilities. Non-copyable: it owns mutable hold state
// and, while attached, the bus's key slots.
class InputManager {
public:
    // Application-level action sink: called for every Press/Release/
    // Repeat that this manager dispatches.
    using ActionCallback = std::function<void(NavAction, InputPhase, InputSource)>;

    InputManager() = default;
    ~InputManager() = default;

    InputManager(const InputManager&) = delete;
    InputManager& operator=(const InputManager&) = delete;
    InputManager(InputManager&&) = delete;
    InputManager& operator=(InputManager&&) = delete;

    // -- Bus wiring ---------------------------------------------------

    // Become the bus's key subscriber: bus onKeyDown -> keyDown,
    // onKeyRepeat -> keyRepeat, onKeyUp -> keyUp, each forwarding the
    // KeyEvent's key and source.
    void attach(EventBus& bus);

    // Clear the bus key slots (safe no-ops afterwards) and stop
    // dispatching through the bus. Held state and bindings are kept.
    void detach();

    // -- Binding ------------------------------------------------------

    // Bind a key to an action. REJECTS the bind (returns false) if that
    // key is already bound to a DIFFERENT action — no silent rebind.
    // Binding a key to the same action it already holds is a no-op that
    // returns true. If the key is currently bound to a different action,
    // the previous binding is left untouched. Rebinding the SAME action
    // to a new key is allowed and frees the old key.
    bool bind(NavAction action, KeyCode key);

    // Unbind an action (returns whether it was bound).
    bool unbind(NavAction action);

    // Query bindings.
    bool isBound(NavAction action) const;
    std::optional<KeyCode> keyFor(NavAction action) const;
    std::optional<NavAction> actionFor(KeyCode key) const;

    // Restore the default navigation bindings and clear all hold state:
    // Up/Down/Left/Right arrows, Enter=Accept, Escape=Back, F5=ToggleMenu.
    void resetToDefaults();

// -- Custom keybindings (feature-level) ----------------------------------

    // A custom keybinding: an action name mapped to a physical key.
    struct KeyBinding {
        std::string action;
        KeyCode key{KeyCode::Unknown};
    };

    // Bind a custom feature action to a key. Returns false if the key is
    // already bound to a different custom action (collision rejection).
    bool bindCustom(const std::string& action, KeyCode key);

    // Unbind a custom action by name. Returns whether it was found.
    bool unbindCustom(const std::string& action);

    // Get the key bound to a custom action, or nullopt if unbound.
    std::optional<KeyCode> getCustomKey(const std::string& action) const;

    // Get all custom bindings as a list of (action, key) pairs.
    std::vector<KeyBinding> getAllCustomBindings() const;

    // Check if any custom action is bound to the given key.
    bool isCustomKeyBound(KeyCode key) const;

    // Save custom bindings to config under the given prefix (e.g. "keybindings").
    void saveCustomBindingsToConfig(const std::string& prefix) const;

    // Load custom bindings from config under the given prefix. Clears existing
    // custom bindings before loading. Collision-rejected binds are silently dropped.
    void loadCustomBindingsFromConfig(const std::string& prefix);

    // -- Source-level input events ------------------------------------

    // Keyboard events (the bus forwards to these with source=Keyboard).
    // keyDown always dispatches a Press (host-side edge detection, not
    // this manager, is what dedups repeats). Unbound keys are swallowed.
    void keyDown(KeyCode key, InputSource source = InputSource::Keyboard);
    void keyRepeat(KeyCode key, InputSource source = InputSource::Keyboard);
    void keyUp(KeyCode key, InputSource source = InputSource::Keyboard);

    // Controller / direct source path: an action is pressed or released
    // by a specific source. A release emits a Release event only when it
    // removes the action's last holding source; releasing an action no
    // source holds (or one held only by other sources) is a no-op.
    void press(NavAction action, InputSource source = InputSource::Gamepad);
    void release(NavAction action, InputSource source = InputSource::Gamepad);

    // -- State and dispatch sink --------------------------------------

    // Public input state: an action is "pressed" while at least one
    // source holds it.
    const InputState& state() const { return state_; }

    // Single-slot action sink (see class comment on EventBus).
    void onAction(ActionCallback cb) { action_ = std::move(cb); }

private:
    void addHolder(NavAction action, InputSource source);
    bool removeHolder(NavAction action, InputSource source);
    void rebuildState();
    void emit(NavAction action, InputPhase phase, InputSource source);
    std::optional<NavAction> actionForUnlocked(KeyCode key) const;
    void addHolderUnlocked(NavAction action, InputSource source);
    bool releaseUnlocked(NavAction action, InputSource source);
    void addBindingUnlocked(NavAction action, KeyCode key);

    std::map<NavAction, KeyCode> keyFor_;
    std::map<KeyCode, NavAction> actionFor_;
    // Custom feature-level bindings: action name -> KeyCode.
    std::map<std::string, KeyCode> customKeyFor_;
    std::map<KeyCode, std::string> customActionFor_;
    std::map<NavAction, std::set<InputSource>> held_;
    InputState state_{};
    ActionCallback action_;
    EventBus* bus_ = nullptr;
    mutable std::mutex mtx_;
};

} // namespace nova
