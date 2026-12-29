// src/gui/sdl_renderer.cpp
//
// SDL2 + OpenGL3 implementation of the Renderer interface.
//
// Initializes an SDL window with an OpenGL 3.x context, sets up ImGui's
// SDL2 and OpenGL3 backends, and handles per-frame begin/poll/end/swap.

#include "nova/gui/sdl_renderer.hpp"

#ifdef NOVA_HAS_SDL2

#include <SDL.h>
#include <SDL_opengl.h>

#include "imgui.h"
#include "imgui_impl_sdl2.h"

// Use system GL loader (SDL_opengl.h) instead of imgui's embedded gl3w.
#define IMGUI_IMPL_OPENGL_LOADER_CUSTOM
#include "imgui_impl_opengl3.h"

namespace nova::gui {

SdlRenderer::SdlRenderer() = default;
SdlRenderer::~SdlRenderer() { destroy(); }

bool SdlRenderer::create(const char* title, int width, int height) {
    if (active_) return true;

    // Initialize SDL with video and timer subsystems.
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) < 0) {
        return false;
    }

    // OpenGL 3.x context request.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    window_ = SDL_CreateWindow(
        title,
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        width, height,
        SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE
    );
    // Only call SDL_Quit() if we own a window that needs teardown.
    // If window creation fails, SDL stays initialized so a second
    // SdlRenderer::create() will reuse it via SDL_Init's no-op path.
    if (!window_) {
        return false;
    }

    glContext_ = SDL_GL_CreateContext(window_);
    SDL_GL_MakeCurrent(window_, glContext_);
    SDL_GL_SetSwapInterval(1); // VSync

    width_ = width;
    height_ = height;

    // Setup ImGui context and backends.
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.Fonts->AddFontDefault();

    ImGui_ImplSDL2_InitForOpenGL(window_, glContext_);
    ImGui_ImplOpenGL3_Init("#version 330");

    active_ = true;
    return true;
}

void SdlRenderer::destroy() {
    if (!active_) return;

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    if (glContext_) {
        SDL_GL_DeleteContext(glContext_);
        glContext_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    SDL_Quit();

    active_ = false;
}

void SdlRenderer::beginFrame() {
    if (!active_) return;
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();
}

void SdlRenderer::endFrame() {
    if (!active_) return;
    ImGui::Render();
    int displayW, displayH;
    SDL_GL_GetDrawableSize(window_, &displayW, &displayH);
    glViewport(0, 0, displayW, displayH);
    glClearColor(0.12f, 0.12f, 0.13f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void SdlRenderer::pollEvents() {
    if (!active_) return;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        ImGui_ImplSDL2_ProcessEvent(&event);
        if (event.type == SDL_QUIT) break;
        if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE
            && event.window.windowID == SDL_GetWindowID(window_)) {
            SDL_Event quit;
            quit.type = SDL_QUIT;
            SDL_PushEvent(&quit);
            break;
        }
    }
}

void SdlRenderer::swapBuffers() {
    if (!active_) return;
    SDL_GL_SwapWindow(window_);
}

void SdlRenderer::resize(int width, int height) {
    if (!active_) return;
    width_ = width;
    height_ = height;
    if (window_) SDL_SetWindowSize(window_, width, height);
}

void SdlRenderer::reset() {
    // Reset dimensional state; actual recreation happens in create().
    width_  = 0;
    height_ = 0;
}

} // namespace nova::gui

#endif // NOVA_HAS_SDL2
