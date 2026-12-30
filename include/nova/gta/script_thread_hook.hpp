// include/nova/gta/script_thread_hook.hpp
//
// NovaMenuFramework — Script thread hook via pattern scan + detour.
//
// Hooks ScriptThread::Run to intercept game ticks on Linux and Windows.
// On Linux provides simulateTick() for test-driven execution.

#pragma once

#ifdef _WIN32
#include <windows.h>
#endif

#include <cstdint>
#include <functional>
#include <string>

namespace nova::gta {

/**
 * Script thread hook that intercepts game ticks.
 *
 * On Windows: hooks ScriptThread::Run via pattern scan + detour.
 * On Linux: provides simulateTick() for test-driven execution.
 */
class ScriptThreadHook {
public:
    ScriptThreadHook();
    ~ScriptThreadHook();

    // Non-copyable.
    ScriptThreadHook(const ScriptThreadHook&)            = delete;
    ScriptThreadHook& operator=(const ScriptThreadHook&) = delete;

    /**
     * Initialize the hook — performs pattern scan and detour on Windows.
     * @param pattern  Pattern string to match (e.g., "48 89 5C 24 ? 48 89 74").
     * @return true if hook was successfully installed.
     */
    bool install(const std::string& pattern);

    /**
     * Uninstall the hook — restores original code on Windows.
     */
    void uninstall();

    /**
     * Check if the hook is currently installed.
     */
    bool isInstalled() const { return installed_; }

    /**
     * Set a callback to be invoked on each game tick.
     * @param callback  Function called with tick data.
     */
    void setTickCallback(std::function<void(std::uint64_t tickCount)> callback);

    /**
     * Simulate a game tick (Linux/test only).
     * Calls all registered tick callbacks and returns the number of calls made.
     */
    std::size_t simulateTick();

    /**
     * Get the current tick count.
     */
    std::uint64_t getTickCount() const {
#ifdef _WIN32
        return tickCount_;
#else
        return linuxState_.tickCount;
#endif
    }

private:
#ifdef _WIN32
    // Windows-specific hook data.
    struct HookInfo {
        void* originalCode = nullptr;
        std::size_t patchSize = 0;
        void* detourTarget = nullptr;
        void* trampoline = nullptr;
    };

    static void __stdcall hookFunction();
    void onTick();

    bool installed_ = false;
    HookInfo hookInfo_;
    std::function<void(std::uint64_t)> tickCallback_ = nullptr;
    std::uint64_t tickCount_ = 0;
#else
    // Linux stub state.
    struct LinuxState {
        std::function<void(std::uint64_t)> tickCallback = nullptr;
        std::uint64_t tickCount = 0;
    };

    bool installed_ = false;
    LinuxState linuxState_;
#endif
};

} // namespace nova::gta
