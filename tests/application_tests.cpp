// tests/application_tests.cpp
//
// Unit tests for nova::app::Application (Milestone 2, Component 2).
// Scripted modules record hook calls so lifecycle ordering, rollback,
// and shutdown behaviour can be asserted precisely.

#include "test_harness.hpp"

#include "nova/app/application.hpp"

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

class ScriptedModule : public nova::Module {
public:
    ScriptedModule(const std::string& name, std::vector<std::string>* log,
                   bool throwOnInit = false, bool throwOnShutdown = false)
        : name_(name), log_(log), throwOnInit_(throwOnInit),
          throwOnShutdown_(throwOnShutdown) {}

    std::string name() const override { return name_; }

    void onInit() override {
        ++inits;
        if (throwOnInit_)
            throw std::runtime_error(name_ + ": onInit failed");
        log_->push_back(name_ + ":init");
    }
    void onUpdate() override {
        ++updates;
        log_->push_back(name_ + ":update");
    }
    void onShutdown() override {
        if (throwOnShutdown_)
            throw std::runtime_error(name_ + ": onShutdown failed");
        ++shutdowns;
        log_->push_back(name_ + ":shutdown");
    }

    int inits = 0;
    int updates = 0;
    int shutdowns = 0;

private:
    std::string name_;
    std::vector<std::string>* log_;
    bool throwOnInit_;
    bool throwOnShutdown_;
};

std::unique_ptr<ScriptedModule> makeModule(const std::string& name,
                                           std::vector<std::string>* log,
                                           bool throwOnInit = false,
                                           bool throwOnShutdown = false) {
    return std::unique_ptr<ScriptedModule>(
        new ScriptedModule(name, log, throwOnInit, throwOnShutdown));
}

void expectLog(const std::vector<std::string>& log,
               const std::vector<std::string>& expected) {
    CHECK(log == expected);
}

// 1. init() enables all modules in registration order.
void test_init_success() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log);
    ScriptedModule* a = aPtr.get();
    auto bPtr = makeModule("bravo", &log);
    ScriptedModule* b = bPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);
    CHECK(app.registry().registerModule(std::move(bPtr)) == true);

    CHECK(app.running() == false);
    CHECK(app.init() == true);
    CHECK(app.running() == true);
    CHECK(a->inits == 1);
    CHECK(b->inits == 1);
    CHECK(a->isEnabled() == true);
    CHECK(b->isEnabled() == true);
    expectLog(log, {"alpha:init", "bravo:init"});
}

// 2. init()/shutdown() work with no modules registered.
void test_init_empty() {
    nova::app::Application app;
    CHECK(app.running() == false);
    CHECK(app.init() == true);
    CHECK(app.running() == true);
    CHECK(app.shutdown() == true);
    CHECK(app.running() == false);
}

// 3. init() while running is a no-op.
void test_init_idempotent() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log);
    ScriptedModule* a = aPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);

    CHECK(app.init() == true);
    CHECK(app.init() == true);
    CHECK(a->inits == 1);
    expectLog(log, {"alpha:init"});
    CHECK(app.shutdown() == true);
}

// 4. update() drives every enabled module, in registration order.
void test_update() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log);
    ScriptedModule* a = aPtr.get();
    auto bPtr = makeModule("bravo", &log);
    ScriptedModule* b = bPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);
    CHECK(app.registry().registerModule(std::move(bPtr)) == true);

    CHECK(app.init() == true);
    app.update();
    app.update();
    CHECK(a->updates == 2);
    CHECK(b->updates == 2);
    expectLog(log, {"alpha:init", "bravo:init", "alpha:update",
                    "bravo:update", "alpha:update", "bravo:update"});
}

// 5. update() before init() does nothing.
void test_update_before_init_is_noop() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log);
    ScriptedModule* a = aPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);

    app.update();
    CHECK(a->updates == 0);
    CHECK(a->inits == 0);
    CHECK(app.running() == false);
}

// 6. update() after shutdown() does nothing.
void test_update_after_shutdown_is_noop() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log);
    ScriptedModule* a = aPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);

    CHECK(app.init() == true);
    app.update();
    CHECK(a->updates == 1);
    CHECK(app.shutdown() == true);
    app.update();
    CHECK(a->updates == 1);
    CHECK(a->shutdowns == 1);
}

// 7. update() only drives modules that are still enabled.
void test_update_skips_disabled() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log);
    ScriptedModule* a = aPtr.get();
    auto bPtr = makeModule("bravo", &log);
    ScriptedModule* b = bPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);
    CHECK(app.registry().registerModule(std::move(bPtr)) == true);

    CHECK(app.init() == true);
    CHECK(app.registry().disable("alpha") == true);
    app.update();
    CHECK(a->updates == 0);
    CHECK(b->updates == 1);
    CHECK(a->isEnabled() == false);
    CHECK(b->isEnabled() == true);
}

// 8. init() failure rolls back previously initialized modules (reverse order).
void test_init_failure_rolls_back() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log);
    ScriptedModule* a = aPtr.get();
    auto bPtr = makeModule("bravo", &log);
    ScriptedModule* b = bPtr.get();
    auto cPtr = makeModule("charlie", &log, true);
    ScriptedModule* c = cPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);
    CHECK(app.registry().registerModule(std::move(bPtr)) == true);
    CHECK(app.registry().registerModule(std::move(cPtr)) == true);

    CHECK(app.init() == false);
    CHECK(app.running() == false);
    CHECK(a->inits == 1 && a->shutdowns == 1);
    CHECK(b->inits == 1 && b->shutdowns == 1);
    CHECK(c->inits == 1 && c->shutdowns == 1);
    CHECK(a->isEnabled() == false);
    CHECK(b->isEnabled() == false);
    CHECK(c->isEnabled() == false);
    // The failing module (charlie) is enabled before onInit() throws, so
    // rollback shuts it down first, then the others in reverse order.
    expectLog(log, {"alpha:init", "bravo:init", "charlie:shutdown",
                    "bravo:shutdown", "alpha:shutdown"});
}

// 9. Failure in the first module is handled safely.
void test_init_failure_first_module() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log, true);
    ScriptedModule* a = aPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);

    CHECK(app.init() == false);
    CHECK(app.running() == false);
    CHECK(a->inits == 1);
    CHECK(a->shutdowns == 1);
    CHECK(a->isEnabled() == false);
    // A second init attempt is safe: it retries onInit and fails again.
    CHECK(app.init() == false);
    CHECK(a->inits == 2);
    CHECK(a->shutdowns == 2);
}

// 10. shutdown() runs in reverse registration order.
void test_shutdown_reverse_order() {
    std::vector<std::string> log;
    nova::app::Application app;
    CHECK(app.registry().registerModule(makeModule("alpha", &log)) == true);
    CHECK(app.registry().registerModule(makeModule("bravo", &log)) == true);
    CHECK(app.registry().registerModule(makeModule("charlie", &log)) == true);

    CHECK(app.init() == true);
    CHECK(app.shutdown() == true);
    CHECK(app.running() == false);
    expectLog(log, {"alpha:init", "bravo:init", "charlie:init",
                    "charlie:shutdown", "bravo:shutdown", "alpha:shutdown"});
}

// 11. shutdown() is idempotent.
void test_shutdown_idempotent() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log);
    ScriptedModule* a = aPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);

    CHECK(app.init() == true);
    CHECK(app.shutdown() == true);
    CHECK(app.shutdown() == true);
    CHECK(a->shutdowns == 1);
    CHECK(app.running() == false);
}

// 12. shutdown() when not running is a safe no-op.
void test_shutdown_when_not_running() {
    nova::app::Application app;
    CHECK(app.shutdown() == true);
    CHECK(app.running() == false);
    CHECK(app.shutdown() == true);
    CHECK(app.running() == false);
}

// 13. shutdown() continues even if one module's onShutdown() throws.
void test_shutdown_continues_after_failure() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log, false, true);
    ScriptedModule* a = aPtr.get();
    auto bPtr = makeModule("bravo", &log);
    ScriptedModule* b = bPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);
    CHECK(app.registry().registerModule(std::move(bPtr)) == true);

    CHECK(app.init() == true);
    CHECK(app.shutdown() == false);
    CHECK(app.running() == false);
    CHECK(a->shutdowns == 0); // onShutdown threw before ++shutdowns
    CHECK(b->shutdowns == 1);
    CHECK(a->isEnabled() == false);
    CHECK(b->isEnabled() == false);
    expectLog(log, {"alpha:init", "bravo:init", "bravo:shutdown"});
}

// 14. The application can be restarted after shutdown.
void test_restart_after_shutdown() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto aPtr = makeModule("alpha", &log);
    ScriptedModule* a = aPtr.get();
    CHECK(app.registry().registerModule(std::move(aPtr)) == true);

    CHECK(app.init() == true);
    CHECK(app.shutdown() == true);
    CHECK(app.init() == true);
    CHECK(app.running() == true);
    CHECK(a->inits == 2);
    CHECK(a->shutdowns == 1);
    app.update();
    CHECK(a->updates == 1);
    CHECK(app.shutdown() == true);
    expectLog(log, {"alpha:init", "alpha:shutdown", "alpha:init",
                    "alpha:update", "alpha:shutdown"});
}

// 15. The destructor shuts down a running application.
void test_destructor_shuts_down() {
    std::vector<std::string> log;
    {
        nova::app::Application app;
        auto aPtr = makeModule("alpha", &log);
        ScriptedModule* a = aPtr.get();
        CHECK(app.registry().registerModule(std::move(aPtr)) == true);
        CHECK(app.init() == true);
        CHECK(a->shutdowns == 0);
        // 'a' is owned by the registry and destroyed at end of scope.
    }
    expectLog(log, {"alpha:init", "alpha:shutdown"});
}

} // namespace

void runApplicationTests() {
    test_init_success();
    test_init_empty();
    test_init_idempotent();
    test_update();
    test_update_before_init_is_noop();
    test_update_after_shutdown_is_noop();
    test_update_skips_disabled();
    test_init_failure_rolls_back();
    test_init_failure_first_module();
    test_shutdown_reverse_order();
    test_shutdown_idempotent();
    test_shutdown_when_not_running();
    test_shutdown_continues_after_failure();
    test_restart_after_shutdown();
    test_destructor_shuts_down();
}
