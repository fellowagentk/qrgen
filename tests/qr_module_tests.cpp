#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "qr_generator.hpp"
#include "test_framework.hpp"

namespace {

void testQrCodeDataGetModule() {
    qrgen::QrCodeData qr;
    qr.size = 2;
    qr.modules = {true, false, false, true};

    testfw::expectTrue(qr.getModule(0, 0), "getModule reads a dark module");
    testfw::expectFalse(qr.getModule(1, 0), "getModule reads a light module");
    testfw::expectTrue(qr.getModule(1, 1), "getModule reads the second row");
    testfw::expectFalse(qr.getModule(-1, 0), "getModule rejects negative x");
    testfw::expectFalse(qr.getModule(0, -1), "getModule rejects negative y");
    testfw::expectFalse(qr.getModule(2, 0), "getModule rejects x outside the matrix");
    testfw::expectFalse(qr.getModule(0, 2), "getModule rejects y outside the matrix");

    qr.modules = {true};
    testfw::expectFalse(qr.getModule(1, 1),
                        "getModule handles incomplete module storage");
}

void testValidateInputData() {
    testfw::expectNoThrow([] { qrgen::validateInputData("text"); },
                          "validateInputData accepts non-empty text");
    testfw::expectThrows<std::invalid_argument>(
        [] { qrgen::validateInputData(""); },
        "validateInputData rejects empty text");
}

void testValidateOptions() {
    testfw::expectNoThrow([] { qrgen::validateOptions({}); },
                          "validateOptions accepts default settings");

    qrgen::QrOptions minMask;
    minMask.mask = 0;
    testfw::expectNoThrow([&] { qrgen::validateOptions(minMask); },
                          "validateOptions accepts mask 0");

    qrgen::QrOptions maxMask;
    maxMask.mask = 7;
    testfw::expectNoThrow([&] { qrgen::validateOptions(maxMask); },
                          "validateOptions accepts mask 7");

    qrgen::QrOptions lowVersion;
    lowVersion.minVersion = 0;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::validateOptions(lowVersion); },
        "validateOptions rejects a version below the minimum");

    qrgen::QrOptions highVersion;
    highVersion.maxVersion = 41;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::validateOptions(highVersion); },
        "validateOptions rejects a version above the maximum");

    qrgen::QrOptions reversedVersion;
    reversedVersion.minVersion = 5;
    reversedVersion.maxVersion = 4;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::validateOptions(reversedVersion); },
        "validateOptions rejects a reversed version range");

    qrgen::QrOptions lowMask;
    lowMask.mask = -2;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::validateOptions(lowMask); },
        "validateOptions rejects a mask below the automatic value");

    qrgen::QrOptions highMask;
    highMask.mask = 8;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::validateOptions(highMask); },
        "validateOptions rejects a mask above 7");
}

void testParseErrorCorrectionLevel() {
    testfw::expectTrue(qrgen::parseErrorCorrectionLevel("low") ==
                           qrgen::ErrorCorrection::Low,
                       "parseErrorCorrectionLevel parses low");
    testfw::expectTrue(qrgen::parseErrorCorrectionLevel("M") ==
                           qrgen::ErrorCorrection::Medium,
                       "parseErrorCorrectionLevel parses short medium");
    testfw::expectTrue(qrgen::parseErrorCorrectionLevel("quartile") ==
                           qrgen::ErrorCorrection::Quartile,
                       "parseErrorCorrectionLevel parses quartile");
    testfw::expectTrue(qrgen::parseErrorCorrectionLevel("H") ==
                           qrgen::ErrorCorrection::High,
                       "parseErrorCorrectionLevel parses short high");
    testfw::expectThrows<std::invalid_argument>(
        [] { qrgen::parseErrorCorrectionLevel("unknown"); },
        "parseErrorCorrectionLevel rejects an unknown value");
}

void testParseEncodingMode() {
    testfw::expectTrue(qrgen::parseEncodingMode("auto") ==
                           qrgen::EncodingMode::Auto,
                       "parseEncodingMode parses auto");
    testfw::expectTrue(qrgen::parseEncodingMode("number") ==
                           qrgen::EncodingMode::Numeric,
                       "parseEncodingMode parses the numeric alias");
    testfw::expectTrue(qrgen::parseEncodingMode("alpha") ==
                           qrgen::EncodingMode::Alphanumeric,
                       "parseEncodingMode parses the alphanumeric alias");
    testfw::expectTrue(qrgen::parseEncodingMode("B") ==
                           qrgen::EncodingMode::Byte,
                       "parseEncodingMode parses the byte alias");
    testfw::expectThrows<std::invalid_argument>(
        [] { qrgen::parseEncodingMode("unknown"); },
        "parseEncodingMode rejects an unknown value");
}

void testErrorCorrectionToString() {
    testfw::expectEqual(std::string("low"),
                        qrgen::toString(qrgen::ErrorCorrection::Low),
                        "toString converts low error correction");
    testfw::expectEqual(std::string("medium"),
                        qrgen::toString(qrgen::ErrorCorrection::Medium),
                        "toString converts medium error correction");
    testfw::expectEqual(std::string("quartile"),
                        qrgen::toString(qrgen::ErrorCorrection::Quartile),
                        "toString converts quartile error correction");
    testfw::expectEqual(std::string("high"),
                        qrgen::toString(qrgen::ErrorCorrection::High),
                        "toString converts high error correction");
    testfw::expectThrows<std::invalid_argument>(
        [] { qrgen::toString(static_cast<qrgen::ErrorCorrection>(99)); },
        "toString rejects an unknown error correction value");
}

void testEncodingModeToString() {
    testfw::expectEqual(std::string("auto"),
                        qrgen::toString(qrgen::EncodingMode::Auto),
                        "toString converts automatic mode");
    testfw::expectEqual(std::string("numeric"),
                        qrgen::toString(qrgen::EncodingMode::Numeric),
                        "toString converts numeric mode");
    testfw::expectEqual(std::string("alphanumeric"),
                        qrgen::toString(qrgen::EncodingMode::Alphanumeric),
                        "toString converts alphanumeric mode");
    testfw::expectEqual(std::string("byte"),
                        qrgen::toString(qrgen::EncodingMode::Byte),
                        "toString converts byte mode");
    testfw::expectThrows<std::invalid_argument>(
        [] { qrgen::toString(static_cast<qrgen::EncodingMode>(99)); },
        "toString rejects an unknown encoding mode");
}

void testCreateQrCodeAutomaticModes() {
    const auto numeric = qrgen::createQrCode("1234567890");
    testfw::expectTrue(numeric.version >= qrgen::MinQrVersion,
                       "createQrCode creates a QR code version for numeric mode");
    testfw::expectEqual(qrgen::EncodingMode::Numeric, numeric.encodingMode,
                        "createQrCode detects numeric mode");
    testfw::expectTrue(numeric.mask >= 0 && numeric.mask <= 7,
                       "createQrCode selects an automatic mask");
    testfw::expectEqual(static_cast<std::size_t>(numeric.size * numeric.size),
                        numeric.modules.size(),
                        "createQrCode stores the full numeric matrix");

    const auto alpha = qrgen::createQrCode("HELLO WORLD");
    testfw::expectEqual(qrgen::EncodingMode::Alphanumeric, alpha.encodingMode,
                        "createQrCode detects alphanumeric mode");

    const auto bytes = qrgen::createQrCode("hello world");
    testfw::expectEqual(qrgen::EncodingMode::Byte, bytes.encodingMode,
                        "createQrCode detects byte mode");
}

void testCreateQrCodeManualOptions() {
    qrgen::QrOptions options;
    options.encodingMode = qrgen::EncodingMode::Byte;
    options.errorCorrection = qrgen::ErrorCorrection::High;
    options.minVersion = 3;
    options.maxVersion = 3;
    options.mask = 2;
    options.boostErrorCorrection = false;

    const auto qr = qrgen::createQrCode("manual", options);
    testfw::expectEqual(3, qr.version, "createQrCode respects the fixed version");
    testfw::expectEqual(2, qr.mask, "createQrCode respects the fixed mask");
    testfw::expectEqual(qrgen::ErrorCorrection::High, qr.errorCorrection,
                        "createQrCode respects error correction");
    testfw::expectEqual(qrgen::EncodingMode::Byte, qr.encodingMode,
                        "createQrCode respects byte mode");

    qrgen::QrOptions numericOptions;
    numericOptions.encodingMode = qrgen::EncodingMode::Numeric;
    const auto numericQr = qrgen::createQrCode("12345", numericOptions);
    testfw::expectEqual(qrgen::EncodingMode::Numeric, numericQr.encodingMode,
                        "createQrCode respects numeric mode");

    qrgen::QrOptions alphaOptions;
    alphaOptions.encodingMode = qrgen::EncodingMode::Alphanumeric;
    const auto alphaQr = qrgen::createQrCode("HELLO-123", alphaOptions);
    testfw::expectEqual(qrgen::EncodingMode::Alphanumeric, alphaQr.encodingMode,
                        "createQrCode respects alphanumeric mode");
}

void testCreateQrCodeInvalidInput() {
    testfw::expectThrows<std::invalid_argument>(
        [] { qrgen::createQrCode(""); }, "createQrCode rejects empty input");

    qrgen::QrOptions numericOptions;
    numericOptions.encodingMode = qrgen::EncodingMode::Numeric;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::createQrCode("12A", numericOptions); },
        "createQrCode rejects non-numeric data in numeric mode");

    qrgen::QrOptions alphaOptions;
    alphaOptions.encodingMode = qrgen::EncodingMode::Alphanumeric;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::createQrCode("hello", alphaOptions); },
        "createQrCode rejects lowercase text in alphanumeric mode");

    qrgen::QrOptions versionOptions;
    versionOptions.minVersion = 2;
    versionOptions.maxVersion = 1;
    testfw::expectThrows<std::invalid_argument>(
        [&] { qrgen::createQrCode("data", versionOptions); },
        "createQrCode rejects invalid settings");

    qrgen::QrOptions tinyVersion;
    tinyVersion.minVersion = 1;
    tinyVersion.maxVersion = 1;
    tinyVersion.errorCorrection = qrgen::ErrorCorrection::High;
    testfw::expectThrows<std::length_error>(
        [&] { qrgen::createQrCode(std::string(200, 'A'), tinyVersion); },
        "createQrCode rejects data that does not fit the selected limits");
}

}  // namespace

void runQrModuleTests() {
    testQrCodeDataGetModule();
    testValidateInputData();
    testValidateOptions();
    testParseErrorCorrectionLevel();
    testParseEncodingMode();
    testErrorCorrectionToString();
    testEncodingModeToString();
    testCreateQrCodeAutomaticModes();
    testCreateQrCodeManualOptions();
    testCreateQrCodeInvalidInput();
}
