// src/config/json_helper.cpp
//
// Minimal JSON parser/writer for NovaMenuFramework configuration.
// Supports: objects, arrays, strings, numbers (int/float), booleans, null.

#include "nova/config/json_helper.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

namespace nova::config {

// ---------------------------------------------------------------------------
// Forward declarations for recursive parsing.
// ---------------------------------------------------------------------------

static const char* skip_whitespace(const char* p) {
    while (*p && std::isspace(static_cast<unsigned char>(*p))) ++p;
    return p;
}

static JsonValue parse_value(const char*& p);

static JsonValue parse_string_val(const char*& p) {
    // Expect: " ... "
    if (*p != '"') return JsonValue();
    ++p; // skip opening quote
    std::string result;
    while (*p && *p != '"') {
        if (*p == '\\') {
            ++p;
            switch (*p) {
                case '"':  result += '"'; break;
                case '\\': result += '\\'; break;
                case '/':  result += '/'; break;
                case 'n':  result += '\n'; break;
                case 't':  result += '\t'; break;
                case 'r':  result += '\r'; break;
                case 'b':  result += '\b'; break;
                case 'f':  result += '\f'; break;
                default:   result += *p; break;
            }
        } else {
            result += *p;
        }
        ++p;
    }
    if (*p == '"') ++p; // skip closing quote
    return JsonValue(result);
}

static JsonValue parse_number(const char*& p) {
    const char* start = p;
    bool is_float = false;
    if (*p == '-') ++p;
    while (*p && std::isdigit(static_cast<unsigned char>(*p))) ++p;
    if (*p == '.') { is_float = true; ++p; }
    while (*p && std::isdigit(static_cast<unsigned char>(*p))) ++p;
    if (*p == 'e' || *p == 'E') { is_float = true; ++p; if (*p == '+' || *p == '-') ++p; while (*p && std::isdigit(static_cast<unsigned char>(*p))) ++p; }

    std::string num_str(start, p);
    if (is_float) return JsonValue(std::stod(num_str));
    return JsonValue(std::stoi(num_str));
}

static JsonValue parse_array(const char*& p) {
    if (*p != '[') return JsonValue();
    ++p; // skip [
    p = skip_whitespace(p);
    if (*p == ']') { ++p; return JsonValue(std::vector<JsonValue>()); }
    std::vector<JsonValue> arr;
    while (true) {
        arr.push_back(parse_value(p));
        p = skip_whitespace(p);
        if (*p == ']') { ++p; break; }
        if (*p != ',') break; // malformed — stop
        ++p;
        p = skip_whitespace(p);
    }
    return JsonValue(std::move(arr));
}

static JsonValue parse_object(const char*& p) {
    if (*p != '{') return JsonValue();
    ++p; // skip {
    p = skip_whitespace(p);
    if (*p == '}') { ++p; return JsonValue(std::map<std::string, JsonValue>()); }
    std::map<std::string, JsonValue> obj;
    bool parsed_any = false;
    while (true) {
        // Parse key (must be a string).
        std::string key;
        if (*p == '"') {
            ++p;
            while (*p && *p != '"') {
                if (*p == '\\') { ++p; key += *p; }
                else key += *p;
                ++p;
            }
            if (*p == '"') ++p;
        }
        p = skip_whitespace(p);
        if (*p != ':') break; // malformed
        ++p;
        p = skip_whitespace(p);
        // Parse value.
        obj[key] = parse_value(p);
        parsed_any = true;
        p = skip_whitespace(p);
        if (*p == '}') { ++p; break; }
        if (*p != ',') break; // malformed
        ++p;
        p = skip_whitespace(p); // Skip whitespace after comma before next key
    }
    if (!parsed_any) return JsonValue(); // malformed object — return null
    return JsonValue(std::move(obj));
}

static JsonValue parse_value(const char*& p) {
    if (!*p) return JsonValue();
    switch (*p) {
        case '"':  return parse_string_val(p);
        case '{':  return parse_object(p);
        case '[':  return parse_array(p);
        case 't':  // true
            if (strncmp(p, "true", 4) == 0) { p += 4; return JsonValue(true); }
            break;
        case 'f':  // false
            if (strncmp(p, "false", 5) == 0) { p += 5; return JsonValue(false); }
            break;
        case 'n':  // null
            if (strncmp(p, "null", 4) == 0) { p += 4; return JsonValue(); }
            break;
        default:
            if (*p == '-' || std::isdigit(static_cast<unsigned char>(*p)))
                return parse_number(p);
            break;
    }
    return JsonValue(); // fallback — malformed
}

JsonValue parse_json(const std::string& text) {
    const char* p = skip_whitespace(text.c_str());
    return parse_value(p);
}

// ---------------------------------------------------------------------------
// Writing — serialize a JsonValue to a JSON string.
// ---------------------------------------------------------------------------

static std::string indent_str(int level, int step) {
    return std::string(level * step, ' ');
}

std::string to_json(const JsonValue& val, int indent, int current_indent) {
    if (val.is_null()) return "null";
    if (val.type() == JsonType::Bool) return val.as_bool() ? "true" : "false";
    if (val.type() == JsonType::Int) return std::to_string(val.as_int());
    if (val.type() == JsonType::Float) {
        // Format float without trailing zeros for clean output.
        char buf[64];
        snprintf(buf, sizeof(buf), "%g", val.as_float());
        return std::string(buf);
    }
    if (val.type() == JsonType::String) {
        // Escape the string for JSON output.
        std::string result = "\"";
        for (char c : val.as_string()) {
            switch (c) {
                case '"':  result += "\\\""; break;
                case '\\': result += "\\\\"; break;
                case '\n': result += "\\n"; break;
                case '\t': result += "\\t"; break;
                case '\r': result += "\\r"; break;
                case '\b': result += "\\b"; break;
                case '\f': result += "\\f"; break;
                default:   result += c; break;
            }
        }
        result += "\"";
        return result;
    }
    if (val.type() == JsonType::Array) {
        if (val.size() == 0) return "[]";
        std::string result = "[\n";
        std::string inner = indent_str(current_indent + 1, indent);
        const auto& arr = val.get_array_ref();
        for (size_t i = 0; i < arr.size(); ++i) {
            result += inner + to_json(arr[i], indent, current_indent + 1);
            if (i + 1 < val.size()) result += ",";
            result += "\n";
        }
        result += indent_str(current_indent, indent) + "]";
        return result;
    }
    if (val.type() == JsonType::Object) {
        if (val.size() == 0) return "{}";
        std::string result = "{\n";
        std::string inner = indent_str(current_indent + 1, indent);
        size_t count = 0;
        for (auto it = val.begin_obj(); !val.end_obj(it); it.next(), ++count) {
            result += inner + "\"" + it.key() + "\": " + to_json(it.value(), indent, current_indent + 1);
            if (count + 1 < val.size()) result += ",";
            result += "\n";
        }
        result += indent_str(current_indent, indent) + "}";
        return result;
    }
    return "null"; // fallback
}

// ---------------------------------------------------------------------------
// File I/O helpers.
// ---------------------------------------------------------------------------

bool save_json_file(const std::string& path, const JsonValue& data) {
    std::ofstream ofs(path);
    if (!ofs.is_open()) return false;
    ofs << to_json(data, 2, 0);
    ofs << '\n';
    ofs.close();
    return ofs.good() || !ofs.tellp(); // good or never wrote anything (empty data)
}

std::optional<JsonValue> load_json_file(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) return std::nullopt;

    std::string content((std::istreambuf_iterator<char>(ifs)),
                         std::istreambuf_iterator<char>());
    ifs.close();

    if (content.empty()) return JsonValue(); // empty file — treat as empty object
    return parse_json(content);
}

} // namespace nova::config
