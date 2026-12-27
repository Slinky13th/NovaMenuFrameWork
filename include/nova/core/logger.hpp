#pragma once
#include <fstream>
#include <mutex>
#include <string>

namespace nova {

enum class LogLevel { Debug, Info, Warn, Error };

class Logger {
public:
    static Logger& instance();
    void init(const std::string& path);
    void log(LogLevel level, const std::string& msg);
    void debug(const std::string& m) { log(LogLevel::Debug, m); }
    void info(const std::string& m)  { log(LogLevel::Info, m); }
    void warn(const std::string& m)  { log(LogLevel::Warn, m); }
    void error(const std::string& m) { log(LogLevel::Error, m); }
    void setLevel(LogLevel level) { minLevel_ = level; }
    void flush();

private:
    Logger() = default;
    std::string levelName(LogLevel l) const;
    std::ofstream file_;
    std::mutex mtx_;
    LogLevel minLevel_{LogLevel::Debug};
    bool ready_{false};
};

} // namespace nova
