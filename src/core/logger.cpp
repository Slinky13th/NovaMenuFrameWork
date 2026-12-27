#include "nova/core/logger.hpp"
#include <chrono>
#include <ctime>
#include <filesystem>
#include <iostream>

namespace nova {

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

void Logger::init(const std::string& path) {
    std::lock_guard<std::mutex> lock(mtx_);
    if (file_.is_open()) {
        file_.flush();
        file_.close();
    }
    file_.clear();

    std::filesystem::path fsPath(path);
    if (fsPath.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(fsPath.parent_path(), ec);
    }

    file_.open(path, std::ofstream::app);
    ready_ = file_.is_open() && file_.good();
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
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%H:%M:%S", &tm);
    std::string line = std::string(stamp) + '.' + std::to_string(ms.count()) +
                       " [" + levelName(level) + "] " + msg;
    std::cout << line << '\n';
    if (ready_) file_ << line << '\n';
}

void Logger::flush() {
    std::lock_guard<std::mutex> lock(mtx_);
    if (!ready_) return;
    file_.flush();
}

} // namespace nova
