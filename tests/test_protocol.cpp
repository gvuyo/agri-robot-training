#include "protocol.hpp"

#include <gtest/gtest.h>
#include <stdexcept>

using namespace agri::protocol;

TEST(ProtocolHeader, EncodesExactly18Bytes) {
    Header header;

    header.type = MessageType::HEARTBEAT;
    header.payload_length = 0;
    header.sequence = 1;
    header.timestamp_ns = 1000;

    const auto bytes = encode_header(header);

    const std::vector<uint8_t> expected = {
        0xA6, 0x31,
        0x01,
        0x01,
        0x00, 0x00,
        0x00, 0x00, 0x00, 0x01,
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x03, 0xE8
    };

    EXPECT_EQ(bytes.size(), HEADER_SIZE);
    EXPECT_EQ(bytes, expected);
}

TEST(ProtocolHeader, DecodesHeaderCorrectly) {
    Header original;

    original.type = MessageType::TRACTOR_STATE;
    original.payload_length = 24;
    original.sequence = 123;
    original.timestamp_ns = 987654321;

    const auto bytes = encode_header(original);
    const auto decoded = decode_header(bytes);

    ASSERT_TRUE(decoded.ok());

    EXPECT_EQ(decoded.header.magic, MAGIC);
    EXPECT_EQ(decoded.header.version, VERSION);
    EXPECT_EQ(decoded.header.type, original.type);
    EXPECT_EQ(decoded.header.payload_length, 24);
    EXPECT_EQ(decoded.header.sequence, 123);
    EXPECT_EQ(decoded.header.timestamp_ns, 987654321);
}

TEST(ProtocolHeader, RejectsInvalidSize) {
    std::vector<uint8_t> bytes(17, 0);

    const auto decoded = decode_header(bytes);

    EXPECT_EQ(decoded.error, ProtocolError::INVALID_SIZE);
}

TEST(ProtocolHeader, RejectsInvalidMagic) {
    Header header;

    auto bytes = encode_header(header);
    bytes[0] = 0x00;

    const auto decoded = decode_header(bytes);

    EXPECT_EQ(decoded.error, ProtocolError::INVALID_MAGIC);
}

TEST(ProtocolHeader, RejectsInvalidVersion) {
    Header header;

    auto bytes = encode_header(header);
    bytes[2] = 0x02;

    const auto decoded = decode_header(bytes);

    EXPECT_EQ(decoded.error, ProtocolError::INVALID_VERSION);
}

TEST(ProtocolHeader, RejectsUnknownMessageType) {
    Header header;

    auto bytes = encode_header(header);
    bytes[3] = 0x99;

    const auto decoded = decode_header(bytes);

    EXPECT_EQ(decoded.error, ProtocolError::INVALID_TYPE);
}

TEST(ProtocolHeader, RejectsOversizedPayload) {
    Header header;

    header.payload_length = 1025;

    EXPECT_THROW(
        encode_header(header),
        std::invalid_argument
    );
}

