// src/features/feature_factory.cpp
//
// NovaMenuFramework — Milestone 4: Feature factory implementation.
// Registers all features across all categories.

#include "nova/features/feature_factory.hpp"
#include "nova/features/self_features.hpp"
#include "nova/features/vehicle_features.hpp"
#include "nova/features/weapon_features.hpp"
#include "nova/features/world_features.hpp"
#include "nova/features/teleport_features.hpp"
#include "nova/features/protection_features.hpp"
#include "nova/features/online_features.hpp"

namespace nova::features {

bool registerAllFeatures(FeatureRegistry& registry) {
    bool all_ok = true;

    // Helper lambda: register a feature and check the result.
    auto add = [&](std::unique_ptr<Feature> f) {
        if (!registry.registerFeature(std::move(f))) {
            all_ok = false;
        }
    };

    // --- Self features ----------------------------------------------------
    add(std::make_unique<GodModeFeature>());
    add(std::make_unique<NeverWantedFeature>());
    add(std::make_unique<SuperSpeedFeature>());
    add(std::make_unique<SuperJumpFeature>());

    // --- Vehicle features -------------------------------------------------
    add(std::make_unique<VehicleSpeedFeature>());
    add(std::make_unique<VehicleDamageFeature>());
    add(std::make_unique<VehicleJumpFeature>());
    add(std::make_unique<VehicleFlyFeature>());
    add(std::make_unique<VehicleSpawnFeature>());

    // --- Weapons features -------------------------------------------------
    add(std::make_unique<WeaponDamageFeature>());
    add(std::make_unique<NoReloadFeature>());
    add(std::make_unique<RapidFireFeature>());
    add(std::make_unique<WeaponRangeFeature>());

    // --- World features ---------------------------------------------------
    add(std::make_unique<WorldTimeFeature>());
    add(std::make_unique<WorldWeatherFeature>());
    add(std::make_unique<WorldGravityFeature>());
    add(std::make_unique<WorldFogFeature>());

    // --- Teleport features ------------------------------------------------
    add(std::make_unique<TeleportLocationFeature>());
    add(std::make_unique<TeleportCoordsFeature>());
    add(std::make_unique<TeleportHistoryFeature>());

    // --- Protections features ---------------------------------------------
    add(std::make_unique<AntiKillCamFeature>());
    add(std::make_unique<AntiTrollFeature>());
    add(std::make_unique<FeatureMonitorFeature>());
    add(std::make_unique<ConfigValidationFeature>());

    // --- Online features --------------------------------------------------
    add(std::make_unique<JoinPlayerFeature>());
    add(std::make_unique<InvitePlayerFeature>());
    add(std::make_unique<TeleportToPlayerFeature>());
    add(std::make_unique<PlayerStatsFeature>());
    add(std::make_unique<SessionInfoFeature>());

    return all_ok;
}

std::vector<std::string> allFeatureIds() {
    FeatureRegistry registry;
    registerAllFeatures(registry);
    std::vector<std::string> ids;
    for (auto& f : registry.allFeatures()) {
        ids.push_back(f->id());
    }
    return ids;
}

} // namespace nova::features
