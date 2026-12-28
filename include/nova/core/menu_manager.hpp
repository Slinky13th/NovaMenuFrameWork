#pragma once
#include "nova/core/menu.hpp"
#include <functional>
#include <unordered_map>

namespace nova {

// Navigation state machine over a Submenu tree: up/down/left/right/accept.
class MenuManager {
public:
    enum class Direction { Up, Down, Left, Right };

    using ChangeCallback = std::function<void()>;

    void setRoot(Submenu* root) { root_ = root; stack_.clear(); stack_.push_back(root); }

    void setChangeCallback(ChangeCallback cb) { onChange_ = std::move(cb); }

    // Enter submenu (right) or exit to parent (left).
    bool navigate(Direction dir);
    // Activate the currently selected item.
    bool select();
    // Adjust Choice (cycle) or Range (step) items at the selection.
    bool adjust(int direction);

    const Item* current() const;
    const Submenu* currentSubmenu() const {
        return stack_.empty() ? nullptr : stack_.back();
    }
    size_t selectedIndex() const {
        return selection_.count(stack_.empty() ? nullptr : stack_.back())
                   ? selection_.at(stack_.back()) : 0;
    }
    // Depth from root, for indentation.
    size_t depth() const { return stack_.empty() ? 0 : stack_.size() - 1; }
    // Access the root submenu (used by global search).
    Submenu* getRoot() { return root_; }
    const Submenu* getRoot() const { return root_; }
    void reset() {
        stack_.clear();
        selection_.clear();
        if (root_) stack_.push_back(root_);
    }

private:
    void notify() { if (onChange_) onChange_(); }

    Submenu* root_{nullptr};
    std::vector<const Submenu*> stack_;
    std::unordered_map<const Submenu*, size_t> selection_;
    ChangeCallback onChange_;
};

} // namespace nova
