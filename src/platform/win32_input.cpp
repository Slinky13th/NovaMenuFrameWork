// src/platform/win32_input.cpp
//
// NovaMenuFramework — Win32 input platform layer implementation.

#ifdef _WIN32

#define _WIN32_WINNT 0x0603

#include <windows.h>
#include <windowsx.h>
#include <winuser.h>

#include "nova/platform/win32_input.hpp"

#include <unordered_map>

// ImGui backend headers (Win32).
#include "imgui_impl_win32.h"
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Nova framework headers.
#include "nova/input/input_manager.hpp"
#include "nova/core/types.hpp"

namespace nova {

namespace {

// Helper: translate a Win32 virtual-key code to our KeyCode enum.
KeyCode vkToKeyCode(UINT vk) {
    switch (vk) {
        case 'A': return KeyCode::A;
        case 'B': return KeyCode::B;
        case 'C': return KeyCode::C;
        case 'D': return KeyCode::D;
        case 'E': return KeyCode::E;
        case 'F': return KeyCode::F;
        case 'G': return KeyCode::G;
        case 'H': return KeyCode::H;
        case 'I': return KeyCode::I;
        case 'J': return KeyCode::J;
        case 'K': return KeyCode::K;
        case 'L': return KeyCode::L;
        case 'M': return KeyCode::M;
        case 'N': return KeyCode::N;
        case 'O': return KeyCode::O;
        case 'P': return KeyCode::P;
        case 'Q': return KeyCode::Q;
        case 'R': return KeyCode::R;
        case 'S': return KeyCode::S;
        case 'T': return KeyCode::T;
        case 'U': return KeyCode::U;
        case 'V': return KeyCode::V;
        case 'W': return KeyCode::W;
        case 'X': return KeyCode::X;
        case 'Y': return KeyCode::Y;
        case 'Z': return KeyCode::Z;
        case '0': return KeyCode::D0;
        case '1': return KeyCode::D1;
        case '2': return KeyCode::D2;
        case '3': return KeyCode::D3;
        case '4': return KeyCode::D4;
        case '5': return KeyCode::D5;
        case '6': return KeyCode::D6;
        case '7': return KeyCode::D7;
        case '8': return KeyCode::D8;
        case '9': return KeyCode::D9;
        case VK_F1:  return KeyCode::F1;
        case VK_F2:  return KeyCode::F2;
        case VK_F3:  return KeyCode::F3;
        case VK_F4:  return KeyCode::F4;
        case VK_F5:  return KeyCode::F5;
        case VK_F6:  return KeyCode::F6;
        case VK_F7:  return KeyCode::F7;
        case VK_F8:  return KeyCode::F8;
        case VK_F9:  return KeyCode::F9;
        case VK_F10: return KeyCode::F10;
        case VK_F11: return KeyCode::F11;
        case VK_F12: return KeyCode::F12;
        case VK_UP:    return KeyCode::Up;
        case VK_DOWN:  return KeyCode::Down;
        case VK_LEFT:  return KeyCode::Left;
        case VK_RIGHT: return KeyCode::Right;
        case VK_OEM_COMMA:   return KeyCode::Comma;
        case VK_OEM_MINUS:   return KeyCode::Minus;
        case VK_OEM_PERIOD:  return KeyCode::Period;
        case VK_OEM_2:       return KeyCode::Slash;
        case VK_OEM_1:       return KeyCode::Semicolon;
        case VK_OEM_7:       return KeyCode::Apostrophe;
        case VK_OEM_3:       return KeyCode::Backquote;
        case VK_OEM_4:       return KeyCode::BracketLeft;
        case VK_OEM_102:     return KeyCode::Backslash;
        case VK_OEM_6:       return KeyCode::BracketRight;
        case VK_RETURN:      return KeyCode::Enter;
        case VK_ESCAPE:      return KeyCode::Escape;
        case VK_SPACE:       return KeyCode::Space;
        case VK_TAB:         return KeyCode::Tab;
        case VK_BACK:        return KeyCode::Backspace;
        case VK_DELETE:      return KeyCode::Delete;
        case VK_HOME:        return KeyCode::Home;
        case VK_END:         return KeyCode::End;
        case VK_PRIOR:       return KeyCode::PageUp;
        case VK_NEXT:        return KeyCode::PageDown;
        case VK_LSHIFT:
        case VK_RSHIFT:      return KeyCode::ShiftLeft; // normalized to left shift
        case VK_LCONTROL:    return KeyCode::ControlLeft;
        case VK_RCONTROL:    return KeyCode::ControlRight;
        case VK_LMENU:       return KeyCode::AltLeft;
        case VK_RMENU:       return KeyCode::AltRight;
        default:             return KeyCode::Unknown;
    }
}

// Helper: translate a Win32 virtual-key code directly to NavAction.
NavAction vkToNavAction(UINT vk) {
    switch (vk) {
        case VK_UP:    return NavAction::MoveUp;
        case VK_DOWN:  return NavAction::MoveDown;
        case VK_LEFT:  return NavAction::MoveLeft;
        case VK_RIGHT: return NavAction::MoveRight;
        case VK_RETURN:
        case VK_RBUTTON: return NavAction::Accept;
        case VK_ESCAPE:
        case VK_BACK:    return NavAction::Back;
        default:         return NavAction::ToggleMenu; // F5 mapped by ImGui
    }
}

// Helper: retrieve the Win32Input instance from the window's user data.
Win32Input* getInstance(HWND hwnd) {
    return reinterpret_cast<Win32Input*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
}

// Helper: set the Win32Input instance in the window's user data.
void setInstance(HWND hwnd, Win32Input* instance) {
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(instance));
}

} // namespace

Win32Input::Win32Input() : last_mouse_pos_{} {}

Win32Input::~Win32Input() {
    if (attached_) {
        detach();
    }
}

bool Win32Input::attach(HWND hwnd) {
    if (!hwnd) return false;
    if (attached_) return false;

    hwnd_ = hwnd;

    // Store this instance in the window's user data so the static WndProc
    // thunk can retrieve it.
    setInstance(hwnd_, this);

    // Install ImGui Win32 backend (creates internal state).
    ImGui_ImplWin32_Init(hwnd_);

    // Replace the window procedure with our thunk.
    original_wndproc_ =
        reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
            hwnd_, GWLP_WNDPROC,
            reinterpret_cast<LONG_PTR>(WndProcThunk)));

    if (!original_wndproc_) {
        // Restore user data and undo ImGui init on failure.
        setInstance(hwnd_, nullptr);
        ImGui_ImplWin32_Shutdown();
        return false;
    }

    attached_ = true;
    menu_visible_ = false;
    mouse_captured_ = false;
    mouse_initialized_ = false;

    return true;
}

void Win32Input::detach() {
    if (!attached_) return;

    // Restore the original WndProc.
    if (hwnd_ && original_wndproc_) {
        SetWindowLongPtrW(hwnd_, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(original_wndproc_));
    }

    // Clear the user data pointer.
    if (hwnd_) {
        setInstance(hwnd_, nullptr);
    }

    // Shutdown ImGui Win32 backend.
    ImGui_ImplWin32_Shutdown();

    hwnd_ = nullptr;
    original_wndproc_ = nullptr;
    attached_ = false;
}

void Win32Input::setMenuVisible(bool visible) {
    menu_visible_ = visible;

    if (visible && !mouse_captured_) {
        // Capture mouse to the menu area.
        SetCapture(hwnd_);
        mouse_captured_ = true;
    } else if (!visible && mouse_captured_) {
        ReleaseCapture();
        mouse_captured_ = false;
    }
}

void Win32Input::setInputManager(InputManager* manager) {
    input_manager_ = manager;
}

LRESULT CALLBACK Win32Input::WndProcThunk(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    Win32Input* instance = getInstance(hwnd);
    if (!instance) {
        // Fallback: call the default window procedure.
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
    return instance->handleWindowMessage(hwnd, msg, wparam, lparam);
}

LRESULT Win32Input::handleWindowMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    // -- ImGui processing ------------------------------------------------
    // Let ImGui handle input messages when the menu is visible.
    if (menu_visible_) {
        // Forward to ImGui's Win32 handler first; it processes mouse/keyboard
        // state internally and returns true for consumed messages.
        if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam)) {
            return true;
        }
    }

    // -- Raw game input blocking -----------------------------------------
    // When the menu is open, block certain raw game input keys that would
    // otherwise affect the game (e.g., WASD movement).
    if (menu_visible_) {
        switch (msg) {
            case WM_KEYDOWN:
            case WM_KEYUP:
            case WM_SYSKEYDOWN:
            case WM_SYSKEYUP: {
                // Block raw game keys when menu is open.
                // WASD, mouse-related keys, and other common game input.
                UINT vk = static_cast<UINT>(wparam);

                bool block_key = false;
                switch (vk) {
                    case 'W': case 'S': case 'A': case 'D':
                    case VK_LSHIFT: case VK_RSHIFT:
                    case VK_SPACE:
                        block_key = true;
                        break;
                    default:
                        // Allow Escape to pass through for closing the menu.
                        if (vk == VK_ESCAPE) {
                            block_key = false;
                        } else {
                            // Block all other raw keys while menu is open.
                            block_key = true;
                        }
                        break;
                }

                if (block_key) {
                    // Forward to InputManager for our own key handling.
                    if (input_manager_) {
                        KeyCode kc = vkToKeyCode(vk);
                        if (kc != KeyCode::Unknown) {
                            KeyEvent ke{kc, InputSource::Keyboard};
                            if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) {
                                input_manager_->keyDown(ke.key, ke.source);
                            } else {
                                input_manager_->keyUp(ke.key, ke.source);
                            }
                        }
                    }
                    return 0; // Block the message from reaching the game.
                }
                break;
            }

            case WM_MOUSEMOVE: {
                if (mouse_captured_) {
                    // Feed mouse movement to ImGui via the Win32 backend handler.
                    const int x = GET_X_LPARAM(lparam);
                    const int y = GET_Y_LPARAM(lparam);
                    if (!mouse_initialized_) {
                        last_mouse_pos_ = {x, y};
                        mouse_initialized_ = true;
                    } else {
                        // Update ImGui's mouse position.
                        ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam);
                    }
                }
                break;
            }

            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP:
            case WM_RBUTTONDOWN:
            case WM_RBUTTONUP:
            case WM_MBUTTONDOWN:
            case WM_MBUTTONUP:
            case WM_MOUSEWHEEL: {
                if (mouse_captured_) {
                    ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam);
                    return 0; // Block from game.
                }
                break;
            }
        }
    }

    // -- Game input forwarding while menu is closed ----------------------
    if (!menu_visible_) {
        switch (msg) {
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN: {
                UINT vk = static_cast<UINT>(wparam);
                KeyCode kc = vkToKeyCode(vk);
                if (kc != KeyCode::Unknown && input_manager_) {
                    KeyEvent ke{kc, InputSource::Keyboard};
                    input_manager_->keyDown(ke.key, ke.source);
                }
                break;
            }

            case WM_KEYUP:
            case WM_SYSKEYUP: {
                UINT vk = static_cast<UINT>(wparam);
                KeyCode kc = vkToKeyCode(vk);
                if (kc != KeyCode::Unknown && input_manager_) {
                    KeyEvent ke{kc, InputSource::Keyboard};
                    input_manager_->keyUp(ke.key, ke.source);
                }
                break;
            }

            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN:
            case WM_MOUSEWHEEL: {
                if (input_manager_) {
                    NavAction action = vkToNavAction(static_cast<UINT>(wparam));
                    input_manager_->press(action, InputSource::Mouse);
                }
                break;
            }

            case WM_LBUTTONUP:
            case WM_RBUTTONUP:
            case WM_MBUTTONUP: {
                if (input_manager_) {
                    NavAction action = vkToNavAction(static_cast<UINT>(wparam));
                    input_manager_->release(action, InputSource::Mouse);
                }
                break;
            }
        }
    }

    // -- Forward to the original WndProc ---------------------------------
    if (original_wndproc_) {
        return original_wndproc_(hwnd, msg, wparam, lparam);
    }

    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

} // namespace nova

#endif // _WIN32
