// include/nova/features/options.hpp
//
// Feature option types that can be attached to features for configuration.
// Options are stored on features and surfaced in the menu as Toggle,
// IntRange, FloatRange, or Choice items.

#pragma once

#include <functional>
#include <string>
#include <vector>

#include "nova/core/types.hpp"

namespace nova::features {

// Supported feature option kinds.
enum class OptionKind {
    Toggle,
    IntRange,
    FloatRange,
    Choice
};

// A configurable option belonging to a feature.
// Each option has a unique name within its feature and a label for display.
class FeatureOption {
public:
    FeatureOption(std::string name, std::string label, OptionKind kind)
        : name_(std::move(name)), label_(std::move(label)), kind_(kind) {}

    FeatureOption(std::string name, std::string label, OptionKind kind,
                  std::vector<std::string> choices)
        : name_(std::move(name)), label_(std::move(label)), kind_(kind),
          options_(std::move(choices)) {}

    const std::string& name() const { return name_; }
    const std::string& label() const { return label_; }
    OptionKind kind() const { return kind_; }

    // --- Toggle -----------------------------------------------------------
    bool getBool() const {
        if (kind_ != OptionKind::Toggle) return false;
        return bool_;
    }
    void setBool(bool v) {
        if (kind_ != OptionKind::Toggle) return;
        bool_ = v;
        if (onChanged_) onChanged_();
    }
    void toggle() { setBool(!bool_); }

    // --- IntRange ---------------------------------------------------------
    int getInt() const {
        if (kind_ != OptionKind::IntRange) return 0;
        return int_;
    }
    int intMin() const { return intMin_; }
    int intMax() const { return intMax_; }
    void setInt(int v) {
        if (kind_ != OptionKind::IntRange) return;
        int_ = (v < intMin_ ? intMin_ : (v > intMax_ ? intMax_ : v));
        if (onChanged_) onChanged_();
    }
    void stepInt(int d) {
        if (kind_ != OptionKind::IntRange) return;
        int_ += d;
        if (onChanged_) onChanged_();
    }
    void setIntBounds(int min, int max) {
        if (kind_ != OptionKind::IntRange) return;
        intMin_ = min;
        intMax_ = max;
    }

    // --- FloatRange -------------------------------------------------------
    float getFloat() const {
        if (kind_ != OptionKind::FloatRange) return 0.0f;
        return float_;
    }
    float floatMin() const { return floatMin_; }
    float floatMax() const { return floatMax_; }
    void setFloat(float v) {
        if (kind_ != OptionKind::FloatRange) return;
        if (v < floatMin_) v = floatMin_;
        if (v > floatMax_) v = floatMax_;
        float_ = v;
        if (onChanged_) onChanged_();
    }
    void stepFloat(float d) { setFloat(float_ + d); }
    void setFloatBounds(float min, float max) {
        if (kind_ != OptionKind::FloatRange) return;
        floatMin_ = min;
        floatMax_ = max;
    }

    // --- Choice -----------------------------------------------------------
    const std::vector<std::string>& options() const { return options_; }
    size_t choiceIndex() const { return choiceIndex_; }
    const std::string& choiceCurrent() const {
        if (options_.empty()) {
            static const std::string kEmpty;
            return kEmpty;
        }
        return options_[choiceIndex_];
    }
    void setChoiceIndex(size_t i) {
        if (kind_ != OptionKind::Choice) return;
        if (!options_.empty()) {
            choiceIndex_ = i % options_.size();
            if (onChanged_) onChanged_();
        }
    }
    void cycleChoice(int d) {
        if (kind_ != OptionKind::Choice || options_.empty()) return;
        choiceIndex_ = (choiceIndex_ + (d >= 0 ? d : static_cast<size_t>(options_.size() - (-d)))) % options_.size();
        if (onChanged_) onChanged_();
    }

    // Get a display value string (e.g. "45", "1.25", "Clear").
    std::string displayValue() const {
        switch (kind_) {
            case OptionKind::Toggle:
                return bool_ ? "ON" : "OFF";
            case OptionKind::IntRange:
                return std::to_string(int_);
            case OptionKind::FloatRange: {
                char buf[32];
                snprintf(buf, sizeof(buf), "%.2f", float_);
                return std::string(buf);
            }
            case OptionKind::Choice:
                return choiceCurrent();
        }
        return "";
    }

    // Set a change callback (for GUI update notification).
    void setOnChange(std::function<void()> cb) { onChanged_ = std::move(cb); }

    // Set the choices list for Choice options.
    void setOptions(const std::vector<std::string>& opts) { options_ = opts; }

private:
    std::string name_;
    std::string label_;
    OptionKind kind_;

    // Stored values (only the active one is used).
    bool bool_{false};
    int int_{0};
    int intMin_{0}, intMax_{100};
    float float_{0.0f};
    float floatMin_{0.0f}, floatMax_{1.0f};
    size_t choiceIndex_{0};
    std::vector<std::string> options_;

    std::function<void()> onChanged_;
};

} // namespace nova::features
