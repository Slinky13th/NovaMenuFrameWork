// include/nova/gui/notification.hpp
//
// Notification (toast) system for the NovaMenuFramework GUI.
// Notifications are short-lived messages displayed in a corner of the menu,
// auto-dismissing after a configurable duration. Supports queuing so
// rapid notifications don't overwrite each other.

#pragma once

#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace nova::gui {

enum class NotificationType { Info, Success, Warning, Error };

struct Notification {
    std::string message;
    NotificationType type = NotificationType::Info;
    float duration_seconds = 3.0f;
    float elapsed = 0.0f;
    float alpha = 0.0f;            // fade-in/out alpha
    bool active = false;
};

// ---------------------------------------------------------------------------
// NotificationManager — queue and render toast notifications.
// ---------------------------------------------------------------------------

class NotificationManager {
public:
    NotificationManager() = default;
    ~NotificationManager() = default;

    // Push a new notification onto the queue.
    void show(const std::string& message, NotificationType type = NotificationType::Info);

    // Push a formatted string notification.
    void showf(const char* format, NotificationType type = NotificationType::Info);

    // Convenience methods for common types.
    void info(const std::string& message)  { show(message, NotificationType::Info); }
    void success(const std::string& message) { show(message, NotificationType::Success); }
    void warning(const std::string& message) { show(message, NotificationType::Warning); }
    void error(const std::string& message)   { show(message, NotificationType::Error); }

    // Update all active notifications (call once per frame).
    // `delta_time` is the time since the last update in seconds.
    void update(float delta_time);

    // Draw the visible notification(s). Call during ImGui draw phase.
    void draw();

    // Clear all notifications immediately.
    void clear();

    // Check if there are any active notifications.
    bool has_active() const;

    // Get the currently visible or queued notification (if any).
    // Returns a pointer valid until the next show()/update()/clear() call.
    // Must acquire the mutex because the pointers refer into vector internals.
    const Notification* current() const {
        std::unique_lock<std::mutex> lock(mtx_);
        if (!active_.empty()) return &active_[0];
        if (!queue_.empty()) return &queue_.back();
        return nullptr;
    }

    // Get the most-recently queued notification (if any).
    // Returns a pointer valid until the next show()/update()/clear() call.
    const Notification* queued() const {
        std::unique_lock<std::mutex> lock(mtx_);
        if (queue_.empty()) return nullptr;
        return &queue_.back();
    }

private:
    std::vector<Notification> queue_;
    std::vector<Notification> active_;
    int max_queue_size_{10};
    float fade_duration_ = 0.25f;
    mutable std::mutex mtx_;
};

} // namespace nova::gui
