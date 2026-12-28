// include/nova/features/protection_features.hpp
//
// NovaMenuFramework — Milestone 4: Protections category features.
//
// Simulated features for protection/monitoring:
//   - AntiKillCam: Simulated camera clipping prevention.
//   - AntiTroll: Simulated anti-troll shield.
//   - FeatureMonitor: Feature state monitoring dashboard.
//   - ConfigValidation: Configuration validation and integrity check.
//
// All features are clearly labeled as simulations.

#pragma once

#include "nova/features/feature.hpp"

namespace nova::features {

// AntiKillCam: Simulated anti-killcam prevention.
class AntiKillCamFeature : public Feature {
public:
    AntiKillCamFeature() : Feature() {}

    std::string id() const override { return "anti_killcam"; }
    std::string name() const override { return "Anti Killcam"; }
    std::string description() const override { return "Simulated killcam prevention. Keeps camera at safe distance."; }
    FeatureCategory category() const override { return FeatureCategory::Protections; }

    bool execute(float deltaTime) override {
        // Simulate camera distance being clamped to minimum.
        simulated_camera_distance_ = 8.0f; // minimum safe distance
        simulated_camera_clip_ = false;
        (void)deltaTime;
        return true;
    }

private:
    float simulated_camera_distance_{8.0f};
    bool simulated_camera_clip_{false};
};

// AntiTroll: Simulated anti-troll protection.
class AntiTrollFeature : public Feature {
public:
    AntiTrollFeature() : Feature() {}

    std::string id() const override { return "anti_troll"; }
    std::string name() const override { return "Anti Troll"; }
    std::string description() const override { return "Simulated troll protection. Shields against common troll actions."; }
    FeatureCategory category() const override { return FeatureCategory::Protections; }

    bool execute(float deltaTime) override {
        // Simulate troll action count being blocked.
        simulated_troll_actions_blocked_++;
        simulated_troll_shield_active_ = true;
        (void)deltaTime;
        return true;
    }

private:
    std::size_t simulated_troll_actions_blocked_{0};
    bool simulated_troll_shield_active_{false};
};

// FeatureMonitor: Monitors all feature states and reports anomalies.
class FeatureMonitorFeature : public Feature {
public:
    FeatureMonitorFeature() : Feature() {}

    std::string id() const override { return "feature_monitor"; }
    std::string name() const override { return "Feature Monitor"; }
    std::string description() const override { return "Simulated feature state monitoring. Tracks active features and resources."; }
    FeatureCategory category() const override { return FeatureCategory::Protections; }

    bool execute(float deltaTime) override {
        // Simulate monitoring active feature count and resource usage.
        simulated_active_features_ = 0; // will be updated by caller
        simulated_cpu_usage_ = 2.5f; // simulated percentage
        simulated_memory_usage_ = 128.0f; // simulated MB
        (void)deltaTime;
        return true;
    }

private:
    std::size_t simulated_active_features_{0};
    float simulated_cpu_usage_{2.5f};
    float simulated_memory_usage_{128.0f};
};

// ConfigValidation: Validates configuration integrity.
class ConfigValidationFeature : public Feature {
public:
    ConfigValidationFeature() : Feature() {}

    std::string id() const override { return "config_validation"; }
    std::string name() const override { return "Config Validation"; }
    std::string description() const override { return "Simulated configuration validation. Checks integrity of loaded settings."; }
    FeatureCategory category() const override { return FeatureCategory::Protections; }

    bool execute(float deltaTime) override {
        // Simulate config validation check.
        simulated_config_valid_ = true;
        simulated_config_issues_ = 0;
        (void)deltaTime;
        return true;
    }

private:
    bool simulated_config_valid_{true};
    std::size_t simulated_config_issues_{0};
};

} // namespace nova::features
