// include/nova/backends/sim_backend.hpp
//
// NovaMenuFramework — Milestone 2, Components 3+5: Simulation backend.
//
// A deterministic, GTA-free backend for running and testing the menu
// framework standalone. It owns an EventBus (inherited from Backend)
// and exposes keyDown()/keyRepeat() hooks so tests and the composition
// root in main.cpp can simulate user input without a game window.
//
// When GUI mode is enabled, SimBackend creates an SDL2+OpenGL3 window
// and drives the ImGui-based menu overlay as its draw subscriber.
//
// Design notes:
//   - step() (inherited) fires onUpdate then onDraw on the bus.
//   - keyDown()/keyRepeat()/keyUp() fire the corresponding bus event
//     carrying a KeyEvent (key + input source).
//   - The backend fires unconditionally while running; if no subscriber
//     is attached, the EventBus no-ops safely.
//
// Scope (single-player / Story Mode only): no game window, no input
// polling, no online features.

#pragma once
#include "nova/core/backend.hpp"

namespace nova::gui {
class SdlRenderer;
class MenuRenderer;
}

namespace nova::config {
class ConfigManager;
}

namespace nova {

// SimBackend: a deterministic, GTA-free backend.
//
// Usage (headless / test mode):
//   SimBackend backend;
//   backend.eventBus().onUpdate([]{ ... });
//   backend.eventBus().onDraw([]{ ... });
//   backend.start();
//   backend.keyDown();           // fire a synthetic key press
//   backend.step();              // one frame: update + draw
//   backend.stop();
//
// Usage (GUI mode):
//   SimBackend backend;
//   backend.enableGui("Nova Menu", 800, 600);
//   backend.setMenuManager(&menuMgr);
//   backend.start();
//   while (backend.running()) {
//       backend.step();          // polls input, runs bus, renders ImGui
//   }
//   backend.stop();
class SimBackend : public Backend {
public:
    SimBackend();
    ~SimBackend() override;

    std::string name() const override { return "sim"; }

    // Fire a synthetic key-down event on the bus carrying the given key
    // and input source. Fired unconditionally (the sim backend models
    // "the user pressed a key right now"), so a test can inject input
    // before start() to verify bus wiring.
    void keyDown(KeyCode key = KeyCode::Enter, InputSource source = InputSource::Keyboard);

    // Fire a synthetic key-repeat event on the bus, mirroring keyDown().
    void keyRepeat(KeyCode key = KeyCode::Enter, InputSource source = InputSource::Keyboard);

    // Fire a synthetic key-up event on the bus, mirroring keyDown().
    void keyUp(KeyCode key = KeyCode::Enter, InputSource source = InputSource::Keyboard);

    // Enable GUI mode with an SDL2+OpenGL3 window.
    // Must be called before start(). title, width, height are passed to SDL.
    // Returns true if GUI was successfully initialized, false otherwise.
    bool enableGui(const char* title, int width, int height);

    // Set the MenuManager for the GUI overlay. Required when GUI is enabled.
    void setMenuManager(class MenuManager* mgr);

    // Get the current MenuManager (nullptr if not set).
    class MenuManager* getMenuManager() const { return menuMgr_; }

    // Set the ConfigManager for config persistence.
    void setConfigManager(class config::ConfigManager* cfg);

    // Save all renderer state to config (call before shutdown).
    void saveConfig();

    // True when GUI mode is active (window is running).
    bool guiActive() const { return guiActive_; }

    // stepBegin/stepEnd are used in GUI mode to poll events and render.
    void stepBegin();
    void stepEnd();

private:
    gui::SdlRenderer* renderer_{nullptr};
    gui::MenuRenderer* menu_renderer_{nullptr};
    class MenuManager* menuMgr_{nullptr};
    class config::ConfigManager* config_{nullptr};
    bool guiActive_{false};
};

} // namespace nova
