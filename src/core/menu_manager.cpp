#include "nova/core/menu_manager.hpp"
#include "nova/core/logger.hpp"

namespace nova {

const Item* MenuManager::current() const {
    const Submenu* sub = currentSubmenu();
    if (!sub || sub->size() == 0) return nullptr;
    auto it = selection_.find(sub);
    size_t i = (it != selection_.end() ? it->second : 0) % sub->size();
    return sub->at(i);
}

bool MenuManager::navigate(Direction dir) {
    if (!currentSubmenu()) return false;
    const Submenu* sub = currentSubmenu();
    const Item* cur = current();
    const bool hasSelection = cur != nullptr;

    switch (dir) {
        case Direction::Up:
        case Direction::Down:
            if (!hasSelection) { selection_[sub] = 0; notify(); return true; }
            selection_[sub] = hasSelection
                ? (dir == Direction::Down
                       ? (selectedIndex() + 1) % sub->size()
                       : (selectedIndex() + sub->size() - 1) % sub->size())
                : 0;
            notify();
            return true;

        case Direction::Right:
            if (!hasSelection || cur->type() != MenuItemType::Submenu) return false;
            stack_.push_back(static_cast<const Submenu*>(cur));
            if (!selection_.count(static_cast<const Submenu*>(cur)))
                selection_[static_cast<const Submenu*>(cur)] = 0;
            notify();
            return true;

        case Direction::Left:
            if (stack_.size() <= 1) return false;
            stack_.pop_back();
            notify();
            return true;
    }
    return false;
}

bool MenuManager::select() {
    const Item* cur = current();
    if (!cur) return false;
    switch (cur->type()) {
        case MenuItemType::Action:
        case MenuItemType::Toggle:
            const_cast<Item*>(cur)->activate();
            break;
        case MenuItemType::Submenu:
            return navigate(Direction::Right);
        default:
            return false;
    }
    notify();
    return true;
}

bool MenuManager::adjust(int direction) {
    const Item* cur = current();
    if (!cur) return false;
    if (cur->type() == MenuItemType::Choice) {
        const_cast<Choice*>(static_cast<const Choice*>(cur))->cycle(direction);
        notify();
        return true;
    }
    if (cur->type() == MenuItemType::IntRange) {
        const_cast<IntRange*>(static_cast<const IntRange*>(cur))->step(direction * 1);
        notify();
        return true;
    }
    if (cur->type() == MenuItemType::FloatRange) {
        const_cast<FloatRange*>(static_cast<const FloatRange*>(cur))->step(direction * 0.1f);
        notify();
        return true;
    }
    return false;
}

} // namespace nova
