// include/nova/gui/menu_renderer.hpp
//
// Bridges the existing Menu/MenuManager data model to Dear ImGui widgets.
//
// Reads navigation state from MenuManager and renders each MenuItem subclass
// as the appropriate ImGui control (toggle, slider, dropdown, etc.). Handles
// keyboard input mapping so that existing InputManager bindings drive menu
// interaction through ImGui's nav system.

#pragma once
#include <functional>

namespace nova {
class MenuManager;
class Submenu;
class Item;
}

namespace nova::gui {

class MenuRenderer {
public:
    MenuRenderer() = default;

    // Set the MenuManager this renderer draws for. Must be called before draw().
    void setMenuManager(MenuManager* mgr) { manager_ = mgr; }

    // Get the current MenuManager (nullptr if not set).
    MenuManager* getMenuManager() const { return manager_; }

    // Draw the menu overlay. Returns true if the user requested close (Escape).
    bool draw();

    // Dark theme setup (called once after ImGui::CreateContext()).
    static void setupDarkTheme();

private:
    // Render one category (top-level submenu) as a collapsible section.
    void renderCategory(const Submenu* cat, const char* name);

    // Render all items in the current submenu.
    void renderItems();

    // Render individual nova::MenuItem subclasses.
    void renderItem(const nova::Item* item);

    MenuManager* manager_{nullptr};
};

} // namespace nova::gui
