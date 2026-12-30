// include/nova/gta/native_call_builder.hpp
//
// NovaMenuFramework — Fluent builder for constructing native calls.
//
// Provides a chainable API: NativeCallBuilder(invoker, hash).arg(x).enqueue(ring)
// or .invoke<Ret>().

#pragma once

#include <cstdint>
#include <cstring>
#include <type_traits>

namespace nova::gta {

template<std::size_t Capacity> class NativeRingBuffer; // forward declaration

/**
 * Fluent builder for native calls.
 *
 * Usage:
 *   NativeCallBuilder(invoker, hash_of_native)
 *       .arg(1.0f)
 *       .arg(2.0f)
 *       .enqueue(ringBuffer);
 *
 * Or invoke immediately:
 *   float result = NativeCallBuilder(invoker, hash).arg(1.0f).invoke<float>();
 */
class NativeCallBuilder {
public:
    /**
     * Construct a builder with the given invoker and native hash.
     */
    explicit NativeCallBuilder(void* invoker, std::uint64_t hash);

    // Non-copyable.
    NativeCallBuilder(const NativeCallBuilder&)            = delete;
    NativeCallBuilder& operator=(const NativeCallBuilder&) = delete;

    /**
     * Append an argument to the call.  Supports types that can be marshaled
     * into native call arguments (integers, floats, vectors, strings, etc.).
     */
    template <typename T>
    NativeCallBuilder& arg(T&& value);

    /**
     * Enqueue this call into a ring buffer instead of invoking immediately.
     * @return reference to self for chaining (for consistency).
     */
    template<std::size_t Cap>
    NativeCallBuilder& enqueue(NativeRingBuffer<Cap>& ring);

    /**
     * Invoke the native call now and return the result typed as Ret.
     * Requires that the invoker implements invoke() with matching signature.
     */
    template <typename Ret = void>
    Ret invoke();

private:
    void* invoker_;
    std::uint64_t hash_;
    alignas(8) char buffer_[512];
    std::int32_t argCount_ = 0;
    std::size_t offset_ = 0;
};

// ---------------------------------------------------------------------------
// Template implementation
// ---------------------------------------------------------------------------

inline NativeCallBuilder::NativeCallBuilder(void* invoker, std::uint64_t hash)
    : invoker_(invoker), hash_(hash) {}

template <typename T>
inline NativeCallBuilder& NativeCallBuilder::arg(T&& value) {
    static_assert(std::is_trivially_copyable_v<T>, "Argument must be trivially copyable");
    constexpr std::size_t sz = sizeof(T);
    if (offset_ + sz <= sizeof(buffer_)) {
        std::memcpy(buffer_ + offset_, &value, sz);
        offset_ += sz;
        argCount_++;
    }
    return *this;
}

template <std::size_t Cap>
inline NativeCallBuilder& NativeCallBuilder::enqueue(NativeRingBuffer<Cap>& ring) {
    ring.enqueue(hash_, buffer_, static_cast<std::int32_t>(offset_), -1);
    return *this;
}

template <typename Ret>
inline Ret NativeCallBuilder::invoke() {
    // The invoker is expected to be a ScrNativeCallContext or compatible object.
    // We call its invoke method with the marshaled arguments.
    // For simplicity, we use a type-pun approach: cast invoker to a function pointer
    // that matches the native invocation signature.
    using InvokerType = std::remove_pointer_t<void*>;
    // The actual invocation depends on the platform-specific native_invoker.hpp implementation.
    // On Windows this would dispatch through the game's native register table.
    // On Linux tests we use a stub invoker that returns default values.

    if constexpr (std::is_void_v<Ret>) {
        if (invoker_) {
            using InvokeFn = void(*)(void*, std::uint64_t, const char*, std::int32_t);
            auto fn = reinterpret_cast<InvokeFn>(invoker_);
            if (fn) {
                fn(nullptr, hash_, buffer_, argCount_);
            }
        }
    } else {
        // Zero-out return storage and invoke.
        Ret result{};
        // Platform-specific invocation happens here via the invoker pointer.
        // The invoker is expected to have an invoke(hash, args, argCount) method.
        if (invoker_) {
            // Cast to a callable interface — depends on platform native_invoker.hpp implementation.
            using InvokeFn = void(*)(void*, std::uint64_t, const char*, std::int32_t);
            auto fn = reinterpret_cast<InvokeFn>(invoker_);
            if (fn) {
                fn(&result, hash_, buffer_, argCount_);
            }
        }
        return result;
    }
}

} // namespace nova::gta
