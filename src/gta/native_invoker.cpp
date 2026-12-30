// src/gta/native_invoker.cpp
//
// NovaMenuFramework — Native invoker for GTA5_Enhanced.exe.
//
// Implements the handler registration and lookup table used by the
// templated invoke<Ret>() interface declared in native_invoker.hpp.

#include "nova/gta/native_invoker.hpp"

#if defined(_WIN32) || defined(__linux__)

namespace nova::gta {

void NativeInvoker::registerNative(std::uint64_t hash, NativeHandler handler) {
    handlers_[hash] = handler;
}

void NativeInvoker::registerNative(std::uint64_t hash, uintptr_t handler) {
    handlers_[hash] = reinterpret_cast<NativeHandler>(handler);
}

void NativeInvoker::unregisterNative(std::uint64_t hash) {
    handlers_.erase(hash);
}

} // namespace nova::gta
#endif // _WIN32 || __linux__
