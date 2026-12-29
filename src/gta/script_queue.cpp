// src/gta/script_queue.cpp
//
// NovaMenuFramework — Script-Thread Execution Queue implementation.

#include "nova/gta/script_queue.hpp"
#include <algorithm>

namespace nova::gta {

void ScriptExecutionQueue::enqueue(std::function<void()> task) {
    if (!task) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push_back(std::move(task));
    }
    cv_.notify_one();
}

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

void ScriptExecutionQueue::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.clear();
    cv_.notify_one();
}

std::size_t ScriptExecutionQueue::pendingCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
}

} // namespace nova::gta
