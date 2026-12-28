// include/nova/features/vehicle_features.hpp
//
// NovaMenuFramework — Milestone 4: Vehicle category features.
//
// Simulated features for vehicles:
//   - VehicleSpeed: Speed multiplier slider for simulated vehicles.
//   - VehicleDamage: Damage resistance slider.
//   - VehicleJump: Jump height multiplier for vehicles.
//   - VehicleFly: Simulates flying capability for any vehicle.
//
// All features are clearly labeled as simulations.

#pragma once

#include "nova/features/feature.hpp"

namespace nova::features {

// VehicleSpeed: Simulated speed modifier for the player's vehicle.
class VehicleSpeedFeature : public Feature {
public:
    VehicleSpeedFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "vehicle_speed"; }
    std::string name() const override { return "Vehicle Speed"; }
    std::string description() const override { return "Simulated vehicle speed multiplier (1.0x - 5.0x)."; }
    FeatureCategory category() const override { return FeatureCategory::Vehicle; }

    void registerOptions() override {
        options_.emplace_back("speed_mult", "Speed Multiplier", OptionKind::FloatRange);
    }

    bool execute(float deltaTime) override {
        auto* opt = option("speed_mult");
        if (!opt) return false;
        float mult = opt->getFloat();
        simulated_vehicle_speed_ += mult * deltaTime * 50.0f; // simulate acceleration
        return true;
    }

private:
    float simulated_vehicle_speed_{0.0f};
};

// VehicleDamage: Damage resistance / invulnerability for vehicles.
class VehicleDamageFeature : public Feature {
public:
    VehicleDamageFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "vehicle_damage"; }
    std::string name() const override { return "Vehicle Damage Reduction"; }
    std::string description() const override { return "Simulated vehicle damage reduction (0% - 100%)."; }
    FeatureCategory category() const override { return FeatureCategory::Vehicle; }

    void registerOptions() override {
        options_.emplace_back("resistance", "Damage Reduction (%)", OptionKind::IntRange);
    }

    bool execute(float deltaTime) override {
        auto* opt = option("resistance");
        if (!opt) return false;
        int resistance = opt->getInt();
        // Simulate damage taken reduced by resistance percentage.
        simulated_damage_taken_ = 100.0f * (1.0f - static_cast<float>(resistance) / 100.0f);
        (void)deltaTime;
        return true;
    }

private:
    float simulated_damage_taken_{100.0f};
};

// VehicleJump: Jump boost for vehicles (e.g. for ramps/hills).
class VehicleJumpFeature : public Feature {
public:
    VehicleJumpFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "vehicle_jump"; }
    std::string name() const override { return "Vehicle Jump Boost"; }
    std::string description() const override { return "Simulated vehicle jump height multiplier (1.0x - 5.0x)."; }
    FeatureCategory category() const override { return FeatureCategory::Vehicle; }

    void registerOptions() override {
        options_.emplace_back("jump_mult", "Jump Multiplier", OptionKind::FloatRange);
    }

    bool execute(float deltaTime) override {
        auto* opt = option("jump_mult");
        if (!opt) return false;
        float mult = opt->getFloat();
        simulated_jump_height_ = mult * 5.0f; // meters
        (void)deltaTime;
        return true;
    }

private:
    float simulated_jump_height_{5.0f};
};

// VehicleFly: Simulates flying capability for any ground vehicle.
class VehicleFlyFeature : public Feature {
public:
    VehicleFlyFeature() : Feature() {}

    std::string id() const override { return "vehicle_fly"; }
    std::string name() const override { return "Vehicle Fly Mode"; }
    std::string description() const override { return "Simulated flying mode. Vehicle moves freely in 3D space."; }
    FeatureCategory category() const override { return FeatureCategory::Vehicle; }

    bool execute(float deltaTime) override {
        // Simulate flying: no ground collision, free vertical movement.
        simulated_flying_ = true;
        simulated_altitude_ += deltaTime * 5.0f; // ascending while active
        (void)deltaTime;
        return true;
    }

private:
    bool simulated_flying_{false};
    float simulated_altitude_{0.0f};
};

} // namespace nova::features
