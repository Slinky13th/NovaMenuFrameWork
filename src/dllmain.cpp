#ifndef _WIN32
#error "dllmain.cpp requires Windows (_WIN32)"
#endif

#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <utility>

#include "imgui.h"
#include "nova/core/menu.hpp"
#include "nova/core/menu_manager.hpp"
#include "nova/features/category.hpp"
#include "nova/features/feature_factory.hpp"
#include "nova/features/feature_registry.hpp"
#include "nova/gta/gtav_enhanced_backend.hpp"
#include "nova/gta/script_thread_hook.hpp"
#include "nova/gui/dx12_renderer.hpp"
#include "nova/gui/font_loader.hpp"
#include "nova/gui/menu_renderer.hpp"
#include "nova/platform/win32_input.hpp"

namespace {

std::atomic<bool> g_running{true};
std::atomic<bool> g_hooks_installed{false};
std::atomic<bool> g_menu_open{true};

HMODULE g_hInstance = nullptr;
HWND g_game_hwnd = nullptr;

nova::gui::Dx12Renderer* g_renderer = nullptr;
nova::Win32Input* g_input = nullptr;
nova::features::FeatureRegistry* g_registry = nullptr;
nova::gta::GtaEnhancedFeatureBackend* g_backend = nullptr;
nova::MenuManager* g_menu_manager = nullptr;
nova::gui::MenuRenderer* g_menu_renderer = nullptr;
nova::Submenu* g_root_menu = nullptr;
nova::gta::ScriptThreadHook* g_script_hook = nullptr;

ID3D12Device* g_d3d_device = nullptr;
ID3D12CommandQueue* g_cmd_queue = nullptr;
ID3D12DescriptorHeap* g_srv_heap = nullptr;
ID3D12CommandAllocator* g_cmd_alloc = nullptr;
ID3D12GraphicsCommandList* g_cmd_list = nullptr;
ID3D12Fence* g_frame_fence = nullptr;
HANDLE g_fence_event = nullptr;
UINT64 g_fence_value = 0;

using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*, UINT, UINT);
using Present1Fn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
using ExecuteCommandListsFn = void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*, UINT, ID3D12CommandList* const*);

PresentFn oPresent = nullptr;
Present1Fn oPresent1 = nullptr;
ExecuteCommandListsFn oExecuteCommandLists = nullptr;
void** g_swapchain_vtable = nullptr;
void** g_cmdqueue_vtable = nullptr;
std::chrono::steady_clock::time_point g_last_frame = std::chrono::steady_clock::now();

void log_dx12(const std::string& msg) {
    namespace fs = std::filesystem;

    wchar_t local_app_data[MAX_PATH] = {};
    DWORD len = GetEnvironmentVariableW(
        L"LOCALAPPDATA",
        local_app_data,
        MAX_PATH
    );

    if (len == 0 || len >= MAX_PATH) {
        OutputDebugStringA((msg + "\n").c_str());
        return;
    }

    std::error_code ec;
    fs::path log_dir = fs::path(local_app_data) / L"NovaMenu";
    fs::create_directories(log_dir, ec);

    if (ec) {
        OutputDebugStringA((msg + "\n").c_str());
        return;
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);

    std::ofstream log_file(log_dir / L"novamenu_dx12.log", std::ios::app);

    if (log_file.is_open()) {
        log_file
            << "[" << st.wYear << "-"
            << st.wMonth << "-"
            << st.wDay << " "
            << st.wHour << ":"
            << st.wMinute << ":"
            << st.wSecond << "."
            << st.wMilliseconds << "] "
            << msg << "\n";
    } else {
        OutputDebugStringA((msg + "\n").c_str());
    }
}
bool patch_vtable_entry(void** vtable, std::size_t index, void* hook_fn, void** orig_out) {
    if (!vtable) return false;
    DWORD old_protect = 0;
    if (!VirtualProtect(&vtable[index], sizeof(void*), PAGE_EXECUTE_READWRITE, &old_protect)) return false;
    if (orig_out && !*orig_out) *orig_out = vtable[index];
    vtable[index] = hook_fn;
    VirtualProtect(&vtable[index], sizeof(void*), old_protect, &old_protect);
    return true;
}

void build_ingame_menu() {
    g_root_menu = new nova::Submenu("Nova Menu");
    g_menu_manager = new nova::MenuManager();
    g_menu_manager->setRoot(g_root_menu);

    const std::pair<nova::features::FeatureCategory, const char*> cats[] = {
        {nova::features::FeatureCategory::Self, "Self"},
        {nova::features::FeatureCategory::Vehicle, "Vehicle"},
        {nova::features::FeatureCategory::Weapons, "Weapons"},
        {nova::features::FeatureCategory::World, "World"},
        {nova::features::FeatureCategory::Teleport, "Teleport"},
        {nova::features::FeatureCategory::Protections, "Protections"},
        {nova::features::FeatureCategory::Online, "Online"},
    };

    for (const auto& [cat, label] : cats) {
        auto* sub = new nova::Submenu(label);

        if (g_registry) {
            for (const auto& f : g_registry->allFeatures()) {
                if (!f || f->category() != cat) continue;

                nova::features::Feature* feat = f.get();

                auto* tog = sub->add<nova::Toggle>(
                    feat->name(), feat->isEnabled()
                );

                tog->setAction([feat, tog]() {
                    bool next = !feat->isEnabled();
                    feat->setEnabled(next);
                    if (next) feat->onInit();
                    else feat->onShutdown();
                    tog->setValue(feat->isEnabled());
                });

                nova::Choice* vehicleClassChoice = nullptr;
                nova::Choice* vehicleModelChoice = nullptr;
                nova::features::FeatureOption* vehicleClassOption = nullptr;
                nova::features::FeatureOption* vehicleModelOption = nullptr;

                for (auto& opt : feat->options()) {
                    if (opt.kind() == nova::features::OptionKind::IntRange) {
                        auto* r = sub->add<nova::IntRange>(
                            opt.label(), opt.intMin(), opt.intMax(), opt.getInt()
                        );
                        r->setAction([feat, &opt, r]() {
                            opt.setInt(r->value());
                            feat->execute(0.016f);
                        });
                    }
                    else if (opt.kind() == nova::features::OptionKind::FloatRange) {
                        auto* r = sub->add<nova::FloatRange>(
                            opt.label(), opt.floatMin(), opt.floatMax(), opt.getFloat()
                        );
                        r->setAction([feat, &opt, r]() {
                            opt.setFloat(static_cast<float>(r->value()));
                            feat->execute(0.016f);
                        });
                    }
                    else if (opt.kind() == nova::features::OptionKind::Choice) {
                        auto* c = sub->add<nova::Choice>(
                            opt.label(), opt.options()
                        );

                        if (opt.name() == "vehicle_class") {
                            vehicleClassChoice = c;
                            vehicleClassOption = &opt;
                        }
                        else if (opt.name() == "vehicle_model") {
                            vehicleModelChoice = c;
                            vehicleModelOption = &opt;
                        }
                        else {
                            c->setAction([feat, &opt, c]() {
                                if (c->index() < opt.options().size()) {
                                    opt.setChoiceIndex(c->index());
                                    feat->execute(0.016f);
                                }
                            });
                        }
                    }
                }

                // Keep the live vehicle dropdowns synchronized with the feature options.
                if (vehicleClassChoice && vehicleModelChoice &&
                    vehicleClassOption && vehicleModelOption) {

                    vehicleClassChoice->setAction([
                        vehicleClassChoice,
                        vehicleModelChoice,
                        vehicleClassOption,
                        vehicleModelOption
                    ]() {
                        if (vehicleClassChoice->index() >=
                            vehicleClassOption->options().size()) {
                            return;
                        }

                        vehicleClassOption->setChoiceIndex(
                            vehicleClassChoice->index()
                        );

                        vehicleModelChoice->setOptions(
                            vehicleModelOption->options()
                        );
                    });

                    vehicleModelChoice->setAction([
                        vehicleModelChoice,
                        vehicleModelOption
                    ]() {
                        if (vehicleModelChoice->index() <
                            vehicleModelOption->options().size()) {
                            vehicleModelOption->setChoiceIndex(
                                vehicleModelChoice->index()
                            );
                        }
                    });
                }
            }
        }

        g_root_menu->addRaw(sub);
    }
}
void STDMETHODCALLTYPE hkExecuteCommandLists(
    ID3D12CommandQueue* queue,
    UINT num_lists,
    ID3D12CommandList* const* lists
) {
    static std::atomic<bool> first_call{false};
    const bool diagnose = !first_call.exchange(true);

    if (diagnose) {
        log_dx12("EXECUTE HOOK: entered");
    }

    if (!g_cmd_queue && queue &&
        queue->GetDesc().Type == D3D12_COMMAND_LIST_TYPE_DIRECT) {
        g_cmd_queue = queue;
        log_dx12("Captured D3D12 DIRECT command queue");
    }

    if (diagnose) {
        log_dx12("EXECUTE HOOK: before original");
    }

    oExecuteCommandLists(queue, num_lists, lists);

    if (diagnose) {
        log_dx12("EXECUTE HOOK: returned from original");
    }
}

void render_overlay_frame(IDXGISwapChain3* swap_chain) {
   if (!g_running.load() || !swap_chain || !g_cmd_queue) return;
static std::atomic<bool> s_frame_diagnostics_done{false};
const bool diagnose_frame = !s_frame_diagnostics_done.exchange(true);
    auto frame_log = [diagnose_frame](const char* message) {
        if (diagnose_frame) log_dx12(message);
    };

    frame_log("FRAME DIAGNOSTIC: entered render_overlay_frame");
if (!g_renderer) {
    log_dx12("Entering renderer initialization");

        DXGI_SWAP_CHAIN_DESC sc_desc = {};

        if (SUCCEEDED(swap_chain->GetDesc(&sc_desc)) && SUCCEEDED(swap_chain->GetDevice(IID_PPV_ARGS(&g_d3d_device)))) {
            g_game_hwnd = sc_desc.OutputWindow;
            D3D12_DESCRIPTOR_HEAP_DESC srv_desc = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 64, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 };
            if (SUCCEEDED(g_d3d_device->CreateDescriptorHeap(
        &srv_desc, IID_PPV_ARGS(&g_srv_heap))) &&
    SUCCEEDED(g_d3d_device->CreateCommandAllocator(
        D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_cmd_alloc))) &&
    SUCCEEDED(g_d3d_device->CreateCommandList(
        0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_cmd_alloc, nullptr,
        IID_PPV_ARGS(&g_cmd_list))) &&
    SUCCEEDED(g_d3d_device->CreateFence(
        0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_frame_fence)))) {

    g_fence_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);

if (!g_fence_event) {
    log_dx12("DX12 initialization failed: CreateEventW");
    return;
}

if (!g_cmd_list) {
    log_dx12("DX12 initialization failed: command list is null");
    return;
}

if (FAILED(g_cmd_list->Close())) {
    log_dx12("DX12 initialization failed: command list Close");
    return;
}

g_renderer = new nova::gui::Dx12Renderer();

if (!g_renderer->init(reinterpret_cast<void*>(g_game_hwnd))) {
    log_dx12("ERROR: Win32 renderer initialization failed");
    delete g_renderer;
    g_renderer = nullptr;
    return;
}

// Initialize the DX12 renderer using the captured swap chain.
const int frame_count = static_cast<int>(sc_desc.BufferCount);

if (frame_count <= 0 || frame_count > 3) {
    log_dx12("ERROR: Unsupported DX12 swap chain buffer count");
    delete g_renderer;
    g_renderer = nullptr;
    return;
}

if (!g_renderer->initFromSwapChain(
        swap_chain,
        g_d3d_device,
        g_cmd_queue,
        frame_count,
        sc_desc.BufferDesc.Format,
        DXGI_FORMAT_UNKNOWN,
        g_srv_heap)) {
    log_dx12("ERROR: Dx12Renderer DX12 initialization failed");
    delete g_renderer;
    g_renderer = nullptr;
    return;
}

log_dx12("DX12 renderer backend initialized successfully");

nova::gui::MenuRenderer::setupDarkTheme();
nova::gui::loadCustomFonts(ImGui::GetIO(), 17.0f);

g_input = new nova::Win32Input();
g_input->attach(g_game_hwnd);
g_input->setMenuVisible(g_menu_open.load());

build_ingame_menu();

g_menu_renderer = new nova::gui::MenuRenderer();
g_menu_renderer->setMenuManager(g_menu_manager);
g_menu_renderer->bindOnlineErrorNotifications();

g_script_hook = new nova::gta::ScriptThreadHook();

g_script_hook->setTickCallback(
    [](std::uint64_t) {
        if (g_backend) {
            g_backend->drainScriptQueue();
        }
    });

log_dx12("Dx12Renderer + MenuRenderer initialized on swap chain");

		}
        }
    }
    static bool s_prev_toggle = false;
    bool toggle_down = ((GetAsyncKeyState(VK_F5) & 0x8000) != 0) || ((GetAsyncKeyState(VK_INSERT) & 0x8000) != 0);
    if (toggle_down && !s_prev_toggle) {
        bool next = !g_menu_open.load();
        g_menu_open.store(next);
        if (g_input) g_input->setMenuVisible(next);
        log_dx12(next ? "Menu toggled OPEN" : "Menu toggled HIDDEN");
    }
    s_prev_toggle = toggle_down;

    const auto now = std::chrono::steady_clock::now();
    const float dt = std::chrono::duration<float>(now - g_last_frame).count();
    g_last_frame = now;
    if (g_script_hook && g_script_hook->isInstalled()) g_script_hook->simulateTick();
    if (g_backend) g_backend->executeFrame(dt);
    if (g_registry) g_registry->updateAll();

    if (g_renderer && g_renderer->is_ready() && g_menu_renderer && g_menu_open.load()) {
        if (GetAsyncKeyState(VK_RIGHT) & 1) g_menu_manager->navigate(nova::MenuManager::Direction::Right);
        else if (GetAsyncKeyState(VK_LEFT) & 1) g_menu_manager->navigate(nova::MenuManager::Direction::Left);
        else if (GetAsyncKeyState(VK_DOWN) & 1) g_menu_manager->navigate(nova::MenuManager::Direction::Down);
        else if (GetAsyncKeyState(VK_UP) & 1) g_menu_manager->navigate(nova::MenuManager::Direction::Up);
        else if ((GetAsyncKeyState(VK_RETURN) & 1) || (GetAsyncKeyState(VK_SPACE) & 1)) g_menu_manager->select();
        else if (GetAsyncKeyState(VK_ESCAPE) & 1) { g_menu_open.store(false); if (g_input) g_input->setMenuVisible(false); }

        frame_log("FRAME: before new_frame");
        g_renderer->new_frame();
        frame_log("FRAME: after new_frame");

        ImVec2 disp = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, disp.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(disp.x * 0.78f, disp.y * 0.82f), ImGuiCond_Always);

        ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground;

        frame_log("FRAME: before ImGui Begin");
        const bool menu_visible = ImGui::Begin("NovaMenu", nullptr, flags);
        frame_log("FRAME: after ImGui Begin");

        if (menu_visible) {
            frame_log("FRAME: before MenuRenderer draw");
            g_menu_renderer->draw();
            frame_log("FRAME: after MenuRenderer draw");
        }

        ImGui::End();
        frame_log("FRAME: after ImGui End");

        g_renderer->render();
        frame_log("FRAME: after ImGui Render");
frame_log("FRAME: before DX12 resource validation");
// Wait until the GPU has finished using the previous command allocator.
if (!g_frame_fence || !g_fence_event || !g_cmd_alloc ||
    !g_cmd_list || !g_srv_heap || !g_cmd_queue) {
    log_dx12("GPU submission aborted: required DX12 resource is null");
    return;
}

if (g_fence_value > 0 &&
    g_frame_fence->GetCompletedValue() < g_fence_value) {

    HRESULT wait_hr = g_frame_fence->SetEventOnCompletion(
        g_fence_value, g_fence_event);

    if (FAILED(wait_hr)) {
        log_dx12("DX12 fence wait registration failed");
        return;
    }

    DWORD wait_result = WaitForSingleObject(g_fence_event, 5000);

    if (wait_result != WAIT_OBJECT_0) {
        log_dx12("DX12 fence wait timed out or failed");
        return;
    }
}

// Previous GPU work is complete. Reset the command allocator and list.
frame_log("FRAME: before allocator Reset");
HRESULT alloc_hr = g_cmd_alloc->Reset();
frame_log("FRAME: after allocator Reset");

if (FAILED(alloc_hr)) {
    log_dx12("DX12 command allocator reset failed");
    return;
}

frame_log("FRAME: before command list Reset");
HRESULT list_hr = g_cmd_list->Reset(g_cmd_alloc, nullptr);
frame_log("FRAME: after command list Reset");

if (FAILED(list_hr)) {
    log_dx12("DX12 command list reset failed");
    return;
}

ID3D12DescriptorHeap* heaps[] = { g_srv_heap };
g_cmd_list->SetDescriptorHeaps(1, heaps);
frame_log("FRAME: after SetDescriptorHeaps");

log_dx12("Submitting NovaMenu GPU command list");

g_renderer->renderFrame(g_cmd_list);
frame_log("FRAME: after renderFrame");

HRESULT close_hr = g_cmd_list->Close();
frame_log("FRAME: after command list Close");

if (FAILED(close_hr)) {
    log_dx12("DX12 command list close failed");
    return;
}

ID3D12CommandList* lists[] = { g_cmd_list };
g_cmd_queue->ExecuteCommandLists(1, lists);

const UINT64 next_fence_value = g_fence_value + 1;

HRESULT signal_hr = g_cmd_queue->Signal(
    g_frame_fence, next_fence_value);

if (SUCCEEDED(signal_hr)) {
    g_fence_value = next_fence_value;
    log_dx12("NovaMenu GPU command list submitted successfully");
} else {
    log_dx12("DX12 queue fence signal failed");
}

    } // Close renderer/menu rendering block
} // Close render_overlay_frame
HRESULT STDMETHODCALLTYPE hkPresent(
    IDXGISwapChain3* swap_chain,
    UINT sync_interval,
    UINT flags
) {
    render_overlay_frame(swap_chain);
    return oPresent(swap_chain, sync_interval, flags);
}

HRESULT STDMETHODCALLTYPE hkPresent1(
    IDXGISwapChain3* swap_chain,
    UINT sync_interval,
    UINT flags,
    const DXGI_PRESENT_PARAMETERS* present_parameters
) {
    return oPresent1(swap_chain, sync_interval, flags, present_parameters);
}
bool install_dx12_hooks() {
    WNDCLASSEXA wc = {
        sizeof(wc), 0, DefWindowProcA, 0, 0, g_hInstance,
        nullptr, nullptr, nullptr, nullptr, "NovaDummyDX12", nullptr
    };

    RegisterClassExA(&wc);

    HWND dummy = CreateWindowExA(
        0, "NovaDummyDX12", "Dummy",
        WS_OVERLAPPEDWINDOW, 0, 0, 100, 100,
        nullptr, nullptr, g_hInstance, nullptr
    );

    if (!dummy) {
        UnregisterClassA("NovaDummyDX12", g_hInstance);
        log_dx12("Hook installation failed: dummy window creation");
        return false;
    }

    IDXGIFactory4* factory = nullptr;
    ID3D12Device* dev = nullptr;
    ID3D12CommandQueue* queue = nullptr;
    IDXGISwapChain1* sc1 = nullptr;
    IDXGISwapChain3* sc3 = nullptr;

    bool execute_installed = false;
    bool present_installed = false;
    bool present1_installed = false;
    bool ok = false;

    // Clear any stale state before attempting installation.
    g_hooks_installed.store(false);
    oExecuteCommandLists = nullptr;
    oPresent = nullptr;
    oPresent1 = nullptr;
    g_swapchain_vtable = nullptr;
    g_cmdqueue_vtable = nullptr;

    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
        log_dx12("Hook installation failed: CreateDXGIFactory1");
        goto cleanup;
    }

    if (FAILED(D3D12CreateDevice(
        nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev)))) {
        log_dx12("Hook installation failed: D3D12CreateDevice");
        goto cleanup;
    }

    {
        D3D12_COMMAND_QUEUE_DESC qdesc = {};
        qdesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;

        if (FAILED(dev->CreateCommandQueue(
            &qdesc, IID_PPV_ARGS(&queue)))) {
            log_dx12("Hook installation failed: CreateCommandQueue");
            goto cleanup;
        }
    }

    {
        DXGI_SWAP_CHAIN_DESC1 sc_desc = {};
        sc_desc.Width = 100;
        sc_desc.Height = 100;
        sc_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sc_desc.SampleDesc.Count = 1;
        sc_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sc_desc.BufferCount = 2;
        sc_desc.Scaling = DXGI_SCALING_STRETCH;
        sc_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        sc_desc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;

        if (FAILED(factory->CreateSwapChainForHwnd(
            queue, dummy, &sc_desc, nullptr, nullptr, &sc1))) {
            log_dx12("Hook installation failed: CreateSwapChainForHwnd");
            goto cleanup;
        }
    }

    if (FAILED(sc1->QueryInterface(IID_PPV_ARGS(&sc3)))) {
        log_dx12("Hook installation failed: swapchain QueryInterface");
        goto cleanup;
    }

    g_swapchain_vtable = *reinterpret_cast<void***>(sc3);
    g_cmdqueue_vtable = *reinterpret_cast<void***>(queue);

    // Install ExecuteCommandLists first.
    execute_installed = patch_vtable_entry(
        g_cmdqueue_vtable,
        10,
        reinterpret_cast<void*>(&hkExecuteCommandLists),
        reinterpret_cast<void**>(&oExecuteCommandLists)
    );

    if (!execute_installed) {
        log_dx12("Hook installation failed: ExecuteCommandLists");
        goto rollback;
    }

    // Install Present.
    present_installed = patch_vtable_entry(
        g_swapchain_vtable,
        8,
        reinterpret_cast<void*>(&hkPresent),
        reinterpret_cast<void**>(&oPresent)
    );

    if (!present_installed) {
        log_dx12("Hook installation failed: Present");
        goto rollback;
    }

    // Install Present1.
    present1_installed = patch_vtable_entry(
        g_swapchain_vtable,
        22,
        reinterpret_cast<void*>(&hkPresent1),
        reinterpret_cast<void**>(&oPresent1)
    );

    if (!present1_installed) {
        log_dx12("Hook installation failed: Present1");
        goto rollback;
    }

    g_hooks_installed.store(true);
    ok = true;
    log_dx12("All three DX12 hooks installed successfully");
    goto cleanup;

rollback:
    // Restore only hooks that were successfully installed.
    if (present1_installed && oPresent1) {
        patch_vtable_entry(
            g_swapchain_vtable, 22,
            reinterpret_cast<void*>(oPresent1), nullptr
        );
    }

    if (present_installed && oPresent) {
        patch_vtable_entry(
            g_swapchain_vtable, 8,
            reinterpret_cast<void*>(oPresent), nullptr
        );
    }

    if (execute_installed && oExecuteCommandLists) {
        patch_vtable_entry(
            g_cmdqueue_vtable, 10,
            reinterpret_cast<void*>(oExecuteCommandLists), nullptr
        );
    }

    oPresent1 = nullptr;
    oPresent = nullptr;
    oExecuteCommandLists = nullptr;

    g_swapchain_vtable = nullptr;
    g_cmdqueue_vtable = nullptr;
    g_hooks_installed.store(false);

cleanup:
    if (sc3) sc3->Release();
    if (sc1) sc1->Release();
    if (queue) queue->Release();
    if (dev) dev->Release();
    if (factory) factory->Release();

    DestroyWindow(dummy);
    UnregisterClassA("NovaDummyDX12", g_hInstance);

    return ok;
}
void remove_dx12_hooks() {
    if (g_hooks_installed.exchange(false)) {
        if (g_swapchain_vtable && oPresent) patch_vtable_entry(g_swapchain_vtable, 8, reinterpret_cast<void*>(oPresent), nullptr);
        if (g_swapchain_vtable && oPresent1) patch_vtable_entry(g_swapchain_vtable, 22, reinterpret_cast<void*>(oPresent1), nullptr);
        if (g_cmdqueue_vtable && oExecuteCommandLists) patch_vtable_entry(g_cmdqueue_vtable, 10, reinterpret_cast<void*>(oExecuteCommandLists), nullptr);
    }
}

void init_worker() {
    log_dx12("NovaMenu DLL_PROCESS_ATTACH worker starting");
    g_registry = new nova::features::FeatureRegistry();
    nova::features::registerAllFeatures(*g_registry);
    g_backend = new nova::gta::GtaEnhancedFeatureBackend();
    g_backend->setRegistry(g_registry);
    g_backend->registerNatives();
    log_dx12(install_dx12_hooks() ? "DX12 hooks installed successfully" : "DX12 hooks failed");
}

void cleanup() {
    remove_dx12_hooks();

    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    // Wait for GPU work to finish.
    if (g_frame_fence && g_cmd_queue && g_fence_value > 0 && g_fence_event) {
        const UINT64 cleanup_fence_value = ++g_fence_value;

        if (SUCCEEDED(g_cmd_queue->Signal(g_frame_fence, cleanup_fence_value))) {
            if (SUCCEEDED(g_frame_fence->SetEventOnCompletion(
                    cleanup_fence_value, g_fence_event))) {
                WaitForSingleObject(g_fence_event, INFINITE);
            }
        }
    }

    if (g_input) {
        g_input->detach();
        delete g_input;
        g_input = nullptr;
    }

    if (g_renderer) {
    g_renderer->shutdown();
    delete g_renderer;
    g_renderer = nullptr;
}

    if (g_cmd_list) {
        g_cmd_list->Release();
        g_cmd_list = nullptr;
    }

    if (g_cmd_alloc) {
        g_cmd_alloc->Release();
        g_cmd_alloc = nullptr;
    }

    if (g_srv_heap) {
        g_srv_heap->Release();
        g_srv_heap = nullptr;
    }

    if (g_frame_fence) {
        g_frame_fence->Release();
        g_frame_fence = nullptr;
    }

    if (g_fence_event) {
        CloseHandle(g_fence_event);
        g_fence_event = nullptr;
    }

    if (g_d3d_device) {
        g_d3d_device->Release();
        g_d3d_device = nullptr;
    }

    delete g_menu_renderer;
    g_menu_renderer = nullptr;

    delete g_menu_manager;
    g_menu_manager = nullptr;

    delete g_root_menu;
    g_root_menu = nullptr;

    delete g_script_hook;
    g_script_hook = nullptr;

    delete g_backend;
    g_backend = nullptr;

    delete g_registry;
    g_registry = nullptr;
}

DWORD WINAPI worker_thread(LPVOID) {
    init_worker();
    while (g_running.load()) {

        if (GetAsyncKeyState(VK_END) & 0x8000) { g_running.store(false); break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    cleanup();
    FreeLibraryAndExitThread(g_hInstance, 0);
}

} // namespace

extern "C" BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hInstance = hModule;
        DisableThreadLibraryCalls(hModule);
        HANDLE hWorker = CreateThread(nullptr, 0, worker_thread, nullptr, 0, nullptr);
        if (hWorker) CloseHandle(hWorker);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_running.store(false);
    }
    return TRUE;
}
