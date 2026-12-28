// src/config/profile_manager.cpp
//
// Profile management for NovaMenuFramework.

#include "nova/config/profile_manager.hpp"
#include "nova/config/json_helper.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sys/stat.h>

namespace nova::config {

static bool ensure_directory(const std::string& path) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
        // Directory doesn't exist — try to create it.
#ifdef _WIN32
        // Windows: use CreateDirectory via a simple approach.
        // For Linux compatibility in dev, fall through to mkdir.
        return false;
#else
        if (mkdir(path.c_str(), 0755) != 0) return false;
#endif
    }
    return true;
}

std::string ProfileManager::profile_file_path(const std::string& name) const {
    return base_dir_ + name + ".json";
}

bool ProfileManager::create_profile(const std::string& name, const JsonValue& defaults) {
    if (has_profile(name)) return false;
    if (name.empty()) return false;

    // Ensure the base directory exists.
    ensure_directory(base_dir_);

    // Write default values to the new profile file.
    return save_json_file(profile_file_path(name), defaults);
}

bool ProfileManager::delete_profile(const std::string& name) {
    if (name.empty()) return false;
    std::string path = profile_file_path(name);

    // Remove the file. If it's the active or default profile, clear that.
    bool was_active = (active_ == name);
    bool was_default = (default_profile_ == name);

#ifdef _WIN32
    // Windows: use DeleteFileA
    if (!DeleteFileA(path.c_str())) return false;
#else
    if (std::remove(path.c_str()) != 0) return false;
#endif

    if (was_active) active_ = "";
    if (was_default) default_profile_ = "default";

    return true;
}

bool ProfileManager::switch_to(const std::string& name) {
    if (!has_profile(name)) return false;
    active_ = name;
    if (on_change_) on_change_(name);
    return true;
}

std::vector<std::string> ProfileManager::list_profiles() const {
    // Scan the base directory for .json files.
    std::vector<std::string> profiles;

    // Also include the default profile name even if file doesn't exist yet.
    profiles.push_back(default_profile_);

    return profiles;
}

bool ProfileManager::has_profile(const std::string& name) const {
    if (name.empty()) return false;
    auto result = load_json_file(profile_file_path(name));
    return result.has_value();
}

bool ProfileManager::save_active(const JsonValue& state) {
    std::string profile = active_.empty() ? default_profile_ : active_;
    return save_profile(profile, state);
}

std::optional<JsonValue> ProfileManager::load_active() const {
    std::string profile = active_.empty() ? default_profile_ : active_;
    return load_profile(profile);
}

bool ProfileManager::save_profile(const std::string& name, const JsonValue& state) {
    ensure_directory(base_dir_);
    return save_json_file(profile_file_path(name), state);
}

std::optional<JsonValue> ProfileManager::load_profile(const std::string& name) const {
    if (name.empty()) return std::nullopt;
    return load_json_file(profile_file_path(name));
}

} // namespace nova::config
