#include "qr_generator.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cctype>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace qrgen {
namespace {

// Internal QR Code encoder used by this module.

/**
 * @brief Segment of character, binary, or control data in a QR Code symbol.
 *
 * Instances are immutable. The segment does not enforce length limits by
 * itself; QR Code capacity is checked when segments are encoded into a symbol.
 */
class QrSegment final {
public:
    /**
     * @brief Describes how a segment's data bits are interpreted.
     */
    class Mode final {
    public:
        /** Numeric mode for decimal digits. */
        static const Mode Numeric;
        /** Alphanumeric mode for the QR Code alphanumeric character set. */
        static const Mode Alphanumeric;
        /** Byte mode for binary or byte-compatible text data. */
        static const Mode Byte;
        /** Kanji mode descriptor; reserved for completeness of the QR mode set. */
        static const Mode Kanji;
        /** Extended Channel Interpretation mode descriptor. */
        static const Mode Eci;

        /**
         * @brief Returns the 4-bit mode indicator value.
         *
         * @return QR Code mode indicator bits.
         */
        int getModeBits() const;

        /**
         * @brief Returns the character count field width for this mode and version.
         *
         * @param versionValue QR Code version from 1 to 40.
         * @return Number of bits used by the character count field.
         */
        int numCharCountBits(int versionValue) const;

    private:
        /**
         * @brief Creates a mode descriptor.
         *
         * @param mode QR Code mode indicator bits.
         * @param cc0 Character count field width for versions 1 through 9.
         * @param cc1 Character count field width for versions 10 through 26.
         * @param cc2 Character count field width for versions 27 through 40.
         */
        Mode(int mode, int cc0, int cc1, int cc2);

        /** QR Code mode indicator bits. */
        int modeBits;
        /** Character count field widths for low, medium, and high version ranges. */
        int numBitsCharCount[3];
    };

    /**
     * @brief Returns a byte-mode segment for the given binary data.
     *
     * @param data Bytes to encode.
     * @return QR segment encoded in byte mode.
     * @throws std::length_error If the byte count cannot fit into an int.
     */
    static QrSegment makeBytes(const std::vector<std::uint8_t>& data);

    /**
     * @brief Returns a numeric-mode segment for a string of decimal digits.
     *
     * @param digits Null-terminated string containing only decimal digits.
     * @return QR segment encoded in numeric mode.
     * @throws std::domain_error If the string contains a non-digit character.
     */
    static QrSegment makeNumeric(const char* digits);

    /**
     * @brief Returns an alphanumeric-mode segment for the given text.
     *
     * @param text Null-terminated text using the QR alphanumeric character set.
     * @return QR segment encoded in alphanumeric mode.
     * @throws std::domain_error If the text contains an unsupported character.
     */
    static QrSegment makeAlphanumeric(const char* text);

    /**
     * @brief Returns segments that encode the given text in a compact mode.
     *
     * @param text Null-terminated text to encode.
     * @return Empty list for empty text, otherwise one segment in numeric,
     * alphanumeric, or byte mode.
     */
    static std::vector<QrSegment> makeSegments(const char* text);

    /**
     * @brief Returns an Extended Channel Interpretation designator segment.
     *
     * @param assignmentValue ECI assignment value.
     * @return QR segment encoded as an ECI designator.
     * @throws std::domain_error If the assignment value is out of QR range.
     */
    static QrSegment makeEci(long assignmentValue);

    /**
     * @brief Checks whether a string can be encoded in numeric mode.
     *
     * @param text Null-terminated text to inspect.
     * @return true if every character is a decimal digit; otherwise false.
     */
    static bool isNumeric(const char* text);

    /**
     * @brief Checks whether a string can be encoded in alphanumeric mode.
     *
     * @param text Null-terminated text to inspect.
     * @return true if every character belongs to the QR alphanumeric set;
     * otherwise false.
     */
    static bool isAlphanumeric(const char* text);

    /**
     * @brief Creates a QR segment by copying the supplied bit payload.
     *
     * @param modeValue Segment encoding mode.
     * @param numCharsValue Number of characters represented by the segment.
     * @param dataBits Encoded segment payload bits.
     * @throws std::domain_error If the character count is negative.
     */
    QrSegment(const Mode& modeValue, int numCharsValue, const std::vector<bool>& dataBits);

    /**
     * @brief Creates a QR segment by taking ownership of the supplied bit payload.
     *
     * @param modeValue Segment encoding mode.
     * @param numCharsValue Number of characters represented by the segment.
     * @param dataBits Encoded segment payload bits to move into the segment.
     * @throws std::domain_error If the character count is negative.
     */
    QrSegment(const Mode& modeValue, int numCharsValue, std::vector<bool>&& dataBits);

    /**
     * @brief Returns the segment encoding mode.
     *
     * @return Reference to this segment's mode descriptor.
     */
    const Mode& getMode() const;

    /**
     * @brief Returns the number of characters represented by the segment.
     *
     * @return Segment character count.
     */
    int getNumChars() const;

    /**
     * @brief Returns the encoded segment data bits.
     *
     * @return Immutable bit payload.
     */
    const std::vector<bool>& getData() const;

    /**
     * @brief Calculates the number of bits needed to encode the given segments.
     *
     * @param segments Segments to measure.
     * @param version QR Code version from 1 to 40.
     * @return A non-negative bit count, or -1 if a segment or the total bit
     * count cannot fit.
     */
    static int getTotalBits(const std::vector<QrSegment>& segments, int version);

private:
    /** Segment encoding mode descriptor. */
    const Mode* mode;
    /** Number of characters represented by this segment. */
    int numChars;
    /** Encoded segment payload bits. */
    std::vector<bool> data;

    /** Characters allowed in QR Code alphanumeric mode. */
    static const char* AlphanumericCharset;
};

/**
 * @brief QR Code Model 2 symbol.
 *
 * The class stores an immutable square grid of light and dark modules and
 * implements automatic version, mask, and error correction handling.
 */
class QrCode final {
public:
    /**
     * @brief Internal QR Code error correction level.
     */
    enum class Ecc {
        /** Low error correction level. */
        Low = 0,
        /** Medium error correction level. */
        Medium,
        /** Quartile error correction level. */
        Quartile,
        /** High error correction level. */
        High,
    };

    /** Minimum QR Code version supported by the encoder. */
    static constexpr int MinVersion = 1;
    /** Maximum QR Code version supported by the encoder. */
    static constexpr int MaxVersion = 40;

    /**
     * @brief Encodes text using automatic segment selection.
     *
     * @param text Null-terminated text to encode.
     * @param errorCorrection Requested error correction level.
     * @return Generated QR Code symbol.
     * @throws DataTooLong If the text does not fit the selected limits.
     */
    static QrCode encodeText(const char* text, Ecc errorCorrection);

    /**
     * @brief Encodes binary data using byte mode.
     *
     * @param data Bytes to encode.
     * @param errorCorrection Requested error correction level.
     * @return Generated QR Code symbol.
     * @throws DataTooLong If the data does not fit the selected limits.
     */
    static QrCode encodeBinary(const std::vector<std::uint8_t>& data, Ecc errorCorrection);

    /**
     * @brief Encodes prebuilt QR segments into a QR Code symbol.
     *
     * @param segments QR segments to place into the symbol.
     * @param errorCorrection Requested error correction level.
     * @param minVersion Minimum allowed QR Code version.
     * @param maxVersion Maximum allowed QR Code version.
     * @param mask Fixed mask from 0 to 7, or -1 to choose automatically.
     * @param boostErrorCorrection Whether to raise error correction when the
     * same version can still hold the data.
     * @return Generated QR Code symbol.
     * @throws std::invalid_argument If version or mask limits are invalid.
     * @throws DataTooLong If the segments do not fit the selected limits.
     */
    static QrCode encodeSegments(const std::vector<QrSegment>& segments, Ecc errorCorrection,
                                 int minVersion = MinVersion,
                                 int maxVersion = MaxVersion,
                                 int mask = -1,
                                 bool boostErrorCorrection = true);

    /**
     * @brief Builds a QR Code symbol from data codewords.
     *
     * @param versionValue QR Code version from 1 to 40.
     * @param errorCorrection Error correction level to apply.
     * @param dataCodewords Encoded data codewords before error correction.
     * @param maskValue Fixed mask from 0 to 7, or -1 to choose automatically.
     * @throws std::domain_error If the version or mask value is out of range.
     */
    QrCode(int versionValue, Ecc errorCorrection,
           const std::vector<std::uint8_t>& dataCodewords, int maskValue);

    /**
     * @brief Returns the QR Code version.
     *
     * @return Version from 1 to 40.
     */
    int getVersion() const;

    /**
     * @brief Returns the side length of the module matrix.
     *
     * @return Matrix width and height in modules.
     */
    int getSize() const;

    /**
     * @brief Returns the final error correction level.
     *
     * @return Error correction level stored in the symbol.
     */
    Ecc getErrorCorrectionLevel() const;

    /**
     * @brief Returns the final mask pattern.
     *
     * @return Mask value from 0 to 7.
     */
    int getMask() const;

    /**
     * @brief Reads a module color with bounds checking.
     *
     * @param x Horizontal module coordinate.
     * @param y Vertical module coordinate.
     * @return true for a dark module; false for a light or out-of-bounds module.
     */
    bool getModule(int x, int y) const;

private:
    /**
     * @brief Converts an error correction level to QR format bits.
     *
     * @param errorCorrection Error correction level.
     * @return Two-bit QR format value.
     * @throws std::logic_error If an unknown level is supplied.
     */
    static int getFormatBits(Ecc errorCorrection);

    /**
     * @brief Draws all fixed function patterns into the module matrix.
     */
    void drawFunctionPatterns();

    /**
     * @brief Draws error correction and mask format information.
     *
     * @param maskValue Mask pattern value from 0 to 7.
     */
    void drawFormatBits(int maskValue);

    /**
     * @brief Draws QR version information for versions 7 and above.
     */
    void drawVersion();

    /**
     * @brief Draws a finder pattern centered at the given coordinates.
     *
     * @param x Horizontal center coordinate.
     * @param y Vertical center coordinate.
     */
    void drawFinderPattern(int x, int y);

    /**
     * @brief Draws an alignment pattern centered at the given coordinates.
     *
     * @param x Horizontal center coordinate.
     * @param y Vertical center coordinate.
     */
    void drawAlignmentPattern(int x, int y);

    /**
     * @brief Writes a function module and marks it as reserved.
     *
     * @param x Horizontal module coordinate.
     * @param y Vertical module coordinate.
     * @param isDark Module color to store.
     */
    void setFunctionModule(int x, int y, bool isDark);

    /**
     * @brief Reads a module color without bounds checking.
     *
     * @param x Horizontal module coordinate.
     * @param y Vertical module coordinate.
     * @return true for a dark module; false for a light module.
     */
    bool module(int x, int y) const;

    /**
     * @brief Adds Reed-Solomon error correction and interleaves all blocks.
     *
     * @param data Data codewords before error correction.
     * @return Interleaved data and error correction codewords.
     * @throws std::invalid_argument If the input codeword count is invalid.
     */
    std::vector<std::uint8_t> addEccAndInterleave(
        const std::vector<std::uint8_t>& data) const;

    /**
     * @brief Draws interleaved codeword bits into data modules.
     *
     * @param data Interleaved codewords to draw.
     * @throws std::invalid_argument If the codeword count is invalid.
     */
    void drawCodewords(const std::vector<std::uint8_t>& data);

    /**
     * @brief Applies or removes a QR mask pattern by XOR.
     *
     * @param maskValue Mask pattern value from 0 to 7.
     * @throws std::domain_error If the mask value is out of range.
     */
    void applyMask(int maskValue);

    /**
     * @brief Calculates the QR mask penalty score.
     *
     * @return Penalty score; lower values indicate a better mask.
     */
    long getPenaltyScore() const;

    /**
     * @brief Calculates alignment pattern center positions for this version.
     *
     * @return List of module coordinates used as alignment centers.
     */
    std::vector<int> getAlignmentPatternPositions() const;

    /**
     * @brief Returns the number of raw data modules for a QR version.
     *
     * @param versionValue QR Code version from 1 to 40.
     * @return Count of modules available for data and error correction bits.
     * @throws std::domain_error If the version is out of range.
     */
    static int getNumRawDataModules(int versionValue);

    /**
     * @brief Returns the number of data codewords for a version and level.
     *
     * @param versionValue QR Code version from 1 to 40.
     * @param errorCorrection Error correction level.
     * @return Number of data codewords available before error correction.
     */
    static int getNumDataCodewords(int versionValue, Ecc errorCorrection);

    /**
     * @brief Computes a Reed-Solomon generator polynomial.
     *
     * @param degree Number of error correction codewords.
     * @return Generator polynomial coefficients.
     * @throws std::domain_error If the degree is out of range.
     */
    static std::vector<std::uint8_t> reedSolomonComputeDivisor(int degree);

    /**
     * @brief Computes the Reed-Solomon remainder for a data block.
     *
     * @param data Data block codewords.
     * @param divisor Generator polynomial coefficients.
     * @return Error correction codewords.
     */
    static std::vector<std::uint8_t> reedSolomonComputeRemainder(
        const std::vector<std::uint8_t>& data,
        const std::vector<std::uint8_t>& divisor);

    /**
     * @brief Multiplies two numbers in the QR Code finite field.
     *
     * @param x First factor.
     * @param y Second factor.
     * @return Product in GF(2^8/0x11D).
     */
    static std::uint8_t reedSolomonMultiply(std::uint8_t x, std::uint8_t y);

    /**
     * @brief Counts finder-like patterns in a run history window.
     *
     * @param runHistory Seven recent run lengths.
     * @return Number of detected finder-like patterns.
     */
    int finderPenaltyCountPatterns(
        const std::array<int, 7>& runHistory) const;

    /**
     * @brief Terminates a scan line and counts trailing finder-like patterns.
     *
     * @param currentRunColor Color of the current run.
     * @param currentRunLength Length of the current run.
     * @param runHistory Mutable seven-run history buffer.
     * @return Number of detected finder-like patterns.
     */
    int finderPenaltyTerminateAndCount(bool currentRunColor,
                                       int currentRunLength,
                                       std::array<int, 7>& runHistory) const;

    /**
     * @brief Adds a run length to the finder-penalty history.
     *
     * @param currentRunLength Run length to add.
     * @param runHistory Mutable seven-run history buffer.
     */
    void finderPenaltyAddHistory(int currentRunLength,
                                 std::array<int, 7>& runHistory) const;

    /**
     * @brief Extracts one bit from an integer.
     *
     * @param x Source integer.
     * @param i Zero-based bit index.
     * @return true if the selected bit is 1; otherwise false.
     */
    static bool getBit(long x, int i);

    /** QR Code version from 1 to 40. */
    int version;
    /** Matrix width and height in modules. */
    int size;
    /** Error correction level stored in the symbol. */
    Ecc errorCorrectionLevel;
    /** Final mask value from 0 to 7. */
    int mask;
    /** Module matrix; false means light and true means dark. */
    std::vector<std::vector<bool>> modules;
    /** Function-pattern reservation matrix used while drawing data modules. */
    std::vector<std::vector<bool>> isFunction;

    /** Penalty weight for long runs of same-color modules. */
    static const int PenaltyN1;
    /** Penalty weight for same-color 2x2 blocks. */
    static const int PenaltyN2;
    /** Penalty weight for finder-like patterns. */
    static const int PenaltyN3;
    /** Penalty weight for dark-module balance. */
    static const int PenaltyN4;

    /** Error correction codewords per block by level and version. */
    static const std::int8_t EccCodewordsPerBlock[4][41];
    /** Error correction block count by level and version. */
    static const std::int8_t NumErrorCorrectionBlocks[4][41];
};

/**
 * @brief Thrown when the supplied data does not fit the selected QR Code limits.
 */
class DataTooLong : public std::length_error {
public:
    /**
     * @brief Creates an exception with an explanatory message.
     *
     * @param msg Error message.
     */
    explicit DataTooLong(const std::string& msg);
};

/**
 * @brief Append-only sequence of bits used while building QR segments.
 */
class BitBuffer final : public std::vector<bool> {
public:
    /**
     * @brief Creates an empty bit buffer.
     */
    BitBuffer();

    /**
     * @brief Appends the least-significant bits of a value.
     *
     * @param val Value containing the bits to append.
     * @param len Number of bits to append, from 0 to 31.
     * @throws std::domain_error If the length is invalid or the value does not
     * fit into the requested bit count.
     */
    void appendBits(std::uint32_t val, int len);
};

}  // namespace

namespace {

using std::int8_t;
using std::size_t;
using std::uint8_t;
using std::vector;

QrSegment::Mode::Mode(int mode, int cc0, int cc1, int cc2)
    : modeBits(mode) {
    numBitsCharCount[0] = cc0;
    numBitsCharCount[1] = cc1;
    numBitsCharCount[2] = cc2;
}

int QrSegment::Mode::getModeBits() const {
    return modeBits;
}

int QrSegment::Mode::numCharCountBits(int versionValue) const {
    return numBitsCharCount[(versionValue + 7) / 17];
}

const QrSegment::Mode QrSegment::Mode::Numeric     (0x1, 10, 12, 14);
const QrSegment::Mode QrSegment::Mode::Alphanumeric(0x2,  9, 11, 13);
const QrSegment::Mode QrSegment::Mode::Byte        (0x4,  8, 16, 16);
const QrSegment::Mode QrSegment::Mode::Kanji       (0x8,  8, 10, 12);
const QrSegment::Mode QrSegment::Mode::Eci         (0x7,  0,  0,  0);

QrSegment QrSegment::makeBytes(const vector<uint8_t>& data) {
    if (data.size() > static_cast<unsigned int>(INT_MAX)) {
        throw std::length_error("Data too long");
    }
    BitBuffer bits;
    for (uint8_t b : data) {
        bits.appendBits(b, 8);
    }
    return QrSegment(Mode::Byte, static_cast<int>(data.size()), std::move(bits));
}

QrSegment QrSegment::makeNumeric(const char* digits) {
    BitBuffer bits;
    int accumData = 0;
    int accumCount = 0;
    int charCount = 0;
    for (; *digits != '\0'; digits++, charCount++) {
        char c = *digits;
        if (c < '0' || c > '9') {
            throw std::domain_error("String contains non-numeric characters");
        }
        accumData = accumData * 10 + (c - '0');
        accumCount++;
        if (accumCount == 3) {
            bits.appendBits(static_cast<uint32_t>(accumData), 10);
            accumData = 0;
            accumCount = 0;
        }
    }
    if (accumCount > 0) {
        // 1 or 2 digits remaining.
        bits.appendBits(static_cast<uint32_t>(accumData), accumCount * 3 + 1);
    }
    return QrSegment(Mode::Numeric, charCount, std::move(bits));
}

QrSegment QrSegment::makeAlphanumeric(const char* text) {
    BitBuffer bits;
    int accumData = 0;
    int accumCount = 0;
    int charCount = 0;
    for (; *text != '\0'; text++, charCount++) {
        const char* temp = std::strchr(AlphanumericCharset, *text);
        if (temp == nullptr) {
            throw std::domain_error(
                "String contains characters unavailable in alphanumeric mode");
        }
        accumData = accumData * 45 + static_cast<int>(temp - AlphanumericCharset);
        accumCount++;
        if (accumCount == 2) {
            bits.appendBits(static_cast<uint32_t>(accumData), 11);
            accumData = 0;
            accumCount = 0;
        }
    }
    if (accumCount > 0) {
        // 1 character remaining.
        bits.appendBits(static_cast<uint32_t>(accumData), 6);
    }
    return QrSegment(Mode::Alphanumeric, charCount, std::move(bits));
}

vector<QrSegment> QrSegment::makeSegments(const char* text) {
    // Select the most efficient segment encoding automatically
    vector<QrSegment> result;
    if (*text == '\0') {
        return result;
    } else if (isNumeric(text)) {
        result.push_back(makeNumeric(text));
    } else if (isAlphanumeric(text)) {
        result.push_back(makeAlphanumeric(text));
    } else {
        vector<uint8_t> bytes;
        for (; *text != '\0'; text++) {
            bytes.push_back(static_cast<uint8_t>(*text));
        }
        result.push_back(makeBytes(bytes));
    }
    return result;
}

QrSegment QrSegment::makeEci(long assignmentValue) {
    BitBuffer bits;
    if (assignmentValue < 0) {
        throw std::domain_error("ECI assignment value out of range");
    } else if (assignmentValue < (1 << 7)) {
        bits.appendBits(static_cast<uint32_t>(assignmentValue), 8);
    } else if (assignmentValue < (1 << 14)) {
        bits.appendBits(2, 2);
        bits.appendBits(static_cast<uint32_t>(assignmentValue), 14);
    } else if (assignmentValue < 1000000L) {
        bits.appendBits(6, 3);
        bits.appendBits(static_cast<uint32_t>(assignmentValue), 21);
    } else {
        throw std::domain_error("ECI assignment value out of range");
    }
    return QrSegment(Mode::Eci, 0, std::move(bits));
}

QrSegment::QrSegment(const Mode& modeValue, int numCharsValue,
                     const std::vector<bool>& dataBits)
    : mode(&modeValue), numChars(numCharsValue), data(dataBits) {
    if (numCharsValue < 0) {
        throw std::domain_error("Value out of range");
    }
}

QrSegment::QrSegment(const Mode& modeValue, int numCharsValue,
                     std::vector<bool>&& dataBits)
    : mode(&modeValue), numChars(numCharsValue), data(std::move(dataBits)) {
    if (numCharsValue < 0) {
        throw std::domain_error("Value out of range");
    }
}

int QrSegment::getTotalBits(const vector<QrSegment>& segments, int version) {
    int result = 0;
    for (const QrSegment& seg : segments) {
        int ccbits = seg.mode->numCharCountBits(version);
        if (seg.numChars >= (1L << ccbits)) {
            return -1;  // The segment's length doesn't fit the field's bit width
        }
        if (4 + ccbits > INT_MAX - result) {
            return -1;  // The sum will overflow an int type
        }
        result += 4 + ccbits;
        if (seg.data.size() > static_cast<unsigned int>(INT_MAX - result)) {
            return -1;  // The sum will overflow an int type
        }
        result += static_cast<int>(seg.data.size());
    }
    return result;
}

bool QrSegment::isNumeric(const char* text) {
    for (; *text != '\0'; text++) {
        char c = *text;
        if (c < '0' || c > '9') {
            return false;
        }
    }
    return true;
}

bool QrSegment::isAlphanumeric(const char* text) {
    for (; *text != '\0'; text++) {
        if (std::strchr(AlphanumericCharset, *text) == nullptr) {
            return false;
        }
    }
    return true;
}

const QrSegment::Mode& QrSegment::getMode() const {
    return *mode;
}

int QrSegment::getNumChars() const {
    return numChars;
}

const std::vector<bool>& QrSegment::getData() const {
    return data;
}

const char* QrSegment::AlphanumericCharset =
    "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";

int QrCode::getFormatBits(Ecc errorCorrection) {
    switch (errorCorrection) {
        case Ecc::Low:
            return 1;
        case Ecc::Medium:
            return 0;
        case Ecc::Quartile:
            return 3;
        case Ecc::High:
            return 2;
        default:
            throw std::logic_error("Unreachable code path");
    }
}

QrCode QrCode::encodeText(const char* text, Ecc errorCorrection) {
    vector<QrSegment> segments = QrSegment::makeSegments(text);
    return encodeSegments(segments, errorCorrection);
}

QrCode QrCode::encodeBinary(const vector<uint8_t>& data, Ecc errorCorrection) {
    vector<QrSegment> segments{QrSegment::makeBytes(data)};
    return encodeSegments(segments, errorCorrection);
}

QrCode QrCode::encodeSegments(const vector<QrSegment>& segments,
                              Ecc errorCorrection, int minVersion,
                              int maxVersion, int mask,
                              bool boostErrorCorrection) {
    if (!(MinVersion <= minVersion && minVersion <= maxVersion &&
          maxVersion <= MaxVersion) ||
        mask < -1 || mask > 7) {
        throw std::invalid_argument("Invalid value");
    }

    // Find the minimal version number to use
    int version, dataUsedBits;
    for (version = minVersion;; version++) {
        int dataCapacityBits = getNumDataCodewords(version, errorCorrection) * 8;
        dataUsedBits = QrSegment::getTotalBits(segments, version);
        if (dataUsedBits != -1 && dataUsedBits <= dataCapacityBits) {
            break;  // This version number is found to be suitable
        }
        if (version >= maxVersion) {
            std::ostringstream sb;
            if (dataUsedBits == -1) {
                sb << "Segment too long";
            } else {
                sb << "Data length = " << dataUsedBits << " bits, ";
                sb << "maximum capacity = " << dataCapacityBits << " bits";
            }
            throw DataTooLong(sb.str());
        }
    }
    assert(dataUsedBits != -1);

    // Increase error correction while the data still fits this version.
    for (Ecc candidateErrorCorrection : {Ecc::Medium, Ecc::Quartile,
                                         Ecc::High}) {
        if (boostErrorCorrection &&
            dataUsedBits <=
                getNumDataCodewords(version, candidateErrorCorrection) * 8) {
            errorCorrection = candidateErrorCorrection;
        }
    }

    // Concatenate all segments to create the data bit string
    BitBuffer bits;
    for (const QrSegment& seg : segments) {
        bits.appendBits(static_cast<uint32_t>(seg.getMode().getModeBits()), 4);
        bits.appendBits(static_cast<uint32_t>(seg.getNumChars()),
                        seg.getMode().numCharCountBits(version));
        bits.insert(bits.end(), seg.getData().begin(), seg.getData().end());
    }
    assert(bits.size() == static_cast<unsigned int>(dataUsedBits));

    // Add terminator and pad up to a byte if applicable
    size_t dataCapacityBits =
        static_cast<size_t>(getNumDataCodewords(version, errorCorrection)) * 8;
    assert(bits.size() <= dataCapacityBits);
    bits.appendBits(0,
                    std::min(4,
                             static_cast<int>(dataCapacityBits - bits.size())));
    bits.appendBits(0, (8 - static_cast<int>(bits.size() % 8)) % 8);
    assert(bits.size() % 8 == 0);

    // Pad with alternating bytes until data capacity is reached
    for (uint8_t padByte = 0xEC; bits.size() < dataCapacityBits;
         padByte ^= 0xEC ^ 0x11) {
        bits.appendBits(padByte, 8);
    }

    // Pack bits into bytes in big endian
    vector<uint8_t> dataCodewords(bits.size() / 8);
    for (size_t i = 0; i < bits.size(); i++) {
        dataCodewords.at(i >> 3) |= (bits.at(i) ? 1 : 0) << (7 - (i & 7));
    }

    // Create the QR Code object
    return QrCode(version, errorCorrection, dataCodewords, mask);
}

QrCode::QrCode(int versionValue, Ecc errorCorrection,
               const vector<uint8_t>& dataCodewords, int maskValue)
    : version(versionValue), errorCorrectionLevel(errorCorrection) {
    if (versionValue < MinVersion || versionValue > MaxVersion) {
        throw std::domain_error("QR code version out of range");
    }
    if (maskValue < -1 || maskValue > 7) {
        throw std::domain_error("Mask value out of range");
    }
    size = versionValue * 4 + 17;
    size_t matrixSize = static_cast<size_t>(size);
    modules = vector<vector<bool>>(matrixSize, vector<bool>(matrixSize));
    isFunction = vector<vector<bool>>(matrixSize, vector<bool>(matrixSize));

    // Compute ECC, draw modules
    drawFunctionPatterns();
    const vector<uint8_t> allCodewords = addEccAndInterleave(dataCodewords);
    drawCodewords(allCodewords);

    // Do masking
    if (maskValue == -1) {  // Automatically choose best mask
        long minPenalty = LONG_MAX;
        for (int i = 0; i < 8; i++) {
            applyMask(i);
            drawFormatBits(i);
            long penalty = getPenaltyScore();
            if (penalty < minPenalty) {
                maskValue = i;
                minPenalty = penalty;
            }
            applyMask(i);  // Undoes the mask due to XOR
        }
    }
    assert(0 <= maskValue && maskValue <= 7);
    mask = maskValue;
    applyMask(maskValue);  // Apply the final choice of mask
    drawFormatBits(maskValue);  // Overwrite old format bits

    isFunction.clear();
    isFunction.shrink_to_fit();
}

int QrCode::getVersion() const {
    return version;
}

int QrCode::getSize() const {
    return size;
}

QrCode::Ecc QrCode::getErrorCorrectionLevel() const {
    return errorCorrectionLevel;
}

int QrCode::getMask() const {
    return mask;
}

bool QrCode::getModule(int x, int y) const {
    return 0 <= x && x < size && 0 <= y && y < size && module(x, y);
}

void QrCode::drawFunctionPatterns() {
    // Draw horizontal and vertical timing patterns
    for (int i = 0; i < size; i++) {
        setFunctionModule(6, i, i % 2 == 0);
        setFunctionModule(i, 6, i % 2 == 0);
    }

    // Draw finder patterns in all corners except bottom right.
    drawFinderPattern(3, 3);
    drawFinderPattern(size - 4, 3);
    drawFinderPattern(3, size - 4);

    // Draw numerous alignment patterns
    const vector<int> alignmentPositions = getAlignmentPatternPositions();
    size_t alignmentCount = alignmentPositions.size();
    for (size_t i = 0; i < alignmentCount; i++) {
        for (size_t j = 0; j < alignmentCount; j++) {
            // Don't draw on the three finder corners
            if (!((i == 0 && j == 0) ||
                  (i == 0 && j == alignmentCount - 1) ||
                  (i == alignmentCount - 1 && j == 0))) {
                drawAlignmentPattern(alignmentPositions.at(i),
                                     alignmentPositions.at(j));
            }
        }
    }

    // Draw configuration data
    drawFormatBits(0);  // Dummy mask value; overwritten later in the constructor
    drawVersion();
}

void QrCode::drawFormatBits(int maskValue) {
    // Calculate error correction code and pack bits
    int data = getFormatBits(errorCorrectionLevel) << 3 | maskValue;
    int rem = data;
    for (int i = 0; i < 10; i++) {
        rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    }
    int bits = (data << 10 | rem) ^ 0x5412;  // uint15
    assert(bits >> 15 == 0);

    // Draw first copy
    for (int i = 0; i <= 5; i++) {
        setFunctionModule(8, i, getBit(bits, i));
    }
    setFunctionModule(8, 7, getBit(bits, 6));
    setFunctionModule(8, 8, getBit(bits, 7));
    setFunctionModule(7, 8, getBit(bits, 8));
    for (int i = 9; i < 15; i++) {
        setFunctionModule(14 - i, 8, getBit(bits, i));
    }

    // Draw second copy
    for (int i = 0; i < 8; i++) {
        setFunctionModule(size - 1 - i, 8, getBit(bits, i));
    }
    for (int i = 8; i < 15; i++) {
        setFunctionModule(8, size - 15 + i, getBit(bits, i));
    }
    setFunctionModule(8, size - 8, true);  // Always dark
}

void QrCode::drawVersion() {
    if (version < 7) {
        return;
    }

    // Calculate error correction code and pack bits
    int rem = version;  // version is uint6, in the range [7, 40]
    for (int i = 0; i < 12; i++) {
        rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
    }
    long bits = static_cast<long>(version) << 12 | rem;  // uint18
    assert(bits >> 18 == 0);

    // Draw two copies
    for (int i = 0; i < 18; i++) {
        bool bit = getBit(bits, i);
        int a = size - 11 + i % 3;
        int b = i / 3;
        setFunctionModule(a, b, bit);
        setFunctionModule(b, a, bit);
    }
}

void QrCode::drawFinderPattern(int x, int y) {
    for (int dy = -4; dy <= 4; dy++) {
        for (int dx = -4; dx <= 4; dx++) {
            // Chebyshev/infinity norm.
            int dist = std::max(std::abs(dx), std::abs(dy));
            int xx = x + dx, yy = y + dy;
            if (0 <= xx && xx < size && 0 <= yy && yy < size) {
                setFunctionModule(xx, yy, dist != 2 && dist != 4);
            }
        }
    }
}

void QrCode::drawAlignmentPattern(int x, int y) {
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            setFunctionModule(x + dx, y + dy,
                              std::max(std::abs(dx), std::abs(dy)) != 1);
        }
    }
}

void QrCode::setFunctionModule(int x, int y, bool isDark) {
    size_t ux = static_cast<size_t>(x);
    size_t uy = static_cast<size_t>(y);
    modules.at(uy).at(ux) = isDark;
    isFunction.at(uy).at(ux) = true;
}

bool QrCode::module(int x, int y) const {
    return modules.at(static_cast<size_t>(y)).at(static_cast<size_t>(x));
}

vector<uint8_t> QrCode::addEccAndInterleave(const vector<uint8_t>& data) const {
    if (data.size() != static_cast<unsigned int>(
                           getNumDataCodewords(version, errorCorrectionLevel))) {
        throw std::invalid_argument("Invalid argument");
    }

    // Calculate parameter numbers
    int numBlocks =
        NumErrorCorrectionBlocks[static_cast<int>(errorCorrectionLevel)][version];
    int blockEccLen =
        EccCodewordsPerBlock[static_cast<int>(errorCorrectionLevel)][version];
    int rawCodewords = getNumRawDataModules(version) / 8;
    int numShortBlocks = numBlocks - rawCodewords % numBlocks;
    int shortBlockLen = rawCodewords / numBlocks;

    // Split data into blocks and append ECC to each block
    vector<vector<uint8_t>> blocks;
    const vector<uint8_t> rsDivisor = reedSolomonComputeDivisor(blockEccLen);
    for (int i = 0, k = 0; i < numBlocks; i++) {
        vector<uint8_t> blockData(
            data.cbegin() + k,
            data.cbegin() +
                (k + shortBlockLen - blockEccLen +
                 (i < numShortBlocks ? 0 : 1)));
        k += static_cast<int>(blockData.size());
        const vector<uint8_t> ecc = reedSolomonComputeRemainder(blockData, rsDivisor);
        if (i < numShortBlocks) {
            blockData.push_back(0);
        }
        blockData.insert(blockData.end(), ecc.cbegin(), ecc.cend());
        blocks.push_back(std::move(blockData));
    }

    // Interleave (not concatenate) the bytes from every block into a single sequence
    vector<uint8_t> result;
    for (size_t i = 0; i < blocks.at(0).size(); i++) {
        for (size_t j = 0; j < blocks.size(); j++) {
            // Skip the padding byte in short blocks
            if (i != static_cast<unsigned int>(shortBlockLen - blockEccLen) ||
                j >= static_cast<unsigned int>(numShortBlocks)) {
                result.push_back(blocks.at(j).at(i));
            }
        }
    }
    assert(result.size() == static_cast<unsigned int>(rawCodewords));
    return result;
}

void QrCode::drawCodewords(const vector<uint8_t>& data) {
    if (data.size() != static_cast<unsigned int>(getNumRawDataModules(version) / 8)) {
        throw std::invalid_argument("Invalid argument");
    }

    size_t i = 0;  // Bit index into the data
    // Do the funny zigzag scan
    for (int right = size - 1; right >= 1; right -= 2) {
        if (right == 6) {
            right = 5;
        }
        for (int vert = 0; vert < size; vert++) {  // Vertical counter
            for (int j = 0; j < 2; j++) {
                size_t x = static_cast<size_t>(right - j);  // Actual x coordinate
                bool upward = ((right + 1) & 2) == 0;
                size_t y =
                    static_cast<size_t>(upward ? size - 1 - vert : vert);
                if (!isFunction.at(y).at(x) && i < data.size() * 8) {
                    modules.at(y).at(x) =
                        getBit(data.at(i >> 3), 7 - static_cast<int>(i & 7));
                    i++;
                }
                // Remainder bits stay light because the constructor initialized them.
            }
        }
    }
    assert(i == data.size() * 8);
}

void QrCode::applyMask(int maskValue) {
    if (maskValue < 0 || maskValue > 7) {
        throw std::domain_error("Mask value out of range");
    }
    size_t matrixSize = static_cast<size_t>(size);
    for (size_t y = 0; y < matrixSize; y++) {
        for (size_t x = 0; x < matrixSize; x++) {
            bool invert;
            switch (maskValue) {
                case 0:
                    invert = (x + y) % 2 == 0;
                    break;
                case 1:
                    invert = y % 2 == 0;
                    break;
                case 2:
                    invert = x % 3 == 0;
                    break;
                case 3:
                    invert = (x + y) % 3 == 0;
                    break;
                case 4:
                    invert = (x / 3 + y / 2) % 2 == 0;
                    break;
                case 5:
                    invert = x * y % 2 + x * y % 3 == 0;
                    break;
                case 6:
                    invert = (x * y % 2 + x * y % 3) % 2 == 0;
                    break;
                case 7:
                    invert = ((x + y) % 2 + x * y % 3) % 2 == 0;
                    break;
                default:
                    throw std::logic_error("Unreachable code path");
            }
            modules.at(y).at(x) =
                modules.at(y).at(x) ^ (invert & !isFunction.at(y).at(x));
        }
    }
}

long QrCode::getPenaltyScore() const {
    long result = 0;

    // Adjacent modules in row having same color, and finder-like patterns
    for (int y = 0; y < size; y++) {
        bool runColor = false;
        int runX = 0;
        std::array<int, 7> runHistory = {};
        for (int x = 0; x < size; x++) {
            if (module(x, y) == runColor) {
                runX++;
                if (runX == 5) {
                    result += PenaltyN1;
                } else if (runX > 5) {
                    result++;
                }
            } else {
                finderPenaltyAddHistory(runX, runHistory);
                if (!runColor) {
                    result += finderPenaltyCountPatterns(runHistory) * PenaltyN3;
                }
                runColor = module(x, y);
                runX = 1;
            }
        }
        result +=
            finderPenaltyTerminateAndCount(runColor, runX, runHistory) * PenaltyN3;
    }
    // Adjacent modules in column having same color, and finder-like patterns
    for (int x = 0; x < size; x++) {
        bool runColor = false;
        int runY = 0;
        std::array<int, 7> runHistory = {};
        for (int y = 0; y < size; y++) {
            if (module(x, y) == runColor) {
                runY++;
                if (runY == 5) {
                    result += PenaltyN1;
                } else if (runY > 5) {
                    result++;
                }
            } else {
                finderPenaltyAddHistory(runY, runHistory);
                if (!runColor) {
                    result += finderPenaltyCountPatterns(runHistory) * PenaltyN3;
                }
                runColor = module(x, y);
                runY = 1;
            }
        }
        result +=
            finderPenaltyTerminateAndCount(runColor, runY, runHistory) * PenaltyN3;
    }

    // 2*2 blocks of modules having same color
    for (int y = 0; y < size - 1; y++) {
        for (int x = 0; x < size - 1; x++) {
            bool color = module(x, y);
            if (  color == module(x + 1, y) &&
                  color == module(x, y + 1) &&
                  color == module(x + 1, y + 1)) {
                result += PenaltyN2;
            }
        }
    }

    // Balance of dark and light modules
    int dark = 0;
    for (const vector<bool>& row : modules) {
        for (bool color : row) {
            if (color) {
                dark++;
            }
        }
    }
    int total = size * size;  // Note that size is odd, so dark/total != 1/2
    // Compute the smallest integer k >= 0 such that (45-5k)% <= dark/total <= (55+5k)%
    int k = static_cast<int>(
                (std::abs(dark * 20L - total * 10L) + total - 1) / total) -
            1;
    assert(0 <= k && k <= 9);
    result += k * PenaltyN4;
    assert(0 <= result && result <= 2568888L);
    return result;
}

vector<int> QrCode::getAlignmentPatternPositions() const {
    if (version == 1) {
        return vector<int>();
    } else {
        int alignmentCount = version / 7 + 2;
        int step = (version * 8 + alignmentCount * 3 + 5) / (alignmentCount * 4 - 4) * 2;
        vector<int> result;
        for (int i = 0, pos = size - 7; i < alignmentCount - 1; i++, pos -= step) {
            result.insert(result.begin(), pos);
        }
        result.insert(result.begin(), 6);
        return result;
    }
}

int QrCode::getNumRawDataModules(int versionValue) {
    if (versionValue < MinVersion || versionValue > MaxVersion) {
        throw std::domain_error("QR code version number out of range");
    }
    int result = (16 * versionValue + 128) * versionValue + 64;
    if (versionValue >= 2) {
        int alignmentCount = versionValue / 7 + 2;
        result -= (25 * alignmentCount - 10) * alignmentCount - 55;
        if (versionValue >= 7) {
            result -= 36;
        }
    }
    assert(208 <= result && result <= 29648);
    return result;
}

int QrCode::getNumDataCodewords(int versionValue, Ecc errorCorrection) {
    return getNumRawDataModules(versionValue) / 8
        - EccCodewordsPerBlock      [static_cast<int>(errorCorrection)][versionValue]
        * NumErrorCorrectionBlocks  [static_cast<int>(errorCorrection)][versionValue];
}

vector<uint8_t> QrCode::reedSolomonComputeDivisor(int degree) {
    if (degree < 1 || degree > 255) {
        throw std::domain_error("Polynomial degree out of range");
    }
    // Polynomial coefficients are stored from highest to lowest power.
    vector<uint8_t> result(static_cast<size_t>(degree));
    result.at(result.size() - 1) = 1;  // Start off with the monomial x^0

    // Compute (x - r^0) * (x - r^1) * ... * (x - r^{degree-1}),
    // and drop the highest monomial term which is always 1x^degree.
    // Note that r = 0x02, which is a generator element of this field GF(2^8/0x11D).
    uint8_t root = 1;
    for (int i = 0; i < degree; i++) {
        // Multiply the current product by (x - r^i)
        for (size_t j = 0; j < result.size(); j++) {
            result.at(j) = reedSolomonMultiply(result.at(j), root);
            if (j + 1 < result.size()) {
                result.at(j) ^= result.at(j + 1);
            }
        }
        root = reedSolomonMultiply(root, 0x02);
    }
    return result;
}

vector<uint8_t> QrCode::reedSolomonComputeRemainder(
    const vector<uint8_t>& data, const vector<uint8_t>& divisor) {
    vector<uint8_t> result(divisor.size());
    for (uint8_t b : data) {  // Polynomial division
        uint8_t factor = b ^ result.at(0);
        result.erase(result.begin());
        result.push_back(0);
        for (size_t i = 0; i < result.size(); i++) {
            result.at(i) ^= reedSolomonMultiply(divisor.at(i), factor);
        }
    }
    return result;
}

uint8_t QrCode::reedSolomonMultiply(uint8_t x, uint8_t y) {
    // Russian peasant multiplication
    int z = 0;
    for (int i = 7; i >= 0; i--) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((y >> i) & 1) * x;
    }
    assert(z >> 8 == 0);
    return static_cast<uint8_t>(z);
}

int QrCode::finderPenaltyCountPatterns(const std::array<int, 7>& runHistory) const {
    int n = runHistory.at(1);
    assert(n <= size * 3);
    bool core = n > 0 && runHistory.at(2) == n &&
                runHistory.at(3) == n * 3 && runHistory.at(4) == n &&
                runHistory.at(5) == n;
    return (core && runHistory.at(0) >= n * 4 && runHistory.at(6) >= n ? 1 : 0)
         + (core && runHistory.at(6) >= n * 4 && runHistory.at(0) >= n ? 1 : 0);
}

int QrCode::finderPenaltyTerminateAndCount(
    bool currentRunColor, int currentRunLength,
    std::array<int, 7>& runHistory) const {
    if (currentRunColor) {  // Terminate dark run
        finderPenaltyAddHistory(currentRunLength, runHistory);
        currentRunLength = 0;
    }
    currentRunLength += size;  // Add light border to final run
    finderPenaltyAddHistory(currentRunLength, runHistory);
    return finderPenaltyCountPatterns(runHistory);
}

void QrCode::finderPenaltyAddHistory(
    int currentRunLength, std::array<int, 7>& runHistory) const {
    if (runHistory.at(0) == 0) {
        currentRunLength += size;  // Add light border to initial run
    }
    std::copy_backward(runHistory.cbegin(), runHistory.cend() - 1,
                       runHistory.end());
    runHistory.at(0) = currentRunLength;
}

bool QrCode::getBit(long x, int i) {
    return ((x >> i) & 1) != 0;
}

const int QrCode::PenaltyN1 =  3;
const int QrCode::PenaltyN2 =  3;
const int QrCode::PenaltyN3 = 40;
const int QrCode::PenaltyN4 = 10;

const int8_t QrCode::EccCodewordsPerBlock[4][41] = {
    // Version: (note that index 0 is for padding, and is set to an illegal value)
    //0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40    Error correction level
    {-1,  7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28, 28, 28, 30, 30, 26, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},  // Low
    {-1, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26, 26, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28},  // Medium
    {-1, 13, 22, 18, 26, 18, 24, 18, 22, 20, 24, 28, 26, 24, 20, 30, 24, 28, 28, 26, 30, 28, 30, 30, 30, 30, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},  // Quartile
    {-1, 17, 28, 22, 16, 22, 28, 26, 26, 24, 28, 24, 28, 22, 24, 24, 30, 28, 28, 26, 28, 30, 24, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},  // High
};

const int8_t QrCode::NumErrorCorrectionBlocks[4][41] = {
    // Version: (note that index 0 is for padding, and is set to an illegal value)
    //0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40    Error correction level
    {-1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4,  4,  4,  4,  4,  6,  6,  6,  6,  7,  8,  8,  9,  9, 10, 12, 12, 12, 13, 14, 15, 16, 17, 18, 19, 19, 20, 21, 22, 24, 25},  // Low
    {-1, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5,  5,  8,  9,  9, 10, 10, 11, 13, 14, 16, 17, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31, 33, 35, 37, 38, 40, 43, 45, 47, 49},  // Medium
    {-1, 1, 1, 2, 2, 4, 4, 6, 6, 8, 8,  8, 10, 12, 16, 12, 17, 16, 18, 21, 20, 23, 23, 25, 27, 29, 34, 34, 35, 38, 40, 43, 45, 48, 51, 53, 56, 59, 62, 65, 68},  // Quartile
    {-1, 1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18, 16, 19, 21, 25, 25, 25, 34, 30, 32, 35, 37, 40, 42, 45, 48, 51, 54, 57, 60, 63, 66, 70, 74, 77, 81},  // High
};

DataTooLong::DataTooLong(const std::string& msg) : std::length_error(msg) {}

BitBuffer::BitBuffer()
    : std::vector<bool>() {}

void BitBuffer::appendBits(std::uint32_t val, int len) {
    if (len < 0 || len > 31 || val >> len != 0) {
        throw std::domain_error("Value out of range");
    }
    for (int i = len - 1; i >= 0; i--) {
        this->push_back(((val >> i) & 1) != 0);
    }
}

}  // namespace

namespace {

/**
 * @brief Converts a string to lowercase for parsing user values.
 *
 * @param value Source string.
 * @return Lowercase string.
 */
std::string normalize(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char ch) {
                       return static_cast<char>(std::tolower(ch));
                   });
    return value;
}

/**
 * @brief Converts the public error correction level to the internal QR
 * algorithm format.
 *
 * @param value Error correction level from the application interface.
 * @return Error correction level in the internal format.
 * @throws std::invalid_argument If an unknown enumeration value is supplied.
 */
QrCode::Ecc toInternalEcc(ErrorCorrection value) {
    switch (value) {
        case ErrorCorrection::Low:
            return QrCode::Ecc::Low;
        case ErrorCorrection::Medium:
            return QrCode::Ecc::Medium;
        case ErrorCorrection::Quartile:
            return QrCode::Ecc::Quartile;
        case ErrorCorrection::High:
            return QrCode::Ecc::High;
    }
    throw std::invalid_argument("Unknown error correction level");
}

/**
 * @brief Converts the internal error correction level to the public
 * application format.
 *
 * @param value Error correction level in the internal QR algorithm format.
 * @return Error correction level from the application interface.
 * @throws std::invalid_argument If an unknown internal value is supplied.
 */
ErrorCorrection fromInternalEcc(QrCode::Ecc value) {
    switch (value) {
        case QrCode::Ecc::Low:
            return ErrorCorrection::Low;
        case QrCode::Ecc::Medium:
            return ErrorCorrection::Medium;
        case QrCode::Ecc::Quartile:
            return ErrorCorrection::Quartile;
        case QrCode::Ecc::High:
            return ErrorCorrection::High;
    }
    throw std::invalid_argument("Unknown internal error correction level");
}

/**
 * @brief Detects the most compact encoding mode for automatic mode.
 *
 * @param input User input data.
 * @return Encoding mode selected from the string contents.
 */
EncodingMode detectAutomaticMode(const std::string& input) {
    if (QrSegment::isNumeric(input.c_str())) {
        return EncodingMode::Numeric;
    }
    if (QrSegment::isAlphanumeric(input.c_str())) {
        return EncodingMode::Alphanumeric;
    }
    return EncodingMode::Byte;
}

/**
 * @brief Converts a string to a byte array.
 *
 * @param input Input string.
 * @return String bytes in source order.
 */
std::vector<std::uint8_t> stringToBytes(const std::string& input) {
    return std::vector<std::uint8_t>(input.begin(), input.end());
}

/**
 * @brief Creates internal QR code segments for the selected encoding mode.
 *
 * @param input User input data.
 * @param mode Requested encoding mode.
 * @return List of internal QR code segments.
 * @throws std::invalid_argument If the data does not fit the selected mode.
 */
std::vector<QrSegment> makeQrSegments(const std::string& input,
                                      EncodingMode mode) {
    switch (mode) {
        case EncodingMode::Auto:
            return QrSegment::makeSegments(input.c_str());
        case EncodingMode::Numeric:
            if (!QrSegment::isNumeric(input.c_str())) {
                throw std::invalid_argument(
                    "Numeric mode accepts digits only");
            }
            return {QrSegment::makeNumeric(input.c_str())};
        case EncodingMode::Alphanumeric:
            if (!QrSegment::isAlphanumeric(input.c_str())) {
                throw std::invalid_argument(
                    "Alphanumeric mode accepts only QR code alphanumeric characters");
            }
            return {QrSegment::makeAlphanumeric(input.c_str())};
        case EncodingMode::Byte:
            return {QrSegment::makeBytes(stringToBytes(input))};
    }
    throw std::invalid_argument("Unknown encoding mode");
}

}  // namespace

bool QrCodeData::getModule(int x, int y) const {
    if (x < 0 || y < 0 || x >= size || y >= size) {
        return false;
    }

    const std::size_t index = static_cast<std::size_t>(y) *
                                  static_cast<std::size_t>(size) +
                              static_cast<std::size_t>(x);
    return index < modules.size() && modules.at(index);
}

void validateInputData(const std::string& input) {
    if (input.empty()) {
        throw std::invalid_argument("Input data must not be empty");
    }
}

void validateOptions(const QrOptions& options) {
    if (options.minVersion < MinQrVersion || options.maxVersion > MaxQrVersion ||
        options.minVersion > options.maxVersion) {
        throw std::invalid_argument("QR code version range must be from 1 to 40");
    }
    if (options.mask != AutomaticMask && (options.mask < 0 || options.mask > 7)) {
        throw std::invalid_argument(
            "QR code mask must be auto or a number from 0 to 7");
    }
}

ErrorCorrection parseErrorCorrectionLevel(const std::string& value) {
    const std::string normalized = normalize(value);
    if (normalized == "low" || normalized == "l") {
        return ErrorCorrection::Low;
    }
    if (normalized == "medium" || normalized == "m") {
        return ErrorCorrection::Medium;
    }
    if (normalized == "quartile" || normalized == "q") {
        return ErrorCorrection::Quartile;
    }
    if (normalized == "high" || normalized == "h") {
        return ErrorCorrection::High;
    }
    throw std::invalid_argument("Unknown error correction level: " + value);
}

EncodingMode parseEncodingMode(const std::string& value) {
    const std::string normalized = normalize(value);
    if (normalized == "auto" || normalized == "a") {
        return EncodingMode::Auto;
    }
    if (normalized == "numeric" || normalized == "number" || normalized == "n") {
        return EncodingMode::Numeric;
    }
    if (normalized == "alphanumeric" || normalized == "alpha") {
        return EncodingMode::Alphanumeric;
    }
    if (normalized == "byte" || normalized == "binary" || normalized == "b") {
        return EncodingMode::Byte;
    }
    throw std::invalid_argument("Unknown encoding mode: " + value);
}

std::string toString(ErrorCorrection value) {
    switch (value) {
        case ErrorCorrection::Low:
            return "low";
        case ErrorCorrection::Medium:
            return "medium";
        case ErrorCorrection::Quartile:
            return "quartile";
        case ErrorCorrection::High:
            return "high";
    }
    throw std::invalid_argument("Unknown error correction level");
}

std::string toString(EncodingMode value) {
    switch (value) {
        case EncodingMode::Auto:
            return "auto";
        case EncodingMode::Numeric:
            return "numeric";
        case EncodingMode::Alphanumeric:
            return "alphanumeric";
        case EncodingMode::Byte:
            return "byte";
    }
    throw std::invalid_argument("Unknown encoding mode");
}

QrCodeData createQrCode(const std::string& input, const QrOptions& options) {
    validateInputData(input);
    validateOptions(options);

    const std::vector<QrSegment> segments =
        makeQrSegments(input, options.encodingMode);
    const QrCode qrCode = QrCode::encodeSegments(
        segments, toInternalEcc(options.errorCorrection), options.minVersion,
        options.maxVersion, options.mask, options.boostErrorCorrection);

    QrCodeData result;
    result.version = qrCode.getVersion();
    result.size = qrCode.getSize();
    result.errorCorrection = fromInternalEcc(qrCode.getErrorCorrectionLevel());
    result.encodingMode = options.encodingMode == EncodingMode::Auto
                              ? detectAutomaticMode(input)
                              : options.encodingMode;
    result.mask = qrCode.getMask();

    const std::size_t moduleCount = static_cast<std::size_t>(result.size) *
                                    static_cast<std::size_t>(result.size);
    result.modules.reserve(moduleCount);

    for (int y = 0; y < result.size; ++y) {
        for (int x = 0; x < result.size; ++x) {
            result.modules.push_back(qrCode.getModule(x, y));
        }
    }

    return result;
}

}  // namespace qrgen
