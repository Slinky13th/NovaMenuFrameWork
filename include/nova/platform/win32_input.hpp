// include/nova/platform/win32_input.hpp
//
// NovaMenuFramework — Win32 input platform layer.
//
// Win32Input: hooks a game window's WndProc via SetWindowLongPtrW,
// forwards messages to ImGui_ImplWin32_WndProcHandler and InputManager,
// blocks game input while the menu is open, and restores the original
// WndProc on detach().
//
// Guarded by #ifdef _WIN32.

#pragma once

#ifdef _WIN32

#define _WIN32_WINNT 0x0601 // Windows 7+

#include <windows.h>

#include <functional>
#include <string>
#include <unordered_map>

namespace nova {

class InputManager;

// Win32-specific input platform integration. Attaches a WndProc hook to
// an existing game window handle, routing messages through ImGui and the
// InputManager while optionally blocking raw game input when the menu
// is visible.
class Win32Input {
public:
    Win32Input();
    ~Win32Input();

    Win32Input(const Win32Input&) = delete;
    Win32Input& operator=(const Win32Input&) = delete;
    Win32Input(Win32Input&&) = delete;
    Win32Input& operator=(Win32Input&&) = delete;

    // Attach to the window identified by `hwnd`. Installs a custom WndProc
    // that forwards messages to ImGui_ImplWin32_WndProcHandler and the
    // InputManager. Returns true on success, false if the hook was already
    // installed or SetWindowLongPtrW failed.
    bool attach(HWND hwnd);

    // Detach: restore the original WndProc, release the HWND handle. Safe
    // to call multiple times or when not attached.
    void detach();

    // -- Menu visibility state ----------------------------------------

    // Set whether the menu is currently open (visible). When true, raw
    // game input (WASD, mouse movement for camera, etc.) should be blocked;
    // backends translate Win32 messages into ImGui + InputManager events
    // instead.
    void setMenuVisible(bool visible);
    bool isMenuVisible() const { return menu_visible_; }

    // -- InputManager integration -------------------------------------

    // Provide the InputManager instance for key forwarding. Must be called
    // before attach() or during initialization; can be changed at runtime.
    void setInputManager(InputManager* manager);
    InputManager* getInputManager() const { return input_manager_; }

    // -- Mouse capture ------------------------------------------------

    // Enable/disable mouse capture to the menu (prevents cursor from
    // leaving the menu area while open).
    void setMouseCapture(bool enabled);
    bool isMouseCaptured() const { return mouse_captured_; }

private:
    // Static WndProc replacement installed via SetWindowLongPtrW.
    // Retrieves the Win32Input instance from GWLP_USERDATA and forwards
    // to the non-member handler.
    static LRESULT CALLBACK WndProcThunk(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

    // Non-static handler called by the thunk.
    LRESULT handleWindowMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

    HWND hwnd_{nullptr};
    WNDPROC original_wndproc_{nullptr};
    InputManager* input_manager_{nullptr};
    bool menu_visible_{false};
    bool mouse_captured_{false};
    bool attached_{false};

    // Track last known state for delta-based mouse forwarding.
    POINT last_mouse_pos_;
    bool mouse_initialized_{false};
};

} // namespace nova

#endif // _WIN32
