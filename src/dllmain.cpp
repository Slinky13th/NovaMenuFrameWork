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
#include "imgui.h"
#include "nova/gui/dx12_renderer.hpp"
#include "nova/platform/win32_input.hpp"

namespace {
std::atomic<bool> g_running{true};
nova::gui::Dx12Renderer* g_renderer = nullptr;
nova::Win32Input* g_input = nullptr;
HMODULE g_hInstance = nullptr;
HWND g_hWnd = nullptr;

void init_worker() {
    namespace fs = std::filesystem;
    const char* appdata = std::getenv("APPDATA");
    const fs::path nova_dir = fs::path(appdata ? appdata : ".") / "NovaMenu";
    std::error_code ec;
    if (!fs::exists(nova_dir, ec)) fs::create_directories(nova_dir, ec);
    const fs::path marker = nova_dir / "initialized";
    if (!fs::exists(marker, ec)) {
        std::ofstream ofs(marker);
        ofs << "NovaMenu initialized\n";
    }
    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA; wc.hInstance = g_hInstance; wc.lpszClassName = "NovaMenuHidden";
    RegisterClassA(&wc);
    g_hWnd = CreateWindowExA(0, "NovaMenuHidden", "NovaMenu", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, nullptr, nullptr, g_hInstance, nullptr);
    if (g_hWnd) { g_renderer = new nova::gui::Dx12Renderer(); g_renderer->init(reinterpret_cast<void*>(g_hWnd)); }
    g_input = new nova::Win32Input();
    if (g_hWnd) { g_input->attach(g_hWnd); }
}

void main_loop() {
    while (g_running.load()) {
        if (GetAsyncKeyState(VK_END) & 0x8000) { g_running.store(false); break; }
        if (g_renderer && g_renderer->is_ready()) {
            g_renderer->new_frame();
            ImGui::Begin("NovaMenu Overlay");
            ImGui::Text("NovaMenu v0.1.0 (GTA5_Enhanced)");
            ImGui::End();
            g_renderer->end_frame();
            g_renderer->render();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
}

void cleanup() {
    if (g_input) { g_input->detach(); delete g_input; g_input = nullptr; }
    if (g_renderer) { g_renderer->shutdown(); delete g_renderer; g_renderer = nullptr; }
    if (g_hWnd) { DestroyWindow(g_hWnd); g_hWnd = nullptr; }
    UnregisterClassA("NovaMenuHidden", g_hInstance);
}
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hInstance = hModule;
        DisableThreadLibraryCalls(hModule);
        HANDLE hWorker = CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
            init_worker(); main_loop(); cleanup(); return 0;
        }, nullptr, 0, nullptr);
        if (hWorker) CloseHandle(hWorker);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_running.store(false);
        cleanup();
    }
    return TRUE;
}
