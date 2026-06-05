#pragma once

namespace qrgen {

/**
 * @brief Runs the console application.
 *
 * @param argc Number of command-line arguments passed from main().
 * @param argv Command-line argument values passed from main().
 * @return Process exit code: 0 on success, non-zero on error.
 */
int runCli(int argc, char* argv[]);

}  // namespace qrgen
