// src/main.cpp
//
// Composition root for the standalone (sim) build of NovaMenuFramework.
//
// This is the single place where the pieces are wired together:
//   Logger  -> init
//   Application (modules) + SimBackend (event pump)
//
// Wiring (the only coupling point in the framework):
//   backend.eventBus().onUpdate([&app]{ app.update(); })
//
// SimBackend is the host: it fires onUpdate then onDraw per step(), and
// the application ticks in module registration order. keyDown() /
// keyRepeat() inject synthetic input so the demo is observable without a
// game window.
//
// Scope (single-player / Story Mode only): no game window, no input
// polling, no online features.

#include <iostream>

#include "nova/app/application.hpp"
#include "nova/backends/sim_backend.hpp"
#include "nova/core/logger.hpp"
#include "nova/core/module.hpp"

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

} // namespace

int main() {
    // 1. Logger: file-backed log for the run (no-op before init).
    nova::Logger::instance().init("nova_menu.log");
    nova::Logger::instance().info("NovaMenuFramework (sim) starting");

    // 2. Application: host for feature modules.
    nova::app::Application app;
    // Heap-allocated: the application (via its registry) owns and deletes
    // modules. helloRaw is kept so the demo output can read module state.
    HelloModule* helloRaw = new HelloModule;
    auto hello = std::unique_ptr<nova::Module>(helloRaw);
    if (!app.registry().registerModule(std::move(hello))) {
        std::cerr << "Failed to register demo module 'hello'." << std::endl;
        return 1;
    }

    // 3. Backend: the frame pump. SimBackend owns the event bus.
    nova::SimBackend backend;

    // 4. Composition seam: the bus drives the application each frame.
    int keyHits = 0;
    backend.eventBus().onUpdate([&app] { app.update(); });
    backend.eventBus().onKeyDown([&](nova::KeyEvent) {
        ++keyHits;
        std::cout << "[input] keyDown injected (total " << keyHits << ")"
                  << std::endl;
    });

    // 5. Run: init -> start -> a few frames -> stop -> shutdown.
    if (!app.init()) {
        std::cerr << "Application failed to initialize." << std::endl;
        return 1;
    }

    backend.start();
    for (int frame = 0; frame < 3; ++frame)
        backend.step();
    backend.keyDown(); // inject one synthetic key press
    backend.step();

    backend.stop();
    if (!app.shutdown()) {
        std::cerr << "Application failed to shut down cleanly." << std::endl;
        return 1;
    }

    nova::Logger::instance().info("NovaMenuFramework (sim) finished cleanly");
    std::cout << "Sim run complete: " << helloRaw->ticks << " module tick(s), "
              << keyHits << " key event(s)." << std::endl;
    return 0;
}
