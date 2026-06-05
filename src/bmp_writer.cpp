#include "bmp_writer.hpp"

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>

namespace qrgen {
namespace {

/** Size of the BMP file header in bytes. */
constexpr std::uint32_t BmpFileHeaderSize = 14;
/** Size of the BITMAPINFOHEADER structure in bytes. */
constexpr std::uint32_t BmpInfoHeaderSize = 40;
/** Total byte count of BMP headers written before pixel data. */
constexpr std::uint32_t BmpHeaderSize = BmpFileHeaderSize + BmpInfoHeaderSize;
/** Required number of BMP color planes. */
constexpr std::uint16_t BmpColorPlanes = 1;
/** Number of bits written for one RGB pixel. */
constexpr std::uint16_t BmpBitsPerPixel = 24;
/** BMP compression flag for uncompressed pixel data. */
constexpr std::uint32_t BmpCompressionNone = 0;
/** Pixels-per-meter value matching 72 DPI metadata. */
constexpr std::uint32_t PixelsPerMeter72Dpi = 2835;

/**
 * @brief Calculated BMP dimensions and byte sizes.
 */
struct BmpLayout {
    /** Output image width in pixels. */
    std::uint32_t width = 0;
    /** Output image height in pixels. */
    std::uint32_t height = 0;
    /** Byte count of one BMP row including padding. */
    std::uint32_t rowStride = 0;
    /** Byte count of the pixel data block. */
    std::uint32_t imageBytes = 0;
    /** Total byte count of the BMP file. */
    std::uint32_t fileBytes = 0;
};

/**
 * @brief Appends a 16-bit number to a byte array in little-endian order.
 *
 * @param bytes Byte array to append to.
 * @param value Value to write.
 */
void appendLe16(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
}

/**
 * @brief Appends a 32-bit number to a byte array in little-endian order.
 *
 * @param bytes Byte array to append to.
 * @param value Value to write.
 */
void appendLe32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    bytes.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
}

/**
 * @brief Checks that a value fits into an unsigned 32-bit integer.
 *
 * @param value Value to check.
 * @param name Value name for the error message.
 * @return Value converted to std::uint32_t.
 * @throws std::overflow_error If the value is too large.
 */
std::uint32_t checkedToUInt32(std::uint64_t value, const char* name) {
    if (value > std::numeric_limits<std::uint32_t>::max()) {
        throw std::overflow_error(std::string(name) +
                                  " is too large for a BMP file");
    }
    return static_cast<std::uint32_t>(value);
}

/**
 * @brief Validates the QR code matrix before saving.
 *
 * @param qr QR code matrix and metadata.
 * @throws std::invalid_argument If the matrix size or module count is invalid.
 */
void validateQrMatrix(const QrCodeData& qr) {
    if (qr.size <= 0) {
        throw std::invalid_argument("QR code matrix size must be positive");
    }
    const std::size_t expected =
        static_cast<std::size_t>(qr.size) * static_cast<std::size_t>(qr.size);
    if (qr.modules.size() != expected) {
        throw std::invalid_argument(
            "QR code module count does not match the matrix size");
    }
}

/**
 * @brief Calculates final BMP dimensions and byte sizes.
 *
 * @param qr QR code matrix to save.
 * @param options BMP image settings.
 * @return Checked BMP layout values.
 * @throws std::overflow_error If the requested image is too large.
 */
BmpLayout makeBmpLayout(const QrCodeData& qr, const BmpOptions& options) {
    const std::uint64_t modulesWithBorder =
        static_cast<std::uint64_t>(qr.size) +
        static_cast<std::uint64_t>(options.border) * 2U;
    const std::uint64_t imageSide =
        modulesWithBorder * static_cast<std::uint64_t>(options.scale);

    BmpLayout layout;
    layout.width = checkedToUInt32(imageSide, "Image width");
    layout.height = checkedToUInt32(imageSide, "Image height");

    const std::uint64_t rowStride =
        ((static_cast<std::uint64_t>(layout.width) * 3U + 3U) / 4U) * 4U;
    const std::uint64_t imageBytes =
        rowStride * static_cast<std::uint64_t>(layout.height);

    layout.rowStride = checkedToUInt32(rowStride, "BMP row size");
    layout.imageBytes = checkedToUInt32(imageBytes, "BMP pixel data");
    layout.fileBytes =
        checkedToUInt32(BmpHeaderSize + imageBytes, "BMP file size");
    return layout;
}

}  // namespace

void validateBmpOptions(const BmpOptions& options) {
    if (options.scale <= 0) {
        throw std::invalid_argument("BMP scale must be positive");
    }
    if (options.border < 0) {
        throw std::invalid_argument("BMP border must not be negative");
    }
}

std::vector<std::uint8_t> renderQrToBmp(const QrCodeData& qr,
                                        const BmpOptions& options) {
    validateQrMatrix(qr);
    validateBmpOptions(options);

    const BmpLayout layout = makeBmpLayout(qr, options);

    std::vector<std::uint8_t> bmp;
    bmp.reserve(static_cast<std::size_t>(layout.fileBytes));

    bmp.push_back('B');
    bmp.push_back('M');
    appendLe32(bmp, layout.fileBytes);
    appendLe16(bmp, 0);
    appendLe16(bmp, 0);
    appendLe32(bmp, BmpHeaderSize);

    appendLe32(bmp, BmpInfoHeaderSize);
    appendLe32(bmp, layout.width);
    appendLe32(bmp, layout.height);
    appendLe16(bmp, BmpColorPlanes);
    appendLe16(bmp, BmpBitsPerPixel);
    appendLe32(bmp, BmpCompressionNone);
    appendLe32(bmp, layout.imageBytes);
    appendLe32(bmp, PixelsPerMeter72Dpi);
    appendLe32(bmp, PixelsPerMeter72Dpi);
    appendLe32(bmp, 0);
    appendLe32(bmp, 0);

    const std::size_t headerSize = bmp.size();
    bmp.resize(static_cast<std::size_t>(layout.fileBytes), 0);

    for (std::uint32_t yTop = 0; yTop < layout.height; ++yTop) {
        const std::uint32_t outputRow = layout.height - 1U - yTop;
        const std::size_t rowOffset =
            headerSize + static_cast<std::size_t>(outputRow) *
                             static_cast<std::size_t>(layout.rowStride);

        for (std::uint32_t x = 0; x < layout.width; ++x) {
            const int moduleX =
                static_cast<int>(x / static_cast<std::uint32_t>(options.scale)) -
                options.border;
            const int moduleY =
                static_cast<int>(
                    yTop / static_cast<std::uint32_t>(options.scale)) -
                options.border;
            const bool isDark = qr.getModule(moduleX, moduleY);
            const RgbColor color = isDark ? options.darkColor : options.lightColor;
            std::size_t pixelOffset = rowOffset + static_cast<std::size_t>(x) * 3U;
            bmp.at(pixelOffset++) = color.blue;
            bmp.at(pixelOffset++) = color.green;
            bmp.at(pixelOffset) = color.red;
        }
    }

    return bmp;
}

void saveQrToBmp(const QrCodeData& qr, const std::filesystem::path& outputPath,
                 const BmpOptions& options) {
    if (outputPath.empty()) {
        throw std::invalid_argument("Output file path must not be empty");
    }

    const std::vector<std::uint8_t> bmp = renderQrToBmp(qr, options);
    std::ofstream output(outputPath, std::ios::binary);
    if (!output) {
        throw std::runtime_error("Failed to open output BMP file: " +
                                 outputPath.generic_string());
    }
    output.write(reinterpret_cast<const char*>(bmp.data()),
                 static_cast<std::streamsize>(bmp.size()));
    if (!output) {
        throw std::runtime_error("Failed to write output BMP file: " +
                                 outputPath.generic_string());
    }
}

}  // namespace qrgen
