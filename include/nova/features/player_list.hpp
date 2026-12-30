// include/nova/features/player_list.hpp
//
// NovaMenuFramework — Phase 7-3: Network/Player List.
//
// Manages simulated online players with session detection, filtering,
// and refresh cycle support for the NovaMenuFramework menu system.

#pragma once

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "nova/features/online_state.hpp"

namespace nova::features {

class PlayerList {
public:
    using PlayerFilter = std::function<bool(const OnlinePlayer&)>;

    // Get the singleton instance.
    static PlayerList& instance() {
        static PlayerList s_instance;
        return s_instance;
    }

    // Refresh player list from OnlineState (simulated network poll).
    void refresh() {
        auto& state = OnlineState::instance();
        all_players_ = state.partners();

        // Add current player if not already present.
        bool found = false;
        for (const auto& p : all_players_) {
            if (p.name == state.playerName()) {
                found = true;
                break;
            }
        }
        if (!found) {
            OnlinePlayer self{};
            self.name = state.playerName();
            self.rank = state.rank();
            self.level = state.level();
            self.money = state.money();
            self.bank = state.bank();
            all_players_.push_back(self);
        }

        // Populate connected players from session.
        int playerCount = state.session().currentPlayers;
        while (static_cast<int>(connected_players_.size()) < playerCount) {
            OnlinePlayer p{};
            p.name = "Player_" + std::to_string(static_cast<int>(connected_players_.size() + 1));
            p.rank = static_cast<int>(connected_players_.size() + 1);
            p.level = 10 + static_cast<int>(connected_players_.size());
            p.positionX = 100.0f + static_cast<float>(connected_players_.size()) * 50.0f;
            p.positionY = 200.0f - static_cast<float>(connected_players_.size()) * 30.0f;
            p.positionZ = 10.0f;
            connected_players_.push_back(p);
        }

        // Trim if session shrank.
        if (static_cast<int>(connected_players_.size()) > playerCount) {
            connected_players_.resize(playerCount);
        }

        last_refresh_time_ = 0.0f;
    }

    // Get all known players (local + connected).
    const std::vector<OnlinePlayer>& getAllPlayers() const { return all_players_; }

    // Get currently connected session players.
    const std::vector<OnlinePlayer>& getConnectedPlayers() const { return connected_players_; }

    // Get players matching a filter.
    std::vector<OnlinePlayer> getFilteredPlayers(PlayerFilter filter) const {
        std::vector<OnlinePlayer> result;
        for (const auto& p : all_players_) {
            if (filter(p)) {
                result.push_back(p);
            }
        }
        return result;
    }

    // Get player by name, returns nullptr if not found.
    const OnlinePlayer* findPlayer(const std::string& name) const {
        for (const auto& p : all_players_) {
            if (p.name == name) {
                return &p;
            }
        }
        return nullptr;
    }

    // Get player count.
    size_t getPlayerCount() const { return all_players_.size(); }

    // Session type detection covering all 7 types.
    static OnlineSession::Type detectSessionType(const std::string& sessionName, int maxPlayers) {
        if (sessionName.empty()) {
            return OnlineSession::Type::FreeMode;
        }

        // Heuristic detection based on session name patterns and player count.
        if (maxPlayers <= 6) {
            return OnlineSession::Type::Deathmatch;
        }
        if (maxPlayers <= 10 && sessionName.find("Heist") != std::string::npos) {
            return OnlineSession::Type::Heist;
        }
        if (sessionName.find("Race") != std::string::npos || sessionName.find("Speed") != std::string::npos) {
            return OnlineSession::Type::Race;
        }
        if (sessionName.find("Mission") != std::string::npos || sessionName.find("Story") != std::string::npos) {
            return OnlineSession::Type::Mission;
        }
        if (sessionName.find("Adversary") != std::string::npos || sessionName.find("Versus") != std::string::npos) {
            return OnlineSession::Type::Adversary;
        }
        if (maxPlayers > 20) {
            return OnlineSession::Type::Custom;
        }

        // Default to FreeMode for open sessions.
        return OnlineSession::Type::FreeMode;
    }

    // Detect current session type from OnlineState.
    static OnlineSession::Type detectCurrentSession() {
        auto& state = OnlineState::instance();
        return detectSessionType(state.session().sessionName, state.session().maxPlayers);
    }

    // Update detected session type in OnlineState.
    void updateSessionDetection() {
        auto& state = OnlineState::instance();
        OnlineSession::Type detected = detectCurrentSession();
        if (state.session().sessionType != detected) {
            state.setSessionType(detected);
            if (onSessionChanged_) onSessionChanged_(detected);
        }
    }

    // Set callback for session type changes.
    void onSessionChanged(std::function<void(OnlineSession::Type)> cb) {
        onSessionChanged_ = std::move(cb);
    }

    // Get time since last refresh.
    float timeSinceLastRefresh() const { return last_refresh_time_; }

    // Set a custom refresh interval (seconds). Default: 10.0f.
    void setRefreshInterval(float interval) { refresh_interval_ = interval; }
    float getRefreshInterval() const { return refresh_interval_; }

    // Simulate adding a player (for testing/UI).
    void addSimulatedPlayer(const std::string& name, int rank, int level) {
        OnlinePlayer p{};
        p.name = name;
        p.rank = rank;
        p.level = level;
        p.positionX = 100.0f + static_cast<float>(all_players_.size()) * 25.0f;
        p.positionY = 200.0f - static_cast<float>(all_players_.size()) * 15.0f;
        p.positionZ = 10.0f;
        all_players_.push_back(p);

        // Also add to connected if session supports it.
        auto& state = OnlineState::instance();
        if (state.session().currentPlayers > static_cast<int>(connected_players_.size())) {
            connected_players_.push_back(p);
        }
    }

    // Simulate removing a player.
    void removeSimulatedPlayer(const std::string& name) {
        all_players_.erase(
            std::remove_if(all_players_.begin(), all_players_.end(),
                [&name](const OnlinePlayer& p) { return p.name == name; }),
            all_players_.end());
        connected_players_.erase(
            std::remove_if(connected_players_.begin(), connected_players_.end(),
                [&name](const OnlinePlayer& p) { return p.name == name; }),
            connected_players_.end());
    }

    // Clear all players.
    void clear() {
        all_players_.clear();
        connected_players_.clear();
        last_refresh_time_ = 0.0f;
    }

private:
    PlayerList() : refresh_interval_(10.0f), last_refresh_time_(0.0f) {}

    std::vector<OnlinePlayer> all_players_;
    std::vector<OnlinePlayer> connected_players_;
    float refresh_interval_;
    float last_refresh_time_;
    std::function<void(OnlineSession::Type)> onSessionChanged_;
};

} // namespace nova::features
