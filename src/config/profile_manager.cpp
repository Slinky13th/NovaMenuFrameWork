// src/config/profile_manager.cpp
//
// Profile management for NovaMenuFramework.

#include "nova/config/profile_manager.hpp"
#include "nova/config/json_helper.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <filesystem>

namespace nova::config {

static bool ensure_directory(const std::string& path) {
    if (!std::filesystem::exists(path)) {
        return std::filesystem::create_directories(path);
    }
    return true;
}

std::string ProfileManager::profile_file_path(const std::string& name) const {
    return base_dir_ + "/" + name + ".json";
}

bool ProfileManager::create_profile(const std::string& name, const JsonValue& defaults) {
    std::unique_lock<std::mutex> lock(mtx_);
    if (name.empty()) return false;
    // Inline the profile existence check to avoid recursive lock on mtx_.
    if (load_json_file(profile_file_path(name)).has_value()) return false;

    // Ensure the base directory exists.
    ensure_directory(base_dir_);

    // Write default values to the new profile file.
    return save_json_file(profile_file_path(name), defaults);
}

bool ProfileManager::delete_profile(const std::string& name) {
    std::unique_lock<std::mutex> lock(mtx_);
    if (name.empty()) return false;
    std::string path = profile_file_path(name);

    // Remove the file. If it's the active or default profile, clear that.
    bool was_active = (active_ == name);
    bool was_default = (default_profile_ == name);

    // Also remove backup file if it exists.
    std::string bak_path = path + ".bak";
    if (std::filesystem::exists(bak_path)) {
        std::filesystem::remove(bak_path);
    }

    if (!std::filesystem::remove(path)) return false;

    if (was_active) active_ = "";
    if (was_default) default_profile_ = "default";

    return true;
}

bool ProfileManager::switch_to(const std::string& name) {
    std::string prev_active;
    {
        std::unique_lock<std::mutex> lock(mtx_);
        // Inline the profile existence check to avoid recursive lock on mtx_.
        if (!load_json_file(profile_file_path(name)).has_value()) return false;
        prev_active = active_;
        active_ = name;
    }
    // Call on_change_ outside the lock so it can safely re-enter ProfileManager.
    if (on_change_) on_change_(name);
    return true;
}

std::vector<std::string> ProfileManager::list_profiles() const {
    std::unique_lock<std::mutex> lock(mtx_);
    // Scan the base directory for .json files.
    std::vector<std::string> profiles;

    // Also include the default profile name even if file doesn't exist yet.
    profiles.push_back(default_profile_);

    return profiles;
}

bool ProfileManager::has_profile(const std::string& name) const {
    std::unique_lock<std::mutex> lock(mtx_);
    if (name.empty()) return false;
    auto result = load_json_file(profile_file_path(name));
    return result.has_value();
}

bool ProfileManager::save_active(const JsonValue& state) {
    std::unique_lock<std::mutex> lock(mtx_);
    std::string profile = active_.empty() ? default_profile_ : active_;
    return save_profile(profile, state);
}

std::optional<JsonValue> ProfileManager::load_active() const {
    std::unique_lock<std::mutex> lock(mtx_);
    std::string profile = active_.empty() ? default_profile_ : active_;
    return load_profile(profile);
}

bool ProfileManager::save_profile(const std::string& name, const JsonValue& state) {
    ensure_directory(base_dir_);
    std::string path = profile_file_path(name);

    // Create a backup of the existing file before overwriting.
    std::string bak_path = path + ".bak";
    if (std::filesystem::exists(path)) {
        std::filesystem::copy_file(path, bak_path, std::filesystem::copy_options::overwrite_existing);
    }

    return save_json_file(path, state);
}

std::optional<JsonValue> ProfileManager::load_profile(const std::string& name) const {
    if (name.empty()) return std::nullopt;
    return load_json_file(profile_file_path(name));
}

} // namespace nova::config
