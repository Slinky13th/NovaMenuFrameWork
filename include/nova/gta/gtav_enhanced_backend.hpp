// include/nova/gta/gtav_enhanced_backend.hpp
//
// NovaMenuFramework — GTA5 Enhanced (Story Mode) feature backend.
//
// GtaEnhancedFeatureBackend mirrors the SimFeatureBackend interface but uses
// PatternScanner to resolve native function addresses at runtime and
// NativeInvoker to dispatch calls into GTA5_Enhanced.exe.
//
// Supported natives:
//   SET_PLAYER_INVINCIBLE
//   SET_PLAYER_WANTED_LEVEL
//   SET_PED_INTO_VEHICLE
//   SET_ENTITY_COORDS_NO_OFFSET
//   SET_WEATHER_TYPE_NOW_PERSIST
//   SET_TIME_OF_DAY
//
// All features executed by this backend target GTA5_Enhanced.exe / Story Mode.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#ifdef _WIN32

#include "nova/features/feature_registry.hpp"
#include "nova/gta/native_invoker.hpp"
#include "nova/gta/script_queue.hpp"
#include "nova/gta/native_ring_buffer.hpp"
#include "nova/gta/pattern_scanner.hpp"

namespace nova::gta {
using nova::features::FeatureRegistry;

// Execution statistics for a single feature tick — same layout as SimFeatureBackend.
struct FeatureExecResult {
    std::string featureId;
    bool executed{false};
    bool success{true};
    float deltaTime{0.0f};
    std::string errorMessage;

    // Nanosecond execution time (filled by backend).
    std::int64_t executionTimeNs{0};

    // Cumulative stats (filled by backend).
    std::int64_t totalExecutions{0};
    std::int64_t totalErrors{0};
    double avgExecutionTimeUs{0.0}; // microseconds average
};

// Aggregated diagnostics for all features — same layout as SimFeatureBackend.
struct FeatureExecStats {
    std::int64_t totalFrameTimeNs{0};
    std::int64_t totalExecutions{0};
    std::int64_t totalErrors{0};
    double avgPerFeatureTimeUs{0.0};
    double errorRate{0.0}; // fraction 0.0 to 1.0

    // Per-feature detail.
    std::vector<FeatureExecResult> perFeature;
};

// Enum for feature execution log verbosity levels — mirrors SimFeatureBackend.
enum class ExecLogLevel {
    None,        // No logging
    ErrorsOnly,  // Log execution errors only
    All          // Log every feature execution
};

/**
 * GtaEnhancedFeatureBackend — executes Story Mode features via native calls.
 *
 * Lifecycle:
 *   setRegistry(&registry) — set the feature registry to drive
 *   registerNatives()      — pattern-scan and bind all native handlers
 *   executeFrame(deltaTime) — execute all enabled features once
 *
 * The backend owns PatternScanner and NativeInvoker; it does NOT own the
 * registry (the composition root sets it).
 */
class GtaEnhancedFeatureBackend {
public:
    GtaEnhancedFeatureBackend() = default;
    ~GtaEnhancedFeatureBackend() = default;

    // Set the feature registry to execute. Must be called before executeFrame().
    void setRegistry(FeatureRegistry* registry);

    // Pattern-scan for all 6 native addresses and register handlers.
    // Returns true if at least the scanner base is valid.
    bool registerNatives();

    // Execute all enabled features once. Returns execution results for all features.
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

    // --- Diagnostics --------------------------------------------------------

    // Get aggregated execution statistics for all features.
    FeatureExecStats getStats() const;

    // Get the last execution result for a specific feature.
    FeatureExecResult getLastResult(const std::string& featureId) const;

    // Set the execution log level.
    void setExecLogLevel(ExecLogLevel level) { exec_log_level_ = level; }

    // Get the current execution log level.
    ExecLogLevel execLogLevel() const { return exec_log_level_; }

    // --- Script queue drain -------------------------------------------------

    /**
     * Drain the native call ring buffer and execute all queued calls.
     * Called from the Present hook or script thread hook each frame.
     */
    void drainScriptQueue();

    // --- Native-specific helpers --------------------------------------------

    /**
     * Set player invincibility.
     * hash: SET_PLAYER_INVINCIBLE
     */
    void setPlayerInvincible(bool toggle);

    /**
     * Set player wanted level (0–5).
     * hash: SET_PLAYER_WANTED_LEVEL
     */
    void setPlayerWantedLevel(int level, bool persist = true);

    /**
     * Place a ped into a vehicle as driver/passenger.
     * hash: SET_PED_INTO_VEHICLE
     */
    void setPedIntoVehicle(uint64_t ped, uint64_t vehicle, int seat);

    /**
     * Set entity coordinates (with or without offset).
     * hash: SET_ENTITY_COORDS_NO_OFFSET
     */
    void setEntityCoordsNoOffset(uint64_t entity, float x, float y, float z,
                                 bool isTeleport = false, bool isAlign = false);

    /**
     * Set weather type (persist across transitions).
     * hash: SET_WEATHER_TYPE_NOW_PERSIST
     */
    void setWeatherTypeNowPersist(const char* weatherType);

    /**
     * Set in-game time of day.
     * hash: SET_TIME_OF_DAY
     */
    void setTimeOfDay(int hour, int minute);

    bool netStartSession(int flags = 0);
    bool netEndSession();

private:
    // --- Internal helpers ---------------------------------------------------

    FeatureRegistry* registry_{nullptr};

    // Pattern scanner for GTA5_Enhanced.exe — owns the module handle.
    PatternScanner scanner_;

    // Native invoker — resolves handlers by hash and dispatches calls.
    NativeInvoker invoker_;

    // Cache of last execution results (for quick lookup).
    std::vector<FeatureExecResult> lastResults_;

    ExecLogLevel exec_log_level_{ExecLogLevel::ErrorsOnly};

    // Script execution queue — populated by any thread, drained on Present.
    ScriptExecutionQueue* scriptQueue_{nullptr};

    // Lock-free ring buffer for native calls between threads.
    NativeRingBuffer<> nativeRingBuffer_;

    /**
     * Execute a single feature: look it up, call execute(), measure time,
     * and log at the configured level. Mirrors SimFeatureBackend logic.
     */
    FeatureExecResult executeSingleFeature(const std::string& featureId, float deltaTime);

    /**
     * Update aggregated per-feature stats (incremental average).
     */
    void updateStats(FeatureExecResult& result);
};

} // namespace nova::gta

#endif // _WIN32
