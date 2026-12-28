// include/nova/features/sim_backend.hpp
//
// NovaMenuFramework — Milestone 4: Feature simulation backend.
//
// SimFeatureBackend is responsible for executing registered features on a
// per-frame basis. It decouples feature definitions (in FeatureRegistry)
// from their execution logic (in Feature implementations).
//
// The backend:
//   - Receives a FeatureRegistry reference
//   - Calls execute() on all enabled features each frame
//   - Collects execution statistics and error reporting
//   - Provides a clean interface for swapping in real GTA V backends later
//
// All features executed by this backend are simulations (isSimulation() == true).
// No GUI dependencies — execution is pure logic.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "nova/features/feature_registry.hpp"

namespace nova::features {

// Execution statistics for a single feature tick.
struct FeatureExecResult {
    std::string featureId;
    bool executed{false};
    bool success{true};
    float deltaTime{0.0f};
    std::string errorMessage;
};

// SimFeatureBackend — executes features per-frame.
//
// Lifecycle:
//   setRegistry(&registry) — set the feature registry to drive
//   executeFrame(deltaTime) — execute all enabled features once
//
// The backend does NOT own the registry; the composition root sets it.

class SimFeatureBackend {
public:
    SimFeatureBackend() = default;
    ~SimFeatureBackend() = default;

    // Set the feature registry to execute. Must be called before executeFrame().
    void setRegistry(FeatureRegistry* registry);

    // Execute all enabled features once. Returns execution results for all features.
    // Each result indicates whether the feature ran, succeeded, and its delta time.
    std::vector<FeatureExecResult> executeFrame(float deltaTime);

    // Execute a single feature by ID. Returns the execution result.
    FeatureExecResult executeFeature(const std::string& featureId, float deltaTime);

    // Reset execution statistics (call at start of each frame).
    void reset();

    // Get the total number of features managed.
    std::size_t featureCount() const;

    // Get the number of currently enabled features.
    std::size_t enabledCount() const;

    // Check if the backend has been initialized with a registry.
    bool hasRegistry() const { return registry_ != nullptr; }

    // Get the last execution result for a feature (by ID).
    const FeatureExecResult* lastResult(const std::string& featureId) const;

private:
    FeatureRegistry* registry_{nullptr};
    // Cache of last execution results (for quick lookup).
    std::vector<FeatureExecResult> lastResults_;
};

} // namespace nova::features
