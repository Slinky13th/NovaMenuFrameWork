// tests/test_main.cpp
//
// Single entry point for the nova_tests executable.
// Owns the shared counter definitions (declared in test_harness.hpp)
// and runs every test group, reporting combined totals.

#include "test_harness.hpp"

#include <iostream>

// Milestone 4: Feature system tests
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
void runOnlineFeatureTests();

int g_checks = 0;
int g_failures = 0;

void runCommandRegistryTests();
void runMenuItemTests();
void runMenuManagerTests();
void runEventBusTests();
void runLoggerTests();
void runModuleTests();
void runApplicationTests();
void runBackendTests();
void runInputTests();
void runConfigTests();
void runConfigPersistenceTests();
void runNotificationTests();
void runGuiTests();
#ifdef NOVA_HAS_SDL2
void runSdlRendererTests();
#endif
void runKeybindingTests();
void runGlobalSearchTests();
void runConcurrencyRegressionTests();
void runIntegrationTests();
void runScriptQueueTests();
void runNativeRingBufferTests();
void runNativeCallBuilderTests();
void runScriptThreadHookTests();

int main() {
    std::cout << "1:CommandRegistry" << std::flush;
    runCommandRegistryTests();
    std::cout << "2:MenuItem" << std::flush;
    runMenuItemTests();
    std::cout << "3:MenuManager" << std::flush;
    runMenuManagerTests();
    std::cout << "4:EventBus" << std::flush;
    runEventBusTests();
    std::cout << "5:Logger" << std::flush;
    runLoggerTests();
    std::cout << "6:Module" << std::flush;
    runModuleTests();
    std::cout << "7:Application" << std::flush;
    runApplicationTests();
    std::cout << "8:Backend" << std::flush;
    runBackendTests();
    std::cout << "9:Input" << std::flush;
    runInputTests();
    std::cout << "10:Config" << std::flush;
    runConfigTests();
    std::cout << "11:ConfigPersistence" << std::flush;
    runConfigPersistenceTests();
    std::cout << "12:Notification" << std::flush;
    runNotificationTests();
    std::cout << "13:Gui" << std::flush;
    runGuiTests();
#ifdef NOVA_HAS_SDL2
    std::cout << "14:SDLRenderer" << std::flush;
    runSdlRendererTests();
#endif
    std::cout << "15:Keybinding" << std::flush;
    runKeybindingTests();
    std::cout << "16:GlobalSearch" << std::flush;
    runGlobalSearchTests();

    // Milestone 4: Feature system tests
    std::cout << "17:FeatureCategory" << std::flush;
    runFeatureCategoryTests();
    std::cout << "18:FeatureOption" << std::flush;
    runFeatureOptionTests();
    std::cout << "19:FeatureRegistry" << std::flush;
    runFeatureRegistryTests();
    std::cout << "20:FeatureFactory" << std::flush;
    runFeatureFactoryTests();
    std::cout << "21:SimBackend" << std::flush;
    runSimBackendTests();
    std::cout << "22:Self" << std::flush;
    runSelfFeatureTests();
    std::cout << "23:Vehicle" << std::flush;
    runVehicleFeatureTests();
    std::cout << "24:Weapon" << std::flush;
    runWeaponFeatureTests();
    std::cout << "25:World" << std::flush;
    runWorldFeatureTests();
    std::cout << "26:Teleport" << std::flush;
    runTeleportFeatureTests();
    std::cout << "27:Protection" << std::flush;
    runProtectionFeatureTests();
    std::cout << "28:FeatureConfigPersistence" << std::flush;
    runFeatureConfigPersistenceTests();
    std::cout << "29:OnlineFeatures" << std::flush;
    runOnlineFeatureTests();

    // Phase 5: Concurrency regression + integration tests
    std::cout << "30:ConcurrencyRegression" << std::flush;
    runConcurrencyRegressionTests();
    std::cout << "30:Integration" << std::flush;
    runIntegrationTests();

    // Phase 7: Script-Thread Execution Queue tests
    std::cout << "31:ScriptQueue" << std::flush;
    runScriptQueueTests();

    // Phase 7: NativeTableResolver & NativeHashVerifier tests
    void runNativeResolverTests();
    std::cout << "32:NativeResolver" << std::flush;
    runNativeResolverTests();

    // Phase 8: GTA native execution tests
    std::cout << "33:NativeRingBuffer" << std::flush;
    runNativeRingBufferTests();
    std::cout << "34:NativeCallBuilder" << std::flush;
    runNativeCallBuilderTests();
    std::cout << "35:ScriptThreadHook" << std::flush;
    runScriptThreadHookTests();
    void runOnlineLiveExecutionTests();
    std::cout << "36:OnlineLiveExec" << std::flush;
    runOnlineLiveExecutionTests();
    void runOnlineUiTests();
    std::cout << "37:OnlineUI" << std::flush;
    runOnlineUiTests();
    void runOnlineAdvancedTests();
    std::cout << "38:OnlineAdvanced" << std::flush;
    runOnlineAdvancedTests();
    void runOnlinePhase7PolishTests();
    std::cout << "39:OnlinePolish" << std::flush;
    runOnlinePhase7PolishTests();

    std::cout << "Ran " << g_checks << " checks, " << g_failures
              << " failure(s)\n";
    if (g_failures == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return 0;
    }
    std::cout << "TESTS FAILED\n";
    return 1;
}
