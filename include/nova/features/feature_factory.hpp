// include/nova/features/feature_factory.hpp
//
// NovaMenuFramework — Milestone 4: Feature factory.
//
// Creates and registers all features across all categories.
// Provides a single function to populate a FeatureRegistry with the
// complete feature set.

#pragma once

#include "nova/features/feature_registry.hpp"

namespace nova::features {

// Register all built-in features to the given registry.
// Returns true if all features were registered successfully,
// false if any duplicate registration failed.
bool registerAllFeatures(FeatureRegistry& registry);

// Get a list of all registered feature IDs (convenience accessor).
std::vector<std::string> allFeatureIds();

} // namespace nova::features
