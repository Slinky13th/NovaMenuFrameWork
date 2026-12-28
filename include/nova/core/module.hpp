#pragma once
#include <string>

namespace nova {

// Module is the base class for every framework component (input handler,
// backend bridge, GUI, ...). Each module has a unique name and lifecycle
// hooks that are driven by a ModuleRegistry (or, later, the application
// loop).
//
// Lifecycle:
//   enable  -> onInit()     (once, before the first update)
//   update  -> onUpdate()   (once per frame, enabled modules only)
//   disable -> onShutdown() (once, after the last update)
//
// Hook names mirror the EventBus slots (onUpdate/fireUpdate) so framework
// components read the same way everywhere.
class ModuleRegistry;
class FeatureRegistry; // Milestone 4 — needs protected access

class Module {
public:
    friend class ModuleRegistry; // sole writer of enabled state
    friend class FeatureRegistry; // Milestone 4

    virtual ~Module() = default;

    // Unique identifier used for registration and lookup.
    // Must be non-empty and unique within a registry.
    virtual std::string name() const = 0;

    // Called when the module is enabled, before its first update.
    virtual void onInit() {}

    // Called once per frame by the application update loop.
    virtual void onUpdate() {}

    // Called when the module is disabled, after its last update.
    virtual void onShutdown() {}

    // Whether the module is currently enabled (see ModuleRegistry).
    bool isEnabled() const { return enabled_; }

protected:
    // Only the ModuleRegistry may change enabled state.
    void setEnabled(bool enabled) { enabled_ = enabled; }

private:
    bool enabled_ = false;
};

} // namespace nova
