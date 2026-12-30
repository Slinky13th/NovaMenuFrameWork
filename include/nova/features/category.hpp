// include/nova/features/category.hpp
//
// Feature categories for the NovaMenuFramework feature system.
// Categories are used for grouping, filtering, and menu sidebar display.

#pragma once

#include <string>

namespace nova::features {

/**
 * Feature categories used for grouping, filtering, and menu sidebar display.
 * Each category represents a logical group of related in-game features.
 */
enum class FeatureCategory {
    Self,           ///< Features affecting the local player (speed, invincibility, etc.)
    Vehicle,        ///< Vehicle-related features (spawn, speed, handling)
    Weapons,        ///< Weapon features (ammo, damage, range)
    World,          ///< World-level modifications (time, weather, traffic)
    Teleport,       ///< Teleportation features (location jump, coordinates)
    Protections,    ///< Defensive features (anti-turret, anti-sniper, crash protection)
    Online,         ///< Online multiplayer features (join player, invite, session)
    Unknown = -1    ///< Unassigned or unrecognized category
};

/**
 * Return a human-readable label for a feature category.
 * The returned string is suitable for display in the menu sidebar or badges.
 * @param cat  The category to look up.
 * @return     A static C-string label (e.g. "Self", "Vehicle", "Online"). Returns "Unknown" for unrecognised values.
 */
inline const char* categoryLabel(FeatureCategory cat) {
    switch (cat) {
        case FeatureCategory::Self:          return "Self";
        case FeatureCategory::Vehicle:       return "Vehicle";
        case FeatureCategory::Weapons:       return "Weapons";
        case FeatureCategory::World:         return "World";
        case FeatureCategory::Teleport:      return "Teleport";
        case FeatureCategory::Protections:   return "Protections";
        case FeatureCategory::Online:        return "Online";
        default:                             return "Unknown";
    }
}

} // namespace nova::features
