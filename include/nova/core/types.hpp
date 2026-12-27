#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace nova {

using Action = std::function<void()>;

enum class MenuItemType { Action, Toggle, IntRange, FloatRange, Choice, Submenu };

struct Color {
    uint8_t r{255}, g{255}, b{255}, a{255};
};

struct Theme {
    std::string name{"Nova Dark"};
    Color background{18, 18, 22, 235};
    Color panel{28, 28, 34, 245};
    Color accent{180, 60, 255, 255};     // Cherax-like purple accent
    Color text{240, 240, 245, 255};
    Color textDim{160, 160, 170, 255};
    Color selected{180, 60, 255, 90};
    Color header{35, 20, 50, 255};
    Color success{90, 220, 120, 255};
    Color danger{235, 90, 90, 255};
};

struct InputState {
    bool up{false}, down{false}, left{false}, right{false};
    bool accept{false}, back{false}, toggleMenu{false};
};

// A physical key, independent of any particular host library (SDL/GLFW/etc).
// The framework's keyboard abstraction: backends translate raw host keys
// into this, and InputManager binds NavActions to it.
enum class KeyCode {
    Unknown = 0,
    // Letters
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    // Digits (top row)
    D0, D1, D2, D3, D4, D5, D6, D7, D8, D9,
    // Function keys
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    // Arrows
    Up, Down, Left, Right,
    // Punctuation / symbols
    Comma, Minus, Period, Slash, Semicolon, Apostrophe, Backquote,
    BracketLeft, Backslash, BracketRight,
    // Special keys
    Enter, Escape, Space, Tab, Backspace, Delete,
    Home, End, PageUp, PageDown,
    // Modifiers
    ShiftLeft, ShiftRight, ControlLeft, ControlRight, AltLeft, AltRight
};

// Where an input event originated. Keyboard and controller input both flow
// through InputManager, so the same action can be driven from either source.
enum class InputSource { Keyboard, Gamepad, Mouse, Unknown };

// A semantic navigation action a menu responds to. Menus bind to these
// rather than to raw keys, so they never depend on the hardware.
enum class NavAction {
    MoveUp, MoveDown, MoveLeft, MoveRight,
    Accept, Back, ToggleMenu
};

// A key press/release identified by both the key and where it came from.
// Carried by the EventBus's key slots so subscribers know the source.
struct KeyEvent {
    KeyCode key{KeyCode::Unknown};
    InputSource source{InputSource::Unknown};
};

struct Rect { float x{0}, y{0}, w{0}, h{0}; };

} // namespace nova
