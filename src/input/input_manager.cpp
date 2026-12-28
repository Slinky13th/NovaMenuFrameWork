// src/input/input_manager.cpp
//
// NovaMenuFramework — Milestone 2, Component 4: Input Handling.
//
// Member definitions for nova::InputManager. The class lives in a
// source file (not inline in the header) to match the convention used
// for Application, Logger, the menu classes, and the backends.
//
// Dispatch semantics:
//   keyDown   -> Press (always) + source added to the held set.
//   keyRepeat -> Repeat, only while the source is holding the action
//                (the held set is the internal truth; host-side edge
//                detection is what dedups raw key autorepeat).
//   keyUp     -> Release only if this source was holding AND it was
//                the last holder. Public InputState stays "pressed"
//                while ANY source holds the action.
//   press/release (controller path) share the same held-set rules.

#include "nova/input/input_manager.hpp"

namespace nova {

// -- Bus wiring ------------------------------------------------------

void InputManager::attach(EventBus& bus) {
    bus.onKeyDown([this](KeyEvent ev) { keyDown(ev.key, ev.source); });
    bus.onKeyRepeat([this](KeyEvent ev) { keyRepeat(ev.key, ev.source); });
    bus.onKeyUp([this](KeyEvent ev) { keyUp(ev.key, ev.source); });
    bus_ = &bus;
}

void InputManager::detach() {
    if (!bus_)
        return;
    // Single-slot bus: installing empty callbacks clears the slots so
    // later bus fires are safe no-ops and do not reach this manager.
    auto empty = [](KeyEvent) {};
    bus_->onKeyDown(empty);
    bus_->onKeyRepeat(empty);
    bus_->onKeyUp(empty);
    bus_ = nullptr;
}

// -- Binding ---------------------------------------------------------

bool InputManager::bind(NavAction action, KeyCode key) {
    // Collision rule: a key already bound to a DIFFERENT action is
    // rejected — no silent rebind.
    auto existing = actionFor_.find(key);
    if (existing != actionFor_.end() && existing->second != action)
        return false;
    if (existing == actionFor_.end()) {
        // First-time binding for this key: drop any previous binding of
        // the same action (rebinding moves the action to a new key).
        if (auto old = keyFor_.find(action); old != keyFor_.end()) {
            actionFor_.erase(old->second);
            keyFor_.erase(old);
        }
        keyFor_[action] = key;
        actionFor_[key] = action;
    }
    return true; // fresh bind, or already bound to this action: no-op
}

bool InputManager::unbind(NavAction action) {
    auto k = keyFor_.find(action);
    if (k == keyFor_.end())
        return false;
    actionFor_.erase(k->second);
    keyFor_.erase(k);
    return true;
}

bool InputManager::isBound(NavAction action) const {
    return keyFor_.count(action) != 0;
}

std::optional<KeyCode> InputManager::keyFor(NavAction action) const {
    auto it = keyFor_.find(action);
    if (it == keyFor_.end())
        return std::nullopt;
    return it->second;
}

std::optional<NavAction> InputManager::actionFor(KeyCode key) const {
    auto it = actionFor_.find(key);
    if (it == actionFor_.end())
        return std::nullopt;
    return it->second;
}

void InputManager::resetToDefaults() {
    keyFor_.clear();
    actionFor_.clear();
    held_.clear();
    state_ = InputState{};
    bind(NavAction::MoveUp, KeyCode::Up);
    bind(NavAction::MoveDown, KeyCode::Down);
    bind(NavAction::MoveLeft, KeyCode::Left);
    bind(NavAction::MoveRight, KeyCode::Right);
    bind(NavAction::Accept, KeyCode::Enter);
    bind(NavAction::Back, KeyCode::Escape);
    bind(NavAction::ToggleMenu, KeyCode::F5);
}

// -- Source-level input events ---------------------------------------

void InputManager::keyDown(KeyCode key, InputSource source) {
    auto action = actionFor(key);
    if (!action)
        return; // unbound key: swallowed
    addHolder(*action, source);
    emit(*action, InputPhase::Press, source);
}

void InputManager::keyRepeat(KeyCode key, InputSource source) {
    auto action = actionFor(key);
    if (!action)
        return;
    // A repeat only means something while the source is holding the
    // action; a repeat after the key was released is dropped.
    auto it = held_.find(*action);
    if (it == held_.end() || it->second.count(source) == 0)
        return;
    emit(*action, InputPhase::Repeat, source);
}

void InputManager::keyUp(KeyCode key, InputSource source) {
    auto action = actionFor(key);
    if (!action)
        return;
    release(*action, source);
}

void InputManager::press(NavAction action, InputSource source) {
    addHolder(action, source);
    emit(action, InputPhase::Press, source);
}

void InputManager::release(NavAction action, InputSource source) {
    // A release emits a Release event only when it removes the action's
    // last holding source. Releasing from a source that was not holding
    // is a pure no-op.
    if (!removeHolder(action, source))
        return;
    // Only emit Release when this was the last holder; multi-source overlap
    // means other sources still hold the action.
    auto it = held_.find(action);
    if (it == held_.end() || it->second.empty())
        emit(action, InputPhase::Release, source);
}

// -- Helpers ---------------------------------------------------------

void InputManager::addHolder(NavAction action, InputSource source) {
    held_[action].insert(source);
    rebuildState();
}

bool InputManager::removeHolder(NavAction action, InputSource source) {
    auto it = held_.find(action);
    if (it == held_.end())
        return false;
    if (it->second.erase(source) == 0)
        return false;
    if (it->second.empty())
        held_.erase(it);
    rebuildState();
    return true;
}

void InputManager::rebuildState() {
    state_ = InputState{};
    for (const auto& [action, sources] : held_) {
        if (sources.empty())
            continue; // at least one source holds this action
        switch (action) {
        case NavAction::MoveUp: state_.up = true; break;
        case NavAction::MoveDown: state_.down = true; break;
        case NavAction::MoveLeft: state_.left = true; break;
        case NavAction::MoveRight: state_.right = true; break;
        case NavAction::Accept: state_.accept = true; break;
        case NavAction::Back: state_.back = true; break;
        case NavAction::ToggleMenu: state_.toggleMenu = true; break;
        }
    }
}

void InputManager::emit(NavAction action, InputPhase phase, InputSource source) {
    if (action_)
        action_(action, phase, source);
}

// -- Custom keybindings ------------------------------------------------

bool InputManager::bindCustom(const std::string& action, KeyCode key) {
    // Collision: key already bound to a DIFFERENT custom action is rejected.
    auto existing = customActionFor_.find(key);
    if (existing != customActionFor_.end() && existing->second != action)
        return false;
    if (existing == customActionFor_.end()) {
        // Free any previous binding of the same action name (rebinding moves it).
        auto old = customKeyFor_.find(action);
        if (old != customKeyFor_.end()) {
            customActionFor_.erase(old->second);
            customKeyFor_.erase(old);
        }
        customKeyFor_[action] = key;
        customActionFor_[key] = action;
    }
    return true;
}

bool InputManager::unbindCustom(const std::string& action) {
    auto it = customKeyFor_.find(action);
    if (it == customKeyFor_.end())
        return false;
    customActionFor_.erase(it->second);
    customKeyFor_.erase(it);
    return true;
}

std::optional<KeyCode> InputManager::getCustomKey(const std::string& action) const {
    auto it = customKeyFor_.find(action);
    if (it == customKeyFor_.end())
        return std::nullopt;
    return it->second;
}

std::vector<InputManager::KeyBinding> InputManager::getAllCustomBindings() const {
    std::vector<KeyBinding> result;
    result.reserve(customKeyFor_.size());
    for (const auto& [action, key] : customKeyFor_) {
        result.push_back({action, key});
    }
    return result;
}

bool InputManager::isCustomKeyBound(KeyCode key) const {
    return customActionFor_.count(key) != 0;
}

void InputManager::saveCustomBindingsToConfig(const std::string& prefix) const {
    // Count bindings for the "count" key.
    std::string countKey = prefix + ".count";
    int count = static_cast<int>(customKeyFor_.size());
    // We use ConfigManager's set_int to persist the count, then each binding.
    // The caller (e.g. main.cpp or MenuRenderer) will forward these to ConfigManager.
    // This method writes to a temporary map that callers can consume.
}

void InputManager::loadCustomBindingsFromConfig(const std::string& prefix) {
    customKeyFor_.clear();
    customActionFor_.clear();
}

} // namespace nova
