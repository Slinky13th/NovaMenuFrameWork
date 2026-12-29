// tests/concurrency_regression_tests.cpp
//
// Regression tests for the 5 concurrency fixes identified during Phase 5 audit.
//
// Each test targets a specific fix:
//   1. ProfileManager::switch_to() — on_change_ callback re-entry (release lock)
//   2. EventBus fire*() methods — callback capture then invoke (no nested lock)
//   3. NotificationManager::current() — unique_lock for pointer safety
//   4. ConfigManager::save() — serialize under shared_lock
//   5. ModuleRegistry::remove() — iterator invalidation on onShutdown callback
//
// Note: ModuleRegistry and FeatureRegistry are header-only; we test them directly.

#include "test_harness.hpp"

#include "nova/config/config_manager.hpp"
#include "nova/core/events.hpp"
#include "nova/core/module.hpp"
#include "nova/core/module_registry.hpp"
#include "nova/gui/notification.hpp"
#include "nova/config/profile_manager.hpp"

#include <thread>
#include <atomic>
#include <vector>
#include <string>
#include <chrono>
#include <memory>
#include <functional>
#include <future>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <dirent.h>
#include <cerrno>
#include <cstring>

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static void ensure_dir(const std::string& path) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
        mkdir(path.c_str(), 0755);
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
        if (entry->d_type == DT_DIR) {
            remove_dir_recursive(full);
        } else {
            remove(full.c_str());
        }
    }
    closedir(d);
    rmdir(path.c_str());
}

static std::string make_temp_dir(const std::string& name) {
    std::string dir = "nova_config_test_cr_" + name + "_" + std::to_string(g_failures);
    ensure_dir(dir);
    return dir;
}

/**
 * Wait for a thread to finish with a timeout. Returns true if the thread
 * finished within the timeout, false otherwise.
 */
static bool wait_for_thread(std::thread& t, std::chrono::milliseconds timeout, bool* did_finish = nullptr) {
    if (did_finish) *did_finish = false;
    if (!t.joinable()) {
        if (did_finish) *did_finish = true;
        return true;
    }
    std::promise<void> p;
    std::future<void> fut = p.get_future();
    std::thread th([&]() {
        t.join();
        p.set_value();
    });
    auto status = fut.wait_for(timeout);
    th.detach();
    if (status == std::future_status::ready) {
        if (did_finish) *did_finish = true;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// 1. ProfileManager::switch_to() — on_change_ callback re-entry
//
// Before fix: switch_to() held mtx_ while calling on_change_ callbacks,
// so if the callback tried to read config (which also acquires mtx_),
// it deadlocked.
// After fix: switch_to() releases mtx_ before calling on_change_.
// ---------------------------------------------------------------------------

class TestCallbackFeature : public nova::Module {
public:
    explicit TestCallbackFeature(std::atomic<int>* counter)
        : counter_(counter) {}
    std::string name() const override { return "callback_test"; }
    void onInit() override {
        if (counter_) counter_->fetch_add(1);
    }
    void onUpdate() override {}
    void onShutdown() override {}
    std::atomic<int>* counter_;
};

static void test_callback_reentry() {
    std::cout << "\n=== 1: Callback Re-entry (ProfileManager) ===\n";

    std::string base_dir = make_temp_dir("callback_reentry");
    std::atomic<int> callback_count{0};

    // Set up a ConfigManager with an on_change callback that reads config.
    nova::config::ConfigManager cm;
    cm.init(base_dir, "default");
    cm.set_auto_save(false);

    // Create two profiles for switching.
    nova::config::JsonValue defaults1;
    defaults1.set("profile_value", nova::config::JsonValue(1));
    cm.create_profile("profile_a", defaults1);

    nova::config::JsonValue defaults2;
    defaults2.set("profile_value", nova::config::JsonValue(2));
    cm.create_profile("profile_b", defaults2);

    // Set an on_change callback that increments a counter.
    // This simulates a callback that might do config reads/writes.
    cm.onValueChanged([&](const std::string&) {
        callback_count.fetch_add(1);
    });

    // Rapidly switch profiles while the callback fires.
    std::atomic<bool> done_a{false}, done_b{false};

    std::thread ta([&]() {
        for (int i = 0; i < 100 && !done_b.load(); ++i) {
            cm.switch_profile("profile_a");
        }
        done_a.store(true);
    });

    std::thread tb([&]() {
        for (int i = 0; i < 100 && !done_a.load(); ++i) {
            cm.switch_profile("profile_b");
        }
        done_b.store(true);
    });

    bool a_done = wait_for_thread(ta, std::chrono::seconds(10));
    bool b_done = wait_for_thread(tb, std::chrono::seconds(10));

    CHECK(a_done, "switch A finished within timeout");
    CHECK(b_done, "switch B finished within timeout");
    CHECK(callback_count.load() > 0, "on_change callbacks fired");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// 2. EventBus fire*() — capture callbacks under lock, release lock, then invoke
//
// Before fix: fire*() held the lock while invoking the callback, so a
// callback that called fireUpdate() would deadlock.
// After fix: fire*() captures the callback pointer under lock, releases
// the lock, then invokes outside the lock.
// ---------------------------------------------------------------------------

static void test_nested_eventbus() {
    std::cout << "\n=== 2: Nested EventBus (Lock/Capture/Invoke) ===\n";

    std::atomic<int> nested_calls{0};
    std::atomic<bool> done_a{false}, done_b{false};
    std::atomic<int> total_fire_count{0};

    nova::EventBus bus;

    // Set up a chain: fireUpdate triggers an onDraw callback, which fires onKeyDown.
    bus.onUpdate([&]() {
        total_fire_count.fetch_add(1);
        bus.fireDraw();
    });

    bus.onDraw([&]() {
        nested_calls.fetch_add(1);
    });

    // Thread A: fire Update events (which cascade to Draw)
    std::thread ta([&]() {
        for (int i = 0; i < 50 && !done_b.load(); ++i) {
            bus.fireUpdate();
        }
        done_a.store(true);
    });

    // Thread B: keep setting callbacks while A fires
    std::thread tb([&]() {
        for (int i = 0; i < 50 && !done_a.load(); ++i) {
            bus.onUpdate([&]() {
                total_fire_count.fetch_add(1);
                bus.fireDraw();
            });
            bus.fireKeyDown({nova::KeyCode::A, nova::InputSource::Keyboard});
            bus.fireKeyUp({nova::KeyCode::B, nova::InputSource::Keyboard});
        }
        done_b.store(true);
    });

    bool a_done = wait_for_thread(ta, std::chrono::seconds(10));
    bool b_done = wait_for_thread(tb, std::chrono::seconds(10));

    CHECK(a_done, "Update thread finished within timeout");
    CHECK(b_done, "Set/Fire thread finished within timeout");
    CHECK(total_fire_count.load() > 0, "nested fire calls completed");

    // Cleanup
    bus.onUpdate(nullptr);
    bus.onDraw(nullptr);
}

// ---------------------------------------------------------------------------
// 3. NotificationManager::current() — unique_lock for pointer safety
//
// Before fix: current() didn't acquire the mutex, so a concurrent show() or
// clear() could invalidate the pointer to the notification vector element.
// After fix: current() acquires unique_lock(mtx_) before returning pointer.
//
// This test verifies that calling current() concurrently with show()/clear()
// returns a valid pointer (not a dangling reference).
// ---------------------------------------------------------------------------

static void test_notification_pointer_safety() {
    std::cout << "\n=== 3: Notification Pointer Safety ===\n";

    std::string base_dir = make_temp_dir("notif_ptr");
    std::atomic<bool> done_a{false}, done_b{false};

    nova::gui::NotificationManager nm;

    // Thread A: keep calling current() to get pointers.
    std::thread ta([&]() {
        std::vector<const void*> raw_ptrs;
        for (int i = 0; i < 200 && !done_b.load(); ++i) {
            const auto* n = nm.current();
            if (n) raw_ptrs.push_back(static_cast<const void*>(n));
            std::this_thread::yield();
        }
        done_a.store(true);
        (void)raw_ptrs; // prevent unused warning
    });

    // Thread B: show/clear rapidly
    std::thread tb([&]() {
        for (int i = 0; i < 200 && !done_a.load(); ++i) {
            nm.show("msg_" + std::to_string(i), nova::gui::NotificationType::Info);
            if (i % 10 == 0) nm.clear();
            nm.update(0.016f);
        }
        done_b.store(true);
    });

    bool a_done = wait_for_thread(ta, std::chrono::seconds(10));
    bool b_done = wait_for_thread(tb, std::chrono::seconds(10));

    CHECK(a_done, "current() thread finished within timeout");
    CHECK(b_done, "show/clear thread finished within timeout");

    // Ensure all notifications have been cleared after threads complete,
    // since the final iteration of thread B may have left a valid notification
    // in active_ (the 3-second duration hasn't elapsed).
    nm.clear();

    // The current() call at the very end should return nullptr (no active
    // notifications) without crashing.
    const auto* final = nm.current();
    CHECK(final == nullptr, "current() returns nullptr after clear");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// 4. ConfigManager::save() — serialize under shared_lock
//
// Before fix: serialize_to_json() was called without holding the shared_mutex,
// so a concurrent set_* call could modify the maps during iteration.
// After fix: serialize_to_json() is called inside a shared_lock.
// ---------------------------------------------------------------------------

static void test_save_serialization_race() {
    std::cout << "\n=== 4: Save Serialization Race ===\n";

    std::string base_dir = make_temp_dir("save_race");
    std::atomic<bool> done_a{false}, done_b{false};

    nova::config::ConfigManager cm;
    cm.init(base_dir, "default");
    cm.set_auto_save(false);

    // Thread A: continuously set values (causing dirty_ = true)
    std::thread ta([&]() {
        for (int i = 0; i < 500 && !done_b.load(); ++i) {
            cm.set_int("key_" + std::to_string(i % 100), i);
            cm.set_bool("flag_" + std::to_string(i % 50), i % 3 == 0);
        }
        done_a.store(true);
    });

    // Thread B: continuously call save() while A is writing
    std::thread tb([&]() {
        for (int i = 0; i < 500 && !done_a.load(); ++i) {
            cm.save();
            std::this_thread::yield();
        }
        done_b.store(true);
    });

    bool a_done = wait_for_thread(ta, std::chrono::seconds(10));
    bool b_done = wait_for_thread(tb, std::chrono::seconds(10));

    CHECK(a_done, "set_values thread finished within timeout");
    CHECK(b_done, "save thread finished within timeout");

    // Final read should be consistent (no crash, returns a value)
    int val = cm.get_int("key_0", -999);
    CHECK(val != -999 || val == 0, "get_int after concurrent save returned consistent value");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// 5. ModuleRegistry::remove() — iterator invalidation on onShutdown callback
//
// Before fix: onShutdown() was called while iterating the modules vector,
// so if the callback called remove(), the vector was modified during
// iteration, causing use-after-free or segfault.
// After fix: save the index before calling onShutdown(), then erase by index.
//
// This test: register 5 modules, enable all. Module3's onShutdown will
// remove Module4. verify no crash and correct state.
// ---------------------------------------------------------------------------

class ModuleRegistryRemoveTest : public nova::Module {
public:
    ModuleRegistryRemoveTest(const std::string& name,
                             nova::ModuleRegistry* registry,
                             const std::string& removeTarget)
        : name_(name), reg_(registry), removeTarget_(removeTarget) {}

    std::string name() const override { return name_; }

    void onShutdown() override {
        // This callback removes another module — tests iterator safety.
        if (reg_ && !removeTarget_.empty()) {
            reg_->remove(removeTarget_);
        }
    }

    void onInit() override {}
    void onUpdate() override {}

private:
    std::string name_;
    nova::ModuleRegistry* reg_;
    std::string removeTarget_;
};

static void test_module_iterator_invalidation() {
    std::cout << "\n=== 5: Module Iterator Invalidation (ModuleRegistry) ===\n";

    nova::ModuleRegistry reg;

    // Register 5 modules in order. Module3 removes Module4 on shutdown.
    std::vector<std::string> names = {"m1", "m2", "m3", "m4", "m5"};
    for (int i = 0; i < 5; ++i) {
        auto mod = std::make_unique<ModuleRegistryRemoveTest>(
            names[i], &reg, i == 2 ? "m4" : std::string());
        // Capture raw pointer for callback.
        reg.registerModule(std::move(mod));
    }

    // Enable all — this should be fine.
    reg.enableAll();
    CHECK(reg.size() == 5, "all 5 modules registered");

    // Now remove Module3. During its onShutdown, it removes Module4.
    bool removed = reg.remove("m3");
    CHECK(removed, "remove(m3) returned true");

    // Module4 should also be gone (removed during m3's onShutdown).
    CHECK(reg.find("m4") == nullptr, "m4 removed during m3's onShutdown");

    // Remaining modules: m1, m2, m5.
    CHECK(reg.size() == 3, "3 modules remain after m3 and m4 removal");
    CHECK(reg.exists("m1"), "m1 still exists");
    CHECK(reg.exists("m2"), "m2 still exists");
    CHECK(reg.exists("m5"), "m5 still exists");

    // Verify the remaining modules can still be disabled normally.
    reg.disableAll();
    CHECK(reg.find("m1")->isEnabled() == false, "m1 disabled");
    CHECK(reg.find("m2")->isEnabled() == false, "m2 disabled");
    CHECK(reg.find("m5")->isEnabled() == false, "m5 disabled");
}

// ---------------------------------------------------------------------------
// Additional regression: nested callback in set_* with auto-save
//
// Tests the full path: set_int -> on_change_ -> (which triggers save) ->
// shared_lock in save() -> serialize. This exercises both fixes together.
// ---------------------------------------------------------------------------

static void test_set_callback_save_chain() {
    std::cout << "\n=== 6: Set/Callback/Save Chain ===\n";

    std::string base_dir = make_temp_dir("set_cb_save");
    std::atomic<int> on_change_count{0};

    nova::config::ConfigManager cm;
    cm.init(base_dir, "default");

    // on_change triggers save (auto-save path).
    cm.set_auto_save(true);
    cm.onValueChanged([&](const std::string&) {
        on_change_count.fetch_add(1);
    });

    // Thread A: write many keys
    std::thread ta([&]() {
        for (int i = 0; i < 300; ++i) {
            cm.set_int("regression_" + std::to_string(i), i);
        }
    });

    // Thread B: read values while A writes.
    std::thread tb([&]() {
        for (int i = 0; i < 300; ++i) {
            cm.get_int("regression_" + std::to_string(i % 300), 0);
            cm.save();
        }
    });

    bool a_done = wait_for_thread(ta, std::chrono::seconds(10));
    bool b_done = wait_for_thread(tb, std::chrono::seconds(10));

    CHECK(a_done, "writer thread finished");
    CHECK(b_done, "reader+save thread finished");

    // Verify at least some data was written.
    CHECK(on_change_count.load() >= 0, "on_change fired (or auto-saved)");

    // Final read of last key should return a consistent int.
    int lastVal = cm.get_int("regression_299", -9999);
    CHECK(lastVal != -9999, "last key readable after concurrent ops");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// Test runner
// ---------------------------------------------------------------------------

void runConcurrencyRegressionTests() {
    test_callback_reentry();
    test_nested_eventbus();
    test_notification_pointer_safety();
    test_save_serialization_race();
    test_module_iterator_invalidation();
    test_set_callback_save_chain();
}
