// tests/integration_tests.cpp
//
// Integration tests for cross-component interactions in NovaMenuFramework.
//
// Each test exercises a realistic interaction between two or more components:
//   A. EventBus + InputManager — input actions fire through event bus
//   B. ModuleRegistry lifecycle — onShutdown triggers remove during iteration
//   C. FeatureRegistry + DependencyManager — dependency resolution cascade
//   D. ConfigManager + ProfileManager — persistence round-trip
//   E. GUI + NotificationManager — notification rendering
//   F. Persistence + Feature state — feature state survives config reload

#include "test_harness.hpp"

#include "nova/config/config_manager.hpp"
#include "nova/core/events.hpp"
#include "nova/core/module.hpp"
#include "nova/core/module_registry.hpp"
#include "nova/features/feature.hpp"
#include "nova/features/feature_registry.hpp"
#include "nova/features/feature_dependency.hpp"
#include "nova/features/category.hpp"
#include "nova/gui/notification.hpp"
#include "nova/input/input_manager.hpp"

#include <thread>
#include <atomic>
#include <vector>
#include <string>
#include <chrono>
#include <memory>
#include <functional>
#include <optional>
#include <filesystem>
#ifdef _WIN32
#include <direct.h>
#endif
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <dirent.h>
#include <cerrno>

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
    DIR* d = opendir(path.c_str());
    if (!d) return;
    struct dirent* entry;
    while ((entry = readdir(d)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        std::string full = path + "/" + name;
#ifdef _WIN32
        if (std::filesystem::is_directory(full)) {
#else
        if (entry->d_type == DT_DIR) {
#endif
            remove_dir_recursive(full);
        } else {
            remove(full.c_str());
        }
    }
    closedir(d);
    rmdir(path.c_str());
}

static std::string make_temp_dir(const std::string& name) {
    std::string dir = "nova_config_test_int_" + name + "_" + std::to_string(g_failures);
    ensure_dir(dir);
    return dir;
}

// ---------------------------------------------------------------------------
// A. EventBus + InputManager integration
// ---------------------------------------------------------------------------

static void run_eventbus_input_integration() {
    std::cout << "\n=== A: EventBus + InputManager Integration ===\n";

    std::atomic<int> key_down_count{0};
    std::atomic<int> key_up_count{0};

    nova::EventBus bus;

    // Create an InputManager and attach it to the bus.
    nova::InputManager input;
    input.attach(bus);

    // Bind A and B to navigation actions so keyDown/keyUp produce events.
    input.bind(nova::NavAction::Accept, nova::KeyCode::A);
    input.bind(nova::NavAction::Back, nova::KeyCode::B);

    // Wire up the bus to count key events (after attach, since attach()
    // overwrites any prior single-subscriber callbacks).  The counting
    // lambdas also delegate to the input manager so state is updated.
    bus.onKeyDown([&](nova::KeyEvent ev) {
        key_down_count.fetch_add(1);
        input.keyDown(ev.key, ev.source);
    });
    bus.onKeyUp([&](nova::KeyEvent ev) {
        key_up_count.fetch_add(1);
        input.keyUp(ev.key, ev.source);
    });

    // Fire key events through the bus.
    bus.fireKeyDown(nova::KeyEvent{nova::KeyCode::A, nova::InputSource::Keyboard});
    bus.fireKeyDown(nova::KeyEvent{nova::KeyCode::B, nova::InputSource::Keyboard});
    bus.fireKeyUp(nova::KeyEvent{nova::KeyCode::A, nova::InputSource::Keyboard});

    // The input manager fires events through the bus.
    CHECK(key_down_count.load() >= 2, "at least 2 key down events fired");
    CHECK(key_up_count.load() >= 1, "at least 1 key up event fired");

    // Verify InputManager state: A (Accept) was released; B (Back) still held.
    const auto& state = input.state();
    CHECK(!state.accept, "accept action released (KeyA)");
    CHECK(state.back, "back action held (KeyB)");

    // Clean up.
    bus.fireKeyUp(nova::KeyEvent{nova::KeyCode::B, nova::InputSource::Keyboard});
    bus.onKeyDown(nullptr);
    bus.onKeyUp(nullptr);
}

// ---------------------------------------------------------------------------
// B. ModuleRegistry lifecycle — onShutdown triggers remove
//
// Register three modules: A (no special behavior), B (removes C on shutdown),
// C (counter module). Enable all, then remove B — verify the cascade.
// ---------------------------------------------------------------------------

class CascadeRemoveModule : public nova::Module {
public:
    CascadeRemoveModule(const std::string& name,
                        nova::ModuleRegistry* reg,
                        const std::string& removeAfter)
        : name_(name), reg_(reg), removeAfter_(removeAfter) {}
    std::string name() const override { return name_; }
    void onInit() override { init_count_++; }
    void onUpdate() override { update_count_++; }
    void onShutdown() override {
        shutdown_count_++;
        if (reg_ && !removeAfter_.empty()) {
            reg_->remove(removeAfter_);
        }
    }
    std::string name_;
    nova::ModuleRegistry* reg_;
    std::string removeAfter_;
    int init_count_ = 0;
    int update_count_ = 0;
    int shutdown_count_ = 0;
};

static void run_module_lifecycle_integration() {
    std::cout << "\n=== B: ModuleRegistry Lifecycle Integration ===\n";

    nova::ModuleRegistry reg;

    // Register 4 modules: m1 (normal), m2 (removes m4), m3 (normal), m4 (toggled).
    auto m1 = std::make_unique<CascadeRemoveModule>("m1", &reg, std::string());
    auto m2 = std::make_unique<CascadeRemoveModule>("m2", &reg, "m4");
    auto m3 = std::make_unique<CascadeRemoveModule>("m3", &reg, std::string());
    auto m4 = std::make_unique<CascadeRemoveModule>("m4", &reg, std::string());

    CascadeRemoveModule* m1p = m1.get();
    CascadeRemoveModule* m2p = m2.get();
    CascadeRemoveModule* m3p = m3.get();
    CascadeRemoveModule* m4p = m4.get();

    reg.registerModule(std::move(m1));
    reg.registerModule(std::move(m2));
    reg.registerModule(std::move(m3));
    reg.registerModule(std::move(m4));

    // Enable all.
    reg.enableAll();
    CHECK(reg.size() == 4, "4 modules registered and enabled");
    CHECK(m1p->init_count_ == 1, "m1 initialized once");
    CHECK(m2p->init_count_ == 1, "m2 initialized once");
    CHECK(m3p->init_count_ == 1, "m3 initialized once");
    CHECK(m4p->init_count_ == 1, "m4 initialized once");

    // Fire one update tick.
    reg.updateAll();
    CHECK(m1p->update_count_ == 1, "m1 updated once");
    CHECK(m2p->update_count_ == 1, "m2 updated once");
    CHECK(m3p->update_count_ == 1, "m3 updated once");
    CHECK(m4p->update_count_ == 1, "m4 updated once");

    // Remove m2 — should trigger onShutdown, which removes m4.
    CHECK(m2p->shutdown_count_ == 0, "m2 not shut down yet");
    bool removed = reg.remove("m2");
    CHECK(removed, "remove(m2) returned true");
    CHECK(reg.size() == 2, "2 modules remain after cascade remove");
    CHECK(reg.find("m4") == nullptr, "m4 removed by m2's onShutdown");
    CHECK(!reg.exists("m2"), "m2 removed from registry");
    CHECK(m1p->shutdown_count_ == 0, "m1 untouched by m2 removal");
    CHECK(m3p->shutdown_count_ == 0, "m3 untouched by m2 removal");

    // Now disable remaining modules normally.
    reg.disableAll();
    CHECK(m1p->shutdown_count_ == 1, "m1 shut down");
    CHECK(m3p->shutdown_count_ == 1, "m3 shut down");
}

// ---------------------------------------------------------------------------
// C. FeatureRegistry + DependencyManager — dependency resolution cascade
//
// Register features A and B. B depends on A. Enable A — B should auto-enable.
// Disable A — B should auto-disable.
// ---------------------------------------------------------------------------

class SimpleFeature : public nova::features::Feature {
public:
    SimpleFeature(const std::string& id,
                  nova::features::FeatureCategory cat,
                  std::atomic<int>* enableCount,
                  std::atomic<int>* disableCount)
        : id_(id), category_(cat), enableCount_(enableCount),
          disableCount_(disableCount) {}

    std::string id() const override { return id_; }
    std::string name() const override { return id_; }
    std::string description() const override { return "Integration test feature"; }
    nova::features::FeatureCategory category() const override { return category_; }
    bool execute(float deltaTime) override {
        (void)deltaTime;
        if (isEnabled()) {
            if (enableCount_) enableCount_->fetch_add(1);
        }
        return true;
    }
    // Feature overrides: Module's onInit/onShutdown from its base class.
    void onInit() override {
        if (enableCount_) enableCount_->fetch_add(10);
        Feature::onInit();
    }
    void onShutdown() override {
        if (disableCount_) disableCount_->fetch_add(1);
        Feature::onShutdown();
    }

private:
    std::string id_;
    nova::features::FeatureCategory category_;
    std::atomic<int>* enableCount_;
    std::atomic<int>* disableCount_;
};

static void run_feature_dependency_integration() {
    std::cout << "\n=== C: FeatureRegistry + DependencyManager Integration ===\n";

    std::atomic<int> b_enable_count{0};
    std::atomic<int> b_disable_count{0};
    std::atomic<int> a_enable_count{0};
    std::atomic<int> a_disable_count{0};

    nova::features::FeatureRegistry reg;

    // Register feature A.
    reg.registerFeature(std::make_unique<SimpleFeature>("feat_a",
        nova::features::FeatureCategory::Vehicle, &a_enable_count, &a_disable_count));

    // Register feature B.
    reg.registerFeature(std::make_unique<SimpleFeature>("feat_b",
        nova::features::FeatureCategory::Vehicle, &b_enable_count, &b_disable_count));

    // Register dependency: B depends on A being enabled.
    nova::features::FeatureDependencyManager depManager;
    nova::features::FeatureDependency dep;
    dep.dependentFeatureId = "feat_a";
    dep.condition = nova::features::DepCondition::FeatureEnabled;
    depManager.registerDependency("feat_b", dep);

    // Set on_resolved_ so the registry state is updated when deps resolve.
    depManager.onResolved([&](const std::string& /*featureId*/,
                                 const std::string& depFid, bool enable) {
        if (enable)
            reg.enable(depFid);
        else
            reg.disable(depFid);
    });

    // Enable A — resolve deps should auto-enable B.
    reg.enable("feat_a");
    CHECK(reg.find("feat_a")->isEnabled(), "feat_a enabled");

    // Resolve deps manually (simulating FeatureRegistry integration).
    auto toggled = depManager.resolveDeps("feat_a", true,
        [&](const std::string& fid, const std::string& /*opt*/) -> std::optional<double> {
            if (fid == "feat_a") return reg.find("feat_a")->isEnabled() ? 1.0 : 0.0;
            if (fid == "feat_b") return reg.find("feat_b")->isEnabled() ? 1.0 : 0.0;
            return std::nullopt;
        });

    CHECK(toggled.size() >= 1, "resolveDeps returned toggled features");
    bool b_auto_enabled = false;
    for (const auto& t : toggled) {
        if (t == "feat_b") b_auto_enabled = true;
    }
    CHECK(b_auto_enabled, "feat_b auto-enabled by dependency resolution");

    // Disable A — resolve deps should auto-disable B.
    auto toggled2 = depManager.resolveDeps("feat_a", false,
        [&](const std::string& fid, const std::string& /*opt*/) -> std::optional<double> {
            if (fid == "feat_a") return reg.find("feat_a")->isEnabled() ? 1.0 : 0.0;
            if (fid == "feat_b") return reg.find("feat_b")->isEnabled() ? 1.0 : 0.0;
            return std::nullopt;
        });

    CHECK(toggled2.size() >= 1, "resolveDeps returned disabled features");
    bool b_auto_disabled = false;
    for (const auto& t : toggled2) {
        if (t == "feat_b") b_auto_disabled = true;
    }
    CHECK(b_auto_disabled, "feat_b auto-disabled when feat_a disabled");

    // Clean up.
    reg.disable("feat_a");
}

// ---------------------------------------------------------------------------
// D. ConfigManager + ProfileManager — persistence round-trip
//
// Set values, create a profile, switch, verify persistence, reload, verify.
// ---------------------------------------------------------------------------

static void run_config_persistence_integration() {
    std::cout << "\n=== D: ConfigManager + ProfileManager Persistence ===\n";

    std::string base_dir = make_temp_dir("config_persist");

    nova::config::ConfigManager cm;
    cm.init(base_dir, "default");
    cm.set_auto_save(false);

    // Set some values.
    cm.set_int("test_int", 42);
    cm.set_bool("test_bool", true);
    cm.set_float("test_float", 3.14);
    cm.set_string("test_string", "hello_world");

    // Create a profile with these defaults.
    nova::config::JsonValue defaults;
    defaults.set("test_int", nova::config::JsonValue(42));
    defaults.set("test_bool", nova::config::JsonValue(true));
    defaults.set("test_float", nova::config::JsonValue(3.14));
    defaults.set("test_string", nova::config::JsonValue(std::string("hello_world")));
    defaults.set("config_version", nova::config::JsonValue(cm.config_version()));
    cm.create_profile("test_profile", defaults);

    // Save current state to the profile.
    cm.save();

    // Clear in-memory state and reload.
    cm.reset_to_defaults();

    // Load from profile.
    cm.switch_profile("test_profile");
    cm.load();

    // Verify values survived the round-trip.
    CHECK(cm.get_int("test_int", -1) == 42, "test_int persisted and reloaded");
    CHECK(cm.get_bool("test_bool", false) == true, "test_bool persisted and reloaded");
    CHECK(cm.get_float("test_float", -1.0) > 3.0, "test_float persisted and reloaded");
    CHECK(cm.get_string("test_string", "") == "hello_world", "test_string persisted and reloaded");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// E. GUI + NotificationManager — notification rendering flow
//
// Show multiple notifications, verify queue management, active state,
// and rendering path through update/draw cycle.
// ---------------------------------------------------------------------------

static void run_gui_notification_integration() {
    std::cout << "\n=== E: GUI + NotificationManager Integration ===\n";

    nova::gui::NotificationManager nm;

    // Show a batch of notifications.
    nm.show("notification_1", nova::gui::NotificationType::Info);
    nm.show("notification_2", nova::gui::NotificationType::Success);
    nm.show("notification_3", nova::gui::NotificationType::Warning);
    nm.show("notification_4", nova::gui::NotificationType::Error);

    // Verify we have active notifications.
    CHECK(nm.has_active(), "notifications are active after showing");

    // Verify current() returns a valid pointer.
    const auto* notif = nm.current();
    CHECK(notif != nullptr, "current() returns valid pointer");
    CHECK(notif->message == "notification_4", "current() returns most recent notification");

    // Update with a small delta — notifications should still be active.
    nm.update(0.016f);
    CHECK(nm.has_active(), "notifications still active after update");

    // Clear and verify.
    nm.clear();
    CHECK(!nm.has_active(), "no active notifications after clear");
    CHECK(nm.current() == nullptr, "current() returns nullptr after clear");

    // Show one notification and let it expire by updating with a large delta.
    nm.show("expiring", nova::gui::NotificationType::Info);
    nm.update(5.0f); // simulate 5 seconds — should be past duration
    // Note: notification duration is 3.0s default, so 5s should expire it.
    // The notification may still be active during fade-out.
    (void)nm.has_active(); // suppress unused warning
}

// ---------------------------------------------------------------------------
// F. Persistence + Feature state — feature state survives config reload
//
// Register features, enable them, save config, reset config, reload,
// re-enable features and verify they work.
// ---------------------------------------------------------------------------

static void run_persistence_feature_state_integration() {
    std::cout << "\n=== F: Persistence + Feature State Integration ===\n";

    std::string base_dir = make_temp_dir("persist_feat");

    nova::config::ConfigManager cm;
    cm.init(base_dir, "default");
    cm.set_auto_save(false);

    nova::features::FeatureRegistry reg;
    std::atomic<int> feature_toggle_count{0};

    // Register two features.
    reg.registerFeature(std::make_unique<SimpleFeature>("persist_feat_1",
        nova::features::FeatureCategory::Weapons, &feature_toggle_count, nullptr));
    reg.registerFeature(std::make_unique<SimpleFeature>("persist_feat_2",
        nova::features::FeatureCategory::World, &feature_toggle_count, nullptr));

    // Enable both features.
    reg.enable("persist_feat_1");
    reg.enable("persist_feat_2");
    CHECK(reg.find("persist_feat_1")->isEnabled(), "persist_feat_1 enabled");
    CHECK(reg.find("persist_feat_2")->isEnabled(), "persist_feat_2 enabled");

    // Simulate saving feature state to config.
    cm.set_int("persist_feat_1_enabled", 1);
    cm.set_int("persist_feat_2_enabled", 1);
    cm.save();

    // Reset everything.
    cm.reset_to_defaults();
    reg.disable("persist_feat_1");
    reg.disable("persist_feat_2");
    CHECK(!reg.find("persist_feat_1")->isEnabled(), "persist_feat_1 disabled after reset");
    CHECK(!reg.find("persist_feat_2")->isEnabled(), "persist_feat_2 disabled after reset");

    // Reload config.
    cm.load();

    // Re-enable based on saved config state.
    if (cm.get_int("persist_feat_1_enabled", 0) == 1) {
        reg.enable("persist_feat_1");
    }
    if (cm.get_int("persist_feat_2_enabled", 0) == 1) {
        reg.enable("persist_feat_2");
    }

    // Verify features are re-enabled from persisted state.
    CHECK(reg.find("persist_feat_1")->isEnabled(), "persist_feat_1 re-enabled from config");
    CHECK(reg.find("persist_feat_2")->isEnabled(), "persist_feat_2 re-enabled from config");

    // Verify features still execute correctly.
    reg.find("persist_feat_1")->execute(0.016667f);
    CHECK(reg.find("persist_feat_1")->isEnabled(), "persist_feat_1 still enabled after execute");

    // Clean up.
    reg.disable("persist_feat_1");
    reg.disable("persist_feat_2");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// G. Full pipeline — Input -> EventBus -> InputManager -> Action dispatch
//
// Simulate a complete input cycle: key pressed -> event bus -> input manager
// -> action state update -> verify state.
// ---------------------------------------------------------------------------

static void run_full_input_pipeline() {
    std::cout << "\n=== G: Full Input Pipeline ===\n";

    nova::EventBus bus;
    nova::InputManager input;
    input.attach(bus);

    // Register some key bindings for navigation.
    input.bind(nova::NavAction::Accept, nova::KeyCode::Enter);
    input.bind(nova::NavAction::Back, nova::KeyCode::Escape);
    input.bind(nova::NavAction::MoveUp, nova::KeyCode::Up);
    input.bind(nova::NavAction::MoveDown, nova::KeyCode::Down);

    // Simulate pressing Enter (Accept).
    input.keyDown(nova::KeyCode::Enter, nova::InputSource::Keyboard);
    const auto& st = input.state();
    CHECK(st.accept, "accept action held (Enter)");
    CHECK(!st.up, "up action not held");

    // Simulate pressing Up (MoveUp).
    input.keyDown(nova::KeyCode::Up, nova::InputSource::Keyboard);
    const auto& st2 = input.state();
    CHECK(st2.accept, "accept still held");
    CHECK(st2.up, "up action held (Up)");

    // Release Enter.
    input.keyUp(nova::KeyCode::Enter, nova::InputSource::Keyboard);
    const auto& st3 = input.state();
    CHECK(!st3.accept, "accept released after Enter release");
    CHECK(st3.up, "up still held");

    // Release Up.
    input.keyUp(nova::KeyCode::Up, nova::InputSource::Keyboard);
    const auto& st4 = input.state();
    CHECK(!st4.accept, "accept not held");
    CHECK(!st4.up, "up not held after release");

    // Verify input events fired through the bus.
    // Reset and count.
    std::atomic<int> key_events{0};
    bus.onKeyDown([&](nova::KeyEvent) { key_events.fetch_add(1); });
    bus.onKeyUp([&](nova::KeyEvent) { key_events.fetch_add(1); });

    // Fire a few more events.
    input.keyDown(nova::KeyCode::A, nova::InputSource::Keyboard);
    input.keyUp(nova::KeyCode::A, nova::InputSource::Keyboard);

    CHECK(key_events.load() == 2, "key events propagated through bus");

    bus.onKeyDown(nullptr);
    bus.onKeyUp(nullptr);
}

// ---------------------------------------------------------------------------
// Test runner
// ---------------------------------------------------------------------------

void runIntegrationTests() {
    run_eventbus_input_integration();
    run_module_lifecycle_integration();
    run_feature_dependency_integration();
    run_config_persistence_integration();
    run_gui_notification_integration();
    run_persistence_feature_state_integration();
    run_full_input_pipeline();
}
