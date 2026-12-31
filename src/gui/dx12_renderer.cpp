#include <cstdint>
// src/gui/dx12_renderer.cpp
//
// DirectX 12 renderer implementation for nova::gui::IRenderer.
// Uses ImGui_ImplWin32 (platform backend) and ImGui_ImplDX12 (renderer backend).

#include "nova/gui/dx12_renderer.hpp"

#ifdef _WIN32

// ---------------------------------------------------------------------------
// Include the actual ImGui DX12/Win32 backend source files so their inline
// implementations are compiled into this translation unit.
// ---------------------------------------------------------------------------
#define IMGUI_IMPL_DX12_CUSTOM_VULKAN_INSTANCE 0


// Include the Windows headers needed by ImGui_ImplWin32 and DX12
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d12.h>
#include "imgui_impl_win32.h"
#include "imgui_impl_dx12.h"
// Minimal d3dx12.h replacements
struct CD3DX12_HEAP_PROPERTIES : public D3D12_HEAP_PROPERTIES {
    CD3DX12_HEAP_PROPERTIES() = default;
    explicit CD3DX12_HEAP_PROPERTIES(const D3D12_HEAP_PROPERTIES& o) : D3D12_HEAP_PROPERTIES(o) {}
    explicit CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE t) {
        Type = t; CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
        MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN; CreationNodeMask = 1; VisibleNodeMask = 1;
    }
};
struct CD3DX12_RESOURCE_DESC : public D3D12_RESOURCE_DESC {
    CD3DX12_RESOURCE_DESC() = default;
    explicit CD3DX12_RESOURCE_DESC(const D3D12_RESOURCE_DESC& o) : D3D12_RESOURCE_DESC(o) {}
    static CD3DX12_RESOURCE_DESC Buffer(UINT64 w, D3D12_RESOURCE_FLAGS f = D3D12_RESOURCE_FLAG_NONE, UINT64 a = 0) {
        CD3DX12_RESOURCE_DESC r{};
        r.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; r.Alignment = a; r.Width = w; r.Height = 1;
        r.DepthOrArraySize = 1; r.MipLevels = 1; r.Format = DXGI_FORMAT_UNKNOWN;
        r.SampleDesc.Count = 1; r.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR; r.Flags = f;
        return r;
    }
};
struct CD3DX12_CPU_DESCRIPTOR_HANDLE : public D3D12_CPU_DESCRIPTOR_HANDLE {
    CD3DX12_CPU_DESCRIPTOR_HANDLE() = default;
    explicit CD3DX12_CPU_DESCRIPTOR_HANDLE(const D3D12_CPU_DESCRIPTOR_HANDLE& o) : D3D12_CPU_DESCRIPTOR_HANDLE(o) {}
    CD3DX12_CPU_DESCRIPTOR_HANDLE(const D3D12_CPU_DESCRIPTOR_HANDLE& o, INT off, UINT inc) {
        ptr = o.ptr + static_cast<SIZE_T>(off) * static_cast<SIZE_T>(inc);
    }
};
struct CD3DX12_GPU_DESCRIPTOR_HANDLE : public D3D12_GPU_DESCRIPTOR_HANDLE {
    CD3DX12_GPU_DESCRIPTOR_HANDLE() = default;
    explicit CD3DX12_GPU_DESCRIPTOR_HANDLE(const D3D12_GPU_DESCRIPTOR_HANDLE& o) : D3D12_GPU_DESCRIPTOR_HANDLE(o) {}
    explicit CD3DX12_GPU_DESCRIPTOR_HANDLE(UINT64 p) { ptr = p; }
};
struct CD3DX12_TEXTURE_COPY_LOCATION : public D3D12_TEXTURE_COPY_LOCATION {
    CD3DX12_TEXTURE_COPY_LOCATION() = default;
    explicit CD3DX12_TEXTURE_COPY_LOCATION(const D3D12_TEXTURE_COPY_LOCATION& o) : D3D12_TEXTURE_COPY_LOCATION(o) {}
    CD3DX12_TEXTURE_COPY_LOCATION(ID3D12Resource* res, D3D12_TEXTURE_COPY_TYPE t) {
        pResource = res; Type = t; PlacedFootprint = {}; SubresourceIndex = 0;
    }
    CD3DX12_TEXTURE_COPY_LOCATION(ID3D12Resource* res, UINT sub) {
        pResource = res; Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; PlacedFootprint = {}; SubresourceIndex = sub;
    }
};
struct CD3DX12_RESOURCE_BARRIER {
    static D3D12_RESOURCE_BARRIER Transition(ID3D12Resource* res, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
        D3D12_RESOURCE_BARRIER b = {};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = res; b.Transition.StateBefore = before;
        b.Transition.StateAfter = after; b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        return b;
    }
};
namespace nova::gui {

// ---------------------------------------------------------------------------
// Dx12Renderer â€” constructor / destructor
// ---------------------------------------------------------------------------

Dx12Renderer::Dx12Renderer() = default;
Dx12Renderer::~Dx12Renderer() { shutdown(); }

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

bool Dx12Renderer::init(void* window_handle) {
    if (!window_handle) {
        return false;
    }
    if (win32_initialized_) {
        return window_handle_ == window_handle;
    }

    window_handle_ = window_handle;

    if (!ImGui::GetCurrentContext()) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        owns_imgui_context_ = true;
    }

    if (!ImGui_ImplWin32_Init(window_handle_)) {
        shutdown();
        return false;
    }

    win32_initialized_ = true;
    return true;
}

bool Dx12Renderer::initFromSwapChain(
    IDXGISwapChain3* swap_chain,
    ID3D12Device* device,
    ID3D12CommandQueue* command_queue,
    int num_frames_in_flight,
    DXGI_FORMAT rtv_format,
    DXGI_FORMAT dsv_format,
    ID3D12DescriptorHeap* srv_heap)
{
    if (!swap_chain || !device || !command_queue || !srv_heap ||
        num_frames_in_flight <= 0 ||
        num_frames_in_flight > MAX_FRAMES_IN_FLIGHT ||
        !win32_initialized_ || dx12_initialized_) {
        return false;
    }

    swap_chain_ = swap_chain;
    device_ = device;
    command_queue_ = command_queue;
    srv_heap_ = srv_heap;
    num_frames_in_flight_ = num_frames_in_flight;

    srv_descriptor_next_index_ = 0;
    srv_descriptor_capacity_ = srv_heap_->GetDesc().NumDescriptors;

    if (srv_descriptor_capacity_ == 0) {
        shutdown();
        return false;
    }

    // Create the RTV descriptor heap.
    D3D12_DESCRIPTOR_HEAP_DESC rtv_desc = {};
    rtv_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtv_desc.NumDescriptors = num_frames_in_flight_;
    rtv_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;

    if (FAILED(device_->CreateDescriptorHeap(
            &rtv_desc, IID_PPV_ARGS(&rtv_heap_)))) {
        shutdown();
        return false;
    }

    if (FAILED(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_)))) {
        shutdown();
        return false;
    }

    fence_event_ = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (!fence_event_) {
        shutdown();
        return false;
    }

    UINT rtv_increment =
        device_->GetDescriptorHandleIncrementSize(
            D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_CPU_DESCRIPTOR_HANDLE rtv_handle =
        rtv_heap_->GetCPUDescriptorHandleForHeapStart();

    for (int i = 0; i < num_frames_in_flight_; ++i) {
        if (FAILED(swap_chain_->GetBuffer(
                i, IID_PPV_ARGS(&render_targets_[i])))) {
            shutdown();
            return false;
        }

        device_->CreateRenderTargetView(
            render_targets_[i], nullptr, rtv_handle);

        rtv_handle_heap_[i] = rtv_handle;
        rtv_handle.ptr += rtv_increment;
    }

    ImGui_ImplDX12_InitInfo init_info = {};
    init_info.Device = device_;
    init_info.CommandQueue = command_queue_;
    init_info.NumFramesInFlight = num_frames_in_flight_;
    init_info.RTVFormat = rtv_format;
    init_info.DSVFormat = dsv_format;
    init_info.SrvDescriptorHeap = srv_heap_;
    init_info.UserData = this;

    init_info.SrvDescriptorAllocFn =
        [](ImGui_ImplDX12_InitInfo* info,
           D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu,
           D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu)
    {
        auto* self = static_cast<Dx12Renderer*>(info->UserData);

        if (!self || !out_cpu || !out_gpu ||
            self->srv_descriptor_next_index_ >=
                self->srv_descriptor_capacity_) {
            return;
        }

        UINT index = self->srv_descriptor_next_index_++;

        UINT increment =
            self->device_->GetDescriptorHandleIncrementSize(
                D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

        D3D12_CPU_DESCRIPTOR_HANDLE cpu =
            self->srv_heap_->GetCPUDescriptorHandleForHeapStart();

        D3D12_GPU_DESCRIPTOR_HANDLE gpu =
            self->srv_heap_->GetGPUDescriptorHandleForHeapStart();

        cpu.ptr += static_cast<SIZE_T>(index) * increment;
        gpu.ptr += static_cast<UINT64>(index) * increment;

        *out_cpu = cpu;
        *out_gpu = gpu;
    };

    init_info.SrvDescriptorFreeFn =
        [](ImGui_ImplDX12_InitInfo*,
           D3D12_CPU_DESCRIPTOR_HANDLE,
           D3D12_GPU_DESCRIPTOR_HANDLE)
    {
        // The application owns the descriptor heap.
        // Descriptors are reclaimed when the renderer shuts down.
    };

    if (!ImGui_ImplDX12_Init(&init_info)) {
        shutdown();
        return false;
    }

    dx12_initialized_ = true;
    ready_ = true;

    return true;
}

void Dx12Renderer::waitForGpu() {
    if (!command_queue_ || !fence_ || !fence_event_) {
        return;
    }

    const UINT64 current_fence = ++fence_value_;
    if (SUCCEEDED(command_queue_->Signal(fence_, current_fence))) {
        if (fence_->GetCompletedValue() < current_fence) {
            fence_->SetEventOnCompletion(current_fence, fence_event_);
            WaitForSingleObject(fence_event_, INFINITE);
        }
    }
}

void Dx12Renderer::shutdown() {
    waitForGpu();
    ready_ = false;

    if (dx12_initialized_) {
        ImGui_ImplDX12_Shutdown();
        dx12_initialized_ = false;
    }

    if (win32_initialized_) {
        ImGui_ImplWin32_Shutdown();
        win32_initialized_ = false;
    }

    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        if (render_targets_[i]) {
            render_targets_[i]->Release();
            render_targets_[i] = nullptr;
        }

        rtv_handle_heap_[i] = {};
    }

    if (rtv_heap_) {
        rtv_heap_->Release();
        rtv_heap_ = nullptr;
    }

    if (fence_) { fence_->Release(); fence_ = nullptr; }
    if (fence_event_) { CloseHandle(fence_event_); fence_event_ = nullptr; }

    if (owns_imgui_context_ && ImGui::GetCurrentContext()) {
        ImGui::DestroyContext();
    }

    owns_imgui_context_ = false;

    swap_chain_ = nullptr;
    device_ = nullptr;
    command_queue_ = nullptr;
    srv_heap_ = nullptr;

    window_handle_ = nullptr;
    num_frames_in_flight_ = 0;
    srv_descriptor_next_index_ = 0;
    srv_descriptor_capacity_ = 0;
}

void Dx12Renderer::reset() {
    // Invalidate device objects so that ImGui can recreate them.
    ImGui_ImplDX12_InvalidateDeviceObjects();
    ImGui_ImplDX12_CreateDeviceObjects();
}

// ---------------------------------------------------------------------------
// Frame management
// ---------------------------------------------------------------------------

void Dx12Renderer::new_frame() {
    ImGui_ImplWin32_NewFrame();
    ImGui_ImplDX12_NewFrame();
    ImGui::NewFrame();
}

void Dx12Renderer::end_frame() {
    ImGui::EndFrame();
}

void Dx12Renderer::render() {
    ImGui::Render();
}
// ---------------------------------------------------------------------------
// Draw primitives â€” all delegate to the native ImGui API directly.
// The DX12 backend handles rasterisation automatically because we are using
// the Dear ImGui rendering pipeline (ImGui_ImplDX12_RenderDrawData).
// ---------------------------------------------------------------------------

void Dx12Renderer::draw_line(float x1, float y1, float x2, float y2,
                             uint32_t color, float thickness) {
    ImGui::GetBackgroundDrawList()->AddLine(
        ImVec2(x1, y1), ImVec2(x2, y2), color, thickness);
}

void Dx12Renderer::draw_rect_filled(float x1, float y1, float x2, float y2,
                                    uint32_t color, float rounding) {
    ImGui::GetBackgroundDrawList()->AddRectFilled(
        ImVec2(x1, y1), ImVec2(x2, y2), color, rounding);
}

void Dx12Renderer::draw_rect(float x1, float y1, float x2, float y2,
                             uint32_t color, float rounding, float thickness) {
    ImGui::GetBackgroundDrawList()->AddRect(
        ImVec2(x1, y1), ImVec2(x2, y2), color, rounding, 0, thickness);
}

void Dx12Renderer::draw_circle_filled(float cx, float cy, float radius,
                                      uint32_t color, int segments) {
    ImGui::GetBackgroundDrawList()->AddCircleFilled(
        ImVec2(cx, cy), radius, color, segments);
}

void Dx12Renderer::draw_text(float x, float y, uint32_t color,
                             const char* text, const char* text_end) {
    ImGui::GetBackgroundDrawList()->AddText(
        nullptr, 0.f, ImVec2(x, y), color, text, text_end);
}

// ---------------------------------------------------------------------------
// Texture management
// ---------------------------------------------------------------------------

void* Dx12Renderer::create_texture(const void*, int, int) {
    return nullptr;
}

void Dx12Renderer::destroy_texture(void*) {
}

void Dx12Renderer::draw_texture(
    void*, float, float, float, float,
    float, float, float, float, uint32_t) {
}
// ---------------------------------------------------------------------------
// DX12-specific helpers
// ---------------------------------------------------------------------------

void Dx12Renderer::renderFrame(ID3D12GraphicsCommandList* command_list) {
    if (!swap_chain_ || !command_list) return;
    UINT idx = swap_chain_->GetCurrentBackBufferIndex();
    if (idx >= static_cast<UINT>(num_frames_in_flight_) || !render_targets_[idx]) return;

    D3D12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        render_targets_[idx], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    command_list->ResourceBarrier(1, &barrier);
    command_list->OMSetRenderTargets(1, &rtv_handle_heap_[idx], FALSE, nullptr);
    ID3D12DescriptorHeap* heaps[] = { srv_heap_ };
    command_list->SetDescriptorHeaps(1, heaps);
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), command_list);

    barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        render_targets_[idx], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    command_list->ResourceBarrier(1, &barrier);
}

void Dx12Renderer::onResize(int width, int height) {
    if (!swap_chain_ || !device_ || !rtv_heap_ || width <= 0 || height <= 0) return;
    waitForGpu();

    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        if (render_targets_[i]) {
            render_targets_[i]->Release();
            render_targets_[i] = nullptr;
        }
        rtv_handle_heap_[i] = {};
    }

    if (FAILED(swap_chain_->ResizeBuffers(num_frames_in_flight_, width, height, DXGI_FORMAT_UNKNOWN, DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH))) return;

    D3D12_CPU_DESCRIPTOR_HANDLE handle = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    const UINT descriptorSize = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    for (int i = 0; i < num_frames_in_flight_; ++i) {
        if (SUCCEEDED(swap_chain_->GetBuffer(i, IID_PPV_ARGS(&render_targets_[i])))) {
            device_->CreateRenderTargetView(render_targets_[i], nullptr, handle);
            rtv_handle_heap_[i] = handle;
        }
        handle = CD3DX12_CPU_DESCRIPTOR_HANDLE(handle, 1, descriptorSize);
    }

    ImGui::GetIO().DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
}

void Dx12Renderer::present() {
    if (swap_chain_) swap_chain_->Present(1, 0);
}

} // namespace nova::gui

#endif // _WIN32

