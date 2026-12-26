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

struct Rect { float x{0}, y{0}, w{0}, h{0}; };

} // namespace nova
