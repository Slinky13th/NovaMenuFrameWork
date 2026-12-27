#pragma once
#include <functional>

#include "nova/core/types.hpp"

namespace nova {

class EventBus {
public:
    using Callback = std::function<void()>;
    using KeyCallback = std::function<void(KeyEvent)>;

    void onUpdate(Callback cb) { update_ = std::move(cb); }
    void onDraw(Callback cb) { draw_ = std::move(cb); }
    void onKeyDown(KeyCallback cb) { keydown_ = std::move(cb); }
    void onKeyRepeat(KeyCallback cb) { keyrepeat_ = std::move(cb); }
    void onKeyUp(KeyCallback cb) { keyup_ = std::move(cb); }

    void fireUpdate() { if (update_) update_(); }
    void fireDraw() { if (draw_) draw_(); }
    void fireKeyDown(KeyEvent ev) { if (keydown_) keydown_(ev); }
    void fireKeyRepeat(KeyEvent ev) { if (keyrepeat_) keyrepeat_(ev); }
    void fireKeyUp(KeyEvent ev) { if (keyup_) keyup_(ev); }

private:
    Callback update_;
    Callback draw_;
    KeyCallback keydown_;
    KeyCallback keyrepeat_;
    KeyCallback keyup_;
};

} // namespace nova
