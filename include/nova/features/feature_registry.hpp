// include/nova/features/feature_registry.hpp
//
// NovaMenuFramework — Milestone 4: Feature registry.
//
// Manages all registered features: registration with duplicate rejection,
// lifecycle management (init/update/shutdown), category filtering,
// lookup by ID/name, and config persistence integration.

#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "nova/features/feature.hpp"
#include "nova/features/category.hpp"
#include "nova/features/feature_dependency.hpp"
#include "nova/config/config_manager.hpp"

namespace nova::features {

// FeatureRegistry owns and drives the lifecycle of all Features.
//
// Registration: reject-duplicate by feature ID.
// Lifecycle: mirrors Module/ModuleRegistry — enable calls onInit,
//            update calls execute each frame, disable calls onShutdown.
//
// Features are independently manageable: each can be enabled/disabled
// without affecting others, and config persistence is handled per-feature.

class FeatureRegistry {
public:
    FeatureRegistry() = default;
    ~FeatureRegistry() { disableAll(); }

    // Register a feature. Returns false (and does not take ownership) if the
    // ID is empty or already registered. Ownership transfers to the registry.
    bool registerFeature(std::unique_ptr<Feature> feature) {
        std::unique_lock<std::shared_mutex> lock(mtx_);
        if (!feature || feature->id().empty())
            return false;
        if (index_.find(feature->id()) != index_.end())
            return false;

        features_.push_back(std::move(feature));
        index_.insert({features_.back()->id(), features_.back().get()});
        return true;
    }

    // Look up a feature by ID. nullptr if not found.
    Feature* find(const std::string& id) {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return findUnlocked(id);
    }

    const Feature* find(const std::string& id) const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return findUnlocked(id);
    }

    // Unlocked lookup — caller must hold mtx_.
    Feature* findUnlocked(const std::string& id) {
        auto it = index_.find(id);
        return it == index_.end() ? nullptr : it->second;
    }

    const Feature* findUnlocked(const std::string& id) const {
        auto it = index_.find(id);
        return it == index_.end() ? nullptr : it->second;
    }

    // Whether a feature with the given ID is registered.
    bool has(const std::string& id) const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return index_.find(id) != index_.end();
    }

    // Number of registered features.
    std::size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return features_.size();
    }

    // Get all registered features (read-only).
    const std::vector<std::unique_ptr<Feature>>& allFeatures() const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return features_;
    }

    // Get features filtered by category.
    std::vector<Feature*> findByCategory(FeatureCategory cat) const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        std::vector<Feature*> result;
        for (auto& f : features_) {
            if (f->category() == cat)
                result.push_back(f.get());
        }
        return result;
    }

    // Search features by a keyword (case-insensitive partial match on id, name, description).
    // Returns feature IDs that matched.
    std::vector<std::string> search(const std::string& keyword) const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        std::vector<std::string> result;
        std::string kw = keyword;
        // Simple case-insensitive conversion for ASCII
        for (auto& c : kw) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));

        for (auto& f : features_) {
            std::string id = f->id();
            std::string name = f->name();
            std::string desc = f->description();
            for (auto& c : id) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
            for (auto& c : name) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
            for (auto& c : desc) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));

            if (id.find(kw) != std::string::npos ||
                name.find(kw) != std::string::npos ||
                desc.find(kw) != std::string::npos) {
                result.push_back(f->id());
            }
        }
        return result;
    }

    // Enable a feature: calls onInit() exactly once, then resolves
    // dependencies (auto-enabling/disabling dependent features).
    // Idempotent: returning true for already-enabled features.
    bool enable(const std::string& id) {
        std::unique_lock<std::shared_mutex> lock(mtx_);
        auto* f = findUnlocked(id);
        if (!f) return false;
        if (!f->isEnabled()) {
            f->setEnabled(true);
            f->onInit();
        }
        lock.unlock();
        auto toggled = resolveDeps(id, true);
        return true;
    }

    // Disable a feature: calls onShutdown() exactly once, then resolves
    // dependencies (auto-disabling dependent features).
    // Idempotent: returning true for already-disabled features.
    bool disable(const std::string& id) {
        std::unique_lock<std::shared_mutex> lock(mtx_);
        auto* f = findUnlocked(id);
        if (!f) return false;
        if (f->isEnabled()) {
            f->setEnabled(false);
            f->onShutdown();
        }
        lock.unlock();
        auto toggled = resolveDeps(id, false);
        return true;
    }

    // Enable all registered features.
    void enableAll() {
        std::unique_lock<std::shared_mutex> lock(mtx_);
        for (auto& f : features_) {
            if (!f->isEnabled()) {
                f->setEnabled(true);
                f->onInit();
            }
        }
    }

    // Disable all registered features.
    void disableAll() {
        std::unique_lock<std::shared_mutex> lock(mtx_);
        for (auto& f : features_) {
            if (f->isEnabled()) {
                f->setEnabled(false);
                f->onShutdown();
            }
        }
        // Release lock before resolveDeps for each to avoid deadlock.
        // Collect feature IDs first, then resolve outside the main loop
        // (each resolveDeps releases the lock).
        std::vector<std::string> allIds;
        for (auto& f : features_) {
            if (f) allIds.push_back(f->id());
        }
        lock.unlock();
        for (auto& id : allIds) {
            auto* f = findUnlocked(id);
            if (f) resolveDeps(id, false);
        }
    }

    // Update all enabled features (per-frame call).
    void updateAll() {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        for (auto& f : features_) {
            if (f->isEnabled()) {
                f->onUpdate();
            }
        }
    }

    // Get enabled feature count.
    std::size_t enabledCount() const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        std::size_t count = 0;
        for (auto& f : features_) {
            if (f->isEnabled()) ++count;
        }
        return count;
    }

    // Get all active (enabled) feature IDs.
    std::vector<std::string> activeFeatureIds() const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        std::vector<std::string> ids;
        for (auto& f : features_) {
            if (f->isEnabled()) {
                ids.push_back(f->id());
            }
        }
        return ids;
    }

    // Get feature IDs for a category (regardless of enabled state).
    std::vector<std::string> idsInCategory(FeatureCategory cat) const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        std::vector<std::string> ids;
        for (auto& f : features_) {
            if (f->category() == cat) {
                ids.push_back(f->id());
            }
        }
        return ids;
    }

    // Check if any features are currently enabled.
    bool anyEnabled() const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        for (auto& f : features_) {
            if (f->isEnabled()) return true;
        }
        return false;
    }

    // --- Config persistence -----------------------------------------------

    // Persist all feature states and options to ConfigManager.
    // This should be called before shutdown.
    void persistToConfig(nova::config::ConfigManager& cfg) {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        for (auto& f : features_) {
            if (!f->isEnabled()) continue;

            // Save enabled state
            cfg.set_bool("features." + f->id() + ".enabled", true);

            // Save each option
            for (auto& opt : f->options_) {
                auto key = f->optionConfigKey(opt.name());
                switch (opt.kind()) {
                    case OptionKind::Toggle:
                        cfg.set_bool(key, opt.getBool());
                        break;
                    case OptionKind::IntRange:
                        cfg.set_int(key, opt.getInt());
                        break;
                    case OptionKind::FloatRange:
                        cfg.set_float(key, opt.getFloat());
                        break;
                    case OptionKind::Choice:
                        cfg.set_string(key, opt.choiceCurrent());
                        break;
                }
            }
        }
    }

    // Restore all feature states and options from ConfigManager.
    // Must be called after all features are registered.
    void restoreFromConfig(nova::config::ConfigManager& cfg) {
        std::unique_lock<std::shared_mutex> lock(mtx_);
        for (auto& f : features_) {
            // Restore enabled state
            bool enabled = cfg.get_bool("features." + f->id() + ".enabled", false);
            if (enabled && !f->isEnabled()) {
                f->setEnabled(true);
                f->onInit();
            }

            // Restore each option
            for (auto& opt : f->options_) {
                auto key = f->optionConfigKey(opt.name());
                switch (opt.kind()) {
                    case OptionKind::Toggle:
                        opt.setBool(cfg.get_bool(key, opt.getBool()));
                        break;
                    case OptionKind::IntRange:
                        opt.setInt(cfg.get_int(key, opt.getInt()));
                        break;
                    case OptionKind::FloatRange:
                        opt.setFloat(static_cast<float>(cfg.get_float(key, static_cast<double>(opt.getFloat()))));
                        break;
                    case OptionKind::Choice: {
                        std::string val = cfg.get_string(key, opt.choiceCurrent());
                        const auto& opts = opt.options();
                        for (size_t i = 0; i < opts.size(); ++i) {
                            if (opts[i] == val) {
                                opt.setChoiceIndex(i);
                                break;
                            }
                        }
                        break;
                    }
                }
            }
        }
    }

    // Callback type for feature state changes.
    using StateChangeCallback = std::function<void(const std::string& featureId, bool enabled)>;

    // Set a callback that fires whenever a feature's enabled state changes.
    void onStateChanged(StateChangeCallback cb) {
        std::unique_lock<std::shared_mutex> lock(mtx_);
        on_state_change_ = std::move(cb);
    }

    // Get the current state change callback.
    const StateChangeCallback& stateChangedCallback() const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return on_state_change_;
    }

    // --- Dependency management ------------------------------------------------

    // Register a dependency: `featureId` requires `dep` to be satisfied.
    void addDependency(const std::string& featureId, FeatureDependency dep) {
        std::unique_lock<std::shared_mutex> lock(mtx_);
        dep_manager_.registerDependency(featureId, std::move(dep));
    }

    // Register multiple dependencies for a feature.
    void addDependencies(const std::string& featureId,
                         const std::vector<FeatureDependency>& deps) {
        std::unique_lock<std::shared_mutex> lock(mtx_);
        dep_manager_.registerDependency(featureId, deps);
    }

    // Check if a feature has dependencies.
    bool hasDependencies(const std::string& featureId) const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return dep_manager_.hasDependencies(featureId);
    }

    // Get all features that depend on a given feature.
    std::vector<std::string> dependentsOf(const std::string& featureId) const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return dep_manager_.dependentsOf(featureId);
    }

    // Detect circular dependencies. Returns true if any cycle exists.
    bool hasCircularDependencies() const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return dep_manager_.hasCircularDependencies();
    }

    // Get a human-readable dependency graph.
    std::string dependencyGraphDescription() const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return dep_manager_.dependencyGraphDescription();
    }

    // Resolve dependencies when a feature is enabled/disabled.
    // Calls enable/disable on affected features and fires callbacks.
    // Returns IDs of auto-toggled features.
    std::vector<std::string> resolveDeps(const std::string& featureId,
                                          bool enabled) {
        return dep_manager_.resolveDeps(
            featureId, enabled,
            [this](const std::string& fid, const std::string& optName)
                -> std::optional<double> {
                auto* f = findUnlocked(fid);
                if (!f) return std::nullopt;
                // Empty option name means: feature exists (is "enabled").
                if (optName.empty()) {
                    return f->isEnabled() ? 1.0 : 0.0;
                }
                // Look up the option and return its current value.
                for (auto& opt : f->options_) {
                    if (opt.name() == optName) {
                        switch (opt.kind()) {
                            case OptionKind::Toggle:
                                return opt.getBool() ? 1.0 : 0.0;
                            case OptionKind::IntRange:
                                return static_cast<double>(opt.getInt());
                            case OptionKind::FloatRange:
                                return opt.getFloat();
                            case OptionKind::Choice:
                                return static_cast<double>(opt.choiceIndex());
                        }
                    }
                }
                return std::nullopt;
            });
    }

    // Resolve the entire dependency graph (after config restore, etc.).
    std::vector<std::string> resolveAllDeps() {
        return dep_manager_.resolveAll(
            [this](const std::string& fid, const std::string& optName)
                -> std::optional<double> {
                auto* f = findUnlocked(fid);
                if (!f) return std::nullopt;
                if (optName.empty()) {
                    return f->isEnabled() ? 1.0 : 0.0;
                }
                for (auto& opt : f->options_) {
                    if (opt.name() == optName) {
                        switch (opt.kind()) {
                            case OptionKind::Toggle:
                                return opt.getBool() ? 1.0 : 0.0;
                            case OptionKind::IntRange:
                                return static_cast<double>(opt.getInt());
                            case OptionKind::FloatRange:
                                return opt.getFloat();
                            case OptionKind::Choice:
                                return static_cast<double>(opt.choiceIndex());
                        }
                    }
                }
                return std::nullopt;
            });
    }

    // Access the dependency manager (for external use, e.g. diagnostics).
    FeatureDependencyManager& dependencyManager() {
        std::unique_lock<std::shared_mutex> lock(mtx_);
        return dep_manager_;
    }
    const FeatureDependencyManager& dependencyManager() const {
        std::shared_lock<std::shared_mutex> lock(mtx_);
        return dep_manager_;
    }

private:
    std::vector<std::unique_ptr<Feature>> features_;
    std::unordered_map<std::string, Feature*> index_;
    StateChangeCallback on_state_change_;
    FeatureDependencyManager dep_manager_;
    mutable std::shared_mutex mtx_;
};

} // namespace nova::features
