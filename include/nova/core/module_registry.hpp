#pragma once
#include "nova/core/module.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace nova {

// ModuleRegistry owns and drives the lifecycle of every Module in the
// framework (input handler, backend bridge, GUI, ...).
//
// Registration is reject-duplicate: registering a name that is already
// present fails and returns false, leaving the original module intact
// (same convention as CommandRegistry). The registry takes ownership of
// the module and destroys it on removal or destruction.
//
// Lifecycle (see Module):
//   enable(name)  -> onInit()     exactly once, before the first update
//   updateAll()   -> onUpdate()   once per frame, enabled modules only,
//                                in registration order
//   disable(name) -> onShutdown() exactly once, after the last update
//
// The registry is the sole writer of module enabled state (Module grants
// it friend access) and the only legitimate driver of the hooks.
class ModuleRegistry {
public:
    // Register a module under its name().
    // Returns false (and does not take ownership) if the name is empty
    // or already registered.
    bool registerModule(std::unique_ptr<Module> module) {
        if (!module || module->name().empty())
            return false;
        if (find(module->name()) != nullptr)
            return false;
        auto* raw = module.get();
        modules_.push_back(std::move(module));
        index_[raw->name()] = raw;
        return true;
    }

    // Look up a module by name.
    // Returns a pointer to the module, or nullptr if not found.
    Module* find(const std::string& name) {
        auto it = index_.find(name);
        return it == index_.end() ? nullptr : it->second;
    }

    // Whether a module with the given name is registered.
    bool exists(const std::string& name) const {
        return index_.find(name) != index_.end();
    }

    // Number of registered modules.
    std::size_t size() const { return modules_.size(); }

    // Module names in registration order (read-only).
    std::vector<std::string> orderedNames() const {
        std::vector<std::string> names;
        names.reserve(modules_.size());
        for (const auto& mod : modules_)
            names.push_back(mod->name());
        return names;
    }

    // Remove a registered module.
    // If the module is enabled it is shut down first (onShutdown()).
    // Returns false if no such module is registered.
    bool remove(const std::string& name) {
        std::string target = name;
        Module* m = find(target);
        if (m == nullptr)
            return false;
        index_.erase(target);
        std::unique_ptr<Module> owned;
        for (auto it = modules_.begin(); it != modules_.end(); ++it) {
            if (it->get() == m) {
                owned = std::move(*it);
                modules_.erase(it);
                break;
            }
        }
        if (owned && owned->isEnabled()) {
            owned->setEnabled(false);
            owned->onShutdown();
        }
        return true;
    }

    // Enable a registered module: calls onInit() exactly once.
    // Idempotent: enabling an already-enabled module is a no-op and
    // still returns true. Returns false if not found.
    bool enable(const std::string& name) {
        Module* m = find(name);
        if (m == nullptr)
            return false;
        if (!m->isEnabled()) {
            m->setEnabled(true);
            m->onInit();
        }
        return true;
    }

    // Disable a registered module: calls onShutdown() exactly once.
    // Idempotent: disabling an already-disabled module is a no-op and
    // still returns true. Returns false if not found.
    bool disable(const std::string& name) {
        Module* m = find(name);
        if (m == nullptr)
            return false;
        if (m->isEnabled()) {
            m->setEnabled(false);
            m->onShutdown();
        }
        return true;
    }

    // Enable every registered module, in registration order.
    void enableAll() {
        for (auto& mod : modules_)
            if (!mod->isEnabled()) {
                mod->setEnabled(true);
                mod->onInit();
            }
    }

    // Disable every registered module, in registration order.
    void disableAll() {
        for (auto& mod : modules_) {
            if (!mod.get()) continue; // safety: skip null entries
            if (mod->isEnabled()) {
                mod->setEnabled(false);
                mod->onShutdown();
            }
        }
    }

    // Drive one update tick: calls onUpdate() on every enabled module,
    // in registration order. Disabled modules are skipped.
    void updateAll() {
        for (auto& mod : modules_)
            if (mod->isEnabled())
                mod->onUpdate();
    }

private:
    std::vector<std::unique_ptr<Module>> modules_;              // registration order
    std::unordered_map<std::string, Module*> index_;             // fast lookup
};

} // namespace nova
