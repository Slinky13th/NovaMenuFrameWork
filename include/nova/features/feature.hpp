// include/nova/features/feature.hpp
//
// NovaMenuFramework — Milestone 4: Feature base class.
//
// Feature extends the Module lifecycle (onInit/onUpdate/onShutdown) and adds
// feature-specific metadata (unique ID, category, description), configurable
// options, and config-key integration for persistence.
//
// Features are the primary abstraction for the mod menu: each represents one
// toggleable or adjustable capability (God Mode, vehicle spawn, weather, etc).
// Feature implementations must not depend on the GUI layer.

#pragma once

#include <string>
#include <vector>

#include "nova/core/module.hpp"
#include "nova/features/category.hpp"
#include "nova/features/options.hpp"

namespace nova::features {

// Feature — an abstract mod-menu capability with configurable options.
//
// Inherits Module for lifecycle management (onInit/onUpdate/onShutdown).
// FeatureRegistry owns Features and drives their lifecycle via enable/disable.
//
// Feature implementations (in src/features/) must implement:
//   - execute(float deltaTime) — the per-frame simulation logic.
//   - registerOptions() — populate options_ with FeatureOption entries.
//
// Features that need per-frame execution override execute() and return true
// when the feature is active; the base onUpdate() delegates to execute().
// If execute() returns false (inactive), no backend execution occurs.

class FeatureRegistry; // forward declaration

class Feature : public Module {
    friend class FeatureRegistry;

public:
    ~Feature() override = default;

    // Expose Module::setEnabled as public so GUI callbacks can toggle features.
    using Module::setEnabled;

    // Unique identifier for this feature (used in registry, config keys, search).
    virtual std::string id() const = 0;

    // Human-readable display name shown in the menu.
    virtual std::string name() const = 0;

    // Description of what this feature does. Used in search results.
    virtual std::string description() const = 0;

    // Category this feature belongs to.
    virtual FeatureCategory category() const = 0;

    // Returns true if this feature is simulated (no real GTA V integration).
    virtual bool isSimulation() const { return true; }

    // Online compatibility of this feature.
    enum class OnlineCompatibility {
        StoryOnly,   // May crash in online mode
        OnlineSafe,  // Safe to use in any mode
        OnlineRisk   // May get flagged/banned in online mode
    };

    virtual OnlineCompatibility onlineCompatibility() const {
        return OnlineCompatibility::OnlineSafe;
    }

    // Configure the feature with options. Override to populate options_.
    // Default: no options (toggle-only feature).
    virtual void registerOptions() {}

    // Per-frame simulation logic. Return true if the feature consumed the
    // tick (i.e., it is active and performed work). Return false if idle.
    // The default implementation returns false (toggle-only features).
    virtual bool execute(float deltaTime) {
        (void)deltaTime;
        return false;
    }

    // Access feature options by name (case-sensitive).
    const std::vector<FeatureOption>& options() const { return options_; }

    // Get an option by name. nullptr if not found.
    const FeatureOption* option(const std::string& name) const {
        for (const auto& opt : options_) {
            if (opt.name() == name) return &opt;
        }
        return nullptr;
    }

    FeatureOption* option(const std::string& name) {
        for (auto& opt : options_) {
            if (opt.name() == name) return &opt;
        }
        return nullptr;
    }

    // Mutable reference to options — needed by menu builders that modify options.
    std::vector<FeatureOption>& options() { return options_; }

    // Get the config key prefix for this feature's options.
    // Returns "features.<id>" by default. Override for custom keys.
    virtual std::string configKey() const { return "features." + id(); }

    // Get an option's config key suffix.
    std::string optionConfigKey(const std::string& optName) const {
        return configKey() + "." + optName;
    }

protected:
    Feature() = default;

    // Lifecycle: the default onUpdate() calls execute() if enabled.
    // Override this if you need pre/post hooks in addition to execute().
    void onUpdate() override {
        if (!isEnabled()) return;
        execute(0.016667f); // ~60 FPS default
    }

    // Feature implementations add options here.
    std::vector<FeatureOption> options_;
};

} // namespace nova::features
