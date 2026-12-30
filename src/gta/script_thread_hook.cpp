// src/gta/script_thread_hook.cpp
//
// NovaMenuFramework — Script thread hook implementation (Windows detour + Linux stub).

#include "nova/gta/script_thread_hook.hpp"

#include <cstring>

#ifdef _WIN32
#include <windows.h>
#include "nova/gta/pattern_scanner.hpp"
#endif

namespace nova::gta {

#ifdef _WIN32
namespace {
ScriptThreadHook* g_activeHookInstance = nullptr;
} // namespace
#endif

ScriptThreadHook::ScriptThreadHook() = default;
ScriptThreadHook::~ScriptThreadHook() {
    if (installed_) {
        uninstall();
    }
}

#ifdef _WIN32
bool ScriptThreadHook::install(const std::string& pattern) {
    if (installed_) return true;

    PatternScanner scanner;
    auto matches = scanner.scanAll(pattern);
    if (matches.size() != 1) {
        return false;
    }

    void* target = reinterpret_cast<void*>(matches[0]);
    hookInfo_.detourTarget = target;
    std::memcpy(hookInfo_.originalCode, target, 5);
    g_activeHookInstance = this;

    std::uint8_t jmpInstruction[5] = { 0xE9, 0x00, 0x00, 0x00, 0x00 };
    std::int32_t relOffset = static_cast<std::int32_t>(
        reinterpret_cast<std::uint8_t*>(&ScriptThreadHook::hookFunction) -
        reinterpret_cast<std::uint8_t*>(target) - 5
    );
    std::memcpy(jmpInstruction + 1, &relOffset, 4);

    DWORD oldProtect = 0;
    VirtualProtect(target, 5, PAGE_EXECUTE_READWRITE, &oldProtect);
    std::memcpy(target, jmpInstruction, 5);
    VirtualProtect(target, 5, oldProtect, &oldProtect);
    FlushInstructionCache(GetCurrentProcess(), target, 5);

    installed_ = true;
    return true;
}

void ScriptThreadHook::uninstall() {
    if (!installed_) return;

    void* target = hookInfo_.detourTarget;
    if (target) {
        DWORD oldProtect = 0;
        VirtualProtect(target, 5, PAGE_EXECUTE_READWRITE, &oldProtect);
        std::memcpy(target, hookInfo_.originalCode, 5);
        VirtualProtect(target, 5, oldProtect, &oldProtect);
        FlushInstructionCache(GetCurrentProcess(), target, 5);
    }

    if (g_activeHookInstance == this) {
        g_activeHookInstance = nullptr;
    }
    installed_ = false;
}

void __stdcall ScriptThreadHook::hookFunction() {
    if (g_activeHookInstance) {
        g_activeHookInstance->onTick();
    }
}

void ScriptThreadHook::onTick() {
    tickCount_++;
    if (tickCallback_) {
        tickCallback_(tickCount_);
    }
}
#else
bool ScriptThreadHook::install(const std::string& /*pattern*/) {
    installed_ = true;
    return true;
}

void ScriptThreadHook::uninstall() {
    installed_ = false;
}
#endif

void ScriptThreadHook::setTickCallback(
    std::function<void(std::uint64_t)> callback) {
#ifdef _WIN32
    tickCallback_ = std::move(callback);
#else
    linuxState_.tickCallback = std::move(callback);
#endif
}

std::size_t ScriptThreadHook::simulateTick() {
#ifdef _WIN32
    if (!installed_) return 0;
    onTick();
    return tickCallback_ ? 1 : 0;
#else
    if (!installed_) return 0;

    linuxState_.tickCount++;
    if (linuxState_.tickCallback) {
        linuxState_.tickCallback(linuxState_.tickCount);
    }

    return linuxState_.tickCallback ? 1 : 0;
#endif
}

} // namespace nova::gta
