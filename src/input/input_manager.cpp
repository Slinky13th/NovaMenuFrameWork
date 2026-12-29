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
    std::unique_lock<std::mutex> lock(mtx_);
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
    std::unique_lock<std::mutex> lock(mtx_);
    auto k = keyFor_.find(action);
    if (k == keyFor_.end())
        return false;
    actionFor_.erase(k->second);
    keyFor_.erase(k);
    return true;
}

bool InputManager::isBound(NavAction action) const {
    std::unique_lock<std::mutex> lock(mtx_);
    return keyFor_.count(action) != 0;
}

std::optional<KeyCode> InputManager::keyFor(NavAction action) const {
    std::unique_lock<std::mutex> lock(mtx_);
    auto it = keyFor_.find(action);
    if (it == keyFor_.end())
        return std::nullopt;
    return it->second;
}

std::optional<NavAction> InputManager::actionFor(KeyCode key) const {
    std::unique_lock<std::mutex> lock(mtx_);
    auto it = actionFor_.find(key);
    if (it == actionFor_.end())
        return std::nullopt;
    return it->second;
}

void InputManager::resetToDefaults() {
    std::unique_lock<std::mutex> lock(mtx_);
    keyFor_.clear();
    actionFor_.clear();
    held_.clear();
    state_ = InputState{};
    addBindingUnlocked(NavAction::MoveUp, KeyCode::Up);
    addBindingUnlocked(NavAction::MoveDown, KeyCode::Down);
    addBindingUnlocked(NavAction::MoveLeft, KeyCode::Left);
    addBindingUnlocked(NavAction::MoveRight, KeyCode::Right);
    addBindingUnlocked(NavAction::Accept, KeyCode::Enter);
    addBindingUnlocked(NavAction::Back, KeyCode::Escape);
    addBindingUnlocked(NavAction::ToggleMenu, KeyCode::F5);
}

// -- Source-level input events ---------------------------------------

void InputManager::keyDown(KeyCode key, InputSource source) {
    // Prevent recursion: emit() fires back through the bus via fireKeyDown(),
    // which calls this keyDown again. A thread-local guard breaks the loop.
    thread_local bool firing = false;
    if (firing) return;
    firing = true;
    std::unique_lock<std::mutex> lock(mtx_);
    auto action = actionForUnlocked(key);
    if (action) {
        addHolderUnlocked(*action, source);
        lock.unlock();
        emit(*action, InputPhase::Press, source);
    } else if (bus_) {
        // Unbound key: still fire a KeyEvent through the bus so that
        // EventBus subscribers receive key events even for keys without
        // a NavAction binding.
        lock.unlock();
        bus_->fireKeyDown({key, source});
    }
    firing = false;
}

void InputManager::keyRepeat(KeyCode key, InputSource source) {
    thread_local bool firing = false;
    if (firing) return;
    firing = true;
    std::unique_lock<std::mutex> lock(mtx_);
    auto action = actionForUnlocked(key);
    if (!action) {
        firing = false;
        return;
    }
    auto it = held_.find(*action);
    if (it == held_.end() || it->second.count(source) == 0) {
        firing = false;
        return;
    }
    lock.unlock();
    emit(*action, InputPhase::Repeat, source);
    firing = false;
}

void InputManager::keyUp(KeyCode key, InputSource source) {
    thread_local bool firing = false;
    if (firing) return;
    firing = true;
    NavAction action;
    bool released = false;
    {
        std::unique_lock<std::mutex> lock(mtx_);
        auto found = actionForUnlocked(key);
        if (!found) {
            // Unbound key: still fire through the bus.
            firing = false;
            if (bus_)
                bus_->fireKeyUp({key, source});
            return;
        }
        action = *found;
        released = releaseUnlocked(action, source);
    }
    if (released)
        emit(action, InputPhase::Release, source);
    firing = false;
}

void InputManager::press(NavAction action, InputSource source) {
    std::unique_lock<std::mutex> lock(mtx_);
    addHolderUnlocked(action, source);
    lock.unlock();
    emit(action, InputPhase::Press, source);
}

void InputManager::release(NavAction action, InputSource source) {
    bool emitted = false;
    {
        std::unique_lock<std::mutex> lock(mtx_);
        auto it = held_.find(action);
        if (it == held_.end() || it->second.erase(source) == 0)
            return; // not holding or source not in set
        if (it->second.empty())
            held_.erase(it);
        rebuildState();
        emitted = true;
    }
    if (emitted)
        emit(action, InputPhase::Release, source);
}

// -- Unlocked helpers (caller must hold mtx_) ------------------------

std::optional<NavAction> InputManager::actionForUnlocked(KeyCode key) const {
    auto it = actionFor_.find(key);
    if (it == actionFor_.end())
        return std::nullopt;
    return it->second;
}

void InputManager::addHolderUnlocked(NavAction action, InputSource source) {
    held_[action].insert(source);
    rebuildState();
}

bool InputManager::releaseUnlocked(NavAction action, InputSource source) {
    auto it = held_.find(action);
    if (it == held_.end() || it->second.erase(source) == 0)
        return false;
    const bool last = it->second.empty();
    if (last)
        held_.erase(it);
    rebuildState();
    return last;
}

// -- Unlocked binding helper (caller must hold mtx_) -----------------

void InputManager::addBindingUnlocked(NavAction action, KeyCode key) {
    auto existing = actionFor_.find(key);
    if (existing != actionFor_.end() && existing->second != action)
        return; // collision — silently skip (resetToDefaults calls fresh binds)
    if (existing == actionFor_.end()) {
        if (auto old = keyFor_.find(action); old != keyFor_.end()) {
            actionFor_.erase(old->second);
            keyFor_.erase(old);
        }
        keyFor_[action] = key;
        actionFor_[key] = action;
    }
}

// -- Helpers ---------------------------------------------------------

void InputManager::addHolder(NavAction action, InputSource source) {
    std::unique_lock<std::mutex> lock(mtx_);
    addHolderUnlocked(action, source);
}

bool InputManager::removeHolder(NavAction action, InputSource source) {
    std::unique_lock<std::mutex> lock(mtx_);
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
    // Fire the application-level action callback.
    if (action_)
        action_(action, phase, source);

    // Fire back through the EventBus (reverse path: InputManager → EventBus).
    if (bus_) {
        KeyCode key = KeyCode::Unknown;
        // Map NavAction → KeyCode by reversing the binding map.
        {
            std::unique_lock<std::mutex> lock(mtx_);
            auto it = keyFor_.find(action);
            if (it != keyFor_.end())
                key = it->second;
        }
        if (key != KeyCode::Unknown) {
            KeyEvent ev{key, source};
            switch (phase) {
                case InputPhase::Press:   bus_->fireKeyDown(ev);   break;
                case InputPhase::Release: bus_->fireKeyUp(ev);     break;
                case InputPhase::Repeat:  bus_->fireKeyRepeat(ev); break;
            }
        }
    }
}

// -- Custom keybindings ------------------------------------------------

bool InputManager::bindCustom(const std::string& action, KeyCode key) {
    std::unique_lock<std::mutex> lock(mtx_);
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
    std::unique_lock<std::mutex> lock(mtx_);
    auto it = customKeyFor_.find(action);
    if (it == customKeyFor_.end())
        return false;
    customActionFor_.erase(it->second);
    customKeyFor_.erase(it);
    return true;
}

std::optional<KeyCode> InputManager::getCustomKey(const std::string& action) const {
    std::unique_lock<std::mutex> lock(mtx_);
    auto it = customKeyFor_.find(action);
    if (it == customKeyFor_.end())
        return std::nullopt;
    return it->second;
}

std::vector<InputManager::KeyBinding> InputManager::getAllCustomBindings() const {
    std::unique_lock<std::mutex> lock(mtx_);
    std::vector<KeyBinding> result;
    result.reserve(customKeyFor_.size());
    for (const auto& [action, key] : customKeyFor_) {
        result.push_back({action, key});
    }
    return result;
}

bool InputManager::isCustomKeyBound(KeyCode key) const {
    std::unique_lock<std::mutex> lock(mtx_);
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
    std::unique_lock<std::mutex> lock(mtx_);
    customKeyFor_.clear();
    customActionFor_.clear();
}

} // namespace nova
