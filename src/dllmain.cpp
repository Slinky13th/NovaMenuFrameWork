#ifndef _WIN32
#error "dllmain.cpp requires Windows (_WIN32)"
#endif

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <thread>
#include <unordered_map>

#include "imgui.h"
#include "nova/core/menu_manager.hpp"
#include "nova/features/feature_registry.hpp"
#include "nova/features/category.hpp"
#include "nova/gui/dx12_renderer.hpp"
#include "nova/gui/menu_renderer.hpp"
#include "nova/gta/native_ring_buffer.hpp"
#include "nova/gta/script_thread_hook.hpp"
#include "nova/platform/win32_input.hpp"

namespace {

std::atomic<bool> g_running{true};
std::atomic<bool> g_hooks_installed{false};
std::atomic<bool> g_menu_open{true};

HMODULE g_hInstance = nullptr;
HWND g_game_hwnd = nullptr;

nova::gui::Dx12Renderer* g_renderer = nullptr;
nova::Win32Input* g_input = nullptr;
nova::FeatureRegistry* g_registry = nullptr;
nova::gta::GtaEnhancedFeatureBackend* g_backend = nullptr;

nova::MenuManager* g_menu_manager = nullptr;
nova::MenuRenderer* g_menu_renderer = nullptr;
nova::Submenu* g_root_menu = nullptr;
std::unordered_map<nova::Category, nova::Submenu*> g_category_submenus;

nova::gta::ScriptThreadHook* g_script_hook = nullptr;

ID3D12Device* g_d3d_device = nullptr;
ID3D12CommandQueue* g_cmd_queue = nullptr;
ID3D12DescriptorHeap* g_srv_heap = nullptr;
ID3D12CommandAllocator* g_cmd_alloc = nullptr;
ID3D12GraphicsCommandList* g_cmd_list = nullptr;

using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*, UINT, UINT);
using ExecuteCommandListsFn = void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*, UINT, ID3D12CommandList* const*);

PresentFn oPresent = nullptr;
ExecuteCommandListsFn oExecuteCommandLists = nullptr;

void** g_swapchain_vtable = nullptr;
void** g_cmdqueue_vtable = nullptr;

std::chrono::steady_clock::time_point g_last_frame = std::chrono::steady_clock::now();

bool patch_vtable_entry(void** vtable, std::size_t index, void* hook_fn, void** orig_out) {
    if (!vtable) return false;
    DWORD old_protect = 0;
    if (!VirtualProtect(&vtable[index], sizeof(void*), PAGE_EXECUTE_READWRITE, &old_protect)) {
        return false;
    }
    if (orig_out && !*orig_out) {
        *orig_out = vtable[index];
    }
    vtable[index] = hook_fn;
    VirtualProtect(&vtable[index], sizeof(void*), old_protect, &old_protect);
    return true;
}

void STDMETHODCALLTYPE hkExecuteCommandLists(ID3D12CommandQueue* queue, UINT num_lists, ID3D12CommandList* const* lists) {
    if (!g_cmd_queue && queue) {
        D3D12_COMMAND_QUEUE_DESC desc = queue->GetDesc();
        if (desc.Type == D3D12_COMMAND_LIST_TYPE_DIRECT) {
            g_cmd_queue = queue;
        }
    }
    oExecuteCommandLists(queue, num_lists, lists);
}

HRESULT STDMETHODCALLTYPE hkPresent(IDXGISwapChain3* swap_chain, UINT sync_interval, UINT flags) {
    if (g_running.load() && swap_chain && g_cmd_queue) {
        if (!g_renderer) {
            DXGI_SWAP_CHAIN_DESC sc_desc = {};
            if (SUCCEEDED(swap_chain->GetDesc(&sc_desc)) &&
                SUCCEEDED(swap_chain->GetDevice(IID_PPV_ARGS(&g_d3d_device)))) {
                g_game_hwnd = sc_desc.OutputWindow;

                D3D12_DESCRIPTOR_HEAP_DESC srv_desc = {};
                srv_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
                srv_desc.NumDescriptors = 64;
                srv_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

                if (SUCCEEDED(g_d3d_device->CreateDescriptorHeap(&srv_desc, IID_PPV_ARGS(&g_srv_heap))) &&
                    SUCCEEDED(g_d3d_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_cmd_alloc))) &&
                    SUCCEEDED(g_d3d_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_cmd_alloc, nullptr, IID_PPV_ARGS(&g_cmd_list)))) {
                    g_cmd_list->Close();

                    g_renderer = new nova::gui::Dx12Renderer();
                    g_renderer->init(reinterpret_cast<void*>(g_game_hwnd));
                    g_renderer->initFromSwapChain(
                        swap_chain, g_d3d_device, g_cmd_queue,
                        static_cast<int>(sc_desc.BufferCount),
                        sc_desc.BufferDesc.Format, DXGI_FORMAT_D32_FLOAT, g_srv_heap);

                    g_input = new nova::Win32Input();
                    g_input->attach(g_game_hwnd);
                    g_input->setMenuVisible(g_menu_open.load());

                    g_root_menu = new Submenu("NovaMenu", nullptr);
                    g_menu_manager = new MenuManager();
                    g_menu_manager->setRoot(g_root_menu);

                    for (auto cat : *g_registry->allCategories()) {
                        auto* sub = new Submenu(nova::categoryLabel(cat), g_root_menu);
                        g_category_submenus[cat] = sub;
                        g_root_menu->addItem(sub);
                    }

                    for (auto* feat : *g_registry->allFeatures()) {
                        if (!feat) continue;
                        auto cat = feat->category();
                        auto it = g_category_submenus.find(cat);
                        if (it != g_category_submenus.end()) {
                            it->second->addItem(feat);
                        }
                    }

                    g_menu_renderer = new MenuRenderer(g_renderer);

                    // Install script thread hook for native call draining.
                    g_script_hook = new nova::gta::ScriptThreadHook();
                    g_script_hook->setTickCallback([](std::uint64_t tick) {
                        if (g_backend) {
                            g_backend->drainScriptQueue();
                        }
                    });
                }
            }
        }

        if (GetAsyncKeyState(VK_INSERT) & 1) {
            bool next = !g_menu_open.load();
            g_menu_open.store(next);
            if (g_input) g_input->setMenuVisible(next);
        }

        if (g_menu_manager && g_menu_renderer && g_menu_open.load()) {
            if (GetAsyncKeyState(VK_RIGHT) & 1) {
                g_menu_manager->navigate(0, 1);
            } else if (GetAsyncKeyState(VK_LEFT) & 1) {
                g_menu_manager->navigate(0, -1);
            } else if (GetAsyncKeyState(VK_DOWN) & 1) {
                g_menu_manager->adjust(nova::Direction::Down);
            } else if (GetAsyncKeyState(VK_UP) & 1) {
                g_menu_manager->adjust(nova::Direction::Up);
            } else if (GetAsyncKeyState(VK_RETURN) & 1 || GetAsyncKeyState(VK_SPACE) & 1) {
                g_menu_manager->select();
            } else if (GetAsyncKeyState(VK_ESCAPE) & 1) {
                g_menu_open.store(false);
                if (g_input) g_input->setMenuVisible(false);
            }

            g_menu_renderer->new_frame();
            g_menu_renderer->draw(*g_root_menu, *g_menu_manager);
            g_menu_renderer->end_frame();
        }

        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - g_last_frame).count();
        g_last_frame = now;

        // Drain any queued native calls before executing frame features.
        if (g_script_hook && g_script_hook->isInstalled()) {
            g_script_hook->simulateTick();
        }

        if (g_backend) {
            g_backend->executeFrame(dt);
        }

        if (g_registry) {
            g_registry->updateAll();
        }

        if (g_renderer && g_renderer->is_ready()) {
            g_renderer->new_frame();
            g_renderer->renderFrame(g_cmd_list);
            g_renderer->end_frame();

            if (SUCCEEDED(g_cmd_alloc->Reset()) && SUCCEEDED(g_cmd_list->Reset(g_cmd_alloc, nullptr))) {
                ID3D12DescriptorHeap* heaps[] = { g_srv_heap };
                g_cmd_list->SetDescriptorHeaps(1, heaps);
                g_cmd_list->Close();
                ID3D12CommandList* lists[] = { g_cmd_list };
                g_cmd_queue->ExecuteCommandLists(1, lists);
            }
        }
    }

    return oPresent(swap_chain, sync_interval, flags);
}

bool install_dx12_hooks() {
    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = g_hInstance;
    wc.lpszClassName = "NovaDummyDX12";
    RegisterClassExA(&wc);

    HWND dummy_hwnd = CreateWindowExA(0, "NovaDummyDX12", "Dummy", WS_OVERLAPPEDWINDOW,
        0, 0, 100, 100, nullptr, nullptr, g_hInstance, nullptr);
    if (!dummy_hwnd) {
        UnregisterClassA("NovaDummyDX12", g_hInstance);
        return false;
    }

    IDXGIFactory4* factory = nullptr;
    ID3D12Device* dev = nullptr;
    ID3D12CommandQueue* queue = nullptr;
    IDXGISwapChain1* sc1 = nullptr;
    IDXGISwapChain3* sc3 = nullptr;
    bool ok = false;

    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev)))) {
        D3D12_COMMAND_QUEUE_DESC qdesc = {};
        qdesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        if (SUCCEEDED(dev->CreateCommandQueue(&qdesc, IID_PPV_ARGS(&queue)))) {
            DXGI_SWAP_CHAIN_DESC1 sc_desc = {};
            sc_desc.BufferCount = 2;
            sc_desc.Width = 100;
            sc_desc.Height = 100;
            sc_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            sc_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            sc_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
            sc_desc.SampleDesc.Count = 1;

            if (SUCCEEDED(factory->CreateSwapChainForHwnd(queue, dummy_hwnd, &sc_desc, nullptr, nullptr, &sc1)) &&
                SUCCEEDED(sc1->QueryInterface(IID_PPV_ARGS(&sc3)))) {
                g_swapchain_vtable = *reinterpret_cast<void***>(sc3);
                g_cmdqueue_vtable = *reinterpret_cast<void***>(queue);

                bool h1 = patch_vtable_entry(g_cmdqueue_vtable, 10, reinterpret_cast<void*>(&hkExecuteCommandLists), reinterpret_cast<void**>(&oExecuteCommandLists));
                bool h2 = patch_vtable_entry(g_swapchain_vtable, 8, reinterpret_cast<void*>(&hkPresent), reinterpret_cast<void**>(&oPresent));
                ok = h1 && h2;
                g_hooks_installed.store(ok);
            }
        }
    }

    if (sc3) sc3->Release();
    if (sc1) sc1->Release();
    if (queue) queue->Release();
    if (dev) dev->Release();
    if (factory) factory->Release();
    DestroyWindow(dummy_hwnd);
    UnregisterClassA("NovaDummyDX12", g_hInstance);
    return ok;
}

void remove_dx12_hooks() {
    if (g_hooks_installed.exchange(false)) {
        if (g_swapchain_vtable && oPresent) {
            patch_vtable_entry(g_swapchain_vtable, 8, reinterpret_cast<void*>(oPresent), nullptr);
        }
        if (g_cmdqueue_vtable && oExecuteCommandLists) {
            patch_vtable_entry(g_cmdqueue_vtable, 10, reinterpret_cast<void*>(oExecuteCommandLists), nullptr);
        }
    }
}

void init_worker() {
    namespace fs = std::filesystem;
    const char* appdata = std::getenv("APPDATA");
    const fs::path nova_dir = fs::path(appdata ? appdata : ".") / "NovaMenu";
    std::error_code ec;
    if (!fs::exists(nova_dir, ec)) {
        fs::create_directories(nova_dir, ec);
    }
    std::ofstream(nova_dir / "novamenu_dx12.log", std::ios::app)
        << "NovaMenu attached to GTA5_Enhanced.exe\n";

    g_registry = new nova::FeatureRegistry();
    g_backend = new nova::gta::GtaEnhancedFeatureBackend();
    g_backend->setRegistry(g_registry);
    g_backend->registerNatives();

    install_dx12_hooks();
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

    delete g_backend; g_backend = nullptr;
    delete g_registry; g_registry = nullptr;
}

DWORD WINAPI worker_thread(LPVOID) {
    init_worker();
    while (g_running.load()) {
        if (GetAsyncKeyState(VK_END) & 0x8000) {
            g_running.store(false);
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    cleanup();
    FreeLibraryAndExitThread(g_hInstance, 0);
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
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
