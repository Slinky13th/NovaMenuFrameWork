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
// Dx12Renderer — constructor / destructor
// ---------------------------------------------------------------------------

Dx12Renderer::Dx12Renderer() = default;
Dx12Renderer::~Dx12Renderer() { shutdown(); }

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

bool Dx12Renderer::init(void* window_handle) {
    if (ready_) return true;

    window_handle_ = window_handle;
    if (!ImGui::GetCurrentContext()) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    }

    // Initialise the Win32 platform backend first.
    if (!ImGui_ImplWin32_Init(window_handle)) {
        return false;
    }

    ready_ = true;
    return true;
}

void Dx12Renderer::shutdown() {
    if (!ready_) return;

    // Release per-frame render targets.
    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        if (render_targets_[i]) {
            render_targets_[i]->Release();
            render_targets_[i] = nullptr;
        }
    }

    // Destroy tracked SRVs.
    for (auto& [id, entry] : textures_) {
        destroy_srv(entry.gpu_srv);
    }
    textures_.clear();

    // Shutdown the DX12 backend.
    ImGui_ImplDX12_Shutdown();
    ImGui_ImplWin32_Shutdown();

    swap_chain_ = nullptr;
    device_ = nullptr;
    command_queue_ = nullptr;
    srv_heap_ = nullptr;
    num_frames_in_flight_ = 0;
    ready_ = false;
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
// Draw primitives — all delegate to the native ImGui API directly.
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

D3D12_GPU_DESCRIPTOR_HANDLE Dx12Renderer::create_srv(const void* data, int width, int height) {
    // Create a minimal 1x1 texture in memory.
    const uint8_t pixel[4] = { 0xFF, 0xFF, 0xFF, 0xFF };

    D3D12_RESOURCE_DESC textureDesc = {};
    textureDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    textureDesc.Alignment = 0;
    textureDesc.Width = width;
    textureDesc.Height = height;
    textureDesc.DepthOrArraySize = 1;
    textureDesc.MipLevels = 1;
    textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    textureDesc.SampleDesc.Count = 1;
    textureDesc.SampleDesc.Quality = 0;
    textureDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    textureDesc.Flags = D3D12_RESOURCE_FLAG_NONE;

    CD3DX12_HEAP_PROPERTIES heapProps(D3D12_HEAP_TYPE_DEFAULT);
    CD3DX12_RESOURCE_DESC resDesc(textureDesc);

    ID3D12Resource* tex = nullptr;
    const HRESULT hr = device_->CreateCommittedResource(
        &heapProps,
        D3D12_HEAP_FLAG_NONE,
        &resDesc,
        D3D12_RESOURCE_STATE_COPY_DEST,
        nullptr, // pOptimizedClearValue
        IID_PPV_ARGS(&tex));

    if (FAILED(hr)) {
        return {};
    }

    // Upload the texture data from CPU to GPU.
    const SIZE_T uploadBufferSize = (((width * height * 4) + 255) & ~255);
    CD3DX12_HEAP_PROPERTIES uploadHeapProps(D3D12_HEAP_TYPE_UPLOAD);
    CD3DX12_RESOURCE_DESC uploadResDesc = CD3DX12_RESOURCE_DESC::Buffer(uploadBufferSize);

    ID3D12Resource* uploadBuffer = nullptr;
    const HRESULT upload_hr = device_->CreateCommittedResource(
        &uploadHeapProps,
        D3D12_HEAP_FLAG_NONE,
        &uploadResDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ,
        nullptr,
        IID_PPV_ARGS(&uploadBuffer));

    if (FAILED(upload_hr)) {
        tex->Release();
        return {};
    }

    // Map and copy the data.
    void* mapped = nullptr;
    D3D12_RANGE range = { 0, static_cast<SIZE_T>(uploadBufferSize) };
    const HRESULT map_hr = uploadBuffer->Map(0, &range, &mapped);
    if (SUCCEEDED(map_hr)) {
        const uint8_t* src = static_cast<const uint8_t*>(data);
        for (int y = 0; y < height; ++y) {
            memcpy(static_cast<uint8_t*>(mapped) + y * uploadBufferSize / height,
                   src + y * width * 4,
                   static_cast<size_t>(width) * 4);
        }
        uploadBuffer->Unmap(0, nullptr);
    }

    // Issue the copy from upload buffer to the actual texture.
    ID3D12GraphicsCommandList* cmd_list = nullptr;
    device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
                               nullptr, nullptr, IID_PPV_ARGS(&cmd_list));
    if (cmd_list) {
        CD3DX12_TEXTURE_COPY_LOCATION srcLoc(uploadBuffer, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT);
        CD3DX12_TEXTURE_COPY_LOCATION dstLoc(tex, 0u);

        srcLoc.PlacedFootprint.Offset = 0;
        srcLoc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        srcLoc.PlacedFootprint.Footprint.Width = static_cast<UINT>(width);
        srcLoc.PlacedFootprint.Footprint.Height = static_cast<UINT>(height);
        srcLoc.PlacedFootprint.Footprint.Depth = 1;
        srcLoc.PlacedFootprint.Footprint.RowPitch = static_cast<UINT>(uploadBufferSize / height);

        cmd_list->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);
        auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            tex, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        cmd_list->ResourceBarrier(1, &barrier);

        cmd_list->Close();

        // Execute immediately on the command queue.
        ID3D12CommandList* lists[] = { cmd_list };
        command_queue_->ExecuteCommandLists(1, lists);

        cmd_list->Release();
    }

    uploadBuffer->Release();

    // Create an SRV for this texture in the shared descriptor heap.
    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.ResourceMinLODClamp = 0.f;

    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle;
    D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle;

    if (srv_heap_) {
        // Use the heap's CPU base.  Advance by one descriptor slot.
        const UINT descSize = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        static UINT next_cpu_index = 0;
        // We need a persistent allocation — use the first N descriptors from srv_heap_.
        // For simplicity, allocate one per texture using an offset.
        // (In production you'd pool these.)

        // Re-allocate each time for simplicity — the backend will handle it.
        const D3D12_CPU_DESCRIPTOR_HANDLE base = srv_heap_->GetCPUDescriptorHandleForHeapStart();
        cpuHandle = CD3DX12_CPU_DESCRIPTOR_HANDLE(base, next_cpu_index++, descSize);
        gpuHandle = CD3DX12_GPU_DESCRIPTOR_HANDLE(base.ptr + static_cast<UINT64>(next_cpu_index - 1) * descSize);

        device_->CreateShaderResourceView(tex, &srvDesc, cpuHandle);
    } else {
        // Fallback: create a temporary heap.
        D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
        heapDesc.NumDescriptors = 1;
        heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

        ID3D12DescriptorHeap* temp_heap = nullptr;
        device_->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&temp_heap));
        cpuHandle = temp_heap->GetCPUDescriptorHandleForHeapStart();
        gpuHandle = CD3DX12_GPU_DESCRIPTOR_HANDLE(cpuHandle.ptr);

        device_->CreateShaderResourceView(tex, &srvDesc, cpuHandle);
        temp_heap->Release();
    }

    tex->Release();

    return gpuHandle;
}

void Dx12Renderer::destroy_srv(D3D12_GPU_DESCRIPTOR_HANDLE gpu_srv) {
    if (!gpu_srv.ptr || !srv_heap_) return;
    // We don't have the CPU handle stored, but the heap retains it until
    // ImGui_ImplDX12_Shutdown.  For a clean shutdown we can skip individual
    // destruction — DX12 will clean up on Shutdown.
}

void* Dx12Renderer::create_texture(const void* data, int width, int height) {
    if (!device_) return nullptr;

    const D3D12_GPU_DESCRIPTOR_HANDLE gpu_srv = create_srv(data, width, height);
    if (gpu_srv.ptr == 0) return nullptr;

    ImTextureID tex_id = reinterpret_cast<ImTextureID>(gpu_srv.ptr);

    TextureEntry entry;
    entry.texture = const_cast<void*>(data); // user data pointer (for destroy tracking)
    entry.gpu_srv = gpu_srv;
    textures_[tex_id] = entry;

    return reinterpret_cast<void*>(static_cast<uintptr_t>(tex_id));
}

void Dx12Renderer::destroy_texture(void* texture) {
    if (!texture) return;

    const ImTextureID tex_id = static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(texture));
    const auto it = textures_.find(tex_id);
    if (it != textures_.end()) {
        destroy_srv(it->second.gpu_srv);
        textures_.erase(it);
    }
}

void Dx12Renderer::draw_texture(void* texture, float x, float y, float w, float h,
                                float u0, float v0, float u1, float v1,
                                uint32_t tint_color) {
    if (!texture) return;
    ImGui::GetBackgroundDrawList()->AddImage(
        static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(texture)),
        ImVec2(x, y), ImVec2(x + w, y + h),
        ImVec2(u0, v0), ImVec2(u1, v1),
        tint_color);
}

// ---------------------------------------------------------------------------
// DX12-specific helpers
// ---------------------------------------------------------------------------

bool Dx12Renderer::initFromSwapChain(
    IDXGISwapChain3* swap_chain,
    ID3D12Device* device,
    ID3D12CommandQueue* command_queue,
    int num_frames_in_flight,
    DXGI_FORMAT rtv_format,
    DXGI_FORMAT dsv_format,
    ID3D12DescriptorHeap* srv_heap) {

    if (!swap_chain || !device || !command_queue) return false;

    swap_chain_ = swap_chain;
    device_ = device;
    command_queue_ = command_queue;
    srv_heap_ = srv_heap;
    num_frames_in_flight_ = num_frames_in_flight;

    // Create RTV descriptor heap for render targets.
    D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
    rtvHeapDesc.NumDescriptors = num_frames_in_flight;
    rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;

    ID3D12DescriptorHeap* rtv_heap = nullptr;
    const HRESULT hr = device_->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&rtv_heap));
    if (FAILED(hr)) {
        return false;
    }

    // Create render target views for each back buffer.
    D3D12_CPU_DESCRIPTOR_HANDLE handle = rtv_heap->GetCPUDescriptorHandleForHeapStart();
    const UINT descriptorSize = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    for (int i = 0; i < num_frames_in_flight; ++i) {
        render_targets_[i] = nullptr;
        swap_chain_->GetBuffer(i, IID_PPV_ARGS(&render_targets_[i]));
        device_->CreateRenderTargetView(render_targets_[i], nullptr, handle);
        rtv_handle_heap_[i] = handle;
        handle = CD3DX12_CPU_DESCRIPTOR_HANDLE(handle, 1, descriptorSize);
    }

    static ID3D12DescriptorHeap* s_persistent_rtv_heap = nullptr;
    if (s_persistent_rtv_heap) s_persistent_rtv_heap->Release();
    s_persistent_rtv_heap = rtv_heap;

    ImGui_ImplDX12_InitInfo init_info = {};
    init_info.Device = device_;
    init_info.CommandQueue = command_queue_;
    init_info.NumFramesInFlight = num_frames_in_flight;
    init_info.RTVFormat = rtv_format;
    init_info.DSVFormat = dsv_format;
    init_info.SrvDescriptorHeap = srv_heap;
    init_info.UserData = srv_heap;
    init_info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo* info, D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu, D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu) {
        auto* heap = static_cast<ID3D12DescriptorHeap*>(info->UserData);
        static UINT next_idx = 0;
        const UINT inc = info->Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        D3D12_CPU_DESCRIPTOR_HANDLE cpu = heap->GetCPUDescriptorHandleForHeapStart();
        D3D12_GPU_DESCRIPTOR_HANDLE gpu = heap->GetGPUDescriptorHandleForHeapStart();
        cpu.ptr += static_cast<SIZE_T>(next_idx) * inc;
        gpu.ptr += static_cast<UINT64>(next_idx) * inc;
        ++next_idx;
        *out_cpu = cpu;
        *out_gpu = gpu;
    };
    init_info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE, D3D12_GPU_DESCRIPTOR_HANDLE) {};

    if (!ImGui_ImplDX12_Init(&init_info)) {
        return false;
    }

    ready_ = true;
    return true;
}

void Dx12Renderer::renderFrame(ID3D12GraphicsCommandList* command_list) {
    if (!swap_chain_ || !command_list) return;
    UINT idx = swap_chain_->GetCurrentBackBufferIndex();
    if (idx >= static_cast<UINT>(num_frames_in_flight_) || !render_targets_[idx]) return;

    D3D12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        render_targets_[idx], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    command_list->ResourceBarrier(1, &barrier);
    command_list->OMSetRenderTargets(1, &rtv_handle_heap_[idx], FALSE, nullptr);

    ImGui::Render();
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), command_list);

    barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        render_targets_[idx], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    command_list->ResourceBarrier(1, &barrier);
}

void Dx12Renderer::onResize(int width, int height) {
    // Release current back buffers.
    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        if (render_targets_[i]) {
            render_targets_[i]->Release();
            render_targets_[i] = nullptr;
        }
    }

    // Resize the swap chain.
    const HRESULT hr = swap_chain_->ResizeBuffers(
        num_frames_in_flight_, width, height,
        DXGI_FORMAT_UNKNOWN, DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH);

    if (FAILED(hr)) return;

    // Recreate RTVs for the new back buffers.
    D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
    rtvHeapDesc.NumDescriptors = num_frames_in_flight_;
    rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;

    ID3D12DescriptorHeap* rtv_heap = nullptr;
    const HRESULT create_hr = device_->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&rtv_heap));
    if (FAILED(create_hr)) return;

    D3D12_CPU_DESCRIPTOR_HANDLE handle = rtv_heap->GetCPUDescriptorHandleForHeapStart();
    const UINT descriptorSize = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    for (int i = 0; i < num_frames_in_flight_; ++i) {
        swap_chain_->GetBuffer(i, IID_PPV_ARGS(&render_targets_[i]));
        device_->CreateRenderTargetView(render_targets_[i], nullptr, handle);
        rtv_handle_heap_[i] = handle;
        handle = CD3DX12_CPU_DESCRIPTOR_HANDLE(handle, 1, descriptorSize);
    }

    rtv_heap->Release();

    // Notify ImGui of the new viewport size.
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
}

void Dx12Renderer::present() {
    if (swap_chain_) swap_chain_->Present(1, 0);
}

} // namespace nova::gui

#endif // _WIN32
