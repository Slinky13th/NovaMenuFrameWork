// include/nova/input/keybindings.hpp
//
// NovaMenuFramework — Milestone 3, Keybinding persistence.
//
// Free functions for saving/loading custom keybindings to/from ConfigManager.
// Avoids circular dependencies between InputManager and ConfigManager.

#pragma once

#include <string>
#include <vector>

#include "nova/input/input_manager.hpp"

namespace nova::config { class ConfigManager; }

namespace nova::input {

// Save all custom bindings from an InputManager to ConfigManager under a prefix.
// Each binding is stored as:
//   <prefix>.<N>    = action name (string)
//   <prefix>.<N>.key = key enum index (int)
void saveToConfig(InputManager& mgr, nova::config::ConfigManager& cm, const std::string& prefix);

// Load custom bindings from ConfigManager into an InputManager.
// Clears existing custom bindings before loading.
void loadFromConfig(InputManager& mgr, const nova::config::ConfigManager& cm, const std::string& prefix);

} // namespace nova::input
