#include <iostream>
#include "AsyncLogger.hpp"
#include <thread>
#include <vector>
#include <fstream>

static void PrintStreamState(const std::ofstream& file)
{
    std::cout << std::boolalpha;
    std::cout << "good: " << file.good() << '\n';
    std::cout << "fail: " << file.fail() << '\n';
    std::cout << "bad: " << file.bad() << '\n';
    std::cout << "--------------\n";
}

int main() {

    std::ofstream file("/dev/full");

    file.exceptions(std::ios::badbit | std::ios::failbit);

    std::cout << "After opening: \n";
    PrintStreamState(file);

    file << "Hello world";

    std::cout << "After writing:\n";
    PrintStreamState(file);

    try {
        file.flush();
    }
    catch (const std::ios_base::failure& e) {
        std::cerr << "Exception caught: " << e.what() << '\n';
    }

    std::cout << "After flushing:\n";
    PrintStreamState(file);

    return 0;
}
