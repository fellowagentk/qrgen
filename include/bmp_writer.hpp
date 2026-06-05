#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include "qr_generator.hpp"

namespace qrgen {

/**
 * @brief RGB color used while building the BMP image.
 */
struct RgbColor {
    /** Red channel value from 0 to 255. */
    std::uint8_t red;

    /** Green channel value from 0 to 255. */
    std::uint8_t green;

    /** Blue channel value from 0 to 255. */
    std::uint8_t blue;
};

/**
 * @brief Settings for saving a QR code as a BMP image.
 */
struct BmpOptions {
    /** Number of output image pixels per QR code module. */
    int scale = 10;

    /** Quiet-zone border around the QR code, measured in QR code modules. */
    int border = 4;

    /** Color of dark QR code modules. */
    RgbColor darkColor{0, 0, 0};

    /** Color of light QR code modules and the quiet zone. */
    RgbColor lightColor{255, 255, 255};
};

/**
 * @brief Validates BMP image saving settings.
 *
 * @param options Settings to validate.
 * @throws std::invalid_argument If the scale or border size is invalid.
 */
void validateBmpOptions(const BmpOptions& options);

/**
 * @brief Converts a QR code matrix to uncompressed 24-bit BMP file bytes.
 *
 * @param qr QR code matrix to save.
 * @param options BMP image settings.
 * @return Complete BMP file contents as a byte array.
 * @throws std::invalid_argument If the QR code data or BMP settings are invalid.
 * @throws std::overflow_error If the requested image is too large.
 */
std::vector<std::uint8_t> renderQrToBmp(const QrCodeData& qr,
                                        const BmpOptions& options = {});

/**
 * @brief Saves a QR code matrix to a BMP file.
 *
 * @param qr QR code matrix to save.
 * @param outputPath Output BMP file path.
 * @param options BMP image settings.
 * @throws std::invalid_argument If the output file path is empty.
 * @throws std::runtime_error If the file cannot be opened or written.
 */
void saveQrToBmp(const QrCodeData& qr, const std::filesystem::path& outputPath,
                 const BmpOptions& options = {});

}  // namespace qrgen
