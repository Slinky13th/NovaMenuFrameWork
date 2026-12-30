// src/gta/script_thread_hook.cpp
//
// NovaMenuFramework — Script thread hook implementation (Linux stub).
//
// On Linux, provides simulateTick() for test-driven execution without
// pattern scan or detour machinery.

#include "nova/gta/script_thread_hook.hpp"

#ifdef _WIN32
#include "nova/gta/pattern_scanner.hpp"
#endif

namespace nova::gta {

ScriptThreadHook::ScriptThreadHook() = default;
ScriptThreadHook::~ScriptThreadHook() {
    if (installed_) {
        uninstall();
    }
}

#ifdef _WIN32
bool ScriptThreadHook::install(const std::string& pattern) {
    if (installed_) return true;

    // Use PatternScanner to find unique match.
    auto scanner = PatternScanner::instance();
    auto matches = scanner->scan(pattern);

    if (matches.size() != 1) {
        // Unique match required — fall back gracefully.
        return false;
    }

    void* target = matches[0];
    hookInfo_.detourTarget = this;

    // Simple trampoline: jump to our hook function.
    // In production, use MinHook or similar for proper detouring.
    std::uint8_t jmpInstruction[5] = {
        0xE9, // JMP rel32
        0x00, 0x00, 0x00, 0x00
    };
    std::int32_t relOffset = static_cast<std::int32_t>(
        reinterpret_cast<std::uint8_t*>(hookFunction) - 
        reinterpret_cast<std::uint8_t*>(target) - 5
    );
    std::memcpy(jmpInstruction + 1, &relOffset, 4);

    // Write the jump instruction (with memory protection).
    DWORD oldProtect;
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
    DWORD oldProtect;
    VirtualProtect(target, 5, PAGE_EXECUTE_READWRITE, &oldProtect);
    std::memset(target, 0x90, 5); // NOP out the jump
    VirtualProtect(target, 5, oldProtect, &oldProtect);
    FlushInstructionCache(GetCurrentProcess(), target, 5);

    installed_ = false;
}

void __stdcall ScriptThreadHook::hookFunction() {
    // This is called when ScriptThread::Run is intercepted.
    // Increment tick count and invoke callback.
    auto self = static_cast<ScriptThreadHook*>(hookInfo_.detourTarget);
    if (self && self->tickCallback_) {
        self->onTick();
    }
}

void ScriptThreadHook::onTick() {
    tickCount_++;
    if (tickCallback_) {
        tickCallback_(tickCount_);
    }
}
#endif

// Linux stub implementation.

bool ScriptThreadHook::install(const std::string& /*pattern*/) {
    // On Linux, we don't need to install anything — simulateTick() works directly.
    installed_ = true;
    return true;
}

void ScriptThreadHook::uninstall() {
    installed_ = false;
}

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
    // On Windows, call the hook function directly for testing.
    if (!installed_) return 0;
    hookFunction();
    return tickCallback_ ? 1 : 0;
#else
    // Linux: increment and invoke callback.
    if (!installed_) return 0;

    linuxState_.tickCount++;
    if (linuxState_.tickCallback) {
        linuxState_.tickCallback(linuxState_.tickCount);
    }

    // Return number of callbacks invoked (1 if set, 0 otherwise).
    return linuxState_.tickCallback ? 1 : 0;
#endif
}

} // namespace nova::gta
