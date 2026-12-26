#pragma once
#include <functional>
#include <string>
#include <unordered_map>

namespace nova {

// CommandRegistry holds named commands that can be looked up and executed
// by name (e.g. from a console, hotkey, or menu item).
//
// Registration is reject-duplicate: registering a name that is already
// present fails and returns false, leaving the original command intact.
class CommandRegistry {
public:
    using Callback = std::function<void()>;

    // Register a command under the given name.
    // Returns false (and does nothing) if the name is already registered.
    bool registerCommand(const std::string& name, Callback cb) {
        auto result = commands_.emplace(name, std::move(cb));
        return result.second;
    }

    // Look up a command by name.
    // Returns a pointer to the callback, or nullptr if not found.
    Callback* find(const std::string& name) {
        auto it = commands_.find(name);
        return it == commands_.end() ? nullptr : &it->second;
    }

    // Execute a registered command by name.
    // Returns false if the command does not exist (nothing is run).
    bool execute(const std::string& name) {
        auto cb = find(name);
        if (!cb) return false;
        (*cb)();
        return true;
    }

    // Check whether a command with the given name exists.
    bool exists(const std::string& name) const {
        return commands_.find(name) != commands_.end();
    }

    // Number of registered commands.
    std::size_t size() const { return commands_.size(); }

    // Remove a command by name. Returns true if it was present.
    bool remove(const std::string& name) {
        return commands_.erase(name) > 0;
    }

private:
    std::unordered_map<std::string, Callback> commands_;
};

} // namespace nova
