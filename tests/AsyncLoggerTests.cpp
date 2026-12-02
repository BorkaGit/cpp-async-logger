#include <gtest/gtest.h>
#include "AsyncLogger.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include <stdexcept>
#include <utility>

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

    const std::string expected_line = "single_message_line";

    const auto path = std::filesystem::temp_directory_path()
              / "async_logger_single_test.log";

    std::filesystem::remove(path);
    {
        AsyncLogger logger(path);

        logger.Log(expected_line);
    }

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 1);
    EXPECT_EQ(lines[0], expected_line);
}

TEST(AsyncLoggerTests, WritesMultipleMessages)
{
    const auto path = std::filesystem::temp_directory_path()
            / "async_logger_multiple_test.log";

    std::filesystem::remove(path);

    {
        AsyncLogger logger(path);

        for (int i = 0; i < 100; ++i) {
            logger.Log("Hello world");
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
                    logger.Log("Some message from producers");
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
            logger.Log("Hello world");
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

    const std::string expected_line = "Hello world";

    for (int i = 0; i < 100; ++i) {
        logger.Log(expected_line);
    }

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 100);

    for (int i = 0; i < 100; ++i) {
        EXPECT_EQ(lines[i], expected_line);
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

    const std::string before_flush_message_sample = "Before flush";

    for (int i = 0; i < 100; ++i) {
        logger.Log(before_flush_message_sample);
    }

    logger.Flush();

    const std::string after_flush_message_sample = "After flush";

    for (int i = 0; i < 100; ++i) {
        logger.Log(after_flush_message_sample);
    }

    logger.Flush();

    const std::vector<std::string> lines = ReadLines(path);

    ASSERT_EQ(lines.size(), 200);

    for (int i = 0; i < 100; ++i) {
        EXPECT_EQ(lines[i], before_flush_message_sample);
    }

    for (int i = 100; i < 200; ++i) {
        EXPECT_EQ(lines[i], after_flush_message_sample);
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
                logger.Log("Some message from producers");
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

    logger.Log("Some message");

    EXPECT_THROW(logger.Flush(), std::ios_base::failure);
}

TEST(AsyncLoggerTests, LogRejectsAfterFailure)
{
    constexpr auto path = "/dev/full";

    AsyncLogger logger(path);

    logger.Log("Some message");

    ASSERT_THROW(logger.Flush(), std::ios_base::failure);

    EXPECT_THROW(logger.Log("Some message"), std::ios_base::failure);
}

TEST(AsyncLoggerTests, FlushRejectsAfterFailure)
{
    constexpr auto path = "/dev/full";

    AsyncLogger logger(path);

    logger.Log("Some message");

    ASSERT_THROW(logger.Flush(), std::ios_base::failure);

    EXPECT_THROW(logger.Flush(), std::ios_base::failure);
}

TEST(AsyncLoggerTests, ConcurrentFlushOnFailure)
{
    constexpr auto path = "/dev/full";

    AsyncLogger logger(path);

    logger.Log("Some message");

    std::vector<std::thread> producers;

    for (int i = 0; i < 3; ++i) {
        producers.emplace_back([&logger]() {
            ASSERT_THROW(logger.Flush(), std::ios_base::failure);
        });
    }

    for (auto& t : producers)
        t.join();

    
}