// src/gta/script_queue.cpp
//
// NovaMenuFramework — Script-Thread Execution Queue implementation.

#include "nova/gta/script_queue.hpp"
#include <algorithm>

namespace nova::gta {

/**
 * Enqueue a task for execution on the script thread.
 *
 * The task is appended to the internal queue under a mutex lock and
 * a notification is sent to wake any waiting consumer.  Null tasks
 * are silently discarded.
 *
 * @param task  Callable with signature void() to execute.
 */
void ScriptExecutionQueue::enqueue(std::function<void()> task) {
    if (!task) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push_back(std::move(task));
    }
    cv_.notify_one();
}

/**
 * Drain all queued tasks and execute them sequentially.
 *
 * All pending tasks are atomically moved out of the queue under a
 * lock, then each is invoked in order.  Exceptions from individual
 * tasks are caught and suppressed so one failure does not stop the
 * rest of the batch.
 *
 * @return Number of tasks executed.
 */
std::size_t ScriptExecutionQueue::drain() {
    // Atomically move all tasks out of the queue under lock.
    std::vector<std::function<void()>> batch;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        batch.swap(queue_);
    }

    if (batch.empty()) return 0;

    // Execute each task, catching exceptions individually.
    for (auto& task : batch) {
        try {
            task();
        } catch (const std::exception& e) {
            // Log exception without stopping the queue.
            // In production this would go to the logger; here we noop.
            (void)e;
        } catch (...) {
            // Catch-all for non-std exceptions.
        }
    }

    return batch.size();
}

/**
 * Remove all pending tasks from the queue.
 *
 * The queue is cleared under a mutex lock and a condition-variable
 * notification is sent in case any thread is waiting for work to
 * appear or disappear.
 */
void ScriptExecutionQueue::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.clear();
    cv_.notify_one();
}

/**
 * Return the number of pending tasks in the queue.
 *
 * @return Number of tasks currently queued (0 if empty).
 */
std::size_t ScriptExecutionQueue::pendingCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
}

} // namespace nova::gta
