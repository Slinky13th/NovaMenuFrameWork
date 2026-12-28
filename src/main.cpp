// src/main.cpp
//
// Composition root for the standalone (sim) build of NovaMenuFramework.
//
// This is the single place where the pieces are wired together:
//   Logger  -> init
//   Application (modules) + SimBackend (event pump)
//   MenuManager + MenuRenderer -> ImGui overlay (when NOVA_SIM_GUI is set)
//
// Wiring (the only coupling point in the framework):
//   backend.eventBus().onUpdate([&app]{ app.update(); })
//
// With NOVA_SIM_GUI: opens an SDL2+OpenGL3 window with a dark-themed
// ImGui menu overlay driven by the MenuManager data model.
// Without it: runs 3 headless frames + one synthetic key press (original demo).
//
// Scope (single-player / Story Mode only): no game window, no input
// polling, no online features.

#include <iostream>

#include "nova/app/application.hpp"
#include "nova/backends/sim_backend.hpp"
#include "nova/core/logger.hpp"
#include "nova/core/module.hpp"
#include "nova/core/menu.hpp"
#include "nova/core/menu_manager.hpp"
#include "nova/input/input_manager.hpp"
#include "nova/input/keybindings.hpp"
#include "nova/gui/menu_renderer.hpp"
#include "nova/config/config_manager.hpp"

#ifdef NOVA_SIM_GUI
#include <SDL.h>
#endif

namespace {

// A small demo module so the composition root has something observable to
// tick. In a real build this slot is filled by actual feature modules.
class HelloModule : public nova::Module {
public:
    HelloModule() = default;

    std::string name() const override { return "hello"; }

    void onInit() override {
        std::cout << "[hello] module initialized" << std::endl;
        nova::Logger::instance().info("hello module initialized");
    }

    void onUpdate() override {
        ++ticks;
        if (ticks == 1)
            std::cout << "[hello] first update tick" << std::endl;
    }

    void onShutdown() override {
        std::cout << "[hello] module shut down after " << ticks << " tick(s)"
                  << std::endl;
        nova::Logger::instance().info("hello module shut down");
    }

    int ticks = 0;
};

// Build a demo menu tree with various item types.
#ifdef NOVA_SIM_GUI
nova::Submenu* buildDemoMenu() {
    auto* root = new nova::Submenu("Nova Menu");

    // --- Gameplay category ---
    auto* gameplay = new nova::Submenu("Gameplay");
    auto* invincible = gameplay->add<nova::Toggle>("Invincible", false);
    (void)invincible;
    auto* superJump = gameplay->add<nova::Toggle>("Super Jump", false);
    (void)superJump;
    auto* speedMod = gameplay->add<nova::IntRange>("Speed Modifier", 1, 10, 5);
    (void)speedMod;
    root->addRaw(gameplay);

    // --- World category ---
    auto* world = new nova::Submenu("World");
    auto* timeOfDay = world->add<nova::FloatRange>("Time of Day", 0.0f, 24.0f, 12.0f);
    (void)timeOfDay;
    auto* weather = world->add<nova::Choice>("Weather", std::vector<std::string>{"Clear", "Rainy", "Foggy", "Snowy"});
    (void)weather;
    root->addRaw(world);

    // --- Settings category ---
    // --- Keybindings category ---
    auto* keybindings = new nova::Submenu("Keybindings");
    root->addRaw(keybindings);

    // --- Settings category ---
    auto* settings = new nova::Submenu("Settings");
    auto* volume = settings->add<nova::IntRange>("Master Volume", 0, 100, 75);
    (void)volume;
    auto* mouseSens = settings->add<nova::FloatRange>("Mouse Sensitivity", 0.1f, 5.0f, 1.0f);
    (void)mouseSens;
    auto* lang = settings->add<nova::Choice>("Language", std::vector<std::string>{"English", "Japanese", "Spanish"});
    (void)lang;
    root->addRaw(settings);

    return root;
}
#else
nova::Submenu* buildDemoMenu() {
    auto* root = new nova::Submenu("Nova Menu");
    auto* gameplay = new nova::Submenu("Gameplay");
    gameplay->add<nova::Toggle>("Invincible", false);
    gameplay->add<nova::Toggle>("Super Jump", false);
    gameplay->add<nova::IntRange>("Speed Modifier", 1, 10, 5);
    root->addRaw(gameplay);

    auto* world = new nova::Submenu("World");
    world->add<nova::FloatRange>("Time of Day", 0.0f, 24.0f, 12.0f);
    world->add<nova::Choice>("Weather", std::vector<std::string>{"Clear", "Rainy", "Foggy", "Snowy"});
    root->addRaw(world);

    // --- Keybindings category ---
    auto* keybindings = new nova::Submenu("Keybindings");
    root->addRaw(keybindings);

    // --- Settings category ---
    auto* settings = new nova::Submenu("Settings");
    settings->add<nova::IntRange>("Master Volume", 0, 100, 75);
    settings->add<nova::FloatRange>("Mouse Sensitivity", 0.1f, 5.0f, 1.0f);
    settings->add<nova::Choice>("Language", std::vector<std::string>{"English", "Japanese", "Spanish"});
    root->addRaw(settings);

    return root;
}
#endif // NOVA_SIM_GUI

#ifdef NOVA_SIM_GUI
void runGuiDemo() {
    nova::Logger::instance().init("nova_menu.log");
    nova::Logger::instance().info("NovaMenuFramework (sim+gui) starting");

    // Application + modules.
    nova::app::Application app;
    HelloModule* helloRaw = new HelloModule;
    auto hello = std::unique_ptr<nova::Module>(helloRaw);
    if (!app.registry().registerModule(std::move(hello))) {
        std::cerr << "Failed to register demo module." << std::endl;
        return;
    }

    // Menu system.
    auto* rootMenu = buildDemoMenu();
    nova::MenuManager menuMgr;
    menuMgr.setRoot(rootMenu);

    bool menuVisible = true;
    menuMgr.setChangeCallback([&] {
        // Mark all items dirty so they re-render.
        for (auto& item : rootMenu->items()) {
            if (item) item->markDirty();
        }
    });

    // Backend with GUI enabled.
    nova::SimBackend backend;
    backend.enableGui("Nova Menu Demo", 1024, 768);
    backend.setMenuManager(&menuMgr);

    // Config manager for persistence (settings, themes, UI scale).
    nova::config::ConfigManager configMgr;
    if (!configMgr.init("nova_config/", "default")) {
        std::cerr << "Failed to initialize config manager." << std::endl;
    }
    backend.setConfigManager(&configMgr);

    // Input handling.
    nova::InputManager inputMgr;
    inputMgr.attach(backend.eventBus());
    inputMgr.resetToDefaults();

    // Load custom keybindings from config (if any).
    if (configMgr.ready()) {
        nova::input::loadFromConfig(inputMgr, configMgr, "keybindings");
    }

    // Wire the bus.
    backend.eventBus().onUpdate([&app] { app.update(); });
    backend.eventBus().onKeyDown([&](nova::KeyEvent ev) {
        if (!menuVisible) return;

        auto action = inputMgr.actionFor(ev.key);
        if (!action.has_value()) return;
        switch (*action) {
            case nova::NavAction::MoveUp:
                menuMgr.navigate(nova::MenuManager::Direction::Up);
                break;
            case nova::NavAction::MoveDown:
                menuMgr.navigate(nova::MenuManager::Direction::Down);
                break;
            case nova::NavAction::MoveLeft:
                menuMgr.navigate(nova::MenuManager::Direction::Left);
                break;
            case nova::NavAction::MoveRight:
                menuMgr.navigate(nova::MenuManager::Direction::Right);
                break;
            case nova::NavAction::Accept:
                menuMgr.select();
                break;
            case nova::NavAction::Back:
                menuVisible = false;
                break;
            case nova::NavAction::ToggleMenu:
                if (ev.key == nova::KeyCode::F5) {
                    menuVisible = !menuVisible;
                }
                break;
            default:
                break;
        }
    });

    // Toggle menu visibility with F5.
    backend.eventBus().onKeyDown([&](nova::KeyEvent ev) {
        if (ev.key == nova::KeyCode::F5) {
            menuVisible = !menuVisible;
        }
    });

    app.init();
    backend.start();

    // Main loop: run for a fixed number of frames, then exit.
    int frameCount = 0;
    while (backend.running() && frameCount < 10) {
        backend.step();
        ++frameCount;
    }

    backend.stop();
    // Persist final state to config file before shutdown.
    backend.saveConfig();

    // Save custom keybindings to config.
    if (configMgr.ready()) {
        nova::input::saveToConfig(inputMgr, configMgr, "keybindings");
    }
    app.shutdown();

    nova::Logger::instance().info("NovaMenuFramework (sim+gui) finished");
    std::cout << "Gui demo complete: " << helloRaw->ticks << " module tick(s), "
              << frameCount << " frames." << std::endl;
}

#endif // NOVA_SIM_GUI

#ifndef NOVA_SIM_GUI
void runHeadlessDemo() {
    nova::Logger::instance().init("nova_menu.log");
    nova::Logger::instance().info("NovaMenuFramework (sim) starting");

    nova::app::Application app;
    HelloModule* helloRaw = new HelloModule;
    auto hello = std::unique_ptr<nova::Module>(helloRaw);
    if (!app.registry().registerModule(std::move(hello))) {
        std::cerr << "Failed to register demo module 'hello'." << std::endl;
        return;
    }

    nova::SimBackend backend;
    int keyHits = 0;
    backend.eventBus().onUpdate([&app] { app.update(); });
    backend.eventBus().onKeyDown([&](nova::KeyEvent) {
        ++keyHits;
        std::cout << "[input] keyDown injected (total " << keyHits << ")" << std::endl;
    });

    if (!app.init()) {
        std::cerr << "Application failed to initialize." << std::endl;
        return;
    }

    backend.start();
    for (int frame = 0; frame < 3; ++frame)
        backend.step();
    backend.keyDown(); // inject one synthetic key press
    backend.step();

    backend.stop();
    if (!app.shutdown()) {
        std::cerr << "Application failed to shut down cleanly." << std::endl;
        return;
    }

    nova::Logger::instance().info("NovaMenuFramework (sim) finished cleanly");
    std::cout << "Sim run complete: " << helloRaw->ticks << " module tick(s), "
              << keyHits << " key event(s)." << std::endl;
}
#endif // !NOVA_SIM_GUI

} // namespace

int main() {
#ifdef NOVA_SIM_GUI
    runGuiDemo();
#else
    runHeadlessDemo();
#endif
    return 0;
}
