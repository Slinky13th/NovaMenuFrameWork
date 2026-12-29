// tests/config_tests.cpp
//
// Unit tests for NovaMenuFramework configuration subsystem (Milestone 3, Component 1).
// Covers: JsonHelper (parse/write/save/load), ProfileManager (create/list/switch/delete/persist),
//         ConfigManager (get/set typed values, defaults, reset, versioning, profiles, persistence).

#include "test_harness.hpp"

#include "nova/config/json_helper.hpp"
#include "nova/config/profile_manager.hpp"
#include "nova/config/config_manager.hpp"

#include <fstream>
#include <string>
#include <vector>
#ifdef _WIN32
#include <direct.h>
#endif
#include <sys/stat.h>

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static void ensure_dir(const std::string& path) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
#ifdef _WIN32
        _mkdir(path.c_str());
#else
        mkdir(path.c_str(), 0755);
#endif
    }
}

static void remove_dir_recursive(const std::string& path) {
    // Simple approach: remove all files then the directory.
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return; // doesn't exist
    // Use shell rmdir for safety (avoids deep recursion issues).
    std::string cmd = "rm -rf \"" + path + "\"";
    system(cmd.c_str());
}

// Create a unique temp directory for each test group.
static std::string make_temp_dir(const std::string& name) {
    std::string dir = "nova_config_test_" + name + "_" + std::to_string(g_failures);
    ensure_dir(dir);
    return dir;
}

// ---------------------------------------------------------------------------
// JsonHelper tests
// ---------------------------------------------------------------------------

static void runJsonHelperTests() {
    std::cout << "[I:jjh-start]" << std::flush;
    std::cout << "\n=== JsonHelper Tests (I:jjh) ===\n";

    // -- parse: booleans --
    auto j_true = nova::config::parse_json("true");
    CHECK(j_true.is_bool() && j_true.as_bool() == true, "parse true");

    auto j_false = nova::config::parse_json("false");
    CHECK(j_false.is_bool() && j_false.as_bool() == false, "parse false");

    // -- parse: null --
    auto j_null = nova::config::parse_json("null");
    CHECK(j_null.is_null(), "parse null");

    // -- parse: integers --
    auto j_int = nova::config::parse_json("42");
    CHECK(j_int.is_number() && j_int.type() == nova::config::JsonType::Int && j_int.as_int() == 42, "parse int 42");

    auto j_neg = nova::config::parse_json("-7");
    CHECK(j_neg.is_number() && j_neg.as_int() == -7, "parse negative int");

    // -- parse: floats --
    auto j_float = nova::config::parse_json("3.14");
    CHECK(j_float.is_number() && j_float.type() == nova::config::JsonType::Float, "parse float");

    // -- parse: strings --
    auto j_str = nova::config::parse_json("\"hello world\"");
    CHECK(j_str.is_string() && j_str.as_string() == "hello world", "parse string");

    auto j_escaped = nova::config::parse_json("\"line1\\nline2\\ttab\"");
    CHECK(j_escaped.is_string(), "parse escaped string");

    // -- parse: arrays --
    auto j_arr = nova::config::parse_json("[1, 2, 3]");
    CHECK(j_arr.is_array() && j_arr.size() == 3, "parse array");
    CHECK(j_arr[0].as_int() == 1 && j_arr[1].as_int() == 2 && j_arr[2].as_int() == 3, "array element access");

    auto j_empty_arr = nova::config::parse_json("[]");
    CHECK(j_empty_arr.is_array() && j_empty_arr.size() == 0, "parse empty array");

    // -- parse: objects --
    auto j_obj = nova::config::parse_json(R"({"name": "test", "value": 42})");
    CHECK(j_obj.is_object(), "parse object");
    CHECK(j_obj["name"].as_string() == "test", "object key access string");
    CHECK(j_obj["value"].as_int() == 42, "object key access int");

    auto j_empty_obj = nova::config::parse_json("{}");
    CHECK(j_empty_obj.is_object() && j_empty_obj.size() == 0, "parse empty object");

    // -- parse: nested structures --
    auto j_nested = nova::config::parse_json(R"({"a": {"b": [1, true, "hi"]}})");
    CHECK(j_nested["a"]["b"][0].as_int() == 1, "nested access array element");
    CHECK(j_nested["a"]["b"][1].as_bool() == true, "nested access bool element");
    CHECK(j_nested["a"]["b"][2].as_string() == "hi", "nested access string element");

    // -- parse: missing key returns null --
    auto j_miss = nova::config::parse_json(R"({"a": 1})");
    CHECK(j_miss["nonexistent"].is_null(), "missing key returns null");

    // -- to_json roundtrip: primitive types --
    CHECK(nova::config::to_json(j_true) == "true", "to_json true");
    CHECK(nova::config::to_json(j_false) == "false", "to_json false");
    CHECK(nova::config::to_json(j_null) == "null", "to_json null");
    CHECK(nova::config::to_json(j_int) == "42", "to_json int");

    // -- to_json roundtrip: strings --
    CHECK(nova::config::to_json(j_str) == "\"hello world\"", "to_json string");

    // -- to_json: arrays --
    std::string arr_json = nova::config::to_json(j_arr);
    CHECK(arr_json.find("[") != std::string::npos && arr_json.find("]") != std::string::npos, "to_json array format");

    // -- to_json: objects --
    std::string obj_json = nova::config::to_json(j_obj);
    CHECK(obj_json.find("\"name\"") != std::string::npos && obj_json.find("\"value\"") != std::string::npos,
          "to_json object format");

    // -- save and load JSON file --
    std::string test_file = "nova_config_test_json_helper/test_save_load.json";
    ensure_dir("nova_config_test_json_helper");

    nova::config::JsonValue save_data;
    save_data.set("bool_val", nova::config::JsonValue(true));
    save_data.set("int_val", nova::config::JsonValue(99));
    save_data.set("float_val", nova::config::JsonValue(2.718));
    save_data.set("str_val", nova::config::JsonValue("persisted"));

    CHECK(nova::config::save_json_file(test_file, save_data), "save_json_file success");

    auto loaded = nova::config::load_json_file(test_file);
    CHECK(loaded.has_value(), "load_json_file found file");
    if (loaded.has_value()) {
        CHECK((*loaded)["bool_val"].as_bool() == true, "load roundtrip bool");
        CHECK((*loaded)["int_val"].as_int() == 99, "load roundtrip int");
        CHECK((*loaded)["float_val"].as_float() > 2.7, "load roundtrip float");
        CHECK((*loaded)["str_val"].as_string() == "persisted", "load roundtrip string");
    }

    // -- load non-existent file returns nullopt --
    auto missing = nova::config::load_json_file("nova_config_test_nonexistent_file.json");
    CHECK(!missing.has_value(), "load missing file returns nullopt");

    // -- parse corrupted JSON returns null --
    auto j_corrupt = nova::config::parse_json("{invalid json!!!");
    CHECK(j_corrupt.is_null(), "parse corrupt returns null");

    // -- parse empty string returns null --
    auto j_empty = nova::config::parse_json("");
    CHECK(j_empty.is_null(), "parse empty string returns null");

    // Cleanup
    remove_dir_recursive("nova_config_test_json_helper");
}

// ---------------------------------------------------------------------------
// ProfileManager tests
// ---------------------------------------------------------------------------

static void runProfileManagerTests() {
    std::cout << "\n=== ProfileManager Tests (I:pmt) ===\n";

    std::string base_dir = "nova_config_test_pm/";
    remove_dir_recursive("nova_config_test_pm");
    ensure_dir(base_dir);

    nova::config::ProfileManager pm;
    pm.set_base_dir(base_dir);

    // -- create_profile --
    nova::config::JsonValue defaults;
    defaults.set("toggle_a", nova::config::JsonValue(true));
    defaults.set("slider_b", nova::config::JsonValue(50));

    CHECK(pm.create_profile("test1", defaults), "create profile test1");
    CHECK(pm.has_profile("test1"), "has_profile after create");

    // -- create duplicate returns false --
    CHECK(!pm.create_profile("test1", defaults), "create duplicate fails");

    // -- list_profiles --
    auto profiles = pm.list_profiles();
    CHECK(profiles.size() >= 1, "list_profiles returns default");

    // -- switch_to --
    CHECK(pm.switch_to("test1"), "switch to test1");
    CHECK(pm.active_profile() == "test1", "active profile is test1");

    // -- switch to non-existent fails --
    CHECK(!pm.switch_to("nonexistent"), "switch to nonexistent fails");

    // -- save and load active --
    nova::config::JsonValue state;
    state.set("toggle_a", nova::config::JsonValue(false));
    state.set("slider_b", nova::config::JsonValue(75));

    CHECK(pm.save_active(state), "save_active success");

    auto loaded = pm.load_active();
    CHECK(loaded.has_value(), "load_active found data");
    if (loaded.has_value()) {
        CHECK((*loaded)["toggle_a"].as_bool() == false, "load toggle_a false");
        CHECK((*loaded)["slider_b"].as_int() == 75, "load slider_b 75");
    }

    // -- save_profile and load_profile by name --
    nova::config::JsonValue profile_state;
    profile_state.set("key1", nova::config::JsonValue(42));
    CHECK(pm.save_profile("test1", profile_state), "save_profile test1");

    auto loaded_named = pm.load_profile("test1");
    CHECK(loaded_named.has_value(), "load_profile test1 found data");
    if (loaded_named.has_value()) {
        CHECK((*loaded_named)["key1"].as_int() == 42, "load_profile key1 value");
    }

    // -- delete_profile --
    CHECK(pm.delete_profile("test1"), "delete_profile success");
    CHECK(!pm.has_profile("test1"), "has_profile false after delete");

    // -- delete non-existent fails --
    CHECK(!pm.delete_profile("nonexistent"), "delete nonexistent fails");

    // -- persistence across instances: save in one, load in another --
    nova::config::ProfileManager pm_a;
    pm_a.set_base_dir(base_dir);
    nova::config::JsonValue state_a;
    state_a.set("cross_val", nova::config::JsonValue(12345));
    CHECK(pm_a.save_active(state_a), "pm_a save");

    // Create a new instance and load.
    nova::config::ProfileManager pm_b;
    pm_b.set_base_dir(base_dir);
    auto loaded_cross = pm_b.load_active();
    CHECK(loaded_cross.has_value(), "cross-instance persistence");
    if (loaded_cross.has_value()) {
        CHECK((*loaded_cross)["cross_val"].as_int() == 12345, "cross-instance value correct");
    }

    // -- default profile when none active --
    nova::config::ProfileManager pm_default;
    pm_default.set_base_dir(base_dir);
    CHECK(pm_default.active_profile().empty(), "active empty by default");

    nova::config::JsonValue state_def;
    state_def.set("default_key", nova::config::JsonValue(true));
    pm_default.save_active(state_def); // saves to default.json

    auto loaded_def = pm_default.load_active();
    CHECK(loaded_def.has_value(), "load default profile");

    // Cleanup
    remove_dir_recursive("nova_config_test_pm");
}

// ---------------------------------------------------------------------------
// ConfigManager tests
// ---------------------------------------------------------------------------

static void runConfigManagerTests() {
    std::cout << "\n=== ConfigManager Tests ===\n";

    std::string base_dir = "nova_config_test_cm/";
    remove_dir_recursive("nova_config_test_cm");
    ensure_dir(base_dir);

    nova::config::ConfigManager cm;
    CHECK(!cm.ready(), "not ready before init");

    // -- init --
    CHECK(cm.init(base_dir, "default"), "init config manager");
    CHECK(cm.ready(), "ready after init");
    CHECK(cm.config_version() == 1, "config version is 1");

    // -- set and get typed values --
    cm.set_bool("test_bool", true);
    CHECK(cm.get_bool("test_bool") == true, "get bool after set");

    cm.set_int("test_int", 42);
    CHECK(cm.get_int("test_int") == 42, "get int after set");

    cm.set_float("test_float", 3.14);
    CHECK(cm.get_float("test_float") > 3.13 && cm.get_float("test_float") < 3.15, "get float after set");

    cm.set_string("test_string", "hello config");
    CHECK(cm.get_string("test_string") == "hello config", "get string after set");

    // -- defaults when key not set --
    CHECK(cm.get_bool("unset_bool", false) == false, "bool default false");
    CHECK(cm.get_int("unset_int", 99) == 99, "int default 99");
    CHECK(cm.get_float("unset_float", 0.5) > 0.4, "float default 0.5");
    CHECK(cm.get_string("unset_string", "default_val") == "default_val", "string default");

    // -- defaults are applied during init --
    CHECK(cm.get_int("ui_scale") == 100, "ui_scale default is 100");
    CHECK(cm.get_float("ui_opacity") > 0.99 && cm.get_float("ui_opacity") < 1.01, "ui_opacity default is 1.0");
    CHECK(cm.get_string("theme") == "Nova Dark", "theme default is Nova Dark");

    // -- overwrite defaults with set --
    cm.set_int("ui_scale", 150);
    CHECK(cm.get_int("ui_scale") == 150, "overwrite ui_scale");

    // -- reset_to_defaults --
    cm.reset_to_defaults();
    CHECK(cm.get_int("ui_scale") == 100, "reset ui_scale to 100");
    CHECK(cm.get_float("ui_opacity") > 0.99 && cm.get_float("ui_opacity") < 1.01, "reset ui_opacity to 1.0");
    CHECK(cm.get_string("theme") == "Nova Dark", "reset theme to Nova Dark");

    // -- custom defaults via set_default --
    cm.set_default("custom_bool", true);
    cm.set_default("custom_int", 777);
    cm.reset_to_defaults();
    CHECK(cm.get_bool("custom_bool") == true, "custom bool default");
    CHECK(cm.get_int("custom_int") == 777, "custom int default");

    // -- persistence: save and load roundtrip --
    cm.set_auto_save(false); // disable auto-save for manual control
    cm.set_int("persist_int", 555);
    cm.set_bool("persist_bool", true);
    cm.set_string("persist_str", "saved data");

    CHECK(cm.save(), "manual save");

    // Create a new ConfigManager and load.
    nova::config::ConfigManager cm2;
    CHECK(cm2.init(base_dir, "default"), "init cm2");
    cm2.set_auto_save(false);
    CHECK(cm2.load(), "load into cm2");

    CHECK(cm2.get_int("persist_int") == 555, "loaded persist_int");
    CHECK(cm2.get_bool("persist_bool") == true, "loaded persist_bool");
    CHECK(cm2.get_string("persist_str") == "saved data", "loaded persist_str");

    // -- versioning: loaded config has version field --
    CHECK(cm2.config_version() >= 1, "config version preserved after load");

    // -- profiles: create, list, switch, delete --
    nova::config::JsonValue profile_defaults;
    profile_defaults.set("profile_key", nova::config::JsonValue(100));

    CHECK(cm.create_profile("profile_test", profile_defaults), "create profile");
    CHECK(cm.has_profile("profile_test"), "has_profile true");

    auto profiles = cm.list_profiles();
    CHECK(profiles.size() >= 1, "list_profiles includes created profile");

    // -- profile switch loads profile data --
    nova::config::ConfigManager cm3;
    CHECK(cm3.init(base_dir, "default"), "init cm3 for profile test");
    cm3.set_auto_save(false);

    // Set some values in cm3
    cm3.set_int("profile_key", 200);
    cm3.save();

    // Now switch to the profile (which has value 100)
    CHECK(cm3.switch_profile("profile_test"), "switch to profile_test");
    CHECK(cm3.get_int("profile_key") == 100, "profile switch loads correct value");

    // -- auto-save: setting a value triggers save --
    nova::config::ConfigManager cm4;
    CHECK(cm4.init(base_dir, "default"), "init cm4 for auto-save test");
    cm4.set_auto_save(true);
    cm4.set_int("autosave_key", 999);

    // Verify the file was written by reading it directly.
    auto file_loaded = nova::config::load_json_file(base_dir + "default.json");
    CHECK(file_loaded.has_value(), "auto-save wrote file");
    if (file_loaded.has_value()) {
        CHECK((*file_loaded)["autosave_key"].as_int() == 999, "auto-save value correct");
    }

    // -- auto_save getter --
    CHECK(cm4.auto_save() == true, "auto_save returns true");

    // -- delete profile --
    CHECK(cm.delete_profile("profile_test"), "delete profile");
    CHECK(!cm.has_profile("profile_test"), "has_profile false after delete");

    // Cleanup
    remove_dir_recursive("nova_config_test_cm");
}

// ---------------------------------------------------------------------------
// Test runner
// ---------------------------------------------------------------------------

void runConfigTests() {
    runJsonHelperTests();
    runProfileManagerTests();
    runConfigManagerTests();
}
