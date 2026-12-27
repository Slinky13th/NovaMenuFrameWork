// tests/command_registry_tests.cpp
//
// Unit tests for nova::CommandRegistry (header-only).
// Lightweight assertion harness, standard C++17, no external libraries.
//
// Each test uses its own registry instance so tests are fully isolated.

#include "test_harness.hpp"

#include "nova/core/command_registry.hpp"

#include <cstddef>
#include <string>

namespace {

// 1. Register a command successfully.
void test_register_success() {
    nova::CommandRegistry reg;
    bool ok = reg.registerCommand("alpha", []() {});
    CHECK(ok == true);
    CHECK(reg.exists("alpha") == true);
    CHECK(reg.size() == 1);
}

// 2. Reject duplicate command names.
void test_reject_duplicate() {
    nova::CommandRegistry reg;
    reg.registerCommand("beta", []() {});
    bool second = reg.registerCommand("beta", []() {});
    CHECK(second == false);
    CHECK(reg.size() == 1); // unchanged
}

// 3. Find an existing command.
void test_find_existing() {
    nova::CommandRegistry reg;
    reg.registerCommand("gamma", []() {});
    CHECK(reg.find("gamma") != nullptr);
}

// 4. Return nullptr for an unknown command.
void test_find_unknown() {
    nova::CommandRegistry reg;
    CHECK(reg.find("does_not_exist") == nullptr);
}

// 5. Execute a registered command successfully.
void test_execute_registered() {
    nova::CommandRegistry reg;
    reg.registerCommand("delta", []() {});
    CHECK(reg.execute("delta") == true);
}

// 6. Return false when executing an unknown command.
void test_execute_unknown() {
    nova::CommandRegistry reg;
    CHECK(reg.execute("not_there") == false);
}

// 7. Confirm the callback actually runs (and runs each time).
void test_callback_runs() {
    nova::CommandRegistry reg;
    int counter = 0;
    reg.registerCommand("epsilon", [&counter]() { ++counter; });
    reg.execute("epsilon");
    CHECK(counter == 1);
    reg.execute("epsilon");
    CHECK(counter == 2);
}

// 8. Check exists() before and after registration.
void test_exists_before_and_after() {
    nova::CommandRegistry reg;
    CHECK(reg.exists("zeta") == false);
    reg.registerCommand("zeta", []() {});
    CHECK(reg.exists("zeta") == true);
}

// 9. Check size().
void test_size() {
    nova::CommandRegistry reg;
    CHECK(reg.size() == 0);
    reg.registerCommand("s1", []() {});
    CHECK(reg.size() == 1);
    reg.registerCommand("s2", []() {});
    CHECK(reg.size() == 2);
    reg.registerCommand("s1", []() {}); // duplicate, ignored
    CHECK(reg.size() == 2);
}

} // namespace

void runCommandRegistryTests() {
    test_register_success();
    test_reject_duplicate();
    test_find_existing();
    test_find_unknown();
    test_execute_registered();
    test_execute_unknown();
    test_callback_runs();
    test_exists_before_and_after();
    test_size();
}
