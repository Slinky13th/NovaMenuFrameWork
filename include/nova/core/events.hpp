#pragma once
#include <functional>

namespace nova {

// Event slots fired by the host backend (game or simulation).
// Backends call fire_* each frame; subscribers are framework components.
class EventBus {
public:
    using Callback = std::function<void()>;

    void onUpdate(Callback cb)   { update_ = std::move(cb); }
    void onDraw(Callback cb)     { draw_ = std::move(cb); }
    void onKeyDown(Callback cb)  { keydown_ = std::move(cb); }
    void onKeyRepeat(Callback cb){ keyrepeat_ = std::move(cb); }

    void fireUpdate()   { if (update_)   update_(); }
    void fireDraw()     { if (draw_)     draw_(); }
    void fireKeyDown()  { if (keydown_)  keydown_(); }
    void fireKeyRepeat(){ if (keyrepeat_) keyrepeat_(); }

private:
    Callback update_, draw_, keydown_, keyrepeat_;
};

} // namespace nova
