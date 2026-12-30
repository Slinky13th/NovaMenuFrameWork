#include "test_harness.hpp"
#include "nova/core/menu.hpp"
#include "nova/core/menu_manager.hpp"
#include "nova/features/online_state.hpp"
#include "nova/features/player_list.hpp"
#include "nova/gui/menu_renderer.hpp"

#include <memory>

void runOnlineUiTests() {
    auto& state = nova::features::OnlineState::instance();
    state.setSessionType(nova::features::OnlineSession::Type::FreeMode);
    state.clearNativeDispatcher();
    state.resetNativeStats();
    state.removePartner("CheraxPartner1");
    state.removePartner("CheraxPartner2");
    nova::features::PlayerList::instance().clear();

    nova::features::OnlinePlayer p1{};
    p1.name = "CheraxPartner1";
    p1.rank = 120;
    state.addPartner(p1);

    nova::features::OnlinePlayer p2{};
    p2.name = "CheraxPartner2";
    p2.rank = 250;
    state.addPartner(p2);

    // 1. Online tab detection via MenuManager
    auto root = std::make_unique<nova::Submenu>("Root");
    root->add<nova::Submenu>("Online");

    nova::MenuManager mgr;
    mgr.setRoot(root.get());

    nova::gui::MenuRenderer renderer;
    renderer.setMenuManager(&mgr);
    CHECK(renderer.isOnlineTabActive() == false);

    mgr.navigate(nova::MenuManager::Direction::Right);
    CHECK(renderer.isOnlineTabActive() == true);

    // 2. Player dropdown population & bounds safety
    renderer.syncOnlineState();
    auto names = renderer.getOnlinePlayerNames();
    CHECK(names.size() >= 3); // Self + 2 partners
    CHECK(renderer.selectOnlinePlayer(1) == true);
    CHECK(renderer.selectedOnlinePlayerIndex() == 1);
    CHECK(!renderer.selectedOnlinePlayerName().empty());
    CHECK(renderer.selectOnlinePlayer(999) == false);

    // 3. Real-time session info display from OnlineState
    state.setSessionType(nova::features::OnlineSession::Type::Heist);
    state.setMaxPlayers(4);
    state.setCurrentPlayers(3);
    state.setIsHost(true);
    state.setPublic(false);

    auto info = renderer.getSessionInfoDisplay();
    CHECK(info.sessionType == "Heist");
    CHECK(info.currentPlayers == 3);
    CHECK(info.maxPlayers == 4);
    CHECK(info.isHost == true);
    CHECK(info.isInviteOnly == true);

    // 4. Online feature execution via MenuRenderer controls
    CHECK(renderer.triggerOnlineFeature("join_player", 0.6f) == true);
    CHECK(renderer.triggerOnlineFeature("invite_player") == true);
    CHECK(renderer.triggerOnlineFeature("teleport_to_player", 0.5f) == true);
    CHECK(renderer.triggerOnlineFeature("player_stats") == true);
    CHECK(renderer.triggerOnlineFeature("session_info") == true);
    CHECK(renderer.triggerOnlineFeature("unknown_feature") == false);

    // Cleanup partners
    state.removePartner("CheraxPartner1");
    state.removePartner("CheraxPartner2");
    nova::features::PlayerList::instance().clear();
    state.setSessionType(nova::features::OnlineSession::Type::None);
}
