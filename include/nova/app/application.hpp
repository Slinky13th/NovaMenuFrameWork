#pragma once
#include "nova/core/module_registry.hpp"

namespace nova {
namespace app {

// Application is the central lifecycle controller of the framework.
// It owns a ModuleRegistry and coordinates the module lifecycle:
//
//   init()      -> onInit()      all modules, registration order
//   update()    -> onUpdate()    all enabled modules, registration order
//   shutdown()  -> onShutdown()  all enabled modules, reverse registration
//                                order (last initialized, first destroyed)
//
// Failure handling:
//   - If a module's onInit() throws during init(), every module that
//     became enabled (including the failing one) is shut down in reverse
//     order and init() returns false.
//   - If a module's onShutdown() throws during shutdown(), the remaining
//     modules are still shut down and shutdown() returns false.
//   - Exceptions from onUpdate() propagate to the caller.
//
// State transitions are safe in any order: init() is idempotent while
// running, shutdown() is a no-op when not running, and update() is a
// no-op unless the application is running. This mirrors the Logger
// init()/ready_ convention (init reports success, a state query
// reflects it).
class Application {
public:
    Application();
    ~Application();

    // The application owns its modules (via the registry).
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // Enable (onInit) every registered module, in registration order.
    // Returns true on success, false if a module's onInit() throws
    // (all modules are then disabled again). Idempotent while running.
    bool init();

    // Drive one update tick (onUpdate) for every enabled module.
    // A no-op unless the application is running.
    void update();

    // Disable (onShutdown) every enabled module, in reverse registration
    // order. Returns true if every onShutdown() completed, false if any
    // threw (the remaining modules are still shut down). A no-op when
    // not running (returns true).
    bool shutdown();

    // Whether the application is running (init succeeded and shutdown
    // has not been called since).
    bool running() const { return ready_; }

    // The registry owned by the application. Modules are registered
    // here before init().
    ModuleRegistry& registry() { return registry_; }
    const ModuleRegistry& registry() const { return registry_; }

private:
    ModuleRegistry registry_;
    bool ready_ = false;
};

} // namespace app
} // namespace nova
