// include/nova/backends/sim_backend.hpp
//
// NovaMenuFramework — Milestone 2, Component 3: Simulation backend.
//
// A deterministic, GTA-free backend for running and testing the menu
// framework standalone. It owns an EventBus (inherited from Backend)
// and exposes keyDown()/keyRepeat() hooks so tests and the composition
// root in main.cpp can simulate user input without a game window.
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

namespace nova {

// SimBackend: a deterministic, GTA-free backend.
//
// Usage:
//   SimBackend backend;
//   backend.eventBus().onUpdate([]{ ... });
//   backend.eventBus().onDraw([]{ ... });
//   backend.start();
//   backend.keyDown();           // fire a synthetic key press
//   backend.step();              // one frame: update + draw
//   backend.stop();
class SimBackend : public Backend {
public:
    SimBackend() = default;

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

protected:
    // stepBegin/stepEnd are intentionally empty in the sim backend:
    // the bus is the only per-frame work, and it is fired by the base
    // class in the correct order (update before draw).
};

} // namespace nova
