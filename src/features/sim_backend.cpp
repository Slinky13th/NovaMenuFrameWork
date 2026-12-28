// src/features/sim_backend.cpp
//
// NovaMenuFramework — Milestone 4: Feature simulation backend implementation.

#include "nova/features/sim_backend.hpp"
#include <chrono>

namespace nova::features {

void SimFeatureBackend::setRegistry(FeatureRegistry* registry) {
    registry_ = registry;
}

std::vector<FeatureExecResult> SimFeatureBackend::executeFrame(float deltaTime) {
    std::vector<FeatureExecResult> results;
    if (!registry_) return results;

    for (auto& f : registry_->allFeatures()) {
        if (!f->isEnabled()) continue;
        results.push_back(executeFeature(f->id(), deltaTime));
    }
    return results;
}

FeatureExecResult SimFeatureBackend::executeFeature(const std::string& featureId, float deltaTime) {
    FeatureExecResult result;
    result.featureId = featureId;
    result.deltaTime = deltaTime;

    auto* feat = registry_->find(featureId);
    if (!feat) {
        result.success = false;
        result.errorMessage = "Feature not found: " + featureId;
        return result;
    }

    if (!feat->isEnabled()) {
        result.success = true;
        return result;
    }

    // Save original delta time for the frame.
    const float frameDelta = deltaTime;

    const auto startTime = std::chrono::high_resolution_clock::now();
    bool executed = feat->execute(deltaTime);
    const auto endTime = std::chrono::high_resolution_clock::now();
    (void)startTime;
    (void)endTime;

    result.executed = executed;
    result.deltaTime = frameDelta; // frame delta, not execution time
    result.success = true;

    lastResults_.clear();
    lastResults_.push_back(result);
    return result;
}

void SimFeatureBackend::reset() {
    lastResults_.clear();
}

std::size_t SimFeatureBackend::featureCount() const {
    return registry_ ? registry_->size() : 0;
}

std::size_t SimFeatureBackend::enabledCount() const {
    return registry_ ? registry_->enabledCount() : 0;
}

const FeatureExecResult* SimFeatureBackend::lastResult(const std::string& featureId) const {
    for (auto& r : lastResults_) {
        if (r.featureId == featureId) return &r;
    }
    return nullptr;
}

} // namespace nova::features
