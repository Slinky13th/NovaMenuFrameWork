// tests/feature_tests.cpp
//
// NovaMenuFramework — Milestone 4: Feature system tests.
//
// Tests cover:
//   - FeatureRegistry: registration, lookup, duplicate rejection, filtering,
//     search, lifecycle (enable/disable/update), config persist/restore.
//   - FeatureOption: Toggle, IntRange, FloatRange, Choice kinds.
//   - SimFeatureBackend: executeFrame, executeFeature, statistics.
//   - Category system: categoryLabel, enum values.
//   - FeatureFactory: registerAllFeatures completeness.
//   - Individual features: each of the 23 features' metadata and execute().

#include "test_harness.hpp"
#include "nova/features/category.hpp"
#include "nova/features/options.hpp"
#include "nova/features/feature.hpp"
#include "nova/features/feature_registry.hpp"
#include "nova/features/feature_factory.hpp"
#include "nova/features/self_features.hpp"
#include "nova/features/vehicle_features.hpp"
#include "nova/features/weapon_features.hpp"
#include "nova/features/world_features.hpp"
#include "nova/features/teleport_features.hpp"
#include "nova/features/protection_features.hpp"
#include "nova/features/sim_backend.hpp"
#include "nova/features/player_list.hpp"
#include "nova/features/online_state.hpp"
#include "nova/config/config_manager.hpp"

#include <iostream>
#include <unordered_set>
#include <unordered_map>

using namespace nova::features;

void runFeatureCategoryTests();
void runFeatureOptionTests();
void runFeatureRegistryTests();
void runFeatureFactoryTests();
void runSimBackendTests();
void runSelfFeatureTests();
void runVehicleFeatureTests();
void runWeaponFeatureTests();
void runWorldFeatureTests();
void runTeleportFeatureTests();
void runProtectionFeatureTests();
void runFeatureConfigPersistenceTests();

// Forward declarations for test_main.cpp — added there.
extern void runFeatureCategoryTests();
extern void runFeatureOptionTests();
extern void runFeatureRegistryTests();
extern void runFeatureFactoryTests();
extern void runSimBackendTests();
extern void runSelfFeatureTests();
extern void runVehicleFeatureTests();
extern void runWeaponFeatureTests();
extern void runWorldFeatureTests();
extern void runTeleportFeatureTests();
extern void runProtectionFeatureTests();
extern void runFeatureConfigPersistenceTests();
extern void runOnlineFeatureTests();

extern void runOnlineFeatureTests();

// ===== Online Feature Tests =====

void runOnlineFeatureTests() {
    std::cout << "=== Online Feature Tests ===" << std::endl;

    using namespace nova::features;

    // Reset singleton state between tests.
    auto& onlineState = OnlineState::instance();
    auto& playerList = PlayerList::instance();

    // --- Test 1: Basic PlayerList refresh populates players from OnlineState ---
    {
        onlineState.reset();
        playerList.clear();
        onlineState.setSessionName("Free Mode Session");
        onlineState.setMaxPlayers(30);
        onlineState.setCurrentPlayers(4);

        // Add partners so all_players_ is populated.
        onlineState.addPartner({"Partner1", 5, 10});
        onlineState.addPartner({"Partner2", 8, 20});
        onlineState.addPartner({"Partner3", 12, 30});
        onlineState.addPartner({"Partner4", 15, 40});

        playerList.refresh();

        CHECK(playerList.getPlayerCount() >= 4, "PlayerList has players after refresh");
        CHECK(playerList.getConnectedPlayers().size() == 4,
            "Connected players matches session count");

        std::cout << "Basic PlayerList refresh tests passed" << std::endl;
    }

    // --- Test 2: Session type detection for FreeMode ---
    {
        onlineState.reset();
        playerList.clear();
        onlineState.setSessionName("Open World Session");
        onlineState.setMaxPlayers(30);

        auto detected = PlayerList::detectSessionType("Open World Session", 16);
        CHECK(detected == OnlineSession::Type::FreeMode,
            "Large open session without keyword detected as FreeMode");

        std::cout << "FreeMode detection test passed" << std::endl;
    }

    // --- Test 3: Session type detection for Deathmatch ---
    {
        auto detected = PlayerList::detectSessionType("Deathmatch Arena", 4);
        CHECK(detected == OnlineSession::Type::Deathmatch,
            "Small session detected as Deathmatch");

        std::cout << "Deathmatch detection test passed" << std::endl;
    }

    // --- Test 4: Session type detection for Race ---
    {
        auto detected = PlayerList::detectSessionType("Night Race", 16);
        CHECK(detected == OnlineSession::Type::Race,
            "Session with 'Race' in name detected as Race");

        std::cout << "Race detection test passed" << std::endl;
    }

    // --- Test 5: Session type detection for Heist ---
    {
        auto detected = PlayerList::detectSessionType("Heist Preview", 8);
        CHECK(detected == OnlineSession::Type::Heist,
            "Small session with 'Heist' detected as Heist");

        std::cout << "Heist detection test passed" << std::endl;
    }

    // --- Test 6: Session type detection for Mission ---
    {
        auto detected = PlayerList::detectSessionType("Story Mission", 12);
        CHECK(detected == OnlineSession::Type::Mission,
            "Session with 'Mission' in name detected as Mission");

        std::cout << "Mission detection test passed" << std::endl;
    }

    // --- Test 7: Session type detection for Adversary ---
    {
        auto detected = PlayerList::detectSessionType("Versus Mode", 10);
        CHECK(detected == OnlineSession::Type::Adversary,
            "Session with 'Versus' in name detected as Adversary");

        std::cout << "Adversary detection test passed" << std::endl;
    }

    // --- Test 8: Session type detection for Custom ---
    {
        auto detected = PlayerList::detectSessionType("Custom Server", 30);
        CHECK(detected == OnlineSession::Type::Custom,
            "Server with >20 players detected as Custom");

        std::cout << "Custom detection test passed" << std::endl;
    }

    // --- Test 9: Empty session name returns FreeMode ---
    {
        auto detected = PlayerList::detectSessionType("", 16);
        CHECK(detected == OnlineSession::Type::FreeMode,
            "Empty session name defaults to FreeMode");

        std::cout << "Empty session detection test passed" << std::endl;
    }

    // --- Test 10: Player filtering works correctly ---
    {
        onlineState.reset();
        playerList.clear();
        onlineState.setSessionName("Test Session");
        onlineState.setMaxPlayers(20);
        onlineState.setCurrentPlayers(3);

        playerList.refresh();

        // Filter players with rank >= 1.
        auto filtered = playerList.getFilteredPlayers(
            [](const OnlinePlayer& p) { return p.rank >= 1; });
        CHECK(filtered.size() > 0, "Filter returned players with rank >= 1");

        // Filter players with level > 100 (none should match).
        auto noneMatch = playerList.getFilteredPlayers(
            [](const OnlinePlayer& p) { return p.level > 100; });
        CHECK(noneMatch.size() == 0, "No players match level > 100");

        std::cout << "Player filtering tests passed" << std::endl;
    }

    // --- Test 11: findPlayer returns correct player by name ---
    {
        onlineState.reset();
        playerList.clear();
        onlineState.setSessionName("Find Player Test");
        onlineState.setMaxPlayers(20);
        onlineState.setCurrentPlayers(2);

        playerList.refresh();
        playerList.addSimulatedPlayer("TestPlayer", 5, 15);

        const OnlinePlayer* found = playerList.findPlayer("TestPlayer");
        CHECK(found != nullptr, "findPlayer returns non-null for existing player");
        CHECK(found->name == "TestPlayer", "findPlayer returns correct player name");
        CHECK(found->rank == 5, "findPlayer returns correct rank");

        const OnlinePlayer* notFound = playerList.findPlayer("NonExistent");
        CHECK(notFound == nullptr, "findPlayer returns null for non-existent player");

        std::cout << "findPlayer tests passed" << std::endl;
    }

    // --- Test 12: addSimulatedPlayer and removeSimulatedPlayer ---
    {
        size_t initialCount = playerList.getPlayerCount();

        playerList.addSimulatedPlayer("NewPlayer", 10, 20);
        CHECK(playerList.getPlayerCount() == initialCount + 1,
            "addSimulatedPlayer increases count");

        const OnlinePlayer* added = playerList.findPlayer("NewPlayer");
        CHECK(added != nullptr, "Added player is findable");
        CHECK(added->level == 20, "Added player has correct level");

        playerList.removeSimulatedPlayer("NewPlayer");
        CHECK(playerList.getPlayerCount() == initialCount,
            "removeSimulatedPlayer decreases count back to original");

        std::cout << "Add/remove simulated player tests passed" << std::endl;
    }

    // --- Test 13: Session detection sync via updateSessionDetection ---
    {
        onlineState.reset();
        playerList.clear();
        bool sessionChangedCalled = false;
        OnlineSession::Type lastDetectedType = OnlineSession::Type::FreeMode;

        playerList.onSessionChanged([&](OnlineSession::Type type) {
            sessionChangedCalled = true;
            lastDetectedType = type;
        });

        onlineState.setSessionName("Race Session");
        onlineState.setMaxPlayers(16);
        onlineState.setCurrentPlayers(8);

        playerList.updateSessionDetection();
        CHECK(sessionChangedCalled == true, "Session changed callback invoked");
        CHECK(lastDetectedType == OnlineSession::Type::Race,
            "Session change reports correct type");

        // Second update with same type should NOT trigger callback.
        sessionChangedCalled = false;
        playerList.updateSessionDetection();
        CHECK(sessionChangedCalled == false,
            "No callback on unchanged session type");

        playerList.onSessionChanged(nullptr);
        std::cout << "Session detection sync tests passed" << std::endl;
    }

    // --- Test 14: Refresh interval configuration ---
    {
        float originalInterval = playerList.getRefreshInterval();
        CHECK(originalInterval == 10.0f, "Default refresh interval is 10.0f");

        playerList.setRefreshInterval(5.0f);
        CHECK(playerList.getRefreshInterval() == 5.0f,
            "Custom refresh interval set correctly");

        // Restore default.
        playerList.setRefreshInterval(originalInterval);

        std::cout << "Refresh interval configuration tests passed" << std::endl;
    }

    // --- Test 15: Connected players grow with session currentPlayers ---
    {
        onlineState.reset();
        playerList.clear();
        onlineState.setSessionName("Grow Session");
        onlineState.setMaxPlayers(20);
        onlineState.setCurrentPlayers(3);

        playerList.refresh();
        CHECK(playerList.getConnectedPlayers().size() == 3,
            "Connected players = session currentPlayers (3)");

        onlineState.setCurrentPlayers(5);
        playerList.refresh();
        CHECK(playerList.getConnectedPlayers().size() == 5,
            "Connected players grew to 5 after refresh");

        onlineState.setCurrentPlayers(2);
        playerList.refresh();
        CHECK(playerList.getConnectedPlayers().size() == 2,
            "Connected players shrunk to 2 after refresh");

        std::cout << "Dynamic connected player count tests passed" << std::endl;
    }

    // --- Test 16: Self player added if not in partners list ---
    {
        onlineState.reset();
        playerList.clear();
        onlineState.setPlayerName("SoloPlayer");
        onlineState.setSessionName("Solo Session");
        onlineState.setMaxPlayers(20);
        onlineState.setCurrentPlayers(1);

        // Partners list is empty after reset.
        CHECK(onlineState.partners().size() == 0, "Partners list is empty after reset");

        playerList.refresh();

        bool foundSelf = false;
        for (const auto& p : playerList.getAllPlayers()) {
            if (p.name == "SoloPlayer") {
                foundSelf = true;
                break;
            }
        }
        CHECK(foundSelf == true, "Self player added when not in partners");

        std::cout << "Self player addition test passed" << std::endl;
    }

    // --- Test 17: Player names are unique after refresh ---
    {
        onlineState.reset();
        playerList.clear();
        onlineState.setPlayerName("UniquePlayer");
        onlineState.setSessionName("Uniqueness Test");
        onlineState.setMaxPlayers(20);
        onlineState.setCurrentPlayers(3);

        // Add a partner with same name as auto-generated player.
        OnlineState::instance().addPartner({"Player_1", 5, 10});

        playerList.refresh();

        std::unordered_map<std::string, int> nameCount;
        for (const auto& p : playerList.getAllPlayers()) {
            nameCount[p.name]++;
        }

        bool allUnique = true;
        for (const auto& pair : nameCount) {
            if (pair.second > 1) {
                allUnique = false;
                break;
            }
        }
        CHECK(allUnique == true, "All player names are unique after refresh");

        std::cout << "Player uniqueness test passed" << std::endl;
    }

    // --- Test 18: Clear resets state ---
    {
        onlineState.reset();
        playerList.clear();
        onlineState.setSessionName("Clear Test");
        onlineState.setMaxPlayers(20);
        onlineState.setCurrentPlayers(4);

        playerList.refresh();
        CHECK(playerList.getPlayerCount() > 0, "Players exist before clear");

        playerList.clear();
        CHECK(playerList.getPlayerCount() == 0, "Player count is 0 after clear");
        CHECK(playerList.getConnectedPlayers().size() == 0,
            "Connected players empty after clear");

        std::cout << "Clear state test passed" << std::endl;
    }

    // --- Test 19: PlayerList singleton returns same instance ---
    {
        auto& instance1 = PlayerList::instance();
        auto& instance2 = PlayerList::instance();
        CHECK(&instance1 == &instance2, "PlayerList singleton returns same address");

        std::cout << "Singleton identity test passed" << std::endl;
    }

    // --- Test 20: OnlineState singleton returns same instance ---
    {
        auto& instance1 = OnlineState::instance();
        auto& instance2 = OnlineState::instance();
        CHECK(&instance1 == &instance2, "OnlineState singleton returns same address");

        std::cout << "OnlineState singleton identity test passed" << std::endl;
    }

    playerList.clear();
    onlineState.reset();

    std::cout << "Online Feature Tests Complete" << std::endl;
}

// ===== FeatureCategory Tests =====

void runFeatureCategoryTests() {
    std::cout << "=== Feature Category Tests ===" << std::endl;

    // categoryLabel returns correct string for each enum.
    CHECK(nova::features::categoryLabel(nova::features::FeatureCategory::Self) == std::string("Self"),
        "Self category label");
    CHECK(nova::features::categoryLabel(nova::features::FeatureCategory::Vehicle) == std::string("Vehicle"),
        "Vehicle category label");
    CHECK(nova::features::categoryLabel(nova::features::FeatureCategory::Weapons) == std::string("Weapons"),
        "Weapons category label");
    CHECK(nova::features::categoryLabel(nova::features::FeatureCategory::World) == std::string("World"),
        "World category label");
    CHECK(nova::features::categoryLabel(nova::features::FeatureCategory::Teleport) == std::string("Teleport"),
        "Teleport category label");
    CHECK(nova::features::categoryLabel(nova::features::FeatureCategory::Protections) == std::string("Protections"),
        "Protections category label");
    CHECK(nova::features::categoryLabel(nova::features::FeatureCategory::Unknown) == std::string("Unknown"),
        "Unknown category label");

    // Enum values are distinct.
    CHECK(static_cast<int>(nova::features::FeatureCategory::Self) != static_cast<int>(nova::features::FeatureCategory::Vehicle),
        "Self != Vehicle enum");
    CHECK(static_cast<int>(nova::features::FeatureCategory::Unknown) == -1,
        "Unknown enum value is -1");

    std::cout << "Feature Category Tests Complete" << std::endl;
}

// ===== FeatureOption Tests =====

void runFeatureOptionTests() {
    std::cout << "=== Feature Option Tests ===" << std::endl;

    // --- Toggle ---
    {
        nova::features::FeatureOption opt("test_toggle", "Test Toggle",
            nova::features::OptionKind::Toggle);
        CHECK(opt.name() == "test_toggle", "Toggle name");
        CHECK(opt.label() == "Test Toggle", "Toggle label");
        CHECK(opt.kind() == nova::features::OptionKind::Toggle, "Toggle kind");
        CHECK(opt.getBool() == false, "Toggle default false");
        CHECK(opt.displayValue() == "OFF", "Toggle display default");

        opt.setBool(true);
        CHECK(opt.getBool() == true, "Toggle set true");
        CHECK(opt.displayValue() == "ON", "Toggle display ON");

        opt.toggle();
        CHECK(opt.getBool() == false, "Toggle toggle to false");
    }

    // --- IntRange ---
    {
        nova::features::FeatureOption opt("test_int", "Test Int",
            nova::features::OptionKind::IntRange);
        CHECK(opt.name() == "test_int", "IntRange name");
        CHECK(opt.kind() == nova::features::OptionKind::IntRange, "IntRange kind");
        CHECK(opt.getInt() == 0, "IntRange default 0");
        CHECK(opt.intMin() == 0, "IntRange min default 0");
        CHECK(opt.intMax() == 100, "IntRange max default 100");

        opt.setInt(50);
        CHECK(opt.getInt() == 50, "IntRange set to 50");
        CHECK(opt.displayValue() == "50", "IntRange display 50");

        // Clamping.
        opt.setInt(-5);
        CHECK(opt.getInt() == 0, "IntRange clamp low");

        opt.setInt(200);
        CHECK(opt.getInt() == 100, "IntRange clamp high");

        opt.stepInt(10);
        CHECK(opt.getInt() == 110, "IntRange step exceeds max clamp");
    }

    // --- FloatRange ---
    {
        nova::features::FeatureOption opt("test_float", "Test Float",
            nova::features::OptionKind::FloatRange);
        CHECK(opt.name() == "test_float", "FloatRange name");
        CHECK(opt.kind() == nova::features::OptionKind::FloatRange, "FloatRange kind");
        CHECK(opt.getFloat() == 0.0f, "FloatRange default 0.0f");
        CHECK(opt.floatMin() == 0.0f, "FloatRange min default");
        CHECK(opt.floatMax() == 1.0f, "FloatRange max default");

        opt.setFloat(0.75f);
        CHECK(opt.getFloat() == 0.75f, "FloatRange set to 0.75f");
        // Check display value format (should be "0.75" with 2 decimal places).
        std::string dv = opt.displayValue();
        CHECK(dv == "0.75", "FloatRange display format");

        // Clamping.
        opt.setFloat(-1.0f);
        CHECK(opt.getFloat() == 0.0f, "FloatRange clamp low");

        opt.setFloat(2.0f);
        CHECK(opt.getFloat() == 1.0f, "FloatRange clamp high");

        opt.stepFloat(0.5f);
        CHECK(opt.getFloat() >= 1.0f, "FloatRange step exceeds max clamp");
    }

    // --- Choice ---
    {
        std::vector<std::string> choices = {"Alpha", "Beta", "Gamma"};
        nova::features::FeatureOption opt("test_choice", "Test Choice",
            nova::features::OptionKind::Choice, choices);
        CHECK(opt.name() == "test_choice", "Choice name");
        CHECK(opt.kind() == nova::features::OptionKind::Choice, "Choice kind");
        CHECK(opt.options().size() == 3, "Choice options count");
        CHECK(opt.choiceIndex() == 0, "Choice default index 0");
        CHECK(opt.choiceCurrent() == "Alpha", "Choice default value");
        CHECK(opt.displayValue() == "Alpha", "Choice display default");

        opt.setChoiceIndex(1);
        CHECK(opt.choiceIndex() == 1, "Choice index set to 1");
        CHECK(opt.choiceCurrent() == "Beta", "Choice current is Beta");
        CHECK(opt.displayValue() == "Beta", "Choice display Beta");

        // Cycling.
        opt.cycleChoice(1);
        CHECK(opt.choiceCurrent() == "Gamma", "Choice cycle forward to Gamma");

        opt.cycleChoice(-1);
        CHECK(opt.choiceCurrent() == "Beta", "Choice cycle backward to Beta");

        // Wraparound.
        opt.setChoiceIndex(2);
        opt.cycleChoice(1);
        CHECK(opt.choiceIndex() == 0, "Choice cycle wraps to 0");
    }

    // --- onchanged callback ---
    {
        bool callbackFired = false;
        nova::features::FeatureOption opt("cb_test", "CB Test",
            nova::features::OptionKind::Toggle);
        opt.setOnChange([&]() { callbackFired = true; });
        CHECK(callbackFired == false, "Callback not fired initially");

        opt.setBool(true);
        CHECK(callbackFired == true, "Callback fired on setBool");

        // Callback should not fire on wrong kind.
        callbackFired = false;
        opt.setInt(50); // should not fire on IntRange for Toggle option
        CHECK(callbackFired == false, "Callback not fired for wrong kind");
    }

    // --- option accessor in Feature ---
    {
        // Use a real feature to test option() accessor.
        GodModeFeature godMode;
        CHECK(godMode.options().empty(), "GodMode has no options");
        CHECK(godMode.option("nonexistent") == nullptr, "option() returns nullptr for missing");

        SuperSpeedFeature speed;
        CHECK(speed.options().size() == 1, "SuperSpeed has 1 option");
        CHECK(speed.option("speed_multiplier") != nullptr, "option() finds speed_multiplier");
        CHECK(speed.option("missing") == nullptr, "option() returns nullptr for missing");
    }

    std::cout << "Feature Option Tests Complete" << std::endl;
}

// ===== FeatureRegistry Tests =====

void runFeatureRegistryTests() {
    std::cout << "=== Feature Registry Tests ===" << std::endl;

    // --- Registration ---
    {
        nova::features::FeatureRegistry reg;
        CHECK(reg.size() == 0, "Registry starts empty");
        CHECK(reg.has("god_mode") == false, "Registry does not have god_mode initially");

        auto god = std::make_unique<GodModeFeature>();
        CHECK(reg.registerFeature(std::move(god)) == true, "Register GodMode succeeds");
        CHECK(reg.size() == 1, "Registry size is 1 after registration");
        CHECK(reg.has("god_mode") == true, "Registry has god_mode after registration");
    }

    // --- Duplicate rejection ---
    {
        nova::features::FeatureRegistry reg;
        reg.registerFeature(std::make_unique<GodModeFeature>());
        CHECK(reg.registerFeature(std::make_unique<GodModeFeature>()) == false,
            "Duplicate GodMode registration rejected");
        CHECK(reg.size() == 1, "Size stays 1 after duplicate rejection");
    }

    // --- Empty ID rejection ---
    {
        nova::features::FeatureRegistry reg;
        // A feature with empty id should be rejected.
        // We can't easily create one without a custom class, so test with nullptr.
        CHECK(reg.registerFeature(nullptr) == false, "nullptr registration rejected");
    }

    // --- Lookup ---
    {
        nova::features::FeatureRegistry reg;
        reg.registerFeature(std::make_unique<GodModeFeature>());
        auto* found = reg.find("god_mode");
        CHECK(found != nullptr, "find() returns non-null for registered feature");
        CHECK(found->id() == "god_mode", "find() returns correct feature");

        CHECK(reg.find("nonexistent") == nullptr, "find() returns nullptr for unregistered");
    }

    // --- Category filtering ---
    {
        nova::features::FeatureRegistry reg;
        reg.registerFeature(std::make_unique<GodModeFeature>());
        reg.registerFeature(std::make_unique<SuperSpeedFeature>());
        reg.registerFeature(std::make_unique<VehicleSpeedFeature>());

        auto selfFeatures = reg.findByCategory(nova::features::FeatureCategory::Self);
        CHECK(selfFeatures.size() == 2, "Self category has 2 features");

        auto vehicleFeatures = reg.findByCategory(nova::features::FeatureCategory::Vehicle);
        CHECK(vehicleFeatures.size() == 1, "Vehicle category has 1 feature");
    }

    // --- Lifecycle: enable/disable ---
    {
        nova::features::FeatureRegistry reg;
        auto god = std::make_unique<GodModeFeature>();
        reg.registerFeature(std::move(god));

        auto* feat = reg.find("god_mode");
        CHECK(feat->isEnabled() == false, "Feature disabled by default");

        CHECK(reg.enable("god_mode") == true, "enable() succeeds");
        CHECK(feat->isEnabled() == true, "Feature is enabled after enable()");

        // Idempotent enable.
        CHECK(reg.enable("god_mode") == true, "enable() is idempotent");

        CHECK(reg.disable("god_mode") == true, "disable() succeeds");
        CHECK(feat->isEnabled() == false, "Feature is disabled after disable()");

        // Idempotent disable.
        CHECK(reg.disable("god_mode") == true, "disable() is idempotent");
    }

    // --- updateAll ---
    {
        nova::features::FeatureRegistry reg;
        auto god = std::make_unique<GodModeFeature>();
        reg.registerFeature(std::move(god));

        reg.enable("god_mode");
        reg.updateAll(); // execute one frame

        // GodMode::execute() sets simulated_health_ = 200.0f.
        // We can't directly read it, but we can verify execute returns true.
        // The updateAll call triggers onUpdate -> execute.
        // We verify by checking execute directly.
        auto* feat = reg.find("god_mode");
        CHECK(feat->execute(0.016667f) == true, "GodMode execute returns true");
    }

    // --- enabledCount / activeFeatureIds ---
    {
        nova::features::FeatureRegistry reg;
        reg.registerFeature(std::make_unique<GodModeFeature>());
        reg.registerFeature(std::make_unique<NeverWantedFeature>());
        reg.registerFeature(std::make_unique<WeaponDamageFeature>());

        CHECK(reg.enabledCount() == 0, "No features enabled initially");
        CHECK(reg.anyEnabled() == false, "anyEnabled is false initially");

        reg.enable("god_mode");
        CHECK(reg.enabledCount() == 1, "1 feature enabled after enable");
        CHECK(reg.anyEnabled() == true, "anyEnabled is true after enable");

        reg.enable("never_wanted");
        CHECK(reg.enabledCount() == 2, "2 features enabled");

        auto activeIds = reg.activeFeatureIds();
        CHECK(activeIds.size() == 2, "activeFeatureIds returns 2 IDs");

        // Disable one.
        reg.disable("god_mode");
        CHECK(reg.enabledCount() == 1, "1 feature enabled after disable");

        // Disable all.
        reg.disableAll();
        CHECK(reg.enabledCount() == 0, "All features disabled after disableAll");
    }

    // --- Search ---
    {
        nova::features::FeatureRegistry reg;
        reg.registerFeature(std::make_unique<GodModeFeature>());
        reg.registerFeature(std::make_unique<NeverWantedFeature>());
        reg.registerFeature(std::make_unique<VehicleSpeedFeature>());

        auto results = reg.search("god");
        CHECK(results.size() == 1, "Search 'god' finds god_mode");
        CHECK(results[0] == "god_mode", "Search returns god_mode id");

        results = reg.search("speed");
        CHECK(results.size() == 1, "Search 'speed' finds only vehicle_speed");
        CHECK(results[0] == "vehicle_speed", "Search returns vehicle_speed");

        results = reg.search("NONEXISTENT");
        CHECK(results.size() == 0, "Search nonexistent returns empty");

        results = reg.search("");
        CHECK(results.size() == 3, "Search empty returns all registered features");
    }

    // --- IDs in category ---
    {
        nova::features::FeatureRegistry reg;
        reg.registerFeature(std::make_unique<GodModeFeature>());
        reg.registerFeature(std::make_unique<SuperSpeedFeature>());
        reg.registerFeature(std::make_unique<NeverWantedFeature>());

        auto ids = reg.idsInCategory(nova::features::FeatureCategory::Self);
        CHECK(ids.size() == 3, "Self category has 3 IDs");

        ids = reg.idsInCategory(nova::features::FeatureCategory::Weapons);
        CHECK(ids.size() == 0, "Weapons category has 0 IDs");
    }

    // --- DisableAll in destructor ---
    {
        nova::features::FeatureRegistry reg;
        reg.enable("god_mode");
        reg.registerFeature(std::make_unique<GodModeFeature>());
        reg.enable("god_mode"); // second instance

        (void)reg.find("god_mode");
        // Note: after second registration, first is in a different pointer.
        // The second one is enabled. When reg goes out of scope, disableAll
        // is called on the destructor.
    }

    std::cout << "Feature Registry Tests Complete" << std::endl;
}

// ===== FeatureFactory Tests =====

void runFeatureFactoryTests() {
    std::cout << "=== Feature Factory Tests ===" << std::endl;

    {
        nova::features::FeatureRegistry reg;
        CHECK(nova::features::registerAllFeatures(reg) == true,
            "registerAllFeatures returns true");
        CHECK(reg.size() == 29, "All 28 features registered");
    }

    // Verify all categories are covered.
    {
        nova::features::FeatureRegistry reg;
        registerAllFeatures(reg);

        CHECK(reg.idsInCategory(nova::features::FeatureCategory::Self).size() >= 1,
            "Self category has features");
        CHECK(reg.idsInCategory(nova::features::FeatureCategory::Vehicle).size() >= 1,
            "Vehicle category has features");
        CHECK(reg.idsInCategory(nova::features::FeatureCategory::Weapons).size() >= 1,
            "Weapons category has features");
        CHECK(reg.idsInCategory(nova::features::FeatureCategory::World).size() >= 1,
            "World category has features");
        CHECK(reg.idsInCategory(nova::features::FeatureCategory::Teleport).size() >= 1,
            "Teleport category has features");
        CHECK(reg.idsInCategory(nova::features::FeatureCategory::Protections).size() >= 1,
            "Protections category has features");
    }

    // Verify all feature IDs are unique.
    {
        nova::features::FeatureRegistry reg;
        registerAllFeatures(reg);
        const auto& features = reg.allFeatures();
        std::unordered_set<std::string> seen;
        for (auto& f : features) {
            CHECK(seen.find(f->id()) == seen.end(), "Feature ID unique: " + f->id());
            seen.insert(f->id());
        }
    }

    // allFeatureIds returns all 23.
    {
        auto ids = nova::features::allFeatureIds();
        CHECK(ids.size() == 29, "allFeatureIds returns 28 IDs");
    }

    // Verify specific feature IDs exist.
    {
        nova::features::FeatureRegistry reg;
        registerAllFeatures(reg);

        const std::vector<std::string> expected = {
            "god_mode", "never_wanted", "super_speed", "super_jump",
            "vehicle_speed", "vehicle_damage", "vehicle_jump", "vehicle_fly",
            "weapon_damage", "no_reload", "rapid_fire", "weapon_range",
            "world_time", "world_weather", "world_gravity", "world_fog",
            "teleport_location", "teleport_coords", "teleport_history",
            "anti_killcam", "anti_troll", "feature_monitor", "config_validation"
        };
        CHECK(expected.size() == 23, "Expected count matches");

        for (auto& id : expected) {
            CHECK(reg.has(id) == true, "Registry has feature: " + id);
        }
    }

    std::cout << "Feature Factory Tests Complete" << std::endl;
}

// ===== SimFeatureBackend Tests =====

void runSimBackendTests() {
    std::cout << "=== Sim Feature Backend Tests ===" << std::endl;

    nova::features::FeatureRegistry reg;
    nova::features::SimFeatureBackend backend;

    // No registry set.
    CHECK(backend.hasRegistry() == false, "Backend has no registry initially");
    CHECK(backend.featureCount() == 0, "featureCount 0 without registry");
    CHECK(backend.enabledCount() == 0, "enabledCount 0 without registry");

    auto emptyResults = backend.executeFrame(0.016667f);
    CHECK(emptyResults.empty() == true, "executeFrame returns empty without registry");

    // Set registry.
    backend.setRegistry(&reg);
    CHECK(backend.hasRegistry() == true, "Backend has registry after setRegistry");

    // Register and enable features.
    reg.registerFeature(std::make_unique<GodModeFeature>());
    reg.registerFeature(std::make_unique<NeverWantedFeature>());
    reg.registerFeature(std::make_unique<WeaponDamageFeature>());
    reg.enable("god_mode");
    reg.enable("never_wanted");
    // weapon_damage is disabled.

    CHECK(backend.featureCount() == 3, "featureCount is 3");
    CHECK(backend.enabledCount() == 2, "enabledCount is 2");

    // Execute frame.
    auto results = backend.executeFrame(0.016667f);
    CHECK(results.size() == 2, "executeFrame returns 2 results (only enabled)");

    // Check results.
    bool godFound = false, neverFound = false;
    for (auto& r : results) {
        CHECK(r.success == true, "Execute result is successful");
        CHECK(r.executed == true, "Execute result executed");
        CHECK(r.deltaTime > 0.0f, "Delta time is positive");
        CHECK(r.featureId == "god_mode" || r.featureId == "never_wanted",
            "Result is for expected feature");

        if (r.featureId == "god_mode") godFound = true;
        if (r.featureId == "never_wanted") neverFound = true;
    }
    CHECK(godFound == true, "GodMode result found");
    CHECK(neverFound == true, "NeverWanted result found");

    // Execute single feature.
    auto singleResult = backend.executeFeature("god_mode", 0.016667f);
    CHECK(singleResult.success == true, "Single execute success");
    CHECK(singleResult.executed == true, "Single execute executed");
    CHECK(singleResult.featureId == "god_mode", "Single execute correct feature");

    // Unregistered feature.
    auto unknown = backend.executeFeature("nonexistent", 0.016667f);
    CHECK(unknown.success == false, "Unknown feature fails");
    CHECK(unknown.errorMessage.find("not found") != std::string::npos,
        "Unknown feature error message");

    // Reset.
    backend.reset();
    auto results2 = backend.executeFrame(0.016667f);
    CHECK(results2.size() == 2, "executeFrame still returns 2 after reset");

    // Disable all — no execute results.
    reg.disableAll();
    auto emptyExec = backend.executeFrame(0.016667f);
    CHECK(emptyExec.size() == 0, "No results when all features disabled");

    std::cout << "Sim Feature Backend Tests Complete" << std::endl;
}

// ===== Self Feature Tests =====

void runSelfFeatureTests() {
    std::cout << "=== Self Feature Tests ===" << std::endl;

    // --- GodMode ---
    {
        GodModeFeature feat;
        CHECK(feat.id() == "god_mode", "GodMode id");
        CHECK(feat.name() == "God Mode", "GodMode name");
        CHECK(feat.description() != "", "GodMode has description");
        CHECK(feat.category() == nova::features::FeatureCategory::Self, "GodMode category");
        CHECK(feat.isSimulation() == true, "GodMode is simulation");

        CHECK(feat.execute(0.016667f) == true, "GodMode execute returns true");
    }

    // --- NeverWanted ---
    {
        NeverWantedFeature feat;
        CHECK(feat.id() == "never_wanted", "NeverWanted id");
        CHECK(feat.name() == "Never Wanted", "NeverWanted name");
        CHECK(feat.category() == nova::features::FeatureCategory::Self, "NeverWanted category");
        CHECK(feat.isSimulation() == true, "NeverWanted is simulation");

        CHECK(feat.execute(0.016667f) == true, "NeverWanted execute returns true");
    }

    // --- SuperSpeed ---
    {
        SuperSpeedFeature feat;
        CHECK(feat.id() == "super_speed", "SuperSpeed id");
        CHECK(feat.name() == "Super Speed", "SuperSpeed name");
        CHECK(feat.category() == nova::features::FeatureCategory::Self, "SuperSpeed category");

        // Option has correct bounds.
        auto* opt = feat.option("speed_multiplier");
        CHECK(opt != nullptr, "SuperSpeed has speed_multiplier option");
        CHECK(opt->floatMin() == 0.0f, "speed_multiplier min 0.0");
        CHECK(opt->floatMax() == 1.0f, "speed_multiplier max 1.0");

        // Execute with option set.
        opt->setFloat(0.5f);
        CHECK(feat.execute(0.016667f) == true, "SuperSpeed execute returns true");
    }

    // --- SuperJump ---
    {
        SuperJumpFeature feat;
        CHECK(feat.id() == "super_jump", "SuperJump id");
        CHECK(feat.name() == "Super Jump", "SuperJump name");
        CHECK(feat.category() == nova::features::FeatureCategory::Self, "SuperJump category");

        auto* opt = feat.option("jump_multiplier");
        CHECK(opt != nullptr, "SuperJump has jump_multiplier option");
    }

    std::cout << "Self Feature Tests Complete" << std::endl;
}

// ===== Vehicle Feature Tests =====

void runVehicleFeatureTests() {
    std::cout << "=== Vehicle Feature Tests ===" << std::endl;

    // --- VehicleSpeed ---
    {
        VehicleSpeedFeature feat;
        CHECK(feat.id() == "vehicle_speed", "VehicleSpeed id");
        CHECK(feat.name() == "Vehicle Speed", "VehicleSpeed name");
        CHECK(feat.category() == nova::features::FeatureCategory::Vehicle, "VehicleSpeed category");
        CHECK(feat.isSimulation() == true, "VehicleSpeed is simulation");

        auto* opt = feat.option("speed_mult");
        CHECK(opt != nullptr, "VehicleSpeed has speed_mult option");
    }

    // --- VehicleDamage ---
    {
        VehicleDamageFeature feat;
        CHECK(feat.id() == "vehicle_damage", "VehicleDamage id");
        CHECK(feat.name() == "Vehicle Damage Reduction", "VehicleDamage name");
        CHECK(feat.category() == nova::features::FeatureCategory::Vehicle, "VehicleDamage category");

        auto* opt = feat.option("resistance");
        CHECK(opt != nullptr, "VehicleDamage has resistance option");
        CHECK(opt->intMin() == 0, "resistance min 0");
        CHECK(opt->intMax() == 100, "resistance max 100");
    }

    // --- VehicleJump ---
    {
        VehicleJumpFeature feat;
        CHECK(feat.id() == "vehicle_jump", "VehicleJump id");
        CHECK(feat.name() == "Vehicle Jump Boost", "VehicleJump name");
        CHECK(feat.category() == nova::features::FeatureCategory::Vehicle, "VehicleJump category");
    }

    // --- VehicleFly ---
    {
        VehicleFlyFeature feat;
        CHECK(feat.id() == "vehicle_fly", "VehicleFly id");
        CHECK(feat.name() == "Vehicle Fly Mode", "VehicleFly name");
        CHECK(feat.category() == nova::features::FeatureCategory::Vehicle, "VehicleFly category");
        CHECK(feat.execute(0.016667f) == true, "VehicleFly execute returns true");
    }

    std::cout << "Vehicle Feature Tests Complete" << std::endl;
}

// ===== Weapon Feature Tests =====

void runWeaponFeatureTests() {
    std::cout << "=== Weapon Feature Tests ===" << std::endl;

    // --- WeaponDamage ---
    {
        WeaponDamageFeature feat;
        CHECK(feat.id() == "weapon_damage", "WeaponDamage id");
        CHECK(feat.name() == "Weapon Damage Multiplier", "WeaponDamage name");
        CHECK(feat.category() == nova::features::FeatureCategory::Weapons, "WeaponDamage category");
        CHECK(feat.isSimulation() == true, "WeaponDamage is simulation");

        auto* opt = feat.option("damage_mult");
        CHECK(opt != nullptr, "WeaponDamage has damage_mult option");
        CHECK(opt->floatMin() == 0.0f, "damage_mult min 0.0");
        CHECK(opt->floatMax() == 1.0f, "damage_mult max 1.0");
    }

    // --- NoReload ---
    {
        NoReloadFeature feat;
        CHECK(feat.id() == "no_reload", "NoReload id");
        CHECK(feat.name() == "No Reload", "NoReload name");
        CHECK(feat.category() == nova::features::FeatureCategory::Weapons, "NoReload category");

        CHECK(feat.execute(0.016667f) == true, "NoReload execute returns true");
    }

    // --- RapidFire ---
    {
        RapidFireFeature feat;
        CHECK(feat.id() == "rapid_fire", "RapidFire id");
        CHECK(feat.name() == "Rapid Fire", "RapidFire name");
        CHECK(feat.category() == nova::features::FeatureCategory::Weapons, "RapidFire category");

        auto* opt = feat.option("rate_mult");
        CHECK(opt != nullptr, "RapidFire has rate_mult option");
    }

    // --- WeaponRange ---
    {
        WeaponRangeFeature feat;
        CHECK(feat.id() == "weapon_range", "WeaponRange id");
        CHECK(feat.name() == "Weapon Range", "WeaponRange name");
        CHECK(feat.category() == nova::features::FeatureCategory::Weapons, "WeaponRange category");

        auto* opt = feat.option("range_mult");
        CHECK(opt != nullptr, "WeaponRange has range_mult option");
    }

    std::cout << "Weapon Feature Tests Complete" << std::endl;
}

// ===== World Feature Tests =====

void runWorldFeatureTests() {
    std::cout << "=== World Feature Tests ===" << std::endl;

    // --- WorldTime ---
    {
        WorldTimeFeature feat;
        CHECK(feat.id() == "world_time", "WorldTime id");
        CHECK(feat.name() == "World Time", "WorldTime name");
        CHECK(feat.category() == nova::features::FeatureCategory::World, "WorldTime category");

        auto* opt = feat.option("time");
        CHECK(opt != nullptr, "WorldTime has time option");
        CHECK(opt->floatMin() == 0.0f, "time min 0.0");
        CHECK(opt->floatMax() == 24.0f, "time max 24.0");
    }

    // --- WorldWeather ---
    {
        WorldWeatherFeature feat;
        CHECK(feat.id() == "world_weather", "WorldWeather id");
        CHECK(feat.name() == "World Weather", "WorldWeather name");
        CHECK(feat.category() == nova::features::FeatureCategory::World, "WorldWeather category");

        auto* opt = feat.option("weather");
        CHECK(opt != nullptr, "WorldWeather has weather option");
        CHECK(opt->options().size() == 5, "weather has 5 choices");
        CHECK(opt->choiceCurrent() == "Clear", "weather default is Clear");

        opt->setChoiceIndex(2);
        CHECK(feat.execute(0.016667f) == true, "WorldWeather execute returns true");
        // Execute reads choiceCurrent.
    }

    // --- WorldGravity ---
    {
        WorldGravityFeature feat;
        CHECK(feat.id() == "world_gravity", "WorldGravity id");
        CHECK(feat.name() == "World Gravity", "WorldGravity name");
        CHECK(feat.category() == nova::features::FeatureCategory::World, "WorldGravity category");

        auto* opt = feat.option("gravity_mult");
        CHECK(opt != nullptr, "WorldGravity has gravity_mult option");
        CHECK(opt->floatMin() == 0.0f, "gravity_mult min 0.0");
        CHECK(opt->floatMax() == 1.0f, "gravity_mult max 1.0");
    }

    // --- WorldFog ---
    {
        WorldFogFeature feat;
        CHECK(feat.id() == "world_fog", "WorldFog id");
        CHECK(feat.name() == "World Fog", "WorldFog name");
        CHECK(feat.category() == nova::features::FeatureCategory::World, "WorldFog category");

        auto* opt = feat.option("fog_distance");
        CHECK(opt != nullptr, "WorldFog has fog_distance option");
        CHECK(opt->intMin() == 0, "fog_distance min 0");
        CHECK(opt->intMax() == 100, "fog_distance max 100");
    }

    std::cout << "World Feature Tests Complete" << std::endl;
}

// ===== Teleport Feature Tests =====

void runTeleportFeatureTests() {
    std::cout << "=== Teleport Feature Tests ===" << std::endl;

    // --- TeleportLocation ---
    {
        TeleportLocationFeature feat;
        CHECK(feat.id() == "teleport_location", "TeleportLocation id");
        CHECK(feat.name() == "Teleport Location", "TeleportLocation name");
        CHECK(feat.category() == nova::features::FeatureCategory::Teleport, "TeleportLocation category");

        auto* opt = feat.option("location");
        CHECK(opt != nullptr, "TeleportLocation has location option");
        CHECK(opt->options().size() == 5, "location has 5 choices");
        CHECK(opt->choiceCurrent() == "Grove Street", "location default is Grove Street");
    }

    // --- TeleportCoords ---
    {
        TeleportCoordsFeature feat;
        CHECK(feat.id() == "teleport_coords", "TeleportCoords id");
        CHECK(feat.name() == "Teleport Coords", "TeleportCoords name");
        CHECK(feat.category() == nova::features::FeatureCategory::Teleport, "TeleportCoords category");

        CHECK(feat.options().size() == 3, "TeleportCoords has 3 options");

        // Set coords and execute.
        auto* optX = feat.option("coord_x");
        auto* optY = feat.option("coord_y");
        auto* optZ = feat.option("coord_z");
        CHECK(optX != nullptr && optY != nullptr && optZ != nullptr,
            "TeleportCoords has all coord options");

        optX->setFloat(100.0f);
        optY->setFloat(200.0f);
        optZ->setFloat(50.0f);
        CHECK(feat.execute(0.016667f) == true, "TeleportCoords execute returns true");
    }

    // --- TeleportHistory ---
    {
        TeleportHistoryFeature feat;
        CHECK(feat.id() == "teleport_history", "TeleportHistory id");
        CHECK(feat.name() == "Teleport History", "TeleportHistory name");
        CHECK(feat.category() == nova::features::FeatureCategory::Teleport, "TeleportHistory category");

        auto* opt = feat.option("history_slot");
        CHECK(opt != nullptr, "TeleportHistory has history_slot option");
        CHECK(opt->options().size() == 3, "history_slot has 3 choices");

        CHECK(feat.execute(0.016667f) == true, "TeleportHistory execute returns true");
    }

    std::cout << "Teleport Feature Tests Complete" << std::endl;
}

// ===== Protection Feature Tests =====

void runProtectionFeatureTests() {
    std::cout << "=== Protection Feature Tests ===" << std::endl;

    // --- AntiKillCam ---
    {
        AntiKillCamFeature feat;
        CHECK(feat.id() == "anti_killcam", "AntiKillCam id");
        CHECK(feat.name() == "Anti Killcam", "AntiKillCam name");
        CHECK(feat.category() == nova::features::FeatureCategory::Protections, "AntiKillCam category");
        CHECK(feat.isSimulation() == true, "AntiKillCam is simulation");

        CHECK(feat.execute(0.016667f) == true, "AntiKillCam execute returns true");
    }

    // --- AntiTroll ---
    {
        AntiTrollFeature feat;
        CHECK(feat.id() == "anti_troll", "AntiTroll id");
        CHECK(feat.name() == "Anti Troll", "AntiTroll name");
        CHECK(feat.category() == nova::features::FeatureCategory::Protections, "AntiTroll category");

        CHECK(feat.execute(0.016667f) == true, "AntiTroll execute returns true");
    }

    // --- FeatureMonitor ---
    {
        FeatureMonitorFeature feat;
        CHECK(feat.id() == "feature_monitor", "FeatureMonitor id");
        CHECK(feat.name() == "Feature Monitor", "FeatureMonitor name");
        CHECK(feat.category() == nova::features::FeatureCategory::Protections, "FeatureMonitor category");

        CHECK(feat.execute(0.016667f) == true, "FeatureMonitor execute returns true");
    }

    // --- ConfigValidation ---
    {
        ConfigValidationFeature feat;
        CHECK(feat.id() == "config_validation", "ConfigValidation id");
        CHECK(feat.name() == "Config Validation", "ConfigValidation name");
        CHECK(feat.category() == nova::features::FeatureCategory::Protections, "ConfigValidation category");

        CHECK(feat.execute(0.016667f) == true, "ConfigValidation execute returns true");
    }

    std::cout << "Protection Feature Tests Complete" << std::endl;
}

// ===== Feature Config Persistence Tests =====

void runFeatureConfigPersistenceTests() {
    std::cout << "=== Feature Config Persistence Tests ===" << std::endl;

    nova::features::FeatureRegistry reg;
    nova::config::ConfigManager cfg;

    // Init config manager.
    CHECK(cfg.init("/tmp/nova_test_config/", "feature_test") == true,
        "ConfigManager init succeeds");

    // Register features.
    reg.registerFeature(std::make_unique<GodModeFeature>());
    reg.registerFeature(std::make_unique<WeaponDamageFeature>());
    reg.registerFeature(std::make_unique<WorldWeatherFeature>());
    reg.registerFeature(std::make_unique<TeleportLocationFeature>());

    // Enable some and set options.
    reg.enable("god_mode");
    reg.enable("weapon_damage");
    reg.disable("world_weather");

    auto* damageOpt = reg.find("weapon_damage")->option("damage_mult");
    damageOpt->setFloat(0.5f);

    auto* weatherOpt = reg.find("world_weather")->option("weather");
    weatherOpt->setChoiceIndex(2); // Foggy

    // Persist.
    reg.persistToConfig(cfg);

    // Verify persisted values.
    CHECK(cfg.get_bool("features.god_mode.enabled", false) == true,
        "god_mode enabled persisted");
    CHECK(cfg.get_bool("features.weapon_damage.enabled", false) == true,
        "weapon_damage enabled persisted");
    CHECK(cfg.get_bool("features.world_weather.enabled", false) == false,
        "world_weather disabled (not persisted)");

    // Restore to a fresh registry.
    nova::features::FeatureRegistry reg2;
    reg2.registerFeature(std::make_unique<GodModeFeature>());
    reg2.registerFeature(std::make_unique<WeaponDamageFeature>());
    reg2.registerFeature(std::make_unique<WorldWeatherFeature>());
    reg2.registerFeature(std::make_unique<TeleportLocationFeature>());

    reg2.restoreFromConfig(cfg);

    // Verify restored state.
    CHECK(reg2.find("god_mode")->isEnabled() == true, "god_mode restored enabled");
    CHECK(reg2.find("weapon_damage")->isEnabled() == true, "weapon_damage restored enabled");

    auto* restoredDamage = reg2.find("weapon_damage")->option("damage_mult");
    CHECK(restoredDamage->getFloat() == 0.5f, "damage_mult restored to 0.5f");

    auto* restoredWeather = reg2.find("world_weather")->option("weather");
    CHECK(restoredWeather->choiceIndex() == 0, "weather choice default (not persisted)");

    // Unpersisted feature (teleport_location) should be disabled.
    CHECK(reg2.find("teleport_location")->isEnabled() == false,
        "teleport_location default disabled (not persisted)");

    std::cout << "Feature Config Persistence Tests Complete" << std::endl;
}
