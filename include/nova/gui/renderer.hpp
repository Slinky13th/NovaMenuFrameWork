// include/nova/gui/renderer.hpp
//
// Abstract renderer interface for cross-platform rendering (OpenGL/DX11).
// Allows swapping backends without modifying the GUI layer.

#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <functional>
#include <unordered_map>

#ifdef NOVA_SIM_GUI
#include "imgui.h"
#endif

namespace nova::gui {

// ---------------------------------------------------------------------------
// Vertex / Primitive types (backend-agnostic)
// ---------------------------------------------------------------------------

struct RenderVertex {
    float pos[3];     // position (x, y, z)
    float uv[2];      // texture coordinates
    uint32_t col;     // RGBA color
};

struct RenderIndex {
    uint32_t indices[3]; // triangle index list
};

enum class RenderBackend {
    OpenGL,   // Default Linux/macOS backend
    DX11,     // Windows DirectX 11 backend
    DX12,     // Windows DirectX 12 backend
    Software  // Fallback software renderer
};

enum class RenderPrimitiveType {
    Line,
    Triangle,
    Circle,
    Rectangle,
    Text
};

// ---------------------------------------------------------------------------
// Abstract Renderer Interface
// ---------------------------------------------------------------------------

class IRenderer {
public:
    virtual ~IRenderer() = default;

    // --- Lifecycle ---
    virtual bool init(void* window_handle) = 0;
    virtual void shutdown() = 0;
    virtual void reset() = 0;  // reset internal state (e.g., on resize)

    // --- Frame management ---
    virtual void new_frame() = 0;
    virtual void end_frame() = 0;
    virtual void render() = 0; // submit all accumulated draw commands
    virtual void present() = 0; // swap buffers / present frame to screen

    // --- Draw primitives (backend-agnostic) ---
    virtual void draw_line(
        float x1, float y1, float x2, float y2,
        uint32_t color, float thickness = 1.0f) = 0;

    virtual void draw_rect_filled(
        float x1, float y1, float x2, float y2,
        uint32_t color, float rounding = 0.0f) = 0;

    virtual void draw_rect(
        float x1, float y1, float x2, float y2,
        uint32_t color, float rounding = 0.0f, float thickness = 1.0f) = 0;

    virtual void draw_circle_filled(
        float cx, float cy, float radius,
        uint32_t color, int segments = 12) = 0;

    virtual void draw_text(
        float x, float y,
        uint32_t color,
        const char* text,
        const char* text_end = nullptr) = 0;

    // --- Texture management ---
    virtual void* create_texture(const void* data, int width, int height) = 0;
    virtual void destroy_texture(void* texture) = 0;
    virtual void draw_texture(
        void* texture,
        float x, float y, float w, float h,
        float u0 = 0.0f, float v0 = 0.0f,
        float u1 = 1.0f, float v1 = 1.0f,
        uint32_t tint_color = 0xFFFFFFFF) = 0;

    // --- Query ---
    virtual RenderBackend get_backend() const = 0;
    virtual bool is_ready() const = 0;

protected:
    IRenderer() = default;
    IRenderer(const IRenderer&) = delete;
    IRenderer& operator=(const IRenderer&) = delete;
};

// ---------------------------------------------------------------------------
// Renderer Factory
// ---------------------------------------------------------------------------

using RendererFactory = std::function<IRenderer*()>;

class RendererRegistry {
public:
    // Register a renderer factory with a backend type.
    static void register_factory(RenderBackend backend, RendererFactory factory);

    // Create a renderer of the specified backend type.
    static IRenderer* create_renderer(RenderBackend backend, void* window_handle = nullptr);

    // Get the default backend for the current platform.
    static RenderBackend get_default_backend();

    // Get all registered backends.
    static std::vector<RenderBackend> get_registered_backends();

private:
    static std::unordered_map<RenderBackend, RendererFactory>& get_factories();
};

// ---------------------------------------------------------------------------
// OpenGL Renderer Stub (when NOVA_SIM_GUI is defined)
// ---------------------------------------------------------------------------

#ifdef NOVA_SIM_GUI

class OpenGLRenderer : public IRenderer {
public:
    OpenGLRenderer();
    ~OpenGLRenderer() override;

    bool init(void* window_handle) override;
    void shutdown() override;
    void reset() override;

    void new_frame() override;
    void end_frame() override;
    void render() override;
    void present() override;

    void draw_line(float x1, float y1, float x2, float y2, uint32_t color, float thickness) override;
    void draw_rect_filled(float x1, float y1, float x2, float y2, uint32_t color, float rounding) override;
    void draw_rect(float x1, float y1, float x2, float y2, uint32_t color, float rounding, float thickness) override;
    void draw_circle_filled(float cx, float cy, float radius, uint32_t color, int segments) override;
    void draw_text(float x, float y, uint32_t color, const char* text, const char* text_end) override;

    void* create_texture(const void* data, int width, int height) override;
    void destroy_texture(void* texture) override;
    void draw_texture(void* texture, float x, float y, float w, float h,
                      float u0, float v0, float u1, float v1, uint32_t tint_color) override;

    RenderBackend get_backend() const override { return RenderBackend::OpenGL; }
    bool is_ready() const override { return ready_; }

private:
    bool ready_ = false;
    void* window_ = nullptr;
};

// ---------------------------------------------------------------------------
// DX11 Renderer Stub (when NOVA_RENDERER_DX11 is defined)
// ---------------------------------------------------------------------------

#ifdef NOVA_RENDERER_DX11
class DX11Renderer : public IRenderer {
public:
    DX11Renderer();
    ~DX11Renderer() override;

    bool init(void* window_handle) override;
    void shutdown() override;
    void reset() override;

    void new_frame() override;
    void end_frame() override;
    void render() override;
    void present() override;

    void draw_line(float x1, float y1, float x2, float y2, uint32_t color, float thickness) override;
    void draw_rect_filled(float x1, float y1, float x2, float y2, uint32_t color, float rounding) override;
    void draw_rect(float x1, float y1, float x2, float y2, uint32_t color, float rounding, float thickness) override;
    void draw_circle_filled(float cx, float cy, float radius, uint32_t color, int segments) override;
    void draw_text(float x, float y, uint32_t color, const char* text, const char* text_end) override;

    void* create_texture(const void* data, int width, int height) override;
    void destroy_texture(void* texture) override;
    void draw_texture(void* texture, float x, float y, float w, float h,
                      float u0, float v0, float u1, float v1, uint32_t tint_color) override;

    RenderBackend get_backend() const override { return RenderBackend::DX11; }
    bool is_ready() const override { return ready_; }

private:
    bool ready_ = false;
    void* window_ = nullptr;
    void* d3d11_device_ = nullptr;
    void* d3d11_device_context_ = nullptr;
    void* swap_chain_ = nullptr;
};
#endif // NOVA_RENDERER_DX11

#endif // NOVA_SIM_GUI

} // namespace nova::gui
