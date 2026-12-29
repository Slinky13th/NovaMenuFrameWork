// include/nova/gta/script_queue.hpp
//
// NovaMenuFramework — Thread-safe Script-Thread Execution Queue.
//
// Provides a FIFO queue for submitting and executing script-thread native
// calls from the mod menu's background threads into the game's RAGE script
// thread context.  Uses std::mutex + std::condition_variable for cross-
// platform C++17 synchronization (no Windows-only headers).

#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace nova::gta {

/**
 * Thread-safe FIFO execution queue for script-thread native calls.
 *
 * Tasks are enqueued from any thread and drained (executed in FIFO order)
 * from a designated execution context (typically the game's Present callback
 * or a dedicated worker loop).  Exceptions thrown by individual tasks do
 * not affect subsequent tasks — each task is caught and logged separately.
 */
class ScriptExecutionQueue {
public:
    ScriptExecutionQueue() = default;
    ~ScriptExecutionQueue() { drain(); }

    // Non-copyable.
    ScriptExecutionQueue(const ScriptExecutionQueue&)            = delete;
    ScriptExecutionQueue& operator=(const ScriptExecutionQueue&) = delete;
    // Movable (trivial).
    ScriptExecutionQueue(ScriptExecutionQueue&&)                 = default;
    ScriptExecutionQueue& operator=(ScriptExecutionQueue&&)      = default;

    /**
     * Submit a task to the queue.  Thread-safe — callable from any thread.
     * @param task Callable with no arguments and no return value.
     */
    void enqueue(std::function<void()> task);

    /**
     * Execute all pending tasks in FIFO order, catching exceptions per-task.
     * The queue is cleared after drain() completes (whether tasks succeeded
     * or threw).  Returns the number of tasks that were executed.
     */
    std::size_t drain();

    /**
     * Remove all pending tasks without executing them.
     * Thread-safe — callable from any thread.
     */
    void clear();

    /**
     * Return the current number of pending (unexecuted) tasks.
     * Thread-safe read.
     */
    std::size_t pendingCount() const;

private:
    mutable std::mutex          mutex_;
    std::condition_variable     cv_;
    std::vector<std::function<void()>> queue_;
};

} // namespace nova::gta
