// include/nova/features/feature_dependency.hpp
//
// NovaMenuFramework — Milestone 5: Feature dependency system.
//
// Declares FeatureDependency (the condition struct), FeatureDependencyManager
// (graph resolver), and hooks into FeatureRegistry for auto-enabling/disabling
// dependent features.

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace nova::features {

// The kind of dependency condition that can be checked.
enum class DepCondition {
    FeatureEnabled,   // Another feature must be enabled
    MinOptionValue,   // A feature's option value must be >= threshold
    MaxOptionValue    // A feature's option value must be <= threshold
};

// A single dependency rule: this feature depends on another feature satisfying
// a condition.
struct FeatureDependency {
    // The feature ID that must satisfy the condition.
    std::string dependentFeatureId;
    // The condition type.
    DepCondition condition{DepCondition::FeatureEnabled};
    // The option name to check (only used when condition is MinOptionValue or
    // MaxOptionValue). Empty string when checking if a feature is enabled.
    std::string optionName;
    // The threshold value for MinOptionValue / MaxOptionValue. Ignored for
    // FeatureEnabled.
    double threshold{0.0};
};

// Callback fired when resolveDeps auto-enables or auto-disables a feature.
using DepResolveCallback = std::function<void(
    const std::string& dependentFeatureId,  // The feature that resolved
    const std::string& affectedFeatureId,   // The feature auto-toggled
    bool enabled                            // New state
)>;

// ---------------------------------------------------------------------------
// FeatureDependencyManager — resolves dependency graphs and tracks state.
// ---------------------------------------------------------------------------

class FeatureDependencyManager {
public:
    FeatureDependencyManager() = default;
    ~FeatureDependencyManager() = default;

    // Disable copy (owns callback).
    FeatureDependencyManager(const FeatureDependencyManager&) = delete;
    FeatureDependencyManager& operator=(const FeatureDependencyManager&) = delete;

    // Register a dependency rule: `featureId` depends on the given
    // FeatureDependency condition.
    void registerDependency(const std::string& featureId, FeatureDependency dep);

    // Register the same dependency for multiple features (shorthand).
    void registerDependency(const std::string& featureId,
                            const std::vector<FeatureDependency>& deps);

    // Set a callback fired when resolveDeps auto-toggles a feature.
    void onResolved(DepResolveCallback cb) { on_resolved_ = std::move(cb); }

    // Resolve all pending dependencies for a feature being enabled/disabled.
    // Returns the IDs of features that were auto-toggled.
    std::vector<std::string> resolveDeps(
        const std::string& featureId,
        bool enabled,
        // Callback to query the current state of any feature's option value.
        // Returns the current option value, or nullopt if the feature/option
        // is not found.
        std::function<std::optional<double>(const std::string& featureId,
                                            const std::string& optionName)>
            getOptionValue);

    // Resolve the entire dependency graph (useful after config restore).
    // Returns the IDs of features that were auto-toggled.
    std::vector<std::string> resolveAll(
        std::function<std::optional<double>(const std::string& featureId,
                                            const std::string& optionName)>
            getOptionValue);

    // Get all dependency rules registered.
    const std::unordered_map<std::string, std::vector<FeatureDependency>>&
    dependencies() const {
        return dependencies_;
    }

    // Check if a feature has any dependencies registered.
    bool hasDependencies(const std::string& featureId) const;

    // Get all features that depend on a given feature (reverse lookup).
    std::vector<std::string> dependentsOf(const std::string& featureId) const;

    // Detect circular dependencies among registered rules.
    // Returns true if at least one cycle is found.
    bool hasCircularDependencies() const;

    // Get a human-readable dependency graph description (for diagnostics).
    std::string dependencyGraphDescription() const;

private:
    // Check if a single dependency condition is satisfied.
    bool checkCondition(const FeatureDependency& dep,
                        std::function<std::optional<double>(
                            const std::string&, const std::string&)>
                            getOptionValue) const;

    std::unordered_map<std::string, std::vector<FeatureDependency>> dependencies_;
    DepResolveCallback on_resolved_;
};

} // namespace nova::features
