// include/nova/features/category.hpp
//
// Feature categories for the NovaMenuFramework feature system.
// Categories are used for grouping, filtering, and menu sidebar display.

#pragma once

#include <string>

namespace nova::features {

enum class FeatureCategory {
    Self,
    Vehicle,
    Weapons,
    World,
    Teleport,
    Protections,
    Online,
    Unknown = -1
};

// Human-readable category label suitable for menu sidebar / badges.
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
