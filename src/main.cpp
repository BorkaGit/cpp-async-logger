#include <iostream>
#include "AsyncLogger.hpp"
#include <thread>
#include <vector>
#include <fstream>
#include <chrono>
#include <ctime>

static void PrintStreamState(const std::ofstream& file)
{
    std::cout << std::boolalpha;
    std::cout << "good: " << file.good() << '\n';
    std::cout << "fail: " << file.fail() << '\n';
    std::cout << "bad: " << file.bad() << '\n';
    std::cout << "--------------\n";
}

int main() {
    const std::chrono::time_point time = std::chrono::system_clock::now();

    const auto seconds = std::chrono::floor<std::chrono::seconds>(time);

    const std::time_t time_t = std::chrono::system_clock::to_time_t(seconds);

    const std::tm* gmtime = std::gmtime(&time_t);

   const auto remainder = time - seconds;

    const auto remainder_ms = std::chrono::floor<std::chrono::milliseconds>(remainder);

    if (gmtime) {
        std::cout << std::put_time(gmtime,"%Y-%m-%d %H:%M:%S") << '.' << std::setfill('0') << std::setw(3) << remainder_ms.count() << '\n' ;
    }

    return 0;
}
