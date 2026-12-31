// src/config/config_manager.cpp
//
// Unified configuration manager for NovaMenuFramework.

#include "nova/config/config_manager.hpp"
#include "nova/config/json_helper.hpp"
#include "nova/config/profile_manager.hpp"
#include "nova/core/platform.hpp"

#include <iostream>
#include <algorithm>
#include <fstream>
#include <filesystem>

namespace nova::config {

bool ConfigManager::init(const std::string& base_dir, const std::string& default_profile) {
    // Ensure the config directory exists using std::filesystem.
    if (!std::filesystem::exists(base_dir)) {
        std::filesystem::create_directories(base_dir);
    }

    profile_mgr_.set_base_dir(base_dir);
    profile_mgr_.set_default_profile(default_profile);

    // Check for .bak file and auto-recover if current config is missing or empty.
    std::string active_profile = profile_mgr_.active_profile().empty() ? default_profile : profile_mgr_.active_profile();
    if (active_profile.empty()) active_profile = default_profile;
    std::string bak_path = base_dir + "/" + active_profile + ".json.bak";
    std::string config_path = base_dir + "/" + active_profile + ".json";

    if (!profile_mgr_.has_profile(active_profile) && std::filesystem::exists(bak_path)) {
        // No active config — restore from backup.
        std::filesystem::copy_file(bak_path, config_path, std::filesystem::copy_options::overwrite_existing);
    }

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
    std::shared_lock<std::shared_mutex> lock(values_mutex_);
    auto it = bool_vals_.find(key);
    if (it != bool_vals_.end()) return it->second;
    auto dit = bool_defaults_.find(key);
    return dit != bool_defaults_.end() ? dit->second : def;
}

int ConfigManager::get_int(const std::string& key, int def) const {
    std::shared_lock<std::shared_mutex> lock(values_mutex_);
    auto it = int_vals_.find(key);
    if (it != int_vals_.end()) return it->second;
    auto dit = int_defaults_.find(key);
    return dit != int_defaults_.end() ? dit->second : def;
}

double ConfigManager::get_float(const std::string& key, double def) const {
    std::shared_lock<std::shared_mutex> lock(values_mutex_);
    auto it = float_vals_.find(key);
    if (it != float_vals_.end()) return it->second;
    auto dit = float_defaults_.find(key);
    return dit != float_defaults_.end() ? dit->second : def;
}

std::string ConfigManager::get_string(const std::string& key, const std::string& def) const {
    std::shared_lock<std::shared_mutex> lock(values_mutex_);
    auto it = string_vals_.find(key);
    if (it != string_vals_.end()) return it->second;
    auto dit = string_defaults_.find(key);
    return dit != string_defaults_.end() ? dit->second : def;
}

// -- Key-value setters -------------------------------------------------------

void ConfigManager::set_bool(const std::string& key, bool value) {
    std::unique_lock<std::shared_mutex> lock(values_mutex_);
    bool_vals_[key] = value;
    dirty_ = true;
    const bool auto_save = auto_save_;
    lock.unlock();
    if (on_change_ && !saving_) {
        on_change_(key);
    }
    if (auto_save) flush();
}

void ConfigManager::set_int(const std::string& key, int value) {
    std::unique_lock<std::shared_mutex> lock(values_mutex_);
    int_vals_[key] = value;
    dirty_ = true;
    const bool auto_save = auto_save_;
    lock.unlock();
    if (on_change_ && !saving_) {
        on_change_(key);
    }
    if (auto_save) flush();
}

void ConfigManager::set_float(const std::string& key, double value) {
    std::unique_lock<std::shared_mutex> lock(values_mutex_);
    float_vals_[key] = value;
    dirty_ = true;
    const bool auto_save = auto_save_;
    lock.unlock();
    if (on_change_ && !saving_) {
        on_change_(key);
    }
    if (auto_save) flush();
}

void ConfigManager::set_string(const std::string& key, const std::string& value) {
    std::unique_lock<std::shared_mutex> lock(values_mutex_);
    string_vals_[key] = value;
    dirty_ = true;
    const bool auto_save = auto_save_;
    lock.unlock();
    if (on_change_ && !saving_) {
        on_change_(key);
    }
    if (auto_save) flush();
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

    // Save current state before switching (recursion-guarded).
    save();

    // Switch the profile manager to the new profile.
    profile_mgr_.switch_to(name);

    // Load the new profile's state — lock guards the clear/merge.
    std::unique_lock<std::shared_mutex> lock(values_mutex_);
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
            config_version_ = (std::max)(val.as_int(kConfigVersion), kConfigVersion);
            continue;
        }

        switch (val.type()) {
            case JsonType::Bool: {
                const bool new_val = val.as_bool();
                if (bool_vals_[key] != new_val) {
                    bool_vals_[key] = new_val;
                    if (on_change_) on_change_(key);
                }
                break;
            }
            case JsonType::Int: {
                const int new_val = val.as_int();
                if (int_vals_[key] != new_val) {
                    int_vals_[key] = new_val;
                    if (on_change_) on_change_(key);
                }
                break;
            }
            case JsonType::Float: {
                const float new_val = static_cast<float>(val.as_float());
                if (float_vals_[key] != new_val) {
                    float_vals_[key] = new_val;
                    if (on_change_) on_change_(key);
                }
                break;
            }
            case JsonType::String: {
                const std::string new_val = val.as_string();
                if (string_vals_[key] != new_val) {
                    string_vals_[key] = new_val;
                    if (on_change_) on_change_(key);
                }
                break;
            }
            default: break; // skip unknown types gracefully
        }
    }
}

bool ConfigManager::save() {
    if (!ready_) return false;
    if (saving_) return false; // recursion guard
    saving_ = true;
    JsonValue state;
    {
        std::shared_lock<std::shared_mutex> lock(values_mutex_);
        state = serialize_to_json();
    }
    const bool ok = profile_mgr_.save_active(state);
    if (ok) dirty_ = false;
    saving_ = false;
    return ok;
}

bool ConfigManager::flush() {
    if (!dirty_) return false;
    const bool ok = save();
    return ok;
}

void ConfigManager::set_auto_save(bool enabled) {
    if (enabled && dirty_) {
        dirty_ = false;
        save();
    }
    auto_save_ = enabled;
}

bool ConfigManager::load() {
    if (!ready_) return false;

    auto loaded = profile_mgr_.load_active();
    if (!loaded.has_value()) return false;

    // Validate config version.
    int ver = (*loaded)["config_version"].as_int(kConfigVersion);
    if (ver < kConfigVersion) {
        // Outdated schema — merge what we can, update version, and persist.
        config_version_ = kConfigVersion;
        auto migrated = *loaded;
        migrated.set("config_version", JsonValue(kConfigVersion));
        profile_mgr_.save_active(migrated);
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
