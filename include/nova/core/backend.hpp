// include/nova/core/backend.hpp
//
// NovaMenuFramework — Milestone 2, Component 3: Backend Interface.
//
// Abstract, GTA-independent backend base class. A backend is the thing
// that pumps frames: it owns (or fronts) the event bus that the rest of
// the framework listens on, and it drives one update + one draw per frame
// via step().
//
// Scope (single-player / Story Mode only): the core knows nothing about
// the GTA process, the Script Hook V SDK, nor about online/anti-cheat.
// A real game backend (a future component) subclasses this base exactly
// like SimBackend does, so no core code ever changes when the backend
// does.
//
// The Backend is the host of the event bus: the composition root wires
//   bus.onUpdate([&app]{ app.update(); })
// so the application (modules) tick in registration order, and the
// future GUI component will occupy bus.onDraw as its single subscriber.
// The bus is a single-slot-per-event design, so the backend (and whoever
// composes it) must be the sole subscriber.

#pragma once
#include "nova/core/events.hpp"
#include "nova/core/logger.hpp"

#include <string>

namespace nova {

// Abstract backend base.
//
// Lifecycle:
//   start()  -> idempotent; logs an info line when transitioning to
//               running. No-op if already running.
//   step()   -> template method: fires bus.fireUpdate() then
//               bus.fireDraw() exactly once, only while running.
//               Subclasses cannot override the ordering; they hook in
//               via the virtual stepBegin()/stepEnd() seam (default no-ops).
//   stop()   -> idempotent; logs an info line when transitioning to
//               stopped. No-op if not running.
//
// A backend without a running state (e.g. one driven by an external
// main loop) simply calls start() once and lets the external loop call
// step().
class Backend {
public:
    Backend() = default;
    virtual ~Backend() = default;

    Backend(const Backend&) = delete;
    Backend& operator=(const Backend&) = delete;

    // Human-readable backend name, used in logs and the menu's about box.
    // Example: "sim", "gta" (future), "null" (test).
    virtual std::string name() const = 0;

    // Transition to running. Idempotent: a second call is a no-op.
    // Logs an info line only on the actual transition.
    void start() {
        if (running_)
            return;
        running_ = true;
        Logger::instance().info("backend [" + name() + "]: started");
    }

    // Transition to stopped. Idempotent: a no-op when already stopped.
    // Logs an info line only on the actual transition.
    void stop() {
        if (!running_)
            return;
        running_ = false;
        Logger::instance().info("backend [" + name() + "]: stopped");
    }

    // Drive one frame: fire the update subscribers, then the draw
    // subscribers. A no-op unless the backend is running.
    //
    // Subclasses that need to do real per-frame work (e.g. poll the
    // game window, pump an OS event queue) override stepBegin() and/or
    // stepEnd() — the ordering guarantee (update before draw) is kept
    // by the base class.
    void step() {
        if (!running_)
            return;
        stepBegin();
        bus_.fireUpdate();
        bus_.fireDraw();
        stepEnd();
    }

    // True between start() and stop().
    bool running() const { return running_; }

    // The event bus this backend fronts. The composition root wires
    // application/GUI subscriptions onto it before calling start().
    EventBus& eventBus() { return bus_; }

protected:
    // Per-frame seams for subclasses. Default: no-op.
    virtual void stepBegin() {}
    virtual void stepEnd() {}

    // Internal bus access for subclasses (e.g. SimBackend firing key
    // events). The public accessor is eventBus().
    EventBus& bus() { return bus_; }

private:
    EventBus bus_;
    bool running_{false};
};

} // namespace nova
