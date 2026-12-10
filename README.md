
# C++ Async Logger

[![C++ CI](https://github.com/BorkaGit/cpp-async-logger/actions/workflows/ci.yml/badge.svg)](https://github.com/BorkaGit/cpp-async-logger/actions/workflows/ci.yml)

A lightweight, thread-safe asynchronous file logging library
written in C++20.

The project demonstrates modern C++ concurrency, resource
management, bounded queues, blocking backpressure, exception
handling, automated testing, and performance benchmarking.

## Features

- Thread-safe asynchronous logging
- Multiple producers and a dedicated writer thread
- Configurable bounded queue with blocking backpressure
- Synchronous Flush() operation
- Five configurable log levels
- Thread-safe log level filtering
- UTC timestamps with millisecond precision
- Producer thread identification
- Background I/O exception propagation
- Graceful shutdown and queue draining
- GoogleTest unit and concurrency tests
- ThreadSanitizer support
- Throughput and scalability benchmarks

## Technical Stack

- C++20
- STL
- CMake
- GoogleTest
- ThreadSanitizer
- Linux / WSL2

## Architecture

```text
Producer 1 ──┐
Producer 2 ──┼──> Bounded Queue ──> Writer Thread ──> Log File
Producer N ──┘
                  Backpressure
```

The logger implements the multiple-producer,
single-consumer (MPSC) pattern.

- Producers submit messages to a mutex-protected queue.
- The writer thread processes queued tasks in FIFO order.
- Two condition variables coordinate producers and the writer.
- Producers block when the queue reaches its capacity.
- File I/O is performed outside the queue mutex.
- Flush requests use std::promise and std::future.
- Background write failures are propagated to callers.
- The destructor drains pending tasks during normal shutdown.

## Project Structure

```text
cpp-async-logger/
├── include/
│   └── AsyncLogger.hpp
├── src/
│   ├── AsyncLogger.cpp
│   └── main.cpp
├── tests/
│   └── AsyncLoggerTests.cpp
├── benchmarks/
│   └── AsyncLoggerBenchmarks.cpp
├── CMakeLists.txt
└── README.md
```

## Usage

```cpp
#include "AsyncLogger.hpp"

int main() {
    AsyncLogger logger("application.log", 1024);

    logger.SetLogLevel(LogLevel::Debug);

    logger.Log(LogLevel::Debug, "Debug information");
    logger.Log(LogLevel::Info, "Application started");
    logger.Log(LogLevel::Warning, "Unexpected input");
    logger.Log(LogLevel::Error, "Operation failed");

    logger.Flush();
}
```

### Example Output

```text
[2026-12-10 14:30:00.123Z] [Thread: 12345] [INFO] Application started
[2026-12-10 14:30:00.124Z] [Thread: 12345] [WARNING] Unexpected input
```

### Log Levels

| Level    | Priority |
|----------|----------|
| Debug    | 0        |
| Info     | 1        |
| Warning  | 2        |
| Error    | 3        |
| Critical | 4        |

The default minimum log level is Info.

### Queue Capacity and Backpressure

The default queue capacity is 1024 tasks.

When the queue is full, producer threads block until
space becomes available or the logger encounters an error.

Messages below the configured minimum log level are
filtered before waiting for queue capacity.

Both log messages and flush requests occupy queue slots.

## Build and Run

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
./build/AsyncLoggerApp
```

## Testing

The test suite includes 29 tests covering:

- Basic logging and FIFO ordering
- Concurrent logging
- Graceful shutdown
- Synchronous and concurrent flushing
- Error propagation
- Log level filtering
- Timestamps and producer thread IDs
- Bounded queue behavior
- Concurrent producers and flush requests
- Error handling under backpressure

Run the tests:

```bash
ctest --test-dir build --output-on-failure
```

### ThreadSanitizer

```bash
cmake -S . -B build-tsan \
    -DCMAKE_BUILD_TYPE=Debug \
    -DASYNC_LOGGER_ENABLE_TSAN=ON

cmake --build build-tsan -j
ctest --test-dir build-tsan --output-on-failure
```

## Performance Benchmarks

Benchmarks measure end-to-end throughput, including
message submission, formatting, file output, and Flush().

### Methodology

- Release build
- 100,000 messages per run
- 5 runs per configuration
- Arithmetic mean of throughput measurements
- std::chrono::steady_clock
- Synchronized producer start using std::barrier
- Producer thread creation excluded from measured time
- Final Flush() included in measured time

### Producer Scalability

Queue capacity: 1024 tasks.

| Producers | Throughput (messages/s) |
|----------:|------------------------:|
| 1         | 214,291                 |
| 2         | 115,662                 |
| 4         | 109,699                 |
| 8         | 109,932                 |

### Queue Capacity Impact

Producer count: 4.

| Queue Capacity | Throughput (messages/s) |
|---------------:|------------------------:|
| 1              | 46,847                  |
| 16             | 107,812                 |
| 64             | 109,082                 |
| 256            | 108,007                 |
| 1024           | 107,421                 |
| 4096           | 112,604                 |
| 16384          | 128,961                 |

### Observations

- Increasing the number of producers did not improve
  throughput in the measured workload.
- Shared mutex contention and a single writer thread
  are potential scalability bottlenecks.
- Small queue capacities may increase blocking and
  synchronization overhead.
- Increasing capacity from 1 to 16384 improved
  measured throughput by approximately 2.75x.

These results are hardware- and workload-dependent.
Further profiling is required to identify the exact
performance bottlenecks.

### Run Benchmarks

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release

cmake --build build-release \
    --target AsyncLoggerBenchmarks -j

./build-release/AsyncLoggerBenchmarks
```

## Current Limitations

- Single writer thread
- Blocking overflow policy only
- No automatic file rotation
- Queue capacity limits task count, not total memory usage
- Concurrent destruction and logging are not supported
- Flush() does not guarantee physical disk persistence
- POSIX-specific UTC timestamp formatting
- Cross-platform compatibility has not been verified

## Future Improvements

- GitHub Actions CI
- File rotation
- Configurable overflow policies
- Batch processing
- Performance profiling
- Cross-platform support

## Technical Concepts

Modern C++ · RAII · Multithreading · Producer–Consumer ·
Mutexes · Condition Variables · Atomics · Futures ·
Promises · Backpressure · Exception Safety ·
Unit Testing · Benchmarking
