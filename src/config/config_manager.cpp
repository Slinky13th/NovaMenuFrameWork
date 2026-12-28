// src/config/config_manager.cpp
//
// Unified configuration manager for NovaMenuFramework.

#include "nova/config/config_manager.hpp"
#include "nova/config/json_helper.hpp"
#include "nova/config/profile_manager.hpp"

#include <iostream>
#include <algorithm>
#include <sys/stat.h>

namespace nova::config {

bool ConfigManager::init(const std::string& base_dir, const std::string& default_profile) {
    // Ensure the config directory exists.
    struct stat st;
    if (stat(base_dir.c_str(), &st) != 0) {
        mkdir(base_dir.c_str(), 0755);
    }

    profile_mgr_.set_base_dir(base_dir);
    profile_mgr_.set_default_profile(default_profile);

    // Initialize defaults.
    bool_defaults_["config_version"] = kConfigVersion;
    int_defaults_["ui_scale"] = 100;
    float_defaults_["ui_opacity"] = 1.0f;
    string_defaults_["theme"] = "Nova Dark";
    string_defaults_["language"] = "English";

    ready_ = true;
    return true;
}

// -- Key-value access --------------------------------------------------------

bool ConfigManager::get_bool(const std::string& key, bool def) const {
    auto it = bool_vals_.find(key);
    if (it != bool_vals_.end()) return it->second;
    auto dit = bool_defaults_.find(key);
    return dit != bool_defaults_.end() ? dit->second : def;
}

int ConfigManager::get_int(const std::string& key, int def) const {
    auto it = int_vals_.find(key);
    if (it != int_vals_.end()) return it->second;
    auto dit = int_defaults_.find(key);
    return dit != int_defaults_.end() ? dit->second : def;
}

double ConfigManager::get_float(const std::string& key, double def) const {
    auto it = float_vals_.find(key);
    if (it != float_vals_.end()) return it->second;
    auto dit = float_defaults_.find(key);
    return dit != float_defaults_.end() ? dit->second : def;
}

std::string ConfigManager::get_string(const std::string& key, const std::string& def) const {
    auto it = string_vals_.find(key);
    if (it != string_vals_.end()) return it->second;
    auto dit = string_defaults_.find(key);
    return dit != string_defaults_.end() ? dit->second : def;
}

// -- Key-value setters -------------------------------------------------------

void ConfigManager::set_bool(const std::string& key, bool value) {
    bool_vals_[key] = value;
    if (on_change_) on_change_(key);
    if (auto_save_) save();
}

void ConfigManager::set_int(const std::string& key, int value) {
    int_vals_[key] = value;
    if (on_change_) on_change_(key);
    if (auto_save_) save();
}

void ConfigManager::set_float(const std::string& key, double value) {
    float_vals_[key] = value;
    if (on_change_) on_change_(key);
    if (auto_save_) save();
}

void ConfigManager::set_string(const std::string& key, const std::string& value) {
    string_vals_[key] = value;
    if (on_change_) on_change_(key);
    if (auto_save_) save();
}

// -- Profile management ------------------------------------------------------

bool ConfigManager::create_profile(const std::string& name, const JsonValue& defaults) {
    return profile_mgr_.create_profile(name, defaults);
}

bool ConfigManager::delete_profile(const std::string& name) {
    return profile_mgr_.delete_profile(name);
}

bool ConfigManager::switch_profile(const std::string& name) {
    if (!profile_mgr_.has_profile(name)) return false;

    // Save current state before switching.
    save();

    // Switch the profile manager to the new profile.
    profile_mgr_.switch_to(name);

    // Load the new profile's state.
    auto loaded = profile_mgr_.load_active();
    if (loaded.has_value()) {
        merge_from_json(loaded.value());
    }

    return true;
}

std::vector<std::string> ConfigManager::list_profiles() const {
    return profile_mgr_.list_profiles();
}

bool ConfigManager::has_profile(const std::string& name) const {
    return profile_mgr_.has_profile(name);
}

// -- Persistence -------------------------------------------------------------

JsonValue ConfigManager::serialize_to_json() const {
    JsonValue obj;
    obj.set("config_version", JsonValue(kConfigVersion));

    // Write all value maps into the JSON object.
    for (auto& [k, v] : bool_vals_) obj.set(k, JsonValue(v));
    for (auto& [k, v] : int_vals_) obj.set(k, JsonValue(v));
    for (auto& [k, v] : float_vals_) obj.set(k, JsonValue(static_cast<double>(v)));
    for (auto& [k, v] : string_vals_) obj.set(k, JsonValue(v));

    return obj;
}

void ConfigManager::merge_from_json(const JsonValue& json) {
    // Clear current values to avoid stale data.
    bool_vals_.clear();
    int_vals_.clear();
    float_vals_.clear();
    string_vals_.clear();

    // Iterate over JSON keys and classify by type.
    for (auto it = json.begin_obj(); !json.end_obj(it); it.next()) {
        const auto& key = it.key();
        const auto& val = it.value();

        if (key == "config_version") {
            config_version_ = std::max(val.as_int(kConfigVersion), kConfigVersion);
            continue;
        }

        switch (val.type()) {
            case JsonType::Bool:   bool_vals_[key] = val.as_bool(); break;
            case JsonType::Int:    int_vals_[key] = val.as_int(); break;
            case JsonType::Float:  float_vals_[key] = val.as_float(); break;
            case JsonType::String: string_vals_[key] = val.as_string(); break;
            default: break; // skip unknown types gracefully
        }
    }
}

bool ConfigManager::save() {
    if (!ready_) return false;
    JsonValue state = serialize_to_json();
    return profile_mgr_.save_active(state);
}

bool ConfigManager::load() {
    if (!ready_) return false;

    auto loaded = profile_mgr_.load_active();
    if (!loaded.has_value()) return false;

    // Validate config version.
    int ver = (*loaded)["config_version"].as_int(kConfigVersion);
    if (ver < kConfigVersion) {
        // Outdated schema — merge what we can but warn.
        std::cerr << "[ConfigManager] Warning: profile version " << ver
                  << " is older than current format (" << kConfigVersion << "). "
                     "Partial migration applied.\n";
    }

    merge_from_json(*loaded);
    return true;
}

// -- Reset -------------------------------------------------------------------

void ConfigManager::reset_to_defaults() {
    bool_vals_.clear();
    int_vals_.clear();
    float_vals_.clear();
    string_vals_.clear();

    // Re-apply defaults.
    for (auto& [k, v] : bool_defaults_) bool_vals_[k] = v;
    for (auto& [k, v] : int_defaults_) int_vals_[k] = v;
    for (auto& [k, v] : float_defaults_) float_vals_[k] = v;
    for (auto& [k, v] : string_defaults_) string_vals_[k] = v;

    config_version_ = kConfigVersion;
}

void ConfigManager::set_default(const std::string& key, bool def) {
    bool_defaults_[key] = def;
}

void ConfigManager::set_default(const std::string& key, int def) {
    int_defaults_[key] = def;
}

void ConfigManager::set_default(const std::string& key, double def) {
    float_defaults_[key] = def;
}

void ConfigManager::set_default(const std::string& key, const std::string& def) {
    string_defaults_[key] = def;
}

} // namespace nova::config
