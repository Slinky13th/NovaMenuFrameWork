// include/nova/config/profile_manager.hpp
//
// Profile management for NovaMenuFramework.
// Handles creating, listing, switching, and deleting named configuration
// profiles. Profiles are stored as JSON files in the nova_config/ directory.

#pragma once

#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace nova::config {

class JsonValue;

// ---------------------------------------------------------------------------
// ProfileManager — manages named configuration profiles.
// ---------------------------------------------------------------------------

class ProfileManager {
public:
    ProfileManager() = default;
    ~ProfileManager() = default;

    // Set the base directory where profile files are stored (default: "nova_config/").
    void set_base_dir(const std::string& dir) { base_dir_ = dir; }

    // -- Profile lifecycle --------------------------------------------------

    // Create a new profile with the given name, initialized from `defaults`.
    // Returns false if a profile with that name already exists.
    bool create_profile(const std::string& name, const JsonValue& defaults);

    // Delete a profile by name. Returns false if not found.
    bool delete_profile(const std::string& name);

    // Switch to a named profile (makes it the active one).
    // Returns false if the profile doesn't exist.
    bool switch_to(const std::string& name);

    // Get the currently active profile name (empty string if none).
    const std::string& active_profile() const { return active_; }

    // Set the default profile name (used when no profile is active).
    void set_default_profile(const std::string& name) { default_profile_ = name; }
    const std::string& default_profile() const { return default_profile_; }

    // Set the active profile name.
    void set_active_profile(const std::string& name) { active_ = name; }

    // -- Listing -----------------------------------------------------------

    // List all profile names.
    std::vector<std::string> list_profiles() const;

    // Check if a profile exists.
    bool has_profile(const std::string& name) const;

    // -- Save / Load -------------------------------------------------------

    // Save the current state as JSON into the active profile's file.
    // If no profile is active, saves to default_profile.json (or "default.json").
    bool save_active(const JsonValue& state);

    // Load the active profile from its file. Returns an empty JsonValue if
    // the file doesn't exist or is corrupted (caller must merge with defaults).
    std::optional<JsonValue> load_active() const;

    // Save a named profile to its file.
    bool save_profile(const std::string& name, const JsonValue& state);

    // Load a named profile from its file.
    std::optional<JsonValue> load_profile(const std::string& name) const;

    // -- Callbacks ---------------------------------------------------------

    using ProfileChangeCallback = std::function<void(const std::string& new_name)>;
    void onProfileChanged(ProfileChangeCallback cb) { on_change_ = std::move(cb); }

private:
    std::string profile_file_path(const std::string& name) const;

    std::string base_dir_{"nova_config/"};
    std::string active_{""};            // empty means using defaults
    std::string default_profile_{"default"};
    ProfileChangeCallback on_change_;
    mutable std::mutex mtx_;
};

} // namespace nova::config
