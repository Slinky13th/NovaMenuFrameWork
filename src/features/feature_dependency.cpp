// src/features/feature_dependency.cpp
//
// NovaMenuFramework — Milestone 5: Feature dependency system implementation.

#include "nova/features/feature_dependency.hpp"

#include <algorithm>
#include <optional>
#include <sstream>
#include <unordered_set>

namespace nova::features {

// ---------------------------------------------------------------------------
// FeatureDependencyManager implementation
// ---------------------------------------------------------------------------

void FeatureDependencyManager::registerDependency(
    const std::string& featureId, FeatureDependency dep) {
    dependencies_[featureId].push_back(std::move(dep));
}

void FeatureDependencyManager::registerDependency(
    const std::string& featureId,
    const std::vector<FeatureDependency>& deps) {
    for (auto& dep : deps) {
        registerDependency(featureId, dep);
    }
}

bool FeatureDependencyManager::checkCondition(
    const FeatureDependency& dep,
    std::function<std::optional<double>(const std::string&, const std::string&)>
        getOptionValue) const {
    switch (dep.condition) {
        case DepCondition::FeatureEnabled:
            return getOptionValue(dep.dependentFeatureId, "") != std::nullopt;

        case DepCondition::MinOptionValue: {
            auto val = getOptionValue(dep.dependentFeatureId, dep.optionName);
            return val.has_value() && val.value() >= dep.threshold;
        }
        case DepCondition::MaxOptionValue: {
            auto val = getOptionValue(dep.dependentFeatureId, dep.optionName);
            return val.has_value() && val.value() <= dep.threshold;
        }
    }
    return false;
}

std::vector<std::string> FeatureDependencyManager::resolveDeps(
    const std::string& featureId,
    bool enabled,
    std::function<std::optional<double>(const std::string&, const std::string&)>
        getOptionValue) {
    std::vector<std::string> toggled;

    // Find all features that depend on `featureId` and resolve them.
    for (const auto& [depFeatureId, deps] : dependencies_) {
        if (depFeatureId == featureId) continue;

        bool conditionMet = true;
        for (const auto& dep : deps) {
            if (dep.dependentFeatureId == featureId) {
                if (!checkCondition(dep, getOptionValue)) {
                    conditionMet = false;
                    break;
                }
            }
        }

        // If any dependency of depFeatureId is unmet, skip.
        // Only check the ones that reference `featureId`.
        bool referencesTarget = false;
        for (const auto& dep : deps) {
            if (dep.dependentFeatureId == featureId) {
                referencesTarget = true;
                break;
            }
        }
        if (!referencesTarget) continue;

        // Determine if we should enable or disable depFeatureId.
        // Query current state (enabled = non-null option value for the feature itself).
        // When optName is empty, getOptionValue returns 1.0 for enabled, 0.0 for disabled.
        // has_value() alone is insufficient — a disabled feature may return 0.0.
        auto currentState = getOptionValue(depFeatureId, "");
        bool currentEnabled = currentState.has_value() && currentState.value() > 0;

        // For enabled=true on featureId: dependent features should be enabled
        // only if their conditions are met.
        // For enabled=false on featureId: dependent features should be disabled.
        bool desiredState;
        if (enabled) {
            desiredState = conditionMet;
        } else {
            desiredState = false;
        }

        if (currentEnabled != desiredState) {
            if (on_resolved_) {
                on_resolved_(featureId, depFeatureId, desiredState);
            }
            // Apply the state change to the dependent feature.
            // On_resolved_ callback sets the feature's enabled state;
            // the callback is expected to call setEnabled(desiredState) on the feature.
            // We track it as toggled regardless of whether the callback applied it.
            toggled.push_back(depFeatureId);
        }
    }

    return toggled;
}

std::vector<std::string> FeatureDependencyManager::resolveAll(
    std::function<std::optional<double>(const std::string&, const std::string&)>
        getOptionValue) {
    std::vector<std::string> toggled;
    bool changed = true;

    // Iteratively resolve until no more changes (handles chains).
    while (changed) {
        changed = false;
        for (const auto& [featureId, deps] : dependencies_) {
            for (const auto& dep : deps) {
                if (checkCondition(dep, getOptionValue)) continue;

                // Condition not met — should disable this feature.
                auto currentState = getOptionValue(featureId, "");
                if (currentState.has_value()) {
                    if (on_resolved_) {
                        on_resolved_(dep.dependentFeatureId, featureId, false);
                    }
                    toggled.push_back(featureId);
                    changed = true;
                }
            }
        }
    }

    return toggled;
}

bool FeatureDependencyManager::hasDependencies(
    const std::string& featureId) const {
    auto it = dependencies_.find(featureId);
    return it != dependencies_.end() && !it->second.empty();
}

std::vector<std::string> FeatureDependencyManager::dependentsOf(
    const std::string& featureId) const {
    std::vector<std::string> result;
    for (const auto& [depFeatureId, deps] : dependencies_) {
        for (const auto& dep : deps) {
            if (dep.dependentFeatureId == featureId) {
                result.push_back(depFeatureId);
                break;
            }
        }
    }
    return result;
}

bool FeatureDependencyManager::hasCircularDependencies() const {
    // DFS-based cycle detection.
    std::unordered_set<std::string> visited;
    std::unordered_set<std::string> recStack;

    std::function<bool(const std::string&)> dfs =
        [&](const std::string& nodeId) -> bool {
        visited.insert(nodeId);
        recStack.insert(nodeId);

        // Check features that depend on nodeId (i.e., who references nodeId).
        auto depsIt = dependencies_.find(nodeId);
        if (depsIt != dependencies_.end()) {
            for (const auto& dep : depsIt->second) {
                const std::string& target = dep.dependentFeatureId;
                if (recStack.count(target)) return true;
                if (!visited.count(target)) {
                    if (dfs(target)) return true;
                }
            }
        }

        recStack.erase(nodeId);
        return false;
    };

    for (const auto& [featureId, _] : dependencies_) {
        if (!visited.count(featureId)) {
            if (dfs(featureId)) return true;
        }
    }
    return false;
}

std::string FeatureDependencyManager::dependencyGraphDescription() const {
    std::ostringstream oss;
    for (const auto& [featureId, deps] : dependencies_) {
        oss << featureId << " requires:";
        for (const auto& dep : deps) {
            oss << "\n  - ";
            switch (dep.condition) {
                case DepCondition::FeatureEnabled:
                    oss << dep.dependentFeatureId << " enabled";
                    break;
                case DepCondition::MinOptionValue:
                    oss << dep.dependentFeatureId << "." << dep.optionName
                        << " >= " << dep.threshold;
                    break;
                case DepCondition::MaxOptionValue:
                    oss << dep.dependentFeatureId << "." << dep.optionName
                        << " <= " << dep.threshold;
                    break;
            }
        }
    }
    return oss.str();
}

} // namespace nova::features
