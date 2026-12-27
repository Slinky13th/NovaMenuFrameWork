// tests/menu_manager_tests.cpp
//
// Unit tests for the MenuManager navigation state machine in
// nova/core/menu_manager.hpp (src/core/menu_manager.cpp).
// Lightweight assertion harness, standard C++17, no external libraries.
//
// Each test builds its own menu tree and manager so tests are fully isolated.

#include "test_harness.hpp"

#include "nova/core/menu_manager.hpp"

#include <functional>
#include <string>
#include <vector>

namespace {

// Tree used by most tests:
//   Root (3 items: "A" toggle, "Sub" submenu, "B" toggle)
//     └─ Sub (2 items: "Mode" choice, "C" toggle)
struct Tree {
    nova::Submenu* root;
    nova::Submenu* sub;
    nova::Choice* choice;
    Tree() {
        root = new nova::Submenu("Root");
        root->add<nova::Toggle>("A");
        sub = root->add<nova::Submenu>("Sub");
        choice = sub->add<nova::Choice>("Mode", std::vector<std::string>{"x", "y", "z"});
        sub->add<nova::Toggle>("C");
        root->add<nova::Toggle>("B");
    }
    ~Tree() {
        delete root; // Submenu owns children; `sub` is owned by root.
    }
};

// 1. Root initialization: setRoot makes the root the current submenu at
//    depth 0 with the first item selected by default.
void test_root_initialization() {
    Tree t;
    nova::MenuManager m;
    int changes = 0;
    m.setChangeCallback([&changes]() { ++changes; });
    m.setRoot(t.root);

    CHECK(m.currentSubmenu() == t.root);
    CHECK(m.depth() == 0);
    CHECK(m.selectedIndex() == 0);
    CHECK(m.current() != nullptr);
    CHECK(m.current()->label() == "A");
    CHECK(changes == 0); // setRoot alone does not fire the change callback
}

// 2. Current menu / item retrieval: current() and currentSubmenu() agree
//    with the tracked selection.
void test_current_menu_and_item() {
    Tree t;
    nova::MenuManager m;
    m.setRoot(t.root);

    m.navigate(nova::MenuManager::Direction::Down); // selection -> "Sub" (index 1)
    CHECK(m.currentSubmenu() == t.root);
    CHECK(m.selectedIndex() == 1);
    CHECK(m.current() == t.sub);
    CHECK(m.current()->type() == nova::MenuItemType::Submenu);

    m.navigate(nova::MenuManager::Direction::Right); // enter Sub
    CHECK(m.currentSubmenu() == t.sub);
    CHECK(m.current() == t.choice);
    CHECK(m.depth() == 1);
}

// 3. Moving the selection up and down changes the selected index.
void test_move_selection_up_down() {
    Tree t;
    nova::MenuManager m;
    m.setRoot(t.root);

    CHECK(m.navigate(nova::MenuManager::Direction::Down) == true);
    CHECK(m.selectedIndex() == 1);
    CHECK(m.navigate(nova::MenuManager::Direction::Down) == true);
    CHECK(m.selectedIndex() == 2);
    CHECK(m.navigate(nova::MenuManager::Direction::Up) == true);
    CHECK(m.selectedIndex() == 1);
    CHECK(m.navigate(nova::MenuManager::Direction::Up) == true);
    CHECK(m.selectedIndex() == 0);
    CHECK(m.navigate(nova::MenuManager::Direction::Up) == true); // wraps (see 4)
    CHECK(m.navigate(nova::MenuManager::Direction::Down) == true);
    CHECK(m.selectedIndex() == 0);
}

// 4. Selection wraps at both ends of the current submenu.
void test_selection_wraps_both_ends() {
    Tree t;
    nova::MenuManager m;
    m.setRoot(t.root); // 3 items: 0, 1, 2

    // From the last item, Down wraps to the first.
    m.navigate(nova::MenuManager::Direction::Down);
    m.navigate(nova::MenuManager::Direction::Down);
    CHECK(m.selectedIndex() == 2);
    CHECK(m.navigate(nova::MenuManager::Direction::Down) == true);
    CHECK(m.selectedIndex() == 0);

    // From the first item, Up wraps to the last.
    CHECK(m.navigate(nova::MenuManager::Direction::Up) == true);
    CHECK(m.selectedIndex() == 2);
}

// 5. Entering a submenu: Right on a selected submenu pushes it and resets
//    the in-submenu selection to 0.
void test_enter_submenu() {
    Tree t;
    nova::MenuManager m;
    m.setRoot(t.root);

    CHECK(m.navigate(nova::MenuManager::Direction::Down) == true); // select "Sub"
    CHECK(m.navigate(nova::MenuManager::Direction::Right) == true);
    CHECK(m.currentSubmenu() == t.sub);
    CHECK(m.depth() == 1);
    CHECK(m.selectedIndex() == 0);
    CHECK(m.current() == t.choice);

    // select() on the submenu also enters it.
    Tree t2;
    nova::MenuManager m2;
    m2.setRoot(t2.root);
    m2.navigate(nova::MenuManager::Direction::Down);
    CHECK(m2.select() == true);
    CHECK(m2.currentSubmenu() == t2.sub);
}

// 6. Returning to the parent: Left pops back and restores the parent's
//    selection; Left at the root is refused.
void test_return_to_parent() {
    Tree t;
    nova::MenuManager m;
    m.setRoot(t.root);

    m.navigate(nova::MenuManager::Direction::Down); // select "Sub" (index 1)
    CHECK(m.navigate(nova::MenuManager::Direction::Right) == true);
    CHECK(m.depth() == 1);

    CHECK(m.navigate(nova::MenuManager::Direction::Left) == true);
    CHECK(m.currentSubmenu() == t.root);
    CHECK(m.depth() == 0);
    CHECK(m.selectedIndex() == 1); // parent selection restored
    CHECK(m.current() == t.sub);

    // At the root there is no parent to return to.
    CHECK(m.navigate(nova::MenuManager::Direction::Left) == false);
    CHECK(m.currentSubmenu() == t.root);
}

// 7. Leaving and re-entering a submenu preserves the selection inside it.
void test_preserves_selection_on_reentry() {
    Tree t;
    nova::MenuManager m;
    m.setRoot(t.root);

    // Enter Sub and move its selection to index 1 ("C").
    m.navigate(nova::MenuManager::Direction::Down);
    m.navigate(nova::MenuManager::Direction::Right);
    m.navigate(nova::MenuManager::Direction::Down);
    CHECK(m.currentSubmenu() == t.sub);
    CHECK(m.selectedIndex() == 1);

    // Leave and come back: the submenu still remembers index 1.
    m.navigate(nova::MenuManager::Direction::Left);
    m.navigate(nova::MenuManager::Direction::Right);
    CHECK(m.currentSubmenu() == t.sub);
    CHECK(m.selectedIndex() == 1);
    CHECK(m.current()->label() == "C");
}

// 8. Empty menus are handled safely: no current item, navigation into/out
//    of the menu is refused, and only Down/Up (no-ops on an empty list)
//    can succeed without producing a current item.
void test_empty_menu_safe() {
    nova::Submenu empty("Empty");
    nova::MenuManager m;
    int changes = 0;
    m.setChangeCallback([&changes]() { ++changes; });
    m.setRoot(&empty);

    CHECK(m.currentSubmenu() == &empty);
    CHECK(m.current() == nullptr);
    CHECK(m.selectedIndex() == 0);

    // No item to enter, activate, or adjust.
    CHECK(m.navigate(nova::MenuManager::Direction::Right) == false);
    CHECK(m.navigate(nova::MenuManager::Direction::Left) == false);
    CHECK(m.select() == false);
    CHECK(m.adjust(1) == false);
    CHECK(m.adjust(-1) == false);

    // Down/Up on an empty menu must not crash; they keep it at 0.
    CHECK(m.navigate(nova::MenuManager::Direction::Down) == true);
    CHECK(m.current() == nullptr);
    CHECK(m.selectedIndex() == 0);
    CHECK(changes >= 0); // callback may fire, must not crash
}

// 9. reset() returns to the root submenu after descending.
void test_reset_returns_to_root() {
    Tree t;
    nova::MenuManager m;
    m.setRoot(t.root);

    m.navigate(nova::MenuManager::Direction::Down);
    m.navigate(nova::MenuManager::Direction::Right);
    CHECK(m.depth() == 1);
    m.reset();
    CHECK(m.currentSubmenu() == t.root);
    CHECK(m.depth() == 0);
}

} // namespace

void runMenuManagerTests() {
    test_root_initialization();
    test_current_menu_and_item();
    test_move_selection_up_down();
    test_selection_wraps_both_ends();
    test_enter_submenu();
    test_return_to_parent();
    test_preserves_selection_on_reentry();
    test_empty_menu_safe();
    test_reset_returns_to_root();
}
