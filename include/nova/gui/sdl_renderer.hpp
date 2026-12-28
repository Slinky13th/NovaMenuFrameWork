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

class SdlRenderer : public Renderer {
public:
    SdlRenderer();
    ~SdlRenderer() override;

    // Non-copyable, non-movable (SDL owns raw pointers).
    SdlRenderer(const SdlRenderer&) = delete;
    SdlRenderer& operator=(const SdlRenderer&) = delete;
    SdlRenderer(SdlRenderer&&) = delete;
    SdlRenderer& operator=(SdlRenderer&&) = delete;

    bool create(const char* title, int width, int height) override;
    void destroy() override;
    void beginFrame() override;
    void endFrame() override;
    void pollEvents() override;
    void swapBuffers() override;
    void resize(int width, int height) override;

    // Access to SDL objects for ImGui backend init.
    SDL_Window* sdlWindow() const { return window_; }
    void* glContext() const { return glContext_; }

private:
    SDL_Window* window_{nullptr};
    void* glContext_{nullptr};
};

} // namespace nova::gui
