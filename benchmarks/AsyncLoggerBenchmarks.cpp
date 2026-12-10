#include <barrier>
#include <iostream>

#include "AsyncLogger.hpp"

[[nodiscard]] static double calculate_throughput(const std::size_t producer_count, const std::size_t message_count, const std::size_t capacity) {

    if (producer_count == 0) {
        throw std::invalid_argument("producer_count must be greater than 0");
    }

    const auto path = std::filesystem::temp_directory_path()
             / "async_logger_benchmarks_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path, capacity);

    std::barrier start_barriers(static_cast<std::ptrdiff_t>(producer_count + 1));

    std::vector<std::thread> producer_threads;
    producer_threads.reserve(producer_count);

    const auto messages_per_producer = message_count / producer_count;
    const auto remainder = message_count % producer_count;

    for (std::size_t i = 0; i < producer_count; ++i) {
        auto messages_per_current_producer = messages_per_producer;
        if (i < remainder) {
            ++messages_per_current_producer;
        }
        producer_threads.emplace_back([&logger, messages_per_current_producer, &start_barriers]() {
            start_barriers.arrive_and_wait();
            for (std::size_t j = 0; j < messages_per_current_producer; ++j) {
                logger.Log("Hello World");
            }
        });
    }

    const auto start = std::chrono::steady_clock::now();
    start_barriers.arrive_and_wait();

    for (auto& producer_thread : producer_threads) {
        producer_thread.join();
    }

    logger.Flush();

    const auto end = std::chrono::steady_clock::now();

    const std::chrono::duration<double> duration = end - start;

    return static_cast<double>(message_count) / duration.count();
}

[[nodiscard]] static double get_average(const std::size_t iterations, const std::size_t producer_count, const std::size_t message_count, const std::size_t capacity) {
    double average = 0.0;
    for (std::size_t i = 0; i < iterations; ++i) {
        average += calculate_throughput(producer_count, message_count, capacity);
    }
    return average / static_cast<double>(iterations);
}

int main () {

    std::cout << "Capacity 1 average: " << get_average(5, 4, 100000, 1) << '\n';

    std::cout << "Capacity 16 average: " << get_average(5, 4, 100000, 16) << '\n';

    std::cout << "Capacity 64 average: " << get_average(5, 4, 100000, 64) << '\n';

    std::cout << "Capacity 256 average: " << get_average(5, 4, 100000, 256) << '\n';

    std::cout << "Capacity 1024 average: " << get_average(5, 4, 100000, 1024) << '\n';

    std::cout << "Capacity 4096 average: " << get_average(5, 4, 100000, 4096) << '\n';

    std::cout << "Capacity 16384 average: " << get_average(5, 4, 100000, 16384) << '\n';

    return 0;
}
