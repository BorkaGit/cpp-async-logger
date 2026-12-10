cmake_minimum_required(VERSION 3.16)
project(cpp_async_logger LANGUAGES CXX)

option(ASYNC_LOGGER_ENABLE_TSAN "Enable ThreadSanitizer" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

#Thread support
find_package(Threads REQUIRED)

#Static Library
add_library(AsyncLoggerLib STATIC
        src/AsyncLogger.cpp
)

target_include_directories(AsyncLoggerLib PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(AsyncLoggerLib PUBLIC
        Threads::Threads
)

#Benchmarks
add_executable(AsyncLoggerBenchmarks
        benchmarks/AsyncLoggerBenchmarks.cpp
)

target_link_libraries(AsyncLoggerBenchmarks PRIVATE
    AsyncLoggerLib
)

#Example application
add_executable(AsyncLoggerApp
        src/main.cpp
)

target_link_libraries(AsyncLoggerApp PRIVATE
    AsyncLoggerLib
)

#GoogleTest
include(FetchContent)

FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.18.0
        GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(googletest)

#Testing
enable_testing()

add_executable(AsyncLoggerTests
        tests/AsyncLoggerTests.cpp
)

target_link_libraries(AsyncLoggerTests PRIVATE
    AsyncLoggerLib
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(AsyncLoggerTests
    PROPERTIES
        TIMEOUT 10
)

if (ASYNC_LOGGER_ENABLE_TSAN)
    target_compile_options(AsyncLoggerTests PRIVATE
    -fsanitize=thread
    -fno-omit-frame-pointer
    -g
    -O1
    )

    target_compile_options(AsyncLoggerLib PRIVATE
    -fsanitize=thread
    -fno-omit-frame-pointer
    -g
    -O1
    )

    target_link_options(AsyncLoggerApp PRIVATE
    -fsanitize=thread
    )

    target_link_options(AsyncLoggerTests PRIVATE
    -fsanitize=thread
    )

    target_link_options(AsyncLoggerBenchmarks PRIVATE
    -fsanitize=thread
    )

endif()