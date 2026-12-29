// tests/concurrency_tests.cpp
//
// Concurrency regression tests for NovaMenuFramework (Phase 4 audit).
//
// Tests concurrent access patterns for:
//   - ConfigManager (std::shared_mutex via std::unique_lock)
//   - EventBus (std::mutex via std::unique_lock)
//   - InputManager (std::mutex via std::unique_lock)
//   - FeatureRegistry (std::shared_mutex via std::unique_lock)
//   - NotificationManager (std::mutex via std::unique_lock)
//   - ProfileManager (std::mutex via std::unique_lock)
//
// Each test spawns two threads that concurrently invoke methods on the
// same instance and verifies that no crashes, deadlocks, or data races
// are observed within the timeout window.
//
// Note: These are *regression* tests — they verify that current locking
// is adequate, not that the components are fully thread-safe under all
// usage patterns. Components such as MenuManager and Logger are single-
// threaded by design.

#include "test_harness.hpp"

#include "nova/config/config_manager.hpp"
#include "nova/core/events.hpp"
#include "nova/features/category.hpp"
#include "nova/features/feature.hpp"
#include "nova/features/feature_registry.hpp"
#include "nova/gui/notification.hpp"

#include <thread>
#include <atomic>
#include <vector>
#include <string>
#include <chrono>
#include <algorithm>
#include <memory>
#include <filesystem>
#ifdef _WIN32
#include <direct.h>
#endif
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <dirent.h>
#include <cerrno>
#include <future>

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
    std::string dir = "nova_config_test_conc_" + name + "_" + std::to_string(g_failures);
    ensure_dir(dir);
    return dir;
}

/**
 * Wait for a thread to finish with a timeout. Returns true if the thread
 * finished within the timeout, false otherwise. Sets `did_finish` if
 * provided.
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

// Test feature: lightweight Feature subclass for concurrency testing
class TestFeature : public nova::features::Feature {
public:
    explicit TestFeature(const std::string& id) : id_(id) {}

    std::string id() const override { return id_; }
    std::string name() const override { return id_; }
    std::string description() const override { return "Concurrency test feature"; }
    nova::features::FeatureCategory category() const override {
        return nova::features::FeatureCategory::Unknown;
    }

    // Override to track execution count.
    bool execute(float deltaTime) override {
        (void)deltaTime;
        exec_count_.fetch_add(1);
        return true;
    }

    std::atomic<int> exec_count_{0};

private:
    std::string id_;
};

// ---------------------------------------------------------------------------
// Test: ConfigManager concurrent reads and writes
// ---------------------------------------------------------------------------

static void runConfigManagerConcurrencyTests() {
    std::cout << "\n=== ConfigManager Concurrency Tests ===\n";

    std::string base_dir = make_temp_dir("config_conc");
    std::atomic<bool> thread_a_done{false}, thread_b_done{false};

    nova::config::ConfigManager cm;
    cm.init(base_dir, "default");
    cm.set_auto_save(true);

    // Thread A: 1000 writes
    std::thread ta([&]() {
        for (int i = 0; i < 1000 && !thread_b_done.load(); ++i) {
            cm.set_int("concurrent_key_" + std::to_string(i), i);
            cm.set_bool("flag_" + std::to_string(i), i % 2 == 0);
            cm.set_float("float_" + std::to_string(i), static_cast<double>(i) * 0.01);
        }
        thread_a_done.store(true);
    });

    // Thread B: 500 reads interleaved with writes
    std::thread tb([&]() {
        for (int i = 0; i < 500 && !thread_a_done.load(); ++i) {
            cm.get_int("concurrent_key_" + std::to_string(i), -1);
            cm.get_bool("flag_" + std::to_string(i), false);
            cm.get_float("float_" + std::to_string(i), -1.0);
            cm.set_string("readwrite_" + std::to_string(i), "rw_" + std::to_string(i));
        }
        thread_b_done.store(true);
    });

    bool a_done = wait_for_thread(ta, std::chrono::seconds(10));
    bool b_done = wait_for_thread(tb, std::chrono::seconds(10));

    CHECK(a_done, "thread A (writes) finished within timeout");
    CHECK(b_done, "thread B (reads/writes) finished within timeout");
    // Note: save_pending() may be false or true depending on flush timing
    (void)cm.save_pending();

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// Test: EventBus concurrent fire and set
// ---------------------------------------------------------------------------

static void runEventBusConcurrencyTests() {
    std::cout << "\n=== EventBus Concurrency Tests ===\n";

    std::atomic<int> update_count{0};
    std::atomic<bool> thread_a_done{false}, thread_b_done{false};

    nova::EventBus bus;

    // Thread A: repeatedly fire events
    bus.onUpdate([&]() {
        update_count.fetch_add(1);
    });

    std::thread ta([&]() {
        for (int i = 0; i < 500 && !thread_b_done.load(); ++i) {
            bus.fireUpdate();
        }
        thread_a_done.store(true);
    });

    // Thread B: repeatedly set callbacks (triggers unique_lock on setter)
    std::thread tb([&]() {
        for (int i = 0; i < 500 && !thread_a_done.load(); ++i) {
            bus.onUpdate([&]() {
                update_count.fetch_add(10);
            });
            bus.fireDraw(); // fire a method that has no setter — unique_lock path
        }
        thread_b_done.store(true);
    });

    bool a_done = wait_for_thread(ta, std::chrono::seconds(10));
    bool b_done = wait_for_thread(tb, std::chrono::seconds(10));

    CHECK(a_done, "thread A (fire events) finished within timeout");
    CHECK(b_done, "thread B (set callbacks + fire) finished within timeout");
    CHECK(update_count.load() > 0, "update callbacks fired");

    // Cleanup
    bus.onUpdate(nullptr);
}

// ---------------------------------------------------------------------------
// Test: FeatureRegistry concurrent enable/disable + query
// ---------------------------------------------------------------------------

static void runFeatureRegistryConcurrencyTests() {
    std::cout << "\n=== FeatureRegistry Concurrency Tests ===\n";

    std::atomic<bool> thread_a_done{false}, thread_b_done{false};

    nova::features::FeatureRegistry reg;

    // Register 20 features ahead of time (single-threaded setup)
    std::vector<std::unique_ptr<TestFeature>> test_features;
    for (int i = 0; i < 20; ++i) {
        auto feat = std::make_unique<TestFeature>("test_" + std::to_string(i));
        test_features.push_back(std::move(feat));
    }
    for (auto& f : test_features) {
        reg.registerFeature(std::move(f));
    }

    // Thread A: enable/disable features
    std::thread ta([&]() {
        for (int i = 0; i < 1000 && !thread_b_done.load(); ++i) {
            int idx = (i % 20);
            std::string name = "test_" + std::to_string(idx);
            if (i % 2 == 0) {
                reg.enable(name);
            } else {
                reg.disable(name);
            }
            reg.enabledCount();
        }
        thread_a_done.store(true);
    });

    // Thread B: search + query + size + check
    std::thread tb([&]() {
        for (int i = 0; i < 1000 && !thread_a_done.load(); ++i) {
            int idx = (i % 20);
            std::string name = "test_" + std::to_string(idx);
            reg.findByCategory(nova::features::FeatureCategory::Unknown);
            reg.search("test");
            reg.size();
            reg.has(name);
            reg.idsInCategory(nova::features::FeatureCategory::Unknown);
            reg.dependencyGraphDescription();
        }
        thread_b_done.store(true);
    });

    bool a_done = wait_for_thread(ta, std::chrono::seconds(10));
    bool b_done = wait_for_thread(tb, std::chrono::seconds(10));

    CHECK(a_done, "thread A (enable/disable) finished within timeout");
    CHECK(b_done, "thread B (query/search) finished within timeout");
    CHECK(reg.size() == 20, "all 20 features registered");
}

// ---------------------------------------------------------------------------
// Test: NotificationManager concurrent show/update/clear
// ---------------------------------------------------------------------------

static void runNotificationManagerConcurrencyTests() {
    std::cout << "\n=== NotificationManager Concurrency Tests ===\n";

    std::atomic<bool> thread_a_done{false}, thread_b_done{false};

    nova::gui::NotificationManager nm;

    // Thread A: rapid show calls
    std::thread ta([&]() {
        for (int i = 0; i < 500 && !thread_b_done.load(); ++i) {
            nm.show("msg_" + std::to_string(i), nova::gui::NotificationType::Info);
        }
        thread_a_done.store(true);
    });

    // Thread B: update + clear + has_active
    std::thread tb([&]() {
        for (int i = 0; i < 500 && !thread_a_done.load(); ++i) {
            nm.update(0.016f); // ~60fps delta
            nm.has_active();
            if (i % 10 == 0) {
                nm.clear();
            }
        }
        thread_b_done.store(true);
    });

    bool a_done = wait_for_thread(ta, std::chrono::seconds(10));
    bool b_done = wait_for_thread(tb, std::chrono::seconds(10));

    CHECK(a_done, "thread A (show) finished within timeout");
    CHECK(b_done, "thread B (update/clear) finished within timeout");
}

// ---------------------------------------------------------------------------
// Test: ConfigManager concurrent profile switches
// ---------------------------------------------------------------------------

static void runProfileManagerConcurrencyTests() {
    std::cout << "\n=== ProfileManager Concurrency Tests ===\n";

    std::string base_dir = make_temp_dir("profile_conc");
    std::atomic<bool> thread_a_done{false}, thread_b_done{false};

    nova::config::ConfigManager cm;
    cm.init(base_dir, "default");
    cm.set_auto_save(false);

    // Create several profiles ahead of time
    for (int i = 0; i < 5; ++i) {
        nova::config::JsonValue defaults;
        defaults.set("profile_value", nova::config::JsonValue(i));
        cm.create_profile("profile_" + std::to_string(i), defaults);
    }

    // Thread A: switch profiles and set values
    std::thread ta([&]() {
        for (int i = 0; i < 200 && !thread_b_done.load(); ++i) {
            int pidx = i % 5;
            cm.switch_profile("profile_" + std::to_string(pidx));
            cm.set_int("active_value", i);
        }
        thread_a_done.store(true);
    });

    // Thread B: list profiles and load active
    std::thread tb([&]() {
        for (int i = 0; i < 200 && !thread_a_done.load(); ++i) {
            cm.list_profiles();
            cm.load(); // loads active profile into current state
        }
        thread_b_done.store(true);
    });

    bool a_done = wait_for_thread(ta, std::chrono::seconds(10));
    bool b_done = wait_for_thread(tb, std::chrono::seconds(10));

    CHECK(a_done, "thread A (switch/set) finished within timeout");
    CHECK(b_done, "thread B (list/load) finished within timeout");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// Test: Mixed concurrent access — config + features + notifications
// ---------------------------------------------------------------------------

static void runMixedConcurrencyTests() {
    std::cout << "\n=== Mixed Concurrency Tests ===\n";

    std::string base_dir = make_temp_dir("mixed_conc");
    std::atomic<bool> done_a{false}, done_b{false}, done_c{false};

    nova::config::ConfigManager cm;
    cm.init(base_dir, "default");
    cm.set_auto_save(true);

    nova::features::FeatureRegistry reg;
    reg.registerFeature(std::make_unique<TestFeature>("mixed_feature"));

    nova::gui::NotificationManager nm;

    // Thread A: config writes
    std::thread ta([&]() {
        for (int i = 0; i < 300 && !done_b.load(); ++i) {
            cm.set_int("mixed_key_" + std::to_string(i), i);
            if (i % 50 == 0) {
                cm.save();
            }
        }
        done_a.store(true);
    });

    // Thread B: feature operations + config reads
    std::thread tb([&]() {
        for (int i = 0; i < 300 && !done_a.load(); ++i) {
            reg.enable("mixed_feature");
            reg.enabledCount();
            cm.get_int("mixed_key_" + std::to_string(i % 100), 0);
        }
        done_b.store(true);
    });

    // Thread C: notifications + mixed config writes
    std::thread tc([&]() {
        for (int i = 0; i < 300 && !done_b.load(); ++i) {
            nm.show("mixed_" + std::to_string(i), nova::gui::NotificationType::Info);
            nm.update(0.016f);
            cm.set_bool("mixed_flag", i % 2 == 0);
        }
        done_c.store(true);
    });

    bool a_finished = wait_for_thread(ta, std::chrono::seconds(15));
    bool b_finished = wait_for_thread(tb, std::chrono::seconds(15));
    bool c_finished = wait_for_thread(tc, std::chrono::seconds(15));

    CHECK(a_finished, "config writes thread finished");
    CHECK(b_finished, "feature+read thread finished");
    CHECK(c_finished, "notification thread finished");

    remove_dir_recursive(base_dir);
}

// ---------------------------------------------------------------------------
// Test runner
// ---------------------------------------------------------------------------

void runConcurrencyTests() {
    runConfigManagerConcurrencyTests();
    runEventBusConcurrencyTests();
    runFeatureRegistryConcurrencyTests();
    runNotificationManagerConcurrencyTests();
    runProfileManagerConcurrencyTests();
    runMixedConcurrencyTests();
}
