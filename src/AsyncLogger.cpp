#include "AsyncLogger.hpp"

#include <stdexcept>
#include <utility>

AsyncLogger::AsyncLogger(const std::filesystem::path& filename) {
    m_file.exceptions(std::ios::badbit | std::ios::failbit);
    m_file.open(filename, std::ios::app);


    m_thread = std::thread(&AsyncLogger::WriterLoop, this);
}

AsyncLogger::~AsyncLogger() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        finished = true;
    }

    cv.notify_one();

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
        std::lock_guard<std::mutex> lock(m_mutex);

        if (m_exception) {
            std::rethrow_exception(m_exception);
        }

        if (finished) {
            throw std::runtime_error("Logger is finished");
        }

        if (level < GetLogLevel()) {
            return;
        }

        m_logQueue.emplace(LogMessage{level, std::move(message)});
    }

    cv.notify_one();
}

void AsyncLogger::Flush() {
    std::promise<void> promise;

    std::future<void> future = promise.get_future();

    {
        std::lock_guard<std::mutex> lock(m_mutex);

        if (m_exception) {
            std::rethrow_exception(m_exception);
        }

        if (finished) {
            throw std::runtime_error("Logger is finished");
        }

        m_logQueue.emplace(std::move(promise));
    }

    cv.notify_one();
    future.get();
}

void AsyncLogger::WriterLoop() {
    while (true) {
        std::unique_lock<std::mutex> lock(m_mutex);

        cv.wait(lock, [&]() {
            return !m_logQueue.empty() || finished;
        });

        if (m_logQueue.empty()) {
            return;
        }

        LogTask log_task = std::move(m_logQueue.front());
        m_logQueue.pop();

        lock.unlock();

        try {
            if (std::holds_alternative<LogMessage>(log_task)) {
                const LogMessage& logMessage = std::get<LogMessage>(log_task);
                m_file << "[" <<  LogLevelToString(logMessage.level) << "]" << " " << logMessage.message  << '\n';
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