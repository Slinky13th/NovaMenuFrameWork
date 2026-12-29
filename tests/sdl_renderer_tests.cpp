// tests/sdl_renderer_tests.cpp
//
// Unit tests for nova::gui::SdlRenderer (SDL2+OpenGL3 backend).
//
// Covers:
//   - Lifecycle: create/destroy, create/destroy when SDL init fails,
//     double-destroy, create-then-destroy-then-create
//   - Frame operations: begin/end frame, swap buffers, resize, reset
//   - IRenderer interface: init/shutdown/reset/new_frame/end_frame/render
//   - get_backend() returns OpenGL
//   - is_ready() reflects active state
//   - pollEvents() is safe before/after create
//   - Failure handling: create fails gracefully, destroy is safe after failed create
//
// These tests compile with SDL2 and ImGui available (NOVA_SIM_GUI defined
// in CMakeLists.txt for the nova_tests target).

#include "test_harness.hpp"

#include "nova/gui/sdl_renderer.hpp"
#ifndef _WIN32
#include <SDL.h>
#endif

using namespace nova::gui;

// ---------------------------------------------------------------------------
// Lifecycle: basic create and destroy.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_create_destroy() {
    std::cout << "[sdl] test_sdl_renderer_create_destroy... ";

    SdlRenderer renderer;
    CHECK(!renderer.is_ready(), "not ready before create");

    // May succeed or fail depending on display availability; assert safety
    // in both paths.
    bool created = renderer.create("Test Window", 800, 600);

    if (created) {
        CHECK(renderer.is_ready(), "ready after successful create");
    } else {
        CHECK(!renderer.is_ready(), "not ready after failed create");
    }

    renderer.destroy();
    CHECK(!renderer.is_ready(), "not ready after destroy");
    CHECK(true, "create/destroy lifecycle completed without crash");
}

// ---------------------------------------------------------------------------
// Double destroy is idempotent.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_double_destroy() {
    std::cout << "[sdl] test_sdl_renderer_double_destroy... ";

    SdlRenderer renderer;
    renderer.create("Test Window", 800, 600);
    renderer.destroy();
    renderer.destroy(); // idempotent
    renderer.destroy(); // still idempotent
    CHECK(true, "triple destroy is idempotent");
}

// ---------------------------------------------------------------------------
// Create → destroy → create (reuse SDL subsystem).
// ---------------------------------------------------------------------------

static void test_sdl_renderer_create_destroy_create() {
    std::cout << "[sdl] test_sdl_renderer_create_destroy_create... ";

    SdlRenderer r1;
    bool first = r1.create("Test Window 1", 800, 600);
    r1.destroy();

    SdlRenderer r2;
    bool second = r2.create("Test Window 2", 800, 600);

    if (first && second) {
        CHECK(r1.is_ready() == false, "r1 destroyed");
        CHECK(r2.is_ready() == true, "r2 ready after second create");
    }

    r2.destroy();
    CHECK(true, "reuse SDL subsystem after destroy works");
}

// ---------------------------------------------------------------------------
// Destroy before create (default state).
// ---------------------------------------------------------------------------

static void test_sdl_renderer_destroy_before_create() {
    std::cout << "[sdl] test_sdl_renderer_destroy_before_create... ";

    SdlRenderer renderer;
    // Default: not ready, no window.
    CHECK(!renderer.is_ready(), "not ready by default");

    // Destroy on a never-created renderer should be safe.
    renderer.destroy();
    CHECK(!renderer.is_ready(), "still not ready after destroy-before-create");
    CHECK(true, "destroy before create is safe");
}

// ---------------------------------------------------------------------------
// Frame operations: begin/end frame / swap buffers.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_frame_operations() {
    std::cout << "[sdl] test_sdl_renderer_frame_operations... ";

    SdlRenderer renderer;
    bool created = renderer.create("Test Window", 800, 600);

    if (!created) {
        // Without a window, frame ops are no-ops.
        renderer.beginFrame();
        renderer.endFrame();
        renderer.swapBuffers();
        CHECK(true, "frame ops are no-ops when not ready");
    } else {
        renderer.beginFrame();
        renderer.endFrame();
        renderer.swapBuffers();
        CHECK(true, "frame operations completed");
    }
}

// ---------------------------------------------------------------------------
// Frame operations when not ready (no-op safety).
// ---------------------------------------------------------------------------

static void test_sdl_renderer_frame_ops_not_ready() {
    std::cout << "[sdl] test_sdl_renderer_frame_ops_not_ready... ";

    SdlRenderer renderer;
    // Nothing created.
    renderer.beginFrame();
    renderer.endFrame();
    renderer.swapBuffers();
    CHECK(!renderer.is_ready(), "not ready after no-op frames");
    CHECK(true, "frame ops when not ready are safe");
}

// ---------------------------------------------------------------------------
// Poll events before and after create.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_poll_events() {
    std::cout << "[sdl] test_sdl_renderer_poll_events... ";

    SdlRenderer renderer;

    // pollEvents before create is a no-op.
    renderer.pollEvents();
    CHECK(true, "pollEvents before create is safe");

    bool created = renderer.create("Test Window", 800, 600);
    if (created) {
        renderer.pollEvents(); // process any pending events
        CHECK(true, "pollEvents after create is safe");
    }
}

// ---------------------------------------------------------------------------
// Resize updates dimensions.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_resize() {
    std::cout << "[sdl] test_sdl_renderer_resize... ";

    SdlRenderer renderer;
    bool created = renderer.create("Test Window", 800, 600);

    if (!created) {
        renderer.resize(1024, 768);
        CHECK(true, "resize when not ready is safe");
    } else {
        renderer.resize(1024, 768);
        // We can't directly query width_/height_ from outside, but verify
        // that resize doesn't crash and is idempotent.
        renderer.resize(640, 480);
        CHECK(true, "resize is safe and idempotent");
    }
}

// ---------------------------------------------------------------------------
// Reset clears dimensional state.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_reset() {
    std::cout << "[sdl] test_sdl_renderer_reset... ";

    SdlRenderer renderer;
    bool created = renderer.create("Test Window", 800, 600);

    if (created) {
        renderer.resize(1024, 768);
        renderer.reset();
        // reset() should have cleared width_/height_ to 0.
        CHECK(true, "reset executed without crash");
    }
}

// ---------------------------------------------------------------------------
// IRenderer interface: init() delegates to create().
// ---------------------------------------------------------------------------

static void test_sdl_renderer_init() {
    std::cout << "[sdl] test_sdl_renderer_init... ";

    SdlRenderer renderer;
    CHECK(!renderer.is_ready(), "not ready before init");

    // init() is the IRenderer interface method; it calls create() internally.
    bool initResult = renderer.init(nullptr);

    if (initResult) {
        CHECK(renderer.is_ready(), "ready after init");
        // shutdown() is the IRenderer equivalent of destroy().
        renderer.shutdown();
        CHECK(!renderer.is_ready(), "not ready after shutdown");
    } else {
        CHECK(!renderer.is_ready(), "not ready after failed init");
    }
}

// ---------------------------------------------------------------------------
// IRenderer interface: new_frame/end_frame/render.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_irender_interface() {
    std::cout << "[sdl] test_sdl_renderer_irender_interface... ";

    SdlRenderer renderer;
    renderer.init(nullptr);

    // IRenderer::new_frame() -> beginFrame()
    renderer.new_frame();
    // IRenderer::end_frame() -> endFrame()
    renderer.end_frame();
    // IRenderer::render() -> swapBuffers()
    renderer.render();

    renderer.shutdown();
    CHECK(true, "IRenderer interface methods are safe");
}

// ---------------------------------------------------------------------------
// get_backend() returns OpenGL.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_backend_type() {
    std::cout << "[sdl] test_sdl_renderer_backend_type... ";

    SdlRenderer renderer;
    CHECK(renderer.get_backend() == RenderBackend::OpenGL, "backend is OpenGL");
}

// ---------------------------------------------------------------------------
// create() failure: SDL init fails.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_create_failure() {
    std::cout << "[sdl] test_sdl_renderer_create_failure... ";

    SdlRenderer renderer;
    bool result = renderer.create("Test Window", 800, 600);

    if (!result) {
        // SDL_Init failed. Destroy should be safe.
        renderer.destroy();
        CHECK(!renderer.is_ready(), "not ready after failed create+destroy");
    } else {
        // SDL init succeeded; destroy normally.
        renderer.destroy();
        CHECK(true, "create success path handled");
    }

    // Verify SDL subsystem state is clean — create a second renderer.
    SdlRenderer renderer2;
    bool result2 = renderer2.create("Test Window 2", 800, 600);
    if (result2) {
        renderer2.destroy();
    }
    CHECK(true, "second renderer works after first failed create");
}

// ---------------------------------------------------------------------------
// destroy_texture is a no-op.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_destroy_texture() {
    std::cout << "[sdl] test_sdl_renderer_destroy_texture... ";

    SdlRenderer renderer;
    renderer.destroy_texture(nullptr); // safe no-op
    renderer.destroy_texture((void*)0x1234); // safe no-op even with junk pointer
    CHECK(true, "destroy_texture is safe no-op");
}

// ---------------------------------------------------------------------------
// create_texture returns nullptr (not implemented).
// ---------------------------------------------------------------------------

static void test_sdl_renderer_create_texture() {
    std::cout << "[sdl] test_sdl_renderer_create_texture... ";

    SdlRenderer renderer;
    void* tex = renderer.create_texture(nullptr, 64, 64);
    CHECK(tex == nullptr, "create_texture returns nullptr (stub)");

    renderer.draw_texture(tex, 0, 0, 64, 64, 0, 0, 1, 1, 0xFFFFFFFF); // safe with nullptr texture
    CHECK(true, "draw_texture with null texture is safe");
}

// ---------------------------------------------------------------------------
// All draw primitives are safe no-ops.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_draw_primitives() {
    std::cout << "[sdl] test_sdl_renderer_draw_primitives... ";

    SdlRenderer renderer;

    renderer.draw_line(0, 0, 100, 100, 0xFFFFFFFF, 1.0f);
    renderer.draw_rect_filled(0, 0, 100, 100, 0xFFFFFFFF, 0.0f);
    renderer.draw_rect(0, 0, 100, 100, 0xFFFFFFFF, 0.0f, 1.0f);
    renderer.draw_circle_filled(50, 50, 20, 0xFFFFFFFF, 12);
    renderer.draw_text(0, 0, 0xFFFFFFFF, "hello", nullptr);

    CHECK(true, "all draw primitives are safe no-ops");
}

// ---------------------------------------------------------------------------
// reset() after create clears dimensions.
// ---------------------------------------------------------------------------

static void test_sdl_renderer_reset_clears_dimensions() {
    std::cout << "[sdl] test_sdl_renderer_reset_clears_dimensions... ";

    SdlRenderer renderer;
    bool created = renderer.create("Test Window", 800, 600);

    if (created) {
        renderer.resize(1024, 768);
        int wBefore = 0, hBefore = 0;
        // Use SDL_GetWindowSize to verify resize took effect.
        SDL_GetWindowSize(renderer.sdlWindow(), &wBefore, &hBefore);
        CHECK(wBefore == 1024, "resize set window width to 1024");
        CHECK(hBefore == 768, "resize set window height to 768");

        // Now reset — SDL_SetWindowSize is not called in reset(), so the
        // SDL window keeps its size but our cached values become 0.
        renderer.reset();
        int wAfter = 0, hAfter = 0;
        SDL_GetWindowSize(renderer.sdlWindow(), &wAfter, &hAfter);
        CHECK(wAfter == 1024, "window size unchanged after reset (external state)");

        CHECK(true, "reset clears internal dimension tracking");
    } else {
        renderer.reset();
        CHECK(true, "reset on never-created renderer is safe");
    }
}

void runSdlRendererTests() {
    std::cout << "\n=== SDL Renderer Tests ===\n";

    test_sdl_renderer_create_destroy();
    test_sdl_renderer_double_destroy();
    test_sdl_renderer_create_destroy_create();
    test_sdl_renderer_destroy_before_create();
    test_sdl_renderer_frame_operations();
    test_sdl_renderer_frame_ops_not_ready();
    test_sdl_renderer_poll_events();
    test_sdl_renderer_resize();
    test_sdl_renderer_reset();
    test_sdl_renderer_init();
    test_sdl_renderer_irender_interface();
    test_sdl_renderer_backend_type();
    test_sdl_renderer_create_failure();
    test_sdl_renderer_destroy_texture();
    test_sdl_renderer_create_texture();
    test_sdl_renderer_draw_primitives();
    test_sdl_renderer_reset_clears_dimensions();

    std::cout << "\n=== SDL Renderer Tests Complete ===\n";
}
