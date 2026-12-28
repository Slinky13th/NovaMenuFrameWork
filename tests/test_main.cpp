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
void runNotificationTests();
void runGuiTests();
void runKeybindingTests();
void runGlobalSearchTests();

int main() {
    runCommandRegistryTests();
    runMenuItemTests();
    runMenuManagerTests();
    runEventBusTests();
    runLoggerTests();
    runModuleTests();
    runApplicationTests();
    runBackendTests();
    runInputTests();
    runConfigTests();
    runNotificationTests();
    runGuiTests();
    runKeybindingTests();
    runGlobalSearchTests();

    // Milestone 4: Feature system tests
    runFeatureCategoryTests();
    runFeatureOptionTests();
    runFeatureRegistryTests();
    runFeatureFactoryTests();
    runSimBackendTests();
    runSelfFeatureTests();
    runVehicleFeatureTests();
    runWeaponFeatureTests();
    runWorldFeatureTests();
    runTeleportFeatureTests();
    runProtectionFeatureTests();
    runFeatureConfigPersistenceTests();

    std::cout << "Ran " << g_checks << " checks, " << g_failures
              << " failure(s)\n";
    if (g_failures == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return 0;
    }
    std::cout << "TESTS FAILED\n";
    return 1;
}
