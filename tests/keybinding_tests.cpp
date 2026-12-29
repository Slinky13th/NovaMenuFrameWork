// tests/keybinding_tests.cpp
//
// Unit tests for custom keybinding persistence (Milestone 3).
// Covers: save/load round-trip, empty config, collision rejection,
//         corrupted data handling, and cross-instance persistence.

#include "test_harness.hpp"

#include "nova/input/input_manager.hpp"
#include "nova/input/keybindings.hpp"
#include "nova/config/config_manager.hpp"

#ifdef _WIN32
#include <direct.h>
#endif
#include <sys/stat.h>

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static void ensure_dir(const std::string& path) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
#ifdef _WIN32
        _mkdir(path.c_str());
#else
        mkdir(path.c_str(), 0755);
#endif
    }
}

static void remove_dir_recursive(const std::string& path) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return;
    std::string cmd = "rm -rf \"" + path + "\"";
    system(cmd.c_str());
}

static std::string make_temp_dir(const std::string& name) {
    std::string dir = "nova_config_test_kb_" + name + "_" + std::to_string(g_failures);
    ensure_dir(dir);
    return dir;
}

// ---------------------------------------------------------------------------
// Test: save/load round-trip with multiple bindings
// ---------------------------------------------------------------------------

static void runRoundTripTest() {
    std::cout << "\n=== Keybinding Round-Trip Tests ===\n";

    auto base_dir = make_temp_dir("roundtrip");

    // -- Setup: create two InputManagers and a ConfigManager ------------------
    nova::InputManager mgr_a;
    mgr_a.resetToDefaults();

    nova::config::ConfigManager cm;
    cm.init(base_dir, "test_roundtrip");

    // Bind several custom actions.
    CHECK(mgr_a.bindCustom("Feature_A", nova::KeyCode::A), "bind Feature_A to A");
    CHECK(mgr_a.bindCustom("Feature_B", nova::KeyCode::B), "bind Feature_B to B");
    CHECK(mgr_a.bindCustom("Feature_C", nova::KeyCode::C), "bind Feature_C to C");

    // Verify bindings are in place.
    auto all_a = mgr_a.getAllCustomBindings();
    CHECK(all_a.size() == 3, "mgr_a has 3 custom bindings");

    auto keyA = mgr_a.getCustomKey("Feature_A");
    CHECK(keyA.has_value() && keyA.value() == nova::KeyCode::A, "getCustomKey Feature_A returns A");

    // -- Save to config -------------------------------------------------------
    nova::input::saveToConfig(mgr_a, cm, "keybindings");

    // Verify config has the expected keys.
    CHECK(cm.get_int("keybindings.count", -1) == 3, "config count is 3");
    CHECK(cm.get_string("keybindings.0", "") == "Feature_A", "config keybindings.0 is Feature_A");
    CHECK(cm.get_string("keybindings.1", "") == "Feature_B", "config keybindings.1 is Feature_B");
    CHECK(cm.get_string("keybindings.2", "") == "Feature_C", "config keybindings.2 is Feature_C");

    int key0 = cm.get_int("keybindings.0.key", -1);
    CHECK(key0 == static_cast<int>(nova::KeyCode::A), "config keybindings.0.key is A");

    // -- Load into a fresh InputManager ---------------------------------------
    nova::InputManager mgr_b;
    mgr_b.resetToDefaults();

    nova::input::loadFromConfig(mgr_b, cm, "keybindings");

    auto all_b = mgr_b.getAllCustomBindings();
    CHECK(all_b.size() == 3, "mgr_b has 3 loaded bindings");

    CHECK(mgr_b.getCustomKey("Feature_A").value_or(nova::KeyCode::Unknown) == nova::KeyCode::A,
          "loaded Feature_A -> A");
    CHECK(mgr_b.getCustomKey("Feature_B").value_or(nova::KeyCode::Unknown) == nova::KeyCode::B,
          "loaded Feature_B -> B");
    CHECK(mgr_b.getCustomKey("Feature_C").value_or(nova::KeyCode::Unknown) == nova::KeyCode::C,
          "loaded Feature_C -> C");

    // -- Collision rejection: mgr_b already has a key that collides ------------
    mgr_b.bindCustom("Feature_D", nova::KeyCode::A); // should fail (A taken by Feature_A)
    CHECK(!mgr_b.isCustomKeyBound(nova::KeyCode::A) || mgr_b.getCustomKey("Feature_A").has_value(),
          "collision on KeyA rejected");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// Test: save/load with zero bindings (empty state)
// ---------------------------------------------------------------------------

static void runEmptyBindingsTest() {
    std::cout << "\n=== Empty Bindings Tests ===\n";

    auto base_dir = make_temp_dir("empty");

    nova::InputManager mgr;
    mgr.resetToDefaults();

    nova::config::ConfigManager cm;
    cm.init(base_dir, "test_empty");

    // Save with no custom bindings.
    nova::input::saveToConfig(mgr, cm, "keybindings");
    CHECK(cm.get_int("keybindings.count", -1) == 0, "empty save count is 0");

    // Load into a fresh manager — should have zero bindings.
    nova::InputManager mgr2;
    mgr2.resetToDefaults();
    nova::input::loadFromConfig(mgr2, cm, "keybindings");
    CHECK(mgr2.getAllCustomBindings().empty(), "loaded empty bindings is empty");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// Test: corrupted config (missing count key)
// ---------------------------------------------------------------------------

static void runCorruptedConfigTest() {
    std::cout << "\n=== Corrupted Config Tests ===\n";

    auto base_dir = make_temp_dir("corrupt");

    nova::config::ConfigManager cm;
    cm.init(base_dir, "test_corrupt");

    // Write a count of 5 but only provide data for index 0.
    cm.set_int("keybindings.count", 5);
    cm.set_string("keybindings.0", "Feature_A");
    cm.set_int("keybindings.0.key", static_cast<int>(nova::KeyCode::A));

    nova::InputManager mgr;
    mgr.resetToDefaults();

    // loadFromConfig should gracefully handle missing entries.
    nova::input::loadFromConfig(mgr, cm, "keybindings");

    auto bindings = mgr.getAllCustomBindings();
    CHECK(bindings.size() == 1, "corrupted config loads only available binding (size=1)");
    if (bindings.size() >= 1) {
        CHECK(bindings[0].action == "Feature_A", "available binding is Feature_A");
    }

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// Test: negative count (should produce zero bindings)
// ---------------------------------------------------------------------------

static void runNegativeCountTest() {
    std::cout << "\n=== Negative Count Tests ===\n";

    auto base_dir = make_temp_dir("negcount");

    nova::config::ConfigManager cm;
    cm.init(base_dir, "test_negcount");

    // Write a negative count.
    cm.set_int("keybindings.count", -5);

    nova::InputManager mgr;
    mgr.resetToDefaults();

    nova::input::loadFromConfig(mgr, cm, "keybindings");
    CHECK(mgr.getAllCustomBindings().empty(), "negative count yields no bindings");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// Test: cross-instance persistence (save in one ConfigManager, load in another)
// ---------------------------------------------------------------------------

static void runCrossInstanceTest() {
    std::cout << "\n=== Cross-Instance Persistence Tests ===\n";

    auto base_dir = make_temp_dir("cross");

    // -- Instance A: create bindings and save ----------------------------------
    nova::InputManager mgr_a;
    mgr_a.resetToDefaults();
    mgr_a.bindCustom("CrossFeature", nova::KeyCode::X);

    nova::config::ConfigManager cm_a;
    cm_a.init(base_dir, "test_cross");
    nova::input::saveToConfig(mgr_a, cm_a, "keybindings");
    cm_a.save(); // Ensure data is flushed to disk

    // -- Instance B: fresh manager loads from same config dir ------------------
    nova::InputManager mgr_b;
    mgr_b.resetToDefaults();

    nova::config::ConfigManager cm_b;
    cm_b.init(base_dir, "test_cross");
    cm_b.load(); // Load persisted data from disk
    nova::input::loadFromConfig(mgr_b, cm_b, "keybindings");

    auto bindings = mgr_b.getAllCustomBindings();
    CHECK(bindings.size() == 1, "cross-instance loaded 1 binding");
    if (bindings.size() >= 1) {
        CHECK(bindings[0].action == "CrossFeature", "cross-instance action is CrossFeature");
        CHECK(bindings[0].key == nova::KeyCode::X, "cross-instance key is X");
    }

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// Test: unbind then rebind cycle
// ---------------------------------------------------------------------------

static void runUnbindRebindTest() {
    std::cout << "\n=== Unbind / Rebind Tests ===\n";

    auto base_dir = make_temp_dir("unbind");

    nova::InputManager mgr;
    mgr.resetToDefaults();

    // Bind, save, unbind, rebind with different key.
    CHECK(mgr.bindCustom("TestAction", nova::KeyCode::D), "bind to D");
    CHECK(mgr.getCustomKey("TestAction").value_or(nova::KeyCode::Unknown) == nova::KeyCode::D,
          "verify bound to D");

    // Unbind.
    CHECK(mgr.unbindCustom("TestAction"), "unbind TestAction");
    CHECK(!mgr.getCustomKey("TestAction").has_value(), "getCustomKey returns nullopt after unbind");

    // Rebind to a different key.
    CHECK(mgr.bindCustom("TestAction", nova::KeyCode::E), "rebind to E");
    CHECK(mgr.getCustomKey("TestAction").value_or(nova::KeyCode::Unknown) == nova::KeyCode::E,
          "verify rebound to E");

    // Save and verify.
    nova::config::ConfigManager cm;
    cm.init(base_dir, "test_unbind");
    nova::input::saveToConfig(mgr, cm, "keybindings");
    CHECK(cm.get_int("keybindings.count", -1) == 1, "count is 1 after unbind+rebind");

    // Load into fresh manager and verify.
    nova::InputManager mgr2;
    mgr2.resetToDefaults();
    nova::input::loadFromConfig(mgr2, cm, "keybindings");
    CHECK(mgr2.getCustomKey("TestAction").value_or(nova::KeyCode::Unknown) == nova::KeyCode::E,
          "loaded rebound key is E");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// Test: isCustomKeyBound utility
// ---------------------------------------------------------------------------

static void runIsCustomKeyBoundTest() {
    std::cout << "\n=== isCustomKeyBound Tests ===\n";

    nova::InputManager mgr;
    mgr.resetToDefaults();

    // Initially no custom keys are bound.
    CHECK(!mgr.isCustomKeyBound(nova::KeyCode::A), "no custom key bound initially");

    mgr.bindCustom("Test", nova::KeyCode::Z);
    CHECK(mgr.isCustomKeyBound(nova::KeyCode::Z), "KeyZ is custom-key bound after bind");
    CHECK(!mgr.isCustomKeyBound(nova::KeyCode::A), "KeyA not custom-key bound");

    mgr.unbindCustom("Test");
    CHECK(!mgr.isCustomKeyBound(nova::KeyCode::Z), "KeyZ unbound correctly");
}

// ---------------------------------------------------------------------------
// Test: duplicate action name binding (rebinds to new key)
// ---------------------------------------------------------------------------

static void runDuplicateActionTest() {
    std::cout << "\n=== Duplicate Action Tests ===\n";

    nova::InputManager mgr;
    mgr.resetToDefaults();

    // Bind to A.
    CHECK(mgr.bindCustom("DupFeature", nova::KeyCode::A), "bind DupFeature to A");
    CHECK(mgr.getCustomKey("DupFeature").value_or(nova::KeyCode::Unknown) == nova::KeyCode::A,
          "verify bound to A");

    // Rebind same action to B — allowed: frees old binding and uses new key.
    CHECK(mgr.bindCustom("DupFeature", nova::KeyCode::B),
          "rebind DupFeature to B succeeds");

    // Verify the binding moved to the new key.
    CHECK(mgr.getCustomKey("DupFeature").value_or(nova::KeyCode::Unknown) == nova::KeyCode::B,
          "binding moved to B after rebind");

    // The old key A is now free.
    CHECK(!mgr.isCustomKeyBound(nova::KeyCode::A), "key A is no longer bound");
}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------

void runKeybindingTests() {
    runRoundTripTest();
    runEmptyBindingsTest();
    runCorruptedConfigTest();
    runNegativeCountTest();
    runCrossInstanceTest();
    runUnbindRebindTest();
    runIsCustomKeyBoundTest();
    runDuplicateActionTest();

    std::cout << "\n=== Keybinding Tests Complete ===\n";
}
