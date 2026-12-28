// include/nova/features/weapon_features.hpp
//
// NovaMenuFramework — Milestone 4: Weapons category features.
//
// Simulated features for weapons:
//   - WeaponDamage: Damage multiplier slider.
//   - NoReload: Simulated infinite ammo / no reload.
//   - RapidFire: Fire rate multiplier slider.
//   - WeaponRange: Projectile range multiplier slider.
//
// All features are clearly labeled as simulations.

#pragma once

#include "nova/features/feature.hpp"

namespace nova::features {

// WeaponDamage: Damage multiplier for weapons.
class WeaponDamageFeature : public Feature {
public:
    WeaponDamageFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "weapon_damage"; }
    std::string name() const override { return "Weapon Damage Multiplier"; }
    std::string description() const override { return "Simulated weapon damage multiplier (1.0x - 10.0x)."; }
    FeatureCategory category() const override { return FeatureCategory::Weapons; }

    void registerOptions() override {
        options_.emplace_back("damage_mult", "Damage Multiplier", OptionKind::FloatRange);
    }

    bool execute(float deltaTime) override {
        auto* opt = option("damage_mult");
        if (!opt) return false;
        float mult = opt->getFloat();
        simulated_damage_output_ = 50.0f * mult; // base damage * multiplier
        (void)deltaTime;
        return true;
    }

private:
    float simulated_damage_output_{50.0f};
};

// NoReload: Simulated infinite ammo (no reload needed).
class NoReloadFeature : public Feature {
public:
    NoReloadFeature() : Feature() {}

    std::string id() const override { return "no_reload"; }
    std::string name() const override { return "No Reload"; }
    std::string description() const override { return "Simulated infinite ammo. No reload required."; }
    FeatureCategory category() const override { return FeatureCategory::Weapons; }

    bool execute(float deltaTime) override {
        // Simulate ammo counter staying at maximum.
        simulated_ammo_ = 30; // max magazine
        simulated_clip_ = 30; // max clip
        (void)deltaTime;
        return true;
    }

private:
    int simulated_ammo_{30};
    int simulated_clip_{30};
};

// RapidFire: Fire rate multiplier.
class RapidFireFeature : public Feature {
public:
    RapidFireFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "rapid_fire"; }
    std::string name() const override { return "Rapid Fire"; }
    std::string description() const override { return "Simulated fire rate multiplier (1.0x - 10.0x)."; }
    FeatureCategory category() const override { return FeatureCategory::Weapons; }

    void registerOptions() override {
        options_.emplace_back("rate_mult", "Fire Rate Multiplier", OptionKind::FloatRange);
    }

    bool execute(float deltaTime) override {
        auto* opt = option("rate_mult");
        if (!opt) return false;
        float mult = opt->getFloat();
        // Simulate cooldown between shots being reduced.
        simulated_fire_cooldown_ = 0.25f / mult; // seconds between shots
        (void)deltaTime;
        return true;
    }

private:
    float simulated_fire_cooldown_{0.25f};
};

// WeaponRange: Projectile range multiplier.
class WeaponRangeFeature : public Feature {
public:
    WeaponRangeFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "weapon_range"; }
    std::string name() const override { return "Weapon Range"; }
    std::string description() const override { return "Simulated projectile range multiplier (1.0x - 5.0x)."; }
    FeatureCategory category() const override { return FeatureCategory::Weapons; }

    void registerOptions() override {
        options_.emplace_back("range_mult", "Range Multiplier", OptionKind::FloatRange);
    }

    bool execute(float deltaTime) override {
        auto* opt = option("range_mult");
        if (!opt) return false;
        float mult = opt->getFloat();
        simulated_projectile_range_ = 100.0f * mult; // meters
        (void)deltaTime;
        return true;
    }

private:
    float simulated_projectile_range_{100.0f};
};

} // namespace nova::features
