// include/nova/features/teleport_features.hpp
//
// NovaMenuFramework — Milestone 4: Teleport category features.
//
// Simulated features for teleportation:
//   - TeleportLocation: Choose from saved locations to teleport to.
//   - TeleportCoords: Enter custom X/Y/Z coordinates.
//   - TeleportHistory: Quick access to recently teleported locations.
//
// All features are clearly labeled as simulations.

#pragma once

#include "nova/features/feature.hpp"

namespace nova::features {

// Saved teleport location data.
struct TeleportLocation {
    std::string name;
    float x{0.0f}, y{0.0f}, z{0.0f};
};

// TeleportLocation: Choose from a list of saved locations.
class TeleportLocationFeature : public Feature {
public:
    TeleportLocationFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "teleport_location"; }
    std::string name() const override { return "Teleport Location"; }
    std::string description() const override { return "Simulated teleport to a saved location."; }
    FeatureCategory category() const override { return FeatureCategory::Teleport; }

    void registerOptions() override {
        options_.emplace_back("location", "Location", OptionKind::Choice,
            std::vector<std::string>{"Grove Street", "Sandy Shores", "Vinewood", "Airport", "Harbor"});
    }

    bool execute(float deltaTime) override {
        auto* opt = option("location");
        if (!opt) return false;

        std::string selected = opt->choiceCurrent();
        // Simulate teleporting to selected location.
        simulated_current_location_ = selected;
        simulated_teleporting_ = true;
        simulated_teleport_progress_ = 0.0f;

        // Set position based on selected location.
        for (const auto& loc : locations_) {
            if (loc.name == selected) {
                simulated_player_x_ = loc.x;
                simulated_player_y_ = loc.y;
                simulated_player_z_ = loc.z;
                break;
            }
        }
        (void)deltaTime;
        return true;
    }

private:
    std::string simulated_current_location_{"Grove Street"};
    bool simulated_teleporting_{false};
    float simulated_teleport_progress_{0.0f};
    float simulated_player_x_{0.0f};
    float simulated_player_y_{0.0f};
    float simulated_player_z_{0.0f};

    // Simulated location data (predefined).
    std::vector<TeleportLocation> locations_{
        {"Grove Street", 0.0f, 0.0f, 1.0f},
        {"Sandy Shores", 1800.0f, 2700.0f, 1050.0f},
        {"Vinewood", 450.0f, 800.0f, 150.0f},
        {"Airport", 1600.0f, 2200.0f, 30.0f},
        {"Harbor", 2500.0f, -500.0f, 5.0f}
    };
};

// TeleportCoords: Custom X/Y/Z coordinate teleport.
class TeleportCoordsFeature : public Feature {
public:
    TeleportCoordsFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "teleport_coords"; }
    std::string name() const override { return "Teleport Coords"; }
    std::string description() const override { return "Simulated teleport to custom coordinates."; }
    FeatureCategory category() const override { return FeatureCategory::Teleport; }

    void registerOptions() override {
        options_.emplace_back("coord_x", "X Coordinate", OptionKind::FloatRange);
        options_.emplace_back("coord_y", "Y Coordinate", OptionKind::FloatRange);
        options_.emplace_back("coord_z", "Z Coordinate", OptionKind::FloatRange);
    }

    bool execute(float deltaTime) override {
        auto* optX = option("coord_x");
        auto* optY = option("coord_y");
        auto* optZ = option("coord_z");
        if (!optX || !optY || !optZ) return false;

        simulated_player_x_ = optX->getFloat();
        simulated_player_y_ = optY->getFloat();
        simulated_player_z_ = optZ->getFloat();
        simulated_last_teleport_ = "Custom (" +
            std::to_string(simulated_player_x_) + ", " +
            std::to_string(simulated_player_y_) + ", " +
            std::to_string(simulated_player_z_) + ")";
        (void)deltaTime;
        return true;
    }

private:
    float simulated_player_x_{0.0f};
    float simulated_player_y_{0.0f};
    float simulated_player_z_{0.0f};
    std::string simulated_last_teleport_{"None"};
};

// TeleportHistory: Shows recently teleported locations.
class TeleportHistoryFeature : public Feature {
public:
    TeleportHistoryFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "teleport_history"; }
    std::string name() const override { return "Teleport History"; }
    std::string description() const override { return "Simulated recent teleport locations history."; }
    FeatureCategory category() const override { return FeatureCategory::Teleport; }

    void registerOptions() override {
        options_.emplace_back("history_slot", "Recent Location", OptionKind::Choice,
            std::vector<std::string>{"Grove Street", "Sandy Shores", "Vinewood"});
    }

    bool execute(float deltaTime) override {
        auto* opt = option("history_slot");
        if (!opt) return false;
        std::string selected = opt->choiceCurrent();
        simulated_last_teleport_ = "History: " + selected;
        (void)deltaTime;
        return true;
    }

private:
    std::string simulated_last_teleport_{"None"};
};

} // namespace nova::features
