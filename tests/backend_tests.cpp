// tests/backend_tests.cpp
//
// Unit tests for nova::Backend / nova::SimBackend (Milestone 2,
// Component 3: Backend Interface).
//
// Covers:
//   - name() and initial state
//   - start/step/stop driving the event bus (counts, ordering)
//   - step() before start() / after stop() is a no-op
//   - idempotent start()/stop()
//   - update-before-draw ordering across frames
//   - keyDown()/keyRepeat() fire unconditionally (even before start())
//   - firing with no subscribers is a safe no-op
//   - eventBus() accessibility for composition (two backends, one bus)
//   - end-to-end composition: EventBus + Application + SimBackend +
//     RecordingModule (mirrors the composition root in main.cpp)

#include "test_harness.hpp"

#include "nova/app/application.hpp"
#include "nova/backends/sim_backend.hpp"

#include <memory>
#include <string>
#include <vector>

namespace {

// A minimal Module that records every hook call into a shared log, so
// bus-to-application wiring can be asserted precisely. Mirrors the
// ScriptedModule convention from application_tests.cpp.
class RecordingModule : public nova::Module {
public:
    RecordingModule(const std::string& name, std::vector<std::string>* log)
        : name_(name), log_(log) {}

    std::string name() const override { return name_; }

    void onInit() override { log_->push_back(name_ + ":init"); }
    void onUpdate() override {
        ++updates;
        log_->push_back(name_ + ":update");
    }
    void onShutdown() override { log_->push_back(name_ + ":shutdown"); }

    int updates = 0;

private:
    std::string name_;
    std::vector<std::string>* log_;
};

std::unique_ptr<RecordingModule> makeModule(const std::string& name,
                                            std::vector<std::string>* log) {
    return std::unique_ptr<RecordingModule>(
        new RecordingModule(name, log));
}

void expectLog(const std::vector<std::string>& log,
               const std::vector<std::string>& expected) {
    CHECK(log == expected);
}

// 1. name() reports "sim"; a fresh backend is not running.
void test_name_and_initial_state() {
    nova::SimBackend backend;
    CHECK(backend.name() == "sim");
    CHECK(backend.running() == false);
}

// 2. start() -> N steps fire update/draw N times; stop() halts the bus.
void test_start_step_stop_fires() {
    nova::SimBackend backend;
    int updates = 0, draws = 0;
    backend.eventBus().onUpdate([&] { ++updates; });
    backend.eventBus().onDraw([&] { ++draws; });

    backend.start();
    CHECK(backend.running() == true);
    for (int i = 0; i < 5; ++i)
        backend.step();
    CHECK(updates == 5);
    CHECK(draws == 5);

    backend.stop();
    CHECK(backend.running() == false);
    backend.step();
    CHECK(updates == 5);
    CHECK(draws == 5);
}

// 3. step() without start() fires nothing.
void test_step_without_start_is_noop() {
    nova::SimBackend backend;
    int updates = 0, draws = 0;
    backend.eventBus().onUpdate([&] { ++updates; });
    backend.eventBus().onDraw([&] { ++draws; });

    backend.step();
    backend.step();
    CHECK(updates == 0);
    CHECK(draws == 0);
    CHECK(backend.running() == false);
}

// 4. start() and stop() are idempotent.
void test_start_stop_idempotent() {
    nova::SimBackend backend;
    int updates = 0;
    backend.eventBus().onUpdate([&] { ++updates; });

    backend.start();
    backend.start(); // second call: no-op
    CHECK(backend.running() == true);

    backend.step();
    CHECK(updates == 1);

    backend.stop();
    backend.stop(); // second call: no-op
    CHECK(backend.running() == false);

    backend.step();
    CHECK(updates == 1);

    // Restart after a full stop/start cycle still works.
    backend.start();
    backend.step();
    CHECK(updates == 2);
    backend.stop();
}

// 5. Within each frame, update fires strictly before draw.
void test_update_before_draw_ordering() {
    nova::SimBackend backend;
    std::vector<std::string> log;
    backend.eventBus().onUpdate([&] { log.push_back("update"); });
    backend.eventBus().onDraw([&] { log.push_back("draw"); });

    backend.start();
    for (int i = 0; i < 3; ++i)
        backend.step();
    backend.stop();

    expectLog(log, {"update", "draw", "update", "draw", "update", "draw"});
}

// 6. keyDown()/keyRepeat() fire unconditionally — including before
//    start(), so a test can verify bus wiring without a running backend.
void test_key_events_unconditional() {
    nova::SimBackend backend;
    int down = 0, repeat = 0;
    backend.eventBus().onKeyDown([&](nova::KeyEvent) { ++down; });
    backend.eventBus().onKeyRepeat([&](nova::KeyEvent) { ++repeat; });

    // Before start(): the sim backend still injects the input.
    backend.keyDown();
    CHECK(down == 1);
    backend.keyRepeat();
    CHECK(repeat == 1);
    backend.keyDown();
    backend.keyDown();
    CHECK(down == 3);

    // After start(): still fires.
    backend.start();
    backend.keyDown();
    CHECK(down == 4);
    backend.keyRepeat();
    CHECK(repeat == 2);
    backend.stop();
}

// 7. Firing with no subscribers at all is a safe no-op (bus and key
//    events alike).
void test_no_subscriber_safety() {
    nova::SimBackend backend;
    backend.keyDown();
    backend.keyRepeat();
    backend.start();
    backend.step();
    backend.keyDown();
    backend.step();
    backend.stop();
    backend.step(); // no-op while stopped, and safe
    CHECK(true); // reaching here without a crash is the point
}

// 8. eventBus() is the composition seam: two backends can drive one
//    shared EventBus, each contributing one frame's worth of events.
void test_two_backends_share_one_bus() {
    nova::SimBackend a, b;
    nova::EventBus shared;
    int hits = 0;
    shared.onUpdate([&] { ++hits; });

    // Relay each backend's bus into the shared one (single-slot design:
    // the composition root is the sole subscriber of each bus).
    a.eventBus().onUpdate([&] { shared.fireUpdate(); });
    b.eventBus().onUpdate([&] { shared.fireUpdate(); });

    a.start();
    b.start();
    a.step();
    CHECK(hits == 1);
    b.step();
    b.step();
    CHECK(hits == 3);

    a.stop();
    b.stop();
}

// 9. End-to-end composition mirroring main.cpp: the backend is the
//    host; the composition root wires bus.onUpdate to app.update(), so
//    each step() ticks the application exactly once.
void test_composition_end_to_end() {
    std::vector<std::string> log;
    nova::app::Application app;
    auto mPtr = makeModule("recorder", &log);
    RecordingModule* m = mPtr.get();
    CHECK(app.registry().registerModule(std::move(mPtr)) == true);

    nova::SimBackend backend;
    backend.eventBus().onUpdate([&app] { app.update(); });
    // A key subscriber coexists with the update wiring.
    int keys = 0;
    backend.eventBus().onKeyDown([&](nova::KeyEvent) { ++keys; });

    CHECK(app.init() == true);
    backend.start();
    for (int i = 0; i < 3; ++i) {
        backend.step();
        backend.keyDown();
    }
    CHECK(m->updates == 3);
    CHECK(keys == 3);

    backend.stop();
    CHECK(app.shutdown() == true);
    expectLog(log, {"recorder:init", "recorder:update", "recorder:update",
                    "recorder:update", "recorder:shutdown"});
}

} // namespace

void runBackendTests() {
    test_name_and_initial_state();
    test_start_step_stop_fires();
    test_step_without_start_is_noop();
    test_start_stop_idempotent();
    test_update_before_draw_ordering();
    test_key_events_unconditional();
    test_no_subscriber_safety();
    test_two_backends_share_one_bus();
    test_composition_end_to_end();
}
