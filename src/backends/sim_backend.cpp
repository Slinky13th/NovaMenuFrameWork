// src/backends/sim_backend.cpp
//
// NovaMenuFramework — Milestone 2, Component 3: Simulation backend.
//
// Member definitions for nova::SimBackend. The class lives in a source
// file (not inline in the header) to match the "header-only except a
// few source-backed classes" convention used for Application, Logger,
// and now the backends.

#include "nova/backends/sim_backend.hpp"

namespace nova {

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
