#pragma once

#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <future>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <variant>
#include <atomic>
#include <string_view>
#include <exception>
#include <chrono>
#include <cstddef>

enum class LogLevel {
    Debug,
    Info,
    Warning,
    Error,
    Critical
};

struct LogMessage {
    LogLevel level;
    std::string message;
    std::chrono::system_clock::time_point timestamp;
    std::thread::id threadId;
};

constexpr std::string_view LogLevelToString(const LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Debug:
            return "DEBUG";

        case LogLevel::Info:
            return "INFO";

        case LogLevel::Warning:
            return "WARNING";

        case LogLevel::Error:
            return "ERROR";

        case LogLevel::Critical:
            return "CRITICAL";
    }

    return "UNKNOWN";
}

class AsyncLogger {
public:
    explicit AsyncLogger(const std::filesystem::path& filename, std::size_t capacity = 1024);

    ~AsyncLogger();

    void Log(std::string message, LogLevel level = LogLevel::Info);

    void SetLogLevel(LogLevel level);

    LogLevel GetLogLevel() const;

    void Flush();

    AsyncLogger(const AsyncLogger&) = delete;
    AsyncLogger& operator=(const AsyncLogger&) = delete;

private:
    void WriterLoop();

    using LogTask = std::variant<LogMessage, std::promise<void>>;

    std::atomic<LogLevel> m_minimumLevel{LogLevel::Info};

    std::exception_ptr m_exception;

    const std::size_t m_capacity;

    std::queue<LogTask> m_logQueue;

    std::mutex m_mutex;
    std::condition_variable m_notEmpty;
    std::condition_variable m_notFull;

    bool finished = false;

    std::ofstream m_file;

    std::thread m_thread;
};
