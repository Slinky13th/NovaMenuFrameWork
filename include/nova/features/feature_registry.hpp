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
#include <string>
#include <unordered_map>
#include <vector>

#include "nova/features/feature.hpp"
#include "nova/features/category.hpp"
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
        auto it = index_.find(id);
        return it == index_.end() ? nullptr : it->second;
    }

    const Feature* find(const std::string& id) const {
        auto it = index_.find(id);
        return it == index_.end() ? nullptr : it->second;
    }

    // Whether a feature with the given ID is registered.
    bool has(const std::string& id) const {
        return index_.find(id) != index_.end();
    }

    // Number of registered features.
    std::size_t size() const { return features_.size(); }

    // Get all registered features (read-only).
    const std::vector<std::unique_ptr<Feature>>& allFeatures() const {
        return features_;
    }

    // Get features filtered by category.
    std::vector<Feature*> findByCategory(FeatureCategory cat) const {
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

    // Enable a feature: calls onInit() exactly once.
    // Idempotent: returning true for already-enabled features.
    bool enable(const std::string& id) {
        auto* f = find(id);
        if (!f) return false;
        if (!f->isEnabled()) {
            f->setEnabled(true);
            f->onInit();
            return true;
        }
        return true;
    }

    // Disable a feature: calls onShutdown() exactly once.
    // Idempotent: returning true for already-disabled features.
    bool disable(const std::string& id) {
        auto* f = find(id);
        if (!f) return false;
        if (f->isEnabled()) {
            f->setEnabled(false);
            f->onShutdown();
            return true;
        }
        return true;
    }

    // Enable all registered features.
    void enableAll() {
        for (auto& f : features_) {
            if (!f->isEnabled()) {
                f->setEnabled(true);
                f->onInit();
            }
        }
    }

    // Disable all registered features.
    void disableAll() {
        for (auto& f : features_) {
            if (f->isEnabled()) {
                f->setEnabled(false);
                f->onShutdown();
            }
        }
    }

    // Update all enabled features (per-frame call).
    void updateAll() {
        for (auto& f : features_) {
            if (f->isEnabled()) {
                f->onUpdate();
            }
        }
    }

    // Get enabled feature count.
    std::size_t enabledCount() const {
        std::size_t count = 0;
        for (auto& f : features_) {
            if (f->isEnabled()) ++count;
        }
        return count;
    }

    // Get all active (enabled) feature IDs.
    std::vector<std::string> activeFeatureIds() const {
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
        for (auto& f : features_) {
            if (f->isEnabled()) return true;
        }
        return false;
    }

    // --- Config persistence -----------------------------------------------

    // Persist all feature states and options to ConfigManager.
    // This should be called before shutdown.
    void persistToConfig(nova::config::ConfigManager& cfg) {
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
        on_state_change_ = std::move(cb);
    }

    // Get the current state change callback.
    const StateChangeCallback& stateChangedCallback() const { return on_state_change_; }

private:
    std::vector<std::unique_ptr<Feature>> features_;
    std::unordered_map<std::string, Feature*> index_;
    StateChangeCallback on_state_change_;
};

} // namespace nova::features
