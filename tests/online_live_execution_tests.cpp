#include "test_harness.hpp"
#include "nova/features/online_features.hpp"
#include "nova/features/online_state.hpp"
#include "nova/features/player_list.hpp"
#include <cstdint>
#include <vector>

using namespace nova::features;

static void resetOnlineEnv() {
    auto& st = OnlineState::instance();
    st.clearNativeDispatcher();
    st.resetNativeStats();
    st.setSessionType(OnlineSession::Type::None);
    st.removePartner("Target1");
    PlayerList::instance().clear();
}

void runOnlineLiveExecutionTests() {
    // 1. NET_START_SESSION / NET_END_SESSION dispatch
    resetOnlineEnv();
    auto& st = OnlineState::instance();
    std::vector<std::uint64_t> hashes;
    st.setNativeDispatcher([&](std::uint64_t h, const std::vector<std::uint64_t>&) {
        hashes.push_back(h);
        return true;
    });
    CHECK(st.startLiveSession(OnlineSession::Type::FreeMode, false));
    CHECK(st.endLiveSession());
    CHECK(hashes.size() == 2 && hashes[0] == OnlineState::kNativeNetStartSession);
    CHECK(hashes[1] == OnlineState::kNativeNetEndSession);

    // 2. All 5 online features execute via native dispatch
    resetOnlineEnv();
    OnlinePlayer p{}; p.name = "Target1";
    st.addPartner(p);
    PlayerList::instance().refresh();
    std::size_t calls = 0;
    st.setNativeDispatcher([&](std::uint64_t, const std::vector<std::uint64_t>&) { ++calls; return true; });

    JoinPlayerFeature jf; jf.setEnabled(true); jf.option("target_player")->setOptions({"None", "Target1"}); jf.option("target_player")->setChoiceIndex(1); CHECK(jf.execute(0.016f));
    InvitePlayerFeature inf; inf.setEnabled(true); inf.option("invite_target")->setOptions({"None", "Target1"}); inf.option("invite_target")->setChoiceIndex(1); CHECK(inf.execute(0.016f));
    TeleportToPlayerFeature tf; tf.setEnabled(true); tf.option("tp_target")->setOptions({"None", "Target1"}); tf.option("tp_target")->setChoiceIndex(1); CHECK(tf.execute(0.016f));
    PlayerStatsFeature sf; sf.setEnabled(true); CHECK(sf.execute(0.016f));
    SessionInfoFeature sif; sif.setEnabled(true); CHECK(sif.execute(0.016f));
    CHECK(calls == 5 && st.nativeSuccessCount() == 5 && st.lastNativeExecNs() >= 0);

    // 3. Automatic fallback to simulation when native call fails
    resetOnlineEnv();
    st.addPartner(p);
    PlayerList::instance().refresh();
    st.setNativeDispatcher([](std::uint64_t, const std::vector<std::uint64_t>&) { return false; });
    JoinPlayerFeature jf2; jf2.setEnabled(true); jf2.option("target_player")->setOptions({"None", "Target1"}); jf2.option("target_player")->setChoiceIndex(1);
    CHECK(jf2.execute(0.1f) == false);
    CHECK(jf2.execute(0.5f) == true);
    CHECK(st.nativeFallbackCount() >= 2 && st.nativeSuccessCount() == 0);
}
