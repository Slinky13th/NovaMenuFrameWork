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
// Options are typed (Toggle, IntRange, FloatRange, Choice) and clamp values
// to configured bounds automatically.  A change callback fires whenever the
// stored value is modified.
class FeatureOption {
public:
    /**
     * Construct a non-choice option.
     * @param name   Unique identifier within the owning feature.
     * @param label  Display name shown in the menu UI.
     * @param kind   Type of option (Toggle, IntRange, FloatRange).
     */
    FeatureOption(std::string name, std::string label, OptionKind kind)
        : name_(std::move(name)), label_(std::move(label)), kind_(kind) {}

    /**
     * Construct a Choice option with predefined options.
     * @param name   Unique identifier within the owning feature.
     * @param label  Display name shown in the menu UI.
     * @param kind   Must be OptionKind::Choice.
     * @param choices  Available choice labels for the dropdown.
     */
    FeatureOption(std::string name, std::string label, OptionKind kind,
                  std::vector<std::string> choices)
        : name_(std::move(name)), label_(std::move(label)), kind_(kind),
          options_(std::move(choices)) {}

    /** @return Unique identifier within the owning feature. */
    const std::string& name() const { return name_; }
    /** @return Display name shown in the menu UI. */
    const std::string& label() const { return label_; }
    /** @return The option's type (Toggle, IntRange, FloatRange, Choice). */
    OptionKind kind() const { return kind_; }

    // --- Toggle -----------------------------------------------------------
    /**
     * Get the stored boolean value.
     * @return True if enabled, false otherwise. Returns false if kind is not Toggle.
     */
    bool getBool() const {
        if (kind_ != OptionKind::Toggle) return false;
        return bool_;
    }
    /**
     * Set the stored boolean value and fire the change callback.
     * @param v  New boolean value. Ignored if kind is not Toggle.
     */
    void setBool(bool v) {
        if (kind_ != OptionKind::Toggle) return;
        bool_ = v;
        if (onChanged_) onChanged_();
    }
    /** Toggle the boolean value between true and false, firing the change callback. */
    void toggle() { setBool(!bool_); }

    // --- IntRange ---------------------------------------------------------
    /**
     * Get the stored integer value clamped to configured bounds.
     * @return The current integer value. Returns 0 if kind is not IntRange.
     */
    int getInt() const {
        if (kind_ != OptionKind::IntRange) return 0;
        return int_;
    }
    /** @return Minimum allowed integer value for this option. */
    int intMin() const { return intMin_; }
    /** @return Maximum allowed integer value for this option. */
    int intMax() const { return intMax_; }
    /**
     * Set the stored integer value clamped to [intMin_, intMax_] and fire the change callback.
     * @param v  New integer value. Ignored if kind is not IntRange.
     */
    void setInt(int v) {
        if (kind_ != OptionKind::IntRange) return;
        int_ = (v < intMin_ ? intMin_ : (v > intMax_ ? intMax_ : v));
        if (onChanged_) onChanged_();
    }
    /**
     * Adjust the stored integer value by delta and fire the change callback.
     * @param d  Value to add to the current integer. Ignored if kind is not IntRange.
     */
    void stepInt(int d) {
        if (kind_ != OptionKind::IntRange) return;
        int_ += d;
        if (onChanged_) onChanged_();
    }
    /**
     * Set the allowed integer range for this option.
     * @param min  New minimum value (must be <= max). Ignored if kind is not IntRange.
     * @param max  New maximum value (must be >= min). Ignored if kind is not IntRange.
     */
    void setIntBounds(int min, int max) {
        if (kind_ != OptionKind::IntRange) return;
        intMin_ = min;
        intMax_ = max;
    }

    // --- FloatRange -------------------------------------------------------
    /**
     * Get the stored float value clamped to configured bounds.
     * @return The current float value. Returns 0.0f if kind is not FloatRange.
     */
    float getFloat() const {
        if (kind_ != OptionKind::FloatRange) return 0.0f;
        return float_;
    }
    /** @return Minimum allowed float value for this option. */
    float floatMin() const { return floatMin_; }
    /** @return Maximum allowed float value for this option. */
    float floatMax() const { return floatMax_; }
    /**
     * Set the stored float value clamped to [floatMin_, floatMax_] and fire the change callback.
     * @param v  New float value. Ignored if kind is not FloatRange.
     */
    void setFloat(float v) {
        if (kind_ != OptionKind::FloatRange) return;
        if (v < floatMin_) v = floatMin_;
        if (v > floatMax_) v = floatMax_;
        float_ = v;
        if (onChanged_) onChanged_();
    }
    /**
     * Adjust the stored float value by delta and fire the change callback.
     * @param d  Value to add to the current float. Ignored if kind is not FloatRange.
     */
    void stepFloat(float d) { setFloat(float_ + d); }
    /**
     * Set the allowed float range for this option.
     * @param min  New minimum value (must be <= max). Ignored if kind is not FloatRange.
     * @param max  New maximum value (must be >= min). Ignored if kind is not FloatRange.
     */
    void setFloatBounds(float min, float max) {
        if (kind_ != OptionKind::FloatRange) return;
        floatMin_ = min;
        floatMax_ = max;
    }

    // --- Choice -----------------------------------------------------------
    /** @return List of available choice labels for this option. */
    const std::vector<std::string>& options() const { return options_; }
    /** @return Index of the currently selected choice (0-based). */
    size_t choiceIndex() const { return choiceIndex_; }
    /**
     * Get the label of the currently selected choice.
     * @return The selected choice label, or empty string if no choices exist.
     */
    const std::string& choiceCurrent() const {
        if (options_.empty()) {
            static const std::string kEmpty;
            return kEmpty;
        }
        return options_[choiceIndex_];
    }
    /**
     * Set the index of the selected choice and fire the change callback.
     * @param i  Zero-based index into the choices list. Ignored if kind is not Choice.
     */
    void setChoiceIndex(size_t i) {
        if (kind_ != OptionKind::Choice) return;
        if (!options_.empty()) {
            choiceIndex_ = i % options_.size();
            if (onChanged_) onChanged_();
        }
    }
    /**
     * Cycle the selected choice forward or backward by delta steps and fire the change callback.
     * @param d  Positive to cycle forward, negative to cycle backward. Ignored if kind is not Choice.
     */
    void cycleChoice(int d) {
        if (kind_ != OptionKind::Choice || options_.empty()) return;
        choiceIndex_ = (choiceIndex_ + (d >= 0 ? d : static_cast<size_t>(options_.size() - (-d)))) % options_.size();
        if (onChanged_) onChanged_();
    }

    /**
     * Get a human-readable display string for the current value.
     * @return Formatted string such as "ON", "45", "1.25", or the selected choice label.
     */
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

    /**
     * Register a callback to fire whenever the option value changes.
     * @param cb  Callable with signature void() invoked on every value modification.
     */
    void setOnChange(std::function<void()> cb) { onChanged_ = std::move(cb); }

    /**
     * Replace the list of choices for a Choice-type option.
     * @param opts  New vector of choice labels.
     */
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
