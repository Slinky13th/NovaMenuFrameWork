// tests/logger_tests.cpp
//
// Unit tests for the Logger in nova/core/logger.cpp.
// Lightweight assertion harness, standard C++17, no external libraries.
//
// The Logger is a process-wide singleton that appends to a configured file
// (and always to stdout). Output lines carry a timestamp, so assertions are
// based on unique message markers rather than on line formatting.

#include "test_harness.hpp"

#include "nova/core/logger.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

namespace {

// --- helpers ---------------------------------------------------------------

std::string read_file(const std::string& path) {
    std::ifstream in(path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

size_t count_occurrences(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return 0;
    size_t count = 0;
    size_t pos = haystack.find(needle);
    while (pos != std::string::npos) {
        ++count;
        pos = haystack.find(needle, pos + needle.size());
    }
    return count;
}

// Unique scratch log file so repeated runs don't cross-contaminate
// (init opens in append mode).
//
// IMPORTANT: Logger is a process-wide singleton and has no close(). Its
// stream stays open for the lifetime of the process, so the scratch file
// must be removed only *before* the first init() in this run, and never
// while the logger holds it open (removing an open file leaves the logger
// writing to the deleted inode, so the path would appear empty). Each test
// therefore asserts against its own unique markers, which stay
// distinguishable within one run.
const std::string kLogPath = "/tmp/opencode/nova_logger_tests.log";

void remove_log_file() {
    std::remove(kLogPath.c_str());
}

// 1. Singleton access: instance() must return the same object every time.
void test_singleton_access() {
    remove_log_file();
    nova::Logger& a = nova::Logger::instance();
    nova::Logger& b = nova::Logger::instance();
    CHECK(&a == &b);

    // Re-init must not change the object identity.
    a.init(kLogPath);
    CHECK(&nova::Logger::instance() == &a);
}

// 2. Initialization: after init(), log output appears in the configured file.
void test_init_writes_to_configured_output() {
    nova::Logger::instance().init(kLogPath);
    nova::Logger::instance().info("LOGGER_INIT_MARKER_001");
    nova::Logger::instance().flush();

    const std::string content = read_file(kLogPath);
    CHECK(!content.empty());
    CHECK(content.find("LOGGER_INIT_MARKER_001") != std::string::npos);
}

// 3. Every supported severity level is logged.
void test_each_severity_level() {
    nova::Logger& log = nova::Logger::instance();
    log.setLevel(nova::LogLevel::Debug);  // make sure nothing is filtered
    log.init(kLogPath);

    log.debug("LOGGER_LEVEL_MARKER_DEBUG");
    log.info("LOGGER_LEVEL_MARKER_INFO");
    log.warn("LOGGER_LEVEL_MARKER_WARN");
    log.error("LOGGER_LEVEL_MARKER_ERROR");
    log.flush();

    const std::string content = read_file(kLogPath);
    CHECK(content.find("LOGGER_LEVEL_MARKER_DEBUG") != std::string::npos);
    CHECK(content.find("LOGGER_LEVEL_MARKER_INFO") != std::string::npos);
    CHECK(content.find("LOGGER_LEVEL_MARKER_WARN") != std::string::npos);
    CHECK(content.find("LOGGER_LEVEL_MARKER_ERROR") != std::string::npos);
}

// 4. Repeated logging: every call appends its own line.
void test_repeated_logging() {
    nova::Logger& log = nova::Logger::instance();
    log.setLevel(nova::LogLevel::Debug);
    log.init(kLogPath);

    const char* marker = "LOGGER_REPEAT_MARKER_777";
    for (int i = 0; i < 5; ++i) {
        log.log(nova::LogLevel::Info, marker);
    }
    log.flush();
    CHECK(count_occurrences(read_file(kLogPath), marker) == 5);

    // Appending across multiple log() calls keeps earlier entries intact.
    log.log(nova::LogLevel::Info, "LOGGER_REPEAT_MARKER_LATER");
    log.flush();
    const std::string content = read_file(kLogPath);
    CHECK(count_occurrences(content, marker) == 5);
    CHECK(content.find("LOGGER_REPEAT_MARKER_LATER") != std::string::npos);
}

// 5. Empty message: supported (no crash); a subsequent log still works.
void test_empty_message() {
    nova::Logger& log = nova::Logger::instance();
    log.setLevel(nova::LogLevel::Debug);
    log.init(kLogPath);

    log.log(nova::LogLevel::Info, "");   // must not crash or throw
    log.error("LOGGER_AFTER_EMPTY_MARKER");
    log.flush();

    const std::string content = read_file(kLogPath);
    CHECK(!content.empty());
    CHECK(content.find("LOGGER_AFTER_EMPTY_MARKER") != std::string::npos);
}

// 6. Level filtering: setLevel() suppresses severities below the threshold.
void test_level_filtering() {
    nova::Logger& log = nova::Logger::instance();
    log.init(kLogPath);

    log.setLevel(nova::LogLevel::Error);
    log.debug("LOGGER_FILTER_DEBUG_SUPPRESSED");
    log.warn("LOGGER_FILTER_WARN_SUPPRESSED");
    log.error("LOGGER_FILTER_ERROR_PASSED");
    log.flush();

    const std::string content = read_file(kLogPath);
    CHECK(content.find("LOGGER_FILTER_DEBUG_SUPPRESSED") == std::string::npos);
    CHECK(content.find("LOGGER_FILTER_WARN_SUPPRESSED") == std::string::npos);
    CHECK(content.find("LOGGER_FILTER_ERROR_PASSED") != std::string::npos);

    // Lowering the threshold lets the suppressed levels through again.
    log.setLevel(nova::LogLevel::Debug);
    log.debug("LOGGER_FILTER_DEBUG_PASSED_NOW");
    log.flush();
    CHECK(read_file(kLogPath).find("LOGGER_FILTER_DEBUG_PASSED_NOW") != std::string::npos);
}

} // namespace

void runLoggerTests() {
    test_singleton_access();
    test_init_writes_to_configured_output();
    test_each_severity_level();
    test_repeated_logging();
    test_empty_message();
    test_level_filtering();
    remove_log_file();  // clean up scratch file
}
