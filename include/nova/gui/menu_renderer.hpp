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
#include <string>
#include <vector>

#include "nova/core/types.hpp"

#ifdef NOVA_SIM_GUI
#include "imgui.h"
#endif

namespace nova {
class MenuManager;
class Submenu;
class Item;
enum class MenuItemType;
enum class KeyCode;
class InputManager;
}

namespace nova::config {
class ConfigManager;
}

// notification.hpp is self-contained (manages its own namespace); include it
// outside the nova::gui block to avoid leaking into system headers.
#include "nova/gui/notification.hpp"

namespace nova::gui {

// ---------------------------------------------------------------------------
// MenuState — runtime toggle/stepper state for all card controls.
// Populated from the menu tree at init; mutated in-place by ImGui widgets.
// Backend hooks should read/write these fields to persist game-state changes.
// ---------------------------------------------------------------------------

struct MenuState {
    // --- Card 1: Self / Gameplay ------------------------------------------
    bool godmode_enabled            = false;
    bool no_ragdoll_enabled         = false;
    float run_speed_multiplier      = 1.0f;
    float swim_speed_multiplier     = 1.0f;
    float health                    = 200.0f;
    float armor                     = 0.0f;

    // --- Card 2: Weapons ---------------------------------------------------
    bool infinite_ammo_enabled      = false;
    bool no_recoil_enabled          = false;
    bool rapid_fire_enabled         = false;
    float weapon_damage_multiplier  = 1.0f;
    float reload_speed_multiplier   = 1.0f;
    int   ammo_count                = 500;

    // --- Card 3: World -----------------------------------------------------
    bool freeze_time_enabled        = false;
    float gravity_scale             = 1.0f;
    float time_factor               = 1.0f;
    int   weather_index             = 0;

    // --- Card 4: Player ----------------------------------------------------
    int   wanted_level              = 0;
    bool  spectate_enabled          = false;
    int   spectate_target           = 0;
    float move_speed_multiplier     = 1.0f;
    float jump_force_multiplier     = 1.0f;

    // --- Reset all to defaults ---------------------------------------------
    void reset() {
        godmode_enabled            = false;
        no_ragdoll_enabled         = false;
        run_speed_multiplier       = 1.0f;
        swim_speed_multiplier      = 1.0f;
        health                     = 200.0f;
        armor                      = 0.0f;
        infinite_ammo_enabled      = false;
        no_recoil_enabled          = false;
        rapid_fire_enabled         = false;
        weapon_damage_multiplier   = 1.0f;
        reload_speed_multiplier    = 1.0f;
        ammo_count                 = 500;
        freeze_time_enabled        = false;
        gravity_scale              = 1.0f;
        time_factor                = 1.0f;
        weather_index              = 0;
        wanted_level               = 0;
        spectate_enabled           = false;
        spectate_target            = 0;
        move_speed_multiplier      = 1.0f;
        jump_force_multiplier      = 1.0f;
    }
};

// ---------------------------------------------------------------------------
// MenuRenderer — ImGui overlay for the NovaMenu mod menu.
// Lives in nova::gui alongside MenuState so it can reference both directly.
// ---------------------------------------------------------------------------

class MenuRenderer {
public:
    MenuRenderer() = default;

    // Set the MenuManager this renderer draws for. Must be called before draw().
    void setMenuManager(nova::MenuManager* mgr) { manager_ = mgr; }

    // Get the current MenuManager (nullptr if not set).
    nova::MenuManager* getMenuManager() const { return manager_; }

    // Set the config manager for UI scale, theme, and persistence.
    void setConfigManager(nova::config::ConfigManager* cfg) { config_ = cfg; }

    // Load config values into runtime state (called once after init).
    void loadConfig();

    // Save runtime state to config (call when settings change or on close).
    void saveConfig() const;

    // Reset all MenuState fields to defaults and notify.
    void resetToDefaults();

    // Draw the menu overlay. Returns true if the user requested close (X button).
    bool draw();

    // Dark theme setup (called once after ImGui::CreateContext()).
    static void setupDarkTheme();

    // Available themes for the theme selector.
    static const std::vector<std::string>& getAvailableThemes();

    // Apply UI scale from ui_scale_pct_ to the current font.
    void applyUIScale();

    // Render the keybindings editor panel.
    void renderKeybindingEditor(const ImVec2& winPos, float winW, float availH);

    // Set a callback invoked when the reset-to-default button is pressed.
    using ResetCallback = std::function<void()>;
    void setResetCallback(ResetCallback cb) { reset_callback_ = std::move(cb); }

    // Set the InputManager for keybinding queries (optional).
    void setInputManager(nova::InputManager* mgr) { input_mgr_ = mgr; }

    // --- GUI polish ----------------------------------------------------------

    // Set category descriptions for tooltip display.
    using CategoryDescriptionMap = std::unordered_map<std::string, std::string>;
    void setCategoryDescriptions(const CategoryDescriptionMap& desc) {
        category_descriptions_ = desc;
    }

    // Get the category descriptions (for external consumers).
    const CategoryDescriptionMap& getCategoryDescriptions() const {
        return category_descriptions_;
    }

    // Set a callback invoked when a confirmation dialog is confirmed.
    using ConfirmCallback = std::function<void()>;
    void setConfirmCallback(ConfirmCallback cb) { confirm_callback_ = std::move(cb); }

    // Show a confirmation dialog (blocks ImGui until dismissed).
    void showConfirmationDialog(const std::string& title, const std::string& message, const std::string& confirmText = "Confirm");

    // Draw the confirmation dialog modal (called internally by draw()).
    void drawConfirmationDialog();

    // Set keyboard shortcut hints for features (feature ID → display text like "F5").
    using ShortcutMap = std::unordered_map<std::string, std::string>;
    void setFeatureShortcuts(const ShortcutMap& shortcuts) { shortcuts_ = shortcuts; }

    // Get the current shortcut map.
    const ShortcutMap& getFeatureShortcuts() const { return shortcuts_; }

    // Get feature counts by category (used by sidebar rendering).
    // Returns map of category name → enabled count.
    std::unordered_map<std::string, int> getCategoryCounts() const;

    // Set the list of category names for sidebar rendering.
    void setCategoryNames(const std::vector<std::string>& names) {
        category_names_ = names;
    }

    // Get the category names.
    const std::vector<std::string>& getCategoryNames() const { return category_names_; }

    // Toggle a category's expanded state (for persistent sidebar state).
    void setCategoryExpanded(const std::string& category, bool expanded) {
        category_expanded_[category] = expanded;
    }

    // Get the expanded state for a category (default: expanded).
    bool isCategoryExpanded(const std::string& category) const {
        auto it = category_expanded_.find(category);
        return it != category_expanded_.end() ? it->second : true;
    }

    // --- Phase 5: Online Tab & Cherax-style Online UI Integration ------------

    struct SessionInfoDisplay {
        std::string sessionType{"None"};
        int currentPlayers{0};
        int maxPlayers{30};
        bool isHost{false};
        bool isInviteOnly{false};
        bool isPublic{true};
    };

    // Refresh player list & synchronize Online tab state.
    void syncOnlineState();

    // True when the active submenu is "Online".
    bool isOnlineTabActive() const;

    // Return connected player names from PlayerList.
    std::vector<std::string> getOnlinePlayerNames() const;

    // Select a player by index in the Online player dropdown (bounds-safe).
    bool selectOnlinePlayer(std::size_t index);
    std::size_t selectedOnlinePlayerIndex() const { return selected_online_player_idx_; }
    std::string selectedOnlinePlayerName() const;

    // Snapshot of real-time session info from OnlineState.
    SessionInfoDisplay getSessionInfoDisplay() const;

    /** Execute an online feature by ID with automatic fallback and UI error notification. */
    bool triggerOnlineFeature(const std::string& featureId, float deltaTime = 0.5f);

    /** Bind OnlineState native failure callbacks to the MenuRenderer toast NotificationManager. */
    void bindOnlineErrorNotifications();

    /** Access the UI NotificationManager (for toast alerts and verification). */
    NotificationManager& notifications() { return notifications_; }
    const NotificationManager& notifications() const { return notifications_; }

private:
    // Render one category (top-level submenu) as a collapsible section.
    void renderCategory(const nova::Submenu* cat, const char* name);

    // Render all items in the current submenu.
    void renderItems();

    // Render individual nova::MenuItem subclasses.
    void renderItem(const nova::Item* item);

    // Sync helpers: map visible items to MenuState fields by category + type index.
    int getStateFieldIndex(int catIdx, nova::MenuItemType type, int localIdx) const;

    nova::MenuManager* manager_{nullptr};
    nova::config::ConfigManager* config_{nullptr};
    std::string search_;
    MenuState menu_state_;  // runtime toggle/stepper state for all card controls

    // UI scale as percentage (default 100).
    int ui_scale_pct_{100};

    // Currently selected theme name.
    std::string current_theme_{"Nova Dark"};

    // Reset-to-default callback (externally registered).
    ResetCallback reset_callback_{nullptr};

    // Notification manager for toast messages.
    NotificationManager notifications_;

    // InputManager reference for keybinding queries (set via setInputManager).
    nova::InputManager* input_mgr_{nullptr};

private:

    // Keybinding editor state (reassign / add modes).
    int reassign_idx_{-1};
    KeyCode reassign_key_{KeyCode::Unknown};
    bool add_mode_{false};
    KeyCode add_key_{KeyCode::Unknown};
    std::string add_action_;

    // GUI polish state --------------------------------------------------------

    // Confirmation dialog state.
    bool show_confirmation_{false};
    std::string confirmation_title_;
    std::string confirmation_message_;
    std::string confirmation_confirm_text_;
    ConfirmCallback confirm_callback_{nullptr};

    // Category descriptions for tooltips.
    CategoryDescriptionMap category_descriptions_;

    // Keyboard shortcut hints (feature ID → display text).
    ShortcutMap shortcuts_;

    // Sidebar category state.
    std::vector<std::string> category_names_;
    std::unordered_map<std::string, bool> category_expanded_;

    // Phase 5: Online tab state
    std::size_t selected_online_player_idx_{0};
    std::vector<std::string> cached_online_players_;
};

// Convert a KeyCode enum value to a human-readable string for display.
std::string KeyCodeToString(KeyCode key);

} // namespace nova::gui
