#include "cli.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "bmp_writer.hpp"
#include "qr_generator.hpp"

namespace qrgen {
namespace {

/**
 * @brief Stores parameters parsed from the command line.
 */
struct CliOptions {
    /** Text passed through the --text option. */
    std::string text;

    /** Input file path passed through the --input option. */
    std::filesystem::path inputPath;

    /** Output BMP file path. */
    std::filesystem::path outputPath{"qr.bmp"};

    /** QR code generation settings. */
    QrOptions qr;

    /** BMP file saving settings. */
    BmpOptions bmp;

    /** Whether the user passed text through the command line. */
    bool hasText = false;

    /** Whether the user passed an input file path. */
    bool hasInputPath = false;

    /** Whether help was requested. */
    bool showHelp = false;
};

/**
 * @brief Prints command-line argument help.
 */
void printHelp() {
    std::cout
        << "Usage:\n"
        << "  qrgen --text <data> --output <file.bmp> [options]\n"
        << "  qrgen --input <file.txt> --output <file.bmp> [options]\n\n"
        << "Options:\n"
        << "  --ecc <low|medium|quartile|high>\n"
        << "  --encoding <auto|numeric|alphanumeric|byte>\n"
        << "  --version <1..40>\n"
        << "  --min-version <1..40>\n"
        << "  --max-version <1..40>\n"
        << "  --mask <auto|0..7>\n"
        << "  --no-boost-ecc\n"
        << "  --scale <positive integer>\n"
        << "  --border <non-negative integer>\n"
        << "  --help\n";
}

/**
 * @brief Returns the value following a command-line option.
 *
 * @param argc Number of command-line arguments.
 * @param argv Command-line argument values.
 * @param index Current option index; advanced to the value index.
 * @param optionName Option name that requires a value.
 * @return String option value.
 * @throws std::invalid_argument If the value is missing.
 */
std::string requireValue(int argc, char* argv[], int& index,
                         const std::string& optionName) {
    if (index + 1 >= argc) {
        throw std::invalid_argument("Missing value for option " +
                                    optionName);
    }
    ++index;
    return argv[index];
}

/**
 * @brief Converts a command-line option value to an integer.
 *
 * @param value String option value.
 * @param optionName Option name that owns the value.
 * @return Parsed integer.
 * @throws std::invalid_argument If the string is not an integer.
 */
int parseInteger(const std::string& value, const std::string& optionName) {
    try {
        std::size_t parsed = 0;
        const int result = std::stoi(value, &parsed);
        if (parsed != value.size()) {
            throw std::invalid_argument("trailing characters");
        }
        return result;
    } catch (const std::exception&) {
        throw std::invalid_argument("Invalid integer for option " +
                                    optionName + ": " + value);
    }
}

/**
 * @brief Converts a command-line mask value to the internal mask setting.
 *
 * @param value String option value.
 * @param optionName Option name that owns the value.
 * @return AutomaticMask for auto, or a fixed mask value.
 * @throws std::invalid_argument If the value is not auto or an integer.
 */
int parseMask(const std::string& value, const std::string& optionName) {
    if (value == "auto") {
        return AutomaticMask;
    }
    return parseInteger(value, optionName);
}

/**
 * @brief Reads input data from a file.
 *
 * @param path Input file path.
 * @return File contents.
 * @throws std::runtime_error If the file cannot be opened or read.
 */
std::string readInputFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("Failed to open input file: " +
                                 path.generic_string());
    }

    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (!input.good() && !input.eof()) {
        throw std::runtime_error("Failed to read input file: " +
                                 path.generic_string());
    }
    return buffer.str();
}

/**
 * @brief Parses command-line arguments into a settings structure.
 *
 * @param argc Number of command-line arguments.
 * @param argv Command-line argument values.
 * @return Settings parsed from the command line.
 * @throws std::invalid_argument If the arguments are invalid.
 */
CliOptions parseArguments(int argc, char* argv[]) {
    CliOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            options.showHelp = true;
        } else if (arg == "--text") {
            options.text = requireValue(argc, argv, i, arg);
            options.hasText = true;
        } else if (arg == "--input") {
            options.inputPath = requireValue(argc, argv, i, arg);
            options.hasInputPath = true;
        } else if (arg == "--output") {
            options.outputPath = requireValue(argc, argv, i, arg);
        } else if (arg == "--ecc") {
            options.qr.errorCorrection =
                parseErrorCorrectionLevel(requireValue(argc, argv, i, arg));
        } else if (arg == "--encoding") {
            options.qr.encodingMode =
                parseEncodingMode(requireValue(argc, argv, i, arg));
        } else if (arg == "--version") {
            const int version =
                parseInteger(requireValue(argc, argv, i, arg), arg);
            options.qr.minVersion = version;
            options.qr.maxVersion = version;
        } else if (arg == "--min-version") {
            options.qr.minVersion =
                parseInteger(requireValue(argc, argv, i, arg), arg);
        } else if (arg == "--max-version") {
            options.qr.maxVersion =
                parseInteger(requireValue(argc, argv, i, arg), arg);
        } else if (arg == "--mask") {
            const std::string value = requireValue(argc, argv, i, arg);
            options.qr.mask = parseMask(value, arg);
        } else if (arg == "--no-boost-ecc") {
            options.qr.boostErrorCorrection = false;
        } else if (arg == "--scale") {
            options.bmp.scale =
                parseInteger(requireValue(argc, argv, i, arg), arg);
        } else if (arg == "--border") {
            options.bmp.border =
                parseInteger(requireValue(argc, argv, i, arg), arg);
        } else {
            throw std::invalid_argument("Unknown option: " + arg);
        }
    }
    return options;
}

/**
 * @brief Resolves final input data from text or an input file.
 *
 * @param options Command-line options.
 * @return Data to encode into a QR code.
 * @throws std::invalid_argument If the data source is missing or ambiguous.
 * @throws std::runtime_error If the input file cannot be read.
 */
std::string resolveInput(const CliOptions& options) {
    if (options.hasText && options.hasInputPath) {
        throw std::invalid_argument(
            "Use either --text or --input, but not both at the same time");
    }
    if (options.hasText) {
        return options.text;
    }
    if (options.hasInputPath) {
        return readInputFile(options.inputPath);
    }
    throw std::invalid_argument(
        "Input data is missing: use --text or --input");
}

}  // namespace

int runCli(int argc, char* argv[]) {
    const CliOptions options = parseArguments(argc, argv);
    if (options.showHelp) {
        printHelp();
        return 0;
    }

    const std::string input = resolveInput(options);
    const QrCodeData qr = createQrCode(input, options.qr);
    saveQrToBmp(qr, options.outputPath, options.bmp);

    std::cout << "Created file: " << options.outputPath.generic_string() << '\n'
              << "QR code version: " << qr.version << '\n'
              << "Mask: " << qr.mask << '\n'
              << "Error correction: " << toString(qr.errorCorrection) << '\n'
              << "Encoding mode: " << toString(qr.encodingMode) << '\n';
    return 0;
}

}  // namespace qrgen
