// tests/notification_tests.cpp
//
// Unit tests for NotificationManager (Milestone 3, Component 2).
// Tests show/update/clear/queue limits/fade-in-out/type colors.

#include "test_harness.hpp"

#include "nova/gui/notification.hpp"

#include <string>

static void run_all_notification_tests() {
    std::cout << "\n=== NotificationManager Tests ===\n";

    nova::gui::NotificationManager nm;

    // -- show: basic notification --
    CHECK(!nm.has_active(), "no active before showing");

    nm.show("test message", nova::gui::NotificationType::Info);
    CHECK(nm.has_active(), "has_active after show");

    const auto* current = nm.current();
    CHECK(current != nullptr, "current() not null after show");
    if (current) {
        CHECK(current->message == "test message", "notification message correct");
        CHECK(current->type == nova::gui::NotificationType::Info, "notification type Info");
        CHECK(current->duration_seconds == 3.0f, "default duration 3s");
    }

    // -- show: all notification types --
    nm.clear();

    nova::gui::NotificationManager nm_info;
    nm_info.show("info", nova::gui::NotificationType::Info);
    CHECK(nm_info.current()->type == nova::gui::NotificationType::Info, "type Info");

    nova::gui::NotificationManager nm_success;
    nm_success.show("success", nova::gui::NotificationType::Success);
    CHECK(nm_success.current()->type == nova::gui::NotificationType::Success, "type Success");

    nova::gui::NotificationManager nm_warning;
    nm_warning.show("warning", nova::gui::NotificationType::Warning);
    CHECK(nm_warning.current()->type == nova::gui::NotificationType::Warning, "type Warning");

    nova::gui::NotificationManager nm_error;
    nm_error.show("error", nova::gui::NotificationType::Error);
    CHECK(nm_error.current()->type == nova::gui::NotificationType::Error, "type Error");

    // -- show: convenience methods --
    nova::gui::NotificationManager nm_conv;
    nm_conv.info("info via method");
    CHECK(nm_conv.current()->message == "info via method", "info() message");
    CHECK(nm_conv.current()->type == nova::gui::NotificationType::Info, "info() type");

    nova::gui::NotificationManager nm_succ;
    nm_succ.success("success via method");
    CHECK(nm_succ.current()->message == "success via method", "success() message");

    nova::gui::NotificationManager nm_warn;
    nm_warn.warning("warning via method");
    CHECK(nm_warn.current()->type == nova::gui::NotificationType::Warning, "warning() type");

    nova::gui::NotificationManager nm_err;
    nm_err.error("error via method");
    CHECK(nm_err.current()->message == "error via method", "error() message");

    // -- showf: formatted string --
    nova::gui::NotificationManager nm_fmt;
    nm_fmt.showf("formatted %s", nova::gui::NotificationType::Info);
    CHECK(nm_fmt.current() != nullptr, "showf created notification");

    // -- update with delta time: fade-in --
    nova::gui::NotificationManager nm_fade;
    nm_fade.show("fade test", nova::gui::NotificationType::Info);

    // After 0.1s of updates (delta=0.1), alpha should be ~0.4 (fade_duration_ = 0.25)
    nm_fade.update(0.1f);
    const auto* fade_notif = nm_fade.current();
    CHECK(fade_notif != nullptr, "current still exists after update");
    if (fade_notif) {
        // Alpha should be between 0 and 1 during fade-in (elapsed=0.1 < fade_duration_0.25)
        CHECK(fade_notif->alpha > 0.0f && fade_notif->alpha < 1.0f, "fade-in alpha in progress");
        // Alpha should be approximately 0.1 / 0.25 = 0.4 (within tolerance)
        CHECK(fade_notif->alpha > 0.3f && fade_notif->alpha < 0.5f, "fade-in alpha approx 0.4");
    }

    // -- update: full display (alpha = 1.0) --
    nova::gui::NotificationManager nm_full;
    nm_full.show("full display", nova::gui::NotificationType::Success);
    nm_full.update(0.3f); // past fade-in (0.25s), before duration end

    const auto* full_notif = nm_full.current();
    CHECK(full_notif != nullptr, "still active after 0.3s");
    if (full_notif) {
        CHECK(full_notif->alpha > 0.95f, "alpha is 1.0 during display phase");
    }

    // -- update: fade-out and expiration --
    nova::gui::NotificationManager nm_expire;
    nm_expire.show("expiring", nova::gui::NotificationType::Warning);
    // Advance past duration + fade out (3.0s + 0.25s = 3.25s)
    nm_expire.update(3.3f);

    CHECK(!nm_expire.has_active(), "notification expired after duration");
    CHECK(nm_expire.current() == nullptr, "current is null after expiration");

    // -- clear: removes all notifications --
    nova::gui::NotificationManager nm_clear;
    nm_clear.show("keep me", nova::gui::NotificationType::Info);
    nm_clear.clear();
    CHECK(!nm_clear.has_active(), "has_active false after clear");
    CHECK(nm_clear.current() == nullptr, "current null after clear");

    // -- queue max size: oldest dropped when full --
    // We can't directly test max_queue_size_ (private) but we can test that
    // multiple shows accumulate and update moves them to active.
    nova::gui::NotificationManager nm_queue;

    // Show 5 notifications rapidly (before any update moves them).
    for (int i = 0; i < 5; ++i) {
        nm_queue.show("msg_" + std::to_string(i), nova::gui::NotificationType::Info);
    }

    // Update to move from queue to active. Max active is 3.
    nm_queue.update(0.1f);

    CHECK(nm_queue.has_active(), "has_active after queue drain");
    // The active vector should have at most 3 entries (max display limit).
    // We can't directly access active_ size, but we verify current() works.
    CHECK(nm_queue.current() != nullptr, "current exists after queue drain");

    // -- multiple updates: notifications cycle properly --
    nova::gui::NotificationManager nm_cycle;
    nm_cycle.show("cycle 1", nova::gui::NotificationType::Info);

    // Simulate several frames.
    for (int frame = 0; frame < 10; ++frame) {
        nm_cycle.update(0.05f); // 50ms per frame, total 500ms
    }

    // After 500ms: should still be in fade-in or display phase (duration is 3s).
    CHECK(nm_cycle.has_active(), "still active after 10 frames at 50ms");

    // -- show after clear: new notification works --
    nova::gui::NotificationManager nm_reuse;
    nm_reuse.show("first", nova::gui::NotificationType::Info);
    nm_reuse.clear();
    nm_reuse.show("second", nova::gui::NotificationType::Success);

    CHECK(nm_reuse.has_active(), "has_active after show-then-clear-then-show");
    CHECK(nm_reuse.current()->message == "second", "show after clear shows new message");
}

void runNotificationTests() {
    run_all_notification_tests();
}
