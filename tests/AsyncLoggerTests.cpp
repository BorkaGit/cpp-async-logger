#include <gtest/gtest.h>
#include "AsyncLogger.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include <stdexcept>
#include <utility>
#include <string_view>
#include <array>
#include <ranges>
#include <barrier>
#include <regex>
#include <ctime>
#include <sstream>
#include <iomanip>
#include <unordered_set>

static std::string MakeExpectedLogLine(std::string_view level, std::string_view message) {
    std::string expected_line;
    expected_line.append(" [");
    expected_line.append(level);
    expected_line.append("] ");
    expected_line.append(message);
    return expected_line;
}

static std::vector<std::string> ReadLines(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open log file");
    }

    std::string line;
    std::vector<std::string> lines;

    while (std::getline(file, line)) {
        lines.push_back(std::move(line));
    }

    return lines;
}

TEST(AsyncLoggerTests, WritesSingleMessage) {

    constexpr auto expected_level = LogLevel::Info;
    const std::string expected_line = "single_message_line";
    const std::string expected_log_line = MakeExpectedLogLine("INFO", expected_line);

    const auto path = std::filesystem::temp_directory_path()
              / "async_logger_single_test.log";

    std::filesystem::remove(path);
    {
        AsyncLogger logger(path);

        logger.Log(expected_level, expected_line);
    }

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 1);
    EXPECT_TRUE(lines[0].ends_with(expected_log_line));
}

TEST(AsyncLoggerTests, WritesMultipleMessages)
{
    const auto path = std::filesystem::temp_directory_path()
            / "async_logger_multiple_test.log";

    std::filesystem::remove(path);

    {
        AsyncLogger logger(path);

        for (int i = 0; i < 100; ++i) {
            logger.Log(LogLevel::Info, "Hello world");
        }
    }

    const std::vector<std::string> lines = ReadLines(path);

    EXPECT_EQ(lines.size(), 100);
}

TEST(AsyncLoggerTests, ConcurrentLogging)
{
    const auto path = std::filesystem::temp_directory_path()
          / "async_logger_concurrent_test.log";

    std::filesystem::remove(path);
    {
        AsyncLogger logger(path);

        std::vector<std::thread> producers;

        for (int i = 0; i < 3; ++i) {
            producers.emplace_back([&logger]() {
                for (int j = 0; j < 100; ++j) {
                    logger.Log(LogLevel::Info, "Some message from producers");
                }
            });
        }

        for (auto& t : producers)
            t.join();
    }

    const std::vector<std::string> lines = ReadLines(path);

    EXPECT_EQ(lines.size(), 300);
}

TEST(AsyncLoggerTests, DrainsQueueOnDestruction)
{
    const auto path = std::filesystem::temp_directory_path()
         / "async_logger_drains_queue_on_destruction_test.log";

    std::filesystem::remove(path);

    {
        AsyncLogger logger(path);

        for (int i = 0; i < 10000; ++i) {
            logger.Log(LogLevel::Info, "Hello world");
        }
    }

    const std::vector<std::string> lines = ReadLines(path);

    EXPECT_EQ(lines.size(), 10000);
}

TEST(AsyncLoggerTests, FlushWritesPendingMessages)
{
    const auto path = std::filesystem::temp_directory_path()
       / "async_logger_flush_writes_pending_messages_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    constexpr auto expected_level = LogLevel::Info;
    const std::string expected_line = "Hello world";
    const std::string expected_log_line = MakeExpectedLogLine("INFO", expected_line);

    for (int i = 0; i < 100; ++i) {
        logger.Log(expected_level, expected_line);
    }

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 100);

    for (int i = 0; i < 100; ++i) {
        EXPECT_TRUE(lines[i].ends_with(expected_log_line));
    }
}

TEST(AsyncLoggerTests, FlushOnEmptyQueue)
{
    const auto path = std::filesystem::temp_directory_path()
   / "async_logger_flush_on_empty_queue_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    EXPECT_TRUE(lines.empty());
}

TEST(AsyncLoggerTests, LoggingAfterFlush)
{
    const auto path = std::filesystem::temp_directory_path()
         / "async_logger_logging_after_flush_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    constexpr auto before_flush_expected_level = LogLevel::Info;
    const std::string before_flush_message_sample = "Before flush";
    const std::string before_flush_expected_log_line = MakeExpectedLogLine("INFO", before_flush_message_sample);

    for (int i = 0; i < 100; ++i) {
        logger.Log(before_flush_expected_level, before_flush_message_sample);
    }

    logger.Flush();

    constexpr auto after_flush_expected_level = LogLevel::Info;
    const std::string after_flush_message_sample = "After flush";
    const std::string after_flush_expected_log_line = MakeExpectedLogLine("INFO", after_flush_message_sample);

    for (int i = 0; i < 100; ++i) {
        logger.Log(after_flush_expected_level, after_flush_message_sample);
    }

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 200);

    for (int i = 0; i < 100; ++i) {
        EXPECT_TRUE(lines[i].ends_with(before_flush_expected_log_line));
    }

    for (int i = 100; i < 200; ++i) {
        EXPECT_TRUE(lines[i].ends_with(after_flush_expected_log_line));
    }
}

TEST(AsyncLoggerTests, ConcurrentFlush)
{
    const auto path = std::filesystem::temp_directory_path()
            / "async_logger_concurrent_flush_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    std::vector<std::thread> producers;

    for (int i = 0; i < 3; ++i) {
        producers.emplace_back([&logger]() {
            for (int j = 0; j < 100; ++j) {
                logger.Log(LogLevel::Info, "Some message from producers");
            }
            logger.Flush();
        });
    }

    for (auto& t : producers)
        t.join();

    const std::vector<std::string> lines = ReadLines(path);

    EXPECT_EQ(lines.size(), 300);
}

TEST(AsyncLoggerTests, ThrowsOnInvalidFilePath)
{
    const auto path = std::filesystem::temp_directory_path()
            / "nonexistent_async_logger_directory"
            / "test.log";

    ASSERT_FALSE(std::filesystem::exists(path.parent_path()));

    EXPECT_THROW(AsyncLogger logger(path), std::ios_base::failure);
}

TEST(AsyncLoggerTests, FlushPropagatesWriteError)
{
    constexpr auto path = "/dev/full";

    AsyncLogger logger(path);

    logger.Log(LogLevel::Info, "Some message");

    EXPECT_THROW(logger.Flush(), std::ios_base::failure);
}

TEST(AsyncLoggerTests, LogRejectsAfterFailure)
{
    constexpr auto path = "/dev/full";

    AsyncLogger logger(path);

    logger.Log(LogLevel::Info, "Some message");

    ASSERT_THROW(logger.Flush(), std::ios_base::failure);

    EXPECT_THROW(logger.Log(LogLevel::Info,"Some message"), std::ios_base::failure);
}

TEST(AsyncLoggerTests, FlushRejectsAfterFailure)
{
    constexpr auto path = "/dev/full";

    AsyncLogger logger(path);

    logger.Log(LogLevel::Info, "Some message");

    ASSERT_THROW(logger.Flush(), std::ios_base::failure);

    EXPECT_THROW(logger.Flush(), std::ios_base::failure);
}

TEST(AsyncLoggerTests, ConcurrentFlushOnFailure)
{
    constexpr auto path = "/dev/full";

    AsyncLogger logger(path);

    logger.Log(LogLevel::Info, "Some message");

    std::vector<std::thread> producers;

    for (int i = 0; i < 3; ++i) {
        producers.emplace_back([&logger]() {
            ASSERT_THROW(logger.Flush(), std::ios_base::failure);
        });
    }

    for (auto& t : producers)
        t.join();
}

TEST(AsyncLoggerTests, DefaultLogLevelIsInfo)
{
    const auto path = std::filesystem::temp_directory_path()
              / "async_logger_default_log_level_is_info_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    EXPECT_EQ(logger.GetLogLevel(), LogLevel::Info);
}

TEST(AsyncLoggerTests, SetAndGetLogLevel)
{
    const auto path = std::filesystem::temp_directory_path()
             / "async_logger_set_and_get_log_level_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    logger.SetLogLevel(LogLevel::Debug);

    EXPECT_EQ(logger.GetLogLevel(), LogLevel::Debug);

    logger.SetLogLevel(LogLevel::Info);

    EXPECT_EQ(logger.GetLogLevel(), LogLevel::Info);

    logger.SetLogLevel(LogLevel::Warning);

    EXPECT_EQ(logger.GetLogLevel(), LogLevel::Warning);

    logger.SetLogLevel(LogLevel::Error);

    EXPECT_EQ(logger.GetLogLevel(), LogLevel::Error);

    logger.SetLogLevel(LogLevel::Critical);

    EXPECT_EQ(logger.GetLogLevel(), LogLevel::Critical);
}

TEST(AsyncLoggerTests, WritesLogLevelPrefix)
{
    const auto path = std::filesystem::temp_directory_path()
             / "async_logger_writes_log_level_prefix_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    logger.SetLogLevel(LogLevel::Debug);

    constexpr std::array<std::pair<LogLevel, std::string_view>, 5> levels{
        {
            {LogLevel::Debug, "DEBUG" },
            {LogLevel::Info, "INFO" },
            {LogLevel::Warning, "WARNING" },
            {LogLevel::Error, "ERROR" },
            {LogLevel::Critical, "CRITICAL" }
        }
    };

    const std::string example_message = "Test message";

    for (const auto &level: levels | std::views::keys) {
        logger.Log(level, example_message);
    }

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), levels.size());

    for (std::size_t i = 0; i < lines.size(); ++i) {
        EXPECT_TRUE(lines[i].ends_with(MakeExpectedLogLine(levels[i].second, example_message)));
    }
}

TEST(AsyncLoggerTests, FiltersBelowMinimumLevel)
{
    const auto path = std::filesystem::temp_directory_path()
             / "async_logger_filters_below_minimum_level_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    constexpr std::array<std::pair<LogLevel, std::string_view>, 5> levels{
        {
            {LogLevel::Debug, "DEBUG" },
            {LogLevel::Info, "INFO" },
            {LogLevel::Warning, "WARNING" },
            {LogLevel::Error, "ERROR" },
            {LogLevel::Critical, "CRITICAL" }
        }
    };

    constexpr std::size_t minimum_levels_index = 2;

    logger.SetLogLevel(levels[minimum_levels_index].first);

    const std::string example_message = "Test message";

    for (const auto &level: levels | std::views::keys) {
        logger.Log(level, example_message);
    }

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), levels.size() - minimum_levels_index);

    for (std::size_t i = 0; i < lines.size(); ++i) {
        EXPECT_TRUE(lines[i].ends_with(MakeExpectedLogLine(levels[i + minimum_levels_index].second, example_message)));
    }
}

TEST(AsyncLoggerTests, ChangingLogLevel)
{
    const auto path = std::filesystem::temp_directory_path()
             / "async_logger_changing_log_level_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    logger.SetLogLevel(LogLevel::Warning);

    const std::string example_message_first_info = "First info";

    logger.Log(LogLevel::Info, example_message_first_info);

    const std::string example_message_first_warning = "First warning";

    logger.Log(LogLevel::Warning, example_message_first_warning);

    logger.SetLogLevel(LogLevel::Debug);

    const std::string example_message_second_debug = "Second debug";

    logger.Log(LogLevel::Debug, example_message_second_debug);

    const std::string example_message_second_info = "Second info";

    logger.Log(LogLevel::Info, example_message_second_info);

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 3);

    EXPECT_TRUE(lines[0].ends_with(MakeExpectedLogLine("WARNING", example_message_first_warning)));
    EXPECT_TRUE(lines[1].ends_with(MakeExpectedLogLine("DEBUG", example_message_second_debug)));
    EXPECT_TRUE(lines[2].ends_with(MakeExpectedLogLine("INFO", example_message_second_info)));
}

TEST(AsyncLoggerTests, ConcurrentLogLevelChanges)
{
    const auto path = std::filesystem::temp_directory_path()
             / "async_logger_concurrent_log_level_changes_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    std::barrier start_barrier(4);

    std::thread level_thread([&logger, &start_barrier]() {
        start_barrier.arrive_and_wait();
        for (std::size_t i = 0; i < 1000; ++i) {
            logger.SetLogLevel(LogLevel::Debug);
            logger.SetLogLevel(LogLevel::Warning);
        }
    });

    std::vector<std::thread> producers;

    const std::string example_message_info = "Info message";
    const std::string example_message_error = "Error message";


    for (int i = 0; i < 3; ++i) {
        producers.emplace_back([&logger, &example_message_info, &example_message_error, &start_barrier]() {
            start_barrier.arrive_and_wait();
            for (std::size_t j = 0; j < 1000; ++j) {
                logger.Log(LogLevel::Info, example_message_info);
                logger.Log(LogLevel::Error, example_message_error);
            }
        });
    }

    level_thread.join();

    for (auto& producer : producers) {
        producer.join();
    }

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    std::size_t info_line_count = 0;
    std::size_t error_line_count = 0;

   const std::string expected_info_line = MakeExpectedLogLine("INFO", example_message_info);
   const std::string expected_error_line = MakeExpectedLogLine("ERROR", example_message_error);

    for (const auto& line : lines) {
        if (line.ends_with(expected_info_line)) {
            ++info_line_count;
        }
        else if (line.ends_with(expected_error_line)) {
            ++error_line_count;
        }
    }

    EXPECT_LE(info_line_count, 3000);
    EXPECT_EQ(error_line_count, 3000);
    EXPECT_EQ(lines.size(), info_line_count + error_line_count);
}

TEST(AsyncLoggerTests, FilteredLogRejectsAfterFailure)
{
    constexpr auto path = "/dev/full";

    AsyncLogger logger(path);

    logger.SetLogLevel(LogLevel::Warning);

    logger.Log(LogLevel::Error, "Error message");

    ASSERT_THROW(logger.Flush(), std::ios_base::failure);

    EXPECT_THROW(logger.Log(LogLevel::Debug, "Debug message"), std::ios_base::failure);
}

TEST(AsyncLoggerTests, WritesTimestamp)
{
    const auto path = std::filesystem::temp_directory_path()
                / "async_logger_writes_timestamp_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    logger.Log(LogLevel::Info, "Info message");

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 1);

    const std::regex pattern(R"(^\[\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}Z\])");

    EXPECT_TRUE(std::regex_search(lines[0], pattern));
}

TEST(AsyncLoggerTests, TimestampMatchesLoggingTime)
{
    const auto path = std::filesystem::temp_directory_path()
                / "async_logger_timestamp_matches_logging_time_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    const auto time_before = std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());

    logger.Log(LogLevel::Info, "Info message");

    const auto time_after = std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 1);

    const std::regex pattern(R"(^\[\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}Z\])");

    ASSERT_TRUE(std::regex_search(lines[0], pattern));

    const std::string date_time_string = lines[0].substr(1, 19);
    const std::string milliseconds_string = lines[0].substr(21, 3);

    std::istringstream date_time_stream(date_time_string);

    std::tm utc_time{};
    date_time_stream >> std::get_time(&utc_time, "%Y-%m-%d %H:%M:%S");

    ASSERT_FALSE(date_time_stream.fail());

    const int milliseconds = std::stoi(milliseconds_string);

    const std::time_t epoch_seconds  = timegm(&utc_time);

    ASSERT_NE(epoch_seconds, -1);

    const auto whole_seconds = std::chrono::system_clock::from_time_t(epoch_seconds);

    const auto logged_timestamp = whole_seconds + std::chrono::milliseconds(milliseconds);

    EXPECT_GE(logged_timestamp, time_before);
    EXPECT_LE(logged_timestamp, time_after);
}

TEST(AsyncLoggerTests, WritesProducerThreadId)
{
    const auto path = std::filesystem::temp_directory_path()
                / "async_logger_writes_producer_thread_id_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    const std::thread::id producer_thread_id = std::this_thread::get_id();

    logger.Log(LogLevel::Info, "Info message");

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 1);

    std::ostringstream stream;

    stream << "[Thread: " << producer_thread_id << ']';

    ASSERT_FALSE(stream.fail());

    EXPECT_NE(lines[0].find(stream.str()), std::string::npos);
}

TEST(AsyncLoggerTests, ConcurrentProducerThreadIds)
{
    const auto path = std::filesystem::temp_directory_path()
                / "async_logger_concurrent_producer_thread_ids_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path);

    std::vector<std::thread> producers;

    std::barrier start_barrier(3);

    std::array<std::thread::id, 3> producer_thread_ids;

    for (std::size_t i = 0; i < 3; ++i) {
        std::string example_producer_message = "Producer " + std::to_string(i);
        producers.emplace_back([&producer_thread_ids, i, &start_barrier, &logger, example_producer_message]() {
            producer_thread_ids[i] = std::this_thread::get_id();
            start_barrier.arrive_and_wait();
            for (std::size_t j = 0; j < 100; ++j) {
                logger.Log(LogLevel::Info, example_producer_message);
            }
        });
    }

    for (auto& producer : producers) {
        producer.join();
    }

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 300);

    std::array<std::size_t, 3> message_counts{};

    for (const auto& line : lines) {
        for (std::size_t i = 0; i < producer_thread_ids.size(); ++i) {
            std::ostringstream stream;
            stream << "[Thread: " << producer_thread_ids[i] << "] [INFO]" << " Producer " << i;
            if(line.ends_with(stream.str())) {
                message_counts[i]++;
                break;
            }
        }
    }

    for (std::size_t message_count : message_counts) {
        ASSERT_EQ(message_count, 100);
    }
}

TEST(AsyncLoggerTests, ThrowsOnZeroCapacity)
{
    const auto path = std::filesystem::temp_directory_path()
                / "async_logger_throws_on_zero_capacity_test.log";

    std::filesystem::remove(path);

    ASSERT_FALSE(std::filesystem::exists(path));

    ASSERT_THROW(AsyncLogger logger(path, 0), std::invalid_argument);

    EXPECT_FALSE(std::filesystem::exists(path));
}

TEST(AsyncLoggerTests, LoggingWithCapacityOne)
{
    const auto path = std::filesystem::temp_directory_path()
                / "async_logger_logging_with_capacity_one_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path, 1);

    for (std::size_t i = 0; i < 100; ++i) {
        const std::string message = "Message" + std::to_string(i);
        logger.Log(LogLevel::Info, message);
    }

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 100);

    for (std::size_t i = 0; i < lines.size(); ++i) {
        EXPECT_TRUE(lines[i].ends_with("Message" + std::to_string(i)));
    }
}

TEST(AsyncLoggerTests, ConcurrentLoggingWithSmallCapacity)
{
    const auto path = std::filesystem::temp_directory_path()
                / "async_logger_concurrent_logging_with_small_capacity_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path, 2);

    std::barrier start_barrier(3);

    std::vector<std::thread> producers;

    std::array<std::array<std::string, 100>, 3> input_messages;

    std::unordered_set<std::string> expected_messages;

    for (std::size_t i = 0; i < input_messages.size(); ++i) {
        for (std::size_t j = 0; j < input_messages[i].size(); ++j) {
            input_messages[i][j] = "Producer: " + std::to_string(i) + " Message" + std::to_string(j);
            expected_messages.insert(input_messages[i][j]);
        }
    }

    for (auto& input_message_array : input_messages) {
        producers.emplace_back([&start_barrier, &input_message_array, &logger]() {
            start_barrier.arrive_and_wait();
            for (const auto& input_message : input_message_array) {
                logger.Log(LogLevel::Info, input_message);
            }
        });
    }

    for (auto& producer : producers) {
        producer.join();
    }

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 300);

    constexpr std::string_view delimiter = "[INFO] ";

    for (const auto& line : lines) {
        std::string::size_type line_pos = line.find(delimiter);
        ASSERT_NE(line_pos, std::string::npos);
        std::string message = line.substr(line_pos + delimiter.length());
        EXPECT_EQ(expected_messages.erase(message), 1);
    }

    EXPECT_TRUE(expected_messages.empty());
}

TEST(AsyncLoggerTests, ConcurrentFlushWithSmallCapacity) {
    const auto path = std::filesystem::temp_directory_path()
                / "async_logger_concurrent_flush_with_small_capacity_test.log";

    std::filesystem::remove(path);

    AsyncLogger logger(path, 1);

    std::barrier start_barrier(3);

    std::vector<std::thread> producers;

    for (std::size_t i = 0; i < 3; ++i) {
        producers.emplace_back([&start_barrier, &logger]() {
            start_barrier.arrive_and_wait();
            for (std::size_t j = 0; j < 100; ++j) {
                logger.Log(LogLevel::Info, "Message " + std::to_string(j));
            }
            logger.Flush();
        });
    }

    for (auto& producer : producers) {
        producer.join();
    }

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 300);
}

TEST(AsyncLoggerTests, WaitingProducersRejectOnFailure)
{
    constexpr auto path = "/dev/full";

    AsyncLogger logger(path, 1);

    std::barrier start_barrier(3);

    std::vector<std::thread> producers;

    for (std::size_t i = 0; i < 3; ++i) {
        producers.emplace_back([&start_barrier, &logger]() {
            start_barrier.arrive_and_wait();
            EXPECT_THROW({
            for (std::size_t j = 0; j < 100; ++j) {
               logger.Log(LogLevel::Info, "Message " + std::to_string(j));
           }
           logger.Flush();
                }, std::ios_base::failure);
        });
    }

    for (auto& producer : producers) {
        producer.join();
    }
}