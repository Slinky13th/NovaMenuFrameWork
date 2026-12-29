// src/backends/sim_backend.cpp
//
// NovaMenuFramework — Milestone 2, Components 3+5: Simulation backend.
//
// Member definitions for nova::SimBackend. The class lives in a source
// file (not inline in the header) to match the "header-only except a
// few source-backed classes" convention used for Application, Logger,
// and now the backends.

#include "nova/backends/sim_backend.hpp"
#include "nova/core/menu_manager.hpp"

#if NOVA_HAS_SDL2
#include "nova/gui/sdl_renderer.hpp"
#include <SDL.h>
#endif

#if NOVA_SIM_GUI
#include "nova/gui/menu_renderer.hpp"
#endif

namespace nova {

SimBackend::SimBackend() = default;
SimBackend::~SimBackend() {
#if NOVA_HAS_SDL2
    if (renderer_) {
        renderer_->destroy();
        delete renderer_;
        renderer_ = nullptr;
    }
#endif
#if NOVA_SIM_GUI
    if (menu_renderer_) {
        delete menu_renderer_;
        menu_renderer_ = nullptr;
    }
#endif
}

bool SimBackend::enableGui(const char* title, int width, int height) {
#if NOVA_HAS_SDL2
    guiActive_ = true;
    renderer_ = new gui::SdlRenderer();
    if (!renderer_->create(title, width, height)) {
        guiActive_ = false;
        delete renderer_;
        renderer_ = nullptr;
        return false;
    }
    return true;
#else
    (void)title; (void)width; (void)height;
    guiActive_ = false;
    return false;
#endif
}

void SimBackend::setMenuManager(MenuManager* mgr) {
    menuMgr_ = mgr;
}

void SimBackend::setConfigManager(config::ConfigManager* cfg) {
    config_ = cfg;
}

void SimBackend::saveConfig() {
    if (!menuMgr_ || !config_) return;
    // Use the persistent menu_renderer_ instance (created in stepEnd) so we
    // save the user-modified state, not fresh defaults from a temporary.
#if NOVA_SIM_GUI
    if (menu_renderer_) {
        menu_renderer_->setConfigManager(config_);
        menu_renderer_->saveConfig();
    }
#endif
}

#if NOVA_HAS_SDL2
void SimBackend::stepBegin() {
    if (!renderer_) return;
    renderer_->pollEvents();
    renderer_->beginFrame();
}

void SimBackend::stepEnd() {
    if (!renderer_) return;
    // Render GUI overlay if menu manager is set.
#if NOVA_SIM_GUI
    if (menuMgr_ && guiActive_) {
        if (!menu_renderer_) {
            menu_renderer_ = new gui::MenuRenderer();
            menu_renderer_->setMenuManager(menuMgr_);
            menu_renderer_->setConfigManager(config_);
            menu_renderer_->loadConfig();
        }
        menu_renderer_->draw();
        // Persist runtime state to config each frame.
        if (config_) {
            menu_renderer_->saveConfig();
        }
    }
#endif
    renderer_->endFrame();
    renderer_->swapBuffers();
}
#else
void SimBackend::stepBegin() {}
void SimBackend::stepEnd() {}
#endif

// Fire a synthetic key-down event on the bus carrying the key/source.
// Unconditional: the sim backend models "the user pressed a key right
// now", so this works even before start() (useful for tests that verify
// bus wiring).
void SimBackend::keyDown(KeyCode key, InputSource source) {
    bus().fireKeyDown(KeyEvent{key, source});
}

// Fire a synthetic key-repeat event on the bus. Unconditional, mirroring
// keyDown().
void SimBackend::keyRepeat(KeyCode key, InputSource source) {
    bus().fireKeyRepeat(KeyEvent{key, source});
}

// Fire a synthetic key-up event on the bus, mirroring keyDown().
void SimBackend::keyUp(KeyCode key, InputSource source) {
    bus().fireKeyUp(KeyEvent{key, source});
}

} // namespace nova
