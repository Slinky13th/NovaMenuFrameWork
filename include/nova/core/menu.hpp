#pragma once
#include "nova/core/types.hpp"
#include <memory>
#include <string>
#include <vector>

namespace nova {

// Base menu entry. Submenu items extend this and own their children.
class Item {
public:
    explicit Item(std::string label, MenuItemType type)
        : label_(std::move(label)), type_(type) {}
    virtual ~Item() = default;

    const std::string& label() const { return label_; }
    MenuItemType type() const { return type_; }

    // Called when the user accepts the item. Default: execute action.
    virtual void activate() {
        if (action_) action_();
    }

    void setAction(Action a) { action_ = std::move(a); }
    void markDirty() { dirty_ = true; }
    bool takeDirty() { bool d = dirty_; dirty_ = false; return d; }

protected:
    std::string label_;
    MenuItemType type_;
    Action action_;
    bool dirty_{false};
};

class Toggle : public Item {
public:
    explicit Toggle(std::string label, bool value = false)
        : Item(std::move(label), MenuItemType::Toggle), value_(value) {}
    bool value() const { return value_; }
    void setValue(bool v) { value_ = v; markDirty(); }
    void toggle() { setValue(!value_); }
    void activate() override {
        toggle();
        if (action_) action_();
    }
private:
    bool value_;
};

class IntRange : public Item {
public:
    IntRange(std::string label, int min, int max, int value)
        : Item(std::move(label), MenuItemType::IntRange),
          min_(min), max_(max), value_(value) {}
    int min() const { return min_; }
    int max() const { return max_; }
    int value() const { return value_; }
    void setValue(int v) { value_ = clamp(v); markDirty(); }
    void step(int d) { setValue(value_ + d); }
    void activate() override { if (action_) action_(); }
private:
    int clamp(int v) const { return v < min_ ? min_ : (v > max_ ? max_ : v); }
    int min_, max_, value_;
};

class FloatRange : public Item {
public:
    FloatRange(std::string label, float min, float max, float value)
        : Item(std::move(label), MenuItemType::FloatRange),
          min_(min), max_(max), value_(value) {}
    float min() const { return min_; }
    float max() const { return max_; }
    float value() const { return value_; }
    void setValue(float v) {
        if (v < min_) v = min_;
        if (v > max_) v = max_;
        value_ = v; markDirty();
    }
    void step(float d) { setValue(value_ + d); }
    void activate() override { if (action_) action_(); }
private:
    float min_, max_, value_;
};

class Choice : public Item {
public:
    Choice(std::string label, std::vector<std::string> options)
        : Item(std::move(label), MenuItemType::Choice), options_(std::move(options)) {}
    const std::vector<std::string>& options() const { return options_; }
    void setOptions(std::vector<std::string> opts) { options_ = std::move(opts); index_ = 0; markDirty(); }
    size_t index() const { return index_; }
    const std::string& current() const {
        // Return a static empty string when there are no options, avoiding
        // a dangling reference to a temporary.
        if (options_.empty()) {
            static const std::string kEmpty;
            return kEmpty;
        }
        return options_[index_];
    }
    void setIndex(size_t i) {
        if (!options_.empty() && i != index_) {
            index_ = i % options_.size();
            markDirty();
            if (action_) action_();
        }
    }
    void cycle(int d) {
        if (options_.empty()) return;
        index_ = (index_ + (d >= 0 ? d : options_.size() - (-d))) % options_.size();
        markDirty();
        if (action_) action_();
    }
    void activate() override { if (action_) action_(); }
private:
    std::vector<std::string> options_;
    size_t index_{0};
};

// A node that owns children; also the root of the whole menu.
class Submenu : public Item {
public:
    explicit Submenu(std::string label)
        : Item(std::move(label), MenuItemType::Submenu) {}

    template <typename T, typename... Args>
    T* add(Args&&... args) {
        auto* item = new T(std::forward<Args>(args)...);
        items_.push_back(std::unique_ptr<Item>(item));
        return item;
    }

    void addRaw(Item* item) {
        if (item) items_.push_back(std::unique_ptr<Item>(item));
    }

    const std::vector<std::unique_ptr<Item>>& items() const { return items_; }
    size_t size() const { return items_.size(); }
    const Item* at(size_t i) const { return items_.empty() ? nullptr : items_[i].get(); }

private:
    std::vector<std::unique_ptr<Item>> items_;
};

} // namespace nova
