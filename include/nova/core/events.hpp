#pragma once
#include <functional>
#include <mutex>
#include <shared_mutex>

#include "nova/core/types.hpp"

namespace nova {

class EventBus {
public:
    using Callback = std::function<void()>;
    using KeyCallback = std::function<void(KeyEvent)>;

    void onUpdate(Callback cb) {
        std::unique_lock<std::mutex> lock(mtx_);
        update_ = std::move(cb);
    }
    void onDraw(Callback cb) {
        std::unique_lock<std::mutex> lock(mtx_);
        draw_ = std::move(cb);
    }
    void onKeyDown(KeyCallback cb) {
        std::unique_lock<std::mutex> lock(mtx_);
        keydown_ = std::move(cb);
    }
    void onKeyRepeat(KeyCallback cb) {
        std::unique_lock<std::mutex> lock(mtx_);
        keyrepeat_ = std::move(cb);
    }
    void onKeyUp(KeyCallback cb) {
        std::unique_lock<std::mutex> lock(mtx_);
        keyup_ = std::move(cb);
    }

    void fireUpdate() {
        Callback cb;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cb = update_;
        }
        if (cb) cb();
    }
    void fireDraw() {
        Callback cb;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cb = draw_;
        }
        if (cb) cb();
    }
    void fireKeyDown(KeyEvent ev) {
        KeyCallback cb;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cb = keydown_;
        }
        if (cb) cb(ev);
    }
    void fireKeyRepeat(KeyEvent ev) {
        KeyCallback cb;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cb = keyrepeat_;
        }
        if (cb) cb(ev);
    }
    void fireKeyUp(KeyEvent ev) {
        KeyCallback cb;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cb = keyup_;
        }
        if (cb) cb(ev);
    }

private:
    mutable std::mutex mtx_;
    Callback update_;
    Callback draw_;
    KeyCallback keydown_;
    KeyCallback keyrepeat_;
    KeyCallback keyup_;
};

} // namespace nova
