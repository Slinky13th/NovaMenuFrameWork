// include/nova/gui/renderer.hpp
//
// Abstract renderer interface for the Nova GUI layer.
//
// Separates the GUI framework from the underlying graphics API so that:
//   - Tests can inject a null/mock renderer
//   - Future backends (GTA, etc.) swap in their own implementation
//   - The menu renderer stays API-agnostic

#pragma once
#include <string>
#include <vector>

namespace nova::gui {

// Abstract renderer that the GUI layer talks to.
class Renderer {
public:
    virtual ~Renderer() = default;

    // Create and destroy the render target (window + GL context).
    virtual bool create(const char* title, int width, int height) = 0;
    virtual void destroy() = 0;

    // Begin/end a frame. Called once per frame before/after drawing.
    virtual void beginFrame() = 0;
    virtual void endFrame() = 0;

    // Poll and pump OS events. Called in the main loop before step().
    virtual void pollEvents() = 0;

    // Swap buffers / present the frame. Called after endFrame().
    virtual void swapBuffers() = 0;

    // Resize the window.
    virtual void resize(int width, int height) = 0;

    // Window size (updated by resize).
    int width() const { return width_; }
    int height() const { return height_; }

    // True if the render target is alive.
    bool active() const { return active_; }

protected:
    Renderer() = default;
    int width_{0}, height_{0};
    bool active_{false};
};

} // namespace nova::gui
