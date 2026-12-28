// src/input/keybindings.cpp
//
// NovaMenuFramework — Milestone 3, Keybinding persistence implementation.
// Free functions for saving/loading custom keybindings to/from ConfigManager.

#include "nova/input/keybindings.hpp"
#include "nova/config/config_manager.hpp"

namespace nova::input {

// Map KeyCode enum values to a stable integer index for config storage.
static int keyCodeToInt(KeyCode key) {
    return static_cast<int>(key);
}

static KeyCode keyCodeFromInt(int i) {
    return static_cast<KeyCode>(i);
}

void saveToConfig(InputManager& mgr, nova::config::ConfigManager& cm, const std::string& prefix) {
    auto bindings = mgr.getAllCustomBindings();
    cm.set_int(prefix + ".count", static_cast<int>(bindings.size()));

    for (int i = 0; i < static_cast<int>(bindings.size()); ++i) {
        std::string idx = prefix + "." + std::to_string(i);
        cm.set_string(idx, bindings[static_cast<size_t>(i)].action);
        cm.set_int(idx + ".key", keyCodeToInt(bindings[static_cast<size_t>(i)].key));
    }
}

void loadFromConfig(InputManager& mgr, const nova::config::ConfigManager& cm, const std::string& prefix) {
    // Clear existing custom bindings.
    auto all = mgr.getAllCustomBindings();
    for (const auto& b : all) {
        mgr.unbindCustom(b.action);
    }

    int count = cm.get_int(prefix + ".count", 0);
    for (int i = 0; i < count; ++i) {
        std::string idx = prefix + "." + std::to_string(i);
        std::string action = cm.get_string(idx, "");
        if (action.empty()) continue;

        int keyInt = cm.get_int(idx + ".key", 0);
        KeyCode key = keyCodeFromInt(keyInt);

        // bindCustom handles collision rejection internally.
        mgr.bindCustom(action, key);
    }
}

} // namespace nova::input
