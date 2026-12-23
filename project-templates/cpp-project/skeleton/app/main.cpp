// Command-line entry point. Usage: program [name]
#include "greeting.hpp"

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string_view>

int main(int argc, char **argv) {
    try {
        const std::string_view name = argc > 1 ? argv[1] : "";
        std::cout << greeting::greet(name) << '\n' << std::flush;
        return std::cout.good() ? EXIT_SUCCESS : EXIT_FAILURE;
    } catch (const std::exception &error) {
        std::fputs(error.what(), stderr);
        return EXIT_FAILURE;
    }
}
