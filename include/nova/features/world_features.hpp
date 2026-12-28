// include/nova/features/world_features.hpp
//
// NovaMenuFramework — Milestone 4: World category features.
//
// Simulated features for world controls:
//   - WorldTime: 24-hour time slider simulation.
//   - WorldWeather: Weather choice selector simulation.
//   - WorldGravity: Gravity multiplier slider simulation.
//   - WorldFog: Fog distance slider simulation.
//
// All features are clearly labeled as simulations.

#pragma once

#include "nova/features/feature.hpp"

namespace nova::features {

// WorldTime: Simulated time of day control.
class WorldTimeFeature : public Feature {
public:
    WorldTimeFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "world_time"; }
    std::string name() const override { return "World Time"; }
    std::string description() const override { return "Simulated 24-hour time of day control (0.0 - 24.0)."; }
    FeatureCategory category() const override { return FeatureCategory::World; }

    void registerOptions() override {
        options_.emplace_back("time", "Time of Day (hours)", OptionKind::FloatRange);
        options_.back().setFloatBounds(0.0f, 24.0f);
    }

    bool execute(float deltaTime) override {
        auto* opt = option("time");
        if (!opt) return false;
        float hours = opt->getFloat();
        simulated_hour_ = hours;
        // Simulate day/night cycle lighting based on hour.
        bool isNight = hours < 6.0f || hours > 20.0f;
        simulated_is_night_ = isNight;
        (void)deltaTime;
        return true;
    }

private:
    float simulated_hour_{12.0f};
    bool simulated_is_night_{false};
};

// WorldWeather: Simulated weather selector.
class WorldWeatherFeature : public Feature {
public:
    WorldWeatherFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "world_weather"; }
    std::string name() const override { return "World Weather"; }
    std::string description() const override { return "Simulated weather selector (Clear, Rainy, Foggy, Snowy, Overcast)."; }
    FeatureCategory category() const override { return FeatureCategory::World; }

    void registerOptions() override {
        options_.emplace_back("weather", "Weather", OptionKind::Choice,
            std::vector<std::string>{"Clear", "Rainy", "Foggy", "Snowy", "Overcast"});
    }

    bool execute(float deltaTime) override {
        auto* opt = option("weather");
        if (!opt) return false;
        simulated_weather_ = opt->choiceCurrent();
        (void)deltaTime;
        return true;
    }

private:
    std::string simulated_weather_{"Clear"};
};

// WorldGravity: Simulated gravity multiplier.
class WorldGravityFeature : public Feature {
public:
    WorldGravityFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "world_gravity"; }
    std::string name() const override { return "World Gravity"; }
    std::string description() const override { return "Simulated world gravity multiplier (0.1x - 3.0x)."; }
    FeatureCategory category() const override { return FeatureCategory::World; }

    void registerOptions() override {
        options_.emplace_back("gravity_mult", "Gravity Multiplier", OptionKind::FloatRange);
    }

    bool execute(float deltaTime) override {
        auto* opt = option("gravity_mult");
        if (!opt) return false;
        float mult = opt->getFloat();
        simulated_gravity_ = 9.81f * mult; // m/s²
        // Simulate a falling object's acceleration.
        simulated_fall_speed_ += simulated_gravity_ * deltaTime;
        (void)deltaTime;
        return true;
    }

private:
    float simulated_gravity_{9.81f};
    float simulated_fall_speed_{0.0f};
};

// WorldFog: Simulated fog distance control.
class WorldFogFeature : public Feature {
public:
    WorldFogFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "world_fog"; }
    std::string name() const override { return "World Fog"; }
    std::string description() const override { return "Simulated fog rendering distance (10m - 1000m)."; }
    FeatureCategory category() const override { return FeatureCategory::World; }

    void registerOptions() override {
        options_.emplace_back("fog_distance", "Fog Distance (m)", OptionKind::IntRange);
    }

    bool execute(float deltaTime) override {
        auto* opt = option("fog_distance");
        if (!opt) return false;
        simulated_fog_distance_ = static_cast<float>(opt->getInt());
        (void)deltaTime;
        return true;
    }

private:
    float simulated_fog_distance_{100.0f};
};

} // namespace nova::features
