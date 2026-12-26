#include "nova/core/logger.hpp"
#include <chrono>
#include <ctime>
#include <iostream>

namespace nova {

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

void Logger::init(const std::string& path) {
    std::lock_guard<std::mutex> lock(mtx_);
    file_.open(path, std::ofstream::app);
    ready_ = file_.is_open();
}

std::string Logger::levelName(LogLevel l) const {
    switch (l) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "?";
}

void Logger::log(LogLevel level, const std::string& msg) {
    if (level < minLevel_) return;
    std::lock_guard<std::mutex> lock(mtx_);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::system_clock::now().time_since_epoch()) % 1000;
    std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tm{};
    localtime_r(&t, &tm);
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%H:%M:%S", &tm);
    std::string line = std::string(stamp) + '.' + std::to_string(ms.count()) +
                       " [" + levelName(level) + "] " + msg;
    std::cout << line << '\n';
    if (ready_) file_ << line << '\n';
}

} // namespace nova
