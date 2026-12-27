// tests/menu_item_tests.cpp
//
// Unit tests for the menu item model in nova/core/menu.hpp
// (Toggle, IntRange, FloatRange, Choice, Submenu).
// Lightweight assertion harness, standard C++17, no external libraries.
//
// Each test uses its own fresh item instance so tests are fully isolated.

#include "test_harness.hpp"

#include "nova/core/menu.hpp"

#include <cmath>
#include <string>
#include <vector>

namespace {

static bool nearlyEq(float a, float b) {
    return std::fabs(a - b) < 1e-6f;
}

// 1. Toggle: default state, explicit value, activation toggles + fires action.
void test_toggle_default_and_activate() {
    // Default value is false.
    nova::Toggle off("Off", false);
    CHECK(off.value() == false);
    CHECK(off.type() == nova::MenuItemType::Toggle);
    CHECK(off.label() == "Off");

    // Explicit initial value is true.
    nova::Toggle on("On", true);
    CHECK(on.value() == true);

    // activate() toggles the value and runs the attached action.
    int calls = 0;
    off.setAction([&calls]() { ++calls; });
    off.activate();
    CHECK(off.value() == true);
    CHECK(calls == 1);

    off.activate();
    CHECK(off.value() == false);
    CHECK(calls == 2);

    // toggle() flips without firing the action.
    on.toggle();
    CHECK(on.value() == false);
}

// 2. IntRange: clamping at min/max and stepping.
void test_intrange_clamp_and_step() {
    nova::IntRange r("Range", 0, 10, 5);
    CHECK(r.min() == 0);
    CHECK(r.max() == 10);
    CHECK(r.value() == 5);

    // setValue clamps above max and below min.
    r.setValue(42);
    CHECK(r.value() == 10);
    r.setValue(-7);
    CHECK(r.value() == 0);

    // In-range value passes through.
    r.setValue(3);
    CHECK(r.value() == 3);

    // Stepping by 1 each direction; step respects clamping.
    r.step(1);
    CHECK(r.value() == 4);
    r.step(-1);
    CHECK(r.value() == 3);

    // Stepping past the bounds lands on the bound, not beyond.
    r.setValue(10);
    r.step(5);
    CHECK(r.value() == 10);
    r.setValue(0);
    r.step(-5);
    CHECK(r.value() == 0);
}

// 3. FloatRange: clamping at min/max and stepping.
void test_floatrange_clamp_and_step() {
    nova::FloatRange r("Frange", 0.0f, 1.0f, 0.25f);
    CHECK(nearlyEq(r.min(), 0.0f));
    CHECK(nearlyEq(r.max(), 1.0f));
    CHECK(nearlyEq(r.value(), 0.25f));

    // setValue clamps above max and below min.
    r.setValue(9.5f);
    CHECK(nearlyEq(r.value(), 1.0f));
    r.setValue(-3.0f);
    CHECK(nearlyEq(r.value(), 0.0f));

    // In-range value passes through.
    r.setValue(0.5f);
    CHECK(nearlyEq(r.value(), 0.5f));

    // Stepping up and down.
    r.step(0.25f);
    CHECK(nearlyEq(r.value(), 0.75f));
    r.step(-0.5f);
    CHECK(nearlyEq(r.value(), 0.25f));

    // Stepping past the bounds clamps to the bound.
    r.setValue(1.0f);
    r.step(0.5f);
    CHECK(nearlyEq(r.value(), 1.0f));
    r.setValue(0.0f);
    r.step(-0.5f);
    CHECK(nearlyEq(r.value(), 0.0f));
}

// 4. Choice: initial selection, setIndex, cycling.
void test_choice_select_and_cycle() {
    nova::Choice c("Pick", {"alpha", "beta", "gamma"});
    CHECK(c.options().size() == 3);
    CHECK(c.index() == 0);
    CHECK(c.current() == "alpha");

    // setIndex selects a different option and fires the action.
    int calls = 0;
    c.setAction([&calls]() { ++calls; });
    c.setIndex(2);
    CHECK(c.index() == 2);
    CHECK(c.current() == "gamma");
    CHECK(calls == 1);

    // Cycling forward wraps past the end.
    c.cycle(1);
    CHECK(c.index() == 0);
    CHECK(c.current() == "alpha");
    c.cycle(1);
    CHECK(c.current() == "beta");

    // Cycling backward wraps past the start.
    c.cycle(-1);
    CHECK(c.index() == 0);
    c.cycle(-1);
    CHECK(c.index() == 2);
    CHECK(c.current() == "gamma");
}

// 5. Choice with empty options: safe defaults, no selection change.
void test_choice_empty_options() {
    nova::Choice c("Empty", {});
    CHECK(c.options().empty());
    CHECK(c.index() == 0);
    CHECK(c.current() == "");

    // setIndex and cycle are no-ops when there are no options.
    int calls = 0;
    c.setAction([&calls]() { ++calls; });
    c.setIndex(3);
    CHECK(c.index() == 0);
    CHECK(c.current() == "");
    c.cycle(1);
    CHECK(c.index() == 0);
    CHECK(calls == 0);
}

// 6. Submenu: adding children and retrieving them.
void test_submenu_add_and_retrieve() {
    nova::Submenu root("Root");
    CHECK(root.size() == 0);
    CHECK(root.at(0) == nullptr); // empty submenu has no children

    auto* t = root.add<nova::Toggle>("Enabled");
    CHECK(t != nullptr);
    auto* r = root.add<nova::IntRange>("Count", 0, 5, 2);
    CHECK(r != nullptr);
    auto* sub = root.add<nova::Submenu>("Nested");
    CHECK(sub != nullptr);

    CHECK(root.size() == 3);

    // Retrieval by index returns the expected children.
    const nova::Item* first = root.at(0);
    CHECK(first == static_cast<const nova::Item*>(t));
    CHECK(first->label() == "Enabled");
    CHECK(first->type() == nova::MenuItemType::Toggle);
    CHECK(root.at(1) == static_cast<const nova::Item*>(r));
    CHECK(root.at(1)->type() == nova::MenuItemType::IntRange);
    CHECK(root.at(2) == static_cast<const nova::Item*>(sub));
    CHECK(root.at(2)->type() == nova::MenuItemType::Submenu);

    // Returned pointers are live: mutating via them is visible through items().
    t->toggle();
    CHECK(static_cast<const nova::Toggle*>(root.at(0))->value() == true);

    // Nested submenu accumulates its own children.
    sub->add<nova::Choice>("Mode", std::vector<std::string>{"a", "b"});
    CHECK(sub->size() == 1);
    CHECK(root.size() == 3); // root size unchanged by nested add
}

} // namespace

void runMenuItemTests() {
    test_toggle_default_and_activate();
    test_intrange_clamp_and_step();
    test_floatrange_clamp_and_step();
    test_choice_select_and_cycle();
    test_choice_empty_options();
    test_submenu_add_and_retrieve();
}
