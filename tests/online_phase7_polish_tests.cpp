#include "test_harness.hpp"
#include "nova/features/online_features.hpp"
#include "nova/features/online_state.hpp"
#include "nova/features/player_list.hpp"
#include "nova/gui/menu_renderer.hpp"
#include <chrono>
#include <cstdint>
#include <vector>

using namespace nova::features;

void runOnlinePhase7PolishTests() {
    auto& st = OnlineState::instance();
    st.clearNativeDispatcher();
    st.setNativeErrorCallback(nullptr);
    st.resetNativeStats();
    PlayerList::instance().clear();

    // 7.1 Performance profiling: <= 5ms per frame for 120 online feature executions
    st.setNativeDispatcher([](std::uint64_t, const std::vector<std::uint64_t>&) { return true; });
    PlayerStatsFeature statsFeat;
    statsFeat.setEnabled(true);
    SessionInfoFeature sessionFeat;
    sessionFeat.setEnabled(true);

    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 60; ++i) {
        statsFeat.execute(0.016f);
        sessionFeat.execute(0.016f);
    }
    const auto t1 = std::chrono::steady_clock::now();
    const double elapsedMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    CHECK(elapsedMs <= 5.0);

    // 7.2 Error notifications display in UI when native call fails
    nova::gui::MenuRenderer renderer;
    renderer.bindOnlineErrorNotifications();
    st.setNativeDispatcher([](std::uint64_t, const std::vector<std::uint64_t>&) { return false; });
    CHECK(st.dispatchNative(0x7FAD2E63ULL, {}) == false);
    renderer.notifications().update(0.016f);
    CHECK(renderer.notifications().has_active() == true);

    // 7.3 Graceful degradation when online session & native dispatcher are unavailable
    st.clearNativeDispatcher();
    st.setNativeErrorCallback(nullptr);
    st.reset();
    st.setSessionType(OnlineSession::Type::None);
    PlayerList::instance().clear();
    renderer.syncOnlineState();
    auto info = renderer.getSessionInfoDisplay();
    CHECK(info.sessionType == "None");
    CHECK(renderer.selectOnlinePlayer(1) == false);
    CHECK(renderer.triggerOnlineFeature("join_player") == true);
    CHECK(renderer.triggerOnlineFeature("player_stats") == true);
}
