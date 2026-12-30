#ifndef _WIN32
#error "dllmain.cpp requires Windows (_WIN32)"
#endif

#define WIN32_LEAN_AND_MEAN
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
    std::error_code ec;
    fs::create_directories("C:\\NovaMenu", ec);
    std::ofstream("C:\\NovaMenu\\novamenu_dx12.log", std::ios::app) << msg << "\n";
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
                auto* tog = sub->add<nova::Toggle>(feat->name(), feat->isEnabled());
                tog->setAction([feat, tog]() {
                    bool next = !feat->isEnabled();
                    feat->setEnabled(next);
                    if (next) feat->onInit(); else feat->onShutdown();
                    tog->setValue(feat->isEnabled());
                });
                for (auto& opt : feat->options()) {
                    if (opt.kind() == nova::features::OptionKind::IntRange) {
                        auto* r = sub->add<nova::IntRange>(opt.label(), opt.intMin(), opt.intMax(), opt.getInt());
                        r->setAction([feat, &opt, r]() { opt.setInt(r->value()); feat->execute(0.016f); });
                    } else if (opt.kind() == nova::features::OptionKind::FloatRange) {
                        auto* r = sub->add<nova::FloatRange>(opt.label(), opt.floatMin(), opt.floatMax(), opt.getFloat());
                        r->setAction([feat, &opt, r]() { opt.setFloat(static_cast<float>(r->value())); feat->execute(0.016f); });
                    } else if (opt.kind() == nova::features::OptionKind::Choice) {
                        auto* c = sub->add<nova::Choice>(opt.label(), opt.options());
                        c->setAction([feat, &opt, c]() {
                            if (c->index() < opt.options().size()) { opt.setChoiceIndex(c->index()); feat->execute(0.016f); }
                        });
                    }
                }
            }
        }
        g_root_menu->addRaw(sub);
    }
}

void STDMETHODCALLTYPE hkExecuteCommandLists(ID3D12CommandQueue* queue, UINT num_lists, ID3D12CommandList* const* lists) {
    if (!g_cmd_queue && queue && queue->GetDesc().Type == D3D12_COMMAND_LIST_TYPE_DIRECT) {
        g_cmd_queue = queue;
        log_dx12("Captured D3D12 DIRECT command queue");
    }
    oExecuteCommandLists(queue, num_lists, lists);
}

void render_overlay_frame(IDXGISwapChain3* swap_chain) {
    if (!g_running.load() || !swap_chain || !g_cmd_queue) return;
    if (!g_renderer) {
        DXGI_SWAP_CHAIN_DESC sc_desc = {};
        if (SUCCEEDED(swap_chain->GetDesc(&sc_desc)) && SUCCEEDED(swap_chain->GetDevice(IID_PPV_ARGS(&g_d3d_device)))) {
            g_game_hwnd = sc_desc.OutputWindow;
            D3D12_DESCRIPTOR_HEAP_DESC srv_desc = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 64, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 };
            if (SUCCEEDED(g_d3d_device->CreateDescriptorHeap(&srv_desc, IID_PPV_ARGS(&g_srv_heap))) &&
                SUCCEEDED(g_d3d_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_cmd_alloc))) &&
                SUCCEEDED(g_d3d_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_cmd_alloc, nullptr, IID_PPV_ARGS(&g_cmd_list)))) {
                g_cmd_list->Close();
                g_renderer = new nova::gui::Dx12Renderer();
                g_renderer->init(reinterpret_cast<void*>(g_game_hwnd));
                g_renderer->initFromSwapChain(swap_chain, g_d3d_device, g_cmd_queue,
                    static_cast<int>(sc_desc.BufferCount), sc_desc.BufferDesc.Format, DXGI_FORMAT_D32_FLOAT, g_srv_heap);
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
                g_script_hook->setTickCallback([](std::uint64_t) { if (g_backend) g_backend->drainScriptQueue(); });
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

        g_renderer->new_frame();
        ImVec2 disp = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, disp.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(disp.x * 0.78f, disp.y * 0.82f), ImGuiCond_Always);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground;
        if (ImGui::Begin("NovaMenu", nullptr, flags)) g_menu_renderer->draw();
        ImGui::End();

        if (SUCCEEDED(g_cmd_alloc->Reset()) && SUCCEEDED(g_cmd_list->Reset(g_cmd_alloc, nullptr))) {
            ID3D12DescriptorHeap* heaps[] = { g_srv_heap };
            g_cmd_list->SetDescriptorHeaps(1, heaps);
            g_renderer->renderFrame(g_cmd_list);
            g_cmd_list->Close();
            ID3D12CommandList* lists[] = { g_cmd_list };
            g_cmd_queue->ExecuteCommandLists(1, lists);
        }
        g_renderer->end_frame();
    }
}

HRESULT STDMETHODCALLTYPE hkPresent(IDXGISwapChain3* swap_chain, UINT sync_interval, UINT flags) {
    render_overlay_frame(swap_chain);
    return oPresent(swap_chain, sync_interval, flags);
}

HRESULT STDMETHODCALLTYPE hkPresent1(IDXGISwapChain3* swap_chain, UINT sync_interval, UINT flags, const DXGI_PRESENT_PARAMETERS* params) {
    render_overlay_frame(swap_chain);
    return oPresent1(swap_chain, sync_interval, flags, params);
}

bool install_dx12_hooks() {
    WNDCLASSEXA wc = { sizeof(wc), 0, DefWindowProcA, 0, 0, g_hInstance, nullptr, nullptr, nullptr, nullptr, "NovaDummyDX12", nullptr };
    RegisterClassExA(&wc);
    HWND dummy = CreateWindowExA(0, "NovaDummyDX12", "Dummy", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, g_hInstance, nullptr);
    if (!dummy) { UnregisterClassA("NovaDummyDX12", g_hInstance); return false; }
    IDXGIFactory4* factory = nullptr; ID3D12Device* dev = nullptr; ID3D12CommandQueue* queue = nullptr;
    IDXGISwapChain1* sc1 = nullptr; IDXGISwapChain3* sc3 = nullptr; bool ok = false;
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) && SUCCEEDED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev)))) {
        D3D12_COMMAND_QUEUE_DESC qdesc = { D3D12_COMMAND_LIST_TYPE_DIRECT, 0, D3D12_COMMAND_QUEUE_FLAG_NONE, 0 };
        if (SUCCEEDED(dev->CreateCommandQueue(&qdesc, IID_PPV_ARGS(&queue)))) {
            DXGI_SWAP_CHAIN_DESC1 sc_desc = { 100, 100, DXGI_FORMAT_R8G8B8A8_UNORM, FALSE, {1, 0}, DXGI_USAGE_RENDER_TARGET_OUTPUT, 2, DXGI_SCALING_STRETCH, DXGI_SWAP_EFFECT_FLIP_DISCARD, DXGI_ALPHA_MODE_UNSPECIFIED, 0 };
            if (SUCCEEDED(factory->CreateSwapChainForHwnd(queue, dummy, &sc_desc, nullptr, nullptr, &sc1)) && SUCCEEDED(sc1->QueryInterface(IID_PPV_ARGS(&sc3)))) {
                g_swapchain_vtable = *reinterpret_cast<void***>(sc3);
                g_cmdqueue_vtable = *reinterpret_cast<void***>(queue);
                ok = patch_vtable_entry(g_cmdqueue_vtable, 10, reinterpret_cast<void*>(&hkExecuteCommandLists), reinterpret_cast<void**>(&oExecuteCommandLists)) &&
                     patch_vtable_entry(g_swapchain_vtable, 8, reinterpret_cast<void*>(&hkPresent), reinterpret_cast<void**>(&oPresent));
                patch_vtable_entry(g_swapchain_vtable, 22, reinterpret_cast<void*>(&hkPresent1), reinterpret_cast<void**>(&oPresent1));
                g_hooks_installed.store(ok);
            }
        }
    }
    if (sc3) sc3->Release(); if (sc1) sc1->Release(); if (queue) queue->Release(); if (dev) dev->Release(); if (factory) factory->Release();
    DestroyWindow(dummy); UnregisterClassA("NovaDummyDX12", g_hInstance);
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
    if (g_input) { g_input->detach(); delete g_input; g_input = nullptr; }
    if (g_renderer) { g_renderer->shutdown(); delete g_renderer; g_renderer = nullptr; }
    if (g_cmd_list) { g_cmd_list->Release(); g_cmd_list = nullptr; }
    if (g_cmd_alloc) { g_cmd_alloc->Release(); g_cmd_alloc = nullptr; }
    if (g_srv_heap) { g_srv_heap->Release(); g_srv_heap = nullptr; }
    if (g_d3d_device) { g_d3d_device->Release(); g_d3d_device = nullptr; }
    delete g_menu_renderer; g_menu_renderer = nullptr; delete g_menu_manager; g_menu_manager = nullptr;
    delete g_root_menu; g_root_menu = nullptr; delete g_script_hook; g_script_hook = nullptr;
    delete g_backend; g_backend = nullptr; delete g_registry; g_registry = nullptr;
}

DWORD WINAPI worker_thread(LPVOID) {
    init_worker();
    while (g_running.load()) {
        if (GetAsyncKeyState(VK_END) & 0x8000) { g_running.store(false); break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    cleanup();
    FreeLibraryAndExitThread(g_hInstance, 0);
    return 0;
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
