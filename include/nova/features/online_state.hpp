// include/nova/features/online_state.hpp
//
// NovaMenuFramework — Phase 1: Online mode state tracking.
//
// Tracks simulated online session data used by online-aware features.
// All values are purely simulated (no real GTA V network integration).

#pragma once

#include <algorithm>
#include <string>
#include <vector>

namespace nova::features {

// Simulated online player info.
struct OnlinePlayer {
    std::string name;
    int rank{0};
    int level{1};
    float money{0.0f};
    float bank{0.0f};
    float positionX{0.0f};
    float positionY{0.0f};
    float positionZ{0.0f};
};

// Simulated online session state.
struct OnlineSession {
    enum class Type {
        FreeMode,
        Mission,
        Heist,
        Race,
        Deathmatch,
        Adversary,
        Custom,
        None
    };

    Type sessionType{Type::None};
    std::string sessionName;
    int maxPlayers{30};
    int currentPlayers{1};
    bool isPublic{true};
    bool isInviteOnly{false};
    bool isSessionHost{false};
};

// Global online state singleton (simulated).
class OnlineState {
public:
    static OnlineState& instance() {
        static OnlineState s_instance;
        return s_instance;
    }

    // Player data accessors.
    const std::string& playerName() const { return player_name_; }
    void setPlayerName(const std::string& name) { player_name_ = name; }

    int rank() const { return player_rank_; }
    void setRank(int r) { player_rank_ = (r < 0 ? 0 : r); }

    int level() const { return player_level_; }
    void setLevel(int l) { player_level_ = (l < 1 ? 1 : l); }

    float money() const { return player_money_; }
    void setMoney(float m) { player_money_ = (m < 0.0f ? 0.0f : m); }

    float bank() const { return player_bank_; }
    void setBank(float b) { player_bank_ = (b < 0.0f ? 0.0f : b); }

    // Session accessors.
    OnlineSession& session() { return session_; }
    const OnlineSession& session() const { return session_; }

    void setSessionType(OnlineSession::Type t) { session_.sessionType = t; }
    void setSessionName(const std::string& n) { session_.sessionName = n; }
    void setMaxPlayers(int m) { session_.maxPlayers = (m < 2 ? 2 : (m > 30 ? 30 : m)); }
    void setCurrentPlayers(int c) { session_.currentPlayers = (c < 1 ? 1 : (c > session_.maxPlayers ? session_.maxPlayers : c)); }
    void setPublic(bool p) { session_.isPublic = p; session_.isInviteOnly = !p; }
    void setIsHost(bool h) { session_.isSessionHost = h; }

    // Partner / friend list.
    const std::vector<OnlinePlayer>& partners() const { return partners_; }
    void addPartner(const OnlinePlayer& p) { partners_.push_back(p); }
    void removePartner(const std::string& name) {
        partners_.erase(
            std::remove_if(partners_.begin(), partners_.end(),
                [&name](const OnlinePlayer& p) { return p.name == name; }),
            partners_.end());
    }

    // Simulated online presence flag.
    bool isOnline() const { return session_.sessionType != OnlineSession::Type::None; }

    void reset() {
        player_money_ = 0.0f;
        player_bank_ = 0.0f;
        player_rank_ = 1;
        player_level_ = 1;
        partners_.clear();
        session_ = {};
    }

private:
    OnlineState() = default;

    std::string player_name_{"Player"};
    int player_rank_{1};
    int player_level_{1};
    float player_money_{0.0f};
    float player_bank_{0.0f};

    OnlineSession session_;
    std::vector<OnlinePlayer> partners_;
};

} // namespace nova::features
