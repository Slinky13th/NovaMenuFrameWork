// include/nova/features/online_features.hpp
//
// NovaMenuFramework — Phase 1: Online category features.
//
// Simulated online features for player interaction:
//   - JoinPlayer: Simulates joining a specific player's session.
//   - InvitePlayer: Simulates inviting a player to the current session.
//   - TeleportToPlayer: Simulates teleporting to a target player's position.
//   - PlayerStats: Displays simulated online player statistics.
//   - SessionInfo: Displays simulated online session information.

#pragma once
#include <cstdint>
#include <cstring>

#include "nova/features/feature.hpp"
#include "nova/features/online_state.hpp"
#include "nova/features/player_list.hpp"

namespace nova::features {

// --- JoinPlayerFeature ------------------------------------------------------
// Simulates joining another player's session by their name.
// Registers a "Target Player" choice option (populated from PlayerList) and
// a "Join Type" choice with Spectate / Follow / Teleport To options.
// On execute, periodically refreshes the player list and simulates a join
// progress bar (~0.5s).  Returns true once the simulated join completes.
class JoinPlayerFeature : public Feature {
public:
    JoinPlayerFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "join_player"; }
    std::string name() const override { return "Join Player"; }
    std::string description() const override {
        return "Simulates joining another player's session by their name.";
    }
    FeatureCategory category() const override { return FeatureCategory::Online; }
    OnlineCompatibility onlineCompatibility() const override {
        return OnlineCompatibility::OnlineSafe;
    }

    void registerOptions() override {
        options_.emplace_back("target_player", "Target Player", OptionKind::Choice);
        auto* targetOpt = &options_.back();
        targetOpt->setOnChange([this]() { onTargetPlayerChanged(); });

        // Populate player choices from PlayerList.
        std::vector<std::string> playerNames{"None"};
        auto& pl = PlayerList::instance();
        pl.refresh();
        for (const auto& p : pl.getConnectedPlayers()) {
            playerNames.push_back(p.name);
        }
        targetOpt->setOptions(playerNames);

        options_.emplace_back("join_type", "Join Type", OptionKind::Choice);
        auto* joinOpt = &options_.back();
        joinOpt->setOptions({"Spectate", "Follow", "Teleport To"});
        joinOpt->setOnChange([this]() { onJoinTypeChanged(); });
    }

    bool execute(float deltaTime) override {
        (void)deltaTime;
        if (!isEnabled()) return false;

        // Periodically refresh player list.
        auto& pl = PlayerList::instance();
        simulated_refresh_timer_ += deltaTime;
        if (simulated_refresh_timer_ >= pl.getRefreshInterval()) {
            pl.refresh();
            pl.updateSessionDetection();
            simulated_refresh_timer_ = 0.0f;

            // Re-populate player choices after refresh.
            auto* targetOpt = option("target_player");
            if (targetOpt) {
                std::vector<std::string> playerNames{"None"};
                for (const auto& p : pl.getConnectedPlayers()) {
                    playerNames.push_back(p.name);
                }
                targetOpt->setOptions(playerNames);
            }
        }

        auto* targetOpt = option("target_player");
        if (!targetOpt || targetOpt->choiceCurrent().empty() || targetOpt->choiceCurrent() == "None") return false;

        if (OnlineState::instance().dispatchNative(OnlineState::kNativeNetStartSession, {1ULL})) {
            simulated_joined_player_ = targetOpt->choiceCurrent(); simulated_join_progress_ = 0.0f; return true;
        }
        // Simulate session join progress.
        simulated_join_progress_ += deltaTime * 2.0f; // ~0.5s join time
        if (simulated_join_progress_ >= 1.0f) {
            simulated_joined_player_ = targetOpt->choiceCurrent();
            simulated_join_progress_ = 0.0f;
            return true;
        }
        return false;
    }

private:
    void onTargetPlayerChanged() {
        auto* joinTypeOpt = option("join_type");
        if (joinTypeOpt) {
            joinTypeOpt->setChoiceIndex(0);
        }
    }

    void onJoinTypeChanged() {}

    float simulated_join_progress_{0.0f};
    float simulated_refresh_timer_{0.0f};
    std::string simulated_joined_player_;
};

// --- InvitePlayerFeature ----------------------------------------------------
// Simulates inviting a player to the current session.
// Registers an "Invite Target" choice option (populated from PlayerList) and
// an "Invite Type" choice with Free Mode / Mission / Heist options.
// On execute, periodically refreshes the player list and simulates an invite
// being sent.  Returns true once the simulated invite completes.
class InvitePlayerFeature : public Feature {
public:
    InvitePlayerFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "invite_player"; }
    std::string name() const override { return "Invite Player"; }
    std::string description() const override {
        return "Simulates inviting a player to the current session.";
    }
    FeatureCategory category() const override { return FeatureCategory::Online; }
    OnlineCompatibility onlineCompatibility() const override {
        return OnlineCompatibility::OnlineSafe;
    }

    void registerOptions() override {
        options_.emplace_back("invite_target", "Invite Target", OptionKind::Choice);
        auto* targetOpt = &options_.back();
        targetOpt->setOnChange([this]() { onInviteTargetChanged(); });

        // Populate player choices from PlayerList.
        std::vector<std::string> playerNames{"None"};
        auto& pl = PlayerList::instance();
        pl.refresh();
        for (const auto& p : pl.getConnectedPlayers()) {
            playerNames.push_back(p.name);
        }
        targetOpt->setOptions(playerNames);

        options_.emplace_back("invite_type", "Invite Type", OptionKind::Choice);
        auto* typeOpt = &options_.back();
        typeOpt->setOptions({"Free Mode", "Mission", "Heist"});
    }

    bool execute(float deltaTime) override {
        (void)deltaTime;
        if (!isEnabled()) return false;

        // Periodically refresh player list.
        auto& pl = PlayerList::instance();
        simulated_refresh_timer_ += deltaTime;
        if (simulated_refresh_timer_ >= pl.getRefreshInterval()) {
            pl.refresh();
            simulated_refresh_timer_ = 0.0f;

            // Re-populate player choices after refresh.
            auto* targetOpt = option("invite_target");
            if (targetOpt) {
                std::vector<std::string> playerNames{"None"};
                for (const auto& p : pl.getConnectedPlayers()) {
                    playerNames.push_back(p.name);
                }
                targetOpt->setOptions(playerNames);
            }
        }

        auto* targetOpt = option("invite_target");
        if (!targetOpt || targetOpt->choiceCurrent().empty() || targetOpt->choiceCurrent() == "None") return false;

        OnlineState::instance().dispatchNative(0x7259D8A21D719478ULL, {1ULL});
        // Simulate invite sent.
        simulated_invite_sent_ = true;
        return true;
    }

private:
    void onInviteTargetChanged() {}

    float simulated_refresh_timer_{0.0f};
    bool simulated_invite_sent_{false};
};

// --- TeleportToPlayerFeature ------------------------------------------------
// Simulates teleporting to another player's position.
// Registers a "Target Player" choice option (populated from PlayerList) and
// a "Teleport Mode" choice with Behind / Above / Next To options.
// On execute, periodically refreshes the player list and simulates a teleport
// progress bar (~0.33s).  Returns true once the simulated teleport completes.
class TeleportToPlayerFeature : public Feature {
public:
    TeleportToPlayerFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "teleport_to_player"; }
    std::string name() const override { return "Teleport To Player"; }
    std::string description() const override {
        return "Simulates teleporting to another player's position.";
    }
    FeatureCategory category() const override { return FeatureCategory::Online; }
    OnlineCompatibility onlineCompatibility() const override {
        return OnlineCompatibility::OnlineRisk;
    }

    void registerOptions() override {
        options_.emplace_back("tp_target", "Target Player", OptionKind::Choice);
        auto* targetOpt = &options_.back();
        targetOpt->setOnChange([this]() { onTargetChanged(); });

        // Populate player choices from PlayerList.
        std::vector<std::string> playerNames{"None"};
        auto& pl = PlayerList::instance();
        pl.refresh();
        for (const auto& p : pl.getConnectedPlayers()) {
            playerNames.push_back(p.name);
        }
        targetOpt->setOptions(playerNames);

        options_.emplace_back("tp_mode", "Teleport Mode", OptionKind::Choice);
        auto* modeOpt = &options_.back();
        modeOpt->setOptions({"Behind", "Above", "Next To"});
    }

    bool execute(float deltaTime) override {
        if (!isEnabled()) return false;

        // Periodically refresh player list.
        auto& pl = PlayerList::instance();
        simulated_refresh_timer_ += deltaTime;
        if (simulated_refresh_timer_ >= pl.getRefreshInterval()) {
            pl.refresh();
            simulated_refresh_timer_ = 0.0f;

            // Re-populate player choices after refresh.
            auto* targetOpt = option("tp_target");
            if (targetOpt) {
                std::vector<std::string> playerNames{"None"};
                for (const auto& p : pl.getConnectedPlayers()) {
                    playerNames.push_back(p.name);
                }
                targetOpt->setOptions(playerNames);
            }
        }

        auto* targetOpt = option("tp_target");
        if (!targetOpt || targetOpt->choiceCurrent().empty() || targetOpt->choiceCurrent() == "None") return false;

        {
            auto& st = OnlineState::instance();
            float tx = 0.0f, ty = 0.0f, tz = 0.0f;
            for (const auto& p : st.partners()) {
                if (p.name == targetOpt->choiceCurrent()) {
                    tx = p.positionX; ty = p.positionY; tz = p.positionZ;
                    break;
                }
            }
            std::uint32_t ux = 0, uy = 0, uz = 0;
            std::memcpy(&ux, &tx, sizeof(float));
            std::memcpy(&uy, &ty, sizeof(float));
            std::memcpy(&uz, &tz, sizeof(float));
            if (st.dispatchNative(0x7FAD2E63ULL, {0ULL, ux, uy, uz})) {
                simulated_tp_x_ = tx; simulated_tp_y_ = ty; simulated_tp_z_ = tz;
                simulated_tp_progress_ = 0.0f;
                return true;
            }
        }
        // Simulate teleport position interpolation.
        simulated_tp_progress_ += deltaTime * 3.0f; // ~0.33s teleport time
        if (simulated_tp_progress_ >= 1.0f) {
            auto& state = OnlineState::instance();
            for (auto& p : state.partners()) {
                if (p.name == targetOpt->choiceCurrent()) {
                    simulated_tp_x_ = p.positionX;
                    simulated_tp_y_ = p.positionY;
                    simulated_tp_z_ = p.positionZ;
                    break;
            }
            }
            simulated_tp_progress_ = 0.0f;
            return true;
        }
        return false;
    }

private:
    void onTargetChanged() {}

    float simulated_tp_progress_{0.0f};
    float simulated_tp_x_{0.0f};
    float simulated_tp_y_{0.0f};
    float simulated_tp_z_{0.0f};
    float simulated_refresh_timer_{0.0f};
};

// --- PlayerStatsFeature -----------------------------------------------------
// Displays simulated online player statistics and rank.
// Registers a "View Mode" choice option with Overview / Kills-Deaths / Money Earned / Play Time options.
// On execute returns true when enabled, allowing the UI to read stats from
// OnlineState for display in the menu.
class PlayerStatsFeature : public Feature {
public:
    PlayerStatsFeature() : Feature() { registerOptions(); }

    std::string id() const override { return "player_stats"; }
    std::string name() const override { return "Player Stats"; }
    std::string description() const override {
        return "Displays simulated online player statistics and rank.";
    }
    FeatureCategory category() const override { return FeatureCategory::Online; }
    OnlineCompatibility onlineCompatibility() const override {
        return OnlineCompatibility::OnlineSafe;
    }

    void registerOptions() override {
        options_.emplace_back("stats_view", "View Mode", OptionKind::Choice);
        auto* opt = &options_.back();
        opt->setOptions({"Overview", "Kills/Deaths", "Money Earned", "Play Time"});
    }

    bool execute(float deltaTime) override {
        (void)deltaTime;
        if (!isEnabled()) return false;
        OnlineState::instance().dispatchNative(0x767FBC2AC802EF3DULL, {0ULL});
        return true;
    }
};

// --- SessionInfoFeature -----------------------------------------------------
// Displays simulated online session information including player count and type.
// On execute, periodically refreshes PlayerList and updates the detected
// session type (FreeMode, Deathmatch, etc.) from OnlineState.  The UI can
// read simulated_player_count_ and simulated_session_type_ for display.
class SessionInfoFeature : public Feature {
public:
    SessionInfoFeature() : Feature() {}

    std::string id() const override { return "session_info"; }
    std::string name() const override { return "Session Info"; }
    std::string description() const override {
        return "Displays simulated online session information.";
    }
    FeatureCategory category() const override { return FeatureCategory::Online; }
    OnlineCompatibility onlineCompatibility() const override {
        return OnlineCompatibility::OnlineSafe;
    }

    bool execute(float deltaTime) override {
        (void)deltaTime;
        if (!isEnabled()) return false;

        OnlineState::instance().dispatchNative(0xA4A79DD2D9600654ULL, {});
        // Use PlayerList for session detection and refresh.
        auto& pl = PlayerList::instance();
        simulated_refresh_timer_ += deltaTime;
        if (simulated_refresh_timer_ >= 5.0f) {
            pl.refresh();
            pl.updateSessionDetection();
            simulated_refresh_timer_ = 0.0f;
            simulated_player_count_ = static_cast<int>(pl.getConnectedPlayers().size());
            simulated_session_type_ = OnlineState::instance().session().sessionType;
        }
        return true;
    }

private:
    float simulated_refresh_timer_{0.0f};
    int simulated_player_count_{1};
    OnlineSession::Type simulated_session_type_{OnlineSession::Type::None};
};

} // namespace nova::features
