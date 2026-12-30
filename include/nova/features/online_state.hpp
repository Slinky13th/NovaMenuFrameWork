// include/nova/features/online_state.hpp
//
// NovaMenuFramework — Phase 1: Online mode state tracking.
//
// Tracks simulated online session data used by online-aware features.
// All values are purely simulated (no real GTA V network integration).

#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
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

    /** Callback signature for live native invocation. */
    using NativeDispatchFn = std::function<bool(std::uint64_t, const std::vector<std::uint64_t>&)>;
    /** Callback signature invoked when a native call fails or falls back. */
    using NativeErrorFn = std::function<void(std::uint64_t hash, const std::string& reason)>;

    /** Bind a live native call dispatcher. */
    void setNativeDispatcher(NativeDispatchFn fn) { native_dispatcher_ = std::move(fn); }
    /** Clear the active native call dispatcher (reverts to simulated fallback). */
    void clearNativeDispatcher() { native_dispatcher_ = nullptr; }
    /** True if a live native call dispatcher is currently registered. */
    bool hasNativeDispatcher() const { return static_cast<bool>(native_dispatcher_); }
    /** Register an error notification callback for failed native invocations. */
    void setNativeErrorCallback(NativeErrorFn fn) { native_error_cb_ = std::move(fn); }

    /** Dispatch a native call by hash with automatic fallback and error reporting. */
    bool dispatchNative(std::uint64_t hash, const std::vector<std::uint64_t>& args = {}) {
        const auto t0 = std::chrono::steady_clock::now();
        bool ok = false;
        std::string errReason;
        if (native_dispatcher_) {
            try {
                ok = native_dispatcher_(hash, args);
                if (!ok) errReason = "Native handler returned false";
            } catch (const std::exception& e) {
                ok = false;
                errReason = e.what();
            } catch (...) {
                ok = false;
                errReason = "Unknown native execution exception";
            }
        }
        const auto t1 = std::chrono::steady_clock::now();
        last_native_exec_ns_ = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
        if (ok) {
            ++native_success_count_;
        } else {
            ++native_fallback_count_;
            if (native_dispatcher_ && native_error_cb_) {
                native_error_cb_(hash, errReason.empty() ? "Native dispatch failed" : errReason);
            }
        }
        return ok;
    }
    static constexpr std::uint64_t kNativeNetStartSession = 0xB629A298081F876FULL;
    static constexpr std::uint64_t kNativeNetEndSession   = 0xA02E59562D71AB00ULL;
    bool startLiveSession(OnlineSession::Type type = OnlineSession::Type::FreeMode, bool inviteOnly = false) {
        const bool ok = dispatchNative(kNativeNetStartSession, {static_cast<std::uint64_t>(type), inviteOnly ? 1ULL : 0ULL});
        session_.sessionType = type; session_.isInviteOnly = inviteOnly; session_.isPublic = !inviteOnly; session_.isSessionHost = true;
        if (session_.currentPlayers < 1) session_.currentPlayers = 1;
        return ok;
    }
    bool endLiveSession() {
        const bool ok = dispatchNative(kNativeNetEndSession, {});
        session_.sessionType = OnlineSession::Type::None; session_.currentPlayers = 0; session_.isSessionHost = false;
        return ok;
    }
    std::uint64_t nativeSuccessCount() const { return native_success_count_; }
    std::uint64_t nativeFallbackCount() const { return native_fallback_count_; }
    std::int64_t lastNativeExecNs() const { return last_native_exec_ns_; }
    void resetNativeStats() { native_success_count_ = 0; native_fallback_count_ = 0; last_native_exec_ns_ = 0; }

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
    NativeDispatchFn native_dispatcher_{nullptr};
    NativeErrorFn native_error_cb_{nullptr};
    std::uint64_t native_success_count_{0};
    std::uint64_t native_fallback_count_{0};
    std::int64_t last_native_exec_ns_{0};
    std::vector<OnlinePlayer> partners_;
};

} // namespace nova::features
