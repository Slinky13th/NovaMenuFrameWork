
// include/nova/gta/script_thread_hook.hpp
//
// NovaMenuFramework — Script thread hook via pattern scan + detour.

#pragma once

#ifdef _WIN32
#include <windows.h>
#endif

#include <cstdint>
#include <functional>
#include <string>

namespace nova::gta {

class ScriptThreadHook {
public:
    ScriptThreadHook();
    ~ScriptThreadHook();

    ScriptThreadHook(const ScriptThreadHook&) = delete;
    ScriptThreadHook& operator=(const ScriptThreadHook&) = delete;

    bool install(const std::string& pattern);
    void uninstall();

    bool isInstalled() const {
        return installed_;
    }

    void setTickCallback(
        std::function<void(std::uint64_t tickCount)> callback);

    std::size_t simulateTick();

    std::uint64_t getTickCount() const {
#if defined(_WIN32) && !defined(NOVA_TESTING)
        return tickCount_;
#else
        return linuxState_.tickCount;
#endif
    }

private:

#if defined(_WIN32) && !defined(NOVA_TESTING)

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

    struct LinuxState {
        std::function<void(std::uint64_t)> tickCallback = nullptr;
        std::uint64_t tickCount = 0;
    };

    bool installed_ = false;
    LinuxState linuxState_;

#endif
};

} // namespace nova::gta