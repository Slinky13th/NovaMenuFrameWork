// src/features/sim_backend.cpp
//
// NovaMenuFramework — Milestone 4: Feature simulation backend implementation.
// Milestone 5: Added diagnostics (execution time, error tracking, stats).

#include "nova/features/sim_backend.hpp"
#include <chrono>
#include <iostream>
#include <numeric>

namespace nova::features {

void SimFeatureBackend::setRegistry(FeatureRegistry* registry) {
    registry_ = registry;
}

std::vector<FeatureExecResult> SimFeatureBackend::executeFrame(float deltaTime) {
    std::vector<FeatureExecResult> results;
    if (!registry_) return results;

    const auto frameStart = std::chrono::high_resolution_clock::now();

    for (auto& f : registry_->allFeatures()) {
        if (!f->isEnabled()) continue;
        results.push_back(executeFeature(f->id(), deltaTime));
    }

    const auto frameEnd = std::chrono::high_resolution_clock::now();

    // Update aggregated stats if we have results.
    if (!results.empty()) {
        for (auto& r : results) {
            if (r.executed) {
                // avgExecutionTimeUs updates incrementally.
                // N = current total + 1.
                // avg_new = avg_old + (sample - avg_old) / (N + 1)
                const double sampleUs = static_cast<double>(r.executionTimeNs) / 1000.0;
                ++r.totalExecutions;
                if (!r.success) ++r.totalErrors;
                r.avgExecutionTimeUs = r.avgExecutionTimeUs +
                    (sampleUs - r.avgExecutionTimeUs) /
                    static_cast<double>(r.totalExecutions);
            }
        }
    }

    return results;
}

FeatureExecResult SimFeatureBackend::executeFeature(
    const std::string& featureId, float deltaTime) {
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

    const auto startTime = std::chrono::high_resolution_clock::now();
    bool executed = feat->execute(deltaTime);
    const auto endTime = std::chrono::high_resolution_clock::now();

    // Capture execution time in nanoseconds.
    result.executionTimeNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
        endTime - startTime).count();
    result.executed = executed;
    result.success = true;

    // Log at configured level.
    if (exec_log_level_ == ExecLogLevel::All) {
        std::cout << "[M5-DIAG] " << featureId
                  << " executed=" << (executed ? "true" : "false")
                  << " time_ns=" << result.executionTimeNs << "\n";
    } else if (exec_log_level_ == ExecLogLevel::ErrorsOnly && !executed) {
        std::cout << "[M5-DIAG] " << featureId
                  << " returned false (potential error)\n";
    }

    // Update per-result counters incrementally.
    if (executed) {
        ++result.totalExecutions;
    }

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

const FeatureExecResult* SimFeatureBackend::lastResult(
    const std::string& featureId) const {
    for (auto& r : lastResults_) {
        if (r.featureId == featureId) return &r;
    }
    return nullptr;
}

// --- Diagnostics ---------------------------------------------------------------

FeatureExecStats SimFeatureBackend::getStats() const {
    FeatureExecStats stats;
    stats.totalExecutions = 0;
    stats.totalErrors = 0;

    if (!registry_) return stats;

    // Collect per-feature data from last frame results.
    stats.perFeature.clear();
    stats.perFeature.insert(
        stats.perFeature.end(), lastResults_.begin(), lastResults_.end());

    for (const auto& r : lastResults_) {
        if (r.executed) {
            stats.totalExecutions += r.totalExecutions;
            stats.totalErrors += r.totalErrors;
            stats.totalFrameTimeNs += r.executionTimeNs;
        }
    }

    // Also count non-executed features for total feature count.
    if (!lastResults_.empty()) {
        stats.avgPerFeatureTimeUs =
            static_cast<double>(stats.totalFrameTimeNs) /
            1000.0 /
            static_cast<double>(lastResults_.size());

        stats.errorRate = stats.totalExecutions > 0
            ? static_cast<double>(stats.totalErrors) /
                  static_cast<double>(stats.totalExecutions)
            : 0.0;
    }

    return stats;
}

FeatureExecResult SimFeatureBackend::getLastResult(
    const std::string& featureId) const {
    for (const auto& r : lastResults_) {
        if (r.featureId == featureId) return r;
    }
    FeatureExecResult empty;
    empty.featureId = featureId;
    empty.success = false;
    empty.errorMessage = "No results found";
    return empty;
}

} // namespace nova::features
