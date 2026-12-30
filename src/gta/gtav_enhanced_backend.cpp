#include <any>
// src/gta/gtav_enhanced_backend.cpp
//
// NovaMenuFramework — GTA5 Enhanced (Story Mode) feature backend implementation.
//
// Pattern-scans native function addresses in GTA5_Enhanced.exe and dispatches
// calls via NativeInvoker. Mirrors SimFeatureBackend execution logic.

#include "nova/gta/gtav_enhanced_backend.hpp"
#include "nova/features/feature.hpp"
#include "nova/features/feature_registry.hpp"

#ifdef _WIN32

#include <chrono>
#include <iostream>
#include <numeric>

namespace nova::gta {

// ---------------------------------------------------------------------------
// Native hash placeholders — replaced with actual Jenkins hashes once known.
// Each constant must match the key used in registerNatives() and the helper
// methods below, so the invoker can route calls correctly.
// ---------------------------------------------------------------------------

constexpr std::uint64_t kHashSetPlayerInvincible      = 0x7985f278; // SET_PLAYER_INVINCIBLE
constexpr std::uint64_t kHashSetPlayerWantedLevel      = 0xBD0D31E3; // SET_PLAYER_WANTED_LEVEL
constexpr std::uint64_t kHashSetPedIntoVehicle         = 0x9FD6BCAF; // SET_PED_INTO_VEHICLE
constexpr std::uint64_t kHashSetEntityCoordsNoOffset   = 0x7FAD2E63; // SET_ENTITY_COORDS_NO_OFFSET
constexpr std::uint64_t kHashSetWeatherTypeNowPersist  = 0x6F2E8DBB; // SET_WEATHER_TYPE_NOW_PERSIST
constexpr std::uint64_t kHashSetTimeOfDay              = 0x1A9C13D5; // SET_TIME_OF_DAY
constexpr std::uint64_t kHashNetStartSession           = 0xB629A298081F876F; // NET_START_SESSION
constexpr std::uint64_t kHashNetEndSession             = 0xA02E59562D71AB00; // NET_END_SESSION

// ---------------------------------------------------------------------------
// Pattern strings for native function signatures (IDA-style).
// Wildcards: ? = single byte, ?? = skip this byte in the signature.
// Will be updated with actual patterns when discovered.
// ---------------------------------------------------------------------------

constexpr const char* kPatternSetPlayerInvincible      = "48 89 5C 24 ?? 48 89 74 24 ?? 57 48 83 EC 20 F3 0F 11 50";
constexpr const char* kPatternSetPlayerWantedLevel      = "48 89 5C 24 ?? 48 89 6C 24 ?? 48 89 74 24 ?? 57 41 54 41 55 41 56 41 57 48 83 EC 20";
constexpr const char* kPatternSetPedIntoVehicle         = "48 89 5C 24 ?? 48 89 6C 24 ?? 48 89 74 24 ?? 57 41 54 41 55 41 56 41 57 48 83 EC 20 48 8B F2";
constexpr const char* kPatternSetEntityCoordsNoOffset   = "48 89 5C 24 ?? 48 89 6C 24 ?? 48 89 74 24 ?? 57 41 54 41 55 41 56 41 57 48 83 EC 20 F3 0F 10 49";
constexpr const char* kPatternSetWeatherTypeNowPersist  = "48 89 5C 24 ?? 57 48 83 EC 20 48 8B D9 48 85 D2";
constexpr const char* kPatternSetTimeOfDay              = "48 89 5C 24 ?? 57 48 83 EC 20 8B F2 8B FA";
constexpr const char* kPatternSetTimeOfDayFallback      = "40 53 48 83 EC 20 8B D9 8B FA 48 8D 0D";
constexpr const char* kPatternNetStartSession           = "48 89 5C 24 ?? 57 48 83 EC 20 8B F9 E8 ?? ?? ?? ?? 84 C0";
constexpr const char* kPatternNetEndSession             = "48 83 EC 28 E8 ?? ?? ?? ?? 84 C0 74 ?? E8";

namespace {

// Helper: resolve a single native address via pattern scan.
// Returns the resolved function pointer, or nullptr if not found.
using NativeFuncPtr = void*;

NativeFuncPtr ResolveNative(const PatternScanner& scanner, const char* name, const char* signature) {
    auto addresses = scanner.scanAll(signature);
    if (addresses.size() != 1) {
        std::cerr << "[GtaEnhancedBackend] " << name
                  << ": skipped (expected 1 unique match, got " << addresses.size() << ")" << std::endl;
        return nullptr;
    }

    // Use the first match. In practice, there should be exactly one.
    // The scanner bounds scans to the .text section, so false positives are rare.
    std::uint64_t addr = addresses[0];
    std::cout << "[GtaEnhancedBackend] " << name
              << ": resolved at 0x" << std::hex << addr << std::dec << std::endl;
    return reinterpret_cast<NativeFuncPtr>(addr);
}

// Helper: register a native if its address is valid.
bool RegisterIfValid(NativeInvoker& invoker, std::uint64_t hash, NativeFuncPtr ptr) {
    if (!ptr) return false;
    invoker.registerNative(hash, reinterpret_cast<NativeHandler>(ptr));
    return true;
}

} // namespace

// ---------------------------------------------------------------------------
// Public API — lifecycle
// ---------------------------------------------------------------------------

void GtaEnhancedFeatureBackend::setRegistry(FeatureRegistry* registry) {
    registry_ = registry;
}

bool GtaEnhancedFeatureBackend::registerNatives() {
    // The scanner resolves "GTA5_Enhanced.exe" in its constructor.
    // If the module handle is valid, base_ and size_ are non-null/non-zero.
    if (!static_cast<bool>(scanner_)) {
        std::cerr << "[GtaEnhancedBackend] GTA5_Enhanced.exe module not loaded"
                  << std::endl;
        return false;
    }

    bool anyRegistered = false;

    // Register each native: scan for signature, then bind to the invoker.
    anyRegistered |= RegisterIfValid(invoker_, kHashSetPlayerInvincible,
                                     ResolveNative(scanner_, "SET_PLAYER_INVINCIBLE",
                                                   kPatternSetPlayerInvincible));
    anyRegistered |= RegisterIfValid(invoker_, kHashSetPlayerWantedLevel,
                                     ResolveNative(scanner_, "SET_PLAYER_WANTED_LEVEL",
                                                   kPatternSetPlayerWantedLevel));
    anyRegistered |= RegisterIfValid(invoker_, kHashSetPedIntoVehicle,
                                     ResolveNative(scanner_, "SET_PED_INTO_VEHICLE",
                                                   kPatternSetPedIntoVehicle));
    anyRegistered |= RegisterIfValid(invoker_, kHashSetEntityCoordsNoOffset,
                                     ResolveNative(scanner_, "SET_ENTITY_COORDS_NO_OFFSET",
                                                   kPatternSetEntityCoordsNoOffset));
    anyRegistered |= RegisterIfValid(invoker_, kHashSetWeatherTypeNowPersist,
                                     ResolveNative(scanner_, "SET_WEATHER_TYPE_NOW_PERSIST",
                                                   kPatternSetWeatherTypeNowPersist));
    anyRegistered |= RegisterIfValid(invoker_, kHashSetTimeOfDay,
                                     ResolveNative(scanner_, "SET_TIME_OF_DAY",
                                                   kPatternSetTimeOfDay));
    anyRegistered |= RegisterIfValid(invoker_, kHashNetStartSession, ResolveNative(scanner_, "NET_START_SESSION", kPatternNetStartSession));
    anyRegistered |= RegisterIfValid(invoker_, kHashNetEndSession, ResolveNative(scanner_, "NET_END_SESSION", kPatternNetEndSession));

    if (!anyRegistered) {
        std::cerr << "[GtaEnhancedBackend] No natives registered (all pattern scans failed)"
                  << std::endl;
    } else {
        std::cout << "[GtaEnhancedBackend] Native registration complete" << std::endl;
    }

    return anyRegistered;
}

// ---------------------------------------------------------------------------
// Public API — execution
// ---------------------------------------------------------------------------

std::vector<FeatureExecResult> GtaEnhancedFeatureBackend::executeFrame(float deltaTime) {
    std::vector<FeatureExecResult> results;

    if (!registry_) {
        return results;
    }

    const auto frameStart = std::chrono::high_resolution_clock::now();

    for (const auto& f : registry_->allFeatures()) {
        if (!f->isEnabled()) continue;
        results.push_back(executeFeature(f->id(), deltaTime));
    }

    const auto frameEnd = std::chrono::high_resolution_clock::now();
    const std::int64_t frameTimeNs =
        std::chrono::duration_cast<std::chrono::nanoseconds>(frameEnd - frameStart).count();

    // Update aggregated stats.
    if (!results.empty()) {
        FeatureExecStats stats;
        for (auto& r : results) {
            if (r.executed) {
                stats.totalExecutions += r.totalExecutions;
                stats.totalErrors += r.totalErrors;
                stats.perFeature.push_back(r);
            }
        }

        // Compute frame-level aggregates.
        stats.totalFrameTimeNs = frameTimeNs;
        if (!stats.perFeature.empty()) {
            std::int64_t sumExecTime = 0;
            for (const auto& r : stats.perFeature) {
                sumExecTime += r.executionTimeNs;
            }
            stats.avgPerFeatureTimeUs = static_cast<double>(sumExecTime) /
                                        static_cast<double>(stats.perFeature.size()) / 1000.0;
        }
        if (stats.totalExecutions > 0) {
            stats.errorRate = static_cast<double>(stats.totalErrors) /
                              static_cast<double>(stats.totalExecutions);
        }

        // Update lastResults_ with fresh stats.
        lastResults_.clear();
        for (auto& r : results) {
            if (r.executed) {
                lastResults_.push_back(r);
            }
        }
    }

    return results;
}

FeatureExecResult GtaEnhancedFeatureBackend::executeFeature(
    const std::string& featureId, float deltaTime) {
    return executeSingleFeature(featureId, deltaTime);
}

void GtaEnhancedFeatureBackend::reset() {
    lastResults_.clear();
}

std::size_t GtaEnhancedFeatureBackend::featureCount() const {
    if (!registry_) return 0;
    return registry_->allFeatures().size();
}

std::size_t GtaEnhancedFeatureBackend::enabledCount() const {
    if (!registry_) return 0;
    std::size_t count = 0;
    for (const auto& f : registry_->allFeatures()) {
        if (f->isEnabled()) ++count;
    }
    return count;
}

const FeatureExecResult* GtaEnhancedFeatureBackend::lastResult(
    const std::string& featureId) const {
    for (const auto& r : lastResults_) {
        if (r.featureId == featureId) {
            return &r;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Diagnostics
// ---------------------------------------------------------------------------

FeatureExecStats GtaEnhancedFeatureBackend::getStats() const {
    FeatureExecStats stats{};
    for (const auto& r : lastResults_) {
        stats.totalExecutions += r.totalExecutions;
        stats.totalErrors += r.totalErrors;
        stats.perFeature.push_back(r);
    }

    if (!stats.perFeature.empty()) {
        std::int64_t sumExecTime = 0;
        for (const auto& r : stats.perFeature) {
            sumExecTime += r.executionTimeNs;
        }
        stats.avgPerFeatureTimeUs = static_cast<double>(sumExecTime) /
                                    static_cast<double>(stats.perFeature.size()) / 1000.0;
    }

    if (stats.totalExecutions > 0) {
        stats.errorRate = static_cast<double>(stats.totalErrors) /
                          static_cast<double>(stats.totalExecutions);
    }

    return stats;
}

FeatureExecResult GtaEnhancedFeatureBackend::getLastResult(
    const std::string& featureId) const {
    for (const auto& r : lastResults_) {
        if (r.featureId == featureId) {
            return r;
        }
    }
    FeatureExecResult empty{};
    empty.featureId = featureId;
    return empty;
}

// ---------------------------------------------------------------------------
// Native-specific helpers
// ---------------------------------------------------------------------------

void GtaEnhancedFeatureBackend::drainScriptQueue() {
    // Drain script execution queue tasks.
    if (scriptQueue_) { scriptQueue_->drain(); }

    // Drain native ring buffer slots.
    NativeCallSlot slot{};
    while (nativeRingBuffer_.dequeue(&slot)) {
        try {
            invoker_.executeSlot(slot);
        } catch (const std::exception&) {
            // Log but continue draining.
        }
    }
}

void GtaEnhancedFeatureBackend::setPlayerInvincible(bool toggle) {
    invoker_.invoke<void>(kHashSetPlayerInvincible, toggle);
}

void GtaEnhancedFeatureBackend::setPlayerWantedLevel(int level, bool persist) {
    invoker_.invoke<void>(kHashSetPlayerWantedLevel, level, persist, 0, 0);
}

void GtaEnhancedFeatureBackend::setPedIntoVehicle(uint64_t ped, uint64_t vehicle, int seat) {
    invoker_.invoke<void>(kHashSetPedIntoVehicle, ped, vehicle, seat);
}

void GtaEnhancedFeatureBackend::setEntityCoordsNoOffset(
    uint64_t entity, float x, float y, float z, bool isTeleport, bool isAlign) {
    invoker_.invoke<void>(kHashSetEntityCoordsNoOffset, entity, x, y, z, isTeleport, isAlign);
}

void GtaEnhancedFeatureBackend::setWeatherTypeNowPersist(const char* weatherType) {
    invoker_.invoke<void>(kHashSetWeatherTypeNowPersist, weatherType);
}

void GtaEnhancedFeatureBackend::setTimeOfDay(int hour, int minute) {
    invoker_.invoke<void>(kHashSetTimeOfDay, hour, minute);
}

bool GtaEnhancedFeatureBackend::netStartSession(int flags) {
    if (!invoker_.hasNative(kHashNetStartSession)) return false;
    invoker_.invoke<void>(kHashNetStartSession, flags);
    return true;
}

bool GtaEnhancedFeatureBackend::netEndSession() {
    if (!invoker_.hasNative(kHashNetEndSession)) return false;
    invoker_.invoke<void>(kHashNetEndSession);
    return true;
}

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------

FeatureExecResult GtaEnhancedFeatureBackend::executeSingleFeature(
    const std::string& featureId, float deltaTime) {
    FeatureExecResult result{};
    result.featureId = featureId;
    result.deltaTime = deltaTime;

    if (!registry_) {
        result.success = false;
        result.errorMessage = "No registry set";
        return result;
    }

    const auto tickStart = std::chrono::high_resolution_clock::now();

    // Look up the feature.
    nova::features::Feature* feature = nullptr;
    for (const auto& f : registry_->allFeatures()) {
        if (f->id() == featureId) {
            feature = f.get();
            break;
        }
    }

    if (!feature) {
        result.success = false;
        result.errorMessage = "Feature not found: " + featureId;
        goto done;
    }

    if (!feature->isEnabled()) {
        // Feature is disabled — skip execution.
        return result;
    }

    // Execute the feature.
    try {
        feature->execute(deltaTime);
        result.executed = true;
        result.success = true;
    } catch (const std::exception& e) {
        result.executed = true;
        result.success = false;
        result.errorMessage = std::string("Exception: ") + e.what();
    } catch (...) {
        result.executed = true;
        result.success = false;
        result.errorMessage = "Unknown exception in feature: " + featureId;
    }

done:
    const auto tickEnd = std::chrono::high_resolution_clock::now();
    result.executionTimeNs =
        std::chrono::duration_cast<std::chrono::nanoseconds>(tickEnd - tickStart).count();

    // Update cumulative stats.
    result.totalExecutions = 1; // Incremented per call in updateStats.
    result.totalErrors = result.success ? 0 : 1;
    updateStats(result);

    // Log at configured level.
    if (exec_log_level_ == ExecLogLevel::All ||
        (exec_log_level_ == ExecLogLevel::ErrorsOnly && !result.success)) {
        std::cerr << "[GtaEnhancedBackend] " << featureId
                  << ": executed=" << result.executed
                  << " success=" << result.success;
        if (!result.errorMessage.empty()) {
            std::cerr << " error=\"" << result.errorMessage << "\"";
        }
        std::cerr << " time=" << result.executionTimeNs << "ns" << std::endl;
    }

    // Cache this result for lookup.
    lastResults_.push_back(result);

    return result;
}

void GtaEnhancedFeatureBackend::updateStats(FeatureExecResult& result) {
    if (result.executed) {
        ++result.totalExecutions;
        if (!result.success) {
            ++result.totalErrors;
        }

        // Incremental average execution time in microseconds.
        const double currentUs = static_cast<double>(result.executionTimeNs) / 1000.0;
        result.avgExecutionTimeUs =
            (result.avgExecutionTimeUs * static_cast<double>(result.totalExecutions - 1) +
             currentUs) /
            static_cast<double>(result.totalExecutions);
    }
}

} // namespace nova::gta

#endif // _WIN32
