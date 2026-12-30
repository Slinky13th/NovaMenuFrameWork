#include "test_harness.hpp"
#include "nova/features/online_features.hpp"
#include "nova/features/online_state.hpp"
#include "nova/features/player_list.hpp"
#include "nova/gui/menu_renderer.hpp"
#include <cstdint>
#include <cstring>
#include <vector>

using namespace nova::features;

void runOnlineAdvancedTests() {
    auto& st = OnlineState::instance();
    st.clearNativeDispatcher();
    st.resetNativeStats();
    st.removePartner("TpTarget");
    PlayerList::instance().clear();

    // 6.1 TeleportToPlayer dispatches SET_ENTITY_COORDS_NO_OFFSET with target X/Y/Z
    OnlinePlayer target{};
    target.name = "TpTarget";
    target.positionX = 250.5f;
    target.positionY = -880.25f;
    target.positionZ = 45.0f;
    st.addPartner(target);
    PlayerList::instance().refresh();

    std::uint64_t capturedHash = 0;
    std::vector<std::uint64_t> capturedArgs;
    st.setNativeDispatcher([&](std::uint64_t h, const std::vector<std::uint64_t>& args) {
        capturedHash = h;
        capturedArgs = args;
        return true;
    });

    TeleportToPlayerFeature tp;
    tp.setEnabled(true);
    tp.option("tp_target")->setOptions({"None", "TpTarget"});
    tp.option("tp_target")->setChoiceIndex(1);
    CHECK(tp.execute(0.016f) == true);
    CHECK(capturedHash == 0x7FAD2E63ULL);
    CHECK(capturedArgs.size() == 4);
    float rx = 0.0f;
    std::uint32_t ux = static_cast<std::uint32_t>(capturedArgs[1]);
    std::memcpy(&rx, &ux, sizeof(float));
    CHECK(rx > 250.0f && rx < 251.0f);

    // 6.2 InvitePlayer dispatches invitation native
    capturedHash = 0;
    InvitePlayerFeature inv;
    inv.setEnabled(true);
    inv.option("invite_target")->setOptions({"None", "TpTarget"});
    inv.option("invite_target")->setChoiceIndex(1);
    CHECK(inv.execute(0.016f) == true);
    CHECK(capturedHash == 0x7259D8A21D719478ULL);

    // 6.3 PlayerStatsFeature exposes >= 4 stat categories
    PlayerStatsFeature stats;
    auto* viewOpt = stats.option("stats_view");
    CHECK(viewOpt != nullptr && viewOpt->options().size() >= 4);

    // 6.4 Session management toggles (start, end, invite-only, public)
    CHECK(st.startLiveSession(OnlineSession::Type::FreeMode, false) == true);
    CHECK(st.session().sessionType == OnlineSession::Type::FreeMode);
    CHECK(st.session().isPublic == true && st.session().isInviteOnly == false);

    st.setPublic(false);
    CHECK(st.session().isInviteOnly == true && st.session().isPublic == false);

    st.setPublic(true);
    CHECK(st.session().isPublic == true && st.session().isInviteOnly == false);

    CHECK(st.endLiveSession() == true);
    CHECK(st.session().sessionType == OnlineSession::Type::None);

    st.clearNativeDispatcher();
    st.removePartner("TpTarget");
    PlayerList::instance().clear();
}
