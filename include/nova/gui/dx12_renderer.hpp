// include/nova/gui/dx12_renderer.hpp
//
// DirectX 12 renderer implementation using ImGui_ImplDX12 and ImGui_ImplWin32.
// Guarded by #ifdef _WIN32 since it targets Windows only.

#pragma once

#include "nova/gui/renderer.hpp"

#ifdef _WIN32

#include <d3d12.h>
#include <dxgi1_4.h>
#include <unordered_map>
#include <windows.h>

namespace nova::gui {

// ---------------------------------------------------------------------------
// Dx12Renderer — DirectX 12 backend for nova::gui::IRenderer
// ---------------------------------------------------------------------------
//
// Uses ImGui_ImplWin32 as the platform backend and ImGui_ImplDX12 as the
// renderer backend. Initialization is performed via initFromSwapChain which
// accepts a IDXGISwapChain3* along with the required D3D12 resources.
//
class Dx12Renderer : public IRenderer {
public:
    Dx12Renderer();
    ~Dx12Renderer() override;

    // --- Lifecycle (IRenderer) ---
    bool init(void* window_handle) override;
    void shutdown() override;
    void reset() override;

    // --- Frame management (IRenderer) ---
    void new_frame() override;
    void end_frame() override;
    void render() override;
    void present() override;

    // --- Draw primitives (IRenderer) ---
    void draw_line(float x1, float y1, float x2, float y2, uint32_t color, float thickness = 1.0f) override;
    void draw_rect_filled(float x1, float y1, float x2, float y2, uint32_t color, float rounding = 0.0f) override;
    void draw_rect(float x1, float y1, float x2, float y2, uint32_t color, float rounding = 0.0f, float thickness = 1.0f) override;
    void draw_circle_filled(float cx, float cy, float radius, uint32_t color, int segments = 12) override;
    void draw_text(float x, float y, uint32_t color, const char* text, const char* text_end = nullptr) override;

    // --- Texture management (IRenderer) ---
    void* create_texture(const void* data, int width, int height) override;
    void destroy_texture(void* texture) override;
    void draw_texture(void* texture, float x, float y, float w, float h,
                      float u0, float v0, float u1, float v1, uint32_t tint_color) override;

    // --- Query (IRenderer) ---
    RenderBackend get_backend() const override { return RenderBackend::DX12; }
    bool is_ready() const override { return ready_; }

    // -----------------------------------------------------------------------
    // Additional Dx12-specific helpers
    // -----------------------------------------------------------------------

    /**
     * @brief Initialise the ImGui DX12 backend from an existing swap chain.
     *
     * Call this after creating the swap chain and D3D12 device/queue but
     * before the first render frame.  The renderer takes ownership of the
     * references held internally (does not Release the passed interfaces).
     *
     * @param swap_chain       Pointer to IDXGISwapChain3 (from CreateSwapChain).
     * @param device           D3D12 device pointer.
     * @param command_queue    D3D12 command queue pointer.
     * @param num_frames_in_flight Number of frames in flight (typically 2 or 3).
     * @param rtv_format       Render-target view format (e.g. DXGI_FORMAT_R8G8B8A8_UNORM_SRGB).
     * @param dsv_format       Depth-stencil view format (e.g. DXGI_FORMAT_D32_FLOAT).
     * @param srv_heap         Descriptor heap for SRV allocations.
     * @return true on success.
     */
    bool initFromSwapChain(
        IDXGISwapChain3* swap_chain,
        ID3D12Device* device,
        ID3D12CommandQueue* command_queue,
        int num_frames_in_flight,
        DXGI_FORMAT rtv_format,
        DXGI_FORMAT dsv_format,
        ID3D12DescriptorHeap* srv_heap);

    /**
     * @brief Render a single frame — calls ImGui_ImplDX12_RenderDrawData.
     *
     * Must be called from inside a command-list close / execute sequence.
     * The caller is responsible for beginning/ending the render pass and
     * presenting the swap chain.
     *
     * @param command_list D3D12 graphics command list (closed, ready to execute).
     */
    void renderFrame(ID3D12GraphicsCommandList* command_list);

    /**
     * @brief Handle window resize — present and re-create swap-chain buffers.
     *
     * @param width  New client width in pixels.
     * @param height New client height in pixels.
     */
    void onResize(int width, int height);

private:
    bool ready_ = false;
    void* window_handle_ = nullptr;

    // D3D12 resources (owned externally, not released by this class)
    IDXGISwapChain3* swap_chain_ = nullptr;
    ID3D12Device* device_ = nullptr;
    ID3D12CommandQueue* command_queue_ = nullptr;
    ID3D12DescriptorHeap* srv_heap_ = nullptr;
    int num_frames_in_flight_ = 0;

    // Per-frame resources (back buffers)
    static constexpr int MAX_FRAMES_IN_FLIGHT = 3;
    ID3D12Resource* render_targets_[MAX_FRAMES_IN_FLIGHT] = {};
    D3D12_CPU_DESCRIPTOR_HANDLE rtv_handle_heap_[MAX_FRAMES_IN_FLIGHT] = {};

    // ImGui texture tracking — maps ImTextureID to our internal SRV GPU handle
    struct TextureEntry {
        void* texture = nullptr;  // original user pointer (for destroy)
        D3D12_GPU_DESCRIPTOR_HANDLE gpu_srv = {};
    };
    std::unordered_map<ImTextureID, TextureEntry> textures_;

    // Helper: allocate an SRV for a texture and return its GPU handle
    D3D12_GPU_DESCRIPTOR_HANDLE create_srv(const void* data, int width, int height);
    void destroy_srv(D3D12_GPU_DESCRIPTOR_HANDLE gpu_srv);

    // Next free descriptor index in the shared SRV heap (per-instance)
    UINT srv_descriptor_index_ = 0;
};

} // namespace nova::gui

#endif // _WIN32
