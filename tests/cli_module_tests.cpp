#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "cli.hpp"
#include "test_framework.hpp"

namespace {

int runCliWith(std::vector<std::string> arguments) {
    std::vector<char*> rawArguments;
    rawArguments.reserve(arguments.size());
    for (auto& argument : arguments) {
        rawArguments.push_back(argument.data());
    }
    return qrgen::runCli(static_cast<int>(rawArguments.size()), rawArguments.data());
}

std::vector<std::uint8_t> readFileBytes(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(input)),
                                     std::istreambuf_iterator<char>());
}

void testRunCliHelp() {
    testfw::expectEqual(0, runCliWith({"qrgen", "--help"}),
                        "runCli shows help successfully");
}

void testRunCliCreatesBmp() {
    const auto path = std::filesystem::temp_directory_path() / "qrgen_cli_test.bmp";
    std::filesystem::remove(path);

    const int exitCode =
        runCliWith({"qrgen", "--text", "HELLO-123", "--output",
                    path.generic_string(), "--ecc", "high", "--encoding",
                    "alphanumeric", "--version", "3", "--mask", "2"});

    testfw::expectEqual(0, exitCode,
                        "runCli creates BMP from command-line text");
    testfw::expectTrue(std::filesystem::exists(path),
                       "runCli writes the output file");

    const auto bytes = readFileBytes(path);
    testfw::expectTrue(bytes.size() > 54,
                       "runCli writes non-empty BMP data");
    testfw::expectEqual(static_cast<std::uint8_t>('B'), bytes.at(0),
                        "runCli writes the first BMP signature byte");
    testfw::expectEqual(static_cast<std::uint8_t>('M'), bytes.at(1),
                        "runCli writes the second BMP signature byte");

    std::filesystem::remove(path);
}

void testRunCliCreatesBmpFromInputFile() {
    const auto inputPath =
        std::filesystem::temp_directory_path() / "qrgen_cli_input.txt";
    const auto outputPath =
        std::filesystem::temp_directory_path() / "qrgen_cli_input_test.bmp";

    std::filesystem::remove(inputPath);
    std::filesystem::remove(outputPath);

    std::ofstream input(inputPath, std::ios::binary);
    input << "HELLO-FILE";
    input.close();

    const int exitCode =
        runCliWith({"qrgen", "--input", inputPath.generic_string(), "--output",
                    outputPath.generic_string(), "--encoding", "alphanumeric"});

    testfw::expectEqual(0, exitCode, "runCli creates BMP from an input file");
    testfw::expectTrue(std::filesystem::exists(outputPath),
                       "runCli writes BMP output for file input");

    const auto bytes = readFileBytes(outputPath);
    testfw::expectTrue(bytes.size() > 54,
                       "runCli writes non-empty BMP data from file input");

    std::filesystem::remove(inputPath);
    std::filesystem::remove(outputPath);
}

void testRunCliRejectsInvalidArguments() {
    testfw::expectThrows<std::invalid_argument>(
        [] { runCliWith({"qrgen"}); }, "runCli rejects missing input");

    testfw::expectThrows<std::invalid_argument>(
        [] { runCliWith({"qrgen", "--unknown"}); },
        "runCli rejects an unknown option");

    testfw::expectThrows<std::invalid_argument>(
        [] { runCliWith({"qrgen", "--text"}); },
        "runCli rejects an option without a value");

    testfw::expectThrows<std::invalid_argument>(
        [] { runCliWith({"qrgen", "--text", "", "--output", "qr.bmp"}); },
        "runCli rejects empty text");
}

void testRunCliRejectsInvalidInputSources() {
    testfw::expectThrows<std::invalid_argument>(
        [] { runCliWith({"qrgen", "--text", "data", "--input", "input.txt"}); },
        "runCli rejects text and file input used together");

    testfw::expectThrows<std::runtime_error>(
        [] { runCliWith({"qrgen", "--input", "missing-input-file.txt"}); },
        "runCli reports a missing input file");
}

void testRunCliRejectsInvalidOptionValues() {
    testfw::expectThrows<std::invalid_argument>(
        [] { runCliWith({"qrgen", "--text", "data", "--version", "abc"}); },
        "runCli rejects a non-integer version");

    testfw::expectThrows<std::invalid_argument>(
        [] { runCliWith({"qrgen", "--text", "data", "--ecc", "maximum"}); },
        "runCli rejects an unknown error correction level");

    testfw::expectThrows<std::invalid_argument>(
        [] { runCliWith({"qrgen", "--text", "data", "--encoding", "utf8"}); },
        "runCli rejects an unknown encoding mode");

    testfw::expectThrows<std::invalid_argument>(
        [] { runCliWith({"qrgen", "--text", "data", "--mask", "9"}); },
        "runCli rejects a mask outside the allowed range");

    testfw::expectThrows<std::invalid_argument>(
        [] { runCliWith({"qrgen", "--text", "data", "--scale", "0"}); },
        "runCli rejects an invalid BMP scale");
}

}  // namespace

void runCliModuleTests() {
    testRunCliHelp();
    testRunCliCreatesBmp();
    testRunCliCreatesBmpFromInputFile();
    testRunCliRejectsInvalidArguments();
    testRunCliRejectsInvalidInputSources();
    testRunCliRejectsInvalidOptionValues();
}
