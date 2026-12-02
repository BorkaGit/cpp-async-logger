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

class AsyncLogger {
public:
    explicit AsyncLogger(const std::filesystem::path& filename);

    ~AsyncLogger();

    void Log(std::string message);

    void Flush();

    AsyncLogger(const AsyncLogger&) = delete;
    AsyncLogger& operator=(const AsyncLogger&) = delete;

private:
    void WriterLoop();

    using LogTask = std::variant<std::string, std::promise<void>>;

    std::exception_ptr m_exception;

    std::queue<LogTask> m_logQueue;

    std::mutex m_mutex;
    std::condition_variable cv;

    bool finished = false;

    std::ofstream m_file;

    std::thread m_thread;
};
