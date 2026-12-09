#include "AsyncLogger.hpp"

#include <stdexcept>
#include <utility>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace {
    std::string FormatTimestamp(const std::chrono::system_clock::time_point timestamp) {

        const auto whole_seconds = std::chrono::floor<std::chrono::seconds>(timestamp);

        const std::time_t epoch_seconds = std::chrono::system_clock::to_time_t(whole_seconds);

        std::tm utc_time{};
        const std::tm* result = gmtime_r(&epoch_seconds,&utc_time);

        if (!result) {
            throw std::runtime_error("Failed to format timestamp");
        }

        const auto fractional_duration = timestamp - whole_seconds;

        const auto milliseconds = std::chrono::floor<std::chrono::milliseconds>(fractional_duration);

        std::ostringstream stream;
        stream << std::put_time(result,"%Y-%m-%d %H:%M:%S") << '.' << std::setfill('0') << std::setw(3) << milliseconds.count() << 'Z';
        return stream.str();
    }
}

AsyncLogger::AsyncLogger(const std::filesystem::path& filename, const std::size_t capacity) : m_capacity(capacity) {
    if (capacity == 0) {
        throw std::invalid_argument("Capacity must be greater than zero");
    }
    m_file.exceptions(std::ios::badbit | std::ios::failbit);
    m_file.open(filename, std::ios::app);


    m_thread = std::thread(&AsyncLogger::WriterLoop, this);
}

AsyncLogger::~AsyncLogger() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        finished = true;
    }

    m_notEmpty.notify_one();

    m_thread.join();
}

void AsyncLogger::SetLogLevel(const LogLevel level) {
    m_minimumLevel.store(level, std::memory_order_relaxed);
}

LogLevel AsyncLogger::GetLogLevel() const {
    return m_minimumLevel.load(std::memory_order_relaxed);
}

void AsyncLogger::Log(LogLevel level, std::string message) {
    {
        std::unique_lock<std::mutex> lock(m_mutex);

        if (m_exception) {
            std::rethrow_exception(m_exception);
        }

        if (finished) {
            throw std::runtime_error("Logger is finished");
        }

        if (level < GetLogLevel()) {
            return;
        }

        m_notFull.wait(lock, [&]() {
           return m_logQueue.size() < m_capacity || finished || m_exception;
       });

        if (m_exception) {
            std::rethrow_exception(m_exception);
        }

        if (finished) {
            throw std::runtime_error("Logger is finished");
        }

        try {
            m_logQueue.emplace(LogMessage{.level = level, .message = std::move(message), .timestamp = std::chrono::system_clock::now(), .threadId = std::this_thread::get_id()});
        }
        catch (...) {

            lock.unlock();

            m_notFull.notify_one();

            throw;
        }
    }

    m_notEmpty.notify_one();
}

void AsyncLogger::Flush() {
    std::promise<void> promise;

    std::future<void> future = promise.get_future();

    {
        std::unique_lock<std::mutex> lock(m_mutex);

        m_notFull.wait(lock, [&]() {
           return m_logQueue.size() < m_capacity || finished || m_exception;
       });

        if (m_exception) {
            std::rethrow_exception(m_exception);
        }

        if (finished) {
            throw std::runtime_error("Logger is finished");
        }

        try {
            m_logQueue.emplace(std::move(promise));
        }
        catch (...) {

            lock.unlock();

            m_notFull.notify_one();

            throw;
        }
    }

    m_notEmpty.notify_one();
    future.get();
}

void AsyncLogger::WriterLoop() {
    while (true) {
        std::unique_lock<std::mutex> lock(m_mutex);

        m_notEmpty.wait(lock, [&]() {
            return !m_logQueue.empty() || finished;
        });

        if (m_logQueue.empty()) {
            return;
        }

        LogTask log_task = std::move(m_logQueue.front());
        m_logQueue.pop();

        lock.unlock();

        m_notFull.notify_one();

        try {
            if (std::holds_alternative<LogMessage>(log_task)) {
                const LogMessage& logMessage = std::get<LogMessage>(log_task);
                m_file << '[' << FormatTimestamp(logMessage.timestamp) << "] "
                "[" << "Thread: " << logMessage.threadId << "] "
                "[" <<  LogLevelToString(logMessage.level) << "] " << logMessage.message  << '\n';
            }
            else if (std::holds_alternative<std::promise<void>>(log_task)) {

                m_file.flush();

                std::get<std::promise<void>>(log_task).set_value();
            }
        }
        catch (...) {
            lock.lock();
            m_exception = std::current_exception();

            if (std::holds_alternative<std::promise<void>>(log_task)) {
                std::get<std::promise<void>>(log_task).set_exception(m_exception);
            }

            std::queue<LogTask> temp_queue;
            m_logQueue.swap(temp_queue);

            finished = true;

            lock.unlock();

            m_notFull.notify_all();

            while (!temp_queue.empty()) {
                if (std::holds_alternative<std::promise<void>>(temp_queue.front())) {
                    std::get<std::promise<void>>(temp_queue.front()).set_exception(m_exception);
                }
                temp_queue.pop();
            }

            return;
        }
    }
}