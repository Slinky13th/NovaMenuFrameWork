// include/nova/features/self_features.hpp
//
// NovaMenuFramework — Milestone 4: Self category features.
//
// Simulated features for player self:
//   - GodMode: Simulates invincibility by keeping a health counter above 0.
//   - NeverWanted: Simulates clearing wanted stars each frame.
//   - SuperSpeed: Increases simulated player speed via an option slider.
//   - SuperJump: Increases jump height via an option slider.
//
// All features are clearly labeled as simulations.

#pragma once

#include "nova/features/feature.hpp"

namespace nova::features {

// GodMode: Simulated invincibility feature.
class GodModeFeature : public Feature {
public:
    GodModeFeature() : Feature() {}

    std::string id() const override { return "god_mode"; }
    std::string name() const override { return "God Mode"; }
    std::string description() const override { return "Simulated invincibility. Player takes no damage."; }
    FeatureCategory category() const override { return FeatureCategory::Self; }

    bool execute(float deltaTime) override {
        // Simulate health staying at maximum by incrementing it each frame.
        // In a real GTA V backend, this would prevent damage processing.
        simulated_health_ = 200.0f; // max health in GTA V
        (void)deltaTime;
        return true;
    }

private:
    float simulated_health_{200.0f};
};

// NeverWanted: Simulates clearing wanted level.
class NeverWantedFeature : public Feature {
public:
    NeverWantedFeature() : Feature() {}

    std::string id() const override { return "never_wanted"; }
    std::string name() const override { return "Never Wanted"; }
    std::string description() const override { return "Simulated zero wanted level. Keeps stars at 0."; }
    FeatureCategory category() const override { return FeatureCategory::Self; }

    bool execute(float deltaTime) override {
        // Simulate wanted level being held at zero.
        // In a real GTA V backend, this would clear wanted stars each frame.
        simulated_wanted_level_ = 0;
        (void)deltaTime;
        return true;
    }

private:
    int simulated_wanted_level_{0};
};

// SuperSpeed: Speed multiplier feature with configurable slider.
class SuperSpeedFeature : public Feature {
public:
    SuperSpeedFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "super_speed"; }
    std::string name() const override { return "Super Speed"; }
    std::string description() const override { return "Simulated movement speed multiplier (1.0x - 5.0x)."; }
    FeatureCategory category() const override { return FeatureCategory::Self; }

    void registerOptions() override {
        options_.emplace_back("speed_multiplier", "Speed Multiplier", OptionKind::FloatRange);
    }

    bool execute(float deltaTime) override {
        // Simulate applying speed multiplier to player movement.
        auto* opt = option("speed_multiplier");
        if (!opt) return false;

        float multiplier = opt->getFloat();
        // Simulate speed being applied: update simulated position based on speed.
        simulated_position_ += multiplier * deltaTime * 10.0f; // arbitrary distance units
        return true;
    }

private:
    float simulated_position_{0.0f};
};

// SuperJump: Jump height multiplier with configurable slider.
class SuperJumpFeature : public Feature {
public:
    SuperJumpFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "super_jump"; }
    std::string name() const override { return "Super Jump"; }
    std::string description() const override { return "Simulated jump height multiplier (1.0x - 10.0x)."; }
    FeatureCategory category() const override { return FeatureCategory::Self; }

    void registerOptions() override {
        options_.emplace_back("jump_multiplier", "Jump Multiplier", OptionKind::FloatRange);
    }

    bool execute(float deltaTime) override {
        auto* opt = option("jump_multiplier");
        if (!opt) return false;

        float multiplier = opt->getFloat();
        // Simulate jump height: each frame adds multiplier * deltaTime to height.
        // When player "jumps", this value is used to determine apex.
        simulated_jump_height_ = multiplier * 2.0f; // max height in meters
        (void)deltaTime;
        return true;
    }

private:
    float simulated_jump_height_{2.0f};
};

} // namespace nova::features
