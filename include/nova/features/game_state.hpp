// include/nova/features/game_state.hpp
//
// NovaMenuFramework — Phase 2: Game state snapshot system.
//
// GameState struct holds player/vehicle/world data read from the game.
// GameStateReader and GameStateWriter are abstract interfaces for thread-safe
// access to snapshots using std::shared_mutex (readers concurrent, writers exclusive).

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nova::features {

// --- Vehicle info -----------------------------------------------------------

struct VehicleInfo {
    bool inVehicle{false};
    std::string model;
    float health{0.0f};
    float speed{0.0f};
    uint32_t hash{0};
    bool isSittingInside{true};
    bool isDirtBike{false};
    bool hasRoof{true};
    bool hasEngine{true};
    bool hasDoors{true};
    bool hasWheels{true};
    float rotationX{0.0f};
    float rotationY{0.0f};
    float rotationZ{0.0f};
    float velocityX{0.0f};
    float velocityY{0.0f};
    float velocityZ{0.0f};
};

// --- Weapon info ------------------------------------------------------------

struct WeaponInfo {
    std::string name;
    uint32_t hash{0};
    int ammo{0};
    int maxAmmo{0};
    bool equipped{false};
};

// --- Weather types ----------------------------------------------------------

enum class WeatherType : uint8_t {
    Clear,
    Clouds,
    Overcast,
    Rain,
    Thunder,
    Foggy,
    BlowingDust,
    Haze,
    Smog,
    Snow,
    Blizzard,
    ExtraSunset,
    XmasSnow,
    Custom,
};

// --- Vector3 type alias for convenience ------------------------------------

using Vector3f = struct { float x, y, z; };

// --- Main game state --------------------------------------------------------

struct GameState {
    using GameStateVector3f = Vector3f;
    // Player position and velocity.
    float playerPositionX{0.0f};
    float playerPositionY{0.0f};
    float playerPositionZ{0.0f};
    float playerVelocityX{0.0f};
    float playerVelocityY{0.0f};
    float playerVelocityZ{0.0f};

    // Player health and armor.
    float playerHealth{200.0f};
    float playerArmor{0.0f};

    // Player money/bank.
    float playerMoney{0.0f};
    float playerBank{0.0f};

    // Player ped state (dead, swimming, etc).
    bool isPlayerDead{false};
    bool isPlayerSwimming{false};
    bool isPlayerInVehicle{false};

    // Vehicle info (when in a vehicle).
    VehicleInfo vehicle;

    // Weapons.
    std::vector<WeaponInfo> weapons;

    // Game time (hours/minutes as floats, 0-24 range).
    float gameTimeHours{12.0f};
    float gameTimeMinutes{0.0f};

    // Weather.
    WeatherType weather{WeatherType::Clear};

    // Frame timing.
    float deltaTime{0.016667f}; // ~60 FPS default
    int frameCount{0};

    // Snapshot timestamp (monotonic clock).
    std::int64_t snapshotTimestampNs{0};
};

// --- Abstract reader interface ----------------------------------------------

class GameStateReader {
public:
    virtual ~GameStateReader() = default;

    // Get a shared_ptr to the latest immutable snapshot.
    // Multiple readers can hold snapshots concurrently.
    virtual std::shared_ptr<const GameState> getSnapshot() const = 0;

    // Get the last known player position (convenience).
    virtual GameState::GameStateVector3f getPlayerPosition() const = 0;

    // Get the last known player velocity (convenience).
    virtual GameState::GameStateVector3f getPlayerVelocity() const = 0;

    // Get current game time as hours.
    virtual float getGameTimeHours() const = 0;

    // Check if player is in a vehicle.
    virtual bool isPlayerInVehicle() const = 0;

    // Get weather type.
    virtual WeatherType getWeather() const = 0;
};

// --- Abstract writer interface ----------------------------------------------

class GameStateWriter {
public:
    virtual ~GameStateWriter() = default;

    // Write a new snapshot (takes exclusive lock).
    virtual void writeSnapshot(const GameState& state) = 0;

    // Write only specific fields (convenience overloads).
    virtual void writePlayerPosition(float x, float y, float z) = 0;
    virtual void writePlayerVelocity(float vx, float vy, float vz) = 0;
    virtual void writePlayerHealth(float health) = 0;
    virtual void writePlayerArmor(float armor) = 0;
    virtual void writePlayerMoney(float money, float bank = 0.0f) = 0;
    virtual void writeVehicleInfo(const VehicleInfo& info) = 0;
    virtual void writeWeapons(const std::vector<WeaponInfo>& weapons) = 0;
    virtual void writeGameTime(float hours, float minutes = 0.0f) = 0;
    virtual void writeWeather(WeatherType weather) = 0;

    // Write delta time (frame timing).
    virtual void writeDeltaTime(float deltaTime) = 0;

    // Check if a snapshot exists.
    virtual bool hasSnapshot() const = 0;

    // Reset the current snapshot to default values.
    virtual void resetSnapshot() = 0;
};

} // namespace nova::features
