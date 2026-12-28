// include/nova/config/json_helper.hpp
//
// Minimal JSON parser/writer for NovaMenuFramework configuration.
// Supports: objects, arrays, strings, numbers (int/float), booleans, null.
// No external dependencies — header-only implementation.

#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace nova::config {

enum class JsonType { Null, Bool, Int, Float, String, Array, Object };

class JsonValue {
public:
    JsonValue() : type_(JsonType::Null) {}
    JsonValue(bool v)            : type_(JsonType::Bool), bool_val_(v) {}
    JsonValue(int v)             : type_(JsonType::Int), int_val_(v) {}
    JsonValue(double v)          : type_(JsonType::Float), float_val_(v) {}
    JsonValue(const char* v)     : type_(JsonType::String), str_val_(v) {}
    JsonValue(const std::string& v) : type_(JsonType::String), str_val_(v) {}
    // Factory constructors for array/object (used by parser).
    explicit JsonValue(std::vector<JsonValue> arr)  : type_(JsonType::Array), arr_(std::move(arr)) {}
    explicit JsonValue(std::map<std::string, JsonValue> obj) : type_(JsonType::Object), obj_(std::move(obj)) {}

    JsonType type() const { return type_; }
    bool is_null()  const { return type_ == JsonType::Null; }
    bool is_object()const { return type_ == JsonType::Object; }
    bool is_array() const { return type_ == JsonType::Array; }
    bool is_string()const { return type_ == JsonType::String; }
    bool is_bool()  const { return type_ == JsonType::Bool; }
    bool is_number()const { return type_ == JsonType::Int || type_ == JsonType::Float; }

    // Accessors — returns default if type mismatch.
    bool as_bool(bool def = false) const {
        return type_ == JsonType::Bool ? bool_val_ : def;
    }
    int as_int(int def = 0) const {
        if (type_ == JsonType::Int) return int_val_;
        if (type_ == JsonType::Float) return static_cast<int>(float_val_);
        return def;
    }
    double as_float(double def = 0.0) const {
        if (type_ == JsonType::Float) return float_val_;
        if (type_ == JsonType::Int) return static_cast<double>(int_val_);
        return def;
    }
    std::string as_string(const std::string& def = "") const {
        return type_ == JsonType::String ? str_val_ : def;
    }

    // Object access (returns a new JsonValue for the key, or null if missing).
    JsonValue operator[](const std::string& key) const {
        if (type_ != JsonType::Object) return JsonValue();
        auto it = obj_.find(key);
        if (it == obj_.end()) return JsonValue();
        return it->second;
    }

    // Array access by index.
    JsonValue operator[](size_t idx) const {
        if (type_ != JsonType::Array || idx >= arr_.size()) return JsonValue();
        return arr_[idx];
    }

    // Object mutation.
    void set(const std::string& key, const JsonValue& val) {
        if (type_ != JsonType::Object) { *this = JsonValue(); type_ = JsonType::Object; }
        obj_[key] = val;
    }

    // Array mutation.
    void push_back(const JsonValue& val) {
        if (type_ != JsonType::Array) { *this = JsonValue(); type_ = JsonType::Array; }
        arr_.push_back(val);
    }

    size_t size() const {
        if (type_ == JsonType::Object) return obj_.size();
        if (type_ == JsonType::Array) return arr_.size();
        return 0;
    }

    // Internal accessors for json_helper.cpp.
    JsonType get_type()   const { return type_; }
    std::vector<JsonValue>& get_array_ref()       { return arr_; }
    const std::vector<JsonValue>& get_array_ref() const { return arr_; }
    std::map<std::string, JsonValue>& get_object_ref()      { return obj_; }
    const std::map<std::string, JsonValue>& get_object_ref() const { return obj_; }
    bool& get_bool_ref()        { return bool_val_; }
    double& get_float_ref()     { return float_val_; }
    std::string& get_str_ref()  { return str_val_; }

    // Object iteration — returns key at current index, or empty string if done.
    // Uses index-based iteration to avoid iterator ABI issues across compilation units.
    struct ObjIter {
        const std::map<std::string, JsonValue>* map_ptr = nullptr;
        size_t idx = 0;
        bool valid() const { return map_ptr && idx < map_ptr->size(); }
        void next() { ++idx; }
        const std::string& key() const {
            static const std::string empty;
            if (!map_ptr || idx >= map_ptr->size()) return empty;
            auto it = map_ptr->begin();
            std::advance(it, static_cast<std::ptrdiff_t>(idx));
            return it->first;
        }
        const JsonValue& value() const {
            static const JsonValue null_val;
            if (!map_ptr || idx >= map_ptr->size()) return null_val;
            auto it = map_ptr->begin();
            std::advance(it, static_cast<std::ptrdiff_t>(idx));
            return it->second;
        }
    };

    ObjIter begin_obj() const {
        if (type_ != JsonType::Object) return ObjIter{};
        return ObjIter{&obj_, 0};
    }
    bool end_obj(const ObjIter& iter) const {
        return iter.map_ptr == nullptr || iter.idx >= iter.map_ptr->size();
    }

private:
    JsonType type_;
    bool bool_val_{false};
    int int_val_{0};
    double float_val_{0.0};
    std::string str_val_;
    std::vector<JsonValue> arr_;
    std::map<std::string, JsonValue> obj_;
};

// ---------------------------------------------------------------------------
// Parsing — parse a JSON string into a JsonValue.
// ---------------------------------------------------------------------------

JsonValue parse_json(const std::string& text);

// ---------------------------------------------------------------------------
// Writing — serialize a JsonValue to a JSON string.
// ---------------------------------------------------------------------------

std::string to_json(const JsonValue& val, int indent = 0, int current_indent = 0);

// ---------------------------------------------------------------------------
// File I/O helpers.
// ---------------------------------------------------------------------------

bool save_json_file(const std::string& path, const JsonValue& data);
std::optional<JsonValue> load_json_file(const std::string& path);

} // namespace nova::config
