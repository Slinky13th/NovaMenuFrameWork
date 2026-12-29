// include/nova/config/config_manager.hpp
//
// Unified configuration manager that ties together:
//   - JsonHelper (parsing/writing)
//   - ProfileManager (named profiles)
//   - MenuState (runtime toggle/stepper state persistence)
//
// Provides a simple key-value API for reading and writing configuration
// values, with automatic profile-based persistence.

#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <shared_mutex>
#include <vector>

#include "nova/config/json_helper.hpp"
#include "nova/config/profile_manager.hpp"

namespace nova::config {

// ConfigManager — unified access to all configuration.
// All values are stored internally as a flat map of string keys to typed
// values, then serialized to JSON via ProfileManager for persistence.

class ConfigManager {
public:
    ConfigManager() = default;
    ~ConfigManager() = default;

    // -- Initialization ----------------------------------------------------

    // Initialize the config manager with a base directory and profile name.
    // Returns true on success (directory created if needed).
    bool init(const std::string& base_dir = "nova_config/", const std::string& default_profile = "default");

    // Check if initialization succeeded.
    bool ready() const { return ready_; }

    // -- Key-value access --------------------------------------------------

    // Get a value by key, returning the provided default if not found.
    bool get_bool(const std::string& key, bool def = false) const;
    int get_int(const std::string& key, int def = 0) const;
    double get_float(const std::string& key, double def = 0.0) const;
    std::string get_string(const std::string& key, const std::string& def = "") const;

    // Set a value by key. Triggers a save if persistence is enabled.
    void set_bool(const std::string& key, bool value);
    void set_int(const std::string& key, int value);
    void set_float(const std::string& key, double value);
    void set_string(const std::string& key, const std::string& value);

    // -- Profile management ------------------------------------------------

    const std::string& active_profile() const { return profile_mgr_.active_profile(); }

    bool create_profile(const std::string& name, const JsonValue& defaults = JsonValue());
    bool delete_profile(const std::string& name);
    bool switch_profile(const std::string& name);
    std::vector<std::string> list_profiles() const;
    bool has_profile(const std::string& name) const;

    // -- Persistence -------------------------------------------------------

    // Enable/disable auto-save on every set_() call. Default: enabled.
    void set_auto_save(bool enabled);
    bool auto_save() const { return auto_save_; }

    // Manually save the current state to the active profile.
    // Returns false if no changes are pending (dirty flag cleared on success).
    bool save();

    // Flushes pending changes to disk; returns false if nothing was dirty.
    // Intended for orderly shutdown to guarantee all changes are persisted.
    bool flush();

    // Returns true if there are un-persisted changes.
    bool save_pending() const { return dirty_; }

    // Manually load the active profile (merges into current state).
    // Returns false if the file doesn't exist or is corrupted.
    bool load();

    // -- Reset -------------------------------------------------------------

    // Reset all values to their defaults.
    void reset_to_defaults();

    // Set a key's default value. Defaults are used during reset and when
    // a key is not found in any loaded config.
    void set_default(const std::string& key, bool def);
    void set_default(const std::string& key, int def);
    void set_default(const std::string& key, double def);
    void set_default(const std::string& key, const std::string& def);

    // -- Version -----------------------------------------------------------

    // Config file format version. Increment when the schema changes.
    static constexpr int kConfigVersion = 1;
    int config_version() const { return config_version_; }

    // -- Callbacks ---------------------------------------------------------

    using ChangeCallback = std::function<void(const std::string& key)>;
    void onValueChanged(ChangeCallback cb) { on_change_ = std::move(cb); }

private:
    // Merge a loaded JSON object into the current state map.
    void merge_from_json(const JsonValue& json);

    // Serialize the current state map to a JsonValue.
    JsonValue serialize_to_json() const;

    bool ready_{false};
    ProfileManager profile_mgr_;
    std::map<std::string, bool> bool_vals_;
    std::map<std::string, int> int_vals_;
    std::map<std::string, double> float_vals_;
    std::map<std::string, std::string> string_vals_;

    // Defaults for each key.
    std::map<std::string, bool> bool_defaults_;
    std::map<std::string, int> int_defaults_;
    std::map<std::string, double> float_defaults_;
    std::map<std::string, std::string> string_defaults_;

    int config_version_{kConfigVersion};
    bool auto_save_{true};
    bool dirty_{false};
    bool saving_{false};           // recursion guard during save

    // Thread safety — shared_mutex allows concurrent reads, exclusive writes.
    mutable std::shared_mutex values_mutex_;
    ChangeCallback on_change_;
};

} // namespace nova::config
