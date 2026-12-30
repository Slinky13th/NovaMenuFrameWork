// include/nova/gta/native_ring_buffer.hpp
//
// NovaMenuFramework — Lock-free SPSC ring buffer for native call queueing.
//
// Single-producer single-consumer lock-free ring buffer using std::atomic
// head/tail with acquire/release memory ordering.  Designed for zero-drop
// throughput of ≥100 native calls per frame.

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <type_traits>

namespace nova::gta {

/**
 * Opaque ring buffer slot — holds raw bytes for a native call payload.
 */
struct NativeCallSlot {
    std::uint64_t hash;
    std::int32_t argumentCount;
    alignas(8) char arguments[512]; // sufficient for most native calls
    std::int32_t returnValueOffset; // -1 if no return value expected
};

/**
 * Lock-free SPSC ring buffer.
 *
 * @tparam Capacity  Maximum number of slots (must be power of two, enforced).
 */
template <std::size_t Capacity = 1024>
class NativeRingBuffer {
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");
    static_assert(Capacity >= 4, "Capacity must be at least 4");

public:
    NativeRingBuffer() = default;
    ~NativeRingBuffer() = default;

    // Non-copyable.
    NativeRingBuffer(const NativeRingBuffer&)            = delete;
    NativeRingBuffer& operator=(const NativeRingBuffer&) = delete;

    /**
     * Enqueue a native call into the ring buffer.
     * @return true if successful, false if full.
     */
    bool enqueue(std::uint64_t hash, const void* args, std::int32_t argSize,
                 std::int32_t returnValueOffset = -1);

    /**
     * Enqueue a typed native call (convenience overload).
     * @return true if successful, false if full.
     */
    template <typename A0, typename... Args>
    auto enqueue(std::uint64_t hash, A0&& first, Args&&... rest)
        -> std::enable_if_t<!std::is_pointer_v<std::decay_t<A0>> && !std::is_same_v<std::decay_t<A0>, std::nullptr_t>, bool> {
        // Pack arguments into a temporary buffer.
        alignas(8) char buf[512];
        std::size_t offset = 0;
        packArgs(buf, offset, std::forward<A0>(first), std::forward<Args>(rest)...);
        return enqueue(hash, static_cast<const void*>(buf), static_cast<std::int32_t>(offset), -1);
    }

    /**
     * Enqueue a native call with no arguments.
     * @return true if successful, false if full.
     */
    bool enqueue(std::uint64_t hash) {
        return enqueue(hash, nullptr, 0, -1);
    }

    /**
     * Dequeue a single slot from the ring buffer.
     * @param out  Output pointer for the dequeued slot (caller must not be null).
     * @return true if a slot was available, false if empty.
     */
    bool dequeue(NativeCallSlot* out);

    /**
     * Return the number of enqueued (unconsumed) items.
     */
    std::size_t size() const;

    /**
     * Return true if the ring buffer is empty.
     */
    bool empty() const { return size() == 0; }

    /**
     * Return true if the ring buffer is full.
     */
    bool full() const { return size() >= Capacity - 1; }

private:
    std::array<NativeCallSlot, Capacity> slots_;
    // Pad each cache line to avoid false sharing between head and tail.
    alignas(64) std::atomic<std::size_t> head_{0}; // consumer reads here
    alignas(64) std::atomic<std::size_t> tail_{0}; // producer writes here

    template <typename T, typename... Rest>
    void packArgs(char* buf, std::size_t& offset, T&& val, Rest&&... rest) {
        if (offset + sizeof(T) <= sizeof(NativeCallSlot::arguments)) {
            std::memcpy(buf + offset, &val, sizeof(T));
            offset += sizeof(T);
        }
        packArgs(buf, offset, std::forward<Rest>(rest)...);
    }

    inline void packArgs(char*, std::size_t&) {}
};

// ---------------------------------------------------------------------------
// Template implementation
// ---------------------------------------------------------------------------

template <std::size_t Capacity>
inline bool NativeRingBuffer<Capacity>::enqueue(std::uint64_t hash, const void* args,
                                                 std::int32_t argSize,
                                                 std::int32_t returnValueOffset) {
    const auto currentTail = tail_.load(std::memory_order_relaxed);
    const auto nextTail = (currentTail + 1) % Capacity;

    // Check if buffer is full: nextTail == head means one slot left for empty detection.
    if (nextTail == head_.load(std::memory_order_acquire)) {
        return false; // ring buffer full
    }

    auto& slot = slots_[currentTail];
    slot.hash       = hash;
    slot.argumentCount = argSize;
    slot.returnValueOffset = returnValueOffset;
    if (args && argSize > 0) {
        std::memcpy(slot.arguments, args, static_cast<std::size_t>(argSize));
    }

    tail_.store(nextTail, std::memory_order_release);
    return true;
}

template <std::size_t Capacity>
inline bool NativeRingBuffer<Capacity>::dequeue(NativeCallSlot* out) {
    const auto currentHead = head_.load(std::memory_order_relaxed);

    if (currentHead == tail_.load(std::memory_order_acquire)) {
        return false; // ring buffer empty
    }

    *out = slots_[currentHead];

    const auto nextHead = (currentHead + 1) % Capacity;
    head_.store(nextHead, std::memory_order_release);
    return true;
}

template <std::size_t Capacity>
inline std::size_t NativeRingBuffer<Capacity>::size() const {
    const auto tail   = tail_.load(std::memory_order_acquire);
    const auto head   = head_.load(std::memory_order_acquire);
    if (tail >= head) {
        return tail - head;
    }
    return Capacity - (head - tail);
}

} // namespace nova::gta
