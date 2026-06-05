#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "bmp_writer.hpp"
#include "qr_generator.hpp"
#include "test_framework.hpp"

namespace {

std::uint16_t readLe16(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return static_cast<std::uint16_t>(bytes.at(offset)) |
           static_cast<std::uint16_t>(
               static_cast<std::uint16_t>(bytes.at(offset + 1)) << 8U);
}

std::uint32_t readLe32(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes.at(offset)) |
           (static_cast<std::uint32_t>(bytes.at(offset + 1)) << 8U) |
           (static_cast<std::uint32_t>(bytes.at(offset + 2)) << 16U) |
           (static_cast<std::uint32_t>(bytes.at(offset + 3)) << 24U);
}

qrgen::QrCodeData makeTinyQr() {
    qrgen::QrCodeData qr;
    qr.version = 1;
    qr.size = 2;
    qr.errorCorrection = qrgen::ErrorCorrection::Low;
    qr.encodingMode = qrgen::EncodingMode::Byte;
    qr.mask = 0;
    qr.modules = {true, false, false, true};
    return qr;
}

void testValidateBmpOptions() {
    testfw::expectNoThrow([] { qrgen::validateBmpOptions({}); },
                          "validateBmpOptions accepts default settings");

    qrgen::BmpOptions small;
    small.scale = 1;
    small.border = 0;
    testfw::expectNoThrow([&] { qrgen::validateBmpOptions(small); },
                          "validateBmpOptions accepts minimum valid settings");

    qrgen::BmpOptions zeroScale;
    zeroScale.scale = 0;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::validateBmpOptions(zeroScale); },
        "validateBmpOptions rejects zero scale");

    qrgen::BmpOptions negativeScale;
    negativeScale.scale = -1;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::validateBmpOptions(negativeScale); },
        "validateBmpOptions rejects negative scale");

    qrgen::BmpOptions negativeBorder;
    negativeBorder.border = -1;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::validateBmpOptions(negativeBorder); },
        "validateBmpOptions rejects negative border");
}

void testRenderQrToBmpHeader() {
    const auto qr = makeTinyQr();
    qrgen::BmpOptions options;
    options.scale = 2;
    options.border = 1;

    const auto bmp = qrgen::renderQrToBmp(qr, options);
    const auto expectedSide =
        static_cast<std::uint32_t>((qr.size + options.border * 2) * options.scale);
    const auto rowStride = ((expectedSide * 3U + 3U) / 4U) * 4U;
    const auto expectedImageBytes = rowStride * expectedSide;
    const auto expectedFileBytes = 54U + expectedImageBytes;

    testfw::expectEqual(static_cast<std::uint8_t>('B'), bmp.at(0),
                        "renderQrToBmp writes the first BMP signature byte");
    testfw::expectEqual(static_cast<std::uint8_t>('M'), bmp.at(1),
                        "renderQrToBmp writes the second BMP signature byte");
    testfw::expectEqual(expectedFileBytes, readLe32(bmp, 2),
                        "renderQrToBmp writes the file size");
    testfw::expectEqual(54U, readLe32(bmp, 10),
                        "renderQrToBmp writes the pixel data offset");
    testfw::expectEqual(40U, readLe32(bmp, 14),
                        "renderQrToBmp writes the DIB header size");
    testfw::expectEqual(expectedSide, readLe32(bmp, 18),
                        "renderQrToBmp writes the image width");
    testfw::expectEqual(expectedSide, readLe32(bmp, 22),
                        "renderQrToBmp writes the image height");
    testfw::expectEqual(static_cast<std::uint16_t>(1), readLe16(bmp, 26),
                        "renderQrToBmp writes the color plane count");
    testfw::expectEqual(static_cast<std::uint16_t>(24), readLe16(bmp, 28),
                        "renderQrToBmp writes the bits-per-pixel value");
    testfw::expectEqual(expectedImageBytes, readLe32(bmp, 34),
                        "renderQrToBmp writes the pixel data size");
    testfw::expectEqual(static_cast<std::size_t>(expectedFileBytes), bmp.size(),
                        "renderQrToBmp returns the full BMP file");
}

void testRenderQrToBmpPixels() {
    const auto qr = makeTinyQr();
    qrgen::BmpOptions options;
    options.scale = 1;
    options.border = 0;
    options.darkColor = {10, 20, 30};
    options.lightColor = {200, 210, 220};

    const auto bmp = qrgen::renderQrToBmp(qr, options);
    const std::size_t pixelOffset = 54;
    const std::size_t rowStride = 8;

    testfw::expectEqual(static_cast<std::uint8_t>(220), bmp.at(pixelOffset),
                        "renderQrToBmp writes the bottom-left pixel blue channel");
    testfw::expectEqual(static_cast<std::uint8_t>(210), bmp.at(pixelOffset + 1),
                        "renderQrToBmp writes the bottom-left pixel green channel");
    testfw::expectEqual(static_cast<std::uint8_t>(200), bmp.at(pixelOffset + 2),
                        "renderQrToBmp writes the bottom-left pixel red channel");

    const std::size_t topLeft = pixelOffset + rowStride;
    testfw::expectEqual(static_cast<std::uint8_t>(30), bmp.at(topLeft),
                        "renderQrToBmp writes the top-left pixel blue channel");
    testfw::expectEqual(static_cast<std::uint8_t>(20), bmp.at(topLeft + 1),
                        "renderQrToBmp writes the top-left pixel green channel");
    testfw::expectEqual(static_cast<std::uint8_t>(10), bmp.at(topLeft + 2),
                        "renderQrToBmp writes the top-left pixel red channel");

    const std::size_t topRight = topLeft + 3;
    testfw::expectEqual(static_cast<std::uint8_t>(220), bmp.at(topRight),
                        "renderQrToBmp writes the light pixel blue channel");
    testfw::expectEqual(static_cast<std::uint8_t>(210), bmp.at(topRight + 1),
                        "renderQrToBmp writes the light pixel green channel");
    testfw::expectEqual(static_cast<std::uint8_t>(200), bmp.at(topRight + 2),
                        "renderQrToBmp writes the light pixel red channel");
}

void testRenderQrToBmpInvalidQrData() {
    qrgen::QrCodeData empty;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::renderQrToBmp(empty); },
        "renderQrToBmp rejects non-positive QR code size");

    qrgen::QrCodeData truncated = makeTinyQr();
    truncated.modules.pop_back();
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::renderQrToBmp(truncated); },
        "renderQrToBmp rejects an invalid module count");

    const auto qr = makeTinyQr();
    qrgen::BmpOptions badScale;
    badScale.scale = 0;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::renderQrToBmp(qr, badScale); },
        "renderQrToBmp rejects invalid BMP settings");
}

void testSaveQrToBmp() {
    const auto qr = makeTinyQr();
    const auto path = std::filesystem::temp_directory_path() / "qrgen_test.bmp";

    std::filesystem::remove(path);
    testfw::expectNoThrow([&] { qrgen::saveQrToBmp(qr, path); },
                          "saveQrToBmp writes a file");
    testfw::expectTrue(std::filesystem::exists(path),
                       "saveQrToBmp creates the output file");

    std::ifstream input(path, std::ios::binary);
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)),
                                    std::istreambuf_iterator<char>());
    input.close();
    testfw::expectTrue(bytes.size() > 54, "saveQrToBmp writes BMP bytes");
    testfw::expectEqual(static_cast<std::uint8_t>('B'), bytes.at(0),
                        "saveQrToBmp writes the first BMP signature byte");
    testfw::expectEqual(static_cast<std::uint8_t>('M'), bytes.at(1),
                        "saveQrToBmp writes the second BMP signature byte");

    std::filesystem::remove(path);
}

void testSaveQrToBmpInvalidPath() {
    const auto qr = makeTinyQr();
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::saveQrToBmp(qr, {}); },
        "saveQrToBmp rejects an empty path");

    const auto missingParentDirectory =
        std::filesystem::temp_directory_path() / "qrgen_missing_dir";
    const auto missingParent = missingParentDirectory / "qrgen_test.bmp";
    std::filesystem::remove_all(missingParentDirectory);
    testfw::expectThrows<std::runtime_error>(
        [&] { qrgen::saveQrToBmp(qr, missingParent); },
        "saveQrToBmp reports file open errors");
}

}  // namespace

void runBmpModuleTests() {
    testValidateBmpOptions();
    testRenderQrToBmpHeader();
    testRenderQrToBmpPixels();
    testRenderQrToBmpInvalidQrData();
    testSaveQrToBmp();
    testSaveQrToBmpInvalidPath();
}
