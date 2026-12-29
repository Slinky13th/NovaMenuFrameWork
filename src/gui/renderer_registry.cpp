// src/gui/renderer_registry.cpp
//
// RendererRegistry — factory registry for IRenderer backends.
//
// Current state:
//   - OpenGLRenderer declared but not yet implemented as a source file.
//   - DX11Renderer declared (when NOVA_RENDERER_DX11) but no source file.
//   - SdlRenderer (SDL2+OpenGL3) is the active rendering path and does not
//     use the factory — it is created directly by SimBackend::enableGui().
//   - RendererRegistry is wired for future backends; no existing code calls
//     create_renderer() yet, so the factory does not affect current behaviour.

#include "nova/gui/renderer.hpp"

namespace nova::gui {

std::unordered_map<RenderBackend, RendererFactory>& RendererRegistry::get_factories() {
    static std::unordered_map<RenderBackend, RendererFactory> factories;
    return factories;
}

void RendererRegistry::register_factory(RenderBackend backend, RendererFactory factory) {
    get_factories()[backend] = std::move(factory);
}

IRenderer* RendererRegistry::create_renderer(RenderBackend backend, void* window_handle) {
    auto& factories = get_factories();
    auto it = factories.find(backend);
    if (it != factories.end()) {
        return it->second();
    }
    return nullptr;
}

RenderBackend RendererRegistry::get_default_backend() {
#if defined(NOVA_RENDERER_DX11)
    return RenderBackend::DX11;
#else
    return RenderBackend::OpenGL;
#endif
}

std::vector<RenderBackend> RendererRegistry::get_registered_backends() {
    std::vector<RenderBackend> result;
    for (auto& kv : get_factories()) {
        result.push_back(kv.first);
    }
    return result;
}

} // namespace nova::gui
