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


// Compute 32-bit RAGE Jenkins one-at-a-time (joaat) hash for GTA V model names.
inline std::uint32_t joaat(const std::string& key) {
    std::uint32_t hash = 0;
    for (unsigned char ch : key) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<unsigned char>(ch + ('a' - 'A'));
        hash += ch;
        hash += (hash << 10);
        hash ^= (hash >> 6);
    }
    hash += (hash << 3);
    hash ^= (hash >> 11);
    hash += (hash << 15);
    return hash;
}

struct VehicleCatalogEntry {
    std::string displayName;
    std::string spawnName;
};

class VehicleSpawnFeature : public Feature {
public:
    VehicleSpawnFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "vehicle_spawn"; }
    std::string name() const override { return "Spawn Vehicle"; }
    std::string description() const override {
        return "Spawn a categorized GTA V vehicle model using its RAGE joaat hash.";
    }
    FeatureCategory category() const override { return FeatureCategory::Vehicle; }

    static const std::vector<std::string>& classNames() {
        static const std::vector<std::string> kClasses = {
            "Super", "Sports", "Muscle", "Off-Road",
            "Motorcycles", "Helicopters", "Planes", "Emergency & Military"
        };
        return kClasses;
    }

    static const std::vector<VehicleCatalogEntry>& modelsForClass(const std::string& cls) {
        static const std::vector<VehicleCatalogEntry> kSuper = {
            {"Adder", "adder"}, {"Zentorno", "zentorno"}, {"T20", "t20"},
            {"Krieger", "krieger"}, {"Emerus", "emerus"}, {"Turismo R", "turismor"}
        };
        static const std::vector<VehicleCatalogEntry> kSports = {
            {"Elegy RH8", "elegy2"}, {"Itali GTO", "italigto"}, {"Pariah", "pariah"},
            {"Jester RR", "jester4"}, {"Comet S2", "comet6"}
        };
        static const std::vector<VehicleCatalogEntry> kMuscle = {
            {"Dominator", "dominator"}, {"Gauntlet Hellfire", "gauntlet4"},
            {"Duke O'Death", "dukes2"}, {"Sabre Turbo", "sabregt"}, {"Buffalo STX", "buffalo4"}
        };
        static const std::vector<VehicleCatalogEntry> kOffRoad = {
            {"Kuruma (Armored)", "kuruma2"}, {"Nightshark", "nightshark"},
            {"Insurgent", "insurgent2"}, {"Trophy Truck", "trophytruck"}, {"Sanchez", "sanchez"}
        };
        static const std::vector<VehicleCatalogEntry> kBikes = {
            {"Bati 801", "bati"}, {"Hakuchou Drag", "hakuchou2"}, {"Shotaro", "shotaro"},
            {"Shinobi", "shinobi"}, {"Oppressor Mk II", "oppressor2"}
        };
        static const std::vector<VehicleCatalogEntry> kHelis = {
            {"Buzzard", "buzzard2"}, {"Akula", "akula"}, {"Savage", "savage"},
            {"Sparrow", "seasparrow2"}, {"Cargobob", "cargobob"}
        };
        static const std::vector<VehicleCatalogEntry> kPlanes = {
            {"Hydra", "hydra"}, {"P-996 LAZER", "lazer"}, {"B-11 Strikeforce", "strikeforce"},
            {"F-160 Raiju", "raiju"}, {"Besra", "besra"}
        };
        static const std::vector<VehicleCatalogEntry> kMilitary = {
            {"Rhino Tank", "rhino"}, {"TM-02 Khanjali", "khanjali"},
            {"Police Cruiser", "police3"}, {"FIB Buffalo", "fbi"}, {"SWAT Riot", "riot"}
        };
        if (cls == "Sports") return kSports;
        if (cls == "Muscle") return kMuscle;
        if (cls == "Off-Road") return kOffRoad;
        if (cls == "Motorcycles") return kBikes;
        if (cls == "Helicopters") return kHelis;
        if (cls == "Planes") return kPlanes;
        if (cls == "Emergency & Military") return kMilitary;
        return kSuper;
    }

    void registerOptions() override {
        options_.emplace_back("vehicle_class", "Vehicle Class", OptionKind::Choice);
        auto* classOpt = &options_.back();
        classOpt->setOptions(classNames());
        classOpt->setOnChange([this]() { syncModelsForSelectedClass(); });

        options_.emplace_back("vehicle_model", "Vehicle Model", OptionKind::Choice);
        options_.emplace_back("spawn_inside", "Spawn Inside Vehicle", OptionKind::Toggle);
        syncModelsForSelectedClass();
    }

    void syncModelsForSelectedClass() {
        auto* classOpt = option("vehicle_class");
        auto* modelOpt = option("vehicle_model");
        if (!classOpt || !modelOpt) return;
        const auto& entries = modelsForClass(classOpt->choiceCurrent());
        std::vector<std::string> labels;
        labels.reserve(entries.size());
        for (const auto& e : entries) labels.push_back(e.displayName);
        modelOpt->setOptions(labels);
        modelOpt->setChoiceIndex(0);
    }

    std::string selectedSpawnName() const {
        const auto* classOpt = option("vehicle_class");
        const auto* modelOpt = option("vehicle_model");
        if (!classOpt || !modelOpt) return "adder";
        const auto& entries = modelsForClass(classOpt->choiceCurrent());
        const std::size_t idx = modelOpt->choiceIndex();
        if (idx < entries.size()) return entries[idx].spawnName;
        return entries.empty() ? "adder" : entries[0].spawnName;
    }

    std::uint32_t selectedModelHash() const { return joaat(selectedSpawnName()); }

    bool execute(float deltaTime) override {
        (void)deltaTime;
        auto* modelOpt = option("vehicle_model");
        if (!modelOpt) return false;
        const std::string chosen = modelOpt->choiceCurrent();
        if (chosen.empty()) return false;

        const std::string spawnName = selectedSpawnName();
        const std::uint32_t modelHash = joaat(spawnName);

        constexpr std::uint64_t kNativeRequestModel  = 0x963D27A58DF860ACULL;
        constexpr std::uint64_t kNativeCreateVehicle = 0xAF35D0D2583051B0ULL;
        auto& st = OnlineState::instance();
        st.dispatchNative(kNativeRequestModel, {static_cast<std::uint64_t>(modelHash)});
        st.dispatchNative(kNativeCreateVehicle, {static_cast<std::uint64_t>(modelHash)});

        last_spawned_model_ = chosen;
        last_spawned_hash_  = modelHash;
        ++spawn_count_;
        return true;
    }

    const std::string& lastSpawnedModel() const { return last_spawned_model_; }
    std::uint32_t lastSpawnedHash() const { return last_spawned_hash_; }
    int spawnCount() const { return spawn_count_; }

private:
    std::string last_spawned_model_;
    std::uint32_t last_spawned_hash_{0};
    int spawn_count_{0};
};

} // namespace nova::features
