#include <exception>
#include <iostream>

#include "cli.hpp"

/**
 * @brief Console application entry point.
 *
 * @param argc Number of command-line arguments.
 * @param argv Command-line argument values.
 * @return Exit code: 0 on success, 1 on unhandled error.
 */
int main(int argc, char* argv[]) {
    try {
        return qrgen::runCli(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
