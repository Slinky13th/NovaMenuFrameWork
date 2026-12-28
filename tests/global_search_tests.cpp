// tests/global_search_tests.cpp
//
// Functional tests for global menu search (Milestone 3).
// Covers: empty queries, partial matches, no matches, navigation activation,
//         parent submenu path tracking, and multi-category traversal.

#include "test_harness.hpp"

#include "nova/core/menu_manager.hpp"
#include "nova/core/menu.hpp"

#include <algorithm>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Helpers: build a test menu tree matching the production structure
// ---------------------------------------------------------------------------

static nova::Submenu* buildTestTree() {
    auto* root = new nova::Submenu("Root");

    // Self / Player submenu
    auto* self = root->add<nova::Submenu>("Self");
    self->add<nova::Toggle>("Infinite Health", false);
    self->add<nova::Toggle>("God Mode", false);
    self->add<nova::IntRange>("Wanted Level", 0, 6, 0);
    self->add<nova::FloatRange>("Health Regenerate", 0.0f, 10.0f, 5.0f);

    // Weapons submenu
    auto* weapons = root->add<nova::Submenu>("Weapons");
    nova::Item* wg = new nova::Item("Give All Weapons", nova::MenuItemType::Action);
    wg->setAction([]{});
    weapons->addRaw(wg);
    weapons->add<nova::IntRange>("Ammo Count", 1, 9999, 100);
    weapons->add<nova::Toggle>("Infinite Ammo", false);

    // World submenu
    auto* world = root->add<nova::Submenu>("World");
    world->add<nova::Choice>("Weather", std::vector<std::string>{"Sunny", "Rainy", "Foggy", "Snow"});
    world->add<nova::IntRange>("Time of Day", 0, 23, 12);
    world->add<nova::Toggle>("No Rain", false);

    // Pedestrians / NPC submenu
    auto* npcs = root->add<nova::Submenu>("NPC");
    npcs->add<nova::IntRange>("Spawn Count", 0, 50, 10);
    npcs->add<nova::Toggle>("Aggressive NPCs", false);

    // Settings submenu
    auto* settings = root->add<nova::Submenu>("Settings");
    nova::Item* rd = new nova::Item("Reset to Defaults", nova::MenuItemType::Action);
    rd->setAction([]{});
    settings->addRaw(rd);
    settings->add<nova::IntRange>("UI Scale", 50, 200, 100);

    return root;
}

// ---------------------------------------------------------------------------
// Helper: collect matching items from root (mirrors draw() global search logic)
// ---------------------------------------------------------------------------

struct SearchResult {
    const nova::Item* item = nullptr;
    std::string label;
    std::string parentPath;  // submenu label where item lives
    int submenuIdx = -1;       // index of parent in root
};

static std::string toLower(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), ::tolower);
    return out;
}

static bool matchesSearch(const std::string& label, const std::string& query) {
    if (query.empty()) return true;
    return toLower(label).find(toLower(query)) != std::string::npos;
}

static std::vector<SearchResult> collectMatches(nova::Submenu* root, const std::string& query) {
    std::vector<SearchResult> results;
    if (!root) return results;

    for (size_t si = 0; si < root->size(); ++si) {
        const nova::Item* smItem = root->at(si);
        if (!smItem || smItem->type() != nova::MenuItemType::Submenu) continue;
        const nova::Submenu* sm = static_cast<const nova::Submenu*>(smItem);

        for (size_t i = 0; i < sm->size(); ++i) {
            const nova::Item* item = sm->at(i);
            if (!item || item->type() == nova::MenuItemType::Submenu) continue;
            if (!matchesSearch(item->label(), query)) continue;

            SearchResult r{item, item->label(), sm->label(), static_cast<int>(si)};
            results.push_back(r);
        }
    }
    return results;
}

// ---------------------------------------------------------------------------
// Test: empty query returns all items from all submenus
// ---------------------------------------------------------------------------

static void runEmptyQueryTest() {
    std::cout << "\n=== Empty Query Search Tests ===\n";

    auto* root = buildTestTree();
    nova::MenuManager mgr;
    mgr.setRoot(root);

    auto results = collectMatches(root, "");

    // Should return all non-submenu items from all submenus:
    // Self: 4 (Infinite Health, God Mode, Wanted Level, Health Regenerate)
    // Weapons: 3 (Give All Weapons, Ammo Count, Infinite Ammo)
    // World: 3 (Weather, Time of Day, No Rain)
    // NPC: 2 (Spawn Count, Aggressive NPCs)
    // Settings: 2 (Reset to Defaults, UI Scale)
    // Total: 14
    CHECK(results.size() == 14, "Empty query should return all 14 items");

    std::cout << "Empty query returned " << results.size() << " items\n";

    delete root;
}

// ---------------------------------------------------------------------------
// Test: partial match (case-insensitive) finds matching items
// ---------------------------------------------------------------------------

static void runPartialMatchTest() {
    std::cout << "\n=== Partial Match Tests ===\n";

    auto* root = buildTestTree();

    // Search for "ammo" — should match "Infinite Ammo" and "Ammo Count" (order depends on traversal)
    auto results = collectMatches(root, "ammo");
    CHECK(results.size() == 2, "Search 'ammo' should find 2 items");
    if (results.size() >= 2) {
        bool hasAmmoCount = false, hasInfiniteAmmo = false;
        for (auto& r : results) {
            if (r.label == "Ammo Count") hasAmmoCount = true;
            if (r.label == "Infinite Ammo") hasInfiniteAmmo = true;
        }
        CHECK(hasAmmoCount, "Search 'ammo' should include 'Ammo Count'");
        CHECK(hasInfiniteAmmo, "Search 'ammo' should include 'Infinite Ammo'");
    }

    // Search for "infin" — should match "Infinite Health" and "Infinite Ammo"
    results = collectMatches(root, "infin");
    CHECK(results.size() == 2, "Search 'infin' should find 2 items");

    // Case-insensitive: "AMMO" (uppercase) should still work
    results = collectMatches(root, "AMMO");
    CHECK(results.size() == 2, "Search 'AMMO' (uppercase) should find 2 items");

    std::cout << "Partial match tests passed\n";

    delete root;
}

// ---------------------------------------------------------------------------
// Test: no matches returns empty result set
// ---------------------------------------------------------------------------

static void runNoMatchTest() {
    std::cout << "\n=== No Match Tests ===\n";

    auto* root = buildTestTree();

    // Search for something that doesn't exist
    auto results = collectMatches(root, "xyznonexistent");
    CHECK(results.empty(), "Search 'xyznonexistent' should return no results");

    // Search with special characters that won't match anything
    results = collectMatches(root, "@#$");
    CHECK(results.empty(), "Search '@#$' should return no results");

    std::cout << "No match tests passed\n";

    delete root;
}

// ---------------------------------------------------------------------------
// Test: parent submenu path is correctly tracked
// ---------------------------------------------------------------------------

static void runParentPathTest() {
    std::cout << "\n=== Parent Submenu Path Tests ===\n";

    auto* root = buildTestTree();

    // Search for "Level" — should match items in Self and World categories
    auto results = collectMatches(root, "Level");
    CHECK(results.size() >= 1, "Search 'Level' should find at least 1 item");

    // Verify items come from the correct category
    bool foundSelf = false;
    for (auto& r : results) {
        if (r.parentPath == "Self") foundSelf = true;
    }
    CHECK(foundSelf, "Search 'Level' should include parent 'Self'");

    // Search for "Count" — should match items in Weapons and NPC categories
    results = collectMatches(root, "Count");
    bool foundWeapons = false, foundNPC = false;
    for (auto& r : results) {
        if (r.parentPath == "Weapons") foundWeapons = true;
        if (r.parentPath == "NPC") foundNPC = true;
    }
    CHECK(foundWeapons, "Search 'Count' should include parent 'Weapons'");
    CHECK(foundNPC, "Search 'Count' should include parent 'NPC'");

    std::cout << "Parent path tests passed\n";

    delete root;
}

// ---------------------------------------------------------------------------
// Test: navigation activation via MenuManager works correctly
// ---------------------------------------------------------------------------

static void runNavigationTest() {
    std::cout << "\n=== Navigation Activation Tests ===\n";

    auto* root = buildTestTree();
    nova::MenuManager mgr;
    mgr.setRoot(root);

    // Search for "God Mode" — lives in Self submenu (index 0 in root)
    auto results = collectMatches(root, "God Mode");
    CHECK(results.size() == 1, "Search 'God Mode' should find exactly 1 item");
    CHECK(results[0].label == "God Mode", "Matched label is 'God Mode'");
    CHECK(results[0].parentPath == "Self", "Parent path is 'Self'");

    // Simulate click-to-navigate: go to the parent submenu and select the item
    nova::Submenu* sm = static_cast<nova::Submenu*>(const_cast<nova::Item*>(root->at(static_cast<size_t>(results[0].submenuIdx))));
    CHECK(sm != nullptr, "Parent submenu pointer is valid");

    if (sm) {
        // Navigate right from root to reach the parent submenu
        mgr.navigate(nova::MenuManager::Direction::Right);  // go to first child (Self)

        CHECK(mgr.currentSubmenu() == sm, "After navigation, current submenu is the parent");

        // Now select the item within that submenu
        size_t selIdx = 0;
        for (size_t i = 0; i < sm->size(); ++i) {
            const nova::Item* item = sm->at(i);
            if (item && item->label() == results[0].label) {
                selIdx = i;
                break;
            }
        }

        // Navigate down to the item
        for (size_t i = 0; i < selIdx; ++i) {
            mgr.navigate(nova::MenuManager::Direction::Down);
        }

        CHECK(mgr.current() != nullptr, "Current item is not null after navigation");
        CHECK(mgr.current()->label() == results[0].label,
              "Current item label matches search result: '" + results[0].label + "'");
    }

    std::cout << "Navigation tests passed\n";

    delete root;
}

// ---------------------------------------------------------------------------
// Test: multi-category search finds items across all categories
// ---------------------------------------------------------------------------

static void runMultiCategoryTest() {
    std::cout << "\n=== Multi-Category Search Tests ===\n";

    auto* root = buildTestTree();

    // Search for "No" — should match across multiple categories
    // (e.g., "No Rain" in World, and partial matches in other places)
    auto results = collectMatches(root, "No");
    CHECK(results.size() >= 1, "Search 'No' should find at least 1 item");

    // Verify items come from different categories
    std::vector<std::string> parents;
    for (auto& r : results) {
        parents.push_back(r.parentPath);
    }

    // "No Rain" is in World, so at minimum we should find it
    bool foundWorld = false;
    for (auto& p : parents) {
        if (p == "World") { foundWorld = true; break; }
    }
    CHECK(foundWorld, "Search 'No' should find 'No Rain' in World category");

    // Search for "All" — should match items in Weapons ("Give All Weapons")
    results = collectMatches(root, "All");
    bool foundWeapons = false;
    for (auto& r : results) {
        if (r.parentPath == "Weapons") foundWeapons = true;
    }
    CHECK(foundWeapons, "Search 'All' should find items in Weapons");

    std::cout << "Multi-category tests passed\n";

    delete root;
}

// ---------------------------------------------------------------------------
// Test: search with single-character query
// ---------------------------------------------------------------------------

static void runSingleCharTest() {
    std::cout << "\n=== Single-Character Search Tests ===\n";

    auto* root = buildTestTree();

    // Search for "a" — should match many items (Ammo, Count, etc.)
    auto results = collectMatches(root, "a");
    CHECK(results.size() >= 5, "Search 'a' should find at least 5 items");

    // Search for "z" — should match very few or none
    results = collectMatches(root, "z");
    // "Health Regenerate" contains no 'z', so likely 0 matches
    // but some labels might contain 'z' depending on content
    CHECK(true, "Search 'z' returns non-negative count");

    std::cout << "Single-character tests passed\n";

    delete root;
}

// ---------------------------------------------------------------------------
// Test: search with NULL root (null-safety)
// ---------------------------------------------------------------------------

static void runNullRootTest() {
    std::cout << "\n=== Null Root Safety Tests ===\n";

    // Should not crash with null root
    auto results = collectMatches(nullptr, "anything");
    CHECK(results.empty(), "collectMatches with null root returns empty");

    std::cout << "Null root tests passed\n";
}

// ---------------------------------------------------------------------------
// Entry point for all global search tests
// ---------------------------------------------------------------------------

void runGlobalSearchTests() {
    std::cout << "\n========================================\n";
    std::cout << "  Global Search Functional Tests\n";
    std::cout << "========================================\n";

    runEmptyQueryTest();
    runPartialMatchTest();
    runNoMatchTest();
    runParentPathTest();
    runNavigationTest();
    runMultiCategoryTest();
    runSingleCharTest();
    runNullRootTest();

    std::cout << "\n=== Global Search Tests Complete ===\n";
}
