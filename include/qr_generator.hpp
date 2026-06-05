#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace qrgen {

/**
 * @brief Minimum QR code version supported by the generator.
 */
constexpr int MinQrVersion = 1;

/**
 * @brief Maximum QR code version supported by the generator.
 */
constexpr int MaxQrVersion = 40;

/**
 * @brief Mask value that enables automatic mask selection.
 */
constexpr int AutomaticMask = -1;

/**
 * @brief User-selectable QR code error correction level.
 */
enum class ErrorCorrection {
    /** Recovers approximately 7 percent of damaged codewords. */
    Low,
    /** Recovers approximately 15 percent of damaged codewords. */
    Medium,
    /** Recovers approximately 25 percent of damaged codewords. */
    Quartile,
    /** Recovers approximately 30 percent of damaged codewords. */
    High,
};

/**
 * @brief Input data encoding mode.
 */
enum class EncodingMode {
    /** Automatically choose numeric, alphanumeric, or byte mode. */
    Auto,
    /** Encode decimal digits only. */
    Numeric,
    /** Encode characters from the QR code alphanumeric character set. */
    Alphanumeric,
    /** Encode input data as bytes. */
    Byte,
};

/**
 * @brief User-facing QR code generation settings.
 */
struct QrOptions {
    /** Requested error correction level. */
    ErrorCorrection errorCorrection = ErrorCorrection::Medium;

    /** Requested input data encoding mode. */
    EncodingMode encodingMode = EncodingMode::Auto;

    /** Minimum allowed QR code version. */
    int minVersion = MinQrVersion;

    /** Maximum allowed QR code version. */
    int maxVersion = MaxQrVersion;

    /** Fixed mask from 0 to 7, or AutomaticMask for automatic selection. */
    int mask = AutomaticMask;

    /**
     * Allows error correction to be increased without increasing the QR code
     * version.
     */
    bool boostErrorCorrection = true;
};

/**
 * @brief Generated QR code matrix and metadata required by output modules.
 */
struct QrCodeData {
    /** Final QR code version from 1 to 40. */
    int version = 0;

    /** Matrix width and height in QR code modules. */
    int size = 0;

    /** Final error correction level used by the generator. */
    ErrorCorrection errorCorrection = ErrorCorrection::Medium;

    /** Encoding mode used for the input data. */
    EncodingMode encodingMode = EncodingMode::Auto;

    /** Final mask value from 0 to 7. */
    int mask = AutomaticMask;

    /** Matrix cells in row-major order: false means light, true means dark. */
    std::vector<bool> modules;

    /**
     * @brief Returns the QR code module color at the given coordinates.
     *
     * @param x Horizontal coordinate, counted from left to right.
     * @param y Vertical coordinate, counted from top to bottom.
     * @return true for a dark module; false for a light module or
     * out-of-bounds coordinates.
     */
    bool getModule(int x, int y) const;
};

/**
 * @brief Validates input data before QR code generation.
 *
 * @param input Data to encode.
 * @throws std::invalid_argument If the input data string is empty.
 */
void validateInputData(const std::string& input);

/**
 * @brief Validates QR code generation settings.
 *
 * @param options Settings to validate.
 * @throws std::invalid_argument If the version range or mask value is invalid.
 */
void validateOptions(const QrOptions& options);

/**
 * @brief Converts a text value to an error correction level.
 *
 * @param value Text value: low, medium, quartile, high, or a short variant.
 * @return Parsed error correction level.
 * @throws std::invalid_argument If the value is unknown.
 */
ErrorCorrection parseErrorCorrectionLevel(const std::string& value);

/**
 * @brief Converts a text value to an encoding mode.
 *
 * @param value Text value: auto, numeric, alphanumeric, byte, or a short variant.
 * @return Parsed encoding mode.
 * @throws std::invalid_argument If the value is unknown.
 */
EncodingMode parseEncodingMode(const std::string& value);

/**
 * @brief Converts an error correction level to a text value.
 *
 * @param value Error correction level.
 * @return Lowercase text representation.
 * @throws std::invalid_argument If an unknown enumeration value is supplied.
 */
std::string toString(ErrorCorrection value);

/**
 * @brief Converts an encoding mode to a text value.
 *
 * @param value Encoding mode.
 * @return Lowercase text representation.
 * @throws std::invalid_argument If an unknown enumeration value is supplied.
 */
std::string toString(EncodingMode value);

/**
 * @brief Creates a QR code matrix from input data and settings.
 *
 * @param input Text or byte-compatible data to encode.
 * @param options Automatic and manual generation settings.
 * @return QR code matrix and metadata for later saving.
 * @throws std::invalid_argument If input data, mode, version, or mask is invalid.
 * @throws std::length_error If the data does not fit the selected QR code limits.
 */
QrCodeData createQrCode(const std::string& input, const QrOptions& options = {});

}  // namespace qrgen
