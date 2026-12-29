// src/features/game_state.cpp
//
// NovaMenuFramework — Phase 2: Thread-safe game state snapshot implementation.
//
// GameStateSnapshot implements both GameStateReader and GameStateWriter using
// std::shared_mutex for reader-writer synchronization. Snapshots are held via
// std::shared_ptr so readers can hold them concurrently without blocking.

#include "nova/features/game_state.hpp"
#include <chrono>
#include <memory>
#include <mutex>
#include <shared_mutex>

namespace nova::features {

// --- Implementation class ---------------------------------------------------

class GameStateSnapshot : public GameStateReader, public GameStateWriter {
public:
    GameStateSnapshot() = default;
    ~GameStateSnapshot() override = default;

    // Copy/move constructors needed for shared_ptr management.
    GameStateSnapshot(const GameStateSnapshot&) = delete;
    GameStateSnapshot& operator=(const GameStateSnapshot&) = delete;

    // --- Reader interface ---------------------------------------------------

    std::shared_ptr<const GameState> getSnapshot() const override {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return snapshot_;
    }

    GameState::GameStateVector3f getPlayerPosition() const override {
        auto snap = getSnapshot();
        if (!snap) return {0.0f, 0.0f, 0.0f};
        return {snap->playerPositionX, snap->playerPositionY, snap->playerPositionZ};
    }

    GameState::GameStateVector3f getPlayerVelocity() const override {
        auto snap = getSnapshot();
        if (!snap) return {0.0f, 0.0f, 0.0f};
        return {snap->playerVelocityX, snap->playerVelocityY, snap->playerVelocityZ};
    }

    float getGameTimeHours() const override {
        auto snap = getSnapshot();
        if (!snap) return 12.0f;
        return snap->gameTimeHours;
    }

    bool isPlayerInVehicle() const override {
        auto snap = getSnapshot();
        if (!snap) return false;
        return snap->isPlayerInVehicle;
    }

    WeatherType getWeather() const override {
        auto snap = getSnapshot();
        if (!snap) return WeatherType::Clear;
        return snap->weather;
    }

    // --- Writer interface ---------------------------------------------------

    void writeSnapshot(const GameState& state) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        GameState mutableState = state;
        mutableState.snapshotTimestampNs = getTimestampNs();
        snapshot_ = std::make_shared<GameState>(mutableState);
    }

    void writePlayerPosition(float x, float y, float z) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (!snapshot_) {
            snapshot_ = std::make_shared<GameState>();
        }
        GameState& s = *snapshot_;
        s.playerPositionX = x;
        s.playerPositionY = y;
        s.playerPositionZ = z;
        s.snapshotTimestampNs = getTimestampNs();
    }

    void writePlayerVelocity(float vx, float vy, float vz) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (!snapshot_) {
            snapshot_ = std::make_shared<GameState>();
        }
        GameState& s = *snapshot_;
        s.playerVelocityX = vx;
        s.playerVelocityY = vy;
        s.playerVelocityZ = vz;
        s.snapshotTimestampNs = getTimestampNs();
    }

    void writePlayerHealth(float health) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (!snapshot_) {
            snapshot_ = std::make_shared<GameState>();
        }
        GameState& s = *snapshot_;
        s.playerHealth = health;
        s.snapshotTimestampNs = getTimestampNs();
    }

    void writePlayerArmor(float armor) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (!snapshot_) {
            snapshot_ = std::make_shared<GameState>();
        }
        GameState& s = *snapshot_;
        s.playerArmor = armor;
        s.snapshotTimestampNs = getTimestampNs();
    }

    void writePlayerMoney(float money, float bank) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (!snapshot_) {
            snapshot_ = std::make_shared<GameState>();
        }
        GameState& s = *snapshot_;
        s.playerMoney = money;
        s.playerBank = bank;
        s.snapshotTimestampNs = getTimestampNs();
    }

    void writeVehicleInfo(const VehicleInfo& info) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (!snapshot_) {
            snapshot_ = std::make_shared<GameState>();
        }
        GameState& s = *snapshot_;
        s.vehicle = info;
        s.isPlayerInVehicle = info.inVehicle;
        s.snapshotTimestampNs = getTimestampNs();
    }

    void writeWeapons(const std::vector<WeaponInfo>& weapons) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (!snapshot_) {
            snapshot_ = std::make_shared<GameState>();
        }
        GameState& s = *snapshot_;
        s.weapons = weapons;
        s.snapshotTimestampNs = getTimestampNs();
    }

    void writeGameTime(float hours, float minutes) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (!snapshot_) {
            snapshot_ = std::make_shared<GameState>();
        }
        GameState& s = *snapshot_;
        s.gameTimeHours = hours;
        s.gameTimeMinutes = minutes;
        s.snapshotTimestampNs = getTimestampNs();
    }

    void writeWeather(WeatherType weather) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (!snapshot_) {
            snapshot_ = std::make_shared<GameState>();
        }
        GameState& s = *snapshot_;
        s.weather = weather;
        s.snapshotTimestampNs = getTimestampNs();
    }

    void writeDeltaTime(float deltaTime) override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        if (!snapshot_) {
            snapshot_ = std::make_shared<GameState>();
        }
        GameState& s = *snapshot_;
        s.deltaTime = deltaTime;
        ++s.frameCount;
        s.snapshotTimestampNs = getTimestampNs();
    }

    bool hasSnapshot() const override {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return snapshot_ != nullptr;
    }

    void resetSnapshot() override {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        GameState defaultState;
        defaultState.snapshotTimestampNs = getTimestampNs();
        snapshot_ = std::make_shared<GameState>(defaultState);
    }

private:
    static std::int64_t getTimestampNs() {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::high_resolution_clock::now().time_since_epoch()
        ).count();
    }

    mutable std::shared_mutex mutex_;
    std::shared_ptr<GameState> snapshot_;
};

// --- Singleton access -------------------------------------------------------

class GameStateManager {
public:
    static GameStateSnapshot& instance() {
        static GameStateSnapshot s_instance;
        return s_instance;
    }

private:
    GameStateManager() = default;
};

} // namespace nova::features
