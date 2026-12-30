// include/nova/gta/native_invoker.hpp
//
// NovaMenuFramework — Native invoker for GTA5_Enhanced.exe.
//
// Wraps scrNativeCallContext-style invocation with a hash-based lookup
// table and a templated `invoke<Ret>(hash, args...)` interface.

#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>

#include "nova/gta/native_ring_buffer.hpp"

namespace nova::gta {

/**
 * Opaque context passed to each native handler — mirrors the layout of
 * scrNativeCallContext from the RAGE native engine.
 */
struct ScrNativeCallContext {
    // Number of arguments pushed by the caller.
    int argumentCount;

    // Raw argument slots (caller fills / callee reads).
    void* arguments[64];

    // Number of return values expected.
    int returnValueCount;

    // Return-value slots.
    void* returnValues[8];

    /** Get i-th argument as a specific type. */
    template <typename T>
    T getArgument(std::int32_t index) const {
        if (index >= 0 && index < argumentCount && arguments[index]) {
            return static_cast<T>(*reinterpret_cast<T*>(arguments[index]));
        }
        return T{};
    }

    /** Set the i-th return value. */
    template <typename T>
    void setReturnValue(std::int32_t index, const T& value) const {
        if (index >= 0 && index < returnValueCount && returnValues[index]) {
            *reinterpret_cast<T*>(returnValues[index]) = value;
        }
    }

    /** Get return value at index. */
    template <typename T>
    T getReturnValue(std::int32_t index) const {
        if (index >= 0 && index < returnValueCount && returnValues[index]) {
            return *reinterpret_cast<T*>(returnValues[index]);
        }
        return T{};
    }

    /** Set result count. */
    void setResultCount(int count) { returnValueCount = count; }
};

/** Function pointer type for a native handler. */
using NativeHandler = void (*)(ScrNativeCallContext* ctx);

/**
 * Hash-based native invoker.
 *
 * Natives are registered with their hash (as produced by the RAGE native
 * hashing routine) and looked up at invoke time.  The caller supplies
 * arguments via a variadic template that is marshalled into the context
 * before calling the handler.
 */
class NativeInvoker {
public:
    NativeInvoker() = default;
    ~NativeInvoker() = default;

    // Non-copyable, movable.
    NativeInvoker(const NativeInvoker&)            = delete;
    NativeInvoker& operator=(const NativeInvoker&) = delete;
    NativeInvoker(NativeInvoker&&)                 = default;
    NativeInvoker& operator=(NativeInvoker&&)      = default;

    /**
     * Register a native handler for a given hash.
     */
    void registerNative(std::uint64_t hash, NativeHandler handler);

    void registerNative(std::uint64_t hash, uintptr_t handler);

    /**
     * Unregister a native handler.
     */
    void unregisterNative(std::uint64_t hash);

    /**
     * Templated invoke: look up the handler by hash and call it with the
     * given arguments.
     *
     * @tparam Ret  Return type (void-compatible).
     * @tparam Args Argument types.
     * @param hash  Native hash.
     * @param args  Arguments forwarded to the handler via ScrNativeCallContext.
     * @return      The return value cast to `Ret`.
     */
    template <typename Ret, typename... Args>
    Ret invoke(std::uint64_t hash, Args&&... args);

    /**
     * Execute a native call from a ring buffer slot.
     * Marshals the raw bytes in the slot into ScrNativeCallContext and
     * dispatches via the registered handler.
     */
    void executeSlot(const NativeCallSlot& slot);

private:
    // Lookup table: hash → handler.
    std::unordered_map<std::uint64_t, NativeHandler> handlers_;

    friend class NativeHashVerifier;
};

// ---------------------------------------------------------------------------
// Inline template definitions
// ---------------------------------------------------------------------------

namespace detail {

/** Marshal a single argument into the call context. */
template <typename T>
void marshalArgument(ScrNativeCallContext* ctx, std::int32_t index, T&& value) {
    if (index >= 0 && index < ctx->argumentCount && ctx->arguments[index]) {
        *reinterpret_cast<std::decay_t<T>*>(ctx->arguments[index]) =
            std::forward<T>(value);
    }
}

/** Base case: no more arguments. */
inline void marshalArgs(ScrNativeCallContext*, std::int32_t) {}

/** Recursively marshal arguments. */
template <typename T, typename... Rest>
void marshalArgs(ScrNativeCallContext* ctx, std::int32_t index,
                 T&& first, Rest&&... rest) {
    marshalArgument(ctx, index, std::forward<T>(first));
    marshalArgs(ctx, index + 1, std::forward<Rest>(rest)...);
}

} // namespace detail

template <typename Ret, typename... Args>
inline Ret NativeInvoker::invoke(std::uint64_t hash, Args&&... args) {
    auto it = handlers_.find(hash);
    if (it == handlers_.end()) {
        if constexpr (std::is_void_v<Ret>) {
            return;
        } else {
            return Ret{};
        }
    }

    ScrNativeCallContext ctx{};
    ctx.argumentCount = sizeof...(Args);

    // Allocate argument slots — expand over the Args... pack so each iteration gets a unique slot.
    std::int32_t idx = 0;
    (void)std::initializer_list<int>{(ctx.arguments[idx++] = new char[sizeof(void*)], ((void)args, 0))...};

    // Marshal each argument into its slot.
    detail::marshalArgs(&ctx, 0, std::forward<Args>(args)...);

    // Call the handler.
    it->second(&ctx);

    // Clean up argument slots.
    for (std::int32_t i = 0; i < ctx.argumentCount; ++i) {
        delete[] static_cast<char*>(ctx.arguments[i]);
    }

    if constexpr (std::is_void_v<Ret>) {
        return;
    } else {
        // Return value is obtained via setReturnValue / getReturnValue.
        return ctx.template getReturnValue<Ret>(0);
    }
}

inline void NativeInvoker::executeSlot(const NativeCallSlot& slot) {
    auto it = handlers_.find(slot.hash);
    if (it == handlers_.end()) {
        return;
    }

    ScrNativeCallContext ctx{};
    ctx.argumentCount = slot.argumentCount;

    // Copy raw bytes from the slot into argument pointers.
    for (std::int32_t i = 0; i < slot.argumentCount && i < 64; ++i) {
        constexpr std::size_t argSize = sizeof(NativeCallSlot::arguments) / 64;
        ctx.arguments[i] = const_cast<char*>(slot.arguments) + (i * argSize);
    }

    it->second(&ctx);
}

} // namespace nova::gta
