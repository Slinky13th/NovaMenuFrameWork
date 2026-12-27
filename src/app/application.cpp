// src/app/application.cpp
//
// Implementation of nova::app::Application (Milestone 2, Component 2).

#include "nova/app/application.hpp"

#include <string>
#include <vector>

namespace nova {
namespace app {

namespace {

// Disable every enabled module in reverse registration order.
// Exceptions from onShutdown() are swallowed (cleanup must continue)
// and counted; returns the number of modules whose onShutdown() threw.
// ModuleRegistry::disable() marks the module disabled before invoking
// onShutdown(), so module state stays consistent even after a throw.
int disableEnabledReverse(ModuleRegistry& reg) {
    std::vector<std::string> enabled;
    for (const auto& name : reg.orderedNames()) {
        Module* m = reg.find(name);
        if (m != nullptr && m->isEnabled())
            enabled.push_back(name);
    }
    int failures = 0;
    for (auto it = enabled.rbegin(); it != enabled.rend(); ++it) {
        try {
            reg.disable(*it);
        } catch (...) {
            ++failures;
        }
    }
    return failures;
}

} // namespace

Application::Application() = default;

Application::~Application() {
    // shutdown() is exception-safe internally, so this is also safe
    // during stack unwinding.
    if (ready_)
        shutdown();
}

bool Application::init() {
    if (ready_)
        return true; // already running: idempotent no-op
    for (const auto& name : registry_.orderedNames()) {
        Module* m = registry_.find(name);
        if (m == nullptr || m->isEnabled())
            continue;
        try {
            registry_.enable(name);
        } catch (...) {
            // A module's onInit() threw. ModuleRegistry::enable() had
            // already marked it enabled, so the rollback below covers
            // it too: everything enabled goes back, reverse order.
            disableEnabledReverse(registry_);
            ready_ = false;
            return false;
        }
    }
    ready_ = true;
    return true;
}

void Application::update() {
    if (!ready_)
        return;
    registry_.updateAll();
}

bool Application::shutdown() {
    if (!ready_)
        return true; // not running: idempotent no-op
    bool ok = disableEnabledReverse(registry_) == 0;
    ready_ = false;
    return ok;
}

} // namespace app
} // namespace nova
