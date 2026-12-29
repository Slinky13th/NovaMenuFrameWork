// include/nova/gui/sdl_renderer.hpp
//
// SDL2 + OpenGL3 backend for the Nova GUI layer.
//
// Implements the Renderer abstract interface using SDL2 for windowing/input
// and OpenGL3 (via ImGui's GL3 bindings) for rendering.

#pragma once
#include "nova/gui/renderer.hpp"

#ifdef __cplusplus
extern "C" {
#endif

struct SDL_Window;

#ifdef __cplusplus
}
#endif

namespace nova::gui {

class SdlRenderer : public IRenderer {
public:
    SdlRenderer();
    ~SdlRenderer() override;

    // Non-copyable, non-movable (SDL owns raw pointers).
    SdlRenderer(const SdlRenderer&) = delete;
    SdlRenderer& operator=(const SdlRenderer&) = delete;
    SdlRenderer(SdlRenderer&&) = delete;
    SdlRenderer& operator=(SdlRenderer&&) = delete;

    // SDL-specific lifecycle methods (not part of IRenderer).
    bool create(const char* title, int width, int height);
    void destroy();
    void beginFrame();
    void endFrame();
    void pollEvents();
    void swapBuffers();
    void resize(int width, int height);

    // IRenderer interface (delegates to ImGui or stubs).
    bool init(void* window_handle) override { return create("NovaMenu", 1280, 720); }
    void shutdown() override { destroy(); }
    void reset() override;
    void new_frame() override { beginFrame(); }
    void end_frame() override { endFrame(); }
    void present() override {}
    void render() override { swapBuffers(); }
    void draw_line(float, float, float, float, uint32_t, float) override {}
    void draw_rect_filled(float, float, float, float, uint32_t, float) override {}
    void draw_rect(float, float, float, float, uint32_t, float, float) override {}
    void draw_circle_filled(float, float, float, uint32_t, int) override {}
    void draw_text(float, float, uint32_t, const char*, const char*) override {}
    void* create_texture(const void*, int, int) override { return nullptr; }
    void destroy_texture(void*) override {}
    void draw_texture(void*, float, float, float, float, float, float, float, float, uint32_t) override {}
    RenderBackend get_backend() const override { return RenderBackend::OpenGL; }
    bool is_ready() const override { return active_; }

    // Access to SDL objects for ImGui backend init.
    SDL_Window* sdlWindow() const { return window_; }
    void* glContext() const { return glContext_; }

private:
    SDL_Window* window_{nullptr};
    void* glContext_{nullptr};
    bool active_{false};
    int width_{0};
    int height_{0};
};

} // namespace nova::gui
