// tests/module_tests.cpp
//
// Unit tests for nova::Module and nova::ModuleRegistry (header-only).
// Lightweight assertion harness, standard C++17, no external libraries.
//
// Each test uses its own registry instance so tests are fully isolated.
// A scripted TestModule records hook calls so lifecycle behaviour can
// be asserted precisely (call counts, ordering, enabled state).

#include "test_harness.hpp"

#include "nova/core/module.hpp"
#include "nova/core/module_registry.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace {

// A Module whose hooks append a token to an observable log and keep
// per-hook call counts. 'emptyName' lets us test rejection of empty names.
class TestModule : public nova::Module {
public:
    TestModule(const std::string& name, std::vector<std::string>* log)
        : name_(name), log_(log) {}

    std::string name() const override { return name_; }

    void onInit() override {
        ++inits;
        log_->push_back(name_ + ":init");
    }
    void onUpdate() override {
        ++updates;
        log_->push_back(name_ + ":update");
    }
    void onShutdown() override {
        ++shutdowns;
        log_->push_back(name_ + ":shutdown");
    }

    int inits = 0;
    int updates = 0;
    int shutdowns = 0;

private:
    std::string name_;
    std::vector<std::string>* log_;
};

std::unique_ptr<TestModule> makeModule(const std::string& name,
                                       std::vector<std::string>* log) {
    return std::unique_ptr<TestModule>(new TestModule(name, log));
}

// 1. Register a module successfully.
void test_register_success() {
    std::vector<std::string> log;
    nova::ModuleRegistry reg;
    auto mod = makeModule("alpha", &log);
    bool ok = reg.registerModule(std::move(mod));
    CHECK(ok == true);
    CHECK(reg.exists("alpha") == true);
    CHECK(reg.size() == 1);
    nova::Module* found = reg.find("alpha");
    CHECK(found != nullptr);
    CHECK(found->name() == "alpha");
}

// 2. Reject duplicate module names.
void test_reject_duplicate() {
    std::vector<std::string> log;
    nova::ModuleRegistry reg;
    auto first = makeModule("beta", &log);
    TestModule* firstRaw = first.get();
    CHECK(reg.registerModule(std::move(first)) == true);
    bool second = reg.registerModule(makeModule("beta", &log));
    CHECK(second == false);
    CHECK(reg.size() == 1);              // unchanged
    CHECK(reg.find("beta") == firstRaw); // original intact
}

// 3. Reject modules with empty names.
void test_reject_empty_name() {
    std::vector<std::string> log;
    nova::ModuleRegistry reg;
    bool ok = reg.registerModule(makeModule("", &log));
    CHECK(ok == false);
    CHECK(reg.size() == 0);
    CHECK(reg.exists("") == false);
}

// 4. find/exists miss for unknown names.
void test_lookup_missing() {
    std::vector<std::string> log;
    nova::ModuleRegistry reg;
    CHECK(reg.find("ghost") == nullptr);
    CHECK(reg.exists("ghost") == false);
}

// 5. Modules are disabled by default.
void test_disabled_by_default() {
    std::vector<std::string> log;
    nova::ModuleRegistry reg;
    reg.registerModule(makeModule("gamma", &log));
    CHECK(reg.find("gamma")->isEnabled() == false);
}

// 6. enable calls onInit exactly once; idempotent.
void test_enable_initializes_once() {
    std::vector<std::string> log;
    nova::ModuleRegistry reg;
    auto mod = makeModule("delta", &log);
    TestModule* raw = mod.get();
    reg.registerModule(std::move(mod));
    CHECK(reg.enable("delta") == true);
    CHECK(raw->inits == 1);
    CHECK(raw->isEnabled() == true);
    CHECK(reg.enable("delta") == true); // idempotent
    CHECK(raw->inits == 1);             // no double-init
}

// 7. enable of an unknown module fails.
void test_enable_missing() {
    nova::ModuleRegistry reg;
    CHECK(reg.enable("ghost") == false);
}

// 8. disable calls onShutdown exactly once; idempotent; re-enable re-inits.
void test_disable_shuts_down_once() {
    std::vector<std::string> log;
    nova::ModuleRegistry reg;
    auto mod = makeModule("epsilon", &log);
    TestModule* raw = mod.get();
    reg.registerModule(std::move(mod));
    reg.enable("epsilon");
    CHECK(reg.disable("epsilon") == true);
    CHECK(raw->shutdowns == 1);
    CHECK(raw->isEnabled() == false);
    CHECK(reg.disable("epsilon") == true); // idempotent
    CHECK(raw->shutdowns == 1);            // no double-shutdown
    CHECK(reg.enable("epsilon") == true);  // re-enable re-inits
    CHECK(raw->inits == 2);
    CHECK(raw->isEnabled() == true);
}

// 9. disable of an unknown module fails.
void test_disable_missing() {
    nova::ModuleRegistry reg;
    CHECK(reg.disable("ghost") == false);
}

// 10. updateAll drives only enabled modules, in registration order.
void test_update_all_enabled_in_order() {
    std::vector<std::string> log;
    nova::ModuleRegistry reg;
    reg.registerModule(makeModule("one", &log));
    reg.registerModule(makeModule("two", &log));
    reg.registerModule(makeModule("three", &log));
    reg.enable("one");
    reg.enable("three"); // "two" stays disabled
    reg.updateAll();
    CHECK(log.size() == 4); // two inits + two updates
    CHECK(log[2] == "one:update");
    CHECK(log[3] == "three:update");
    CHECK(static_cast<TestModule*>(reg.find("two"))->updates == 0);
}

// 11. enableAll/disableAll manage every module idempotently.
void test_enable_all_disable_all() {
    std::vector<std::string> log;
    nova::ModuleRegistry reg;
    reg.registerModule(makeModule("a", &log));
    reg.registerModule(makeModule("b", &log));
    reg.enableAll();
    CHECK(static_cast<TestModule*>(reg.find("a"))->inits == 1);
    CHECK(static_cast<TestModule*>(reg.find("b"))->inits == 1);
    CHECK(reg.find("a")->isEnabled() == true);
    CHECK(reg.find("b")->isEnabled() == true);
    reg.enableAll(); // idempotent
    CHECK(static_cast<TestModule*>(reg.find("a"))->inits == 1);
    CHECK(static_cast<TestModule*>(reg.find("b"))->inits == 1);
    reg.disableAll();
    CHECK(static_cast<TestModule*>(reg.find("a"))->shutdowns == 1);
    CHECK(static_cast<TestModule*>(reg.find("b"))->shutdowns == 1);
    CHECK(reg.find("a")->isEnabled() == false);
    CHECK(reg.find("b")->isEnabled() == false);
    reg.disableAll(); // idempotent
    CHECK(static_cast<TestModule*>(reg.find("a"))->shutdowns == 1);
    CHECK(static_cast<TestModule*>(reg.find("b"))->shutdowns == 1);
}

// 12. remove: enabled module is shut down; disabled is not.
void test_remove() {
    std::vector<std::string> log;
    nova::ModuleRegistry reg;
    reg.registerModule(makeModule("kept", &log));
    reg.registerModule(makeModule("gone", &log));
    reg.enable("gone");
    CHECK(reg.find("gone") != nullptr);
    CHECK(static_cast<TestModule*>(reg.find("gone"))->shutdowns == 0); // enabled, not yet shut down
    CHECK(reg.remove("gone") == true);
    CHECK(reg.find("gone") == nullptr);
    CHECK(reg.exists("gone") == false);
    CHECK(reg.size() == 1);
    // "gone" was shut down exactly once before destruction.
    int goneShutdowns = 0;
    for (const auto& tok : log)
        if (tok == "gone:shutdown")
            ++goneShutdowns;
    CHECK(goneShutdowns == 1);
    CHECK(reg.remove("gone") == false); // already gone
    CHECK(static_cast<TestModule*>(reg.find("kept"))->shutdowns == 0); // untouched
    reg.registerModule(makeModule("cold", &log));
    CHECK(reg.remove("cold") == true); // never enabled: no shutdown needed
    CHECK(log.size() == 2); // gone:init + gone:shutdown, no cold:shutdown
}

} // namespace

void runModuleTests() {
    test_register_success();
    test_reject_duplicate();
    test_reject_empty_name();
    test_lookup_missing();
    test_disabled_by_default();
    test_enable_initializes_once();
    test_enable_missing();
    test_disable_shuts_down_once();
    test_disable_missing();
    test_update_all_enabled_in_order();
    test_enable_all_disable_all();
    test_remove();
}
