// src/gui/notification.cpp
//
// Notification (toast) system for the NovaMenuFramework GUI.

#include "nova/gui/notification.hpp"
#include "imgui.h"

#include <algorithm>

namespace nova::gui {

void NotificationManager::show(const std::string& message, NotificationType type) {
    std::unique_lock<std::mutex> lock(mtx_);
    // Remove oldest if queue is full.
    if (static_cast<int>(queue_.size()) >= max_queue_size_) {
        queue_.erase(queue_.begin());
    }

    Notification n;
    n.message = message;
    n.type = type;
    n.duration_seconds = 3.0f;
    n.elapsed = 0.0f;
    n.alpha = 0.0f;
    n.active = false;
    queue_.push_back(n);
}

void NotificationManager::showf(const char* format, NotificationType type) {
    // Simple printf-style formatting into a string.
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", format);
    show(std::string(buf), type);
}

void NotificationManager::update(float delta_time) {
    std::unique_lock<std::mutex> lock(mtx_);
    // Move notifications from queue to active (with fade-in).
    while (!queue_.empty() && active_.size() < 3) {
        auto n = queue_.front();
        queue_.erase(queue_.begin());
        n.active = true;
        n.elapsed = 0.0f;
        n.alpha = 0.0f;
        active_.push_back(n);
    }

    // Update active notifications.
    for (auto& n : active_) {
        n.elapsed += delta_time;
        if (n.elapsed < fade_duration_) {
            // Fade in.
            n.alpha = n.elapsed / fade_duration_;
        } else if (n.elapsed > n.duration_seconds) {
            // Fade out.
            float fade_out = 1.0f - (n.elapsed - n.duration_seconds) / fade_duration_;
            n.alpha = std::max(0.0f, fade_out);
        } else {
            n.alpha = 1.0f;
        }
    }

    // Remove expired notifications.
    float fd = fade_duration_;
    active_.erase(
        std::remove_if(active_.begin(), active_.end(),
                       [fd](const Notification& n) { return n.elapsed > n.duration_seconds + fd; }),
        active_.end());
}

void NotificationManager::draw() {
    std::unique_lock<std::mutex> lock(mtx_);
    if (active_.empty()) return;

    // Draw each notification as a toast in the top-right corner.
    float padding = 16.0f;
    float card_w = 320.0f;
    float card_h = 48.0f;
    float spacing = 8.0f;

    for (size_t i = 0; i < active_.size(); ++i) {
        const auto& n = active_[i];
        ImVec2 pos = ImVec2(
            ImGui::GetWindowWidth() - card_w - padding,
            padding + i * (card_h + spacing)
        );

        ImU32 bg_color = IM_COL32(100, 100, 100, 200); // default fallback
        switch (n.type) {
            case NotificationType::Info:     bg_color = IM_COL32(59, 130, 246, 200); break;   // Blue
            case NotificationType::Success:  bg_color = IM_COL32(34, 197, 94, 200); break;    // Green
            case NotificationType::Warning:  bg_color = IM_COL32(234, 179, 8, 200); break;    // Yellow
            case NotificationType::Error:    bg_color = IM_COL32(239, 68, 68, 200); break;    // Red
        }

        // Apply alpha.
        ImU32 a = static_cast<ImU32>(n.alpha * 255.0f);
        bg_color = (bg_color & 0x00FFFFFF) | (a << 24);

        // Draw rounded rectangle.
        ImVec2 p0 = ImVec2(pos.x + ImGui::GetWindowPos().x, pos.y + ImGui::GetWindowPos().y);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled(p0, ImVec2(p0.x + card_w, p0.y + card_h), bg_color, 6.0f);

        // Draw text.
        std::string prefix;
        switch (n.type) {
            case NotificationType::Info:     prefix = "i "; break;
            case NotificationType::Success:  prefix = "\xE2\x9C\x94 "; break; // checkmark
            case NotificationType::Warning:  prefix = "! "; break;
            case NotificationType::Error:    prefix = "\xE2\x9C\x96 "; break; // X
        }

        ImU32 text_color = IM_COL32(240, 240, 245, static_cast<ImU32>(n.alpha * 255.0f));
        draw->AddText(ImVec2(p0.x + 12.0f, p0.y + 14.0f), text_color, (prefix + n.message).c_str());
    }
}

void NotificationManager::clear() {
    std::unique_lock<std::mutex> lock(mtx_);
    queue_.clear();
    active_.clear();
}

bool NotificationManager::has_active() const {
    std::unique_lock<std::mutex> lock(mtx_);
    return !queue_.empty() || !active_.empty();
}

} // namespace nova::gui
