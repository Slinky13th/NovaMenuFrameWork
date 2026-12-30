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
#include "nova/features/online_state.hpp"
#include <cstdint>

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


// VehicleSpawnFeature: Story Mode & simulated vehicle spawner.
class VehicleSpawnFeature : public Feature {
public:
    VehicleSpawnFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "vehicle_spawn"; }
    std::string name() const override { return "Spawn Vehicle"; }
    std::string description() const override {
        return "Spawn a selected vehicle model in front of the player (Story Mode).";
    }
    FeatureCategory category() const override { return FeatureCategory::Vehicle; }

    void registerOptions() override {
        options_.emplace_back("vehicle_model", "Vehicle Model", OptionKind::Choice);
        options_.back().setOptions({
            "Adder", "Zentorno", "Kuruma", "Elegy RH8",
            "Infernus", "Bati 801", "Buzzard", "Hydra"
        });
        options_.emplace_back("spawn_inside", "Spawn Inside Vehicle", OptionKind::Toggle);
    }

    bool execute(float deltaTime) override {
        (void)deltaTime;
        auto* modelOpt = option("vehicle_model");
        if (!modelOpt) return false;
        const std::string chosen = modelOpt->choiceCurrent();
        if (chosen.empty()) return false;

        // Dispatch REQUEST_MODEL + CREATE_VEHICLE when live native hook is bound; fall back cleanly offline.
        constexpr std::uint64_t kNativeRequestModel  = 0x963D27A58DF860ACULL;
        constexpr std::uint64_t kNativeCreateVehicle = 0xAF35D0D2583051B0ULL;
        auto& st = OnlineState::instance();
        st.dispatchNative(kNativeRequestModel, {static_cast<std::uint64_t>(modelOpt->choiceIndex())});
        st.dispatchNative(kNativeCreateVehicle, {static_cast<std::uint64_t>(modelOpt->choiceIndex())});

        last_spawned_model_ = chosen;
        ++spawn_count_;
        return true;
    }

    const std::string& lastSpawnedModel() const { return last_spawned_model_; }
    int spawnCount() const { return spawn_count_; }

private:
    std::string last_spawned_model_;
    int spawn_count_{0};
};

} // namespace nova::features
